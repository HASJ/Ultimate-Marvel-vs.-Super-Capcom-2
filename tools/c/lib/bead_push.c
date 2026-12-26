/* bead_push: see bead_push.h.
 *
 * The file <store>/.beads/github-push.json holds {"repo", "since", "beads": {ID: {"number", "hash"}}}: for each bead its
 * issue and the hash of the four fields GitHub had after the last push. It is only a memory: without it (or with another
 * repository's) every issue is read from GitHub once and it is made again. "since" is when the last complete run began; the issues
 * that changed on GitHub after it are read again, so that one closed there (by a pull request's "Fixes #N") while its
 * bead is open is put right.
 *
 * A lock file, held open without sharing, keeps two runs apart, so a new bead cannot get two issues. An issue is noted
 * in the file as soon as it exists, before the bead gets its link: a run that ends between the two is finished by the next. */
#include "bead_push.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#include "proc.h"
#include "sha256.h"

enum { LOCK_WAIT_MS = 180000, RUN_LIMIT_MS = 1800000, SINCE_MARGIN_S = 600 };

typedef struct {
    const BeadPushOptions *o;
    StrBuf *out, *err;
    StrList env;       /* the programs' environment */
    char *memo_path;   /* github-push.json */
    char *body_path;   /* the file a request's body is passed in */
    PyJson *memo;      /* what the file holds */
    int pushed, failed;
} Push;

/* ---- the fields ---- */

static const char *str_of(const PyJson *obj, const char *key)
{
    const PyJson *v = pyjson_obj_get(obj, key);
    return v && pyjson_type(v) == PYJSON_STRING ? pyjson_get_str(v) : "";
}

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static PyJson *fields(const char *title, const char *body, bool closed, StrList *labels)
{
    PyJson *f = pyjson_new_object(), *l = pyjson_new_array();
    if (labels->n) qsort(labels->v, labels->n, sizeof *labels->v, by_text);
    for (size_t i = 0; i < labels->n; i++)
        if (i == 0 || strcmp(labels->v[i], labels->v[i - 1]) != 0) pyjson_arr_append(l, pyjson_new_cstr(labels->v[i]));
    strlist_free(labels);
    pyjson_obj_set(f, "title", pyjson_new_cstr(title));
    pyjson_obj_set(f, "body", pyjson_new_cstr(body));
    pyjson_obj_set(f, "state", pyjson_new_cstr(closed ? "closed" : "open"));
    pyjson_obj_set(f, "labels", l);
    return f;
}

static void push_label(StrList *l, const char *scope, const char *name)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s::%s", scope, name);
    strlist_push(l, sb.s);
    sb_free(&sb);
}

PyJson *bead_push_wanted(const PyJson *bead)
{
    static const char *const PRIORITY[] = {"critical", "high", "medium", "low", "none"};
    const char *status = str_of(bead, "status"), *type = str_of(bead, "issue_type");
    const PyJson *p = pyjson_obj_get(bead, "priority"), *own = pyjson_obj_get(bead, "labels");
    int64_t prio = p && pyjson_type(p) == PYJSON_INT ? pyjson_get_int(p) : 0;
    StrList l = {0};
    if (*type) push_label(&l, "type", type);
    if (prio >= 0 && prio <= 4) push_label(&l, "priority", PRIORITY[prio]);
    if (!strcmp(status, "in_progress") || !strcmp(status, "blocked") || !strcmp(status, "deferred"))
        push_label(&l, "status", status);
    if (own && pyjson_type(own) == PYJSON_ARRAY)
        for (size_t i = 0; i < pyjson_arr_len(own); i++) strlist_push(&l, pyjson_get_str(pyjson_arr_get(own, i)));
    return fields(str_of(bead, "title"), str_of(bead, "description"), !strcmp(status, "closed"), &l);
}

PyJson *bead_push_have(const PyJson *issue)
{
    const PyJson *own = pyjson_obj_get(issue, "labels");
    StrList l = {0};
    if (own && pyjson_type(own) == PYJSON_ARRAY)
        for (size_t i = 0; i < pyjson_arr_len(own); i++) strlist_push(&l, str_of(pyjson_arr_get(own, i), "name"));
    return fields(str_of(issue, "title"), str_of(issue, "body"), !strcmp(str_of(issue, "state"), "closed"), &l);
}

static void hash_of(const PyJson *f, char hex[65])
{
    char *text = pyjson_dumps(f, -1, true, true);
    sha256_hex_of(text, strlen(text), hex);
    free(text);
}

