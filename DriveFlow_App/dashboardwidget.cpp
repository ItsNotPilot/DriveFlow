#include "dashboardwidget.h"
#include "connection.h"
#include "modules/shared/recordpage.h"

#include <QFrame>
#include <QGridLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>

DashboardWidget::DashboardWidget(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);
    auto *headingRow = new QHBoxLayout;
    auto *heading = new QVBoxLayout;
    auto *title = new QLabel(QStringLiteral("Dashboard"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *subtitle = new QLabel(QStringLiteral("The agency at a glance. Click a card to open its module."), this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    heading->addWidget(title);
    heading->addWidget(subtitle);
    headingRow->addLayout(heading);
    headingRow->addStretch();
    auto *refresh = new QPushButton(QStringLiteral("Refresh"), this);
    headingRow->addWidget(refresh, 0, Qt::AlignVCenter);
    connect(refresh, &QPushButton::clicked, this, &DashboardWidget::reload);
    root->addLayout(headingRow);

    grid = new QGridLayout;
    grid->setSpacing(12);
    values = {addCard(QStringLiteral("OPERATIONAL VEHICLES"), Page::Vehicles),
              addCard(QStringLiteral("ACTIVE CUSTOMERS"), Page::Customers),
              addCard(QStringLiteral("OPEN BOOKINGS"), Page::Reservations),
              addCard(QStringLiteral("ACTIVE RENTALS"), Page::Reservations),
              addCard(QStringLiteral("OPEN MAINTENANCE"), Page::Maintenance),
              addCard(QStringLiteral("UNSOLVED INCIDENTS"), Page::Incidents),
              addCard(QStringLiteral("RENTAL REVENUE (TND)"), Page::Reservations),
              addCard(QStringLiteral("MAINTENANCE COST (TND)"), Page::Maintenance)};
    root->addLayout(grid);

    auto *alertRow = new QHBoxLayout;
    summary = new QLabel(this);
    alertRow->addWidget(summary, 1);
    openButton = new QPushButton(QStringLiteral("Open record"), this);
    openButton->setObjectName(QStringLiteral("primaryButton"));
    alertRow->addWidget(openButton);
    root->addLayout(alertRow);
    model = new QStandardItemModel(this);
    table = readOnlyTable(model, this);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    root->addWidget(table, 1);
    connect(openButton, &QPushButton::clicked, this, &DashboardWidget::openSelected);
    connect(table, &QTableView::doubleClicked, this, &DashboardWidget::openSelected);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &current) { openButton->setEnabled(current.isValid()); });
    openButton->setEnabled(false);
}

QLabel *DashboardWidget::addCard(const QString &caption, Page page)
{
    // A flat button gives the card a mouse click and keyboard access.
    auto *card = new QPushButton(this);
    card->setObjectName(QStringLiteral("dashboardCard"));
    card->setCursor(Qt::PointingHandCursor);
    card->setAccessibleName(caption);
    card->setMinimumHeight(82);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 12, 16, 12);
    auto *label = new QLabel(caption, card);
    label->setObjectName(QStringLiteral("metricCaption"));
    auto *value = new QLabel(QStringLiteral("—"), card);
    value->setObjectName(QStringLiteral("metricValue"));
    for (QLabel *part : {label, value}) {
        part->setAttribute(Qt::WA_TransparentForMouseEvents);
        layout->addWidget(part);
    }
    cards.append(qMakePair(card, page));
    connect(card, &QPushButton::clicked, this, [this, page] { emit openRequested(page, 0); });
    return value;
}

void DashboardWidget::setSession(const UserSession &user)
{
    session = user;
    int position = 0;
    for (const auto &[card, page] : std::as_const(cards)) {
        grid->removeWidget(card);
        card->setVisible(session.canView(page));
        if (!session.canView(page)) continue;
        grid->addWidget(card, position / 4, position % 4);
        ++position;
    }
}

void DashboardWidget::setDatabaseConnected(bool connected, const QString &message)
{
    if (connected) { reload(); return; }
    alerts.clear();
    model->clear();
    openButton->setEnabled(false);
    for (QLabel *value : std::as_const(values)) value->setText(QStringLiteral("—"));
    setLabelState(summary, QStringLiteral("muted"), message.isEmpty() ? QStringLiteral("Connect to Oracle to load the dashboard.") : message);
}

void DashboardWidget::reload()
{
    if (!DatabaseConnection::isOpen()) { setDatabaseConnected(false); return; }
    DashboardFigures figures;
    QString error;
    if (!service.load(session, &figures, &alerts, &error)) {
        const bool lost = !DatabaseConnection::isAlive();
        setDatabaseConnected(false, error);
        if (lost) emit connectionLost();
        return;
    }
    const QStringList texts = {QStringLiteral("%1 of %2").arg(figures.operationalVehicles).arg(figures.vehicles), QString::number(figures.customers),
                               QString::number(figures.bookings), QString::number(figures.activeRentals), QString::number(figures.openWork),
                               QString::number(figures.unsolvedIncidents), QString::number(figures.revenue, 'f', 3), QString::number(figures.expenses, 'f', 3)};
    for (int i = 0; i < values.size(); ++i) values.at(i)->setText(texts.at(i));

    model->clear();
    model->setHorizontalHeaderLabels({QStringLiteral("Priority"), QStringLiteral("Alert"), QStringLiteral("Record"), QStringLiteral("Details")});
    int urgent = 0;
    for (const DashboardAlert &alert : std::as_const(alerts)) {
        urgent += alert.level == DashboardAlert::Now;
        const QString priority = alert.level == DashboardAlert::Now ? QStringLiteral("NOW") : alert.level == DashboardAlert::Soon ? QStringLiteral("SOON") : QStringLiteral("INFO");
        QList<QStandardItem *> row;
        for (const QString &value : {priority, alert.title, alert.record, alert.detail}) row.append(new QStandardItem(value));
        model->appendRow(row);
    }
    openButton->setEnabled(false);
    if (alerts.isEmpty()) setLabelState(summary, QStringLiteral("available"), QStringLiteral("Nothing needs attention."));
    else setLabelState(summary, urgent ? QStringLiteral("warning") : QStringLiteral("muted"), QStringLiteral("%1 %2, %3 urgent. Double-click one to open it.")
                           .arg(alerts.size()).arg(alerts.size() == 1 ? QStringLiteral("alert") : QStringLiteral("alerts")).arg(urgent));
}

void DashboardWidget::openSelected()
{
    const int row = table->currentIndex().row();
    if (row < 0 || row >= alerts.size()) return;
    const DashboardAlert alert = alerts.at(row); // the list is rebuilt when the page changes
    emit openRequested(alert.page, alert.recordId);
}
