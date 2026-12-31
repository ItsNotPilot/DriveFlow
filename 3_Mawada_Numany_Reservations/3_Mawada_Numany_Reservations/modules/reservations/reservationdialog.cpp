#include "reservationdialog.h"
#include "modules/shared/qrcard.h"
#include "modules/shared/recordpage.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

ReservationDialog::ReservationDialog(const QVariantMap &current, const QList<QVariantMap> &customers, const QList<QVariantMap> &vehicles,
                                     const SaveAction &action, QWidget *parent)
    : QDialog(parent), saveAction(action), errors(this)
{
    const bool isNew = current.isEmpty();
    const QString status = current.value("status", QStringLiteral("PENDING")).toString();
    id = current.value("reservation_id").toLongLong();
    rented = status == QStringLiteral("ACTIVE");
    setWindowTitle(isNew ? QStringLiteral("New booking") : QStringLiteral("Edit reservation"));
    setMinimumWidth(760);

    customer = new QComboBox(this);
    customer->addItem(QStringLiteral("Choose a customer"), 0);
    for (const QVariantMap &row : customers)
        customer->addItem(QStringLiteral("%1 %2 (#%3)").arg(row.value("last_name").toString(), row.value("first_name").toString()).arg(row.value("customer_id").toLongLong()),
                          row.value("customer_id").toLongLong());
    vehicle = new QComboBox(this);
    vehicle->addItem(QStringLiteral("Choose a vehicle"), 0);
    for (const QVariantMap &row : vehicles) {
        vehicle->addItem(QStringLiteral("%1 %2 (%3)").arg(row.value("make").toString(), row.value("model").toString(), row.value("registration_no").toString()),
                         row.value("vehicle_id").toLongLong());
        vehicle->setItemData(vehicle->count() - 1, row.value("daily_rate"), Qt::UserRole + 1);
    }
    // The current customer or vehicle may have been archived since the booking.
    const auto choose = [&current](QComboBox *box, const char *key, const QString &label) {
        const qint64 value = current.value(QLatin1String(key)).toLongLong();
        if (box->findData(value) < 0) box->addItem(label + QStringLiteral(" - not available"), value);
        box->setCurrentIndex(box->findData(value));
    };
    if (!isNew) {
        choose(customer, "customer_id", current.value("last_name").toString() + ' ' + current.value("first_name").toString());
        choose(vehicle, "vehicle_id", QStringLiteral("%1 %2 (%3)").arg(current.value("make").toString(), current.value("model").toString(), current.value("registration_no").toString()));
    }

    const QDate today = QDate::currentDate();
    start = new QDateEdit(isNew ? today : current.value("start_date").toDate(), this);
    end = new QDateEdit(isNew ? today.addDays(1) : current.value("end_date").toDate(), this);
    for (QDateEdit *date : {start, end}) {
        date->setCalendarPopup(true);
        date->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    }
    rate = new QDoubleSpinBox(this);
    rate->setLocale(QLocale::c()); // same decimal point as the total
    rate->setDecimals(3);
    rate->setRange(0, 1000000);
    rate->setSuffix(QStringLiteral(" TND/day"));
    rate->setButtonSymbols(QAbstractSpinBox::NoButtons); // the dark theme leaves the arrows blank
    rate->setValue(current.value("agreed_daily_rate").toDouble());

    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(isNew ? windowTitle() : QStringLiteral("%1  ·  %2").arg(current.value("reservation_code").toString(), status), this);
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);
    auto *form = new QFormLayout;
    form->addRow(QStringLiteral("Customer"), errors.wrap(QStringLiteral("customer_id"), customer));
    form->addRow(QStringLiteral("Vehicle"), errors.wrap(QStringLiteral("vehicle_id"), vehicle));
    form->addRow(QStringLiteral("Start date"), errors.wrap(QStringLiteral("start_date"), start));
    form->addRow(QStringLiteral("Return date"), errors.wrap(QStringLiteral("end_date"), end));
    form->addRow(QStringLiteral("Agreed rate"), errors.wrap(QStringLiteral("agreed_daily_rate"), rate));
    availability = new QLabel(this);
    licence = new QLabel(this);
    price = new QLabel(this);
    price->setObjectName(QStringLiteral("metricValue"));
    for (QLabel *label : {availability, licence}) label->setWordWrap(true);
    form->addRow(QStringLiteral("Availability"), availability);
    form->addRow(QStringLiteral("Licence"), licence);
    form->addRow(QStringLiteral("Total"), price);
    form->setVerticalSpacing(6);

    auto *card = new QrCard(QStringLiteral("The QR code is created when the booking is saved."), this);
    if (id) card->showRecord(QrCard::reference(QStringLiteral("RESERVATION"), id), current.value("reservation_code").toString());
    auto *body = new QHBoxLayout;
    body->setSpacing(16);
    body->addWidget(card, 0, Qt::AlignTop);
    body->addLayout(form, 1);
    layout->addLayout(body);
    if (!isNew && status != QStringLiteral("PENDING")) {
        auto *note = new QLabel(rented ? QStringLiteral("During the rental, only the return date can change.")
                                       : QStringLiteral("After confirmation, only the dates can change."), this);
        note->setObjectName(QStringLiteral("muted"));
        layout->addWidget(note);
    }
    layout->addWidget(errors.generalLabel());

    const QStringList editable = ReservationService::editableFields(status);
    for (QWidget *input : std::initializer_list<QWidget *>{customer, vehicle, start, end, rate}) input->setEnabled(editable.contains(input->objectName()));

    auto *buttons = new QHBoxLayout;
    auto *cancelButton = new QPushButton(QStringLiteral("Close"), this);
    cancelButton->setAutoDefault(false);
    auto *saveButton = new QPushButton(QStringLiteral("Save booking"), this);
    saveButton->setObjectName(QStringLiteral("primaryButton"));
    saveButton->setDefault(true);
    buttons->addStretch();
    buttons->addWidget(cancelButton);
    buttons->addWidget(saveButton);
    layout->addLayout(buttons);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &ReservationDialog::save);

    // Choosing another vehicle proposes its current rate. Opening an existing booking keeps the agreed one.
    connect(vehicle, &QComboBox::currentIndexChanged, this, [this] { rate->setValue(vehicle->currentData(Qt::UserRole + 1).toDouble()); updatePreview(); });
    connect(customer, &QComboBox::currentIndexChanged, this, &ReservationDialog::updatePreview);
    connect(start, &QDateEdit::dateChanged, this, [this](const QDate &date) { if (end->date() <= date) end->setDate(date.addDays(1)); updatePreview(); });
    connect(end, &QDateEdit::dateChanged, this, &ReservationDialog::updatePreview);
    connect(rate, &QDoubleSpinBox::valueChanged, this, &ReservationDialog::updatePreview);
    updatePreview();
}

