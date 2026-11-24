#include "WelcomePage.h"

#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

WelcomePage::WelcomePage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(48, 40, 48, 40);
    root->addStretch(1);

    auto *title = new QLabel(QStringLiteral("医院诊疗系统 · 用户信息管理"), this);
    title->setObjectName(QStringLiteral("pageTitle"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);

    auto *sub = new QLabel(QStringLiteral("请选择要进入的功能模块"), this);
    sub->setObjectName(QStringLiteral("hintLabel"));
    sub->setAlignment(Qt::AlignCenter);
    root->addWidget(sub);
    root->addSpacing(36);

    auto *grid = new QGridLayout;
    grid->setSpacing(24);

    auto makeTile = [this, grid](const QString &text, const QString &tip,
                                 int row, int col) {
        auto *btn = new QPushButton(text, this);
        btn->setObjectName(QStringLiteral("tileBtn"));
        btn->setToolTip(tip);
        btn->setMinimumSize(190, 130);
        btn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        grid->addWidget(btn, row, col);
        return btn;
    };

    // 四个入口：每个按钮只需连接到对应的信号，MainWindow 负责切换 QStackedWidget 页面
    auto *dept = makeTile(QStringLiteral("科室管理"), QStringLiteral("维护科室信息（选做）"), 0, 0);
    auto *doc  = makeTile(QStringLiteral("医生管理"), QStringLiteral("维护医生信息（选做）"), 0, 1);
    auto *pat  = makeTile(QStringLiteral("患者管理"), QStringLiteral("患者信息增删改查"),       1, 0);
    auto *hist = makeTile(QStringLiteral("操作记录"), QStringLiteral("查询用户操作日志（选做）"), 1, 1);

    connect(dept, &QPushButton::clicked, this, &WelcomePage::openDepartments);
    connect(doc,  &QPushButton::clicked, this, &WelcomePage::openDoctors);
    connect(pat,  &QPushButton::clicked, this, &WelcomePage::openPatients);
    connect(hist, &QPushButton::clicked, this, &WelcomePage::openHistory);

    root->addLayout(grid, 3);
    root->addStretch(2);
}
