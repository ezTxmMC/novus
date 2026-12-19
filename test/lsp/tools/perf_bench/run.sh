#!/usr/bin/env bash
# Performance and memory scenarios of novus-lsp (lsp/DESIGN.md 8.9 and 9.2). Written in Novus.
#
#   test/lsp/tools/perf_bench/run.sh BINARY WORKDIR            budgets + the quick scenarios
#   test/lsp/tools/perf_bench/run.sh BINARY WORKDIR NAME...    only these scenarios
#
# WORKDIR must not contain a space (project.nv cannot hold one); workloads are generated on first use.
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../../.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
BINARY="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
WORK="$2"
shift 2

mkdir -p "$WORK"
RUNNER="$WORK/perf_bench_runner"
"$NOVUSC" build "$HERE/main.nv" -o "$RUNNER" || exit 1
"$RUNNER" prepare "$WORK" > /dev/null || exit 1
if [ $# -eq 0 ]; then
    "$RUNNER" budgets "$BINARY" "$HERE" || exit 1
    set -- startup sizes edit diag deps checks storm openclose rebuild block
fi
for name in "$@"; do
    echo "== $name"
    case "$name" in
        index) "$RUNNER" run index "$BINARY" "$WORK" "$HERE" "$WORK/syn500" pkg040/f05.nv ;;
        rebuild) "$RUNNER" run rebuild "$BINARY" "$WORK" "$HERE" "$WORK/syn500" pkg040/f05.nv ;;
        refs) "$RUNNER" run refs "$BINARY" "$WORK" "$HERE" "$WORK/syn500" pkg040/f05.nv step1 limit ;;
        real) "$RUNNER" run real "$BINARY" "$WORK" "$HERE" "$ROOT" compiler/nvh/transpile.nv ;;
        session) "$RUNNER" run session "$BINARY" "$WORK" "$HERE" "$WORK/size2000" main.nv 10000 ;;
        huge) "$RUNNER" run huge "$BINARY" "$WORK" "$HERE" huge10k 70 ;;
        huge2) "$RUNNER" run huge2 "$BINARY" "$WORK" "$HERE" huge10k ;;
        checks) "$RUNNER" run checks "$BINARY" "$WORK" "$HERE" 3000 onSave ;;
        storm) "$RUNNER" run storm "$BINARY" "$WORK" "$HERE" 30000 ;;
        mem2 | block) "$RUNNER" run "$name" "$BINARY" "$WORK" "$HERE" 2000 ;;
        leak) "$RUNNER" run leak "$BINARY" "$WORK" "$HERE" 2000 sem 300 ;;
        *) "$RUNNER" run "$name" "$BINARY" "$WORK" "$HERE" ;;
    esac
done
