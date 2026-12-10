#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#endif

#include "ternfold/semantic_report.h"
#include "ternfold/symbol_table.h"
#include "../src/repl_resolve.h"
#include "../src/typed_signatures.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <process.h>
#define MKDIR(p) _mkdir(p)
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0700)
#endif

static size_t checks = 0;
static char work_dir[256];

static void check(bool ok, const char *expr, int line) {
    ++checks;
    if (!ok) {
        (void)fprintf(stderr, "test_semantic_report.c:%d: failed: %s\n", line, expr);
        exit(1);
    }
}
#define CHECK(x) check((x), #x, __LINE__)

typedef struct {
    size_t countdown;
    bool armed;
    size_t live_allocs;
} FailAlloc;

static void *fail_alloc(void *ctx, size_t size) {
    FailAlloc *fa = ctx;
    if (fa->armed) {
        if (fa->countdown == 0) return NULL;
        --fa->countdown;
    }
    ++fa->live_allocs;
    return malloc(size);
}

static void fail_free(void *ctx, void *ptr) {
    FailAlloc *fa = ctx;
    if (ptr == NULL) return;
    CHECK(fa->live_allocs > 0);
    --fa->live_allocs;
    free(ptr);
}

static void setup_dir(void) {
#ifdef _WIN32
    unsigned long pid = (unsigned long)_getpid();
#else
    unsigned long pid = (unsigned long)getpid();
#endif
    CHECK(MKDIR("build") == 0 || errno == EEXIST);
    for (unsigned i = 0; i < 256u; ++i) {
        CHECK(snprintf(work_dir, sizeof work_dir, "build/sem-test-%lu-%u", pid, i) > 0);
        if (MKDIR(work_dir) == 0) return;
        CHECK(errno == EEXIST);
    }
    CHECK(false);
}

static char *read_stream_all(FILE *f) {
    long len;
    char *buf;
    CHECK(fflush(f) == 0);
    CHECK(fseek(f, 0, SEEK_END) == 0);
    len = ftell(f);
    CHECK(len >= 0 && (size_t)len < (size_t)4194304);
    buf = malloc((size_t)len + 1);
    CHECK(buf != NULL);
    CHECK(fseek(f, 0, SEEK_SET) == 0);
    CHECK(fread(buf, 1, (size_t)len, f) == (size_t)len);
    buf[len] = '\0';
    return buf;
}

static char *read_file_all(const char *path) {
    FILE *f = fopen(path, "rb");
    char *buf;
    CHECK(f != NULL);
    buf = read_stream_all(f);
    CHECK(fclose(f) == 0);
    return buf;
}

