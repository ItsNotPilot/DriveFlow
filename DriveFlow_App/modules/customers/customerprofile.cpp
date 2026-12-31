#include "customerprofile.h"
#include "customerrepository.h"
#include "qrcard.h"

#include <QAbstractItemModel>
#include <QDate>
#include <QDateTime>
#include <QFileInfo>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>

namespace {
// Same palette as the vehicle dossier.
const QColor Navy(QStringLiteral("#142331"));
const QColor Teal(QStringLiteral("#1BA89D"));
const QColor Ink(QStringLiteral("#182B39"));
const QColor Muted(QStringLiteral("#667989"));
const QColor Canvas(QStringLiteral("#F3F6F7"));
const QColor White(QStringLiteral("#FFFFFF"));
const QColor Border(QStringLiteral("#DCE5E8"));
const QColor HeaderMuted(QStringLiteral("#B7C7D1"));
const QColor Danger(QStringLiteral("#B3261E"));

// The page is drawn on a 96-dpi A4 grid, then scaled to the device resolution.
constexpr qreal PageWidth = 794;
constexpr qreal PageHeight = 1123;
constexpr int MaxHistoryRows = 11;

void drawText(QPainter &painter, const QRectF &rect, const QString &text, int pointSize, const QColor &color,
              QFont::Weight weight = QFont::Normal, Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    QFont font(QStringLiteral("Segoe UI"));
    font.setPixelSize(qRound(pointSize * 96.0 / 72.0)); // pixels, so text scales with the page
    font.setWeight(weight);
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(rect, int(alignment), QFontMetricsF(font).elidedText(text, Qt::ElideRight, rect.width()));
}

void drawCard(QPainter &painter, const QRectF &rect)
{
    painter.setPen(QPen(Border, 1));
    painter.setBrush(White);
    painter.drawRoundedRect(rect, 12, 12);
}

void drawSpec(QPainter &painter, const QRectF &rect, const QString &label, const QString &value)
{
    drawText(painter, QRectF(rect.left(), rect.top(), rect.width(), 15), label.toUpper(), 8, Muted, QFont::DemiBold);
    drawText(painter, QRectF(rect.left(), rect.top() + 15, rect.width(), 22),
             value.isEmpty() ? QStringLiteral("Not specified") : value, 10, Ink, QFont::DemiBold);
}
}

bool CustomerProfile::exportPdf(const QString &path, qint64 customerId, const QVariantMap &customer,
                                const QAbstractItemModel &reservations, QString *error)
{
    QPdfWriter writer(path);
    writer.setTitle(QStringLiteral("DriveFlow customer profile"));
    writer.setAuthor(QStringLiteral("DriveFlow"));
    writer.setCreator(QStringLiteral("DriveFlow Customers"));
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(), QPageLayout::Millimeter));
    if (!render(&writer, customerId, customer, reservations, error)) return false;
    if (QFileInfo(path).size() < 1000) {
        *error = QStringLiteral("The PDF file was not written correctly.");
        return false;
    }
    return true;
}

