#include "ternfold/semantic_report.h"
#include "typed_signatures.h"
#include "internal.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t length, capacity;
    bool failed;
} StrBuf;

typedef struct {
    size_t machine_index;
    const char *machine_name;
    const char *module_path;
    size_t *cell_ids;
    char **cell_names;
    char **cell_types;
    size_t cell_count;
    size_t *dep_from;
    size_t *dep_to;
    size_t dep_count;
    size_t *schedule;
    size_t schedule_count;
} MachineSummary;

typedef struct {
    size_t id;
    size_t parent_id;
    const char *module_path;
} ScopeSummary;

struct TfSemanticReport {
    TfAllocator allocator;
    TfSemanticSymbolEntry *entries;
    size_t count;
    size_t unused_count;
    ScopeSummary *scopes;
    size_t scope_count;
    MachineSummary *machines;
    size_t machine_count;
};

static void drop(TfAllocator a, const void *p) {
    if (p != NULL) a.deallocate(a.context, (void *)p);
}

static char *dup_slice(TfAllocator a, const char *s, size_t len) {
    char *out = a.allocate(a.context, len + 1);
    if (out == NULL) return NULL;
    if (len != 0) memcpy(out, s, len);
    out[len] = '\0';
    return out;
}

static char *dup_cstr(TfAllocator a, const char *s) {
    return dup_slice(a, s != NULL ? s : "", s != NULL ? strlen(s) : 0);
}

static void sb_append_n(StrBuf *b, TfAllocator a, const char *s, size_t len) {
    size_t needed;
    if (b->failed || len == 0) return;
    if (len > SIZE_MAX - b->length - 1) { b->failed = true; return; }
    needed = b->length + len + 1;
    if (needed > b->capacity) {
        size_t next = b->capacity == 0 ? 64 : b->capacity;
        char *grown;
        while (next < needed) {
            if (next > SIZE_MAX / 2) { next = needed; break; }
            next *= 2;
        }
        grown = a.allocate(a.context, next);
        if (grown == NULL) { b->failed = true; return; }
        if (b->length != 0) memcpy(grown, b->data, b->length);
        drop(a, b->data);
        b->data = grown;
        b->capacity = next;
    }
    memcpy(b->data + b->length, s, len);
    b->length += len;
    b->data[b->length] = '\0';
}

static void sb_append(StrBuf *b, TfAllocator a, const char *s) {
    if (s != NULL) sb_append_n(b, a, s, strlen(s));
}

static void sb_append_ast_text(StrBuf *b, TfAllocator a, TfAstText t) {
    if (t.data != NULL && t.length != 0) {
        sb_append_n(b, a, (const char *)t.data, t.length);
    }
}

static const char *symbol_kind_name(TfSymbolKind k) {
    switch (k) {
    case TF_SYMBOL_BUILTIN: return "BUILTIN";
    case TF_SYMBOL_FUNCTION: return "FUNCTION";
    case TF_SYMBOL_CONSTRUCTOR: return "CONSTRUCTOR";
    case TF_SYMBOL_VARIANT: return "VARIANT";
    case TF_SYMBOL_ALIAS: return "ALIAS";
    case TF_SYMBOL_PARAMETER: return "PARAMETER";
    case TF_SYMBOL_LOCAL: return "LOCAL";
    case TF_SYMBOL_PATTERN: return "PATTERN";
    case TF_SYMBOL_LOOP: return "LOOP";
    case TF_SYMBOL_ENTRY_INPUT: return "ENTRY_INPUT";
    case TF_SYMBOL_MACHINE_INPUT: return "MACHINE_INPUT";
    case TF_SYMBOL_CELL: return "CELL";
    case TF_SYMBOL_FIELD: return "FIELD";
    }
    return "UNKNOWN";
}

static bool warnable_unused_kind(TfSymbolKind k) {
    switch (k) {
    case TF_SYMBOL_LOCAL:
    case TF_SYMBOL_PARAMETER:
    case TF_SYMBOL_LOOP:
    case TF_SYMBOL_PATTERN:
    case TF_SYMBOL_ENTRY_INPUT:
    case TF_SYMBOL_MACHINE_INPUT:
        return true;
    default:
        return false;
    }
}

