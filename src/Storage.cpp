#include "Storage.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QTextStream>
#include <QStringConverter>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDateTime>

namespace
{
    QString csvField(const QString& s)
    {
        QString r = s;
        r.replace(QStringLiteral("\""), QStringLiteral("\"\""));
        return QStringLiteral("\"") + r + QStringLiteral("\"");
    }
}

Storage::Storage(QObject* parent)
    : QObject(parent)
{
}

void Storage::init(const QString& dbPath)
{
    // QSqlDatabase 必须在当前（存储）线程创建
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                     QStringLiteral("monitor_connection"));
    m_db.setDatabaseName(dbPath);
    if (!m_db.open()) {
        emit storageError(m_db.lastError().text());
        return;
    }

    QSqlQuery q(m_db);
    const QString ddl[] = {
        QStringLiteral("CREATE TABLE IF NOT EXISTS messages ("
                       "id INTEGER PRIMARY KEY AUTOINCREMENT, ts INTEGER, direction TEXT, "
                       "transport TEXT, device_id TEXT, msg_type TEXT, seq INTEGER, raw TEXT)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS devices ("
                       "device_id TEXT PRIMARY KEY, name TEXT, type TEXT, "
                       "transport TEXT, address TEXT, first_seen INTEGER)"),
        QStringLiteral("CREATE TABLE IF NOT EXISTS commands ("
                       "seq INTEGER PRIMARY KEY, device_id TEXT, name TEXT, "
                       "status TEXT, sent_at INTEGER)")
    };
    for (const QString& sql : ddl) {
        if (!q.exec(sql))
            emit storageError(q.lastError().text());
    }

    // ── WorkBuddy 桥接已停用（2026-12-08）──────────────────────────────
    // 不再创建 bridge/ 目录、不再写 inbox.jsonl / messages.csv。
    // 原实现保留在下方 #if 0 里，恢复时删掉 #if 0 / #endif 即可。
#if 0
    // WorkBuddy 桥接目录：与 exe 同级的 bridge/，实时写入 jsonl + csv
    m_bridgeDir = QFileInfo(dbPath).absolutePath() + QStringLiteral("/bridge");
    QDir().mkpath(m_bridgeDir);
    m_jsonlPath = m_bridgeDir + QStringLiteral("/inbox.jsonl");
    m_csvPath   = m_bridgeDir + QStringLiteral("/messages.csv");

    // 启动时重置计数，并写 CSV 表头；jsonl 采用追加语义
    m_bridgeLines = 0;
    QFile csv(m_csvPath);
    if (csv.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&csv);
        out.setEncoding(QStringConverter::Utf8);
        out << "time,ts,direction,transport,device_id,msg_type,seq,raw\n";
        csv.close();
    }
    QFile jsonl(m_jsonlPath);
    if (jsonl.open(QIODevice::WriteOnly | QIODevice::Text))
        jsonl.close();
    emit bridgeUpdated(m_jsonlPath, 0);
#endif
}

void Storage::saveMessage(const QString& raw, const QString& direction,
                          const QString& transport, const QString& deviceId,
                          const QString& msgType, int seq)
{
    if (!m_db.isOpen()) return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO messages "
                             "(ts,direction,transport,device_id,msg_type,seq,raw) "
                             "VALUES (?,?,?,?,?,?,?)"));
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    q.addBindValue(direction);
    q.addBindValue(transport);
    q.addBindValue(deviceId);
    q.addBindValue(msgType);
    q.addBindValue(seq);
    q.addBindValue(raw);
    if (!q.exec()) emit storageError(q.lastError().text());

    // WorkBuddy 通道已停用（2026-12-08）：不再同步落 jsonl / csv。
    // 原来的实时桥接调用：
    // const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // appendBridge(QString::number(now),
    //              QDateTime::fromMSecsSinceEpoch(now).toString(QStringLiteral("HH:mm:ss.zzz")),
    //              direction, transport, deviceId, msgType, seq, raw);
}

