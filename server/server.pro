TEMPLATE = app
TARGET = Lab4Server
include(../common/chat.pri)

SOURCES += main.cpp serverwindow.cpp roomserver.cpp connectionthread.cpp
HEADERS += serverwindow.h roomserver.h connectionthread.h
