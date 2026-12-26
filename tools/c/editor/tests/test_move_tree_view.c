/* Suite move_tree_view: editor/move_tree_view.c on withdrawn roots with no main loop.
 * Ports MoveTreeViewRowTests & MoveTreeViewNoteTipTests (test_move_tree_view.py), tree cases from
 * test_keyboard2.py, test_polish14.py, and test_layout_shell.py, and the Stage 2 plan behaviour cases. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "move_tree_view.h"
#include "key_event_fixture.h"
#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_move_tree_view(void);

static int errors;
static void on_error(void *ctx, const char *msg)
{
    (void)ctx;
    errors++;
    fprintf(stderr, "move_tree_view: callback died: %s\n", msg);
}

static bool fake_light(void) { return false; }
static bool fake_dark(void) { return true; }

static Tkc *open_tk(void)
{
    char *err = NULL;
    Tkc *tk = key_event_open_tk(&err);
    if (!tk) {
        fprintf(stderr, "move_tree_view: Tk did not start: %s\n", err ? err : "?");
        free(err);
        return NULL;
    }
    errors = 0;
    tkc_set_error_handler(tk, on_error, NULL);
    return tk;
}

static SgTree *make_sample_tree(void)
{
    SgTree *t = util_xcalloc(1, sizeof *t);
    t->char_id = 0;

    SgFolder *f0 = state_groups_folder_new("Normals");
    SgEntry *e0 = state_groups_entry_new("norm_5lp", "Standing LP", "rest", "5LP", "5lp_raw");
    SgItem *i0 = state_groups_item_new("anim", 0, 2, "Stand LP", "PL00_LP", "norm", NULL, false, "");
    SgItem *i1 = state_groups_item_new("hit", 12, 0, "LP Hit", "ATCK_12", "hit", NULL, false, "light poke");
    SgItem *i2 = state_groups_item_new("anim", 4, 6, "LP Spark", "EF_SPARK", "fx", NULL, true, "shared effect");
    i2->shared = true;
    VEC_PUSH(&e0->items, i0);
    VEC_PUSH(&e0->items, i1);
    VEC_PUSH(&e0->items, i2);
    VEC_PUSH(&f0->entries, e0);

    SgFolder *f1 = state_groups_folder_new("Specials");
    SgEntry *e1 = state_groups_entry_new("sp_hadou", "Hadouken", "move", "", "sp_hadou_raw");
    SgItem *v_lp = state_groups_item_new("ver", 0, 0, "LP", "LP_VER", "ver", NULL, false, "");
    v_lp->key = util_xstrdup("LP");
    SgItem *v_hp = state_groups_item_new("ver", 0, 1, "HP", "HP_VER", "ver", NULL, false, "");
    v_hp->key = util_xstrdup("HP");
    SgItem *ish = state_groups_item_new("anim", 4, 6, "Fireball Spark", "EF_SPARK", "fx", NULL, true, "another note");
    ish->shared = true;
    VEC_PUSH(&e1->items, v_lp);
    VEC_PUSH(&e1->items, v_hp);
    VEC_PUSH(&e1->items, ish);
    VEC_PUSH(&f1->entries, e1);

    VEC_PUSH(&t->folders, f0);
    VEC_PUSH(&t->folders, f1);
    return t;
}

typedef struct {
    int count;
    const SgEntry *last_entry;
    const SgItem *last_item;
    MoveTreeView *mtv;
    SgTree **tree_slot;
} PickRec;

static void record_pick(void *ctx, const SgEntry *entry, const SgItem *item)
{
    PickRec *r = ctx;
    r->count++;
    r->last_entry = entry;
    r->last_item = item;
}

static void swap_tree_on_pick(void *ctx, const SgEntry *entry, const SgItem *item)
{
    (void)entry;
    (void)item;
    PickRec *r = ctx;
    r->count++;
    SgTree *fresh = util_xcalloc(1, sizeof *fresh);
    SgFolder *f = state_groups_folder_new("Fresh");
    SgEntry *e = state_groups_entry_new("fresh_e", "Fresh Move", "move", "5HP", "fresh_raw");
    VEC_PUSH(&f->entries, e);
    VEC_PUSH(&fresh->folders, f);
    SgTree *old = *r->tree_slot;
    *r->tree_slot = fresh;
    move_tree_view_set_tree(r->mtv, fresh);
    state_groups_tree_free(old);
}

static void pump_ms(Tkc *tk, int ms)
{
    for (int elapsed = 0; elapsed < ms; elapsed += 15) {
        tkc_update(tk);
        Sleep(15);
    }
    tkc_update(tk);
}

/* Hover helper for MoveTreeViewNoteTipTests; returns false when bbox is empty on withdrawn root. */
static bool hover_row(Tkc *tk, MoveTreeView *v, const char *iid)
{
    const char *tv = move_tree_view_view(v);
    TKC(tk, tv, "see", iid);
    tkc_update(tk);
    TKC(tk, tv, "bbox", iid);
    StrList box = tkc_result_list(tk);
    if (box.n < 4) {
        strlist_free(&box);
        return false;
    }
    int x = (int)strtol(box.v[0], NULL, 10) + 5;
    int y = (int)strtol(box.v[1], NULL, 10) + (int)strtol(box.v[3], NULL, 10) / 2;
    strlist_free(&box);
    char xb[24], yb[24];
    snprintf(xb, sizeof xb, "%d", x);
    snprintf(yb, sizeof yb, "%d", y);
    TKC(tk, "event", "generate", tv, "<Motion>", "-x", xb, "-y", yb);
    tkc_update(tk);
    return true;
}

