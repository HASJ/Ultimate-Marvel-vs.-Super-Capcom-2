/* Suite app_canvas: the sprite and hitbox canvas, mouse dragging/panning, layers and zoom keys (editor/app_canvas.c),
 * on withdrawn roots except for the generated button event test.
 *
 * Ports:
 *   - tools/move_editor/test_editor.py: MoveEditorVerificationTests
 *     (test_39_form_selector_changes_the_rendered_sprite,
 *      test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette);
 *   - Canvas rendering, sprite cache lifecycle, mouse drag/pan, box picking, the hover readout, wheel zoom,
 *     trajectory/AI range, layers, zoom and bindings. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "constants.h"
#include "pl_dat.h"
#include "pyfloat.h"
#include "test.h"
#include "theme.h"
#include "tkc.h"
#include "util.h"

void suite_app_canvas(void);

static const double TEST_PI = 3.14159265358979323846;

static const AppBoxRect *find_screen_rect(const App *app, const char *slot)
{
    for (size_t i = 0; i < app->box_screen_rects.n; i++) {
        if (!strcmp(app->box_screen_rects.v[i].slot, slot)) return &app->box_screen_rects.v[i];
    }
    return NULL;
}

static size_t count_tk_images(Tkc *tk)
{
    TKC(tk, "image", "names");
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static size_t count_canvas_items(Tkc *tk, const char *canvas)
{
    TKC(tk, canvas, "find", "all");
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

static bool dbl_near(double a, double b, double eps)
{
    return fabs(a - b) <= eps;
}

/* Jump to a frame of the loaded character that has a non-empty atck_box and a non-empty body_box0. */
static bool pick_frame_with_atck_box(App *app)
{
    if (!app->char_data) return false;
    for (size_t ai = 0; ai < app->filtered_actions.n; ai++) {
        const ActionEntry *act = app->filtered_actions.v[ai];
        SmapVal sv;
        if (!act->seq_name || !smap_get(&app->char_data->sequences, act->seq_name, &sv)) continue;
        const CharSequence *seq = sv.p;
        size_t nf = 0;
        CGFrame **frs = c_data_seq_frames(seq, &nf);
        for (size_t fi = 0; fi < nf; fi++) {
            FrameBox *fb = app_get_frame_box(app, frs[fi]->box);
            HitBox *ahb = NULL, *bhb = NULL;
            int64_t aidx = app_resolve_box_for_slot(app, fb, "atck_box", &ahb);
            int64_t bidx = app_resolve_box_for_slot(app, fb, "body_box0", &bhb);
            if (aidx > 0 && ahb && (ahb->w > 0 || ahb->h > 0) && bidx > 0 && bhb && (bhb->w > 0 || bhb->h > 0)) {
                free(frs);
                if (!app_jump_to_state(app, act->group, act->anim_idx, true)) return false;
                app->current_frame_idx = (int64_t)fi;
                app->selected_box_slot = APP_BOX_SLOT_ORDER[0];
                tkc_var_set(app->tk, app->var_hb_slot, "atck_box");
                return true;
            }
        }
        free(frs);
    }
    return false;
}

/* ---- Spy helpers for sprite rendering ---- */

typedef struct {
    int count;
    int64_t forms[16];
    uint8_t *rgba[4];
    size_t rgba_len[4];
    bool fake_2x2;
    bool return_false;
} RenderSpy;

static RenderSpy g_spy;
static bool (*g_real_render)(PlDatArchive *, int64_t, int64_t, bool, const int64_t *, int64_t, PlImage *);

static bool spy_render_sprite(PlDatArchive *a, int64_t spr_no, int64_t color_idx, bool flip_h, const int64_t *spr_prm,
                              int64_t form, PlImage *out)
{
    int idx = g_spy.count++;
    if (idx < 16) g_spy.forms[idx] = form;
    if (g_spy.return_false) return false;
    bool ok;
    if (g_spy.fake_2x2) {
        out->width = 2;
        out->height = 2;
        out->origin_x = 1.0;
        out->origin_y = 1.0;
        out->rgba = util_xcalloc(2 * 2 * 4, 1);
        out->rgba[0] = (uint8_t)(spr_no & 0xFF);
        out->rgba[1] = (uint8_t)(form & 0xFF);
        out->rgba[2] = (uint8_t)(color_idx & 0xFF);
        out->rgba[3] = 255;
        ok = true;
    } else {
        ok = g_real_render(a, spr_no, color_idx, flip_h, spr_prm, form, out);
    }
    if (ok && idx < 4 && out->rgba && out->width > 0 && out->height > 0) {
        size_t n = (size_t)out->width * (size_t)out->height * 4;
        g_spy.rgba[idx] = util_xmalloc(n);
        memcpy(g_spy.rgba[idx], out->rgba, n);
        g_spy.rgba_len[idx] = n;
    }
    return ok;
}

/* Returns true when a real PLXX_DAT.BIN archive is loaded; otherwise attaches a zeroed placeholder for fake_2x2. */
static bool ensure_archive(App *app)
{
    if (app->pl_archive) return true;
    app->pl_archive = util_xcalloc(1, sizeof *app->pl_archive);
    return false;
}

static void spy_install(bool fake_2x2, bool return_false)
{
    memset(&g_spy, 0, sizeof g_spy);
    g_spy.fake_2x2 = fake_2x2;
    g_spy.return_false = return_false;
    g_real_render = app_render_sprite;
    app_render_sprite = spy_render_sprite;
}

static void spy_restore(void)
{
    app_render_sprite = g_real_render;
    for (int i = 0; i < 4; i++) {
        free(g_spy.rgba[i]);
        g_spy.rgba[i] = NULL;
        g_spy.rgba_len[i] = 0;
    }
}

/* Parse the 3rd tuple item (0-based index 2: form_idx) from a cache key "(spr, pal, form, ...)". */
static bool cache_key_form(const char *key, int64_t *out)
{
    if (!key || key[0] != '(') return false;
    const char *p = key + 1;
    for (int col = 0; col < 2; col++) {
        p = strchr(p, ',');
        if (!p) return false;
        p++;
    }
    while (*p == ' ') p++;
    const char *end = strchr(p, ',');
    if (!end) return false;
    char *tok = util_xstrndup(p, (size_t)(end - p));
    bool ok = util_py_int(tok, 10, out);
    free(tok);
    return ok;
}

/* ---- Ported from test_editor.py: MoveEditorVerificationTests ---- */

/* MoveEditorVerificationTests.test_39_form_selector_changes_the_rendered_sprite (tools/move_editor/test_editor.py) */
static void test_39_form_selector_changes_the_rendered_sprite(App *app)
{
    bool real_arc = ensure_archive(app);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr && app->pl_archive) {
        CHECK(fr->spr >= 0);
        app_clear_sprite_cache(app);
        spy_install(!real_arc, false);
        app_redraw_canvas(app);
        CHECK_INT_EQ(g_spy.count, 1);
        TKC(app->tk, app->cb_form, "current", "1");
        app_on_form_selected(app);
        CHECK_INT_EQ(g_spy.count, 2);
        CHECK(g_spy.rgba[0] != NULL && g_spy.rgba[1] != NULL);
        if (g_spy.rgba[0] && g_spy.rgba[1]) {
            bool differs = g_spy.rgba_len[0] != g_spy.rgba_len[1] ||
                           memcmp(g_spy.rgba[0], g_spy.rgba[1], g_spy.rgba_len[0]) != 0;
            CHECK(differs);
        }
        spy_restore();

        CHECK(smap_len(&app->sprite_cache) >= 1);
        size_t it = 0;
        const char *k = NULL;
        SmapVal sv;
        int64_t first_form = -1;
        size_t n_keys = 0;
        while (smap_next(&app->sprite_cache, &it, &k, &sv)) {
            int64_t f = -1;
            CHECK(cache_key_form(k, &f));
            if (n_keys == 0) first_form = f;
            else CHECK_INT_EQ(f, first_form);
            n_keys++;
        }
        CHECK_INT_EQ(first_form, 1);
    }
    app_set_form(app, 0); /* the editor is shared: back to the normal form */
}

/* MoveEditorVerificationTests.test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette
 * (tools/move_editor/test_editor.py) -- the render part */
static void test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette(App *app)
{
    CHECK_INT_EQ(app->form_idx, 0);
    const EdMove *dark_hadou = NULL;
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const EdMove *m = &app->editor_moves.v[i];
        if (m->catalog_key && !strcmp(m->catalog_key, "sp_hadou@dark") && m->vkey && !strcmp(m->vkey, "LP") &&
            m->form && !strcmp(m->form, "dark")) {
            dark_hadou = m;
            break;
        }
    }
    CHECK(dark_hadou != NULL);
    if (dark_hadou) {
        bool real_arc = ensure_archive(app);
        app_pick_editor_move(app, dark_hadou);
        CHECK_INT_EQ(app->form_idx, 1);
        app_clear_sprite_cache(app);
        spy_install(!real_arc, false);
        app_redraw_canvas(app);
        CHECK_INT_EQ(g_spy.count, 1);
        CHECK_INT_EQ(g_spy.forms[0], 1);
        spy_restore();
    }
    app_set_form(app, 0); /* the editor is shared: back to the normal form */
}

/* ---- Mouse drag, press, hover, pan ---- */

static void test_a_right_edge_drag_is_one_undo_step(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    tkc_var_set(app->tk, app->var_clone_shared, "0");
    app->dirty_data = false;
    app_redraw_canvas(app);
    const AppBoxRect *r = find_screen_rect(app, "atck_box");
    CHECK(r != NULL);
    if (r) {
        double x1 = r->x1, ym = (r->y0 + r->y1) / 2.0;
        CGFrame *fr = app_current_frame(app);
        FrameBox *fb = app_get_frame_box(app, fr->box);
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, fb, "atck_box", &hb);
        CHECK(hb != NULL);
        int64_t orig_x = hb->x, orig_w = hb->w;
        size_t undo_before = app->undo_stack.n;

        app_on_canvas_lpress(app, x1, ym);
        CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "e"));
        app_on_canvas_ldrag(app, x1 + 9.0, ym);
        app_on_canvas_ldrag(app, x1 + 15.0, ym);
        app_on_canvas_lrelease(app);

        CHECK(app->drag_mode == NULL);
        CHECK(app->drag_pre_snapshot == NULL);
        CHECK(app->dirty_data);
        CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);
        CHECK(hb->w != orig_w || hb->x != orig_x);

        app_undo(app);
        fr = app_current_frame(app);
        fb = app_get_frame_box(app, fr->box);
        hb = NULL;
        app_resolve_box_for_slot(app, fb, "atck_box", &hb);
        CHECK(hb != NULL);
        if (hb) {
            CHECK_INT_EQ(hb->x, orig_x);
            CHECK_INT_EQ(hb->w, orig_w);
        }
        CHECK_INT_EQ(app->undo_stack.n, undo_before);
    }
}

