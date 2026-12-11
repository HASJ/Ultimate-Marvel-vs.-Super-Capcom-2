/* app_sprites: the Sprites workspace, the sixth page of the notebook: a picker of the loaded character's sprites.
 *
 * The grid shows every sprite of the character's PLxx_DAT.BIN (the archive app_nav.c loads) as a thumbnail with its
 * number, in rows as wide as the grid. The new sprites (numbered from base_sprites on, the line of the character's
 * recipe data/sprites/char_XX.txt; docs/SPRITE_TOOLS.md) come first under the heading "New", then the rest under
 * "Original" in number order; a character with no new sprite has no headings. The grid is one Tk canvas: a draw
 * deletes its items and makes those of the rows on show (two rows of margin above and below), so the canvas never holds
 * more than a screenful. A thumbnail is made when its row is first drawn and kept in a cache of at most
 * APP_SPRITES_THUMB_MAX images; past it the one drawn least recently goes (its Tk image deleted). Making thumbnails
 * fills the archive's decoded-cell cache (pl_dat.h); every APP_SPRITES_CELL_FLUSH thumbnails made, that cache is freed
 * (the Move canvas decodes its cells again on demand), so a walk through a character with thousands of sprites does not
 * keep every decoded cell. A sprite the archive cannot draw shows its number and "no picture". The thumbnails follow
 * the palette and form of the Move workspace (they are made again when either changed). A character switch
 * (app_sprites_reset, called by app_load_char) empties the grid and its cache; a Save that reads the archive again
 * builds the grid again at the next show.
 *
 * "Go to number" scrolls to a sprite and picks it. A single click picks a sprite and shows it large in the preview
 * beside the grid, with the boxes of the frame on show in the Move workspace drawn over it in the canvas's colours and
 * the canvas's layer switches (the zoom is the largest of the canvas's steps, 1 to 8, at which the sprite and the boxes
 * fit). A click never writes. A double click, Enter or "Use for Frame" sets the picked sprite on the frame on show in
 * the Move workspace through the frame form's Sprite field (its range check, the undo step, renamed "set sprite N",
 * the dirty state and so the Changes list), then shows the Move workspace on that frame. With a range of frames
 * selected on the strip the sprite is still set on the frame on show alone. Escape or "Back" shows the Move workspace
 * with nothing changed. The arrow keys move the pick in the grid. With no frame on show Use for Frame says why and
 * offers the move tree (app_cannot). The button "..." beside the frame form's Sprite field (app_dock.c) opens the
 * workspace scrolled to the frame's sprite, picked (app_sprites_open_for_frame).
 *
 * A character with no sprite archive, and the shot view of the Move workspace (a shot row of the move tree, whose
 * frames are not the fighter's), show a sentence in place of the grid. */
#include "app.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "key_actions.h"
#include "pyfloat.h"
#include "tooltip.h"

/* the grid's geometry, in pixels */
enum { CELL_W = 88, CELL_H = 104, THUMB = 72, HEAD_H = 28, MARGIN = 6, ROW_MARGIN = 2 };
enum { GRID_W = 620, GRID_H = 520, PREVIEW_W = 380, PREVIEW_H = 440, PREVIEW_ZOOM_MAX = 8 };

struct AppSprRow {
    const char *head; /* a heading row ("New", "Original"); NULL: a row of cells */
    size_t first, count; /* cells: their place in spr_order */
    double y, h;
};

struct AppSprThumb {
    int64_t spr;
    TkcImage *img; /* NULL: the sprite has no picture */
    int w, h;
    uint64_t used;
};

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text) tooltip_attach(app->tips, widget, text);
}

/* ---- the thumbnails ---- */

static void thumbs_clear(App *app)
{
    for (size_t i = 0; i < app->spr_n_thumbs; i++) tkc_image_delete(app->tk, &app->spr_thumbs[i].img);
    app->spr_n_thumbs = 0;
}

static struct AppSprThumb *thumb_find(const App *app, int64_t spr)
{
    for (size_t i = 0; i < app->spr_n_thumbs; i++)
        if (app->spr_thumbs[i].spr == spr) return &app->spr_thumbs[i];
    return NULL;
}

/* The thumbnail of spr, made on a miss (the least recently drawn one goes when the cache is full). */
static struct AppSprThumb *thumb_get(App *app, int64_t spr)
{
    if (app->spr_thumb_pal != app->palette_idx || app->spr_thumb_form != app->form_idx) {
        thumbs_clear(app);
        app->spr_thumb_pal = app->palette_idx;
        app->spr_thumb_form = app->form_idx;
    }
    struct AppSprThumb *t = thumb_find(app, spr);
    if (t) {
        t->used = ++app->spr_stamp;
        return t;
    }
    if (!app->spr_thumbs) app->spr_thumbs = util_xcalloc(APP_SPRITES_THUMB_MAX, sizeof *app->spr_thumbs);
    if (app->spr_n_thumbs < APP_SPRITES_THUMB_MAX) {
        t = &app->spr_thumbs[app->spr_n_thumbs++];
    } else {
        t = &app->spr_thumbs[0];
        for (size_t i = 1; i < app->spr_n_thumbs; i++)
            if (app->spr_thumbs[i].used < t->used) t = &app->spr_thumbs[i];
        tkc_image_delete(app->tk, &t->img);
    }
    memset(t, 0, sizeof *t);
    t->spr = spr;
    t->used = ++app->spr_stamp;
    PlImage r = {0};
    if (app->pl_archive && app_render_sprite(app->pl_archive, spr, app->palette_idx, false, NULL, app->form_idx, &r) &&
        r.width > 0 && r.height > 0) {
        int64_t big = r.width > r.height ? r.width : r.height;
        double s = (double)THUMB / (double)big;
        if (s > 2.0) s = 2.0;
        PlImage sc = {0};
        pl_dat_scale_rgba_nearest(r.width, r.height, r.rgba, r.origin_x, r.origin_y, s, s, &sc);
        size_t len = 0;
        uint8_t *png = pl_dat_rgba_to_png_bytes(sc.width, sc.height, sc.rgba, &len);
        tkc_photo_png(app->tk, &t->img, png, len);
        free(png);
        t->w = (int)sc.width;
        t->h = (int)sc.height;
        pl_image_free(&sc);
    }
    pl_image_free(&r);
    app->spr_renders++;
    if (++app->spr_renders_since_flush >= APP_SPRITES_CELL_FLUSH) {
        /* the cells this walk decoded: freed, decoded again on demand (no caller holds a PlCell between events) */
        if (app->pl_archive) pl_dat_cell_cache_free(app->pl_archive);
        app->spr_renders_since_flush = 0;
    }
    return t;
}

