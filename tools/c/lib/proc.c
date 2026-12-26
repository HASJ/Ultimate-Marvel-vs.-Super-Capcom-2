/* proc: a hidden child process with captured output. See proc.h. */
/* Windows 10 process-creation job-list attribute; older hosts fail closed. */
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include "proc.h"

#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <winternl.h>

static char *fmt_msg(const char *fmt, ...) UTIL_PRINTF(1, 2);

static char *fmt_msg(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return sb.s; /* the buffer itself: sb_take would allocate a new empty one */
}

/* A NUL-terminated multibyte string to a malloc'ed wide string. */
static wchar_t *wide_code_page(const char *s, UINT code_page)
{
    int n = MultiByteToWideChar(code_page, 0, s, -1, NULL, 0);
    wchar_t *w;
    if (n <= 0) return util_xcalloc(1, sizeof(wchar_t));
    w = util_xmalloc((size_t)n * sizeof *w);
    MultiByteToWideChar(code_page, 0, s, -1, w, n);
    return w;
}

static wchar_t *wide(const char *s)
{
    return wide_code_page(s, CP_UTF8);
}

static char *narrow(const wchar_t *w, size_t len)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, (int)len, NULL, 0, NULL, NULL);
    char *s = util_xmalloc((size_t)(n > 0 ? n : 0) + 1);
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w, (int)len, s, n, NULL, NULL);
    s[n > 0 ? n : 0] = '\0';
    return s;
}

char *proc_utf8_from_ansi(const char *s)
{
    wchar_t *w = wide_code_page(s, CP_ACP);
    char *utf8 = narrow(w, wcslen(w));
    free(w);
    return utf8;
}

char *proc_cmdline(const char *const *argv, size_t argc)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < argc; i++) {
        const char *a = argv[i];
        size_t bs = 0;
        bool needquote = a[0] == '\0' || strchr(a, ' ') != NULL || strchr(a, '\t') != NULL;
        if (i) sb_putc(&sb, ' ');
        if (needquote) sb_putc(&sb, '"');
        for (const char *p = a; *p; p++) {
            if (*p == '\\') {
                bs++;
            } else if (*p == '"') {
                for (size_t k = 0; k < bs * 2; k++) sb_putc(&sb, '\\');
                bs = 0;
                sb_puts(&sb, "\\\"");
            } else {
                for (size_t k = 0; k < bs; k++) sb_putc(&sb, '\\');
                bs = 0;
                sb_putc(&sb, *p);
            }
        }
        for (size_t k = 0; k < bs; k++) sb_putc(&sb, '\\');
        if (needquote) {
            for (size_t k = 0; k < bs; k++) sb_putc(&sb, '\\');
            sb_putc(&sb, '"');
        }
    }
    return sb.s; /* the buffer itself: sb_take would allocate a new empty one */
}

/* ---- the environment ---- */

StrList proc_env_current(void)
{
    StrList l = {0};
    wchar_t *env = GetEnvironmentStringsW();
    if (!env) return l;
    for (const wchar_t *p = env; *p; p += wcslen(p) + 1) {
        char *s = narrow(p, wcslen(p));
        VEC_PUSH(&l, s);
    }
    FreeEnvironmentStringsW(env);
    return l;
}

/* Whether entry is "NAME=..." for name, without ASCII case. An entry that starts with '=' (the "=C:" kind) has its
 * name after that first '='. */
static bool entry_is(const char *entry, const char *name)
{
    size_t i = 0;
    while (name[i]) {
        char a = entry[i], b = name[i];
        if (a >= 'a' && a <= 'z') a = (char)(a - 32);
        if (b >= 'a' && b <= 'z') b = (char)(b - 32);
        if (a != b || a == '\0') return false;
        i++;
    }
    return entry[i] == '=' && (i > 0 || entry[0] != '=');
}

