#include "maintenanceservice.h"
#include "transaction.h"

#include <QRegularExpression>

namespace {
void checkText(FieldErrors *errors, const QVariantMap &values, const char *key, int maximum, const QString &required = QString())
{
    const QString text = values.value(QLatin1String(key)).toString().trimmed();
    if (text.isEmpty() && !required.isEmpty()) errors->insert(QLatin1String(key), required);
    else if (text.size() > maximum) errors->insert(QLatin1String(key), QStringLiteral("Use %1 characters at most.").arg(maximum));
}

void checkMileage(FieldErrors *errors, const QVariantMap &values, const char *key)
{
    const QVariant value = values.value(QLatin1String(key));
    if (value.toString().isEmpty()) return; // optional
    bool number = false;
    const qint64 km = value.toLongLong(&number);
    if (!number || km < 0 || km > 9999999) errors->insert(QLatin1String(key), QStringLiteral("Enter a whole number from 0 to 9999999 km."));
}

void checkCost(FieldErrors *errors, const QVariantMap &values, const char *key)
{
    const double cost = values.value(QLatin1String(key)).toDouble();
    if (cost < 0 || cost > 9999999) errors->insert(QLatin1String(key), QStringLiteral("The cost must be between 0 and 9999999 TND."));
}

// Fields that can no longer change keep their stored value.
QVariantMap merged(QVariantMap values, const QVariantMap &previous, const QStringList &editable)
{
    for (auto it = previous.cbegin(); it != previous.cend(); ++it)
        if (!editable.contains(it.key()) || !values.contains(it.key())) values.insert(it.key(), it.value());
    return values;
}

const QString Scheduled = QStringLiteral("SCHEDULED");
const QString InProgress = QStringLiteral("IN_PROGRESS");
}

QStringList MaintenanceService::workTypes() { return {QStringLiteral("PREVENTIVE"), QStringLiteral("REPAIR"), QStringLiteral("INSPECTION"), QStringLiteral("OTHER")}; }
QStringList MaintenanceService::severities() { return {QStringLiteral("LOW"), QStringLiteral("MEDIUM"), QStringLiteral("HIGH"), QStringLiteral("CRITICAL")}; }
QStringList MaintenanceService::incidentCategories()
{
    return {QStringLiteral("BODYWORK"), QStringLiteral("BREAKDOWN"), QStringLiteral("COLLISION"), QStringLiteral("GLASS"), QStringLiteral("MECHANICAL"), QStringLiteral("THEFT"), QStringLiteral("TYRE"), QStringLiteral("OTHER")};
}

QStringList MaintenanceService::editableWorkFields(const QString &status)
{
    QStringList fields;
    if (status == QStringLiteral("CANCELLED")) return fields;
    fields << QStringLiteral("cost") << QStringLiteral("notes"); // an invoice can arrive after the work is completed
    if (status == Scheduled || status == InProgress)
        fields << QStringLiteral("provider_id") << QStringLiteral("summary") << QStringLiteral("planned_end") << QStringLiteral("due_mileage_km");
    if (status == Scheduled) fields << QStringLiteral("vehicle_id") << QStringLiteral("work_type") << QStringLiteral("planned_start");
    return fields;
}

QStringList MaintenanceService::editableIncidentFields(const QString &status)
{
    if (status == QStringLiteral("CLOSED")) return {};
    QStringList fields = {QStringLiteral("maintenance_id"), QStringLiteral("category"), QStringLiteral("severity"), QStringLiteral("description"), QStringLiteral("estimated_cost")};
    if (status == QStringLiteral("OPEN")) fields << QStringLiteral("vehicle_id") << QStringLiteral("occurred_at");
    return fields;
}

QString MaintenanceService::nextIncidentStatus(const QString &status)
{
    if (status == QStringLiteral("OPEN")) return QStringLiteral("INVESTIGATING");
    if (status == QStringLiteral("INVESTIGATING")) return QStringLiteral("RESOLVED");
    if (status == QStringLiteral("RESOLVED")) return QStringLiteral("CLOSED");
    return {};
}

