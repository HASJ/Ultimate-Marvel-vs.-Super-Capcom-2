/* MovelistTable: see movelist_table.h. The Movelist workspace's table (ML_COLUMNS, section rows, the page input in the
 * tree column) and the Tables workspace's attack rows (their own columns, sortable) are this one widget. */
#include "movelist_table.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const MlColumn ML_COLUMNS[6] = {
    {"name",       "Name",          190, true,  true},
    {"properties", "Properties",    230, true,  true},
    {"input",      "Measure input", 110, false, true},
    {"setup",      "Setup",         150, false, true},
    {"c",          "[C] st/act/rec", 110, false, false},
    {"m",          "[M]",            90, false, false},
};

enum { ML_COLUMN_COUNT = sizeof ML_COLUMNS / sizeof ML_COLUMNS[0] };

#define ARROW_UP " \xe2\x96\xb2"   /* U+25B2 */
#define ARROW_DOWN " \xe2\x96\xbc" /* U+25BC */

typedef struct {
    MlRow row;
    char iid[24];
    char parent[24]; /* the section row's iid, or "" */
} TableRow;

typedef struct {
    const char *path, *var;
    char *original;
    char iid[24];
    const MlColumn *column;
} CellEdit;

typedef struct {
    struct MovelistTable *t;
    size_t column;
} Heading;

struct MovelistTable {
    Tkc *tk;
    const char *path, *view, *scrollbar;
    MlPickFn on_pick;
    MlEditFn on_edit;
    MlBlockedFn on_blocked;
    void *ctx;
    MlColumn columns[ML_MAX_COLUMNS];
    size_t ncolumns;
    bool sortable;
    bool multi; /* extended selection */
    Heading headings[ML_MAX_COLUMNS];
    const MlColumn *sort_column; /* NULL: row order */
    bool sort_descending;
    TableRow *rows;
    size_t nrows, seen_selection;
    const MlColumn *column;
    CellEdit edit;
    TkcTimer *advance;
    char *advance_key;
    const MlColumn *advance_column;
    size_t holds;
    bool destroyed;
};

const MlColumn *ml_column(const char *id)
{
    if (id)
        for (size_t i = 0; i < ML_COLUMN_COUNT; ++i)
            if (!strcmp(ML_COLUMNS[i].id, id))
                return &ML_COLUMNS[i];
    return NULL;
}

const MlColumn *movelist_table_column(const MovelistTable *t, const char *id)
{
    size_t i = movelist_table_column_index(t, id);
    return i == SIZE_MAX ? NULL : &t->columns[i];
}

size_t movelist_table_column_index(const MovelistTable *t, const char *id)
{
    if (id)
        for (size_t i = 0; i < t->ncolumns; ++i)
            if (!strcmp(t->columns[i].id, id))
                return i;
    return SIZE_MAX;
}

static MlRow copy_row(const MlRow *row, size_t ncolumns)
{
    MlRow copy = *row;
    copy.key = util_xstrdup(row->key);
    copy.section = row->section ? util_xstrdup(row->section) : NULL;
    copy.page_input = util_xstrdup(row->page_input ? row->page_input : "");
    copy.tag = row->tag ? util_xstrdup(row->tag) : NULL;
    for (size_t i = 0; i < ML_MAX_COLUMNS; ++i)
        copy.values[i] = i < ncolumns ? util_xstrdup(row->values[i] ? row->values[i] : "") : NULL;
    return copy;
}

static void free_row(MlRow *row)
{
    free((char *)row->key);
    free((char *)row->section);
    free((char *)row->page_input);
    free((char *)row->tag);
    for (size_t i = 0; i < ML_MAX_COLUMNS; ++i)
        free((char *)row->values[i]);
}

static void free_rows(TableRow *rows, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        free_row(&rows[i].row);
    free(rows);
}

/* What the row shows in its cells (marked cells with ML_MARK), as a Tcl list; malloc'ed. */
static char *shown_values(const MovelistTable *t, const MlRow *row)
{
    char *marked[ML_MAX_COLUMNS] = {0};
    const char *shown[ML_MAX_COLUMNS];
    for (size_t i = 0; i < t->ncolumns; ++i) {
        shown[i] = row->values[i];
        if (row->marked[i]) {
            size_t n = strlen(ML_MARK) + strlen(row->values[i]) + 1;
            marked[i] = util_xmalloc(n);
            snprintf(marked[i], n, "%s%s", ML_MARK, row->values[i]);
            shown[i] = marked[i];
        }
    }
    char *list = tkc_list(shown, t->ncolumns);
    for (size_t i = 0; i < t->ncolumns; ++i)
        free(marked[i]);
    return list;
}