bool proc_env_remove(StrList *env, const char *name)
{
    size_t j = 0;
    bool gone = false;
    for (size_t i = 0; i < env->n; i++) {
        if (entry_is(env->v[i], name)) {
            free(env->v[i]);
            gone = true;
        } else {
            env->v[j++] = env->v[i];
        }
    }
    env->n = j;
    return gone;
}

void proc_env_set(StrList *env, const char *name, const char *value)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s=%s", name, value);
    for (size_t i = 0; i < env->n; i++) {
        if (entry_is(env->v[i], name)) {
            free(env->v[i]);
            env->v[i] = sb.s;
            return;
        }
    }
    VEC_PUSH(env, sb.s);
}

const char *proc_env_get(const StrList *env, const char *name)
{
    for (size_t i = 0; i < env->n; i++) {
        if (entry_is(env->v[i], name)) return env->v[i] + strlen(name) + 1;
    }
    return NULL;
}

/* A Unicode environment block: the entries, each ended by a NUL, and one more NUL (two for an empty block). */
static wchar_t *env_block(const char *const *env, size_t n)
{
    size_t total = 0, at = 0;
    wchar_t **w = util_xcalloc(n ? n : 1, sizeof *w);
    wchar_t *block;
    for (size_t i = 0; i < n; i++) {
        w[i] = wide(env[i]);
        total += wcslen(w[i]) + 1;
    }
    block = util_xmalloc((total + 2) * sizeof *block);
    for (size_t i = 0; i < n; i++) {
        size_t k = wcslen(w[i]) + 1;
        memcpy(block + at, w[i], k * sizeof *block);
        at += k;
        free(w[i]);
    }
    free(w);
    block[at++] = L'\0';
    if (at == 1) block[at] = L'\0';
    return block;
}

/* ---- running ---- */

typedef struct {
    HANDLE h;
    StrBuf buf;
    bool eof;
    int stream;             /* 1 standard output, 2 standard error */
    const ProcOptions *opt; /* its on_output gets each chunk; NULL: none */
} PipeRead;

/* Poll each pipe in bounded chunks, with no reader thread or allocation
 * failure capable of escaping while the child is alive. */
static bool read_chunk(PipeRead *r, bool *progress)
{
    if (r->eof) return true;
    char buf[4096];
    DWORD available, got;
    if (!PeekNamedPipe(r->h, NULL, 0, NULL, &available, NULL)) {
        if (GetLastError() != ERROR_BROKEN_PIPE) return false;
        r->eof = true;
        return true;
    }
    if (!available) return true;
    if (!ReadFile(r->h, buf, available < sizeof buf ? available : sizeof buf, &got, NULL)) return false;
    if (r->buf.len > SIZE_MAX - got - 1) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return false;
    }
    size_t need = r->buf.len + got + 1;
    if (need > r->buf.cap) {
        size_t cap = r->buf.cap ? r->buf.cap : 64;
        while (cap < need) {
            if (cap > SIZE_MAX / 2) { cap = need; break; }
            cap *= 2;
        }
        char *p = realloc(r->buf.s, cap);
        if (!p) { SetLastError(ERROR_NOT_ENOUGH_MEMORY); return false; }
        r->buf.s = p;
        r->buf.cap = cap;
    }
    memcpy(r->buf.s + r->buf.len, buf, got);
    r->buf.len += got;
    r->buf.s[r->buf.len] = 0;
    if (got && r->opt && r->opt->on_output) r->opt->on_output(r->opt->output_ctx, r->stream, buf, got);
    *progress = got != 0;
    return true;
}

static void close_all(HANDLE *hs, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (hs[i] && hs[i] != INVALID_HANDLE_VALUE) CloseHandle(hs[i]);
        hs[i] = NULL;
    }
}

/* Create the process already inside a kill-on-close job, without a window
 * between CreateProcess and AssignProcessToJobObject. Fail closed on older
 * hosts or incompatible enclosing jobs instead of leaving an orphan writer. */
