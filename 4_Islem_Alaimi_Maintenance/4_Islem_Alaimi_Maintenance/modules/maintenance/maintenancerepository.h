#pragma once

#include <QDate>
#include <QList>
#include <QSqlQueryModel>
#include <QVariantMap>

struct WorkFilters
{
    QString search;
    QString status = QStringLiteral("ALL"); // a status, "ALL", or "ALERT"
    QString type = QStringLiteral("ALL");
};

struct IncidentFilters
{
    QString search;
    QString status = QStringLiteral("ALL"); // a status, "ALL", or "UNSOLVED"
    QString severity = QStringLiteral("ALL");
};

struct ReportFilters
{
    QDate from;
    QDate to; // included
    qint64 vehicleId = 0; // 0 means every vehicle
    QString status = QStringLiteral("ALL");
};

struct WorkSummary { int scheduled = 0; int inProgress = 0; double completedCost = 0; int overdue = 0; int upcoming = 0; };
struct IncidentSummary { int open = 0; int investigating = 0; int serious = 0; };

// The only place that contains SQL for this module.
// It writes to maintenance, incident, and service_provider, never to vehicle or reservation.
class MaintenanceRepository final
{
public:
    // Maintenance work
    bool findWork(QSqlQueryModel *model, const WorkFilters &filters, QString *error) const;
    bool workSummary(WorkSummary *summary, QString *error) const;
    QVariantMap work(qint64 id, QString *error) const;
    // Cancelled work is left out, except linkedId: an incident keeps its link until the user changes it.
    QList<QVariantMap> workOfVehicle(qint64 vehicleId, qint64 linkedId, QString *error) const;
    bool insertWork(const QVariantMap &values, qint64 *id, QString *error) const;
    // Changes to existing records apply only while the record still has the expected status.
    bool updateWork(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const;
    bool startWork(qint64 id, QString *error) const;
    bool completeWork(qint64 id, const QVariantMap &values, QString *error) const;
    bool hasIncident(qint64 workId, bool *linked, QString *error) const;
    bool cancelWork(qint64 id, QString *error) const;

    // Incidents
    bool findIncidents(QSqlQueryModel *model, const IncidentFilters &filters, QString *error) const;
    bool incidentSummary(IncidentSummary *summary, QString *error) const;
    QVariantMap incident(qint64 id, QString *error) const;
    bool insertIncident(const QVariantMap &values, qint64 *id, QString *error) const;
    bool updateIncident(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const;
    bool updateIncidentStatus(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const;
    bool linkIncident(qint64 id, qint64 workId, QString *error) const;

    // Service providers
    bool findProviders(QSqlQueryModel *model, const QString &search, const QString &active, QString *error) const;
    QVariantMap provider(qint64 id, QString *error) const;
    QList<QVariantMap> activeProviders(QString *error) const;
    bool providerNameExists(const QString &name, qint64 excludedId, bool *exists, QString *error) const;
    bool insertProvider(const QVariantMap &values, qint64 *id, QString *error) const;
    bool updateProvider(qint64 id, const QVariantMap &values, QString *error) const;
    bool setProviderActive(qint64 id, bool active, QString *error) const;

    // Vehicles and reservations are read here to check the rules.
    QList<QVariantMap> vehicles(bool activeOnly, QString *error) const;
    // Locks the vehicle row until the transaction ends. Waits five seconds at most.
    QVariantMap lockVehicle(qint64 id, QString *error) const;
    // Describes the first reservation that overlaps [start, end). Empty when there is none.
    bool findReservation(qint64 vehicleId, const QDate &start, const QDate &end, QString *conflict, QString *error) const;
    // Code of a rental that still holds the vehicle, even after its planned return date.
    bool activeRental(qint64 vehicleId, QString *code, QString *error) const;

    bool vehicleHistory(qint64 vehicleId, QSqlQueryModel *work, QSqlQueryModel *incidents, QString *error) const;
    bool costReport(QSqlQueryModel *model, const ReportFilters &filters, QString *error) const;
};