size_t app_sprites_thumb_count(const App *app)
{
    return app->spr_n_thumbs;
}

size_t app_sprites_render_count(const App *app)
{
    return app->spr_renders;
}

bool app_sprites_has_thumb(const App *app, int64_t spr)
{
    return thumb_find(app, spr) != NULL;
}

/* ---- the model: the order and the rows ---- */

/* base_sprites of data/sprites/char_XX.txt; -1 when there is no recipe or no such line */
static int64_t recipe_base(const App *app)
{
    char rel[64];
    snprintf(rel, sizeof rel, "data/sprites/char_%02x.txt", (unsigned)app->char_id);
    char *path = util_path_join(app->repo_root, rel);
    char *text = util_file_exists(path) ? util_read_text(path) : NULL;
    free(path);
    int64_t base = -1;
    for (char *line = text; line && *line && base < 0;) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        while (*line == ' ' || *line == '\t') line++;
        if (!strncmp(line, "base_sprites", 12) && (line[12] == ' ' || line[12] == '\t')) {
            char *num = line + 12;
            while (*num == ' ' || *num == '\t') num++;
            char *stop = num;
            while (*stop && *stop != ' ' && *stop != '\t' && *stop != '\r' && *stop != '#') stop++;
            *stop = '\0';
            int64_t v = 0;
            if (util_py_int(num, 10, &v) && v >= 0) base = v;
        }
        line = end ? end + 1 : NULL;
    }
    free(text);
    return base;
}

static void model_free(App *app)
{
    free(app->spr_order);
    app->spr_order = NULL;
    app->spr_n = app->spr_n_new = 0;
    free(app->spr_rows);
    app->spr_rows = NULL;
    app->spr_n_rows = 0;
    app->spr_cols = 0;
    app->spr_total_h = 0.0;
    app->spr_base = -1;
    app->spr_built = false;
    app->spr_arc = NULL;
    app->spr_draw_first = app->spr_draw_last = -1;
}

static void model_build(App *app)
{
    model_free(app);
    app->spr_built = true;
    app->spr_arc = app->pl_archive;
    app->spr_picked = -1;
    if (!app->pl_archive) return;
    int64_t n = pl_dat_spr_count(app->pl_archive);
    if (n <= 0) return;
    int64_t base = recipe_base(app);
    if (base <= 0 || base >= n) base = -1;
    app->spr_base = base;
    app->spr_order = util_xmalloc((size_t)n * sizeof *app->spr_order);
    size_t k = 0;
    if (base > 0)
        for (int64_t s = base; s < n; s++) app->spr_order[k++] = s;
    app->spr_n_new = k;
    for (int64_t s = 0; s < (base > 0 ? base : n); s++) app->spr_order[k++] = s;
    app->spr_n = k;
}

const int64_t *app_sprites_order(App *app, size_t *n, size_t *n_new)
{
    if (n) *n = app->spr_n;
    if (n_new) *n_new = app->spr_n_new;
    return app->spr_order;
}

int64_t app_sprites_base(App *app)
{
    return app->spr_base;
}

/* The grid's width and height on screen; the canvas's own size before it has a geometry (withdrawn, the tests). */
static void grid_view(App *app, double *w, double *h)
{
    Tkc *tk = app->tk;
    int64_t v = 0;
    *w = GRID_W;
    *h = GRID_H;
    if (TKC_TRY(tk, "winfo", "width", app->spr_grid) && tkc_result_int(tk, &v) && v > 1) *w = (double)v;
    else if (TKC_TRY(tk, app->spr_grid, "cget", "-width") && tkc_result_int(tk, &v) && v > 1) *w = (double)v;
    if (TKC_TRY(tk, "winfo", "height", app->spr_grid) && tkc_result_int(tk, &v) && v > 1) *h = (double)v;
    else if (TKC_TRY(tk, app->spr_grid, "cget", "-height") && tkc_result_int(tk, &v) && v > 1) *h = (double)v;
}

static void push_row(App *app, size_t *cap, struct AppSprRow row)
{
    if (app->spr_n_rows == *cap) {
        *cap = *cap ? *cap * 2 : 64;
        app->spr_rows = util_xrealloc(app->spr_rows, *cap * sizeof *app->spr_rows);
    }
    app->spr_rows[app->spr_n_rows++] = row;
}

static void add_cells(App *app, size_t *cap, size_t from, size_t to, double *y)
{
    for (size_t i = from; i < to; i += (size_t)app->spr_cols) {
        size_t cnt = to - i < (size_t)app->spr_cols ? to - i : (size_t)app->spr_cols;
        push_row(app, cap, (struct AppSprRow){NULL, i, cnt, *y, CELL_H});
        *y += CELL_H;
    }
}

