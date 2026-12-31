#pragma once

#include <QVariantMap>

class QAbstractItemModel;
class QPagedPaintDevice;
class QString;

// One-page customer profile, used for both the PDF export and the printer.
class CustomerProfile final
{
public:
    static bool exportPdf(const QString &path, qint64 customerId, const QVariantMap &customer,
                          const QAbstractItemModel &reservations, QString *error);
    // The device must use a full A4 page.
    static bool render(QPagedPaintDevice *device, qint64 customerId, const QVariantMap &customer,
                       const QAbstractItemModel &reservations, QString *error);
};