static BOOL create_child(wchar_t *cmd, BOOL inherit, DWORD flags, wchar_t *env, wchar_t *cwd,
                         STARTUPINFOW *si, PROCESS_INFORMATION *pi, bool contain, HANDLE *job)
{
    *job = NULL;
    if (!contain && !inherit) return CreateProcessW(NULL, cmd, NULL, NULL, FALSE, flags, env, cwd, si, pi);
    HANDLE j = contain ? CreateJobObjectW(NULL, NULL) : NULL;
    if (contain && !j) return FALSE;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit = {0};
    limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SIZE_T bytes = 0;
    DWORD count = (contain ? 1 : 0) + (inherit ? 1 : 0);
    InitializeProcThreadAttributeList(NULL, count, 0, &bytes);
    STARTUPINFOEXW ex = {0};
    ex.StartupInfo = *si;
    ex.StartupInfo.cb = sizeof ex;
    ex.lpAttributeList = bytes ? malloc(bytes) : NULL;
    BOOL initialized = ex.lpAttributeList && InitializeProcThreadAttributeList(ex.lpAttributeList, count, 0, &bytes);
    HANDLE handles[3] = {si->hStdInput, si->hStdOutput, si->hStdError};
    size_t nhandles = handles[1] == handles[2] ? 2 : 3;
    BOOL ok = initialized &&
              (!contain || (SetInformationJobObject(j, JobObjectExtendedLimitInformation, &limit, sizeof limit) &&
               UpdateProcThreadAttribute(ex.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_JOB_LIST, &j, sizeof j, NULL, NULL))) &&
              (!inherit || UpdateProcThreadAttribute(ex.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                                     handles, nhandles * sizeof *handles, NULL, NULL)) &&
              CreateProcessW(NULL, cmd, NULL, NULL, inherit, flags | EXTENDED_STARTUPINFO_PRESENT, env, cwd,
                             &ex.StartupInfo, pi);
    DWORD e = GetLastError();
    if (initialized) DeleteProcThreadAttributeList(ex.lpAttributeList);
    free(ex.lpAttributeList);
    if (ok) *job = j;
    else if (j) CloseHandle(j);
    SetLastError(e);
    return ok;
}

/* ---- processor time ---- */

#define LOOK_EVERY_MS 200
#define LOOK_COUNTS_MS 1000      /* the most idle time that one look adds */
#define LIMIT_EXIT 0x4D564332    /* the exit code of what a limit stopped: no program ends with it by itself */

/* The processor time of the job's processes, also those that have ended, in 100 ns. */
static bool job_time(HANDLE job, LONGLONG *used)
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
    if (!QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &info, sizeof info, NULL)) return false;
    *used = info.TotalUserTime.QuadPart + info.TotalKernelTime.QuadPart;
    return true;
}

/* Every process of the PC with its threads (a list of SYSTEM_PROCESS_INFORMATION), malloc'ed; NULL when it fails. */
static char *all_processes(void)
{
    typedef NTSTATUS(NTAPI * Query)(SYSTEM_INFORMATION_CLASS, PVOID, ULONG, PULONG);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    Query query = ntdll ? (Query)(void (*)(void))GetProcAddress(ntdll, "NtQuerySystemInformation") : NULL;
    for (ULONG size = 1 << 20; query && size <= 1 << 28; size *= 2) {
        char *list = malloc(size);
        ULONG got = 0;
        if (!list) return NULL;
        if (NT_SUCCESS(query(SystemProcessInformation, list, size, &got))) return list;
        free(list);
    }
    return NULL;
}

/* Whether a thread of the job runs or would run if it got a processor; also true when that cannot be told. A process that
 * one of the job started outside it counts as well: Windows starts a console's conhost.exe so, at the program's priority,
 * and on a loaded PC a program can wait seconds for it before its first line. since is when the job's first process was
 * made: an older process only names a parent whose number was used again. */