/* The rows for the grid's width; true when they changed (another number of cells per row). */
static bool layout(App *app)
{
    double w = 0.0, h = 0.0;
    grid_view(app, &w, &h);
    int cols = (int)((w - MARGIN) / CELL_W);
    if (cols < 1) cols = 1;
    if (cols == app->spr_cols && app->spr_rows) return false;
    free(app->spr_rows);
    app->spr_rows = NULL;
    app->spr_n_rows = 0;
    app->spr_cols = cols;
    size_t cap = 0;
    double y = MARGIN;
    if (app->spr_n_new) {
        push_row(app, &cap, (struct AppSprRow){"New", 0, 0, y, HEAD_H});
        y += HEAD_H;
        add_cells(app, &cap, 0, app->spr_n_new, &y);
        push_row(app, &cap, (struct AppSprRow){"Original", 0, 0, y, HEAD_H});
        y += HEAD_H;
    }
    add_cells(app, &cap, app->spr_n_new, app->spr_n, &y);
    app->spr_total_h = y + MARGIN;
    char sr[64];
    snprintf(sr, sizeof sr, "0 0 %d %.0f", cols * CELL_W + 2 * MARGIN, app->spr_total_h);
    TKC(app->tk, app->spr_grid, "configure", "-scrollregion", sr);
    app->spr_draw_first = app->spr_draw_last = -1;
    return true;
}

size_t app_sprites_row_count(const App *app)
{
    return app->spr_n_rows;
}

/* spr's place in the order; -1 when it is not there */
static int64_t order_index(const App *app, int64_t spr)
{
    if (spr < 0 || !app->spr_order) return -1;
    if (app->spr_base > 0) {
        if (spr >= app->spr_base && (size_t)(spr - app->spr_base) < app->spr_n_new) return spr - app->spr_base;
        return spr < app->spr_base ? (int64_t)app->spr_n_new + spr : -1;
    }
    return (size_t)spr < app->spr_n ? spr : -1;
}

/* the row holding place k of the order */
static int64_t row_of_index(const App *app, int64_t k)
{
    for (size_t r = 0; k >= 0 && r < app->spr_n_rows; r++) {
        const struct AppSprRow *row = &app->spr_rows[r];
        if (!row->head && (size_t)k >= row->first && (size_t)k < row->first + row->count) return (int64_t)r;
    }
    return -1;
}

int64_t app_sprites_row_of(App *app, int64_t spr)
{
    return row_of_index(app, order_index(app, spr));
}

/* ---- the drawing ---- */

static void canvas_text_at(App *app, const char *c, double x, double y, const char *text, const char *anchor,
                           const char *fill, const char *font, const char *tags)
{
    char *px = pyfloat_repr(x), *py = pyfloat_repr(y);
    TKC(app->tk, c, "create", "text", px, py, "-text", text, "-anchor", anchor, "-fill", fill, "-font", font, "-tags",
        tags);
    free(px);
    free(py);
}

static void canvas_rect_at(App *app, const char *c, double x0, double y0, double x1, double y1, const char *outline,
                           const char *width, const char *dash, const char *tags)
{
    char *a = pyfloat_repr(x0), *b = pyfloat_repr(y0), *d = pyfloat_repr(x1), *e = pyfloat_repr(y1);
    TKC(app->tk, c, "create", "rectangle", a, b, d, e, "-outline", outline, "-width", width, "-dash", dash ? dash : "",
        "-tags", tags);
    free(a);
    free(b);
    free(d);
    free(e);
}

static void cell_xy(const App *app, const struct AppSprRow *row, size_t k, double *x, double *y)
{
    *x = MARGIN + (double)(k - row->first) * CELL_W;
    *y = row->y;
    (void)app;
}

static void draw_pick_mark(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->spr_grid, "delete", "pick");
    int64_t k = order_index(app, app->spr_picked);
    int64_t r = row_of_index(app, k);
    if (r < 0) return;
    double x = 0.0, y = 0.0;
    cell_xy(app, &app->spr_rows[r], (size_t)k, &x, &y);
    canvas_rect_at(app, app->spr_grid, x + 1, y + 1, x + CELL_W - 3, y + CELL_H - 3, theme_c(app->theme, "accent"), "3",
                   NULL, "pick");
}

