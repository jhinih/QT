// =============================================================
// ItemDelegates.h —— 自定义代理（Delegate）
// 实验目标「会使用自定义代理完成数据的编辑功能」：
//   SexDelegate 把 0/1 变成下拉框「女/男」；
//   DobDelegate 把日期字符串变成带日历弹窗的 QDateEdit。
// 代理只负责「单元格怎么显示、怎么编辑」，不接触数据库，属于 View 层。
// =============================================================
#pragma once

#include <QStyledItemDelegate>

// 性别列代理：数据库存 INTEGER(0/1)，界面显示中文并提供下拉选择
class SexDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit SexDelegate(QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
    QString displayText(const QVariant &value, const QLocale &locale) const override;
};

// 出生日期列代理：数据库存 TEXT(yyyy-MM-dd)，界面用日历控件编辑
class DobDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit DobDelegate(QObject *parent = nullptr);

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &option,
                          const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const override;
};
