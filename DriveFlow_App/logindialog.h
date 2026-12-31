#pragma once

#include "accountservice.h"

#include <QDialog>

class QLabel;
class QLineEdit;
class QPushButton;

// First window of the application. It closes with Accepted when a user has signed in.
class LoginDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);
    const UserSession &session() const { return signedIn; }

private:
    void checkDatabase(); // connects, then shows the sign-in form or the next thing to do
    void signIn();
    void createAdministrator();
    void showError(const QString &text);

    AccountService service;
    AccountRepository repository;
    UserSession signedIn;
    QWidget *form = nullptr;
    QLineEdit *username = nullptr;
    QLineEdit *password = nullptr;
    QLabel *notice = nullptr;
    QLabel *errorLabel = nullptr;
    QLabel *connectionStatus = nullptr;
    QPushButton *signInButton = nullptr;
    QPushButton *createButton = nullptr;
    QPushButton *retryButton = nullptr;
};

// Form for the signed-in user. required: the password was set by an administrator. Returns false when it was not changed.
bool changePassword(const UserSession &session, bool required, QWidget *parent);
