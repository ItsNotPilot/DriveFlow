#pragma once

#include <QList>
#include <QSqlQueryModel>
#include <QStringList>
#include <QVariantMap>

struct CustomerFilters
{
    QString search;
    QString licenceStatus = QStringLiteral("ALL");
    QString country = QStringLiteral("ALL");
    QString activity = QStringLiteral("ALL");
};

// The only place that contains SQL for this module.
class CustomerRepository final
{
public:
    // Licences that expire within this many days are reported as "expiring soon".
    static constexpr int ExpiryAlertDays = 30;

    bool findCustomers(QSqlQueryModel *model, const CustomerFilters &filters, QString *error = nullptr) const;
    QVariantMap find(qint64 id, QString *error = nullptr) const;
    bool saveCustomer(const QVariantMap &values, qint64 id, QString *error = nullptr,
                      qint64 *savedId = nullptr, QString *field = nullptr) const;
    // Reservations that prevent a permanent deletion, or -1 on error.
    int historyCount(qint64 id, QString *error = nullptr) const;
    bool archiveOrDelete(qint64 id, QString *message, QString *error = nullptr) const;
    bool restore(qint64 id, QString *error = nullptr) const;
    bool rentalHistory(qint64 id, QSqlQueryModel *reservations, QSqlQueryModel *rentals, QString *error = nullptr) const;
    // Customers that share the licence, phone, e-mail, or full name of the given values.
    bool findSimilar(const QVariantMap &values, qint64 excludedId, QList<QVariantMap> *matches, QString *error = nullptr) const;
    bool licenceAlerts(QSqlQueryModel *model, QString *error = nullptr) const;
    bool summary(int *active, int *expiring, int *expired, QString *error = nullptr) const;
    QStringList countries() const;
};
