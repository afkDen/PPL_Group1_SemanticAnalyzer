# Professor demonstration guide

Use this guide during live evaluation (`COSC 303: Programming Language Design`, `BSCS 3-2`, Group 1) to walk through the decoupled Symbol Table to Semantic Symbol Table pipeline, all 11 semantic grading criteria, `W201` unused-variable warnings, and visual traversal traces.

## 1. Run the one-command semantic demonstration

From the source root (after `./scripts/build.ps1 build`), or by running `Run-Windows.cmd` / `Run-Demo.cmd` on Windows or `./Run-Mac.command` on macOS from a release bundle:

```powershell
./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens
```

Show the generated artifacts in `demo-output/`:
- `demo-output/Symbol Table.txt` and `demo-output/symbol-table.json`: lexical output before semantic enrichment.
- `demo-output/Semantic Symbol Table.txt` and `demo-output/semantic-symbol-table.json`: before/after Symbol Table changes showing concrete types, constant/initializer values, use counts, and `W201` status.
- `demo-output/semantic-trace.txt`: visual Scope & Binding Tree, Lexical-to-Semantic diff, and Machine Dependency Schedule (`Edge: next.base -> adjusted`, `ASCII Ready Schedule: base -> adjusted`).
- `demo-output/unused-warning/diagnostics.txt`: `warning[W201]: variable declared but not used` with exit code `0`, skipping `_`-prefixed discard binders.
- `demo-output/invalid-recovery/diagnostics.txt`: multi-error 1-based line and column diagnostics (`exit 1`).

## 2. Prove non-bypass Symbol Table consumption (`check-table`)

```powershell
Copy-Item examples/semantic/unused-warning.tfd build/live_sem.tfd
./build/ternfold.exe tokens build/live_sem.tfd --parser-input build/live_sem.st.json
Remove-Item build/live_sem.tfd
./build/ternfold.exe check-table build/live_sem.st.json --trace-tokens --trace-semantic --semantic-table build
```

Even with `build/live_sem.tfd` deleted, `check-table` streams every token one by one via `tf_symbol_table_next()`, verifies SHA-256, runs full semantic analysis, emits `warning[W201]` with exit `0`, and publishes `build/Semantic Symbol Table.txt`.

## 3. Show all 11 rubric items quickly

Run targeted negative cases directly with `ternfold semantic <file> --diagnostics-json` or text output:
- Input (`E302` type mismatch, `E203` undeclared): `examples/semantic/invalid-input-type.tfd`, `invalid-input-undeclared.tfd`
- Output (`E302`, `E203`): `examples/semantic/invalid-output-type.tfd`, `invalid-output-undeclared.tfd`
- Assignment (`E302`, `E203`): `examples/semantic/invalid-assignment-type.tfd`, `invalid-assignment-undeclared.tfd`
- Condition (`E302`, `E203`): `examples/semantic/invalid-condition-type.tfd`, `invalid-condition-undeclared.tfd`
- Iterative (`E302`, `E203`): `examples/semantic/invalid-iterative-type.tfd`, `invalid-iterative-undeclared.tfd`
- Declaration (`E302`, `E203`, `E202`, `W201`): `examples/semantic/invalid-declaration-type.tfd`, `invalid-declaration-undeclared.tfd`, `invalid-declaration-double.tfd`, `unused-warning.tfd`
- Optional (`E310`, `E303`, `E404`): `examples/semantic/invalid-additional.tfd`, `invalid-cycle.tfd`
- Recovery & messages: `examples/semantic/invalid-recovery.tfd`

## 4. Anticipated professor Q&A

| Question | Direct technical answer |
|---|---|
| How does the Symbol Table change from lexical to semantic? | The lexical stage only knows `IDENTIFIER` and raw lexemes (`unresolved` / `unbound`). `tf_semantic_report_build()` enriches each entry with its resolved `TfSymbolKind`, lexical scope ID (`S1`, `S2`), concrete `TfConcreteType`, bound value/role, reference use count, and `W201` status. |
| Why does `unused-warning.tfd` exit `0` instead of `1`? | `W201` uses `TF_DIAG_WARNING`, not `TF_DIAG_ERROR`. `tf_diagnostic_bag_has_errors()` remains `false` for warnings so valid programs with unused variables still succeed while notifying the author. |
| Why does Ternfold have `let` and `next` instead of `x = x + 1`? | Ternfold bindings (`let`) are immutable; explicit state updates live in `machine` declarations via `next cell = expr;`. Both are checked for type conformance (`E302`) and declaration existence (`E203`). |
| Why is `E404` detected before execution? | `src/machine_plan.c` collects all lexical `next.cell` dependencies and runs Tarjan's SCC cycle detector at compile time so cyclic candidate graphs are rejected statically. |
