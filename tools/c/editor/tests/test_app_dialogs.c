/* app_dialogs: the Backups / Restore and Git Commit dialogs (app.py:5225-5390) on a withdrawn root.
 *
 * The work folder is itself a git worktree of the user's repository, and test_tmp() is inside it. So:
 *   - for the whole suite no inherited GIT_* variable is set (they can point git at another repository, index, config
 *     file, template or hooks folder, and the library removes only a few of them); the suite sets three of its own:
 *     GIT_CEILING_DIRECTORIES is test_tmp() (no git command can find a repository above a folder below it),
 *     GIT_CONFIG_NOSYSTEM is 1 and GIT_CONFIG_GLOBAL an empty scratch file. The inherited ones come back at the end;
 *   - a fixture repository is made from an empty template, its hooks path is an empty scratch folder, and every
 *     configuration write is git config --local;
 *   - the suite stops, and writes nothing with git, unless git then finds no repository in its scratch folder;
 *   - every git write of a fixture goes through git_write, which first checks that rev-parse --show-toplevel is that
 *     fixture's own folder (git init, which makes it one, first checks that there is no repository at all);
 *   - the App under test gets a scratch folder as repo_root and as its backup manager's root before a dialog opens. */
#include "app_test.h"

#include <ctype.h>
#include <inttypes.h>

#include "backup_git.h"
#include "constants.h"
#include "proc.h"

void suite_app_dialogs(void);

/* in two parts (test.h): the windows' own tests on the shared editor; then the restores, what a window leaves, the theme
 * and the teardown, of which the first and the last keep a private editor */
TEST_SUITE_PARTS(2)

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

/* ---- messages and errors ---- */

typedef struct {
    TkcMsgKind kind;
    char *parent, *title, *text;
} Msg;

typedef struct {
    VEC(Msg) msgs;
    TkcMsgResult yesno;   /* the answer to a yes / no question */
    Tkc *tk;
    const char *kill;     /* a window to destroy while the next message box is up, or NULL */
    int errors;
    char *error;          /* the last callback error */
    bool shared;          /* the suite's shared editor, not a private one */
    char *home_repo;      /* the shared editor's own repo_root, put back by close_app */
} Hooks;

static TkcMsgResult on_msg(void *ctx, TkcMsgKind kind, const char *parent, const char *title, const char *msg)
{
    Hooks *h = ctx;
    Msg m = {kind, util_xstrdup(parent ? parent : "."), util_xstrdup(title), util_xstrdup(msg)};
    VEC_PUSH(&h->msgs, m);
    if (h->kill) {
        const char *win = h->kill;
        h->kill = NULL;
        tkc_destroy(h->tk, win);
    }
    return kind == TKC_MSG_YESNO ? h->yesno : TKC_MSG_OK;
}

static void on_error(void *ctx, const char *msg)
{
    Hooks *h = ctx;
    h->errors++;
    free(h->error);
    h->error = util_xstrdup(msg);
}

static void msgs_clear(Hooks *h)
{
    for (size_t i = 0; i < h->msgs.n; i++) {
        free(h->msgs.v[i].parent);
        free(h->msgs.v[i].title);
        free(h->msgs.v[i].text);
    }
    VEC_FREE(&h->msgs);
}

static void check_msg(const Hooks *h, size_t i, TkcMsgKind kind, const char *parent, const char *title,
                      const char *text)
{
    CHECK(i < h->msgs.n);
    if (i >= h->msgs.n) return;
    CHECK_INT_EQ(h->msgs.v[i].kind, kind);
    CHECK_STR_EQ(h->msgs.v[i].parent, parent);
    CHECK_STR_EQ(h->msgs.v[i].title, title);
    if (text) CHECK_STR_EQ(h->msgs.v[i].text, text);
}

/* ---- files ---- */

static char *scratch_base; /* test_tmp()/app_dialogs */

static char *cat(const char *a, const char *b) { return util_path_join(a, b); }

/* deletes path (a file, or a folder and everything in it) under test_tmp() only; a junction or a link, at any level and
 * path itself too, is removed as a link and never entered, so nothing outside the scratch folder is touched */
static void remove_tree(const char *path)
{
    const char *root = test_tmp();
    size_t n = 0;
    for (; root[n] && path[n]; n++) {
        bool sep = (root[n] == '/' || root[n] == '\\') && (path[n] == '/' || path[n] == '\\');
        if (!sep && tolower((unsigned char)root[n]) != tolower((unsigned char)path[n])) break;
    }
    if (root[n] || (path[n] != '\\' && path[n] != '/')) {
        fprintf(stderr, "app_dialogs: not under test_tmp(): %s\n", path);
        CHECK(0);
        return;
    }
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
    StrList names = util_list_dir(path, "*");
    for (size_t i = 0; i < names.n; i++) {
        char *child = cat(path, names.v[i]);
        remove_tree(child);
        free(child);
    }
    strlist_free(&names);
    RemoveDirectoryA(path);
}

static void copy_tree(const char *from, const char *to)
{
    char *pattern = cat(from, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) return;
    CHECK(util_mkdirs(to));
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *src = cat(from, fd.cFileName), *dst = cat(to, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { /* a junction or a link: never followed */
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) copy_tree(src, dst);
        else CHECK(CopyFileA(src, dst, FALSE));
        free(src);
        free(dst);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static void put(const char *root, const char *rel, const char *text)
{
    char *path = cat(root, rel), *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        CHECK(util_mkdirs(dir));
    }
    CHECK(util_write_bytes(path, text, strlen(text)));
    free(dir);
    free(path);
}

/* the file's bytes, malloc'ed, "" when it cannot be read */
static unsigned char *bytes_of(const char *root, const char *rel, size_t *len)
{
    char *path = cat(root, rel);
    *len = 0;
    unsigned char *data = util_file_exists(path) ? util_read_bytes(path, len) : NULL;
    free(path);
    return data ? data : (unsigned char *)util_xstrdup("");
}

static void check_file(const char *root, const char *rel, const void *want, size_t n)
{
    size_t len;
    unsigned char *got = bytes_of(root, rel, &len);
    CHECK_INT_EQ(len, n);
    CHECK(len == n && !memcmp(got, want, n));
    free(got);
}

static void append(const char *root, const char *rel, const char *more)
{
    size_t len;
    unsigned char *old = bytes_of(root, rel, &len);
    size_t extra = strlen(more);
    unsigned char *all = util_xcalloc(len + extra + 1, 1);
    memcpy(all, old, len);
    memcpy(all + len, more, extra);
    char *path = cat(root, rel);
    CHECK(util_write_bytes(path, all, len + extra));
    free(path);
    free(all);
    free(old);
}

/* ---- git on scratch folders only ---- */

static char *no_template, *no_hooks; /* two folders below scratch_base that stay empty */
static char *tmpl_empty_git, *tmpl_mini_repo; /* per-suite template clones under scratch_base */

/* git -C dir args... (args end with NULL); *out (when not NULL) gets standard output. -1 when git could not run. */
static int git_run_at(const char *dir, const char *const *args, char **out)
{
    const char *argv[24] = {"git", "-C", dir};
    size_t n = 3;
    for (size_t i = 0; args[i] && n < 23; i++) argv[n++] = args[i];
    ProcOptions opt = {0}; /* the child gets this process's environment, which the suite has cleared */
    opt.timeout_ms = 60000;
    ProcResult res;
    int code = -1;
    if (out) *out = NULL;
    if (proc_run(argv, n, &opt, &res, NULL, NULL)) {
        code = res.timed_out ? -1 : res.code;
        if (out) *out = proc_text(res.out, res.out_len, NULL);
        proc_result_free(&res);
    }
    if (out && !*out) *out = util_xstrdup("");
    return code;
}

#define GIT_READ(dir, out, ...) git_run_at((dir), (const char *const[]){__VA_ARGS__, NULL}, (out))

/* True only when dir holds a .git entry directly and is below the scratch folder of this suite.
 * GIT_CEILING_DIRECTORIES is verified at suite entry so no repository exists above scratch_base. */
static bool proven_scratch(const char *dir)
{
    size_t n = strlen(scratch_base);
    bool below = !_strnicmp(dir, scratch_base, n) && (dir[n] == '/' || dir[n] == '\\') && !strstr(dir, "..");
    char *dotgit = below ? cat(dir, ".git") : NULL;
    bool ok = below && dotgit && GetFileAttributesA(dotgit) != INVALID_FILE_ATTRIBUTES;
    free(dotgit);
    CHECK(ok);
    if (!ok) fprintf(stderr, "app_dialogs: %s is not proven to be a scratch repository: nothing written\n", dir);
    return ok;
}

static bool git_write_at(const char *dir, const char *const *args)
{
    if (!proven_scratch(dir)) return false;
    int code = git_run_at(dir, args, NULL);
    CHECK_INT_EQ(code, 0);
    return code == 0;
}

#define GIT_WRITE(dir, ...) git_write_at((dir), (const char *const[]){__VA_ARGS__, NULL})

static bool no_repository_at(const char *dir)
{
    char *out = NULL;
    int code = GIT_READ(dir, &out, "rev-parse", "--show-toplevel");
    free(out);
    return code > 0;
}

static bool init_raw_git_repo(const char *dir)
{
    StrBuf template_arg;
    sb_init(&template_arg);
    sb_printf(&template_arg, "--template=%s", no_template);
    CHECK_INT_EQ(GIT_READ(dir, NULL, "init", "-q", "-b", "master", template_arg.s), 0);
    sb_free(&template_arg);
    return GIT_WRITE(dir, "config", "--local", "core.hooksPath", no_hooks) &&
           GIT_WRITE(dir, "config", "--local", "user.name", "Dialog Test") &&
           GIT_WRITE(dir, "config", "--local", "user.email", "dialog@example.invalid") &&
           GIT_WRITE(dir, "config", "--local", "core.autocrlf", "false") &&
           GIT_WRITE(dir, "config", "--local", "commit.gpgsign", "false");
}

/* git init in dir, which must have no .git of its own (fenced at suite start), cloned from a per-suite template */
static bool git_init(const char *dir)
{
    size_t n = strlen(scratch_base);
    char *dotgit = cat(dir, ".git");
    bool safe = !_strnicmp(dir, scratch_base, n) && (dir[n] == '/' || dir[n] == '\\') && !strstr(dir, "..") &&
                GetFileAttributesA(dotgit) == INVALID_FILE_ATTRIBUTES;
    CHECK(safe);
    if (!safe) {
        free(dotgit);
        return false;
    }
    if (!tmpl_empty_git) {
        char *t = cat(scratch_base, "_tmpl_empty_git");
        remove_tree(t);
        CHECK(util_mkdirs(t));
        if (!no_repository_at(t) || !init_raw_git_repo(t)) {
            remove_tree(t);
            free(t);
            free(dotgit);
            return false;
        }
        tmpl_empty_git = t;
    }
    char *src_git = cat(tmpl_empty_git, ".git");
    copy_tree(src_git, dotgit);
    free(src_git);
    bool ok = GetFileAttributesA(dotgit) != INVALID_FILE_ATTRIBUTES;
    free(dotgit);
    CHECK(ok);
    return ok;
}

static char *git_text(const char *dir, const char *const *args)
{
    char *out = NULL;
    CHECK_INT_EQ(git_run_at(dir, args, &out), 0);
    return out ? out : util_xstrdup("");
}

#define GIT_TEXT(dir, ...) git_text((dir), (const char *const[]){__VA_ARGS__, NULL})

static void check_git(const char *dir, const char *const *args, const char *want)
{
    char *got = git_text(dir, args);
    CHECK_STR_EQ(got, want);
    free(got);
}

#define CHECK_GIT(dir, want, ...) check_git((dir), (const char *const[]){__VA_ARGS__, NULL}, (want))

/* ---- fixtures ---- */

/* a new empty folder below the scratch folder, malloc'ed */
static char *fixture(const char *name)
{
    char *dir = cat(scratch_base, name);
    remove_tree(dir);
    CHECK(util_mkdirs(dir));
    return dir;
}

/* a repository with one commit of five small files, cloned from a per-suite template */
static char *mini_repo(const char *name)
{
    if (!tmpl_mini_repo) {
        char *t = fixture("_tmpl_mini_repo");
        put(t, "data/char_00.c", "int a = 1;\n");
        put(t, "src/pl_act.c", "static Sint16 atck_gauge_tbl[4] = { 2, 6, 8, 8 };\n");
        put(t, "notes.txt", "notes\n");
        put(t, "big.txt", "big\n");
        put(t, ".gitignore", "backups/\n");
        if (!git_init(t) || !GIT_WRITE(t, "add", "-A") || !GIT_WRITE(t, "commit", "-q", "-m", "base")) {
            remove_tree(t);
            free(t);
            return NULL;
        }
        tmpl_mini_repo = t;
    }
    char *dir = fixture(name);
    copy_tree(tmpl_mini_repo, dir);
    return dir;
}

static void close_shared(App *app, Hooks *h);

/* The App with dir as its repository: repo_root and the backup manager's root. The character data it holds came from
 * the real tree, read only. */
static App *open_in(const char *dir, Hooks *h, int *errors, bool shared)
{
    memset(h, 0, sizeof *h);
    App *app;
    if (shared) {
        *errors = 0;
        app = app_test_shared_get(0x00);
        CHECK(app != NULL);
        if (!app) return NULL;
        h->shared = true;
        h->home_repo = util_xstrdup(app->repo_root);
    } else {
        app = app_test_open(errors);
        CHECK(app != NULL);
        if (!app) return NULL;
    }
    free(app->repo_root);
    app->repo_root = util_xstrdup(dir);
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, dir);
    /* a window of this App may write backups: not unless their root is below the scratch folder */
    char *want = backup_git_path_norm(dir), *base = backup_git_path_norm(scratch_base);
    bool inside = !strncmp(dir, scratch_base, strlen(scratch_base)) && !strncmp(want, base, strlen(base)) &&
                  !strncmp(app->backup_mgr.backup_root, want, strlen(want));
    free(want);
    free(base);
    CHECK(inside);
    if (!inside) {
        if (shared) {
            h->errors = 0;
            close_shared(app, h);
        } else app_test_close(app, errors);
        return NULL;
    }
    h->tk = app->tk;
    h->yesno = TKC_MSG_NO;
    tkc_set_msg_hook(app->tk, on_msg, h);
    tkc_set_error_handler(app->tk, on_error, h);
    return app;
}

