#include "vehicledossier.h"

#include "qrcard.h"

#include <QDateTime>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QImage>
#include <QMarginsF>
#include <QPainter>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextOption>

#include <exception>

namespace {
const QColor Navy(QStringLiteral("#142331"));
const QColor NavyLight(QStringLiteral("#213748"));
const QColor Teal(QStringLiteral("#1BA89D"));
const QColor TealPale(QStringLiteral("#E5F4F1"));
const QColor Gold(QStringLiteral("#E8B968"));
const QColor Ink(QStringLiteral("#182B39"));
const QColor Muted(QStringLiteral("#667989"));
const QColor Canvas(QStringLiteral("#F3F6F7"));
const QColor White(QStringLiteral("#FFFFFF"));
const QColor Border(QStringLiteral("#DCE5E8"));

void drawText(QPainter &painter, const QRectF &rect, const QString &text,
              int pointSize, const QColor &color, QFont::Weight weight = QFont::Normal,
              Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    QFont font(QStringLiteral("Segoe UI"));
    font.setPointSize(pointSize);
    font.setWeight(weight);
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(rect, alignment, text);
}

void drawCard(QPainter &painter, const QRectF &rect, const QColor &fill = White)
{
    painter.setPen(QPen(Border, 1));
    painter.setBrush(fill);
    painter.drawRoundedRect(rect, 12, 12);
}

void drawMetric(QPainter &painter, const QRectF &rect, const QString &label, const QString &value)
{
    drawCard(painter, rect);
    drawText(painter, rect.adjusted(16, 12, -12, -rect.height() / 2), label.toUpper(), 8, Muted, QFont::DemiBold);
    drawText(painter, rect.adjusted(16, rect.height() / 2 - 2, -12, -10), value, 14, Ink, QFont::Bold);
}

void drawSpec(QPainter &painter, const QRectF &rect, const QString &label, const QString &value)
{
    drawText(painter, QRectF(rect.left(), rect.top(), rect.width(), 15), label.toUpper(), 8, Muted, QFont::DemiBold);
    drawText(painter, QRectF(rect.left(), rect.top() + 15, rect.width(), 22), value.isEmpty() ? QStringLiteral("Not specified") : value,
             10, Ink, QFont::DemiBold);
}

QString safeFilePart(QString value)
{
    value.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_-]+")), QStringLiteral("_"));
    while (value.startsWith('_')) value.remove(0, 1);
    while (value.endsWith('_')) value.chop(1);
    return value.isEmpty() ? QStringLiteral("VEHICLE") : value;
}

