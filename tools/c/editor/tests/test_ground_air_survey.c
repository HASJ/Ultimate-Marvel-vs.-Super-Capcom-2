/* Suite ground_air_survey: writes docs/movelists/ground_air_survey/, the survey of the moves whose ground and air versions
 * share one catalog move (so one tree entry), one file per character and a README. It runs only when the environment
 * variable MVC2_GROUND_AIR_SURVEY names the folder to write (it loads the whole cast but Abyss, about a minute); without it
 * the suite does nothing. Abyss (0x18-0x1a) is out of scope (user ruling, 2026-11-24).
 *
 *   MVC2_TEST_RUN=1 MVC2_GROUND_AIR_SURVEY=docs/movelists/ground_air_survey move_editor_tests ground_air_survey
 *   (MVC2_SURVEY_CHARS=03,27 limits it to those characters)
 *
 * The version of each state is state_groups_item_stance's: the catalog's stance, else the routines that play it (see
 * state_groups.h). New C, no Python case behind it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "csrc.h"
#include "move_catalog.h"
#include "state_groups.h"
#include "test.h"
#include "util.h"

void suite_ground_air_survey(void);

static const McMove *entry_move(const App *app, const SgEntry *e)
{
    for (size_t i = 0; app->char_catalog && i < app->char_catalog->moves.n; i++) {
        const McMove *m = app->char_catalog->moves.v[i];
        char key[256];
        snprintf(key, sizeof key, "%s@%s", m->key, m->form ? m->form : "");
        if (!strcmp(key, e->key)) return m;
    }
    return NULL;
}

/* Whether another form of the move `m` (the same key before '@', Zangief's sp_lariat beside sp_lariat@mecha) has the state
 * (g, a) in the catalog. */
static bool other_form_has(const App *app, const McMove *m, int64_t g, int64_t a)
{
    size_t base = strcspn(m->key, "@");
    for (size_t i = 0; m->form && app->char_catalog && i < app->char_catalog->moves.n; i++) {
        const McMove *o = app->char_catalog->moves.v[i];
        if (o == m || !o->form || !strcmp(o->form, m->form) || strcspn(o->key, "@") != base || strncmp(o->key, m->key, base))
            continue;
        for (size_t k = 0; k < o->states.n; k++)
            if (o->states.v[k]->group == g && o->states.v[k]->anim == a) return true;
    }
    return false;
}

static bool entry_lists(const SgEntry *e, int64_t g, int64_t a)
{
    for (size_t q = 0; q < e->items.n; q++)
        if (!strcmp(e->items.v[q]->kind, "anim") && e->items.v[q]->ref[0] == g && e->items.v[q]->ref[1] == a) return true;
    return false;
}

static StrMap char_funcs(int id)
{
    char rel[64];
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)id);
    char *path = util_path_join(test_root(), rel);
    char *raw = util_read_text(path);
    free(path);
    StrMap funcs;
    smap_init(&funcs);
    if (!raw) return funcs;
    char *text = csrc_strip_comments(raw);
    free(raw);
    funcs = csrc_parse_functions(text);
    free(text);
    return funcs;
}

static void put_state(StrBuf *sb, const SgItem *it)
{
    sb_printf(sb, "`%02lld:%02lld` %s", (long long)it->ref[0], (long long)it->ref[1], it->name ? it->name : "");
}

static void put_list(StrBuf *sb, const char *head, const SgItem *const *v, size_t n)
{
    if (!n) return;
    sb_printf(sb, "- %s:", head);
    for (size_t i = 0; i < n; i++) {
        sb_puts(sb, i ? "; " : " ");
        put_state(sb, v[i]);
    }
    sb_puts(sb, "\n");
}

