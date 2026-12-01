#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build, install and exercise conquer, comparing its output with the
# expected results in tests/expected.
#
# usage: tests/run-tests.sh
#
# Environment:
#   CC            compiler to use (default: cc)
#   MAKEPROG      GNU make (default: gmake if present, else make)
#   PYTHON        python 3 interpreter (default: found in PATH)
#   WORKDIR       scratch directory (default: a new temporary directory)
#   MAKEVARS      extra variables for "make Makefiles",
#                 e.g. "BUILD=debug SANITIZE=1" for a sanitizer build
#   UPDATE_EXPECTED=1  rewrite tests/expected from this run
#
# The binaries are built with a fixed random seed (CONQ_TEST_SEED), so
# world creation and the turn updates are reproducible.  POSIX fully
# specifies lrand48(), so the results are the same on every platform.

set -eu

TOP=$(cd "$(dirname "$0")/.." && pwd)
TESTS=$TOP/tests
CC=${CC:-cc}
if [ -z "${MAKEPROG:-}" ]; then
  if command -v gmake >/dev/null 2>&1; then MAKEPROG=gmake; else MAKEPROG=make; fi
fi
if [ -z "${PYTHON:-}" ]; then
  for p in python3 python3.13 python3.12 python3.11 python3.10 python; do
    if command -v "$p" >/dev/null 2>&1; then PYTHON=$p; break; fi
  done
fi
WORKDIR=${WORKDIR:-$(mktemp -d "${TMPDIR:-/tmp}/conqtest.XXXXXX")}
PREFIX=$WORKDIR/inst
CAMPAIGN=ci
FAILED=0

say()  { printf '\n=== %s\n' "$*"; }
fail() { printf 'FAIL: %s\n' "$*"; FAILED=1; }

say "configuration: $(uname -sm), CC=$CC, make=$MAKEPROG, python=${PYTHON:-none} ${MAKEVARS:-}"
"$CC" --version 2>&1 | head -1 || true

# ------------------------------------------------------------------
say "build (warnings are errors)"
cd "$TOP"
"$MAKEPROG" clobber >/dev/null 2>&1 || true
cp Makefile.top Makefile
# shellcheck disable=SC2086 # MAKEVARS is a list of words
"$MAKEPROG" Makefiles CC="$CC" WERROR=1 PREFIX="$PREFIX" CHOWN=true \
  EXTRA_CFLAGS=-DCONQ_TEST_SEED=4242 ${MAKEVARS:-} >/dev/null
"$MAKEPROG" info
"$MAKEPROG" build
"$MAKEPROG" install >/dev/null
BIN=$PREFIX/bin
DATA=$PREFIX/share/conquerv5
for p in conquer conqrun conqsort; do
  [ -x "$BIN/$p" ] || { echo "FAIL: $p was not installed"; exit 1; }
