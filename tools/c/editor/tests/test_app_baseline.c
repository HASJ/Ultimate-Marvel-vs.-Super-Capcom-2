/* test_app_baseline: the files a Save writes (app_save_targets) and the outside changes Save and Undo accept or refuse
 * (app_baseline.c, app_undo.c), on a scratch game root.
 *
 * Every Save runs with game_root set to a scratch copy under test_tmp() (pl00's data files, its stage files, include/,
 * src/pl_act.c, pl_bounce.c and pl_com.c, PL00_DAT.BIN and char_00.json) with a backup manager and a source stage
 * opened on that copy. An "outside change" is a write to the scratch copy that the editor did not make. Each test
 * starts from a fresh copy; a test that saved leaves the shared editor tainted, so the next one loads pl00 again. */
#include "app_test.h"

#include <stdarg.h>

#include "sha256.h"
#include "src_regions.h"

void suite_app_baseline(void);

static char root[MAX_PATH]; /* the scratch game root */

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

/* a fresh scratch root: the files Save reads, writes or backs up for pl00 */
static void fresh_root(void)
{
    remove_tree(root);
    util_mkdirs(root);
    static const char *const data[4] = {"data/char_00.c", "data/frame_box00.c", "data/hit_00.c", "data/hit_dt00.c"};
    for (int i = 0; i < 4; i++) copy_in(data[i]);
    StrList files = src_stage_stage_files(0x00);
    for (size_t i = 0; i < files.n; i++) copy_in(files.v[i]);
    strlist_free(&files);
    for (int f = 0; f < SRC_FILE_COUNT; f++) copy_in(src_files[f].slash); /* the game source files of the rule tables: engine files and row files (lib/src_regions.h) */
    char *shot = in_root("src/shl00_00.c"); /* a shot file of one literal speed (EDIT_SHOT) */
    put_file(shot, "void shl00_00_quill( PLAYER_WORK *ew )\r\n{\r\n\tew->spd.x = 3.0f ;\r\n}\r\n");
    free(shot);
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

/* The shared editor on pl00, whose Save can only reach the scratch root (its backups and its source stage are the
 * scratch ones until end_app). NULL after a failed CHECK. */
static App *open_app(void)
{
    fresh_root();
    App *app = app_test_shared_get(0x00);
    if (!app) return NULL;
    app_test_record_msgs(app->tk, &msgs);
    app->game_root = root;
    app->built_generation = app->rebuilding_generation = app->source_generation;
    backup_git_manager_free(&app->backup_mgr);
    backup_git_manager_init(&app->backup_mgr, root);
    app->backup_mgr.clock = scratch_clock;
    app->backup_mgr.clock_ctx = NULL;
    SrcStage *st = util_xcalloc(1, sizeof *st);
    SrcPatchErr e = {0};
    bool ok = src_stage_open(st, root, 0x00, &e);
    if (!ok) fprintf(stderr, "test_app_baseline: stage: %s\n", e.msg ? e.msg : "?");
    CHECK(ok);
    src_patch_err_free(&e);
    if (!ok) {
        free(st);
        app_test_shared_taint();
        app_test_shared_end();
        return NULL;
    }
    CHECK_INT_EQ(app->src_stage ? app->src_stage->ops.n : 0, 0);
    aside_stage = app->src_stage;
    app->src_stage = scratch_stage = st;
    app_capture_baseline(app);
    return app;
}

/* The end of a test: the editor gets its own stage and backups back; the next test loads pl00 again. */
static void end_app(App *app)
{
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
    uint64_t mtime;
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
        DiskState s = {p, "", ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime};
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

/* the files of after that are new or whose bytes or write time differ from before */
static StrList changed_files(const DiskStates *before, const DiskStates *after)
{
    StrList out = {0};
    for (size_t i = 0; i < after->n; i++) {
        const DiskState *a = &after->v[i], *b = NULL;
        for (size_t j = 0; j < before->n && !b; j++)
            if (app_same_path(before->v[j].path, a->path)) b = &before->v[j];
        if (!b || strcmp(a->digest, b->digest) || a->mtime != b->mtime) strlist_push(&out, a->path);
    }
    return out;
}

static bool same_set(const StrList *a, const StrList *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        bool found = false;
        for (size_t j = 0; j < b->n && !found; j++) found = app_same_path(a->v[i], b->v[j]);
        if (!found) return false;
    }
    return true;
}

static bool in_set(const StrList *l, const char *p)
{
    for (size_t i = 0; i < l->n; i++)
        if (app_same_path(l->v[i], p)) return true;
    return false;
}

/* The files a Save lists are the files it changes; but a table edit lists every file of the tables it keeps in rows (the
 * bounce rules, the air hit rules and the ground hit rules are one editor table), and a Save writes only those whose
 * bytes change: so each file the Save changed is listed, and each one listed and not changed is a file of that area. */
static bool same_set_or_area(const StrList *targets, const StrList *changed, const SrcRegionId *area, size_t n_area)
{
    if (same_set(targets, changed)) return true;
    for (size_t i = 0; i < changed->n; i++)
        if (!in_set(targets, changed->v[i])) return false;
    for (size_t i = 0; i < targets->n; i++) {
        if (in_set(changed, targets->v[i])) continue;
        bool of_area = false;
        for (size_t r = 0; r < n_area && !of_area; r++) {
            char *p = in_root(src_region_path(area[r]));
            of_area = app_same_path(targets->v[i], p);
            free(p);
        }
        if (!of_area) return false;
    }
    return true;
}

static void print_list(const char *head, const StrList *l)
{
    fprintf(stderr, "test_app_baseline: %s:\n", head);
    for (size_t i = 0; i < l->n; i++) fprintf(stderr, "  %s\n", l->v[i]);
}

static bool has_path(const StrList *l, const char *rel)
{
    char *p = in_root(rel);
    bool found = false;
    for (size_t i = 0; i < l->n && !found; i++) found = app_same_path(l->v[i], p);
    free(p);
    return found;
}

/* Save returned true */
static bool save(App *app)
{
    Sleep(20); /* a write time the Save's writes cannot share with the copy's */
    return app_save_all(app);
}

/* ---- the edits a test can make ---- */

typedef enum {
    EDIT_BOX,
    EDIT_BOUNCE,
    EDIT_CANCEL,
    EDIT_GAUGE,
    EDIT_PROP,
    EDIT_OVERRIDE,
    EDIT_SHOT,
    EDIT_RBEAT,
    EDIT_CHAIN,
    EDIT_FROM,
    EDIT_KINDS
} EditKind;
static const char *const edit_names[EDIT_KINDS] = {"hit box",          "bounce rule",       "cancel rule", "normals' whiff gauge",
                                                   "staged property", "movelist override", "shot speed",
                                                   "reverse beat rule", "chain switch",    "From rule"};

static bool make_edit(App *app, EditKind kind)
{
    CharSourceData *cd = app->char_data;
    switch (kind) {
    case EDIT_BOX:
        if (cd->hit_boxes.n < 2) return false;
        cd->hit_boxes.v[1].x += 1;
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
        pyjson_arr_append(traits, pyjson_new_cstr("Outside test"));
        pyjson_obj_set(app->overrides, "traits", traits);
        break;
    }
    case EDIT_SHOT: { /* the literal of the scratch root's shl00_00.c (fresh_root writes it) */
        SrcOp op = SRC_OP("shot", "shl00_00:shl00_00_quill:x:0");
        op.has_value = true;
        op.value = CHAR_PROPS_FLOAT(4.0);
        op.has_old = true;
        op.old = 3.0;
        StrList written = {0};
        SrcPatchErr e = {0};
        bool ok = src_stage_apply(app->src_stage, &op, &written, &e);
        strlist_free(&written);
        src_patch_err_free(&e);
        if (!ok) return false;
        break;
    }
    case EDIT_RBEAT: { /* the three tables hold no row in src/pl_com.c: an edit adds one */
        RbeatRule r = {app->char_id, 70, util_xstrdup("baseline test reverse beat")};
        VEC_PUSH(&app->rbeat_rules, r);
        break;
    }
    case EDIT_CHAIN: {
        ChainOffRule r = {app->char_id, util_xstrdup("baseline test chains off")};
        VEC_PUSH(&app->chain_off_rules, r);
        break;
    }
    case EDIT_FROM: {
        NmlFromRule r = {app->char_id, 2, 1, 0, util_xstrdup("baseline test from")};
        VEC_PUSH(&app->from_rules, r);
        break;
    }
    default:
        return false;
    }
    app_recompute_dirty(app);
    return true;
}

