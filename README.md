# 多线程聊天室 · Qt 实验四

对应课程：**Qt 应用程序开发**（2026 年秋季）实验四「多线程程序设计」

一个完整、可直接导入 Qt Creator 运行的 **subdirs 项目**：`ChatServer`（服务器）+ `ChatClient`（客户端）
两个子项目，共用 `common/` 里的协议与日志源码。用 **QTcpServer / QTcpSocket** 实现客户机-服务器
模型，用 **Qt 多线程的两种实现方法 + QSemaphore 信号量 + QThreadPool 线程池** 实现并发，
消息用 **自定义长度前缀帧 + JSON** 传输。

- 开发者：**王鑫宇　学号：2024414300118**（已显示在两端界面）
- 环境：Qt **6.11.2**（本机实机编译验证：MinGW 13.1.0 64-bit + CMake 3.30 + Ninja），C++17；
  `find_package(Qt6 6.2)` 兼容 Qt 6.2 及以上（含 6.7.3）。qmake 与 CMake 两套构建均已实机编译通过。
- 交付状态：**已完成实机编译 + 实机运行验证**——自动化测试 **7/7 项通过**、
  独立 Python 端到端验证 **5/5 项通过**（见第六节）。

> 本文件是「项目说明」；要抄进实验报告的文字请直接看同目录的 **`实验报告填写素材.md`**。
> 老师发的 docx 模板请自行填写，本项目不改动它。

---

## 一、3 步跑起来

**方式 A：Qt Creator 导入（推荐，对应实验步骤「创建 subdirs 项目」）**

1. 打开 **Qt Creator** →「文件 / 打开文件或项目」→ 选择本文件夹的 **`MultiThreadChatRoom.pro`**（TEMPLATE = subdirs）。
2. 选择 **Desktop Qt 6.11.2 MinGW 64-bit** 套件，点「配置项目」。
3. 先构建并运行 **`ChatServer`**，再运行 **`ChatClient`**（可启动多个客户端实例，换不同昵称即可模拟多用户）。

> 也可以用根目录的 `CMakeLists.txt` 打开，同样是两个 target。

**方式 B：直接用已编译好的绿色版（不装 Qt Creator 也能跑）**

`build/` 目录里已用 `windeployqt` 部署好 Qt 运行时 DLL 与平台插件，直接双击：

| 双击 | 作用 |
|---|---|
| `build/ChatServer.exe` | 启动服务器，点「▶ 启动服务器」，默认端口 **8888** |
| `build/ChatClient.exe` | 启动一个客户端，填 `127.0.0.1` / `8888` / 昵称，点「连接」 |

想省掉手动点按钮（录测试视频时尤其方便）：

```bat
build\ChatServer.exe --auto-start 8888
```

**验证功能是否正常**（无需界面）：

```bat
build\ChatServer.exe --self-test
```

会用真实 TCP 连接跑完 7 项并发/异常测试并打印结果表。

---

## 二、目录结构

