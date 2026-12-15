/* Suite whole_cast: three checks on every character of the cast but Abyss, the editor loading each character once for all
 * three (about three minutes). Abyss (0x18-0x1a) is out of scope (user ruling, 2026-11-24).
 *   - a regular sequence shows only its own frames;
 *   - every "move" entry of the tree opens one strip with all its non-effect animation states, per version;
 *   - the tree lists every strip state of a "move" entry as a row of its own, under the entry or under its branch.
 * New tests, no Python case behind them. The single-character checks of a strip are in test_app_dock.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "editor_data.h"
#include "frame_data.h"
#include "move_catalog.h"
#include "move_tree_view.h"
#include "state_groups.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_whole_cast(void);

static CharSequence *seq_named(App *app, const char *name)
{
    SmapVal v;
    return smap_get(&app->char_data->sequences, name, &v) ? v.p : NULL;
}

/* A sequence that ends with END_OF_DATA (or a CG_NEXT) is just itself: every state of the cast whose declaration has an
 * END_OF_DATA frame shows exactly that declaration's frames (with no strip: the strip of a move is tested below). */
static void test_a_regular_sequence_shows_only_its_own_frames(App *app)
{
    VEC_FREE(&app->strip_states); /* the sequence on its own, as app_current_frames reads it with no strip */
    size_t checked = 0;
    for (size_t i = 0; app->char_data && i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        CharSequence *s = a->seq_name ? seq_named(app, a->seq_name) : NULL;
        if (!s) continue;
        bool ends = false;
        for (size_t k = 0; k < s->items.n && !ends; k++)
            ends = s->items.v[k].kind != SEQ_ITEM_FRAME || (s->items.v[k].frame.end & CONST_END_OF_DATA);
        if (!ends) continue;
        app->current_seq = s; /* app_current_frames reads only the current sequence and the character */
        size_t n = 0, want = 0;
        CGFrame **frs = app_current_frames(app, &n);
        CGFrame **own = c_data_seq_frames(s, &want);
        bool same = n == want;
        for (size_t f = 0; same && f < n; f++) same = frs[f] == own[f];
        CHECK(same);
        free(frs);
        free(own);
        checked++;
    }
    CHECK(checked > 0);
    app->current_seq = NULL;
    app_jump_to_state(app, app->char_data->actions.v[0].group, app->char_data->actions.v[0].anim_idx, false);
}


/* ---- the whole cast ---- */

typedef struct {
    int64_t group, anim;
    const ActionEntry *act;
    CharSequence *seq;
} ExpState;

static const ActionEntry *wc_action(const App *app, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < app->char_data->actions.n; i++)
        if (app->char_data->actions.v[i].group == group && app->char_data->actions.v[i].anim_idx == anim)
            return &app->char_data->actions.v[i];
    return NULL;
}

/* The states the strip of `e` should hold for the current move and version, worked out here from the entry's items (on an
 * entry split into a Ground and an Air branch, the items of the branch the strip shows). */
static size_t wc_expected(App *app, const SgEntry *e, ExpState *out, size_t cap)
{
    const McMove *mv = app->current_move;
    McStatePtrs filtered = {0};
    if (mv)
        filtered = move_catalog_move_states_for(mv, app->current_version_key ? app->current_version_key : "*",
                                                editor_data_move_air(mv, app->current_editor_move, NULL), false);
    size_t n = 0;
    SgItemPtrs strip = {0};
    if (!strcmp(e->kind, "move")) strip = state_groups_strip_items(e, app->strip_branch);
    for (size_t i = 0; i < strip.n && n < cap; i++) {
        const SgItem *it = strip.v[i];
        if (mv && filtered.n) {
            bool of_move = false, in_version = false;
            for (size_t k = 0; k < mv->states.n; k++)
                if (mv->states.v[k]->group == it->ref[0] && mv->states.v[k]->anim == it->ref[1]) of_move = true;
            for (size_t k = 0; k < filtered.n; k++)
                if (filtered.v[k]->group == it->ref[0] && filtered.v[k]->anim == it->ref[1]) in_version = true;
            if (of_move && !in_version) continue;
        }
        const ActionEntry *a = wc_action(app, it->ref[0], it->ref[1]);
        CharSequence *s = a && a->seq_name ? seq_named(app, a->seq_name) : NULL;
        if (!s) continue;
        bool dup = false;
        for (size_t k = 0; k < n; k++) dup = dup || out[k].seq == s;
        if (dup) continue;
        out[n++] = (ExpState){it->ref[0], it->ref[1], a, s};
    }
    VEC_FREE(&filtered);
    VEC_FREE(&strip);
    return n;
}

/* The strip now shown holds every expected state's frames, once, in order. Frames a state's split declarations add sit
 * between its head's frames and the next state's. */
