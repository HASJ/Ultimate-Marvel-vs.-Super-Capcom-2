/* test_app_balance_doc: Save writes its changes into the balance document (app_balance_doc.c, lib/balance_doc.c).
 *
 * Each case is a real edit of Ryu's data (the Hitstop of an attack row that one move of the move tree lists alone, so
 * that the item is "Hitstop A to B") and a real Save with game_root set to a scratch copy under test_tmp(): pl00's data
 * and source files, the stage files, include/ and a document at docs/balance/capcom/ryu.md, a small one with two characters
 * (Ryu and Ken); one case starts with Ken's real file alone, so that the Save makes Ryu's. The Save runs on a source
 * stage and a backup manager of that copy, with the movelist measurement off and no PL00_DAT.BIN, so nothing outside
 * the copy is written; the suite checks at its end that the real documents of Ryu and Ken are byte equal. After every
 * Save into a document, every line the editor does not own ("(move editor)" at its end) is byte equal to the document
 * before, in its order.
 *
 * A Save that makes a character's file also adds it to the list in docs/balance/README.md: once for Ryu (Capcom) and
 * once for Cyclops (Marvel), each on a scratch README, and balance_doc_list_add on scratch READMEs for the order, a
 * line already there, a missing group, a missing README and the line ends. The repository's README is checked byte equal
 * at the end. */
#include "app_test.h"

#include <inttypes.h>
#include <stdarg.h>

#include "balance_doc.h"
#include "session.h"
#include "src_regions.h"

void suite_app_balance_doc(void);

#define RYU_DOC BALANCE_DOC_DIR "/capcom/ryu.md"
#define KEN_DOC BALANCE_DOC_DIR "/capcom/ken.md"

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

/* ---- the scratch root ---- */

static char root[MAX_PATH];

