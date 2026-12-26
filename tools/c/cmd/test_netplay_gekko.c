/* test_netplay_gekko: the loopback checks of the game's own netplay session (ports/port/net/net_play.c, on GekkoNet),
 * two copies of `mvc2dc.exe --host PORT` and `--join 127.0.0.1:PORT` on one machine, minimized, hidden and without
 * focus (a test run: MVC2_FRAMES set, so the game hides its own window too). The two copies play a press list that
 * reaches a fight, each its own half of it, and each scenario reads the two mvc2.log files and the two
 * MVC2_NET_LOG files (the checksums of the saved frames).
 *
 *   rollback  the default session: rollback with auto delay; the state list is read, the two sides' data agree, no
 *             desync, the two checksum logs agree on every frame both have.
 *   delay     MVC2_NET_MODE=delay: the delay-based session (no state saved, only hashed: state_sums_only).
 *   lag       rollback under MVC2_NET_LAG=40,15,5 (delay, jitter, loss): rollbacks happen; still no desync.
 *   desync    side 2 alone holds left for 30 frames from frame DESYNC_FRAME (MVC2_NET_TEST_DESYNC): both sides find
 *             `frame N differs`, count desyncs and end the session.
 *   stress    one process, no --host or --join, MVC2_NET_STRESS=8: GekkoNet's stress session runs 8 frames back and
 *             again each frame and compares the checksums.
 *             It alone draws its frames; the others start with 0:nodraw, and run and compare the same without.
 *
 *   layouts   rollback, side 1 with MVC2_SELECT_LAYOUT=2 and side 2 with 3: each side's cursor moves over the select by
 *             its own player's screen; both sides hold the same two layouts and stay in step.
 *   trace     rollback with side 1 alone started with MVC2_GUARD_TRACE=1 and MVC2_HOP_TRACE=1: a peer that traces must not
 *             change what the two sides compare (the trace statics are not in the state list).
 *   patch     rollback with both sides started with --patch <the default patch's id> (ports/build/gen/patch_api/
 *             patch_id.txt): the program runs from the patch's DLL, whose state names are the executable's.
 *   patch_old both sides started with --patch <another patch of ports/build-dist/patches>: rollback needs the state's
 *             names, which only the default patch has, so each refuses before it connects, in words that name the
 *             patch; no session starts.
 *   patch_mix the host with --patch <the default patch>, the joiner without (the executable's own program): the
 *             hello carries where the program runs from, so the host refuses it and the joiner says the two sides
 *             play different patches.
 *   play_mix  the host started with MVC2_PDS_TEST=1, one of the 14 MVC2_ switches that change play (the hello carries a hash of
 *             them, `settings_hash` in net_play.c), the joiner without: the host refuses the hello and the joiner says
 *             the two sides run with different MVC2_ switches; no session starts. The host is stopped once it has refused.
 *
 *   test_netplay_gekko [--game DIR] [--report FILE] [rollback|delay|lag|desync|stress|layouts|trace|patch|patch_old|patch_mix|play_mix ...]
 *                                                                                   (default: all)
 *
 * With --game the game is that of DIR, a run folder that mvc2_test prepared, and exit code 2 says that a
 * game could not be started or did not end in time, which is no verdict.
 * Such a folder has the default patch alone, so patch_old cannot be played there.
 *
 * Each run ends by writing a report (FILE, or report.txt in the scratch folder; the last line printed says where) in
 * two sections: "Results" (deterministic: each scenario and each of its checks, PASS or FAIL, no count that depends on
 * timing) and "Run metadata" (times, durations, ports, each side's frame, rollback and checksum counts, the build).
 * The program exits 1 when a check failed. Without NETGEKKO_KEEP the scratch folder keeps only the report; with it,
 * every log and config folder stays. NETGEKKO_FRAMES sets MVC2_FRAMES for the scenarios (default FRAMES).
 *
 * It starts the game, so it is not part of tools_c_tests; it needs the port built and installed in ports/build-dist
 * (the disc included). Windows only. */