static void wc_check(App *app, const SgEntry *e, const char *what)
{
    ExpState exp[64];
    size_t ne = wc_expected(app, e, exp, 64);
    if (!ne) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    bool ok = n > 0;
    size_t at = 0;
    for (size_t i = 0; i < ne && ok; i++) {
        size_t nh = 0;
        CGFrame **head = c_data_seq_frames(exp[i].seq, &nh);
        for (size_t f = 0; f < nh && ok; f++) ok = at + f < n && frs[at + f] == head[f];
        at += nh;
        if (i + 1 < ne) { /* skip the split declarations up to where the next state's head starts */
            size_t nh2 = 0;
            CGFrame **next = c_data_seq_frames(exp[i + 1].seq, &nh2);
            while (ok && at < n && nh2 && frs[at] != next[0]) at++;
            ok = ok && at < n;
            free(next);
        }
        free(head);
    }
    for (size_t i = 0; i < n && ok; i++) /* every frame once */
        for (size_t j = i + 1; j < n && ok; j++) ok = frs[i] != frs[j];
    free(frs);
    if (ok && ne > 1) ok = app->strip_states.n == ne;
    if (ok && (app->current_action != exp[0].act || app->current_frame_idx != 0))
        fprintf(stderr, "cursor: action %lld:%lld idx %lld, want %lld:%lld at 0\n",
                app->current_action ? (long long)app->current_action->group : -1,
                app->current_action ? (long long)app->current_action->anim_idx : -1, (long long)app->current_frame_idx,
                (long long)exp[0].group, (long long)exp[0].anim);
    if (ok) ok = app->current_action == exp[0].act && app->current_frame_idx == 0;
    /* a split entry: the strip is one branch's, and no state of it is of the other branch only */
    if (ok && state_groups_entry_split(e)) {
        ok = app->strip_branch == SG_BRANCH_GROUND || app->strip_branch == SG_BRANCH_AIR;
        for (size_t i = 0; i < e->items.n && ok; i++) {
            const SgItem *it = e->items.v[i];
            if (!state_groups_item_in_strip(e, it) || (it->branch & app->strip_branch)) continue;
            for (size_t k = 0; k < app->strip_states.n && ok; k++)
                ok = app->strip_states.v[k].group != it->ref[0] || app->strip_states.v[k].anim != it->ref[1];
        }
        if (!ok) fprintf(stderr, "branch mix: char %02X %s (branch %u)\n", app->char_id, what, app->strip_branch);
    }
    if (!ok) {
        fprintf(stderr, "strip mismatch: char %02X %s (%zu states expected, %zu in the strip)\n", app->char_id, what, ne,
                app->strip_states.n);
    }
    CHECK(ok);
}

/* Every move entry of the tree, each version and each Ground or Air branch of it, picked as the tree does (its rows go
 * through the tree's own pick). */
static void test_every_move_entry_shows_its_states_as_one_strip(App *app)
{
    MoveTreeView *mt = app->move_tree;
    CHECK(app->sg_tree != NULL && mt != NULL);
    if (!app->sg_tree || !mt) return;
    StrList ents = move_tree_view_iids(mt, "entry"), items = move_tree_view_iids(mt, "item");
    size_t picked = 0;
    for (size_t i = 0; i < ents.n; i++) {
        const SgEntry *e = NULL;
        if (!move_tree_view_row(mt, ents.v[i], &e, NULL) || !e || strcmp(e->kind, "move")) continue;
        move_tree_view_pick(mt, ents.v[i]);
        wc_check(app, e, e->name);
        picked++;
        for (size_t k = 0; k < items.n; k++) {
            const SgEntry *ie = NULL;
            const SgItem *it = NULL;
            if (!move_tree_view_row(mt, items.v[k], &ie, &it) || ie != e || !it || !it->key) continue;
            bool branch = !strcmp(it->kind, "branch");
            if (!branch && strcmp(it->kind, "ver")) continue;
            move_tree_view_pick(mt, items.v[k]);
            char what[200];
            snprintf(what, sizeof what, "%s [%s]", e->name, it->key);
            if (branch && app->strip_branch != (unsigned)it->ref[0]) {
                fprintf(stderr, "branch pick: char %02X %s shows branch %u\n", app->char_id, what, app->strip_branch);
                CHECK(false);
            }
            wc_check(app, e, what);
        }
    }
    CHECK(picked > 0);
    strlist_free(&ents);
    strlist_free(&items);
}

/* Every strip state of a move entry has its own row: under the entry's row, in the strip's order, or on a split entry under the
 * row of each branch that plays it, in that branch's order; no state row of a split entry is directly under the entry's row.
 * The last state of each strip is picked through its row: it becomes the current state, the cursor on its first frame. */
