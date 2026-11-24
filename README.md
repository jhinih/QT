# 医院诊疗系统 · 用户信息管理（Qt 实验三）

对应课程：**Qt应用程序开发**（2026 年秋季）实验三「QtSQL数据库模块与View-Model结构的使用」

一个完整、可直接导入 Qt Creator 运行的 Qt 6 / C++ 项目。采用 **MVC / View-Model 分离**结构，
用 **Qt SQL（QSQLITE + QSqlQuery + QSqlTableModel + QSqlQueryModel）** 实现登录、患者信息增删改查、
科室 / 医生管理、操作记录查询，界面用 **QStackedWidget** 切换、**QToolBar** 代码化定制，
并用 **QStyledItemDelegate 自定义代理**实现表格内编辑。

- 开发者：**王鑫宇　学号：2024414300118**（已显示在主工具栏右侧）
- 默认登录账号：**admin / 123456**
- 环境：Qt **6.11.2**（本机实机编译验证：MinGW 13.1.0 64-bit + CMake 3.30.5 + Ninja），C++17；
  `find_package(Qt6 6.2)` 兼容 Qt 6.2 及以上版本（含 6.7.3）
- 交付状态：**已完成实机编译 + 实机运行验证**（构建 13/13 步骤通过、运行自检 21/21 项通过，见第六节）

---

## 一、3 步跑起来

1. 打开 **Qt Creator**（本机在 `D:\ap\qt\Tools\QtCreator\bin\qtcreator.exe`）→「文件 / 打开文件或项目」→ 选择本文件夹里的 `CMakeLists.txt`。
2. 选择 **Desktop Qt 6.11.2 MinGW 13.1.0 64-bit** 套件，点「配置项目」。
3. 点左下角绿色 ▶ 构建并运行。

> **不用 Qt Creator 也能运行**：`build/` 目录里已用 `windeployqt` 部署好 Qt 运行时 DLL、
> `sqldrivers/qsqlite.dll` 与 `platforms/qwindows.dll`，直接双击 `build/HospitalClinicSys.exe`
> 即可；也可以双击项目根目录的 **`run.bat`** 一键启动（推荐，窗口会一直留在桌面）。
> 默认登录账号：`admin` / `123456`。

程序首次启动会**自动**在可执行文件所在目录创建 `hospital.db`、建 5 张表并写入示例数据，
不需要安装 MySQL / Navicat，也不需要手工导数据。

> **界面截图已备好**：`screenshots/` 里有 7 张程序自己渲染的真实界面图（登录 / 欢迎 /
> 患者管理 / 患者编辑 / 科室 / 医生 / 操作记录），中文正常，可直接插进实验报告。
> 重新生成只需在 `build/` 下执行 `HospitalClinicSys.exe --capture`，会覆盖这 7 张 PNG，
> 且使用系统临时目录里的数据库副本，不改动 `hospital.db`。
> 已实机验证：默认 qwindows 平台启动后，可见窗口标题为「医院诊疗系统 · 用户信息管理」。

> 想在 Navicat 里做「设计数据库表」的截图：直接运行 `sql/hospital_navicat_all_in_one.sql`，
> 一次建好 `hospital_clinic` 库、5 张表和示例数据（MySQL 版 DDL 见 `sql/hospital_schema.sql`，
> SQLite 版见 `sql/hospital_sqlite.sql`）。若想在 Navicat 里查看**程序实际操作**的数据，
> 用「连接 → SQLite → 现有数据库文件」打开 `build/hospital.db`，详见第七节。

> 想演示「数据库连接失败提示」：把 `config.ini.example` 复制为 `config.ini` 放到 exe 同目录，
> 把 `path` 改成一个不存在的目录（如 `Z:/not_exist/hospital.db`），重启程序即可看到明确提示。

---

## 二、目录结构

