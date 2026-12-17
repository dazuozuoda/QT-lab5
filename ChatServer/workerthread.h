#ifndef WORKERTHREAD_H
#define WORKERTHREAD_H

#include <QThread>
#include <QtGlobal>

class ServerWorker;

// ---------------------------------------------------------------------------
// 多线程实现方法一：继承 QThread，重写 run()
//
// 一个 WorkerThread 负责一个客户端连接：
//   run() 在新线程里创建 ServerWorker（连同它的 QTcpSocket）
//   -> 发 workerCreated 让 ChatServer 在主线程接好信号
//   -> exec() 进入本线程的事件循环，readyRead 等信号在本线程里处理
//   -> 客户端断开后 ChatServer 调 quit()，run() 收尾并 delete worker
// ---------------------------------------------------------------------------
class WorkerThread : public QThread
{
    Q_OBJECT
public:
    explicit WorkerThread(qintptr socketDescriptor, QObject *parent = nullptr);
    ~WorkerThread() override;

signals:
    void workerCreated(ServerWorker *worker);

protected:
    void run() override;

private:
    qintptr m_socketDescriptor;
    ServerWorker *m_worker = nullptr;
};

#endif // WORKERTHREAD_H
