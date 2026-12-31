#include "accountrepository.h"
#include "connection.h"
#include "modules/shared/recordpage.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <utility>

namespace {
bool fail(QString *error, const QString &message) { *error = message; return false; }

bool execute(QSqlQuery &query, QString *error)
{
    if (query.exec()) return true;
    if (query.lastError().databaseText().contains(QStringLiteral("ORA-00942")))
        return fail(error, QStringLiteral("The user tables are missing from this Oracle account. Run sql/04_driveflow_users.sql, then try again."));
    return fail(error, DatabaseConnection::describe(query.lastError()));
}

bool executeOnOne(QSqlQuery &query, QString *error)
{
    if (!execute(query, error)) return false;
    return query.numRowsAffected() == 1 || fail(error, QStringLiteral("This record no longer exists. Refresh and try again."));
}

QSqlQuery prepared(const QString &sql)
{
    QSqlQuery query(DatabaseConnection::database());
    query.prepare(sql);
    return query;
}

void bindId(QSqlQuery &query, const char *placeholder, qint64 id) { query.bindValue(QLatin1String(placeholder), static_cast<int>(id)); }
void bindText(QSqlQuery &query, const char *placeholder, const QString &text) { query.bindValue(QLatin1String(placeholder), text); }
void bindFlag(QSqlQuery &query, const char *placeholder, bool value) { bindText(query, placeholder, value ? QStringLiteral("Y") : QStringLiteral("N")); }
bool flag(const QVariant &value) { return value.toString() == QStringLiteral("Y"); }

// Runs a query that returns one number.
bool number(QSqlQuery query, qint64 *value, QString *error)
{
    if (!execute(query, error)) return false;
    if (!query.next()) return fail(error, QStringLiteral("The record was not found. Refresh and try again."));
    *value = query.value(0).toLongLong();
    return true;
}

bool nextId(const QString &sequence, qint64 *id, QString *error)
{
    return number(prepared(QStringLiteral("SELECT %1.NEXTVAL FROM dual").arg(sequence)), id, error);
}

QVariantMap currentRow(const QSqlQuery &query)
{
    QVariantMap row;
    const QSqlRecord record = query.record();
    for (int i = 0; i < record.count(); ++i) row.insert(record.fieldName(i).toLower(), query.isNull(i) ? QVariant() : query.value(i));
    return row;
}

QList<QVariantMap> many(QSqlQuery query, QString *error)
{
    QList<QVariantMap> rows;
    if (!execute(query, error)) return rows;
    while (query.next()) rows.append(currentRow(query));
    return rows;
}

bool readAccount(QSqlQuery query, StoredAccount *account, QString *error)
{
    *account = StoredAccount();
    if (!execute(query, error)) return false;
    if (!query.next()) return true;
    account->userId = query.value(0).toLongLong();
    account->password = {query.value(1).toString(), query.value(2).toString(), query.value(3).toInt()};
    account->active = flag(query.value(4));
    account->locked = query.value(5).toInt() == 1;
    return true;
}
const QString AccountColumns = QStringLiteral("SELECT user_id, password_hash, password_salt, hash_iterations, is_active, "
                                              "CASE WHEN locked_until > SYSDATE THEN 1 ELSE 0 END FROM app_user ");

QString containsPattern(QString text)
{
    text = text.simplified().toUpper();
    text.replace('!', QStringLiteral("!!")).replace('%', QStringLiteral("!%")).replace('_', QStringLiteral("!_"));
    return '%' + text + '%';
}

bool fill(QSqlQueryModel *model, QSqlQuery &query, const QStringList &headings, QString *error)
{
    if (!execute(query, error)) return false;
    model->setQuery(std::move(query));
    setHeadings(model, headings);
    return true;
}

Permission permissionFrom(const QString &text)
{
    if (text == QStringLiteral("FULL")) return Permission::Full;
    if (text == QStringLiteral("EDIT")) return Permission::Edit;
    return text == QStringLiteral("VIEW") ? Permission::View : Permission::None;
}
}

