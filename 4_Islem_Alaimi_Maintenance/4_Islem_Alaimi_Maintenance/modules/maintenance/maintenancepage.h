#pragma once

#include "formdialog.h"
#include "maintenanceservice.h"
#include "modules/shared/recordpage.h"

// What the three pages of this module share: the work form and the vehicle history.
class MaintenancePage : public RecordPage
{
    Q_OBJECT
public:
    using RecordPage::RecordPage;

protected:
    // id is 0 for new work. preset fills the form. With incidentId, the new work is linked to that incident.
    qint64 editWork(qint64 id, const QVariantMap &preset = QVariantMap(), qint64 incidentId = 0);
    void showHistory(qint64 vehicleId, const QString &registration);
    // Shows a form and reloads the page. save returns the errors to display.
    void openForm(FormDialog *dialog);
    FormDialog::SaveAction guarded(const FormDialog::SaveAction &action);

    static QString vehicleLabel(const QVariantMap &vehicle);
    // Active vehicles, plus the current one when it has been archived since.
    FormDialog::Choices vehicleChoices(const QVariantMap &current, QString *error) const;

    MaintenanceRepository repository;
    MaintenanceService service;
};
