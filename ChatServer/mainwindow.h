#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "chatserver.h"

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(ChatServer::ThreadMode mode, int maxClients, QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void on_startStopButton_clicked();
    void onClientCountChanged(int count);
    void appendLog(const QString &msg);

private:
    void updateStatus();

    Ui::MainWindow *ui;
    ChatServer *m_chatServer = nullptr;
    ChatServer::ThreadMode m_mode;
    bool m_running = false;
};

#endif // MAINWINDOW_H