static void test_a_press_that_does_not_move_pushes_no_undo(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    app_redraw_canvas(app);
    const AppBoxRect *r = find_screen_rect(app, "atck_box");
    CHECK(r != NULL);
    if (r) {
        size_t undo_before = app->undo_stack.n;
        app_on_canvas_lpress(app, (r->x0 + r->x1) / 2.0, (r->y0 + r->y1) / 2.0);
        CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "move"));
        CHECK(app->drag_pre_snapshot != NULL);
        app_on_canvas_lrelease(app);
        CHECK_INT_EQ(app->undo_stack.n, undo_before);
        CHECK(app->drag_mode == NULL);
        CHECK(app->drag_pre_snapshot == NULL);
        CHECK(!app->drag_moved);
    }
}

static void test_the_throw_box_is_drawn_purple_and_dashed_with_its_label(App *app)
{
    CHECK(app_test_pick_state(app, 21, 0));
    app->current_frame_idx = 0;
    app_redraw_canvas(app);

    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "find", "all");
    StrList items = tkc_result_list(tk);
    bool found_rect = false, found_label = false;
    for (size_t i = 0; i < items.n; i++) {
        TKC(tk, app->canvas, "type", items.v[i]);
        char *typ = util_xstrdup(tkc_result(tk));
        if (!strcmp(typ, "rectangle")) {
            TKC(tk, app->canvas, "itemcget", items.v[i], "-outline");
            char *outl = util_xstrdup(tkc_result(tk));
            TKC(tk, app->canvas, "itemcget", items.v[i], "-dash");
            char *dash = util_xstrdup(tkc_result(tk));
            if (!strcmp(outl, "#e040fb") && !strcmp(dash, "7 3")) found_rect = true;
            free(outl);
            free(dash);
        } else if (!strcmp(typ, "text")) {
            TKC(tk, app->canvas, "itemcget", items.v[i], "-text");
            char *txt = util_xstrdup(tkc_result(tk));
            TKC(tk, app->canvas, "itemcget", items.v[i], "-fill");
            char *fill = util_xstrdup(tkc_result(tk));
            if (strstr(txt, "atck_box2#") && strstr(txt, "THROW/PROX 0x8000 (not a hitbox)") &&
                !strcmp(fill, "#e040fb"))
                found_label = true;
            free(txt);
            free(fill);
        }
        free(typ);
    }
    strlist_free(&items);
    CHECK(found_rect);
    CHECK(found_label);
}

static void test_aspect_scales_follow_the_zoom_and_the_4_3_box(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    app_resolve_box_for_slot(app, fb, "atck_box", &hb);
    CHECK(hb != NULL);
    if (hb) {
        /* zoom 3, aspect 4:3 on */
        tkc_var_set_int(app->tk, app->var_zoom, 3);
        tkc_var_set(app->tk, app->var_aspect_43, "1");
        app_redraw_canvas(app);
        const AppBoxRect *r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) {
            CHECK(dbl_near(r->x1 - r->x0, 2.0 * (double)hb->w * 3.0, 1e-9));
            CHECK(dbl_near(r->y1 - r->y0, 2.0 * (double)hb->h * 3.0 * (CONST_DOT_Y_SCALE / CONST_DOT_X_SCALE), 1e-9));
        }

        /* zoom 3, aspect 4:3 off */
        tkc_var_set(app->tk, app->var_aspect_43, "0");
        app_redraw_canvas(app);
        r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) {
            CHECK(dbl_near(r->x1 - r->x0, 2.0 * (double)hb->w * 3.0, 1e-9));
            CHECK(dbl_near(r->y1 - r->y0, 2.0 * (double)hb->h * 3.0, 1e-9));
        }

        /* zoom 0 falls back to 3 (or 3); negative clamps to 1 */
        tkc_var_set_int(app->tk, app->var_zoom, 0);
        app_redraw_canvas(app);
        r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) CHECK(dbl_near(r->x1 - r->x0, 2.0 * (double)hb->w * 3.0, 1e-9));

        tkc_var_set_int(app->tk, app->var_zoom, -4);
        app_redraw_canvas(app);
        r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) CHECK(dbl_near(r->x1 - r->x0, 2.0 * (double)hb->w * 1.0, 1e-9));

        /* unreadable zoom leaves the canvas empty and box_screen_rects cleared without dying */
        tkc_var_set(app->tk, app->var_zoom, "abc");
        app_redraw_canvas(app);
        CHECK_INT_EQ(app->box_screen_rects.n, 0);
        CHECK_INT_EQ(count_canvas_items(app->tk, app->canvas), 0);
    }
}

/* ---- the view: the sprite in the middle of the drawing area (the user's ruling of 2026-11-28) ---- */

static bool canvas_wh(App *app, int64_t *w, int64_t *h)
{
    TKC(app->tk, "winfo", "width", app->canvas);
    bool ok = tkc_result_int(app->tk, w);
    TKC(app->tk, "winfo", "height", app->canvas);
    return tkc_result_int(app->tk, h) && ok && *w > 1 && *h > 1;
}

/* The sprite's rectangle (its middle and size), read from the canvas's image item; false when no sprite is drawn. */
static bool sprite_rect(App *app, double *mx, double *my, int64_t *iw, int64_t *ih)
{
    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "find", "all");
    StrList items = tkc_result_list(tk);
    bool found = false;
    for (size_t i = 0; i < items.n && !found; i++) {
        TKC(tk, app->canvas, "type", items.v[i]);
        if (strcmp(tkc_result(tk), "image")) continue;
        TKC(tk, app->canvas, "itemcget", items.v[i], "-image");
        char *img = util_xstrdup(tkc_result(tk));
        int64_t w = 0, h = 0;
        TKC(tk, "image", "width", img);
        CHECK(tkc_result_int(tk, &w));
        TKC(tk, "image", "height", img);
        CHECK(tkc_result_int(tk, &h));
        free(img);
        TKC(tk, app->canvas, "coords", items.v[i]);
        StrList c = tkc_result_list(tk);
        if (c.n == 2) {
            *mx = strtod(c.v[0], NULL) + (double)w / 2.0;
            *my = strtod(c.v[1], NULL) + (double)h / 2.0;
            *iw = w;
            *ih = h;
            found = true;
        }
        strlist_free(&c);
    }
    strlist_free(&items);
    return found;
}

static int64_t sprite_width(App *app)
{
    int64_t iw = 0, ih = 0;
    double mx = 0.0, my = 0.0;
    CHECK(sprite_rect(app, &mx, &my, &iw, &ih));
    return iw;
}

static bool sprite_is_centred(App *app)
{
    int64_t w = 0, h = 0, iw = 0, ih = 0;
    double mx = 0.0, my = 0.0;
    if (!canvas_wh(app, &w, &h) || !sprite_rect(app, &mx, &my, &iw, &ih)) return false;
    bool centred = dbl_near(mx, (double)w / 2.0, 1.0) && dbl_near(my, (double)h / 2.0, 1.0);
    if (!centred)
        fprintf(stderr, "app_canvas: sprite middle (%.1f, %.1f) on a %lldx%lld canvas\n", mx, my, (long long)w,
                (long long)h);
    return centred;
}

/* What Tk sends a mapped canvas; a withdrawn root's gets none by itself. A canvas that was never mapped has no
 * window to take an event until "winfo id" makes one (which shows nothing). */
static void send_configure(App *app)
{
    TKC(app->tk, "winfo", "id", app->canvas);
    TKC(app->tk, "event", "generate", app->canvas, "<Configure>");
}

/* Gives the canvas of a withdrawn root another real size and delivers the event. */
static void resize_canvas(App *app, int dw, int dh)
{
    int64_t w0 = 0, h0 = 0, w1 = 0, h1 = 0;
    CHECK(canvas_wh(app, &w0, &h0));
    char sw[24], sh[24];
    snprintf(sw, sizeof sw, "%lld", (long long)(w0 + dw));
    snprintf(sh, sizeof sh, "%lld", (long long)(h0 + dh));
    TKC(app->tk, "place", app->canvas, "-x", "0", "-y", "0", "-width", sw, "-height", sh);
    tkc_update(app->tk);
    CHECK(canvas_wh(app, &w1, &h1));
    CHECK_INT_EQ(w1, w0 + dw);
    CHECK_INT_EQ(h1, h0 + dh);
    send_configure(app);
}

static void pan_by(App *app, double dx, double dy)
{
    app_on_canvas_pan_start(app, 100.0, 120.0);
    app_on_canvas_pan_move(app, 100.0 + dx, 120.0 + dy);
}

static bool origin_is(const App *app, double x, double y)
{
    bool same = dbl_near(app->origin_px_x, x, 1e-9) && dbl_near(app->origin_px_y, y, 1e-9);
    if (!same)
        fprintf(stderr, "app_canvas: origin (%.2f, %.2f), expected (%.2f, %.2f)\n", app->origin_px_x,
                app->origin_px_y, x, y);
    return same;
}

/* The canvas's first real size, as the user gets it after the load (the shared editor is built once, so a test that wants
 * a canvas with a size asks for it; run_on leaves an automatic view centred on that size). */
static void sized(App *app)
{
    tkc_update(app->tk);
    send_configure(app);
}

static void test_a_load_before_the_canvas_has_a_size_is_centred_by_the_first_one(void)
{
    int errors = 0;
    App *app = app_test_open(&errors);
    if (!app) {
        CHECK(0);
        return;
    }
    CHECK(app->char_data != NULL && app->pl_archive != NULL);
    int64_t w = 0, h = 0;
    CHECK(!canvas_wh(app, &w, &h));
    CHECK(origin_is(app, 280.0, 380.0)); /* nothing was measured */
    app_center_canvas(app);
    CHECK(origin_is(app, 280.0, 380.0));

    tkc_update(app->tk);
    CHECK(canvas_wh(app, &w, &h));
    send_configure(app);
    CHECK(sprite_is_centred(app));
    app_test_close(app, &errors);
}