```
MultiThreadChatRoom/
├── MultiThreadChatRoom.pro         qmake subdirs 项目（Qt Creator 打开这个）
├── CMakeLists.txt                 Qt6 CMake 构建（AUTOMOC，命令行/CI 用）
├── .gitignore
├── README.md                      本文件
├── 实验报告填写素材.md            可抄进实验报告的文字（简答版 + 步骤 + 测试 + 总结）
├── common/                        服务器与客户端共用
│   ├── common.pri                 qmake 共享源码清单
│   ├── Protocol.h/.cpp            长度前缀帧编解码 + JSON 消息构造（解决粘包/半包）
│   └── Logger.h/.cpp              线程安全日志（QMutex）+ QThreadPool 异步落盘
├── ChatServer/
│   ├── ChatServer.pro / (见顶层 CMakeLists.txt)
│   ├── main.cpp                   入口：GUI / --self-test / --capture / --auto-start
│   ├── ServerWindow.h/.cpp        服务器界面：启动停止、在线列表、实时日志、统计
│   ├── ServerController.h/.cpp    业务中枢：QTcpServer 监听、用户表、登录/广播/私聊/退出
│   ├── ClientHandler.h/.cpp       每客户端一个独立线程（方法二：QObject + moveToThread）
│   ├── BroadcastDispatcher.h/.cpp 广播派发线程（方法一：QThread 子类化）+ QSemaphore 队列
│   ├── SelfTest.h/.cpp            7 项真实并发/异常自动化测试
├── ChatClient/
│   ├── ChatClient.pro
│   ├── main.cpp                   入口：GUI / --capture / --demo-name
│   ├── ClientWindow.h/.cpp        客户端界面：聊天区、在线列表、私聊、状态提示
│   └── ClientNetwork.h/.cpp       独立网络线程（moveToThread）：收发、解码、自动重连
├── screenshots/                   4 张程序自渲染的真实界面图（PNG，可直接放进报告）
│   ├── 01_服务器界面.png
│   ├── 02_客户端_Alice.png
│   ├── 03_客户端_Bob.png
│   └── 04_客户端_Carol.png
├── tools/
│   ├── verify_e2e.py              独立 Python 客户端，跨语言端到端验证脚本
│   ├── self_test_output.txt       --self-test 实机输出存档（7/7 通过）
│   ├── e2e_output.txt             端到端验证实机输出存档（5/5 通过）
│   ├── server_run.log             服务器完整运行日志（含各线程 ID，可直接引用）
│   └── git_log.txt                Git 提交历史完整存档（含 7 个实验步骤提交）
└── build/                         windeployqt 部署好的可直接运行程序
```

---

## 三、「文件 ↔ 新概念」对照表（写实验报告时直接引用）

| 实验要考察的概念 | 在哪个文件 | 具体体现 |
|---|---|---|
| 客户机-服务器模型 | `ChatServer/ServerController.cpp`、`ChatClient/ClientNetwork.cpp` | `QTcpServer::listen` 监听 / `QTcpSocket::connectToHost` 连接 |
| 获取底层 socket 描述符 | `ChatServer/ServerController.h` | `ChatTcpServer` 重写 `incomingConnection(qintptr)`，把描述符交给子线程 |
| **多线程方法一：QThread 子类化** | `ChatServer/BroadcastDispatcher.h/.cpp` | `class BroadcastDispatcher : public QThread`，重写 `run()` 跑广播派发循环 |
| **多线程方法二：moveToThread** | `ChatServer/ClientHandler.cpp`、`ChatClient/ClientNetwork.cpp` | `QObject` 无 parent + `moveToThread(thread)`，每客户端一条独立线程 |
| QTcpSocket 的线程亲和性 | `ClientHandler::start()`、`ClientNetwork::start()` | socket 在**所属线程内** `new` + `setSocketDescriptor`，不在主线程创建 |
| **信号量 QSemaphore 同步** | `BroadcastDispatcher.cpp` | 生产者 `enqueue()` 后 `release(1)`；消费者 `run()` 里 `acquire()` 阻塞等待，经典生产者-消费者 |
| 互斥保护共享数据 | `BroadcastDispatcher.cpp`、`common/Logger.cpp` | `QMutex` + `QMutexLocker` 保护任务队列；`LogTask` 用静态锁串行化文件写 |
| **线程池 QThreadPool + QRunnable**（选做） | `BroadcastDispatcher.cpp`、`common/Logger.cpp` | `EncodeTask : QRunnable` 并行编码 JSON 帧；`LogTask : QRunnable` 异步写日志 |
| 跨线程通信方式 | 全项目 | 信号槽 `Qt::QueuedConnection` + `QMetaObject::invokeMethod`，**绝不跨线程直接调用 socket** |
| 广播顺序保证 | `BroadcastDispatcher::emitFrame()` | 线程池并行编码会乱序，用递增 `seq` + 重排缓存按序放行，保证快发消息不乱序 |
| JSON 数据解析 | `common/Protocol.cpp` | `QJsonDocument::fromJson` / `QJsonObject`，构造 login / chat / private / userlist / notice |
| TCP 粘包 / 半包处理 | `common/Protocol.cpp` `FrameDecoder` | 4 字节大端长度头 + 缓冲区累积，一次 `readyRead` 解出多帧或半帧都正确 |
| 私聊（选做） | `ServerController::handlePrivate()` | 服务器按昵称查目标，只向发送者与目标两人投递 |
| 多客户端用户列表一致 | `ServerController::broadcastUserList()` | 登录/退出都重算列表并广播 `userlist`，所有客户端同步刷新 |
| 异常断开隔离 | `ServerController::removeClient()` | `disconnected` 信号清理会话，单个客户端崩溃不影响服务器与其他客户端 |
| 界面不卡死 | `ChatClient/ClientNetwork.*` | 网络 I/O 全在独立线程，GUI 线程只做显示 |
| 服务器启动/停止状态明确 | `ServerWindow::onStateChanged()` | 按钮、状态标签、监听地址、统计栏联动 |
| 连接失败 / 断线提示 | `ClientNetwork::onError/onDisconnected` | 中文提示 + 2 秒自动重连（可关闭） |

