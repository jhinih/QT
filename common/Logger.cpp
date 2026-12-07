#include "Logger.h"

#include <QDateTime>
#include <QFile>
#include <QTextStream>
#include <QThread>
#include <QThreadPool>

QMutex LogTask::s_fileMutex;

LogTask::LogTask(const QString &filePath, const QString &line)
    : m_filePath(filePath), m_line(line)
{
    setAutoDelete(true);
}

void LogTask::run()
{
    QMutexLocker locker(&s_fileMutex);   // 多个线程池任务并发写同一文件，串行化
    QFile f(m_filePath);
    if (!f.open(QIODevice::Append | QIODevice::Text))
        return;
    QTextStream out(&f);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    out.setEncoding(QStringConverter::Utf8);
#else
    out.setCodec("UTF-8");
#endif
    out << m_line << '\n';
    f.close();
}

Logger::Logger() : QObject(nullptr) {}

Logger *Logger::instance()
{
    static Logger s_instance;
    return &s_instance;
}

void Logger::setLogFile(const QString &path)
{
    QMutexLocker locker(&m_mutex);
    m_logFilePath = path;
    if (!path.isEmpty()) {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            f.close();   // 每次启动清空旧日志
    }
}

QString Logger::logFilePath() const
{
    QMutexLocker locker(&m_mutex);
    return m_logFilePath;
}

void Logger::log(const QString &level, const QString &msg)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    const QString tid = QStringLiteral("0x%1")
                            .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()), 0, 16);
    const QString line = QStringLiteral("[%1][%2][%3] %4").arg(ts, tid, level, msg);

    QString path;
    {
        QMutexLocker locker(&m_mutex);
        path = m_logFilePath;
    }

    emit newLog(line);                    // 界面显示（跨线程 QueuedConnection）

    if (!path.isEmpty())
        QThreadPool::globalInstance()->start(new LogTask(path, line));  // 线程池异步落盘
}

void Logger::flush()
{
    QThreadPool::globalInstance()->waitForDone();
}
