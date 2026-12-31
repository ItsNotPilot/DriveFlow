#include "vehicleswidget.h"
#include "connection.h"
#include "formerrors.h"
#include "qrcard.h"
#include "vehicledossier.h"
#include "vehiclevalidator.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFrame>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPdfWriter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSpinBox>
#include <QSqlQueryModel>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTabWidget>
#include <QTextDocument>
#include <QVBoxLayout>
#include <functional>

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
};

QComboBox *filterBox(const QString &all,const QStringList &values,QWidget *parent)
{
    auto *box=new QComboBox(parent); box->addItem(all,QStringLiteral("ALL"));
    for(const QString &value:values)box->addItem(value,value);
    return box;
}

QFrame *metricCard(const QString &caption, QLabel **value, QWidget *parent)
{
    auto *frame=new QFrame(parent); frame->setObjectName(QStringLiteral("metricCard"));
    auto *layout=new QVBoxLayout(frame); layout->setContentsMargins(16,12,16,12);
    auto *label=new QLabel(caption,frame); label->setObjectName(QStringLiteral("metricCaption"));
    *value=new QLabel(QStringLiteral("—"),frame); (*value)->setObjectName(QStringLiteral("metricValue"));
    layout->addWidget(label); layout->addWidget(*value); return frame;
}

// Stores the values; on failure fills the message and, when known, the field at fault.
using SaveAction=std::function<bool(const QVariantMap &values,QString *field,QString *error)>;

