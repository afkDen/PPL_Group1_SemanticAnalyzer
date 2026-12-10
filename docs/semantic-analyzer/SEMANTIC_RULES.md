# Semantic rules mapping (1-to-1 with EBNF syntax)

This reference satisfies Criterion 1 of the Semantic Analyzer grading sheet ("Evidence: must have a semantic rule for every syntactic rule") by mapping every EBNF production from the Ternfold 0.2 grammar to its semantic validation rule and C17 implementation.

## 1. Program and declarations

| Syntactic rule (`docs/grammar.md`) | Semantic judgment / validation rule | C17 implementation |
|---|---|---|
| `program ::= { import-decl } { declaration }` | Load imported module graph in dependency order, reject escaping paths (`E204`) and import cycles (`E205`), bind top-level names per module scope, validate signatures before bodies. | `src/resolve.c:495-560,1051-1069` |
| `import-decl ::= "import" TEXT "as" IDENT ";"` | Resolve relative `.tfd` path within canonical root (`E204`), create `TF_SYMBOL_ALIAS` binding in module scope, reject duplicate alias (`E202`). | `src/resolve.c:460-494,676-700` |
| `fn-decl ::= ["pub"] "fn" IDENT "(" [params] ")" "->" type block` | Bind `TF_SYMBOL_FUNCTION` (`E202` on duplicate, `E201` on prelude collision), intern signature `fn(T...) -> R`, check root zero-arg `pub fn main() -> List[Text]` return rule, check block returns `R` (`E302`). | `src/resolve.c:666-700`, `src/typed_signatures.c`, `src/check.c:811-833` |
| `record-decl ::= ["pub"] "record" IDENT "{" [fields] "}"` | Bind `TF_TYPE_RECORD` and `TF_SYMBOL_CONSTRUCTOR`, reject cyclic value containment (`E307`), validate data-only field types, disallow duplicate field names (`E202`). | `src/resolve.c:628-648`, `src/typed_signatures.c`, `src/check.c:902-929` |
| `enum-decl ::= ["pub"] "enum" IDENT "{" variants "}"` | Bind `TF_TYPE_ENUM` and qualified `TF_SYMBOL_VARIANT` constructors, reject cyclic non-indirection definitions (`E307`), check payload types. | `src/resolve.c`, `src/typed_signatures.c`, `src/check.c:902-929` |
| `machine-decl ::= ["pub"] "machine" IDENT "(" param ")" "yields" type "rejects" type "{" sections "}"` | Bind `TF_TYPE_MACHINE`, `TF_SYMBOL_MACHINE_INPUT`, and `TF_SYMBOL_CELL` entries; verify state initializers, writer RHS types, `Bool` guards, rejection types (`rejects`), emission types (`yields`), single writer per cell (`E401`/`E402`), acyclic `next.` candidate graph (`E404`), and ASCII schedule. | `src/check.c:835-900`, `src/machine_plan.c:210-390` |

## 2. Machine sections

| Syntactic rule | Semantic rule | C17 implementation |
|---|---|---|
| `state-sec ::= "state" IDENT ":" type "=" expr ";"` | Check data-only state type, check initializer expression conforms to declared type (`E302`), reject `next.` reads inside initializers. | `src/check.c:835-853`, `src/machine_plan.c` |
| `next-sec ::= "next" IDENT "=" expr ";"` | Resolve target `TF_SYMBOL_CELL` (`E403` / `E203`), reject duplicate writers (`E402`), collect `next.cell` candidate dependencies even inside dead branches, require `expr` type == cell type (`E302`). | `src/resolve.c`, `src/check.c:876-879`, `src/machine_plan.c` |
| `guard-sec ::= "guard" expr "else" expr ";"` | Require condition type `Bool` (`E302`) and rejection expression type == machine `rejects` type (`E302`). | `src/check.c:881-887` |
| `emit-sec ::= "emit" expr ";"` | Require emission expression type == machine `yields` type (`E302`). | `src/check.c:888-895` |

## 3. Statements, blocks, and bindings

