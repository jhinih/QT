#include "SelfTest.h"
#include "ServerController.h"
#include "Logger.h"

#include <QCoreApplication>
#include <QTcpSocket>
#include <QJsonArray>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTextStream>
#include <QThread>
#include <QDateTime>
#include <QHostAddress>

// ---------------------------------------------------------------------------
// 真实客户端探针：用 QTcpSocket + 公共协议与服务器通信。
// 刻意不使用 Q_OBJECT / 信号槽：readyRead 直接以 lambda 连接，
// 这样该文件在 qmake 与 CMake 两套构建下都不需要 moc，减少构建差异。
// ---------------------------------------------------------------------------
class TestClient
{
public:
    explicit TestClient(const QString &name) : m_name(name)
    {
        QObject::connect(&m_socket, &QTcpSocket::readyRead, [this]() {
            QVector<QJsonObject> out;
            m_decoder.feed(m_socket.readAll(), out);
            for (const QJsonObject &o : out)
                m_frames.append(o);
        });
    }

    bool connectTo(quint16 port)
    {
        m_socket.connectToHost(QHostAddress::LocalHost, port);
        return waitUntil([this] { return m_socket.state() == QAbstractSocket::ConnectedState; }, 3000);
    }
    void send(const QJsonObject &obj)
    {
        m_socket.write(Protocol::encode(obj));
        m_socket.flush();
    }
    void login() { send(Protocol::makeLogin(m_name)); }
    void clearFrames() { m_frames.clear(); }
    const QVector<QJsonObject> &frames() const { return m_frames; }

    int countOf(const QString &type) const
    {
        int n = 0;
        for (const QJsonObject &o : m_frames)
            if (Protocol::typeOf(o) == type) ++n;
        return n;
    }
    QJsonObject lastOf(const QString &type) const
    {
        for (auto it = m_frames.crbegin(); it != m_frames.crend(); ++it)
            if (Protocol::typeOf(*it) == type) return *it;
        return QJsonObject();
    }
    QStringList lastUserList() const
    {
        QStringList r;
        const QJsonArray a = lastOf(Protocol::T::UserList).value(QStringLiteral("users")).toArray();
        for (const QJsonValue &v : a) r.append(v.toString());
        return r;
    }
    void abortConnection() { m_socket.abort(); }   // 模拟客户端进程崩溃 / 断网

    // 驱动 Qt 事件循环等待条件成立（网络收发靠 processEvents 推进）
    static bool waitUntil(const std::function<bool()> &pred, int timeoutMs)
    {
        QElapsedTimer timer;
        timer.start();
        while (!pred() && timer.elapsed() < timeoutMs) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            QThread::msleep(5);
        }
        return pred();
    }
    static void settle(int ms = 220)
    {
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < ms) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
            QThread::msleep(5);
        }
    }

private:
    QString m_name;
    QTcpSocket m_socket;
    Protocol::FrameDecoder m_decoder;
    QVector<QJsonObject> m_frames;
};

