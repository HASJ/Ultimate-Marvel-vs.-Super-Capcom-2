#include "movelist_table.h"
#include "key_event_fixture.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_movelist_table(void);

static const MlRow rows[] = {
    { .key = "a", .section = "Normals", .page_input = "LP",
      .values = { "Punch", "fast", "5LP", "close", "4/2/8", "4/2/8" }, .editable = { true, true, true, true } },
    { .key = "b", .section = "Specials", .page_input = "236P",
      .values = { "Shot", "", "236P", "far" }, .editable = { true, true, true, true } },
    { .key = "c", .section = "Normals", .page_input = "LK",
      .values = { "Kick", "", "5LK", "" }, .editable = { true, false, true, false } },
};

typedef struct {
    Tkc *tk;
    MovelistTable *table;
    int picks;
    int edits;
    int blocked;
    int replace_rows;
    bool destroy;
    char key[32];
    char column[32];
    char text[128];
} Calls;

static void picked(void *ctx, const MlRow *row)
{
    Calls *calls = ctx;
    calls->picks++;
    snprintf(calls->key, sizeof calls->key, "%s", row->key);
}

static void edited(void *ctx, const MlRow *row, const char *column, const char *text)
{
    Calls *calls = ctx;
    calls->edits++;
    snprintf(calls->key, sizeof calls->key, "%s", row->key);
    snprintf(calls->column, sizeof calls->column, "%s", column);
    snprintf(calls->text, sizeof calls->text, "%s", text);
    if (calls->replace_rows == 1) {
        const MlRow reordered[] = { rows[1], rows[0], rows[2] };
        movelist_table_set_rows(calls->table, reordered, 3);
        CHECK_STR_EQ(row->key, calls->key);
    } else if (calls->replace_rows == 2) {
        movelist_table_set_rows(calls->table, NULL, 0);
        CHECK_STR_EQ(row->key, calls->key);
    }
    if (calls->destroy) {
        tkc_destroy(calls->tk, movelist_table_path(calls->table));
        CHECK_STR_EQ(row->key, calls->key);
        CHECK_STR_EQ(text, calls->text);
    }
}

static void blocked(void *ctx, const MlRow *row, const char *column)
{
    Calls *calls = ctx;
    calls->blocked++;
    snprintf(calls->key, sizeof calls->key, "%s", row->key);
    snprintf(calls->column, sizeof calls->column, "%s", column);
}

static void record_error(void *ctx, const char *message)
{
    (void)ctx;
    CHECK_STR_EQ(message, "");
}

static void expect_edit(MovelistTable *table, const char *row, const char *column)
{
    const char *iid = NULL, *id = NULL;
    CHECK(movelist_table_editing(table, &iid, &id));
    CHECK_STR_EQ(iid, row);
    CHECK_STR_EQ(id, column);
}

static void expect_identified_column(Tkc *tk, const char *view, const char *column, const char *option,
                                     const char *expected)
{
    TKC(tk, view, "column", column, option);
    CHECK_STR_EQ(tkc_result(tk), expected);
}

