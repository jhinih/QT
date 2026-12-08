# TCP/UDP 多设备通信监控平台（第 16 题）

Qt 6.11.2 / QML + C++ / 纯 Qt 实现，零 HTML、零 JS、零 APK、零第三方库。
技术栈：`QTcpServer` `QTcpSocket` `QUdpSocket`、`QAbstractListModel`(Model/View)、`QThread`、`QSqlDatabase`(SQLite)、Qt Quick Controls。

**v4 新增**：保活**不刷屏**（只在静置时推一条状态摘要）、命令下发附中文提示、`QUIET` / `VERBOSE` / `INFO` 短指令。

**v5 新增**：界面按参考设计整体重做（白卡片 + 深色报文流 + 底部统计条）、**心跳检测**（60 秒静默判定 + 三态状态灯 + 恢复告警）、**连接统计**（累计接入 / 峰值并发 / 收 / 发）、修复**断线重连被去重误杀**的缺陷、新增 `--shot` 系列参数用于脚本化界面验收。

> **v6 变更（2026-12-08）：WorkBuddy 桥接已整体停用。**
> 相关代码（`WB` 短指令、outbox 轮询、`bridge/` 四件套写入、桥接状态属性）全部用注释 / `#if 0` **保留在原位**，
> 运行时不再生成 `bridge/` 目录、不再处理 `WB` 指令（会回一句「通道未启用」）。
> 恢复方法：删掉各处 `#if 0` / `#endif` 与注释标记即可，见第 6.6 节。第六章其余内容保留为设计记录。

**v6.1 修复（2026-12-08）**：「导出 CSV」改为**标准另存为流程** —— 点击弹出系统保存对话框，**保存位置由用户自己选**（默认目录「文档」，默认文件名 `messages_export_yyyyMMdd_HHmmss.csv`，没写扩展名自动补 `.csv`）；导出完成在日志区上方显示绿色提示条「已导出 N 条报文 → 你选的完整路径」，右侧「打开所在文件夹」可在资源管理器里直接选中该文件，失败时显示红色「导出失败：无法写入 …」，提示条 5 秒后自动收起。
> 原来写死到 exe 同级目录（`release\messages_export.csv`）既不好找，也会把发行目录写脏，已废弃；该固定路径仅保留给 `--auto-export-at` 脚本验收使用。

| 项 | 内容 |
|---|---|
| 通信 | TCP `9000`（长连接，行定帧 + JSON 边界定帧 + 短指令）+ UDP `9001`（广播发现） |
| 保活 | **电脑主动、手机被动**：连上即在线、断开才离线；只在静置 15 秒后推一条带统计的状态摘要，操作时完全不打扰 |
| 心跳检测 | 在线设备 **60 秒**内没有任何报文（心跳 / 遥测 / 事件 / 应答都算存活）→ 状态灯转橙、告警一条；**TCP 还连着就不判离线** |
| 连接统计 | 累计接入（含重连）、峰值并发、收 / 发报文数，实时显示在底部统计条与总览页 |
| 应答窗口 | 命令下发后 **30 秒**内回复 `ACK <seq>` 即可，命令同时附一行中文提示 |
| 手机交互 | 连接即自动注册 + 主动欢迎回显 + 短指令（`T 26.5` / `ACK 101` / `QUIET` / `INFO` / `HELP`） |
| 数据落盘 | `monitor.db`（SQLite，messages / devices / commands 三表）+ 导出 CSV 时由用户在对话框里选保存位置 |
| WorkBuddy 闭环 | **已停用**（v6），代码保留备查 |
| 实测结论 | v6 编译零报错、零警告（EXIT=0）；第 16 题 11 项要求逐项实测通过（见 9.3）；四页界面截图见 `screenshots/` |

---

## 一、最快运行（不用装 Qt、不用编译、不用设 PATH）

1. 双击 `QtDeviceMonitor\release\QtDeviceMonitor.exe`（免安装 Release 包）
2. 再双击同目录 `DeviceSimulator.exe`，会自动连上 3 台 PC 模拟设备
3. 窗口「总览」页看在线设备；「命令下发」页选设备发命令；「通信日志」页看全部报文

