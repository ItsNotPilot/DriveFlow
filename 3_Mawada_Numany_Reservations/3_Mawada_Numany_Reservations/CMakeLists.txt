cmake_minimum_required(VERSION 3.21)
project(DriveFlowReservations LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql PrintSupport)

add_executable(DriveFlow_Reservations_Mawada_Numany WIN32
    main.cpp
    appshell.cpp appshell.h
    connection.cpp connection.h
    formerrors.h
    transaction.h
    modules/shared/pdfpage.h
    modules/shared/qr/qrcodegen.cpp modules/shared/qr/qrcodegen.hpp
    modules/shared/qrcard.cpp modules/shared/qrcard.h
    modules/shared/recordpage.cpp modules/shared/recordpage.h
    modules/reservations/contractdocument.cpp modules/reservations/contractdocument.h
    modules/reservations/reservationdialog.cpp modules/reservations/reservationdialog.h
    modules/reservations/reservationrepository.cpp modules/reservations/reservationrepository.h
    modules/reservations/reservationservice.cpp modules/reservations/reservationservice.h
    modules/reservations/reservationswidget.cpp modules/reservations/reservationswidget.h
    resources/resources.qrc
)
target_include_directories(DriveFlow_Reservations_Mawada_Numany PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(DriveFlow_Reservations_Mawada_Numany PRIVATE Qt6::Widgets Qt6::Sql Qt6::PrintSupport)

# The app looks for .env in the folders above the program, so the program stays inside this project.
set_target_properties(DriveFlow_Reservations_Mawada_Numany PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/build/bin")
