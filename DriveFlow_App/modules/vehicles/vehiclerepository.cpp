#include "vehiclerepository.h"
#include "connection.h"

#include <QSqlError>
#include <QSqlQuery>
#include <utility>

namespace {
bool fail(QString *error, const QString &message) { if (error) *error = message; return false; }
void bindId(QSqlQuery &query, const QString &placeholder, qint64 id)
{
    query.bindValue(placeholder, static_cast<int>(id));
}
}

bool VehicleRepository::load(QSqlQueryModel *model, const VehicleFilters &filters, QString *error) const
{
    if (!DatabaseConnection::isOpen()) return fail(error, QStringLiteral("Oracle is not connected."));
    // Column names cannot be bound, so only known columns may reach the ORDER BY clause.
    static const QStringList sortable{QStringLiteral("registration_no"), QStringLiteral("make"), QStringLiteral("model"),
        QStringLiteral("category"), QStringLiteral("model_year"), QStringLiteral("daily_rate"), QStringLiteral("mileage_km"),
        QStringLiteral("fuel_type"), QStringLiteral("transmission"), QStringLiteral("seat_count"), QStringLiteral("condition_status")};
    QStringList order;
    for (const auto &entry : filters.sortOrder)
        if (sortable.contains(entry.first)) order.append(entry.first + (entry.second ? QStringLiteral(" ASC") : QStringLiteral(" DESC")));
    order.append(QStringLiteral("registration_no"));
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT vehicle_id, registration_no, make, model, category, model_year, daily_rate, mileage_km, "
        "fuel_type, transmission, seat_count, condition_status, is_active "
        "FROM vehicle WHERE (:s1 IS NULL OR UPPER(registration_no) LIKE :s2 OR UPPER(make) LIKE :s3 OR UPPER(model) LIKE :s4) "
        "AND (:c1='ALL' OR category=:c2) AND (:d1='ALL' OR condition_status=:d2) "
        "AND (:a1='ALL' OR is_active=:a2) AND (:f1='ALL' OR fuel_type=:f2) AND (:t1='ALL' OR transmission=:t2) "
        "AND (:y1=0 OR model_year>=:y2) AND (:z1=0 OR model_year<=:z2) AND seat_count>=:n1 AND (:p1=0 OR daily_rate<=:p2) "
        "ORDER BY ") + order.join(QStringLiteral(", ")));
    const QString text = filters.search.simplified();
    const QString filter = text.isEmpty() ? QString() : QStringLiteral("%") + text.toUpper() + QStringLiteral("%");
    query.bindValue(QStringLiteral(":s1"), filter.isEmpty() ? QVariant() : QVariant(filter));
    query.bindValue(QStringLiteral(":s2"), filter); query.bindValue(QStringLiteral(":s3"), filter); query.bindValue(QStringLiteral(":s4"), filter);
    query.bindValue(QStringLiteral(":c1"), filters.category); query.bindValue(QStringLiteral(":c2"), filters.category);
    query.bindValue(QStringLiteral(":d1"), filters.condition); query.bindValue(QStringLiteral(":d2"), filters.condition);
    query.bindValue(QStringLiteral(":a1"), filters.activity); query.bindValue(QStringLiteral(":a2"), filters.activity);
    query.bindValue(QStringLiteral(":f1"), filters.fuel); query.bindValue(QStringLiteral(":f2"), filters.fuel);
    query.bindValue(QStringLiteral(":t1"), filters.transmission); query.bindValue(QStringLiteral(":t2"), filters.transmission);
    query.bindValue(QStringLiteral(":y1"), filters.yearFrom); query.bindValue(QStringLiteral(":y2"), filters.yearFrom);
    query.bindValue(QStringLiteral(":z1"), filters.yearTo); query.bindValue(QStringLiteral(":z2"), filters.yearTo);
    query.bindValue(QStringLiteral(":n1"), filters.minimumSeats);
    query.bindValue(QStringLiteral(":p1"), filters.maximumRate); query.bindValue(QStringLiteral(":p2"), filters.maximumRate);
    if (!query.exec()) return fail(error, DatabaseConnection::describe(query.lastError()));
    const QStringList headings{QStringLiteral("ID"),QStringLiteral("Registration"),QStringLiteral("Make"),QStringLiteral("Model"),QStringLiteral("Category"),QStringLiteral("Year"),QStringLiteral("Daily rate (TND)"),QStringLiteral("Mileage (km)"),QStringLiteral("Fuel"),QStringLiteral("Transmission"),QStringLiteral("Seats"),QStringLiteral("Condition"),QStringLiteral("Active")};
    model->setQuery(std::move(query));
    if (model->lastError().isValid()) return fail(error, DatabaseConnection::describe(model->lastError()));
    for (int i=0; i<headings.size(); ++i) model->setHeaderData(i, Qt::Horizontal, headings.at(i));
    return true;
}

