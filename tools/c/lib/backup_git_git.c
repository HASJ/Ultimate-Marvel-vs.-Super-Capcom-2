/* backup_git_git.c: GitManager and rebuild_pc_port of backup_git.py. See backup_git.h. Every child runs hidden through
 * proc (CreateProcessW, CREATE_NO_WINDOW, standard input NUL). */
#include "backup_git.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git_priv.h"
#include "constants.h"
#include "mod_version.h"
#include "proc.h"
#include "pyre.h"
#include "src_regions.h"

unsigned long backup_git_timeout_ms = 30000;

static const char *const GIT_VARS[] = {"GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE",
                                       "GIT_OBJECT_DIRECTORY"};

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);

static char *fmt(const char *f, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb.s;
}

static char *hex02(int64_t v)
{
    char digits[32];
    unsigned long long a = v < 0 ? (unsigned long long)0 - (unsigned long long)v : (unsigned long long)v;
    snprintf(digits, sizeof digits, "%llx", a);
    if (v < 0) return fmt("-%s", digits);
    return fmt("%s%s", strlen(digits) < 2 ? "0" : "", digits);
}

/* The decoded output of a git run: Python's text=True, encoding="utf-8", errors="replace". */
typedef struct {
    int code;
    char *out, *err;
} GitRun;

static void git_run_free(GitRun *r)
{
    free(r->out);
    free(r->err);
    memset(r, 0, sizeof *r);
}

/* GitManager._run: git -C ROOT args..., with the 30-second limit. False where subprocess.run raises: the program
 * cannot be started (FileNotFoundError) or the limit passed (TimeoutExpired). */
static bool git_run(const char *root, const char *const *args, size_t nargs, GitRun *r, BackupGitErr *err)
{
    const char **argv = util_xcalloc(nargs + 3, sizeof *argv);
    StrList env = proc_env_current();
    ProcOptions opt;
    ProcResult res;
    char *perr = NULL;
    unsigned long werr = 0;
    bool ok;
    memset(r, 0, sizeof *r);
    argv[0] = "git";
    argv[1] = "-C";
    argv[2] = root;
    for (size_t i = 0; i < nargs; i++) argv[3 + i] = args[i];
    for (size_t i = 0; i < sizeof GIT_VARS / sizeof GIT_VARS[0]; i++) proc_env_remove(&env, GIT_VARS[i]);
    memset(&opt, 0, sizeof opt);
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    opt.timeout_ms = backup_git_timeout_ms;
    opt.kill_tree_on_close = true;
    ok = proc_run(argv, nargs + 3, &opt, &res, &perr, &werr);
    if (!ok) {
        bg_err_set(err, bg_oserror_class(werr), false, "[WinError %lu] git could not be started: %s", werr,
                   perr ? perr : "");
    } else if (res.timed_out) {
        bg_err_set(err, "TimeoutExpired", false, "git timed out after %lu ms", backup_git_timeout_ms);
        proc_result_free(&res);
        ok = false;
    } else {
        r->code = res.code;
        r->out = proc_text(res.out, res.out_len, NULL);
        r->err = proc_text(res.err, res.err_len, NULL);
        proc_result_free(&res);
    }
    free(perr);
    strlist_free(&env);
    free(argv);
    return ok;
}

/* str.splitlines() on UTF-8 (the line ends of str.splitlines: \n, \r, \r\n, \v, \f, \x1c-\x1e, U+0085, U+2028,
 * U+2029). */
static void splitlines(const char *s, StrList *out)
{
    size_t start = 0, i = 0;
    memset(out, 0, sizeof *out);
    while (s[i]) {
        const unsigned char *u = (const unsigned char *)s + i;
        size_t n = 0;
        if (u[0] == '\r' && u[1] == '\n') n = 2;
        else if (u[0] == '\n' || u[0] == '\r' || u[0] == '\v' || u[0] == '\f' || (u[0] >= 0x1c && u[0] <= 0x1e)) n = 1;
        else if (u[0] == 0xc2 && u[1] == 0x85) n = 2;
        else if (u[0] == 0xe2 && u[1] == 0x80 && (u[2] == 0xa8 || u[2] == 0xa9)) n = 3;
        if (n) {
            strlist_push_n(out, s + start, i - start);
            i += n;
            start = i;
        } else {
            i++;
        }
    }
    if (i > start) strlist_push_n(out, s + start, i - start);
}

bool backup_git_is_repo(const char *repo_root)
{
    static const char *const args[] = {"rev-parse", "--is-inside-work-tree"};
    char *root = backup_git_path_norm(repo_root);
    GitRun r;
    BackupGitErr e = {0};
    bool yes = false;
    if (git_run(root, args, 2, &r, &e)) {
        char *s = bg_ustrip(r.out);
        yes = r.code == 0 && strcmp(s, "true") == 0;
        free(s);
        git_run_free(&r);
    }
    backup_git_err_free(&e);
    free(root);
    return yes;
}

void backup_git_status_list_free(BackupGitStatusList *l)
{
    for (size_t i = 0; i < l->n; i++) {
        free(l->v[i].st);
        free(l->v[i].path);
    }
    VEC_FREE(l);
}

