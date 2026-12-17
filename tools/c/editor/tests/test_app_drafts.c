/* test_app_drafts: unsaved edits kept in a draft per character (app_drafts.c), on a scratch game root.
 *
 * As in test_app_baseline, every Save and every draft runs with game_root set to a scratch copy under test_tmp()
 * (pl00's data files, its stage files, include/, src/pl_act.c, pl_bounce.c and pl_com.c, PL00_DAT.BIN and char_00.json)
 * with a backup manager and a source stage opened on that copy, and the drafts go to a folder of their own under
 * test_tmp(). An "outside change" is a write to the scratch copy that the editor did not make. A test that saved or
 * reloaded leaves the shared editor tainted, so the next one loads pl00 again. */
#include "app_test.h"

#include <stdarg.h>

#include "sha256.h"
#include "src_regions.h"

void suite_app_drafts(void);

static char root[MAX_PATH];   /* the scratch game root */
static char drafts[MAX_PATH]; /* the drafts' folder */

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

static char *slashes(char *p)
{
    for (char *s = p; *s; s++)
        if (*s == '/') *s = '\\';
    return p;
}

static char *in_root(const char *rel)
{
    return slashes(util_path_join(root, rel));
}

static char *in_repo(const char *rel)
{
    return slashes(util_path_join(test_root(), rel));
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

static char *read_all(const char *path)
{
    size_t n = 0;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    char *s = util_xstrndup((const char *)b, n);
    free(b);
    return s;
}

static void put_file(const char *path, const char *text)
{
    mkparent(path);
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    CHECK(util_write_bytes(path, text, strlen(text)));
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

/* a fresh scratch root: the files Save reads, writes or backs up for pl00; no draft */
static void fresh_root(void)
{
    remove_tree(root);
    remove_tree(drafts);
    util_mkdirs(root);
    static const char *const data[4] = {"data/char_00.c", "data/frame_box00.c", "data/hit_00.c", "data/hit_dt00.c"};
    for (int i = 0; i < 4; i++) copy_in(data[i]);
    StrList files = src_stage_stage_files(0x00);
    for (size_t i = 0; i < files.n; i++) copy_in(files.v[i]);
    strlist_free(&files);
    for (int f = 0; f < SRC_FILE_COUNT; f++) copy_in(src_files[f].slash); /* the game source files of the rule tables: engine files and row files (lib/src_regions.h) */
    copy_in("ports/build-dist/disc/PL00_DAT.BIN");
    copy_in("tools/move_editor/move_overrides/char_00.json");
    char *inc = in_repo("include"), *dinc = in_root("include");
    copy_tree(inc, dinc);
    free(inc);
    free(dinc);
}

/* ---- the scratch editor ---- */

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

static SrcStage *aside_stage, *scratch_stage;
static AppTestMsgs msgs;

/* The editor's Save and its source stage reach only the scratch root from here (its backups too). */
static bool use_scratch(App *app)
{
    app->game_root = root;
    app->built_generation = app->rebuilding_generation = app->source_generation;
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, root);
    app->backup_mgr.clock = scratch_clock;
    app->backup_mgr.clock_ctx = NULL;
    SrcStage *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool ok = src_stage_open(st, root, 0x00, &e);
    if (!ok) fprintf(stderr, "test_app_drafts: stage: %s\n", e.msg ? e.msg : "?");
    CHECK(ok);
    src_patch_err_free(&e);
    if (!ok) {
        free(st);
        return false;
    }
    if (aside_stage && app->src_stage != scratch_stage) { /* a reload replaced the scratch stage: it is the editor's now */
        src_stage_close(aside_stage);
        free(aside_stage);
        aside_stage = NULL;
    }
    if (!aside_stage) aside_stage = app->src_stage;
    else if (app->src_stage == scratch_stage) {
        src_stage_close(scratch_stage);
        free(scratch_stage);
    }
    app->src_stage = scratch_stage = st;
    app_capture_baseline(app);
    return true;
}

/* The shared editor on pl00 on a fresh scratch root, its drafts in drafts. NULL after a failed CHECK. */
static App *open_app(void)
{
    fresh_root();
    App *app = app_test_shared_get(0x00);
    if (!app) return NULL;
    app_test_record_msgs(app->tk, &msgs);
    aside_stage = scratch_stage = NULL;
    if (!use_scratch(app)) {
        app_test_shared_taint();
        app_test_shared_end();
        return NULL;
    }
    tkc_var_set(app->tk, app->var_balance_doc, "0"); /* the scratch root has no balance document */
    app_drafts_set_dir(app, drafts);
    return app;
}

/* The end of a test: no drafts folder, the editor's own stage and backups back; the next test loads pl00 again. */
static void end_app(App *app)
{
    tkc_var_set(app->tk, app->var_balance_doc, "1");
    app_drafts_set_dir(app, NULL);
    tkc_after_cancel(app->tk, &app->draft_after);
    app_stop_play(app);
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
}

/* ---- what is on the disk ---- */

typedef struct {
    char *path;
    char digest[65];
} DiskState;
typedef VEC(DiskState) DiskStates;

static void walk(DiskStates *out, const char *dir)
{
    char *pat = fmt("%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char *p = fmt("%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            walk(out, p);
            free(p);
            continue;
        }
        DiskState s = {p, ""};
        if (!sha256_file(p, s.digest, NULL)) strcpy(s.digest, "?");
        VEC_PUSH(out, s);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

/* every file of the scratch root a Save may reach (the backups and the journal left out) */
static DiskStates disk_states(void)
{
    DiskStates out = {0};
    static const char *const dirs[] = {"data", "src", "include", "ports", "tools"};
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        char *p = in_root(dirs[i]);
        walk(&out, p);
        free(p);
    }
    return out;
}

static void disk_states_free(DiskStates *d)
{
    for (size_t i = 0; i < d->n; i++) free(d->v[i].path);
    VEC_FREE(d);
}

/* root-relative ('/') paths of the files of after whose bytes differ from before, PLxx_DAT.BIN left out */
static StrList changed_files(const DiskStates *before, const DiskStates *after)
{
    StrList out = {0};
    size_t n = strlen(root);
    for (size_t i = 0; i < after->n; i++) {
        const DiskState *a = &after->v[i], *b = NULL;
        for (size_t j = 0; j < before->n && !b; j++)
            if (app_same_path(before->v[j].path, a->path)) b = &before->v[j];
        if (b && !strcmp(a->digest, b->digest)) continue;
        char *rel = util_xstrdup(a->path + n + 1);
        for (char *c = rel; *c; c++)
            if (*c == '\\') *c = '/';
        if (!strstr(rel, "_DAT.BIN")) strlist_push(&out, rel);
        free(rel);
    }
    return out;
}

static bool same_disk(const DiskStates *a, const DiskStates *b)
{
    StrList c = changed_files(a, b);
    bool same = c.n == 0 && a->n == b->n;
    for (size_t i = 0; i < c.n; i++) fprintf(stderr, "test_app_drafts: changed on disk: %s\n", c.v[i]);
    strlist_free(&c);
    return same;
}

static bool in_set(const StrList *l, const char *rel)
{
    for (size_t i = 0; i < l->n; i++)
        if (app_same_path(l->v[i], rel)) return true;
    return false;
}

/* ---- the draft on disk ---- */

static char *draft_dir(void)
{
    return fmt("%s\\char_00", drafts);
}

static PyJson *draft_index(void)
{
    char *d = draft_dir(), *p = fmt("%s\\draft.json", d);
    char *text = read_all(p);
    PyJson *ix = text ? pyjson_loads(text, strlen(text), NULL) : NULL;
    free(text);
    free(p);
    free(d);
    return ix;
}

/* the paths the draft's index lists */
static StrList draft_files(void)
{
    StrList out = {0};
    PyJson *ix = draft_index();
    const PyJson *files = ix ? pyjson_obj_get(ix, "files") : NULL;
    for (size_t i = 0; files && i < pyjson_arr_len(files); i++)
        strlist_push(&out, pyjson_get_str(pyjson_obj_get(pyjson_arr_get(files, i), "path")));
    pyjson_free(ix);
    return out;
}

static char *draft_file_text(const char *rel)
{
    char *d = draft_dir(), *p = slashes(fmt("%s\\files\\%s", d, rel));
    char *text = read_all(p);
    free(p);
    free(d);
    return text;
}

/* every file of the draft, rel and bytes, as a list of "rel\nbytes" */
static StrList draft_snapshot(void)
{
    StrList out = {0}, files = draft_files();
    for (size_t i = 0; i < files.n; i++) {
        char *t = draft_file_text(files.v[i]);
        char *e = fmt("%s\n%s", files.v[i], t ? t : "(missing)");
        strlist_push(&out, e);
        free(e);
        free(t);
    }
    strlist_free(&files);
    return out;
}

static bool same_list(const StrList *a, const StrList *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (strcmp(a->v[i], b->v[i])) return false;
    return true;
}

static StrList change_lines(App *app)
{
    StrList out = {0};
    const AppChangeVec *ch = app_changes(app);
    for (size_t i = 0; i < ch->n; i++) strlist_push(&out, ch->v[i].line);
    return out;
}

static void print_list(const char *head, const StrList *l)
{
    fprintf(stderr, "test_app_drafts: %s:\n", head);
    for (size_t i = 0; i < l->n; i++) fprintf(stderr, "  %.200s\n", l->v[i]);
}

/* ---- the edits a test can make ---- */

typedef enum {
    EDIT_BOX,
    EDIT_FRAME,
    EDIT_ADD_FRAME,
    EDIT_HIT_ROW,
    EDIT_BOUNCE,
    EDIT_CANCEL,
    EDIT_GAUGE,
    EDIT_PROP,
    EDIT_OVERRIDE,
    EDIT_KINDS
} EditKind;
static const char *const edit_names[EDIT_KINDS] = {"hit box",          "frame field",  "added frame",
                                                   "attack row",       "bounce rule",  "cancel rule",
                                                   "normals' whiff gauge", "staged property", "movelist override"};

/* the first sequence (in name order) with a frame, and the index of its first frame item */
static CharSequence *first_frame_seq(App *app, size_t *at)
{
    CharSequence *best = NULL;
    const char *best_key = NULL;
    size_t it = 0;
    const char *key;
    SmapVal sv;
    while (smap_next(&app->char_data->sequences, &it, &key, &sv)) {
        CharSequence *seq = sv.p;
        for (size_t i = 0; i < seq->items.n; i++) {
            if (seq->items.v[i].kind != SEQ_ITEM_FRAME) continue;
            if (!best_key || strcmp(key, best_key) < 0) {
                best = seq;
                best_key = key;
                *at = i;
            }
            break;
        }
    }
    return best;
}

/* one edit of the kind as one undo step; false when the character has nothing to edit */
static bool make_edit(App *app, EditKind kind)
{
    app_push_undo(app, edit_names[kind]);
    CharSourceData *cd = app->char_data;
    switch (kind) {
    case EDIT_BOX:
        if (cd->hit_boxes.n < 2) return false;
        cd->hit_boxes.v[1].x += 1;
        break;
    case EDIT_FRAME: {
        size_t at = 0;
        CharSequence *seq = first_frame_seq(app, &at);
        if (!seq) return false;
        seq->items.v[at].frame.ctr += 1;
        break;
    }
    case EDIT_ADD_FRAME: {
        size_t at = 0;
        CharSequence *seq = first_frame_seq(app, &at);
        if (!seq) return false;
        SeqItemVec copy = c_data_seq_items_copy(seq->items.v, seq->items.n);
        SeqItemVec next = {0};
        for (size_t i = 0; i < copy.n; i++) {
            VEC_PUSH(&next, copy.v[i]);
            if (i == at) VEC_PUSH(&next, copy.v[i]); /* the frame twice: a frame added */
        }
        SeqItemVec owned = c_data_seq_items_copy(next.v, next.n);
        VEC_FREE(&next);
        c_data_seq_items_free(&copy);
        c_data_seq_items_free(&seq->items);
        seq->items = owned;
        break;
    }
    case EDIT_HIT_ROW:
        if (cd->hit_data.n < 2) return false;
        cd->hit_data.v[1].damage += 2;
        break;
    case EDIT_BOUNCE:
        if (!app->bounce_rules.n) return false;
        app->bounce_rules.v[0].height += 1.0;
        break;
    case EDIT_CANCEL:
        if (!app->cancel_rules.n) return false;
        app->cancel_rules.v[0].flags ^= 0x01;
        break;
    case EDIT_GAUGE:
        if (!app->atck_gauge_tbl.n) return false;
        app->atck_gauge_tbl.v[0] += 1;
        break;
    case EDIT_PROP: {
        SrcOp op = SRC_OP("prop", "walk_fwd");
        op.has_value = true;
        op.value = CHAR_PROPS_INT(1100);
        StrList written = {0};
        SrcPatchErr e = {0};
        bool ok = src_stage_apply(app->src_stage, &op, &written, &e);
        strlist_free(&written);
        src_patch_err_free(&e);
        if (!ok) return false;
        break;
    }
    case EDIT_OVERRIDE: {
        if (!app->overrides) return false;
        PyJson *traits = pyjson_new_array();
        pyjson_arr_append(traits, pyjson_new_cstr("Draft test"));
        pyjson_obj_set(app->overrides, "traits", traits);
        break;
    }
    default:
        return false;
    }
    app_recompute_dirty(app);
    app_refresh_statusbar(app);
    return true;
}

/* ---- step 1: the writer ---- */

/* For each kind of edit: the draft holds the files a Save would write that the edit changes (PLxx_DAT.BIN left out, and
 * the data files all four), byte for byte what a real Save then writes; the scratch root is untouched by the draft; the Save deletes it. */
static void test_the_draft_holds_what_save_writes(void)
{
    for (int k = 0; k < EDIT_KINDS; k++) {
        App *app = open_app();
        CHECK(app != NULL);
        if (!app) return;
        bool edited = make_edit(app, (EditKind)k);
        if (!edited) fprintf(stderr, "test_app_drafts: no %s edit\n", edit_names[k]);
        CHECK(edited);
        DiskStates before = disk_states();
        CHECK(app_drafts_write_now(app));
        CHECK(app_drafts_exists(app, 0x00));
        DiskStates drafted = disk_states();
        CHECK(same_disk(&before, &drafted)); /* nothing of the root is touched */
        StrList files = draft_files();
        CHECK(files.n > 0);
        StrList kept = draft_snapshot();
        Sleep(20);
        CHECK(app_save_all(app));
        DiskStates after = disk_states();
        StrList written = changed_files(&before, &after);
        /* The data files go into the draft as one unit, and a Save writes the bytes they already hold into those the
         * edit does not change (the data files are in the editor's own form since B2): every file the Save changed is
         * in the draft, and the draft's other files equal the disk (the byte for byte check below). */
        bool same = written.n > 0;
        for (size_t i = 0; same && i < written.n; i++) same = in_set(&files, written.v[i]);
        if (!same) {
            fprintf(stderr, "test_app_drafts: %s\n", edit_names[k]);
            print_list("in the draft", &files);
            print_list("changed by the Save", &written);
        }
        CHECK(same);
        for (size_t i = 0; i < kept.n; i++) { /* byte for byte */
            char *nl = strchr(kept.v[i], '\n');
            *nl = 0;
            char *p = in_root(kept.v[i]);
            char *now = read_all(p);
            bool equal = now && !strcmp(now, nl + 1);
            if (!equal) fprintf(stderr, "test_app_drafts: %s: the draft's %s differs from the saved one\n", edit_names[k],
                                kept.v[i]);
            CHECK(equal);
            free(now);
            free(p);
        }
        CHECK(!app_drafts_exists(app, 0x00)); /* nothing is unsaved: the draft goes */
        char *d = draft_dir();
        CHECK(!util_file_exists(d));
        free(d);
        strlist_free(&kept);
        strlist_free(&files);
        strlist_free(&written);
        disk_states_free(&before);
        disk_states_free(&drafted);
        disk_states_free(&after);
        end_app(app);
    }
}

/* An undo back to the saved state deletes the draft; the index says what the draft is. */
static void test_undo_to_the_saved_state_deletes_the_draft(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    CHECK(make_edit(app, EDIT_HIT_ROW));
    CHECK(app_drafts_write_now(app));
    PyJson *ix = draft_index();
    CHECK(ix != NULL);
    if (ix) {
        CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get(ix, "format")), 1);
        CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get(ix, "char")), 0);
        CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get(ix, "changes")), (int64_t)app_changes(app)->n);
        CHECK(pyjson_get_bool(pyjson_obj_get(pyjson_obj_get(ix, "dirty"), "data")));
        CHECK_INT_EQ(pyjson_arr_len(pyjson_obj_get(ix, "files")), 4); /* the data files, as one unit */
    }
    pyjson_free(ix);
    char *d = draft_dir(), *ch = fmt("%s\\changes.txt", d);
    char *text = read_all(ch);
    CHECK(text && strstr(text, app_changes(app)->v[0].line));
    free(text);
    free(ch);
    app_undo(app);
    CHECK(app_drafts_exists(app, 0x00)); /* one edit left */
    app_undo(app);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    CHECK(!app_drafts_exists(app, 0x00));
    CHECK(!util_file_exists(d));
    free(d);
    end_app(app);
}