---

## 四、线程模型（AI 辅助开发要求里必须能讲清的三件事）

**1）每条线程承担什么任务**

| 线程 | 创建位置 | 职责 |
|---|---|---|
| 主线程 / GUI 线程 | 程序入口 | `QTcpServer` 监听、维护在线用户表、业务判断、界面刷新、日志显示 |
| 广播派发线程（1 条） | `BroadcastDispatcher : QThread` | 用 `QSemaphore` 消费广播队列，把编码任务提交线程池 |
| 客户端会话线程（每连接 1 条） | `ClientHandler` + `moveToThread` | 该客户端 socket 的 `readyRead`、帧解码、写回数据 |
| 客户端网络线程（每客户端 1 条） | `ClientNetwork` + `moveToThread` | 客户端连接、收发、重连 |
| QThreadPool 工作线程（系统管理） | `QThreadPool::globalInstance()` | 并行编码 JSON 帧、异步写日志文件 |

**2）对象属于哪个线程**

`QTcpSocket` 在**它所属的那条线程内**创建（`ClientHandler::start()` / `ClientNetwork::start()`），
因此 `read` / `write` 天然在同一线程执行。`ServerController` 的在线用户表只被主线程访问，
不需要额外加锁；派发队列、日志文件才用 `QMutex` 保护。

**3）跨线程怎么通信**

- 子线程 → 主线程：`frameReceived` / `clientDisconnected` 等信号，连接用 `Qt::QueuedConnection`。
- 主线程 → 子线程：`QMetaObject::invokeMethod(handler, "sendFrame", Qt::QueuedConnection, ...)`
  或 `forceClose`，把「写 socket」投递回 socket 所属线程执行。
- 线程池 → 主线程：`invokeMethod(dispatcher, "emitFrame", Qt::QueuedConnection, ...)`，
  再按 `seq` 重排后 `emit frameReady` 给主线程分发。

> 服务器日志格式为 `[时间][记录线程][级别] 内容`。工作线程的日志通过 `QueuedConnection`
> 汇总回主线程统一落盘，因此**前缀里的线程 ID 都是主线程**（如 `0x635c`）；
> 各工作线程**自己的 ID 写在消息正文的 `tid=` 字段**里。真实采集自 `tools/server_run.log`：
>
> ```
> [20:57:15.548][0x635c][SERVER] 服务器已启动，监听 169.254.133.112:12728
> [20:57:15.548][0x635c][THREAD] 广播派发线程启动 (QThread 子类化)，tid=0x6b40
> [20:57:15.725][0x635c][SESSION] 客户端 #1 处理线程启动 (moveToThread)，tid=0x3e38
> [20:57:15.743][0x635c][SESSION] 客户端 #2 处理线程启动 (moveToThread)，tid=0x74e0
> [20:57:15.758][0x635c][SESSION] 客户端 #3 处理线程启动 (moveToThread)，tid=0x7088
> ```
>
> 可以看到：1 条派发线程 + 3 条互不相同的客户端会话线程，线程分工一目了然。

