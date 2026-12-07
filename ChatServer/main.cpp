#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include "ServerWindow.h"
#include "SelfTest.h"
#include "Logger.h"

// 命令行：
//   ChatServer.exe                    启动 GUI 服务器
//   ChatServer.exe --self-test        运行真实多客户端并发/异常自动化测试
//   ChatServer.exe --capture <out>    渲染一张界面截图（实验报告用，无需网络）
int main(int argc, char *argv[])
{
    // --self-test 用 QCoreApplication 即可（无界面、更快、CI 友好）
    for (int i = 1; i < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == QLatin1String("--self-test"))
            return runServerSelfTest(argc, argv);
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("MultiThreadChatRoom-Server"));
    QApplication::setOrganizationName(QStringLiteral("DongguanUniversityOfTechnology"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("实验四 · 多线程聊天室 服务器端"));
    parser.addHelpOption();
    QCommandLineOption captureOpt(
        QStringList{QStringLiteral("capture")},
        QStringLiteral("把界面渲染为 PNG 后退出，参数为输出文件路径"),
        QStringLiteral("png"));
    QCommandLineOption autoStartOpt(
        QStringList{QStringLiteral("auto-start")},
        QStringLiteral("启动窗口后自动监听指定端口（录制测试视频时用）"),
        QStringLiteral("port"));
    parser.addOption(captureOpt);
    parser.addOption(autoStartOpt);
    parser.process(app);

    Logger::instance()->setLogFile(
        QCoreApplication::applicationDirPath() + QStringLiteral("/server.log"));

    ServerWindow window;
    window.show();

    if (parser.isSet(autoStartOpt))
        window.startServerOnPort(static_cast<quint16>(parser.value(autoStartOpt).toUShort()));

    if (parser.isSet(captureOpt)) {
        window.fillDemoData();
        const QString out = parser.value(captureOpt);
        QDir().mkpath(QFileInfo(out).absolutePath());
        window.grab().save(out, "PNG");
        return 0;
    }

    return app.exec();
}
