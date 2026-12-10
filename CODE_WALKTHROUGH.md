# Code walkthrough

This guide traces the Ternfold C17 semantic analyzer from `src/compiler_main.c` through sequential Symbol Table loading, module and scope resolution, type signature building, expression/pattern typechecking, machine scheduling, unused-variable `W201` checking, and before/after Symbol Table reporting.

## Repository layout

| Path | Role |
|---|---|
| `include/ternfold/` | Public C17 headers (`semantic_report.h`, `symbol_table.h`, `visual_trace.h`, `resolve.h`, `types.h`, `check.h`, `machine_plan.h`, `diagnostics.h`, `parser.h`, `ast.h`, `lexer.h`, `source_manager.h`). |
| `src/compiler_main.c` | CLI entry point dispatching `semantic`, `check-table`, `check`, `plan`, `tokens`, `parse-table`, `ast`, and downstream compiler commands. |
| `src/resolve.c` | Module import graph loader, lexical scope builder, declaration binder, and symbol/capture resolver (`E201`-`E208`). |
| `src/typed_signatures.c`, `src/types.c`, `src/type_operators.c` | Interned `TfTypeStore`, nominal dependency checks, and declaration signature builder. |
| `src/check.c`, `src/check_constants.c`, `src/check_builtins.c`, `src/check_pipeline.c`, `src/typed_patterns.c`, `src/pattern_coverage.c` | Expression, statement, declaration, operator, constant, and exhaustive pattern typechecker (`E301`-`E312`). |
| `src/machine_plan.c`, `src/plan_dump.c` | Machine candidate dependency collector, Tarjan SCC cycle detector (`E404`), and ASCII-ordered ready scheduler (`E401`-`E407`). |
| `src/semantic_report.c` | Before/after `Semantic Symbol Table.txt` & JSON generator, `W201` unused-variable pass, and `--trace-semantic` visual tracer. |
| `src/checked_numeric.c`, `src/numeric.c`, `src/literal_value.c` | Checked `Int` and `Float` arithmetic (x86_64 Clang native path + portable ISO C17 `<fenv.h>` path). |
| `src/diagnostics.c` | Diagnostic bag (`E###`, `W201`, `R###`), text caret renderer, and JSON schema v2 serializer. |
| `examples/semantic/` | Valid multi-module program, `unused-warning.tfd` (`W201`), and 15 negative fixtures covering every row of the semantic grading sheet. |
| `tests/` | Native C17 suites (`test_semantic_report.c`, `test_resolution.c`, `test_check.c`, `test_pattern_coverage.c`, `test_machine_plan.c`, `test_checked_numeric.c`, `test_visual_trace.c`, `test_examples.c`). |

## End-to-end semantic data flow

```text
source.tfd
  -> ternfold tokens ... --classroom-table OUT_DIR --parser-input symbol-table.json
     produces Symbol Table.txt + lossless symbol-table.json

symbol-table.json
  -> ternfold check-table symbol-table.json --root DIR --semantic-table OUT_DIR --trace-semantic
     1. check_symbol_table_mode()      [src/compiler_main.c]
        calls tf_symbol_table_load()   [src/symbol_table.c:1817] (reads 1 token/call via tf_symbol_table_next)
        calls tf_resolve_virtual()     [src/resolve.c:1080]
     2. finish_semantic_pipeline()     [src/compiler_main.c]
        calls tf_signatures_build()    [src/typed_signatures.c:333]
        calls tf_check()               [src/check_pipeline.c:15 -> src/check.c:977]
        calls tf_machine_program_build() [src/machine_plan.c:354]
        calls tf_semantic_report_build() [src/semantic_report.c:318]
        calls tf_semantic_collect_warnings() [src/semantic_report.c:564] -> warning[W201]
        calls tf_semantic_report_publish()   [src/semantic_report.c:669] -> Semantic Symbol Table.txt
        calls tf_semantic_trace_write()      [src/semantic_report.c:728] -> Scope Tree, Diff, Machine DAG
```

## Module guide

### 1. CLI entry and decoupled table mode (`src/compiler_main.c`)