static void test_center_puts_the_middle_of_the_sprite_on_the_middle_of_the_canvas(App *app)
{
    sized(app);
    const int chars[] = {0x00, 0x22, 0x1E}; /* ends on Akuma, whose tests follow */
    for (size_t i = 0; i < sizeof chars / sizeof chars[0]; i++) {
        /* the editor already shows the character it was handed (Ryu: a second load of it would add nothing) */
        if (app->char_id != chars[i]) CHECK(app_test_load_char(app, chars[i]));
        CHECK(sprite_is_centred(app)); /* a load centres */
        app->origin_px_x = 999.0;
        app->origin_px_y = 888.0;
        app_center_canvas(app);
        CHECK(sprite_is_centred(app));
    }
    /* no sprite to measure: the Python's placement, on the real size */
    int64_t w = 0, h = 0;
    CHECK(canvas_wh(app, &w, &h));
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr) {
        int64_t spr = fr->spr;
        fr->spr = -1;
        app_center_canvas(app);
        CHECK(dbl_near(app->origin_px_x, (double)w * 0.45, 1e-12));
        CHECK(dbl_near(app->origin_px_y, (double)h * 0.78, 1e-12));
        fr->spr = spr;
    }
}

static void test_the_view_follows_the_area_until_a_pan_by_hand(App *app)
{
    sized(app);
    resize_canvas(app, 160, -60);
    CHECK(sprite_is_centred(app));

    /* a press and a motion that goes nowhere is no pan */
    pan_by(app, 0.0, 0.0);
    resize_canvas(app, -90, 40);
    CHECK(sprite_is_centred(app));

    double x = app->origin_px_x, y = app->origin_px_y;
    pan_by(app, 37.0, -21.0);
    CHECK(origin_is(app, x + 37.0, y - 21.0));
    resize_canvas(app, 120, 80);
    CHECK(origin_is(app, x + 37.0, y - 21.0));
    app_key_zoom_in(app);
    CHECK(origin_is(app, x + 37.0, y - 21.0));
    app_key_zoom_out(app);
    send_configure(app);
    CHECK(origin_is(app, x + 37.0, y - 21.0));

    app_center_canvas(app); /* Center View */
    CHECK(sprite_is_centred(app));
    resize_canvas(app, -70, -30);
    CHECK(sprite_is_centred(app));

    pan_by(app, 25.0, 25.0);
    CHECK(app_test_load_char(app, 0x22)); /* a load makes the view automatic again (Sakura: the one the suite shows next) */
    CHECK(sprite_is_centred(app));
    resize_canvas(app, 50, 50);
    CHECK(sprite_is_centred(app));
}

static void test_zoom_and_aspect_centre_an_automatic_view(App *app)
{
    sized(app);
    Tkc *tk = app->tk;
    app_key_zoom_in(app);
    CHECK(sprite_is_centred(app));
    app_key_zoom_out(app);
    app_key_zoom_out(app);
    CHECK(sprite_is_centred(app));

    char *aspect = app_test_find_by_var(tk, ".", "TCheckbutton", app->var_aspect_43);
    CHECK(aspect != NULL);
    for (int i = 0; aspect && i < 2; i++) {
        TKC(tk, aspect, "invoke");
        CHECK(sprite_is_centred(app));
    }

    char *spin = app_test_find_by_var(tk, ".", "TSpinbox", app->var_zoom);
    CHECK(spin != NULL);
    if (spin) {
        TKC(tk, "event", "generate", spin, "<<Increment>>"); /* the arrow */
        CHECK(sprite_is_centred(app));
        int64_t at_old_zoom = sprite_width(app);
        tkc_var_set(tk, app->var_zoom, "5"); /* typed, then the box is left */
        TKC(tk, "event", "generate", spin, "<FocusOut>");
        int64_t at_5 = sprite_width(app);
        CHECK(at_5 > at_old_zoom);
        CHECK(sprite_is_centred(app));

        /* leaving the box with the zoom unchanged moves nothing, on another frame either */
        double x = app->origin_px_x, y = app->origin_px_y;
        app_next_frame(app);
        TKC(tk, "event", "generate", spin, "<FocusOut>");
        CHECK(origin_is(app, x, y));

        pan_by(app, 11.0, 12.0);
        tkc_var_set(tk, app->var_zoom, "2"); /* typed after a pan: drawn at the new size, nothing moves */
        TKC(tk, "event", "generate", spin, "<FocusOut>");
        CHECK(sprite_width(app) < at_5);
        CHECK(origin_is(app, x + 11.0, y + 12.0));
        TKC(tk, "event", "generate", spin, "<<Increment>>");
        CHECK(origin_is(app, x + 11.0, y + 12.0));
        if (aspect) TKC(tk, aspect, "invoke");
        CHECK(origin_is(app, x + 11.0, y + 12.0));
    }
    free(spin);
    free(aspect);
}

/* Runs widget's binding of sequence with the wheel's %D, as Tk does (a generated <MouseWheel> goes to the focus, which
 * a withdrawn root does not have); tkc_bind's command gets %W %x %y %X %Y %s %k %K %A %D %w %h. The code of the run: 3
 * for a break, -1 when nothing is bound. */
static int fire_wheel(App *app, const char *widget, const char *delta)
{
    Tkc *tk = app->tk;
    TKC(tk, "bind", widget, "<MouseWheel>");
    StrList w = tkc_result_list(tk);
    int code = -1;
    if (w.n) {
        const char *argv[13] = {w.v[0], widget, "5", "5", "0", "0", "0", "0", "", "", delta, "0", "0"};
        char *script = tkc_list(argv, 13);
        TKC(tk, "catch", script);
        free(script);
        code = atoi(tkc_result(tk));
    }
    strlist_free(&w);
    return code;
}

static bool zoom_is(App *app, const char *z)
{
    bool ok = !strcmp(tkc_var_get(app->tk, app->var_zoom), z);
    if (!ok) fprintf(stderr, "app_canvas: zoom %s, expected %s\n", tkc_var_get(app->tk, app->var_zoom), z);
    return ok;
}

static void test_the_wheel_zooms_and_keeps_the_sprite_centred(App *app)
{
    sized(app);
    tkc_var_set_int(app->tk, app->var_zoom, 3);
    app_center_canvas(app);
    CHECK(sprite_is_centred(app));
    int64_t at_3 = sprite_width(app);

    CHECK_INT_EQ(fire_wheel(app, app->canvas, "120"), 3); /* up: in, and no other wheel binding runs */
    CHECK(zoom_is(app, "4"));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Zoom 4.");
    CHECK(sprite_width(app) > at_3);
    CHECK(sprite_is_centred(app));
    CHECK_INT_EQ(fire_wheel(app, app->canvas, "-120"), 3);
    CHECK(zoom_is(app, "3"));
    CHECK(sprite_is_centred(app));

    /* two half notches make one step; a wheel turned past the limits stops at them */
    fire_wheel(app, app->canvas, "60");
    CHECK(zoom_is(app, "3"));
    fire_wheel(app, app->canvas, "60");
    CHECK(zoom_is(app, "4"));
    for (int i = 0; i < 10; i++) fire_wheel(app, app->canvas, "120");
    CHECK(zoom_is(app, "8"));
    CHECK(sprite_is_centred(app));
    fire_wheel(app, app->canvas, "-1200");
    CHECK(zoom_is(app, "1"));
    fire_wheel(app, app->canvas, "-120");
    CHECK(zoom_is(app, "1"));
    CHECK(sprite_is_centred(app));

    /* the frame strip's wheel scrolls the strip and leaves the zoom; the canvas's leaves the strip */
    if (app->timeline) {
        TKC(app->tk, app->timeline, "xview");
        char *xv = util_xstrdup(tkc_result(app->tk));
        fire_wheel(app, app->canvas, "120");
        CHECK(zoom_is(app, "2"));
        TKC(app->tk, app->timeline, "xview");
        CHECK_STR_EQ(tkc_result(app->tk), xv);
        free(xv);
        CHECK_INT_EQ(fire_wheel(app, app->timeline, "-120"), 3);
        CHECK(zoom_is(app, "2"));
    }
}

/* Where the axis is from the middle of the canvas: what a layout resize must keep. */
static bool axis_from_middle(App *app, double *x, double *y)
{
    int64_t w = 0, h = 0;
    if (!canvas_wh(app, &w, &h)) return false;
    *x = app->origin_px_x - (double)w / 2.0;
    *y = app->origin_px_y - (double)h / 2.0;
    return true;
}

static bool axis_is(App *app, double x, double y)
{
    double ax = 0.0, ay = 0.0;
    bool same = axis_from_middle(app, &ax, &ay) && dbl_near(ax, x, 1e-9) && dbl_near(ay, y, 1e-9);
    if (!same) fprintf(stderr, "app_canvas: axis (%.2f, %.2f) from the middle, expected (%.2f, %.2f)\n", ax, ay, x, y);
    return same;
}

/* Every frame of the current move, a step back, a tick and some playback. True while the axis kept its place from the
 * middle of the canvas, which a withdrawn root's layout may resize between two moves. */
static bool axis_stands_still_while_the_frames_run(App *app, double x, double y)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    bool still = n > 0;
    for (size_t i = 0; i < n && still; i++) {
        app_next_frame(app);
        tkc_update(app->tk);
        still = axis_is(app, x, y);
    }
    app_prev_frame(app);
    app_next_tick(app);
    app_test_clock_set(100.0);
    app_test_clock_step(0.1);
    app_toggle_play(app);
    app_test_pump(app->tk, 200);
    app_stop_play(app);
    return still && axis_is(app, x, y);
}

static void test_frames_and_moves_never_move_the_axis(App *app)
{
    sized(app);
    double x = 0.0, y = 0.0;
    CHECK(axis_from_middle(app, &x, &y));
    double ox = app->origin_px_x, oy = app->origin_px_y;
    app_next_frame(app); /* no update: nothing resizes the canvas */
    app_next_tick(app);
    CHECK(origin_is(app, ox, oy));
    CHECK(axis_stands_still_while_the_frames_run(app, x, y));
    CHECK(pick_frame_with_atck_box(app));
    tkc_update(app->tk);
    CHECK(axis_is(app, x, y));
    CHECK(axis_stands_still_while_the_frames_run(app, x, y));
    resize_canvas(app, 90, -50); /* with another sprite up than the one the view was centred on */
    CHECK(axis_is(app, x, y));
}

/* The one test that shows its window: only a mapped canvas gets Tk's own <Configure>, and only a mapped window of a
 * fixed size shows that picking other moves and stepping frames leave the origin itself alone. */
