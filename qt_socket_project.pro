QT += core network multimedia widgets
CONFIG += c++17

TARGET = qt_socket_project
TEMPLATE = app

SOURCES += main.cpp \
           tcpserver.cpp \
           tcpclient.cpp \
           udpsocket.cpp \
           filetransfer.cpp \
           videocall.cpp \
           audiocall.cpp \
           userauthentication.cpp \
           sessionmanager.cpp \
           ticketsystem.cpp \
           annotationcollaboration.cpp \
           secureconnection.cpp \
           testclient.cpp \
           clientwindow.cpp

HEADERS += tcpserver.h \
           tcpclient.h \
           udpsocket.h \
           filetransfer.h \
           videocall.h \
           audiocall.h \
           userauthentication.h \
           sessionmanager.h \
           ticketsystem.h \
           annotationcollaboration.h \
           secureconnection.h \
           testclient.h \
           clientwindow.h

# Linux specific settings
unix {
    target.path = /usr/local/bin
    INSTALLS += target
}

# Compiler flags for C++17
QMAKE_CXXFLAGS += -std=c++17

# Debug information
CONFIG(debug, debug|release) {
    DEFINES += DEBUG_OUTPUT
}