static char *in_root(const char *rel)
{
    char *p = util_path_join(root, rel);
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

static char *in_repo(const char *rel)
{
    char *p = util_path_join(test_root(), rel);
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

static void mkparent(const char *path)
{
    char *dir = util_xstrdup(path);
    char *slash = strrchr(dir, '\\');
    if (slash) {
        *slash = 0;
        util_mkdirs(dir);
    }
    free(dir);
}

static void copy_in(const char *rel)
{
    char *src = in_repo(rel), *dst = in_root(rel);
    if (util_file_exists(src)) {
        mkparent(dst);
        SetFileAttributesA(dst, FILE_ATTRIBUTE_NORMAL);
        CHECK(CopyFileA(src, dst, FALSE));
    }
    free(src);
    free(dst);
}

static void copy_tree(const char *src, const char *dst)
{
    util_mkdirs(dst);
    char *pat = fmt("%s\\*", src);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *s = fmt("%s\\%s", src, fd.cFileName), *d = fmt("%s\\%s", dst, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { /* never followed */
        } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            copy_tree(s, d);
        } else {
            CHECK(CopyFileA(s, d, FALSE));
        }
        free(s);
        free(d);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* deletes a folder under test_tmp(); a link is removed as a link and never entered */
static void remove_tree(const char *dir)
{
    size_t n = strlen(test_tmp());
    if (_strnicmp(dir, test_tmp(), n) || (dir[n] != '\\' && dir[n] != '/')) {
        CHECK(0);
        return;
    }
    DWORD attr = GetFileAttributesA(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if (attr & FILE_ATTRIBUTE_REPARSE_POINT) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    char *pat = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char *p = fmt("%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryA(p);
                else DeleteFileA(p);
            } else {
                SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) remove_tree(p);
                else DeleteFileA(p);
            }
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* the files a Save of the character reads, writes or backs up (no PLxx_DAT.BIN: the DAT is not installed) */
static void fresh_root(int id)
{
    remove_tree(root);
    util_mkdirs(root);
    static const char *const data[4] = {"data/char_%02x.c", "data/frame_box%02x.c", "data/hit_%02x.c",
                                        "data/hit_dt%02x.c"};
    for (int i = 0; i < 4; i++) {
        char rel[64];
        snprintf(rel, sizeof rel, data[i], (unsigned)id);
        copy_in(rel);
    }
    StrList files = src_stage_files_at(test_root(), id);
    for (size_t i = 0; i < files.n; i++) copy_in(files.v[i]);
    strlist_free(&files);
    for (int f = 0; f < SRC_FILE_COUNT; f++) copy_in(src_files[f].slash); /* the game source files of the rule tables: engine files and row files (lib/src_regions.h) */
    char ov[64];
    snprintf(ov, sizeof ov, "tools/move_editor/move_overrides/char_%02x.json", (unsigned)id);
    copy_in(ov);
    char *inc = in_repo("include"), *dinc = in_root("include");
    copy_tree(inc, dinc);
    free(inc);
    free(dinc);
}

static char *doc_path(void)
{
    return in_root(RYU_DOC);
}

static void put_doc(const char *text)
{
    char *p = doc_path();
    mkparent(p);
    SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
    CHECK(util_write_bytes(p, text, strlen(text)));
    free(p);
}

/* the file's text, malloc'ed, or NULL when it cannot be read; frees p */
static char *text_at(char *p)
{
    size_t n = 0;
    unsigned char *b = util_file_exists(p) ? util_read_bytes(p, &n) : NULL;
    free(p);
    char *s = b ? util_xstrndup((const char *)b, n) : NULL;
    free(b);
    return s;
}

static char *read_doc(void)
{
    char *s = text_at(doc_path());
    return s ? s : util_xstrdup("(no document)");
}

/* a document of the repository, or "(no document)" */
static char *real_doc(const char *rel)
{
    char *s = text_at(in_repo(rel));
    return s ? s : util_xstrdup("(no document)");
}

/* text with every "\n" as "\r\n" */
static char *crlf(const char *text)
{
    StrBuf sb;
    sb_init(&sb);
    for (const char *p = text; *p; p++) {
        if (*p == '\n') sb_putc(&sb, '\r');
        sb_putc(&sb, *p);
    }
    return sb_take(&sb);
}

/* ---- the document's lines: what the editor does not own is byte equal, in its order ---- */

typedef VEC(char *) Lines; /* each line with its line end */

static Lines split(const char *text)
{
    Lines l = {0};
    for (const char *p = text; *p;) {
        const char *e = strchr(p, '\n');
        e = e ? e + 1 : p + strlen(p);
        char *line = util_xstrndup(p, (size_t)(e - p));
        VEC_PUSH(&l, line);
        p = e;
    }
    return l;
}

static void lines_free(Lines *l)
{
    for (size_t i = 0; i < l->n; i++) free(l->v[i]);
    VEC_FREE(l);
}

static bool owned_line(const char *line)
{
    size_t n = strlen(line);
    while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) n--;
    size_t s = strlen(BALANCE_DOC_SUFFIX);
    return n >= s && !memcmp(line + n - s, BALANCE_DOC_SUFFIX, s);
}

/* every line of before is in after, byte equal and in its order; after has only owned lines and blank lines besides;
 * the last line of before may have gained a line end */
static void check_unowned(const char *before, const char *after)
{
    Lines a = split(before), b = split(after);
    size_t j = 0;
    bool ok = true;
    for (size_t i = 0; i < b.n && ok; i++) {
        const char *line = b.v[i];
        if (j < a.n && (!strcmp(line, a.v[j]) || (j + 1 == a.n && util_startswith(line, a.v[j]) && !strchr(a.v[j], '\n')))) {
            j++;
            continue;
        }
        if (owned_line(line)) continue;
        char *t = util_py_strip(line);
        ok = !*t;
        if (!ok) fprintf(stderr, "app_balance_doc: a line the editor does not own changed or came: \"%s\"\n", t);
        free(t);
    }
    if (j != a.n) fprintf(stderr, "app_balance_doc: line %zu of the document before is gone: \"%s\"\n", j + 1, a.v[j]);
    CHECK(ok && j == a.n);
    lines_free(&a);
    lines_free(&b);
}

static void check_doc(const char *want)
{
    char *got = read_doc();
    if (strcmp(got, want)) fprintf(stderr, "app_balance_doc: the document is\n%s\n--- want ---\n%s\n--- end ---\n", got, want);
    CHECK_STR_EQ(got, want);
    free(got);
}

/* ---- the editor on the scratch root ---- */

static SrcStage *aside_stage, *scratch_stage;
static AppTestMsgs msgs;
static int clock_n;

static void scratch_clock(struct tm *now, void *ctx)
{
    (void)ctx;
    memset(now, 0, sizeof *now);
    now->tm_year = 126;
    now->tm_mon = 11;
    now->tm_mday = 11;
    now->tm_hour = 12 + clock_n / 3600;
    now->tm_min = clock_n / 60 % 60;
    now->tm_sec = clock_n % 60;
    clock_n++;
}

/* the character on the scratch root, the switch on; NULL (after a failed CHECK) when it did not open */
static App *open_app_on(int id)
{
    fresh_root(id);
    App *app = app_test_shared_get(id);
    if (!app) return NULL;
    app_test_record_msgs(app->tk, &msgs);
    app->game_root = root;
    tkc_var_set(app->tk, app->var_update_ml, "0");
    tkc_var_set(app->tk, app->var_balance_doc, "1");
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, root);
    app->backup_mgr.clock = scratch_clock;
    app->backup_mgr.clock_ctx = NULL;
    SrcStage *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool ok = src_stage_open(st, root, app->char_id, &e);
    if (!ok) fprintf(stderr, "app_balance_doc: stage: %s\n", e.msg ? e.msg : "?");
    CHECK(ok);
    src_patch_err_free(&e);
    if (!ok) {
        free(st);
        app_test_shared_end();
        return NULL;
    }
    aside_stage = app->src_stage;
    app->src_stage = scratch_stage = st;
    app_capture_baseline(app);
    return app;
}

static App *open_app(void)
{
    return open_app_on(0x00);
}

/* the editor gets its own stage and backups back; a Save changed its baseline, so the next test loads Ryu again */
static void end_app(App *app)
{
    tkc_var_set(app->tk, app->var_balance_doc, "1");
    app->balance_doc_pending = 0;
    app->balance_list_pending = 0;
    app_test_shared_taint();
    app_test_shared_end();
    if (app->src_stage == scratch_stage) {
        src_stage_close(scratch_stage);
        free(scratch_stage);
        app->src_stage = aside_stage;
    } else if (aside_stage) {
        src_stage_close(aside_stage);
        free(aside_stage);
    }
    aside_stage = scratch_stage = NULL;
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, app->repo_root);
    char *p = doc_path();
    SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
    free(p);
}

/* The attack row the cases edit: the first that one move of the tree lists as its only attack row, with an input. */
typedef struct {
    int64_t row;
    const SgEntry *move;
} Target;

static bool find_target(App *app, Target *t)
{
    for (int64_t r = 1; r < (int64_t)app->char_data->hit_data.n; r++) {
        AppChange c = {0};
        c.atck_no = r;
        c.index = -1;
        const SgEntry *e = app_changes_move_of(app, &c);
        if (!e || !e->input || !*e->input || !e->name || !strcmp(e->name, e->input)) continue;
        size_t hits = 0;
        for (size_t i = 0; i < e->items.n; i++) hits += !strcmp(e->items.v[i]->kind, "hit");
        bool anims = false;
        for (size_t i = 0; i < e->items.n; i++) anims |= !strcmp(e->items.v[i]->kind, "anim");
        if (hits != 1 || !anims) continue;
        t->row = r;
        t->move = e;
        return true;
    }
    return false;
}

/* the row's Hitstop to value through the hit form; its value before in *before */
static bool set_hitstop(App *app, int64_t row, int64_t value, int64_t *before)
{
    app_select_atck_no(app, row, false);
    app_sync_hit_data_to_ui(app);
    HitData *hd = app_current_hit_data(app);
    if (!hd || app->no_active_hit_data || hd - app->char_data->hit_data.v != row) return false;
    if (before) *before = hd->hit_stop;
    tkc_var_set_int(app->tk, app->var_hd_hit_stop, value);
    return app_on_hit_data_changed(app) && hd->hit_stop == value;
}

static bool output_has(App *app, const char *text)
{
    char *out = app_output_text(app);
    bool has = strstr(out, text) != NULL;
    if (!has) fprintf(stderr, "app_balance_doc: the Output pane has no \"%s\"\n", text);
    free(out);
    return has;
}

/* the text of the pane's last "Balance document:" line (valid until the next call) */
static const char *app_balance_doc_last_line(App *app)
{
    static char line[512];
    char *out = app_output_text(app);
    const char *at = NULL;
    for (const char *p = out; (p = strstr(p, "Balance document:")) != NULL; p++) at = p;
    snprintf(line, sizeof line, "%.*s", at ? (int)strcspn(at, "\n") : 0, at ? at : "");
    free(out);
    return line;
}

#define REQUIRE(cond)        \
    do {                     \
        bool ok_ = (cond);   \
        CHECK(ok_);          \
        if (!ok_) {          \
            end_app(app);    \
            return;          \
        }                    \
    } while (0)

#define OPEN_TARGET()                    \
    App *app = open_app();               \
    CHECK(app != NULL);                  \
    if (!app) return;                    \
    Target t;                            \
    REQUIRE(find_target(app, &t));       \
    char *input = util_xstrdup(t.move->input), *name = util_xstrdup(t.move->name)

/* the small document: Ryu with a wanted item and the move's item, then Ken; mid goes under the move's item, ryu_end
 * at the end of Ryu's section */
static char *small_doc(const char *input, const char *mid, const char *ryu_end)
{
    return fmt("# Capcom\n\n## Ryu\n\n- [] Make the fireball faster\n  - Startup 10\n- %s\n  - [] Wall bounce on hit\n%s"
               "- 2LK\n  - [x] Reduce pushback%s\n\n## Ken\n\n- %s\n  - [x] Hitstop 1 to 2 (move editor)\n\n# Marvel\n\n"
               "## Sentinel\n\n- Fly\n",
               input, mid, ryu_end, input);
}

/* ---- the cases ---- */

/* The switch off: a Save leaves the document byte equal and says nothing of it. */
static void test_switch_off_leaves_the_document(void)
{
    OPEN_TARGET();
    char *doc = small_doc(input, "", "");
    put_doc(doc);
    tkc_var_set(app->tk, app->var_balance_doc, "0");
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 33, &before));
    CHECK(app_save_all(app));
    check_doc(doc);
    char *out = app_output_text(app);
    CHECK(strstr(out, "Balance document") == NULL);
    free(out);
    CHECK(!app->balance_doc_pending);
    free(doc);
    free(input);
    free(name);
    end_app(app);
}