/* a private editor: the test changes what the shared one cannot put back (a reload from the fixture, the teardown) */
static App *open_at(const char *dir, Hooks *h, int *errors)
{
    return open_in(dir, h, errors, false);
}

/* the suite's shared editor with dir as its repository */
static App *open_shared_at(const char *dir, Hooks *h, int *errors)
{
    return open_in(dir, h, errors, true);
}

static void close_app(App *app, Hooks *h, int *errors)
{
    CHECK_INT_EQ(h->errors, 0);
    if (h->errors) fprintf(stderr, "app_dialogs: callback died: %s\n", h->error);
    if (h->shared) close_shared(app, h);
    else app_test_close(app, errors);
    msgs_clear(h);
    free(h->error);
}

/* ---- widgets ---- */

/* the first widget at or under root of class cls whose option has the value; NULL option: any; malloc'ed or NULL */
static char *find(Tkc *tk, const char *root, const char *cls, const char *option, const char *value)
{
    if (!strcmp(R("winfo", "class", root), cls) &&
        (!option || (TKC_TRY(tk, root, "cget", option) && !strcmp(tkc_result(tk), value))))
        return util_xstrdup(root);
    TKC(tk, "winfo", "children", root);
    StrList kids = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < kids.n && !found; i++) found = find(tk, kids.v[i], cls, option, value);
    strlist_free(&kids);
    return found;
}

static void find_all(Tkc *tk, const char *root, const char *cls, StrList *out)
{
    if (!strcmp(R("winfo", "class", root), cls)) strlist_push(out, root);
    TKC(tk, "winfo", "children", root);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n; i++) find_all(tk, kids.v[i], cls, out);
    strlist_free(&kids);
}

/* the toplevel with the title, malloc'ed or NULL */
static char *window(Tkc *tk, const char *title)
{
    TKC(tk, "winfo", "children", ".");
    StrList kids = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < kids.n && !found; i++)
        if (!strcmp(R("winfo", "class", kids.v[i]), "Toplevel") && !strcmp(R("wm", "title", kids.v[i]), title))
            found = util_xstrdup(kids.v[i]);
    strlist_free(&kids);
    return found;
}

#define BACKUP_TITLE "Backups & Restore (Originals + Snapshots)"
#define GIT_TITLE "Git Commit Changes (Single-Responsibility Commits)"

/* The shared editor goes back as the next test expects it: the two dialogs gone (a destroy releases what they hold), its
 * own repository and backup manager, its own error handler; then the shared end. */
static void close_shared(App *app, Hooks *h)
{
    Tkc *tk = app->tk;
    static const char *const titles[2] = {BACKUP_TITLE, GIT_TITLE};
    for (int i = 0; i < 2; i++) {
        char *win;
        while ((win = window(tk, titles[i])) != NULL) {
            TKC(tk, "destroy", win);
            free(win);
        }
    }
    tkc_set_error_handler(tk, app_test_on_error, &app_test_shared_state()->errors);
    free(app->repo_root);
    app->repo_root = h->home_repo;
    h->home_repo = NULL;
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
    app_test_shared_end();
}

static bool exists(Tkc *tk, const char *path) { return !strcmp(R("winfo", "exists", path), "1"); }

static bool click(Tkc *tk, const char *win, const char *cls, const char *text)
{
    char *w = find(tk, win, cls, "-text", text);
    CHECK(w != NULL);
    if (!w) {
        fprintf(stderr, "app_dialogs: no %s %s\n", cls, text);
        return false;
    }
    TKC(tk, w, "invoke");
    free(w);
    return true;
}