> `monitor.db` 生成在**你实际运行的那个 exe 的同级目录**（双击 `release\` 版 → `release\` 下；从 Qt Creator 跑 `bin\` 版 → `bin\` 下，两份互不相干）。
> 导出的 CSV 不在程序目录：点「导出 CSV」会弹系统另存为对话框，你存在哪就在哪。
> （v6 起不再生成 `bridge/` 目录。）

手机接入：手机与 PC 连同一 WiFi，用任意「TCP 调试 / 网络助手」App 以 **TCP Client** 连 `PC 的局域网 IP:9000`。
PC 的 IP 用 `ipconfig` 查 WLAN 的 IPv4；**跳过 `169.254.*`**（那是无效占位地址）。窗口底部状态栏也会显示。

> 9000 是**裸 TCP**，不是 HTTP，浏览器打开 `http://IP:9000` 不会有页面。

---

## 二、目录结构

```
QtDeviceMonitor/
├── QtDeviceMonitor.pro          主程序 qmake 工程（QT += core gui qml quick network sql）
├── resources.qrc                把 qml/*.qml 编进 qrc，打包后不丢文件
├── README.md                    本说明
├── src/
│   ├── main.cpp                 三线程装配、信号槽、--auto-command 演示参数
│   ├── Protocol.h               协议结构、端口/时间常量、JSON 构造解析、短指令解析器
│   ├── NetworkServer.h/.cpp     TCP/UDP 接入、定帧、路由表、主动推送（outbox 轮询已注释）
│   ├── DeviceRegistry.h/.cpp    设备状态、去重（含重连重置）、命令超时、ack 匹配、心跳超时判定
│   ├── Storage.h/.cpp            SQLite、CSV 导出（bridge/ 实时写入已注释）
│   ├── MonitorController.h/.cpp 业务聚合 + QML 桥接（Q_PROPERTY / Q_INVOKABLE）
│   └── Models.h                  DeviceModel / LogModel（QAbstractListModel）
├── qml/
│   ├── Main.qml                  主窗口：顶栏 + 自绘导航 + 页面容器 + 底部统计条 + 使用说明弹窗
│   ├── OverviewPage.qml          总览：4 张统计卡 + 在线设备 + 实时报文流 + 服务接入信息
│   ├── DevicesPage.qml           设备列表 + 设备详情 + 该设备最近报文
│   ├── CommandsPage.qml          命令下发 + ACK 模板 + 复制应答
│   ├── LogsPage.qml              通信日志 + 过滤 + 导出 CSV
│   ├── SectionCard.qml           卡片容器（标题竖条 + 边框圆角 + 右侧 hint）
│   ├── StatCard.qml              顶部统计卡（色条 + 大数字 + 单位 + 说明）
│   ├── FlatButton.qml            统一按钮（实心 / 描边）
│   └── StatusDot.qml             三态状态灯（在线绿 / 心跳超时橙 / 离线灰）
├── screenshots/                  四页界面截图（写报告 / 答辩 PPT 可直接用）
├── simulator/
│   ├── DeviceSimulator.pro       独立控制台工程
│   └── main.cpp                  多连接、注册、遥测、心跳、断线重连、异常注入
├── bin/                          开发版输出（monitor.db 在此生成；导出的 CSV 由用户选路径）
└── release/                      windeployqt 生成的免安装包
```

---

## 三、Qt Creator 导入与构建（要改代码 / 答辩现场修改时用）

用 Qt Creator 打开 `QtDeviceMonitor.pro`，套件选 **Desktop Qt 6.11.2 MinGW 64-bit**。

**中文路径坑（必看）**：源码在中文目录时，qmake 生成的 Makefile 自重建规则会用相对路径穿过中文目录，MinGW/GBK 会把它解析成 `???`，报 `[Makefile:320: Makefile] Error 2`。解决：建一个纯英文 junction 再从英文路径打开：

```powershell
New-Item -ItemType Junction -Path "D:\ap\qt\work\QtDeviceMonitor" `
  -Target "D:\HuaweiMoveData\Users\kings\Desktop\QT\ks\ks\QtDeviceMonitor"