/* A change under a move the document has: a done item at the end of the move's items, the Output line, the modder's
 * lines and Ken's line of the same words untouched. */
static void test_change_under_an_existing_move(void)
{
    OPEN_TARGET();
    char *doc = small_doc(input, "", "");
    put_doc(doc);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 33, &before));
    if (before == 33) REQUIRE(set_hitstop(app, t.row, 34, NULL));
    int64_t after = before == 33 ? 34 : 33;
    CHECK(app_save_all(app));
    char *line = fmt("  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n", before, after);
    char *want = small_doc(input, line, "");
    check_doc(want);
    check_unowned(doc, want);
    CHECK(output_has(app, "Balance document: 1 line under Ryu"));
    CHECK(app->balance_doc_pending == UINT64_C(1)); /* Ryu's, character 0 */
    CHECK_INT_EQ(msgs.count, 0);
    free(line);
    free(want);
    free(doc);
    free(input);
    free(name);
    end_app(app);
}

/* A move the section has no item for gets one at the end of the section, named by its input and its name; the same
 * field saved twice keeps one line with the first old value and the newest; saved back at its first value, the line
 * and the item the editor made go, and the document is byte equal to what it was. */
static void test_new_move_item_same_field_twice_and_back(void)
{
    OPEN_TARGET();
    char *doc = fmt("# Capcom\n\n## Ryu\n\n- 2LK\n  - [x] Reduce pushback\n\n## Ken\n\n- 5HK\n  - [] Wall bounce\n");
    put_doc(doc);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 40, &before));
    if (before == 40) REQUIRE(set_hitstop(app, t.row, 41, NULL));
    int64_t first = before == 40 ? 41 : 40, second = first + 2;
    CHECK(app_save_all(app));
    char *want = fmt("# Capcom\n\n## Ryu\n\n- 2LK\n  - [x] Reduce pushback\n- %s (%s) (move editor)\n"
                     "  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n\n## Ken\n\n- 5HK\n  - [] Wall bounce\n",
                     input, name, before, first);
    check_doc(want);
    check_unowned(doc, want);
    free(want);
    /* the same field again */
    REQUIRE(set_hitstop(app, t.row, second, NULL));
    CHECK(app_save_all(app));
    want = fmt("# Capcom\n\n## Ryu\n\n- 2LK\n  - [x] Reduce pushback\n- %s (%s) (move editor)\n"
               "  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n\n## Ken\n\n- 5HK\n  - [] Wall bounce\n",
               input, name, before, second);
    check_doc(want);
    check_unowned(doc, want);
    free(want);
    /* back at its first value */
    REQUIRE(set_hitstop(app, t.row, before, NULL));
    CHECK(app_save_all(app));
    check_doc(doc);
    CHECK(output_has(app, "Balance document: 0 lines under Ryu; 1 removed"));
    free(doc);
    free(input);
    free(name);
    end_app(app);
}

