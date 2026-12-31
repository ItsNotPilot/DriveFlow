#pragma once

#include "formerrors.h"
#include "reservationrepository.h"

// Business rules of the Reservations module. Contains no SQL and no user interface.
class ReservationService final
{
public:
    static double calculatePrice(double dailyRate, const QDate &start, const QDate &end);
    static FieldErrors validate(const QVariantMap &reservation);
    // Fields that may still change: all while pending, the dates once confirmed, the return date during the rental.
    static QStringList editableFields(const QString &status);
    // PENDING -> CONFIRMED -> ACTIVE -> COMPLETED. Empty when there is no next step.
    static QString nextStatus(const QString &status);
    static bool canCancel(const QString &status);

    // Used while the form is open. Nothing is locked: save() checks everything again.
    bool availability(qint64 vehicleId, const QDate &start, const QDate &end, qint64 excludedId, QString *reason) const;
    bool licenceValid(qint64 customerId, const QDate &rentalStart, QString *reason) const;

    // id is 0 for a new booking. The price is always calculated here.
    bool save(const QVariantMap &reservation, qint64 id, FieldErrors *errors, qint64 *savedId = nullptr) const;
    // expectedStatus is the status the user saw, so that an outdated screen cannot skip a step.
    bool advance(qint64 id, const QString &expectedStatus, QString *message, QString *error) const;
    bool cancel(qint64 id, const QString &expectedStatus, QString *error) const;

private:
    static bool customerEligible(const QVariantMap &customer, const QDate &rentalStart, QString *reason);
    static bool vehicleEligible(const QVariantMap &vehicle, QString *reason);
    ReservationRepository repository;
};