static void format_type_rec(StrBuf *b, TfAllocator a, const TfResolution *res,
                            const TfTypeStore *store, TfConcreteTypeId id, size_t depth) {
    const TfConcreteType *t;
    if (b->failed) return;
    if (depth > 32) { sb_append(b, a, "..."); return; }
    t = tf_type_store_get(store, id);
    if (t == NULL) { sb_append(b, a, "<unresolved>"); return; }
    switch (t->kind) {
    case TF_CONCRETE_INT: sb_append(b, a, "Int"); break;
    case TF_CONCRETE_FLOAT: sb_append(b, a, "Float"); break;
    case TF_CONCRETE_BOOL: sb_append(b, a, "Bool"); break;
    case TF_CONCRETE_TEXT: sb_append(b, a, "Text"); break;
    case TF_CONCRETE_CHAR: sb_append(b, a, "Char"); break;
    case TF_CONCRETE_UNIT: sb_append(b, a, "Unit"); break;
    case TF_CONCRETE_LIST:
        sb_append(b, a, "List[");
        format_type_rec(b, a, res, store, t->as.element, depth + 1);
        sb_append(b, a, "]");
        break;
    case TF_CONCRETE_OPTION:
        sb_append(b, a, "Option[");
        format_type_rec(b, a, res, store, t->as.element, depth + 1);
        sb_append(b, a, "]");
        break;
    case TF_CONCRETE_DECISION:
        sb_append(b, a, "Decision[");
        format_type_rec(b, a, res, store, t->as.decision.machine, depth + 1);
        sb_append(b, a, ", ");
        format_type_rec(b, a, res, store, t->as.decision.output, depth + 1);
        sb_append(b, a, ", ");
        format_type_rec(b, a, res, store, t->as.decision.rejection, depth + 1);
        sb_append(b, a, "]");
        break;
    case TF_CONCRETE_RECORD:
    case TF_CONCRETE_ENUM:
    case TF_CONCRETE_MACHINE: {
        const TfResolvedType *rt = tf_resolution_type(res, t->as.nominal);
        if (rt != NULL) sb_append_ast_text(b, a, rt->name);
        else sb_append(b, a, "<nominal>");
        break;
    }
    case TF_CONCRETE_FUNCTION:
        sb_append(b, a, "fn(");
        for (size_t i = 0; i < t->as.function.arity; ++i) {
            if (i != 0) sb_append(b, a, ", ");
            format_type_rec(b, a, res, store, t->as.function.parameters[i], depth + 1);
        }
        sb_append(b, a, ") -> ");
        format_type_rec(b, a, res, store, t->as.function.result, depth + 1);
        break;
    }
}

static char *format_type(TfAllocator a, const TfResolution *res,
                         const TfTypeStore *store, TfConcreteTypeId id) {
    StrBuf b = {0};
    if (store == NULL || id.index == 0) return dup_cstr(a, "<error/untyped>");
    format_type_rec(&b, a, res, store, id, 0);
    if (b.failed) { drop(a, b.data); return NULL; }
    return b.data != NULL ? b.data : dup_cstr(a, "<unresolved>");
}

static void append_escaped_preview(StrBuf *b, TfAllocator a, const unsigned char *bytes, size_t len) {
    size_t at = 0, count = 0;
    while (at < len && count < 28) {
        unsigned char c = bytes[at];
        if (c == '\n') { sb_append(b, a, "\\n"); ++at; }
        else if (c == '\r') { sb_append(b, a, "\\r"); ++at; }
        else if (c == '\t') { sb_append(b, a, "\\t"); ++at; }
        else if (c < 32 || c == 127) {
            char esc[8];
            snprintf(esc, sizeof esc, "\\x%02X", (unsigned)c);
            sb_append(b, a, esc);
            ++at;
        } else {
            uint32_t scalar = 0; size_t end = 0;
            if (!tf_decode(bytes, len, at, &scalar, &end)) { sb_append(b, a, "?"); ++at; }
            else { sb_append_n(b, a, (const char *)(bytes + at), end - at); at = end; }
        }
        ++count;
    }
    if (at < len) sb_append(b, a, "...");
}

