#pragma once

#include <QDialog>
#include <QHash>
#include <QLabel>
#include <QMap>
#include <QStringList>
#include <QStyle>
#include <QVBoxLayout>
#include <QWidget>

// Field name -> message. An empty map means the form is valid.
using FieldErrors = QMap<QString, QString>;

// Shows each validation message directly under the field it concerns.
class FormErrors final
{
public:
    explicit FormErrors(QDialog *owner) : dialog(owner)
    {
        general = new QLabel(dialog);
        general->setObjectName(QStringLiteral("fieldError"));
        general->setWordWrap(true);
        general->hide();
    }

    // Returns the widget to place in the form: the input plus its hidden message.
    QWidget *wrap(const QString &key, QWidget *input)
    {
        input->setObjectName(key);
        auto *holder = new QWidget(dialog);
        auto *layout = new QVBoxLayout(holder);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(3);
        auto *label = new QLabel(holder);
        label->setObjectName(QStringLiteral("fieldError"));
        label->setWordWrap(true);
        label->hide();
        layout->addWidget(input);
        layout->addWidget(label);
        order.append(key);
        inputs.insert(key, input);
        labels.insert(key, label);
        return holder;
    }

    QLabel *generalLabel() const { return general; }

    void show(const FieldErrors &errors, bool moveFocus = true)
    {
        bool focused = !moveFocus;
        for (const QString &key : std::as_const(order)) {
            const QString message = errors.value(key);
            labels.value(key)->setText(message);
            labels.value(key)->setVisible(!message.isEmpty());
            QWidget *input = inputs.value(key);
            input->setProperty("invalid", !message.isEmpty());
            input->style()->unpolish(input);
            input->style()->polish(input);
            if (!message.isEmpty() && !focused) { input->setFocus(); focused = true; }
        }
        // Anything that does not belong to one field is shown above the buttons.
        const QString other = errors.value(QString());
        general->setText(other);
        general->setVisible(!other.isEmpty());
        dialog->adjustSize();
    }

private:
    QDialog *dialog;
    QLabel *general;
    QStringList order;
    QHash<QString, QWidget *> inputs;
    QHash<QString, QLabel *> labels;
};
