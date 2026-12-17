/* Suite tooltip: editor/tooltip.c and editor/tooltip_texts.c on withdrawn roots with no main loop.
 * Ports TooltipTextTests from tools/move_editor/test_tooltips.py and the behaviour cases of the Stage 2 plan. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "test.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

void suite_tooltip(void);

static int errors;
static void on_error(void *ctx, const char *msg)
{
    (void)ctx;
    errors++;
    fprintf(stderr, "tooltip: callback died: %s\n", msg);
}

static Tkc *open_tk(void)
{
    char *err = NULL;
    Tkc *tk = tkc_new(true, &err);
    if (!tk) {
        fprintf(stderr, "tooltip: Tk did not start: %s\n", err ? err : "?");
        free(err);
        return NULL;
    }
    errors = 0;
    tkc_set_error_handler(tk, on_error, NULL);
    return tk;
}

static void pump_tip(Tkc *tk, const ToolTip *t)
{
    for (int i = 0; i < 40 && !tooltip_window(t); i++) {
        tkc_update(tk);
        if (!tooltip_window(t)) Sleep(5);
    }
}

static void pump_ptip(Tkc *tk, const PointerTip *p)
{
    for (int i = 0; i < 40 && !pointer_tip_window(p); i++) {
        tkc_update(tk);
        if (!pointer_tip_window(p)) Sleep(5);
    }
}

static bool has_source_prefix(const char *s)
{
    return strstr(s, "src/") || strstr(s, "include/") || strstr(s, "docs/") || strstr(s, "data/");
}

/* ---- TooltipTextTests (tools/move_editor/test_tooltips.py) ---- */

static bool is_editor_only(const char *key)
{
    static const char *const list[] = {
        "hd_kd_preset",   "hb_add",          "hb_remove",        "hb_clone",          "hb_share_info",
        "hb_slot_note",   "fr_flag1_jump",   "hb_lift_note",      "hd_summary",
        "hd_chip_info",   "hd_meter_info",   "hd_guard_time_eff","hd_dm_desc",        "hd_physics_detail",
        "hd_block_gain",  "cancel_status",   "hd_comment",       "assist_panel",      "whiff_sp_label",
        "assist_jump",    "thc_jump",        "assist_props",     "cancel_separate", /* the editor's per-strength mode */
    };
    for (size_t i = 0; i < sizeof list / sizeof *list; i++) {
        if (!strcmp(key, list[i])) return true;
    }
    return false;
}

static bool has_game_prefix(const char *key)
{
    static const char *const prefixes[] = {
        "fr_", "hd_", "hb_", "cancel_", "whiff_", "assist_", "thc_", "counter_move", "timer_frames",
    };
    for (size_t i = 0; i < sizeof prefixes / sizeof *prefixes; i++) {
        if (util_startswith(key, prefixes[i])) return true;
    }
    return false;
}

/* TooltipTextTests */
static void test_game_fields_say_where_the_game_reads_them(void)
{
    int bad = 0;
    for (size_t i = 0; i < TOOLTIP_N_FIELDS; i++) {
        const char *k = tooltip_field_key(i);
        if (!has_game_prefix(k) || is_editor_only(k) || tooltip_field_unknown(k)) continue;
        const char *text = tooltip_field(k);
        if (!text || !strstr(text, "Read by:")) {
            fprintf(stderr, "missing Read by: %s\n", k);
            bad++;
        }
    }
    CHECK_INT_EQ(bad, 0);
}

/* TooltipTextTests */
static void test_read_by_lines_name_a_source_file(void)
{
    for (size_t i = 0; i < TOOLTIP_N_FIELDS; i++) {
        const char *k = tooltip_field_key(i);
        const char *text = tooltip_field(k);
        const char *rb = text ? strstr(text, "Read by:") : NULL;
        if (rb) CHECK(has_source_prefix(rb + strlen("Read by:")));
    }
}

