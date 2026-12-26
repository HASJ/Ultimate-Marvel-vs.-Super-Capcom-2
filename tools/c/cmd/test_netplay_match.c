/* test_netplay_match: the C port of the former tools/test_netplay_match.py (deleted after ac79b0e), the two-instance
 * loopback checks of netplay's one replay per match (no server needed).
 *
 * Each scenario starts two `mvc2dc.exe --p2p ... --net-bot` instances (minimized, hidden, no focus) over loopback and
 * reads their logs and replay files:
 *
 *   match     both peers play the bot's three matches under MVC2_NETSIM delay, jitter and loss; the two peers' files
 *             of each match are equal but for played_at_utc, carry the --net-name names, and each re-simulates alone.
 *   ahead     each side is held at the prediction limit when a match's end is reached (MVC2_NET_TEST_AHEAD).
 *   spoof     a third socket floods both peers with forged checksum and control packets; none may count.
 *   openfail  match 1's session fails to open on side 1 (MVC2_NET_TEST_FAIL_OPEN).
 *   kill      side 2 is killed in match 1's fight: the survivor keeps match 0 complete and match 1 flagged early.
 *   desync    side 2 flips a byte of its RAM in match 1: the match is flagged desynced on both peers.
 *
 *   test_netplay_match [--game DIR] [match|ahead|spoof|openfail|kill|desync ...]   (default: all)
 *   test_netplay_match --dump DIR   start nothing: write the byte products of the pure functions into DIR (np_dump)
 *
 * With --game the game is that of DIR, a run folder that mvc2_test prepared, and exit code 2 says that a
 * game could not be started or did not end in time, which is no verdict.
 *
 * Its printed lines, time-outs, environment variables (NETMATCH_KEEP) and exit code are the Python's. */
#include <winsock2.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "netplay_test.h"
#include "pyre.h"

#define END_FLAGS_OFFSET 182 /* header rules[0] */
#define P1_NAME_OFFSET 90
#define P2_NAME_OFFSET 122
#define EARLY 1
#define DESYNC 2

#define N(a) (sizeof(a) / sizeof((a)[0]))

static char *g_dist;

/* An exception ends the scenario: *err takes str(exc) and the cleanup runs. */
#define RAISE(...)                    \
    do {                              \
        *err = np_fmt(__VA_ARGS__);   \
        goto done;                    \
    } while (0)
#define ENSURE(cond, ...)                \
    do {                                 \
        if (!(cond)) RAISE(__VA_ARGS__); \
    } while (0)
#define TRY(call)              \
    do {                       \
        if (!(call)) goto done; \
    } while (0)

static const char *py_bool(bool b)
{
    return b ? "True" : "False";
}

/* text_at(data, off, n): the NUL-ended text at off, decoded with errors="replace". */
static char *text_at(const NpBytes *d, size_t off, size_t n)
{
    size_t end = off, lim = off + n < d->n ? off + n : d->n;
    if (off >= d->n) return util_xstrdup("");
    while (end < lim && d->b[end] != 0) end++;
    return proc_text((const char *)d->b + off, end - off, NULL);
}

/* data[i]: IndexError past the end. */
static bool byte_at(const NpBytes *d, size_t i, int *v, char **err)
{
    if (i >= d->n) {
        *err = util_xstrdup("index out of range");
        return false;
    }
    *v = d->b[i];
    return true;
}

/* ---- Pair: two instances of the series, side 1 and side 2 ---- */

typedef struct {
    char *dist, *exe, *tmp;
    char *rec[2], *cfg[2];
    int port[2];
    const char *names[2];
    const char *const *extra[2];
    size_t nextra[2];
    const char *const *env[2]; /* "NAME", "value" pairs */
    size_t nenv[2];
    NpChild proc[2];
} Pair;

static void pair_init(Pair *p, const char *tmp, const char *name)
{
    memset(p, 0, sizeof *p);
    p->dist = util_xstrdup(g_dist);
    p->exe = np_join(p->dist, "mvc2dc.exe");
    p->tmp = np_join(tmp, name);
    util_mkdirs(p->tmp);
    p->rec[0] = np_join(p->tmp, "p1.mvc2r");
    p->rec[1] = np_join(p->tmp, "p2.mvc2r");
    p->cfg[0] = np_join(p->tmp, "cfg1");
    p->cfg[1] = np_join(p->tmp, "cfg2");
    p->port[0] = np_free_udp_port();
    p->port[1] = np_free_udp_port();
    p->names[0] = "Alice";
    p->names[1] = "Bob";
}

