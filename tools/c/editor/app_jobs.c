/* app_jobs: Measure & Update Movelist and Rebuild EXE (tools/move_editor/app.py:5091-5224, and its part of 1072-1093:
 * _set_measure_state, _progress, _elapsed), and Test in Game's temporary build (app_start_test_build: app_test_game.c
 * prepares the files on the Tk thread, this file runs the build into the test journal's private prefix, and its poll
 * hands the result to app_test_build_done), and Try This Move's measurement (app_try.c: JOB_TRY runs
 * measure_movelists alone on the measurement's slot, poll and Cancel, under the "Test" mutation app_try.c holds
 * for the published data, and its finish hands the result to app_try_done; a finished Measure drops the tried
 * rows), and Push Edits to Game (app_start_push_job, composed by app_test_game.c: while the test game runs, the
 * worker replaces its DAT and page through the test journal and sends RELOAD XX, lib/game_reload.c; 100 ms poll;
 * app_push_settle ends it before the journal is restored; no Cancel). These jobs are the only threads of the editor;
 * only one runs at a time, and a running Try refuses Measure and the chain.
 *
 * What Measure measures: Measure & Update Movelist measures the selection, by the move ids its JOB lines have in
 * ROOT\tools\movelist_measure_jobs\char_XX.txt (measure_movelists --moves): the Movelist workspace's selected row when
 * that workspace is on show (one version), else the Move workspace's move with every version of it (the editor moves
 * of its catalog move and category). A selection with no JOB line (nothing selected, an animation no catalog move
 * plays, an assist entry) asks one yes/no question, "... Measure the whole character instead?", and nothing runs
 * unasked. Measure Whole Character and Update movelist (.ml) on Save (app_start_measure) measure the whole character
 * (--chars). The result line and box name what was measured: the move's name (the catalog move's when several versions
 * were measured, else the tree entry's or the row's) or "whole character".
 *
 * Before it starts, a measurement asks about everything unsaved (app_unsaved_areas, in the status bar's words) with a
 * yes/no/cancel box: Yes runs Save, Rebuild & Measure, No measures the installed game, Cancel does nothing; with nothing
 * unsaved but a rebuild needed, a yes/no box offers the chain or nothing.
 *
 * Save, Rebuild & Measure (app_save_rebuild_measure) runs Save when anything is unsaved (app_save_all; its own
 * questions before it writes still come, its "C Code Edited" question and its measurement on Save do not), Rebuild EXE
 * when app_rebuild_needed says so after it, then the measurement, with the selection's question asked before the Save.
 * Its state is chain_step (the step that runs), chain_saved and chain_rebuild_time; finish_rebuild and finish_measure
 * advance it instead of opening their boxes. It ends with one status line ("Save, Rebuild & Measure pl00 Hadouken:
 * saved, rebuilt in 1:12, measured in 0:06: ok."), or one app_report_error that names the failed step, or a line that
 * names the cancelled step and what was done; a second chain is refused while one runs.
 *
 * Cancel (app_jobs_cancel), a button packed beside the progress bar while a job runs, stops it: a build's worker is
 * asked through BackupGitRebuildHooks.should_stop, which ends cmake --build's process tree, and reports its phase, so
 * the button is disabled during cmake --install; a measurement gets a fresh cancel file under the system's temp folder,
 * which Cancel creates and measure_movelists watches (--cancel-file: it stops its game and writes nothing), and the
 * button is disabled once the tool prints its "measured " line. A cancelled job ends like a finished one for the
 * guards, with a status and an Output line and no message box; a cancelled Rebuild leaves the rebuild-needed marker
 * set.
 *
 * Each job runs on a thread of its own (_beginthreadex) that gets a heap copy of what it needs (the root, the
 * character, the cmake program) and never sees App, the Tkc or any UI storage. It talks to the Tk thread through a queue with one
 * lock: every raw output line since the last poll (a ring of QUEUE_LINES_MAX; past it the oldest go and are counted) and one
 * terminal (ok, message). The Tk side polls the queue with tkc_after (200 ms for the measurement, 250 ms for the rebuild), as
 * the Python's root.after polls its queue.Queue, and stays busy (measure_pending, rebuild_pending) until a poll has taken the
 * result, so a second start in the gap is refused. Each poll puts the lines it took into the Output pane as job lines
 * (app_output.c) and shows the running clock in the status line without logging it (app_set_status_quiet); a finished job
 * adds one result line. The rebuild streams cmake's lines (backup_git_rebuild_pc_port_lines) as the measurement streams its
 * tools'. A failed build's message box shows the first line and the last 15 lines of the output and points to the pane,
 * which it opens.
 *
 * Where it differs from app.py, and why:
 *   - the status shows the newest line that is not blank of those a poll took (the Python keeps the last line, blank or
 *     not);
 *   - a die (util_die) on a worker thread is caught by the worker's own recovery point (util_die_hook is per thread)
 *     and becomes the job's failure result, with the die's text as the message (the Python's "Class: message" of an
 *     exception; the library's typed errors keep their class prefix);
 *   - a thread that cannot start is a failure result "RuntimeError: can't start new thread", shown by the next poll
 *     through the usual finish (the Python's Thread.start raises out of the command);
 *   - closing (app_jobs_free) abandons a running job: the timers are cancelled, the queue is marked abandoned, and the
 *     UI's handles and references are dropped without waiting for or ending the worker or its children. The worker
 *     then discards its lines and its result, and a measurement that has not yet copied its page skips the copy and
 *     the measured-cache drop (editor_data_measure_and_sync_gated). The Python's daemon threads die with the process;
 *   - a poll that finds the root window gone abandons its job the same way instead of touching the destroyed widgets;
 *   - the elapsed clock is app_clock (time.monotonic and QueryPerformanceCounter, as app.h says), so tests can fake it;
 *   - str.strip() of a progress line strips the ASCII whitespace of util_py_strip, not every Unicode space;
 *   - btn_measure is NULL until the Movelist workspace is built (stage 5): the button is then left alone;
 *   - game_root (app_jobs_fields.inc) is a test seam: the measurement, the rebuild and the EXE check use it in place of
 *     repo_root when it is set (the tests point it at a scratch root); a rebuild with game_root set and no
 *     rebuild_cmake fails ("RuntimeError: ...") without running anything, so no test can reach the real cmake;
 *   - app_jobs_live_workers (an app.h request) counts the worker threads that have not returned, for the tests. */
#include "app.h"
#include "app_test_journal.h"
#include "game_reload.h"

#include <process.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "measure.h"

static volatile LONG live_workers;

int app_jobs_live_workers(void)
{
    return (int)InterlockedCompareExchange(&live_workers, 0, 0);
}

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

/* strdup that never dies: a worker's die hook and its line handler use it */
static char *dup_or_null(const char *s)
{
    size_t n = strlen(s) + 1;
    char *d = malloc(n);
    if (d) memcpy(d, s, n);
    return d;
}

/* ---- the queue: one lock, the lines since the last poll, one terminal result ---- */

enum { QUEUE_LINES_MAX = 4000 }; /* the lines one poll can take; past it the oldest go (counted in dropped) */

typedef struct {
    CRITICAL_SECTION lock;
    volatile LONG refs; /* the worker's and the Tk side's */
    bool abandoned;     /* the Tk side has gone: the worker publishes nothing */
    char **lines;       /* a ring of QUEUE_LINES_MAX raw lines no poll has taken, the oldest at head */
    size_t head, count;
    size_t dropped;     /* lines that went past the ring since the last poll */
    bool done, ok;
    bool cancelled;     /* the terminal result is a cancel */
    char *msg;          /* the terminal message until the Tk side takes it */
    bool cancel;        /* the Tk side's Cancel: the build stops at its next check */
    int phase;          /* the build's phase (BACKUP_GIT_BUILDING, _INSTALLING); 0 before it */
} JobQueue;

/* What one poll takes: the lines (oldest first) and how many went past the ring before them. */
typedef struct {
    char **v;
    size_t n, dropped;
} QueueLines;

static void queue_lines_free(QueueLines *t)
{
    for (size_t i = 0; i < t->n; i++) free(t->v[i]);
    free(t->v);
    t->v = NULL;
    t->n = t->dropped = 0;
}

/* frees the ring's lines; the caller holds the lock or is the last reference */
static void queue_clear_lines(JobQueue *q)
{
    for (size_t i = 0; i < q->count; i++) free(q->lines[(q->head + i) % QUEUE_LINES_MAX]);
    q->head = q->count = q->dropped = 0;
}

struct AppMeasureQueue {
    JobQueue q;
};
struct AppRebuildQueue {
    JobQueue q;
};
struct AppTestBuildQueue {
    JobQueue q;
};
struct AppPushQueue {
    JobQueue q;
};
struct AppPushThread {
    HANDLE handle;
    unsigned id;
};
/* the UI-side join handle of a worker */
struct AppMeasureThread {
    HANDLE handle;
    unsigned id;
};
struct AppRebuildThread {
    HANDLE handle;
    unsigned id;
};
struct AppTestBuildThread {
    HANDLE handle;
    unsigned id;
};