- `check_symbol_table_mode()` reads `symbol-table.json` through `tf_symbol_table_load()` without re-opening the `.tfd` source on disk, reconstructs the verified `TfSource`, and resolves imported modules relative to `--root` using `tf_resolve_virtual()`.
- `semantic_source_mode()` resolves directly from a `.tfd` file.
- `finish_semantic_pipeline()` chains signatures -> typechecking -> machine planning -> `TfSemanticReport`, merges diagnostics and `W201` warnings into one bag, writes `Semantic Symbol Table.txt` / JSON, and prints either the table or `--trace-semantic`.

### 2. Name, scope, and module resolution (`src/resolve.c`)

- `load_graph()` (`src/resolve.c:495`) loads relative `.tfd` imports, enforces canonical root containment (`E204`), and detects import cycles (`E205`).
- `declare_module()` (`:676`) inserts top-level functions, records, enums, machines, and aliases, diagnosing duplicate names (`E202`) and reserved prelude collisions (`E201`).
- `lookup()` (`:715`) walks parent `TfResolvedScope` links (`tf_resolution_scope_at()`), recording `TfResolvedReference` entries (`E203` on missing names, `E208` for non-main `input`/`output` or calls to I/O-bearing `main`).

### 3. Type signatures and checking (`src/typed_signatures.c`, `src/check.c`, `src/pattern_coverage.c`)

- `tf_signatures_build()` (`src/typed_signatures.c:333`) interns concrete parameter and return types into `TfTypeStore` (`src/types.c`).
- `tf_check_with_adapters()` (`src/check.c:977`) visits every module body in topological order:
  - `statement()` (`src/check.c:378-405`) checks `let` annotations/initializers, `input` (`Text` conformance at `:392-398`), and `output` (`Text` conformance at `:399-403`).
  - `conditional()` (`:351`) checks `Bool` condition and unified `then`/`else` branches.
  - `loop()` (`:360`) checks `List[T]` iterable and binds loop variable `T`.
  - `operation()` (`:444`) and `tf_check_builtin()` validate all 7 arithmetic (`+ - * / % div ^`) and 9 relational/logical (`&& || ! > < == != >= <=`) operators plus prelude builtins.
  - `match()` (`:736`) uses `tf_typed_patterns()` and `src/pattern_coverage.c` to diagnose non-exhaustive matches (`E310`) and unreachable arms (`E311`).
  - `save_undo()` / `restore_undo()` (`:140-167`) allow speculative overload/literal probing without leaking stale state on errors.

### 4. Machine dependency planning (`src/machine_plan.c`)

- `tf_machine_program_build()` (`src/machine_plan.c:354`) collects lexical `next.cell` reads before dead-branch folding, checks one writer per cell (`E401`, `E402`), runs Tarjan's strongly connected components algorithm to reject candidate cycles (`E404`), and computes an ASCII-ordered ready schedule.

### 5. Symbol Table enrichment and `W201` warnings (`src/semantic_report.c`)

- `tf_semantic_report_build()` (`src/semantic_report.c:318`) counts symbol references across `TfResolution` and `TfTypedProgram` projections, formats each symbol's concrete type (`format_type()` at `:182`) and initializer/role (`format_after_value()` at `:260`), and flags unreferenced bindings (excluding `_`-prefixed names) as `unused_warned`.
- `tf_semantic_collect_warnings()` (`:564`) emits `TF_DIAG_WARNING` with code `W201` (`variable declared but not used`), which leaves exit status `0` when no errors are present.
- `tf_semantic_report_publish()` (`:669`) writes `Semantic Symbol Table.txt` atomically via a sibling temporary file.
- `tf_semantic_trace_write()` (`:728`) renders the nested scope tree, before/after symbol enrichment diff, and machine dependency/schedule graph.

## Five-minute live code review route

1. Open `include/ternfold/semantic_report.h` and `src/semantic_report.c:318` to see how `TfSemanticReport` pairs `before` lexical defaults with `after` types, values, use counts, and `W201` flags.
2. Open `src/compiler_main.c` (`check_symbol_table_mode` and `finish_semantic_pipeline`) to confirm `check-table` consumes `symbol-table.json` sequentially via `tf_symbol_table_load()` without re-reading `.tfd`.
3. Open `src/resolve.c:616` (`E202`), `src/check.c:351-405` (`if`, `for`, `let`, `input`, `output`), `src/pattern_coverage.c`, and `src/machine_plan.c:354`.
4. Open `tests/test_semantic_report.c` to inspect automated checks for all 11 rubric rows, `.tfd` deletion non-bypass, and OOM leak safety.
