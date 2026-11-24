#include "PatientPage.h"
#include "PatientModel.h"
#include "ItemDelegates.h"
#include "DatabaseManager.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAction>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>

PatientPage::PatientPage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(10);

    // ---- 代码化定制工具栏：把 QLineEdit 直接 addWidget 进 QToolBar ----
    m_toolBar = new QToolBar(this);
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(QStringLiteral("输入 编号 / 姓名 / 身份证 / 手机号"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedWidth(280);
    m_toolBar->addWidget(m_search);

    auto addButton = [this](const QString &text, void (PatientPage::*slot)()) {
        QAction *act = m_toolBar->addAction(text);
        connect(act, &QAction::triggered, this, slot);
    };
    addButton(QStringLiteral("查找"),           &PatientPage::onFind);
    m_toolBar->addSeparator();
    addButton(QStringLiteral("添加"),           &PatientPage::onAdd);
    addButton(QStringLiteral("删除"),           &PatientPage::onDelete);
    addButton(QStringLiteral("修改"),           &PatientPage::onEdit);
    addButton(QStringLiteral("保存表格修改"),   &PatientPage::onSaveEdits);
    addButton(QStringLiteral("刷新"),           &PatientPage::onRefresh);
    root->addWidget(m_toolBar);

    m_view = new QTableView(this);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    // 单击已选中的单元格 / 按 F2 触发单元格编辑（自定义代理在此生效），双击行进入编辑页
    m_view->setEditTriggers(QAbstractItemView::SelectedClicked | QAbstractItemView::AnyKeyPressed);
    m_view->setAlternatingRowColors(true);
    m_view->verticalHeader()->setVisible(false);
    m_view->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_view->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(m_view, 1);

    auto *hint = new QLabel(
        QStringLiteral("提示：单击已选中的单元格可直接编辑「性别 / 出生日期」，改完点【保存表格修改】；双击一行进入完整编辑页。"),
        this);
    hint->setObjectName(QStringLiteral("hintLabel"));
    root->addWidget(hint);

    m_status = new QLabel(QStringLiteral("就绪"), this);
    m_status->setObjectName(QStringLiteral("statusLabel"));
    root->addWidget(m_status);

    connect(m_search, &QLineEdit::returnPressed, this, &PatientPage::onFind);
    connect(m_view, &QAbstractItemView::doubleClicked,
            this, &PatientPage::onRowDoubleClicked);
}

void PatientPage::setModel(PatientModel *model)
{
    m_model = model;
    if (!m_model) {
        m_view->setModel(nullptr);
        return;
    }
    m_view->setModel(m_model);
    // 自定义代理：性别列用下拉框，出生日期列用日历控件
    m_view->setItemDelegateForColumn(PatientModel::ColSex, new SexDelegate(m_view));
    m_view->setItemDelegateForColumn(PatientModel::ColDob, new DobDelegate(m_view));

    connect(m_model, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex &, const QModelIndex &, const QList<int> &) {
                m_pendingEdits = true;
                setStatus(QStringLiteral("表格内容已修改，请点击【保存表格修改】提交到数据库"), true);
            });
    setStatus(QStringLiteral("已加载患者列表，共 %1 条记录").arg(m_model->rowCount()));
}

void PatientPage::setStatus(const QString &text, bool warn)
{
    m_status->setStyleSheet(warn ? QStringLiteral("color:#c0392b;")
                                 : QStringLiteral("color:#1e6f45;"));
    m_status->setText(text);
}

int PatientPage::selectedRow() const
{
    const QModelIndex idx = m_view->currentIndex();
    return idx.isValid() ? idx.row() : -1;
}

