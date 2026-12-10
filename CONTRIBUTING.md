# Contributing

All changes in this repository must keep the ISO C17 semantic analyzer standalone, warning-free, and aligned with the course specification and the Ternfold compiler family.

## Development checks

Run these gates from the repository root before committing (pass `-Compiler` if Clang is not on `PATH`):

```powershell
./scripts/build.ps1 environment
./scripts/build.ps1 check
./scripts/build.ps1 sanitize
./scripts/build.ps1 semantic-check
./scripts/build.ps1 semantic-sanitize
./scripts/run-semantic-demo.ps1 -IncludeInvalid -TraceTokens
```

## Rules for changes

- Compile every C module cleanly under `-std=c17 -Wall -Wextra -Werror -pedantic -Wconversion -Wshadow -fno-fast-math -ffp-contract=off`.
- Keep `src/lexer.c` free of string-comparison functions (`strcmp`, `strncmp`, `strstr`), and keep `src/symbol_table.c` free of calls to `tf_lex()`. Both invariants are checked by `tools/audit.c`.
- Register every `.tfd` file under `examples/` in `examples/manifest.json` so `test_examples.c` executes it.
- Do not commit `build/`, `demo-output/`, `dist/`, `tmp/`, or cached toolchains.
- Update cross-links when adding or renaming Markdown files so `build/audit.exe` passes with zero broken links.
