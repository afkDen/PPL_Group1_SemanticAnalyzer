# Invalid semantic cases and error messages (Criteria 2 to 10)

Every negative fixture in `examples/semantic/` exits `1` from `ternfold semantic` and `ternfold check-table`, printing 1-based line numbers, column spans, diagnostic codes, caret underlines, and clear descriptions.

| Fixture | Rubric criterion | Primary error code(s) |
|---|---|---|
| `examples/semantic/invalid-input-type.tfd` | 2. Input Statement: Data Type Mismatch | `E302` (`Text` expected for `input` declaration) |
| `examples/semantic/invalid-input-undeclared.tfd` | 2. Input Statement: Variable/Type Not Declared | `E203` (undeclared type in `input`) |
| `examples/semantic/invalid-output-type.tfd` | 3. Output Statement: Data Type Mismatch | `E302` (`Text` expected for `output`) |
| `examples/semantic/invalid-output-undeclared.tfd` | 3. Output Statement: Variable Not Declared | `E203` (undeclared identifier in `output`) |
| `examples/semantic/invalid-assignment-type.tfd` | 4. Assignment Statement: Data Type Mismatch | `E302` (mismatched `next` writer in `machine`) |
| `examples/semantic/invalid-assignment-undeclared.tfd` | 4. Assignment Statement: Variable Not Declared | `E203` (undeclared RHS identifier in `let`) |
| `examples/semantic/invalid-condition-type.tfd` | 5. Condition Statement: Data Type Mismatch | `E302` (non-`Bool` condition in `if`) |
| `examples/semantic/invalid-condition-undeclared.tfd` | 5. Condition Statement: Variable Not Declared | `E203` (undeclared condition variable) |
| `examples/semantic/invalid-iterative-type.tfd` | 6. Iterative Statement: Data Type Mismatch | `E302` (non-`List` iterable in `for`) |
| `examples/semantic/invalid-iterative-undeclared.tfd` | 6. Iterative Statement: Variable Not Declared | `E203` (undeclared iterable in `for`) |
| `examples/semantic/invalid-declaration-type.tfd` | 7. Declaration Statement: Data Type Mismatch | `E302` (annotated `let` mismatch inside `declared_mismatch`) |
| `examples/semantic/invalid-declaration-undeclared.tfd` | 7. Declaration Statement: Variable Not Declared | `E203` (undeclared identifier in function body) |
| `examples/semantic/invalid-declaration-double.tfd` | 7. Declaration Statement: Double Declaration | `E202` (duplicate `let` in same scope) |
| `examples/semantic/unused-warning.tfd` | 7. Declaration Statement: Warning: Variable declared but not used | `W201` (`TF_DIAG_WARNING`, exit `0`) |
| `examples/semantic/invalid-additional.tfd` | 8. Additional Semantic Error(s) | `E310` (non-exhaustive `match`) |
| `examples/semantic/invalid-cycle.tfd` | 8. Additional Semantic Error(s) | `E404` (machine candidate dependency cycle) |
| `examples/semantic/invalid-recovery.tfd` | 9 & 10. Error Recovery & Error Messages | Multiple `E302` diagnostics collected across `bad_one`, `bad_two`, and `main` |
