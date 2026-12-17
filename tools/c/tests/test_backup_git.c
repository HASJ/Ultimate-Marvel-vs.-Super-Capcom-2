/* Tests of lib/backup_git (tools/move_editor/backup_git.py).
 *
 * 1. The comparison's steps (backup_git_cases.inc, generated from the Python's run of the same steps): each step runs
 *    here on a new side directory under the temp directory, every command through backup_git_cli, and its exit code,
 *    its output and the change of the side's tree since the previous command must equal the Python's.
 * 2. test_05_backup_restore_and_git_helpers of tools/move_editor/test_editor.py, its GitManager half on a scratch
 *    repository.
 * 3. The C's own refusals: commit_files on a folder inside a repository and on a plain folder commits nothing, and a
 *    GIT_DIR in the environment does not send the commit to another repository.
 *
 * Every root and every git command is under the temp directory (never in a checkout). The parts that need git skip with
 * a printed line when git is not on the PATH, or when the temp directory is itself inside a git repository. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "backup_git_priv.h"
#include "mod_version.h"
#include "proc.h"
#include "sha256.h"
#include "test.h"
#include "util.h"

void suite_backup_git(void);

typedef struct {
    char kind;          /* R root, W write, M mkdir, X rm, O read-only flag, G git, C command, F command (first line) */
    const char *a[12];  /* the arguments, NULL-terminated */
    const char *data;   /* W: the bytes */
    size_t len;
    int exit;                  /* C, F: the exit code */
    const char *const *out;    /* C, F: the output, in pieces */
    const char *const *delta;  /* C, F: the tree's change since the previous command, in pieces */
} BgCase;

#include "backup_git_cases.inc"

static const char *const GIT_VARS[] = {"GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE",
                                       "GIT_OBJECT_DIRECTORY"};

static char *side;    /* the side directory, resolved */
static bool have_git; /* git runs and the temp directory is not inside a repository */

/* ---- small helpers ---- */

static char *joined(const char *const *pieces)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; pieces && pieces[i]; i++) sb_puts(&sb, pieces[i]);
    return sb_take(&sb);
}

static char *cat3(const char *a, const char *b, const char *c)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, a);
    sb_puts(&sb, b);
    sb_puts(&sb, c);
    return sb_take(&sb);
}

/* SIDE/rel with "/" made "\" */
static char *side_path(const char *rel)
{
    char *r = util_replace(rel, "/", "\\");
    char *p = cat3(side, "\\", r);
    free(r);
    return p;
}

/* <SIDE_POSIX>, <SIDE> and <DRIVE> in s */
static char *subst(const char *s)
{
    char *posix = util_replace(side, "\\", "/");
    char *drive = util_xstrndup(side, 2);
    char *a = util_replace(s, "<SIDE_POSIX>", posix);
    char *b = util_replace(a, "<SIDE>", side);
    char *c = util_replace(b, "<DRIVE>", drive);
    free(posix);
    free(drive);
    free(a);
    free(b);
    return c;
}

/* the side's text in s, in its four forms (repr of a repr, repr, posix, plain), made <SIDE> */
static char *unsubst(const char *s)
{
    char *forms[4];
    char *cur = util_xstrdup(s);
    forms[0] = util_replace(side, "\\", "\\\\\\\\");
    forms[1] = util_replace(side, "\\", "\\\\");
    forms[2] = util_replace(side, "\\", "/");
    forms[3] = util_xstrdup(side);
    for (int i = 0; i < 4; i++) {
        char *n = util_replace(cur, forms[i], "<SIDE>");
        free(cur);
        free(forms[i]);
        cur = n;
    }
    return cur;
}

static void set_mtime(const char *path, long long unix_s)
{
    wchar_t *w = bg_wide(path);
    HANDLE h = CreateFileW(w, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        unsigned long long t = (unsigned long long)(unix_s + 11644473600LL) * 10000000ULL;
        FILETIME ft;
        ft.dwLowDateTime = (DWORD)t;
        ft.dwHighDateTime = (DWORD)(t >> 32);
        SetFileTime(h, NULL, &ft, &ft);
        CloseHandle(h);
    }
    free(w);
}