/* The jobs: the measurement, Rebuild EXE, Test in Game's temporary build (a rebuild into a private prefix, run while
 * Test in Game holds the "Test" mutation), and Try This Move's measurement (JOB_TRY: the measurement's queue, thread,
 * poll and Cancel, run while app_try.c holds the "Test" mutation of the published data). */
typedef enum { JOB_MEASURE, JOB_REBUILD, JOB_TEST, JOB_TRY } JobKind;

static void queue_init(JobQueue *q)
{
    memset(q, 0, sizeof *q);
    q->lines = util_xcalloc(QUEUE_LINES_MAX, sizeof *q->lines);
    InitializeCriticalSection(&q->lock);
    q->refs = 2;
}

/* q is the first member of the struct that was allocated: the last reference frees it */
static void queue_release(JobQueue *q)
{
    if (InterlockedDecrement(&q->refs) != 0) return;
    DeleteCriticalSection(&q->lock);
    queue_clear_lines(q);
    free(q->lines);
    free(q->msg);
    free(q);
}

static void queue_abandon(JobQueue *q)
{
    EnterCriticalSection(&q->lock);
    q->abandoned = true;
    queue_clear_lines(q);
    char *msg = q->msg;
    q->msg = NULL;
    q->done = false;
    LeaveCriticalSection(&q->lock);
    free(msg);
}

/* The worker's progress line (EdLineFn, BackupGitLineFn): never dies; the copy is made before the lock, a line pushed
 * past the ring is freed after it. */
static void queue_line(void *ctx, const char *line)
{
    JobQueue *q = ctx;
    char *copy = dup_or_null(line);
    if (!copy) return;
    EnterCriticalSection(&q->lock);
    char *old = NULL;
    if (q->abandoned) old = copy;
    else if (q->count == QUEUE_LINES_MAX) {
        old = q->lines[q->head];
        q->lines[q->head] = copy;
        q->head = (q->head + 1) % QUEUE_LINES_MAX;
        q->dropped++;
    } else {
        q->lines[(q->head + q->count) % QUEUE_LINES_MAX] = copy;
        q->count++;
    }
    LeaveCriticalSection(&q->lock);
    free(old);
}

/* The worker's single terminal result; msg is taken (freed when nobody will read it). */
static void queue_publish(JobQueue *q, bool ok, bool cancelled, char *msg)
{
    EnterCriticalSection(&q->lock);
    if (!q->abandoned) {
        q->done = true;
        q->ok = ok;
        q->cancelled = cancelled;
        q->msg = msg ? msg : dup_or_null("");
        msg = NULL;
    }
    LeaveCriticalSection(&q->lock);
    free(msg);
}

/* The Tk side's poll: the terminal result (true) or none, and every line since the last poll (the caller frees both;
 * when the array cannot be allocated the lines wait for the next poll). */
static bool queue_take(JobQueue *q, bool *ok, bool *cancelled, char **msg, QueueLines *lines)
{
    lines->v = NULL;
    lines->n = lines->dropped = 0;
    EnterCriticalSection(&q->lock);
    bool done = q->done;
    *ok = q->ok;
    *cancelled = q->cancelled;
    *msg = NULL;
    if (done) {
        *msg = q->msg;
        q->msg = NULL;
        q->done = false;
    }
    char **v = q->count ? malloc(q->count * sizeof *v) : NULL;
    if (v) {
        for (size_t i = 0; i < q->count; i++) v[i] = q->lines[(q->head + i) % QUEUE_LINES_MAX];
        lines->v = v;
        lines->n = q->count;
        lines->dropped = q->dropped;
        q->head = q->count = q->dropped = 0;
    }
    LeaveCriticalSection(&q->lock);
    return done;
}

/* The lines a poll took go to the Output pane as job lines (made valid UTF-8, trailing spaces cut, blank ones left
 * out). Returns the last line that is not blank, stripped (malloc'ed), NULL for none. */
static char *show_lines(App *app, const QueueLines *lines)
{
    if (lines->dropped) {
        char note[96];
        snprintf(note, sizeof note, "(%zu lines of output not shown: they came faster than the editor reads them)",
                 lines->dropped);
        app_output_append(app, APP_OUT_JOB, note);
    }
    char *newest = NULL;
    for (size_t i = 0; i < lines->n; i++) {
        char *text = proc_text(lines->v[i], strlen(lines->v[i]), NULL);
        char *trimmed = util_py_rstrip(text);
        free(text);
        if (trimmed[0]) {
            app_output_append(app, APP_OUT_JOB, trimmed);
            char *stripped = util_py_strip(trimmed);
            free(newest);
            newest = stripped;
        }
        free(trimmed);
    }
    return newest;
}

/* The measurement's final-copy gate (EdBeforeSyncFn): a page is copied only while the editor still waits for it. */
static bool queue_gate(void *ctx)
{
    JobQueue *q = ctx;
    EnterCriticalSection(&q->lock);
    bool go = !q->abandoned;
    LeaveCriticalSection(&q->lock);
    return go;
}

/* The build's phase hook (BackupGitRebuildHooks.on_phase) and its stop question (should_stop): the Tk side reads the
 * phase to disable Cancel during the install, and sets cancel. */
static void queue_set_phase(void *ctx, int phase)
{
    JobQueue *q = ctx;
    EnterCriticalSection(&q->lock);
    q->phase = phase;
    LeaveCriticalSection(&q->lock);
}

static int queue_get_phase(JobQueue *q)
{
    EnterCriticalSection(&q->lock);
    int phase = q->phase;
    LeaveCriticalSection(&q->lock);
    return phase;
}

static bool queue_stop(void *ctx)
{
    JobQueue *q = ctx;
    EnterCriticalSection(&q->lock);
    bool stop = q->cancel;
    LeaveCriticalSection(&q->lock);
    return stop;
}

/* the Tk side's Cancel; false when the build is already installing (then nothing is asked) */
static bool queue_cancel(JobQueue *q, bool measure)
{
    EnterCriticalSection(&q->lock);
    bool can = measure || q->phase != BACKUP_GIT_INSTALLING;
    if (can) q->cancel = true;
    LeaveCriticalSection(&q->lock);
    return can;
}

/* ---- the workers ---- */

typedef struct {
    JobQueue *q;
    HANDLE repo_lock; /* keeps writer exclusion alive if the UI disappears */
    char *root, *cmake;
    char *prefix; /* the install prefix of a build; NULL: ROOT\ports\build-dist */
    char *cancel_file; /* the measurement's: Cancel creates it; deleted when the job ends */
    StrList moves;     /* the measurement's move ids (--moves); empty: the whole character (--chars) */
    char *out_dir, *p2; /* Try This Move's: its results folder and --p2 (NULL: the default victim) */
    int char_id;
    bool ok, cancelled;
    char *msg;
    jmp_buf jump; /* the worker's recovery point */
    char *die;    /* the text of a caught die */
    bool refuse;  /* a rebuild of a test root with no fake cmake: fails without running anything */
    /* Push Edits to Game: the test's journal (the Tk side joins the worker before it touches it), the composed files
     * and the live ones they replace, and where the game listens */
    TestJournal *journal;
    char *dat_from, *dat_to, *page_from, *page_to, *port_file;
} Job;

static Job *job_new(JobQueue *q, const char *root, int char_id, const char *cmake, const char *prefix)
{
    Job *job = calloc(1, sizeof *job);
    if (!job) return NULL;
    job->q = q;
    job->root = dup_or_null(root);
    job->cmake = cmake ? dup_or_null(cmake) : NULL;
    job->prefix = prefix ? dup_or_null(prefix) : NULL;
    if (!job->root || (cmake && !job->cmake) || (prefix && !job->prefix)) {
        free(job->root);
        free(job->cmake);
        free(job->prefix);
        free(job);
        return NULL;
    }
    job->char_id = char_id;
    return job;
}

static void job_free(Job *job)
{
    if (job->repo_lock) CloseHandle(job->repo_lock);
    free(job->root);
    free(job->cmake);
    free(job->prefix);
    if (job->cancel_file) DeleteFileA(job->cancel_file);
    free(job->cancel_file);
    strlist_free(&job->moves);
    free(job->out_dir);
    free(job->p2);
    free(job->dat_from);
    free(job->dat_to);
    free(job->page_from);
    free(job->page_to);
    free(job->port_file);
    free(job->msg);
    free(job->die);
    free(job);
}

static _Thread_local Job *worker_job; /* the job of this thread while its recovery point is set */

static void worker_die(const char *msg)
{
    Job *job = worker_job;
    free(job->die);
    job->die = dup_or_null(msg);
    longjmp(job->jump, 1);
}

typedef void (*JobBody)(Job *job);