/* A modder's line with the same words as the editor's is left alone: the editor writes a line of its own beside it,
 * and a Save back at the first value removes only its own. */
static void test_modders_line_with_the_same_words(void)
{
    OPEN_TARGET();
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 50, &before));
    if (before == 50) REQUIRE(set_hitstop(app, t.row, 51, NULL));
    int64_t after = before == 50 ? 51 : 50;
    char *mine = fmt("  - [x] Hitstop %" PRId64 " to %" PRId64 "\n", before, after);
    char *doc = small_doc(input, mine, "");
    put_doc(doc);
    CHECK(app_save_all(app));
    char *both = fmt("%s  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n", mine, before, after);
    char *want = small_doc(input, both, "");
    check_doc(want);
    check_unowned(doc, want);
    REQUIRE(set_hitstop(app, t.row, before, NULL));
    CHECK(app_save_all(app));
    check_doc(doc);
    free(want);
    free(both);
    free(mine);
    free(doc);
    free(input);
    free(name);
    end_app(app);
}

/* ---- the README's list ---- */

#define LIST_HEAD "# Balance\n\n## Files\n\n- [system.md](system.md): the rules every character plays by\n"
#define LIST_TAIL "\n## A character's file\n\n- It starts with a `# Name` heading\n"

static void put_list(const char *text)
{
    char *p = in_root(BALANCE_DOC_LIST);
    mkparent(p);
    CHECK(util_write_bytes(p, text, strlen(text)));
    free(p);
}