static bool same_shown(const MovelistTable *t, const MlRow *a, const MlRow *b)
{
    if (strcmp(a->page_input, b->page_input) || strcmp(a->tag ? a->tag : "", b->tag ? b->tag : ""))
        return false;
    for (size_t i = 0; i < t->ncolumns; ++i)
        if (a->marked[i] != b->marked[i] || strcmp(a->values[i], b->values[i]))
            return false;
    return true;
}

static size_t row_index(const MovelistTable *t, const char *iid)
{
    if (!iid || strncmp(iid, "row", 3) || iid[3] < '0' || iid[3] > '9')
        return SIZE_MAX;
    size_t i = strtoul(iid + 3, NULL, 10);
    return i < t->nrows && !strcmp(t->rows[i].iid, iid) ? i : SIZE_MAX;
}

/* The selected items of the treeview (section rows included), as Tk lists them. */
static StrList selected_iids(MovelistTable *t)
{
    TKC(t->tk, t->view, "selection");
    return tkc_result_list(t->tk);
}

static bool has_iid(const StrList *list, const char *iid)
{
    for (size_t i = 0; iid && i < list->n; ++i)
        if (!strcmp(list->v[i], iid))
            return true;
    return false;
}

/* The selected row: the only one, or of several the row with the focus (the last one clicked), else the first. */
static size_t selection(MovelistTable *t)
{
    StrList sel = selected_iids(t);
    size_t index = SIZE_MAX;
    if (sel.n == 1) {
        index = row_index(t, sel.v[0]);
    } else if (sel.n > 1) {
        TKC(t->tk, t->view, "focus");
        if (has_iid(&sel, tkc_result(t->tk)))
            index = row_index(t, tkc_result(t->tk));
        for (size_t i = 0; i < sel.n && index == SIZE_MAX; ++i)
            index = row_index(t, sel.v[i]);
    }
    strlist_free(&sel);
    return index;
}

static size_t selected_count(MovelistTable *t)
{
    StrList sel = selected_iids(t);
    size_t n = 0;
    for (size_t i = 0; i < sel.n; ++i)
        n += row_index(t, sel.v[i]) != SIZE_MAX;
    strlist_free(&sel);
    return n;
}

/* The row alone becomes the selection, with the focus (SIZE_MAX: none). */
static void set_selection(MovelistTable *t, size_t index, bool scroll, bool notify)
{
    if (!notify)
        t->seen_selection = index;
    const char *iid = index < t->nrows ? t->rows[index].iid : "";
    if (selection(t) != index || index == SIZE_MAX || selected_count(t) > 1)
        TKC(t->tk, t->view, "selection", "set", iid);
    if (*iid)
        TKC(t->tk, t->view, "focus", iid);
    if (*iid && scroll)
        TKC(t->tk, t->view, "see", iid);
}

/* The row gets the focus (and so becomes the selected row) while the selection is kept: a row of a selection of
 * several. Another row becomes the selection alone. */
static void focus_row(MovelistTable *t, size_t index, bool scroll, bool notify)
{
    StrList sel = selected_iids(t);
    bool kept = index < t->nrows && sel.n > 1 && has_iid(&sel, t->rows[index].iid);
    strlist_free(&sel);
    if (!kept) {
        set_selection(t, index, scroll, notify);
        return;
    }
    if (!notify)
        t->seen_selection = index;
    TKC(t->tk, t->view, "focus", t->rows[index].iid);
    if (scroll)
        TKC(t->tk, t->view, "see", t->rows[index].iid);
}

static void notify_pick(MovelistTable *t, size_t i)
{
    if (!t->on_pick || i >= t->nrows)
        return;
    MlRow copy = copy_row(&t->rows[i].row, t->ncolumns);
    t->on_pick(t->ctx, &copy);
    free_row(&copy);
}

