/* editor_data_run: measure_and_sync and the hidden child processes it runs (editor_data.py's _run_streaming, _tool_argv and
 * measure_and_sync; see editor_data.h). measure_and_sync_gated is the same pipeline with a gate just before the copy
 * into the game folder, which the Python does not have (the move editor skips that copy once it has closed), and
 * with the move editor's Cancel (a cancel file, which measure_movelists also watches). Both measure the whole character
 * (measure_movelists --chars XX) or the moves they are given (--moves XX:id,...). measure_try runs measure_movelists alone
 * on the moves, into a folder of its own (--no-gen --out-dir), for the move editor's Try This Move. */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "editor_data.h"

#include <inttypes.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>

#include "editor_data_priv.h"
#include "proc.h"
#include "span.h"

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

/* ---- _tool_argv ---- */

static EdToolArgvFn tool_fn = editor_data_tool_argv;
static void *tool_ctx;

bool editor_data_tool_argv(void *ctx, const char *root, const char *name, StrList *argv)
{
    (void)ctx;
    char *exe = fmt("%s\\tools\\c\\build\\%s.exe", root, name);
    bool found = util_file_exists(exe);
    if (found) strlist_push(argv, exe);
    free(exe);
    return found;
}

void editor_data_set_tool_argv(EdToolArgvFn fn, void *ctx)
{
    tool_fn = fn ? fn : editor_data_tool_argv;
    tool_ctx = fn ? ctx : NULL;
}

/* ---- _run_streaming ---- */

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = util_xmalloc((size_t)(n > 0 ? n : 1) * sizeof *w);
    if (n <= 0 || !MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n)) w[0] = 0;
    return w;
}

/* The environment of the child: this process's, with the three variables the Python sets. */
static wchar_t *child_env(void)
{
    StrList env = proc_env_current();
    proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0"); /* the measurer starts the game minimized, never activated */
    proc_env_set(&env, "PYTHONUNBUFFERED", "1");
    proc_env_set(&env, "PYTHONIOENCODING", "utf-8");
    size_t total = 1, used = 0;
    wchar_t **parts = util_xcalloc(env.n ? env.n : 1, sizeof *parts);
    for (size_t i = 0; i < env.n; i++) {
        parts[i] = wide(env.v[i]);
        total += wcslen(parts[i]) + 1;
    }
    wchar_t *block = util_xmalloc((total + 1) * sizeof *block);
    for (size_t i = 0; i < env.n; i++) {
        size_t len = wcslen(parts[i]);
        memcpy(block + used, parts[i], (len + 1) * sizeof *block);
        used += len + 1;
        free(parts[i]);
    }
    block[used++] = 0;
    if (used == 1) block[used++] = 0;
    free(parts);
    strlist_free(&env);
    return block;
}

/* No watchdog or reader thread borrows a caller's stack. The pipe is polled
 * and drained in bounded chunks; the deadline covers every descendant, even
 * those that close stdout before exiting. */
typedef struct StreamCatch {
    jmp_buf jump;
    StrBuf pending;
    char message[512];
    struct StreamCatch *previous;
    void (*old_hook)(const char *);
} StreamCatch;

static _Thread_local StreamCatch *stream_catch;

static void stream_die(const char *msg)
{
    snprintf(stream_catch->message, sizeof stream_catch->message, "%s", msg);
    longjmp(stream_catch->jump, 1);
}

static bool job_idle(HANDLE job, bool *idle)
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
    if (!QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &info, sizeof info, NULL))
        return false;
    *idle = info.ActiveProcesses == 0;
    return true;
}

static bool stop_job(HANDLE job)
{
    bool idle;
    if (!job_idle(job, &idle)) return false;
    if (!idle && !TerminateJobObject(job, 1)) return false;
    do {
        if (!job_idle(job, &idle)) return false;
        if (!idle) Sleep(5);
    } while (!idle);
    return true;
}

/* raw.decode("utf-8", "replace").rstrip("\r\n") of one line. proc_text also turns a lone \r into \n, so the line is decoded
 * between its \r bytes (an ASCII byte ends every ill-formed sequence anyway, so the pieces decode as the whole does). */
