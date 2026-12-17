QT += widgets network
CONFIG += c++17

TEMPLATE = app
TARGET = ChatClient

INCLUDEPATH += $$PWD/../common

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    chatclient.cpp

HEADERS += \
    mainwindow.h \
    chatclient.h

FORMS += \
    mainwindow.ui
