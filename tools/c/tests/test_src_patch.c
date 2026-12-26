/* Tests of lib/src_patch (tools/move_editor/src_patch.py) and of move_catalog's override files: the 47 cases of
 * tools/move_editor/test_src_patch.py, with the Python's literals.
 *
 * Every case patches a copy of the source files it needs under <build>/test_tmp/src_patch/<case> and reads the result
 * back with frame_data_parse_assist_details / frame_data_extract_timer_durations. The real src/ and move_overrides/ are
 * only read. The copy also holds every include/plXX_def.h of the real tree: the Python's parse_assist_details reads the
 * move names from the headers of the tree its own file is in, the C's from the root it is given (frame_data.h,
 * move_names), so the copy gives the C the headers the Python reads. The one sub-check left in Python:
 * test_bad_data_touches_nothing's second call, save_overrides(0x22, {"x": {1, 2}}), whose set has no JSON (PyJson)
 * form. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "code_timing.h"
#include "frame_data.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "pyre.h"
#include "src_patch.h"
#include "test.h"
#include "util.h"

void suite_src_patch(void);

#define NAME SRC_PATCH_SLOT_NAME
#define IDX SRC_PATCH_SLOT_INDEX
#define NONE SRC_PATCH_NONE
#define INT SRC_PATCH_INT

static const char *const ASSIST_SUPPORT[] = {"chrdef.c", "sel_light.c", "sel_label.c", NULL};

static char *root;      /* the case's temporary repo, as pathlib prints it */
static StrList W;       /* the files a writer wrote */
static SrcPatchErr E;   /* its error */

/* ---- files ---- */

static void rm_tree(const char *dir)
{
    char pat[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            char sub[MAX_PATH * 2];
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) rm_tree(sub);
            else {
                SetFileAttributesA(sub, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(sub);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* setUp: a new empty folder for the case, and the readers' caches dropped */
static void set_up(const char *name)
{
    char *base = backup_git_path_join(test_tmp(), "src_patch");
    free(root);
    root = backup_git_path_join(base, name);
    free(base);
    rm_tree(root);
    if (!util_mkdirs(root)) util_die("cannot create %s", root);
    frame_data_clear_source_caches();
}

static char *join3(const char *a, const char *b, const char *c)
{
    char *p = backup_git_path_join(a, b), *q = backup_git_path_join(p, c);
    free(p);
    return q;
}

static char *src(const char *name)
{
    return join3(root, "src", name);
}

static unsigned char *read_all(const char *path, size_t *len)
{
    unsigned char *b = util_read_bytes(path, len);
    if (!b) util_die("cannot read %s", path);
    return b;
}

static void put_bytes(const char *path, const void *data, size_t len)
{
    if (!util_write_bytes(path, data, len)) util_die("cannot write %s", path);
}

static void copy_file(const char *from, const char *to)
{
    size_t n;
    unsigned char *b = read_all(from, &n);
    put_bytes(to, b, n);
    free(b);
}

/* copy_repo: src/s_plXX.c and include/plXX_def.h of chars, plus files (NULL-terminated; NULL is ASSIST_SUPPORT) */
static void repo(const int *chars, size_t n, const char *const *files)
{
    char *sd = backup_git_path_join(root, "src"), *id = backup_git_path_join(root, "include");
    char *real_inc = backup_git_path_join(test_root(), "include"), *probe = backup_git_path_join(id, "pl00_def.h");
    util_mkdirs(sd);
    util_mkdirs(id);
    if (!util_file_exists(probe)) {
        StrList hs = util_list_dir(real_inc, "pl??_def.h");
        for (size_t i = 0; i < hs.n; i++) {
            char *from = backup_git_path_join(real_inc, hs.v[i]), *to = backup_git_path_join(id, hs.v[i]);
            copy_file(from, to);
            free(from);
            free(to);
        }
        strlist_free(&hs);
    }
    free(real_inc);
    free(probe);
    for (size_t i = 0; i < n; i++) {
        char name[32], *from, *to;
        snprintf(name, sizeof name, "s_pl%02x.c", chars[i]);
        from = join3(test_root(), "src", name);
        to = backup_git_path_join(sd, name);
        copy_file(from, to);
        free(from);
        free(to);
        snprintf(name, sizeof name, "pl%02x_def.h", chars[i]);
        from = join3(test_root(), "include", name);
        if (util_file_exists(from)) {
            to = backup_git_path_join(id, name);
            copy_file(from, to);
            free(to);
        }
        free(from);
    }
    for (const char *const *f = files ? files : ASSIST_SUPPORT; *f; f++) {
        char *from = join3(test_root(), "src", *f), *to = backup_git_path_join(sd, *f);
        copy_file(from, to);
        free(from);
        free(to);
    }
    free(sd);
    free(id);
}

static void repo1(int cid)
{
    repo(&cid, 1, NULL);
}

static bool same_bytes(const char *path, const unsigned char *b, size_t n)
{
    size_t m;
    unsigned char *c = read_all(path, &m);
    bool same = m == n && !memcmp(b, c, n);
    free(c);
    return same;
}

static unsigned long long mtime_ns(const char *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &a)) return 0;
    return ((unsigned long long)a.ftLastWriteTime.dwHighDateTime << 32) | a.ftLastWriteTime.dwLowDateTime;
}

/* replace every old with new in the bytes of path */
static void replace_in_file(const char *path, const char *old_s, const char *new_s)
{
    size_t n;
    unsigned char *b = read_all(path, &n);
    char *r = util_replace((char *)b, old_s, new_s);
    put_bytes(path, r, strlen(r));
    free(r);
    free(b);
}

/* changed_lines: the number of lines that differ (the line count must not change) */
static int changed_lines(const char *a, const char *b)
{
    StrList x = util_py_split(a, "\n"), y = util_py_split(b, "\n");
    int n = 0;
    CHECK_INT_EQ(x.n, y.n);
    for (size_t i = 0; i < x.n && i < y.n; i++)
        if (strcmp(x.v[i], y.v[i])) n++;
    strlist_free(&x);
    strlist_free(&y);
    return n;
}

/* the 1-based numbers of the lines that differ */
static IntVec changed_line_numbers(const char *a, const char *b)
{
    StrList x = util_py_split(a, "\n"), y = util_py_split(b, "\n");
    IntVec out = {0};
    for (size_t i = 0; i < x.n && i < y.n; i++)
        if (strcmp(x.v[i], y.v[i])) VEC_PUSH(&out, (int64_t)i + 1);
    strlist_free(&x);
    strlist_free(&y);
    return out;
}

static size_t count_sub(const unsigned char *b, size_t n, const char *sub)
{
    size_t k = strlen(sub), c = 0;
    for (size_t i = 0; i + k <= n; i++)
        if (!memcmp(b + i, sub, k)) c++;
    return c;
}

/* ---- the writers' outcomes ---- */

static void ok_at(const char *file, int line, bool ok)
{
    test_check(file, line, ok, "the writer succeeds");
    if (!ok) printf("    %s: %s\n", E.type ? E.type : "?", E.msg ? E.msg : "");
    src_patch_err_free(&E);
}

/* the call succeeded and wrote exactly path (NULL: nothing) */
static void wrote_at(const char *file, int line, bool ok, const char *path)
{
    ok_at(file, line, ok);
    if (!ok) return;
    if (path) test_check(file, line, W.n == 1 && !strcmp(W.v[0], path), "written == [path]");
    else test_check(file, line, W.n == 0, "written == []");
    if (W.n && (!path || strcmp(W.v[0], path))) printf("    wrote %s\n", W.v[0]);
}

/* assertRaisesRegex(SrcPatchError, pattern) */
static void refused_at(const char *file, int line, bool ok, const char *pattern)
{
    bool hit = false;
    if (!ok && E.type && !strcmp(E.type, "SrcPatchError")) {
        PyReMatch *m = pyre_search(pyre_cached(pattern, 0), E.msg, 0, PYRE_END);
        hit = m != NULL;
        pyre_match_free(m);
    }
    test_check(file, line, hit, pattern);
    if (!hit) printf("    got %s: %s\n", ok ? "success" : E.type, ok ? "" : E.msg);
    src_patch_err_free(&E);
}

#define OK(call) ok_at(__FILE__, __LINE__, (call))
#define WROTE(call, path) wrote_at(__FILE__, __LINE__, (call), (path))
#define REFUSED(call, pattern) refused_at(__FILE__, __LINE__, (call), (pattern))

/* ---- readers ---- */

/* routine_sites: plXX_sp_<routine>'s sites (empty when the routine is not there) */
static FdPersonalSites routine_sites(int cid, const char *routine)
{
    char name[32], func[64], *path, *text, *body;
    FdPersonalSites out = {0};
    snprintf(name, sizeof name, "s_pl%02x.c", cid);
    snprintf(func, sizeof func, "pl%02x_sp_%s", cid, routine);
    path = src(name);
    text = util_read_text(path);
    if (!text) util_die("cannot read %s", path);
    body = frame_data_c_function_body(text, func);
    if (body) frame_data_personal_sites(body, cid, &out);
    free(body);
    free(text);
    free(path);
    return out;
}

static const FdPersonalSite *site_of(const FdPersonalSites *s, int64_t k)
{
    for (size_t i = 0; i < s->n; i++)
        if (s->v[i].slot == k) return &s->v[i];
    return NULL;
}

/* (macro, level) == (macro, level) */
static bool pair_eq(const FdPersonalSite *a, const FdPersonalSite *b)
{
    if (!a || !b) return a == b;
    return !strcmp(a->macro, b->macro) && a->has_level == b->has_level && (!a->has_level || a->level == b->level);
}

static bool pair_is(const FdPersonalSite *a, const char *macro, SrcPatchOpt level)
{
    return a && !strcmp(a->macro, macro) && a->has_level == level.set && (!level.set || a->level == level.v);
}

/* {entry: (macro, level)} == {entry: (macro, level)}, skipping entry skip (-1: none) */
static bool sites_eq_but(const FdPersonalSites *a, const FdPersonalSites *b, int64_t skip)
{
    size_t na = 0, nb = 0;
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i].slot == skip) continue;
        na++;
        if (!pair_eq(&a->v[i], site_of(b, a->v[i].slot))) return false;
    }
    for (size_t i = 0; i < b->n; i++)
        if (b->v[i].slot != skip) nb++;
    return na == nb;
}

