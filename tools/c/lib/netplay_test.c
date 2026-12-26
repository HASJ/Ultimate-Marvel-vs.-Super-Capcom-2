/* netplay_test: the shared helpers of the two netplay tests. See netplay_test.h. */
#include <winsock2.h>
#include <ws2tcpip.h>

#include "netplay_test.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <windows.h>
#include <winhttp.h>

#include "pyre.h"

/* ---- small helpers ---- */

char *np_fmt(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return sb.s; /* the buffer itself: sb_take would allocate a new empty one */
}

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w;
    if (n <= 0) return util_xcalloc(1, sizeof(wchar_t));
    w = util_xmalloc((size_t)n * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static char *narrow(const wchar_t *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    char *s;
    if (n <= 0) return util_xstrdup("");
    s = util_xmalloc((size_t)n);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

/* ---- bytes ---- */

void np_bytes_free(NpBytes *b)
{
    free(b->b);
    b->b = NULL;
    b->n = 0;
}

bool np_bytes_equal(NpBytes a, NpBytes b)
{
    return a.n == b.n && (a.n == 0 || memcmp(a.b, b.b, a.n) == 0);
}

NpBytes np_without_played_at(const unsigned char *data, size_t len)
{
    size_t head = len < 210 ? len : 210, tail = len > 214 ? len - 214 : 0;
    NpBytes r;
    r.n = head + 4 + tail;
    r.b = util_xcalloc(r.n ? r.n : 1, 1);
    memcpy(r.b, data, head);
    if (tail) memcpy(r.b + head + 4, data + 214, tail);
    return r;
}

static void put_u16(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

static void put_u32(unsigned char *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (unsigned char)(v >> (8 * i));
}

static void put_u64(unsigned char *p, uint64_t v)
{
    for (int i = 0; i < 8; i++) p[i] = (unsigned char)(v >> (8 * i));
}

/* s.encode("ascii")[:max].ljust(width, b"\0") at p. */
static void put_text(unsigned char *p, const char *s, size_t max, size_t width)
{
    size_t n = strlen(s);
    if (n > max) n = max;
    memset(p, 0, width);
    memcpy(p, s, n);
}

NpBytes np_synthetic_ko_replay(const char *patch_id, const char *p1_id, const char *p2_id, const char *p1_name,
                               const char *p2_name)
{
    /* Team 1: Sentinel(52, beta), Cable(23, alpha), Strider(5, gamma); team 2: Magneto(44), Storm(42), Psylocke(8). */
    static const unsigned char teams[6][3] = {{52, 1, 0}, {23, 0, 1}, {5, 2, 0}, {44, 0, 0}, {42, 0, 1}, {8, 1, 0}};
    NpBytes r;
    unsigned char *h;
    r.n = 216 + 1 + 8;
    r.b = util_xcalloc(r.n, 1);
    h = r.b;
    memcpy(h, "MVC2R\x01", 6);
    put_text(h + 6, patch_id, 31, 32);
    put_u32(h + 38, 0x11223344u);
    put_u64(h + 42, 946684800u);
    put_u32(h + 50, 60);
    h[54] = 0; /* winner_side = P1 */
    h[55] = 1; /* is_ranked */
    put_text(h + 58, p1_id, 15, 16);
    put_text(h + 74, p2_id, 15, 16);
    put_text(h + 90, p1_name, 31, 32);
    put_text(h + 122, p2_name, 31, 32);
    put_u16(h + 154, 1625);
    put_u16(h + 156, 1480);
    for (int i = 0; i < 6; i++) {
        h[158 + i * 4] = teams[i][0];
        h[159 + i * 4] = teams[i][1];
        h[160 + i * 4] = teams[i][2];
        h[161 + i * 4] = 0;
    }
    put_u32(h + 198, 60);
    put_u32(h + 202, 1);
    put_u32(h + 206, 1); /* len(payload) */
    h[216] = 0x3b;       /* 60 identical 0-input frames */
    put_u64(h + 217, 0xCAFEBABE12345678ull);
    return r;
}

typedef VEC(NpBytes) NpBytesVec;

static void push_packet(NpBytesVec *v, const unsigned char *p, size_t n)
{
    NpBytes b;
    b.n = n;
    b.b = util_xmalloc(n);
    memcpy(b.b, p, n);
    VEC_PUSH(v, b);
}

NpBytes *np_forged_packets(size_t *count)
{
    NpBytesVec out = {0};
    unsigned char p[128];
    for (int epoch = 0; epoch < 3; epoch++) {
        for (uint32_t frame = 60; frame < 3600; frame += 60) {
            for (int side = 1; side <= 2; side++) {
                memcpy(p, "CSUM64", 6);
                p[6] = (unsigned char)side;
                p[7] = (unsigned char)epoch;
                put_u32(p + 8, frame);
                put_u64(p + 12, 0xDEADBEEF00000000ull | frame);
                push_packet(&out, p, 20);
            }
        }
    }
    for (int side = 1; side <= 2; side++) {
        for (uint32_t match = 0; match < 3; match++) {
            memcpy(p, "MVCTL1", 6);
            p[6] = (unsigned char)side;
            p[7] = 2;
            put_u32(p + 8, match);
            put_u32(p + 12, 7);
            put_u64(p + 16, 0x1122334455667788ull);
            p[24] = 1;
            p[25] = 1;
            p[26] = 0;
            p[27] = 0; /* 20 bytes, no carry */
            put_text(p + 28, "L-MALLORY", 16, 16);
            put_text(p + 44, "Mallory", 32, 32);
            push_packet(&out, p, 76);
        }
        memcpy(p, "MVCTL1", 6);
        p[6] = (unsigned char)side;
        p[7] = 1;
        put_text(p + 8, "L-MALLORY", 16, 16);
        put_text(p + 24, "Mallory", 32, 32);
        push_packet(&out, p, 56);
    }
    *count = out.n;
    return out.v;
}

int np_dump(const char *dir)
{
    NpBytes ko, wo;
    NpBytes *pk;
    size_t npk;
    bool ok = true;
    char *f;
    if (!util_mkdirs(dir)) {
        fprintf(stderr, "error: cannot make %s\n", dir);
        return 2;
    }
    ko = np_synthetic_ko_replay("umvsc2-20000529-e7608487-and-a-long-tail", "P-0123456789ABCDEF", "P-BETA",
                                "E2E_AlphaRenamed", "E2E_Beta");
    wo = np_without_played_at(ko.b, ko.n);
    f = np_join(dir, "ko_replay.mvc2r");
    ok = util_write_bytes(f, ko.b, ko.n) && ok;
    free(f);
    f = np_join(dir, "ko_replay_without_played_at.mvc2r");
    ok = util_write_bytes(f, wo.b, wo.n) && ok;
    free(f);
    np_bytes_free(&ko);
    np_bytes_free(&wo);
    pk = np_forged_packets(&npk);
    for (size_t i = 0; i < npk; i++) {
        char name[32];
        snprintf(name, sizeof name, "packet_%03u.bin", (unsigned)i);
        f = np_join(dir, name);
        ok = util_write_bytes(f, pk[i].b, pk[i].n) && ok;
        free(f);
        np_bytes_free(&pk[i]);
    }
    free(pk);
    if (!ok) {
        fprintf(stderr, "error: cannot write into %s\n", dir);
        return 2;
    }
    return 0;
}

/* ---- ports ---- */

static void wsa_init(void)
{
    static bool done;
    WSADATA wd;
    if (done) return;
    if (WSAStartup(MAKEWORD(2, 2), &wd) != 0) util_die("WSAStartup failed");
    done = true;
}

static int free_port(int type)
{
    SOCKET s;
    struct sockaddr_in a;
    int alen = sizeof a, port;
    wsa_init();
    s = socket(AF_INET, type, 0);
    if (s == INVALID_SOCKET) util_die("socket failed (%d)", WSAGetLastError());
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = 0;
    if (bind(s, (struct sockaddr *)&a, sizeof a) != 0 || getsockname(s, (struct sockaddr *)&a, &alen) != 0)
        util_die("bind failed (%d)", WSAGetLastError());
    port = ntohs(a.sin_port);
    closesocket(s);
    return port;
}

int np_free_tcp_port(void)
{
    return free_port(SOCK_STREAM);
}

int np_free_udp_port(void)
{
    return free_port(SOCK_DGRAM);
}

/* ---- HTTP ---- */

/* One request. False when there is no answer (*err set); else *status, *reason and the body. */
static bool http_call(const char *method, const char *url, const char *headers, const void *body, size_t body_len,
                      int timeout_ms, int *status, char **reason, NpBytes *out, char **err)
{
    wchar_t *wurl = wide(url), *wmethod = wide(method), *whead = headers ? wide(headers) : NULL, *host = NULL;
    URL_COMPONENTS uc;
    HINTERNET hs = NULL, hc = NULL, hr = NULL;
    bool ok = false;
    DWORD code = 0, sz = sizeof code, avail;
    StrBuf data;

    sb_init(&data);
    *reason = NULL;
    memset(&uc, 0, sizeof uc);
    uc.dwStructSize = sizeof uc;
    uc.dwHostNameLength = (DWORD)-1;
    uc.dwUrlPathLength = (DWORD)-1;
    uc.dwExtraInfoLength = (DWORD)-1;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        *err = np_fmt("unknown url type: '%s'", url);
        goto done;
    }
    host = util_xcalloc(uc.dwHostNameLength + 1, sizeof *host);
    memcpy(host, uc.lpszHostName, uc.dwHostNameLength * sizeof *host);
    hs = WinHttpOpen(L"Python-urllib/3", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS,
                     0);
    if (hs) WinHttpSetTimeouts(hs, timeout_ms, timeout_ms, timeout_ms, timeout_ms);
    if (hs) hc = WinHttpConnect(hs, host, uc.nPort, 0);
    if (hc)
        hr = WinHttpOpenRequest(hc, wmethod, uc.dwUrlPathLength ? uc.lpszUrlPath : L"/", NULL, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES,
                                uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!hr || !WinHttpSendRequest(hr, whead ? whead : WINHTTP_NO_ADDITIONAL_HEADERS, whead ? (DWORD)-1L : 0,
                                   (LPVOID)body, (DWORD)body_len, (DWORD)body_len, 0) ||
        !WinHttpReceiveResponse(hr, NULL)) {
        DWORD e = GetLastError();
        *err = e == ERROR_WINHTTP_TIMEOUT ? util_xstrdup("timed out") : np_fmt("<urlopen error [WinError %lu]>", e);
        goto done;
    }
    if (!WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                             &code, &sz, WINHTTP_NO_HEADER_INDEX)) {
        *err = np_fmt("<urlopen error [WinError %lu]>", GetLastError());
        goto done;
    }
    {
        wchar_t text[256];
        DWORD tl = sizeof text;
        if (WinHttpQueryHeaders(hr, WINHTTP_QUERY_STATUS_TEXT, WINHTTP_HEADER_NAME_BY_INDEX, text, &tl,
                                WINHTTP_NO_HEADER_INDEX))
            *reason = narrow(text);
        else
            *reason = util_xstrdup("");
    }
    for (;;) {
        char buf[8192];
        DWORD got = 0;
        avail = 0;
        if (!WinHttpQueryDataAvailable(hr, &avail)) {
            DWORD e = GetLastError();
            *err = e == ERROR_WINHTTP_TIMEOUT ? util_xstrdup("timed out") : np_fmt("<urlopen error [WinError %lu]>", e);
            goto done;
        }
        if (avail == 0) break;
        if (!WinHttpReadData(hr, buf, avail < sizeof buf ? avail : (DWORD)sizeof buf, &got)) {
            *err = np_fmt("<urlopen error [WinError %lu]>", GetLastError());
            goto done;
        }
        if (got == 0) break;
        sb_putn(&data, buf, got);
    }
    *status = (int)code;
    out->n = data.len;
    out->b = (unsigned char *)sb_take(&data);
    ok = true;
done:
    if (!ok) {
        free(*reason);
        *reason = NULL;
    }
    if (hr) WinHttpCloseHandle(hr);
    if (hc) WinHttpCloseHandle(hc);
    if (hs) WinHttpCloseHandle(hs);
    sb_free(&data);
    free(host);
    free(wurl);
    free(wmethod);
    free(whead);
    return ok;
}

bool np_http_json(const char *method, const char *url, const char *token, const PyJson *body, int *status,
                  PyJson **out, char **err)
{
    char *raw = body ? pyjson_dumps(body, -1, false, true) : NULL, *reason = NULL, *jerr = NULL;
    StrBuf head;
    NpBytes data = {0};
    bool ok;
    *out = NULL;
    *err = NULL;
    sb_init(&head);
    sb_puts(&head, "Content-Type: application/json\r\n");
    if (token && *token) sb_printf(&head, "Authorization: Bearer %s\r\n", token);
    ok = http_call(method, url, head.s, raw, raw ? strlen(raw) : 0, 10000, status, &reason, &data, err);
    sb_free(&head);
    free(raw);
    free(reason);
    if (!ok) return false;
    *out = pyjson_loads((const char *)data.b, data.n, &jerr);
    if (!*out) {
        if (*status >= 200 && *status < 300) {
            *err = jerr;
            np_bytes_free(&data);
            return false;
        }
        free(jerr);
        {
            size_t tl;
            char *text = proc_text((const char *)data.b, data.n, &tl);
            *out = pyjson_new_object();
            pyjson_obj_set(*out, "raw", pyjson_new_string(text, tl));
            free(text);
        }
    }
    np_bytes_free(&data);
    return true;
}

bool np_http_bytes(const char *method, const char *url, const void *body, size_t body_len, const char *ctype,
                   int *status, NpBytes *out, char **err)
{
    char *head = body ? np_fmt("Content-Type: %s\r\n", ctype ? ctype : "application/octet-stream") : NULL;
    char *reason = NULL;
    bool ok;
    memset(out, 0, sizeof *out);
    *err = NULL;
    ok = http_call(method, url, head, body, body ? body_len : 0, 15000, status, &reason, out, err);
    free(head);
    if (ok && (*status < 200 || *status >= 300)) {
        *err = np_fmt("HTTP Error %d: %s", *status, reason);
        np_bytes_free(out);
        ok = false;
    }
    free(reason);
    return ok;
}

/* ---- the game ---- */

static bool no_verdict;

bool np_no_verdict(void)
{
    return no_verdict;
}

char *np_game_patch(const char *game)
{
    char *dir = np_join(game, "patches"), *id;
    StrList l = util_list_dir(dir, "umvsc2-*");
    id = l.n ? util_xstrdup(l.v[0]) : NULL;
    strlist_free(&l);
    free(dir);
    return id;
}

bool np_spawn_mvc2dc(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                     const char *const *env_extra, size_t nextra, NpChild *c, char **err)
{
    StrList env = proc_env_current();
    const char **argv = util_xcalloc(nargs + 3, sizeof *argv);
    char *cfg_posix = np_posix(cfg), *log = np_join(cfg, "mvc2.log"), *perr = NULL;
    ProcSpawnOptions opt;
    unsigned long werr = 0;
    bool ok;
    wchar_t *wlog;

    memset(c, 0, sizeof *c);
    *err = NULL;
    util_mkdirs(cfg);
    wlog = wide(log);
    DeleteFileW(wlog);
    free(wlog);
    free(log);
    proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0");
    proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_RAISED", "0");
    proc_env_set(&env, "MVC2_TEST_RUN", "1"); /* or the game does not start its self-checks (port/sdl/checks.c) */
    proc_env_set(&env, "MVC2_CONFIG", cfg_posix); /* --config alone is ignored today (A13) */
    for (size_t i = 0; i + 1 < nextra * 2; i += 2) proc_env_set(&env, env_extra[i], env_extra[i + 1]);
    argv[0] = mvc2dc;
    argv[1] = "--config";
    argv[2] = cfg_posix;
    for (size_t i = 0; i < nargs; i++) argv[3 + i] = args[i];
    memset(&opt, 0, sizeof opt);
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    opt.cwd = dist;
    opt.show_window = NP_SW_SHOWMINNOACTIVE;
    opt.std_nul = true;
    c->repr = np_repr_list(argv, nargs + 3);
    ok = proc_spawn(argv, nargs + 3, &opt, &c->p, &perr, &werr);
    if (ok) {
        c->started = true;
    } else {
        no_verdict = true;
        *err = np_fmt("[WinError %lu] %s", werr, perr ? perr : "CreateProcess failed");
    }
    free(perr);
    free(argv);
    free(cfg_posix);
    strlist_free(&env);
    return ok;
}

bool np_child_wait(NpChild *c, int timeout_s, char **err)
{
    if (proc_wait(&c->p, timeout_s < 0 ? PROC_INFINITE : (unsigned long)timeout_s * 1000UL)) return true;
    no_verdict = true;
    *err = np_fmt("Command '%s' timed out after %d seconds", c->repr, timeout_s);
    return false;
}

void np_child_kill_wait(NpChild *c)
{
    if (!c->started || proc_poll(&c->p)) return;
    proc_kill(&c->p);
    proc_wait(&c->p, PROC_INFINITE);
}

void np_child_free(NpChild *c)
{
    proc_close(&c->p);
    free(c->repr);
    c->repr = NULL;
}

bool np_run_mvc2dc(const char *mvc2dc, const char *dist, const char *cfg, const char *const *args, size_t nargs,
                   const char *const *env_extra, size_t nextra, int timeout_s, char **log, char **err)
{
    NpChild c;
    char *werr = NULL, *log_path, *text;
    *log = NULL;
    if (!np_spawn_mvc2dc(mvc2dc, dist, cfg, args, nargs, env_extra, nextra, &c, err)) {
        np_child_free(&c);
        return false;
    }
    if (!np_child_wait(&c, timeout_s, &werr)) {
        free(werr);
        proc_kill(&c.p);
        proc_wait(&c.p, PROC_INFINITE);
        np_child_free(&c);
        {
            StrList a = {0};
            char *joined;
            for (size_t i = 0; i < nargs; i++) strlist_push(&a, args[i]);
            joined = strlist_join(&a, " ");
            *err = np_fmt("Timeout running mvc2dc %s", joined);
            free(joined);
            strlist_free(&a);
        }
        return false;
    }
    log_path = np_join(cfg, "mvc2.log");
    text = np_read_text(log_path);
    free(log_path);
    if (!text) text = util_xstrdup("");
    if (c.p.code != 0) {
        char *r = np_repr_list(args, nargs);
        *err = np_fmt("mvc2dc exited %d args=%s\nlog=\n%s", c.p.code, r, text);
        free(r);
        free(text);
        np_child_free(&c);
        return false;
    }
    np_child_free(&c);
    *log = text;
    return true;
}

/* ---- files and paths ---- */

static bool is_sep(char c)
{
    return c == '\\' || c == '/';
}

char *np_join(const char *a, const char *b)
{
    size_t la = strlen(a);
    if (la == 0) return util_xstrdup(b);
    return np_fmt("%s%s%s", a, is_sep(a[la - 1]) ? "" : "\\", b);
}

char *np_posix(const char *p)
{
    char *s = util_xstrdup(p);
    for (char *q = s; *q; q++)
        if (*q == '\\') *q = '/';
    return s;
}

char *np_parent(const char *p)
{
    size_t n = strlen(p);
    while (n > 0 && !is_sep(p[n - 1])) n--;
    while (n > 1 && is_sep(p[n - 1]) && p[n - 2] != ':') n--;
    return n ? util_xstrndup(p, n) : util_xstrdup(".");
}

char *np_name(const char *p)
{
    size_t n = strlen(p);
    while (n > 0 && !is_sep(p[n - 1])) n--;
    return util_xstrdup(p + n);
}

char *np_read_text(const char *path)
{
    size_t len;
    unsigned char *b = util_read_bytes(path, &len);
    char *t;
    if (!b) return NULL;
    t = proc_text((const char *)b, len, NULL);
    free(b);
    return t;
}

bool np_read_bytes(const char *path, NpBytes *out, char **err)
{
    out->b = util_read_bytes(path, &out->n);
    if (out->b) return true;
    {
        StrBuf sb;
        char *win = util_xstrdup(path);
        for (char *q = win; *q; q++)
            if (*q == '/') *q = '\\';
        sb_init(&sb);
        sb_puts(&sb, "[Errno 2] No such file or directory: ");
        np_repr_str(&sb, win);
        free(win);
        *err = sb.s;
    }
    out->n = 0;
    return false;
}

static void rglob_into(const char *dir, const char *suffix, StrList *out)
{
    char *pat = np_join(dir, "*");
    wchar_t *w = wide(pat);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    StrList dirs = {0}, files = {0};
    size_t ls = strlen(suffix);
    free(w);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char *name;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        name = narrow(fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            strlist_push(&dirs, name);
        } else {
            size_t ln = strlen(name);
            if (ln >= ls && _stricmp(name + ln - ls, suffix) == 0) strlist_push(&files, name);
        }
        free(name);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    for (size_t i = 0; i < files.n; i++) VEC_PUSH(out, np_join(dir, files.v[i]));
    for (size_t i = 0; i < dirs.n; i++) {
        char *sub = np_join(dir, dirs.v[i]);
        rglob_into(sub, suffix, out);
        free(sub);
    }
    strlist_free(&dirs);
    strlist_free(&files);
}

StrList np_rglob(const char *dir, const char *suffix)
{
    StrList out = {0};
    rglob_into(dir, suffix, &out);
    return out;
}

char *np_mkdtemp(const char *prefix)
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789_";
    wchar_t tw[MAX_PATH + 2];
    DWORD n = GetTempPathW(MAX_PATH + 1, tw);
    char *base;
    if (n == 0 || n > MAX_PATH) util_die("GetTempPathW failed");
    base = narrow(tw);
    srand((unsigned)(GetTickCount() ^ (GetCurrentProcessId() << 16)));
    for (int tries = 0; tries < 100; tries++) {
        char name[64], *path;
        wchar_t *w;
        size_t k = (size_t)snprintf(name, sizeof name, "%s", prefix);
        for (int i = 0; i < 8 && k + 1 < sizeof name; i++) name[k++] = chars[rand() % (int)(sizeof chars - 1)];
        name[k] = '\0';
        path = np_join(base, name);
        w = wide(path);
        if (CreateDirectoryW(w, NULL)) {
            free(w);
            free(base);
            return path;
        }
        free(w);
        free(path);
    }
    util_die("cannot make a temporary directory under %s", base);
}

