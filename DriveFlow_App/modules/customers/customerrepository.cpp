#include "customerrepository.h"
#include "connection.h"

#include <QDate>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <utility>

namespace {
bool fail(QString *error, const QString &message) { if (error) *error = message; return false; }
bool fail(QString *error, const QSqlError &failure) { return fail(error, DatabaseConnection::describe(failure)); }

void bindId(QSqlQuery &query, const QString &placeholder, qint64 id)
{
    query.bindValue(placeholder, static_cast<int>(id));
}

QVariant textOrNull(const QVariant &value)
{
    const QString text = value.toString();
    return text.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(text);
}

// LIKE pattern that treats % and _ typed by the user as ordinary characters.
QString containsPattern(QString text)
{
    text = text.simplified().toUpper();
    text.replace('!', QStringLiteral("!!")).replace('%', QStringLiteral("!%")).replace('_', QStringLiteral("!_"));
    return '%' + text + '%';
}

QString licenceStatusSql()
{
    return QStringLiteral("CASE WHEN licence_expiry<TRUNC(SYSDATE) THEN 'EXPIRED' "
                          "WHEN licence_expiry<=TRUNC(SYSDATE)+%1 THEN 'EXPIRING SOON' ELSE 'VALID' END")
        .arg(CustomerRepository::ExpiryAlertDays);
}

void setHeadings(QSqlQueryModel *model, const QStringList &headings)
{
    for (int i = 0; i < headings.size(); ++i) model->setHeaderData(i, Qt::Horizontal, headings.at(i));
}
}

bool CustomerRepository::findCustomers(QSqlQueryModel *model, const CustomerFilters &filters, QString *error) const
{
    if (!DatabaseConnection::isOpen()) return fail(error, QStringLiteral("Oracle is not connected."));
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT customer_id, last_name, first_name, phone, email, licence_number, licence_country, "
        "TO_CHAR(licence_expiry,'YYYY-MM-DD'), licence_status, TO_CHAR(registered_at,'YYYY-MM-DD'), is_active "
        "FROM (SELECT c.*, %1 licence_status FROM customer c) "
        "WHERE UPPER(last_name||' '||first_name||' '||last_name||' '||phone||' '||email||' '||licence_number) LIKE :s ESCAPE '!' "
        "AND (:l1='ALL' OR licence_status=:l2) AND (:c1='ALL' OR licence_country=:c2) "
        "AND (:a1='ALL' OR is_active=:a2) ORDER BY UPPER(last_name), UPPER(first_name), customer_id").arg(licenceStatusSql()));
    query.bindValue(QStringLiteral(":s"), containsPattern(filters.search));
    query.bindValue(QStringLiteral(":l1"), filters.licenceStatus); query.bindValue(QStringLiteral(":l2"), filters.licenceStatus);
    query.bindValue(QStringLiteral(":c1"), filters.country); query.bindValue(QStringLiteral(":c2"), filters.country);
    query.bindValue(QStringLiteral(":a1"), filters.activity); query.bindValue(QStringLiteral(":a2"), filters.activity);
    if (!query.exec()) return fail(error, query.lastError());
    model->setQuery(std::move(query));
    if (model->lastError().isValid()) return fail(error, model->lastError());
    setHeadings(model, {QStringLiteral("ID"), QStringLiteral("Last name"), QStringLiteral("First name"), QStringLiteral("Phone"),
                        QStringLiteral("E-mail"), QStringLiteral("Licence number"), QStringLiteral("Country"), QStringLiteral("Licence expiry"),
                        QStringLiteral("Licence status"), QStringLiteral("Registered"), QStringLiteral("Active")});
    return true;
}

