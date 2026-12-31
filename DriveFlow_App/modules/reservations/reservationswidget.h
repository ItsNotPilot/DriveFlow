#pragma once

#include "modules/shared/recordpage.h"
#include "reservationservice.h"

class QComboBox;
class QLineEdit;
class QrCard;

class ReservationsWidget final : public RecordPage
{
    Q_OBJECT
public:
    explicit ReservationsWidget(QWidget *parent = nullptr);

protected:
    bool loadRecords(QString *error) override;
    void selectionChanged() override;

private:
    void edit(qint64 id);
    void advance();
    void cancelBooking();
    void showStatistics();
    QVariantMap contractData();
    void exportContract();
    void printContract();
    QString status() const;

    ReservationRepository repository;
    ReservationService service;
    QLineEdit *search = nullptr;
    QComboBox *statusFilter = nullptr;
    QrCard *qrCard = nullptr;
    QPushButton *editButton = nullptr;
    QPushButton *nextButton = nullptr;
    QPushButton *cancelButton = nullptr;
    QLabel *pending = nullptr;
    QLabel *confirmed = nullptr;
    QLabel *active = nullptr;
    QLabel *revenue = nullptr;
};
