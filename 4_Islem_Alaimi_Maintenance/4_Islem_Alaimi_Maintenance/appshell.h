#pragma once

#include <QList>
#include <QMainWindow>
#include <QString>

class QLabel;
class QPushButton;
class QStackedWidget;
class QToolButton;
class RecordPage;

class AppShell final : public QMainWindow
{
    Q_OBJECT
public:
    explicit AppShell(bool connected, const QString &message, QWidget *parent = nullptr);
private:
    void toggleDatabaseConnection();
    void handleConnectionLost();
    void showPage(int index);
    void setPagesConnected(bool connected, const QString &message = QString());
    void updateConnectionUi(bool connected, const QString &message = QString());
    QLabel *connectionBadge = nullptr;
    QLabel *sidebarConnectionLabel = nullptr;
    QPushButton *connectionButton = nullptr;
    QLabel *pageTitle = nullptr;
    QStackedWidget *stack = nullptr;
    QList<QToolButton *> navigation;
    QList<RecordPage *> pages;
    bool databaseConnected = false;
};