static void describe_initializer(StrBuf *b, TfAllocator a, const TfAst *ast, TfNodeId expr_id) {
    const TfAstNode *expr = tf_ast_get(ast, expr_id);
    size_t depth = 0;
    while (expr != NULL && expr->kind == TF_AST_GROUP && depth < 16) {
        expr = tf_ast_get(ast, expr->as.group.expression);
        ++depth;
    }
    if (expr == NULL) { sb_append(b, a, "<computed>"); return; }
    if (expr->kind == TF_AST_UNARY && expr->as.unary.op == TF_MINUS) {
        const TfAstNode *inner = tf_ast_get(ast, expr->as.unary.operand);
        if (inner != NULL && inner->kind == TF_AST_LITERAL &&
            (inner->as.literal.token == TF_INT || inner->as.literal.token == TF_FLOAT)) {
            sb_append(b, a, "-");
            sb_append_ast_text(b, a, inner->as.literal.value);
            return;
        }
    }
    switch (expr->kind) {
    case TF_AST_LITERAL:
        if (expr->as.literal.negative) sb_append(b, a, "-");
        if (expr->as.literal.token == TF_TEXT) {
            sb_append(b, a, "\"");
            append_escaped_preview(b, a, expr->as.literal.value.data, expr->as.literal.value.length);
            sb_append(b, a, "\"");
        } else if (expr->as.literal.token == TF_CHAR) {
            sb_append(b, a, "'");
            append_escaped_preview(b, a, expr->as.literal.value.data, expr->as.literal.value.length);
            sb_append(b, a, "'");
        } else {
            sb_append_ast_text(b, a, expr->as.literal.value);
        }
        break;
    case TF_AST_UNIT:
        sb_append(b, a, "()");
        break;
    case TF_AST_LIST: {
        char buf[32];
        snprintf(buf, sizeof buf, "[%zu items]", expr->as.list.elements.count);
        sb_append(b, a, buf);
        break;
    }
    default:
        sb_append(b, a, "<computed>");
        break;
    }
}

static char *format_after_value(TfAllocator a, const TfResolvedModule *mod,
                                const TfResolvedSymbol *sym) {
    StrBuf b = {0};
    const TfAst *ast = mod != NULL ? mod->ast : NULL;
    const TfAstNode *decl = ast != NULL ? tf_ast_get(ast, sym->declaration) : NULL;
    switch (sym->kind) {
    case TF_SYMBOL_FUNCTION:
        sb_append(&b, a, "<function>");
        break;
    case TF_SYMBOL_CONSTRUCTOR:
        sb_append(&b, a, "<constructor>");
        break;
    case TF_SYMBOL_VARIANT:
        sb_append(&b, a, "<variant>");
        break;
    case TF_SYMBOL_ALIAS:
        sb_append(&b, a, "<module>");
        break;
    case TF_SYMBOL_ENTRY_INPUT:
        sb_append(&b, a, "<stdin>");
        break;
    case TF_SYMBOL_MACHINE_INPUT:
        sb_append(&b, a, "<machine-input>");
        break;
    case TF_SYMBOL_FIELD:
        sb_append(&b, a, "<field>");
        break;
    case TF_SYMBOL_PARAMETER:
        sb_append(&b, a, "<param>");
        break;
    case TF_SYMBOL_LOOP:
        sb_append(&b, a, "<loop-item>");
        break;
    case TF_SYMBOL_PATTERN:
        sb_append(&b, a, "<pattern-bind>");
        break;
    case TF_SYMBOL_LOCAL:
        if (decl != NULL && decl->kind == TF_AST_LET) {
            describe_initializer(&b, a, ast, decl->as.binding.value);
        } else {
            sb_append(&b, a, "<local>");
        }
        break;
    case TF_SYMBOL_CELL:
        if (decl != NULL && decl->kind == TF_AST_STATE) {
            describe_initializer(&b, a, ast, decl->as.state.value);
        } else {
            sb_append(&b, a, "<state-cell>");
        }
        break;
    default:
        sb_append(&b, a, "<symbol>");
        break;
    }
    if (b.failed) { drop(a, b.data); return NULL; }
    return b.data != NULL ? b.data : dup_cstr(a, "<unknown>");
}

