#include "ClientWindow.h"
#include "ClientNetwork.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGroupBox>
#include <QFormLayout>
#include <QStatusBar>
#include <QJsonArray>
#include <QDateTime>
#include <QFont>
#include <QMetaObject>
#include <QThread>
#include <QScrollBar>

ClientWindow::ClientWindow(QWidget *parent) : QMainWindow(parent)
{
    buildUi();

    // 网络层放到独立线程（moveToThread），保证 UI 不卡
    m_thread = new QThread(this);
    m_network = new ClientNetwork();          // 无 parent
    m_network->moveToThread(m_thread);
    connect(m_thread, &QThread::started, m_network, &ClientNetwork::start);
    connect(m_thread, &QThread::finished, m_network, &QObject::deleteLater);
    connect(m_network, &ClientNetwork::connectedToServer,     this, &ClientWindow::onConnected);
    connect(m_network, &ClientNetwork::disconnectedFromServer,this, &ClientWindow::onDisconnected);
    connect(m_network, &ClientNetwork::frameReceived,         this, &ClientWindow::onFrameReceived);
    connect(m_network, &ClientNetwork::statusMessage,         this, &ClientWindow::onStatus);
    connect(m_network, &ClientNetwork::logLine,               this, &ClientWindow::onLog);
    m_thread->start();

    connect(m_connBtn, &QPushButton::clicked, this, &ClientWindow::onToggleConnect);
    connect(m_sendBtn, &QPushButton::clicked, this, &ClientWindow::onSend);
    connect(m_inputEdit, &QLineEdit::returnPressed, this, &ClientWindow::onSend);
    connect(m_reconnectBox, &QCheckBox::toggled, this, [this](bool on) {
        QMetaObject::invokeMethod(m_network, "setAutoReconnect",
                                  Qt::QueuedConnection, Q_ARG(bool, on));
    });

    setWindowTitle(QStringLiteral("多线程聊天室 · 客户端  |  王鑫宇 2024414300118"));
    resize(900, 620);
    setConnectedUi(false);
    statusBar()->showMessage(QStringLiteral("Qt 6 · QTcpSocket 异步 I/O（独立网络线程）+ JSON 帧协议"));
}

ClientWindow::~ClientWindow()
{
    if (m_network)
        QMetaObject::invokeMethod(m_network, "disconnectFromServer",
                                  Qt::BlockingQueuedConnection, Q_ARG(bool, true));
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(2000);
    }
}