QList<int> VehicleRepository::modelYears() const
{
    QList<int> years;
    QSqlQuery query(DatabaseConnection::database());
    if (query.exec(QStringLiteral("SELECT DISTINCT model_year FROM vehicle ORDER BY 1 DESC")))
        while (query.next()) years.append(query.value(0).toInt());
    return years;
}

QVariantMap VehicleRepository::find(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT registration_no,make,model,category,model_year,daily_rate,mileage_km,fuel_type,transmission,seat_count,condition_status,description,is_active FROM vehicle WHERE vehicle_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec()) { fail(error, DatabaseConnection::describe(query.lastError())); return {}; }
    if (!query.next()) { fail(error, QStringLiteral("Vehicle not found.")); return {}; }
    const QStringList keys{QStringLiteral("registration_no"),QStringLiteral("make"),QStringLiteral("model"),QStringLiteral("category"),QStringLiteral("model_year"),QStringLiteral("daily_rate"),QStringLiteral("mileage_km"),QStringLiteral("fuel_type"),QStringLiteral("transmission"),QStringLiteral("seat_count"),QStringLiteral("condition_status"),QStringLiteral("description"),QStringLiteral("is_active")};
    QVariantMap result;
    for (int i=0; i<keys.size(); ++i) result.insert(keys.at(i), query.value(i));
    return result;
}

bool VehicleRepository::save(const QVariantMap &values, qint64 id, QString *error, qint64 *savedId, QString *field) const
{
    QSqlDatabase db=DatabaseConnection::database();
    if (!db.transaction()) return fail(error,DatabaseConnection::describe(db.lastError()));
    QSqlQuery query(db);
    if (id>0) {
        query.prepare(QStringLiteral("UPDATE vehicle SET registration_no=:registration,make=:make,model=:model,category=:category,model_year=:year,daily_rate=:rate,mileage_km=:mileage,fuel_type=:fuel,transmission=:transmission,seat_count=:seats,condition_status=:condition,description=:description WHERE vehicle_id=:id"));
        bindId(query, QStringLiteral(":id"),id);
    } else {
        query.prepare(QStringLiteral("INSERT INTO vehicle(registration_no,make,model,category,model_year,daily_rate,mileage_km,fuel_type,transmission,seat_count,condition_status,description) VALUES(:registration,:make,:model,:category,:year,:rate,:mileage,:fuel,:transmission,:seats,:condition,:description)"));
    }
    query.bindValue(QStringLiteral(":registration"),values.value("registration_no")); query.bindValue(QStringLiteral(":make"),values.value("make"));
    query.bindValue(QStringLiteral(":model"),values.value("model")); query.bindValue(QStringLiteral(":category"),values.value("category"));
    query.bindValue(QStringLiteral(":year"),values.value("model_year")); query.bindValue(QStringLiteral(":rate"),values.value("daily_rate"));
    query.bindValue(QStringLiteral(":mileage"),values.value("mileage_km")); query.bindValue(QStringLiteral(":fuel"),values.value("fuel_type"));
    query.bindValue(QStringLiteral(":transmission"),values.value("transmission")); query.bindValue(QStringLiteral(":seats"),values.value("seat_count"));
    query.bindValue(QStringLiteral(":condition"),values.value("condition_status")); query.bindValue(QStringLiteral(":description"),values.value("description"));
    if (!query.exec()) {
        const QSqlError failure = query.lastError();
        db.rollback();
        if (failure.databaseText().contains(QStringLiteral("UQ_VEHICLE_REGISTRATION"), Qt::CaseInsensitive)) {
            if (field) *field = QStringLiteral("registration_no");
            return fail(error, QStringLiteral("Another vehicle already uses registration %1.").arg(values.value("registration_no").toString()));
        }
        return fail(error, DatabaseConnection::describe(failure));
    }
    if (id > 0 && query.numRowsAffected() == 0) { db.rollback(); return fail(error, QStringLiteral("This vehicle no longer exists in Oracle. Nothing was saved.")); }
    qint64 resultId = id;
    if (id <= 0) {
        query.finish();
        QSqlQuery idQuery(db);
        idQuery.prepare(QStringLiteral("SELECT vehicle_id FROM vehicle WHERE registration_no=:registration"));
        idQuery.bindValue(QStringLiteral(":registration"), values.value("registration_no"));
        if (!idQuery.exec() || !idQuery.next()) {
            const QString message = DatabaseConnection::describe(idQuery.lastError()).isEmpty() ? QStringLiteral("Could not read the new vehicle ID.") : DatabaseConnection::describe(idQuery.lastError());
            db.rollback();
            return fail(error, message);
        }
        resultId = idQuery.value(0).toLongLong();
        idQuery.finish();
    }
    if (!db.commit()) { const QString message=DatabaseConnection::describe(db.lastError()); db.rollback(); return fail(error,message); }
    if (savedId) *savedId = resultId;
    return true;
}

