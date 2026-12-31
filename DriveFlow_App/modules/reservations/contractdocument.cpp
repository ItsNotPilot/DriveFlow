#include "contractdocument.h"
#include "modules/shared/pdfpage.h"
#include "modules/shared/qrcard.h"

#include <QDate>
#include <QFileInfo>
#include <QPageSize>
#include <QPdfWriter>

bool ContractDocument::exportPdf(const QString &path, const QVariantMap &reservation, QString *error)
{
    QPdfWriter writer(path);
    writer.setTitle(QStringLiteral("DriveFlow rental contract"));
    writer.setCreator(QStringLiteral("DriveFlow Reservations"));
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait, QMarginsF(), QPageLayout::Millimeter));
    if (!render(&writer, reservation, error)) return false;
    if (QFileInfo(path).size() < 1000) { *error = QStringLiteral("The PDF file was not written correctly."); return false; }
    return true;
}

bool ContractDocument::render(QPagedPaintDevice *device, const QVariantMap &reservation, QString *error)
{
    using namespace PdfPage;
    QPainter painter;
    if (!begin(painter, device, error)) return false;
    const auto value = [&reservation](const char *key) { return reservation.value(QLatin1String(key)).toString(); };
    const auto money = [&reservation](const char *key) { return QString::number(reservation.value(QLatin1String(key)).toDouble(), 'f', 3) + QStringLiteral(" TND"); };
    const QDate start = reservation.value("start_date").toDate();
    const QDate end = reservation.value("end_date").toDate();
    const qreal column = (ContentWidth - 52) / 2, left = Margin + 20, right = Margin + 32 + column;
    const auto section = [&painter](qreal y, qreal height, const QString &title) {
        text(painter, QRectF(Margin, y, ContentWidth, 23), title, 9, Navy, QFont::Bold);
        card(painter, QRectF(Margin, y + 28, ContentWidth, height));
    };
    frame(painter, QStringLiteral("RESERVATIONS AND CONTRACTS"), QStringLiteral("RENTAL CONTRACT"), QStringLiteral("DRIVEFLOW  ·  RENTAL CONTRACT  ·  ") + value("reservation_code"));

    text(painter, QRectF(Margin, 136, 460, 20), QStringLiteral("CONTRACT"), 9, Teal, QFont::Bold);
    text(painter, QRectF(Margin, 160, 520, 48), value("reservation_code"), 24, Ink, QFont::Bold);
    text(painter, QRectF(Margin, 212, 520, 22), QStringLiteral("%1   ·   BOOKED %2").arg(value("status"), value("created_on")), 8, Muted, QFont::DemiBold);
    const QRectF code(Width - Margin - 130, 124, 130, 142);
    card(painter, code);
    painter.drawImage(QRectF(code.left() + 10, code.top() + 6, 110, 110), QrCard::image(QrCard::reference(QStringLiteral("RESERVATION"), reservation.value("reservation_id").toLongLong()), 8));
    text(painter, QRectF(code.left() + 4, code.top() + 118, 122, 18), QStringLiteral("SCAN CONTRACT ID"), 8, Muted, QFont::DemiBold, Qt::AlignCenter);

    section(262, 108, QStringLiteral("VEHICLE"));
    spec(painter, left, 304, column, QStringLiteral("Vehicle"), value("make") + ' ' + value("model"));
    spec(painter, right, 304, column, QStringLiteral("Registration"), value("registration_no"));
    spec(painter, left, 348, column, QStringLiteral("Category and year"), value("category") + QStringLiteral(" · ") + value("model_year"));
    spec(painter, right, 348, column, QStringLiteral("Fuel, transmission, seats"), QStringLiteral("%1 · %2 · %3").arg(value("fuel_type"), value("transmission"), value("seat_count")));

    section(414, 108, QStringLiteral("RENTAL PERIOD"));
    spec(painter, left, 456, column, QStringLiteral("Start date"), start.toString(Qt::ISODate));
    spec(painter, right, 456, column, QStringLiteral("Return date (not charged)"), end.toString(Qt::ISODate));
    spec(painter, left, 500, column, QStringLiteral("Vehicle handed over"), value("picked_up").isEmpty() ? QStringLiteral("Not yet") : value("picked_up"));
    spec(painter, right, 500, column, QStringLiteral("Vehicle returned"), value("returned").isEmpty() ? QStringLiteral("Not yet") : value("returned"));

    section(566, 66, QStringLiteral("PRICE"));
    spec(painter, left, 608, 180, QStringLiteral("Agreed daily rate"), money("agreed_daily_rate"));
    spec(painter, left + 220, 608, 140, QStringLiteral("Rental days"), QString::number(start.daysTo(end)));
    text(painter, QRectF(right + 60, 606, column - 60, 15), QStringLiteral("CONTRACT TOTAL"), 8, Muted, QFont::DemiBold);
    text(painter, QRectF(right + 60, 621, column - 60, 30), money("total_price"), 15, Teal, QFont::Bold);

    section(676, 146, QStringLiteral("CUSTOMER  /  #%1").arg(reservation.value("customer_id").toLongLong(), 6, 10, QChar('0')));
    const auto blank = [&painter](qreal x, qreal y, qreal width, const QString &label) {
        text(painter, QRectF(x, y, width, 15), label.toUpper(), 8, Muted, QFont::DemiBold);
        line(painter, x, x + width, y + 42, Muted);
    };
    blank(left, 718, column, QStringLiteral("Full name"));
    blank(right, 718, column, QStringLiteral("Driving licence number"));
    text(painter, QRectF(left, 790, ContentWidth - 40, 28), QStringLiteral("To be completed by hand. The customer record holds these details."), 8, Muted);

    text(painter, QRectF(Margin, 868, ContentWidth, 18), QStringLiteral("The daily rate is fixed for this contract, even if the vehicle's rate changes later."), 8, Ink);
    text(painter, QRectF(Margin, 886, ContentWidth, 18), QStringLiteral("The vehicle must be returned on the return date. That day is not charged."), 8, Ink);
    blank(Margin, 926, column, QStringLiteral("Customer signature and date"));
    blank(right, 926, column, QStringLiteral("Agency signature and date"));
    if (!painter.end()) { *error = QStringLiteral("The document could not be completed."); return false; }
    return true;
}