static bool sites_eq(const FdPersonalSites *a, const FdPersonalSites *b)
{
    return sites_eq_but(a, b, -1);
}

static FdAssists details(int cid)
{
    FdAssists d = {0};
    frame_data_parse_assist_details(root, cid, &d);
    return d;
}

static const FdAssistInfo *slot_info(const FdAssists *d, const char *slot)
{
    for (size_t i = 0; i < d->n; i++)
        if (!strcmp(d->v[i].slot, slot)) return &d->v[i];
    util_die("no slot %s", slot);
}

static bool list_is(const StrList *l, const char *const *want)
{
    size_t n = 0;
    while (want[n]) n++;
    if (l->n != n) return false;
    for (size_t i = 0; i < n; i++)
        if (strcmp(l->v[i], want[i])) return false;
    return true;
}

static bool list_has(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

/* the pl<cid>_sp_ macros of include/plXX_def.h, as the Python's sweep lists them */
static StrList header_macros(int cid)
{
    char name[32], prefix[16], *path, *text;
    StrList lines, out = {0};
    snprintf(name, sizeof name, "pl%02x_def.h", cid);
    snprintf(prefix, sizeof prefix, "pl%02x_sp_", cid);
    path = join3(root, "include", name);
    text = util_read_text(path);
    free(path);
    if (!text) return out;
    lines = util_py_splitlines(text, false);
    for (size_t i = 0; i < lines.n; i++) {
        char *ls = util_py_lstrip(lines.v[i]);
        StrList w = util_py_split_ws(lines.v[i]);
        if (util_startswith(ls, "#define") && w.n > 1 && util_startswith(w.v[1], prefix)) strlist_push(&out, w.v[1]);
        strlist_free(&w);
        free(ls);
    }
    strlist_free(&lines);
    free(text);
    return out;
}

/* ==== AssistWriterTests ==== */

static void test_switch_layout_changes_move_and_strength(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    FdAssists d0, d;
    char *z0, *z1;
    set_up("switch_layout");
    repo1(0x00);
    p = src("s_pl00.c");
    before = read_all(p, &n);
    d0 = details(0);
    CHECK_STR_EQ(slot_info(&d0, "alpha")->macro, "pl00_sp_shouryu");
    CHECK(slot_info(&d0, "alpha")->has_level && slot_info(&d0, "alpha")->level == 1);
    WROTE(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", INT(0), false, &W, &E), p);
    d = details(0);
    CHECK_STR_EQ(slot_info(&d, "alpha")->macro, "pl00_sp_hadou");
    CHECK(slot_info(&d, "alpha")->has_level && slot_info(&d, "alpha")->level == 0);
    CHECK_STR_EQ(slot_info(&d, "beta")->macro, slot_info(&d0, "beta")->macro);
    CHECK_STR_EQ(slot_info(&d, "gamma")->macro, slot_info(&d0, "gamma")->macro);
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 2);
    z0 = frame_data_c_function_body((char *)before, "pl00_sp_zero");
    z1 = frame_data_c_function_body((char *)after, "pl00_sp_zero");
    CHECK_STR_EQ(z1, z0);
    free(z0);
    free(z1);
    frame_data_assists_free(&d0);
    frame_data_assists_free(&d);
    free(before);
    free(after);
    free(p);
}

static void test_only_the_value_changes(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    IntVec ch;
    set_up("only_value");
    repo1(0x00);
    p = src("s_pl00.c");
    before = read_all(p, &n);
    OK(src_patch_set_assist(root, 0, IDX(1), "pl00_sp_tatsu", INT(0), false, &W, &E)); /* beta: pl00_sp_hadou, 1 */
    after = read_all(p, &n);
    ch = changed_line_numbers((char *)before, (char *)after);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 2);
    if (ch.n == 2) {
        StrList lb = util_py_split((char *)before, "\n"), la = util_py_split((char *)after, "\n");
        char *r1 = util_replace(lb.v[ch.v[0] - 1], "pl00_sp_hadou", "pl00_sp_tatsu");
        char *r2 = util_replace(lb.v[ch.v[1] - 1], "atck_level = 1", "atck_level = 0");
        CHECK_STR_EQ(r1, la.v[ch.v[0] - 1]);
        CHECK_STR_EQ(r2, la.v[ch.v[1] - 1]);
        free(r1);
        free(r2);
        strlist_free(&lb);
        strlist_free(&la);
    }
    VEC_FREE(&ch);
    free(before);
    free(after);
    free(p);
}

static void test_noop_writes_nothing(void)
{
    char *p;
    size_t n;
    unsigned char *before;
    unsigned long long mt;
    set_up("noop");
    repo1(0x00);
    p = src("s_pl00.c");
    before = read_all(p, &n);
    mt = mtime_ns(p);
    WROTE(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_shouryu", INT(1), true, &W, &E), NULL);
    WROTE(src_patch_set_assist(root, 0, NAME("alpha"), NULL, NONE, true, &W, &E), NULL);
    WROTE(src_patch_set_unison(root, 0, NAME("alpha"), NULL, NONE, NONE, true, &W, &E), NULL);
    CHECK(same_bytes(p, before, n));
    CHECK(mtime_ns(p) == mt);
    free(before);
    free(p);
}

static void test_table_layout_with_pairs(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    FdAssists d0, d;
    set_up("table_pairs");
    repo1(0x2F);
    p = src("s_pl2f.c");
    before = read_all(p, &n);
    d0 = details(0x2F);
    OK(src_patch_set_assist(root, 0x2F, NAME("beta"), "pl2f_sp_rapid", INT(0), false, &W, &E));
    d = details(0x2F);
    CHECK_STR_EQ(slot_info(&d, "beta")->macro, "pl2f_sp_rapid");
    CHECK(slot_info(&d, "beta")->has_level && slot_info(&d, "beta")->level == 0);
    CHECK_STR_EQ(slot_info(&d, "alpha")->macro, slot_info(&d0, "alpha")->macro);
    CHECK_STR_EQ(slot_info(&d, "gamma")->macro, slot_info(&d0, "gamma")->macro);
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 1); /* the three pairs share a line */
    frame_data_assists_free(&d0);
    frame_data_assists_free(&d);
    free(before);
    free(after);
    free(p);
}

static void test_bare_table_has_no_level(void)
{
    FdAssists d;
    set_up("bare_table");
    repo1(0x0A);
    OK(src_patch_set_unison(root, 0x0A, NAME("beta"), "pl0a_sp_rising", NONE, NONE, true, &W, &E));
    d = details(0x0A);
    CHECK(list_has(&slot_info(&d, "beta")->thc_macros, "pl0a_sp_rising"));
    REFUSED(src_patch_set_unison(root, 0x0A, NAME("gamma"), NULL, INT(1), NONE, true, &W, &E), "no `atck_level`");
    frame_data_assists_free(&d);
}

static void test_unison_switch_layout(void)
{
    static const char *const shinkuu[] = {"pl00_sp_shinkuu", NULL};
    FdAssists d;
    set_up("unison_switch");
    repo1(0x00);
    OK(src_patch_set_unison(root, 0, NAME("gamma"), "pl00_sp_shinkuu", NONE, NONE, true, &W, &E));
    d = details(0);
    CHECK(list_is(&slot_info(&d, "gamma")->thc_macros, shinkuu));
    CHECK(list_is(&slot_info(&d, "alpha")->thc_macros, shinkuu)); /* unchanged (was already shinkuu) */
    frame_data_assists_free(&d);
}

static void test_shared_assignment_is_refused(void)
{
    char *p;
    size_t n;
    unsigned char *before;
    FdAssists d;
    set_up("shared");
    repo1(0x08);
    p = src("s_pl08.c");
    before = read_all(p, &n);
    REFUSED(src_patch_set_assist(root, 8, NAME("beta"), "pl08_sp_spin", NONE, true, &W, &E), "share one `pl_sp_type");
    REFUSED(src_patch_set_assist(root, 8, NAME("alpha"), NULL, INT(0), true, &W, &E), "share one `atck_level`");
    CHECK(same_bytes(p, before, n));
    /* a slot that owns its assignment still works */
    OK(src_patch_set_assist(root, 8, NAME("alpha"), "pl08_sp_blast", NONE, false, &W, &E));
    d = details(8);
    CHECK_STR_EQ(slot_info(&d, "alpha")->macro, "pl08_sp_blast");
    frame_data_assists_free(&d);
    free(before);
    free(p);
}

static void test_element_slot_needs_an_entry(void)
{
    static const char *const gamma3[] = {"pl2f_sp_raimei", "pl2f_sp_homura", "pl2f_sp_hyouga", NULL};
    static const char *const alpha[] = {"pl2f_sp_hshuriken", NULL};
    FdAssists d;
    set_up("element_entry");
    repo1(0x2F);
    REFUSED(src_patch_set_unison(root, 0x2F, NAME("gamma"), "pl2f_sp_homura", NONE, NONE, true, &W, &E), "entry=");
    OK(src_patch_set_unison(root, 0x2F, NAME("gamma"), "pl2f_sp_homura", NONE, INT(3), true, &W, &E));
    d = details(0x2F);
    /* entries 2..5 were raimei, raimei, hyouga, homura; entry 3 is homura now (the list has no repeats) */
    CHECK(list_is(&slot_info(&d, "gamma")->thc_macros, gamma3));
    frame_data_assists_free(&d);
    OK(src_patch_set_unison(root, 0x2F, NAME("alpha"), "pl2f_sp_hshuriken", NONE, NONE, true, &W, &E));
    d = details(0x2F);
    CHECK(list_is(&slot_info(&d, "alpha")->thc_macros, alpha));
    frame_data_assists_free(&d);
}

