/* test_form_palettes: the ModeMovesTests of tools/move_editor/test_form_palettes.py that need no editor. Its
 * EngineFormulaTests are in test_pl_dat.c (test_engine_formulas, test_mode_palettes).
 *
 *   test_forms_block_and_mode_only_moves: whole (the move catalog's forms block and the mode-only moves).
 *   test_a_mode_only_move_selects_the_mode_line_and_renders_in_its_colour: the catalog and drawing part (a mode-only move
 *     has catalog entries, and a frame of its states draws in other colours in the mode). Its loop over the editor's moves
 *     (form_index) needs editor_data, which stays in Python (plan.md: the editor is not ported).
 *   test_the_app_previews_a_mode_only_move_in_the_mode_palette: in tools/c/editor/tests/test_app_forms.c.
 *
 * It writes <test_tmp>/form_palettes/char_XX.txt per mode character, which was compared once with
 * handoff/py/form_palettes_ref.py. The archives are ports/build-dist/disc/PLXX_DAT.BIN, as in the Python. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "move_catalog.h"
#include "pl_dat.h"
#include "test.h"
#include "util.h"

void suite_form_palettes(void);

typedef struct {
    const char *key, *form;
} ModeMove;
typedef struct {
    int id;
    const char *var;
    int64_t value;
    const char *fid;
    ModeMove moves[3];
    size_t n;
} ModeChar;

/* MODES of the Python test (the PL_ name is in test_pl_dat.c) */
static const ModeChar MODES[4] = {
    {0x01, "armor_flag", 128, "mecha", {{"sp_vodka", "mecha"}, {"sp_blizzard", "mecha"}, {"sp_banish", "normal"}}, 3},
    {0x14, "armor_flag", 128, "giant", {{"sp_enou", "giant"}, {"sp_enou_auto", "giant"}}, 2},
    {0x22, "obj_flag", 1, "dark", {{"sp_dshinkuu", "dark"}, {"sp_shungoku", "dark"}}, 2},
    {0x37, "burning_flag", 1, "burning", {{"sp_shine", "burning"}}, 1},
};

/* m.key.split("@")[0] == key */
static bool key_is(const McMove *m, const char *key)
{
    size_t n = strcspn(m->key, "@");
    return strlen(key) == n && !strncmp(m->key, key, n);
}

static bool form_is(const McMove *m, const char *form) { return m->form && !strcmp(m->form, form); }

/* acts.get(st.ref): the last action of (group, anim), as the dict keeps the last */
static const ActionEntry *action_of(const CharSourceData *cd, int64_t group, int64_t anim)
{
    const ActionEntry *found = NULL;
    for (size_t i = 0; i < cd->actions.n; i++)
        if (cd->actions.v[i].group == group && cd->actions.v[i].anim_idx == anim) found = &cd->actions.v[i];
    return found;
}

static int64_t form_order(const McForms *f, const char *fid)
{
    for (size_t i = 0; i < f->forms.n; i++)
        if (!strcmp(f->forms.v[i].id, fid)) return (int64_t)i;
    return -1;
}

