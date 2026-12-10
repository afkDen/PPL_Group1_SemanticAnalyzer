#ifndef TERNFOLD_SEMANTIC_REPORT_H
#define TERNFOLD_SEMANTIC_REPORT_H

#include "ternfold/machine_plan.h"

typedef struct TfSemanticReport TfSemanticReport;

typedef struct {
    size_t index; /* 1-based user symbol order */
    TfSymbolId symbol_id;
    const char *name;
    const char *kind;
    const char *module_path;
    size_t scope_id;
    size_t parent_scope_id;
    size_t line;
    size_t column;
    const char *before_token;
    const char *before_type;
    const char *before_value;
    const char *after_type;
    const char *after_value;
    size_t use_count;
    bool unused_warned;
    bool changed;
    TfSpan span;
} TfSemanticSymbolEntry;

/* Builds an immutable semantic symbol report from a valid TfResolution and any
 * downstream signatures, typed program, and machine program produced for it.
 * All arguments other than out and resolution may be NULL when earlier phases
 * diagnosed errors. Caller owns *out and must destroy it before resolution,
 * signatures, typed, and machines. */
TfStatus tf_semantic_report_build(TfSemanticReport **out,
                                  const TfResolution *resolution,
                                  const TfTypedSignatures *signatures,
                                  const TfTypedProgram *typed,
                                  const TfMachineProgram *machines,
                                  const TfAllocator *allocator);

void tf_semantic_report_destroy(TfSemanticReport *report);

size_t tf_semantic_report_count(const TfSemanticReport *report);
const TfSemanticSymbolEntry *tf_semantic_report_at(const TfSemanticReport *report,
                                                   size_t index);
size_t tf_semantic_report_unused_count(const TfSemanticReport *report);

/* Emits non-blocking warning[W201] diagnostics into bag for every entry with
 * unused_warned == true (skipping '_' discard binders). */
TfStatus tf_semantic_collect_warnings(const TfSemanticReport *report,
                                      TfDiagnosticBag *bag);

/* Writes the aligned UTF-8 "Semantic Symbol Table.txt" before/after view. */
TfStatus tf_semantic_report_write_text(FILE *stream,
                                       const TfSemanticReport *report);

/* Writes schema v1 "ternfold-semantic-symbol-table" JSON. */
TfStatus tf_semantic_report_write_json(FILE *stream,
                                       const TfSemanticReport *report);

/* Atomically publishes "Semantic Symbol Table.txt" into output_directory. */
TfStatus tf_semantic_report_publish(const TfSemanticReport *report,
                                    const char *output_directory);

/* Writes visual semantic traversal traces: nested scope & binding tree,
 * before/after symbol enrichment diff, and machine dependency/schedule graph. */
TfStatus tf_semantic_trace_write(FILE *stream, const TfSemanticReport *report);

#endif
