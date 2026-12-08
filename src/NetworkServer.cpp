#include "NetworkServer.h"
#include "Protocol.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QStringList>
#include <QDateTime>

NetworkServer::NetworkServer(QObject* parent)
    : QObject(parent)
{
}

void NetworkServer::start()
{
    // QTcpServer / QUdpSocket 必须在本对象所属的线程（工作线程）中创建
    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection, this, &NetworkServer::onNewConnection);
    if (!m_server->listen(QHostAddress::Any, Protocol::TCP_PORT))
        emit serverLog(QStringLiteral("TCP 监听失败：%1").arg(m_server->errorString()));
    else
        emit serverLog(QStringLiteral("TCP 已监听端口 %1").arg(Protocol::TCP_PORT));

    m_udp = new QUdpSocket(this);
    connect(m_udp, &QUdpSocket::readyRead, this, &NetworkServer::onUdpReadyRead);
    if (!m_udp->bind(QHostAddress::Any, Protocol::UDP_PORT, QUdpSocket::ShareAddress))
        emit serverLog(QStringLiteral("UDP 绑定失败：%1").arg(m_udp->errorString()));
    else
        emit serverLog(QStringLiteral("UDP 已绑定端口 %1").arg(Protocol::UDP_PORT));

    // 状态摘要：每秒检查一次，但只有连接真的静置满 KEEPALIVE_IDLE_MS 才推一条。
    // 手机在操作时完全不会被打断，屏幕不再被心跳刷满。
    m_keepaliveTimer = new QTimer(this);
    m_keepaliveTimer->setInterval(Protocol::KEEPALIVE_POLL_MS);
    connect(m_keepaliveTimer, &QTimer::timeout, this, &NetworkServer::onKeepaliveTick);
    m_keepaliveTimer->start();
    emit serverLog(QStringLiteral("状态摘要检查已启动：静置 %1 秒才推一条，操作时完全不打扰")
                       .arg(Protocol::KEEPALIVE_IDLE_MS / 1000));

    // WorkBuddy 通道已停用（2026-12-08）：不再创建 bridge/outbox.jsonl、不再轮询。
    // 恢复时把下面这行注释去掉即可。
    // setupBridgeWatcher();
}

// ─────────────────────────────────────────────────────────────────────────
// WorkBuddy 桥接：outbox 轮询（已停用，整体保留备查）
// ─────────────────────────────────────────────────────────────────────────
#if 0
void NetworkServer::setupBridgeWatcher()
{
    // bridge/ 与 Storage 保持一致：都在 exe 同级目录
    m_bridgeDir = QCoreApplication::applicationDirPath() + QStringLiteral("/bridge");
    QDir().mkpath(m_bridgeDir);
    m_outboxPath = m_bridgeDir + QStringLiteral("/outbox.jsonl");

    QFileInfo fi(m_outboxPath);
    if (!fi.exists()) {
        QFile f(m_outboxPath);
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.close();
        m_outboxOffset = 0;
    } else {
        // 只处理「平台启动之后追加」的行，避免把历史回复重复推给手机
        m_outboxOffset = fi.size();
    }

    m_outboxTimer = new QTimer(this);
    m_outboxTimer->setInterval(Protocol::OUTBOX_POLL_MS);
    connect(m_outboxTimer, &QTimer::timeout, this, &NetworkServer::onOutboxTick);
    m_outboxTimer->start();
    emit serverLog(QStringLiteral("WorkBuddy 回复通道已就绪：%1").arg(m_outboxPath));
}
#endif

void NetworkServer::stop()
{
    if (m_keepaliveTimer) m_keepaliveTimer->stop();
    // if (m_outboxTimer)    m_outboxTimer->stop();   // WorkBuddy 通道已停用
    for (auto it = m_byId.constBegin(); it != m_byId.constEnd(); ++it)
        if (it.value()) it.value()->disconnectFromHost();
    if (m_udp)    m_udp->close();
    if (m_server) m_server->close();
}

