#pragma once

#include <QDate>
#include <QList>
#include <QSqlQueryModel>
#include <QVariantMap>

struct ReservationFilters
{
    QString search;
    QString status = QStringLiteral("ALL"); // a status, "ALL", "OPEN", or "LATE"
};

struct ReservationSummary
{
    int pending = 0;
    int confirmed = 0;
    int active = 0;
    double revenue = 0;      // completed contracts
    int lateReturns = 0;     // active after the return date
    int missedStarts = 0;    // never started, although the start date has passed
};

// The only place that contains SQL for this module. It writes to the reservation table only.
class ReservationRepository final
{
public:
    bool findReservations(QSqlQueryModel *model, const ReservationFilters &filters, QString *error) const;
    QVariantMap find(qint64 id, QString *error) const;
    bool summary(ReservationSummary *summary, QString *error) const;

    // Records offered by the booking form.
    QList<QVariantMap> bookableCustomers(QString *error) const;
    QList<QVariantMap> bookableVehicles(QString *error) const;

    QVariantMap customer(qint64 id, QString *error) const;
    QVariantMap vehicle(qint64 id, QString *error) const;
    // Locks the vehicle row until the transaction ends. Waits five seconds at most.
    QVariantMap lockVehicle(qint64 id, QString *error) const;
    // Describes the first reservation or maintenance that overlaps [start, end). Empty when there is none.
    bool findConflicts(qint64 vehicleId, const QDate &start, const QDate &end, qint64 excludedId, QString *conflict, QString *error) const;
    // Code of another rental that still holds the vehicle, even after its planned return date.
    bool otherActiveRental(qint64 vehicleId, qint64 excludedId, QString *code, QString *error) const;

    bool insertReservation(const QVariantMap &values, qint64 *id, QString *error) const;
    // These change a row only while it still has the expected status.
    bool updateReservation(qint64 id, const QString &expectedStatus, const QVariantMap &values, QString *error) const;
    bool updateStatus(qint64 id, const QString &expectedStatus, const QString &newStatus, QString *error) const;

    bool statistics(QSqlQueryModel *byStatus, QSqlQueryModel *byMonth, QSqlQueryModel *byVehicle, QString *error) const;
};
