#include "reportdialog.h"
#include "maintenancereport.h"
#include "modules/shared/recordpage.h"

#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

ReportDialog::ReportDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Maintenance cost report"));
    resize(1180, 600);
    const int year = QDate::currentDate().year();
    from = new QDateEdit(QDate(year, 1, 1), this);
    to = new QDateEdit(QDate(year, 12, 31), this);
    for (QDateEdit *date : {from, to}) { date->setCalendarPopup(true); date->setDisplayFormat(QStringLiteral("yyyy-MM-dd")); }
    from->setObjectName(QStringLiteral("from"));
    to->setObjectName(QStringLiteral("to"));
    vehicle = new QComboBox(this);
    vehicle->setObjectName(QStringLiteral("vehicle"));
    vehicle->addItem(QStringLiteral("All vehicles"), 0);
    QString error;
    const QList<QVariantMap> vehicles = repository.vehicles(false, &error);
    for (const QVariantMap &row : vehicles)
        vehicle->addItem(QStringLiteral("%1 · %2 %3").arg(row.value("registration_no").toString(), row.value("make").toString(), row.value("model").toString()), row.value("vehicle_id").toLongLong());
    status = new QComboBox(this);
    status->setObjectName(QStringLiteral("status"));
    status->addItem(QStringLiteral("All statuses"), "ALL");
    for (const char *value : {"SCHEDULED", "IN_PROGRESS", "COMPLETED", "CANCELLED"}) status->addItem(QLatin1String(value), QLatin1String(value));

    auto *layout = new QVBoxLayout(this);
    auto *title = new QLabel(windowTitle(), this);
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);
    auto *filters = new QHBoxLayout;
    filters->addWidget(new QLabel(QStringLiteral("Started from"), this));
    filters->addWidget(from);
    filters->addWidget(new QLabel(QStringLiteral("to"), this));
    filters->addWidget(to);
    filters->addWidget(vehicle, 1);
    filters->addWidget(status);
    layout->addLayout(filters);
    model = new QSqlQueryModel(this);
    layout->addWidget(readOnlyTable(model, this), 1);
    auto *bottom = new QHBoxLayout;
    total = new QLabel(this);
    total->setObjectName(QStringLiteral("metricValue"));
    bottom->addWidget(total, 1);
    exportButton = new QPushButton(QStringLiteral("Export PDF"), this);
    exportButton->setObjectName(QStringLiteral("primaryButton"));
    printButton = new QPushButton(QStringLiteral("Print"), this);
    auto *close = new QPushButton(QStringLiteral("Close"), this);
    for (QPushButton *button : {exportButton, printButton, close}) bottom->addWidget(button);
    layout->addLayout(bottom);
    auto *note = new QLabel(QStringLiteral("Cancelled work is listed but not counted. Scheduled and running work counts with its expected cost."), this);
    note->setObjectName(QStringLiteral("muted"));
    layout->addWidget(note);
    connect(exportButton, &QPushButton::clicked, this, &ReportDialog::exportPdf);
    connect(printButton, &QPushButton::clicked, this, &ReportDialog::print);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(from, &QDateEdit::dateChanged, this, &ReportDialog::refresh);
    connect(to, &QDateEdit::dateChanged, this, &ReportDialog::refresh);
    connect(vehicle, &QComboBox::currentIndexChanged, this, &ReportDialog::refresh);
    connect(status, &QComboBox::currentIndexChanged, this, &ReportDialog::refresh);
    refresh();
}

QString ReportDialog::description() const
{
    return QStringLiteral("%1 to %2  ·  %3  ·  %4").arg(from->date().toString(Qt::ISODate), to->date().toString(Qt::ISODate), vehicle->currentText(), status->currentText());
}

void ReportDialog::refresh()
{
    QString error;
    bool ready = false;
    if (to->date() < from->date()) { model->clear(); setLabelState(total, QStringLiteral("warning"), QStringLiteral("The end of the period must not be before its start.")); }
    else if (!repository.costReport(model, {from->date(), to->date(), vehicle->currentData().toLongLong(), status->currentData().toString()}, &error)) {
        model->clear();
        setLabelState(total, QStringLiteral("warning"), error);
    } else {
        const int count = model->rowCount();
        setLabelState(total, QStringLiteral("metricValue"), QStringLiteral("%1 TND  (completed: %2, %3 %4)").arg(MaintenanceReport::totalCost(*model), 0, 'f', 3).arg(MaintenanceReport::totalCost(*model, true), 0, 'f', 3).arg(count).arg(count == 1 ? QStringLiteral("record") : QStringLiteral("records")));
        ready = count > 0;
    }
    exportButton->setEnabled(ready);
    printButton->setEnabled(ready);
}

void ReportDialog::exportPdf()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export maintenance report"), QStringLiteral("maintenance-report-%1.pdf").arg(QDate::currentDate().toString(Qt::ISODate)), QStringLiteral("PDF files (*.pdf)"));
    if (path.isEmpty()) return;
    QString error;
    if (MaintenanceReport::exportPdf(path, *model, description(), &error)) QMessageBox::information(this, QStringLiteral("PDF exported"), QStringLiteral("Saved to %1").arg(path));
    else QMessageBox::warning(this, QStringLiteral("Maintenance report"), error);
}

void ReportDialog::print()
{
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QStringLiteral("DriveFlow maintenance report"));
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() != QDialog::Accepted) return;
    printer.setFullPage(true);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Portrait);
    QString error;
    if (!MaintenanceReport::render(&printer, *model, description(), &error)) QMessageBox::warning(this, QStringLiteral("Print"), error);
}