static size_t list_len(Tkc *tk)
{
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

/* the window is a dialog of the root: titled, sized, transient, holding the grab, and not shown */
static void check_dialog(Tkc *tk, const char *win)
{
    CHECK_STR_EQ(R("wm", "transient", win), ".");
    CHECK_STR_EQ(R("grab", "current"), win);
    CHECK_STR_EQ(R("wm", "state", win), "withdrawn");
    CHECK_STR_EQ(R("winfo", "ismapped", win), "0");
}

/* ---- the backup window ---- */

typedef struct {
    char *win, *tree;
} BackupWin;

static BackupWin open_backups(App *app)
{
    BackupWin b = {0};
    app_open_backup_dialog(app);
    b.win = window(app->tk, BACKUP_TITLE);
    CHECK(b.win != NULL);
    if (b.win) b.tree = find(app->tk, b.win, "Treeview", NULL, NULL);
    CHECK(b.tree != NULL);
    return b;
}

static void backup_win_free(BackupWin *b)
{
    free(b->win);
    free(b->tree);
}

static char *cell(Tkc *tk, const char *tree, const char *iid, const char *column)
{
    return util_xstrdup(R(tree, "set", iid, column));
}

/* the rows are what the library lists for the filter, in its order */
static void check_rows(App *app, const char *tree, bool only_char)
{
    Tkc *tk = app->tk;
    BackupGitInfoList list = {0};
    BackupGitErr err = {0};
    BackupGitCharId cid = {only_char, app->char_id};
    CHECK(backup_git_list_backups(&app->backup_mgr, cid, &list, &err));
    TKC(tk, tree, "children", "");
    StrList rows = tkc_result_list(tk);
    CHECK_INT_EQ(rows.n, list.n);
    for (size_t i = 0; i < rows.n && i < list.n; i++) {
        const BackupGitInfo *info = &list.v[i];
        char iid[24], who[24] = "all", kind[32];
        snprintf(iid, sizeof iid, "%zu", i);
        CHECK_STR_EQ(rows.v[i], iid);
        if (pyjson_type(info->char_id) == PYJSON_INT)
            snprintf(who, sizeof who, "pl%02x", (unsigned)pyjson_get_int(info->char_id));
        snprintf(kind, sizeof kind, "%s", info->kind);
        CharUpper(kind);
        const char *const columns[] = {"kind", "time", "char", "label", "summary"};
        const char *const want[] = {kind, info->timestamp, who, info->label, info->summary};
        for (int c = 0; c < 5; c++) {
            char *got = cell(tk, tree, rows.v[i], columns[c]);
            CHECK_STR_EQ(got, want[c]);
            free(got);
        }
    }
    strlist_free(&rows);
    backup_git_info_list_free(&list);
    backup_git_err_free(&err);
}

/* the iid of the first row with the text in the column, malloc'ed or NULL */
static char *row_with(Tkc *tk, const char *tree, const char *column, const char *text)
{
    TKC(tk, tree, "children", "");
    StrList rows = tkc_result_list(tk);
    char *found = NULL;
    for (size_t i = 0; i < rows.n && !found; i++)
        if (!strcmp(R(tree, "set", rows.v[i], column), text)) found = util_xstrdup(rows.v[i]);
    strlist_free(&rows);
    CHECK(found != NULL);
    return found;
}

static size_t count_backups(App *app)
{
    BackupGitInfoList list = {0};
    BackupGitErr err = {0};
    BackupGitCharId any = {false, 0};
    CHECK(backup_git_list_backups(&app->backup_mgr, any, &list, &err));
    size_t n = list.n;
    backup_git_info_list_free(&list);
    backup_git_err_free(&err);
    return n;
}

static void snapshot(App *app, bool has_char, int64_t char_id, const char *label, const char *const *rels, size_t n)
{
    StrList files = {0};
    for (size_t i = 0; i < n; i++) {
        char *path = cat(app->backup_mgr.repo_root, rels[i]);
        strlist_push(&files, path);
        free(path);
    }
    BackupGitInfo info = {0};
    BackupGitErr err = {0};
    BackupGitCharId cid = {has_char, char_id};
    CHECK(backup_git_create_snapshot(&app->backup_mgr, cid, label, label, &files, &info, &err));
    backup_git_info_free(&info);
    backup_git_err_free(&err);
    strlist_free(&files);
}

/* ---- the git window ---- */

typedef struct {
    char *win, *combo, *text, *entry;
    StrList checks; /* the file check buttons, in order */
} GitWin;

static GitWin open_git(App *app)
{
    GitWin g = {0};
    if (!proven_scratch(app->repo_root)) return g;
    app_open_git_dialog(app);
    Tkc *tk = app->tk;
    g.win = window(tk, GIT_TITLE);
    CHECK(g.win != NULL);
    if (!g.win) return g;
    g.combo = find(tk, g.win, "TCombobox", NULL, NULL);
    g.text = find(tk, g.win, "Text", NULL, NULL);
    g.entry = find(tk, g.win, "TEntry", NULL, NULL);
    find_all(tk, g.win, "TCheckbutton", &g.checks);
    CHECK(g.combo && g.text && g.entry);
    return g;
}

static bool git_win_ok(const GitWin *g) { return g->win && g->combo && g->text && g->entry; }

static void git_win_free(GitWin *g)
{
    free(g->win);
    free(g->combo);
    free(g->text);
    free(g->entry);
    strlist_free(&g->checks);
}

static const char *check_of(Tkc *tk, const GitWin *g, const char *path)
{
    for (size_t i = 0; i < g->checks.n; i++) {
        const char *text = R(g->checks.v[i], "cget", "-text");
        const char *at = strstr(text, "] ");
        if (at && !strcmp(at + 2, path)) return g->checks.v[i];
    }
    fprintf(stderr, "app_dialogs: no file %s\n", path);
    return NULL;
}

static bool is_checked(Tkc *tk, const char *check)
{
    char *var = util_xstrdup(R(check, "cget", "-variable"));
    bool on = tkc_var_get_bool(tk, var);
    free(var);
    return on;
}

/* invokes the check buttons until exactly the named files (NULL ends the list) are checked */
static void check_only(Tkc *tk, const GitWin *g, const char *const *paths)
{
    for (size_t i = 0; i < g->checks.n; i++) {
        const char *at = strstr(R(g->checks.v[i], "cget", "-text"), "] ");
        char *path = util_xstrdup(at ? at + 2 : "");
        bool want = false;
        for (size_t k = 0; paths[k]; k++)
            if (!strcmp(paths[k], path)) want = true;
        if (is_checked(tk, g->checks.v[i]) != want) TKC(tk, g->checks.v[i], "invoke");
        free(path);
    }
}

#define CHECK_ONLY(tk, g, ...) check_only((tk), (g), (const char *const[]){__VA_ARGS__, NULL})

static char *preview_of(Tkc *tk, const GitWin *g) { return util_xstrdup(R(g->text, "get", "1.0", "end-1c")); }

static char *message_of(Tkc *tk, const GitWin *g) { return util_xstrdup(R(g->entry, "get")); }

static void set_message(Tkc *tk, const GitWin *g, const char *text)
{
    TKC(tk, g->entry, "delete", "0", "end");
    TKC(tk, g->entry, "insert", "0", text);
}

static void check_message(Tkc *tk, const GitWin *g, const char *want)
{
    char *got = message_of(tk, g);
    CHECK_STR_EQ(got, want);
    free(got);
}

static void check_preview(Tkc *tk, const GitWin *g, const char *want)
{
    char *got = preview_of(tk, g);
    CHECK_STR_EQ(got, want);
    free(got);
}

/* the preview is the library's diff of exactly these files */
static char *library_diff(const char *dir, const char *const *paths)
{
    StrList sel = {0};
    for (size_t i = 0; paths[i]; i++) strlist_push(&sel, paths[i]);
    char *diff = NULL;
    BackupGitErr err = {0};
    CHECK(backup_git_get_diff(dir, &sel, 40000, &diff, &err));
    backup_git_err_free(&err);
    strlist_free(&sel);
    return diff ? diff : util_xstrdup("");
}

#define LIB_DIFF(dir, ...) library_diff((dir), (const char *const[]){__VA_ARGS__, NULL})

static void pick_preset(Tkc *tk, const GitWin *g, int index)
{
    char at[16];
    snprintf(at, sizeof at, "%d", index);
    TKC(tk, g->combo, "current", at);
    TKC(tk, "event", "generate", g->combo, "<<ComboboxSelected>>");
}

static void menu_invoke(App *app, const char *name)
{
    const char *menu = NULL;
    int index = -1;
    CHECK(app_menu_entry(app, name, &menu, &index));
    if (!menu) return;
    char at[16];
    snprintf(at, sizeof at, "%d", index);
    TKC(app->tk, menu, "invoke", at);
}

/* ---- tests: backups ---- */

#define HIT "data/hit_dt00.c"
#define BIN "ports/build-dist/disc/PL00_DAT.BIN"

/* MoveEditorVerificationTests, tools/move_editor/test_editor.py, through the two windows. The scratch folder holds a
 * copy of everything that loading character 00 reads, so that the reload after a restore is the real one. */
/* private editor: it reloads the character from the fixture and restores files into it */
static void test_05_backup_restore_and_git_helpers(void)
{
    char *dir = fixture("t05");
    static const char *const trees[] = {"include", "src", "data", "tools/move_editor/move_overrides"};
    for (size_t i = 0; i < sizeof trees / sizeof trees[0]; i++) {
        char *from = cat(test_root(), trees[i]), *to = cat(dir, trees[i]);
        copy_tree(from, to);
        free(from);
        free(to);
    }
    char *disc = cat(dir, "ports/build-dist/disc"), *from = cat(test_root(), BIN), *to = cat(dir, BIN);
    CHECK(util_mkdirs(disc));
    CHECK(CopyFileA(from, to, FALSE));
    free(disc);
    free(from);
    free(to);
    /* git sees the two files of the Python test only */
    put(dir, ".gitignore", "*\n");
    if (!git_init(dir) || !GIT_WRITE(dir, "add", "-f", HIT) || !GIT_WRITE(dir, "commit", "-q", "-m", "base")) {
        free(dir);
        return;
    }

    int errors;
    Hooks h;
    App *app = open_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    app_test_load_char(app, 0);

    size_t hit_len, bin_len;
    unsigned char *hit = bytes_of(dir, HIT, &hit_len), *bin = bytes_of(dir, BIN, &bin_len);
    static const char *const two[] = {HIT, BIN};
    snapshot(app, true, 0, "edit1", two, 2);
    append(dir, HIT, "/* modified1 */\n");
    append(dir, BIN, "MOD1BIN");
    snapshot(app, true, 0, "edit2", two, 2);
    append(dir, HIT, "/* modified2 */\n");
    size_t mod_len;
    unsigned char *mod = bytes_of(dir, HIT, &mod_len);

    menu_invoke(app, "backups");
    BackupWin b = {window(tk, BACKUP_TITLE), NULL};
    CHECK(b.win != NULL);
    if (b.win) b.tree = find(tk, b.win, "Treeview", NULL, NULL);
    if (!b.tree) goto done;
    check_rows(app, b.tree, true);
    CHECK_INT_EQ((R(b.tree, "children", ""), list_len(tk)), 3); /* 1 original + 2 snapshots */

    click(tk, b.win, "TButton", "Create Manual Backup Now");
    check_rows(app, b.tree, true);
    CHECK_INT_EQ((R(b.tree, "children", ""), list_len(tk)), 4);
    free(row_with(tk, b.tree, "summary", "Manual backup for pl00"));
    free(row_with(tk, b.tree, "label", "manual"));

    char *orig = row_with(tk, b.tree, "kind", "ORIGINAL");
    if (!orig) goto done;
    BackupGitInfoList list = {0};
    BackupGitErr err = {0};
    BackupGitCharId cid = {true, 0};
    CHECK(backup_git_list_backups(&app->backup_mgr, cid, &list, &err));
    CHECK(list.n > 0 && !strcmp(list.v[0].kind, "original"));
    size_t n_files = list.n ? pyjson_arr_len(list.v[0].files) : 0;
    StrBuf question, result;
    sb_init(&question);
    sb_printf(&question,
              "Restore %zu file(s) from '%s' (%s)?\nA safety backup of the current files will be saved first.", n_files,
              list.n ? list.v[0].label : "", list.n ? list.v[0].timestamp : "");
    sb_init(&result);
    sb_printf(&result, "Restored %zu files:\n", n_files);
    for (size_t i = 0; i < n_files; i++)
        sb_printf(&result, "%s%s", i ? "\n" : "", pyjson_get_str(pyjson_arr_get(list.v[0].files, i)));
    backup_git_info_list_free(&list);

    /* declined: the question, and nothing else */
    TKC(tk, b.tree, "selection", "set", orig);
    click(tk, b.win, "TButton", "Restore Selected Backup");
    CHECK_INT_EQ(h.msgs.n, 1);
    check_msg(&h, 0, TKC_MSG_YESNO, b.win, "Confirm Restore", NULL); /* the question, then the Changes list */
    if (h.msgs.n) app_test_check_prompt(h.msgs.v[0].text, question.s);
    check_file(dir, HIT, mod, mod_len);
    CHECK_INT_EQ(count_backups(app), 4);

    /* accepted: the confirmation explicitly warns that unsaved edits will be lost. */
    msgs_clear(&h);
    h.yesno = TKC_MSG_YES;
    app->dirty_data = true;
    c_data_bounce_rules_free(&app->bounce_rules);
    VEC_FREE(&app->atck_gauge_tbl);
    VEC_PUSH(&app->atck_gauge_tbl, 99);
    TKC(tk, b.tree, "selection", "set", orig);
    click(tk, b.win, "TButton", "Restore Selected Backup");
    check_file(dir, HIT, hit, hit_len);
    check_file(dir, BIN, bin, bin_len);
    CHECK_INT_EQ(h.msgs.n, 2);
    sb_puts(&question, "\n\nThis will discard unsaved editor changes. Continue only if you want to discard them.");
    check_msg(&h, 0, TKC_MSG_YESNO, b.win, "Confirm Restore", NULL); /* the question, then the Changes list */
    if (h.msgs.n) app_test_check_prompt(h.msgs.v[0].text, question.s);
    check_msg(&h, 1, TKC_MSG_INFO, b.win, "Restore Complete", result.s);
    CHECK(!app->dirty_data);
    StrBuf status;
    sb_init(&status);
    sb_printf(&status, "Restored %zu files from backup 'pl00'.", n_files);
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status.s);
    BounceVec rules = {0};
    c_data_parse_bounce_rules(dir, &rules);
    CHECK(rules.n > 0);
    CHECK_INT_EQ(app->bounce_rules.n, rules.n);
    for (size_t i = 0; i < rules.n && i < app->bounce_rules.n; i++)
        CHECK_STR_EQ(app->bounce_rules.v[i].comment, rules.v[i].comment);
    c_data_bounce_rules_free(&rules);
    IntVec table = {0};
    c_data_parse_atck_gauge_tbl(dir, &table);
    CHECK_INT_EQ(app->atck_gauge_tbl.n, table.n);
    for (size_t i = 0; i < table.n && i < app->atck_gauge_tbl.n; i++)
        CHECK_INT_EQ(app->atck_gauge_tbl.v[i], table.v[i]);
    VEC_FREE(&table);
    /* the safety snapshot stays on disk and shows in the rows */
    CHECK_INT_EQ(count_backups(app), 5);
    check_rows(app, b.tree, true);
    free(row_with(tk, b.tree, "label", "pre_restore"));
    CHECK(exists(tk, b.win));
    free(orig);
    sb_free(&question);
    sb_free(&result);
    sb_free(&status);
    backup_git_err_free(&err);
    click(tk, b.win, "TButton", "Close");
    CHECK(!exists(tk, b.win));

    /* the git half: the changed file, its status and its suggested group */
    append(dir, HIT, "/* git */\n");
    msgs_clear(&h);
    GitWin g = open_git(app);
    if (git_win_ok(&g)) {
        CHECK_INT_EQ(g.checks.n, 1);
        if (g.checks.n) {
            CHECK_STR_EQ(R(g.checks.v[0], "cget", "-text"), "[M] " HIT);
            CHECK(is_checked(tk, g.checks.v[0]));
        }
        CHECK_STR_EQ(R(g.combo, "get"), "Character data (pl00 Ryu) (1 files)");
        check_message(tk, &g, "pl00 (Ryu): update move data and hitboxes");
        click(tk, g.win, "TButton", "Cancel");
    }
    git_win_free(&g);
    CHECK_INT_EQ(h.msgs.n, 0);
done:
    backup_win_free(&b);
    free(hit);
    free(bin);
    free(mod);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

static void test_backup_window_filter_rows_and_empty_selection(void)
{
    char *dir = fixture("filter");
    put(dir, "data/char_00.c", "zero\n");
    put(dir, "data/char_01.c", "one\n");
    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    static const char *const zero[] = {"data/char_00.c"}, *const one[] = {"data/char_01.c"};
    snapshot(app, true, 0, "mine", zero, 1);
    snapshot(app, true, 1, "other", one, 1);
    snapshot(app, false, 0, "shared", zero, 1);

    BackupWin b = open_backups(app);
    if (!b.tree) goto done;
    check_dialog(tk, b.win);
    CHECK(strstr(R("wm", "geometry", b.win), "x") != NULL);
    char *filter = find(tk, b.win, "TCheckbutton", "-text", "Show only backups for pl00");
    CHECK(filter != NULL);
    if (!filter) goto done;
    char *var = util_xstrdup(R(filter, "cget", "-variable"));
    CHECK(tkc_var_get_bool(tk, var));
    CHECK_STR_EQ(R(b.tree, "cget", "-show"), "headings");
    CHECK_STR_EQ(R(b.tree, "cget", "-columns"), "kind time char label summary");
    static const char *const columns[] = {"kind", "time", "char", "label", "summary"};
    static const char *const headings[] = {"Type", "Timestamp", "Char", "Label", "Summary"};
    static const char *const widths[] = {"75", "135", "55", "150", "320"};
    for (int i = 0; i < 5; i++) {
        CHECK_STR_EQ(R(b.tree, "heading", columns[i], "-text"), headings[i]);
        CHECK_STR_EQ(R(b.tree, "column", columns[i], "-width"), widths[i]);
    }

    check_rows(app, b.tree, true);
    free(row_with(tk, b.tree, "char", "all"));
    CHECK_INT_EQ((R(b.tree, "children", ""), list_len(tk)), count_backups(app) - 2); /* pl01's original and snapshot */
    TKC(tk, filter, "invoke");
    CHECK(!tkc_var_get_bool(tk, var));
    check_rows(app, b.tree, false);
    free(row_with(tk, b.tree, "char", "pl01"));
    TKC(tk, filter, "invoke");
    check_rows(app, b.tree, true);

    /* nothing selected: no question, nothing written */
    size_t before = count_backups(app);
    h.yesno = TKC_MSG_YES;
    click(tk, b.win, "TButton", "Restore Selected Backup");
    CHECK_INT_EQ(h.msgs.n, 0);
    CHECK_INT_EQ(count_backups(app), before);

    /* two rows selected: the first is the one asked about */
    h.yesno = TKC_MSG_NO;
    TKC(tk, b.tree, "selection", "set", "1 2");
    char *label = cell(tk, b.tree, "1", "label");
    click(tk, b.win, "TButton", "Restore Selected Backup");
    CHECK_INT_EQ(h.msgs.n, 1);
    if (h.msgs.n) {
        char quoted[80];
        snprintf(quoted, sizeof quoted, "'%s'", label);
        CHECK(strstr(h.msgs.v[0].text, quoted) != NULL);
    }
    free(label);
    free(var);
    free(filter);
    click(tk, b.win, "TButton", "Close");
done:
    backup_win_free(&b);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* a folder with one backup of data/char_00.c, changed since; the shared App on it, with the window open and its row 0
 * selected. The restore tests reload nothing from the fixture (a reload that fails keeps the shown data), and close_app
 * gives the editor its own repository back. */
static App *restore_fixture(const char *name, char **dir, Hooks *h, int *errors, BackupWin *b)
{
    *dir = fixture(name);
    put(*dir, "data/char_00.c", "old\n");
    put(*dir, "src/pl_act.c", "static Sint16 atck_gauge_tbl[4] = { 1, 2, 3, 4 };\n");
    App *app = open_shared_at(*dir, h, errors);
    if (!app) return NULL;
    static const char *const zero[] = {"data/char_00.c"};
    snapshot(app, true, 0, "mine", zero, 1);
    put(*dir, "data/char_00.c", "new\n");
    *b = open_backups(app);
    if (b->tree) {
        char *row = row_with(app->tk, b->tree, "kind", "SNAPSHOT");
        if (row) TKC(app->tk, b->tree, "selection", "set", row);
        free(row);
    }
    return app;
}

/* shared editor: a restore whose reload fails on purpose */
static void test_a_restore_that_cannot_reload_claims_no_success(void)
{
    char *dir = NULL;
    int errors;
    Hooks h;
    BackupWin b = {0};
    App *app = restore_fixture("noload", &dir, &h, &errors, &b);
    if (app && b.tree) {
        Tkc *tk = app->tk;
        h.yesno = TKC_MSG_YES;
        click(tk, b.win, "TButton", "Restore Selected Backup");
        check_file(dir, "data/char_00.c", "old\n", 4);
        CHECK(!strncmp(tkc_var_get(tk, app->var_status), "Could not load 00: Ryu: ", 24));
        CHECK_INT_EQ(h.msgs.n, 1); /* the question only */
        CHECK(exists(tk, b.win));
    }
    backup_win_free(&b);
    if (app) close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* shared editor: a restore that fails inside a callback */
static void test_a_restore_that_fails_takes_the_callback_error_path(void)
{
    char *dir = NULL;
    int errors;
    Hooks h;
    BackupWin b = {0};
    App *app = restore_fixture("nofiles", &dir, &h, &errors, &b);
    if (app && b.tree) {
        Tkc *tk = app->tk;
        BackupGitInfoList list = {0};
        BackupGitErr err = {0};
        BackupGitCharId cid = {true, 0};
        CHECK(backup_git_list_backups(&app->backup_mgr, cid, &list, &err));
        for (size_t i = 0; i < list.n; i++) {
            char *files = cat(list.v[i].backup_dir, "files");
            bool inside = !strncmp(files, app->backup_mgr.backup_root, strlen(app->backup_mgr.backup_root));
            CHECK(inside);
            if (inside) remove_tree(files);
            free(files);
        }
        backup_git_info_list_free(&list);
        backup_git_err_free(&err);
        char *status = util_xstrdup(tkc_var_get(tk, app->var_status));
        h.yesno = TKC_MSG_YES;
        click(tk, b.win, "TButton", "Restore Selected Backup");
        CHECK_INT_EQ(h.errors, 1);
        CHECK(h.error && strstr(h.error, "FileNotFoundError: Backup files missing: "));
        h.errors = 0;
        check_file(dir, "data/char_00.c", "new\n", 4);
        CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);
        CHECK_INT_EQ(h.msgs.n, 1);
        CHECK(exists(tk, b.win));
        click(tk, b.win, "TButton", "Close");
        CHECK(app->dialogs == NULL);
        free(status);
    }
    backup_win_free(&b);
    if (app) close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* shared editor: a restore stopped before it writes or reloads */
static void test_a_window_destroyed_during_the_question_restores_nothing(void)
{
    char *dir = NULL;
    int errors;
    Hooks h;
    BackupWin b = {0};
    App *app = restore_fixture("gone", &dir, &h, &errors, &b);
    if (app && b.tree) {
        Tkc *tk = app->tk;
        size_t before = count_backups(app);
        h.yesno = TKC_MSG_YES;
        h.kill = b.win;
        click(tk, b.win, "TButton", "Restore Selected Backup");
        CHECK(!exists(tk, b.win));
        CHECK(app->dialogs == NULL);
        check_file(dir, "data/char_00.c", "new\n", 4);
        CHECK_INT_EQ(count_backups(app), before);
        CHECK_INT_EQ(h.msgs.n, 1);
    }
    backup_win_free(&b);
    if (app) close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* ---- tests: git ---- */

static void test_get_diff_for_checked_files(void)
{
    char *dir = mini_repo("diff");
    if (!dir) return;
    put(dir, "data/char_00.c", "int a = 2; /* unstaged */\n");
    put(dir, "notes.txt", "notes\nstaged line\n");
    GIT_WRITE(dir, "add", "notes.txt");
    StrBuf big;
    sb_init(&big);
    for (int i = 0; i < 3000; i++) sb_printf(&big, "long line number %05d\n", i);
    put(dir, "big.txt", big.s);
    sb_free(&big);
    put(dir, "extra.txt", "untracked\n");

    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    GitWin g = open_git(app);
    if (!git_win_ok(&g)) goto done;
    check_dialog(tk, g.win);

    CHECK_STR_EQ(R(g.combo, "cget", "-state"), "readonly");
    CHECK_STR_EQ(R(g.combo, "cget", "-width"), "44");
    CHECK_STR_EQ(R(g.text, "cget", "-wrap"), "none");
    CHECK_STR_EQ(R(g.text, "cget", "-font"), "Consolas 9");
    CHECK_STR_EQ(R(g.text, "cget", "-state"), "normal");
    char *pane = find(tk, g.win, "TPanedwindow", NULL, NULL);
    CHECK(pane != NULL);
    if (pane) {
        CHECK_STR_EQ(R(pane, "cget", "-orient"), "horizontal");
        TKC(tk, pane, "panes");
        StrList panes = tkc_result_list(tk);
        CHECK_INT_EQ(panes.n, 2);
        if (panes.n == 2) {
            CHECK_STR_EQ(R(panes.v[0], "cget", "-text"), "Files to Include");
            CHECK_STR_EQ(R(panes.v[1], "cget", "-text"), "Diff Preview");
            CHECK_STR_EQ(R(pane, "pane", panes.v[0], "-weight"), "1");
            CHECK_STR_EQ(R(pane, "pane", panes.v[1], "-weight"), "2");
        }
        strlist_free(&panes);
        free(pane);
    }

    /* the presets are the library's groups, after "All Modified Files"; the first group is on */
    BackupGitStatusList st = {0};
    BackupGitGroupList groups = {0};
    BackupGitErr err = {0};
    BackupGitCharId cid = {true, 0};
    CHECK(backup_git_get_status(dir, &st, &err));
    backup_git_suggest_commit_groups(&st, cid, &groups);
    CHECK_INT_EQ(g.checks.n, st.n);
    for (size_t i = 0; i < st.n && i < g.checks.n; i++) {
        char *mark = util_py_strip(st.v[i].st);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "[%s] %s", *mark ? mark : "M", st.v[i].path);
        CHECK_STR_EQ(R(g.checks.v[i], "cget", "-text"), text.s);
        sb_free(&text);
        free(mark);
    }
    R(g.combo, "cget", "-values");
    StrList names = tkc_result_list(tk);
    CHECK_INT_EQ(names.n, groups.n + 1);
    if (names.n) CHECK_STR_EQ(names.v[0], "All Modified Files");
    for (size_t i = 0; i < groups.n && i + 1 < names.n; i++) {
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "%s (%zu files)", groups.v[i].title, groups.v[i].paths.n);
        CHECK_STR_EQ(names.v[i + 1], text.s);
        sb_free(&text);
    }
    CHECK(groups.n >= 2);
    if (names.n > 1) CHECK_STR_EQ(R(g.combo, "get"), names.v[1]);
    strlist_free(&names);
    backup_git_group_list_free(&groups);
    backup_git_status_list_free(&st);
    backup_git_err_free(&err);

    const char *a = check_of(tk, &g, "data/char_00.c");
    CHECK(a && is_checked(tk, a));
    check_message(tk, &g, "pl00 (Ryu): update move data and hitboxes");
    char *want = LIB_DIFF(dir, "data/char_00.c");
    CHECK(strstr(want, "+int a = 2; /* unstaged */") != NULL);
    check_preview(tk, &g, want);
    free(want);
    char *shown = preview_of(tk, &g);
    CHECK(!strstr(shown, "staged line") && !strstr(shown, "long line number"));
    free(shown);

    /* none checked */
    check_only(tk, &g, (const char *const[]){NULL});
    check_preview(tk, &g, "(Select files on the left to inspect diff)");

    /* staged only: the library falls back to the staged diff */
    CHECK_ONLY(tk, &g, "notes.txt");
    want = LIB_DIFF(dir, "notes.txt");
    CHECK(strstr(want, "+staged line") != NULL);
    check_preview(tk, &g, want);
    free(want);

    /* untracked only: no diff */
    CHECK_ONLY(tk, &g, "extra.txt");
    check_preview(tk, &g, "(New untracked files or binary changes)");

    /* more than 40000 characters */
    CHECK_ONLY(tk, &g, "big.txt");
    shown = preview_of(tk, &g);
    static const char marker[] = "\n... [diff truncated for preview] ...\n";
    size_t len = strlen(shown), mlen = strlen(marker);
    CHECK_INT_EQ(len, 40000 + mlen);
    CHECK(len > mlen && !strcmp(shown + len - mlen, marker));
    free(shown);

    /* the presets: all files and the editor's message, then a group's files and its message */
    pick_preset(tk, &g, 0);
    for (size_t i = 0; i < g.checks.n; i++) CHECK(is_checked(tk, g.checks.v[i]));
    check_message(tk, &g, "pl00 (Ryu): update move properties and hitboxes");
    want = LIB_DIFF(dir, "big.txt", "data/char_00.c", "notes.txt", "extra.txt");
    CHECK_INT_EQ(strlen(want), 40000 + strlen(marker)); /* big.txt sorts first and fills the cut */
    check_preview(tk, &g, want);
    free(want);
    set_message(tk, &g, "typed");
    pick_preset(tk, &g, 1);
    check_message(tk, &g, "pl00 (Ryu): update move data and hitboxes");
    for (size_t i = 0; i < g.checks.n; i++)
        CHECK_INT_EQ(is_checked(tk, g.checks.v[i]), strstr(R(g.checks.v[i], "cget", "-text"), "char_00") != NULL);
    want = LIB_DIFF(dir, "data/char_00.c");
    check_preview(tk, &g, want);
    free(want);
    /* the changes saved since the last commit make the message, the whole list its body (app_changes.c) */
    {
        char *changes = util_path_join(test_tmp(), "dialog_changes");
        char *file = util_path_join(changes, "char_00.txt");
        util_mkdirs(changes);
        static const char records[] =
            "attack row 0x01\tHitstop\t3\t5\tattack row 0x01: Hitstop 3 to 5\n"
            "attack row 0x02\tDamage on Hit\t10\t12\tattack row 0x02: Damage on Hit 10 to 12\n";
        CHECK(util_write_bytes(file, records, strlen(records)));
        app_changes_set_dir(app, changes);
        pick_preset(tk, &g, 0);
        check_message(tk, &g, "pl00 (Ryu): attack row 0x01: Hitstop 3 to 5; and 1 more");
        app_changes_set_dir(app, NULL);
        pick_preset(tk, &g, 0);
        check_message(tk, &g, "pl00 (Ryu): update move properties and hitboxes");
        DeleteFileA(file);
        RemoveDirectoryA(changes);
        free(file);
        free(changes);
    }
    /* a check button leaves the message as it is */
    set_message(tk, &g, "typed");
    CHECK_ONLY(tk, &g, "notes.txt");
    check_message(tk, &g, "typed");
    CHECK_INT_EQ(h.msgs.n, 0);
    click(tk, g.win, "TButton", "Cancel");
done:
    git_win_free(&g);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* the first n characters of UTF-8 text */
static void cut_chars(char *s, size_t n)
{
    size_t chars = 0;
    for (char *p = s; *p; p++)
        if (((unsigned char)*p & 0xC0) != 0x80 && chars++ == n) {
            *p = '\0';
            return;
        }
}

static char *recent_label(Tkc *tk, const char *win)
{
    char *w = find(tk, win, "TLabel", "-style", "Muted.TLabel");
    CHECK(w != NULL);
    char *text = util_xstrdup(w ? R(w, "cget", "-text") : "");
    free(w);
    return text;
}

static void test_get_recent_commits_limits_and_empty_history(void)
{
    char *dir = fixture("recent");
    put(dir, "a.txt", "a\n");
    if (!git_init(dir)) {
        free(dir);
        return;
    }
    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        return;
    }
    Tkc *tk = app->tk;

    /* no history */
    GitWin g = open_git(app);
    if (git_win_ok(&g)) {
        char *label = recent_label(tk, g.win);
        CHECK_STR_EQ(label, "Recent: ");
        free(label);
        click(tk, g.win, "TButton", "Cancel");
    }
    git_win_free(&g);

    /* four commits, then a clean tree: the newest three, cut to 95 characters */
    static const char *const subjects[] = {
        "first commit, which the limit of three leaves out",
        "second commit with a subject long enough to be cut off in the label",
        "third commit \xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9\xc3\xa9", /* U+00E9 */
        "fourth"};
    for (int i = 0; i < 4; i++) {
        char line[8];
        snprintf(line, sizeof line, "%d\n", i);
        put(dir, "a.txt", line);
        GIT_WRITE(dir, "add", "a.txt");
        GIT_WRITE(dir, "commit", "-q", "-m", subjects[i]);
    }
    g = open_git(app);
    if (git_win_ok(&g)) {
        StrList log = {0};
        BackupGitErr err = {0};
        CHECK(backup_git_get_recent_commits(dir, 3, &log, &err));
        CHECK_INT_EQ(log.n, 3);
        StrBuf all;
        sb_init(&all);
        sb_puts(&all, "Recent: ");
        for (size_t i = 0; i < log.n; i++) sb_printf(&all, "%s%s", i ? " | " : "", log.v[i]);
        CHECK(strstr(all.s, "fourth | ") && !strstr(all.s, "first commit"));
        CHECK(strlen(all.s) > 100);
        cut_chars(all.s, 95);
        char *label = recent_label(tk, g.win);
        CHECK_STR_EQ(label, all.s);
        CHECK_INT_EQ(atoi(R("string", "length", label)), 95);
        free(label);
        sb_free(&all);
        strlist_free(&log);
        backup_git_err_free(&err);

        /* a clean tree: the controls are there, the preview is empty */
        CHECK_INT_EQ(g.checks.n, 0);
        CHECK_STR_EQ(R(g.combo, "get"), "All Modified Files");
        check_message(tk, &g, "(Working tree clean - no changes to commit)");
        check_preview(tk, &g, "");
        click(tk, g.win, "TButton", "Commit Selected Files");
        CHECK_INT_EQ(h.msgs.n, 1);
        check_msg(&h, 0, TKC_MSG_ERROR, g.win, "Git Commit Failed", "No files selected for commit.");
        click(tk, g.win, "TButton", "Cancel");
    }
    git_win_free(&g);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

static void test_commit_files_uses_only_selected_paths(void)
{
    char *dir = mini_repo("commit");
    if (!dir) return;
    put(dir, "data/char_00.c", "int a = 2;\n");
    put(dir, "notes.txt", "notes\nstaged\n");
    GIT_WRITE(dir, "add", "notes.txt");
    put(dir, "big.txt", "big\nunstaged\n");
    char *head = GIT_TEXT(dir, "rev-parse", "HEAD");

    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        free(head);
        return;
    }
    Tkc *tk = app->tk;
    if (proven_scratch(app->repo_root)) menu_invoke(app, "git");
    char *probe = window(tk, GIT_TITLE);
    CHECK(probe != NULL);
    if (probe) tkc_destroy(tk, probe);
    free(probe);
    GitWin g = open_git(app);
    if (!git_win_ok(&g)) goto done;
    char *status = util_xstrdup(tkc_var_get(tk, app->var_status));

    check_only(tk, &g, (const char *const[]){NULL});
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 0, TKC_MSG_ERROR, g.win, "Git Commit Failed", "No files selected for commit.");

    CHECK_ONLY(tk, &g, "data/char_00.c");
    set_message(tk, &g, "  \t ");
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 1, TKC_MSG_ERROR, g.win, "Git Commit Failed", "Commit message cannot be empty.");

    /* git's own refusal: a locked index */
    set_message(tk, &g, "  commit a only  ");
    put(dir, ".git/index.lock", "");
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 2, TKC_MSG_ERROR, g.win, "Git Commit Failed", NULL);
    CHECK(h.msgs.n > 2 && strstr(h.msgs.v[2].text, "index.lock"));
    char *lock = cat(dir, ".git/index.lock");
    CHECK(DeleteFileA(lock));
    free(lock);
    CHECK(exists(tk, g.win));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), status);
    CHECK_GIT(dir, head, "rev-parse", "HEAD");
    CHECK_INT_EQ(h.msgs.n, 3);
    free(status);

    msgs_clear(&h);
    if (!proven_scratch(app->repo_root)) goto done;
    click(tk, g.win, "TButton", "Commit Selected Files");
    CHECK_INT_EQ(h.msgs.n, 1);
    check_msg(&h, 0, TKC_MSG_INFO, g.win, "Git Commit", NULL);
    CHECK(h.msgs.n && strstr(h.msgs.v[0].text, "commit a only"));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_status), "Git commit created:   commit a only  ");
    CHECK(!exists(tk, g.win));
    CHECK(app->dialogs == NULL);
    CHECK_GIT(dir, "commit a only\n", "log", "-1", "--format=%s");
    CHECK_GIT(dir, "data/char_00.c\n", "show", "--format=", "--name-only", "HEAD");
    CHECK_GIT(dir, "notes.txt\n", "diff", "--cached", "--name-only");
    CHECK_GIT(dir, "big.txt\n", "diff", "--name-only");
