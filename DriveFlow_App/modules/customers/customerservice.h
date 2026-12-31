#pragma once

#include "customerrepository.h"
#include "formerrors.h"

#include <QDate>

// Business rules of the Customers module. Contains no SQL and no user interface.
class CustomerService final
{
public:
    static FieldErrors validate(const QVariantMap &customer);

    // Duplicate licences go to errors and block the save. Likely duplicate contacts
    // and licence-expiry remarks go to warnings and may be confirmed by staff.
    bool detectDuplicates(const QVariantMap &customer, const QVariantMap &previous, qint64 id,
                          FieldErrors *errors, QStringList *warnings, QString *error = nullptr) const;
    static QStringList licenceWarnings(const QVariantMap &customer, const QVariantMap &previous);

    bool save(const QVariantMap &customer, qint64 id, QString *error, qint64 *savedId = nullptr, QString *field = nullptr) const;

    // Rule used before a rental starts: active customer and a licence valid on that day.
    bool validateLicence(qint64 customerId, const QDate &rentalStart, QString *reason) const;

private:
    CustomerRepository repository;
};