bool MaintenanceService::vehicleFree(qint64 vehicleId, const QDate &start, const QDate &end, QString *reason) const
{
    if (!start.isValid() || end <= start) { *reason = QStringLiteral("The return date must be after the start date."); return false; }
    QString conflict;
    if (!repository.findReservation(vehicleId, start, end, &conflict, reason)) return false;
    *reason = conflict;
    return conflict.isEmpty();
}

bool MaintenanceService::saveWork(const QVariantMap &work, qint64 id, FieldErrors *errors, qint64 *savedId, qint64 incidentId) const
{
    const auto refuse = [errors](const QString &field, const QString &message) { errors->insert(field, message); return false; };
    errors->clear();
    QString message;
    QVariantMap values = work;
    QVariantMap previous;
    if (id) {
        previous = repository.work(id, &message);
        if (previous.isEmpty()) return refuse(QString(), message);
        const QStringList editable = editableWorkFields(previous.value("status").toString());
        if (editable.isEmpty()) return refuse(QString(), QStringLiteral("Cancelled work is kept as it is and cannot be changed."));
        values = merged(values, previous, editable);
    }
    const QString status = previous.value("status", Scheduled).toString();
    const QDate start = values.value("planned_start").toDate();
    const QDate end = values.value("planned_end").toDate();
    const QDate today = QDate::currentDate();
    if (values.value("vehicle_id").toLongLong() <= 0) errors->insert("vehicle_id", QStringLiteral("Choose a vehicle."));
    if (!workTypes().contains(values.value("work_type").toString())) errors->insert("work_type", QStringLiteral("Choose the type of work."));
    checkText(errors, values, "summary", 300, QStringLiteral("Describe the work in a few words."));
    checkText(errors, values, "notes", 2000);
    checkMileage(errors, values, "due_mileage_km");
    checkCost(errors, values, "cost");
    if (!start.isValid()) errors->insert("planned_start", QStringLiteral("Enter the planned start date."));
    else if (start != previous.value("planned_start").toDate() && start < today) errors->insert("planned_start", QStringLiteral("The planned start cannot be in the past."));
    if (!end.isValid() || end <= start) errors->insert("planned_end", QStringLiteral("The return date must be after the start date."));
    if (!errors->isEmpty()) return false;

    // The vehicle row stays locked from the check to the commit. The Reservations module locks the same row.
    const qint64 vehicleId = values.value("vehicle_id").toLongLong();
    Transaction transaction;
    if (!transaction.started()) return refuse(QString(), transaction.error());
    const QVariantMap vehicle = repository.lockVehicle(vehicleId, &message);
    if (vehicle.isEmpty()) return refuse(QString(), message);
    if (vehicle.value("is_active").toString() != QStringLiteral("Y") && vehicleId != previous.value("vehicle_id").toLongLong())
        return refuse("vehicle_id", QStringLiteral("This vehicle is archived."));
    if (id && vehicleId != previous.value("vehicle_id").toLongLong()) {
        // The incident would keep a repair that concerns another vehicle.
        bool linked = false;
        if (!repository.hasIncident(id, &linked, &message)) return refuse(QString(), message);
        if (linked) return refuse("vehicle_id", QStringLiteral("An incident of the current vehicle is linked to this work, so the vehicle cannot change."));
    }
    if (status == Scheduled || (status == InProgress && end > today)) {
        QString conflict;
        const QDate from = status == Scheduled ? start : today;
        if (!repository.findReservation(vehicleId, from, end, &conflict, &message)) return refuse(QString(), message);
        if (!conflict.isEmpty()) return refuse("planned_end", conflict);
    }
    qint64 resultId = id;
    const bool written = id ? repository.updateWork(id, status, values, &message) : repository.insertWork(values, &resultId, &message);
    if (!written) return refuse(QString(), message);
    if (!id && incidentId && !repository.linkIncident(incidentId, resultId, &message)) return refuse(QString(), message);
    if (!transaction.commit()) return refuse(QString(), transaction.error());
    if (savedId) *savedId = resultId;
    return true;
}

