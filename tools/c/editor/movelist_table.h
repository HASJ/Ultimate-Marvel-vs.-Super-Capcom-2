/* MovelistTable: a ttk::treeview of rows with in-cell editing (Enter, F2 or a double click edits, Tab moves on to the
 * row's next editable cell, Escape cancels, a lost focus commits). The columns are a parameter (MlOptions): the
 * Movelist workspace uses ML_COLUMNS with its rows under section rows and the page input in the tree column; the
 * Tables workspace's attack rows use their own columns, no tree column and no sections, and turn on sorting (a click
 * on a heading sorts the rows by that column, numbers as numbers and text as text; a second click reverses; the
 * heading shows the direction with a triangle) and several selected rows (multiselect: Ctrl+click adds or takes away a
 * row, Shift+click a run of rows, Tk's own bindings of an "extended" treeview; movelist_table_select_all; the row of the
 * last click is the selected row, and a cell edit keeps the selection). A cell can be marked (shown with a leading bullet, while the edit box
 * opens with the plain value) and a row can carry a treeview tag. */
#ifndef MVC2EDITOR_MOVELIST_TABLE_H
#define MVC2EDITOR_MOVELIST_TABLE_H

#include "tkc.h"

enum { ML_MAX_COLUMNS = 40 };                 /* the most columns a table can have */
#define ML_MARK "\xe2\x80\xa2 "               /* U+2022 and a space: what a marked cell shows before its value */

typedef struct { const char *id, *heading; int width; bool stretch, editable; } MlColumn;
extern const MlColumn ML_COLUMNS[6];          /* COLUMNS: name, properties, input, setup, c, m */
const MlColumn *ml_column(const char *id);    /* COLUMNS_BY_ID.get: NULL when unknown */
typedef struct {                              /* MlRow; the table copies what it is given */
    const char *key, *section, *page_input;   /* section NULL: a top-level row */
    const char *values[ML_MAX_COLUMNS];       /* by the table's columns; NULL is "" */
    bool editable[ML_MAX_COLUMNS];
    bool marked[ML_MAX_COLUMNS];              /* shown as ML_MARK and the value */
    const char *tag;                          /* a treeview tag of the row; NULL: none */
    void *ref;                                /* the caller's (the editor's move) */
} MlRow;
typedef struct {
    const MlColumn *columns;                  /* NULL: ML_COLUMNS */
    size_t ncolumns;                          /* at most ML_MAX_COLUMNS */
    const char *tree_heading;                 /* NULL: no tree column ("-show headings") */
    const char *height;                       /* the rows shown; NULL: "14" */
    bool sortable;                            /* a heading click sorts */
    bool hscroll;                             /* a horizontal scrollbar under the rows */
    bool multiselect;                         /* several rows can be selected (Ctrl+click, Shift+click) */
} MlOptions;
typedef struct MovelistTable MovelistTable;
typedef void (*MlPickFn)(void *ctx, const MlRow *row);
typedef void (*MlEditFn)(void *ctx, const MlRow *row, const char *col, const char *text);
typedef void (*MlBlockedFn)(void *ctx, const MlRow *row, const char *col);
/* MovelistTable(parent, on_pick, on_edit, on_blocked) with ML_COLUMNS and the "Input" tree column; on_blocked NULL
 * allowed. Not managed. */
MovelistTable *movelist_table_new(Tkc *tk, const char *parent, MlPickFn on_pick, MlEditFn on_edit,
                                  MlBlockedFn on_blocked, void *ctx);
/* The same with the columns of opt (copied, but the MlColumn strings are borrowed: keep them alive). */
MovelistTable *movelist_table_new_with(Tkc *tk, const char *parent, const MlOptions *opt, MlPickFn on_pick,
                                       MlEditFn on_edit, MlBlockedFn on_blocked, void *ctx);
const char *movelist_table_path(const MovelistTable *t);
const char *movelist_table_view(const MovelistTable *t);                      /* the ttk::treeview */
const MlColumn *movelist_table_column(const MovelistTable *t, const char *id); /* NULL when unknown */
size_t movelist_table_column_index(const MovelistTable *t, const char *id);   /* SIZE_MAX when unknown */
void movelist_table_set_rows(MovelistTable *t, const MlRow *rows, size_t n);
/* Borrowed rows, keys and iids last until set_rows or destruction. */
const MlRow *movelist_table_row(const MovelistTable *t, const char *iid);     /* rows[iid]; NULL */
const char *movelist_table_row_iid(const MovelistTable *t, const char *key);  /* NULL */
/* The selected row: the only one, or of several the one with the focus (the last clicked), else the first; NULL. */
const char *movelist_table_selected_key(MovelistTable *t);
/* The row alone becomes the selection (key NULL: no selection). */
void movelist_table_select_key(MovelistTable *t, const char *key, bool scroll);
/* A multiselect table: the keys of every selected row, in row order (not the sorted order), appended to out (the caller
 * frees it); their count. */
size_t movelist_table_selected_keys(MovelistTable *t, StrList *out);
size_t movelist_table_selected_count(MovelistTable *t);
/* The rows of keys (unknown keys skipped; one row on a table without multiselect) and the row of focus become the
 * selection, focus the selected row (NULL: the first of keys). No pick is notified. */
void movelist_table_select_keys(MovelistTable *t, const StrList *keys, const char *focus, bool scroll);
/* Every row selected (Ctrl+A on the attack rows, bound by the editor); the selected row keeps the focus. */
void movelist_table_select_all(MovelistTable *t);
/* The column of the last click or cell edit (the first column before any); its id. */
const char *movelist_table_current_column(const MovelistTable *t);
/* A right click at the view's (x, y): the row there gets the focus, keeping a selection of several it belongs to, else
 * it becomes the selection alone; the column under x becomes the current column; the pick is notified. The row's key,
 * or NULL where there is no row. */
const char *movelist_table_point(MovelistTable *t, int x, int y);
void movelist_table_pick(MovelistTable *t, const char *key);
bool movelist_table_begin_edit(MovelistTable *t, const char *iid, const char *col);
bool movelist_table_editing(const MovelistTable *t, const char **iid, const char **col); /* the property editing */
const char *movelist_table_editor(const MovelistTable *t);                    /* _editor: the entry's path; NULL */
const char *movelist_table_entry_text(MovelistTable *t);
void movelist_table_set_entry_text(MovelistTable *t, const char *text);
void movelist_table_cancel_edit(MovelistTable *t);
void movelist_table_commit_edit(MovelistTable *t);
/* Sorting (a sortable table; set_rows keeps the order): by the column id, descending or not; NULL: row order. What a
 * heading click does: the same column again reverses, another column sorts ascending. Numbers (the whole value reads as
 * a number, hex with 0x too) come before text and compare as numbers; text compares bytewise; equal values keep row
 * order. An unknown id is row order. */
void movelist_table_sort(MovelistTable *t, const char *col, bool descending);
void movelist_table_heading_click(MovelistTable *t, const char *col);
const char *movelist_table_sort_column(const MovelistTable *t, bool *descending); /* NULL: row order */

#endif