void backup_git_group_list_free(BackupGitGroupList *l)
{
    for (size_t i = 0; i < l->n; i++) {
        free(l->v[i].title);
        free(l->v[i].msg);
        strlist_free(&l->v[i].paths);
    }
    VEC_FREE(l);
}

bool backup_git_get_status(const char *repo_root, BackupGitStatusList *out, BackupGitErr *err)
{
    static const char *const args[] = {"status", "--porcelain=v1", "-uall"};
    char *root = backup_git_path_norm(repo_root);
    GitRun r;
    StrList lines;
    memset(out, 0, sizeof *out);
    if (!git_run(root, args, 3, &r, err)) {
        free(root);
        return false;
    }
    free(root);
    if (r.code != 0) {
        char *s = bg_ustrip(r.err);
        bg_err_set(err, "RuntimeError", true, "%s", s[0] ? s : "git status failed");
        free(s);
        git_run_free(&r);
        return false;
    }
    splitlines(r.out, &lines);
    for (size_t i = 0; i < lines.n; i++) {
        const char *line = lines.v[i];
        size_t o2, o3, plen;
        char *path, *arrow;
        BackupGitStatus item;
        if (bg_ulen(line) < 4) continue;
        o2 = bg_uoffset(line, 2);
        o3 = bg_uoffset(line, 3);
        path = bg_ustrip(line + o3);
        plen = strlen(path);
        if (plen >= 1 && path[0] == '"' && path[plen - 1] == '"') {
            char *inner = plen >= 2 ? util_xstrndup(path + 1, plen - 2) : util_xstrdup("");
            free(path);
            path = inner;
        }
        arrow = strstr(path, " -> ");
        if (arrow) {
            char *rest = util_xstrdup(arrow + 4);
            free(path);
            path = rest;
        }
        item.st = util_xstrndup(line, o2);
        item.path = path;
        VEC_PUSH(out, item);
    }
    strlist_free(&lines);
    git_run_free(&r);
    return true;
}

bool backup_git_get_diff(const char *repo_root, const StrList *paths, int64_t max_chars, char **out, BackupGitErr *err)
{
    char *root = backup_git_path_norm(repo_root);
    bool have = paths && paths->n > 0;
    size_t n = have ? paths->n : 0;
    const char **args = util_xcalloc(n + 3, sizeof *args);
    GitRun r;
    char *text, *st;
    size_t len;
    bool ok = false;
    *out = NULL;
    args[0] = "diff";
    if (have) {
        args[1] = "--";
        for (size_t i = 0; i < n; i++) args[2 + i] = paths->v[i];
    }
    if (!git_run(root, args, have ? n + 2 : 1, &r, err)) goto done;
    text = r.out;
    r.out = NULL;
    git_run_free(&r);
    st = bg_ustrip(text);
    if (!st[0] && have) {
        args[0] = "diff";
        args[1] = "--cached";
        args[2] = "--";
        for (size_t i = 0; i < n; i++) args[3 + i] = paths->v[i];
        free(text);
        text = NULL;
        if (!git_run(root, args, n + 3, &r, err)) {
            free(st);
            goto done;
        }
        text = r.out;
        r.out = NULL;
        git_run_free(&r);
    }
    free(st);
    len = bg_ulen(text);
    if ((int64_t)len > max_chars) {
        int64_t keep = max_chars >= 0 ? max_chars : (int64_t)len + max_chars;
        size_t cut;
        char *t;
        if (keep < 0) keep = 0;
        cut = bg_uoffset(text, (size_t)keep);
        t = fmt("%.*s\n... [diff truncated for preview] ...\n", (int)cut, text);
        free(text);
        text = t;
    }
    *out = text;
    ok = true;
done:
    free(args);
    free(root);
    return ok;
}

bool backup_git_get_recent_commits(const char *repo_root, int64_t limit, StrList *out, BackupGitErr *err)
{
    char *root = backup_git_path_norm(repo_root);
    char *n = fmt("-n%lld", (long long)limit);
    const char *args[3];
    GitRun r;
    bool ok;
    memset(out, 0, sizeof *out);
    args[0] = "log";
    args[1] = n;
    args[2] = "--oneline";
    ok = git_run(root, args, 3, &r, err);
    if (ok) {
        if (r.code == 0) splitlines(r.out, out);
        git_run_free(&r);
    }
    free(n);
    free(root);
    return ok;
}

static void add_group(BackupGitGroupList *out, char *title, char *msg, StrList *paths)
{
    BackupGitGroup g;
    g.title = title;
    g.msg = msg;
    g.paths = *paths;
    memset(paths, 0, sizeof *paths);
    VEC_PUSH(out, g);
}

static bool in_groups(const BackupGitGroupList *g, const char *p)
{
    for (size_t i = 0; i < g->n; i++) {
        for (size_t k = 0; k < g->v[i].paths.n; k++) {
            if (strcmp(g->v[i].paths.v[k], p) == 0) return true;
        }
    }
    return false;
}

