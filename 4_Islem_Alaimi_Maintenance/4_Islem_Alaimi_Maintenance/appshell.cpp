#include "appshell.h"
#include "connection.h"
#include "modules/maintenance/incidentswidget.h"
#include "modules/maintenance/providerswidget.h"
#include "modules/maintenance/workwidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace {
QToolButton *moduleItem(const QString &text, bool active, QWidget *parent)
{
    auto *item = new QToolButton(parent);
    item->setText(text);
    item->setToolButtonStyle(Qt::ToolButtonTextOnly);
    item->setAutoRaise(true);
    item->setCursor(active ? Qt::PointingHandCursor : Qt::ArrowCursor);
    item->setObjectName(active ? QStringLiteral("navActive") : QStringLiteral("navDisabled"));
    item->setEnabled(active);
    if (!active) item->setToolTip(QStringLiteral("This module is listed for the full DriveFlow project and is not available in this individual module."));
    return item;
}
}

AppShell::AppShell(bool connected, const QString &message, QWidget *parent) : QMainWindow(parent), databaseConnected(connected)
{
    setWindowTitle(QStringLiteral("DriveFlow | Islem Alaimi — Maintenance"));
    resize(1380, 840);
    setMinimumSize(1240, 720);

    auto *root = new QWidget(this);
    auto *rootLayout = new QHBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *sidebar = new QWidget(root);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(252);
    auto *sidebarLayout = new QVBoxLayout(sidebar);
    sidebarLayout->setContentsMargins(16, 25, 16, 18);
    sidebarLayout->setSpacing(8);

    auto *brandRow = new QHBoxLayout;
    auto *brandMark = new QLabel(QStringLiteral("DF"), sidebar);
    brandMark->setObjectName(QStringLiteral("brandMark"));
    brandMark->setAlignment(Qt::AlignCenter);
    auto *brandText = new QVBoxLayout;
    auto *brand = new QLabel(QStringLiteral("DriveFlow"), sidebar);
    brand->setObjectName(QStringLiteral("sidebarBrand"));
    auto *brandSub = new QLabel(QStringLiteral("Fleet management"), sidebar);
    brandSub->setObjectName(QStringLiteral("sidebarSubtitle"));
    brandText->addWidget(brand);
    brandText->addWidget(brandSub);
    brandRow->addWidget(brandMark);
    brandRow->addSpacing(10);
    brandRow->addLayout(brandText);
    brandRow->addStretch();
    sidebarLayout->addLayout(brandRow);
    sidebarLayout->addSpacing(26);

    auto *section = new QLabel(QStringLiteral("MODULES"), sidebar);
    section->setObjectName(QStringLiteral("sidebarSection"));
    sidebarLayout->addWidget(section);
    sidebarLayout->addWidget(moduleItem(QStringLiteral("▣   Vehicles && Fleet"), false, sidebar));
    sidebarLayout->addWidget(moduleItem(QStringLiteral("◉   Customers"), false, sidebar));
    sidebarLayout->addWidget(moduleItem(QStringLiteral("▤   Reservations"), false, sidebar));
    for (const QString &name : {QStringLiteral("⚙   Maintenance"), QStringLiteral("◆   Incidents"), QStringLiteral("⌂   Service Providers")}) {
        auto *item = moduleItem(name, true, sidebar);
        connect(item, &QToolButton::clicked, this, [this, index = navigation.size()] { showPage(int(index)); });
        navigation.append(item);
        sidebarLayout->addWidget(item);
    }
    sidebarLayout->addStretch(1);

    auto *sidebarRule = new QFrame(sidebar);
    sidebarRule->setObjectName(QStringLiteral("sidebarRule"));
    sidebarRule->setFrameShape(QFrame::HLine);
    sidebarLayout->addWidget(sidebarRule);
    sidebarConnectionLabel = new QLabel(sidebar);
    sidebarConnectionLabel->setObjectName(QStringLiteral("sidebarConnection"));
    sidebarLayout->addWidget(sidebarConnectionLabel);
    connectionButton = new QPushButton(sidebar);
    connectionButton->setObjectName(QStringLiteral("connectionButton"));
    sidebarLayout->addWidget(connectionButton);
    connect(connectionButton, &QPushButton::clicked, this, &AppShell::toggleDatabaseConnection);

    auto *workspace = new QWidget(root);
    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(0);

    auto *topbar = new QWidget(workspace);
    topbar->setObjectName(QStringLiteral("topbar"));
    auto *topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(26, 14, 26, 14);
    pageTitle = new QLabel(topbar);
    pageTitle->setObjectName(QStringLiteral("topbarSection"));
    connectionBadge = new QLabel(topbar);
    topLayout->addWidget(pageTitle);
    topLayout->addStretch();
    topLayout->addWidget(connectionBadge);
    workspaceLayout->addWidget(topbar);

    stack = new QStackedWidget(workspace);
    pages = {new WorkWidget(stack), new IncidentsWidget(stack), new ProvidersWidget(stack)};
    for (RecordPage *page : std::as_const(pages)) {
        stack->addWidget(page);
        connect(page, &RecordPage::connectionLost, this, &AppShell::handleConnectionLost);
    }
    workspaceLayout->addWidget(stack, 1);
    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(workspace, 1);
    setCentralWidget(root);

    updateConnectionUi(connected, message);
    showPage(0);
    if (connected) {
        QTimer::singleShot(250, this, [] {
            QMessageBox::information(nullptr, QStringLiteral("Database"), QStringLiteral("Connexion à Oracle réussie."));
        });
    }
}

