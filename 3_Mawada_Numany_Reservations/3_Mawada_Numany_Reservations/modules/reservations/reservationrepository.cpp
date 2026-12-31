#include "reservationrepository.h"
#include "connection.h"
#include "modules/shared/recordpage.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <utility>

namespace {
bool fail(QString *error, const QString &message) { *error = message; return false; }
bool fail(QString *error, const QSqlError &failure) { return fail(error, DatabaseConnection::describe(failure)); }

void bindId(QSqlQuery &query, const QString &placeholder, qint64 id)
{
    query.bindValue(placeholder, static_cast<int>(id));
}

// LIKE pattern that treats % and _ typed by the user as ordinary characters.
QString containsPattern(QString text)
{
    text = text.simplified().toUpper();
    text.replace('!', QStringLiteral("!!")).replace('%', QStringLiteral("!%")).replace('_', QStringLiteral("!_"));
    return '%' + text + '%';
}

QVariantMap currentRow(const QSqlQuery &query)
{
    QVariantMap row;
    const QSqlRecord record = query.record();
    for (int i = 0; i < record.count(); ++i) {
        const QString name = record.fieldName(i).toLower();
        const QVariant value = query.value(i);
        // Dates are read as yyyy-MM-dd text.
        const bool date = name.endsWith(QStringLiteral("_date")) || name == QStringLiteral("licence_expiry");
        row.insert(name, date ? QVariant(QDate::fromString(value.toString(), Qt::ISODate)) : value);
    }
    return row;
}

QVariantMap one(QSqlQuery &query, const QString &missing, QString *error)
{
    if (!query.exec()) { fail(error, query.lastError()); return {}; }
    if (!query.next()) { fail(error, missing); return {}; }
    return currentRow(query);
}

QList<QVariantMap> many(const QString &sql, QString *error)
{
    QList<QVariantMap> rows;
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(sql)) { fail(error, query.lastError()); return rows; }
    while (query.next()) rows.append(currentRow(query));
    return rows;
}

const QString CustomerColumns = QStringLiteral(
    "customer_id, first_name, last_name, is_active, TO_CHAR(licence_expiry,'YYYY-MM-DD') licence_expiry");
const QString VehicleColumns = QStringLiteral(
    "vehicle_id, registration_no, make, model, daily_rate, condition_status, is_active");
const QString LateReturn = QStringLiteral("(r.status='ACTIVE' AND r.end_date<TRUNC(SYSDATE))");
const QString MissedStart = QStringLiteral("(r.status IN ('PENDING','CONFIRMED') AND r.start_date<TRUNC(SYSDATE))");
}

bool ReservationRepository::findReservations(QSqlQueryModel *model, const ReservationFilters &filters, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT r.reservation_id, r.reservation_code, r.status, CASE WHEN %1 THEN 'LATE RETURN' WHEN %2 THEN 'NOT STARTED' END, "
        "c.last_name||' '||c.first_name, v.registration_no, v.make||' '||v.model, "
        "TO_CHAR(r.start_date,'YYYY-MM-DD'), TO_CHAR(r.end_date,'YYYY-MM-DD'), r.end_date-r.start_date, r.agreed_daily_rate, r.total_price "
        "FROM reservation r JOIN customer c ON c.customer_id=r.customer_id JOIN vehicle v ON v.vehicle_id=r.vehicle_id "
        "WHERE UPPER(r.reservation_code||' '||c.last_name||' '||c.first_name||' '||c.last_name||' '||v.registration_no||' '||v.make||' '||v.model) LIKE :s ESCAPE '!' "
        "AND (:f1='ALL' OR r.status=:f2 OR (:f3='OPEN' AND r.status IN ('PENDING','CONFIRMED','ACTIVE')) OR (:f4='LATE' AND (%1 OR %2))) "
        "ORDER BY r.start_date DESC, r.reservation_id DESC").arg(LateReturn, MissedStart));
    query.bindValue(QStringLiteral(":s"), containsPattern(filters.search));
    for (const char *name : {":f1", ":f2", ":f3", ":f4"}) query.bindValue(QLatin1String(name), filters.status);
    if (!query.exec()) return fail(error, query.lastError());
    model->setQuery(std::move(query));
    if (model->lastError().isValid()) return fail(error, model->lastError());
    setHeadings(model, {QStringLiteral("ID"), QStringLiteral("Reservation"), QStringLiteral("Status"), QStringLiteral("Attention"),
                        QStringLiteral("Customer"), QStringLiteral("Registration"),
                        QStringLiteral("Vehicle"), QStringLiteral("Start"), QStringLiteral("Return"), QStringLiteral("Days"),
                        QStringLiteral("Daily rate (TND)"), QStringLiteral("Total (TND)")});
    return true;
}