static bool on_select(void *ctx, const TkcEvent *event)
{
    (void)event;
    MovelistTable *t = ctx;
    size_t index = selection(t);
    /* Tk queues selection events, so compare against the last acknowledged selection. */
    if (t->seen_selection != index) {
        t->seen_selection = index;
        notify_pick(t, index);
    }
    return false;
}

static bool is_editable(const MovelistTable *t, const MlRow *row, const MlColumn *column)
{
    return column->editable && row->editable[column - t->columns];
}

/* The first editable column, else the first. */
static const MlColumn *first_editable(const MovelistTable *t)
{
    for (size_t i = 0; i < t->ncolumns; ++i)
        if (t->columns[i].editable)
            return &t->columns[i];
    return &t->columns[0];
}

static const MlColumn *column_at(MovelistTable *t, int x)
{
    char xs[16];
    snprintf(xs, sizeof xs, "%d", x);
    TKC(t->tk, t->view, "identify", "column", xs, "0");
    const char *id = tkc_result(t->tk);
    if (id[0] != '#' || id[1] < '1' || id[1] > '9')
        return NULL;
    char *end = NULL;
    unsigned long n = strtoul(id + 1, &end, 10);
    return !*end && n >= 1 && n <= t->ncolumns ? &t->columns[n - 1] : NULL;
}

static bool on_click(void *ctx, const TkcEvent *event)
{
    MovelistTable *t = ctx;
    const MlColumn *column = column_at(t, event->x);
    if (column)
        t->column = column;
    return false;
}

static bool on_double(void *ctx, const TkcEvent *event)
{
    MovelistTable *t = ctx;
    char xs[16], ys[16];
    snprintf(xs, sizeof xs, "%d", event->x);
    snprintf(ys, sizeof ys, "%d", event->y);
    TKC(t->tk, t->view, "identify", "region", xs, ys);
    if (strcmp(tkc_result(t->tk), "cell"))
        return false;
    const MlColumn *column = column_at(t, event->x);
    TKC(t->tk, t->view, "identify", "row", "0", ys);
    size_t i = row_index(t, tkc_result(t->tk));
    if (!column || i == SIZE_MAX)
        return false;
    movelist_table_begin_edit(t, t->rows[i].iid, column->id);
    return true;
}

static bool on_enter(void *ctx, const TkcEvent *event)
{
    (void)event;
    MovelistTable *t = ctx;
    size_t i = selection(t);
    if (i != SIZE_MAX)
        movelist_table_begin_edit(t, t->rows[i].iid, t->column->editable ? t->column->id : first_editable(t)->id);
    return true;
}

static void scroll_view(void *ctx, int argc, const char *const *args)
{
    MovelistTable *t = ctx;
    const char *words[5] = { t->view, "yview" };
    if (argc < 0 || argc > 3)
        util_die("tk: unexpected treeview scroll arguments");
    for (int i = 0; i < argc; ++i)
        words[i + 2] = args[i];
    if (!tkc_try_v(t->tk, words, (size_t)argc + 2))
        util_die("tk: %s", tkc_error(t->tk));
}

static void set_scrollbar(void *ctx, int argc, const char *const *args)
{
    MovelistTable *t = ctx;
    if (argc != 2)
        util_die("tk: unexpected scrollbar range");
    TKC(t->tk, t->scrollbar, "set", args[0], args[1]);
}

static void clear_advance(MovelistTable *t)
{
    tkc_after_cancel(t->tk, &t->advance);
    free(t->advance_key);
    t->advance_key = NULL;
}

static void entry_destroyed(void *ctx)
{
    MovelistTable *t = ctx;
    CellEdit edit = t->edit;
    t->edit = (CellEdit){0};
    if (edit.var)
        tkc_var_drop(t->tk, edit.var);
    free(edit.original);
}

static void table_destroyed(void *ctx)
{
    MovelistTable *t = ctx;
    t->destroyed = true;
    clear_advance(t);
    free_rows(t->rows, t->nrows);
    t->rows = NULL;
    t->nrows = 0;
    if (!t->holds)
        free(t);
}

/* Keep the table allocation alive across idle work and callbacks that can destroy its window. */
static bool release(MovelistTable *t)
{
    --t->holds;
    bool alive = !t->destroyed;
    if (!alive && !t->holds)
        free(t);
    return alive;
}

/* ---- sorting ---- */