/* Without a folder (the editor does not remember state) nothing is written. */
static void test_no_folder_writes_nothing(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    app_drafts_set_dir(app, NULL);
    CHECK(make_edit(app, EDIT_BOX));
    CHECK(!app_drafts_write_now(app));
    CHECK(!util_file_exists(drafts));
    end_app(app);
}

/* ---- step 2: the restore at load ---- */

/* The crash: the editor loses its unsaved state without touching the draft, then loads pl00 again from the
 * repository (the scratch root is a copy of its files), which restores the draft by itself. The scratch stage went with
 * the load; the editor's own stage, set aside by open_app, is freed. */
static bool crash_and_reload(App *app)
{
    app_drafts_set_dir(app, NULL);
    app_restore_snapshot(app, app->saved_baseline);
    app_drafts_set_dir(app, drafts);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    CHECK(app_drafts_exists(app, 0x00));
    bool ok = app_load_char(app, 0x00, false);
    CHECK(ok);
    scratch_stage = NULL; /* freed by the load */
    if (aside_stage) {
        src_stage_close(aside_stage);
        free(aside_stage);
        aside_stage = NULL;
    }
    return ok;
}

/* For each kind of edit: after the crash the state equals the edited state: the same Changes list, and the files a
 * Save would write are byte for byte the same (the draft written again from the restored state; step 1 shows a draft
 * is what a Save writes). The restore is one undo step "restore draft", and Undo gives the saved state back and
 * deletes the draft. The status line says so. */
