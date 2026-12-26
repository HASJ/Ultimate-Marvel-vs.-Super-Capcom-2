/* test_netplay_e2e: the C port of the former tools/test_netplay_e2e.py (deleted after ac79b0e), the end-to-end check of
 * netplay: the coordinator server (netplay-server.exe), two game instances through its relay, the replay upload and
 * search, the leaderboard, the signed patch fetch, and a direct serverless P2P match.
 *
 *   test_netplay_e2e [--game DIR] run every step (it starts the server and the game, each hidden, none takes the focus)
 *   test_netplay_e2e --dump DIR   start nothing: write the byte products of the pure functions into DIR (np_dump)
 *
 * With --game the game is that of DIR, a run folder that mvc2_test prepared, and exit code 2 says that a
 * game could not be started or did not end in time, which is no verdict.
 * So says it when the server is missing or does not start.
 *
 * Its printed lines, steps, time-outs, environment variables and exit code are the Python's. A failure ends the run as
 * an exception ends the Python's: the games still running are killed, the server is stopped, the temporary directory is
 * removed, "<ExceptionType>: <message>" goes to standard error and the exit code is 1. The messages that the Python
 * builds from repr() of a dict show the JSON text here. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "netplay_test.h"
#include "pyre.h"
#include "sha256.h"
#include "test_inputs.h"

/* ---- the state a failure has to clean up (the Python's finally blocks and its TemporaryDirectory) ---- */

#define MAX_GAMES 8

static struct {
    char *tmp;
    NpChild srv;
    bool srv_live;
    bool game;   /* --game was given */
    bool unable; /* the server is missing or did not start */
    NpChild *games[MAX_GAMES];
} G;

static void track(NpChild *c)
{
    for (int i = 0; i < MAX_GAMES; i++) {
        if (!G.games[i]) {
            G.games[i] = c;
            return;
        }
    }
}

/* for pr in (...): if pr.poll() is None: pr.kill(); pr.wait() */
static void untrack_kill(NpChild *c)
{
    np_child_kill_wait(c);
    for (int i = 0; i < MAX_GAMES; i++)
        if (G.games[i] == c) G.games[i] = NULL;
}

/* srv_proc.terminate(); srv_proc.wait(timeout=5), and kill() when it is still running */
static void stop_server(void)
{
    if (!G.srv_live) return;
    G.srv_live = false;
    proc_kill(&G.srv.p);
    if (!proc_wait(&G.srv.p, 5000)) proc_kill(&G.srv.p);
    np_child_free(&G.srv);
}

static _Noreturn void fail(const char *type, char *msg)
{
    for (int i = 0; i < MAX_GAMES; i++)
        if (G.games[i]) untrack_kill(G.games[i]);
    stop_server();
    fflush(stdout);
    if (msg && *msg)
        fprintf(stderr, "%s: %s\n", type, msg);
    else
        fprintf(stderr, "%s\n", type);
    free(msg);
    if (G.tmp) np_rmtree(G.tmp);
    exit(G.game && (G.unable || np_no_verdict()) ? 2 : 1);
}

#define CHECK(cond, ...)                                                    \
    do {                                                                    \
        if (!(cond)) fail("AssertionError", np_fmt(__VA_ARGS__));           \
    } while (0)
#define CHECK0(cond)                                                        \
    do {                                                                    \
        if (!(cond)) fail("AssertionError", NULL);                          \
    } while (0)

/* ---- JSON as the Python reads it ---- */

static char *dumps(const PyJson *v)
{
    return v ? pyjson_dumps(v, -1, false, false) : util_xstrdup("None");
}

/* v[key]: KeyError when it is not there. */
static PyJson *key(const PyJson *v, const char *k)
{
    PyJson *r;
    if (pyjson_type(v) != PYJSON_OBJECT) fail("TypeError", np_fmt("not a dict: %s", dumps(v)));
    r = pyjson_obj_get(v, k);
    if (!r) fail("KeyError", np_fmt("'%s'", k));
    return r;
}

/* v.get(key), NULL when absent; AttributeError on a value that is no dict. */
static PyJson *get(const PyJson *v, const char *k)
{
    if (pyjson_type(v) != PYJSON_OBJECT) fail("AttributeError", np_fmt("object has no attribute 'get'"));
    return pyjson_obj_get(v, k);
}

/* f"{v}" */
static char *fmt_val(const PyJson *v)
{
    if (pyjson_type(v) == PYJSON_STRING) return util_xstrdup(pyjson_get_str(v));
    if (pyjson_type(v) == PYJSON_INT) return np_fmt("%lld", (long long)pyjson_get_int(v));
    return dumps(v);
}

static bool is_true(const PyJson *v)
{
    return v && pyjson_type(v) == PYJSON_BOOL && pyjson_get_bool(v);
}

static bool truthy(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(v);
    case PYJSON_INT: return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(v) != 0.0;
    case PYJSON_STRING: return pyjson_get_strlen(v) > 0;
    case PYJSON_ARRAY: return pyjson_arr_len(v) > 0;
    case PYJSON_OBJECT: return pyjson_obj_len(v) > 0;
    }
    return false;
}