static void check_char(const ModeChar *mc, StrBuf *dump)
{
    char *odir = util_path_join(test_root(), "tools/move_editor/move_overrides");
    char *err = NULL, rel[48], *path;
    McCatalog *cat = move_catalog_build_catalog(test_root(), mc->id, NULL, true, NULL, odir, &err);
    CharSourceData cd;
    PlDatArchive arc;
    char perr[256];
    size_t checked = 0;
    free(odir);
    if (!cat) util_die("build_catalog(%02x): %s", (unsigned)mc->id, err ? err : "");

    /* test_forms_block_and_mode_only_moves */
    CHECK(cat->forms != NULL);
    if (!cat->forms) {
        move_catalog_catalog_free(cat);
        return;
    }
    CHECK_STR_EQ(cat->forms->var, mc->var);
    CHECK(move_catalog_forms_get(cat->forms, mc->fid) != NULL);
    if (move_catalog_forms_get(cat->forms, mc->fid)) CHECK_INT_EQ(move_catalog_forms_get(cat->forms, mc->fid)->value, mc->value);
    CHECK_INT_EQ(cat->forms->forms.n, 2);
    sb_printf(dump, "forms %s", cat->forms->var);
    for (size_t i = 0; i < cat->forms->forms.n; i++)
        sb_printf(dump, " %s=%lld:%s", cat->forms->forms.v[i].id, (long long)cat->forms->forms.v[i].value, cat->forms->forms.v[i].name);
    sb_puts(dump, "\n");
    for (size_t k = 0; k < mc->n; k++) {
        bool in = false;
        sb_printf(dump, "move %s:", mc->moves[k].key);
        for (size_t i = 0; i < cat->moves.n; i++) {
            const McMove *m = cat->moves.v[i];
            if (!key_is(m, mc->moves[k].key)) continue;
            sb_printf(dump, " %s", m->form ? m->form : "None");
            if (form_is(m, mc->moves[k].form)) in = true;
        }
        sb_puts(dump, "\n");
        if (!in) fprintf(stderr, "  char %02x: %s has no %s entry\n", mc->id, mc->moves[k].key, mc->moves[k].form);
        CHECK(in);
    }

    /* test_a_mode_only_move_selects_the_mode_line_and_renders_in_its_colour, the catalog and drawing part */
    if (!c_data_load_character(test_root(), mc->id, &cd, &err)) util_die("load_character(%02x): %s", (unsigned)mc->id, err ? err : "");
    snprintf(rel, sizeof rel, "ports/build-dist/disc/PL%02X_DAT.BIN", (unsigned)mc->id);
    path = util_path_join(test_root(), rel);
    if (!pl_dat_open(&arc, path, perr, sizeof perr)) util_die("%s: %s", path, perr);
    free(path);
    for (size_t k = 0; k < mc->n; k++) {
        const char *form = mc->moves[k].form;
        int64_t fidx = form_order(cat->forms, form);
        size_t nmine = 0, frames = 0, changed = 0;
        if (strcmp(form, mc->fid)) continue;
        checked++;
        for (size_t i = 0; i < cat->moves.n; i++) {
            const McMove *m = cat->moves.v[i];
            if (!key_is(m, mc->moves[k].key) || !form_is(m, form)) continue;
            nmine++;
            for (size_t s = 0; s < m->states.n; s++) {
                const ActionEntry *act = action_of(&cd, m->states.v[s]->group, m->states.v[s]->anim);
                SmapVal sv;
                CGFrame **fr;
                size_t nf;
                if (!act || !smap_get(&cd.sequences, act->seq_name, &sv)) continue;
                fr = c_data_seq_frames(sv.p, &nf);
                for (size_t f = 0; f < nf; f++) {
                    PlImage a, b;
                    bool ha = pl_dat_render_sprite(&arc, fr[f]->spr, 0, false, NULL, 0, &a);
                    bool hb = pl_dat_render_sprite(&arc, fr[f]->spr, 0, false, NULL, fidx, &b);
                    frames++;
                    if (ha && hb && (a.width * a.height != b.width * b.height || memcmp(a.rgba, b.rgba, (size_t)(a.width * a.height * 4))))
                        changed++;
                    if (ha) pl_image_free(&a);
                    if (hb) pl_image_free(&b);
                }
                free(fr);
            }
        }
        sb_printf(dump, "mode %s: entries %zu frames %zu changed %zu\n", mc->moves[k].key, nmine, frames, changed);
        CHECK(nmine > 0);
        if (!changed) fprintf(stderr, "  %s: no frame changes colour in the %s form\n", mc->moves[k].key, mc->fid);
        CHECK(changed > 0);
    }
    CHECK(checked > 0);
    pl_dat_close(&arc);
    c_data_free(&cd);
    move_catalog_catalog_free(cat);
}

void suite_form_palettes(void)
{
    if (!test_disc()) return;
    char *dir = util_path_join(test_tmp(), "form_palettes");
    util_mkdirs(dir);
    for (size_t i = 0; i < 4; i++) {
        StrBuf sb;
        char fname[32], *fpath;
        sb_init(&sb);
        check_char(&MODES[i], &sb);
        snprintf(fname, sizeof fname, "char_%02x.txt", MODES[i].id);
        fpath = util_path_join(dir, fname);
        CHECK(util_write_bytes(fpath, sb.s ? sb.s : "", sb.len));
        free(fpath);
        sb_free(&sb);
    }
    free(dir);
}