void NetworkServer::onKeepaliveTick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    for (auto it = m_assignedIds.constBegin(); it != m_assignedIds.constEnd(); ++it) {
        QTcpSocket* s = it.key();
        if (!s || s->state() != QAbstractSocket::ConnectedState) continue;
        if (m_quietSockets.contains(s)) continue;
        const qint64 lastIn  = m_lastIn.value(s, 0);
        const qint64 lastOut = m_lastOut.value(s, 0);
        const qint64 last    = qMax(lastIn, lastOut);
        if (now - last < Protocol::KEEPALIVE_IDLE_MS) continue;
        pushStatus(s, QStringLiteral("[状态 %1]").arg(stamp));
    }
}

void NetworkServer::pushStatus(QTcpSocket* socket, const QString& prefix)
{
    const QString text = QStringLiteral(
        "%1 在线 %2 台 · 你: %3 · 本机已收 %4 条报文 · "
        "QUIET 关闭本提示 / INFO 查状态 / HELP 看全部指令")
        .arg(prefix)
        .arg(m_assignedIds.size())
        .arg(m_assignedIds.value(socket))
        .arg(m_recvFrames);
    writeReply(socket, text);
}

// WorkBuddy 通道已停用（2026-12-08）：outbox 消费实现整体保留备查
#if 0
void NetworkServer::onOutboxTick()
{
    QFileInfo fi(m_outboxPath);
    const qint64 size = fi.size();
    if (size < m_outboxOffset) m_outboxOffset = 0;   // 文件被重写 / 清空，重新消费
    if (size <= m_outboxOffset) return;

    QFile f(m_outboxPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    if (!f.seek(m_outboxOffset)) { f.close(); return; }
    const QByteArray data = f.readAll();
    f.close();

    const int lastNl = data.lastIndexOf('\n');
    if (lastNl < 0) return;                          // 半行：等写完整再处理，不丢字节
    const QByteArray complete = data.left(lastNl + 1);
    m_outboxOffset += lastNl + 1;

    for (const QByteArray& rawLine : complete.split('\n')) {
        const QByteArray line = rawLine.trimmed();
        if (line.isEmpty()) continue;

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(line, &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
            emit serverLog(QStringLiteral("outbox.jsonl 有无法解析的行，已跳过：%1")
                               .arg(QString::fromUtf8(line.left(80))));
            continue;
        }
        const QJsonObject o = doc.object();
        const QString text = o.value(QStringLiteral("text")).toString();
        if (text.isEmpty()) continue;
        const QString to   = o.value(QStringLiteral("to")).toString();
        const QString from = o.value(QStringLiteral("from")).toString(QStringLiteral("workbuddy"));
        const QString shown = QStringLiteral("[WorkBuddy 回复 %1] %2")
                                 .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")),
                                      text);

        const bool broadcast = to.isEmpty() || to == QStringLiteral("*") ||
                              to.compare(QStringLiteral("all"), Qt::CaseInsensitive) == 0;
        if (broadcast) {
            int n = 0;
            for (auto it = m_assignedIds.constBegin(); it != m_assignedIds.constEnd(); ++it) {
                QTcpSocket* s = it.key();
                if (s && s->state() == QAbstractSocket::ConnectedState) {
                    writeReply(s, shown);
                    ++n;
                }
            }
            emit replyPushed(QStringLiteral("all"), text, from);
            emit serverLog(QStringLiteral("WorkBuddy 回复已广播给 %1 台在线设备").arg(n));
        } else {
            QTcpSocket* s = m_byId.value(to, nullptr);
            if (!s || s->state() != QAbstractSocket::ConnectedState) {
                emit serverLog(QStringLiteral("WorkBuddy 回复目标 %1 不在线，未推送").arg(to));
                continue;
            }
            writeReply(s, shown);
            emit replyPushed(to, text, from);
            emit serverLog(QStringLiteral("WorkBuddy 回复已推送到 %1").arg(to));
        }
    }
}
#endif   // WorkBuddy 通道已停用

void NetworkServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QTcpSocket* s = m_server->nextPendingConnection();
        // IPv4 连接经双栈 socket 访问时 peerAddress() 常返回 ::ffff:127.0.0.1，
        // 去掉映射前缀，界面与日志里显示成正常的 IPv4 地址
        QString ip = s->peerAddress().toString();
        if (ip.startsWith(QStringLiteral("::ffff:")))
            ip = ip.mid(7);
        const QString key = ip + QStringLiteral(":") + QString::number(s->peerPort());
        m_keys.insert(s, key);
        m_buffers.insert(s, QByteArray());
        m_lastIn.insert(s, QDateTime::currentMSecsSinceEpoch());
        connect(s, &QTcpSocket::readyRead, this, &NetworkServer::onSocketReadyRead);
        connect(s, &QTcpSocket::disconnected, this, &NetworkServer::onSocketDisconnected);
        greetConnection(s, key);
        emit clientConnected(key, m_assignedIds.value(s));
        emit serverLog(QStringLiteral("客户端接入 %1").arg(key));
    }
}

void NetworkServer::writeReply(QTcpSocket* socket, const QString& text)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) return;
    socket->write(text.toUtf8() + "\n");
    socket->flush();
    // 任何一次推送都会重置「静置」计时：手机刚操作完不会被状态摘要插队
    m_lastOut.insert(socket, QDateTime::currentMSecsSinceEpoch());
}

void NetworkServer::greetConnection(QTcpSocket* socket, const QString& peerKey)
{
    // 用对端端口生成稳定、可读的临时 ID；手机发 REG <名称> 可随时改名
    const QString id = QStringLiteral("dev-") + QString::number(socket->peerPort());
    m_assignedIds.insert(socket, id);
    m_shortSeqs.insert(socket, 0);
    m_byId.insert(id, socket);
    m_idBySocket.insert(socket, id);

    writeReply(socket, QStringLiteral(
        "[已连接] 欢迎使用设备监控平台\n"
        "已自动注册，你的设备 ID：%1\n"
        "平台不会刷屏：只有你静置 15 秒后才推一条状态摘要，一发数据就重新计时。\n"
        "短指令（行尾无需换行，大小写不敏感）：\n"
        "  REG phone-01  改名         T 26.5      上报温度\n"
        "  ACK 101       应答命令     E 文本      上报事件\n"
        "  QUIET         关闭状态提示   VERBOSE  恢复   INFO  查状态\n"
        "  HELP          完整帮助\n"
        "在线只看 TCP 连接，断开才离线，不用发心跳；标准 JSON 也完全兼容。")
        .arg(id));

    // 自动注册：合成一条标准 register 报文走既有链路，设备列表立即出现
    QJsonObject p;
    p.insert(QStringLiteral("name"), id);
    p.insert(QStringLiteral("type"), QStringLiteral("auto"));
    QJsonArray caps;
    caps.append(QStringLiteral("temp"));
    caps.append(QStringLiteral("switch"));
    p.insert(QStringLiteral("capabilities"), caps);
    const QJsonObject reg = Protocol::makeMessage(id, QStringLiteral("register"), 0, p);
    emit messageReceived(QString::fromUtf8(QJsonDocument(reg).toJson(QJsonDocument::Compact)),
                         QStringLiteral("tcp"), peerKey);
}

