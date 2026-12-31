<img src="DriveFlow_App/resources/icons/driveflow.png" width="96" alt="DriveFlow icon">

# DriveFlow

Car rental management in C++17, Qt 6, and Oracle 11g: vehicles, customers, reservations and contracts, maintenance and incidents, with a dashboard, sign-in, and roles.

Each module lives in an outer owner folder and an inner project folder of the same name. Student projects are standalone; the Oracle schema and the design contract are shared.

## The complete application

Open `DriveFlow_App/CMakeLists.txt` in Qt Creator to run all four modules in one window, with a dashboard. It has a sign-in window, and an administrator gives each user a role with permissions. The user tables come from `sql/04_driveflow_users.sql`. The folder holds the whole project, including the four modules and the SQL scripts, so it can be moved or shared alone. Its modules are copies: a later change in a student folder must also be made in `DriveFlow_App/modules`.

### Run it

1. In an empty Oracle account, run `DriveFlow_App/sql/driveflow_full_database.sql`.
2. Copy `DriveFlow_App/.env.example` to `DriveFlow_App/.env` and enter your Oracle username and password. Git ignores this file.
3. Open `DriveFlow_App/CMakeLists.txt` in Qt Creator with a Qt 6.8 or later kit, then run `DriveFlow`. The first start asks for an administrator account.

The connection uses Oracle's ODBC driver by default.

## Modules, also available as separate programs

| Student | Module | Project folder |
|---|---|---|
| Ibrahim Trad | Vehicles and Fleet | `1_Ibrahim_Trad_Vehicles/1_Ibrahim_Trad_Vehicles` |
| Albraa Berguiga | Customers | `2_Albraa_Berguiga_Customers/2_Albraa_Berguiga_Customers` |
| Mawada Numany | Reservations and Contracts | `3_Mawada_Numany_Reservations/3_Mawada_Numany_Reservations` |
| Islem Alaimi | Maintenance and Incidents | `4_Islem_Alaimi_Maintenance/4_Islem_Alaimi_Maintenance` |

Open the `CMakeLists.txt` of a project folder in Qt Creator to work on one module, or the one in this folder to build the complete application and the four separate programs. Modules 1 and 2 also keep their earlier `.pro` file.

Each project contains its own entry point, app shell, Oracle connection, repository, module UI, and local stylesheet. It has no source-code dependency on another module.

Sample data for all six tables is in `sql/03_driveflow_seed.sql`. Run it after the shared schema script; it can be run again without creating duplicates.

The common design contract is in [`UI_UX_THEME.md`](UI_UX_THEME.md).
