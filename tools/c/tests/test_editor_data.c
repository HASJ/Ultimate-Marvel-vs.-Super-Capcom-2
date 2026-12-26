/* test_editor_data: tools/move_editor/test_editor_data.py (all 32 cases), with the cases of other Python test files that call
 * editor_data and need no Tk:
 *   - test_catalog_forms.py EditorStanceTests: test_the_stance_without_a_row, test_the_stance_of_the_row,
 *     test_the_assist_entry_takes_the_assist_rows_stance (test_the_app_callers drives the Tk app: it stays in Python);
 *   - test_form_pages.py EditorMoveFormTests (all 3; SakuraPageTests is in test_gen_build.c, SubsetWriteTests in
 *     test_pages_forms.c);
 *   - test_form_palettes.py ModeMovesTests.test_a_mode_only_move_selects_the_mode_line_and_renders_in_its_colour: its loop over
 *     the editor's moves (form_index), which test_form_palettes.c leaves out; the rendering half is in test_form_palettes.c.
 * test_dhalsim_variants.py is in test_pages_forms.c. test_editor.py test_19 drives the Tk app and stays in Python.
 *
 * One case checks less than the Python's: test_adapter_shares_edited_boxes asserts that the view shares the character's lists
 * (assertIs); the C view copies them (frame_data.h), so the case checks that the copies are equal.
 *
 * MeasureAndSyncTests start no measurer and no game: stub batch files in test_tmp() stand in for the two C programs, as the
 * Python's stub scripts do; test_a_timeout_ends_the_child_and_its_children is the C's own (the job object of run_streaming).
 * Every file a case writes is under test_tmp().
 *
 * Cut by the user's ruling of 2026-11-26: MeasuredTests.test_ryu_5lp_joins_measured (it wrote down a real row's measured
 * values); the values of Ryu's 5LP that test_live_row_follows_edits and test_edited_row_loses_its_measurement_and_others_keep_it
 * wrote down are now checked against the row before the edit; the pass over every character runs over three by default (see
 * character_pass). */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "calc_core.h"
#include "editor_data.h"
#include "editor_data_priv.h"
#include "frame_data.h"
#include "gen_build.h"
#include "gen_page.h"
#include "move_catalog.h"
#include "pl_dat.h"
#include "proc.h"
#include "pyjson.h"
#include "test.h"
#include "util.h"

#include <windows.h>
#include <tlhelp32.h>

void suite_editor_data(void);

#define SPIDER 0x0C
#define SAKURA 0x22

static bool playable(int cid)
{
    return cid != 0x18 && cid != 0x19 && cid != 0x1A; /* the 3 Abyss forms are boss-only */
}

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

static void report(const char *err)
{
    if (err) printf("  error: %s\n", err);
}

static char *odir(void)
{
    return util_path_join(test_root(), "tools/move_editor/move_overrides");
}

static McCatalog *catalog_for(int cid, const PyJson *overrides)
{
    char *dir = odir(), *err = NULL;
    McCatalog *cat = move_catalog_build_catalog(test_root(), cid, NULL, true, overrides, dir, &err);
    report(err);
    CHECK(cat != NULL);
    free(err);
    free(dir);
    if (!cat) util_die("no catalog for %02x", cid);
    return cat;
}

static void load_cd(int cid, CharSourceData *cd)
{
    char *err = NULL;
    if (!c_data_load_character(test_root(), cid, cd, &err)) util_die("load_character %02x: %s", cid, err ? err : "");
}

static bool moves_for(int cid, const CharSourceData *cd, const McCatalog *cat, const BounceVec *bounce, const PyJson *over,
                      EdMoves *out)
{
    char *err = NULL;
    bool ok = editor_data_build_editor_moves(test_root(), cid, cd, cat, bounce, over, out, &err);
    report(err);
    CHECK(ok);
    free(err);
    return ok;
}

/* load(cid): (CharSourceData, catalog, moves) of a character, loaded once per run. */
typedef struct {
    bool loaded;
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
} Loaded;
static Loaded cache[GEN_ALL_CHARS];

static Loaded *load(int cid)
{
    Loaded *l = &cache[cid];
    if (!l->loaded) {
        load_cd(cid, &l->cd);
        l->cat = catalog_for(cid, NULL);
        moves_for(cid, &l->cd, l->cat, NULL, NULL, &l->moves);
        l->loaded = true;
    }
    return l;
}

static void release(Loaded *l)
{
    if (!l->loaded) return;
    editor_data_moves_free(&l->moves);
    move_catalog_catalog_free(l->cat);
    c_data_free(&l->cd);
    *l = (Loaded){0};
}

static void unload_all(void)
{
    for (int i = 0; i < GEN_ALL_CHARS; i++) release(&cache[i]);
}

/* The loops over every character: the cached one when a case loaded it, else one loaded into *own, which the caller releases
 * (the 32-bit process cannot hold all 56 at once). */
static Loaded *load_once(int cid, Loaded *own)
{
    if (cache[cid].loaded) return &cache[cid];
    load_cd(cid, &own->cd);
    own->cat = catalog_for(cid, NULL);
    moves_for(cid, &own->cd, own->cat, NULL, NULL, &own->moves);
    own->loaded = true;
    return own;
}

static const FdI64Map *ref(void)
{
    char *err = NULL;
    const FdI64Map *r = editor_data_ref_damage(test_root(), &err);
    report(err);
    free(err);
    if (!r) util_die("no ref_damage");
    return r;
}

static const BounceVec *rules(void)
{
    return editor_data_bounce_rules(test_root());
}

static bool live(const FdPlDatCharData *pl, const EdMove *m, GenRow *out)
{
    char *err = NULL;
    bool ok = editor_data_live_row(test_root(), pl, m, ref(), rules(), out, &err);
    report(err);
    free(err);
    return ok;
}

/* signature(row): (values, props, non_attack, src) */
static bool same_signature(const GenRow *a, const GenRow *b)
{
    if (strcmp(a->st, b->st) || strcmp(a->act, b->act) || strcmp(a->rec, b->rec) || strcmp(a->hit, b->hit) ||
        strcmp(a->blk, b->blk) || strcmp(a->src, b->src) || a->non_attack != b->non_attack || a->props.n != b->props.n)
        return false;
    for (size_t i = 0; i < a->props.n; i++)
        if (strcmp(a->props.v[i], b->props.v[i])) return false;
    return true;
}

static bool in_list(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

static const EdMove *find_move(const EdMoves *moves, const char *move_id)
{
    for (size_t i = 0; i < moves->n; i++)
        if (!strcmp(moves->v[i].move_id, move_id)) return &moves->v[i];
    return NULL;
}

static bool has_category(const EdMoves *moves, const char *cat)
{
    for (size_t i = 0; i < moves->n; i++)
        if (!strcmp(moves->v[i].category, cat)) return true;
    return false;
}

static size_t first_category(const EdMoves *moves, const char *cat)
{
    for (size_t i = 0; i < moves->n; i++)
        if (!strcmp(moves->v[i].category, cat)) return i;
    return (size_t)-1;
}

static CGFrame *first_frame(CharSourceData *cd, const GenState *st)
{
    const char *tbl = cd->char_tbl.v[st->group];
    SmapVal v;
    if (!smap_get(&cd->group_tables, tbl, &v)) util_die("no group table %s", tbl);
    const StrList *targets = v.p;
    if (!smap_get(&cd->sequences, targets->v[st->anim], &v)) util_die("no sequence %s", targets->v[st->anim]);
    size_t n = 0;
    CGFrame **frames = c_data_seq_frames(v.p, &n);
    CGFrame *f = n ? frames[0] : NULL;
    free(frames);
    if (!f) util_die("no frame");
    return f;
}

/* ---- files under test_tmp() ---- */

static void rm_tree(const char *path)
{
    DWORD attrs = GetFileAttributesA(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return;
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
        char *pattern = fmt("%s\\*", path);
        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(pattern, &fd);
        free(pattern);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
                char *child = fmt("%s\\%s", path, fd.cFileName);
                rm_tree(child);
                free(child);
            } while (FindNextFileA(h, &fd));
            FindClose(h);
        }
        RemoveDirectoryA(path);
    } else {
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        DeleteFileA(path);
    }
}

/* A new empty folder test_tmp()/editor_data/<name>. */
static char *fresh_dir(const char *name)
{
    char *dir = fmt("%s/editor_data/%s", test_tmp(), name);
    rm_tree(dir);
    if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    return dir;
}

static void write_file(const char *dir, const char *name, const char *text)
{
    char *path = util_path_join(dir, name);
    char *slash = strrchr(path, '/');
    char *bslash = strrchr(path, '\\');
    if (bslash > slash) slash = bslash;
    if (slash) {
        char *parent = util_xstrndup(path, (size_t)(slash - path));
        util_mkdirs(parent);
        free(parent);
    }
    if (!util_write_bytes(path, text, strlen(text))) util_die("cannot write %s", path);
    free(path);
}

static char *page_path(int cid)
{
    return fmt("%s/ports/port/dist/movelists/char_%02x.ml", test_root(), cid);
}

static char *render(int cid, const CharSourceData *cd, const McCatalog *cat, const PyJson *over)
{
    char *err = NULL;
    char *text = editor_data_render_temp_ml(test_root(), cid, cd, cat, NULL, over, &err);
    report(err);
    free(err);
    CHECK(text != NULL);
    return text ? text : util_xstrdup("");
}

/* ==== AdapterTests ==== */

static bool timing_equal(const FdTiming *a, const FdTiming *b)
{
    if (a->has_startup != b->has_startup || (a->has_startup && a->startup != b->startup)) return false;
    if (a->active != b->active || a->active_hits != b->active_hits || a->active_gaps != b->active_gaps ||
        a->recovery != b->recovery || a->total != b->total || a->last_active_end != b->last_active_end ||
        a->hit_tick != b->hit_tick || a->run_count != b->run_count || a->frame_count != b->frame_count)
        return false;
    if (a->hold_before_active != b->hold_before_active || a->hold_after_active != b->hold_after_active ||
        a->has_hold != b->has_hold || a->recovery_legacy != b->recovery_legacy || a->projectile != b->projectile)
        return false;
    if (strcmp(a->chain_note, b->chain_note) || strcmp(a->flash_cite, b->flash_cite)) return false;
    if (a->rows.n != b->rows.n) return false;
    for (size_t i = 0; i < a->rows.n; i++)
        if (a->rows.v[i].ticks != b->rows.v[i].ticks || a->rows.v[i].prm != b->rows.v[i].prm || a->rows.v[i].end != b->rows.v[i].end)
            return false;
    if (a->hit_row != b->hit_row || a->eff_start != b->eff_start || a->has_raw_recovery != b->has_raw_recovery ||
        (a->has_raw_recovery && a->raw_recovery != b->raw_recovery) || a->has_image != b->has_image || a->image_ofs != b->image_ofs)
        return false;
    if (a->has_image && (a->image_len != b->image_len || memcmp(a->image, b->image, a->image_len))) return false;
    return true;
}