static void test_every_strip_state_has_its_row(App *app)
{
    MoveTreeView *mt = app->move_tree;
    CHECK(app->sg_tree != NULL && mt != NULL);
    if (!app->sg_tree || !mt) return;
    size_t bad = 0, rows = 0;
    for (size_t f = 0; f < app->sg_tree->folders.n; f++)
        for (size_t i = 0; i < app->sg_tree->folders.v[f]->entries.n; i++) {
            const SgEntry *e = app->sg_tree->folders.v[f]->entries.v[i];
            if (strcmp(e->kind, "move")) continue;
            const char *eid = move_tree_view_find(mt, e->key, NULL, NULL, NULL);
            if (!eid) {
                bad++;
                continue;
            }
            char *eid_copy = util_xstrdup(eid);
            bool split = state_groups_entry_split(e);
            for (unsigned b = 0; b < (split ? 2u : 1u); b++) {
                unsigned bit = !split ? 0 : b ? SG_BRANCH_AIR : SG_BRANCH_GROUND;
                SgItemPtrs strip = state_groups_strip_items(e, bit);
                const char *parent = split ? move_tree_view_find_branch(mt, e, bit) : eid_copy;
                if (!parent) {
                    bad++;
                    VEC_FREE(&strip);
                    continue;
                }
                char *pcopy = util_xstrdup(parent);
                TKC(app->tk, move_tree_view_view(mt), "children", pcopy);
                StrList kids = tkc_result_list(app->tk);
                size_t at = 0;
                for (size_t k = 0; k < kids.n; k++) {
                    const SgItem *it = NULL;
                    if (!move_tree_view_row(mt, kids.v[k], NULL, &it) || !it || !state_groups_item_in_strip(e, it)) continue;
                    if (at >= strip.n || it != strip.v[at]) bad++;
                    at++;
                    rows++;
                }
                if (at != strip.n) {
                    fprintf(stderr, "state rows: char %02X %s lists %zu of %zu strip states%s\n", app->char_id, e->name, at, strip.n,
                            split ? (b ? " (Air)" : " (Ground)") : "");
                    bad++;
                }
                strlist_free(&kids);
                free(pcopy);
                if (split) {
                    TKC(app->tk, move_tree_view_view(mt), "children", eid_copy);
                    StrList top = tkc_result_list(app->tk);
                    for (size_t k = 0; k < top.n; k++) {
                        const SgItem *it = NULL;
                        if (move_tree_view_row(mt, top.v[k], NULL, &it) && it && state_groups_item_in_strip(e, it)) bad++;
                    }
                    strlist_free(&top);
                }
                if (strip.n) {
                    const SgItem *last = strip.v[strip.n - 1];
                    const char *sid = move_tree_view_find_state(mt, e, bit, last->ref);
                    char *pick = sid ? util_xstrdup(sid) : NULL;
                    if (!pick) {
                        bad++;
                    } else {
                        move_tree_view_pick(mt, pick);
                        free(pick);
                        if (!app->current_action || app->current_action->group != last->ref[0] ||
                            app->current_action->anim_idx != last->ref[1]) {
                            fprintf(stderr, "state pick: char %02X %s / %s did not open the state\n", app->char_id, e->name, last->name);
                            bad++;
                        }
                    }
                }
                VEC_FREE(&strip);
            }
            free(eid_copy);
        }
    CHECK_INT_EQ(bad, 0);
    CHECK(rows > 0);
}

/* One character of the whole-cast loop: the regular sequences, every move entry, then the tree's state rows. */
static void test_the_whole_cast_one_character(App *app)
{
    test_a_regular_sequence_shows_only_its_own_frames(app);
    test_every_move_entry_shows_its_states_as_one_strip(app);
    test_every_strip_state_has_its_row(app);
}

static bool abyss_id(int c)
{
    return c >= 0x18 && c <= 0x1a;
}

/* Whether the character has sources the editor can load (the cast has a few ids with none). */
static bool cast_char_has_source(int id)
{
    char rel[64];
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)id);
    char *p = util_path_join(test_root(), rel);
    bool have = util_file_exists(p);
    free(p);
    return have;
}

/* The checks read the model, the strip, the cursor and the Move tree, never the canvas or the Projectiles tab: their
 * redraws wait for the end of the character (app_defer_redraws), which spares a sprite decode and a tab per pick. */
static void run_on_cast(int id, void (*test)(App *))
{
    App *app = app_test_shared_get(id);
    if (!app) return;
    app_defer_redraws(app, true);
    test(app);
    app_defer_redraws(app, false);
    app_test_shared_end();
}

/* in four parts (test.h): the characters of the cast in turn, the first to part 1, the second to part 2, and so on */
TEST_SUITE_PARTS(4)

void suite_whole_cast(void)
{
    size_t n = 0;
    for (int id = 0; id < 0x3b; id++)
        if (!abyss_id(id) && cast_char_has_source(id) && test_part_has(n++)) run_on_cast(id, test_the_whole_cast_one_character);
    app_test_shared_close();
}