done:
    git_win_free(&g);
    free(head);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* The balance document goes with the character's preset while a Save wrote it since the last commit
 * (app->balance_doc_pending, app_balance_doc.c): checked beside data/char_00.c, committed with it, and the mark goes
 * with the commit; without the mark the preset leaves it out. */
static void test_the_balance_document_goes_with_the_characters_preset(void)
{
    char *dir = mini_repo("balance_doc");
    if (!dir) return;
    char *doc = balance_doc_rel_path(dir, "Ryu"); /* docs/balance/capcom/ryu.md */
    put(dir, doc, "# Capcom\n\n## Ryu\n\n- 5HK\n");
    if (!GIT_WRITE(dir, "add", "-A") || !GIT_WRITE(dir, "commit", "-q", "-m", "doc")) {
        remove_tree(dir);
        free(doc);
        free(dir);
        return;
    }
    put(dir, "data/char_00.c", "int a = 3;\n");
    put(dir, doc, "# Capcom\n\n## Ryu\n\n- 5HK\n  - [x] Hitstop 10 to 12 (move editor)\n");
    put(dir, "notes.txt", "notes\nmore\n");

    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        remove_tree(dir);
        free(doc);
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    app->balance_doc_pending = 0;
    GitWin g = open_git(app);
    if (git_win_ok(&g)) { /* no mark: the character's preset is its data alone */
        const char *c = check_of(tk, &g, doc), *data = check_of(tk, &g, "data/char_00.c");
        CHECK(c && !is_checked(tk, c));
        CHECK(data && is_checked(tk, data));
        tkc_destroy(tk, g.win);
    }
    git_win_free(&g);
    app->balance_doc_pending = UINT64_C(1); /* Ryu's, character 0 */
    g = open_git(app);
    if (!git_win_ok(&g)) goto done;
    {
        const char *c = check_of(tk, &g, doc), *data = check_of(tk, &g, "data/char_00.c");
        const char *notes = check_of(tk, &g, "notes.txt");
        CHECK(c && is_checked(tk, c));
        CHECK(data && is_checked(tk, data));
        CHECK(notes && !is_checked(tk, notes));
    }
    set_message(tk, &g, "pl00 (Ryu): hitstop");
    if (!proven_scratch(app->repo_root)) goto done;
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 0, TKC_MSG_INFO, g.win, "Git Commit", NULL);
    StrBuf want;
    sb_init(&want);
    sb_printf(&want, "data/char_00.c\n%s\n", doc);
    char *got = GIT_TEXT(dir, "show", "--format=", "--name-only", "HEAD");
    CHECK_STR_EQ(got ? got : "", want.s);
    free(got);
    sb_free(&want);
    CHECK(!app->balance_doc_pending);
    git_win_free(&g);
    /* a new character's file: the README line a Save added goes into the same commit */
    put(dir, "data/char_00.c", "int a = 4;\n");
    put(dir, doc, "# Capcom\n\n## Ryu\n\n- 5HK\n  - [x] Hitstop 10 to 14 (move editor)\n");
    put(dir, BALANCE_DOC_LIST, "- Capcom\n  - [Ryu](capcom/ryu.md)\n");
    app->balance_list_pending = 0;
    app->balance_doc_pending = UINT64_C(1);
    g = open_git(app);
    if (git_win_ok(&g)) { /* no mark: the README stays out */
        const char *list = check_of(tk, &g, BALANCE_DOC_LIST);
        CHECK(list && !is_checked(tk, list));
        tkc_destroy(tk, g.win);
    }
    git_win_free(&g);
    app->balance_list_pending = UINT64_C(1);
    g = open_git(app);
    if (!git_win_ok(&g)) goto done;
    {
        const char *list = check_of(tk, &g, BALANCE_DOC_LIST);
        CHECK(list && is_checked(tk, list));
    }
    set_message(tk, &g, "pl00 (Ryu): hitstop again");
    if (!proven_scratch(app->repo_root)) goto done;
    click(tk, g.win, "TButton", "Commit Selected Files");
    sb_init(&want);
    sb_printf(&want, "data/char_00.c\n%s\n%s\n", BALANCE_DOC_LIST, doc);
    got = GIT_TEXT(dir, "show", "--format=", "--name-only", "HEAD");
    CHECK_STR_EQ(got ? got : "", want.s);
    free(got);
    sb_free(&want);
    CHECK(!app->balance_doc_pending && !app->balance_list_pending);
