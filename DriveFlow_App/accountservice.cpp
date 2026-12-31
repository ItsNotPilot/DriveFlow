#include "accountservice.h"
#include "transaction.h"

#include <QCryptographicHash>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QRegularExpression>

namespace {
constexpr int Iterations = 200000; // about a third of a second for each sign-in

QByteArray derive(const QString &password, const QByteArray &salt, int iterations)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, 32);
}

// A random salt gives two users with the same password different hashes.
StoredPassword protect(const QString &password)
{
    QByteArray salt(16, Qt::Uninitialized);
    for (char &byte : salt) byte = char(QRandomGenerator::system()->bounded(256));
    return {QString::fromLatin1(derive(password, salt, Iterations).toHex()), QString::fromLatin1(salt.toHex()), Iterations};
}

bool matches(const QString &password, const StoredPassword &stored)
{
    const QByteArray expected = QByteArray::fromHex(stored.hash.toLatin1());
    const QByteArray actual = derive(password, QByteArray::fromHex(stored.salt.toLatin1()), stored.iterations);
    if (expected.size() != actual.size()) return false;
    int difference = 0; // compares every byte, so the time says nothing about the hash
    for (qsizetype i = 0; i < actual.size(); ++i) difference |= actual.at(i) ^ expected.at(i);
    return difference == 0;
}

bool fail(QString *error, const QString &message) { *error = message; return false; }
bool fail(FieldErrors *errors, const QString &message) { errors->insert(QString(), message); return false; }

void checkNewPassword(const QString &username, const QVariantMap &values, FieldErrors *errors)
{
    const QString password = values.value("new_password").toString();
    if (password.size() < AccountService::MinimumPasswordLength)
        errors->insert("new_password", QStringLiteral("Use at least %1 characters.").arg(AccountService::MinimumPasswordLength));
    else if (password.compare(username, Qt::CaseInsensitive) == 0)
        errors->insert("new_password", QStringLiteral("The password cannot be the username."));
    else if (password != values.value("confirm_password").toString())
        errors->insert("confirm_password", QStringLiteral("The two passwords are different."));
}

// Usernames are stored in lower case.
QVariantMap checkUser(QVariantMap values, FieldErrors *errors)
{
    const QString username = values.value("username").toString().trimmed().toLower();
    values.insert("username", username);
    static const QRegularExpression pattern(QStringLiteral("^[a-z0-9._-]{3,40}$"));
    if (!pattern.match(username).hasMatch()) errors->insert("username", QStringLiteral("Use 3 to 40 letters without accents, digits, dots, dashes, or underscores."));
    const QString name = values.value("full_name").toString().simplified();
    values.insert("full_name", name);
    if (name.size() < 2) errors->insert("full_name", QStringLiteral("Enter the full name."));
    return values;
}
}

bool AccountService::signIn(const QString &username, const QString &password, UserSession *session, QString *error) const
{
    const QString refused = QStringLiteral("Wrong username or password.");
    StoredAccount account;
    if (!repository.findAccount(username.trimmed().toLower(), &account, error)) return false;
    if (!account.userId) {
        derive(password, QByteArray(16, 'x'), Iterations); // takes as long as a real check
        return fail(error, refused);
    }
    if (account.locked) return fail(error, QStringLiteral("Too many wrong passwords. Wait %1 minutes, or ask an administrator to reset the password.").arg(AccountRepository::LockMinutes));
    if (!matches(password, account.password)) return repository.recordFailure(account.userId, error) && fail(error, refused);
    if (!account.active) return fail(error, refused);
    bool active = false;
    if (!repository.recordSuccess(account.userId, error) || !repository.loadSession(account.userId, session, &active, error)) return false;
    return active || fail(error, refused);
}

bool AccountService::refresh(UserSession *session, bool *ended, QString *error) const
{
    UserSession current;
    bool active = false;
    if (!repository.loadSession(session->userId, &current, &active, error)) return false;
    *ended = !active;
    if (active) *session = current;
    return true;
}

bool AccountService::createFirstAdministrator(const QVariantMap &entered, FieldErrors *errors) const
{
    QVariantMap values = checkUser(entered, errors);
    checkNewPassword(values.value("username").toString(), values, errors);
    if (!errors->isEmpty()) return false;
    const StoredPassword password = protect(values.value("new_password").toString());
    QString error;
    Transaction transaction;
    bool exists = false, taken = false;
    qint64 role = 0, id = 0;
    if (!transaction.started()) return fail(errors, transaction.error());
    if (!repository.lockAccounts(&error) || !repository.hasAdministrator(&exists, &error)) return fail(errors, error);
    if (exists) return fail(errors, QStringLiteral("An administrator already exists. Close this window and sign in."));
    if (!repository.usernameTaken(values.value("username").toString(), 0, &taken, &error)) return fail(errors, error);
    if (taken) { errors->insert("username", QStringLiteral("This username is already used.")); return false; }
    if (!repository.administratorRole(&role, &error)) return fail(errors, error);
    values.insert("role_id", role);
    if (!repository.insertUser(values, password, false, &id, &error)) return fail(errors, error);
    return transaction.commit() || fail(errors, transaction.error());
}

