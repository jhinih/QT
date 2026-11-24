#include "PatientEditPage.h"
#include "PatientModel.h"
#include "DatabaseManager.h"

#include <QByteArray>
#include <QComboBox>
#include <QDataWidgetMapper>
#include <QDate>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QVBoxLayout>

PatientEditPage::PatientEditPage(QWidget *parent)
    : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->addStretch(1);

    m_mode = new QLabel(QStringLiteral("编辑患者信息"), this);
    m_mode->setObjectName(QStringLiteral("pageTitle"));
    m_mode->setAlignment(Qt::AlignCenter);
    root->addWidget(m_mode);
    root->addSpacing(20);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("card"));
    card->setMaximumWidth(600);
    auto *form = new QFormLayout(card);
    form->setContentsMargins(30, 26, 30, 26);
    form->setSpacing(14);

    m_id     = new QLineEdit(card);
    m_name   = new QLineEdit(card);
    m_idCard = new QLineEdit(card);
    m_mobile = new QLineEdit(card);

    m_sex = new QComboBox(card);
    m_sex->addItem(QStringLiteral("女"));   // index 0 -> 0
    m_sex->addItem(QStringLiteral("男"));   // index 1 -> 1

    m_dob = new QDateEdit(card);
    m_dob->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_dob->setCalendarPopup(true);
    m_dob->setDateRange(QDate(1900, 1, 1), QDate::currentDate());

    m_height = new QDoubleSpinBox(card);
    m_height->setRange(0.0, 300.0);
    m_height->setDecimals(1);
    m_height->setSuffix(QStringLiteral(" cm"));
    m_weight = new QDoubleSpinBox(card);
    m_weight->setRange(0.0, 500.0);
    m_weight->setDecimals(1);
    m_weight->setSuffix(QStringLiteral(" kg"));

    m_id->setPlaceholderText(QStringLiteral("新增时自动生成，可手工修改"));
    m_name->setPlaceholderText(QStringLiteral("必填"));
    m_idCard->setPlaceholderText(QStringLiteral("必填，18 位身份证号"));
    m_mobile->setPlaceholderText(QStringLiteral("必填，11 位手机号"));

    form->addRow(QStringLiteral("ID："),       m_id);
    form->addRow(QStringLiteral("姓名："),     m_name);
    form->addRow(QStringLiteral("身份证："),   m_idCard);
    form->addRow(QStringLiteral("性别："),     m_sex);
    form->addRow(QStringLiteral("出生日期："), m_dob);
    form->addRow(QStringLiteral("身高："),     m_height);
    form->addRow(QStringLiteral("体重："),     m_weight);
    form->addRow(QStringLiteral("手机号："),   m_mobile);

    auto *save   = new QPushButton(QStringLiteral("保　存"), card);
    save->setObjectName(QStringLiteral("primaryBtn"));
    auto *cancel = new QPushButton(QStringLiteral("取　消"), card);
    auto *btnRow = new QHBoxLayout;
    btnRow->addStretch(1);
    btnRow->addWidget(save);
    btnRow->addWidget(cancel);
    form->addRow(QString(), btnRow);

    auto *wrap = new QHBoxLayout;
    wrap->addStretch(1);
    wrap->addWidget(card, 3);
    wrap->addStretch(1);
    root->addLayout(wrap);
    root->addStretch(2);

    connect(save,   &QPushButton::clicked, this, &PatientEditPage::onSave);
    connect(cancel, &QPushButton::clicked, this, &PatientEditPage::onCancel);
}

void PatientEditPage::setModel(PatientModel *model)
{
    m_model = model;
    if (!m_model) return;

    m_mapper = new QDataWidgetMapper(this);
    m_mapper->setSubmitPolicy(QDataWidgetMapper::ManualSubmit);
    m_mapper->setModel(m_model);
    m_mapper->addMapping(m_id,     PatientModel::ColId);
    m_mapper->addMapping(m_name,   PatientModel::ColName);
    m_mapper->addMapping(m_idCard, PatientModel::ColIdCard);
    m_mapper->addMapping(m_sex,    PatientModel::ColSex, QByteArrayLiteral("currentIndex"));
    m_mapper->addMapping(m_height, PatientModel::ColHeight, QByteArrayLiteral("value"));
    m_mapper->addMapping(m_weight, PatientModel::ColWeight, QByteArrayLiteral("value"));
    m_mapper->addMapping(m_mobile, PatientModel::ColMobile);
    // 出生日期是 TEXT 列，QDateEdit 的 QDate 不做隐式转换，改由 onSave/prepare* 手动读写
}

