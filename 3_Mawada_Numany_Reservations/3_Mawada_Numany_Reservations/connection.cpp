#include "connection.h"

#include <QRegularExpression>
#include <QSqlQuery>
#include <QStringList>

const QString DatabaseConnection::name = QStringLiteral("MawadaReservations");

bool DatabaseConnection::open(QString *error)
{
    const QString driver = qEnvironmentVariable("DRIVEFLOW_DB_DRIVER", "QODBC").trimmed();
    const QString service = qEnvironmentVariable("DRIVEFLOW_DB_DATABASE", "XE").trimmed();
    const QString user = qEnvironmentVariable("DRIVEFLOW_DB_USERNAME").trimmed();
    const QString password = qEnvironmentVariable("DRIVEFLOW_DB_PASSWORD");
    if (user.isEmpty() || password.isEmpty()) {
        if (error) *error = QStringLiteral("Set DRIVEFLOW_DB_USERNAME and DRIVEFLOW_DB_PASSWORD in the .env file, then restart the app.");
        return false;
    }
    if (!QSqlDatabase::isDriverAvailable(driver)) {
        if (error) *error = QStringLiteral("Qt SQL driver %1 is not available. Installed drivers: %2").arg(driver, QSqlDatabase::drivers().join(QStringLiteral(", ")));
        return false;
    }
    QSqlDatabase db = QSqlDatabase::contains(name) ? QSqlDatabase::database(name, false) : QSqlDatabase::addDatabase(driver, name);
    if (db.isOpen()) return true;
    if (driver.compare(QStringLiteral("QODBC"), Qt::CaseInsensitive) == 0) {
        const QString odbcDriver = qEnvironmentVariable("DRIVEFLOW_DB_ODBC_DRIVER", "Oracle in XE").trimmed();
        db.setDatabaseName(QStringLiteral("Driver={%1};Dbq=%2;").arg(odbcDriver, service));
    } else {
        db.setDatabaseName(service);
    }
    db.setUserName(user);
    db.setPassword(password);
    const QString host = qEnvironmentVariable("DRIVEFLOW_DB_HOST").trimmed();
    const QString portText = qEnvironmentVariable("DRIVEFLOW_DB_PORT").trimmed();
    if (driver.compare(QStringLiteral("QODBC"), Qt::CaseInsensitive) != 0 && !host.isEmpty()) db.setHostName(host);
    if (driver.compare(QStringLiteral("QODBC"), Qt::CaseInsensitive) != 0 && !portText.isEmpty()) {
        bool ok = false;
        const int port = portText.toInt(&ok);
        if (!ok || port < 1 || port > 65535) {
            if (error) *error = QStringLiteral("DRIVEFLOW_DB_PORT must be between 1 and 65535.");
            return false;
        }
        db.setPort(port);
    }
    if (!db.open()) {
        if (error) *error = describe(db.lastError());
        return false;
    }
    return true;
}

void DatabaseConnection::close()
{
    if (!QSqlDatabase::contains(name)) return;
    QSqlDatabase::database(name, false).close();
}

QSqlDatabase DatabaseConnection::database() { return QSqlDatabase::contains(name) ? QSqlDatabase::database(name, false) : QSqlDatabase(); }
QString DatabaseConnection::describe(const QSqlError &error)
{
    if (!error.isValid()) return QString();
    static const QRegularExpression oracle(QStringLiteral("ORA-(\\d{5}):([^\\r\\n]*)"));
    const QRegularExpressionMatch match = oracle.match(error.databaseText());
    if (!match.hasMatch()) {
        // The ODBC driver can append uninitialised characters: keep the first line only.
        const QString line = error.databaseText().section(QLatin1Char('\n'), 0, 0).trimmed();
        return line.isEmpty() ? QStringLiteral("The database did not answer correctly.") : line.left(300);
    }
    const QString code = match.captured(1);
    if (code == QStringLiteral("01017")) return QStringLiteral("Oracle refused the username or password set in the .env file.");
    if (code == QStringLiteral("30006") || code == QStringLiteral("00054"))
        return QStringLiteral("Another user is working on this vehicle. Nothing was saved. Try again in a few seconds.");
    if (code == QStringLiteral("28000")) return QStringLiteral("This Oracle account is locked.");
    if (code == QStringLiteral("12541") || code == QStringLiteral("12514") || code == QStringLiteral("12505"))
        return QStringLiteral("Oracle is not reachable. Check that the OracleServiceXE and OracleXETNSListener services are running.");
    if (code == QStringLiteral("00942")) return QStringLiteral("A required table is missing from this Oracle account. Run the shared schema script first.");
    return QStringLiteral("Oracle error ORA-%1:%2").arg(code, match.captured(2));
}
QString DatabaseConnection::userName() { return database().userName().toUpper(); }
bool DatabaseConnection::isAlive()
{
    if (!isOpen()) return false;
    QSqlQuery query(database());
    return query.exec(QStringLiteral("SELECT 1 FROM dual")) && query.next();
}
bool DatabaseConnection::isOpen() { return QSqlDatabase::contains(name) && QSqlDatabase::database(name, false).isOpen(); }
