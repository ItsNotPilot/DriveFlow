QT += core gui widgets sql printsupport
CONFIG += c++17
TEMPLATE = app
TARGET = DriveFlow_Vehicles_Ibrahim_Trad
INCLUDEPATH += $$PWD

SOURCES += \
    main.cpp \
    appshell.cpp \
    connection.cpp \
    modules/vehicles/vehiclerepository.cpp \
    modules/vehicles/vehicledossier.cpp \
    modules/vehicles/qrcard.cpp \
    modules/vehicles/vehiclevalidator.cpp \
    modules/vehicles/qr/qrcodegen.cpp \
    modules/vehicles/vehicleswidget.cpp

HEADERS += \
    appshell.h \
    connection.h \
    formerrors.h \
    modules/vehicles/vehiclevalidator.h \
    modules/vehicles/vehiclerepository.h \
    modules/vehicles/vehicledossier.h \
    modules/vehicles/qrcard.h \
    modules/vehicles/vehicleswidget.h

RESOURCES += resources/resources.qrc
