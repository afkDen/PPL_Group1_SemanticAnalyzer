# Changes in Symbol Table value (Lexical to Semantic)

Criterion 11 of the Semantic Analyzer grading sheet requires inspectable evidence of how symbol table entries change between the lexical/syntax phase and the semantic phase.

## Before vs. after state

1. **Before semantics (`Symbol Table.txt` and `symbol-table.json`)**:
   - The scanner classifies every identifier token generically as `IDENTIFIER` (`TF_IDENT`).
   - It records lexemes, byte spans, and coordinates, but has no scope IDs, no concrete types (`unresolved`), no bound initializer/state summaries (`unbound`), and no reference counts.
2. **After semantics (`Semantic Symbol Table.txt` and `semantic-symbol-table.json`)**:
   - `ternfold check-table` reads `symbol-table.json` one token at a time through `tf_symbol_table_next()` (never reopening `.tfd`).
   - `tf_semantic_report_build()` (`src/semantic_report.c:318`) matches every user-declared symbol against `TfResolution`, `TfTypedSignatures`, and `TfTypedProgram`.
   - Each row records:
     - `SYMBOL`, `KIND` (`FUNCTION`, `CONSTRUCTOR`, `VARIANT`, `ALIAS`, `PARAMETER`, `LOCAL`, `PATTERN`, `LOOP`, `ENTRY_INPUT`, `MACHINE_INPUT`, `CELL`, `FIELD`)
     - `SCOPE` (`S1`, `S2`, ...) and `LINE:COL`
     - `LEXICAL(BEFORE)`: `IDENTIFIER/unbound`
     - `SEMANTIC_TYPE(AFTER)`: concrete `TfConcreteType` (`Int`, `Float`, `Text`, `Bool`, `List[Int]`, `fn(Int, Int) -> Int`, nominal names)
     - `VALUE_OR_STATE(AFTER)`: constant/literal initializer preview (`10`, `false`, `"hi"`) or semantic role (`<computed>`, `<stdin>`, `<function>`, `<param>`)
     - `USES`: exact lexical + typed projection reference count
     - `STATUS`: `USED`, `DECLARED`, or `UNUSED_WARNING(W201)`

## Inspecting changes live

```powershell
./build/ternfold.exe semantic examples/semantic/unused-warning.tfd --semantic-table demo-output --semantic-json demo-output/semantic-symbol-table.json --trace-semantic
```

Look at `demo-output/Semantic Symbol Table.txt` or the `=== 2. Symbol Table Enrichment (Lexical -> Semantic) ===` block on `stdout` to compare before and after entries side by side.
