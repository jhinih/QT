#include "ServerController.h"
#include "Logger.h"

#include <QHostAddress>
#include <QNetworkInterface>
#include <QThread>
#include <QMetaObject>
#include <QCoreApplication>

ServerController::ServerController(QObject *parent) : QObject(parent)
{
    // 跨线程信号槽要传递 QList<quint64>，需注册元类型
    qRegisterMetaType<QList<quint64>>("QList<quint64>");

    connect(Logger::instance(), &Logger::newLog,
            this, &ServerController::logLine, Qt::QueuedConnection);
}

ServerController::~ServerController()
{
    stopServer();
}

void ServerController::setLogFile(const QString &path)
{
    Logger::instance()->setLogFile(path);
}

bool ServerController::startServer(quint16 port)
{
    if (m_running)
        return true;

    // 广播派发线程（方法一：QThread 子类化 + QSemaphore）
    m_dispatcher = new BroadcastDispatcher(this);
    connect(m_dispatcher, &BroadcastDispatcher::frameReady,
            this, &ServerController::onFrameReady, Qt::QueuedConnection);
    connect(m_dispatcher, &BroadcastDispatcher::logLine,
            this, &ServerController::onDispatcherLog, Qt::QueuedConnection);
    m_dispatcher->start();

    m_server = new ChatTcpServer(this);
    connect(m_server, &ChatTcpServer::newDescriptor,
            this, &ServerController::onNewConnection, Qt::QueuedConnection);

    if (!m_server->listen(QHostAddress::Any, port)) {
        writeLog(QStringLiteral("ERROR"),
                 QStringLiteral("监听端口 %1 失败：%2").arg(port).arg(m_server->errorString()));
        m_dispatcher->requestStop();
        m_dispatcher->wait(2000);
        delete m_dispatcher; m_dispatcher = nullptr;
        delete m_server;     m_server = nullptr;
        emit stateChanged(false, QStringLiteral("启动失败"));
        return false;
    }

    m_running = true;
    m_messageCount = 0;
    m_broadcastCount = 0;
    writeLog(QStringLiteral("SERVER"),
             QStringLiteral("服务器已启动，监听 %1:%2")
                 .arg(serverAddress()).arg(m_server->serverPort()));
    emit stateChanged(true, QStringLiteral("运行中 · 端口 %1").arg(m_server->serverPort()));
    emit userListChanged(QStringList());
    updateStats();
    emit serverStartedForTest(m_server->serverPort());
    return true;
}

void ServerController::stopServer()
{
    if (!m_running)
        return;

    writeLog(QStringLiteral("SERVER"), QStringLiteral("服务器开始停止，断开全部客户端…"));

    // 先让派发线程停止，避免停止过程中继续往 socket 写
    if (m_dispatcher) {
        m_dispatcher->requestStop();
        m_dispatcher->wait(2000);
    }

    if (m_server) {
        m_server->close();
        m_server->deleteLater();
        m_server = nullptr;
    }

    // 逐条线程优雅退出：QueuedConnection 投递 close，再 quit + wait
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        ClientHandler *h = it.value();
        if (h)
            QMetaObject::invokeMethod(h, "forceClose", Qt::QueuedConnection);
    }
    for (QThread *t : m_threads) {
        if (t) {
            t->quit();
            if (!t->wait(2000))
                t->terminate();
        }
    }
    qDeleteAll(m_threads);
    m_threads.clear();
    m_clients.clear();
    m_nextId = 1;
    m_running = false;

    writeLog(QStringLiteral("SERVER"), QStringLiteral("服务器已停止，所有客户端线程已回收"));
    emit stateChanged(false, QStringLiteral("已停止"));
    emit userListChanged(QStringList());
    updateStats();
}

quint16 ServerController::serverPort() const
{
    return m_server ? m_server->serverPort() : 0;
}

QString ServerController::serverAddress() const
{
    // 优先给局域网 IPv4，方便多机演示；没有则回落到 127.0.0.1
    const QList<QHostAddress> addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress &a : addrs) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback())
            return a.toString();
    }
    return QStringLiteral("127.0.0.1");
}

QStringList ServerController::onlineUsers() const
{
    QStringList users;
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        ClientHandler *h = it.value();
        if (h && h->isLoggedIn() && !h->name().isEmpty())
            users.append(h->name());
    }
    users.sort();
    return users;
}

