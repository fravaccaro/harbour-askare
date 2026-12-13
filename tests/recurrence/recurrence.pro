TARGET = tst_recurrence
TEMPLATE = app

QT += testlib
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_recurrence.cpp \
    $$PWD/../../src/askare/recurrence.cpp

HEADERS += \
    $$PWD/../../src/askare/recurrence.h
