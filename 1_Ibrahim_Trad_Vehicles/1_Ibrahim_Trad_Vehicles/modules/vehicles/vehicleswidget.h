#pragma once

#include <QWidget>
#include <QString>
#include "vehiclerepository.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QSortFilterProxyModel;
class QSpinBox;
class QrCard;
class QPushButton;
class QTableView;

class VehiclesWidget final : public QWidget
{
    Q_OBJECT
public:
    explicit VehiclesWidget(QWidget *parent = nullptr);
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
    void editVehicle(qint64 id);
    void archiveVehicle();
    void checkAvailability();
    void showHistory();
    void exportPdf();
    void exportDossier();
    void chooseSortOrder();
    void clearFilters();
    void reloadYears();
    qint64 selectedId() const;
    void selectRecord(qint64 id);
    void updateQrCard();
    VehicleRepository repository;
    QLineEdit *search = nullptr;
    QComboBox *category = nullptr;
    QComboBox *condition = nullptr;
    QComboBox *activity = nullptr;
    QComboBox *fuel = nullptr;
    QComboBox *transmission = nullptr;
    QComboBox *yearFrom = nullptr;
    QComboBox *yearTo = nullptr;
    QComboBox *seats = nullptr;
    QSpinBox *maximumRate = nullptr;
    QList<QPair<QString, bool>> sortOrder;
    QTableView *table = nullptr;
    QrCard *qrCard = nullptr;
    QPushButton *archive = nullptr; // becomes "Restore" for an archived vehicle
    QPushButton *addButton = nullptr;
    QPushButton *editButton = nullptr;
    bool mayEdit = true;
    bool mayRemove = true;
    qint64 recordToSelect = 0; // set after a save, so that the saved row is shown
    QSqlQueryModel *model = nullptr;
    QSortFilterProxyModel *proxy = nullptr;
    QLabel *connectionStatus = nullptr;
    QLabel *resultSummary = nullptr;
    QLabel *totalValue = nullptr;
    QLabel *operationalValue = nullptr;
    QLabel *serviceValue = nullptr;
};