// The dialog closes only once the save succeeded, so a rejected entry is never lost.
bool vehicleDialog(QWidget *parent,qint64 id,const QVariantMap &current,const SaveAction &saveAction)
{
    QDialog dialog(parent); dialog.setWindowTitle(current.isEmpty()?QStringLiteral("Add vehicle"):QStringLiteral("Edit vehicle")); dialog.setMinimumWidth(700);
    auto *layout=new QVBoxLayout(&dialog); auto *title=new QLabel(dialog.windowTitle(),&dialog); title->setObjectName(QStringLiteral("dialogTitle")); layout->addWidget(title);
    FormErrors errors(&dialog); auto *form=new QFormLayout;
    auto *registration=new QLineEdit(current.value("registration_no").toString(),&dialog); registration->setPlaceholderText(QStringLiteral("TN-0000")); registration->setMaxLength(24);
    auto *make=new QLineEdit(current.value("make").toString(),&dialog); make->setMaxLength(80); auto *model=new QLineEdit(current.value("model").toString(),&dialog); model->setMaxLength(100);
    auto *category=new QComboBox(&dialog); category->addItems({"ECONOMY","COMPACT","SEDAN","SUV","VAN","LUXURY","OTHER"}); category->setCurrentText(current.value("category").toString().isEmpty()?QStringLiteral("ECONOMY"):current.value("category").toString());
    auto *year=new QSpinBox(&dialog); year->setRange(1950,2100); year->setValue(current.value("model_year").toInt()?current.value("model_year").toInt():QDate::currentDate().year());
    auto *rate=new QDoubleSpinBox(&dialog); rate->setRange(0,1000000); rate->setDecimals(3); rate->setSuffix(QStringLiteral(" TND/day")); rate->setValue(current.value("daily_rate").toDouble());
    auto *mileage=new QSpinBox(&dialog); mileage->setRange(0,100000000); mileage->setValue(current.value("mileage_km").toInt());
    auto *fuel=new QComboBox(&dialog); fuel->addItems({"PETROL","DIESEL","HYBRID","ELECTRIC","OTHER"}); fuel->setCurrentText(current.value("fuel_type").toString().isEmpty()?QStringLiteral("PETROL"):current.value("fuel_type").toString());
    auto *transmission=new QComboBox(&dialog); transmission->addItems({"MANUAL","AUTOMATIC","OTHER"}); transmission->setCurrentText(current.value("transmission").toString().isEmpty()?QStringLiteral("MANUAL"):current.value("transmission").toString());
    auto *seats=new QSpinBox(&dialog); seats->setRange(1,99); seats->setValue(current.value("seat_count").toInt()?current.value("seat_count").toInt():5);
    auto *state=new QComboBox(&dialog); state->addItems({"OPERATIONAL","OUT_OF_SERVICE","UNDER_MAINTENANCE"}); state->setCurrentText(current.value("condition_status").toString().isEmpty()?QStringLiteral("OPERATIONAL"):current.value("condition_status").toString());
    for(QAbstractSpinBox *box:std::initializer_list<QAbstractSpinBox*>{year,rate,mileage,seats})box->setButtonSymbols(QAbstractSpinBox::NoButtons); // the dark theme leaves the arrows blank
    auto *description=new QPlainTextEdit(&dialog); description->setMaximumHeight(80); description->setPlainText(current.value("description").toString());
    form->addRow(QStringLiteral("Registration"),errors.wrap(QStringLiteral("registration_no"),registration)); form->addRow(QStringLiteral("Make"),errors.wrap(QStringLiteral("make"),make)); form->addRow(QStringLiteral("Model"),errors.wrap(QStringLiteral("model"),model)); form->addRow(QStringLiteral("Category"),category);
    form->addRow(QStringLiteral("Model year"),errors.wrap(QStringLiteral("model_year"),year)); form->addRow(QStringLiteral("Daily rate"),errors.wrap(QStringLiteral("daily_rate"),rate)); form->addRow(QStringLiteral("Mileage (km)"),errors.wrap(QStringLiteral("mileage_km"),mileage)); form->addRow(QStringLiteral("Fuel"),fuel);
    form->addRow(QStringLiteral("Transmission"),transmission); form->addRow(QStringLiteral("Seats"),errors.wrap(QStringLiteral("seat_count"),seats)); form->addRow(QStringLiteral("Condition"),state); form->addRow(QStringLiteral("Description"),errors.wrap(QStringLiteral("description"),description)); 
    auto *card=new QrCard(QStringLiteral("The QR code is created when the vehicle is saved."),&dialog);
    if(id)card->showRecord(QrCard::reference(QStringLiteral("VEHICLE"),id),current.value("registration_no").toString());
    auto *body=new QHBoxLayout; body->setSpacing(16); body->addWidget(card,0,Qt::AlignTop); form->setVerticalSpacing(6); body->addLayout(form,1); layout->addLayout(body); layout->addWidget(errors.generalLabel());
    auto *buttons=new QHBoxLayout; buttons->addStretch(); auto *cancel=new QPushButton(QStringLiteral("Cancel"),&dialog); auto *save=new QPushButton(QStringLiteral("Save vehicle"),&dialog); save->setObjectName(QStringLiteral("primaryButton")); buttons->addWidget(cancel); buttons->addWidget(save); layout->addLayout(buttons);
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    cancel->setAutoDefault(false); save->setDefault(true);
    const auto values=[=]{return QVariantMap{{"registration_no",registration->text().simplified().toUpper()},{"make",make->text().simplified()},{"model",model->text().simplified()},{"category",category->currentText()},{"model_year",year->value()},{"daily_rate",rate->value()},{"mileage_km",mileage->value()},{"fuel_type",fuel->currentText()},{"transmission",transmission->currentText()},{"seat_count",seats->value()},{"condition_status",state->currentText()},{"description",description->toPlainText().trimmed()}};};
    QObject::connect(save,&QPushButton::clicked,&dialog,[&]{
        const QVariantMap entered=values();
        FieldErrors found=VehicleValidator::validate(entered);
        if(found.isEmpty()){
            QString field,error;
            if(saveAction(entered,&field,&error)){dialog.accept();return;}
            found.insert(field,error);
        }
        errors.show(found);
    });
    return dialog.exec()==QDialog::Accepted;
}

QTableView *historyView(QSqlQueryModel *model,QWidget *parent)
{
    auto *view=new QTableView(parent); view->setModel(model); view->setItemDelegate(new CellDelegate(view)); view->setAlternatingRowColors(true); view->setEditTriggers(QAbstractItemView::NoEditTriggers); view->setSelectionBehavior(QAbstractItemView::SelectRows); view->horizontalHeader()->setStretchLastSection(true); view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); return view;
}
// Says what will happen before it happens; Cancel is the default answer.
bool confirmRemoval(QWidget *parent, const QString &name, const QString &history)
{
    QMessageBox box(parent);
    box.setIcon(history.isEmpty() ? QMessageBox::Warning : QMessageBox::Question);
    box.setWindowTitle(history.isEmpty() ? QStringLiteral("Delete permanently") : QStringLiteral("Archive"));
    box.setText(history.isEmpty()
        ? QStringLiteral("Permanently delete %1?\nThis cannot be undone.").arg(name)
        : QStringLiteral("%1 cannot be deleted because of its history: %2.\n\nArchive instead? The history is kept, and the record moves to the Archived list, where it can be restored.").arg(name, history));
    QPushButton *confirm = box.addButton(history.isEmpty() ? QStringLiteral("Delete") : QStringLiteral("Archive"), QMessageBox::AcceptRole);
    box.setDefaultButton(box.addButton(QMessageBox::Cancel));
    box.exec();
    return box.clickedButton() == confirm;
}
}

