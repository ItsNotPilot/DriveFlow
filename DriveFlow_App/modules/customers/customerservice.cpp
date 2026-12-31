#include "customerservice.h"

#include <QRegularExpression>

FieldErrors CustomerService::validate(const QVariantMap &customer)
{
    static const QRegularExpression namePattern(QStringLiteral("^\\p{L}[\\p{L}\\p{M} .'’-]*$"));
    static const QRegularExpression phonePattern(QStringLiteral("^\\+?[0-9][0-9 ().-]*$"));
    static const QRegularExpression notDigit(QStringLiteral("[^0-9]"));
    static const QRegularExpression emailPattern(QStringLiteral(
        "^[A-Za-z0-9](?:[A-Za-z0-9_%+-]|\\.(?!\\.))*@(?:[A-Za-z0-9](?:[A-Za-z0-9-]*[A-Za-z0-9])?\\.)+[A-Za-z]{2,}$"));
    static const QRegularExpression licencePattern(QStringLiteral("^[A-Z0-9][A-Z0-9 /-]{2,78}[A-Z0-9]$"));
    static const QRegularExpression digit(QStringLiteral("[0-9]"));
    static const QRegularExpression countryPattern(QStringLiteral("^[A-Z]{2}$"));

    FieldErrors errors;
    const auto text = [&customer](const char *key) { return customer.value(QLatin1String(key)).toString().trimmed(); };

    const auto checkName = [&](const char *key, const QString &label) {
        const QString value = text(key);
        if (value.isEmpty()) errors.insert(key, QStringLiteral("Enter the %1.").arg(label));
        else if (value.size() < 2 || value.size() > 100 || !namePattern.match(value).hasMatch())
            errors.insert(key, QStringLiteral("The %1 must have at least 2 letters and contain no digits or symbols.").arg(label));
    };
    checkName("first_name", QStringLiteral("first name"));
    checkName("last_name", QStringLiteral("last name"));

    const QString phone = text("phone");
    const qsizetype digits = QString(phone).remove(notDigit).size();
    if (phone.isEmpty()) errors.insert("phone", QStringLiteral("Enter the phone number."));
    else if (phone.size() > 40 || digits < 8 || digits > 15 || !phonePattern.match(phone).hasMatch())
        errors.insert("phone", QStringLiteral("Enter 8 to 15 digits, with an optional + prefix (example: +216 20 123 456)."));

    const QString email = text("email");
    if (!email.isEmpty() && (email.size() > 254 || !emailPattern.match(email).hasMatch()))
        errors.insert("email", QStringLiteral("Enter a valid e-mail address (example: name@example.com) or leave it empty."));

    const qsizetype addressLength = text("address").size();
    if (addressLength > 500) errors.insert("address", QStringLiteral("The address is limited to 500 characters (currently %1).").arg(addressLength));

    const QString licence = text("licence_number");
    if (licence.isEmpty()) errors.insert("licence_number", QStringLiteral("Enter the driving licence number."));
    else if (!licencePattern.match(licence).hasMatch() || !digit.match(licence).hasMatch())
        errors.insert("licence_number", QStringLiteral("Use 4 to 80 letters, digits, spaces, / or -, with at least one digit (example: 12/345678)."));
    if (!countryPattern.match(text("licence_country")).hasMatch())
        errors.insert("licence_country", QStringLiteral("Choose the country that issued the licence."));
    if (!customer.value("licence_expiry").toDate().isValid())
        errors.insert("licence_expiry", QStringLiteral("Enter the licence expiry date."));
    return errors;
}

bool CustomerService::detectDuplicates(const QVariantMap &customer, const QVariantMap &previous, qint64 id,
                                       FieldErrors *errors, QStringList *warnings, QString *error) const
{
    QList<QVariantMap> matches;
    if (!repository.findSimilar(customer, id, &matches, error)) return false;

    // While editing, contact details that were already accepted are not questioned again.
    const auto changed = [&](const char *key) {
        return customer.value(QLatin1String(key)).toString() != previous.value(QLatin1String(key)).toString();
    };
    for (const QVariantMap &match : std::as_const(matches)) {
        const QString name = match.value("name").toString()
            + (match.value("is_active").toString() == QStringLiteral("N") ? QStringLiteral(" (archived)") : QString());
        if (match.value("same_licence").toBool()) {
            errors->insert("licence_number", QStringLiteral("This licence number already belongs to %1.").arg(name));
            continue;
        }
        QStringList reasons;
        if (match.value("same_phone").toBool() && changed("phone")) reasons.append(QStringLiteral("phone number"));
        if (match.value("same_email").toBool() && changed("email")) reasons.append(QStringLiteral("e-mail"));
        if (match.value("same_name").toBool() && (changed("first_name") || changed("last_name"))) reasons.append(QStringLiteral("full name"));
        if (!reasons.isEmpty()) warnings->append(QStringLiteral("%1 has the same %2.").arg(name, reasons.join(QStringLiteral(" and "))));
    }
    return true;
}

QStringList CustomerService::licenceWarnings(const QVariantMap &customer, const QVariantMap &previous)
{
    const QDate expiry = customer.value("licence_expiry").toDate();
    if (expiry == previous.value("licence_expiry").toDate()) return {};
    const qint64 days = QDate::currentDate().daysTo(expiry);
    const QString date = expiry.toString(Qt::ISODate);
    if (days < 0) return {QStringLiteral("The licence expired on %1. This customer cannot start a rental.").arg(date)};
    if (days <= CustomerRepository::ExpiryAlertDays) return {QStringLiteral("The licence expires soon, on %1.").arg(date)};
    return {};
}

bool CustomerService::save(const QVariantMap &customer, qint64 id, QString *error, qint64 *savedId, QString *field) const
{
    const FieldErrors errors = validate(customer);
    if (!errors.isEmpty()) {
        if (field) *field = errors.firstKey();
        if (error) *error = errors.first();
        return false;
    }
    return repository.saveCustomer(customer, id, error, savedId, field);
}

bool CustomerService::validateLicence(qint64 customerId, const QDate &rentalStart, QString *reason) const
{
    const QVariantMap customer = repository.find(customerId, reason);
    if (customer.isEmpty()) return false;
    if (customer.value("is_active").toString() != QStringLiteral("Y")) {
        *reason = QStringLiteral("This customer is archived and cannot rent a vehicle.");
        return false;
    }
    const QDate expiry = customer.value("licence_expiry").toDate();
    if (expiry < rentalStart) {
        *reason = QStringLiteral("Rental blocked: the licence expires on %1, before the rental starts.").arg(expiry.toString(Qt::ISODate));
        return false;
    }
    *reason = QStringLiteral("Licence valid on the rental start date (expires on %1).").arg(expiry.toString(Qt::ISODate));
    return true;
}
