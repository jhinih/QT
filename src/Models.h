#pragma once

#include <QAbstractListModel>
#include <QVector>
#include <QHash>
#include <QByteArray>
#include <QVariant>
#include <QString>
#include "Protocol.h"
#include "DeviceRegistry.h"

// 给 QML ListView / Repeater 使用的 C++ 模型（Model/View）
class DeviceModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        DeviceIdRole = Qt::UserRole + 1,
        NameRole,
        TypeRole,
        TransportRole,
        AddressRole,
        StatusRole,
        LastSeenRole,
        TempRole,
        RssiRole,
        MsgCountRole,
        HeartbeatCountRole,
        LastHeartbeatRole,
        HeartbeatTimedOutRole
    };
    explicit DeviceModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void resetFrom(const QList<DeviceInfo>& list);

private:
    QVector<DeviceInfo> m_rows;
};

class LogModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Roles {
        TimeRole = Qt::UserRole + 1,
        DirectionRole,
        TransportRole,
        DeviceIdRole,
        MsgTypeRole,
        RawRole,
        LevelRole
    };
    explicit LogModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void append(const LogEntry& e);
    void setFilter(const QString& filter);
    int totalCount() const { return m_all.size(); }
    // 取某台设备最近的报文（设备详情页用），limit<=0 表示不限
    QVector<LogEntry> entriesOf(const QString& deviceId, int limit) const;

private:
    void rebuild();
    bool matches(const LogEntry& e) const;

    QVector<LogEntry> m_all;
    QVector<LogEntry> m_visible;
    QString m_filter;
};
