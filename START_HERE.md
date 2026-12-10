# Start here

Quick setup and run guide for `COSC 303: Programming Language Design` (`BSCS 3-2`, Group 1).

## Option A: Run a prebuilt bundle (no compiler needed)

1. Download `Ternfold_Semantic_Analyzer_All_In_One_2026-12-11.zip` (Windows x64, macOS ARM64, and macOS Intel) or `Ternfold_Semantic_Analyzer_Windows_x64_2026-12-11.zip` (Windows x64) from the [GitHub releases page](https://github.com/afkDen/PPL_Group1_SemanticAnalyzer/releases).
2. Extract the full archive to a new directory or USB drive folder.
3. Run `Run-Windows.cmd` (or `Run-Demo.cmd`) on Windows, or `./Run-Mac.command` on macOS 15+. Pass a custom `.tfd` path as the first argument to analyze your own file.
   Note: macOS executables are unsigned and unnotarized; if Gatekeeper blocks Finder double-click, run `./Run-Mac.command` in Terminal.
4. Inspect the generated outputs inside `demo-output/`:
   - `demo-output/Symbol Table.txt` (lexical two-column report)
   - `demo-output/symbol-table.json` (lossless token stream consumed by `check-table`)
   - `demo-output/Semantic Symbol Table.txt` and `demo-output/semantic-symbol-table.json` (before/after semantic enrichment)
   - `demo-output/semantic-trace.txt` (Scope Tree, Symbol Table diff, and Machine Dependency Schedule)
   - `demo-output/dfa-trace.txt` and `demo-output/ast-tree.txt`
   - `demo-output/unused-warning/diagnostics.txt` (`warning[W201]`, exit `0`)
   - `demo-output/invalid-recovery/diagnostics.txt` (line-numbered semantic errors, exit `1`)

## Option B: Build and test from source

Extract `Ternfold_Semantic_Analyzer_Source_2026-12-11.zip` (or clone this repository), ensure Clang or GCC C17 is available, and run:

### Windows PowerShell

```powershell
# Optional if Clang/GCC is not on PATH: pass -Compiler 'C:\path\to\clang.exe'
./scripts/build.ps1 environment
./scripts/build.ps1 check
./scripts/build.ps1 sanitize
./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens
```

### POSIX (macOS 15+ / Linux Ubuntu 24.04)

```sh
sh scripts/build.sh environment
sh scripts/build.sh semantic-check
sh scripts/build.sh semantic-sanitize
sh scripts/run-semantic-demo.sh examples/semantic/complete.tfd demo-output
```

Next reading: [VISUAL_TRAVERSALS.md](VISUAL_TRAVERSALS.md), [CODE_WALKTHROUGH.md](CODE_WALKTHROUGH.md), [COMMANDS.md](COMMANDS.md), [CUSTOM_DEMOS.md](CUSTOM_DEMOS.md), [RUBRIC.md](RUBRIC.md), and [PROFESSOR_DEMO_GUIDE.md](PROFESSOR_DEMO_GUIDE.md).