void backup_git_suggest_commit_groups(const BackupGitStatusList *items, BackupGitCharId active, BackupGitGroupList *out)
{
    StrList sel = {0};
    memset(out, 0, sizeof *out);
    if (active.set) {
        char *hx = hex02(active.v);
        const ConstChar *c = constants_char_by_id(active.v);
        char *name = c ? util_xstrdup(c->name) : fmt("pl%s", hx);
        char *mid = fmt("_%s.", hx), *e1 = fmt("box%s.c", hx), *e2 = fmt("hit_%s.c", hx), *e3 = fmt("hit_dt%s.c", hx);
        char *pat = fmt("^src/(?:s_pl|shl|pls)%s(?:_|\\.)", hx);
        PyRe *re = pyre_cached(pat, 0);
        for (size_t i = 0; i < items->n; i++) {
            const char *p = items->v[i].path;
            if (util_startswith(p, "data/") &&
                (strstr(p, mid) || util_endswith(p, e1) || util_endswith(p, e2) || util_endswith(p, e3)))
                strlist_push(&sel, p);
        }
        if (sel.n)
            add_group(out, fmt("Character data (pl%s %s)", hx, name),
                      fmt("pl%s (%s): update move data and hitboxes", hx, name), &sel);
        for (size_t i = 0; i < items->n; i++) {
            PyReMatch *m = pyre_match(re, items->v[i].path, 0, PYRE_END);
            if (m) {
                strlist_push(&sel, items->v[i].path);
                pyre_match_free(m);
            }
        }
        if (sel.n)
            add_group(out, fmt("Character code (pl%s %s)", hx, name),
                      fmt("pl%s (%s): update move code and meter gain", hx, name), &sel);
        free(pat);
        free(mid);
        free(e1);
        free(e2);
        free(e3);
        free(name);
        free(hx);
    }
    for (size_t i = 0; i < items->n; i++) {
        const char *p = items->v[i].path;
        bool bounce_file = strcmp(p, "include/pl_bounce.h") == 0;
        for (int f = 0; f < SRC_FILE_COUNT && !bounce_file; f++) /* pl_bounce.c and the row files included in it */
            bounce_file = src_files[f].home == SRC_FILE_BOUNCE && strcmp(p, src_files[f].slash) == 0;
        if (bounce_file) strlist_push(&sel, p);
    }
    if (sel.n)
        add_group(out, fmt("Bounce rules (%s)", src_files[SRC_FILE_BOUNCE].slash),
                  util_xstrdup("Combat: update ground/wall bounce rules"), &sel);
    for (size_t i = 0; i < items->n; i++) {
        if (strcmp(items->v[i].path, src_files[SRC_FILE_ACT].slash) == 0) strlist_push(&sel, items->v[i].path);
    }
    if (sel.n)
        add_group(out, fmt("Global whiff meter (%s)", src_files[SRC_FILE_ACT].slash),
                  util_xstrdup("Combat: adjust normal attack whiff meter gain"), &sel);
    for (size_t i = 0; i < items->n; i++) {
        if (util_startswith(items->v[i].path, "ports/")) strlist_push(&sel, items->v[i].path);
    }
    if (sel.n)
        add_group(out, util_xstrdup("PC port sources"), util_xstrdup("ports: update disc file checks / port integration"),
                  &sel);
    for (size_t i = 0; i < items->n; i++) {
        const char *p = items->v[i].path;
        if (util_startswith(p, "tools/") || strcmp(p, ".gitignore") == 0) strlist_push(&sel, p);
    }
    if (sel.n)
        add_group(out, util_xstrdup("Move Editor tool"), util_xstrdup("tools: add or update move property & hitbox editor"),
                  &sel);
    for (size_t i = 0; i < items->n; i++) {
        if (!in_groups(out, items->v[i].path)) strlist_push(&sel, items->v[i].path);
    }
    if (sel.n) add_group(out, util_xstrdup("Other modified files"), util_xstrdup("Update game data/source files"), &sel);
}

/* The result of a failed add or commit: stderr.strip() or stdout.strip(). */
static char *fail_text(const GitRun *r)
{
    char *s = bg_ustrip(r->err);
    if (s[0]) return s;
    free(s);
    return bg_ustrip(r->out);
}

/* The legacy CLI stays useful for ordinary repositories, but cannot bypass the mod's
 * versioning contract by omitting VERSION from its selection or staging its deletion. */
static bool generic_commit_allowed(const char *root, bool *allowed, BackupGitErr *err)
{
    char *path = backup_git_path_join(root, "VERSION");
    wchar_t *wide = bg_wide(path);
    DWORD a = GetFileAttributesW(wide), e = GetLastError();
    free(wide);
    free(path);
    *allowed = false;
    if (a != INVALID_FILE_ATTRIBUTES || (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND)) return true;
    GitRun r;
    const char *const tracked[] = {"ls-files", "--", "VERSION"};
    if (!git_run(root, tracked, 3, &r, err)) return false;
    bool absent = r.code == 0 && !r.out[0];
    git_run_free(&r);
    if (!absent) return true;
    const char *const head[] = {"rev-parse", "--verify", "HEAD"};
    if (!git_run(root, head, 3, &r, err)) return false;
    bool has_head = r.code == 0;
    git_run_free(&r);
    if (!has_head) { *allowed = true; return true; } /* ordinary unborn repository */
    const char *const tree[] = {"ls-tree", "HEAD", "--", "VERSION"};
    if (!git_run(root, tree, 4, &r, err)) return false;
    *allowed = r.code == 0 && !r.out[0];
    git_run_free(&r);
    return true;
}

