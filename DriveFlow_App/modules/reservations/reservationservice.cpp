#include "reservationservice.h"
#include "transaction.h"

#include <QtMath>

double ReservationService::calculatePrice(double dailyRate, const QDate &start, const QDate &end)
{
    // The return day is not charged. TND amounts have three decimals.
    return qRound64(dailyRate * 1000) * start.daysTo(end) / 1000.0;
}

FieldErrors ReservationService::validate(const QVariantMap &reservation)
{
    FieldErrors errors;
    if (reservation.value("customer_id").toLongLong() <= 0) errors.insert("customer_id", QStringLiteral("Choose a customer."));
    if (reservation.value("vehicle_id").toLongLong() <= 0) errors.insert("vehicle_id", QStringLiteral("Choose a vehicle."));
    const QDate start = reservation.value("start_date").toDate();
    const QDate end = reservation.value("end_date").toDate();
    if (!start.isValid()) errors.insert("start_date", QStringLiteral("Enter the start date."));
    if (!end.isValid() || end <= start) errors.insert("end_date", QStringLiteral("The return date must be after the start date."));
    else if (start.daysTo(end) > 365) errors.insert("end_date", QStringLiteral("A rental can last 365 days at most."));
    const double rate = reservation.value("agreed_daily_rate").toDouble();
    if (rate <= 0 || rate > 100000) errors.insert("agreed_daily_rate", QStringLiteral("The daily rate must be between 0.001 and 100000 TND."));
    return errors;
}

QStringList ReservationService::editableFields(const QString &status)
{
    if (status == QStringLiteral("PENDING"))
        return {QStringLiteral("customer_id"), QStringLiteral("vehicle_id"), QStringLiteral("start_date"), QStringLiteral("end_date"), QStringLiteral("agreed_daily_rate")};
    if (status == QStringLiteral("CONFIRMED")) return {QStringLiteral("start_date"), QStringLiteral("end_date")};
    if (status == QStringLiteral("ACTIVE")) return {QStringLiteral("end_date")};
    return {};
}

QString ReservationService::nextStatus(const QString &status)
{
    if (status == QStringLiteral("PENDING")) return QStringLiteral("CONFIRMED");
    if (status == QStringLiteral("CONFIRMED")) return QStringLiteral("ACTIVE");
    if (status == QStringLiteral("ACTIVE")) return QStringLiteral("COMPLETED");
    return {};
}

bool ReservationService::canCancel(const QString &status)
{
    return status == QStringLiteral("PENDING") || status == QStringLiteral("CONFIRMED");
}

bool ReservationService::customerEligible(const QVariantMap &customer, const QDate &rentalStart, QString *reason)
{
    const QDate expiry = customer.value("licence_expiry").toDate();
    if (customer.value("is_active").toString() != QStringLiteral("Y")) *reason = QStringLiteral("This customer is archived and cannot rent a vehicle.");
    else if (expiry < rentalStart) *reason = QStringLiteral("Rental blocked: the licence expires on %1, before the rental starts.").arg(expiry.toString(Qt::ISODate));
    else return true;
    return false;
}

bool ReservationService::vehicleEligible(const QVariantMap &vehicle, QString *reason)
{
    if (vehicle.value("is_active").toString() == QStringLiteral("Y") && vehicle.value("condition_status").toString() == QStringLiteral("OPERATIONAL")) return true;
    *reason = QStringLiteral("This vehicle is archived or out of service.");
    return false;
}

bool ReservationService::licenceValid(qint64 customerId, const QDate &rentalStart, QString *reason) const
{
    const QVariantMap customer = repository.customer(customerId, reason);
    return !customer.isEmpty() && customerEligible(customer, rentalStart, reason);
}

bool ReservationService::availability(qint64 vehicleId, const QDate &start, const QDate &end, qint64 excludedId, QString *reason) const
{
    if (!start.isValid() || end <= start) { *reason = QStringLiteral("The return date must be after the start date."); return false; }
    const QVariantMap vehicle = repository.vehicle(vehicleId, reason);
    if (vehicle.isEmpty() || !vehicleEligible(vehicle, reason)) return false;
    QString conflict;
    if (!repository.findConflicts(vehicleId, start, end, excludedId, &conflict, reason)) return false;
    *reason = conflict;
    return conflict.isEmpty();
}

