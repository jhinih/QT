# 实验四 · 多线程聊天室
# qmake subdirs 项目：Qt Creator 直接打开本文件即可导入整个工程
# 两个子项目共用 common/ 里的协议与日志源码（通过 common.pri 引入）
TEMPLATE = subdirs
CONFIG  += ordered

SUBDIRS += ChatServer \
           ChatClient

ChatServer.file = ChatServer/ChatServer.pro
ChatClient.file = ChatClient/ChatClient.pro