/* Where the tree lists the state (group, anim), other than in `self`: "Folder / Entry", comma separated; "" for nowhere. */
static char *where_listed(const SgTree *t, const SgEntry *self, int64_t g, int64_t a)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t f = 0; f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) {
            const SgEntry *e = t->folders.v[f]->entries.v[i];
            if (e == self) continue;
            for (size_t k = 0; k < e->items.n; k++)
                if (!strcmp(e->items.v[k]->kind, "anim") && e->items.v[k]->ref[0] == g && e->items.v[k]->ref[1] == a) {
                    sb_printf(&sb, "%s%s / %s", sb.len ? ", " : "", t->folders.v[f]->name, e->name);
                    break;
                }
        }
    return sb_take(&sb);
}

typedef struct {
    int id;
    const char *name;
    size_t split, missing, own_entry;
    StrList split_names, missing_names;
} CharSum;

static void survey_char(App *app, const char *dir, CharSum *sum)
{
    StrMap funcs = char_funcs(app->char_id);
    StrBuf mixed, missing, own;
    sb_init(&mixed);
    sb_init(&missing);
    sb_init(&own);
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; t && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) {
            const SgEntry *e = t->folders.v[f]->entries.v[i];
            const McMove *m = strcmp(e->kind, "move") ? NULL : entry_move(app, e);
            if (!m) continue;
            if (!strncmp(m->key, "sp_j", 4)) { /* an air version the code keeps as a move of its own */
                char base[128];
                snprintf(base, sizeof base, "sp_%s", m->key + 4);
                const McMove *g = NULL;
                for (size_t k = 0; k < app->char_catalog->moves.n && !g; k++)
                    if (!strcmp(app->char_catalog->moves.v[k]->key, base)) g = app->char_catalog->moves.v[k];
                if (g) {
                    sb_printf(&own, "- %s (`%s`) beside %s (`%s`)\n", e->name, m->key, g->name, g->key);
                    sum->own_entry++;
                }
            }
            SgArms arms = state_groups_move_arms(m, &funcs);
            VEC(const SgItem *) gr = {0}, ai = {0}, bo = {0}, un = {0};
            for (size_t k = 0; k < e->items.n; k++) {
                const SgItem *it = e->items.v[k];
                if (!state_groups_item_in_strip(e, it)) continue;
                unsigned b = state_groups_item_stance(it, m, &arms);
                if (b == SG_BRANCH_GROUND) VEC_PUSH(&gr, it);
                else if (b == SG_BRANCH_AIR) VEC_PUSH(&ai, it);
                else if (b) VEC_PUSH(&bo, it);
                else VEC_PUSH(&un, it);
            }
            if (gr.n && ai.n) {
                if (state_groups_entry_split(e)) {
                    sum->split++;
                    strlist_push(&sum->split_names, e->name);
                }
                sb_printf(&mixed, "### %s (%s, `%s`)\n\n", e->name, t->folders.v[f]->name, m->key);
                if (arms.roots.n) {
                    sb_puts(&mixed, "- Versions told apart by: the catalog's stances and the jump table");
                    for (size_t k = 0; k + 1 < arms.roots.n; k += 2)
                        sb_printf(&mixed, "%s `{ %s, %s }`", k ? "," : "", arms.roots.v[k], arms.roots.v[k + 1]);
                    sb_puts(&mixed, "\n");
                } else {
                    sb_puts(&mixed, "- Versions told apart by: the catalog's stances\n");
                }
                put_list(&mixed, "Ground only", gr.v, gr.n);
                put_list(&mixed, "Air only", ai.v, ai.n);
                put_list(&mixed, "Both (in both strips)", bo.v, bo.n);
                put_list(&mixed, "Not placed by the code (in both strips)", un.v, un.n);
                const SgItem *gb = state_groups_entry_branch(e, SG_BRANCH_GROUND), *ab = state_groups_entry_branch(e, SG_BRANCH_AIR);
                if (gb && ab) {
                    put_list(&mixed, "Ground strip now", (const SgItem *const *)gb->members, gb->n_members);
                    put_list(&mixed, "Air strip now", (const SgItem *const *)ab->members, ab->n_members);
                } else {
                    sb_puts(&mixed, "- The tree does not split this entry: its only air states are common states (groups below "
                                    "21), which a ground move can end in.\n");
                }
                sb_puts(&mixed, "\n");
            }
            /* the states the air routines set that the entry does not list */
            if (arms.air.n) {
                StrList air_only = {0};
                for (size_t k = 0; k < arms.air.n; k++) {
                    bool g = false;
                    for (size_t q = 0; q < arms.ground.n && !g; q++) g = !strcmp(arms.ground.v[q], arms.air.v[k]);
                    if (!g) strlist_push(&air_only, arms.air.v[k]);
                }
                SgRefVec set = state_groups_routine_states(&air_only, &funcs);
                /* a form whose command check cannot start the air version (Mecha Zangief's Lariats: mecha_lariat_ck
                 * refuses the air and keeps routine_2 at 0) lists none of its states, and another form of the move does:
                 * the air version is that form's, not a state this entry lacks */
                bool form_without_air = m->form != NULL;
                for (size_t k = 0; k < set.n && form_without_air; k++)
                    form_without_air = !entry_lists(e, set.v[k].group, set.v[k].anim) &&
                                       other_form_has(app, m, set.v[k].group, set.v[k].anim);
                for (size_t k = 0; k < set.n && !form_without_air; k++) {
                    if (entry_lists(e, set.v[k].group, set.v[k].anim)) continue;
                    char *where = where_listed(t, e, set.v[k].group, set.v[k].anim);
                    sb_printf(&missing, "- %s: `%02lld:%02lld` is set by its air routines but not listed by the entry; the tree "
                                        "lists it in: %s\n",
                              e->name, (long long)set.v[k].group, (long long)set.v[k].anim, where[0] ? where : "nowhere");
                    free(where);
                    sum->missing++;
                    if (!sum->missing_names.n || strcmp(sum->missing_names.v[sum->missing_names.n - 1], e->name))
                        strlist_push(&sum->missing_names, e->name);
                }
                VEC_FREE(&set);
                strlist_free(&air_only);
            }
            VEC_FREE(&gr);
            VEC_FREE(&ai);
            VEC_FREE(&bo);
            VEC_FREE(&un);
            state_groups_arms_free(&arms);
        }
    StrBuf doc;
    sb_init(&doc);
    sb_printf(&doc, "# Ground and air survey: %02X %s\n\n", (unsigned)sum->id, sum->name);
    sb_puts(&doc, "Written by `move_editor_tests ground_air_survey` (see [README.md](README.md)).\n\n");
    sb_puts(&doc, "## Entries with ground and air states\n\n");
    sb_puts(&doc, mixed.len ? mixed.s : "None: no move entry plays both a ground-only and an air-only state.\n\n");
    sb_puts(&doc, "## Air states the entry does not list\n\n");
    sb_puts(&doc, missing.len ? missing.s : "None.\n");
    sb_puts(&doc, "\n## Air versions with an entry of their own\n\n");
    sb_puts(&doc, own.len ? own.s : "None.\n");
    char file[64];
    snprintf(file, sizeof file, "char_%02x.md", (unsigned)sum->id);
    char *path = util_path_join(dir, file);
    CHECK(util_write_text(path, doc.s));
    free(path);
    sb_free(&doc);
    sb_free(&mixed);
    sb_free(&missing);
    sb_free(&own);
    csrc_funcs_free(&funcs);
}