#include <winsock2.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#include "netplay_test.h"
#include "pyre.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* what a run of any scenario plays: a test run's frames, the clock both sides must share, and the press list (the
 * graphics test's: title, mode select, the two sides' picks, then the fight; p2: entries are the joiner's) */
#define FRAMES 4600
#define CLOCK "1700000000"
#define PRESS                                                                                                        \
    "300:start,500:start,700:start,900:start,1000:b1,1100:right,1200:b1,1300:right,1400:b1,1600:b1,1700:start,"       \
    "1800:p2:start,2000:p2:b1,2100:p2:right,2200:p2:b1,2300:p2:right,2400:p2:b1,2600:p2:b1,2700:p2:start,"            \
    "2900:b1,2900:p2:b1,3050:b1,3050:p2:b1,3200:b1,3200:p2:b1,3350:b1,3350:p2:b1,3500:b1,3500:p2:b1,"                \
    "3650:b1,3650:p2:b1,3800:b1,3800:p2:b1,3950:b1,3950:p2:b1,4100:b1,4100:p2:b1,4250:b1,4250:p2:b1,"                \
    "4400:b1,4400:p2:b1"
#define DESYNC_FRAME "3300"
/* a session that agrees the two sides' checksums has this many lines with a sum, at least (settled by the first run) */
#define MIN_SUMS 20
/* frames at the end of the shorter checksum log that a side may hold unconfirmed: not compared */
#define TAIL_SKIP 40
/* a session that ended this many frames before the run's end was cut short (a busy PC drops one now and then) */
#define END_SKIP 100

enum { PATCH_NONE, PATCH_DEFAULT, PATCH_OLDER };
enum { REFUSE_NONE, REFUSE_NAMES, REFUSE_MISMATCH, REFUSE_PLAY };

typedef struct {
    const char *name;
    const char *what;
    bool stress;     /* one process, no --host or --join */
    bool ranges;     /* the rollback session reads the state list (a `state: N ranges` line) */
    bool delay;      /* the delay-based session */
    bool desync;     /* the sides are made to differ: a desync is the expected result */
    const char *const *env[3]; /* extra environment, "NAME", "value", ..., NULL: [0] both sides, [1] side 1, [2] side 2 */
    int timeout_s;
    int patch[2];  /* the patch each side starts with (--patch): PATCH_NONE, PATCH_DEFAULT, PATCH_OLDER */
    int refusal;   /* the expected end is a refusal before any session: REFUSE_NAMES, REFUSE_MISMATCH, REFUSE_PLAY */
} Scenario;


static const char *const ENV_DELAY[] = {"MVC2_NET_MODE", "delay", NULL};
static const char *const ENV_LAG[] = {"MVC2_NET_LAG", "40,15,5", NULL};
static const char *const ENV_DESYNC[] = {"MVC2_NET_TEST_DESYNC", DESYNC_FRAME, NULL};
static const char *const ENV_STRESS[] = {"MVC2_NET_STRESS", "8", NULL};
static const char *const ENV_GLOBE[] = {"MVC2_SELECT_LAYOUT", "2", NULL};
static const char *const ENV_SPREAD[] = {"MVC2_SELECT_LAYOUT", "3", NULL};
static const char *const ENV_TRACE[] = {"MVC2_GUARD_TRACE", "1", "MVC2_HOP_TRACE", "1", NULL};
static const char *const ENV_PLAY[] = {"MVC2_PDS_TEST", "1", NULL};

#define NO_PATCH {PATCH_NONE, PATCH_NONE}, REFUSE_NONE

