#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QByteArray>
#include <QUrl>

class QTimer;

#include "Protocol.h"
#include "DeviceRegistry.h"
#include "Models.h"

// 业务聚合 + QML 桥接层：所有 Q_PROPERTY / Q_INVOKABLE 在此暴露给 QML
class MonitorController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(DeviceModel* deviceModel READ deviceModel CONSTANT)
    Q_PROPERTY(LogModel* logModel READ logModel CONSTANT)
    Q_PROPERTY(int onlineCount READ onlineCount NOTIFY statsChanged)
    Q_PROPERTY(int offlineCount READ offlineCount NOTIFY statsChanged)
    Q_PROPERTY(int alarmCount READ alarmCount NOTIFY statsChanged)
    Q_PROPERTY(int messageCount READ messageCount NOTIFY statsChanged)
    // 心跳检测与连接统计（第 16 题核心任务 + 拓展）
    Q_PROPERTY(int heartbeatOkCount READ heartbeatOkCount NOTIFY statsChanged)
    Q_PROPERTY(int heartbeatTimeoutCount READ heartbeatTimeoutCount NOTIFY statsChanged)
    Q_PROPERTY(int heartbeatTotal READ heartbeatTotal NOTIFY statsChanged)
    Q_PROPERTY(int totalConnections READ totalConnections NOTIFY statsChanged)
    Q_PROPERTY(int peakOnline READ peakOnline NOTIFY statsChanged)
    Q_PROPERTY(int inboundCount READ inboundCount NOTIFY statsChanged)
    Q_PROPERTY(int outboundCount READ outboundCount NOTIFY statsChanged)
    // 协议常量（QML 展示用，避免界面里硬编码端口/阈值）
    Q_PROPERTY(int tcpPort READ tcpPort CONSTANT)
    Q_PROPERTY(int udpPort READ udpPort CONSTANT)
    Q_PROPERTY(int heartbeatTimeoutSec READ heartbeatTimeoutSec CONSTANT)
    Q_PROPERTY(int commandTimeoutSec READ commandTimeoutSec CONSTANT)
    Q_PROPERTY(QString serverInfo READ serverInfo NOTIFY serverInfoChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString selectedDeviceId READ selectedDeviceId WRITE setSelectedDeviceId NOTIFY selectedDeviceChanged)
    Q_PROPERTY(QVariantMap selectedDevice READ selectedDevice NOTIFY statsChanged)
    Q_PROPERTY(QStringList deviceIds READ deviceIds NOTIFY devicesChangedSignal)
    Q_PROPERTY(QVariantList commands READ commands NOTIFY commandsChanged)
    Q_PROPERTY(QString logFilter READ logFilter WRITE setLogFilter NOTIFY logFilterChanged)
    // WorkBuddy 通道已停用（2026-12-08）：桥接信息 / 回复摘要不再暴露给 QML
    // Q_PROPERTY(QString bridgeInfo READ bridgeInfo NOTIFY bridgeInfoChanged)
    // Q_PROPERTY(int bridgeLines READ bridgeLines NOTIFY bridgeInfoChanged)
    // Q_PROPERTY(QString lastWorkBuddyReply READ lastWorkBuddyReply NOTIFY lastWorkBuddyReplyChanged)

