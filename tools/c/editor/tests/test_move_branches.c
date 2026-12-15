/* Suite move_branches: a move whose catalog move plays a ground and an air version is split in the tree into a Ground and
 * an Air branch, each with a strip of its own states in play order (state_groups_split_branches, app_open_tree_branch,
 * the branch rows of move_tree_view). Hulk's Gamma Charge and Dhalsim's Yoga Inferno in the air are split; a move with
 * an air_variant (Morrigan's Darkness Illusion and Shadow Blade) has its air version as a row of its own, and Ken keeps his
 * air versions as moves of their own, so none of those entries is. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "move_tree_view.h"
#include "state_groups.h"
#include "test.h"
#include "tkc.h"
#include "util.h"

void suite_move_branches(void);

#define OPEN(app, char_id)                                                                                               \
    App *app = app_test_shared_get(char_id);                                                                             \
    CHECK(app != NULL);                                                                                                  \
    if (!app) return;                                                                                                    \
    Tkc *tk = app->tk;                                                                                                   \
    (void)tk

/* The move entry named `name` exactly, NULL for none. */
static const SgEntry *entry_named(const App *app, const char *name)
{
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; t && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) {
            const SgEntry *e = t->folders.v[f]->entries.v[i];
            if (!strcmp(e->kind, "move") && e->name && !strcmp(e->name, name)) return e;
        }
    return NULL;
}

/* The move entry whose key starts with `prefix` (a catalog move's "key@form"), NULL for none. */
static const SgEntry *entry_keyed(const App *app, const char *prefix)
{
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; t && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) {
            const SgEntry *e = t->folders.v[f]->entries.v[i];
            if (!strcmp(e->kind, "move") && util_startswith(e->key, prefix)) return e;
        }
    return NULL;
}

static bool members_have(const SgItem *b, int64_t group, int64_t anim)
{
    for (size_t i = 0; b && i < b->n_members; i++)
        if (b->members[i]->ref[0] == group && b->members[i]->ref[1] == anim) return true;
    return false;
}

static bool strip_has(const App *app, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < app->strip_states.n; i++)
        if (app->strip_states.v[i].group == group && app->strip_states.v[i].anim == anim) return true;
    return false;
}

static char *selected_iid(App *app)
{
    TKC(app->tk, move_tree_view_view(app->move_tree), "selection");
    StrList sel = tkc_result_list(app->tk);
    char *out = sel.n ? util_xstrdup(sel.v[0]) : NULL;
    strlist_free(&sel);
    return out;
}

/* Hulk's Gamma Charge: one entry, two branches, from its `{ charge_ground, charge_air }` table. The Ground strip is the
 * ground start-up and move 21:00 to 21:03, the Air strip the air move, fall and landing 21:10, 21:12 and 21:13; neither
 * holds a state of the other. A pick of a branch row opens that strip, and the highlight stays on that row. */
