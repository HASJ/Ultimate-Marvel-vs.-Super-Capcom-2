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
#include "test_rows.h"
#include "test_run_priv.h"
#include "test_store.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define QUEUE_FROM_S 10 /* a test whose due parts take this long goes through the PC's queue */
#define ASKED "UMVSC2_TEST_ASKED" /* test_run_asked, for the queue's slot */
#define TAIL_LINES 15 /* of the output, shown when a run did not pass */
#define say test_run_say
#define complain test_run_complain
#define moment test_run_moment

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

char *test_run_duration(double s)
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

static void add_command(Run *r, const char *command)
{
    for (size_t k = 0; k < r->commands.n; k++)
        if (strcmp(r->commands.v[k], command) == 0) return;
    strlist_push(&r->commands, command);
}

/* The reasons of a refusal, one a line; its commands are kept for the end. */
static char *reasons_of(Run *r, const char *stale)
{
    const char *end = strstr(stale, "\n\n");
    StrList lines = util_py_split(end + 2, "\n");
    for (size_t i = 0; i < lines.n; i++) add_command(r, lines.v[i]);
    strlist_free(&lines);
    return util_xstrndup(stale, (size_t)(end - stale));
}

void test_run_look_end(Item *it)
{
    strlist_free(&it->diffs);
    free(it->why);
    it->why = NULL;
    it->repeat = it->flaky = false;
    it->flakes = 0;
    test_inputs_free(&it->in);
    test_record_free(&it->rec);
}

/* Have all parts of the test the same inputs? */
static bool alike(const TestDef *t)
{
    bool own = strstr(t->run, "{part}") || t->teams.n || t->loud.n || t->passes.n;
    for (size_t i = 0; i < t->reads.n; i++) own |= strstr(t->reads.v[i], "{part}") != NULL;
    return !own;
}

void test_run_refresh(Run *r, bool ran)
{
    test_tree_refresh(r->tree, ran);
    for (size_t i = 0; i < N(r->same); i++) {
        test_inputs_free(&r->same[i].in);
        r->same[i].t = NULL;
    }
}

bool test_run_inputs(Run *r, const Item *it, TestInputs *out, char **err)
{
    const char *runner = test_registry_traced(it->t, it->part) ? test_registry_runner(it->t, it->part) : "";
    size_t k = 0;
    if (it->t->parts.n < 2 || !alike(it->t)) return test_inputs_of(r->tree, it->t, it->part, out, err);
    while (k < N(r->same) && !(r->same[k].t == it->t && strcmp(r->same[k].runner, runner) == 0)) k++;
    if (k == N(r->same)) {
        k = r->nsame++ % N(r->same);
        test_inputs_free(&r->same[k].in);
        r->same[k].t = NULL;
        if (!test_inputs_of(r->tree, it->t, it->part, &r->same[k].in, err)) return false;
        r->same[k].t = it->t;
        r->same[k].runner = runner;
    }
    *out = r->same[k].in;
    out->v = util_xcalloc(out->n + 1, sizeof *out->v);
    for (size_t i = 0; i < out->n; i++) {
        out->v[i] = r->same[k].in.v[i];
        out->v[i].name = util_xstrdup(out->v[i].name);
    }
    if (out->stale) out->stale = util_xstrdup(out->stale);
    return true;
}

typedef struct {
    TestTree *tree;
    const TestInputs *known;
} Now;

static bool as_it_was(void *ctx, const TestRecord *rec)
{
    const Now *now = ctx;
    TestInputs in;
    bool ok;
    test_inputs_again(now->tree, now->known, rec->inputs, rec->ninputs, &in);
    ok = strcmp(in.key, rec->key) == 0;
    test_inputs_free(&in);
    return ok;
}

static bool may_be_as_it_was(void *ctx, const char *inputs)
{
    const Now *now = ctx;
    return test_inputs_may_fit(now->tree, now->known, inputs);
}

bool test_run_stands(Run *r, const Item *it, TestRecord *out)
{
    Now now = {r->tree, &it->in};
    if (!test_registry_traced(it->t, it->part)) return test_store_find(r->store, it->t->name, it->part, it->in.key, out);
    return test_store_match(r->store, it->t->name, it->part, may_be_as_it_was, as_it_was, &now, out);
}

/* Why no result stands, by the inputs of the last one: malloc'ed. */
static char *changed_since(Run *r, const Item *it, const TestRecord *last)
{
    TestInputs now;
    char *diff, *out;
    if (!test_registry_traced(it->t, it->part)) {
        diff = test_inputs_diff(last->inputs, last->ninputs, it->in.v, it->in.n);
    } else if (test_inputs_declared(last->inputs, last->ninputs)) {
        return util_xstrdup("no result says yet what it reads");
    } else {
        test_inputs_again(r->tree, &it->in, last->inputs, last->ninputs, &now);
        diff = test_inputs_diff(last->inputs, last->ninputs, now.v, now.n);
        test_inputs_free(&now);
    }
    out = test_files_format("%s since %s", diff ? diff : "something changed", last->version);
    free(diff);
    return out;
}