static bool pair_start(Pair *p, int side, char **err)
{
    int i = side - 1;
    char *sidestr = np_fmt("%d", side), *port = np_fmt("%d", p->port[i]),
         *peer = np_fmt("127.0.0.1:%d", p->port[1 - i]), *rec = np_posix(p->rec[i]);
    const char *base[] = {"--p2p", sidestr, port, peer, "--net-bot", "--delay", "1", "--match-seed", "0x2468ACE1",
                          "--net-name", p->names[i], "--record", rec};
    const char **args = util_xcalloc(N(base) + p->nextra[i], sizeof *args);
    const char **env = util_xcalloc(6 + 2 * p->nenv[i], sizeof *env);
    size_t ne = 0;
    bool ok;
    memcpy(args, base, sizeof base);
    for (size_t k = 0; k < p->nextra[i]; k++) args[N(base) + k] = p->extra[i][k];
    env[ne++] = "MVC2_HEADLESS";
    env[ne++] = "1";
    env[ne++] = "MVC2_NET_TEST_ROUND30";
    env[ne++] = "1";
    env[ne++] = "MVC2_PRESS"; /* the files and the logs are read, no picture; the bot plays */
    env[ne++] = "0:nodraw";
    for (size_t k = 0; k < 2 * p->nenv[i]; k++) env[ne++] = p->env[i][k];
    ok = np_spawn_mvc2dc(p->exe, p->dist, p->cfg[i], args, N(base) + p->nextra[i], env, ne / 2, &p->proc[i], err);
    free(args);
    free(env);
    free(sidestr);
    free(port);
    free(peer);
    free(rec);
    return ok;
}

static bool pair_start_both(Pair *p, char **err)
{
    return pair_start(p, 1, err) && pair_start(p, 2, err);
}

static bool pair_wait(Pair *p, int timeout_s, char **err)
{
    for (int i = 0; i < 2; i++) {
        if (!p->proc[i].started) continue;
        if (!np_child_wait(&p->proc[i], timeout_s, err)) {
            proc_kill(&p->proc[i].p);
            proc_wait(&p->proc[i].p, PROC_INFINITE);
            return false;
        }
    }
    return true;
}

static void pair_kill_all(Pair *p)
{
    for (int i = 0; i < 2; i++) np_child_kill_wait(&p->proc[i]);
}

static void pair_free(Pair *p)
{
    pair_kill_all(p);
    for (int i = 0; i < 2; i++) {
        np_child_free(&p->proc[i]);
        free(p->rec[i]);
        free(p->cfg[i]);
    }
    free(p->dist);
    free(p->exe);
    free(p->tmp);
}

static char *pair_log(const Pair *p, int side)
{
    char *f = np_join(p->cfg[side - 1], "mvc2.log"), *t = np_read_text(f);
    free(f);
    return t ? t : util_xstrdup("");
}

static char *pair_file(const Pair *p, int side, int n)
{
    const char *r = p->rec[side - 1];
    const char *dot = strrchr(r, '.');
    if (n == 0) return util_xstrdup(r);
    return np_fmt("%.*s_m%d%s", (int)(dot - r), r, n, dot);
}

static int code_of(const Pair *p, int side)
{
    return p->proc[side - 1].p.code;
}

/* ---- the checks ---- */

