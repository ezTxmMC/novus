#!/usr/bin/env bash
# Golden tests: every test/cases/<name>.nv (or test/cases/<name>/main.nv) is
# compiled and run with novusc; stdout+stderr must match <name>.golden and
# the exit code must match <name>.rc (default 0).
#
#   test/run_tests.sh            run everything (parallel across CPU cores)
#   test/run_tests.sh -j 4       run with 4 parallel workers (or TEST_JOBS=4)
#   test/run_tests.sh classes    run tests whose name contains "classes"
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
export NOVUSC
JOBS="${TEST_JOBS:-}"
if [ "${1:-}" = "-j" ] && [ -n "${2:-}" ]; then
    JOBS="$2"
    shift 2
fi
FILTER="${1:-}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
export NOVUS_CFLAGS="${NOVUS_CFLAGS:--O0}"
export NOVUS_CACHE="${NOVUS_CACHE:-$WORK/cache}"
CASE_SECONDS="${CASE_SECONDS:-300}"

on_windows() {
    case "$(uname -s 2>/dev/null)" in MINGW* | MSYS* | CYGWIN*) return 0 ;; esac
    return 1
}

detect_jobs() {
    if [ -n "$JOBS" ]; then
        echo "$JOBS"
        return
    fi
    if on_windows; then
        echo 4
        return
    fi
    local n=4
    if command -v nproc > /dev/null 2>&1; then
        n="$(nproc)"
    elif command -v sysctl > /dev/null 2>&1; then
        n="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
    fi
    [ "$n" -gt 8 ] && n=8
    [ "$n" -lt 1 ] && n=1
    echo "$n"
}

JOBS="$(detect_jobs)"
mkdir -p "$WORK/res" "$WORK/cases"

with_timeout() {
    local seconds="$1"
    shift
    if command -v timeout > /dev/null; then
        timeout "$seconds" "$@"
    elif command -v gtimeout > /dev/null; then
        gtimeout "$seconds" "$@"
    elif command -v perl > /dev/null; then
        perl -e 'alarm shift; exec @ARGV or die "exec: $!"' "$seconds" "$@"
    else
        "$@"
    fi
}

if ! command -v timeout > /dev/null && ! command -v gtimeout > /dev/null && ! command -v perl > /dev/null; then
    echo "warning: no timeout, gtimeout or perl: a hanging case cannot be stopped" >&2
fi

available_mb() {
    if [ -r /proc/meminfo ]; then
        awk '/^MemAvailable:/ { print int($2 / 1024) }' /proc/meminfo
        return
    fi
    if command -v sysctl > /dev/null; then
        local bytes
        bytes="$(sysctl -n hw.memsize 2> /dev/null)" && echo $((bytes / 1048576))
    fi
}

stdin_for() {
    local base="$1" cdir="$2" generated fifo
    if [ -f "$base.stdin.open" ]; then
        fifo="$cdir/stdin.open"
        mkfifo "$fifo"
        echo "$fifo"
        return
    fi
    if [ -f "$base.stdin" ]; then
        echo "$base.stdin"
        return
    fi
    if [ -f "$base.stdin.sh" ]; then
        generated="$cdir/gen.stdin"
        bash "$base.stdin.sh" > "$generated"
        echo "$generated"
        return
    fi
    echo "/nonexistent"
}

run_with_open_stdin() {
    local dir="$1" fifo="$2" source="$3" seconds="$4"
    shift 4
    exec 7<>"$fifo"
    (cd "$dir" && with_timeout "$seconds" "$NOVUSC" run "$source" "$@") < "$fifo"
    local rc=$?
    exec 7>&-
    return $rc
}

lacks_memory() {
    local needed available
    [ -f "$1" ] || return 1
    needed="$(cat "$1")"
    available="$(available_mb)"
    [ -n "$available" ] && [ "$available" -lt "$needed" ]
}

# Pre-warm the precompiled runtime .o + PCH once before fanning out workers.
warm_runtime_cache() {
    [ "$JOBS" -le 1 ] && return 0
    local probe="$WORK/warm.nv"
    printf 'method main {\n    println "warm"\n}\n' > "$probe"
    "$NOVUSC" run "$probe" > /dev/null 2>&1 || true
}

PIDS=()
TOTAL_JOBS=0

wait_slot() {
    while [ "${#PIDS[@]}" -ge "$JOBS" ]; do
        local next=() pid
        for pid in "${PIDS[@]}"; do
            if kill -0 "$pid" 2>/dev/null; then
                next+=("$pid")
            else
                wait "$pid" || true
            fi
        done
        if [ "${#next[@]}" -eq "${#PIDS[@]}" ]; then
            wait "${PIDS[0]}" || true
            next=("${PIDS[@]:1}")
        fi
        PIDS=("${next[@]+"${next[@]}"}")
    done
}

