QT += widgets network
CONFIG += c++17
msvc: QMAKE_CXXFLAGS += /utf-8

INCLUDEPATH += $$PWD
HEADERS += $$PWD/protocol.h $$PWD/chatui.h
SOURCES += $$PWD/protocol.cpp