int VehicleRepository::historyCount(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT (SELECT COUNT(*) FROM reservation WHERE vehicle_id=:r)+(SELECT COUNT(*) FROM maintenance WHERE vehicle_id=:m)+(SELECT COUNT(*) FROM incident WHERE vehicle_id=:i) FROM dual"));
    bindId(query, QStringLiteral(":r"), id); bindId(query, QStringLiteral(":m"), id); bindId(query, QStringLiteral(":i"), id);
    if (!query.exec() || !query.next()) { fail(error, DatabaseConnection::describe(query.lastError())); return -1; }
    return query.value(0).toInt();
}

bool VehicleRepository::archiveOrDelete(qint64 id, QString *message, QString *error) const
{
    QSqlDatabase db=DatabaseConnection::database();
    if (!db.transaction()) return fail(error,DatabaseConnection::describe(db.lastError()));
    QSqlQuery counts(db);
    counts.prepare(QStringLiteral("SELECT (SELECT COUNT(*) FROM reservation WHERE vehicle_id=:r)+(SELECT COUNT(*) FROM maintenance WHERE vehicle_id=:m)+(SELECT COUNT(*) FROM incident WHERE vehicle_id=:i) FROM dual"));
    bindId(counts,QStringLiteral(":r"),id); bindId(counts,QStringLiteral(":m"),id); bindId(counts,QStringLiteral(":i"),id);
    if (!counts.exec() || !counts.next()) { db.rollback(); return fail(error,DatabaseConnection::describe(counts.lastError())); }
    const bool keepHistory=counts.value(0).toInt()>0;
    QSqlQuery query(db);
    query.prepare(keepHistory ? QStringLiteral("UPDATE vehicle SET is_active='N' WHERE vehicle_id=:id") : QStringLiteral("DELETE FROM vehicle WHERE vehicle_id=:id"));
    bindId(query,QStringLiteral(":id"),id);
    if (!query.exec()) { const QString messageText=DatabaseConnection::describe(query.lastError()); db.rollback(); return fail(error,messageText); }
    if (query.numRowsAffected() == 0) { db.rollback(); return fail(error, QStringLiteral("This vehicle no longer exists in Oracle.")); }
    if (!db.commit()) { const QString messageText=DatabaseConnection::describe(db.lastError()); db.rollback(); return fail(error,messageText); }
    if (message) *message=keepHistory ? QStringLiteral("Vehicle archived; all history was retained.") : QStringLiteral("Vehicle deleted.");
    return true;
}

bool VehicleRepository::restore(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE vehicle SET is_active='Y' WHERE vehicle_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec()) return fail(error, DatabaseConnection::describe(query.lastError()));
    return query.numRowsAffected() > 0 || fail(error, QStringLiteral("This vehicle no longer exists in Oracle."));
}

