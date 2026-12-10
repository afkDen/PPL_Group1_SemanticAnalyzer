# Command reference

This reference separates commands for prebuilt release bundles (no compiler required) from commands for building and testing from source.

## Prebuilt bundles (no compiler required)

Applies to `Ternfold_Semantic_Analyzer_All_In_One_2026-12-11.zip` (Windows x64, macOS ARM64, macOS Intel) and `Ternfold_Semantic_Analyzer_Windows_x64_2026-12-11.zip` (Windows x64). Extract the full archive to any folder or USB drive root before running commands from that directory.

### Windows Command Prompt (CMD)

```bat
:: Run the default valid + W201 + invalid-recovery semantic demo
Run-Windows.cmd

:: Run non-interactively in batch mode
Run-Windows.cmd --batch

:: Analyze a custom .tfd file through tokens -> check-table
Run-Windows.cmd path\to\program.tfd
```

Inside `Ternfold_Semantic_Analyzer_Windows_x64_2026-12-11.zip`, `Run-Demo.cmd` accepts the same `--batch` and `<path.tfd>` arguments as `Run-Windows.cmd`.

### Windows PowerShell

```powershell
# Non-interactive demo (writes demo-output/)
./Run-Windows.cmd --batch

# Custom .tfd file
./Run-Windows.cmd .\source\examples\semantic\unused-warning.tfd

# Direct decoupled execution using the bundled Windows executable
./bin/windows-x64/ternfold.exe tokens source/examples/semantic/complete.tfd --classroom-table demo-output --parser-input demo-output/symbol-table.json > demo-output/tokens.txt
./bin/windows-x64/ternfold.exe check-table demo-output/symbol-table.json --root source/examples/semantic --semantic-table demo-output --semantic-json demo-output/semantic-symbol-table.json --trace-tokens --trace-semantic > demo-output/semantic-trace.txt
```

### macOS Terminal (Apple Silicon and Intel)

```sh
# Run default semantic demo
./Run-Mac.command --batch

# Run a custom .tfd file
./Run-Mac.command path/to/program.tfd

# Verify every bundled file checksum
shasum -a 256 -c SHA256SUMS
```

## Source builds and tests

Clone the repository or extract `Ternfold_Semantic_Analyzer_Source_2026-12-11.zip`.

### Windows PowerShell

Pass `-Compiler 'C:\path\to\clang.exe'` if Clang or GCC is not on `PATH`:

```powershell
./scripts/build.ps1 environment
./scripts/build.ps1 check
./scripts/build.ps1 sanitize
./scripts/build.ps1 semantic-check
./scripts/build.ps1 semantic-sanitize
./scripts/build.ps1 build
```

### macOS and Linux Terminal (`Clang` or `GCC`)

```sh
sh scripts/build.sh environment
sh scripts/build.sh semantic-check
sh scripts/build.sh semantic-sanitize
sh scripts/build.sh build
```

## Demo runners and CLI subcommands

### One-command demo runners

```powershell
# Windows PowerShell: complete.tfd + unused-warning.tfd (W201) + invalid-recovery.tfd
./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens

# Custom input and output directory
./scripts/run-semantic-demo.ps1 -InputFile path/to/program.tfd -OutDir custom-out -TraceTokens
```

```sh
# macOS / Linux
sh scripts/run-semantic-demo.sh examples/semantic/complete.tfd demo-output
```

### Semantic CLI subcommands

| Command | Purpose |
|---|---|
| `ternfold semantic FILE [--root DIR] [--semantic-table DIR] [--semantic-json FILE] [--trace-semantic] [--diagnostics-json]` | Run full semantic analysis directly on `FILE`. |
| `ternfold check-table TABLE_JSON [--root DIR] [--semantic-table DIR] [--semantic-json FILE] [--trace-tokens] [--trace-semantic] [--diagnostics-json]` | Read `TABLE_JSON` one token at a time via `tf_symbol_table_next()` and run semantic analysis without opening `.tfd`. |
| `ternfold check FILE [--root DIR] [--diagnostics-json]` | Run standard compiler frontend check (`0` on valid, `1` on errors). |
| `ternfold plan FILE [--root DIR] [--json] [--diagnostics-json]` | Inspect machine dependency plan and ASCII ready schedule. |
| `ternfold tokens FILE [--classroom-table DIR] [--parser-input FILE] [--trace-dfa]` | Export classroom `Symbol Table.txt`, lossless `symbol-table.json`, and DFA transitions. |
| `ternfold parse-table TABLE_JSON [--json \| --tree] [--trace-tokens]` | Inspect parsed AST text, JSON, or box-drawing tree. |

### CLI exit codes

| Exit code | Meaning |
|---:|---|
| `0` | Semantic checks passed with zero errors (including files that emit only `warning[W201]`). |
| `1` | One or more diagnosed source, resolution, type, pattern, or machine-plan errors. |
| `2` | Invalid CLI usage, missing file, host I/O error, or corrupt Symbol Table JSON. |

## Targeted C test compilation

```powershell
$cc = 'clang'
& $cc -std=c17 -Wall -Wextra -Werror -pedantic -Wconversion -Wshadow -fno-fast-math -ffp-contract=off -g -Iinclude `
  src/source.c src/lexer.c src/report.c src/source_manager.c src/diagnostics.c src/ast.c src/parser.c src/resolve.c `
  src/types.c src/type_operators.c src/typed_signatures.c src/literal_value.c src/numeric.c src/checked_numeric.c `
  src/pattern_coverage.c src/typed_patterns.c src/check_constants.c src/check_builtins.c src/check.c src/check_pipeline.c `
  src/machine_plan.c src/semantic_report.c tests/test_semantic_report.c -o build/test-semantic-report-one.exe
./build/test-semantic-report-one.exe ./build/ternfold.exe
```

On POSIX (`macOS` / `Linux`), add `-lm` when linking `src/checked_numeric.c`.