TfStatus tf_semantic_report_build(TfSemanticReport **out,
                                  const TfResolution *resolution,
                                  const TfTypedSignatures *signatures,
                                  const TfTypedProgram *typed,
                                  const TfMachineProgram *machines,
                                  const TfAllocator *allocator) {
    TfAllocator a = tf_allocator(allocator);
    TfSemanticReport *report = NULL;
    size_t total_symbols, user_count = 0, ref_count;
    size_t *uses_by_symbol = NULL;
    const TfTypeStore *store = NULL;

    if (out == NULL) return TF_HOST_ERROR;
    *out = NULL;
    if (resolution == NULL || !tf_allocator_valid(a)) return TF_HOST_ERROR;

    if (typed != NULL) store = tf_typed_program_store(typed);
    else if (signatures != NULL) store = tf_signatures_store((TfTypedSignatures *)signatures);

    total_symbols = tf_resolution_symbol_count(resolution);
    if (total_symbols != 0) {
        uses_by_symbol = a.allocate(a.context, total_symbols * sizeof *uses_by_symbol);
        if (uses_by_symbol == NULL) return TF_HOST_ERROR;
        memset(uses_by_symbol, 0, total_symbols * sizeof *uses_by_symbol);
    }

    ref_count = tf_resolution_reference_count(resolution);
    for (size_t i = 0; i < ref_count; ++i) {
        const TfResolvedReference *ref = tf_resolution_reference_at(resolution, i);
        if (ref != NULL && ref->kind != TF_REFERENCE_DECLARATION &&
            ref->symbol.owner == resolution && ref->symbol.index >= 1 &&
            ref->symbol.index <= total_symbols) {
            ++uses_by_symbol[ref->symbol.index - 1];
        }
    }

    /* Count record field/named-argument projections resolved during typechecking. */
    if (typed != NULL) {
        size_t mod_count = tf_resolution_module_count(resolution);
        for (size_t m = 0; m < mod_count; ++m) {
            const TfResolvedModule *mod = tf_resolution_module_at(resolution, m);
            size_t ast_count = (mod != NULL && mod->ast != NULL) ? tf_ast_count(mod->ast) : 0;
            for (size_t n = 0; n < ast_count; ++n) {
                const TfAstNode *node = tf_ast_at(mod->ast, n);
                const TfTypedNode *tn = node != NULL ? tf_typed_program_node(typed, node->id) : NULL;
                if (tn != NULL && tn->target.owner == resolution &&
                    tn->target.index >= 1 && tn->target.index <= total_symbols) {
                    /* Only add typed-only targets such as record fields/arguments not already in references. */
                    if (tf_resolution_reference(resolution, node->id) == NULL) {
                        ++uses_by_symbol[tn->target.index - 1];
                    }
                }
            }
        }
    }

    for (size_t i = 0; i < total_symbols; ++i) {
        const TfResolvedSymbol *sym = tf_resolution_symbol_at(resolution, i);
        if (sym != NULL && sym->module.index != 0) ++user_count;
    }

    report = a.allocate(a.context, sizeof *report);
    if (report == NULL) { drop(a, uses_by_symbol); return TF_HOST_ERROR; }
    *report = (TfSemanticReport){0};
    report->allocator = a;

    if (user_count != 0) {
        size_t idx = 0;
        report->entries = a.allocate(a.context, user_count * sizeof *report->entries);
        if (report->entries == NULL) goto fail;
        memset(report->entries, 0, user_count * sizeof *report->entries);
        report->count = user_count;

        for (size_t i = 0; i < total_symbols; ++i) {
            const TfResolvedSymbol *sym = tf_resolution_symbol_at(resolution, i);
            const TfResolvedModule *mod;
            const TfResolvedScope *scope;
            TfLocation loc = {0};
            TfConcreteTypeId tid = {0};
            size_t uses;
            bool is_discard;

            if (sym == NULL || sym->module.index == 0) continue;
            mod = tf_resolution_module(resolution, sym->module);
            scope = tf_resolution_scope(resolution, sym->scope);
            uses = uses_by_symbol[sym->id.index - 1];
            is_discard = sym->name.length == 0 || (sym->name.data != NULL && sym->name.data[0] == '_');

            if (sym->name.span.source != NULL && sym->name.span.source->valid) {
                (void)tf_source_location(sym->name.span.source, sym->name.span.start, &loc);
            }
            if (typed != NULL) tid = tf_typed_program_symbol(typed, sym->id);
            if (tid.index == 0 && signatures != NULL) {
                tid = tf_signatures_symbol(signatures, sym->id);
            }

            report->entries[idx].index = idx + 1;
            report->entries[idx].symbol_id = sym->id;
            report->entries[idx].name = dup_slice(a, (const char *)sym->name.data, sym->name.length);
            report->entries[idx].kind = symbol_kind_name(sym->kind);
            report->entries[idx].module_path = dup_cstr(a, (mod != NULL && mod->relative_path != NULL) ? mod->relative_path : "<unknown>");
            report->entries[idx].scope_id = sym->scope.index;
            report->entries[idx].parent_scope_id = scope != NULL ? scope->parent.index : 0;
            report->entries[idx].line = loc.line;
            report->entries[idx].column = loc.column;
            report->entries[idx].before_token = "IDENTIFIER";
            report->entries[idx].before_type = "unresolved";
            report->entries[idx].before_value = "unbound";
            report->entries[idx].after_type = format_type(a, resolution, store, tid);
            report->entries[idx].after_value = format_after_value(a, mod, sym);
            report->entries[idx].use_count = uses;
            report->entries[idx].unused_warned = warnable_unused_kind(sym->kind) && uses == 0 && !is_discard;
            report->entries[idx].changed = true;
            report->entries[idx].span = sym->name.span;

            if (report->entries[idx].name == NULL ||
                report->entries[idx].module_path == NULL ||
                report->entries[idx].after_type == NULL ||
                report->entries[idx].after_value == NULL) {
                goto fail;
            }
            if (report->entries[idx].unused_warned) ++report->unused_count;
            ++idx;
        }
    }

    /* Snapshot scopes for --trace-semantic */
    report->scope_count = tf_resolution_scope_count(resolution);
    if (report->scope_count != 0) {
        report->scopes = a.allocate(a.context, report->scope_count * sizeof *report->scopes);
        if (report->scopes == NULL) goto fail;
        memset(report->scopes, 0, report->scope_count * sizeof *report->scopes);
        for (size_t i = 0; i < report->scope_count; ++i) {
            const TfResolvedScope *sc = tf_resolution_scope_at(resolution, i);
            const TfResolvedModule *mod = sc != NULL ? tf_resolution_module(resolution, sc->module) : NULL;
            report->scopes[i].id = sc != NULL ? sc->id.index : 0;
            report->scopes[i].parent_id = sc != NULL ? sc->parent.index : 0;
            report->scopes[i].module_path = (mod != NULL && mod->relative_path != NULL) ? mod->relative_path : "<prelude>";
        }
    }

    /* Snapshot machine dependency & schedule plans for --trace-semantic */
    if (machines != NULL && tf_machine_program_count(machines) != 0) {
        size_t mc = tf_machine_program_count(machines);
        report->machines = a.allocate(a.context, mc * sizeof *report->machines);
        if (report->machines == NULL) goto fail;
        memset(report->machines, 0, mc * sizeof *report->machines);
        report->machine_count = mc;
        for (size_t i = 0; i < mc; ++i) {
            const TfMachinePlan *mp = tf_machine_program_at(machines, i);
            MachineSummary *ms = &report->machines[i];
            const TfResolvedModule *mod = mp != NULL ? tf_resolution_module_at(resolution, mp->type.module_index > 0 ? mp->type.module_index - 1 : 0) : NULL;
            if (mp == NULL) continue;
            ms->machine_index = i;
            ms->machine_name = dup_slice(a, (const char *)mp->name.data, mp->name.length);
            ms->module_path = dup_cstr(a, (mod != NULL && mod->relative_path != NULL) ? mod->relative_path : "<module>");
            if (ms->machine_name == NULL || ms->module_path == NULL) goto fail;
            if (mp->cell_count != 0) {
                ms->cell_ids = a.allocate(a.context, mp->cell_count * sizeof *ms->cell_ids);
                ms->cell_names = a.allocate(a.context, mp->cell_count * sizeof *ms->cell_names);
                ms->cell_types = a.allocate(a.context, mp->cell_count * sizeof *ms->cell_types);
                if (ms->cell_ids == NULL || ms->cell_names == NULL || ms->cell_types == NULL) goto fail;
                memset(ms->cell_names, 0, mp->cell_count * sizeof *ms->cell_names);
                memset(ms->cell_types, 0, mp->cell_count * sizeof *ms->cell_types);
                ms->cell_count = mp->cell_count;
                for (size_t c = 0; c < mp->cell_count; ++c) {
                    ms->cell_ids[c] = mp->cells[c].id;
                    ms->cell_names[c] = dup_slice(a, (const char *)mp->cells[c].name.data, mp->cells[c].name.length);
                    ms->cell_types[c] = format_type(a, resolution, store, mp->cells[c].type);
                    if (ms->cell_names[c] == NULL || ms->cell_types[c] == NULL) goto fail;
                }
            }
            if (mp->dependency_count != 0) {
                ms->dep_from = a.allocate(a.context, mp->dependency_count * sizeof *ms->dep_from);
                ms->dep_to = a.allocate(a.context, mp->dependency_count * sizeof *ms->dep_to);
                if (ms->dep_from == NULL || ms->dep_to == NULL) goto fail;
                ms->dep_count = mp->dependency_count;
                for (size_t d = 0; d < mp->dependency_count; ++d) {
                    ms->dep_from[d] = mp->dependencies[d].prerequisite;
                    ms->dep_to[d] = mp->dependencies[d].dependent;
                }
            }
            if (mp->schedule_count != 0) {
                ms->schedule = a.allocate(a.context, mp->schedule_count * sizeof *ms->schedule);
                if (ms->schedule == NULL) goto fail;
                ms->schedule_count = mp->schedule_count;
                for (size_t s = 0; s < mp->schedule_count; ++s) {
                    ms->schedule[s] = mp->schedule[s];
                }
            }
        }
    }

    drop(a, uses_by_symbol);
    *out = report;
    return TF_OK;

fail:
    drop(a, uses_by_symbol);
    tf_semantic_report_destroy(report);
    return TF_HOST_ERROR;
}

