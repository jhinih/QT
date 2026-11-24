// =============================================================
// PatientEditPage.h —— 患者信息编辑页（QStackedWidget 第 3 页）
// 用 QDataWidgetMapper 把表单控件与 PatientModel 的列做双向绑定，
// 是 View/Model 框架在「表单」场景下的典型用法；保存时统一提交并刷新。
// =============================================================
#pragma once

#include <QWidget>

class QLineEdit;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLabel;
class QDataWidgetMapper;
class PatientModel;

class PatientEditPage : public QWidget
{
    Q_OBJECT
public:
    explicit PatientEditPage(QWidget *parent = nullptr);

    void setModel(PatientModel *model);
    void setUserId(const QString &id) { m_userId = id; }
    void prepareAdd();
    void prepareEdit(int row);

signals:
    void saved(int row);      // row 为保存后该记录在全表中的行号，-1 表示未定位到
    void cancelled();

private slots:
    void onSave();
    void onCancel();

private:
    PatientModel      *m_model  = nullptr;
    QDataWidgetMapper *m_mapper = nullptr;
    QLineEdit         *m_id     = nullptr;
    QLineEdit         *m_name   = nullptr;
    QLineEdit         *m_idCard = nullptr;
    QComboBox         *m_sex    = nullptr;
    QDateEdit         *m_dob    = nullptr;
    QDoubleSpinBox    *m_height = nullptr;
    QDoubleSpinBox    *m_weight = nullptr;
    QLineEdit         *m_mobile = nullptr;
    QLabel            *m_mode   = nullptr;
    QString            m_userId;
    bool               m_isAdd  = false;
    int                m_editRow = -1;
};
