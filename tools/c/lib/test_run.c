/* test_run: see test_run.h. */
#include "test_run.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "game_run.h"
#include "netplay_test.h"
#include "proc.h"
#include "test_files.h"
#include "test_inputs.h"
#include "test_store.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define TAIL_LINES 15 /* of the output, shown when a run did not pass */
#define say test_run_say
#define complain test_run_complain
#define moment test_run_moment
#define utc_now test_run_utc
#define say_tail test_run_tail

typedef enum { ITEM_STANDS, ITEM_DUE, ITEM_STALE, ITEM_UNKNOWN } ItemState;

/* One part of one test, and how it stands. */
typedef struct {
    const TestDef *t;
    const char *part;
    char *label; /* "test/part", or "test" for a test of one part */
    ItemState state;
    char *why;   /* not ITEM_STANDS: why not */
    TestInputs in;
    TestRecord rec; /* ITEM_STANDS */
} Item;
typedef VEC(Item) Items;

typedef struct {
    TestTree *tree;
    TestStore *store;
    TestDef *defs;
    size_t ndefs;
    char *version;
    StrList commands; /* what the refusals said would help */
} Run;

void test_run_say(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    puts(sb.s);
    fflush(stdout);
    sb_free(&sb);
}

int test_run_complain(int code, const char *what)
{
    fflush(stdout);
    fprintf(stderr, "mvc2_test: %s\n", what);
    return code;
}

/* ---- texts ---- */

static char *duration(double s)
{
    if (s < 90) return test_files_format("%d s", s < 1 ? 1 : (int)(s + 0.5));
    return test_files_format("%d min", (int)(s / 60 + 0.5));
}

char *test_run_moment(const char *utc)
{
    SYSTEMTIME t = {0}, local, now;
    FILETIME a, b;
    int y, mo, d, h, mi;
    ULARGE_INTEGER x, z;
    if (sscanf(utc, "%d-%d-%d %d:%d", &y, &mo, &d, &h, &mi) != 5) return util_xstrdup(utc);
    t.wYear = (WORD)y, t.wMonth = (WORD)mo, t.wDay = (WORD)d, t.wHour = (WORD)h, t.wMinute = (WORD)mi;
    if (!SystemTimeToTzSpecificLocalTime(NULL, &t, &local)) return util_xstrdup(utc);
    GetLocalTime(&now);
    h = local.wHour, mi = local.wMinute;
    y = local.wYear, mo = local.wMonth, d = local.wDay;
    local.wHour = now.wHour = 12;
    local.wMinute = now.wMinute = local.wSecond = now.wSecond = local.wMilliseconds = now.wMilliseconds = 0;
    SystemTimeToFileTime(&local, &a);
    SystemTimeToFileTime(&now, &b);
    x.LowPart = a.dwLowDateTime, x.HighPart = a.dwHighDateTime;
    z.LowPart = b.dwLowDateTime, z.HighPart = b.dwHighDateTime;
    if (x.QuadPart == z.QuadPart) return test_files_format("%02d:%02d today", h, mi);
    if (z.QuadPart > x.QuadPart && z.QuadPart - x.QuadPart == 864000000000ULL)
        return test_files_format("%02d:%02d yesterday", h, mi);
    return test_files_format("on %04d-%02d-%02d", y, mo, d);
}

void test_run_utc(char out[32])
{
    SYSTEMTIME t;
    GetSystemTime(&t);
    snprintf(out, 32, "%04u-%02u-%02u %02u:%02u:%02u.%03u", (unsigned)t.wYear % 10000u, (unsigned)t.wMonth % 100u,
             (unsigned)t.wDay % 100u, (unsigned)t.wHour % 100u, (unsigned)t.wMinute % 100u, (unsigned)t.wSecond % 100u,
             (unsigned)t.wMilliseconds % 1000u);
}

/* ---- how a part stands ---- */

/* The reasons of a refusal, one a line; its commands are kept for the end. */
static char *reasons_of(Run *r, const char *stale)
{
    const char *end = strstr(stale, "\n\n");
    StrList lines = util_py_split(end + 2, "\n");
    for (size_t i = 0; i < lines.n; i++) {
        bool known = false;
        for (size_t k = 0; k < r->commands.n; k++) known |= strcmp(r->commands.v[k], lines.v[i]) == 0;
        if (!known) strlist_push(&r->commands, lines.v[i]);
    }
    strlist_free(&lines);
    return util_xstrndup(stale, (size_t)(end - stale));
}