char *test_run_accepted(const Run *r, const Item *it)
{
    char *name = test_registry_fill(it->t->accepted, "part", it->part), *path = test_files_join(test_tree_root(r->tree), name);
    free(name);
    return path;
}

bool test_run_rows(Run *r, const Item *it, const char *files, StrList *diffs, MeasureResults *now, char **err)
{
    char *name = test_files_format("char_%s.txt", it->part), *path = test_files_join(files, name), *accepted = test_run_accepted(r, it);
    MeasureResults rows = {0}, old = {0};
    StrList all = {0};
    bool none, ok = test_rows_read(path, NULL, &rows, err);
    if (ok) test_files_list(files, false, &all); /* the tool writes a file for each character that it got rows of */
    for (size_t i = 0; ok && i < all.n; i++)
        if (util_startswith(all.v[i], "char_") && strcmp(all.v[i], name) != 0) {
            *err = test_files_format("it wrote rows of another character (%s)", all.v[i]);
            ok = false;
        }
    strlist_free(&all);
    if (ok) *err = test_rows_problem(&rows, test_registry_char(it->part), test_tree_root(r->tree));
    ok = ok && !*err && test_rows_read(accepted, &none, &old, err);
    if (ok) *diffs = test_rows_diff(&old, &rows, "accepted");
    if (ok && now) *now = rows;
    else measure_results_free(&rows);
    measure_results_free(&old);
    free(name);
    free(path);
    free(accepted);
    return ok;
}

void test_run_say_diffs(const Item *it)
{
    enum { MOST = 12 };
    for (size_t i = 0; i < it->diffs.n && i < MOST; i++) say("  %s  %s", it->part, it->diffs.v[i]);
    if (it->diffs.n > MOST) say("  %s  and %zu more: mvc2_test show %s", it->part, it->diffs.n - MOST, it->label);
}

int test_run_code(const TestRecord *rec)
{
    return rec->verdict == TEST_FAIL ? TEST_EXIT_FAILED : TEST_EXIT_PASS;
}

char *test_run_names(Item *const *l, size_t n)
{
    return n == 1 ? util_xstrdup(l[0]->label) : test_files_format("%s, %zu parts", l[0]->t->name, n);
}

/* A part that stands, where that is not the answer: it is marked flaky, or asked for again. */
static void look_twice(Run *r, Item *it)
{
    TestMark m;
    it->flaky = test_store_mark(r->store, it->t->name, it->part, &m);
    if (it->flaky && (it->state == ITEM_STANDS || it->state == ITEM_DUE)) {
        char *when = *m.since ? test_run_moment(m.since) : util_xstrdup("at some time");
        free(it->why);
        it->why = test_files_format("marked flaky %s: %s", when, m.what);
        free(when);
        test_record_free(&it->rec);
        strlist_free(&it->diffs);
        it->state = ITEM_DUE;
    } else if (it->state == ITEM_STANDS && r->again && strcmp(it->rec.ended, r->asked) < 0) {
        it->flakes = it->rec.flakes;
        it->repeat = true;
        it->why = test_files_format("asked for again: %s", r->again);
        test_record_free(&it->rec);
        strlist_free(&it->diffs);
        it->state = ITEM_DUE;
    }
    test_mark_free(&m);
}

void test_run_look(Run *r, Item *it)
{
    const char *test = it->t->name;
    char *err = NULL;
    TestRecord last;
    test_run_look_end(it);
    if (it->t->unknown) {
        it->state = ITEM_STALE;
        it->why = util_xstrdup(it->t->unknown);
        add_command(r, TEST_BUILD_TOOLS);
    } else if (!test_run_inputs(r, it, &it->in, &err)) {
        it->state = ITEM_UNKNOWN;
        it->why = err;
    } else if (it->in.stale) {
        it->state = ITEM_STALE;
        it->why = reasons_of(r, it->in.stale);
    } else if (test_run_stands(r, it, &it->rec)) {
        it->state = ITEM_STANDS;
        if (it->t->kind == TEST_KIND_MEASUREMENT) {
            char *files = test_files_join(it->rec.folder, "files");
            if (test_run_rows(r, it, files, &it->diffs, NULL, &err)) {
                it->rec.verdict = it->diffs.n ? TEST_FAIL : TEST_PASS;
            } else { /* the record is no use; or the accepted rows cannot be read, which no run would help */
                char *accepted = test_run_accepted(r, it), *unread = NULL;
                MeasureResults old;
                bool none;
                it->state = test_rows_read(accepted, &none, &old, &unread) ? ITEM_DUE : ITEM_UNKNOWN;
                measure_results_free(&old);
                free(unread);
                free(accepted);
                it->why = err;
                test_record_free(&it->rec);
            }
            free(files);
        }
    } else {
        it->state = ITEM_DUE;
        if (test_store_last(r->store, test, it->part, &last)) {
            it->why = changed_since(r, it, &last);
            test_record_free(&last);
        } else {
            it->why = util_xstrdup("no result yet");
        }
    }
    look_twice(r, it);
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
        test_run_look_end(&l->v[i]);
        free(l->v[i].label);
    }
    VEC_FREE(l);
}