void NetworkServer::onSocketReadyRead()
{
    QTcpSocket* s = qobject_cast<QTcpSocket*>(sender());
    if (!s) return;

    QByteArray& buf = m_buffers[s];
    buf.append(s->readAll());

    // 1) 行分隔定帧（原有逻辑）：逐行切分，正确处理 TCP 粘包与半包
    int idx = 0;
    while ((idx = buf.indexOf('\n')) >= 0) {
        const QByteArray line = buf.left(idx);
        buf.remove(0, idx + 1);
        if (!line.trimmed().isEmpty())
            handleLine(s, line);
    }

    // 2) 兼容手机 TCP 调试 App：很多 App 默认不追加换行，
    //    此时按「完整 JSON 对象」边界切帧，可同时处理无换行单包与粘包
    const QList<QByteArray> objs = takeJsonObjects(buf);
    for (const QByteArray& o : objs)
        handleLine(s, o);

    // 3) 兜底：非 JSON 文本（短指令 / 普通文本）立即消费，JSON 半包保留等待后续字节。
    //    短指令不能等 250ms 定时器：手机调试 App 连续点两次发送时，两条无换行
    //    指令会落进同一个超时窗口粘成一块，导致参数解析失败、命令无法应答。
    if (!buf.trimmed().isEmpty()) {
        const QByteArray rest = buf.trimmed();
        if (!isIncompleteJson(rest)) {
            QTimer* t = m_flushTimers.take(s);
            if (t) { t->stop(); t->deleteLater(); }
            handleLine(s, rest);
            buf.clear();
        } else {
            QTimer* t = m_flushTimers.value(s, nullptr);
            if (!t) {
                t = new QTimer(this);
                t->setSingleShot(true);
                t->setInterval(250);
                connect(t, &QTimer::timeout, this, [this, s]() { flushPending(s); });
                m_flushTimers.insert(s, t);
            }
            t->start();
        }
    }

    if (buf.size() > 65536)   // 异常长帧保护
        buf.clear();
}

// 扫描缓冲区，切出所有花括号配平的 JSON 对象；已消费的部分从 buf 中移除
QList<QByteArray> NetworkServer::takeJsonObjects(QByteArray& buf)
{
    QList<QByteArray> out;
    int start = -1, depth = 0, consumedEnd = 0;
    bool inStr = false, esc = false;

    for (int i = 0; i < buf.size(); ++i) {
        const char c = buf.at(i);
        if (start < 0) {
            if (c == '{') {
                start = i; depth = 1; inStr = false; esc = false;
            } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                continue;                       // 跳过对象之间的空白
            } else {
                break;                            // 非 JSON 起始：交给超时兜底整块处理
            }
        } else if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '{') ++depth;
            else if (c == '}') {
                if (--depth == 0) {
                    out.append(buf.mid(start, i - start + 1));
                    consumedEnd = i + 1;
                    start = -1;
                }
            }
        }
    }
    if (consumedEnd > 0)
        buf.remove(0, consumedEnd);
    return out;
}

bool NetworkServer::isIncompleteJson(const QByteArray& b)
{
    const QByteArray t = b.trimmed();
    if (!t.startsWith('{')) return false;
    int depth = 0;
    bool inStr = false, esc = false;
    for (int i = 0; i < t.size(); ++i) {
        const char c = t.at(i);
        if (inStr) {
            if (esc) esc = false;
            else if (c == '\\') esc = true;
            else if (c == '"') inStr = false;
        } else {
            if (c == '"') inStr = true;
            else if (c == '{') ++depth;
            else if (c == '}') --depth;
        }
    }
    return depth > 0;                            // 尚未闭合 = 半包，继续等待
}

void NetworkServer::flushPending(QTcpSocket* s)
{
    if (!s || !m_buffers.contains(s)) return;     // 连接已断开

    QByteArray& buf = m_buffers[s];
    const QList<QByteArray> objs = takeJsonObjects(buf);
    for (const QByteArray& o : objs)
        handleLine(s, o);

    const QByteArray rest = buf.trimmed();
    if (isIncompleteJson(rest)) {
        buf = rest;                               // 半包：保留，等后续字节到达
        return;
    }
    if (!rest.isEmpty())
        handleLine(s, rest);                      // 非 JSON 文本也交给上层记录，不静默丢弃
    buf.clear();
}