static void look_again(Item *it)
{
    free(it->why);
    it->why = NULL;
    test_inputs_free(&it->in);
    test_record_free(&it->rec);
}

/* Works out the item's state from the tree, the builds and the store as they are. */
static void look(Run *r, Item *it)
{
    const char *test = it->t->name;
    char *err = NULL;
    TestRecord last;
    look_again(it);
    if (!test_inputs_of(r->tree, it->t, it->part, &it->in, &err)) {
        it->state = ITEM_UNKNOWN;
        it->why = err;
    } else if (it->in.stale) {
        it->state = ITEM_STALE;
        it->why = reasons_of(r, it->in.stale);
    } else if (test_store_find(r->store, test, it->part, it->in.key, &it->rec)) {
        it->state = ITEM_STANDS;
    } else {
        it->state = ITEM_DUE;
        if (test_store_last(r->store, test, it->part, &last)) {
            char *diff = test_inputs_diff(last.inputs, last.ninputs, it->in.v, it->in.n);
            it->why = test_files_format("%s since %s", diff ? diff : "something changed", last.version);
            free(diff);
            test_record_free(&last);
        } else {
            it->why = util_xstrdup("no result yet");
        }
    }
}

static void add_item(Items *l, const TestDef *t, const char *part)
{
    Item it = {.t = t, .part = part};
    for (size_t i = 0; i < l->n; i++)
        if (l->v[i].t == t && strcmp(l->v[i].part, part) == 0) return;
    it.label = t->whole ? util_xstrdup(t->name) : test_files_format("%s/%s", t->name, part);
    VEC_PUSH(l, it);
}

static void add_test(Items *l, const TestDef *t)
{
    for (size_t i = 0; i < t->parts.n; i++) add_item(l, t, t->parts.v[i]);
}

static void free_items(Items *l)
{
    for (size_t i = 0; i < l->n; i++) {
        look_again(&l->v[i]);
        free(l->v[i].label);
    }
    VEC_FREE(l);
}

/* "<test>" or "<test>/<part>,<part>". A usage error is told and gives false. */
static bool add_target(Run *r, Items *l, const char *target)
{
    size_t n = strcspn(target, "/");
    char *name = util_xstrndup(target, n), *msg = NULL;
    const TestDef *t = test_registry_find(r->defs, r->ndefs, name);
    if (!t) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "there is no test \"%s\" in %s", name, TEST_REGISTRY_FOLDER);
        for (size_t i = 0; i < r->ndefs; i++) sb_printf(&sb, "%s%s", i ? ", " : ": there are ", r->defs[i].name);
        msg = sb_take(&sb);
    } else if (!target[n]) {
        add_test(l, t);
    } else {
        StrList parts = util_py_split(target + n + 1, ",");
        for (size_t i = 0; i < parts.n && !msg; i++) {
            size_t k = 0;
            while (k < t->parts.n && strcmp(t->parts.v[k], parts.v[i]) != 0) k++;
            if (k < t->parts.n) add_item(l, t, t->parts.v[k]);
            else msg = test_files_format("the test %s has no part \"%s\"", name, parts.v[i]);
        }
        strlist_free(&parts);
    }
    if (msg) complain(0, msg);
    free(name);
    if (!msg) return true;
    free(msg);
    return false;
}

static void say_commands(Run *r)
{
    if (!r->commands.n) return;
    say("With C:\\msys64\\mingw32\\bin first on the PATH, from %s:", test_tree_root(r->tree));
    for (size_t i = 0; i < r->commands.n; i++) say("  %s", r->commands.v[i]);
}

/* ---- need ---- */

/* The usual time of the parts, as "about 10 s", with what is not known. */
static char *expected(double seconds, size_t untimed, size_t n)
{
    char *s, *out;
    if (untimed == n) return util_xstrdup("time not known yet");
    s = duration(seconds);
    out = untimed ? test_files_format("about %s, and %zu never timed", s, untimed) : test_files_format("about %s", s);
    free(s);
    return out;
}