---

## 五、功能清单（对应实验内容）

| 要求 | 实现位置 | 说明 |
|---|---|---|
| 客户机-服务器模型 | 全项目 | `QTcpServer` + `QTcpSocket`，JSON 消息协议 |
| 客户消息广播到所有成员 | `ServerController::handleChat` | 一次广播，全部在线客户端各收到且只收到 1 份 |
| 私聊经服务器中转（选做） | `handlePrivate` | 目标不在线时给发送者明确提示 |
| 线程池提高并发（选做） | `EncodeTask` / `LogTask` | QThreadPool + QRunnable |
| 界面自行优化 | `ServerWindow` / `ClientWindow` | 浅色主题、状态色、在线列表、聊天区、统计栏、学号姓名上墙 |
| 服务器启动/停止状态明确 | `onStateChanged` | 按钮文字、颜色、状态标签、监听地址实时联动 |
| 连接失败 / 服务器断开提示 | `ClientNetwork` | 中文提示 + 自动重连 |
| 多客户端加入/退出列表一致 | `broadcastUserList` | 每次成员变化广播完整列表 |
| 广播不重复不遗漏 | `BroadcastDispatcher` | 单队列 + 按序投递，T2/T6 已验证 |
| 某客户端异常退出不拖垮服务器 | `removeClient` | 会话隔离、线程回收，T5 已验证 |
| 收发过程界面不卡死 | 网络线程分离 | 连续快发 60 条界面仍可操作 |

---

## 六、测试结果（全部为实机运行采集，非手写）

### 6.1 自动化测试 `ChatServer.exe --self-test` → **7 / 7 项通过**

真实 TCP 连接、真实多线程服务器，端口由系统自动分配。完整输出见 `tools/self_test_output.txt`。

| 编号 | 测试内容 | 实测结果 |
|---|---|---|
| T1 | 3 个客户端同时登录 | welcome 各 1 次；列表 `[Alice, Bob, Carol]`，**三端一致** |
| T2 | 广播不重不漏 | Alice/Bob/Carol 各 **1 条**，正文一致 |
| T3 | 私聊仅双方可见（选做） | Bob=1、Carol=1、**Alice=0** |
| T4 | 客户端主动退出 | 剩余 `[Alice, Bob]`，两端一致 |
| T5 | 客户端异常断开（abort） | 服务器存活，列表收敛为 `[Alice, Bob]`，后续广播仍送达 |
| T6 | 连续快发 60 条 | Bob 实收 **60 条**，序号 1..60 **全部正确** |
| T7 | 服务器停止→重启 | 新客户端 Eve 重新登录成功 |

> 连续运行 3 次，均为 **7/7 通过**，并发表现稳定。

### 6.2 独立 Python 客户端端到端验证 → **5 / 5 项通过**

`tools/verify_e2e.py` 用 Python 标准库 socket 实现同一套帧协议，连接真实运行的
`ChatServer.exe --auto-start 18888`，从**非 Qt 的第三方视角**交叉验证协议互通：
3 客户端登录、广播、私聊、连续快发 50 条、异常断开，全部通过。
输出见 `tools/e2e_output.txt`。

### 6.3 构建验证

| 构建方式 | 结果 |
|---|---|
| CMake + Ninja + MinGW 13.1.0 | 19/19 构建步骤通过，生成 `ChatServer.exe` / `ChatClient.exe` |
| qmake subdirs + mingw32-make | 两个子项目均编译通过，qmake 版 `--self-test` 同样 7/7 通过 |

