#include <QCoreApplication>
#include <QCommandLineParser>
#include <QTcpSocket>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QDateTime>
#include <QDebug>

// 独立设备模拟器（Qt 控制台程序）：作为「设备端」通过 TCP 向监控平台发送结构化消息
class SimClient : public QObject
{
    Q_OBJECT
public:
    SimClient(const QString& id, const QString& host, quint16 port, int interval,
              bool dropAck, int stopAfter, QObject* parent = nullptr)
        : QObject(parent),
          m_id(id), m_host(host), m_port(port), m_interval(interval),
          m_dropAck(dropAck), m_stopAfter(stopAfter)
    {
        m_socket = new QTcpSocket(this);
        connect(m_socket, &QTcpSocket::connected, this, &SimClient::onConnected);
        connect(m_socket, &QTcpSocket::readyRead, this, &SimClient::onReadyRead);
        connect(m_socket, &QTcpSocket::disconnected, this, &SimClient::onDisconnected);
        connect(m_socket, &QTcpSocket::errorOccurred, this,
                [this](QAbstractSocket::SocketError) {
                    if (m_reconnect && !m_stopping) m_reconnect->start(2000);
                });

        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, &SimClient::onTick);

        m_reconnect = new QTimer(this);
        m_reconnect->setSingleShot(true);
        connect(m_reconnect, &QTimer::timeout, this, [this]() { connectHost(); });

        connectHost();
    }

private slots:
    void connectHost()
    {
        m_socket->connectToHost(m_host, m_port);
    }

    void onConnected()
    {
        m_seq = 1;
        m_tick = 0;
        m_startedAt = QDateTime::currentMSecsSinceEpoch();
        qInfo().noquote() << QStringLiteral("[%1] 已连接 %2:%3，发送 register")
                             .arg(m_id, m_host).arg(m_port);
        send(QStringLiteral("register"), registerPayload());
        m_timer->start(m_interval);
    }

    void onReadyRead()
    {
        m_buf.append(m_socket->readAll());
        int idx = 0;
        while ((idx = m_buf.indexOf('\n')) >= 0) {
            const QByteArray line = m_buf.left(idx);
            m_buf.remove(0, idx + 1);
            if (!line.trimmed().isEmpty())
                handleCommand(line);
        }
    }

    void onDisconnected()
    {
        m_timer->stop();
        if (!m_stopping) {
            qInfo().noquote() << QStringLiteral("[%1] 连接断开，2 秒后自动重连").arg(m_id);
            m_reconnect->start(2000);
        }
    }

    void onTick()
    {
        if (m_stopAfter > 0 &&
            QDateTime::currentMSecsSinceEpoch() - m_startedAt > qint64(m_stopAfter) * 1000) {
            m_stopping = true;
            m_timer->stop();
            qInfo().noquote() << QStringLiteral("[%1] 按 --stop-after 主动离线").arg(m_id);
            m_socket->disconnectFromHost();
            return;
        }
        m_tick += 1;
        if (m_tick % 2 == 0)
            send(QStringLiteral("heartbeat"), QJsonObject());
        else
            send(QStringLiteral("telemetry"), telemetryPayload());
    }

