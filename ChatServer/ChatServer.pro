QT += core network widgets
CONFIG += c++17 console
TEMPLATE = app
TARGET = ChatServer

include(../common/common.pri)

HEADERS += \
    $$PWD/BroadcastDispatcher.h \
    $$PWD/ClientHandler.h \
    $$PWD/ServerController.h \
    $$PWD/ServerWindow.h \
    $$PWD/SelfTest.h

SOURCES += \
    $$PWD/main.cpp \
    $$PWD/BroadcastDispatcher.cpp \
    $$PWD/ClientHandler.cpp \
    $$PWD/ServerController.cpp \
    $$PWD/ServerWindow.cpp \
    $$PWD/SelfTest.cpp
