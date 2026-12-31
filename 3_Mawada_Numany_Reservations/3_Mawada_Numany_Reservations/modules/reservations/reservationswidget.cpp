#include "reservationswidget.h"
#include "connection.h"
#include "contractdocument.h"
#include "modules/shared/qrcard.h"
#include "reservationdialog.h"

#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

namespace {
enum Column { Code = 1, Status = 2, Customer = 4, Registration = 5 };

QString nextLabel(const QString &status)
{
    const QString next = ReservationService::nextStatus(status);
    if (next == QStringLiteral("ACTIVE")) return QStringLiteral("Start rental");
    if (next == QStringLiteral("COMPLETED")) return QStringLiteral("Complete rental");
    return QStringLiteral("Confirm booking");
}
}

ReservationsWidget::ReservationsWidget(QWidget *parent)
    : RecordPage(QStringLiteral("Reservations"), QStringLiteral("Book vehicles, follow each rental, and print contracts."), QStringLiteral("reservation"), QStringLiteral("reservations"), parent)
{
    pending = addMetric(QStringLiteral("PENDING"));
    confirmed = addMetric(QStringLiteral("CONFIRMED"));
    active = addMetric(QStringLiteral("ACTIVE RENTALS"));
    revenue = addMetric(QStringLiteral("COMPLETED CONTRACTS (TND)"));

    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search reservation, customer, or vehicle"));
    search->setClearButtonEnabled(true);
    statusFilter = new QComboBox(this);
    statusFilter->addItem(QStringLiteral("All statuses"), "ALL");
    statusFilter->addItem(QStringLiteral("Open (not finished)"), "OPEN");
    statusFilter->addItem(QStringLiteral("Needs attention"), "LATE");
    for (const char *value : {"PENDING", "CONFIRMED", "ACTIVE", "COMPLETED", "CANCELLED"}) statusFilter->addItem(QLatin1String(value), QLatin1String(value));
    filters->addWidget(search, 1);
    filters->addWidget(statusFilter);
    connect(search, &QLineEdit::textChanged, this, &ReservationsWidget::reload);
    connect(statusFilter, &QComboBox::currentIndexChanged, this, &ReservationsWidget::reload);
    addAlert(QStringLiteral("Show them"), [this] { search->clear(); statusFilter->setCurrentIndex(statusFilter->findData("LATE")); });

    addAction(QStringLiteral("+ New booking"), [this] { edit(0); }, Right::Edit, true);
    editButton = addAction(QStringLiteral("Edit"), [this] { if (const qint64 id = requireSelection()) edit(id); }, Right::Edit);
    nextButton = addAction(nextLabel(QString()), [this] { advance(); }, Right::Edit);
    cancelButton = addAction(QStringLiteral("Cancel booking"), [this] { cancelBooking(); }, Right::Remove);
    addAction(QStringLiteral("Contract PDF"), [this] { exportContract(); });
    addAction(QStringLiteral("Print"), [this] { printContract(); });
    addAction(QStringLiteral("Statistics"), [this] { showStatistics(); });
    connect(table, &QTableView::doubleClicked, this, [this] { if (allowed(Right::Edit) && editButton->isEnabled()) edit(selectedId()); });

    qrCard = new QrCard(QStringLiteral("Select a reservation to see its QR code."), this);
    body->addWidget(qrCard, 0, Qt::AlignTop);
    setDatabaseConnected(DatabaseConnection::isOpen());
}

QString ReservationsWidget::status() const { return cell(Status); }

void ReservationsWidget::selectionChanged()
{
    if (!qrCard) return; // still under construction
    const qint64 id = selectedId();
    const QString current = status();
    editButton->setEnabled(!ReservationService::editableFields(current).isEmpty());
    nextButton->setText(nextLabel(current));
    nextButton->setEnabled(!ReservationService::nextStatus(current).isEmpty());
    cancelButton->setEnabled(ReservationService::canCancel(current));
    if (id) qrCard->showRecord(QrCard::reference(QStringLiteral("RESERVATION"), id), cell(Code));
    else qrCard->clear();
}

bool ReservationsWidget::loadRecords(QString *error)
{
    ReservationSummary totals;
    if (!repository.findReservations(model, {search->text(), statusFilter->currentData().toString()}, error) || !repository.summary(&totals, error)) return false;
    pending->setText(QString::number(totals.pending));
    confirmed->setText(QString::number(totals.confirmed));
    active->setText(QString::number(totals.active));
    revenue->setText(QString::number(totals.revenue, 'f', 3));
    QStringList alerts;
    if (totals.lateReturns) alerts.append(QStringLiteral("%1 not returned on time").arg(totals.lateReturns));
    if (totals.missedStarts) alerts.append(QStringLiteral("%1 not started on the planned date").arg(totals.missedStarts));
    showAlert(alerts.isEmpty() ? QString() : QStringLiteral("⚠  Rentals to check: %1.").arg(alerts.join(QStringLiteral(", "))));
    return true;
}

