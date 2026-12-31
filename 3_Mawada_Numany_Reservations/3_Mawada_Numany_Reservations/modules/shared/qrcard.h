#pragma once

#include <QFrame>
#include <QImage>

class QLabel;
class QPushButton;

// Shows the QR code of one record, with a button to save it as an image.
// The code holds only the opaque reference, never personal or vehicle details.
class QrCard final : public QFrame
{
    Q_OBJECT
public:
    // emptyText is shown while there is no record to display.
    explicit QrCard(const QString &emptyText, QWidget *parent = nullptr);

    void showRecord(const QString &reference, const QString &title);
    void clear();
    QString reference() const { return currentReference; }

    // Example: reference("VEHICLE", 12) is DRIVEFLOW|VEHICLE|000012.
    static QString reference(const QString &kind, qint64 id);
    static QImage image(const QString &text, int modulePixels);

private:
    void saveImage();

    QString emptyText;
    QString currentReference;
    QLabel *code = nullptr;
    QLabel *number = nullptr;
    QLabel *title = nullptr;
    QPushButton *save = nullptr;
};