---

## 七、AI 辅助开发过程（报告里选 1 个有代表性的写）

**问题**：连续快速发送广播消息时，如何既利用线程池并行编码、又保证消息不乱序？

**提示词**：「Qt 聊天室服务器用 QThreadPool 并行把 JSON 编码成帧后广播，如何保证
多线程编码完成后仍按发送顺序投递给所有客户端？」

**AI 方案**：给每个广播任务分配递增序号，编码完成后在主线程用有序缓存按序号重排再统一投递。

**并发/运行验证**：`--self-test` 的 T6 让一个客户端连发 60 条带序号的消息，
检查另一个客户端收到的条数与 `FAST-1 … FAST-60` 顺序。

**发现的问题**：线程池并行编码时，完成顺序与入队顺序不同，若不重排会出现消息顺序偏差。

**自己的修改**：在 `BroadcastDispatcher::emitFrame()` 里用 `QMap<quint64, ...>` 做
乱序缓存，只有等到 `m_expectedSeq` 对应的结果到达才连续放行，从而同时保留线程池的
并行编码能力和广播的严格顺序。修改后 60 条全部按序到达。

---

## 八、Git 提交历史

按实验步骤做了 **7 次核心提交**（步骤 1–7），另有文档与存档维护提交，
`tools/git_log.txt` 是导出的历史存档，录视频时直接展示 `git log --oneline`
即可（以命令实际输出为准）。

**已推送到 GitHub**：本实验成果位于仓库 `https://github.com/jhinih/QT` 的**独立分支
`exp4`**，与 `main` / `exp1` / `exp2` / `exp3` 各分支的历史完全独立、互不影响
（该分支根提交无父提交）。本地 `exp4` 分支已追踪 `origin/exp4`（SSH 443 通道）。
在线查看提交历史：`https://github.com/jhinih/QT/commits/exp4`。

7 个步骤提交依次为：

```
e5890ed  步骤7: 增加7项并发/异常自动化测试、端到端验证脚本与界面截图
0d0a8e6  步骤6: 完成客户端(独立网络线程、JSON解析、私聊、自动重连、界面)
3e2825b  步骤5: 完成服务器界面与启动/停止状态、日志窗口
900237f  步骤4: 实现QTcpServer监听、JSON解析、广播/私聊/用户列表与断线隔离
d748c65  步骤3: 实现两种Qt多线程方法(QThread子类化+moveToThread)与QSemaphore生产者消费者
01b36b2  步骤2: 实现长度前缀帧协议与JSON消息(解决TCP粘包半包),线程池日志
3d4bb90  步骤1: 创建 subdirs 项目骨架(ChatServer/ChatClient)与双构建配置
```

---

## 九、录制测试视频的建议顺序

1. 展示 `git log --oneline`（多条提交，其中 7 条对应实验步骤，以实际输出为准），
   再打开 `https://github.com/jhinih/QT/commits/exp4` 展示线上独立分支的提交历史。
2. 运行 `build/ChatServer.exe --auto-start 8888`，界面显示「● 运行中」。
3. 依次打开 3 个 `build/ChatClient.exe`，分别用 Alice / Bob / Carol 登录，
   展示三端在线列表都是 3 人。
4. Alice 发一条广播 → 三个窗口同时收到且只有一条。
5. Bob 选 Carol 发私聊 → 只有 Bob / Carol 窗口可见。
6. 让 Carol 点「断开」，或直接关闭一个客户端窗口 → 其余窗口列表变为 2 人。
7. 关闭服务器窗口 → 客户端出现「连接已断开 / 自动重连」提示；重启服务器后自动重连成功。
8. 附：`build/ChatServer.exe --self-test` 的 7/7 结果表可作为并发/异常测试的补充证据。
