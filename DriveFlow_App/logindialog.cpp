#include "logindialog.h"
#include "connection.h"
#include "modules/maintenance/formdialog.h"
#include "modules/shared/recordpage.h"

#include <QCheckBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent)
{
    setWindowTitle(QStringLiteral("DriveFlow | Sign in"));
    setFixedWidth(440);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(36, 32, 36, 26);
    layout->setSpacing(12);
    auto *brandRow = new QHBoxLayout;
    auto *mark = new QLabel(this);
    mark->setFixedSize(46, 46);
    mark->setPixmap(QIcon(QStringLiteral(":/icons/driveflow.png")).pixmap(QSize(46, 46), devicePixelRatioF()));
    auto *names = new QVBoxLayout;
    auto *brand = new QLabel(QStringLiteral("DriveFlow"), this);
    brand->setObjectName(QStringLiteral("sidebarBrand"));
    auto *subtitle = new QLabel(QStringLiteral("Fleet management"), this);
    subtitle->setObjectName(QStringLiteral("sidebarSubtitle"));
    names->addWidget(brand);
    names->addWidget(subtitle);
    brandRow->addWidget(mark);
    brandRow->addSpacing(10);
    brandRow->addLayout(names);
    brandRow->addStretch();
    layout->addLayout(brandRow);
    layout->addSpacing(10);

    form = new QWidget(this);
    auto *fields = new QVBoxLayout(form);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->setSpacing(8);
    username = new QLineEdit(form);
    username->setObjectName(QStringLiteral("login_username"));
    username->setMaxLength(40);
    password = new QLineEdit(form);
    password->setObjectName(QStringLiteral("login_password"));
    password->setMaxLength(128);
    password->setEchoMode(QLineEdit::Password);
    auto *usernameLabel = new QLabel(QStringLiteral("&Username"), form);
    usernameLabel->setBuddy(username);
    auto *passwordLabel = new QLabel(QStringLiteral("&Password"), form);
    passwordLabel->setBuddy(password);
    auto *reveal = new QCheckBox(QStringLiteral("Show password"), form);
    fields->addWidget(usernameLabel);
    fields->addWidget(username);
    fields->addWidget(passwordLabel);
    fields->addWidget(password);
    fields->addWidget(reveal);
    connect(reveal, &QCheckBox::toggled, this, [this](bool shown) { password->setEchoMode(shown ? QLineEdit::Normal : QLineEdit::Password); });
    layout->addWidget(form);

    notice = new QLabel(this);
    notice->setWordWrap(true);
    layout->addWidget(notice);
    errorLabel = new QLabel(this);
    errorLabel->setObjectName(QStringLiteral("fieldError"));
    errorLabel->setWordWrap(true);
    layout->addWidget(errorLabel);

    signInButton = new QPushButton(QStringLiteral("Sign in"), this);
    createButton = new QPushButton(QStringLiteral("Create the administrator account"), this);
    retryButton = new QPushButton(QStringLiteral("Try again"), this);
    for (QPushButton *button : {signInButton, createButton, retryButton}) {
        button->setObjectName(QStringLiteral("primaryButton"));
        layout->addWidget(button);
    }
    layout->addSpacing(6);
    connectionStatus = new QLabel(this);
    layout->addWidget(connectionStatus);
    connect(signInButton, &QPushButton::clicked, this, &LoginDialog::signIn);
    connect(createButton, &QPushButton::clicked, this, &LoginDialog::createAdministrator);
    connect(retryButton, &QPushButton::clicked, this, &LoginDialog::checkDatabase);
    checkDatabase();
}

void LoginDialog::showError(const QString &text)
{
    errorLabel->setText(text);
    errorLabel->setVisible(!text.isEmpty());
    adjustSize();
}