/* ---- step 1: the files a Save writes ---- */

/* For each kind of edit: the files app_save_targets reports are exactly the files the Save then changes on disk, and
 * they hold the kind's own file. */
static void test_the_reported_files_are_the_files_save_writes(void)
{
    /* the file each kind of edit is written into: the table's own (the file of its region, src_regions) */
    const char *const own[EDIT_KINDS] = {"data/hit_00.c", src_region_path(SRC_REGION_BOUNCE_RULES), src_region_path(SRC_REGION_CANCEL_RULES),
                                         "src/pl_act.c", NULL, "tools/move_editor/move_overrides/char_00.json", "src/shl00_00.c",
                                         src_region_path(SRC_REGION_REVERSE_BEAT), src_region_path(SRC_REGION_CHAIN_RULES),
                                         src_region_path(SRC_REGION_NML_FROM_RULES)};
    static const EditKind table_kinds[] = {EDIT_BOUNCE, EDIT_CANCEL, EDIT_GAUGE, EDIT_RBEAT, EDIT_CHAIN, EDIT_FROM};
    static const char *const engine[] = {"src/pl_bounce.c", "src/pl_com.c", "src/pl_act.c", "src/pl_pds.c"};
    for (int k = 0; k < EDIT_KINDS; k++) {
        App *app = open_app();
        CHECK(app != NULL);
        if (!app) return;
        bool edited = make_edit(app, (EditKind)k);
        if (!edited) fprintf(stderr, "test_app_baseline: no %s edit\n", edit_names[k]);
        CHECK(edited);
        StrList targets = app_save_targets(app, root);
        DiskStates before = disk_states();
        CHECK(save(app));
        DiskStates after = disk_states();
        StrList changed = changed_files(&before, &after);
        static const SrcRegionId bounce_area[] = {SRC_REGION_BOUNCE_RULES, SRC_REGION_AIR_HIT_RULES, SRC_REGION_GROUND_HIT_RULES};
        bool same = k == EDIT_BOUNCE ? same_set_or_area(&targets, &changed, bounce_area, 3) : same_set(&targets, &changed);
        if (!same) {
            fprintf(stderr, "test_app_baseline: %s\n", edit_names[k]);
            print_list("reported", &targets);
            print_list("written", &changed);
        }
        CHECK(same);
        CHECK(has_path(&targets, "data/char_00.c")); /* every Save makes the data files again */
        char *dat = in_root("ports/build-dist/disc/PL00_DAT.BIN");
        CHECK(has_path(&targets, "ports/build-dist/disc/PL00_DAT.BIN") == util_file_exists(dat));
        free(dat);
        if (own[k]) CHECK(has_path(&targets, own[k]));
        if (k == EDIT_PROP) CHECK(targets.n > 5);
        for (size_t j = 0; j < sizeof table_kinds / sizeof *table_kinds; j++) /* no other table's file, no engine file of its own */
            if (own[table_kinds[j]] && (!own[k] || strcmp(own[table_kinds[j]], own[k])))
                CHECK(!has_path(&targets, own[table_kinds[j]]));
        for (size_t j = 0; j < sizeof engine / sizeof *engine; j++)
            if (!own[k] || strcmp(engine[j], own[k])) CHECK(!has_path(&targets, engine[j]));
        strlist_free(&changed);
        strlist_free(&targets);
        disk_states_free(&before);
        disk_states_free(&after);
        end_app(app);
    }
}