static int need(Run *r, bool merge)
{
    Items l = {0};
    size_t due = 0, stand = 0, untimed = 0, later = 0, later_untimed = 0, width = 0, unknown = 0;
    double seconds = 0, later_seconds = 0;
    StrList failed = {0};
    char *time;
    for (size_t i = 0; i < r->ndefs; i++)
        if (r->defs[i].when != TEST_WHEN_RELEASE) add_test(&l, &r->defs[i]);
    for (size_t i = 0; i < l.n; i++) {
        look(r, &l.v[i]);
        if (l.v[i].state != ITEM_STANDS && (merge || l.v[i].t->when == TEST_WHEN_CHANGE) && strlen(l.v[i].label) > width)
            width = strlen(l.v[i].label);
    }
    for (size_t i = 0; i < l.n; i++) {
        Item *it = &l.v[i];
        double s;
        if (it->state == ITEM_STANDS) {
            stand++;
            if (it->rec.verdict == TEST_FAIL) strlist_push(&failed, it->label);
            continue;
        }
        s = test_store_seconds(r->store, it->t->name, it->part);
        if (!merge && it->t->when != TEST_WHEN_CHANGE) {
            later++;
            if (s < 0) later_untimed++;
            else later_seconds += s;
            continue;
        }
        due++;
        if (it->state == ITEM_UNKNOWN) unknown++;
        if (s < 0) untimed++;
        else seconds += s;
        time = expected(s, s < 0, 1);
        say("%-*s  %.*s  %s", (int)width, it->label, (int)strcspn(it->why, "\n"), it->why, time);
        free(time);
    }
    if (!r->ndefs) {
        say("No tests are registered in %s.", TEST_REGISTRY_FOLDER);
    } else {
        StrBuf sb;
        sb_init(&sb);
        time = expected(seconds, untimed, due);
        if (due) sb_printf(&sb, "%zu part%s to run, %s. ", due, due == 1 ? "" : "s", time);
        else sb_puts(&sb, "Nothing to run. ");
        free(time);
        sb_printf(&sb, "%zu part%s", stand, stand == 1 ? " stands" : "s stand");
        if (failed.n) {
            char *names = strlist_join(&failed, ", ");
            sb_printf(&sb, ", of which %zu failed: %s", failed.n, names);
            free(names);
        }
        say("%s.", sb.s);
        sb_free(&sb);
        if (later) {
            time = expected(later_seconds, later_untimed, later);
            say("Before a merge: %zu more part%s, %s (need --merge)", later, later == 1 ? "" : "s", time);
            free(time);
        }
    }
    say_commands(r);
    strlist_free(&failed);
    free_items(&l);
    return unknown ? complain(TEST_EXIT_NO_RESULT, "some inputs could not be told, so whether those parts stand is not known")
                   : TEST_EXIT_PASS;
}

/* ---- one run ---- */

StrList test_run_settings(const TestDef *t)
{
    StrList l = {0};
    strlist_push(&l, "MVC2_TEST_RUN=1");
    if (test_registry_uses_game(t)) game_run_settings(&l, t->needs != NULL);
    return l;
}

/* The command of a part, its placeholders replaced; its program with its full path when it is the repository's. */
static StrList command_of(const Run *r, const Item *it, const char *out)
{
    const char *root = test_tree_root(r->tree);
    StrList words = test_registry_words(it->t->run);
    for (size_t i = 0; i < words.n; i++) {
        char *a = test_registry_fill(words.v[i], "part", it->part), *b = test_registry_fill(a, "root", root);
        free(words.v[i]);
        words.v[i] = test_registry_fill(b, "out", out);
        free(a);
        free(b);
    }
    if (words.n) {
        char *w = words.v[0], *path = NULL, *full;
        if (test_inputs_is_tool(root, w)) path = test_files_format("%s/%s.exe", TEST_TOOLS, w);
        else if (strpbrk(w, "/\\") && !strchr(w, ':') && w[0] != '/' && w[0] != '\\') path = util_xstrdup(w);
        if (path) {
            full = test_files_join(root, path);
            words.v[0] = test_files_native(full);
            free(full);
            free(path);
            free(w);
        }
    }
    return words;
}