void PatientPage::commitPending()
{
    if (!m_model || !m_pendingEdits)
        return;
    QString err;
    QSignalBlocker blocker(m_model);   // 防止 submitAll/select 再次触发 dataChanged
    if (m_model->submitAndRefresh(&err)) {
        m_pendingEdits = false;
        setStatus(QStringLiteral("表格修改已保存到数据库，视图已刷新"));
    } else {
        m_pendingEdits = false;
        QMessageBox::warning(this, QStringLiteral("保存未完成"), err);
        setStatus(QStringLiteral("提交未完成，已回滚到数据库当前内容"), true);
    }
}

void PatientPage::refreshView(int selectRow)
{
    if (!m_model)
        return;
    m_search->clear();
    m_model->clearFilter();
    m_pendingEdits = false;
    if (selectRow >= 0 && selectRow < m_model->rowCount()) {
        m_view->selectRow(selectRow);
        m_view->scrollTo(m_model->index(selectRow, 0));
    }
    setStatus(QStringLiteral("列表已刷新，共 %1 条记录").arg(m_model->rowCount()));
}

void PatientPage::onFind()
{
    if (!m_model) return;
    commitPending();
    m_model->applyFilter(m_search->text());
    const int n = m_model->rowCount();
    if (n == 0) {
        setStatus(QStringLiteral("未查询到匹配记录，请调整关键字；清空关键字可显示全部"), true);
    } else if (m_search->text().trimmed().isEmpty()) {
        setStatus(QStringLiteral("已显示全部记录，共 %1 条").arg(n));
    } else {
        setStatus(QStringLiteral("查询完成，共 %1 条记录").arg(n));
    }
}

void PatientPage::onAdd()
{
    if (!m_model) return;
    commitPending();
    emit addRequested();
}

void PatientPage::onDelete()
{
    if (!m_model) return;
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中要删除的一行。"));
        return;
    }
    const QString id   = m_model->data(m_model->index(row, PatientModel::ColId)).toString();
    const QString name = m_model->data(m_model->index(row, PatientModel::ColName)).toString();

    const QMessageBox::StandardButton ret = QMessageBox::question(
        this, QStringLiteral("删除确认"),
        QStringLiteral("确定删除患者【%1  %2】吗？\n删除后将同步更新数据库，操作不可撤销。")
            .arg(id).arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) {
        setStatus(QStringLiteral("已取消删除，数据未改变"));
        return;
    }

    commitPending();
    if (!m_model->removeRow(row)) {
        QMessageBox::warning(this, QStringLiteral("删除未完成"),
                             QStringLiteral("无法删除该行，请刷新后重试。"));
        return;
    }
    QString err;
    if (!m_model->submitAndRefresh(&err)) {
        QMessageBox::warning(this, QStringLiteral("删除未完成"), err);
        m_model->revertAll();
        return;
    }
    DatabaseManager::instance().logEvent(m_userId,
        QStringLiteral("删除患者 %1 %2").arg(id).arg(name));
    setStatus(QStringLiteral("已删除患者 %1，列表已刷新，共 %2 条记录")
                  .arg(id).arg(m_model->rowCount()));
}

void PatientPage::onEdit()
{
    if (!m_model) return;
    const int row = selectedRow();
    if (row < 0) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先在表格中选中要修改的一行。"));
        return;
    }
    const QString id = m_model->data(m_model->index(row, PatientModel::ColId)).toString();
    commitPending();
    // 提交后可能重新排序，按主键重新定位行号
    int target = row;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->data(m_model->index(i, PatientModel::ColId)).toString() == id) {
            target = i;
            break;
        }
    }
    emit editRequested(target);
}

void PatientPage::onSaveEdits()
{
    if (!m_pendingEdits) {
        setStatus(QStringLiteral("当前没有待提交的表格修改"));
        return;
    }
    commitPending();
}

void PatientPage::onRefresh()
{
    if (!m_model) return;
    commitPending();
    m_model->refresh();
    m_pendingEdits = false;
    setStatus(QStringLiteral("已从数据库重新载入，共 %1 条记录").arg(m_model->rowCount()));
}

void PatientPage::onRowDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid()) return;
    commitPending();
    emit editRequested(index.row());
}