bool backup_git_commit_files(const char *repo_root, const StrList *paths, const char *message, bool *ok, char **msg,
                             BackupGitErr *err)
{
    char *root, *m, *top;
    const char **args;
    GitRun r;
    bool same;
    *ok = false;
    *msg = NULL;
    if (!paths || paths->n == 0) {
        *msg = util_xstrdup("No files selected for commit.");
        return true;
    }
    m = bg_ustrip(message);
    if (!m[0]) {
        free(m);
        *msg = util_xstrdup("Commit message cannot be empty.");
        return true;
    }
    root = backup_git_path_norm(repo_root);
    /* the C's own check: ROOT must be the top level of its repository */
    {
        static const char *const tl[] = {"rev-parse", "--show-toplevel"};
        if (!git_run(root, tl, 2, &r, err)) {
            free(root);
            free(m);
            return false;
        }
        top = bg_ustrip(r.out);
        same = r.code == 0 && top[0] && bg_same_dir(top, root);
        git_run_free(&r);
        if (!same) {
            *msg = fmt("Refused to commit: %s is not the top level of a git repository (git's top level: %s).", root,
                       top[0] ? top : "none");
            free(top);
            free(root);
            free(m);
            return true;
        }
        free(top);
    }
    {
        bool allowed;
        if (!generic_commit_allowed(root, &allowed, err)) {
            free(root);
            free(m);
            return false;
        }
        if (!allowed) {
            *msg = util_xstrdup("Refused to commit: VERSION requires an explicit version bump.");
            free(root);
            free(m);
            return true;
        }
    }
    args = util_xcalloc(paths->n + 4, sizeof *args);
    args[0] = "add";
    args[1] = "--";
    for (size_t i = 0; i < paths->n; i++) args[2 + i] = paths->v[i];
    if (!git_run(root, args, paths->n + 2, &r, err)) goto fail;
    if (r.code != 0) {
        *msg = fail_text(&r);
        git_run_free(&r);
        goto refused;
    }
    git_run_free(&r);
    {
        const char **cargs = util_xcalloc(paths->n + 5, sizeof *cargs);
        bool started;
        cargs[0] = "commit";
        cargs[1] = "--only";
        cargs[2] = "-m";
        cargs[3] = m;
        cargs[4] = "--";
        for (size_t i = 0; i < paths->n; i++) cargs[5 + i] = paths->v[i];
        started = git_run(root, cargs, paths->n + 5, &r, err);
        free(cargs);
        if (!started) goto fail;
    }
    if (r.code != 0) {
        *msg = fail_text(&r);
        git_run_free(&r);
        goto refused;
    }
    {
        char *s = bg_ustrip(r.out);
        if (s[0]) {
            *msg = s;
        } else {
            free(s);
            *msg = util_xstrdup("Committed successfully.");
        }
    }
    git_run_free(&r);
    *ok = true;
refused:
    free(args);
    free(root);
    free(m);
    return true;
fail:
    free(args);
    free(root);
    free(m);
    return false;
}

/* ---- versioned commit ---- */

/* Run a checked git command. A failure after VERSION is written must still reach the
 * restoration path, even when the process failed to launch or timed out. */
static bool git_checked(const char *root, const char *const *args, size_t n, char **out, char **problem)
{
    GitRun r;
    BackupGitErr e = {0};
    if (!git_run(root, args, n, &r, &e)) {
        *problem = util_xstrdup(e.msg ? e.msg : "git could not be run");
        backup_git_err_free(&e);
        return false;
    }
    bool ok = r.code == 0;
    if (!ok) {
        *problem = fail_text(&r);
        if (!(*problem)[0]) {
            free(*problem);
            *problem = fmt("git %s failed (exit %d).",
                           !strcmp(args[0], "--literal-pathspecs") ? args[1] : args[0], r.code);
        }
    }
    else if (out) *out = bg_ustrip(r.out);
    git_run_free(&r);
    return ok;
}

static bool read_version_bytes(const wchar_t *path, unsigned char **out, size_t *len)
{
    *out = NULL;
    DWORD attr = GetFileAttributesW(path);
    if (attr == INVALID_FILE_ATTRIBUTES ||
        (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_READONLY))) return false;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size;
    DWORD got = 0;
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart > 0 && size.QuadPart <= 65536;
    if (ok) {
        *len = (size_t)size.QuadPart;
        *out = util_xmalloc(*len);
        ok = ReadFile(h, *out, (DWORD)*len, &got, NULL) && got == *len;
    }
    CloseHandle(h);
    if (!ok) { free(*out); *out = NULL; }
    return ok;
}

