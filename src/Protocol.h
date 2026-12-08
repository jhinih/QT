#pragma once

#include <QString>
#include <QStringList>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QDateTime>

struct DeviceMessage
{
    QString deviceId;
    QString msgType;
    qint64  timestamp = 0;
    int     seq = 0;
    QJsonObject payload;
    QString transport;    // "tcp" / "udp" / "internal"
    QString peerAddress;  // 对端 IP
    QString direction;    // "in" / "out"
    QString raw;          // 原始报文
};

struct LogEntry
{
    QString time;
    QString direction;
    QString transport;
    QString deviceId;
    QString msgType;
    QString raw;
    QString level;        // "info" / "warn"
};

// 短指令解析结果：
// NotShort = 不是短指令（按标准 JSON 处理）；Ok = 已转成标准 JSON；
// Help = 请求帮助（仅回显，不入库）；Invalid = 短指令格式错误（回显提示，不入库）
enum class ShortCommandResult { NotShort, Ok, Help, Invalid };

namespace Protocol
{
    constexpr quint16 TCP_PORT = 9000;
    constexpr quint16 UDP_PORT = 9001;

    // 在线判定 = TCP 连接存在与否；手机端完全不需要定时发心跳。
    // 保活不做成「每几秒刷一行」：只有连接静置满 KEEPALIVE_IDLE_MS、
    // 且期间没有任何收发时，才推一条带统计的状态摘要；手机一操作就重新计时。
    constexpr int KEEPALIVE_POLL_MS  = 1000;   // 状态检查周期
    constexpr int KEEPALIVE_IDLE_MS  = 15000; // 静置多久才推一条状态摘要

    // 心跳检测阈值：设备超过该时长没有任何报文（心跳 / 遥测 / 事件均算存活），
    // 判为「心跳超时」并产生一条告警，同时把设备标黄。
    // 注意：心跳超时只影响「心跳状态」，不影响「连接状态」——TCP 还在就仍算在线，
    // 只有连接真正断开才会判离线。60 秒的窗口足够手机端从容操作，又确实能检出静默失联。
    constexpr int HEARTBEAT_TIMEOUT_MS = 60000;
    // 心跳状态每秒检查一次（与业务 tick 同频）
    constexpr int HEARTBEAT_POLL_MS    = 1000;
    // WorkBuddy 通道已停用（2026-12-08）：outbox 轮询周期暂不参与编译。
    // constexpr int OUTBOX_POLL_MS     = 500;
    // 命令应答窗口 30 秒，留出手机端看命令、手敲 ACK 的时间。
    // 想调时间只改这一处常量，无需动业务代码。
    constexpr int COMMAND_TIMEOUT_MS = 30000;

    inline QJsonObject makeMessage(const QString& id, const QString& type,
                                   int seq, const QJsonObject& payload = QJsonObject())
    {
        QJsonObject o;
        o.insert(QStringLiteral("device_id"), id);
        o.insert(QStringLiteral("msg_type"), type);
        o.insert(QStringLiteral("timestamp"), QDateTime::currentMSecsSinceEpoch());
        o.insert(QStringLiteral("seq"), seq);
        o.insert(QStringLiteral("payload"), payload);
        return o;
    }

    inline QByteArray toLine(const QJsonObject& o)
    {
        return QJsonDocument(o).toJson(QJsonDocument::Compact) + "\n";
    }

    inline bool parseLine(const QByteArray& line, DeviceMessage& out, QString& error)
    {
        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(line.trimmed(), &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
            error = QStringLiteral("JSON 解析失败：%1").arg(pe.errorString());
            return false;
        }
        const QJsonObject o = doc.object();
        if (!o.contains(QStringLiteral("device_id")) ||
            !o.contains(QStringLiteral("msg_type"))) {
            error = QStringLiteral("缺少必填字段 device_id / msg_type");
            return false;
        }
        out.deviceId  = o.value(QStringLiteral("device_id")).toString();
        out.msgType   = o.value(QStringLiteral("msg_type")).toString();
        out.timestamp = static_cast<qint64>(o.value(QStringLiteral("timestamp")).toDouble());
        out.seq       = o.value(QStringLiteral("seq")).toInt(0);
        out.payload   = o.value(QStringLiteral("payload")).toObject();
        out.raw       = QString::fromUtf8(line.trimmed());
        return true;
    }