static int64_t number_in(const char *link, const char *repo)
{
    static const char HOST[] = "https://github.com/", MIDDLE[] = "/issues/";
    size_t n = strlen(repo);
    int64_t num = 0;
    if (_strnicmp(link, HOST, sizeof HOST - 1) != 0) return 0;
    link += sizeof HOST - 1;
    if (_strnicmp(link, repo, n) != 0 || strncmp(link + n, MIDDLE, sizeof MIDDLE - 1) != 0) return 0;
    link += n + sizeof MIDDLE - 1;
    return *link >= '1' && *link <= '9' && strspn(link, "0123456789") == strlen(link) && strlen(link) < 10 &&
                   util_py_int(link, 10, &num) ? num : 0;
}

int64_t bead_push_number(const char *link, const char *repo, const char *former_repo)
{
    int64_t n = number_in(link, repo);
    return n || !former_repo ? n : number_in(link, former_repo);
}

/* ---- the programs ---- */

/* Runs argv and returns its standard output (malloc'ed), or NULL with a line in err. */
static char *run(Push *p, const char *const *argv, size_t argc, size_t *len)
{
    ProcOptions opt = {0};
    ProcResult r = {0};
    char *why = NULL, *text = NULL;
    opt.env = (const char *const *)p->env.v;
    opt.nenv = p->env.n;
    opt.cwd = p->o->store;
    opt.timeout_ms = RUN_LIMIT_MS;
    opt.kill_tree_on_close = true;
    if (!proc_run(argv, argc, &opt, &r, &why, NULL)) {
        sb_printf(p->err, "cannot start %s: %s\n", argv[0], why ? why : "?");
        free(why);
        return NULL;
    }
    if (r.code == 0) {
        text = r.out;
        *len = r.out_len;
        r.out = NULL;
    } else {
        sb_printf(p->err, "%s %s%s: %s\n", argv[0], argc > 1 ? argv[1] : "", r.timed_out ? " did not end in time" : " failed",
                  r.err && *r.err ? r.err : (r.out ? r.out : ""));
    }
    proc_result_free(&r);
    return text;
}

static PyJson *run_json(Push *p, const char *const *argv, size_t argc)
{
    size_t len = 0;
    char *why = NULL, *text = run(p, argv, argc, &len);
    PyJson *v = NULL;
    if (text) {
        v = pyjson_loads(text, len, &why);
        if (!v) sb_printf(p->err, "%s %s: not JSON: %s\n", argv[0], argv[1], why ? why : "?");
        free(why);
        free(text);
    }
    return v;
}

/* One writing request; body stays the caller's. The issue as GitHub has it afterwards, or NULL. */
static PyJson *request(Push *p, const char *method, int64_t number, const PyJson *body)
{
    char path[300];
    char *text = pyjson_dumps(body, -1, false, true);
    bool ok = util_write_bytes(p->body_path, text, strlen(text));
    PyJson *issue = NULL;
    free(text);
    if (number) snprintf(path, sizeof path, "repos/%s/issues/%lld", p->o->repo, (long long)number);
    else snprintf(path, sizeof path, "repos/%s/issues", p->o->repo);
    if (ok) {
        const char *argv[] = {p->o->gh, "api", "-X", method, path, "--input", p->body_path};
        issue = run_json(p, argv, sizeof argv / sizeof *argv);
    } else {
        sb_printf(p->err, "cannot write %s\n", p->body_path);
    }
    DeleteFileA(p->body_path);
    if (issue && pyjson_type(issue) != PYJSON_OBJECT) {
        pyjson_free(issue);
        issue = NULL;
    }
    return issue;
}

/* ---- the memory ---- */

static PyJson *memo_beads(Push *p)
{
    PyJson *b = pyjson_obj_get(p->memo, "beads");
    if (!b || pyjson_type(b) != PYJSON_OBJECT) {
        pyjson_obj_set(p->memo, "beads", pyjson_new_object());
        b = pyjson_obj_get(p->memo, "beads");
    }
    return b;
}

/* The file's object when it is of this repository, else an empty one. */
static void memo_read(Push *p)
{
    size_t len = 0;
    unsigned char *text = util_read_bytes(p->memo_path, &len);
    PyJson *v = text ? pyjson_loads((const char *)text, len, NULL) : NULL;
    free(text);
    if (v && (pyjson_type(v) != PYJSON_OBJECT || strcmp(str_of(v, "repo"), p->o->repo) != 0)) {
        pyjson_free(v);
        v = NULL;
    }
    p->memo = v ? v : pyjson_new_object();
    pyjson_obj_set(p->memo, "repo", pyjson_new_cstr(p->o->repo));
}

