#include "workerthread.h"

#include "serverworker.h"

WorkerThread::WorkerThread(qintptr socketDescriptor, QObject *parent)
    : QThread(parent)
    , m_socketDescriptor(socketDescriptor)
{
}

WorkerThread::~WorkerThread()
{
    // 对象析构时线程可能还在跑（比如程序直接退出），先礼后兵
    requestInterruption();
    quit();
    wait(3000);
}

void WorkerThread::run()
{
    // 这里已经是新线程：worker 和它的 QTcpSocket 都"出生"在本线程，
    // 因此这个 socket 的所有读写都发生在本线程，天然线程安全。
    m_worker = new ServerWorker();
    m_worker->setSocketDescriptor(m_socketDescriptor);

    // 交给主线程（ChatServer）去 connect 信号；连接建立后再由主线程
    // 通过 QueuedConnection 调用 start()，保证不会漏掉最先到达的数据。
    emit workerCreated(m_worker);

    exec(); // 进入本线程事件循环，处理 readyRead / disconnected

    delete m_worker;
    m_worker = nullptr;
}
