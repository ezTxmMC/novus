#!/usr/bin/env bash
# Cross compiles novusc and the language server novus-lsp for every supported
# platform from one machine in parallel using zig's bundled clang.
#
#   scripts/cross.sh              -> dist/novusc-<target>[.exe] and dist/novus-lsp-<target>[.exe]
#   scripts/cross.sh x86_64-macos -> only that target
#
# Environment:
#   NOVUS_ZIG      zig executable, default: zig from PATH
#   NOVUSC         compiler used to emit the C, default build/novusc
#   NOVUS_DIST     output directory, default dist
#   NOVUS_SRC      main file of the first program, default compiler/main.nv
#   NOVUS_NAME     its name in dist/, default novusc
#   NOVUS_LSP_SRC  main file of the second program, default lsp/main.nv; empty skips it
#   NOVUS_LSP_NAME its name in dist/, default novus-lsp
#   CROSS_JOBS     parallel zig cc workers, default min(nproc, 6)
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ZIG="${NOVUS_ZIG:-zig}"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
DIST="${NOVUS_DIST:-$ROOT/dist}"
SRC="${NOVUS_SRC:-compiler/main.nv}"
NAME="${NOVUS_NAME:-novusc}"
SECOND_SRC="${NOVUS_LSP_SRC-lsp/main.nv}"
SECOND_NAME="${NOVUS_LSP_NAME:-novus-lsp}"
TARGETS="${*:-x86_64-linux-gnu.2.17 aarch64-linux-gnu.2.17 x86_64-linux-musl x86_64-windows-gnu aarch64-windows-gnu x86_64-macos aarch64-macos}"

detect_cross_jobs() {
    if [ -n "${CROSS_JOBS:-}" ]; then
        echo "$CROSS_JOBS"
        return
    fi
    local n=4
    if command -v nproc > /dev/null 2>&1; then
        n="$(nproc)"
    elif command -v sysctl > /dev/null 2>&1; then
        n="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
    fi
    [ "$n" -gt 6 ] && n=6
    [ "$n" -lt 1 ] && n=1
    echo "$n"
}

command -v "$ZIG" > /dev/null || { echo "error: zig not found (set NOVUS_ZIG)" >&2; exit 1; }
mkdir -p "$DIST"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

JOBS="$(detect_cross_jobs)"
echo "emitting C sources (parallel cross jobs: $JOBS)"
C_FIRST="$WORK/$NAME.c"
"$NOVUSC" emit "$ROOT/$SRC" -o "$C_FIRST" > /dev/null &
PID_A=$!
C_SECOND=""
PID_B=""
if [ -n "$SECOND_SRC" ]; then
    C_SECOND="$WORK/$SECOND_NAME.c"
    "$NOVUSC" emit "$ROOT/$SECOND_SRC" -o "$C_SECOND" > /dev/null &
    PID_B=$!
fi
wait "$PID_A"
[ -n "$PID_B" ] && wait "$PID_B"

compile_one() {
    local c_file="$1" base="$2" target="$3" log_file="$4"
    local name="$base-${target%%.*}" libs="-lm"
    case "$target" in
        *windows*) name="$name.exe"; libs="$libs -lws2_32" ;;
        *android*) libs="$libs -ldl -llog" ;;
        *linux*)   libs="$libs -lpthread -ldl" ;;
        *)         libs="$libs -lpthread" ;;
    esac
    if "$ZIG" cc -target "$target" -O2 -ffp-contract=off -fno-math-errno -s "$c_file" -o "$DIST/$name" $libs > "$log_file" 2>&1; then
        rm -f "$DIST/${name%.exe}.pdb" "$DIST/$name.pdb"
        echo "  ok  $target -> dist/$name"
        return 0
    fi
    echo "  FAIL $target -> dist/$name" >&2
    cat "$log_file" >&2
    return 1
}

PIDS=()
FAILED=0
wait_for_slot() {
    while [ "${#PIDS[@]}" -ge "$JOBS" ]; do
        local next=() pid
        for pid in "${PIDS[@]}"; do
            if kill -0 "$pid" 2>/dev/null; then
                next+=("$pid")
            else
                wait "$pid" || FAILED=1
            fi
        done
        if [ "${#next[@]}" -eq "${#PIDS[@]}" ]; then
            wait "${PIDS[0]}" || FAILED=1
            next=("${PIDS[@]:1}")
        fi
        PIDS=("${next[@]+"${next[@]}"}")
    done
}

idx=0
for target in $TARGETS; do
    wait_for_slot
    idx=$((idx + 1))
    compile_one "$C_FIRST" "$NAME" "$target" "$WORK/job-$idx.log" &
    PIDS+=($!)
    if [ -n "$C_SECOND" ]; then
        wait_for_slot
        idx=$((idx + 1))
        compile_one "$C_SECOND" "$SECOND_NAME" "$target" "$WORK/job-$idx.log" &
        PIDS+=($!)
    fi
done

for pid in "${PIDS[@]+"${PIDS[@]}"}"; do
    wait "$pid" || FAILED=1
done

if [ "$FAILED" -ne 0 ]; then
    echo "error: one or more cross-compilation targets failed" >&2
    exit 1
fi
ls -la "$DIST"
