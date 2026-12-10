# Semantic error recovery and `W201` warnings

## Non-blocking error collection (Criterion 9)

Each semantic phase collects diagnostics into a bounded `TfDiagnosticBag` (default cap `100`, `src/diagnostics.c`) instead of aborting on the first mistake:

- Resolution (`src/resolve.c`) visits every module and function body, collecting undeclared names (`E203`), duplicate declarations (`E202`), invalid paths (`E204`), and entry-only I/O violations (`E208`) across declarations.
- Signature checking (`src/typed_signatures.c`) validates all nominal/function type annotations before expression checking begins.
- Typechecking (`src/check.c`) checks every function, machine, statement, and block using transactional undo checkpoints (`save_undo()` / `restore_undo()` at `src/check.c:140-167`) so speculative checks never corrupt prior type records, allowing multiple independent type errors across separate functions and statements to be reported in one pass (`examples/semantic/invalid-recovery.tfd`).
- Machine analysis (`src/machine_plan.c`) checks all writer declarations, dependencies, and cycles across every machine in the program.

## Non-blocking unused-variable warnings (`W201`, Criterion 7)

`tf_semantic_collect_warnings()` (`src/semantic_report.c:564-586`) inspects `use_count` for every `LOCAL`, `PARAMETER`, `LOOP`, `PATTERN`, `ENTRY_INPUT`, and `MACHINE_INPUT` symbol:

- When `use_count == 0` and the identifier does not begin with `_`, it emits `warning[W201]: variable declared but not used` with `TF_DIAG_WARNING`, primary span at the declaration, and a help hint suggesting `_` prefixing.
- Warnings do not set `tf_diagnostic_bag_has_errors()`. When a file contains `W201` warnings and zero `E###` errors (`examples/semantic/unused-warning.tfd`), `ternfold semantic` and `ternfold check-table` exit `0`.