static void test_a_shown_window_centres_the_sprite_by_itself(void)
{
    int errors = 0;
    App *app = app_test_open(&errors);
    if (!app) {
        CHECK(0);
        return;
    }
    Tkc *tk = app->tk;
    TKC(tk, "wm", "deiconify", ".");
    app_test_pump(tk, 200);
    TKC(tk, "winfo", "viewable", app->canvas);
    CHECK_STR_EQ(tkc_result(tk), "1");
    CHECK(sprite_is_centred(app));

    int64_t w0 = 0, h0 = 0, w1 = 0, h1 = 0;
    CHECK(canvas_wh(app, &w0, &h0));
    TKC(tk, "wm", "geometry", ".", "1300x800");
    app_test_pump(tk, 200);
    CHECK(canvas_wh(app, &w1, &h1));
    CHECK(w1 != w0 || h1 != h0);
    CHECK(sprite_is_centred(app));

    CHECK(app_test_load_char(app, 0x1E));
    app_test_pump(tk, 100);
    CHECK(sprite_is_centred(app));
    double x = app->origin_px_x, y = app->origin_px_y;
    for (size_t i = 1; i <= 4 && i * 20 < app->filtered_actions.n; i++) {
        app_select_action(app, app->filtered_actions.v[i * 20], true);
        app_test_pump(tk, 20);
        CHECK(origin_is(app, x, y));
    }
    CHECK(pick_frame_with_atck_box(app));
    app_test_pump(tk, 20);
    for (int i = 0; i < 6; i++) {
        app_next_frame(app);
        tkc_update(tk);
        CHECK(origin_is(app, x, y));
    }

    TKC(tk, "wm", "withdraw", ".");
    app_test_close(app, &errors);
}

static void test_slot_helpers(App *app)
{
    FrameBox fb = {0};
    /* push_box returns CONST_PUSH_BOX_BASE + stance and ignores writes */
    for (int st = 0; st < 4; st++) {
        app->selected_push_stance = st;
        CHECK_INT_EQ(app_get_slot_raw(app, &fb, "push_box"), (int64_t)CONST_PUSH_BOX_BASE + st);
    }
    app_set_slot_raw(app, &fb, "push_box", 42);
    CHECK_INT_EQ(app_get_slot_raw(app, &fb, "push_box"), (int64_t)CONST_PUSH_BOX_BASE + 3);

    /* normal slot masks writes to 16 bits and resolve masks with CONST_BOX_MASK */
    app_set_slot_raw(app, &fb, "atck_box2", 0x18005);
    CHECK_INT_EQ(fb.atck_box2, 0x8005);
    CHECK_INT_EQ(app_get_slot_raw(app, &fb, "atck_box2"), 0x8005);
    HitBox *hb = NULL;
    int64_t idx = app_resolve_box_for_slot(app, &fb, "atck_box2", &hb);
    CHECK_INT_EQ(idx, 5);
    CHECK(hb == &app->char_data->hit_boxes.v[5]);

    /* unknown slot returns 0 and ignores writes */
    CHECK_INT_EQ(app_get_slot_raw(app, &fb, "no_such_slot"), 0);
    app_set_slot_raw(app, &fb, "no_such_slot", 123);
    CHECK_INT_EQ(app_get_slot_raw(app, &fb, "no_such_slot"), 0);
    idx = app_resolve_box_for_slot(app, &fb, "no_such_slot", &hb);
    CHECK_INT_EQ(idx, 0);
    CHECK(hb == NULL);

    /* out-of-range frame box gives a cleared zero FrameBox */
    FrameBox *oob = app_get_frame_box(app, 999999);
    CHECK_INT_EQ(oob->atck_box, 0);
    CHECK_INT_EQ(oob->body_box0, 0);
    oob->atck_box = 77;
    FrameBox *oob2 = app_get_frame_box(app, -1);
    CHECK_INT_EQ(oob2->atck_box, 0);
}

static void test_dots_rect_mirrors_with_face_right(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *ahb = NULL, *phb = NULL;
    app_resolve_box_for_slot(app, fb, "atck_box", &ahb);
    app_resolve_box_for_slot(app, fb, "push_box", &phb);
    CHECK(ahb != NULL && phb != NULL);
    if (ahb && phb) {
        ahb->x = -40;
        ahb->y = -55;
        ahb->w = 25;
        ahb->h = 20;
        phb->x = 10;
        phb->y = 30;
        phb->w = 18;
        phb->h = 30;

        app->origin_px_x = 200.0;
        app->origin_px_y = 300.0;
        tkc_var_set_int(app->tk, app->var_zoom, 2);
        tkc_var_set(app->tk, app->var_aspect_43, "0");

        /* Face Right on: nx = -hb.x, pushbox ny = -hb.y */
        tkc_var_set(app->tk, app->var_face_right, "1");
        app_redraw_canvas(app);
        const AppBoxRect *ra = find_screen_rect(app, "atck_box");
        const AppBoxRect *rp = find_screen_rect(app, "push_box");
        CHECK(ra != NULL && rp != NULL);
        if (ra && rp) {
            CHECK(dbl_near(ra->x0, 200.0 + (40.0 - 25.0) * 2.0, 1e-9));
            CHECK(dbl_near(ra->x1, 200.0 + (40.0 + 25.0) * 2.0, 1e-9));
            CHECK(dbl_near(ra->y0, 300.0 + (-55.0 - 20.0) * 2.0, 1e-9));
            CHECK(dbl_near(rp->x0, 200.0 + (-10.0 - 18.0) * 2.0, 1e-9));
            CHECK(dbl_near(rp->y0, 300.0 + (-30.0 - 30.0) * 2.0, 1e-9));
        }

        /* Face Right off: nx = hb.x */
        tkc_var_set(app->tk, app->var_face_right, "0");
        app_redraw_canvas(app);
        ra = find_screen_rect(app, "atck_box");
        rp = find_screen_rect(app, "push_box");
        CHECK(ra != NULL && rp != NULL);
        if (ra && rp) {
            CHECK(dbl_near(ra->x0, 200.0 + (-40.0 - 25.0) * 2.0, 1e-9));
            CHECK(dbl_near(ra->x1, 200.0 + (-40.0 + 25.0) * 2.0, 1e-9));
            CHECK(dbl_near(rp->x0, 200.0 + (10.0 - 18.0) * 2.0, 1e-9));
            CHECK(dbl_near(rp->y0, 300.0 + (-30.0 - 30.0) * 2.0, 1e-9));
        }
    }
}

static void test_handles_and_boxes_are_hit_in_the_python_order(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *ahb = NULL, *bhb = NULL;
    app_resolve_box_for_slot(app, fb, "atck_box", &ahb);
    app_resolve_box_for_slot(app, fb, "body_box0", &bhb);
    CHECK(ahb != NULL && bhb != NULL);
    if (ahb && bhb) {
        /* Place atck_box and body_box0 overlapping, make atck_box big enough to test all 9 handle regions */
        ahb->x = 0;
        ahb->y = -50;
        ahb->w = 30;
        ahb->h = 30;
        bhb->x = 0;
        bhb->y = -50;
        bhb->w = 30;
        bhb->h = 30;
        app->origin_px_x = 250.0;
        app->origin_px_y = 350.0;
        tkc_var_set_int(app->tk, app->var_zoom, 2);
        tkc_var_set(app->tk, app->var_aspect_43, "0");
        app->selected_box_slot = "atck_box";
        app_redraw_canvas(app);

        const AppBoxRect *r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) {
            double x0 = r->x0, y0 = r->y0, x1 = r->x1, y1 = r->y1;
            double xm = (x0 + x1) / 2.0, ym = (y0 + y1) / 2.0;
            const struct {
                double x, y;
                const char *mode;
            } cases[] = {
                {x0, y0, "nw"}, {x1, y0, "ne"}, {x0, y1, "sw"}, {x1, y1, "se"}, {xm, y0, "n"},
                {xm, y1, "s"},  {x0, ym, "w"},  {x1, ym, "e"},  {xm, ym, "move"},
            };
            for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
                /* a click without a drag takes the next box under the pointer: each case starts on atck_box */
                app->selected_box_slot = "atck_box";
                app_redraw_canvas(app);
                app_on_canvas_lpress(app, cases[i].x, cases[i].y);
                CHECK(app->drag_mode != NULL);
                if (app->drag_mode) CHECK_STR_EQ(app->drag_mode, cases[i].mode);
                app_on_canvas_lrelease(app);
            }
            /* Outside all boxes starts no drag */
            app_on_canvas_lpress(app, x0 - 500.0, y0 - 500.0);
            CHECK(app->drag_mode == NULL);

            /* Select push_box far away, then click where atck_box and body_box0 overlap -> atck_box wins first */
            HitBox *phb = NULL;
            app_resolve_box_for_slot(app, fb, "push_box", &phb);
            if (phb) {
                phb->x = -200;
                phb->y = 10;
                phb->w = 10;
                phb->h = 10;
            }
            app->selected_box_slot = "push_box";
            app_redraw_canvas(app);
            app_on_canvas_lpress(app, xm, ym);
            CHECK_STR_EQ(app->selected_box_slot, "atck_box");
            CHECK_STR_EQ(tkc_var_get(app->tk, app->var_hb_slot), "atck_box");
            app_on_canvas_lrelease(app);
        }
    }
}

/* atck_box and body_box0 of the current frame made to overlap, every other layer hidden, nothing selected that is
 * drawn; *px, *py: a point inside both. False when the frame has not both boxes. */
static bool two_overlapping_boxes(App *app, HitBox **ahb, HitBox **bhb, double *px, double *py)
{
    if (!pick_frame_with_atck_box(app)) return false;
    FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
    app_resolve_box_for_slot(app, fb, "atck_box", ahb);
    app_resolve_box_for_slot(app, fb, "body_box0", bhb);
    if (!*ahb || !*bhb) return false;
    **ahb = (HitBox){.x = 0, .y = -50, .w = 30, .h = 30};
    **bhb = (HitBox){.x = 20, .y = -40, .w = 30, .h = 30};
    for (int i = 0; i < 8; i++) tkc_var_set(app->tk, app->var_show_layer[i], (i == 0 || i == 2) ? "1" : "0");
    tkc_var_set(app->tk, app->var_clone_shared, "0");
    tkc_var_set(app->tk, app->var_aspect_43, "0");
    tkc_var_set(app->tk, app->var_face_right, "0");
    tkc_var_set_int(app->tk, app->var_zoom, 2);
    app->origin_px_x = 250.0;
    app->origin_px_y = 350.0;
    app->selected_box_slot = "push_box"; /* hidden: not under the pointer */
    tkc_var_set(app->tk, app->var_hb_slot, "push_box");
    app_redraw_canvas(app);
    const AppBoxRect *ra = find_screen_rect(app, "atck_box"), *rb = find_screen_rect(app, "body_box0");
    if (!ra || !rb) return false;
    *px = (fmax(ra->x0, rb->x0) + fmin(ra->x1, rb->x1)) / 2.0;
    *py = (fmax(ra->y0, rb->y0) + fmin(ra->y1, rb->y1)) / 2.0;
    return true;
}