static void rmtree_w(const wchar_t *dir)
{
    size_t ld = wcslen(dir);
    wchar_t *pat = util_xmalloc((ld + 3) * sizeof *pat);
    WIN32_FIND_DATAW fd;
    HANDLE h;
    wcscpy(pat, dir);
    wcscat(pat, L"\\*");
    h = FindFirstFileW(pat, &fd);
    free(pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            wchar_t *full;
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            full = util_xmalloc((ld + wcslen(fd.cFileName) + 2) * sizeof *full);
            wcscpy(full, dir);
            wcscat(full, L"\\");
            wcscat(full, fd.cFileName);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                rmtree_w(full);
            } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                RemoveDirectoryW(full);
            } else {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(full, FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full);
            }
            free(full);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir);
}

void np_rmtree(const char *path)
{
    wchar_t *w = wide(path);
    rmtree_w(w);
    free(w);
}

char *np_repo_root(void)
{
    wchar_t buf[32768];
    DWORD n = GetModuleFileNameW(NULL, buf, (DWORD)(sizeof buf / sizeof buf[0]));
    char *p, *dir;
    if (n == 0 || n >= sizeof buf / sizeof buf[0]) util_die("GetModuleFileNameW failed");
    p = narrow(buf);
    dir = np_parent(p);
    free(p);
    for (;;) {
        char *probe = np_join(dir, "tools\\c\\CMakeLists.txt"), *up;
        bool found = util_file_exists(probe);
        free(probe);
        if (found) return dir;
        up = np_parent(dir);
        if (strcmp(up, dir) == 0) {
            free(up);
            util_die("no repository (tools/c/CMakeLists.txt) above this program");
        }
        free(dir);
        dir = up;
    }
}