static void set_ro(const char *path, bool ro)
{
    wchar_t *w = bg_wide(path);
    DWORD a = GetFileAttributesW(w);
    if (a != INVALID_FILE_ATTRIBUTES) {
        a = ro ? (a | FILE_ATTRIBUTE_READONLY) : (a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
        SetFileAttributesW(w, a ? a : FILE_ATTRIBUTE_NORMAL);
    }
    free(w);
}

static bool write_file(const char *path, const char *data, size_t len)
{
    BackupGitErr e = {0};
    char *parent = bg_parent(path);
    wchar_t *w;
    HANDLE h;
    DWORD done = 0;
    bool ok;
    bg_mkdirs(parent, &e);
    backup_git_err_free(&e);
    free(parent);
    set_ro(path, false);
    w = bg_wide(path);
    h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = WriteFile(h, data, (DWORD)len, &done, NULL) && done == len;
    CloseHandle(h);
    return ok;
}

static void rm_tree(const char *path)
{
    wchar_t *w = bg_wide(path);
    DWORD a = GetFileAttributesW(w);
    if (a == INVALID_FILE_ATTRIBUTES) {
        free(w);
        return;
    }
    if (a & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(w, a & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    if (a & FILE_ATTRIBUTE_DIRECTORY) {
        StrList names = {0};
        BackupGitErr e = {0};
        if (bg_list_dir(path, &names, &e)) {
            for (size_t i = 0; i < names.n; i++) {
                char *c = cat3(path, "\\", names.v[i]);
                rm_tree(c);
                free(c);
            }
        }
        backup_git_err_free(&e);
        strlist_free(&names);
        RemoveDirectoryW(w);
    } else {
        DeleteFileW(w);
    }
    free(w);
}

/* ---- the tree, as backup_drive.py prints it ---- */

typedef struct {
    char *key, *line;
} TreeEntry;
typedef VEC(TreeEntry) Tree;

static int entry_cmp(const void *a, const void *b)
{
    return strcmp(((const TreeEntry *)a)->key, ((const TreeEntry *)b)->key);
}

static void tree_walk(const char *dir, const char *rel, Tree *t)
{
    char *pat = cat3(dir, "\\", "*");
    wchar_t *w = bg_wide(pat);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    free(pat);
    free(w);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char *name;
        char *r, *full;
        TreeEntry e;
        StrBuf sb;
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
        name = bg_narrow(fd.cFileName, wcslen(fd.cFileName));
        if (!rel[0] && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && strncmp(name, "git_", 4) == 0) {
            free(name);
            continue;
        }
        r = rel[0] ? cat3(rel, "/", name) : util_xstrdup(name);
        full = cat3(dir, "\\", name);
        sb_init(&sb);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            sb_printf(&sb, "D %s", r);
            tree_walk(full, r, t);
        } else {
            const char *ro = (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY) ? "ro" : "rw";
            if (strcmp(name, "manifest.json") == 0) {
                wchar_t *wf = bg_wide(full);
                HANDLE fh = CreateFileW(wf, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
                sb_printf(&sb, "F %s - - - %s\n  bytes: ", r, ro);
                if (fh != INVALID_HANDLE_VALUE) {
                    unsigned char buf[4096];
                    DWORD got;
                    while (ReadFile(fh, buf, sizeof buf, &got, NULL) && got > 0) {
                        for (DWORD i = 0; i < got; i++) {
                            if (buf[i] >= 0x20 && buf[i] <= 0x7E && buf[i] != 0x5C)
                                sb_putc(&sb, (char)buf[i]);
                            else
                                sb_printf(&sb, "\\x%02x", buf[i]);
                        }
                    }
                    CloseHandle(fh);
                }
                free(wf);
            } else {
                char hex[65] = "";
                unsigned long werr = 0;
                unsigned long long size = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
                unsigned long long ft = ((unsigned long long)fd.ftLastWriteTime.dwHighDateTime << 32) |
                                        fd.ftLastWriteTime.dwLowDateTime;
                long long mt = (long long)(ft / 10000000ULL) - 11644473600LL;
                sha256_file(full, hex, &werr);
                sb_printf(&sb, "F %s %llu %s %lld %s", r, size, hex, mt, ro);
            }
        }
        e.key = r;
        e.line = sb_take(&sb);
        VEC_PUSH(t, e);
        free(full);
        free(name);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static Tree tree_of_side(void)
{
    Tree t = {0};
    tree_walk(side, "", &t);
    if (t.n) qsort(t.v, t.n, sizeof *t.v, entry_cmp);
    for (size_t i = 0; i < t.n; i++) {
        char *u = unsubst(t.v[i].line);
        free(t.v[i].line);
        t.v[i].line = u;
    }
    return t;
}

static void tree_free(Tree *t)
{
    for (size_t i = 0; i < t->n; i++) {
        free(t->v[i].key);
        free(t->v[i].line);
    }
    VEC_FREE(t);
}

static bool tree_has(const Tree *t, const char *line)
{
    for (size_t i = 0; i < t->n; i++)
        if (strcmp(t->v[i].line, line) == 0) return true;
    return false;
}

/* "-" and the entries of prev that went, then "+" and those of cur that came, each followed by "\n" */
static char *tree_delta(const Tree *prev, const Tree *cur)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < prev->n; i++)
        if (!tree_has(cur, prev->v[i].line)) sb_printf(&sb, "-%s\n", prev->v[i].line);
    for (size_t i = 0; i < cur->n; i++)
        if (!tree_has(prev, cur->v[i].line)) sb_printf(&sb, "+%s\n", cur->v[i].line);
    return sb_take(&sb);
}

/* ---- git and the environment ---- */

/* git -C dir args... with this process's environment minus the GIT_* variables that pick a repository. *out (when not
 * NULL) gets standard output. Returns the exit code, -1 when git could not run. */
static int git_in(const char *dir, const char *const *args, size_t n, char **out)
{
    const char **argv = util_xcalloc(n + 3, sizeof *argv);
    StrList env = proc_env_current();
    ProcOptions o;
    ProcResult r;
    int code = -1;
    argv[0] = "git";
    argv[1] = "-C";
    argv[2] = dir;
    for (size_t i = 0; i < n; i++) argv[3 + i] = args[i];
    for (size_t i = 0; i < sizeof GIT_VARS / sizeof GIT_VARS[0]; i++) proc_env_remove(&env, GIT_VARS[i]);
    memset(&o, 0, sizeof o);
    o.env = (const char *const *)env.v;
    o.nenv = env.n;
    o.cwd = side;
    o.timeout_ms = 120000;
    if (out) *out = NULL;
    if (proc_run(argv, n + 3, &o, &r, NULL, NULL)) {
        code = r.timed_out ? -1 : r.code;
        if (out) *out = proc_text(r.out, r.out_len, NULL);
        proc_result_free(&r);
    }
    strlist_free(&env);
    free(argv);
    return code;
}

static int commit_count(const char *dir)
{
    static const char *const a[] = {"rev-list", "--count", "HEAD"};
    char *out = NULL;
    int n = -1;
    if (git_in(dir, a, 3, &out) == 0 && out) n = atoi(out);
    free(out);
    return n;
}

typedef struct {
    wchar_t *name, *old; /* old NULL: it was not set */
} SavedVar;

static SavedVar save_var(const char *name)
{
    SavedVar s;
    DWORD n;
    s.name = bg_wide(name);
    s.old = NULL;
    n = GetEnvironmentVariableW(s.name, NULL, 0);
    if (n > 0) {
        s.old = util_xcalloc(n + 1, sizeof *s.old);
        GetEnvironmentVariableW(s.name, s.old, n + 1);
    }
    return s;
}

static void set_var(const char *name, const char *value)
{
    wchar_t *n = bg_wide(name), *v = value ? bg_wide(value) : NULL;
    SetEnvironmentVariableW(n, v);
    free(n);
    free(v);
}

static void restore_var(SavedVar *s)
{
    SetEnvironmentVariableW(s->name, s->old);
    free(s->name);
    free(s->old);
}

/* ---- 1. the comparison's steps ---- */

static void run_steps(void)
{
    char *root = util_xstrdup(side);
    Tree prev = {0};
    size_t end = sizeof bg_cases / sizeof bg_cases[0];
    int commands = 0;
    if (!have_git) end = BG_CASES_GIT_FROM;
    for (size_t k = 0; k < end; k++) {
        const BgCase *c = &bg_cases[k];
        size_t na = 0;
        while (c->a[na]) na++;
        switch (c->kind) {
        case 'R':
            free(root);
            root = side_path(c->a[0]);
            {
                BackupGitErr e = {0};
                bg_mkdirs(root, &e);
                backup_git_err_free(&e);
            }
            break;
        case 'W': {
            char *p = side_path(c->a[0]);
            char *d = util_xstrndup(c->data, c->len);
            char *s = subst(d);
            CHECK(write_file(p, s, strlen(s)));
            set_mtime(p, BG_MTIME);
            free(s);
            free(d);
            free(p);
            break;
        }
        case 'M': {
            char *p = side_path(c->a[0]);
            BackupGitErr e = {0};
            CHECK(bg_mkdirs(p, &e));
            backup_git_err_free(&e);
            free(p);
            break;
        }
        case 'X': {
            char *p = side_path(c->a[0]);
            rm_tree(p);
            free(p);
            break;
        }
        case 'O': {
            char *p = side_path(c->a[0]);
            set_ro(p, strcmp(c->a[1], "1") == 0);
            free(p);
            break;
        }
        case 'G': {
            char *d = side_path(c->a[0]);
            char *g = cat3(d, "\\", ".git");
            if (bg_is_dir(g) || strcmp(c->a[1], "init") == 0) git_in(d, c->a + 1, na - 1, NULL);
            else CHECK(!"a git step outside a scratch repository");
            free(g);
            free(d);
            break;
        }
        case 'C':
        case 'F': {
            char **argv = util_xcalloc(na + 4, sizeof *argv);
            StrBuf out, err;
            int rc;
            char *o, *want, *delta, *want_delta;
            Tree cur;
            argv[0] = util_xstrdup("--root");
            argv[1] = util_xstrdup(root);
            argv[2] = util_xstrdup("--time");
            argv[3] = util_xstrdup(c->a[0]);
            for (size_t i = 1; i < na; i++) {
                char *r = util_replace(c->a[i], "<ROOT>", root);
                argv[3 + i] = subst(r);
                free(r);
            }
            sb_init(&out);
            sb_init(&err);
            rc = backup_git_cli((int)(na + 3), argv, &out, &err);
            o = unsubst(out.s);
            want = joined(c->out);
            if (c->kind == 'F' && rc == 1 && util_startswith(o, "error: FileNotFoundError")) {
                printf("note: test_backup_git skipped step %zu (rebuild with the real cmake): cmake is not on the PATH\n",
                       k);
            } else if (c->kind == 'F') {
                CHECK_INT_EQ(rc, c->exit);
                if (!util_startswith(o, want)) {
                    printf("step %zu (%s): the output's first line differs\n", k, c->a[1]);
                    CHECK_STR_EQ(o, want);
                }
            } else {
                CHECK_INT_EQ(rc, c->exit);
                if (strcmp(o, want) != 0) {
                    printf("step %zu (%s): the output differs\n", k, c->a[1]);
                    CHECK_STR_EQ(o, want);
                }
            }
            CHECK_STR_EQ(err.s, "");
            cur = tree_of_side();
            delta = tree_delta(&prev, &cur);
            want_delta = joined(c->delta);
            if (strcmp(delta, want_delta) != 0) {
                printf("step %zu (%s): the tree's change differs\n", k, c->a[1]);
                CHECK_STR_EQ(delta, want_delta);
            }
            tree_free(&prev);
            prev = cur;
            commands++;
            free(delta);
            free(want_delta);
            free(o);
            free(want);
            sb_free(&out);
            sb_free(&err);
            for (size_t i = 0; i < na + 3; i++) free(argv[i]);
            free(argv);
            break;
        }
        default:
            CHECK(!"unknown step kind");
        }
    }
    if (have_git) CHECK_INT_EQ(commands, BG_CASES_COMMANDS);
    tree_free(&prev);
    free(root);
}

/* ---- 2. test_05_backup_restore_and_git_helpers ---- */

static char *read_all(const char *path)
{
    wchar_t *w = bg_wide(path);
    HANDLE h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    StrBuf sb;
    char buf[4096];
    DWORD got;
    free(w);
    sb_init(&sb);
    if (h == INVALID_HANDLE_VALUE) return sb_take(&sb);
    while (ReadFile(h, buf, sizeof buf, &got, NULL) && got > 0) sb_putn(&sb, buf, got);
    CloseHandle(h);
    return sb_take(&sb);
}

static void test_05(void)
{
    char *fake = side_path("t05");
    char *target_c = side_path("t05/data/hit_dt00.c");
    char *target_bin = side_path("t05/ports/build-dist/disc/PL00_DAT.BIN");
    char orig[7 * 16 + 1], mod1[7 * 16 + 1];
    BackupGitManager m;
    BackupGitInfo info;
    BackupGitInfoList list = {0};
    BackupGitErr e = {0};
    BackupGitCharId c0 = {true, 0};
    StrList files = {0};
    for (int i = 0; i < 16; i++) {
        memcpy(orig + 7 * i, "ORIGBIN", 7);
        memcpy(mod1 + 7 * i, "MOD1BIN", 7);
    }
    orig[112] = mod1[112] = '\0';
    {
        char *d = side_path("t05/src");
        bg_mkdirs(d, &e);
        free(d);
    }
    CHECK(write_file(target_c, "/* original */", 14));
    CHECK(write_file(target_bin, orig, 112));
    backup_git_manager_init(&m, fake);
    strlist_push(&files, target_c);
    strlist_push(&files, target_bin);
    CHECK(backup_git_create_snapshot(&m, c0, "edit1", "First edit", &files, &info, &e));
    backup_git_info_free(&info);
    CHECK(write_file(target_c, "/* modified1 */", 15));
    CHECK(write_file(target_bin, mod1, 112));
    CHECK(backup_git_create_snapshot(&m, c0, "edit2", "Second edit", &files, &info, &e));
    backup_git_info_free(&info);
    CHECK(write_file(target_c, "/* modified2 */", 15));
    CHECK(backup_git_list_backups(&m, c0, &list, &e));
    CHECK_INT_EQ(list.n, 3); /* 1 original + 2 snapshots */
    for (size_t i = 0; i < list.n; i++) {
        if (strcmp(list.v[i].kind, "original") == 0) {
            StrList restored = {0};
            bool has_safety = false;
            BackupGitInfo safety;
            char *c, *b;
            memset(&safety, 0, sizeof safety);
            CHECK(backup_git_restore_backup(&m, &list.v[i], &restored, &has_safety, &safety, &e));
            if (has_safety) backup_git_info_free(&safety);
            strlist_free(&restored);
            c = read_all(target_c);
            b = read_all(target_bin);
            CHECK_STR_EQ(c, "/* original */");
            CHECK_STR_EQ(b, orig);
            free(c);
            free(b);
            break;
        }
    }
    backup_git_info_list_free(&list);
    backup_git_manager_free(&m);
    strlist_free(&files);
    backup_git_err_free(&e);

    /* the GitManager half, on a scratch repository */
    if (have_git) {
        static const char *const init[] = {"init", "-q", "-b", "master"}, *const add[] = {"add", "-A"},
                                 *const commit[] = {"commit", "-q", "-m", "base"};
        char *repo = side_path("t05_repo");
        char *a = side_path("t05_repo/data/char_00.c");
        BackupGitStatusList st = {0};
        BackupGitGroupList groups = {0};
        BackupGitErr ge = {0};
        bg_mkdirs(repo, &ge);
        CHECK(write_file(a, "x\n", 2));
        CHECK_INT_EQ(git_in(repo, init, 4, NULL), 0);
        CHECK_INT_EQ(git_in(repo, add, 2, NULL), 0);
        CHECK_INT_EQ(git_in(repo, commit, 4, NULL), 0);
        CHECK(write_file(a, "y\n", 2));
        CHECK(backup_git_is_repo(repo));
        CHECK(backup_git_get_status(repo, &st, &ge));
        backup_git_suggest_commit_groups(&st, c0, &groups);
        backup_git_group_list_free(&groups);
        backup_git_status_list_free(&st);
        backup_git_err_free(&ge);
        free(repo);
        free(a);
    }
    free(fake);
    free(target_c);
    free(target_bin);
}

/* ---- 3. the C's refusals ---- */

static void refusals(void)
{
    static const char *const init[] = {"init", "-q", "-b", "master"}, *const add[] = {"add", "-A"},
                             *const commit[] = {"commit", "-q", "-m", "base"},
                             *const status[] = {"status", "--porcelain=v1", "-uall"};
    char *outer = side_path("outer"), *inner = side_path("outer/inner"), *plain = side_path("plain2");
    char *own = side_path("own"), *outer_git = side_path("outer/.git");
    StrList one = {0};
    bool ok = true;
    char *msg = NULL, *st = NULL;
    BackupGitErr e = {0};
    char *p;

    p = side_path("outer/base.txt");
    CHECK(write_file(p, "base\n", 5));
    free(p);
    CHECK_INT_EQ(git_in(outer, init, 4, NULL), 0);
    CHECK_INT_EQ(git_in(outer, add, 2, NULL), 0);
    CHECK_INT_EQ(git_in(outer, commit, 4, NULL), 0);
    p = side_path("outer/inner/a.txt");
    CHECK(write_file(p, "inner\n", 6));
    free(p);
    strlist_push(&one, "a.txt");

    /* a folder inside a repository: refused; the outer repository gets neither the commit nor the staged file */
    CHECK(backup_git_commit_files(inner, &one, "inner commit", &ok, &msg, &e));
    CHECK(!ok);
    CHECK(msg && util_startswith(msg, "Refused to commit: "));
    {
        int n = commit_count(outer);
        if (n != 1) printf("the outer scratch repository has %d commits after the refused commit (1 expected)\n", n);
        CHECK_INT_EQ(n, 1);
    }
    git_in(outer, status, 3, &st);
    CHECK_STR_EQ(st, "?? inner/a.txt\n");
    free(st);
    free(msg);
    msg = NULL;

    /* a plain folder outside every repository: refused, git's top level is none */
    p = side_path("plain2/a.txt");
    CHECK(write_file(p, "plain\n", 6));
    free(p);
    CHECK(backup_git_commit_files(plain, &one, "plain commit", &ok, &msg, &e));
    CHECK(!ok);
    CHECK(msg && util_startswith(msg, "Refused to commit: ") && strstr(msg, "(git's top level: none).") != NULL);
    free(msg);
    msg = NULL;

    /* GIT_DIR naming the outer repository: the commit still goes to the root's own repository */
    p = side_path("own/b.txt");
    CHECK(write_file(p, "own\n", 4));
    free(p);
    p = side_path("own/base.txt");
    CHECK(write_file(p, "base\n", 5));
    free(p);
    {
        static const char *const add_base[] = {"add", "base.txt"};
        CHECK_INT_EQ(git_in(own, init, 4, NULL), 0);
        CHECK_INT_EQ(git_in(own, add_base, 2, NULL), 0);
        CHECK_INT_EQ(git_in(own, commit, 4, NULL), 0);
    }
    {
        SavedVar sv = save_var("GIT_DIR");
        StrList b = {0};
        strlist_push(&b, "b.txt");
        set_var("GIT_DIR", outer_git);
        CHECK(backup_git_commit_files(own, &b, "own commit", &ok, &msg, &e));
        restore_var(&sv);
        CHECK(ok);
        CHECK_INT_EQ(commit_count(own), 2);
        CHECK_INT_EQ(commit_count(outer), 1);
        strlist_free(&b);
        free(msg);
        msg = NULL;
    }
    backup_git_err_free(&e);
    strlist_free(&one);
    free(outer);
    free(inner);
    free(plain);
    free(own);
    free(outer_git);
}

/* The versioned editor API is deliberately stricter than the generic CLI. */
#define VGIT(repo, out, ...) git_in(repo, (const char *const[]){__VA_ARGS__}, \
                                   sizeof((const char *const[]){__VA_ARGS__}) / sizeof(const char *), out)
static void versioned_commits(void)
{
    char *repo = side_path("versioned"), *vpath = side_path("versioned/VERSION");
    char *a = side_path("versioned/a.txt"), *b = side_path("versioned/b.txt"), *fresh = side_path("versioned/new.txt");
    char *pre = side_path("versioned/.git/hooks/pre-commit"), *post = side_path("versioned/.git/hooks/post-commit");
    const char original[] = "v0.1.2.3.4\r\n";
    StrList paths = {0};
    BackupGitErr e = {0};
    bool ok = false;
    char *msg = NULL, *out = NULL, *staged = NULL;
    CHECK(write_file(vpath, original, sizeof original - 1));
    CHECK(write_file(a, "old a\n", 6));
    CHECK(write_file(b, "old b\n", 6));
    CHECK_INT_EQ(VGIT(repo, NULL, "init", "-q", "-b", "master"), 0);
    CHECK_INT_EQ(VGIT(repo, NULL, "config", "core.autocrlf", "false"), 0);
    CHECK_INT_EQ(VGIT(repo, NULL, "config", "core.hooksPath", ".git/hooks"), 0);
    CHECK_INT_EQ(VGIT(repo, NULL, "config", "commit.gpgsign", "false"), 0);
    CHECK_INT_EQ(VGIT(repo, NULL, "add", "-A"), 0);
    CHECK_INT_EQ(VGIT(repo, NULL, "commit", "-q", "-m", "base"), 0);
    CHECK(write_file(a, "new a\n", 6));
    CHECK(write_file(b, "new b\n", 6));
    CHECK_INT_EQ(VGIT(repo, NULL, "add", "b.txt"), 0);
    CHECK_INT_EQ(VGIT(repo, &staged, "show", ":b.txt"), 0);
    strlist_push(&paths, "a.txt");

    CHECK(backup_git_commit_files(repo, &paths, "bypass", &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "explicit version bump"));
    free(msg); msg = NULL;
    CHECK(backup_git_commit_versioned(repo, &paths, "bad kind", -1, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "bump kind"));
    free(msg); msg = NULL;
    CHECK_INT_EQ(commit_count(repo), 1);

    CHECK(write_file(vpath, "v0.1.2.3.5\n", 11));
    CHECK(backup_git_commit_versioned(repo, &paths, "dirty VERSION", MOD_VERSION_MINOR, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "VERSION"));
    free(msg); msg = NULL;
    size_t n = 0;
    unsigned char *bytes = util_read_bytes(vpath, &n);
    CHECK(bytes && n == 11 && !memcmp(bytes, "v0.1.2.3.5\n", 11));
    free(bytes);
    CHECK_INT_EQ(VGIT(repo, NULL, "add", "VERSION"), 0);
    CHECK(backup_git_commit_versioned(repo, &paths, "staged VERSION", MOD_VERSION_MINOR, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "VERSION"));
    free(msg); msg = NULL;
    CHECK_INT_EQ(VGIT(repo, NULL, "checkout", "HEAD", "--", "VERSION"), 0);

    CHECK_INT_EQ(VGIT(repo, NULL, "tag", "v0.1.2.4.0"), 0);
    CHECK(backup_git_commit_versioned(repo, &paths, "collision", MOD_VERSION_MINOR, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "already exists"));
    free(msg); msg = NULL;
    CHECK_INT_EQ(commit_count(repo), 1);
    CHECK_INT_EQ(VGIT(repo, &out, "diff", "--cached", "--name-only"), 0);
    CHECK_STR_EQ(out, "b.txt\n");
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, NULL, "tag", "-d", "v0.1.2.4.0"), 0);

    const char reject[] = "#!/bin/sh\necho stage9-precommit-refusal >&2\nexit 1\n";
    CHECK(write_file(pre, reject, sizeof reject - 1));
    CHECK(backup_git_commit_versioned(repo, &paths, "hook refusal", MOD_VERSION_MINOR, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "stage9-precommit-refusal"));
    if (msg && strstr(msg, "restoration incomplete")) printf("versioned commit: %s\n", msg);
    CHECK(msg && !strstr(msg, "restoration incomplete"));
    free(msg); msg = NULL;
    CHECK_INT_EQ(commit_count(repo), 1);
    bytes = util_read_bytes(vpath, &n);
    CHECK(bytes && n == sizeof original - 1 && !memcmp(bytes, original, n));
    free(bytes);
    CHECK_INT_EQ(VGIT(repo, &out, "diff", "--cached", "--name-only", "--", "VERSION"), 0);
    CHECK_STR_EQ(out, "");
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "show", ":b.txt"), 0);
    CHECK_STR_EQ(out, staged);
    free(out); out = NULL;
    wchar_t *w = bg_wide(pre);
    CHECK(DeleteFileW(w));
    free(w);

    CHECK(write_file(fresh, "new file\n", 9));
    strlist_push(&paths, "new.txt");
    CHECK(backup_git_commit_versioned(repo, &paths, "minor change", MOD_VERSION_MINOR, &ok, &msg, &e));
    if (!ok) printf("versioned commit unexpectedly refused: %s\n", msg ? msg : "(null)");
    CHECK(ok);
    free(msg); msg = NULL;
    CHECK_INT_EQ(commit_count(repo), 2);
    CHECK_INT_EQ(VGIT(repo, &out, "log", "-1", "--format=%s"), 0);
    CHECK_STR_EQ(out, "v0.1.2.4.0 minor change\n");
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "show", "--format=", "--name-only", "HEAD"), 0);
    CHECK_STR_EQ(out, "VERSION\na.txt\nnew.txt\n");
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "diff", "--cached", "--name-only"), 0);
    CHECK_STR_EQ(out, "b.txt\n");
    free(out); out = NULL;
    char *head = NULL;
    CHECK_INT_EQ(VGIT(repo, &head, "rev-parse", "HEAD"), 0);
    CHECK_INT_EQ(VGIT(repo, &out, "rev-parse", "refs/tags/v0.1.2.4.0"), 0);
    CHECK_STR_EQ(out, head);
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "show", ":b.txt"), 0);
    CHECK_STR_EQ(out, staged);
    free(out); out = NULL;

    /* Selected files already match HEAD; the version bump alone must not produce a commit. */
    StrList clean = {0};
    strlist_push(&clean, "new.txt");
    CHECK(backup_git_commit_versioned(repo, &clean, "no changes", MOD_VERSION_FIX, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "no changes to commit"));
    free(msg); msg = NULL;
    strlist_free(&clean);
    CHECK_INT_EQ(commit_count(repo), 2);
    CHECK_INT_EQ(VGIT(repo, &out, "show", "HEAD:VERSION"), 0);
    CHECK_STR_EQ(out, "v0.1.2.4.0\n");
    free(out); out = NULL;

    /* A post-commit hook takes the next tag after our preflight. The commit and
     * bumped VERSION must survive, and the competing tag must never be moved. */
    const char race[] = "#!/bin/sh\ngit tag v0.1.2.4.1 HEAD^\n";
    CHECK(write_file(post, race, sizeof race - 1));
    CHECK(write_file(a, "another\n", 8));
    strlist_free(&paths);
    strlist_push(&paths, "a.txt");
    CHECK(backup_git_commit_versioned(repo, &paths, "tag race", MOD_VERSION_FIX, &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "succeeded, but tag"));
    free(msg); msg = NULL;
    CHECK_INT_EQ(commit_count(repo), 3);
    CHECK_INT_EQ(VGIT(repo, &out, "rev-parse", "refs/tags/v0.1.2.4.1"), 0);
    CHECK_STR_EQ(out, head);
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "show", "HEAD:VERSION"), 0);
    CHECK_STR_EQ(out, "v0.1.2.4.1\n");
    free(out); out = NULL;
    CHECK_INT_EQ(VGIT(repo, &out, "show", ":b.txt"), 0);
    CHECK_STR_EQ(out, staged);
    free(out); out = NULL;
    w = bg_wide(vpath);
    CHECK(DeleteFileW(w));
    free(w);
    CHECK_INT_EQ(VGIT(repo, NULL, "add", "-u", "--", "VERSION"), 0);
    CHECK(backup_git_commit_files(repo, &paths, "bypass deleted VERSION", &ok, &msg, &e));
    CHECK(!ok && msg && strstr(msg, "explicit version bump"));
    CHECK_INT_EQ(commit_count(repo), 3);

    free(msg); free(head); free(staged);
    backup_git_err_free(&e);
    strlist_free(&paths);
    free(pre); free(post); free(repo); free(vpath); free(a); free(b); free(fresh);
}
#undef VGIT