static void click_at(App *app, double x, double y)
{
    app_on_canvas_lpress(app, x, y);
    app_on_canvas_lrelease(app);
}

static bool picked_is(App *app, const char *slot, const char *status)
{
    bool ok = app->selected_box_slot && !strcmp(app->selected_box_slot, slot) &&
              !strcmp(tkc_var_get(app->tk, app->var_hb_slot), slot) &&
              !strcmp(tkc_var_get(app->tk, app->var_status), status);
    if (!ok)
        fprintf(stderr, "app_canvas: selected %s, slot var %s, status \"%s\"; expected %s, \"%s\"\n",
                app->selected_box_slot ? app->selected_box_slot : "(none)", tkc_var_get(app->tk, app->var_hb_slot),
                tkc_var_get(app->tk, app->var_status), slot, status);
    return ok;
}

static void test_a_second_click_takes_the_next_box_under_the_pointer(App *app)
{
    HitBox *ahb = NULL, *bhb = NULL;
    double px = 0.0, py = 0.0;
    bool ready = two_overlapping_boxes(app, &ahb, &bhb, &px, &py);
    CHECK(ready);
    if (!ready) return;
    static const char FIRST[] = "atck_box selected (1 of 2 boxes here; click again for the next).";
    static const char SECOND[] = "body_box0 selected (2 of 2 boxes here; click again for the next).";
    size_t undo_before = app->undo_stack.n;
    click_at(app, px, py); /* nothing drawn was selected: the first in slot order */
    CHECK(picked_is(app, "atck_box", FIRST));
    click_at(app, px, py);
    CHECK(picked_is(app, "body_box0", SECOND));
    click_at(app, px, py); /* after the last, the first */
    CHECK(picked_is(app, "atck_box", FIRST));

    /* a wobble of up to 3 pixels is still a click: nothing moves, the next box is taken */
    HitBox a0 = *ahb;
    app_on_canvas_lpress(app, px, py);
    app_on_canvas_ldrag(app, px + 2.0, py - 2.0);
    app_on_canvas_lrelease(app);
    CHECK(picked_is(app, "body_box0", SECOND));
    CHECK(ahb->x == a0.x && ahb->y == a0.y && bhb->x == 20 && bhb->y == -40);
    CHECK_INT_EQ(app->undo_stack.n, undo_before);

    /* a drag moves the selected box and keeps it selected */
    app_on_canvas_lpress(app, px, py);
    app_on_canvas_ldrag(app, px + 2.0, py);
    CHECK_INT_EQ(bhb->x, 20);
    app_on_canvas_ldrag(app, px + 20.0, py);
    app_on_canvas_lrelease(app);
    CHECK_STR_EQ(app->selected_box_slot, "body_box0");
    CHECK_INT_EQ(bhb->x, 30);
    CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);

    /* away from the overlap only one box is under the pointer: a click there keeps it, and names nothing */
    const AppBoxRect *ra = find_screen_rect(app, "atck_box"); /* a redraw reuses box_screen_rects: copy the point */
    CHECK(ra != NULL);
    if (ra) {
        double ax = ra->x0 + 10.0, ay = (ra->y0 + ra->y1) / 2.0;
        tkc_var_set(app->tk, app->var_status, "");
        click_at(app, ax, ay);
        CHECK(picked_is(app, "atck_box", ""));
        click_at(app, ax, ay);
        CHECK(picked_is(app, "atck_box", ""));
    }
}

/* The text of the canvas's one item tagged "readout"; "(none)" without one, "(many)" with more. */
static char *readout_text(App *app)
{
    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "find", "withtag", "readout");
    StrList l = tkc_result_list(tk);
    char *text = NULL;
    if (l.n == 1) {
        TKC(tk, app->canvas, "itemcget", l.v[0], "-state");
        CHECK_STR_EQ(tkc_result(tk), "disabled");
        TKC(tk, app->canvas, "itemcget", l.v[0], "-text");
        text = util_xstrdup(tkc_result(tk));
    } else {
        text = util_xstrdup(l.n ? "(many)" : "(none)");
    }
    strlist_free(&l);
    return text;
}

static bool readout_is(App *app, const char *expected)
{
    char *got = readout_text(app);
    bool ok = !strcmp(got, expected);
    if (!ok) fprintf(stderr, "app_canvas: readout \"%s\", expected \"%s\"\n", got, expected);
    free(got);
    return ok;
}

/* the event as Tk delivers it to the canvas of the withdrawn root ("winfo id" gives it a window) */
static void canvas_event(App *app, const char *seq, double x, double y)
{
    char sx[32], sy[32];
    snprintf(sx, sizeof sx, "%.0f", x);
    snprintf(sy, sizeof sy, "%.0f", y);
    TKC(app->tk, "winfo", "id", app->canvas);
    TKC(app->tk, "event", "generate", app->canvas, seq, "-x", sx, "-y", sy);
}

static void test_the_hover_readout_names_the_place_and_the_box(App *app)
{
    HitBox *ahb = NULL, *bhb = NULL;
    double px = 0.0, py = 0.0;
    bool ready = two_overlapping_boxes(app, &ahb, &bhb, &px, &py);
    CHECK(ready);
    if (!ready) return;
    CHECK(readout_is(app, "(none)"));
    /* origin (250, 350), zoom 2, no 4:3: the overlap's middle (270, 260) is X 10, Y -45 */
    CHECK(dbl_near(px, 270.0, 1e-9) && dbl_near(py, 260.0, 1e-9));
    canvas_event(app, "<Motion>", px, py);
    CHECK(readout_is(app, "x 10  y -45   atck_box (+1)"));
    CHECK(find_screen_rect(app, "readout") == NULL);

    /* a redraw keeps it, on top; the click there takes body_box0 after atck_box, and the readout says so */
    click_at(app, px, py);
    click_at(app, px, py);
    CHECK_STR_EQ(app->selected_box_slot, "body_box0");
    CHECK(readout_is(app, "x 10  y -45   body_box0 (+1)"));
    TKC(app->tk, app->canvas, "find", "all");
    StrList all = tkc_result_list(app->tk);
    TKC(app->tk, app->canvas, "find", "withtag", "readout");
    CHECK(all.n > 1 && !strcmp(all.v[all.n - 1], tkc_result(app->tk)));
    strlist_free(&all);

    /* empty space: the place alone; Face Right mirrors X as the box form does */
    canvas_event(app, "<Motion>", 20.0, 30.0);
    CHECK(readout_is(app, "x -115  y -160"));
    tkc_var_set(app->tk, app->var_face_right, "1");
    app_redraw_canvas(app);
    CHECK(readout_is(app, "x 115  y -160"));

    canvas_event(app, "<Leave>", 20.0, 30.0);
    CHECK(readout_is(app, "(none)"));
    app_redraw_canvas(app);
    CHECK(readout_is(app, "(none)"));
}

static void test_hover_sets_the_cursor_of_the_handle(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    app_resolve_box_for_slot(app, fb, "atck_box", &hb);
    CHECK(hb != NULL);
    if (hb) {
        hb->x = 0;
        hb->y = -50;
        hb->w = 30;
        hb->h = 30;
        app->origin_px_x = 250.0;
        app->origin_px_y = 350.0;
        tkc_var_set_int(app->tk, app->var_zoom, 2);
        tkc_var_set(app->tk, app->var_aspect_43, "0");
        app_redraw_canvas(app);
        const AppBoxRect *r = find_screen_rect(app, "atck_box");
        CHECK(r != NULL);
        if (r) {
            double x0 = r->x0, y0 = r->y0, x1 = r->x1, y1 = r->y1;
            double xm = (x0 + x1) / 2.0, ym = (y0 + y1) / 2.0;
            const struct {
                double x, y;
                const char *cursor;
            } cases[] = {
                {x0, y0, "size_nw_se"},         {x1, y1, "size_nw_se"},         {x1, y0, "size_ne_sw"},
                {x0, y1, "size_ne_sw"},         {xm, y0, "sb_v_double_arrow"},  {xm, y1, "sb_v_double_arrow"},
                {x0, ym, "sb_h_double_arrow"},  {x1, ym, "sb_h_double_arrow"},  {xm, ym, "fleur"},
                {x0 - 200.0, y0 - 200.0, ""},
            };
            for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
                app_on_canvas_hover(app, cases[i].x, cases[i].y);
                TKC(app->tk, app->canvas, "cget", "-cursor");
                CHECK_STR_EQ(tkc_result(app->tk), cases[i].cursor);
            }
        }
    }
}

static void test_pan_moves_the_origin(App *app)
{
    app->origin_px_x = 280.0;
    app->origin_px_y = 380.0;
    app_on_canvas_pan_start(app, 100.0, 120.0);
    app_on_canvas_pan_move(app, 145.5, 90.0);
    CHECK(dbl_near(app->origin_px_x, 325.5, 1e-9));
    CHECK(dbl_near(app->origin_px_y, 350.0, 1e-9));
    CHECK(app->drag_mode == NULL);
}

