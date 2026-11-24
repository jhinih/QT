#include "PatientModel.h"
#include "DatabaseManager.h"

#include <QSqlError>
#include <QDate>

PatientModel::PatientModel(QObject *parent)
    : QSqlTableModel(parent, DatabaseManager::instance().database())
{
    setTable(QStringLiteral("Patient"));
    setEditStrategy(QSqlTableModel::OnManualSubmit);   // 显式提交，便于统一刷新
    setSort(ColId, Qt::AscendingOrder);

    setHeaderData(ColId,      Qt::Horizontal, QStringLiteral("编号"));
    setHeaderData(ColIdCard,  Qt::Horizontal, QStringLiteral("身份证号"));
    setHeaderData(ColName,    Qt::Horizontal, QStringLiteral("姓名"));
    setHeaderData(ColSex,     Qt::Horizontal, QStringLiteral("性别"));
    setHeaderData(ColDob,     Qt::Horizontal, QStringLiteral("出生日期"));
    setHeaderData(ColHeight,  Qt::Horizontal, QStringLiteral("身高(cm)"));
    setHeaderData(ColWeight,  Qt::Horizontal, QStringLiteral("体重(kg)"));
    setHeaderData(ColMobile,  Qt::Horizontal, QStringLiteral("手机号"));
    setHeaderData(ColAge,     Qt::Horizontal, QStringLiteral("年龄"));
    setHeaderData(ColCreated, Qt::Horizontal, QStringLiteral("创建时间"));

    select();
}

void PatientModel::applyFilter(const QString &keyword)
{
    const QString kw = keyword.trimmed();
    if (kw.isEmpty()) {
        clearFilter();
        return;
    }
    // 单引号转义，避免破坏 SQL；条件用 ? 之外的字符串拼接，因此做转义处理
    QString safe = kw;
    safe.replace(QLatin1Char('\''), QStringLiteral("''"));

    setFilter(QStringLiteral("(\"ID\" LIKE '%%1%' OR \"NAME\" LIKE '%%1%' OR \"ID_CARD\" LIKE '%%1%' OR \"MOBILEPHONE\" LIKE '%%1%')").arg(safe));
    select();
}

void PatientModel::clearFilter()
{
    setFilter(QString());
    select();
}

bool PatientModel::submitAndRefresh(QString *errorText)
{
    if (!submitAll()) {
        if (errorText) *errorText = lastError().text();
        revertAll();
        return false;
    }
    if (!select()) {
        if (errorText) *errorText = lastError().text();
        return false;
    }
    return true;
}

void PatientModel::refresh()
{
    select();
}

int PatientModel::ageFromDob(const QString &dob)
{
    const QDate birth = QDate::fromString(dob, QStringLiteral("yyyy-MM-dd"));
    if (!birth.isValid())
        return 0;
    const QDate today = QDate::currentDate();
    int age = today.year() - birth.year();
    if (today.month() < birth.month() ||
        (today.month() == birth.month() && today.day() < birth.day()))
        --age;
    return age > 0 ? age : 0;
}
