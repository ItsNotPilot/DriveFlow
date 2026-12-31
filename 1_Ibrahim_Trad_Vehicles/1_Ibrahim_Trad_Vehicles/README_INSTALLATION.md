# Build and run

1. Use Qt 6.8+ with the Core, Gui, Widgets, Sql, and PrintSupport modules and a C++17 compiler.
2. Open `CMakeLists.txt` (or the earlier `DriveFlow_Vehicles.pro`) in Qt Creator and select a desktop kit.
3. The project reads a local ignored `.env` file from the project folder. Enter your own Oracle username and password there. Keep it out of source control; `.env.example` shows the variable names. You may also set the runtime environment variables directly:

| Variable | Example |
|---|---|
| `DRIVEFLOW_DB_DRIVER` | `QODBC` |
| `DRIVEFLOW_DB_ODBC_DRIVER` | `Oracle in XE` |
| `DRIVEFLOW_DB_DATABASE` | `XE` |
| `DRIVEFLOW_DB_HOST` | `localhost` |
| `DRIVEFLOW_DB_PORT` | `1521` |
| `DRIVEFLOW_DB_USERNAME` | Your Oracle username |
| `DRIVEFLOW_DB_PASSWORD` | Set locally; do not save it in source control |

This PC uses Oracle Database 11g XE. The Qt 6.12 QOCI driver requires an Oracle 12.1+ client, so this module uses the installed 64-bit Windows ODBC driver (`Oracle in XE`) instead. The ODBC driver connects through the `XE` service name. On startup, the app attempts the connection and displays a success notice only when Oracle accepts it. Use the left sidebar control to disconnect or reconnect.

The Oracle 11g XE database and `VEHICLE`, `RESERVATION`, `MAINTENANCE`, and `INCIDENT` tables must already exist. The module handles an empty vehicle table.

Newly added vehicles automatically produce a one-page DriveFlow dossier PDF and a separate QR image in Desktop/DriveFlow/Vehicle Dossiers. The QR payload contains only the DriveFlow vehicle reference, for example `DRIVEFLOW|VEHICLE|000012`.