/* Runs body under the worker's recovery point, publishes the one result, then drops the worker's references. */
static void worker_run(Job *job, JobBody body)
{
    void (*old_hook)(const char *) = util_die_hook;
    Job *old_job = worker_job;
    worker_job = job;
    util_die_hook = worker_die;
    if (!setjmp(job->jump)) {
        body(job);
    } else {
        job->ok = false;
        free(job->msg);
        job->msg = job->die ? job->die : dup_or_null("MemoryError");
        job->die = NULL;
    }
    util_die_hook = old_hook;
    worker_job = old_job;
    queue_publish(job->q, job->ok, job->cancelled, job->msg);
    job->msg = NULL;
    queue_release(job->q);
    job_free(job);
    InterlockedDecrement(&live_workers);
}

/* work() of _start_measure (app.py:5128-5133) */
static void measure_body(Job *job)
{
    job->ok = editor_data_measure_and_sync_gated(job->root, job->char_id, &job->moves, queue_line, job->q, 900000,
                                                 queue_gate, job->q, job->cancel_file, &job->cancelled, &job->msg);
}

/* Try This Move: measure_movelists alone, into the run's own folder (app_try.c reads it) */
static void try_body(Job *job)
{
    job->ok = editor_data_measure_try(job->root, job->char_id, &job->moves, job->out_dir, job->p2, queue_line, job->q,
                                      900000, job->cancel_file, &job->cancelled, &job->msg);
}

static unsigned __stdcall try_main(void *arg)
{
    worker_run(arg, try_body);
    return 0;
}

/* work() of _on_rebuild_exe (app.py:5192-5197); also Test in Game's build, which installs into job->prefix */
static void rebuild_body(Job *job)
{
    if (job->refuse) {
        job->ok = false;
        job->msg = util_xstrdup("RuntimeError: game_root is a test root and rebuild_cmake is not set; cmake was not run");
        return;
    }
    BackupGitErr err = {0};
    bool ok = false;
    char *msg = NULL;
    BackupGitRebuildHooks hooks = {.on_line = queue_line, .line_ctx = job->q, .on_phase = queue_set_phase,
                                   .should_stop = queue_stop, .ctx = job->q};
    if (!backup_git_rebuild_pc_port_hooked(job->root, job->cmake, job->prefix, &hooks, &ok, &job->cancelled, &msg,
                                           &err)) {
        free(msg);
        ok = false;
        msg = err.type ? fmt("%s: %s", err.type, err.msg ? err.msg : "") : util_xstrdup(err.msg ? err.msg : "");
        backup_git_err_free(&err);
    }
    job->ok = ok;
    job->msg = msg;
}

static unsigned __stdcall measure_main(void *arg)
{
    worker_run(arg, measure_body);
    return 0;
}

static unsigned __stdcall rebuild_main(void *arg)
{
    worker_run(arg, rebuild_body);
    return 0;
}

/* Starts the worker; a thread that cannot start publishes a failure result instead, as the worker would. */
static HANDLE start_worker(App *app, Job *job, unsigned (__stdcall *fn)(void *), unsigned *id)
{
    InterlockedIncrement(&live_workers);
    uintptr_t h = 0;
    if (DuplicateHandle(GetCurrentProcess(), (HANDLE)app->repo_lock, GetCurrentProcess(),
                        &job->repo_lock, 0, FALSE, DUPLICATE_SAME_ACCESS))
        h = _beginthreadex(NULL, 0, fn, job, 0, id);
    if (h) return (HANDLE)h;
    *id = 0;
    queue_publish(job->q, false, false, dup_or_null("RuntimeError: can't start new thread"));
    queue_release(job->q);
    job_free(job);
    InterlockedDecrement(&live_workers);
    return NULL;
}

static void join_close(HANDLE h)
{
    if (!h) return;
    WaitForSingleObject(h, INFINITE);
    CloseHandle(h);
}

/* ---- the shared parts of app.py:1072-1093 ---- */

static const char *jobs_root(const App *app)
{
    return app->game_root ? app->game_root : app->repo_root;
}

static bool thread_alive(HANDLE h)
{
    return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT;
}

/* _progress (app.py:1077-1089) */
static void progress(App *app, bool busy)
{
    Tkc *tk = app->tk;
    const char *bar = app->progress_bar;
    if (!bar) return;
    const char *cancel = app->btn_job_cancel;
    if (busy) {
        app->bg_t0 = app_clock();
        TKC(tk, "winfo", "manager", bar);
        if (!tkc_result(tk)[0]) TKC(tk, "pack", bar, "-side", "right", "-padx", "6 0", "-before", app->status_lbl);
        TKC(tk, bar, "start", "18");
        if (cancel) {
            TKC(tk, "winfo", "manager", cancel);
            if (!tkc_result(tk)[0]) TKC(tk, "pack", cancel, "-side", "right", "-padx", "6 0", "-before", bar);
            TKC(tk, cancel, "configure", "-state", "normal");
        }
        app->job_cancel_off = false;
    } else {
        TKC(tk, bar, "stop");
        TKC(tk, "pack", "forget", bar);
        if (cancel) TKC(tk, "pack", "forget", cancel);
    }
}

/* Cancel can no longer stop the job (a build installing, a measurement writing its results, or already asked) */
static void disable_cancel(App *app)
{
    app->job_cancel_off = true;
    if (app->btn_job_cancel) TKC_TRY(app->tk, app->btn_job_cancel, "configure", "-state", "disabled");
}

/* _elapsed (app.py:1091-1093): "m:ss"; the caller frees it */
static char *elapsed(const App *app)
{
    long long sec = (long long)(app_clock() - app->bg_t0);
    if (sec < 0) sec = 0;
    return fmt("%lld:%02lld", sec / 60, sec % 60);
}

/* what the measurement being started or running measures, for its lines: a move's name or "whole character" */
static const char *measure_what(const App *app)
{
    return app->measure_what && *app->measure_what ? app->measure_what : "whole character";
}

/* the Measure commands' buttons and menu entries, enabled or not; the main button's text */
static void measure_controls(App *app, bool busy)
{
    if (app->btn_measure)
        TKC_TRY(app->tk, app->btn_measure, "configure", "-state", busy ? "disabled" : "normal", "-text",
                busy && !app->try_running ? "Measuring..." : "Measure & Update Movelist");
    app_try_controls(app, busy);
    if (app->btn_measure_whole)
        TKC_TRY(app->tk, app->btn_measure_whole, "configure", "-state", busy ? "disabled" : "normal");
    app_menu_state(app, "measure", !busy);
    app_menu_state(app, "measure_whole", !busy);
}

/* _set_measure_state (app.py:1072-1075) */
static void set_measure_state(App *app, bool busy)
{
    measure_controls(app, busy);
    progress(app, busy);
}

static void error_dialog(App *app, const char *title, const char *msg)
{
    tkc_msg_error(app->tk, NULL, title, msg);
}

/* the root window still exists: a poll after it was destroyed only drops its job */
static bool root_alive(App *app)
{
    Tkc *tk = app->tk;
    return TKC_TRY(tk, "winfo", "exists", ".") && !strcmp(tkc_result(tk), "1");
}

/* a fresh path under the system's temp folder for a measurement's cancel file; malloc'ed */
static char *new_cancel_file(void)
{
    static volatile LONG counter;
    char dir[MAX_PATH];
    DWORD n = GetTempPathA((DWORD)sizeof dir, dir);
    if (!n || n >= sizeof dir) snprintf(dir, sizeof dir, ".\\");
    char *path = fmt("%smvc2_move_editor_cancel_%lu_%ld.flag", dir, (unsigned long)GetCurrentProcessId(),
                     (long)InterlockedIncrement(&counter));
    DeleteFileA(path);
    return path;
}

static void forget_cancel_file(App *app)
{
    if (app->measure_cancel_file) DeleteFileA(app->measure_cancel_file);
    free(app->measure_cancel_file);
    app->measure_cancel_file = NULL;
}

static void drop_measure(App *app)
{
    tkc_after_cancel(app->tk, &app->measure_after_id);
    forget_cancel_file(app);
    if (app->measure_queue) {
        queue_abandon(&app->measure_queue->q);
        queue_release(&app->measure_queue->q);
        app->measure_queue = NULL;
    }
    if (app->measure_thread) {
        if (app->measure_thread->handle) CloseHandle(app->measure_thread->handle);
        free(app->measure_thread);
        app->measure_thread = NULL;
    }
    app->measure_pending = false;
    if (app->mutation_operation && !strcmp(app->mutation_operation, "Measure"))
        app_mutation_end(app);
    if (app->try_running) app_try_abandoned(app); /* its journal stays: app_test_game_free or the next start restores */
}

static void drop_rebuild(App *app)
{
    tkc_after_cancel(app->tk, &app->rebuild_after_id);
    if (app->rebuild_queue) {
        queue_abandon(&app->rebuild_queue->q);
        queue_release(&app->rebuild_queue->q);
        app->rebuild_queue = NULL;
    }
    if (app->rebuild_thread) {
        if (app->rebuild_thread->handle) CloseHandle(app->rebuild_thread->handle);
        free(app->rebuild_thread);
        app->rebuild_thread = NULL;
    }
    app->rebuild_pending = false;
    if (app->mutation_operation && !strcmp(app->mutation_operation, "Rebuild"))
        app_mutation_end(app);
}

