QT += core gui qml quick network sql

CONFIG += c++17
CONFIG -= app_bundle

TEMPLATE = app
TARGET = QtDeviceMonitor

SOURCES += \
    src/main.cpp \
    src/DeviceRegistry.cpp \
    src/NetworkServer.cpp \
    src/Storage.cpp \
    src/Models.cpp \
    src/MonitorController.cpp

HEADERS += \
    src/Protocol.h \
    src/DeviceRegistry.h \
    src/NetworkServer.h \
    src/Storage.h \
    src/Models.h \
    src/MonitorController.h

RESOURCES += resources.qrc

DESTDIR = $$PWD/bin
