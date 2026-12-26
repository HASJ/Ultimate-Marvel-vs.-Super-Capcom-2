/* test_run_time: how long the parts of a test may take, and what the log and the usual times say. See test_run.h. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "game_run.h"
#include "test_files.h"
#include "test_run_priv.h"

#define say test_run_say
#define SLACK 1.25 /* a run may differ from the last by this much without anything being wrong */

/* ---- the estimate ---- */

/* How many parts run at once: as the test says, or for one command with all suites as many as the runner starts. */
static double lanes(const TestDef *t)
{
    SYSTEM_INFO si;
    if (!t->together) return t->jobs;
    GetSystemInfo(&si);
    return si.dwNumberOfProcessors < 4 ? 1 : si.dwNumberOfProcessors > 16 ? 8 : si.dwNumberOfProcessors / 2;
}

/* The mean of the parts of the test that have a time; false when none has. */
static bool mean_of_test(Run *r, const TestDef *t, TestUsual *out)
{
    TestUsual sum = {0}, u;
    size_t n = 0, with = 0;
    for (size_t i = 0; i < t->parts.n; i++) {
        if (!test_store_usual(r->store, t->name, t->parts.v[i], &u)) continue;
        n++;
        sum.clock += u.clock;
        sum.need += u.need;
        if (u.cpu >= 0) with++, sum.cpu += u.cpu;
    }
    if (!n) return false;
    out->clock = sum.clock / (double)n;
    out->need = sum.need / (double)n;
    out->cpu = with ? sum.cpu / (double)with : -1;
    return true;
}

Estimate test_run_estimate(Run *r, Item *const *l, size_t n, bool fill)
{
    Estimate e = {0};
    double longest = 0, most = 0, at_once = n ? lanes(l[0]->t) : 1;
    TestUsual mean = {0};
    bool have = false, no_cpu = false;
    for (size_t i = 0; i < n; i++) {
        TestUsual u;
        if (!test_store_usual(r->store, l[i]->t->name, l[i]->part, &u)) {
            if (!e.untimed++ && fill) have = mean_of_test(r, l[i]->t, &mean);
            if (!have) {
                no_cpu = true;
                continue;
            }
            u = mean;
        }
        e.known = true;
        e.clock += u.clock;
        e.need += u.need;
        if (u.cpu >= 0) e.cpu += u.cpu;
        else no_cpu = true;
        if (u.clock > longest) longest = u.clock;
        if (u.need > most) most = u.need;
    }
    e.clock = e.clock / at_once > longest ? e.clock / at_once : longest;
    e.need = e.need / at_once > most ? e.need / at_once : most;
    if (no_cpu) e.cpu = -1;
    return e;
}

bool test_run_too_long(const TestDef *t, const Estimate *e)
{
    return e->known && e->need > SLACK * (double)t->limit_s;
}

enum { FEW = 8 };

char *test_run_target(Item *const *l, size_t n)
{
    return n > FEW ? util_xstrdup(l[0]->t->name) : test_run_what(l, n);
}

char *test_run_what(Item *const *l, size_t n)
{
    StrBuf sb;
    if (n > FEW || l[0]->t->whole) return test_run_names(l, n);
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) sb_printf(&sb, "%s%s", i ? "," : l[0]->t->name, i ? "" : "/"), sb_puts(&sb, l[i]->part);
    return sb_take(&sb);
}

/* ---- the refusal ---- */

typedef struct {
    const char *part;
    double need;
    size_t at; /* equal ones stay as they are listed */
} Slow;

static int slowest_first(const void *a, const void *b)
{
    double x = ((const Slow *)a)->need, y = ((const Slow *)b)->need;
    return x < y ? 1 : x > y ? -1 : ((const Slow *)a)->at < ((const Slow *)b)->at ? -1 : 1;
}

/* The slowest three of some parts, "2a 35 s, 01 34 s"; empty when none has a time. Malloc'ed. */
static char *slowest(Run *r, const TestDef *t, const char *const *parts, size_t n)
{
    Slow *l = util_xcalloc(n + 1, sizeof *l);
    size_t k = 0;
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        TestUsual u;
        if (test_store_usual(r->store, t->name, parts[i], &u)) l[k++] = (Slow){parts[i], u.need, i};
    }
    if (k) qsort(l, k, sizeof *l, slowest_first);
    for (size_t i = 0; i < k && i < 3; i++) {
        char *s = test_run_duration(l[i].need);
        sb_printf(&sb, "%s%s %s", i ? ", " : "", l[i].part, s);
        free(s);
    }
    free(l);
    return sb_take(&sb);
}

/* What the logs of the last game runs say of their time. */
static void say_frames(Run *r, Item *const *l, size_t n)
{
    double frames = 0, restarts = 0, seconds = 0;
    for (size_t i = 0; i < n; i++) {
        TestRecord rec;
        GameRunResult g = {0};
        char *folder;
        if (!test_store_last(r->store, l[i]->t->name, l[i]->part, &rec)) continue;
        folder = test_files_join(rec.folder, "run");
        free(game_run_read_log(folder, NULL, &g));
        if (g.frames > 0 && g.restarts >= 0) {
            frames += (double)g.frames;
            restarts += (double)g.restarts;
            seconds += rec.cpu > 0 && rec.cpu < rec.seconds ? rec.cpu : rec.seconds;
        }
        game_run_result_free(&g);
        free(folder);
        test_record_free(&rec);
    }
    if (frames > 0 && seconds > 0)
        say("  The game played %.0f frames in the last runs, %.0f a second in each; %.0f%% of them were round restarts.", frames,
            frames / seconds, 100 * restarts / frames);
}

