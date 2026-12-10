# Custom demos and ad-hoc testing

You can analyze any custom `.tfd` program for type errors, undeclared variables, `W201` unused-variable warnings, and Symbol Table changes without modifying `examples/semantic/complete.tfd`.

## 1. Run a custom valid program with `W201` warning

Save `custom_sem.tfd` (UTF-8 without BOM, `.tfd` extension):

```text
// custom_sem.tfd
fn add_bonus(base: Int, unused_bonus: Int, _tag: Text) -> Int {
    let dead_flag: Bool = false;
    base + 10
}

pub fn main() -> List[Text] {
    input guest: Text from stdin;
    let score: Int = add_bonus(15, 0, guest);
    output "Score for " ++ guest ++ ": " ++ int_text(score) to stdout;
    [int_text(score)]
}
```

### Run from a prebuilt bundle

```powershell
./Run-Windows.cmd C:\path\to\custom_sem.tfd
```

```sh
./Run-Mac.command /path/to/custom_sem.tfd
```

### Run from a source build

```powershell
./scripts/run-semantic-demo.ps1 -InputFile C:\path\to\custom_sem.tfd -OutDir custom-sem-out -TraceTokens
```

Expected behavior:
- Exit code is `0` because warnings do not fail compilation.
- `stderr` / `diagnostics.txt` prints two `warning[W201]: variable declared but not used` messages (`unused_bonus` and `dead_flag`), while skipping `_tag`.
- `Semantic Symbol Table.txt` shows `IDENTIFIER/unbound` before semantics and concrete types (`Int`, `Bool`, `Text`, `fn(Int, Int, Text) -> Int`), values (`false`, `<computed>`), use counts, and `UNUSED_WARNING(W201)` after semantics.
- `semantic-trace.txt` prints the nested Scope Tree and before/after diff.

## 2. Test custom semantic errors (`Data Type Mismatch`, `Variable Not Declared`, `Double Declaration`)

Create `custom_errors.tfd`:

```text
fn bad_math(a: Text) -> Int {
    a + 5
}

pub fn main() -> List[Text] {
    let ok: Int = "wrong";
    [int_text(bad_math("x"))]
}
```

Run `semantic` directly with `--diagnostics-json` or text output:

```powershell
./build/ternfold.exe semantic custom_errors.tfd
```

Expected behavior:
- Exits `1`.
- Prints 1-based line numbers, column spans, `error[E302]`, and caret underlines for both `bad_math` and `main` in one pass.

## 3. Prove non-bypass `check-table` on a custom file

```powershell
Copy-Item custom_sem.tfd temp_sem.tfd
./build/ternfold.exe tokens temp_sem.tfd --parser-input temp_sem.st.json
Remove-Item temp_sem.tfd
./build/ternfold.exe check-table temp_sem.st.json --trace-tokens --trace-semantic
```

`check-table` succeeds (`exit 0`) after `temp_sem.tfd` is deleted, reading every token through `tf_symbol_table_next()` and verifying SHA-256 integrity.

## 4. Run targeted semantic C tests

```powershell
./scripts/build.ps1 semantic-check
./scripts/build.ps1 semantic-sanitize
```
