#include "MonitorController.h"
#include <QTimer>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonArray>
#include <QNetworkInterface>
#include <QHostAddress>
#include <QAbstractSocket>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QClipboard>
#include <QJsonArray>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QUrl>
#include <QProcess>
#include <QDesktopServices>
#include <QStandardPaths>

MonitorController::MonitorController(QObject* parent)
    : QObject(parent)
{
    m_registry    = new DeviceRegistry(this);
    m_deviceModel = new DeviceModel(this);
    m_logModel    = new LogModel(this);
}

MonitorController::~MonitorController()
{
}

void MonitorController::start()
{
    QString ip = QStringLiteral("127.0.0.1");
    QString fallbackIp;
    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& ni : ifaces) {
        if (!(ni.flags() & QNetworkInterface::IsUp) ||
            !(ni.flags() & QNetworkInterface::IsRunning) ||
            (ni.flags() & QNetworkInterface::IsLoopBack))
            continue;
        const QList<QNetworkAddressEntry> entries = ni.addressEntries();
        for (const QNetworkAddressEntry& e : entries) {
            const QHostAddress a = e.ip();
            if (a.protocol() != QAbstractSocket::IPv4Protocol || a.isLoopback())
                continue;
            // 169.254.x.x 是 DHCP 失败时的 APIPA 占位地址，不可路由，跳过
            if (a.toString().startsWith(QStringLiteral("169.254."))) {
                if (fallbackIp.isEmpty()) fallbackIp = a.toString();
                continue;
            }
            ip = a.toString();
            break;
        }
        if (ip != QStringLiteral("127.0.0.1")) break;
    }
    if (ip == QStringLiteral("127.0.0.1") && !fallbackIp.isEmpty())
        ip = fallbackIp;  // 全部是 APIPA 时至少给出提示性地址
    m_serverInfo = QStringLiteral("TCP %1:%2  |  UDP %1:%3  |  手机/PC 连接 %1:%2")
                       .arg(ip)
                       .arg(Protocol::TCP_PORT)
                       .arg(Protocol::UDP_PORT);
    emit serverInfoChanged();

    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &MonitorController::onTick);
    m_timer->start(1000);

    connect(m_registry, &DeviceRegistry::alarmRaised, this,
            [this](const QString& text) {
                m_alarmCount += 1;
                setStatus(text);
                emit statsChanged();
            });

    setStatus(QStringLiteral("监控平台已启动，等待设备接入"));
    refreshDevices();
}

int MonitorController::onlineCount() const
{
    return m_registry->onlineCount();
}

int MonitorController::offlineCount() const
{
    return m_registry->offlineCount();
}

int MonitorController::heartbeatOkCount() const
{
    return m_registry->heartbeatOkCount();
}

int MonitorController::heartbeatTimeoutCount() const
{
    return m_registry->heartbeatTimeoutCount();
}

int MonitorController::heartbeatTotal() const
{
    return m_registry->heartbeatTotal();
}

void MonitorController::setSelectedDeviceId(const QString& v)
{
    if (m_selectedDeviceId == v) return;
    m_selectedDeviceId = v;
    emit selectedDeviceChanged();
}

QVariantMap MonitorController::selectedDevice() const
{
    QVariantMap m;
    const QList<DeviceInfo> list = m_registry->devices();
    for (const DeviceInfo& d : list) {
        if (d.id != m_selectedDeviceId) continue;
        m.insert(QStringLiteral("deviceId"), d.id);
        m.insert(QStringLiteral("name"), d.name);
        m.insert(QStringLiteral("type"), d.type);
        m.insert(QStringLiteral("transport"), d.transport);
        m.insert(QStringLiteral("address"), d.address);
        m.insert(QStringLiteral("status"),
                 d.online ? QStringLiteral("online") : QStringLiteral("offline"));
        m.insert(QStringLiteral("temp"), d.temp);
        m.insert(QStringLiteral("rssi"), d.rssi);
        m.insert(QStringLiteral("msgCount"), d.msgCount);
        m.insert(QStringLiteral("lastSeen"),
                 QDateTime::fromMSecsSinceEpoch(d.lastSeen).toString(QStringLiteral("HH:mm:ss")));
        // 心跳检测展示字段
        m.insert(QStringLiteral("heartbeatCount"), d.heartbeatCount);
        m.insert(QStringLiteral("lastHeartbeat"),
                 d.lastHeartbeat > 0
                     ? QDateTime::fromMSecsSinceEpoch(d.lastHeartbeat)
                           .toString(QStringLiteral("HH:mm:ss"))
                     : QStringLiteral("-"));
        m.insert(QStringLiteral("heartbeatState"),
                 !d.online ? QStringLiteral("offline")
                           : (d.heartbeatTimedOut ? QStringLiteral("timeout")
                                                  : QStringLiteral("ok")));
        m.insert(QStringLiteral("heartbeatTimeoutSec"), Protocol::HEARTBEAT_TIMEOUT_MS / 1000);
        break;
    }
    return m;
}

