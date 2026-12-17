#ifndef CHATPROTOCOL_H
#define CHATPROTOCOL_H

#include <QAbstractSocket>
#include <QByteArray>
#include <QDataStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTcpSocket>

namespace Chat {

// 服务器默认监听端口（老师视频里就是 1967）
constexpr quint16 kPort = 1967;

namespace type {
// 客户端 -> 服务器
inline constexpr const char *Login   = "login";    // {"type":"login","username":"alice"}
inline constexpr const char *Message = "message";  // {"type":"message","text":"hi"}
inline constexpr const char *Private = "private";  // {"type":"private","to":"bob","text":"hi"}

// 服务器 -> 客户端
inline constexpr const char *NewUser          = "newuser";          // {"type":"newuser","username":"alice"}
inline constexpr const char *UserList         = "userlist";         // {"type":"userlist","userlist":["alice","bob"]}
inline constexpr const char *UserDisconnected = "userdisconnected"; // {"type":"userdisconnected","username":"alice"}
inline constexpr const char *Error            = "error";            // {"type":"error","text":"..."}
} // namespace type

// 把一条 JSON 消息编码成字节串
inline QByteArray encode(const QJsonObject &obj)
{
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

// 往 socket 里写一条 JSON 消息（带长度前缀），失败返回 false
inline bool writeObject(QTcpSocket *socket, const QJsonObject &obj)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState)
        return false;

    QDataStream out(socket);
    out.setVersion(QDataStream::Qt_5_12); // 与老师视频保持一致
    out << encode(obj);                   // QByteArray 自动带 4 字节长度
    socket->flush();
    return out.status() == QDataStream::Ok;
}

} // namespace Chat

#endif // CHATPROTOCOL_H
