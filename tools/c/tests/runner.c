/* The test runner shared by tools_c_tests and move_editor_tests.
 *
 * Usage: runner [--jobs N] [--timeout S] [--no-times] [--fast] [--exact NAME ...] [filter ...]. A suite runs when its name
 * contains a filter or is one of the --exact names; with neither, all of them run. --fast keeps only the suites of the fast
 * tier (fast_suites: seconds in all, no whole-cast build, no pages store, no editor windows) out of that selection; a run
 * without it runs every suite selected, as before. --no-times leaves the suite_times
 * files alone (the children of a parallel run get it; gen_movelists' load-balance cache in suite_times/gen_ms is
 * written regardless), as does MVC2_TEST_NO_TIMES=1 in the environment. --list runs nothing and prints one line for each
 * suite, "name<TAB>parts<TAB>fast" or "... slow" (mvc2_test takes the parts of a test from it).
 * Without MVC2_TEST_RUN, which mvc2_test sets, it only says to use mvc2_test and exits 2 (--list always works).
 * --reads DIR writes the list of the repository files that each suite read into DIR/<name>.txt (runner_reads.h) and runs each
 * suite in a process of its own, as a cache that an earlier suite filled would answer without a note. Those named after
 * --declared (a split suite by its plain name) get no list but the word "declared", and run in shares as without --reads.
 * The suite list
 * comes from test_suites.inc, which CMake writes from the test_*.c files. Any other --option belongs to a helper
 * process a test starts (the test program run again); it selects nothing, so a lone unknown option runs no suite,
 * and it makes the run stay in this process.
 *
 * Scratch folders: a run started without MVC2_TEST_TMP in its environment (a top-level run) makes its own folder
 * <build>/test_tmp/r_<pid>_<tick> (hex) and sets MVC2_TEST_TMP to it, so the processes it starts inherit it and two runs of
 * the same build at once never share a scratch folder. It removes the folder when it ends with no failure and keeps it after
 * a failure, for the files a failed check left; a top-level run also removes the r_* folders more than a day old (runs that
 * were killed). A run with MVC2_TEST_TMP set (a parallel child, a test's helper, or a caller that names a folder) uses that
 * folder as it is and removes nothing. <build>/suite_times/ stays outside the per-run folders; a time file is written
 * whole to a temporary name and moved over the old one, so a run that reads it never sees half a file.
 *
 * With --jobs N (default: the physical cores, at most 8) and more than one suite, this process starts up to N
 * hidden copies of itself (proc_run: CREATE_NO_WINDOW, no activation, output captured), each with `--exact <its share>`
 * and its own scratch folder (MVC2_TEST_TMP=<run folder>/job<k>), and, unless the caller's environment sets it,
 * MVC2_GEN_JOBS (nested_gen_jobs: how many processes a gen_movelists run of a suite starts when it is not given --jobs), so
 * that the children's own runs of gen_movelists do not crowd the cores the children already fill. It prints the suite lines in the order of
 * test_suites.inc, then the usual totals line. The shares come from runner_shares (the times of earlier runs are in
 * <build>/suite_times/<suite>.txt). A share that ran past --timeout (default 1800 s), ended without its totals line or
 * exited with a code that disagrees with its failures is named, and each suite it did not report counts one failure.
 * --jobs 1, one suite, or a helper option runs everything in this process, as before; not with --reads.
 * A child gets --one-output, which sends its standard error where its standard output goes: what a suite prints on either stays
 * with its line. --reads-file FILE is what --reads gives the child of one suite.
 *
 * A suite split in parts (TEST_SUITE_PARTS, test.h) also has the names <suite>#1 .. <suite>#n, which only --exact selects.
 * A parallel run replaces a selected whole split suite by its parts, so they run in separate children and keep times of
 * their own (suite_times/<suite>#<k>.txt); a run in one process runs it whole. Two parts share a child by design:
 * pages_changed#2 and pages_changed#4, when both are selected (runner_shares), each still with its own line and time. */
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "proc.h"
#include "runner_reads.h"
#include "runner_shares.h"
#include "src_stage.h"
#include "test.h"
#include "util.h"

#define SUITE(name) void suite_##name(void);
#define SUITE_PARTS(name, n) void suite_##name(void);
#include "test_suites.inc"
#undef SUITE
#undef SUITE_PARTS

typedef struct {
    const char *name;
    void (*run)(void);
    int parts; /* its TEST_SUITE_PARTS (test.h), 1 for a suite that is not split */
} Suite;

static const Suite suites[] = {
#define SUITE(name) {#name, suite_##name, 1},
#define SUITE_PARTS(name, n) {#name, suite_##name, (n)},
#include "test_suites.inc"
#undef SUITE
#undef SUITE_PARTS
};