static void test_trajectory_and_ai_range_items(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CHECK(app->char_data->hit_data.n > 0 && app->char_data->hit_boxes.n > 2);
    app->current_atck_no = 0;
    HitData *hd = &app->char_data->hit_data.v[0];
    hd->range_box = 1;
    hd->range_box2 = 2;
    hd->damage_type = 1;
    hd->power = 8;
    hd->vector = 4;

    app->origin_px_x = 280.0;
    app->origin_px_y = 380.0;
    tkc_var_set_int(app->tk, app->var_zoom, 3);
    tkc_var_set(app->tk, app->var_aspect_43, "1");
    tkc_var_set(app->tk, app->var_face_right, "1");
    tkc_var_set(app->tk, app->var_show_range, "1");
    tkc_var_set(app->tk, app->var_show_traj, "1");
    app_redraw_canvas(app);

    const AppBoxRect *atk = find_screen_rect(app, "atck_box");
    CHECK(atk != NULL);
    double sx = 3.0, sy = 3.0 * (CONST_DOT_Y_SCALE / CONST_DOT_X_SCALE);
    double start_px = atk ? (atk->x0 + atk->x1) / 2.0 : 280.0 + 30.0 * sx;
    double start_py = atk ? (atk->y0 + atk->y1) / 2.0 : 380.0 - 50.0 * sy;
    int64_t ang_idx = (40 - (hd->vector & 31)) & 31;
    double ang_rad = (double)ang_idx * (2.0 * TEST_PI / 32.0);
    double pow_val = (double)constants_dm_pow_tbl[hd->power & 15];
    double vx_d = pow_val * cos(ang_rad) / 150.0;
    double vy_d = pow_val * sin(ang_rad) / 125.0;
    double disp_vx = vx_d * -1.0;
    double disp_vy = -vy_d;
    double exp_ax = start_px + disp_vx * 5.0 * sx;
    double exp_ay = start_py + disp_vy * 5.0 * sy;

    double exp_pts[32];
    size_t n_pts = 0;
    for (int t = 0; t < 46; t += 3) {
        double px_arc = start_px + disp_vx * (double)t * sx;
        double py_arc = start_py + (disp_vy * (double)t + 0.5 * 0.375 * (double)t * (double)t) * sy;
        exp_pts[n_pts++] = px_arc;
        exp_pts[n_pts++] = py_arc;
        if (py_arc > app->origin_px_y + 20.0) break;
    }

    Tkc *tk = app->tk;
    TKC(tk, app->canvas, "find", "all");
    StrList items = tkc_result_list(tk);
    int range_rects = 0, arrow_lines = 0, arc_lines = 0;
    for (size_t i = 0; i < items.n; i++) {
        TKC(tk, app->canvas, "type", items.v[i]);
        char *typ = util_xstrdup(tkc_result(tk));
        if (!strcmp(typ, "rectangle")) {
            TKC(tk, app->canvas, "itemcget", items.v[i], "-dash");
            char *dash = util_xstrdup(tkc_result(tk));
            TKC(tk, app->canvas, "itemcget", items.v[i], "-outline");
            char *outl = util_xstrdup(tkc_result(tk));
            if (!strcmp(dash, "3 4") && !strcmp(outl, theme_c(app->theme, "range_box"))) range_rects++;
            free(dash);
            free(outl);
        } else if (!strcmp(typ, "line")) {
            TKC(tk, app->canvas, "itemcget", items.v[i], "-arrow");
            char *arr = util_xstrdup(tkc_result(tk));
            TKC(tk, app->canvas, "itemcget", items.v[i], "-dash");
            char *dash = util_xstrdup(tkc_result(tk));
            if (!strcmp(arr, "last")) {
                arrow_lines++;
                TKC(tk, app->canvas, "coords", items.v[i]);
                StrList cs = tkc_result_list(tk);
                CHECK_INT_EQ(cs.n, 4);
                if (cs.n == 4) {
                    CHECK(dbl_near(strtod(cs.v[0], NULL), start_px, 1e-6));
                    CHECK(dbl_near(strtod(cs.v[1], NULL), start_py, 1e-6));
                    CHECK(dbl_near(strtod(cs.v[2], NULL), exp_ax, 1e-6));
                    CHECK(dbl_near(strtod(cs.v[3], NULL), exp_ay, 1e-6));
                }
                strlist_free(&cs);
            } else if (!strcmp(dash, "3 3")) {
                arc_lines++;
                TKC(tk, app->canvas, "coords", items.v[i]);
                StrList cs = tkc_result_list(tk);
                CHECK_INT_EQ(cs.n, n_pts);
                for (size_t k = 0; k < cs.n && k < n_pts; k++)
                    CHECK(dbl_near(strtod(cs.v[k], NULL), exp_pts[k], 1e-6));
                strlist_free(&cs);
            }
            free(arr);
            free(dash);
        }
        free(typ);
    }
    strlist_free(&items);
    CHECK_INT_EQ(range_rects, 2);
    CHECK_INT_EQ(arrow_lines, 1);
    CHECK_INT_EQ(arc_lines, n_pts >= 4 ? 1 : 0);

    /* Non-knockback damage_type draws neither arrow nor arc (13, a slide on the ground and in the air; Sweep (4) launches
       an opponent in the air, so it draws them) */
    hd->damage_type = 13;
    app_redraw_canvas(app);
    TKC(tk, app->canvas, "find", "all");
    items = tkc_result_list(tk);
    int traj_after = 0;
    for (size_t i = 0; i < items.n; i++) {
        TKC(tk, app->canvas, "type", items.v[i]);
        if (!strcmp(tkc_result(tk), "line")) {
            TKC(tk, app->canvas, "itemcget", items.v[i], "-arrow");
            if (!strcmp(tkc_result(tk), "last")) traj_after++;
        }
    }
    strlist_free(&items);
    CHECK_INT_EQ(traj_after, 0);
}

static void test_layers_hide_their_boxes(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    app_redraw_canvas(app);
    CHECK(find_screen_rect(app, "atck_box") != NULL);

    app_toggle_layer(app, 1);
    CHECK(!tkc_var_get_bool(app->tk, app->var_show_layer[0]));
    CHECK(find_screen_rect(app, "atck_box") == NULL);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Layer 1 (atck_box): hidden.");

    CHECK(app_press_key(app, "Key-1", app->canvas, 0));
    CHECK(tkc_var_get_bool(app->tk, app->var_show_layer[0]));
    CHECK(find_screen_rect(app, "atck_box") != NULL);
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Layer 1 (atck_box): shown.");

    tkc_var_set(app->tk, app->var_zoom, "");
    CHECK(app_press_key(app, "Key-1", app->canvas, 0));
    CHECK(!tkc_var_get_bool(app->tk, app->var_show_layer[0]));
    app_test_check_reported(app, "Expected a number but got \"\""); /* the redraw could not read the zoom */

    /* Zoom keys clamp 1..8 and set status */
    tkc_var_set_int(app->tk, app->var_zoom, 3);
    CHECK(app_press_key(app, "plus", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "4");
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Zoom 4.");
    CHECK(app_press_key(app, "minus", app->canvas, 0));
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_zoom), "3");
    CHECK_STR_EQ(tkc_var_get(app->tk, app->var_status), "Zoom 3.");
}

static void test_generated_button_events_reach_the_handlers(App *app)
{
    bool picked = pick_frame_with_atck_box(app);
    CHECK(picked);
    if (picked) {
        Tkc *tk = app->tk;
        FrameBox *fb = app_get_frame_box(app, app_current_frame(app)->box);
        HitBox *hb = NULL;
        app_resolve_box_for_slot(app, fb, "atck_box", &hb);
        CHECK(hb != NULL);
        if (hb) {
            *hb = (HitBox){.x = 0, .w = 10, .y = -20, .h = 10};
            app->selected_box_slot = "push_box";
            tkc_var_set(tk, app->var_hb_slot, "push_box");
            tkc_var_set(tk, app->var_show_layer[7], "0");
            tkc_var_set(tk, app->var_clone_shared, "0");
            tkc_var_set(tk, app->var_aspect_43, "0");
            tkc_var_set(tk, app->var_face_right, "1");
            tkc_var_set_int(tk, app->var_zoom, 2);

            TKC(tk, app->workspaces, "select");
            char *tab = util_xstrdup(tkc_result(tk)); /* the tab goes back when the test ends */
            TKC(tk, app->workspaces, "select", app->ws_move);
            TKC(tk, "wm", "deiconify", ".");
            TKC(tk, "update");
            TKC(tk, "winfo", "viewable", app->canvas);
            CHECK_STR_EQ(tkc_result(tk), "1");

            app->origin_px_x = 80.0;
            app->origin_px_y = 100.0;
            app_redraw_canvas(app);
            size_t undo_before = app->undo_stack.n;

            TKC(tk, "event", "generate", app->canvas, "<ButtonPress-1>", "-x", "80", "-y", "60");
            CHECK_STR_EQ(app->selected_box_slot, "atck_box");
            CHECK_STR_EQ(tkc_var_get(tk, app->var_hb_slot), "atck_box");
            CHECK_STR_EQ(app->drag_mode, "move");
            TKC(tk, "focus", "-lastfor", ".");
            CHECK_STR_EQ(tkc_result(tk), app->canvas);

            TKC(tk, "event", "generate", app->canvas, "<Motion>", "-state", "256", "-x", "92", "-y", "60");
            CHECK(app->drag_moved);
            CHECK_INT_EQ(hb->x, -6);
            CHECK_INT_EQ(app->undo_stack.n, undo_before);

            TKC(tk, "event", "generate", app->canvas, "<ButtonRelease-1>", "-x", "92", "-y", "60");
            CHECK(app->drag_mode == NULL);
            CHECK(app->drag_pre_snapshot == NULL);
            CHECK_INT_EQ(app->undo_stack.n, undo_before + 1);

            TKC(tk, "wm", "withdraw", ".");
            TKC(tk, app->workspaces, "select", tab);
            free(tab);
        }
    }
}

static void test_the_canvas_has_its_twelve_bindings(App *app)
{
    Tkc *tk = app->tk;
    CHECK(app->canvas != NULL);
    TKC(tk, "bind", app->canvas, "<ButtonPress-1>");
    const char *b1 = tkc_result(tk);
    CHECK(b1[0] != '\0');
    CHECK(strchr(b1, '\n') != NULL); /* two-command "+" chain: focus_set then lpress */

    static const char *const seqs[] = {
        "<B1-Motion>",       "<ButtonRelease-1>", "<Motion>",    "<ButtonPress-3>",
        "<B3-Motion>",       "<ButtonPress-2>",   "<B2-Motion>", "<Configure>", "<Leave>", "<MouseWheel>",
    };
    for (size_t i = 0; i < sizeof seqs / sizeof seqs[0]; i++) {
        TKC(tk, "bind", app->canvas, seqs[i]);
        CHECK(tkc_result(tk)[0] != '\0');
    }
}

/* ---- Review focus (c): sprite cache image deletion ---- */

