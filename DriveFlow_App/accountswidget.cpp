#include "accountswidget.h"
#include "connection.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

namespace {
enum UserColumn { Username = 1, Status = 4 };
enum RoleColumn { RoleName = 1 };
}

void AccountPage::openForm(FormDialog *dialog, const qint64 *savedId)
{
    dialog->exec();
    dialog->deleteLater();
    if (!DatabaseConnection::isOpen()) { emit connectionLost(); return; }
    selectAfterReload(*savedId);
    reload();
}

FormDialog::SaveAction AccountPage::guarded(const FormDialog::SaveAction &action)
{
    return [this, action](const QVariantMap &values, FieldErrors *errors) {
        if (action(values, errors)) return true;
        if (errors->contains(QString())) errors->insert(QString(), databaseFailure(errors->value(QString())));
        return false;
    };
}

UsersPage::UsersPage(QWidget *parent)
    : AccountPage(QStringLiteral("Users"), QStringLiteral("Create accounts and give each user a role."), QStringLiteral("user"), QStringLiteral("users"), parent)
{
    search = new QLineEdit(this);
    search->setPlaceholderText(QStringLiteral("Search username, name, or role"));
    search->setClearButtonEnabled(true);
    activeFilter = new QComboBox(this);
    FormDialog::setChoices(activeFilter, {qMakePair(QStringLiteral("All"), QVariant("ALL")), qMakePair(QStringLiteral("Active"), QVariant("Y")), qMakePair(QStringLiteral("Inactive"), QVariant("N"))}, "ALL");
    filters->addWidget(search, 1);
    filters->addWidget(activeFilter);
    connect(search, &QLineEdit::textChanged, this, &UsersPage::reload);
    connect(activeFilter, &QComboBox::currentIndexChanged, this, &UsersPage::reload);
    addAction(QStringLiteral("+ Add user"), [this] { edit(0); }, Right::View, true);
    addAction(QStringLiteral("Edit user && role"), [this] { if (const qint64 id = requireSelection()) edit(id); });
    addAction(QStringLiteral("Reset password"), [this] { resetPassword(); });
    activeButton = addAction(QStringLiteral("Deactivate"), [this] { toggleActive(); });
    connect(table, &QTableView::doubleClicked, this, [this] { edit(selectedId()); });
    setDatabaseConnected(false); // the list loads when an administrator opens the page
}

void UsersPage::selectionChanged()
{
    if (activeButton) activeButton->setText(cell(Status) == QStringLiteral("INACTIVE") ? QStringLiteral("Restore") : QStringLiteral("Deactivate"));
}

bool UsersPage::loadRecords(QString *error)
{
    return repository.findUsers(model, search->text(), activeFilter->currentData().toString(), error);
}

void UsersPage::edit(qint64 id)
{
    QString error;
    const QVariantMap current = id ? repository.user(id, &error) : QVariantMap();
    const QList<QVariantMap> roles = error.isEmpty() ? repository.roles(&error) : QList<QVariantMap>();
    if (!error.isEmpty()) { reportFailure(QStringLiteral("User"), error); return; }
    FormDialog::Choices choices = {qMakePair(QStringLiteral("Choose a role"), QVariant(0))};
    for (const QVariantMap &role : roles) choices.append(qMakePair(role.value("role_name").toString(), QVariant(role.value("role_id").toLongLong())));

    qint64 savedId = id;
    auto *dialog = new FormDialog(id ? QStringLiteral("Edit user") : QStringLiteral("Add user"), QStringLiteral("Save user"), current,
        guarded([this, id, &savedId](const QVariantMap &values, FieldErrors *errors) { return service.saveUser(actorId, id, values, errors, &savedId); }), this);
    dialog->addText(QStringLiteral("full_name"), QStringLiteral("Full name"), 120);
    dialog->addText(QStringLiteral("username"), QStringLiteral("Username"), 40, QStringLiteral("For example: sarra.mansouri"));
    dialog->addChoice(QStringLiteral("role_id"), QStringLiteral("Role"), choices)->setEnabled(id != actorId);
    if (id == actorId) dialog->addRemark(QStringLiteral("You cannot change your own role. Another administrator can."));
    if (!id) {
        dialog->addPassword(QStringLiteral("new_password"), QStringLiteral("First password"), QStringLiteral("At least %1 characters").arg(AccountService::MinimumPasswordLength));
        dialog->addPassword(QStringLiteral("confirm_password"), QStringLiteral("Repeat it"));
        dialog->addRemark(QStringLiteral("The user chooses a new password at the first sign-in."));
    }
    openForm(dialog, &savedId);
}

