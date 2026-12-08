#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QByteArray>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QHostAddress>
#include <QTimer>
#include <QList>

// 通信接入层：运行在独立 QThread，只负责字节流与连接，不做业务判断
class NetworkServer : public QObject
{
    Q_OBJECT
public:
    explicit NetworkServer(QObject* parent = nullptr);

public slots:
    void start();
    void stop();
    void sendToDevice(const QString& deviceId, const QByteArray& line);

signals:
    void messageReceived(const QString& line, const QString& transport, const QString& peer);
    void clientConnected(const QString& key, const QString& deviceId);
    void clientDisconnected(const QString& key, const QString& deviceId);
    void serverLog(const QString& text);
    void deviceRenamed(const QString& oldId, const QString& newId);
    // WorkBuddy 通道已停用（2026-12-08）：回复推送信号一并注释。
    // void replyPushed(const QString& deviceId, const QString& text, const QString& from);

private slots:
    void onNewConnection();
    void onSocketReadyRead();
    void onSocketDisconnected();
    void onUdpReadyRead();
    void onKeepaliveTick();   // 仅在连接静置时推一条状态摘要（不刷屏）
    // WorkBuddy 通道已停用：outbox 轮询不再启动
    // void onOutboxTick();   // 轮询 bridge/outbox.jsonl，把回复推回手机

private:
    void handleLine(QTcpSocket* socket, const QByteArray& line);
    // 从缓冲区切出所有「完整 JSON 对象」，兼容手机 App 不追加换行的情况
    static QList<QByteArray> takeJsonObjects(QByteArray& buf);
    static bool isIncompleteJson(const QByteArray& b);
    void flushPending(QTcpSocket* socket);
    // 连接建立即分配稳定 ID、回显欢迎信息、并自动注册一台在线设备
    void greetConnection(QTcpSocket* socket, const QString& peerKey);
    void writeReply(QTcpSocket* socket, const QString& text);
    // void setupBridgeWatcher();   // WorkBuddy 通道已停用
    void pushStatus(QTcpSocket* socket, const QString& prefix);
    // QUIET / VERBOSE / INFO 属接入层本地指令，不产生业务报文
    bool handleLocalCommand(QTcpSocket* socket, const QString& line);

    QTcpServer* m_server = nullptr;
    QUdpSocket* m_udp    = nullptr;
    QTimer*     m_keepaliveTimer = nullptr;   // 状态摘要检查定时器
    // WorkBuddy 通道已停用：以下成员暂不参与编译
    // QTimer*     m_outboxTimer    = nullptr;
    // QString     m_bridgeDir;
    // QString     m_outboxPath;
    // qint64      m_outboxOffset = 0;

    QHash<QTcpSocket*, QByteArray> m_buffers;
    QHash<QTcpSocket*, QString>    m_keys;       // socket -> "ip:port"
    QHash<QString, QTcpSocket*>    m_byId;       // deviceId -> socket
    QHash<QTcpSocket*, QString>    m_idBySocket;
    QHash<QTcpSocket*, QTimer*>    m_flushTimers; // 半包/无换行兜底计时器
    QHash<QTcpSocket*, QString>    m_assignedIds; // 连接建立时自动分配的 ID
    QHash<QTcpSocket*, int>        m_shortSeqs;   // 短指令自增序号
    QHash<QTcpSocket*, qint64>     m_lastIn;       // 最近一次收到数据
    QHash<QTcpSocket*, qint64>     m_lastOut;      // 最近一次向该连接推送
    QSet<QTcpSocket*>              m_quietSockets;  // 已关闭状态摘要的连接
    int                            m_recvFrames = 0; // 累计收到的报文帧数
};