bool MaintenanceService::startWork(qint64 id, QString *error) const
{
    const QVariantMap work = repository.work(id, error);
    if (work.isEmpty()) return false;
    const qint64 vehicleId = work.value("vehicle_id").toLongLong();
    const QDate today = QDate::currentDate();
    Transaction transaction;
    if (!transaction.started()) { *error = transaction.error(); return false; }
    if (repository.lockVehicle(vehicleId, error).isEmpty()) return false;
    // The dates may have changed while this user waited for the lock.
    const QVariantMap latest = repository.work(id, error);
    if (latest.isEmpty()) return false;
    if (latest.value("vehicle_id") != work.value("vehicle_id") || latest.value("planned_end") != work.value("planned_end")) {
        *error = QStringLiteral("Someone else has just changed this record. Nothing was saved. Refresh and try again.");
        return false;
    }
    QString code, conflict;
    if (!repository.activeRental(vehicleId, &code, error)) return false;
    if (!code.isEmpty()) { *error = QStringLiteral("The vehicle is still rented (%1). Complete that rental in the Reservations module first.").arg(code); return false; }
    // Open work blocks new bookings until it is finished, so only the planned period is compared here.
    if (!repository.findReservation(vehicleId, today, qMax(work.value("planned_end").toDate(), today.addDays(1)), &conflict, error)) return false;
    if (!conflict.isEmpty()) { *error = conflict; return false; }
    if (!repository.startWork(id, error)) return false;
    if (transaction.commit()) return true;
    *error = transaction.error();
    return false;
}

bool MaintenanceService::completeWork(qint64 id, const QVariantMap &completion, FieldErrors *errors) const
{
    const auto refuse = [errors](const QString &field, const QString &message) { errors->insert(field, message); return false; };
    errors->clear();
    QString message;
    const QVariantMap work = repository.work(id, &message);
    if (work.isEmpty()) return refuse(QString(), message);
    const QDate started = work.value("actual_start").toDate();
    const QDate finished = completion.value("finished_on").toDate();
    if (!finished.isValid() || finished > QDate::currentDate()) errors->insert("finished_on", QStringLiteral("The finish date cannot be in the future."));
    else if (finished < started) errors->insert("finished_on", QStringLiteral("The work started on %1.").arg(started.toString(Qt::ISODate)));
    checkMileage(errors, completion, "service_mileage_km");
    checkMileage(errors, completion, "due_mileage_km");
    checkCost(errors, completion, "cost");
    checkText(errors, completion, "notes", 2000);
    const QString serviced = completion.value("service_mileage_km").toString(), next = completion.value("due_mileage_km").toString();
    if (serviced.isEmpty()) errors->insert("service_mileage_km", QStringLiteral("Enter the mileage shown on the vehicle."));
    else if (!next.isEmpty() && !errors->contains("due_mileage_km") && next.toLongLong() <= serviced.toLongLong())
        errors->insert("due_mileage_km", QStringLiteral("The next service must be due after the current mileage."));
    if (!errors->isEmpty()) return false;
    QVariantMap values = completion;
    // Oracle requires the end to be after the start, so work finished on its first day ends the next day.
    values.insert("actual_end", qMax(finished, started.addDays(1)));
    return repository.completeWork(id, values, &message) || refuse(QString(), message);
}

