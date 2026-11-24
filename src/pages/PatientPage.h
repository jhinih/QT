// =============================================================
// PatientPage.h —— 患者管理页（QStackedWidget 第 2 页）
// 核心页面：代码化定制工具栏 + QTableView + 自定义 Delegate + 增删改查。
// 页面只发信号、不直接切页，页面切换统一由 MainWindow 负责。
// =============================================================
#pragma once

#include <QWidget>
#include <QModelIndex>

class QTableView;
class QLineEdit;
class QLabel;
class QToolBar;
class PatientModel;

class PatientPage : public QWidget
{
    Q_OBJECT
public:
    explicit PatientPage(QWidget *parent = nullptr);

    void setModel(PatientModel *model);
    void setUserId(const QString &id) { m_userId = id; }
    // 切回本页时刷新；selectRow >= 0 时同时选中该行（用于新增/修改后定位）
    void refreshView(int selectRow = -1);

signals:
    void addRequested();
    void editRequested(int row);

private slots:
    void onFind();
    void onAdd();
    void onDelete();
    void onEdit();
    void onSaveEdits();     // 提交表格内的单元格编辑（自定义代理写入的数据）
    void onRefresh();
    void onRowDoubleClicked(const QModelIndex &index);

private:
    void commitPending();
    int  selectedRow() const;
    void setStatus(const QString &text, bool warn = false);

    PatientModel *m_model  = nullptr;
    QTableView   *m_view   = nullptr;
    QLineEdit    *m_search = nullptr;
    QLabel       *m_status = nullptr;
    QToolBar     *m_toolBar = nullptr;
    QString       m_userId;
    bool          m_pendingEdits = false;
};