VehiclesWidget::VehiclesWidget(QWidget *parent) : QWidget(parent)
{
    auto *root=new QVBoxLayout(this); root->setContentsMargins(28,24,28,24); root->setSpacing(16);
    auto *headingRow=new QHBoxLayout; auto *heading=new QVBoxLayout;
    auto *title=new QLabel(QStringLiteral("Vehicles & Fleet"),this); title->setObjectName(QStringLiteral("pageTitle"));
    auto *subtitle=new QLabel(QStringLiteral("Manage fleet records, condition, and rental availability."),this); subtitle->setObjectName(QStringLiteral("subtitle")); heading->addWidget(title); heading->addWidget(subtitle); headingRow->addLayout(heading); headingRow->addStretch();
    connectionStatus=new QLabel(this); connectionStatus->setObjectName(QStringLiteral("muted")); headingRow->addWidget(connectionStatus,0,Qt::AlignVCenter); root->addLayout(headingRow);

    auto *metrics=new QHBoxLayout; metrics->setSpacing(12); metrics->addWidget(metricCard(QStringLiteral("FLEET SIZE"),&totalValue,this)); metrics->addWidget(metricCard(QStringLiteral("OPERATIONAL"),&operationalValue,this)); metrics->addWidget(metricCard(QStringLiteral("SERVICE / OFFLINE"),&serviceValue,this)); root->addLayout(metrics);
    auto *filters=new QHBoxLayout; search=new QLineEdit(this); search->setPlaceholderText(QStringLiteral("Search registration, make, or model")); search->setClearButtonEnabled(true); search->setMinimumWidth(260);
    category=filterBox(QStringLiteral("All categories"),{"ECONOMY","COMPACT","SEDAN","SUV","VAN","LUXURY","OTHER"},this);
    condition=filterBox(QStringLiteral("All conditions"),{"OPERATIONAL","OUT_OF_SERVICE","UNDER_MAINTENANCE"},this);
    activity=new QComboBox(this); activity->addItem(QStringLiteral("Active fleet"),"Y"); activity->addItem(QStringLiteral("Archived"),"N"); activity->addItem(QStringLiteral("All records"),"ALL");
    filters->addWidget(search,1); filters->addWidget(category); filters->addWidget(condition); filters->addWidget(activity); root->addLayout(filters);

    auto *details=new QHBoxLayout; details->setSpacing(8);
    fuel=filterBox(QStringLiteral("All fuels"),{"PETROL","DIESEL","HYBRID","ELECTRIC","OTHER"},this);
    transmission=filterBox(QStringLiteral("All transmissions"),{"MANUAL","AUTOMATIC","OTHER"},this);
    yearFrom=new QComboBox(this); yearFrom->addItem(QStringLiteral("From year"),0);
    yearTo=new QComboBox(this); yearTo->addItem(QStringLiteral("To year"),0);
    seats=new QComboBox(this); seats->addItem(QStringLiteral("Any seats"),0); for(int count:{2,4,5,7,9})seats->addItem(QStringLiteral("%1+ seats").arg(count),count);
    maximumRate=new QSpinBox(this); maximumRate->setRange(0,1000000); maximumRate->setButtonSymbols(QAbstractSpinBox::NoButtons); maximumRate->setSpecialValueText(QStringLiteral("Any daily rate")); maximumRate->setPrefix(QStringLiteral("Max ")); maximumRate->setSuffix(QStringLiteral(" TND")); maximumRate->setToolTip(QStringLiteral("Highest daily rate. Enter 0 for any rate."));
    auto *sort=new QPushButton(QStringLiteral("Sort by..."),this); auto *clear=new QPushButton(QStringLiteral("Clear filters"),this);
    details->addWidget(fuel); details->addWidget(transmission); details->addWidget(yearFrom); details->addWidget(yearTo); details->addWidget(seats); details->addWidget(maximumRate); details->addStretch(); details->addWidget(sort); details->addWidget(clear); root->addLayout(details);
    for(QComboBox *box:{fuel,transmission,yearFrom,yearTo,seats})connect(box,&QComboBox::currentIndexChanged,this,&VehiclesWidget::reload);
    connect(maximumRate,&QSpinBox::valueChanged,this,&VehiclesWidget::reload); connect(sort,&QPushButton::clicked,this,&VehiclesWidget::chooseSortOrder); connect(clear,&QPushButton::clicked,this,&VehiclesWidget::clearFilters);

    auto *actions=new QHBoxLayout; addButton=new QPushButton(QStringLiteral("+ Add vehicle"),this); auto *add=addButton; add->setObjectName(QStringLiteral("primaryButton")); editButton=new QPushButton(QStringLiteral("Edit"),this); auto *edit=editButton;
    archive=new QPushButton(QStringLiteral("Delete / archive"),this); auto *dates=new QPushButton(QStringLiteral("Check dates"),this); auto *history=new QPushButton(QStringLiteral("History"),this); auto *dossier=new QPushButton(QStringLiteral("Dossier && QR"),this); auto *pdf=new QPushButton(QStringLiteral("Export PDF"),this); auto *refresh=new QPushButton(QStringLiteral("Refresh"),this);
    actions->addWidget(add); actions->addWidget(edit); actions->addWidget(archive); actions->addWidget(dates); actions->addWidget(history); actions->addWidget(dossier); actions->addWidget(pdf); connect(dossier,&QPushButton::clicked,this,&VehiclesWidget::exportDossier); actions->addStretch(); actions->addWidget(refresh); root->addLayout(actions);

    table=new QTableView(this); table->setItemDelegate(new CellDelegate(table)); table->setAlternatingRowColors(true); table->setSelectionBehavior(QAbstractItemView::SelectRows); table->setSelectionMode(QAbstractItemView::SingleSelection); table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->verticalHeader()->hide(); table->setSortingEnabled(true);
    model=new QSqlQueryModel(this); proxy=new QSortFilterProxyModel(this); proxy->setSourceModel(model); proxy->setSortCaseSensitivity(Qt::CaseInsensitive); table->setModel(proxy); table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder); 
    auto *body=new QHBoxLayout; body->setSpacing(12); auto *records=new QVBoxLayout; records->setSpacing(8); records->addWidget(table,1);
    qrCard=new QrCard(QStringLiteral("Select a vehicle to see its QR code."),this); body->addLayout(records,1); body->addWidget(qrCard,0,Qt::AlignTop); root->addLayout(body,1);
    connect(table->selectionModel(),&QItemSelectionModel::currentChanged,this,&VehiclesWidget::updateQrCard);
    resultSummary=new QLabel(this); resultSummary->setObjectName(QStringLiteral("muted")); records->addWidget(resultSummary);
    connect(search,&QLineEdit::textChanged,this,&VehiclesWidget::reload); connect(category,&QComboBox::currentIndexChanged,this,&VehiclesWidget::reload); connect(condition,&QComboBox::currentIndexChanged,this,&VehiclesWidget::reload); connect(activity,qOverload<int>(&QComboBox::currentIndexChanged),this,&VehiclesWidget::reload);
    connect(refresh,&QPushButton::clicked,this,&VehiclesWidget::reload); connect(add,&QPushButton::clicked,this,[this]{editVehicle(0);});
    connect(edit,&QPushButton::clicked,this,[this]{const qint64 id=selectedId();if(!id)QMessageBox::information(this,QStringLiteral("Select a vehicle"),QStringLiteral("Choose a vehicle row first."));else editVehicle(id);});
    connect(archive,&QPushButton::clicked,this,&VehiclesWidget::archiveVehicle); connect(dates,&QPushButton::clicked,this,&VehiclesWidget::checkAvailability); connect(history,&QPushButton::clicked,this,&VehiclesWidget::showHistory); connect(pdf,&QPushButton::clicked,this,&VehiclesWidget::exportPdf); connect(table,&QTableView::doubleClicked,this,[this]{const qint64 id=selectedId();if(id)editVehicle(id);});
    reload();
}