/* ---- step 2: an outside change to a file the Save does not write is accepted ---- */

typedef enum { OUT_BOUNCE, OUT_ACT, OUT_COM, OUT_KINDS } OutsideKind;
/* the file each kind of outside change writes: the file of the table's region (src_regions) */
static const char *outside_rel_of(int kind)
{
    return kind == OUT_BOUNCE ? src_region_path(SRC_REGION_BOUNCE_RULES)
           : kind == OUT_ACT  ? src_region_path(SRC_REGION_GAUGE_TBL)
                              : src_region_path(SRC_REGION_CANCEL_RULES);
}

/* writes a changed value into the scratch root's shared source with the game's own writers, as another tool would */
static bool outside_change(App *app, OutsideKind kind)
{
    switch (kind) {
    case OUT_BOUNCE: {
        BounceVec v = c_data_bounce_rules_copy(app->bounce_rules.v, app->bounce_rules.n);
        bool ok = v.n > 0;
        if (ok) v.v[0].height += 2.0; /* A bounce row, independent of the reaction-only rows at the end. */
        ok = ok && c_data_save_bounce_rules(root, v.v, v.n);
        c_data_bounce_rules_free(&v);
        return ok;
    }
    case OUT_ACT: {
        IntVec v = c_data_intvec_copy(app->atck_gauge_tbl.v, app->atck_gauge_tbl.n);
        bool ok = v.n > 1;
        if (ok) v.v[v.n - 1] += 3;
        ok = ok && c_data_save_atck_gauge_tbl(root, v.v, v.n);
        VEC_FREE(&v);
        return ok;
    }
    case OUT_COM: {
        CancelVec v = c_data_cancel_rules_copy(app->cancel_rules.v, app->cancel_rules.n);
        bool ok = v.n > 0;
        if (ok) v.v[v.n - 1].flags ^= 0x02;
        ok = ok && c_data_save_cancel_rules(root, v.v, v.n);
        c_data_cancel_rules_free(&v);
        return ok;
    }
    default:
        return false;
    }
}

