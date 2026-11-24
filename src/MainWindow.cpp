#include "MainWindow.h"
#include "DatabaseManager.h"
#include "PatientModel.h"
#include "LoginPage.h"
#include "WelcomePage.h"
#include "PatientPage.h"
#include "PatientEditPage.h"
#include "ExtraPages.h"

#include <QAction>
#include <QApplication>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(const QString &dbFilePath, QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("医院诊疗系统 · 用户信息管理"));
    resize(1020, 700);
    applyStyle();
    setupDatabase(dbFilePath);
    setupUi();
    setupConnections();
    goTo(PageLogin, false);
}

void MainWindow::setupDatabase(const QString &dbFilePath)
{
    QString err;
    bool ok = DatabaseManager::instance().connectToDatabase(dbFilePath, &err);
    if (ok)
        ok = DatabaseManager::instance().initSchema(&err);
    m_dbReady = ok;
    m_dbError = err;
    if (!ok)
        QMessageBox::critical(this, QStringLiteral("数据库错误"), err);
}

void MainWindow::setupUi()
{
    m_stack = new QStackedWidget(this);
    setCentralWidget(m_stack);

    m_patientModel = new PatientModel(this);

    // 顺序必须与 enum Page 一致
    m_login   = new LoginPage(m_stack);
    m_welcome = new WelcomePage(m_stack);
    m_patient = new PatientPage(m_stack);
    m_edit    = new PatientEditPage(m_stack);
    m_dept    = new DepartmentPage(m_stack);
    m_doctor  = new DoctorPage(m_stack);
    m_history = new HistoryPage(m_stack);

    m_stack->addWidget(m_login);
    m_stack->addWidget(m_welcome);
    m_stack->addWidget(m_patient);
    m_stack->addWidget(m_edit);
    m_stack->addWidget(m_dept);
    m_stack->addWidget(m_doctor);
    m_stack->addWidget(m_history);

    m_patient->setModel(m_patientModel);
    m_edit->setModel(m_patientModel);
    m_login->setDatabaseReady(m_dbReady, m_dbError);

    // ---- 代码化定制主工具栏 ----
    QToolBar *bar = addToolBar(QStringLiteral("主工具栏"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    m_backBtn = new QToolButton(bar);
    m_backBtn->setText(QStringLiteral("< 返回"));
    m_backBtn->setToolTip(QStringLiteral("返回上一页"));
    bar->addWidget(m_backBtn);

    auto *spLeft = new QWidget(bar);
    spLeft->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spLeft);

    m_title = new QLabel(bar);
    m_title->setObjectName(QStringLiteral("titleLabel"));
    m_title->setAlignment(Qt::AlignCenter);
    bar->addWidget(m_title);

    auto *spRight = new QWidget(bar);
    spRight->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bar->addWidget(spRight);

    m_userLabel = new QLabel(QStringLiteral("未登录"), bar);
    m_userLabel->setObjectName(QStringLiteral("hintLabel"));
    bar->addWidget(m_userLabel);

    // 实验要求：界面某处显示开发者学号与姓名
    auto *identity = new QLabel(
        QStringLiteral("学号：2024414300118   姓名：王鑫宇"), bar);
    identity->setObjectName(QStringLiteral("identityLabel"));
    bar->addWidget(identity);

    m_logoutBtn = new QToolButton(bar);
    m_logoutBtn->setText(QStringLiteral("退出登录"));
    bar->addWidget(m_logoutBtn);

    statusBar()->showMessage(m_dbReady
        ? QStringLiteral("数据库已连接，Qt SQL 模块就绪")
        : QStringLiteral("数据库连接不可用，请检查 config.ini"));
}

void MainWindow::setupConnections()
{
    connect(m_backBtn,   &QToolButton::clicked, this, [this]() { goBack(); });
    connect(m_logoutBtn, &QToolButton::clicked, this, [this]() { onLogout(); });

    connect(m_login, &LoginPage::loginSucceeded, this,
            [this](const QString &id, const QString &name) {
                m_userId   = id;
                m_userName = name;
                m_patient->setUserId(id);
                m_edit->setUserId(id);
                m_dept->setUserId(id);
                m_doctor->setUserId(id);
                m_userLabel->setText(QStringLiteral("当前用户：%1").arg(name));
                m_navStack.clear();
                goTo(PageWelcome, false);
            });

    connect(m_welcome, &WelcomePage::openPatients, this, [this]() {
        m_patient->refreshView();
        goTo(PagePatient);
    });
    connect(m_welcome, &WelcomePage::openDepartments, this, [this]() {
        m_dept->refreshView();
        goTo(PageDepartment);
    });
    connect(m_welcome, &WelcomePage::openDoctors, this, [this]() {
        m_doctor->refreshView();
        goTo(PageDoctor);
    });
    connect(m_welcome, &WelcomePage::openHistory, this, [this]() {
        m_history->refreshView();
        goTo(PageHistory);
    });

    connect(m_patient, &PatientPage::addRequested, this, [this]() {
        m_edit->prepareAdd();
        goTo(PagePatientEdit);
    });
    connect(m_patient, &PatientPage::editRequested, this, [this](int row) {
        m_edit->prepareEdit(row);
        goTo(PagePatientEdit);
    });
    connect(m_edit, &PatientEditPage::saved, this, [this](int row) {
        goBack();                       // 回到患者管理页
        m_patient->refreshView(row);    // 清空查询条件、重新 select、定位到该行
    });
    connect(m_edit, &PatientEditPage::cancelled, this, [this]() {
        goBack();
        m_patient->refreshView();
    });
}

void MainWindow::goTo(Page page, bool pushHistory)
{
    if (page < PageLogin || page >= PageCount) return;
    const int current = m_stack->currentIndex();
    if (current == page) return;
    if (pushHistory)
        m_navStack.append(current);
    m_stack->setCurrentIndex(page);
    updateToolbar(page);
}

void MainWindow::goBack()
{
    if (m_navStack.isEmpty()) return;
    const int prev = m_navStack.takeLast();
    m_stack->setCurrentIndex(prev);
    updateToolbar(static_cast<Page>(prev));
}

void MainWindow::onLogout()
{
    if (!m_userId.isEmpty())
        DatabaseManager::instance().logEvent(m_userId, QStringLiteral("用户退出登录"));
    m_userId.clear();
    m_userName.clear();
    m_userLabel->setText(QStringLiteral("未登录"));
    m_login->clearPassword();
    m_navStack.clear();
    m_stack->setCurrentIndex(PageLogin);
    updateToolbar(PageLogin);
    statusBar()->showMessage(QStringLiteral("已退出登录"));
}

void MainWindow::updateToolbar(Page page)
{
    static const QString titles[PageCount] = {
        QStringLiteral("登录"),       QStringLiteral("欢迎"),
        QStringLiteral("患者管理"),   QStringLiteral("编辑患者信息"),
        QStringLiteral("科室管理"),   QStringLiteral("医生管理"),
        QStringLiteral("操作记录")
    };
    m_title->setText(titles[page]);
    m_backBtn->setEnabled(!m_navStack.isEmpty());
    m_logoutBtn->setEnabled(page != PageLogin);
}

void MainWindow::applyStyle()
{
    const QString qss = QStringLiteral(R"(
QWidget { font-family: "Microsoft YaHei", "PingFang SC", "Noto Sans CJK SC", sans-serif;
          font-size: 13px; color: #22303f; }
QMainWindow, QStackedWidget { background: #f4f8fd; }
QToolBar { background: #ffffff; border: none; border-bottom: 1px solid #dde8f4;
           padding: 6px 10px; spacing: 8px; }
QToolBar QToolButton { background: #ffffff; border: 1px solid #d3e0ee;
           border-radius: 6px; padding: 5px 12px; color: #2b3d52; }
QToolBar QToolButton:hover { background: #eaf4ff; border-color: #1668b3; color: #1668b3; }
QToolBar QToolButton:disabled { color: #a8b6c6; background: #f7f9fc; }
QLabel#titleLabel { font-size: 16px; font-weight: 600; color: #1668b3; padding: 0 12px; }
QLabel#identityLabel { color: #1668b3; font-weight: 600; padding: 0 10px; }
QLabel#pageTitle { font-size: 22px; font-weight: 600; color: #1a4f82; }
QLabel#hintLabel { color: #6b7c8f; font-size: 12px; }
QLabel#statusLabel { color: #1e6f45; font-size: 12px; padding: 2px; }
QFrame#card { background: #ffffff; border: 1px solid #dde8f4; border-radius: 10px; }
QPushButton { background: #ffffff; border: 1px solid #d3e0ee; border-radius: 6px;
           padding: 7px 16px; color: #2b3d52; }
QPushButton:hover { background: #eaf4ff; border-color: #1668b3; color: #1668b3; }
QPushButton#primaryBtn { background: #1668b3; color: #ffffff;
           border: 1px solid #1668b3; font-weight: 600; }
QPushButton#primaryBtn:hover { background: #0f5599; color: #ffffff; }
QPushButton#tileBtn { font-size: 16px; font-weight: 600; background: #ffffff;
           border: 1px solid #d3e0ee; border-radius: 10px; color: #1a4f82; }
QPushButton#tileBtn:hover { background: #eaf4ff; border-color: #1668b3; }
QLineEdit, QComboBox, QDateEdit, QDoubleSpinBox { background: #ffffff;
           border: 1px solid #d3e0ee; border-radius: 6px; padding: 6px 8px;
           selection-background-color: #1668b3; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QDoubleSpinBox:focus { border-color: #1668b3; }
QTableView { background: #ffffff; border: 1px solid #dde8f4; border-radius: 8px;
           gridline-color: #eaf0f7; alternate-background-color: #f8fbff;
           selection-background-color: #d6e9ff; selection-color: #12263a; }
QHeaderView::section { background: #eaf3fd; color: #1668b3; font-weight: 600;
           border: none; border-right: 1px solid #dbe5f1; padding: 7px; }
QStatusBar { background: #ffffff; color: #6b7c8f; border-top: 1px solid #dde8f4; }
)");
    qApp->setStyleSheet(qss);
}
