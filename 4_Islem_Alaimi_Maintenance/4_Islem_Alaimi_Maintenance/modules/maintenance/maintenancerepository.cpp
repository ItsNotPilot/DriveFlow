#include "maintenancerepository.h"
#include "connection.h"
#include "modules/shared/recordpage.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <utility>

namespace {
const QString Changed = QStringLiteral("Someone else has just changed this record. Nothing was saved. Refresh and try again.");

bool fail(QString *error, const QString &message) { *error = message; return false; }
bool fail(QString *error, const QSqlError &failure) { return fail(error, DatabaseConnection::describe(failure)); }

void bindId(QSqlQuery &query, const char *placeholder, qint64 id)
{
    query.bindValue(QLatin1String(placeholder), static_cast<int>(id));
}

// Empty values are stored as NULL.
void bindNumber(QSqlQuery &query, const char *placeholder, const QVariant &value, bool zeroIsNull = false)
{
    const bool empty = value.isNull() || value.toString().isEmpty() || (zeroIsNull && value.toLongLong() == 0);
    query.bindValue(QLatin1String(placeholder), empty ? QVariant(QMetaType::fromType<int>()) : QVariant(value.toInt()));
}

void bindText(QSqlQuery &query, const char *placeholder, const QVariant &value)
{
    const QString text = value.toString().trimmed();
    query.bindValue(QLatin1String(placeholder), text.isEmpty() ? QVariant(QMetaType::fromType<QString>()) : QVariant(text));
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
    static const QStringList dates = {QStringLiteral("planned_start"), QStringLiteral("planned_end"), QStringLiteral("actual_start"), QStringLiteral("actual_end")};
    QVariantMap row;
    const QSqlRecord record = query.record();
    for (int i = 0; i < record.count(); ++i) {
        const QString name = record.fieldName(i).toLower();
        // An empty number would otherwise read as 0.
        const QVariant value = query.isNull(i) ? QVariant() : query.value(i);
        if (dates.contains(name)) row.insert(name, QDate::fromString(value.toString(), Qt::ISODate));
        else if (name == QStringLiteral("occurred_at")) row.insert(name, QDateTime::fromString(value.toString(), QStringLiteral("yyyy-MM-dd HH:mm")));
        else row.insert(name, value);
    }
    return row;
}

QVariantMap one(const QString &sql, qint64 id, QString *error)
{
    QSqlQuery query(DatabaseConnection::database());
    query.setForwardOnly(true);
    query.prepare(sql);
    bindId(query, ":id", id);
    if (!query.exec()) { fail(error, query.lastError()); return {}; }
    if (!query.next()) { fail(error, QStringLiteral("This record no longer exists in Oracle.")); return {}; }
    return currentRow(query);
}

QList<QVariantMap> many(QSqlQuery &query, QString *error)
{
    QList<QVariantMap> rows;
    if (!query.exec()) { fail(error, query.lastError()); return rows; }
    while (query.next()) rows.append(currentRow(query));
    return rows;
}

bool nextId(const QString &sequence, qint64 *id, QString *error)
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral("SELECT %1.NEXTVAL FROM dual").arg(sequence)) || !query.next()) return fail(error, query.lastError());
    *id = query.value(0).toLongLong();
    return true;
}

bool execute(QSqlQuery &query, QString *error)
{
    return query.exec() || fail(error, query.lastError());
}

bool executeOnOne(QSqlQuery &query, QString *error)
{
    return execute(query, error) && (query.numRowsAffected() > 0 || fail(error, Changed));
}

bool fill(QSqlQueryModel *model, QSqlQuery &query, const QStringList &headings, QString *error)
{
    if (!query.exec()) return fail(error, query.lastError());
    model->setQuery(std::move(query));
    if (model->lastError().isValid()) return fail(error, model->lastError());
    setHeadings(model, headings);
    return true;
}