static void test_gamma_charge_splits_into_a_ground_and_an_air_strip(void)
{
    OPEN(app, 0x0d);
    app_populate_move_tree(app);
    const SgEntry *e = entry_keyed(app, "sp_charge@");
    CHECK(e != NULL);
    if (!e) {
        app_test_shared_end();
        return;
    }
    CHECK(state_groups_entry_split(e));
    const SgItem *g = state_groups_entry_branch(e, SG_BRANCH_GROUND), *a = state_groups_entry_branch(e, SG_BRANCH_AIR);
    CHECK(g != NULL && a != NULL);
    if (!g || !a) {
        app_test_shared_end();
        return;
    }
    CHECK_STR_EQ(g->name, "Ground");
    CHECK_STR_EQ(a->name, "Air");
    CHECK(g->n_members > 0 && g->members[0]->ref[0] == 21 && g->members[0]->ref[1] == 0);
    CHECK(a->n_members > 0 && a->members[0]->ref[0] == 21 && a->members[0]->ref[1] == 10);
    CHECK(members_have(g, 21, 3) && !members_have(g, 21, 10) && !members_have(g, 21, 13));
    CHECK(members_have(a, 21, 12) && members_have(a, 21, 13) && !members_have(a, 21, 0) && !members_have(a, 21, 2));

    /* the editor: each branch opens its own strip on its first state */
    CHECK(app_open_tree_branch(app, e, SG_BRANCH_AIR, false));
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
    CHECK(app->strip_states.n > 0 && app->strip_states.v[0].group == 21 && app->strip_states.v[0].anim == 10);
    CHECK(app->current_action && app->current_action->group == 21 && app->current_action->anim_idx == 10);
    CHECK_INT_EQ(app->current_frame_idx, 0);
    CHECK(!strip_has(app, 21, 0));

    CHECK(app_open_tree_branch(app, e, SG_BRANCH_GROUND, false));
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_GROUND);
    CHECK(app->strip_states.n > 0 && app->strip_states.v[0].group == 21 && app->strip_states.v[0].anim == 0);
    CHECK(!strip_has(app, 21, 10));
    /* a state of the air version only moves the strip to the Air branch */
    CHECK(app_jump_to_state(app, 21, 10, false));
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
    CHECK(!strip_has(app, 21, 0));

    /* the tree: the entry row has a Ground and an Air row, a pick of the Air row opens its strip and stays highlighted */
    MoveTreeView *mt = app->move_tree;
    const char *gid = mt ? move_tree_view_find_branch(mt, e, SG_BRANCH_GROUND) : NULL;
    const char *aid = mt ? move_tree_view_find_branch(mt, e, SG_BRANCH_AIR) : NULL;
    CHECK(gid != NULL && aid != NULL);
    if (gid && aid) {
        const char *eid = move_tree_view_find(mt, e->key, NULL, NULL, NULL);
        CHECK(eid != NULL);
        if (eid) {
            TKC(tk, move_tree_view_view(mt), "parent", gid);
            CHECK_STR_EQ(tkc_result(tk), eid);
        }
        char *pick = util_xstrdup(gid);
        move_tree_view_pick(mt, pick);
        free(pick);
        tkc_update(tk);
        CHECK_INT_EQ(app->strip_branch, SG_BRANCH_GROUND);
        pick = util_xstrdup(move_tree_view_find_branch(app->move_tree, e, SG_BRANCH_AIR));
        move_tree_view_pick(app->move_tree, pick);
        tkc_update(tk);
        CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
        CHECK(app->current_action && app->current_action->group == 21 && app->current_action->anim_idx == 10);
        char *sel = selected_iid(app);
        CHECK(sel && !strcmp(sel, pick)); /* the picked branch row stays highlighted */
        free(sel);
        /* a sync of the highlight goes to the state under the cursor, in the Air branch */
        app_sync_tree_highlight(app);
        const int64_t air_first[2] = {21, 10};
        const char *afirst = move_tree_view_find_state(app->move_tree, e, SG_BRANCH_AIR, air_first);
        sel = selected_iid(app);
        CHECK(afirst != NULL && sel && !strcmp(sel, afirst));
        free(sel);
        free(pick);
    }
    app_test_shared_end();
}

/* The branch rows list their states: Ground 21:00 first, Air 21:10 first, each branch's members in its play order, and no
 * state row directly under the entry row. A pick of a state row under the Air branch past its first state (the fall 21:12)
 * opens the Air strip with the cursor on that state's first frame and keeps that row highlighted; a pick of a Ground state
 * row, the Ground strip; the strip cursor into another state moves the highlight to that state's row; go to a state of one
 * branch lands on its row under that branch. */