done:
    app->balance_doc_pending = 0;
    app->balance_list_pending = 0;
    git_win_free(&g);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(doc);
    free(dir);
}

static void test_versioned_commit_requires_kind_and_tags(void)
{
    char *dir = mini_repo("versioned_commit");
    if (!dir) return;
    put(dir, "VERSION", "v0.2.3.4.5\n");
    CHECK(GIT_WRITE(dir, "add", "VERSION"));
    CHECK(GIT_WRITE(dir, "commit", "-q", "-m", "seed VERSION", "--", "VERSION"));
    put(dir, "data/char_00.c", "int a = 5;\n");
    put(dir, "notes.txt", "staged elsewhere\n");
    CHECK(GIT_WRITE(dir, "add", "notes.txt"));
    char *head = GIT_TEXT(dir, "rev-parse", "HEAD");
    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(head);
        remove_tree(dir);
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    GitWin g = open_git(app);
    StrList combos = {0};
    char *bump = NULL;
    if (!git_win_ok(&g)) goto done;
    find_all(tk, g.win, "TCombobox", &combos);
    for (size_t i = 0; i < combos.n; i++) {
        if (!strcmp(R(combos.v[i], "cget", "-values"), "roadmap major minor fix"))
            bump = util_xstrdup(combos.v[i]);
    }
    CHECK(bump != NULL);
    if (!bump) goto done;
    CHECK_STR_EQ(R(bump, "get"), "");
    CHECK_STR_EQ(R(bump, "cget", "-state"), "readonly");
    CHECK_ONLY(tk, &g, "data/char_00.c");
    set_message(tk, &g, "fix character");
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 0, TKC_MSG_ERROR, g.win, "Git Commit Failed", "Select a version bump kind before committing.");
    CHECK_GIT(dir, head, "rev-parse", "HEAD");
    CHECK_GIT(dir, "v0.2.3.4.5\n", "show", "HEAD:VERSION");
    CHECK_GIT(dir, "notes.txt\n", "diff", "--cached", "--name-only");
    CHECK(exists(tk, g.win));
    TKC(tk, bump, "set", "fix");

    /* A colliding tag must refuse before changing VERSION or the index. */
    CHECK(GIT_WRITE(dir, "tag", "v0.2.3.4.6"));
    msgs_clear(&h);
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 0, TKC_MSG_ERROR, g.win, "Git Commit Failed", NULL);
    CHECK(h.msgs.n && strstr(h.msgs.v[0].text, "already exists"));
    CHECK_GIT(dir, head, "rev-parse", "HEAD");
    CHECK_GIT(dir, "notes.txt\n", "diff", "--cached", "--name-only");
    CHECK_GIT(dir, "", "diff", "--name-only", "--", "VERSION");
    CHECK(GIT_WRITE(dir, "tag", "-d", "v0.2.3.4.6"));

    msgs_clear(&h);
    click(tk, g.win, "TButton", "Commit Selected Files");
    check_msg(&h, 0, TKC_MSG_INFO, g.win, "Git Commit", NULL);
    CHECK(h.msgs.n && strstr(h.msgs.v[0].text, "created tag v0.2.3.4.6"));
    CHECK(!exists(tk, g.win));
    CHECK_GIT(dir, "v0.2.3.4.6 fix character\n", "log", "-1", "--format=%s");
    CHECK_GIT(dir, "VERSION\ndata/char_00.c\n", "show", "--format=", "--name-only", "HEAD");
    CHECK_GIT(dir, "v0.2.3.4.6\n", "show", "HEAD:VERSION");
    CHECK_GIT(dir, "notes.txt\n", "diff", "--cached", "--name-only");
    char *new_head = GIT_TEXT(dir, "rev-parse", "HEAD");
    CHECK_GIT(dir, new_head, "rev-parse", "refs/tags/v0.2.3.4.6");
    free(new_head);
