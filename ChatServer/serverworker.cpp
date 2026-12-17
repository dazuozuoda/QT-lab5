#include "serverworker.h"

#include "protocol.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonParseError>

ServerWorker::ServerWorker(QObject *parent)
    : QObject(parent)
{
    // 注意：QTcpSocket 以 this 为父对象，所以它和 ServerWorker 同属一个线程。
    // 本构造函数应该在"将来运行它的那个线程"里被调用（WorkerThread::run 里）。
    m_socket = new QTcpSocket(this);
}

ServerWorker::~ServerWorker()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
    }
}

bool ServerWorker::setSocketDescriptor(qintptr socketDescriptor)
{
    const bool ok = m_socket->setSocketDescriptor(socketDescriptor);
    if (!ok)
        qWarning() << "setSocketDescriptor failed:" << m_socket->errorString();
    return ok;
}

void ServerWorker::start()
{
    if (m_started)
        return;
    m_started = true;

    // 连接只建立一次，避免重复 readyRead 导致重复解析
    connect(m_socket, &QTcpSocket::readyRead, this, &ServerWorker::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ServerWorker::onDisconnected);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ServerWorker::onSocketError);

    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        // setSocketDescriptor 失败，或者对端在 start() 之前就断了
        emit disconnectedFromClient(this);
        return;
    }

    // 有可能在 start() 之前数据就已经到了缓冲区里
    if (m_socket->bytesAvailable() > 0)
        onReadyRead();
}

void ServerWorker::onReadyRead()
{
    QDataStream stream(m_socket);
    stream.setVersion(QDataStream::Qt_5_12);

    // 一次 readyRead 里可能有多条消息（粘包），循环取完
    for (;;) {
        stream.startTransaction();

        QByteArray payload;
        stream >> payload;

        if (!stream.commitTransaction())
            break; // 数据还没收全，等下一次 readyRead

        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
        if (!doc.isObject()) {
            emit logMessage(QStringLiteral("收到非法 JSON：%1")
                                .arg(parseError.errorString()));
            continue;
        }

        emit jsonReceived(this, doc.object());
    }
}

void ServerWorker::onDisconnected()
{
    emit disconnectedFromClient(this);
}

void ServerWorker::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    qWarning() << "socket error:" << m_socket->errorString();
}

void ServerWorker::sendJson(const QJsonObject &obj)
{
    if (!Chat::writeObject(m_socket, obj))
        qWarning() << "sendJson failed:" << m_socket->errorString();
}

void ServerWorker::sendMessage(const QString &text, const QString &type)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), type);
    obj.insert(QStringLiteral("text"), text);
    sendJson(obj);
}
