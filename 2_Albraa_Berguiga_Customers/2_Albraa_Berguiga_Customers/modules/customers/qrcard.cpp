#include "qrcard.h"

#include "qr/qrcodegen.hpp"

#include <QFileDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

namespace {
constexpr int CodeSide = 148;
constexpr int QuietZone = 4; // white border, in modules, required by QR readers

void setState(QLabel *label, const QString &name)
{
    label->setObjectName(name);
    label->style()->unpolish(label);
    label->style()->polish(label);
}
}

QrCard::QrCard(const QString &text, QWidget *parent) : QFrame(parent), emptyText(text)
{
    setObjectName(QStringLiteral("contentCard"));
    setFixedWidth(CodeSide + 36);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(5);
    code = new QLabel(this);
    code->setFixedSize(CodeSide, CodeSide);
    code->setAlignment(Qt::AlignCenter);
    code->setWordWrap(true);
    number = new QLabel(this);
    number->setObjectName(QStringLiteral("metricCaption"));
    number->setAlignment(Qt::AlignCenter);
    title = new QLabel(this);
    title->setAlignment(Qt::AlignCenter);
    save = new QPushButton(QStringLiteral("Save QR image"), this);
    save->setAutoDefault(false);
    layout->addWidget(code, 0, Qt::AlignHCenter);
    layout->addWidget(number);
    layout->addWidget(title);
    layout->addWidget(save);
    connect(save, &QPushButton::clicked, this, &QrCard::saveImage);
    clear();
}

QString QrCard::reference(const QString &kind, qint64 id)
{
    return QStringLiteral("DRIVEFLOW|%1|%2").arg(kind).arg(id, 6, 10, QChar('0'));
}

QImage QrCard::image(const QString &text, int modulePixels)
{
    const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(text.toUtf8().constData(), qrcodegen::QrCode::Ecc::QUARTILE);
    const int side = (qr.getSize() + QuietZone * 2) * modulePixels;
    QImage result(side, side, QImage::Format_RGB32);
    result.fill(Qt::white);
    QPainter painter(&result);
    for (int y = 0; y < qr.getSize(); ++y)
        for (int x = 0; x < qr.getSize(); ++x)
            if (qr.getModule(x, y))
                painter.fillRect((x + QuietZone) * modulePixels, (y + QuietZone) * modulePixels, modulePixels, modulePixels, Qt::black);
    return result;
}

void QrCard::showRecord(const QString &reference, const QString &recordTitle)
{
    currentReference = reference;
    const int modules = image(reference, 1).width();
    setState(code, QStringLiteral("qrCode"));
    code->setPixmap(QPixmap::fromImage(image(reference, qMax(1, CodeSide / modules)))); // whole pixels keep it sharp
    number->setText(QStringLiteral("%1 #%2").arg(reference.section('|', 1, 1), reference.section('|', 2, 2)));
    title->setText(title->fontMetrics().elidedText(recordTitle, Qt::ElideRight, CodeSide));
    title->setToolTip(recordTitle);
    save->setEnabled(true);
}

void QrCard::clear()
{
    currentReference.clear();
    setState(code, QStringLiteral("qrEmpty"));
    code->setText(emptyText); // also removes the previous picture
    number->setText(QStringLiteral("QR CODE"));
    title->clear();
    title->setToolTip(QString());
    save->setEnabled(false);
}

void QrCard::saveImage()
{
    const QString name = QString(currentReference).replace('|', '_') + QStringLiteral("_QR.png");
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Save QR code"), name, QStringLiteral("PNG images (*.png)"));
    if (path.isEmpty()) return;
    if (image(currentReference, 12).save(path, "PNG")) QMessageBox::information(this, QStringLiteral("QR code saved"), QStringLiteral("Saved to %1").arg(path));
    else QMessageBox::warning(this, QStringLiteral("QR code"), QStringLiteral("The image could not be saved to %1.").arg(path));
}