static void test_adapter_equals_binary_timing(void)
{
    static const int ids[] = {0x00, 0x05, 0x12, 0x39};
    for (size_t k = 0; k < sizeof ids / sizeof *ids; k++) {
        int cid = ids[k];
        FdPlDatCharData binary, view;
        char *err = NULL;
        CHECK(frame_data_load_char_binary(test_root(), cid, NULL, &binary, &err) == FD_OK);
        free(err);
        CHECK_STR_EQ(binary.source, "binary"); /* PLXX_DAT.BIN missing: the comparison would be source vs source */
        editor_data_pl_data_from_char(&load(cid)->cd, &view);
        CHECK_STR_EQ(view.source, "source");
        size_t common = 0, bad = 0;
        for (size_t i = 0; i < binary.anims.v.n; i++) {
            const FdAnim *b = &binary.anims.v.v[i];
            const FdAnim *s = frame_data_anims_get(&view.anims, b->group, b->anim);
            if (!s) continue;
            common++;
            FdTiming want, got;
            frame_data_compute_sequence_timing(b->frames.v, b->frames.n, binary.frame_boxes.v, binary.frame_boxes.n, FRAME_DATA_HOLD_DUR,
                                               false, &want);
            frame_data_compute_sequence_timing(s->frames.v, s->frames.n, view.frame_boxes.v, view.frame_boxes.n, FRAME_DATA_HOLD_DUR,
                                               false, &got);
            if (!timing_equal(&got, &want)) {
                if (bad++ < 5) printf("  %02x state %" PRId64 ":%" PRId64 " differs\n", cid, b->group, b->anim);
            }
            frame_data_timing_free(&want);
            frame_data_timing_free(&got);
        }
        CHECK(common > 50);
        CHECK_INT_EQ(bad, 0);
        frame_data_free(&binary);
        frame_data_free(&view);
    }
}

static void test_adapter_shares_edited_boxes(void)
{
    CharSourceData cd;
    load_cd(0x00, &cd);
    FdPlDatCharData view;
    editor_data_pl_data_from_char(&cd, &view);
    /* the Python asserts the view shares the lists; the C view holds equal copies (frame_data.h) */
    CHECK_INT_EQ(view.frame_boxes.n, cd.frame_boxes.n);
    CHECK(view.frame_boxes.n == cd.frame_boxes.n && !memcmp(view.frame_boxes.v, cd.frame_boxes.v, cd.frame_boxes.n * sizeof *cd.frame_boxes.v));
    CHECK_INT_EQ(view.hit_data.n, cd.hit_data.n);
    bool same = view.hit_data.n == cd.hit_data.n;
    for (size_t i = 0; same && i < cd.hit_data.n; i++) same = !memcmp(view.hit_data.v[i].v, cd.hit_data.v[i].v, sizeof cd.hit_data.v[i].v);
    CHECK(same);
    frame_data_free(&view);
    c_data_free(&cd);
}

/* ==== MoveListTests ==== */

static void test_ryu_has_every_category_it_can(void)
{
    const EdMoves *moves = &load(0x00)->moves;
    static const char *const want[] = {"Normals", "Command Normals", "Throws", "Specials", "Hypers", "Assists"};
    for (size_t i = 0; i < sizeof want / sizeof *want; i++) CHECK(has_category(moves, want[i]));
    bool sorted = true;
    size_t assists = 0;
    for (size_t i = 0; i < moves->n; i++) {
        if (i && editor_data_category_index(moves->v[i - 1].category) > editor_data_category_index(moves->v[i].category)) sorted = false;
        if (!strcmp(moves->v[i].category, "Assists")) assists++;
    }
    CHECK(sorted); /* grouped by category, in order */
    CHECK_INT_EQ(assists, 3);
}

static void test_every_category_is_covered(void)
{
    /* Ryu has no target combos or follow-ups; Hayato (12) has the combos and Strider (05) the follow-ups */
    for (int c = 0; c < EDITOR_DATA_N_CATEGORIES; c++) {
        bool seen = false;
        static const int ids[] = {0x00, 0x05, 0x12};
        for (size_t k = 0; k < 3 && !seen; k++) seen = has_category(&load(ids[k])->moves, editor_data_categories[c]);
        if (!seen) printf("  no move of category %s\n", editor_data_categories[c]);
        CHECK(seen);
    }
}

static void test_strider_wall_cling_followups(void)
{
    const EdMoves *moves = &load(0x05)->moves;
    size_t n = 0;
    const char *parent = NULL;
    bool one_parent = true, all_states = true, all_child = true;
    for (size_t i = 0; i < moves->n; i++) {
        const EdMove *m = &moves->v[i];
        if (strcmp(m->category, "Follow-ups")) continue;
        n++;
        if (parent && strcmp(parent, m->catalog_key)) one_parent = false;
        parent = m->catalog_key;
        if (!m->states.n) all_states = false;
        if (!m->row || !m->row->child) all_child = false;
    }
    CHECK_INT_EQ(n, 7);
    CHECK(one_parent);
    bool special = false;
    for (size_t i = 0; parent && i < moves->n; i++)
        if (!strcmp(moves->v[i].catalog_key, parent) && !strcmp(moves->v[i].category, "Specials")) special = true;
    CHECK(special);
    CHECK(all_states);
    CHECK(all_child);
    /* follow-ups sit between the specials and the hypers */
    CHECK(first_category(moves, "Specials") < first_category(moves, "Follow-ups"));
    CHECK(first_category(moves, "Follow-ups") < first_category(moves, "Hypers"));
}

static void test_a_command_no_routine_reads_has_no_move(void)
{
    /* Bone Wolverine's sp_fatal and sp_charge commands are read by no check routine: no page row, no editor move; the catalog
     * keeps them */
    Loaded *l = load(0x39);
    static const char *const dead[] = {"sp_fatal", "sp_charge"};
    for (size_t k = 0; k < 2; k++) {
        CHECK(move_catalog_catalog_move_by_key(l->cat, dead[k]) != NULL);
        bool listed = false;
        for (size_t i = 0; i < l->moves.n; i++)
            if (!strcmp(l->moves.v[i].catalog_key, dead[k])) listed = true;
        CHECK(!listed);
    }
    bool any_unused = false;
    for (size_t i = 0; i < l->moves.n; i++) any_unused |= l->moves.v[i].unused;
    CHECK(!any_unused);
}

static void test_a_skipped_move_is_unused(void)
{
    /* Sakura's Air Shououken is marked "skip" by the overrides: its rows are unused and no other row is */
    const EdMoves *moves = &load(0x22)->moves;
    StrList unused = {0};
    for (size_t i = 0; i < moves->n; i++)
        if (moves->v[i].unused && !in_list(&unused, moves->v[i].catalog_key)) strlist_push(&unused, moves->v[i].catalog_key);
    CHECK_INT_EQ(unused.n, 2);
    CHECK(in_list(&unused, "sp_jshouou"));
    CHECK(in_list(&unused, "sp_jshouou@dark"));
    size_t live_n = 0;
    bool live_unused = false;
    for (size_t i = 0; i < moves->n; i++) {
        const EdMove *m = &moves->v[i];
        if ((strcmp(m->category, "Specials") && strcmp(m->category, "Hypers")) || in_list(&unused, m->catalog_key)) continue;
        live_n++;
        live_unused |= m->unused;
    }
    CHECK(live_n > 0 && !live_unused);
    strlist_free(&unused);
}

static void test_specials_carry_catalog_links(void)
{
    Loaded *l = load(0x00);
    const EdMove *hado = NULL;
    for (size_t i = 0; i < l->moves.n; i++) {
        const EdMove *m = &l->moves.v[i];
        if (!strcmp(m->category, "Specials") || !strcmp(m->category, "Hypers")) {
            CHECK(move_catalog_catalog_move_by_key(l->cat, m->catalog_key) != NULL);
            CHECK(*m->vkey);
            CHECK(m->states.n > 0);
        } else if (!strcmp(m->category, "Normals")) {
            CHECK_STR_EQ(m->catalog_key, "");
        }
        if (!hado && ((!strcmp(m->category, "Specials") && !strcmp(m->catalog_key, "sp_hadou")) || util_startswith(m->label, "Hadouken")))
            hado = m;
    }
    CHECK(hado != NULL);
    GenState ps;
    CHECK(hado && editor_data_primary_state(hado, &ps));
    bool in = false;
    for (size_t i = 0; hado && i < hado->states.n; i++)
        if (hado->states.v[i].group == ps.group && hado->states.v[i].anim == ps.anim && hado->states.v[i].effect == ps.effect) in = true;
    CHECK(in);
}

static void test_assists_link_to_moves_and_thc(void)
{
    Loaded *l = load(0x00);
    static const char *const slots[] = {"alpha", "beta", "gamma"};
    size_t k = 0;
    FdPlDatCharData pl;
    editor_data_pl_data_from_char(&l->cd, &pl);
    for (size_t i = 0; i < l->moves.n; i++) {
        const EdMove *m = &l->moves.v[i];
        if (strcmp(m->category, "Assists")) continue;
        CHECK(k < 3 && m->assist && !strcmp(m->assist->slot, slots[k]));
        k++;
        CHECK(move_catalog_catalog_move_by_key(l->cat, m->catalog_key) != NULL);
        CHECK(m->states.n && *m->vkey);
        CHECK(m->assist && m->assist->thc.n > 0); /* every assist has a THC hyper */
        for (size_t t = 0; m->assist && t < m->assist->thc.n; t++) {
            const EdThcLink *th = &m->assist->thc.v[t];
            const McMove *tm = move_catalog_catalog_move_by_key(l->cat, th->catalog_key);
            CHECK(tm != NULL);
            if (tm) CHECK_STR_EQ(tm->kind, "Hyper");
            CHECK(th->states.n && *th->vkey);
        }
        GenRow row;
        char *err = NULL;
        CHECK(!editor_data_live_row(test_root(), &pl, m, ref(), rules(), &row, &err));
        CHECK(err && util_startswith(err, "ValueError: "));
        free(err);
    }
    CHECK_INT_EQ(k, 3);
    frame_data_free(&pl);
}

/* ==== LiveRowTests ==== */