// Alerts by date and by mileage. Planned end dates are exclusive: on that day the vehicle should be back.
// A completed service with a "next due" mileage raises an alert until newer preventive work exists.
const QString Attention = QStringLiteral(
    "CASE WHEN m.status='SCHEDULED' AND m.planned_start<TRUNC(SYSDATE) THEN 'START OVERDUE' "
    "WHEN m.status='IN_PROGRESS' AND m.planned_end<=TRUNC(SYSDATE) THEN 'FINISH OVERDUE' "
    "WHEN m.status='SCHEDULED' AND m.due_mileage_km<=v.mileage_km THEN 'MILEAGE OVERDUE' "
    "WHEN m.status='SCHEDULED' AND m.planned_start<=TRUNC(SYSDATE)+14 THEN 'DATE UPCOMING' "
    "WHEN m.status='SCHEDULED' AND m.due_mileage_km<=v.mileage_km+1000 THEN 'MILEAGE UPCOMING' "
    "WHEN m.status='COMPLETED' AND v.is_active='Y' AND m.due_mileage_km<=v.mileage_km+1000 AND NOT EXISTS ("
    "SELECT 1 FROM maintenance n WHERE n.vehicle_id=m.vehicle_id AND n.maintenance_id<>m.maintenance_id AND n.work_type='PREVENTIVE' "
    "AND (n.status IN ('SCHEDULED','IN_PROGRESS') OR (n.status='COMPLETED' AND n.actual_end>m.actual_end))) "
    "THEN CASE WHEN m.due_mileage_km<=v.mileage_km THEN 'SERVICE OVERDUE' ELSE 'SERVICE UPCOMING' END END");
}

// ---- Maintenance work ----

bool MaintenanceRepository::findWork(QSqlQueryModel *model, const WorkFilters &filters, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT * FROM (SELECT m.maintenance_id, m.vehicle_id, v.registration_no, m.status, %1 attention, m.work_type, m.summary, "
        "TO_CHAR(m.planned_start,'YYYY-MM-DD') planned_start, TO_CHAR(m.planned_end,'YYYY-MM-DD') planned_end, "
        "TO_CHAR(m.actual_start,'YYYY-MM-DD') actual_start, TO_CHAR(m.actual_end,'YYYY-MM-DD') actual_end, "
        "p.provider_name, m.service_mileage_km, m.due_mileage_km, m.cost, v.make||' '||v.model vehicle "
        "FROM maintenance m JOIN vehicle v ON v.vehicle_id=m.vehicle_id LEFT JOIN service_provider p ON p.provider_id=m.provider_id) "
        "WHERE UPPER(registration_no||' '||vehicle||' '||summary||' '||provider_name) LIKE :s ESCAPE '!' "
        "AND (:f1='ALL' OR status=:f2 OR (:f3='ALERT' AND attention IS NOT NULL)) AND (:t1='ALL' OR work_type=:t2) "
        "ORDER BY DECODE(status,'IN_PROGRESS',1,'SCHEDULED',2,3), planned_start DESC, maintenance_id").arg(Attention));
    query.bindValue(QStringLiteral(":s"), containsPattern(filters.search));
    for (const char *name : {":f1", ":f2", ":f3"}) query.bindValue(QLatin1String(name), filters.status);
    for (const char *name : {":t1", ":t2"}) query.bindValue(QLatin1String(name), filters.type);
    return fill(model, query, {QStringLiteral("ID"), QStringLiteral("Vehicle ID"), QStringLiteral("Registration"), QStringLiteral("Status"), QStringLiteral("Attention"),
                               QStringLiteral("Type"), QStringLiteral("Work"), QStringLiteral("Planned start"), QStringLiteral("Planned return"),
                               QStringLiteral("Started"), QStringLiteral("Finished"), QStringLiteral("Provider"), QStringLiteral("Serviced at (km)"),
                               QStringLiteral("Due at (km)"), QStringLiteral("Cost (TND)"), QStringLiteral("Vehicle")}, error);
}

bool MaintenanceRepository::workSummary(WorkSummary *summary, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral(
            "SELECT NVL(SUM(DECODE(status,'SCHEDULED',1)),0), NVL(SUM(DECODE(status,'IN_PROGRESS',1)),0), NVL(SUM(DECODE(status,'COMPLETED',cost)),0), "
            "NVL(SUM(CASE WHEN attention LIKE '%OVERDUE' THEN 1 END),0), NVL(SUM(CASE WHEN attention LIKE '%UPCOMING' THEN 1 END),0) "
            "FROM (SELECT m.status, m.cost, ") + Attention + QStringLiteral(" attention FROM maintenance m JOIN vehicle v ON v.vehicle_id=m.vehicle_id)")) || !query.next())
        return fail(error, query.lastError());
    *summary = {query.value(0).toInt(), query.value(1).toInt(), query.value(2).toDouble(), query.value(3).toInt(), query.value(4).toInt()};
    return true;
}