bool AccountService::changeOwnPassword(const UserSession &session, const QVariantMap &values, FieldErrors *errors) const
{
    checkNewPassword(session.username, values, errors);
    if (!errors->isEmpty()) return false;
    StoredAccount account;
    QString error;
    if (!repository.findAccount(session.userId, &account, &error)) return fail(errors, error);
    if (!account.userId || !matches(values.value("current_password").toString(), account.password)) {
        errors->insert("current_password", QStringLiteral("This is not your current password."));
        return false;
    }
    if (values.value("current_password") == values.value("new_password")) {
        errors->insert("new_password", QStringLiteral("Choose a password different from the current one."));
        return false;
    }
    return repository.setPassword(session.userId, protect(values.value("new_password").toString()), false, &error) || fail(errors, error);
}

// The administrator may have lost the role since the page was opened.
// Administrators cannot change their own role or deactivate themselves, so one always remains.
bool AccountService::requireAdministrator(qint64 actorId, QString *error) const
{
    UserSession actor;
    bool active = false;
    if (!repository.lockAccounts(error) || !repository.loadSession(actorId, &actor, &active, error)) return false;
    return (active && actor.administrator) || fail(error, QStringLiteral("Only an active administrator can change users and roles."));
}

bool AccountService::saveUser(qint64 actorId, qint64 id, const QVariantMap &entered, FieldErrors *errors, qint64 *savedId) const
{
    const QVariantMap values = checkUser(entered, errors);
    const QString username = values.value("username").toString();
    const qint64 role = values.value("role_id").toLongLong();
    if (!role) errors->insert("role_id", QStringLiteral("Choose a role."));
    if (!id) checkNewPassword(username, values, errors);
    if (!errors->isEmpty()) return false;
    const StoredPassword password = id ? StoredPassword() : protect(values.value("new_password").toString());

    QString error;
    Transaction transaction;
    if (!transaction.started()) return fail(errors, transaction.error());
    bool taken = false;
    if (!requireAdministrator(actorId, &error) || !repository.usernameTaken(username, id, &taken, &error)) return fail(errors, error);
    if (taken) errors->insert("username", QStringLiteral("This username is already used."));
    if (id == actorId) {
        const QVariantMap current = repository.user(id, &error);
        if (current.isEmpty()) return fail(errors, error);
        if (current.value("role_id").toLongLong() != role) errors->insert("role_id", QStringLiteral("You cannot change your own role. Ask another administrator."));
    }
    if (!errors->isEmpty()) return false;
    if (repository.role(role, &error).isEmpty()) return fail(errors, error); // deleted since the form was opened
    *savedId = id;
    if (!(id ? repository.updateUser(id, values, &error) : repository.insertUser(values, password, true, savedId, &error))) return fail(errors, error);
    return transaction.commit() || fail(errors, transaction.error());
}

bool AccountService::resetPassword(qint64 actorId, qint64 id, const QVariantMap &values, FieldErrors *errors) const
{
    QString error;
    const QVariantMap user = repository.user(id, &error);
    if (user.isEmpty()) return fail(errors, error);
    checkNewPassword(user.value("username").toString(), values, errors);
    if (!errors->isEmpty()) return false;
    const StoredPassword password = protect(values.value("new_password").toString());
    Transaction transaction;
    if (!transaction.started()) return fail(errors, transaction.error());
    if (!requireAdministrator(actorId, &error) || !repository.setPassword(id, password, true, &error)) return fail(errors, error);
    return transaction.commit() || fail(errors, transaction.error());
}

bool AccountService::setUserActive(qint64 actorId, qint64 id, bool active, QString *error) const
{
    if (id == actorId) return fail(error, QStringLiteral("You cannot deactivate your own account."));
    Transaction transaction;
    if (!transaction.started()) return fail(error, transaction.error());
    if (!requireAdministrator(actorId, error) || !repository.setUserActive(id, active, error)) return false;
    return transaction.commit() || fail(error, transaction.error());
}

bool AccountService::saveRole(qint64 actorId, qint64 id, const QVariantMap &entered, FieldErrors *errors, qint64 *savedId) const
{
    QVariantMap values = entered;
    const QString name = values.value("role_name").toString().simplified();
    values.insert("role_name", name);
    if (name.size() < 2) errors->insert("role_name", QStringLiteral("Enter a name for the role."));
    bool any = false;
    for (const ModuleName &module : modulesWithPermissions()) any |= !values.value(module.key).toString().isEmpty();
    if (!any) return fail(errors, QStringLiteral("Give this role access to at least one module."));
    if (!errors->isEmpty()) return false;

    QString error;
    Transaction transaction;
    if (!transaction.started()) return fail(errors, transaction.error());
    bool taken = false;
    if (!requireAdministrator(actorId, &error) || !repository.roleNameTaken(name, id, &taken, &error)) return fail(errors, error);
    if (taken) { errors->insert("role_name", QStringLiteral("A role with this name already exists.")); return false; }
    if (!repository.saveRole(id, values, savedId, &error)) return fail(errors, error);
    return transaction.commit() || fail(errors, transaction.error());
}

bool AccountService::deleteRole(qint64 actorId, qint64 id, QString *error) const
{
    Transaction transaction;
    if (!transaction.started()) return fail(error, transaction.error());
    if (!requireAdministrator(actorId, error)) return false;
    const QList<QVariantMap> users = repository.usersOfRole(id, error);
    if (!error->isEmpty()) return false;
    if (!users.isEmpty()) return fail(error, QStringLiteral("This role is still given to %1. Choose another role for them first.").arg(users.size() == 1 ? users.first().value("username").toString() : QStringLiteral("%1 users").arg(users.size())));
    if (!repository.deleteRole(id, error)) return false;
    return transaction.commit() || fail(error, transaction.error());
}
