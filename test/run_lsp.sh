#!/usr/bin/env bash
# Protocol tests of novus-lsp (DESIGN 9.5-2). Runs scenarios in parallel
# (LSP_JOBS, default min(nproc, 8)) with isolated workspaces and deterministic output.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
BIN="${NOVUS_LSP_BIN:-$ROOT/build/novus-lsp}"
LIMIT="${LSP_TIMEOUT:-60}"
LIB="$ROOT/test/lsp/lib.sh"
UPDATE=0
if [ "${1:-}" = "--update" ]; then
    UPDATE=1
    shift
fi
FILTER="${1:-}"
EXACT=0
if [ -n "$FILTER" ] && { [ -f "$ROOT/test/lsp/$FILTER/session.jsonl" ] || [ -f "$ROOT/test/lsp/$FILTER/input.sh" ]; }; then
    EXACT=1
fi

detect_lsp_jobs() {
    if [ "$UPDATE" = 1 ]; then
        echo 1
        return
    fi
    if [ -n "${LSP_JOBS:-}" ]; then
        echo "$LSP_JOBS"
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

JOBS="$(detect_lsp_jobs)"
export NOVUS_LSP_TEST=1
WORK="$(mktemp -d)"
[ -n "${KEEP_WORK:-}" ] || trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/res"

build_server() {
    [ -n "${NOVUS_LSP_BIN:-}" ] && return 0
    if [ -x "$BIN" ] && [ -z "$(find "$ROOT/lsp" "$ROOT/compiler/std" -name '*.nv' -newer "$BIN" -print -quit 2>/dev/null)" ]; then
        return 0
    fi
    echo "building $BIN"
    mkdir -p "$(dirname "$BIN")"
    "$NOVUSC" build "$ROOT/lsp/main.nv" -o "$BIN"
}

run_limited() {
    local seconds="$1"
    shift
    if command -v timeout > /dev/null 2>&1; then
        timeout "$seconds" "$@"
        return $?
    fi
    "$@"
}

selected() {
    [ -z "$FILTER" ] && return 0
    if [ "$EXACT" = 1 ]; then
        [ "$1" = "$FILTER" ]
        return $?
    fi
    [[ "$1" == *"$FILTER"* ]]
}

frame_lines() {
    local line length
    while IFS= read -r line || [ -n "$line" ]; do
        line="${line//@ROOTURI@/$3}"
        line="${line//@ROOT@/$2}"
        line="${line//@TMP@/$4}"
        length="$(printf '%s' "$line" | LC_ALL=C wc -c | tr -d ' ')"
        printf 'Content-Length: %s\r\n\r\n%s' "$length" "$line"
    done < "$1"
}

deframe() {
    local header length=0
    exec 3< "$1"
    while IFS= read -r -u 3 header; do
        header="${header%$'\r'}"
        case "$header" in
            [Cc]ontent-[Ll]ength:*) length="${header#*:}"; length="${length// /}" ;;
            "") LC_ALL=C head -c "$length" <&3; echo ;;
        esac
    done
    exec 3<&-
}

hide_capabilities() {
    LC_ALL=C awk '
    {
        marker = "\"result\":{\"capabilities\":{"
        at = index($0, marker)
        if (at == 0) { print; next }
        start = at + length("\"result\":{\"capabilities\":")
        depth = 0; inString = 0; escaped = 0; stop = 0
        for (pos = start; pos <= length($0); pos++) {
            c = substr($0, pos, 1)
            if (inString) {
                if (escaped) { escaped = 0 }
                else if (c == "\\") { escaped = 1 }
                else if (c == "\"") { inString = 0 }
                continue
            }
            if (c == "\"") { inString = 1 }
            else if (c == "{") { depth++ }
            else if (c == "}") { depth--; if (depth == 0) { stop = pos; break } }
        }
        if (stop == 0) { print; next }
        print substr($0, 1, start - 1) "\"@CAPABILITIES@\"" substr($0, stop + 1)
    }' "$1"
}

restore_placeholders() {
    local line
    while IFS= read -r line || [ -n "$line" ]; do
        line="${line//"$3"/@ROOTURI@}"
        line="${line//"$2"/@ROOT@}"
        line="${line//"$4"/@TMP@}"
        printf '%s\n' "$line"
    done < "$1" | sed -E 's/novus-lsp-std-[0-9]+-[0-9]+/novus-lsp-std-@FINGERPRINT@/g'
}

read_env() {
    local line
    ENV_ARGS=()
    [ -f "$1/env" ] || return 0
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            "" | "#"*) continue ;;
        esac
        if ! [[ "$line" =~ ^[A-Za-z_][A-Za-z0-9_]*= ]]; then
            echo "FAIL $(basename "$1"): the line '$line' of its env file is no NAME=value"
            return 1
        fi
        line="${line//@ROOTURI@/$3}"
        line="${line//@ROOT@/$2}"
        line="${line//@TMP@/$4}"
        ENV_ARGS+=("$line")
    done < "$1/env"
}