bool AccountRepository::hasAdministrator(bool *found, QString *error) const
{
    qint64 count = 0;
    if (!number(prepared(QStringLiteral("SELECT COUNT(*) FROM app_user u JOIN app_role r ON r.role_id=u.role_id WHERE u.is_active='Y' AND r.is_admin='Y'")), &count, error)) return false;
    *found = count > 0;
    return true;
}

bool AccountRepository::lockAccounts(QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("LOCK TABLE app_user, app_role IN EXCLUSIVE MODE WAIT 5"));
    return execute(query, error);
}

bool AccountRepository::findAccount(const QString &username, StoredAccount *account, QString *error) const
{
    QSqlQuery query = prepared(AccountColumns + QStringLiteral("WHERE username=:name"));
    bindText(query, ":name", username);
    return readAccount(std::move(query), account, error);
}

bool AccountRepository::findAccount(qint64 userId, StoredAccount *account, QString *error) const
{
    QSqlQuery query = prepared(AccountColumns + QStringLiteral("WHERE user_id=:id"));
    bindId(query, ":id", userId);
    return readAccount(std::move(query), account, error);
}

bool AccountRepository::recordFailure(qint64 userId, QString *error) const
{
    // After a lock has ended, the count starts again at 1.
    const QString count = QStringLiteral("CASE WHEN locked_until <= SYSDATE THEN 1 ELSE failed_attempts+1 END");
    QSqlQuery query = prepared(QStringLiteral("UPDATE app_user SET failed_attempts=%1, locked_until=CASE WHEN %1 >= %2 THEN SYSDATE+%3/1440 END WHERE user_id=:id")
                                   .arg(count).arg(MaximumAttempts).arg(LockMinutes));
    bindId(query, ":id", userId);
    return executeOnOne(query, error);
}

bool AccountRepository::recordSuccess(qint64 userId, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("UPDATE app_user SET failed_attempts=0, locked_until=NULL, last_login_at=SYSDATE WHERE user_id=:id"));
    bindId(query, ":id", userId);
    return executeOnOne(query, error);
}

bool AccountRepository::loadSession(qint64 userId, UserSession *session, bool *active, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT u.username, u.full_name, u.must_change_password, u.is_active, r.role_name, r.is_admin, p.module_name, p.permission "
                                              "FROM app_user u JOIN app_role r ON r.role_id=u.role_id LEFT JOIN app_role_permission p ON p.role_id=r.role_id WHERE u.user_id=:id"));
    bindId(query, ":id", userId);
    if (!execute(query, error)) return false;
    UserSession loaded;
    *active = false;
    while (query.next()) {
        loaded.userId = userId;
        loaded.username = query.value(0).toString();
        loaded.fullName = query.value(1).toString();
        loaded.mustChangePassword = flag(query.value(2));
        *active = flag(query.value(3));
        loaded.roleName = query.value(4).toString();
        loaded.administrator = flag(query.value(5));
        for (const ModuleName &module : modulesWithPermissions())
            if (module.key == query.value(6).toString()) loaded.permissions.insert(module.page, permissionFrom(query.value(7).toString()));
    }
    // An interrupted read must not pass for a deactivated account or a smaller role.
    if (query.lastError().isValid()) return fail(error, DatabaseConnection::describe(query.lastError()));
    *session = loaded;
    return true;
}

bool AccountRepository::findUsers(QSqlQueryModel *model, const QString &search, const QString &active, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral(
        "SELECT u.user_id, u.username, u.full_name, r.role_name, "
        "CASE WHEN u.is_active='N' THEN 'INACTIVE' WHEN u.locked_until > SYSDATE THEN 'LOCKED' ELSE 'ACTIVE' END, "
        "DECODE(u.must_change_password,'Y','To be changed','Set by user'), TO_CHAR(u.last_login_at,'YYYY-MM-DD HH24:MI'), TO_CHAR(u.created_at,'YYYY-MM-DD') "
        "FROM app_user u JOIN app_role r ON r.role_id=u.role_id "
        "WHERE UPPER(u.username||' '||u.full_name||' '||r.role_name) LIKE :s ESCAPE '!' AND (:a1='ALL' OR u.is_active=:a2) ORDER BY u.username"));
    bindText(query, ":s", containsPattern(search));
    bindText(query, ":a1", active);
    bindText(query, ":a2", active);
    return fill(model, query, {QStringLiteral("ID"), QStringLiteral("Username"), QStringLiteral("Full name"), QStringLiteral("Role"), QStringLiteral("Status"),
                               QStringLiteral("Password"), QStringLiteral("Last sign-in"), QStringLiteral("Created")}, error);
}