static void check_list(const char *want)
{
    char *got = text_at(in_root(BALANCE_DOC_LIST));
    CHECK_STR_EQ(got ? got : "(no README)", want);
    free(got);
}

/* A character no file names (Ryu beside Ken's real file) gets capcom/ryu.md, with its heading and the move's item under it;
 * Ken's file is byte equal. The README gets Ryu's line under Capcom, in order, once. */
static void test_character_with_no_file(void)
{
    OPEN_TARGET();
    copy_in(KEN_DOC);
    put_list(LIST_HEAD "- Capcom\n  - [Ken](capcom/ken.md)\n  - [Strider Hiryu](capcom/strider-hiryu.md)\n- Marvel\n"
                       "  - [Magneto](marvel/magneto.md)\n" LIST_TAIL);
    const char *listed = LIST_HEAD "- Capcom\n  - [Ken](capcom/ken.md)\n  - [Ryu](capcom/ryu.md)\n"
                                   "  - [Strider Hiryu](capcom/strider-hiryu.md)\n- Marvel\n  - [Magneto](marvel/magneto.md)\n"
                         LIST_TAIL;
    char *ken = text_at(in_root(KEN_DOC));
    REQUIRE(ken != NULL);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 60, &before));
    if (before == 60) REQUIRE(set_hitstop(app, t.row, 61, NULL));
    int64_t after = before == 60 ? 61 : 60;
    CHECK(app_save_all(app));
    char *want = fmt("# Ryu\n\n- %s (%s) (move editor)\n  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n",
                     input, name, before, after);
    check_doc(want);
    CHECK(output_has(app, "Balance document: 1 line under Ryu; added to the list in docs/balance/README.md under "
                          "Capcom"));
    check_list(listed);
    CHECK(app->balance_list_pending == UINT64_C(1));
    char *ken_after = text_at(in_root(KEN_DOC));
    CHECK(ken_after && !strcmp(ken_after, ken));
    free(ken_after);
    /* the file is there now: the next Save says nothing of the list and leaves it */
    REQUIRE(set_hitstop(app, t.row, after + 2, NULL));
    CHECK(app_save_all(app));
    check_list(listed);
    CHECK_STR_EQ(app_balance_doc_last_line(app), "Balance document: 1 line under Ryu");
    free(ken);
    free(want);
    free(input);
    free(name);
    end_app(app);
}