static const Scenario SCENARIOS[] = {
    {"rollback", "rollback, auto delay", false, true, false, false, {NULL, NULL, NULL}, 300, NO_PATCH},
    {"delay", "delay-based (MVC2_NET_MODE=delay)", false, false, true, false, {ENV_DELAY, NULL, NULL}, 300, NO_PATCH},
    {"lag", "rollback under MVC2_NET_LAG=40,15,5", false, true, false, false, {ENV_LAG, NULL, NULL}, 300, NO_PATCH},
    {"desync", "side 2 holds left from frame " DESYNC_FRAME " (MVC2_NET_TEST_DESYNC)", false, true, false, true,
     {NULL, NULL, ENV_DESYNC}, 300, NO_PATCH},
    {"stress", "one process, MVC2_NET_STRESS=8", true, false, false, false, {ENV_STRESS, NULL, NULL}, 300, NO_PATCH},
    {"layouts", "rollback, side 1 picks in the Globe's layout and side 2 in the Spread's (MVC2_SELECT_LAYOUT=2 and 3)", false,
     true, false, false, {NULL, ENV_GLOBE, ENV_SPREAD}, 300, NO_PATCH},
    {"trace", "rollback, side 1 alone with MVC2_GUARD_TRACE=1 and MVC2_HOP_TRACE=1 (a peer that traces)", false, true, false,
     false, {NULL, ENV_TRACE, NULL}, 300, NO_PATCH},
    {"patch", "rollback, both sides with --patch <the default patch>", false, true, false, false, {NULL, NULL, NULL}, 300,
     {PATCH_DEFAULT, PATCH_DEFAULT}, REFUSE_NONE},
    {"patch_old", "both sides with --patch <an older patch>: refused, no session", false, false, false, false,
     {NULL, NULL, NULL}, 120, {PATCH_OLDER, PATCH_OLDER}, REFUSE_NAMES},
    {"patch_mix", "the host with --patch <the default patch>, the joiner without: refused, no session", false, false,
     false, false, {NULL, NULL, NULL}, 150, {PATCH_DEFAULT, PATCH_NONE}, REFUSE_MISMATCH},
    {"play_mix", "the host with MVC2_PDS_TEST=1 (a switch that changes play), the joiner without: refused, no session", false,
     false, false, false, {NULL, ENV_PLAY, NULL}, 150, {PATCH_NONE, PATCH_NONE}, REFUSE_PLAY},
};

/* ---- checks ---- */

#define MAX_CHECKS 96

typedef struct {
    char *name[MAX_CHECKS];
    bool ok[MAX_CHECKS];
    int n;
} Checks;

static void check(Checks *c, bool ok, const char *fmt, ...) UTIL_PRINTF(3, 4);

static void check(Checks *c, bool ok, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    if (c->n >= MAX_CHECKS) util_die("too many checks");
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    c->name[c->n] = sb.s;
    c->ok[c->n] = ok;
    c->n++;
}

static bool checks_pass(const Checks *c)
{
    for (int i = 0; i < c->n; i++)
        if (!c->ok[i]) return false;
    return c->n > 0;
}

/* ---- what one scenario leaves for the report's metadata ---- */

typedef struct {
    char *name;
    bool known;
    Checks checks;
    double seconds;
    int port;
    char *frames[2], *rollbacks[2], *build[2], *differs[2]; /* the counts and the first differing frame, from the logs */
    int sums[2], nonzero[2], compared;
} Outcome;

static char *g_repo, *g_dist;
static const char *g_game; /* --game's folder, or NULL */

static bool has(const char *log, const char *text)
{
    return strstr(log, text) != NULL;
}

static bool has_re(const char *log, const char *pattern)
{
    char *m = np_search(pattern, log, 0);
    bool r = m != NULL;
    free(m);
    return r;
}

/* ---- the checksum logs: "frame HEX" lines, a frame saved again after a rollback appears again ---- */

typedef struct {
    long *sum; /* by frame: -1 not seen, else the last value written */
    int top;   /* the highest frame seen, -1 for none */
    int cap;
    int lines, nonzero;
} Sums;

static void sums_free(Sums *s)
{
    free(s->sum);
    memset(s, 0, sizeof *s);
}

static void sums_load(Sums *s, const char *path)
{
    char *text = np_read_text(path), *p;
    memset(s, 0, sizeof *s);
    s->top = -1;
    if (!text) return;
    for (p = text; *p;) {
        int f;
        unsigned v;
        char *eol = strchr(p, '\n');
        if (sscanf(p, "%d %x", &f, &v) == 2 && f >= 0 && f < 1000000) {
            if (f >= s->cap) {
                int nc = f + 4096;
                s->sum = realloc(s->sum, (size_t)nc * sizeof *s->sum);
                if (!s->sum) util_die("out of memory");
                for (int i = s->cap; i < nc; i++) s->sum[i] = -1;
                s->cap = nc;
            }
            s->sum[f] = (long)v;
            if (f > s->top) s->top = f;
            s->lines++;
            if (v != 0) s->nonzero++;
        }
        if (!eol) break;
        p = eol + 1;
    }
    free(text);
}

