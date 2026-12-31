#pragma once

#include <QString>

class QAbstractItemModel;
class QPagedPaintDevice;

// Cost report in A4 pages, used for both the PDF export and the printer.
// The rows are those of MaintenanceRepository::costReport().
class MaintenanceReport final
{
public:
    // Cancelled work is listed but never counted.
    static double totalCost(const QAbstractItemModel &rows, bool completedOnly = false);
    static bool exportPdf(const QString &path, const QAbstractItemModel &rows, const QString &filters, QString *error);
    // The device must use a full A4 page.
    static bool render(QPagedPaintDevice *device, const QAbstractItemModel &rows, const QString &filters, QString *error);
};
