#!/usr/bin/env bash
# Robustness tests of novus-lsp (written in Novus).
#   test/lsp/robust/run.sh [--full]   NOVUS_LSP_BIN=<binary> (default build/novus-lsp), WORK=<scratch dir without spaces>
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
NOVUSC="${NOVUSC:-$ROOT/build/novusc}"
BIN="${NOVUS_LSP_BIN:-$ROOT/build/novus-lsp}"
WORK="${WORK:-$(mktemp -d /tmp/novus-lsp-robust.XXXXXX)}"
mkdir -p "$WORK"
case "$WORK" in *" "*) echo "WORK must not contain spaces" >&2; exit 2 ;; esac
MODE_FUZZ=(--stride 12 --per-file-variants 3)
MODE_ABUSE=(--quick)
if [ "${1:-}" = "--full" ]; then
    MODE_FUZZ=(--per-file-variants 6)
    MODE_ABUSE=()
fi
status=0
"$NOVUSC" run "$HERE/fuzz_features.nv" --bin "$BIN" --out "$WORK/fuzz" --jobs "${JOBS:-8}" --known "$HERE/known_findings.txt" "${MODE_FUZZ[@]}" || status=1
"$NOVUSC" run "$HERE/abuse.nv" --bin "$BIN" --work "$WORK/abuse" --xfail "$HERE/expected_failures.txt" "${MODE_ABUSE[@]}" || status=1
exit $status
