#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "protocol.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QMessageBox>
#include <QTime>

MainWindow::MainWindow(ChatServer::ThreadMode mode, int maxClients, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_mode(mode)
{
    ui->setupUi(this);

    m_chatServer = new ChatServer(maxClients, this);
    m_chatServer->setThreadMode(mode);

    connect(m_chatServer, &ChatServer::logMessage, this, &MainWindow::appendLog);
    connect(m_chatServer, &ChatServer::clientCountChanged, this, &MainWindow::onClientCountChanged);

    appendLog(QStringLiteral("线程模式：%1，最大在线人数：%2")
                  .arg(ChatServer::threadModeName(mode))
                  .arg(maxClients));
    appendLog(QStringLiteral("点击「启动服务器」监听端口 %1").arg(Chat::kPort));
    updateStatus();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    m_chatServer->stopServer();
    QMainWindow::closeEvent(event);
}

void MainWindow::on_startStopButton_clicked()
{
    if (!m_running) {
        // listen 失败一般是端口被占用（比如上一次的服务器还在跑）
        if (!m_chatServer->listen(QHostAddress::Any, Chat::kPort)) {
            QMessageBox::critical(this,
                                  QStringLiteral("启动失败"),
                                  QStringLiteral("无法监听端口 %1：%2")
                                      .arg(Chat::kPort)
                                      .arg(m_chatServer->errorString()));
            return;
        }
        m_running = true;
        ui->startStopButton->setText(QStringLiteral("停止服务器"));
        appendLog(QStringLiteral("服务器已启动，正在监听 %1").arg(Chat::kPort));
    } else {
        m_chatServer->stopServer();
        m_running = false;
        ui->startStopButton->setText(QStringLiteral("启动服务器"));
        appendLog(QStringLiteral("服务器已停止"));
    }
    updateStatus();
}

void MainWindow::onClientCountChanged(int count)
{
    Q_UNUSED(count)
    updateStatus();
}

void MainWindow::updateStatus()
{
    const QString state = m_running ? QStringLiteral("运行中") : QStringLiteral("已停止");
    ui->statusLabel->setText(QStringLiteral("状态：%1 ｜ 在线连接：%2 ｜ 模式：%3")
                                 .arg(state)
                                 .arg(m_chatServer->clientCount())
                                 .arg(ChatServer::threadModeName(m_mode)));
}

void MainWindow::appendLog(const QString &msg)
{
    const QString time = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    ui->logEditor->appendPlainText(QStringLiteral("[%1] %2").arg(time, msg));
}