QStringList MonitorController::deviceIds() const
{
    return m_registry->deviceIds();
}

QVariantList MonitorController::commands() const
{
    QVariantList out;
    const QList<PendingCommand> list = m_registry->commands();
    for (const PendingCommand& c : list) {
        QVariantMap m;
        m.insert(QStringLiteral("seq"), c.seq);
        m.insert(QStringLiteral("deviceId"), c.deviceId);
        m.insert(QStringLiteral("name"), c.name);
        m.insert(QStringLiteral("status"), c.status);
        out.append(m);
    }
    return out;
}

QStringList MonitorController::commandTemplates() const
{
    QStringList l;
    l << QStringLiteral("set_switch")
      << QStringLiteral("set_interval")
      << QStringLiteral("reboot")
      << QStringLiteral("query_status");
    return l;
}

void MonitorController::setLogFilter(const QString& v)
{
    if (m_logFilter == v) return;
    m_logFilter = v;
    m_logModel->setFilter(v);
    emit logFilterChanged();
}

void MonitorController::sendCommand(const QString& deviceId, const QString& name,
                                    const QString& paramsJson)
{
    if (deviceId.isEmpty()) {
        setStatus(QStringLiteral("请先在设备列表中选择目标设备"));
        return;
    }

    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(paramsJson.trimmed().toUtf8(), &pe);
    QJsonObject params;
    if (pe.error == QJsonParseError::NoError && doc.isObject())
        params = doc.object();

    const PendingCommand c = m_registry->registerCommand(deviceId, name);
    QJsonObject payload;
    payload.insert(QStringLiteral("command"), name);
    payload.insert(QStringLiteral("params"), params);
    // 一键应答模板：手机收到命令即可看到「直接回复 ACK <seq>」，无需手抄 JSON
    payload.insert(QStringLiteral("ack_short"),
                   QStringLiteral("ACK %1").arg(c.seq));
    payload.insert(QStringLiteral("hint"),
                   QStringLiteral("请在 %1 秒内回复：ACK %2（不用掐时间，随时可回）")
                       .arg(Protocol::COMMAND_TIMEOUT_MS / 1000).arg(c.seq));
    const QJsonObject msg = Protocol::makeMessage(deviceId, QStringLiteral("command"),
                                                   c.seq, payload);
    const QByteArray line = Protocol::toLine(msg);

    emit dispatchToNetwork(deviceId, line);
    emit persistCommand(c.seq, deviceId, name, QStringLiteral("pending"));
    emit persistMessage(QString::fromUtf8(line.trimmed()), QStringLiteral("out"),
                        QStringLiteral("tcp"), deviceId, QStringLiteral("command"), c.seq);

    LogEntry e;
    e.time      = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    e.direction = QStringLiteral("out");
    e.transport = QStringLiteral("tcp");
    e.deviceId  = deviceId;
    e.msgType   = QStringLiteral("command");
    e.raw       = QString::fromUtf8(line.trimmed());
    e.level     = QStringLiteral("info");
    appendLog(e);
    m_messageCount += 1;
    m_outboundCount += 1;

    emit commandsChanged();
    emit statsChanged();
    setStatus(QStringLiteral("已向 %1 下发命令 %2 (seq=%3)，等待应答")
                  .arg(deviceId).arg(name).arg(c.seq));
}

void MonitorController::exportCsv()
{
    // 固定路径版：仅用于 --auto-export-at 之类的脚本化验收，
    // 正常使用走 exportCsvTo()（系统另存为对话框，用户自己选位置）。
    const QString path = QCoreApplication::applicationDirPath()
                         + QStringLiteral("/messages_export.csv");
    m_lastExportPath = path;
    emit requestExport(path);
    setStatus(QStringLiteral("正在导出 CSV：%1").arg(path));
}

