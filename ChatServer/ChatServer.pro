QT += widgets network
CONFIG += c++17

TEMPLATE = app
TARGET = ChatServer

INCLUDEPATH += $$PWD/../common

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    chatserver.cpp \
    serverworker.cpp \
    workerthread.cpp

HEADERS += \
    mainwindow.h \
    chatserver.h \
    serverworker.h \
    workerthread.h

FORMS += \
    mainwindow.ui