bool VehicleRepository::available(qint64 id, const QDate &start, const QDate &end, QString *reason) const
{
    if (!start.isValid() || !end.isValid() || start>=end) { if(reason)*reason=QStringLiteral("End date must be after start date."); return false; }
    QSqlQuery vehicle(DatabaseConnection::database()); vehicle.prepare(QStringLiteral("SELECT condition_status,is_active FROM vehicle WHERE vehicle_id=:id")); bindId(vehicle,QStringLiteral(":id"),id);
    if (!vehicle.exec() || !vehicle.next()) { if(reason)*reason=DatabaseConnection::describe(vehicle.lastError()).isEmpty()?QStringLiteral("Vehicle not found."):DatabaseConnection::describe(vehicle.lastError()); return false; }
    if (vehicle.value(0).toString()!=QStringLiteral("OPERATIONAL") || vehicle.value(1).toString()!=QStringLiteral("Y")) { if(reason)*reason=QStringLiteral("Vehicle is inactive or out of service."); return false; }
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT (SELECT COUNT(*) FROM reservation WHERE vehicle_id=:rv AND status IN ('PENDING','CONFIRMED','ACTIVE') AND start_date<:re AND end_date>:rs)+(SELECT COUNT(*) FROM maintenance WHERE vehicle_id=:mv AND status IN ('SCHEDULED','IN_PROGRESS') AND NVL(actual_start,planned_start)<:me AND CASE WHEN status='IN_PROGRESS' AND actual_end IS NULL THEN DATE '9999-12-31' ELSE NVL(actual_end,planned_end) END>:ms) FROM dual"));
    bindId(query,QStringLiteral(":rv"),id); query.bindValue(QStringLiteral(":re"),end); query.bindValue(QStringLiteral(":rs"),start);
    bindId(query,QStringLiteral(":mv"),id); query.bindValue(QStringLiteral(":me"),end); query.bindValue(QStringLiteral(":ms"),start);
    if (!query.exec() || !query.next()) { if(reason)*reason=DatabaseConnection::describe(query.lastError()); return false; }
    if (query.value(0).toInt()>0) { if(reason)*reason=QStringLiteral("A reservation or blocking maintenance overlaps these dates."); return false; }
    return true;
}

bool VehicleRepository::history(qint64 id,QSqlQueryModel *reservations,QSqlQueryModel *maintenance,QSqlQueryModel *incidents,QString *error) const
{
    const auto run = [id, error](QSqlQueryModel *model, const QString &sql, const QStringList &headings) {
        QSqlQuery query(DatabaseConnection::database());
        query.prepare(sql);
        bindId(query, QStringLiteral(":id"), id);
        if (!query.exec()) return fail(error, DatabaseConnection::describe(query.lastError()));
        model->setQuery(std::move(query));
        for (int i = 0; i < headings.size(); ++i) model->setHeaderData(i, Qt::Horizontal, headings.at(i));
        return true;
    };
    return run(reservations, QStringLiteral(
                   "SELECT r.reservation_code, c.first_name||' '||c.last_name, TO_CHAR(r.start_date,'YYYY-MM-DD'), TO_CHAR(r.end_date,'YYYY-MM-DD'), "
                   "r.status, r.total_price FROM reservation r JOIN customer c ON c.customer_id=r.customer_id "
                   "WHERE r.vehicle_id=:id ORDER BY r.start_date DESC"),
               {QStringLiteral("Reservation"), QStringLiteral("Customer"), QStringLiteral("Start"), QStringLiteral("End"), QStringLiteral("Status"), QStringLiteral("Total (TND)")})
        && run(maintenance, QStringLiteral(
                   "SELECT m.summary, m.work_type, m.status, TO_CHAR(m.planned_start,'YYYY-MM-DD'), TO_CHAR(m.planned_end,'YYYY-MM-DD'), p.provider_name, m.cost "
                   "FROM maintenance m LEFT JOIN service_provider p ON p.provider_id=m.provider_id "
                   "WHERE m.vehicle_id=:id ORDER BY m.planned_start DESC"),
               {QStringLiteral("Work"), QStringLiteral("Type"), QStringLiteral("Status"), QStringLiteral("Planned start"), QStringLiteral("Planned end"), QStringLiteral("Provider"), QStringLiteral("Cost (TND)")})
        && run(incidents, QStringLiteral(
                   "SELECT TO_CHAR(occurred_at,'YYYY-MM-DD HH24:MI'), category, severity, status, estimated_cost, description "
                   "FROM incident WHERE vehicle_id=:id ORDER BY occurred_at DESC"),
               {QStringLiteral("Occurred"), QStringLiteral("Category"), QStringLiteral("Severity"), QStringLiteral("Status"), QStringLiteral("Estimated cost (TND)"), QStringLiteral("Description")});
}

bool VehicleRepository::summary(int *total,int *operational,int *service,QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if(!query.exec(QStringLiteral("SELECT COUNT(*),SUM(CASE WHEN is_active='Y' AND condition_status='OPERATIONAL' THEN 1 ELSE 0 END),SUM(CASE WHEN is_active='Y' AND condition_status<>'OPERATIONAL' THEN 1 ELSE 0 END) FROM vehicle")))return fail(error,DatabaseConnection::describe(query.lastError()));
    if(!query.next())return fail(error,DatabaseConnection::describe(query.lastError()));
    if(total) *total=query.value(0).toInt();
    if(operational) *operational=query.value(1).toInt();
    if(service) *service=query.value(2).toInt();
    return true;
}