qint64 VehiclesWidget::selectedId() const
{
    const QModelIndex current=table->currentIndex(); if(!current.isValid())return 0;
    const QModelIndex source=proxy->mapToSource(current);
    return source.sibling(source.row(),0).data().toLongLong();
}

void VehiclesWidget::selectRecord(qint64 id)
{
    for(int row=0;id&&row<proxy->rowCount();++row)
        if(proxy->index(row,0).data().toLongLong()==id){table->setCurrentIndex(proxy->index(row,1));break;}
    updateQrCard();
}

void VehiclesWidget::updateQrCard()
{
    const qint64 id=selectedId();
    const bool archived=id&&table->currentIndex().siblingAtColumn(12).data().toString()==QStringLiteral("N");
    archive->setText(archived?QStringLiteral("Restore"):QStringLiteral("Delete / archive"));
    if(!id){qrCard->clear();return;}
    qrCard->showRecord(QrCard::reference(QStringLiteral("VEHICLE"),id),table->currentIndex().siblingAtColumn(1).data().toString());
}

void VehiclesWidget::reportFailure(const QString &title,const QString &error)
{
    if(!DatabaseConnection::isAlive()){emit connectionLost();return;}
    QMessageBox::warning(this,title,error);
}

void VehiclesWidget::reload()
{
    if(!DatabaseConnection::isOpen()){connectionStatus->setObjectName(QStringLiteral("connectionOff"));connectionStatus->setText(QStringLiteral("DATABASE OFFLINE"));connectionStatus->style()->unpolish(connectionStatus);connectionStatus->style()->polish(connectionStatus);model->clear();updateQrCard();totalValue->setText(QStringLiteral("—"));operationalValue->setText(QStringLiteral("—"));serviceValue->setText(QStringLiteral("—"));resultSummary->setText(QStringLiteral("Connect to Oracle to load fleet records."));return;}
    QString error;
    connectionStatus->setObjectName(QStringLiteral("connectionOk"));connectionStatus->setText(QStringLiteral("Oracle · ")+DatabaseConnection::userName());connectionStatus->style()->unpolish(connectionStatus);connectionStatus->style()->polish(connectionStatus);
    reloadYears();
    VehicleFilters filters;
    filters.search=search->text(); filters.category=category->currentData().toString(); filters.condition=condition->currentData().toString(); filters.activity=activity->currentData().toString();
    filters.fuel=fuel->currentData().toString(); filters.transmission=transmission->currentData().toString(); filters.yearFrom=yearFrom->currentData().toInt(); filters.yearTo=yearTo->currentData().toInt();
    filters.minimumSeats=seats->currentData().toInt(); filters.maximumRate=maximumRate->value(); filters.sortOrder=sortOrder;
    const qint64 keep=recordToSelect?recordToSelect:selectedId(); recordToSelect=0;
    if(!repository.load(model,filters,&error)){updateQrCard();resultSummary->setText(error);if(!DatabaseConnection::isAlive())emit connectionLost();return;}
    while(model->canFetchMore())model->fetchMore(); // so that sorting, counting, and the PDF cover every row
    selectRecord(keep);
    table->setColumnHidden(0,true); table->resizeColumnsToContents(); resultSummary->setText(model->rowCount()?QStringLiteral("%1 %2 shown").arg(model->rowCount()).arg(model->rowCount()==1?QStringLiteral("vehicle"):QStringLiteral("vehicles")):QStringLiteral("No vehicles match these filters. Add a vehicle to begin."));
    int total=0,operational=0,service=0; if(repository.summary(&total,&operational,&service,&error)){totalValue->setText(QString::number(total));operationalValue->setText(QString::number(operational));serviceValue->setText(QString::number(service));}
}

