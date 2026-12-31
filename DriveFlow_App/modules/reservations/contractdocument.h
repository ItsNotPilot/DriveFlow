#pragma once

#include <QVariantMap>

class QPagedPaintDevice;
class QString;

// One-page rental contract, used for both the PDF export and the printer.
// It shows the customer reference only: names and signatures are written by hand on the printed copy.
class ContractDocument final
{
public:
    static bool exportPdf(const QString &path, const QVariantMap &reservation, QString *error);
    // The device must use a full A4 page.
    static bool render(QPagedPaintDevice *device, const QVariantMap &reservation, QString *error);
};
