// =============================================================
// LoginPage.h —— 登录页（QStackedWidget 第 0 页）
// 对应实验步骤「实现登录控制」：正确凭据进入系统，错误凭据给出明确提示。
// =============================================================
#pragma once

#include <QWidget>

class QLineEdit;
class QPushButton;
class QLabel;

class LoginPage : public QWidget
{
    Q_OBJECT
public:
    explicit LoginPage(QWidget *parent = nullptr);

    void setDatabaseReady(bool ready, const QString &errorText);
    void clearPassword();

signals:
    void loginSucceeded(const QString &userId, const QString &fullName);

private slots:
    void onLoginClicked();
    void onRegisterClicked();

private:
    QLineEdit   *m_userEdit = nullptr;
    QLineEdit   *m_pwdEdit  = nullptr;
    QPushButton *m_loginBtn = nullptr;
    QPushButton *m_regBtn   = nullptr;
    QLabel      *m_status   = nullptr;
    bool         m_dbReady  = false;
};
