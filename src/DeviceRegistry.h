#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QList>
#include <QString>
#include <QStringList>
#include "Protocol.h"

struct DeviceInfo
{
    QString id;
    QString name;
    QString type;
    QString transport;
    QString address;
    QString connectionKey;
    qint64  lastSeen = 0;
    bool    online = false;
    int     msgCount = 0;
    double  temp = 0.0;
    int     rssi = 0;
    // 心跳检测：显式 heartbeat 报文计数 + 最近一次心跳时间 + 超时标记
    int     heartbeatCount = 0;
    qint64  lastHeartbeat = 0;
    bool    heartbeatTimedOut = false;
    // 该设备最近一次上报的序号，用于识别「设备重连 / 重启后序号从头计数」
    int     lastSeq = 0;
};

struct PendingCommand
{
    int     seq = 0;
    QString deviceId;
    QString name;
    qint64  sentAt = 0;
    QString status;   // "pending" / "ok" / "timeout"
};

class DeviceRegistry : public QObject
{
    Q_OBJECT
public:
    explicit DeviceRegistry(QObject* parent = nullptr);

    // 返回 true 表示新消息；false 表示重复 seq，应丢弃
    bool onMessage(const DeviceMessage& m);
    void markOffline(const QString& connectionKey);
    void removeDevice(const QString& deviceId);   // 短指令 REG 改名时清理临时 ID
    int  nextSeq();
    PendingCommand registerCommand(const QString& deviceId, const QString& name);
    bool acknowledge(int seq, const QString& status, QString& deviceId);

    QList<DeviceInfo>     devices() const;
    QList<PendingCommand> commands() const;
    QStringList           deviceIds() const;
    int  onlineCount() const;
    int  offlineCount() const;
    QString connectionKeyOf(const QString& deviceId) const;

    QList<PendingCommand> expireCommands();

    // 心跳检测：在线设备超过 HEARTBEAT_TIMEOUT_MS 未收到任何报文，
    // 标记 heartbeatTimedOut 并告警一次；只改心跳状态，不改连接状态。
    // 返回本次「新变为超时」的设备 ID（用于日志/统计，不重复告警）。
    QStringList expireHeartbeats();

    // 心跳/连接统计（供总览页与 summary.json 使用）
    int heartbeatOkCount() const;        // 在线且心跳正常
    int heartbeatTimeoutCount() const;   // 在线但心跳超时
    int heartbeatTotal() const;          // 所有设备的显式心跳累计次数
    // 在线状态以 TCP 连接为准：连接即在线、断开才离线（markOffline）。

signals:
    void alarmRaised(const QString& text);

private:
    // 清掉某台设备的历史去重记录（设备重连、序号从头计数时调用）
    void resetSeqHistory(const QString& deviceId);

    QHash<QString, DeviceInfo> m_devices;       // deviceId -> info
    QHash<QString, QString>    m_keyToId;       // connectionKey -> deviceId
    QHash<int, PendingCommand> m_pending;
    QSet<QString>              m_seen;          // "id:seq"
    QStringList                m_seenOrder;     // FIFO，限制 2000 条
    int m_seq = 100;
};
