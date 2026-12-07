#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

// ---------------------------------------------------------------------------
// 公共协议层：客户端与服务器共用
//
// 帧格式（解决 TCP 粘包 / 半包）：
//   [ 4 字节长度 N（大端 quint32） ][ N 字节 UTF-8 JSON ]
// 单帧最大 1 MB，超过则丢弃并报错，防止异常客户端把服务器内存撑爆。
//
// 消息统一为 JSON 对象，字段：
//   type   消息类型（见 T 命名空间）
//   from   发送者昵称
//   to     私聊目标昵称（仅 private）
//   text   正文
//   time   HH:mm:ss
//   users  在线用户列表（数组）
//   count  在线人数
//   reason 错误原因
// ---------------------------------------------------------------------------
namespace Protocol {

constexpr int kMaxFrameSize = 1024 * 1024; // 1 MB

namespace T {
inline const QString Login       = QStringLiteral("login");      // C -> S 登录
inline const QString Welcome     = QStringLiteral("welcome");    // S -> C 登录成功
inline const QString Chat        = QStringLiteral("chat");       // 广播聊天
inline const QString Private     = QStringLiteral("private");    // 私聊
inline const QString PrivateEcho = QStringLiteral("private_echo");// 私聊回执给发送者
inline const QString UserList    = QStringLiteral("userlist");   // S -> C 在线用户列表
inline const QString Notice      = QStringLiteral("notice");     // S -> C 系统提示（加入/退出）
inline const QString Logout      = QStringLiteral("logout");     // C -> S 主动退出
inline const QString Heartbeat   = QStringLiteral("heartbeat");  // 心跳
inline const QString Error       = QStringLiteral("error");      // 出错/拒绝
} // namespace T

// 把 JSON 对象编码成一帧（带 4 字节长度前缀）
QByteArray encode(const QJsonObject &obj);

// 把 JSON 对象编码为裸 JSON 字节（测试用）
QByteArray toJson(const QJsonObject &obj);

// 增量解码器：网络是字节流，一次 readyRead 可能收到半帧或多帧。
// 内部缓存未凑齐的数据，feed() 一次性吐出所有完整帧。
class FrameDecoder {
public:
    // chunk: 本次收到的字节；out: 追加解析出的完整 JSON；error: 协议错误描述
    void feed(const QByteArray &chunk, QVector<QJsonObject> &out, QString *error = nullptr);
    void clear() { m_buf.clear(); }
    int  pendingBytes() const { return m_buf.size(); }

private:
    QByteArray m_buf;
};

// ---- 消息构造器（服务端/客户端/自测程序共用，保证字段一致）----
QJsonObject makeLogin(const QString &name);
QJsonObject makeWelcome(const QString &name, const QStringList &users);
QJsonObject makeChat(const QString &from, const QString &text, const QString &time);
QJsonObject makePrivate(const QString &from, const QString &to,
                        const QString &text, const QString &time);
QJsonObject makePrivateEcho(const QString &to, const QString &text, const QString &time);
QJsonObject makeUserList(const QStringList &users);
QJsonObject makeNotice(const QString &text, const QString &time);
QJsonObject makeLogout(const QString &name);
QJsonObject makeHeartbeat(const QString &name);
QJsonObject makeError(const QString &reason);

QString typeOf(const QJsonObject &obj);
QString nowTimeString();

} // namespace Protocol