/* ---- Python's text ---- */

void np_repr_str(StrBuf *sb, const char *s)
{
    char q = (strchr(s, '\'') && !strchr(s, '"')) ? '"' : '\'';
    sb_putc(sb, q);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '\\' || *p == (unsigned char)q) {
            sb_putc(sb, '\\');
            sb_putc(sb, (char)*p);
        } else if (*p == '\n') {
            sb_puts(sb, "\\n");
        } else if (*p == '\r') {
            sb_puts(sb, "\\r");
        } else if (*p == '\t') {
            sb_puts(sb, "\\t");
        } else if (*p < 0x20 || *p == 0x7f) {
            sb_printf(sb, "\\x%02x", *p);
        } else {
            sb_putc(sb, (char)*p);
        }
    }
    sb_putc(sb, q);
}

char *np_repr_list(const char *const *v, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    sb_putc(&sb, '[');
    for (size_t i = 0; i < n; i++) {
        if (i) sb_puts(&sb, ", ");
        np_repr_str(&sb, v[i]);
    }
    sb_putc(&sb, ']');
    return sb.s;
}

const char *np_tail(const char *s, size_t n)
{
    size_t i = strlen(s), cps = 0;
    while (i > 0 && cps < n) {
        i--;
        if (((unsigned char)s[i] & 0xC0) != 0x80) cps++;
    }
    return s + i;
}

/* ---- time ---- */

double np_time(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER now;
    if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)freq.QuadPart;
}

void np_sleep(double sec)
{
    Sleep((DWORD)(sec * 1000.0 + 0.5));
}

char *np_search(const char *pattern, const char *text, int g)
{
    PyReMatch *m = pyre_search(pyre_cached(pattern, 0), text, 0, PYRE_END);
    char *r;
    if (!m) return NULL;
    r = pyre_m_group(m, g);
    pyre_match_free(m);
    return r ? r : util_xstrdup("");
}
