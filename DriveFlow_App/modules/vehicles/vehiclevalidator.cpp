#include "vehiclevalidator.h"

#include <QDate>
#include <QRegularExpression>

FieldErrors VehicleValidator::validate(const QVariantMap &vehicle)
{
    FieldErrors errors;
    const auto text = [&vehicle](const char *key) { return vehicle.value(QLatin1String(key)).toString().trimmed(); };

    static const QRegularExpression registrationPattern(QStringLiteral("^[\\p{L}\\p{N}][\\p{L}\\p{N} -]{2,23}$"));
    static const QRegularExpression digit(QStringLiteral("\\p{N}"));
    static const QRegularExpression letter(QStringLiteral("\\p{L}"));
    static const QRegularExpression namePattern(QStringLiteral("^[\\p{L}\\p{N}][\\p{L}\\p{N} .,'&/+()-]*$"));

    const QString registration = text("registration_no");
    if (registration.isEmpty()) errors.insert("registration_no", QStringLiteral("Enter the registration number."));
    else if (!registrationPattern.match(registration).hasMatch() || !digit.match(registration).hasMatch())
        errors.insert("registration_no", QStringLiteral("Use 3 to 24 letters, digits, spaces, or hyphens, with at least one digit (example: TN-1234)."));

    const QString make = text("make");
    if (make.isEmpty()) errors.insert("make", QStringLiteral("Enter the make."));
    else if (make.size() > 80 || !namePattern.match(make).hasMatch() || !letter.match(make).hasMatch())
        errors.insert("make", QStringLiteral("The make must contain letters and no special symbols (example: Toyota)."));

    const QString model = text("model");
    if (model.isEmpty()) errors.insert("model", QStringLiteral("Enter the model."));
    else if (model.size() > 100 || !namePattern.match(model).hasMatch())
        errors.insert("model", QStringLiteral("Use letters and digits only (example: Corolla or 208)."));

    const int lastYear = QDate::currentDate().year() + 1;
    const int year = vehicle.value("model_year").toInt();
    if (year < 1950 || year > lastYear)
        errors.insert("model_year", QStringLiteral("The model year must be between 1950 and %1.").arg(lastYear));
    if (vehicle.value("daily_rate").toDouble() <= 0)
        errors.insert("daily_rate", QStringLiteral("The daily rate must be greater than 0 TND."));
    if (vehicle.value("mileage_km").toLongLong() < 0)
        errors.insert("mileage_km", QStringLiteral("The mileage cannot be negative."));
    const int seats = vehicle.value("seat_count").toInt();
    if (seats < 1 || seats > 99) errors.insert("seat_count", QStringLiteral("The seat count must be between 1 and 99."));
    const qsizetype length = text("description").size();
    if (length > 2000) errors.insert("description", QStringLiteral("The description is limited to 2000 characters (currently %1).").arg(length));
    return errors;
}
