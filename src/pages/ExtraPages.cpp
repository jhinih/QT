#include "ExtraPages.h"
#include "DatabaseManager.h"

#include <QAbstractItemView>
#include <QAction>
#include <QComboBox>
#include <QModelIndex>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlTableModel>
#include <QStringList>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>
#include <utility>

namespace {

struct Field {
    QString     label;
    QString     def;
    QStringList options;   // 非空时用下拉框
};

// 通用「新增记录」输入对话框：按字段清单生成 QLineEdit / QComboBox
class RecordInputDialog : public QDialog
{
public:
    RecordInputDialog(const QString &title, const QList<Field> &fields,
                      QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(title);
        setMinimumWidth(360);
        auto *form = new QFormLayout(this);
        form->setSpacing(12);
        for (const Field &f : fields) {
            if (f.options.isEmpty()) {
                auto *e = new QLineEdit(this);
                e->setText(f.def);
                form->addRow(f.label, e);
                m_editors.append(e);
            } else {
                auto *c = new QComboBox(this);
                c->addItems(f.options);
                if (!f.def.isEmpty())
                    c->setCurrentText(f.def);
                form->addRow(f.label, c);
                m_editors.append(c);
            }
        }
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        form->addRow(bb);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    QStringList values() const
    {
        QStringList out;
        for (QWidget *w : m_editors) {
            if (auto *e = qobject_cast<QLineEdit *>(w))
                out << e->text().trimmed();
            else if (auto *c = qobject_cast<QComboBox *>(w))
                out << c->currentText().trimmed();
            else
                out << QString();
        }
        return out;
    }

private:
    QList<QWidget *> m_editors;
};

struct ManageUi {
    QToolBar  *bar    = nullptr;
    QTableView *view  = nullptr;
    QLabel    *status = nullptr;
};

ManageUi createManageUi(QWidget *page)
{
    auto *root = new QVBoxLayout(page);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(10);

    auto *bar = new QToolBar(page);
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    root->addWidget(bar);

    auto *view = new QTableView(page);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::SelectedClicked);
    view->setAlternatingRowColors(true);
    view->verticalHeader()->setVisible(false);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    root->addWidget(view, 1);

    auto *status = new QLabel(page);
    status->setObjectName(QStringLiteral("statusLabel"));
    root->addWidget(status);
    return {bar, view, status};
}

int currentRow(const QTableView *view)
{
    const QModelIndex idx = view->currentIndex();
    return idx.isValid() ? idx.row() : -1;
}

} // namespace

// ==================== DepartmentPage ====================

DepartmentPage::DepartmentPage(QWidget *parent)
    : QWidget(parent)
{
    const ManageUi ui = createManageUi(this);
    m_view = ui.view;
    m_status = ui.status;

    auto addButton = [this, ui](const QString &text, void (DepartmentPage::*slot)()) {
        QAction *act = ui.bar->addAction(text);
        connect(act, &QAction::triggered, this, slot);
    };
    addButton(QStringLiteral("添加科室"), &DepartmentPage::onAdd);
    addButton(QStringLiteral("删除科室"), &DepartmentPage::onDelete);
    addButton(QStringLiteral("保存修改"), &DepartmentPage::onSave);
    addButton(QStringLiteral("刷新"),     &DepartmentPage::onRefresh);

    m_model = new QSqlTableModel(this, DatabaseManager::instance().database());
    m_model->setTable(QStringLiteral("Department"));
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("科室编号"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("科室名称"));
    m_model->select();
    m_view->setModel(m_model);
    setStatus(QStringLiteral("共 %1 个科室").arg(m_model->rowCount()));
}

void DepartmentPage::setStatus(const QString &text)
{
    m_status->setStyleSheet(QStringLiteral("color:#1e6f45;"));
    m_status->setText(text);
}

int DepartmentPage::selectedRow() const { return currentRow(m_view); }

