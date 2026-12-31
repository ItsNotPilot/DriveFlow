#pragma once

#include <QDate>
#include <QList>
#include <QPair>
#include <QSqlQueryModel>
#include <QVariantMap>

struct VehicleFilters
{
    QString search;
    QString category = QStringLiteral("ALL");
    QString condition = QStringLiteral("ALL");
    QString activity = QStringLiteral("ALL");
    QString fuel = QStringLiteral("ALL");
    QString transmission = QStringLiteral("ALL");
    int yearFrom = 0;      // 0 = no limit, as for the limits below
    int yearTo = 0;
    int minimumSeats = 0;
    int maximumRate = 0;
    // Column name and ascending flag, most important first. Empty = by registration.
    QList<QPair<QString, bool>> sortOrder;
};

class VehicleRepository final
{
public:
    bool load(QSqlQueryModel *model, const VehicleFilters &filters, QString *error = nullptr) const;
    QList<int> modelYears() const;
    QVariantMap find(qint64 id, QString *error = nullptr) const;
    bool save(const QVariantMap &values, qint64 id, QString *error = nullptr,
              qint64 *savedId = nullptr, QString *field = nullptr) const;
    // Reservations, maintenance, and incidents that prevent a permanent deletion, or -1 on error.
    int historyCount(qint64 id, QString *error = nullptr) const;
    bool archiveOrDelete(qint64 id, QString *message, QString *error = nullptr) const;
    bool restore(qint64 id, QString *error = nullptr) const;
    bool available(qint64 id, const QDate &start, const QDate &end, QString *reason = nullptr) const;
    bool history(qint64 id, QSqlQueryModel *reservations, QSqlQueryModel *maintenance,
                 QSqlQueryModel *incidents, QString *error = nullptr) const;
    bool summary(int *total, int *operational, int *service, QString *error = nullptr) const;
};