void VehiclesWidget::setDatabaseConnected(bool connected, const QString &message)
{
    if (!connected) {
        if (model) model->clear();
        updateQrCard();
        connectionStatus->setObjectName(QStringLiteral("connectionOff"));
        connectionStatus->setText(QStringLiteral("DATABASE OFFLINE"));
        connectionStatus->setToolTip(message);
        totalValue->setText(QStringLiteral("—"));
        operationalValue->setText(QStringLiteral("—"));
        serviceValue->setText(QStringLiteral("—"));
        resultSummary->setText(QStringLiteral("Connect to Oracle to load fleet records."));
    } else {
        connectionStatus->setObjectName(QStringLiteral("connectionOk"));
        connectionStatus->setText(QStringLiteral("Oracle · ")+DatabaseConnection::userName());
        connectionStatus->setToolTip(QString());
        reload();
    }
    connectionStatus->style()->unpolish(connectionStatus);
    connectionStatus->style()->polish(connectionStatus);
}

void VehiclesWidget::setPermissions(bool edit,bool remove)
{
    mayEdit=edit; mayRemove=remove;
    addButton->setVisible(edit); editButton->setVisible(edit); archive->setVisible(remove);
}

void VehiclesWidget::editVehicle(qint64 id)
{
    if(!mayEdit)return;
    QString error;
    const QVariantMap current=id?repository.find(id,&error):QVariantMap();
    if(id&&current.isEmpty()){reportFailure(QStringLiteral("Vehicle"),error);if(DatabaseConnection::isOpen())reload();return;}
    qint64 savedId=0; QVariantMap values;
    const bool saved=vehicleDialog(this,id,current,[&](const QVariantMap &entered,QString *field,QString *message){
        if(repository.save(entered,id,message,&savedId,field)){values=entered;return true;}
        if(!DatabaseConnection::isAlive()){
            model->clear(); DatabaseConnection::close();
            *message=DatabaseConnection::open()?QStringLiteral("The connection to Oracle dropped and has been restored. Click Save again."):QStringLiteral("Oracle is not reachable. Your entries are kept: check that Oracle is running, then click Save again.");
        }
        return false;
    });
    if(!DatabaseConnection::isOpen()){emit connectionLost();return;}
    recordToSelect=saved?savedId:id;
    reload();
    if(!saved)return;
    if(id==0){
        QVariantMap dossier=values;
        dossier.insert(QStringLiteral("is_active"),QStringLiteral("Y"));
        QString pdfPath,qrPath,exportError;
        if(VehicleDossier::create(savedId,dossier,&pdfPath,&qrPath,&exportError)){
            QMessageBox::information(this,QStringLiteral("Vehicle added"),
                QStringLiteral("The vehicle was saved. Its dossier PDF and QR code were created in Desktop/DriveFlow/Vehicle Dossiers.\n\nPDF: %1\nQR: %2")
                    .arg(pdfPath,qrPath));
        }else{
            QMessageBox::warning(this,QStringLiteral("Vehicle added"),
                QStringLiteral("The vehicle was saved, but the dossier files could not be generated.\n%1").arg(exportError));
        }
    }
}