static void test_bad_input(void)
{
    static const int chars[] = {0x00, 0x01};
    static const struct {
        const char *slot_name;
        int64_t slot_index;
        const char *macro;
        int64_t level;
        const char *msg;
    } bad[] = {
        {"nope", 0, "pl00_sp_hadou", 1, "unknown assist slot"},
        {NULL, 3, "pl00_sp_hadou", 1, "not 0, 1 or 2"},
        {"alpha", 0, "pl01_sp_x", 1, "not a pl00_sp_"},
        {"alpha", 0, "pl00_sp_doesnotexist", 1, "not defined in include/pl00_def.h"},
        {"alpha", 0, "pl00_sp_hadou", 256, "does not fit a Uint8"},
    };
    char *p;
    size_t n;
    unsigned char *before;
    set_up("bad_input");
    repo(chars, 2, NULL);
    p = src("s_pl00.c");
    before = read_all(p, &n);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        SrcPatchSlot s = bad[i].slot_name ? NAME(bad[i].slot_name) : IDX(bad[i].slot_index);
        REFUSED(src_patch_set_assist(root, 0, s, bad[i].macro, INT(bad[i].level), true, &W, &E), bad[i].msg);
        REFUSED(src_patch_set_unison(root, 0, s, bad[i].macro, INT(bad[i].level), NONE, false, &W, &E), bad[i].msg);
    }
    REFUSED(src_patch_set_assist(root, 0x40, NAME("alpha"), NULL, INT(1), true, &W, &E), "outside 0x00-0x3a");
    REFUSED(src_patch_set_assist(root, 2, NAME("alpha"), NULL, INT(1), true, &W, &E), "cannot read"); /* no s_pl02.c */
    CHECK(same_bytes(p, before, n));
    free(before);
    free(p);
}

