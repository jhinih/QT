#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QJsonObject>
#include <QTimer>
#include <QString>

#include "Protocol.h"

// ---------------------------------------------------------------------------
// 客户端网络层：QObject + moveToThread，运行在独立网络线程
//
// 把连接、收发、JSON 帧解码全部放到独立线程，GUI 线程只负责显示，
// 因此连续快速收发消息时界面不会卡死。QTcpSocket 在本线程内创建。
// 与 GUI 之间只通过「信号槽 + QueuedConnection」通信（跨线程通信方式）。
// ---------------------------------------------------------------------------
class ClientNetwork : public QObject
{
    Q_OBJECT
public:
    explicit ClientNetwork(QObject *parent = nullptr);
    ~ClientNetwork() override;

public slots:
    void start();                                   // 在所属线程内创建 socket
    void connectToServer(const QString &host, quint16 port, const QString &name);
    void disconnectFromServer(bool manual = true);
    void sendChat(const QString &text);
    void sendPrivate(const QString &to, const QString &text);
    void setAutoReconnect(bool on);

signals:
    void connectedToServer(const QString &name);
    void disconnectedFromServer(const QString &reason, bool manual);
    void frameReceived(const QJsonObject &obj);
    void statusMessage(const QString &msg);
    void logLine(const QString &level, const QString &msg);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError err);
    void tryReconnect();
    void sendFrame(const QJsonObject &obj);

private:
    QTcpSocket *m_socket = nullptr;
    Protocol::FrameDecoder m_decoder;
    QTimer     *m_reconnectTimer = nullptr;
    QString     m_host;
    quint16     m_port = 0;
    QString     m_name;
    bool        m_manualClose = false;
    bool        m_autoReconnect = true;
    bool        m_wasConnected = false;
};
