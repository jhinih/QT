// =============================================================
// MainWindow.h —— 主窗口
// 职责：持有 QStackedWidget 完成界面切换、代码化定制 QToolBar、
//       连接各页面信号、展示开发者学号姓名；不直接写任何 SQL。
// =============================================================
#pragma once

#include <QMainWindow>
#include <QList>
#include <QString>

class QStackedWidget;
class QToolButton;
class QLabel;
class PatientModel;
class LoginPage;
class WelcomePage;
class PatientPage;
class PatientEditPage;
class DepartmentPage;
class DoctorPage;
class HistoryPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(const QString &dbFilePath, QWidget *parent = nullptr);

private:
    enum Page {
        PageLogin = 0,
        PageWelcome,
        PagePatient,
        PagePatientEdit,
        PageDepartment,
        PageDoctor,
        PageHistory,
        PageCount
    };

    void setupDatabase(const QString &dbFilePath);
    void setupUi();
    void setupConnections();
    void applyStyle();
    void goTo(Page page, bool pushHistory = true);
    void goBack();
    void onLogout();
    void updateToolbar(Page page);

    QStackedWidget *m_stack     = nullptr;
    QToolButton    *m_backBtn   = nullptr;
    QToolButton    *m_logoutBtn = nullptr;
    QLabel         *m_title     = nullptr;
    QLabel         *m_userLabel = nullptr;

    PatientModel     *m_patientModel = nullptr;
    LoginPage        *m_login     = nullptr;
    WelcomePage      *m_welcome   = nullptr;
    PatientPage      *m_patient   = nullptr;
    PatientEditPage  *m_edit      = nullptr;
    DepartmentPage   *m_dept      = nullptr;
    DoctorPage       *m_doctor    = nullptr;
    HistoryPage      *m_history   = nullptr;

    QString     m_userId;
    QString     m_userName;
    QString     m_dbError;
    QList<int>  m_navStack;
    bool        m_dbReady = false;
};
