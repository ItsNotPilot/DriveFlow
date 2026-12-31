cmake_minimum_required(VERSION 3.21)
project(DriveFlowVehicles LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport)

add_executable(DriveFlow_Vehicles_Ibrahim_Trad WIN32
    main.cpp
    appshell.cpp
    appshell.h
    connection.cpp
    connection.h
    formerrors.h
    modules/vehicles/qr/qrcodegen.cpp
    modules/vehicles/qr/qrcodegen.hpp
    modules/vehicles/qrcard.cpp
    modules/vehicles/qrcard.h
    modules/vehicles/vehicledossier.cpp
    modules/vehicles/vehicledossier.h
    modules/vehicles/vehiclerepository.cpp
    modules/vehicles/vehiclerepository.h
    modules/vehicles/vehicleswidget.cpp
    modules/vehicles/vehicleswidget.h
    modules/vehicles/vehiclevalidator.cpp
    modules/vehicles/vehiclevalidator.h
    resources/resources.qrc
)
target_include_directories(DriveFlow_Vehicles_Ibrahim_Trad PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(DriveFlow_Vehicles_Ibrahim_Trad PRIVATE Qt6::Widgets Qt6::Sql Qt6::PrintSupport)

# The app looks for .env in the folders above the program, so the program stays inside this project.
set_target_properties(DriveFlow_Vehicles_Ibrahim_Trad PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