/* ---- MoveTreeViewRowTests & MoveTreeViewNoteTipTests (tools/move_editor/test_move_tree_view.py) ---- */

/* MoveTreeViewRowTests */
static void test_a_noted_item_shows_its_note_after_the_raw_name(Tkc *tk, MoveTreeView *v)
{
    TKC(tk, move_tree_view_view(v), "set", "f0e0i1", "raw");
    const char *shown = tkc_result(tk);
    CHECK(util_startswith(shown, "ATCK_12"));
    CHECK(strstr(shown, "(light poke)") != NULL);
}

/* MoveTreeViewRowTests */
static void test_an_item_without_a_note_shows_only_its_raw_name(Tkc *tk, MoveTreeView *v)
{
    TKC(tk, move_tree_view_view(v), "set", "f0e0i0", "raw");
    CHECK_STR_EQ(tkc_result(tk), "PL00_LP");
}

/* MoveTreeViewNoteTipTests */
static void run_note_tip_tests(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_sample_tree();
    PickRec rec = {0};
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", record_pick, &rec);
    TKC(tk, "pack", move_tree_view_path(v), "-fill", "both", "-expand", "1");
    move_tree_view_set_tree(v, tree);
    tkc_update(tk);

    PointerTip *rt = move_tree_view_row_tip(v);
    pointer_tip_set_delay(rt, 0);
    pointer_tip_hide(rt);

    /* test_hovering_a_noted_row_gives_the_whole_note */
    bool ok = hover_row(tk, v, "f0e0i1");
    CHECK(ok);
    if (!ok) {
        fprintf(stderr, "NOTE: Tk 8.6 returned empty bbox on withdrawn root for f0e0i1\n");
    } else {
        CHECK_STR_EQ(pointer_tip_text(rt), "light poke");

        /* test_hovering_a_row_without_a_note_gives_none */
        CHECK(hover_row(tk, v, "f0e0i0"));
        CHECK_STR_EQ(pointer_tip_text(rt), "");
        CHECK(pointer_tip_window(rt) == NULL);

        /* test_an_entry_row_gives_none */
        CHECK(hover_row(tk, v, "f0e0i1"));
        CHECK(hover_row(tk, v, "f0e0"));
        CHECK_STR_EQ(pointer_tip_text(rt), "");

        /* test_moving_to_another_noted_row_updates_the_text */
        CHECK(hover_row(tk, v, "f0e0i1"));
        CHECK(hover_row(tk, v, "f0e0i2"));
        CHECK_STR_EQ(pointer_tip_text(rt), "shared effect");

        /* test_the_tip_shows_the_note_after_the_delay */
        pointer_tip_hide(rt);
        CHECK(hover_row(tk, v, "f0e0i1"));
        tkc_update(tk);
        const char *win = pointer_tip_window(rt);
        CHECK(win != NULL);
        if (win) {
            TKC(tk, "winfo", "children", win);
            StrList ch = tkc_result_list(tk);
            if (ch.n == 1) {
                TKC(tk, ch.v[0], "cget", "-text");
                CHECK_STR_EQ(tkc_result(tk), "light poke");
            }
            strlist_free(&ch);
        }

        /* test_leaving_the_tree_hides_the_tip */
        TKC(tk, "event", "generate", move_tree_view_view(v), "<Leave>");
        tkc_update(tk);
        CHECK_STR_EQ(pointer_tip_text(rt), "");
        CHECK(pointer_tip_window(rt) == NULL);

        /* test_the_mouse_wheel_hides_the_tip */
        CHECK(hover_row(tk, v, "f0e0i1"));
        tkc_update(tk);
        CHECK(pointer_tip_window(rt) != NULL);
        TKC(tk, "event", "generate", move_tree_view_view(v), "<MouseWheel>", "-delta", "-120");
        tkc_update(tk);
        CHECK(pointer_tip_window(rt) == NULL);

        /* test_a_scroll_of_the_tree_hides_the_tip_and_still_drives_the_scrollbar */
        CHECK(hover_row(tk, v, "f0e0i1"));
        tkc_update(tk);
        CHECK(pointer_tip_window(rt) != NULL);
        TKC(tk, move_tree_view_view(v), "cget", "-yscrollcommand");
        const char *yscroll_cmd = util_xstrdup(tkc_result(tk));
        TKC(tk, (char *)yscroll_cmd, "0.25", "0.75");
        free((void *)yscroll_cmd);
        CHECK(pointer_tip_window(rt) == NULL);
        TKC(tk, move_tree_view_scrollbar(v), "get");
        CHECK_STR_EQ(tkc_result(tk), "0.25 0.75");

        /* test_a_noted_row_replaces_the_widget_wide_tip */
        ToolTip *wide = tooltip_new(tips, move_tree_view_view(v), "the whole tree", 0, 340);
        TKC(tk, "event", "generate", move_tree_view_view(v), "<Enter>");
        tkc_update(tk);
        pointer_tip_hide(rt);
        CHECK(hover_row(tk, v, "f0e0i1"));
        tkc_update(tk);
        CHECK(tooltip_window(wide) == NULL);
        CHECK(pointer_tip_window(rt) != NULL);

        /* test_hovering_does_not_change_the_selection */
        TKC(tk, move_tree_view_view(v), "selection", "set", "");
        rec.count = 0;
        CHECK(hover_row(tk, v, "f0e0i1"));
        TKC(tk, move_tree_view_view(v), "selection");
        CHECK_STR_EQ(tkc_result(tk), "");
        CHECK_INT_EQ(rec.count, 0);
    }

    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(tree);
    CHECK_INT_EQ(errors, 0);
}