/* frames both logs hold with a sum in each (0 is a frame that carries none): how many, and whether all are equal; the
 * last TAIL_SKIP frames of the shorter log are left out, a side's newest frames can still be a guess */
static bool sums_agree(const Sums *a, const Sums *b, int *compared, int *first_bad)
{
    int top = a->top < b->top ? a->top : b->top;
    bool ok = true;
    *compared = 0;
    *first_bad = -1;
    for (int f = 0; f <= top - TAIL_SKIP; f++) {
        if (f >= a->cap || f >= b->cap || a->sum[f] <= 0 || b->sum[f] <= 0) continue;
        (*compared)++;
        if (a->sum[f] != b->sum[f]) {
            if (ok) *first_bad = f;
            ok = false;
        }
    }
    return ok;
}

/* why a session ended early is only in the game's log, which goes with the run: its last netplay lines, printed */
#define TAIL_LINES 14
static void print_netplay_tail(const char *log, int side, int got)
{
    const char *line[TAIL_LINES];
    size_t n = 0;
    for (const char *p = strstr(log, "netplay: "); p; p = strstr(p + 1, "netplay: ")) line[n++ % TAIL_LINES] = p;
    printf("    side %d ended at frame %d; its log's last netplay lines:\n", side, got);
    for (size_t k = n > TAIL_LINES ? n - TAIL_LINES : 0; k < n; k++)
        printf("      %.*s\n", (int)strcspn(line[k % TAIL_LINES], "\r\n"), line[k % TAIL_LINES]);
}

/* ---- a run of the scenario's processes ---- */

typedef struct {
    char *dir, *cfg[2], *net[2];
    NpChild proc[2];
    int n;
} Run;

/* the environment of side i (0 or 1): the common part, then the scenario's for both sides, then for this side */
static size_t build_env(const Scenario *s, int i, const Run *r, const char *frames, const char **out, size_t max)
{
    size_t n = 0;
    const char *const *sets[2] = {s->env[0], s->env[1 + i]};
    out[n++] = "MVC2_FRAMES";
    out[n++] = frames;
    out[n++] = "MVC2_CLOCK";
    out[n++] = CLOCK;
    out[n++] = "MVC2_RENDERER";
    out[n++] = "soft";
    out[n++] = "MVC2_PRESS";
    /* nobody looks, so no frame is drawn, but in stress: its frames run again are not drawn and their sums must still be those
       of the drawn ones, which finds a drawing that changes the state */
    out[n++] = s->stress ? PRESS : "0:nodraw," PRESS;
    out[n++] = "MVC2_NET_LOG";
    out[n++] = r->net[i];
    for (int k = 0; k < 2; k++)
        for (size_t j = 0; sets[k] && sets[k][j]; j += 2) {
            if (n + 2 > max) util_die("too much environment");
            out[n++] = sets[k][j];
            out[n++] = sets[k][j + 1];
        }
    return n / 2;
}

static void run_free(Run *r)
{
    for (int i = 0; i < 2; i++) {
        np_child_kill_wait(&r->proc[i]);
        np_child_free(&r->proc[i]);
        free(r->cfg[i]);
        free(r->net[i]);
    }
    free(r->dir);
}

static char *side_log(const Run *r, int i)
{
    char *f = np_join(r->cfg[i], "mvc2.log"), *t = np_read_text(f);
    free(f);
    return t;
}

/* The ids of the patches (a patch is a folder of ports/build-dist/patches): the default one, which this build's
 * ports/build/gen/patch_api/patch_id.txt names, and the first other. NULL when there is none. Malloc'ed. */
