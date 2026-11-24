cmake_minimum_required(VERSION 3.16)

project(HospitalClinicSys VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Sql)

qt_add_executable(HospitalClinicSys
    src/main.cpp

    src/SelfTest.h
    src/SelfTest.cpp
    src/Capture.h
    src/Capture.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/DatabaseManager.h
    src/DatabaseManager.cpp

    src/models/PatientModel.h
    src/models/PatientModel.cpp
    src/models/ItemDelegates.h
    src/models/ItemDelegates.cpp

    src/pages/LoginPage.h
    src/pages/LoginPage.cpp
    src/pages/WelcomePage.h
    src/pages/WelcomePage.cpp
    src/pages/PatientPage.h
    src/pages/PatientPage.cpp
    src/pages/PatientEditPage.h
    src/pages/PatientEditPage.cpp
    src/pages/ExtraPages.h
    src/pages/ExtraPages.cpp
)

target_include_directories(HospitalClinicSys PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/models
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pages
)

target_link_libraries(HospitalClinicSys PRIVATE
    Qt6::Widgets
    Qt6::Sql
)

# MSVC 下按 UTF-8 读取源码，保证中文 QStringLiteral 不乱码
if(MSVC)
    target_compile_options(HospitalClinicSys PRIVATE /utf-8)
endif()