static void memo_write(Push *p)
{
    char *text, *tmp;
    StrBuf sb;
    if (p->o->dry_run) return;
    text = pyjson_dumps(p->memo, -1, false, true);
    sb_init(&sb);
    sb_printf(&sb, "%s.tmp", p->memo_path);
    tmp = sb_take(&sb);
    if (!util_write_bytes(tmp, text, strlen(text)) ||
        !MoveFileExA(tmp, p->memo_path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        sb_printf(p->err, "cannot write %s\n", p->memo_path);
        p->failed++;
    }
    free(tmp);
    free(text);
}

/* number 0 or hash NULL: that part is not known. */
static void memo_set(Push *p, const char *id, int64_t number, const char *hash)
{
    PyJson *e = pyjson_new_object();
    pyjson_obj_set(e, "number", pyjson_new_int(number));
    pyjson_obj_set(e, "hash", pyjson_new_cstr(hash ? hash : ""));
    pyjson_obj_set(memo_beads(p), id, e);
}

static int64_t memo_number(Push *p, const char *id)
{
    const PyJson *e = pyjson_obj_get(memo_beads(p), id), *n = e ? pyjson_obj_get(e, "number") : NULL;
    return n && pyjson_type(n) == PYJSON_INT ? pyjson_get_int(n) : 0;
}

/* ---- the push ---- */

/* The issues that changed on GitHub after `since` (every issue when it is empty), as "number" -> hash of their fields. */
static PyJson *changed_there(Push *p, const char *since)
{
    char path[300], arg[80];
    const char *argv[] = {p->o->gh, "api", "-X", "GET", path, "--paginate", "--slurp", "-f", "state=all", "-f", "per_page=100",
                          "-f", arg};
    PyJson *pages, *map;
    snprintf(path, sizeof path, "repos/%s/issues", p->o->repo);
    snprintf(arg, sizeof arg, "since=%s", since);
    pages = run_json(p, argv, sizeof argv / sizeof *argv - (*since ? 0 : 2));
    if (!pages) return NULL;
    map = pyjson_new_object();
    for (size_t i = 0; pyjson_type(pages) == PYJSON_ARRAY && i < pyjson_arr_len(pages); i++) {
        const PyJson *page = pyjson_arr_get(pages, i);
        for (size_t k = 0; pyjson_type(page) == PYJSON_ARRAY && k < pyjson_arr_len(page); k++) {
            const PyJson *issue = pyjson_arr_get(page, k), *n = pyjson_obj_get(issue, "number");
            char key[24], hex[65];
            PyJson *have;
            if (!n || pyjson_obj_get(issue, "pull_request")) continue;
            have = bead_push_have(issue);
            hash_of(have, hex);
            pyjson_free(have);
            snprintf(key, sizeof key, "%lld", (long long)pyjson_get_int(n));
            pyjson_obj_set(map, key, pyjson_new_cstr(hex));
        }
    }
    pyjson_free(pages);
    return map;
}

/* Makes the issue of a bead that has none; 0 on failure. An issue is always made open. */
static int64_t create(Push *p, const char *id, const PyJson *want)
{
    PyJson *body = pyjson_copy(want), *issue;
    const PyJson *n;
    int64_t number = 0;
    pyjson_obj_del(body, "state");
    issue = request(p, "POST", 0, body);
    pyjson_free(body);
    n = issue ? pyjson_obj_get(issue, "number") : NULL;
    if (n && pyjson_type(n) == PYJSON_INT) number = pyjson_get_int(n);
    pyjson_free(issue);
    if (number) {
        memo_set(p, id, number, NULL);
        memo_write(p);
    }
    return number;
}

static bool link_bead(Push *p, const char *id, int64_t number)
{
    char url[300];
    const char *argv[] = {p->o->bd, "update", id, "--external-ref", url};
    size_t len = 0;
    char *text;
    snprintf(url, sizeof url, "https://github.com/%s/issues/%lld", p->o->repo, (long long)number);
    text = run(p, argv, sizeof argv / sizeof *argv, &len);
    free(text);
    return text != NULL;
}

static void push_bead(Push *p, const PyJson *bead, const PyJson *there)
{
    const char *id = str_of(bead, "id"), *link = str_of(bead, "external_ref"), *title = str_of(bead, "title");
    int64_t number = bead_push_number(link, p->o->repo, p->o->former_repo);
    bool linked = number != 0, made = false, ok = true;
    char hex[65], key[24];
    const PyJson *known;
    PyJson *want;
    if (*link && !linked) return; /* a link to something else is the user's */
    want = bead_push_wanted(bead);
    hash_of(want, hex);
    if (!linked) number = memo_number(p, id);
    snprintf(key, sizeof key, "%lld", (long long)number);
    known = pyjson_obj_get(there, key);
    if (!known && memo_number(p, id) == number && number) known = pyjson_obj_get(pyjson_obj_get(memo_beads(p), id), "hash");
    if (linked && known && !strcmp(pyjson_get_str(known), hex)) {
        memo_set(p, id, number, hex);
        pyjson_free(want);
        return;
    }
    if (p->o->dry_run) {
        sb_printf(p->out, "would %s %s: %s\n", number ? "update" : "create", id, title);
        p->pushed++;
        pyjson_free(want);
        return;
    }
    if (!number) {
        number = create(p, id, want);
        made = ok = number != 0;
    }
    if (ok && !linked) ok = link_bead(p, id, number);
    /* a new issue is already right, unless its bead is closed */
    if (ok && (!made || !strcmp(str_of(want, "state"), "closed"))) {
        PyJson *issue = request(p, "PATCH", number, want);
        ok = issue != NULL;
        pyjson_free(issue);
    }
    if (ok) {
        memo_set(p, id, number, hex);
        sb_printf(p->out, "%s #%lld %s %s: %s\n", made ? "created" : "updated", (long long)number, str_of(want, "state"), id, title);
        p->pushed++;
    } else {
        sb_printf(p->err, "%s was not pushed\n", id);
        p->failed++;
    }
    pyjson_free(want);
}

static HANDLE lock_take(const char *path)
{
    ULONGLONG t0 = GetTickCount64();
    for (;;) {
        HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h != INVALID_HANDLE_VALUE || GetLastError() != ERROR_SHARING_VIOLATION || GetTickCount64() - t0 > LOCK_WAIT_MS)
            return h;
        Sleep(200);
    }
}