static bool wanted(int id, const char *only)
{
    if (!only || !*only) return true;
    for (const char *p = only; *p;) {
        char *end;
        long v = strtol(p, &end, 16);
        if (end == p) return false;
        if (v == id) return true;
        p = *end == ',' ? end + 1 : end;
    }
    return false;
}

static void write_readme(const char *dir, const CharSum *sums, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb,
            "# Ground and air survey\n\n"
            "Which moves of each character have a ground and an air version in one catalog move, so in one entry of the move "
            "editor's tree. Each such entry is split into a Ground and an Air branch, each with its own strip "
            "(`state_groups_split_branches` in `tools/c/lib/state_groups_branch.c`). One file per character; Abyss "
            "(18-1a) is out of scope.\n\n"
            "How a state's version is found, from the game's code:\n\n"
            "1. the stance the catalog's stance walks gave it (`McState.stance`: the move's code tests `pl_stance` or "
            "starts `routine_2` from it), else\n"
            "2. the routines that play it: the move dispatches its two versions through a jump table of two routines "
            "`{ X, jX }` or `{ X_ground, X_air }` (also `X_gnd` or `X_stand`; `sp_illusion_jmp = { illusion, jillusion }`, "
            "Iron Man's `bomb_jmp = { bomb_ground, bomb_air }`), indexed by the `type` or `routine_2` its command check or "
            "the move sets from `pl_stance`. A routine only X reaches is ground, one only jX reaches is air, one both reach (a "
            "shared fall or landing) is both. A state no rule places goes into both strips.\n\n"
            "An entry is split when its strip has a ground-only state and an air-only state of the move's own groups (21 "
            "and up): an air-only common state alone, such as the jump fall `01:09` Rogue's Power Drain ends in when she "
            "is in the air, is no air version.\n\n"
            "\"Air states the entry does not list\" are the states the air routines set with `pl_char_set( pl_w, Char_X, n )` "
            "that the entry lacks. A form whose command check cannot start the air version lists none of those states while "
            "another form of the move does (Mecha Zangief's Lariats: `mecha_lariat_ck` refuses the air and keeps `routine_2` "
            "at 0); its air version is the other form's, so nothing is reported for it. \"Air versions with an entry of their own\" are air versions the code keeps as a move of "
            "their own (`sp_jhadou` beside `sp_hadou`): those entries were never mixed and stay as they are.\n\n"
            "Rewrite it with `MVC2_TEST_RUN=1 MVC2_GROUND_AIR_SURVEY=docs/movelists/ground_air_survey tools/c/build/move_editor_tests.exe "
            "ground_air_survey` from the repository root.\n\n"
            "| Character | Split entries | Missing air states | Own air entries |\n|---|---|---|---|\n");
    for (size_t i = 0; i < n; i++) {
        const CharSum *s = &sums[i];
        sb_printf(&sb, "| [%02X %s](char_%02x.md) | ", (unsigned)s->id, s->name, (unsigned)s->id);
        if (!s->split) sb_puts(&sb, "-");
        for (size_t k = 0; k < s->split_names.n; k++) sb_printf(&sb, "%s%s", k ? ", " : "", s->split_names.v[k]);
        sb_puts(&sb, " | ");
        if (!s->missing) sb_puts(&sb, "-");
        for (size_t k = 0; k < s->missing_names.n; k++) sb_printf(&sb, "%s%s", k ? ", " : "", s->missing_names.v[k]);
        sb_printf(&sb, " | %zu |\n", s->own_entry);
    }
    char *path = util_path_join(dir, "README.md");
    CHECK(util_write_text(path, sb.s));
    free(path);
    sb_free(&sb);
}

void suite_ground_air_survey(void)
{
    const char *dir = getenv("MVC2_GROUND_AIR_SURVEY");
    if (!dir || !*dir) return;
    const char *only = getenv("MVC2_SURVEY_CHARS");
    CHECK(util_mkdirs(dir));
    VEC(CharSum) sums = {0};
    for (int id = 0; id < 0x3b; id++) {
        if ((id >= 0x18 && id <= 0x1a) || !wanted(id, only)) continue;
        char rel[64];
        snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)id);
        char *p = util_path_join(test_root(), rel);
        bool have = util_file_exists(p);
        free(p);
        if (!have) continue;
        App *app = app_test_shared_get(id);
        if (!app) continue;
        const ConstChar *c = constants_char_by_id(id);
        CharSum s = {id, c ? c->name : "?", 0, 0, 0, {0}, {0}};
        survey_char(app, dir, &s);
        VEC_PUSH(&sums, s);
        app_test_shared_end();
    }
    app_test_shared_close();
    if (!only || !*only) write_readme(dir, sums.v, sums.n);
    for (size_t i = 0; i < sums.n; i++) {
        strlist_free(&sums.v[i].split_names);
        strlist_free(&sums.v[i].missing_names);
    }
    VEC_FREE(&sums);
}