void VehiclesWidget::archiveVehicle()
{
    if(!mayRemove)return;
    const qint64 id=selectedId();if(!id){QMessageBox::information(this,QStringLiteral("Select a vehicle"),QStringLiteral("Choose a vehicle row first."));return;}
    QString findError; const QVariantMap vehicle=repository.find(id,&findError);
    if(vehicle.isEmpty()){reportFailure(QStringLiteral("Vehicle"),findError);if(DatabaseConnection::isOpen())reload();return;}
    if(vehicle.value("is_active").toString()==QStringLiteral("N")){
        if(QMessageBox::question(this,QStringLiteral("Restore vehicle"),QStringLiteral("%1 is archived. Return it to the active fleet?").arg(vehicle.value("registration_no").toString()))!=QMessageBox::Yes)return;
        if(!repository.restore(id,&findError))reportFailure(QStringLiteral("Vehicle"),findError);else QMessageBox::information(this,QStringLiteral("Vehicle"),QStringLiteral("Vehicle restored."));
        if(DatabaseConnection::isOpen())reload();
        return;
    }
    const int records=repository.historyCount(id,&findError);
    if(records<0){reportFailure(QStringLiteral("Vehicle"),findError);return;}
    const QString history=records==0?QString():QStringLiteral("%1 %2 (reservations, maintenance, or incidents)").arg(records).arg(records==1?QStringLiteral("record"):QStringLiteral("records"));
    if(!confirmRemoval(this,vehicle.value("registration_no").toString(),history))return;
    QString message,error;if(!repository.archiveOrDelete(id,&message,&error)){reportFailure(QStringLiteral("Vehicle"),error);if(DatabaseConnection::isOpen())reload();}else{QMessageBox::information(this,QStringLiteral("Vehicle"),message);reload();}
}

