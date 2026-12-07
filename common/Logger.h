#pragma once

#include <QObject>
#include <QMutex>
#include <QString>
#include <QRunnable>

// ---------------------------------------------------------------------------
// 线程安全日志
//
// 服务器里 GUI 线程、每个客户端的 ClientHandler 线程、BroadcastDispatcher 线程
// 都会写日志。Logger 用 QMutex 保护共享状态，并把「写文件」这种慢 I/O 封装成
// QRunnable 丢进 QThreadPool 异步执行，网络线程只管 emit，不阻塞。
// ---------------------------------------------------------------------------

// 线程池任务：把一行日志追加写入文件（多个任务并发时由静态锁串行化文件写）
class LogTask : public QRunnable
{
public:
    LogTask(const QString &filePath, const QString &line);
    void run() override;

private:
    static QMutex s_fileMutex;
    QString m_filePath;
    QString m_line;
};

class Logger : public QObject
{
    Q_OBJECT
public:
    static Logger *instance();

    // 设置日志文件路径；为空则只输出到界面/终端，不落盘
    void setLogFile(const QString &path);
    QString logFilePath() const;

    // 任意线程均可调用（内部加锁）
    void log(const QString &level, const QString &msg);

    // 强制等待所有异步落盘任务结束（程序退出 / 测试收尾时用）
    void flush();

signals:
    // 连接到 GUI 的日志窗口（跨线程自动 QueuedConnection）
    void newLog(const QString &formattedLine);

private:
    Logger();
    mutable QMutex m_mutex;   // const 成员函数里也要加锁
    QString m_logFilePath;
};