static bool eq_str(const PyJson *v, const char *s)
{
    return pyjson_type(v) == PYJSON_STRING && strcmp(pyjson_get_str(v), s) == 0;
}

static double num(const PyJson *v)
{
    if (pyjson_type(v) == PYJSON_INT) return (double)pyjson_get_int(v);
    if (pyjson_type(v) == PYJSON_FLOAT) return pyjson_get_float(v);
    if (pyjson_type(v) == PYJSON_BOOL) return pyjson_get_bool(v) ? 1.0 : 0.0;
    fail("TypeError", np_fmt("not a number: %s", dumps(v)));
}

static size_t len_of(const PyJson *v)
{
    if (pyjson_type(v) == PYJSON_ARRAY) return pyjson_arr_len(v);
    if (pyjson_type(v) == PYJSON_OBJECT) return pyjson_obj_len(v);
    if (pyjson_type(v) == PYJSON_STRING) return pyjson_get_strlen(v);
    fail("TypeError", np_fmt("object has no len(): %s", dumps(v)));
}

static PyJson *int_list(const int *v, size_t n)
{
    PyJson *a = pyjson_new_array();
    for (size_t i = 0; i < n; i++) pyjson_arr_append(a, pyjson_new_int(v[i]));
    return a;
}

/* ---- calls that raise in the Python ---- */

static int http_json(const char *method, const char *url, const char *token, PyJson *body, PyJson **out)
{
    int st = 0;
    char *err = NULL;
    bool ok = np_http_json(method, url, token, body, &st, out, &err);
    pyjson_free(body);
    if (!ok) fail("urllib.error.URLError", err);
    return st;
}

static int http_bytes(const char *method, const char *url, const NpBytes *body, NpBytes *out)
{
    int st = 0;
    char *err = NULL;
    if (!np_http_bytes(method, url, body ? body->b : NULL, body ? body->n : 0, NULL, &st, out, &err))
        fail("urllib.error.HTTPError", err);
    return st;
}

static NpBytes read_bytes(const char *path)
{
    NpBytes b;
    char *err = NULL;
    if (!np_read_bytes(path, &b, &err)) fail("FileNotFoundError", err);
    return b;
}

/* Path.read_text(encoding="utf-8"): FileNotFoundError when it is not there. */
static char *read_text(const char *path)
{
    char *t = np_read_text(path);
    if (!t) {
        NpBytes b;
        char *err = NULL;
        if (!np_read_bytes(path, &b, &err)) fail("FileNotFoundError", err);
        np_bytes_free(&b);
        t = util_xstrdup("");
    }
    return t;
}

static void write_bytes(const char *path, const NpBytes *b)
{
    if (!util_write_bytes(path, b->b, b->n)) fail("OSError", np_fmt("cannot write %s", path));
}

static void spawn(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                  const char *const *env, size_t nenv, NpChild *c)
{
    char *err = NULL;
    if (!np_spawn_mvc2dc(mvc2dc, dist, cfg, args, nargs, env, nenv, c, &err)) fail("FileNotFoundError", err);
    track(c);
}

static void wait_child(NpChild *c, int timeout_s)
{
    char *err = NULL;
    if (!np_child_wait(c, timeout_s, &err)) fail("subprocess.TimeoutExpired", err);
}

static char *run_mvc2dc(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                        const char *const *env, size_t nenv)
{
    char *log = NULL, *err = NULL;
    if (!np_run_mvc2dc(mvc2dc, dist, cfg, args, nargs, env, nenv, 120, &log, &err)) fail("RuntimeError", err);
    return log;
}

/* a match that a side ended with an error: fails with what each side's log says of its end */
static void fail_match(const char *match, const char *cfg1, const char *cfg2, int code1, int code2)
{
    char *f1 = np_join(cfg1, "mvc2.log"), *f2 = np_join(cfg2, "mvc2.log"), *t1 = np_read_text(f1), *t2 = np_read_text(f2);
    char *end1 = np_search("NETPLAY_P2P [A-Z]+ .*", t1 ? t1 : "", 0), *end2 = np_search("NETPLAY_P2P [A-Z]+ .*", t2 ? t2 : "", 0);
    fail("AssertionError", np_fmt("the %s match ended with (%d, %d)\n%s\n%s", match, code1, code2,
                                  end1 ? end1 : "side 1 says nothing", end2 ? end2 : "side 2 says nothing"));
}

static char *sha256_of(const NpBytes *b)
{
    char hex[65];
    sha256_hex_of(b->b, b->n, hex);
    return util_xstrdup(hex);
}

#define N(a) (sizeof(a) / sizeof((a)[0]))

