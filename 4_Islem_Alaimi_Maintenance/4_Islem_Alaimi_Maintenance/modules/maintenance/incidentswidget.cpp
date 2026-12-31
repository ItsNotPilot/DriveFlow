#include "incidentswidget.h"
#include "connection.h"

#include <QComboBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableView>

namespace {
enum Column { VehicleId = 1, Registration = 2, Status = 3, Category = 5, Repair = 8, RepairStatus = 9 };

QString nextLabel(const QString &status)
{
    if (status == QStringLiteral("INVESTIGATING")) return QStringLiteral("Mark resolved");
    if (status == QStringLiteral("RESOLVED")) return QStringLiteral("Close incident");
    return QStringLiteral("Investigate");
}
}

IncidentsWidget::IncidentsWidget(QWidget *parent)
    : MaintenancePage(QStringLiteral("Incidents"), QStringLiteral("Record damage and breakdowns, and link them to a repair."), QStringLiteral("incident"), QStringLiteral("incidents"), parent)
{
    open = addMetric(QStringLiteral("OPEN"));
    investigating = addMetric(QStringLiteral("INVESTIGATING"));
    serious = addMetric(QStringLiteral("UNSOLVED HIGH OR CRITICAL"));

    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search vehicle, category, or description"));
    search->setClearButtonEnabled(true);
    statusFilter = new QComboBox(this);
    FormDialog::setChoices(statusFilter, FormDialog::Choices{qMakePair(QStringLiteral("All statuses"), QVariant("ALL")), qMakePair(QStringLiteral("Unsolved"), QVariant("UNSOLVED"))}
        + FormDialog::plainChoices({QStringLiteral("OPEN"), QStringLiteral("INVESTIGATING"), QStringLiteral("RESOLVED"), QStringLiteral("CLOSED")}), "ALL");
    severityFilter = new QComboBox(this);
    FormDialog::setChoices(severityFilter, FormDialog::Choices{qMakePair(QStringLiteral("All severities"), QVariant("ALL"))} + FormDialog::plainChoices(MaintenanceService::severities()), "ALL");
    filters->addWidget(search, 1);
    filters->addWidget(statusFilter);
    filters->addWidget(severityFilter);
    connect(search, &QLineEdit::textChanged, this, &IncidentsWidget::reload);
    connect(statusFilter, &QComboBox::currentIndexChanged, this, &IncidentsWidget::reload);
    connect(severityFilter, &QComboBox::currentIndexChanged, this, &IncidentsWidget::reload);

    addAction(QStringLiteral("+ Report incident"), [this] { edit(0); }, Right::Edit, true);
    editButton = addAction(QStringLiteral("Edit"), [this] { if (const qint64 id = requireSelection()) edit(id); }, Right::Edit);
    nextButton = addAction(nextLabel(QString()), [this] { move(MaintenanceService::nextIncidentStatus(cell(Status))); }, Right::Edit);
    reopenButton = addAction(QStringLiteral("Reopen"), [this] { move(QStringLiteral("INVESTIGATING")); }, Right::Edit);
    repairButton = addAction(QStringLiteral("Schedule repair"), [this] { if (repairAllowed) scheduleRepair(); }, Right::Edit);
    addAction(QStringLiteral("Vehicle history"), [this] { if (requireSelection()) showHistory(cell(VehicleId).toLongLong(), cell(Registration)); });
    connect(table, &QTableView::doubleClicked, this, [this] { if (allowed(Right::Edit) && editButton->isEnabled()) edit(selectedId()); });
    setDatabaseConnected(DatabaseConnection::isOpen());
}

void IncidentsWidget::setRepairAllowed(bool allow)
{
    repairAllowed = allow;
    repairButton->setVisible(allow && allowed(Right::Edit));
}

void IncidentsWidget::selectionChanged()
{
    if (!repairButton) return; // still under construction
    const QString status = cell(Status);
    editButton->setEnabled(!status.isEmpty() && !MaintenanceService::editableIncidentFields(status).isEmpty());
    nextButton->setText(nextLabel(status));
    nextButton->setEnabled(!MaintenanceService::nextIncidentStatus(status).isEmpty());
    reopenButton->setEnabled(status == QStringLiteral("RESOLVED"));
    repairButton->setEnabled((status == QStringLiteral("OPEN") || status == QStringLiteral("INVESTIGATING")) 
                             && (cell(Repair).isEmpty() || cell(RepairStatus) == QStringLiteral("CANCELLED")));
}