bool ReservationService::save(const QVariantMap &reservation, qint64 id, FieldErrors *errors, qint64 *savedId) const
{
    const auto refuse = [errors](const QString &field, const QString &message) { errors->insert(field, message); return false; };
    QString message;
    QVariantMap values = reservation;
    QVariantMap previous;
    if (id) {
        previous = repository.find(id, &message);
        if (previous.isEmpty()) return refuse(QString(), message);
        const QStringList editable = editableFields(previous.value("status").toString());
        if (editable.isEmpty()) return refuse(QString(), QStringLiteral("A completed or cancelled reservation is kept as it is and cannot be changed."));
        for (const char *key : {"customer_id", "vehicle_id", "start_date", "end_date", "agreed_daily_rate"})
            if (!editable.contains(QLatin1String(key))) values.insert(QLatin1String(key), previous.value(QLatin1String(key)));
    }
    *errors = validate(values);
    if (!errors->isEmpty()) return false;

    const QString status = previous.value("status", QStringLiteral("PENDING")).toString();
    const bool rented = status == QStringLiteral("ACTIVE");
    const qint64 vehicleId = values.value("vehicle_id").toLongLong();
    const QDate start = values.value("start_date").toDate();
    const QDate end = values.value("end_date").toDate();
    const QDate today = QDate::currentDate();
    if (start != previous.value("start_date").toDate() && start < today) return refuse("start_date", QStringLiteral("The start date cannot be in the past."));
    if (rented && end < today) return refuse("end_date", QStringLiteral("The new return date cannot be in the past."));
    values.insert("total_price", calculatePrice(values.value("agreed_daily_rate").toDouble(), start, end));

    // The vehicle row stays locked from the checks to the commit, so two people cannot book the same dates.
    Transaction transaction;
    if (!transaction.started()) return refuse(QString(), transaction.error());
    const QVariantMap vehicle = repository.lockVehicle(vehicleId, &message);
    if (vehicle.isEmpty()) return refuse(QString(), message);
    if (!rented) { // an extension concerns a customer who already has the vehicle
        if (!vehicleEligible(vehicle, &message)) return refuse("vehicle_id", message);
        const QVariantMap customer = repository.customer(values.value("customer_id").toLongLong(), &message);
        if (customer.isEmpty()) return refuse(QString(), message);
        if (!customerEligible(customer, start, &message)) return refuse("customer_id", message);
    }
    QString conflict;
    if (!repository.findConflicts(vehicleId, start, end, id, &conflict, &message)) return refuse(QString(), message);
    if (!conflict.isEmpty()) return refuse(rented ? QStringLiteral("end_date") : QStringLiteral("vehicle_id"), conflict);

    qint64 resultId = id;
    const bool written = id ? repository.updateReservation(id, status, values, &message) : repository.insertReservation(values, &resultId, &message);
    if (!written) return refuse(QString(), message);
    if (!transaction.commit()) return refuse(QString(), transaction.error());
    if (savedId) *savedId = resultId;
    return true;
}

bool ReservationService::advance(qint64 id, const QString &expectedStatus, QString *message, QString *error) const
{
    const QString next = nextStatus(expectedStatus);
    if (next.isEmpty()) { *error = QStringLiteral("This reservation has no next step."); return false; }
    const QVariantMap reservation = repository.find(id, error);
    if (reservation.isEmpty()) return false;
    const qint64 vehicleId = reservation.value("vehicle_id").toLongLong();
    const QDate start = reservation.value("start_date").toDate();
    const QDate end = reservation.value("end_date").toDate();
    const QDate today = QDate::currentDate();

    Transaction transaction;
    if (!transaction.started()) { *error = transaction.error(); return false; }
    const QVariantMap vehicle = repository.lockVehicle(vehicleId, error);
    if (vehicle.isEmpty()) return false;
    // The dates may have changed while this user waited for the lock.
    const QVariantMap latest = repository.find(id, error);
    if (latest.isEmpty()) return false;
    for (const char *key : {"vehicle_id", "customer_id", "start_date", "end_date"}) {
        if (latest.value(QLatin1String(key)) == reservation.value(QLatin1String(key))) continue;
        *error = QStringLiteral("Someone else has just changed this reservation. Nothing was saved. Refresh and try again.");
        return false;
    }
    if (next != QStringLiteral("COMPLETED")) {
        const bool starting = next == QStringLiteral("ACTIVE");
        if (starting && today < start) { *error = QStringLiteral("The rental starts on %1. Edit the dates to start it earlier.").arg(start.toString(Qt::ISODate)); return false; }
        if (today >= end) { *error = QStringLiteral("The rental period has already ended. Edit the dates or cancel the reservation."); return false; }
        const QVariantMap customer = repository.customer(reservation.value("customer_id").toLongLong(), error);
        // The vehicle is handed over today at the earliest, so the licence must still be valid today.
        if (customer.isEmpty() || !customerEligible(customer, qMax(start, today), error) || !vehicleEligible(vehicle, error)) return false;
        QString conflict;
        if (!repository.findConflicts(vehicleId, qMax(start, today), end, id, &conflict, error)) return false;
        if (conflict.isEmpty() && starting) {
            QString code;
            if (!repository.otherActiveRental(vehicleId, id, &code, error)) return false;
            if (!code.isEmpty()) conflict = QStringLiteral("This vehicle has not been returned yet (%1). Complete that rental first.").arg(code);
        }
        if (!conflict.isEmpty()) { *error = conflict; return false; }
    }
    if (!repository.updateStatus(id, expectedStatus, next, error)) return false;
    if (!transaction.commit()) { *error = transaction.error(); return false; }

    if (next == QStringLiteral("CONFIRMED")) *message = QStringLiteral("Reservation confirmed.");
    else if (next == QStringLiteral("ACTIVE")) *message = QStringLiteral("Rental started.");
    else {
        const qint64 late = end.daysTo(today);
        *message = late > 0 ? QStringLiteral("Rental completed. The vehicle came back %1 %2 late. The contract total has not changed.").arg(late).arg(late == 1 ? QStringLiteral("day") : QStringLiteral("days"))
                            : QStringLiteral("Rental completed.");
    }
    return true;
}

bool ReservationService::cancel(qint64 id, const QString &expectedStatus, QString *error) const
{
    if (!canCancel(expectedStatus)) { *error = QStringLiteral("Only a pending or confirmed reservation can be cancelled."); return false; }
    return repository.updateStatus(id, expectedStatus, QStringLiteral("CANCELLED"), error);
}
