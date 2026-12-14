/* The cases of tools/move_editor/test_keyboard2.py that need no window, for lib/keymap, as the suite keymap. Each case
 * names its Python method and class; the literals are the Python tests'. */
#include <stdlib.h>
#include <string.h>

#include "keymap.h"
#include "test.h"
#include "util.h"

void suite_keymap(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

/* KeyTableTests.test_every_key_has_a_handler_a_binding_and_a_menu_entry, its clashes() line; the handlers, bindings
 * and menu entries need the editor's window */
static void test_every_key_has_a_handler_a_binding_and_a_menu_entry(void)
{
    StrList clashes = keymap_clashes(KEYMAP_KEYS, KEYMAP_N_KEYS);
    CHECK_INT_EQ(clashes.n, 0);
    strlist_free(&clashes);
}

/* KeyTableTests.test_seq_text_reads_like_a_person_writes_it */
static void check_text(char *got, const char *want)
{
    CHECK_STR_EQ(got, want);
    free(got);
}

static void test_seq_text_reads_like_a_person_writes_it(void)
{
    check_text(keymap_seq_text("<Control-Key-1>"), "Ctrl+1");
    check_text(keymap_seq_text("<Alt-Left>"), "Alt+Left");
    check_text(keymap_seq_text("<Control-Shift-Tab>"), "Ctrl+Shift+Tab");
    check_text(keymap_seq_for("box_resize", "Left"), "Alt+Left");
    check_text(keymap_seq_for("box_move", "Nope"), "");
}

/* how many rows of the sheet show this (accel, what) pair */
static size_t rows_showing(const KeymapSheetGroup *groups, size_t n_groups, const char *accel, const char *what)
{
    size_t found = 0;
    for (size_t g = 0; g < n_groups; g++) {
        for (size_t i = 0; i < groups[g].n; i++) {
            if (!strcmp(groups[g].rows[i]->accel, accel) && !strcmp(groups[g].rows[i]->what, what)) found++;
        }
    }
    return found;
}

/* HelpSheetTests.test_the_sheet_is_generated_from_the_key_table */
static void test_the_sheet_is_generated_from_the_key_table(void)
{
    KeymapSheetGroup groups[KEYMAP_N_SCOPES];
    size_t n_groups = keymap_sheet(KEYMAP_KEYS, KEYMAP_N_KEYS, groups);

    size_t want = 0;
    for (int s = KEYMAP_GLOBAL; s < KEYMAP_N_SCOPES; s++) {
        bool used = false;
        for (size_t k = 0; k < KEYMAP_N_KEYS; k++) used = used || KEYMAP_KEYS[k].scope == (KeymapScope)s;
        if (!used) continue;
        CHECK(want < n_groups && !strcmp(groups[want].heading, keymap_scope_title((KeymapScope)s)));
        want++;
    }
    CHECK_INT_EQ(n_groups, want);

    size_t rows = 0;
    for (size_t g = 0; g < n_groups; g++) rows += groups[g].n;
    CHECK_INT_EQ(rows, KEYMAP_N_KEYS); /* every key appears once */
    /* the rows and the table hold the same (accel, what) pairs */
    for (size_t k = 0; k < KEYMAP_N_KEYS; k++) {
        CHECK(rows_showing(groups, n_groups, KEYMAP_KEYS[k].accel, KEYMAP_KEYS[k].what) > 0);
    }
    for (size_t g = 0; g < n_groups; g++) {
        for (size_t i = 0; i < groups[g].n; i++) {
            bool in_table = false;
            for (size_t k = 0; k < KEYMAP_N_KEYS; k++) {
                in_table = in_table || (!strcmp(groups[g].rows[i]->accel, KEYMAP_KEYS[k].accel) &&
                                        !strcmp(groups[g].rows[i]->what, KEYMAP_KEYS[k].what));
            }
            CHECK(in_table);
        }
    }
    keymap_sheet_free(groups, n_groups);

    static const char *const f12[] = {"<F12>"};
    KeymapKey *extra = util_xmalloc((KEYMAP_N_KEYS + 1) * sizeof *extra);
    memcpy(extra, KEYMAP_KEYS, KEYMAP_N_KEYS * sizeof *extra);
    extra[KEYMAP_N_KEYS] = (KeymapKey){"zzz", f12, N_OF(f12), "F12", "A new key", KEYMAP_CANVAS, NULL, 0};
    n_groups = keymap_sheet(extra, KEYMAP_N_KEYS + 1, groups);
    CHECK(rows_showing(groups, n_groups, "F12", "A new key") > 0);
    keymap_sheet_free(groups, n_groups);
    free(extra);
}

/* the checks the plan adds to the Python's */
static void test_the_table_and_its_lookups(void)
{
    CHECK_INT_EQ(KEYMAP_N_KEYS, 53);
    CHECK_STR_EQ(KEYMAP_KEYS[0].id, "undo");
    CHECK_STR_EQ(KEYMAP_KEYS[4].id, "test_game");
    CHECK_STR_EQ(keymap_accel("test_game"), "Ctrl+T");
    check_text(keymap_seq_for("test_game", "t"), "Ctrl+t");
    CHECK_STR_EQ(KEYMAP_KEYS[5].id, "test_game_alt"); /* F5, its second key, as redo_alt sits after redo */
    CHECK_STR_EQ(keymap_accel("test_game_alt"), "F5");
    CHECK_STR_EQ(keymap_accel("push_edits"), "Shift+F5");
    CHECK(keymap_by_id("try_move") == NULL);
    CHECK_STR_EQ(KEYMAP_KEYS[45].id, "zoom_out"); /* ws_6 (Ctrl+6, the Sprites workspace) sits after ws_5 */
    CHECK_STR_EQ(KEYMAP_KEYS[46].id, "center");
    CHECK_STR_EQ(keymap_accel("ws_6"), "Ctrl+6");
    CHECK_STR_EQ(keymap_accel("center"), "Ctrl+0");
    check_text(keymap_seq_text("<Control-Key-0>"), "Ctrl+0");
    CHECK_INT_EQ(keymap_by_id("layer_toggle")->n_seqs, 8);
    CHECK_STR_EQ(keymap_accel("box_resize"), "Alt+Arrows");
    CHECK_STR_EQ(keymap_accel("nope"), "");
    /* NULL is the Python's None */
    CHECK(keymap_by_id(NULL) == NULL);
    CHECK_STR_EQ(keymap_accel(NULL), "");
    check_text(keymap_seq_for(NULL, "Left"), "");
    check_text(keymap_seq_for("box_move", NULL), "");
    CHECK(!keymap_applies(keymap_by_id("undo"), "Text") && keymap_applies(keymap_by_id("undo"), "TEntry"));
    CHECK(!keymap_applies(keymap_by_id("play"), "TEntry") && !keymap_applies(keymap_by_id("play"), "TButton"));
    CHECK(keymap_applies(keymap_by_id("play"), "Canvas") && keymap_applies(keymap_by_id("play"), NULL));
    CHECK(keymap_applies(keymap_by_id("save"), "Text"));
    /* the frame strip's keys: a scope of their own */
    CHECK(keymap_by_id("strip_extend")->scope == KEYMAP_STRIP);
    CHECK(keymap_by_id("copy_boxes")->scope == KEYMAP_STRIP && keymap_by_id("paste_boxes")->scope == KEYMAP_STRIP);
    CHECK_STR_EQ(keymap_scope_name(KEYMAP_STRIP), "strip");
    CHECK_STR_EQ(keymap_accel("paste_boxes"), "Ctrl+Shift+V");
    check_text(keymap_seq_for("strip_extend", "Right"), "Shift+Right");
    check_text(keymap_seq_text("<Control-Shift-C>"), "Ctrl+Shift+C");
}

void suite_keymap(void)
{
    test_every_key_has_a_handler_a_binding_and_a_menu_entry();
    test_seq_text_reads_like_a_person_writes_it();
    test_the_sheet_is_generated_from_the_key_table();
    test_the_table_and_its_lookups();
}