QVariantMap MaintenanceRepository::work(qint64 id, QString *error) const
{
    return one(QStringLiteral(
        "SELECT m.maintenance_id, m.vehicle_id, m.provider_id, m.work_type, m.summary, m.status, TO_CHAR(m.planned_start,'YYYY-MM-DD') planned_start, "
        "TO_CHAR(m.planned_end,'YYYY-MM-DD') planned_end, TO_CHAR(m.actual_start,'YYYY-MM-DD') actual_start, TO_CHAR(m.actual_end,'YYYY-MM-DD') actual_end, "
        "m.service_mileage_km, m.due_mileage_km, m.cost, m.notes, v.registration_no, v.make, v.model, v.mileage_km, p.provider_name "
        "FROM maintenance m JOIN vehicle v ON v.vehicle_id=m.vehicle_id LEFT JOIN service_provider p ON p.provider_id=m.provider_id WHERE m.maintenance_id=:id"), id, error);
}

QList<QVariantMap> MaintenanceRepository::workOfVehicle(qint64 vehicleId, qint64 linkedId, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT maintenance_id, summary, status, TO_CHAR(planned_start,'YYYY-MM-DD') planned_start FROM maintenance "
                                 "WHERE vehicle_id=:id AND (status<>'CANCELLED' OR maintenance_id=:linked) ORDER BY maintenance.planned_start DESC"));
    bindId(query, ":id", vehicleId);
    bindId(query, ":linked", linkedId);
    return many(query, error);
}

bool MaintenanceRepository::insertWork(const QVariantMap &values, qint64 *id, QString *error) const
{
    if (!nextId(QStringLiteral("maintenance_seq"), id, error)) return false;
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "INSERT INTO maintenance(maintenance_id, vehicle_id, provider_id, work_type, summary, planned_start, planned_end, due_mileage_km, cost, notes) "
        "VALUES(:id, :vehicle, :provider, :type, :summary, :start_date, :end_date, :due, :cost, :notes)"));
    bindId(query, ":id", *id);
    bindId(query, ":vehicle", values.value("vehicle_id").toLongLong());
    bindNumber(query, ":provider", values.value("provider_id"), true);
    bindText(query, ":type", values.value("work_type"));
    bindText(query, ":summary", values.value("summary"));
    query.bindValue(QStringLiteral(":start_date"), values.value("planned_start").toDate());
    query.bindValue(QStringLiteral(":end_date"), values.value("planned_end").toDate());
    bindNumber(query, ":due", values.value("due_mileage_km"));
    query.bindValue(QStringLiteral(":cost"), values.value("cost").toDouble());
    bindText(query, ":notes", values.value("notes"));
    return execute(query, error);
}

bool MaintenanceRepository::updateWork(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "UPDATE maintenance SET vehicle_id=:vehicle, provider_id=:provider, work_type=:type, summary=:summary, planned_start=:start_date, "
        "planned_end=:end_date, due_mileage_km=:due, cost=:cost, notes=:notes WHERE maintenance_id=:id AND status=:expected"));
    bindId(query, ":vehicle", values.value("vehicle_id").toLongLong());
    bindNumber(query, ":provider", values.value("provider_id"), true);
    bindText(query, ":type", values.value("work_type"));
    bindText(query, ":summary", values.value("summary"));
    query.bindValue(QStringLiteral(":start_date"), values.value("planned_start").toDate());
    query.bindValue(QStringLiteral(":end_date"), values.value("planned_end").toDate());
    bindNumber(query, ":due", values.value("due_mileage_km"));
    query.bindValue(QStringLiteral(":cost"), values.value("cost").toDouble());
    bindText(query, ":notes", values.value("notes"));
    bindId(query, ":id", id);
    bindText(query, ":expected", expectedStatus);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::startWork(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE maintenance SET status='IN_PROGRESS', actual_start=TRUNC(SYSDATE) WHERE maintenance_id=:id AND status='SCHEDULED'"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::completeWork(qint64 id, const QVariantMap &values, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "UPDATE maintenance SET status='COMPLETED', actual_end=:end_date, service_mileage_km=:mileage, due_mileage_km=:due, cost=:cost, notes=:notes "
        "WHERE maintenance_id=:id AND status='IN_PROGRESS'"));
    query.bindValue(QStringLiteral(":end_date"), values.value("actual_end").toDate());
    bindNumber(query, ":mileage", values.value("service_mileage_km"));
    bindNumber(query, ":due", values.value("due_mileage_km"));
    query.bindValue(QStringLiteral(":cost"), values.value("cost").toDouble());
    bindText(query, ":notes", values.value("notes"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::cancelWork(qint64 id, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE maintenance SET status='CANCELLED' WHERE maintenance_id=:id AND status='SCHEDULED'"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::hasIncident(qint64 workId, bool *linked, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM incident WHERE maintenance_id=:id"));
    bindId(query, ":id", workId);
    if (!query.exec() || !query.next()) return fail(error, query.lastError());
    *linked = query.value(0).toInt() > 0;
    return true;
}