bool IncidentsWidget::loadRecords(QString *error)
{
    IncidentSummary totals;
    if (!repository.findIncidents(model, {search->text(), statusFilter->currentData().toString(), severityFilter->currentData().toString()}, error) || !repository.incidentSummary(&totals, error)) return false;
    table->setColumnHidden(VehicleId, true);
    open->setText(QString::number(totals.open));
    investigating->setText(QString::number(totals.investigating));
    serious->setText(QString::number(totals.serious));
    return true;
}

void IncidentsWidget::edit(qint64 id)
{
    QString error;
    QVariantMap current = id ? repository.incident(id, &error) : QVariantMap{{"occurred_at", QDateTime::currentDateTime()}, {"severity", QStringLiteral("MEDIUM")}};
    const FormDialog::Choices vehicles = error.isEmpty() ? vehicleChoices(current, &error) : FormDialog::Choices();
    if (!error.isEmpty()) { reportFailure(QStringLiteral("Incident"), error); return; }
    const QString status = current.value("status", QStringLiteral("OPEN")).toString();
    QStringList categories = MaintenanceService::incidentCategories();
    const QString category = current.value("category").toString();
    if (!category.isEmpty() && !categories.contains(category)) categories.append(category);

    qint64 savedId = id;
    auto *dialog = new FormDialog(id ? QStringLiteral("Edit incident  ·  %1").arg(status) : QStringLiteral("Report incident"), QStringLiteral("Save incident"), current,
        guarded([this, id, &savedId](const QVariantMap &values, FieldErrors *errors) { return service.saveIncident(values, id, errors, &savedId); }), this);
    QComboBox *vehicle = dialog->addChoice(QStringLiteral("vehicle_id"), QStringLiteral("Vehicle"), vehicles);
    dialog->addDateTime(QStringLiteral("occurred_at"), QStringLiteral("Occurred"));
    dialog->addChoice(QStringLiteral("category"), QStringLiteral("Category"), FormDialog::plainChoices(categories));
    dialog->addChoice(QStringLiteral("severity"), QStringLiteral("Severity"), FormDialog::plainChoices(MaintenanceService::severities()));
    dialog->addNotes(QStringLiteral("description"), QStringLiteral("Description"));
    dialog->addMoney(QStringLiteral("estimated_cost"), QStringLiteral("Estimate"));
    QComboBox *repair = dialog->addChoice(QStringLiteral("maintenance_id"), QStringLiteral("Linked repair"), {});
    // Only work on the chosen vehicle can be linked.
    const auto loadRepairs = [this, vehicle, repair](const QVariant &selected) {
        FormDialog::Choices choices = {qMakePair(QStringLiteral("None"), QVariant(0))};
        QString ignored;
        const QList<QVariantMap> records = repository.workOfVehicle(vehicle->currentData().toLongLong(), selected.toLongLong(), &ignored);
        for (const QVariantMap &work : records)
            choices.append(qMakePair(QStringLiteral("%1 · %2 · %3").arg(work.value("planned_start").toDate().toString(Qt::ISODate), work.value("status").toString(), work.value("summary").toString().left(60)),
                                     QVariant(work.value("maintenance_id").toLongLong())));
        FormDialog::setChoices(repair, choices, selected);
    };
    loadRepairs(current.value("maintenance_id"));
    connect(vehicle, &QComboBox::currentIndexChanged, dialog, [loadRepairs] { loadRepairs(0); });
    dialog->addRemark(QStringLiteral("An estimate of 0 means the cost is not known yet. If the vehicle is not safe to rent, change its condition in the Vehicles module."));
    dialog->enableOnly(MaintenanceService::editableIncidentFields(status));
    selectAfterReload(id);
    openForm(dialog);
    if (savedId != id) { selectAfterReload(savedId); reload(); }
}

void IncidentsWidget::move(const QString &newStatus)
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (newStatus == QStringLiteral("CLOSED")
        && QMessageBox::question(this, QStringLiteral("Close incident"), QStringLiteral("Close this %1 incident on %2? A closed incident can no longer be changed.").arg(cell(Category).toLower(), cell(Registration))) != QMessageBox::Yes) return;
    QString error;
    if (!service.moveIncident(id, cell(Status), newStatus, &error)) { reportFailure(QStringLiteral("Incident"), error); return; }
    reload();
}

void IncidentsWidget::scheduleRepair()
{
    const qint64 id = requireSelection();
    if (!id) return;
    QString error;
    const QVariantMap incident = repository.incident(id, &error);
    if (incident.isEmpty()) { reportFailure(QStringLiteral("Schedule repair"), error); return; }
    QVariantMap preset = incident;
    preset.remove("status");
    preset.insert("work_type", QStringLiteral("REPAIR"));
    preset.insert("summary", QStringLiteral("Repair after incident: ") + incident.value("category").toString().toLower());
    preset.insert("cost", incident.value("estimated_cost"));
    editWork(0, preset, id);
}