static void emit(const char *raw, size_t len, EdLineFn on_line, void *ctx, StrList *lines)
{
    while (len && (raw[len - 1] == '\r' || raw[len - 1] == '\n')) len--;
    StrBuf out;
    sb_init(&out);
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i < len && raw[i] != '\r') continue;
        size_t n = 0;
        char *t = proc_text(raw + start, i - start, &n);
        sb_putn(&out, t, n);
        free(t);
        if (i < len) sb_putc(&out, '\r');
        start = i + 1;
    }
    strlist_push(lines, out.s);
    sb_free(&out);
    if (on_line) on_line(ctx, lines->v[lines->n - 1]);
}

bool editor_data_run_streaming(const StrList *cmd, const char *cwd, EdLineFn on_line, void *ctx, unsigned long timeout_ms,
                               int *code, StrList *lines, char **err)
{
    if (err) *err = NULL;
    *code = -1;
    char *cl = proc_cmdline((const char *const *)cmd->v, cmd->n);
    wchar_t *clw = wide(cl), *cwdw = cwd ? wide(cwd) : NULL, *envw = child_env();
    free(cl);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE rd = NULL, wr = NULL, job = NULL;
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof pi);
    StreamCatch *c = calloc(1, sizeof *c);
    if (!c) {
        free(clw); free(cwdw); free(envw);
        if (err) *err = util_xstrdup("Cannot allocate streaming state");
        return false;
    }
    const char *failed_call = NULL; /* a start-up failure: released below, then the die */
    DWORD failed_err = 0;
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
    if (!CreatePipe(&rd, &wr, &sa, 0)) {
        failed_call = "CreatePipe";
        failed_err = GetLastError();
        rd = wr = NULL;
        goto start_failed;
    }
    if (nul == INVALID_HANDLE_VALUE || !SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0)) {
        failed_call = "prepare standard handles";
        failed_err = GetLastError();
        goto start_failed;
    }
    STARTUPINFOEXW si;
    memset(&si, 0, sizeof si);
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.StartupInfo.wShowWindow = 7; /* SW_SHOWMINNOACTIVE */
    si.StartupInfo.hStdInput = nul;
    si.StartupInfo.hStdOutput = wr;
    si.StartupInfo.hStdError = wr;
    /* Attach at creation, not after it. The kernel kills the whole tree if
     * the editor dies, and only these two standard handles are inherited. */
    job = CreateJobObjectW(NULL, NULL);
    if (!job) {
        failed_call = "CreateJobObject";
        failed_err = GetLastError();
        goto start_failed;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit = {0};
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(NULL, 2, 0, &bytes);
    si.lpAttributeList = bytes ? malloc(bytes) : NULL;
    BOOL initialized = si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 2, 0, &bytes);
    HANDLE inherit[] = {nul, wr};
    BOOL started = initialized && SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof limit) &&
                   UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &job, sizeof job, NULL, NULL) &&
                   UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof inherit, NULL, NULL) &&
                   CreateProcessW(NULL, clw, NULL, NULL, TRUE,
                                  CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | EXTENDED_STARTUPINFO_PRESENT,
                                  envw, cwdw, &si.StartupInfo, &pi);
    DWORD winerr = started ? 0 : GetLastError();
    if (initialized) DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    if (!started) memset(&pi, 0, sizeof pi);
    CloseHandle(wr);
    wr = NULL;
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    nul = INVALID_HANDLE_VALUE;
    free(clw);
    free(cwdw);
    free(envw);
    clw = cwdw = envw = NULL;
    if (!started) {
        CloseHandle(rd);
        CloseHandle(job);
        free(c);
        if (err) *err = fmt("cannot start %s: [WinError %lu]", cmd->n ? cmd->v[0] : "", (unsigned long)winerr);
        return false;
    }
    CloseHandle(pi.hThread);
    c->old_hook = util_die_hook;
    c->previous = stream_catch;
    stream_catch = c;
    util_die_hook = stream_die;
    bool failed = false;
    volatile bool timed_out = false;
    if (setjmp(c->jump)) {
        failed = true;
    } else {
        sb_init(&c->pending);
        ULONGLONG start = GetTickCount64();
        bool eof = false;
        for (;;) {
            bool idle;
            if (!job_idle(job, &idle)) util_die("Cannot query measurement process tree");
            if (!idle && timeout_ms && timeout_ms != PROC_INFINITE && GetTickCount64() - start >= timeout_ms) {
                timed_out = true;
                if (!stop_job(job)) util_die("Cannot terminate measurement process tree");
                idle = true;
            }
            DWORD available = 0;
            if (!eof && !PeekNamedPipe(rd, NULL, 0, NULL, &available, NULL)) {
                if (GetLastError() != ERROR_BROKEN_PIPE) util_die("Cannot inspect measurement output");
                eof = true;
            }
            if (!available) {
                if (idle) break;
                Sleep(5);
                continue;
            }
            char buf[4096];
            DWORD got;
            if (!ReadFile(rd, buf, available < sizeof buf ? available : sizeof buf, &got, NULL))
                util_die("Cannot read measurement output");
            for (DWORD i = 0; i < got; i++) {
                sb_putc(&c->pending, buf[i]);
                if (buf[i] == '\n') {
                    emit(c->pending.s, c->pending.len, on_line, ctx, lines);
                    sb_clear(&c->pending);
                }
            }
        }
        if (c->pending.len) emit(c->pending.s, c->pending.len, on_line, ctx, lines);
    }
    util_die_hook = c->old_hook;
    stream_catch = c->previous;
    /* Even a failing progress callback cannot escape while a writer is alive. */
    bool stopped = stop_job(job);
    sb_free(&c->pending);
    CloseHandle(rd);
    CloseHandle(job);
    DWORD exit_code = 0;
    bool exited = WaitForSingleObject(pi.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                  GetExitCodeProcess(pi.hProcess, &exit_code);
    CloseHandle(pi.hProcess);
    if (failed || !stopped || !exited) {
        if (err) *err = util_xstrdup(failed ? c->message : "Cannot confirm measurement process tree exited");
        free(c);
        return false;
    }
    free(c);
    *code = timed_out ? -1 : (int)exit_code;
    return true;

start_failed:
    /* the child is still suspended: end it, release every handle and buffer, then report */
    if (pi.hProcess) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hProcess);
    }
    if (pi.hThread) CloseHandle(pi.hThread);
    if (job) CloseHandle(job);
    if (rd) CloseHandle(rd);
    if (wr) CloseHandle(wr);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    free(clw);
    free(cwdw);
    free(envw);
    free(c);
    util_die("editor_data: %s failed (%lu)", failed_call, (unsigned long)failed_err);
    return false;
}