/* "<test>" or "<test>/<part>,<part>"; a suite in parts, by its plain name, is all of them. A usage error is told and gives false. */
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
            size_t len = strlen(parts.v[i]), found = 0;
            for (size_t k = 0; k < t->parts.n; k++) {
                const char *part = t->parts.v[k];
                if (strncmp(part, parts.v[i], len) != 0 || (part[len] && (!t->runners.n || part[len] != '#'))) continue;
                add_item(l, t, part);
                found++;
            }
            if (!found) msg = test_files_format("the test %s has no part \"%s\"", name, parts.v[i]);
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
    s = test_run_duration(seconds);
    out = untimed ? test_files_format("about %s, and %zu never timed", s, untimed) : test_files_format("about %s", s);
    free(s);
    return out;
}

/* The first line of a reason, which is what a list shows. */
static size_t first_line(const char *why)
{
    return strcspn(why, "\n");
}

static bool same_reason(const Item *a, const Item *b)
{
    return a->state == b->state && first_line(a->why) == first_line(b->why) && strncmp(a->why, b->why, first_line(a->why)) == 0;
}

/* How many of the items, parts of one test, do not stand for the same reason as the first: they get one line when they are
 * more than a few, and are moved to the front for it. */
static size_t alike_from(Item **l, size_t n)
{
    enum { FEW = 4 };
    size_t k = 1;
    for (size_t i = 1; i < n; i++) k += same_reason(l[i], l[0]);
    if (k <= FEW) return 1;
    k = 1;
    for (size_t i = 1; i < n; i++) {
        Item *it = l[i];
        if (!same_reason(it, l[0])) continue;
        memmove(l + k + 1, l + k, (i - k) * sizeof *l); /* the others keep their order behind them */
        l[k++] = it;
    }
    return k;
}

static int need(Run *r, bool merge)
{
    typedef struct {
        char *name, *why, *time;
    } Line;
    VEC(Line) lines = {0};
    Items l = {0};
    VEC(Item *) due = {0};
    size_t stand = 0, untimed = 0, later = 0, later_untimed = 0, width = 0, unknown = 0;
    double seconds = 0, later_seconds = 0;
    StrList failed = {0}, flaky = {0}, over = {0};
    char *time;
    for (size_t i = 0; i < r->ndefs; i++)
        if (r->defs[i].when < TEST_WHEN_RELEASE) add_test(&l, &r->defs[i]);
    for (size_t i = 0; i < l.n; i++) test_run_look(r, &l.v[i]);
    for (size_t i = 0; i < l.n;) { /* a test at a time */
        const TestDef *t = l.v[i].t;
        bool now = merge || t->when == TEST_WHEN_CHANGE;
        VEC(Item *) all = {0};
        Estimate e;
        size_t from = due.n;
        for (; i < l.n && l.v[i].t == t; i++) {
            Item *it = &l.v[i];
            if (it->state == ITEM_STANDS) {
                stand++;
                if (it->rec.verdict == TEST_FAIL) strlist_push(&failed, it->label);
                continue;
            }
            VEC_PUSH(&all, it);
            if (it->flaky) strlist_push(&flaky, it->label);
            if (now) VEC_PUSH(&due, it);
            if (now && it->state == ITEM_UNKNOWN) unknown++;
        }
        e = test_run_estimate(r, all.v, all.n, false);
        if (!now) {
            later += all.n;
            later_untimed += e.untimed;
            later_seconds += e.clock;
            VEC_FREE(&all);
            continue;
        }
        VEC_FREE(&all);
        untimed += e.untimed;
        seconds += e.clock;
        e = test_run_estimate(r, due.v + from, due.n - from, true);
        if (test_run_too_long(t, &e)) strlist_push(&over, t->name);
        while (from < due.n) {
            size_t n = alike_from(due.v + from, due.n - from);
            Estimate some = test_run_estimate(r, due.v + from, n, false);
            Line line = {.name = test_run_names(due.v + from, n)};
            line.why = util_xstrndup(due.v[from]->why, first_line(due.v[from]->why));
            line.time = expected(some.clock, some.untimed, n);
            if (strlen(line.name) > width) width = strlen(line.name);
            VEC_PUSH(&lines, line);
            from += n;
        }
    }
    for (size_t i = 0; i < lines.n; i++) {
        say("%-*s  %s  %s", (int)width, lines.v[i].name, lines.v[i].why, lines.v[i].time);
        free(lines.v[i].name);
        free(lines.v[i].why);
        free(lines.v[i].time);
    }
    VEC_FREE(&lines);
    if (!r->ndefs) {
        say("No tests are registered in %s.", TEST_REGISTRY_FOLDER);
    } else {
        StrBuf sb;
        sb_init(&sb);
        time = expected(seconds, untimed, due.n);
        if (due.n) sb_printf(&sb, "%zu part%s to run, %s. ", due.n, due.n == 1 ? "" : "s", time);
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
        for (size_t i = 0; i < flaky.n; i++)
            say("%s is flaky, and no result of it stands. Once it is repaired, twice:  mvc2_test run %s --again \"fixed: <what>\"",
                flaky.v[i], flaky.v[i]);
        for (size_t i = 0; i < over.n; i++)
            say("%s is over its limit with all of these parts: run will ask for a part of it, or for --long \"<reason>\"", over.v[i]);
    }
    say_commands(r);
    strlist_free(&failed);
    strlist_free(&flaky);
    strlist_free(&over);
    VEC_FREE(&due);
    free_items(&l);
    return unknown ? complain(TEST_EXIT_NO_RESULT, "some inputs could not be told, so whether those parts stand is not known")
                   : TEST_EXIT_PASS;
}

