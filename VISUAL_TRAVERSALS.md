# Visual traversals and semantic traces

This guide pairs Mermaid diagrams with live CLI traversal outputs across resolution, typechecking, Symbol Table enrichment, pattern coverage, and machine candidate scheduling.

## 1. Semantic analysis pipeline

```mermaid
flowchart TD
    ST[symbol-table.json] --> LOAD[tf_symbol_table_load: 1 token/call]
    LOAD --> RES[tf_resolve / tf_resolve_virtual: scopes, imports, E201-E208]
    RES --> SIG[tf_signatures_build: intern concrete types, E303/E307]
    SIG --> CHK[tf_check: statements, expressions, patterns, E301-E312]
    CHK --> PLN[tf_machine_program_build: Tarjan SCC E404, ASCII schedule]
    RES --> REP[tf_semantic_report_build]
    SIG --> REP
    CHK --> REP
    PLN --> REP
    REP --> WRN[tf_semantic_collect_warnings: warning W201]
    REP --> TBL[Semantic Symbol Table.txt & JSON]
    REP --> TRC[tf_semantic_trace_write: Scope Tree + Diff + DAG]
```

## 2. Live `--trace-semantic` output

Run on `examples/semantic/complete.tfd`:

```powershell
./build/ternfold.exe semantic examples/semantic/complete.tfd --trace-semantic --semantic-table demo-output
```

The command prints three visual traversal sections:
1. Scope & Binding Tree: nested `Scope S1`, `S2`, ... showing every declared symbol, resolved concrete type, initializer/value summary, use count, and any `WARNING W201`.
2. Symbol Table Enrichment (`Lexical -> Semantic`): before/after transformation showing each symbol moving from `[IDENTIFIER / unbound]` to `[<ConcreteType> = <value> | uses=N]`.
3. Machine Candidate Dependency & Schedule Graph: lexical `next.base -> adjusted` edge and deterministic ASCII ready schedule `base -> adjusted`.

## 3. Lexical-to-Semantic Symbol Table transformation

```mermaid
flowchart LR
    LEX["Lexical Symbol Table: IDENTIFIER / unresolved / unbound"] -->|tf_resolve + tf_check| SEM["Semantic Symbol Table: kind, ConcreteType, value/state, uses, W201"]
```

For example, in `examples/semantic/unused-warning.tfd`:
- `used_param` changes from `IDENTIFIER / unbound` to `PARAMETER`, type `Int`, value `<param>`, `uses=1`, status `USED`.
- `unused_local` changes from `IDENTIFIER / unbound` to `LOCAL`, type `Int`, value `99`, `uses=0`, status `UNUSED_WARNING(W201)`.

## 4. Machine dependency DAG and cycle detection

`tf_machine_program_build()` (`src/machine_plan.c`) scans lexical `next.cell` reads before any dead-branch elimination, builds dependency edges `prerequisite -> dependent`, rejects cycles (`E404`) via Tarjan strongly connected components, and schedules ready cells in ascending ASCII byte order:

```mermaid
flowchart LR
    B["next base = base + step_val"] -->|next.base read| A["next adjusted = next.base * 2"]
    A -->|next.adjusted read| G["guard next.adjusted > 0"]
    A -->|next.adjusted read| E["emit next.adjusted"]
```

On `examples/semantic/invalid-cycle.tfd` (`next a = next.b + delta;` and `next b = next.a + 1;`), Tarjan SCC detects the 2-node cycle `{a, b}` and reports `error[E404]` with labels on both `next.` reads.

## 5. Companion DFA and AST visualizations

The underlying scanner and parser visualizations remain available on every `.tfd` program:

```powershell
./build/ternfold.exe tokens --dfa-summary
./build/ternfold.exe tokens examples/semantic/complete.tfd --trace-dfa > demo-output/tokens.txt 2> demo-output/dfa-trace.txt
./build/ternfold.exe parse-table demo-output/symbol-table.json --tree > demo-output/ast-tree.txt
```