static void test_crlf_files_keep_their_line_endings(void)
{
    char *p;
    size_t n, m;
    unsigned char *before, *after;
    FdAssists d;
    set_up("crlf");
    repo1(0x00);
    p = src("s_pl00.c");
    replace_in_file(p, "\n", "\r\n");
    before = read_all(p, &n);
    OK(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", INT(0), true, &W, &E));
    after = read_all(p, &m);
    CHECK_INT_EQ(count_sub(after, m, "\r\n"), count_sub(before, n, "\r\n"));
    CHECK_INT_EQ(count_sub(after, m, "\n"), count_sub(after, m, "\r\n"));
    d = details(0);
    CHECK_STR_EQ(slot_info(&d, "alpha")->macro, "pl00_sp_hadou");
    frame_data_assists_free(&d);
    free(before);
    free(after);
    free(p);
}

/* ==== TwinWriterTests ==== */

static void sites_free(FdPersonalSites *s)
{
    frame_data_personal_sites_free(s);
}

static void test_assist_change_reaches_the_counter(void)
{
    static const char *const routines[] = {"assist", "zero"};
    char *p;
    size_t n;
    unsigned char *before, *after;
    FdPersonalSites z, a;
    FdAssists d;
    int calls;
    set_up("twin_counter");
    repo1(0x00);
    z = routine_sites(0, "zero");
    a = routine_sites(0, "assist");
    CHECK(sites_eq(&z, &a));
    sites_free(&z);
    sites_free(&a);
    p = src("s_pl00.c");
    before = read_all(p, &n);
    calls = src_patch_write_calls;
    WROTE(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", INT(0), true, &W, &E), p);
    CHECK_INT_EQ(src_patch_write_calls - calls, 1); /* both routines go out in one write */
    for (int i = 0; i < 2; i++) {
        FdPersonalSites s = routine_sites(0, routines[i]);
        CHECK(pair_is(site_of(&s, 0), "pl00_sp_hadou", INT(0)));
        CHECK(pair_is(site_of(&s, 1), "pl00_sp_hadou", INT(1)));
        CHECK(pair_is(site_of(&s, 2), "pl00_sp_tatsu", INT(1)));
        sites_free(&s);
    }
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 4); /* macro and level, in each routine */
    frame_data_clear_source_caches();
    d = details(0);
    CHECK_STR_EQ(slot_info(&d, "alpha")->macro, "pl00_sp_hadou");
    CHECK(slot_info(&d, "alpha")->has_level && slot_info(&d, "alpha")->level == 0);
    frame_data_assists_free(&d);
    free(before);
    free(after);
    free(p);
}

static void test_unison_change_reaches_gattai(void)
{
    static const char *const routines[] = {"unison", "gattai"};
    char *p;
    FdPersonalSites before, g;
    set_up("twin_gattai");
    repo1(0x00);
    p = src("s_pl00.c");
    before = routine_sites(0, "unison");
    g = routine_sites(0, "gattai");
    CHECK(sites_eq(&g, &before));
    sites_free(&g);
    WROTE(src_patch_set_unison(root, 0, NAME("beta"), "pl00_sp_shin_shouryu", NONE, NONE, true, &W, &E), p);
    for (int i = 0; i < 2; i++) {
        FdPersonalSites s = routine_sites(0, routines[i]);
        CHECK(site_of(&s, 1) && !strcmp(site_of(&s, 1)->macro, "pl00_sp_shin_shouryu"));
        CHECK(pair_eq(site_of(&s, 0), site_of(&before, 0)));
        CHECK(pair_eq(site_of(&s, 2), site_of(&before, 2)));
        sites_free(&s);
    }
    sites_free(&before);
    free(p);
}

static void test_element_entry_reaches_the_same_entry_of_gattai(void)
{
    static const char *const routines[] = {"unison", "gattai"};
    FdPersonalSites before, u;
    set_up("twin_element");
    repo1(0x2F);
    before = routine_sites(0x2F, "gattai");
    u = routine_sites(0x2F, "unison");
    CHECK(sites_eq(&before, &u));
    sites_free(&u);
    OK(src_patch_set_unison(root, 0x2F, NAME("gamma"), "pl2f_sp_homura", NONE, INT(3), true, &W, &E));
    for (int i = 0; i < 2; i++) {
        FdPersonalSites s = routine_sites(0x2F, routines[i]);
        CHECK(site_of(&s, 3) && !strcmp(site_of(&s, 3)->macro, "pl2f_sp_homura"));
        CHECK(sites_eq_but(&s, &before, 3));
        sites_free(&s);
    }
    sites_free(&before);
}

static void test_twin_false_leaves_the_twin_alone(void)
{
    FdPersonalSites zero, gattai, s;
    set_up("twin_false");
    repo1(0x00);
    zero = routine_sites(0, "zero");
    gattai = routine_sites(0, "gattai");
    OK(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", INT(0), false, &W, &E));
    OK(src_patch_set_unison(root, 0, NAME("alpha"), "pl00_sp_tatsu", NONE, NONE, false, &W, &E));
    s = routine_sites(0, "assist");
    CHECK(pair_is(site_of(&s, 0), "pl00_sp_hadou", INT(0)));
    sites_free(&s);
    s = routine_sites(0, "zero");
    CHECK(sites_eq(&s, &zero));
    sites_free(&s);
    s = routine_sites(0, "gattai");
    CHECK(sites_eq(&s, &gattai));
    sites_free(&s);
    sites_free(&zero);
    sites_free(&gattai);
}

static void test_diverging_twin_is_refused(void)
{
    static const int chars[] = {0x01, 0x02};
    static const struct {
        int cid;
        const char *slot, *macro;
        SrcPatchOpt level;
        const char *holds;
    } cases[] = {
        {2, "gamma", "pl02_sp_smr", {false, 0}, "holds \\(pl02_sp_smr, 1\\)"},
        {2, "gamma", NULL, {true, 0}, "holds \\(pl02_sp_smr, 1\\)"},
        {1, "beta", NULL, {true, 1}, "holds \\(pl01_sp_powerbomb, 1\\)"},
        {1, "beta", "pl01_sp_lariat", {false, 0}, "holds \\(pl01_sp_powerbomb, 1\\)"},
    };
    FdPersonalSites s;
    set_up("twin_diverging");
    repo(chars, 2, NULL);
    s = routine_sites(2, "assist");
    CHECK(pair_is(site_of(&s, 2), "pl02_sp_sonic", INT(1)));
    sites_free(&s);
    s = routine_sites(2, "zero");
    CHECK(pair_is(site_of(&s, 2), "pl02_sp_smr", INT(1)));
    sites_free(&s);
    s = routine_sites(1, "assist");
    CHECK(pair_is(site_of(&s, 1), "pl01_sp_powerbomb", INT(0)));
    sites_free(&s);
    s = routine_sites(1, "zero");
    CHECK(pair_is(site_of(&s, 1), "pl01_sp_powerbomb", INT(1)));
    sites_free(&s);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char name[32], pat[128], *p;
        size_t n;
        unsigned char *before;
        snprintf(name, sizeof name, "s_pl%02x.c", cases[i].cid);
        snprintf(pat, sizeof pat, "pl%02x_sp_zero %s", cases[i].cid, cases[i].holds);
        p = src(name);
        before = read_all(p, &n);
        REFUSED(src_patch_set_assist(root, cases[i].cid, NAME(cases[i].slot), cases[i].macro, cases[i].level, true, &W,
                                     &E),
                pat);
        CHECK(same_bytes(p, before, n));
        free(before);
        free(p);
    }
    OK(src_patch_set_assist(root, 2, NAME("gamma"), "pl02_sp_smr", NONE, false, &W, &E));
    s = routine_sites(2, "assist");
    CHECK(site_of(&s, 2) && !strcmp(site_of(&s, 2)->macro, "pl02_sp_smr"));
    sites_free(&s);
    s = routine_sites(2, "zero");
    CHECK(site_of(&s, 2) && !strcmp(site_of(&s, 2)->macro, "pl02_sp_smr"));
    sites_free(&s);
}

static void test_noop_does_not_look_at_the_twin(void)
{
    FdPersonalSites a, z;
    const FdPersonalSite *sa;
    set_up("twin_noop");
    repo1(0x02);
    a = routine_sites(2, "assist");
    z = routine_sites(2, "zero");
    sa = site_of(&a, 2);
    CHECK(!pair_eq(sa, site_of(&z, 2)));
    WROTE(src_patch_set_assist(root, 2, NAME("gamma"), sa->macro,
                               sa->has_level ? INT(sa->level) : NONE, true, &W, &E),
          NULL);
    sites_free(&a);
    sites_free(&z);
}

static void test_missing_twin_is_refused(void)
{
    char *p;
    size_t n;
    unsigned char *before;
    FdPersonalSites s;
    set_up("twin_missing");
    repo1(0x00);
    p = src("s_pl00.c");
    replace_in_file(p, "pl00_sp_zero", "pl00_sp_nada");
    replace_in_file(p, "pl00_sp_gattai", "pl00_sp_nada2");
    frame_data_clear_source_caches();
    before = read_all(p, &n);
    REFUSED(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", NONE, true, &W, &E),
            "pl00_sp_zero does not exist");
    REFUSED(src_patch_set_unison(root, 0, NAME("alpha"), "pl00_sp_tatsu", NONE, NONE, true, &W, &E),
            "pl00_sp_gattai does not exist");
    CHECK(same_bytes(p, before, n));
    OK(src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", NONE, false, &W, &E));
    OK(src_patch_set_unison(root, 0, NAME("alpha"), "pl00_sp_tatsu", NONE, NONE, false, &W, &E));
    s = routine_sites(0, "assist");
    CHECK(site_of(&s, 0) && !strcmp(site_of(&s, 0)->macro, "pl00_sp_hadou"));
    sites_free(&s);
    s = routine_sites(0, "unison");
    CHECK(site_of(&s, 0) && !strcmp(site_of(&s, 0)->macro, "pl00_sp_tatsu"));
    sites_free(&s);
    free(before);
    free(p);
}

/* rewrite_function: replace old with new in one function's text; the edit must change it */
static void rewrite_function(const char *path, const char *func, const char *old_s, const char *new_s)
{
    size_t n, s, e;
    unsigned char *text = read_all(path, &n);
    char *body, *nb;
    StrBuf sb;
    if (!frame_data_c_function_span((char *)text, func, &s, &e)) util_die("no %s", func);
    body = util_xstrndup((char *)text + s, e - s);
    nb = util_replace(body, old_s, new_s);
    CHECK(strcmp(nb, body) != 0); /* the edit changed something */
    sb_init(&sb);
    sb_putn(&sb, (char *)text, s);
    sb_puts(&sb, nb);
    sb_puts(&sb, (char *)text + e);
    put_bytes(path, sb.s, sb.len);
    sb_free(&sb);
    free(nb);
    free(body);
    free(text);
    frame_data_clear_source_caches();
}

static void test_twin_sharing_where_the_main_routine_does_not(void)
{
    char *p;
    size_t n;
    unsigned char *before;
    FdPersonalSites a, z;
    set_up("twin_sharing");
    repo1(0x00);
    p = src("s_pl00.c");
    rewrite_function(p, "pl00_sp_assist", "pl00_sp_tatsu", "pl00_sp_hadou");
    rewrite_function(p, "pl00_sp_zero",
                     "\tcase 1:\n\t\tpl_w->pl_sp_type = pl00_sp_hadou ;\n\t\tpl_w->atck_level = 1 ;\n\t\tbreak ;\n"
                     "\tcase 2:\n\t\tpl_w->pl_sp_type = pl00_sp_tatsu ;\n\t\tpl_w->atck_level = 1 ;\n\t\tbreak ;\n",
                     "\tcase 1:\n\tcase 2:\n"
                     "\t\tpl_w->pl_sp_type = pl00_sp_hadou ;\n\t\tpl_w->atck_level = 1 ;\n\t\tbreak ;\n");
    a = routine_sites(0, "assist");
    z = routine_sites(0, "zero");
    CHECK(sites_eq(&a, &z));
    sites_free(&a);
    sites_free(&z);
    before = read_all(p, &n);
    REFUSED(src_patch_set_assist(root, 0, NAME("beta"), "pl00_sp_tatsu", NONE, true, &W, &E),
            "pl00_sp_zero: slots \\[1, 2\\] share one `pl_sp_type =`");
    REFUSED(src_patch_set_assist(root, 0, NAME("beta"), NULL, INT(0), true, &W, &E),
            "pl00_sp_zero: slots \\[1, 2\\] share one `atck_level`");
    CHECK(same_bytes(p, before, n));
    OK(src_patch_set_assist(root, 0, NAME("beta"), "pl00_sp_tatsu", INT(0), false, &W, &E));
    a = routine_sites(0, "assist");
    CHECK(pair_is(site_of(&a, 1), "pl00_sp_tatsu", INT(0)));
    sites_free(&a);
    free(before);
    free(p);
}

static void test_crlf_and_spacing_survive_in_both_routines(void)
{
    static const char *const routines[] = {"assist", "zero"};
    char *p;
    size_t n, m;
    unsigned char *before, *after;
    set_up("twin_crlf");
    repo1(0x00);
    p = src("s_pl00.c");
    replace_in_file(p, "\n", "\r\n");
    before = read_all(p, &n);
    OK(src_patch_set_assist(root, 0, NAME("gamma"), "pl00_sp_hadou", INT(0), true, &W, &E));
    after = read_all(p, &m);
    CHECK_INT_EQ(count_sub(after, m, "\r\n"), count_sub(before, n, "\r\n"));
    CHECK_INT_EQ(count_sub(after, m, "\n"), count_sub(after, m, "\r\n"));
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 4);
    for (int i = 0; i < 2; i++) {
        FdPersonalSites s = routine_sites(0, routines[i]);
        CHECK(pair_is(site_of(&s, 2), "pl00_sp_hadou", INT(0)));
        sites_free(&s);
    }
    free(before);
    free(after);
    free(p);
}

/* ---- the sweeps ---- */

typedef struct {
    int changed, main_shared, twin_shared, diverges;
} SweepCount;

typedef bool (*SweepCall)(int cid, int64_t k, const char *macro, SrcPatchOpt level);

static bool call_assist(int cid, int64_t k, const char *macro, SrcPatchOpt level)
{
    return src_patch_set_assist(root, cid, IDX(k < 2 ? k : 2), macro, level, true, &W, &E);
}

static bool call_unison(int cid, int64_t k, const char *macro, SrcPatchOpt level)
{
    return src_patch_set_unison(root, cid, IDX(k < 2 ? k : 2), macro, level, INT(k), true, &W, &E);
}

static int sweep_cmp(const void *a, const void *b)
{
    int64_t x = ((const FdPersonalSite *)a)->slot, y = ((const FdPersonalSite *)b)->slot;
    return x < y ? -1 : x > y;
}

/* _sweep: change the macro (by_macro) or the level of every entry of plXX_sp_<main> of every character */
static SweepCount sweep(const char *main_r, const char *twin_r, SweepCall call, bool by_macro)
{
    SweepCount c = {0, 0, 0, 0};
    for (int cid = 0; cid < 0x3B; cid++) {
        char fm[64], ft[64], name[32], *p;
        FdPersonalSites ms, ts, sorted = {0};
        StrList macros;
        repo1(cid);
        snprintf(fm, sizeof fm, "pl%02x_sp_%s", cid, main_r);
        snprintf(ft, sizeof ft, "pl%02x_sp_%s", cid, twin_r);
        ms = routine_sites(cid, main_r);
        if (!ms.n) {
            sites_free(&ms);
            continue;
        }
        ts = routine_sites(cid, twin_r);
        {
            bool same_keys = ms.n == ts.n;
            for (size_t i = 0; i < ms.n; i++)
                if (!site_of(&ts, ms.v[i].slot)) same_keys = false;
            if (!same_keys) printf("    %02x: %s and %s have different entries\n", cid, main_r, twin_r);
            CHECK(same_keys);
        }
        macros = header_macros(cid);
        snprintf(name, sizeof name, "s_pl%02x.c", cid);
        p = src(name);
        for (size_t i = 0; i < ms.n; i++) VEC_PUSH(&sorted, ms.v[i]);
        qsort(sorted.v, sorted.n, sizeof *sorted.v, sweep_cmp);
        for (size_t i = 0; i < sorted.n; i++) {
            const FdPersonalSite *cur = &sorted.v[i], *tk = site_of(&ts, cur->slot);
            const char *new_macro = NULL;
            SrcPatchOpt new_level = NONE;
            size_t n;
            unsigned char *before;
            bool ok;
            int64_t k = cur->slot;
            if (by_macro) {
                for (size_t j = 0; j < macros.n && !new_macro; j++)
                    if (strcmp(macros.v[j], cur->macro)) new_macro = macros.v[j];
                if (!new_macro) continue;
            } else {
                if (!cur->has_level) continue; /* a level on a slot without one */
                new_level = INT((cur->level + 1) % 5);
            }
            before = read_all(p, &n);
            ok = call(cid, k, new_macro, new_level);
            if (!ok) {
                const char *msg = E.msg ? E.msg : "";
                char fmc[72], ftc[72];
                snprintf(fmc, sizeof fmc, "%s:", fm);
                snprintf(ftc, sizeof ftc, "%s:", ft);
                CHECK(same_bytes(p, before, n));
                if (strstr(msg, "share one") && util_startswith(msg, fmc)) {
                    c.main_shared++;
                } else if (strstr(msg, "share one") && util_startswith(msg, ftc)) {
                    c.twin_shared++;
                    CHECK(pair_eq(cur, tk));
                } else if (util_startswith(msg, "slot ") && strstr(msg, ft) && strstr(msg, "holds")) {
                    c.diverges++;
                    CHECK(!pair_eq(cur, tk));
                } else if (strstr(msg, "no `atck_level` number")) {
                    CHECK(!cur->has_level);
                } else {
                    printf("    %02x entry %lld: unexpected refusal: %s\n", cid, (long long)k, msg);
                    CHECK(0);
                }
                src_patch_err_free(&E);
                free(before);
                continue;
            }
            c.changed++;
            CHECK(W.n == 1 && !strcmp(W.v[0], p));
            CHECK(pair_eq(cur, tk)); /* a twin that differed must have been refused */
            for (int r = 0; r < 2; r++) {
                const FdPersonalSites *old = r == 0 ? &ms : &ts;
                FdPersonalSites now = routine_sites(cid, r == 0 ? main_r : twin_r);
                const FdPersonalSite *nk = site_of(&now, k);
                bool good = sites_eq_but(&now, old, k) && nk;
                if (good && by_macro) good = !strcmp(nk->macro, new_macro) && nk->has_level == cur->has_level &&
                                             (!cur->has_level || nk->level == cur->level);
                if (good && !by_macro)
                    good = !strcmp(nk->macro, cur->macro) && nk->has_level && nk->level == new_level.v;
                if (!good)
                    printf("    %02x %s after changing entry %lld\n", cid, r == 0 ? main_r : twin_r, (long long)k);
                CHECK(good);
                sites_free(&now);
            }
            put_bytes(p, before, n);
            frame_data_clear_source_caches();
            free(before);
        }
        VEC_FREE(&sorted);
        strlist_free(&macros);
        free(p);
        sites_free(&ms);
        sites_free(&ts);
    }
    return c;
}

static void test_sweep_assist_against_zero(void)
{
    SweepCount macro, level;
    set_up("sweep_assist");
    macro = sweep("assist", "zero", call_assist, true);
    level = sweep("assist", "zero", call_assist, false);
    CHECK(macro.changed > 100);
    CHECK(level.changed > 100);
    CHECK(macro.diverges > 15); /* the counter often differs from the assist */
    CHECK(level.diverges > 10);
    CHECK(macro.main_shared > 0);
    printf("    sweep assist/zero: macro %d changed, %d diverge, %d main shared, %d twin shared;"
           " level %d changed, %d diverge\n",
           macro.changed, macro.diverges, macro.main_shared, macro.twin_shared, level.changed, level.diverges);
}

static void test_sweep_unison_against_gattai(void)
{
    SweepCount macro, level;
    set_up("sweep_unison");
    macro = sweep("unison", "gattai", call_unison, true);
    level = sweep("unison", "gattai", call_unison, false);
    CHECK_INT_EQ(macro.diverges, 0);
    CHECK_INT_EQ(macro.twin_shared, 0);
    CHECK(macro.changed > 0);
    CHECK_INT_EQ(level.diverges, 0);
    CHECK_INT_EQ(level.twin_shared, 0);
    CHECK(level.changed > 0);
}

/* ==== CounterWriterTests ==== */

static void test_reader_shows_the_counter(void)
{
    static const int chars[] = {0x00, 0x02};
    FdAssists d0, d2;
    const FdAssistInfo *ryu, *g;
    set_up("counter_reader");
    repo(chars, 2, NULL);
    d0 = details(0);
    ryu = slot_info(&d0, "beta");
    CHECK_STR_EQ(ryu->counter_macro, ryu->macro);
    CHECK(ryu->has_counter_level == ryu->has_level && (!ryu->has_level || ryu->counter_level == ryu->level));
    CHECK(!frame_data_assist_counter_differs(ryu));
    CHECK_STR_EQ(ryu->counter_name, ryu->name);
    d2 = details(2);
    g = slot_info(&d2, "gamma");
    CHECK_STR_EQ(g->macro, "pl02_sp_sonic");
    CHECK_STR_EQ(g->counter_macro, "pl02_sp_smr");
    CHECK(frame_data_assist_counter_differs(g));
    CHECK(strcmp(g->counter_name, g->name) != 0);
    CHECK_STR_EQ(frame_data_assist_counter_strength(g), "H");
    frame_data_assists_free(&d0);
    frame_data_assists_free(&d2);
}

static void test_counter_edit_leaves_the_assist(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    FdPersonalSites assist, s;
    FdAssists d;
    const FdAssistInfo *g;
    set_up("counter_edit");
    repo1(0x02);
    p = src("s_pl02.c");
    before = read_all(p, &n);
    assist = routine_sites(2, "assist");
    WROTE(src_patch_set_counter(root, 2, NAME("gamma"), "pl02_sp_sonic", INT(0), &W, &E), p);
    s = routine_sites(2, "assist");
    CHECK(sites_eq(&s, &assist));
    sites_free(&s);
    s = routine_sites(2, "zero");
    CHECK(pair_is(site_of(&s, 2), "pl02_sp_sonic", INT(0)));
    sites_free(&s);
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 2);
    d = details(2);
    g = slot_info(&d, "gamma");
    CHECK_STR_EQ(g->counter_macro, "pl02_sp_sonic");
    CHECK(g->has_counter_level && g->counter_level == 0);
    CHECK_STR_EQ(g->macro, site_of(&assist, 2)->macro);
    CHECK(g->has_level == site_of(&assist, 2)->has_level && g->level == site_of(&assist, 2)->level);
    frame_data_assists_free(&d);
    sites_free(&assist);
    free(before);
    free(after);
    free(p);
}

