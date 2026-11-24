// =============================================================
// Capture.h
// 说明：--capture 模式的入口。用 Qt 自身渲染界面并保存 PNG，
//       供实验报告截图使用；全程走项目真实的类与信号链。
// =============================================================
#pragma once

#include <QString>

// dbFilePath: 参考数据库（hospital.db），会复制成副本以免改动用户数据
// outDir    : 截图输出目录
// 返回 0 表示 7 张截图全部生成成功
int runCapture(const QString &dbFilePath, const QString &outDir);
