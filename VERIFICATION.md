# Verification and reproduction

This document records verified build, test, sanitizer, demonstration, and archive checks executed directly on this repository (`COSC 303: Programming Language Design`, `BSCS 3-2`, Group 1).

## Verified environment and compiler flags

- Windows x64: `windows-2025`, LLVM-MinGW Clang `23.1.4` (`-std=c17 -Wall -Wextra -Werror -pedantic -Wconversion -Wshadow -fno-fast-math -ffp-contract=off`)
- macOS 15 ARM64 and Intel x64: `macos-15` (`arm64`) and `macos-15-intel` (`x86_64`), Apple Clang, `MACOSX_DEPLOYMENT_TARGET=15.0` (`semantic-check`, `semantic-sanitize`, and All-In-One native verification)
- Linux Ubuntu 24.04 x64: `ubuntu-24.04` (`cc` / GCC, `semantic-check`, `semantic-sanitize`, and `run-semantic-demo.sh`)
- Sanitizers: `-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer` (`ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`, `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`)

## Reproduction commands

```powershell
./scripts/build.ps1 environment -Compiler PATH_TO_CLANG
./scripts/build.ps1 semantic-check -Compiler PATH_TO_CLANG
./scripts/build.ps1 semantic-sanitize -Compiler PATH_TO_CLANG
./scripts/build.ps1 check -Compiler PATH_TO_CLANG
./scripts/build.ps1 sanitize -Compiler PATH_TO_CLANG
./scripts/run-semantic-demo.ps1 -Compiler PATH_TO_CLANG -IncludeInvalid -TraceTokens
```

## Observed local suite results (Windows x64, LLVM-MinGW Clang 23.1.4)

| Verification run | Exit code | Key observed counts and outputs |
|---|---:|---|
| `./scripts/build.ps1 semantic-check` | `0` | `semantic_report`: `4620` checks passed; `test_resolution`: `28549` checks (`128` allocation failpoints); `builtin checker`: `70128` checks (`535` allocation failpoints); Semantic coursework audit: `20` fixtures, `27` core files verified; Repository audit: `377` checks, `0` failures |
| `./scripts/build.ps1 semantic-sanitize` | `0` | ASan and UBSan clean; `semantic_report`: `4704` checks passed; Repository audit: `377` checks, `0` failures |
| `./scripts/build.ps1 check` | `0` | Full compiler, Core, interpreter, C17 backend, REPL, optimization (`4540` checks), and `manifest`: `48/48` cases executed across `48` inventoried sources (`0` coverage failures); Repository audit: `377` checks, `0` failures |
| `./scripts/build.ps1 sanitize` | `0` | Full suite under ASan and UBSan; `4704` `semantic_report` checks; `48/48` manifest cases; `377` audit checks, `0` failures |
| `./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens` | `0` | Emitted `Symbol Table.txt`, `symbol-table.json`, `Semantic Symbol Table.txt`, `semantic-symbol-table.json`, `semantic-trace.txt`, `dfa-trace.txt`, `ast-tree.txt`, `unused-warning/` (`3` `W201` warnings, exit `0`), and `invalid-recovery/` (multi-error recovery, exit `1`) |
| Custom `.tfd` `check-table` non-bypass test | `0` | Exported `custom.st.json`, deleted source `.tfd`, ran `ternfold check-table`: exit `0`, preserved source spans on `warning[W201]`, skipped `_ok`, emitted `Semantic Symbol Table.txt` (`symbols=6 enriched=6 unused_warnings=1`) |

Multi-OS CI checks (Ubuntu 24.04 GCC/Clang, Windows 2025 LLVM-MinGW, macOS 15 ARM64 and Intel x64 Apple Clang, plus cross-platform All-In-One verification) run via `.github/workflows/semantic-ci.yml`.