bool CustomerProfile::render(QPagedPaintDevice *device, qint64 customerId, const QVariantMap &customer,
                             const QAbstractItemModel &reservations, QString *error)
{
    QPainter painter;
    if (!painter.begin(device)) {
        *error = QStringLiteral("Could not write the document. Check that the file is not open in another program and that the printer is available.");
        return false;
    }
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.scale(device->width() / PageWidth, device->height() / PageHeight);
    const auto text = [&customer](const char *key) { return customer.value(QLatin1String(key)).toString(); };
    const qreal margin = 42;
    const qreal contentWidth = PageWidth - margin * 2;
    painter.fillRect(QRectF(0, 0, PageWidth, PageHeight), Canvas);

    // Brand header, identical to the vehicle dossier.
    painter.fillRect(QRectF(0, 0, PageWidth, 158), Navy);
    painter.fillRect(QRectF(0, 154, PageWidth, 4), Teal);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Teal);
    painter.drawRoundedRect(QRectF(margin, 31, 42, 42), 11, 11);
    drawText(painter, QRectF(margin, 31, 42, 42), QStringLiteral("DF"), 12, White, QFont::Bold, Qt::AlignCenter);
    drawText(painter, QRectF(margin + 54, 29, 220, 24), QStringLiteral("DRIVEFLOW"), 13, White, QFont::Bold);
    drawText(painter, QRectF(margin + 54, 53, 260, 20), QStringLiteral("CUSTOMER OPERATIONS"), 8, HeaderMuted, QFont::DemiBold);
    drawText(painter, QRectF(PageWidth - margin - 230, 35, 230, 22), QStringLiteral("CUSTOMER PROFILE"), 10, White, QFont::Bold,
             Qt::AlignRight | Qt::AlignVCenter);
    drawText(painter, QRectF(PageWidth - margin - 230, 60, 230, 18), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd  ·  HH:mm")),
             8, HeaderMuted, QFont::Normal, Qt::AlignRight | Qt::AlignVCenter);

    const QString activity = text("is_active") == QStringLiteral("N") ? QStringLiteral("ARCHIVED") : QStringLiteral("ACTIVE");
    drawText(painter, QRectF(margin, 186, contentWidth, 20), QStringLiteral("CUSTOMER  /  #%1").arg(customerId, 6, 10, QChar('0')), 9, Teal, QFont::Bold);
    drawText(painter, QRectF(margin, 210, contentWidth - 146, 48), text("first_name") + ' ' + text("last_name"), 24, Ink, QFont::Bold);
    drawText(painter, QRectF(margin, 260, contentWidth, 22), QStringLiteral("%1   ·   REGISTERED %2").arg(activity, text("registered_at")),
             8, Muted, QFont::DemiBold);

    // The code holds only the customer reference, never personal data.
    const QRectF qrCard(PageWidth - margin - 130, 174, 130, 142);
    drawCard(painter, qrCard);
    painter.drawImage(QRectF(qrCard.left() + 10, qrCard.top() + 6, 110, 110), QrCard::image(QrCard::reference(QStringLiteral("CUSTOMER"), customerId), 8));
    drawText(painter, QRectF(qrCard.left() + 4, qrCard.top() + 118, 122, 18), QStringLiteral("SCAN CUSTOMER ID"), 8, Muted, QFont::DemiBold, Qt::AlignCenter);

    const qreal columnWidth = (contentWidth - 52) / 2;
    const qreal leftX = margin + 20;
    const qreal rightX = margin + 32 + columnWidth;

    drawText(painter, QRectF(margin, 300, contentWidth, 23), QStringLiteral("CONTACT"), 9, Navy, QFont::Bold);
    drawCard(painter, QRectF(margin, 328, contentWidth, 132));
    drawSpec(painter, QRectF(leftX, 344, columnWidth, 38), QStringLiteral("Phone"), text("phone"));
    drawSpec(painter, QRectF(rightX, 344, columnWidth, 38), QStringLiteral("E-mail"), text("email"));
    drawText(painter, QRectF(leftX, 392, contentWidth - 40, 15), QStringLiteral("ADDRESS"), 8, Muted, QFont::DemiBold);
    // The longest allowed address (500 characters) needs a smaller font to fit its box.
    const QString address = text("address").simplified();
    QFont addressFont(QStringLiteral("Segoe UI"));
    addressFont.setPixelSize(address.size() > 200 ? 9 : 12);
    painter.setFont(addressFont);
    painter.setPen(Ink);
    painter.drawText(QRectF(leftX, 407, contentWidth - 40, 50), int(Qt::TextWrapAnywhere | Qt::AlignLeft | Qt::AlignTop),
                     address.isEmpty() ? QStringLiteral("Not specified") : address);

    const QDate expiry = customer.value("licence_expiry").toDate();
    const qint64 days = QDate::currentDate().daysTo(expiry);
    const QString status = days < 0 ? QStringLiteral("EXPIRED")
        : days <= CustomerRepository::ExpiryAlertDays ? QStringLiteral("EXPIRING SOON") : QStringLiteral("VALID");
    drawText(painter, QRectF(margin, 480, contentWidth, 23), QStringLiteral("DRIVING LICENCE"), 9, Navy, QFont::Bold);
    drawCard(painter, QRectF(margin, 508, contentWidth, 112));
    drawSpec(painter, QRectF(leftX, 524, columnWidth, 38), QStringLiteral("Licence number"), text("licence_number"));
    drawSpec(painter, QRectF(rightX, 524, columnWidth, 38), QStringLiteral("Issuing country"), text("licence_country"));
    drawSpec(painter, QRectF(leftX, 570, columnWidth, 38), QStringLiteral("Expiry date"), expiry.toString(Qt::ISODate));
    drawText(painter, QRectF(rightX, 570, columnWidth, 15), QStringLiteral("STATUS"), 8, Muted, QFont::DemiBold);
    drawText(painter, QRectF(rightX, 585, columnWidth, 22), status, 10, days < 0 ? Danger : Ink, QFont::Bold);

    const int total = reservations.rowCount();
    const int shown = qMin(total, MaxHistoryRows);
    drawText(painter, QRectF(margin, 640, contentWidth, 23), QStringLiteral("RESERVATION HISTORY (%1)").arg(total), 9, Navy, QFont::Bold);
    drawCard(painter, QRectF(margin, 668, contentWidth, 372));
    if (total == 0) {
        drawText(painter, QRectF(leftX, 684, contentWidth - 40, 22), QStringLiteral("No reservations recorded."), 10, Muted);
    } else {
        // Model columns: code, vehicle, start, end, status, daily rate, total.
        const struct { int column; qreal x; qreal width; const char *title; } columns[] = {
            {0, 0, 105, "Reservation"}, {1, 112, 218, "Vehicle"}, {2, 338, 76, "Start"},
            {3, 420, 76, "End"}, {4, 502, 84, "Status"}, {6, 592, 78, "Total TND"}};
        for (const auto &column : columns)
            drawText(painter, QRectF(leftX + column.x, 682, column.width, 18), QString::fromLatin1(column.title).toUpper(), 8, Muted, QFont::DemiBold);
        for (int row = 0; row < shown; ++row) {
            const qreal y = 706 + row * 27;
            painter.setPen(QPen(Border, 1));
            painter.drawLine(QPointF(leftX, y), QPointF(margin + contentWidth - 20, y));
            for (const auto &column : columns) {
                const QVariant value = reservations.index(row, column.column).data();
                drawText(painter, QRectF(leftX + column.x, y + 3, column.width, 22),
                         column.column == 6 ? QString::number(value.toDouble(), 'f', 3) : value.toString(), 8, Ink);
            }
        }
        if (total > shown)
            drawText(painter, QRectF(leftX, 1010, contentWidth - 40, 20), QStringLiteral("%1 older reservations are not listed.").arg(total - shown), 8, Muted);
    }

    const qreal footerY = PageHeight - 42;
    painter.setPen(QPen(Border, 1));
    painter.drawLine(QPointF(margin, footerY - 10), QPointF(PageWidth - margin, footerY - 10));
    drawText(painter, QRectF(margin, footerY, contentWidth, 18), QStringLiteral("DRIVEFLOW  ·  CONFIDENTIAL CUSTOMER RECORD"), 7, Muted, QFont::DemiBold);
    if (!painter.end()) {
        *error = QStringLiteral("The document could not be completed.");
        return false;
    }
    return true;
}