#define NSUITES (sizeof suites / sizeof suites[0])

/* What a run selects from: every suite whole, under its own name, and each part of a split suite, <suite>#<k> (k from 1).
 * Filters and a run with no selector take whole suites; --exact takes either. A run in one process runs a whole suite whole
 * (test_parts() 1); a parallel run replaces a whole split suite by its parts (main), so each part is a suite of its own in
 * the shares and in suite_times. */
enum {
    NENTRIES = 0
#define SUITE(name) +1
#define SUITE_PARTS(name, n) +1 + ((n) > 1 ? (n) : 0)
#include "test_suites.inc"
#undef SUITE
#undef SUITE_PARTS
};

typedef struct {
    char name[96];
    const Suite *suite;
    int part; /* 0-based, or -1 for the whole suite */
} Entry;

static Entry entries[NENTRIES];

static void entries_make(void)
{
    size_t n = 0;
    for (size_t s = 0; s < NSUITES; s++) {
        snprintf(entries[n].name, sizeof entries[n].name, "%s", suites[s].name);
        entries[n].suite = &suites[s];
        entries[n++].part = -1;
        for (int k = 0; suites[s].parts > 1 && k < suites[s].parts; k++) {
            snprintf(entries[n].name, sizeof entries[n].name, "%s#%d", suites[s].name, k + 1);
            entries[n].suite = &suites[s];
            entries[n++].part = k;
        }
    }
}

/* the part of a split suite this process is running (test.h) */
static int cur_part = 0, cur_parts = 1;

int test_part(void)
{
    return cur_part;
}

int test_parts(void)
{
    return cur_parts;
}

int test_part_has(size_t i)
{
    return cur_parts <= 1 || (int)(i % (size_t)cur_parts) == cur_part;
}
#define MAX_JOBS 8
#define DEFAULT_TIMEOUT_S 1800

/* Seconds on the performance counter; only differences mean anything. */
static double seconds_now(void)
{
    LARGE_INTEGER t, f;
    QueryPerformanceCounter(&t);
    QueryPerformanceFrequency(&f);
    return (double)t.QuadPart / (double)f.QuadPart;
}

int test_checks = 0;
int test_failures = 0;

void test_check(const char *file, int line, int ok, const char *expr)
{
    test_checks++;
    if (!ok) {
        test_failures++;
        printf("%s:%d: check failed: %s\n", file, line, expr);
    }
}

void test_check_int(const char *file, int line, int64_t a, int64_t b, const char *ea, const char *eb)
{
    test_checks++;
    if (a != b) {
        test_failures++;
        printf("%s:%d: %s == %s failed: %lld != %lld\n", file, line, ea, eb, (long long)a, (long long)b);
    }
}

void test_check_str(const char *file, int line, const char *a, const char *b, const char *ea, const char *eb)
{
    test_checks++;
    if (a == b || (a && b && strcmp(a, b) == 0)) return;
    test_failures++;
    printf("%s:%d: %s == %s failed: \"%s\" != \"%s\"\n", file, line, ea, eb, a ? a : "(null)", b ? b : "(null)");
}

void test_check_mem(const char *file, int line, const void *a, const void *b, size_t n, const char *ea, const char *eb)
{
    const unsigned char *pa = a, *pb = b;
    test_checks++;
    for (size_t i = 0; i < n; i++) {
        if (pa[i] != pb[i]) {
            test_failures++;
            printf("%s:%d: %s == %s failed at offset %zu: 0x%02x != 0x%02x\n", file, line, ea, eb, i, pa[i], pb[i]);
            return;
        }
    }
}

const char *test_root(void)
{
    return MVC2_REPO_ROOT;
}

int test_disc(void)
{
    char *disc = util_path_join(test_root(), "ports/build-dist/disc"), *first = util_path_join(disc, "PL00_DAT.BIN");
    int ok = util_file_exists(first);
    if (!ok) {
        test_checks++;
        test_failures++;
        printf("the game's disc data is missing: no PL00_DAT.BIN in %s. Copy the folder ports/build-dist/disc there from an "
               "installed build (another checkout of the repository that has it).\n", disc);
    }
    free(first);
    free(disc);
    return ok;
}

/* The folder of this run when it is a top-level run (make_run_tmp), else empty. */
static char run_tmp[MAX_PATH + 1];
static bool owns_run_tmp;
static bool run_passed; /* main sets it when the run ends with no failure */

/* The scratch folder of this process: the run's own folder of a top-level run, else the environment's MVC2_TEST_TMP (a
 * parallel child's job folder, a helper's inherited folder or one the caller named), else the one compiled in,
 * <build>/test_tmp. */
