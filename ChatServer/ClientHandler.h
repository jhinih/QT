#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QJsonObject>
#include <QByteArray>

#include "Protocol.h"

// ---------------------------------------------------------------------------
// 方法二：QObject + moveToThread（Qt 多线程的第二种实现方法，也是官方推荐方式）
//
// 每个客户端连接对应一个 ClientHandler + 一条独立 QThread。
// QTcpSocket 必须在「它所属的那条线程」里创建（用 incomingConnection 传来的
// socketDescriptor 绑定），readyRead / write 都在该线程执行，避免跨线程直接操作
// socket 这一 Qt 里最常见的错误。
//
// ClientHandler 与主线程之间只通过「信号槽 + QueuedConnection」通信：
//   frameReceived / disconnected  → 主线程做业务判断、维护用户表
//   sendFrame / forceClose        → 主线程投递回本线程，由本线程写 socket
// ---------------------------------------------------------------------------
class ClientHandler : public QObject
{
    Q_OBJECT
public:
    ClientHandler(quint64 id, qintptr socketDescriptor, QObject *parent = nullptr);
    ~ClientHandler() override;

    quint64 id() const { return m_id; }
    QString name() const { return m_name; }
    void setName(const QString &n) { m_name = n; }
    bool isLoggedIn() const { return m_loggedIn; }
    void setLoggedIn(bool v) { m_loggedIn = v; }

public slots:
    void start();                              // 在所属线程内绑定 socketDescriptor
    void sendFrame(const QByteArray &frame);   // 在所属线程内写 socket
    void forceClose();                         // 服务器停止时主动断开

signals:
    void frameReceived(quint64 id, const QJsonObject &obj);
    void clientDisconnected(quint64 id, const QString &name);
    void socketError(quint64 id, const QString &msg);
    void logLine(const QString &level, const QString &msg);

private slots:
    void onReadyRead();
    void onDisconnected();
    void onError(QAbstractSocket::SocketError err);

private:
    quint64   m_id;
    qintptr   m_socketDescriptor;
    QTcpSocket *m_socket = nullptr;
    Protocol::FrameDecoder m_decoder;
    QString   m_name;
    bool      m_loggedIn = false;
    bool      m_closing  = false;
};