```
HospitalClinicSys/
├── CMakeLists.txt                 Qt6 CMake 构建文件（源文件清单 + AUTOMOC）
├── run.bat                       一键启动绿色版（双击即可，窗口留在桌面）
├── config.ini.example            数据库路径配置示例（可选）
├── .gitignore
├── README.md                     本文件
├── 实验报告填写素材.md           可抄进实验报告的文字（简答版 + 步骤 + 测试 + 总结）
├── screenshots/                  7 张程序自渲染的真实界面图（--capture 生成，可直接放进报告）
├── sql/
│   ├── hospital_navicat_all_in_one.sql  Navicat 一键脚本（建库 + 5 张表 + 示例数据）
│   ├── hospital_schema.sql       MySQL/Navicat 建表 DDL（5 张表）
│   ├── hospital_sqlite.sql       SQLite 建表 DDL（与程序内嵌版本一致）
│   └── hospital_seed.sql         示例数据（用户/科室/医生/患者）
├── tools/
│   ├── verify_database.py        独立数据验证脚本，Python 标准库即可运行
│   └── self_test_output.txt      Qt 程序 --self-test 的实机运行输出存档（可直接截图）
└── src/
    ├── main.cpp                  程序入口：config.ini 决定数据库路径；--self-test / --capture 入口
    ├── SelfTest.h/.cpp           无界面运行自检（21 项，调用项目自身的类）
    ├── Capture.h/.cpp            --capture：Qt 自身渲染 7 个页面为 PNG（供报告截图）
    ├── MainWindow.h/.cpp         QStackedWidget 页面栈 + 代码化工具栏 + 全局样式
    ├── DatabaseManager.h/.cpp    单例数据库访问层（连接 / 建表 / QSqlQuery 通用查询）
    ├── models/
    │   ├── PatientModel.h/.cpp   QSqlTableModel 子类（表头、过滤、提交刷新）
    │   └── ItemDelegates.h/.cpp  SexDelegate + DobDelegate 自定义代理
    └── pages/
        ├── LoginPage.h/.cpp       登录 / 注册
        ├── WelcomePage.h/.cpp     四个功能入口
        ├── PatientPage.h/.cpp     患者列表：查找 / 添加 / 删除 / 修改 / 保存 / 刷新
        ├── PatientEditPage.h/.cpp QDataWidgetMapper 表单（新增 / 修改）
        └── ExtraPages.h/.cpp      科室管理 / 医生管理 / 操作记录（选做）
```

---

## 三、「文件 ↔ 新概念」对照表（写实验报告时直接引用）

| 实验要考察的概念 | 在哪个文件 | 具体体现 |
|---|---|---|
| View/Model 框架、数据与界面分离 | `src/models/PatientModel.h/.cpp`、`src/pages/PatientPage.cpp` | Model 只管数据，页面只发信号，界面不直接写 SQL |
| QStackedWidget 界面切换 | `src/MainWindow.h/.cpp` | `enum Page` + `goTo()` / `goBack()` + `m_navStack` 返回栈 |
| Qt SQL 数据库连接 | `src/DatabaseManager.cpp` | `QSqlDatabase::addDatabase("QSQLITE")` + `open()` + 失败中文提示 |
| QSqlQuery 通用查询 | `src/DatabaseManager.cpp`、`src/pages/ExtraPages.cpp` | `execute/queryRows/queryScalar` 用 `?` + `addBindValue`；操作记录页动态拼 WHERE |
| TableView 等视图组件 | `src/pages/PatientPage.cpp`、`ExtraPages.cpp` | `QTableView` + `QSqlTableModel` / `QSqlQueryModel` |
| 自定义代理完成编辑 | `src/models/ItemDelegates.h/.cpp` | 性别列下拉框、出生日期列日历控件，`setItemDelegateForColumn` |
| 工具栏代码化定制 | `src/MainWindow.cpp`、`PatientPage.cpp` | `QToolBar::addWidget(QLineEdit)` + `addAction` + 学号姓名 `QLabel` |
| 表单双向绑定 | `src/pages/PatientEditPage.cpp` | `QDataWidgetMapper`（ManualSubmit）把控件映射到 Model 列 |
| 单例 / 异常与数据一致性 | `DatabaseManager.cpp`、`PatientPage.cpp`、`PatientEditPage.cpp` | Meyers 单例；删除确认、必填校验、唯一校验、提交后 `select()` 刷新 |
| 唯一性校验的 NULL 处理 | `src/DatabaseManager.cpp` | 新增场景不拼 `"ID" <> ?`（与 NULL 比较恒为 UNKNOWN），新增/修改分两条 SQL |
| 自动化运行验证 | `src/SelfTest.cpp`、`src/main.cpp` | `--self-test` 用真实 Qt SQL 引擎跑 21 项，终端输出可截图的结果表 |
| 界面截图自动生成 | `src/Capture.cpp`、`src/main.cpp` | `--capture` 触发真实页面信号链，用 `QWidget::grab()` 渲染 7 张 PNG |
| MVC 中的 C | `src/MainWindow.cpp` | 汇总所有页面信号，统一决定页面跳转与刷新时机 |

