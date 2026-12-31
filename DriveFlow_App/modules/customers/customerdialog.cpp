#include "customerdialog.h"
#include "customerservice.h"
#include "qrcard.h"

#include <QComboBox>
#include <QDateEdit>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
void fillCountries(QComboBox *combo)
{
    QMap<QString, QString> names;
    for (int i = 1; i <= QLocale::LastTerritory; ++i) {
        const auto territory = static_cast<QLocale::Territory>(i);
        const QString code = QLocale::territoryToCode(territory);
        if (code.size() == 2 && code.at(0).isLetter()) names.insert(QLocale::territoryToString(territory), code);
    }
    for (auto it = names.cbegin(); it != names.cend(); ++it)
        combo->addItem(QStringLiteral("%1 (%2)").arg(it.key(), it.value()), it.value());
}
}

CustomerDialog::CustomerDialog(qint64 id, const QVariantMap &current, const SaveAction &action, QWidget *parent)
    : QDialog(parent), saveAction(action), errors(this)
{
    setWindowTitle(current.isEmpty() ? QStringLiteral("Add customer") : QStringLiteral("Edit customer"));
    setMinimumWidth(700);
    const auto text = [&current](const char *key) { return current.value(QLatin1String(key)).toString(); };

    firstName = new QLineEdit(text("first_name"), this);
    firstName->setMaxLength(100);
    lastName = new QLineEdit(text("last_name"), this);
    lastName->setMaxLength(100);
    phone = new QLineEdit(text("phone"), this);
    phone->setMaxLength(40);
    phone->setPlaceholderText(QStringLiteral("+216 20 123 456"));
    email = new QLineEdit(text("email"), this);
    email->setMaxLength(254);
    email->setPlaceholderText(QStringLiteral("Optional"));
    address = new QPlainTextEdit(this);
    address->setMaximumHeight(80);
    address->setPlaceholderText(QStringLiteral("Optional"));
    address->setPlainText(text("address"));
    licenceNumber = new QLineEdit(text("licence_number"), this);
    licenceNumber->setMaxLength(80);
    licenceNumber->setPlaceholderText(QStringLiteral("12/345678"));
    licenceCountry = new QComboBox(this);
    fillCountries(licenceCountry);
    const QString country = current.isEmpty() ? QStringLiteral("TN") : text("licence_country");
    if (licenceCountry->findData(country) < 0) licenceCountry->addItem(country, country);
    licenceCountry->setCurrentIndex(licenceCountry->findData(country));
    const QDate expiry = current.value("licence_expiry").toDate();
    licenceExpiry = new QDateEdit(expiry.isValid() ? expiry : QDate::currentDate(), this);
    licenceExpiry->setCalendarPopup(true);
    licenceExpiry->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));

    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(windowTitle(), this);
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);
    auto *form = new QFormLayout;
    form->addRow(QStringLiteral("First name"), errors.wrap(QStringLiteral("first_name"), firstName));
    form->addRow(QStringLiteral("Last name"), errors.wrap(QStringLiteral("last_name"), lastName));
    form->addRow(QStringLiteral("Phone"), errors.wrap(QStringLiteral("phone"), phone));
    form->addRow(QStringLiteral("E-mail"), errors.wrap(QStringLiteral("email"), email));
    form->addRow(QStringLiteral("Address"), errors.wrap(QStringLiteral("address"), address));
    form->addRow(QStringLiteral("Licence number"), errors.wrap(QStringLiteral("licence_number"), licenceNumber));
    form->addRow(QStringLiteral("Licence country"), errors.wrap(QStringLiteral("licence_country"), licenceCountry));
    form->addRow(QStringLiteral("Licence expiry"), errors.wrap(QStringLiteral("licence_expiry"), licenceExpiry));
    auto *card = new QrCard(QStringLiteral("The QR code is created when the customer is saved."), this);
    if (id) card->showRecord(QrCard::reference(QStringLiteral("CUSTOMER"), id), text("first_name") + ' ' + text("last_name"));
    auto *body = new QHBoxLayout;
    body->setSpacing(16);
    body->addWidget(card, 0, Qt::AlignTop);
    form->setVerticalSpacing(6);
    body->addLayout(form, 1);
    layout->addLayout(body);
    layout->addWidget(errors.generalLabel());

    auto *buttons = new QHBoxLayout;
    auto *cancelButton = new QPushButton(QStringLiteral("Cancel"), this);
    cancelButton->setAutoDefault(false);
    auto *saveButton = new QPushButton(QStringLiteral("Save customer"), this);
    saveButton->setObjectName(QStringLiteral("primaryButton"));
    saveButton->setDefault(true);
    buttons->addStretch();
    buttons->addWidget(cancelButton);
    buttons->addWidget(saveButton);
    layout->addLayout(buttons);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &CustomerDialog::save);
}

QVariantMap CustomerDialog::values() const
{
    return {{"first_name", firstName->text().simplified()},
            {"last_name", lastName->text().simplified()},
            {"phone", phone->text().simplified()},
            {"email", email->text().trimmed()},
            {"address", address->toPlainText().trimmed()},
            {"licence_number", licenceNumber->text().simplified().toUpper()},
            {"licence_country", licenceCountry->currentData()},
            {"licence_expiry", licenceExpiry->date()}};
}

void CustomerDialog::save()
{
    const QVariantMap entered = values();
    FieldErrors found = CustomerService::validate(entered);
    if (found.isEmpty() && saveAction(entered, &found)) {
        accept();
        return;
    }
    errors.show(found);
}
