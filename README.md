# Ternfold C17 Semantic Analyzer (`COSC 303: Programming Language Design`)

This standalone ISO C17 repository packages the Ternfold 0.2 semantic analyzer for course evaluation (`COSC 303: Programming Language Design`, `BSCS 3-2`, Group 1). It performs module and scope resolution, type signature construction, expression and pattern typechecking, pattern exhaustiveness checking, machine dependency scheduling, unused-variable `W201` warning reporting, and before-to-after Symbol Table enrichment.

## Quick start

### Option A: Run without compiling (All-In-One or Windows x64 ZIP)

- Cross-platform All-In-One (`Ternfold_Semantic_Analyzer_All_In_One_2026-12-11.zip`): Download from [GitHub Releases](https://github.com/afkDen/PPL_Group1_SemanticAnalyzer/releases), extract the archive, and run `Run-Windows.cmd` on Windows x64 or `./Run-Mac.command` on macOS 15+ (Apple Silicon `arm64` or Intel `x86_64`). Both launchers run the complete lexical, Symbol Table, syntax, and semantic pipeline against `examples/semantic/complete.tfd`, `unused-warning.tfd`, and the negative fixtures, writing outputs into `demo-output/`. Pass any custom `.tfd` path to test your own program.
- Windows x64 (`Ternfold_Semantic_Analyzer_Windows_x64_2026-12-11.zip`): Prebuilt Windows x64 executable (`Run-Demo.cmd` / `Run-Windows.cmd`) and exact bundled source.

### Option B: Compile from source

```powershell
# Windows PowerShell (pass -Compiler PATH if clang/gcc is not on PATH)
./scripts/build.ps1 build
./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens
```

On macOS 15+ or Linux (`Clang` / `GCC`):

```sh
sh scripts/build.sh semantic-check
sh scripts/build.sh semantic-sanitize
sh scripts/run-semantic-demo.sh examples/semantic/complete.tfd demo-output
```

See [COMMANDS.md](COMMANDS.md) for the full prebuilt and source command matrix, and [CUSTOM_DEMOS.md](CUSTOM_DEMOS.md) for running ad-hoc `.tfd` files.

## Decoupled Symbol Table to Semantic Symbol Table pipeline

1. Lexical stage (`ternfold tokens source.tfd --classroom-table OUT_DIR --parser-input FILE`) emits the classroom `Symbol Table.txt` and lossless `ternfold-symbol-table` v1 `symbol-table.json`.
2. Semantic stage (`ternfold check-table FILE --root DIR --semantic-table OUT_DIR --semantic-json SEM_JSON --trace-semantic`) reads `FILE` sequentially one token at a time via `tf_symbol_table_next()`, resolves scopes and imported modules, typechecks declarations and expressions, verifies pattern coverage and machine schedules, emits non-blocking `warning[W201]` for unused variables, and publishes `Semantic Symbol Table.txt` showing before (lexical) and after (semantic) symbol state.
3. Direct mode (`ternfold semantic source.tfd ...`) runs the same semantic pipeline directly from a `.tfd` file.

## Rubric coverage

Full rubric mapping lives in [RUBRIC.md](RUBRIC.md) and [SEMANTIC_RULES.md](docs/semantic-analyzer/SEMANTIC_RULES.md):

- Criterion 1: 1-to-1 mapping from every EBNF syntactic rule to resolution, signature, typechecking, pattern coverage, and machine planning rules.
- Criteria 2 to 7: Dedicated negative fixtures and automated tests for `Data Type Mismatch` and `Variable Not Declared` on `input`, `output`, assignment (`let` and machine `next`), `if`/`match` conditions, `for` loops, and declarations, plus `Double Declaration` (`E202`) and non-blocking `warning[W201]` (`Variable declared but not used`, skipping `_` discard binders, exit `0`).
- Criteria 8 to 11: Optional semantic errors (`E404` candidate cycle, `E310` non-exhaustive `match`, `E303` arity mismatch), phase-level error collection and recovery, 1-based line/column diagnostics, and before/after `Semantic Symbol Table.txt` + `semantic-symbol-table.json`.

## Related repositories

- Lexical Analyzer (`PPL_Group1_LexicalAnalyzer`): [afkDen/PPL_Group1_LexicalAnalyzer](https://github.com/afkDen/PPL_Group1_LexicalAnalyzer) (release `lexical-submission-clean-2026-10-30`).
- Syntax Analyzer (`PPL_Group1_SyntaxAnalyzer`): [afkDen/PPL_Group1_SyntaxAnalyzer](https://github.com/afkDen/PPL_Group1_SyntaxAnalyzer) (release `syntax-submission-2026-11-27`).
- Full Language and Compiler (`ternfold` v0.2.1): [afkDen/ternfold](https://github.com/afkDen/ternfold).

## Documentation

- [START_HERE.md](START_HERE.md): Quick setup for prebuilt bundles and source builds
- [CODE_WALKTHROUGH.md](CODE_WALKTHROUGH.md): File-by-file module guide, struct reference, verified line ranges, and 5-minute review route
- [COMMANDS.md](COMMANDS.md): Separate command matrices for prebuilt bundles and source builds
- [CUSTOM_DEMOS.md](CUSTOM_DEMOS.md): Instructions for running custom `.tfd` programs, triggering `W201`, and inspecting symbol changes
- [VISUAL_TRAVERSALS.md](VISUAL_TRAVERSALS.md): Mermaid diagrams and live CLI traces for scope trees, symbol enrichment diffs, pattern coverage, and machine dependency graphs
- [RUBRIC.md](RUBRIC.md): Verbatim 11-item grading sheet cross-reference
- [PROFESSOR_DEMO_GUIDE.md](PROFESSOR_DEMO_GUIDE.md): Live evaluation script and Q&A
- [SOURCE_PROVENANCE.md](SOURCE_PROVENANCE.md): Upstream attribution and portability details
- [VERIFICATION.md](VERIFICATION.md): Exact observed test, sanitizer, and CI package verification records
- [docs/README.md](docs/README.md): Semantic rules, symbol table changes, error recovery, invalid cases, and language specs