static bool wants_processor(HANDLE job, LONGLONG since)
{
    enum { MOST = 1024 }; /* processes */
    struct {
        JOBOBJECT_BASIC_PROCESS_ID_LIST list;
        ULONG_PTR more[MOST];
    } ids;
    char *all;
    bool wants = false;
    if (!QueryInformationJobObject(job, JobObjectBasicProcessIdList, &ids, sizeof ids, NULL)) return true;
    all = all_processes();
    if (!all) return true;
    for (const char *at = all;; at += ((const SYSTEM_PROCESS_INFORMATION *)at)->NextEntryOffset) {
        const SYSTEM_PROCESS_INFORMATION *p = (const SYSTEM_PROCESS_INFORMATION *)at;
        const SYSTEM_THREAD_INFORMATION *threads = (const SYSTEM_THREAD_INFORMATION *)(p + 1);
        for (DWORD i = 0; i < ids.list.NumberOfProcessIdsInList; i++) {
            ULONG_PTR id = ids.list.ProcessIdList[i];
            if (id != (ULONG_PTR)p->UniqueProcessId &&
                (id != (ULONG_PTR)p->InheritedFromUniqueProcessId || p->CreateTime.QuadPart < since))
                continue;
            for (ULONG k = 0; k < p->NumberOfThreads; k++) {
                ULONG state = threads[k].ThreadState;
                /* 4 ended, 5 waits for something, 8 waits for a gate; the others run, are ready, or are about to be */
                if (state != 4 && state != 5 && state != 8) wants = true;
            }
        }
        if (wants || !p->NextEntryOffset) break;
    }
    free(all);
    return wants;
}

typedef struct {
    ULONGLONG at;   /* the last look */
    ULONGLONG idle; /* how long the job has used nothing and wanted nothing, in ms */
    LONGLONG used;
    LONGLONG since; /* when the first process was made, as a FILETIME */
} Watch;

/* Looks at the job's processor time, unless it did a moment ago, and says which limit is reached. */
static void look(Watch *w, HANDLE job, const ProcOptions *opt, bool *cpu_over, bool *idle_over)
{
    ULONGLONG now = GetTickCount64(), gone = now - w->at;
    LONGLONG used;
    if (gone < LOOK_EVERY_MS) return;
    w->at = now;
    if (!job_time(job, &used)) return;
    /* Asked at every look and not only at the limit: a thread that waits for its share may wait for something else for a
     * moment, for example for the disk, just when it is looked at. */
    if (used != w->used || (opt->idle_limit_ms && wants_processor(job, w->since))) w->idle = 0;
    else w->idle += gone < LOOK_COUNTS_MS ? gone : LOOK_COUNTS_MS;
    w->used = used;
    *cpu_over = opt->cpu_limit_ms && (ULONGLONG)used / 10000 >= opt->cpu_limit_ms;
    *idle_over = !*cpu_over && opt->idle_limit_ms && w->idle >= opt->idle_limit_ms;
}

