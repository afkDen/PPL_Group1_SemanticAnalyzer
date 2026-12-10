# Changelog

## Coursework Release 2026-12-11 (`COSC 303`, `BSCS 3-2`, Group 1 - Semantic Analyzer)

- Packaged the standalone ISO C17 Semantic Analyzer from Ternfold 0.2.1 ([afkDen/ternfold](https://github.com/afkDen/ternfold)) and Syntax Analyzer ([afkDen/PPL_Group1_SyntaxAnalyzer](https://github.com/afkDen/PPL_Group1_SyntaxAnalyzer)).
- Added `include/ternfold/semantic_report.h` and `src/semantic_report.c` providing before/after `Semantic Symbol Table.txt` reporting, `ternfold-semantic-symbol-table` schema v1 JSON output, `W201` unused-variable warnings (`TF_DIAG_WARNING`, skipping `_` discard binders, exit code `0`), and `--trace-semantic` visual traversals.
- Added `ternfold semantic` and decoupled `ternfold check-table` CLI subcommands (`tf_symbol_table_load()` + `tf_resolve_virtual()`).
- Added portable ISO C17 `<fenv.h>` `Float` support in `src/checked_numeric.c` alongside the x86_64 Clang path so `semantic-check` and `semantic-sanitize` run across Windows x64, Ubuntu 24.04 x64, macOS 15 ARM64, and macOS 15 Intel.
- Added 19 coursework fixtures under `examples/semantic/`, automated unit/CLI/OOM tests in `tests/test_semantic_report.c`, full semantic rules documentation under `docs/semantic-analyzer/`, one-command demo runners, and cross-platform All-In-One packaging (`Ternfold_Semantic_Analyzer_All_In_One_2026-12-11.zip`).