bool MaintenanceService::saveIncident(const QVariantMap &incident, qint64 id, FieldErrors *errors, qint64 *savedId) const
{
    const auto refuse = [errors](const QString &field, const QString &message) { errors->insert(field, message); return false; };
    errors->clear();
    QString message;
    QVariantMap values = incident;
    QVariantMap previous;
    if (id) {
        previous = repository.incident(id, &message);
        if (previous.isEmpty()) return refuse(QString(), message);
        const QStringList editable = editableIncidentFields(previous.value("status").toString());
        if (editable.isEmpty()) return refuse(QString(), QStringLiteral("A closed incident is kept as it is and cannot be changed."));
        values = merged(values, previous, editable);
    }
    const QDateTime occurred = values.value("occurred_at").toDateTime();
    const qint64 vehicleId = values.value("vehicle_id").toLongLong();
    const qint64 workId = values.value("maintenance_id").toLongLong();
    if (vehicleId <= 0) errors->insert("vehicle_id", QStringLiteral("Choose a vehicle."));
    if (!occurred.isValid() || occurred > QDateTime::currentDateTime()) errors->insert("occurred_at", QStringLiteral("The incident cannot be in the future."));
    if (values.value("category").toString().isEmpty()) errors->insert("category", QStringLiteral("Choose a category."));
    if (!severities().contains(values.value("severity").toString())) errors->insert("severity", QStringLiteral("Choose a severity."));
    checkText(errors, values, "description", 2000, QStringLiteral("Describe what happened."));
    checkCost(errors, values, "estimated_cost");
    if (workId && !errors->contains("vehicle_id")) {
        const QVariantMap work = repository.work(workId, &message);
        if (work.isEmpty()) return refuse(QString(), message);
        if (work.value("vehicle_id").toLongLong() != vehicleId) errors->insert("maintenance_id", QStringLiteral("This repair concerns another vehicle."));
    }
    if (!errors->isEmpty()) return false;
    qint64 resultId = id;
    const bool written = id ? repository.updateIncident(id, previous.value("status").toString(), values, &message) : repository.insertIncident(values, &resultId, &message);
    if (!written) return refuse(QString(), message);
    if (savedId) *savedId = resultId;
    return true;
}

bool MaintenanceService::moveIncident(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const
{
    const bool reopen = expectedStatus == QStringLiteral("RESOLVED") && newStatus == QStringLiteral("INVESTIGATING");
    if (newStatus.isEmpty() || (newStatus != nextIncidentStatus(expectedStatus) && !reopen)) { *error = QStringLiteral("This status change is not allowed."); return false; }
    const QVariantMap incident = repository.incident(id, error);
    if (incident.isEmpty()) return false;
    const QString repair = incident.value("repair_status").toString();
    if (!reopen && newStatus != QStringLiteral("INVESTIGATING") && (repair == Scheduled || repair == InProgress)) {
        *error = QStringLiteral("The linked repair is not finished yet. Complete it first.");
        return false;
    }
    return repository.updateIncidentStatus(id, expectedStatus, newStatus, error);
}

bool MaintenanceService::saveProvider(const QVariantMap &provider, qint64 id, FieldErrors *errors, qint64 *savedId) const
{
    static const QRegularExpression phone(QStringLiteral("^\\+?[0-9][0-9 .()-]{5,24}$"));
    static const QRegularExpression email(QStringLiteral("^[^\\s@]+@[^\\s@]+\\.[^\\s@]{2,}$"));
    errors->clear();
    QString message;
    checkText(errors, provider, "provider_name", 160, QStringLiteral("Enter the provider name."));
    checkText(errors, provider, "address", 500);
    checkText(errors, provider, "email", 254);
    const QString phoneText = provider.value("phone").toString().trimmed(), emailText = provider.value("email").toString().trimmed();
    if (!phoneText.isEmpty() && !phone.match(phoneText).hasMatch()) errors->insert("phone", QStringLiteral("Enter a valid phone number, for example +216 71 000 000."));
    if (!emailText.isEmpty() && !email.match(emailText).hasMatch()) errors->insert("email", QStringLiteral("Enter a valid email address."));
    if (!errors->contains("provider_name")) {
        bool exists = false;
        if (!repository.providerNameExists(provider.value("provider_name").toString(), id, &exists, &message)) { errors->insert(QString(), message); return false; }
        if (exists) errors->insert("provider_name", QStringLiteral("A provider with this name already exists."));
    }
    if (!errors->isEmpty()) return false;
    qint64 resultId = id;
    if (!(id ? repository.updateProvider(id, provider, &message) : repository.insertProvider(provider, &resultId, &message))) { errors->insert(QString(), message); return false; }
    if (savedId) *savedId = resultId;
    return true;
}
