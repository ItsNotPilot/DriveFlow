#pragma once

#include "formerrors.h"
#include "maintenancerepository.h"

// Business rules of the Maintenance module. Contains no SQL and no user interface.
class MaintenanceService final
{
public:
    static QStringList workTypes();
    static QStringList incidentCategories();
    static QStringList severities();

    // Fields that may still change for a record with this status.
    static QStringList editableWorkFields(const QString &status);
    static QStringList editableIncidentFields(const QString &status);
    // OPEN -> INVESTIGATING -> RESOLVED -> CLOSED. Empty when there is no next step.
    static QString nextIncidentStatus(const QString &status);

    // Used while the form is open. Nothing is locked: saveWork() checks everything again.
    bool vehicleFree(qint64 vehicleId, const QDate &start, const QDate &end, QString *reason) const;

    // id is 0 for a new record. With incidentId, the new work is linked to that incident in the same transaction.
    bool saveWork(const QVariantMap &work, qint64 id, FieldErrors *errors, qint64 *savedId = nullptr, qint64 incidentId = 0) const;
    bool startWork(qint64 id, QString *error) const;
    // Values: finished_on, service_mileage_km, due_mileage_km (next service), cost, notes.
    bool completeWork(qint64 id, const QVariantMap &completion, FieldErrors *errors) const;

    bool saveIncident(const QVariantMap &incident, qint64 id, FieldErrors *errors, qint64 *savedId = nullptr) const;
    bool moveIncident(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const;

    bool saveProvider(const QVariantMap &provider, qint64 id, FieldErrors *errors, qint64 *savedId = nullptr) const;

private:
    MaintenanceRepository repository;
};
