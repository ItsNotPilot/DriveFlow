#pragma once

#include "accountrepository.h"
#include "formerrors.h"

// Rules for signing in and for managing users and roles. actorId is the administrator who makes the change.
// The errors are placed under the field they concern, or under an empty key.
class AccountService final
{
public:
    static constexpr int MinimumPasswordLength = 8;

    // Checks a password. Deactivated and unknown accounts get the same answer as a wrong password.
    bool signIn(const QString &username, const QString &password, UserSession *session, QString *error) const;
    // Reads the role again. ended is true when the account can no longer be used.
    bool refresh(UserSession *session, bool *ended, QString *error) const;
    // Only possible while no active administrator exists.
    bool createFirstAdministrator(const QVariantMap &values, FieldErrors *errors) const;
    bool changeOwnPassword(const UserSession &session, const QVariantMap &values, FieldErrors *errors) const;

    bool saveUser(qint64 actorId, qint64 id, const QVariantMap &values, FieldErrors *errors, qint64 *savedId) const;
    bool resetPassword(qint64 actorId, qint64 id, const QVariantMap &values, FieldErrors *errors) const;
    bool setUserActive(qint64 actorId, qint64 id, bool active, QString *error) const;
    bool saveRole(qint64 actorId, qint64 id, const QVariantMap &values, FieldErrors *errors, qint64 *savedId) const;
    bool deleteRole(qint64 actorId, qint64 id, QString *error) const;

private:
    bool requireAdministrator(qint64 actorId, QString *error) const;
    AccountRepository repository;
};
