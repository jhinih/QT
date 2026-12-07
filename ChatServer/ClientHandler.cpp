#include "ClientHandler.h"

#include <QHostAddress>
#include <QThread>

ClientHandler::ClientHandler(quint64 id, qintptr socketDescriptor, QObject *parent)
    : QObject(parent), m_id(id), m_socketDescriptor(socketDescriptor)
{
}

ClientHandler::~ClientHandler()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->close();
        m_socket->deleteLater();
    }
}

void ClientHandler::start()
{
    // 关键：QTcpSocket 在本线程内创建，天然拥有正确的线程亲和性
    m_socket = new QTcpSocket(this);
    if (!m_socket->setSocketDescriptor(m_socketDescriptor)) {
        emit socketError(m_id, QStringLiteral("绑定 socketDescriptor 失败"));
        return;
    }

    connect(m_socket, &QTcpSocket::readyRead,    this, &ClientHandler::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientHandler::onDisconnected);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ClientHandler::onError);

    emit logLine(QStringLiteral("SESSION"),
                 QStringLiteral("客户端 #%1 处理线程启动 (moveToThread)，tid=0x%2，peer=%3:%4")
                     .arg(m_id)
                     .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16)
                     .arg(m_socket->peerAddress().toString())
                     .arg(m_socket->peerPort()));
}

void ClientHandler::onReadyRead()
{
    QVector<QJsonObject> messages;
    QString err;
    m_decoder.feed(m_socket->readAll(), messages, &err);
    if (!err.isEmpty())
        emit socketError(m_id, err);

    // 连续快速发送时一次 readyRead 可能解出多帧，逐条交给主线程，保证不漏
    for (const QJsonObject &obj : messages)
        emit frameReceived(m_id, obj);
}

void ClientHandler::sendFrame(const QByteArray &frame)
{
    if (!m_socket || m_closing)
        return;
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(frame);
    m_socket->flush();
}

void ClientHandler::forceClose()
{
    m_closing = true;
    if (m_socket && m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->disconnectFromHost();
}

void ClientHandler::onDisconnected()
{
    emit clientDisconnected(m_id, m_name);
}

void ClientHandler::onError(QAbstractSocket::SocketError /*err*/)
{
    if (m_socket && !m_closing)
        emit socketError(m_id, m_socket->errorString());
}
