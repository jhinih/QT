#include "ItemDelegates.h"

#include <QComboBox>
#include <QDateEdit>
#include <QAbstractItemModel>
#include <QDate>
#include <QLocale>

// ---------------- SexDelegate ----------------

SexDelegate::SexDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *SexDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                   const QModelIndex &) const
{
    auto *combo = new QComboBox(parent);
    combo->addItem(QStringLiteral("女"));   // index 0 -> 数据库 0
    combo->addItem(QStringLiteral("男"));   // index 1 -> 数据库 1
    return combo;
}

void SexDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo) return;
    const int v = index.model()->data(index, Qt::EditRole).toInt();
    combo->setCurrentIndex(v == 1 ? 1 : 0);
}

void SexDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                               const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo) return;
    model->setData(index, combo->currentIndex(), Qt::EditRole);
}

void SexDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                       const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}

QString SexDelegate::displayText(const QVariant &value, const QLocale &) const
{
    return value.toInt() == 1 ? QStringLiteral("男") : QStringLiteral("女");
}

// ---------------- DobDelegate ----------------

DobDelegate::DobDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *DobDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                   const QModelIndex &) const
{
    auto *edit = new QDateEdit(parent);
    edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    edit->setCalendarPopup(true);
    edit->setDateRange(QDate(1900, 1, 1), QDate::currentDate());
    return edit;
}

void DobDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *edit = qobject_cast<QDateEdit *>(editor);
    if (!edit) return;
    const QDate d = QDate::fromString(
        index.model()->data(index, Qt::EditRole).toString(), QStringLiteral("yyyy-MM-dd"));
    edit->setDate(d.isValid() ? d : QDate::currentDate());
}

void DobDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                               const QModelIndex &index) const
{
    auto *edit = qobject_cast<QDateEdit *>(editor);
    if (!edit) return;
    model->setData(index, edit->date().toString(QStringLiteral("yyyy-MM-dd")), Qt::EditRole);
}

void DobDelegate::updateEditorGeometry(QWidget *widget, const QStyleOptionViewItem &option,
                                       const QModelIndex &) const
{
    widget->setGeometry(option.rect);
}
