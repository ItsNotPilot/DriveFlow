#include "appshell.h"
#include "connection.h"
#include "modules/reservations/reservationswidget.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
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
    setWindowTitle(QStringLiteral("DriveFlow | Mawada Numany — Reservations"));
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
    sidebarLayout->addWidget(moduleItem(QStringLiteral("▤   Reservations"), true, sidebar));
    sidebarLayout->addWidget(moduleItem(QStringLiteral("⚙   Maintenance"), false, sidebar));
    sidebarLayout->addWidget(moduleItem(QStringLiteral("◆   Incidents"), false, sidebar));
    sidebarLayout->addWidget(moduleItem(QStringLiteral("⌂   Service Providers"), false, sidebar));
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
    auto *module = new QLabel(QStringLiteral("RENTAL OPERATIONS  /  RESERVATIONS"), topbar);
    module->setObjectName(QStringLiteral("topbarSection"));
    connectionBadge = new QLabel(topbar);
    topLayout->addWidget(module);
    topLayout->addStretch();
    topLayout->addWidget(connectionBadge);
    workspaceLayout->addWidget(topbar);

    reservationsWidget = new ReservationsWidget(workspace);
    workspaceLayout->addWidget(reservationsWidget, 1);
    connect(reservationsWidget, &ReservationsWidget::connectionLost, this, &AppShell::handleConnectionLost);
    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(workspace, 1);
    setCentralWidget(root);

    updateConnectionUi(connected, message);
    if (connected) {
        QTimer::singleShot(250, this, [] {
            QMessageBox::information(nullptr, QStringLiteral("Database"), QStringLiteral("Connexion à Oracle réussie."));
        });
    }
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
    reservationsWidget->setDatabaseConnected(false, message);
    DatabaseConnection::close();
    updateConnectionUi(false, message);
    QMessageBox::warning(this, QStringLiteral("Database"), message);
}

void AppShell::toggleDatabaseConnection()
{
    if (databaseConnected) {
        reservationsWidget->setDatabaseConnected(false, QStringLiteral("Disconnected by user."));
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
    reservationsWidget->setDatabaseConnected(true);
}