```

构建目录也放纯英文（如 `D:\ap\qt\work\build`），用界面「浏览…」按钮选路径，别从聊天里复制路径（容易带入隐藏换行符，报 `Could not create directory ...\n`）。

### 3.1 想调「延迟 / 时间」改哪里

全部集中在 `src/Protocol.h`，改完重新构建即可，不用动业务代码：

| 常量 | v4 值 | 含义 |
|---|---|---|
| `KEEPALIVE_POLL_MS` | `1000` | 状态检查周期（每秒看一次，但**不会**每秒推） |
| `KEEPALIVE_IDLE_MS` | `15000` | 连接**静置多久**才推一条状态摘要；手机一发数据就重新计时 |
| `OUTBOX_POLL_MS` | `500`（**已注释**） | 原 WorkBuddy 回复轮询周期，v6 停用后不参与编译 |
| `COMMAND_TIMEOUT_MS` | `30000` | 命令应答窗口（30 秒） |
| `TCP_PORT` / `UDP_PORT` | `9000` / `9001` | 监听端口 |

---

## 四、手机 / 多 PC 设备接入（v4：连上就能用，不刷屏）

### 4.1 连上即自动完成的事

- 自动分配设备 ID `dev-<端口>`，主动回显欢迎信息与短指令清单
- 自动合成一条标准 `register` 报文，设备列表立刻出现、状态灯变绿
- **在线判定只看 TCP 连接**：断开才离线，手机完全不用定时发心跳
- 平台**不会刷屏**：只有该连接静置满 15 秒且期间没有任何收发，才推一条带统计的 `[状态 ...]` 摘要；手机一发数据就重新计时

### 4.2 短指令表（手机只敲几个字符，行尾不用换行，大小写不敏感）

| 指令 | 作用 | 回显示例 |
|---|---|---|
| `REG phone-01` | 改名 / 重新注册 | `OK 已注册为 phone-01` |
| `T 26.5 -55` | 上报温度（可跟 rssi） | `OK 已记录温度 26.5` |
| `HB` | 心跳（兼容保留，其实不用发） | `OK 在线状态已刷新` |
| `ACK 101` | 应答命令，序号见命令提示 | `OK 已应答命令 seq=101` |
| `E 温度过高` | 上报事件 | `OK 已记录事件：温度过高` |
| `WB 帮我统计今天的温度` | ~~发消息给 WorkBuddy~~ | **已停用** → `WorkBuddy 通道未启用：当前版本只做设备通信监控。` |
| `QUIET` / `Q` | 关闭状态摘要（仍在线） | `OK 已关闭状态提示...` |
| `VERBOSE` / `V` | 恢复状态摘要 | `OK 已恢复状态提示...` |
| `INFO` / `I` / `STATUS` | 立即查看当前状态 | `[状态 20:12:30] 在线 2 台 · 你: phone-01 · ...` |
| `HELP` / `?` | 完整帮助 | 见 4.3 |

`QUIET` 只关「状态摘要」这一路；**命令提示、指令回显照常推送**，不会漏信息。

### 4.3 HELP 完整内容（手机发 HELP 就能看到）

```
[短指令帮助] 行尾可不加换行，大小写不敏感
  REG phone-01   改名           T 26.5 -55   上报温度
  ACK 101        应答命令（30 秒窗口）
  E 文本         上报事件       INFO         立即查看状态
  QUIET          关闭状态提示   VERBOSE      恢复状态提示
  HELP           本帮助

[不刷屏] 在线只看 TCP 连接，断开才离线，不用发心跳。
  平台不会每几秒刷一行：只在你静置 15 秒后才推一条带统计的
  [状态 ...] 摘要；你一发数据就重新计时。QUIET 可彻底关闭。

