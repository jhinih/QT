#include <QApplication>
#include <QByteArray>
#include <QSettings>
#include <QDir>
#include <QtGlobal>
#include "MainWindow.h"
#include "SelfTest.h"
#include "Capture.h"

int main(int argc, char *argv[])
{
    // ---- 无界面自检模式：HospitalClinicSys.exe --self-test ----
    // 用真实 Qt SQL 引擎与项目自身的类跑一遍功能验证，终端输出可截图的结果表。
    // offscreen 平台插件让它在没有显示器的终端 / CI 环境里也能运行。
    if (argc > 1 && QByteArray(argv[1]) == QByteArrayLiteral("--self-test")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        QApplication app(argc, argv);   // QDataWidgetMapper / 控件映射需要 QApplication
        QApplication::setApplicationName(QStringLiteral("医院诊疗系统"));
        return runSelfTest(QApplication::applicationDirPath()
                           + QStringLiteral("/selftest.db"));
    }

    // ---- 界面截图模式：HospitalClinicSys.exe --capture ----
    // 用 Qt 自身渲染 7 个页面，保存 PNG 到项目根 screenshots/，可直接放进实验报告。
    // offscreen 平台让它在无显示器环境下也能渲染，且不拍摄桌面上的其它窗口。
    if (argc > 1 && QByteArray(argv[1]) == QByteArrayLiteral("--capture")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        // offscreen 平台默认不加载系统中文字体，截图里的中文会变成方块。
        // 这里自动指向 Windows 字体目录，保证生成的 PNG 中文正常。
        if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR")) {
            const QByteArray windir = qgetenv("WINDIR");
            if (!windir.isEmpty())
                qputenv("QT_QPA_FONTDIR", windir + QByteArray("/Fonts"));
        }
        QApplication app(argc, argv);
        QApplication::setApplicationName(QStringLiteral("医院诊疗系统"));
        const QString exeDir = QApplication::applicationDirPath();
        return runCapture(exeDir + QStringLiteral("/hospital.db"),
                          QDir(exeDir + QStringLiteral("/../screenshots")).absolutePath());
    }

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("医院诊疗系统"));
    QApplication::setOrganizationName(QStringLiteral("DGUT"));

    // 默认数据库放在可执行程序同目录；也可用 config.ini 指定其它路径，
    // 把 path 指向一个不存在的目录即可演示「数据库连接失败」的提示。
    const QString exeDir = QApplication::applicationDirPath();
    QSettings cfg(exeDir + QStringLiteral("/config.ini"), QSettings::IniFormat);
    const QString defaultPath = exeDir + QStringLiteral("/hospital.db");
    const QString dbPath = cfg.value(QStringLiteral("database/path"), defaultPath).toString();

    MainWindow w(dbPath);
    w.show();
    return app.exec();
}