static void test_live_row_follows_edits(void)
{
    CharSourceData cd;
    load_cd(0x00, &cd);
    McCatalog *cat = catalog_for(0x00, NULL);
    EdMoves moves;
    moves_for(0x00, &cd, cat, NULL, NULL, &moves);
    const EdMove *m = find_move(&moves, "norm_5lp");
    CHECK(m != NULL);
    if (m) {
        FdPlDatCharData pl;
        GenRow before, after, again;
        editor_data_pl_data_from_char(&cd, &pl);
        live(&pl, m, &before);
        frame_data_free(&pl);
        first_frame(&cd, &m->states.v[0])->ctr += 2;
        editor_data_pl_data_from_char(&cd, &pl);
        live(&pl, m, &after);
        frame_data_free(&pl);
        CHECK_INT_EQ(atoi(after.st), atoi(before.st) + 2); /* two more frames before the first active one */
        CHECK_STR_EQ(after.act, before.act);
        CHECK_STR_EQ(after.rec, before.rec);
        /* the hit row is edited in place too: more hitstun-affecting data changes the advantage */
        cd.hit_data.v[m->atck_no.value].guard_time += 3;
        editor_data_pl_data_from_char(&cd, &pl);
        live(&pl, m, &again);
        frame_data_free(&pl);
        CHECK(strcmp(again.blk, after.blk) != 0);
        /* and the page row did not move: a live row is a new object */
        CHECK_STR_EQ(m->row->st, before.st);
        gen_row_free(&before);
        gen_row_free(&after);
        gen_row_free(&again);
    }
    editor_data_moves_free(&moves);
    move_catalog_catalog_free(cat);
    c_data_free(&cd);
}

/* ==== BinaryPageTests ==== */

static bool build_binary_page(int cid, const McCatalog *cat, GenCharPage *page)
{
    GenBuildOptions opt = {test_root(), NULL, ref(), rules()};
    char *err = NULL;
    bool ok = gen_build_page(&opt, cid, NULL, cat, NULL, page, &err);
    report(err);
    free(err);
    CHECK(ok);
    return ok;
}

static bool any_group(const FdPlDatCharData *d, int64_t group, bool at_least)
{
    for (size_t i = 0; i < d->anims.v.n; i++) {
        int64_t g = d->anims.v.v[i].group;
        if (at_least ? g >= group : g == group) return true;
    }
    return false;
}

static void test_binary_reader_reads_groups_27_and_28_but_not_padding(void)
{
    /* char_tbl slots after group 27 that repeat another group's table (12, 13, 24, 26, 33) are padding */
    FdPlDatCharData d;
    char *err = NULL;
#define ANIMS(cid) (frame_data_load_char_binary(test_root(), (cid), NULL, &d, &err) == FD_OK)
    CHECK(ANIMS(0x07));
    CHECK(any_group(&d, 27, false)); /* Berserker Barrage's shot */
    CHECK(!any_group(&d, 28, true)); /* entry 28 is the closing 0 */
    frame_data_free(&d);
    CHECK(ANIMS(0x0A));
    CHECK(any_group(&d, 28, false)); /* a real group 28 (pls0a_02.c) */
    frame_data_free(&d);
    static const int pad[] = {0x12, 0x13, 0x24, 0x26};
    for (size_t i = 0; i < 4; i++) {
        CHECK(ANIMS(pad[i]));
        CHECK(!any_group(&d, 28, true));
        frame_data_free(&d);
    }
    CHECK(ANIMS(0x33));
    CHECK(!any_group(&d, 27, false)); /* its group 27 is stand_tbl again */
    frame_data_free(&d);
#undef ANIMS
    free(err);
}

/* ==== TempMlTests ==== */

/* _page_rows(text): {(name, input, ...): the MOVE line's fields}, as "f1\tf2\tf3" -> the fields. */
typedef struct {
    char *key;
    StrList fields;
} PageRow;
typedef VEC(PageRow) PageRows;

static PageRows page_rows(const char *text)
{
    PageRows out = {0};
    StrList lines = util_py_splitlines(text, false);
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (!strcmp(f.v[0], "MOVE") && f.n >= 4) {
            char *key = fmt("%s\t%s\t%s", f.v[1], f.v[2], f.v[3]);
            bool found = false;
            for (size_t j = 0; j < out.n && !found; j++) {
                if (!strcmp(out.v[j].key, key)) {
                    strlist_free(&out.v[j].fields);
                    out.v[j].fields = f;
                    found = true;
                }
            }
            if (found) {
                free(key);
            } else {
                PageRow r = {key, f};
                VEC_PUSH(&out, r);
            }
            continue;
        }
        strlist_free(&f);
    }
    strlist_free(&lines);
    return out;
}

static void page_rows_free(PageRows *r)
{
    for (size_t i = 0; i < r->n; i++) {
        free(r->v[i].key);
        strlist_free(&r->v[i].fields);
    }
    VEC_FREE(r);
}

static bool same_fields(const StrList *a, const StrList *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (strcmp(a->v[i], b->v[i])) return false;
    return true;
}

static void test_edited_row_loses_its_measurement_and_others_keep_it(void)
{
    CharSourceData cd;
    load_cd(0x00, &cd);
    McCatalog *cat = catalog_for(0x00, NULL);
    EdMoves moves;
    moves_for(0x00, &cd, cat, NULL, NULL, &moves);
    char *t0 = render(0x00, &cd, cat, NULL);
    PageRows before = page_rows(t0);
    const EdMove *m = find_move(&moves, "norm_5lp");
    CHECK(m != NULL);
    if (m) first_frame(&cd, &m->states.v[0])->ctr += 2;
    char *t1 = render(0x00, &cd, cat, NULL);
    PageRows after = page_rows(t1);
    CHECK_INT_EQ(before.n, after.n);
    bool keys = before.n == after.n;
    for (size_t i = 0; keys && i < before.n; i++) keys = !strcmp(before.v[i].key, after.v[i].key);
    CHECK(keys);
    size_t at = (size_t)-1;
    for (size_t i = 0; i < before.n && at == (size_t)-1; i++)
        if (!strcmp(before.v[i].fields.v[3], "5LP")) at = i;
    CHECK(at != (size_t)-1);
    if (at != (size_t)-1 && keys) {
        CHECK_STR_EQ(before.v[at].fields.v[9], "M");
        CHECK_STR_EQ(after.v[at].fields.v[9], "C");
        CHECK_INT_EQ(atoi(after.v[at].fields.v[4]), atoi(before.v[at].fields.v[4]) + 2); /* st */
        size_t unchanged = 0;
        bool measured = false;
        for (size_t i = 0; i < before.n; i++) {
            if (i == at || !same_fields(&before.v[i].fields, &after.v[i].fields)) continue;
            unchanged++;
            if (!strcmp(after.v[i].fields.v[9], "M")) measured = true;
        }
        CHECK(unchanged * 10 > before.n * 8);
        CHECK(measured);
    }
    page_rows_free(&before);
    page_rows_free(&after);
    free(t0);
    free(t1);
    editor_data_moves_free(&moves);
    move_catalog_catalog_free(cat);
    c_data_free(&cd);
}

static void test_overrides_argument_renames_a_move_without_touching_the_file(void)
{
    /* The new name reaches the page (with a catalog built here or one built with the same overrides, and through write_temp_ml);
     * the file on disk, load_overrides and the value that was passed stay as they were */
    char *dir = odir();
    char *path = move_catalog_override_path(dir, 0x00);
    size_t disk_len = 0;
    unsigned char *disk = util_read_bytes(path, &disk_len);
    PyJson *saved = move_catalog_load_overrides(dir, 0x00);
    PyJson *over = pyjson_copy(saved);
    PyJson *mv = pyjson_obj_get(over, "moves");
    if (!mv) {
        pyjson_obj_set(over, "moves", pyjson_new_object());
        mv = pyjson_obj_get(over, "moves");
    }
    PyJson *hd = pyjson_obj_get(mv, "sp_hadou");
    if (!hd) {
        pyjson_obj_set(mv, "sp_hadou", pyjson_new_object());
        hd = pyjson_obj_get(mv, "sp_hadou");
    }
    pyjson_obj_set(hd, "name", pyjson_new_cstr("Zzz Renamed Hadou"));
    PyJson *passed = pyjson_copy(over);
    CharSourceData cd;
    load_cd(0x00, &cd);
    char *plain = render(0x00, &cd, NULL, NULL);
    CHECK(!strstr(plain, "Zzz Renamed Hadou"));
    char *t = render(0x00, &cd, NULL, over);
    CHECK(strstr(t, "Zzz Renamed Hadou") != NULL);
    free(t);
    McCatalog *cat = catalog_for(0x00, over);
    const McMove *hm = move_catalog_catalog_move_by_key(cat, "sp_hadou");
    CHECK(hm && !strcmp(hm->name, "Zzz Renamed Hadou"));
    t = render(0x00, &cd, cat, over);
    CHECK(strstr(t, "Zzz Renamed Hadou") != NULL);
    free(t);
    EdMoves moves;
    moves_for(0x00, &cd, cat, NULL, over, &moves);
    bool named = false;
    for (size_t i = 0; i < moves.n; i++) named |= strstr(moves.v[i].label, "Zzz Renamed Hadou") != NULL;
    CHECK(named);
    char *tmp = fresh_dir("rename");
    EdMlBackup backup;
    char *err = NULL;
    CHECK(editor_data_write_temp_ml(test_root(), 0x00, &cd, NULL, NULL, tmp, over, &backup, &err));
    report(err);
    free(err);
    char *written = util_path_join(tmp, "char_00.ml");
    char *wtext = util_read_text(written);
    CHECK(wtext && strstr(wtext, "Zzz Renamed Hadou") != NULL);
    free(wtext);
    free(written);
    CHECK(editor_data_restore_ml(&backup, &err));
    report(err);
    free(err);
    err = NULL;
    editor_data_backup_free(&backup);
    CHECK(pyjson_equal(over, passed));
    size_t now_len = 0;
    unsigned char *now = util_read_bytes(path, &now_len);
    CHECK(disk && now && now_len == disk_len && !memcmp(now, disk, disk_len));
    PyJson *reloaded = move_catalog_load_overrides(dir, 0x00);
    CHECK(pyjson_equal(reloaded, saved));
    char *later = render(0x00, &cd, NULL, NULL); /* a later call without it reads the file again */
    CHECK_STR_EQ(later, plain);
    free(later);
    pyjson_free(reloaded);
    free(now);
    free(tmp);
    editor_data_moves_free(&moves);
    move_catalog_catalog_free(cat);
    free(plain);
    c_data_free(&cd);
    pyjson_free(passed);
    pyjson_free(over);
    pyjson_free(saved);
    free(disk);
    free(path);
    free(dir);
}