public:
    explicit MonitorController(QObject* parent = nullptr);
    ~MonitorController() override;

    void start();

    DeviceModel* deviceModel() const { return m_deviceModel; }
    LogModel*    logModel()    const { return m_logModel; }
    int onlineCount()   const;
    int offlineCount()  const;
    int alarmCount()    const { return m_alarmCount; }
    int messageCount()  const { return m_messageCount; }
    int heartbeatOkCount()      const;
    int heartbeatTimeoutCount() const;
    int heartbeatTotal()        const;
    int totalConnections()      const { return m_totalConnections; }
    int peakOnline()            const { return m_peakOnline; }
    int inboundCount()          const { return m_inboundCount; }
    int outboundCount()         const { return m_outboundCount; }
    int tcpPort()               const { return Protocol::TCP_PORT; }
    int udpPort()               const { return Protocol::UDP_PORT; }
    int heartbeatTimeoutSec()   const { return Protocol::HEARTBEAT_TIMEOUT_MS / 1000; }
    int commandTimeoutSec()     const { return Protocol::COMMAND_TIMEOUT_MS / 1000; }
    QString serverInfo()  const { return m_serverInfo; }
    QString statusText()  const { return m_statusText; }
    QString selectedDeviceId() const { return m_selectedDeviceId; }
    void setSelectedDeviceId(const QString& v);
    QVariantMap selectedDevice() const;
    QStringList deviceIds() const;
    QVariantList commands() const;
    QString logFilter() const { return m_logFilter; }
    void setLogFilter(const QString& v);

    Q_INVOKABLE QStringList commandTemplates() const;
    Q_INVOKABLE void sendCommand(const QString& deviceId, const QString& name,
                                 const QString& paramsJson);
    // 固定路径导出（exe 同级 messages_export.csv）：给 --auto-export-at 这类脚本验收用
    Q_INVOKABLE void exportCsv();
    // 另存为：路径由用户在系统对话框里选（正常使用入口）
    Q_INVOKABLE void exportCsvTo(const QUrl& target);
    // 另存为对话框的初始目录 / 初始文件名
    Q_INVOKABLE QUrl defaultExportFolder() const;
    Q_INVOKABLE QUrl defaultExportFile() const;
    // 在系统文件管理器里定位最近一次导出的 CSV（导出后给用户一个「东西在哪」的出口）
    Q_INVOKABLE void revealExportFile();
    Q_INVOKABLE QString ackTemplate(int seq) const;   // 一键应答模板："ACK 101"
    Q_INVOKABLE void copyToClipboard(const QString& text);
    // 设备详情页用：该设备最近报文（时间倒序由 QML 处理，这里按时间正序返回）
    Q_INVOKABLE QVariantList deviceLogs(const QString& deviceId, int limit = 20) const;
    Q_INVOKABLE QString helpText() const;              // 使用说明弹窗（与手机 HELP 对齐）
    // WorkBuddy 通道已停用（2026-12-08）
    // QString bridgeInfo() const { return m_bridgeInfo; }
    // int bridgeLines() const { return m_bridgeLines; }
    // QString lastWorkBuddyReply() const { return m_lastWorkBuddyReply; }

signals:
    void dispatchToNetwork(const QString& deviceId, const QByteArray& line);
    void persistMessage(const QString& raw, const QString& direction, const QString& transport,
                         const QString& deviceId, const QString& msgType, int seq);
    void persistDevice(const QString& deviceId, const QString& name, const QString& type,
                       const QString& transport, const QString& address);
    void persistCommand(int seq, const QString& deviceId, const QString& name, const QString& status);
    void removeDeviceRecord(const QString& deviceId);
    // void writeBridgeSummary(const QString& json);   // WorkBuddy 通道已停用
    void requestExport(const QString& path);

    void statsChanged();
    void serverInfoChanged();
    void statusTextChanged();
    void selectedDeviceChanged();
    void devicesChangedSignal();
    void commandsChanged();
    void logFilterChanged();
    // 导出完成：ok 成功与否、path 落地路径、rows 实际写出的数据行数
    // QML 用它弹出「已导出 N 条 → 路径」的提示（点按钮没有反馈会被当成没生效）
    void exportDone(bool ok, const QString& path, int rows);
    // void bridgeInfoChanged();          // WorkBuddy 通道已停用
    // void lastWorkBuddyReplyChanged();  // WorkBuddy 通道已停用

public slots:
    void onRawMessage(const QString& line, const QString& transport, const QString& peer);
    void onClientConnected(const QString& key, const QString& deviceId);
    void onClientDisconnected(const QString& key, const QString& deviceId);
    void onServerLog(const QString& text);
    void onExportFinished(bool ok, const QString& path, int rows);
    void onDeviceRenamed(const QString& oldId, const QString& newId);
    // WorkBuddy 通道已停用
    // void onBridgeUpdated(const QString& path, int lines);
    // void onWorkBuddyReply(const QString& deviceId, const QString& text, const QString& from);
    void onTick();

private:
    void refreshDevices();
    void setStatus(const QString& text);
    void appendLog(const LogEntry& e);

    DeviceRegistry* m_registry = nullptr;
    DeviceModel*    m_deviceModel = nullptr;
    LogModel*       m_logModel = nullptr;
    QTimer*         m_timer = nullptr;

    int m_alarmCount   = 0;
    int m_messageCount = 0;
    int m_totalConnections = 0;   // 累计接入的连接数（含重连）
    int m_peakOnline       = 0;   // 峰值并发在线数
    int m_inboundCount     = 0;   // 入站报文数
    int m_outboundCount    = 0;   // 出站报文数
    QString m_serverInfo;
    QString m_statusText;
    QString m_selectedDeviceId;
    QString m_logFilter;
    // 最近一次导出的落地路径：用户可能在对话框里选了任意位置，revealExportFile 用它定位
    QString m_lastExportPath;
    // WorkBuddy 通道已停用（2026-12-08）
    // QString m_bridgeInfo;
    // QString m_lastWorkBuddyReply;
    // int m_bridgeLines = 0;
};