/* ---- measure_and_sync ---- */

/* f"{what} failed (exit code {rc}): {lines[-1] if lines else ''}".rstrip(": ") */
static char *failed(const char *what, int rc, const StrList *lines)
{
    char *text = fmt("%s failed (exit code %d): %s", what, rc, lines->n ? lines->v[lines->n - 1] : "");
    char *out = util_py_rstrip_chars(text, ": ");
    free(text);
    return out;
}

bool editor_data_measure_and_sync(const char *repo_root, int64_t char_id, const StrList *moves, EdLineFn on_line,
                                  void *ctx, unsigned long timeout_ms, char **msg)
{
    return editor_data_measure_and_sync_gated(repo_root, char_id, moves, on_line, ctx, timeout_ms, NULL, NULL, NULL, NULL,
                                              msg);
}

bool editor_data_measure_and_sync_gated(const char *repo_root, int64_t char_id, const StrList *moves, EdLineFn on_line,
                                        void *ctx, unsigned long timeout_ms, EdBeforeSyncFn before_sync, void *sync_ctx,
                                        const char *cancel_file, bool *cancelled, char **msg)
{
    if (cancelled) *cancelled = false;
    char *root = editor_data_full_path(repo_root);
    StrList gen = {0}, measure = {0}, lines = {0};
    bool ok = false;
    char *out = NULL;
    bool has_gen = tool_fn(tool_ctx, root, "gen_movelists", &gen);
    bool has_measure = tool_fn(tool_ctx, root, "measure_movelists", &measure);
    if (!has_gen || !has_measure) {
        out = fmt("%s\\tools\\c\\build\\%s.exe is missing: build tools/c (cmake --build tools/c/build)", root,
                  !has_gen ? "gen_movelists" : "measure_movelists");
        goto done;
    }
    strlist_push(&gen, "--repo-root");
    strlist_push(&gen, root);
    strlist_push(&gen, "--out-root");
    strlist_push(&gen, root);
    char chars[24];
    snprintf(chars, sizeof chars, "%02" PRIx64, char_id);
    strlist_push(&gen, "--changed"); /* rebuild the characters whose inputs changed, and this one */
    strlist_push(&gen, "--chars");
    strlist_push(&gen, chars);
    int rc;
    char *err = NULL;
    span_begin("measure.gen_before");
    bool gen_ran = editor_data_run_streaming(&gen, root, on_line, ctx, timeout_ms, &rc, &lines, &err);
    span_end();
    if (!gen_ran) {
        out = err;
        goto done;
    }
    if (rc != 0) {
        out = failed("gen_movelists.exe", rc, &lines);
        goto done;
    }
    strlist_free(&lines);
    if (cancel_file && util_file_exists(cancel_file)) { /* Cancel during gen_movelists: no measurement */
        out = util_xstrdup("cancelled");
        if (cancelled) *cancelled = true;
        goto done;
    }
    if (moves && moves->n) { /* the moves asked: --moves XX:id,XX:id */
        StrBuf keys;
        sb_init(&keys);
        for (size_t i = 0; i < moves->n; i++) sb_printf(&keys, "%s%s:%s", i ? "," : "", chars, moves->v[i]);
        strlist_push(&measure, "--moves");
        strlist_push(&measure, keys.s);
        sb_free(&keys);
    } else {
        strlist_push(&measure, "--chars");
        strlist_push(&measure, chars);
    }
    strlist_push(&measure, "--repo-root");
    strlist_push(&measure, root);
    if (cancel_file) {
        strlist_push(&measure, "--cancel-file");
        strlist_push(&measure, cancel_file);
    }
    if (!editor_data_run_streaming(&measure, root, on_line, ctx, timeout_ms, &rc, &lines, &err)) {
        out = err;
        goto done;
    }
    if (cancel_file && rc == 3 && lines.n && !strcmp(lines.v[lines.n - 1], "CANCELLED")) {
        /* measure_movelists stopped and wrote nothing (exit code 3 alone could be a regeneration's) */
        out = util_xstrdup("cancelled");
        if (cancelled) *cancelled = true;
        goto done;
    }
    const char *summary = "";
    for (size_t i = lines.n; i-- > 0;) {
        if (util_startswith(lines.v[i], "measured ")) {
            summary = lines.v[i];
            break;
        }
    }
    StrList problems = {0};
    for (size_t i = 0; i < lines.n; i++)
        if (util_startswith(lines.v[i], "PROBLEM ")) strlist_push(&problems, lines.v[i] + strlen("PROBLEM "));
    if (rc != 0 && rc != 1) { /* 1: some jobs had no result; the rest was merged and the pages were generated */
        out = failed("measure_movelists.exe", rc, &lines);
        strlist_free(&problems);
        goto done;
    }
    char name[32];
    snprintf(name, sizeof name, "char_%02" PRIx64 ".ml", char_id);
    char *src = fmt("%s\\ports\\port\\dist\\movelists\\%s", root, name);
    if (!util_file_exists(src)) {
        out = fmt("%s was not generated", src);
        free(src);
        strlist_free(&problems);
        goto done;
    }
    if (before_sync && !before_sync(sync_ctx)) { /* cancelled: no copy, no cache drop, no message */
        free(src);
        strlist_free(&problems);
        goto done;
    }
    char *dst_dir = editor_data_dist_movelist_dir(root);
    char *dst = fmt("%s\\%s", dst_dir, name);
    if (!util_mkdirs(dst_dir)) {
        out = fmt("OSError: cannot create %s", dst_dir);
    } else if (!CopyFileA(src, dst, FALSE)) {
        out = fmt("OSError: cannot copy %s to %s: [WinError %lu]", src, dst, (unsigned long)GetLastError());
    }
    if (out) { /* the Python's shutil.copyfile raises there */
        free(dst);
        free(dst_dir);
        free(src);
        strlist_free(&problems);
        goto done;
    }
    editor_data_drop_measured(root);
    char *joined = fmt("%s; %s copied to %s", summary, name, dst_dir);
    out = util_py_lstrip_chars(joined, "; ");
    free(joined);
    ok = true;
    if (problems.n) {
        char *list = strlist_join(&problems, "; ");
        char *both = fmt("%s; %s", out, list);
        free(list);
        free(out);
        out = both;
        ok = false;
    }
    strlist_free(&problems);
    free(dst);
    free(dst_dir);
    free(src);
done:
    strlist_free(&gen);
    strlist_free(&measure);
    strlist_free(&lines);
    free(root);
    if (msg) *msg = out;
    else free(out);
    return ok;
}