/* the editor's table of the kind is what the scratch root's file holds now */
static bool table_is_the_disk(App *app, OutsideKind kind)
{
    bool same = false;
    switch (kind) {
    case OUT_BOUNCE: {
        BounceVec d = {0};
        c_data_parse_bounce_rules(root, &d);
        same = d.n == app->bounce_rules.n;
        for (size_t i = 0; same && i < d.n; i++)
            same = d.v[i].pl_type == app->bounce_rules.v[i].pl_type && d.v[i].atck_no == app->bounce_rules.v[i].atck_no &&
                   d.v[i].height == app->bounce_rules.v[i].height && d.v[i].prop == app->bounce_rules.v[i].prop;
        c_data_bounce_rules_free(&d);
        break;
    }
    case OUT_ACT: {
        IntVec d = {0};
        c_data_parse_atck_gauge_tbl(root, &d);
        same = d.n == app->atck_gauge_tbl.n && (!d.n || !memcmp(d.v, app->atck_gauge_tbl.v, d.n * sizeof d.v[0]));
        VEC_FREE(&d);
        break;
    }
    case OUT_COM: {
        CancelVec d = {0};
        c_data_parse_cancel_rules(root, &d);
        same = d.n == app->cancel_rules.n;
        for (size_t i = 0; same && i < d.n; i++)
            same = d.v[i].pl_type == app->cancel_rules.v[i].pl_type && d.v[i].move_id == app->cancel_rules.v[i].move_id &&
                   d.v[i].flags == app->cancel_rules.v[i].flags && d.v[i].vers == app->cancel_rules.v[i].vers;
        c_data_cancel_rules_free(&d);
        break;
    }
    default:
        break;
    }
    return same;
}

/* The scratch root's hit box 1 of pl00, as data/hit_00.c holds it now; -1 when it cannot be read. */
static int64_t saved_box_x(void)
{
    CharSourceData cd = {0};
    char *err = NULL;
    int64_t x = -1;
    if (c_data_load_character(root, 0x00, &cd, &err) && cd.hit_boxes.n > 1) x = cd.hit_boxes.v[1].x;
    free(err);
    c_data_free(&cd);
    return x;
}

static bool output_has(App *app, const char *text)
{
    char *out = app_output_text(app);
    bool has = out && strstr(out, text);
    free(out);
    return has;
}

/* A box edit is pending (an undo step); the shared source changes outside the editor; Save succeeds and takes the
 * outside change as it is: the data file has the box edit, the shared source keeps the outside bytes, the editor's
 * table shows the outside value, nothing is unsaved, and undo and redo of the box edit work as after any Save. */
