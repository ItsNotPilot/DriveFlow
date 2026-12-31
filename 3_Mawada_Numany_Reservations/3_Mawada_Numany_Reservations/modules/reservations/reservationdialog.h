#pragma once

#include "formerrors.h"
#include "reservationservice.h"

#include <QDialog>
#include <functional>

class QComboBox;
class QDateEdit;
class QDoubleSpinBox;

// Booking form with live availability and price. It closes only after a successful save.
class ReservationDialog final : public QDialog
{
    Q_OBJECT
public:
    using SaveAction = std::function<bool(const QVariantMap &values, FieldErrors *errors)>;

    // current is empty for a new booking.
    ReservationDialog(const QVariantMap &current, const QList<QVariantMap> &customers, const QList<QVariantMap> &vehicles,
                      const SaveAction &saveAction, QWidget *parent = nullptr);

private:
    QVariantMap values() const;
    void updatePreview();
    void save();

    ReservationService service;
    SaveAction saveAction;
    FormErrors errors;
    qint64 id = 0;
    bool rented = false;
    QComboBox *customer = nullptr;
    QComboBox *vehicle = nullptr;
    QDateEdit *start = nullptr;
    QDateEdit *end = nullptr;
    QDoubleSpinBox *rate = nullptr;
    QLabel *availability = nullptr;
    QLabel *licence = nullptr;
    QLabel *price = nullptr;
};
