#pragma once

#include "maintenancepage.h"

class QLineEdit;

class IncidentsWidget final : public MaintenancePage
{
    Q_OBJECT
public:
    explicit IncidentsWidget(QWidget *parent = nullptr);
    // A repair is maintenance work, so it needs that permission too. Call this after setPermissions.
    void setRepairAllowed(bool allow);

protected:
    bool loadRecords(QString *error) override;
    void selectionChanged() override;

private:
    void edit(qint64 id);
    void move(const QString &newStatus);
    void scheduleRepair();

    QLineEdit *search = nullptr;
    QComboBox *statusFilter = nullptr;
    QComboBox *severityFilter = nullptr;
    QPushButton *editButton = nullptr;
    QPushButton *nextButton = nullptr;
    QPushButton *reopenButton = nullptr;
    QPushButton *repairButton = nullptr;
    bool repairAllowed = true;
    QLabel *open = nullptr;
    QLabel *investigating = nullptr;
    QLabel *serious = nullptr;
};
