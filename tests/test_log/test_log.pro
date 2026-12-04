# Ventana del log (LogHandler): los mensajes de otros hilos llegan a ella por
# el hilo de la interfaz.
QT += testlib widgets
CONFIG += c++17 testcase
CONFIG -= app_bundle
TARGET = test_log

INCLUDEPATH += $$PWD/../../Principal
SOURCES += \
    test_log.cpp \
    $$PWD/../../Principal/logger/LogHandler.cpp
HEADERS += \
    $$PWD/../../Principal/logger/LogHandler.h
