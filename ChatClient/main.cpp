#include "mainwindow.h"

#include <QApplication>
#include <QStyleHints>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light); // 强制浅色主题
    QApplication::setApplicationName(QStringLiteral("ChatClient"));

    MainWindow window;
    window.show();

    return app.exec();
}