void ClientWindow::buildUi()
{
    auto *central = new QWidget(this);
    setCentralWidget(central);
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(18, 16, 18, 12);
    root->setSpacing(12);

    auto *title = new QLabel(QStringLiteral("多 线 程 聊 天 室 · 客 户 端"), this);
    QFont tf = title->font(); tf.setPointSize(17); tf.setBold(true);
    title->setFont(tf);
    title->setStyleSheet(QStringLiteral("color:#1b5e9c; padding:2px 0 4px 0;"));
    root->addWidget(title);
    auto *sub = new QLabel(QStringLiteral("实验四 · 多线程程序设计    ｜    姓名：王鑫宇    学号：2024414300118    班级：24 级软件工程（卓越计划）1 班"), this);
    sub->setStyleSheet(QStringLiteral("color:#5b6b7b; font-size:12px;"));
    root->addWidget(sub);

    // ---- 连接区 ----
    auto *connBox = new QGroupBox(QStringLiteral("连接设置"), this);
    auto *conn = new QHBoxLayout(connBox);
    conn->setSpacing(8);
    conn->addWidget(new QLabel(QStringLiteral("服务器："), this));
    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    m_hostEdit->setFixedWidth(130);
    conn->addWidget(m_hostEdit);
    conn->addWidget(new QLabel(QStringLiteral("端口："), this));
    m_portSpin = new QSpinBox(this);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(8888);
    m_portSpin->setFixedWidth(80);
    conn->addWidget(m_portSpin);
    conn->addWidget(new QLabel(QStringLiteral("昵称："), this));
    m_nameEdit = new QLineEdit(QStringLiteral("Alice"), this);
    m_nameEdit->setFixedWidth(110);
    conn->addWidget(m_nameEdit);
    m_connBtn = new QPushButton(QStringLiteral("连接"), this);
    m_connBtn->setFixedWidth(90);
    m_connBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1b6fa8;color:white;border:none;border-radius:5px;padding:7px;font-weight:bold;}"
        "QPushButton:hover{background:#2186c8;}"));
    conn->addWidget(m_connBtn);
    m_reconnectBox = new QCheckBox(QStringLiteral("自动重连"), this);
    m_reconnectBox->setChecked(true);
    conn->addWidget(m_reconnectBox);
    m_stateLabel = new QLabel(QStringLiteral("● 未连接"), this);
    m_stateLabel->setStyleSheet(QStringLiteral("color:#999;font-weight:bold;"));
    conn->addWidget(m_stateLabel);
    conn->addStretch(1);
    root->addWidget(connBox);

    // ---- 主体 ----
    auto *body = new QHBoxLayout();
    body->setSpacing(12);

    auto *chatBox = new QGroupBox(QStringLiteral("聊天消息"), this);
    auto *cv = new QVBoxLayout(chatBox);
    m_chatView = new QTextEdit(this);
    m_chatView->setReadOnly(true);
    m_chatView->setStyleSheet(QStringLiteral(
        "QTextEdit{background:#fff;border:1px solid #d6dee7;border-radius:5px;"
        "font-size:13px;padding:10px;color:#243746;}"));
    cv->addWidget(m_chatView);

    auto *sendRow = new QHBoxLayout();
    sendRow->setSpacing(8);
    m_targetBox = new QComboBox(this);
    m_targetBox->setFixedWidth(120);
    sendRow->addWidget(m_targetBox);
    m_inputEdit = new QLineEdit(this);
    m_inputEdit->setPlaceholderText(QStringLiteral("输入消息，回车或点发送…"));
    sendRow->addWidget(m_inputEdit, 1);
    m_sendBtn = new QPushButton(QStringLiteral("发送"), this);
    m_sendBtn->setFixedWidth(80);
    m_sendBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:#1b7f4b;color:white;border:none;border-radius:5px;padding:8px;font-weight:bold;}"
        "QPushButton:hover{background:#219a5c;}"));
    sendRow->addWidget(m_sendBtn);
    cv->addLayout(sendRow);
    body->addWidget(chatBox, 1);

    auto *userBox = new QGroupBox(QStringLiteral("在线用户"), this);
    auto *uv = new QVBoxLayout(userBox);
    m_userList = new QListWidget(this);
    m_userList->setStyleSheet(QStringLiteral(
        "QListWidget{border:1px solid #d6dee7;border-radius:5px;background:#fff;font-size:13px;}"
        "QListWidget::item{padding:7px 10px;border-bottom:1px solid #eef2f6;color:#243746;}"));
    uv->addWidget(m_userList);
    auto *hint = new QLabel(QStringLiteral("选择用户后可发送私聊\n（选做功能）"), this);
    hint->setStyleSheet(QStringLiteral("color:#8a97a4;font-size:11px;"));
    uv->addWidget(hint);
    userBox->setFixedWidth(200);
    body->addWidget(userBox);
    root->addLayout(body, 1);

    central->setStyleSheet(QStringLiteral(
        "QWidget{background:#f7fafc;font-family:'Microsoft YaHei','Segoe UI',sans-serif;color:#243746;}"
        "QGroupBox{border:1px solid #d9e3ec;border-radius:7px;margin-top:12px;padding:10px;"
        "font-weight:bold;color:#2c4a63;}"
        "QGroupBox::title{subcontrol-origin:margin;left:12px;padding:0 5px;}"
        "QLineEdit,QSpinBox,QComboBox{border:1px solid #cbd8e4;border-radius:4px;padding:6px;background:#fff;}"
        "QLabel,QCheckBox{background:transparent;}"));
}

void ClientWindow::setConnectedUi(bool connected)
{
    m_connected = connected;
    m_stateLabel->setText(connected ? QStringLiteral("● 已连接") : QStringLiteral("● 未连接"));
    m_stateLabel->setStyleSheet(QStringLiteral("font-weight:bold;color:%1;")
                                    .arg(connected ? "#1b7f4b" : "#999"));
    m_connBtn->setText(connected ? QStringLiteral("断开") : QStringLiteral("连接"));
    m_connBtn->setStyleSheet(QStringLiteral(
        "QPushButton{background:%1;color:white;border:none;border-radius:5px;padding:7px;font-weight:bold;}")
        .arg(connected ? "#c0392b" : "#1b6fa8"));
    m_hostEdit->setEnabled(!connected);
    m_portSpin->setEnabled(!connected);
    m_nameEdit->setEnabled(!connected);
    m_sendBtn->setEnabled(connected);
    m_inputEdit->setEnabled(connected);
}