void test_run_refuse_time(Run *r, Item *const *l, size_t n, const Estimate *e)
{
    const TestDef *t = l[0]->t;
    char *names = test_run_names(l, n), *time = test_run_duration(e->need), *limit = test_run_duration((double)t->limit_s), *slow;
    char *more = r->again ? test_files_format(" --again \"%s\"", strpbrk(r->again, "\"\r\n") ? "<reason>" : r->again) : util_xstrdup("");
    const char **parts = util_xcalloc(n, sizeof *parts);
    size_t least = 0;
    double best = 0;
    for (size_t i = 0; i < n; i++) {
        TestUsual u;
        parts[i] = l[i]->part;
        if (test_store_usual(r->store, t->name, l[i]->part, &u) && (best <= 0 || u.need < best)) best = u.need, least = i;
    }
    say("REFUSED %s: about %s expected, and the limit of %s is %s. Nothing of it was started.", names, time, t->name, limit);
    if (n > 1) {
        slow = slowest(r, t, parts, n);
        if (*slow) say("  The slowest parts: %s.", slow);
        free(slow);
    }
    if (test_registry_uses_game(t)) say_frames(r, l, n);
    if (n > 1) say("Run only the part your question is about:  mvc2_test run %s/%s%s", t->name, l[least]->part, more);
    else if (test_registry_uses_game(t)) say("A probe may answer your question sooner:  mvc2_test probe <jobs file>");
    say("Or run it all, with a reason for the user to read:  mvc2_test run %s%s%s --long \"<reason>\"%s", t->name,
        n == 1 && !t->whole ? "/" : "", n == 1 && !t->whole ? l[0]->part : "", more);
    say("  \"To be sure\", \"final check\" and \"review\" are no reasons. How to make it faster: docs/TESTING.md");
    free(parts);
    free(more);
    free(names);
    free(time);
    free(limit);
}

/* ---- times ---- */

typedef struct {
    const TestDef *t;
    Estimate e;
    char *slow;
} Row;

static int longest_first(const void *a, const void *b)
{
    const Row *x = a, *y = b;
    if (x->e.known != y->e.known) return x->e.known ? -1 : 1;
    if (x->e.clock < y->e.clock) return 1;
    if (x->e.clock > y->e.clock) return -1;
    return strcmp(x->t->name, y->t->name);
}

int test_run_times(Run *r)
{
    Row *rows = util_xcalloc(r->ndefs + 1, sizeof *rows);
    int width = 0;
    for (size_t i = 0; i < r->ndefs; i++) {
        const TestDef *t = &r->defs[i];
        Item *items = util_xcalloc(t->parts.n, sizeof *items), **l = util_xcalloc(t->parts.n, sizeof *l);
        for (size_t k = 0; k < t->parts.n; k++) items[k] = (Item){.t = t, .part = t->parts.v[k]}, l[k] = &items[k];
        rows[i] = (Row){.t = t, .e = test_run_estimate(r, l, t->parts.n, true)};
        rows[i].slow = slowest(r, t, (const char *const *)t->parts.v, t->parts.n);
        if ((int)strlen(t->name) > width) width = (int)strlen(t->name);
        free(items);
        free(l);
    }
    if (r->ndefs) qsort(rows, r->ndefs, sizeof *rows, longest_first);
    for (size_t i = 0; i < r->ndefs; i++) {
        const TestDef *t = rows[i].t;
        char *time = test_run_duration(rows[i].e.clock), *limit = test_run_duration((double)t->limit_s);
        StrBuf sb;
        sb_init(&sb);
        if (!t->whole) sb_printf(&sb, "  %zu parts", t->parts.n);
        if (!t->whole && rows[i].e.untimed) sb_printf(&sb, ", %zu never timed", rows[i].e.untimed);
        if (!t->whole && *rows[i].slow) sb_printf(&sb, ", the slowest %s", rows[i].slow);
        if (test_run_too_long(t, &rows[i].e)) sb_puts(&sb, "  OVER ITS LIMIT");
        say("%-*s  %-8s limit %s%*s%s", width, t->name, rows[i].e.known ? time : "not run", limit,
            sb.len ? 7 - (int)strlen(limit) : 0, "", sb.s);
        sb_free(&sb);
        free(time);
        free(limit);
        free(rows[i].slow);
    }
    free(rows);
    return TEST_EXIT_PASS;
}

/* ---- log ---- */

int test_run_log(Run *r)
{
    char *text = test_store_log_text(r->store);
    StrList lines = util_py_splitlines(text ? text : "", false);
    size_t told = 0;
    for (size_t i = lines.n; i-- > 0;) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (f.n == 6) {
            char *s = strcmp(f.v[5], "-") == 0 ? util_xstrdup("time not known") : test_run_duration(atof(f.v[5]));
            say("%.16s  %-7s  %s  %s  (%s, %s)", f.v[0], f.v[3], f.v[2], f.v[4], s, f.v[1]);
            free(s);
            told++;
        }
        strlist_free(&f);
    }
    if (told) say("%zu line%s, the newest first; times are UTC. The file: %s/overrides.txt", told, told == 1 ? "" : "s", test_store_folder(r->store));
    else say("No run was overridden or stopped.");
    strlist_free(&lines);
    free(text);
    return TEST_EXIT_PASS;
}