---

## 四、功能清单（对应实验内容）

| 要求 | 实现位置 | 说明 |
|---|---|---|
| MVC 分离 | 全项目 | `DatabaseManager`(M) / `QTableView`+页面(V) / `MainWindow`(C) |
| 用户登录检测 | `LoginPage` + `DatabaseManager::checkLogin` | 正确凭据进入欢迎页；错误 / 空凭据有明确区分提示；支持注册新用户 |
| 患者列表显示 + 查询 | `PatientPage` | 编号/姓名/身份证/手机号四列模糊查找；无结果时状态栏明确提示 |
| 增加 / 删除 / 修改 | `PatientEditPage` / `PatientPage` | 新增必填+格式+唯一校验、删除二次确认、修改后自动刷新并定位该行 |
| 学号姓名上墙 | `MainWindow::setupUi` | 主工具栏右侧常驻「学号：2024414300118　姓名：王鑫宇」 |
| 医生 / 科室管理（选做） | `ExtraPages.cpp` | 增删改 + 删除科室前检查医生引用 + 科室外键下拉 + 名称/工号唯一校验 |
| 操作记录（选做） | `ExtraPages.cpp` / `DatabaseManager::logEvent` | 登录、增删改、科室/医生操作都写 `History`，可按关键字查询 |
| 数据完整性闭环 | 全项目 | 连接失败提示 / 登录区分 / 必填校验 / 修改刷新 / 删除确认 / 查询无结果 / 增删改查一致 |

---

## 五、数据库设计（5 张表）

| 表 | 字段 | 说明 |
|---|---|---|
| `User` | ID(PK), FULLNAME, USERNAME(UNIQUE), PASSWORD | 登录账号 |
| `Department` | ID(PK), NAME(UNIQUE) | 科室 |
| `Doctor` | ID(PK), EMPLOYEENO(UNIQUE), NAME, DEPARTMENT_ID→Department.ID | 医生 |
| `Patient` | ID(PK), ID_CARD(UNIQUE), NAME, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE, CREATEDTIMESTAMP | 患者 |
| `History` | ID(PK), USER_ID→User.ID, EVENT, TIMESTAMP | 操作记录 |

字段长度已按实验要求「调整至合适的大小」：`ID` 32、`ID_CARD` 20、`NAME` 50、
`MOBILEPHONE` 20、`DOB/TIMESTAMP` 字符串分别 10 / 20，`SEX/AGE` INTEGER，`HEIGHT/WEIGHT` REAL。

---

## 六、验证与测试

### 6.1 独立数据验证（无需 Qt，结果可直接截图）

```bash
python tools/verify_database.py
```

脚本用与程序相同的 `sql/hospital_sqlite.sql` + `sql/hospital_seed.sql` 在真实 SQLite 引擎上跑一遍。
本项目交付时实测输出（16 项，全部通过）：

| 场景 | 操作 | 期望 | 实际 | 结论 |
|---|---|---|---|---|
| 数据库设计 | 建表 | Department, Doctor, History, Patient, User | 同左 | 通过 |
| 数据库设计 | Patient 字段 | 10 列 | 10 列 | 通过 |
| 登录检测 | admin / 123456 | 系统管理员 | 系统管理员 | 通过 |
| 登录检测 | admin / wrongpwd 被正确拒绝 | 0 | 0 | 通过 |
| 登录检测 | 空用户名被正确拒绝 | 0 | 0 | 通过 |
| 查询边界 | 关键字「不存在的人」 | 0 | 0 | 通过 |
| 新增约束 | NAME 为空时被数据库拒绝 | 1 | 1 | 通过 |
| 新增约束 | 身份证重复被唯一约束拒绝 | 1 | 1 | 通过 |
| 新增记录 | 新增后 Patient 总行数 | 4 | 4 | 通过 |
| 查询操作 | 按「测试」模糊查找命中 | 1 | 1 | 通过 |
| 修改后刷新 | 重新 SELECT 得到新值 | 测试患者（已修改） / 76.5 | 同左 | 通过 |
| 删除确认 | 删除后按 ID 查询 | 0 | 0 | 通过 |
| 数据一致性 | Patient 最终行数 | 3 | 3 | 通过 |
| 数据一致性 | History 操作记录条数 | 3 | 3 | 通过 |
| 数据一致性 | 操作记录外键无孤立行 | 0 | 0 | 通过 |
| 关联查询 | 医生关联科室 | 张伟/内科, 李娜/外科, 赵敏/儿科 | 同左 | 通过 |