void UsersPage::resetPassword()
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (id == actorId) { QMessageBox::information(this, QStringLiteral("Reset password"), QStringLiteral("Use Change password at the top of the window for your own account.")); return; }
    auto *dialog = new FormDialog(QStringLiteral("Reset password  ·  ") + cell(Username), QStringLiteral("Save password"), {},
        guarded([this, id](const QVariantMap &values, FieldErrors *errors) { return service.resetPassword(actorId, id, values, errors); }), this);
    dialog->addPassword(QStringLiteral("new_password"), QStringLiteral("New password"), QStringLiteral("At least %1 characters").arg(AccountService::MinimumPasswordLength));
    dialog->addPassword(QStringLiteral("confirm_password"), QStringLiteral("Repeat it"));
    dialog->addRemark(QStringLiteral("This also unlocks the account. The user chooses a new password at the next sign-in."));
    openForm(dialog, &id);
}

void UsersPage::toggleActive()
{
    const qint64 id = requireSelection();
    if (!id) return;
    const bool restore = cell(Status) == QStringLiteral("INACTIVE");
    if (!restore && QMessageBox::question(this, QStringLiteral("Deactivate user"), QStringLiteral("Deactivate %1? This user can no longer sign in. You can restore the account later.").arg(cell(Username))) != QMessageBox::Yes) return;
    QString error;
    if (!service.setUserActive(actorId, id, restore, &error)) { reportFailure(QStringLiteral("User"), error); return; }
    reload();
}

RolesPage::RolesPage(QWidget *parent)
    : AccountPage(QStringLiteral("Roles & permissions"), QStringLiteral("Choose what each role can see and do in every module."), QStringLiteral("role"), QStringLiteral("roles"), parent)
{
    addAction(QStringLiteral("+ Add role"), [this] { edit(0); }, Right::View, true);
    addAction(QStringLiteral("Edit permissions"), [this] { if (const qint64 id = requireSelection()) edit(id); });
    addAction(QStringLiteral("Delete role"), [this] { removeRole(); });
    connect(table, &QTableView::doubleClicked, this, [this] { edit(selectedId()); });
    setDatabaseConnected(false);
}

bool RolesPage::loadRecords(QString *error) { return repository.findRoles(model, error); }

void RolesPage::edit(qint64 id)
{
    QString error;
    const QVariantMap current = id ? repository.role(id, &error) : QVariantMap();
    if (!error.isEmpty()) { reportFailure(QStringLiteral("Role"), error); return; }
    if (current.value("is_admin").toString() == QStringLiteral("Y")) {
        QMessageBox::information(this, QStringLiteral("Administrator"), QStringLiteral("The Administrator role always has full access, and it is the only one that manages users. It cannot be changed."));
        return;
    }
    const FormDialog::Choices levels = {qMakePair(QStringLiteral("No access"), QVariant(QString())), qMakePair(QStringLiteral("View"), QVariant("VIEW")),
                                        qMakePair(QStringLiteral("View and edit"), QVariant("EDIT")), qMakePair(QStringLiteral("Full"), QVariant("FULL"))};
    qint64 savedId = id;
    auto *dialog = new FormDialog(id ? QStringLiteral("Edit role") : QStringLiteral("Add role"), QStringLiteral("Save role"), current,
        guarded([this, id, &savedId](const QVariantMap &values, FieldErrors *errors) { return service.saveRole(actorId, id, values, errors, &savedId); }), this);
    dialog->addText(QStringLiteral("role_name"), QStringLiteral("Role"), 60);
    for (const ModuleName &module : modulesWithPermissions()) dialog->addChoice(module.key, module.label, levels);
    dialog->addRemark(QStringLiteral("View: read, export, and print.\nView and edit: also add, change, and move records to their next step.\n"
                                     "Full: also archive, restore, delete, and cancel.\nA user sees the change when they open the next page."));
    openForm(dialog, &savedId);
}

void RolesPage::removeRole()
{
    const qint64 id = requireSelection();
    if (!id) return;
    if (QMessageBox::question(this, QStringLiteral("Delete role"), QStringLiteral("Delete the role %1? This cannot be undone.").arg(cell(RoleName))) != QMessageBox::Yes) return;
    QString error;
    if (!service.deleteRole(actorId, id, &error)) { reportFailure(QStringLiteral("Role"), error); return; }
    reload();
}

AccountsWidget::AccountsWidget(QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 18, 28, 18);
    auto *tabs = new QTabWidget(this);
    users = new UsersPage(tabs);
    roles = new RolesPage(tabs);
    tabs->addTab(users, QStringLiteral("Users"));
    tabs->addTab(roles, QStringLiteral("Roles && permissions"));
    layout->addWidget(tabs);
    connect(users, &RecordPage::connectionLost, this, &AccountsWidget::connectionLost);
    connect(roles, &RecordPage::connectionLost, this, &AccountsWidget::connectionLost);
    // The role names and the user counts depend on the other list.
    connect(tabs, &QTabWidget::currentChanged, this, [this] { if (DatabaseConnection::isOpen()) setDatabaseConnected(true); });
}

void AccountsWidget::setAdministrator(qint64 userId)
{
    users->setAdministrator(userId);
    roles->setAdministrator(userId);
}

void AccountsWidget::setDatabaseConnected(bool connected, const QString &message)
{
    users->setDatabaseConnected(connected, message);
    roles->setDatabaseConnected(connected, message);
}
