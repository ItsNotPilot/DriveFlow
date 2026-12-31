cmake_minimum_required(VERSION 3.21)
project(DriveFlowMaintenance LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport)

add_executable(DriveFlow_Maintenance_Islem_Alaimi WIN32
    main.cpp
    appshell.cpp appshell.h
    connection.cpp connection.h
    formerrors.h
    transaction.h
    modules/shared/pdfpage.h
    modules/shared/recordpage.cpp modules/shared/recordpage.h
    modules/maintenance/formdialog.cpp modules/maintenance/formdialog.h
    modules/maintenance/incidentswidget.cpp modules/maintenance/incidentswidget.h
    modules/maintenance/maintenancepage.cpp modules/maintenance/maintenancepage.h
    modules/maintenance/maintenancereport.cpp modules/maintenance/maintenancereport.h
    modules/maintenance/maintenancerepository.cpp modules/maintenance/maintenancerepository.h
    modules/maintenance/maintenanceservice.cpp modules/maintenance/maintenanceservice.h
    modules/maintenance/providerswidget.cpp modules/maintenance/providerswidget.h
    modules/maintenance/reportdialog.cpp modules/maintenance/reportdialog.h
    modules/maintenance/workwidget.cpp modules/maintenance/workwidget.h
    resources/resources.qrc
)
target_include_directories(DriveFlow_Maintenance_Islem_Alaimi PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(DriveFlow_Maintenance_Islem_Alaimi PRIVATE Qt6::Widgets Qt6::Sql Qt6::PrintSupport)

# The app looks for .env in the folders above the program, so the program stays inside this project.
set_target_properties(DriveFlow_Maintenance_Islem_Alaimi PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