static const char *tmp_path(void)
{
    const char *env = getenv("MVC2_TEST_TMP");
    if (run_tmp[0]) return run_tmp;
    return env && *env ? env : MVC2_TEST_TMP;
}

const char *test_tmp(void)
{
    const char *dir = tmp_path();
    if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    return dir;
}

/* The build directory: the folder that holds the compiled-in <build>/test_tmp, whatever the job's own scratch folder. */
const char *test_build_dir(void)
{
    static char dir[MAX_PATH + 1];
    size_t n;
    if (dir[0]) return dir;
    snprintf(dir, sizeof dir, "%s", MVC2_TEST_TMP);
    n = strlen(dir);
    while (n && (dir[n - 1] == '/' || dir[n - 1] == '\\')) dir[--n] = '\0';
    while (n && dir[n - 1] != '/' && dir[n - 1] != '\\') dir[--n] = '\0';
    while (n > 1 && (dir[n - 1] == '/' || dir[n - 1] == '\\')) dir[--n] = '\0';
    return dir;
}

/* ---- the times of the last runs: <build>/suite_times/<suite>.txt, one number of seconds per file ---- */

static char *times_path(const char *name)
{
    char *dir = util_path_join(test_build_dir(), "suite_times"), *file = util_xmalloc(strlen(name) + 5), *path;
    sprintf(file, "%s.txt", name);
    path = util_path_join(dir, file);
    free(dir);
    free(file);
    return path;
}

/* -1 when there is no usable time */
static double read_time(const char *name)
{
    char *path = times_path(name);
    FILE *f = fopen(path, "rb");
    char buf[64] = "";
    double v = -1;
    free(path);
    if (!f) return -1;
    if (fgets(buf, sizeof buf, f)) {
        char *end;
        double x = strtod(buf, &end);
        if (end != buf && x >= 0) v = x;
    }
    fclose(f);
    return v;
}

/* Writes the time whole to <path>.<pid>.tmp and moves it over the file, so two runs at once never leave or read a torn file. */
static void write_time(const char *name, double seconds)
{
    char *dir = util_path_join(test_build_dir(), "suite_times"), *path = times_path(name), text[64];
    char *tmp = util_xmalloc(strlen(path) + 32);
    snprintf(text, sizeof text, "%.3f\n", seconds);
    sprintf(tmp, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    if (util_mkdirs(dir) && util_write_text(tmp, text)) {
        if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) DeleteFileA(tmp);
    } else {
        DeleteFileA(tmp);
    }
    free(tmp);
    free(dir);
    free(path);
}

/* ---- the scratch folder of a top-level run ---- */

/* Removes a folder with what it holds. A link (junction or symbolic link: a reparse point) is never followed: the link itself
 * is removed and what it points to stays. */
static void rm_tree(const char *dir)
{
    DWORD top = GetFileAttributesA(dir); /* the attributes of the link itself, not of its target */
    StrList names;
    if (top == INVALID_FILE_ATTRIBUTES) return;
    if (top & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    names = util_list_dir(dir, "*");
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(dir, names.v[i]);
        DWORD attrs = GetFileAttributesA(path);
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
            if (!RemoveDirectoryA(path)) DeleteFileA(path); /* a link: the link goes, its target stays */
        } else if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            rm_tree(path);
        } else {
            if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_READONLY)) SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(path);
        }
        free(path);
    }
    strlist_free(&names);
    RemoveDirectoryA(dir);
}

/* Is the name r_<hex>_<hex>, with an optional _<digits> (the folder of a top-level run)? */
static bool run_folder_name(const char *name)
{
    const char *p = name;
    size_t a, b;
    if (strncmp(p, "r_", 2) != 0) return false;
    p += 2;
    a = strspn(p, "0123456789abcdef");
    if (a == 0 || p[a] != '_') return false;
    p += a + 1;
    b = strspn(p, "0123456789abcdef");
    if (b == 0) return false;
    p += b;
    if (*p == '\0') return true;
    if (*p != '_' || !p[1]) return false;
    p++;
    return p[strspn(p, "0123456789")] == '\0';
}

