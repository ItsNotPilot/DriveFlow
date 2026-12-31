#pragma once

#include <QColor>
#include <QDateTime>
#include <QFontMetricsF>
#include <QPagedPaintDevice>
#include <QPainter>

// Drawing helpers for the DriveFlow A4 documents. Pages use a 96-dpi grid, scaled to the device.
namespace PdfPage {
inline const QColor Navy(QStringLiteral("#142331"));
inline const QColor Teal(QStringLiteral("#1BA89D"));
inline const QColor Ink(QStringLiteral("#182B39"));
inline const QColor Muted(QStringLiteral("#667989"));
inline const QColor Canvas(QStringLiteral("#F3F6F7"));
inline const QColor Border(QStringLiteral("#DCE5E8"));
inline const QColor HeaderMuted(QStringLiteral("#B7C7D1"));
constexpr qreal Width = 794;
constexpr qreal Height = 1123;
constexpr qreal Margin = 42;
constexpr qreal ContentWidth = Width - Margin * 2;

inline void text(QPainter &painter, const QRectF &rect, const QString &value, int pointSize, const QColor &color,
                 QFont::Weight weight = QFont::Normal, Qt::Alignment alignment = Qt::AlignLeft | Qt::AlignVCenter)
{
    QFont font(QStringLiteral("Segoe UI"));
    font.setPixelSize(qRound(pointSize * 96.0 / 72.0)); // pixels, so text scales with the page
    font.setWeight(weight);
    painter.setFont(font);
    painter.setPen(color);
    painter.drawText(rect, int(alignment), QFontMetricsF(font).elidedText(value, Qt::ElideRight, rect.width()));
}

inline void card(QPainter &painter, const QRectF &rect)
{
    painter.setPen(QPen(Border, 1));
    painter.setBrush(Qt::white);
    painter.drawRoundedRect(rect, 12, 12);
}

inline void line(QPainter &painter, qreal x1, qreal x2, qreal y, const QColor &color = Border)
{
    painter.setPen(QPen(color, 1));
    painter.drawLine(QPointF(x1, y), QPointF(x2, y));
}

inline void spec(QPainter &painter, qreal x, qreal y, qreal width, const QString &label, const QString &value)
{
    text(painter, QRectF(x, y, width, 15), label.toUpper(), 8, Muted, QFont::DemiBold);
    text(painter, QRectF(x, y + 15, width, 22), value.isEmpty() ? QStringLiteral("Not specified") : value, 10, Ink, QFont::DemiBold);
}

inline bool begin(QPainter &painter, QPagedPaintDevice *device, QString *error)
{
    if (!painter.begin(device)) {
        *error = QStringLiteral("Could not write the document. Check that the file is not open in another program and that the printer is available.");
        return false;
    }
    painter.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    painter.scale(device->width() / Width, device->height() / Height);
    return true;
}

// Background, brand header, and footer of one page.
inline void frame(QPainter &painter, const QString &area, const QString &title, const QString &footer)
{
    painter.fillRect(QRectF(0, 0, Width, Height), Canvas);
    painter.fillRect(QRectF(0, 0, Width, 104), Navy);
    painter.fillRect(QRectF(0, 100, Width, 4), Teal);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Teal);
    painter.drawRoundedRect(QRectF(Margin, 29, 42, 42), 11, 11);
    text(painter, QRectF(Margin, 29, 42, 42), QStringLiteral("DF"), 12, Qt::white, QFont::Bold, Qt::AlignCenter);
    text(painter, QRectF(Margin + 54, 27, 220, 24), QStringLiteral("DRIVEFLOW"), 13, Qt::white, QFont::Bold);
    text(painter, QRectF(Margin + 54, 51, 260, 20), area, 8, HeaderMuted, QFont::DemiBold);
    const Qt::Alignment right = Qt::AlignRight | Qt::AlignVCenter;
    text(painter, QRectF(Width - Margin - 300, 29, 300, 22), title, 10, Qt::white, QFont::Bold, right);
    text(painter, QRectF(Width - Margin - 300, 53, 300, 18), QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd  ·  HH:mm")), 8, HeaderMuted, QFont::Normal, right);
    line(painter, Margin, Width - Margin, Height - 52);
    text(painter, QRectF(Margin, Height - 42, ContentWidth, 18), footer, 7, Muted, QFont::DemiBold);
}
}
