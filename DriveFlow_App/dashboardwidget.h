#pragma once

#include "dashboardservice.h"

#include <QWidget>

class QGridLayout;
class QLabel;
class QPushButton;
class QStandardItemModel;
class QTableView;

// Start page: key figures of the four modules and the records that need attention.
class DashboardWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardWidget(QWidget *parent = nullptr);
    // Shows only the cards and alerts of the modules this user may view.
    void setSession(const UserSession &session);
    void setDatabaseConnected(bool connected, const QString &message = QString());

signals:
    void connectionLost();
    void openRequested(Page page, qint64 recordId);

private:
    QLabel *addCard(const QString &caption, Page page);
    void reload();
    void openSelected();

    DashboardService service;
    UserSession session;
    QGridLayout *grid = nullptr;
    QList<QPair<QPushButton *, Page>> cards;
    QList<DashboardAlert> alerts;
    QStandardItemModel *model = nullptr;
    QTableView *table = nullptr;
    QPushButton *openButton = nullptr;
    QLabel *summary = nullptr;
    QList<QLabel *> values;
};
