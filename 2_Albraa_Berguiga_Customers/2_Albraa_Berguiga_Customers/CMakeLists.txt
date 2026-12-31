cmake_minimum_required(VERSION 3.21)
project(DriveFlowCustomers LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport)

add_executable(DriveFlow_Customers_Albraa_Berguiga WIN32
    main.cpp
    appshell.cpp
    appshell.h
    connection.cpp
    connection.h
    formerrors.h
    modules/customers/customerdialog.cpp
    modules/customers/customerdialog.h
    modules/customers/customerprofile.cpp
    modules/customers/customerprofile.h
    modules/customers/customerrepository.cpp
    modules/customers/customerrepository.h
    modules/customers/customerservice.cpp
    modules/customers/customerservice.h
    modules/customers/customerswidget.cpp
    modules/customers/customerswidget.h
    modules/customers/qr/qrcodegen.cpp
    modules/customers/qr/qrcodegen.hpp
    modules/customers/qrcard.cpp
    modules/customers/qrcard.h
    resources/resources.qrc
)
target_include_directories(DriveFlow_Customers_Albraa_Berguiga PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(DriveFlow_Customers_Albraa_Berguiga PRIVATE Qt6::Widgets Qt6::Sql Qt6::PrintSupport)

# The app looks for .env in the folders above the program, so the program stays inside this project.
set_target_properties(DriveFlow_Customers_Albraa_Berguiga PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