void VehiclesWidget::checkAvailability()
{
    const qint64 id=selectedId();if(!id){QMessageBox::information(this,QStringLiteral("Select a vehicle"),QStringLiteral("Choose a vehicle row first."));return;}
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Check availability"));auto *layout=new QVBoxLayout(&dialog);auto *title=new QLabel(QStringLiteral("Rental date window"),&dialog);title->setObjectName(QStringLiteral("dialogTitle"));layout->addWidget(title);
    auto *form=new QFormLayout;auto *start=new QDateEdit(QDate::currentDate(),&dialog);start->setCalendarPopup(true);start->setDisplayFormat("yyyy-MM-dd");auto *end=new QDateEdit(QDate::currentDate().addDays(1),&dialog);end->setCalendarPopup(true);end->setDisplayFormat("yyyy-MM-dd");form->addRow(QStringLiteral("Start (inclusive)"),start);form->addRow(QStringLiteral("End (exclusive)"),end);layout->addLayout(form);
    auto *result=new QLabel(&dialog);result->setWordWrap(true);layout->addWidget(result);auto *buttons=new QHBoxLayout;auto *close=new QPushButton(QStringLiteral("Close"),&dialog);auto *check=new QPushButton(QStringLiteral("Check dates"),&dialog);check->setObjectName(QStringLiteral("primaryButton"));buttons->addStretch();buttons->addWidget(close);buttons->addWidget(check);layout->addLayout(buttons);
    connect(check,&QPushButton::clicked,&dialog,[this,id,start,end,result]{QString reason;if(repository.available(id,start->date(),end->date(),&reason)){result->setObjectName(QStringLiteral("available"));result->setText(QStringLiteral("Available for the selected window."));}else{result->setObjectName(QStringLiteral("warning"));result->setText(reason);}result->style()->unpolish(result);result->style()->polish(result);});connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);dialog.exec();
}

void VehiclesWidget::showHistory()
{
    const qint64 id=selectedId();if(!id){QMessageBox::information(this,QStringLiteral("Select a vehicle"),QStringLiteral("Choose a vehicle row first."));return;}
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Vehicle history"));dialog.resize(900,520);auto *layout=new QVBoxLayout(&dialog);auto *tabs=new QTabWidget(&dialog);
    auto *reservations=new QSqlQueryModel(&dialog);auto *maintenance=new QSqlQueryModel(&dialog);auto *incidents=new QSqlQueryModel(&dialog);QString error;
    if(!repository.history(id,reservations,maintenance,incidents,&error)){reportFailure(QStringLiteral("History"),error);return;}
    tabs->addTab(historyView(reservations,tabs),QStringLiteral("Reservations"));tabs->addTab(historyView(maintenance,tabs),QStringLiteral("Maintenance"));tabs->addTab(historyView(incidents,tabs),QStringLiteral("Incidents"));layout->addWidget(tabs);
    auto *close=new QPushButton(QStringLiteral("Close"),&dialog);connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);layout->addWidget(close,0,Qt::AlignRight);dialog.exec();
}

void VehiclesWidget::exportDossier()
{
    const qint64 id=selectedId();if(!id){QMessageBox::information(this,QStringLiteral("Select a vehicle"),QStringLiteral("Choose a vehicle row first."));return;}
    QString error,pdfPath,qrPath; const QVariantMap vehicle=repository.find(id,&error);
    if(vehicle.isEmpty()){reportFailure(QStringLiteral("Vehicle"),error);return;}
    if(!VehicleDossier::create(id,vehicle,&pdfPath,&qrPath,&error)){QMessageBox::warning(this,QStringLiteral("Dossier"),error);return;}
    QMessageBox::information(this,QStringLiteral("Dossier created"),QStringLiteral("PDF: %1\nQR: %2").arg(pdfPath,qrPath));
}

void VehiclesWidget::reloadYears()
{
    const QList<int> years=repository.modelYears();
    for(QComboBox *box:{yearFrom,yearTo}){
        const QSignalBlocker blocker(box); const int selected=box->currentData().toInt();
        while(box->count()>1)box->removeItem(1);
        for(int year:years)box->addItem((box==yearFrom?QStringLiteral("From %1"):QStringLiteral("To %1")).arg(year),year);
        box->setCurrentIndex(qMax(0,box->findData(selected)));
    }
}

void VehiclesWidget::clearFilters()
{
    {
        const QSignalBlocker a(search),b(maximumRate); search->clear(); maximumRate->setValue(0);
        for(QComboBox *box:{category,condition,activity,fuel,transmission,yearFrom,yearTo,seats}){const QSignalBlocker blocker(box);box->setCurrentIndex(0);}
    }
    sortOrder.clear(); table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder);
    reload();
}