/* The one list of keys is the table: every key answers with its own text, none is listed twice, the key past the end is
   NULL, and the entry nothing attaches (fr_flag1_label) is gone. */
static void test_the_key_list_is_the_table(void)
{
    CHECK(TOOLTIP_N_FIELDS > 290);
    CHECK(tooltip_field_key(TOOLTIP_N_FIELDS) == NULL);
    for (size_t i = 0; i < TOOLTIP_N_FIELDS; i++) {
        const char *k = tooltip_field_key(i);
        CHECK(k != NULL && *k && tooltip_field(k) != NULL);
        for (size_t j = i + 1; j < TOOLTIP_N_FIELDS; j++) CHECK(strcmp(k, tooltip_field_key(j)) != 0);
    }
    CHECK(tooltip_field("fr_flag1_label") == NULL);
    CHECK(tooltip_field("fr_flag1_jump") != NULL);
}

/* TooltipTextTests */
static void test_unknown_fields_say_so_plainly(void)
{
    for (size_t i = 0; i < TOOLTIP_N_UNKNOWN_FIELDS; i++) {
        const char *text = tooltip_field(TOOLTIP_UNKNOWN_FIELDS[i]);
        CHECK(text != NULL && strstr(text, "not found in the source") != NULL);
    }
}

/* TooltipTextTests */
static void test_unknown_fields_name_the_reader_or_say_none(void)
{
    for (size_t i = 0; i < TOOLTIP_N_UNKNOWN_FIELDS; i++) {
        const char *text = tooltip_field(TOOLTIP_UNKNOWN_FIELDS[i]);
        CHECK(text != NULL &&
              (strstr(text, "no routine in src/ reads it") != NULL || strstr(text, "src/pl_dmg.c") != NULL));
    }
}

/* TooltipTextTests */
static void test_rewritten_hit_box_tips_state_the_game_arithmetic(void)
{
    CHECK(strstr(tooltip_field("hb_x"), "src/hit.c") != NULL);
    CHECK(strstr(tooltip_field("hd_jug"), "armor_cnt") != NULL);
    CHECK(strstr(tooltip_field("hb_body3"), "0x6000") != NULL);
    CHECK(strstr(tooltip_field("hb_throw"), "pl_catch_ck") != NULL);
}

/* TooltipTextTests */
static void test_apply_tooltips_never_replaces_an_existing_tip(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *b = TKW(tk, "ttk::button", ".", "b", "-text", "Reload");
    tooltip_attach(tips, b, "mine");
    tooltips_apply(tips, ".");
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, b)), "mine");
    const char *c = TKW(tk, "ttk::button", ".", "c", "-text", "Reload");
    TKC(tk, "pack", c);
    tooltips_apply(tips, ".");
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, c)), tooltip_field("btn_reload"));
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

/* ---- Behaviour tests (Stage 2 plan) ---- */