void app_sprites_draw_visible(App *app)
{
    if (!app->spr_grid || !app->spr_rows) return;
    Tkc *tk = app->tk;
    const char *c = app->spr_grid;
    double w = 0.0, h = 0.0, top = 0.0;
    grid_view(app, &w, &h);
    if (TKC_TRY(tk, c, "canvasy", "0")) tkc_result_double(tk, &top);
    TKC(tk, c, "delete", "all");
    const char *fg = theme_c(app->theme, "fg"), *muted = theme_c(app->theme, "muted");
    const char *border = theme_c(app->theme, "border");
    int64_t first = -1, last = -1;
    for (size_t r = 0; r < app->spr_n_rows; r++) {
        const struct AppSprRow *row = &app->spr_rows[r];
        if (row->y + row->h < top || row->y > top + h) continue;
        if (first < 0) first = (int64_t)r;
        last = (int64_t)r;
    }
    if (first >= 0) {
        first = first > ROW_MARGIN ? first - ROW_MARGIN : 0;
        last = last + ROW_MARGIN < (int64_t)app->spr_n_rows ? last + ROW_MARGIN : (int64_t)app->spr_n_rows - 1;
    }
    for (int64_t r = first; r >= 0 && r <= last; r++) {
        const struct AppSprRow *row = &app->spr_rows[r];
        if (row->head) {
            canvas_text_at(app, c, MARGIN, row->y + HEAD_H / 2.0, row->head, "w", fg, "TkHeadingFont", "head");
            continue;
        }
        for (size_t k = row->first; k < row->first + row->count; k++) {
            int64_t spr = app->spr_order[k];
            double x = 0.0, y = 0.0;
            cell_xy(app, row, k, &x, &y);
            canvas_rect_at(app, c, x + 2, y + 2, x + CELL_W - 4, y + CELL_H - 4, border, "1", NULL, "cell");
            struct AppSprThumb *t = thumb_get(app, spr);
            double cx = x + (CELL_W - 2) / 2.0, cy = y + 4 + THUMB / 2.0;
            if (t->img) {
                char *px = pyfloat_repr(cx), *py = pyfloat_repr(cy);
                TKC(tk, c, "create", "image", px, py, "-image", tkc_image_name(t->img), "-anchor", "center", "-tags",
                    "thumb");
                free(px);
                free(py);
            } else {
                canvas_text_at(app, c, cx, cy, "no picture", "center", muted, "TkSmallCaptionFont", "nopic");
            }
            char num[32];
            snprintf(num, sizeof num, "%" PRId64, spr);
            canvas_text_at(app, c, cx, y + CELL_H - 14, num, "center", fg, "TkDefaultFont", "num");
        }
    }
    app->spr_draw_first = first;
    app->spr_draw_last = last;
    draw_pick_mark(app);
}

void app_sprites_drawn_rows(const App *app, int64_t *first, int64_t *last)
{
    *first = app->spr_draw_first;
    *last = app->spr_draw_last;
}

bool app_sprites_scroll_to(App *app, int64_t spr)
{
    int64_t r = app_sprites_row_of(app, spr);
    if (r < 0 || app->spr_total_h <= 0.0) return false;
    double y = app->spr_rows[r].y - MARGIN;
    if (r > 0 && app->spr_rows[r - 1].head) y = app->spr_rows[r - 1].y - MARGIN; /* the heading on show too */
    double w = 0.0, h = 0.0, top = 0.0;
    grid_view(app, &w, &h);
    if (TKC_TRY(app->tk, app->spr_grid, "canvasy", "0")) tkc_result_double(app->tk, &top);
    const struct AppSprRow *row = &app->spr_rows[r];
    if (row->y < top || row->y + row->h > top + h) { /* not wholly on show: put it at the top */
        double frac = y < 0.0 ? 0.0 : y / app->spr_total_h;
        char f[32];
        snprintf(f, sizeof f, "%.6f", frac);
        TKC(app->tk, app->spr_grid, "yview", "moveto", f);
    }
    app_sprites_draw_visible(app);
    return true;
}

/* ---- the preview ---- */

/* The fighter's frame on show in the Move workspace; NULL in the shot view or with none. */
static CGFrame *target_frame(App *app)
{
    if (!app->char_data || app_shots_row_active(app)) return NULL;
    return app_current_frame(app);
}

static void set_target_text(App *app)
{
    if (!app->spr_target_lbl) return;
    CGFrame *fr = target_frame(app);
    StrBuf sb;
    sb_init(&sb);
    int64_t group = 0, anim = 0;
    int step = 0, nth = 0;
    if (!fr) sb_puts(&sb, "No frame on show in the Move workspace: the grid only browses.");
    else if (app_strip_frame_step(app, app->current_frame_idx, &group, &anim, &step, &nth))
        sb_printf(&sb, "For the frame on show: state %" PRId64 ":%" PRId64 ", frame %d (sprite %" PRId64 ").", group,
                  anim, step, fr->spr);
    else
        sb_printf(&sb, "For the frame on show: frame %" PRId64 " (sprite %" PRId64 ").", app->current_frame_idx + 1,
                  fr->spr);
    TKC(app->tk, app->spr_target_lbl, "configure", "-text", sb.s);
    sb_free(&sb);
}

/* The boxes of fr's FrameBox that the canvas shows (its layer switches), in dots: x0 y0 x1 y1 per box. */
static size_t frame_box_rects(App *app, const CGFrame *fr, double out[8][4], int slot_of[8])
{
    size_t n = 0;
    if (!fr) return 0;
    bool face_right = tkc_var_get_bool(app->tk, app->var_face_right);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    for (int i = 0; i < 8; i++) {
        if (!tkc_var_get_bool(app->tk, app->var_show_layer[i])) continue;
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, fb, APP_BOX_SLOT_ORDER[i], &hb);
        if (!hb || (hb->w == 0 && hb->h == 0)) continue;
        bool push = !strcmp(APP_BOX_SLOT_ORDER[i], "push_box");
        int64_t ny = push ? -hb->y : hb->y;
        int64_t nx = face_right ? -hb->x : hb->x;
        out[n][0] = (double)(nx - hb->w);
        out[n][1] = (double)(ny - hb->h);
        out[n][2] = (double)(nx + hb->w);
        out[n][3] = (double)(ny + hb->h);
        slot_of[n++] = i;
    }
    return n;
}

