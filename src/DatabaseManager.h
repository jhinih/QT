// =============================================================
// DatabaseManager.h —— 数据库访问层（单例，Meyers Singleton）
// 职责：只负责「数据」，不关心任何界面，供 MVC 中的 Model 层调用。
// 对应实验目标：Qt SQL 模块连接/查询、QSqlQuery 通用查询、AI 代码验证。
// =============================================================
#pragma once

#include <QString>
#include <QVariant>
#include <QList>
#include <QSqlDatabase>

class DatabaseManager
{
public:
    static DatabaseManager &instance();

    DatabaseManager(const DatabaseManager &) = delete;
    DatabaseManager &operator=(const DatabaseManager &) = delete;
    ~DatabaseManager() = default;   // 显式 public：函数内静态单例退出时析构可访问

    // 建立数据库连接。失败时通过 errorText 返回可直接展示给用户的中文提示。
    bool connectToDatabase(const QString &dbFilePath, QString *errorText = nullptr);
    void closeDatabase();
    bool isConnected() const { return m_connected; }
    // 返回连接对象，供 QSqlTableModel / QSqlQueryModel 绑定到 View
    QSqlDatabase database() const;

    // 建表 + 写入示例数据（CREATE TABLE IF NOT EXISTS，可重复执行）
    bool initSchema(QString *errorText = nullptr);

    // ---------- QSqlQuery 通用查询接口（参数用 ? 占位，bindValue 防注入）----------
    bool execute(const QString &sql,
                 const QVariantList &params = QVariantList(),
                 QString *errorText = nullptr);
    QList<QVariantList> queryRows(const QString &sql,
                                  const QVariantList &params = QVariantList(),
                                  QString *errorText = nullptr);
    QVariantList querySingleRow(const QString &sql,
                                const QVariantList &params = QVariantList(),
                                QString *errorText = nullptr);
    QVariant queryScalar(const QString &sql,
                         const QVariantList &params = QVariantList(),
                         QString *errorText = nullptr);

    // ---------- 业务封装：全部基于上面的通用查询 ----------
    bool checkLogin(const QString &username, const QString &password,
                    QString *userId, QString *fullName, QString *errorText);
    bool registerUser(const QString &username, const QString &password,
                      const QString &fullName, QString *errorText);
    bool patientIdExists(const QString &id);
    bool patientIdCardExists(const QString &idCard, const QString &excludeId = QString());
    bool departmentNameExists(const QString &name, const QString &excludeId = QString());
    bool doctorEmployeeNoExists(const QString &empNo, const QString &excludeId = QString());
    void logEvent(const QString &userId, const QString &event);

    static QString nowStamp();                 // yyyy-MM-dd HH:mm:ss
    static QString newId(const QString &prefix); // 前缀 + 时间戳 + 随机数

private:
    DatabaseManager() = default;

    bool m_connected = false;
};