bool proc_run(const char *const *argv, size_t argc, const ProcOptions *opt, ProcResult *res, char **err,
              unsigned long *winerr)
{
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    /* out_r, out_w, err_r, err_w, nul */
    HANDLE h[5] = {NULL, NULL, NULL, NULL, NULL};
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    PipeRead ro = {0}, re = {0};
    HANDLE job = NULL;
    DWORD code = 0, last_err = 0;
    BOOL started;
    wchar_t *cmdw, *envw = NULL, *cwdw = NULL;
    char *cmd;
    bool timed_out = false, stopped = false, cpu_over = false, idle_over = false;
    bool limited = opt && (opt->cpu_limit_ms || opt->idle_limit_ms);

    memset(res, 0, sizeof *res);
    if (err) *err = NULL;
    if (argc == 0) {
        if (err) *err = util_xstrdup("no program to run");
        if (winerr) *winerr = ERROR_INVALID_PARAMETER;
        return false;
    }
    /* Allocate before spawning. Subsequent capture uses fallible realloc. */
    sb_init(&ro.buf);
    sb_init(&re.buf);
    cmd = proc_cmdline(argv, argc);
    cmdw = wide(cmd);
    if (opt && opt->env) envw = env_block(opt->env, opt->nenv);
    if (opt && opt->cwd) cwdw = wide(opt->cwd);
    if (!CreatePipe(&h[0], &h[1], &sa, 0) || !CreatePipe(&h[2], &h[3], &sa, 0) ||
        !SetHandleInformation(h[0], HANDLE_FLAG_INHERIT, 0) ||
        !SetHandleInformation(h[2], HANDLE_FLAG_INHERIT, 0) ||
        (h[4] = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL)) == INVALID_HANDLE_VALUE) {
        last_err = GetLastError();
        close_all(h, 5);
        free(cmd); free(cmdw); free(envw); free(cwdw);
        sb_free(&ro.buf); sb_free(&re.buf);
        if (err) *err = fmt_msg("Preparing capture handles failed (%lu)", (unsigned long)last_err);
        if (winerr) *winerr = last_err;
        return false;
    }
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    if (opt && opt->use_show_window) {
        si.dwFlags |= STARTF_USESHOWWINDOW;
        si.wShowWindow = (WORD)opt->show_window;
    }
    si.hStdInput = h[4] == INVALID_HANDLE_VALUE ? NULL : h[4];
    si.hStdOutput = h[1];
    si.hStdError = h[3];
    started = create_child(cmdw, TRUE, CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | (opt ? (DWORD)opt->priority_class : 0),
                           envw, cwdw, &si, &pi, limited || (opt && opt->kill_tree_on_close), &job);
    last_err = GetLastError(); /* before CloseHandle, which may change it */
    free(cmdw);
    free(envw);
    free(cwdw);
    CloseHandle(h[1]);
    CloseHandle(h[3]);
    h[1] = h[3] = NULL;
    close_all(&h[4], 1);
    if (!started) {
        close_all(h, 4);
        sb_free(&ro.buf); sb_free(&re.buf);
        if (err) *err = fmt_msg("CreateProcess failed (%lu) on: %s", (unsigned long)last_err, cmd);
        if (winerr) *winerr = last_err;
        free(cmd);
        return false;
    }
    free(cmd);
    ro.h = h[0];
    re.h = h[2];
    ro.stream = 1;
    re.stream = 2;
    ro.opt = re.opt = opt;
    ProcChild child = {.process = pi.hProcess, .job = job};
    ULONGLONG start = GetTickCount64();
    Watch watch = {.at = start};
    FILETIME made, ended, kernel, user;
    if (limited && GetProcessTimes(pi.hProcess, &made, &ended, &kernel, &user))
        watch.since = (LONGLONG)((ULONGLONG)made.dwHighDateTime << 32 | made.dwLowDateTime);
    LONGLONG used = 0;
    bool failed = false, ran = false;
    for (;;) {
        bool exited = proc_poll(&child);
        bool out_progress = false, err_progress = false;
        if (!read_chunk(&ro, &out_progress) || !read_chunk(&re, &err_progress)) {
            last_err = GetLastError();
            failed = true;
            break;
        }
        if (exited && (job ? !out_progress && !err_progress : ro.eof && re.eof)) break;
        if (!exited && opt && opt->should_stop && opt->should_stop(opt->stop_ctx)) {
            stopped = true;
            break;
        }
        if (opt && opt->timeout_ms && opt->timeout_ms != PROC_INFINITE &&
            (!exited || !job) && GetTickCount64() - start >= opt->timeout_ms) {
            timed_out = true;
            break;
        }
        if (limited && !exited) look(&watch, job, opt, &cpu_over, &idle_over);
        if (cpu_over || idle_over) {
            /* It may have ended since the poll above. A job whose first process has ended gets 1 s for the rest of it. */
            ran = WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0;
            if (!proc_wait(&child, ran ? 0 : 1000)) break;
            cpu_over = idle_over = false;
            continue;
        }
        if (!out_progress && !err_progress) Sleep(5);
    }
    if (failed || timed_out || stopped || cpu_over || idle_over) {
        if (cpu_over || idle_over) TerminateJobObject(job, LIMIT_EXIT);
        else proc_kill(&child);
        if (!proc_wait(&child, PROC_INFINITE)) {
            failed = true;
            last_err = GetLastError();
        }
        /* After the contained tree is dead, drain the remaining buffered data.
         * For uncontained children, an escaped writer cannot keep us waiting. */
        if (!failed) {
            bool a, b;
            do {
                a = b = false;
                if (!read_chunk(&ro, &a) || !read_chunk(&re, &b)) {
                    last_err = GetLastError();
                    failed = true;
                    break;
                }
            } while (job && (a || b));
        }
    }
    code = (DWORD)child.code;
    /* it ended by itself between the last question and the stop */
    if (ran && code != LIMIT_EXIT) cpu_over = idle_over = false;
    if (job && job_time(job, &used)) res->cpu_ms = (unsigned long long)used / 10000;
    if (job) CloseHandle(job);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    close_all(h, 4);
    if (failed) {
        sb_free(&ro.buf); sb_free(&re.buf);
        if (err) *err = fmt_msg("Process capture failed (%lu)", (unsigned long)last_err);
        if (winerr) *winerr = last_err;
        return false;
    }
    res->timed_out = timed_out;
    res->stopped = stopped;
    res->cpu_stopped = cpu_over;
    res->idle_stopped = idle_over;
    res->code = timed_out || stopped || cpu_over || idle_over ? -1 : (int)code;
    res->out_len = ro.buf.len;
    res->err_len = re.buf.len;
    res->out = ro.buf.s;
    res->err = re.buf.s;
    return true;
}

