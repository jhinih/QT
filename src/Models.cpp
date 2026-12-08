#include "Models.h"
#include <QDateTime>

DeviceModel::DeviceModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int DeviceModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant DeviceModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return QVariant();
    const DeviceInfo& d = m_rows.at(index.row());
    switch (role) {
    case DeviceIdRole:  return d.id;
    case NameRole:      return d.name;
    case TypeRole:      return d.type;
    case TransportRole: return d.transport;
    case AddressRole:   return d.address;
    case StatusRole:    return d.online ? QStringLiteral("online") : QStringLiteral("offline");
    case LastSeenRole:  return QDateTime::fromMSecsSinceEpoch(d.lastSeen).toString(QStringLiteral("HH:mm:ss"));
    case TempRole:      return d.temp;
    case RssiRole:      return d.rssi;
    case MsgCountRole:  return d.msgCount;
    case HeartbeatCountRole:    return d.heartbeatCount;
    case LastHeartbeatRole:     return d.lastHeartbeat > 0
                                      ? QDateTime::fromMSecsSinceEpoch(d.lastHeartbeat)
                                            .toString(QStringLiteral("HH:mm:ss"))
                                      : QStringLiteral("-");
    case HeartbeatTimedOutRole: return d.heartbeatTimedOut;
    default:            return QVariant();
    }
}

QHash<int, QByteArray> DeviceModel::roleNames() const
{
    QHash<int, QByteArray> r;
    r.insert(DeviceIdRole,  "deviceId");
    r.insert(NameRole,      "name");
    r.insert(TypeRole,      "type");
    r.insert(TransportRole, "transport");
    r.insert(AddressRole,   "address");
    r.insert(StatusRole,    "status");
    r.insert(LastSeenRole,  "lastSeen");
    r.insert(TempRole,      "temp");
    r.insert(RssiRole,      "rssi");
    r.insert(MsgCountRole,  "msgCount");
    r.insert(HeartbeatCountRole,    "heartbeatCount");
    r.insert(LastHeartbeatRole,     "lastHeartbeat");
    r.insert(HeartbeatTimedOutRole, "heartbeatTimedOut");
    return r;
}

void DeviceModel::resetFrom(const QList<DeviceInfo>& list)
{
    beginResetModel();
    m_rows = QVector<DeviceInfo>(list.begin(), list.end());
    endResetModel();
}

LogModel::LogModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int LogModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant LogModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return QVariant();
    const LogEntry& e = m_visible.at(index.row());
    switch (role) {
    case TimeRole:      return e.time;
    case DirectionRole: return e.direction;
    case TransportRole: return e.transport;
    case DeviceIdRole:  return e.deviceId;
    case MsgTypeRole:   return e.msgType;
    case RawRole:       return e.raw;
    case LevelRole:     return e.level;
    default:            return QVariant();
    }
}

QHash<int, QByteArray> LogModel::roleNames() const
{
    QHash<int, QByteArray> r;
    r.insert(TimeRole,      "time");
    r.insert(DirectionRole, "direction");
    r.insert(TransportRole, "transport");
    r.insert(DeviceIdRole,  "deviceId");
    r.insert(MsgTypeRole,   "msgType");
    r.insert(RawRole,       "raw");
    r.insert(LevelRole,     "level");
    return r;
}

bool LogModel::matches(const LogEntry& e) const
{
    if (m_filter.isEmpty()) return true;
    const QString f = m_filter;
    return e.deviceId.contains(f, Qt::CaseInsensitive) ||
           e.msgType.contains(f, Qt::CaseInsensitive)  ||
           e.raw.contains(f, Qt::CaseInsensitive);
}

void LogModel::rebuild()
{
    beginResetModel();
    m_visible.clear();
    for (const LogEntry& e : m_all)
        if (matches(e)) m_visible.append(e);
    endResetModel();
}

void LogModel::append(const LogEntry& e)
{
    m_all.append(e);
    if (m_all.size() > 5000)
        m_all.remove(0, m_all.size() - 5000);
    rebuild();
}

void LogModel::setFilter(const QString& filter)
{
    if (m_filter == filter) return;
    m_filter = filter;
    rebuild();
}

QVector<LogEntry> LogModel::entriesOf(const QString& deviceId, int limit) const
{
    QVector<LogEntry> out;
    if (deviceId.isEmpty()) return out;
    for (const LogEntry& e : m_all) {
        if (e.deviceId == deviceId)
            out.append(e);
    }
    if (limit > 0 && out.size() > limit)
        return out.mid(out.size() - limit);
    return out;
}