#if 0   // WorkBuddy 通道已停用：bridge 实时写入实现保留备查
void Storage::appendBridge(const QString& ts, const QString& time,
                           const QString& direction, const QString& transport,
                           const QString& deviceId, const QString& msgType,
                           int seq, const QString& raw)
{
    if (m_bridgeDir.isEmpty()) return;

    QJsonObject o;
    o.insert(QStringLiteral("ts"), ts);
    o.insert(QStringLiteral("time"), time);
    o.insert(QStringLiteral("direction"), direction);
    o.insert(QStringLiteral("transport"), transport);
    o.insert(QStringLiteral("device_id"), deviceId);
    o.insert(QStringLiteral("msg_type"), msgType);
    o.insert(QStringLiteral("seq"), seq);
    o.insert(QStringLiteral("raw"), raw);

    QFile jf(m_jsonlPath);
    if (jf.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&jf);
        out.setEncoding(QStringConverter::Utf8);
        out << QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)) << "\n";
        jf.close();
    }

    QFile cf(m_csvPath);
    if (cf.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&cf);
        out.setEncoding(QStringConverter::Utf8);
        out << csvField(time) << "," << csvField(ts) << ","
            << csvField(direction) << "," << csvField(transport) << ","
            << csvField(deviceId) << "," << csvField(msgType) << ","
            << csvField(QString::number(seq)) << "," << csvField(raw) << "\n";
        cf.close();
    }

    m_bridgeLines += 1;
    emit bridgeUpdated(m_jsonlPath, m_bridgeLines);
}

void Storage::writeSummary(const QString& json)
{
    if (m_bridgeDir.isEmpty()) return;
    QFile f(m_bridgeDir + QStringLiteral("/summary.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << json;
        f.close();
    }
}
#endif   // WorkBuddy 通道已停用

void Storage::saveDevice(const QString& deviceId, const QString& name,
                         const QString& type, const QString& transport,
                         const QString& address)
{
    if (!m_db.isOpen()) return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT OR IGNORE INTO devices "
                             "(device_id,name,type,transport,address,first_seen) "
                             "VALUES (?,?,?,?,?,?)"));
    q.addBindValue(deviceId);
    q.addBindValue(name);
    q.addBindValue(type);
    q.addBindValue(transport);
    q.addBindValue(address);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) emit storageError(q.lastError().text());
}

void Storage::removeDevice(const QString& deviceId)
{
    if (!m_db.isOpen()) return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM devices WHERE device_id = ?"));
    q.addBindValue(deviceId);
    if (!q.exec()) emit storageError(q.lastError().text());
}

void Storage::saveCommand(int seq, const QString& deviceId,
                          const QString& name, const QString& status)
{
    if (!m_db.isOpen()) return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO commands (seq,device_id,name,status,sent_at) "
                             "VALUES (?,?,?,?,?) "
                             "ON CONFLICT(seq) DO UPDATE SET status=excluded.status"));
    q.addBindValue(seq);
    q.addBindValue(deviceId);
    q.addBindValue(name);
    q.addBindValue(status);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec()) emit storageError(q.lastError().text());
}

void Storage::exportCsv(const QString& path)
{
    if (!m_db.isOpen()) {
        emit exportFinished(false, path, 0);
        return;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        emit exportFinished(false, path, 0);
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << "id,ts,direction,transport,device_id,msg_type,seq,raw\n";

    int rows = 0;
    QSqlQuery q(m_db);
    if (q.exec(QStringLiteral("SELECT id,ts,direction,transport,device_id,msg_type,seq,raw "
                              "FROM messages ORDER BY id"))) {
        while (q.next()) {
            out << csvField(q.value(0).toString()) << ","
                << csvField(q.value(1).toString()) << ","
                << csvField(q.value(2).toString()) << ","
                << csvField(q.value(3).toString()) << ","
                << csvField(q.value(4).toString()) << ","
                << csvField(q.value(5).toString()) << ","
                << csvField(q.value(6).toString()) << ","
                << csvField(q.value(7).toString()) << "\n";
            rows += 1;
        }
    }
    out.flush();
    f.close();
    emit exportFinished(true, path, rows);
}