static bool version_matches(const wchar_t *path, const void *bytes, size_t len)
{
    unsigned char *actual = NULL;
    size_t n = 0;
    bool ok = read_version_bytes(path, &actual, &n) && n == len && !memcmp(actual, bytes, len);
    free(actual);
    return ok;
}

/* Prepare and flush a sibling file before replacing VERSION. A failed preparation
 * cannot truncate the original. The same routine restores its exact original bytes. */
static bool replace_version(const wchar_t *dir, const wchar_t *path, const void *bytes, size_t len)
{
    wchar_t tmp[MAX_PATH];
    if (!GetTempFileNameW(dir, L"mv", 0, tmp)) return false;
    HANDLE h = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, TRUNCATE_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    bool ok = h != INVALID_HANDLE_VALUE &&
              WriteFile(h, bytes, (DWORD)len, &written, NULL) && written == len && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (ok) ok = MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(tmp);
    return ok;
}

static bool selected_file(const char *root, const char *path)
{
    /* Git's status paths use / and are relative. Reject Windows aliases and broad
     * pathspecs before they can expand the selected set or include VERSION. */
    if (!path[0] || path[0] == '/' || strpbrk(path, "\\:\r\n") || !_stricmp(path, "VERSION")) return false;
    const char *part = path;
    for (const char *p = path; ; p++) {
        if (*p && *p != '/') continue;
        if (p == part || p[-1] == '.' || p[-1] == ' ') return false;
        if (!*p) break;
        part = p + 1;
    }
    char *full = backup_git_path_join(root, path);
    wchar_t *w = bg_wide(full);
    DWORD attr = GetFileAttributesW(w), e = GetLastError();
    free(w);
    free(full);
    return attr != INVALID_FILE_ATTRIBUTES ? !(attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) :
           e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

bool backup_git_commit_versioned(const char *repo_root, const StrList *paths, const char *message, int bump_kind,
                                 bool *ok, char **msg, BackupGitErr *err)
{
    char *root = backup_git_path_norm(repo_root), *m = bg_ustrip(message);
    char *top = NULL, *head = NULL, *new_head = NULL, *text = NULL, *problem = NULL;
    char *version = NULL, *subject = NULL, *bumped = NULL, *ref = NULL, *vpath = NULL, *blob = NULL;
    wchar_t *wpath = NULL, *wroot = NULL;
    unsigned char *original = NULL;
    size_t original_len = 0;
    const char **args = NULL;
    bool written = false, committed = false;
    ModVersion old, next;
    *ok = false;
    *msg = NULL;
    (void)err;
    if (!paths || !paths->n) { problem = util_xstrdup("No files selected for commit."); goto done; }
    if (!m[0]) { problem = util_xstrdup("Commit message cannot be empty."); goto done; }
    if (bump_kind < 0 || bump_kind >= MOD_VERSION_KINDS) {
        problem = util_xstrdup("Select a version bump kind before committing."); goto done;
    }
    if (!git_checked(root, (const char *const[]){"rev-parse", "--show-toplevel"}, 2, &top, &problem)) goto done;
    if (!top[0] || !bg_same_dir(top, root)) {
        problem = util_xstrdup("Refused to commit: root is not the top level of its own git repository."); goto done;
    }
    for (size_t i = 0; i < paths->n; i++) {
        if (!selected_file(root, paths->v[i])) {
            problem = fmt("Refused to commit: invalid selected file '%s' (VERSION is automatic).", paths->v[i]);
            goto done;
        }
    }
    if (!git_checked(root, (const char *const[]){"rev-parse", "--verify", "HEAD"}, 3, &head, &problem)) goto done;
    if (!git_checked(root, (const char *const[]){"ls-files", "-v", "--", "VERSION"}, 4, &text, &problem)) goto done;
    if (strcmp(text, "H VERSION")) { problem = util_xstrdup("VERSION must be a normal tracked file."); goto done; }
    free(text); text = NULL;
    if (!git_checked(root, (const char *const[]){"status", "--porcelain=v1", "-uall", "--", "VERSION"}, 5,
                     &text, &problem)) goto done;
    if (text[0]) { problem = util_xstrdup("VERSION has staged or unstaged changes; resolve them before committing."); goto done; }
    free(text); text = NULL;
    vpath = backup_git_path_join(root, "VERSION");
    wpath = bg_wide(vpath);
    wroot = bg_wide(root);
    if (!read_version_bytes(wpath, &original, &original_len)) {
        problem = util_xstrdup("Cannot read a writable, ordinary VERSION file."); goto done;
    }
    if (!mod_version_parse((const char *)original, original_len, &old, &problem) ||
        !mod_version_next(&old, bump_kind, &next, &problem)) goto done;
    /* Explicitly check the content against HEAD as well, rather than relying on the index stat cache. */
    if (!git_checked(root, (const char *const[]){"rev-parse", "HEAD:VERSION", ":VERSION"}, 3, &text, &problem)) goto done;
    char *nl = strchr(text, '\n');
    if (!nl) { problem = util_xstrdup("Cannot verify VERSION against HEAD."); goto done; }
    *nl++ = 0;
    if (strcmp(text, nl)) { problem = util_xstrdup("VERSION differs in the index and HEAD."); goto done; }
    blob = util_xstrdup(text);
    free(text); text = NULL;
    bool hash_ok = git_checked(root, (const char *const[]){"hash-object", "--path=VERSION", "VERSION"}, 3,
                               &text, &problem) && !strcmp(blob, text);
    if (!hash_ok) {
        if (!problem) problem = util_xstrdup("VERSION working-tree content differs from HEAD.");
        goto done;
    }
    free(text); text = NULL;
    version = mod_version_show(&next);
    ref = fmt("refs/tags/%s", version);
    GitRun tag;
    BackupGitErr tag_err = {0};
    if (!git_run(root, (const char *const[]){"show-ref", "--verify", "--quiet", ref}, 4, &tag, &tag_err)) {
        problem = util_xstrdup(tag_err.msg ? tag_err.msg : "Cannot check the version tag.");
        backup_git_err_free(&tag_err);
        goto done;
    }
    int tag_code = tag.code;
    git_run_free(&tag);
    if (tag_code != 1) {
        problem = tag_code == 0 ? fmt("Version tag %s already exists; no commit was made.", version) :
                                 fmt("Cannot check whether version tag %s exists.", version);
        goto done;
    }

    args = util_xcalloc(paths->n + 7, sizeof *args);
    args[0] = "--literal-pathspecs"; args[1] = "add"; args[2] = "--";
    for (size_t i = 0; i < paths->n; i++) args[3 + i] = paths->v[i];
    if (!git_checked(root, args, paths->n + 3, NULL, &problem)) goto done;
    args[1] = "diff"; args[2] = "--cached"; args[3] = "--name-only"; args[4] = "--";
    for (size_t i = 0; i < paths->n; i++) args[5 + i] = paths->v[i];
    if (!git_checked(root, args, paths->n + 5, &text, &problem)) goto done;
    if (!text[0]) { problem = util_xstrdup("Selected files have no changes to commit."); goto done; }
    free(text); text = NULL;
    /* Recheck HEAD and the VERSION index entry after preparing the selected paths.
     * A concurrent change is not permission to overwrite a new version baseline. */
    if (!git_checked(root, (const char *const[]){"rev-parse", "HEAD", ":VERSION"}, 3, &text, &problem)) goto done;
    nl = strchr(text, '\n');
    if (!nl) { problem = util_xstrdup("Cannot recheck HEAD and VERSION."); goto done; }
    *nl++ = 0;
    if (strcmp(head, text) || strcmp(blob, nl)) {
        problem = util_xstrdup("HEAD or the VERSION index entry changed; no commit was made."); goto done;
    }
    free(text); text = NULL;
    bumped = fmt("%s\n", version);
    if (!version_matches(wpath, original, original_len) ||
        !replace_version(wroot, wpath, bumped, strlen(bumped))) {
        problem = util_xstrdup("VERSION changed or could not be replaced; no commit was made."); goto done;
    }
    written = true;
    subject = fmt("%s %s", version, m);
    args[0] = "--literal-pathspecs"; args[1] = "commit"; args[2] = "--only";
    args[3] = "-m"; args[4] = subject; args[5] = "--";
    for (size_t i = 0; i < paths->n; i++) args[6 + i] = paths->v[i];
    args[6 + paths->n] = "VERSION";
    bool commit_ok = git_checked(root, args, paths->n + 7, NULL, &problem);
    /* Even a timeout or failing post-commit hook can leave a new HEAD. Never roll
     * back VERSION if a commit was made or HEAD cannot be determined. */
    char *head_problem = NULL;
    if (!git_checked(root, (const char *const[]){"rev-parse", "--verify", "HEAD"}, 3,
                     &new_head, &head_problem)) {
        free(problem);
        problem = fmt("Commit outcome unknown; HEAD could not be read (%s). VERSION retained; inspect Git before retrying.",
                      head_problem);
        free(head_problem);
        written = false; /* deliberately do not roll back an unknown commit */
        goto done;
    }
    committed = strcmp(head, new_head) != 0;
    if (!commit_ok || !committed) {
        if (committed) {
            char *why = problem;
            problem = fmt("HEAD changed to %s during commit, but Git reported failure: %s. VERSION retained; no tag created.",
                          new_head, why ? why : "unknown error");
            free(why);
        } else if (!problem) problem = util_xstrdup("Git did not create a commit.");
        goto done;
    }
    /* Validate the new commit itself (including hook-edited subject or VERSION)
     * and tag that object, not whichever commit HEAD might later point at. */
    char *parent = fmt("%s^", new_head);
    bool parent_ok = git_checked(root, (const char *const[]){"rev-parse", parent}, 2, &text, &problem) &&
                     !strcmp(head, text);
    free(parent);
    free(text); text = NULL;
    if (!parent_ok) goto tag_failed;
    if (!git_checked(root, (const char *const[]){"log", "-1", "--format=%s", new_head}, 4, &text, &problem)) goto tag_failed;
    if (!util_startswith(text, version) || text[strlen(version)] != ' ') goto tag_failed;
    free(text); text = NULL;
    char *tree_version = fmt("%s:VERSION", new_head);
    bool content_ok = git_checked(root, (const char *const[]){"show", tree_version}, 2, &text, &problem) &&
                      !strcmp(text, version);
    free(tree_version);
    if (!content_ok) goto tag_failed;
    if (!git_checked(root, (const char *const[]){"tag", "--", version, new_head}, 4, NULL, &problem)) goto tag_failed;
    *ok = true;
    *msg = fmt("Committed %s and created tag %s.\n%s", new_head, version, subject);
    goto done;

tag_failed: {
        char *why = problem;
        problem = fmt("Commit %s succeeded, but tag %s could not be created or verified: %s. The commit and VERSION were retained; inspect Git before retrying.",
                      new_head, version, why ? why : "the commit did not match the version contract");
        free(why);
    }
done:
    if (written && !committed) {
        bool restored = version_matches(wpath, original, original_len) ||
                        (version_matches(wpath, bumped, strlen(bumped)) &&
                         replace_version(wroot, wpath, original, original_len));
        /* --only normally leaves the real VERSION index entry intact on failure.
         * Repair only this originally clean path if Git nevertheless changed it. */
        GitRun r;
        BackupGitErr e = {0};
        if (git_run(root, (const char *const[]){"diff", "--cached", "--quiet", "--", "VERSION"}, 5, &r, &e)) {
            if (r.code == 1) {
                git_run_free(&r);
                if (!git_run(root, (const char *const[]){"reset", "-q", "HEAD", "--", "VERSION"}, 5, &r, &e)) restored = false;
                else if (r.code != 0) restored = false;
            } else if (r.code != 0) restored = false;
            git_run_free(&r);
        } else restored = false;
        backup_git_err_free(&e);
        if (!restored) {
            char *why = problem;
            problem = fmt("%s\nVERSION restoration incomplete; inspect the file and index before retrying.",
                          why ? why : "Commit failed.");
            free(why);
        }
    }
    if (!*ok) *msg = problem ? problem : util_xstrdup("Commit refused.");
    else free(problem);
    free(args); free(original); free(wpath); free(wroot); free(vpath);
    free(ref); free(bumped); free(subject); free(version); free(blob);
    free(text); free(new_head); free(head); free(top); free(m); free(root);
    return true;
}

/* ---- rebuild_pc_port ---- */

/* dict(os.environ) on Windows: the names in upper case, without the "=X:" entries. */
static StrList python_environ(void)
{
    StrList cur = proc_env_current(), out = {0};
    for (size_t i = 0; i < cur.n; i++) {
        const char *e = cur.v[i], *eq;
        char *up, *val;
        if (e[0] == '=') continue;
        eq = strchr(e, '=');
        if (!eq) continue;
        up = util_xstrndup(e, (size_t)(eq - e));
        for (char *p = up; *p; p++) {
            if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 'a' + 'A');
        }
        val = util_xstrdup(eq + 1);
        if (!proc_env_get(&out, up)) proc_env_set(&out, up, val);
        free(up);
        free(val);
    }
    strlist_free(&cur);
    return out;
}

