/* Tests of mod_version.c. The table is mod_version_cases.inc, which handoff/py/version_cases_inc.py writes from the output
 * of the real tools/version.py (deleted after bd9d7e3): the version shown, the four bumps, malformed VERSION files and `tag` in a git repository.
 * The other checks are written here: repr, the kinds, the overflows, a file that is not ASCII or is missing, the refusals of
 * `tag` (a root without .git, a .git that git does not accept, GIT_DIR pointing elsewhere), `tag` in a worktree and on
 * roots whose paths hold spaces, & ^ % and a trailing backslash, the walk of mod_version_parent and the search for the
 * root.
 *
 * Every scratch root, with or without git, is a new directory under the system's temporary directory (GetTempPathA), which
 * is outside every checkout. Every git call passes -C with a root that has its own .git, and runs without the variables
 * that point git at another repository (clear_git_env). No test reads handoff/. */
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "mod_version.h"
#include "proc.h"
#include "test.h"
#include "util.h"

typedef struct {
    const char *name;
    const char *before;
    size_t nbefore;
    const char *git;    /* "-" none, "init", or commit subjects (bytes, UTF-8) joined by ';' */
    const char *pretag; /* "-" or a tag put on the first commit */
    const char *args;   /* "", "bump KIND" or "tag" */
    int exit;
    const char *out; /* the version printed */
    const char *err; /* the message after the program's name */
    const char *after;
    size_t nafter;
    const char *tags;
} VersionCase;

#include "mod_version_cases.inc"

static int scratch_count = 0;

/* The variables that point git at another repository than the one -C names. The tests' own git calls run without them,
 * as the library's do: they are removed from this process's environment (the C runtime's copy and the system's). */
static void clear_git_env(void)
{
    static const char *const VARS[] = {"GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR", "GIT_INDEX_FILE",
                                       "GIT_OBJECT_DIRECTORY"};
    for (size_t i = 0; i < sizeof VARS / sizeof VARS[0]; i++) {
        char buf[64];
        snprintf(buf, sizeof buf, "%s=", VARS[i]);
        _putenv(buf);
        SetEnvironmentVariableA(VARS[i], NULL);
    }
}

/* A new empty directory under the system's temporary directory, malloc'ed. Its name is "gauge_mvt_<pid>_<n>", or with
 * special set "feeler mvt a&b^c 50% d_<pid>_<n>", whose space, &, ^ and % need quoting on a command line (inside double
 * quotes cmd.exe takes each of them as it is, so the tests' own git calls through cmd.exe still work). */
static char *scratch_dir(bool special)
{
    char tmp[MAX_PATH + 1];
    DWORD n = GetTempPathA((DWORD)sizeof tmp, tmp);
    StrBuf sb;
    char *root;
    if (n == 0 || n >= sizeof tmp) util_die("GetTempPathA failed");
    for (const char *p = tmp; *p; p++) {
        if (strchr("\"%&|<>^!", *p)) util_die("unexpected character in the temporary directory %s", tmp);
    }
    sb_init(&sb);
    sb_printf(&sb, "%s%s_%lu_%d", tmp, special ? "feeler mvt a&b^c 50% d" : "gauge_mvt", (unsigned long)GetCurrentProcessId(),
              scratch_count++);
    root = sb_take(&sb);
    if (_mkdir(root) != 0) util_die("cannot create %s", root);
    return root;
}

static char *scratch_root(void)
{
    return scratch_dir(false);
}

static char *tmpl_git_root;

static void rm_tree_inner(const char *path)
{
    DWORD attr = GetFileAttributesA(path);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(path)) DeleteFileA(path);
        return;
    }
    if (attr & FILE_ATTRIBUTE_READONLY) SetFileAttributesA(path, attr & ~(DWORD)FILE_ATTRIBUTE_READONLY);
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        DeleteFileA(path);
        return;
    }
    StrBuf pat;
    WIN32_FIND_DATAA fd;
    HANDLE h;
    sb_init(&pat);
    sb_printf(&pat, "%s\\*", path);
    h = FindFirstFileA(pat.s, &fd);
    sb_free(&pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            StrBuf child;
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            sb_init(&child);
            sb_printf(&child, "%s\\%s", path, fd.cFileName);
            rm_tree_inner(child.s);
            sb_free(&child);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(path);
}