/* The value as a number: the whole text (spaces around allowed) reads as one, hex with 0x too; nan is text. */
static bool number_of(const char *text, double *out)
{
    char *end = NULL;
    double v = strtod(text, &end);
    if (end == text || isnan(v))
        return false;
    while (*end == ' ')
        ++end;
    if (*end)
        return false;
    *out = v;
    return true;
}

static const MovelistTable *sorting; /* qsort has no context argument; sorting does not nest */

static int compare_rows(const void *pa, const void *pb)
{
    size_t a = *(const size_t *)pa, b = *(const size_t *)pb;
    const MovelistTable *t = sorting;
    size_t c = (size_t)(t->sort_column - t->columns);
    const char *va = t->rows[a].row.values[c], *vb = t->rows[b].row.values[c];
    double na, nb;
    bool ia = number_of(va, &na), ib = number_of(vb, &nb);
    int order = ia && ib ? (na < nb ? -1 : na > nb) : ia != ib ? (ia ? -1 : 1) : strcmp(va, vb);
    if (order > 0)
        order = 1;
    else if (order < 0)
        order = -1;
    if (t->sort_descending)
        order = -order;
    return order ? order : (a < b ? -1 : a > b);
}

static void show_headings(MovelistTable *t)
{
    for (size_t i = 0; i < t->ncolumns; ++i) {
        const MlColumn *column = &t->columns[i];
        StrBuf text;
        sb_init(&text);
        sb_puts(&text, column->heading);
        if (column == t->sort_column)
            sb_puts(&text, t->sort_descending ? ARROW_DOWN : ARROW_UP);
        TKC(t->tk, t->view, "heading", column->id, "-text", text.s);
        sb_free(&text);
    }
}

/* Puts the rows in the sort's order (row order without one) under their parents. */
static void apply_order(MovelistTable *t)
{
    if (!t->sortable || !t->nrows)
        return;
    size_t *order = util_xcalloc(t->nrows, sizeof *order);
    for (size_t i = 0; i < t->nrows; ++i)
        order[i] = i;
    if (t->sort_column) {
        sorting = t;
        qsort(order, t->nrows, sizeof *order, compare_rows);
        sorting = NULL;
    }
    StrMap places = {0};
    smap_init(&places);
    for (size_t i = 0; i < t->nrows; ++i) {
        const TableRow *row = &t->rows[order[i]];
        SmapVal at = smap_val_i(0);
        smap_get(&places, row->parent, &at);
        char index[24];
        snprintf(index, sizeof index, "%lld", (long long)at.i);
        TKC(t->tk, t->view, "move", row->iid, row->parent, index);
        smap_set(&places, row->parent, smap_val_i(at.i + 1));
    }
    smap_free(&places);
    free(order);
}

void movelist_table_sort(MovelistTable *t, const char *col, bool descending)
{
    t->sort_column = movelist_table_column(t, col);
    t->sort_descending = t->sort_column && descending;
    show_headings(t);
    apply_order(t);
}

void movelist_table_heading_click(MovelistTable *t, const char *col)
{
    const MlColumn *column = movelist_table_column(t, col);
    if (!t->sortable || !column)
        return;
    movelist_table_sort(t, col, column == t->sort_column && !t->sort_descending);
}

const char *movelist_table_sort_column(const MovelistTable *t, bool *descending)
{
    if (descending)
        *descending = t->sort_descending;
    return t->sort_column ? t->sort_column->id : NULL;
}

static void on_heading(void *ctx)
{
    Heading *h = ctx;
    movelist_table_cancel_edit(h->t);
    if (!h->t->destroyed)
        movelist_table_heading_click(h->t, h->t->columns[h->column].id);
}

/* ---- the table ---- */

MovelistTable *movelist_table_new(Tkc *tk, const char *parent, MlPickFn on_pick, MlEditFn on_edit,
                                  MlBlockedFn on_blocked, void *ctx)
{
    const MlOptions opt = { .columns = ML_COLUMNS, .ncolumns = ML_COLUMN_COUNT, .tree_heading = "Input" };
    return movelist_table_new_with(tk, parent, &opt, on_pick, on_edit, on_blocked, ctx);
}