/* The lines of a running cmake for the caller's on_line: each stream is cut into lines in its own fixed buffer (no
 * allocation while the child runs); a line longer than the buffer is handed on in pieces, a "\r" before its "\n" is
 * dropped, and the last line without a newline is handed on when the run ends. */
enum { LINE_CUT = 2048 };
typedef struct {
    BackupGitLineFn on_line;
    void *ctx;
    char part[2][LINE_CUT + 1];
    size_t len[2];
} LineCut;

static void line_cut_emit(LineCut *lc, int s)
{
    size_t n = lc->len[s];
    if (n && lc->part[s][n - 1] == '\r') n--;
    lc->part[s][n] = 0;
    lc->on_line(lc->ctx, lc->part[s]);
    lc->len[s] = 0;
}

static void line_cut_output(void *ctx, int stream, const char *data, size_t len)
{
    LineCut *lc = ctx;
    int s = stream == 2 ? 1 : 0;
    for (size_t i = 0; i < len; i++) {
        if (data[i] == '\n') {
            line_cut_emit(lc, s);
            continue;
        }
        if (lc->len[s] == LINE_CUT) line_cut_emit(lc, s);
        lc->part[s][lc->len[s]++] = data[i];
    }
}

static void line_cut_finish(LineCut *lc)
{
    for (int s = 0; s < 2; s++)
        if (lc->len[s]) line_cut_emit(lc, s);
}

