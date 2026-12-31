#include "workwidget.h"
#include "connection.h"
#include "reportdialog.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>

namespace {
enum Column { VehicleId = 1, Registration = 2, Status = 3, Summary = 6 };
}

WorkWidget::WorkWidget(QWidget *parent)
    : MaintenancePage(QStringLiteral("Maintenance"), QStringLiteral("Plan work, follow repairs, and keep the service history of each vehicle."), QStringLiteral("work record"), QStringLiteral("work records"), parent)
{
    scheduled = addMetric(QStringLiteral("SCHEDULED"));
    inProgress = addMetric(QStringLiteral("IN PROGRESS"));
    cost = addMetric(QStringLiteral("COMPLETED WORK (TND)"));

    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search vehicle, work, or provider"));
    search->setClearButtonEnabled(true);
    statusFilter = new QComboBox(this);
    FormDialog::setChoices(statusFilter, FormDialog::Choices{qMakePair(QStringLiteral("All statuses"), QVariant("ALL")), qMakePair(QStringLiteral("Needs attention"), QVariant("ALERT"))}
        + FormDialog::plainChoices({QStringLiteral("SCHEDULED"), QStringLiteral("IN_PROGRESS"), QStringLiteral("COMPLETED"), QStringLiteral("CANCELLED")}), "ALL");
    typeFilter = new QComboBox(this);
    FormDialog::setChoices(typeFilter, FormDialog::Choices{qMakePair(QStringLiteral("All types"), QVariant("ALL"))} + FormDialog::plainChoices(MaintenanceService::workTypes()), "ALL");
    filters->addWidget(search, 1);
    filters->addWidget(statusFilter);
    filters->addWidget(typeFilter);
    connect(search, &QLineEdit::textChanged, this, &WorkWidget::reload);
    connect(statusFilter, &QComboBox::currentIndexChanged, this, &WorkWidget::reload);
    connect(typeFilter, &QComboBox::currentIndexChanged, this, &WorkWidget::reload);
    addAlert(QStringLiteral("Show them"), [this] { search->clear(); typeFilter->setCurrentIndex(0); statusFilter->setCurrentIndex(statusFilter->findData("ALERT")); });

    addAction(QStringLiteral("+ Schedule work"), [this] { if (const qint64 id = editWork(0)) { selectAfterReload(id); reload(); } }, Right::Edit, true);
    editButton = addAction(QStringLiteral("Edit"), [this] { if (const qint64 id = requireSelection()) editWork(id); }, Right::Edit);
    nextButton = addAction(QStringLiteral("Start work"), [this] { advance(); }, Right::Edit);
    cancelButton = addAction(QStringLiteral("Cancel work"), [this] { cancelWork(); }, Right::Remove);
    addAction(QStringLiteral("Vehicle history"), [this] { if (requireSelection()) showHistory(cell(VehicleId).toLongLong(), cell(Registration)); });
    addAction(QStringLiteral("Cost report"), [this] { ReportDialog(this).exec(); });
    connect(table, &QTableView::doubleClicked, this, [this] { if (allowed(Right::Edit) && editButton->isEnabled()) editWork(selectedId()); });
    setDatabaseConnected(DatabaseConnection::isOpen());
}

void WorkWidget::selectionChanged()
{
    if (!cancelButton) return; // still under construction
    const QString status = cell(Status);
    const bool running = status == QStringLiteral("IN_PROGRESS");
    editButton->setEnabled(!status.isEmpty() && !MaintenanceService::editableWorkFields(status).isEmpty());
    nextButton->setText(running ? QStringLiteral("Complete work") : QStringLiteral("Start work"));
    nextButton->setEnabled(running || status == QStringLiteral("SCHEDULED"));
    cancelButton->setEnabled(status == QStringLiteral("SCHEDULED"));
}

bool WorkWidget::loadRecords(QString *error)
{
    WorkSummary totals;
    if (!repository.findWork(model, {search->text(), statusFilter->currentData().toString(), typeFilter->currentData().toString()}, error) || !repository.workSummary(&totals, error)) return false;
    table->setColumnHidden(VehicleId, true);
    scheduled->setText(QString::number(totals.scheduled));
    inProgress->setText(QString::number(totals.inProgress));
    cost->setText(QString::number(totals.completedCost, 'f', 3));
    QStringList alerts;
    if (totals.overdue) alerts.append(QStringLiteral("%1 overdue").arg(totals.overdue));
    if (totals.upcoming) alerts.append(QStringLiteral("%1 due soon").arg(totals.upcoming));
    showAlert(alerts.isEmpty() ? QString() : QStringLiteral("⚠  Maintenance alerts by date and mileage: %1.").arg(alerts.join(QStringLiteral(", "))));
    return true;
}

void WorkWidget::advance()
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (cell(Status) == QStringLiteral("IN_PROGRESS")) { complete(id); return; }
    if (QMessageBox::question(this, QStringLiteral("Start work"), QStringLiteral("Start \"%1\" on %2 today?\nThe vehicle cannot be booked until the work is completed.").arg(cell(Summary), cell(Registration))) != QMessageBox::Yes) return;
    QString error;
    if (!service.startWork(id, &error)) { reportFailure(QStringLiteral("Start work"), error); return; }
    QMessageBox::information(this, QStringLiteral("Start work"), QStringLiteral("Work started. If the vehicle's condition has changed, update it in the Vehicles module."));
    reload();
}

void WorkWidget::complete(qint64 id)
{
    QString error;
    const QVariantMap work = repository.work(id, &error);
    if (work.isEmpty()) { reportFailure(QStringLiteral("Complete work"), error); return; }
    const QVariantMap initial = {{"finished_on", QDate::currentDate()}, {"cost", work.value("cost")}, {"notes", work.value("notes")},
                                 {"service_mileage_km", work.value("service_mileage_km").toString().isEmpty() ? work.value("mileage_km") : work.value("service_mileage_km")}};
    auto *dialog = new FormDialog(QStringLiteral("Complete work  ·  ") + work.value("registration_no").toString(), QStringLiteral("Complete work"), initial,
        guarded([this, id](const QVariantMap &values, FieldErrors *errors) { return service.completeWork(id, values, errors); }), this);
    dialog->addInformation(QStringLiteral("Work"))->setText(work.value("summary").toString());
    dialog->addInformation(QStringLiteral("Started on"))->setText(work.value("actual_start").toDate().toString(Qt::ISODate));
    dialog->addDate(QStringLiteral("finished_on"), QStringLiteral("Finished on"));
    dialog->addWholeNumber(QStringLiteral("service_mileage_km"), QStringLiteral("Mileage (km)"), QStringLiteral("Mileage shown on the vehicle"));
    dialog->addWholeNumber(QStringLiteral("due_mileage_km"), QStringLiteral("Next service (km)"), QStringLiteral("Optional: raises an alert 1000 km before"));
    dialog->addMoney(QStringLiteral("cost"), QStringLiteral("Final cost"));
    dialog->addNotes(QStringLiteral("notes"), QStringLiteral("Notes"));
    dialog->addRemark(QStringLiteral("Update the vehicle's mileage and condition in the Vehicles module."));
    openForm(dialog);
}

void WorkWidget::cancelWork()
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (QMessageBox::question(this, QStringLiteral("Cancel work"), QStringLiteral("Cancel \"%1\" on %2? The dates become free, and the record stays in the history.\nThis cannot be undone.").arg(cell(Summary), cell(Registration))) != QMessageBox::Yes) return;
    QString error;
    if (!repository.cancelWork(id, &error)) { reportFailure(QStringLiteral("Cancel work"), error); return; }
    reload();
}
