#pragma once

#include "session.h"

#include <QList>
#include <QString>

struct DashboardFigures
{
    int vehicles = 0;
    int operationalVehicles = 0;
    int customers = 0;
    int bookings = 0;          // pending and confirmed
    int activeRentals = 0;
    int openWork = 0;          // scheduled and in progress
    int unsolvedIncidents = 0;
    double revenue = 0;        // completed contracts
    double expenses = 0;       // completed maintenance
};

struct DashboardAlert
{
    enum Level { Now, Soon, Information };
    Level level = Information;
    Page page = Page::Dashboard;
    qint64 recordId = 0;
    QString title;
    QString record;
    QString detail;
};

// Collects the figures of the four modules through their own repositories,
// so the dashboard always shows the same numbers as the module pages.
class DashboardService final
{
public:
    // Reads only the modules that the user may view.
    bool load(const UserSession &session, DashboardFigures *figures, QList<DashboardAlert> *alerts, QString *error) const;
};