void test_run_tail(const char *text, size_t len)
{
    size_t from = len, lines = 0;
    while (len && (text[len - 1] == '\n' || text[len - 1] == '\r')) len--;
    for (from = len; from && (text[from - 1] != '\n' || ++lines < TAIL_LINES); from--) continue;
    if (len > from) say("%.*s", (int)(len - from), text + from);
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
        for (size_t i = 0; i < l->n; i++)
            if (l->v[i].t == t && l->v[i].state == ITEM_STANDS) test_run_say_diffs(&l->v[i]);
        say_when(l, t);
        say("  %s: mvc2_test show %s", t->kind == TEST_KIND_MEASUREMENT ? "Rows" : "The record", t->name);
        if (n == asked) {
            say("Nothing was run. To run it anyway: --again \"<reason>\"");
            say("  \"To be sure\", \"final check\" and \"review\" are no reasons: the same code gives the same answer (docs/TESTING.md).");
        }
    }
    sb_free(&failed);
    return passed < n ? TEST_EXIT_FAILED : TEST_EXIT_PASS;
}

typedef VEC(Item *) Few; /* parts of one test */

/* One test of a run: the parts to start, and those that are answered with a refusal. */
typedef struct {
    const TestDef *t;
    Few due, not;     /* not: the build lacks a change, or an input cannot be told */
    Few twice;        /* a suspected flake that was repeated already */
    Estimate e;       /* of due */
    bool over;        /* its limit, and no reason was given */
    bool waits;       /* for a turn in the PC's queue */
} Group;
typedef VEC(Group) Groups;

static Groups groups_of(Run *r, Items *l)
{
    Groups out = {0};
    for (size_t i = 0; i < l->n;) {
        Group g = {.t = l->v[i].t};
        for (; i < l->n && l->v[i].t == g.t; i++) {
            Item *it = &l->v[i];
            if (it->state == ITEM_STANDS) continue;
            if (it->state != ITEM_DUE) VEC_PUSH(&g.not, it);
            else if (r->flake && it->repeat && it->flakes) VEC_PUSH(&g.twice, it);
            else VEC_PUSH(&g.due, it);
        }
        g.e = test_run_estimate(r, g.due.v, g.due.n, true);
        g.over = !r->longer && test_run_too_long(g.t, &g.e);
        VEC_PUSH(&out, g);
    }
    return out;
}

static void free_groups(Groups *l)
{
    for (size_t i = 0; i < l->n; i++) {
        VEC_FREE(&l->v[i].due);
        VEC_FREE(&l->v[i].not);
        VEC_FREE(&l->v[i].twice);
    }
    VEC_FREE(l);
}

/* What waits for one turn in the PC's queue. */
typedef struct {
    StrList targets; /* as run takes them: the due parts of the tests that wait */
    bool alone;      /* one of them has the PC to itself */
} Turn;