int main(int argc, char **argv)
{
    char *repo, *ws_root, *dist_dir, *mvc2dc, *server_exe, *base_url, *tmp;
    int http_port, udp_port, p1_udp, p2_udp, st;
    PyJson *r1, *r2, *upd, *lg, *lob, *jres, *rep_res = NULL, *lb, *real_info, *found_win, *found_lose, *h;
    const char *p1_id, *p1_tok, *p2_id, *p2_tok;
    char *code, *ikey, *patch_id, *replay_id, *uri, *sha1, *sha2, *m1, *m2, *tm, *host_uri = NULL;
    NpBytes b = {0}, rep1b, rep2b, ko, dl;
    NpChild host_proc, proc1, proc2, sl_p1, sl_p2;
    bool sl_p2_started = false;

    if (argc == 3 && strcmp(argv[1], "--dump") == 0) return np_dump(argv[2]);

    repo = np_repo_root();
    ws_root = np_parent(repo);
    G.game = argc == 3 && strcmp(argv[1], "--game") == 0;
    dist_dir = G.game ? util_xstrdup(argv[2]) : np_join(repo, "ports\\build-dist");
    mvc2dc = np_join(dist_dir, "mvc2dc.exe");
    server_exe = np_join(ws_root, "netplay-server\\bin\\netplay-server.exe");
    if (!util_file_exists(server_exe)) {
        /* a git worktree (wt/<name>) sits one level below the workspace that holds netplay-server/ */
        char *up = np_parent(ws_root);
        free(server_exe);
        server_exe = np_join(up, "netplay-server\\bin\\netplay-server.exe");
        free(up);
    }
    if (!util_file_exists(server_exe)) { /* or the worktree lies somewhere else: beside the main checkout then */
        char *err = NULL, *up = test_inputs_beside_main(repo, &err);
        if (up) {
            free(server_exe);
            server_exe = np_join(up, "netplay-server\\bin\\netplay-server.exe");
        }
        free(up);
        free(err);
    }
    G.unable = true;
    if (!util_file_exists(mvc2dc)) fail("FileNotFoundError", np_fmt("Missing %s", mvc2dc));
    if (!util_file_exists(server_exe)) fail("FileNotFoundError", np_fmt("Missing %s", server_exe));

    tmp = G.tmp = np_mkdtemp("umvsc2_e2e_");
    http_port = np_free_tcp_port();
    udp_port = np_free_udp_port();
    p1_udp = np_free_udp_port();
    p2_udp = np_free_udp_port();
    base_url = np_fmt("http://127.0.0.1:%d", http_port);

    {
        StrList env = proc_env_current();
        char *s, *e2e_db = np_join(tmp, "e2e.db"), *blobs = np_join(tmp, "blobs"), *patches = np_join(dist_dir, "patches");
        char *perr = NULL;
        const char *sargv[1];
        ProcSpawnOptions opt;
        unsigned long werr = 0;
        s = np_fmt("127.0.0.1:%d", http_port);
        proc_env_set(&env, "HTTP_ADDR", s);
        free(s);
        s = np_fmt("127.0.0.1:%d", udp_port);
        proc_env_set(&env, "UDP_PORT", s);
        free(s);
        s = np_posix(e2e_db);
        {
            char *u = np_fmt("sqlite://%s", s);
            proc_env_set(&env, "DATABASE_URL", u);
            free(u);
        }
        free(s);
        s = np_posix(blobs);
        proc_env_set(&env, "BLOB_STORE_DIR", s);
        free(s);
        s = np_posix(patches);
        proc_env_set(&env, "PATCHES_DIR", s);
        free(s);
        proc_env_set(&env, "RELAY_PUBLIC_HOST", "127.0.0.1");
        proc_env_set(&env, "PUBLIC_BASE_URL", base_url);
        memset(&opt, 0, sizeof opt);
        opt.env = (const char *const *)env.v;
        opt.nenv = env.n;
        opt.cwd = tmp;
        opt.creation_flags = NP_CREATE_NO_WINDOW;
        opt.show_window = -1;
        opt.std_nul = true;
        sargv[0] = server_exe;
        if (!proc_spawn(sargv, 1, &opt, &G.srv.p, &perr, &werr))
            fail("FileNotFoundError", np_fmt("[WinError %lu] %s", werr, perr));
        G.srv.started = true;
        G.srv_live = true;
        strlist_free(&env);
        free(e2e_db);
        free(blobs);
        free(patches);
    }

    {
        bool healthy = false;
        char *url = np_fmt("%s/healthz", base_url);
        for (int i = 0; i < 50 && !healthy; i++) {
            char *err = NULL;
            h = NULL;
            if (np_http_json("GET", url, NULL, NULL, &st, &h, &err) && st == 200 && pyjson_type(h) == PYJSON_OBJECT &&
                truthy(pyjson_obj_get(h, "ok")))
                healthy = true;
            free(err);
            pyjson_free(h);
            if (!healthy) np_sleep(0.1);
        }
        free(url);
        if (!healthy) fail("RuntimeError", util_xstrdup("netplay-server failed health check"));
        G.unable = false;
    }

    /* 1. Stationary ID registration, mutable display name, Argon2id login */
    {
        static const int pin_a[] = {0, 2, 4, 1, 5, 7}, pin_b[] = {9, 8, 7, 6, 5, 4};
        char *url = np_fmt("%s/api/v1/auth/register", base_url);
        PyJson *body = pyjson_new_object();
        pyjson_obj_set(body, "display_name", pyjson_new_cstr("E2E_Alpha"));
        pyjson_obj_set(body, "pin_inputs", int_list(pin_a, N(pin_a)));
        st = http_json("POST", url, NULL, body, &r1);
        CHECK(st == 201 && pyjson_type(key(r1, "player_id")) == PYJSON_STRING &&
                  util_startswith(pyjson_get_str(key(r1, "player_id")), "P-"),
              "(%d, %s)", st, dumps(r1));
        body = pyjson_new_object();
        pyjson_obj_set(body, "display_name", pyjson_new_cstr("E2E_Beta"));
        pyjson_obj_set(body, "pin_inputs", int_list(pin_b, N(pin_b)));
        st = http_json("POST", url, NULL, body, &r2);
        CHECK(st == 201 && pyjson_type(key(r2, "player_id")) == PYJSON_STRING &&
                  util_startswith(pyjson_get_str(key(r2, "player_id")), "P-"),
              "(%d, %s)", st, dumps(r2));
        free(url);
        p1_id = pyjson_get_str(key(r1, "player_id"));
        p1_tok = fmt_val(key(r1, "access_token"));
        p2_id = pyjson_get_str(key(r2, "player_id"));
        p2_tok = fmt_val(key(r2, "access_token"));

        url = np_fmt("%s/api/v1/profile", base_url);
        body = pyjson_new_object();
        pyjson_obj_set(body, "display_name", pyjson_new_cstr("E2E_AlphaRenamed"));
        st = http_json("PATCH", url, p1_tok, body, &upd);
        free(url);
        CHECK0(st == 200 && eq_str(key(upd, "player_id"), p1_id) && eq_str(key(upd, "display_name"), "E2E_AlphaRenamed"));

        url = np_fmt("%s/api/v1/auth/login", base_url);
        body = pyjson_new_object();
        pyjson_obj_set(body, "player_id", pyjson_new_cstr(p1_id));
        pyjson_obj_set(body, "pin_inputs", int_list(pin_a, N(pin_a)));
        st = http_json("POST", url, NULL, body, &lg);
        free(url);
        CHECK0(st == 200 && eq_str(key(lg, "display_name"), "E2E_AlphaRenamed"));
        printf("[E2E 1/6] Auth & Mutable Display Name OK: %s -> %s\n", p1_id, fmt_val(key(lg, "display_name")));
        fflush(stdout);
    }

    /* 2. Private Lobby + /j/<code> OpenGraph + invite_key join + uri_ipc single-instance forwarding */
    {
        static const int pin_l[] = {1, 2, 3, 4, 5, 6};
        char *url = np_fmt("%s/api/v1/lobbies", base_url), *want, *cfg_ipc, *f, *ipc_log, *port_file;
        PyJson *body = pyjson_new_object();
        pyjson_obj_set(body, "name", pyjson_new_cstr("E2E Hidden Ft3"));
        pyjson_obj_set(body, "is_private", pyjson_new_bool(true));
        pyjson_obj_set(body, "pin_inputs", int_list(pin_l, N(pin_l)));
        pyjson_obj_set(body, "ft_target", pyjson_new_int(3));
        st = http_json("POST", url, p1_tok, body, &lob);
        free(url);
        CHECK(st == 201, "(%d, %s)", st, dumps(lob));
        code = fmt_val(key(lob, "join_code"));
        ikey = fmt_val(key(lob, "invite_key"));
        url = np_fmt("%s/j/%s?k=%s", base_url, code, ikey);
        st = http_bytes("GET", url, NULL, &b);
        free(url);
        want = np_fmt("umvsc2://join/%s?k=%s", code, ikey);
        CHECK0(st == 200 && strstr((const char *)b.b, "property=\"og:title\"") && strstr((const char *)b.b, want));
        free(want);
        np_bytes_free(&b);
        url = np_fmt("%s/api/v1/lobbies/%s/join", base_url, code);
        body = pyjson_new_object();
        pyjson_obj_set(body, "invite_key", pyjson_new_cstr(ikey));
        st = http_json("POST", url, p2_tok, body, &jres);
        free(url);
        CHECK0(st == 200 && is_true(get(jres, "ok")));

        cfg_ipc = np_join(tmp, "cfg_ipc");
        util_mkdirs(cfg_ipc);
        f = np_join(cfg_ipc, "netplay_profile.cfg");
        {
            char *text = np_fmt("server_url=%s\nplayer_id=%s\ndisplay_name=E2E_Beta\naccess_token=%s\nrating=1500.0\n",
                                base_url, p2_id, p2_tok);
            if (!util_write_text(f, text)) fail("OSError", np_fmt("cannot write %s", f));
            free(text);
        }
        free(f);
        uri = np_fmt("umvsc2://join/%s?k=%s", code, ikey);
        {
            const char *env[] = {"MVC2_FRAMES", "180", "MVC2_FPS", "60", "MVC2_PRESS", "0:nodraw", "MVC2_SERVER_URL", base_url};
            spawn(mvc2dc, dist_dir, cfg_ipc, NULL, 0, env, N(env) / 2, &host_proc);
        }
        port_file = np_join(cfg_ipc, "mvc2_ipc.port");
        {
            double deadline = np_time() + 15;
            while (!util_file_exists(port_file) && np_time() < deadline) np_sleep(0.05);
        }
        CHECK(util_file_exists(port_file), "mvc2_ipc.port missing");
        {
            char *cfg_posix = np_posix(cfg_ipc), *perr = NULL;
            const char *jargv[] = {mvc2dc, "--config", cfg_posix, "--join", uri};
            ProcSpawnOptions opt;
            ProcChild jc;
            unsigned long werr = 0;
            StrList env = proc_env_current();
            /* it only hands the link on. If nobody takes it, it goes on as a game: as a test run, which ends by itself
             * and leaves the umvsc2:// link and the focus alone */
            proc_env_set(&env, "MVC2_FRAMES", "60");
            proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0");
            memset(&opt, 0, sizeof opt);
            opt.env = (const char *const *)env.v;
            opt.nenv = env.n;
            opt.cwd = dist_dir;
            opt.creation_flags = NP_CREATE_NO_WINDOW;
            opt.show_window = NP_SW_SHOWMINNOACTIVE;
            opt.std_nul = false;
            if (!proc_spawn(jargv, N(jargv), &opt, &jc, &perr, &werr))
                fail("FileNotFoundError", np_fmt("[WinError %lu] %s", werr, perr));
            proc_wait(&jc, PROC_INFINITE);
            proc_close(&jc);
            strlist_free(&env);
            free(cfg_posix);
            CHECK0(jc.code == 0);
        }
        wait_child(&host_proc, 30);
        untrack_kill(&host_proc);
        f = np_join(cfg_ipc, "mvc2.log");
        ipc_log = read_text(f);
        free(f);
        want = np_fmt("URI_IPC RECEIVED uri=%s", uri);
        CHECK(strstr(ipc_log, want), "%s", ipc_log);
        free(want);
        printf("[E2E 2/6] Private Lobby /j/%s + uri_ipc forwarding OK\n", code);
        fflush(stdout);
        free(port_file);
        free(cfg_ipc);
    }

    /* 3. Two-instance P2P Rollback Match forced through Go R2 UDP Relay + MVC2_NETSIM */
    char *rep1 = np_join(tmp, "e2e_p1.mvc2r"), *rep2 = np_join(tmp, "e2e_p2.mvc2r");
    {
        char *cfg_p1 = np_join(tmp, "cfg_p1"), *cfg_p2 = np_join(tmp, "cfg_p2"), *relay_spec, *log1, *log2, *f;
        char *p1u = np_fmt("%d", p1_udp), *p2u = np_fmt("%d", p2_udp), *to_p2 = np_fmt("127.0.0.1:%d", p2_udp),
             *to_p1 = np_fmt("127.0.0.1:%d", p1_udp), *rep1p = np_posix(rep1), *rep2p = np_posix(rep2);
        /* no picture is looked at, here or in the direct match below; --scripted-inputs plays both sides */
        const char *netsim_env[] = {"MVC2_FRAMES", "1200", "MVC2_PRESS", "0:nodraw", "MVC2_NETSIM",
                                    "delay_ms=70,jitter_ms=20,loss_pct=10"};
        NpBytes w1, w2;
        relay_spec = np_fmt("127.0.0.1:%d", udp_port);
        {
            const char *a1[] = {"--p2p", "1", p1u, to_p2, "--relay", relay_spec, "--relay-token", "0xCAFE1234",
                                "--force-relay", "--delay", "1", "--match-seed", "0x13579BDF", "--scripted-inputs",
                                "--record", rep1p};
            const char *a2[] = {"--p2p", "2", p2u, to_p1, "--relay", relay_spec, "--relay-token", "0xCAFE1234",
                                "--force-relay", "--delay", "1", "--match-seed", "0x13579BDF", "--scripted-inputs",
                                "--record", rep2p};
            spawn(mvc2dc, dist_dir, cfg_p1, a1, N(a1), netsim_env, N(netsim_env) / 2, &proc1);
            spawn(mvc2dc, dist_dir, cfg_p2, a2, N(a2), netsim_env, N(netsim_env) / 2, &proc2);
        }
        wait_child(&proc1, 120);
        wait_child(&proc2, 120);
        untrack_kill(&proc1);
        untrack_kill(&proc2);
        if (proc1.p.code != 0 || proc2.p.code != 0) fail_match("relayed", cfg_p1, cfg_p2, proc1.p.code, proc2.p.code);
        f = np_join(cfg_p1, "mvc2.log");
        log1 = read_text(f);
        free(f);
        f = np_join(cfg_p2, "mvc2.log");
        log2 = read_text(f);
        free(f);
        m1 = np_search("NETPLAY_P2P PASS .*relayed=(\\d+).*desyncs=0", log1, 1);
        m2 = np_search("NETPLAY_P2P PASS .*relayed=(\\d+).*desyncs=0", log2, 1);
        if (!(m1 && m2 && strtoll(m1, NULL, 10) > 0 && strtoll(m2, NULL, 10) > 0)) {
            StrBuf sb;
            sb_init(&sb);
            sb_putc(&sb, '(');
            np_repr_str(&sb, log1);
            sb_puts(&sb, ", ");
            np_repr_str(&sb, log2);
            sb_putc(&sb, ')');
            fail("AssertionError", sb.s);
        }
        rep1b = read_bytes(rep1);
        rep2b = read_bytes(rep2);
        sha1 = sha256_of(&rep1b);
        sha2 = sha256_of(&rep2b);
        /* the peers' files are the same but for the wall clock each began recording at (header bytes 210-213) */
        w1 = np_without_played_at(rep1b.b, rep1b.n);
        w2 = np_without_played_at(rep2b.b, rep2b.n);
        CHECK(np_bytes_equal(w1, w2), "Replay mismatch: %s != %s", sha1, sha2);
        np_bytes_free(&w1);
        np_bytes_free(&w2);
        printf("[E2E 3/6] 2-Instance Forced Go R2 Relay + MVC2_NETSIM PASS: relayed=%s/%s sha256=%.16s...\n", m1, m2,
               sha1);
        fflush(stdout);
        free(cfg_p1);
        free(cfg_p2);
        free(relay_spec);
        free(log1);
        free(log2);
        free(p1u);
        free(p2u);
        free(to_p1);
        free(to_p2);
        free(rep1p);
        free(rep2p);
    }

    /* 4. Glicko-2 Ladder Report, Replay DB Search, Patch Fetch, Replay Verify/Takeover & UI Smoke */
    {
        static const int p1c[] = {52, 23, 5}, p2c[] = {44, 42, 8};
        static const char *const fnames[] = {"manifest.json", "manifest.sig", "dc_game.dll"};
        char *url, *dl_rep, *dl_cfg, *pdir, *v_log, *t_log, *u_log, *dl_sha, *dl_rep_posix;
        PyJson *entries, *e1 = NULL, *e2 = NULL;
        for (int side = 1; side <= 2; side++) {
            const char *tok = side == 1 ? p1_tok : p2_tok, *opp = side == 1 ? p2_id : p1_id;
            PyJson *body = pyjson_new_object();
            pyjson_obj_set(body, "match_id", pyjson_new_cstr("M-E2E-1"));
            pyjson_obj_set(body, "side", pyjson_new_int(side));
            pyjson_obj_set(body, "opponent_id", pyjson_new_cstr(opp));
            pyjson_obj_set(body, "patch_id", pyjson_new_cstr("umvsc2-20000529-e7608487"));
            pyjson_obj_set(body, "match_seed", pyjson_new_int(0x13579BDF));
            pyjson_obj_set(body, "winner_side", pyjson_new_int(0));
            pyjson_obj_set(body, "final_checksum", pyjson_new_int(987654321));
            pyjson_obj_set(body, "p1_chars", int_list(p1c, N(p1c)));
            pyjson_obj_set(body, "p2_chars", int_list(p2c, N(p2c)));
            url = np_fmt("%s/api/v1/ladder/report", base_url);
            st = http_json("POST", url, tok, body, &rep_res);
            free(url);
            CHECK(st == 200, "(%d, %s)", st, dumps(rep_res));
        }
        CHECK0(is_true(key(rep_res, "finalized")));

        url = np_fmt("%s/api/v1/leaderboard?limit=10", base_url);
        st = http_json("GET", url, NULL, NULL, &lb);
        free(url);
        CHECK0(st == 200 && len_of(key(lb, "entries")) >= 2);
        entries = key(lb, "entries");
        for (size_t i = 0; i < pyjson_arr_len(entries); i++) {
            PyJson *e = pyjson_arr_get(entries, i), *pid = key(e, "player_id");
            if (eq_str(pid, p1_id)) e1 = e;
            if (eq_str(pid, p2_id)) e2 = e;
        }
        if (!e1) fail("KeyError", np_fmt("'%s'", p1_id));
        CHECK0(num(key(e1, "rating")) > 1500.0);
        if (!e2) fail("KeyError", np_fmt("'%s'", p2_id));
        CHECK0(num(key(e2, "rating")) < 1500.0);
        CHECK0(eq_str(key(e1, "display_name"), "E2E_AlphaRenamed"));

        /* Upload real 1200f P2P .mvc2r + synthetic KO replay to verify character+winner search & download roundtrip */
        url = np_fmt("%s/api/v1/replays", base_url);
        st = http_bytes("POST", url, &rep1b, &b);
        CHECK0(st == 201);
        {
            char *jerr = NULL;
            real_info = pyjson_loads((const char *)b.b, b.n, &jerr);
            if (!real_info) fail("json.decoder.JSONDecodeError", jerr);
        }
        np_bytes_free(&b);
        patch_id = fmt_val(key(real_info, "patch_id"));
        ko = np_synthetic_ko_replay(patch_id, p1_id, p2_id, "E2E_AlphaRenamed", "E2E_Beta");
        st = http_bytes("POST", url, &ko, &b);
        CHECK0(st == 201);
        np_bytes_free(&b);
        free(url);

        url = np_fmt("%s/api/v1/replays?team_a_chars=52,23&winner_only=1", base_url);
        st = http_json("GET", url, NULL, NULL, &found_win);
        free(url);
        CHECK0(st == 200 && len_of(key(found_win, "replays")) == 1);
        url = np_fmt("%s/api/v1/replays?any_chars=44&winner_only=1", base_url);
        st = http_json("GET", url, NULL, NULL, &found_lose);
        free(url);
        CHECK0(st == 200 && len_of(key(found_lose, "replays")) == 0);

        /* Download real replay + signed patch artifacts into isolated config dir, verify replay + takeover */
        dl_rep = np_join(tmp, "downloaded_real.mvc2r");
        replay_id = fmt_val(key(real_info, "replay_id"));
        url = np_fmt("%s/api/v1/replays/%s/download", base_url, replay_id);
        st = http_bytes("GET", url, NULL, &dl);
        free(url);
        dl_sha = sha256_of(&dl);
        CHECK0(st == 200 && strcmp(dl_sha, sha1) == 0);
        write_bytes(dl_rep, &dl);

        dl_cfg = np_join(tmp, "cfg_dl");
        {
            char *pp = np_join(dl_cfg, "patches");
            pdir = np_join(pp, patch_id);
            free(pp);
        }
        util_mkdirs(pdir);
        for (size_t i = 0; i < N(fnames); i++) {
            char *f;
            url = np_fmt("%s/api/v1/patches/%s/%s", base_url, patch_id, fnames[i]);
            st = http_bytes("GET", url, NULL, &b);
            free(url);
            CHECK(st == 200, "('%s', %d)", fnames[i], st);
            f = np_join(pdir, fnames[i]);
            write_bytes(f, &b);
            free(f);
            np_bytes_free(&b);
        }

        dl_rep_posix = np_posix(dl_rep);
        {
            const char *a[] = {"--patch", patch_id, "--replay-verify", dl_rep_posix};
            v_log = run_mvc2dc(mvc2dc, dist_dir, dl_cfg, a, N(a), NULL, 0);
        }
        CHECK(strstr(v_log, "REPLAY_VERIFY PASS") && strstr(v_log, "mismatches=0"), "%s", v_log);

        {
            const char *a[] = {"--takeover-test", dl_rep_posix};
            t_log = run_mvc2dc(mvc2dc, dist_dir, dl_cfg, a, N(a), NULL, 0);
        }
        tm = np_search("TAKEOVER_TEST PASS .*seek_sub_ms=([0-9.]+).*diverged=1 reset_exact=1", t_log, 1);
        CHECK(tm && strtod(tm, NULL) < 12.0, "%s", t_log);

        {
            const char *a[] = {"--ui-smoke-test"};
            const char *env[] = {"MVC2_SERVER_URL", base_url};
            u_log = run_mvc2dc(mvc2dc, dist_dir, dl_cfg, a, N(a), env, 1);
        }
        CHECK(strstr(u_log, "UI_SMOKE_TEST PASS"), "%s", u_log);

        /* Rate-limit check last so valid logins earlier weren't blocked by loopback IP limiter */
        url = np_fmt("%s/api/v1/auth/login", base_url);
        for (int i = 0; i < 5; i++) {
            static const int pin0[] = {0, 0, 0, 0, 0, 0};
            PyJson *body = pyjson_new_object(), *r = NULL;
            pyjson_obj_set(body, "player_id", pyjson_new_cstr(p2_id));
            pyjson_obj_set(body, "pin_inputs", int_list(pin0, N(pin0)));
            st = http_json("POST", url, NULL, body, &r);
            pyjson_free(r);
            CHECK0(st == 401);
        }
        {
            static const int pin_b[] = {9, 8, 7, 6, 5, 4};
            PyJson *body = pyjson_new_object(), *r = NULL;
            pyjson_obj_set(body, "player_id", pyjson_new_cstr(p2_id));
            pyjson_obj_set(body, "pin_inputs", int_list(pin_b, N(pin_b)));
            st = http_json("POST", url, NULL, body, &r);
            pyjson_free(r);
            CHECK0(st == 429);
        }
        free(url);

        printf("[E2E 4/6] Glicko-2 Leaderboard, Replay DB Search, Patch Fetch & Takeover (seek=%sms) OK\n", tm);
        fflush(stdout);
        free(dl_rep);
        free(dl_rep_posix);
        free(dl_cfg);
        free(pdir);
        free(v_log);
        free(t_log);
        free(u_log);
        free(dl_sha);
    }
    stop_server();

    /* 5. Serverless clickable umvc2://p2p/... link handshake & direct P2P rollback match (no coordinator running) */
    {
        int sl_p1_udp = np_free_udp_port(), sl_p2_udp = np_free_udp_port();
        char *cfg_sl_p1 = np_join(tmp, "cfg_sl_p1"), *cfg_sl_p2 = np_join(tmp, "cfg_sl_p2"), *log1_path, *join_uri,
             *sl_log1, *sl_log2, *f, *port1 = np_fmt("%d", sl_p1_udp);
        const char *sl_env[] = {"MVC2_FRAMES", "240", "MVC2_PRESS", "0:nodraw"};
        double deadline;
        {
            const char *a[] = {"--host-p2p", port1, "--match-seed", "0x13572468", "--delay", "1", "--scripted-inputs"};
            spawn(mvc2dc, dist_dir, cfg_sl_p1, a, N(a), sl_env, N(sl_env) / 2, &sl_p1);
        }
        deadline = np_time() + 15;
        log1_path = np_join(cfg_sl_p1, "mvc2.log");
        while (np_time() < deadline) {
            if (util_file_exists(log1_path)) {
                char *txt = np_read_text(log1_path);
                if (txt) host_uri = np_search("SERVERLESS_P2P_HOST uri=(umvc2://p2p/\\S+)", txt, 1);
                free(txt);
                if (host_uri) break;
            }
            CHECK(!proc_poll(&sl_p1.p), "Serverless P2P host exited early: %d", sl_p1.p.code);
            np_sleep(0.05);
        }
        CHECK(host_uri != NULL, "Timed out waiting for SERVERLESS_P2P_HOST in %s", log1_path);

        {
            char *sub = pyre_sub(pyre_cached("^umvc2://p2p/[^:]+:", 0), "umvc2://p2p/127.0.0.1:", host_uri, 0);
            join_uri = np_fmt("%s&port=%d", sub, sl_p2_udp);
            free(sub);
        }
        {
            const char *a[] = {"--join", join_uri, "--scripted-inputs"};
            spawn(mvc2dc, dist_dir, cfg_sl_p2, a, N(a), sl_env, N(sl_env) / 2, &sl_p2);
            sl_p2_started = true;
        }
        wait_child(&sl_p1, 60);
        wait_child(&sl_p2, 60);
        untrack_kill(&sl_p1);
        if (sl_p2_started) untrack_kill(&sl_p2);

        if (sl_p1.p.code != 0 || sl_p2.p.code != 0) fail_match("direct", cfg_sl_p1, cfg_sl_p2, sl_p1.p.code, sl_p2.p.code);
        f = np_join(cfg_sl_p1, "mvc2.log");
        sl_log1 = read_text(f);
        free(f);
        f = np_join(cfg_sl_p2, "mvc2.log");
        sl_log2 = read_text(f);
        free(f);
        CHECK(strstr(sl_log1, "SERVERLESS_P2P_CONNECTED peer="), "%s", sl_log1);
        CHECK(strstr(sl_log2, "SERVERLESS_P2P_JOIN host=127.0.0.1:"), "%s", sl_log2);
        {
            char *a = np_search("NETPLAY_P2P PASS .*relayed=0 .*desyncs=0", sl_log1, 0);
            CHECK(a, "%s", sl_log1);
            free(a);
            a = np_search("NETPLAY_P2P PASS .*relayed=0 .*desyncs=0", sl_log2, 0);
            CHECK(a, "%s", sl_log2);
            free(a);
        }
        /* a serverless session from the menu records a match that reached its fight (one file per match, filed in its
         * pair's folder) and keeps nothing otherwise */
        for (int k = 0; k < 2; k++) {
            StrList files = np_rglob(k == 0 ? cfg_sl_p1 : cfg_sl_p2, ".mvc2r");
            for (size_t i = 0; i < files.n; i++) {
                char *p = np_parent(files.v[i]), *pp = np_parent(p), *name = np_name(pp);
                CHECK(strstr(name, " vs "), "A replay not filed in a pair's folder: %s", files.v[i]);
                free(p);
                free(pp);
                free(name);
            }
            strlist_free(&files);
        }
        printf("[E2E 5/6] Serverless umvc2://p2p/ Handshake & Direct P2P PASS (0 relays): %s\n", host_uri);
        printf("[E2E 6/6] ALL E2E NETPLAY CHECKS PASSED!\n");
        fflush(stdout);
        np_child_free(&sl_p1);
        np_child_free(&sl_p2);
        free(cfg_sl_p1);
        free(cfg_sl_p2);
        free(log1_path);
        free(join_uri);
        free(sl_log1);
        free(sl_log2);
        free(port1);
    }
    np_rmtree(tmp);
    return 0;
}
