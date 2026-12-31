QT += core gui widgets sql printsupport
CONFIG += c++17
TEMPLATE = app
TARGET = DriveFlow_Customers_Albraa_Berguiga
INCLUDEPATH += $$PWD

SOURCES += \
    main.cpp \
    appshell.cpp \
    connection.cpp \
    modules/customers/customerrepository.cpp \
    modules/customers/customerservice.cpp \
    modules/customers/customerprofile.cpp \
    modules/customers/qr/qrcodegen.cpp \
    modules/customers/qrcard.cpp \
    modules/customers/customerdialog.cpp \
    modules/customers/customerswidget.cpp

HEADERS += \
    appshell.h \
    connection.h \
    formerrors.h \
    modules/customers/customerrepository.h \
    modules/customers/customerservice.h \
    modules/customers/customerprofile.h \
    modules/customers/qrcard.h \
    modules/customers/customerdialog.h \
    modules/customers/customerswidget.h

RESOURCES += resources/resources.qrc