done:
    free(bump);
    strlist_free(&combos);
    git_win_free(&g);
    free(head);
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

static void test_a_folder_that_is_no_repository_opens_no_window(void)
{
    char *dir = fixture("plain");
    CHECK(no_repository_at(dir));
    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (app) {
        Tkc *tk = app->tk;
        menu_invoke(app, "git");
        CHECK_INT_EQ(h.msgs.n, 1);
        char *norm = backup_git_path_norm(dir);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "Not a git repository: %s", norm);
        check_msg(&h, 0, TKC_MSG_ERROR, ".", "Git", text.s);
        sb_free(&text);
        free(norm);
        char *win = window(tk, GIT_TITLE);
        CHECK(win == NULL);
        free(win);
        CHECK(app->dialogs == NULL);
        close_app(app, &h, &errors);
    }
    remove_tree(dir);
    free(dir);
}

/* ---- tests: what a window leaves behind ---- */

typedef struct {
    size_t vars, commands, scrollers;
} Held;

static Held held(App *app)
{
    Tkc *tk = app->tk;
    tkc_update(tk); /* commands deleted inside a callback go at idle */
    Held n = {0};
    R("info", "vars", "::mv::backup_*");
    n.vars = list_len(tk);
    R("info", "vars", "::mv::git_*");
    n.vars += list_len(tk);
    R("info", "commands", "::mv::cmd*");
    n.commands = list_len(tk);
    n.scrollers = app->scrollers.n;
    return n;
}

