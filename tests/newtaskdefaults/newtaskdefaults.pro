TARGET = tst_newtaskdefaults
TEMPLATE = app

QT += testlib
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_newtaskdefaults.cpp \
    $$PWD/../../src/askare/defaultlist.cpp \
    $$PWD/../../src/askare/newtaskdefaults.cpp \
    $$PWD/../../src/askare/url.cpp

HEADERS += \
    $$PWD/../../src/askare/defaultlist.h \
    $$PWD/../../src/askare/newtaskdefaults.h \
    $$PWD/../../src/askare/types.h \
    $$PWD/../../src/askare/url.h
