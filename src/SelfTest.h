// =============================================================
// SelfTest.h —— 无界面运行自检（可选功能）
// 运行方式：HospitalClinicSys.exe --self-test
// 用项目自身的 DatabaseManager / PatientModel / QDataWidgetMapper /
// MainWindow 在真实 Qt SQL 引擎上跑一遍，输出可直接截图进实验报告的结果表。
// =============================================================
#pragma once

#include <QString>

// 返回 0 表示全部验证通过，1 表示存在未通过项
int runSelfTest(const QString &dbFilePath);