bool paintDossier(const QString &pdfPath, qint64 vehicleId, const QVariantMap &vehicle,
                  const QImage &qrImage, QString *error)
{
    QPdfWriter writer(pdfPath);
    writer.setTitle(QStringLiteral("DriveFlow vehicle dossier - %1").arg(vehicle.value("registration_no").toString()));
    writer.setAuthor(QStringLiteral("DriveFlow Fleet Operations"));
    writer.setCreator(QStringLiteral("DriveFlow Vehicles"));
    writer.setResolution(96);
    writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait,
                                     QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter));

    QPainter painter;
    if (!painter.begin(&writer)) {
        if (error) *error = QStringLiteral("Could not open the PDF for writing.");
        return false;
    }
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF page(writer.pageLayout().fullRectPixels(writer.resolution()));
    const qreal margin = 42;
    const qreal contentWidth = page.width() - margin * 2;
    painter.fillRect(page, Canvas);

    // Brand header: a dark fleet-blue band with a restrained teal edge.
    painter.fillRect(QRectF(0, 0, page.width(), 158), Navy);
    painter.fillRect(QRectF(0, 154, page.width(), 4), Teal);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Teal);
    painter.drawRoundedRect(QRectF(margin, 31, 42, 42), 11, 11);
    drawText(painter, QRectF(margin, 31, 42, 42), QStringLiteral("DF"), 12, White, QFont::Bold, Qt::AlignCenter);
    drawText(painter, QRectF(margin + 54, 29, 220, 24), QStringLiteral("DRIVEFLOW"), 13, White, QFont::Bold);
    drawText(painter, QRectF(margin + 54, 53, 260, 20), QStringLiteral("FLEET OPERATIONS"), 8, QColor("#B7C7D1"), QFont::DemiBold);
    drawText(painter, QRectF(page.width() - margin - 230, 35, 230, 22), QStringLiteral("VEHICLE DOSSIER"), 10, White, QFont::Bold,
             Qt::AlignRight | Qt::AlignVCenter);
    drawText(painter, QRectF(page.width() - margin - 230, 60, 230, 18),
             QDateTime::currentDateTime().toString(QStringLiteral("dd MMM yyyy  ·  HH:mm")), 8, QColor("#B7C7D1"),
             QFont::Normal, Qt::AlignRight | Qt::AlignVCenter);

    const qreal qrCardWidth = 174;
    const QRectF qrCard(page.width() - margin - qrCardWidth, 184, qrCardWidth, 182);
    drawCard(painter, qrCard);
    const int qrSide = 116;
    const QRectF qrRect(qrCard.center().x() - qrSide / 2, qrCard.top() + 13, qrSide, qrSide);
    painter.drawImage(qrRect, qrImage);
    drawText(painter, QRectF(qrCard.left() + 8, qrRect.bottom() + 5, qrCard.width() - 16, 19),
             QStringLiteral("SCAN VEHICLE ID"), 8, Muted, QFont::DemiBold, Qt::AlignCenter);

    const qreal leftWidth = contentWidth - qrCardWidth - 18;
    drawText(painter, QRectF(margin, 190, leftWidth, 20),
             QStringLiteral("VEHICLE  /  #%1").arg(vehicleId, 6, 10, QChar('0')), 9, Teal, QFont::Bold);
    const QString makeModel = QStringLiteral("%1 %2").arg(vehicle.value("make").toString(), vehicle.value("model").toString()).trimmed();
    drawText(painter, QRectF(margin, 218, leftWidth, 54), makeModel, 24, Ink, QFont::Bold);
    drawText(painter, QRectF(margin, 271, leftWidth, 28), vehicle.value("registration_no").toString(), 15, NavyLight, QFont::DemiBold);

    const QString active = vehicle.value("is_active", QStringLiteral("Y")).toString() == QStringLiteral("N")
            ? QStringLiteral("ARCHIVED") : QStringLiteral("ACTIVE FLEET");
    const QString condition = vehicle.value("condition_status").toString().replace('_', ' ');
    const QString category = vehicle.value("category").toString().replace('_', ' ');
    drawText(painter, QRectF(margin, 307, leftWidth, 24),
             QStringLiteral("%1   ·   %2   ·   %3").arg(category, condition, active), 8,
             condition == QStringLiteral("OPERATIONAL") && active == QStringLiteral("ACTIVE FLEET") ? Teal : Muted, QFont::DemiBold);

    const qreal metricGap = 12;
    const qreal metricWidth = (contentWidth - metricGap * 2) / 3;
    const qreal metricY = 388;
    drawMetric(painter, QRectF(margin, metricY, metricWidth, 74), QStringLiteral("Model year"), vehicle.value("model_year").toString());
    drawMetric(painter, QRectF(margin + metricWidth + metricGap, metricY, metricWidth, 74), QStringLiteral("Mileage"),
               QStringLiteral("%1 km").arg(vehicle.value("mileage_km").toString()));
    drawMetric(painter, QRectF(margin + (metricWidth + metricGap) * 2, metricY, metricWidth, 74), QStringLiteral("Daily rate"),
               QStringLiteral("%1 TND / day").arg(vehicle.value("daily_rate").toString()));

    drawText(painter, QRectF(margin, 477, contentWidth, 23), QStringLiteral("VEHICLE SPECIFICATIONS"), 9, Navy, QFont::Bold);
    const QRectF specsCard(margin, 508, contentWidth, 205);
    drawCard(painter, specsCard);
    const qreal columnWidth = (contentWidth - 52) / 2;
    const qreal leftX = margin + 20;
    const qreal rightX = margin + 32 + columnWidth;
    const qreal rowY[] = {526, 571, 616, 661};
    drawSpec(painter, QRectF(leftX, rowY[0], columnWidth - 10, 38), QStringLiteral("Category"), category);
    drawSpec(painter, QRectF(rightX, rowY[0], columnWidth - 10, 38), QStringLiteral("Fuel type"), vehicle.value("fuel_type").toString());
    drawSpec(painter, QRectF(leftX, rowY[1], columnWidth - 10, 38), QStringLiteral("Transmission"), vehicle.value("transmission").toString());
    drawSpec(painter, QRectF(rightX, rowY[1], columnWidth - 10, 38), QStringLiteral("Seats"), vehicle.value("seat_count").toString());
    drawSpec(painter, QRectF(leftX, rowY[2], columnWidth - 10, 38), QStringLiteral("Condition"), condition);
    drawSpec(painter, QRectF(rightX, rowY[2], columnWidth - 10, 38), QStringLiteral("Fleet status"), active);
    drawSpec(painter, QRectF(leftX, rowY[3], columnWidth - 10, 38), QStringLiteral("Vehicle ID"), QString::number(vehicleId));
    drawSpec(painter, QRectF(rightX, rowY[3], columnWidth - 10, 38), QStringLiteral("Registration"), vehicle.value("registration_no").toString());

    const qreal descriptionY = 737;
    drawText(painter, QRectF(margin, descriptionY, contentWidth, 22), QStringLiteral("NOTES"), 9, Navy, QFont::Bold);
    const QRectF descriptionCard(margin, descriptionY + 29, contentWidth, 156);
    drawCard(painter, descriptionCard);
    const QString description = vehicle.value("description").toString().trimmed().isEmpty()
            ? QStringLiteral("No additional vehicle notes were recorded.")
            : vehicle.value("description").toString().trimmed();
    QFont noteFont(QStringLiteral("Segoe UI"));
    noteFont.setPointSize(9);
    painter.setFont(noteFont);
    painter.setPen(Ink);
    painter.drawText(descriptionCard.adjusted(18, 15, -18, -15), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, description);

    const qreal footerY = page.height() - 42;
    painter.setPen(QPen(Border, 1));
    painter.drawLine(QPointF(margin, footerY - 10), QPointF(page.width() - margin, footerY - 10));
    drawText(painter, QRectF(margin, footerY, contentWidth, 18),
             QStringLiteral("DRIVEFLOW  ·  INTERNAL FLEET RECORD  ·  GENERATED %1")
                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("dd/MM/yyyy HH:mm"))),
             7, Muted, QFont::DemiBold);

    painter.end();
    const QFileInfo pdfInfo(pdfPath);
    if (!pdfInfo.exists() || pdfInfo.size() < 1000) {
        if (error) *error = QStringLiteral("The PDF file was not written correctly.");
        return false;
    }
    return true;
}
}

