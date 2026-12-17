#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <QHash>
#include <QJsonObject>
#include <QSemaphore>
#include <QStringList>
#include <QTcpServer>
#include <QVector>

class ServerWorker;
class QThread;

// ---------------------------------------------------------------------------
// ChatServer：只负责"监听 + 连接管理 + 消息路由"三件事
//   - 新连接：按所选线程模式创建 ServerWorker（每连接一个线程）
//   - 收到 JSON：login / message / private 三类，转发或广播
//   - 断开：把用户从在线列表移除，广播 userdisconnected + 最新 userlist
//
// 三种线程模式（实验报告里"两种实现方法"的对比素材）：
//   NoThread       : 老师视频里的写法，所有 socket 都在主线程（事件驱动）
//   ThreadSubclass : 方法一 —— 继承 QThread，run() 里创建 worker
//   MoveToThread   : 方法二 —— QObject::moveToThread()，worker 类完全复用
// ---------------------------------------------------------------------------
class ChatServer : public QTcpServer
{
    Q_OBJECT
public:
    enum class ThreadMode {
        NoThread,
        ThreadSubclass,
        MoveToThread
    };
    Q_ENUM(ThreadMode)

    explicit ChatServer(int maxClients = 100, QObject *parent = nullptr);
    ~ChatServer() override;

    void setThreadMode(ThreadMode mode) { m_threadMode = mode; }
    ThreadMode threadMode() const { return m_threadMode; }
    static QString threadModeName(ThreadMode mode);

    int maxClients() const { return m_maxClients; }
    int clientCount() const { return m_clients.size(); }
    QStringList userNames() const;

    void stopServer();

signals:
    void logMessage(const QString &msg);
    void clientCountChanged(int count);

protected:
    void incomingConnection(qintptr socketDescriptor) override;

private slots:
    void onWorkerCreated(ServerWorker *worker);
    void onJsonReceived(ServerWorker *sender, const QJsonObject &doc);
    void onClientDisconnected(ServerWorker *sender);

private:
    void attachWorker(ServerWorker *worker, QThread *thread);
    void broadcast(const QJsonObject &message);
    void broadcastUserList();
    void rejectClient(qintptr socketDescriptor, const QString &reason);
    ServerWorker *findWorkerByName(const QString &userName) const;

    ThreadMode m_threadMode = ThreadMode::ThreadSubclass;
    QVector<ServerWorker *> m_clients;
    QHash<ServerWorker *, QThread *> m_threads;
    QSemaphore m_slots;
    int m_maxClients = 100;
};

#endif // CHATSERVER_H
