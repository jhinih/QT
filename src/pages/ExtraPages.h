// =============================================================
// ExtraPages.h —— 三个选做功能页面（放在同一对文件里便于查阅）
//   DepartmentPage : 科室信息管理（QSqlTableModel 增删改）
//   DoctorPage     : 医生信息管理（外键 DEPARTMENT_ID 校验）
//   HistoryPage    : 用户操作记录查询（QSqlQueryModel + QSqlQuery 通用查询）
// =============================================================
#pragma once

#include <QWidget>

class QTableView;
class QLineEdit;
class QLabel;
class QSqlTableModel;
class QSqlQueryModel;

// ---------------- 科室管理 ----------------
class DepartmentPage : public QWidget
{
    Q_OBJECT
public:
    explicit DepartmentPage(QWidget *parent = nullptr);
    void setUserId(const QString &id) { m_userId = id; }
    void refreshView();

private slots:
    void onAdd();
    void onDelete();
    void onSave();
    void onRefresh();

private:
    void commit();
    int  selectedRow() const;
    void setStatus(const QString &text);

    QSqlTableModel *m_model  = nullptr;
    QTableView     *m_view   = nullptr;
    QLabel         *m_status = nullptr;
    QString         m_userId;
};

// ---------------- 医生管理 ----------------
class DoctorPage : public QWidget
{
    Q_OBJECT
public:
    explicit DoctorPage(QWidget *parent = nullptr);
    void setUserId(const QString &id) { m_userId = id; }
    void refreshView();

private slots:
    void onAdd();
    void onDelete();
    void onSave();
    void onRefresh();

private:
    void commit();
    int  selectedRow() const;
    void setStatus(const QString &text);

    QSqlTableModel *m_model  = nullptr;
    QTableView     *m_view   = nullptr;
    QLabel         *m_status = nullptr;
    QString         m_userId;
};

// ---------------- 操作记录查询 ----------------
class HistoryPage : public QWidget
{
    Q_OBJECT
public:
    explicit HistoryPage(QWidget *parent = nullptr);
    void refreshView() { onQuery(); }

private slots:
    void onQuery();

private:
    QSqlQueryModel *m_model    = nullptr;
    QTableView     *m_view     = nullptr;
    QLineEdit      *m_keyword  = nullptr;
    QLabel         *m_status   = nullptr;
};