static void test_write_and_restore_a_page_that_exists(void)
{
    Loaded *l = load(0x00);
    char *dist = fresh_dir("exists");
    char *page = util_path_join(dist, "char_00.ml");
    static const char old[] = "MVC2ML 1\r\nold page\r\n";
    write_file(dist, "char_00.ml", old);
    EdMlBackup backup;
    char *err = NULL;
    CHECK(editor_data_write_temp_ml(test_root(), 0x00, &l->cd, l->cat, NULL, dist, NULL, &backup, &err));
    report(err);
    free(err);
    CHECK_STR_EQ(backup.path, page);
    size_t len = 0;
    unsigned char *bytes = util_read_bytes(page, &len);
    char *want = render(0x00, &l->cd, l->cat, NULL);
    CHECK(bytes && len == strlen(want) && !memcmp(bytes, want, len));
    CHECK(!(backup.len == len && !memcmp(backup.data, bytes, len)));
    free(bytes);
    free(want);
    CHECK(editor_data_restore_ml(&backup, &err));
    report(err);
    free(err);
    err = NULL;
    bytes = util_read_bytes(page, &len);
    CHECK(bytes && len == strlen(old) && !memcmp(bytes, old, len));
    free(bytes);
    editor_data_backup_free(&backup);
    free(page);
    free(dist);
}

static void test_write_and_restore_a_page_that_is_missing(void)
{
    Loaded *l = load(0x00);
    char *tmp = fresh_dir("missing");
    char *dist = util_path_join(tmp, "movelists"); /* the folder is created too */
    EdMlBackup backup;
    char *err = NULL;
    CHECK(editor_data_write_temp_ml(test_root(), 0x00, &l->cd, l->cat, NULL, dist, NULL, &backup, &err));
    report(err);
    free(err);
    CHECK(!backup.has_data);
    char *page = util_path_join(dist, "char_00.ml");
    CHECK(util_file_exists(page));
    CHECK(editor_data_restore_ml(&backup, &err));
    report(err);
    free(err);
    err = NULL;
    CHECK(!util_file_exists(page));
    editor_data_backup_free(&backup);
    free(page);
    free(dist);
    free(tmp);
}

static void test_default_folder_is_the_installed_game(void)
{
    char *got = editor_data_dist_movelist_dir(test_root());
    char *joined = util_path_join(test_root(), "ports/build-dist/movelists");
    char full[4096];
    DWORD n = GetFullPathNameA(joined, sizeof full, full, NULL);
    CHECK(n && n < sizeof full);
    for (char *p = full; *p; p++)
        if (*p == '/') *p = '\\';
    CHECK_STR_EQ(got, full);
    free(joined);
    free(got);
}

/* ==== the cases that run over the characters, in one pass ====
 * LiveRowTests.test_live_row_matches_page_row_for_all_playable, BinaryPageTests.test_live_row_matches_the_binary_page_for_every_row,
 * TempMlTests.test_unchanged_data_equals_disk_for_all_playable and TempMlTests.test_overrides_none_is_the_file_for_all_playable,
 * run in this process over three characters by default (the user's ruling of 2026-11-26): Ryu (00), Strider (05: the
 * follow-ups, rows of a child state) and Sakura (22: two forms, the dark form's rows with their form index, and a move the
 * overrides skip); all three have assists with THC links, and the other cases load them anyway. Each character's moves, live
 * rows and binary page are built once and every case checks them; the page is rendered once against the file on disk, and
 * the overrides-None and the file's-copy variants run on the first character only. EDITOR_DATA_TEST_CHARS=lo-hi (hex) runs
 * the pass alone over that range instead: gen_build_page keeps about 4 MB per call (in gen_build), so a range of more than
 * about a quarter of the characters does not fit in the 32-bit process. */
typedef struct {
    size_t total, bad;
} Tally;

static void character_pass(const int *ids, size_t n)
{
    Tally page = {0}, binary = {0};
    char *dir = odir();
    for (size_t k = 0; k < n; k++) {
        int cid = ids[k];
        Loaded own = {0}, *l = load_once(cid, &own);
        FdPlDatCharData pl;
        editor_data_pl_data_from_char(&l->cd, &pl);
        GenCharPage bpage;
        bool have_binary = build_binary_page(cid, l->cat, &bpage);
        for (size_t i = 0; i < l->moves.n; i++) {
            const EdMove *m = &l->moves.v[i];
            if (!m->row) continue;
            page.total++;
            binary.total++;
            GenRow row;
            if (!live(&pl, m, &row)) {
                page.bad++;
                binary.bad++;
                continue;
            }
            /* for unchanged data a live row equals the page row: values, properties and the no-hitbox flag */
            if (!same_signature(&row, m->row) && page.bad++ < 10) printf("  page row %02x %s\n", cid, m->move_id);
            /* and the row of the page gen_movelists builds from PLXX_DAT.BIN */
            const GenRow *b = NULL;
            for (size_t j = 0; have_binary && j < bpage.rows.n; j++)
                if (!strcmp(bpage.rows.v[j].move_id, m->move_id)) b = &bpage.rows.v[j]; /* {r.move_id: r}: the last one */
            CHECK(b != NULL);
            if (b && !same_signature(&row, b) && binary.bad++ < 10) printf("  binary page %02x %s\n", cid, m->move_id);
            gen_row_free(&row);
        }
        if (have_binary) gen_page_free(&bpage);
        frame_data_free(&pl);
        /* the page of unchanged data is byte for byte the generated one (measured values included) */
        char *path = page_path(cid);
        char *want = util_read_text(path);
        char *given = render(cid, &l->cd, l->cat, NULL);
        bool ok_given = want && !strcmp(given, want);
        if (!ok_given) printf("  %02x differs from %s (catalog given)\n", cid, path);
        CHECK(ok_given);
        if (k == 0) {
            /* overrides=None reads move_overrides/char_XX.json, and an explicit copy of the file gives the same page from the
             * catalog up */
            char *none = render(cid, &l->cd, NULL, NULL);
            PyJson *over = move_catalog_load_overrides(dir, cid);
            char *copy = render(cid, &l->cd, NULL, over);
            bool ok_none = want && !strcmp(none, want), ok_copy = want && !strcmp(copy, want);
            if (!ok_none || !ok_copy) printf("  %02x differs from %s: overrides None %d, the file's copy %d\n", cid, path, ok_none, ok_copy);
            CHECK(ok_none);
            CHECK(ok_copy);
            pyjson_free(over);
            free(none);
            free(copy);
        }
        free(given);
        free(want);
        free(path);
        release(&own);
    }
    free(dir);
    CHECK(page.total > 0);
    CHECK_INT_EQ(page.bad, 0);
    CHECK_INT_EQ(binary.bad, 0);
}

static const int pass_chars[] = {0x00, 0x05, SAKURA};

static void character_range(int lo, int hi)
{
    int ids[GEN_ALL_CHARS];
    size_t n = 0;
    for (int cid = lo; cid <= hi && cid < GEN_ALL_CHARS; cid++)
        if (playable(cid)) ids[n++] = cid;
    character_pass(ids, n);
}

/* ==== MeasureAndSyncTests: stub batch files stand in for the C programs ==== */

/* the stub records its arguments next to itself: the test of what measure_and_sync passes the first gen run reads them */
static const char gen_stub[] = "@echo off\r\necho stub gen\r\n> \"%~dp0gen_args.txt\" echo %*\r\n";

static char *measure_stub(const char *extra, int code)
{
    /* %2 is the --chars value and %4 the --repo-root value: measure_and_sync passes them in that order */
    return fmt("@echo off\r\n"
               "echo batch 0: %%2 ...\r\n"
               "mkdir \"%%~4\\ports\\port\\dist\\movelists\" 2>nul\r\n"
               "> \"%%~4\\ports\\port\\dist\\movelists\\char_%%2.ml\" (echo MVC2ML 1& echo fresh %%2)\r\n"
               "> \"%%~4\\tools\\movelist_measured\\char_00.txt\" echo MVC2MRES 1\r\n"
               "echo measured 3 rows for 1 characters; movelist_measured now holds 3\r\n"
               "%s\r\n"
               "exit /b %d\r\n",
               extra, code);
}

static char *fake_repo(const char *name, const char *extra, int code)
{
    char *root = fresh_dir(name);
    write_file(root, "stubs/gen_movelists.cmd", gen_stub);
    char *ms = measure_stub(extra, code);
    write_file(root, "stubs/measure_movelists.cmd", ms);
    free(ms);
    write_file(root, "tools/movelist_measured/char_00.txt", "MVC2MRES 1\n");
    return root;
}

/* Stands in for editor_data_tool_argv: the stub of name instead of tools/c/build/<name>.exe. */
static bool stub_argv(void *ctx, const char *root, const char *name, StrList *argv)
{
    (void)ctx;
    strlist_push(argv, "cmd.exe");
    strlist_push(argv, "/d");
    strlist_push(argv, "/c");
    char *stub = fmt("%s\\stubs\\%s.cmd", root, name);
    strlist_push(argv, stub);
    free(stub);
    return true;
}

typedef struct {
    const char *root;
    StrList lines;
    DWORD worker;
    bool other_thread;
    bool ok;
    char *msg;
} SyncRun;

static void on_line(void *ctx, const char *line)
{
    SyncRun *r = ctx;
    if (GetCurrentThreadId() != r->worker) r->other_thread = true;
    strlist_push(&r->lines, line);
}

static DWORD WINAPI sync_worker(LPVOID arg)
{
    SyncRun *r = arg;
    r->worker = GetCurrentThreadId();
    r->ok = editor_data_measure_and_sync(r->root, 0x00, NULL, on_line, r, 60000, &r->msg);
    return 0;
}

static size_t line_index(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return i;
    return (size_t)-1;
}

static char *dist_page(const char *root)
{
    return fmt("%s\\ports\\build-dist\\movelists\\char_00.ml", root);
}

static void test_streams_lines_copies_the_page_and_drops_the_cache(void)
{
    editor_data_set_tool_argv(stub_argv, NULL);
    char *root = fake_repo("sync_ok", "", 0);
    CHECK_INT_EQ(editor_data_load_measured(root)->items.n, 0);
    CHECK(editor_data_measured_cached(root));
    SyncRun r = {.root = root};
    HANDLE t = CreateThread(NULL, 0, sync_worker, &r, 0, NULL); /* a worker thread, as the editor calls it */
    CHECK(t != NULL);
    CHECK(WaitForSingleObject(t, 60000) == WAIT_OBJECT_0);
    CloseHandle(t);
    if (!r.ok) printf("  %s\n", r.msg ? r.msg : "(no message)");
    CHECK(r.ok);
    size_t gen = line_index(&r.lines, "stub gen"), batch = line_index(&r.lines, "batch 0: 00 ...");
    CHECK(gen != (size_t)-1);
    CHECK(batch != (size_t)-1);
    CHECK(gen < batch);
    CHECK(!r.other_thread);
    CHECK(r.msg && strstr(r.msg, "measured 3 rows") != NULL);
    char *page = dist_page(root);
    char *text = util_read_text(page);
    CHECK_STR_EQ(text, "MVC2ML 1\nfresh 00\n");
    free(text);
    free(page);
    CHECK(!editor_data_measured_cached(root));
    /* the gen run before the measure rebuilds only what changed, plus the character being measured */
    char *full = editor_data_full_path(root);
    char *gen_args_path = fmt("%s\\stubs\\gen_args.txt", full);
    char *gen_args = util_read_text(gen_args_path);
    char *gen_args_text = gen_args ? util_py_strip(gen_args) : NULL;
    char *want_args = fmt("--repo-root %s --out-root %s --changed --chars 00", full, full);
    CHECK_STR_EQ(gen_args_text ? gen_args_text : "(missing)", want_args);
    free(want_args);
    free(gen_args_text);
    free(gen_args);
    free(gen_args_path);
    free(full);
    strlist_free(&r.lines);
    free(r.msg);
    free(root);
    editor_data_set_tool_argv(NULL, NULL);
}