void DepartmentPage::commit()
{
    if (!m_model->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("保存未完成"), m_model->lastError().text());
        m_model->revertAll();
        return;
    }
    m_model->select();
    setStatus(QStringLiteral("已保存到数据库并刷新，共 %1 个科室").arg(m_model->rowCount()));
}

void DepartmentPage::refreshView()
{
    if (!m_model) return;
    m_model->select();
    setStatus(QStringLiteral("已刷新，共 %1 个科室").arg(m_model->rowCount()));
}

void DepartmentPage::onAdd()
{
    const QList<Field> fields = {
        {QStringLiteral("科室编号："), DatabaseManager::newId(QStringLiteral("D")), {}},
        {QStringLiteral("科室名称："), QString(), {}}
    };
    RecordInputDialog dlg(QStringLiteral("新增科室"), fields, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList v = dlg.values();
    if (v.at(0).isEmpty() || v.at(1).isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("信息不完整"),
                             QStringLiteral("科室编号与名称均为必填项。"));
        return;
    }
    if (DatabaseManager::instance().queryScalar(
            QStringLiteral(R"(SELECT COUNT(*) FROM "Department" WHERE "ID" = ?)"),
            QVariantList{v.at(0)}).toInt() > 0) {
        QMessageBox::warning(this, QStringLiteral("编号重复"),
                             QStringLiteral("科室编号 %1 已存在。").arg(v.at(0)));
        return;
    }
    if (DatabaseManager::instance().departmentNameExists(v.at(1))) {
        QMessageBox::warning(this, QStringLiteral("名称重复"),
                             QStringLiteral("该科室名称已存在。"));
        return;
    }

    const int row = m_model->rowCount();
    m_model->insertRow(row);
    m_model->setData(m_model->index(row, 0), v.at(0));
    m_model->setData(m_model->index(row, 1), v.at(1));
    commit();
    DatabaseManager::instance().logEvent(m_userId,
        QStringLiteral("新增科室 %1 %2").arg(v.at(0)).arg(v.at(1)));
}

void DepartmentPage::onDelete()
{
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先选中要删除的科室。"));
        return;
    }
    const QString id   = m_model->data(m_model->index(row, 0)).toString();
    const QString name = m_model->data(m_model->index(row, 1)).toString();
    const int used = DatabaseManager::instance().queryScalar(
        QStringLiteral(R"(SELECT COUNT(*) FROM "Doctor" WHERE "DEPARTMENT_ID" = ?)"),
        QVariantList{id}).toInt();
    if (used > 0) {
        QMessageBox::warning(this, QStringLiteral("无法删除"),
                             QStringLiteral("该科室下还有 %1 名医生，请先调整医生所属科室。").arg(used));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("删除确认"),
                              QStringLiteral("确定删除科室【%1 %2】吗？").arg(id).arg(name),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        setStatus(QStringLiteral("已取消删除，数据未改变"));
        return;
    }
    m_model->removeRow(row);
    commit();
    DatabaseManager::instance().logEvent(m_userId,
        QStringLiteral("删除科室 %1 %2").arg(id).arg(name));
}

void DepartmentPage::onSave()    { commit(); }
void DepartmentPage::onRefresh() { refreshView(); }

// ==================== DoctorPage ====================