void VehiclesWidget::chooseSortOrder()
{
    static const QList<QPair<QString,QString>> fields{{"Registration","registration_no"},{"Make","make"},{"Model","model"},{"Category","category"},{"Year","model_year"},{"Daily rate","daily_rate"},{"Mileage","mileage_km"},{"Fuel","fuel_type"},{"Transmission","transmission"},{"Seats","seat_count"},{"Condition","condition_status"}};
    QDialog dialog(this);dialog.setWindowTitle(QStringLiteral("Sort vehicles"));auto *layout=new QVBoxLayout(&dialog);auto *title=new QLabel(QStringLiteral("Sort by several fields"),&dialog);title->setObjectName(QStringLiteral("dialogTitle"));layout->addWidget(title);
    auto *form=new QFormLayout;QList<QPair<QComboBox*,QComboBox*>> rows;
    for(int level=0;level<3;++level){
        auto *field=new QComboBox(&dialog);field->addItem(QStringLiteral("None"),QString());for(const auto &entry:fields)field->addItem(entry.first,entry.second);
        auto *direction=new QComboBox(&dialog);direction->addItem(QStringLiteral("Ascending"),true);direction->addItem(QStringLiteral("Descending"),false);
        if(level<sortOrder.size()){field->setCurrentIndex(field->findData(sortOrder.at(level).first));direction->setCurrentIndex(sortOrder.at(level).second?0:1);}
        auto *row=new QHBoxLayout;row->addWidget(field,1);row->addWidget(direction);form->addRow(level==0?QStringLiteral("First by"):QStringLiteral("Then by"),row);rows.append(qMakePair(field,direction));
    }
    layout->addLayout(form);auto *buttons=new QHBoxLayout;auto *cancel=new QPushButton(QStringLiteral("Cancel"),&dialog);cancel->setAutoDefault(false);auto *apply=new QPushButton(QStringLiteral("Apply"),&dialog);apply->setObjectName(QStringLiteral("primaryButton"));apply->setDefault(true);buttons->addStretch();buttons->addWidget(cancel);buttons->addWidget(apply);layout->addLayout(buttons);
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);connect(apply,&QPushButton::clicked,&dialog,&QDialog::accept);
    if(dialog.exec()!=QDialog::Accepted)return;
    sortOrder.clear();QStringList used;
    for(const auto &row:rows){const QString column=row.first->currentData().toString();if(column.isEmpty()||used.contains(column))continue;used.append(column);sortOrder.append(qMakePair(column,row.second->currentData().toBool()));}
    table->horizontalHeader()->setSortIndicator(-1,Qt::AscendingOrder); // a header click sorts by one column and would hide this order
    reload();
}

void VehiclesWidget::exportPdf()
{
    const QString path=QFileDialog::getSaveFileName(this,QStringLiteral("Export fleet inventory"),QStringLiteral("fleet-inventory.pdf"),QStringLiteral("PDF files (*.pdf)"));if(path.isEmpty())return;
    QString html=QStringLiteral("<h1>DriveFlow Fleet Inventory</h1><p>%1 vehicles, %2</p><table border='1' cellspacing='0' cellpadding='4' style='border-collapse:collapse; font-size:8pt;'><tr>").arg(proxy->rowCount()).arg(QDate::currentDate().toString(Qt::ISODate));for(int c=1;c<model->columnCount();++c)html+=QStringLiteral("<th>%1</th>").arg(model->headerData(c,Qt::Horizontal).toString().toHtmlEscaped());html+=QStringLiteral("</tr>");
    for(int r=0;r<proxy->rowCount();++r){html+=QStringLiteral("<tr>");for(int c=1;c<proxy->columnCount();++c)html+=QStringLiteral("<td>%1</td>").arg(proxy->index(r,c).data().toString().replace('_',' ').toHtmlEscaped());html+=QStringLiteral("</tr>");}html+=QStringLiteral("</table>");
    QPdfWriter writer(path);writer.setPageSize(QPageSize(QPageSize::A4));writer.setPageOrientation(QPageLayout::Landscape);writer.setTitle(QStringLiteral("DriveFlow Fleet Inventory"));QTextDocument document;document.setHtml(html);document.print(&writer);QMessageBox::information(this,QStringLiteral("PDF exported"),QStringLiteral("Saved to %1").arg(path));
}