QVariantMap ReservationDialog::values() const
{
    return {{"customer_id", customer->currentData()}, {"vehicle_id", vehicle->currentData()}, {"start_date", start->date()},
            {"end_date", end->date()}, {"agreed_daily_rate", rate->value()}};
}

void ReservationDialog::updatePreview()
{
    const QDate from = start->date(), to = end->date();
    const qint64 days = from.daysTo(to);
    price->setText(days > 0 ? QStringLiteral("%1 TND  (%2 %3)").arg(ReservationService::calculatePrice(rate->value(), from, to), 0, 'f', 3).arg(days).arg(days == 1 ? QStringLiteral("day") : QStringLiteral("days"))
                            : QStringLiteral("—"));
    const auto show = [](QLabel *label, bool chosen, bool ok, const QString &good, const QString &reason) {
        setLabelState(label, !chosen ? QStringLiteral("muted") : ok ? QStringLiteral("available") : QStringLiteral("warning"), !chosen ? QStringLiteral("—") : ok ? good : reason);
    };
    QString reason;
    const qint64 vehicleId = vehicle->currentData().toLongLong();
    const bool free = vehicleId && service.availability(vehicleId, from, to, id, &reason);
    show(availability, vehicleId, free, QStringLiteral("Available for these dates."), reason);
    const qint64 customerId = customer->currentData().toLongLong();
    const bool valid = customerId && service.licenceValid(customerId, from, &reason);
    show(licence, customerId, valid, QStringLiteral("Valid on the start date."), reason);
}

void ReservationDialog::save()
{
    FieldErrors found;
    if (saveAction(values(), &found)) { accept(); return; }
    errors.show(found);
}
