#ifndef SERVERWORKER_H
#define SERVERWORKER_H

#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTcpSocket>

class ServerWorker : public QObject
{
    Q_OBJECT
public:
    explicit ServerWorker(QObject *parent = nullptr);
    ~ServerWorker() override;

    // 把 QTcpServer 收到的那颗"裸 socket 描述符"交给本对象管理
    bool setSocketDescriptor(qintptr socketDescriptor);

    QString userName() const { return m_userName; }
    void setUserName(const QString &userName) { m_userName = userName; }

    QTcpSocket *socket() const { return m_socket; }

public slots:
    // 在"对象所属线程"里开始收发。必须由所属线程调用（见说明文档第 7 章）
    void start();

    void sendMessage(const QString &text, const QString &type = QStringLiteral("message"));
    void sendJson(const QJsonObject &obj);

signals:
    void logMessage(const QString &msg);
    void jsonReceived(ServerWorker *sender, const QJsonObject &doc);
    void disconnectedFromClient(ServerWorker *sender);

private slots:
    void onReadyRead();
    void onDisconnected();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    QTcpSocket *m_socket = nullptr;
    QString m_userName;
    bool m_started = false;
};

#endif // SERVERWORKER_H
