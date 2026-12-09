# Unit tests for SimpleQtLogger (Qt Test, needs Qt >= 5.3)

# https://github.com/Mokolea/SimpleQtLogger

QT += core testlib
QT -= gui

TARGET = TestSimpleQtLoggerUnit

CONFIG += console testcase
CONFIG -= app_bundle

TEMPLATE = app

!msvc: QMAKE_CXXFLAGS_DEBUG += -Wall -Wextra -pedantic-errors -Wwrite-strings

# the qDebug sink is disabled at compile-time by default
DEFINES += ENABLE_SQTL_LOG_SINK_QDEBUG=1

INCLUDEPATH += ../..

SOURCES += tst_simpleQtLogger.cpp \
  ../../simpleQtLogger.cpp

HEADERS += \
  ../../simpleQtLogger.h