static void draw_preview(App *app)
{
    if (!app->spr_preview) return;
    Tkc *tk = app->tk;
    const char *c = app->spr_preview;
    TKC(tk, c, "delete", "all");
    tkc_image_delete(tk, &app->spr_preview_img);
    app->spr_preview_scale = 0.0;
    app->spr_preview_boxes = 0;
    set_target_text(app);
    if (app->spr_picked < 0 || !app->pl_archive) {
        TKC(tk, app->spr_preview_lbl, "configure", "-text", "Click a sprite to see it here with the frame's boxes.");
        return;
    }
    bool face_right = tkc_var_get_bool(tk, app->var_face_right);
    PlImage r = {0};
    bool drawn = app_render_sprite(app->pl_archive, app->spr_picked, app->palette_idx, face_right, NULL, app->form_idx,
                                   &r) &&
                 r.width > 0 && r.height > 0;
    CGFrame *fr = target_frame(app);
    double boxes[8][4];
    int slots[8];
    size_t nb = frame_box_rects(app, fr, boxes, slots);
    /* what has to fit, in dots from the origin: the sprite's rectangle and the boxes */
    double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
    if (drawn) {
        x0 = -r.origin_x;
        y0 = -r.origin_y;
        x1 = x0 + (double)r.width;
        y1 = y0 + (double)r.height;
    }
    for (size_t i = 0; i < nb; i++) {
        if (boxes[i][0] < x0) x0 = boxes[i][0];
        if (boxes[i][1] < y0) y0 = boxes[i][1];
        if (boxes[i][2] > x1) x1 = boxes[i][2];
        if (boxes[i][3] > y1) y1 = boxes[i][3];
    }
    double cw = PREVIEW_W, ch = PREVIEW_H;
    int64_t v = 0;
    if (TKC_TRY(tk, "winfo", "width", c) && tkc_result_int(tk, &v) && v > 1) cw = (double)v;
    if (TKC_TRY(tk, "winfo", "height", c) && tkc_result_int(tk, &v) && v > 1) ch = (double)v;
    int z = 1;
    while (z < PREVIEW_ZOOM_MAX && (x1 - x0) * (z + 1) <= cw - 16 && (y1 - y0) * (z + 1) <= ch - 16) z++;
    double ox = cw / 2.0 - (x0 + x1) / 2.0 * z, oy = ch / 2.0 - (y0 + y1) / 2.0 * z;
    if (drawn) {
        PlImage sc = {0};
        pl_dat_scale_rgba_nearest(r.width, r.height, r.rgba, r.origin_x, r.origin_y, z, z, &sc);
        size_t len = 0;
        uint8_t *png = pl_dat_rgba_to_png_bytes(sc.width, sc.height, sc.rgba, &len);
        tkc_photo_png(tk, &app->spr_preview_img, png, len);
        free(png);
        pl_image_free(&sc);
        char *px = pyfloat_repr(ox - r.origin_x * z), *py = pyfloat_repr(oy - r.origin_y * z);
        TKC(tk, c, "create", "image", px, py, "-image", tkc_image_name(app->spr_preview_img), "-anchor", "nw", "-tags",
            "sprite");
        free(px);
        free(py);
    }
    pl_image_free(&r);
    for (size_t i = 0; i < nb; i++) {
        const char *col = APP_BOX_COLORS[slots[i]].color;
        bool push = !strcmp(APP_BOX_SLOT_ORDER[slots[i]], "push_box");
        canvas_rect_at(app, c, ox + boxes[i][0] * z, oy + boxes[i][1] * z, ox + boxes[i][2] * z, oy + boxes[i][3] * z,
                       col, "2", push ? "4 3" : NULL, "box");
    }
    char *px = pyfloat_repr(ox), *py = pyfloat_repr(oy);
    char *pa = pyfloat_repr(ox - 4.0), *pb = pyfloat_repr(oy - 4.0), *pc = pyfloat_repr(ox + 4.0),
         *pd = pyfloat_repr(oy + 4.0);
    TKC(tk, c, "create", "oval", pa, pb, pc, pd, "-fill", theme_c(app->theme, "origin_fill"), "-outline",
        theme_c(app->theme, "origin_line"), "-tags", "origin");
    free(px);
    free(py);
    free(pa);
    free(pb);
    free(pc);
    free(pd);
    app->spr_preview_scale = z;
    app->spr_preview_boxes = nb;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Sprite %" PRId64 "%s at zoom %d", app->spr_picked, drawn ? "" : " (no picture)", z);
    if (fr) sb_printf(&sb, ", with the %zu box%s of the frame on show", nb, nb == 1 ? "" : "es");
    sb_puts(&sb, ". Double-click, Enter or Use for Frame sets it.");
    TKC(tk, app->spr_preview_lbl, "configure", "-text", sb.s);
    sb_free(&sb);
}

bool app_sprites_pick(App *app, int64_t spr)
{
    if (order_index(app, spr) < 0) return false;
    app->spr_picked = spr;
    if (app->spr_goto_var) {
        char num[32];
        snprintf(num, sizeof num, "%" PRId64, spr);
        tkc_var_set(app->tk, app->spr_goto_var, num);
    }
    draw_pick_mark(app);
    draw_preview(app);
    return true;
}

int64_t app_sprites_picked(const App *app)
{
    return app->spr_picked;
}

/* ---- the page ---- */

static bool page_shown(App *app)
{
    return app->workspaces && app->ws_sprites && TKC_TRY(app->tk, app->workspaces, "select") &&
           !strcmp(tkc_result(app->tk), app->ws_sprites);
}

/* The sentence that stands for the grid, or NULL when the grid can show. */
static const char *why_no_grid(App *app)
{
    if (!app->char_data) return "No character is loaded.";
    if (!app->pl_archive)
        return "This character has no sprite archive (ports/build-dist/disc/PLxx_DAT.BIN): there is nothing to pick.";
    if (app_shots_row_active(app))
        return "The Move workspace shows a shot: its frames are the shot's, not the fighter's. Pick a state of a move "
               "in the move tree to choose a sprite for its frame.";
    if (!app->spr_n) return "This character's sprite archive holds no sprite.";
    return NULL;
}