void MonitorController::exportCsvTo(const QUrl& target)
{
    // QML 的 FileDialog 给出的是 file:// URL，转成本地路径再交给存储线程
    QString path = target.isLocalFile() ? target.toLocalFile() : target.toString();
    path = path.trimmed();
    if (path.isEmpty())
        return;
    // 用户没写扩展名时补 .csv（对话框的 defaultSuffix 一般已处理，这里兜底）
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive))
        path += QStringLiteral(".csv");

    m_lastExportPath = path;
    emit requestExport(path);
    setStatus(QStringLiteral("正在导出 CSV：%1").arg(path));
}

QUrl MonitorController::defaultExportFolder() const
{
    // 默认落在「文档」目录，其次「下载」，都没有就退到用户主目录
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (dir.isEmpty() || !QDir(dir).exists())
        dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty() || !QDir(dir).exists())
        dir = QDir::homePath();
    return QUrl::fromLocalFile(dir);
}

QUrl MonitorController::defaultExportFile() const
{
    // 带时间戳的默认文件名，连续导出不会覆盖上一次
    const QString name = QStringLiteral("messages_export_%1.csv")
                             .arg(QDateTime::currentDateTime().toString(
                                 QStringLiteral("yyyyMMdd_HHmmss")));
    QString dir = defaultExportFolder().toLocalFile();
    return QUrl::fromLocalFile(dir + QLatin1Char('/') + name);
}

void MonitorController::revealExportFile()
{
    // 优先定位最近一次真正导出的文件（用户可能另存到了任意目录）
    const QString path = m_lastExportPath.isEmpty()
                             ? QCoreApplication::applicationDirPath()
                                   + QStringLiteral("/messages_export.csv")
                             : m_lastExportPath;
    if (!QFile::exists(path)) {
        setStatus(QStringLiteral("还没有导出文件：%1").arg(path));
        return;
    }
#ifdef Q_OS_WIN
    // Explorer 的 /select, 参数能直接选中该文件，比只打开目录更省事
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            { QStringLiteral("/select,") + QDir::toNativeSeparators(path) });
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}

QString MonitorController::ackTemplate(int seq) const
{
    return QStringLiteral("ACK %1").arg(seq);
}

void MonitorController::copyToClipboard(const QString& text)
{
    if (QClipboard* cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        setStatus(QStringLiteral("已复制：%1").arg(text));
    }
}

void MonitorController::onDeviceRenamed(const QString& oldId, const QString& newId)
{
    if (oldId == newId) return;
    m_registry->removeDevice(oldId);
    emit removeDeviceRecord(oldId);
    refreshDevices();
    setStatus(QStringLiteral("设备已注册为 %1").arg(newId));
}

// ─────────────────────────────────────────────────────────────────────────
// WorkBuddy 通道已停用（2026-12-08）：桥接信息同步与回复落库整体保留备查
// ─────────────────────────────────────────────────────────────────────────
#if 0
void MonitorController::onBridgeUpdated(const QString& path, int lines)
{
    m_bridgeInfo = path;
    m_bridgeLines = lines;
    emit bridgeInfoChanged();
}

void MonitorController::onWorkBuddyReply(const QString& deviceId, const QString& text,
                                         const QString& from)
{
    // 回复已经由接入层推给手机；这里补上「出站报文」的持久化与界面反馈
    QJsonObject p;
    p.insert(QStringLiteral("text"), text);
    p.insert(QStringLiteral("from"), from);
    p.insert(QStringLiteral("channel"), QStringLiteral("workbuddy"));
    const QJsonObject msg = Protocol::makeMessage(
        deviceId, QStringLiteral("workbuddy_reply"), 0, p);
    const QString raw = QString::fromUtf8(QJsonDocument(msg).toJson(QJsonDocument::Compact));

    emit persistMessage(raw, QStringLiteral("out"), QStringLiteral("tcp"),
                        deviceId, QStringLiteral("workbuddy_reply"), 0);

    LogEntry e;
    e.time      = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    e.direction = QStringLiteral("out");
    e.transport = QStringLiteral("tcp");
    e.deviceId  = deviceId;
    e.msgType   = QStringLiteral("workbuddy_reply");
    e.raw       = raw;
    e.level     = QStringLiteral("info");
    appendLog(e);
    m_messageCount += 1;
    m_outboundCount += 1;

    m_lastWorkBuddyReply = QStringLiteral("[%1] %2 → %3：%4")
                               .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")))
                               .arg(from).arg(deviceId).arg(text);
    emit lastWorkBuddyReplyChanged();
    emit statsChanged();
    setStatus(QStringLiteral("WorkBuddy 回复已推送到 %1").arg(deviceId));
}
#endif   // WorkBuddy 通道已停用

