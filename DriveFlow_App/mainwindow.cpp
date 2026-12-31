#include "mainwindow.h"
#include "accountswidget.h"
#include "connection.h"
#include "dashboardwidget.h"
#include "logindialog.h"
#include "modules/customers/customerswidget.h"
#include "modules/maintenance/incidentswidget.h"
#include "modules/maintenance/providerswidget.h"
#include "modules/maintenance/workwidget.h"
#include "modules/reservations/reservationswidget.h"
#include "modules/vehicles/vehicleswidget.h"

#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QVBoxLayout>
#include <type_traits>

namespace {
void restyle(QWidget *widget, const QString &name)
{
    widget->setObjectName(name);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

// Puts every filter of a page back to its first choice, so that a requested record is not hidden.
void resetFilters(QWidget *page)
{
    for (QLineEdit *input : page->findChildren<QLineEdit *>(QString(), Qt::FindDirectChildrenOnly)) { const QSignalBlocker blocker(input); input->clear(); }
    for (QComboBox *input : page->findChildren<QComboBox *>(QString(), Qt::FindDirectChildrenOnly)) { const QSignalBlocker blocker(input); input->setCurrentIndex(0); }
    for (QSpinBox *input : page->findChildren<QSpinBox *>(QString(), Qt::FindDirectChildrenOnly)) { const QSignalBlocker blocker(input); input->setValue(input->minimum()); }
}
}

template <class Widget>
void MainWindow::addPage(const QString &label, const QString &title)
{
    auto *widget = new Widget(stack);
    stack->addWidget(widget);
    connect(widget, &Widget::connectionLost, this, &MainWindow::handleConnectionLost);
    auto *button = new QToolButton(navigation->parentWidget());
    button->setText(label);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    button->setAutoRaise(true);
    button->setCursor(Qt::PointingHandCursor);
    const Page page = Page(pages.size());
    connect(button, &QToolButton::clicked, this, [this, page] { navigateTo(page); });
    navigation->addWidget(button);
    Entry entry{widget, button, title, [widget](bool connected, const QString &message) { widget->setDatabaseConnected(connected, message); }, {}, {}};
    if constexpr (!std::is_same_v<Widget, DashboardWidget> && !std::is_same_v<Widget, AccountsWidget>) {
        entry.showRecord = [widget](qint64 id) { widget->showRecord(id); };
        entry.setPermissions = [widget](bool edit, bool remove) { widget->setPermissions(edit, remove); };
    }
    pages.append(entry);
}

MainWindow::MainWindow(const UserSession &user, QWidget *parent) : QMainWindow(parent), session(user)
{
    setWindowTitle(QStringLiteral("DriveFlow | Car rental management"));
    resize(1380, 840);
    setMinimumSize(1240, 720);

    auto *root = new QWidget(this);
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(createSidebar());

    auto *workspace = new QWidget(root);
    auto *workspaceLayout = new QVBoxLayout(workspace);
    workspaceLayout->setContentsMargins(0, 0, 0, 0);
    workspaceLayout->setSpacing(0);
    auto *topbar = new QWidget(workspace);
    topbar->setObjectName(QStringLiteral("topbar"));
    auto *topLayout = new QHBoxLayout(topbar);
    topLayout->setContentsMargins(26, 10, 26, 10);
    sectionTitle = new QLabel(topbar);
    sectionTitle->setObjectName(QStringLiteral("topbarSection"));
    connectionBadge = new QLabel(topbar);
    topLayout->addWidget(sectionTitle);
    topLayout->addStretch();
    userBadge = new QLabel(topbar);
    userBadge->setObjectName(QStringLiteral("userBadge"));
    auto *passwordButton = new QPushButton(QStringLiteral("Change password"), topbar);
    auto *logOutButton = new QPushButton(QStringLiteral("Log out"), topbar);
    topLayout->addWidget(userBadge);
    for (QPushButton *button : {passwordButton, logOutButton}) {
        button->setObjectName(QStringLiteral("topbarButton"));
        topLayout->addWidget(button);
    }
    topLayout->addSpacing(8);
    topLayout->addWidget(connectionBadge);
    connect(passwordButton, &QPushButton::clicked, this, &MainWindow::changeOwnPassword);
    connect(logOutButton, &QPushButton::clicked, this, &MainWindow::logOut);
    workspaceLayout->addWidget(topbar);
    stack = new QStackedWidget(workspace);
    workspaceLayout->addWidget(stack, 1);
    layout->addWidget(workspace, 1);
    setCentralWidget(root);

    // Same order as the Page values.
    addPage<DashboardWidget>(QStringLiteral("▦   Dashboard"), QStringLiteral("OVERVIEW  /  DASHBOARD"));
    addPage<VehiclesWidget>(QStringLiteral("▣   Vehicles && Fleet"), QStringLiteral("FLEET OPERATIONS  /  VEHICLES"));
    addPage<CustomersWidget>(QStringLiteral("◉   Customers"), QStringLiteral("CUSTOMER OPERATIONS  /  CUSTOMERS"));
    addPage<ReservationsWidget>(QStringLiteral("▤   Reservations"), QStringLiteral("RENTAL OPERATIONS  /  RESERVATIONS"));
    addPage<WorkWidget>(QStringLiteral("⚙   Maintenance"), QStringLiteral("MAINTENANCE OPERATIONS  /  MAINTENANCE"));
    addPage<IncidentsWidget>(QStringLiteral("◆   Incidents"), QStringLiteral("MAINTENANCE OPERATIONS  /  INCIDENTS"));
    addPage<ProvidersWidget>(QStringLiteral("⌂   Service Providers"), QStringLiteral("MAINTENANCE OPERATIONS  /  SERVICE PROVIDERS"));
    addPage<AccountsWidget>(QStringLiteral("⚿   Users && Roles"), QStringLiteral("ADMINISTRATION  /  USERS AND ROLES"));
    connect(static_cast<DashboardWidget *>(pages.first().widget), &DashboardWidget::openRequested, this, &MainWindow::navigateTo);

    updateConnectionUi(true);
    applyPermissions();
    navigateTo(Page::Dashboard);
}

QWidget *MainWindow::createSidebar()
{
    auto *sidebar = new QWidget(this);
    sidebar->setObjectName(QStringLiteral("sidebar"));
    sidebar->setFixedWidth(252);
    auto *layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(16, 25, 16, 18);
    layout->setSpacing(8);
    auto *brandRow = new QHBoxLayout;
    auto *mark = new QLabel(sidebar);
    mark->setFixedSize(46, 46);
    mark->setPixmap(QIcon(QStringLiteral(":/icons/driveflow.png")).pixmap(QSize(46, 46), devicePixelRatioF()));
    auto *names = new QVBoxLayout;
    auto *brand = new QLabel(QStringLiteral("DriveFlow"), sidebar);
    brand->setObjectName(QStringLiteral("sidebarBrand"));
    auto *subtitle = new QLabel(QStringLiteral("Fleet management"), sidebar);
    subtitle->setObjectName(QStringLiteral("sidebarSubtitle"));
    names->addWidget(brand);
    names->addWidget(subtitle);
    brandRow->addWidget(mark);
    brandRow->addSpacing(10);
    brandRow->addLayout(names);
    brandRow->addStretch();
    layout->addLayout(brandRow);
    layout->addSpacing(18);
    auto *section = new QLabel(QStringLiteral("MODULES"), sidebar);
    section->setObjectName(QStringLiteral("sidebarSection"));
    layout->addWidget(section);
    auto *items = new QWidget(sidebar);
    items->setObjectName(QStringLiteral("navigation"));
    navigation = new QVBoxLayout(items);
    navigation->setContentsMargins(0, 0, 0, 0);
    navigation->setSpacing(6);
    layout->addWidget(items);
    layout->addStretch(1);
    auto *rule = new QFrame(sidebar);
    rule->setObjectName(QStringLiteral("sidebarRule"));
    rule->setFrameShape(QFrame::HLine);
    layout->addWidget(rule);
    sidebarConnection = new QLabel(sidebar);
    layout->addWidget(sidebarConnection);
    auto *settings = new QPushButton(QStringLiteral("⛁   Database settings"), sidebar);
    connectionButton = new QPushButton(sidebar);
    for (QPushButton *button : {settings, connectionButton}) {
        button->setObjectName(QStringLiteral("connectionButton"));
        layout->addWidget(button);
    }
    connect(settings, &QPushButton::clicked, this, &MainWindow::showDatabaseSettings);
    connect(connectionButton, &QPushButton::clicked, this, &MainWindow::toggleDatabaseConnection);
    return sidebar;
}

void MainWindow::navigateTo(Page page, qint64 recordId)
{
    // Role changes made by an administrator apply from the next page the user opens.
    if (databaseConnected && DatabaseConnection::isOpen() && !refreshSession()) return;
    if (!session.canView(page)) { page = Page::Dashboard; recordId = 0; }
    const int index = int(page);
    for (int i = 0; i < pages.size(); ++i) restyle(pages.at(i).button, i == index ? QStringLiteral("navActive") : QStringLiteral("navItem"));
    const Entry entry = pages.at(index);
    sectionTitle->setText(entry.title);
    stack->setCurrentIndex(index);
    if (!databaseConnected) return;
    if (!DatabaseConnection::isOpen()) { handleConnectionLost(); return; }
    if (recordId && entry.showRecord) {
        resetFilters(entry.widget);
        entry.showRecord(recordId);
    } else {
        entry.setConnected(true, QString()); // the other pages may have changed these records
    }
}

void MainWindow::setPagesConnected(bool connected, const QString &message)
{
    for (const Entry &entry : std::as_const(pages)) entry.setConnected(connected, message);
}

void MainWindow::updateConnectionUi(bool connected, const QString &message)
{
    databaseConnected = connected;
    stack->setEnabled(connected); // offline, only the sidebar can be used
    connectionBadge->setText(connected ? QStringLiteral("ORACLE · ") + DatabaseConnection::userName() : QStringLiteral("DATABASE OFFLINE"));
    connectionBadge->setToolTip(message);
    restyle(connectionBadge, connected ? QStringLiteral("connectionOk") : QStringLiteral("connectionOff"));
    sidebarConnection->setText(connected ? QStringLiteral("●  Oracle connected") : QStringLiteral("●  Oracle disconnected"));
    restyle(sidebarConnection, connected ? QStringLiteral("sidebarConnected") : QStringLiteral("sidebarDisconnected"));
    connectionButton->setText(connected ? QStringLiteral("↪   Déconnecter Oracle") : QStringLiteral("↻   Connecter Oracle"));
    connectionButton->setToolTip(message);
}

void MainWindow::handleConnectionLost()
{
    if (!databaseConnected) return; // several pages can report the same failure
    const QString message = QStringLiteral("The connection to Oracle was lost. Unsaved changes were not stored. Check that Oracle is running, then reconnect from the sidebar.");
    updateConnectionUi(false, message);
    setPagesConnected(false, message);
    DatabaseConnection::close();
    QMessageBox::warning(this, QStringLiteral("Database"), message);
}

void MainWindow::toggleDatabaseConnection()
{
    if (databaseConnected) {
        const QString message = QStringLiteral("Disconnected by user.");
        updateConnectionUi(false, message);
        setPagesConnected(false, message);
        DatabaseConnection::close();
        return;
    }
    QString error;
    if (!DatabaseConnection::open(&error)) {
        updateConnectionUi(false, error);
        QMessageBox::warning(this, QStringLiteral("Database connection failed"), error);
        return;
    }
    updateConnectionUi(true);
    navigateTo(Page(stack->currentIndex())); // the other pages load when they are opened
}

bool MainWindow::refreshSession()
{
    bool ended = false;
    QString error;
    if (!accounts.refresh(&session, &ended, &error)) {
        if (!DatabaseConnection::isAlive()) handleConnectionLost();
        else QMessageBox::warning(this, QStringLiteral("Your account"), error);
        return false;
    }
    if (ended) {
        QMessageBox::information(this, QStringLiteral("Your account"), QStringLiteral("An administrator deactivated your account. You are signed out."));
        logOut();
        return false;
    }
    applyPermissions();
    return true;
}

void MainWindow::applyPermissions()
{
    userBadge->setText(session.fullName + QStringLiteral("  ·  ") + session.roleName);
    for (int i = 0; i < pages.size(); ++i) {
        const Page page = Page(i);
        pages.at(i).button->setVisible(session.canView(page));
        if (pages.at(i).setPermissions) pages.at(i).setPermissions(session.canEdit(page), session.canRemove(page));
    }
    static_cast<DashboardWidget *>(pages.at(int(Page::Dashboard)).widget)->setSession(session);
    static_cast<IncidentsWidget *>(pages.at(int(Page::Incidents)).widget)->setRepairAllowed(session.canEdit(Page::Maintenance));
    static_cast<AccountsWidget *>(pages.at(int(Page::Accounts)).widget)->setAdministrator(session.administrator ? session.userId : 0);
}

void MainWindow::logOut()
{
    signedOut = true;
    close();
}

void MainWindow::changeOwnPassword()
{
    if (!databaseConnected) { QMessageBox::information(this, QStringLiteral("Change password"), QStringLiteral("Connect to Oracle first.")); return; }
    if (changePassword(session, false, this)) QMessageBox::information(this, QStringLiteral("Change password"), QStringLiteral("Your password was changed."));
    else if (!DatabaseConnection::isAlive()) handleConnectionLost();
}

void MainWindow::showDatabaseSettings()
{
    const QString user = qEnvironmentVariable("DRIVEFLOW_DB_USERNAME");
    QMessageBox::information(this, QStringLiteral("Database settings"),
        QStringLiteral("Status: %1\nUser: %2\nDatabase: %3\nQt driver: %4\nODBC driver: %5\n\nThese settings come from the .env file of the project. To change them or the password, edit that file and restart the app.")
            .arg(databaseConnected ? QStringLiteral("connected") : QStringLiteral("not connected"), user.isEmpty() ? QStringLiteral("not set") : user,
                 qEnvironmentVariable("DRIVEFLOW_DB_DATABASE", "XE"), qEnvironmentVariable("DRIVEFLOW_DB_DRIVER", "QODBC"), qEnvironmentVariable("DRIVEFLOW_DB_ODBC_DRIVER", "Oracle in XE")));
}