/* An abandoned test build leaves its journal on disk, as a crash would: the next start recovers it. */
static void drop_testbuild(App *app)
{
    tkc_after_cancel(app->tk, &app->testbuild_after_id);
    if (app->testbuild_queue) {
        queue_abandon(&app->testbuild_queue->q);
        queue_release(&app->testbuild_queue->q);
        app->testbuild_queue = NULL;
    }
    if (app->testbuild_thread) {
        if (app->testbuild_thread->handle) CloseHandle(app->testbuild_thread->handle);
        free(app->testbuild_thread);
        app->testbuild_thread = NULL;
    }
    app->testbuild_pending = false;
    app_test_build_abandoned(app);
}

/* ---- Measure & Update Movelist ---- */

bool app_measure_running(const App *app)
{
    return app->measure_pending || (app->measure_thread && thread_alive(app->measure_thread->handle));
}

/* What Measure measures (A.2): the move ids of the selection's JOB lines and the name the result lines use, or, when
 * nothing can be measured, the one sentence that says why. */
typedef struct {
    StrList ids;
    char *name; /* NULL: the whole character */
    char *key;  /* the editor key of the selected move (app_editor_move_key); NULL: none */
    char *why;  /* NULL: measurable */
} MeasureTarget;

static void target_free(MeasureTarget *t)
{
    strlist_free(&t->ids);
    free(t->name);
    free(t->key);
    free(t->why);
    memset(t, 0, sizeof *t);
}

/* the move ids of the JOB lines of ROOT\tools\movelist_measure_jobs\char_XX.txt into ids; false when it cannot be
 * read */
static bool read_job_ids(const App *app, StrMap *ids)
{
    char *folder = fmt("%s\\tools\\movelist_measure_jobs", jobs_root(app));
    GenCharIds chars = {0};
    VEC_PUSH(&chars, (int64_t)app->char_id);
    MeasureGroups groups = {0};
    char *error = NULL;
    bool ok = measure_read_jobs(folder, &chars, &groups, &error);
    const MeasureGroup *g = ok ? measure_find_group(&groups, app->char_id) : NULL;
    for (size_t i = 0; g && i < g->items.n; i++) {
        const char *line = g->items.v[i];
        if (!util_startswith(line, "JOB\t")) continue;
        char *id = util_xstrndup(line + 4, strcspn(line + 4, "\t"));
        smap_set(ids, id, smap_val_i(1));
        free(id);
    }
    free(error);
    measure_groups_free(&groups);
    VEC_FREE(&chars);
    free(folder);
    return ok && g;
}

/* the Movelist workspace is the one on show */
static bool movelist_on_show(App *app)
{
    Tkc *tk = app->tk;
    return app->workspaces && app->ws_movelist && TKC_TRY(tk, app->workspaces, "select") &&
           !strcmp(tkc_result(tk), app->ws_movelist);
}

static const char *s0(const char *s)
{
    return s ? s : "";
}

/* The selection's target: the selected row of the Movelist workspace when it is on show (that version alone), else the
 * move of the Move workspace with all its versions (the editor moves of its catalog move and category). Each version
 * is its JOB id (gen_render_clean of the row's move id); the ids with no JOB line are left out. False with why when no
 * id is left. */
static bool selected_target(App *app, MeasureTarget *t)
{
    memset(t, 0, sizeof *t);
    const EdMove *em = NULL;
    bool one = movelist_on_show(app);
    if (one) {
        const char *key = app->ml_table ? movelist_table_selected_key(app->ml_table) : NULL;
        SmapVal v;
        if (key && smap_get(&app->em_by_key, key, &v)) em = v.p;
        if (!em) {
            t->why = util_xstrdup("No row of the movelist table is selected.");
            return false;
        }
        t->name = util_xstrdup(s0(em->label));
    } else {
        em = app->current_editor_move;
        if (!em) {
            t->why = util_xstrdup(app->current_action
                                      ? "The selection is a group or an animation that no catalog move plays, so "
                                        "it has no move to measure."
                                      : "No move is selected.");
            return false;
        }
        char *key = app_editor_move_key(em);
        const SgEntry *entry = app_tree_entry_by_key(app, key);
        free(key);
        t->name = util_xstrdup(entry && entry->name && *entry->name ? entry->name : s0(em->label));
    }
    t->key = app_editor_move_key(em);
    StrMap jobs;
    smap_init(&jobs);
    bool read = read_job_ids(app, &jobs);
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        bool version = m == em || (!one && *s0(em->catalog_key) && !strcmp(s0(m->catalog_key), em->catalog_key) &&
                                   !strcmp(s0(m->category), s0(em->category)));
        if (!version || !*s0(m->move_id)) continue;
        char *id = gen_render_clean(m->move_id);
        bool known = smap_get(&jobs, id, NULL), seen = false;
        for (size_t j = 0; j < t->ids.n && !seen; j++) seen = !strcmp(t->ids.v[j], id);
        if (known && !seen) strlist_push(&t->ids, id);
        free(id);
    }
    smap_free(&jobs);
    if (t->ids.n > 1 && app->char_catalog && *s0(em->catalog_key)) { /* several versions: the move's own name */
        const McMove *mv = move_catalog_catalog_move_by_key(app->char_catalog, em->catalog_key);
        if (mv && mv->name && *mv->name) {
            free(t->name);
            t->name = util_xstrdup(mv->name);
        }
    }
    if (t->ids.n) return true;
    t->why = read ? fmt("%s has no JOB line in tools/movelist_measure_jobs/char_%02x.txt, so the harness cannot "
                        "measure it.", t->name, app->char_id)
                  : fmt("tools/movelist_measure_jobs/char_%02x.txt cannot be read, so the harness cannot measure %s.",
                        app->char_id, t->name);
    return false;
}

static void set_measure_target(App *app, const StrList *ids, const char *name);
static bool start_job(App *app, JobKind kind, int char_id, const char *root, const char *prefix);

static const char *const CHAIN_TITLE = "Save, Rebuild & Measure";

/* the jobs that keep a measurement from starting; false (with the status or a box that says why) when one runs */
static bool measure_may_start(App *app, const char *title)
{
    if (app->try_running) {
        app_set_status(app, "Try This Move is measuring the unsaved data. Wait for it to finish, or cancel it.");
        return false;
    }
    if (app_chain_running(app)) {
        app_set_status(app, "Save, Rebuild & Measure is already running.");
        return false;
    }
    if (app_measure_running(app)) {
        app_set_status(app, "A measurement is already running.");
        return false;
    }
    if (app_rebuild_running(app)) {
        error_dialog(app, title, "A rebuild is replacing mvc2dc.exe. Wait for it to finish, then measure.");
        return false;
    }
    if (app_test_game_running(app)) {
        error_dialog(app, title, "Close the test game first: the measurement starts the game from the same folder.");
        return false;
    }
    if (app->test_preparing) {
        error_dialog(app, title,
                     "Test in Game is building a temporary mvc2dc.exe in the game folder. Wait for it to finish, or "
                     "cancel it, then measure.");
        return false;
    }
    return true;
}

static bool exe_installed(const App *app)
{
    char *exe = fmt("%s\\ports\\build-dist\\mvc2dc.exe", jobs_root(app));
    bool has_exe = util_file_exists(exe);
    free(exe);
    return has_exe;
}

/* The target of a command: the selection, or the whole character (whole, or a yes to the question of a selection
 * that cannot be measured). False when the user declined. */
static bool command_target(App *app, bool whole, const char *title, MeasureTarget *t)
{
    memset(t, 0, sizeof *t);
    if (whole || selected_target(app, t)) return true;
    char *ask = fmt("%s Measure the whole character instead?", t->why); /* say why, offer the way that works */
    bool yes = tkc_msg_yesno(app->tk, NULL, title, ask);
    free(ask);
    target_free(t);
    return yes;
}

static void run_chain(App *app, const MeasureTarget *t);

/* Measure & Update Movelist (whole false: the selection) and Measure Whole Character (whole true) */
static void measure_command(App *app, bool whole)
{
    static const char *const title = "Measure & Update Movelist";
    if (!app->char_data || !measure_may_start(app, title)) return;
    if (!exe_installed(app)) {
        error_dialog(app, title, "Could not find ports/build-dist/mvc2dc.exe.\nBuild and install the PC port first.");
        return;
    }
    MeasureTarget t;
    if (!command_target(app, whole, title, &t)) return;
    /* the installed game has none of the unsaved edits, and saved source edits only after Rebuild EXE */
    StrList areas = app_unsaved_areas(app);
    bool chain = false;
    if (areas.n) {
        char *joined = strlist_join(&areas, ", ");
        char *text = fmt("Unsaved: %s.\n\nThe measurement runs the installed game, which has none of these edits%s.\n\n"
                         "Yes: Save, Rebuild & Measure (save, rebuild the EXE when needed, then measure).\n"
                         "No: measure the installed game as it is.\n"
                         "Cancel: do nothing.",
                         joined, app->dirty_src_c ? "; the source edits also need Rebuild EXE" : "");
        TkcMsgResult res = tkc_msg_yesnocancel(app->tk, NULL, "Unsaved changes", text);
        free(text);
        free(joined);
        strlist_free(&areas);
        if (res != TKC_MSG_YES && res != TKC_MSG_NO) {
            target_free(&t);
            return;
        }
        chain = res == TKC_MSG_YES;
    } else {
        strlist_free(&areas);
        if (app_rebuild_needed(app)) {
            chain = tkc_msg_yesno(app->tk, NULL, "Rebuild needed",
                                  "Saved source edits are not built into mvc2dc.exe yet, so the measurement would run "
                                  "the old code.\n\n"
                                  "Yes: Save, Rebuild & Measure (rebuild the EXE, then measure).\n"
                                  "No: do nothing.");
            if (!chain) {
                target_free(&t);
                return;
            }
        }
    }
    if (chain) run_chain(app, &t);
    else {
        set_measure_target(app, t.ids.n ? &t.ids : NULL, t.name);
        start_job(app, JOB_MEASURE, app->char_id, NULL, NULL);
    }
    target_free(&t);
}

