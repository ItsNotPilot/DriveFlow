#pragma once

#include "maintenancepage.h"

class QLineEdit;

class ProvidersWidget final : public MaintenancePage
{
    Q_OBJECT
public:
    explicit ProvidersWidget(QWidget *parent = nullptr);

protected:
    bool loadRecords(QString *error) override;
    void selectionChanged() override;

private:
    void edit(qint64 id);
    void toggleActive();

    QLineEdit *search = nullptr;
    QComboBox *activeFilter = nullptr;
    QPushButton *activeButton = nullptr;
};