// ---- Incidents ----

bool MaintenanceRepository::findIncidents(QSqlQueryModel *model, const IncidentFilters &filters, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT i.incident_id, i.vehicle_id, v.registration_no, i.status, i.severity, i.category, TO_CHAR(i.occurred_at,'YYYY-MM-DD HH24:MI'), "
        "i.description, m.summary, m.status, i.estimated_cost, v.make||' '||v.model FROM incident i JOIN vehicle v ON v.vehicle_id=i.vehicle_id "
        "LEFT JOIN maintenance m ON m.maintenance_id=i.maintenance_id "
        "WHERE UPPER(v.registration_no||' '||v.make||' '||v.model||' '||i.category||' '||i.description) LIKE :s ESCAPE '!' "
        "AND (:f1='ALL' OR i.status=:f2 OR (:f3='UNSOLVED' AND i.status IN ('OPEN','INVESTIGATING'))) AND (:v1='ALL' OR i.severity=:v2) "
        "ORDER BY i.occurred_at DESC, i.incident_id DESC"));
    query.bindValue(QStringLiteral(":s"), containsPattern(filters.search));
    for (const char *name : {":f1", ":f2", ":f3"}) query.bindValue(QLatin1String(name), filters.status);
    for (const char *name : {":v1", ":v2"}) query.bindValue(QLatin1String(name), filters.severity);
    return fill(model, query, {QStringLiteral("ID"), QStringLiteral("Vehicle ID"), QStringLiteral("Registration"), QStringLiteral("Status"), QStringLiteral("Severity"),
                               QStringLiteral("Category"), QStringLiteral("Occurred"), QStringLiteral("Description"), QStringLiteral("Linked repair"),
                               QStringLiteral("Repair status"), QStringLiteral("Estimate (TND)"), QStringLiteral("Vehicle")}, error);
}

bool MaintenanceRepository::incidentSummary(IncidentSummary *summary, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    if (!query.exec(QStringLiteral(
            "SELECT NVL(SUM(DECODE(status,'OPEN',1)),0), NVL(SUM(DECODE(status,'INVESTIGATING',1)),0), "
            "NVL(SUM(CASE WHEN status IN ('OPEN','INVESTIGATING') AND severity IN ('HIGH','CRITICAL') THEN 1 END),0) FROM incident")) || !query.next())
        return fail(error, query.lastError());
    *summary = {query.value(0).toInt(), query.value(1).toInt(), query.value(2).toInt()};
    return true;
}

QVariantMap MaintenanceRepository::incident(qint64 id, QString *error) const
{
    return one(QStringLiteral(
        "SELECT i.incident_id, i.vehicle_id, i.maintenance_id, TO_CHAR(i.occurred_at,'YYYY-MM-DD HH24:MI') occurred_at, i.category, i.severity, i.description, "
        "i.status, i.estimated_cost, v.registration_no, v.make, v.model, m.status repair_status FROM incident i JOIN vehicle v ON v.vehicle_id=i.vehicle_id "
        "LEFT JOIN maintenance m ON m.maintenance_id=i.maintenance_id WHERE i.incident_id=:id"), id, error);
}

