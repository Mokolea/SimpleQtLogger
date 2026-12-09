---
name: verify
description: Build and run the SimpleQtLogger unit tests like the CI does (debug build with -Werror). Use after changing simpleQtLogger.h/.cpp or the unit tests, or when asked to run, verify or check the unit tests. Optional arguments - --qt5 to build against Qt 5, and test function names to run only those.
---

# Verify: run the unit tests

Run from the repo root (pass on any arguments the user gave, e.g. `--qt5` or test function names):

```sh
.claude/skills/verify/run-unit-tests.sh [--qt5] [testFunction ...]
```

- The script finds qmake by itself (Qt is not on `PATH` on macOS). `QMAKE=/path/to/qmake` overrides it.
- It builds in `tests/build-verify` (Qt 6) or `tests/build-verify-qt5` (Qt 5) with `CONFIG+=debug QMAKE_CXXFLAGS_DEBUG+=-Werror`, the same flags as the CI, so any compiler warning fails the build. Rebuilds are incremental.
- Test function names run only those tests, e.g. `file_rolling syslog_gating`. Add `-functions` to list all tests.
- To check both Qt majors, run it once without and once with `--qt5`. The CI runs Qt 5 and Qt 6 on Linux and Qt 6 on macOS.

## Report

- Quote the `Totals:` line and every `FAIL!` line with its location.
- On a build failure (exit code 3), quote the compiler errors. Never report a build failure as passing tests.
- Exit code 2 means no qmake was found: say which Qt is missing.
- The syslog tests send 3 real messages tagged `TestSimpleQtLoggerUnit` to the system log. That is expected.
