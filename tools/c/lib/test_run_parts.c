/* test_run_parts: the runs of mvc2_test, one part each or all parts of a test by one command. See test_run.h.
 *
 * This thread takes the locks and the inputs, judges and records; other threads only wait for the commands. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "game_run.h"
#include "netplay_test.h"
#include "proc.h"
#include "test_files.h"
#include "test_rows.h"
#include "test_run_priv.h"

#define say test_run_say
/* A command is stopped once it has used TOO_MUCH times its usual processor time, though not before LEAST_MS: a short one may
 * differ by more. One that never ran has a net only: TOO_MUCH times the test's limit. GAME_RUN_IDLE_MS stops one that uses no
 * processor time, and the clock what none of them sees. */
#define TOO_MUCH 3
#define LEAST_MS 10000
#define STOPPED "stopped.txt" /* of the last run that was stopped */
#define NET_CLOCK_MS (4UL * 60 * 60 * 1000)

/* One command under way, for one part or, with {parts}, for several. */
typedef struct {
    Item **items;
    TestLock **locks;
    size_t n;
    TestWork work;
    char *game;  /* the run folder {dist}, or NULL */
    char *patch; /* the patch it must load */
    char *limit; /* what its limit of processor time is made of; NULL: it has none */
    StrList argv, env;
    char *cwd, *err;
    ProcOptions opt;
    ProcResult res;
    bool ran;
    char started[32], ended[32];
    double seconds;
    HANDLE thread;
} Job;

/* ---- the command ---- */

StrList test_run_settings(const TestDef *t, const char *part)
{
    StrList l = {0};
    bool members[CHAR_REACH_CHARS];
    char *team = NULL, *s;
    strlist_push(&l, "MVC2_TEST_RUN=1");
    if (!test_registry_uses_game(t)) return l;
    game_run_settings(&l, test_registry_loud(t, part));
    if (test_registry_team(t, part, members, &team)) {
        const char *with = strstr(team, " with ") + 6, *against = strstr(team, " against ") + 9;
        char p1[6], p2[9];
        s = util_xstrndup(with, strcspn(with, " "));
        if (measure_parse_partners(s, p1) && measure_parse_team(against, p2)) {
            free(s);
            s = test_files_format("MVC2_MEASURE_P1_PARTNERS=%s", p1);
            strlist_push(&l, s);
            free(s);
            s = test_files_format("MVC2_MEASURE_P2=%s", p2);
            strlist_push(&l, s);
        }
        free(s);
    }
    free(team);
    return l;
}

static void replace(char **word, const char *name, const char *value)
{
    char *now = test_registry_fill(*word, name, value);
    free(*word);
    *word = now;
}

/* The command, its placeholders replaced; its program with its full path when it is the repository's. */
static StrList command_of(const Run *r, const Job *j, const char *out, const char *dist)
{
    const Item *it = j->items[0];
    const char *root = test_tree_root(r->tree);
    StrList from = test_registry_words(it->t->run), words = {0};
    for (size_t i = 0; i < from.n; i++) {
        char *w = util_xstrdup(from.v[i]), *path = NULL;
        if (strcmp(w, "{parts}") == 0) {
            for (size_t k = 0; k < j->n; k++) strlist_push(&words, j->items[k]->part);
            free(w);
            continue;
        }
        if (strcmp(w, "{declared}") == 0) {
            for (size_t k = 0; k < it->t->declared.n; k++) strlist_push(&words, it->t->declared.v[k]);
            free(w);
            continue;
        }
        if (it->t->runners.n) replace(&w, "runner", test_registry_runner(it->t, it->part));
        replace(&w, "part", it->part);
        replace(&w, "root", root);
        replace(&w, "out", out);
        if (dist) replace(&w, "dist", dist);
        if (i == 0) {
            if (dist && util_startswith(from.v[0], "{dist}/")) path = test_files_native(w);
            else if (test_inputs_is_tool(root, w)) path = test_files_format("%s/" TEST_TOOLS "/%s.exe", root, w);
            else if (strpbrk(w, "/\\") && !strchr(w, ':') && w[0] != '/' && w[0] != '\\') path = test_files_join(root, w);
        }
        if (path) {
            free(w);
            w = test_files_native(path);
            free(path);
        }
        strlist_push(&words, w);
        free(w);
    }
    strlist_free(&from);
    return words;
}

static DWORD WINAPI wait_for_it(void *arg)
{
    Job *j = arg;
    double t0 = np_time();
    test_run_utc(j->started);
    j->ran = proc_run((const char *const *)j->argv.v, j->argv.n, &j->opt, &j->res, &j->err, NULL);
    j->seconds = np_time() - t0;
    test_run_utc(j->ended);
    return 0;
}

