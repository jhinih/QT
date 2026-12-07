#pragma once

#include <QObject>
#include <QThread>
#include <QMutex>
#include <QSemaphore>
#include <QQueue>
#include <QJsonObject>
#include <QByteArray>
#include <QList>
#include <QMap>
#include <QPair>
#include <atomic>

#include "Protocol.h"

// ---------------------------------------------------------------------------
// 方法一：继承 QThread、重写 run()（Qt 多线程的第一种实现方法）
//
// BroadcastDispatcher 是「广播派发线程」：
//   服务器主线程收到消息（生产者）→ enqueue() 放入队列并 release 信号量
//   派发线程 run() 里 acquire() 阻塞等待（消费者）→ 取出任务 → 交给线程池编码
//
// 这是操作系统里经典的「生产者-消费者」同步问题，用 QSemaphore 控制队列中的
// 任务数量，QMutex 保证队列的互斥访问。QSemaphore 初值为 0，队列空时 acquire()
// 阻塞，不占用 CPU；每入队一个任务 release(1)，精确唤醒一次消费。
// ---------------------------------------------------------------------------

struct BroadcastJob {
    quint64        seq = 0;   // 递增序号：线程池并行编码后据此重排，保证广播顺序
    QList<quint64> targets;   // 目标客户端 id 列表（空 = 广播给全部在线用户）
    QJsonObject    payload;   // 待发送的 JSON 消息
};

class BroadcastDispatcher : public QThread
{
    Q_OBJECT
public:
    explicit BroadcastDispatcher(QObject *parent = nullptr);
    ~BroadcastDispatcher() override;

    // 生产者接口：任意线程可调用，线程安全
    void enqueue(const QList<quint64> &targets, const QJsonObject &payload);
    void enqueueBroadcast(const QJsonObject &payload) { enqueue(QList<quint64>(), payload); }

    void requestStop();

public slots:
    // 线程池编码完成后通过 QueuedConnection 回到主线程；
    // 按 seq 重排后再发信号，保证「先入队的消息先广播」
    void emitFrame(quint64 seq, const QList<quint64> &targets, const QByteArray &frame);

signals:
    // 派发线程 → 服务器主线程（QueuedConnection），由主线程写各客户端 socket
    void frameReady(const QList<quint64> &targets, const QByteArray &frame);
    // 日志（跨线程）
    void logLine(const QString &level, const QString &msg);

protected:
    void run() override;

private:
    QQueue<BroadcastJob> m_queue;
    QMutex               m_queueMutex;
    QSemaphore           m_semaphore{0};   // 队列中待处理任务数
    std::atomic<bool>    m_running{false};

    quint64 m_nextSeq = 0;                 // 入队时分配（生产者侧，受 m_queueMutex 保护）
    quint64 m_expectedSeq = 0;             // 下一个应当发出的序号（仅主线程访问）
    QMap<quint64, QPair<QList<quint64>, QByteArray>> m_reorder;  // 乱序到达的编码结果
};