static void test_editing_the_counter_to_match_unlocks_the_twin(void)
{
    static const char *const routines[] = {"assist", "zero"};
    FdAssists d;
    set_up("counter_unlock");
    repo1(0x02);
    REFUSED(src_patch_set_assist(root, 2, NAME("gamma"), "pl02_sp_jsmr", NONE, true, &W, &E), "pl02_sp_zero holds");
    OK(src_patch_set_counter(root, 2, NAME("gamma"), "pl02_sp_sonic", NONE, &W, &E));
    d = details(2);
    CHECK(!frame_data_assist_counter_differs(slot_info(&d, "gamma")));
    frame_data_assists_free(&d);
    OK(src_patch_set_assist(root, 2, NAME("gamma"), "pl02_sp_jsmr", NONE, true, &W, &E));
    for (int i = 0; i < 2; i++) {
        FdPersonalSites s = routine_sites(2, routines[i]);
        CHECK(site_of(&s, 2) && !strcmp(site_of(&s, 2)->macro, "pl02_sp_jsmr"));
        sites_free(&s);
    }
}

static void test_level_only_counter_difference(void)
{
    FdAssists d;
    const FdAssistInfo *a;
    set_up("counter_level");
    repo1(0x01);
    d = details(1);
    a = slot_info(&d, "beta");
    CHECK(a->has_level && a->level == 0 && a->has_counter_level && a->counter_level == 1);
    CHECK(frame_data_assist_counter_differs(a));
    frame_data_assists_free(&d);
    OK(src_patch_set_counter(root, 1, NAME("beta"), NULL, INT(0), &W, &E));
    d = details(1);
    CHECK(!frame_data_assist_counter_differs(slot_info(&d, "beta")));
    frame_data_assists_free(&d);
}

static void test_noop_and_refusals(void)
{
    static const int chars[] = {0x02, 0x08, 0x00};
    char *p2, *p8, *p;
    size_t n2, n8;
    unsigned char *b2, *b8;
    FdAssists d;
    set_up("counter_refusals");
    repo(chars, 3, NULL);
    p2 = src("s_pl02.c");
    p8 = src("s_pl08.c");
    b2 = read_all(p2, &n2);
    b8 = read_all(p8, &n8);
    WROTE(src_patch_set_counter(root, 2, NAME("gamma"), "pl02_sp_smr", INT(1), &W, &E), NULL);
    CHECK(same_bytes(p2, b2, n2));
    /* 08's counter shares one pl_sp_type = between slots 0 and 2 */
    REFUSED(src_patch_set_counter(root, 8, NAME("alpha"), "pl08_sp_blast", NONE, &W, &E),
            "pl08_sp_zero: slots \\[0, 2\\] share one `pl_sp_type =`");
    CHECK(same_bytes(p8, b8, n8));
    REFUSED(src_patch_set_counter(root, 2, NAME("gamma"), "pl00_sp_hadou", NONE, &W, &E), "not a pl02_sp_");
    REFUSED(src_patch_set_counter(root, 2, NAME("delta"), "pl02_sp_smr", NONE, &W, &E), "unknown assist slot");
    /* a character without the routine */
    p = src("s_pl00.c");
    replace_in_file(p, "pl00_sp_zero", "pl00_sp_nada");
    frame_data_clear_source_caches();
    REFUSED(src_patch_set_counter(root, 0, NAME("alpha"), "pl00_sp_hadou", NONE, &W, &E), "no pl00_sp_zero");
    d = details(0);
    CHECK_STR_EQ(slot_info(&d, "alpha")->counter_macro, "");
    CHECK(!frame_data_assist_counter_differs(slot_info(&d, "alpha")));
    frame_data_assists_free(&d);
    free(b2);
    free(b8);
    free(p2);
    free(p8);
    free(p);
}

