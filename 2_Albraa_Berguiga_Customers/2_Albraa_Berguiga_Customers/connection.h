#pragma once

#include <QSqlDatabase>
#include <QSqlError>

class DatabaseConnection final
{
public:
    static bool open(QString *error = nullptr);
    static void close();
    static QSqlDatabase database();
    static bool isOpen();
    // Asks Oracle itself: isOpen() stays true after the server drops the session.
    static bool isAlive();
    static QString userName();
    // Turns a driver error into one readable line for the user.
    static QString describe(const QSqlError &error);
private:
    static const QString name;
};