/* A Marvel character's new file: without a Marvel group the README is left as it was and the Output line says so; with
 * one, the line goes in the middle of the group. */
static void test_marvel_character_with_no_file(void)
{
    App *app = open_app_on(0x06); /* Cyclops */
    CHECK(app != NULL);
    if (!app) return;
    Target t;
    REQUIRE(find_target(app, &t));
    const char *no_group = LIST_HEAD "- Capcom\n  - [Ryu](capcom/ryu.md)\n" LIST_TAIL;
    put_list(no_group);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 60, &before));
    if (before == 60) REQUIRE(set_hitstop(app, t.row, 61, NULL));
    CHECK(app_save_all(app));
    CHECK(output_has(app, "Balance document: 1 line under Cyclops; not listed: docs/balance/README.md has no group for "
                          "it (Marvel)"));
    check_list(no_group);
    CHECK(!app->balance_list_pending);

    char *made = in_root(BALANCE_DOC_DIR "/marvel/cyclops.md"); /* in the company's folder, made for it */
    CHECK(util_file_exists(made));
    CHECK(DeleteFileA(made));
    free(made);
    put_list(LIST_HEAD "- Capcom\n  - [Ryu](capcom/ryu.md)\n- Marvel\n  - [Cable](marvel/cable.md)\n  - [Magneto](marvel/magneto.md)\n"
             LIST_TAIL);
    REQUIRE(set_hitstop(app, t.row, 70, NULL));
    CHECK(app_save_all(app));
    CHECK(output_has(app, "added to the list in docs/balance/README.md under Marvel"));
    check_list(LIST_HEAD "- Capcom\n  - [Ryu](capcom/ryu.md)\n- Marvel\n  - [Cable](marvel/cable.md)\n  - [Cyclops](marvel/cyclops.md)\n"
                         "  - [Magneto](marvel/magneto.md)\n" LIST_TAIL);
    CHECK(app->balance_list_pending == UINT64_C(1) << 0x06);
    end_app(app);
}