void MonitorController::onRawMessage(const QString& line, const QString& transport,
                                     const QString& peer)
{
    DeviceMessage m;
    QString error;
    LogEntry e;
    e.time      = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    e.direction = QStringLiteral("in");
    e.transport = transport;
    e.raw       = line.trimmed();
    e.level     = QStringLiteral("info");

    if (!Protocol::parseLine(line.toUtf8(), m, error)) {
        e.deviceId = QStringLiteral("-");
        e.msgType  = QStringLiteral("invalid");
        e.level    = QStringLiteral("warn");
        e.raw      = line.trimmed() + QStringLiteral(" | ") + error;
        appendLog(e);
        emit persistMessage(e.raw, QStringLiteral("in"), transport,
                            QStringLiteral("-"), QStringLiteral("invalid"), 0);
        m_alarmCount += 1;
        setStatus(QStringLiteral("检测到非法报文，已记录并忽略"));
        emit statsChanged();
        return;
    }

    m.transport   = transport;
    m.peerAddress = peer;
    m.direction   = QStringLiteral("in");

    // 广播发现只用于链路记录，不参与设备注册与在线状态判定
    if (m.msgType == QStringLiteral("discover") ||
        m.msgType == QStringLiteral("discover_reply")) {
        e.deviceId = m.deviceId;
        e.msgType  = m.msgType;
        appendLog(e);
        m_messageCount += 1;
        m_inboundCount += 1;
        emit persistMessage(m.raw, QStringLiteral("in"), transport,
                            m.deviceId, m.msgType, m.seq);
        return;
    }

    const bool fresh = m_registry->onMessage(m);
    if (!fresh) {
        e.deviceId = m.deviceId;
        e.msgType  = m.msgType;
        e.level    = QStringLiteral("warn");
        e.raw      = e.raw + QStringLiteral(" | 重复 seq，已去重");
        appendLog(e);
        return;
    }

    e.deviceId = m.deviceId;
    e.msgType  = m.msgType;
    appendLog(e);
    m_messageCount += 1;
    m_inboundCount += 1;
    emit persistMessage(m.raw, QStringLiteral("in"), transport, m.deviceId, m.msgType, m.seq);

    if (m.msgType == QStringLiteral("register")) {
        emit persistDevice(m.deviceId,
                           m.payload.value(QStringLiteral("name")).toString(m.deviceId),
                           m.payload.value(QStringLiteral("type")).toString(QStringLiteral("unknown")),
                           transport, peer);
    }
    if (m.msgType == QStringLiteral("ack")) {
        QString dev;
        const QString st = m.payload.value(QStringLiteral("status")).toString(QStringLiteral("ok"));
        if (m_registry->acknowledge(m.seq, st, dev)) {
            emit persistCommand(m.seq, dev, QString(), st);
            emit commandsChanged();
            setStatus(QStringLiteral("设备 %1 应答命令 seq=%2：%3").arg(dev).arg(m.seq).arg(st));
        }
    }

    refreshDevices();
}

void MonitorController::onClientConnected(const QString& key, const QString& deviceId)
{
    Q_UNUSED(deviceId);
    m_totalConnections += 1;
    m_peakOnline = qMax(m_peakOnline, m_registry->onlineCount());
    setStatus(QStringLiteral("新连接接入：%1（累计接入 %2 次）")
                  .arg(key).arg(m_totalConnections));
    emit statsChanged();
}

QVariantList MonitorController::deviceLogs(const QString& deviceId, int limit) const
{
    QVariantList out;
    const QVector<LogEntry> list = m_logModel->entriesOf(deviceId, limit);
    for (const LogEntry& e : list) {
        QVariantMap m;
        m.insert(QStringLiteral("time"),      e.time);
        m.insert(QStringLiteral("direction"), e.direction);
        m.insert(QStringLiteral("transport"), e.transport);
        m.insert(QStringLiteral("msgType"),   e.msgType);
        m.insert(QStringLiteral("raw"),       e.raw);
        m.insert(QStringLiteral("level"),     e.level);
        out.append(m);
    }
    return out;
}