/* Marks the tests that go through the queue: those that take long, or whose time is not known. A short one does not wait for
 * the turn of a long one that was asked for with it. */
static bool wants_queue(Run *r, Groups *l)
{
    char *queue = test_run_queue(r->store);
    bool any = false;
    for (size_t i = 0; i < l->n && queue; i++) {
        Group *g = &l->v[i];
        g->waits = g->due.n && !g->over && (!g->e.known || g->e.clock >= QUEUE_FROM_S);
        any |= g->waits;
    }
    free(queue);
    return any;
}

/* The turn for the marked tests, which is told. */
static void take_turn(const Groups *l, Turn *turn)
{
    double seconds = 0;
    bool unknown = false, others = false;
    char *time;
    StrBuf names;
    sb_init(&names);
    for (size_t i = 0; i < l->n; i++) {
        const Group *g = &l->v[i];
        StrBuf sb;
        others |= g->due.n && !g->waits;
        if (!g->waits) continue;
        seconds += g->e.clock;
        unknown |= !g->e.known;
        turn->alone |= g->t->alone;
        sb_init(&sb);
        sb_puts(&sb, g->t->name);
        for (size_t k = 0; k < g->due.n && g->due.n < g->t->parts.n; k++) sb_printf(&sb, "%s%s", k ? "," : "/", g->due.v[k]->part);
        sb_printf(&names, "%s%s", names.len ? ", " : "", g->t->name);
        VEC_PUSH(&turn->targets, sb_take(&sb));
    }
    time = test_run_duration(seconds);
    if (others) say("Left: %s.", names.s);
    if (unknown) say("Through the PC's queue, as it is not known yet how long this takes. Waiting for its turn.");
    else say("Through the PC's queue, as this takes about %s. Waiting for its turn.", time);
    free(time);
    sb_free(&names);
}

static void say_twice(const Few *l)
{
    char *names = test_run_target(l->v, l->n);
    say("REFUSED %s: it was repeated for a suspected flake already, on the same inputs, and gave the same answer twice.", names);
    say("  Take that answer:  mvc2_test show %s", names);
    free(names);
}

/* Runs the parts of a test that are due. With no time known one part goes first, and the rest is judged by it. */
static int run_group(Run *r, Group *g)
{
    Few l = g->due;
    int worst = TEST_EXIT_PASS, code;
    while (!r->longer && l.n > 1 && !g->e.known) {
        code = test_run_parts(r, l.v, 1);
        if (code > worst) worst = code;
        l.v++, l.n--;
        g->e = test_run_estimate(r, l.v, l.n, true);
        if (test_run_too_long(g->t, &g->e)) {
            test_run_refuse_time(r, l.v, l.n, &g->e);
            return worst > TEST_EXIT_REFUSED ? worst : TEST_EXIT_REFUSED;
        }
    }
    code = test_run_parts(r, l.v, l.n);
    return code > worst ? code : worst;
}

/* The same with a line in the log for each reason that it needed. */
static int run_logged(Run *r, Group *g)
{
    TestOverride *again = NULL, *longer = NULL;
    const char *root = test_tree_root(r->tree);
    char *what, *err = NULL;
    Few on = {0};
    double t0 = np_time();
    int code = TEST_EXIT_NO_RESULT;
    for (size_t i = 0; i < g->due.n; i++)
        if (g->due.v[i]->repeat || (r->again && g->due.v[i]->flaky)) VEC_PUSH(&on, g->due.v[i]);
    if (on.n) {
        what = test_run_what(on.v, on.n);
        again = test_store_override(r->store, root, what, "again", r->again, &err);
        free(what);
    }
    if (!err && r->longer) {
        what = test_run_what(g->due.v, g->due.n);
        longer = test_store_override(r->store, root, what, "long", r->longer, &err);
        free(what);
    }
    if (err) say("COULD NOT RUN %s: %s", g->t->name, err);
    else code = run_group(r, g);
    test_store_override_end(r->store, again, np_time() - t0);
    test_store_override_end(r->store, longer, np_time() - t0);
    VEC_FREE(&on);
    free(err);
    return code;
}