static char *patch_default_id(void)
{
    char *p, *t, *e;
    if (g_game) return np_game_patch(g_game);
    p = np_join(g_repo, "ports\\build\\gen\\patch_api\\patch_id.txt");
    t = np_read_text(p);
    free(p);
    if (!t) return NULL;
    for (e = t + strlen(t); e > t && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' '); e--) e[-1] = 0;
    return t;
}

static char *patch_older_id(const char *dflt)
{
    char *dir = np_join(g_dist, "patches"), *r = NULL;
    StrList l = util_list_dir(dir, "umvsc2-*");
    for (size_t i = 0; i < l.n && !r; i++)
        if (!dflt || strcmp(l.v[i], dflt) != 0) r = util_xstrdup(l.v[i]);
    strlist_free(&l);
    free(dir);
    return r;
}

static void scenario_run(const Scenario *s, const char *tmp, const char *frames, Outcome *o)
{
    Run r;
    char *err = NULL, *logs[2] = {NULL, NULL}, *portstr = NULL, *peer = NULL;
    bool started = true, any_differs = false, any_counted = false, all_zero = true;
    Sums su[2] = {{0}, {0}};
    char *pid[2] = {NULL, NULL}, *dflt = NULL;
    double t0 = np_time();
    int sides = s->stress ? 1 : 2;
    memset(&r, 0, sizeof r);
    r.dir = np_join(tmp, s->name);
    util_mkdirs(r.dir);
    r.n = sides;
    for (int i = 0; i < 2; i++) {
        char *c = np_fmt("cfg%d", i + 1), *n = np_fmt("net%d.txt", i + 1), *nf = np_join(r.dir, n);
        r.cfg[i] = np_join(r.dir, c);
        r.net[i] = np_posix(nf);
        free(c);
        free(n);
        free(nf);
    }
    if (!s->stress) o->port = np_free_udp_port();
    portstr = np_fmt("%d", o->port);
    peer = np_fmt("127.0.0.1:%d", o->port);
    if (s->patch[0] || s->patch[1]) {
        dflt = patch_default_id();
        for (int i = 0; i < 2; i++)
            pid[i] = s->patch[i] == PATCH_DEFAULT ? (dflt ? util_xstrdup(dflt) : NULL)
                     : s->patch[i] == PATCH_OLDER ? patch_older_id(dflt) : NULL;
        for (int i = 0; i < sides; i++)
            if (s->patch[i] != PATCH_NONE) check(&o->checks, pid[i] != NULL, "side %d: the patch to start with is here", i + 1);
    }

    /* start: the host first, then the joining side (it keeps knocking until the host answers) */
    for (int i = 0; i < sides && started; i++) {
        const char *env[40];
        const char *args[4];
        size_t nargs = 0, nenv = build_env(s, i, &r, frames, env, sizeof env / sizeof env[0]);
        if (!s->stress) {
            args[nargs++] = i == 0 ? "--host" : "--join";
            args[nargs++] = i == 0 ? portstr : peer;
        }
        if (pid[i]) {
            args[nargs++] = "--patch";
            args[nargs++] = pid[i];
        }
        char *exe = np_join(g_dist, "mvc2dc.exe");
        started = np_spawn_mvc2dc(exe, g_dist, r.cfg[i], args, nargs, env, nenv, &r.proc[i], &err);
        free(exe);
        if (started && i == 0 && sides == 2) np_sleep(1.0);
    }
    check(&o->checks, started, "the game starts (%s)", s->stress ? "one process" : "two processes");
    if (!started) {
        free(err);
        goto done;
    }
    {
        /* wait for the two, one deadline for both; whichever has not ended is killed */
        double deadline = np_time() + s->timeout_s;
        bool timed_out = false, stopped = false;
        for (int i = 0; i < sides; i++) {
            double left = deadline - np_time();
            char *werr = NULL;
            if (left < 1) left = 1;
            if (i == 0 && s->refusal == REFUSE_PLAY) {
                /* the joining side is refused and ends within seconds; the host waits a minute for somebody else, which patch_mix
                   sits out, so this one is stopped once its log has the refusal */
                if (np_child_wait(&r.proc[1], (int)left, &werr)) {
                    char *log = side_log(&r, 0);
                    bool refused = log && has(log, "refused: ");
                    free(log);
                    if (refused) {
                        np_child_kill_wait(&r.proc[0]);
                        stopped = true;
                        continue;
                    }
                }
                free(werr);
                werr = NULL;
                left = deadline - np_time();
                if (left < 1) left = 1;
            }
            if (!np_child_wait(&r.proc[i], (int)left, &werr)) {
                timed_out = true;
                free(werr);
                np_child_kill_wait(&r.proc[i]);
            }
        }
        check(&o->checks, !timed_out, "%s", stopped ? "the joining side ends by itself within the time limit"
                                                         : "both sessions end by themselves within the time limit");
    }
    for (int i = 0; i < sides && !s->refusal; i++) {
        char *code = np_fmt("side %d exits 0", i + 1);
        check(&o->checks, r.proc[i].p.exited && r.proc[i].p.code == 0, "%s", code);
        free(code);
    }
    for (int i = 0; i < sides; i++) {
        char *f = np_join(r.cfg[i], "mvc2.log");
        bool there = util_file_exists(f);
        free(f);
        check(&o->checks, there, "side %d: mvc2.log is in its own folder", i + 1);
        logs[i] = side_log(&r, i);
        if (!logs[i]) logs[i] = util_xstrdup("");
    }
    if (s->refusal) {
        /* a refusal before any session: the words are in the logs, and nothing started */
        for (int i = 0; i < sides; i++) {
            int side = i + 1;
            check(&o->checks, !has(logs[i], "netplay: session with") && !has(logs[i], "netplay: started"),
                  "side %d: no session starts", side);
            if (s->refusal == REFUSE_NAMES) {
                check(&o->checks, has(logs[i], "only the default patch") && pid[i] && has(logs[i], pid[i]),
                      "side %d: the refusal says that only the default patch plays with rollback, and names the patch",
                      side);
            } else if (s->refusal == REFUSE_PLAY) {
                check(&o->checks, has(logs[i], i == 1 ? "The two sides run with different MVC2_ switches that change play"
                                                       : "refused: The two sides run with different MVC2_ switches that change play"),
                      "side %d: the refusal says that the two sides run with different MVC2_ switches that change play", side);
            } else if (i == 1) {
                check(&o->checks, has(logs[i], "The two sides play different patches"),
                      "side 2: the refusal says that the two sides play different patches");
            } else {
                check(&o->checks, has(logs[i], "refused: The two sides play different patches"),
                      "side 1: the host logs that it refused the hello for its patch");
            }
        }
        goto done;
    }
    for (int i = 0; i < sides; i++) {
        const char *log = logs[i];
        int side = i + 1;
        char *m;
        if (s->stress) {
            check(&o->checks, has(log, "netplay: the stress session"), "side %d: the stress session starts", side);
        } else {
            check(&o->checks, has(log, "netplay: session with"), "side %d: the session opens", side);
            check(&o->checks, has(log, "netplay: started"), "side %d: the session starts", side);
            check(&o->checks, has(log, "the two sides' data agree"), "side %d: the two sides' data agree", side);
            check(&o->checks, has(log, s->delay ? "netplay: delay-based," : "netplay: rollback,"),
                  "side %d: the session is %s", side, s->delay ? "delay-based" : "rollback");
        }
        if (s->ranges)
            check(&o->checks, has_re(log, "state: \\d+ ranges"), "side %d: the state list is read", side);
        else if (s->delay)
            check(&o->checks, !has_re(log, "state: \\d+ ranges"), "side %d: no state list (nothing is saved)", side);
        if (strcmp(s->name, "layouts") == 0)
            check(&o->checks, has(log, "the session's layouts are globe and spread"), "side %d: it holds both sides' layouts", side);
        check(&o->checks, has_re(log, "netplay: \\d+ frames"), "side %d: the end line is written", side);
        check(&o->checks, !has(log, "can't be kept"), "side %d: the state can be kept", side);
        check(&o->checks, !has(log, "not started in 60 s"), "side %d: it starts within 60 s", side);
        check(&o->checks, !has(log, "no frame for 10 s"), "side %d: no 10 s without a frame", side);
        any_differs = any_differs || has_re(log, "netplay: frame \\d+ differs");
        any_counted = any_counted || has_re(log, "netplay: [1-9]\\d* desyncs");
        all_zero = all_zero && has(log, "netplay: 0 desyncs");
        m = np_search("netplay: (\\d+) frames, (\\d+) run again \\((\\d+) loads; rollbacks (\\d+)", log, 1);
        o->frames[i] = m;
        {
            int want = s->desync ? atoi(DESYNC_FRAME) : atoi(frames) - END_SKIP, got = m ? atoi(m) : 0;
            check(&o->checks, got >= want, "side %d: it plays to frame %d", side, want);
            if (got < want) print_netplay_tail(log, side, got);
        }
        o->rollbacks[i] = np_search("netplay: \\d+ frames, \\d+ run again \\(\\d+ loads; rollbacks (\\d+)", log, 1);
        o->build[i] = np_search("netplay: build ([0-9A-F]+)", log, 1);
        o->differs[i] = np_search("netplay: frame (\\d+) differs", log, 1);
    }
    /* which side's log carries a desync varies run to run (the other may have seen the player leave first), so the
       desync checks are over the sides together */
    if (s->desync) {
        check(&o->checks, any_differs, "a side finds a frame that differs");
        check(&o->checks, any_counted, "a side counts its desyncs");
    } else {
        check(&o->checks, !any_differs, "no frame differs on either side");
        check(&o->checks, all_zero, "0 desyncs on every side");
    }
    for (int i = 0; i < sides; i++) {
        sums_load(&su[i], r.net[i]);
        o->sums[i] = su[i].lines;
        o->nonzero[i] = su[i].nonzero;
    }
    if (s->stress) {
        check(&o->checks, su[0].nonzero >= MIN_SUMS, "side 1: its checksum log has sums");
    } else if (!s->desync) {
        int bad, compared;
        bool agree = sums_agree(&su[0], &su[1], &compared, &bad);
        o->compared = compared;
        check(&o->checks, agree, "the two checksum logs agree on every frame both have");
        check(&o->checks, su[0].nonzero >= MIN_SUMS && su[1].nonzero >= MIN_SUMS && compared >= MIN_SUMS,
              "both checksum logs have sums to compare");
    }
done:
    for (int i = 0; i < 2; i++) {
        sums_free(&su[i]);
        free(logs[i]);
        free(pid[i]);
    }
    free(dflt);
    free(portstr);
    free(peer);
    o->seconds = np_time() - t0;
    run_free(&r);
}