static void test_oversized_zoom_skips_the_sprite_and_recovers(App *app)
{
    bool picked = pick_frame_with_atck_box(app);
    CHECK(picked);
    if (picked) {
        CGFrame *fr = app_current_frame(app);
        fr->spr = 0;
        ensure_archive(app);
        spy_install(true, false);
        app_clear_sprite_cache(app);
        size_t base = count_tk_images(app->tk);

        tkc_var_set(app->tk, app->var_aspect_43, "0");
        tkc_var_set_int(app->tk, app->var_zoom, 65536);
        app_redraw_canvas(app);
        CHECK_INT_EQ(g_spy.count, 1);
        CHECK_INT_EQ(smap_len(&app->sprite_cache), 0);
        CHECK_INT_EQ(count_tk_images(app->tk), base);
        CHECK_INT_EQ(app->box_screen_rects.n, 0);

        tkc_var_set_int(app->tk, app->var_zoom, 2);
        app_redraw_canvas(app);
        CHECK_INT_EQ(g_spy.count, 2);
        CHECK_INT_EQ(smap_len(&app->sprite_cache), 1);
        CHECK_INT_EQ(count_tk_images(app->tk), base + 1);
        CHECK(find_screen_rect(app, "atck_box") != NULL);

        TKC(app->tk, app->canvas, "find", "all");
        StrList items = tkc_result_list(app->tk);
        size_t images = 0;
        for (size_t i = 0; i < items.n; i++) {
            TKC(app->tk, app->canvas, "type", items.v[i]);
            if (!strcmp(tkc_result(app->tk), "image")) images++;
        }
        strlist_free(&items);
        CHECK_INT_EQ(images, 1);
        spy_restore();
    }
}

static void test_clearing_the_cache_deletes_its_images(App *app)
{
    ensure_archive(app);
    spy_install(true, false);
    app_clear_sprite_cache(app);
    size_t base = count_tk_images(app->tk);
    app_redraw_canvas(app);
    CHECK(smap_len(&app->sprite_cache) >= 1);
    CHECK_INT_EQ(count_tk_images(app->tk), base + smap_len(&app->sprite_cache));

    app_clear_sprite_cache(app);
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 0);
    CHECK_INT_EQ(count_tk_images(app->tk), base);
    spy_restore();
}

static void test_the_cache_is_cleared_before_the_insert_past_250_entries(App *app)
{
    ensure_archive(app);
    app_clear_sprite_cache(app);
    size_t base = count_tk_images(app->tk);
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (fr && app->pl_archive) {
        /* A render returning false caches nothing */
        spy_install(false, true);
        app_redraw_canvas(app);
        CHECK_INT_EQ(smap_len(&app->sprite_cache), 0);
        CHECK_INT_EQ(count_tk_images(app->tk), base);
        spy_restore();

        /* Fill 251 entries (0..250): > 250 is not hit yet on entry 250 */
        spy_install(true, false);
        int64_t orig_spr = fr->spr;
        for (int64_t i = 0; i <= 250; i++) {
            fr->spr = i;
            app_redraw_canvas(app);
        }
        CHECK_INT_EQ(smap_len(&app->sprite_cache), 251);
        CHECK_INT_EQ(count_tk_images(app->tk), base + 251);

        /* 252nd distinct key sees len > 250, clears all 251 images, then inserts the new one */
        fr->spr = 251;
        app_redraw_canvas(app);
        CHECK_INT_EQ(smap_len(&app->sprite_cache), 1);
        CHECK_INT_EQ(count_tk_images(app->tk), base + 1);
        fr->spr = orig_spr;
        spy_restore();
    }
}

static void test_a_character_palette_or_form_change_clears_the_cache(App *app)
{
    ensure_archive(app);
    spy_install(true, false);
    app_clear_sprite_cache(app);
    size_t base = count_tk_images(app->tk);
    /* Populate 3 cache entries by varying zoom */
    for (int z = 1; z <= 3; z++) {
        tkc_var_set_int(app->tk, app->var_zoom, z);
        app_redraw_canvas(app);
    }
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 3);
    CHECK_INT_EQ(count_tk_images(app->tk), base + 3);

    /* Palette change clears the cache (3 -> 0 -> 1 redrawn) */
    TKC(app->tk, app->cb_pal, "current", "1");
    app_on_palette_selected(app);
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 1);
    CHECK_INT_EQ(count_tk_images(app->tk), base + 1);

    /* Add another entry, then form change clears it */
    tkc_var_set_int(app->tk, app->var_zoom, 2);
    app_redraw_canvas(app);
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 2);
    app_set_form(app, 1);
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 1);
    CHECK_INT_EQ(count_tk_images(app->tk), base + 1);

    /* Add another entry, then character change clears it */
    tkc_var_set_int(app->tk, app->var_zoom, 4);
    app_redraw_canvas(app);
    CHECK_INT_EQ(smap_len(&app->sprite_cache), 2);
    CHECK(app_test_load_char(app, 0x00)); /* the load of another character */
    CHECK(smap_len(&app->sprite_cache) <= 1);
    CHECK_INT_EQ(count_tk_images(app->tk), base + smap_len(&app->sprite_cache));
    spy_restore();
    TKC(app->tk, app->cb_pal, "current", "0"); /* the load keeps the palette: back to the first */
    app_on_palette_selected(app);
}

static void test_app_free_deletes_the_images_before_or_after_tkc_free(void)
{
    /* Before tkc_free: images are deleted from Tk */
    int errors = 0;
    Tkc *tk1 = app_test_open_tk(&errors);
    CHECK(tk1 != NULL);
    if (tk1) {
        size_t base = count_tk_images(tk1);
        App *app1 = app_test_open_app(tk1);
        ensure_archive(app1);
        spy_install(true, false);
        app_redraw_canvas(app1);
        CHECK(count_tk_images(tk1) > base);
        app_free(app1);
        spy_restore();
        CHECK_INT_EQ(count_tk_images(tk1), base);
        tkc_free(tk1);
        CHECK_INT_EQ(errors, 0);
    }

    /* After tkc_free: app_free must not touch the freed Tkc or crash */
    errors = 0;
    Tkc *tk2 = app_test_open_tk(&errors);
    CHECK(tk2 != NULL);
    if (tk2) {
        App *app2 = app_test_open_app(tk2);
        ensure_archive(app2);
        spy_install(true, false);
        app_redraw_canvas(app2);
        CHECK(smap_len(&app2->sprite_cache) >= 1);
        tkc_free(tk2);
        app_free(app2);
        spy_restore();
        CHECK_INT_EQ(errors, 0);
    }
}

/* ---- Review focus (e): Python float formatting for canvas coordinates ---- */

static void test_box_coords_read_back_as_python_computes_them(App *app)
{
    CHECK(pick_frame_with_atck_box(app));
    CGFrame *fr = app_current_frame(app);
    FrameBox *fb = app_get_frame_box(app, fr->box);
    HitBox *hb = NULL;
    app_resolve_box_for_slot(app, fb, "atck_box", &hb);
    CHECK(hb != NULL);
    if (hb) {
        app->origin_px_x = 280.5;
        app->origin_px_y = 380.0;
        tkc_var_set_int(app->tk, app->var_zoom, 3);
        tkc_var_set(app->tk, app->var_aspect_43, "1");
        tkc_var_set(app->tk, app->var_face_right, "1");
        app->selected_box_slot = "atck_box";
        app_redraw_canvas(app);

        double sx = 3.0;
        double sy = 3.0 * (CONST_DOT_Y_SCALE / CONST_DOT_X_SCALE);
        double nx = (double)-hb->x;
        double ny = (double)hb->y;
        double exp_c[4] = {
            280.5 + (nx - (double)hb->w) * sx,
            380.0 + (ny - (double)hb->h) * sy,
            280.5 + (nx + (double)hb->w) * sx,
            380.0 + (ny + (double)hb->h) * sy,
        };
        char *exp_s[4];
        for (int k = 0; k < 4; k++) exp_s[k] = pyfloat_repr(exp_c[k]);

        Tkc *tk = app->tk;
        TKC(tk, app->canvas, "find", "all");
        StrList items = tkc_result_list(tk);
        bool matched = false;
        for (size_t i = 0; i < items.n; i++) {
            TKC(tk, app->canvas, "type", items.v[i]);
            if (strcmp(tkc_result(tk), "rectangle")) continue;
            TKC(tk, app->canvas, "itemcget", items.v[i], "-outline");
            if (strcmp(tkc_result(tk), APP_BOX_COLORS[0].color)) continue;
            TKC(tk, app->canvas, "itemcget", items.v[i], "-width");
            double w = strtod(tkc_result(tk), NULL);
            if (!dbl_near(w, 3.0, 1e-6)) continue;
            TKC(tk, app->canvas, "coords", items.v[i]);
            StrList cs = tkc_result_list(tk);
            CHECK_INT_EQ(cs.n, 4);
            if (cs.n == 4) {
                for (int k = 0; k < 4; k++) CHECK_STR_EQ(cs.v[k], exp_s[k]);
                matched = true;
            }
            strlist_free(&cs);
            break;
        }
        strlist_free(&items);
        for (int k = 0; k < 4; k++) free(exp_s[k]);
        CHECK(matched);
    }
}

/* ---- Review focus (f): no pile-up across 200 redraws ---- */

static void test_200_redraws_leave_no_pile_up(App *app)
{
    app_redraw_canvas(app);
    size_t items_first = count_canvas_items(app->tk, app->canvas);
    for (int i = 0; i < 200; i++) app_redraw_canvas(app);
    CHECK_INT_EQ(count_canvas_items(app->tk, app->canvas), items_first);
    CHECK(count_tk_images(app->tk) <= 251);
}

/* ---- one editor for the suite (app_test.h) ----
 *
 * app_test_shared_end puts the character's data back, but not what these tests leave in the window: the viewer's
 * variables (zoom, 4:3, facing, layers, range, trajectory, clone, slot), the selected slot and stance and the origin
 * and the sprite cache. run_on keeps the first ones and puts them back, empties the cache (the spy renders put fake
 * images in it) and centres the view again, as a load does. */
typedef struct {
    char *zoom, *aspect, *face, *clone, *range, *traj, *slot, *layers[8];
    const char *selected_slot;
    int selected_stance;
    int64_t atck_no;
} CanvasUi;

static char *ui_get(App *app, const char *var)
{
    return util_xstrdup(tkc_var_get(app->tk, var));
}

static void ui_put(App *app, const char *var, char **value)
{
    tkc_var_set(app->tk, var, *value);
    free(*value);
    *value = NULL;
}