QVariantMap ReservationRepository::find(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT r.reservation_id, r.reservation_code, r.customer_id, r.vehicle_id, TO_CHAR(r.start_date,'YYYY-MM-DD') start_date, "
        "TO_CHAR(r.end_date,'YYYY-MM-DD') end_date, r.agreed_daily_rate, r.total_price, r.status, TO_CHAR(r.created_at,'YYYY-MM-DD') created_on, "
        "TO_CHAR(r.actual_pickup_at,'YYYY-MM-DD HH24:MI') picked_up, TO_CHAR(r.actual_return_at,'YYYY-MM-DD HH24:MI') returned, "
        "v.registration_no, v.make, v.model, v.category, v.model_year, v.fuel_type, v.transmission, v.seat_count, "
        "c.first_name, c.last_name FROM reservation r JOIN vehicle v ON v.vehicle_id=r.vehicle_id "
        "JOIN customer c ON c.customer_id=r.customer_id WHERE r.reservation_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    return one(query, QStringLiteral("This reservation no longer exists in Oracle."), error);
}

bool ReservationRepository::summary(ReservationSummary *summary, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral(
            "SELECT NVL(SUM(CASE WHEN r.status='PENDING' THEN 1 END),0), NVL(SUM(CASE WHEN r.status='CONFIRMED' THEN 1 END),0), "
            "NVL(SUM(CASE WHEN r.status='ACTIVE' THEN 1 END),0), NVL(SUM(CASE WHEN r.status='COMPLETED' THEN r.total_price END),0), "
            "NVL(SUM(CASE WHEN %1 THEN 1 END),0), NVL(SUM(CASE WHEN %2 THEN 1 END),0) FROM reservation r").arg(LateReturn, MissedStart)) || !query.next())
        return fail(error, query.lastError());
    *summary = {query.value(0).toInt(), query.value(1).toInt(), query.value(2).toInt(), query.value(3).toDouble(), query.value(4).toInt(), query.value(5).toInt()};
    return true;
}

QList<QVariantMap> ReservationRepository::bookableCustomers(QString *error) const
{
    return many(QStringLiteral("SELECT %1 FROM customer WHERE is_active='Y' ORDER BY UPPER(last_name), UPPER(first_name)").arg(CustomerColumns), error);
}

QList<QVariantMap> ReservationRepository::bookableVehicles(QString *error) const
{
    return many(QStringLiteral("SELECT %1 FROM vehicle WHERE is_active='Y' AND condition_status='OPERATIONAL' ORDER BY make, model, registration_no").arg(VehicleColumns), error);
}

QVariantMap ReservationRepository::customer(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT %1 FROM customer WHERE customer_id=:id").arg(CustomerColumns));
    bindId(query, QStringLiteral(":id"), id);
    return one(query, QStringLiteral("This customer no longer exists in Oracle."), error);
}

QVariantMap ReservationRepository::vehicle(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT %1 FROM vehicle WHERE vehicle_id=:id").arg(VehicleColumns));
    bindId(query, QStringLiteral(":id"), id);
    return one(query, QStringLiteral("This vehicle no longer exists in Oracle."), error);
}

QVariantMap ReservationRepository::lockVehicle(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.setForwardOnly(true);
    query.prepare(QStringLiteral("SELECT %1 FROM vehicle WHERE vehicle_id=:id FOR UPDATE WAIT 5").arg(VehicleColumns));
    bindId(query, QStringLiteral(":id"), id);
    return one(query, QStringLiteral("This vehicle no longer exists in Oracle."), error);
}