/* The code of all that was answered. What is left for the queue is in turn. */
static int run(Run *r, const TestRunOptions *o, Turn *turn)
{
    Items l = {0};
    Groups groups;
    int worst = TEST_EXIT_PASS, code;
    bool named = o->ntargets > 0, waits;
    for (size_t i = 0; i < o->ntargets; i++)
        if (!add_target(r, &l, o->targets[i])) {
            free_items(&l);
            return TEST_EXIT_USAGE;
        }
    for (size_t i = 0; i < r->ndefs; i++)
        if ((o->all && r->defs[i].when != TEST_WHEN_ASKED) || (o->needed && (r->defs[i].when == TEST_WHEN_CHANGE || (o->merge && r->defs[i].when == TEST_WHEN_MERGE))))
            add_test(&l, &r->defs[i]);
    for (size_t i = 0; i < l.n; i++) test_run_look(r, &l.v[i]);
    groups = groups_of(r, &l);
    waits = wants_queue(r, &groups);
    for (size_t i = 0; i < groups.n && named; i++) {
        code = say_stands(&l, groups.v[i].t);
        if (code > worst) worst = code;
    }
    if (!named) { /* a list of its own: only what failed is worth a line */
        size_t stand = 0;
        for (size_t i = 0; i < l.n; i++) {
            if (l.v[i].state != ITEM_STANDS) continue;
            stand++;
            code = test_run_code(&l.v[i].rec);
            if (code) say("STANDS: %s FAILED, and nothing it read has changed.", l.v[i].label);
            if (code > worst) worst = code;
        }
        say("%zu of %zu parts stand.", stand, l.n);
    }
    for (size_t i = 0; i < groups.n; i++) {
        Group *g = &groups.v[i];
        for (size_t k = 0, n; k < g->not.n; k += n) {
            Item **not = g->not.v + k;
            char *names;
            n = alike_from(not, g->not.n - k);
            names = test_run_names(not, n);
            code = not[0]->state == ITEM_UNKNOWN ? TEST_EXIT_NO_RESULT : TEST_EXIT_REFUSED;
            say("%s %s: %.*s", code == TEST_EXIT_REFUSED ? "REFUSED" : "COULD NOT RUN", names,
                (int)(n > 1 ? first_line(not[0]->why) : strlen(not[0]->why)), not[0]->why);
            if (code > worst) worst = code;
            free(names);
        }
        if (g->twice.n) say_twice(&g->twice);
        if (g->over) test_run_refuse_time(r, g->due.v, g->due.n, &g->e);
        code = g->twice.n || g->over ? TEST_EXIT_REFUSED : TEST_EXIT_PASS;
        if (code > worst) worst = code;
        code = g->due.n && !g->over && !g->waits ? run_logged(r, g) : TEST_EXIT_PASS;
        if (code > worst) worst = code;
    }
    say_commands(r);
    if (waits) take_turn(&groups, turn);
    free_groups(&groups);
    free_items(&l);
    return worst;
}

/* ---- show ---- */

static void show_rows(const Item *it, const TestRecord *rec)
{
    char *path = test_files_format("%s/files/char_%s.txt", rec->folder, it->part), *text = test_files_read_text(path);
    say("%s", text ? text : "Its rows cannot be read.");
    if (it->state == ITEM_STANDS && !it->diffs.n) say("The rows are the accepted ones.");
    for (size_t i = 0; i < it->diffs.n; i++) say("  %s  %s", it->part, it->diffs.v[i]);
    free(text);
    free(path);
}

/* What a failed check printed: all of it when that is little, else the lines that name a failure; and those of the game's log. */
static void show_failed(const TestRecord *rec)
{
    static const char *const FILES[] = {"output.txt", "run/" GAME_RUN_LOG};
    enum { MOST = 20, WIDE = 300 };
    for (size_t f = 0; f < N(FILES); f++) {
        char *path = test_files_join(rec->folder, FILES[f]), *text = test_files_read_text(path);
        StrList lines = util_py_splitlines(text ? text : "", false);
        size_t told = 0, more = 0;
        bool all = !f && lines.n <= MOST;
        for (size_t i = 0; i < lines.n; i++) {
            char *low = util_xstrdup(lines.v[i]);
            for (char *p = low; *p; p++)
                if (*p >= 'A' && *p <= 'Z') *p += 'a' - 'A';
            if (!all && (!strstr(low, "fail") || strstr(low, " 0 failures"))) more += !f;
            else if (told < MOST) say("  %.*s", WIDE, lines.v[i]), told++;
            else more++;
            free(low);
        }
        if (more && told) say("  and %zu more lines: %s", more, path);
        if (more && !told) {
            test_run_tail(text, strlen(text));
            say("  All of it: %s", path);
        }
        strlist_free(&lines);
        free(text);
        free(path);
    }
}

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
        test_run_look(r, it);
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
            say("%s  %s  ran %s on %s  key %.12s%s%s", it->label,
                rec->verdict == TEST_PASS ? "PASS" : rec->verdict == TEST_FAIL ? "FAILED" : "ROWS", when,
                rec->version, rec->key, it->state == ITEM_STANDS ? "" : "  no longer stands: ", it->why ? it->why : "");
            free(when);
            if (it->t->kind == TEST_KIND_CHECK && rec->verdict == TEST_FAIL) show_failed(rec);
        } else {
            char *path = test_files_join(rec->folder, "report.md"), *text = test_files_read_text(path);
            if (it->state == ITEM_STANDS) say("This result stands.\n");
            else say("This result no longer stands: %s\n", it->why);
            if (text) say("%s", text);
            if (it->t->kind == TEST_KIND_MEASUREMENT) show_rows(it, rec);
            else if (rec->verdict == TEST_FAIL) say("What it says of the failure:"), show_failed(rec);
            say("folder: %s", rec->folder);
            free(path);
            free(text);
        }
        if (it->state != ITEM_STANDS) test_record_free(&last);
    }
    free_items(&l);
    return all ? TEST_EXIT_PASS : TEST_EXIT_NO_RESULT;
}

