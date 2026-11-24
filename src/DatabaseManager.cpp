// =============================================================
// DatabaseManager.cpp
// 说明：DDL 与种子数据与 sql/hospital_sqlite.sql、sql/hospital_seed.sql
//       保持完全一致；程序内嵌一份是为了「解压即用」，不依赖外部文件路径。
// =============================================================
#include "DatabaseManager.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QDateTime>
#include <QRandomGenerator>
#include <QStringList>
#include <QDebug>

namespace {
constexpr auto kConnectionName = "hospital_conn";

// 与 sql/hospital_sqlite.sql 完全一致
const QStringList kDdl = {
    QStringLiteral(R"(CREATE TABLE IF NOT EXISTS "User" (
        "ID" TEXT NOT NULL PRIMARY KEY,
        "FULLNAME" TEXT NOT NULL,
        "USERNAME" TEXT NOT NULL UNIQUE,
        "PASSWORD" TEXT NOT NULL))"),
    QStringLiteral(R"(CREATE TABLE IF NOT EXISTS "Department" (
        "ID" TEXT NOT NULL PRIMARY KEY,
        "NAME" TEXT NOT NULL UNIQUE))"),
    QStringLiteral(R"(CREATE TABLE IF NOT EXISTS "Doctor" (
        "ID" TEXT NOT NULL PRIMARY KEY,
        "EMPLOYEENO" TEXT NOT NULL UNIQUE,
        "NAME" TEXT NOT NULL,
        "DEPARTMENT_ID" TEXT,
        FOREIGN KEY ("DEPARTMENT_ID") REFERENCES "Department"("ID") ON DELETE SET NULL ON UPDATE CASCADE))"),
    QStringLiteral(R"(CREATE TABLE IF NOT EXISTS "Patient" (
        "ID" TEXT NOT NULL PRIMARY KEY,
        "ID_CARD" TEXT UNIQUE,
        "NAME" TEXT NOT NULL,
        "SEX" INTEGER,
        "DOB" TEXT,
        "HEIGHT" REAL,
        "WEIGHT" REAL,
        "MOBILEPHONE" TEXT,
        "AGE" INTEGER,
        "CREATEDTIMESTAMP" TEXT))"),
    QStringLiteral(R"(CREATE TABLE IF NOT EXISTS "History" (
        "ID" TEXT NOT NULL PRIMARY KEY,
        "USER_ID" TEXT,
        "EVENT" TEXT,
        "TIMESTAMP" TEXT,
        FOREIGN KEY ("USER_ID") REFERENCES "User"("ID") ON DELETE SET NULL ON UPDATE CASCADE))")
};

// 与 sql/hospital_seed.sql 完全一致（INSERT OR IGNORE 保证可重复执行）
const QStringList kSeed = {
    QStringLiteral(R"(INSERT OR IGNORE INTO "User" ("ID","FULLNAME","USERNAME","PASSWORD") VALUES
        ('U001','系统管理员','admin','123456'))"),
    QStringLiteral(R"(INSERT OR IGNORE INTO "Department" ("ID","NAME") VALUES
        ('D001','内科'),('D002','外科'),('D003','儿科'))"),
    QStringLiteral(R"(INSERT OR IGNORE INTO "Doctor" ("ID","EMPLOYEENO","NAME","DEPARTMENT_ID") VALUES
        ('DOC001','EMP001','张伟','D001'),('DOC002','EMP002','李娜','D002'),('DOC003','EMP003','赵敏','D003'))"),
    QStringLiteral(R"(INSERT OR IGNORE INTO "Patient"
        ("ID","ID_CARD","NAME","SEX","DOB","HEIGHT","WEIGHT","MOBILEPHONE","AGE","CREATEDTIMESTAMP") VALUES
        ('P001','440101199005120011','张伟',1,'1990-05-12',175.0,70.5,'13800138001',36,'2026-11-23 09:00:00'),
        ('P002','440101199808230022','李娜',0,'1998-08-23',162.0,52.0,'13800138002',28,'2026-11-23 09:05:00'),
        ('P003','440101197501300033','王强',1,'1975-01-30',170.0,78.0,'13800138003',51,'2026-11-23 09:10:00'))")
};
} // namespace

DatabaseManager &DatabaseManager::instance()
{
    static DatabaseManager s_instance;   // C++11 起局部静态对象线程安全
    return s_instance;
}

QSqlDatabase DatabaseManager::database() const
{
    return QSqlDatabase::database(QLatin1String(kConnectionName));
}

