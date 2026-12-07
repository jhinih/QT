#include "Protocol.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QtEndian>

namespace Protocol {

QByteArray toJson(const QJsonObject &obj)
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

QByteArray encode(const QJsonObject &obj)
{
    const QByteArray payload = toJson(obj);
    QByteArray frame;
    frame.resize(4);
    qToBigEndian<quint32>(static_cast<quint32>(payload.size()),
                          reinterpret_cast<uchar *>(frame.data()));
    frame.append(payload);
    return frame;
}

void FrameDecoder::feed(const QByteArray &chunk, QVector<QJsonObject> &out, QString *error)
{
    if (!chunk.isEmpty())
        m_buf.append(chunk);

    for (;;) {
        if (m_buf.size() < 4)
            return;                                  // 连长度头都没收全：半包
        const quint32 len = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar *>(m_buf.constData()));
        if (len == 0 || static_cast<int>(len) > kMaxFrameSize) {
            if (error)
                *error = QStringLiteral("非法帧长度 %1，已丢弃缓冲区").arg(len);
            m_buf.clear();                          // 防御：异常客户端不拖垮服务器
            return;
        }
        if (m_buf.size() < 4 + static_cast<int>(len))
            return;                                  // 正文没收全：半包

        const QByteArray payload = m_buf.mid(4, static_cast<int>(len));
        m_buf.remove(0, 4 + static_cast<int>(len));  // 保留剩余部分：处理粘包

        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
            if (error)
                *error = QStringLiteral("JSON 解析失败：%1").arg(pe.errorString());
            continue;                                // 跳过坏帧，不影响连接
        }
        out.append(doc.object());
    }
}

QJsonObject makeLogin(const QString &name)
{
    return QJsonObject{{"type", T::Login}, {"from", name}};
}

QJsonObject makeWelcome(const QString &name, const QStringList &users)
{
    QJsonArray arr;
    for (const QString &u : users)
        arr.append(u);
    QJsonObject o;
    o.insert("type", T::Welcome);
    o.insert("from", name);
    o.insert("users", arr);
    o.insert("count", arr.size());
    return o;
}

QJsonObject makeChat(const QString &from, const QString &text, const QString &time)
{
    return QJsonObject{{"type", T::Chat}, {"from", from}, {"text", text}, {"time", time}};
}

QJsonObject makePrivate(const QString &from, const QString &to,
                        const QString &text, const QString &time)
{
    return QJsonObject{{"type", T::Private}, {"from", from},
                       {"to", to}, {"text", text}, {"time", time}};
}

QJsonObject makePrivateEcho(const QString &to, const QString &text, const QString &time)
{
    return QJsonObject{{"type", T::PrivateEcho}, {"to", to},
                       {"text", text}, {"time", time}};
}

QJsonObject makeUserList(const QStringList &users)
{
    QJsonArray arr;
    for (const QString &u : users)
        arr.append(u);
    QJsonObject o;
    o.insert("type", T::UserList);
    o.insert("users", arr);
    o.insert("count", arr.size());
    return o;
}

QJsonObject makeNotice(const QString &text, const QString &time)
{
    return QJsonObject{{"type", T::Notice}, {"text", text}, {"time", time}};
}

QJsonObject makeLogout(const QString &name)
{
    return QJsonObject{{"type", T::Logout}, {"from", name}};
}

QJsonObject makeHeartbeat(const QString &name)
{
    return QJsonObject{{"type", T::Heartbeat}, {"from", name}};
}

QJsonObject makeError(const QString &reason)
{
    return QJsonObject{{"type", T::Error}, {"reason", reason}};
}

QString typeOf(const QJsonObject &obj)
{
    return obj.value(QStringLiteral("type")).toString();
}

QString nowTimeString()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

} // namespace Protocol