/* ---- accept ---- */

static int accept_rows(Run *r, const TestRunOptions *o)
{
    Items l = {0};
    int worst = TEST_EXIT_PASS;
    size_t written = 0;
    bool pages = false;
    if (!add_target(r, &l, o->targets[0])) return TEST_EXIT_USAGE;
    if (l.v[0].t->kind != TEST_KIND_MEASUREMENT) {
        free_items(&l);
        return complain(TEST_EXIT_USAGE, "only a measurement has accepted rows");
    }
    for (size_t i = 0; i < l.n; i++) test_run_look(r, &l.v[i]);
    for (size_t i = 0; i < l.n; i++) {
        Item *it = &l.v[i];
        MeasureResults rows = {0}, old = {0};
        StrList diffs = {0};
        char *path, *files, *text = NULL, *err = NULL;
        if (it->state != ITEM_STANDS) {
            say("NOT ACCEPTED %s: no result stands (%s). Run it first.", it->label, it->why);
            if (worst < TEST_EXIT_REFUSED) worst = TEST_EXIT_REFUSED;
            continue;
        }
        if (!it->diffs.n) continue;
        path = test_run_accepted(r, it);
        files = test_files_join(it->rec.folder, "files");
        if (test_run_rows(r, it, files, &diffs, &rows, &err)) {
            bool none, ok = test_rows_read(path, &none, &old, &err);
            if (ok) text = test_rows_accept(&old, &rows);
            if (ok && !test_files_write(path, text, strlen(text))) err = test_files_format("%s cannot be written", path);
        }
        if (err) {
            say("NOT ACCEPTED %s: %s", it->label, err);
            worst = TEST_EXIT_NO_RESULT;
        } else {
            say("ACCEPTED %s, which differed in %zu row%s:", it->label, it->diffs.n, it->diffs.n == 1 ? "" : "s");
            for (size_t k = 0; k < it->diffs.n; k++) say("  %s  %s", it->part, it->diffs.v[k]);
            written++;
            pages |= util_startswith(it->t->accepted, "tools/movelist_measured/");
        }
        measure_results_free(&rows);
        measure_results_free(&old);
        strlist_free(&diffs);
        free(path);
        free(files);
        free(text);
        free(err);
    }
    if (written) say("%zu file%s written, to be committed with the change that caused %s.", written, written == 1 ? "" : "s",
                     written == 1 ? "it" : "them");
    else if (worst == TEST_EXIT_PASS) say("The rows are the accepted ones already: nothing was written.");
    if (pages) say("The movelist pages show these rows: " TEST_TOOLS "/gen_movelists --repo-root . --out-root . --changed");
    free_items(&l);
    return worst;
}

/* ---- compare ---- */

static int compare(Run *r, const TestRunOptions *o)
{
    Items l = {0};
    size_t same = 0, other = 0, half = 0;
    StrBuf equal;
    if (!add_target(r, &l, o->targets[0])) return TEST_EXIT_USAGE;
    sb_init(&equal);
    for (size_t i = 0; i < l.n; i++) {
        const Item *it = &l.v[i];
        TestRecord a, b;
        bool have_a = test_store_named(r->store, it->t->name, it->part, o->targets[1], &a);
        bool have_b = test_store_named(r->store, it->t->name, it->part, o->targets[2], &b);
        if (have_a != have_b) {
            half++;
            say("%s: no result of %s is recorded.", it->label, o->targets[have_a ? 2 : 1]);
        } else if (have_a) {
            StrList diffs = {0};
            char *err = NULL;
            if (it->t->kind == TEST_KIND_MEASUREMENT) {
                char *pa = test_files_format("%s/files/char_%s.txt", a.folder, it->part);
                char *pb = test_files_format("%s/files/char_%s.txt", b.folder, it->part);
                MeasureResults ra = {0}, rb = {0};
                if (test_rows_read(pa, NULL, &ra, &err) && test_rows_read(pb, NULL, &rb, &err)) diffs = test_rows_diff(&ra, &rb, "the first");
                measure_results_free(&ra);
                measure_results_free(&rb);
                free(pa);
                free(pb);
            } else if (a.verdict != b.verdict) {
                strlist_push(&diffs, b.verdict == TEST_PASS ? "PASS, the first FAILED" : "FAILED, the first PASS");
            }
            if (err) half++, say("%s: %s", it->label, err);
            else if (!diffs.n) same++, sb_printf(&equal, "%s%s", equal.len ? ", " : "", it->part);
            else other++;
            for (size_t k = 0; k < diffs.n; k++) say("%s  %s", it->label, diffs.v[k]);
            strlist_free(&diffs);
            free(err);
        }
        if (have_a) test_record_free(&a);
        if (have_b) test_record_free(&b);
    }
    if (same) say("The same: %s.", equal.s);
    say("%zu part%s compared: %zu the same, %zu not. Nothing was run.", same + other, same + other == 1 ? "" : "s", same, other);
    sb_free(&equal);
    free_items(&l);
    return half || !(same + other) ? TEST_EXIT_NO_RESULT : other ? TEST_EXIT_FAILED : TEST_EXIT_PASS;
}

