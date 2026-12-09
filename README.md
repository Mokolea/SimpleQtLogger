# SimpleQtLogger [![CI](https://github.com/Mokolea/SimpleQtLogger/actions/workflows/ci.yml/badge.svg)](https://github.com/Mokolea/SimpleQtLogger/actions/workflows/ci.yml)

Simple rolling file logger for C++ applications using the [Qt Framework](https://doc.qt.io).

[![Release](https://img.shields.io/github/release/Mokolea/SimpleQtLogger.svg)](https://github.com/Mokolea/SimpleQtLogger/releases)
[![License](https://img.shields.io/github/license/Mokolea/SimpleQtLogger.svg)](LICENSE)

## Design goals - simple
 - straightforward usage
 - single source-file
 - no configuration-file

## Facts
 - supported sinks:
    - rolling file appender
    - console, colored (ANSI escape codes)
    - qDebug
    - signal (forwarding)
    - syslog (Linux; macOS via os_log)
 - log-levels, function-log (stack-trace)
 - log-filters using regular expressions (needs Qt 5.0)
 - thread-safe use of log-macros
 - specify log-format
 - log-file encoding: utf-8
 - Qt message handler: `qDebug()`, `qWarning()`, ... and QML/JS `console.log()`, ... to the sinks (needs Qt 5.0)

## Usage
Just see the comments in [simpleQtLogger.h](simpleQtLogger.h) and the [examples](examples).

## Qt Quick / QML
The library needs only Qt Core, so it works the same in Qt Quick (`QGuiApplication`) and Qt Widgets applications. To get the messages of QML/JS `console.*()` (and of `qDebug()`, `qWarning()`, ... in C++) into the log, install the message handler after creating the logger:
```cpp
simpleqtlogger::SimpleQtLogger::createInstance(qApp)->setLogFileName("app.log", 10*1024*1024, 20);
simpleqtlogger::SimpleQtLogger::installMessageHandler();
simpleqtlogger::ENABLE_LOG_LEVELS.logLevel_DEBUG = true; // console.log() and qDebug() are DEBUG
```

| Qt message | QML/JS | Log-level |
| :--- | :--- | :--- |
| `qDebug()` | `console.debug()`, `console.log()` | DEBUG |
| `qInfo()` | `console.info()` | INFO |
| `qWarning()` | `console.warn()`, QML warnings | WARNING |
| `qCritical()` | `console.error()` | ERROR |
| `qFatal()` | - | FATAL |

`<FUNC>`, `<FILE>` and `<LINE>` are only set in debug builds (or with `QT_MESSAGELOGCONTEXT`). For QML, `<FILE>` is the URL of the `.qml` file. SimpleQtLogger's own Qt messages (qDebug sink, log-file state), and messages while there is no logger instance, go to the previous message handler. `uninstallMessageHandler()` restores it.

To show log messages in a QML view, connect the signal sink (`connectSinkSignalLog()`) to a C++ object that exposes them to QML, e.g. as a list model.

## Tests
Unit tests (Qt Test) are in [tests](tests), with a list of what they cover.

## Log-levels in the syslog sink
The syslog sink writes to the system log: on Linux through `syslog()` (journald), on macOS 10.12+ through `os_log` (unified log, shown in Console.app and by `log`). The log-levels map as follows:

| Log-level | Macro | \<LL\> | Linux: syslog priority | macOS: os_log type |
| :--- | :--- | :---: | :--- | :--- |
| FATAL | `L_FATAL` | ! | `LOG_CRIT` (2) | Fault |
| ERROR | `L_ERROR` | E | `LOG_ERR` (3) | Error |
| WARNING | `L_WARN` | W | `LOG_WARNING` (4) | Default |
| NOTE | `L_NOTE` | N | `LOG_NOTICE` (5) | Default |
| INFO | `L_INFO` | I | `LOG_INFO` (6) | Info |
| DEBUG | `L_DEBUG` | D | `LOG_DEBUG` (7) | Debug |
| FUNCTION | `L_FUNC` | F | `LOG_INFO` (6) | Info |
| INTERNAL | - | - | `LOG_INFO` (6) | Info |

- Linux: show the messages with e.g. `journalctl -t <program-name>`, filter by priority with `-p`, e.g. `-p err` for FATAL and ERROR.
- macOS: Console.app shows Info and Debug messages only with "Include Info Messages" / "Include Debug Messages" turned on. Debug messages are not stored, so they only show live, e.g. with `log stream --level debug --predicate 'process == "<program-name>"'`.
- macOS before 10.12 uses `syslog()` with the Linux priorities.

## Log-format
The following TAGs are available and expand to:

| TAG | Description |
| :--- | :--- |
| \<TS\> | Time-stamp, "YYYY-MM-DD HH:MM:SS.SSS" |
| \<TID\> | Thread-Id in hexadecimal, as wide as a pointer: 16 digits on 64-bit, 8 digits on 32-bit platforms |
| \<LL\> | Log-level, one character: '!', 'E', 'W', 'N', 'I', 'D' or 'F' |
| \<TEXT\> | The log-message |
| \<FUNC\> | Function-name |
| \<FILE\> | File-name |
| \<LINE\> | Line-number |

Using the default log-format `"<TS> [<TID>] [<LL>] <TEXT> (<FUNC>@<FILE>:<LINE>)"` creates log-entries like:
```
2015-10-05 17:27:26.022 [000070000019a000] [I] 03: Calculate: 6! = 720 (run@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:119)
```

Example log-file content:
```
Marios-iMac:Qt mario$ tail -Fn100 testSimpleQtLogger.log
2015-10-05 17:27:22.630 [00007fff7c63d000] [-] Start file-log 'main'
2015-10-05 17:27:22.631 [00007fff7c63d000] [F] \ (Task@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:22)
2015-10-05 17:27:22.631 [00007fff7c63d000] [F] / (Task@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:22)
2015-10-05 17:27:22.631 [00007fff7c63d000] [F] \ (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:34)
2015-10-05 17:27:22.631 [00007fff7c63d000] [I] +++ test Logger (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:36)
2015-10-05 17:27:22.631 [00007fff7c63d000] [!] L_FATAL (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:37)
2015-10-05 17:27:22.631 [00007fff7c63d000] [E] L_ERROR (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:38)
2015-10-05 17:27:22.632 [00007fff7c63d000] [W] L_WARN (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:39)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] L_INFO (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:40)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] --- test Logger (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:42)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] ? (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:44)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] Trimmed (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:45)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] UTF-8 Unicode text: äöü àéè (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:46)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] JSON output 1:
{
  "firstName": "Mario",
  "age": 44
} (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:54)
2015-10-05 17:27:22.632 [00007fff7c63d000] [I] JSON output 2:
{
  "firstName": "Mario",
  "age": 44
} (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:57)
2015-10-05 17:27:22.632 [00007fff7c63d000] [F] / (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:34)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] \ (slotRun@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:74)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] .\ id='03' (startWorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:88)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] ..\ _id='03' (WorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:102)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] ../ _id='03' (WorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:102)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] ./ id='03' (startWorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:88)
2015-10-05 17:27:25.520 [00007fff7c63d000] [F] / (slotRun@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:74)
2015-10-05 17:27:25.520 [000070000019a000] [F] \ _id='03' (run@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:114)
2015-10-05 17:27:26.022 [000070000019a000] [F] .\ n=6 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ..\ n=5 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ...\ n=4 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ....\ n=3 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] .....\ n=2 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ...../ n=2 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ..../ n=3 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] .../ n=4 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ../ n=5 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [F] ./ n=6 (factorial@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:131)
2015-10-05 17:27:26.022 [000070000019a000] [I] 03: Calculate: 6! = 720 (run@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:119)
2015-10-05 17:27:26.530 [00007fff7c63d000] [F] \ (slotResultReady@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:82)
2015-10-05 17:27:26.530 [00007fff7c63d000] [I] WorkerThread: 03: Calculate: 6! = 720 (slotResultReady@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:83)
2015-10-05 17:27:26.530 [00007fff7c63d000] [F] / (slotResultReady@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:82)
2015-10-05 17:27:26.530 [000070000019a000] [F] / _id='03' (run@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:114)
2015-10-05 17:27:26.530 [00007fff7c63d000] [F] \ _id='03' (~WorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:108)
2015-10-05 17:27:26.530 [00007fff7c63d000] [F] / _id='03' (~WorkerThread@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:108)
2015-10-05 17:27:27.883 [00007fff7c63d000] [-] Current log-file 'main' size=11964 (rotation-size=10240) --> rolling
2015-10-05 17:27:27.898 [00007fff7c63d000] [-] Log-file 'main' rolling done (time elapsed: 15 ms)
2015-10-05 17:27:28.935 [00007fff7c63d000] [F] \ (theEnd@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:67)
2015-10-05 17:27:28.935 [00007fff7c63d000] [I] Bye bye (theEnd@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:68)
2015-10-05 17:27:28.936 [00007fff7c63d000] [F] / (theEnd@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:67)
2015-10-05 17:27:28.936 [00007fff7c63d000] [F] \ (~Task@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:28)
2015-10-05 17:27:28.936 [00007fff7c63d000] [F] / (~Task@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:28)
Marios-iMac:Qt mario$
```

```
Marios-iMac:Qt mario$ tail -Fn100 testSimpleQtLoggerWarn.log
2015-10-05 17:27:22.631 [00007fff7c63d000] [-] Start file-log 'warn'
2015-10-05 17:27:22.631 [00007fff7c63d000] [!] L_FATAL (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:37)
2015-10-05 17:27:22.631 [00007fff7c63d000] [E] L_ERROR (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:38)
2015-10-05 17:27:22.632 [00007fff7c63d000] [W] L_WARN (init@../SimpleQtLogger/examples/TestSimpleQtLogger/task.cpp:39)
Marios-iMac:Qt mario$
```

*GNU Lesser General Public License v2.1*

-- Mario
