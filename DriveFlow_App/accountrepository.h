#pragma once

#include "session.h"

#include <QSqlQueryModel>
#include <QVariantMap>

struct StoredPassword
{
    QString hash; // hexadecimal PBKDF2-SHA256 value
    QString salt;
    int iterations = 0;
};

struct StoredAccount
{
    qint64 userId = 0; // 0 when the account does not exist
    StoredPassword password;
    bool active = false;
    bool locked = false;
};

// SQL of the APP_USER, APP_ROLE, and APP_ROLE_PERMISSION tables.
class AccountRepository final
{
public:
    static constexpr int MaximumAttempts = 5;
    static constexpr int LockMinutes = 5;

    // Without an active administrator, the application offers to create one.
    bool hasAdministrator(bool *found, QString *error) const;
    // One change of accounts at a time. Call it inside a transaction.
    bool lockAccounts(QString *error) const;

    bool findAccount(const QString &username, StoredAccount *account, QString *error) const;
    bool findAccount(qint64 userId, StoredAccount *account, QString *error) const;
    bool recordFailure(qint64 userId, QString *error) const;
    bool recordSuccess(qint64 userId, QString *error) const;
    // Reads the user, the role, and the permissions. active is false when the account can no longer be used.
    bool loadSession(qint64 userId, UserSession *session, bool *active, QString *error) const;

    bool findUsers(QSqlQueryModel *model, const QString &search, const QString &active, QString *error) const;
    QVariantMap user(qint64 id, QString *error) const;
    bool usernameTaken(const QString &username, qint64 exceptId, bool *taken, QString *error) const;
    bool insertUser(const QVariantMap &values, const StoredPassword &password, bool mustChange, qint64 *id, QString *error) const;
    bool updateUser(qint64 id, const QVariantMap &values, QString *error) const;
    bool setPassword(qint64 id, const StoredPassword &password, bool mustChange, QString *error) const;
    bool setUserActive(qint64 id, bool active, QString *error) const;

    bool findRoles(QSqlQueryModel *model, QString *error) const;
    QList<QVariantMap> roles(QString *error) const;
    // The permissions are in the map under the module keys, for example "VEHICLES" -> "EDIT".
    QVariantMap role(qint64 id, QString *error) const;
    QList<QVariantMap> usersOfRole(qint64 roleId, QString *error) const;
    bool administratorRole(qint64 *id, QString *error) const;
    bool roleNameTaken(const QString &name, qint64 exceptId, bool *taken, QString *error) const;
    bool saveRole(qint64 id, const QVariantMap &values, qint64 *savedId, QString *error) const;
    bool deleteRole(qint64 id, QString *error) const;
};
