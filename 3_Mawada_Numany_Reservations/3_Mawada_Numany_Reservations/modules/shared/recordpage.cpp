#include "recordpage.h"
#include "connection.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QSqlQuery>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QVBoxLayout>

namespace {
// Windows draws cell text with wider margins than the default size hint allows for,
// which would cut off the end of every value.
class CellDelegate final : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        return QStyledItemDelegate::sizeHint(option, index) + QSize(16, 0);
    }

protected:
    // Amounts always show three decimals. The stored number is unchanged, so sorting still works.
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        const QVariant value = index.data();
        if (!value.isNull() && index.model()->headerData(index.column(), Qt::Horizontal).toString().endsWith(QStringLiteral("(TND)")))
            option->text = QString::number(value.toDouble(), 'f', 3);
    }
};
}

void setLabelState(QLabel *label, const QString &name, const QString &text)
{
    label->setObjectName(name);
    label->setText(text);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

QTableView *readOnlyTable(QAbstractItemModel *model, QWidget *parent)
{
    auto *view = new QTableView(parent);
    view->setModel(model);
    view->setItemDelegate(new CellDelegate(view));
    view->setAlternatingRowColors(true);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->verticalHeader()->hide();
    view->horizontalHeader()->setStretchLastSection(true);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    return view;
}

void setHeadings(QSqlQueryModel *model, const QStringList &headings)
{
    for (int i = 0; i < headings.size(); ++i) model->setHeaderData(i, Qt::Horizontal, headings.at(i));
}

void fetchEverything(QSqlQueryModel *model)
{
    // A model that never ran a query always answers that more rows are available.
    while (model->query().isActive() && model->canFetchMore()) model->fetchMore();
}

RecordPage::RecordPage(const QString &titleText, const QString &subtitleText, const QString &one, const QString &many, QWidget *parent)
    : QWidget(parent), singular(one), plural(many)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(16);

    auto *headingRow = new QHBoxLayout;
    auto *heading = new QVBoxLayout;
    auto *title = new QLabel(titleText, this);
    title->setObjectName(QStringLiteral("pageTitle"));
    auto *subtitle = new QLabel(subtitleText, this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    heading->addWidget(title);
    heading->addWidget(subtitle);
    headingRow->addLayout(heading);
    headingRow->addStretch();
    connectionStatus = new QLabel(this);
    headingRow->addWidget(connectionStatus, 0, Qt::AlignVCenter);
    root->addLayout(headingRow);

    metrics = new QHBoxLayout;
    metrics->setSpacing(12);
    root->addLayout(metrics);

    alertRow = new QWidget(this);
    auto *alertLayout = new QHBoxLayout(alertRow);
    alertLayout->setContentsMargins(0, 0, 0, 0);
    alertText = new QLabel(alertRow);
    alertText->setObjectName(QStringLiteral("warning"));
    alertLayout->addWidget(alertText, 1);
    alertRow->hide();
    root->addWidget(alertRow);

    filters = new QHBoxLayout;
    root->addLayout(filters);
    actions = new QHBoxLayout;
    actions->addStretch();
    auto *refresh = new QPushButton(QStringLiteral("Refresh"), this);
    actions->addWidget(refresh);
    connect(refresh, &QPushButton::clicked, this, &RecordPage::reload);
    root->addLayout(actions);

    table = new QTableView(this);
    table->setItemDelegate(new CellDelegate(table));
    table->setAlternatingRowColors(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->verticalHeader()->hide();
    model = new QSqlQueryModel(this);
    proxy = new QSortFilterProxyModel(this);
    proxy->setSourceModel(model);
    proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
    table->setModel(proxy);
    table->horizontalHeader()->setSortIndicator(-1, Qt::AscendingOrder); // keep the order given by Oracle
    table->setSortingEnabled(true);
    resultSummary = new QLabel(this);
    resultSummary->setObjectName(QStringLiteral("muted"));
    auto *records = new QVBoxLayout;
    records->setSpacing(8);
    records->addWidget(table, 1);
    records->addWidget(resultSummary);
    body = new QHBoxLayout;
    body->setSpacing(12);
    body->addLayout(records, 1);
    root->addLayout(body, 1);
    connect(table->selectionModel(), &QItemSelectionModel::currentChanged, this, [this] { selectionChanged(); });
}

QLabel *RecordPage::addMetric(const QString &caption)
{
    auto *frame = new QFrame(this);
    frame->setObjectName(QStringLiteral("metricCard"));
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    auto *label = new QLabel(caption, frame);
    label->setObjectName(QStringLiteral("metricCaption"));
    auto *value = new QLabel(QStringLiteral("—"), frame);
    value->setObjectName(QStringLiteral("metricValue"));
    layout->addWidget(label);
    layout->addWidget(value);
    metrics->addWidget(frame);
    metricValues.append(value);
    return value;
}

QPushButton *RecordPage::addAction(const QString &text, const std::function<void()> &action, Right right, bool primary)
{
    auto *button = new QPushButton(text, this);
    if (primary) button->setObjectName(QStringLiteral("primaryButton"));
    actions->insertWidget(actions->count() - 2, button); // before the stretch and Refresh
    connect(button, &QPushButton::clicked, this, [this, action, right] { if (allowed(right)) action(); });
    restricted.append(qMakePair(button, right));
    return button;
}

bool RecordPage::allowed(Right right) const
{
    return right == Right::View || (right == Right::Edit ? mayEdit : mayRemove);
}

void RecordPage::setPermissions(bool edit, bool remove)
{
    mayEdit = edit;
    mayRemove = remove;
    for (const auto &[button, right] : std::as_const(restricted)) button->setVisible(allowed(right));
}

void RecordPage::addAlert(const QString &buttonText, const std::function<void()> &action)
{
    auto *button = new QPushButton(buttonText, alertRow);
    alertRow->layout()->addWidget(button);
    connect(button, &QPushButton::clicked, this, action);
}

void RecordPage::showAlert(const QString &text)
{
    alertText->setText(text);
    alertRow->setVisible(!text.isEmpty());
}

qint64 RecordPage::selectedId() const
{
    const QModelIndex current = table->currentIndex();
    return current.isValid() ? current.siblingAtColumn(0).data().toLongLong() : 0;
}

qint64 RecordPage::requireSelection()
{
    const qint64 id = selectedId();
    if (!id) QMessageBox::information(this, QStringLiteral("Nothing selected"), QStringLiteral("Choose a %1 row first.").arg(singular));
    return id;
}

QString RecordPage::cell(int column) const
{
    const QModelIndex current = table->currentIndex();
    return current.isValid() ? current.siblingAtColumn(column).data().toString() : QString();
}

void RecordPage::selectRecord(qint64 id)
{
    for (int row = 0; id && row < proxy->rowCount(); ++row) {
        if (proxy->index(row, 0).data().toLongLong() != id) continue;
        table->setCurrentIndex(proxy->index(row, 1));
        break;
    }
    selectionChanged();
}

void RecordPage::reportFailure(const QString &title, const QString &error)
{
    if (!DatabaseConnection::isAlive()) { emit connectionLost(); return; }
    QMessageBox::warning(this, title, error);
    reload();
}

QString RecordPage::databaseFailure(const QString &message)
{
    if (DatabaseConnection::isAlive()) return message;
    model->clear();
    DatabaseConnection::close();
    return DatabaseConnection::open()
        ? QStringLiteral("The connection to Oracle dropped and has been restored. Click Save again.")
        : QStringLiteral("Oracle is not reachable. Your entries are kept: check that Oracle is running, then click Save again.");
}

void RecordPage::setDatabaseConnected(bool connected, const QString &message)
{
    setLabelState(connectionStatus, connected ? QStringLiteral("connectionOk") : QStringLiteral("connectionOff"),
                  connected ? QStringLiteral("Oracle · ") + DatabaseConnection::userName() : QStringLiteral("DATABASE OFFLINE"));
    connectionStatus->setToolTip(message);
    if (connected) { reload(); return; }
    model->clear();
    selectionChanged();
    for (QLabel *value : std::as_const(metricValues)) value->setText(QStringLiteral("—"));
    showAlert(QString());
    resultSummary->setText(QStringLiteral("Connect to Oracle to load %1.").arg(plural));
}

void RecordPage::reload()
{
    if (!DatabaseConnection::isOpen()) { setDatabaseConnected(false); return; }
    const qint64 keep = recordToSelect ? recordToSelect : selectedId();
    recordToSelect = 0;
    QString error;
    if (!loadRecords(&error)) {
        selectionChanged();
        resultSummary->setText(error);
        if (!DatabaseConnection::isAlive()) emit connectionLost();
        return;
    }
    fetchEverything(model); // so that sorting and the count cover every row
    selectRecord(keep);
    table->setColumnHidden(0, true);
    table->resizeColumnsToContents();
    const int count = model->rowCount();
    resultSummary->setText(count ? QStringLiteral("%1 %2 shown").arg(count).arg(count == 1 ? singular : plural)
                                 : QStringLiteral("No %1 match these filters.").arg(plural));
}