static bool check_match_files(Pair *pair, int matches, bool verify, char **err)
{
    bool ok = false;
    NpBytes da = {0}, db = {0}, wa = {0}, wb = {0};
    char *a = NULL, *b = NULL, *n1 = NULL, *n2 = NULL, *log = NULL;
    for (int n = 0; n < matches; n++) {
        int flags;
        bool ea, eb;
        a = pair_file(pair, 1, n);
        b = pair_file(pair, 2, n);
        ea = util_file_exists(a);
        eb = util_file_exists(b);
        ENSURE(ea && eb, "match %d: missing file (%s, %s)", n, py_bool(ea), py_bool(eb));
        TRY(np_read_bytes(a, &da, err));
        TRY(np_read_bytes(b, &db, err));
        wa = np_without_played_at(da.b, da.n);
        wb = np_without_played_at(db.b, db.n);
        ENSURE(np_bytes_equal(wa, wb), "match %d: the two peers' files differ", n);
        n1 = text_at(&da, P1_NAME_OFFSET, 32);
        n2 = text_at(&da, P2_NAME_OFFSET, 32);
        ENSURE(strcmp(n1, "Alice") == 0 && strcmp(n2, "Bob") == 0, "match %d: names %s/%s", n, n1, n2);
        TRY(byte_at(&da, END_FLAGS_OFFSET, &flags, err));
        ENSURE(flags == 0, "match %d: flags %d (a clean match has none)", n, flags);
        if (verify && (n == 0 || n == matches - 1)) {
            for (int side = 1; side <= (n == 0 ? 2 : 1); side++) {
                char *name = np_fmt("cfg_v%d%d", n, side), *cfg = np_join(pair->tmp, name), *f = pair_file(pair, side, n),
                     *fp = np_posix(f);
                const char *args[] = {"--replay-verify", fp};
                bool ran = np_run_mvc2dc(pair->exe, pair->dist, cfg, args, N(args), NULL, 0, 120, &log, err);
                free(name);
                free(cfg);
                free(f);
                free(fp);
                if (!ran) goto done;
                ENSURE(strstr(log, "REPLAY_VERIFY PASS"), "match %d (side %d) does not verify:\n%s", n, side,
                       np_tail(log, 600));
                free(log);
                log = NULL;
            }
        }
        free(a);
        free(b);
        free(n1);
        free(n2);
        a = b = n1 = n2 = NULL;
        np_bytes_free(&da);
        np_bytes_free(&db);
        np_bytes_free(&wa);
        np_bytes_free(&wb);
    }
    ok = true;
done:
    free(a);
    free(b);
    free(n1);
    free(n2);
    free(log);
    np_bytes_free(&da);
    np_bytes_free(&db);
    np_bytes_free(&wa);
    np_bytes_free(&wb);
    return ok;
}

/* ---- the scenarios: each returns true with *msg, or false with *err (str of the exception) ---- */

static bool scenario_match(const char *tmp, char **msg, char **err)
{
    static const char *const sim[] = {"MVC2_NETSIM", "delay_ms=40,jitter_ms=15,loss_pct=5"};
    Pair pair;
    bool ok = false;
    char *log = NULL, *rb = NULL, *f1 = NULL, *f2 = NULL;
    pair_init(&pair, tmp, "match");
    pair.env[0] = pair.env[1] = sim;
    pair.nenv[0] = pair.nenv[1] = 1;
    if (!pair_start_both(&pair, err) || !pair_wait(&pair, 480, err)) goto done;
    pair_kill_all(&pair);
    for (int side = 1; side <= 2; side++) {
        char *m;
        log = pair_log(&pair, side);
        m = np_search("NETPLAY_P2P PASS .*matches=3", log, 0);
        ENSURE(m, "side %d:\n%s", side, np_tail(log, 1500));
        free(m);
        ENSURE(code_of(&pair, side) == 0, "side %d exit %d", side, code_of(&pair, side));
        free(log);
        log = NULL;
    }
    TRY(check_match_files(&pair, 3, true, err));
    /* no stray fourth file */
    f1 = pair_file(&pair, 1, 3);
    f2 = pair_file(&pair, 2, 3);
    ENSURE(!util_file_exists(f1) && !util_file_exists(f2), "%s", "");
    log = pair_log(&pair, 1);
    rb = np_search("rollbacks=(\\d+)", log, 1);
    *msg = np_fmt("3 files per peer, equal but for played_at; rollbacks=%s", rb ? rb : "?");
    ok = true;
done:
    free(log);
    free(rb);
    free(f1);
    free(f2);
    pair_free(&pair);
    return ok;
}

