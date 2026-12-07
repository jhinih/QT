#include "ServerWindow.h"
#include "ServerController.h"

#include <QApplication>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QSpinBox>
#include <QStatusBar>
#include <QDateTime>
#include <QFont>
#include <QIntValidator>

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_controller = new ServerController(this);
    buildUi();

    connect(m_controller, &ServerController::logLine,        this, &ServerWindow::appendLog);
    connect(m_controller, &ServerController::userListChanged,this, &ServerWindow::onUserListChanged);
    connect(m_controller, &ServerController::stateChanged,   this, &ServerWindow::onStateChanged);
    connect(m_controller, &ServerController::statsChanged,   this, &ServerWindow::onStatsChanged);
    connect(m_toggleBtn, &QPushButton::clicked, this, &ServerWindow::onToggleServer);

    setWindowTitle(QStringLiteral("多线程聊天室 · 服务器端  |  王鑫宇 2024414300118"));
    resize(880, 600);
    onStateChanged(false, QStringLiteral("未启动"));
    onStatsChanged(0, 0, 0);
    statusBar()->showMessage(QStringLiteral("Qt 6 · QTcpServer + QThread 子类化 + moveToThread + QSemaphore + QThreadPool"));
}

ServerWindow::~ServerWindow()
{
    m_controller->stopServer();
}

void ServerWindow::buildUi()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(18, 16, 18, 12);
    root->setSpacing(12);

    // ---- 顶部标题 ----
    auto *title = new QLabel(QStringLiteral("多 线 程 聊 天 室 · 服 务 器 端"), this);
    QFont tf = title->font();
    tf.setPointSize(17); tf.setBold(true);
    title->setFont(tf);
    title->setStyleSheet(QStringLiteral("color:#1b5e9c; padding:2px 0 4px 0;"));
    root->addWidget(title);

    auto *sub = new QLabel(QStringLiteral("实验四 · 多线程程序设计    ｜    姓名：王鑫宇    学号：2024414300118    班级：24 级软件工程（卓越计划）1 班"), this);
    sub->setStyleSheet(QStringLiteral("color:#5b6b7b; font-size:12px;"));
    root->addWidget(sub);

    // ---- 控制区 ----
    auto *ctrlBox = new QGroupBox(QStringLiteral("服务器控制"), this);
    auto *ctrl = new QHBoxLayout(ctrlBox);
    ctrl->setSpacing(10);

    ctrl->addWidget(new QLabel(QStringLiteral("监听端口："), this));
    m_portEdit = new QLineEdit(QStringLiteral("8888"), this);
    m_portEdit->setValidator(new QIntValidator(1, 65535, this));
    m_portEdit->setFixedWidth(90);
    ctrl->addWidget(m_portEdit);

    m_toggleBtn = new QPushButton(QStringLiteral("▶  启动服务器"), this);
    m_toggleBtn->setFixedWidth(140);
    m_toggleBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1b7f4b;color:white;border:none;border-radius:5px;padding:8px;font-weight:bold;}"
        "QPushButton:hover{background:#219a5c;}"));
    ctrl->addWidget(m_toggleBtn);

    m_stateLabel = new QLabel(QStringLiteral("● 未启动"), this);
    m_stateLabel->setStyleSheet(QStringLiteral("color:#999;font-weight:bold;font-size:13px;"));
    ctrl->addWidget(m_stateLabel);
    ctrl->addStretch(1);
    root->addWidget(ctrlBox);

    // 监听地址单独一行，避免与端口输入挤在同一行被截断
    m_addrLabel = new QLabel(QStringLiteral("监听地址：启动服务器后显示"), this);
    m_addrLabel->setStyleSheet(QStringLiteral("color:#5b6b7b;font-size:12px;padding-left:2px;"));
    root->addWidget(m_addrLabel);

    // ---- 主体：在线用户 + 日志 ----
    auto *body = new QHBoxLayout();
    body->setSpacing(12);

    auto *userBox = new QGroupBox(QStringLiteral("在线用户"), this);
    auto *uv = new QVBoxLayout(userBox);
    m_userList = new QListWidget(this);
    m_userList->setStyleSheet(QStringLiteral(
        "QListWidget{border:1px solid #d6dee7;border-radius:5px;background:#fff;font-size:13px;}"
        "QListWidget::item{padding:7px 10px;border-bottom:1px solid #eef2f6;color:#243746;}"));
    uv->addWidget(m_userList);
    auto *hint = new QLabel(QStringLiteral("用户加入 / 退出后列表实时同步"), this);
    hint->setStyleSheet(QStringLiteral("color:#8a97a4;font-size:11px;"));
    uv->addWidget(hint);
    userBox->setFixedWidth(230);
    body->addWidget(userBox);

    auto *logBox = new QGroupBox(QStringLiteral("服务器运行日志（含线程 ID、并发与异常记录）"), this);
    auto *lv = new QVBoxLayout(logBox);
    m_logView = new QPlainTextEdit(this);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(2000);
    m_logView->setStyleSheet(QStringLiteral(
        "QPlainTextEdit{background:#101b26;color:#c8e0d0;border:1px solid #2a3b4a;"
        "border-radius:5px;font-family:Consolas,'Courier New';font-size:12px;padding:8px;}"));
    lv->addWidget(m_logView);
    body->addWidget(logBox, 1);
    root->addLayout(body, 1);

    // ---- 底部统计 ----
    m_statsLabel = new QLabel(this);
    m_statsLabel->setStyleSheet(QStringLiteral(
        "background:#eef4fa;border:1px solid #d6e3f0;border-radius:5px;padding:8px 12px;color:#29465e;font-size:12px;"));
    root->addWidget(m_statsLabel);

    // 全局浅色样式
    central->setStyleSheet(QStringLiteral(
        "QWidget{background:#f7fafc;font-family:'Microsoft YaHei','Segoe UI',sans-serif;color:#243746;}"
        "QGroupBox{border:1px solid #d9e3ec;border-radius:7px;margin-top:12px;padding:10px;"
        "font-weight:bold;color:#2c4a63;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 5px;}"
        "QLineEdit{border:1px solid #cbd8e4;border-radius:4px;padding:6px;background:#fff;}"
        "QLabel{background:transparent;}"));
}

