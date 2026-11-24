// =============================================================
// SelfTest.cpp
// 说明：所有断言都调用项目里真实使用的类和方法（不另写一套逻辑），
//       因此这里通过 == 界面上的功能可用。每次运行都会重建全新的自检库，
//       保证结果可复现。运行：HospitalClinicSys.exe --self-test
// =============================================================
#include "SelfTest.h"

#include "DatabaseManager.h"
#include "PatientModel.h"
#include "MainWindow.h"

#include <QApplication>
#include <QByteArray>
#include <QComboBox>
#include <QDataWidgetMapper>
#include <QDate>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStackedWidget>
#include <QStringConverter>
#include <QStringList>
#include <QTableView>
#include <QTextStream>
#include <QVariantList>
#include <QtGlobal>
#include <cstdio>

namespace {
struct Case
{
    QString item;
    QString expect;
    QString actual;
    bool    ok;
};
} // namespace

int runSelfTest(const QString &dbFilePath)
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    QList<Case> cases;
    auto check = [&cases](const QString &item, const QString &expect,
                          bool ok, const QString &actual) {
        cases.append(Case{item, expect, actual, ok});
    };
    auto &dbm = DatabaseManager::instance();
    auto count = [&dbm](const QString &table) {
        return dbm.queryScalar(QStringLiteral("SELECT COUNT(*) FROM \"%1\"").arg(table)).toInt();
    };
    auto findRow = [](PatientModel &m, const QString &id) {
        for (int i = 0; i < m.rowCount(); ++i)
            if (m.data(m.index(i, PatientModel::ColId)).toString() == id)
                return i;
        return -1;
    };

    // 每次自检都用全新的数据库，保证结果可复现
    QFile::remove(dbFilePath);

    out << "================================================================================\n";
    out << " 医院诊疗系统 · Qt SQL / View-Model 运行自检\n";
    out << " Qt " << qVersion() << "  |  GCC " << __VERSION__ << "\n";
    out << " 驱动 QSQLITE  |  自检库 " << dbFilePath << "\n";
    out << "================================================================================\n\n";

    // ---------- 1. 数据层 + Model/Mapper：全部走界面实际使用的调用链 ----------
    {
        const bool driverOk = QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"));
        check(QStringLiteral("QSQLITE 驱动可用"), QStringLiteral("true"),
              driverOk, driverOk ? QStringLiteral("true") : QStringLiteral("false"));

        QString connErr, schemaErr;
        const bool connOk = dbm.connectToDatabase(dbFilePath, &connErr);
        const bool schemaOk = connOk && dbm.initSchema(&schemaErr);
        check(QStringLiteral("连接数据库并自动建表"), QStringLiteral("连接成功 / 5 张表建立"),
              schemaOk,
              schemaOk ? QStringLiteral("连接成功，initSchema 完成")
                       : (connOk ? schemaErr : connErr));

        QStringList tables = dbm.database().tables();
        tables.sort();
        const QString tableNames = tables.join(QStringLiteral(", "));
        check(QStringLiteral("自动建立 5 张数据表"),
              QStringLiteral("Department, Doctor, History, Patient, User"),
              tables.size() == 5 &&
                  tableNames == QStringLiteral("Department, Doctor, History, Patient, User"),
              tableNames);

        const QString seed = QStringLiteral("%1/%2/%3/%4")
                                 .arg(count(QStringLiteral("User")))
                                 .arg(count(QStringLiteral("Department")))
                                 .arg(count(QStringLiteral("Doctor")))
                                 .arg(count(QStringLiteral("Patient")));
        check(QStringLiteral("示例数据写入（用户/科室/医生/患者）"),
              QStringLiteral("1/3/3/3"), seed == QStringLiteral("1/3/3/3"), seed);

        PatientModel model;
        const QString header0 = model.headerData(0, Qt::Horizontal).toString();
        check(QStringLiteral("QSqlTableModel 加载 Patient"),
              QStringLiteral("3 行 / 10 列 / 表头「编号」"),
              model.rowCount() == 3 && model.columnCount() == 10 &&
                  header0 == QStringLiteral("编号"),
              QStringLiteral("%1 行 / %2 列 / 表头「%3」")
                  .arg(model.rowCount()).arg(model.columnCount()).arg(header0));

        QString uid, uname, loginErr;
        const bool loginOk = dbm.checkLogin(QStringLiteral("admin"),
                                            QStringLiteral("123456"), &uid, &uname, &loginErr);
        check(QStringLiteral("登录检测 admin / 123456"),
              QStringLiteral("U001 / 系统管理员"),
              loginOk && uid == QStringLiteral("U001") && uname == QStringLiteral("系统管理员"),
              loginOk ? QStringLiteral("%1 / %2").arg(uid, uname) : loginErr);

        QString wrongErr;
        const bool wrongOk = dbm.checkLogin(QStringLiteral("admin"),
                                            QStringLiteral("wrongpwd"),
                                            nullptr, nullptr, &wrongErr);
        check(QStringLiteral("错误密码被拒绝并给出中文提示"),
              QStringLiteral("拒绝 / 提示「用户名或密码错误」"),
              !wrongOk && wrongErr.contains(QStringLiteral("用户名或密码错误")),
              wrongOk ? QStringLiteral("意外登录成功") : wrongErr);

        QString emptyErr;
        const bool emptyOk = dbm.checkLogin(QString(), QStringLiteral("123456"),
                                            nullptr, nullptr, &emptyErr);
        check(QStringLiteral("空用户名被拒绝并给出中文提示"),
              QStringLiteral("拒绝 / 提示「不能为空」"),
              !emptyOk && emptyErr.contains(QStringLiteral("不能为空")),
              emptyOk ? QStringLiteral("意外登录成功") : emptyErr);

        QString regErr, dupErr;
        const bool regOk = dbm.registerUser(QStringLiteral("selftest"),
                                            QStringLiteral("888888"),
                                            QStringLiteral("自检账号"), &regErr);
        const bool dupOk = dbm.registerUser(QStringLiteral("selftest"),
                                            QStringLiteral("999999"),
                                            QStringLiteral("重复账号"), &dupErr);
        check(QStringLiteral("注册新用户 / 拒绝重复用户名"),
              QStringLiteral("注册成功 / 重名被拒绝"),
              regOk && !dupOk && dupErr.contains(QStringLiteral("已被注册")),
              regOk ? (dupOk ? QStringLiteral("重名未被拦截") : dupErr) : regErr);

        const auto likeRows = dbm.queryRows(
            QStringLiteral(R"(SELECT "NAME" FROM "Patient" WHERE "NAME" LIKE ?)"),
            QVariantList{QStringLiteral("%张%")});
        check(QStringLiteral("QSqlQuery 参数绑定查询（? + bindValue）"),
              QStringLiteral("1 条 / 张伟"),
              likeRows.size() == 1 &&
                  likeRows.first().at(0).toString() == QStringLiteral("张伟"),
              QStringLiteral("%1 条 / %2")
                  .arg(likeRows.size())
                  .arg(likeRows.isEmpty() ? QStringLiteral("无")
                                          : likeRows.first().at(0).toString()));

        model.applyFilter(QStringLiteral("张伟"));
        const int filtered = model.rowCount();
        model.applyFilter(QStringLiteral("不存在的人"));
        const int none = model.rowCount();
        model.clearFilter();
        const int restored = model.rowCount();
        check(QStringLiteral("Model 查找过滤 / 无结果 / 清空恢复"),
              QStringLiteral("1 / 0 / 3"),
              filtered == 1 && none == 0 && restored == 3,
              QStringLiteral("%1 / %2 / %3").arg(filtered).arg(none).arg(restored));

        // ---- 新增：与 PatientEditPage::onSave 完全相同的 Model 操作流程 ----
        const QString newId = QStringLiteral("P_SELFTEST");
        const QString newCard = QStringLiteral("440101200001011234");
        const QString dob = QStringLiteral("2000-01-01");
        const int row = model.rowCount();
        const bool inserted = model.insertRow(row);
        model.setData(model.index(row, PatientModel::ColId), newId);
        model.setData(model.index(row, PatientModel::ColIdCard), newCard);
        model.setData(model.index(row, PatientModel::ColName), QStringLiteral("自检患者"));
        model.setData(model.index(row, PatientModel::ColSex), 1);
        model.setData(model.index(row, PatientModel::ColDob), dob);
        model.setData(model.index(row, PatientModel::ColHeight), 170.0);
        model.setData(model.index(row, PatientModel::ColWeight), 60.0);
        model.setData(model.index(row, PatientModel::ColMobile), QStringLiteral("13900139000"));
        model.setData(model.index(row, PatientModel::ColAge),
                      PatientModel::ageFromDob(dob));
        model.setData(model.index(row, PatientModel::ColCreated),
                      DatabaseManager::nowStamp());
        QString addErr;
        const bool addOk = model.submitAndRefresh(&addErr);
        const int afterAdd = model.rowCount();
        const auto addedRow = dbm.querySingleRow(
            QStringLiteral(R"(SELECT "NAME", "AGE" FROM "Patient" WHERE "ID" = ?)"),
            QVariantList{newId});
        check(QStringLiteral("新增患者（Model 提交 → 数据库）"),
              QStringLiteral("4 行 / 可查 / 年龄自动计算"),
              inserted && addOk && afterAdd == 4 && addedRow.size() == 2 &&
                  addedRow.at(0).toString() == QStringLiteral("自检患者") &&
                  addedRow.at(1).toInt() > 0,
              addOk ? QStringLiteral("%1 行 / %2 / 年龄 %3")
                          .arg(afterAdd)
                          .arg(addedRow.isEmpty() ? QStringLiteral("未查到")
                                                  : addedRow.at(0).toString())
                          .arg(addedRow.isEmpty() ? 0 : addedRow.at(1).toInt())
                    : addErr);

        // ---- 修改 ----
        int target = findRow(model, newId);
        model.setData(model.index(target, PatientModel::ColName),
                      QStringLiteral("自检患者（已修改）"));
        model.setData(model.index(target, PatientModel::ColWeight), 76.5);
        QString modErr;
        const bool modOk = model.submitAndRefresh(&modErr);
        const auto modRow = dbm.querySingleRow(
            QStringLiteral(R"(SELECT "NAME", "WEIGHT" FROM "Patient" WHERE "ID" = ?)"),
            QVariantList{newId});
        check(QStringLiteral("修改患者并刷新（数据库同步）"),
              QStringLiteral("自检患者（已修改） / 76.5"),
              modOk && modRow.size() == 2 &&
                  modRow.at(0).toString() == QStringLiteral("自检患者（已修改）") &&
                  modRow.at(1).toDouble() == 76.5,
              modOk ? QStringLiteral("%1 / %2")
                          .arg(modRow.isEmpty() ? QStringLiteral("未查到")
                                                : modRow.at(0).toString())
                          .arg(modRow.isEmpty() ? 0.0 : modRow.at(1).toDouble())
                    : modErr);

        // ---- 删除 ----
        target = findRow(model, newId);
        const bool removed = model.removeRow(target);
        QString delErr;
        const bool delOk = model.submitAndRefresh(&delErr);
        const int afterDel = model.rowCount();
        const int dbLeft = dbm.queryScalar(
                               QStringLiteral(R"(SELECT COUNT(*) FROM "Patient" WHERE "ID" = ?)"),
                               QVariantList{newId}).toInt();
        check(QStringLiteral("删除患者并刷新（数据库同步）"),
              QStringLiteral("3 行 / 库中已无该 ID"),
              removed && delOk && afterDel == 3 && dbLeft == 0,
              delOk ? QStringLiteral("%1 行 / 库中剩余 %2 条").arg(afterDel).arg(dbLeft)
                    : delErr);

        const bool u1 = dbm.patientIdCardExists(QStringLiteral("440101199005120011"));
        const bool u2 = dbm.patientIdCardExists(QStringLiteral("440101199005120011"),
                                                QStringLiteral("P001"));
        const bool u3 = dbm.patientIdCardExists(newCard);
        check(QStringLiteral("身份证唯一性校验（含排除自身）"),
              QStringLiteral("true / false / false"),
              u1 && !u2 && !u3,
              QStringLiteral("%1 / %2 / %3")
                  .arg(u1 ? QStringLiteral("true") : QStringLiteral("false"),
                       u2 ? QStringLiteral("true") : QStringLiteral("false"),
                       u3 ? QStringLiteral("true") : QStringLiteral("false")));

        const QDate birth(1990, 5, 12);
        const QDate today = QDate::currentDate();
        const int expectedAge = today.year() - birth.year() -
                                ((today.month() < birth.month() ||
                                  (today.month() == birth.month() && today.day() < birth.day()))
                                     ? 1 : 0);
        const int gotAge = PatientModel::ageFromDob(QStringLiteral("1990-05-12"));
        check(QStringLiteral("按出生日期自动计算年龄"),
              QString::number(expectedAge), gotAge == expectedAge,
              QString::number(gotAge));

        // ---- QDataWidgetMapper 双向绑定：与 PatientEditPage::setModel 相同 ----
        QLineEdit nameEdit;
        QComboBox sexBox;
        sexBox.addItem(QStringLiteral("女"));
        sexBox.addItem(QStringLiteral("男"));
        QDataWidgetMapper mapper;
        mapper.setSubmitPolicy(QDataWidgetMapper::ManualSubmit);
        mapper.setModel(&model);
        mapper.addMapping(&nameEdit, PatientModel::ColName);
        mapper.addMapping(&sexBox, PatientModel::ColSex,
                          QByteArrayLiteral("currentIndex"));
        mapper.setCurrentIndex(0);
        const QString shownName = nameEdit.text();
        const int shownSex = sexBox.currentIndex();
        nameEdit.setText(QStringLiteral("映射写回测试"));
        const bool mapperSubmit = mapper.submit();
        const QString modelVal = model.data(model.index(0, PatientModel::ColName)).toString();
        model.revertAll();     // 撤销，不写入数据库
        const QString dbVal = dbm.queryScalar(
                                  QStringLiteral(R"(SELECT "NAME" FROM "Patient" WHERE "ID" = ?)"),
                                  QVariantList{QStringLiteral("P001")}).toString();
        check(QStringLiteral("QDataWidgetMapper 双向绑定（读 / 写 / 撤销）"),
              QStringLiteral("张伟 / 男 / 写回成功 / 库中原值不变"),
              shownName == QStringLiteral("张伟") && shownSex == 1 &&
                  mapperSubmit && modelVal == QStringLiteral("映射写回测试") &&
                  dbVal == QStringLiteral("张伟"),
              QStringLiteral("%1 / %2 / %3 / %4")
                  .arg(shownName,
                       shownSex == 1 ? QStringLiteral("男") : QStringLiteral("女"),
                       modelVal, dbVal));

        dbm.logEvent(QStringLiteral("U001"), QStringLiteral("自检：Qt SQL 功能验证"));
        const auto hist = dbm.queryRows(
            QStringLiteral(R"(SELECT h."EVENT", COALESCE(u."FULLNAME", '未注册用户') )"
                           R"(FROM "History" h LEFT JOIN "User" u ON h."USER_ID" = u."ID" )"
                           R"(WHERE h."USER_ID" = ?)"),
            QVariantList{QStringLiteral("U001")});
        check(QStringLiteral("操作日志写入 + 关联查询（History LEFT JOIN User）"),
              QStringLiteral("1 条 / 操作人=系统管理员"),
              hist.size() == 1 &&
                  hist.first().at(1).toString() == QStringLiteral("系统管理员"),
              QStringLiteral("%1 条 / %2")
                  .arg(hist.size())
                  .arg(hist.isEmpty() ? QStringLiteral("无")
                                      : hist.first().at(1).toString()));

        QString idemErr;
        const bool idemOk = dbm.initSchema(&idemErr);   // 重复初始化应幂等
        const int finalRows = model.rowCount();
        const int finalDb = count(QStringLiteral("Patient"));
        check(QStringLiteral("重复初始化幂等 / Model 与数据库最终一致"),
              QStringLiteral("3 行 = 库中 3 行"),
              idemOk && finalRows == 3 && finalDb == 3,
              QStringLiteral("%1 行 = 库中 %2 行").arg(finalRows).arg(finalDb));
    }

    // 数据层对象全部析构后再关闭连接，避免 Qt 报「连接仍在使用」
    dbm.closeDatabase();

    // ---------- 2. 界面层冒烟：真实构造 MainWindow（7 个页面 + 自动建库）----------
    const QString guiDb = QFileInfo(dbFilePath).absolutePath() + QStringLiteral("/hospital.db");
    {
        MainWindow w(guiDb);
        const int stacks = w.findChildren<QStackedWidget *>().size();
        const int views = w.findChildren<QTableView *>().size();
        bool hasIdentity = false;
        const auto labels = w.findChildren<QLabel *>();
        for (QLabel *l : labels) {
            if (l->text().contains(QStringLiteral("2024414300118"))) {
                hasIdentity = true;
                break;
            }
        }
        const bool fileOk = QFile::exists(guiDb);
        check(QStringLiteral("GUI 层构造（页面栈 / 4 视图 / 学号姓名 / 自动建库）"),
              QStringLiteral("1 个页面栈 / 4 个 QTableView / 学号可见 / hospital.db 生成"),
              stacks == 1 && views >= 4 && hasIdentity && fileOk,
              QStringLiteral("%1 个页面栈 / %2 个 QTableView / 学号%3 / 自动建库%4")
                  .arg(stacks).arg(views)
                  .arg(hasIdentity ? QStringLiteral("可见") : QStringLiteral("缺失"),
                       fileOk ? QStringLiteral("成功") : QStringLiteral("失败")));
    }
    dbm.closeDatabase();

    // ---------- 3. 数据库连接失败时的中文提示 ----------
    {
        QString failErr;
        const bool failOk = dbm.connectToDatabase(
            QStringLiteral("Z:/not_exist/hospital.db"), &failErr);
        check(QStringLiteral("数据库连接失败中文提示"),
              QStringLiteral("拒绝连接 / 提示「数据库连接失败」"),
              !failOk && failErr.contains(QStringLiteral("数据库连接失败")),
              failOk ? QStringLiteral("意外连接成功")
                     : failErr.split(QLatin1Char('\n')).first());
        dbm.closeDatabase();
    }

    // ---------- 输出可直接截图 / 直接贴进报告的结果表 ----------
    out << "| 序号 | 验证项 | 期望 | 实际 | 结论 |\n";
    out << "|---|---|---|---|---|\n";
    int passed = 0;
    for (int i = 0; i < cases.size(); ++i) {
        const Case &c = cases.at(i);
        if (c.ok) ++passed;
        out << "| " << QString::number(i + 1).rightJustified(2, QLatin1Char('0'))
            << " | " << c.item << " | " << c.expect << " | " << c.actual
            << " | " << (c.ok ? QStringLiteral("通过") : QStringLiteral("需检查")) << " |\n";
    }
    out << "\n";
    if (passed == cases.size())
        out << "共 " << cases.size() << " 项验证，全部通过：" << passed << " 项\n";
    else
        out << "共 " << cases.size() << " 项验证，通过 " << passed << " 项，请检查上表标注项\n";
    out << "================================================================================\n";
    out.flush();

    return passed == cases.size() ? 0 : 1;
}