static void test_problem_lines_make_it_not_ok_but_the_page_is_still_copied(void)
{
    editor_data_set_tool_argv(stub_argv, NULL);
    char *root = fake_repo("sync_problem", "echo PROBLEM character 00: no results", 1);
    char *msg = NULL;
    CHECK(!editor_data_measure_and_sync(root, 0x00, NULL, NULL, NULL, 60000, &msg));
    CHECK(msg && strstr(msg, "character 00: no results") != NULL);
    char *page = dist_page(root);
    CHECK(util_file_exists(page));
    free(page);
    free(msg);
    free(root);
    editor_data_set_tool_argv(NULL, NULL);
}

static void test_a_failed_script_copies_nothing(void)
{
    editor_data_set_tool_argv(stub_argv, NULL);
    char *root = fake_repo("sync_failed", "echo FAIL no exe", 2);
    char *msg = NULL;
    CHECK(!editor_data_measure_and_sync(root, 0x00, NULL, NULL, NULL, 60000, &msg));
    CHECK(msg && strstr(msg, "exit code 2") != NULL);
    CHECK(msg && strstr(msg, "FAIL no exe") != NULL);
    char *dist = fmt("%s\\ports\\build-dist", root);
    CHECK(!util_file_exists(dist));
    free(dist);
    free(msg);
    free(root);
    editor_data_set_tool_argv(NULL, NULL);
}

static void test_a_missing_program_is_reported(void)
{
    editor_data_set_tool_argv(NULL, NULL); /* the real lookup, on a folder with no tools/c/build */
    char *root = fresh_dir("sync_missing");
    char *msg = NULL;
    CHECK(!editor_data_measure_and_sync(root, 0x00, NULL, NULL, NULL, 60000, &msg));
    CHECK(msg && strstr(msg, "gen_movelists.exe is missing") != NULL);
    CHECK(msg && strstr(msg, "cmake --build tools/c/build") != NULL);
    free(msg);
    free(root);
}

/* The measurer gets --chars XX without moves and --moves XX:id,XX:id with them; the gen run before it is the same, and
 * the page is copied either way. The stub records its arguments and writes the page under its own folder's parent. */
static void test_the_moves_asked_reach_the_measurer(void)
{
    editor_data_set_tool_argv(stub_argv, NULL);
    char *root = fresh_dir("sync_moves");
    write_file(root, "stubs/gen_movelists.cmd", gen_stub);
    write_file(root, "stubs/measure_movelists.cmd",
               "@echo off\r\n"
               "> \"%~dp0measure_args.txt\" echo %*\r\n"
               "mkdir \"%~dp0..\\ports\\port\\dist\\movelists\" 2>nul\r\n"
               "> \"%~dp0..\\ports\\port\\dist\\movelists\\char_00.ml\" echo MVC2ML 1\r\n"
               "echo measured 2 rows for 1 characters\r\n");
    char *full = editor_data_full_path(root);
    char *args_path = fmt("%s\\stubs\\measure_args.txt", full), *gen_path = fmt("%s\\stubs\\gen_args.txt", full);
    char *want_gen = fmt("--repo-root %s --out-root %s --changed --chars 00", full, full);
    StrList moves = {0};
    strlist_push(&moves, "norm_5lp");
    strlist_push(&moves, "sp_hadou:LP");
    for (int pass = 0; pass < 2; pass++) {
        DeleteFileA(args_path);
        char *msg = NULL;
        bool ok = editor_data_measure_and_sync(root, 0x00, pass ? NULL : &moves, NULL, NULL, 60000, &msg);
        if (!ok) printf("  %s\n", msg ? msg : "(no message)");
        CHECK(ok);
        CHECK(msg && util_startswith(msg, "measured 2 rows"));
        free(msg);
        char *got = util_read_text(args_path), *got_text = got ? util_py_strip(got) : NULL;
        char *want = pass ? fmt("--chars 00 --repo-root %s", full)
                          : fmt("--moves 00:norm_5lp,00:sp_hadou:LP --repo-root %s", full);
        CHECK_STR_EQ(got_text ? got_text : "(missing)", want);
        free(want);
        free(got_text);
        free(got);
        got = util_read_text(gen_path);
        got_text = got ? util_py_strip(got) : NULL;
        CHECK_STR_EQ(got_text ? got_text : "(missing)", want_gen);
        free(got_text);
        free(got);
        char *page = dist_page(root);
        CHECK(util_file_exists(page));
        DeleteFileA(page);
        free(page);
    }
    strlist_free(&moves);
    free(want_gen);
    free(gen_path);
    free(args_path);
    free(full);
    free(root);
    editor_data_set_tool_argv(NULL, NULL);
}

/* The deadline of the two tests below must fall after the stub has printed "ready", and how long cmd.exe takes to start, start
 * a background ping and print depends on the load (four runner children and other builds). So the deadline is measured, not
 * assumed: a stub like theirs (a short background ping, then "ready") is timed twice up to the moment "ready" arrives (the
 * call has no deadline but a cap of a minute), and the deadline is the given base plus five times the larger time. */
static void warm_on_line(void *ctx, const char *line)
{
    if (!strcmp(line, "ready")) *(ULONGLONG *)ctx = GetTickCount64();
}

static unsigned long warm_ready_ms(const char *name)
{
    char *dir = fresh_dir(name);
    write_file(dir, "warm.cmd", "@echo off\r\nstart \"\" /b ping -n 2 127.0.0.1 >nul 2>&1\r\necho ready\r\n");
    char *stub = fmt("%s\\warm.cmd", dir);
    StrList cmd = {0}, lines = {0};
    strlist_push(&cmd, "cmd.exe");
    strlist_push(&cmd, "/d");
    strlist_push(&cmd, "/c");
    strlist_push(&cmd, stub);
    int code = 0;
    char *err = NULL;
    ULONGLONG ready_at = 0, t0 = GetTickCount64();
    bool ok = editor_data_run_streaming(&cmd, dir, warm_on_line, &ready_at, 60000, &code, &lines, &err);
    CHECK(ok);
    CHECK(ready_at != 0);
    free(err);
    strlist_free(&cmd);
    strlist_free(&lines);
    free(stub);
    free(dir);
    return ready_at ? (unsigned long)(ready_at - t0) : 60000UL;
}

static unsigned long load_scaled_deadline(const char *name, unsigned long base_ms)
{
    unsigned long a = warm_ready_ms(name), b = warm_ready_ms(name);
    unsigned long d = base_ms + 5UL * (a > b ? a : b);
    return d > 20000UL ? 20000UL : d; /* below the stubs' 30 s pings, so a stopped tree still shows as stopped */
}

/* Ohm's finding: at the timeout the child is ended with every process it started. The stub starts a ping of 30 s that writes
 * to the pipe and outlives the stub's own end, then waits 30 s itself; with a deadline of 2 s the call returns -1 in a few
 * seconds, which it can only do once nothing holds the pipe, and the ping is gone. */
typedef struct {
    HANDLE pings[8];
    size_t n;
} Grandchildren;

static void capture_pings(Grandchildren *g, DWORD owner)
{
    if (g->n) return;
    /* Only descendants of this specific fake process owner. */
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    DWORD cmds[8];
    size_t ncmd = 0;
    PROCESSENTRY32 pe = {.dwSize = sizeof pe};
    for (BOOL more = Process32First(snap, &pe); more; more = Process32Next(snap, &pe))
        if (pe.th32ParentProcessID == owner && !_stricmp(pe.szExeFile, "cmd.exe") && ncmd < 8) cmds[ncmd++] = pe.th32ProcessID;
    pe.dwSize = sizeof pe;
    for (BOOL more = Process32First(snap, &pe); more; more = Process32Next(snap, &pe)) {
        if (_stricmp(pe.szExeFile, "PING.EXE")) continue;
        for (size_t i = 0; i < ncmd && g->n < 8; i++) {
            if (pe.th32ParentProcessID != cmds[i]) continue;
            HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
            if (h) g->pings[g->n++] = h;
        }
    }
    CloseHandle(snap);
}

static void on_timeout_line(void *ctx, const char *line)
{
    if (!strcmp(line, "ready")) capture_pings(ctx, GetCurrentProcessId());
}

static void abort_on_line(void *ctx, const char *line)
{
    on_timeout_line(ctx, line);
    if (!strcmp(line, "ready")) util_die("injected progress callback failure");
}

static void test_streaming_tree_cleanup(bool abort_callback)
{
    char *dir = fresh_dir(abort_callback ? "callback_failure" : "timeout");
    write_file(dir, "stub.cmd",
               "@echo off\r\n"
               "start \"\" /b ping -n 30 127.0.0.1\r\n"
               "echo ready\r\n"
               "ping -n 30 127.0.0.1 >nul\r\n");
    char *stub = fmt("%s\\stub.cmd", dir);
    StrList cmd = {0}, lines = {0};
    strlist_push(&cmd, "cmd.exe");
    strlist_push(&cmd, "/d");
    strlist_push(&cmd, "/c");
    strlist_push(&cmd, stub);
    Grandchildren g = {0};
    int code = 0;
    char *err = NULL;
    unsigned long deadline = abort_callback ? 30000 : load_scaled_deadline("timeout_warm", 2000);
    ULONGLONG t0 = GetTickCount64();
    void (*old_hook)(const char *) = util_die_hook;
    bool ok = editor_data_run_streaming(&cmd, dir, abort_callback ? abort_on_line : on_timeout_line, &g,
                                        deadline, &code, &lines, &err);
    CHECK(ok == !abort_callback);
    CHECK(util_die_hook == old_hook);
    if (abort_callback) CHECK(err && strstr(err, "injected progress callback failure"));
    else report(err);
    ULONGLONG took = GetTickCount64() - t0;
    free(err);
    CHECK_INT_EQ(code, -1);
    /* The 30 s pings outlive the call: a return before they end shows the whole tree was stopped. The bound does not follow
     * the 30 s deadline of the abort variant, or a failure path that left the tree running would still pass. */
    ULONGLONG bound = abort_callback ? 10000 : deadline + 8000;
    if (took >= bound) printf("  the call took %llu ms\n", (unsigned long long)took);
    CHECK(took < bound);
    CHECK(line_index(&lines, "ready") != (size_t)-1);
    CHECK(g.n >= 1); /* the started ping was found while it ran */
    for (size_t i = 0; i < g.n; i++) {
        bool gone = WaitForSingleObject(g.pings[i], 3000) == WAIT_OBJECT_0;
        CHECK(gone);
        if (!gone) TerminateProcess(g.pings[i], 1);
        CloseHandle(g.pings[i]);
    }
    strlist_free(&cmd);
    strlist_free(&lines);
    free(stub);
    free(dir);
}