static void test_a_crash_loses_nothing(void)
{
    for (int k = 0; k < EDIT_KINDS; k++) {
        App *app = open_app();
        CHECK(app != NULL);
        if (!app) return;
        CHECK(make_edit(app, (EditKind)k));
        StrList before = change_lines(app);
        CHECK(before.n > 0);
        CHECK(app_drafts_write_now(app));
        StrList kept = draft_snapshot();
        if (!crash_and_reload(app)) {
            strlist_free(&before);
            strlist_free(&kept);
            end_app(app);
            return;
        }
        StrList after = change_lines(app);
        bool same = same_list(&before, &after);
        if (!same) {
            fprintf(stderr, "test_app_drafts: %s\n", edit_names[k]);
            print_list("changes before the crash", &before);
            print_list("changes after the restore", &after);
        }
        CHECK(same);
        char *want = fmt("(%zu unsaved change%s). Discard Draft puts the saved files back.", before.n,
                         before.n == 1 ? "" : "s");
        const char *status = tkc_var_get(app->tk, app->var_status);
        bool said = util_startswith(status, "Restored the draft of ") && util_endswith(status, want);
        if (!said) fprintf(stderr, "test_app_drafts: status \"%s\"\n", status);
        CHECK(said);
        free(want);
        CHECK(strstr(tkc_var_get(app->tk, app->var_sb_dirty), ", from a draft of ") != NULL);
        CHECK_INT_EQ(app->undo_stack.n, 1);
        CHECK_STR_EQ(app_snapshot_name(app->undo_stack.v[0]), "restore draft");
        CHECK(app_drafts_write_now(app));
        StrList again = draft_snapshot();
        bool equal = same_list(&kept, &again);
        if (!equal) {
            fprintf(stderr, "test_app_drafts: %s: the draft of the restored state differs\n", edit_names[k]);
            print_list("before", &kept);
            print_list("after", &again);
        }
        CHECK(equal);
        app_undo(app);
        CHECK_INT_EQ(app_changes(app)->n, 0);
        CHECK(!app_drafts_exists(app, 0x00));
        CHECK_STR_EQ(app_drafts_from_text(app), "");
        strlist_free(&again);
        strlist_free(&after);
        strlist_free(&kept);
        strlist_free(&before);
        end_app(app);
    }
}