void app_measure_movelist(App *app)
{
    measure_command(app, false);
}

void app_measure_whole_character(App *app)
{
    measure_command(app, true);
}

/* ---- Save, Rebuild & Measure ---- */

enum { CHAIN_NONE, CHAIN_SAVE, CHAIN_REBUILD, CHAIN_MEASURE };

bool app_chain_running(const App *app)
{
    return app->chain_step != CHAIN_NONE;
}

static void chain_controls(App *app, bool busy)
{
    if (app->btn_measure_chain)
        TKC_TRY(app->tk, app->btn_measure_chain, "configure", "-state", busy ? "disabled" : "normal");
    app_menu_state(app, "measure_chain", !busy);
}

/* "Save, Rebuild & Measure pl00 <what>"; malloc'ed */
static char *chain_prefix(const App *app)
{
    return fmt("%s pl%02x %s", CHAIN_TITLE, app->char_id, measure_what(app));
}

/* what the chain has done: "saved, rebuilt in 1:12" ("" for nothing); malloc'ed */
static char *chain_done_text(const App *app)
{
    StrBuf sb;
    sb_init(&sb);
    if (app->chain_saved) sb_puts(&sb, "saved");
    if (app->chain_rebuild_time) sb_printf(&sb, "%srebuilt in %s", sb.len ? ", " : "", app->chain_rebuild_time);
    return sb_take(&sb);
}

static void chain_clear(App *app)
{
    app->chain_step = CHAIN_NONE;
    app->chain_saved = false;
    free(app->chain_rebuild_time);
    app->chain_rebuild_time = NULL;
    chain_controls(app, false);
}

/* the chain's one result: done is the text of the last step that ran ("measured in 0:06") */
static void chain_ok(App *app, const char *done)
{
    char *prefix = chain_prefix(app), *before = chain_done_text(app);
    char *line = fmt("%s: %s%s%s: ok.", prefix, before, *before ? ", " : "", done);
    chain_clear(app);
    app_set_status(app, line);
    free(line);
    free(before);
    free(prefix);
}

/* the step was cancelled: what was done, and which step was cancelled */
static void chain_cancelled(App *app, const char *step)
{
    char *prefix = chain_prefix(app), *before = chain_done_text(app);
    char *line = fmt("%s: %s%s%s cancelled.", prefix, before, *before ? "; " : "", step);
    chain_clear(app);
    app_set_status(app, line);
    free(line);
    free(before);
    free(prefix);
}

/* the step failed: one error report that names it and why; the later steps do not run */
static void chain_failed(App *app, const char *step, const char *why)
{
    char *prefix = chain_prefix(app), *before = chain_done_text(app);
    StrList lines = util_py_splitlines(why ? why : "", false); /* a build's message: its first line */
    char *reason = util_py_rstrip_chars(lines.n ? lines.v[0] : "", ": .");
    strlist_free(&lines);
    chain_clear(app);
    app_report_error(app, "%s: %s%s%s failed%s%s.", prefix, before, *before ? "; " : "", step, *reason ? ": " : "",
                     reason);
    free(reason);
    free(before);
    free(prefix);
}

static void chain_measure(App *app)
{
    app->chain_step = CHAIN_MEASURE;
    if (!exe_installed(app)) {
        chain_failed(app, "measure", "ports/build-dist/mvc2dc.exe is missing");
        return;
    }
    if (!start_job(app, JOB_MEASURE, app->char_id, NULL, NULL))
        chain_failed(app, "measure", tkc_var_get(app->tk, app->var_status));
}

/* Saves when anything is unsaved, then rebuilds when the EXE needs it, then measures t (its ids; none: the whole
 * character). The rebuild and the measurement run as jobs; their polls advance the chain (finish_rebuild,
 * finish_measure). */
static void run_chain(App *app, const MeasureTarget *t)
{
    set_measure_target(app, t->ids.n ? &t->ids : NULL, t->name);
    chain_clear(app);
    app->chain_step = CHAIN_SAVE;
    chain_controls(app, true);
    StrList areas = app_unsaved_areas(app);
    bool unsaved = areas.n != 0;
    strlist_free(&areas);
    if (unsaved) {
        if (!app_save_all(app)) { /* Save has said why (its box or its status) */
            char *why = util_xstrdup(tkc_var_get(app->tk, app->var_status));
            chain_failed(app, "save", why);
            free(why);
            return;
        }
        app->chain_saved = true;
    }
    if (app_rebuild_needed(app)) {
        app->chain_step = CHAIN_REBUILD;
        if (!start_job(app, JOB_REBUILD, 0, NULL, NULL))
            chain_failed(app, "rebuild", tkc_var_get(app->tk, app->var_status));
        return;
    }
    chain_measure(app);
}

void app_save_rebuild_measure(App *app)
{
    if (!app->char_data || !measure_may_start(app, CHAIN_TITLE)) return;
    if (!exe_installed(app) && !app_rebuild_needed(app)) { /* no step of the chain would install it */
        error_dialog(app, CHAIN_TITLE, "Could not find ports/build-dist/mvc2dc.exe.\nBuild and install the PC port first.");
        return;
    }
    MeasureTarget t;
    if (!command_target(app, false, CHAIN_TITLE, &t)) return; /* asked before step 1, never in the middle */
    run_chain(app, &t);
    target_free(&t);
}

static void poll_measure(void *ctx);
static void poll_rebuild(void *ctx);
static void poll_testbuild(void *ctx);

/* A timer allocation failure must not strand an active writer. Preserve its
 * guard and join it before returning to terminal-result handling. This rare
 * fallback can block the UI until the bounded subprocess run completes. */
static _Thread_local jmp_buf *poll_jump;

static void poll_die(const char *msg)
{
    (void)msg;
    longjmp(*poll_jump, 1);
}

/* the poll timer of a job kind, its interval and its callback */
static TkcTimer **kind_timer(App *app, JobKind kind)
{
    return kind == JOB_MEASURE ? &app->measure_after_id : kind == JOB_REBUILD ? &app->rebuild_after_id
                                                                              : &app->testbuild_after_id;
}

static void arm_timer(App *app, JobKind kind)
{
    tkc_after(app->tk, kind_timer(app, kind), kind == JOB_MEASURE ? 200 : 250,
              kind == JOB_MEASURE ? poll_measure : kind == JOB_REBUILD ? poll_rebuild : poll_testbuild, app);
}

static bool arm_poll(App *app, JobKind kind)
{
    jmp_buf jump;
    jmp_buf *old_jump = poll_jump;
    void (*old_hook)(const char *) = util_die_hook;
    poll_jump = &jump;
    util_die_hook = poll_die;
    volatile bool ok = false;
    if (!setjmp(jump)) {
        arm_timer(app, kind);
        ok = true;
    }
    util_die_hook = old_hook;
    poll_jump = old_jump;
    return ok;
}

static bool clear_build_marker(App *app)
{
    jmp_buf jump;
    jmp_buf *old_jump = poll_jump;
    void (*old_hook)(const char *) = util_die_hook;
    poll_jump = &jump;
    util_die_hook = poll_die;
    volatile bool ok = false;
    if (!setjmp(jump)) ok = app_clear_rebuild_needed(app);
    util_die_hook = old_hook;
    poll_jump = old_jump;
    return ok;
}

/* All fallible UI and timer setup occurs before ownership is transferred to
 * the worker. Keep the partial state on the heap across util_die/longjmp. */
typedef struct StartJob {
    jmp_buf jump;
    struct StartJob *previous;
    void (*old_hook)(const char *);
    JobQueue *queue;
    Job *job;
    void *thread;
    bool queue_ready, acquired, ui_started;
    bool had_lock, was_busy;
    char message[512];
} StartJob;

static _Thread_local StartJob *starting_job;

static void start_die(const char *msg)
{
    snprintf(starting_job->message, sizeof starting_job->message, "%s", msg);
    longjmp(starting_job->jump, 1);
}

/* Cleanup must not itself throw before the mutation guard is released. The
 * widgets may have disappeared, so restoring their state is best effort. */