static void remove_root(const char *root)
{
    char tmp[MAX_PATH + 1];
    DWORD n = GetTempPathA((DWORD)sizeof tmp, tmp);
    if (!n || n >= sizeof tmp || _strnicmp(root, tmp, n) != 0) {
        util_die("refusing remove_root outside temp dir: %s", root);
    }
    rm_tree_inner(root);
    if (util_file_exists(root)) printf("note: could not remove %s\n", root);
}

static void copy_tree_win32(const char *from, const char *to)
{
    StrBuf pat;
    WIN32_FIND_DATAA fd;
    HANDLE h;
    sb_init(&pat);
    sb_printf(&pat, "%s\\*", from);
    h = FindFirstFileA(pat.s, &fd);
    sb_free(&pat);
    if (h == INVALID_HANDLE_VALUE) util_die("cannot list %s", from);
    if (!util_mkdirs(to)) util_die("cannot mkdir %s", to);
    do {
        StrBuf src, dst;
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        sb_init(&src);
        sb_init(&dst);
        sb_printf(&src, "%s\\%s", from, fd.cFileName);
        sb_printf(&dst, "%s\\%s", to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copy_tree_win32(src.s, dst.s);
        } else {
            if (!CopyFileA(src.s, dst.s, FALSE)) util_die("cannot copy %s to %s", src.s, dst.s);
        }
        sb_free(&src);
        sb_free(&dst);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* git -C root args... directly via proc_run (no cmd.exe), only on a root with its own .git. */
static int git_run_argv(const char *root, const char *const *args, size_t nargs, char **out)
{
    char *gitdir = util_path_join(root, ".git");
    char *root_u8;
    const char *argv[32] = {"git", "-C"};
    size_t argc = 3;
    ProcOptions opt = {0};
    ProcResult res;
    int rc;
    if (!util_file_exists(gitdir)) util_die("refusing git on %s, which has no .git", root);
    free(gitdir);
    clear_git_env();
    root_u8 = proc_utf8_from_ansi(root);
    argv[2] = root_u8;
    for (size_t i = 0; i < nargs && argc < sizeof argv / sizeof argv[0]; i++) argv[argc++] = args[i];
    opt.timeout_ms = 60000;
    if (!proc_run(argv, argc, &opt, &res, NULL, NULL)) {
        free(root_u8);
        util_die("cannot run git in %s", root);
    }
    free(root_u8);
    rc = res.timed_out ? -1 : res.code;
    if (out) {
        char *txt = proc_text(res.out, res.out_len, NULL);
        *out = util_py_strip(txt ? txt : "");
        free(txt);
    }
    proc_result_free(&res);
    return rc;
}

#define GIT_ARGV(root, out, ...)                                                         \
    git_run_argv((root), (const char *const[]){__VA_ARGS__},                             \
                 sizeof((const char *const[]){__VA_ARGS__}) / sizeof(const char *const), \
                 (out))

/* The tags line of the reference: "(no git)", "" or "name=HEAD|first|other ..." in sorted order. */
static char *tags_line(const char *root)
{
    char *gitdir = util_path_join(root, ".git");
    StrBuf sb;
    char *refs, *head, *first;
    bool has = util_file_exists(gitdir);
    free(gitdir);
    if (!has) return util_xstrdup("(no git)");
    GIT_ARGV(root, &refs, "for-each-ref", "--sort=refname",
             "--format=%(refname:short)\t%(if)%(*objectname)%(then)%(*objectname)%(else)%(objectname)%(end)",
             "refs/tags");
    sb_init(&sb);
    sb_puts(&sb, "");
    if (*refs) {
        StrList lines = util_py_split(refs, "\n");
        GIT_ARGV(root, &head, "rev-parse", "HEAD");
        GIT_ARGV(root, &first, "rev-list", "--max-parents=0", "HEAD");
        for (size_t i = 0; i < lines.n; i++) {
            char *tab = strchr(lines.v[i], '\t');
            const char *c;
            if (!tab) continue;
            *tab = '\0';
            c = tab + 1;
            sb_printf(&sb, "%s%s=%s", i ? " " : "", lines.v[i],
                      strcmp(c, head) == 0 ? "HEAD" : strcmp(c, first) == 0 ? "first" : "other");
        }
        strlist_free(&lines);
        free(head);
        free(first);
    }
    free(refs);
    return sb_take(&sb);
}

static void git_init(const char *root)
{
    char *dst_git;
    if (!tmpl_git_root) {
        char *t = scratch_root();
        char *t_u8 = proc_utf8_from_ansi(t);
        const char *argv[] = {"git", "init", "-q", t_u8};
        ProcOptions opt = {0};
        ProcResult res;
        clear_git_env();
        opt.timeout_ms = 60000;
        if (!proc_run(argv, 4, &opt, &res, NULL, NULL) || res.timed_out || res.code != 0) {
            if (tmpl_git_root) free(tmpl_git_root);
            free(t_u8);
            util_die("git init failed in template %s", t);
        }
        proc_result_free(&res);
        free(t_u8);
        tmpl_git_root = t;
    }
    {
        char *src_git = util_path_join(tmpl_git_root, ".git");
        dst_git = util_path_join(root, ".git");
        copy_tree_win32(src_git, dst_git);
        free(src_git);
        free(dst_git);
    }
}

/* An empty commit in root whose message is the bytes of subject, given to git in a file (-F), so a subject that is not
 * ASCII reaches git as it is. The file is next to root, outside the repository. */
static void git_commit(const char *root, const char *subject)
{
    char *msg = util_xstrdup(root);
    char *msg_u8;
    msg = util_xrealloc(msg, strlen(root) + 5);
    strcat(msg, ".msg");
    if (!util_write_bytes(msg, subject, strlen(subject))) util_die("cannot write %s", msg);
    msg_u8 = proc_utf8_from_ansi(msg);
    if (GIT_ARGV(root, NULL, "-c", "user.name=t", "-c", "user.email=t@example.invalid", "commit", "-q",
                 "--allow-empty", "-F", msg_u8) != 0) {
        util_die("git commit failed in %s", root);
    }
    free(msg_u8);
    remove(msg);
    free(msg);
}

static void setup_git(const char *root, const VersionCase *c)
{
    if (strcmp(c->git, "-") == 0) return;
    git_init(root);
    if (strcmp(c->git, "init") != 0) {
        StrList subjects = util_py_split(c->git, ";");
        for (size_t i = 0; i < subjects.n; i++) git_commit(root, subjects.v[i]);
        strlist_free(&subjects);
    }
    if (strcmp(c->pretag, "-") != 0) {
        char *first = NULL;
        GIT_ARGV(root, &first, "rev-list", "--max-parents=0", "HEAD");
        if (GIT_ARGV(root, NULL, "tag", c->pretag, first) != 0) util_die("git tag failed in %s", root);
        free(first);
    }
}

static void write_version(const char *root, const char *text)
{
    char *p = util_path_join(root, "VERSION");
    if (!util_write_bytes(p, text, strlen(text))) util_die("cannot write %s", p);
    free(p);
}

static void run_case(const VersionCase *c)
{
    char *root = scratch_root();
    char *path = util_path_join(root, "VERSION");
    char *err = NULL, *out = NULL;
    bool ok = false;
    unsigned char *after;
    size_t nafter = 0;

    if (!util_write_bytes(path, c->before, c->nbefore)) util_die("cannot write %s", path);
    setup_git(root, c);
    if (c->args[0] == '\0') {
        ModVersion v;
        ok = mod_version_read(root, &v, &err);
        if (ok) out = mod_version_show(&v);
    } else if (strncmp(c->args, "bump ", 5) == 0) {
        ModVersion v;
        int kind = mod_version_kind(c->args + 5);
        CHECK(kind >= 0);
        ok = mod_version_bump(root, kind, &v, &err);
        if (ok) out = mod_version_show(&v);
    } else if (strcmp(c->args, "tag") == 0) {
        ok = mod_version_tag(root, &out, &err);
    } else {
        util_die("case %s: unknown arguments %s", c->name, c->args);
    }
    if (ok != (c->exit == 0)) printf("case %s: ok %d, exit %d\n", c->name, (int)ok, c->exit);
    CHECK_INT_EQ(ok ? 0 : 1, c->exit);
    CHECK_STR_EQ(out ? out : "", c->out);
    CHECK_STR_EQ(err ? err : "", c->err);
    after = util_read_bytes(path, &nafter);
    CHECK(after != NULL);
    CHECK_INT_EQ(nafter, c->nafter);
    if (after && nafter == c->nafter) CHECK_MEM_EQ(after, c->after, nafter);
    {
        char *tags = tags_line(root);
        CHECK_STR_EQ(tags, c->tags);
        free(tags);
    }
    free(after);
    free(out);
    free(err);
    free(path);
    remove_root(root);
    free(root);
}

static void check_repr(const char *s, size_t len, const char *want)
{
    char *r = mod_version_repr(s, len);
    CHECK_STR_EQ(r, want);
    free(r);
}

static void check_parse_fails(const char *data, size_t len, const char *want_prefix)
{
    ModVersion v;
    char *err = NULL;
    CHECK(!mod_version_parse(data, len, &v, &err));
    CHECK(err != NULL && util_startswith(err, want_prefix));
    free(err);
}

static void check_tags(const char *root, const char *want)
{
    char *tags = tags_line(root);
    CHECK_STR_EQ(tags, want);
    free(tags);
}

/* A failing parse leaves *v as it was. */
static void test_parse_keeps(void)
{
    ModVersion v = {{7, 8, 9, 10}};
    char *err = NULL;
    CHECK(!mod_version_parse("v0.1.2.3.x", 10, &v, &err));
    CHECK(err != NULL && util_startswith(err, "VERSION holds 'v0.1.2.3.x', not "));
    free(err);
    err = NULL;
    CHECK(!mod_version_parse("v0.1.2.3.99999999999999999999", 29, &v, &err));
    CHECK(err != NULL && util_startswith(err, "VERSION holds a number above "));
    free(err);
    CHECK(v.n[0] == 7 && v.n[1] == 8 && v.n[2] == 9 && v.n[3] == 10);
    /* The form is checked before any number is converted (the Python's order). */
    check_parse_fails("v0.99999999999999999999abc", 26, "VERSION holds 'v0.99999999999999999999abc', not ");
    check_parse_fails("v0.99999999999999999999.0.0", 27, "VERSION holds 'v0.99999999999999999999.0.0', not ");
}

/* The walk on the text alone: a UNC path stops at its share and never goes on to "\\server" or "\". */
static void check_walk(const char *start, const char *const *want, size_t nwant)
{
    char buf[256];
    size_t i = 0;
    snprintf(buf, sizeof buf, "%s", start);
    while (mod_version_parent(buf)) {
        CHECK(i < nwant);
        if (i < nwant) CHECK_STR_EQ(buf, want[i]);
        i++;
        if (i > nwant) break;
    }
    CHECK_INT_EQ(i, nwant);
}

static void test_parent(void)
{
    static const char *const UNC[] = {"\\\\server\\share"};
    static const char *const UNC_DEEP[] = {"\\\\server\\share\\a", "\\\\server\\share"};
    static const char *const DRIVE[] = {"C:\\a", "C:\\"};
    static const char *const SLASHES[] = {"C:/a", "C:/"};
    static const char *const DOUBLED[] = {"C:\\a", "C:\\"};
    static const char *const ROOTED[] = {"\\"};
    static const char *const LONGP[] = {"\\\\?\\C:"};
    char buf[32];
    check_walk("\\\\server\\share\\sub", UNC, 1);
    check_walk("\\\\server\\share\\sub\\", UNC, 1);
    check_walk("\\\\server\\share\\a\\b", UNC_DEEP, 2);
    check_walk("\\\\server\\share", NULL, 0);
    check_walk("\\\\server\\share\\", NULL, 0);
    check_walk("\\\\server", NULL, 0);
    check_walk("C:\\a\\b", DRIVE, 2);
    check_walk("C:\\a\\b\\\\", DRIVE, 2);
    check_walk("C:/a/b", SLASHES, 2);
    check_walk("C:\\a\\\\b", DOUBLED, 2);
    check_walk("C:\\", NULL, 0);
    check_walk("\\a", ROOTED, 1);
    check_walk("\\\\?\\C:\\x", LONGP, 1);
    snprintf(buf, sizeof buf, "%s", "\\\\server\\share\\\\");
    CHECK(!mod_version_parent(buf));
    CHECK_STR_EQ(buf, "\\\\server\\share");
}

/* An outer scratch repository with a commit whose subject starts with the version, and an inner directory with VERSION
 * and an empty .git directory: git does not accept that .git and would walk up to the outer repository, so `tag` on the
 * inner one must refuse, and the outer one must have no tag. */
static void test_empty_dot_git(void)
{
    char *outer = scratch_root();
    char *inner = util_path_join(outer, "inner");
    char *gitdir = util_path_join(inner, ".git");
    char *tagged = NULL, *err = NULL;
    git_init(outer);
    git_commit(outer, "v0.1.2.3.4 outer");
    CHECK(util_mkdirs(gitdir));
    write_version(inner, "v0.1.2.3.4\n");
    CHECK(!mod_version_tag(inner, &tagged, &err));
    CHECK(tagged == NULL);
    CHECK(err != NULL && strstr(err, "has its top level at ") != NULL);
    if (err) printf("note: the refusal reads: %s\n", err);
    check_tags(outer, "");
    free(tagged);
    free(err);
    free(gitdir);
    free(inner);
    remove_root(outer);
    free(outer);
}

/* GIT_DIR pointing at an outer scratch repository: `tag` on an inner scratch repository tags the inner one only. */
static void test_git_dir_env(void)
{
    char *outer = scratch_root();
    char *inner = scratch_root();
    char *outer_git = util_path_join(outer, ".git");
    char *tagged = NULL, *err = NULL;
    bool ok;
    git_init(outer);
    git_commit(outer, "v0.1.2.3.4 outer");
    git_init(inner);
    git_commit(inner, "v0.1.2.3.4 inner");
    write_version(inner, "v0.1.2.3.4\n");
    SetEnvironmentVariableA("GIT_DIR", outer_git);
    ok =mod_version_tag(inner, &tagged, &err);
    clear_git_env();
    CHECK(ok);
    if (!ok) printf("note: tag under GIT_DIR failed: %s\n", err ? err : "");
    CHECK_STR_EQ(tagged ? tagged : "", "v0.1.2.3.4");
    check_tags(inner, "v0.1.2.3.4=HEAD");
    check_tags(outer, "");
    free(tagged);
    free(err);
    free(outer_git);
    remove_root(inner);
    remove_root(outer);
    free(inner);
    free(outer);
}

/* A worktree, whose .git is a file, as in this repo's worktrees: git reports the worktree as its top level, so `tag` runs
 * and the tag lands in the shared repository. */
static void test_worktree(void)
{
    char *main_root = scratch_root();
    char *wt = scratch_root();
    char *wt_u8 = proc_utf8_from_ansi(wt);
    char *tagged = NULL, *err = NULL;
    bool ok;
    git_init(main_root);
    git_commit(main_root, "v0.1.2.3.4 t");
    CHECK(GIT_ARGV(main_root, NULL, "worktree", "add", "-q", "--detach", wt_u8) == 0);
    free(wt_u8);
    write_version(wt, "v0.1.2.3.4\n");
    ok = mod_version_tag(wt, &tagged, &err);
    CHECK(ok);
    if (!ok) printf("note: tag in a worktree failed: %s\n", err ? err : "");
    check_tags(main_root, "v0.1.2.3.4=HEAD");
    free(tagged);
    free(err);
    remove_root(wt);
    remove_root(main_root);
    free(wt);
    free(main_root);
}

/* `tag` on roots whose paths hold a space, &, ^ and % (so quote_arg's quoting is needed), once as it is and once with a
 * trailing backslash (a run of backslashes before the closing quote). */
static void test_special_roots(void)
{
    for (int trailing = 0; trailing < 2; trailing++) {
        char *root = scratch_dir(true);
        char *arg = util_xstrdup(root);
        char *tagged = NULL, *err = NULL;
        bool ok;
        if (trailing) {
            arg = util_xrealloc(arg, strlen(root) + 2);
            strcat(arg, "\\");
        }
        git_init(root);
        git_commit(root, "v0.1.2.3.4 t");
        write_version(root, "v0.1.2.3.4\n");
        ok = mod_version_tag(arg, &tagged, &err);
        CHECK(ok);
        if (!ok) printf("note: tag on %s failed: %s\n", arg, err ? err : "");
        CHECK_STR_EQ(tagged ? tagged : "", "v0.1.2.3.4");
        check_tags(root, "v0.1.2.3.4=HEAD");
        free(tagged);
        free(err);
        tagged = NULL;
        err = NULL;
        /* A second tag on the same root: git's own error comes back through the pipes. */
        CHECK(!mod_version_tag(arg, &tagged, &err));
        CHECK_STR_EQ(err ? err : "", "could not tag v0.1.2.3.4: fatal: tag 'v0.1.2.3.4' already exists");
        free(tagged);
        free(err);
        free(arg);
        remove_root(root);
        free(root);
    }
}

/* mod_version_find_root gives NULL when no directory qualifies: a VERSION without .git, a .git with a directory named
 * VERSION. Skipped, with a note, when an ancestor of the temporary directory qualifies itself. */
static void test_find_root_none(void)
{
    char tmp[MAX_PATH + 1];
    DWORD n = GetTempPathA((DWORD)sizeof tmp, tmp);
    char *above, *root, *sub, *found, *p;
    if (n == 0 || n >= sizeof tmp) util_die("GetTempPathA failed");
    above = mod_version_find_root(tmp);
    if (above) {
        printf("note: skipped the NULL cases of mod_version_find_root: %s above the temporary directory is a root\n",
               above);
        free(above);
        return;
    }
    root = scratch_root();
    sub = util_path_join(root, "a");
    CHECK(util_mkdirs(sub));
    write_version(root, "v0.1.2.3.4\n");
    found = mod_version_find_root(sub);
    CHECK(found == NULL);
    free(found);
    /* VERSION is a directory, .git a directory. */
    p = util_path_join(sub, "VERSION");
    CHECK(util_mkdirs(p));
    free(p);
    p = util_path_join(sub, ".git");
    CHECK(util_mkdirs(p));
    free(p);
    found = mod_version_find_root(sub);
    CHECK(found == NULL);
    free(found);
    free(sub);
    remove_root(root);
    free(root);
}

static void test_extra(void)
{
    ModVersion v = {{1, 2, 3, INT64_MAX}}, w;
    char *err = NULL;

    check_repr("", 0, "''");
    check_repr("a'b", 3, "\"a'b\"");
    check_repr("a\"b", 3, "'a\"b'");
    check_repr("'\"", 2, "'\\'\"'");
    check_repr("\\\t\n\r\x0b\x1f\x7f ~", 9, "'\\\\\\t\\n\\r\\x0b\\x1f\\x7f ~'");
    check_repr("a\0b", 3, "'a\\x00b'");

    CHECK_INT_EQ(mod_version_kind("roadmap"), MOD_VERSION_ROADMAP);
    CHECK_INT_EQ(mod_version_kind("major"), MOD_VERSION_MAJOR);
    CHECK_INT_EQ(mod_version_kind("minor"), MOD_VERSION_MINOR);
    CHECK_INT_EQ(mod_version_kind("fix"), MOD_VERSION_FIX);
    CHECK_INT_EQ(mod_version_kind("Fix"), -1);
    CHECK_INT_EQ(mod_version_kind(""), -1);

    /* The cases the C need not match: an overflow, a byte above 0x7f, a missing file. */
    CHECK(!mod_version_next(&v, MOD_VERSION_FIX, &w, &err));
    CHECK(err != NULL);
    free(err);
    err = NULL;
    CHECK(mod_version_next(&v, MOD_VERSION_MINOR, &w, &err));
    CHECK_INT_EQ(w.n[2], 4);
    CHECK_INT_EQ(w.n[3], 0);
    check_parse_fails("v0.9223372036854775808.0.0.0", 28, "VERSION holds a number above ");
    check_parse_fails("v0.99999999999999999999.0.0.0", 29, "VERSION holds a number above ");
    check_parse_fails("v0.1.2.3.4\xc3\xa9", 12, "VERSION is not ASCII");
    CHECK(mod_version_parse("v0.9223372036854775807.0.0.0", 28, &v, NULL));
    CHECK(v.n[0] == INT64_MAX);
    {
        char *root = scratch_root();
        char *sub = util_path_join(root, "a");
        char *subsub = util_path_join(sub, "b");
        char *p, *found, *tagged = NULL;
        CHECK(!mod_version_read(root, &v, &err));
        CHECK(err != NULL && util_startswith(err, "cannot read "));
        free(err);
        err = NULL;
        /* tag on a root without .git: refused before git runs. */
        write_version(root, "v0.1.2.3.4\n");
        CHECK(!mod_version_tag(root, &tagged, &err));
        CHECK(tagged == NULL);
        CHECK(err != NULL && strstr(err, ".git does not exist") != NULL);
        free(err);
        err = NULL;
        /* The root search: b holds VERSION alone, and a holds .git and a directory named VERSION, so neither is a root,
         * and the root found from b is the scratch root, whose .git is a file as in a worktree. */
        CHECK(util_mkdirs(subsub));
        p = util_path_join(root, ".git");
        CHECK(util_write_bytes(p, "gitdir: nowhere\n", 16));
        free(p);
        write_version(subsub, "v0.1.2.3.4\n");
        p = util_path_join(sub, "VERSION");
        CHECK(util_mkdirs(p));
        free(p);
        p = util_path_join(sub, ".git");
        CHECK(util_mkdirs(p));
        free(p);
        found = mod_version_find_root(subsub);
        CHECK_STR_EQ(found, root);
        free(found);
        found = mod_version_find_root(root);
        CHECK_STR_EQ(found, root);
        free(found);
        free(subsub);
        free(sub);
        remove_root(root);
        free(root);
    }
}

void suite_mod_version(void);

void suite_mod_version(void)
{
    clear_git_env();
    for (size_t i = 0; i < sizeof VERSION_CASES / sizeof VERSION_CASES[0]; i++) run_case(&VERSION_CASES[i]);
    test_extra();
    test_parse_keeps();
    test_parent();
    test_empty_dot_git();
    test_git_dir_env();
    test_worktree();
    test_special_roots();
    test_find_root_none();
    if (tmpl_git_root) {
        remove_root(tmpl_git_root);
        free(tmpl_git_root);
        tmpl_git_root = NULL;
    }
}