/* The limit of processor time of the job, 0 for none, and what it is made of (malloc'ed). */
static unsigned long limit_of(Run *r, const Job *j, char **why)
{
    const TestDef *t = j->items[0]->t;
    Estimate e = test_run_estimate(r, j->items, j->n, true);
    double ms = 1000.0 * TOO_MUCH * (double)t->limit_s, least = LEAST_MS;
    char *less = test_store_setting(r->store, "part limit ms");
    double lower = less ? strtod(less, NULL) : 0;
    free(less);
    *why = NULL;
    if (r->longer) return 0;
    if (e.cpu >= 0) {
        less = test_store_setting(r->store, "least limit ms");
        if (less && strtod(less, NULL) < least) least = strtod(less, NULL);
        free(less);
        ms = 1000 * TOO_MUCH * e.cpu;
        *why = test_files_format("%d times its usual %.1f s", TOO_MUCH, e.cpu);
        if (ms < least) ms = least;
    } else {
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        if (t->together) ms *= si.dwNumberOfProcessors; /* of a command that keeps every processor busy */
        *why = test_files_format("%d times the limit of %s", TOO_MUCH, t->name);
    }
    if (ms > 4e9) ms = 4e9;
    return (unsigned long)(lower > 0 && lower < ms ? lower : ms);
}

/* Gives back the locks and all that the job holds; the run folder's links go first. */
static void job_end(Job *j)
{
    char *err = NULL;
    if (j->thread) CloseHandle(j->thread);
    if (j->game) game_folder_strip(j->game, &err);
    free(err);
    test_store_work_end(&j->work);
    for (size_t i = 0; i < j->n; i++) test_store_unlock(j->locks[i]);
    if (j->ran) proc_result_free(&j->res);
    strlist_free(&j->argv);
    strlist_free(&j->env);
    free(j->items);
    free(j->locks);
    free(j->game);
    free(j->patch);
    free(j->limit);
    free(j->cwd);
    free(j->err);
    memset(j, 0, sizeof *j);
}

static int say_not_run(const Job *j, const char *why)
{
    char *names = test_run_names(j->items, j->n);
    say("COULD NOT RUN %s: %s. Nothing was recorded.", names, why);
    free(names);
    return TEST_EXIT_NO_RESULT;
}

/* A run that was stopped goes into the log, and what it printed is kept beside the part's records, with the game's log; one that
 * used too much gets the way on. */
static void say_stopped(Run *r, const Job *j, const char *why, const char *output, size_t len)
{
    char *what, *dir, *path, *log = NULL;
    StrBuf sb;
    if (!j->ran || !(j->res.cpu_stopped || j->res.idle_stopped || j->res.timed_out)) return;
    what = test_run_what(j->items, j->n);
    if (!test_store_log(r->store, test_tree_root(r->tree), what, "stopped", why, j->seconds))
        say("  The log %s/overrides.txt cannot be written.", test_store_folder(r->store));
    dir = test_files_format("%s/%s/%s", test_store_folder(r->store), j->items[0]->t->name, j->items[0]->part);
    path = test_files_join(dir, STOPPED);
    if (j->game) log = game_run_log(j->game);
    sb_init(&sb);
    sb_printf(&sb, "%s: %s\n\n", what, why);
    sb_putn(&sb, output ? output : "", output ? len : 0);
    if (log) sb_printf(&sb, "\n---- " GAME_RUN_LOG " ----\n%s", log);
    if (test_files_mkdirs(dir) && test_files_write(path, sb.s, sb.len)) say("  What it printed: %s", path);
    sb_free(&sb);
    free(log);
    free(path);
    free(dir);
    free(what);
    what = test_run_target(j->items, j->n);
    if (j->res.cpu_stopped)
        say("  Does it hang, or did a change make it slower? If it has to take this long:  mvc2_test run %s --long \"<reason>\"", what);
    free(what);
}

