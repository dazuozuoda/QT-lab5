#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "chatclient.h"
#include "protocol.h"

#include <QCloseEvent>
#include <QJsonArray>
#include <QMessageBox>
#include <QTime>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    ui->stackedWidget->setCurrentWidget(ui->loginPage);

    m_chatClient = new ChatClient(this);
    connect(m_chatClient, &ChatClient::connected, this, &MainWindow::connectedToServer);
    connect(m_chatClient, &ChatClient::disconnected, this, &MainWindow::serverDisconnected);
    connect(m_chatClient, &ChatClient::jsonReceived, this, &MainWindow::onJsonReceived);
    connect(m_chatClient, &ChatClient::errorOccurred, this, &MainWindow::onError);

    // 输入框里按回车 = 点击"发送"
    connect(ui->sayLineEdit, &QLineEdit::returnPressed, this, &MainWindow::on_sayButton_clicked);
    connect(ui->usernameEdit, &QLineEdit::returnPressed, this, &MainWindow::on_loginButton_clicked);

    ui->loginButton->setDefault(true);
    ui->usernameEdit->setFocus();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_chatClient->disconnectFromServer();
    QMainWindow::closeEvent(event);
}

// ---------------------------------------------------------------------------
// 登录页
// ---------------------------------------------------------------------------
void MainWindow::on_loginButton_clicked()
{
    if (m_chatClient->isConnected() || m_loggingIn)
        return;

    const QString server = ui->serverEdit->text().trimmed();
    const QString name = ui->usernameEdit->text().trimmed();

    if (server.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请填写服务器地址"));
        ui->serverEdit->setFocus();
        return;
    }
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请填写昵称"));
        ui->usernameEdit->setFocus();
        return;
    }

    m_loggingIn = true;
    ui->loginButton->setEnabled(false);
    ui->loginButton->setText(QStringLiteral("正在连接…"));

    m_chatClient->connectToServer(server, Chat::kPort);
}

void MainWindow::connectedToServer()
{
    m_loggingIn = false;
    ui->loginButton->setEnabled(true);
    ui->loginButton->setText(QStringLiteral("登录聊天室"));
    ui->stackedWidget->setCurrentWidget(ui->chatPage);

    // 登录：{"type":"login","username":"alice"}
    QJsonObject login;
    login.insert(QStringLiteral("type"), Chat::type::Login);
    login.insert(QStringLiteral("username"), ui->usernameEdit->text().trimmed());
    m_chatClient->sendJson(login);

    ui->titleLabel->setText(QStringLiteral("多人聊天室 ｜ %1").arg(ui->usernameEdit->text().trimmed()));
    appendSystemMessage(QStringLiteral("已连接服务器 %1:%2").arg(ui->serverEdit->text()).arg(Chat::kPort));
    ui->roomTextEdit->clear();
    ui->sayLineEdit->setFocus();
}

void MainWindow::serverDisconnected()
{
    if (ui->stackedWidget->currentWidget() == ui->chatPage)
        appendSystemMessage(QStringLiteral("与服务器的连接已断开"));
}

void MainWindow::resetToLoginPage()
{
    ui->userListWidget->clear();
    ui->roomTextEdit->clear();
    ui->sayLineEdit->clear();
    ui->stackedWidget->setCurrentWidget(ui->loginPage);
    ui->loginButton->setEnabled(true);
    ui->loginButton->setText(QStringLiteral("登录聊天室"));
    ui->usernameEdit->setFocus();
    ui->titleLabel->setText(QStringLiteral("多人聊天室"));
}

// ---------------------------------------------------------------------------
// 聊天页
// ---------------------------------------------------------------------------
void MainWindow::on_sayButton_clicked()
{
    const QString text = ui->sayLineEdit->text().trimmed();
    if (text.isEmpty())
        return;

    // 私聊（选做）：/w 昵称 内容
    if (text.startsWith(QStringLiteral("/w "))) {
        const QStringList parts = text.mid(3).split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            const QString to = parts.first();
            const QString content = text.mid(3 + to.length()).trimmed();
            if (!content.isEmpty()) {
                QJsonObject message;
                message.insert(QStringLiteral("type"), Chat::type::Private);
                message.insert(QStringLiteral("to"), to);
                message.insert(QStringLiteral("text"), content);
                m_chatClient->sendJson(message);
                ui->sayLineEdit->clear();
                return;
            }
        }
        appendSystemMessage(QStringLiteral("私聊格式：/w 昵称 内容"));
        return;
    }

    m_chatClient->sendMessage(text, Chat::type::Message);
    ui->sayLineEdit->clear();
    ui->sayLineEdit->setFocus();
}