static char *temp_body(void)
{
    char dir[MAX_PATH + 1] = "";
    StrBuf sb;
    GetTempPathA(sizeof dir, dir);
    sb_init(&sb);
    sb_printf(&sb, "%sbead_push_%lu.json", dir, GetCurrentProcessId());
    return sb_take(&sb);
}

int bead_push_run(const BeadPushOptions *o, StrBuf *out, StrBuf *err)
{
    Push p = {0};
    BeadPushOptions full = *o;
    char store[MAX_PATH + 1] = "", *dir, *lock_path;
    char now[32], since[32];
    time_t t;
    HANDLE lock;
    PyJson *beads = NULL, *there = NULL;
    /* the programs run in the store's folder, so its path must not depend on ours */
    if (GetFullPathNameA(o->store, sizeof store, store, NULL) - 1 < MAX_PATH) full.store = store;
    dir = util_path_join(full.store, ".beads");
    lock_path = util_path_join(dir, "github-push.lock");
    p.o = &full;
    p.out = out;
    p.err = err;
    p.memo_path = util_path_join(dir, "github-push.json");
    p.body_path = temp_body();
    p.env = proc_env_current();
    proc_env_set(&p.env, "BEADS_DIR", dir);
    lock = lock_take(lock_path);
    if (lock == INVALID_HANDLE_VALUE) {
        sb_printf(err, "cannot take %s: another push runs, or %s is no beads store\n", lock_path, o->store);
        p.failed++;
    } else {
        const char *argv[] = {o->bd, "list", "--all", "--json", "--limit", "0", "--readonly"};
        memo_read(&p);
        t = time(NULL) - SINCE_MARGIN_S;
        strftime(now, sizeof now, "%Y-%m-%dT%H:%M:%SZ", gmtime(&t));
        snprintf(since, sizeof since, "%s", o->all ? "" : str_of(p.memo, "since"));
        beads = run_json(&p, argv, sizeof argv / sizeof *argv);
        if (beads && pyjson_type(beads) == PYJSON_ARRAY) there = changed_there(&p, since);
        if (!there) {
            p.failed++;
        } else {
            for (size_t i = 0; i < pyjson_arr_len(beads); i++) push_bead(&p, pyjson_arr_get(beads, i), there);
            /* after a failure the next run looks as far back as this one did */
            if (!p.failed) pyjson_obj_set(p.memo, "since", pyjson_new_cstr(now));
            memo_write(&p);
            sb_printf(out, "%d of %zu beads %s", p.pushed, pyjson_arr_len(beads), o->dry_run ? "would be pushed" : "pushed");
            if (p.failed) sb_printf(out, ", %d failed", p.failed);
            sb_putc(out, '\n');
        }
        CloseHandle(lock);
    }
    pyjson_free(there);
    pyjson_free(beads);
    pyjson_free(p.memo);
    strlist_free(&p.env);
    free(p.body_path);
    free(p.memo_path);
    free(lock_path);
    free(dir);
    return p.failed ? 1 : 0;
}
