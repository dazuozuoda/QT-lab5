#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QJsonObject>
#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class ChatClient;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void on_loginButton_clicked();
    void on_sayButton_clicked();
    void on_logoutButton_clicked();

    void connectedToServer();
    void serverDisconnected();
    void onJsonReceived(const QJsonObject &docObj);
    void onError(const QString &message);

private:
    void appendSystemMessage(const QString &text);
    void appendChatMessage(const QString &sender, const QString &text);
    void setOnlineUsers(const QStringList &users);
    void addOnlineUser(const QString &user);
    void removeOnlineUser(const QString &user);
    void resetToLoginPage();

    Ui::MainWindow *ui;
    ChatClient *m_chatClient = nullptr;
    bool m_loggingIn = false;
};

#endif // MAINWINDOW_H
