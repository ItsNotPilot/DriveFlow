#include "formdialog.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDateTimeEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>

FormDialog::FormDialog(const QString &title, const QString &saveText, const QVariantMap &initial, const SaveAction &action, QWidget *parent)
    : QDialog(parent), current(initial), saveAction(action), errors(this)
{
    setWindowTitle(title);
    setMinimumWidth(600);
    auto *layout = new QVBoxLayout(this);
    auto *heading = new QLabel(title, this);
    heading->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(heading);
    form = new QFormLayout;
    form->setVerticalSpacing(6);
    layout->addLayout(form);
    remarks = new QVBoxLayout;
    layout->addLayout(remarks);
    layout->addWidget(errors.generalLabel());
    auto *buttons = new QHBoxLayout;
    auto *closeButton = new QPushButton(QStringLiteral("Close"), this);
    closeButton->setAutoDefault(false);
    auto *saveButton = new QPushButton(saveText, this);
    saveButton->setObjectName(QStringLiteral("primaryButton"));
    saveButton->setDefault(true);
    buttons->addStretch();
    buttons->addWidget(closeButton);
    buttons->addWidget(saveButton);
    layout->addLayout(buttons);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveButton, &QPushButton::clicked, this, &FormDialog::save);
}

void FormDialog::add(const QString &key, const QString &label, QWidget *input)
{
    form->addRow(label, errors.wrap(key, input));
    inputs.append(qMakePair(key, input));
}

void FormDialog::addText(const QString &key, const QString &label, int maximumLength, const QString &hint)
{
    auto *input = new QLineEdit(current.value(key).toString(), this);
    input->setMaxLength(maximumLength);
    input->setPlaceholderText(hint);
    add(key, label, input);
}

void FormDialog::addPassword(const QString &key, const QString &label, const QString &hint)
{
    auto *input = new QLineEdit(this);
    input->setEchoMode(QLineEdit::Password);
    input->setMaxLength(128);
    input->setPlaceholderText(hint);
    add(key, label, input);
}

void FormDialog::addWholeNumber(const QString &key, const QString &label, const QString &hint)
{
    const QVariant value = current.value(key);
    auto *input = new QLineEdit(value.toString().isEmpty() ? QString() : QString::number(value.toLongLong()), this);
    input->setValidator(new QIntValidator(0, 9999999, input));
    input->setPlaceholderText(hint);
    add(key, label, input);
}

void FormDialog::addMoney(const QString &key, const QString &label)
{
    auto *input = new QDoubleSpinBox(this);
    input->setLocale(QLocale::c());
    input->setDecimals(3);
    input->setRange(0, 9999999);
    input->setSuffix(QStringLiteral(" TND"));
    input->setButtonSymbols(QAbstractSpinBox::NoButtons); // the dark theme leaves the arrows blank
    input->setValue(current.value(key).toDouble());
    add(key, label, input);
}

QComboBox *FormDialog::addChoice(const QString &key, const QString &label, const Choices &choices)
{
    auto *input = new QComboBox(this);
    setChoices(input, choices, current.value(key));
    add(key, label, input);
    return input;
}

QDateEdit *FormDialog::addDate(const QString &key, const QString &label)
{
    auto *input = new QDateEdit(current.value(key).toDate(), this);
    input->setCalendarPopup(true);
    input->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    add(key, label, input);
    return input;
}

void FormDialog::addDateTime(const QString &key, const QString &label)
{
    auto *input = new QDateTimeEdit(current.value(key).toDateTime(), this);
    input->setCalendarPopup(true);
    input->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm"));
    add(key, label, input);
}

void FormDialog::addNotes(const QString &key, const QString &label)
{
    auto *input = new QPlainTextEdit(current.value(key).toString(), this);
    input->setFixedHeight(76);
    input->setTabChangesFocus(true);
    add(key, label, input);
}

QLabel *FormDialog::addInformation(const QString &label)
{
    auto *information = new QLabel(QStringLiteral("—"), this);
    information->setWordWrap(true);
    form->addRow(label, information);
    return information;
}

void FormDialog::addRemark(const QString &text)
{
    auto *remark = new QLabel(text, this);
    remark->setObjectName(QStringLiteral("muted"));
    remark->setWordWrap(true);
    remarks->addWidget(remark);
}

void FormDialog::enableOnly(const QStringList &keys)
{
    for (const auto &input : std::as_const(inputs)) input.second->setEnabled(keys.contains(input.first));
}

FormDialog::Choices FormDialog::plainChoices(const QStringList &values)
{
    Choices choices;
    for (const QString &value : values) choices.append(qMakePair(value, QVariant(value)));
    return choices;
}

void FormDialog::setChoices(QComboBox *box, const Choices &choices, const QVariant &selected)
{
    box->clear();
    for (const auto &choice : choices) box->addItem(choice.first, choice.second);
    // Record IDs come from Oracle as decimal numbers, so numbers are compared by value.
    for (int i = 0; i < box->count(); ++i) {
        const QVariant data = box->itemData(i);
        const bool same = data.typeId() == QMetaType::QString ? data.toString() == selected.toString() : data.toLongLong() == selected.toLongLong();
        if (same) { box->setCurrentIndex(i); return; }
    }
}

QVariantMap FormDialog::values() const
{
    QVariantMap result;
    for (const auto &[key, input] : inputs) {
        if (auto *line = qobject_cast<QLineEdit *>(input)) result.insert(key, line->echoMode() == QLineEdit::Password ? line->text() : line->text().trimmed());
        else if (auto *box = qobject_cast<QComboBox *>(input)) result.insert(key, box->currentData());
        else if (auto *money = qobject_cast<QDoubleSpinBox *>(input)) result.insert(key, money->value());
        else if (auto *notes = qobject_cast<QPlainTextEdit *>(input)) result.insert(key, notes->toPlainText().trimmed());
        else if (auto *date = qobject_cast<QDateEdit *>(input)) result.insert(key, date->date()); // QDateEdit is also a QDateTimeEdit
        else if (auto *moment = qobject_cast<QDateTimeEdit *>(input)) result.insert(key, moment->dateTime());
    }
    return result;
}

void FormDialog::save()
{
    FieldErrors found;
    if (saveAction(values(), &found)) { accept(); return; }
    errors.show(found);
}