void MainWindow::on_logoutButton_clicked()
{
    m_chatClient->disconnectFromServer();
    resetToLoginPage();
}

// ---------------------------------------------------------------------------
// 服务器消息分发
// ---------------------------------------------------------------------------
void MainWindow::onJsonReceived(const QJsonObject &docObj)
{
    const QJsonValue typeValue = docObj.value(QStringLiteral("type"));
    if (!typeValue.isString())
        return;
    const QString type = typeValue.toString();

    if (type.compare(QLatin1String(Chat::type::Message), Qt::CaseInsensitive) == 0) {
        appendChatMessage(docObj.value(QStringLiteral("sender")).toString(),
                          docObj.value(QStringLiteral("text")).toString());
        return;
    }

    if (type.compare(QLatin1String(Chat::type::Private), Qt::CaseInsensitive) == 0) {
        appendSystemMessage(QStringLiteral("【私聊】%1：%2")
                                .arg(docObj.value(QStringLiteral("sender")).toString(),
                                     docObj.value(QStringLiteral("text")).toString()));
        return;
    }

    if (type.compare(QLatin1String(Chat::type::NewUser), Qt::CaseInsensitive) == 0) {
        const QString name = docObj.value(QStringLiteral("username")).toString();
        addOnlineUser(name);
        appendSystemMessage(QStringLiteral("%1 加入了聊天室").arg(name));
        return;
    }

    if (type.compare(QLatin1String(Chat::type::UserList), Qt::CaseInsensitive) == 0) {
        const QJsonValue listValue = docObj.value(QStringLiteral("userlist"));
        if (!listValue.isArray())
            return;
        QStringList users;
        for (const QJsonValue &value : listValue.toArray())
            users.append(value.toString());
        setOnlineUsers(users);
        return;
    }

    if (type.compare(QLatin1String(Chat::type::UserDisconnected), Qt::CaseInsensitive) == 0) {
        const QString name = docObj.value(QStringLiteral("username")).toString();
        removeOnlineUser(name);
        appendSystemMessage(QStringLiteral("%1 离开了聊天室").arg(name));
        return;
    }

    if (type.compare(QLatin1String(Chat::type::Error), Qt::CaseInsensitive) == 0) {
        const QString text = docObj.value(QStringLiteral("text")).toString();
        QMessageBox::warning(this, QStringLiteral("服务器提示"), text);
        if (ui->stackedWidget->currentWidget() == ui->loginPage) {
            m_chatClient->disconnectFromServer();
            resetToLoginPage();
        }
        return;
    }
}

void MainWindow::onError(const QString &message)
{
    m_loggingIn = false;
    ui->loginButton->setEnabled(true);
    ui->loginButton->setText(QStringLiteral("登录聊天室"));

    if (ui->stackedWidget->currentWidget() == ui->loginPage) {
        QMessageBox::critical(this,
                              QStringLiteral("连接失败"),
                              QStringLiteral("无法连接服务器：%1\n\n请确认服务器已启动，端口 %2 没有被占用。")
                                  .arg(message)
                                  .arg(Chat::kPort));
    } else {
        appendSystemMessage(QStringLiteral("网络错误：%1").arg(message));
    }
}

// ---------------------------------------------------------------------------
// 界面小工具
// ---------------------------------------------------------------------------
void MainWindow::appendSystemMessage(const QString &text)
{
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    ui->roomTextEdit->append(QStringLiteral("<span style='color:#888888;'>[%1] %2</span>")
                                 .arg(time, text.toHtmlEscaped()));
}

void MainWindow::appendChatMessage(const QString &sender, const QString &text)
{
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    ui->roomTextEdit->append(QStringLiteral("<b>%1</b> <span style='color:#999999;'>[%2]</span>：%3")
                                 .arg(sender.toHtmlEscaped(), time, text.toHtmlEscaped()));
}

void MainWindow::setOnlineUsers(const QStringList &users)
{
    ui->userListWidget->clear();
    ui->userListWidget->addItems(users);
}

void MainWindow::addOnlineUser(const QString &user)
{
    if (user.isEmpty())
        return;
    if (ui->userListWidget->findItems(user, Qt::MatchExactly).isEmpty())
        ui->userListWidget->addItem(user);
    ui->userListWidget->sortItems();
}

void MainWindow::removeOnlineUser(const QString &user)
{
    const QList<QListWidgetItem *> items =
        ui->userListWidget->findItems(user, Qt::MatchExactly);
    for (QListWidgetItem *item : items)
        delete ui->userListWidget->takeItem(ui->userListWidget->row(item));
}