MovelistTable *movelist_table_new_with(Tkc *tk, const char *parent, const MlOptions *opt, MlPickFn on_pick,
                                       MlEditFn on_edit, MlBlockedFn on_blocked, void *ctx)
{
    MovelistTable *t = util_xcalloc(1, sizeof *t);
    t->tk = tk;
    t->on_pick = on_pick;
    t->on_edit = on_edit;
    t->on_blocked = on_blocked;
    t->ctx = ctx;
    const MlColumn *columns = opt->columns ? opt->columns : ML_COLUMNS;
    t->ncolumns = opt->columns ? opt->ncolumns : ML_COLUMN_COUNT;
    if (!t->ncolumns || t->ncolumns > ML_MAX_COLUMNS)
        util_die("movelist_table: %zu columns (1 to %d)", t->ncolumns, (int)ML_MAX_COLUMNS);
    memcpy(t->columns, columns, t->ncolumns * sizeof *columns);
    t->sortable = opt->sortable;
    t->multi = opt->multiselect;
    t->column = &t->columns[0];
    t->seen_selection = SIZE_MAX;
    t->path = tkc_widget(tk, "ttk::frame", parent, "movelist", NULL);

    const char *ids[ML_MAX_COLUMNS];
    for (size_t i = 0; i < t->ncolumns; ++i)
        ids[i] = t->columns[i].id;
    char *list = tkc_list(ids, t->ncolumns);
    t->view = TKW(tk, "ttk::treeview", t->path, "view", "-columns", list,
                  "-show", opt->tree_heading ? "tree headings" : "headings", "-selectmode", t->multi ? "extended" : "browse",
                  "-height", opt->height ? opt->height : "14");
    free(list);
    if (opt->tree_heading) {
        TKC(tk, t->view, "heading", "#0", "-text", opt->tree_heading);
        TKC(tk, t->view, "column", "#0", "-width", "150", "-minwidth", "90", "-stretch", "0");
    }
    for (size_t i = 0; i < t->ncolumns; ++i) {
        const MlColumn *column = &t->columns[i];
        char width[16];
        snprintf(width, sizeof width, "%d", column->width);
        TKC(tk, t->view, "heading", column->id, "-text", column->heading);
        TKC(tk, t->view, "column", column->id, "-width", width,
            "-minwidth", "50", "-stretch", column->stretch ? "1" : "0", "-anchor", "w");
        if (t->sortable) {
            t->headings[i] = (Heading){ t, i };
            TKC(tk, t->view, "heading", column->id, "-command", tkc_command(tk, t->path, on_heading, &t->headings[i]));
        }
    }
    const char *scroll = tkc_command_args(tk, t->path, scroll_view, t);
    t->scrollbar = TKW(tk, "ttk::scrollbar", t->path, "scroll", "-orient", "vertical", "-command", scroll);
    const char *range = tkc_command_args(tk, t->path, set_scrollbar, t);
    TKC(tk, t->view, "configure", "-yscrollcommand", range);
    if (opt->hscroll) {
        const char *xview[] = { t->view, "xview" };
        char *xcmd = tkc_list(xview, 2);
        const char *hbar = TKW(tk, "ttk::scrollbar", t->path, "hscroll", "-orient", "horizontal", "-command", xcmd);
        free(xcmd);
        const char *xset[] = { hbar, "set" };
        char *xrange = tkc_list(xset, 2);
        TKC(tk, t->view, "configure", "-xscrollcommand", xrange);
        free(xrange);
        TKC(tk, "pack", hbar, "-side", "bottom", "-fill", "x");
    }
    TKC(tk, "pack", t->view, "-side", "left", "-fill", "both", "-expand", "1");
    TKC(tk, "pack", t->scrollbar, "-side", "right", "-fill", "y");

    tkc_bind(tk, t->view, "<<TreeviewSelect>>", false, on_select, t);
    tkc_bind(tk, t->view, "<Double-1>", false, on_double, t);
    tkc_bind(tk, t->view, "<Button-1>", true, on_click, t);
    tkc_bind(tk, t->view, "<Return>", false, on_enter, t);
    tkc_bind(tk, t->view, "<KP_Enter>", false, on_enter, t);
    tkc_bind(tk, t->view, "<F2>", false, on_enter, t);
    tkc_on_destroy(tk, t->path, table_destroyed, t);
    return t;
}

const char *movelist_table_path(const MovelistTable *t)
{
    return t->path;
}