/* ---- 3. a character's backup holds the four game source files of the rule tables (bead iaug.61) ----
 * backup_git_default_char_files lists the character's files that exist: PLxx_DAT.BIN, its data files, src/s_plXX.c, then
 * the files of src_regions.h in Save's order (pl_act, pl_bounce, pl_com, pl_pds). The two added to the Python's list are
 * the cancel rules, reverse beat, chains, From rules (pl_com.c) and PDS (pl_pds.c): a snapshot without a list of files
 * and the original baseline keep them, and a restore puts them back. */
static void test_a_character_backup_holds_the_rule_table_sources(void)
{
    static const char *const rel[] = {"ports/build-dist/disc/PL00_DAT.BIN", "data/char_00.c", "data/frame_box00.c",
                                      "data/hit_00.c",                       "data/hit_dt00.c", "src/s_pl00.c",
                                      "src/pl_act.c",                        "src/pl_bounce.c", "src/pl_com.c",
                                      "src/pl_pds.c"};
    const size_t n_rel = sizeof rel / sizeof *rel;
    char *root = side_path("t_f61");
    BackupGitManager m;
    BackupGitErr e = {0};
    BackupGitCharId c0 = {true, 0};
    StrList list;
    for (size_t i = 0; i < n_rel; i++) {
        char *under = cat3("t_f61/", rel[i], "");
        char *full = side_path(under);
        char text[96];
        snprintf(text, sizeof text, "/* %s v1 */\n", rel[i]);
        CHECK(write_file(full, text, strlen(text)));
        free(under);
        free(full);
    }
    backup_git_manager_init(&m, root);

    /* all ten exist: all ten are listed, in that order, under the root */
    list = backup_git_default_char_files(&m, 0);
    CHECK_INT_EQ(list.n, n_rel);
    for (size_t i = 0; i < list.n && i < n_rel; i++) {
        char *want = cat3(m.repo_root, "\\", "");
        char *rel_back = util_replace(rel[i], "/", "\\");
        char *full = cat3(want, rel_back, "");
        CHECK_STR_EQ(list.v[i], full);
        free(want);
        free(rel_back);
        free(full);
    }
    strlist_free(&list);

    /* a snapshot without a list of files holds all ten, and a restore puts pl_com.c and pl_pds.c back */
    {
        BackupGitInfo info;
        BackupGitInfoList all = {0};
        StrList restored = {0};
        bool has_safety = false;
        BackupGitInfo safety;
        char *com = cat3(root, "\\src\\", "pl_com.c"), *pds = cat3(root, "\\src\\", "pl_pds.c");
        char *t;
        memset(&safety, 0, sizeof safety);
        CHECK(backup_git_create_snapshot(&m, c0, "f61", "rule table sources", NULL, &info, &e));
        CHECK_INT_EQ(pyjson_arr_len(info.files), n_rel);
        for (size_t i = 0; i < pyjson_arr_len(info.files) && i < n_rel; i++)
            CHECK_STR_EQ(pyjson_get_str(pyjson_arr_get(info.files, i)), rel[i]);
        CHECK(write_file(com, "/* changed com */\n", 18));
        CHECK(write_file(pds, "/* changed pds */\n", 18));
        CHECK(backup_git_restore_backup(&m, &info, &restored, &has_safety, &safety, &e));
        if (has_safety) backup_git_info_free(&safety);
        CHECK_INT_EQ(restored.n, n_rel);
        t = read_all(com);
        CHECK_STR_EQ(t, "/* src/pl_com.c v1 */\n");
        free(t);
        t = read_all(pds);
        CHECK_STR_EQ(t, "/* src/pl_pds.c v1 */\n");
        free(t);
        /* the original baseline, made by the same call, holds them too */
        CHECK(backup_git_list_backups(&m, c0, &all, &e));
        CHECK(all.n >= 1 && strcmp(all.v[0].kind, "original") == 0);
        if (all.n >= 1) CHECK_INT_EQ(pyjson_arr_len(all.v[0].files), n_rel);
        backup_git_info_list_free(&all);
        strlist_free(&restored);
        backup_git_info_free(&info);
        free(com);
        free(pds);
    }

    /* a file that does not exist is left out, the others keep their order: without pl_com.c and pl_pds.c the list is the
       eight files it held before */
    {
        wchar_t *w;
        char *com = cat3(root, "\\src\\", "pl_com.c"), *pds = cat3(root, "\\src\\", "pl_pds.c");
        w = bg_wide(com);
        CHECK(DeleteFileW(w));
        free(w);
        w = bg_wide(pds);
        CHECK(DeleteFileW(w));
        free(w);
        list = backup_git_default_char_files(&m, 0);
        CHECK_INT_EQ(list.n, n_rel - 2);
        if (list.n == n_rel - 2) {
            char *tail = util_replace(rel[n_rel - 3], "/", "\\");
            CHECK(util_endswith(list.v[list.n - 1], tail));
            free(tail);
        }
        strlist_free(&list);
        free(com);
        free(pds);
    }
    backup_git_manager_free(&m);
    backup_git_err_free(&e);
    free(root);
}

