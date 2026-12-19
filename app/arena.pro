# qmake project for the shared Qt main window (build with: make qt)
QT       += widgets
CONFIG   += c++17
TARGET    = g7_arena
TEMPLATE  = app
DESTDIR   = $$PWD/../bin
LIBS     += -lpthread

M1 = $$PWD/../module1-249621-gameserver
M2 = $$PWD/../module2-249620-playerclient
EX = $$PWD/../extra-feature
INCLUDEPATH += $$PWD $$M1 $$M2 $$EX

HEADERS += mainwindow.h arenawidget.h $$M1/server_tab.h $$M2/player_tab.h
SOURCES += main.cpp mainwindow.cpp arenawidget.cpp \
           $$M1/server_tab.cpp $$M2/player_tab.cpp \
           $$M1/server.c $$M1/cmdsched.c $$M2/client.c $$M2/tilecache.c $$EX/room_control.c