`共 16 项验证，全部通过：16 项`

### 6.2 Qt 程序自检（实机编译 + 实机运行，21 项）

**实测环境**：Qt 6.11.2 / MinGW 13.1.0 64-bit / CMake 3.30.5 / Ninja / qsqlite 驱动。

**构建命令**（把 Qt 的 bin、MinGW 的 bin、CMake、Ninja 加入 PATH）：

```bash
cmake -S . -B build -G Ninja \
  -DCMAKE_PREFIX_PATH=D:/ap/qt/6.11.2/mingw_64 \
  -DCMAKE_CXX_COMPILER=D:/ap/qt/Tools/mingw1310_64/bin/g++.exe \
  -DCMAKE_MAKE_PROGRAM=D:/ap/qt/Tools/Ninja/ninja.exe
cmake --build build
```

实测构建输出：`[1/13] Automatic MOC and UIC ... [13/13] Linking CXX executable HospitalClinicSys.exe`，
**13 个构建步骤全部完成，0 error、0 warning**。

**运行自检**（`--self-test` 用 offscreen 平台插件，不需要显示器；调用的是项目自身的
DatabaseManager / PatientModel / QDataWidgetMapper / MainWindow，不是另写一套逻辑）：

```bash
cd build
HospitalClinicSys.exe --self-test
```

> 在 Qt Creator 里复现：项目 →「运行设置」→ 命令行参数填 `--self-test`，运行后在
> 「应用程序输出」面板即可看到同样的结果表。Windows cmd 下若中文显示异常，先执行 `chcp 65001`。
> 完整输出已存档在 `tools/self_test_output.txt`，可直接截图。

实测输出（21 项，全部通过，进程退出码 0）：

| 序号 | 验证项 | 期望 | 实际 | 结论 |
|---|---|---|---|---|
| 01 | QSQLITE 驱动可用 | true | true | 通过 |
| 02 | 连接数据库并自动建表 | 连接成功 / 5 张表建立 | 连接成功，initSchema 完成 | 通过 |
| 03 | 自动建立 5 张数据表 | Department, Doctor, History, Patient, User | Department, Doctor, History, Patient, User | 通过 |
| 04 | 示例数据写入（用户/科室/医生/患者） | 1/3/3/3 | 1/3/3/3 | 通过 |
| 05 | QSqlTableModel 加载 Patient | 3 行 / 10 列 / 表头「编号」 | 3 行 / 10 列 / 表头「编号」 | 通过 |
| 06 | 登录检测 admin / 123456 | U001 / 系统管理员 | U001 / 系统管理员 | 通过 |
| 07 | 错误密码被拒绝并给出中文提示 | 拒绝 / 提示「用户名或密码错误」 | 用户名或密码错误，请重新输入。 | 通过 |
| 08 | 空用户名被拒绝并给出中文提示 | 拒绝 / 提示「不能为空」 | 用户名或密码不能为空，请重新输入。 | 通过 |
| 09 | 注册新用户 / 拒绝重复用户名 | 注册成功 / 重名被拒绝 | 该用户名已被注册，请换一个。 | 通过 |
| 10 | QSqlQuery 参数绑定查询（? + bindValue） | 1 条 / 张伟 | 1 条 / 张伟 | 通过 |
| 11 | Model 查找过滤 / 无结果 / 清空恢复 | 1 / 0 / 3 | 1 / 0 / 3 | 通过 |
| 12 | 新增患者（Model 提交 → 数据库） | 4 行 / 可查 / 年龄自动计算 | 4 行 / 自检患者 / 年龄 26 | 通过 |
| 13 | 修改患者并刷新（数据库同步） | 自检患者（已修改） / 76.5 | 自检患者（已修改） / 76.5 | 通过 |
| 14 | 删除患者并刷新（数据库同步） | 3 行 / 库中已无该 ID | 3 行 / 库中剩余 0 条 | 通过 |
| 15 | 身份证唯一性校验（含排除自身） | true / false / false | true / false / false | 通过 |
| 16 | 按出生日期自动计算年龄 | 36 | 36 | 通过 |
| 17 | QDataWidgetMapper 双向绑定（读 / 写 / 撤销） | 张伟 / 男 / 写回成功 / 库中原值不变 | 张伟 / 男 / 映射写回测试 / 张伟 | 通过 |
| 18 | 操作日志写入 + 关联查询（History LEFT JOIN User） | 1 条 / 操作人=系统管理员 | 1 条 / 系统管理员 | 通过 |
| 19 | 重复初始化幂等 / Model 与数据库最终一致 | 3 行 = 库中 3 行 | 3 行 = 库中 3 行 | 通过 |
| 20 | GUI 层构造（页面栈 / 4 视图 / 学号姓名 / 自动建库） | 1 个页面栈 / 4 个 QTableView / 学号可见 / hospital.db 生成 | 1 个页面栈 / 4 个 QTableView / 学号可见 / 自动建库成功 | 通过 |
| 21 | 数据库连接失败中文提示 | 拒绝连接 / 提示「数据库连接失败」 | 数据库连接失败：unable to open database file Error opening database | 通过 |