QVariantMap CustomerRepository::find(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT first_name, last_name, email, phone, address, licence_number, licence_country, "
        "TO_CHAR(licence_expiry,'YYYY-MM-DD'), TO_CHAR(registered_at,'YYYY-MM-DD'), is_active "
        "FROM customer WHERE customer_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec()) { fail(error, query.lastError()); return {}; }
    if (!query.next()) { fail(error, QStringLiteral("This customer no longer exists in Oracle.")); return {}; }
    const QStringList keys{QStringLiteral("first_name"), QStringLiteral("last_name"), QStringLiteral("email"), QStringLiteral("phone"),
                           QStringLiteral("address"), QStringLiteral("licence_number"), QStringLiteral("licence_country"),
                           QStringLiteral("licence_expiry"), QStringLiteral("registered_at"), QStringLiteral("is_active")};
    QVariantMap result;
    for (int i = 0; i < keys.size(); ++i) result.insert(keys.at(i), query.value(i).toString());
    result.insert(QStringLiteral("licence_expiry"), QDate::fromString(query.value(7).toString(), Qt::ISODate));
    return result;
}

bool CustomerRepository::saveCustomer(const QVariantMap &values, qint64 id, QString *error, qint64 *savedId, QString *field) const
{
    QSqlDatabase db = DatabaseConnection::database();
    if (!db.transaction()) return fail(error, db.lastError());
    QSqlQuery query(db);
    if (id > 0) {
        query.prepare(QStringLiteral(
            "UPDATE customer SET first_name=:first_name, last_name=:last_name, email=:email, phone=:phone, address=:address, "
            "licence_number=:licence_number, licence_country=:licence_country, licence_expiry=:licence_expiry WHERE customer_id=:id"));
        bindId(query, QStringLiteral(":id"), id);
    } else {
        query.prepare(QStringLiteral(
            "INSERT INTO customer(first_name, last_name, email, phone, address, licence_number, licence_country, licence_expiry) "
            "VALUES(:first_name, :last_name, :email, :phone, :address, :licence_number, :licence_country, :licence_expiry)"));
    }
    for (const char *key : {"first_name", "last_name", "email", "phone", "address", "licence_number", "licence_country"})
        query.bindValue(QLatin1Char(':') + QLatin1String(key), textOrNull(values.value(QLatin1String(key))));
    query.bindValue(QStringLiteral(":licence_expiry"), values.value("licence_expiry").toDate());
    if (!query.exec()) {
        const QSqlError failure = query.lastError();
        db.rollback();
        if (failure.databaseText().contains(QStringLiteral("UQ_CUSTOMER_LICENCE"), Qt::CaseInsensitive)) {
            if (field) *field = QStringLiteral("licence_number");
            return fail(error, QStringLiteral("Another customer already uses licence %1.").arg(values.value("licence_number").toString()));
        }
        return fail(error, failure);
    }
    qint64 resultId = id;
    if (id > 0) {
        if (query.numRowsAffected() == 0) {
            db.rollback();
            return fail(error, QStringLiteral("This customer no longer exists in Oracle. Nothing was saved."));
        }
    } else {
        query.finish();
        QSqlQuery idQuery(db);
        idQuery.prepare(QStringLiteral("SELECT customer_id FROM customer WHERE licence_number=:licence"));
        idQuery.bindValue(QStringLiteral(":licence"), values.value("licence_number"));
        if (!idQuery.exec() || !idQuery.next()) {
            const QSqlError failure = idQuery.lastError();
            db.rollback();
            return failure.isValid() ? fail(error, failure) : fail(error, QStringLiteral("Could not read the new customer ID."));
        }
        resultId = idQuery.value(0).toLongLong();
    }
    if (!db.commit()) { const QSqlError failure = db.lastError(); db.rollback(); return fail(error, failure); }
    if (savedId) *savedId = resultId;
    return true;
}

int CustomerRepository::historyCount(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM reservation WHERE customer_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec() || !query.next()) { fail(error, query.lastError()); return -1; }
    return query.value(0).toInt();
}