static int run_cli(const char *const *args, const char *out_path, const char *err_path) {
#ifdef _WIN32
    char cmd[8192];
    size_t at = 0;
    STARTUPINFOA si = {0};
    PROCESS_INFORMATION pi = {0};
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE hout, herr;
    DWORD exit_code = 255;

    for (size_t i = 0; args[i] != NULL; ++i) {
        if (i != 0) cmd[at++] = ' ';
        cmd[at++] = '"';
        for (const char *p = args[i]; *p != '\0'; ++p) {
            if (*p == '"') cmd[at++] = '\\';
            cmd[at++] = *p;
            CHECK(at + 8 < sizeof cmd);
        }
        cmd[at++] = '"';
    }
    cmd[at] = '\0';

    hout = CreateFileA(out_path, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    herr = CreateFileA(err_path, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(hout != INVALID_HANDLE_VALUE && herr != INVALID_HANDLE_VALUE);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = hout;
    si.hStdError = herr;
    CHECK(CreateProcessA(args[0], cmd, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi) != 0);
    CHECK(CloseHandle(hout) != 0 && CloseHandle(herr) != 0);
    CHECK(WaitForSingleObject(pi.hProcess, 30000) == WAIT_OBJECT_0);
    CHECK(GetExitCodeProcess(pi.hProcess, &exit_code) != 0);
    CHECK(CloseHandle(pi.hProcess) != 0 && CloseHandle(pi.hThread) != 0);
    return (int)exit_code;
#else
    int out_fd = open(out_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    int err_fd = open(err_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    pid_t pid;
    int status = 0;
    CHECK(out_fd >= 0 && err_fd >= 0);
    CHECK(fflush(NULL) == 0);
    pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) {
        if (dup2(out_fd, STDOUT_FILENO) < 0 || dup2(err_fd, STDERR_FILENO) < 0) _exit(126);
        close(out_fd);
        close(err_fd);
        execv(args[0], (char *const *)args);
        _exit(127);
    }
    close(out_fd);
    close(err_fd);
    while (waitpid(pid, &status, 0) < 0) CHECK(errno == EINTR);
    CHECK(WIFEXITED(status));
    return WEXITSTATUS(status);
#endif
}

static void test_in_memory_unused_and_oom(void) {
    static const char src_text[] =
        "machine Counter(step_in: Int) yields Int rejects Text {\n"
        "    state val: Int = 0;\n"
        "    next val = val + step_in;\n"
        "    emit next.val;\n"
        "}\n"
        "fn helper(used_p: Int, unused_p: Int, _discard_p: Int) -> Int {\n"
        "    let kept: Int = used_p + 1;\n"
        "    let stale: Int = 42;\n"
        "    let _skip: Int = 9;\n"
        "    kept\n"
        "}\n"
        "pub fn main() -> List[Text] {\n"
        "    input unused_in: Text from stdin;\n"
        "    let res = helper(2, 3, 4);\n"
        "    [int_text(res)]\n"
        "}\n";
    TfSource src = {0};
    TfSourceManager *mgr = NULL;
    TfResolution *res = NULL;
    TfTypedSignatures *sigs = NULL;
    TfTypedProgram *typed = NULL;
    TfMachineProgram *machines = NULL;
    TfSemanticReport *report = NULL;
    TfDiagnosticBag *bag = NULL;
    TfResolveOptions opts = {".", 100};
    FILE *text_f = tmpfile(), *json_f = tmpfile(), *trace_f = tmpfile();
    char *text_out, *json_out, *trace_out;

    CHECK(text_f != NULL && json_f != NULL && trace_f != NULL);
    CHECK(tf_source_init(&src, "unit_unused.tfd", src_text, sizeof(src_text) - 1, NULL) == TF_OK);
    CHECK(tf_source_manager_create(&mgr, NULL) == TF_OK);
    CHECK(tf_resolve_virtual(&res, mgr, &src, NULL, &opts, NULL) == TF_OK);
    CHECK(!tf_diagnostic_bag_has_errors(tf_resolution_diagnostics(res)));
    CHECK(tf_signatures_build(&sigs, res, 100, NULL) == TF_OK);
    CHECK(!tf_diagnostic_bag_has_errors(tf_signatures_diagnostics(sigs)));
    CHECK(tf_check(&typed, res, sigs, 100, NULL) == TF_OK);
    CHECK(!tf_diagnostic_bag_has_errors(tf_typed_program_diagnostics(typed)));
    CHECK(tf_machine_program_build(&machines, typed, 100, NULL) == TF_OK);
    CHECK(!tf_diagnostic_bag_has_errors(tf_machine_program_diagnostics(machines)));

    CHECK(tf_semantic_report_build(&report, res, sigs, typed, machines, NULL) == TF_OK);
    CHECK(tf_semantic_report_count(report) > 0);
    /* unused_p, stale, unused_in -> 3 warnings; _discard_p and _skip are skipped. */
    CHECK(tf_semantic_report_unused_count(report) == 3);

    CHECK(tf_diagnostic_bag_create(&bag, 100, NULL) == TF_OK);
    CHECK(tf_semantic_collect_warnings(report, bag) == TF_OK);
    CHECK(!tf_diagnostic_bag_has_errors(bag));
    CHECK(tf_diagnostic_bag_count(bag) == 3);
    for (size_t i = 0; i < 3; ++i) {
        const TfDiagnosticRecord *r = tf_diagnostic_bag_get(bag, i);
        CHECK(r != NULL && strcmp(r->code, "W201") == 0 && r->severity == TF_DIAG_WARNING);
    }

    CHECK(tf_semantic_report_write_text(text_f, report) == TF_OK);
    text_out = read_stream_all(text_f);
    CHECK(strstr(text_out, "IDENTIFIER/unbound\tInt\t42\t0\tUNUSED_WARNING(W201)") != NULL);
    CHECK(strstr(text_out, "unused_warnings=3") != NULL);
    free(text_out);

    CHECK(tf_semantic_report_write_json(json_f, report) == TF_OK);
    json_out = read_stream_all(json_f);
    CHECK(strstr(json_out, "\"format\":\"ternfold-semantic-symbol-table\"") != NULL);
    CHECK(strstr(json_out, "\"unused_warning_count\":3") != NULL);
    CHECK(strstr(json_out, "\"before\":{\"token\":\"IDENTIFIER\",\"type\":\"unresolved\",\"value\":\"unbound\"}") != NULL);
    free(json_out);

    CHECK(tf_semantic_trace_write(trace_f, report) == TF_OK);
    trace_out = read_stream_all(trace_f);
    CHECK(strstr(trace_out, "=== 1. Scope & Binding Tree ===") != NULL);
    CHECK(strstr(trace_out, "=== 2. Symbol Table Enrichment (Lexical -> Semantic) ===") != NULL);
    CHECK(strstr(trace_out, "=== 3. Machine Candidate Dependency & Schedule Graph ===") != NULL);
    CHECK(strstr(trace_out, "Machine Counter (1 cells):") != NULL);
    free(trace_out);

    CHECK(fclose(text_f) == 0 && fclose(json_f) == 0 && fclose(trace_f) == 0);
    tf_diagnostic_bag_destroy(bag);
    tf_semantic_report_destroy(report);

    /* OOM allocation sweep: every failpoint cleans up with zero leaks. */
    for (size_t k = 0; k < 256; ++k) {
        FailAlloc fa = {k, true, 0};
        TfAllocator alloc = {&fa, fail_alloc, fail_free};
        TfSemanticReport *oom = NULL;
        TfStatus st = tf_semantic_report_build(&oom, res, sigs, typed, machines, &alloc);
        if (st == TF_OK) {
            CHECK(oom != NULL);
            tf_semantic_report_destroy(oom);
            CHECK(fa.live_allocs == 0);
            break;
        }
        CHECK(st == TF_HOST_ERROR && oom == NULL && fa.live_allocs == 0);
    }

    tf_machine_program_destroy(machines);
    tf_typed_program_destroy(typed);
    tf_signatures_destroy(sigs);
    tf_resolution_destroy(res);
    tf_source_manager_destroy(mgr);
    tf_source_destroy(&src);
}

static void test_cli_semantic_and_check_table(const char *exe) {
    char out_path[512], err_path[512], table_path[512], sem_json[512], temp_tfd[512];
    char *out_txt, *err_txt, *sst_txt;

    CHECK(snprintf(out_path, sizeof out_path, "%s/out.txt", work_dir) > 0);
    CHECK(snprintf(err_path, sizeof err_path, "%s/err.txt", work_dir) > 0);
    CHECK(snprintf(table_path, sizeof table_path, "%s/st.json", work_dir) > 0);
    CHECK(snprintf(sem_json, sizeof sem_json, "%s/sem.json", work_dir) > 0);
    CHECK(snprintf(temp_tfd, sizeof temp_tfd, "%s/live_sem.tfd", work_dir) > 0);

    /* 1. Valid multi-module complete.tfd -> 0 errors, 0 warnings */
    {
        const char *args[] = {exe, "semantic", "examples/semantic/complete.tfd",
                              "--semantic-table", work_dir, "--semantic-json", sem_json,
                              "--trace-semantic", NULL};
        CHECK(run_cli(args, out_path, err_path) == 0);
        out_txt = read_file_all(out_path);
        err_txt = read_file_all(err_path);
        CHECK(strstr(out_txt, "Edge: next.base -> adjusted") != NULL);
        CHECK(strstr(out_txt, "ASCII Ready Schedule: base -> adjusted") != NULL);
        CHECK(strcmp(err_txt, "") == 0);
        free(out_txt);
        free(err_txt);
    }

    /* 2. Warning-only file exits 0 and emits warning[W201] */
    {
        const char *args[] = {exe, "semantic", "examples/semantic/unused-warning.tfd",
                              "--semantic-table", work_dir, NULL};
        CHECK(run_cli(args, out_path, err_path) == 0);
        err_txt = read_file_all(err_path);
        {
            int wcount = 0;
            const char *p = err_txt;
            while ((p = strstr(p, "warning[W201]")) != NULL) {
                ++wcount;
                p += 13;
            }
            CHECK(wcount == 3);
        }
        CHECK(strstr(err_txt, "unused_param") != NULL);
        CHECK(strstr(err_txt, "unused_local") != NULL);
        CHECK(strstr(err_txt, "unused_input") != NULL);
        CHECK(strstr(err_txt, ":1:48..") == NULL);
        CHECK(strstr(err_txt, "_ignored_local") == NULL);
        free(err_txt);

        char sst_path[512];
        CHECK(snprintf(sst_path, sizeof sst_path, "%s/Semantic Symbol Table.txt", work_dir) > 0);
        sst_txt = read_file_all(sst_path);
        CHECK(strstr(sst_txt, "UNUSED_WARNING(W201)") != NULL);
        CHECK(strstr(sst_txt, "_ignored_param\tPARAMETER") != NULL);
        CHECK(strstr(sst_txt, "_ignored_local\tLOCAL") != NULL);
        free(sst_txt);
    }

    /* 3. Decoupled check-table non-bypass: delete .tfd after tokens export */
    {
        FILE *f = fopen(temp_tfd, "wb");
        static const char prog[] =
            "fn dbl(n: Int) -> Int { n * 2 }\n"
            "pub fn main() -> List[Text] {\n"
            "    let x: Int = 5;\n"
            "    [int_text(dbl(x))]\n"
            "}\n";
        CHECK(f != NULL);
        CHECK(fwrite(prog, 1, sizeof(prog) - 1, f) == sizeof(prog) - 1);
        CHECK(fclose(f) == 0);

        const char *tok_args[] = {exe, "tokens", temp_tfd, "--parser-input", table_path, NULL};
        CHECK(run_cli(tok_args, out_path, err_path) == 0);
        CHECK(remove(temp_tfd) == 0);

        const char *ct_args[] = {exe, "check-table", table_path, "--trace-tokens",
                                 "--semantic-table", work_dir, "--semantic-json", sem_json, NULL};
        CHECK(run_cli(ct_args, out_path, err_path) == 0);
        err_txt = read_file_all(err_path);
        CHECK(strstr(err_txt, "[symbol-table #0]") != NULL);
        free(err_txt);
    }

    /* 4. Every negative semantic fixture returns exit 1 with expected diagnostic code */
    static const struct {
        const char *path;
        const char *code;
    } negatives[] = {
        {"examples/semantic/invalid-input-type.tfd", "E302"},
        {"examples/semantic/invalid-input-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-output-type.tfd", "E302"},
        {"examples/semantic/invalid-output-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-assignment-type.tfd", "E302"},
        {"examples/semantic/invalid-assignment-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-condition-type.tfd", "E302"},
        {"examples/semantic/invalid-condition-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-iterative-type.tfd", "E302"},
        {"examples/semantic/invalid-iterative-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-declaration-type.tfd", "E302"},
        {"examples/semantic/invalid-declaration-undeclared.tfd", "E203"},
        {"examples/semantic/invalid-declaration-double.tfd", "E202"},
        {"examples/semantic/invalid-additional.tfd", "E310"},
        {"examples/semantic/invalid-cycle.tfd", "E404"},
        {"examples/semantic/invalid-recovery.tfd", "E302"}
    };
    for (size_t i = 0; i < sizeof(negatives) / sizeof(negatives[0]); ++i) {
        const char *args[] = {exe, "semantic", negatives[i].path, "--diagnostics-json", NULL};
        CHECK(run_cli(args, out_path, err_path) == 1);
        err_txt = read_file_all(err_path);
        CHECK(strstr(err_txt, negatives[i].code) != NULL);
        free(err_txt);
    }

    /* 5. Corrupt table rejected with exit 2 */
    {
        FILE *f = fopen(table_path, "wb");
        CHECK(f != NULL);
        CHECK(fputs("{\"format\":\"wrong\"}", f) != EOF);
        CHECK(fclose(f) == 0);
        const char *bad_args[] = {exe, "check-table", table_path, NULL};
        CHECK(run_cli(bad_args, out_path, err_path) == 2);
    }
}

int main(int argc, char **argv) {
    CHECK(argc >= 1);
    setup_dir();
    test_in_memory_unused_and_oom();
    if (argc >= 2 && argv[1][0] != '\0') {
        test_cli_semantic_and_check_table(argv[1]);
    }
    printf("semantic_report: %zu checks passed\n", checks);
    return 0;
}
