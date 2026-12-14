TARGET = tst_storeaccounts
TEMPLATE = app

QT += testlib sql
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_storeaccounts.cpp \
    $$PWD/../../src/askare/ics.cpp \
    $$PWD/../../src/askare/recurrence.cpp \
    $$PWD/../../src/askare/store.cpp \
    $$PWD/../../src/askare/url.cpp

HEADERS += \
    $$PWD/../../src/askare/ics.h \
    $$PWD/../../src/askare/recurrence.h \
    $$PWD/../../src/askare/store.h \
    $$PWD/../../src/askare/types.h \
    $$PWD/../../src/askare/url.h