bool DatabaseManager::connectToDatabase(const QString &dbFilePath, QString *errorText)
{
    if (QSqlDatabase::contains(QLatin1String(kConnectionName))) {
        QSqlDatabase::removeDatabase(QLatin1String(kConnectionName));
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                QLatin1String(kConnectionName));
    db.setDatabaseName(dbFilePath);
    if (!db.open()) {
        const QString msg = QStringLiteral("数据库连接失败：%1\n数据库文件：%2\n请检查 config.ini 中的 database/path 是否指向一个可写目录。")
                                .arg(db.lastError().text(), dbFilePath);
        if (errorText) *errorText = msg;
        m_connected = false;
        return false;
    }

    m_connected = true;
    return true;
}

void DatabaseManager::closeDatabase()
{
    if (QSqlDatabase::contains(QLatin1String(kConnectionName))) {
        QSqlDatabase::database(QLatin1String(kConnectionName)).close();
        QSqlDatabase::removeDatabase(QLatin1String(kConnectionName));
    }
    m_connected = false;
}

bool DatabaseManager::initSchema(QString *errorText)
{
    for (const QString &sql : kDdl) {
        if (!execute(sql, QVariantList(), errorText))
            return false;
    }
    for (const QString &sql : kSeed) {
        if (!execute(sql, QVariantList(), errorText))
            return false;
    }
    return true;
}

// ---------------- QSqlQuery 通用查询 ----------------

bool DatabaseManager::execute(const QString &sql, const QVariantList &params,
                              QString *errorText)
{
    if (!m_connected) {
        if (errorText) *errorText = QStringLiteral("数据库尚未连接，无法执行 SQL。");
        return false;
    }
    QSqlQuery q(database());
    if (!q.prepare(sql)) {
        if (errorText) *errorText = QStringLiteral("SQL 预处理出错：%1").arg(q.lastError().text());
        return false;
    }
    for (const QVariant &v : params)
        q.addBindValue(v);
    if (!q.exec()) {
        if (errorText) *errorText = QStringLiteral("SQL 执行出错：%1").arg(q.lastError().text());
        return false;
    }
    return true;
}

QList<QVariantList> DatabaseManager::queryRows(const QString &sql,
                                               const QVariantList &params,
                                               QString *errorText)
{
    QList<QVariantList> result;
    if (!m_connected) {
        if (errorText) *errorText = QStringLiteral("数据库尚未连接，无法查询。");
        return result;
    }
    QSqlQuery q(database());
    if (!q.prepare(sql)) {
        if (errorText) *errorText = QStringLiteral("SQL 预处理出错：%1").arg(q.lastError().text());
        return result;
    }
    for (const QVariant &v : params)
        q.addBindValue(v);
    if (!q.exec()) {
        if (errorText) *errorText = QStringLiteral("SQL 查询出错：%1").arg(q.lastError().text());
        return result;
    }
    const int colCount = q.record().count();
    while (q.next()) {
        QVariantList row;
        row.reserve(colCount);
        for (int i = 0; i < colCount; ++i)
            row.append(q.value(i));
        result.append(row);
    }
    return result;
}

QVariantList DatabaseManager::querySingleRow(const QString &sql,
                                             const QVariantList &params,
                                             QString *errorText)
{
    const QList<QVariantList> rows = queryRows(sql, params, errorText);
    return rows.isEmpty() ? QVariantList() : rows.first();
}

QVariant DatabaseManager::queryScalar(const QString &sql,
                                      const QVariantList &params,
                                      QString *errorText)
{
    const QVariantList row = querySingleRow(sql, params, errorText);
    return row.isEmpty() ? QVariant() : row.first();
}

// ---------------- 业务封装 ----------------

bool DatabaseManager::checkLogin(const QString &username, const QString &password,
                                 QString *userId, QString *fullName, QString *errorText)
{
    if (username.trimmed().isEmpty() || password.isEmpty()) {
        if (errorText) *errorText = QStringLiteral("用户名或密码不能为空，请重新输入。");
        return false;
    }
    QString qErr;
    const QVariantList row = querySingleRow(
        QStringLiteral(R"(SELECT "ID", "FULLNAME" FROM "User" WHERE "USERNAME" = ? AND "PASSWORD" = ?)"),
        QVariantList{username.trimmed(), password}, &qErr);
    if (!qErr.isEmpty()) {
        if (errorText) *errorText = qErr;
        return false;
    }
    if (row.isEmpty()) {
        if (errorText) *errorText = QStringLiteral("用户名或密码错误，请重新输入。");
        return false;
    }
    if (userId)   *userId   = row.at(0).toString();
    if (fullName) *fullName = row.at(1).toString();
    return true;
}

