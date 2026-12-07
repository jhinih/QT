# 公共源码（服务器 / 客户端共用）：协议帧编解码 + 线程安全日志
INCLUDEPATH += $$PWD
DEPENDPATH  += $$PWD

HEADERS += \
    $$PWD/Protocol.h \
    $$PWD/Logger.h

SOURCES += \
    $$PWD/Protocol.cpp \
    $$PWD/Logger.cpp