const char *movelist_table_view(const MovelistTable *t)
{
    return t->view;
}

void movelist_table_set_rows(MovelistTable *t, const MlRow *rows, size_t n)
{
    movelist_table_cancel_edit(t);
    bool update = n && n == t->nrows;
    TableRow *replacement = n ? util_xcalloc(n, sizeof *replacement) : NULL;
    for (size_t i = 0; i < n; ++i) {
        if (update && strcmp(rows[i].key, t->rows[i].row.key))
            update = false;
        replacement[i].row = copy_row(&rows[i], t->ncolumns);
        snprintf(replacement[i].iid, sizeof replacement[i].iid, "row%zu", i);
    }

    Tkc *tk = t->tk;
    char *selected = NULL;
    StrList others = {0}; /* the keys of the other selected rows */
    if (!update) {
        const char *key = movelist_table_selected_key(t);
        if (key)
            selected = util_xstrdup(key);
        if (t->multi)
            movelist_table_selected_keys(t, &others);
        TKC(tk, t->view, "children", "");
        char *children = util_xstrdup(tkc_result(tk));
        if (*children)
            TKC(tk, t->view, "delete", children);
        free(children);
    }

    StrMap sections = {0};
    bool changed = false;
    for (size_t i = 0; i < n; ++i) {
        TableRow *row = &replacement[i];
        if (update) {
            snprintf(row->parent, sizeof row->parent, "%s", t->rows[i].parent);
            if (same_shown(t, &row->row, &t->rows[i].row))
                continue; /* a refresh of many rows changes few: their Tk items stay as they are */
            changed = true;
            char *values = shown_values(t, &row->row);
            TKC(tk, t->view, "item", row->iid, "-text", row->row.page_input, "-values", values,
                "-tags", row->row.tag ? row->row.tag : "");
            free(values);
            continue;
        }
        if (row->row.section) {
            SmapVal index;
            if (smap_get(&sections, row->row.section, &index)) {
                snprintf(row->parent, sizeof row->parent, "sec%zu", (size_t)index.i);
            } else {
                size_t next = smap_len(&sections);
                smap_set(&sections, row->row.section, smap_val_i((int64_t)next));
                snprintf(row->parent, sizeof row->parent, "sec%zu", next);
                TKC(tk, t->view, "insert", "", "end", "-id", row->parent, "-text", row->row.section, "-open", "1");
            }
        }
        char *values = shown_values(t, &row->row);
        TKC(tk, t->view, "insert", row->parent, "end", "-id", row->iid,
            "-text", row->row.page_input, "-values", values, "-tags", row->row.tag ? row->row.tag : "");
        free(values);
    }
    smap_free(&sections);
    free_rows(t->rows, t->nrows);
    t->rows = replacement;
    t->nrows = n;
    if (t->sort_column && (!update || changed))
        apply_order(t);
    if (!update)
        movelist_table_select_keys(t, &others, selected, false);
    strlist_free(&others);
    free(selected);
}

const MlRow *movelist_table_row(const MovelistTable *t, const char *iid)
{
    size_t i = row_index(t, iid);
    return i == SIZE_MAX ? NULL : &t->rows[i].row;
}

const char *movelist_table_row_iid(const MovelistTable *t, const char *key)
{
    if (key)
        for (size_t i = 0; i < t->nrows; ++i)
            if (!strcmp(t->rows[i].row.key, key))
                return t->rows[i].iid;
    return NULL;
}

const char *movelist_table_selected_key(MovelistTable *t)
{
    size_t i = selection(t);
    return i == SIZE_MAX ? NULL : t->rows[i].row.key;
}

void movelist_table_select_key(MovelistTable *t, const char *key, bool scroll)
{
    set_selection(t, row_index(t, movelist_table_row_iid(t, key)), scroll, false);
}

size_t movelist_table_selected_keys(MovelistTable *t, StrList *out)
{
    StrList sel = selected_iids(t);
    size_t n = 0;
    for (size_t i = 0; i < t->nrows; ++i)
        if (has_iid(&sel, t->rows[i].iid)) {
            strlist_push(out, t->rows[i].row.key);
            ++n;
        }
    strlist_free(&sel);
    return n;
}

size_t movelist_table_selected_count(MovelistTable *t)
{
    return selected_count(t);
}