/* The folders of top-level runs that were killed or failed (nothing removed them) and are more than a day old go. */
static void sweep_old_runs(const char *base)
{
    StrList names = util_list_dir(base, "r_*");
    FILETIME now;
    ULONGLONG limit;
    GetSystemTimeAsFileTime(&now);
    limit = ((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - 24ULL * 3600ULL * 10000000ULL;
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(base, names.v[i]);
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (run_folder_name(names.v[i]) && GetFileAttributesExA(path, GetFileExInfoStandard, &data) &&
            (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            ((ULONGLONG)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime) < limit)
            rm_tree(path);
        free(path);
    }
    strlist_free(&names);
}

/* At exit (atexit, registered before src_stage registers its own, so it runs after the mirrors not closed are handed to
 * src_stage's worker): a run with no failure removes its folder; a failed or dying one keeps it. */
static void remove_run_tmp(void)
{
    if (!owns_run_tmp || !run_passed) return;
    src_stage_trash_wait(10000);
    rm_tree(run_tmp);
}

/* A top-level run (no MVC2_TEST_TMP in the environment) makes <build>/test_tmp/r_<pid>_<tick>[_<n>] and puts it in the
 * environment, for its children and for every process a test starts. */
static void make_run_tmp(void)
{
    const char *env = getenv("MVC2_TEST_TMP");
    unsigned long pid = (unsigned long)GetCurrentProcessId(), tick = (unsigned long)GetTickCount();
    char *var;
    if (env && *env) return;
    if (!util_mkdirs(MVC2_TEST_TMP)) util_die("cannot create %s", MVC2_TEST_TMP);
    sweep_old_runs(MVC2_TEST_TMP);
    for (int seq = 0;; seq++) {
        char name[64], *path;
        size_t len;
        if (seq) snprintf(name, sizeof name, "r_%lx_%lx_%d", pid, tick, seq);
        else snprintf(name, sizeof name, "r_%lx_%lx", pid, tick);
        path = util_path_join(MVC2_TEST_TMP, name);
        len = strlen(path);
        if (len >= sizeof run_tmp) util_die("the scratch folder name is too long: %s", path);
        if (CreateDirectoryA(path, NULL)) {
            memcpy(run_tmp, path, len + 1);
            free(path);
            break;
        }
        free(path);
        if (GetLastError() != ERROR_ALREADY_EXISTS || seq >= 1000) util_die("cannot create a scratch folder in %s", MVC2_TEST_TMP);
    }
    owns_run_tmp = true;
    atexit(remove_run_tmp);
    /* _putenv sets the C runtime's copy and the process environment that children inherit */
    var = util_xmalloc(strlen(run_tmp) + 16);
    sprintf(var, "MVC2_TEST_TMP=%s", run_tmp);
    _putenv(var);
    free(var);
    SetEnvironmentVariableA("MVC2_TEST_TMP", run_tmp);
}

/* ---- the run in this process ---- */

/* reads_file: NULL, or where the list of what the one suite read goes. */
static int run_here(const size_t *sel, size_t nsel, bool record_times, const char *reads_file)
{
    int total_checks = 0, total_failures = 0;
    double t_all = seconds_now();
    for (size_t k = 0; k < nsel; k++) {
        const Entry *s = &entries[sel[k]];
        int c0, f0;
        double t0, dt;
        /* Every suite starts with source mirrors inside its test workspace. */
        src_stage_set_temp_dir(test_tmp());
        c0 = test_checks;
        f0 = test_failures;
        cur_part = s->part < 0 ? 0 : s->part;
        cur_parts = s->part < 0 ? 1 : s->suite->parts;
        if (reads_file) runner_reads_begin();
        t0 = seconds_now();
        s->suite->run();
        dt = seconds_now() - t0;
        if (reads_file && !runner_reads_end(reads_file, test_tmp())) util_die("cannot write %s", reads_file);
        cur_part = 0;
        cur_parts = 1;
        printf("%s: %d checks, %d failures, %.3f s\n", s->name, test_checks - c0, test_failures - f0, dt);
        if (record_times) write_time(s->name, dt);
        total_checks += test_checks - c0;
        total_failures += test_failures - f0;
    }
    src_stage_set_temp_dir(NULL);
    printf("total: %d suites, %d checks, %d failures, %.3f s\n", (int)nsel, total_checks, total_failures,
           seconds_now() - t_all);
    return total_failures ? 1 : 0;
}

/* ---- the run in parallel children ---- */

typedef struct {
    int k;         /* the share and the folder number */
    double secs;   /* what its suites took last time */
    StrList names; /* the suites of this child, in the order of suites[] */
    StrList argv;  /* the child's command line */
    StrList env;
    unsigned long timeout_ms;
    bool started;    /* proc_run ran the child */
    char *start_err; /* proc_run could not start it */
    ProcResult res;
    RunnerSuiteResult *sres;
    size_t missing;
    bool has_totals;
    size_t tail_off;
} Job;

static void run_job(Job *j)
{
    ProcOptions opt;
    unsigned long werr = 0;
    memset(&opt, 0, sizeof opt);
    opt.env = (const char *const *)j->env.v;
    opt.nenv = j->env.n;
    opt.timeout_ms = j->timeout_ms;
    opt.kill_tree_on_close = true;
    j->started = proc_run((const char *const *)j->argv.v, j->argv.n, &opt, &j->res, &j->start_err, &werr);
}

/* The jobs in their order; each thread takes the next one when its child has ended. */
typedef struct {
    Job *const *v;
    LONG n, next;
} JobQueue;

static DWORD WINAPI job_thread(LPVOID arg)
{
    JobQueue *q = arg;
    for (LONG i; (i = InterlockedIncrement(&q->next) - 1) < q->n;) run_job(q->v[i]);
    return 0;
}

static int longest_first(const void *a, const void *b)
{
    const Job *x = *(Job *const *)a, *y = *(Job *const *)b;
    return x->secs != y->secs ? (x->secs < y->secs ? 1 : -1) : x->k - y->k;
}

static void print_tail(const char *text, size_t from)
{
    size_t len = strlen(text + from), skip = 0;
    if (len == 0) return;
    if (len > 4000) skip = len - 4000;
    printf("  child output after its last suite line%s:\n%s%s", skip ? " (the last 4000 bytes)" : "", text + from + skip,
           text[from + len - 1] == '\n' ? "" : "\n");
}

/* The physical cores of the machine (GetLogicalProcessorInformation), or the logical processors when it fails. */
static int physical_cores(void)
{
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION *info = NULL;
    DWORD len = 0;
    int cores = 0;
    SYSTEM_INFO si;
    if (!GetLogicalProcessorInformation(NULL, &len) && GetLastError() == ERROR_INSUFFICIENT_BUFFER && len) {
        info = util_xmalloc(len);
        if (GetLogicalProcessorInformation(info, &len)) {
            for (size_t i = 0; i < len / sizeof *info; i++)
                if (info[i].Relationship == RelationProcessorCore) cores++;
        }
        free(info);
    }
    if (cores > 0) return cores;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors > 0 ? (int)si.dwNumberOfProcessors : 1;
}

/* What a parallel run gives its children as MVC2_GEN_JOBS (the jobs of a gen_movelists run started without --jobs, see
 * cmd/gen_movelists.c) when the caller's environment does not set it: the suites that run gen_movelists (pages_generated's
 * store, pages_changed) would each start its default 4 processes beside the run's own children, several times more busy
 * processes than the machine has cores. Three times the physical cores shared between the children, at least 2
 * (pages_changed needs a run with children) and at most 4 (gen_movelists' own default): at four workers on four cores, 3
 * took the longest pages_changed part from 177 and 193 s to 136 and 142 s and the whole tools run from 335 to 320 s on
 * average (2026-12-16, two each, alternated), since the other children leave some cores free while its builds run. */
static int nested_gen_jobs(int jobs)
{
    int n = 3 * physical_cores() / (jobs > 0 ? jobs : 1);
    return n < 2 ? 2 : n > 4 ? 4 : n;
}

/* Is the suite of this name, or the one it is a part of, among those of --declared? */
static bool is_declared(const RunnerArgs *a, const char *name)
{
    size_t n = strcspn(name, "#");
    for (size_t i = 0; i < a->ndeclared; i++)
        if (strncmp(a->declared[i], name, n) == 0 && !a->declared[i][n]) return true;
    return false;
}

static char *reads_file_of(const char *dir, const char *name)
{
    char *file = util_xmalloc(strlen(name) + 5), *path;
    sprintf(file, "%s.txt", name);
    path = util_path_join(dir, file);
    free(file);
    return path;
}

/* Which child runs which suite, share_of[k] of sel[k]. With --reads each suite that is not declared has one of its own. */
static void make_shares(const char *const *names, const double *secs, size_t nsel, int jobs, const RunnerArgs *a, int *share_of)
{
    const char *some[NENTRIES];
    double some_secs[NENTRIES];
    int some_share[NENTRIES], own = jobs;
    size_t at[NENTRIES], n = 0;
    for (size_t k = 0; k < nsel; k++) {
        if (a->reads && !is_declared(a, names[k])) {
            share_of[k] = own++;
            continue;
        }
        at[n] = k;
        some[n] = names[k];
        some_secs[n++] = secs[k];
    }
    if (n) runner_shares(some, some_secs, n, jobs, some_share);
    for (size_t i = 0; i < n; i++) share_of[at[i]] = some_share[i];
}

static int run_parallel(const size_t *sel, size_t nsel, int jobs, unsigned long timeout_ms, bool record_times, const RunnerArgs *a)
{
    const char *gen_jobs_env = getenv("MVC2_GEN_JOBS");
    char gen_jobs[16];
    const char *names[NENTRIES];
    double secs[NENTRIES];
    int share_of[NENTRIES];
    static Job job[NENTRIES + MAX_JOBS];
    Job *order[NENTRIES + MAX_JOBS];
    int nj = 0, job_of_share[NENTRIES + MAX_JOBS];
    HANDLE thread[MAX_JOBS];
    JobQueue queue = {.v = order};
    int total_checks = 0, total_failures = 0;
    char exe[MAX_PATH + 1];
    double t_all = seconds_now();
    char *base;
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    if (n == 0 || n >= sizeof exe) util_die("GetModuleFileName failed");
    base = util_xstrdup(tmp_path());
    snprintf(gen_jobs, sizeof gen_jobs, "%d", nested_gen_jobs(jobs));
    for (size_t k = 0; k < nsel; k++) {
        names[k] = entries[sel[k]].name;
        secs[k] = read_time(names[k]);
    }
    /* a crashing child must not open an error-report window that takes the focus (the mode is inherited) */
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    make_shares(names, secs, nsel, jobs, a, share_of);
    for (int s = 0; s < NENTRIES + MAX_JOBS; s++) job_of_share[s] = -1;
    for (size_t k = 0; k < nsel; k++) {
        int s = share_of[k];
        Job *j;
        if (job_of_share[s] < 0) {
            char num[16], *dir;
            job_of_share[s] = nj;
            j = &job[nj++];
            j->k = s;
            j->timeout_ms = timeout_ms;
            strlist_push(&j->argv, exe);
            strlist_push(&j->argv, "--jobs");
            strlist_push(&j->argv, "1");
            strlist_push(&j->argv, "--no-times");
            strlist_push(&j->argv, "--one-output");
            if (s >= jobs) {
                char *file = reads_file_of(a->reads, names[k]);
                strlist_push(&j->argv, "--reads-file");
                strlist_push(&j->argv, file);
                free(file);
            }
            strlist_push(&j->argv, "--exact");
            j->env = proc_env_current();
            snprintf(num, sizeof num, "job%d", s);
            dir = util_path_join(base, num);
            proc_env_set(&j->env, "MVC2_TEST_TMP", dir);
            if (!gen_jobs_env || !*gen_jobs_env) proc_env_set(&j->env, "MVC2_GEN_JOBS", gen_jobs); /* the caller's value stays */
            free(dir);
        }
        j = &job[job_of_share[s]];
        strlist_push(&j->names, names[k]);
        strlist_push(&j->argv, names[k]);
        j->secs += secs[k] < 0 ? RUNNER_UNKNOWN_SECONDS : secs[k];
        if (a->reads && s < jobs) {
            char *file = reads_file_of(a->reads, names[k]);
            if (!runner_reads_declared(file)) util_die("cannot write %s", file);
            free(file);
        }
    }
    for (int i = 0; i < nj; i++) order[i] = &job[i];
    qsort(order, (size_t)nj, sizeof *order, longest_first);
    queue.n = nj;
    if (jobs > nj) jobs = nj;
    for (int i = 0; i < jobs; i++) {
        thread[i] = CreateThread(NULL, 0, job_thread, &queue, 0, NULL);
        if (!thread[i]) util_die("cannot start a thread for the children");
    }
    for (int i = 0; i < jobs; i++) {
        WaitForSingleObject(thread[i], INFINITE);
        CloseHandle(thread[i]);
    }
    for (int i = 0; i < nj; i++) {
        Job *j = &job[i];
        const char *out = "";
        if (j->started) {
            /* the child wrote text-mode lines ("\r\n"): this process writes them again in text mode */
            if (j->res.out) j->res.out_len = runner_strip_cr(j->res.out, j->res.out_len), j->res.out[j->res.out_len] = '\0';
            if (j->res.err) j->res.err_len = runner_strip_cr(j->res.err, j->res.err_len), j->res.err[j->res.err_len] = '\0';
            if (j->res.out) out = j->res.out;
        }
        j->sres = util_xmalloc((j->names.n ? j->names.n : 1) * sizeof *j->sres);
        j->missing = runner_parse_child(out, (const char *const *)j->names.v, j->names.n, j->sres, &j->has_totals,
                                        &j->tail_off);
    }
    /* the suite lines in the order of suites[] */
    for (size_t k = 0; k < nsel; k++) {
        Job *j = &job[job_of_share[share_of[k]]];
        size_t idx = 0;
        const RunnerSuiteResult *r;
        while (strcmp(j->names.v[idx], names[k]) != 0) idx++;
        r = &j->sres[idx];
        if (r->reported) {
            fwrite(j->res.out + r->text_off, 1, r->text_len, stdout);
            total_checks += r->checks;
            total_failures += r->failures;
            if (record_times) write_time(names[k], r->seconds);
        } else {
            printf("%s: no result, 1 failure: ", names[k]);
            if (!j->started) printf("the child of share %d did not start (%s)\n", j->k, j->start_err ? j->start_err : "?");
            else if (j->res.timed_out)
                printf("the child of share %d ran past %lu s and was stopped\n", j->k, j->timeout_ms / 1000);
            else printf("the child of share %d ended with exit code %d without a line for it\n", j->k, j->res.code);
            total_failures++;
        }
    }
    for (int i = 0; i < nj; i++) {
        Job *j = &job[i];
        int reported_failures = 0;
        RunnerShareProblem problem;
        for (size_t s = 0; s < j->names.n; s++) {
            if (j->sres[s].reported) reported_failures += j->sres[s].failures;
        }
        problem = runner_share_problem(j->started, j->started && j->res.timed_out, j->has_totals, j->res.code,
                                       reported_failures);
        if (problem != RUNNER_SHARE_OK) {
            StrBuf who;
            char *list;
            sb_init(&who);
            list = strlist_join(&j->names, ", ");
            sb_printf(&who, "share %d (%s)", j->k, list);
            free(list);
            if (problem == RUNNER_SHARE_TIMED_OUT) printf("%s: its child ran past %lu s and was stopped", who.s, j->timeout_ms / 1000);
            else if (problem == RUNNER_SHARE_NO_TOTALS)
                printf("%s: its child ended (exit code %d) without a totals line", who.s, j->res.code);
            else printf("%s: its child's exit code %d does not match the %d failures it reported", who.s, j->res.code, reported_failures);
            /* the suites it did not report are failures already; a share whose suites all reported counts one more */
            if (!j->missing) {
                printf(": 1 failure");
                total_failures++;
            }
            printf("\n");
            sb_free(&who);
            if (j->res.out) print_tail(j->res.out, j->tail_off);
        } else if (j->missing && j->started && j->res.out) {
            print_tail(j->res.out, j->tail_off);
        }
        if (j->started && j->res.err && j->res.err_len) {
            char *list = strlist_join(&j->names, ", ");
            fprintf(stderr, "share %d (%s) stderr:\n", j->k, list);
            free(list);
            fwrite(j->res.err, 1, j->res.err_len, stderr);
            if (j->res.err[j->res.err_len - 1] != '\n') fputc('\n', stderr);
        }
        if (j->started) proc_result_free(&j->res);
        free(j->start_err);
        free(j->sres);
        strlist_free(&j->names);
        strlist_free(&j->argv);
        strlist_free(&j->env);
    }
    free(base);
    printf("total: %d suites, %d checks, %d failures, %.3f s\n", (int)nsel, total_checks, total_failures,
           seconds_now() - t_all);
    return total_failures ? 1 : 0;
}

/* ---- the command line ---- */

/* The suites of --fast: each takes about two seconds or less on its own, starts no gen_movelists, fills no pages store
 * (pages_shared.h) and opens no editor window of the app_* kind, so the whole tier ends in seconds. The names of both
 * programs are here (tools_c_tests and move_editor_tests share this runner); a name a program does not have selects nothing.
 * A new suite is outside the tier until it is added here. */
static const char *const fast_suites[] = {
    /* tools_c_tests */
    "button_pair", "calc_core", "code_timing_reader", "constants", "csrc", "csrc_walk", "doc_refs", "engine_values", "field_bits", "filter_weights",
    "flash_call", "form_round_trip", "frame_data", "frame_data_cmd", "gen_build_timing", "gen_render", "ken_dash_cancel", "keymap",
    "mismatch_triage", "move_catalog1", "override_edit", "pl_dat", "pl_spr_pack", "preview_bee", "pyfloat", "pyjson", "pyre",
    "rearm", "routine_run", "routine_run_effects", "routine_run_expr", "routine_run_float", "sel_move_names", "sel_pose",
    "rule_keys", "rule_rows_dump", "session", "sha256", "sign_patch", "sound_names", "span", "src_regions", "state_groups", "throw_states", "util",
    /* move_editor_tests */
    "col_flow", "fold_group", "theme", "tkc", "tkc_events", "tooltip",
};

static bool is_fast(const char *name)
{
    for (size_t i = 0; i < sizeof fast_suites / sizeof *fast_suites; i++)
        if (!strcmp(fast_suites[i], name)) return true;
    return false;
}

/* Takes --fast out of argv (runner_parse_args does not know it): true when it was there. */
static bool take_fast(int *argc, char **argv)
{
    bool fast = false;
    int out = 1;
    for (int i = 1; i < *argc; i++) {
        if (!strcmp(argv[i], "--fast")) fast = true;
        else argv[out++] = argv[i];
    }
    argv[out] = NULL;
    *argc = out;
    return fast;
}

static int default_jobs(void)
{
    int n = physical_cores();
    return n > MAX_JOBS ? MAX_JOBS : n;
}

static int usage(const char *bad)
{
    fprintf(stderr, "%s%s\nusage: [--jobs N] [--timeout SECONDS] [--no-times] [--fast] [--reads DIR [--declared NAME ...]] [--exact NAME ...] [filter ...] | --list\n",
            bad ? bad : "", bad ? ":" : "");
    return 2;
}

int main(int argc, char **argv)
{
    int jobs, timeout_s;
    bool no_times;
    RunnerArgs args;
    size_t sel[NENTRIES], nsel = 0;
    int rc;
    const char *env_no_times = getenv("MVC2_TEST_NO_TIMES");
    bool fast;
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc == 2 && !strcmp(argv[1], "--list")) {
        for (size_t s = 0; s < sizeof suites / sizeof *suites; s++)
            printf("%s\t%d\t%s\n", suites[s].name, suites[s].parts, is_fast(suites[s].name) ? "fast" : "slow");
        return 0;
    }
    if (!getenv("MVC2_TEST_RUN")) { /* mvc2_test sets it, and the processes of a run inherit it */
        printf("The suites start through mvc2_test, which keeps their results: tools/c/build/mvc2_test need, then\n"
               "mvc2_test run --needed, or mvc2_test run tools-full/SUITE for one suite (docs/TESTING.md).\n");
        return 2;
    }
    fast = take_fast(&argc, argv);
    if (!runner_parse_args(argc, argv, &args)) return usage(args.error);
    jobs = args.jobs ? (args.jobs > MAX_JOBS ? MAX_JOBS : args.jobs) : default_jobs();
    timeout_s = args.timeout_s ? args.timeout_s : DEFAULT_TIMEOUT_S;
    no_times = args.no_times || (env_no_times && *env_no_times);
    /* an option of a test's own helper process (see runner_parse_args): this process runs the suites itself */
    if (args.foreign) jobs = 1;
    if (args.one_output) { /* unbuffered as standard output, so the lines of the two stay in the order they were written */
        _dup2(_fileno(stdout), _fileno(stderr));
        SetStdHandle(STD_ERROR_HANDLE, GetStdHandle(STD_OUTPUT_HANDLE));
    }
    _putenv("MVC2_TEST_NO_TIMES=1"); /* the runs this process starts (children, a test's own cold run) leave the times to it */
    entries_make();
    for (size_t e = 0; e < args.nexact; e++) {
        bool found = false;
        for (size_t s = 0; s < NENTRIES && !found; s++) found = strcmp(entries[s].name, args.exact[e]) == 0;
        if (!found) {
            printf("no suite is named %s\n", args.exact[e]);
            runner_args_free(&args);
            return 1;
        }
    }
    for (size_t s = 0; s < NENTRIES; s++) {
        bool whole = entries[s].part < 0;
        bool want = !args.have_selector && whole;
        for (size_t i = 0; i < args.nfilters && !want && whole; i++) want = strstr(entries[s].name, args.filters[i]) != NULL;
        for (size_t i = 0; i < args.nexact && !want; i++) want = strcmp(entries[s].name, args.exact[i]) == 0;
        if (want && fast) want = is_fast(entries[s].name); /* --fast keeps only the fast suites of the selection */
        if (want) sel[nsel++] = s;
    }
    if (nsel == 0) {
        printf("no suite matches the filters\n");
        runner_args_free(&args);
        return 1;
    }
    /* a parallel run puts each part of a whole split suite in the shares as a suite of its own; a part already selected by
     * --exact is not taken twice */
    if (jobs > 1 || args.reads) {
        size_t out[NENTRIES], nout = 0;
        bool taken[NENTRIES];
        memset(taken, 0, sizeof taken);
        for (size_t k = 0; k < nsel; k++) {
            const Entry *e = &entries[sel[k]];
            if (e->part < 0 && e->suite->parts > 1) {
                for (size_t p = sel[k] + 1; p < NENTRIES && entries[p].suite == e->suite; p++)
                    if (!taken[p]) taken[p] = true, out[nout++] = p;
            } else if (!taken[sel[k]]) {
                taken[sel[k]] = true;
                out[nout++] = sel[k];
            }
        }
        memcpy(sel, out, nout * sizeof *out);
        nsel = nout;
    }
    if (jobs > (int)nsel) jobs = (int)nsel;
    if (args.reads_file && nsel != 1) return usage("--reads-file is about one suite");
    if (args.reads && !util_mkdirs(args.reads)) util_die("cannot create %s", args.reads);
    make_run_tmp();
    if (jobs <= 1 && !args.reads) rc = run_here(sel, nsel, !no_times, args.reads_file);
    else rc = run_parallel(sel, nsel, jobs, (unsigned long)timeout_s * 1000UL, !no_times, &args);
    runner_args_free(&args);
    run_passed = rc == 0; /* remove_run_tmp, at exit: no scratch left after a pass; a failure keeps it for its files */
    return rc;
}
