TARGET = tst_sessionaccounts
TEMPLATE = app

QT += testlib network sql
QT -= gui
CONFIG += console testcase c++11
CONFIG -= app_bundle

INCLUDEPATH += $$PWD/../../src \
    $$PWD/../../src/askare \
    $$PWD/../stubs

SOURCES += \
    tst_sessionaccounts.cpp \
    $$PWD/../stubs/secretsstore.cpp \
    $$PWD/../../src/askare/calendarmodel.cpp \
    $$PWD/../../src/askare/config.cpp \
    $$PWD/../../src/askare/davclient.cpp \
    $$PWD/../../src/askare/davxml.cpp \
    $$PWD/../../src/askare/defaultlist.cpp \
    $$PWD/../../src/askare/httpclient.cpp \
    $$PWD/../../src/askare/ics.cpp \
    $$PWD/../../src/askare/loginflow.cpp \
    $$PWD/../../src/askare/markdown.cpp \
    $$PWD/../../src/askare/newtaskdefaults.cpp \
    $$PWD/../../src/askare/recurrence.cpp \
    $$PWD/../../src/askare/session.cpp \
    $$PWD/../../src/askare/sharedtext.cpp \
    $$PWD/../../src/askare/smartlistmodel.cpp \
    $$PWD/../../src/askare/store.cpp \
    $$PWD/../../src/askare/taskedit.cpp \
    $$PWD/../../src/askare/taskmodel.cpp \
    $$PWD/../../src/askare/url.cpp

HEADERS += \
    $$PWD/../../src/askare/calendarmodel.h \
    $$PWD/../../src/askare/config.h \
    $$PWD/../../src/askare/davclient.h \
    $$PWD/../../src/askare/davxml.h \
    $$PWD/../../src/askare/defaultlist.h \
    $$PWD/../../src/askare/httpclient.h \
    $$PWD/../../src/askare/ics.h \
    $$PWD/../../src/askare/loginflow.h \
    $$PWD/../../src/askare/markdown.h \
    $$PWD/../../src/askare/newtaskdefaults.h \
    $$PWD/../../src/askare/recurrence.h \
    $$PWD/../../src/askare/secretsstore.h \
    $$PWD/../../src/askare/session.h \
    $$PWD/../../src/askare/sharedtext.h \
    $$PWD/../../src/askare/smartlistmodel.h \
    $$PWD/../../src/askare/store.h \
    $$PWD/../../src/askare/taskedit.h \
    $$PWD/../../src/askare/taskmodel.h \
    $$PWD/../../src/askare/types.h \
    $$PWD/../../src/askare/url.h
