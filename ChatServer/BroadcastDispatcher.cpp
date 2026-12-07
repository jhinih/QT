#include "BroadcastDispatcher.h"

#include <QThreadPool>
#include <QMetaObject>
#include <QPointer>

// ---------------------------------------------------------------------------
// 线程池任务：把 JSON 编码成「4 字节长度 + JSON」帧
// QThreadPool + QRunnable 是选做要求里的「线程池技术」：
// 每条广播消息的编码工作交给线程池并行完成，不阻塞派发线程和 GUI 线程。
// 编码结果带回入队时分配的 seq，供主线程按序投递。
// ---------------------------------------------------------------------------
class EncodeTask : public QRunnable
{
public:
    EncodeTask(BroadcastDispatcher *owner, quint64 seq,
               const QList<quint64> &targets, const QJsonObject &payload)
        : m_owner(owner), m_seq(seq), m_targets(targets), m_payload(payload)
    {
        setAutoDelete(true);
    }

    void run() override
    {
        const QByteArray frame = Protocol::encode(m_payload);
        if (m_owner) {
            // 派发线程 → 服务器主线程：QueuedConnection，安全跨线程
            QMetaObject::invokeMethod(m_owner, "emitFrame", Qt::QueuedConnection,
                                      Q_ARG(quint64, m_seq),
                                      Q_ARG(QList<quint64>, m_targets),
                                      Q_ARG(QByteArray, frame));
        }
    }

private:
    QPointer<BroadcastDispatcher> m_owner;
    quint64                       m_seq;
    QList<quint64>                m_targets;
    QJsonObject                   m_payload;
};

BroadcastDispatcher::BroadcastDispatcher(QObject *parent)
    : QThread(parent)
{
}

BroadcastDispatcher::~BroadcastDispatcher()
{
    requestStop();
    wait(2000);
}

void BroadcastDispatcher::enqueue(const QList<quint64> &targets, const QJsonObject &payload)
{
    {
        QMutexLocker locker(&m_queueMutex);
        BroadcastJob job;
        job.seq = m_nextSeq++;        // 分配递增序号，与入队顺序一致
        job.targets = targets;
        job.payload = payload;
        m_queue.enqueue(job);
    }
    m_semaphore.release(1);      // 生产者：唤醒一个等待中的消费者
    emit logLine(QStringLiteral("DISPATCH"),
                 QStringLiteral("入队广播任务，当前队列深度=%1").arg(m_semaphore.available()));
}

void BroadcastDispatcher::emitFrame(quint64 seq, const QList<quint64> &targets,
                                    const QByteArray &frame)
{
    // 该方法只在主线程被 QueuedConnection 调用，m_reorder 无需加锁。
    // 线程池并行编码导致完成顺序可能乱序，这里按 seq 重排后连续放行，
    // 保证「连续快速发送」时广播消息严格有序、不重不漏。
    m_reorder.insert(seq, qMakePair(targets, frame));
    for (;;) {
        auto it = m_reorder.find(m_expectedSeq);
        if (it == m_reorder.end())
            break;
        emit frameReady(it.value().first, it.value().second);
        m_reorder.erase(it);
        ++m_expectedSeq;
    }
}

void BroadcastDispatcher::requestStop()
{
    m_running.store(false);
    m_semaphore.release(1);      // 唤醒可能阻塞在 acquire() 的 run()
}

void BroadcastDispatcher::run()
{
    m_running.store(true);
    emit logLine(QStringLiteral("THREAD"),
                 QStringLiteral("广播派发线程启动 (QThread 子类化)，tid=0x%1")
                     .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16));

    while (m_running.load()) {
        m_semaphore.acquire();   // 消费者：队列空时阻塞，不忙等
        if (!m_running.load())
            break;

        BroadcastJob job;
        {
            QMutexLocker locker(&m_queueMutex);
            if (m_queue.isEmpty())
                continue;
            job = m_queue.dequeue();
        }
        // 编码工作交给线程池（QRunnable），派发线程继续消费下一条
        QThreadPool::globalInstance()->start(new EncodeTask(this, job.seq, job.targets, job.payload));
    }

    // 等待所有编码任务收尾，避免程序退出时丢帧
    QThreadPool::globalInstance()->waitForDone();
    emit logLine(QStringLiteral("THREAD"), QStringLiteral("广播派发线程退出"));
}