/* The list alone, on scratch READMEs: order, a line that is there, a missing group or README, the line ends. */
static void test_list_lines(void)
{
    remove_tree(root);
    util_mkdirs(root);
    CHECK_INT_EQ(balance_doc_list_add(root, "Ryu", "ryu.md"), BALANCE_LIST_NO_README);
    char *path = in_root(BALANCE_DOC_LIST);
    CHECK(!util_file_exists(path));
    free(path);

    /* first, last and into an empty group; "M. Bison" sorts before "Mega Man" */
    put_list("- Capcom\n  - [Mega Man](mega-man.md)\n- Marvel\n\n## A character's file\n");
    CHECK_INT_EQ(balance_doc_list_add(root, "M. Bison", "m-bison.md"), BALANCE_LIST_ADDED);
    CHECK_INT_EQ(balance_doc_list_add(root, "Zangief", "zangief.md"), BALANCE_LIST_ADDED);
    CHECK_INT_EQ(balance_doc_list_add(root, "Storm", "storm.md"), BALANCE_LIST_ADDED);
    const char *full = "- Capcom\n  - [M. Bison](m-bison.md)\n  - [Mega Man](mega-man.md)\n  - [Zangief](zangief.md)\n"
                       "- Marvel\n  - [Storm](storm.md)\n\n## A character's file\n";
    check_list(full);
    CHECK_INT_EQ(balance_doc_list_add(root, "Zangief", "zangief.md"), BALANCE_LIST_THERE);
    check_list(full);

    put_list("- Marvel\n  - [Storm](storm.md)\n");
    CHECK_INT_EQ(balance_doc_list_add(root, "Ryu", "ryu.md"), BALANCE_LIST_NO_GROUP);
    CHECK_INT_EQ(balance_doc_list_add(root, "Abyss (Form 1)", "abyss-form-1.md"), BALANCE_LIST_NO_GROUP);
    check_list("- Marvel\n  - [Storm](storm.md)\n");

    /* CRLF stays CRLF; a last line with no line end gets one before the new line follows it */
    put_list("# Balance\r\n- Capcom\r\n  - [Akuma](akuma.md)\r\n- Marvel\r\n  - [Cable](cable.md)");
    CHECK_INT_EQ(balance_doc_list_add(root, "Venom", "venom.md"), BALANCE_LIST_ADDED);
    check_list("# Balance\r\n- Capcom\r\n  - [Akuma](akuma.md)\r\n- Marvel\r\n  - [Cable](cable.md)\r\n"
               "  - [Venom](venom.md)\r\n");

    put_list("- Capcom\n  - [Ken](ken.md)\n");
    path = in_root(BALANCE_DOC_LIST);
    SetFileAttributesA(path, FILE_ATTRIBUTE_READONLY);
    CHECK_INT_EQ(balance_doc_list_add(root, "Ryu", "ryu.md"), BALANCE_LIST_NOT_WRITTEN);
    check_list("- Capcom\n  - [Ken](ken.md)\n");
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    free(path);
}

/* A document with CRLF line ends keeps them: the new lines take CRLF and no other line changes. */static void test_crlf_is_kept(void)
{
    OPEN_TARGET();
    char *lf = small_doc(input, "", "");
    char *doc = crlf(lf);
    put_doc(doc);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 70, &before));
    if (before == 70) REQUIRE(set_hitstop(app, t.row, 71, NULL));
    int64_t after = before == 70 ? 71 : 70;
    CHECK(app_save_all(app));
    char *line = fmt("  - [x] Hitstop %" PRId64 " to %" PRId64 " (move editor)\n", before, after);
    char *want_lf = small_doc(input, line, "");
    char *want = crlf(want_lf);
    check_doc(want);
    check_unowned(doc, want);
    free(want);
    free(want_lf);
    free(line);
    free(doc);
    free(lf);
    free(input);
    free(name);
    end_app(app);
}

/* A read-only document: the Save finishes, the error is reported once in the Output pane with the lines not written,
 * no message box comes, and the document is as it was. */
static void test_read_only_document(void)
{
    OPEN_TARGET();
    char *doc = small_doc(input, "", "");
    put_doc(doc);
    char *p = doc_path();
    SetFileAttributesA(p, FILE_ATTRIBUTE_READONLY);
    int64_t before = 0;
    REQUIRE(set_hitstop(app, t.row, 80, &before));
    if (before == 80) REQUIRE(set_hitstop(app, t.row, 81, NULL));
    int64_t after = before == 80 ? 81 : 80;
    CHECK(app_save_all(app));
    CHECK(!app_changes(app)->n); /* saved */
    CHECK_INT_EQ(msgs.count, 0);
    char *err = fmt("Saved, but the balance document was not written. The balance document is read-only: %s", p);
    CHECK(output_has(app, err));
    CHECK(output_has(app, "Balance document: 1 line not written:\n")); /* the pane indents the lines after the first */
    char *lines = fmt(" %s (%s): Hitstop %" PRId64 " to %" PRId64 "\n", input, name, before, after);
    CHECK(output_has(app, lines));
    char *out = app_output_text(app);
    const char *first = strstr(out, err);
    CHECK(first && !strstr(first + 1, err)); /* once */
    free(out);
    SetFileAttributesA(p, FILE_ATTRIBUTE_NORMAL);
    check_doc(doc);
    CHECK(!app->balance_doc_pending);
    free(lines);
    free(err);
    free(p);
    free(doc);
    free(input);
    free(name);
    end_app(app);
}

