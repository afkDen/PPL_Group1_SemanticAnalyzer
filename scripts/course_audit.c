/* Checks Semantic Analyzer coursework manifest and semantic fixture presence. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { char *data; size_t length; } Bytes;
static const char *context = "semantic coursework mapping";
#define CHECK(ok) do { if (!(ok)) { \
    fprintf(stderr, "course audit: %s:%d: %s\n", context, __LINE__, #ok); \
    exit(EXIT_FAILURE); \
} } while (0)
#include "../tests/fixture_json.h"

static void require_file(const char *path) {
    FILE *f = fopen(path, "rb");
    context = path;
    CHECK(f != NULL);
    CHECK(fclose(f) == 0);
}

static Bytes read_document(const char *path, Json *json, size_t schema) {
    context = path;
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    Bytes bytes = {malloc(JSON_BYTES + 1u), 0};
    CHECK(bytes.data != NULL);
    bytes.length = fread(bytes.data, 1, JSON_BYTES + 1u, file);
    CHECK(bytes.length <= JSON_BYTES && feof(file) && !ferror(file));
    CHECK(fclose(file) == 0);
    json->t = calloc(JSON_TOKENS, sizeof *json->t);
    CHECK(json->t != NULL && jparse(json, bytes.data, bytes.length));
    CHECK(json->t[0].type == '{');
    if (schema) CHECK(jnumber(json, jfield(json, 0, "schema")) == schema);
    return bytes;
}

int main(void) {
    static const char *const semantic_fixtures[] = {
        "examples/semantic/complete.tfd",
        "examples/semantic/models/metrics.tfd",
        "examples/semantic/unused-warning.tfd",
        "examples/semantic/invalid-input-type.tfd",
        "examples/semantic/invalid-input-undeclared.tfd",
        "examples/semantic/invalid-output-type.tfd",
        "examples/semantic/invalid-output-undeclared.tfd",
        "examples/semantic/invalid-assignment-type.tfd",
        "examples/semantic/invalid-assignment-undeclared.tfd",
        "examples/semantic/invalid-condition-type.tfd",
        "examples/semantic/invalid-condition-undeclared.tfd",
        "examples/semantic/invalid-iterative-type.tfd",
        "examples/semantic/invalid-iterative-undeclared.tfd",
        "examples/semantic/invalid-declaration-type.tfd",
        "examples/semantic/invalid-declaration-undeclared.tfd",
        "examples/semantic/invalid-declaration-double.tfd",
        "examples/semantic/invalid-additional.tfd",
        "examples/semantic/invalid-cycle.tfd",
        "examples/semantic/invalid-recovery.tfd",
        "examples/semantic/README.md"
    };
    static const char *const required_sources[] = {
        "include/ternfold/symbol_table.h",
        "include/ternfold/semantic_report.h",
        "include/ternfold/visual_trace.h",
        "src/symbol_table.c",
        "src/semantic_report.c",
        "src/visual_trace.c",
        "src/resolve.c",
        "src/check.c",
        "src/typed_signatures.c",
        "src/pattern_coverage.c",
        "src/machine_plan.c",
        "src/compiler_main.c",
        "scripts/run-semantic-demo.ps1",
        "scripts/run-semantic-demo.sh",
        "RUBRIC.md",
        "PROFESSOR_DEMO_GUIDE.md",
        "SOURCE_PROVENANCE.md",
        "START_HERE.md",
        "VERIFICATION.md",
        "CODE_WALKTHROUGH.md",
        "COMMANDS.md",
        "CUSTOM_DEMOS.md",
        "VISUAL_TRAVERSALS.md",
        "docs/semantic-analyzer/SEMANTIC_RULES.md",
        "docs/semantic-analyzer/SYMBOL_TABLE_CHANGES.md",
        "docs/semantic-analyzer/ERROR_RECOVERY.md",
        "docs/semantic-analyzer/INVALID_CASES.md"
    };
    Json manifest = {0};
    Bytes manifest_bytes = read_document("examples/manifest.json", &manifest, 1);
    const size_t cases = jfield(&manifest, 0, "cases");
    CHECK(cases < manifest.count && manifest.t[cases].type == '[');
    for (size_t i = 0; i < sizeof(semantic_fixtures) / sizeof(semantic_fixtures[0]); ++i) {
        require_file(semantic_fixtures[i]);
    }
    for (size_t i = 0; i < sizeof(required_sources) / sizeof(required_sources[0]); ++i) {
        require_file(required_sources[i]);
    }
    free(manifest.t);
    free(manifest_bytes.data);
    printf("Semantic coursework audit: %zu fixtures, %zu core files verified\n",
           sizeof(semantic_fixtures) / sizeof(semantic_fixtures[0]),
           sizeof(required_sources) / sizeof(required_sources[0]));
    return EXIT_SUCCESS;
}