void tf_semantic_report_destroy(TfSemanticReport *report) {
    TfAllocator a;
    if (report == NULL) return;
    a = report->allocator;
    for (size_t i = 0; i < report->count; ++i) {
        drop(a, report->entries[i].name);
        drop(a, report->entries[i].module_path);
        drop(a, report->entries[i].after_type);
        drop(a, report->entries[i].after_value);
    }
    drop(a, report->entries);
    drop(a, report->scopes);
    for (size_t i = 0; i < report->machine_count; ++i) {
        MachineSummary *ms = &report->machines[i];
        drop(a, ms->machine_name);
        drop(a, ms->module_path);
        drop(a, ms->cell_ids);
        for (size_t c = 0; c < ms->cell_count; ++c) {
            if (ms->cell_names != NULL) drop(a, ms->cell_names[c]);
            if (ms->cell_types != NULL) drop(a, ms->cell_types[c]);
        }
        drop(a, ms->cell_names);
        drop(a, ms->cell_types);
        drop(a, ms->dep_from);
        drop(a, ms->dep_to);
        drop(a, ms->schedule);
    }
    drop(a, report->machines);
    drop(a, report);
}

size_t tf_semantic_report_count(const TfSemanticReport *report) {
    return report != NULL ? report->count : 0;
}

