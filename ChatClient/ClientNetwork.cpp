#include "ClientNetwork.h"

#include <QHostAddress>
#include <QThread>

ClientNetwork::ClientNetwork(QObject *parent) : QObject(parent) {}

ClientNetwork::~ClientNetwork()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->close();
        m_socket->deleteLater();
    }
}

void ClientNetwork::start()
{
    // socket 在网络线程内创建，线程亲和性正确
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected,    this, &ClientNetwork::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientNetwork::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead,    this, &ClientNetwork::onReadyRead);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ClientNetwork::onError);

    m_reconnectTimer = new QTimer(this);
    m_reconnectTimer->setInterval(2000);
    m_reconnectTimer->setSingleShot(true);
    connect(m_reconnectTimer, &QTimer::timeout, this, &ClientNetwork::tryReconnect);

    emit logLine(QStringLiteral("NET"),
                 QStringLiteral("客户端网络线程就绪 (moveToThread)，tid=0x%1")
                     .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));
}

void ClientNetwork::connectToServer(const QString &host, quint16 port, const QString &name)
{
    m_host = host;
    m_port = port;
    m_name = name;
    m_manualClose = false;
    m_autoReconnect = true;
    emit statusMessage(QStringLiteral("正在连接 %1:%2 …").arg(host).arg(port));
    emit logLine(QStringLiteral("NET"), QStringLiteral("发起连接 %1:%2").arg(host).arg(port));
    m_socket->connectToHost(QHostAddress(host), port);
}

void ClientNetwork::disconnectFromServer(bool manual)
{
    m_manualClose = manual;
    m_autoReconnect = !manual;
    if (m_reconnectTimer) m_reconnectTimer->stop();
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState) {
        if (manual)
            sendFrame(Protocol::makeLogout(m_name));   // 主动退出：先发 logout 再断
        m_socket->disconnectFromHost();
    }
}

void ClientNetwork::setAutoReconnect(bool on)
{
    m_autoReconnect = on;
    if (!on && m_reconnectTimer) m_reconnectTimer->stop();
}

void ClientNetwork::onConnected()
{
    m_wasConnected = true;
    m_decoder.clear();
    emit connectedToServer(m_name);
    emit statusMessage(QStringLiteral("已连接 · %1:%2").arg(m_host).arg(m_port));
    emit logLine(QStringLiteral("NET"), QStringLiteral("连接成功，发送登录请求"));
    sendFrame(Protocol::makeLogin(m_name));
}

void ClientNetwork::onDisconnected()
{
    const QString reason = m_manualClose
        ? QStringLiteral("已主动断开连接")
        : QStringLiteral("与服务器的连接已断开（服务器关闭或网络异常）");
    emit disconnectedFromServer(reason, m_manualClose);
    emit logLine(QStringLiteral("NET"), reason);

    if (m_autoReconnect && m_wasConnected && !m_host.isEmpty() && m_reconnectTimer) {
        emit statusMessage(QStringLiteral("连接中断，2 秒后自动重连…"));
        m_reconnectTimer->start();
    }
}

void ClientNetwork::tryReconnect()
{
    if (m_manualClose || !m_autoReconnect)
        return;
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState)
        return;
    emit statusMessage(QStringLiteral("尝试重新连接 %1:%2 …").arg(m_host).arg(m_port));
    emit logLine(QStringLiteral("NET"), QStringLiteral("自动重连尝试"));
    m_socket->connectToHost(QHostAddress(m_host), m_port);
}

void ClientNetwork::onReadyRead()
{
    QVector<QJsonObject> messages;
    QString err;
    m_decoder.feed(m_socket->readAll(), messages, &err);
    if (!err.isEmpty())
        emit logLine(QStringLiteral("WARN"), err);
    for (const QJsonObject &obj : messages)
        emit frameReceived(obj);   // 主线程显示（QueuedConnection）
}

void ClientNetwork::onError(QAbstractSocket::SocketError /*err*/)
{
    if (!m_socket) return;
    const QString msg = m_socket->errorString();
    emit logLine(QStringLiteral("WARN"), msg);
    emit statusMessage(QStringLiteral("连接失败：%1").arg(msg));
    // 连接失败也走重连逻辑（服务器尚未启动时尤其有用）
    if (m_autoReconnect && !m_manualClose && !m_host.isEmpty() && m_reconnectTimer
        && m_socket->state() == QAbstractSocket::UnconnectedState)
        m_reconnectTimer->start();
}

void ClientNetwork::sendChat(const QString &text)
{
    sendFrame(Protocol::makeChat(m_name, text, Protocol::nowTimeString()));
}

void ClientNetwork::sendPrivate(const QString &to, const QString &text)
{
    sendFrame(Protocol::makePrivate(m_name, to, text, Protocol::nowTimeString()));
}

void ClientNetwork::sendFrame(const QJsonObject &obj)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(Protocol::encode(obj));
    m_socket->flush();
}