done
NDOCS=$(ls "$DATA"/*.doc 2>/dev/null | wc -l | tr -d ' ')
[ "$NDOCS" = 16 ] || fail "expected 16 help files to be installed, found $NDOCS"

# ------------------------------------------------------------------
say "no unsafe library calls in the object files"
# (system/popen would involve a shell; the others are unbounded)
UNSAFE=$(for o in Src/*.o Auxil/*.o; do nm -u "$o" 2>/dev/null; done |
  awk '{print $NF}' | sed 's/^_//' |
  grep -E '^(system|popen|gets|strcpy|strcat|sprintf|vsprintf|tmpnam|mktemp)$' |
  sort -u || true)
if [ -n "$UNSAFE" ]; then
  fail "unsafe functions referenced: $UNSAFE"
else
  echo "ok"
fi

# ------------------------------------------------------------------
say "conqsort"
printf '5b\n1a\n\n3c\n1a\n' > "$WORKDIR/sort.in"
"$BIN/conqsort" "$WORKDIR/sort.in" "$WORKDIR/sort.out"
printf '1a\n1a\t\tLast message repeated 1 more time.\n3c\n5b\n' > "$WORKDIR/sort.exp"
if cmp -s "$WORKDIR/sort.out" "$WORKDIR/sort.exp"; then echo ok; else
  fail "conqsort output"; diff -u "$WORKDIR/sort.exp" "$WORKDIR/sort.out" || true; fi
: > "$WORKDIR/empty.in"
"$BIN/conqsort" "$WORKDIR/empty.in" "$WORKDIR/empty.out" ||
  fail "conqsort crashed on empty input"

# ------------------------------------------------------------------
say "create a world"
if [ -z "${PYTHON:-}" ]; then
  echo "FAIL: python 3 is needed to drive the curses interface"; exit 1
fi
KEYS=""
i=0; while [ $i -lt 30 ]; do KEYS="$KEYS ' '"; i=$((i + 1)); done
cd "$WORKDIR"
eval "\"$PYTHON\" \"$TESTS/drive.py\" \"$WORKDIR/genesis.raw\" \
  'y\\n' ' ' 'godpass1\\n' 'godpass1\\n' ' ' 'q' 'y' $KEYS -- \
  \"$BIN/conqrun\" -nc -m -d $CAMPAIGN" || fail "world creation exited with status $?"
if [ ! -s "$DATA/$CAMPAIGN/Data.gz" ]; then
  echo "FAIL: no data file was written; terminal transcript follows"
  tr -c '[:print:]\n' ' ' < "$WORKDIR/genesis.raw" | tail -40
  exit 1
fi
echo "ok: $(ls "$DATA/$CAMPAIGN" | tr '\n' ' ')"

# ------------------------------------------------------------------
say "five turn updates"
OUT=$WORKDIR/out
mkdir -p "$OUT"
t=1; while [ $t -le 5 ]; do
  "$BIN/conqrun" -nc -x -d $CAMPAIGN > "$OUT/update$t.txt" 2>&1 ||
    fail "update $t exited with status $?"
  t=$((t + 1))
done
# the owner column shows whoever ran the test: replace it with "LOGIN"
OWNER=$(printf '%-8.8s' "$(id -un)")
normalize() { grep -v 'Last Update' | sed "s/ $OWNER/ LOGIN   /g"; }
"$BIN/conqrun" -nc -I -d $CAMPAIGN 2>&1 | normalize > "$OUT/stats.txt"
"$BIN/conquer" -nc -s -d $CAMPAIGN 2>&1 | normalize > "$OUT/scores.txt"
for n in 000 001 002 003 004 005; do
  cp "$DATA/$CAMPAIGN/news.$n" "$OUT/news.$n" 2>/dev/null || fail "news.$n missing"
done
echo ok

# ------------------------------------------------------------------
say "compare with the expected results"
if [ "${UPDATE_EXPECTED:-0}" = 1 ]; then
  cp "$OUT"/* "$TESTS/expected/"
  echo "expected results updated"
else
  for f in "$TESTS"/expected/*; do
    b=$(basename "$f")
    if cmp -s "$f" "$OUT/$b"; then
      echo "ok   $b"
    else
      fail "$b differs"
      diff -u "$f" "$OUT/$b" | head -40 || true
    fi
  done
fi

# ------------------------------------------------------------------
say "old compress(1) data files are still read"
if command -v compress >/dev/null 2>&1; then
  cp -R "$DATA/$CAMPAIGN" "$DATA/${CAMPAIGN}z"
  gzip -dc "$DATA/${CAMPAIGN}z/Data.gz" | compress -c > "$DATA/${CAMPAIGN}z/Data.Z"
  rm "$DATA/${CAMPAIGN}z/Data.gz"
  if "$BIN/conqrun" -nc -x -d ${CAMPAIGN}z > "$OUT/compat.txt" 2>&1 &&
     [ -s "$DATA/${CAMPAIGN}z/Data.gz" ] && [ ! -e "$DATA/${CAMPAIGN}z/Data.Z" ]; then
    echo ok
  else
    fail "Data.Z was not converted"; tail -5 "$OUT/compat.txt"
  fi
else
  echo "skipped (no compress program)"
fi

# ------------------------------------------------------------------
cd "$TOP"
"$MAKEPROG" clobber >/dev/null 2>&1 || true
if [ $FAILED = 0 ]; then
  say "ALL TESTS PASSED"
  rm -rf "$WORKDIR"
else
  say "SOME TESTS FAILED (work files left in $WORKDIR)"
fi
exit $FAILED