void test_run_tail(const char *text, size_t len)
{
    size_t from = len, lines = 0;
    while (len && (text[len - 1] == '\n' || text[len - 1] == '\r')) len--;
    for (from = len; from && (text[from - 1] != '\n' || ++lines < TAIL_LINES); from--) continue;
    if (len > from) say("%.*s", (int)(len - from), text + from);
}

/* Starts the command and reads its answer: PASS or FAIL, or a reason (malloc'ed) why it gave none. */
static char *start(Run *r, const Item *it, TestWork *work, TestRecord *rec, char **output, size_t *output_len)
{
    char *out = test_files_native(work->files), *path = NULL, *err = NULL, *why = NULL, *cwd, *text;
    StrList words = command_of(r, it, out), set = test_run_settings(it->t), env = game_run_environment(&set);
    ProcOptions opt = {0};
    ProcResult res = {0};
    double t0;
    cwd = test_files_native(test_tree_root(r->tree));
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    opt.cwd = cwd;
    opt.kill_tree_on_close = true;
    rec->command = test_registry_fill(it->t->run, "part", it->part);
    utc_now(rec->started);
    t0 = np_time();
    if (!proc_run((const char *const *)words.v, words.n, &opt, &res, &err, NULL)) {
        why = test_files_format("it could not be started: %s", err ? err : "?");
    } else {
        StrBuf sb;
        rec->seconds = np_time() - t0;
        utc_now(rec->ended);
        sb_init(&sb);
        sb_putn(&sb, res.out, res.out_len);
        sb_putn(&sb, res.err, res.err_len);
        *output_len = sb.len;
        *output = sb.s;
        rec->code = res.code;
        rec->verdict = res.code == 0 ? TEST_PASS : TEST_FAIL;
        path = test_files_join(work->files, "not-run");
        if (test_files_state(path) != TEST_FILES_NONE) {
            text = test_files_read_text(path);
            if (text) text[strcspn(text, "\n")] = '\0';
            why = test_files_format("it says that it could not do its work%s%s", text && *text ? ": " : "", text ? text : "");
            free(text);
        } else if (res.code != 0 && res.code != 1) {
            why = test_files_format("it ended with %d (0x%x), which is no verdict", res.code, (unsigned)res.code);
        } else {
            free(path);
            path = test_files_join(work->folder, "output.txt");
            if (!test_files_write(path, *output, *output_len)) why = util_xstrdup("its output could not be kept");
        }
        proc_result_free(&res);
    }
    free(err);
    free(path);
    free(out);
    free(cwd);
    strlist_free(&words);
    strlist_free(&set);
    strlist_free(&env);
    return why;
}

static void say_waiting(void *ctx)
{
    say("%s: another run of it on the same inputs is under way; waiting for its result.", (const char *)ctx);
}