void movelist_table_select_keys(MovelistTable *t, const StrList *keys, const char *focus, bool scroll)
{
    size_t primary = row_index(t, movelist_table_row_iid(t, focus));
    StrList iids = {0};
    for (size_t i = 0; t->multi && keys && i < keys->n; ++i) {
        const char *iid = movelist_table_row_iid(t, keys->v[i]);
        if (iid && !has_iid(&iids, iid))
            strlist_push(&iids, iid);
    }
    if (primary == SIZE_MAX && iids.n)
        primary = row_index(t, iids.v[0]);
    if (primary != SIZE_MAX && !has_iid(&iids, t->rows[primary].iid))
        strlist_push(&iids, t->rows[primary].iid);
    if (iids.n < 2) {
        set_selection(t, primary, scroll, false);
    } else {
        char *list = tkc_list((const char *const *)iids.v, iids.n);
        TKC(t->tk, t->view, "selection", "set", list);
        free(list);
        focus_row(t, primary, scroll, false);
    }
    strlist_free(&iids);
}

void movelist_table_select_all(MovelistTable *t)
{
    if (!t->nrows)
        return;
    StrList keys = {0};
    for (size_t i = 0; i < t->nrows; ++i)
        strlist_push(&keys, t->rows[i].row.key);
    size_t primary = selection(t);
    char *focus = util_xstrdup(primary != SIZE_MAX ? t->rows[primary].row.key : t->rows[0].row.key);
    movelist_table_select_keys(t, &keys, focus, false);
    free(focus);
    strlist_free(&keys);
    notify_pick(t, selection(t)); /* the selected row may be new: the Used by button follows */
}

const char *movelist_table_current_column(const MovelistTable *t)
{
    return t->column ? t->column->id : NULL;
}

const char *movelist_table_point(MovelistTable *t, int x, int y)
{
    char ys[16];
    snprintf(ys, sizeof ys, "%d", y);
    TKC(t->tk, t->view, "identify", "row", "0", ys);
    size_t i = row_index(t, tkc_result(t->tk));
    if (i == SIZE_MAX)
        return NULL;
    const MlColumn *column = column_at(t, x);
    if (column)
        t->column = column;
    focus_row(t, i, false, false);
    notify_pick(t, i);
    return t->rows[i].row.key;
}

void movelist_table_pick(MovelistTable *t, const char *key)
{
    size_t i = row_index(t, movelist_table_row_iid(t, key));
    if (i != SIZE_MAX) {
        set_selection(t, i, true, false);
        notify_pick(t, i);
    }
}

static void advance_edit(void *ctx)
{
    MovelistTable *t = ctx;
    char *key = t->advance_key;
    const MlColumn *column = t->advance_column;
    t->advance_key = NULL;
    const char *iid = movelist_table_row_iid(t, key);
    free(key);
    if (iid)
        movelist_table_begin_edit(t, iid, column->id);
}

static void finish(MovelistTable *t, bool apply, bool advance)
{
    CellEdit edit = t->edit;
    if (!edit.path)
        return;

    char *text = apply ? util_xstrdup(tkc_var_get(t->tk, edit.var)) : NULL;
    const MlRow *row = movelist_table_row(t, edit.iid);
    bool edit_changed = apply && row && strcmp(text, edit.original) && t->on_edit;
    char *key = advance && row ? util_xstrdup(row->key) : NULL;
    MlRow copy = edit_changed ? copy_row(row, t->ncolumns) : (MlRow){0};

    ++t->holds;
    t->edit = (CellEdit){0}; /* A FocusOut during destruction has no active edit to commit. */
    tkc_destroy(t->tk, edit.path);
    tkc_var_drop(t->tk, edit.var);
    free(edit.original);
    if (!t->destroyed)
        TKC(t->tk, "focus", t->view);
    if (!t->destroyed && edit_changed)
        t->on_edit(t->ctx, &copy, edit.column->id, text);
    if (edit_changed)
        free_row(&copy);
    free(text);

    if (!t->destroyed && !t->edit.path && key) {
        const MlRow *next = movelist_table_row(t, movelist_table_row_iid(t, key));
        size_t i = (size_t)(edit.column - t->columns) + 1;
        while (next && i < t->ncolumns && !is_editable(t, next, &t->columns[i]))
            ++i;
        if (next && i < t->ncolumns) {
            clear_advance(t);
            t->advance_key = key;
            key = NULL;
            t->advance_column = &t->columns[i];
            tkc_after_idle(t->tk, &t->advance, advance_edit, t);
        }
    }
    free(key);
    release(t);
}