void suite_backup_git(void)
{
    wchar_t tmpw[MAX_PATH + 2];
    char *tmp, *tmp_res, *guard, *guard_res, *name;
    SavedVar saved[16];
    size_t nsaved = 0;
    wchar_t old_cwd[MAX_PATH * 2];
    DWORD cwd_n;
    char buf[64];

    if (!GetTempPathW(MAX_PATH + 1, tmpw)) {
        printf("note: test_backup_git skipped: no temp directory\n");
        return;
    }
    tmp = bg_narrow(tmpw, wcslen(tmpw));
    tmp_res = bg_resolve(tmp);
    snprintf(buf, sizeof buf, "tools_c_bg_%lu", (unsigned long)GetCurrentProcessId());
    side = cat3(tmp_res, "\\", buf);
    /* the side must not be inside the checkouts (WT/../..: the folder that holds the main checkout and wt/) */
    name = cat3(test_root(), "/../..", "");
    guard = bg_resolve(name);
    guard_res = cat3(guard, "\\", "");
    {
        char *ls = bg_lower(side), *lg = bg_lower(guard_res);
        if (util_startswith(ls, lg)) {
            printf("note: test_backup_git skipped: the temp directory %s is inside %s\n", side, guard);
            free(ls);
            free(lg);
            goto out;
        }
        free(ls);
        free(lg);
    }
    rm_tree(side);
    {
        BackupGitErr e = {0};
        CHECK(bg_mkdirs(side, &e));
        backup_git_err_free(&e);
    }

    /* git: on the PATH, and the side outside every repository */
    {
        static const char *const v[] = {"git", "--version"};
        ProcResult r;
        have_git = proc_run(v, 2, NULL, &r, NULL, NULL);
        if (have_git) proc_result_free(&r);
        if (!have_git) printf("note: test_backup_git skipped its git steps: git is not on the PATH\n");
        else if (backup_git_is_repo(side)) {
            have_git = false;
            printf("note: test_backup_git skipped its git steps: the temp directory is inside a git repository\n");
        }
    }

    /* the environment of the comparison's git calls, and the side as the current directory */
    for (size_t i = 0; bg_git_env[i]; i += 2) {
        char *v = subst(bg_git_env[i + 1]);
        saved[nsaved++] = save_var(bg_git_env[i]);
        set_var(bg_git_env[i], v);
        free(v);
    }
    cwd_n = GetCurrentDirectoryW(sizeof old_cwd / sizeof old_cwd[0], old_cwd);
    {
        wchar_t *w = bg_wide(side);
        SetCurrentDirectoryW(w);
        free(w);
    }

    run_steps();
    test_05();
    test_a_character_backup_holds_the_rule_table_sources();
    if (have_git) {
        refusals();
        versioned_commits();
    }

    if (cwd_n) SetCurrentDirectoryW(old_cwd);
    while (nsaved) restore_var(&saved[--nsaved]);
    rm_tree(side);
out:
    free(name);
    free(guard);
    free(guard_res);
    free(tmp);
    free(tmp_res);
    free(side);
    side = NULL;
}
