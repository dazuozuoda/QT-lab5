#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpSocket>

// ---------------------------------------------------------------------------
// ChatClient：客户端网络层，只做四件事
//   1. 连接 / 断开服务器
//   2. 把一条 JSON 消息按协议写给服务器
//   3. 从 readyRead 里拆出完整 JSON 消息并 emit jsonReceived
//   4. 把 socket 的 connected / disconnected / error 转成 Qt 信号
// 界面逻辑全部放在 MainWindow，网络层与界面解耦。
// ---------------------------------------------------------------------------
class ChatClient : public QObject
{
    Q_OBJECT
public:
    explicit ChatClient(QObject *parent = nullptr);
    ~ChatClient() override;

    void connectToServer(const QString &host, quint16 port);
    void disconnectFromServer();
    bool isConnected() const;

signals:
    void connected();
    void disconnected();
    void jsonReceived(const QJsonObject &obj);
    void errorOccurred(const QString &message);

public slots:
    void sendMessage(const QString &text, const QString &type = QStringLiteral("message"));
    void sendJson(const QJsonObject &obj);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    QTcpSocket *m_socket = nullptr;
};

#endif // CHATCLIENT_H
