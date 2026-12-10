# Semantic Analyzer documentation index

Coursework reference for `COSC 303: Programming Language Design` (`BSCS 3-2`, Group 1).

## Coursework deliverables

- [Semantic rules mapping](semantic-analyzer/SEMANTIC_RULES.md): 1-to-1 mapping from every EBNF syntactic rule to its semantic rule in `resolve.c`, `typed_signatures.c`, `check*.c`, `pattern_coverage.c`, and `machine_plan.c`.
- [Symbol Table changes](semantic-analyzer/SYMBOL_TABLE_CHANGES.md): Before/after transformation from lexical `symbol-table.json` to `Semantic Symbol Table.txt` and `semantic-symbol-table.json`.
- [Error recovery and warnings](semantic-analyzer/ERROR_RECOVERY.md): Multi-phase semantic error recovery, transactional probing undo, and non-blocking `W201` unused-variable warnings.
- [Invalid cases and diagnostics](semantic-analyzer/INVALID_CASES.md): Complete index of positive/negative fixtures across Criteria 2 through 10 and 1-based line/column diagnostics.

## Core language and compiler reference

- [Language specification](language-spec.md)
- [Concrete grammar](grammar.md)
- [Module system and resolution](module-system.md)
- [Type system](type-system.md)
- [Machine plan](machine-plan.md)
- [Diagnostics specification](diagnostics.md)
- [Compiler pipeline](compiler-pipeline.md)
- [Testing guide](testing.md)
- [Architectural decision records](decisions/README.md)