/* The parent exits and the descendant redirects both outputs. EOF is not
 * evidence that the whole job has finished. */
static void test_streaming_waits_for_quiet_descendant(void)
{
    unsigned long deadline = load_scaled_deadline("quiet_warm", 1500);
    char *dir = fresh_dir("quiet_descendant");
    write_file(dir, "stub.cmd",
               "@echo off\r\n"
               "start \"\" /b ping -n 30 127.0.0.1 >nul 2>&1\r\n"
               "echo ready\r\n"
               "exit /b 0\r\n");
    char *stub = fmt("%s\\stub.cmd", dir);
    StrList cmd = {0}, lines = {0};
    strlist_push(&cmd, "cmd.exe");
    strlist_push(&cmd, "/d");
    strlist_push(&cmd, "/c");
    strlist_push(&cmd, stub);
    int code = 0;
    char *err = NULL;
    ULONGLONG t0 = GetTickCount64();
    CHECK(editor_data_run_streaming(&cmd, dir, NULL, NULL, deadline, &code, &lines, &err));
    CHECK_INT_EQ(code, -1);
    CHECK(GetTickCount64() - t0 < deadline + 8000); /* the 30 s ping outlives the deadline */
    CHECK(line_index(&lines, "ready") != (size_t)-1);
    free(err);
    strlist_free(&cmd);
    strlist_free(&lines);
    free(stub);
    free(dir);
}

/* A second invocation is a disposable stand-in for the editor process. It
 * runs only the known scratch script, never a real tool or game. */
static void stream_owner_helper(void)
{
    char *dir = fmt("%s/editor_data/owner_crash", test_tmp());
    char *stub = fmt("%s\\stub.cmd", dir);
    StrList cmd = {0}, lines = {0};
    strlist_push(&cmd, "cmd.exe");
    strlist_push(&cmd, "/d");
    strlist_push(&cmd, "/c");
    strlist_push(&cmd, stub);
    char *err = NULL;
    int code = 0;
    (void)editor_data_run_streaming(&cmd, dir, NULL, NULL, 30000, &code, &lines, &err);
    free(err); free(stub); free(dir);
    strlist_free(&cmd); strlist_free(&lines);
    exit(3); /* The parent test must terminate us first. */
}

static void test_streaming_owner_crash(void)
{
    char *dir = fresh_dir("owner_crash");
    write_file(dir, "stub.cmd",
               "@echo off\r\n"
               "start \"\" /b ping -n 30 127.0.0.1 >nul 2>&1\r\n"
               "echo ready>ready.txt\r\n"
               "ping -n 30 127.0.0.1 >nul\r\n");
    char exe[MAX_PATH * 4];
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
    CHECK(n && n < sizeof exe);
    if (!n || n >= sizeof exe) { free(dir); return; }
    const char *const args[] = {exe, "editor_data", "--stream-owner-helper"};
    ProcSpawnOptions opt = {.cwd = dir, .show_window = SW_HIDE, .std_nul = true, .kill_tree_on_close = true};
    ProcChild owner;
    char *err = NULL;
    bool started = proc_spawn(args, 3, &opt, &owner, &err, NULL);
    CHECK(started);
    report(err);
    free(err);
    if (started) {
        char *ready = util_path_join(dir, "ready.txt");
        Grandchildren g = {0};
        ULONGLONG start = GetTickCount64();
        while (GetTickCount64() - start < 5000 && !g.n &&
               WaitForSingleObject(owner.process, 0) == WAIT_TIMEOUT) {
            if (util_file_exists(ready)) capture_pings(&g, owner.pid);
            if (!g.n) Sleep(10);
        }
        CHECK(g.n > 0);
        CHECK(WaitForSingleObject(owner.process, 0) == WAIT_TIMEOUT);
        /* Terminate the fake owner alone. Do NOT terminate or close the outer
         * job until after checking its grandchildren have died independently. */
        CHECK(TerminateProcess(owner.process, 1));
        CHECK(WaitForSingleObject(owner.process, 3000) == WAIT_OBJECT_0);
        for (size_t i = 0; i < g.n; i++) {
            CHECK(WaitForSingleObject(g.pings[i], 3000) == WAIT_OBJECT_0);
            CloseHandle(g.pings[i]);
        }
        proc_kill(&owner); /* fallback cleanup even if containment failed */
        CHECK(proc_wait(&owner, 3000));
        proc_close(&owner);
        free(ready);
    }
    free(dir);
}

/* ==== MeasuredTests ==== */

static void test_measured_cache_is_reused(void)
{
    CHECK(editor_data_load_measured(test_root()) == editor_data_load_measured(test_root()));
    CHECK(ref() == ref());
}

static void test_measured_covers_the_pages_rows(void)
{
    /* Most rows of a character the pipeline measured join to a result */
    const EdMeasuredTable *table = editor_data_load_measured(test_root());
    const EdMoves *moves = &load(0x00)->moves;
    size_t rows = 0, joined = 0;
    for (size_t i = 0; i < moves->n; i++) {
        const EdMove *m = &moves->v[i];
        if (!m->row || !strcmp(m->row->setup, "skip")) continue;
        rows++;
        if (editor_data_measured_get(table, 0x00, m->move_id)) joined++;
    }
    CHECK(joined * 10 > rows * 8);
}

static void test_cached_pointers_survive_other_roots(void)
{
    /* Ohm's finding: a pointer ref_damage or bounce_rules returned stays valid after calls for other roots make the caches
     * grow (five more roots: the vectors reallocate) */
    const FdI64Map *r0 = ref();
    const BounceVec *b0 = rules();
    FdI64Map want;
    frame_data_map_copy(&want, r0);
    size_t nrules = b0->n;
    char *comment = util_xstrdup(nrules ? b0->v[0].comment : "");
    CHECK(want.n > 0);
    CHECK(nrules > 0);
    char *pl00 = fmt("%s/ports/build-dist/disc/PL00_DAT.BIN", test_root());
    size_t len = 0;
    unsigned char *bin = util_read_bytes(pl00, &len);
    CHECK(bin != NULL);
    for (int k = 0; bin && k < 5; k++) {
        char name[32];
        snprintf(name, sizeof name, "roots/%d", k);
        char *root = fresh_dir(name);
        char *disc = fmt("%s/ports/build-dist/disc", root);
        util_mkdirs(disc);
        char *path = fmt("%s/PL00_DAT.BIN", disc);
        CHECK(util_write_bytes(path, bin, len));
        char *err = NULL;
        const FdI64Map *rk = editor_data_ref_damage(root, &err);
        report(err);
        free(err);
        CHECK(rk != NULL && rk != r0);
        const BounceVec *bk = editor_data_bounce_rules(root); /* no src/pl_bounce.c: no rules */
        CHECK(bk != b0 && bk->n == 0);
        free(path);
        free(disc);
        free(root);
    }
    CHECK(ref() == r0);
    CHECK(rules() == b0);
    bool same = r0->n == want.n;
    for (size_t i = 0; same && i < want.n; i++) same = r0->ent[i].key == want.ent[i].key && r0->ent[i].val == want.ent[i].val;
    CHECK(same);
    CHECK_INT_EQ(b0->n, nrules);
    if (b0->n && nrules) CHECK_STR_EQ(b0->v[0].comment, comment);
    free(bin);
    free(pl00);
    free(comment);
    frame_data_map_free(&want);
}

/* ==== MeasuredPageValuesTests ==== */

typedef struct {
    const char *status, *st, *act, *act_hits, *rec, *hit, *blk, *note;
} ResKw;

/* res(**kw): the base result with the given fields replaced (a NULL field keeps the base). */
static GenMeasured res(ResKw kw)
{
#define PICK(f, d) util_xstrdup(kw.f ? kw.f : (d))
    return (GenMeasured){
        .char_id = 0, .move_id = util_xstrdup("x"), .status = PICK(status, "OK"), .st = PICK(st, "4"), .act = PICK(act, "3"),
        .act_hits = PICK(act_hits, ""), .rec = PICK(rec, "8"), .hit = PICK(hit, "+4"), .blk = PICK(blk, "+3"), .note = PICK(note, ""),
    };
#undef PICK
}

static void res_free(GenMeasured *m)
{
    GenMeasurements one = {0};
    VEC_PUSH(&one, *m);
    gen_merge_measurements_free(&one);
}

static PyJson *computed_fixture(void)
{
    PyJson *o = pyjson_new_object();
    pyjson_obj_set(o, "st", pyjson_new_cstr("5"));
    pyjson_obj_set(o, "act", pyjson_new_cstr("2"));
    pyjson_obj_set(o, "rec", pyjson_new_cstr("9"));
    pyjson_obj_set(o, "hit", pyjson_new_cstr("+1"));
    pyjson_obj_set(o, "blk", pyjson_new_cstr("-1"));
    return o;
}

static const char *field(const PyJson *o, const char *k)
{
    const PyJson *v = pyjson_obj_get(o, k);
    return v ? pyjson_get_str(v) : NULL;
}

/* measured_page_values(res(kw), computed)[key], or the whole dict as "st act rec hit blk" for key NULL. */
static char *mpv(ResKw kw, const PyJson *computed, const char *key)
{
    GenMeasured m = res(kw);
    PyJson *out = editor_data_measured_page_values(&m, computed);
    char *s = key ? util_xstrdup(field(out, key) ? field(out, key) : "(none)")
                  : fmt("%s %s %s %s %s", field(out, "st"), field(out, "act"), field(out, "rec"), field(out, "hit"), field(out, "blk"));
    pyjson_free(out);
    res_free(&m);
    return s;
}

#define CHECK_MPV(kw, computed, key, want)        \
    do {                                         \
        char *got_ = mpv(kw, computed, key);     \
        CHECK_STR_EQ(got_, want);                \
        free(got_);                              \
    } while (0)

static void test_plain_row(void)
{
    PyJson *c = computed_fixture();
    CHECK_MPV(((ResKw){0}), c, NULL, "4 3 8 +4 +3");
    pyjson_free(c);
}

static void test_gapped_multi_hit_shows_hits(void)
{
    PyJson *c = computed_fixture();
    CHECK_MPV(((ResKw){.act = "27", .act_hits = "9"}), c, "act", "27(9)");
    /* all hits on the first frame, or no hit count: plain */
    CHECK_MPV(((ResKw){.act = "3", .act_hits = "3"}), c, "act", "3");
    CHECK_MPV(((ResKw){.act = "3", .act_hits = "-"}), c, "act", "3");
    pyjson_free(c);
}

