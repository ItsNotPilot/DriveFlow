#pragma once

#include <QMainWindow>
#include <QString>

class QLabel;
class QPushButton;
class ReservationsWidget;

class AppShell final : public QMainWindow
{
    Q_OBJECT
public:
    explicit AppShell(bool connected, const QString &message, QWidget *parent = nullptr);
private:
    void toggleDatabaseConnection();
    void handleConnectionLost();
    void updateConnectionUi(bool connected, const QString &message = QString());
    QLabel *connectionBadge = nullptr;
    QLabel *sidebarConnectionLabel = nullptr;
    QPushButton *connectionButton = nullptr;
    ReservationsWidget *reservationsWidget = nullptr;
    bool databaseConnected = false;
};