bool proc_spawn(const char *const *argv, size_t argc, const ProcSpawnOptions *opt, ProcChild *ch, char **err,
                unsigned long *winerr)
{
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE nul_in = INVALID_HANDLE_VALUE, nul_out = INVALID_HANDLE_VALUE;
    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    DWORD last_err, flags = CREATE_UNICODE_ENVIRONMENT;
    BOOL started, inherit = FALSE;
    wchar_t *cmdw, *envw = NULL, *cwdw = NULL;
    char *cmd;

    memset(ch, 0, sizeof *ch);
    if (err) *err = NULL;
    if (argc == 0) {
        if (err) *err = util_xstrdup("no program to run");
        if (winerr) *winerr = ERROR_INVALID_PARAMETER;
        return false;
    }
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (opt && opt->std_nul) {
        nul_in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
        nul_out = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
        si.dwFlags |= STARTF_USESTDHANDLES;
        si.hStdInput = nul_in == INVALID_HANDLE_VALUE ? NULL : nul_in;
        si.hStdOutput = nul_out == INVALID_HANDLE_VALUE ? NULL : nul_out;
        si.hStdError = si.hStdOutput;
        inherit = TRUE;
    }
    if (opt && opt->show_window >= 0) {
        si.dwFlags |= STARTF_USESHOWWINDOW;
        si.wShowWindow = (WORD)opt->show_window;
    }
    if (opt) flags |= (DWORD)opt->creation_flags;
    cmd = proc_cmdline(argv, argc);
    cmdw = wide(cmd);
    if (opt && opt->env) envw = env_block(opt->env, opt->nenv);
    if (opt && opt->cwd) cwdw = wide(opt->cwd);
    HANDLE job = NULL;
    started = create_child(cmdw, inherit, flags, envw, cwdw, &si, &pi, opt && opt->kill_tree_on_close, &job);
    last_err = GetLastError();
    free(cmdw);
    free(envw);
    free(cwdw);
    if (nul_in != INVALID_HANDLE_VALUE) CloseHandle(nul_in);
    if (nul_out != INVALID_HANDLE_VALUE) CloseHandle(nul_out);
    if (!started) {
        if (err) *err = fmt_msg("CreateProcess failed (%lu) on: %s", (unsigned long)last_err, cmd);
        if (winerr) *winerr = last_err;
        free(cmd);
        return false;
    }
    free(cmd);
    CloseHandle(pi.hThread);
    ch->process = pi.hProcess;
    ch->pid = pi.dwProcessId;
    ch->job = job;
    return true;
}