namespace {
void bindIncident(QSqlQuery &query, const QVariantMap &values)
{
    bindId(query, ":vehicle", values.value("vehicle_id").toLongLong());
    bindNumber(query, ":work", values.value("maintenance_id"), true);
    query.bindValue(QStringLiteral(":occurred"), values.value("occurred_at").toDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")));
    bindText(query, ":category", values.value("category"));
    bindText(query, ":severity", values.value("severity"));
    bindText(query, ":description", values.value("description"));
    const double cost = values.value("estimated_cost").toDouble();
    query.bindValue(QStringLiteral(":cost"), cost > 0 ? QVariant(cost) : QVariant(QMetaType::fromType<double>()));
}
}

bool MaintenanceRepository::insertIncident(const QVariantMap &values, qint64 *id, QString *error) const
{
    if (!nextId(QStringLiteral("incident_seq"), id, error)) return false;
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "INSERT INTO incident(incident_id, vehicle_id, maintenance_id, occurred_at, category, severity, description, estimated_cost) "
        "VALUES(:id, :vehicle, :work, TO_TIMESTAMP(:occurred,'YYYY-MM-DD HH24:MI'), :category, :severity, :description, :cost)"));
    bindId(query, ":id", *id);
    bindIncident(query, values);
    return execute(query, error);
}

bool MaintenanceRepository::updateIncident(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "UPDATE incident SET vehicle_id=:vehicle, maintenance_id=:work, occurred_at=TO_TIMESTAMP(:occurred,'YYYY-MM-DD HH24:MI'), category=:category, "
        "severity=:severity, description=:description, estimated_cost=:cost WHERE incident_id=:id AND status=:expected"));
    bindIncident(query, values);
    bindId(query, ":id", id);
    bindText(query, ":expected", expectedStatus);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::updateIncidentStatus(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE incident SET status=:next WHERE incident_id=:id AND status=:expected"));
    bindText(query, ":next", newStatus);
    bindId(query, ":id", id);
    bindText(query, ":expected", expectedStatus);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::linkIncident(qint64 id, qint64 workId, QString *error) const
{
    // The work must concern the same vehicle. Only a cancelled repair can be replaced.
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "UPDATE incident SET maintenance_id=:work WHERE incident_id=:id AND status IN ('OPEN','INVESTIGATING') "
        "AND vehicle_id=(SELECT vehicle_id FROM maintenance WHERE maintenance_id=:same_work) "
        "AND (maintenance_id IS NULL OR maintenance_id IN (SELECT maintenance_id FROM maintenance WHERE status='CANCELLED'))"));
    bindId(query, ":work", workId);
    bindId(query, ":id", id);
    bindId(query, ":same_work", workId);
    return executeOnOne(query, error);
}

// ---- Service providers ----

bool MaintenanceRepository::findProviders(QSqlQueryModel *model, const QString &search, const QString &active, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT p.provider_id, p.provider_name, DECODE(p.is_active,'Y','ACTIVE','INACTIVE'), p.phone, p.email, p.address, "
        "(SELECT COUNT(*) FROM maintenance m WHERE m.provider_id=p.provider_id AND m.status IN ('SCHEDULED','IN_PROGRESS')), "
        "(SELECT COUNT(*) FROM maintenance m WHERE m.provider_id=p.provider_id AND m.status='COMPLETED'), "
        "(SELECT NVL(SUM(m.cost),0) FROM maintenance m WHERE m.provider_id=p.provider_id AND m.status='COMPLETED') FROM service_provider p "
        "WHERE UPPER(p.provider_name||' '||p.phone||' '||p.email||' '||p.address) LIKE :s ESCAPE '!' AND (:a1='ALL' OR p.is_active=:a2) ORDER BY UPPER(p.provider_name)"));
    query.bindValue(QStringLiteral(":s"), containsPattern(search));
    query.bindValue(QStringLiteral(":a1"), active);
    query.bindValue(QStringLiteral(":a2"), active);
    return fill(model, query, {QStringLiteral("ID"), QStringLiteral("Provider"), QStringLiteral("Status"), QStringLiteral("Phone"), QStringLiteral("Email"),
                               QStringLiteral("Address"), QStringLiteral("Open work"), QStringLiteral("Completed work"), QStringLiteral("Completed cost (TND)")}, error);
}