/* One cmake run: true when it ran; *code and *text ((stdout + "\n" + stderr).strip()). on_line (NULL: none) gets each
 * line of its output as it comes; should_stop (NULL: none) may end it, and then *stopped is true. */
static bool run_cmake(const char *cmake, const char *const *argv, size_t argc, const StrList *env, BackupGitLineFn on_line,
                      void *line_ctx, bool (*should_stop)(void *), void *stop_ctx, bool *stopped, int *code, char **text,
                      BackupGitErr *err)
{
    LineCut *lc = NULL;
    ProcOptions opt;
    ProcResult res;
    char *perr = NULL, *o, *e, *both;
    unsigned long werr = 0;
    const char **av = util_xcalloc(argc + 1, sizeof *av);
    av[0] = cmake;
    for (size_t i = 0; i < argc; i++) av[1 + i] = argv[i];
    memset(&opt, 0, sizeof opt);
    opt.env = (const char *const *)env->v;
    opt.nenv = env->n;
    opt.kill_tree_on_close = true;
    opt.should_stop = should_stop;
    opt.stop_ctx = stop_ctx;
    if (on_line) {
        lc = util_xcalloc(1, sizeof *lc);
        lc->on_line = on_line;
        lc->ctx = line_ctx;
        opt.on_output = line_cut_output;
        opt.output_ctx = lc;
    }
    if (!proc_run(av, argc + 1, &opt, &res, &perr, &werr)) {
        bg_err_set(err, bg_oserror_class(werr), false, "[WinError %lu] %s could not be started: %s", werr, cmake,
                   perr ? perr : "");
        free(perr);
        free(av);
        free(lc);
        return false;
    }
    free(av);
    if (lc) line_cut_finish(lc);
    free(lc);
    o = proc_text(res.out, res.out_len, NULL);
    e = proc_text(res.err, res.err_len, NULL);
    both = fmt("%s\n%s", o, e);
    *text = bg_ustrip(both);
    *code = res.code;
    *stopped = res.stopped;
    free(both);
    free(o);
    free(e);
    proc_result_free(&res);
    return true;
}

