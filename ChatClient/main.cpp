#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>

#include "ClientWindow.h"

// 命令行：
//   ChatClient.exe                    启动 GUI 客户端（可开多个实例模拟多用户）
//   ChatClient.exe --capture <out>    渲染一张界面截图后退出
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("MultiThreadChatRoom-Client"));
    QApplication::setOrganizationName(QStringLiteral("DongguanUniversityOfTechnology"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("实验四 · 多线程聊天室 客户端"));
    parser.addHelpOption();
    QCommandLineOption captureOpt(
        QStringList{QStringLiteral("capture")},
        QStringLiteral("把界面渲染为 PNG 后退出，参数为输出文件路径"),
        QStringLiteral("png"));
    QCommandLineOption demoNameOpt(
        QStringList{QStringLiteral("demo-name")},
        QStringLiteral("截图里使用的昵称（用于生成多个不同客户端的截图）"),
        QStringLiteral("name"), QStringLiteral("Alice"));
    parser.addOption(captureOpt);
    parser.addOption(demoNameOpt);
    parser.process(app);

    ClientWindow window;
    window.show();

    if (parser.isSet(captureOpt)) {
        window.fillDemoData(parser.value(demoNameOpt));
        const QString out = parser.value(captureOpt);
        QDir().mkpath(QFileInfo(out).absolutePath());
        window.grab().save(out, "PNG");
        return 0;
    }

    return app.exec();
}
