#include "chatserver.h"

#include "protocol.h"
#include "serverworker.h"
#include "workerthread.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QThread>

ChatServer::ChatServer(int maxClients, QObject *parent)
    : QTcpServer(parent)
    , m_slots(maxClients)
    , m_maxClients(maxClients)
{
}

ChatServer::~ChatServer()
{
    stopServer();
}

QString ChatServer::threadModeName(ThreadMode mode)
{
    switch (mode) {
    case ThreadMode::NoThread:
        return QStringLiteral("单线程(NoThread)");
    case ThreadMode::ThreadSubclass:
        return QStringLiteral("继承QThread(ThreadSubclass)");
    case ThreadMode::MoveToThread:
        return QStringLiteral("moveToThread");
    }
    return QStringLiteral("未知");
}

QStringList ChatServer::userNames() const
{
    QStringList names;
    for (ServerWorker *worker : m_clients) {
        if (!worker->userName().isEmpty())
            names.append(worker->userName());
    }
    return names;
}

// ---------------------------------------------------------------------------
// 有客户端连进来：QTcpServer 把"裸 socket 描述符"交给我们
// ---------------------------------------------------------------------------
void ChatServer::incomingConnection(qintptr socketDescriptor)
{
    // 信号量：限制同时在线人数，超出的直接拒绝（跨线程的经典同步用法）
    if (!m_slots.tryAcquire(1)) {
        rejectClient(socketDescriptor, QStringLiteral("服务器已满（上限 %1 人），请稍后再试")
                                          .arg(m_maxClients));
        return;
    }

    if (m_threadMode == ThreadMode::NoThread) {
        auto *worker = new ServerWorker(this);
        if (!worker->setSocketDescriptor(socketDescriptor)) {
            worker->deleteLater();
            m_slots.release(1);
            return;
        }
        attachWorker(worker, nullptr);
        worker->start(); // 与 ChatServer 同线程，直接调用即可
        return;
    }

    if (m_threadMode == ThreadMode::ThreadSubclass) {
        auto *thread = new WorkerThread(socketDescriptor, this);
        connect(thread, &WorkerThread::workerCreated, this, &ChatServer::onWorkerCreated);
        connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
        return;
    }

    // MoveToThread：worker 先创建（此时还在主线程），再整体搬到新线程
    auto *worker = new ServerWorker();
    auto *thread = new QThread(this);
    worker->moveToThread(thread);

    const qintptr descriptor = socketDescriptor;
    connect(thread, &QThread::started, worker, [worker, descriptor]() {
        // 这个 lambda 运行在 worker 线程里，socket 的"出生地"就是它
        worker->setSocketDescriptor(descriptor);
        worker->start();
    });
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);

    attachWorker(worker, thread);
    thread->start();
}

void ChatServer::onWorkerCreated(ServerWorker *worker)
{
    auto *thread = qobject_cast<WorkerThread *>(sender());
    attachWorker(worker, thread);

    // 让 worker 在自己的线程里开始收发（QueuedConnection 保证跨线程安全）
    QMetaObject::invokeMethod(worker, "start", Qt::QueuedConnection);
}

void ChatServer::attachWorker(ServerWorker *worker, QThread *thread)
{
    m_clients.append(worker);
    m_threads.insert(worker, thread);

    connect(worker, &ServerWorker::logMessage, this, &ChatServer::logMessage);
    connect(worker, &ServerWorker::jsonReceived, this, &ChatServer::onJsonReceived);
    connect(worker, &ServerWorker::disconnectedFromClient, this, &ChatServer::onClientDisconnected);

    emit logMessage(QStringLiteral("[连接] 新客户端接入，当前连接数 %1").arg(m_clients.size()));
    emit clientCountChanged(m_clients.size());
}