    // 手机端短指令：把一行「人话」转成与标准协议完全一致的 JSON 报文。
    // 业务层、数据库、日志、桥接文件看到的仍是标准 JSON，无需任何改动。
    // line       : 去掉换行的一行原始输入
    // assignedId : 连接建立时服务端自动分配的稳定设备 ID
    // seq        : 该连接上的自增序号（避免短指令被去重）
    // out         : 转换后的标准 JSON 对象（Ok 时有效）
    // reply       : 回写给手机的可读提示（Ok / Help / Invalid 时有效）
    // renamedId   : REG <新名称> 时返回新 ID，供接入层更新路由表
    inline ShortCommandResult parseShortCommand(const QByteArray& line,
                                                const QString& assignedId,
                                                int seq,
                                                QJsonObject& out,
                                                QString& reply,
                                                QString& renamedId)
    {
        const QByteArray b = line.trimmed();
        if (b.isEmpty())
            return ShortCommandResult::NotShort;
        if (b.startsWith('{') || b.startsWith('['))
            return ShortCommandResult::NotShort;   // 标准 JSON，交给 parseLine

        const QStringList tok = QString::fromUtf8(b)
                                     .split(QRegularExpression(QStringLiteral("\\s+")),
                                            Qt::SkipEmptyParts);
        if (tok.isEmpty())
            return ShortCommandResult::NotShort;

        const QString verb = tok.at(0).toUpper();
        const auto arg = [&tok](int i) -> QString {
            return i < tok.size() ? tok.at(i) : QString();
        };

        auto build = [&](const QString& type, int s, const QJsonObject& payload,
                         const QString& okText) {
            out = makeMessage(assignedId, type, s, payload);
            reply = okText;
            return ShortCommandResult::Ok;
        };

        if (verb == QStringLiteral("HELP") || verb == QStringLiteral("?") ||
            verb == QStringLiteral("H")) {
            reply = QStringLiteral(
                "[短指令帮助] 行尾可不加换行，大小写不敏感\n"
                "  REG phone-01   改名           T 26.5 -55   上报温度\n"
                "  ACK 101        应答命令（30 秒窗口）\n"
                "  E 文本         上报事件       INFO         立即查看状态\n"
                "  QUIET          关闭状态提示   VERBOSE      恢复状态提示\n"
                "  HELP           本帮助\n"
                "\n"
                "[不刷屏] 在线只看 TCP 连接，断开才离线，不用发心跳。\n"
                "  平台不会每几秒刷一行：只在你静置 15 秒后才推一条带统计的\n"
                "  [状态 ...] 摘要；你一发数据就重新计时。QUIET 可彻底关闭。\n"
                "\n"
                "也可直接发送标准 JSON 报文，两者完全兼容。");
            return ShortCommandResult::Help;
        }

        if (verb == QStringLiteral("REG") || verb == QStringLiteral("R")) {
            const QString name = arg(1);
            renamedId = name.isEmpty() ? assignedId : name;
            QJsonObject p;
            p.insert(QStringLiteral("name"), renamedId);
            p.insert(QStringLiteral("type"), QStringLiteral("short-client"));
            out = makeMessage(renamedId, QStringLiteral("register"), seq, p);
            reply = QStringLiteral("OK 已注册为 %1").arg(renamedId);
            return ShortCommandResult::Ok;
        }

        if (verb == QStringLiteral("T") || verb == QStringLiteral("TELE") ||
            verb == QStringLiteral("TEMP")) {
            bool ok = false;
            const double temp = arg(1).toDouble(&ok);
            if (!ok) {
                reply = QStringLiteral("温度格式不对，示例：T 26.5");
                return ShortCommandResult::Invalid;
            }
            QJsonObject p;
            p.insert(QStringLiteral("temp"), temp);
            if (!arg(2).isEmpty()) p.insert(QStringLiteral("rssi"), arg(2).toInt());
            return build(QStringLiteral("telemetry"), seq, p,
                         QStringLiteral("OK 已记录温度 %1").arg(temp));
        }

        if (verb == QStringLiteral("HB") || verb == QStringLiteral("BEAT")) {
            return build(QStringLiteral("heartbeat"), seq, QJsonObject(),
                         QStringLiteral("OK 在线状态已刷新"));
        }

        if (verb == QStringLiteral("ACK") || verb == QStringLiteral("A")) {
            bool ok = false;
            const int ackSeq = arg(1).toInt(&ok);
            if (!ok || ackSeq <= 0) {
                reply = QStringLiteral("应答需要命令序号，示例：ACK 101");
                return ShortCommandResult::Invalid;
            }
            QJsonObject p;
            p.insert(QStringLiteral("status"), arg(2).isEmpty()
                                                   ? QStringLiteral("ok") : arg(2));
            p.insert(QStringLiteral("error"), QString());
            return build(QStringLiteral("ack"), ackSeq, p,
                         QStringLiteral("OK 已应答命令 seq=%1").arg(ackSeq));
        }

        if (verb == QStringLiteral("E") || verb == QStringLiteral("EVENT")) {
            QString text;
            for (int i = 1; i < tok.size(); ++i) {
                if (i > 1) text += QLatin1Char(' ');
                text += tok.at(i);
            }
            QJsonObject p;
            p.insert(QStringLiteral("text"),
                     text.isEmpty() ? QStringLiteral("event") : text);
            return build(QStringLiteral("event"), seq, p,
                         QStringLiteral("OK 已记录事件：%1").arg(text));
        }

        // ── WorkBuddy 通道已停用（2026-12-08，按需求整体注释）─────────────
        // 原实现保留在 #if 0 里备查。要恢复：删掉 #if 0 / #endif 与本段
        // 「未启用」分支，并同步恢复 NetworkServer 的 outbox 轮询与 Storage 的桥接写入。
#if 0
        // 手机 → WorkBuddy 专用通道：文本原样落进 bridge/inbox.jsonl，
        // WorkBuddy 读该文件即可拿到消息（msg_type = workbuddy）。
        if (verb == QStringLiteral("WB") || verb == QStringLiteral("W") ||
            verb == QStringLiteral("NOTE") || verb == QStringLiteral("MSG")) {
            QString text;
            for (int i = 1; i < tok.size(); ++i) {
                if (i > 1) text += QLatin1Char(' ');
                text += tok.at(i);
            }
            if (text.isEmpty()) {
                reply = QStringLiteral("发给 WorkBuddy 需要一段文字，示例：WB 帮我统计今天的温度");
                return ShortCommandResult::Invalid;
            }
            QJsonObject p;
            p.insert(QStringLiteral("text"), text);
            p.insert(QStringLiteral("channel"), QStringLiteral("workbuddy"));
            return build(QStringLiteral("workbuddy"), seq, p,
                         QStringLiteral("OK 已送达 WorkBuddy 收件箱：%1").arg(text));
        }
#endif
        // 停用期间的回应：明确告知该通道未启用，不要让它落到「未识别」里被当成打错字
        if (verb == QStringLiteral("WB") || verb == QStringLiteral("W") ||
            verb == QStringLiteral("NOTE") || verb == QStringLiteral("MSG")) {
            reply = QStringLiteral("WorkBuddy 通道未启用：当前版本只做设备通信监控。");
            return ShortCommandResult::Invalid;
        }

        reply = QStringLiteral("未识别「%1」。发送 HELP 查看支持的短指令。").arg(tok.at(0));
        return ShortCommandResult::Invalid;
    }
}
