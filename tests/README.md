# SimpleQtLogger unit tests [![CI](https://github.com/Mokolea/SimpleQtLogger/actions/workflows/ci.yml/badge.svg)](https://github.com/Mokolea/SimpleQtLogger/actions/workflows/ci.yml)

Unit tests using [Qt Test](https://doc.qt.io/qt-6/qtest-overview.html), in [TestSimpleQtLoggerUnit/tst_simpleQtLogger.cpp](TestSimpleQtLoggerUnit/tst_simpleQtLogger.cpp). They need Qt 5.3 or later (the library itself also builds with Qt 4.8).

## Build and run
```sh
mkdir -p tests/build-unit && cd tests/build-unit
qmake CONFIG+=debug ../TestSimpleQtLoggerUnit && make && ./TestSimpleQtLoggerUnit
```
Use `qmake6` for Qt 6. Run a single test by naming it, e.g. `./TestSimpleQtLoggerUnit file_rolling`. `-functions` lists all tests. The CI runs the unit tests on Linux (Qt 5 and Qt 6) and macOS (Qt 6).

## How messages are checked
Each test gets a fresh logger with all run-time settings reset. Messages are watched through:
 - the signal sink (connected with `Qt::DirectConnection`)
 - log-files in a temporary directory
 - stdout for the console sink, and a message handler for the qDebug sink (enabled at compile-time in the `.pro` for that)
 - the state of the syslog sink (whether it opened the system log, and with which name)

File rolling is started directly instead of waiting for the 5 s activity check.

## What is covered
| Area | Tests check |
| :--- | :--- |
| Basics | default and enabled log-levels; time-stamp format; thread-id width (16 hex digits on 64-bit, 8 on 32-bit); `toHexdump()` |
| Instance | create and delete; a second instance replaces the first; logging without an instance does nothing |
| Log-format | all TAGs; `<TID>` and `<TS>`; empty text (`-` or `?`) and trimming; the one-character log-levels; the console sink, with and without colors; the qDebug sink |
| Gating and filters | global log-levels; a disabled sink gets nothing; log-levels per sink; regex filters; an invalid regex |
| Macros | `LS_*` streaming; variables inside the macros don't hide the user's variables |
| Function-log | off by default; stack depth; stack depth per thread; depth stays balanced if the settings change inside a traced function; without stack-trace |
| Threads | messages from worker threads are queued to the sinks; a queued connection to the signal receiver |
| File sink | names must end in `.log`; lines are written right away; log-levels per role (multiple log-files); rolling; the maximum number of rolled files; `.log` in a directory name; no rolling below the rotation size; retrying to open the log-file after a failure |
| Qt message handler | mapping of `QtMsgType` to log-levels; `qDebug()`, `qInfo()`, `qWarning()`, `qCritical()` reach the sinks, gated by the global log-levels; file, line and function from the message context; installing twice and uninstalling; without a logger instance messages go to the previous handler; the qDebug sink output and SimpleQtLogger's own warnings don't loop back into the sinks; messages from worker threads are queued |
| Syslog sink (Linux, macOS) | log-level mapping to syslog priorities and os_log types; the system log isn't opened while the sink is disabled or a message is dropped; it opens on the first message sent, and keeps the name it opened with; log-levels and regex filter per sink |

## Not covered
 - QML/JS `console.*()` messages: the tests don't use QML, they send the same Qt messages from C++.
 - `qFatal()` through the message handler, because Qt aborts after it.
 - The text that arrives in the system log: the syslog tests send a few real messages tagged `TestSimpleQtLoggerUnit` (no FATAL or ERROR), but can't read them back. Look for them with `journalctl -t TestSimpleQtLoggerUnit` on Linux, or `log show --last 5m --info --predicate 'subsystem == "TestSimpleQtLoggerUnit"'` on macOS.
 - The 5 s activity-check timer itself. The CI runs the console example three times to check rolling with the real timer.
 - Qt 4: the tests need Qt 5.3 or later.
