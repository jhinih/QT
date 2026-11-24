// =============================================================
// Capture.cpp
// 说明：进入 --capture 模式后，程序用 offscreen 平台真实构造
//       MainWindow，按「登录 → 各功能页」的信号链逐页切换，
//       每页调用 QWidget::grab() 渲染为 PNG。截图由程序自己生成，
//       不依赖任何外部截图工具，也不拍摄桌面上的其它窗口。
// 运行：HospitalClinicSys.exe --capture
// =============================================================
#include "Capture.h"

#include "DatabaseManager.h"
#include "MainWindow.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QObject>
#include <QPixmap>
#include <QStringConverter>
#include <QTextStream>
#include <QWidget>

namespace {

QObject *findByClass(QObject *root, const char *className)
{
    const QList<QObject *> children = root->findChildren<QObject *>();
    for (QObject *o : children) {
        if (QString::fromLatin1(o->metaObject()->className())
            == QLatin1String(className))
            return o;
    }
    return nullptr;
}

struct Shot
{
    int         no;
    const char *file;
    const char *title;
};

} // namespace

int runCapture(const QString &dbFilePath, const QString &outDir)
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    if (!QDir().mkpath(outDir)) {
        out << "无法创建截图输出目录：" << outDir << "\n";
        return 1;
    }

    // 用系统临时目录里的数据库副本：既让「操作记录」页有真实内容，
    // 又不污染用户实际的 hospital.db，截图目录里也只保留 PNG。
    const QString captureDb =
        QDir::tempPath() + QStringLiteral("/HospitalClinicSys_capture.db");
    QFile::remove(captureDb);
    if (QFile::exists(dbFilePath) && !QFile::copy(dbFilePath, captureDb))
        out << "提示：参考库复制失败，将自动新建并初始化示例数据\n";

    MainWindow w(captureDb);
    w.resize(1020, 700);
    w.show();
    for (int i = 0; i < 3; ++i)
        QApplication::processEvents();

    // 真实调用登录校验，拿到与界面一致的用户信息后再触发登录成功信号
    auto &dbm = DatabaseManager::instance();
    QString uid, uname, loginErr;
    const bool loginOk = dbm.checkLogin(QStringLiteral("admin"),
                                        QStringLiteral("123456"),
                                        &uid, &uname, &loginErr);
    if (!loginOk) {
        out << "登录校验失败：" << loginErr << "\n";
        return 1;
    }
    dbm.logEvent(uid, QStringLiteral("登录系统"));
    dbm.logEvent(uid, QStringLiteral("查看患者信息"));
    dbm.logEvent(uid, QStringLiteral("新增患者 张伟"));

    QObject *login   = findByClass(&w, "LoginPage");
    QObject *welcome = findByClass(&w, "WelcomePage");
    QObject *patient = findByClass(&w, "PatientPage");
    if (!login || !welcome || !patient) {
        out << "未能在页面栈中定位到页面对象\n";
        return 1;
    }

    const Shot shots[7] = {
        {1, "login",         "登录页"},
        {2, "welcome",       "欢迎页（四个功能入口）"},
        {3, "patient",       "患者管理（QTableView + QSqlTableModel）"},
        {4, "patient_edit",  "患者信息编辑（QDataWidgetMapper）"},
        {5, "department",    "科室管理（QSqlQueryModel）"},
        {6, "doctor",        "医生管理（QSqlQueryModel）"},
        {7, "history",       "操作记录（History LEFT JOIN User）"},
    };

    auto save = [&out, &w, &outDir](const Shot &s) -> bool {
        for (int i = 0; i < 4; ++i)
            QApplication::processEvents();
        const QPixmap pm = w.grab();
        const QString path = QStringLiteral("%1/%2_%3.png")
                                 .arg(outDir)
                                 .arg(s.no, 2, 10, QLatin1Char('0'))
                                 .arg(QLatin1String(s.file));
        const bool ok = !pm.isNull() && pm.save(path, "PNG");
        out << (ok ? QStringLiteral("  [OK] ") : QStringLiteral("  [NG] "))
            << path << QStringLiteral("   ") << QString::fromUtf8(s.title) << "\n";
        return ok;
    };

    out << "============================================================\n";
    out << " 医院诊疗系统 · 界面截图生成（Qt 自身 offscreen 真实渲染）\n";
    out << " 参考库副本：" << captureDb << "\n";
    out << "============================================================\n";

    int okCount = 0;
    okCount += save(shots[0]) ? 1 : 0;                       // 登录页（首屏）
    QMetaObject::invokeMethod(login, "loginSucceeded", Qt::DirectConnection,
                              Q_ARG(QString, uid), Q_ARG(QString, uname));
    okCount += save(shots[1]) ? 1 : 0;                       // 欢迎页
    QMetaObject::invokeMethod(welcome, "openPatients", Qt::DirectConnection);
    okCount += save(shots[2]) ? 1 : 0;                       // 患者管理
    QMetaObject::invokeMethod(patient, "addRequested", Qt::DirectConnection);
    okCount += save(shots[3]) ? 1 : 0;                       // 患者编辑（新增）
    QMetaObject::invokeMethod(welcome, "openDepartments", Qt::DirectConnection);
    okCount += save(shots[4]) ? 1 : 0;                       // 科室管理
    QMetaObject::invokeMethod(welcome, "openDoctors", Qt::DirectConnection);
    okCount += save(shots[5]) ? 1 : 0;                       // 医生管理
    QMetaObject::invokeMethod(welcome, "openHistory", Qt::DirectConnection);
    okCount += save(shots[6]) ? 1 : 0;                       // 操作记录

    out << "------------------------------------------------------------\n";
    out << "共生成 " << okCount << " / 7 张，输出目录：" << outDir << "\n";
    out.flush();

    QFile::remove(captureDb);
    return okCount == 7 ? 0 : 1;
}
