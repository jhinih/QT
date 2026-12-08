#include "DeviceRegistry.h"
#include <QDateTime>

DeviceRegistry::DeviceRegistry(QObject* parent)
    : QObject(parent)
{
}

// 清掉某台设备的历史去重记录：设备重连后序号从头计数，
// 旧会话的 "id:seq" 不能再拦新会话的报文。
void DeviceRegistry::resetSeqHistory(const QString& deviceId)
{
    const QString prefix = deviceId + QLatin1Char(':');
    if (m_seenOrder.isEmpty())
        return;
    QStringList keep;
    keep.reserve(m_seenOrder.size());
    for (const QString& k : m_seenOrder) {
        if (k.startsWith(prefix))
            m_seen.remove(k);
        else
            keep.append(k);
    }
    m_seenOrder = keep;
}

bool DeviceRegistry::onMessage(const DeviceMessage& m)
{
    // 重复消息处理：以 "设备ID:序号" 去重，序号为 0 的控制消息不去重。
    // 注意重连场景：设备重连（或重启）后序号会从头计数，若直接查表会把新会话
    // 的报文全部误判成重复包丢弃（表现为重连后消息数不涨、心跳不刷新）。
    // 因此序号一旦回退，就视为新一轮会话，清掉该设备的历史去重记录。
    if (m.seq > 0) {
        auto prev = m_devices.find(m.deviceId);
        if (prev != m_devices.end() && prev->lastSeq > 0 && m.seq < prev->lastSeq) {
            resetSeqHistory(m.deviceId);
            prev->lastSeq = 0;
        }
    }
    const QString key = m.deviceId + QStringLiteral(":") + QString::number(m.seq);
    if (m.seq > 0 && m_seen.contains(key))
        return false;
    if (m.seq > 0) {
        m_seen.insert(key);
        m_seenOrder.append(key);
        while (m_seenOrder.size() > 2000)
            m_seen.remove(m_seenOrder.takeFirst());
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    DeviceInfo& d = m_devices[m.deviceId];
    // 首次出现的设备不算「恢复在线」：只有曾经离线过、这次又发来报文才算恢复
    const bool isNew      = d.id.isEmpty();
    const bool wasOffline = !isNew && !d.online;

    if (isNew) {
        d.id   = m.deviceId;
        d.name = m.payload.value(QStringLiteral("name")).toString(m.deviceId);
        d.type = m.payload.value(QStringLiteral("type")).toString(QStringLiteral("unknown"));
        d.connectionKey = m.peerAddress + QStringLiteral(":") + m.transport;
        m_keyToId.insert(d.connectionKey, m.deviceId);
    }
    d.lastSeen = now;
    d.online   = true;
    d.msgCount += 1;
    if (m.seq > 0)
        d.lastSeq = qMax(d.lastSeq, m.seq);
    if (!m.transport.isEmpty())
        d.transport = m.transport;
    if (!m.peerAddress.isEmpty())
        d.address = m.peerAddress;

    // ---- 心跳检测 ----
    // 任何报文（心跳 / 遥测 / 事件 / 应答）都证明设备活着，一律清掉超时标记；
    // 显式 heartbeat 报文额外累计次数并记录最近心跳时间。
    if (d.heartbeatTimedOut) {
        d.heartbeatTimedOut = false;
        emit alarmRaised(QStringLiteral("设备 %1 心跳恢复正常").arg(m.deviceId));
    }
    if (m.msgType == QStringLiteral("heartbeat")) {
        d.heartbeatCount += 1;
        d.lastHeartbeat = now;
    }

    if (m.msgType == QStringLiteral("telemetry")) {
        d.temp = m.payload.value(QStringLiteral("temp")).toDouble(d.temp);
        d.rssi = m.payload.value(QStringLiteral("rssi")).toInt(d.rssi);
    }
    if (m.msgType == QStringLiteral("event")) {
        emit alarmRaised(QStringLiteral("设备 %1 上报事件：%2")
                             .arg(m.deviceId,
                                  m.payload.value(QStringLiteral("text")).toString(QStringLiteral("event"))));
    }
    if (wasOffline)
        emit alarmRaised(QStringLiteral("设备 %1 已恢复在线").arg(m.deviceId));

    return true;
}

void DeviceRegistry::removeDevice(const QString& deviceId)
{
    auto it = m_devices.find(deviceId);
    if (it == m_devices.end())
        return;
    const QString key = it->connectionKey;
    m_devices.erase(it);
    if (!key.isEmpty()) m_keyToId.remove(key);
}

void DeviceRegistry::markOffline(const QString& connectionKey)
{
    const QString id = m_keyToId.value(connectionKey);
    if (id.isEmpty())
        return;
    auto it = m_devices.find(id);
    if (it != m_devices.end() && it->online) {
        it->online = false;
        it->heartbeatTimedOut = false;   // 离线设备不再计入心跳超时
        emit alarmRaised(QStringLiteral("设备 %1 连接断开，判定离线").arg(id));
    }
}

int DeviceRegistry::nextSeq()
{
    return ++m_seq;
}

PendingCommand DeviceRegistry::registerCommand(const QString& deviceId, const QString& name)
{
    PendingCommand c;
    c.seq      = nextSeq();
    c.deviceId = deviceId;
    c.name     = name;
    c.sentAt   = QDateTime::currentMSecsSinceEpoch();
    c.status   = QStringLiteral("pending");
    m_pending.insert(c.seq, c);
    return c;
}

bool DeviceRegistry::acknowledge(int seq, const QString& status, QString& deviceId)
{
    auto it = m_pending.find(seq);
    if (it == m_pending.end())
        return false;
    it->status = status;
    deviceId   = it->deviceId;
    return true;
}

QList<DeviceInfo> DeviceRegistry::devices() const
{
    return m_devices.values();
}

QList<PendingCommand> DeviceRegistry::commands() const
{
    return m_pending.values();
}

QStringList DeviceRegistry::deviceIds() const
{
    return m_devices.keys();
}

int DeviceRegistry::onlineCount() const
{
    int n = 0;
    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
        if (it->online) ++n;
    return n;
}

int DeviceRegistry::offlineCount() const
{
    int n = 0;
    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
        if (!it->online) ++n;
    return n;
}

QString DeviceRegistry::connectionKeyOf(const QString& deviceId) const
{
    auto it = m_devices.constFind(deviceId);
    return it != m_devices.constEnd() ? it->connectionKey : QString();
}

QList<PendingCommand> DeviceRegistry::expireCommands()
{
    QList<PendingCommand> out;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (auto it = m_pending.begin(); it != m_pending.end(); ++it) {
        if (it->status == QStringLiteral("pending") &&
            now - it->sentAt > Protocol::COMMAND_TIMEOUT_MS) {
            it->status = QStringLiteral("timeout");
            out.append(*it);
            emit alarmRaised(QStringLiteral("命令 seq=%1 对 %2 超时未应答")
                                 .arg(it->seq)
                                 .arg(it->deviceId));
        }
    }
    return out;
}

// 心跳检测：在线设备超过阈值仍无任何报文 -> 标记超时并告警一次。
// 只改心跳状态，不动 online 与连接本身，避免「手机没发心跳就被踢下线」。
QStringList DeviceRegistry::expireHeartbeats()
{
    QStringList out;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        if (!it->online || it->heartbeatTimedOut)
            continue;
        if (now - it->lastSeen > Protocol::HEARTBEAT_TIMEOUT_MS) {
            it->heartbeatTimedOut = true;
            out.append(it->id);
            emit alarmRaised(QStringLiteral("设备 %1 心跳超时：%2 秒未收到任何报文")
                                 .arg(it->id)
                                 .arg(Protocol::HEARTBEAT_TIMEOUT_MS / 1000));
        }
    }
    return out;
}

int DeviceRegistry::heartbeatOkCount() const
{
    int n = 0;
    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
        if (it->online && !it->heartbeatTimedOut) ++n;
    return n;
}

int DeviceRegistry::heartbeatTimeoutCount() const
{
    int n = 0;
    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
        if (it->online && it->heartbeatTimedOut) ++n;
    return n;
}

int DeviceRegistry::heartbeatTotal() const
{
    int n = 0;
    for (auto it = m_devices.constBegin(); it != m_devices.constEnd(); ++it)
        n += it->heartbeatCount;
    return n;
}

// 在线状态改由 TCP 连接决定：连接建立即在线（onMessage），
// 只有 onClientDisconnected -> markOffline 才标离线。
// 服务端仅在连接静置时推一条状态摘要，手机端被动接收即可，不刷屏。