void NetworkServer::handleLine(QTcpSocket* socket, const QByteArray& line)
{
    const QByteArray trimmed = line.trimmed();
    if (trimmed.isEmpty()) return;

    m_lastIn.insert(socket, QDateTime::currentMSecsSinceEpoch());
    ++m_recvFrames;

    // 接入层本地指令：只回显、不产生业务报文，避免污染消息列表与桥接文件
    if (handleLocalCommand(socket, QString::fromUtf8(trimmed)))
        return;

    // 1) 短指令（人话）→ 标准 JSON。业务层、数据库、日志、桥接文件看到的仍是标准 JSON。
    QByteArray effective = trimmed;
    QString reply;
    QString renamedId;
    QJsonObject shortObj;
    const int seq = ++m_shortSeqs[socket];
    const ShortCommandResult r = Protocol::parseShortCommand(
        trimmed, m_assignedIds.value(socket), seq, shortObj, reply, renamedId);

    if (r == ShortCommandResult::Help || r == ShortCommandResult::Invalid) {
        writeReply(socket, reply);
        // 「收到任意数据即保活」：帮助/纠错输入也刷新在线计时，但不产生业务噪声
        const QJsonObject hb = Protocol::makeMessage(
            m_assignedIds.value(socket), QStringLiteral("heartbeat"), 0, QJsonObject());
        emit messageReceived(QString::fromUtf8(QJsonDocument(hb).toJson(QJsonDocument::Compact)),
                             QStringLiteral("tcp"),
                             m_keys.value(socket, socket->peerAddress().toString()));
        return;
    }
    if (r == ShortCommandResult::Ok) {
        effective = QJsonDocument(shortObj).toJson(QJsonDocument::Compact);
        writeReply(socket, reply);                 // 每发一条都有回显
    }

    // 2) register 时建立 deviceId -> socket 路由表；改名时通知业务层清理旧 ID
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(effective, &pe);
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
        const QJsonObject o = doc.object();
        if (o.value(QStringLiteral("msg_type")).toString() == QStringLiteral("register")) {
            const QString id = o.value(QStringLiteral("device_id")).toString();
            if (!id.isEmpty()) {
                const QString old = m_assignedIds.value(socket);
                if (!old.isEmpty() && old != id) {
                    m_byId.remove(old);
                    emit deviceRenamed(old, id);
                }
                m_assignedIds.insert(socket, id);
                m_byId.insert(id, socket);
                m_idBySocket.insert(socket, id);
            }
        }
    }
    const QString peer = m_keys.value(socket, socket->peerAddress().toString());
    emit messageReceived(QString::fromUtf8(effective), QStringLiteral("tcp"), peer);
}

bool NetworkServer::handleLocalCommand(QTcpSocket* socket, const QString& line)
{
    const QStringList tok = line.trimmed().split(
        QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    if (tok.isEmpty()) return false;
    const QString verb = tok.at(0).toUpper();

    if (verb == QStringLiteral("QUIET") || verb == QStringLiteral("Q")) {
        m_quietSockets.insert(socket);
        writeReply(socket, QStringLiteral(
            "OK 已关闭状态提示：仍保持在线，发 VERBOSE 恢复；命令提示照常推送"));
        return true;
    }
    if (verb == QStringLiteral("VERBOSE") || verb == QStringLiteral("V")) {
        m_quietSockets.remove(socket);
        writeReply(socket, QStringLiteral(
            "OK 已恢复状态提示：静置 15 秒后才推一条带统计的摘要"));
        return true;
    }
    if (verb == QStringLiteral("INFO") || verb == QStringLiteral("I") ||
        verb == QStringLiteral("STATUS")) {
        pushStatus(socket, QStringLiteral("[状态 %1]")
                       .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))));
        return true;
    }
    return false;
}