/* Starts the command for the job's items, whose locks it holds. False when it could not; then it is told and ended. */
static bool job_begin(Run *r, Job *j)
{
    const TestDef *t = j->items[0]->t;
    char *err = NULL, *out, *dist = NULL, *names;
    StrList set;
    bool ok = test_store_work(r->store, &j->work, &err);
    if (ok && strstr(t->run, "{dist}")) {
        char *installed = test_files_join(test_tree_root(r->tree), TEST_DIST);
        j->game = test_files_join(j->work.folder, "run");
        ok = game_folder_make(installed, j->game, &j->patch, &err);
        dist = test_files_native(j->game);
        free(installed);
    }
    if (ok) {
        out = test_files_native(j->work.files);
        j->argv = command_of(r, j, out, dist);
        free(out);
        set = test_run_settings(t, j->items[0]->part);
        j->env = game_run_environment(&set);
        strlist_free(&set);
        j->cwd = test_files_native(util_startswith(t->run, "{dist}/") ? j->game : test_tree_root(r->tree));
        j->opt = (ProcOptions){.env = (const char *const *)j->env.v, .nenv = j->env.n, .cwd = j->cwd, .kill_tree_on_close = true,
                               .use_show_window = true, .show_window = NP_SW_SHOWMINNOACTIVE,
                               .priority_class = BELOW_NORMAL_PRIORITY_CLASS, /* the user's own programs come first */
                               .idle_limit_ms = GAME_RUN_IDLE_MS,
                               .cpu_limit_ms = limit_of(r, j, &j->limit), .timeout_ms = NET_CLOCK_MS};
        names = test_run_names(j->items, j->n);
        say("running %s", names);
        free(names);
        j->thread = CreateThread(NULL, 0, wait_for_it, j, 0, NULL);
        ok = j->thread != NULL;
        if (!ok) err = util_xstrdup("no thread could be started");
    }
    if (!ok) {
        say_not_run(j, err);
        job_end(j);
    }
    free(dist);
    free(err);
    return ok;
}

/* ---- what came of it ---- */

/* The runner's line of a suite: "NAME: N checks, N failures, S s". */
static bool suite_line(const char *line, const char *name, int *failures, double *seconds)
{
    size_t n = strlen(name);
    int checks = 0, used = 0;
    return strncmp(line, name, n) == 0 && line[n] == ':' &&
           sscanf(line + n, ": %d checks, %d failures, %lf s%n", &checks, failures, seconds, &used) == 3 && used && !line[n + (size_t)used];
}

static bool is_suite_line(const char *line)
{
    char name[128];
    int failures;
    double s;
    size_t n = strcspn(line, ":");
    if (!n || n >= sizeof name || memchr(line, ' ', n)) return false;
    snprintf(name, sizeof name, "%.*s", (int)n, line);
    return suite_line(line, name, &failures, &s);
}

/* Did the runner say of a share with this suite that its process did not end well? Then its line is no answer. */
static bool in_bad_share(const StrList *lines, const char *suite)
{
    for (size_t i = 0; i < lines->n; i++) {
        const char *open = util_startswith(lines->v[i], "share ") ? strchr(lines->v[i], '(') : NULL, *end = open ? strstr(open, "): its child") : NULL;
        char *names;
        StrList l;
        bool found = false;
        if (!end) continue;
        names = util_xstrndup(open + 1, (size_t)(end - open - 1));
        l = util_py_split(names, ", ");
        for (size_t k = 0; k < l.n; k++) found |= strcmp(l.v[k], suite) == 0;
        strlist_free(&l);
        free(names);
        if (found) return true;
    }
    return false;
}

static char *output_of(const Job *j, size_t *len)
{
    StrBuf sb;
    sb_init(&sb);
    sb_putn(&sb, j->res.out, j->res.out_len);
    sb_putn(&sb, j->res.err, j->res.err_len);
    *len = sb.len;
    return sb_take(&sb);
}

/* Is the command one run of the game in {dist}, or a measuring run there? Any other is a script that starts games itself. */
static bool of_one_game(const TestDef *t)
{
    return t->kind == TEST_KIND_MEASUREMENT || util_startswith(t->run, "{dist}/");
}

/* Why the command as a whole gave no answer, or NULL. Malloc'ed. */
static char *no_answer(const Job *j)
{
    char *path, *why = NULL, *text;
    if (!j->ran) return test_files_format("it could not be started: %s", j->err ? j->err : "?");
    if (j->res.cpu_stopped)
        return test_files_format("it was stopped, as it had used %.1f s of processor time (%s)", (double)j->res.cpu_ms / 1000,
                                 j->limit ? j->limit : "?");
    if (j->res.idle_stopped)
        return test_files_format("it was stopped, as it had used no processor time for %d s", GAME_RUN_IDLE_MS / 1000);
    if (j->res.timed_out) return test_files_format("it was stopped after %.0f s by the clock", j->seconds);
    path = test_files_join(j->work.files, "not-run");
    if (test_files_state(path) != TEST_FILES_NONE) {
        text = test_files_read_text(path);
        if (text) text[strcspn(text, "\n")] = '\0';
        why = test_files_format("it says that it could not do its work%s%s", text && *text ? ": " : "", text ? text : "");
        free(text);
    } else if (j->res.code != 0 && j->res.code != 1) {
        why = test_files_format("it ended with %d (0x%x), which is no verdict", j->res.code, (unsigned)j->res.code);
    } else if (j->game) {
        GameRunResult log = {.code = j->res.code};
        why = game_run_read_log(j->game, j->patch, &log);
        text = game_run_log(j->game);
        if (why && !log.patch_id && (j->items[0]->t->passes.n ? text != NULL : !of_one_game(j->items[0]->t))) {
            /* a self-check that needs no match loads no patch; a script gives its games folders of their own for their logs,
             * and the run folder holds no other game and no other patch */
            free(why);
            why = NULL;
        }
        free(text);
        game_run_result_free(&log);
    }
    free(path);
    return why;
}