/* One reverse beat row, one chain switch and one From rule added as one undo step (the three tables hold no row in
 * src/pl_com.c, so an edit adds one). Not a kind of the per-kind loops: they would make three more runs of each. */
static void add_reverse_beat_chain_and_from(App *app)
{
    app_push_undo(app, "reverse beat, chain and From");
    RbeatRule rb = {app->char_id, 70, util_xstrdup("draft test reverse beat")};
    VEC_PUSH(&app->rbeat_rules, rb);
    ChainOffRule co = {app->char_id, util_xstrdup("draft test chains off")};
    VEC_PUSH(&app->chain_off_rules, co);
    NmlFromRule fr = {app->char_id, 2, 1, 0, util_xstrdup("draft test from")};
    VEC_PUSH(&app->from_rules, fr);
    app_recompute_dirty(app);
    app_refresh_statusbar(app);
}

/* Several kinds at once, as one draft: a box, an added frame, an attack row, a cancel rule, a reverse beat row, a chain
 * switch, a From rule, a staged property and an override come back together. */
static void test_a_draft_of_many_kinds(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    static const EditKind kinds[] = {EDIT_BOX, EDIT_ADD_FRAME, EDIT_HIT_ROW, EDIT_CANCEL, EDIT_PROP, EDIT_OVERRIDE};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; i++) CHECK(make_edit(app, kinds[i]));
    add_reverse_beat_chain_and_from(app);
    CHECK(app->rbeat_dirty && app->chain_dirty && app->from_dirty);
    StrList before = change_lines(app);
    CHECK(app_drafts_write_now(app));
    StrList kept = draft_snapshot();
    if (crash_and_reload(app)) {
        StrList after = change_lines(app);
        CHECK(same_list(&before, &after));
        CHECK_INT_EQ(app->rbeat_rules.n, 1);
        CHECK_INT_EQ(app->chain_off_rules.n, 1);
        CHECK_INT_EQ(app->from_rules.n, 1);
        CHECK(app->rbeat_dirty && app->chain_dirty && app->from_dirty);
        if (app->rbeat_rules.n) CHECK_STR_EQ(app->rbeat_rules.v[0].comment, "draft test reverse beat");
        if (app->chain_off_rules.n) CHECK_STR_EQ(app->chain_off_rules.v[0].comment, "draft test chains off");
        if (app->from_rules.n) CHECK_STR_EQ(app->from_rules.v[0].comment, "draft test from");
        CHECK(app_drafts_write_now(app));
        StrList again = draft_snapshot();
        CHECK(same_list(&kept, &again));
        strlist_free(&again);
        strlist_free(&after);
    }
    strlist_free(&kept);
    strlist_free(&before);
    end_app(app);
}