/* Runs an item that is due and holds its lock. The exit code. */
static int run_locked(Run *r, Item *it)
{
    TestWork work;
    TestRecord rec = {0};
    TestInputs after = {0};
    char *err = NULL, *why = NULL, *output = NULL, *took;
    size_t output_len = 0;
    int code;
    if (!test_store_work(r->store, &work, &err)) {
        say("COULD NOT RUN %s: %s", it->label, err);
        free(err);
        return TEST_EXIT_NO_RESULT;
    }
    say("running %s", it->label);
    why = start(r, it, &work, &rec, &output, &output_len);
    if (!why) { /* the same inputs after its end, or the result belongs to neither */
        test_tree_refresh(r->tree, true);
        if (!test_inputs_of(r->tree, it->t, it->part, &after, &err)) {
            why = test_files_format("its inputs can no longer be told: %s", err);
        } else if (strcmp(after.key, it->in.key) != 0) {
            char *diff = test_inputs_diff(it->in.v, it->in.n, after.v, after.n);
            why = test_files_format("while it ran, %s", diff ? diff : "something changed");
            free(diff);
        } else if (strcmp(after.programs, it->in.programs) != 0) {
            why = util_xstrdup("while it ran, a program it uses was replaced");
        }
    }
    if (!why) {
        rec.test = util_xstrdup(it->t->name);
        rec.part = util_xstrdup(it->part);
        rec.asks = util_xstrdup(it->t->asks);
        rec.version = util_xstrdup(r->version);
        rec.worktree = util_xstrdup(test_tree_root(r->tree));
        memcpy(rec.key, it->in.key, sizeof rec.key);
        memcpy(rec.programs, it->in.programs, sizeof rec.programs);
        rec.inputs = after.v; /* the same as it->in.v */
        rec.ninputs = after.n;
        after.v = NULL;
        after.n = 0;
        if (!test_store_put(r->store, &rec, &work, &err)) why = util_xstrdup(err);
    }
    if (why) {
        if (output) say_tail(output, output_len);
        say("COULD NOT RUN %s: %s. Nothing was recorded.", it->label, why);
        code = TEST_EXIT_NO_RESULT;
    } else {
        took = duration(rec.seconds);
        code = rec.verdict == TEST_PASS ? TEST_EXIT_PASS : TEST_EXIT_FAILED;
        if (code) say_tail(output, output_len);
        say("%s %s in %s", code ? "FAILED" : "PASS", it->label, took);
        if (code) say("  The record: mvc2_test show %s", it->label);
        free(took);
    }
    free(why);
    free(err);
    free(output);
    test_inputs_free(&after);
    test_record_free(&rec);
    test_store_work_end(&work);
    return code;
}

static int say_refused(const Item *it)
{
    if (it->state == ITEM_UNKNOWN) {
        say("COULD NOT RUN %s: %s", it->label, it->why);
        return TEST_EXIT_NO_RESULT;
    }
    say("REFUSED %s: %s", it->label, it->why);
    return TEST_EXIT_REFUSED;
}

static int code_of(const TestRecord *rec)
{
    return rec->verdict == TEST_PASS ? TEST_EXIT_PASS : TEST_EXIT_FAILED;
}

/* Runs an item that was due when it was looked at. Its inputs are taken again once its lock is held: while it waited,
 * another run may have answered it, and the tree may have changed. */
static int run_item(Run *r, Item *it)
{
    if (it->t->kind == TEST_KIND_MEASUREMENT || strstr(it->t->run, "{dist}")) {
        say("COULD NOT RUN %s: %s", it->label,
            it->t->kind == TEST_KIND_MEASUREMENT ? "mvc2_test does not judge measurements yet"
                                                 : "mvc2_test makes no run folder ({dist}) yet");
        return TEST_EXIT_NO_RESULT;
    }
    for (;;) {
        char key[65], *err = NULL;
        TestLock *lock;
        int code = -1;
        memcpy(key, it->in.key, sizeof key);
        lock = test_store_lock(r->store, it->t->name, it->part, key, say_waiting, it->label, &err);
        if (!lock) {
            say("COULD NOT RUN %s: %s", it->label, err);
            free(err);
            return TEST_EXIT_NO_RESULT;
        }
        test_tree_refresh(r->tree, false);
        look(r, it);
        if (it->state == ITEM_STANDS) {
            code = code_of(&it->rec);
            say("%s %s: another run has just answered it", code ? "FAILED" : "PASS", it->label);
        } else if (it->state != ITEM_DUE) {
            code = say_refused(it);
        } else if (strcmp(key, it->in.key) == 0) {
            code = run_locked(r, it);
        }
        test_store_unlock(lock);
        if (code >= 0) return code; /* else: other inputs, another lock */
    }
}

/* ---- run ---- */