exec_case_worker() {
    local seq="$1" name="$2" source="$3" golden="$4" rcfile="$5" argsfile="$6" stdinbase="$7" dir="$8"
    local cdir="$WORK/cases/$seq" out="$WORK/res/$seq.out" st="$WORK/res/$seq.status"
    local expected_rc=0 args=() seconds="$CASE_SECONDS" base="${source%.nv}" stdinfile="/nonexistent"
    mkdir -p "$cdir"
    [ -f "$base.timeout" ] && seconds="$(cat "$base.timeout")"
    if lacks_memory "$base.needs_mb"; then
        echo "skip $name (needs $(cat "$base.needs_mb") MiB of free memory)" > "$out"
        echo "skip" > "$st"
        return 0
    fi
    if [ -f "$base.posix_only" ] && on_windows; then
        echo "skip $name (needs a POSIX shell)" > "$out"
        echo "skip" > "$st"
        return 0
    fi
    [ -n "$stdinbase" ] && stdinfile="$(stdin_for "$stdinbase" "$cdir")"
    [ -f "$rcfile" ] && expected_rc="$(cat "$rcfile")"
    [ -f "$argsfile" ] && read -r -a args < "$argsfile"
    local rel="$source"
    case "$source" in
        "$dir"/*) rel="${source#"$dir"/}" ;;
    esac
    if [ -p "$stdinfile" ]; then
        run_with_open_stdin "$dir" "$stdinfile" "$rel" "$seconds" ${args[@]+"${args[@]}"} > "$cdir/raw" 2>&1
    elif [ -f "$stdinfile" ]; then
        (cd "$dir" && with_timeout "$seconds" "$NOVUSC" run "$rel" ${args[@]+"${args[@]}"}) < "$stdinfile" > "$cdir/raw" 2>&1
    else
        (cd "$dir" && with_timeout "$seconds" "$NOVUSC" run "$rel" ${args[@]+"${args[@]}"}) < /dev/null > "$cdir/raw" 2>&1
    fi
    local rc=$?
    tr -d '\r' < "$cdir/raw" > "$cdir/actual"
    if [ "$rc" != "$expected_rc" ]; then
        { echo "FAIL $name (exit code $rc, expected $expected_rc)"; head -20 "$cdir/actual"; } > "$out"
        echo "fail" > "$st"
    elif ! diff -u "$golden" "$cdir/actual" > "$cdir/diff"; then
        { echo "FAIL $name (output differs)"; head -40 "$cdir/diff"; } > "$out"
        echo "fail" > "$st"
    else
        echo "ok   $name" > "$out"
        echo "pass" > "$st"
    fi
}

schedule_case() {
    local name="$1"
    [[ -n "$FILTER" && "$name" != *"$FILTER"* ]] && return 0
    TOTAL_JOBS=$((TOTAL_JOBS + 1))
    local seq="$TOTAL_JOBS"
    if [ "$JOBS" -le 1 ]; then
        exec_case_worker "$seq" "$@"
        return 0
    fi
    wait_slot
    exec_case_worker "$seq" "$@" &
    PIDS+=($!)
}

exec_runtime_worker() {
    local seq="$1" source="$2" name="$3"
    local cdir="$WORK/cases/$seq" out="$WORK/res/$seq.out" st="$WORK/res/$seq.status"
    mkdir -p "$cdir"
    local binary="$cdir/runtime-$name"
    if ! "${NOVUS_CC:-cc}" -O0 -w "$source" -o "$binary" -lm -lpthread > "$cdir/raw" 2>&1; then
        { echo "FAIL runtime/$name (does not compile)"; head -20 "$cdir/raw"; } > "$out"
        echo "fail" > "$st"
    elif ! with_timeout "$CASE_SECONDS" "$binary" > "$cdir/raw" 2>&1; then
        { echo "FAIL runtime/$name (exit code $?)"; head -20 "$cdir/raw"; } > "$out"
        echo "fail" > "$st"
    elif ! diff -u "${source%.c}.golden" "$cdir/raw" > "$cdir/diff"; then
        { echo "FAIL runtime/$name (output differs)"; head -40 "$cdir/diff"; } > "$out"
        echo "fail" > "$st"
    else
        echo "ok   runtime/$name" > "$out"
        echo "pass" > "$st"
    fi
}

schedule_runtime() {
    local source="$1" name
    name="$(basename "$source" .c)"
    [[ -n "$FILTER" && "runtime/$name" != *"$FILTER"* ]] && return 0
    TOTAL_JOBS=$((TOTAL_JOBS + 1))
    local seq="$TOTAL_JOBS"
    if [ "$JOBS" -le 1 ]; then
        exec_runtime_worker "$seq" "$source" "$name"
        return 0
    fi
    wait_slot
    exec_runtime_worker "$seq" "$source" "$name" &
    PIDS+=($!)
}

warm_runtime_cache

for entry in "$ROOT"/test/cases/*; do
    if [ -d "$entry" ]; then
        name="$(basename "$entry")"
        schedule_case "$name" "$entry/main.nv" "$entry/main.golden" "$entry/main.rc" "$entry/main.args" "$entry/main" "$entry"
    else
        case "$entry" in
            *.nv) ;;
            *) continue ;;
        esac
        name="$(basename "$entry" .nv)"
        base="${entry%.nv}"
        schedule_case "$name" "$entry" "$base.golden" "$base.rc" "$base.args" "$base" "$ROOT/test/cases"
    fi
done

if ! on_windows; then
    for source in "$ROOT"/test/runtime/*.c; do
        schedule_runtime "$source"
    done
fi

schedule_case "syntax" "$ROOT/test/syntax.nv" "$ROOT/test/syntax.golden" "/nonexistent" "/nonexistent" "" "$ROOT/test"
mkdir -p "$WORK/ex_mccloud" "$WORK/ex_shapes"
schedule_case "examples/mccloud" "$ROOT/examples/mccloud/main.nv" "$ROOT/examples/mccloud/main.golden" "$ROOT/examples/mccloud/main.rc" "/nonexistent" "" "$WORK/ex_mccloud"
schedule_case "examples/shapes" "$ROOT/examples/shapes/main.nv" "$ROOT/examples/shapes/main.golden" "/nonexistent" "/nonexistent" "" "$WORK/ex_shapes"

WC_DIR="$WORK/wordcount_dir"
mkdir -p "$WC_DIR"
echo "the cat and the dog" > "$WC_DIR/words.txt"
echo "The cat sat" >> "$WC_DIR/words.txt"
echo "words.txt" > "$WC_DIR/wc.args"
schedule_case "examples/wordcount" "$ROOT/examples/wordcount/main.nv" "$ROOT/examples/wordcount/main.golden" "/nonexistent" "$WC_DIR/wc.args" "" "$WC_DIR"

if [[ -z "$FILTER" || "examples/todo" == *"$FILTER"* ]]; then
    TOTAL_JOBS=$((TOTAL_JOBS + 1))
    seq="$TOTAL_JOBS"
    run_todo() {
        local s="$1" cdir="$WORK/cases/$1" out="$WORK/res/$1.out" st="$WORK/res/$1.status"
        mkdir -p "$cdir"
        ( cd "$cdir" && for cmd in 'add "buy milk"' 'add "walk dog"' 'list' 'done 0' 'list' ''; do
            eval "\"$NOVUSC\" run \"$ROOT/examples/todo/main.nv\" $cmd"
        done ) 2>&1 | tr -d '\r' > "$cdir/todo.actual"
        if diff -u "$ROOT/examples/todo/main.golden" "$cdir/todo.actual" > "$cdir/diff"; then
            echo "ok   examples/todo" > "$out"
            echo "pass" > "$st"
        else
            { echo "FAIL examples/todo"; head -40 "$cdir/diff"; } > "$out"
            echo "fail" > "$st"
        fi
    }
    if [ "$JOBS" -le 1 ]; then
        run_todo "$seq"
    else
        wait_slot
        run_todo "$seq" &
        PIDS+=($!)
    fi
fi

if [[ -z "$FILTER" || "examples/web" == *"$FILTER"* ]]; then
    TOTAL_JOBS=$((TOTAL_JOBS + 1))
    seq="$TOTAL_JOBS"
    run_web_check() {
        local cdir="$WORK/cases/$1" out="$WORK/res/$1.out" st="$WORK/res/$1.status"
        mkdir -p "$cdir"
        if (cd "$ROOT/examples/web" && "$NOVUSC" check main.nv) > "$cdir/web.out" 2>&1; then
            echo "ok   examples/web" > "$out"
            echo "pass" > "$st"
        else
            { echo "FAIL examples/web"; head -20 "$cdir/web.out"; } > "$out"
            echo "fail" > "$st"
        fi
    }
    if [ "$JOBS" -le 1 ]; then
        run_web_check "$seq"
    else
        wait_slot
        run_web_check "$seq" &
        PIDS+=($!)
    fi
fi

for pid in "${PIDS[@]+"${PIDS[@]}"}"; do
    wait "$pid" || true
done

pass=0
failed=0
skipped=0
i=1
while [ "$i" -le "$TOTAL_JOBS" ]; do
    cat "$WORK/res/$i.out"
    case "$(cat "$WORK/res/$i.status")" in
        pass) pass=$((pass + 1)) ;;
        skip) skipped=$((skipped + 1)) ;;
        *)    failed=$((failed + 1)) ;;
    esac
    i=$((i + 1))
done

echo "$pass passed, $failed failed, $skipped skipped"
[ "$failed" = 0 ]