static bool commit_cell(void *ctx, const TkcEvent *event)
{
    (void)event;
    finish(ctx, true, false);
    return true;
}

static bool cancel_cell(void *ctx, const TkcEvent *event)
{
    (void)event;
    finish(ctx, false, false);
    return true;
}

static bool next_cell(void *ctx, const TkcEvent *event)
{
    (void)event;
    finish(ctx, true, true);
    return true;
}

bool movelist_table_begin_edit(MovelistTable *t, const char *iid, const char *id)
{
    size_t index = row_index(t, iid);
    const MlColumn *column = movelist_table_column(t, id);
    clear_advance(t);
    movelist_table_cancel_edit(t);
    if (index == SIZE_MAX || !column)
        return false;

    if (column->editable)
        t->column = column;
    const MlRow *row = &t->rows[index].row;
    if (!is_editable(t, row, column)) {
        if (t->on_blocked) {
            MlRow copy = copy_row(row, t->ncolumns);
            t->on_blocked(t->ctx, &copy, column->id);
            free_row(&copy);
        }
        return false;
    }

    char *key = util_xstrdup(row->key);
    focus_row(t, index, true, true); /* a row of a selection of several keeps the selection */
    Tkc *tk = t->tk;
    ++t->holds;
    TKC(tk, "update", "idletasks");
    if (!t->destroyed)
        index = row_index(t, movelist_table_row_iid(t, key));
    free(key);
    if (!release(t) || t->edit.path || index == SIZE_MAX)
        return false;
    const TableRow *target = &t->rows[index];
    if (!is_editable(t, &target->row, column))
        return false;

    TKC(tk, t->view, "bbox", target->iid, column->id);
    StrList box = tkc_result_list(tk);
    const char *var = tkc_var(tk, "ml_cell");
    const char *value = target->row.values[column - t->columns];
    tkc_var_set(tk, var, value);
    const char *entry = TKW(tk, "ttk::entry", t->view, "edit", "-textvariable", var);
    t->edit = (CellEdit){ .path = entry, .var = var, .original = util_xstrdup(value), .column = column };
    snprintf(t->edit.iid, sizeof t->edit.iid, "%s", target->iid);
    tkc_on_destroy(tk, entry, entry_destroyed, t);
    const char *fallback[] = {"0", "0", "120", "22"};
    const char *const *rect = box.n == 4 ? (const char *const *)box.v : fallback;
    TKC(tk, "place", entry, "-x", rect[0], "-y", rect[1], "-width", rect[2], "-height", rect[3]);
    strlist_free(&box);
    TKC(tk, "focus", entry);
    TKC(tk, entry, "selection", "range", "0", "end");
    TKC(tk, entry, "icursor", "end");
    tkc_bind(tk, entry, "<Return>", false, commit_cell, t);
    tkc_bind(tk, entry, "<KP_Enter>", false, commit_cell, t);
    tkc_bind(tk, entry, "<Escape>", false, cancel_cell, t);
    tkc_bind(tk, entry, "<Tab>", false, next_cell, t);
    tkc_bind(tk, entry, "<FocusOut>", false, commit_cell, t);
    return true;
}

bool movelist_table_editing(const MovelistTable *t, const char **iid, const char **col)
{
    if (iid)
        *iid = t->edit.path ? t->edit.iid : NULL;
    if (col)
        *col = t->edit.column ? t->edit.column->id : NULL;
    return t->edit.path != NULL;
}

const char *movelist_table_editor(const MovelistTable *t)
{
    return t->edit.path;
}

const char *movelist_table_entry_text(MovelistTable *t)
{
    return t->edit.path ? tkc_var_get(t->tk, t->edit.var) : "";
}

void movelist_table_set_entry_text(MovelistTable *t, const char *text)
{
    if (t->edit.path)
        tkc_var_set(t->tk, t->edit.var, text);
}

void movelist_table_cancel_edit(MovelistTable *t)
{
    finish(t, false, false);
}

void movelist_table_commit_edit(MovelistTable *t)
{
    finish(t, true, false);
}