static void test_unobserved_fields_keep_the_computed_value(void)
{
    PyJson *c = computed_fixture();
    CHECK_MPV(((ResKw){.note = "keep_st,keep_act,keep_rec,chain"}), c, NULL, "5 2 9 +4 +3");
    CHECK_MPV(((ResKw){.hit = "", .blk = "-", .note = "whiffed,unblocked"}), c, NULL, "4 3 8 +1 -1");
    /* nothing computed either: a dash */
    PyJson *none = pyjson_new_object();
    CHECK_MPV(((ResKw){.hit = "", .note = "keep_st"}), none, "hit", "-");
    CHECK_MPV(((ResKw){.note = "keep_st"}), none, "st", "-");
    pyjson_free(none);
    pyjson_free(c);
}

static void test_empty_values_are_dashes_and_long_ones_are_cut(void)
{
    PyJson *c = computed_fixture();
    GenMeasured m = res((ResKw){.rec = "", .act = "123456", .act_hits = "999"});
    PyJson *out = editor_data_measured_page_values(&m, c);
    CHECK_STR_EQ(field(out, "rec"), "-");
    CHECK_STR_EQ(field(out, "act"), "123456("); /* 7 = MAX_FIELD */
    size_t longest = 0;
    for (size_t i = 0; i < pyjson_obj_len(out); i++) {
        size_t n = pyjson_get_strlen(pyjson_obj_val(out, i));
        if (n > longest) longest = n;
    }
    CHECK(longest <= GEN_MAX_FIELD);
    pyjson_free(out);
    res_free(&m);
    pyjson_free(c);
}

static PyJson *row_values(const GenRow *r)
{
    PyJson *o = pyjson_new_object();
    pyjson_obj_set(o, "st", pyjson_new_cstr(r->st));
    pyjson_obj_set(o, "act", pyjson_new_cstr(r->act));
    pyjson_obj_set(o, "rec", pyjson_new_cstr(r->rec));
    pyjson_obj_set(o, "hit", pyjson_new_cstr(r->hit));
    pyjson_obj_set(o, "blk", pyjson_new_cstr(r->blk));
    return o;
}

typedef struct {
    int64_t cid;
    const char *mid;
    GenRow *row;
    PyJson *want;
} Expect;

static void test_equals_what_merge_measured_puts_on_the_page(void)
{
    /* Every OK result of the real tools/movelist_measured/ of the pass's three characters: the row merge_measured fills holds
     * exactly the helper's values (computed before the merge) */
    GenPages pages = {0};
    GenBuildOptions opt = {test_root(), NULL, ref(), rules()};
    for (size_t k = 0; k < sizeof pass_chars / sizeof *pass_chars; k++) {
        int cid = pass_chars[k];
        GenCharPage page;
        char *err = NULL;
        bool ok = gen_build_page(&opt, cid, NULL, NULL, NULL, &page, &err);
        report(err);
        free(err);
        CHECK(ok);
        if (ok) VEC_PUSH(&pages, page);
    }
    char *mdir = util_path_join(test_root(), "tools/movelist_measured");
    GenMeasurements all = gen_merge_parse_measured(mdir);
    free(mdir);
    GenMeasurements results = {0}; /* shallow copies: the strings belong to the list read from the folder */
    for (size_t i = 0; i < all.n; i++)
        if (!strcmp(all.v[i].status, "OK")) VEC_PUSH(&results, all.v[i]);
    VEC(Expect) expected = {0};
    for (size_t i = 0; i < results.n; i++) {
        const GenMeasured *r = &results.v[i];
        GenCharPage *pg = NULL;
        for (size_t p = 0; p < pages.n; p++)
            if (pages.v[p].char_id == r->char_id) pg = &pages.v[p];
        GenRow *row = NULL;
        for (size_t j = 0; pg && j < pg->rows.n && !row; j++)
            if (!strcmp(pg->rows.v[j].move_id, r->move_id)) row = &pg->rows.v[j];
        if (!row) continue;
        PyJson *computed = pyjson_obj_len(row->computed) ? pyjson_copy(row->computed) : row_values(row);
        Expect e = {r->char_id, r->move_id, row, editor_data_measured_page_values(r, computed)};
        pyjson_free(computed);
        /* {(cid, mid): ...}: a later result of the same move replaces the earlier one in place */
        bool replaced = false;
        for (size_t k = 0; k < expected.n && !replaced; k++) {
            if (expected.v[k].cid == e.cid && !strcmp(expected.v[k].mid, e.mid)) {
                pyjson_free(expected.v[k].want);
                expected.v[k] = e;
                replaced = true;
            }
        }
        if (!replaced) VEC_PUSH(&expected, e);
    }
    CHECK(expected.n > 50);
    pyjson_free(gen_merge_measured(&pages, &results));
    size_t bad = 0;
    for (size_t k = 0; k < expected.n; k++) {
        const Expect *e = &expected.v[k];
        PyJson *got = row_values(e->row);
        bool ok = !strcmp(e->row->src, "M") && pyjson_equal(got, e->want);
        if (!ok && bad++ < 10) printf("  %02" PRIx64 " %s\n", e->cid, e->mid);
        pyjson_free(got);
        pyjson_free(e->want);
    }
    CHECK_INT_EQ(bad, 0);
    VEC_FREE(&expected);
    VEC_FREE(&results);
    gen_merge_measurements_free(&all);
    gen_pages_free(&pages);
}

/* ==== test_catalog_forms.py EditorStanceTests ==== */

static const McMove *cat_move(const McCatalog *cat, const char *key)
{
    const McMove *m = move_catalog_catalog_move_by_key(cat, key);
    if (!m) util_die("no move %s", key);
    return m;
}

static EdMove stance_em(const char *category, const char *key, int air)
{
    EdMove em = editor_data_move_new(category, "x", "", "");
    free(em.catalog_key);
    em.catalog_key = util_xstrdup(key);
    em.air = air;
    return em;
}

static void test_the_stance_without_a_row(void)
{
    const McMove *swing = cat_move(load(SPIDER)->cat, "sp_swing");
    const McMove *jhadou = cat_move(load(0x22)->cat, "sp_jhadou");
    CHECK_INT_EQ(editor_data_default_air(swing), 0);  /* 214+K: a ground command */
    CHECK_INT_EQ(editor_data_default_air(jhadou), 1); /* air 214+P only */
    McMove *x = move_catalog_move_new("x", "x");
    CHECK_INT_EQ(editor_data_default_air(x), MC_NONE); /* no command */
    move_catalog_move_free(x);
}

static void test_the_stance_of_the_row(void)
{
    const McCatalog *cat = load(SPIDER)->cat;
    const McMove *swing = cat_move(cat, "sp_swing"), *webball = cat_move(cat, "sp_webball");
    EdMove em = stance_em("Specials", "sp_swing", 1);
    CHECK_INT_EQ(editor_data_move_air(swing, &em, NULL), 1);
    editor_data_move_free(&em);
    em = stance_em("Assists", "sp_swing", MC_NONE);
    CHECK_INT_EQ(editor_data_move_air(swing, &em, NULL), MC_NONE); /* an assist the code does not settle */
    editor_data_move_free(&em);
    em = stance_em("Specials", "sp_other", 1);
    CHECK_INT_EQ(editor_data_move_air(swing, &em, NULL), 0); /* another move's row */
    editor_data_move_free(&em);
    em = stance_em("Follow-ups", "sp_swing", 1);
    CHECK_INT_EQ(editor_data_move_air(swing, &em, NULL), 0); /* a follow-up's own stance */
    editor_data_move_free(&em);
    /* hit row 57, the air Web Ball, is the air row's since the air rows (air_variant, 2026-12-14) */
    const McMove *webball_air = cat_move(cat, "sp_webball_air");
    const McHit *hit = NULL;
    CHECK(webball_air != NULL);
    for (size_t i = 0; webball_air && i < webball_air->hits.n && !hit; i++)
        if (webball_air->hits.v[i]->atck_no == 57) hit = webball_air->hits.v[i];
    CHECK(hit != NULL);
    if (hit) CHECK_INT_EQ(editor_data_move_air(webball_air, NULL, hit), 1); /* the hit row picked plays in the air */
}

static void test_the_assist_entry_takes_the_assist_rows_stance(void)
{
    GenAssistRow row = gen_assist_new("beta", "Web Swing (H)", "Expansion", "Crawler Assault");
    row.air = (GenOptionalBool){true, false};
    EdMoves out = {0};
    editor_data_assist_moves(test_root(), SPIDER, load(SPIDER)->cat, &row, 1, &out);
    CHECK(out.n >= 1);
    if (out.n) {
        CHECK_INT_EQ(out.v[0].air, 0);
        bool air_swing = false;
        for (size_t i = 0; i < out.v[0].states.n; i++) {
            const GenState *s = &out.v[0].states.v[i];
            if (s->group == 21 && s->anim >= 14 && s->anim <= 16) air_swing = true;
        }
        CHECK(!air_swing);
    }
    editor_data_moves_free(&out);
    gen_assist_free(&row);
}

/* ==== test_form_pages.py EditorMoveFormTests ==== */

static void check_form(const EdMoves *moves, const char *mid, const char *form, int64_t index)
{
    const EdMove *m = find_move(moves, mid);
    CHECK(m != NULL);
    if (!m) return;
    CHECK_STR_EQ(m->form, form);
    CHECK(m->form_index.present == (index >= 0));
    if (index >= 0) CHECK_INT_EQ(m->form_index.value, index);
}

static void test_editor_moves_carry_the_form(void)
{
    const EdMoves *moves = &load(SAKURA)->moves;
    check_form(moves, "sp_hadou:LP", "normal", 0);
    check_form(moves, "sp_hadou@dark:LP", "dark", 1);
    const EdMove *dark = find_move(moves, "sp_hadou@dark:LP");
    CHECK(dark && !strcmp(dark->catalog_key, "sp_hadou@dark"));
    check_form(moves, "sp_shunpu:LK", NULL, -1);
    check_form(moves, "norm_5lp", NULL, -1);
    for (size_t i = 0; i < moves->n; i++)
        if (!*moves->v[i].move_id) CHECK(moves->v[i].form == NULL); /* an assist: the partner starts in the normal form */
}

static const McFormInfo *form_info(const McForms *f, const char *fid)
{
    return move_catalog_forms_get(f, fid);
}