/* The lines of the game's log that say what failed. */
static void say_log(const Job *j)
{
    char *log = game_run_log(j->game);
    StrList lines = util_py_splitlines(log ? log : "", false);
    size_t told = 0;
    for (size_t i = 0; i < lines.n && told < 12; i++)
        if (strstr(lines.v[i], "FAIL")) say("  %s", lines.v[i]), told++;
    strlist_free(&lines);
    free(log);
}

/* Does the log have that text, as whole words where it ends in one? "PASS all" is not in "PASS all_10_states". */
static bool has_text(const char *log, const char *text)
{
    static const char WORD[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
    size_t n = strlen(text);
    bool word = strchr(WORD, text[n - 1]) != NULL;
    for (const char *p = log; (p = strstr(p, text)) != NULL; p++)
        if (!word || !p[n] || !strchr(WORD, p[n])) return true;
    return false;
}

/* The verdict on a command of one part, or why it gave none (malloc'ed). remark: what to say of a failure. */
static char *judge(Run *r, const Job *j, Item *it, TestRecord *rec, const char **remark)
{
    const char *passes = test_registry_passes(it->t, it->part);
    rec->code = j->res.code;
    rec->verdict = j->res.code == 0 ? TEST_PASS : TEST_FAIL;
    if (it->t->kind == TEST_KIND_MEASUREMENT) {
        char *err = NULL;
        if (j->res.code != 0) return test_files_format("the measuring ended with %d", j->res.code);
        strlist_free(&it->diffs);
        if (!test_run_rows(r, it, j->work.files, &it->diffs, NULL, &err)) return err;
        rec->verdict = TEST_ROWS;
    } else if (passes) {
        char *log = game_run_log(j->game), *why = NULL;
        if (!log) {
            why = util_xstrdup("the game left no log that can be read");
        } else if (rec->verdict == TEST_FAIL) { /* the game also ends with 1 when it could not start */
            if (!strstr(log, " FAIL")) why = util_xstrdup("the game ended with 1, and its log names nothing that failed");
        } else if (!has_text(log, passes)) {
            rec->verdict = TEST_FAIL;
            *remark = passes;
        }
        free(log);
        return why;
    } else if (rec->verdict == TEST_FAIL) { /* a suite runner that lost a suite says so, and also exits with 1 */
        StrList lines = util_py_splitlines(j->res.out, false);
        char *why = NULL;
        for (size_t i = 0; i < lines.n && !why; i++)
            if (strstr(lines.v[i], ": no result, 1 failure: ") || (util_startswith(lines.v[i], "share ") && strstr(lines.v[i], "): its child ")))
                why = util_xstrdup(lines.v[i]);
        strlist_free(&lines);
        return why;
    }
    return NULL;
}

/* The same inputs after the end, or the result belongs to neither: why, malloc'ed. after gets them. */
static char *changed_meanwhile(Run *r, const Item *it, TestInputs *after)
{
    char *err = NULL, *why = NULL;
    if (!test_run_inputs(r, it, after, &err)) {
        why = test_files_format("its inputs can no longer be told: %s", err);
    } else if (strcmp(after->key, it->in.key) != 0) {
        char *diff = test_inputs_diff(it->in.v, it->in.n, after->v, after->n);
        why = test_files_format("while it ran, %s", diff ? diff : "something changed");
        free(diff);
    } else if (strcmp(after->programs, it->in.programs) != 0) {
        why = util_xstrdup("while it ran, a program it uses was replaced");
    }
    free(err);
    return why;
}

/* Did a run on the same inputs give another answer than the record there? In a few words (malloc'ed), or NULL. known: false when
 * the two cannot be compared. */
static char *other_answer(const Item *it, const TestRecord *there, const TestRecord *rec, const char *files, bool *known)
{
    static const char *const SAID[] = {"passed", "failed", ""};
    char *a, *b, *name, *err = NULL, *out = NULL;
    MeasureResults old = {0}, now = {0};
    *known = true;
    if (rec->verdict != TEST_ROWS)
        return there->verdict == rec->verdict ? NULL
                                              : test_files_format("it %s, and then %s on the same inputs", SAID[there->verdict], SAID[rec->verdict]);
    name = test_files_format("files/char_%s.txt", it->part);
    a = test_files_join(there->folder, name);
    b = test_files_join(files, name + 6);
    *known = test_rows_read(a, NULL, &old, &err) && test_rows_read(b, NULL, &now, &err);
    if (*known) {
        StrList diffs = test_rows_diff(&old, &now, "before");
        if (diffs.n) out = test_files_format("other rows on the same inputs (%s%s)", diffs.v[0], diffs.n > 1 ? ", and more" : "");
        strlist_free(&diffs);
    }
    measure_results_free(&old);
    measure_results_free(&now);
    free(err);
    free(name);
    free(a);
    free(b);
    return out;
}

/* Changes the mark of a part after a run that gave an answer. other: how that differs from the one before on the same inputs.
 * *tell (malloc'ed) is what to say of it. What cannot be written makes the run one without a result. */
static char *mark(Run *r, Item *it, const TestRecord *rec, const char *other, char **tell)
{
    enum { PASSES = 2 };
    TestMark m;
    char *err = NULL;
    TestLock *l = test_store_lock(r->store, it->t->name, it->part, "flaky", NULL, NULL, &err); /* two runs on different inputs */
    bool marked;
    if (!l) return err;
    marked = test_store_mark(r->store, it->t->name, it->part, &m);
    if (!marked && other) {
        it->flaky = true;
        test_run_utc(m.since);
        m.what = util_xstrdup(other);
        test_store_mark_set(r->store, it->t->name, it->part, &m, &err);
        *tell = test_files_format("FLAKY %s: %s. It is marked, and no result of it stands until it is repaired. Then, twice:\n"
                                  "  mvc2_test run %s --again \"fixed: <what>\"", it->label, other, it->label);
    } else if (marked) {
        bool good = !other && rec->verdict != TEST_FAIL;
        it->flaky = true;
        if (!good) m.passes = 0;
        else if (r->fixed) m.passes = strcmp(m.key, rec->key) == 0 ? m.passes + 1 : 1;
        if (good && r->fixed) snprintf(m.key, sizeof m.key, "%s", rec->key);
        if (m.passes >= PASSES) {
            it->flaky = false;
            test_store_mark_set(r->store, it->t->name, it->part, NULL, &err);
            *tell = test_files_format("  %s is no longer marked flaky: it gave the same good answer twice in a row.", it->label);
        } else {
            test_store_mark_set(r->store, it->t->name, it->part, &m, &err);
            *tell = good && r->fixed
                        ? test_files_format("  %s is still marked flaky: once more, on the same code, with --again \"fixed: <what>\".", it->label)
                        : test_files_format("  %s is marked flaky (%s), so this result does not stand.", it->label, m.what);
        }
    }
    test_mark_free(&m);
    test_store_unlock(l);
    return err;
}

/* Records what rec says already (verdict, code, seconds) with the output, as the result of the item. list: the file that says what
 * the part read, when it is one that is known by its list. *tell as in mark. */
static char *record(Run *r, const Job *j, Item *it, TestRecord *rec, TestWork *work, const char *output, size_t len, const char *list,
                    char **tell)
{
    TestInputs after = {0};
    TestRecord there;
    bool traced;
    char *path = test_files_join(work->folder, "output.txt"), *why = changed_meanwhile(r, it, &after), *other = NULL;
    if (!why && list) test_inputs_add_list(&after, list, &why);
    if (!why && !test_files_write(path, output, len)) why = util_xstrdup("its output could not be kept");
    if (!why) {
        rec->test = util_xstrdup(it->t->name);
        rec->part = util_xstrdup(it->part);
        rec->asks = util_xstrdup(it->t->asks);
        rec->version = util_xstrdup(r->version);
        rec->worktree = util_xstrdup(test_tree_root(r->tree));
        rec->command = test_registry_fill(it->t->run, "part", it->part);
        snprintf(rec->started, sizeof rec->started, "%s", j->started);
        snprintf(rec->ended, sizeof rec->ended, "%s", j->ended);
        memcpy(rec->key, after.key, sizeof rec->key);
        memcpy(rec->programs, after.programs, sizeof rec->programs);
        rec->inputs = after.v; /* the same as it->in.v, and what the list says */
        rec->ninputs = after.n;
        after.v = NULL;
        after.n = 0;
        if (test_store_find(r->store, it->t->name, it->part, rec->key, &there) || (list && test_run_stands(r, it, &there))) {
            bool known;
            other = other_answer(it, &there, rec, work->files, &known);
            if (known) {
                rec->flakes = r->flake && it->repeat;
                if (strcmp(there.key, rec->key) == 0) test_record_follow(rec, &there);
                else rec->flakes += there.flakes; /* it read other files on the same content, so that record stays */
            }
            test_record_free(&there);
        }
        /* the mark before the record when it is a new one: no moment may show the new answer without it */
        if (other) why = mark(r, it, rec, other, tell);
        traced = !why && test_store_has_trace(work->folder);
        if (!why && test_store_put(r->store, rec, work, &why)) {
            if (!other) why = mark(r, it, rec, NULL, tell);
            if (traced) test_store_tidy(r->store, it->t->name, it->part, false);
        }
        free(other);
    }
    test_inputs_free(&after);
    free(path);
    return why;
}

/* The end of a command of one part. */
static int finish_one(Run *r, Job *j)
{
    Item *it = j->items[0];
    TestRecord rec = {0};
    const char *remark = NULL;
    char *why = no_answer(j), *output = NULL, *took, *left = NULL, *tell = NULL;
    size_t len = 0;
    int code;
    if (j->ran) output = output_of(j, &len);
    if (!why) why = judge(r, j, it, &rec, &remark);
    if (!why && rec.verdict == TEST_FAIL && j->game) say_log(j);
    if (j->game && !game_folder_strip(j->game, &left) && !why) why = util_xstrdup(left);
    if (!why) {
        rec.seconds = j->seconds;
        rec.cpu = (double)j->res.cpu_ms / 1000;
        test_run_refresh(r, true);
        why = record(r, j, it, &rec, &j->work, output, len, NULL, &tell);
    }
    if (why) {
        if (output) test_run_tail(output, len);
        code = say_not_run(j, why);
        say_stopped(r, j, why, output, len);
    } else {
        if (rec.verdict == TEST_ROWS) rec.verdict = it->diffs.n ? TEST_FAIL : TEST_PASS;
        code = test_run_code(&rec);
        took = test_run_duration(rec.seconds);
        if (code && it->t->kind != TEST_KIND_MEASUREMENT) test_run_tail(output, len);
        say("%s %s in %s", code ? "FAILED" : "PASS", it->label, took);
        if (remark) say("  The game ended with 0, but its log has no \"%s\".", remark);
        test_run_say_diffs(it);
        if (code) say("  The record: mvc2_test show %s", it->label);
        if (tell) say("%s", tell);
        if (tell && util_startswith(tell, "FLAKY ")) code = TEST_EXIT_FAILED; /* a pass that cannot be trusted */
        free(took);
    }
    free(tell);
    free(left);
    free(why);
    free(output);
    test_record_free(&rec);
    return code;
}

/* The end of a command that ran several suites: a record for each one that the runner gave a line for. */
static int finish_together(Run *r, Job *j)
{
    char *all = no_answer(j), *output = NULL, *text;
    StrList lines = {0};
    size_t len = 0, passed = 0;
    double sum = 0;
    int worst = TEST_EXIT_PASS;
    if (j->ran) output = output_of(j, &len);
    if (all) {
        if (output) test_run_tail(output, len);
        worst = say_not_run(j, all);
        say_stopped(r, j, all, output, len);
        free(all);
        free(output);
        return worst;
    }
    text = proc_text(j->res.out, j->res.out_len, NULL);
    lines = util_py_splitlines(text, false);
    test_run_refresh(r, true);
    for (size_t i = 0; i < lines.n; i++) { /* the time of all suites that ran, which is what the processor time is shared out by */
        char *name = util_xstrndup(lines.v[i], strcspn(lines.v[i], ":"));
        int failures;
        double s;
        if (is_suite_line(lines.v[i]) && suite_line(lines.v[i], name, &failures, &s)) sum += s;
        free(name);
    }
    for (size_t i = 0; i < j->n; i++) {
        Item *it = j->items[i];
        TestRecord rec = {0};
        TestWork work = {0};
        int failures = 0, code = TEST_EXIT_NO_RESULT;
        size_t at = lines.n, from;
        char *why = NULL, *own = NULL, *tell = NULL, *list;
        while (at && !suite_line(lines.v[at - 1], it->part, &failures, &rec.seconds)) at--;
        if (!at || in_bad_share(&lines, it->part)) {
            why = util_xstrdup("the runner gave no result for it");
        } else if (test_store_work(r->store, &work, &why)) {
            StrBuf sb;
            sb_init(&sb);
            for (from = at - 1; from && !is_suite_line(lines.v[from - 1]);) from--;
            for (; from < at; from++) sb_printf(&sb, "%s\n", lines.v[from]);
            if (j->res.err_len) sb_puts(&sb, "\nThe standard error of all suites that ran together:\n"), sb_putn(&sb, j->res.err, j->res.err_len);
            own = sb_take(&sb);
            rec.verdict = failures ? TEST_FAIL : TEST_PASS;
            rec.code = failures ? 1 : 0;
            rec.cpu = sum > 0 ? (double)j->res.cpu_ms / 1000 * rec.seconds / sum : -1;
            list = test_registry_traced(it->t, it->part) ? test_files_format("%s/%s.txt", j->work.files, it->part) : NULL;
            why = record(r, j, it, &rec, &work, own, strlen(own), list, &tell);
            free(list);
        }
        if (why) {
            say("COULD NOT RUN %s: %s. Nothing was recorded.", it->label, why);
        } else if ((code = test_run_code(&rec)) == TEST_EXIT_PASS) {
            passed++;
        } else {
            test_run_tail(own, strlen(own));
            say("FAILED %s\n  The record: mvc2_test show %s", it->label, it->label);
        }
        if (!why && tell) say("%s", tell);
        if (!why && tell && util_startswith(tell, "FLAKY ") && code < TEST_EXIT_FAILED) code = TEST_EXIT_FAILED;
        free(tell);
        if (code > worst) worst = code;
        free(own);
        free(why);
        test_record_free(&rec);
        test_store_work_end(&work);
    }
    if (worst == TEST_EXIT_NO_RESULT) test_run_tail(output, len);
    all = test_run_duration(j->seconds);
    say("%s: %zu of %zu parts passed, in %s", j->items[0]->t->name, passed, j->n, all);
    free(all);
    free(text);
    free(output);
    strlist_free(&lines);
    return worst;
}

/* ---- the locks ---- */

static void say_waiting(void *ctx)
{
    say("%s: another run of it on the same inputs is under way; waiting for its result.", (const char *)ctx);
}

/* What came of an item that was looked at again under its lock, when it need not run: a code; -1 when it is still due. */
static int settled(const Item *it)
{
    int code = -1;
    if (it->state == ITEM_STANDS) {
        code = test_run_code(&it->rec);
        say("%s %s: another run has just answered it", code ? "FAILED" : "PASS", it->label);
        test_run_say_diffs(it);
    } else if (it->state != ITEM_DUE) {
        code = it->state == ITEM_UNKNOWN ? TEST_EXIT_NO_RESULT : TEST_EXIT_REFUSED;
        say("%s %s: %s", code == TEST_EXIT_REFUSED ? "REFUSED" : "COULD NOT RUN", it->label, it->why);
    }
    return code;
}

typedef enum { CLAIM_READY, CLAIM_SETTLED, CLAIM_BUSY } Claim;

/* Takes the lock of an item that was due when it was looked at, and looks again: while it waited, another run may have
 * answered it, and the tree may have changed. wait false: BUSY when another process has it. */
static Claim claim(Run *r, Item *it, bool wait, TestLock **lock, int *code)
{
    for (;;) {
        char key[65], *err = NULL;
        memcpy(key, it->in.key, sizeof key);
        *lock = wait ? test_store_lock(r->store, it->t->name, it->part, key, say_waiting, it->label, &err)
                     : test_store_try_lock(r->store, it->t->name, it->part, key, &err);
        if (!*lock && !err) return CLAIM_BUSY;
        if (!*lock) {
            say("COULD NOT RUN %s: %s", it->label, err);
            free(err);
            *code = TEST_EXIT_NO_RESULT;
            return CLAIM_SETTLED;
        }
        test_run_refresh(r, false);
        test_run_look(r, it);
        *code = settled(it);
        if (*code < 0 && strcmp(key, it->in.key) == 0) return CLAIM_READY;
        test_store_unlock(*lock);
        if (*code >= 0) return CLAIM_SETTLED; /* else: other inputs, another lock */
    }
}

/* ---- one command for all ---- */

static int run_together(Run *r, Item **l, size_t n)
{
    int worst = TEST_EXIT_PASS, code;
    bool *done = util_xcalloc(n, sizeof *done);
    for (;;) { /* the parts of one runner at a time; twice only when their inputs change while it waits */
        const TestDef *t = l[0]->t;
        const char *runner = NULL;
        Job j = {.items = util_xcalloc(n, sizeof *j.items), .locks = util_xcalloc(n, sizeof *j.locks)};
        VEC(size_t) mine = {0};
        TestLock **locks = util_xcalloc(n, sizeof *locks);
        for (size_t i = 0; i < n; i++) { /* every process takes them in this order, so none waits for another in a ring */
            const char *own = test_registry_runner(t, l[i]->part);
            char *err = NULL;
            if (done[i] || (runner && strcmp(own, runner) != 0)) continue;
            runner = own;
            locks[i] = test_store_lock(r->store, t->name, l[i]->part, l[i]->in.key, say_waiting, l[i]->label, &err);
            if (locks[i]) {
                VEC_PUSH(&mine, i);
                continue;
            }
            say("COULD NOT RUN %s: %s", l[i]->label, err);
            free(err);
            done[i] = true;
            worst = TEST_EXIT_NO_RESULT;
        }
        if (runner) test_run_refresh(r, false);
        for (size_t k = 0; k < mine.n; k++) {
            size_t i = mine.v[k];
            char key[65];
            memcpy(key, l[i]->in.key, sizeof key);
            test_run_look(r, l[i]);
            code = settled(l[i]);
            if (code < 0 && strcmp(key, l[i]->in.key) == 0) {
                j.items[j.n] = l[i];
                j.locks[j.n++] = locks[i];
                done[i] = true;
                continue;
            }
            test_store_unlock(locks[i]);
            if (code >= 0) done[i] = true;
            if (code > worst) worst = code;
        }
        VEC_FREE(&mine);
        free(locks);
        if (j.n) {
            if (job_begin(r, &j)) {
                WaitForSingleObject(j.thread, INFINITE);
                code = finish_together(r, &j);
                job_end(&j);
            } else {
                code = TEST_EXIT_NO_RESULT;
            }
            if (code > worst) worst = code;
        } else {
            free(j.items);
            free(j.locks);
        }
        if (!runner) break;
    }
    free(done);
    return worst;
}

/* ---- side by side ---- */

/* How long a part is among those of its test: a character by its jobs, any other by its usual time. */
static double length_of(Run *r, const Item *it)
{
    TestUsual u;
    if (it->t->kind == TEST_KIND_MEASUREMENT) return (double)test_rows_jobs(test_registry_char(it->part), test_tree_root(r->tree));
    return test_store_usual(r->store, it->t->name, it->part, &u) ? u.clock : -1;
}

int test_run_parts(Run *r, Item **l, size_t n)
{
    enum { MOST = MAXIMUM_WAIT_OBJECTS };
    const TestDef *t = l[0]->t;
    size_t jobs = t->jobs > MOST ? MOST : (size_t)t->jobs, running = 0, left = n;
    Item **order;
    double *length;
    Job **job; /* each stays where it is while its thread runs */
    bool wait = false;
    int worst = TEST_EXIT_PASS, code;
    if (t->together) return run_together(r, l, n);
    order = util_xcalloc(n, sizeof *order);
    length = util_xcalloc(n, sizeof *length);
    job = util_xcalloc(jobs, sizeof *job);
    for (size_t i = 0; i < n; i++) { /* the longest first; equal ones as they are listed */
        double s = jobs > 1 ? length_of(r, l[i]) : 0;
        size_t k = i;
        for (; k && length[k - 1] < s; k--) length[k] = length[k - 1], order[k] = order[k - 1];
        length[k] = s;
        order[k] = l[i];
    }
    while (left || running) {
        HANDLE ends[MOST];
        size_t at = 0;
        for (size_t i = 0; i < n && running < jobs; i++) { /* those that no other process has */
            Job *j;
            TestLock *lock;
            Claim c;
            if (!order[i]) continue;
            c = claim(r, order[i], wait, &lock, &code);
            wait = false;
            if (c == CLAIM_BUSY) continue;
            if (c == CLAIM_READY) {
                j = util_xcalloc(1, sizeof *j);
                j->items = util_xcalloc(1, sizeof *j->items);
                j->locks = util_xcalloc(1, sizeof *j->locks);
                j->items[0] = order[i];
                j->locks[0] = lock;
                j->n = 1;
                if (job_begin(r, j)) {
                    job[running++] = j;
                } else {
                    free(j);
                    code = TEST_EXIT_NO_RESULT;
                }
            }
            if (code > worst) worst = code;
            order[i] = NULL;
            left--;
        }
        if (!running) { /* others have all that is left: wait for one of them */
            wait = true;
            continue;
        }
        for (size_t i = 0; i < running; i++) ends[i] = job[i]->thread;
        at = WaitForMultipleObjects((DWORD)running, ends, FALSE, left ? 1000 : INFINITE);
        if (at >= running) continue; /* a part that another process had may be free by now */
        code = finish_one(r, job[at]);
        if (code > worst) worst = code;
        job_end(job[at]);
        free(job[at]);
        job[at] = job[--running];
    }
    free(order);
    free(length);
    free(job);
    return worst;
}
