TARGET = tst_defaultlist
TEMPLATE = app

QT += testlib
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_defaultlist.cpp \
    $$PWD/../../src/askare/defaultlist.cpp \
    $$PWD/../../src/askare/url.cpp

HEADERS += \
    $$PWD/../../src/askare/defaultlist.h \
    $$PWD/../../src/askare/types.h \
    $$PWD/../../src/askare/url.h