void ClientWindow::onToggleConnect()
{
    if (m_connected) {
        QMetaObject::invokeMethod(m_network, "disconnectFromServer",
                                  Qt::QueuedConnection, Q_ARG(bool, true));
    } else {
        const QString host = m_hostEdit->text().trimmed();
        const QString name = m_nameEdit->text().trimmed();
        if (host.isEmpty() || name.isEmpty()) {
            statusBar()->showMessage(QStringLiteral("服务器地址和昵称不能为空"));
            return;
        }
        m_selfName = name;
        QMetaObject::invokeMethod(m_network, "connectToServer", Qt::QueuedConnection,
                                  Q_ARG(QString, host),
                                  Q_ARG(quint16, static_cast<quint16>(m_portSpin->value())),
                                  Q_ARG(QString, name));
    }
}

void ClientWindow::onConnected(const QString &name)
{
    Q_UNUSED(name);
    setConnectedUi(true);
    appendMessage(QStringLiteral("<div style='color:#1b7f4b;'>[系统] 已连接到服务器，登录成功。</div>"));
}

void ClientWindow::onDisconnected(const QString &reason, bool manual)
{
    setConnectedUi(false);
    m_targetBox->clear();
    m_targetBox->addItem(QStringLiteral("所有人（广播）"));
    updateUserList(QStringList());
    appendMessage(QStringLiteral("<div style='color:#c0392b;'>[系统] %1</div>").arg(reason));
    if (!manual && m_reconnectBox->isChecked())
        appendMessage(QStringLiteral("<div style='color:#8a6d3b;'>[系统] 已开启自动重连，服务器恢复后将自动重新加入。</div>"));
    statusBar()->showMessage(reason);
}

void ClientWindow::onStatus(const QString &msg)
{
    statusBar()->showMessage(msg);
}

void ClientWindow::onLog(const QString &level, const QString &msg)
{
    Q_UNUSED(level); Q_UNUSED(msg);   // 客户端日志只在状态栏/界面呈现，避免刷屏
}

void ClientWindow::onSend()
{
    const QString text = m_inputEdit->text().trimmed();
    if (text.isEmpty() || !m_connected)
        return;
    m_inputEdit->clear();

    const int idx = m_targetBox->currentIndex();
    if (idx <= 0) {
        QMetaObject::invokeMethod(m_network, "sendChat", Qt::QueuedConnection,
                                  Q_ARG(QString, text));
    } else {
        const QString to = m_targetBox->currentText();
        QMetaObject::invokeMethod(m_network, "sendPrivate", Qt::QueuedConnection,
                                  Q_ARG(QString, to), Q_ARG(QString, text));
        appendMessage(QStringLiteral("<div style='color:#7a4fa3;'>[%1] 我 → %2（私聊）：%3</div>")
                          .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")),
                               to, text.toHtmlEscaped()));
    }
}

void ClientWindow::onFrameReceived(const QJsonObject &obj)
{
    const QString type = Protocol::typeOf(obj);
    const QString time = obj.value(QStringLiteral("time")).toString();
    const QString stamp = time.isEmpty()
        ? QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")) : time;

    if (type == Protocol::T::Welcome) {
        appendMessage(QStringLiteral("<div style='color:#1b6fa8;'>[系统] 欢迎你，%1！</div>")
                          .arg(obj.value(QStringLiteral("from")).toString()));
    } else if (type == Protocol::T::Notice) {
        appendMessage(QStringLiteral("<div style='color:#8a97a4;'>[%1] %2</div>")
                          .arg(stamp, obj.value(QStringLiteral("text")).toString().toHtmlEscaped()));
    } else if (type == Protocol::T::UserList) {
        QStringList users;
        const QJsonArray a = obj.value(QStringLiteral("users")).toArray();
        for (const QJsonValue &v : a) users.append(v.toString());
        updateUserList(users);
    } else if (type == Protocol::T::Chat) {
        const QString from = obj.value(QStringLiteral("from")).toString();
        const QString text = obj.value(QStringLiteral("text")).toString().toHtmlEscaped();
        const bool self = (from == m_selfName);
        appendMessage(QStringLiteral("<div style='margin:3px 0;'><span style='color:%4;'>[%1] %2：</span>%3</div>")
                          .arg(stamp, from, text,
                               self ? QStringLiteral("#1b7f4b") : QStringLiteral("#1b5e9c")));
    } else if (type == Protocol::T::Private) {
        appendMessage(QStringLiteral("<div style='color:#7a4fa3;margin:3px 0;'>[%1] %2 → %3（私聊）：%4</div>")
                          .arg(stamp, obj.value(QStringLiteral("from")).toString(),
                               obj.value(QStringLiteral("to")).toString(),
                               obj.value(QStringLiteral("text")).toString().toHtmlEscaped()));
    } else if (type == Protocol::T::PrivateEcho) {
        // 私聊回执（协议预留，界面不重复显示）
    } else if (type == Protocol::T::Error) {
        appendMessage(QStringLiteral("<div style='color:#c0392b;'>[错误] %1</div>")
                          .arg(obj.value(QStringLiteral("reason")).toString().toHtmlEscaped()));
        statusBar()->showMessage(obj.value(QStringLiteral("reason")).toString());
    }
}