QString MonitorController::helpText() const
{
    return QStringLiteral(
        "【手机 / PC 客户端接入】\n"
        "  用任意 TCP 调试工具连接 PC-IP:%1（裸 TCP，不是 HTTP），连上即自动注册并回显设备 ID。\n"
        "  标准 JSON 报文：{\"device_id\":\"phone-01\",\"msg_type\":\"telemetry\",\"seq\":1,\n"
        "                    \"timestamp\":0,\"payload\":{\"temp\":26.5}}\n"
        "  行尾换行可选；一条连接可连续发送多条报文，支持粘包 / 半包。\n"
        "\n"
        "【短指令（行尾不用换行，大小写不敏感）】\n"
        "  REG phone-01   注册 / 改名          T 26.5 -55   上报温度与信号\n"
        "  HB             发送心跳             ACK 101      应答命令（%2 秒窗口）\n"
        "  E 文本         上报事件             INFO         立即查看状态\n"
        "  QUIET          关闭状态摘要         VERBOSE      恢复状态摘要\n"
        "  HELP           本帮助\n"
        "\n"
        "【心跳检测】\n"
        "  在线 = TCP 连接存在；断开才判离线。设备超过 %3 秒没有任何报文，\n"
        "  标记「心跳超时」并告警一次；收到任意报文即自动恢复正常。\n"
        "\n"
        "【命令与应答】\n"
        "  在「命令下发」页选择设备与命令，平台下发 command 报文并附带 ACK 序号；\n"
        "  设备回复 ack 后状态变「已应答」，超过 %2 秒未回则标「超时」。\n"
        "\n"
        "【拓展能力】\n"
        "  UDP %4 端口广播发现（discover / discover_reply）、连接统计、\n"
        "  断线重连（模拟器）、消息导出 CSV（monitor.db → messages_export.csv）。")
        .arg(Protocol::TCP_PORT)
        .arg(Protocol::COMMAND_TIMEOUT_MS / 1000)
        .arg(Protocol::HEARTBEAT_TIMEOUT_MS / 1000)
        .arg(Protocol::UDP_PORT);
}

void MonitorController::onClientDisconnected(const QString& key, const QString& deviceId)
{
    Q_UNUSED(deviceId);
    m_registry->markOffline(key);
    refreshDevices();
    setStatus(QStringLiteral("连接断开：%1").arg(key));
}

void MonitorController::onServerLog(const QString& text)
{
    LogEntry e;
    e.time      = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    e.direction = QStringLiteral("in");
    e.transport = QStringLiteral("system");
    e.deviceId  = QStringLiteral("server");
    e.msgType   = QStringLiteral("log");
    e.raw       = text;
    e.level     = QStringLiteral("info");
    appendLog(e);
    emit persistMessage(text, QStringLiteral("in"), QStringLiteral("system"),
                        QStringLiteral("server"), QStringLiteral("log"), 0);
}

void MonitorController::onExportFinished(bool ok, const QString& path, int rows)
{
    if (ok) m_lastExportPath = path;   // 供「打开所在文件夹」定位
    setStatus(ok ? QStringLiteral("CSV 导出完成：%1").arg(path)
                 : QStringLiteral("CSV 导出失败：%1").arg(path));
    emit exportDone(ok, path, rows);
}