static void check_released(App *app, const char *win, Held before)
{
    Held now = held(app);
    CHECK(!exists(app->tk, win));
    CHECK(app->dialogs == NULL);
    CHECK_INT_EQ(now.vars, before.vars);
    CHECK_INT_EQ(now.commands, before.commands);
    CHECK_INT_EQ(now.scrollers, before.scrollers);
    Tkc *tk = app->tk;
    CHECK_STR_EQ(R("grab", "current"), "");
}

/* by its Close or Cancel button, by the window manager's close, and by a plain destroy */
static void close_by(App *app, const char *win, const char *button, int how)
{
    Tkc *tk = app->tk;
    if (how == 0) click(tk, win, "TButton", button);
    else if (how == 1) {
        char *cmd = util_xstrdup(R("wm", "protocol", win, "WM_DELETE_WINDOW"));
        CHECK(*cmd != '\0');
        if (*cmd) TKC(tk, cmd);
        free(cmd);
    } else TKC(tk, "destroy", win);
}

/* shared editor: what a window leaves is counted from what the editor holds when the test starts, and the theme the
 * test ends on goes back to the editor's own (follow) */
static void test_a_closed_window_leaves_nothing_and_opens_again(void)
{
    char *dir = mini_repo("close");
    if (!dir) return;
    put(dir, "notes.txt", "changed\n");
    int errors;
    Hooks h;
    App *app = open_shared_at(dir, &h, &errors);
    if (!app) {
        free(dir);
        return;
    }
    Tkc *tk = app->tk;
    Held before = held(app);
    for (int how = 0; how < 3; how++) {
        BackupWin b = open_backups(app);
        if (b.tree) {
            CHECK(app->dialogs != NULL);
            CHECK(held(app).vars > before.vars);
            check_rows(app, b.tree, true);
            close_by(app, b.win, "Close", how);
            /* a plain destroy leaves the commands to tkc_free, as for every widget of the editor */
            Held base = before;
            if (how == 2) base.commands = held(app).commands;
            check_released(app, b.win, base);
            before = held(app);
        }
        backup_win_free(&b);
        GitWin g = open_git(app);
        if (git_win_ok(&g)) {
            Held open = held(app);
            CHECK(open.vars > before.vars);
            CHECK_INT_EQ(open.scrollers, before.scrollers + 1);
            /* a theme change reaches the file list of the open window */
            app_set_theme(app, "light");
            app_set_theme(app, "dark");
            CHECK_ONLY(tk, &g, "notes.txt");
            char *want = LIB_DIFF(dir, "notes.txt");
            check_preview(tk, &g, want);
            free(want);
            close_by(app, g.win, "Cancel", how);
            Held base = before;
            if (how == 2) base.commands = held(app).commands;
            check_released(app, g.win, base);
            app_set_theme(app, "light"); /* the closed window's list is not touched */
            before = held(app);
        }
        git_win_free(&g);
    }
    CHECK_INT_EQ(h.msgs.n, 0);
    app_set_theme(app, "follow"); /* the shared editor's own mode, while this test's hooks still listen */
    close_app(app, &h, &errors);
    remove_tree(dir);
    free(dir);
}

/* the two windows open, then the app is torn down: by app_free with the windows alive, or after the root is gone */
/* private editor: it is about app_free and tkc_free with the windows open */
static void test_open_windows_survive_the_teardown(void)
{
    char *dir = mini_repo("teardown");
    if (!dir) return;
    put(dir, "notes.txt", "changed\n");
    for (int root_first = 0; root_first < 2; root_first++) {
        int errors;
        Hooks h;
        App *app = open_at(dir, &h, &errors);
        if (!app) break;
        Tkc *tk = app->tk;
        size_t scrollers = app->scrollers.n;
        app_open_backup_dialog(app);
        GitWin g = open_git(app);
        git_win_free(&g);
        CHECK(app->dialogs != NULL);
        if (root_first) {
            tkc_destroy(tk, ".");
            CHECK(app->dialogs == NULL);
            /* the git window's list is out again; the Character workspace's pane leaves the list with the root too */
            CHECK(app->scrollers.n <= scrollers);
            tkc_free(tk);
            app_free(app);
        } else {
            app_free(app);
            tkc_free(tk);
        }
        CHECK_INT_EQ(errors + h.errors, 0);
        msgs_clear(&h);
        free(h.error);
    }
    remove_tree(dir);
    free(dir);
}