`共 21 项验证，全部通过：21 项`

> 自检每次都会重建全新的 `selftest.db`，所以数字可复现；`hospital.db` 由第 20 项模拟
> 「首次启动自动建库」生成，可用 Navicat / SQLite 工具打开核对表结构与示例数据。

### 6.3 界面功能测试（在 Qt Creator 运行后按此顺序录屏 / 截图）

| 编号 | 操作 | 观察点 |
|---|---|---|
| T1 | 用 `admin / 123456` 登录 | 进入欢迎页，工具栏显示当前用户 |
| T2 | 患者管理 → 输入「张」→ 查找 | 表格只显示匹配行；清空关键字后恢复全部 |
| T3 | 输入「不存在的人」→ 查找 | 状态栏提示「未查询到匹配记录」 |
| T4 | 添加：填 编号 / 姓名 / 18位身份证 / 11位手机号 → 保存 | 回到列表并显示新行，重新打开 Navicat 或刷新可见数据已入库 |
| T5 | 选中新行 → 修改体重 → 保存 | 列表立即刷新为新的体重值，且定位到该行 |
| T6 | 选中该行 → 删除 → 弹窗点「否」 | 数据未改变；再点「是」→ 行消失，数据库同步 |
| T7 | 双击性别单元格改「男/女」、双击出生日期用日历改 → 点「保存表格修改」 | 表格显示中文性别 / 日期，刷新后仍保持 |
| T8 | 注册一个重复用户名 / 用错误密码登录 | 分别给出「用户名已被注册」「用户名或密码错误」的明确提示 |
| T9 | 操作记录页按「删除」查询 | 只显示相关事件，含操作人与时间 |
| T10 | 把 config.ini 的 path 指向不存在的目录后重启 | 弹出明确中文错误，登录按钮禁用 |

> 测试视频按要求连续演示：登录 → 查询 → 新增 → 修改 → 删除 → 界面刷新，并包含 T3/T8/T10
> 任一异常或边界场景；最后展示 `git log` 提交历史。

### 6.4 Git 提交建议（对应「Github 日志」）

```bash
git init
git add .
git commit -m "exp3: 初始化 Qt6 医院诊疗系统项目结构与 CMake 构建"
git commit -m "exp3: 设计 5 张数据表并写入示例数据（sql/）"
git commit -m "exp3: 实现 DatabaseManager 单例与 QSqlQuery 通用查询"
git commit -m "exp3: 实现 PatientModel 与性别/日期自定义代理"
git commit -m "exp3: 完成 QStackedWidget 页面切换与代码化工具栏"
git commit -m "exp3: 完成登录校验、患者增删改查与提交刷新"
git commit -m "exp3: 补充科室/医生管理与操作记录查询（选做）"
git commit -m "exp3: 增加数据验证脚本与实验报告素材"
git commit -m "exp3: 增加 --self-test 无界面运行自检（21 项）"
git commit -m "exp3: 增加 run.bat 一键启动与 --capture 界面截图"
```