QVariantMap MaintenanceRepository::provider(qint64 id, QString *error) const
{
    return one(QStringLiteral("SELECT provider_id, provider_name, phone, email, address, is_active FROM service_provider WHERE provider_id=:id"), id, error);
}

QList<QVariantMap> MaintenanceRepository::activeProviders(QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT provider_id, provider_name FROM service_provider WHERE is_active='Y' ORDER BY UPPER(provider_name)"));
    return many(query, error);
}

bool MaintenanceRepository::providerNameExists(const QString &name, qint64 excludedId, bool *exists, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT COUNT(*) FROM service_provider WHERE UPPER(TRIM(provider_name))=UPPER(:name) AND provider_id<>:id"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    bindId(query, ":id", excludedId);
    if (!query.exec() || !query.next()) return fail(error, query.lastError());
    *exists = query.value(0).toInt() > 0;
    return true;
}

bool MaintenanceRepository::insertProvider(const QVariantMap &values, qint64 *id, QString *error) const
{
    if (!nextId(QStringLiteral("service_provider_seq"), id, error)) return false;
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("INSERT INTO service_provider(provider_id, provider_name, phone, email, address) VALUES(:id, :name, :phone, :email, :address)"));
    bindId(query, ":id", *id);
    bindText(query, ":name", values.value("provider_name"));
    bindText(query, ":phone", values.value("phone"));
    bindText(query, ":email", values.value("email"));
    bindText(query, ":address", values.value("address"));
    return execute(query, error);
}