也可直接发送标准 JSON 报文，两者完全兼容。
```

### 4.4 命令闭环（手机上也能看懂）

- PC 点「下发命令」→ 手机先收到一行中文：`[命令 #101] set_switch {"on":true} · 请回复：ACK 101（30 秒内）`，紧接着是标准 JSON `command` 报文
- 手机回 `ACK 101` → 命令状态 `pending → ok`，PC 界面与 `commands` 表同步
- 30 秒无应答自动标记 `timeout`
- PC 模拟器按「只认 JSON 行」解析，中文提示行会被忽略，**原有链路不受影响**

### 4.5 标准 JSON 仍然完全兼容

```json
{"device_id":"phone-01","msg_type":"telemetry","timestamp":1796645000000,
 "seq":7,"payload":{"temp":26.5,"rssi":-55}}
```

消息类型：`register` / `telemetry` / `heartbeat` / `event` / `ack` / `command` / `discover` / `discover_reply` / `workbuddy` / `workbuddy_reply`。

TCP 定帧：`\n` 分行 + 完整 JSON 对象边界切帧 + 250 ms 半包兜底；短指令**收到即消费**，不会被 250 ms 窗口粘包。支持无换行、粘包、半包、非法报文。

### 4.6 为什么手机屏幕不再全是心跳

v3 是「每 3 秒推一行纯保活」，手机一屏全是 `[保活 ...]`，看不到有用信息。v4 改为：

- 轮询每秒检查，但只有 `当前时间 - 最近一次收发 ≥ 15 秒` 才推
- 推的内容是**带统计的状态摘要**（在线台数、你的设备 ID、累计收包数、可用指令），不是空心跳
- 手机操作时完全不打断；`QUIET` 可彻底关掉

---

## 五、通信协议与定帧

| 层 | 实现 |
|---|---|
| 传输 | TCP `9000`（长连接、命令/遥测）、UDP `9001`（广播发现） |
| 报文 | 一行一个 JSON 对象；`device_id` / `msg_type` / `timestamp` / `seq` / `payload` |
| 去重 | `device_id:seq` 的 `QSet` + FIFO 队列 |
| 设备标识 | 连接端口生成临时 ID，`REG <名称>` 可改名并清理旧记录 |
| 广播发现 | 设备发 `discover`，服务端 UDP 回 `discover_reply`（不做网段扫描） |
| 断线重连 | 模拟器 `errorOccurred` → 2 秒后自动重连 |

---

## 六、WorkBuddy 双向闭环（**v6 已停用**，保留为设计记录）

> **本章功能在 v6 已整体停用**，程序运行时不再生成 `bridge/`、不再处理 `WB` 指令、界面上也不再出现桥接信息。
> 以下是当初的设计与踩坑记录，留作资料；要恢复请看 6.6。

**边界先说清**：WorkBuddy 不是常驻网络服务，没有监听端口，做不到「手机发一条、对话里立刻弹一条」。做法是 **Qt 落盘 → WorkBuddy 主动读 → 回复写回文件 → Qt 推回手机**，数据只留本机、不上传网络。

### 6.1 手机 → PC（投递）

手机发 `WB 你是什么模型`，Qt 把它转成标准报文 `msg_type=workbuddy`，实时追加到：

| 文件 | 用途 |
|---|---|
| `bridge/inbox.jsonl` | 每行一个 JSON，增量追加，适合流式读 |
| `bridge/messages.csv` | 带表头，表格工具直接打开 |
| `bridge/summary.json` | 每秒快照：online / messages / devices / commands / `last_workbuddy_reply` |
| `monitor.db` | SQLite `messages` / `devices` / `commands` 三张表 |

### 6.2 PC 侧（让 WorkBuddy 读到）

把 `inbox.jsonl` 或 `summary.json` 作为引用文件交给 WorkBuddy，或在对话里说「读一下 `...\bridge\inbox.jsonl` 里最新的 WB 消息」。它读到后即可统计、回答、生成报告素材。**这一步是人工触发的**，文件躺着不会自动弹通知。

### 6.3 PC → 手机（闭环回推，v4 新增）

WorkBuddy 把回复**追加一行**到 `bridge/outbox.jsonl`：

```json
{"to":"phone-01","text":"我是腾讯混元 Hy","from":"workbuddy"}
{"to":"*","text":"平台在线","from":"workbuddy"}
```

| 字段 | 说明 |
|---|---|
| `to` | 目标设备 ID；填 `*` / `all` / 留空 = 广播给所有在线设备 |
| `text` | 回复正文（必填） |
| `from` | 来源标识，默认 `workbuddy` |

- 平台每 `OUTBOX_POLL_MS`(500 ms) 轮询一次，只消费**启动后新增**的完整行
- 手机收到 `[WorkBuddy 回复 HH:mm:ss] <text>`
- 回复同时记为出站报文 `msg_type=workbuddy_reply`（`direction=out`），进 `monitor.db` / `inbox.jsonl` / `messages.csv`；PC 概览页显示「最近回复」
- 半行（没写换行）会等补齐再推，不会丢字节、不会重复消费
- 目标不在线时只写一条服务端日志，不误推给别的设备

> 约定：**先启动平台，再写 outbox.jsonl**。程序启动时把已有内容视为历史，不会重放；演示时平台一直是开着的，写进去 0.5 秒内手机就能看到。

### 6.4 完整演示三步

1. 双击 `release\QtDeviceMonitor.exe`，手机连 `PC-IP:9000`，发 `WB 帮我统计今天的温度`
2. 在 WorkBuddy 对话里说一句「**回复手机**」——它会**自动定位正在运行的 `bridge\`、读最新 WB、生成回答并追加到 `outbox.jsonl`**，全程不需要手动编辑任何文件
3. 平台 0.5 秒内把回复推回手机 → 手机看到 `[WorkBuddy 回复 HH:mm:ss] ...`，PC 概览页同步显示「最近回复」

> 「回复手机」是固定口令：WorkBuddy 无常驻监听端口，手机发完 `WB` 不会自动得到回答，必须由这句口令触发。口令执行器在 `D:\ap\qt\_verify\reply_to_phone.py`（WorkBuddy 侧工具，不随 Qt 工程交付）。

### 6.5 手机没收到回复：按这 4 条查（真实踩坑记录）

| # | 检查项 | 怎么确认 / 怎么修 |
|---|---|---|
| 1 | **`outbox.jsonl` 是不是空的** | 最常见原因。`WB 文本` 只写 `inbox.jsonl`；回复必须由 WorkBuddy **追加一行到 `outbox.jsonl`**，文件空着 Qt 就没东西可推。在对话里说「回复手机」或把 `inbox.jsonl` 交给它即可触发 |
| 2 | **平台是不是先启动的** | 启动时已有内容视为历史、不重放。**先开平台，再写 outbox** |
| 3 | **`to` 填的设备 ID 对不对** | 连上后自动分配的是 `dev-<端口>`（如 `dev-43528`），**不是** `phone-01`；填错只记「目标不在线，未推送」。最省事填 `"*"` 广播 |
| 4 | **写的是不是正在运行的那个 `bridge/`** | `bridge/` 在**实际运行的 exe 同级**：跑 `bin\` 版就是 `bin\bridge\`，跑 `release\` 版就是 `release\bridge\`，去错目录等于没写 |
| 5 | **手机是不是还连着 9000** | 广播日志会写「已广播给 N 台在线设备」，**N=0 就是手机断线了**。outbox 的行只推一次、不补推，手机重连后要重新说一次「回复手机」 |
| 6 | **你要的是「投递回执」还是「AI 回答」** | `WB` 发完手机立刻收到 `OK 已送达 WorkBuddy 收件箱：…`，这只是**投递成功**；WorkBuddy 的回答必须由「回复手机」口令触发写 outbox，才会出现 `[WorkBuddy 回复 ...]` |

> `QUIET` 只关闭「静置 15 秒的状态摘要」，**不影响** WB 投递、命令提示和 WorkBuddy 回复推送。实测：QUIET 后发 `WB 文本` 仍有回显并入库，回复照样推回手机。

怎么确认真的推出去了：看 `summary.json` 的 `last_workbuddy_reply`；`inbox.jsonl` 应新增一条 `msg_type=workbuddy_reply` 出站行和「WorkBuddy 回复已广播给 N 台在线设备」日志；`messages` 表也会多一条 `direction=out / workbuddy_reply`。

> 实测（2026-12-07 20:32）：`outbox.jsonl` 从 0 字节补写一行后 1.8 秒内，广播日志、`summary.last_workbuddy_reply` 与数据库 `id=53` 出站记录同步出现，手机收到 `[WorkBuddy 回复 20:32:17] ...`。

### 6.6 怎么恢复（v6 停用后）

代码没有删除，只是注释掉了。按下面 6 处删掉 `#if 0` / `#endif` 与行首注释标记即可：

| 文件 | 位置 | 恢复内容 |
|---|---|---|
| `src/Protocol.h` | 常量区 | `OUTBOX_POLL_MS` |
| `src/Protocol.h` | `parseShortCommand()` | `WB` 分支（同时删掉紧跟的「通道未启用」提示分支） |
| `src/NetworkServer.cpp` | `start()` / `stop()` | `setupBridgeWatcher()` 调用与定时器停止 |
| `src/Storage.cpp` | `init()` / `saveMessage()` | `bridge/` 目录创建、`appendBridge()` 调用 |
| `src/MonitorController.cpp` | `onTick()` | `summary.json` 状态快照 |
| `src/main.cpp` | 连线区 | `replyPushed → onWorkBuddyReply`、`writeBridgeSummary`、`bridgeUpdated` |

外加 QML 里总览页第 4 栏（现在显示「报文协议」）与日志页底部说明，按需改回。

---

## 七、架构与线程（对应报告 2.1 / 2.2 / 2.5）

```
QML (UI 主线程)
  ← Q_PROPERTY / Q_INVOKABLE / Model →  MonitorController（主线程：业务聚合）
                                          ↕ QueuedConnection 信号槽
      NetworkServer（QThread 1：TCP/UDP 接入、定帧、主动推送）
      Storage      （QThread 2：SQLite、CSV 导出）
```

跨线程只用信号槽 `QueuedConnection`，不共享裸指针。`NetworkServer` 持有 socket 路由表，因此「推文本给手机」放在它内部；业务层只负责落库与界面反馈。

---

## 八、文件 ↔ Qt 技术对照表（写报告时按此对照）

| 文件 | Qt 技术 | 报告可写的能力点 |
|---|---|---|
| `NetworkServer.cpp` | `QTcpServer` / `QTcpSocket` / `QUdpSocket` / `QTimer` | 多客户端连接管理、广播发现、主动推送、文件轮询 |
| `Protocol.h` | `QJsonDocument` / `QRegularExpression` | 自定义协议、短指令解析、常量集中配置 |
| `DeviceRegistry.cpp` | `QHash` / `QSet` / `QDateTime` | 设备标识、去重、在线状态、心跳超时、命令超时、连接统计 |
| `Models.h` | `QAbstractListModel` | Model/View 分离，QML `ListView` / `Repeater`（设备模型含 3 个心跳角色） |
| `MonitorController.cpp` | `Q_PROPERTY` / `Q_INVOKABLE` / `QClipboard` | C++ ↔ QML 桥接、界面交互 |
| `Storage.cpp` | `QSqlDatabase` / `QSqlQuery` / `QFile` / `QTextStream` | SQLite 持久化、CSV 导出、文件桥接 |
| `main.cpp` | `QThread` / `QGuiApplication` / `QQmlApplicationEngine` | 多线程架构、信号槽跨线程通信 |
| `qml/*.qml` | Qt Quick Controls / Layouts | 界面分层、状态绑定 |
| `simulator/main.cpp` | `QTcpSocket` / `QTimer` | 多进程模拟、断线重连、异常注入 |

---

## 九、测试用例与真实运行结果

### 9.1 课程功能测试（10 项）

| # | 测试项 | 结果 |
|---|---|---|
| 1 | 3 台 PC 模拟器同时接入、设备列表出现 | 通过 |
| 2 | 手机 TCP 连接即自动注册、欢迎回显 | 通过 |
| 3 | 遥测 / 事件 / 心跳报文入库 | 通过 |
| 4 | 命令下发 → `ACK` → 状态 `ok` | 通过 |
| 5 | 命令 30 秒无应答 → `timeout` | 通过 |
| 6 | 断开连接 → 状态灯变灰、离线计数 | 通过 |
| 7 | UDP 广播发现 → `discover_reply` | 通过 |
| 8 | 重复 seq 去重、非法报文记录 `invalid` | 通过 |
| 9 | CSV 导出、通信日志过滤 | 通过 |
| 10 | 免安装 Release 包在无 Qt 环境启动 | 通过 |

### 9.2 v4 端到端验收（44 项，全部通过）

在纯英文路径的临时副本（端口 9100/9101，不打断 9000 窗口）用 Python socket 真跑，脚本 `D:\ap\qt\_verify\verify_v4.py`：

- 编译：交付版 `build_v2` 与验证版 `build_porttest2` 均 `EXIT=0`
- **闭环**：定向回复 0.5 秒内推到 `phone-01` 且不推给别的设备；广播两台都收到；离线目标不误推；半行（无换行）不推、补齐换行后正常推、不重复消费
- **不刷屏**：手机连续发 5 次 HB 的 6.5 秒内**零状态推送**；静置 15 秒后**恰好 1 条**状态摘要且含统计信息；`QUIET` 后 16.5 秒**零推送**；`INFO` 立即回摘要
- **命令可读提示**：`[命令 #101] set_switch {"on":true} · 请回复：ACK 101（30 秒内）`，`ACK 101` 后 `commands.status=ok`
- **回归**：welcome、REG 改名、6 类短指令、HELP 三节、未知指令纠错、无换行单包 / 粘包 / 半包 / 非法 JSON、UDP 发现、CSV 导出

真实数据：`messages=37` / `inbox.jsonl=37` / `csv=37` 三者一致；`workbuddy_reply=3`；`commands_ok=1`；`summary.json` 中 `last_workbuddy_reply=[20:22:33] workbuddy → phone-01：半行测试`。

---

## 九·补　第 16 题要求逐项验收（v5 实测）

题目原文的每一条都单独跑过，脚本 `D:\ap\qt\_verify\acceptance.py`（Python 原生 socket，不依赖 Qt、不进交付工程），
时间线为「UDP 探测 → 双设备接入 → 平台自动下发命令 → CSV 导出 → 强制 RST 断线 → 重连 → 静默 60 秒」。

| # | 题目要求 | 实测动作 | 结果 | 证据 |
|---|---|---|---|---|
| 1 | 多客户端连接管理 | 两台 PC 进程同时接入，各自持有独立 socket 与路由表项 | 通过 | 设备列表出现 `pc-01` `pc-02`，`在线连接：2` |
| 2 | 数据收发 | 收：`register` / `telemetry` / `heartbeat` / `event` / `ack`；发：`command` / 状态摘要 / 推送 | 通过 | 底部统计条 `收 10 · 发 1`，日志页逐条可见 |
| 3 | 设备标识 | 连接即自动分配 `dev-<端口>`，发 `REG pc-01` 后改名并清理临时 ID | 通过 | 详情页 `pc-01`，无幽灵 `dev-xxxx` 残留 |
| 4 | 心跳检测 | 显式 `HB` 累计次数 + 60 秒静默判定 + 恢复告警 | 通过 | `pc-02` 心跳 7 次显示正常；`pc-01` 静默 67 秒后转橙「心跳超时」，`心跳正常 1 / 超时 1` |
| 5 | 消息列表 | 通信日志页全量报文 + 设备详情页该设备最近报文 | 通过 | 日志页 17 条记录，详情页 6 条 |
| 6 | 向指定设备发送命令并显示响应 | 下发 `set_switch` → 设备回 `ACK 101` → 状态里程碑变化 | 通过 | 命令记录 `seq=101 pc-01 set_switch 已应答`，`commands.status=ok` |
| 7 | 多个 PC 模拟客户端 / 本机多进程测试 | 两个独立进程连接 9000，另一进程连 9001 探测 | 通过 | `累计接入：3`（含一次重连） |
| 8 | 拓展·连接统计 | 累计接入、峰值并发、收 / 发计数 | 通过 | `累计接入：3 · 峰值：3`，底部统计条与总览页同步 |
| 9 | 拓展·广播发现 | UDP 9001 发 `{"msg_type":"discover"}` | 通过 | 收到 `discover_reply`（含 `tcp_port` / `udp_port`） |
| 10 | 拓展·断线重连 | `SO_LINGER=0` 强发 RST → 3.5 秒后重连并重新注册 | 通过 | 离线判定 → 恢复在线，`pc-02` 消息数由 3 涨到 11（重连报文正常计入） |
| 11 | 拓展·消息导出 | 点「导出 CSV」→ 弹出另存为对话框 → 选路径保存 → 读回文件 | 通过 | 中文路径 `...\报表_2026.csv` 正常落地 13 行（表头 + 12 条报文），与 `messages` 表一致；界面提示条回显该路径 |

> 第 10 项在 v5 之前是**假通过**：设备重连后序号从 1 重新计数，被「设备ID:序号」去重表当成重复包全部丢弃，
> 表现为重连后消息数不涨、心跳不刷新。已在 `DeviceRegistry::onMessage()` 里改为「序号回退即视为新一轮会话，
> 先清掉该设备的历史去重记录」，修复后重连报文全部正常计入。

---

## 十、打包与交付（对应 CO3-S1）

```bat
windeployqt --qmldir .\qml --release --compiler-runtime .\release\QtDeviceMonitor.exe
```

`.qml` 已编入 `resources.qrc`，`windeployqt --qmldir` 会自动扫描 Quick / Controls / Layouts 插件。确认带齐 `platforms\qwindows.dll`、`sqldrivers\qsqlite.dll` 后在**无 Qt PATH 的机器**实测双击启动。

---

## 十一、注意事项

- 9000 是裸 TCP 不是 HTTP；手机必须用 **TCP Client** 模式的调试 App
- PC 的 IP 会变：每次 `ipconfig` 查 WLAN IPv4，跳过 `169.254.*`；校园网若开 AP 隔离，改用手机热点
- 防火墙需允许 `QtDeviceMonitor.exe` 入站；公共网络配置文件也要勾上
- `monitor.db` 在**实际运行的 exe 同级**，不是固定路径；跑 `bin\` 版和 `release\` 版会各存一份
- 导出的 CSV 存在**你自己在另存为对话框里选的位置**，程序目录不落文件；发行目录保持干净
- v6 起不再生成 `bridge/` 目录，手机发 `WB` 会收到「通道未启用」（功能见第六章，已停用）
- 手机端**每发一条等回显再发下一条**（或 App 勾「发送追加换行」），日志最清楚
- 中文路径编译问题见第三章，用纯英文 junction 解决

---

## 十二、界面设计说明（v5 重做）

界面参考了同目录另一份 Swing 版聊天室的设计语言（浅灰底 + 白卡片 + 深蓝主色 + 深色日志区 + 底部统计条），
用 QML 重新实现，**没有引入任何图片资源或第三方控件**，全部靠 `Rectangle` / `Text` / `ListView` 手绘。

### 12.1 设计令牌

| 用途 | 取值 | 出现在 |
|---|---|---|
| 窗口底色 | `#f7fafc` | 页面背景 |
| 卡片 | `#ffffff` + 边框 `#d9e3ec` + 圆角 7px | 所有 `SectionCard` |
| 主色（标题 / 选中） | `#1b5e9c` | 顶栏标题、导航选中态、主按钮 |
| 次要文字 | `#5b6b7b` | 副标题、说明文字 |
| 深色报文区 | 底 `#101b26`，字 `#c8e0d0`，等宽 `Consolas` | 实时报文流、设备详情、日志页 |
| 报文配色 | 收 `#9fd8b8`（绿）/ 发 `#8fc4ea`（蓝）/ 告警 `#ff9b9b`（红） | 报文流与日志 |
| 底部统计条 | 底 `#eef4fa`，边框 `#d6e3f0`，字 `#29465e` | 窗口 footer |
| 状态灯 | 在线 `#1b7f4b` / 心跳超时 `#b9770e` / 离线 `#9aa8b5` | 设备列表与详情徽章 |
| 按钮 | 主 `#1b5e9c`、成功 `#1b7f4b`、描边 `#5b6b7b` | `FlatButton` |
| 字体 | 全局 Microsoft YaHei；报文区 Consolas | `main.cpp` 统一设置 |

### 12.2 四页结构

| 页面 | 关键内容 |
|---|---|
| **总览** | 4 张统计卡（在线设备 / 心跳超时 / 累计报文 / 告警）+ 在线设备列表 + 实时报文流 + 服务接入信息（TCP 端口、UDP 发现、心跳阈值、报文协议） |
| **设备列表** | 左列表（状态灯 + ID + 类型·链路·地址 + 消息数 + 心跳次数），右详情（10 个字段 + 该设备最近 30 条报文，900 ms 轻量刷新） |
| **命令下发** | 目标设备 / 命令 / 参数 → 下发；命令记录按 `pending / ok / timeout` 三色里程碑显示，附 `ACK <seq>` 一键复制模板 |
| **通信日志** | 过滤框 + 显示条数 + 导出 CSV（弹系统另存为，位置自选）；导出后日志区上方出现绿/红提示条（「已导出 N 条 → 你选的完整路径」+「打开所在文件夹」），5 秒后自动收起；深色表格按方向着色 |

### 12.3 截图

| 文件 | 内容 |
|---|---|
| `screenshots/01_overview.png` | 总览页：2 台设备在线，报文流含 `register / telemetry / heartbeat / event / command / ack` |
| `screenshots/02_devices_heartbeat.png` | 设备列表页：`pc-01` 静默 67 秒 → 橙色「心跳超时」，`pc-02` 持续心跳 → 绿色正常 |
| `screenshots/03_commands_ack.png` | 命令下发页：`seq=101 → pc-01 → 已应答`，模板 `ACK 101` |
| `screenshots/04_logs_export.png` | 通信日志页：12 条记录 + 导出成功提示条（条数 + 用户自选的落地路径 + 打开所在文件夹） |

### 12.4 自测用的命令行参数（不影响正常双击启动）

| 参数 | 作用 |
|---|---|
| `--shot=<png>` | 界面渲染完成后截图，写报告 / 自查界面用 |
| `--shot-delay=<ms>` | 截图前等待时间（默认 2500） |
| `--shot-tab=<0-3>` | 启动时定位到 总览 / 设备列表 / 命令下发 / 通信日志 |
| `--shot-exit` | 截完自动退出，便于脚本化批量出图 |
| `--auto-command=<id>` | 延时自动向该设备下发一条 `set_switch`，用于录制命令闭环演示 |
| `--auto-command-at=<ms>` | 上面那条命令的延时（默认 15000） |
| `--auto-export-at=<ms>` | 延时触发一次 CSV 导出到 exe 同级 `messages_export.csv`（固定路径，仅脚本验收用） |
| `--auto-save-to=<path>` | 延时导出到指定路径，等价于用户在另存为对话框里选了该文件（正常使用点按钮弹对话框） |

示例（生成命令页截图）：

```bat
QtDeviceMonitor.exe --shot-tab=2 --auto-command=pc-01 --auto-command-at=6000 ^
    --shot=D:\shot.png --shot-delay=10000 --shot-exit
```