static void ui_take(App *app, CanvasUi *ui)
{
    ui->zoom = ui_get(app, app->var_zoom);
    ui->aspect = ui_get(app, app->var_aspect_43);
    ui->face = ui_get(app, app->var_face_right);
    ui->clone = ui_get(app, app->var_clone_shared);
    ui->range = ui_get(app, app->var_show_range);
    ui->traj = ui_get(app, app->var_show_traj);
    ui->slot = ui_get(app, app->var_hb_slot);
    for (int i = 0; i < 8; i++) ui->layers[i] = ui_get(app, app->var_show_layer[i]);
    ui->selected_slot = app->selected_box_slot;
    ui->selected_stance = app->selected_push_stance;
    ui->atck_no = app->current_atck_no;
}

static void ui_give_back(App *app, CanvasUi *ui)
{
    ui_put(app, app->var_zoom, &ui->zoom);
    ui_put(app, app->var_aspect_43, &ui->aspect);
    ui_put(app, app->var_face_right, &ui->face);
    ui_put(app, app->var_clone_shared, &ui->clone);
    ui_put(app, app->var_show_range, &ui->range);
    ui_put(app, app->var_show_traj, &ui->traj);
    ui_put(app, app->var_hb_slot, &ui->slot);
    for (int i = 0; i < 8; i++) ui_put(app, app->var_show_layer[i], &ui->layers[i]);
    app->selected_box_slot = ui->selected_slot;
    app->selected_push_stance = ui->selected_stance;
    app->current_atck_no = ui->atck_no;
}

/* Runs one test on the suite's editor showing character id, then hands the editor back. */
/* A drag that cannot make its box private says why in the status line and the Output pane (it went only to stderr
 * before). */
static void test_a_drag_that_cannot_start_reports_why(App *app)
{
    CGFrame *fr = app_current_frame(app);
    CHECK(fr != NULL);
    if (!fr) return;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[0];
    tkc_var_set(app->tk, app->var_clone_shared, "1");
    int64_t box = fr->box;
    int64_t bad = (int64_t)app->char_data->frame_boxes.n + 3;
    fr->box = bad;
    app->drag_cloned_done = false;
    app_ensure_unshared_for_drag(app);
    fr->box = box;
    app->drag_cloned_done = false;
    char want[96];
    snprintf(want, sizeof want, "Drag not started: the frame's FrameBox #%lld is not in the table", (long long)bad);
    app_test_check_reported(app, want);
}

/* A drag changes the frame on show only (the user's ruling of 2026-12-14): Juggernaut's jumping HP names FrameBox 87 on
 * its frames 3 to 10, and with Clone Shared on Edit on the frame dragged gets its own row; off, all eight change. */
static void test_a_drag_changes_the_frame_on_show_only(App *app)
{
    const ActionEntry *act = NULL;
    for (size_t i = 0; i < app->char_data->actions.n && !act; i++)
        if (app->char_data->actions.v[i].seq_name && !strcmp(app->char_data->actions.v[i].seq_name, "pl29_jump_p_02"))
            act = &app->char_data->actions.v[i];
    CHECK(act != NULL);
    if (!act || !app_jump_to_state(app, act->group, act->anim_idx, false)) return;
    const int64_t base = app_current_state_first_frame(app);
    for (int on = 1; on >= 0; on--) {
        tkc_var_set(app->tk, app->var_clone_shared, on ? "1" : "0");
        app->current_frame_idx = base + 5;
        app->current_tick_in_frame = 0;
        app_strip_sel_reset(app);
        CGFrame *fr = app_current_frame(app);
        CHECK(fr != NULL && fr->box == 87);
        if (!fr || fr->box != 87) return;
        const char *slot = NULL;
        int64_t hb = 0;
        for (size_t s = 0; s < 7 && !slot; s++) {
            hb = app_get_slot_raw(app, &app->char_data->frame_boxes.v[87], APP_BOX_SLOT_ORDER[s]) & CONST_BOX_MASK;
            if (hb > 0) slot = APP_BOX_SLOT_ORDER[s];
        }
        CHECK(slot != NULL);
        if (!slot) return;
        app->selected_box_slot = slot;
        tkc_var_set(app->tk, app->var_hb_slot, slot);
        app_sync_frame_to_ui(app);
        app_redraw_canvas(app);
        const AppBoxRect *r = NULL;
        for (size_t i = 0; i < app->box_screen_rects.n && !r; i++)
            if (!strcmp(app->box_screen_rects.v[i].slot, slot)) r = &app->box_screen_rects.v[i];
        CHECK(r != NULL);
        if (!r) return;
        const double xm = (r->x0 + r->x1) / 2.0, ym = (r->y0 + r->y1) / 2.0;
        const HitBox before = app->char_data->hit_boxes.v[hb];
        const size_t n_fb = app->char_data->frame_boxes.n, n_hb = app->char_data->hit_boxes.n;
        const size_t depth = app->undo_stack.n;
        app_on_canvas_lpress(app, xm, ym);
        CHECK(app->drag_mode != NULL && !strcmp(app->drag_mode, "move"));
        app_on_canvas_ldrag(app, xm + 10.0, ym);
        app_on_canvas_ldrag(app, xm + 24.0, ym);
        app_on_canvas_lrelease(app);
        CHECK_INT_EQ(app->undo_stack.n, depth + 1);
        size_t frames = 0;
        CGFrame **frs = app_current_frames(app, &frames);
        for (int i = 3; i <= 10; i++) CHECK_INT_EQ(frs[base + i]->box, on && i == 5 ? (int64_t)n_fb : 87);
        free(frs);
        CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb + (size_t)on);
        const int64_t shown = app_get_slot_raw(app, &app->char_data->frame_boxes.v[app_current_frame(app)->box], slot) &
                              CONST_BOX_MASK;
        CHECK(on ? shown != hb : shown == hb); /* the frame's own HitBox row (a free one) or the shared one */
        CHECK(app->char_data->hit_boxes.v[shown].x != before.x);
        const char *status = tkc_var_get(app->tk, app->var_status);
        if (on) {
            char want[192];
            snprintf(want, sizeof want,
                     "Moved %s on this frame. FrameBox cloned because 7 other frames use it. HitBox cloned because other "
                     "FrameBoxes use it. Ctrl+Z to undo.",
                     app_undo_box_name("", slot));
            CHECK_STR_EQ(status, want);
            CHECK(!memcmp(&app->char_data->hit_boxes.v[hb], &before, sizeof before)); /* the other seven's box */
        } else {
            CHECK(strstr(status, "cloned") == NULL);
        }
        app_undo(app);
        CHECK_INT_EQ(app->char_data->frame_boxes.n, n_fb);
        CHECK_INT_EQ(app->char_data->hit_boxes.n, n_hb);
        frs = app_current_frames(app, &frames);
        for (int i = 3; i <= 10; i++) CHECK_INT_EQ(frs[base + i]->box, 87);
        free(frs);
        CHECK(!memcmp(&app->char_data->hit_boxes.v[hb], &before, sizeof before));
    }
}

static void run_on(int id, void (*test)(App *))
{
    App *app = app_test_shared_get(id);
    if (!app) return;
    CanvasUi ui;
    ui_take(app, &ui);
    test(app);
    ui_give_back(app, &ui);
    app_on_canvas_leave(app); /* the pointer leaves the canvas: no hover readout for the next test */
    app_clear_sprite_cache(app);
    app_center_canvas(app);
    app_test_shared_end();
}

void suite_app_canvas(void)
{
    /* One editor for the suite, the tests in an order that keeps a character on screen as long as it can: Ryu (loaded by
     * app_new), then Sakura (the end of the view test loads it), Ryu again (the end of the cache test loads it),
     * Akuma (the end of the centre test loads it) and Hiryu (the end of the Akuma tests, a load of its own). */
    run_on(0x00, test_pan_moves_the_origin);
    run_on(0x00, test_a_drag_that_cannot_start_reports_why);
    run_on(0x00, test_slot_helpers);
    run_on(0x00, test_the_canvas_has_its_twelve_bindings);
    run_on(0x00, test_clearing_the_cache_deletes_its_images);
    run_on(0x00, test_the_cache_is_cleared_before_the_insert_past_250_entries);
    run_on(0x00, test_200_redraws_leave_no_pile_up);
    run_on(0x00, test_zoom_and_aspect_centre_an_automatic_view);
    run_on(0x00, test_the_wheel_zooms_and_keeps_the_sprite_centred);
    run_on(0x00, test_the_view_follows_the_area_until_a_pan_by_hand); /* its load: Sakura */

    run_on(0x22, test_39_form_selector_changes_the_rendered_sprite);
    run_on(0x22, test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette);
    run_on(0x22, test_a_character_palette_or_form_change_clears_the_cache); /* its load: Ryu */

    run_on(0x00, test_center_puts_the_middle_of_the_sprite_on_the_middle_of_the_canvas); /* loads Sakura, then Akuma */

    run_on(0x1E, test_frames_and_moves_never_move_the_axis);
    run_on(0x1E, test_a_right_edge_drag_is_one_undo_step);
    run_on(0x1E, test_a_press_that_does_not_move_pushes_no_undo);
    run_on(0x1E, test_aspect_scales_follow_the_zoom_and_the_4_3_box);
    run_on(0x1E, test_dots_rect_mirrors_with_face_right);
    run_on(0x1E, test_handles_and_boxes_are_hit_in_the_python_order);
    run_on(0x1E, test_a_second_click_takes_the_next_box_under_the_pointer);
    run_on(0x1E, test_the_hover_readout_names_the_place_and_the_box);
    run_on(0x1E, test_hover_sets_the_cursor_of_the_handle);
    run_on(0x1E, test_trajectory_and_ai_range_items);
    run_on(0x1E, test_layers_hide_their_boxes);
    run_on(0x1E, test_generated_button_events_reach_the_handlers);
    run_on(0x1E, test_oversized_zoom_skips_the_sprite_and_recovers);
    run_on(0x1E, test_box_coords_read_back_as_python_computes_them);

    run_on(0x05, test_the_throw_box_is_drawn_purple_and_dashed_with_its_label);
    run_on(0x29, test_a_drag_changes_the_frame_on_show_only);
    app_test_shared_close();

    /* each opens its own editor, after the shared one is closed */
    test_a_load_before_the_canvas_has_a_size_is_centred_by_the_first_one(); /* the editor as app_new leaves it */
    test_a_shown_window_centres_the_sprite_by_itself(); /* a real window of a fixed size */
    test_app_free_deletes_the_images_before_or_after_tkc_free(); /* app_free before and after tkc_free */
}
