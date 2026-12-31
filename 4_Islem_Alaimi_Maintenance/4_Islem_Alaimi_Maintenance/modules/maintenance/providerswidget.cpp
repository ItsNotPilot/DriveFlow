#include "providerswidget.h"
#include "connection.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>

namespace {
enum Column { Name = 1, Status = 2 };
}

ProvidersWidget::ProvidersWidget(QWidget *parent)
    : MaintenancePage(QStringLiteral("Service providers"), QStringLiteral("Garages and workshops that maintain the vehicles."), QStringLiteral("provider"), QStringLiteral("providers"), parent)
{
    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search name, phone, email, or address"));
    search->setClearButtonEnabled(true);
    activeFilter = new QComboBox(this);
    FormDialog::setChoices(activeFilter, {qMakePair(QStringLiteral("Active"), QVariant("Y")), qMakePair(QStringLiteral("Inactive"), QVariant("N")), qMakePair(QStringLiteral("All"), QVariant("ALL"))}, "Y");
    filters->addWidget(search, 1);
    filters->addWidget(activeFilter);
    connect(search, &QLineEdit::textChanged, this, &ProvidersWidget::reload);
    connect(activeFilter, &QComboBox::currentIndexChanged, this, &ProvidersWidget::reload);
    addAction(QStringLiteral("+ Add provider"), [this] { edit(0); }, Right::Edit, true);
    addAction(QStringLiteral("Edit"), [this] { if (const qint64 id = requireSelection()) edit(id); }, Right::Edit);
    activeButton = addAction(QStringLiteral("Deactivate"), [this] { toggleActive(); }, Right::Remove);
    connect(table, &QTableView::doubleClicked, this, [this] { if (allowed(Right::Edit)) edit(selectedId()); });
    setDatabaseConnected(DatabaseConnection::isOpen());
}

void ProvidersWidget::selectionChanged()
{
    if (activeButton) activeButton->setText(cell(Status) == QStringLiteral("INACTIVE") ? QStringLiteral("Restore") : QStringLiteral("Deactivate"));
}

bool ProvidersWidget::loadRecords(QString *error)
{
    return repository.findProviders(model, search->text(), activeFilter->currentData().toString(), error);
}

void ProvidersWidget::edit(qint64 id)
{
    QString error;
    const QVariantMap current = id ? repository.provider(id, &error) : QVariantMap();
    if (!error.isEmpty()) { reportFailure(QStringLiteral("Provider"), error); return; }
    qint64 savedId = id;
    auto *dialog = new FormDialog(id ? QStringLiteral("Edit provider") : QStringLiteral("Add provider"), QStringLiteral("Save provider"), current,
        guarded([this, id, &savedId](const QVariantMap &values, FieldErrors *errors) { return service.saveProvider(values, id, errors, &savedId); }), this);
    dialog->addText(QStringLiteral("provider_name"), QStringLiteral("Name"), 160);
    dialog->addText(QStringLiteral("phone"), QStringLiteral("Phone"), 40, QStringLiteral("Optional"));
    dialog->addText(QStringLiteral("email"), QStringLiteral("Email"), 254, QStringLiteral("Optional"));
    dialog->addText(QStringLiteral("address"), QStringLiteral("Address"), 500, QStringLiteral("Optional"));
    openForm(dialog);
    if (savedId != id) { selectAfterReload(savedId); reload(); }
}

void ProvidersWidget::toggleActive()
{
    const qint64 id = requireSelection();
    if (!id) return;
    const bool restore = cell(Status) == QStringLiteral("INACTIVE");
    if (!restore && QMessageBox::question(this, QStringLiteral("Deactivate provider"), QStringLiteral("Deactivate %1? It can no longer be chosen for new work. Its past work stays in the history, and you can restore it later.").arg(cell(Name))) != QMessageBox::Yes) return;
    QString error;
    if (!repository.setProviderActive(id, restore, &error)) { reportFailure(QStringLiteral("Provider"), error); return; }
    reload();
}