bool VehicleDossier::create(qint64 vehicleId, const QVariantMap &vehicle,
                            QString *pdfPath, QString *qrPath, QString *error)
{
    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    const QString outputDir = QDir(desktop.isEmpty() ? QDir::homePath() : desktop)
                                  .filePath(QStringLiteral("DriveFlow/Vehicle Dossiers"));
    if (!QDir().mkpath(outputDir)) {
        if (error) *error = QStringLiteral("Could not create the Vehicle Dossiers folder on the Desktop.");
        return false;
    }

    const QString registration = safeFilePart(vehicle.value("registration_no").toString());
    const QString stem = QStringLiteral("Vehicle_%1_%2").arg(registration).arg(vehicleId, 6, 10, QChar('0'));
    const QString imagePath = QDir(outputDir).filePath(stem + QStringLiteral("_QR.png"));
    const QString documentPath = QDir(outputDir).filePath(stem + QStringLiteral("_Dossier.pdf"));
    // The specification allows only an opaque reference in the QR code, never vehicle details.
    const QString payload = QrCard::reference(QStringLiteral("VEHICLE"), vehicleId);

    try {
        const QImage qrImage = QrCard::image(payload, 9);
        if (qrImage.isNull() || !qrImage.save(imagePath, "PNG")) {
            if (error) *error = QStringLiteral("Could not save the vehicle QR image.");
            return false;
        }
        if (!paintDossier(documentPath, vehicleId, vehicle, qrImage, error)) return false;
    } catch (const std::exception &exception) {
        if (error) *error = QStringLiteral("Could not generate the vehicle QR code: %1").arg(QString::fromUtf8(exception.what()));
        return false;
    }

    if (pdfPath) *pdfPath = documentPath;
    if (qrPath) *qrPath = imagePath;
    return true;
}
