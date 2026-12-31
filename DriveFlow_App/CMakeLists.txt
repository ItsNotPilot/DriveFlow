cmake_minimum_required(VERSION 3.21)
project(DriveFlowApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport Network)

add_executable(DriveFlow WIN32
    main.cpp
    mainwindow.cpp mainwindow.h
    formerrors.h transaction.h session.h
    accountrepository.cpp accountrepository.h
    accountservice.cpp accountservice.h
    accountswidget.cpp accountswidget.h
    logindialog.cpp logindialog.h
    dashboardservice.cpp dashboardservice.h
    dashboardwidget.cpp dashboardwidget.h
    connection.cpp connection.h
    resources/resources.qrc

    # Ibrahim Trad
    modules/vehicles/vehicledossier.cpp
    modules/vehicles/vehiclerepository.cpp
    modules/vehicles/vehicleswidget.cpp
    modules/vehicles/vehiclevalidator.cpp

    # Albraa Berguiga
    modules/customers/customerdialog.cpp
    modules/customers/customerprofile.cpp
    modules/customers/customerrepository.cpp
    modules/customers/customerservice.cpp
    modules/customers/customerswidget.cpp

    # QR card, record list page, and PDF page used by several modules
    modules/shared/qr/qrcodegen.cpp
    modules/shared/qrcard.cpp
    modules/shared/recordpage.cpp

    # Mawada Numany
    modules/reservations/contractdocument.cpp
    modules/reservations/reservationdialog.cpp
    modules/reservations/reservationrepository.cpp
    modules/reservations/reservationservice.cpp
    modules/reservations/reservationswidget.cpp

    # Islem Alaimi
    modules/maintenance/formdialog.cpp
    modules/maintenance/incidentswidget.cpp
    modules/maintenance/maintenancepage.cpp
    modules/maintenance/maintenancereport.cpp
    modules/maintenance/maintenancerepository.cpp
    modules/maintenance/maintenanceservice.cpp
    modules/maintenance/providerswidget.cpp
    modules/maintenance/reportdialog.cpp
    modules/maintenance/workwidget.cpp
)
target_include_directories(DriveFlow PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/modules/shared)
target_link_libraries(DriveFlow PRIVATE Qt6::Widgets Qt6::Sql Qt6::PrintSupport Qt6::Network) # Network: password hashing only

# Icon of the program file and its shortcuts in Windows. The windows use the PNG in resources.qrc.
if(WIN32)
    enable_language(RC)
    target_sources(DriveFlow PRIVATE resources/driveflow.rc)
endif()

# The app looks for .env in the folders above the program, so the program stays inside this project.
set_target_properties(DriveFlow PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