static bool scenario_ahead(const char *tmp, char **msg, char **err)
{
    /* MVC2_NET_TEST_AHEAD: when a match's end is reached each side's wait for an input is answered "the prediction
     * window is full", as it is for a peer that is ahead by the whole window while the other, at the barrier, sends
     * nothing more. Without the fix each side waits 15 s and the connection is declared lost. */
    static const char *const hold[] = {"MVC2_NET_TEST_AHEAD", "1"};
    Pair pair;
    bool ok = false;
    char *log = NULL;
    pair_init(&pair, tmp, "ahead");
    pair.env[0] = pair.env[1] = hold;
    pair.nenv[0] = pair.nenv[1] = 1;
    if (!pair_start_both(&pair, err) || !pair_wait(&pair, 480, err)) goto done;
    pair_kill_all(&pair);
    for (int side = 1; side <= 2; side++) {
        char *m;
        size_t n;
        log = pair_log(&pair, side);
        ENSURE(!strstr(log, "prediction barrier timeout"), "side %d hit the prediction time-out:\n%s", side,
               np_tail(log, 1200));
        ENSURE(!strstr(log, "did not answer in 10 s"), "side %d timed out at the barrier:\n%s", side, np_tail(log, 1200));
        m = np_search("NETPLAY_P2P PASS .*matches=3", log, 0);
        ENSURE(m, "side %d:\n%s", side, np_tail(log, 1500));
        free(m);
        /* the fix's path: the wait for an input that never comes ends at the barrier, in each of the three matches */
        n = util_count(log, "the end was reached in the prediction wait");
        ENSURE(n == 3, "side %d: the wait ended at the barrier in %u of 3 matches\n%s", side, (unsigned)n,
               np_tail(log, 800));
        free(log);
        log = NULL;
    }
    TRY(check_match_files(&pair, 3, false, err));
    *msg = util_xstrdup("both sides held at the prediction limit at each match end: all three matches end, no time-out, "
                        "files equal");
    ok = true;
done:
    free(log);
    pair_free(&pair);
    return ok;
}

typedef struct {
    volatile LONG stop;
    volatile LONG sent;
    int port[2];
} Flood;

static DWORD WINAPI flood(LPVOID arg)
{
    Flood *fl = arg;
    WSADATA wd;
    SOCKET s;
    struct sockaddr_in a;
    size_t npk;
    NpBytes *pkts;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) return 1;
    s = socket(AF_INET, SOCK_DGRAM, 0);
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (s == INVALID_SOCKET || bind(s, (struct sockaddr *)&a, sizeof a) != 0) { /* a port that is neither peer's */
        WSACleanup();
        return 1;
    }
    pkts = np_forged_packets(&npk);
    while (!InterlockedCompareExchange(&fl->stop, 0, 0)) {
        for (size_t i = 0; i < npk; i++) {
            for (int k = 0; k < 2; k++) {
                struct sockaddr_in to;
                memset(&to, 0, sizeof to);
                to.sin_family = AF_INET;
                to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
                to.sin_port = htons((u_short)fl->port[k]);
                if (sendto(s, (const char *)pkts[i].b, (int)pkts[i].n, 0, (struct sockaddr *)&to, sizeof to) == SOCKET_ERROR)
                    goto out; /* the Python's thread ends on the exception sendto raises */
                InterlockedIncrement(&fl->sent);
            }
        }
        Sleep(50);
    }
out:
    for (size_t i = 0; i < npk; i++) np_bytes_free(&pkts[i]);
    free(pkts);
    closesocket(s);
    WSACleanup();
    return 0;
}

static bool scenario_spoof(const char *tmp, char **msg, char **err)
{
    Pair pair;
    Flood fl;
    HANDLE th = NULL;
    bool ok = false;
    char *log = NULL;
    pair_init(&pair, tmp, "spoof");
    fl.stop = 0;
    fl.sent = 0;
    fl.port[0] = pair.port[0];
    fl.port[1] = pair.port[1];
    if (!pair_start_both(&pair, err)) goto stop;
    th = CreateThread(NULL, 0, flood, &fl, 0, NULL);
    if (!th) {
        *err = util_xstrdup("can't start new thread");
        goto stop;
    }
    if (!pair_wait(&pair, 480, err)) goto stop;
    ok = true;
stop:
    InterlockedExchange(&fl.stop, 1);
    if (th) {
        WaitForSingleObject(th, 5000);
        CloseHandle(th);
    }
    pair_kill_all(&pair);
    if (!ok) goto done;
    ok = false;
    for (int side = 1; side <= 2; side++) {
        char *m;
        log = pair_log(&pair, side);
        ENSURE(!strstr(log, "NETPLAY_DESYNC") && strstr(log, "desyncs=0"), "side %d took forged packets:\n%s", side,
               np_tail(log, 1500));
        m = np_search("NETPLAY_P2P PASS .*matches=3", log, 0);
        ENSURE(m, "side %d:\n%s", side, np_tail(log, 1500));
        free(m);
        free(log);
        log = NULL;
    }
    TRY(check_match_files(&pair, 3, false, err));
    *msg = np_fmt("%ld forged packets from a stranger's port were all dropped: no desync, names and files intact",
                  (long)fl.sent);
    ok = true;
done:
    free(log);
    pair_free(&pair);
    return ok;
}