/* When and on which version the parts of a test ran that stand: one group a version, the newest first. */
static void say_when(const Items *l, const TestDef *t)
{
    StrList versions = {0};
    for (;;) { /* the newest one of a version not told yet */
        const Item *best = NULL;
        size_t n = 0;
        StrBuf sb;
        char *when;
        for (size_t i = 0; i < l->n; i++) {
            bool told = l->v[i].t != t || l->v[i].state != ITEM_STANDS;
            for (size_t k = 0; k < versions.n && !told; k++) told = strcmp(versions.v[k], l->v[i].rec.version) == 0;
            if (!told && (!best || strcmp(l->v[i].rec.ended, best->rec.ended) > 0)) best = &l->v[i];
        }
        if (!best) break;
        strlist_push(&versions, best->rec.version);
        sb_init(&sb);
        for (size_t i = 0; i < l->n; i++) {
            if (l->v[i].t != t || l->v[i].state != ITEM_STANDS || strcmp(l->v[i].rec.version, best->rec.version) != 0) continue;
            if (n++ < 4) sb_printf(&sb, "%s%s", n > 1 ? ", " : "", l->v[i].part);
        }
        when = moment(best->rec.ended);
        if (t->whole) say("  It ran %s on %s.", when, best->rec.version);
        else if (n > 4) say("  %zu parts ran on %s, the last %s.", n, best->rec.version, when);
        else say("  %s ran %s on %s.", sb.s, when, best->rec.version);
        free(when);
        sb_free(&sb);
    }
    strlist_free(&versions);
}

/* The answer for the parts of one test that stand. */
static int say_stands(const Items *l, const TestDef *t)
{
    size_t n = 0, asked = 0, passed = 0;
    StrBuf failed;
    sb_init(&failed);
    for (size_t i = 0; i < l->n; i++) {
        const Item *it = &l->v[i];
        if (it->t != t) continue;
        asked++;
        if (it->state != ITEM_STANDS) continue;
        n++;
        if (it->rec.verdict == TEST_PASS) passed++;
        else sb_printf(&failed, "%s%s", failed.len ? ", " : "", it->label);
    }
    if (n) {
        if (failed.len)
            say("STANDS: %zu of %zu parts passed, %s FAILED, and nothing they read has changed.", passed, asked, failed.s);
        else if (t->whole) say("STANDS: %s passed and nothing it read has changed.", t->name);
        else say("STANDS: %zu of %zu parts passed and nothing they read has changed.", passed, asked);
        say_when(l, t);
        say("  %s: mvc2_test show %s", t->kind == TEST_KIND_MEASUREMENT ? "Rows" : "The record", t->name);
        if (n == asked) say("Nothing was run. To run it anyway: --again \"<reason>\"");
    }
    sb_free(&failed);
    return passed < n ? TEST_EXIT_FAILED : TEST_EXIT_PASS;
}

static int run(Run *r, const TestRunOptions *o)
{
    Items l = {0};
    int worst = TEST_EXIT_PASS;
    bool named = o->ntargets > 0;
    for (size_t i = 0; i < o->ntargets; i++)
        if (!add_target(r, &l, o->targets[i])) {
            free_items(&l);
            return TEST_EXIT_USAGE;
        }
    for (size_t i = 0; i < r->ndefs; i++)
        if (o->all || (o->needed && (r->defs[i].when == TEST_WHEN_CHANGE || (o->merge && r->defs[i].when == TEST_WHEN_MERGE))))
            add_test(&l, &r->defs[i]);
    for (size_t i = 0; i < l.n; i++) look(r, &l.v[i]);
    for (size_t i = 0; i < l.n; i++) {
        bool first = i == 0 || l.v[i].t != l.v[i - 1].t;
        int code = TEST_EXIT_PASS;
        if (first && named) code = say_stands(&l, l.v[i].t);
        else if (l.v[i].state == ITEM_STANDS) code = code_of(&l.v[i].rec);
        if (code > worst) worst = code;
    }
    if (!named) { /* a list of its own: only what failed is worth a line */
        size_t stand = 0;
        for (size_t i = 0; i < l.n; i++) {
            if (l.v[i].state != ITEM_STANDS) continue;
            stand++;
            if (code_of(&l.v[i].rec)) say("STANDS: %s FAILED, and nothing it read has changed.", l.v[i].label);
        }
        say("%zu of %zu parts stand.", stand, l.n);
    }
    for (size_t i = 0; i < l.n; i++) {
        int code;
        if (l.v[i].state == ITEM_STANDS) continue;
        code = l.v[i].state == ITEM_DUE ? run_item(r, &l.v[i]) : say_refused(&l.v[i]);
        if (code > worst) worst = code;
    }
    say_commands(r);
    free_items(&l);
    return worst;
}

/* ---- show ---- */

