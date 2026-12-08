QT += core network

CONFIG += c++17 console
CONFIG -= app_bundle

TEMPLATE = app
TARGET = DeviceSimulator

SOURCES += main.cpp

DESTDIR = $$PWD/bin