void NetworkServer::onSocketDisconnected()
{
    QTcpSocket* s = qobject_cast<QTcpSocket*>(sender());
    if (!s) return;

    const QString key = m_keys.take(s);
    const QString id  = m_idBySocket.take(s);
    if (!id.isEmpty()) m_byId.remove(id);
    m_buffers.remove(s);
    m_assignedIds.remove(s);
    m_shortSeqs.remove(s);
    m_lastIn.remove(s);
    m_lastOut.remove(s);
    m_quietSockets.remove(s);
    QTimer* t = m_flushTimers.take(s);
    if (t) { t->stop(); t->deleteLater(); }
    emit clientDisconnected(key, id);
    emit serverLog(QStringLiteral("客户端断开 %1").arg(key));
    s->deleteLater();
}

void NetworkServer::onUdpReadyRead()
{
    while (m_udp->hasPendingDatagrams()) {
        QByteArray datagram;
        datagram.resize(int(m_udp->pendingDatagramSize()));
        QHostAddress senderAddr;
        quint16 senderPort = 0;
        m_udp->readDatagram(datagram.data(), datagram.size(), &senderAddr, &senderPort);

        emit messageReceived(QString::fromUtf8(datagram), QStringLiteral("udp"),
                             senderAddr.toString());

        // 广播发现：设备主动广播，Qt 端被动应答；不做任何网段扫描
        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(datagram.trimmed(), &pe);
        if (pe.error == QJsonParseError::NoError && doc.isObject() &&
            doc.object().value(QStringLiteral("msg_type")).toString() == QStringLiteral("discover")) {
            QJsonObject p;
            p.insert(QStringLiteral("tcp_port"), int(Protocol::TCP_PORT));
            p.insert(QStringLiteral("udp_port"), int(Protocol::UDP_PORT));
            p.insert(QStringLiteral("note"),
                     QStringLiteral("connect TCP to the source address of this reply"));
            QJsonObject reply = Protocol::makeMessage(QStringLiteral("server"),
                                                       QStringLiteral("discover_reply"), 0, p);
            m_udp->writeDatagram(Protocol::toLine(reply), senderAddr, senderPort);
        }
    }
}

void NetworkServer::sendToDevice(const QString& deviceId, const QByteArray& line)
{
    // 由主线程信号跨线程触发，本槽运行在工作线程
    QTcpSocket* s = m_byId.value(deviceId, nullptr);
    if (!s || s->state() != QAbstractSocket::ConnectedState) {
        emit serverLog(QStringLiteral("设备 %1 不在线，命令未发送").arg(deviceId));
        return;
    }

    // 附一行中文提示：手机用户不必读 JSON 就知道该回什么。
    // PC 模拟器按「只认 JSON 行」解析，非 JSON 行会被忽略，既有链路不受影响。
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(line.trimmed(), &pe);
    if (pe.error == QJsonParseError::NoError && doc.isObject()) {
        const QJsonObject o = doc.object();
        if (o.value(QStringLiteral("msg_type")).toString() == QStringLiteral("command")) {
            const QJsonObject p = o.value(QStringLiteral("payload")).toObject();
            const int seq = o.value(QStringLiteral("seq")).toInt(0);
            const QString ack = p.value(QStringLiteral("ack_short")).toString(
                QStringLiteral("ACK %1").arg(seq));
            const QByteArray params = QJsonDocument(p.value(QStringLiteral("params")).toObject())
                                          .toJson(QJsonDocument::Compact);
            writeReply(s, QStringLiteral("[命令 #%1] %2 %3 · 请回复：%4（%5 秒内）")
                           .arg(seq)
                           .arg(p.value(QStringLiteral("command")).toString())
                           .arg(QString::fromUtf8(params))
                           .arg(ack)
                           .arg(Protocol::COMMAND_TIMEOUT_MS / 1000));
        }
    }

    s->write(line);
    s->flush();
    m_lastOut.insert(s, QDateTime::currentMSecsSinceEpoch());
}