### 6.5 一键运行与界面截图（实机验证）

本机 Qt 6.11.2 / MinGW 13.1.0 / CMake 3.30.5 实测：

| 项目 | 命令 / 操作 | 实测结果 | 结论 |
|---|---|---|---|
| 编译 | `cmake --build build` | `[4/4] Linking CXX executable HospitalClinicSys.exe`，0 error / 0 warning | 通过 |
| 绿色版部署 | `windeployqt --compiler-runtime` | Qt6 DLL、qsqlite、qwindows / qoffscreen 插件齐全 | 通过 |
| 一键启动 | 双击 `run.bat` | 窗口标题「医院诊疗系统 · 用户信息管理」，进程持续运行 | 通过 |
| 数据自检 | `HospitalClinicSys.exe --self-test` | 21 项全部通过，退出码 0 | 通过 |
| 界面截图 | `HospitalClinicSys.exe --capture` | 生成 7 / 7 张 PNG，中文清晰，退出码 0 | 通过 |
| 数据不污染 | 截图使用系统临时目录的数据库副本 | `build/hospital.db` 与 `screenshots/` 均保持干净 | 通过 |

> `run.bat` 与双击 exe 都在当前用户桌面会话里启动，窗口会一直保留，适合录屏与手工测试。
> `--capture` 用 offscreen 平台渲染并自动指定 Windows 字体目录，中文不会变成方块；
> 截图走的是项目真实的登录校验与页面信号链，因此工具栏标题、表格数据、操作记录都与实际一致。

---

## 七、常见问题

- **Navicat 里看不到 `hospital_clinic` 库 / 5 张表**：这是正常的。程序用的是本地 SQLite 文件
  `build/hospital.db`（QSQLITE 驱动），它**不会**出现在 Navicat 左侧的 MySQL 连接列表里；
  本机 Qt 6.11.2 也未自带 `qsqlmysql.dll`，程序并不直连 MySQL。两种看到表的方法：
  1. **看程序实际操作的库（推荐，录「操作前后数据变化」用它）**：Navicat →「连接」→「SQLite」→
     选「现有数据库文件」→ 浏览到 `HospitalClinicSys/build/hospital.db` → 确定 → 双击打开，
     即可看到 Department / Doctor / History / Patient / User 五张表及示例数据；
     程序里新增 / 修改 / 删除后，回到 Navicat 按 **F5 刷新** 就能看到数据变化。
  2. **按指导书做「设计数据库表」截图（MySQL 版）**：在任意 MySQL 连接的查询窗口运行
     `sql/hospital_navicat_all_in_one.sql`（一次完成建库 + 建表 + 灌数据），
     运行后在左侧连接上右键「刷新」，展开 `hospital_clinic` 即可；
     也可分两步运行 `sql/hospital_schema.sql` + `sql/hospital_seed.sql`。
     该脚本已在本机 **MySQL 8.0.42** 实机执行通过：`hospital_clinic`（utf8mb4_unicode_ci）
     含 5 张表，行数 User 1 / Department 3 / Doctor 3 / Patient 3 / History 0。
     Windows 版 MySQL 的 `lower_case_table_names=1`，Navicat 里表名显示为小写
     （user / department / doctor / patient / history），与脚本中的大小写不同属正常现象。
- **Qt Creator 提示找不到 Qt6::Sql**：安装 Qt 时勾选「Qt SQL」模块 / `Qt6 Sql` 组件。
- **中文乱码**：CMake 已为 MSVC 加 `/utf-8`；源码全部 UTF-8，MinGW 无需额外设置。
  终端里跑 `--self-test` 若乱码，先 `chcp 65001`。
- **数据库文件在哪**：默认在构建输出目录（exe 同目录），文件名 `hospital.db`，可用 Navicat 以 SQLite 方式打开查看；
  自检用的是同目录的 `selftest.db`。
- **想双击 exe 直接运行**：`build/` 已用 `windeployqt` 部署运行时，把整个 `build/` 目录拷到别的 Windows 机器也能跑。
- **想换 MySQL**：在 `sql/hospital_schema.sql` 里建好库表后，把 `DatabaseManager::connectToDatabase`
  的驱动改为 `QMYSQL` 并填入 host/user/password 即可，业务层 SQL 无需改动。