static void test_all_59_characters(void)
{
    int differing = 0, nchars = 0, changed = 0, refused = 0;
    set_up("counter_all");
    for (int cid = 0; cid < 0x3B; cid++) {
        FdAssists d0;
        StrList macros;
        char name[32], *p;
        bool counted = false;
        repo1(cid);
        d0 = details(cid);
        if (!d0.n) {
            frame_data_assists_free(&d0);
            continue;
        }
        for (size_t i = 0; i < d0.n; i++) {
            if (!*d0.v[i].counter_macro) printf("    %02x %s has no counter\n", cid, d0.v[i].slot);
            CHECK(*d0.v[i].counter_macro);
            if (frame_data_assist_counter_differs(&d0.v[i])) {
                differing++;
                if (!counted) nchars++;
                counted = true;
            }
        }
        macros = header_macros(cid);
        snprintf(name, sizeof name, "s_pl%02x.c", cid);
        p = src(name);
        for (size_t i = 0; i < d0.n; i++) {
            const FdAssistInfo *info = &d0.v[i];
            const char *new_macro = NULL;
            size_t n;
            unsigned char *before;
            FdPersonalSites assist, s;
            FdAssists d;
            for (size_t j = 0; j < macros.n && !new_macro; j++)
                if (strcmp(macros.v[j], info->counter_macro)) new_macro = macros.v[j];
            if (!new_macro) util_die("%02x: no other macro", cid);
            before = read_all(p, &n);
            assist = routine_sites(cid, "assist");
            if (!src_patch_set_counter(root, cid, NAME(info->slot), new_macro, NONE, &W, &E)) {
                CHECK(E.msg && strstr(E.msg, "share one"));
                if (!(E.msg && strstr(E.msg, "share one"))) printf("    %02x %s: %s\n", cid, info->slot, E.msg);
                CHECK(same_bytes(p, before, n));
                refused++;
                src_patch_err_free(&E);
                sites_free(&assist);
                free(before);
                continue;
            }
            changed++;
            d = details(cid);
            CHECK_STR_EQ(slot_info(&d, info->slot)->counter_macro, new_macro);
            s = routine_sites(cid, "assist");
            CHECK(sites_eq(&s, &assist));
            sites_free(&s);
            for (size_t j = 0; j < d0.n; j++)
                if (j != i) CHECK_STR_EQ(slot_info(&d, d0.v[j].slot)->counter_macro, d0.v[j].counter_macro);
            frame_data_assists_free(&d);
            put_bytes(p, before, n);
            frame_data_clear_source_caches();
            sites_free(&assist);
            free(before);
        }
        strlist_free(&macros);
        free(p);
        frame_data_assists_free(&d0);
    }
    CHECK_INT_EQ(differing, 35);
    CHECK_INT_EQ(nchars, 26);
    CHECK(changed > 150);
    CHECK(refused > 0);
    printf("    counters: %d differ on %d characters, %d changed, %d refused\n", differing, nchars, changed, refused);
}

/* ==== TableWriterTests ==== */

static void test_entry_offset(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    FdAssists d0, d;
    const IntVec *ofs;
    set_up("entry_offset");
    repo1(0x00);
    p = src("chrdef.c");
    before = read_all(p, &n);
    d0 = details(0);
    WROTE(src_patch_set_entry_offset(root, 0, NAME("beta"), -100, &W, &E), p);
    d = details(0);
    CHECK(slot_info(&d, "beta")->has_offset && slot_info(&d, "beta")->offset == -100);
    CHECK(slot_info(&d, "alpha")->has_offset == slot_info(&d0, "alpha")->has_offset &&
          slot_info(&d, "alpha")->offset == slot_info(&d0, "alpha")->offset);
    CHECK(slot_info(&d, "gamma")->has_offset == slot_info(&d0, "gamma")->has_offset &&
          slot_info(&d, "gamma")->offset == slot_info(&d0, "gamma")->offset);
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 1);
    /* the last character's last slot is the table's last number */
    OK(src_patch_set_entry_offset(root, 0x3A, IDX(2), 7, &W, &E));
    ofs = frame_data_assist_offsets(root);
    CHECK(ofs->n > 0x3A * 3 + 2 && ofs->v[0x3A * 3 + 2] == 7);
    CHECK_INT_EQ(frame_data_assist_offsets(root)->n, 59 * 3);
    frame_data_assists_free(&d0);
    frame_data_assists_free(&d);
    free(before);
    free(after);
    free(p);
}

static void test_entry_offset_bounds(void)
{
    static const int64_t vs[] = {32768, -32769};
    char *p;
    size_t n;
    unsigned char *before;
    set_up("entry_offset_bounds");
    repo(NULL, 0, NULL);
    p = src("chrdef.c");
    before = read_all(p, &n);
    for (int i = 0; i < 2; i++) REFUSED(src_patch_set_entry_offset(root, 0, IDX(0), vs[i], &W, &E), "outside");
    WROTE(src_patch_set_entry_offset(root, 0, IDX(0), frame_data_assist_offsets(root)->v[0], &W, &E), NULL);
    CHECK(same_bytes(p, before, n));
    free(before);
    free(p);
}

static void test_assist_type(void)
{
    char *p;
    size_t n;
    unsigned char *before, *after;
    StrList names = {0};
    FdAssists d;
    set_up("assist_type");
    repo1(0x00);
    p = src("sel_light.c");
    before = read_all(p, &n);
    frame_data_assist_type_names(root, &names);
    OK(src_patch_set_assist_type(root, 0, NAME("alpha"), 5, &W, &E));
    d = details(0);
    CHECK(names.n > 5 && !strcmp(slot_info(&d, "alpha")->kind, names.v[5]));
    frame_data_assists_free(&d);
    after = read_all(p, &n);
    CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 1);
    REFUSED(src_patch_set_assist_type(root, 0, NAME("alpha"), (int64_t)names.n, &W, &E), "outside");
    REFUSED(src_patch_set_assist_type(root, 0, NAME("alpha"), -1, &W, &E), "outside");
    /* a two-digit value in place of a one-digit one: spacing around it stays */
    OK(src_patch_set_assist_type(root, 0, NAME("beta"), 12, &W, &E));
    CHECK(frame_data_assist_steps(root)->n > 1 && frame_data_assist_steps(root)->v[1] == 12);
    CHECK_INT_EQ(frame_data_assist_steps(root)->n, 60 * 3);
    strlist_free(&names);
    free(before);
    free(after);
    free(p);
}

/* ==== TimerWriterTests ==== */

/* sorted(TIMER_GAUGE_SOURCES) and each character's files (frame_data_assist.c's table) */
static const struct {
    int cid;
    const char *files[3];
} TIMER_CHARS[] = {
    {0x05, {"shl05_00.c"}}, {0x07, {"s_pl07.c"}},   {0x0A, {"s_pl0a.c"}}, {0x12, {"shl12_00.c"}},
    {0x13, {"shl13_00.c"}}, {0x14, {"s_pl14.c"}},   {0x15, {"shl15_00.c"}}, {0x1C, {"s_pl1c.c"}},
    {0x1D, {"s_pl1d.c"}},   {0x2D, {"s_pl2d.c"}},   {0x2F, {"s_pl2f.c"}}, {0x31, {"s_pl31.c"}},
    {0x32, {"s_pl32.c"}},   {0x39, {"s_pl39.c"}},   {0x3A, {"s_pl3a.c"}},
};
#define N_TIMER_CHARS (sizeof TIMER_CHARS / sizeof TIMER_CHARS[0])

static void timer_repo(int cid)
{
    for (size_t i = 0; i < N_TIMER_CHARS; i++)
        if (TIMER_CHARS[i].cid == cid) {
            repo(NULL, 0, TIMER_CHARS[i].files);
            return;
        }
    util_die("no timer for %02x", cid);
}

static FdTimers timers(const char *where, int cid)
{
    FdTimers t = {0};
    frame_data_extract_timer_durations(where, cid, &t);
    return t;
}

static FdTimerDuration *timer_of(FdTimers *t, const char *macro)
{
    for (size_t i = 0; i < t->n; i++)
        if (!strcmp(t->v[i].macro, macro)) return &t->v[i];
    util_die("no timer %s", macro);
}

/* the line'th line (1-based) of the file read as text, split on "\n" */
static char *line_of(const char *path, int64_t line)
{
    char *text = util_read_text(path);
    StrList l;
    char *out;
    if (!text) util_die("cannot read %s", path);
    l = util_py_split(text, "\n");
    out = line >= 1 && (size_t)line <= l.n ? util_xstrdup(l.v[line - 1]) : util_xstrdup("");
    strlist_free(&l);
    free(text);
    return out;
}

static void test_locations_point_at_the_number(void)
{
    int patchable = 0;
    for (size_t c = 0; c < N_TIMER_CHARS; c++) {
        FdTimers t = timers(test_root(), TIMER_CHARS[c].cid);
        for (size_t i = 0; i < t.n; i++) {
            const FdTimerDuration *td = &t.v[i];
            char *path, *line, *token;
            int64_t v;
            if (td->has_frames_max && td->frames_max) {
                CHECK(!frame_data_timer_patchable(td));
                continue;
            }
            CHECK(frame_data_timer_patchable(td));
            path = join3(test_root(), "src", td->file);
            line = line_of(path, td->value_line);
            token = (size_t)td->value_col <= strlen(line) ? util_xstrndup(line + td->value_col, (size_t)td->value_len)
                                                          : util_xstrdup("");
            CHECK(frame_data_timer_number(token, &v) && v == td->frames);
            free(token);
            free(line);
            free(path);
            patchable++;
        }
        frame_data_timers_free(&t);
    }
    CHECK_INT_EQ(patchable, 21);
}