static void reset_start_ui(App *app, JobKind kind)
{
    bool measure = kind == JOB_MEASURE;
    if (measure && app->btn_measure)
        TKC_TRY(app->tk, app->btn_measure, "configure", "-state", "normal", "-text", "Measure & Update Movelist");
    if (measure && app->btn_measure_whole) TKC_TRY(app->tk, app->btn_measure_whole, "configure", "-state", "normal");
    const char *menu;
    int index;
    if (measure && app_menu_entry(app, "measure_whole", &menu, &index)) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC_TRY(app->tk, menu, "entryconfigure", idx, "-state", "normal");
    }
    if (kind != JOB_TEST && app_menu_entry(app, measure ? "measure" : "rebuild", &menu, &index)) {
        char idx[16];
        snprintf(idx, sizeof idx, "%d", index);
        TKC_TRY(app->tk, menu, "entryconfigure", idx, "-state", "normal");
    }
    if (app->progress_bar) {
        TKC_TRY(app->tk, app->progress_bar, "stop");
        TKC_TRY(app->tk, "pack", "forget", app->progress_bar);
    }
    if (app->btn_job_cancel) TKC_TRY(app->tk, "pack", "forget", app->btn_job_cancel);
}

/* Starts a job; false when it did not start (the status and a box say why). A test build (JOB_TEST) runs under the
 * "Test" mutation its caller holds, builds root and installs into prefix; the other kinds take their own mutation and
 * use the jobs' root. */
static bool start_job(App *app, JobKind kind, int char_id, const char *root, const char *prefix)
{
    bool tried = kind == JOB_TRY;
    bool measure = kind == JOB_MEASURE || tried; /* Try uses the measurement's slot, poll and Cancel */
    StartJob *s = util_xcalloc(1, sizeof *s);
    s->had_lock = app->repo_lock != NULL;
    s->was_busy = app_mutation_busy(app);
    s->old_hook = util_die_hook;
    s->previous = starting_job;
    starting_job = s;
    util_die_hook = start_die;
    if (setjmp(s->jump)) {
        /* No worker has been started on this path. */
    } else if (kind == JOB_TEST || tried || app_mutation_begin(app, measure ? "Measure" : "Rebuild")) {
        s->acquired = kind != JOB_TEST && !tried;
        if (measure && app_rebuild_needed(app)) {
            snprintf(s->message, sizeof s->message, "Rebuild EXE first: installed code may be stale.");
        } else if (kind == JOB_REBUILD && !app_mark_rebuild_needed(app)) {
            snprintf(s->message, sizeof s->message, "Cannot persist rebuild-required state; build refused.");
        } else {
            /* the three queue and thread structs have one layout */
            s->queue = util_xcalloc(1, sizeof(struct AppRebuildQueue));
            queue_init(s->queue);
            s->queue_ready = true;
            s->job = job_new(s->queue, root ? root : jobs_root(app), char_id, measure ? NULL : app->rebuild_cmake,
                             prefix);
            if (!s->job) util_die("Cannot allocate background job");
            if (measure) {
                for (size_t i = 0; i < app->measure_moves.n; i++)
                    strlist_push(&s->job->moves, app->measure_moves.v[i]);
                s->job->cancel_file = new_cancel_file();
                forget_cancel_file(app);
                app->measure_cancel_file = util_xstrdup(s->job->cancel_file);
            }
            if (tried) {
                s->job->out_dir = util_xstrdup(app->try_out_dir);
                if (app->try_p2 && *app->try_p2) s->job->p2 = util_xstrdup(app->try_p2);
            }
            s->thread = util_xcalloc(1, sizeof(struct AppRebuildThread));
            s->ui_started = true;
            if (measure) {
                app->measure_char = char_id;
                char *last = util_xstrdup("");
                free(app->measure_last);
                app->measure_last = last;
                set_measure_state(app, true);
                char *status = tried ? fmt("Trying pl%02x %s on the unsaved data (the game window stays minimized)...",
                                           char_id, measure_what(app))
                    : app->measure_moves.n
                    ? fmt("Measuring pl%02x %s in the game (the game window stays minimized)...", char_id,
                          measure_what(app))
                    : fmt("Measuring pl%02x in the game (takes minutes; the game window stays minimized)...", char_id);
                app_set_status(app, status);
                free(status);
                tkc_after(app->tk, &app->measure_after_id, 200, poll_measure, app);
                struct AppMeasureThread *th = s->thread;
                app->measure_queue = (struct AppMeasureQueue *)s->queue;
                app->measure_thread = th;
                app->measure_pending = true;
                th->handle = start_worker(app, s->job, tried ? try_main : measure_main, &th->id);
            } else if (kind == JOB_REBUILD) {
                app->rebuilding_generation = app->source_generation;
                s->job->refuse = app->game_root && !app->rebuild_cmake;
                app_menu_state(app, "rebuild", false);
                progress(app, true);
                app_set_status(app, "Rebuilding mvc2dc.exe (0:00)...");
                arm_timer(app, kind);
                struct AppRebuildThread *th = s->thread;
                app->rebuild_queue = (struct AppRebuildQueue *)s->queue;
                app->rebuild_thread = th;
                app->rebuild_pending = true;
                th->handle = start_worker(app, s->job, rebuild_main, &th->id);
            } else {
                progress(app, true);
                app_set_status(app, "Building temporary test mvc2dc.exe (0:00)...");
                arm_timer(app, kind);
                struct AppTestBuildThread *th = s->thread;
                app->testbuild_queue = (struct AppTestBuildQueue *)s->queue;
                app->testbuild_thread = th;
                app->testbuild_pending = true;
                th->handle = start_worker(app, s->job, rebuild_main, &th->id);
            }
            /* start_worker consumes the worker reference even on failure. */
            util_die_hook = s->old_hook;
            starting_job = s->previous;
            free(s);
            return true;
        }
    }
    util_die_hook = s->old_hook;
    starting_job = s->previous;
    if (s->acquired) app_mutation_end(app);
    else if (!s->was_busy && !s->had_lock && app->repo_lock && !app->repo_lock_session)
        app_repository_unlock(app); /* begin itself may have failed after locking */
    if (s->job) job_free(s->job);
    if (s->queue_ready) {
        queue_release(s->queue);
        queue_release(s->queue);
    } else free(s->queue);
    free(s->thread);
    if (measure) forget_cancel_file(app);
    if (s->ui_started) tkc_after_cancel(app->tk, kind_timer(app, kind));
    bool reset_ui = s->ui_started;
    char message[sizeof s->message];
    memcpy(message, s->message, sizeof message);
    free(s);
    if (reset_ui) reset_start_ui(app, kind);
    if (message[0]) {
        app_set_status(app, message);
        error_dialog(app,
                     tried     ? "Try This Move"
                     : measure ? "Measure & Update Movelist"
                     : kind == JOB_REBUILD ? "Rebuild EXE"
                                           : "Test in Game",
                     message);
    }
    return false;
}

/* _finish_measure (app.py:5163-5173); a cancelled measurement wrote and copied nothing, and asks for no box */
static void finish_measure(App *app, bool ok, bool cancelled, const char *msg)
{
    app->measure_pending = false;
    forget_cancel_file(app);
    if (app->try_running) { /* Try This Move: app_try.c restores the published data and shows the rows */
        app->try_running = false;
        set_measure_state(app, false);
        char *el = elapsed(app);
        app_try_done(app, ok, cancelled, msg, el);
        free(el);
        return;
    }
    app_mutation_end(app);
    set_measure_state(app, false);
    if (!cancelled) app_try_forget(app); /* a Measure: the grid shows the stored rows again */
    int cid = app->measure_char;
    if (app->chain_step == CHAIN_MEASURE) { /* the chain's last step: its one result instead of this job's */
        if (!cancelled && cid == app->char_id && app->char_data) app_flush_live_readout(app);
        char *el = elapsed(app), *done = fmt("measured in %s", el);
        if (ok) chain_ok(app, done);
        else if (cancelled) chain_cancelled(app, "measure");
        else chain_failed(app, "measure", msg);
        free(done);
        free(el);
        return;
    }
    char *what = util_xstrdup(measure_what(app));
    char *result = fmt("Measure & Update Movelist pl%02x %s finished: %s.", cid, what,
                       ok ? "ok" : cancelled ? "cancelled" : "failed");
    app_output_append(app, ok || cancelled ? APP_OUT_JOB : APP_OUT_ERROR, result);
    free(result);
    char *status = fmt("pl%02x movelist %s: %s", cid, ok ? "updated" : "NOT updated", msg);
    app_set_status(app, status);
    free(status);
    if (cancelled) {
        free(what);
        return;
    }
    if (cid == app->char_id && app->char_data) app_flush_live_readout(app); /* load_measured dropped its cache */
    char *text = fmt("pl%02x %s: %s", cid, what, msg);
    if (ok) tkc_msg_info(app->tk, NULL, "Measure & Update Movelist", text);
    else error_dialog(app, "Measure & Update Movelist", text);
    free(text);
    free(what);
}