start_server() {
    local dir="$1" name="$2" workspace="$3" uri="$4" tmp="$5" limit="$6"
    if [ -f "$dir/input.sh" ]; then
        (cd "$dir" && ROOT="$workspace" ROOTURI="$uri" TMPROOT="$tmp" LSP_LIB="$LIB" bash input.sh 2> "$WORK/$name/input.err") \
            | (cd "$workspace" && TMPDIR="$tmp" run_limited "$limit" env ${ENV_ARGS[@]+"${ENV_ARGS[@]}"} "$BIN" > "$WORK/$name/raw" 2> "$WORK/$name/stderr"; echo $? > "$WORK/$name/rc")
        return 0
    fi
    frame_lines "$dir/session.jsonl" "$workspace" "$uri" "$tmp" > "$WORK/$name/input"
    (cd "$workspace" && TMPDIR="$tmp" run_limited "$limit" env ${ENV_ARGS[@]+"${ENV_ARGS[@]}"} "$BIN" < "$WORK/$name/input" > "$WORK/$name/raw" 2> "$WORK/$name/stderr"; echo $? > "$WORK/$name/rc")
}

scenario_differs() {
    local dir="$1" name="$2" rc="$3" expected_rc="$4"
    if [ "$rc" != "$expected_rc" ]; then
        { echo "exit code $rc, expected $expected_rc"; head -5 "$WORK/$name/stderr"; } > "$WORK/$name/why"
        return 0
    fi
    if ! diff -u "$dir/expected.jsonl" "$WORK/$name/actual" > "$WORK/$name/diff"; then
        { echo "output differs"; head -30 "$WORK/$name/diff"; } > "$WORK/$name/why"
        return 0
    fi
    return 1
}

run_scenario_worker() {
    local seq="$1" dir="$2" name rc expected_rc=0 workspace uri tmp limit="$LIMIT"
    local out="$WORK/res/$seq.out" st="$WORK/res/$seq.status"
    name="$(basename "$dir")"
    workspace="$WORK/$name/workspace"
    tmp="$WORK/$name/tmp"
    mkdir -p "$workspace" "$tmp"
    [ -d "$dir/files" ] && cp -R "$dir/files/." "$workspace/"
    uri="file://$workspace"
    [ -f "$dir/limit" ] && limit="$(tr -d ' \n' < "$dir/limit")"
    [ -f "$dir/expected.rc" ] && expected_rc="$(tr -d ' \n' < "$dir/expected.rc")"
    if ! read_env "$dir" "$workspace" "$uri" "$tmp" > "$out" 2>&1; then
        echo "fail" > "$st"
        return 0
    fi
    start_server "$dir" "$name" "$workspace" "$uri" "$tmp" "$limit"
    rc="$(cat "$WORK/$name/rc")"
    deframe "$WORK/$name/raw" > "$WORK/$name/lines"
    if [ -f "$dir/keep-capabilities" ]; then
        cp "$WORK/$name/lines" "$WORK/$name/shown"
    else
        hide_capabilities "$WORK/$name/lines" > "$WORK/$name/shown"
    fi
    restore_placeholders "$WORK/$name/shown" "$workspace" "$uri" "$tmp" > "$WORK/$name/actual"
    if [ "$UPDATE" = 1 ]; then
        cp "$WORK/$name/actual" "$dir/expected.jsonl"
        echo "updated $name (exit code $rc)" > "$out"
        echo "pass" > "$st"
        return 0
    fi
    if scenario_differs "$dir" "$name" "$rc" "$expected_rc"; then
        if [ -f "$dir/pending" ]; then
            echo "pend $name ($(head -1 "$dir/pending"))" > "$out"
            echo "pend" > "$st"
        else
            { echo "FAIL $name ($(head -1 "$WORK/$name/why"))"; tail -n +2 "$WORK/$name/why"; } > "$out"
            echo "fail" > "$st"
        fi
        return 0
    fi
    if [ -f "$dir/pending" ]; then
        echo "ok   $name (it passes now: remove $dir/pending)" > "$out"
    else
        echo "ok   $name" > "$out"
    fi
    echo "pass" > "$st"
}

PIDS=()
TOTAL=0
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

build_server || { echo "FAIL: the server does not build"; exit 1; }

for dir in "$ROOT"/test/lsp/*/; do
    clean="${dir%/}"
    name="$(basename "$clean")"
    [ -f "$clean/session.jsonl" ] || [ -f "$clean/input.sh" ] || continue
    selected "$name" || continue
    TOTAL=$((TOTAL + 1))
    if [ "$JOBS" -le 1 ]; then
        run_scenario_worker "$TOTAL" "$clean"
    else
        wait_slot
        run_scenario_worker "$TOTAL" "$clean" &
        PIDS+=($!)
    fi
done

for pid in "${PIDS[@]+"${PIDS[@]}"}"; do
    wait "$pid" || true
done

pass=0
failed=0
pending=0
i=1
while [ "$i" -le "$TOTAL" ]; do
    cat "$WORK/res/$i.out"
    case "$(cat "$WORK/res/$i.status")" in
        pass) pass=$((pass + 1)) ;;
        pend) pending=$((pending + 1)) ;;
        *)    failed=$((failed + 1)) ;;
    esac
    i=$((i + 1))
done

if [[ -z "$FILTER" || "lint-fixture" == *"$FILTER"* ]]; then
    output="$(bash "$ROOT/test/lsp/tools/lint_fixture/run.sh" 2>&1)"
    if [ $? = 0 ]; then
        echo "$output"
        pass=$((pass + $(echo "$output" | grep -c '^ok')))
    else
        echo "$output"
        failed=$((failed + 1))
    fi
fi

echo "$pass passed, $failed failed, $pending pending"
[ "$failed" = 0 ]