bool DatabaseManager::registerUser(const QString &username, const QString &password,
                                   const QString &fullName, QString *errorText)
{
    if (username.trimmed().isEmpty() || password.isEmpty() || fullName.trimmed().isEmpty()) {
        if (errorText) *errorText = QStringLiteral("用户名、密码和姓名都不能为空。");
        return false;
    }
    const QVariant cnt = queryScalar(
        QStringLiteral(R"(SELECT COUNT(*) FROM "User" WHERE "USERNAME" = ?)"),
        QVariantList{username.trimmed()});
    if (cnt.toInt() > 0) {
        if (errorText) *errorText = QStringLiteral("该用户名已被注册，请换一个。");
        return false;
    }
    const QString id = newId(QStringLiteral("U"));
    return execute(
        QStringLiteral(R"(INSERT INTO "User" ("ID","FULLNAME","USERNAME","PASSWORD") VALUES (?,?,?,?))"),
        QVariantList{id, fullName.trimmed(), username.trimmed(), password}, errorText);
}

bool DatabaseManager::patientIdExists(const QString &id)
{
    return queryScalar(QStringLiteral(R"(SELECT COUNT(*) FROM "Patient" WHERE "ID" = ?)"),
                       QVariantList{id}).toInt() > 0;
}

// 唯一性校验：excludeId 为空（新增场景）时不能拼接 "ID" <> ? ，
// 因为 SQL 中任何值与 NULL 比较结果都是 UNKNOWN，会让校验恒为「不重复」。
// 因此按是否传入排除 ID 分成两条 SQL，保证新增与修改两种场景都真正生效。
bool DatabaseManager::patientIdCardExists(const QString &idCard, const QString &excludeId)
{
    if (idCard.trimmed().isEmpty())
        return false;
    if (excludeId.isEmpty())
        return queryScalar(
                   QStringLiteral(R"(SELECT COUNT(*) FROM "Patient" WHERE "ID_CARD" = ?)"),
                   QVariantList{idCard.trimmed()}).toInt() > 0;
    return queryScalar(
               QStringLiteral(R"(SELECT COUNT(*) FROM "Patient" WHERE "ID_CARD" = ? AND "ID" <> ?)"),
               QVariantList{idCard.trimmed(), excludeId}).toInt() > 0;
}

bool DatabaseManager::departmentNameExists(const QString &name, const QString &excludeId)
{
    if (excludeId.isEmpty())
        return queryScalar(
                   QStringLiteral(R"(SELECT COUNT(*) FROM "Department" WHERE "NAME" = ?)"),
                   QVariantList{name.trimmed()}).toInt() > 0;
    return queryScalar(
               QStringLiteral(R"(SELECT COUNT(*) FROM "Department" WHERE "NAME" = ? AND "ID" <> ?)"),
               QVariantList{name.trimmed(), excludeId}).toInt() > 0;
}

bool DatabaseManager::doctorEmployeeNoExists(const QString &empNo, const QString &excludeId)
{
    if (excludeId.isEmpty())
        return queryScalar(
                   QStringLiteral(R"(SELECT COUNT(*) FROM "Doctor" WHERE "EMPLOYEENO" = ?)"),
                   QVariantList{empNo.trimmed()}).toInt() > 0;
    return queryScalar(
               QStringLiteral(R"(SELECT COUNT(*) FROM "Doctor" WHERE "EMPLOYEENO" = ? AND "ID" <> ?)"),
               QVariantList{empNo.trimmed(), excludeId}).toInt() > 0;
}

void DatabaseManager::logEvent(const QString &userId, const QString &event)
{
    QString err;
    if (!execute(
            QStringLiteral(R"(INSERT INTO "History" ("ID","USER_ID","EVENT","TIMESTAMP") VALUES (?,?,?,?))"),
            QVariantList{newId(QStringLiteral("H")), userId, event, nowStamp()}, &err)) {
        qWarning().noquote() << QStringLiteral("写入操作记录未完成：") << err;
    }
}

QString DatabaseManager::nowStamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
}

QString DatabaseManager::newId(const QString &prefix)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMddHHmmsszzz"));
    const quint32 r = QRandomGenerator::global()->bounded(1000u);
    return prefix + ts + QString::number(r).rightJustified(3, QLatin1Char('0'));
}