/* The switch is in the Build menu beside "Update movelist (.ml) on Save", on by default, and remembered. */
static void test_the_switch_in_the_menu_and_the_state(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK_STR_EQ(tkc_var_get(tk, app->var_balance_doc), "1");
    bool found = false;
    TKC(tk, app->menubar, "index", "end");
    int64_t last = -1;
    tkc_result_int(tk, &last);
    for (int64_t i = 0; i <= last && !found; i++) {
        char idx[24];
        snprintf(idx, sizeof idx, "%" PRId64, i);
        if (!TKC_TRY(tk, app->menubar, "type", idx) || strcmp(tkc_result(tk), "cascade")) continue;
        TKC(tk, app->menubar, "entrycget", idx, "-label");
        if (strcmp(tkc_result(tk), "Build")) continue;
        TKC(tk, app->menubar, "entrycget", idx, "-menu");
        char *sub = util_xstrdup(tkc_result(tk));
        TKC(tk, sub, "index", "end");
        int64_t n = -1;
        tkc_result_int(tk, &n);
        for (int64_t k = 0; k <= n; k++) {
            char kx[24];
            snprintf(kx, sizeof kx, "%" PRId64, k);
            if (!TKC_TRY(tk, sub, "type", kx) || strcmp(tkc_result(tk), "checkbutton")) continue;
            TKC(tk, sub, "entrycget", kx, "-label");
            if (strcmp(tkc_result(tk), "Write changes to the balance document")) continue;
            TKC(tk, sub, "entrycget", kx, "-variable");
            CHECK_STR_EQ(tkc_result(tk), app->var_balance_doc);
            /* the entry before is update_ml */
            if (k > 0) {
                char px[24];
                snprintf(px, sizeof px, "%" PRId64, k - 1);
                TKC(tk, sub, "entrycget", px, "-label");
                CHECK_STR_EQ(tkc_result(tk), "Update movelist (.ml) on Save");
            }
            found = true;
        }
        free(sub);
    }
    CHECK(found);
    /* remembered: the snapshot says it, a restore sets it */
    tkc_var_set(tk, app->var_balance_doc, "0");
    PyJson *snap = app_state_snapshot(app);
    const PyJson *v = pyjson_obj_get(snap, "balance_doc");
    CHECK(v && pyjson_type(v) == PYJSON_BOOL && !pyjson_get_bool(v));
    tkc_var_set(tk, app->var_balance_doc, "1");
    PyJson *raw = pyjson_new_object(); /* only the switch: the rest of a restore would move the shared window */
    pyjson_obj_set(raw, "balance_doc", v ? pyjson_copy(v) : pyjson_new_bool(false));
    PyJson *clean = session_clean_state(raw);
    pyjson_free(raw);
    pyjson_free(app_restore_state(app, clean));
    CHECK_STR_EQ(tkc_var_get(tk, app->var_balance_doc), "0");
    tkc_var_set(tk, app->var_balance_doc, "1");
    pyjson_free(clean);
    pyjson_free(snap);
    app_test_shared_end();
}

void suite_app_balance_doc(void)
{
    snprintf(root, sizeof root, "%s\\balance_doc_root", test_tmp());
    char *ryu_before = real_doc(RYU_DOC), *ken_before = real_doc(KEN_DOC), *list_before = real_doc(BALANCE_DOC_LIST);
    test_the_switch_in_the_menu_and_the_state();
    test_switch_off_leaves_the_document();
    test_change_under_an_existing_move();
    test_new_move_item_same_field_twice_and_back();
    test_modders_line_with_the_same_words();
    test_character_with_no_file();
    test_marvel_character_with_no_file();
    test_list_lines();
    test_crlf_is_kept();
    test_read_only_document();
    remove_tree(root);
    char *ryu_after = real_doc(RYU_DOC), *ken_after = real_doc(KEN_DOC);
    CHECK(!strcmp(ryu_before, ryu_after) && !strcmp(ken_before, ken_after)); /* the real documents are untouched */
    char *list_after = real_doc(BALANCE_DOC_LIST);
    CHECK(!strcmp(list_before, list_after));
    free(list_before);
    free(list_after);
    free(ryu_before);
    free(ryu_after);
    free(ken_before);
    free(ken_after);
}
