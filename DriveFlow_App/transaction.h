#pragma once

#include "connection.h"

#include <QSqlDatabase>
#include <QSqlError>

// Groups several statements. Everything is rolled back unless commit() succeeds.
class Transaction final
{
public:
    Transaction() : database(DatabaseConnection::database()), active(database.transaction()) {}
    ~Transaction() { if (active) database.rollback(); }
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;

    bool started() const { return active; }
    bool commit()
    {
        if (!active || !database.commit()) return false;
        active = false;
        return true;
    }
    QString error() const { return DatabaseConnection::describe(database.lastError()); }

private:
    QSqlDatabase database;
    bool active;
};
