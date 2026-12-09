#!/bin/bash
# Build and run the SimpleQtLogger unit tests like the CI does (debug, -Werror).
#
# Usage (from anywhere in the repo):
#   .claude/skills/verify/run-unit-tests.sh [--qt5] [testFunction ...]
#
# qmake: $QMAKE if set; otherwise Qt 6 (qmake6 on PATH, else the newest ~/Qt/6.*/macos/bin/qmake6),
# or with --qt5: the newest ~/Qt/5.*/clang_64/bin/qmake, else /usr/lib/qt5/bin/qmake, else qmake on PATH.

set -e

REPO=$(cd "$(dirname "$0")/../../.." && pwd)

QT=6
if [ "$1" = "--qt5" ]; then
  QT=5
  shift
fi

# newest version from a list of paths like ~/Qt/6.12.0/macos/bin/qmake6
newest() {
  sort -t. -k2,2n -k3,3n | tail -1
}

if [ -z "$QMAKE" ]; then
  if [ $QT = 5 ]; then
    QMAKE=$(ls -d "$HOME"/Qt/5.*/clang_64/bin/qmake 2>/dev/null | newest)
    [ -z "$QMAKE" ] && [ -x /usr/lib/qt5/bin/qmake ] && QMAKE=/usr/lib/qt5/bin/qmake
    [ -z "$QMAKE" ] && QMAKE=$(command -v qmake || true)
  else
    QMAKE=$(command -v qmake6 || true)
    [ -z "$QMAKE" ] && QMAKE=$(ls -d "$HOME"/Qt/6.*/macos/bin/qmake6 2>/dev/null | newest)
  fi
fi
if [ -z "$QMAKE" ] || [ ! -x "$QMAKE" ]; then
  echo "error: no qmake for Qt $QT found, set QMAKE=/path/to/qmake" >&2
  exit 2
fi

BUILD="$REPO/tests/build-verify"
[ $QT = 5 ] && BUILD="$REPO/tests/build-verify-qt5"

echo "== qmake: $QMAKE"
"$QMAKE" -query QT_VERSION | sed 's/^/== Qt /'
echo "== build: $BUILD"

mkdir -p "$BUILD"
cd "$BUILD"
"$QMAKE" CONFIG+=debug QMAKE_CXXFLAGS_DEBUG+=-Werror ../TestSimpleQtLoggerUnit
make -j4 >make.log 2>&1 || { cat make.log; echo "== BUILD FAILED" >&2; exit 3; }
grep -E "warning:|error:" make.log || true

./TestSimpleQtLoggerUnit "$@"