static void test_change_every_timer_and_restore(void)
{
    static const int64_t news[] = {1234, 7};
    set_up("timer_every");
    for (size_t c = 0; c < N_TIMER_CHARS; c++) {
        int cid = TIMER_CHARS[c].cid;
        FdTimers real = timers(test_root(), cid);
        for (size_t i = 0; i < real.n; i++) {
            const FdTimerDuration *td0 = &real.v[i];
            char *p;
            size_t n0;
            unsigned char *original;
            FdTimers t;
            if (!frame_data_timer_patchable(td0)) continue;
            timer_repo(cid);
            p = src(td0->file);
            original = read_all(p, &n0);
            for (int k = 0; k < 2; k++) {
                FdTimerDuration *td, *again;
                FdTimers t2;
                size_t n;
                unsigned char *before, *after;
                t = timers(root, cid);
                td = timer_of(&t, td0->macro);
                before = read_all(p, &n);
                WROTE(src_patch_set_timer_frames(root, td, news[k], &W, &E), p);
                CHECK_INT_EQ(td->frames, news[k]);
                after = read_all(p, &n);
                CHECK_INT_EQ(changed_lines((char *)before, (char *)after), 1);
                t2 = timers(root, cid);
                again = timer_of(&t2, td0->macro);
                CHECK_INT_EQ(again->frames, news[k]);
                CHECK(again->value_line == td->value_line && again->value_col == td->value_col);
                for (size_t j = 0; j < t2.n; j++) {
                    const FdTimerDuration *otd = &t2.v[j];
                    if (strcmp(otd->file, td0->file) || otd->value_line != td0->value_line)
                        CHECK_INT_EQ(otd->frames, timer_of(&real, otd->macro)->frames);
                }
                frame_data_timers_free(&t2);
                frame_data_timers_free(&t);
                free(before);
                free(after);
            }
            t = timers(root, cid);
            OK(src_patch_set_timer_frames(root, timer_of(&t, td0->macro), td0->frames, &W, &E));
            frame_data_timers_free(&t);
            if (!same_bytes(p, original, n0)) printf("    %02x %s: not restored\n", cid, td0->macro);
            CHECK(same_bytes(p, original, n0));
            free(original);
            free(p);
        }
        frame_data_timers_free(&real);
    }
}

static void test_noop(void)
{
    FdTimers t;
    FdTimerDuration *td;
    char *p;
    size_t n;
    unsigned char *before;
    set_up("timer_noop");
    timer_repo(0x12);
    t = timers(root, 0x12);
    td = timer_of(&t, "pl12_sp_field");
    p = src(td->file);
    before = read_all(p, &n);
    WROTE(src_patch_set_timer_frames(root, td, td->frames, &W, &E), NULL);
    CHECK(same_bytes(p, before, n));
    frame_data_timers_free(&t);
    free(before);
    free(p);
}

static void test_hex_stays_hex(void)
{
    FdTimers t;
    FdTimerDuration *td;
    char *p, *line;
    set_up("timer_hex");
    timer_repo(0x2F);
    t = timers(root, 0x2F);
    td = timer_of(&t, "pl2f_sp_elem_k");
    CHECK_INT_EQ(td->frames, 0x480);
    OK(src_patch_set_timer_frames(root, td, 1500, &W, &E));
    p = src(td->file);
    line = line_of(p, td->value_line);
    CHECK(strstr(line, "= 0x5DC ;") != NULL);
    free(line);
    free(p);
    frame_data_timers_free(&t);
    t = timers(root, 0x2F);
    CHECK_INT_EQ(timer_of(&t, "pl2f_sp_elem_k")->frames, 1500);
    frame_data_timers_free(&t);
}

static void test_range_timer_is_refused(void)
{
    FdTimers t;
    FdTimerDuration *td;
    char *p;
    size_t n;
    unsigned char *before;
    set_up("timer_range");
    timer_repo(0x0A);
    t = timers(root, 0x0A);
    td = timer_of(&t, "pl0a_sp_drain");
    CHECK(td->frames == 600 && td->has_frames_max && td->frames_max == 900);
    p = src(td->file);
    before = read_all(p, &n);
    REFUSED(src_patch_set_timer_frames(root, td, 500, &W, &E), "no single number");
    CHECK(same_bytes(p, before, n));
    frame_data_timers_free(&t);
    free(before);
    free(p);
}

static void test_bad_values(void)
{
    static const int64_t vs[] = {0, -5, 32768};
    FdTimers t;
    FdTimerDuration *td;
    char *p;
    size_t n;
    unsigned char *before;
    set_up("timer_bad");
    timer_repo(0x12);
    t = timers(root, 0x12);
    td = timer_of(&t, "pl12_sp_field");
    p = src(td->file);
    before = read_all(p, &n);
    for (int i = 0; i < 3; i++) REFUSED(src_patch_set_timer_frames(root, td, vs[i], &W, &E), "Sint16");
    CHECK(same_bytes(p, before, n));
    CHECK_INT_EQ(td->frames, 600);
    frame_data_timers_free(&t);
    free(before);
    free(p);
}

static void test_stale_location_is_refused(void)
{
    FdTimers t, f;
    FdTimerDuration *a, *b;
    char *p;
    size_t n;
    unsigned char *after_first;
    set_up("timer_stale");
    timer_repo(0x14);
    t = timers(root, 0x14);
    a = timer_of(&t, "pl14_sp_enou");
    b = timer_of(&t, "pl14_sp_enou_auto");
    CHECK(a->value_line == b->value_line && a->value_col == b->value_col);
    OK(src_patch_set_timer_frames(root, a, 300, &W, &E));
    p = src(a->file);
    after_first = read_all(p, &n);
    REFUSED(src_patch_set_timer_frames(root, b, 360, &W, &E), "no longer holds 240");
    CHECK(same_bytes(p, after_first, n));
    /* read again and it works */
    f = timers(root, 0x14);
    CHECK_INT_EQ(timer_of(&f, "pl14_sp_enou_auto")->frames, 300);
    OK(src_patch_set_timer_frames(root, timer_of(&f, "pl14_sp_enou_auto"), 360, &W, &E));
    frame_data_timers_free(&f);
    f = timers(root, 0x14);
    CHECK_INT_EQ(timer_of(&f, "pl14_sp_enou")->frames, 360);
    frame_data_timers_free(&f);
    frame_data_timers_free(&t);
    free(after_first);
    free(p);
}

static void test_source_moved_under_us(void)
{
    FdTimers t;
    FdTimerDuration *td;
    char *p;
    size_t n;
    unsigned char *b;
    StrBuf sb;
    set_up("timer_moved");
    timer_repo(0x12);
    t = timers(root, 0x12);
    td = timer_of(&t, "pl12_sp_field");
    p = src(td->file);
    b = read_all(p, &n);
    sb_init(&sb);
    sb_putc(&sb, '\n'); /* everything is one line lower now */
    sb_putn(&sb, (char *)b, n);
    put_bytes(p, sb.s, sb.len);
    sb_free(&sb);
    REFUSED(src_patch_set_timer_frames(root, td, 700, &W, &E), "read the timers again");
    frame_data_timers_free(&t);
    free(b);
    free(p);
}

static void test_crlf(void)
{
    FdTimers t;
    char *p;
    size_t n, m;
    unsigned char *before, *after;
    set_up("timer_crlf");
    timer_repo(0x12);
    t = timers(root, 0x12);
    p = src(timer_of(&t, "pl12_sp_field")->file);
    frame_data_timers_free(&t);
    replace_in_file(p, "\n", "\r\n");
    before = read_all(p, &n);
    t = timers(root, 0x12);
    OK(src_patch_set_timer_frames(root, timer_of(&t, "pl12_sp_field"), 450, &W, &E));
    frame_data_timers_free(&t);
    after = read_all(p, &m);
    CHECK_INT_EQ(count_sub(after, m, "\r\n"), count_sub(before, n, "\r\n"));
    CHECK_INT_EQ(count_sub(after, m, "\n"), count_sub(after, m, "\r\n"));
    t = timers(root, 0x12);
    CHECK_INT_EQ(timer_of(&t, "pl12_sp_field")->frames, 450);
    frame_data_timers_free(&t);
    free(before);
    free(after);
    free(p);
}

/* ==== OverridesTests: move_catalog's override files, in a scratch folder (never the real move_overrides/) ==== */

static char *odir;     /* the scratch override folder */
static char *real_dir; /* tools/move_editor/move_overrides */
static char *oerr;

static void overrides_set_up(const char *name)
{
    set_up(name);
    free(odir);
    odir = util_xstrdup(root);
    free(real_dir);
    real_dir = join3(test_root(), "tools/move_editor", "move_overrides");
}

static StrList real_files(void)
{
    return util_list_dir(real_dir, "char_*.json");
}

static bool listing_is(const char *dir, const char *const *want)
{
    StrList all = util_list_dir(dir, "*");
    bool same = list_is(&all, want);
    strlist_free(&all);
    return same;
}

static bool saved_at(const char *file, int line, int cid, const PyJson *data, bool want_written)
{
    StrList w = {0};
    bool ok = move_catalog_save_overrides(odir, cid, data, &w, &oerr);
    test_check(file, line, ok, "save_overrides succeeds");
    if (!ok) {
        printf("    %s\n", oerr);
        free(oerr);
        oerr = NULL;
    } else if (want_written) {
        char *path = move_catalog_override_path(odir, cid);
        test_check(file, line, w.n == 1 && !strcmp(w.v[0], path), "save_overrides wrote [path]");
        free(path);
    } else {
        test_check(file, line, w.n == 0, "save_overrides wrote []");
    }
    strlist_free(&w);
    return ok;
}
#define SAVED(cid, data, wrote) saved_at(__FILE__, __LINE__, (cid), (data), (wrote))

static PyJson *json_of(const char *text)
{
    PyJson *v = pyjson_loads(text, strlen(text), NULL);
    if (!v) util_die("bad JSON %s", text);
    return v;
}

static void test_there_are_56_files(void)
{
    StrList f;
    overrides_set_up("ovr_56");
    f = real_files();
    CHECK_INT_EQ(f.n, 56);
    strlist_free(&f);
}

