# Shared Oracle schema

This standalone module connects to the shared Oracle 11g XE schema of the account set in `.env` through the installed 64-bit Oracle ODBC driver. The schema is common to all student modules; this project does not create a second database. Required tables for this module are `MAINTENANCE`, `INCIDENT`, `SERVICE_PROVIDER`, `VEHICLE`, and `RESERVATION`. It writes to `MAINTENANCE`, `INCIDENT`, and `SERVICE_PROVIDER` only and reads the other tables.

The populated schema is already installed locally. Keep the schema definition in the shared database handoff when assembling the other student projects.