void ReservationsWidget::edit(qint64 id)
{
    QString error;
    const QVariantMap current = id ? repository.find(id, &error) : QVariantMap();
    const QList<QVariantMap> customers = error.isEmpty() ? repository.bookableCustomers(&error) : QList<QVariantMap>();
    const QList<QVariantMap> vehicles = error.isEmpty() ? repository.bookableVehicles(&error) : QList<QVariantMap>();
    if (!error.isEmpty()) { reportFailure(QStringLiteral("Reservation"), error); return; }
    qint64 savedId = id;
    ReservationDialog dialog(current, customers, vehicles, [&](const QVariantMap &values, FieldErrors *errors) {
        if (service.save(values, id, errors, &savedId)) return true;
        if (errors->contains(QString())) errors->insert(QString(), databaseFailure(errors->value(QString())));
        return false;
    }, this);
    dialog.exec();
    if (!DatabaseConnection::isOpen()) { emit connectionLost(); return; }
    selectAfterReload(savedId);
    reload();
}

void ReservationsWidget::advance()
{
    const qint64 id = requireSelection();
    if (!id) return;
    const QString current = status(), code = cell(Code);
    if (QMessageBox::question(this, nextLabel(current), QStringLiteral("%1 for %2 (%3, %4)?").arg(nextLabel(current), code, cell(Customer), cell(Registration))) != QMessageBox::Yes) return;
    QString message, error;
    if (!service.advance(id, current, &message, &error)) { reportFailure(nextLabel(current), error); return; }
    QMessageBox::information(this, code, message);
    reload();
}

void ReservationsWidget::cancelBooking()
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (QMessageBox::question(this, QStringLiteral("Cancel booking"), QStringLiteral("Cancel %1? The dates become free, and the reservation stays in the history.\nThis cannot be undone.").arg(cell(Code))) != QMessageBox::Yes) return;
    QString error;
    if (!service.cancel(id, status(), &error)) { reportFailure(QStringLiteral("Cancel booking"), error); return; }
    reload();
}

void ReservationsWidget::showStatistics()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Rental statistics"));
    dialog.resize(860, 480);
    auto *byStatus = new QSqlQueryModel(&dialog), *byMonth = new QSqlQueryModel(&dialog), *byVehicle = new QSqlQueryModel(&dialog);
    QString error;
    if (!repository.statistics(byStatus, byMonth, byVehicle, &error)) { reportFailure(QStringLiteral("Statistics"), error); return; }
    auto *layout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget(&dialog);
    tabs->addTab(readOnlyTable(byStatus, tabs), QStringLiteral("By status"));
    tabs->addTab(readOnlyTable(byMonth, tabs), QStringLiteral("By month"));
    tabs->addTab(readOnlyTable(byVehicle, tabs), QStringLiteral("By vehicle"));
    layout->addWidget(tabs);
    auto *close = new QPushButton(QStringLiteral("Close"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

QVariantMap ReservationsWidget::contractData()
{
    const qint64 id = requireSelection();
    if (!id) return {};
    QString error;
    const QVariantMap reservation = repository.find(id, &error);
    if (reservation.isEmpty()) { reportFailure(QStringLiteral("Contract"), error); return {}; }
    const QString current = reservation.value("status").toString();
    if (current == QStringLiteral("PENDING") || current == QStringLiteral("CANCELLED")) {
        QMessageBox::information(this, QStringLiteral("Contract"), current == QStringLiteral("PENDING")
            ? QStringLiteral("Confirm this booking first. A contract needs a confirmed reservation.") : QStringLiteral("A cancelled reservation has no contract."));
        return {};
    }
    return reservation;
}

void ReservationsWidget::exportContract()
{
    const QVariantMap reservation = contractData();
    if (reservation.isEmpty()) return;
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export rental contract"), reservation.value("reservation_code").toString() + QStringLiteral("-contract.pdf"), QStringLiteral("PDF files (*.pdf)"));
    if (path.isEmpty()) return;
    QString error;
    if (ContractDocument::exportPdf(path, reservation, &error)) QMessageBox::information(this, QStringLiteral("PDF exported"), QStringLiteral("Saved to %1").arg(path));
    else QMessageBox::warning(this, QStringLiteral("Contract PDF"), error);
}

void ReservationsWidget::printContract()
{
    const QVariantMap reservation = contractData();
    if (reservation.isEmpty()) return;
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QStringLiteral("DriveFlow rental contract"));
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() != QDialog::Accepted) return;
    printer.setFullPage(true);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Portrait);
    QString error;
    if (!ContractDocument::render(&printer, reservation, &error)) QMessageBox::warning(this, QStringLiteral("Print"), error);
}
