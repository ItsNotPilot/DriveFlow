#pragma once

#include "maintenancerepository.h"

#include <QDialog>

class QComboBox;
class QDateEdit;
class QLabel;
class QPushButton;

// Cost report: filter by period, vehicle, and status, then export or print exactly what is listed.
class ReportDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit ReportDialog(QWidget *parent = nullptr);

private:
    void refresh();
    void exportPdf();
    void print();
    QString description() const;

    MaintenanceRepository repository;
    QSqlQueryModel *model = nullptr;
    QDateEdit *from = nullptr;
    QDateEdit *to = nullptr;
    QComboBox *vehicle = nullptr;
    QComboBox *status = nullptr;
    QLabel *total = nullptr;
    QPushButton *exportButton = nullptr;
    QPushButton *printButton = nullptr;
};