static void test_the_branch_rows_list_their_states(void)
{
    OPEN(app, 0x0d);
    app_populate_move_tree(app);
    const SgEntry *e = entry_keyed(app, "sp_charge@");
    CHECK(e != NULL);
    MoveTreeView *mt = app->move_tree;
    const SgItem *g = e ? state_groups_entry_branch(e, SG_BRANCH_GROUND) : NULL;
    const SgItem *a = e ? state_groups_entry_branch(e, SG_BRANCH_AIR) : NULL;
    const char *gid = mt && g ? move_tree_view_find_branch(mt, e, SG_BRANCH_GROUND) : NULL;
    const char *aid = mt && a ? move_tree_view_find_branch(mt, e, SG_BRANCH_AIR) : NULL;
    CHECK(gid != NULL && aid != NULL);
    if (!gid || !aid) {
        app_test_shared_end();
        return;
    }
    char *gcopy = util_xstrdup(gid), *acopy = util_xstrdup(aid);
    const SgItem *branches[2] = {g, a};
    const char *bids[2] = {gcopy, acopy};
    for (int b = 0; b < 2; b++) {
        TKC(tk, move_tree_view_view(mt), "children", bids[b]);
        StrList kids = tkc_result_list(tk);
        size_t states = 0;
        for (size_t i = 0; i < kids.n; i++) {
            const SgItem *it = NULL;
            CHECK(move_tree_view_row(mt, kids.v[i], NULL, &it) && it != NULL);
            if (!it || !state_groups_item_in_strip(e, it)) continue;
            CHECK(states < branches[b]->n_members && it == branches[b]->members[states]); /* the branch's play order */
            states++;
        }
        CHECK_INT_EQ(states, branches[b]->n_members);
        /* the states come first under the branch row: Ground 21:00, Air 21:10 */
        const SgItem *first = NULL;
        CHECK(kids.n > 0 && move_tree_view_row(mt, kids.v[0], NULL, &first) && first == branches[b]->members[0]);
        if (first) CHECK(first->ref[0] == 21 && first->ref[1] == (b ? 10 : 0));
        strlist_free(&kids);
    }
    const char *eid = move_tree_view_find(mt, e->key, NULL, NULL, NULL);
    CHECK(eid != NULL);
    if (eid) {
        TKC(tk, move_tree_view_view(mt), "children", eid);
        StrList kids = tkc_result_list(tk);
        for (size_t i = 0; i < kids.n; i++) {
            const SgItem *it = NULL;
            CHECK(move_tree_view_row(mt, kids.v[i], NULL, &it));
            CHECK(!it || !state_groups_item_in_strip(e, it));
        }
        strlist_free(&kids);
    }

    const int64_t air_state[2] = {21, 12};
    const char *as = move_tree_view_find_state(mt, e, SG_BRANCH_AIR, air_state);
    CHECK(as != NULL);
    if (as) {
        char *pick = util_xstrdup(as);
        move_tree_view_pick(mt, pick);
        tkc_update(tk);
        CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
        CHECK(app->current_action && app->current_action->group == 21 && app->current_action->anim_idx == 12);
        CHECK(strip_has(app, 21, 10) && !strip_has(app, 21, 0));
        CHECK(app->current_frame_idx > 0);
        CHECK_INT_EQ(app->current_frame_idx, app_current_state_first_frame(app));
        CHECK_INT_EQ(app->current_frame_idx, app_action_first_frame(app));
        char *sel = selected_iid(app);
        CHECK(sel && !strcmp(sel, pick));
        free(sel);
        /* the strip cursor into the strip's first state: the highlight goes to that state's row, under the Air branch */
        app_first_frame(app);
        const int64_t air_first[2] = {21, 10};
        const char *af = move_tree_view_find_state(app->move_tree, e, SG_BRANCH_AIR, air_first);
        sel = selected_iid(app);
        CHECK(af != NULL && sel && !strcmp(sel, af));
        free(sel);
        free(pick);
    }
    /* the ground move 21:03 under the Ground branch opens the Ground strip, though the Air strip was open: the version that
     * plays it (21:01 to 21:03), with no air state */
    const int64_t ground_state[2] = {21, 3};
    const char *gs = move_tree_view_find_state(app->move_tree, e, SG_BRANCH_GROUND, ground_state);
    CHECK(gs != NULL);
    if (gs) {
        char *pick = util_xstrdup(gs);
        move_tree_view_pick(app->move_tree, pick);
        tkc_update(tk);
        CHECK_INT_EQ(app->strip_branch, SG_BRANCH_GROUND);
        CHECK(app->current_action && app->current_action->group == 21 && app->current_action->anim_idx == 3);
        CHECK(strip_has(app, 21, 3) && !strip_has(app, 21, 10) && !strip_has(app, 21, 12));
        char *sel = selected_iid(app);
        CHECK(sel && !strcmp(sel, pick));
        free(sel);
        free(pick);
    }
    /* go to a state of the Air branch only lands on its row under that branch, the Air strip opening at it */
    CHECK(move_tree_view_goto(app->move_tree, e, a->members[0]));
    tkc_update(tk);
    const char *af = move_tree_view_find_state(app->move_tree, e, SG_BRANCH_AIR, a->members[0]->ref);
    char *sel = selected_iid(app);
    CHECK(af != NULL && sel && !strcmp(sel, af));
    free(sel);
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
    CHECK(app->current_action && app->current_action->anim_idx == 10);
    free(gcopy);
    free(acopy);
    app_test_shared_end();
}