static bool scenario_openfail(const char *tmp, char **msg, char **err)
{
    static const char *const failopen[] = {"MVC2_NET_TEST_FAIL_OPEN", "1"};
    Pair pair;
    bool ok = false;
    char *log1 = NULL, *f = NULL;
    NpBytes d = {0};
    pair_init(&pair, tmp, "openfail");
    pair.env[0] = failopen;
    pair.nenv[0] = 1;
    if (!pair_start_both(&pair, err) || !pair_wait(&pair, 180, err)) goto done;
    pair_kill_all(&pair);
    log1 = pair_log(&pair, 1);
    ENSURE(strstr(log1, "the series fails: COULD NOT START THE NEXT MATCH"), "%s", np_tail(log1, 1200));
    ENSURE(strstr(log1, "NETPLAY_P2P FAIL"), "side 1 logged no NETPLAY_P2P FAIL:\n%s", np_tail(log1, 1200));
    ENSURE(pair.proc[0].p.exited && code_of(&pair, 1) != 0, "side 1 exits 0 after a failed session open");
    ENSURE(code_of(&pair, 2) != 0, "side 2 exits 0 although the other side left");
    for (int side = 1; side <= 2; side++) {
        int flags;
        f = pair_file(&pair, side, 0);
        ENSURE(util_file_exists(f), "side %d: match 0's file is gone", side);
        TRY(np_read_bytes(f, &d, err));
        TRY(byte_at(&d, END_FLAGS_OFFSET, &flags, err));
        ENSURE(flags == 0, "side %d: match 0 flagged", side);
        np_bytes_free(&d);
        free(f);
        f = NULL;
    }
    *msg = util_xstrdup("side 1 logs NETPLAY_P2P FAIL and exits non-zero, side 2 ends too, match 0 kept on both");
    ok = true;
done:
    free(log1);
    free(f);
    np_bytes_free(&d);
    pair_free(&pair);
    return ok;
}

static bool scenario_kill(const char *tmp, char **msg, char **err)
{
    Pair pair;
    bool ok = false;
    char *log = NULL, *f0 = NULL, *m1 = NULL, *m1p = NULL, *cfg = NULL;
    NpBytes d0 = {0}, d1 = {0};
    int flags;
    pair_init(&pair, tmp, "kill");
    if (!pair_start_both(&pair, err)) goto done;
    {
        double deadline = np_time() + 180;
        for (;;) {
            bool seen;
            log = pair_log(&pair, 1);
            seen = strstr(log, "match 1 starts") != NULL;
            free(log);
            log = NULL;
            if (!(np_time() < deadline) || seen) break;
            np_sleep(0.2);
        }
    }
    log = pair_log(&pair, 1);
    ENSURE(strstr(log, "match 1 starts"), "%s", np_tail(log, 800));
    free(log);
    log = NULL;
    np_sleep(6); /* into match 1's fight (a rematch: no select) */
    proc_kill(&pair.proc[1].p);
    proc_wait(&pair.proc[1].p, PROC_INFINITE);
    if (!np_child_wait(&pair.proc[0], 60, err)) goto done;
    pair_kill_all(&pair);
    ENSURE(code_of(&pair, 1) != 0, "the survivor of a lost connection exits 0");
    f0 = pair_file(&pair, 1, 0);
    TRY(np_read_bytes(f0, &d0, err));
    TRY(byte_at(&d0, END_FLAGS_OFFSET, &flags, err));
    ENSURE(flags == 0, "match 0 is complete and must not be flagged");
    m1 = pair_file(&pair, 1, 1);
    ENSURE(util_file_exists(m1), "the survivor kept no file for the match that was cut off");
    TRY(np_read_bytes(m1, &d1, err));
    TRY(byte_at(&d1, END_FLAGS_OFFSET, &flags, err));
    ENSURE(flags & EARLY, "the cut-off match is not flagged early");
    cfg = np_join(pair.tmp, "cfg_vk");
    m1p = np_posix(m1);
    {
        const char *args[] = {"--replay-verify", m1p};
        TRY(np_run_mvc2dc(pair.exe, pair.dist, cfg, args, N(args), NULL, 0, 120, &log, err));
    }
    ENSURE(strstr(log, "REPLAY_VERIFY PASS"), "%s", np_tail(log, 600));
    *msg = util_xstrdup("survivor: match 0 complete, match 1 kept flagged early and verifies");
    ok = true;
done:
    free(log);
    free(f0);
    free(m1);
    free(m1p);
    free(cfg);
    np_bytes_free(&d0);
    np_bytes_free(&d1);
    pair_free(&pair);
    return ok;
}

