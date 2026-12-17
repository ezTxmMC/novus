#!/usr/bin/env bash
# Builds novusc from the checked-in C snapshot - the only requirement is a
# C compiler (cc / gcc / clang / zig cc).
#
#   stage0: bootstrap/novusc.c  -> build/novusc0   (the snapshot, -O1)
#   stage1: compiler/*.nv       -> build/novusc1   (skipped when snapshot already matches!)
#   stage2: compiler/*.nv       -> build/novusc    (final -O2 parallel build)
#
# Environment: NOVUS_CC (C compiler, default cc), NOVUS_CFLAGS (extra flags),
# NOVUS_OUT (output directory, default build/).
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${NOVUS_OUT:-$ROOT/build}"
CC="${NOVUS_CC:-cc}"
CFLAGS="${NOVUS_CFLAGS:-}"
export NOVUS_CC="$CC"
export NOVUS_CFLAGS="$CFLAGS"
EXE=""
LIBS="-lm"
case "$(uname -s 2>/dev/null || echo unknown)" in
    MINGW*|MSYS*|CYGWIN*) EXE=".exe"; LIBS="$LIBS -lws2_32" ;;
    *) LIBS="$LIBS -lpthread" ;;
esac

mkdir -p "$OUT"
STAGE1_C="$OUT/.bootstrap-stage1-$$.c"
trap 'rm -f "$STAGE1_C" "$OUT/novusc0$EXE" "$OUT/novusc1$EXE"' EXIT

echo "stage0: $CC bootstrap/novusc.c -> $OUT/novusc0$EXE"
$CC -O1 -ffp-contract=off $CFLAGS "$ROOT/bootstrap/novusc.c" -o "$OUT/novusc0$EXE" $LIBS

echo "stage1: checking compiler/main.nv against snapshot"
"$OUT/novusc0$EXE" emit "$ROOT/compiler/main.nv" -o "$STAGE1_C" > /dev/null
if cmp -s "$STAGE1_C" "$ROOT/bootstrap/novusc.c"; then
    echo "stage2: snapshot matches current sources; building final $OUT/novusc$EXE directly"
    "$OUT/novusc0$EXE" build "$ROOT/compiler/main.nv" -o "$OUT/novusc$EXE" > /dev/null
else
    echo "stage1: compiling compiler/main.nv with the snapshot"
    NOVUS_CFLAGS="-O1 $CFLAGS" "$OUT/novusc0$EXE" build "$ROOT/compiler/main.nv" -o "$OUT/novusc1$EXE" > /dev/null
    echo "stage2: compiling compiler/main.nv with stage1"
    "$OUT/novusc1$EXE" build "$ROOT/compiler/main.nv" -o "$OUT/novusc$EXE" > /dev/null
fi

echo "ok: $OUT/novusc$EXE ($("$OUT/novusc$EXE" version))"