static int show(Run *r, const TestRunOptions *o)
{
    Items l = {0};
    bool all = true;
    for (size_t i = 0; i < o->ntargets; i++)
        if (!add_target(r, &l, o->targets[i])) {
            free_items(&l);
            return TEST_EXIT_USAGE;
        }
    for (size_t i = 0; i < l.n; i++) {
        Item *it = &l.v[i];
        TestRecord last;
        const TestRecord *rec = &it->rec;
        look(r, it);
        if (it->state != ITEM_STANDS) {
            if (!test_store_last(r->store, it->t->name, it->part, &last)) {
                say("%s: no result is recorded.", it->label);
                all = false;
                continue;
            }
            rec = &last;
        }
        if (l.n > 1) {
            char *when = moment(rec->ended);
            say("%s  %s  ran %s on %s  key %.12s%s%s", it->label, rec->verdict == TEST_PASS ? "PASS" : "FAILED", when,
                rec->version, rec->key, it->state == ITEM_STANDS ? "" : "  no longer stands: ", it->why ? it->why : "");
            free(when);
        } else {
            char *path = test_files_join(rec->folder, "report.md"), *text = test_files_read_text(path);
            if (it->state == ITEM_STANDS) say("This result stands.\n");
            else say("This result no longer stands: %s\n", it->why);
            if (text) say("%s", text);
            say("folder: %s", rec->folder);
            free(path);
            free(text);
        }
        if (it->state != ITEM_STANDS) test_record_free(&last);
    }
    free_items(&l);
    return all ? TEST_EXIT_PASS : TEST_EXIT_NO_RESULT;
}

/* ---- the queue ---- */

static void pass_on(void *ctx, int stream, const char *data, size_t len)
{
    FILE *f = stream == 1 ? stdout : stderr;
    (void)ctx;
    fwrite(data, 1, len, f);
    fflush(f);
}

int test_run_queued(const char *queue, const StrList *args, bool alone, char **err)
{
    StrList words = test_registry_words(queue);
    ProcOptions opt = {.kill_tree_on_close = true, .on_output = pass_on};
    ProcResult res = {0};
    wchar_t self[32768];
    char *me, *why = NULL;
    int code = TEST_EXIT_NO_RESULT;
    GetModuleFileNameW(NULL, self, N(self));
    me = test_files_utf8(self);
    if (alone) strlist_push(&words, "--all");
    strlist_push(&words, me);
    for (size_t i = 0; i < args->n; i++) strlist_push(&words, args->v[i]);
    fflush(stdout);
    if (!proc_run((const char *const *)words.v, words.n, &opt, &res, &why, NULL)) {
        *err = test_files_format("the queue (%s) could not be started: %s", queue, why ? why : "?");
    } else {
        if (res.code < TEST_EXIT_PASS || res.code > TEST_EXIT_NO_RESULT)
            *err = test_files_format("the queue (%s) ended with %d", queue, res.code);
        else code = res.code;
        proc_result_free(&res);
    }
    free(why);
    free(me);
    strlist_free(&words);
    return code;
}

/* ---- the program ---- */

int test_run_main(const TestRunOptions *o)
{
    Run r = {0};
    char *err = NULL, *path = test_files_join(o->root, "VERSION");
    int code;
    /* what it starts inherits this: the user's own programs come first */
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    r.version = test_files_read_text(path);
    free(path);
    if (r.version) r.version[strcspn(r.version, "\r\n")] = '\0';
    if (!r.version || !*r.version) {
        code = complain(TEST_EXIT_NO_RESULT, "the repository has no VERSION that can be read");
    } else if (!test_registry_load(o->root, &r.defs, &r.ndefs, &err) || !test_store_open(o->root, &r.store, &err)) {
        code = complain(TEST_EXIT_NO_RESULT, err);
    } else {
        char *memory = test_store_memory(r.store, o->root);
        r.tree = test_tree_open(o->root, memory);
        free(memory);
        code = o->command == TEST_COMMAND_NEED ? need(&r, o->merge) : o->command == TEST_COMMAND_RUN ? run(&r, o) : show(&r, o);
    }
    test_tree_close(r.tree);
    test_store_close(r.store);
    test_registry_free(r.defs, r.ndefs);
    strlist_free(&r.commands);
    free(r.version);
    free(err);
    return code;
}