void AppShell::showPage(int index)
{
    static const QStringList titles = {QStringLiteral("MAINTENANCE"), QStringLiteral("INCIDENTS"), QStringLiteral("SERVICE PROVIDERS")};
    pageTitle->setText(QStringLiteral("MAINTENANCE OPERATIONS  /  ") + titles.at(index));
    for (int i = 0; i < navigation.size(); ++i) {
        navigation.at(i)->setObjectName(i == index ? QStringLiteral("navActive") : QStringLiteral("navItem"));
        navigation.at(i)->style()->unpolish(navigation.at(i));
        navigation.at(i)->style()->polish(navigation.at(i));
    }
    stack->setCurrentIndex(index);
    if (databaseConnected) pages.at(index)->setDatabaseConnected(true); // the other pages may have changed these records
}

void AppShell::setPagesConnected(bool connected, const QString &message)
{
    for (RecordPage *page : std::as_const(pages)) page->setDatabaseConnected(connected, message);
}

void AppShell::updateConnectionUi(bool connected, const QString &message)
{
    databaseConnected = connected;
    connectionBadge->setObjectName(connected ? QStringLiteral("connectionOk") : QStringLiteral("connectionOff"));
    connectionBadge->setText(connected ? QStringLiteral("ORACLE · ") + DatabaseConnection::userName() : QStringLiteral("DATABASE OFFLINE"));
    connectionBadge->setToolTip(message);
    connectionBadge->style()->unpolish(connectionBadge);
    connectionBadge->style()->polish(connectionBadge);

    sidebarConnectionLabel->setObjectName(connected ? QStringLiteral("sidebarConnected") : QStringLiteral("sidebarDisconnected"));
    sidebarConnectionLabel->setText(connected ? QStringLiteral("●  Oracle connected") : QStringLiteral("●  Oracle disconnected"));
    sidebarConnectionLabel->style()->unpolish(sidebarConnectionLabel);
    sidebarConnectionLabel->style()->polish(sidebarConnectionLabel);
    connectionButton->setText(connected ? QStringLiteral("↪   Se déconnecter") : QStringLiteral("↻   Connecter Oracle"));
    connectionButton->setToolTip(message);
}

void AppShell::handleConnectionLost()
{
    const QString message = QStringLiteral("The connection to Oracle was lost. Unsaved changes were not stored. Check that Oracle is running, then reconnect from the sidebar.");
    setPagesConnected(false, message);
    DatabaseConnection::close();
    updateConnectionUi(false, message);
    QMessageBox::warning(this, QStringLiteral("Database"), message);
}

void AppShell::toggleDatabaseConnection()
{
    if (databaseConnected) {
        setPagesConnected(false, QStringLiteral("Disconnected by user."));
        DatabaseConnection::close();
        updateConnectionUi(false, QStringLiteral("Disconnected by user."));
        return;
    }

    QString error;
    if (!DatabaseConnection::open(&error)) {
        updateConnectionUi(false, error);
        QMessageBox::warning(this, QStringLiteral("Database connection failed"), error);
        return;
    }
    updateConnectionUi(true);
    setPagesConnected(true);
}