bool ReservationRepository::findConflicts(qint64 vehicleId, const QDate &start, const QDate &end, qint64 excludedId, QString *conflict, QString *error) const
{
    conflict->clear();
    // Same overlap rule as the Vehicles module: end dates are exclusive.
    QSqlQuery reservations(DatabaseConnection::database());
    reservations.prepare(QStringLiteral(
        "SELECT reservation_code, TO_CHAR(start_date,'YYYY-MM-DD'), TO_CHAR(end_date,'YYYY-MM-DD') FROM reservation "
        "WHERE vehicle_id=:vehicle AND reservation_id<>:self AND status IN ('PENDING','CONFIRMED','ACTIVE') "
        "AND start_date<:e AND end_date>:s ORDER BY start_date"));
    bindId(reservations, QStringLiteral(":vehicle"), vehicleId);
    bindId(reservations, QStringLiteral(":self"), excludedId);
    reservations.bindValue(QStringLiteral(":e"), end);
    reservations.bindValue(QStringLiteral(":s"), start);
    if (!reservations.exec()) return fail(error, reservations.lastError());
    if (reservations.next()) {
        *conflict = QStringLiteral("Already booked from %1 to %2 (%3).")
            .arg(reservations.value(1).toString(), reservations.value(2).toString(), reservations.value(0).toString());
        return true;
    }
    QSqlQuery work(DatabaseConnection::database());
    work.prepare(QStringLiteral(
        "SELECT summary, TO_CHAR(NVL(actual_start,planned_start),'YYYY-MM-DD'), "
        "CASE WHEN status='IN_PROGRESS' AND actual_end IS NULL THEN NULL ELSE TO_CHAR(NVL(actual_end,planned_end),'YYYY-MM-DD') END "
        "FROM maintenance WHERE vehicle_id=:vehicle AND status IN ('SCHEDULED','IN_PROGRESS') AND NVL(actual_start,planned_start)<:e "
        "AND CASE WHEN status='IN_PROGRESS' AND actual_end IS NULL THEN DATE '9999-12-31' ELSE NVL(actual_end,planned_end) END>:s ORDER BY planned_start"));
    bindId(work, QStringLiteral(":vehicle"), vehicleId);
    work.bindValue(QStringLiteral(":e"), end);
    work.bindValue(QStringLiteral(":s"), start);
    if (!work.exec()) return fail(error, work.lastError());
    if (work.next()) {
        const QString until = work.value(2).toString();
        *conflict = until.isEmpty()
            ? QStringLiteral("In maintenance since %1, until the work is finished (%2).").arg(work.value(1).toString(), work.value(0).toString())
            : QStringLiteral("Maintenance is planned from %1 to %2 (%3).").arg(work.value(1).toString(), until, work.value(0).toString());
    }
    return true;
}

bool ReservationRepository::otherActiveRental(qint64 vehicleId, qint64 excludedId, QString *code, QString *error) const
{
    code->clear();
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT reservation_code FROM reservation WHERE vehicle_id=:vehicle AND reservation_id<>:self AND status='ACTIVE'"));
    bindId(query, QStringLiteral(":vehicle"), vehicleId);
    bindId(query, QStringLiteral(":self"), excludedId);
    if (!query.exec()) return fail(error, query.lastError());
    if (query.next()) *code = query.value(0).toString();
    return true;
}

bool ReservationRepository::insertReservation(const QVariantMap &values, qint64 *id, QString *error) const
{
    // The sequence gives every code a different number, even when two users book at the same time.
    qint64 newId = 0;
    QString code;
    {
        QSqlQuery number(DatabaseConnection::database());
        if (!number.exec(QStringLiteral("SELECT reservation_seq.NEXTVAL, TO_CHAR(SYSDATE,'YYYY') FROM dual")) || !number.next())
            return fail(error, number.lastError());
        newId = number.value(0).toLongLong();
        code = QStringLiteral("RES-%1-%2").arg(number.value(1).toString()).arg(newId, 4, 10, QChar('0'));
    }
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "INSERT INTO reservation(reservation_id, reservation_code, customer_id, vehicle_id, start_date, end_date, agreed_daily_rate, total_price) "
        "VALUES(:id, :code, :customer, :vehicle, :start_date, :end_date, :rate, :total)"));
    bindId(query, QStringLiteral(":id"), newId);
    query.bindValue(QStringLiteral(":code"), code);
    bindId(query, QStringLiteral(":customer"), values.value("customer_id").toLongLong());
    bindId(query, QStringLiteral(":vehicle"), values.value("vehicle_id").toLongLong());
    query.bindValue(QStringLiteral(":start_date"), values.value("start_date").toDate());
    query.bindValue(QStringLiteral(":end_date"), values.value("end_date").toDate());
    query.bindValue(QStringLiteral(":rate"), values.value("agreed_daily_rate").toDouble());
    query.bindValue(QStringLiteral(":total"), values.value("total_price").toDouble());
    if (!query.exec()) return fail(error, query.lastError());
    *id = newId;
    return true;
}

