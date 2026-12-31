# Islem Alaimi — Maintenance and Incidents

- Schedule work with its type, provider, planned dates, due mileage, expected cost, and notes.
- Refuse work that overlaps a reservation. Scheduled and running work blocks new bookings.
- Start work, then complete it with the finish date, mileage, final cost, and next service mileage. Scheduled work can be cancelled.
- Alert staff by date (overdue, or starting within 14 days) and by mileage (reached, or within 1000 km).
- Record incidents with date and time, category, severity, description, and estimate. Follow them: open, investigating, resolved, closed.
- Schedule a repair from an incident. The work and its link to the incident are saved together. If that repair is cancelled, a new one can be scheduled.
- An incident cannot be resolved while its linked repair is not finished. A resolved incident can be reopened; a closed one cannot change.
- Manage service providers: add, edit, deactivate, restore.
- Show the maintenance and incident history of a vehicle.
- Search by vehicle, work, or provider; filter by status and type or severity; sort every column.
- Report costs by period, vehicle, and status, export the report to PDF, and print it. Cancelled work is not counted.
- Completed work, cancelled work, and closed incidents stay in the history. Only the cost and notes of completed work can be corrected.

## Structure

| File | Role |
|---|---|
| `workwidget`, `incidentswidget`, `providerswidget` | The three screens; contain no SQL |
| `maintenancepage` | Work form and vehicle history shared by the screens |
| `formdialog` | Entry form that shows each error under its field |
| `maintenanceservice` | Input checks, date conflicts, and status rules |
| `maintenancerepository` | All SQL, with bound values |
| `reportdialog`, `maintenancereport` | Cost report on screen, in PDF, and on paper |

Scheduling locks the row of the vehicle before the check, exactly like the Reservations module, so a booking and a repair cannot take the same dates at the same moment.

End dates are exclusive: the vehicle can be booked again from the planned return date. Work finished on the day it started is stored with the next day as its end, because the schema requires the end to be after the start.

This module never changes a vehicle. Its condition and mileage are updated in the Vehicles module.
