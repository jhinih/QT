QT += core network widgets
CONFIG += c++17 console
TEMPLATE = app
TARGET = ChatClient

include(../common/common.pri)

HEADERS += \
    $$PWD/ClientNetwork.h \
    $$PWD/ClientWindow.h

SOURCES += \
    $$PWD/main.cpp \
    $$PWD/ClientNetwork.cpp \
    $$PWD/ClientWindow.cpp
