TARGET = tst_http
TEMPLATE = app

QT += testlib network
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare

SOURCES += \
    tst_http.cpp \
    $$PWD/../../src/askare/httpclient.cpp

HEADERS += \
    $$PWD/../../src/askare/httpclient.h