void app_sprites_refresh(App *app)
{
    if (!app->spr_grid) return;
    Tkc *tk = app->tk;
    if (!app->spr_built || app->spr_arc != app->pl_archive) {
        thumbs_clear(app);
        model_build(app);
    }
    const char *why = why_no_grid(app);
    TKC(tk, app->spr_note, "configure", "-text", why ? why : "");
    if (why) {
        TKC_TRY(tk, "pack", "forget", app->spr_body);
        TKC(tk, "pack", app->spr_note, "-fill", "x", "-pady", "20", "-padx", "8");
        return;
    }
    TKC_TRY(tk, "pack", "forget", app->spr_note);
    TKC(tk, "pack", app->spr_body, "-fill", "both", "-expand", "1");
    layout(app);
    app_sprites_draw_visible(app);
    draw_preview(app);
}

void app_sprites_reset(App *app)
{
    if (app->spr_after) tkc_after_cancel(app->tk, &app->spr_after);
    thumbs_clear(app);
    model_free(app);
    app->spr_picked = -1;
    app->spr_renders_since_flush = 0;
    if (app->spr_grid) TKC_TRY(app->tk, app->spr_grid, "delete", "all");
    if (app->spr_preview) TKC_TRY(app->tk, app->spr_preview, "delete", "all");
    tkc_image_delete(app->tk, &app->spr_preview_img);
    if (page_shown(app)) app_sprites_refresh(app);
}

bool app_sprites_goto_typed(App *app)
{
    if (!app->spr_goto_var) return false;
    app_sprites_refresh(app);
    const char *text = tkc_var_get(app->tk, app->spr_goto_var);
    int64_t spr = -1;
    StrBuf sb;
    sb_init(&sb);
    bool ok = app_parse_int(text, &spr) && order_index(app, spr) >= 0;
    if (!ok) {
        if (app->spr_n) sb_printf(&sb, "Go to number: \"%s\" is no sprite of this character (0 to %zu).", text, app->spr_n - 1);
        else sb_printf(&sb, "Go to number: this character has no sprite to go to.");
        app_set_status(app, sb.s);
    } else {
        app_sprites_scroll_to(app, spr);
        app_sprites_pick(app, spr);
        sb_printf(&sb, "Sprite %" PRId64 " picked.", spr);
        app_set_status(app, sb.s);
    }
    sb_free(&sb);
    return ok;
}

/* ---- Use for Frame and Back ---- */

static void go_find(App *app)
{
    key_find(app);
}

bool app_sprites_use(App *app)
{
    CGFrame *fr = target_frame(app);
    if (!fr) {
        if (app->char_data && app_shots_row_active(app))
            app_cannot(app, "Use for Frame: the Move workspace shows a shot; pick a state of a move to set its frame's sprite.",
                       "Find a move", go_find, NULL);
        else
            app_cannot(app, "Use for Frame needs a frame on show in the Move workspace: pick a move in the move tree.",
                       "Find a move", go_find, NULL);
        return false;
    }
    if (app->spr_picked < 0) {
        app_set_status(app, "Use for Frame: click a sprite in the grid first.");
        return false;
    }
    int64_t spr = app->spr_picked;
    if (fr->spr == spr) {
        char msg[96];
        snprintf(msg, sizeof msg, "The frame already uses sprite %" PRId64 ": nothing changed.", spr);
        key_workspace(app, 1);
        app_set_status(app, msg);
        return false;
    }
    AppField *field = app->spr_frame_spin ? app_field_of(app, app->spr_frame_spin) : NULL;
    if (!field) {
        app_set_status(app, "Use for Frame: the frame form's Sprite field is not built.");
        return false;
    }
    size_t depth = app->undo_stack.n;
    char num[32];
    snprintf(num, sizeof num, "%" PRId64, spr);
    tkc_var_set(app->tk, app->var_fr_spr, num);
    app_field_commit(field, "enter"); /* the field's range check, then app_on_frame_fields_changed: the undo step */
    fr = app_current_frame(app);
    if (!fr || fr->spr != spr || app->undo_stack.n <= depth) {
        app_sync_frame_to_ui(app); /* refused: the field shows the frame's own value again */
        return false;
    }
    char name[48];
    snprintf(name, sizeof name, "set sprite %" PRId64, spr);
    app_snapshot_set_name(app->undo_stack.v[app->undo_stack.n - 1], name);
    app_update_undo_buttons(app);
    key_workspace(app, 1);
    char msg[96];
    snprintf(msg, sizeof msg, "Set sprite %" PRId64 " on the frame. Ctrl+Z to undo.", spr);
    app_set_status(app, msg);
    return true;
}

void app_sprites_back(App *app)
{
    key_workspace(app, 1);
    app_set_status(app, "Back to the Move workspace: nothing changed.");
}

void app_sprites_open_for_frame(App *app)
{
    TKC(app->tk, app->workspaces, "select", app->ws_sprites);
    app_sprites_refresh(app);
    CGFrame *fr = target_frame(app);
    if (fr && order_index(app, fr->spr) >= 0) {
        app_sprites_scroll_to(app, fr->spr);
        app_sprites_pick(app, fr->spr);
    }
    char msg[160];
    if (fr) snprintf(msg, sizeof msg, "Sprites: the frame uses sprite %" PRId64 ". Click to preview, double-click to use.", fr->spr);
    else snprintf(msg, sizeof msg, "Sprites: browse; Use for Frame needs a frame on show in the Move workspace.");
    app_set_status(app, msg);
    if (app->spr_grid) TKC_TRY(app->tk, "focus", app->spr_grid);
}

/* ---- the widgets' callbacks ---- */

static void cb_draw(void *ctx)
{
    app_sprites_draw_visible(ctx);
}

static void schedule_draw(App *app)
{
    tkc_after_idle(app->tk, &app->spr_after, cb_draw, app);
}