int runServerSelfTest(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QTextStream out(stdout);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    out.setEncoding(QStringConverter::Utf8);
#else
    out.setCodec("UTF-8");
#endif

    out << "\n";
    out << "==========================================================================\n";
    out << "  实验四 · 多线程聊天室  自动化并发 / 异常测试\n";
    out << "  项目：MultiThreadChatRoom   执行时间："
        << QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")) << "\n";
    out << "==========================================================================\n\n";

    const QString logPath = QCoreApplication::applicationDirPath()
                          + QStringLiteral("/self_test_server.log");
    ServerController server;
    server.setLogFile(logPath);
    Logger::instance()->flush();

    int pass = 0, total = 0;
    auto check = [&](const QString &title, bool ok, const QString &detail) {
        ++total;
        if (ok) ++pass;
        out << QStringLiteral("  [%1] %2\n")
                   .arg(ok ? QStringLiteral("PASS") : QStringLiteral("FAIL"), title);
        out << QStringLiteral("         %1\n").arg(detail);
    };

    // 端口 0 由系统自动分配，避免与机器上已有服务冲突
    if (!server.startServer(0)) {
        out << "  服务器启动失败，测试终止\n";
        return 2;
    }
    const quint16 port = server.serverPort();
    out << QStringLiteral("  服务器监听端口：%1（系统自动分配）\n\n").arg(port);
    TestClient::settle(150);

    // ---------------------------------------------------------------- T1
    out << "----- T1  3 个客户端同时登录，用户列表应一致 -----\n";
    TestClient alice(QStringLiteral("Alice"));
    TestClient bob(QStringLiteral("Bob"));
    TestClient carol(QStringLiteral("Carol"));
    TestClient *clients[] = {&alice, &bob, &carol};

    bool allConnected = true;
    for (TestClient *c : clients) {
        if (!c->connectTo(port)) allConnected = false;
        c->login();
    }
    if (!allConnected) { out << "  客户端连接失败\n"; return 3; }

    TestClient::waitUntil([&] {
        return alice.countOf(Protocol::T::Welcome) == 1
            && bob.countOf(Protocol::T::Welcome) == 1
            && carol.countOf(Protocol::T::Welcome) == 1
            && alice.lastUserList().size() == 3
            && bob.lastUserList().size() == 3
            && carol.lastUserList().size() == 3;
    }, 4000);
    TestClient::settle(200);

    const QStringList listA = alice.lastUserList();
    const bool listSame = (listA == bob.lastUserList()) && (listA == carol.lastUserList());
    check(QStringLiteral("3 客户端登录 + 在线列表一致"),
          alice.countOf(Protocol::T::Welcome) == 1 && listA.size() == 3 && listSame,
          QStringLiteral("welcome 各 1 次；在线列表 = [%1]；三端列表一致：%2")
              .arg(listA.join(QStringLiteral(", ")),
                   listSame ? QStringLiteral("是") : QStringLiteral("否")));

    // ---------------------------------------------------------------- T2
    out << "\n----- T2  广播消息：不重复、不遗漏 -----\n";
    for (TestClient *c : clients) c->clearFrames();
    alice.send(Protocol::makeChat(QStringLiteral("Alice"),
                                  QStringLiteral("大家好，这是广播测试消息"),
                                  Protocol::nowTimeString()));
    TestClient::waitUntil([&] {
        return alice.countOf(Protocol::T::Chat) >= 1
            && bob.countOf(Protocol::T::Chat) >= 1
            && carol.countOf(Protocol::T::Chat) >= 1;
    }, 4000);
    TestClient::settle(300);
    const int ca = alice.countOf(Protocol::T::Chat);
    const int cb = bob.countOf(Protocol::T::Chat);
    const int cc = carol.countOf(Protocol::T::Chat);
    const bool textSame = bob.lastOf(Protocol::T::Chat).value(QStringLiteral("text")).toString()
                       == QStringLiteral("大家好，这是广播测试消息");
    check(QStringLiteral("广播消息恰好送达每端 1 次"),
          (ca == 1 && cb == 1 && cc == 1) && textSame,
          QStringLiteral("Alice=%1 / Bob=%2 / Carol=%3 条；正文一致：%4")
              .arg(ca).arg(cb).arg(cc)
              .arg(textSame ? QStringLiteral("是") : QStringLiteral("否")));

    // ---------------------------------------------------------------- T3
    out << "\n----- T3  私聊：经服务器中转，仅双方可见（选做）-----\n";
    for (TestClient *c : clients) c->clearFrames();
    bob.send(Protocol::makePrivate(QStringLiteral("Bob"), QStringLiteral("Carol"),
                                   QStringLiteral("只有 Carol 能看到"),
                                   Protocol::nowTimeString()));
    TestClient::waitUntil([&] {
        return bob.countOf(Protocol::T::Private) >= 1
            && carol.countOf(Protocol::T::Private) >= 1;
    }, 4000);
    TestClient::settle(300);
    const int pb = bob.countOf(Protocol::T::Private);
    const int pc = carol.countOf(Protocol::T::Private);
    const int pa = alice.countOf(Protocol::T::Private);
    check(QStringLiteral("私聊只送达发送者与目标"),
          pb == 1 && pc == 1 && pa == 0,
          QStringLiteral("Bob=%1 / Carol=%2 / Alice=%3 条（第三方应为 0）")
              .arg(pb).arg(pc).arg(pa));

    // ---------------------------------------------------------------- T4
    out << "\n----- T4  客户端主动退出，其余客户端列表同步 -----\n";
    alice.clearFrames(); bob.clearFrames();
    carol.send(Protocol::makeLogout(QStringLiteral("Carol")));
    TestClient::waitUntil([&] {
        return alice.lastUserList().size() == 2 && bob.lastUserList().size() == 2;
    }, 4000);
    TestClient::settle(250);
    const bool quitSame = (alice.lastUserList() == bob.lastUserList());
    check(QStringLiteral("主动退出后用户列表一致收敛"),
          alice.lastUserList().size() == 2 && quitSame,
          QStringLiteral("剩余在线 = [%1]；两端一致：%2")
              .arg(alice.lastUserList().join(QStringLiteral(", ")),
                   quitSame ? QStringLiteral("是") : QStringLiteral("否")));

    // ---------------------------------------------------------------- T5
    out << "\n----- T5  客户端异常断开（abort），服务器不崩溃 -----\n";
    TestClient dave(QStringLiteral("Dave"));
    if (!dave.connectTo(port)) { out << "  Dave 连接失败\n"; return 4; }
    dave.login();
    TestClient::waitUntil([&] { return dave.countOf(Protocol::T::Welcome) == 1; }, 3000);
    alice.clearFrames(); bob.clearFrames();
    dave.abortConnection();           // 不发 logout，直接掐断，模拟进程崩溃 / 断网
    TestClient::waitUntil([&] {
        return alice.lastUserList().size() == 2 && bob.lastUserList().size() == 2;
    }, 4000);
    TestClient::settle(250);
    // 先保存列表快照，再清空帧做「存活探测」，避免把列表本身清掉
    const QStringList listAfterAbort = alice.lastUserList();
    const bool abortListSame = (listAfterAbort == bob.lastUserList());

    alice.clearFrames(); bob.clearFrames();
    alice.send(Protocol::makeChat(QStringLiteral("Alice"),
                                  QStringLiteral("异常断开后的存活探测"),
                                  Protocol::nowTimeString()));
    TestClient::waitUntil([&] { return bob.countOf(Protocol::T::Chat) >= 1; }, 4000);
    TestClient::settle(250);
    check(QStringLiteral("异常断开被隔离，服务器与其余客户端存活"),
          bob.countOf(Protocol::T::Chat) == 1
              && listAfterAbort.size() == 2 && abortListSame,
          QStringLiteral("Dave 被清理后在线 = [%1]；两端列表一致：%2；后续广播仍送达 Bob：%3 条")
              .arg(listAfterAbort.join(QStringLiteral(", ")),
                   abortListSame ? QStringLiteral("是") : QStringLiteral("否"))
              .arg(bob.countOf(Protocol::T::Chat)));

    // ---------------------------------------------------------------- T6
    out << "\n----- T6  连续快速发送 60 条：验证粘包/半包处理 -----\n";
    alice.clearFrames(); bob.clearFrames();
    const int kFast = 60;
    for (int i = 1; i <= kFast; ++i)
        alice.send(Protocol::makeChat(QStringLiteral("Alice"),
                                      QStringLiteral("FAST-%1").arg(i),
                                      Protocol::nowTimeString()));
    TestClient::waitUntil([&] { return bob.countOf(Protocol::T::Chat) >= kFast; }, 8000);
    TestClient::settle(350);
    QStringList texts;
    for (const QJsonObject &o : bob.frames()) {
        if (Protocol::typeOf(o) != Protocol::T::Chat) continue;
        const QString t = o.value(QStringLiteral("text")).toString();
        if (t.startsWith(QStringLiteral("FAST-")))   // 只统计本轮快发消息
            texts.append(t);
    }
    bool seqOk = (texts.size() == kFast);
    for (int i = 0; seqOk && i < kFast; ++i)
        if (texts.at(i) != QStringLiteral("FAST-%1").arg(i + 1)) seqOk = false;
    check(QStringLiteral("连续快发 60 条完整有序、无丢失无重复"),
          seqOk,
          QStringLiteral("Bob 实收 FAST 消息 %1 条；序号 1..%2 校验：%3")
              .arg(texts.size()).arg(kFast)
              .arg(seqOk ? QStringLiteral("全部正确") : QStringLiteral("有偏差")));

    // ---------------------------------------------------------------- T7
    out << "\n----- T7  服务器关闭后重启，客户端可重新连接 -----\n";
    server.stopServer();
    QCoreApplication::processEvents();
    if (!server.startServer(0)) { out << "  重启失败\n"; return 5; }
    const quint16 port2 = server.serverPort();
    TestClient::settle(150);
    TestClient eve(QStringLiteral("Eve"));
    const bool reconnected = eve.connectTo(port2);
    if (reconnected) {
        eve.login();
        TestClient::waitUntil([&] { return eve.countOf(Protocol::T::Welcome) == 1; }, 3000);
        TestClient::settle(150);
    }
    check(QStringLiteral("停止→重启后新客户端可登录"),
          reconnected && eve.countOf(Protocol::T::Welcome) == 1,
          QStringLiteral("重启后端口 %1；Eve 收到 welcome：%2 次")
              .arg(port2).arg(eve.countOf(Protocol::T::Welcome)));

    server.stopServer();
    Logger::instance()->flush();

    // ---------------------------------------------------------------- 汇总
    out << "\n==========================================================================\n";
    out << QStringLiteral("  测试结果汇总：%1 / %2 项通过\n").arg(pass).arg(total);
    out << QStringLiteral("  并发峰值：3 个客户端同时在线｜连续快发：%1 条｜异常场景：2 类\n").arg(kFast);
    out << QStringLiteral("  服务器完整日志：%1\n").arg(logPath);
    out << "==========================================================================\n\n";

    return (pass == total) ? 0 : 1;
}