DoctorPage::DoctorPage(QWidget *parent)
    : QWidget(parent)
{
    const ManageUi ui = createManageUi(this);
    m_view = ui.view;
    m_status = ui.status;

    auto addButton = [this, ui](const QString &text, void (DoctorPage::*slot)()) {
        QAction *act = ui.bar->addAction(text);
        connect(act, &QAction::triggered, this, slot);
    };
    addButton(QStringLiteral("添加医生"), &DoctorPage::onAdd);
    addButton(QStringLiteral("删除医生"), &DoctorPage::onDelete);
    addButton(QStringLiteral("保存修改"), &DoctorPage::onSave);
    addButton(QStringLiteral("刷新"),     &DoctorPage::onRefresh);

    m_model = new QSqlTableModel(this, DatabaseManager::instance().database());
    m_model->setTable(QStringLiteral("Doctor"));
    m_model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("医生编号"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("工号"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("姓名"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("所属科室编号"));
    m_model->select();
    m_view->setModel(m_model);
    setStatus(QStringLiteral("共 %1 名医生").arg(m_model->rowCount()));
}

void DoctorPage::setStatus(const QString &text)
{
    m_status->setStyleSheet(QStringLiteral("color:#1e6f45;"));
    m_status->setText(text);
}

int DoctorPage::selectedRow() const { return currentRow(m_view); }

void DoctorPage::commit()
{
    if (!m_model->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("保存未完成"), m_model->lastError().text());
        m_model->revertAll();
        return;
    }
    m_model->select();
    setStatus(QStringLiteral("已保存到数据库并刷新，共 %1 名医生").arg(m_model->rowCount()));
}

void DoctorPage::refreshView()
{
    if (!m_model) return;
    m_model->select();
    setStatus(QStringLiteral("已刷新，共 %1 名医生").arg(m_model->rowCount()));
}

void DoctorPage::onAdd()
{
    // 科室下拉数据来自 QSqlQuery 通用查询，保证外键取值一定有效
    QStringList deptIds;
    const QList<QVariantList> depts = DatabaseManager::instance().queryRows(
        QStringLiteral(R"(SELECT "ID" FROM "Department" ORDER BY "ID")"));
    for (const QVariantList &r : depts)
        deptIds << r.at(0).toString();
    if (deptIds.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在【科室管理】中添加科室。"));
        return;
    }

    const QList<Field> fields = {
        {QStringLiteral("医生编号："), DatabaseManager::newId(QStringLiteral("DOC")), {}},
        {QStringLiteral("工号："),     QString(), {}},
        {QStringLiteral("姓名："),     QString(), {}},
        {QStringLiteral("所属科室："), deptIds.first(), deptIds}
    };
    RecordInputDialog dlg(QStringLiteral("新增医生"), fields, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const QStringList v = dlg.values();
    if (v.at(0).isEmpty() || v.at(1).isEmpty() || v.at(2).isEmpty() || v.at(3).isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("信息不完整"),
                             QStringLiteral("编号、工号、姓名、所属科室均为必填项。"));
        return;
    }
    if (DatabaseManager::instance().doctorEmployeeNoExists(v.at(1))) {
        QMessageBox::warning(this, QStringLiteral("工号重复"),
                             QStringLiteral("工号 %1 已被使用。").arg(v.at(1)));
        return;
    }
    if (DatabaseManager::instance().queryScalar(
            QStringLiteral(R"(SELECT COUNT(*) FROM "Department" WHERE "ID" = ?)"),
            QVariantList{v.at(3)}).toInt() == 0) {
        QMessageBox::warning(this, QStringLiteral("科室无效"),
                             QStringLiteral("所选科室不存在，请重新选择。"));
        return;
    }

    const int row = m_model->rowCount();
    m_model->insertRow(row);
    for (int c = 0; c < 4; ++c)
        m_model->setData(m_model->index(row, c), v.at(c));
    commit();
    DatabaseManager::instance().logEvent(m_userId,
        QStringLiteral("新增医生 %1 %2").arg(v.at(0)).arg(v.at(2)));
}

void DoctorPage::onDelete()
{
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先选中要删除的医生。"));
        return;
    }
    const QString id   = m_model->data(m_model->index(row, 0)).toString();
    const QString name = m_model->data(m_model->index(row, 2)).toString();
    if (QMessageBox::question(this, QStringLiteral("删除确认"),
                              QStringLiteral("确定删除医生【%1 %2】吗？").arg(id).arg(name),
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        setStatus(QStringLiteral("已取消删除，数据未改变"));
        return;
    }
    m_model->removeRow(row);
    commit();
    DatabaseManager::instance().logEvent(m_userId,
        QStringLiteral("删除医生 %1 %2").arg(id).arg(name));
}

void DoctorPage::onSave()    { commit(); }
void DoctorPage::onRefresh() { refreshView(); }

// ==================== HistoryPage ====================

HistoryPage::HistoryPage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(10);

    auto *bar = new QToolBar(this);
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_keyword = new QLineEdit(this);
    m_keyword->setPlaceholderText(QStringLiteral("按 操作人 / 事件关键字 / 用户ID 查询"));
    m_keyword->setClearButtonEnabled(true);
    m_keyword->setFixedWidth(300);
    bar->addWidget(m_keyword);
    QAction *queryAct = bar->addAction(QStringLiteral("查询"));
    QAction *refreshAct = bar->addAction(QStringLiteral("刷新"));
    connect(queryAct,   &QAction::triggered, this, &HistoryPage::onQuery);
    connect(refreshAct, &QAction::triggered, this, &HistoryPage::onQuery);
    connect(m_keyword,  &QLineEdit::returnPressed, this, &HistoryPage::onQuery);
    root->addWidget(bar);

    m_view = new QTableView(this);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setAlternatingRowColors(true);
    m_view->verticalHeader()->setVisible(false);
    m_model = new QSqlQueryModel(this);
    m_view->setModel(m_model);
    root->addWidget(m_view, 1);

    auto *hint = new QLabel(
        QStringLiteral("本页用 QSqlQuery 动态拼装 SQL + bindValue 绑定参数，结果交给 QSqlQueryModel 显示。"),
        this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    root->addWidget(hint);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    root->addWidget(m_status);

    onQuery();
}

void HistoryPage::onQuery()
{
    // QSqlQuery 通用查询：按关键字动态追加 WHERE 条件，参数用 ? 绑定防止注入
    QString sql = QStringLiteral(R"(SELECT h."ID", COALESCE(u."FULLNAME", '未注册用户'), h."EVENT", h."TIMESTAMP" FROM "History" h LEFT JOIN "User" u ON h."USER_ID" = u."ID" WHERE 1=1)");

    const QString kw = m_keyword->text().trimmed();
    QVariantList params;
    if (!kw.isEmpty()) {
        sql += QStringLiteral(
            R"( AND (h."EVENT" LIKE ? OR u."FULLNAME" LIKE ? OR h."USER_ID" LIKE ?))");
        const QString like = QStringLiteral("%%1%").arg(kw);
        params << like << like << like;
    }
    sql += QStringLiteral(R"( ORDER BY h."TIMESTAMP" DESC, h."ID" DESC)");

    QSqlQuery q(DatabaseManager::instance().database());
    if (!q.prepare(sql)) {
        m_status->setText(QStringLiteral("查询语句构造未完成：") + q.lastError().text());
        return;
    }
    for (const QVariant &v : params)
        q.addBindValue(v);
    if (!q.exec()) {
        m_status->setText(QStringLiteral("查询未完成：") + q.lastError().text());
        return;
    }
    m_model->setQuery(std::move(q));
    m_model->setHeaderData(0, Qt::Horizontal, QStringLiteral("记录编号"));
    m_model->setHeaderData(1, Qt::Horizontal, QStringLiteral("操作人"));
    m_model->setHeaderData(2, Qt::Horizontal, QStringLiteral("事件"));
    m_model->setHeaderData(3, Qt::Horizontal, QStringLiteral("时间"));
    m_view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_view->horizontalHeader()->setStretchLastSection(true);

    const int n = m_model->rowCount();
    m_status->setStyleSheet(n == 0 ? QStringLiteral("color:#c0392b;")
                                   : QStringLiteral("color:#1e6f45;"));
    if (n == 0) {
        m_status->setText(QStringLiteral("未查询到匹配记录，请调整关键字"));
    } else if (kw.isEmpty()) {
        m_status->setText(QStringLiteral("共 %1 条操作记录").arg(n));
    } else {
        m_status->setText(QStringLiteral("关键字「%1」查询完成，共 %2 条记录").arg(kw).arg(n));
    }
}