static bool scenario_desync(const char *tmp, char **msg, char **err)
{
    static const char *const desync_args[] = {"--net-test-desync", "400"};
    Pair pair;
    bool ok = false;
    int flagged = 0, flags;
    char *f = NULL, *log = NULL;
    NpBytes d = {0};
    pair_init(&pair, tmp, "desync");
    pair.extra[1] = desync_args;
    pair.nextra[1] = N(desync_args);
    if (!pair_start_both(&pair, err) || !pair_wait(&pair, 480, err)) goto done;
    pair_kill_all(&pair);
    for (int side = 1; side <= 2; side++) {
        f = pair_file(&pair, side, 1);
        if (util_file_exists(f)) {
            TRY(np_read_bytes(f, &d, err));
            TRY(byte_at(&d, END_FLAGS_OFFSET, &flags, err));
            if (flags & DESYNC) flagged++;
            np_bytes_free(&d);
        }
        free(f);
        f = NULL;
    }
    log = pair_log(&pair, 1);
    ENSURE(flagged == 2, "match 1 flagged desynced on %d of 2 peers\n%s", flagged, np_tail(log, 800));
    f = pair_file(&pair, 1, 0);
    TRY(np_read_bytes(f, &d, err));
    TRY(byte_at(&d, END_FLAGS_OFFSET, &flags, err));
    ENSURE(flags == 0, "%s", "");
    *msg = util_xstrdup("match 1 flagged desynced on both peers; match 0 clean");
    ok = true;
done:
    free(f);
    free(log);
    np_bytes_free(&d);
    pair_free(&pair);
    return ok;
}

typedef bool (*ScenarioFn)(const char *tmp, char **msg, char **err);

static const struct {
    const char *name;
    ScenarioFn fn;
} SCENARIOS[] = {{"match", scenario_match},       {"ahead", scenario_ahead}, {"spoof", scenario_spoof},
                 {"openfail", scenario_openfail}, {"kill", scenario_kill},   {"desync", scenario_desync}};

int main(int argc, char **argv)
{
    int failed = 0, nnames;
    const char **names;
    char *tmp;
    const char *keep;
    bool game = false;

    if (argc == 3 && strcmp(argv[1], "--dump") == 0) return np_dump(argv[2]);

    if (argc > 2 && strcmp(argv[1], "--game") == 0) {
        g_dist = util_xstrdup(argv[2]);
        game = true;
        argv += 2;
        argc -= 2;
    } else {
        char *repo = np_repo_root();
        g_dist = np_join(repo, "ports\\build-dist");
        free(repo);
    }
    if (argc > 1) {
        names = (const char **)(argv + 1);
        nnames = argc - 1;
    } else {
        static const char *all[N(SCENARIOS)];
        for (size_t i = 0; i < N(SCENARIOS); i++) all[i] = SCENARIOS[i].name;
        names = all;
        nnames = (int)N(SCENARIOS);
    }
    tmp = np_mkdtemp("umvsc2_netmatch_");
    for (int k = 0; k < nnames; k++) {
        const char *n = names[k];
        double t0 = np_time();
        char *msg = NULL, *err = NULL;
        ScenarioFn fn = NULL;
        bool ok;
        for (size_t i = 0; i < N(SCENARIOS); i++)
            if (strcmp(SCENARIOS[i].name, n) == 0) fn = SCENARIOS[i].fn;
        if (fn) {
            ok = fn(tmp, &msg, &err);
        } else {
            StrBuf sb;
            sb_init(&sb);
            np_repr_str(&sb, n);
            err = sb.s;
            ok = false;
        }
        if (ok) {
            printf("[NETMATCH %s] PASS (%.0f s): %s\n", n, np_time() - t0, msg);
        } else {
            failed++;
            printf("[NETMATCH %s] FAIL: %s\n", n, err ? err : "");
        }
        fflush(stdout);
        free(msg);
        free(err);
    }
    keep = getenv("NETMATCH_KEEP");
    if (keep && *keep)
        printf("[NETMATCH] logs and files kept in %s\n", tmp);
    else
        np_rmtree(tmp);
    free(tmp);
    free(g_dist);
    return !failed ? 0 : game && np_no_verdict() ? 2 : 1;
}