/* ---- measure_try ---- */

bool editor_data_measure_try(const char *repo_root, int64_t char_id, const StrList *moves, const char *out_dir,
                             const char *p2, EdLineFn on_line, void *ctx, unsigned long timeout_ms,
                             const char *cancel_file, bool *cancelled, char **msg)
{
    if (cancelled) *cancelled = false;
    char *root = editor_data_full_path(repo_root);
    StrList measure = {0}, lines = {0};
    bool ok = false;
    char *out = NULL;
    if (!tool_fn(tool_ctx, root, "measure_movelists", &measure)) {
        out = fmt("%s\\tools\\c\\build\\measure_movelists.exe is missing: build tools/c (cmake --build tools/c/build)",
                  root);
        goto done;
    }
    char chars[24];
    snprintf(chars, sizeof chars, "%02" PRIx64, char_id);
    StrBuf keys;
    sb_init(&keys);
    for (size_t i = 0; moves && i < moves->n; i++) sb_printf(&keys, "%s%s:%s", i ? "," : "", chars, moves->v[i]);
    strlist_push(&measure, "--moves");
    strlist_push(&measure, keys.s ? keys.s : "");
    sb_free(&keys);
    strlist_push(&measure, "--no-gen");
    strlist_push(&measure, "--out-dir");
    strlist_push(&measure, out_dir);
    if (p2 && *p2) {
        strlist_push(&measure, "--p2");
        strlist_push(&measure, p2);
    }
    strlist_push(&measure, "--repo-root");
    strlist_push(&measure, root);
    if (cancel_file) {
        strlist_push(&measure, "--cancel-file");
        strlist_push(&measure, cancel_file);
    }
    int rc;
    char *err = NULL;
    if (!editor_data_run_streaming(&measure, root, on_line, ctx, timeout_ms, &rc, &lines, &err)) {
        out = err;
        goto done;
    }
    if (cancel_file && rc == 3 && lines.n && !strcmp(lines.v[lines.n - 1], "CANCELLED")) {
        out = util_xstrdup("cancelled");
        if (cancelled) *cancelled = true;
        goto done;
    }
    if (rc != 0 && rc != 1) { /* 1: some jobs had no result; the others are in out_dir */
        out = failed("measure_movelists.exe", rc, &lines);
        goto done;
    }
    const char *summary = "measured";
    for (size_t i = lines.n; i-- > 0;) {
        if (util_startswith(lines.v[i], "measured ")) {
            summary = lines.v[i];
            break;
        }
    }
    out = util_xstrdup(summary);
    ok = true;
done:
    strlist_free(&measure);
    strlist_free(&lines);
    free(root);
    if (msg) *msg = out;
    else free(out);
    return ok;
}