/* ---- the report ---- */

static void report_write(FILE *f, const Outcome *o, int n, const char *start, const char *end, double total,
                         const char *frames, const char *tmp)
{
    char *vpath = np_join(g_repo, "VERSION"), *version = np_read_text(vpath);
    int failed = 0;
    for (int i = 0; i < n; i++)
        if (!(o[i].known && checks_pass(&o[i].checks))) failed++;
    if (version) {
        char *nl = strpbrk(version, "\r\n");
        if (nl) *nl = 0;
    }
    fprintf(f, "# test_netplay_gekko\n\n## Results\n\n");
    fprintf(f, "overall: %s\n\n", failed ? "FAIL" : "PASS");
    for (int i = 0; i < n; i++) {
        fprintf(f, "scenario %s: %s\n", o[i].name, o[i].known && checks_pass(&o[i].checks) ? "PASS" : "FAIL");
        for (int k = 0; k < o[i].checks.n; k++)
            fprintf(f, "  [%s] %s\n", o[i].checks.ok[k] ? "PASS" : "FAIL", o[i].checks.name[k]);
        fprintf(f, "\n");
    }
    fprintf(f, "## Run metadata\n\n");
    fprintf(f, "started (UTC): %s\nended (UTC): %s\nduration: %.0f s\n", start, end, total);
    fprintf(f, "mod version: %s\nMVC2_FRAMES: %s\nscratch folder: %s\n\n", version ? version : "?", frames, tmp);
    for (int i = 0; i < n; i++) {
        if (!o[i].known) continue;
        fprintf(f, "scenario %s: %.0f s, port %d\n", o[i].name, o[i].seconds, o[i].port);
        for (int k = 0; k < 2; k++) {
            if (!o[i].frames[k] && !o[i].sums[k]) continue;
            fprintf(f, "  side %d: frames %s, rollbacks %s, checksum lines %d (%d with a sum), build %s, first frame that differs: %s\n", k + 1,
                    o[i].frames[k] ? o[i].frames[k] : "?", o[i].rollbacks[k] ? o[i].rollbacks[k] : "?", o[i].sums[k],
                    o[i].nonzero[k], o[i].build[k] ? o[i].build[k] : "?", o[i].differs[k] ? o[i].differs[k] : "none");
        }
        if (o[i].compared) fprintf(f, "  frames compared between the two checksum logs: %d\n", o[i].compared);
    }
    free(version);
    free(vpath);
}

