#pragma once

#include "accountservice.h"
#include "dashboardservice.h"

#include <QList>
#include <QMainWindow>
#include <functional>

class QLabel;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QVBoxLayout;

// The integrated application: one window, one Oracle connection, and the pages of the four modules.
class MainWindow final : public QMainWindow
{
    Q_OBJECT
public:
    // The user has signed in, so the database is connected.
    explicit MainWindow(const UserSession &session, QWidget *parent = nullptr);
    // True when the window closed because the user signed out.
    bool loggedOut() const { return signedOut; }
    // recordId selects one record on the page. 0 only opens the page.
    void navigateTo(Page page, qint64 recordId = 0);

private:
    struct Entry
    {
        QWidget *widget;
        QToolButton *button;
        QString title;
        std::function<void(bool, const QString &)> setConnected;
        std::function<void(qint64)> showRecord;
        std::function<void(bool, bool)> setPermissions;
    };
    template <class Widget> void addPage(const QString &label, const QString &title);
    QWidget *createSidebar();
    void setPagesConnected(bool connected, const QString &message = QString());
    void updateConnectionUi(bool connected, const QString &message = QString());
    void toggleDatabaseConnection();
    void handleConnectionLost();
    bool refreshSession(); // false when the user was signed out or the connection was lost
    void applyPermissions();
    void logOut();
    void changeOwnPassword();
    void showDatabaseSettings();

    AccountService accounts;
    UserSession session;
    bool signedOut = false;
    QList<Entry> pages; // same order as the Page values
    QStackedWidget *stack = nullptr;
    QVBoxLayout *navigation = nullptr;
    QLabel *sectionTitle = nullptr;
    QLabel *userBadge = nullptr;
    QLabel *connectionBadge = nullptr;
    QLabel *sidebarConnection = nullptr;
    QPushButton *connectionButton = nullptr;
    bool databaseConnected = false;
};