void ServerController::onNewConnection(qintptr descriptor)
{
    if (!m_running)
        return;

    const quint64 id = m_nextId++;
    QThread *thread = new QThread(this);
    ClientHandler *handler = new ClientHandler(id, descriptor);  // 无 parent，需 moveToThread
    handler->moveToThread(thread);

    connect(thread, &QThread::started, handler, &ClientHandler::start);
    connect(thread, &QThread::finished, handler, &QObject::deleteLater);

    // 子线程 → 主线程
    connect(handler, &ClientHandler::frameReceived,
            this, &ServerController::onFrameReceived, Qt::QueuedConnection);
    connect(handler, &ClientHandler::clientDisconnected,
            this, &ServerController::onClientDisconnected, Qt::QueuedConnection);
    connect(handler, &ClientHandler::socketError,
            this, &ServerController::onSocketError, Qt::QueuedConnection);
    connect(handler, &ClientHandler::logLine,
            this, &ServerController::onDispatcherLog, Qt::QueuedConnection);

    m_clients.insert(id, handler);
    m_threads.append(thread);
    thread->start();

    writeLog(QStringLiteral("CONNECT"),
             QStringLiteral("新连接接入，分配会话 #%1（独立线程）").arg(id));
    updateStats();
}

void ServerController::onFrameReceived(quint64 id, const QJsonObject &obj)
{
    ClientHandler *h = m_clients.value(id, nullptr);
    if (!h)
        return;                       // 已断开的会话迟到消息，直接忽略

    const QString type = Protocol::typeOf(obj);
    if (type == Protocol::T::Login)
        handleLogin(h, obj);
    else if (type == Protocol::T::Chat)
        handleChat(h, obj);
    else if (type == Protocol::T::Private)
        handlePrivate(h, obj);
    else if (type == Protocol::T::Logout)
        handleLogout(h);
    else if (type == Protocol::T::Heartbeat)
        handleHeartbeat(h);
    else
        dispatchTo(QList<quint64>{id}, Protocol::makeError(
                       QStringLiteral("未知消息类型：%1").arg(type)));
}

void ServerController::handleLogin(ClientHandler *h, const QJsonObject &obj)
{
    QString name = obj.value(QStringLiteral("from")).toString().trimmed();
    if (name.isEmpty()) {
        dispatchTo(QList<quint64>{h->id()},
                   Protocol::makeError(QStringLiteral("昵称不能为空")));
        return;
    }
    if (onlineUsers().contains(name, Qt::CaseInsensitive)) {
        dispatchTo(QList<quint64>{h->id()},
                   Protocol::makeError(QStringLiteral("昵称「%1」已被占用，请换一个").arg(name)));
        writeLog(QStringLiteral("LOGIN"), QStringLiteral("拒绝重复昵称：%1").arg(name));
        return;
    }

    h->setName(name);
    h->setLoggedIn(true);
    const QStringList users = onlineUsers();

    // 先给自己发送欢迎 + 当前在线列表
    dispatchTo(QList<quint64>{h->id()}, Protocol::makeWelcome(name, users));
    // 再广播系统提示与最新用户列表（保证所有客户端列表一致）
    dispatchToAll(Protocol::makeNotice(
        QStringLiteral("%1 加入了聊天室").arg(name), Protocol::nowTimeString()));
    broadcastUserList();

    writeLog(QStringLiteral("LOGIN"),
             QStringLiteral("用户「%1」登录成功，当前在线 %2 人").arg(name).arg(users.size()));
    emit userListChanged(users);
    updateStats();
}

void ServerController::handleChat(ClientHandler *h, const QJsonObject &obj)
{
    if (!h->isLoggedIn()) {
        dispatchTo(QList<quint64>{h->id()},
                   Protocol::makeError(QStringLiteral("请先登录再发言")));
        return;
    }
    const QString text = obj.value(QStringLiteral("text")).toString();
    if (text.isEmpty())
        return;

    ++m_messageCount;
    dispatchToAll(Protocol::makeChat(h->name(), text, Protocol::nowTimeString()));
    writeLog(QStringLiteral("CHAT"),
             QStringLiteral("[%1] %2").arg(h->name(), text));
    updateStats();
}

