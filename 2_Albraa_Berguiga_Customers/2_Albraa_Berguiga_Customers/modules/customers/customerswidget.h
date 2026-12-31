#pragma once

#include "customerrepository.h"
#include "customerservice.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QSortFilterProxyModel;
class QTableView;
class QrCard;
class QPushButton;

class CustomersWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit CustomersWidget(QWidget *parent = nullptr);
    void setDatabaseConnected(bool connected, const QString &message = QString());
    // Reloads the list and selects this record.
    void showRecord(qint64 id) { recordToSelect = id; reload(); }
    // Hides the actions the signed-in user may not use. The page allows everything until this is called.
    void setPermissions(bool edit, bool remove);
signals:
    void connectionLost();
private:
    void reportFailure(const QString &title, const QString &error);
    void reload();
    void reloadCountries();
    void editCustomer(qint64 id);
    void archiveCustomer();
    void checkLicence();
    void showHistory();
    void showAlerts();
    void exportProfile();
    void printProfile();
    qint64 selectedId() const;
    void selectRecord(qint64 id);
    void updateQrCard();
    qint64 requireSelection();

    CustomerRepository repository;
    CustomerService service;
    QLineEdit *search = nullptr;
    QComboBox *licence = nullptr;
    QComboBox *country = nullptr;
    QComboBox *activity = nullptr;
    QTableView *table = nullptr;
    QrCard *qrCard = nullptr;
    QPushButton *archive = nullptr; // becomes "Restore" for an archived customer
    QPushButton *addButton = nullptr;
    QPushButton *editButton = nullptr;
    bool mayEdit = true;
    bool mayRemove = true;
    qint64 recordToSelect = 0; // set after a save, so that the saved row is shown
    QSqlQueryModel *model = nullptr;
    QSortFilterProxyModel *proxy = nullptr;
    QLabel *connectionStatus = nullptr;
    QLabel *resultSummary = nullptr;
    QLabel *activeValue = nullptr;
    QLabel *expiringValue = nullptr;
    QLabel *expiredValue = nullptr;
    QWidget *alertRow = nullptr;
    QLabel *alertText = nullptr;
};
