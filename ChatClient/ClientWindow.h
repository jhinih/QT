#pragma once

#include <QMainWindow>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QTextEdit>
#include <QListWidget>
#include <QLabel>
#include <QComboBox>
#include <QCheckBox>

class ClientNetwork;
class QThread;

class ClientWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow() override;

    // --capture：用示例数据填充界面，供程序自渲染截图
    void fillDemoData(const QString &selfName = QStringLiteral("Alice"));

private slots:
    void onToggleConnect();
    void onSend();
    void onFrameReceived(const QJsonObject &obj);
    void onConnected(const QString &name);
    void onDisconnected(const QString &reason, bool manual);
    void onStatus(const QString &msg);
    void onLog(const QString &level, const QString &msg);

private:
    void buildUi();
    void appendMessage(const QString &html);
    void setConnectedUi(bool connected);
    void updateUserList(const QStringList &users);

    ClientNetwork *m_network = nullptr;
    QThread       *m_thread  = nullptr;

    QLineEdit   *m_hostEdit  = nullptr;
    QSpinBox    *m_portSpin  = nullptr;
    QLineEdit   *m_nameEdit  = nullptr;
    QPushButton *m_connBtn   = nullptr;
    QLabel      *m_stateLabel = nullptr;
    QCheckBox   *m_reconnectBox = nullptr;

    QTextEdit   *m_chatView  = nullptr;
    QListWidget *m_userList  = nullptr;
    QComboBox   *m_targetBox = nullptr;
    QLineEdit   *m_inputEdit = nullptr;
    QPushButton *m_sendBtn   = nullptr;

    bool m_connected = false;
    QString m_selfName;
};