void ServerController::handlePrivate(ClientHandler *h, const QJsonObject &obj)
{
    if (!h->isLoggedIn())
        return;
    const QString to   = obj.value(QStringLiteral("to")).toString();
    const QString text = obj.value(QStringLiteral("text")).toString();
    if (to.isEmpty() || text.isEmpty())
        return;

    ++m_messageCount;
    const QString time = Protocol::nowTimeString();
    bool found = false;
    QList<quint64> targets{h->id()};
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        ClientHandler *t = it.value();
        if (t && t->isLoggedIn() && t->name().compare(to, Qt::CaseInsensitive) == 0) {
            if (t->id() != h->id())
                targets.append(t->id());
            found = true;
            break;
        }
    }

    if (!found) {
        dispatchTo(QList<quint64>{h->id()},
                   Protocol::makeError(QStringLiteral("用户「%1」不在线").arg(to)));
        writeLog(QStringLiteral("PRIVATE"),
                 QStringLiteral("%1 → %2 失败：目标不在线").arg(h->name(), to));
        return;
    }

    dispatchTo(targets, Protocol::makePrivate(h->name(), to, text, time));
    writeLog(QStringLiteral("PRIVATE"),
             QStringLiteral("%1 → %2：%3（仅双方可见）").arg(h->name(), to, text));
    updateStats();
}

void ServerController::handleLogout(ClientHandler *h)
{
    writeLog(QStringLiteral("LOGOUT"),
             QStringLiteral("用户「%1」主动退出").arg(h->name()));
    QMetaObject::invokeMethod(h, "forceClose", Qt::QueuedConnection);
}

void ServerController::handleHeartbeat(ClientHandler *h)
{
    // 心跳只用于保活探测，业务上不产生消息，避免过度刷屏
    Q_UNUSED(h);
}

void ServerController::dispatchToAll(const QJsonObject &payload)
{
    ++m_broadcastCount;
    m_dispatcher->enqueueBroadcast(payload);
    updateStats();
}

void ServerController::dispatchTo(const QList<quint64> &targets, const QJsonObject &payload)
{
    m_dispatcher->enqueue(targets, payload);
}

void ServerController::broadcastUserList()
{
    const QStringList users = onlineUsers();
    dispatchToAll(Protocol::makeUserList(users));
    emit userListChanged(users);
}

void ServerController::onFrameReady(const QList<quint64> &targets, const QByteArray &frame)
{
    // 回到主线程：targets 为空表示广播给全部在线用户
    if (targets.isEmpty()) {
        for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
            ClientHandler *h = it.value();
            if (h)
                QMetaObject::invokeMethod(h, "sendFrame", Qt::QueuedConnection,
                                          Q_ARG(QByteArray, frame));
        }
    } else {
        for (quint64 id : targets) {
            ClientHandler *h = m_clients.value(id, nullptr);
            if (h)
                QMetaObject::invokeMethod(h, "sendFrame", Qt::QueuedConnection,
                                          Q_ARG(QByteArray, frame));
        }
    }
}

void ServerController::onClientDisconnected(quint64 id, const QString &name)
{
    removeClient(id, name, true);
}

void ServerController::removeClient(quint64 id, const QString &name, bool notify)
{
    if (!m_clients.contains(id))
        return;                        // 防止主动退出 + 断线信号重复处理

    ClientHandler *h = m_clients.take(id);
    if (h) {
        QThread *t = h->thread();
        if (t && t != thread()) {
            t->quit();
            if (!t->wait(2000))
                t->terminate();
            m_threads.removeOne(t);
            t->deleteLater();
        }
    }

    const QStringList users = onlineUsers();
    writeLog(QStringLiteral("DISCONNECT"),
             QStringLiteral("用户「%1」断开（%2），当前在线 %3 人")
                 .arg(name.isEmpty() ? QStringLiteral("未登录") : name)
                 .arg(notify ? QStringLiteral("连接关闭") : QStringLiteral("服务器清理"))
                 .arg(users.size()));

    // 广播最新的用户列表，保证退出后所有客户端列表一致
    if (m_running) {
        dispatchToAll(Protocol::makeNotice(
            name.isEmpty() ? QStringLiteral("一位游客离开了聊天室")
                           : QStringLiteral("%1 离开了聊天室").arg(name),
            Protocol::nowTimeString()));
        broadcastUserList();
    }
    emit userListChanged(users);
    updateStats();
}

void ServerController::onSocketError(quint64 id, const QString &msg)
{
    writeLog(QStringLiteral("WARN"),
             QStringLiteral("会话 #%1 异常：%2（已隔离，不影响其他客户端）").arg(id).arg(msg));
}

void ServerController::onDispatcherLog(const QString &level, const QString &msg)
{
    writeLog(level, msg);
}

void ServerController::writeLog(const QString &level, const QString &msg)
{
    Logger::instance()->log(level, msg);
}

void ServerController::updateStats()
{
    emit statsChanged(m_clients.size(), m_messageCount, m_broadcastCount);
}
