// =============================================================
// WelcomePage.h —— 欢迎页（QStackedWidget 第 1 页）
// 四个入口按钮，演示 QStackedWidget 的页面切换。
// =============================================================
#pragma once

#include <QWidget>

class WelcomePage : public QWidget
{
    Q_OBJECT
public:
    explicit WelcomePage(QWidget *parent = nullptr);

signals:
    void openDepartments();
    void openDoctors();
    void openPatients();
    void openHistory();
};