/* Dhalsim's Yoga Inferno in the air (sp_jinferno) plays 22:04 in both versions: the ground one goes on to 22:02, the air one
 * to 22:05. The shared state has a row under each branch, and a jump to it keeps the strip that is open. */
static void test_a_shared_state_is_under_both_branches(void)
{
    OPEN(app, 0x25);
    app_populate_move_tree(app);
    const SgEntry *e = entry_keyed(app, "sp_jinferno");
    CHECK(e != NULL);
    const SgItem *g = e ? state_groups_entry_branch(e, SG_BRANCH_GROUND) : NULL;
    const SgItem *a = e ? state_groups_entry_branch(e, SG_BRANCH_AIR) : NULL;
    CHECK(g != NULL && a != NULL);
    if (!g || !a) {
        app_test_shared_end();
        return;
    }
    CHECK(members_have(g, 22, 4) && members_have(a, 22, 4));
    CHECK(members_have(g, 22, 2) && !members_have(a, 22, 2));
    CHECK(members_have(a, 22, 5) && !members_have(g, 22, 5));
    MoveTreeView *mt = app->move_tree;
    const int64_t shared[2] = {22, 4};
    const char *fg = mt ? move_tree_view_find_state(mt, e, SG_BRANCH_GROUND, shared) : NULL;
    const char *fa = mt ? move_tree_view_find_state(mt, e, SG_BRANCH_AIR, shared) : NULL;
    CHECK(fg != NULL && fa != NULL && (!fg || !fa || strcmp(fg, fa) != 0));
    if (fg) {
        TKC(tk, move_tree_view_view(mt), "parent", fg);
        CHECK_STR_EQ(tkc_result(tk), move_tree_view_find_branch(mt, e, SG_BRANCH_GROUND));
    }
    if (fa) {
        TKC(tk, move_tree_view_view(mt), "parent", fa);
        CHECK_STR_EQ(tkc_result(tk), move_tree_view_find_branch(mt, e, SG_BRANCH_AIR));
    }
    CHECK(app_open_tree_branch(app, e, SG_BRANCH_AIR, false));
    CHECK(app_jump_to_state(app, 22, 4, false));
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_AIR);
    CHECK(strip_has(app, 22, 5) && !strip_has(app, 22, 2));
    CHECK(app_open_tree_branch(app, e, SG_BRANCH_GROUND, false));
    CHECK(app_jump_to_state(app, 22, 4, false));
    CHECK_INT_EQ(app->strip_branch, SG_BRANCH_GROUND);
    CHECK(strip_has(app, 22, 2) && !strip_has(app, 22, 5));
    app_test_shared_end();
}

/* Morrigan's Darkness Illusion and Shadow Blade have an air_variant (char_03.json): the air version is a row of its own,
 * "<name> (air)", so neither entry is split; the ground entry lists the ground start-up (22:05, 21:05) and not the air one
 * (22:14, 21:07), the air entry the other way round, and the states both play are in both. */