bool proc_wait(ProcChild *ch, unsigned long timeout_ms)
{
    DWORD code = 0;
    ULONGLONG start = GetTickCount64();
    if (ch->exited) return true;
    if (!ch->process) return false;
    if (WaitForSingleObject(ch->process, (DWORD)timeout_ms) != WAIT_OBJECT_0) return false;
    if (ch->job) {
        for (;;) {
            JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
            if (!QueryInformationJobObject(ch->job, JobObjectBasicAccountingInformation, &info, sizeof info, NULL))
                return false;
            if (!info.ActiveProcesses) break;
            if (timeout_ms != PROC_INFINITE && GetTickCount64() - start >= timeout_ms) return false;
            Sleep(5);
        }
    }
    GetExitCodeProcess(ch->process, &code);
    ch->code = (int)code;
    ch->exited = true;
    return true;
}

bool proc_poll(ProcChild *ch)
{
    return proc_wait(ch, 0);
}

void proc_kill(ProcChild *ch)
{
    if (ch->job) TerminateJobObject(ch->job, 1);
    else if (ch->process && !proc_poll(ch)) TerminateProcess(ch->process, 1);
}

void proc_close(ProcChild *ch)
{
    if (ch->process) CloseHandle(ch->process);
    ch->process = NULL;
    if (ch->job) CloseHandle(ch->job);
    ch->job = NULL;
}

void proc_result_free(ProcResult *r)
{
    free(r->out);
    free(r->err);
    r->out = r->err = NULL;
    r->out_len = r->err_len = 0;
}

/* ---- text mode ---- */

/* The length of the well-formed UTF-8 sequence at s[i], or 0 when it is ill-formed; then *bad gets the length of its
 * maximal subpart (at least 1), which CPython replaces by one U+FFFD. */
static size_t utf8_at(const unsigned char *s, size_t i, size_t len, size_t *bad)
{
    unsigned c = s[i];
    size_t need, k;
    unsigned lo = 0x80, hi = 0xbf;
    if (c < 0x80) return 1;
    if (c >= 0xc2 && c <= 0xdf) {
        need = 1;
    } else if (c >= 0xe0 && c <= 0xef) {
        need = 2;
        if (c == 0xe0) lo = 0xa0;
        if (c == 0xed) hi = 0x9f;
    } else if (c >= 0xf0 && c <= 0xf4) {
        need = 3;
        if (c == 0xf0) lo = 0x90;
        if (c == 0xf4) hi = 0x8f;
    } else {
        *bad = 1;
        return 0;
    }
    for (k = 1; k <= need; k++) {
        unsigned b;
        if (i + k >= len) {
            *bad = k;
            return 0;
        }
        b = s[i + k];
        if (k == 1 ? (b < lo || b > hi) : (b < 0x80 || b > 0xbf)) {
            *bad = k;
            return 0;
        }
    }
    return need + 1;
}

char *proc_text(const char *data, size_t len, size_t *out_len)
{
    const unsigned char *s = (const unsigned char *)data;
    StrBuf sb;
    size_t i = 0;
    sb_init(&sb);
    while (i < len) {
        size_t bad = 0, n = utf8_at(s, i, len, &bad);
        if (n == 0) {
            sb_puts(&sb, "\xef\xbf\xbd");
            i += bad;
        } else if (n == 1 && s[i] == '\r') {
            sb_putc(&sb, '\n');
            i++;
            if (i < len && s[i] == '\n') i++;
        } else {
            sb_putn(&sb, data + i, n);
            i += n;
        }
    }
    if (out_len) *out_len = sb.len;
    return sb.s; /* the buffer itself: sb_take would allocate a new empty one */
}
