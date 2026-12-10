# Source provenance and project continuity

## Related Ternfold repositories

This repository packages the standalone ISO C17 semantic analyzer deliverable (`COSC 303: Programming Language Design`, `BSCS 3-2`, Group 1, [afkDen/PPL_Group1_SemanticAnalyzer](https://github.com/afkDen/PPL_Group1_SemanticAnalyzer)) while staying aligned with the sibling Ternfold repositories:

| Repository | Role | Reference checkpoint |
|---|---|---|
| [afkDen/PPL_Group1_LexicalAnalyzer](https://github.com/afkDen/PPL_Group1_LexicalAnalyzer) | Standalone Lexical Analyzer (`Symbol Table.txt`, 28 keywords, 25 reserved names, 7+9 operators, 215-state trie DFA) | Release `lexical-submission-clean-2026-10-30`, commit `d44447034f3c0ef7de404a424dedc929843b4650` |
| [afkDen/PPL_Group1_SyntaxAnalyzer](https://github.com/afkDen/PPL_Group1_SyntaxAnalyzer) | Standalone Syntax Analyzer (`ternfold-symbol-table` v1 sequential token reader, recursive-descent/Pratt parser, visual trace) | Release `syntax-submission-2026-11-27` |
| [afkDen/PPL_Group1_SemanticAnalyzer](https://github.com/afkDen/PPL_Group1_SemanticAnalyzer) | Standalone Semantic Analyzer (resolution, types, coverage, machine plans, `W201` warnings, before/after Semantic Symbol Table) | This repository (`COSC 303`, `BSCS 3-2`, Group 1) |
| [afkDen/ternfold](https://github.com/afkDen/ternfold) | Complete Ternfold 0.2.1 ISO C17 compiler, Core interpreter, runtime, and native C17 backend | Public release `v0.2.1` (`27a7b91300787704860c2caa653815ca450f81c9`), local `c17-foundation` (`fc54ce151b7ce31c713c0279a77639d4810aaa40`) |

All upstream repositories remain unmodified.

## Semantic coursework additions and portability adaptations

- Added `include/ternfold/semantic_report.h` and `src/semantic_report.c`: before/after `Semantic Symbol Table.txt` writer and atomic publisher, schema v1 `ternfold-semantic-symbol-table` JSON writer, non-blocking `W201` unused-variable warning collector, and `--trace-semantic` visual tracer.
- Updated `include/ternfold/diagnostics.h` and `src/diagnostics.c`: registered `W201` (`variable declared but not used`) alongside `E###` and `R###`.
- Updated `src/compiler_main.c`: added `ternfold semantic` and `ternfold check-table` (consuming `symbol-table.json` sequentially via `tf_symbol_table_load()` and resolving via `tf_resolve_virtual()`).
- Updated `src/checked_numeric.c`: preserved the verified x86_64 Clang `Float` checked arithmetic path verbatim and added a portable ISO C17 `<fenv.h>` `Float` path (`feholdexcept`, `fesetround(FE_TONEAREST)`, `fesetenv`) with `-fno-fast-math -ffp-contract=off` so `test_checked_numeric` and semantic constant/type checks run cleanly on macOS ARM64, macOS Intel, Ubuntu GCC, and Windows x64.
- Carried forward the C17 portability fixes (`src/source_manager.c`, `src/machine_plan.c`, `src/resolve.c`, `_DARWIN_C_SOURCE` in `native_build.c`/tests), `symbol_table.{h,c}`, and `visual_trace.{h,c}`.
- Added `examples/semantic/*`, `tests/test_semantic_report.c`, `scripts/run-semantic-demo.*`, `scripts/package-semantic-analyzer.ps1`, multi-OS CI, and `docs/semantic-analyzer/*`.
