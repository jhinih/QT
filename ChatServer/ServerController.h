#pragma once

#include <QObject>
#include <QTcpServer>
#include <QHash>
#include <QList>
#include <QStringList>
#include <QMutex>
#include <QJsonObject>

#include "Protocol.h"
#include "ClientHandler.h"
#include "BroadcastDispatcher.h"

// ---------------------------------------------------------------------------
// ChatTcpServer：重写 incomingConnection 拿到底层 socketDescriptor，
// 交给独立线程里的 ClientHandler 去接管（不在主线程直接建 QTcpSocket）。
// ---------------------------------------------------------------------------
class ChatTcpServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit ChatTcpServer(QObject *parent = nullptr) : QTcpServer(parent) {}

signals:
    void newDescriptor(qintptr descriptor);

protected:
    void incomingConnection(qintptr socketDescriptor) override
    {
        emit newDescriptor(socketDescriptor);
    }
};

// ---------------------------------------------------------------------------
// ServerController：服务器业务中枢，运行在主线程（GUI 线程）
//   - 监听端口、启动/停止
//   - 维护「id → ClientHandler*」在线用户表（主线程独占，无需加锁）
//   - 处理登录 / 广播 / 私聊 / 退出，构造 JSON 消息
//   - 把出站消息交给 BroadcastDispatcher（信号量队列）→ 线程池编码 → 回主线程分发
//   - 汇总日志、在线列表、统计信息给界面
// ---------------------------------------------------------------------------
class ServerController : public QObject
{
    Q_OBJECT
public:
    explicit ServerController(QObject *parent = nullptr);
    ~ServerController() override;

    bool startServer(quint16 port);
    void stopServer();
    bool isRunning() const { return m_running; }
    quint16 serverPort() const;
    QString serverAddress() const;
    QStringList onlineUsers() const;

    // 供自动化测试/命令行模式直接驱动
    void setLogFile(const QString &path);

signals:
    void logLine(const QString &formatted);
    void userListChanged(const QStringList &users);
    void stateChanged(bool running, const QString &desc);
    void statsChanged(int clients, int messages, int broadcasts);
    void serverStartedForTest(quint16 port);

private slots:
    void onNewConnection(qintptr descriptor);
    void onFrameReceived(quint64 id, const QJsonObject &obj);
    void onClientDisconnected(quint64 id, const QString &name);
    void onSocketError(quint64 id, const QString &msg);
    void onFrameReady(const QList<quint64> &targets, const QByteArray &frame);
    void onDispatcherLog(const QString &level, const QString &msg);

private:
    void handleLogin(ClientHandler *h, const QJsonObject &obj);
    void handleChat(ClientHandler *h, const QJsonObject &obj);
    void handlePrivate(ClientHandler *h, const QJsonObject &obj);
    void handleLogout(ClientHandler *h);
    void handleHeartbeat(ClientHandler *h);

    void dispatchToAll(const QJsonObject &payload);
    void dispatchTo(const QList<quint64> &targets, const QJsonObject &payload);
    void broadcastUserList();
    void removeClient(quint64 id, const QString &name, bool notify);
    void writeLog(const QString &level, const QString &msg);
    void updateStats();

    ChatTcpServer         *m_server = nullptr;
    BroadcastDispatcher   *m_dispatcher = nullptr;
    QHash<quint64, ClientHandler *> m_clients;   // 主线程独占
    QList<QThread *>       m_threads;
    quint64                m_nextId = 1;
    bool                   m_running = false;
    int                    m_messageCount = 0;
    int                    m_broadcastCount = 0;
};