/* _poll_measure (app.py:5142-5161) */
static void poll_measure(void *ctx)
{
    App *app = ctx;
    if (!app->measure_queue) return;
    if (!root_alive(app)) {
        drop_measure(app);
        return;
    }
    bool ok, cancelled;
    char *msg;
    QueueLines lines;
    bool done = queue_take(&app->measure_queue->q, &ok, &cancelled, &msg, &lines);
    for (size_t i = 0; i < lines.n; i++)
        if (util_startswith(lines.v[i], "measured ")) disable_cancel(app); /* the results are being written */
    if (done) {
        free(show_lines(app, &lines));
        queue_lines_free(&lines);
        /* the worker has published its result: join it, then drop the UI's handle and reference */
        if (app->measure_thread) {
            join_close(app->measure_thread->handle);
            free(app->measure_thread);
            app->measure_thread = NULL;
        }
        queue_release(&app->measure_queue->q);
        app->measure_queue = NULL;
        finish_measure(app, ok, cancelled, msg ? msg : "");
        free(msg);
        return;
    }
    /* Schedule before fallible status formatting or Tk calls. A callback
     * failure then cannot prevent the terminal result from being polled. */
    if (!arm_poll(app, JOB_MEASURE)) {
        /* the lines wait in the queue for the poll below */
        for (size_t i = 0; i < lines.n; i++) queue_line(&app->measure_queue->q, lines.v[i]);
        queue_lines_free(&lines);
        if (app->measure_thread && app->measure_thread->handle)
            WaitForSingleObject(app->measure_thread->handle, INFINITE);
        poll_measure(app);
        return;
    }
    char *stripped = show_lines(app, &lines);
    queue_lines_free(&lines);
    if (stripped) {
        size_t i = 0, cp = 0; /* [:140], in code points */
        for (; stripped[i]; i++) {
            if (((unsigned char)stripped[i] & 0xC0) == 0x80) continue;
            if (cp == 140) break;
            cp++;
        }
        char *last = util_xstrndup(stripped, i);
        free(app->measure_last);
        app->measure_last = last;
        free(stripped);
    }
    char *el = elapsed(app);
    char *status = fmt(app->try_running ? "Trying pl%02x (%s): %s" : "Measuring pl%02x (%s): %s", app->measure_char, el,
                       app->measure_last ? app->measure_last : "starting...");
    app_set_status_quiet(app, status); /* the running clock: the pane has the line itself */
    free(status);
    free(el);
}

/* ---- what Try This Move (app_try.c) shares with Measure ---- */

bool app_measure_selection(App *app, StrList *ids, char **name, char **key, char **why)
{
    MeasureTarget t;
    bool ok = selected_target(app, &t);
    *ids = t.ids;
    t.ids = (StrList){0};
    *name = t.name;
    *key = t.key;
    *why = t.why;
    t.name = t.key = t.why = NULL;
    target_free(&t);
    return ok;
}

bool app_measure_may_start(App *app, const char *title)
{
    return measure_may_start(app, title);
}

bool app_measure_exe_installed(const App *app)
{
    return exe_installed(app);
}

bool app_start_try_job(App *app, const StrList *ids, const char *name)
{
    set_measure_target(app, ids, name);
    app->try_running = true;
    if (start_job(app, JOB_TRY, app->char_id, NULL, NULL)) return true;
    app->try_running = false;
    return false;
}

/* sets what the next measurement measures: ids (NULL: the whole character) and its name */
static void set_measure_target(App *app, const StrList *ids, const char *name)
{
    strlist_free(&app->measure_moves);
    for (size_t i = 0; ids && i < ids->n; i++) strlist_push(&app->measure_moves, ids->v[i]);
    char *what = util_xstrdup(ids && ids->n && name ? name : "whole character");
    free(app->measure_what);
    app->measure_what = what;
}

/* _start_measure (app.py:5119-5140): the whole character (Update movelist (.ml) on Save) */
void app_start_measure(App *app, int char_id)
{
    if (app_measure_running(app)) return;
    set_measure_target(app, NULL, NULL);
    start_job(app, JOB_MEASURE, char_id, NULL, NULL);
}

/* ---- Rebuild EXE ---- */

bool app_rebuild_running(const App *app)
{
    return app->rebuild_pending || (app->rebuild_thread && thread_alive(app->rebuild_thread->handle));
}

enum { FAILED_BUILD_TAIL = 15 };

/* The message box of a failed build: the first line of msg (its colon cut, a full stop added), the last
 * FAILED_BUILD_TAIL lines of the output after it that are not blank, and where the whole output is; malloc'ed. */
char *app_failed_build_text(const char *msg)
{
    StrList parts = util_py_splitlines(msg, false), tail = {0};
    for (size_t i = 1; i < parts.n; i++) {
        char *trimmed = util_py_rstrip(parts.v[i]);
        if (trimmed[0]) strlist_push(&tail, trimmed);
        free(trimmed);
    }
    StrBuf sb;
    sb_init(&sb);
    char *head = util_py_rstrip_chars(parts.n ? parts.v[0] : "The build failed", ": .");
    sb_printf(&sb, "%s.", head);
    free(head);
    size_t first = tail.n > FAILED_BUILD_TAIL ? tail.n - FAILED_BUILD_TAIL : 0;
    if (tail.n) {
        sb_printf(&sb, "\n\nThe last %zu lines of its output:\n", tail.n - first);
        for (size_t i = first; i < tail.n; i++) sb_printf(&sb, "%s%s", tail.v[i], i + 1 < tail.n ? "\n" : "");
    }
    sb_printf(&sb, "\n\nThe whole output is in the Output pane.");
    strlist_free(&parts);
    strlist_free(&tail);
    return sb_take(&sb);
}

/* The rebuild's result, once a poll has taken it (the end of _poll_rebuild, app.py:5207-5223). */
static void finish_rebuild(App *app, bool ok, bool cancelled, const char *msg)
{
    if (app->chain_step == CHAIN_REBUILD) { /* a step of the chain: no box; the measurement follows a good build */
        char *el = elapsed(app);
        bool marker_ok = true;
        if (ok) {
            app->built_generation = app->rebuilding_generation;
            if (app->built_generation == app->source_generation) marker_ok = clear_build_marker(app);
        }
        app_mutation_end(app);
        app_menu_state(app, "rebuild", true);
        progress(app, false);
        if (cancelled) chain_cancelled(app, "rebuild");
        else if (!ok) chain_failed(app, "rebuild", msg);
        else if (!marker_ok) chain_failed(app, "rebuild", "built, but the rebuild-required marker could not be cleared");
        else {
            app->chain_rebuild_time = el;
            el = NULL;
            chain_measure(app);
        }
        free(el);
        return;
    }
    if (cancelled) { /* the rebuild-needed marker stays set: only a finished build clears it */
        app_mutation_end(app);
        app_menu_state(app, "rebuild", true);
        progress(app, false);
        app_output_append(app, APP_OUT_JOB, "Rebuild EXE finished: cancelled.");
        app_set_status(app, "Rebuild cancelled.");
        return;
    }
    bool marker_ok = true;
    if (ok) {
        app->built_generation = app->rebuilding_generation;
        if (app->built_generation == app->source_generation) marker_ok = clear_build_marker(app);
    }
    app_mutation_end(app);
    app_menu_state(app, "rebuild", true);
    progress(app, false);
    app_output_append(app, ok ? APP_OUT_JOB : APP_OUT_ERROR,
                      ok ? "Rebuild EXE finished: ok." : "Rebuild EXE finished: failed.");
    if (ok) {
        if (!marker_ok) {
            app_set_status(app, "Built, but could not clear rebuild-required state.");
            tkc_msg_error(app->tk, NULL, "Build warning", "Build completed but the persistent rebuild marker could not be cleared.");
            return;
        }
        app_set_status(app, msg);
        tkc_msg_info(app->tk, NULL, "Build Complete", msg);
    } else {
        app_set_status(app, "Build failed (see error dialog).");
        app_output_show(app);
        char *text = app_failed_build_text(msg);
        tkc_msg_error(app->tk, NULL, "Build Failed", text);
        free(text);
    }
}

/* Test in Game's build result: the bar goes, one result line, and app_test_game.c does the rest (publish and launch,
 * or restore and report). */
static void finish_test_build(App *app, bool ok, bool cancelled, const char *msg)
{
    progress(app, false);
    app_output_append(app, ok || cancelled ? APP_OUT_JOB : APP_OUT_ERROR,
                      ok ? "Test build finished: ok." : cancelled ? "Test build finished: cancelled."
                                                          : "Test build finished: failed.");
    app_test_build_done(app, ok, cancelled, msg);
}