void ServerWindow::startServerOnPort(quint16 port)
{
    m_portEdit->setText(QString::number(port));
    m_controller->startServer(port);
}

void ServerWindow::onToggleServer()
{
    if (m_controller->isRunning()) {
        m_controller->stopServer();
    } else {
        const quint16 port = static_cast<quint16>(m_portEdit->text().toUShort());
        if (port == 0) {
            appendLog(QStringLiteral("[提示] 端口号不合法"));
            return;
        }
        m_controller->startServer(port);
    }
}

void ServerWindow::onStateChanged(bool running, const QString &desc)
{
    m_stateLabel->setText(running ? QStringLiteral("● 运行中") : QStringLiteral("● 未启动"));
    m_stateLabel->setStyleSheet(QStringLiteral("font-weight:bold;font-size:13px;color:%1;")
                                    .arg(running ? "#1b7f4b" : "#999"));
    m_toggleBtn->setText(running ? QStringLiteral("■  停止服务器") : QStringLiteral("▶  启动服务器"));
    m_toggleBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:%1;color:white;border:none;border-radius:5px;padding:8px;font-weight:bold;}")
        .arg(running ? "#c0392b" : "#1b7f4b"));
    m_portEdit->setEnabled(!running);
    m_addrLabel->setText(running
        ? QStringLiteral("监听地址：%1:%2").arg(m_controller->serverAddress()).arg(m_controller->serverPort())
        : QStringLiteral("状态：%1").arg(desc));
}

void ServerWindow::appendLog(const QString &line)
{
    m_logView->appendPlainText(line);
}

void ServerWindow::onUserListChanged(const QStringList &users)
{
    m_userList->clear();
    for (const QString &u : users) {
        auto *item = new QListWidgetItem(QStringLiteral("●  %1").arg(u), m_userList);
        item->setForeground(QColor(QStringLiteral("#1b7f4b")));
    }
    if (users.isEmpty()) {
        auto *item = new QListWidgetItem(QStringLiteral("（暂无在线用户）"), m_userList);
        item->setForeground(QColor(QStringLiteral("#9aa8b5")));
    }
}

void ServerWindow::onStatsChanged(int clients, int messages, int broadcasts)
{
    m_statsLabel->setText(QStringLiteral(
        "在线连接：%1    ｜    已处理消息：%2    ｜    广播任务：%3    ｜    线程模型：QThread 子类化 + moveToThread + QSemaphore + QThreadPool")
        .arg(clients).arg(messages).arg(broadcasts));
}

void ServerWindow::fillDemoData()
{
    // 只用于 --capture 生成报告用截图，不启动真实服务
    onStateChanged(true, QStringLiteral("运行中"));
    m_addrLabel->setText(QStringLiteral("监听地址：127.0.0.1:8888"));
    onUserListChanged(QStringList{QStringLiteral("Alice"), QStringLiteral("Bob"), QStringLiteral("Carol")});
    onStatsChanged(3, 12, 9);
    m_logView->appendPlainText(
        QStringLiteral("[20:14:02.113][0x1f40][SERVER] 服务器已启动，监听 127.0.0.1:8888\n"
                       "[20:14:02.115][0x2a18][THREAD] 广播派发线程启动 (QThread 子类化)，tid=0x2a18\n"
                       "[20:14:05.402][0x3c10][SESSION] 客户端 #1 处理线程启动 (moveToThread)，peer=127.0.0.1:52104\n"
                       "[20:14:05.410][0x1f40][LOGIN] 用户「Alice」登录成功，当前在线 1 人\n"
                       "[20:14:07.881][0x1f40][CONNECT] 新连接接入，分配会话 #2（独立线程）\n"
                       "[20:14:07.895][0x1f40][LOGIN] 用户「Bob」登录成功，当前在线 2 人\n"
                       "[20:14:10.226][0x1f40][CONNECT] 新连接接入，分配会话 #3（独立线程）\n"
                       "[20:14:10.241][0x1f40][LOGIN] 用户「Carol」登录成功，当前在线 3 人\n"
                       "[20:14:15.663][0x2a18][DISPATCH] 入队广播任务，当前队列深度=1\n"
                       "[20:14:15.665][0x1f40][CHAT] [Alice] 大家好，我是 Alice！\n"
                       "[20:14:22.908][0x1f40][PRIVATE] Bob → Carol：这条是私聊（仅双方可见）\n"
                       "[20:14:30.117][0x1f40][DISCONNECT] 用户「Carol」断开（连接关闭），当前在线 2 人"));
}