/* ---- step 3: the switch and close prompts ---- */

/* after a load the scratch stage is gone (the load freed it) and the editor's own stage, set aside, is freed */
static void forget_scratch(void)
{
    scratch_stage = NULL;
    if (aside_stage) {
        src_stage_close(aside_stage);
        free(aside_stage);
        aside_stage = NULL;
    }
}

static void check_switch_prompt(int i, const char *head)
{
    CHECK(msgs.count > i);
    if (msgs.count <= i) return;
    CHECK(msgs.kind[i] == TKC_MSG_YESNOCANCEL);
    CHECK_STR_EQ(msgs.title[i], "Unsaved Changes");
    bool starts = util_startswith(msgs.text[i], head);
    if (!starts) fprintf(stderr, "test_app_drafts: prompt \"%s\"\n", msgs.text[i]);
    CHECK(starts);
}

/* Yes (the default): the switch keeps the draft, and the edits come back when pl00 is loaded again. */
static void test_a_switch_keeps_a_draft(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    CHECK(make_edit(app, EDIT_BOUNCE));
    StrList before = change_lines(app);
    msgs.ync = TKC_MSG_YES;
    CHECK(app_load_char(app, 0x01, true));
    forget_scratch();
    check_switch_prompt(0, "You have unsaved changes. Keep them as a draft and switch to 01: ");
    CHECK(msgs.count > 0 && strstr(msgs.text[0], "come back when 00: ") != NULL);
    CHECK(msgs.count > 0 && strstr(msgs.text[0], before.n ? before.v[0] : "?") != NULL); /* the Changes lines */
    CHECK_INT_EQ(app->char_id, 0x01);
    CHECK(app_drafts_exists(app, 0x00));
    CHECK_INT_EQ(app_changes(app)->n, 0);
    CHECK(app_load_char(app, 0x00, true)); /* nothing unsaved on 01: no question */
    CHECK_INT_EQ(msgs.count, 1);
    StrList after = change_lines(app);
    CHECK(same_list(&before, &after));
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Restored the draft of "));
    strlist_free(&after);
    strlist_free(&before);
    end_app(app);
}

