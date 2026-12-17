#!/usr/bin/env bash
# Corpus and fuzz checks of the novus-lsp syntax layer (lsp/DESIGN.md 9.5 items 4 and 5).
# Builds tools and runs independent corpus steps in parallel, merging summaries in canonical order.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
case "$NOVUSC" in /*) ;; *) NOVUSC="$PWD/$NOVUSC" ;; esac
CORPUS="$ROOT/test/lsp/corpus"
GOLDEN="$CORPUS/summary.golden"
TOOLS="$ROOT/test/lsp/tools"
FUZZ_TIMEOUT="${CORPUS_FUZZ_TIMEOUT:-240}"
export FUZZ_TOOL_CAP_SECONDS="${FUZZ_TOOL_CAP_SECONDS:-150}"
UPDATE=0
RUN_FUZZ=1
for argument in "$@"; do
    case "$argument" in
        --update) UPDATE=1 ;;
        --no-fuzz) RUN_FUZZ=0 ;;
        *) echo "usage: test/run_lsp_corpus.sh [--update] [--no-fuzz]" >&2; exit 2 ;;
    esac
done
if [ "$UPDATE" -eq 1 ] && [ "$RUN_FUZZ" -eq 0 ]; then
    echo "corpus: --update needs the fuzz step, do not combine it with --no-fuzz" >&2
    exit 2
fi
. "$CORPUS/corpus_lib.sh"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
FAILED=0

build_tool() {
    "$NOVUSC" build "$TOOLS/$1/main.nv" -o "$WORK/$1" > "$WORK/$1.build" 2>&1 && return 0
    echo "corpus: building $1 failed" >&2
    cat "$WORK/$1.build" >&2
    return 1
}

run_step_bg() {
    local id="$1" title="$2"
    shift 2
    local raw="$WORK/step_$id.raw" sum="$WORK/step_$id.sum" msg="$WORK/step_$id.msg" rcfile="$WORK/step_$id.rc"
    local code=0
    "$@" > "$raw" 2>&1 || code=$?
    grep '^summary ' "$raw" > "$sum" || true
    grep -v '^summary ' "$raw" > "$msg" || true
    echo "$code" > "$rcfile"
}

run_fuzz_tool() {
    if command -v timeout > /dev/null 2>&1; then
        timeout "$FUZZ_TIMEOUT" "$WORK/fuzz_tool" "$ROOT" 2> "$WORK/fuzz.progress"
        return
    fi
    "$WORK/fuzz_tool" "$ROOT" 2> "$WORK/fuzz.progress"
}

# Build all 3 corpus tools in parallel.
build_tool syntax_tool &
PID_B1=$!
build_tool diagnose_tool &
PID_B2=$!
PID_B3=""
if [ "$RUN_FUZZ" -eq 1 ]; then
    build_tool fuzz_tool &
    PID_B3=$!
fi
wait "$PID_B1" || exit 1
wait "$PID_B2" || exit 1
if [ -n "$PID_B3" ]; then
    wait "$PID_B3" || exit 1
fi

EXPECTED_FILES="$(corpus_expected_files "$ROOT")"

# Run all independent corpus checks concurrently.
run_step_bg a "syntax corpus (a)" "$WORK/syntax_tool" "$ROOT" "$CORPUS/known_bad.txt" &
PID_A=$!
run_step_bg b "novusc comparison (b)" "$WORK/syntax_tool" compare "$ROOT" "$NOVUSC" "$CORPUS/different_line.txt" "$CORPUS/semantic_fixtures.txt" &
PID_B=$!
run_step_bg e "own diagnostics report (e)" "$WORK/diagnose_tool" corpus "$ROOT" &
PID_E=$!
PID_C=""
if [ "$RUN_FUZZ" -eq 1 ]; then
    run_step_bg c "fuzz (c)" run_fuzz_tool &
    PID_C=$!
fi
( TOOLS_DIR="$WORK" NOVUSC="$NOVUSC" "$CORPUS/selftest.sh" "$ROOT" "$WORK/syntax_tool" "$WORK/fuzz_tool" > "$WORK/selftest.out" 2>&1; echo $? > "$WORK/selftest.rc" ) &
PID_D=$!

wait "$PID_A"
wait "$PID_B"
wait "$PID_E"
[ -n "$PID_C" ] && wait "$PID_C"
wait "$PID_D"

: > "$WORK/summary.actual"

collect_step() {
    local id="$1" title="$2"
    cat "$WORK/step_$id.sum" >> "$WORK/summary.actual"
    cat "$WORK/step_$id.msg"
    local code
    code="$(cat "$WORK/step_$id.rc")"
    if [ "$code" -ne 0 ]; then
        echo "corpus: $title failed (exit code $code)"
        if [ "$id" = "c" ] && [ -f "$WORK/fuzz.progress" ]; then
            echo "corpus: the fuzz tool was working on: $(tail -n 1 "$WORK/fuzz.progress")"
        fi
        FAILED=1
    fi
}

collect_step a "syntax corpus (a)"
corpus_add_skipped "$WORK/summary.actual" syntax.skipped "$EXPECTED_FILES" '^syntax[.]files[.]'
collect_step b "novusc comparison (b)"
collect_step e "own diagnostics report (e)"
corpus_add_skipped "$WORK/summary.actual" diagnose.skipped "$EXPECTED_FILES" '^diagnose[.]files$'
if [ "$RUN_FUZZ" -eq 1 ]; then
    collect_step c "fuzz (c)"
    corpus_add_skipped "$WORK/summary.actual" fuzz.skipped "$EXPECTED_FILES" '^fuzz[.]files$'
fi
cat "$WORK/selftest.out"
if [ "$(cat "$WORK/selftest.rc")" -ne 0 ]; then
    echo "corpus: selftest (d) failed"
    FAILED=1
fi

if [ "$UPDATE" -eq 1 ]; then
    [ "$FAILED" -eq 0 ] || { echo "corpus: not updating the golden while a step fails"; exit 1; }
    corpus_write_golden "$GOLDEN" "$WORK/summary.actual"
    echo "corpus: wrote $GOLDEN"
    exit 0
fi
if [ "$RUN_FUZZ" -eq 0 ]; then
    sed -i.bak '/^summary fuzz\./d' "$WORK/summary.actual"
    grep -v ' fuzz\.' "$GOLDEN" > "$WORK/golden.partial" 2>/dev/null
    GOLDEN="$WORK/golden.partial"
fi
corpus_compare_golden "$GOLDEN" "$WORK/summary.actual" || FAILED=1
if [ "$FAILED" -ne 0 ]; then
    echo "corpus: FAILED"
    exit 1
fi
echo "corpus: ok ($(grep -c . "$WORK/summary.actual") counters)"