void ClientWindow::appendMessage(const QString &html)
{
    m_chatView->append(html);
    m_chatView->verticalScrollBar()->setValue(m_chatView->verticalScrollBar()->maximum());
}

void ClientWindow::updateUserList(const QStringList &users)
{
    const QString current = m_targetBox->currentIndex() > 0 ? m_targetBox->currentText() : QString();
    m_targetBox->clear();
    m_targetBox->addItem(QStringLiteral("所有人（广播）"));
    for (const QString &u : users)
        if (u != m_selfName) m_targetBox->addItem(u);
    if (!current.isEmpty()) {
        const int i = m_targetBox->findText(current);
        if (i > 0) m_targetBox->setCurrentIndex(i);
    }

    m_userList->clear();
    for (const QString &u : users) {
        auto *item = new QListWidgetItem(QStringLiteral("●  %1%2").arg(
            u, u == m_selfName ? QStringLiteral("（我）") : QString()), m_userList);
        item->setForeground(QColor(u == m_selfName
            ? QStringLiteral("#1b6fa8") : QStringLiteral("#1b7f4b")));
    }
    if (users.isEmpty()) {
        auto *item = new QListWidgetItem(QStringLiteral("（暂无在线用户）"), m_userList);
        item->setForeground(QColor(QStringLiteral("#9aa8b5")));
    }
}

void ClientWindow::fillDemoData(const QString &selfName)
{
    setConnectedUi(true);
    m_hostEdit->setText(QStringLiteral("127.0.0.1"));
    m_portSpin->setValue(8888);
    m_nameEdit->setText(selfName);
    m_selfName = selfName;
    updateUserList(QStringList{QStringLiteral("Alice"), QStringLiteral("Bob"), QStringLiteral("Carol")});
    m_targetBox->setCurrentIndex(0);
    m_chatView->append(QStringLiteral(
        "<div style='color:#1b6fa8;'>[系统] 已连接到服务器，登录成功。</div>"
        "<div style='color:#8a97a4;'>[20:14:05] Alice 加入了聊天室</div>"
        "<div style='color:#8a97a4;'>[20:14:07] Bob 加入了聊天室</div>"
        "<div style='color:#8a97a4;'>[20:14:10] Carol 加入了聊天室</div>"
        "<div><span style='color:#1b5e9c;'>[20:14:15] Bob：</span>大家下午好！</div>"
        "<div><span style='color:#1b7f4b;'>[20:14:18] Alice：</span>大家好，我是 Alice，很高兴加入～</div>"
        "<div><span style='color:#1b5e9c;'>[20:14:22] Carol：</span>今天来测试一下多线程聊天室的并发表现</div>"
        "<div style='color:#7a4fa3;'>[20:14:26] Bob → Alice（私聊）：这条私聊只有我们能看到</div>"
        "<div><span style='color:#1b5e9c;'>[20:14:31] Carol：</span>广播消息收到正常，没有重复也没有遗漏</div>"
        "<div><span style='color:#1b7f4b;'>[20:14:35] Alice：</span>连续发了 60 条也都完整收到了</div>"
        "<div style='color:#8a97a4;'>[20:14:40] 一位用户离开了聊天室</div>"));
    m_inputEdit->setText(QStringLiteral("输入消息，回车或点发送…"));
    statusBar()->showMessage(QStringLiteral("已连接 · 127.0.0.1:8888"));
}
