#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QThread>
#include <QCoreApplication>
#include <QUrl>
#include <QMetaObject>
#include <QTimer>
#include <QFont>
#include <QImage>
#include <QQuickWindow>
#include <QDebug>

#include "MonitorController.h"
#include "NetworkServer.h"
#include "Storage.h"

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("QtDeviceMonitor"));

    // 统一界面字体：参考设计使用微软雅黑（QML 控件默认字体在各机器上不一致）
    {
        QFont f(QStringLiteral("Microsoft YaHei"));
        f.setPointSize(9);
        f.setStyleStrategy(QFont::PreferAntialias);
        app.setFont(f);
    }

    MonitorController backend;          // 主线程：业务 + 模型 + QML 桥接
    NetworkServer* net     = new NetworkServer();   // 工作线程 1：通信
    Storage*       storage = new Storage();         // 工作线程 2：持久化

    QThread netThread;
    net->moveToThread(&netThread);
    QThread storageThread;
    storage->moveToThread(&storageThread);

    QObject::connect(&netThread, &QThread::started, net, &NetworkServer::start);
    QObject::connect(&storageThread, &QThread::started, storage, [storage]() {
        storage->init(QCoreApplication::applicationDirPath() + QStringLiteral("/monitor.db"));
    });

    QObject::connect(&backend, &MonitorController::dispatchToNetwork,
                     net, &NetworkServer::sendToDevice);
    QObject::connect(net, &NetworkServer::messageReceived,
                     &backend, &MonitorController::onRawMessage);
    QObject::connect(net, &NetworkServer::clientConnected,
                     &backend, &MonitorController::onClientConnected);
    QObject::connect(net, &NetworkServer::clientDisconnected,
                     &backend, &MonitorController::onClientDisconnected);
    QObject::connect(net, &NetworkServer::serverLog,
                     &backend, &MonitorController::onServerLog);
    QObject::connect(net, &NetworkServer::deviceRenamed,
                     &backend, &MonitorController::onDeviceRenamed);
    // WorkBuddy 通道已停用（2026-12-08）：回复推送与桥接信息同步不再接线
    // QObject::connect(net, &NetworkServer::replyPushed,
    //                   &backend, &MonitorController::onWorkBuddyReply);

    QObject::connect(&backend, &MonitorController::persistMessage,
                     storage, &Storage::saveMessage);
    QObject::connect(&backend, &MonitorController::persistDevice,
                     storage, &Storage::saveDevice);
    QObject::connect(&backend, &MonitorController::persistCommand,
                     storage, &Storage::saveCommand);
    QObject::connect(&backend, &MonitorController::removeDeviceRecord,
                     storage, &Storage::removeDevice);
    // WorkBuddy 通道已停用（2026-12-08）：状态快照与桥接信息同步不再接线
    // QObject::connect(&backend, &MonitorController::writeBridgeSummary,
    //                  storage, &Storage::writeSummary);
    // QObject::connect(storage, &Storage::bridgeUpdated,
    //                  &backend, &MonitorController::onBridgeUpdated);
    QObject::connect(&backend, &MonitorController::requestExport,
                     storage, &Storage::exportCsv);
    QObject::connect(storage, &Storage::exportFinished,
                     &backend, &MonitorController::onExportFinished);

    // 线程退出时在自己的线程里销毁工作对象：QTimer 等资源属于创建它的线程，
    // 在别的线程 delete 会打出 "Timers cannot be stopped from another thread"。
    QObject::connect(&netThread, &QThread::finished, net, &QObject::deleteLater);
    QObject::connect(&storageThread, &QThread::finished, storage, &QObject::deleteLater);

    netThread.start();
    storageThread.start();
    backend.start();

    // 可选：自动演示模式。启动一段时间后向指定设备下发一条命令，
    // 便于录制演示视频与自动化验收命令/应答闭环。
    //   --auto-command=<id[,id]>   目标设备
    //   --auto-command-at=<ms>     延时（默认 15000）
    //   --auto-export-at=<ms>      延时触发一次 CSV 导出（自动化验收导出功能，0 表示不触发）
    //   --auto-save-to=<path>      延时导出到指定路径，等价于用户在弹出的另存为对话框里选了该文件
    //                              （脚本验收用；正常使用点「导出 CSV」走系统对话框）
    //   --shot-tab=<0-3>           启动时定位到指定页面（总览/设备/命令/日志）
    QString autoCommandId;
    int     autoCommandAt = 15000;
    int     autoExportAt  = 0;
    QString autoSaveTo;
    int     initialTab    = 0;
    for (const QString& a : app.arguments()) {
        if (a.startsWith(QStringLiteral("--auto-command=")))
            autoCommandId = a.mid(15);
        else if (a.startsWith(QStringLiteral("--auto-command-at=")))
            autoCommandAt = a.mid(18).toInt();
        else if (a.startsWith(QStringLiteral("--auto-export-at=")))
            autoExportAt = a.mid(17).toInt();
        else if (a.startsWith(QStringLiteral("--auto-save-to=")))
            autoSaveTo = a.mid(15);
        else if (a.startsWith(QStringLiteral("--shot-tab=")))
            initialTab = a.mid(11).toInt();
    }
    if (!autoCommandId.isEmpty()) {
        const QStringList targets = autoCommandId.split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString& id : targets) {
            const QString target = id.trimmed();
            QTimer::singleShot(autoCommandAt, &backend, [&backend, target]() {
                backend.sendCommand(target, QStringLiteral("set_switch"),
                                    QStringLiteral("{\"on\":true}"));
            });
        }
    }
    if (autoExportAt > 0) {
        QTimer::singleShot(autoExportAt, &backend, [&backend]() { backend.exportCsv(); });
    }
    if (!autoSaveTo.isEmpty()) {
        // 等价于用户在另存为对话框里选了这个路径：走 exportCsvTo 的同一条代码路径
        const QUrl target = QUrl::fromLocalFile(autoSaveTo);
        QTimer::singleShot(autoExportAt > 0 ? autoExportAt : 8000, &backend,
                           [&backend, target]() { backend.exportCsvTo(target); });
    }

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("initialTab"), initialTab);
    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return -1;

    // 可选功能：--shot=<png 路径> 在界面渲染完成后截一张图（写报告 / 界面自查用）
    //           --shot-delay=<ms> 等待时间，默认 2500ms
    //           --shot-exit 截图完成后自动退出，便于脚本化验收
    QString shotPath;
    bool    shotExit  = false;
    int     shotDelay = 2500;
    for (const QString& a : app.arguments()) {
        if (a.startsWith(QStringLiteral("--shot=")))
            shotPath = a.mid(7);
        else if (a.startsWith(QStringLiteral("--shot-delay=")))
            shotDelay = a.mid(13).toInt();
        else if (a == QStringLiteral("--shot-exit"))
            shotExit = true;
    }
    if (!shotPath.isEmpty()) {
        QTimer::singleShot(shotDelay, &app, [&engine, shotPath, shotExit]() {
            if (engine.rootObjects().isEmpty()) return;
            auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
            if (!w) return;
            const QImage img = w->grabWindow();
            const bool ok = img.save(shotPath);
            qInfo().noquote() << QStringLiteral("screenshot %1 -> %2 (%3x%4)")
                                     .arg(ok ? QStringLiteral("OK") : QStringLiteral("FAIL"),
                                          shotPath)
                                     .arg(img.width()).arg(img.height());
            if (shotExit) QCoreApplication::quit();
        });
    }

    const int ret = app.exec();

    QMetaObject::invokeMethod(net, "stop", Qt::QueuedConnection);
    netThread.quit();
    netThread.wait(2000);
    storageThread.quit();
    storageThread.wait(2000);
    // net / storage 已通过 deleteLater 随线程退出销毁，这里不再 delete
    return ret;
}
