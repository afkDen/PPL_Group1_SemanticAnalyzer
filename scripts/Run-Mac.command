#!/bin/sh
set -eu
caller_pwd=$PWD
cd "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
case "$(uname -m)" in
  arm64) target=macos-arm64 ;;
  x86_64) target=macos-x64 ;;
  *) echo 'Supported Macs: Apple Silicon (arm64) or Intel (x86_64).' >&2; exit 2 ;;
esac
mkdir -p demo-output demo-output/unused-warning demo-output/invalid-recovery
bin="./bin/$target/ternfold"

if [ "$#" -eq 0 ] || [ "${1-}" = "--demo" ] || [ "${1-}" = "--batch" ]; then
  src_complete="source/examples/semantic/complete.tfd"
  src_root="source/examples/semantic"
  src_warn="source/examples/semantic/unused-warning.tfd"
  src_invalid="source/examples/semantic/invalid-recovery.tfd"
  rm -f demo-output/symbol-table.json
  printf '=== Step 1: Lexical Analysis (complete) ===\n'
  "$bin" tokens "$src_complete" --classroom-table demo-output --parser-input demo-output/symbol-table.json --trace-dfa > demo-output/tokens.txt 2> demo-output/dfa-trace.txt
  "$bin" parse-table demo-output/symbol-table.json --tree > demo-output/ast-tree.txt 2> demo-output/ast-diagnostics.txt || :
  printf '=== Step 2: Semantic Analysis (one token at a time from symbol-table.json) ===\n'
  rc=0
  "$bin" check-table demo-output/symbol-table.json --root "$src_root" --semantic-table demo-output --semantic-json demo-output/semantic-symbol-table.json --trace-tokens --trace-semantic > demo-output/semantic-trace.txt 2> demo-output/token-stream-trace.txt || rc=$?
  "$bin" check-table demo-output/symbol-table.json --root "$src_root" --diagnostics-json > demo-output/semantic-summary.txt 2> demo-output/diagnostics.json || rc=$?
  printf '=== Step 3: Non-blocking W201 Unused Variable Warning ===\n'
  "$bin" semantic "$src_warn" --semantic-table demo-output/unused-warning --semantic-json demo-output/unused-warning/semantic-symbol-table.json --trace-semantic > demo-output/unused-warning/semantic-trace.txt 2> demo-output/unused-warning/diagnostics.txt || :
  printf '=== Step 4: Multi-Error Semantic Recovery & Line Numbers ===\n'
  "$bin" semantic "$src_invalid" --semantic-table demo-output/invalid-recovery > demo-output/invalid-recovery/semantic-summary.txt 2> demo-output/invalid-recovery/diagnostics.txt || :
  printf 'Done. Outputs written to "%s/demo-output/"\n' "$PWD"
  if [ "$#" -eq 0 ] && [ -t 0 ]; then
    printf 'Press Return to close.\n'
    read -r unused || :
  fi
  exit "$rc"
fi

case "$1" in
  /*) input_file="$1" ;;
  *) input_file="$caller_pwd/$1" ;;
esac
input_dir=$(dirname -- "$input_file")
rm -f demo-output/symbol-table.json
printf '=== Step 1: Lexical Analysis (%s) ===\n' "$input_file"
rc_lex=0
"$bin" tokens "$input_file" --classroom-table demo-output --parser-input demo-output/symbol-table.json --trace-dfa > demo-output/tokens.txt 2> demo-output/dfa-trace.txt || rc_lex=$?
if [ ! -f demo-output/symbol-table.json ]; then
  cat demo-output/dfa-trace.txt >&2
  exit "$rc_lex"
fi
"$bin" parse-table demo-output/symbol-table.json --tree > demo-output/ast-tree.txt 2> demo-output/ast-diagnostics.txt || :
printf '=== Step 2: Semantic Analysis (one token at a time from symbol-table.json) ===\n'
rc=0
"$bin" check-table demo-output/symbol-table.json --root "$input_dir" --semantic-table demo-output --semantic-json demo-output/semantic-symbol-table.json --trace-tokens --trace-semantic > demo-output/semantic-trace.txt 2> demo-output/token-stream-trace.txt || rc=$?
"$bin" check-table demo-output/symbol-table.json --root "$input_dir" --diagnostics-json > demo-output/semantic-summary.txt 2> demo-output/diagnostics.json || rc=$?
printf 'Done. Outputs written to "%s/demo-output/"\n' "$PWD"
exit "$rc"
