#pragma once

#include "formerrors.h"

#include <QDialog>
#include <QList>
#include <QPair>
#include <QVariantMap>
#include <functional>

class QComboBox;
class QDateEdit;
class QFormLayout;

// Entry form used by every record of this module. Each field has the name of its database column.
// The window closes only after a successful save, so nothing typed is lost.
class FormDialog final : public QDialog
{
    Q_OBJECT
public:
    using SaveAction = std::function<bool(const QVariantMap &values, FieldErrors *errors)>;
    using Choices = QList<QPair<QString, QVariant>>;

    // current gives the initial value of each field.
    FormDialog(const QString &title, const QString &saveText, const QVariantMap &current, const SaveAction &saveAction, QWidget *parent);

    void addText(const QString &key, const QString &label, int maximumLength, const QString &hint = QString());
    void addPassword(const QString &key, const QString &label, const QString &hint = QString());
    void addWholeNumber(const QString &key, const QString &label, const QString &hint);
    void addMoney(const QString &key, const QString &label);
    QComboBox *addChoice(const QString &key, const QString &label, const Choices &choices);
    QDateEdit *addDate(const QString &key, const QString &label);
    void addDateTime(const QString &key, const QString &label);
    void addNotes(const QString &key, const QString &label);
    QLabel *addInformation(const QString &label);
    void addRemark(const QString &text);
    void enableOnly(const QStringList &keys);

    static Choices plainChoices(const QStringList &values);
    static void setChoices(QComboBox *box, const Choices &choices, const QVariant &selected);

private:
    void add(const QString &key, const QString &label, QWidget *input);
    QVariantMap values() const;
    void save();

    QVariantMap current;
    SaveAction saveAction;
    FormErrors errors;
    QFormLayout *form = nullptr;
    QVBoxLayout *remarks = nullptr;
    QList<QPair<QString, QWidget *>> inputs;
};