static void test_an_air_variant_is_an_entry_of_its_own(void)
{
    OPEN(app, 0x03);
    app_populate_move_tree(app);
    static const struct { const char *name; int group, ground, air, shared; } moves[] = {
        {"Darkness Illusion", 22, 5, 14, 19},
        {"Shadow Blade", 21, 5, 7, 9},
    };
    for (size_t k = 0; k < sizeof moves / sizeof *moves; k++) {
        char air_name[64];
        snprintf(air_name, sizeof air_name, "%s (air)", moves[k].name);
        const SgEntry *ground = entry_named(app, moves[k].name), *air = entry_named(app, air_name);
        CHECK(ground != NULL && air != NULL && ground != air);
        if (!ground || !air) continue;
        CHECK(!state_groups_entry_split(ground));
        CHECK(!state_groups_entry_split(air));
        SgItemPtrs gs = state_groups_strip_items(ground, 0), as = state_groups_strip_items(air, 0);
        bool g_ground = false, g_air = false, g_shared = false, a_ground = false, a_air = false, a_shared = false;
        for (size_t i = 0; i < gs.n; i++) {
            if (gs.v[i]->ref[0] != moves[k].group) continue;
            g_ground |= gs.v[i]->ref[1] == moves[k].ground;
            g_air |= gs.v[i]->ref[1] == moves[k].air;
            g_shared |= gs.v[i]->ref[1] == moves[k].shared;
        }
        for (size_t i = 0; i < as.n; i++) {
            if (as.v[i]->ref[0] != moves[k].group) continue;
            a_ground |= as.v[i]->ref[1] == moves[k].ground;
            a_air |= as.v[i]->ref[1] == moves[k].air;
            a_shared |= as.v[i]->ref[1] == moves[k].shared;
        }
        CHECK(g_ground && !g_air && g_shared);
        CHECK(a_air && !a_ground && a_shared);
        VEC_FREE(&gs);
        VEC_FREE(&as);
    }
    app_test_shared_end();
}

/* Ken's air specials are moves of their own (sp_jshouryuu beside sp_shouryuu): each has its own entry and none is split. */
static void test_ken_keeps_his_air_versions_as_entries_of_their_own(void)
{
    OPEN(app, 0x27);
    app_populate_move_tree(app);
    const SgEntry *ground = entry_named(app, "Shouryuuken"), *air = entry_named(app, "Shouryuuken in the air");
    CHECK(ground != NULL && air != NULL && ground != air);
    if (ground) CHECK(!state_groups_entry_split(ground));
    if (air) CHECK(!state_groups_entry_split(air));
    const SgTree *t = app->sg_tree;
    size_t split = 0;
    for (size_t f = 0; t && f < t->folders.n; f++)
        for (size_t i = 0; i < t->folders.v[f]->entries.n; i++) split += state_groups_entry_split(t->folders.v[f]->entries.v[i]);
    CHECK_INT_EQ(split, 0);
    /* a move that is not split lists its strip states under its entry row, in the strip's order */
    if (ground && app->move_tree) {
        const char *eid = move_tree_view_find(app->move_tree, ground->key, NULL, NULL, NULL);
        SgItemPtrs strip = state_groups_strip_items(ground, 0);
        CHECK(eid != NULL && strip.n > 0);
        if (eid) {
            TKC(tk, move_tree_view_view(app->move_tree), "children", eid);
            StrList kids = tkc_result_list(tk);
            size_t at = 0;
            for (size_t i = 0; i < kids.n; i++) {
                const SgItem *it = NULL;
                if (!move_tree_view_row(app->move_tree, kids.v[i], NULL, &it) || !it || !state_groups_item_in_strip(ground, it)) continue;
                CHECK(at < strip.n && it == strip.v[at]);
                at++;
            }
            CHECK_INT_EQ(at, strip.n);
            strlist_free(&kids);
        }
        VEC_FREE(&strip);
    }
    app_test_shared_end();
}

void suite_move_branches(void)
{
    test_gamma_charge_splits_into_a_ground_and_an_air_strip();
    test_the_branch_rows_list_their_states();
    test_a_shared_state_is_under_both_branches();
    test_an_air_variant_is_an_entry_of_its_own();
    test_ken_keeps_his_air_versions_as_entries_of_their_own();
    app_test_shared_close();
}