/* ---- the queue ---- */

static void pass_on(void *ctx, int stream, const char *data, size_t len)
{
    FILE *f = stream == 1 ? stdout : stderr;
    (void)ctx;
    fwrite(data, 1, len, f);
    fflush(f);
}

void test_run_asked(char out[32])
{
    char *asked = test_files_env(ASKED), *slot = test_files_env("HEAVY_SLOT");
    test_run_utc(out);
    if (asked && slot && strlen(asked) == strlen(out)) snprintf(out, 32, "%s", asked);
    SetEnvironmentVariableA(ASKED, NULL);
    free(asked);
    free(slot);
}

char *test_run_queue(const TestStore *s)
{
    char *slot = test_files_env("HEAVY_SLOT"), *queue = slot ? NULL : test_store_setting(s, "queue");
    free(slot);
    return queue;
}

int test_run_queued(const char *queue, const StrList *args, bool alone, const char *asked, char **err)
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
    /* not an argument: a queue may know a command that was killed and given again by its words */
    SetEnvironmentVariableA(ASKED, asked);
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
    Run r = {.again = o->again, .longer = o->longer};
    char *err = NULL, *path = test_files_join(o->root, "VERSION"), *queue = NULL;
    int code;
    Turn turn = {0};
    r.flake = o->again && _strnicmp(o->again, "flake:", 6) == 0;
    r.fixed = o->again && _strnicmp(o->again, "fixed:", 6) == 0;
    test_run_asked(r.asked);
    /* and a program that crashes opens no window of Windows, which would take the focus */
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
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
        switch (o->command) {
        case TEST_COMMAND_NEED: code = need(&r, o->merge); break;
        case TEST_COMMAND_RUN: code = run(&r, o, &turn); break;
        case TEST_COMMAND_SHOW: code = show(&r, o); break;
        case TEST_COMMAND_ACCEPT: code = accept_rows(&r, o); break;
        case TEST_COMMAND_TIMES: code = test_run_times(&r); break;
        case TEST_COMMAND_LOG: code = test_run_log(&r); break;
        case TEST_COMMAND_NEW: code = test_run_new(&r, o); break;
        default: code = compare(&r, o); break;
        }
        if (turn.targets.n) {
            queue = test_run_queue(r.store);
            if (!queue) code = complain(TEST_EXIT_NO_RESULT, "the queue is gone from settings.txt: try again");
        }
    }
    test_tree_close(r.tree);
    test_store_close(r.store);
    test_registry_free(r.defs, r.ndefs);
    for (size_t i = 0; i < N(r.same); i++) test_inputs_free(&r.same[i].in);
    strlist_free(&r.commands);
    free(r.version);
    if (queue) { /* nothing is held while it waits, and a new process looks at what is left again in its slot */
        StrList args = {0};
        int queued;
        for (size_t i = 0; i < 2 && o->own->n > 2 && strcmp(o->own->v[0], "--root") == 0; i++) strlist_push(&args, o->own->v[i]);
        strlist_push(&args, "run");
        if (o->again) strlist_push(&args, "--again"), strlist_push(&args, o->again);
        if (o->longer) strlist_push(&args, "--long"), strlist_push(&args, o->longer);
        for (size_t i = 0; i < turn.targets.n; i++) strlist_push(&args, turn.targets.v[i]);
        queued = test_run_queued(queue, &args, turn.alone, r.asked, &err);
        if (queued > code) code = queued;
        if (err) complain(queued, err);
        strlist_free(&args);
    }
    strlist_free(&turn.targets);
    free(queue);
    free(err);
    return code;
}