static void test_columns_and_rows(Tkc *tk, Calls *calls)
{
    MovelistTable *table = calls->table;
    const char *view = movelist_table_view(table);
    TKC(tk, view, "cget", "-columns");
    CHECK_STR_EQ(tkc_result(tk), "name properties input setup c m");
    TKC(tk, view, "cget", "-show");
    CHECK_STR_EQ(tkc_result(tk), "tree headings");
    TKC(tk, view, "cget", "-selectmode");
    CHECK_STR_EQ(tkc_result(tk), "browse");
    TKC(tk, view, "cget", "-height");
    CHECK_STR_EQ(tkc_result(tk), "14");
    expect_identified_column(tk, view, "#0", "-width", "150");
    expect_identified_column(tk, view, "#0", "-minwidth", "90");
    expect_identified_column(tk, view, "#0", "-stretch", "0");
    for (size_t i = 0; i < 6; i++) {
        const MlColumn *column = &ML_COLUMNS[i];
        char width[16];
        snprintf(width, sizeof width, "%d", column->width);
        CHECK(ml_column(column->id) == column);
        expect_identified_column(tk, view, column->id, "-width", width);
        expect_identified_column(tk, view, column->id, "-minwidth", "50");
        expect_identified_column(tk, view, column->id, "-stretch", column->stretch ? "1" : "0");
        expect_identified_column(tk, view, column->id, "-anchor", "w");
        TKC(tk, view, "heading", column->id, "-text");
        CHECK_STR_EQ(tkc_result(tk), column->heading);
    }
    CHECK(!ml_column("not a column"));

    movelist_table_set_rows(table, rows, 3);
    TKC(tk, view, "children", "");
    CHECK_STR_EQ(tkc_result(tk), "sec0 sec1");
    TKC(tk, view, "item", "sec0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "1");
    TKC(tk, view, "children", "sec0");
    CHECK_STR_EQ(tkc_result(tk), "row0 row2");
    TKC(tk, view, "children", "sec1");
    CHECK_STR_EQ(tkc_result(tk), "row1");
    TKC(tk, view, "item", "row1", "-values");
    CHECK_STR_EQ(tkc_result(tk), "Shot {} 236P far {} {}");
    const MlRow *b = movelist_table_row(table, "row1");
    CHECK(b != rows + 1);
    if (b)
        CHECK_STR_EQ(b->values[5], "");
    CHECK_STR_EQ(movelist_table_row_iid(table, "c"), "row2");
    CHECK(!movelist_table_row(table, "row00"));

    movelist_table_select_key(table, "b", false);
    tkc_update(tk);
    CHECK_INT_EQ(calls->picks, 0);
    CHECK_STR_EQ(movelist_table_selected_key(table), "b");
    TKC(tk, view, "item", "sec0", "-open", "0");
    MlRow revised[] = { rows[0], rows[1], rows[2] };
    char changed[] = "Altered";
    revised[1].values[0] = changed;
    movelist_table_set_rows(table, revised, 3);
    changed[0] = 'Z';
    TKC(tk, view, "item", "row1", "-values");
    CHECK_STR_EQ(tkc_result(tk), "Altered {} 236P far {} {}");
    TKC(tk, view, "item", "sec0", "-open");
    CHECK_STR_EQ(tkc_result(tk), "0");
    CHECK_STR_EQ(movelist_table_selected_key(table), "b");

    const MlRow reordered[] = { rows[1], rows[0], rows[2] };
    movelist_table_set_rows(table, reordered, 3);
    CHECK_STR_EQ(movelist_table_row_iid(table, "b"), "row0");
    CHECK_STR_EQ(movelist_table_selected_key(table), "b");
    tkc_update(tk);
    CHECK_INT_EQ(calls->picks, 0);

    TKC(tk, view, "selection", "set", "row1");
    tkc_update(tk);
    CHECK_INT_EQ(calls->picks, 1);
    CHECK_STR_EQ(calls->key, "a");
    movelist_table_pick(table, "b");
    tkc_update(tk);
    CHECK_INT_EQ(calls->picks, 2);
    CHECK_STR_EQ(calls->key, "b");
    movelist_table_pick(table, "unknown");
    CHECK_STR_EQ(movelist_table_selected_key(table), "b");
    movelist_table_select_key(table, NULL, false);
    CHECK_STR_EQ(movelist_table_selected_key(table), NULL);
    movelist_table_set_rows(table, NULL, 0);
    TKC(tk, view, "children", "");
    CHECK_STR_EQ(tkc_result(tk), "");
    movelist_table_set_rows(table, rows, 3);
}

static void test_click(Tkc *tk, MovelistTable *table)
{
    const char *view = movelist_table_view(table);
    /* A withdrawn tree may have no cell at these coordinates. Tk must still accept the hit-test command. */
    TKC(tk, "bind", view, "<Button-1>");
    StrList binding = tkc_result_list(tk);
    CHECK(binding.n > 0);
    if (binding.n)
        TKC(tk, binding.v[0], view, "300", "50");
    strlist_free(&binding);
}

static void test_edits(Tkc *tk, Calls *calls)
{
    MovelistTable *table = calls->table;
    const char *view = movelist_table_view(table);
    movelist_table_select_key(table, "b", false);
    key_event_send(tk, view, "<Return>");
    expect_edit(table, "row1", "name");
    movelist_table_cancel_edit(table);
    key_event_check_keypad_enter(tk, view);
    expect_edit(table, "row1", "name");
    movelist_table_cancel_edit(table);
    key_event_send(tk, view, "<F2>");
    expect_edit(table, "row1", "name");
    movelist_table_cancel_edit(table);

    CHECK(!movelist_table_begin_edit(table, "missing", "name"));
    CHECK(!movelist_table_begin_edit(table, "row0", "missing"));
    CHECK_INT_EQ(calls->blocked, 0);
    CHECK(!movelist_table_begin_edit(table, "row0", "c"));
    CHECK(!movelist_table_begin_edit(table, "row2", "properties"));
    CHECK_INT_EQ(calls->blocked, 2);
    CHECK_STR_EQ(calls->key, "c");
    CHECK_STR_EQ(calls->column, "properties");

    key_event_send(tk, view, "<F2>");
    expect_edit(table, "row1", "properties");
    movelist_table_cancel_edit(table);

    CHECK(movelist_table_begin_edit(table, "row1", "input"));
    const char *entry = movelist_table_editor(table);
    if (entry) {
        TKC(tk, view, "bbox", "row1", "input");
        if (!*tkc_result(tk)) {
            TKC(tk, view, "identify", "region", "50", "20");
            CHECK(strcmp(tkc_result(tk), "cell") != 0);
            TKC(tk, "place", "info", entry);
            CHECK(strstr(tkc_result(tk), "-width 120"));
            CHECK(strstr(tkc_result(tk), "-height 22"));
        }
        TKC(tk, entry, "selection", "present");
        CHECK_STR_EQ(tkc_result(tk), "1");
        TKC(tk, entry, "index", "sel.last");
        CHECK_STR_EQ(tkc_result(tk), "4");
    }
    CHECK_STR_EQ(movelist_table_entry_text(table), "236P");
    movelist_table_set_entry_text(table, "236 + P {x} $y");
    movelist_table_commit_edit(table);
    CHECK_INT_EQ(calls->edits, 1);
    CHECK_STR_EQ(calls->key, "b");
    CHECK_STR_EQ(calls->column, "input");
    CHECK_STR_EQ(calls->text, "236 + P {x} $y");
    CHECK(!movelist_table_editor(table));

    CHECK(movelist_table_begin_edit(table, "row1", "name"));
    movelist_table_commit_edit(table);
    CHECK_INT_EQ(calls->edits, 1);
    CHECK(movelist_table_begin_edit(table, "row1", "name"));
    movelist_table_set_entry_text(table, "cancelled");
    key_event_send(tk, movelist_table_editor(table), "<Escape>");
    CHECK(!movelist_table_editing(table, NULL, NULL));
    CHECK_INT_EQ(calls->edits, 1);

    CHECK(movelist_table_begin_edit(table, "row0", "input"));
    movelist_table_set_entry_text(table, "discarded");
    CHECK(movelist_table_begin_edit(table, "row1", "input"));
    CHECK_INT_EQ(calls->edits, 1);
    entry = movelist_table_editor(table);
    if (entry) {
        movelist_table_set_entry_text(table, "new");
        TKC(tk, "event", "generate", entry, "<FocusOut>");
        CHECK_INT_EQ(calls->edits, 2);
        CHECK(!movelist_table_editor(table));
    }

    CHECK(movelist_table_begin_edit(table, "row0", "name"));
    const char *order[] = { "properties", "input", "setup" };
    for (size_t i = 0; i < 3; i++) {
        key_event_send(tk, movelist_table_editor(table), "<Tab>");
        TKC(tk, "update", "idletasks");
        expect_edit(table, "row0", order[i]);
    }
    key_event_send(tk, movelist_table_editor(table), "<Tab>");
    TKC(tk, "update", "idletasks");
    CHECK(!movelist_table_editor(table));

    CHECK(movelist_table_begin_edit(table, "row2", "name"));
    key_event_send(tk, movelist_table_editor(table), "<Tab>");
    TKC(tk, "update", "idletasks");
    expect_edit(table, "row2", "input");
    movelist_table_cancel_edit(table);

    calls->replace_rows = 1;
    CHECK(movelist_table_begin_edit(table, "row0", "name"));
    movelist_table_set_entry_text(table, "reorder");
    key_event_send(tk, movelist_table_editor(table), "<Tab>");
    TKC(tk, "update", "idletasks");
    expect_edit(table, "row1", "properties");
    calls->replace_rows = 2;
    movelist_table_set_entry_text(table, "clear");
    key_event_send(tk, movelist_table_editor(table), "<Tab>");
    TKC(tk, "update", "idletasks");
    CHECK(!movelist_table_editor(table));
    CHECK_STR_EQ(movelist_table_selected_key(table), NULL);
    calls->replace_rows = 0;
}

static void test_movelist_table(void)
{
    char *error = NULL;
    Tkc *tk = key_event_open_tk(&error);
    CHECK_STR_EQ(error, NULL);
    free(error);
    if (!tk)
        return;
    tkc_set_error_handler(tk, record_error, NULL);
    Calls calls = { .tk = tk };
    MovelistTable *table = movelist_table_new(tk, ".", picked, edited, blocked, &calls);
    calls.table = table;
    TKC(tk, "update", "idletasks");
    test_columns_and_rows(tk, &calls);
    TKC(tk, "pack", movelist_table_path(table), "-fill", "both", "-expand", "1");
    TKC(tk, "wm", "deiconify", ".");
    tkc_update(tk);
    test_edits(tk, &calls);

    movelist_table_set_rows(table, rows, 3);
    test_click(tk, table);
    CHECK(movelist_table_begin_edit(table, "row0", "name"));
    const char *entry = movelist_table_editor(table);
    char *variable = NULL;
    if (entry) {
        TKC(tk, entry, "cget", "-textvariable");
        variable = util_xstrdup(tkc_result(tk));
    }
    tkc_destroy(tk, movelist_table_path(table));
    if (variable) {
        TKC(tk, "info", "exists", variable);
        CHECK_STR_EQ(tkc_result(tk), "0");
        free(variable);
    }
    table = movelist_table_new(tk, ".", picked, edited, blocked, &calls);
    calls.table = table;
    calls.destroy = true;
    const char *path = movelist_table_path(table);
    TKC(tk, "pack", path, "-fill", "both", "-expand", "1");
    tkc_update(tk);
    movelist_table_set_rows(table, rows, 3);
    CHECK(movelist_table_begin_edit(table, "row0", "name"));
    movelist_table_set_entry_text(table, "destroy");
    key_event_send(tk, movelist_table_editor(table), "<Tab>");
    TKC(tk, "update", "idletasks");
    TKC(tk, "winfo", "exists", path);
    CHECK_STR_EQ(tkc_result(tk), "0");
    tkc_free(tk);
}

/* A table made with its own columns, sortable: no tree column, top-level rows, a heading click sorts (numbers as
 * numbers before text, text bytewise, equal values in row order), a second click reverses, the heading shows which way,
 * set_rows keeps the order; a marked cell shows the bullet while its edit box opens with the plain value. */
static const MlColumn sort_columns[] = {
    {"row", "Row", 60, false, false},
    {"name", "Name", 120, true, false},
    {"damage", "Damage", 60, false, true},
};

static void children_are(Tkc *tk, const char *view, const char *want)
{
    TKC(tk, view, "children", "");
    CHECK_STR_EQ(tkc_result(tk), want);
}

static void click_heading(Tkc *tk, const char *view, const char *col)
{
    TKC(tk, view, "heading", col, "-command");
    char *script = util_xstrdup(tkc_result(tk));
    CHECK(*script != '\0');
    if (*script)
        TKC(tk, "eval", script);
    free(script);
}

static void test_sorting(void)
{
    char *error = NULL;
    Tkc *tk = key_event_open_tk(&error);
    CHECK_STR_EQ(error, NULL);
    free(error);
    if (!tk)
        return;
    tkc_set_error_handler(tk, record_error, NULL);
    Calls calls = { .tk = tk };
    const MlOptions opt = { .columns = sort_columns, .ncolumns = 3, .height = "6", .sortable = true };
    MovelistTable *table = movelist_table_new_with(tk, ".", &opt, picked, edited, blocked, &calls);
    calls.table = table;
    const char *view = movelist_table_view(table);
    TKC(tk, view, "cget", "-columns");
    CHECK_STR_EQ(tkc_result(tk), "row name damage");
    TKC(tk, view, "cget", "-show");
    CHECK_STR_EQ(tkc_result(tk), "headings");
    CHECK(movelist_table_column(table, "damage") != NULL);
    CHECK_INT_EQ(movelist_table_column_index(table, "damage"), 2);
    CHECK(!movelist_table_column(table, "input"));

    MlRow sorted[] = {
        { .key = "r0", .values = { "0x00", "Jab", "12" }, .editable = { false, false, true } },
        { .key = "r1", .values = { "0x01", "Strong", "9" }, .editable = { false, false, true } },
        { .key = "r2", .values = { "0x02", "", "100" }, .editable = { false, false, true }, .tag = "changed",
          .marked = { false, false, true } },
        { .key = "r3", .values = { "0x03", "Fierce", "none" }, .editable = { false, false, true } },
        { .key = "r4", .values = { "0x04", "Jab", "9" }, .editable = { false, false, true } },
    };
    movelist_table_set_rows(table, sorted, 5);
    children_are(tk, view, "row0 row1 row2 row3 row4");
    TKC(tk, view, "item", "row2", "-values");
    CHECK_STR_EQ(tkc_result(tk), "0x02 {} {" ML_MARK "100}");
    TKC(tk, view, "item", "row2", "-tags");
    CHECK_STR_EQ(tkc_result(tk), "changed");
    TKC(tk, view, "item", "row1", "-tags");
    CHECK_STR_EQ(tkc_result(tk), "");

    click_heading(tk, view, "damage");
    children_are(tk, view, "row1 row4 row0 row2 row3"); /* 9 9 12 100, then the text */
    bool descending = true;
    CHECK_STR_EQ(movelist_table_sort_column(table, &descending), "damage");
    CHECK(!descending);
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage \xe2\x96\xb2");
    TKC(tk, view, "heading", "name", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Name");
    click_heading(tk, view, "damage");
    children_are(tk, view, "row3 row2 row0 row1 row4"); /* reversed, equal values still in row order */
    CHECK_STR_EQ(movelist_table_sort_column(table, &descending), "damage");
    CHECK(descending);
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage \xe2\x96\xbc");
    click_heading(tk, view, "name");
    children_are(tk, view, "row2 row3 row0 row4 row1"); /* "" Fierce Jab Jab Strong */
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage");
    click_heading(tk, view, "row");
    children_are(tk, view, "row0 row1 row2 row3 row4"); /* 0x.. read as numbers */
    click_heading(tk, view, "row");
    children_are(tk, view, "row4 row3 row2 row1 row0");

    /* set_rows keeps the sort: a changed value moves its row, a full rebuild is sorted again */
    movelist_table_sort(table, "damage", false);
    sorted[3].values[2] = "1";
    movelist_table_set_rows(table, sorted, 5);
    children_are(tk, view, "row3 row1 row4 row0 row2");
    movelist_table_set_rows(table, sorted, 4);
    children_are(tk, view, "row3 row1 row0 row2");
    movelist_table_sort(table, NULL, false);
    CHECK_STR_EQ(movelist_table_sort_column(table, NULL), NULL);
    children_are(tk, view, "row0 row1 row2 row3");
    TKC(tk, view, "heading", "damage", "-text");
    CHECK_STR_EQ(tkc_result(tk), "Damage");

    /* the edit box opens with the plain value of a marked cell; a read-only column is blocked */
    TKC(tk, "pack", movelist_table_path(table), "-fill", "both", "-expand", "1");
    tkc_update(tk);
    CHECK(movelist_table_begin_edit(table, "row2", "damage"));
    CHECK_STR_EQ(movelist_table_entry_text(table), "100");
    movelist_table_cancel_edit(table);
    CHECK(!movelist_table_begin_edit(table, "row2", "name"));
    CHECK_INT_EQ(calls.blocked, 1);
    CHECK_STR_EQ(calls.column, "name");
    tkc_free(tk);
}

static void test_tables(void)
{
    test_movelist_table();
    test_sorting();
}

void suite_movelist_table(void)
{
    key_event_suite(test_tables);
}