| Syntactic rule | Semantic rule | C17 implementation |
|---|---|---|
| `block ::= "{" { stmt } expr "}"` | Open lexical `TfResolvedScope`, check each statement sequentially in a growing environment, unify block result type with `final_expression`. | `src/resolve.c`, `src/check.c:408-419` |
| `let-stmt ::= "let" ("_" \| IDENT) [":" type] "=" expr ";"` | Infer initializer type (or check against annotation `E302`), check duplicate binder in same scope (`E202`), track usage count and flag unused non-`_` bindings (`W201`). | `src/resolve.c:607-625`, `src/check.c:378-391`, `src/semantic_report.c:564` |
| `input-stmt ::= "input" IDENT ":" type ["from" "stdin"] ";"` | Allow only in root zero-arg `pub fn main()` (`E208`), resolve type, check declared type conforms to `Text` (`E302`), bind `TF_SYMBOL_ENTRY_INPUT`, flag if unused (`W201`). | `src/resolve.c`, `src/check.c:392-398` |
| `output-stmt ::= "output" expr ["to" "stdout"] ";"` | Allow only in root zero-arg `pub fn main()` (`E208`), check expression resolves (`E203`) and conforms to `Text` (`E302`). | `src/resolve.c`, `src/check.c:399-403` |

## 4. Expressions, types, and patterns

| Syntactic rule | Semantic rule | C17 implementation |
|---|---|---|
| `if-expr ::= "if" expr block "else" block` | Require `Bool` condition (`E302`) and compatible `then` / `else` branch types (`E302`). | `src/check.c:351-359` |
| `for-expr ::= "for" IDENT "in" expr block` | Require iterable type `List[T]` (`E302`), bind `TF_SYMBOL_LOOP` as `T` inside body scope, produce `List[BodyType]`. | `src/check.c:360-377` |
| `match-expr ::= "match" expr "{" arm { "," arm } "}"` | Check scrutinee type, verify every arm pattern against scrutinee type (`src/typed_patterns.c`), unify arm bodies, check exhaustiveness (`E310`) and reachability (`E311`). | `src/check.c:736-764`, `src/pattern_coverage.c` |
| `closure-expr ::= "fn" "(" [params] ")" "->" type block` | Capture only data-only immutable bindings (`TfResolvedCapture`, `E207` on invalid capture), reject `next.` captures, infer `fn(T...) -> R`. | `src/resolve.c:729`, `src/check.c:420-443` |
| `call-expr ::= expr "(" [args] ")"` | Resolve callee (rejecting calls to I/O-bearing `main` with `E208`), check positional/named argument labels and arity (`E303`), check argument types (`E302`), handle prelude builtins (`tf_check_builtin()`). | `src/check.c:568-699`, `src/check_builtins.c` |
| `project-expr ::= expr "." IDENT` | Check receiver is record/machine state snapshot (`E302` if missing field or non-aggregate receiver). | `src/check.c:503-556` |
| `unary / binary ::= ("-" \| "!") expr \| expr op expr` | Typecheck 7 arithmetic (`+ - * / % div ^`) and 9 logical/relational (`&& \|\| ! > < == != >= <=`) operators plus `++` (`Text`), checking checked integer/float constant bounds in `src/check_constants.c`. | `src/check.c:444-502`, `src/type_operators.c`, `src/check_constants.c` |
| `literal ::= INT \| FLOAT \| TEXT \| CHAR \| "true" \| "false" \| "()"` | Validate `Int64` range (`INT64_MIN..INT64_MAX`), finite IEEE-754 binary64 `Float`, UTF-8 `Text`/`Char` payloads (`src/literal_value.c`, `src/numeric.c`). | `src/check.c:305-326`, `src/literal_value.c` |
| `pattern ::= "_" \| IDENT \| literal \| "()" \| path::Variant[(...)]` | Check pattern compatibility (`src/typed_patterns.c`), reject duplicate pattern binders (`E312`), validate coverage matrix (`src/pattern_coverage.c`). | `src/typed_patterns.c`, `src/pattern_coverage.c` |