/* _poll_rebuild (app.py:5207-5223), for Rebuild EXE (test false) and Test in Game's build (test true) */
static void poll_build(App *app, bool test)
{
    JobKind kind = test ? JOB_TEST : JOB_REBUILD;
    JobQueue *q = test ? (app->testbuild_queue ? &app->testbuild_queue->q : NULL)
                       : (app->rebuild_queue ? &app->rebuild_queue->q : NULL);
    if (!q) return;
    if (!root_alive(app)) {
        if (test) drop_testbuild(app);
        else drop_rebuild(app);
        return;
    }
    HANDLE worker = test ? (app->testbuild_thread ? app->testbuild_thread->handle : NULL)
                         : (app->rebuild_thread ? app->rebuild_thread->handle : NULL);
    bool ok, cancelled;
    char *msg;
    QueueLines lines;
    bool done = queue_take(q, &ok, &cancelled, &msg, &lines);
    if (!done && queue_get_phase(q) == BACKUP_GIT_INSTALLING) disable_cancel(app); /* a half-done install is not safe */
    if (!done) {
        if (!arm_poll(app, kind)) {
            for (size_t i = 0; i < lines.n; i++) queue_line(q, lines.v[i]);
            queue_lines_free(&lines);
            if (worker) WaitForSingleObject(worker, INFINITE);
            poll_build(app, test);
            return;
        }
        free(show_lines(app, &lines));
        queue_lines_free(&lines);
        char *el = elapsed(app);
        char *status = fmt(test ? "Building temporary test mvc2dc.exe (%s)..." : "Rebuilding mvc2dc.exe (%s)...", el);
        app_set_status_quiet(app, status); /* the running clock: the pane has cmake's lines */
        free(status);
        free(el);
        return;
    }
    free(show_lines(app, &lines));
    queue_lines_free(&lines);
    /* the worker has published its result: join it, then drop the UI's handle and reference */
    join_close(worker);
    queue_release(q);
    if (test) {
        free(app->testbuild_thread);
        app->testbuild_thread = NULL;
        app->testbuild_queue = NULL;
        app->testbuild_pending = false;
        finish_test_build(app, ok, cancelled, msg ? msg : "");
    } else {
        free(app->rebuild_thread);
        app->rebuild_thread = NULL;
        app->rebuild_queue = NULL;
        app->rebuild_pending = false;
        finish_rebuild(app, ok, cancelled, msg ? msg : "");
    }
    free(msg);
}

static void poll_rebuild(void *ctx)
{
    poll_build(ctx, false);
}

static void poll_testbuild(void *ctx)
{
    poll_build(ctx, true);
}

/* _on_rebuild_exe (app.py:5180-5205) */
void app_on_rebuild_exe(App *app)
{
    if (app_measure_running(app)) {
        error_dialog(app, "Rebuild EXE", "A measurement is using mvc2dc.exe. Wait for it to finish, then rebuild.");
        return;
    }
    if (app_rebuild_running(app)) {
        app_set_status(app, "A rebuild is already running.");
        return;
    }
    if (app_test_build_running(app)) {
        error_dialog(app, "Rebuild EXE",
                     "Test in Game is building a temporary mvc2dc.exe. Wait for it to finish, or cancel it, then rebuild.");
        return;
    }
    start_job(app, JOB_REBUILD, 0, NULL, NULL);
}

/* ---- Test in Game's temporary build ---- */

bool app_test_build_running(const App *app)
{
    return app->testbuild_pending || (app->testbuild_thread && thread_alive(app->testbuild_thread->handle));
}

bool app_start_test_build(App *app, const char *root, const char *prefix)
{
    if (app_test_build_running(app)) return false;
    return start_job(app, JOB_TEST, app->char_id, root, prefix);
}

/* ---- Cancel ---- */

void app_jobs_cancel(App *app)
{
    if (app->job_cancel_off) return;
    bool asked = false;
    if (app->measure_queue && queue_cancel(&app->measure_queue->q, true)) {
        /* measure_movelists watches the file: it stops its game and writes nothing */
        if (app->measure_cancel_file) util_write_text(app->measure_cancel_file, "cancel\n");
        asked = true;
    }
    if (app->rebuild_queue && queue_cancel(&app->rebuild_queue->q, false)) asked = true;
    if (app->testbuild_queue && queue_cancel(&app->testbuild_queue->q, false)) asked = true;
    if (!asked) return;
    disable_cancel(app);
    app_set_status(app, "Cancelling...");
}

/* ---- Push Edits to Game ---- */

enum { PUSH_REPLACE_MS = 2000, PUSH_ANSWER_MS = 5000, PUSH_POLL_MS = 100 };

/* The DAT first: when a file cannot be replaced the game is not asked to read */
static void push_body(Job *job)
{
    char *error = NULL;
    job->ok = test_journal_republish(job->journal, job->dat_from, job->dat_to, PUSH_REPLACE_MS, &error) &&
              test_journal_republish(job->journal, job->page_from, job->page_to, PUSH_REPLACE_MS, &error);
    if (!job->ok) {
        job->msg = error;
        return;
    }
    job->ok = game_reload_send(job->port_file, job->char_id, PUSH_ANSWER_MS, queue_stop, job->q, &job->msg);
}

static unsigned __stdcall push_main(void *arg)
{
    worker_run(arg, push_body);
    return 0;
}

bool app_push_running(const App *app)
{
    return app->push_queue != NULL;
}

static void finish_push(App *app, bool ok, const char *msg)
{
    if (ok) {
        char *line = fmt("The game: %s", msg);
        app_output_append(app, APP_OUT_JOB, line);
        free(line);
        app_set_status(app, "Pushed to the running game.");
    } else {
        app_report_error(app, "Push Edits to Game failed: %s", msg);
    }
}

/* joins the worker (it has published, or app_push_settle has told it to stop waiting) and drops the push */
static void drop_push(App *app)
{
    tkc_after_cancel(app->tk, &app->push_after_id);
    if (app->push_thread) {
        join_close(app->push_thread->handle);
        free(app->push_thread);
        app->push_thread = NULL;
    }
    if (app->push_queue) {
        queue_abandon(&app->push_queue->q);
        queue_release(&app->push_queue->q);
        app->push_queue = NULL;
    }
}

static void poll_push(void *ctx)
{
    App *app = ctx;
    if (!app->push_queue) return;
    if (!root_alive(app)) {
        app_push_settle(app);
        return;
    }
    bool ok, cancelled;
    char *msg;
    QueueLines lines;
    if (!queue_take(&app->push_queue->q, &ok, &cancelled, &msg, &lines)) {
        queue_lines_free(&lines);
        tkc_after(app->tk, &app->push_after_id, PUSH_POLL_MS, poll_push, app);
        return;
    }
    queue_lines_free(&lines);
    drop_push(app);
    progress(app, false);
    finish_push(app, ok, msg ? msg : "");
    free(msg);
}

bool app_start_push_job(App *app, int char_id, const char *dat_from, const char *dat_to, const char *page_from,
                        const char *page_to, const char *port_file)
{
    if (app_push_running(app) || !app->test_backup) return false;
    struct AppPushQueue *q = util_xcalloc(1, sizeof *q);
    struct AppPushThread *th = util_xcalloc(1, sizeof *th);
    queue_init(&q->q);
    Job *job = job_new(&q->q, jobs_root(app), char_id, NULL, NULL);
    if (!job) util_die("Cannot allocate background job");
    job->journal = app->test_backup;
    job->dat_from = util_xstrdup(dat_from);
    job->dat_to = util_xstrdup(dat_to);
    job->page_from = util_xstrdup(page_from);
    job->page_to = util_xstrdup(page_to);
    job->port_file = util_xstrdup(port_file);
    progress(app, true);
    disable_cancel(app); /* seconds: nothing to cancel */
    app_set_status(app, "Pushing edits to the running game...");
    tkc_after(app->tk, &app->push_after_id, PUSH_POLL_MS, poll_push, app);
    app->push_queue = q;
    app->push_thread = th;
    th->handle = start_worker(app, job, push_main, &th->id);
    return true;
}

void app_push_settle(App *app)
{
    if (!app->push_queue) return;
    JobQueue *q = &app->push_queue->q;
    EnterCriticalSection(&q->lock);
    q->cancel = true; /* the wait for the game's answer ends */
    LeaveCriticalSection(&q->lock);
    if (app->push_thread && app->push_thread->handle) WaitForSingleObject(app->push_thread->handle, INFINITE);
    bool ok = false, cancelled;
    char *msg = NULL;
    QueueLines lines;
    bool done = queue_take(q, &ok, &cancelled, &msg, &lines);
    queue_lines_free(&lines);
    drop_push(app);
    if (app->tk && root_alive(app)) {
        progress(app, false);
        if (done && ok) app_output_append(app, APP_OUT_JOB, "Pushed to the running game.");
        else app_output_append(app, APP_OUT_ERROR, "Push Edits to Game did not finish: the test ended.");
    }
    free(msg);
}

/* ---- closing ---- */

void app_jobs_free(App *app)
{
    if (!app) return;
    app_push_settle(app);
    drop_measure(app);
    drop_rebuild(app);
    drop_testbuild(app);
    free(app->measure_last);
    app->measure_last = NULL;
    free(app->measure_what);
    app->measure_what = NULL;
    strlist_free(&app->measure_moves);
    app->chain_step = 0;
    app->chain_saved = false;
    free(app->chain_rebuild_time);
    app->chain_rebuild_time = NULL;
}
