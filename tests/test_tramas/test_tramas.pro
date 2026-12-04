QT += testlib positioning
QT -= gui
CONFIG += c++17 testcase console
CONFIG -= app_bundle
TARGET = test_tramas

INCLUDEPATH += $$PWD/../../Principal
SOURCES += \
    test_tramas.cpp \
    $$PWD/../../Principal/Protocolo/Tramas.cpp \
    $$PWD/../../Principal/Protocolo/PlanDron.cpp \
    $$PWD/../../Principal/Protocolo/ProyeccionMercator.cpp
HEADERS += \
    $$PWD/../../Principal/Protocolo/Tramas.h \
    $$PWD/../../Principal/Protocolo/PlanDron.h \
    $$PWD/../../Principal/Protocolo/ProyeccionMercator.h
