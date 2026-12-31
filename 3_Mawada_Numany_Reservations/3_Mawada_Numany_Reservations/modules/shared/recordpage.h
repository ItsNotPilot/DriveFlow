#pragma once

#include <QSqlQueryModel>
#include <QStringList>
#include <QWidget>
#include <functional>

class QFrame;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QSortFilterProxyModel;
class QTableView;

// Changes the style name of a label together with its text.
void setLabelState(QLabel *label, const QString &name, const QString &text);
// Read-only table used by history, alert, and report windows.
QTableView *readOnlyTable(QAbstractItemModel *model, QWidget *parent);
void setHeadings(QSqlQueryModel *model, const QStringList &headings);
void fetchEverything(QSqlQueryModel *model);

// Common page: heading, summary cards, alert line, filters, actions, and one table of records.
// The first column of the table must be the record ID. It stays hidden.
class RecordPage : public QWidget
{
    Q_OBJECT
public:
    RecordPage(const QString &title, const QString &subtitle, const QString &singular, const QString &plural, QWidget *parent = nullptr);
    void setDatabaseConnected(bool connected, const QString &message = QString());
    // Reloads the list and selects this record.
    void showRecord(qint64 id) { recordToSelect = id; reload(); }
    // Hides the actions the signed-in user may not use. A page allows everything until this is called.
    void setPermissions(bool edit, bool remove);

signals:
    void connectionLost();

protected:
    virtual bool loadRecords(QString *error) = 0;
    virtual void selectionChanged() {}

    QLabel *addMetric(const QString &caption);
    // Edit: add and change records. Remove: archive, delete, and cancel them.
    enum class Right { View, Edit, Remove };
    bool allowed(Right right) const;
    QPushButton *addAction(const QString &text, const std::function<void()> &action, Right right = Right::View, bool primary = false);
    void addAlert(const QString &buttonText, const std::function<void()> &action);
    void showAlert(const QString &text); // an empty text hides the line

    void reload();
    qint64 selectedId() const;
    qint64 requireSelection();
    QString cell(int column) const; // value in the selected row
    void selectAfterReload(qint64 id) { recordToSelect = id; }
    void reportFailure(const QString &title, const QString &error);
    // Message for an open form after a failed save. It reconnects when the connection has dropped.
    QString databaseFailure(const QString &message);

    QHBoxLayout *filters = nullptr;
    QHBoxLayout *body = nullptr;
    QTableView *table = nullptr;
    QSqlQueryModel *model = nullptr;
    QSortFilterProxyModel *proxy = nullptr;

private:
    void selectRecord(qint64 id);

    QString singular;
    QString plural;
    qint64 recordToSelect = 0;
    bool mayEdit = true;
    bool mayRemove = true;
    QList<QPair<QPushButton *, Right>> restricted;
    QHBoxLayout *metrics = nullptr;
    QHBoxLayout *actions = nullptr;
    QList<QLabel *> metricValues;
    QWidget *alertRow = nullptr;
    QLabel *alertText = nullptr;
    QLabel *connectionStatus = nullptr;
    QLabel *resultSummary = nullptr;
};
