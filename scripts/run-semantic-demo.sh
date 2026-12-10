#!/bin/sh
set -eu
cd "$(dirname "$0")/.."

INPUT_FILE="${1:-examples/semantic/complete.tfd}"
OUT_DIR="${2:-demo-output}"
ROOT_DIR="${3:-$(dirname "$INPUT_FILE")}"

if [ ! -x ./build/ternfold ]; then
    sh scripts/build.sh build
fi

mkdir -p "$OUT_DIR"

./build/ternfold tokens "$INPUT_FILE" \
    --classroom-table "$OUT_DIR" \
    --parser-input "$OUT_DIR/symbol-table.json" \
    --trace-dfa \
    > "$OUT_DIR/tokens.txt" 2> "$OUT_DIR/dfa-trace.txt" || {
        rc=$?
        [ "$rc" -le 1 ] || exit "$rc"
    }

./build/ternfold parse-table "$OUT_DIR/symbol-table.json" --tree \
    > "$OUT_DIR/ast-tree.txt" 2> /dev/null || true

./build/ternfold check-table "$OUT_DIR/symbol-table.json" \
    --root "$ROOT_DIR" \
    --semantic-table "$OUT_DIR" \
    --semantic-json "$OUT_DIR/semantic-symbol-table.json" \
    --trace-semantic \
    > "$OUT_DIR/semantic-trace.txt" 2> "$OUT_DIR/diagnostics.txt"
rc=$?

printf 'Symbol Table.txt          : %s/Symbol Table.txt\n' "$OUT_DIR"
printf 'Semantic Symbol Table.txt : %s/Semantic Symbol Table.txt\n' "$OUT_DIR"
printf 'Semantic JSON             : %s/semantic-symbol-table.json\n' "$OUT_DIR"
printf 'Semantic Visual Trace     : %s/semantic-trace.txt (exit %d)\n' "$OUT_DIR" "$rc"
exit "$rc"