/* ---- Behaviour & ported cases (Stage 2 plan) ---- */

static void test_render_writes_the_rows_as_the_python(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_sample_tree();
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", NULL, NULL);
    move_tree_view_set_tree(v, tree);
    const char *tv = move_tree_view_view(v);

    TKC(tk, tv, "item", "f0", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Normals  (1)");
    TKC(tk, tv, "item", "f0", "-tags");
    CHECK_STR_EQ(tkc_result(tk), "folder");
    TKC(tk, tv, "item", "f0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "1");

    TKC(tk, tv, "item", "f0e0", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Standing LP   [5LP]");
    TKC(tk, tv, "set", "f0e0", "raw");
    CHECK_STR_EQ(tkc_result(tk), "5lp_raw");
    TKC(tk, tv, "item", "f0e0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "0");

    TKC(tk, tv, "item", "f1e0", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Hadouken");
    TKC(tk, tv, "item", "f0e0i1", "-text");
    CHECK_STR_EQ(tkc_result(tk), "hit  LP Hit");
    TKC(tk, tv, "item", "f1e0i0", "-text");
    CHECK_STR_EQ(tkc_result(tk), "version  LP");
    TKC(tk, tv, "item", "f0e0i2", "-text");
    CHECK_STR_EQ(tkc_result(tk), MTV_SHARED_MARK " fx  LP Spark");
    TKC(tk, tv, "item", "f0e0i2", "-tags");
    CHECK_STR_EQ(tkc_result(tk), "shared");

    test_a_noted_item_shows_its_note_after_the_raw_name(tk, v);
    test_an_item_without_a_note_shows_only_its_raw_name(tk, v);

    TKC(tk, move_tree_view_status(v), "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "2 entries, 6 items   " MTV_SHARED_MARK " = listed by another entry too");

    move_tree_view_set_search(v, "  stand  ");
    TKC(tk, tv, "item", "f0e0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "1");
    TKC(tk, move_tree_view_status(v), "cget", "-text");
    CHECK_STR_EQ(tkc_result(tk), "1 entries, 3 items match \"stand\"   " MTV_SHARED_MARK " = listed by another entry too");

    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(tree);
    CHECK_INT_EQ(errors, 0);
}

/* A withdrawn Tk root cannot acquire keyboard focus; invoke the bound bridge command if Tk drops the key event. */
static void test_typing_renders_after_120_ms(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_sample_tree();
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", NULL, NULL);
    move_tree_view_set_tree(v, tree);
    TKC(tk, "pack", move_tree_view_path(v));
    tkc_update(tk);

    StrList before = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(before.n, 2);
    strlist_free(&before);

    tkc_var_set(tk, move_tree_view_var_search(v), "hadou");
    tkc_update(tk);
    StrList right_after = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(right_after.n, 2);
    strlist_free(&right_after);

    /* the render is debounced: pump until the filter shows, 2 s at most */
    StrList delayed = move_tree_view_iids(v, "entry");
    for (int i = 0; i < 133 && delayed.n != 1; i++) {
        strlist_free(&delayed);
        tkc_update(tk);
        Sleep(15);
        delayed = move_tree_view_iids(v, "entry");
    }
    CHECK_INT_EQ(delayed.n, 1);
    strlist_free(&delayed);

    move_tree_view_set_search(v, "stand");
    StrList immediate = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(immediate.n, 1);
    strlist_free(&immediate);

    /* Ensure the trace timer scheduled by set_search does not wipe or misfire later. */
    pump_ms(tk, 160);
    StrList still_one = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(still_one.n, 1);
    strlist_free(&still_one);

    TKC(tk, "wm", "deiconify", ".");
    tkc_update(tk);
    key_event_send(tk, move_tree_view_ent_search(v), "<Escape>");
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(v)), "");

    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(tree);
    CHECK_INT_EQ(errors, 0);
}

static void test_a_search_is_trimmed_and_ignores_case_and_empty(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_sample_tree();
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", NULL, NULL);
    move_tree_view_set_tree(v, tree);

    /* test_tree_search_narrows (test_layout_shell.py) & test_a_search_that_matches_nothing */
    move_tree_view_set_search(v, "  STAND  ");
    StrList got = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(got.n, 1);
    if (got.n == 1) {
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        CHECK(move_tree_view_row(v, got.v[0], &e, &it) && it == NULL);
        if (e) CHECK_STR_EQ(e->name, "Standing LP");
    }
    strlist_free(&got);

    /* test_search_matches_version_and_hit_rows (test_polish14.py) */
    move_tree_view_set_search(v, "version HP");
    StrList vers = move_tree_view_iids(v, "item");
    CHECK_INT_EQ(vers.n, 1);
    strlist_free(&vers);

    move_tree_view_set_search(v, "hit row");
    StrList hits = move_tree_view_iids(v, "item");
    CHECK_INT_EQ(hits.n, 1);
    strlist_free(&hits);

    move_tree_view_set_search(v, "zzzz-no-such-move");
    StrList none = move_tree_view_iids(v, "entry");
    CHECK_INT_EQ(none.n, 0);
    strlist_free(&none);
    TKC(tk, move_tree_view_status(v), "cget", "-text");
    CHECK(util_startswith(tkc_result(tk), "0 entries, 0 items"));

    /* test_no_tree_and_an_empty_tree */
    move_tree_view_set_tree(v, NULL);
    TKC(tk, move_tree_view_view(v), "children", "");
    CHECK_STR_EQ(tkc_result(tk), "");
    SgTree empty = {0};
    move_tree_view_set_tree(v, &empty);
    TKC(tk, move_tree_view_view(v), "children", "");
    CHECK_STR_EQ(tkc_result(tk), "");

    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(tree);
    CHECK_INT_EQ(errors, 0);
}

/* A move entry with sequences in its strip, and a group entry that lists one of them too:
 *   Slide (move):      anim 10:3, anim 10:4 (shared with the group entry), hit 7, fx 4:6
 *   Only anims (move): anim 11:0, anim 11:1        (its two state rows only)
 *   Stances (rest):    anim 10:4 (shared), anim 12:0 */
static SgTree *make_strip_tree(void)
{
    SgTree *t = util_xcalloc(1, sizeof *t);
    SgFolder *f = state_groups_folder_new("Moves");
    SgEntry *slide = state_groups_entry_new("slide", "Slide", "move", "3+HK", "slide_raw");
    VEC_PUSH(&slide->items, state_groups_item_new("anim", 10, 3, "crouch_k_03", "pl05_crouch_k_03", "norm", NULL, false, ""));
    SgItem *k4 = state_groups_item_new("anim", 10, 4, "crouch_k_04", "pl05_crouch_k_04", "norm", NULL, false, "");
    k4->shared = true;
    strlist_push(&k4->shared_with, "Stances");
    VEC_PUSH(&slide->items, k4);
    VEC_PUSH(&slide->items, state_groups_item_new("hit", 7, 0, "Slide hit", "ATCK_7", "hit", NULL, false, ""));
    VEC_PUSH(&slide->items, state_groups_item_new("anim", 4, 6, "Spark", "EF_SPARK", "fx", NULL, true, ""));
    VEC_PUSH(&f->entries, slide);
    SgEntry *bare = state_groups_entry_new("bare", "Only anims", "move", "", "bare_raw");
    VEC_PUSH(&bare->items, state_groups_item_new("anim", 11, 0, "bare_00", "pl05_bare_00", "norm", NULL, false, ""));
    VEC_PUSH(&bare->items, state_groups_item_new("anim", 11, 1, "bare_01", "pl05_bare_01", "norm", NULL, false, ""));
    VEC_PUSH(&f->entries, bare);
    SgEntry *rest = state_groups_entry_new("stances", "Stances", "rest", "", "stances_raw");
    SgItem *r4 = state_groups_item_new("anim", 10, 4, "crouch_k_04", "pl05_crouch_k_04", "norm", NULL, false, "");
    r4->shared = true;
    strlist_push(&r4->shared_with, "Slide");
    VEC_PUSH(&rest->items, r4);
    VEC_PUSH(&rest->items, state_groups_item_new("anim", 12, 0, "stance_00", "pl05_stance_00", "norm", NULL, false, ""));
    VEC_PUSH(&f->entries, rest);
    VEC_PUSH(&t->folders, f);
    return t;
}

static size_t child_count(Tkc *tk, MoveTreeView *v, const char *iid)
{
    TKC(tk, move_tree_view_view(v), "children", iid);
    StrList kids = tkc_result_list(tk);
    size_t n = kids.n;
    strlist_free(&kids);
    return n;
}

static void test_a_move_entry_lists_the_sequences_of_its_strip(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_strip_tree();
    PickRec rec = {0};
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", record_pick, &rec);
    TKC(tk, "pack", move_tree_view_path(v), "-fill", "both", "-expand", "1");
    move_tree_view_set_tree(v, tree);
    tkc_update(tk);
    const char *tv = move_tree_view_view(v);
    const SgEntry *slide = tree->folders.v[0]->entries.v[0];
    const SgEntry *bare = tree->folders.v[0]->entries.v[1];
    const SgEntry *rest = tree->folders.v[0]->entries.v[2];
    const SgItem *k4 = slide->items.v[1];

    /* a move's strip states are its child rows, in the strip's order, with the hit and effect rows; so are the group entry's */
    char *slide_id = util_xstrdup(move_tree_view_find(v, slide->key, NULL, NULL, NULL));
    char *bare_id = util_xstrdup(move_tree_view_find(v, bare->key, NULL, NULL, NULL));
    char *rest_id = util_xstrdup(move_tree_view_find(v, rest->key, NULL, NULL, NULL));
    CHECK_INT_EQ(child_count(tk, v, slide_id), 4);
    CHECK_INT_EQ(child_count(tk, v, bare_id), 2);
    CHECK_INT_EQ(child_count(tk, v, rest_id), 2);
    TKC(tk, tv, "children", slide_id);
    StrList kids = tkc_result_list(tk);
    for (size_t i = 0; i < kids.n && i < 4; i++) {
        const SgItem *it = NULL;
        CHECK(move_tree_view_row(v, kids.v[i], NULL, &it) && it == slide->items.v[i]);
    }
    strlist_free(&kids);
    StrList items = move_tree_view_iids(v, "item");
    CHECK_INT_EQ(items.n, 8);
    size_t states = 0;
    for (size_t i = 0; i < items.n; i++) {
        const SgEntry *e = NULL;
        const SgItem *it = NULL;
        CHECK(move_tree_view_row(v, items.v[i], &e, &it));
        states += state_groups_item_in_strip(e, it);
    }
    CHECK_INT_EQ(states, 4);
    strlist_free(&items);
    /* the status line counts the rows shown */
    TKC(tk, move_tree_view_status(v), "cget", "-text");
    CHECK(util_startswith(tkc_result(tk), "3 entries, 8 items"));
    /* a state row is found under its entry, and by move_tree_view_find_state */
    const char *k4_id = move_tree_view_find_state(v, slide, 0, k4->ref);
    CHECK(k4_id != NULL && move_tree_view_row(v, k4_id, NULL, NULL));
    TKC(tk, tv, "parent", k4_id);
    CHECK_STR_EQ(tkc_result(tk), slide_id);
    CHECK(move_tree_view_find_state(v, bare, 0, k4->ref) == NULL);

    /* the shared mark and tag go to the entry row of the move (and to the shared state's own row); an entry that holds no
     * shared state has neither */
    TKC(tk, tv, "item", slide_id, "-text");
    CHECK(util_startswith(tkc_result(tk), MTV_SHARED_MARK " Slide"));
    TKC(tk, tv, "item", slide_id, "-tags");
    CHECK_STR_EQ(tkc_result(tk), "shared");
    TKC(tk, tv, "item", k4_id, "-tags");
    CHECK_STR_EQ(tkc_result(tk), "shared");
    TKC(tk, tv, "item", bare_id, "-text");
    CHECK(!strstr(tkc_result(tk), MTV_SHARED_MARK));
    TKC(tk, tv, "item", bare_id, "-tags");
    CHECK_STR_EQ(tkc_result(tk), "");
    TKC(tk, tv, "item", rest_id, "-text");
    CHECK(!strstr(tkc_result(tk), MTV_SHARED_MARK)); /* a group entry marks its own shared rows, not itself */

    /* the tooltip of the entry row lists the other entries of its shared states */
    PointerTip *rt = move_tree_view_row_tip(v);
    pointer_tip_set_delay(rt, 0);
    CHECK(hover_row(tk, v, slide_id));
    CHECK_STR_EQ(pointer_tip_text(rt), "Also listed by: Stances");
    CHECK(hover_row(tk, v, bare_id));
    CHECK_STR_EQ(pointer_tip_text(rt), "");

    /* a search for a sequence shows its move with that state's row only */
    move_tree_view_set_search(v, "pl05_crouch_k_04");
    free(slide_id);
    slide_id = util_xstrdup(move_tree_view_find(v, slide->key, NULL, NULL, NULL));
    CHECK_INT_EQ(child_count(tk, v, slide_id), 1);
    CHECK(move_tree_view_find(v, rest->key, NULL, NULL, NULL) != NULL);
    MtvMatches m = mtv_match_list(tree, "pl05_crouch_k_04", MTV_MATCH_LIMIT);
    bool listed = false;
    for (size_t i = 0; i < m.n; i++) listed = listed || (m.v[i].entry == slide && m.v[i].item == k4);
    CHECK(listed); /* the go-to box lists it */
    mtv_matches_free(&m);

    /* find: the state has a row under the move and one under the group entry */
    const char *own = move_tree_view_find(v, NULL, "anim", k4->ref, slide);
    const SgEntry *oe = NULL;
    CHECK(own != NULL && move_tree_view_row(v, own, &oe, NULL) && oe == slide);
    const char *other = move_tree_view_find(v, NULL, "anim", k4->ref, rest);
    CHECK(other != NULL && move_tree_view_row(v, other, &oe, NULL) && oe == rest);
    CHECK(move_tree_view_find(v, NULL, "anim", k4->ref, NULL) != NULL); /* no entry asked for: any row will do */

    /* goto of the state selects its row under the move (shown by the search) and picks it */
    rec.count = 0;
    CHECK(move_tree_view_goto(v, slide, k4));
    CHECK_INT_EQ(rec.count, 1);
    CHECK(rec.last_entry == slide && rec.last_item == k4);
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(v)), "pl05_crouch_k_04"); /* the row was there: the box stays */
    free(slide_id);
    slide_id = util_xstrdup(move_tree_view_find(v, slide->key, NULL, NULL, NULL));
    k4_id = move_tree_view_find_state(v, slide, 0, k4->ref);
    TKC(tk, tv, "selection");
    StrList sel = tkc_result_list(tk);
    CHECK_INT_EQ(sel.n, 1);
    if (sel.n == 1) CHECK(k4_id != NULL && !strcmp(sel.v[0], k4_id));
    strlist_free(&sel);
    tkc_update(tk);
    CHECK_INT_EQ(rec.count, 1); /* the selection event of the goto does not pick the row again */
    move_tree_view_set_search(v, "");
    /* an item of the group entry goes to its own row */
    CHECK(move_tree_view_goto(v, rest, rest->items.v[1]));
    CHECK(rec.last_entry == rest && rec.last_item == rest->items.v[1]);
    /* a state the search has hidden: the box is cleared and the row found */
    move_tree_view_set_search(v, "Slide hit");
    CHECK(move_tree_view_goto(v, slide, slide->items.v[0]));
    CHECK(rec.last_entry == slide && rec.last_item == slide->items.v[0]);
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(v)), "");

    /* a move with state rows under it: right opens it, Enter picks it, left closes it and again goes to the folder */
    free(bare_id);
    bare_id = util_xstrdup(move_tree_view_find(v, bare->key, NULL, NULL, NULL));
    TKC(tk, tv, "focus", bare_id);
    TKC(tk, tv, "selection", "set", bare_id);
    tkc_update(tk);
    rec.count = 0;
    move_tree_view_fold(v, true);
    TKC(tk, tv, "focus");
    CHECK_STR_EQ(tkc_result(tk), bare_id);
    TKC(tk, tv, "item", bare_id, "-open");
    CHECK_STR_EQ(tkc_result(tk), "1");
    move_tree_view_pick_focused(v);
    CHECK_INT_EQ(rec.count, 1);
    CHECK(rec.last_entry == bare && rec.last_item == NULL);
    move_tree_view_fold(v, false);
    TKC(tk, tv, "item", bare_id, "-open");
    CHECK_STR_EQ(tkc_result(tk), "0");
    move_tree_view_fold(v, false);
    TKC(tk, tv, "focus");
    CHECK_STR_EQ(tkc_result(tk), "f0");

    free(slide_id);
    free(bare_id);
    free(rest_id);
    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(tree);
    CHECK_INT_EQ(errors, 0);
}

static void test_the_match_list_stops_at_its_limit(void)
{
    SgTree t = {0};
    SgFolder *f = state_groups_folder_new("Many");
    for (int i = 0; i < 150; i++) {
        char key[32], name[32];
        snprintf(key, sizeof key, "m_%d", i);
        snprintf(name, sizeof name, "Move %d", i);
        SgEntry *e = state_groups_entry_new(key, name, "move", "5LP", key);
        VEC_PUSH(&e->items, state_groups_item_new("anim", 0, i, "Match One", "RAW_1", "norm", NULL, false, ""));
        VEC_PUSH(&e->items, state_groups_item_new("hit", i, 0, "Match Two", "RAW_2", "hit", NULL, false, ""));
        VEC_PUSH(&f->entries, e);
    }
    VEC_PUSH(&t.folders, f);

    MtvMatches m = mtv_match_list(&t, "Match", MTV_MATCH_LIMIT);
    CHECK_INT_EQ(m.n, 200);
    mtv_matches_free(&m);
    state_groups_folder_free(f);
}

static void test_pick_navigation_and_callbacks(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    SgTree *tree = make_sample_tree();
    PickRec rec = {0};
    MoveTreeView *v = move_tree_view_new(tk, tips, ".", record_pick, &rec);
    move_tree_view_set_tree(v, tree);

    /* test_a_row_is_picked_once */
    move_tree_view_pick(v, "f0e0");
    CHECK_INT_EQ(rec.count, 1);
    TKC(tk, move_tree_view_view(v), "selection", "set", "f0e0");
    tkc_update(tk);
    CHECK_INT_EQ(rec.count, 1);
    move_tree_view_pick_focused(v);
    CHECK_INT_EQ(rec.count, 2);

    /* test_a_move_with_versions_has_version_rows_that_select_them (test_polish14.py) */
    move_tree_view_pick(v, "f1e0i1");
    CHECK(rec.last_item != NULL && !strcmp(rec.last_item->key, "HP"));

    /* a version row is found by its key under its entry */
    CHECK_STR_EQ(move_tree_view_find_version(v, tree->folders.v[1]->entries.v[0], "HP"), "f1e0i1");
    CHECK(move_tree_view_find_version(v, tree->folders.v[1]->entries.v[0], "XX") == NULL);
    CHECK(move_tree_view_find_version(v, tree->folders.v[0]->entries.v[0], "HP") == NULL);

    /* test_goto_with_a_search_active_clears_it_to_find_the_row (test_keyboard2.py) */
    move_tree_view_set_search(v, "zzzz-no-such-move");
    CHECK(move_tree_view_goto(v, tree->folders.v[0]->entries.v[0], NULL));
    CHECK_STR_EQ(tkc_var_get(tk, move_tree_view_var_search(v)), "");

    /* test_tree_keys_select_fold_and_unfold (test_keyboard2.py) */
    const char *tv = move_tree_view_view(v);
    TKC(tk, tv, "item", "f0", "-open", "1");
    TKC(tk, tv, "focus", "f0");
    TKC(tk, tv, "selection", "set", "f0");
    move_tree_view_fold(v, false);
    TKC(tk, tv, "item", "f0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "0");
    move_tree_view_fold(v, true);
    TKC(tk, tv, "item", "f0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "1");
    move_tree_view_fold(v, true);
    TKC(tk, tv, "focus");
    CHECK_STR_EQ(tkc_result(tk), "f0e0");
    TKC(tk, tv, "item", "f0e0", "-open", "0");
    move_tree_view_fold(v, false);
    TKC(tk, tv, "focus");
    CHECK_STR_EQ(tkc_result(tk), "f0");

    /* test_enter_in_the_tree_picks_the_move (test_keyboard2.py) */
    rec.count = 0;
    move_tree_view_highlight(v, "f1e0");
    CHECK_INT_EQ(rec.count, 0);
    TKC(tk, tv, "focus", "f1e0");
    move_tree_view_pick_focused(v);
    CHECK_INT_EQ(rec.count, 1);
    CHECK(rec.last_entry == tree->folders.v[1]->entries.v[0]);

    /* test_on_pick_may_set_another_tree */
    SgTree *held = tree;
    PickRec swap_rec = {0, NULL, NULL, v, &held};
    MoveTreeView *v2 = move_tree_view_new(tk, tips, ".", swap_tree_on_pick, &swap_rec);
    swap_rec.mtv = v2;
    move_tree_view_set_tree(v2, held);
    move_tree_view_pick(v2, "f0e0");
    CHECK_INT_EQ(swap_rec.count, 1);
    CHECK_STR_EQ(move_tree_view_tree(v2)->folders.v[0]->name, "Fresh");

    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(held);
    CHECK_INT_EQ(errors, 0);
}

static void test_theme_special_chars_and_destroy_while_waiting(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    Theme *light = theme_new(tk, "light", fake_light);
    Theme *dark = theme_new(tk, "dark", fake_dark);

    SgTree *t = util_xcalloc(1, sizeof *t);
    SgFolder *f = state_groups_folder_new("Special {a b} $x [y]");
    SgEntry *e = state_groups_entry_new("k1", "Move \"q\" $v", "rest", "236+{P}", "raw {z} $w");
    SgItem *it = state_groups_item_new("anim", 1, 2, "Item {1}", "raw [item]", "norm", NULL, false, "note {a}\nline2");
    it->shared = true;
    VEC_PUSH(&e->items, it);
    VEC_PUSH(&f->entries, e);
    VEC_PUSH(&t->folders, f);

    MoveTreeView *v = move_tree_view_new(tk, tips, ".", NULL, NULL);
    move_tree_view_set_tree(v, t);
    const char *tv = move_tree_view_view(v);

    /* test_the_shared_colour_follows_the_theme */
    TKC(tk, tv, "tag", "configure", "shared", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), "#7a8699");
    TKC(tk, tv, "tag", "configure", "folder", "-font");
    CHECK_STR_EQ(tkc_result(tk), "{Segoe UI} 9 bold");

    move_tree_view_apply_theme(v, light);
    TKC(tk, tv, "tag", "configure", "shared", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(light, "muted"));

    move_tree_view_apply_theme(v, dark);
    TKC(tk, tv, "tag", "configure", "shared", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), theme_c(dark, "muted"));

    move_tree_view_apply_theme(v, NULL);
    TKC(tk, tv, "tag", "configure", "shared", "-foreground");
    CHECK_STR_EQ(tkc_result(tk), "#7a8699");

    /* Special chars survive round trip as one word. */
    TKC(tk, tv, "set", "f0e0i0", "raw");
    CHECK_STR_EQ(tkc_result(tk), "raw [item]  (note {a}\nline2)");

    /* test_a_view_destroyed_while_a_render_waits */
    char *var = util_xstrdup(move_tree_view_var_search(v));
    tkc_var_set(tk, var, "Item {1}");
    tkc_destroy(tk, move_tree_view_path(v));
    TKC(tk, "info", "exists", var);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(var);
    pump_ms(tk, 160);

    MoveTreeView *v2 = move_tree_view_new(tk, tips, ".", NULL, NULL);
    move_tree_view_set_tree(v2, t);
    StrList ids = move_tree_view_iids(v2, "entry");
    CHECK_INT_EQ(ids.n, 1);
    strlist_free(&ids);

    theme_free(light);
    theme_free(dark);
    tips_free(tips);
    tkc_free(tk);
    state_groups_tree_free(t);
    CHECK_INT_EQ(errors, 0);
}

void suite_move_tree_view(void)
{
    test_render_writes_the_rows_as_the_python();
    key_event_suite(test_typing_renders_after_120_ms);
    test_a_search_is_trimmed_and_ignores_case_and_empty();
    test_a_move_entry_lists_the_sequences_of_its_strip();
    test_the_match_list_stops_at_its_limit();
    test_pick_navigation_and_callbacks();
    test_theme_special_chars_and_destroy_while_waiting();
    run_note_tip_tests();
}