static void test_an_outside_change_to_a_file_save_does_not_write_is_accepted(void)
{
    for (int k = 0; k < OUT_KINDS; k++) {
        App *app = open_app();
        CHECK(app != NULL);
        if (!app) return;
        int64_t x0 = app->char_data->hit_boxes.n > 1 ? app->char_data->hit_boxes.v[1].x : -1;
        app_push_undo(app, "move atk box");
        CHECK(make_edit(app, EDIT_BOX));
        CHECK(app->dirty_data);
        CHECK(outside_change(app, (OutsideKind)k));
        CHECK(!table_is_the_disk(app, (OutsideKind)k)); /* the editor still shows the loaded value */
        char *file = in_root(outside_rel_of(k));
        char *outside = read_all(file);
        CHECK(save(app));
        CHECK_INT_EQ(msgs.count, 0);
        char *now = read_all(file);
        CHECK(outside && now && !strcmp(outside, now)); /* the outside bytes, byte for byte */
        CHECK_INT_EQ(saved_box_x(), x0 + 1);             /* the box edit was saved */
        CHECK(table_is_the_disk(app, (OutsideKind)k));
        CHECK_INT_EQ(app_changes(app)->n, 0);
        CHECK(!app->dirty_data && !app->dirty_src_c);
        char *want = fmt("Accepted outside changes to %s (not touched by your edits).", outside_rel_of(k));
        bool said = output_has(app, want);
        if (!said) fprintf(stderr, "test_app_baseline: the Output pane lacks \"%s\"\n", want);
        CHECK(said);
        free(want);
        CHECK(util_startswith(tkc_var_get(app->tk, app->var_status), "Saved C sources"));
        app_undo(app);
        CHECK_INT_EQ(app->char_data->hit_boxes.v[1].x, x0);
        CHECK(app->dirty_data);
        CHECK(table_is_the_disk(app, (OutsideKind)k)); /* the undo step does not bring the old table back */
        app_redo(app);
        CHECK_INT_EQ(app->char_data->hit_boxes.v[1].x, x0 + 1);
        CHECK(!app->dirty_data);
        CHECK(table_is_the_disk(app, (OutsideKind)k));
        CHECK_INT_EQ(app_changes(app)->n, 0);
        now = (free(now), read_all(file));
        CHECK(outside && now && !strcmp(outside, now));
        free(now);
        free(outside);
        free(file);
        end_app(app);
    }
}

/* ---- step 3: an outside change to a file the Save writes is refused by name ---- */

/* A cancel rule is edited and src/rules/cancel_rules.h changes outside the editor: Save writes nothing; the box names the file and
 * the change; No (keep editing) keeps the edit; Yes reloads the character and the edit is gone. */
static void test_an_outside_change_to_a_file_save_writes_is_refused_by_name(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    app_push_undo(app, "cancel rule");
    CHECK(make_edit(app, EDIT_CANCEL));
    CHECK(app->cancel_dirty);
    const AppChangeVec *ch = app_changes(app);
    CHECK_INT_EQ(ch->n, 1);
    char *line = util_xstrdup(ch->n ? ch->v[0].line : "?");
    CHECK(outside_change(app, OUT_COM));
    DiskStates before = disk_states();
    msgs.yesno = TKC_MSG_NO;
    CHECK(!save(app));
    DiskStates after = disk_states();
    StrList changed = changed_files(&before, &after);
    if (changed.n) print_list("written by a refused Save", &changed);
    CHECK_INT_EQ(changed.n, 0); /* nothing written */
    strlist_free(&changed);
    CHECK_INT_EQ(msgs.count, 1);
    CHECK(msgs.kind[0] == TKC_MSG_YESNO);
    CHECK_STR_EQ(msgs.title[0], "Save refused");
    const char *text = msgs.text[0];
    CHECK(util_startswith(text, "src/rules/cancel_rules.h changed outside the editor after it was loaded or saved, and your "
                                "unsaved edits write it.\n"));
    CHECK(strstr(text, line) != NULL); /* the change that writes it */
    CHECK(strstr(text, "Nothing was saved") != NULL);
    CHECK(strstr(text, "lose this 1 unsaved change?") != NULL);
    if (!strstr(text, line)) fprintf(stderr, "test_app_baseline: the box says:\n%s\n", text);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status),
                 "Save refused: src/rules/cancel_rules.h changed outside the editor; edits remain unsaved.");
    /* No: the edit stays */
    CHECK(app->cancel_dirty);
    CHECK_INT_EQ(app_changes(app)->n, 1);
    CHECK(!table_is_the_disk(app, OUT_COM));
    /* Yes: the character is loaded again and the edit is gone */
    int loads = app_load_count(app);
    msgs.yesno = TKC_MSG_YES;
    CHECK(!save(app));
    CHECK_INT_EQ(msgs.count, 2);
    CHECK_STR_EQ(msgs.title[1], "Save refused");
    CHECK_INT_EQ(app_load_count(app), loads + 1);
    CHECK(!app->cancel_dirty);
    CHECK_INT_EQ(app_changes(app)->n, 0);
    disk_states_free(&before);
    disk_states_free(&after);
    free(line);
    end_app(app);
}

