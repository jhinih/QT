#pragma once

// 命令行自动化测试入口：
//   ChatServer.exe --self-test
// 用真实 QTcpSocket 连接真实 QTcpServer，驱动多客户端并发与异常场景，
// 逐项打印 [PASS] 与实测数字，供实验报告「测试结果」直接引用。
int runServerSelfTest(int argc, char *argv[]);