bool MaintenanceRepository::updateProvider(qint64 id, const QVariantMap &values, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE service_provider SET provider_name=:name, phone=:phone, email=:email, address=:address WHERE provider_id=:id"));
    bindText(query, ":name", values.value("provider_name"));
    bindText(query, ":phone", values.value("phone"));
    bindText(query, ":email", values.value("email"));
    bindText(query, ":address", values.value("address"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool MaintenanceRepository::setProviderActive(qint64 id, bool active, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("UPDATE service_provider SET is_active=:active WHERE provider_id=:id"));
    query.bindValue(QStringLiteral(":active"), active ? QStringLiteral("Y") : QStringLiteral("N"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

// ---- Vehicles and reservations (read only) ----

QList<QVariantMap> MaintenanceRepository::vehicles(bool activeOnly, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT vehicle_id, registration_no, make, model, mileage_km FROM vehicle %1 ORDER BY registration_no")
                      .arg(activeOnly ? QStringLiteral("WHERE is_active='Y'") : QString()));
    return many(query, error);
}

QVariantMap MaintenanceRepository::lockVehicle(qint64 id, QString *error) const
{
    return one(QStringLiteral("SELECT vehicle_id, registration_no, is_active, mileage_km FROM vehicle WHERE vehicle_id=:id FOR UPDATE WAIT 5"), id, error);
}

bool MaintenanceRepository::findReservation(qint64 vehicleId, const QDate &start, const QDate &end, QString *conflict, QString *error) const
{
    conflict->clear();
    // Same overlap rule as the Vehicles and Reservations modules: end dates are exclusive.
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT reservation_code, TO_CHAR(start_date,'YYYY-MM-DD'), TO_CHAR(end_date,'YYYY-MM-DD') FROM reservation "
        "WHERE vehicle_id=:vehicle AND status IN ('PENDING','CONFIRMED','ACTIVE') AND start_date<:e AND end_date>:s ORDER BY start_date"));
    bindId(query, ":vehicle", vehicleId);
    query.bindValue(QStringLiteral(":e"), end);
    query.bindValue(QStringLiteral(":s"), start);
    if (!query.exec()) return fail(error, query.lastError());
    if (query.next())
        *conflict = QStringLiteral("The vehicle is booked from %1 to %2 (%3). Choose other dates, or move the booking in the Reservations module.")
            .arg(query.value(1).toString(), query.value(2).toString(), query.value(0).toString());
    return true;
}

bool MaintenanceRepository::activeRental(qint64 vehicleId, QString *code, QString *error) const
{
    code->clear();
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral("SELECT reservation_code FROM reservation WHERE vehicle_id=:vehicle AND status='ACTIVE'"));
    bindId(query, ":vehicle", vehicleId);
    if (!query.exec()) return fail(error, query.lastError());
    if (query.next()) *code = query.value(0).toString();
    return true;
}

// ---- History and report ----

bool MaintenanceRepository::vehicleHistory(qint64 vehicleId, QSqlQueryModel *work, QSqlQueryModel *incidents, QString *error) const
{
    QSqlQuery workQuery(DatabaseConnection::database());
    workQuery.prepare(QStringLiteral(
        "SELECT TO_CHAR(NVL(m.actual_start,m.planned_start),'YYYY-MM-DD'), TO_CHAR(NVL(m.actual_end,m.planned_end),'YYYY-MM-DD'), m.status, m.work_type, m.summary, "
        "p.provider_name, m.service_mileage_km, m.due_mileage_km, m.cost, m.notes FROM maintenance m LEFT JOIN service_provider p ON p.provider_id=m.provider_id "
        "WHERE m.vehicle_id=:id ORDER BY NVL(m.actual_start,m.planned_start) DESC"));
    bindId(workQuery, ":id", vehicleId);
    QSqlQuery incidentQuery(DatabaseConnection::database());
    incidentQuery.prepare(QStringLiteral(
        "SELECT TO_CHAR(i.occurred_at,'YYYY-MM-DD HH24:MI'), i.status, i.severity, i.category, i.description, m.summary, i.estimated_cost "
        "FROM incident i LEFT JOIN maintenance m ON m.maintenance_id=i.maintenance_id WHERE i.vehicle_id=:id ORDER BY i.occurred_at DESC"));
    bindId(incidentQuery, ":id", vehicleId);
    if (!fill(work, workQuery, {QStringLiteral("Start"), QStringLiteral("End"), QStringLiteral("Status"), QStringLiteral("Type"), QStringLiteral("Work"), QStringLiteral("Provider"),
                                QStringLiteral("Serviced at (km)"), QStringLiteral("Due at (km)"), QStringLiteral("Cost (TND)"), QStringLiteral("Notes")}, error)
        || !fill(incidents, incidentQuery, {QStringLiteral("Occurred"), QStringLiteral("Status"), QStringLiteral("Severity"), QStringLiteral("Category"),
                                            QStringLiteral("Description"), QStringLiteral("Linked repair"), QStringLiteral("Estimate (TND)")}, error)) return false;
    fetchEverything(work);
    fetchEverything(incidents);
    return true;
}

bool MaintenanceRepository::costReport(QSqlQueryModel *model, const ReportFilters &filters, QString *error) const
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(QStringLiteral(
        "SELECT v.registration_no, TO_CHAR(NVL(m.actual_start,m.planned_start),'YYYY-MM-DD'), TO_CHAR(NVL(m.actual_end,m.planned_end),'YYYY-MM-DD'), "
        "m.work_type, m.summary, p.provider_name, m.status, m.service_mileage_km, m.cost FROM maintenance m JOIN vehicle v ON v.vehicle_id=m.vehicle_id "
        "LEFT JOIN service_provider p ON p.provider_id=m.provider_id WHERE NVL(m.actual_start,m.planned_start)>=:d1 AND NVL(m.actual_start,m.planned_start)<:d2 "
        "AND (:v1=0 OR m.vehicle_id=:v2) AND (:s1='ALL' OR m.status=:s2) ORDER BY NVL(m.actual_start,m.planned_start), m.maintenance_id"));
    query.bindValue(QStringLiteral(":d1"), filters.from);
    query.bindValue(QStringLiteral(":d2"), filters.to.addDays(1));
    bindId(query, ":v1", filters.vehicleId);
    bindId(query, ":v2", filters.vehicleId);
    query.bindValue(QStringLiteral(":s1"), filters.status);
    query.bindValue(QStringLiteral(":s2"), filters.status);
    if (!fill(model, query, {QStringLiteral("Vehicle"), QStringLiteral("Start"), QStringLiteral("End"), QStringLiteral("Type"), QStringLiteral("Work"),
                             QStringLiteral("Provider"), QStringLiteral("Status"), QStringLiteral("Mileage (km)"), QStringLiteral("Cost (TND)")}, error)) return false;
    fetchEverything(model);
    return true;
}