// ---------------------------------------------------------------------------
// 收到一条 JSON：按 type 分发
// ---------------------------------------------------------------------------
void ChatServer::onJsonReceived(ServerWorker *sender, const QJsonObject &doc)
{
    const QJsonValue typeValue = doc.value(QStringLiteral("type"));
    if (!typeValue.isString())
        return;
    const QString type = typeValue.toString();

    // ---------------- 聊天消息：广播给所有人（包括发送者自己） ----------------
    if (type.compare(QLatin1String(Chat::type::Message), Qt::CaseInsensitive) == 0) {
        if (sender->userName().isEmpty()) {
            sender->sendMessage(QStringLiteral("请先登录再发言"), Chat::type::Error);
            return;
        }

        const QString text = doc.value(QStringLiteral("text")).toString().trimmed();
        if (text.isEmpty())
            return;

        QJsonObject message;
        message.insert(QStringLiteral("type"), Chat::type::Message);
        message.insert(QStringLiteral("sender"), sender->userName());
        message.insert(QStringLiteral("text"), text);
        broadcast(message);
        emit logMessage(QStringLiteral("[广播] %1: %2").arg(sender->userName(), text));
        return;
    }

    // ------------------------------- 登录 ------------------------------------
    if (type.compare(QLatin1String(Chat::type::Login), Qt::CaseInsensitive) == 0) {
        const QString name = doc.value(QStringLiteral("username")).toString().trimmed();
        if (name.isEmpty()) {
            sender->sendMessage(QStringLiteral("昵称不能为空"), Chat::type::Error);
            return;
        }
        if (findWorkerByName(name) && findWorkerByName(name) != sender) {
            sender->sendMessage(QStringLiteral("昵称 \"%1\" 已被占用").arg(name), Chat::type::Error);
            return;
        }

        sender->setUserName(name);
        emit logMessage(QStringLiteral("[登录] %1 加入聊天室").arg(name));

        QJsonObject joined;
        joined.insert(QStringLiteral("type"), Chat::type::NewUser);
        joined.insert(QStringLiteral("username"), name);
        broadcast(joined);

        broadcastUserList();
        return;
    }

    // ------------------------------ 私聊（选做） ------------------------------
    if (type.compare(QLatin1String(Chat::type::Private), Qt::CaseInsensitive) == 0) {
        const QString to = doc.value(QStringLiteral("to")).toString().trimmed();
        const QString text = doc.value(QStringLiteral("text")).toString().trimmed();
        if (to.isEmpty() || text.isEmpty())
            return;

        ServerWorker *target = findWorkerByName(to);
        if (!target) {
            sender->sendMessage(QStringLiteral("用户 \"%1\" 不在线").arg(to), Chat::type::Error);
            return;
        }

        QJsonObject message;
        message.insert(QStringLiteral("type"), Chat::type::Private);
        message.insert(QStringLiteral("sender"), sender->userName());
        message.insert(QStringLiteral("text"), text);
        target->sendJson(message);

        // 发送者自己也回显一条，方便确认已发出
        QJsonObject echo = message;
        echo.insert(QStringLiteral("sender"), QStringLiteral("我 → %1").arg(to));
        sender->sendJson(echo);

        emit logMessage(QStringLiteral("[私聊] %1 -> %2: %3")
                            .arg(sender->userName(), to, text));
        return;
    }
}

// ---------------------------------------------------------------------------
// 客户端断开：清理 + 广播
// ---------------------------------------------------------------------------
void ChatServer::onClientDisconnected(ServerWorker *sender)
{
    if (!m_clients.removeOne(sender))
        return; // 已经处理过，避免重复

    const QString name = sender->userName();
    QThread *thread = m_threads.take(sender);

    if (thread) {
        thread->quit();
        // worker 由各自线程负责 delete（WorkerThread::run / finished->deleteLater）
    } else {
        sender->deleteLater();
    }

    if (!name.isEmpty()) {
        QJsonObject left;
        left.insert(QStringLiteral("type"), Chat::type::UserDisconnected);
        left.insert(QStringLiteral("username"), name);
        broadcast(left);

        broadcastUserList();
        emit logMessage(QStringLiteral("[退出] %1 离开聊天室").arg(name));
    } else {
        emit logMessage(QStringLiteral("[退出] 一个未登录的连接断开"));
    }

    emit clientCountChanged(m_clients.size());
    m_slots.release(1);
}

// ---------------------------------------------------------------------------
// 工具函数
// ---------------------------------------------------------------------------
void ChatServer::broadcast(const QJsonObject &message)
{
    for (ServerWorker *worker : m_clients) {
        if (worker->socket() && worker->socket()->state() == QAbstractSocket::ConnectedState)
            worker->sendJson(message);
    }
}

void ChatServer::broadcastUserList()
{
    QJsonArray array;
    for (const QString &name : userNames())
        array.append(name);

    QJsonObject message;
    message.insert(QStringLiteral("type"), Chat::type::UserList);
    message.insert(QStringLiteral("userlist"), array);
    broadcast(message);
}

void ChatServer::rejectClient(qintptr socketDescriptor, const QString &reason)
{
    // 用一个临时 socket 把"拒绝原因"告诉对方，然后立刻断开
    QTcpSocket socket;
    if (socket.setSocketDescriptor(socketDescriptor)) {
        QJsonObject message;
        message.insert(QStringLiteral("type"), Chat::type::Error);
        message.insert(QStringLiteral("text"), reason);
        Chat::writeObject(&socket, message);

        socket.waitForBytesWritten(1000);
        socket.disconnectFromHost();
        if (socket.state() != QAbstractSocket::UnconnectedState)
            socket.waitForDisconnected(1000);
    }
    emit logMessage(QStringLiteral("[拒绝] 连接数已满：%1").arg(reason));
}

ServerWorker *ChatServer::findWorkerByName(const QString &userName) const
{
    for (ServerWorker *worker : m_clients) {
        if (worker->userName() == userName)
            return worker;
    }
    return nullptr;
}

void ChatServer::stopServer()
{
    if (isListening())
        close();

    const auto clients = m_clients;
    m_clients.clear();

    for (ServerWorker *worker : clients) {
        QThread *thread = m_threads.take(worker);
        if (thread) {
            thread->quit();
            thread->wait(2000);
        } else {
            delete worker;
        }
    }
    m_threads.clear();
}