static void cb_yscroll(void *ctx, int argc, const char *const *argv)
{
    App *app = ctx;
    if (app->spr_vbar && argc >= 2) TKC(app->tk, app->spr_vbar, "set", argv[0], argv[1]);
    schedule_draw(app);
}

static bool ev_configure(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    (void)ev;
    if (!app->spr_rows) return false;
    layout(app);
    schedule_draw(app);
    return false;
}

static bool ev_wheel(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    char n[16];
    snprintf(n, sizeof n, "%d", ev->delta > 0 ? -3 : 3);
    TKC(app->tk, app->spr_grid, "yview", "scroll", n, "units");
    schedule_draw(app);
    return true;
}

/* the sprite under the grid's window point (x, y); -1 for none */
static int64_t sprite_at(App *app, int x, int y)
{
    Tkc *tk = app->tk;
    double cx = 0.0, cy = 0.0;
    char sx[16], sy[16];
    snprintf(sx, sizeof sx, "%d", x);
    snprintf(sy, sizeof sy, "%d", y);
    if (!TKC_TRY(tk, app->spr_grid, "canvasx", sx) || !tkc_result_double(tk, &cx)) return -1;
    if (!TKC_TRY(tk, app->spr_grid, "canvasy", sy) || !tkc_result_double(tk, &cy)) return -1;
    for (size_t r = 0; r < app->spr_n_rows; r++) {
        const struct AppSprRow *row = &app->spr_rows[r];
        if (row->head || cy < row->y || cy >= row->y + row->h) continue;
        double col = floor((cx - MARGIN) / CELL_W);
        if (col < 0 || col >= (double)row->count) return -1;
        return app->spr_order[row->first + (size_t)col];
    }
    return -1;
}

static bool ev_click(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    TKC_TRY(app->tk, "focus", app->spr_grid);
    int64_t spr = sprite_at(app, ev->x, ev->y);
    if (spr >= 0) app_sprites_pick(app, spr);
    return true;
}

static bool ev_double(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    int64_t spr = sprite_at(app, ev->x, ev->y);
    if (spr >= 0 && app_sprites_pick(app, spr)) app_sprites_use(app);
    return true;
}

static bool ev_return(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_sprites_use(ctx);
    return true;
}

static bool ev_escape(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_sprites_back(ctx);
    return true;
}

/* the arrow keys move the pick: a cell left or right, a row up or down */
static bool ev_arrow(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    if (!app->spr_n) return true;
    int64_t k = order_index(app, app->spr_picked);
    int64_t step = !strcmp(ev->keysym, "Left") ? -1 : !strcmp(ev->keysym, "Right") ? 1
                 : !strcmp(ev->keysym, "Up")   ? -app->spr_cols
                                               : app->spr_cols;
    k = k < 0 ? 0 : k + step;
    if (k < 0) k = 0;
    if (k >= (int64_t)app->spr_n) k = (int64_t)app->spr_n - 1;
    app_sprites_scroll_to(app, app->spr_order[k]);
    app_sprites_pick(app, app->spr_order[k]);
    return true;
}

static bool ev_goto_return(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    app_sprites_goto_typed(ctx);
    return true;
}

static void cb_goto(void *ctx)
{
    app_sprites_goto_typed(ctx);
}

static void cb_use(void *ctx)
{
    app_sprites_use(ctx);
}

static void cb_back(void *ctx)
{
    app_sprites_back(ctx);
}

static bool ev_tab_changed(void *ctx, const TkcEvent *ev)
{
    App *app = ctx;
    (void)ev;
    if (page_shown(app)) app_sprites_refresh(app);
    return false;
}

static void on_page_destroy(void *ctx)
{
    App *app = ctx;
    app->spr_body = app->spr_note = app->spr_grid = app->spr_vbar = NULL;
    app->spr_goto_entry = app->spr_target_lbl = app->spr_btn_use = app->spr_btn_back = NULL;
    app->spr_preview = app->spr_preview_lbl = NULL;
}

static void on_theme(void *ctx, Theme *th)
{
    App *app = ctx;
    if (app->spr_grid) TKC(app->tk, app->spr_grid, "configure", "-background", theme_c(th, "canvas_bg"));
    if (app->spr_preview) TKC(app->tk, app->spr_preview, "configure", "-background", theme_c(th, "canvas_bg"));
    if (app->spr_rows) app_sprites_draw_visible(app);
}