static void test_load_and_save_unchanged_is_byte_identical_for_all_56(void)
{
    StrList f;
    overrides_set_up("ovr_unchanged");
    f = real_files();
    for (size_t i = 0; i < f.n; i++) {
        char *from = backup_git_path_join(real_dir, f.v[i]), *dst = backup_git_path_join(odir, f.v[i]);
        int64_t cid;
        char hex[8];
        size_t n;
        unsigned char *before;
        unsigned long long mt;
        PyJson *data;
        StrList all, chars;
        memcpy(hex, f.v[i] + 5, 2);
        hex[2] = 0;
        if (!util_py_int(hex, 16, &cid)) util_die("bad name %s", f.v[i]);
        copy_file(from, dst);
        before = read_all(dst, &n);
        mt = mtime_ns(dst);
        data = move_catalog_load_overrides(odir, (int)cid);
        CHECK(pyjson_obj_len(data) > 0);
        SAVED((int)cid, data, false);
        CHECK(same_bytes(dst, before, n));
        CHECK(mtime_ns(dst) == mt);
        all = util_list_dir(odir, "*");
        chars = util_list_dir(odir, "char_*.json");
        CHECK_INT_EQ(all.n, chars.n);
        strlist_free(&all);
        strlist_free(&chars);
        pyjson_free(data);
        free(before);
        free(from);
        free(dst);
    }
    strlist_free(&f);
}

static void test_the_dump_layout_is_the_files_layout(void)
{
    StrList f, odd = {0};
    static const char *const want[] = {"char_00.json", NULL};
    overrides_set_up("ovr_layout");
    f = real_files();
    for (size_t i = 0; i < f.n; i++) {
        char *path = backup_git_path_join(real_dir, f.v[i]), *dump;
        size_t n;
        unsigned char *raw = read_all(path, &n);
        PyJson *v = pyjson_loads((char *)raw, n, NULL);
        if (!v) util_die("bad JSON in %s", path);
        dump = move_catalog_dump_overrides(v);
        if (strlen(dump) != n || memcmp(dump, raw, n)) strlist_push(&odd, f.v[i]);
        free(dump);
        pyjson_free(v);
        free(raw);
        free(path);
    }
    CHECK(list_is(&odd, want));
    strlist_free(&odd);
    strlist_free(&f);
}

static void test_changed_data_is_written_and_read_back(void)
{
    static const char *const only[] = {"char_05.json", NULL};
    char *from, *dst, *dump;
    PyJson *data, *traits, *old, *back;
    size_t n;
    unsigned char *raw;
    overrides_set_up("ovr_changed");
    from = backup_git_path_join(real_dir, "char_05.json");
    dst = backup_git_path_join(odir, "char_05.json");
    copy_file(from, dst);
    data = move_catalog_load_overrides(odir, 5);
    old = pyjson_obj_get(data, "traits");
    traits = old ? pyjson_copy(old) : pyjson_new_array();
    pyjson_arr_append(traits, pyjson_new_cstr("A new line, with an accent: \xc3\xa9, and a quote \"."));
    pyjson_obj_set(data, "traits", traits);
    SAVED(5, data, true);
    back = move_catalog_load_overrides(odir, 5);
    CHECK(pyjson_equal(back, data));
    raw = read_all(dst, &n);
    CHECK(n >= 2 && !memcmp(raw + n - 2, "}\n", 2));
    CHECK(!memchr(raw, '\r', n));
    CHECK(strstr((char *)raw, "\xc3\xa9") != NULL); /* not \u-escaped */
    dump = move_catalog_dump_overrides(data);
    CHECK(strlen(dump) == n && !memcmp(dump, raw, n));
    CHECK(listing_is(odir, only)); /* no temp file left */
    free(dump);
    free(raw);
    pyjson_free(back);
    pyjson_free(data);
    free(from);
    free(dst);
}

static void test_new_file_and_empty_data(void)
{
    PyJson *empty = json_of("{}"), *moves = json_of("{\"moves\": {\"sp_x\": {\"name\": \"X\"}}}"), *back;
    char *path;
    overrides_set_up("ovr_new");
    path = move_catalog_override_path(odir, 0x20);
    SAVED(0x20, empty, false);
    CHECK(!util_file_exists(path));
    SAVED(0x20, moves, true);
    back = move_catalog_load_overrides(odir, 0x20);
    CHECK(pyjson_equal(back, moves));
    pyjson_free(back);
    /* emptying an existing file writes {} */
    SAVED(0x20, empty, true);
    back = move_catalog_load_overrides(odir, 0x20);
    CHECK(pyjson_equal(back, empty));
    pyjson_free(back);
    pyjson_free(empty);
    pyjson_free(moves);
    free(path);
}

static void test_broken_file_is_replaced(void)
{
    PyJson *fp = json_of("{\"full_page\": true}"), *back;
    char *path;
    overrides_set_up("ovr_broken");
    path = move_catalog_override_path(odir, 0x21);
    put_bytes(path, "{ not json", 10);
    SAVED(0x21, fp, true);
    back = move_catalog_load_overrides(odir, 0x21);
    CHECK(pyjson_equal(back, fp));
    pyjson_free(back);
    pyjson_free(fp);
    free(path);
}

static void test_bad_data_touches_nothing(void)
{
    static const char *const only[] = {"char_22.json", NULL};
    PyJson *list = json_of("[1, 2]");
    char *path;
    size_t n;
    unsigned char *before;
    StrList w = {0};
    overrides_set_up("ovr_bad");
    path = move_catalog_override_path(odir, 0x22);
    put_bytes(path, "{\"full_page\": true}\n", 20);
    before = read_all(path, &n);
    CHECK(!move_catalog_save_overrides(odir, 0x22, list, &w, &oerr));
    CHECK(oerr && util_startswith(oerr, "TypeError"));
    free(oerr);
    oerr = NULL;
    /* save_overrides(0x22, {"x": {1, 2}}) stays in Python: a set has no PyJson form */
    CHECK(same_bytes(path, before, n));
    CHECK(listing_is(odir, only));
    strlist_free(&w);
    pyjson_free(list);
    free(before);
    free(path);
}

/* ==== MissingFileTests ==== */

static void test_no_fallback_to_another_tree(void)
{
    set_up("missing");
    CHECK(!src_patch_set_assist(root, 0, NAME("alpha"), "pl00_sp_hadou", INT(1), true, &W, &E));
    CHECK(E.type && !strcmp(E.type, "SrcPatchError"));
    src_patch_err_free(&E);
}

/* ==== the C's own: the exact texts of the refusals the Python tests match only in part ==== */

static void test_exact_messages(void)
{
    char *p, *want;
    set_up("exact");
    repo1(0x00);
    CHECK(!src_patch_set_assist(root, 0, NAME("nope"), NULL, NONE, true, &W, &E));
    CHECK_STR_EQ(E.msg, "unknown assist slot 'nope' (expected one of alpha, beta, gamma)");
    src_patch_err_free(&E);
    CHECK(!src_patch_set_assist(root, 0, NAME("alpha"), "pl01_sp_x", NONE, true, &W, &E));
    CHECK_STR_EQ(E.msg, "'pl01_sp_x' is not a pl00_sp_* move");
    src_patch_err_free(&E);
    CHECK(!src_patch_set_assist(root, 2, NAME("alpha"), NULL, INT(1), true, &W, &E));
    p = src("s_pl02.c");
    {
        char *r = code_timing_py_repr_str(p);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "cannot read %s: [Errno 2] No such file or directory: %s", p, r);
        want = sb_take(&sb);
        free(r);
    }
    CHECK_STR_EQ(E.msg, want);
    src_patch_err_free(&E);
    free(want);
    free(p);
    CHECK(!src_patch_set_unison(root, 0, NAME("gamma"), "pl00_sp_hadou", NONE, INT(7), true, &W, &E));
    CHECK_STR_EQ(E.msg, "pl00_sp_unison names no move for slot 7");
    src_patch_err_free(&E);
}

void suite_src_patch(void)
{
    test_switch_layout_changes_move_and_strength();
    test_only_the_value_changes();
    test_noop_writes_nothing();
    test_table_layout_with_pairs();
    test_bare_table_has_no_level();
    test_unison_switch_layout();
    test_shared_assignment_is_refused();
    test_element_slot_needs_an_entry();
    test_bad_input();
    test_crlf_files_keep_their_line_endings();

    test_assist_change_reaches_the_counter();
    test_unison_change_reaches_gattai();
    test_element_entry_reaches_the_same_entry_of_gattai();
    test_twin_false_leaves_the_twin_alone();
    test_diverging_twin_is_refused();
    test_noop_does_not_look_at_the_twin();
    test_missing_twin_is_refused();
    test_twin_sharing_where_the_main_routine_does_not();
    test_crlf_and_spacing_survive_in_both_routines();
    test_sweep_assist_against_zero();
    test_sweep_unison_against_gattai();

    test_reader_shows_the_counter();
    test_counter_edit_leaves_the_assist();
    test_editing_the_counter_to_match_unlocks_the_twin();
    test_level_only_counter_difference();
    test_noop_and_refusals();
    test_all_59_characters();

    test_entry_offset();
    test_entry_offset_bounds();
    test_assist_type();

    test_locations_point_at_the_number();
    test_change_every_timer_and_restore();
    test_noop();
    test_hex_stays_hex();
    test_range_timer_is_refused();
    test_bad_values();
    test_stale_location_is_refused();
    test_source_moved_under_us();
    test_crlf();

    test_there_are_56_files();
    test_load_and_save_unchanged_is_byte_identical_for_all_56();
    test_the_dump_layout_is_the_files_layout();
    test_changed_data_is_written_and_read_back();
    test_new_file_and_empty_data();
    test_broken_file_is_replaced();
    test_bad_data_touches_nothing();

    test_no_fallback_to_another_tree();

    test_exact_messages();
    strlist_free(&W);
    frame_data_clear_source_caches();
}