bool CustomerRepository::archiveOrDelete(qint64 id, QString *message, QString *error) const
{
    QSqlDatabase db = DatabaseConnection::database();
    if (!db.transaction()) return fail(error, db.lastError());
    QSqlQuery count(db);
    count.prepare(QStringLiteral("SELECT COUNT(*) FROM reservation WHERE customer_id=:id"));
    bindId(count, QStringLiteral(":id"), id);
    if (!count.exec() || !count.next()) { const QSqlError failure = count.lastError(); db.rollback(); return fail(error, failure); }
    const bool keepHistory = count.value(0).toInt() > 0;
    count.finish();
    QSqlQuery query(db);
    query.prepare(keepHistory ? QStringLiteral("UPDATE customer SET is_active='N' WHERE customer_id=:id")
                              : QStringLiteral("DELETE FROM customer WHERE customer_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec()) { const QSqlError failure = query.lastError(); db.rollback(); return fail(error, failure); }
    if (query.numRowsAffected() == 0) { db.rollback(); return fail(error, QStringLiteral("This customer no longer exists in Oracle.")); }
    if (!db.commit()) { const QSqlError failure = db.lastError(); db.rollback(); return fail(error, failure); }
    if (message) *message = keepHistory ? QStringLiteral("Customer archived; the reservation history was retained.") : QStringLiteral("Customer deleted.");
    return true;
}

bool CustomerRepository::restore(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE customer SET is_active='Y' WHERE customer_id=:id"));
    bindId(query, QStringLiteral(":id"), id);
    if (!query.exec()) return fail(error, query.lastError());
    return query.numRowsAffected() > 0 || fail(error, QStringLiteral("This customer no longer exists in Oracle."));
}

bool CustomerRepository::rentalHistory(qint64 id, QSqlQueryModel *reservations, QSqlQueryModel *rentals, QString *error) const
{
    QSqlQuery all(DatabaseConnection::database());
    all.prepare(QStringLiteral(
        "SELECT r.reservation_code, v.make||' '||v.model||' ('||v.registration_no||')', TO_CHAR(r.start_date,'YYYY-MM-DD'), "
        "TO_CHAR(r.end_date,'YYYY-MM-DD'), r.status, r.agreed_daily_rate, r.total_price "
        "FROM reservation r JOIN vehicle v ON v.vehicle_id=r.vehicle_id WHERE r.customer_id=:id ORDER BY r.start_date DESC"));
    bindId(all, QStringLiteral(":id"), id);
    if (!all.exec()) return fail(error, all.lastError());
    reservations->setQuery(std::move(all));
    setHeadings(reservations, {QStringLiteral("Reservation"), QStringLiteral("Vehicle"), QStringLiteral("Start"), QStringLiteral("End"),
                               QStringLiteral("Status"), QStringLiteral("Daily rate (TND)"), QStringLiteral("Total (TND)")});

    // A rental is a reservation whose vehicle was actually handed over.
    QSqlQuery started(DatabaseConnection::database());
    started.prepare(QStringLiteral(
        "SELECT r.reservation_code, v.make||' '||v.model||' ('||v.registration_no||')', r.status, "
        "TO_CHAR(r.actual_pickup_at,'YYYY-MM-DD HH24:MI'), TO_CHAR(r.actual_return_at,'YYYY-MM-DD HH24:MI'), r.total_price "
        "FROM reservation r JOIN vehicle v ON v.vehicle_id=r.vehicle_id "
        "WHERE r.customer_id=:id AND r.status IN ('ACTIVE','COMPLETED') ORDER BY r.start_date DESC"));
    bindId(started, QStringLiteral(":id"), id);
    if (!started.exec()) return fail(error, started.lastError());
    rentals->setQuery(std::move(started));
    setHeadings(rentals, {QStringLiteral("Reservation"), QStringLiteral("Vehicle"), QStringLiteral("Status"), QStringLiteral("Picked up"),
                          QStringLiteral("Returned"), QStringLiteral("Total (TND)")});
    return true;
}

bool CustomerRepository::findSimilar(const QVariantMap &values, qint64 excludedId, QList<QVariantMap> *matches, QString *error) const
{
    static const QRegularExpression notDigit(QStringLiteral("[^0-9]"));
    static const QRegularExpression notAlphanumeric(QStringLiteral("[^A-Z0-9]"));
    // Punctuation and the country prefix are ignored: "+216 20 123 456" equals "20123456".
    const QString phone = values.value("phone").toString().remove(notDigit).right(8);
    const QString licence = values.value("licence_number").toString().toUpper().remove(notAlphanumeric);
    const QString email = values.value("email").toString().toUpper();
    const QString first = values.value("first_name").toString().toUpper();
    const QString last = values.value("last_name").toString().toUpper();

    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT * FROM (SELECT customer_id, first_name||' '||last_name, is_active, "
        "CASE WHEN REGEXP_REPLACE(UPPER(licence_number),'[^A-Z0-9]','')=:licence THEN 1 ELSE 0 END same_licence, "
        "CASE WHEN SUBSTR('00000000'||REGEXP_REPLACE(phone,'[^0-9]',''),-8)=:phone THEN 1 ELSE 0 END same_phone, "
        "CASE WHEN UPPER(email)=:email THEN 1 ELSE 0 END same_email, "
        "CASE WHEN UPPER(first_name)=:first AND UPPER(last_name)=:last THEN 1 ELSE 0 END same_name "
        "FROM customer WHERE customer_id<>:id) "
        "WHERE same_licence+same_phone+same_email+same_name>0 ORDER BY same_licence DESC, customer_id"));
    query.bindValue(QStringLiteral(":licence"), licence);
    query.bindValue(QStringLiteral(":phone"), phone);
    query.bindValue(QStringLiteral(":email"), textOrNull(email));
    query.bindValue(QStringLiteral(":first"), first);
    query.bindValue(QStringLiteral(":last"), last);
    bindId(query, QStringLiteral(":id"), excludedId);
    if (!query.exec()) return fail(error, query.lastError());
    while (query.next()) {
        matches->append({{"id", query.value(0)}, {"name", query.value(1)}, {"is_active", query.value(2)},
                         {"same_licence", query.value(3).toInt() == 1}, {"same_phone", query.value(4).toInt() == 1},
                         {"same_email", query.value(5).toInt() == 1}, {"same_name", query.value(6).toInt() == 1}});
    }
    return true;
}

bool CustomerRepository::licenceAlerts(QSqlQueryModel *model, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral(
            "SELECT last_name||' '||first_name, phone, licence_number, TO_CHAR(licence_expiry,'YYYY-MM-DD'), "
            "licence_status, TRUNC(licence_expiry)-TRUNC(SYSDATE) FROM (SELECT c.*, %1 licence_status FROM customer c) "
            "WHERE is_active='Y' AND licence_status<>'VALID' ORDER BY licence_expiry").arg(licenceStatusSql())))
        return fail(error, query.lastError());
    model->setQuery(std::move(query));
    setHeadings(model, {QStringLiteral("Customer"), QStringLiteral("Phone"), QStringLiteral("Licence number"), QStringLiteral("Expiry"),
                        QStringLiteral("Status"), QStringLiteral("Days left")});
    return true;
}

bool CustomerRepository::summary(int *active, int *expiring, int *expired, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral(
            "SELECT COUNT(*), SUM(CASE WHEN licence_status='EXPIRING SOON' THEN 1 ELSE 0 END), "
            "SUM(CASE WHEN licence_status='EXPIRED' THEN 1 ELSE 0 END) "
            "FROM (SELECT %1 licence_status FROM customer WHERE is_active='Y')").arg(licenceStatusSql())) || !query.next())
        return fail(error, query.lastError());
    *active = query.value(0).toInt();
    *expiring = query.value(1).toInt();
    *expired = query.value(2).toInt();
    return true;
}

QStringList CustomerRepository::countries() const
{
    QStringList result;
    QSqlQuery query(DatabaseConnection::database());
    if (query.exec(QStringLiteral("SELECT DISTINCT licence_country FROM customer ORDER BY 1")))
        while (query.next()) result.append(query.value(0).toString());
    return result;
}
