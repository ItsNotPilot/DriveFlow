#pragma once

#include "formerrors.h"

#include <QDialog>
#include <QVariantMap>
#include <functional>

class QComboBox;
class QDateEdit;
class QLineEdit;
class QPlainTextEdit;

// Create/edit form. It closes only after a successful save, so a rejected entry is never lost.
class CustomerDialog final : public QDialog
{
    Q_OBJECT
public:
    // Returns true once the values are stored; otherwise fills the messages to display.
    // Leaving the messages empty means the user chose to go back to the form.
    using SaveAction = std::function<bool(const QVariantMap &values, FieldErrors *errors)>;

    // id is 0 for a new customer.
    CustomerDialog(qint64 id, const QVariantMap &current, const SaveAction &saveAction, QWidget *parent = nullptr);

private:
    QVariantMap values() const;
    void save();

    SaveAction saveAction;
    FormErrors errors;
    QLineEdit *firstName = nullptr;
    QLineEdit *lastName = nullptr;
    QLineEdit *phone = nullptr;
    QLineEdit *email = nullptr;
    QPlainTextEdit *address = nullptr;
    QLineEdit *licenceNumber = nullptr;
    QComboBox *licenceCountry = nullptr;
    QDateEdit *licenceExpiry = nullptr;
};
