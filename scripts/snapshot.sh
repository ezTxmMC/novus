#!/usr/bin/env bash
# Regenerates the bootstrap snapshot (bootstrap/novusc.c) and the embedded
# runtime/stdlib modules from the current sources, verifying the fixpoint.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
cd "$ROOT"

echo "embedding runtime/novus_rt.h and std/*.nv in parallel"
"$NOVUSC" run tools/embed.nv runtime/novus_rt.h > "$WORK/runtime.nv" &
PID_RT=$!
"$NOVUSC" run tools/embedstd.nv std > "$WORK/stdlib.nv" &
PID_STD=$!
wait "$PID_RT"
wait "$PID_STD"
mv "$WORK/runtime.nv" compiler/runtime/runtime.nv
mv "$WORK/stdlib.nv" compiler/std/stdlib.nv

echo "stage A: current sources compiled by $NOVUSC"
NOVUS_CFLAGS="-O1 ${NOVUS_CFLAGS:-}" "$NOVUSC" build compiler/main.nv -o "$WORK/novuscA" > /dev/null
echo "stage B: compiled by stage A"
"$WORK/novuscA" emit compiler/main.nv -o "$WORK/B.c" > /dev/null &
PID_EMIT=$!
"$WORK/novuscA" build compiler/main.nv -o "$WORK/novuscB" > /dev/null &
PID_BUILD=$!
wait "$PID_EMIT"
wait "$PID_BUILD"

echo "stage C: compiled by stage B"
"$WORK/novuscB" emit compiler/main.nv -o "$WORK/C.c" > /dev/null
if ! cmp -s "$WORK/B.c" "$WORK/C.c"; then
    echo "error: no fixpoint - stage B and stage C generate different C" >&2
    diff "$WORK/B.c" "$WORK/C.c" | head -20 >&2
    exit 1
fi
cp "$WORK/C.c" bootstrap/novusc.c
cp "$WORK/novuscB" build/novusc.new
mv -f build/novusc.new build/novusc
echo "ok: bootstrap/novusc.c updated ($(wc -l < bootstrap/novusc.c) lines), build/novusc refreshed"
