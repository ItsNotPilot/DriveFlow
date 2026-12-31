#include "maintenancereport.h"
#include "modules/shared/pdfpage.h"

#include <QAbstractItemModel>
#include <QFileInfo>
#include <QPageSize>
#include <QPdfWriter>

namespace {
constexpr int RowsPerPage = 19;
constexpr int StatusColumn = 6;
constexpr int CostColumn = 8;
}

double MaintenanceReport::totalCost(const QAbstractItemModel &rows, bool completedOnly)
{
    double total = 0;
    for (int row = 0; row < rows.rowCount(); ++row) {
        const QString status = rows.index(row, StatusColumn).data().toString();
        if (completedOnly ? status == QStringLiteral("COMPLETED") : status != QStringLiteral("CANCELLED")) total += rows.index(row, CostColumn).data().toDouble();
    }
    return total;
}

bool MaintenanceReport::exportPdf(const QString &path, const QAbstractItemModel &rows, const QString &filters, QString *error)
{
    QPdfWriter writer(path);
    writer.setTitle(QStringLiteral("DriveFlow maintenance report"));
    writer.setCreator(QStringLiteral("DriveFlow Maintenance"));
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(), QPageLayout::Millimeter));
    if (!render(&writer, rows, filters, error)) return false;
    if (QFileInfo(path).size() < 1000) { *error = QStringLiteral("The PDF file was not written correctly."); return false; }
    return true;
}

bool MaintenanceReport::render(QPagedPaintDevice *device, const QAbstractItemModel &rows, const QString &filters, QString *error)
{
    using namespace PdfPage;
    QPainter painter;
    if (!begin(painter, device, error)) return false;
    const Qt::Alignment right = Qt::AlignRight | Qt::AlignVCenter;
    // Left position and width of each column on the page.
    const qreal vehicleX = Margin + 14, periodX = 142, workX = 238, providerX = 446, statusX = 566, costX = 660;
    const int count = rows.rowCount();
    const int pages = qMax(1, (count + RowsPerPage - 1) / RowsPerPage);
    for (int page = 0; page < pages; ++page) {
        if (page && !device->newPage()) { *error = QStringLiteral("Could not start a new page."); return false; }
        frame(painter, QStringLiteral("MAINTENANCE AND INCIDENTS"), QStringLiteral("MAINTENANCE REPORT"),
              QStringLiteral("DRIVEFLOW  ·  MAINTENANCE COST REPORT  ·  PAGE %1 OF %2").arg(page + 1).arg(pages));
        text(painter, QRectF(Margin, 126, 460, 30), QStringLiteral("Maintenance costs"), 16, Ink, QFont::Bold);
        text(painter, QRectF(Margin, 156, 420, 20), filters, 8, Muted, QFont::DemiBold);
        text(painter, QRectF(Width - Margin - 220, 126, 220, 30), QString::number(totalCost(rows), 'f', 3) + QStringLiteral(" TND"), 15, Teal, QFont::Bold, right);
        text(painter, QRectF(Width - Margin - 280, 156, 280, 20), QStringLiteral("COMPLETED: %1 TND  ·  %2 %3").arg(totalCost(rows, true), 0, 'f', 3).arg(count).arg(count == 1 ? QStringLiteral("RECORD") : QStringLiteral("RECORDS")), 8, Muted, QFont::DemiBold, right);

        const int first = page * RowsPerPage, last = qMin(count, first + RowsPerPage);
        card(painter, QRectF(Margin, 188, ContentWidth, 36 + (last - first) * 44));
        const auto heading = [&painter](qreal x, qreal width, const QString &label, Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter) {
            text(painter, QRectF(x, 194, width, 24), label, 7, Muted, QFont::Bold, alignment);
        };
        heading(vehicleX, 82, QStringLiteral("VEHICLE"));
        heading(periodX, 90, QStringLiteral("START / END"));
        heading(workX, 200, QStringLiteral("WORK / TYPE"));
        heading(providerX, 114, QStringLiteral("PROVIDER"));
        heading(statusX, 90, QStringLiteral("STATUS / KM"));
        heading(costX, 78, QStringLiteral("COST (TND)"), right);
        for (int row = first; row < last; ++row) {
            const qreal y = 224 + (row - first) * 44;
            const auto value = [&rows, row](int column) {
                const QVariant data = rows.index(row, column).data();
                return data.isNull() ? QString() : data.toString(); // an empty number would otherwise read as 0
            };
            line(painter, Margin, Width - Margin, y);
            text(painter, QRectF(vehicleX, y + 4, 82, 18), value(0), 9, Ink, QFont::Bold);
            text(painter, QRectF(periodX, y + 4, 90, 18), value(1), 8, Ink);
            text(painter, QRectF(periodX, y + 21, 90, 18), value(2), 8, Muted);
            text(painter, QRectF(workX, y + 4, 200, 18), value(4), 8, Ink, QFont::DemiBold);
            text(painter, QRectF(workX, y + 21, 200, 18), value(3), 7, Muted);
            text(painter, QRectF(providerX, y + 4, 114, 18), value(5).isEmpty() ? QStringLiteral("Not chosen") : value(5), 8, Ink);
            text(painter, QRectF(statusX, y + 4, 90, 18), value(6), 7, Ink, QFont::DemiBold);
            text(painter, QRectF(statusX, y + 21, 90, 18), value(7).isEmpty() ? QString() : value(7) + QStringLiteral(" km"), 7, Muted);
            text(painter, QRectF(costX, y + 4, 78, 18), QString::number(rows.index(row, CostColumn).data().toDouble(), 'f', 3), 9, Ink, QFont::Bold, right);
        }
    }
    if (!painter.end()) { *error = QStringLiteral("The document could not be completed."); return false; }
    return true;
}
