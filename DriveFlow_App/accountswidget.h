#pragma once

#include "accountservice.h"
#include "modules/maintenance/formdialog.h"
#include "modules/shared/recordpage.h"

class QComboBox;
class QLineEdit;
class QTabWidget;

// What the Users and Roles lists share.
class AccountPage : public RecordPage
{
    Q_OBJECT
public:
    using RecordPage::RecordPage;
    void setAdministrator(qint64 userId) { actorId = userId; }

protected:
    // Shows a form, then reloads the list and selects the saved record.
    void openForm(FormDialog *dialog, const qint64 *savedId);
    FormDialog::SaveAction guarded(const FormDialog::SaveAction &action);

    AccountRepository repository;
    AccountService service;
    qint64 actorId = 0;
};

class UsersPage final : public AccountPage
{
    Q_OBJECT
public:
    explicit UsersPage(QWidget *parent = nullptr);

protected:
    bool loadRecords(QString *error) override;
    void selectionChanged() override;

private:
    void edit(qint64 id);
    void resetPassword();
    void toggleActive();

    QLineEdit *search = nullptr;
    QComboBox *activeFilter = nullptr;
    QPushButton *activeButton = nullptr;
};

class RolesPage final : public AccountPage
{
    Q_OBJECT
public:
    explicit RolesPage(QWidget *parent = nullptr);

protected:
    bool loadRecords(QString *error) override;

private:
    void edit(qint64 id);
    void removeRole();
};

// Administrator page: users, and the permissions of each role.
class AccountsWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit AccountsWidget(QWidget *parent = nullptr);
    void setAdministrator(qint64 userId);
    void setDatabaseConnected(bool connected, const QString &message = QString());

signals:
    void connectionLost();

private:
    UsersPage *users = nullptr;
    RolesPage *roles = nullptr;
};
