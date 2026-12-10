# Semantic Analyzer examples

Programs in this directory map directly to the 11 criteria on the `Semantic Analyzer` grading sheet (`COSC 303: Programming Language Design`, `BSCS 3-2`, Group 1).

| File | Rubric criterion | Expected exit |
|---|---|---:|
| `complete.tfd` + `models/metrics.tfd` | Criterion 1 & 11: valid multi-module program covering every syntactic rule (`0` errors, `0` warnings) and full Symbol Table enrichment | 0 |
| `unused-warning.tfd` | Criterion 7 warning: emits `warning[W201]` for unused `let`, parameter, and `input` declarations while skipping `_`-prefixed binders | 0 |
| `invalid-input-type.tfd` | Criterion 2: Input Statement Data Type Mismatch (`E302`) | 1 |
| `invalid-input-undeclared.tfd` | Criterion 2: Input Statement Variable/Type Not Declared (`E203`) | 1 |
| `invalid-output-type.tfd` | Criterion 3: Output Statement Data Type Mismatch (`E302`) | 1 |
| `invalid-output-undeclared.tfd` | Criterion 3: Output Statement Variable Not Declared (`E203`) | 1 |
| `invalid-assignment-type.tfd` | Criterion 4: Assignment (`let` / machine `next`) Data Type Mismatch (`E302`) | 1 |
| `invalid-assignment-undeclared.tfd` | Criterion 4: Assignment Variable Not Declared (`E203`) | 1 |
| `invalid-condition-type.tfd` | Criterion 5: Condition Statement Data Type Mismatch (`E302`) | 1 |
| `invalid-condition-undeclared.tfd` | Criterion 5: Condition Statement Variable Not Declared (`E203`) | 1 |
| `invalid-iterative-type.tfd` | Criterion 6: Iterative Statement Data Type Mismatch (`E302`) | 1 |
| `invalid-iterative-undeclared.tfd` | Criterion 6: Iterative Statement Variable Not Declared (`E203`) | 1 |
| `invalid-declaration-type.tfd` | Criterion 7: Declaration Statement Data Type Mismatch (`E302`) | 1 |
| `invalid-declaration-undeclared.tfd` | Criterion 7: Declaration Statement Variable Not Declared (`E203`) | 1 |
| `invalid-declaration-double.tfd` | Criterion 7: Double Declaration (`E202`) | 1 |
| `invalid-additional.tfd` | Criterion 8: Additional semantic errors (non-exhaustive `match` `E310`, arity mismatch `E303`) | 1 |
| `invalid-cycle.tfd` | Criterion 8: Machine candidate dependency cycle (`E404`) | 1 |
| `invalid-recovery.tfd` | Criteria 9 & 10: Multi-error semantic recovery and 1-based line/column diagnostics | 1 |