/* No: the switch discards the edits and deletes the draft; Cancel stays with the edits. */
static void test_a_switch_can_discard_or_stay(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_HIT_ROW));
    CHECK(app_drafts_write_now(app));
    msgs.ync = TKC_MSG_CANCEL;
    CHECK(!app_load_char(app, 0x01, true));
    CHECK_INT_EQ(app->char_id, 0x00);
    CHECK_INT_EQ(app_changes(app)->n, 1);
    CHECK(app_drafts_exists(app, 0x00));
    msgs.ync = TKC_MSG_NO;
    CHECK(app_load_char(app, 0x01, true));
    forget_scratch();
    CHECK_INT_EQ(msgs.count, 2);
    CHECK(!app_drafts_exists(app, 0x00));
    CHECK(app_load_char(app, 0x00, true));
    CHECK_INT_EQ(app_changes(app)->n, 0);
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Loaded 00: "));
    end_app(app);
}

/* Reload with unsaved edits and Yes: the edits come back from the draft. */
static void test_a_reload_keeps_the_edits(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_FRAME));
    StrList before = change_lines(app);
    msgs.ync = TKC_MSG_YES;
    app_reload_character(app);
    forget_scratch();
    check_switch_prompt(0, "You have unsaved changes. Keep them as a draft and reload the character?");
    StrList after = change_lines(app);
    CHECK(same_list(&before, &after));
    CHECK_INT_EQ(app->undo_stack.n, 1);
    strlist_free(&after);
    strlist_free(&before);
    end_app(app);
}

/* Close with unsaved edits: the question offers the draft; Cancel keeps editing (shared editor). */
static void test_close_cancel_keeps_editing(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    msgs.ync = TKC_MSG_CANCEL;
    app_on_close(app);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.count == 1 && strstr(msgs.text[0], "No: close; the unsaved changes are kept as a draft") != NULL);
    CHECK(TKC_TRY(app->tk, "winfo", "exists", ".") && !strcmp(tkc_result(app->tk), "1"));
    CHECK_INT_EQ(app_changes(app)->n, 1);
    end_app(app);
}

/* No: the editor closes and the draft is on disk. Private editor (on the repository, whose files a draft never writes):
 * Close destroys the window. */
static void test_close_no_keeps_a_draft(void)
{
    remove_tree(drafts);
    int errors = 0;
    App *app = app_test_open(&errors);
    CHECK(app != NULL);
    if (!app) return;
    AppTestMsgs own;
    app_test_record_msgs(app->tk, &own);
    app_drafts_set_dir(app, drafts);
    CHECK(make_edit(app, EDIT_BOX));
    own.ync = TKC_MSG_NO;
    app_on_close(app);
    CHECK_INT_EQ(own.count, 1);
    CHECK(app_drafts_exists(app, 0x00));
    CHECK(!(TKC_TRY(app->tk, "winfo", "exists", ".") && !strcmp(tkc_result(app->tk), "1")));
    app_test_close(app, &errors);
    remove_tree(drafts);
}

/* ---- step 4: a draft whose baseline changed ---- */

/* The crash on the scratch root: the editor loses its unsaved state (the draft stays) and keeps the scratch root's
 * baseline, so app_drafts_restore compares the draft with the scratch root's files. */
