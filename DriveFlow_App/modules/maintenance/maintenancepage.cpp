#include "maintenancepage.h"
#include "connection.h"

#include <QComboBox>
#include <QDateEdit>
#include <QPushButton>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

QString MaintenancePage::vehicleLabel(const QVariantMap &vehicle)
{
    return QStringLiteral("%1 · %2 %3").arg(vehicle.value("registration_no").toString(), vehicle.value("make").toString(), vehicle.value("model").toString());
}

FormDialog::Choices MaintenancePage::vehicleChoices(const QVariantMap &current, QString *error) const
{
    const qint64 currentId = current.value("vehicle_id").toLongLong();
    bool found = currentId == 0;
    FormDialog::Choices choices = {qMakePair(QStringLiteral("Choose a vehicle"), QVariant(0))};
    const QList<QVariantMap> active = repository.vehicles(true, error);
    for (const QVariantMap &vehicle : active) {
        choices.append(qMakePair(vehicleLabel(vehicle), QVariant(vehicle.value("vehicle_id").toLongLong())));
        found |= vehicle.value("vehicle_id").toLongLong() == currentId;
    }
    if (!found) choices.append(qMakePair(vehicleLabel(current) + QStringLiteral(" - archived"), QVariant(currentId)));
    return choices;
}

FormDialog::SaveAction MaintenancePage::guarded(const FormDialog::SaveAction &action)
{
    return [this, action](const QVariantMap &values, FieldErrors *errors) {
        if (action(values, errors)) return true;
        if (errors->contains(QString())) errors->insert(QString(), databaseFailure(errors->value(QString())));
        return false;
    };
}

void MaintenancePage::openForm(FormDialog *dialog)
{
    dialog->exec();
    dialog->deleteLater();
    if (!DatabaseConnection::isOpen()) { emit connectionLost(); return; }
    reload();
}

qint64 MaintenancePage::editWork(qint64 id, const QVariantMap &preset, qint64 incidentId)
{
    const QString caption = QStringLiteral("Maintenance work");
    QString error;
    QVariantMap current = id ? repository.work(id, &error) : preset;
    if (!error.isEmpty()) { reportFailure(caption, error); return 0; }
    const FormDialog::Choices vehicles = vehicleChoices(current, &error);
    const QList<QVariantMap> active = error.isEmpty() ? repository.activeProviders(&error) : QList<QVariantMap>();
    if (!error.isEmpty()) { reportFailure(caption, error); return 0; }

    const qint64 currentProvider = current.value("provider_id").toLongLong();
    bool found = currentProvider == 0;
    FormDialog::Choices providers = {qMakePair(QStringLiteral("Not chosen yet"), QVariant(0))};
    for (const QVariantMap &provider : active) {
        providers.append(qMakePair(provider.value("provider_name").toString(), QVariant(provider.value("provider_id").toLongLong())));
        found |= provider.value("provider_id").toLongLong() == currentProvider;
    }
    if (!found) providers.append(qMakePair(current.value("provider_name").toString() + QStringLiteral(" - inactive"), QVariant(currentProvider)));

    const QString status = current.value("status", QStringLiteral("SCHEDULED")).toString();
    if (!id) {
        current.insert("planned_start", QDate::currentDate());
        current.insert("planned_end", QDate::currentDate().addDays(1));
    }
    qint64 savedId = 0;
    auto *dialog = new FormDialog(id ? QStringLiteral("Edit work  ·  %1").arg(status) : QStringLiteral("Schedule work"), QStringLiteral("Save work"), current,
        guarded([this, id, incidentId, &savedId](const QVariantMap &values, FieldErrors *errors) { return service.saveWork(values, id, errors, &savedId, incidentId); }), this);
    QComboBox *vehicle = dialog->addChoice(QStringLiteral("vehicle_id"), QStringLiteral("Vehicle"), vehicles);
    dialog->addChoice(QStringLiteral("work_type"), QStringLiteral("Type"), FormDialog::plainChoices(MaintenanceService::workTypes()));
    dialog->addText(QStringLiteral("summary"), QStringLiteral("Work"), 300, QStringLiteral("For example: brake pads and discs"));
    dialog->addChoice(QStringLiteral("provider_id"), QStringLiteral("Provider"), providers);
    QDateEdit *start = dialog->addDate(QStringLiteral("planned_start"), QStringLiteral("Planned start"));
    QDateEdit *end = dialog->addDate(QStringLiteral("planned_end"), QStringLiteral("Planned return"));
    QLabel *bookings = dialog->addInformation(QStringLiteral("Bookings"));
    dialog->addWholeNumber(QStringLiteral("due_mileage_km"), status == QStringLiteral("COMPLETED") ? QStringLiteral("Next service (km)") : QStringLiteral("Due at (km)"), QStringLiteral("Optional"));
    dialog->addMoney(QStringLiteral("cost"), QStringLiteral("Cost"));
    dialog->addNotes(QStringLiteral("notes"), QStringLiteral("Notes"));
    dialog->addRemark(status == QStringLiteral("COMPLETED") ? QStringLiteral("Completed work is history. Only the cost and the notes can change.")
                                                            : QStringLiteral("The vehicle can be booked again from the planned return date."));
    dialog->enableOnly(MaintenanceService::editableWorkFields(status));
    if (incidentId) vehicle->setEnabled(false); // the repair concerns the vehicle of the incident

    const auto preview = [this, vehicle, start, end, bookings, status] {
        const qint64 vehicleId = vehicle->currentData().toLongLong();
        if (!vehicleId || status == QStringLiteral("COMPLETED")) { setLabelState(bookings, QStringLiteral("muted"), QStringLiteral("—")); return; }
        QString reason;
        const bool free = service.vehicleFree(vehicleId, status == QStringLiteral("SCHEDULED") ? start->date() : QDate::currentDate(), end->date(), &reason);
        setLabelState(bookings, free ? QStringLiteral("available") : QStringLiteral("warning"), free ? QStringLiteral("No booking during these dates.") : reason);
    };
    connect(vehicle, &QComboBox::currentIndexChanged, dialog, preview);
    connect(start, &QDateEdit::dateChanged, dialog, [end, preview](const QDate &date) { if (end->date() <= date) end->setDate(date.addDays(1)); preview(); });
    connect(end, &QDateEdit::dateChanged, dialog, preview);
    preview();
    openForm(dialog);
    return savedId;
}

void MaintenancePage::showHistory(qint64 vehicleId, const QString &registration)
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Vehicle history  ·  ") + registration);
    dialog.resize(980, 480);
    auto *work = new QSqlQueryModel(&dialog), *incidents = new QSqlQueryModel(&dialog);
    QString error;
    if (!repository.vehicleHistory(vehicleId, work, incidents, &error)) { reportFailure(QStringLiteral("Vehicle history"), error); return; }
    auto *layout = new QVBoxLayout(&dialog);
    auto *title = new QLabel(dialog.windowTitle(), &dialog);
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);
    auto *tabs = new QTabWidget(&dialog);
    tabs->addTab(readOnlyTable(work, tabs), QStringLiteral("Maintenance (%1)").arg(work->rowCount()));
    tabs->addTab(readOnlyTable(incidents, tabs), QStringLiteral("Incidents (%1)").arg(incidents->rowCount()));
    layout->addWidget(tabs);
    auto *close = new QPushButton(QStringLiteral("Close"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}