bool backup_git_rebuild_pc_port_to(const char *repo_root, const char *cmake, const char *prefix,
                                  bool *ok, char **msg, BackupGitErr *err)
{
    return backup_git_rebuild_pc_port_lines(repo_root, cmake, prefix, NULL, NULL, ok, msg, err);
}

bool backup_git_rebuild_pc_port_lines(const char *repo_root, const char *cmake, const char *prefix,
                                      BackupGitLineFn on_line, void *line_ctx, bool *ok, char **msg, BackupGitErr *err)
{
    BackupGitRebuildHooks hooks = {.on_line = on_line, .line_ctx = line_ctx};
    return backup_git_rebuild_pc_port_hooked(repo_root, cmake, prefix, &hooks, ok, NULL, msg, err);
}

bool backup_git_rebuild_pc_port_hooked(const char *repo_root, const char *cmake, const char *prefix,
                                       const BackupGitRebuildHooks *hooks, bool *ok, bool *cancelled, char **msg,
                                       BackupGitErr *err)
{
    static const BackupGitRebuildHooks none = {0};
    if (!hooks) hooks = &none;
    BackupGitLineFn on_line = hooks->on_line;
    void *line_ctx = hooks->line_ctx;
    bool stopped = false;
    if (cancelled) *cancelled = false;
    char *root = backup_git_path_norm(repo_root);
    char *ports = backup_git_path_join(root, "ports");
    char *build = backup_git_path_join(ports, "build");
    char *dist = prefix ? util_xstrdup(prefix) : backup_git_path_join(ports, "build-dist");
    StrList env = python_environ();
    const char *path = proc_env_get(&env, "PATH");
    char *newpath = fmt("C:\\msys64\\mingw32\\bin;%s", path ? path : "");
    char *text = NULL;
    int code = 0;
    bool ran = false;
    *ok = false;
    *msg = NULL;
    if (!cmake) cmake = "cmake";
    proc_env_set(&env, "PATH", newpath);
    {
        const char *a1[] = {"--build", build};
        if (hooks->on_phase) hooks->on_phase(hooks->ctx, BACKUP_GIT_BUILDING);
        if (!run_cmake(cmake, a1, 2, &env, on_line, line_ctx, hooks->should_stop, hooks->ctx, &stopped, &code, &text,
                       err))
            goto done;
        if (stopped) {
            *msg = util_xstrdup("cmake --build was cancelled.");
            if (cancelled) *cancelled = true;
            ran = true;
            goto done;
        }
        if (code != 0) {
            *msg = fmt("cmake --build failed:\n%s", text);
            ran = true;
            goto done;
        }
        free(text);
        text = NULL;
    }
    {
        const char *a2[] = {"--install", build, "--prefix", dist};
        if (hooks->on_phase) hooks->on_phase(hooks->ctx, BACKUP_GIT_INSTALLING);
        if (!run_cmake(cmake, a2, 4, &env, on_line, line_ctx, NULL, NULL, &stopped, &code, &text, err)) goto done;
        if (code != 0) {
            *msg = fmt("cmake --install failed:\n%s", text);
            ran = true;
            goto done;
        }
    }
    *ok = true;
    *msg = util_xstrdup("Rebuilt and installed mvc2dc.exe (the Dreamcast version) to ports/build-dist/.");
    ran = true;
done:
    free(text);
    free(newpath);
    strlist_free(&env);
    free(build);
    free(dist);
    free(ports);
    free(root);
    return ran;
}

bool backup_git_rebuild_pc_port(const char *repo_root, const char *cmake, bool *ok, char **msg, BackupGitErr *err)
{
    return backup_git_rebuild_pc_port_to(repo_root, cmake, NULL, ok, msg, err);
}