void LoginDialog::checkDatabase()
{
    QString error;
    bool exists = false;
    if (DatabaseConnection::isOpen() && !DatabaseConnection::isAlive()) DatabaseConnection::close();
    const bool connected = DatabaseConnection::open(&error);
    const bool ready = connected && repository.hasAdministrator(&exists, &error);
    form->setVisible(ready && exists);
    signInButton->setVisible(ready && exists);
    createButton->setVisible(ready && !exists);
    retryButton->setVisible(!ready);
    notice->setVisible(ready && !exists);
    notice->setText(QStringLiteral("No administrator exists yet. Create this account first. The administrator then adds the other users and gives them their roles."));
    for (QPushButton *button : {signInButton, createButton, retryButton}) button->setDefault(!button->isHidden());
    setLabelState(connectionStatus, connected ? QStringLiteral("sidebarConnected") : QStringLiteral("sidebarDisconnected"),
                  connected ? QStringLiteral("●  Connexion à Oracle réussie") : QStringLiteral("●  Oracle disconnected"));
    showError(ready ? QString() : error);
    if (ready && exists) (username->text().isEmpty() ? username : password)->setFocus();
}

void LoginDialog::signIn()
{
    if (username->text().trimmed().isEmpty() || password->text().isEmpty()) { showError(QStringLiteral("Enter your username and password.")); return; }
    QString error;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    const bool accepted = service.signIn(username->text(), password->text(), &signedIn, &error);
    QGuiApplication::restoreOverrideCursor();
    if (!accepted) {
        if (!DatabaseConnection::isAlive()) {
            DatabaseConnection::close();
            checkDatabase(); // reconnects when Oracle is back
            if (DatabaseConnection::isOpen()) showError(QStringLiteral("The connection to Oracle dropped and has been restored. Sign in again."));
            return;
        }
        password->clear();
        password->setFocus();
        showError(error);
        return;
    }
    showError(QString());
    if (signedIn.mustChangePassword && !changePassword(signedIn, true, this)) {
        password->clear();
        showError(QStringLiteral("Choose a new password to continue."));
        return;
    }
    signedIn.mustChangePassword = false;
    accept();
}

void LoginDialog::createAdministrator()
{
    QString created;
    FormDialog dialog(QStringLiteral("Create the administrator account"), QStringLiteral("Create account"), {}, [this, &created](const QVariantMap &values, FieldErrors *errors) {
        created = values.value("username").toString().toLower();
        return service.createFirstAdministrator(values, errors);
    }, this);
    dialog.addText(QStringLiteral("full_name"), QStringLiteral("Full name"), 120);
    dialog.addText(QStringLiteral("username"), QStringLiteral("Username"), 40, QStringLiteral("For example: admin"));
    dialog.addPassword(QStringLiteral("new_password"), QStringLiteral("Password"), QStringLiteral("At least %1 characters").arg(AccountService::MinimumPasswordLength));
    dialog.addPassword(QStringLiteral("confirm_password"), QStringLiteral("Repeat it"));
    dialog.addRemark(QStringLiteral("Keep this password safe. DriveFlow cannot show it again."));
    if (dialog.exec() == QDialog::Accepted) username->setText(created);
    checkDatabase();
}

bool changePassword(const UserSession &session, bool required, QWidget *parent)
{
    const AccountService service;
    FormDialog dialog(QStringLiteral("Change password  ·  ") + session.username, QStringLiteral("Save password"), {}, [&](const QVariantMap &values, FieldErrors *errors) {
        return service.changeOwnPassword(session, values, errors);
    }, parent);
    dialog.addPassword(QStringLiteral("current_password"), QStringLiteral("Current password"));
    dialog.addPassword(QStringLiteral("new_password"), QStringLiteral("New password"), QStringLiteral("At least %1 characters").arg(AccountService::MinimumPasswordLength));
    dialog.addPassword(QStringLiteral("confirm_password"), QStringLiteral("Repeat it"));
    if (required) dialog.addRemark(QStringLiteral("An administrator set your password. Choose your own to continue."));
    return dialog.exec() == QDialog::Accepted;
}
