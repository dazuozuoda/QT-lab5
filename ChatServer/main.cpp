#include "mainwindow.h"

#include <QApplication>
#include <QStyleHints>
#include <QCommandLineParser>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light); // 强制浅色主题
    QApplication::setApplicationName(QStringLiteral("ChatServer"));
    QApplication::setApplicationVersion(QStringLiteral("1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("多线程聊天室服务器"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption modeOption(
        QStringList{QStringLiteral("m"), QStringLiteral("mode")},
        QStringLiteral("线程模式：no | subclass | movetothread（默认 subclass）"),
        QStringLiteral("mode"), QStringLiteral("subclass"));
    QCommandLineOption maxOption(
        QStringList{QStringLiteral("n"), QStringLiteral("max")},
        QStringLiteral("最大在线人数（默认 100）"),
        QStringLiteral("count"), QStringLiteral("100"));
    parser.addOption(modeOption);
    parser.addOption(maxOption);
    parser.process(app);

    const QString modeText = parser.value(modeOption).toLower();
    ChatServer::ThreadMode mode = ChatServer::ThreadMode::ThreadSubclass;
    if (modeText == QLatin1String("no"))
        mode = ChatServer::ThreadMode::NoThread;
    else if (modeText == QLatin1String("movetothread"))
        mode = ChatServer::ThreadMode::MoveToThread;

    bool ok = false;
    int maxClients = parser.value(maxOption).toInt(&ok);
    if (!ok || maxClients <= 0)
        maxClients = 100;

    MainWindow window(mode, maxClients);
    window.show();

    return app.exec();
}
