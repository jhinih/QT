#include "LoginPage.h"
#include "DatabaseManager.h"

#include <QDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
// 注册对话框：复用 DatabaseManager 的通用查询做用户名重复校验
class RegisterDialog : public QDialog
{
public:
    explicit RegisterDialog(QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(QStringLiteral("注册新用户"));
        resize(360, 200);
        m_name = new QLineEdit(this);
        m_user = new QLineEdit(this);
        m_pwd  = new QLineEdit(this);
        m_pwd->setEchoMode(QLineEdit::Password);
        m_name->setPlaceholderText(QStringLiteral("请输入真实姓名"));
        m_user->setPlaceholderText(QStringLiteral("请输入登录用户名"));
        m_pwd->setPlaceholderText(QStringLiteral("请输入密码"));

        auto *form = new QFormLayout;
        form->addRow(QStringLiteral("姓名："),   m_name);
        form->addRow(QStringLiteral("用户名："), m_user);
        form->addRow(QStringLiteral("密码："),   m_pwd);

        auto *ok     = new QPushButton(QStringLiteral("注册"), this);
        auto *cancel = new QPushButton(QStringLiteral("取消"), this);
        ok->setObjectName(QStringLiteral("primaryBtn"));
        auto *buttons = new QHBoxLayout;
        buttons->addStretch(1);
        buttons->addWidget(ok);
        buttons->addWidget(cancel);

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(form);
        layout->addLayout(buttons);
        connect(ok, &QPushButton::clicked, this, &RegisterDialog::onOk);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    }

    QString fullName() const { return m_name->text(); }
    QString username() const { return m_user->text(); }
    QString password() const { return m_pwd->text(); }

private:
    void onOk()
    {
        QString err;
        if (!DatabaseManager::instance().registerUser(username(), password(), fullName(), &err)) {
            QMessageBox::warning(this, QStringLiteral("注册未完成"), err);
            return;
        }
        accept();
    }

    QLineEdit *m_name = nullptr;
    QLineEdit *m_user = nullptr;
    QLineEdit *m_pwd  = nullptr;
};
} // namespace

LoginPage::LoginPage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(40, 30, 40, 30);
    root->addStretch(2);

    auto *title = new QLabel(QStringLiteral("欢迎使用诊疗测试系统"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);
    root->addSpacing(28);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    card->setMaximumWidth(460);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 26, 28, 26);
    cardLayout->setSpacing(16);

    m_userEdit = new QLineEdit(card);
    m_userEdit->setPlaceholderText(QStringLiteral("请输入用户名（默认 admin）"));
    m_pwdEdit = new QLineEdit(card);
    m_pwdEdit->setPlaceholderText(QStringLiteral("请输入密码（默认 123456）"));
    m_pwdEdit->setEchoMode(QLineEdit::Password);

    auto *form = new QFormLayout;
    form->setSpacing(14);
    form->addRow(QStringLiteral("用户名："), m_userEdit);
    form->addRow(QStringLiteral("密　码："), m_pwdEdit);
    cardLayout->addLayout(form);

    m_loginBtn = new QPushButton(QStringLiteral("登　录"), card);
    m_loginBtn->setObjectName(QStringLiteral("primaryBtn"));
    m_regBtn   = new QPushButton(QStringLiteral("注　册"), card);
    auto *btnRow = new QHBoxLayout;
    btnRow->setSpacing(14);
    btnRow->addWidget(m_regBtn, 1);
    btnRow->addWidget(m_loginBtn, 1);
    cardLayout->addLayout(btnRow);

    m_status = new QLabel(QStringLiteral("请输入账号密码登录"), card);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    cardLayout->addWidget(m_status);

    auto *cardWrap = new QHBoxLayout;
    cardWrap->addStretch(1);
    cardWrap->addWidget(card, 2);
    cardWrap->addStretch(1);
    root->addLayout(cardWrap);
    root->addStretch(3);

    connect(m_loginBtn, &QPushButton::clicked, this, &LoginPage::onLoginClicked);
    connect(m_regBtn,   &QPushButton::clicked, this, &LoginPage::onRegisterClicked);
    connect(m_userEdit, &QLineEdit::returnPressed, this, &LoginPage::onLoginClicked);
    connect(m_pwdEdit,  &QLineEdit::returnPressed, this, &LoginPage::onLoginClicked);
}

void LoginPage::setDatabaseReady(bool ready, const QString &errorText)
{
    m_dbReady = ready;
    m_loginBtn->setEnabled(ready);
    m_regBtn->setEnabled(ready);
    if (ready) {
        m_status->setStyleSheet(QStringLiteral("color:#5a6b7d;"));
        m_status->setText(QStringLiteral("数据库已连接，请输入账号密码登录"));
    } else {
        m_status->setStyleSheet(QStringLiteral("color:#c0392b;"));
        m_status->setText(errorText);
    }
}

void LoginPage::clearPassword()
{
    m_pwdEdit->clear();
    m_status->setStyleSheet(QStringLiteral("color:#5a6b7d;"));
    m_status->setText(QStringLiteral("已退出登录，请重新输入密码"));
}

void LoginPage::onLoginClicked()
{
    if (!m_dbReady) {
        QMessageBox::critical(this, QStringLiteral("无法登录"),
                              QStringLiteral("数据库连接不可用，请检查 config.ini 配置后重启程序。"));
        return;
    }

    QString userId, fullName, err;
    if (!DatabaseManager::instance().checkLogin(m_userEdit->text(), m_pwdEdit->text(),
                                                &userId, &fullName, &err)) {
        m_status->setStyleSheet(QStringLiteral("color:#c0392b;"));
        m_status->setText(err);
        QMessageBox::warning(this, QStringLiteral("登录未通过"), err);
        DatabaseManager::instance().logEvent(QString(),
            QStringLiteral("登录尝试被拒绝：%1").arg(m_userEdit->text().trimmed()));
        return;
    }

    m_status->setStyleSheet(QStringLiteral("color:#1e8e5a;"));
    m_status->setText(QStringLiteral("登录成功，欢迎你，%1").arg(fullName));
    DatabaseManager::instance().logEvent(userId, QStringLiteral("用户登录成功"));
    emit loginSucceeded(userId, fullName);
}

void LoginPage::onRegisterClicked()
{
    if (!m_dbReady) {
        QMessageBox::critical(this, QStringLiteral("无法注册"),
                              QStringLiteral("数据库连接不可用。"));
        return;
    }
    RegisterDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
        m_userEdit->setText(dlg.username());
        m_pwdEdit->clear();
        m_status->setStyleSheet(QStringLiteral("color:#1e8e5a;"));
        m_status->setText(QStringLiteral("注册成功，请直接点击登录"));
        DatabaseManager::instance().logEvent(QString(),
            QStringLiteral("新用户注册：%1").arg(dlg.username()));
    }
}
