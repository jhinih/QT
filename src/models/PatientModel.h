// =============================================================
// PatientModel.h —— 患者数据 Model（QSqlTableModel 子类）
// 职责：把 Patient 表映射成可供 QTableView / QDataWidgetMapper 使用的数据模型，
//       界面不直接写 SQL；对应实验目标「View/Model 编程框架、TableView 使用」。
// =============================================================
#pragma once

#include <QSqlTableModel>
#include <QString>

class PatientModel : public QSqlTableModel
{
    Q_OBJECT
public:
    // 与 Patient 表物理列顺序一一对应
    enum Column {
        ColId = 0,        // ID
        ColIdCard,        // ID_CARD
        ColName,          // NAME
        ColSex,           // SEX (0-女 1-男)
        ColDob,           // DOB
        ColHeight,        // HEIGHT
        ColWeight,        // WEIGHT
        ColMobile,        // MOBILEPHONE
        ColAge,           // AGE
        ColCreated,       // CREATEDTIMESTAMP
        ColCount
    };

    explicit PatientModel(QObject *parent = nullptr);

    // 按关键字在 编号/姓名/身份证/手机号 四列上做模糊查询
    void applyFilter(const QString &keyword);
    void clearFilter();

    // 提交手动编辑并重新 select()，保证 TableView 与数据库一致
    bool submitAndRefresh(QString *errorText = nullptr);
    void refresh();

    // 新增/修改时由界面调用，自动补齐年龄与创建时间
    static int ageFromDob(const QString &dob);
};
