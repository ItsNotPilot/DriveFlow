# DriveFlow — the complete application

- One window with a dashboard, Vehicles, Customers, Reservations, Maintenance, Incidents, and Service Providers.
- One Oracle connection for all pages. If it drops, every page goes offline and the sidebar offers to reconnect.
- Each page reloads when it is opened, so a change made in one module is visible in the others at once.
- The dashboard shows vehicles, customers, bookings, active rentals, open maintenance, unsolved incidents, rental revenue, and maintenance cost. Click a card to open its module.
- The alert list shows late rentals, overdue and upcoming maintenance, expired and expiring licences, and vehicles that are not operational. Double-click an alert to open its record.
- **Database settings** shows the current connection without the password.

## Users, roles, and permissions

- The app starts with a sign-in window. If no active administrator exists, it asks you to create one.
- An administrator opens **Users & Roles** to add users, give each one a role, reset a password, or deactivate an account.
- Each role has one permission level for each module:

| Level | What the user can do |
|---|---|
| No access | The module, its dashboard cards, and its alerts are hidden |
| View | Read, export, and print |
| View and edit | Also add, change, and move records to their next step |
| Full | Also archive, restore, delete, and cancel |

- Five roles are ready to use: Administrator, Manager, Rental agent, Workshop, and Viewer. The administrator can change them or add others. Only the Administrator role is fixed.
- **Schedule repair** on an incident needs edit permission for both Incidents and Maintenance.
- A vehicle's history also shows its rentals, repairs, and incidents to users who can only view vehicles.
- A changed role applies when the user opens the next page. A deactivated user is signed out at the same moment.
- An administrator cannot deactivate their own account or change their own role, so one administrator always remains.
- Five wrong passwords lock an account for 5 minutes.
- Oracle stores a salted PBKDF2-SHA256 hash, never the password itself. A password set by an administrator must be changed at the next sign-in.

These permissions apply inside this app. The four separate programs have no sign-in, and anyone with the Oracle password can still change the tables in SQL Developer.

**Lost administrator password:** if there is no other administrator, delete that account in SQL Developer, then start the app. It asks for a new administrator, and the other users are kept.

```sql
DELETE FROM app_user WHERE username = 'your.admin.username';
COMMIT;
```

## Structure

| File | Role |
|---|---|
| `main` | Sign-in, then the main window, again after each sign-out |
| `session.h` | The signed-in user and the permission levels |
| `logindialog` | Sign-in window, first administrator, password change |
| `accountswidget` | Users & Roles page |
| `accountservice` | Rules: passwords, locking, who may change what |
| `accountrepository` | SQL of the `APP_USER`, `APP_ROLE`, and `APP_ROLE_PERMISSION` tables |
| `mainwindow` | Sidebar, page navigation, connection state, applies the permissions |
| `dashboardwidget` | Dashboard screen |
| `dashboardservice` | Collects the figures and alerts from the four module repositories; contains no SQL |
| `connection` | The Oracle connection used by every module |

This folder holds the whole project and needs no other folder:

| Folder | Content |
|---|---|
| `modules/vehicles` | Ibrahim Trad |
| `modules/customers` | Albraa Berguiga |
| `modules/reservations` | Mawada Numany |
| `modules/maintenance` | Islem Alaimi |
| `modules/shared` | QR card, record list page, and PDF page used by several modules |
| `sql` | Oracle tables, sample data, and user accounts |
| `resources` | Stylesheet |

## Demonstration

1. Add a customer with a valid licence, then find an operational vehicle.
2. Create a booking in Reservations and show the availability, days, and total.
3. Confirm it, export the contract PDF, and show the QR code.
4. Start and complete the rental. The dashboard revenue increases.
5. Report an incident and use **Schedule repair**.
6. Try to book the same vehicle during the repair: the app refuses and explains why.
7. Return to the dashboard and open the vehicle's history.
8. In Users & Roles, add a user with the Viewer role. Log out and sign in as that user: the add, edit, and delete buttons are gone.