QVariantMap AccountRepository::user(qint64 id, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT user_id, username, full_name, role_id, is_active FROM app_user WHERE user_id=:id"));
    bindId(query, ":id", id);
    if (!execute(query, error)) return {};
    if (query.next()) return currentRow(query);
    fail(error, QStringLiteral("This user no longer exists."));
    return {};
}

bool AccountRepository::usernameTaken(const QString &username, qint64 exceptId, bool *taken, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT COUNT(*) FROM app_user WHERE username=:name AND user_id<>:id"));
    bindText(query, ":name", username);
    bindId(query, ":id", exceptId);
    qint64 count = 0;
    if (!number(std::move(query), &count, error)) return false;
    *taken = count > 0;
    return true;
}

bool AccountRepository::insertUser(const QVariantMap &values, const StoredPassword &password, bool mustChange, qint64 *id, QString *error) const
{
    if (!nextId(QStringLiteral("app_user_seq"), id, error)) return false;
    QSqlQuery query = prepared(QStringLiteral("INSERT INTO app_user(user_id, username, full_name, role_id, password_hash, password_salt, hash_iterations, must_change_password) "
                                              "VALUES(:id, :username, :name, :role, :hash, :salt, :iterations, :change)"));
    bindId(query, ":id", *id);
    bindText(query, ":username", values.value("username").toString());
    bindText(query, ":name", values.value("full_name").toString());
    bindId(query, ":role", values.value("role_id").toLongLong());
    bindText(query, ":hash", password.hash);
    bindText(query, ":salt", password.salt);
    bindId(query, ":iterations", password.iterations);
    bindFlag(query, ":change", mustChange);
    return execute(query, error);
}

bool AccountRepository::updateUser(qint64 id, const QVariantMap &values, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("UPDATE app_user SET username=:username, full_name=:name, role_id=:role WHERE user_id=:id"));
    bindText(query, ":username", values.value("username").toString());
    bindText(query, ":name", values.value("full_name").toString());
    bindId(query, ":role", values.value("role_id").toLongLong());
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool AccountRepository::setPassword(qint64 id, const StoredPassword &password, bool mustChange, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("UPDATE app_user SET password_hash=:hash, password_salt=:salt, hash_iterations=:iterations, must_change_password=:change, "
                                              "failed_attempts=0, locked_until=NULL WHERE user_id=:id"));
    bindText(query, ":hash", password.hash);
    bindText(query, ":salt", password.salt);
    bindId(query, ":iterations", password.iterations);
    bindFlag(query, ":change", mustChange);
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool AccountRepository::setUserActive(qint64 id, bool active, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("UPDATE app_user SET is_active=:active WHERE user_id=:id"));
    bindFlag(query, ":active", active);
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}

bool AccountRepository::findRoles(QSqlQueryModel *model, QString *error) const
{
    QString columns;
    QStringList headings = {QStringLiteral("ID"), QStringLiteral("Role"), QStringLiteral("Users")};
    for (const ModuleName &module : modulesWithPermissions()) { // the keys are constants of the program
        columns += QStringLiteral(", CASE WHEN r.is_admin='Y' THEN 'Full' ELSE NVL(MAX(DECODE(p.module_name,'%1',DECODE(p.permission,'VIEW','View','EDIT','View and edit','Full'))),'-') END").arg(module.key);
        headings.append(module.label);
    }
    QSqlQuery query = prepared(QStringLiteral("SELECT r.role_id, r.role_name, (SELECT COUNT(*) FROM app_user u WHERE u.role_id=r.role_id)%1 "
                                              "FROM app_role r LEFT JOIN app_role_permission p ON p.role_id=r.role_id "
                                              "GROUP BY r.role_id, r.role_name, r.is_admin ORDER BY r.is_admin DESC, UPPER(r.role_name)").arg(columns));
    return fill(model, query, headings, error);
}

