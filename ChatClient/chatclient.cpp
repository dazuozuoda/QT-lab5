#include "chatclient.h"

#include "protocol.h"

#include <QDataStream>
#include <QJsonDocument>
#include <QJsonParseError>

ChatClient::ChatClient(QObject *parent)
    : QObject(parent)
{
    m_socket = new QTcpSocket(this);

    connect(m_socket, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClient::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred, this, &ChatClient::onSocketError);
}

ChatClient::~ChatClient()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();
}

bool ChatClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void ChatClient::connectToServer(const QString &host, quint16 port)
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->abort();

    m_socket->connectToHost(host, port);
}

void ChatClient::disconnectFromServer()
{
    if (m_socket->state() == QAbstractSocket::UnconnectedState)
        return;

    m_socket->disconnectFromHost();
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->waitForDisconnected(1000);
}

void ChatClient::onConnected()
{
    emit connected();
}

void ChatClient::onDisconnected()
{
    emit disconnected();
}

void ChatClient::onSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    emit errorOccurred(m_socket->errorString());
}

void ChatClient::onReadyRead()
{
    QDataStream stream(m_socket);
    stream.setVersion(QDataStream::Qt_5_12);

    for (;;) {
        stream.startTransaction();

        QByteArray payload;
        stream >> payload;

        if (!stream.commitTransaction())
            break; // 半包，等下一次 readyRead

        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(payload, &parseError);
        if (!doc.isObject()) {
            emit errorOccurred(QStringLiteral("收到无法解析的数据：%1")
                                   .arg(parseError.errorString()));
            continue;
        }
        emit jsonReceived(doc.object());
    }
}

void ChatClient::sendJson(const QJsonObject &obj)
{
    Chat::writeObject(m_socket, obj);
}

void ChatClient::sendMessage(const QString &text, const QString &type)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), type);
    obj.insert(QStringLiteral("text"), text);
    sendJson(obj);
}