static void lose_state(App *app)
{
    app_drafts_set_dir(app, NULL);
    app_restore_snapshot(app, app->saved_baseline);
    app_drafts_set_dir(app, drafts);
    CHECK_INT_EQ(app_changes(app)->n, 0);
}

/* src/rules/cancel_rules.h of the scratch root changed as another tool would write it */
static bool outside_com_change(App *app)
{
    CancelVec v = c_data_cancel_rules_copy(app->cancel_rules.v, app->cancel_rules.n);
    bool ok = v.n > 0;
    if (ok) v.v[v.n - 1].flags ^= 0x02;
    ok = ok && c_data_save_cancel_rules(root, v.v, v.n);
    c_data_cancel_rules_free(&v);
    return ok;
}

static bool output_has(App *app, const char *text)
{
    char *out = app_output_text(app);
    bool has = out && strstr(out, text);
    if (!has) fprintf(stderr, "test_app_drafts: the Output pane lacks \"%s\"\n", text);
    free(out);
    return has;
}

/* the names of the drafts' folder that start with prefix */
static int count_named(const char *prefix)
{
    char *pat = fmt("%s\\%s*", drafts, prefix);
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do n++;
    while (FindNextFileA(h, &fd));
    FindClose(h);
    return n;
}

/* A file the draft holds changed outside the editor: its area is not restored, the Output pane names the file and the
 * draft's lines of it; the other areas are restored; the draft is moved aside, kept. */
static void test_a_changed_file_of_the_draft_is_not_restored(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    StrList box = change_lines(app);
    CHECK(make_edit(app, EDIT_CANCEL));
    StrList both = change_lines(app);
    CHECK_INT_EQ(both.n, box.n + 1);
    char *cancel_line = NULL;
    for (size_t i = 0; i < both.n && !cancel_line; i++)
        if (!in_set(&box, both.v[i])) cancel_line = both.v[i];
    CHECK(app_drafts_write_now(app));
    lose_state(app);
    CHECK(outside_com_change(app));
    CHECK(app_drafts_restore(app));
    StrList after = change_lines(app);
    CHECK(same_list(&box, &after)); /* the box came back, the cancel rule did not */
    CHECK(util_endswith(tkc_var_get(app->tk, app->var_status), "Some of it was not restored: see the Output pane."));
    CHECK(output_has(app, "Not restored from the draft: the cancels, reverse beat, chains or from limits, because "
                          "src/rules/cancel_rules.h changed outside the editor since the draft was written. Its changes, to redo by "
                          "hand:\n"));
    CHECK(output_has(app, cancel_line ? cancel_line : "?")); /* under the heading, indented */
    CHECK(!app_drafts_exists(app, 0x00));
    CHECK_INT_EQ(count_named("char_00.kept-"), 1);
    fold_group_set_folded(app->output_fold, true, true);
    strlist_free(&after);
    strlist_free(&both);
    strlist_free(&box);
    end_app(app);
}

/* A shared source the draft does not hold changed outside the editor: everything is restored. */
static void test_a_changed_file_outside_the_draft_does_not_matter(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    StrList before = change_lines(app);
    CHECK(app_drafts_write_now(app));
    lose_state(app);
    CHECK(outside_com_change(app));
    CHECK(app_drafts_restore(app));
    StrList after = change_lines(app);
    CHECK(same_list(&before, &after));
    CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Restored the draft of "));
    CHECK_INT_EQ(count_named("char_00.kept-"), 0);
    strlist_free(&after);
    strlist_free(&before);
    end_app(app);
}

/* A draft of another version of the editor is kept on disk, not restored, and reported. */
static void test_a_draft_of_another_version_is_kept(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    CHECK(make_edit(app, EDIT_BOX));
    CHECK(app_drafts_write_now(app));
    lose_state(app);
    PyJson *ix = draft_index();
    CHECK(ix != NULL);
    if (ix) {
        pyjson_obj_set(ix, "version", pyjson_new_cstr("v0.0.0.0.1"));
        char *text = pyjson_dumps(ix, 1, false, false), *d = draft_dir(), *p = fmt("%s\\draft.json", d);
        put_file(p, text);
        free(p);
        free(d);
        free(text);
    }
    pyjson_free(ix);
    CHECK(!app_drafts_restore(app));
    CHECK_INT_EQ(app_changes(app)->n, 0);
    const char *status = tkc_var_get(app->tk, app->var_status);
    CHECK(util_startswith(status, "The draft of 00: "));
    CHECK(strstr(status, "was not restored: it was written by another version of the editor (v0.0.0.0.1, this is ") !=
          NULL);
    CHECK(!app_drafts_exists(app, 0x00));
    CHECK_INT_EQ(count_named("char_00.kept-"), 1);
    fold_group_set_folded(app->output_fold, true, true);
    end_app(app);
}

/* ---- step 5: Discard Draft, the line of the status bar, the cost ---- */