/* ---- step 4: undo and redo ---- */

/* a staged property edit as one undo step; false when it could not be staged */
static bool staged_prop_step(App *app)
{
    app_push_undo(app, "character walk_fwd");
    bool ok = make_edit(app, EDIT_PROP);
    CHECK(ok);
    CHECK(app->dirty_src_c);
    CHECK(app->src_stage->ops.n == 1);
    return ok && app->src_stage->ops.n == 1;
}

/* An undo or redo of a staged source edit, after the bounce rules' file changed outside the editor (neither the edit nor the
 * state before it writes it): the change is accepted and the step runs (it was refused before). */
static void test_undo_and_redo_accept_an_outside_change_the_step_does_not_write(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!staged_prop_step(app)) {
        end_app(app);
        return;
    }
    CHECK(outside_change(app, OUT_BOUNCE));
    app_undo(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 0);
    CHECK_INT_EQ(app->redo_stack.n, 1);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Undid: character walk_fwd");
    char *accepted = fmt("Accepted outside changes to %s (not touched by your edits).", src_region_path(SRC_REGION_BOUNCE_RULES));
    CHECK(output_has(app, accepted));
    free(accepted);
    CHECK(table_is_the_disk(app, OUT_BOUNCE));
    CHECK_INT_EQ(app_changes(app)->n, 0);
    /* and again before the redo */
    char *file = in_root(src_region_path(SRC_REGION_BOUNCE_RULES));
    char *text = read_all(file);
    char *more = fmt("%s/* outside, again */\n", text ? text : "");
    put_file(file, more);
    app_redo(app);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Redid: character walk_fwd");
    char *now = read_all(file);
    CHECK(now && !strcmp(now, more)); /* never written by the editor */
    free(now);
    free(more);
    free(text);
    free(file);
    end_app(app);
}

/* An undo of a staged source edit after a file the edit writes changed outside the editor: refused, the status names
 * the file, nothing is undone, and the file keeps the outside bytes. */
static void test_undo_is_refused_by_name_when_the_step_writes_the_changed_file(void)
{
    App *app = open_app();
    CHECK(app != NULL);
    if (!app) return;
    if (!staged_prop_step(app)) {
        end_app(app);
        return;
    }
    CHECK(app->src_stage->touched.n > 0);
    const char *rel = app->src_stage->touched.n ? app->src_stage->touched.v[0] : "src/chrdef.c";
    char *rel_copy = util_xstrdup(rel);
    char *file = in_root(rel_copy);
    char *text = read_all(file);
    char *outside = fmt("%s/* outside */\n", text ? text : "");
    put_file(file, outside);
    app_undo(app);
    char *want = fmt("Undo refused: %s changed outside the editor, and this step or your unsaved edits write it.",
                     rel_copy);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), want);
    CHECK_INT_EQ(app->src_stage->ops.n, 1);
    CHECK_INT_EQ(app->undo_stack.n, 1);
    CHECK_INT_EQ(app->redo_stack.n, 0);
    char *now = read_all(file);
    CHECK(now && !strcmp(now, outside));
    free(now);
    free(want);
    free(outside);
    free(text);
    free(file);
    free(rel_copy);
    end_app(app);
}

void suite_app_baseline(void)
{
    snprintf(root, sizeof root, "%s\\baseline_root", test_tmp());
    test_the_reported_files_are_the_files_save_writes();
    test_an_outside_change_to_a_file_save_does_not_write_is_accepted();
    test_an_outside_change_to_a_file_save_writes_is_refused_by_name();
    test_undo_and_redo_accept_an_outside_change_the_step_does_not_write();
    test_undo_is_refused_by_name_when_the_step_writes_the_changed_file();
    app_test_shared_close();
    remove_tree(root);
}