const TfSemanticSymbolEntry *tf_semantic_report_at(const TfSemanticReport *report, size_t index) {
    return report != NULL && index < report->count ? &report->entries[index] : NULL;
}

size_t tf_semantic_report_unused_count(const TfSemanticReport *report) {
    return report != NULL ? report->unused_count : 0;
}

TfStatus tf_semantic_collect_warnings(const TfSemanticReport *report, TfDiagnosticBag *bag) {
    static const char help_msg[] = "prefix with '_' if the binding is intentionally unused";
    if (report == NULL || bag == NULL) return TF_HOST_ERROR;
    for (size_t i = 0; i < report->count; ++i) {
        const TfSemanticSymbolEntry *e = &report->entries[i];
        TfDiagnosticLabel label;
        TfDiagnosticText help = {help_msg, sizeof(help_msg) - 1};
        TfDiagnosticRecord rec = {0};
        if (!e->unused_warned) continue;
        label = (TfDiagnosticLabel){e->span, true, {"declared here and never referenced", 34}};
        rec.code = "W201";
        rec.severity = TF_DIAG_WARNING;
        rec.message = (TfDiagnosticText){"variable declared but not used", 30};
        if (e->span.source != NULL) {
            rec.labels = &label;
            rec.label_count = 1;
        }
        rec.help = &help;
        rec.help_count = 1;
        if (tf_diagnostic_bag_add(bag, &rec) != TF_OK) return TF_HOST_ERROR;
    }
    return TF_OK;
}

static bool write_json_str(FILE *f, const char *s) {
    size_t at = 0, len = s != NULL ? strlen(s) : 0;
    if (fputc('"', f) == EOF) return false;
    while (at < len) {
        unsigned char c = (unsigned char)s[at];
        if (c == '"' || c == '\\') {
            if (fputc('\\', f) == EOF || fputc(c, f) == EOF) return false;
            ++at;
        } else if (c < 32 || c == 127) {
            if (fprintf(f, "\\u%04x", (unsigned)c) < 0) return false;
            ++at;
        } else {
            uint32_t scalar = 0; size_t end = 0;
            if (!tf_decode((const unsigned char *)s, len, at, &scalar, &end)) {
                if (fprintf(f, "\\u%04x", (unsigned)c) < 0) return false;
                ++at;
            } else {
                if (fwrite(s + at, 1, end - at, f) != end - at) return false;
                at = end;
            }
        }
    }
    return fputc('"', f) != EOF;
}