static void test_form_index_is_the_palette_selector_index(void)
{
    Loaded *l = load(SAKURA);
    const McForms *cfg = l->cat->forms;
    CHECK(cfg != NULL);
    if (!cfg) return;
    int n = 0;
    const char *const *labels = pl_dat_form_labels(SAKURA, &n);
    CHECK_INT_EQ(n, cfg->forms.n);
    for (size_t i = 0; i < cfg->forms.n && (int)i < n; i++) CHECK_STR_EQ(labels[i], cfg->forms.v[i].name);
    for (size_t i = 0; i < l->moves.n; i++) {
        const EdMove *m = &l->moves.v[i];
        if (!m->form) continue;
        CHECK(m->form_index.present && m->form_index.value < n);
        if (m->form_index.present && m->form_index.value < n) CHECK_STR_EQ(labels[m->form_index.value], form_info(cfg, m->form)->name);
    }
}

static void test_other_characters_have_no_form(void)
{
    const EdMoves *moves = &load(0x05)->moves;
    bool none = true;
    for (size_t i = 0; i < moves->n; i++)
        if (moves->v[i].form || moves->v[i].form_index.present) none = false;
    CHECK(none);
}

/* ==== test_form_palettes.py ModeMovesTests: the editor's moves of a mode-only move ==== */

static void test_mode_only_moves_select_the_mode_line(void)
{
    static const struct {
        int cid;
        const char *fid;
        const char *keys[2];
    } modes[] = {
        {0x01, "mecha", {"sp_vodka", "sp_blizzard"}}, /* sp_banish is the normal form's: not checked */
        {0x14, "giant", {"sp_enou", "sp_enou_auto"}},
        {0x22, "dark", {"sp_dshinkuu", "sp_shungoku"}},
        {0x37, "burning", {"sp_shine", NULL}},
    };
    for (size_t k = 0; k < sizeof modes / sizeof *modes; k++) {
        Loaded *l = load(modes[k].cid);
        const McForms *cfg = l->cat->forms;
        CHECK(cfg != NULL);
        if (!cfg) continue;
        int64_t order = -1;
        for (size_t f = 0; f < cfg->forms.n; f++)
            if (!strcmp(cfg->forms.v[f].id, modes[k].fid)) order = (int64_t)f;
        int n = 0;
        const char *const *labels = pl_dat_form_labels(modes[k].cid, &n);
        for (size_t j = 0; j < 2 && modes[k].keys[j]; j++) {
            for (size_t i = 0; i < l->moves.n; i++) {
                const EdMove *e = &l->moves.v[i];
                if (strcmp(e->catalog_key, modes[k].keys[j]) || !e->form || strcmp(e->form, modes[k].fid)) continue;
                CHECK(e->form_index.present && e->form_index.value == order);
                if (e->form_index.present && e->form_index.value < n)
                    CHECK_STR_EQ(labels[e->form_index.value], form_info(cfg, modes[k].fid)->name);
            }
        }
    }
}

static EdMove hyper_test_row(bool heavy)
{
    const char *key = heavy ? "HP" : "LP";
    EdMove m = editor_data_move_new("Hypers", heavy ? "Test Hyper (HP)" : "Test Hyper (LP)",
                                    "236+PP", heavy ? "sp_test:HP" : "sp_test:LP");
    free(m.catalog_key);
    m.catalog_key = util_xstrdup("sp_test");
    free(m.vkey);
    m.vkey = util_xstrdup(key);
    m.air = 0;
    m.row = util_xmalloc(sizeof *m.row);
    *m.row = gen_row_new("Hypers", m.label, m.input);
    free(m.row->move_id);
    m.row->move_id = util_xstrdup(m.move_id);
    pyjson_obj_set(m.row->recipe, "key", pyjson_new_cstr(m.catalog_key));
    pyjson_obj_set(m.row->recipe, "vkey", pyjson_new_cstr(key));
    pyjson_obj_set(m.row->recipe, "level", pyjson_new_int(heavy ? 1 : 0));
    GenState state = {.group = 22, .anim = 0};
    VEC_PUSH(&m.states, state);
    VEC_PUSH(&m.row->states, state);
    return m;
}

static void test_hyper_strength_projection(void)
{
    McCatalog *cat = move_catalog_catalog_new(0);
    McMove *mv = move_catalog_move_new("sp_test", "Test Hyper");
    free(mv->kind);
    mv->kind = util_xstrdup("Hyper");
    free(mv->command);
    mv->command = util_xstrdup("236+PP");
    McVersionSet vs = move_catalog_version_set(true, false, 1u);
    mv->versions = vs.versions;
    vs.versions = (McVersionVec){0};
    move_catalog_version_set_free(&vs);
    McState *state = move_catalog_state_new(22, 0);
    move_catalog_strset_add(&state->versions, "LP");
    move_catalog_strset_add(&state->versions, "HP");
    VEC_PUSH(&mv->states, state);
    VEC_PUSH(&cat->moves, mv);
    const McVersion *rep = editor_data_hyper_representative(mv);
    CHECK(rep && !strcmp(rep->key, "HP"));

    /* Distinct labels, inputs, stances, forms and routine branches are not aliases. */
    for (int diff = 0; diff < 7; diff++) {
        EdMoves rows = {0};
        EdMove low = hyper_test_row(false), high = hyper_test_row(true);
        if (diff == 1) { free(high.label); high.label = util_xstrdup("Test Hyper (Branch)"); }
        if (diff == 2) { free(high.input); high.input = util_xstrdup("214+PP"); }
        if (diff == 3) high.air = 1;
        if (diff == 4) high.form = util_xstrdup("other");
        if (diff == 5) pyjson_obj_set(high.row->recipe, "routine_2", pyjson_new_int(2));
        if (diff == 6) high.states.v[0].anim = 1;
        VEC_PUSH(&rows, low);
        EdMove normal = editor_data_move_new("Normals", "Stand LP", "5LP", "normal");
        VEC_PUSH(&rows, normal);
        VEC_PUSH(&rows, high);
        editor_data_group_hyper_rows(&rows, cat);
        CHECK_INT_EQ(rows.n, diff ? 3 : 2);
        CHECK(editor_data_hyper_grouped(&rows, mv) == (diff == 0));
        if (!diff && rows.n == 2) {
            CHECK_STR_EQ(rows.v[0].label, "Test Hyper");
            CHECK_STR_EQ(rows.v[0].vkey, "HP");
            CHECK_STR_EQ(rows.v[0].move_id, "sp_test:HP");
            CHECK_STR_EQ(rows.v[0].row->move_id, "sp_test:HP");
            CHECK_INT_EQ(rows.v[0].states.n, 1);
            CHECK_STR_EQ(rows.v[1].label, "Stand LP");
        }
        editor_data_moves_free(&rows);
    }
    CHECK_INT_EQ(mv->versions.n, 2);
    CHECK_INT_EQ(mv->states.n, 1);
    CHECK_INT_EQ(state->versions.n, 2);
    McState *branch = move_catalog_state_new(22, 1);
    move_catalog_strset_add(&branch->versions, "LP");
    VEC_PUSH(&mv->states, branch);
    CHECK(editor_data_hyper_representative(mv) == NULL);
    move_catalog_catalog_free(cat);
}

static void test_real_grouped_hypers(void)
{
    const struct { int cid; const char *key, *rep; } cases[] = {
        {0x05, "sp_legion", "HK"}, {0x0D, "sp_crush", "HP"}
    };
    for (size_t k = 0; k < sizeof cases / sizeof *cases; k++) {
        Loaded *l = load(cases[k].cid);
        const McMove *mv = move_catalog_catalog_move_by_key(l->cat, cases[k].key);
        CHECK(mv != NULL);
        if (!mv) continue;
        const McVersion *rep = editor_data_hyper_representative(mv);
        CHECK(rep && !strcmp(rep->key, cases[k].rep));
        CHECK(editor_data_hyper_grouped(&l->moves, mv));
        CHECK_INT_EQ(mv->versions.n, 2);
        size_t n = 0;
        for (size_t i = 0; i < l->moves.n; i++) {
            const EdMove *m = &l->moves.v[i];
            if (strcmp(m->category, "Hypers") || strcmp(m->catalog_key, mv->key)) continue;
            n++;
            CHECK(m->grouped_hyper);
            CHECK(m->states.n > 0);
            CHECK_STR_EQ(m->input, mv->command);
        }
        CHECK_INT_EQ(n, 1);
    }
}

void suite_editor_data(void)
{
    if (__argc == 3 && !strcmp(__argv[2], "--stream-owner-helper")) stream_owner_helper();
    if (!test_disc()) return;
    calc_root_set(test_root()); /* the editor program sets it, as gen_movelists does */
    const char *range = getenv("EDITOR_DATA_TEST_CHARS");
    unsigned lo = 0, hi = 0;
    if (range && sscanf(range, "%x-%x", &lo, &hi) == 2) { /* the pass alone, over a range given on request */
        character_range((int)lo, (int)hi);
        unload_all();
        editor_data_clear_caches();
        return;
    }
    test_adapter_equals_binary_timing();
    test_adapter_shares_edited_boxes();
    test_ryu_has_every_category_it_can();
    test_hyper_strength_projection();
    test_real_grouped_hypers();
    test_every_category_is_covered();
    test_strider_wall_cling_followups();
    test_a_command_no_routine_reads_has_no_move();
    test_a_skipped_move_is_unused();
    test_specials_carry_catalog_links();
    test_assists_link_to_moves_and_thc();
    test_live_row_follows_edits();
    test_binary_reader_reads_groups_27_and_28_but_not_padding();
    test_edited_row_loses_its_measurement_and_others_keep_it();
    test_overrides_argument_renames_a_move_without_touching_the_file();
    test_write_and_restore_a_page_that_exists();
    test_write_and_restore_a_page_that_is_missing();
    test_default_folder_is_the_installed_game();
    test_streams_lines_copies_the_page_and_drops_the_cache();
    test_problem_lines_make_it_not_ok_but_the_page_is_still_copied();
    test_a_failed_script_copies_nothing();
    test_a_missing_program_is_reported();
    test_the_moves_asked_reach_the_measurer();
    test_streaming_tree_cleanup(false);
    test_streaming_tree_cleanup(true);
    test_streaming_waits_for_quiet_descendant();
    test_streaming_owner_crash();
    test_measured_cache_is_reused();
    test_cached_pointers_survive_other_roots();
    test_measured_covers_the_pages_rows();
    test_plain_row();
    test_gapped_multi_hit_shows_hits();
    test_unobserved_fields_keep_the_computed_value();
    test_empty_values_are_dashes_and_long_ones_are_cut();
    test_equals_what_merge_measured_puts_on_the_page();
    character_pass(pass_chars, sizeof pass_chars / sizeof *pass_chars);
    test_the_stance_without_a_row();
    test_the_stance_of_the_row();
    test_the_assist_entry_takes_the_assist_rows_stance();
    test_editor_moves_carry_the_form();
    test_form_index_is_the_palette_selector_index();
    test_other_characters_have_no_form();
    test_mode_only_moves_select_the_mode_line();
    unload_all();
    editor_data_clear_caches();
}