void PatientEditPage::prepareAdd()
{
    if (!m_model || !m_mapper) return;
    m_model->revertAll();
    if (!m_model->filter().isEmpty())
        m_model->clearFilter();      // 新增时回到全表，保证 insertRow 位置与提交后可见
    m_isAdd  = true;
    m_editRow = -1;

    const int row = m_model->rowCount();
    if (!m_model->insertRow(row)) {
        QMessageBox::warning(this, QStringLiteral("无法新增"),
                             QStringLiteral("模型插入新行未完成，请返回列表刷新后重试。"));
        return;
    }
    m_mapper->setCurrentIndex(row);

    m_id->setText(DatabaseManager::instance().newId(QStringLiteral("P")));
    m_id->setReadOnly(false);
    m_name->clear();
    m_idCard->clear();
    m_mobile->clear();
    m_sex->setCurrentIndex(1);
    m_dob->setDate(QDate(1990, 1, 1));
    m_height->setValue(170.0);
    m_weight->setValue(60.0);
    m_mode->setText(QStringLiteral("新增患者信息"));
}

void PatientEditPage::prepareEdit(int row)
{
    if (!m_model || !m_mapper || row < 0 || row >= m_model->rowCount()) return;
    m_isAdd   = false;
    m_editRow = row;
    m_mapper->setCurrentIndex(row);

    const QString dob = m_model->data(m_model->index(row, PatientModel::ColDob)).toString();
    const QDate d = QDate::fromString(dob, QStringLiteral("yyyy-MM-dd"));
    m_dob->setDate(d.isValid() ? d : QDate(1990, 1, 1));
    m_id->setReadOnly(true);          // 主键不参与修改
    m_mode->setText(QStringLiteral("修改患者信息"));
}

void PatientEditPage::onSave()
{
    if (!m_model || !m_mapper) return;

    const QString id     = m_id->text().trimmed();
    const QString name   = m_name->text().trimmed();
    const QString idCard = m_idCard->text().trimmed();
    const QString mobile = m_mobile->text().trimmed();

    // ---- 1. 必要字段检查（数据完整性）----
    if (id.isEmpty() || name.isEmpty() || idCard.isEmpty() || mobile.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("信息不完整"),
                             QStringLiteral("编号、姓名、身份证号、手机号均为必填项，请补全后再保存。"));
        return;
    }
    if (!QRegularExpression(QStringLiteral("^\\d{17}[\\dXx]$")).match(idCard).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("格式不正确"),
                             QStringLiteral("身份证号应为 18 位（最后一位可以是 X）。"));
        return;
    }
    if (!QRegularExpression(QStringLiteral("^1\\d{10}$")).match(mobile).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("格式不正确"),
                             QStringLiteral("手机号应为 11 位数字，且以 1 开头。"));
        return;
    }

    // ---- 2. 唯一性检查（走 QSqlQuery 通用查询，避免主键/唯一约束报错）----
    if (m_isAdd && DatabaseManager::instance().patientIdExists(id)) {
        QMessageBox::warning(this, QStringLiteral("编号重复"),
                             QStringLiteral("患者编号 %1 已存在，请更换。").arg(id));
        return;
    }
    if (DatabaseManager::instance().patientIdCardExists(idCard, id)) {
        QMessageBox::warning(this, QStringLiteral("身份证重复"),
                             QStringLiteral("该身份证号已被其他患者使用。"));
        return;
    }

    // ---- 3. 把表单写回 Model ----
    if (!m_mapper->submit()) {
        QMessageBox::warning(this, QStringLiteral("保存未完成"),
                             QStringLiteral("表单数据写入模型未完成，请检查输入。"));
        return;
    }
    const int row = m_isAdd ? m_model->rowCount() - 1 : m_editRow;
    const QString dobStr = m_dob->date().toString(QStringLiteral("yyyy-MM-dd"));
    m_model->setData(m_model->index(row, PatientModel::ColDob), dobStr);
    m_model->setData(m_model->index(row, PatientModel::ColAge),
                     PatientModel::ageFromDob(dobStr));
    if (m_isAdd) {
        m_model->setData(m_model->index(row, PatientModel::ColCreated),
                         DatabaseManager::nowStamp());
    }

    // ---- 4. 提交到数据库并刷新（保证界面与数据库一致）----
    QString err;
    if (!m_model->submitAndRefresh(&err)) {
        QMessageBox::warning(this, QStringLiteral("保存未完成"), err);
        m_model->revertAll();
        return;
    }
    // 若当前处于查找过滤状态，恢复全表后再定位行，确保新增记录一定可见
    if (!m_model->filter().isEmpty())
        m_model->clearFilter();

    DatabaseManager::instance().logEvent(m_userId,
        m_isAdd ? QStringLiteral("新增患者 %1 %2").arg(id).arg(name)
                : QStringLiteral("修改患者 %1 %2").arg(id).arg(name));

    int savedRow = -1;
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->data(m_model->index(i, PatientModel::ColId)).toString() == id) {
            savedRow = i;
            break;
        }
    }
    emit saved(savedRow);
}

void PatientEditPage::onCancel()
{
    if (m_model)
        m_model->revertAll();     // 丢弃新增行或未提交的修改
    emit cancelled();
}