TfStatus tf_semantic_report_write_text(FILE *stream, const TfSemanticReport *report) {
    if (stream == NULL || report == NULL || ferror(stream)) return TF_HOST_ERROR;
    if (fprintf(stream,
                "SYMBOL\tKIND\tSCOPE\tLINE:COL\tLEXICAL(BEFORE)\tSEMANTIC_TYPE(AFTER)\tVALUE_OR_STATE(AFTER)\tUSES\tSTATUS\n") < 0) {
        return TF_HOST_ERROR;
    }
    for (size_t i = 0; i < report->count; ++i) {
        const TfSemanticSymbolEntry *e = &report->entries[i];
        const char *status = e->unused_warned ? "UNUSED_WARNING(W201)" :
                             (e->use_count == 0 ? "DECLARED" : "USED");
        if (fprintf(stream, "%s\t%s\tS%zu\t%zu:%zu\t%s/%s\t%s\t%s\t%zu\t%s\n",
                    e->name, e->kind, e->scope_id, e->line, e->column,
                    e->before_token, e->before_value,
                    e->after_type, e->after_value, e->use_count, status) < 0) {
            return TF_HOST_ERROR;
        }
    }
    if (fprintf(stream, "# Summary: symbols=%zu enriched=%zu unused_warnings=%zu\n",
                report->count, report->count, report->unused_count) < 0) {
        return TF_HOST_ERROR;
    }
    return ferror(stream) ? TF_HOST_ERROR : TF_OK;
}

TfStatus tf_semantic_report_write_json(FILE *stream, const TfSemanticReport *report) {
    if (stream == NULL || report == NULL || ferror(stream)) return TF_HOST_ERROR;
    if (fprintf(stream,
                "{\"format\":\"ternfold-semantic-symbol-table\",\"schema_version\":1,"
                "\"symbol_count\":%zu,\"unused_warning_count\":%zu,\"symbols\":[",
                report->count, report->unused_count) < 0) {
        return TF_HOST_ERROR;
    }
    for (size_t i = 0; i < report->count; ++i) {
        const TfSemanticSymbolEntry *e = &report->entries[i];
        if (i != 0 && fputc(',', stream) == EOF) return TF_HOST_ERROR;
        if (fprintf(stream, "{\"index\":%zu,\"symbol_id\":%zu,\"name\":", e->index, e->symbol_id.index) < 0 ||
            !write_json_str(stream, e->name) ||
            fputs(",\"kind\":", stream) == EOF || !write_json_str(stream, e->kind) ||
            fputs(",\"module\":", stream) == EOF || !write_json_str(stream, e->module_path) ||
            fprintf(stream, ",\"scope_id\":%zu,\"parent_scope_id\":%zu,\"line\":%zu,\"column\":%zu",
                    e->scope_id, e->parent_scope_id, e->line, e->column) < 0 ||
            fputs(",\"before\":{\"token\":", stream) == EOF || !write_json_str(stream, e->before_token) ||
            fputs(",\"type\":", stream) == EOF || !write_json_str(stream, e->before_type) ||
            fputs(",\"value\":", stream) == EOF || !write_json_str(stream, e->before_value) ||
            fputs("},\"after\":{\"type\":", stream) == EOF || !write_json_str(stream, e->after_type) ||
            fputs(",\"value\":", stream) == EOF || !write_json_str(stream, e->after_value) ||
            fprintf(stream, "},\"use_count\":%zu,\"unused_warned\":%s,\"changed\":%s}",
                    e->use_count, e->unused_warned ? "true" : "false",
                    e->changed ? "true" : "false") < 0) {
            return TF_HOST_ERROR;
        }
    }
    if (fputs("]}\n", stream) == EOF) return TF_HOST_ERROR;
    return ferror(stream) ? TF_HOST_ERROR : TF_OK;
}

TfStatus tf_semantic_report_publish(const TfSemanticReport *report, const char *output_directory) {
    char *target = NULL, *temp = NULL;
    size_t dir_len;
    FILE *f = NULL;
    TfStatus status = TF_HOST_ERROR;
    if (report == NULL || output_directory == NULL || output_directory[0] == '\0') return TF_HOST_ERROR;
    dir_len = strlen(output_directory);
    target = malloc(dir_len + 32);
    temp = malloc(dir_len + 64);
    if (target == NULL || temp == NULL) goto done;
    snprintf(target, dir_len + 32, "%s/Semantic Symbol Table.txt", output_directory);
    snprintf(temp, dir_len + 64, "%s/.semantic-symbol-table.tmp", output_directory);
    f = fopen(temp, "wb");
    if (f == NULL) goto done;
    if (tf_semantic_report_write_text(f, report) != TF_OK || fflush(f) != 0) {
        (void)fclose(f);
        (void)remove(temp);
        goto done;
    }
    if (fclose(f) != 0) { (void)remove(temp); goto done; }
    (void)remove(target);
    if (rename(temp, target) != 0) {
        (void)remove(temp);
        goto done;
    }
    status = TF_OK;
done:
    free(target);
    free(temp);
    return status;
}

