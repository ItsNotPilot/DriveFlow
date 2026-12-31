#include "customerswidget.h"
#include "connection.h"
#include "customerdialog.h"
#include "customerprofile.h"
#include "qrcard.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

namespace {
// Windows draws cell text with wider margins than the default size hint allows for,
// which would cut off the end of every value.
class CellDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        return QStyledItemDelegate::sizeHint(option, index) + QSize(16, 0);
    }
};

void setState(QLabel *label, const QString &name, const QString &text)
{
    label->setObjectName(name);
    label->setText(text);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

QFrame *metricCard(const QString &caption, QLabel **value, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("metricCard"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    auto *label = new QLabel(caption, frame);
    label->setObjectName(QStringLiteral("metricCaption"));
    *value = new QLabel(QStringLiteral("—"), frame);
    (*value)->setObjectName(QStringLiteral("metricValue"));
    layout->addWidget(label);
    layout->addWidget(*value);
    return frame;
}

QTableView *readOnlyView(QSqlQueryModel *model, QWidget *parent)
{
    auto *view = new QTableView(parent);
    view->setModel(model);
    view->setItemDelegate(new CellDelegate(view));
    view->setAlternatingRowColors(true);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->horizontalHeader()->setStretchLastSection(true);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    return view;
}
// Says what will happen before it happens; Cancel is the default answer.
bool confirmRemoval(QWidget *parent, const QString &name, const QString &history)
{
    QMessageBox box(parent);
    box.setIcon(history.isEmpty() ? QMessageBox::Warning : QMessageBox::Question);
    box.setWindowTitle(history.isEmpty() ? QStringLiteral("Delete permanently") : QStringLiteral("Archive"));
    box.setText(history.isEmpty()
        ? QStringLiteral("Permanently delete %1?\nThis cannot be undone.").arg(name)
        : QStringLiteral("%1 cannot be deleted because of their history: %2.\n\nArchive instead? The history is kept, and the record moves to the Archived list, where it can be restored.").arg(name, history));
    QPushButton *confirm = box.addButton(history.isEmpty() ? QStringLiteral("Delete") : QStringLiteral("Archive"), QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton(QMessageBox::Cancel));
    box.exec();
    return box.clickedButton() == confirm;
}
}

CustomersWidget::CustomersWidget(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto *headingRow = new QHBoxLayout;
    auto *heading = new QVBoxLayout;
    auto *title = new QLabel(QStringLiteral("Customers"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *subtitle = new QLabel(QStringLiteral("Manage customer profiles, driving licences, and rental history."), this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    heading->addWidget(title);
    heading->addWidget(subtitle);
    headingRow->addLayout(heading);
    headingRow->addStretch();
    connectionStatus = new QLabel(this);
    headingRow->addWidget(connectionStatus, 0, Qt::AlignVCenter);
    root->addLayout(headingRow);

    auto *metrics = new QHBoxLayout;
    metrics->setSpacing(12);
    metrics->addWidget(metricCard(QStringLiteral("ACTIVE CUSTOMERS"), &activeValue, this));
    metrics->addWidget(metricCard(QStringLiteral("LICENCES EXPIRING SOON"), &expiringValue, this));
    metrics->addWidget(metricCard(QStringLiteral("EXPIRED LICENCES"), &expiredValue, this));
    root->addLayout(metrics);

    alertRow = new QWidget(this);
    auto *alertLayout = new QHBoxLayout(alertRow);
    alertLayout->setContentsMargins(0, 0, 0, 0);
    alertText = new QLabel(alertRow);
    alertText->setObjectName(QStringLiteral("warning"));
    auto *review = new QPushButton(QStringLiteral("Review licences"), alertRow);
    alertLayout->addWidget(alertText, 1);
    alertLayout->addWidget(review);
    alertRow->hide();
    root->addWidget(alertRow);

    auto *filters = new QHBoxLayout;
    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search name, phone, e-mail, or licence"));
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(260);
    licence = new QComboBox(this);
    licence->addItem(QStringLiteral("All licences"), "ALL");
    licence->addItem(QStringLiteral("Valid"), "VALID");
    licence->addItem(QStringLiteral("Expiring soon"), "EXPIRING SOON");
    licence->addItem(QStringLiteral("Expired"), "EXPIRED");
    country = new QComboBox(this);
    country->addItem(QStringLiteral("All countries"), "ALL");
    activity = new QComboBox(this);
    activity->addItem(QStringLiteral("Active"), "Y");
    activity->addItem(QStringLiteral("Archived"), "N");
    activity->addItem(QStringLiteral("All records"), "ALL");
    filters->addWidget(search, 1);
    filters->addWidget(licence);
    filters->addWidget(country);
    filters->addWidget(activity);
    root->addLayout(filters);

    auto *actions = new QHBoxLayout;
    addButton = new QPushButton(QStringLiteral("+ Add customer"), this);
    addButton->setObjectName(QStringLiteral("primaryButton"));
    editButton = new QPushButton(QStringLiteral("Edit"), this);
    archive = new QPushButton(QStringLiteral("Delete / archive"), this);
    auto *check = new QPushButton(QStringLiteral("Check licence"), this);
    auto *history = new QPushButton(QStringLiteral("History"), this);
    auto *pdf = new QPushButton(QStringLiteral("Profile PDF"), this);
    auto *print = new QPushButton(QStringLiteral("Print"), this);
    auto *refresh = new QPushButton(QStringLiteral("Refresh"), this);
    for (QPushButton *button : {addButton, editButton, archive, check, history, pdf, print}) actions->addWidget(button);
    actions->addStretch();
    actions->addWidget(refresh);
    root->addLayout(actions);

    table = new QTableView(this);
    table->setItemDelegate(new CellDelegate(table));
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    table->setSortingEnabled(true);
    model = new QSqlQueryModel(this);
    proxy = new QSortFilterProxyModel(this);
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    table->setModel(proxy);
    auto *body = new QHBoxLayout;
    body->setSpacing(12);
    auto *records = new QVBoxLayout;
    records->setSpacing(8);
    records->addWidget(table, 1);
    qrCard = new QrCard(QStringLiteral("Select a customer to see their QR code."), this);
    body->addLayout(records, 1);
    body->addWidget(qrCard, 0, Qt::AlignTop);
    root->addLayout(body, 1);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, &CustomersWidget::updateQrCard);
    resultSummary = new QLabel(this);
    resultSummary->setObjectName(QStringLiteral("muted"));
    records->addWidget(resultSummary);

    connect(search, &QLineEdit::textChanged, this, &CustomersWidget::reload);
    for (QComboBox *filter : {licence, country, activity})
        connect(filter, &QComboBox::currentIndexChanged, this, &CustomersWidget::reload);
    connect(refresh, &QPushButton::clicked, this, &CustomersWidget::reload);
    connect(review, &QPushButton::clicked, this, &CustomersWidget::showAlerts);
    connect(addButton, &QPushButton::clicked, this, [this] { editCustomer(0); });
    connect(editButton, &QPushButton::clicked, this, [this] { if (const qint64 id = requireSelection()) editCustomer(id); });
    connect(table, &QTableView::doubleClicked, this, [this] { if (const qint64 id = selectedId()) editCustomer(id); });
    connect(archive, &QPushButton::clicked, this, &CustomersWidget::archiveCustomer);
    connect(check, &QPushButton::clicked, this, &CustomersWidget::checkLicence);
    connect(history, &QPushButton::clicked, this, &CustomersWidget::showHistory);
    connect(pdf, &QPushButton::clicked, this, &CustomersWidget::exportProfile);
    connect(print, &QPushButton::clicked, this, &CustomersWidget::printProfile);
    setDatabaseConnected(DatabaseConnection::isOpen());
}

qint64 CustomersWidget::selectedId() const
{
    const QModelIndex current = table->currentIndex();
    if (!current.isValid()) return 0;
    const QModelIndex source = proxy->mapToSource(current);
    return source.sibling(source.row(), 0).data().toLongLong();
}

qint64 CustomersWidget::requireSelection()
{
    const qint64 id = selectedId();
    if (!id) QMessageBox::information(this, QStringLiteral("Select a customer"), QStringLiteral("Choose a customer row first."));
    return id;
}

void CustomersWidget::selectRecord(qint64 id)
{
    for (int row = 0; id && row < proxy->rowCount(); ++row) {
        if (proxy->index(row, 0).data().toLongLong() != id) continue;
        table->setCurrentIndex(proxy->index(row, 1));
        break;
    }
    updateQrCard();
}

void CustomersWidget::updateQrCard()
{
    const qint64 id = selectedId();
    const QModelIndex row = table->currentIndex();
    const bool archived = id && row.siblingAtColumn(10).data().toString() == QStringLiteral("N");
    archive->setText(archived ? QStringLiteral("Restore") : QStringLiteral("Delete / archive"));
    if (!id) { qrCard->clear(); return; }
    qrCard->showRecord(QrCard::reference(QStringLiteral("CUSTOMER"), id),
                       row.siblingAtColumn(2).data().toString() + ' ' + row.siblingAtColumn(1).data().toString());
}

void CustomersWidget::reportFailure(const QString &title, const QString &error)
{
    if (!DatabaseConnection::isAlive()) { emit connectionLost(); return; }
    QMessageBox::warning(this, title, error);
    reload();
}

void CustomersWidget::setDatabaseConnected(bool connected, const QString &message)
{
    setState(connectionStatus, connected ? QStringLiteral("connectionOk") : QStringLiteral("connectionOff"),
             connected ? QStringLiteral("Oracle · ") + DatabaseConnection::userName() : QStringLiteral("DATABASE OFFLINE"));
    connectionStatus->setToolTip(message);
    if (connected) { reload(); return; }
    model->clear();
    updateQrCard();
    for (QLabel *value : {activeValue, expiringValue, expiredValue}) value->setText(QStringLiteral("—"));
    alertRow->hide();
    resultSummary->setText(QStringLiteral("Connect to Oracle to load customer records."));
}

void CustomersWidget::reloadCountries()
{
    const QSignalBlocker blocker(country);
    const QString selected = country->currentData().toString();
    while (country->count() > 1) country->removeItem(1);
    for (const QString &code : repository.countries()) country->addItem(code, code);
    country->setCurrentIndex(qMax(0, country->findData(selected)));
}

void CustomersWidget::reload()
{
    if (!DatabaseConnection::isOpen()) { setDatabaseConnected(false); return; }
    reloadCountries();
    CustomerFilters filters;
    filters.search = search->text();
    filters.licenceStatus = licence->currentData().toString();
    filters.country = country->currentData().toString();
    filters.activity = activity->currentData().toString();
    const qint64 keep = recordToSelect ? recordToSelect : selectedId();
    recordToSelect = 0;
    QString error;
    int active = 0, expiring = 0, expired = 0;
    if (!repository.findCustomers(model, filters, &error) || !repository.summary(&active, &expiring, &expired, &error)) {
        updateQrCard();
        resultSummary->setText(error);
        if (!DatabaseConnection::isAlive()) emit connectionLost();
        return;
    }
    while (model->canFetchMore()) model->fetchMore(); // so that sorting and the count cover every row
    selectRecord(keep);
    table->setColumnHidden(0, true);
    table->resizeColumnsToContents();
    resultSummary->setText(model->rowCount() ? QStringLiteral("%1 %2 shown").arg(model->rowCount()).arg(model->rowCount() == 1 ? QStringLiteral("customer") : QStringLiteral("customers"))
                                             : QStringLiteral("No customers match these filters. Add a customer to begin."));
    activeValue->setText(QString::number(active));
    expiringValue->setText(QString::number(expiring));
    expiredValue->setText(QString::number(expired));
    alertText->setText(QStringLiteral("⚠  Licence alert: %1 expired, %2 expiring within %3 days.")
                           .arg(expired).arg(expiring).arg(CustomerRepository::ExpiryAlertDays));
    alertRow->setVisible(expired + expiring > 0);
}

void CustomersWidget::setPermissions(bool edit, bool remove)
{
    mayEdit = edit;
    mayRemove = remove;
    addButton->setVisible(edit);
    editButton->setVisible(edit);
    archive->setVisible(remove);
}

void CustomersWidget::editCustomer(qint64 id)
{
    if (!mayEdit) return;
    QString error;
    const QVariantMap current = id ? repository.find(id, &error) : QVariantMap();
    if (id && current.isEmpty()) { reportFailure(QStringLiteral("Customer"), error); return; }

    QWidget *form = this;
    qint64 savedId = id;
    const auto databaseFailure = [this](const QString &message) {
        if (DatabaseConnection::isAlive()) return message;
        model->clear();
        DatabaseConnection::close();
        return DatabaseConnection::open()
            ? QStringLiteral("The connection to Oracle dropped and has been restored. Click Save again.")
            : QStringLiteral("Oracle is not reachable. Your entries are kept: check that Oracle is running, then click Save again.");
    };
    CustomerDialog dialog(id, current, [&](const QVariantMap &values, FieldErrors *errors) {
        QString message, field;
        QStringList warnings = CustomerService::licenceWarnings(values, current);
        if (!service.detectDuplicates(values, current, id, errors, &warnings, &message)) {
            errors->insert(QString(), databaseFailure(message));
            return false;
        }
        if (!errors->isEmpty()) return false;
        if (!warnings.isEmpty()
            && QMessageBox::question(form, QStringLiteral("Please check"),
                                     warnings.join('\n') + QStringLiteral("\n\nSave this customer anyway?")) != QMessageBox::Yes)
            return false;
        if (service.save(values, id, &message, &savedId, &field)) return true;
        errors->insert(field, databaseFailure(message));
        return false;
    }, this);
    form = &dialog;
    dialog.exec();
    if (!DatabaseConnection::isOpen()) { emit connectionLost(); return; }
    recordToSelect = savedId;
    reload();
}

void CustomersWidget::archiveCustomer()
{
    if (!mayRemove) return;
    const qint64 id = requireSelection();
    if (!id) return;
    QString message, error;
    const QVariantMap customer = repository.find(id, &error);
    if (customer.isEmpty()) { reportFailure(QStringLiteral("Customer"), error); return; }
    const QString name = customer.value("first_name").toString() + ' ' + customer.value("last_name").toString();

    bool done = false;
    if (customer.value("is_active").toString() == QStringLiteral("N")) {
        if (QMessageBox::question(this, QStringLiteral("Restore customer"),
                                  QStringLiteral("%1 is archived. Make this customer active again?").arg(name)) != QMessageBox::Yes) return;
        done = repository.restore(id, &error);
        message = QStringLiteral("Customer restored.");
    } else {
        const int reservations = repository.historyCount(id, &error);
        if (reservations < 0) { reportFailure(QStringLiteral("Customer"), error); return; }
        const QString history = reservations == 0 ? QString()
            : QStringLiteral("%1 %2").arg(reservations).arg(reservations == 1 ? QStringLiteral("reservation") : QStringLiteral("reservations"));
        if (!confirmRemoval(this, name, history)) return;
        done = repository.archiveOrDelete(id, &message, &error);
    }
    if (!done) { reportFailure(QStringLiteral("Customer"), error); return; }
    QMessageBox::information(this, QStringLiteral("Customer"), message);
    reload();
}

void CustomersWidget::checkLicence()
{
    const qint64 id = requireSelection();
    if (!id) return;
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Check licence"));
    auto *layout = new QVBoxLayout(&dialog);
    auto *title = new QLabel(QStringLiteral("Rental eligibility"), &dialog);
    title->setObjectName(QStringLiteral("dialogTitle"));
    layout->addWidget(title);
    auto *form = new QFormLayout;
    auto *start = new QDateEdit(QDate::currentDate(), &dialog);
    start->setCalendarPopup(true);
    start->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    start->setMinimumDate(QDate::currentDate());
    form->addRow(QStringLiteral("Rental start"), start);
    layout->addLayout(form);
    auto *result = new QLabel(&dialog);
    result->setWordWrap(true);
    result->setMinimumWidth(360);
    layout->addWidget(result);
    auto *buttons = new QHBoxLayout;
    auto *close = new QPushButton(QStringLiteral("Close"), &dialog);
    auto *check = new QPushButton(QStringLiteral("Check licence"), &dialog);
    check->setObjectName(QStringLiteral("primaryButton"));
    buttons->addStretch();
    buttons->addWidget(close);
    buttons->addWidget(check);
    layout->addLayout(buttons);
    connect(check, &QPushButton::clicked, &dialog, [this, id, start, result] {
        QString reason;
        const bool eligible = service.validateLicence(id, start->date(), &reason);
        setState(result, eligible ? QStringLiteral("available") : QStringLiteral("warning"), reason);
    });
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    dialog.exec();
}

void CustomersWidget::showHistory()
{
    const qint64 id = requireSelection();
    if (!id) return;
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Customer history"));
    dialog.resize(900, 520);
    auto *layout = new QVBoxLayout(&dialog);
    auto *tabs = new QTabWidget(&dialog);
    auto *reservations = new QSqlQueryModel(&dialog);
    auto *rentals = new QSqlQueryModel(&dialog);
    QString error;
    if (!repository.rentalHistory(id, reservations, rentals, &error)) { reportFailure(QStringLiteral("History"), error); return; }
    tabs->addTab(readOnlyView(reservations, tabs), QStringLiteral("Reservations"));
    tabs->addTab(readOnlyView(rentals, tabs), QStringLiteral("Rentals"));
    layout->addWidget(tabs);
    auto *close = new QPushButton(QStringLiteral("Close"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

void CustomersWidget::showAlerts()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("Licence alerts"));
    dialog.resize(900, 420);
    auto *layout = new QVBoxLayout(&dialog);
    auto *alerts = new QSqlQueryModel(&dialog);
    QString error;
    if (!repository.licenceAlerts(alerts, &error)) { reportFailure(QStringLiteral("Licence alerts"), error); return; }
    layout->addWidget(readOnlyView(alerts, &dialog));
    auto *close = new QPushButton(QStringLiteral("Close"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    layout->addWidget(close, 0, Qt::AlignRight);
    dialog.exec();
}

void CustomersWidget::exportProfile()
{
    const qint64 id = requireSelection();
    if (!id) return;
    QString error;
    QSqlQueryModel reservations, rentals;
    const QVariantMap customer = repository.find(id, &error);
    if (customer.isEmpty() || !repository.rentalHistory(id, &reservations, &rentals, &error)) { reportFailure(QStringLiteral("Profile PDF"), error); return; }
    while (reservations.canFetchMore()) reservations.fetchMore();
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export customer profile"),
                                                      QStringLiteral("customer-%1-profile.pdf").arg(id, 6, 10, QChar('0')), QStringLiteral("PDF files (*.pdf)"));
    if (path.isEmpty()) return;
    if (!CustomerProfile::exportPdf(path, id, customer, reservations, &error)) { QMessageBox::warning(this, QStringLiteral("Profile PDF"), error); return; }
    QMessageBox::information(this, QStringLiteral("PDF exported"), QStringLiteral("Saved to %1").arg(path));
}

void CustomersWidget::printProfile()
{
    const qint64 id = requireSelection();
    if (!id) return;
    QString error;
    QSqlQueryModel reservations, rentals;
    const QVariantMap customer = repository.find(id, &error);
    if (customer.isEmpty() || !repository.rentalHistory(id, &reservations, &rentals, &error)) { reportFailure(QStringLiteral("Print"), error); return; }
    while (reservations.canFetchMore()) reservations.fetchMore();
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QStringLiteral("DriveFlow customer profile"));
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() != QDialog::Accepted) return;
    printer.setFullPage(true);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Portrait);
    if (!CustomerProfile::render(&printer, id, customer, reservations, &error)) QMessageBox::warning(this, QStringLiteral("Print"), error);
}
