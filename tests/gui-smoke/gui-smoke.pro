TEMPLATE = app
TARGET = Lab4GuiSmoke
QT += testlib
CONFIG += testcase console
include(../../common/chat.pri)

INCLUDEPATH += ../../server ../../client
SOURCES += gui_smoke.cpp \
    ../../client/mainwindow.cpp \
    ../../server/serverwindow.cpp ../../server/roomserver.cpp ../../server/connectionthread.cpp
HEADERS += ../../client/mainwindow.h \
    ../../server/serverwindow.h ../../server/roomserver.h ../../server/connectionthread.h