static bool print_scope_tree(FILE *f, const TfSemanticReport *report,
                             size_t scope_id, size_t depth) {
    if (depth > 64) return true;
    for (size_t i = 0; i < report->scope_count; ++i) {
        const ScopeSummary *sc = &report->scopes[i];
        if (sc->parent_id != scope_id) continue;
        for (size_t d = 0; d < depth; ++d) {
            if (fputs("|   ", f) == EOF) return false;
        }
        if (fprintf(f, "|-- Scope S%zu (%s)\n", sc->id, sc->module_path) < 0) return false;
        for (size_t j = 0; j < report->count; ++j) {
            const TfSemanticSymbolEntry *e = &report->entries[j];
            if (e->scope_id != sc->id) continue;
            for (size_t d = 0; d <= depth; ++d) {
                if (fputs("|   ", f) == EOF) return false;
            }
            if (fprintf(f, "\\-- %s %s : %s = %s [uses=%zu%s]\n",
                        e->kind, e->name, e->after_type, e->after_value,
                        e->use_count, e->unused_warned ? ", WARNING W201" : "") < 0) {
                return false;
            }
        }
        if (!print_scope_tree(f, report, sc->id, depth + 1)) return false;
    }
    return true;
}

TfStatus tf_semantic_trace_write(FILE *stream, const TfSemanticReport *report) {
    if (stream == NULL || report == NULL || ferror(stream)) return TF_HOST_ERROR;
    if (fputs("=== 1. Scope & Binding Tree ===\n", stream) == EOF) return TF_HOST_ERROR;
    if (!print_scope_tree(stream, report, 0, 0)) return TF_HOST_ERROR;

    if (fputs("\n=== 2. Symbol Table Enrichment (Lexical -> Semantic) ===\n", stream) == EOF) {
        return TF_HOST_ERROR;
    }
    for (size_t i = 0; i < report->count; ++i) {
        const TfSemanticSymbolEntry *e = &report->entries[i];
        if (fprintf(stream, "  #%zu %-16s (%s @ L%zu:C%zu) : [%s / %s] -> [%s = %s | uses=%zu%s]\n",
                    e->index, e->name, e->kind, e->line, e->column,
                    e->before_token, e->before_value,
                    e->after_type, e->after_value, e->use_count,
                    e->unused_warned ? " | W201" : "") < 0) {
            return TF_HOST_ERROR;
        }
    }

    if (fputs("\n=== 3. Machine Candidate Dependency & Schedule Graph ===\n", stream) == EOF) {
        return TF_HOST_ERROR;
    }
    if (report->machine_count == 0) {
        if (fputs("  (no machine declarations in validated program)\n", stream) == EOF) {
            return TF_HOST_ERROR;
        }
    } else {
        for (size_t m = 0; m < report->machine_count; ++m) {
            const MachineSummary *ms = &report->machines[m];
            if (fprintf(stream, "  Machine %s (%zu cells):\n", ms->machine_name, ms->cell_count) < 0) {
                return TF_HOST_ERROR;
            }
            if (ms->dep_count == 0) {
                if (fputs("    Dependencies: (independent candidate writers)\n", stream) == EOF) return TF_HOST_ERROR;
            } else {
                for (size_t d = 0; d < ms->dep_count; ++d) {
                    const char *from = ms->dep_from[d] < ms->cell_count ? ms->cell_names[ms->dep_from[d]] : "?";
                    const char *to = ms->dep_to[d] < ms->cell_count ? ms->cell_names[ms->dep_to[d]] : "?";
                    if (fprintf(stream, "    Edge: next.%s -> %s\n", from, to) < 0) return TF_HOST_ERROR;
                }
            }
            if (fputs("    ASCII Ready Schedule: ", stream) == EOF) return TF_HOST_ERROR;
            for (size_t s = 0; s < ms->schedule_count; ++s) {
                size_t cid = ms->schedule[s];
                const char *cname = cid < ms->cell_count ? ms->cell_names[cid] : "?";
                if (fprintf(stream, "%s%s", s != 0 ? " -> " : "", cname) < 0) return TF_HOST_ERROR;
            }
            if (fputc('\n', stream) == EOF) return TF_HOST_ERROR;
        }
    }
    return ferror(stream) ? TF_HOST_ERROR : TF_OK;
}