static const char *menu_state(App *app, const char *name)
{
    const char *menu;
    int index;
    if (!app_menu_entry(app, name, &menu, &index)) return "?";
    char idx[16];
    snprintf(idx, sizeof idx, "%d", index);
    return TKC_TRY(app->tk, menu, "entrycget", idx, "-state") ? tkc_result(app->tk) : "?";
}

/* Discard Draft asks once with what is lost; No changes nothing; Yes deletes the draft and loads the saved files. The
 * File menu's entry is enabled while a draft or an unsaved edit exists. */
static void test_discard_draft(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    app_refresh_statusbar(app);
    CHECK_STR_EQ(menu_state(app, "discard_draft"), "disabled");
    CHECK(make_edit(app, EDIT_BOX));
    CHECK_STR_EQ(menu_state(app, "discard_draft"), "normal");
    CHECK(app_drafts_write_now(app));
    char *line = util_xstrdup(app_changes(app)->n ? app_changes(app)->v[0].line : "?");
    msgs.yesno = TKC_MSG_NO;
    CHECK(!app_drafts_discard(app));
    CHECK_INT_EQ(msgs.count, 1);
    CHECK_STR_EQ(msgs.title[0], "Discard Draft");
    CHECK(msgs.count == 1 && util_startswith(msgs.text[0], "Discard the unsaved changes and the draft, and reload the "
                                                           "character from the saved files?\n\n"));
    CHECK(msgs.count == 1 && strstr(msgs.text[0], line) != NULL);
    CHECK(app_drafts_exists(app, 0x00));
    CHECK_INT_EQ(app_changes(app)->n, 1);
    msgs.yesno = TKC_MSG_YES;
    CHECK(app_drafts_discard(app));
    forget_scratch();
    CHECK_INT_EQ(msgs.count, 2);
    CHECK(!app_drafts_exists(app, 0x00));
    CHECK_INT_EQ(app_changes(app)->n, 0);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status),
                 "Discarded the unsaved changes and the draft; the saved files are loaded.");
    CHECK_STR_EQ(menu_state(app, "discard_draft"), "disabled");
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_sb_dirty), "No unsaved changes");
    free(line);
    end_app(app);
}

/* The cost of a draft of a large character (0C, the largest data/char_xx.c): the write and the restore, timed on the
 * repository's own files (a draft writes only into its folder). The numbers go to stderr. */
static void test_the_cost_of_a_large_draft(void)
{
    remove_tree(drafts);
    App *app = app_test_shared_get(0x0C);
    CHECK(app != NULL);
    if (!app) return;
    app_test_record_msgs(app->tk, &msgs);
    app_drafts_set_dir(app, drafts);
    tkc_var_set(app->tk, app->var_balance_doc, "0");
    CHECK(make_edit(app, EDIT_BOX));
    CHECK(make_edit(app, EDIT_HIT_ROW));
    StrList before = change_lines(app);
    double best = 1e9;
    for (int i = 0; i < 3; i++) {
        ULONGLONG t0 = GetTickCount64();
        CHECK(app_drafts_write_now(app));
        double ms = (double)(GetTickCount64() - t0);
        if (ms < best) best = ms;
    }
    char *d = fmt("%s\\char_0c", drafts);
    lose_state(app);
    ULONGLONG t0 = GetTickCount64();
    CHECK(app_drafts_restore(app));
    double restore_ms = (double)(GetTickCount64() - t0);
    StrList after = change_lines(app);
    CHECK(same_list(&before, &after));
    fprintf(stderr, "test_app_drafts: a draft of 0C: write %.0f ms (best of 3), restore %.0f ms\n", best, restore_ms);
    free(d);
    strlist_free(&after);
    strlist_free(&before);
    app_drafts_set_dir(app, NULL);
    tkc_after_cancel(app->tk, &app->draft_after);
    tkc_var_set(app->tk, app->var_balance_doc, "1");
    app_test_shared_end();
    remove_tree(drafts);
}

void suite_app_drafts(void)
{
    snprintf(root, sizeof root, "%s\\drafts_root", test_tmp());
    snprintf(drafts, sizeof drafts, "%s\\drafts_dir", test_tmp());
    test_the_draft_holds_what_save_writes();
    test_undo_to_the_saved_state_deletes_the_draft();
    test_no_folder_writes_nothing();
    test_a_crash_loses_nothing();
    test_a_draft_of_many_kinds();
    test_a_switch_keeps_a_draft();
    test_a_switch_can_discard_or_stay();
    test_a_reload_keeps_the_edits();
    test_close_cancel_keeps_editing();
    test_close_no_keeps_a_draft();
    test_a_changed_file_of_the_draft_is_not_restored();
    test_a_changed_file_outside_the_draft_does_not_matter();
    test_a_draft_of_another_version_is_kept();
    test_discard_draft();
    test_the_cost_of_a_large_draft();
    app_test_shared_close();
    remove_tree(root);
    remove_tree(drafts);
}
