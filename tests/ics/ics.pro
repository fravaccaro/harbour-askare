TARGET = tst_ics
TEMPLATE = app

QT += testlib
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_ics.cpp \
    $$PWD/../../src/askare/ics.cpp \
    $$PWD/../../src/askare/recurrence.cpp

HEADERS += \
    $$PWD/../../src/askare/ics.h \
    $$PWD/../../src/askare/recurrence.h \
    $$PWD/../../src/askare/types.h