void MonitorController::onTick()
{
    const QList<PendingCommand> expired = m_registry->expireCommands();
    for (const PendingCommand& c : expired) {
        emit persistCommand(c.seq, c.deviceId, c.name, QStringLiteral("timeout"));
        setStatus(QStringLiteral("命令 seq=%1 对 %2 超时未应答，已记录")
                      .arg(c.seq).arg(c.deviceId));
    }
    if (!expired.isEmpty()) emit commandsChanged();

    // 心跳检测：在线设备超过 HEARTBEAT_TIMEOUT_MS 未收到任何报文，
    // 标记「心跳超时」并告警一次；只改心跳状态，不把设备踢下线。
    const QStringList hbLost = m_registry->expireHeartbeats();
    if (!hbLost.isEmpty())
        refreshDevices();   // 设备列表 / 详情立即变黄

    // WorkBuddy 通道已停用（2026-12-08）：不再对外输出 summary.json 状态快照。
    // 统计数字仍在界面上实时显示，只是不再落文件。
#if 0
    // 每秒刷新一份状态快照，供 WorkBuddy 读取后统计 / 生成报告
    QJsonObject snap;
    snap.insert(QStringLiteral("app"), QStringLiteral("QtDeviceMonitor"));
    snap.insert(QStringLiteral("updated_at"),
               QDateTime::currentDateTime().toString(Qt::ISODate));
    snap.insert(QStringLiteral("online"), m_registry->onlineCount());
    snap.insert(QStringLiteral("offline"), m_registry->offlineCount());
    snap.insert(QStringLiteral("alarms"), m_alarmCount);
    snap.insert(QStringLiteral("messages"), m_messageCount);
    snap.insert(QStringLiteral("bridge_lines"), m_bridgeLines);
    snap.insert(QStringLiteral("last_workbuddy_reply"), m_lastWorkBuddyReply);
    // 心跳检测与连接统计
    snap.insert(QStringLiteral("heartbeat_ok"), m_registry->heartbeatOkCount());
    snap.insert(QStringLiteral("heartbeat_timeout"), m_registry->heartbeatTimeoutCount());
    snap.insert(QStringLiteral("heartbeat_total"), m_registry->heartbeatTotal());
    snap.insert(QStringLiteral("heartbeat_timeout_sec"), Protocol::HEARTBEAT_TIMEOUT_MS / 1000);
    snap.insert(QStringLiteral("total_connections"), m_totalConnections);
    snap.insert(QStringLiteral("peak_online"), m_peakOnline);
    snap.insert(QStringLiteral("inbound"), m_inboundCount);
    snap.insert(QStringLiteral("outbound"), m_outboundCount);

    QJsonArray devs;
    const QList<DeviceInfo> list = m_registry->devices();
    for (const DeviceInfo& d : list) {
        QJsonObject o;
        o.insert(QStringLiteral("device_id"), d.id);
        o.insert(QStringLiteral("type"), d.type);
        o.insert(QStringLiteral("transport"), d.transport);
        o.insert(QStringLiteral("address"), d.address);
        o.insert(QStringLiteral("online"), d.online);
        o.insert(QStringLiteral("msg_count"), d.msgCount);
        o.insert(QStringLiteral("temp"), d.temp);
        o.insert(QStringLiteral("rssi"), d.rssi);
        o.insert(QStringLiteral("heartbeat_count"), d.heartbeatCount);
        o.insert(QStringLiteral("heartbeat_timed_out"), d.heartbeatTimedOut);
        devs.append(o);
    }
    snap.insert(QStringLiteral("devices"), devs);

    QJsonArray cmds;
    const QList<PendingCommand> pending = m_registry->commands();
    for (const PendingCommand& c : pending) {
        QJsonObject o;
        o.insert(QStringLiteral("seq"), c.seq);
        o.insert(QStringLiteral("device_id"), c.deviceId);
        o.insert(QStringLiteral("name"), c.name);
        o.insert(QStringLiteral("status"), c.status);
        cmds.append(o);
    }
    snap.insert(QStringLiteral("commands"), cmds);
    emit writeBridgeSummary(QString::fromUtf8(QJsonDocument(snap).toJson(QJsonDocument::Indented)));
#endif   // WorkBuddy 通道已停用
}

void MonitorController::refreshDevices()
{
    const QList<DeviceInfo> list = m_registry->devices();
    m_deviceModel->resetFrom(list);

    // 选中项跟随设备表：原来选中的设备被删除（如 REG 改名清掉了临时 ID）时，
    // 自动改选一台在线设备，避免详情页停在已不存在的 dev-xxxx 上。
    bool stillExists = false;
    for (const DeviceInfo& d : list) {
        if (d.id == m_selectedDeviceId) { stillExists = true; break; }
    }
    if (!stillExists) {
        QString pick;
        for (const DeviceInfo& d : list) {
            if (!d.online) continue;
            if (pick.isEmpty() || d.id < pick) pick = d.id;   // 在线优先，取字典序最小，结果稳定
        }
        if (pick.isEmpty() && !list.isEmpty()) pick = list.first().id;
        if (pick != m_selectedDeviceId) {
            m_selectedDeviceId = pick;
            emit selectedDeviceChanged();
        }
    }

    m_peakOnline = qMax(m_peakOnline, m_registry->onlineCount());
    emit devicesChangedSignal();
    emit statsChanged();
}

void MonitorController::setStatus(const QString& text)
{
    m_statusText = text;
    emit statusTextChanged();
}

void MonitorController::appendLog(const LogEntry& e)
{
    m_logModel->append(e);
}
