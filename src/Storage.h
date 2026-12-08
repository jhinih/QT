#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QString>

// 数据持久层：运行在独立 QThread，避免 SQLite 写入阻塞 UI
class Storage : public QObject
{
    Q_OBJECT
public:
    explicit Storage(QObject* parent = nullptr);

public slots:
    void init(const QString& dbPath);
    void saveMessage(const QString& raw, const QString& direction, const QString& transport,
                     const QString& deviceId, const QString& msgType, int seq);
    void saveDevice(const QString& deviceId, const QString& name, const QString& type,
                    const QString& transport, const QString& address);
    void saveCommand(int seq, const QString& deviceId, const QString& name, const QString& status);
    void removeDevice(const QString& deviceId);
    void exportCsv(const QString& path);
    // WorkBuddy 通道已停用（2026-12-08）：状态快照不再对外写文件
    // void writeSummary(const QString& json);

signals:
    // rows = 实际写出的数据行数（失败为 0），界面据此给出「已导出 N 条」的反馈
    void exportFinished(bool ok, const QString& path, int rows);
    void storageError(const QString& text);
    // void bridgeUpdated(const QString& path, int lines);   // WorkBuddy 通道已停用

private:
    // WorkBuddy 通道已停用：bridge 实时写入整体保留备查
    // void appendBridge(const QString& ts, const QString& time, const QString& direction,
    //                   const QString& transport, const QString& deviceId,
    //                   const QString& msgType, int seq, const QString& raw);

    QSqlDatabase m_db;
    // WorkBuddy 通道已停用：bridge 目录与行数计数暂不参与编译
    // QString m_bridgeDir;
    // QString m_jsonlPath;
    // QString m_csvPath;
    // int m_bridgeLines = 0;
};