static void utc(char *out, size_t n)
{
    time_t t = time(NULL);
    struct tm *g = gmtime(&t);
    strftime(out, n, "%Y-%m-%d %H:%M:%S", g);
}

int main(int argc, char **argv)
{
    const char *report = NULL, *keep = getenv("NETGEKKO_KEEP"), *frames = getenv("NETGEKKO_FRAMES");
    const char *names[N(SCENARIOS) + 8];
    int nnames = 0, failed = 0;
    char *tmp, *report_path, start[32], end[32], fbuf[16];
    Outcome *out;
    double t0 = np_time();
    FILE *f;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--report") == 0 && i + 1 < argc) {
            report = argv[++i];
        } else if (strcmp(argv[i], "--game") == 0 && i + 1 < argc) {
            g_game = argv[++i];
        } else if (nnames < (int)N(names)) {
            names[nnames++] = argv[i];
        }
    }
    if (nnames == 0)
        for (size_t i = 0; i < N(SCENARIOS); i++) names[nnames++] = SCENARIOS[i].name;
    if (!frames || !*frames) {
        snprintf(fbuf, sizeof fbuf, "%d", FRAMES);
        frames = fbuf;
    }
    g_repo = np_repo_root();
    g_dist = g_game ? util_xstrdup(g_game) : np_join(g_repo, "ports\\build-dist");
    tmp = np_mkdtemp("umvsc2_netgekko_");
    report_path = report ? util_xstrdup(report) : np_join(tmp, "report.txt");
    out = util_xcalloc((size_t)nnames, sizeof *out);
    utc(start, sizeof start);
    for (int k = 0; k < nnames; k++) {
        const Scenario *s = NULL;
        Outcome *o = &out[k];
        for (size_t i = 0; i < N(SCENARIOS); i++)
            if (strcmp(SCENARIOS[i].name, names[k]) == 0) s = &SCENARIOS[i];
        o->name = util_xstrdup(names[k]);
        o->known = s != NULL;
        if (s) {
            scenario_run(s, tmp, frames, o);
        } else {
            check(&o->checks, false, "the scenario exists");
        }
        printf("[NETGEKKO %s] %s (%.0f s)\n", o->name, o->known && checks_pass(&o->checks) ? "PASS" : "FAIL", o->seconds);
        for (int c = 0; c < o->checks.n; c++)
            if (!o->checks.ok[c]) printf("    FAIL: %s\n", o->checks.name[c]);
        fflush(stdout);
        if (!(o->known && checks_pass(&o->checks))) failed++;
        if (!(keep && *keep) && s) {
            char *d = np_join(tmp, s->name);
            np_rmtree(d);
            free(d);
        }
    }
    utc(end, sizeof end);
    f = fopen(report_path, "wb");
    if (f) {
        report_write(f, out, nnames, start, end, np_time() - t0, frames, tmp);
        fclose(f);
    } else {
        printf("cannot write the report %s\n", report_path);
        failed++;
    }
    if (keep && *keep) printf("[NETGEKKO] logs and config folders kept in %s\n", tmp);
    printf("[NETGEKKO] %s: %d of %d scenarios failed\nreport: %s\n", failed ? "FAIL" : "PASS", failed, nnames, report_path);
    return !failed ? 0 : g_game && np_no_verdict() ? 2 : 1;
}