void app_build_sprites_workspace(App *app, const char *page)
{
    Tkc *tk = app->tk;
    app->spr_picked = -1;
    app->spr_base = -1;
    app->spr_draw_first = app->spr_draw_last = -1;
    app->spr_thumb_pal = app->palette_idx;
    app->spr_thumb_form = app->form_idx;

    const char *bar = tkc_widget(tk, "ttk::frame", page, "bar", (const char *)NULL);
    TKC(tk, "pack", bar, "-fill", "x", "-pady", "0 6");
    const char *goto_lbl = TKW(tk, "ttk::label", bar, "label", "-text", "Go to number:");
    TKC(tk, "pack", goto_lbl, "-side", "left");
    tip(app, goto_lbl, "spr_goto");
    app->spr_goto_var = tkc_var(tk, "spr_goto");
    app->spr_goto_entry = TKW(tk, "ttk::entry", bar, "entry", "-textvariable", app->spr_goto_var, "-width", "8");
    TKC(tk, "pack", app->spr_goto_entry, "-side", "left", "-padx", "4 2");
    tkc_bind(tk, app->spr_goto_entry, "<Return>", false, ev_goto_return, app);
    tkc_bind(tk, app->spr_goto_entry, "<KP_Enter>", false, ev_goto_return, app);
    tip(app, app->spr_goto_entry, "spr_goto");
    const char *btn_go = TKW(tk, "ttk::button", bar, "button", "-text", "Go", "-width", "4", "-command",
                             tkc_command(tk, bar, cb_goto, app));
    TKC(tk, "pack", btn_go, "-side", "left");
    tip(app, btn_go, "spr_goto");
    app->spr_btn_back = TKW(tk, "ttk::button", bar, "button", "-text", "Back", "-command",
                            tkc_command(tk, bar, cb_back, app));
    TKC(tk, "pack", app->spr_btn_back, "-side", "right");
    tip(app, app->spr_btn_back, "spr_back");
    app->spr_btn_use = TKW(tk, "ttk::button", bar, "button", "-text", "Use for Frame", "-command",
                           tkc_command(tk, bar, cb_use, app));
    TKC(tk, "pack", app->spr_btn_use, "-side", "right", "-padx", "6");
    tip(app, app->spr_btn_use, "spr_use");
    app->spr_target_lbl = TKW(tk, "ttk::label", bar, "label", "-style", "Muted.TLabel", "-text", "");
    TKC(tk, "pack", app->spr_target_lbl, "-side", "left", "-padx", "12 0");
    tip(app, app->spr_target_lbl, "spr_target");

    app->spr_note = TKW(tk, "ttk::label", page, "label", "-text", "", "-wraplength", "700", "-justify", "left");
    tip(app, app->spr_note, "spr_note");
    app->spr_body = tkc_widget(tk, "ttk::frame", page, "frame", (const char *)NULL);
    TKC(tk, "pack", app->spr_body, "-fill", "both", "-expand", "1");
    const char *right = TKW(tk, "ttk::labelframe", app->spr_body, "labelframe", "-text", "Preview", "-padding", "6");
    TKC(tk, "pack", right, "-side", "right", "-fill", "y", "-padx", "8 0");
    char pw[16], ph[16];
    snprintf(pw, sizeof pw, "%d", PREVIEW_W);
    snprintf(ph, sizeof ph, "%d", PREVIEW_H);
    app->spr_preview = TKW(tk, "canvas", right, "canvas", "-width", pw, "-height", ph, "-highlightthickness", "0",
                           "-background", theme_c(app->theme, "canvas_bg"));
    TKC(tk, "pack", app->spr_preview, "-side", "top");
    tip(app, app->spr_preview, "spr_preview");
    app->spr_preview_lbl = TKW(tk, "ttk::label", right, "label", "-style", "Muted.TLabel", "-wraplength", pw, "-justify",
                               "left", "-text", "");
    TKC(tk, "pack", app->spr_preview_lbl, "-side", "top", "-fill", "x", "-pady", "6 0");
    tip(app, app->spr_preview_lbl, "spr_preview");

    app->spr_vbar = TKW(tk, "ttk::scrollbar", app->spr_body, "scrollbar", "-orient", "vertical");
    TKC(tk, "pack", app->spr_vbar, "-side", "right", "-fill", "y");
    char gw[16], gh[16], inc[16];
    snprintf(gw, sizeof gw, "%d", GRID_W);
    snprintf(gh, sizeof gh, "%d", GRID_H);
    snprintf(inc, sizeof inc, "%d", CELL_H / 4);
    app->spr_grid = TKW(tk, "canvas", app->spr_body, "canvas", "-width", gw, "-height", gh, "-highlightthickness", "1",
                        "-takefocus", "1", "-yscrollincrement", inc, "-background", theme_c(app->theme, "canvas_bg"));
    TKC(tk, "pack", app->spr_grid, "-side", "left", "-fill", "both", "-expand", "1");
    TKC(tk, app->spr_grid, "configure", "-yscrollcommand", tkc_command_args(tk, app->spr_grid, cb_yscroll, app));
    char *yview = util_xstrdup(app->spr_grid);
    StrBuf cmd;
    sb_init(&cmd);
    sb_printf(&cmd, "%s yview", yview);
    TKC(tk, app->spr_vbar, "configure", "-command", cmd.s);
    sb_free(&cmd);
    free(yview);
    tip(app, app->spr_grid, "spr_grid");
    tkc_bind(tk, app->spr_grid, "<Configure>", false, ev_configure, app);
    tkc_bind(tk, app->spr_grid, "<MouseWheel>", false, ev_wheel, app);
    tkc_bind(tk, app->spr_grid, "<Button-1>", false, ev_click, app);
    tkc_bind(tk, app->spr_grid, "<Double-Button-1>", false, ev_double, app);
    tkc_bind(tk, app->spr_grid, "<Return>", false, ev_return, app);
    tkc_bind(tk, app->spr_grid, "<KP_Enter>", false, ev_return, app);
    tkc_bind(tk, app->spr_grid, "<Escape>", false, ev_escape, app);
    static const char *const arrows[] = {"<Left>", "<Right>", "<Up>", "<Down>"};
    for (size_t i = 0; i < 4; i++) tkc_bind(tk, app->spr_grid, arrows[i], false, ev_arrow, app);
    tkc_on_destroy(tk, page, on_page_destroy, app);
    theme_listen(app->theme, on_theme, app);
    if (app->workspaces) tkc_bind(tk, app->workspaces, "<<NotebookTabChanged>>", true, ev_tab_changed, app);
}

void app_sprites_free(App *app)
{
    if (app->spr_after) tkc_after_cancel(app->tk, &app->spr_after);
    thumbs_clear(app);
    free(app->spr_thumbs);
    app->spr_thumbs = NULL;
    model_free(app);
    tkc_image_delete(app->tk, &app->spr_preview_img);
}
