#pragma once

#include "maintenancepage.h"

class QLineEdit;

class WorkWidget final : public MaintenancePage
{
    Q_OBJECT
public:
    explicit WorkWidget(QWidget *parent = nullptr);

protected:
    bool loadRecords(QString *error) override;
    void selectionChanged() override;

private:
    void advance();
    void complete(qint64 id);
    void cancelWork();

    QLineEdit *search = nullptr;
    QComboBox *statusFilter = nullptr;
    QComboBox *typeFilter = nullptr;
    QPushButton *editButton = nullptr;
    QPushButton *nextButton = nullptr;
    QPushButton *cancelButton = nullptr;
    QLabel *scheduled = nullptr;
    QLabel *inProgress = nullptr;
    QLabel *cost = nullptr;
};