private:
    QJsonObject registerPayload() const
    {
        QJsonObject p;
        p.insert(QStringLiteral("name"), m_id);
        p.insert(QStringLiteral("type"), QStringLiteral("pc-simulator"));
        QJsonArray caps;
        caps.append(QStringLiteral("temp"));
        caps.append(QStringLiteral("switch"));
        p.insert(QStringLiteral("capabilities"), caps);
        return p;
    }

    QJsonObject telemetryPayload() const
    {
        // 确定性数据生成规则：按序号变化，便于复现与核验，不使用随机数
        QJsonObject p;
        p.insert(QStringLiteral("temp"), 20.0 + (m_tick % 10) * 0.5);
        p.insert(QStringLiteral("rssi"), -40 - (m_tick % 5));
        p.insert(QStringLiteral("rule"), QStringLiteral("seq-based"));
        return p;
    }

    void send(const QString& type, const QJsonObject& payload)
    {
        QJsonObject o;
        o.insert(QStringLiteral("device_id"), m_id);
        o.insert(QStringLiteral("msg_type"), type);
        o.insert(QStringLiteral("timestamp"), QDateTime::currentMSecsSinceEpoch());
        o.insert(QStringLiteral("seq"), m_seq++);
        o.insert(QStringLiteral("payload"), payload);
        m_socket->write(QJsonDocument(o).toJson(QJsonDocument::Compact) + "\n");
        m_socket->flush();
    }

    void handleCommand(const QByteArray& line)
    {
        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(line.trimmed(), &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject())
            return;
        const QJsonObject o = doc.object();
        if (o.value(QStringLiteral("msg_type")).toString() != QStringLiteral("command"))
            return;
        if (o.value(QStringLiteral("device_id")).toString() != m_id)
            return;

        const int seq = o.value(QStringLiteral("seq")).toInt();
        const QString cmd = o.value(QStringLiteral("payload")).toObject()
                                .value(QStringLiteral("command")).toString();
        qInfo().noquote() << QStringLiteral("[%1] 收到命令 seq=%2 command=%3")
                             .arg(m_id).arg(seq).arg(cmd);

        if (m_dropAck) {
            qInfo().noquote() << QStringLiteral("[%1] 异常场景注入：不回应答（用于命令超时验证）").arg(m_id);
            return;
        }

        QJsonObject ack;
        ack.insert(QStringLiteral("device_id"), m_id);
        ack.insert(QStringLiteral("msg_type"), QStringLiteral("ack"));
        ack.insert(QStringLiteral("timestamp"), QDateTime::currentMSecsSinceEpoch());
        ack.insert(QStringLiteral("seq"), seq);   // 与命令相同的 seq，用于应答匹配
        QJsonObject p;
        p.insert(QStringLiteral("status"), QStringLiteral("ok"));
        p.insert(QStringLiteral("error"), QString());
        ack.insert(QStringLiteral("payload"), p);
        m_socket->write(QJsonDocument(ack).toJson(QJsonDocument::Compact) + "\n");
        m_socket->flush();
        qInfo().noquote() << QStringLiteral("[%1] 已应答 seq=%2 status=ok").arg(m_id).arg(seq);
    }

    QString m_id;
    QString m_host;
    quint16 m_port;
    int  m_interval;
    bool m_dropAck;
    int  m_stopAfter;
    int  m_seq = 1;
    int  m_tick = 0;
    bool m_stopping = false;
    qint64 m_startedAt = 0;
    QByteArray m_buf;
    QTcpSocket* m_socket = nullptr;
    QTimer* m_timer = nullptr;
    QTimer* m_reconnect = nullptr;
};

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("DeviceSimulator"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("第16题设备模拟器：独立 Qt 控制台程序"));
    parser.addHelpOption();
    QCommandLineOption idOpt(QStringLiteral("id"), QStringLiteral("设备 ID 前缀"), QStringLiteral("id"), QStringLiteral("pc"));
    QCommandLineOption hostOpt(QStringLiteral("host"), QStringLiteral("监控端 IP"), QStringLiteral("host"), QStringLiteral("127.0.0.1"));
    QCommandLineOption portOpt(QStringLiteral("port"), QStringLiteral("TCP 端口"), QStringLiteral("port"), QStringLiteral("9000"));
    QCommandLineOption countOpt(QStringLiteral("count"), QStringLiteral("模拟设备数量"), QStringLiteral("count"), QStringLiteral("3"));
    QCommandLineOption intervalOpt(QStringLiteral("interval"), QStringLiteral("上报周期 ms"), QStringLiteral("interval"), QStringLiteral("2000"));
    QCommandLineOption dropAckOpt(QStringLiteral("drop-ack"), QStringLiteral("异常场景注入：收到命令不回应答"));
    QCommandLineOption stopAfterOpt(QStringLiteral("stop-after"), QStringLiteral("N 秒后主动离线（离线验证）"), QStringLiteral("seconds"), QStringLiteral("0"));
    parser.addOption(idOpt);
    parser.addOption(hostOpt);
    parser.addOption(portOpt);
    parser.addOption(countOpt);
    parser.addOption(intervalOpt);
    parser.addOption(dropAckOpt);
    parser.addOption(stopAfterOpt);
    parser.process(app);

    const QString base     = parser.value(idOpt);
    const QString host     = parser.value(hostOpt);
    const quint16 port     = static_cast<quint16>(parser.value(portOpt).toUInt());
    const int     count    = qMax(1, parser.value(countOpt).toInt());
    const int     interval = qMax(500, parser.value(intervalOpt).toInt());
    const bool    dropAck  = parser.isSet(dropAckOpt);
    const int     stopAfter = parser.value(stopAfterOpt).toInt();

    for (int i = 0; i < count; ++i) {
        const QString id = count > 1
            ? QStringLiteral("%1-%2").arg(base).arg(i + 1, 2, 10, QChar('0'))
            : base;
        new SimClient(id, host, port, interval, dropAck, stopAfter, &app);
    }
    qInfo().noquote() << QStringLiteral("已启动 %1 个模拟设备，目标 %2:%3，周期 %4 ms")
                         .arg(count).arg(host).arg(port).arg(interval);
    return app.exec();
}

#include "main.moc"
