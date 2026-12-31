#pragma once

#include <QList>
#include <QMap>
#include <QString>

// Pages of the application, in the order of the sidebar.
enum class Page { Dashboard, Vehicles, Customers, Reservations, Maintenance, Incidents, Providers, Accounts };

// Each level includes the one before it.
enum class Permission { None, View, Edit, Full };

// A module that a role can be given, with its name in the app_role_permission table.
struct ModuleName
{
    Page page;
    QString key;
    QString label;
};
inline const QList<ModuleName> &modulesWithPermissions()
{
    static const QList<ModuleName> modules = {
        {Page::Vehicles, QStringLiteral("VEHICLES"), QStringLiteral("Vehicles")},
        {Page::Customers, QStringLiteral("CUSTOMERS"), QStringLiteral("Customers")},
        {Page::Reservations, QStringLiteral("RESERVATIONS"), QStringLiteral("Reservations")},
        {Page::Maintenance, QStringLiteral("MAINTENANCE"), QStringLiteral("Maintenance")},
        {Page::Incidents, QStringLiteral("INCIDENTS"), QStringLiteral("Incidents")},
        {Page::Providers, QStringLiteral("PROVIDERS"), QStringLiteral("Service providers")}};
    return modules;
}

// The signed-in user and what their role allows.
struct UserSession
{
    qint64 userId = 0;
    QString username;
    QString fullName;
    QString roleName;
    bool administrator = false;
    bool mustChangePassword = false;
    QMap<Page, Permission> permissions;

    Permission on(Page page) const
    {
        if (administrator || page == Page::Dashboard) return Permission::Full;
        return permissions.value(page, Permission::None); // the Accounts page is never in the map
    }
    bool canView(Page page) const { return on(page) >= Permission::View; }
    bool canEdit(Page page) const { return on(page) >= Permission::Edit; }
    bool canRemove(Page page) const { return on(page) >= Permission::Full; }
};