QList<QVariantMap> AccountRepository::roles(QString *error) const
{
    return many(prepared(QStringLiteral("SELECT role_id, role_name FROM app_role ORDER BY is_admin, UPPER(role_name)")), error);
}

QList<QVariantMap> AccountRepository::usersOfRole(qint64 roleId, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT username FROM app_user WHERE role_id=:id ORDER BY username"));
    bindId(query, ":id", roleId);
    return many(std::move(query), error);
}

QVariantMap AccountRepository::role(qint64 id, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT r.role_name, r.is_admin, p.module_name, p.permission FROM app_role r LEFT JOIN app_role_permission p ON p.role_id=r.role_id WHERE r.role_id=:id"));
    bindId(query, ":id", id);
    QVariantMap values;
    if (!execute(query, error)) return values;
    while (query.next()) {
        values.insert("role_name", query.value(0));
        values.insert("is_admin", query.value(1));
        if (!query.isNull(2)) values.insert(query.value(2).toString(), query.value(3));
    }
    if (values.isEmpty()) fail(error, QStringLiteral("This role no longer exists."));
    return values;
}

bool AccountRepository::administratorRole(qint64 *id, QString *error) const
{
    return number(prepared(QStringLiteral("SELECT MIN(role_id) FROM app_role WHERE is_admin='Y'")), id, error)
        && (*id || fail(error, QStringLiteral("The Administrator role is missing. Run sql/04_driveflow_users.sql again.")));
}

bool AccountRepository::roleNameTaken(const QString &name, qint64 exceptId, bool *taken, QString *error) const
{
    QSqlQuery query = prepared(QStringLiteral("SELECT COUNT(*) FROM app_role WHERE UPPER(role_name)=UPPER(:name) AND role_id<>:id"));
    bindText(query, ":name", name);
    bindId(query, ":id", exceptId);
    qint64 count = 0;
    if (!number(std::move(query), &count, error)) return false;
    *taken = count > 0;
    return true;
}

bool AccountRepository::saveRole(qint64 id, const QVariantMap &values, qint64 *savedId, QString *error) const
{
    *savedId = id;
    if (!id && !nextId(QStringLiteral("app_role_seq"), savedId, error)) return false;
    QSqlQuery query = prepared(id ? QStringLiteral("UPDATE app_role SET role_name=:name WHERE role_id=:id AND is_admin='N'")
                                  : QStringLiteral("INSERT INTO app_role(role_name, role_id) VALUES(:name, :id)"));
    bindText(query, ":name", values.value("role_name").toString());
    bindId(query, ":id", *savedId);
    if (!executeOnOne(query, error)) return false;
    QSqlQuery clear = prepared(QStringLiteral("DELETE FROM app_role_permission WHERE role_id=:id"));
    bindId(clear, ":id", *savedId);
    if (!execute(clear, error)) return false;
    for (const ModuleName &module : modulesWithPermissions()) {
        const QString permission = values.value(module.key).toString();
        if (permission.isEmpty()) continue;
        QSqlQuery insert = prepared(QStringLiteral("INSERT INTO app_role_permission(role_id, module_name, permission) VALUES(:id, :module, :permission)"));
        bindId(insert, ":id", *savedId);
        bindText(insert, ":module", module.key);
        bindText(insert, ":permission", permission);
        if (!execute(insert, error)) return false;
    }
    return true;
}

bool AccountRepository::deleteRole(qint64 id, QString *error) const
{
    QSqlQuery clear = prepared(QStringLiteral("DELETE FROM app_role_permission WHERE role_id=:id"));
    bindId(clear, ":id", id);
    if (!execute(clear, error)) return false;
    QSqlQuery query = prepared(QStringLiteral("DELETE FROM app_role WHERE role_id=:id AND is_admin='N'"));
    bindId(query, ":id", id);
    return executeOnOne(query, error);
}
