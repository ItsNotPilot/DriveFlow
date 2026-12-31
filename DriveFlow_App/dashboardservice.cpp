#include "dashboardservice.h"
#include "modules/customers/customerrepository.h"
#include "modules/maintenance/maintenancerepository.h"
#include "modules/reservations/reservationrepository.h"
#include "modules/shared/recordpage.h"
#include "modules/vehicles/vehiclerepository.h"

#include <algorithm>

bool DashboardService::load(const UserSession &session, DashboardFigures *figures, QList<DashboardAlert> *alerts, QString *error) const
{
    const VehicleRepository vehicles;
    const CustomerRepository customers;
    const ReservationRepository reservations;
    const MaintenanceRepository maintenance;

    int inService = 0, expiring = 0, expired = 0;
    ReservationSummary rentals;
    WorkSummary work;
    IncidentSummary incidents;
    if ((session.canView(Page::Vehicles) && !vehicles.summary(&figures->vehicles, &figures->operationalVehicles, &inService, error))
        || (session.canView(Page::Customers) && !customers.summary(&figures->customers, &expiring, &expired, error))
        || (session.canView(Page::Reservations) && !reservations.summary(&rentals, error))
        || (session.canView(Page::Maintenance) && !maintenance.workSummary(&work, error))
        || (session.canView(Page::Incidents) && !maintenance.incidentSummary(&incidents, error))) return false;
    figures->bookings = rentals.pending + rentals.confirmed;
    figures->activeRentals = rentals.active;
    figures->revenue = rentals.revenue;
    figures->openWork = work.scheduled + work.inProgress;
    figures->expenses = work.completedCost;
    figures->unsolvedIncidents = incidents.open + incidents.investigating;

    alerts->clear();
    const auto text = [](const QSqlQueryModel &model, int row, int column) { return model.index(row, column).data().toString(); };

    QSqlQueryModel lateRentals;
    ReservationFilters late;
    late.status = QStringLiteral("LATE");
    if (session.canView(Page::Reservations) && !reservations.findReservations(&lateRentals, late, error)) return false;
    fetchEverything(&lateRentals);
    for (int row = 0; row < lateRentals.rowCount(); ++row) {
        const bool out = text(lateRentals, row, 2) == QStringLiteral("ACTIVE");
        alerts->append({DashboardAlert::Now, Page::Reservations, lateRentals.index(row, 0).data().toLongLong(),
                        out ? QStringLiteral("Vehicle not returned") : QStringLiteral("Rental not started"), text(lateRentals, row, 1),
                        (out ? QStringLiteral("%1 was due back on %2") : QStringLiteral("%1 was planned to start on %2")).arg(text(lateRentals, row, 5), text(lateRentals, row, out ? 8 : 7))});
    }

    QSqlQueryModel dueWork;
    WorkFilters due;
    due.status = QStringLiteral("ALERT");
    if (session.canView(Page::Maintenance) && !maintenance.findWork(&dueWork, due, error)) return false;
    fetchEverything(&dueWork);
    for (int row = 0; row < dueWork.rowCount(); ++row) {
        const QString reason = text(dueWork, row, 4); // for example "START OVERDUE" or "MILEAGE UPCOMING"
        const bool overdue = reason.endsWith(QStringLiteral("OVERDUE"));
        const bool mileage = reason.startsWith(QStringLiteral("MILEAGE")) || reason.startsWith(QStringLiteral("SERVICE"));
        const bool finish = reason.startsWith(QStringLiteral("FINISH"));
        alerts->append({overdue ? DashboardAlert::Now : DashboardAlert::Soon, Page::Maintenance, dueWork.index(row, 0).data().toLongLong(),
                        overdue ? QStringLiteral("Maintenance overdue") : QStringLiteral("Maintenance due soon"), text(dueWork, row, 2),
                        mileage ? QStringLiteral("%1: due at %2 km").arg(text(dueWork, row, 6), text(dueWork, row, 13))
                                : (finish ? QStringLiteral("%1: planned to end on %2") : QStringLiteral("%1: planned for %2")).arg(text(dueWork, row, 6), text(dueWork, row, finish ? 8 : 7))});
    }

    for (const QString &status : {QStringLiteral("EXPIRED"), QStringLiteral("EXPIRING SOON")}) {
        if (!session.canView(Page::Customers)) break;
        QSqlQueryModel licences;
        CustomerFilters filter;
        filter.licenceStatus = status;
        filter.activity = QStringLiteral("Y");
        if (!customers.findCustomers(&licences, filter, error)) return false;
        fetchEverything(&licences);
        const bool over = status == QStringLiteral("EXPIRED");
        for (int row = 0; row < licences.rowCount(); ++row)
            alerts->append({over ? DashboardAlert::Now : DashboardAlert::Soon, Page::Customers, licences.index(row, 0).data().toLongLong(),
                            over ? QStringLiteral("Licence expired") : QStringLiteral("Licence expires soon"),
                            text(licences, row, 1) + ' ' + text(licences, row, 2), QStringLiteral("Expiry date: %1").arg(text(licences, row, 7))});
    }

    QSqlQueryModel fleet;
    VehicleFilters activeFleet;
    activeFleet.activity = QStringLiteral("Y");
    if (session.canView(Page::Vehicles) && !vehicles.load(&fleet, activeFleet, error)) return false;
    fetchEverything(&fleet);
    for (int row = 0; row < fleet.rowCount(); ++row) {
        const QString condition = text(fleet, row, 11);
        if (condition == QStringLiteral("OPERATIONAL")) continue;
        alerts->append({DashboardAlert::Information, Page::Vehicles, fleet.index(row, 0).data().toLongLong(),
                        condition == QStringLiteral("OUT_OF_SERVICE") ? QStringLiteral("Vehicle out of service") : QStringLiteral("Vehicle under maintenance"),
                        text(fleet, row, 1), text(fleet, row, 2) + ' ' + text(fleet, row, 3)});
    }
    std::stable_sort(alerts->begin(), alerts->end(), [](const DashboardAlert &a, const DashboardAlert &b) { return a.level < b.level; });
    return true;
}