bool ReservationRepository::updateReservation(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "UPDATE reservation SET customer_id=:customer, vehicle_id=:vehicle, start_date=:start_date, end_date=:end_date, "
        "agreed_daily_rate=:rate, total_price=:total WHERE reservation_id=:id AND status=:expected"));
    bindId(query, QStringLiteral(":customer"), values.value("customer_id").toLongLong());
    bindId(query, QStringLiteral(":vehicle"), values.value("vehicle_id").toLongLong());
    query.bindValue(QStringLiteral(":start_date"), values.value("start_date").toDate());
    query.bindValue(QStringLiteral(":end_date"), values.value("end_date").toDate());
    query.bindValue(QStringLiteral(":rate"), values.value("agreed_daily_rate").toDouble());
    query.bindValue(QStringLiteral(":total"), values.value("total_price").toDouble());
    bindId(query, QStringLiteral(":id"), id);
    query.bindValue(QStringLiteral(":expected"), expectedStatus);
    if (!query.exec()) return fail(error, query.lastError());
    return query.numRowsAffected() > 0 || fail(error, QStringLiteral("Someone else has just changed this reservation. Nothing was saved. Refresh and try again."));
}

bool ReservationRepository::updateStatus(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const
{
    const QString moment = newStatus == QStringLiteral("ACTIVE") ? QStringLiteral(", actual_pickup_at=SYSTIMESTAMP")
        : newStatus == QStringLiteral("COMPLETED") ? QStringLiteral(", actual_return_at=SYSTIMESTAMP") : QString();
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE reservation SET status=:next%1 WHERE reservation_id=:id AND status=:expected").arg(moment));
    query.bindValue(QStringLiteral(":next"), newStatus);
    bindId(query, QStringLiteral(":id"), id);
    query.bindValue(QStringLiteral(":expected"), expectedStatus);
    if (!query.exec()) return fail(error, query.lastError());
    return query.numRowsAffected() > 0 || fail(error, QStringLiteral("Someone else has just changed this reservation. Nothing was saved. Refresh and try again."));
}

bool ReservationRepository::statistics(QSqlQueryModel *byStatus, QSqlQueryModel *byMonth, QSqlQueryModel *byVehicle, QString *error) const
{
    const auto run = [error](QSqlQueryModel *model, const QString &sql, const QStringList &headings) {
        QSqlQuery query(DatabaseConnection::database());
        if (!query.exec(sql)) return fail(error, query.lastError());
        model->setQuery(std::move(query));
        fetchEverything(model);
        setHeadings(model, headings);
        return true;
    };
    // Cancelled bookings bring no revenue, so only the first table counts them.
    return run(byStatus, QStringLiteral(
                   "SELECT status, COUNT(*), SUM(end_date-start_date), ROUND(AVG(end_date-start_date),1), SUM(total_price) FROM reservation "
                   "GROUP BY status ORDER BY DECODE(status,'PENDING',1,'CONFIRMED',2,'ACTIVE',3,'COMPLETED',4,5)"),
               {QStringLiteral("Status"), QStringLiteral("Reservations"), QStringLiteral("Rental days"), QStringLiteral("Average days"), QStringLiteral("Contract value (TND)")})
        && run(byMonth, QStringLiteral(
                   "SELECT TO_CHAR(start_date,'YYYY-MM'), COUNT(*), SUM(end_date-start_date), SUM(total_price), "
                   "NVL(SUM(CASE WHEN status='COMPLETED' THEN total_price END),0) FROM reservation WHERE status<>'CANCELLED' "
                   "GROUP BY TO_CHAR(start_date,'YYYY-MM') ORDER BY 1 DESC"),
               {QStringLiteral("Start month"), QStringLiteral("Reservations"), QStringLiteral("Rental days"), QStringLiteral("Contract value (TND)"), QStringLiteral("Completed (TND)")})
        && run(byVehicle, QStringLiteral(
                   "SELECT v.registration_no, v.make||' '||v.model, COUNT(*), SUM(r.end_date-r.start_date), SUM(r.total_price) "
                   "FROM reservation r JOIN vehicle v ON v.vehicle_id=r.vehicle_id WHERE r.status<>'CANCELLED' "
                   "GROUP BY v.registration_no, v.make, v.model ORDER BY SUM(r.total_price) DESC"),
               {QStringLiteral("Registration"), QStringLiteral("Vehicle"), QStringLiteral("Reservations"), QStringLiteral("Rental days"), QStringLiteral("Contract value (TND)")});
}