static void test_a_tip_shows_after_its_delay_under_the_widget(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    tips_set_colors(tips, "#123456", "#abcdef");
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "Hover");
    TKC(tk, "pack", lbl);
    tkc_update(tk);

    int64_t rx = 0, ry = 0, h = 0;
    TKC(tk, "winfo", "rootx", lbl);
    CHECK(tkc_result_int(tk, &rx));
    TKC(tk, "winfo", "rooty", lbl);
    CHECK(tkc_result_int(tk, &ry));
    TKC(tk, "winfo", "height", lbl);
    CHECK(tkc_result_int(tk, &h));

    ToolTip *t = tooltip_new(tips, lbl, "two\nlines {x} $y", 0, 340);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    const char *w = tooltip_window(t);
    CHECK(w != NULL);
    if (w) {
        TKC(tk, "update", "idletasks");
        TKC(tk, "wm", "overrideredirect", w);
        CHECK_STR_EQ(tkc_result(tk), "1");
        char want_prefix[64];
        snprintf(want_prefix, sizeof want_prefix, "+%lld+%lld", (long long)(rx + 14), (long long)(ry + h + 4));
        TKC(tk, "wm", "geometry", w);
        CHECK(util_endswith(tkc_result(tk), want_prefix));

        TKC(tk, "winfo", "children", w);
        StrList ch = tkc_result_list(tk);
        CHECK_INT_EQ(ch.n, 1);
        if (ch.n == 1) {
            const char *inner = ch.v[0];
            TKC(tk, inner, "cget", "-text");
            CHECK_STR_EQ(tkc_result(tk), "two\nlines {x} $y");
            TKC(tk, inner, "cget", "-justify");
            CHECK_STR_EQ(tkc_result(tk), "left");
            TKC(tk, inner, "cget", "-wraplength");
            CHECK_STR_EQ(tkc_result(tk), "340");
            TKC(tk, inner, "cget", "-relief");
            CHECK_STR_EQ(tkc_result(tk), "solid");
            TKC(tk, inner, "cget", "-borderwidth");
            CHECK_STR_EQ(tkc_result(tk), "1");
            TKC(tk, inner, "cget", "-padx");
            CHECK_STR_EQ(tkc_result(tk), "6");
            TKC(tk, inner, "cget", "-pady");
            CHECK_STR_EQ(tkc_result(tk), "4");
            TKC(tk, inner, "cget", "-font");
            CHECK_STR_EQ(tkc_result(tk), "{Segoe UI} 9");
            TKC(tk, inner, "cget", "-background");
            CHECK_STR_EQ(tkc_result(tk), "#123456");
            TKC(tk, inner, "cget", "-foreground");
            CHECK_STR_EQ(tkc_result(tk), "#abcdef");
        }
        strlist_free(&ch);
    }
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_leave_and_a_button_press_hide_it(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    TKC(tk, "pack", lbl);
    tkc_update(tk);
    ToolTip *t = tooltip_new(tips, lbl, "tip", 0, 340);

    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    CHECK(tooltip_window(t) != NULL);
    TKC(tk, "event", "generate", lbl, "<Leave>");
    CHECK(tooltip_window(t) == NULL);

    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    CHECK(tooltip_window(t) != NULL);
    TKC(tk, "event", "generate", lbl, "<ButtonPress>", "-button", "1");
    CHECK(tooltip_window(t) == NULL);

    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_an_empty_text_shows_nothing(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    ToolTip *t = tooltip_new(tips, lbl, "", 0, 340);
    CHECK(!tooltip_has(tips, lbl));
    TKC(tk, "event", "generate", lbl, "<Enter>");
    Sleep(20);
    tkc_update(tk);
    CHECK(tooltip_window(t) == NULL);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_set_text_changes_the_next_tip_only(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    ToolTip *t = tooltip_new(tips, lbl, "first", 0, 340);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    const char *w1 = tooltip_window(t);
    CHECK(w1 != NULL);
    tooltip_set_text(t, "second");
    if (w1) {
        TKC(tk, "winfo", "children", w1);
        StrList ch = tkc_result_list(tk);
        if (ch.n == 1) {
            TKC(tk, ch.v[0], "cget", "-text");
            CHECK_STR_EQ(tkc_result(tk), "first");
        }
        strlist_free(&ch);
    }
    tooltip_hide(t);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    const char *w2 = tooltip_window(t);
    CHECK(w2 != NULL);
    if (w2) {
        TKC(tk, "winfo", "children", w2);
        StrList ch = tkc_result_list(tk);
        if (ch.n == 1) {
            TKC(tk, ch.v[0], "cget", "-text");
            CHECK_STR_EQ(tkc_result(tk), "second");
        }
        strlist_free(&ch);
    }
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_a_delay_is_waited(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    ToolTip *t = tooltip_attach(tips, lbl, "later");
    TKC(tk, "event", "generate", lbl, "<Enter>");
    tkc_update(tk);
    CHECK(tooltip_window(t) == NULL);
    tooltip_set_delay(t, 0);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    CHECK(tooltip_window(t) != NULL);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_a_second_tooltip_is_the_one_found(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    ToolTip *t1 = tooltip_new(tips, lbl, "one", 0, 340);
    ToolTip *t2 = tooltip_new(tips, lbl, "two", 0, 340);
    CHECK(tooltip_of(tips, lbl) == t2);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t1);
    pump_tip(tk, t2);
    CHECK(tooltip_window(t1) != NULL && tooltip_window(t2) != NULL);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_a_widget_destroyed_with_a_tip_armed(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    tooltip_new(tips, lbl, "armed", 30, 340);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    tkc_destroy(tk, lbl);
    CHECK(tooltip_of(tips, lbl) == NULL);
    Sleep(60);
    tkc_update(tk);
    TKC(tk, "winfo", "children", ".");
    CHECK_STR_EQ(tkc_result(tk), "");
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_a_widget_destroyed_with_its_tip_shown(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "A");
    ToolTip *t = tooltip_new(tips, lbl, "shown", 0, 340);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, t);
    char *win = util_xstrdup(tooltip_window(t));
    CHECK(win != NULL);
    tkc_destroy(tk, lbl);
    TKC(tk, "winfo", "exists", win);
    CHECK_STR_EQ(tkc_result(tk), "0");
    free(win);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_the_pointer_tip_follows_its_key(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "Tree");
    PointerTip *p = pointer_tip_new(tips, lbl, 0, 340);
    pointer_tip_point(p, "a", "note", 100, 200);
    CHECK_STR_EQ(pointer_tip_text(p), "note");
    pump_ptip(tk, p);
    const char *w1_now = pointer_tip_window(p);
    CHECK(w1_now != NULL);
    char *w1 = util_xstrdup(w1_now ? w1_now : "");
    if (w1[0]) {
        TKC(tk, "update", "idletasks");
        TKC(tk, "wm", "geometry", w1);
        CHECK(util_endswith(tkc_result(tk), "+114+218"));
    }

    pointer_tip_point(p, "a", "note", 150, 250);
    CHECK_STR_EQ(pointer_tip_window(p), w1);

    pointer_tip_point(p, "b", "other", 10, 20);
    TKC(tk, "winfo", "exists", w1);
    CHECK_STR_EQ(tkc_result(tk), "0");
    CHECK_STR_EQ(pointer_tip_text(p), "other");
    pump_ptip(tk, p);
    CHECK(pointer_tip_window(p) != NULL);

    pointer_tip_point(p, NULL, "", 0, 0);
    CHECK(pointer_tip_window(p) == NULL);
    CHECK_STR_EQ(pointer_tip_text(p), "");

    pointer_tip_set_delay(p, 30);
    pointer_tip_point(p, "c", "armed", 0, 0);
    tkc_destroy(tk, lbl);
    Sleep(50);
    tkc_update(tk);

    free(w1);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_the_pointer_tip_hides_the_widgets_own_tip(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);
    const char *lbl = TKW(tk, "ttk::label", ".", "lbl", "-text", "Tree");
    ToolTip *wide = tooltip_new(tips, lbl, "wide", 0, 340);
    PointerTip *p = pointer_tip_new(tips, lbl, 0, 340);
    TKC(tk, "event", "generate", lbl, "<Enter>");
    pump_tip(tk, wide);
    CHECK(tooltip_window(wide) != NULL);
    pointer_tip_point(p, "k", "row", 10, 20);
    CHECK(tooltip_window(wide) == NULL);
    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

static void test_the_walk_gives_tips_by_variable_text_and_label(void)
{
    Tkc *tk = open_tk();
    CHECK(tk != NULL);
    if (!tk) return;
    Tips *tips = tips_new(tk);

    const char *f_var = TKW(tk, "ttk::frame", ".", "fv", "-width", "10");
    const char *e_var = TKW(tk, "ttk::entry", f_var, "ev", "-textvariable", tkc_var(tk, "var_fr_ctr"));
    const char *e_alias = TKW(tk, "ttk::entry", f_var, "ea", "-textvariable", tkc_var(tk, "var_show_traj"));

    const char *f_txt = TKW(tk, "ttk::frame", ".", "ft", "-width", "10");
    const char *lbl_t = TKW(tk, "ttk::label", f_txt, "lt", "-text", "Zoom:");
    const char *btn_t = TKW(tk, "ttk::button", f_txt, "bt", "-text", "Reload");
    const char *chk_t = TKW(tk, "ttk::checkbutton", f_txt, "ct", "-text", "Loop");
    const char *lbl_p = TKW(tk, "ttk::label", f_txt, "lp", "-text", "Chip: 1");

    const char *f_lbl = TKW(tk, "ttk::frame", ".", "fl", "-width", "10");
    TKW(tk, "ttk::label", f_lbl, "l1", "-text", "Assist move:");
    const char *cb_a1 = TKW(tk, "ttk::combobox", f_lbl, "a1", "-width", "6");
    const char *cb_a2 = TKW(tk, "ttk::combobox", f_lbl, "a2", "-width", "6");
    TKW(tk, "ttk::label", f_lbl, "l2", "-text", "Zoom:");
    const char *e_z1 = TKW(tk, "ttk::entry", f_lbl, "z1", "-width", "4");
    const char *e_z2 = TKW(tk, "ttk::entry", f_lbl, "z2", "-width", "4");

    const char *f_outer = TKW(tk, "ttk::frame", ".", "fo", "-width", "10");
    const char *f_inner = TKW(tk, "ttk::frame", f_outer, "fi", "-width", "10");
    const char *btn_in = TKW(tk, "ttk::button", f_inner, "bi", "-text", "Save");

    int added = tooltips_apply(tips, ".");
    CHECK_INT_EQ(added, 13);
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, e_var)), tooltip_field("fr_ctr"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, e_alias)), tooltip_field("traj"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, lbl_t)), tooltip_field("zoom"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, btn_t)), tooltip_field("btn_reload"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, chk_t)), tooltip_field("loop"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, lbl_p)), tooltip_field("hd_chip_info"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, cb_a1)), tooltip_field("assist_move"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, cb_a2)), tooltip_field("assist_move_2"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, e_z1)), tooltip_field("zoom"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, e_z2)), tooltip_field("zoom"));
    CHECK_STR_EQ(tooltip_text(tooltip_of(tips, btn_in)), tooltip_field("btn_save"));

    CHECK_INT_EQ(tooltips_apply(tips, "."), 0);

    tips_free(tips);
    tkc_free(tk);
    CHECK_INT_EQ(errors, 0);
}

void suite_tooltip(void)
{
    test_game_fields_say_where_the_game_reads_them();
    test_read_by_lines_name_a_source_file();
    test_the_key_list_is_the_table();
    test_unknown_fields_say_so_plainly();
    test_unknown_fields_name_the_reader_or_say_none();
    test_rewritten_hit_box_tips_state_the_game_arithmetic();
    test_apply_tooltips_never_replaces_an_existing_tip();
    test_a_tip_shows_after_its_delay_under_the_widget();
    test_leave_and_a_button_press_hide_it();
    test_an_empty_text_shows_nothing();
    test_set_text_changes_the_next_tip_only();
    test_a_delay_is_waited();
    test_a_second_tooltip_is_the_one_found();
    test_a_widget_destroyed_with_a_tip_armed();
    test_a_widget_destroyed_with_its_tip_shown();
    test_the_pointer_tip_follows_its_key();
    test_the_pointer_tip_hides_the_widgets_own_tip();
    test_the_walk_gives_tips_by_variable_text_and_label();
}
