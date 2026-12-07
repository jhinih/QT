#pragma once

#include <QMainWindow>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QLineEdit>
#include <QLabel>
#include <QPushButton>

class ServerController;

class ServerWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

    ServerController *controller() const { return m_controller; }

    // --auto-start：启动窗口后自动开始监听（录测试视频 / 联调时用）
    void startServerOnPort(quint16 port);

    // --capture：用示例数据填充界面，供程序自渲染截图（实验报告用）
    void fillDemoData();

private slots:
    void onToggleServer();
    void appendLog(const QString &line);
    void onUserListChanged(const QStringList &users);
    void onStateChanged(bool running, const QString &desc);
    void onStatsChanged(int clients, int messages, int broadcasts);

private:
    void buildUi();

    ServerController *m_controller = nullptr;

    QLineEdit      *m_portEdit  = nullptr;
    QPushButton    *m_toggleBtn = nullptr;
    QLabel         *m_stateLabel = nullptr;
    QLabel         *m_addrLabel  = nullptr;
    QLabel         *m_statsLabel = nullptr;
    QListWidget    *m_userList  = nullptr;
    QPlainTextEdit *m_logView   = nullptr;
};