/* ---- tests: the theme ---- */

/* The window's own background and, where it has a file list, the list's pane: the theme's bg, which is what the
 * editor's other scrolling panes have. */
static void check_window_colours(App *app, const char *win, const char *pane, const char *bg)
{
    Tkc *tk = app->tk;
    tkc_update(tk);
    CHECK_STR_EQ(R(win, "cget", "-background"), bg);
    if (!pane) return;
    CHECK_STR_EQ(R(pane, "cget", "-background"), bg);
    CHECK(app->scrollers.n > 1);
    CHECK_STR_EQ(R(scrollable_frame_canvas(app->scrollers.v[0]), "cget", "-background"), bg);
}

static struct {
    uintptr_t hwnd;
    bool dark;
} dwm[64]; /* what the fake of the DWM call was asked */
static size_t dwm_n;

static bool fake_dwm(uintptr_t hwnd, bool dark)
{
    if (dwm_n < sizeof dwm / sizeof *dwm) {
        dwm[dwm_n].hwnd = hwnd;
        dwm[dwm_n].dark = dark;
        dwm_n++;
    }
    return true;
}

/* since dwm_n was set to 0, the window's title bar was asked for, last with the theme of now */
static void check_title_bar(Tkc *tk, const char *win, bool want)
{
    uintptr_t hwnd = (uintptr_t)strtoull(R("wm", "frame", win), NULL, 16);
    int calls = 0;
    bool dark = !want;
    for (size_t i = 0; i < dwm_n; i++) {
        if (dwm[i].hwnd != hwnd) continue;
        dark = dwm[i].dark;
        calls++;
    }
    CHECK(calls > 0);
    CHECK_INT_EQ(dark, want);
}

/* opened in each theme, changed to the other and back while open */
static void check_follows_the_theme(App *app, bool git)
{
    static const char *const modes[2] = {"dark", "light"};
    for (int first = 0; first < 2; first++) {
        app_set_theme(app, modes[first]);
        dwm_n = 0; /* a destroyed window's frame handle may come again */
        BackupWin b = {0};
        GitWin g = {0};
        char *pane = NULL;
        const char *win = NULL;
        if (git) {
            g = open_git(app);
            if (git_win_ok(&g)) {
                win = g.win;
                pane = find(app->tk, g.win, "Canvas", NULL, NULL);
                CHECK(pane != NULL);
            }
        } else {
            b = open_backups(app);
            win = b.win;
        }
        for (int step = 0; win && step < 3; step++) {
            const char *mode = modes[(first + step) % 2];
            if (step) {
                dwm_n = 0;
                app_set_theme(app, mode);
            }
            check_title_bar(app->tk, win, !strcmp(mode, "dark"));
            check_window_colours(app, win, pane, strcmp(mode, "dark") ? theme_light("bg") : theme_dark("bg"));
        }
        if (win) tkc_destroy(app->tk, win);
        free(pane);
        git_win_free(&g);
        backup_win_free(&b);
    }
}

/* shared editor: it changes the theme, which goes back to the editor's own (follow) under the fake DWM call, and the
 * DWM call, which goes back once the editor is given back */
static void test_the_dialogs_follow_the_theme(void)
{
    char *dir = mini_repo("theme");
    if (!dir) return;
    put(dir, "notes.txt", "changed\n");
    int errors;
    Hooks h;
    theme_dwm_call = fake_dwm;
    App *app = open_shared_at(dir, &h, &errors);
    if (app) {
        check_follows_the_theme(app, false);
        check_follows_the_theme(app, true);
        CHECK_INT_EQ(h.msgs.n, 0);
        app_set_theme(app, "follow");
        close_app(app, &h, &errors);
    }
    theme_dwm_call = NULL;
    remove_tree(dir);
    free(dir);
}

/* ---- the suite ---- */

/* name in UTF-8; NULL value: unset */
static void set_var(const char *name, const char *value)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, name, -1, NULL, 0);
    wchar_t *wname = util_xcalloc((size_t)n + 1, sizeof *wname), *wvalue = NULL;
    MultiByteToWideChar(CP_UTF8, 0, name, -1, wname, n);
    if (value) {
        int m = MultiByteToWideChar(CP_UTF8, 0, value, -1, NULL, 0);
        wvalue = util_xcalloc((size_t)m + 1, sizeof *wvalue);
        MultiByteToWideChar(CP_UTF8, 0, value, -1, wvalue, m);
    }
    BOOL set = SetEnvironmentVariableW(wname, wvalue);
    if (value) CHECK(set);
    free(wname);
    free(wvalue);
}

/* unsets every GIT_* variable; removed (when not NULL) gets their "NAME=value" entries */
static void unset_git_vars(StrList *removed)
{
    StrList env = proc_env_current();
    for (size_t i = 0; i < env.n; i++) {
        const char *equals = strchr(env.v[i], '=');
        if (_strnicmp(env.v[i], "GIT_", 4) || !equals) continue;
        if (removed) strlist_push(removed, env.v[i]);
        char *name = util_xstrdup(env.v[i]);
        name[equals - env.v[i]] = '\0';
        set_var(name, NULL);
        free(name);
    }
    strlist_free(&env);
}

static void restore_git_vars(const StrList *saved)
{
    unset_git_vars(NULL);
    for (size_t i = 0; i < saved->n; i++) {
        char *name = util_xstrdup(saved->v[i]);
        char *equals = strchr(name, '=');
        *equals = '\0';
        set_var(name, equals + 1);
        free(name);
    }
}

/* remove_tree, as test_app_save's: a junction in the tree is removed as a link, and what it points at is kept */
static void test_remove_tree_never_enters_a_junction(void)
{
    char *target = cat(scratch_base, "junction_target"), *tree = cat(scratch_base, "junction_tree");
    char *keep = cat(target, "keep.txt"), *link = cat(tree, "link");
    remove_tree(tree);
    CHECK(util_mkdirs(target));
    CHECK(util_mkdirs(tree));
    CHECK(util_write_bytes(keep, "keep\n", 5));
    size_t need = strlen(link) + strlen(target) + 32;
    char *cmd = malloc(need);
    CHECK(cmd != NULL);
    if (!cmd) return;
    snprintf(cmd, need, "cmd.exe /c mklink /J \"%s\" \"%s\"", link, target);
    STARTUPINFOA si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi;
    bool made = CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (made) {
        WaitForSingleObject(pi.hProcess, 10000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    DWORD attr = GetFileAttributesA(link);
    CHECK(made && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT));
    remove_tree(tree);
    CHECK(GetFileAttributesA(tree) == INVALID_FILE_ATTRIBUTES); /* the tree and its link are gone */
    char *kept = util_read_text(keep);
    CHECK(kept && !strcmp(kept, "keep\n")); /* what the link pointed at is not */
    free(kept);
    remove_tree(target);
    free(cmd);
    free(target);
    free(tree);
    free(keep);
    free(link);
}

void suite_app_dialogs(void)
{
    scratch_base = cat(test_tmp(), "app_dialogs");
    remove_tree(scratch_base);
    CHECK(util_mkdirs(scratch_base));
    char *config = cat(scratch_base, "gitconfig");
    CHECK(util_write_bytes(config, "", 0));
    no_template = cat(scratch_base, "no_template");
    CHECK(util_mkdirs(no_template));
    no_hooks = cat(scratch_base, "no_hooks");
    CHECK(util_mkdirs(no_hooks));

    StrList inherited = {0};
    unset_git_vars(&inherited);
    set_var("GIT_CEILING_DIRECTORIES", test_tmp());
    set_var("GIT_CONFIG_NOSYSTEM", "1");
    set_var("GIT_CONFIG_GLOBAL", config);

    char *probe = cat(scratch_base, "probe");
    CHECK(util_mkdirs(probe));
    bool fenced = no_repository_at(probe);
    CHECK(fenced);
    remove_tree(probe);
    free(probe);

    if (fenced && test_part_has(0)) {
        /* part 1: the tests on the shared editor */
        test_backup_window_filter_rows_and_empty_selection();
        test_get_diff_for_checked_files();
        test_get_recent_commits_limits_and_empty_history();
        test_commit_files_uses_only_selected_paths();
        test_the_balance_document_goes_with_the_characters_preset();
        test_versioned_commit_requires_kind_and_tags();
        test_a_folder_that_is_no_repository_opens_no_window();
        app_test_shared_close();
    }
    if (fenced && test_part_has(1)) {
        /* part 2: the restore that reloads from its fixture (a private editor), then on the shared editor the three
         * other restores and the two tests that change the theme and put it back, then the teardown (private editors) */
        test_05_backup_restore_and_git_helpers();
        test_a_restore_that_cannot_reload_claims_no_success();
        test_a_restore_that_fails_takes_the_callback_error_path();
        test_a_window_destroyed_during_the_question_restores_nothing();
        test_a_closed_window_leaves_nothing_and_opens_again();
        test_the_dialogs_follow_the_theme();
        app_test_shared_close();
        test_open_windows_survive_the_teardown();
    }
    if (!fenced) fprintf(stderr, "app_dialogs: git reaches a repository above %s: no git test run\n", scratch_base);

    if (test_part_has(1)) test_remove_tree_never_enters_a_junction();
    restore_git_vars(&inherited);
    strlist_free(&inherited);
    remove_tree(scratch_base);
    free(tmpl_empty_git);
    free(tmpl_mini_repo);
    free(config);
    free(no_template);
    free(no_hooks);
    free(scratch_base);
    tmpl_empty_git = tmpl_mini_repo = no_template = no_hooks = scratch_base = NULL;
}
