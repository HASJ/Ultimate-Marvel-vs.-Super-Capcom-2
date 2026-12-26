/* Suite app_move_preview_shots: the "Preview whole move" window of a move that spawns shots (app_move_preview.c: the
 * stage, the Boxes and Shots switches, the lanes under the strip, the status line) and of a move that spawns none (it
 * keeps what it showed before, as does one whose shots are only sparks or trails), through the widgets, on Guile (02), Ryu
 * (00), Cyclops (06) and Spider-Man (0c) loaded by the shared editor on a withdrawn
 * root. The window is found by walking the Tk tree (a toplevel of the root, its canvases and switches), so the checks use
 * what the user sees; the expectations come from the move's preview model (app_move_preview_model_of), which the window
 * is drawn from. Each test closes the window it opened and puts back the move. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "app_test.h"
#include "test.h"

void suite_app_move_preview_shots(void);

#define R(...) (TKC(tk, __VA_ARGS__), tkc_result(tk))

/* Picks the first editor move of the Move list whose label contains `label`, as the user does. */
static const EdMove *pick(App *app, const char *label)
{
    for (size_t i = 0; i < app->move_dd.n; i++) {
        const AppMoveDdRow *r = &app->move_dd.v[i];
        if (strcmp(r->kind, "move") || !r->em) continue;
        const EdMove *em = r->em;
        if (!strstr(em->label ? em->label : "", label)) continue;
        choice_model_set_current(&app->cb_move, (int)i);
        app_on_move_selected(app);
        return em;
    }
    fprintf(stderr, "app_move_preview_shots: no move %s\n", label);
    CHECK(0);
    return NULL;
}

/* The widgets of the open preview window. */
typedef struct {
    char win[128], stage[160], strip[160], status[160], shots[160], boxes[160];
    char dist[160], dummy[160], reset[160]; /* the distance label, the dummy's text and "Reset distance" (a move with shots) */
} Win;

static void walk(App *app, const char *w, Win *out)
{
    Tkc *tk = app->tk;
    TKC(tk, "winfo", "children", w);
    StrList ch = tkc_result_list(tk);
    for (size_t i = 0; i < ch.n; i++) {
        char cls[64]; /* R's result is valid until the next command */
        snprintf(cls, sizeof cls, "%s", R("winfo", "class", ch.v[i]));
        if (!strcmp(cls, "Canvas")) {
            if (!out->stage[0]) snprintf(out->stage, sizeof out->stage, "%s", ch.v[i]);
            else if (!out->strip[0]) snprintf(out->strip, sizeof out->strip, "%s", ch.v[i]);
        } else if (!strcmp(cls, "TLabel") && !out->status[0] && strstr(R(ch.v[i], "cget", "-text"), "Tick ")) {
            snprintf(out->status, sizeof out->status, "%s", ch.v[i]);
        } else if (!strcmp(cls, "TLabel") && !strncmp(R(ch.v[i], "cget", "-text"), "Distance D", 10)) {
            snprintf(out->dist, sizeof out->dist, "%s", ch.v[i]);
        } else if (!strcmp(cls, "TLabel") && (!strncmp(R(ch.v[i], "cget", "-text"), "Dummy:", 6) ||
                                               !strncmp(R(ch.v[i], "cget", "-text"), "No dummy", 8))) {
            snprintf(out->dummy, sizeof out->dummy, "%s", ch.v[i]);
        } else if (!strcmp(cls, "TButton") && !strcmp(R(ch.v[i], "cget", "-text"), "Reset distance")) {
            snprintf(out->reset, sizeof out->reset, "%s", ch.v[i]);
        } else if (!strcmp(cls, "TCheckbutton")) {
            const char *text = R(ch.v[i], "cget", "-text");
            if (!strcmp(text, "Shots")) snprintf(out->shots, sizeof out->shots, "%s", ch.v[i]);
            if (!strcmp(text, "Boxes")) snprintf(out->boxes, sizeof out->boxes, "%s", ch.v[i]);
        }
        walk(app, ch.v[i], out);
    }
    strlist_free(&ch);
}

/* The preview window of the root; false when none is open. */
static bool find_window(App *app, Win *out)
{
    Tkc *tk = app->tk;
    memset(out, 0, sizeof *out);
    TKC(tk, "winfo", "children", ".");
    StrList ch = tkc_result_list(tk);
    for (size_t i = 0; i < ch.n && !out->win[0]; i++)
        if (!strcmp(R("winfo", "class", ch.v[i]), "Toplevel")) {
            Win w = {0};
            snprintf(w.win, sizeof w.win, "%s", ch.v[i]);
            walk(app, ch.v[i], &w);
            if (w.stage[0] && w.strip[0]) *out = w;
        }
    strlist_free(&ch);
    return out->win[0] != 0;
}

/* The status line's text, malloc'ed. */
static char *status_text(App *app, const Win *w)
{
    Tkc *tk = app->tk;
    return util_xstrdup(R(w->status, "cget", "-text"));
}

static size_t count_tag(App *app, const char *canvas, const char *tag)
{
    Tkc *tk = app->tk;
    TKC(tk, canvas, "find", "withtag", tag);
    StrList l = tkc_result_list(tk);
    size_t n = l.n;
    strlist_free(&l);
    return n;
}

/* The items of a canvas, in order, as "type coords tags" lines, malloc'ed. fill and outline too, for the comparison. */
static char *dump_canvas(App *app, const char *canvas)
{
    Tkc *tk = app->tk;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "canvas %s x ", R(canvas, "cget", "-width")); /* R's result is valid until the next command */
    sb_printf(&sb, "%s\n", R(canvas, "cget", "-height"));
    TKC(tk, canvas, "find", "all");
    StrList l = tkc_result_list(tk);
    for (size_t i = 0; i < l.n; i++) {
        const char *type = R(canvas, "type", l.v[i]);
        sb_printf(&sb, "%s ", type);
        sb_printf(&sb, "%s ", R(canvas, "coords", l.v[i]));
        sb_printf(&sb, "tags=%s", R(canvas, "itemcget", l.v[i], "-tags"));
        if (!strcmp(type, "rectangle") || !strcmp(type, "line"))
            sb_printf(&sb, " fill=%s", R(canvas, "itemcget", l.v[i], "-fill"));
        if (!strcmp(type, "rectangle")) sb_printf(&sb, " outline=%s", R(canvas, "itemcget", l.v[i], "-outline"));
        sb_putc(&sb, '\n');
    }
    strlist_free(&l);
    return sb_take(&sb);
}

static double strip_w(App *app, const Win *w)
{
    Tkc *tk = app->tk;
    int n = atoi(R("winfo", "width", w->strip));
    return n > 1 ? n : 760;
}

/* The first and last x of item i of the items tagged `tag`, in the order they were made; false when there is none. */
static bool item_x(App *app, const char *canvas, const char *tag, size_t i, double *x0, double *x1)
{
    Tkc *tk = app->tk;
    TKC(tk, canvas, "find", "withtag", tag);
    StrList l = tkc_result_list(tk);
    bool ok = false;
    if (i < l.n) {
        TKC(tk, canvas, "coords", l.v[i]);
        StrList c = tkc_result_list(tk);
        if (c.n >= 4) {
            *x0 = atof(c.v[0]);
            *x1 = atof(c.v[2]);
            ok = true;
        }
        strlist_free(&c);
    }
    strlist_free(&l);
    return ok;
}

/* The text of the label of lane i, malloc'ed ("" when none). */
static char *lane_label(App *app, const Win *w, size_t i)
{
    Tkc *tk = app->tk;
    char tag[32];
    snprintf(tag, sizeof tag, "lane%zu", i);
    TKC(tk, w->strip, "find", "withtag", tag);
    StrList l = tkc_result_list(tk);
    char *text = util_xstrdup("");
    for (size_t k = 0; k < l.n; k++) {
        if (strcmp(R(w->strip, "type", l.v[k]), "text")) continue;
        free(text);
        text = util_xstrdup(R(w->strip, "itemcget", l.v[k], "-text"));
    }
    strlist_free(&l);
    return text;
}

static int32_t model_end(const MovePreview *m)
{
    int32_t end = m->total;
    for (size_t i = 0; i < m->shots.n; i++)
        if (m->shots.v[i].last_tick + 1 > end) end = m->shots.v[i].last_tick + 1;
    return end;
}

/* How many tracks the model has alive on a tick, counted from the spans alone. */
static int model_alive(const MovePreview *m, int32_t t)
{
    int n = 0;
    for (size_t i = 0; i < m->shots.n; i++) n += t >= m->shots.v[i].first_tick && t <= m->shots.v[i].last_tick;
    return n;
}

static bool open_preview(App *app, Win *w)
{
    Tkc *tk = app->tk;
    TKC(tk, app->btn_preview_move, "invoke");
    CHECK(app_move_preview_total(app) > 0);
    CHECK(find_window(app, w));
    return app_move_preview_total(app) > 0 && w->win[0];
}

/* A move that spawns shots (Guile's Sonic Boom, Ryu's Shinkuu Hadouken): the window has the stage and the lanes. */
static void check_shot_window(App *app, const char *label)
{
    Tkc *tk = app->tk;
    CHECK(pick(app, label) != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) return;
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL);
    if (!m) {
        app_close_move_preview(app);
        return;
    }
    CHECK(m->shots.n >= 1);
    int32_t end = model_end(m);
    double sw = strip_w(app, &w);
    fprintf(stderr, "app_move_preview_shots: %s: total %d, end %d, %zu shot tracks, anchor %d\n", label, m->total, end,
            m->shots.n, m->shots_anchor);
    for (size_t i = 0; i < m->shots.n; i++) {
        const MovePreviewShot *s = &m->shots.v[i];
        fprintf(stderr, "  track %zu: %s ticks %d..%d end %d why %s\n", i, s->stem, s->first_tick, s->last_tick, (int)s->end,
                s->why ? s->why : "-");
    }
    /* the stage: the ground, the screen's two edges, the attacker */
    app_move_preview_seek(app, 0);
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_ground"), 1);
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_edge"), 2);
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_fighter"), 1);
    /* the lanes: one per track (up to the 40 drawn), from the spawn tick to the last, labelled with how it ended */
    size_t lanes = m->shots.n < 40 ? m->shots.n : 40;
    CHECK_INT_EQ(count_tag(app, w.strip, "lane"), lanes);
    CHECK_INT_EQ(count_tag(app, w.strip, "lane_label"), lanes);
    for (size_t i = 0; i < lanes; i++) {
        const MovePreviewShot *s = &m->shots.v[i];
        double x0 = 0, x1 = 0;
        CHECK(item_x(app, w.strip, "lane", i, &x0, &x1));
        CHECK(fabs(x0 - (double)s->first_tick * sw / end) < 0.01);
        CHECK(fabs(x1 - (double)(s->last_tick + 1) * sw / end) < 0.01);
        char *label_text = lane_label(app, &w, i);
        const char *want = s->end == RR_SHOT_FREED ? "freed" : s->end == RR_SHOT_LEFT_SCREEN ? "left screen" :
                           s->end == RR_SHOT_LOST ? "lost: " : s->end == RR_SHOT_CUT ? "cut" : "run ended";
        const char *colon = strstr(label_text, ": ");
        CHECK(colon != NULL && !strncmp(colon + 2, want, strlen(want)));
        CHECK(!strncmp(label_text, s->stem, strlen(s->stem)));
        fprintf(stderr, "  lane %zu label: %s\n", i, label_text);
        free(label_text);
    }
    /* the line where the move itself ends */
    double mx0 = 0, mx1 = 0;
    CHECK(item_x(app, w.strip, "move_end", 0, &mx0, &mx1));
    CHECK(fabs(mx0 - (double)m->total * sw / end) < 0.01);
    /* the strip runs to the last tick of the longest track */
    CHECK_INT_EQ(app_move_preview_total(app), m->total);
    app_move_preview_seek(app, 9999);
    CHECK_INT_EQ(app_move_preview_tick(app), end - 1);
    /* the status line says how many shots are alive on each tick, counted from the tracks */
    for (int32_t t = 0; t < end; t += (end > 60 ? end / 30 : 1)) {
        app_move_preview_seek(app, t);
        char *st = status_text(app, &w);
        char want[48];
        snprintf(want, sizeof want, "Shots alive: %d", model_alive(m, t));
        CHECK(strstr(st, want) != NULL);
        char tick[48];
        snprintf(tick, sizeof tick, "Tick %d / %d", t + 1, end);
        CHECK(strstr(st, tick) != NULL);
        CHECK(t < m->total || strstr(st, "Move ended") != NULL);
        free(st);
    }
    /* on a tick where the model places a shot, its sprite or boxes are on the stage; the Boxes switch adds the boxes */
    int32_t placed = -1;
    for (int32_t t = 0; t < end && placed < 0; t++)
        for (size_t i = 0; i < m->shots.n; i++) {
            const MovePreviewShot *s = &m->shots.v[i];
            if (t < s->first_tick || t > s->last_tick) continue;
            const MovePreviewShotTick *q = NULL;
            for (size_t k = 0; k < s->ticks.n && s->ticks.v[k].tick <= t; k++) q = &s->ticks.v[k];
            if (q && q->x_known && q->y_known && q->dir >= 0 && q->row >= 0) {
                placed = t;
                break;
            }
        }
    fprintf(stderr, "  first tick with a placed shot: %d\n", placed);
    if (placed >= 0) {
        app_move_preview_seek(app, placed);
        size_t spr = count_tag(app, w.stage, "shot_sprite"), names = count_tag(app, w.stage, "shot_name");
        CHECK(spr + names >= 1);
        size_t boxes_off = count_tag(app, w.stage, "shot_box");
        CHECK(w.boxes[0] != 0);
        if (w.boxes[0]) TKC(tk, w.boxes, "invoke");
        size_t boxes_on = count_tag(app, w.stage, "shot_box");
        fprintf(stderr, "  tick %d: %zu sprites, %zu names, boxes off %zu on %zu\n", placed, spr, names, boxes_off, boxes_on);
        CHECK(boxes_on >= boxes_off);
        if (w.boxes[0]) TKC(tk, w.boxes, "invoke");
        CHECK_INT_EQ(count_tag(app, w.stage, "shot_box"), boxes_off);
        /* the Shots switch off hides the shots and the lanes (the attacker and the move's end stay), on brings them back */
        CHECK(w.shots[0] != 0);
        if (w.shots[0]) TKC(tk, w.shots, "invoke");
        CHECK_INT_EQ(count_tag(app, w.stage, "shot"), 0);
        CHECK_INT_EQ(count_tag(app, w.stage, "stage_fighter"), 1);
        CHECK_INT_EQ(count_tag(app, w.strip, "lane"), 0);
        CHECK_INT_EQ(count_tag(app, w.strip, "lane_label"), 0);
        CHECK_INT_EQ(count_tag(app, w.strip, "move_end"), 1);
        char *st = status_text(app, &w);
        CHECK(strstr(st, "Shots alive") == NULL);
        free(st);
        if (w.shots[0]) TKC(tk, w.shots, "invoke");
        CHECK_INT_EQ(count_tag(app, w.strip, "lane"), lanes);
        CHECK_INT_EQ(count_tag(app, w.stage, "shot_sprite"), spr);
    }
    app_close_move_preview(app);
    CHECK_INT_EQ(app_move_preview_total(app), 0);
}

static void test_guile_sonic_boom_has_the_stage_and_its_lanes(void)
{
    App *app = app_test_shared_get(0x02);
    CHECK(app != NULL);
    if (!app) return;
    check_shot_window(app, "Sonic Boom");
    app_test_shared_end();
}

static void test_ryu_shinkuu_hadouken_has_the_stage_and_its_lanes(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    check_shot_window(app, "Shinkuu Hadouken");
    app_test_shared_end();
}

static void test_akuma_fireballs_spawn_as_projectiles(void)
{
    App *app = app_test_shared_get(0x1e);
    CHECK(app != NULL);
    if (!app) return;
    const char *moves[] = {"Gou Hadouken (LP)", "Gou Hadouken (HP)",
                           "Zankuu Hadouken (LP)", "Zankuu Hadouken (HP)", "Gou Hadouken (H)"};
    for (size_t i = 0; i < sizeof moves / sizeof *moves; i++) {
        const EdMove *em = pick(app, moves[i]);
        if (!em) continue;
        Win w;
        if (open_preview(app, &w)) {
            fprintf(stderr, "app_move_preview_shots: %s\n", moves[i]);
            CHECK(w.shots[0] != 0);
            CHECK_INT_EQ(count_tag(app, w.strip, "lane"), 1);
            const MovePreview *m = app_move_preview_model_of(app, em);
            CHECK(m && m->shots.n == 1);
            if (m && m->shots.n == 1) {
                const MovePreviewShot *s = &m->shots.v[0];
                CHECK_INT_EQ(s->end, RR_SHOT_FREED);
                CHECK(s->ticks.n > 1);
                if (s->ticks.n > 1) {
                    const MovePreviewShotTick *first = &s->ticks.v[0];
                    const MovePreviewShotTick *next = &s->ticks.v[1];
                    CHECK_INT_EQ(first->atck, 1);
                    CHECK(first->x_known && first->y_known && next->x_known && next->y_known);
                    CHECK(first->x != next->x);
                }
            }
        }
        app_close_move_preview(app);
    }
    app_test_shared_end();
}

/* A move that spawns no shot keeps the window it had: the stage canvas 760 x 310 with the one fighter image, the strip 760
 * x 36 with one block per span and one band per countdown and nothing under it, the status line as before. */
static void test_a_move_without_shots_keeps_its_window(void)
{
    App *app = app_test_shared_get(0x02);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK(pick(app, "Forward Heavy Punch") != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) {
        app_test_shared_end();
        return;
    }
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL);
    if (m) {
        CHECK(m->shots.n == 0);
        CHECK(w.shots[0] == 0 && w.boxes[0] == 0); /* no switches */
        CHECK_STR_EQ(R(w.stage, "cget", "-height"), "310");
        CHECK_STR_EQ(R(w.strip, "cget", "-height"), "36");
        CHECK_INT_EQ(count_tag(app, w.strip, "lane"), 0);
        CHECK_INT_EQ(count_tag(app, w.strip, "move_end"), 0);
        CHECK_INT_EQ(count_tag(app, w.stage, "stage"), 0);
        int64_t ticks[3] = {0, m->total / 2, m->total - 1};
        for (int k = 0; k < 3; k++) {
            app_move_preview_seek(app, ticks[k]);
            char *st = status_text(app, &w);
            CHECK(strstr(st, "Shots alive") == NULL);
            free(st);
        }
        CHECK_INT_EQ(count_tag(app, w.strip, "cursor"), 1);
    }
    app_close_move_preview(app);
    app_test_shared_end();
}

/* Cyclops's Optic Blast (LP): the run loses both works of shl06_01 and does not know where they stand. The window never
 * draws them at a guessed place: the stage has no sprite of them, a note names them with "position not known", their lanes
 * are hatched over the ticks without a position and end with "lost: <reason>". */
static void test_a_shot_whose_position_is_not_known_is_never_drawn_at_a_guess(void)
{
    App *app = app_test_shared_get(0x06);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(pick(app, "Optic Blast (LP)") != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) {
        app_test_shared_end();
        return;
    }
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL && m->shots.n >= 1);
    if (m && m->shots.n >= 1) {
        double sw = strip_w(app, &w);
        int32_t end = model_end(m);
        size_t unknown_ticks = 0, lost = 0, checked = 0;
        for (size_t i = 0; i < m->shots.n && i < 40; i++) {
            const MovePreviewShot *s = &m->shots.v[i];
            lost += s->end == RR_SHOT_LOST;
            char *label_text = lane_label(app, &w, i);
            if (s->end == RR_SHOT_LOST) CHECK(strstr(label_text, ": lost: ") != NULL);
            free(label_text);
            for (int32_t t = s->first_tick; t <= s->last_tick; t++) {
                const MovePreviewShotTick *q = NULL;
                for (size_t k = 0; k < s->ticks.n && s->ticks.v[k].tick <= t; k++) q = &s->ticks.v[k];
                if (!q || (q->x_known && q->y_known && q->dir >= 0)) continue;
                unknown_ticks++;
                /* a hatched stretch of this lane covers the tick */
                char tag[32];
                snprintf(tag, sizeof tag, "lane%zu", i);
                Tkc *tk = app->tk;
                TKC(tk, w.strip, "find", "withtag", "lane_unknown");
                StrList l = tkc_result_list(tk);
                bool covered = false;
                double x = ((double)t + 0.5) * sw / end;
                for (size_t k = 0; k < l.n && !covered; k++) {
                    TKC(tk, w.strip, "gettags", l.v[k]);
                    StrList tg = tkc_result_list(tk);
                    bool mine = false;
                    for (size_t j = 0; j < tg.n; j++) mine |= !strcmp(tg.v[j], tag);
                    strlist_free(&tg);
                    if (!mine) continue;
                    TKC(tk, w.strip, "coords", l.v[k]);
                    StrList c = tkc_result_list(tk);
                    covered = c.n >= 4 && atof(c.v[0]) <= x && x <= atof(c.v[2]);
                    strlist_free(&c);
                }
                strlist_free(&l);
                CHECK(covered);
                /* on that tick the stage draws nothing of this track at a place, and says so */
                if (checked++ < 3) {
                    app_move_preview_seek(app, t);
                    char *items = dump_canvas(app, w.stage);
                    CHECK(strstr(items, "shot_note") != NULL);
                    free(items);
                    TKC(tk, w.stage, "find", "withtag", "shot_note");
                    StrList notes = tkc_result_list(tk);
                    bool says = false;
                    for (size_t j = 0; j < notes.n; j++) {
                        const char *text = R(w.stage, "itemcget", notes.v[j], "-text");
                        says |= strstr(text, "position not known") != NULL && s->stem && strstr(text, s->stem) != NULL;
                    }
                    strlist_free(&notes);
                    CHECK(says);
                }
            }
        }
        fprintf(stderr, "app_move_preview_shots: Optic Blast (LP): %zu tracks, %zu lost, %zu ticks without a known position\n",
                m->shots.n, lost, unknown_ticks);
        CHECK(unknown_ticks >= 1);
        CHECK(count_tag(app, w.strip, "lane_hatch") >= 1);
    }
    app_close_move_preview(app);
    app_test_shared_end();
}

/* ---- the dummy, the contacts, the distance drag and the Projectiles highlight ---- */

static const MovePreviewContact *first_contact(const MovePreview *m)
{
    const MovePreviewContact *f = NULL;
    for (size_t i = 0; i < m->contacts.n; i++)
        if (!f || m->contacts.v[i].tick < f->tick) f = &m->contacts.v[i];
    return f;
}

static bool tag_bbox(App *app, const char *canvas, const char *tag, double b[4])
{
    Tkc *tk = app->tk;
    TKC(tk, canvas, "bbox", tag);
    StrList l = tkc_result_list(tk);
    bool ok = l.n == 4;
    for (size_t i = 0; ok && i < 4; i++) b[i] = atof(l.v[i]);
    strlist_free(&l);
    return ok;
}

/* A mouse event on a canvas, as the window system delivers it: bindings run. */
static void mouse(App *app, const char *canvas, const char *sequence, double x, double y)
{
    Tkc *tk = app->tk;
    char xs[32], ys[32];
    snprintf(xs, sizeof xs, "%.1f", x), snprintf(ys, sizeof ys, "%.1f", y);
    TKC(tk, "winfo", "id", canvas); /* the window exists: the event reaches its bindings */
    TKC(tk, "event", "generate", canvas, sequence, "-x", xs, "-y", ys);
}

static char *label_text(App *app, const char *label)
{
    Tkc *tk = app->tk;
    return util_xstrdup(R(label, "cget", "-text"));
}

static bool nearly(double a, double b, double tol)
{
    return fabs(a - b) <= tol;
}

/* Guile's Sonic Boom: the dummy is on the stage at the game's default distance, the contacts are marked on the stage, the
 * lanes and the status line, the dummy is dragged (horizontal only, rebuilt on release, the distance kept for the
 * session) and "Reset distance" restores the default. */
static void test_the_dummy_the_contacts_the_drag_and_the_reset(void)
{
    App *app = app_test_shared_get(0x02);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK(pick(app, "Sonic Boom") != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) {
        app_test_shared_end();
        return;
    }
    MovePreview *m = (MovePreview *)app_move_preview_model_of(app, em);
    CHECK(m != NULL && m->shots.n >= 1);
    if (!m || !m->shots.n) {
        app_close_move_preview(app);
        app_test_shared_end();
        return;
    }
    const double def = move_preview_dummy_default_distance();
    /* the dummy: placed by the run at the default distance, drawn on the stage as Ryu's sprite or as its boxes named */
    CHECK(m->dummy.requested && m->dummy.from_run && m->dummy.placed);
    CHECK(nearly(m->dummy.distance, def, 0.01));
    CHECK(nearly(app_move_preview_distance(app), def, 0.01));
    CHECK(!app->preview_dummy_distance_set);
    app_move_preview_seek(app, 0);
    size_t sprite = count_tag(app, w.stage, "stage_dummy_sprite"), named = count_tag(app, w.stage, "stage_dummy_name");
    fprintf(stderr, "app_move_preview_shots: dummy at D %.2f: %zu sprite, %zu name, tracks %zu, contacts %zu, why %s\n",
            (double)m->dummy.distance, sprite, named, m->shots.n, m->contacts.n, m->dummy.why ? m->dummy.why : "-");
    CHECK(sprite + named >= 1);
    CHECK_INT_EQ(sprite, 1); /* Ryu's DAT is on the disc of this tree */
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_fighter"), 1);
    /* the dummy stands on the ground line, in front of the attacker: the attacker's bounding box is on the side of its facing */
    double db[4];
    CHECK(tag_bbox(app, w.stage, "stage_dummy", db));
    CHECK(fabs(db[3] - 360.0) < 16.0); /* its feet on STAGE_GROUND_Y (the sprite hangs a few pixels below the line) */
    /* Boxes: the dummy's body boxes in the editor's colours */
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy_box"), 0);
    CHECK(w.boxes[0] != 0);
    if (w.boxes[0]) TKC(tk, w.boxes, "invoke");
    size_t body = count_tag(app, w.stage, "stage_dummy_box");
    CHECK(body >= 1);
    TKC(tk, w.stage, "find", "withtag", "stage_dummy_box");
    StrList bl = tkc_result_list(tk);
    for (size_t i = 0; i < bl.n; i++) {
        const char *c = R(w.stage, "itemcget", bl.v[i], "-outline");
        CHECK(!strcmp(c, "#3898ff") || !strcmp(c, "#00c7be") || !strcmp(c, "#2b6cb0") || !strcmp(c, "#5ac8fa"));
    }
    strlist_free(&bl);
    if (w.boxes[0]) TKC(tk, w.boxes, "invoke");
    /* the texts: the distance, the dummy's line, "Reset distance" disabled at the default */
    fprintf(stderr, "  widgets: dist [%s] dummy [%s] reset [%s]; dummy bottom %.1f\n", w.dist, w.dummy, w.reset, db[3]);
    CHECK(w.dist[0] && w.dummy[0] && w.reset[0]);
    char *dist = label_text(app, w.dist), *dtext = label_text(app, w.dummy);
    CHECK(strstr(dist, "(default)") != NULL);
    CHECK(strstr(dtext, "standing Ryu") != NULL);
    CHECK_INT_EQ(atoi(R(w.reset, "instate", "disabled")), 1);
    free(dist);
    /* the Shots switch hides the dummy with the shots */
    if (w.shots[0]) TKC(tk, w.shots, "invoke");
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy"), 0);
    if (w.shots[0]) TKC(tk, w.shots, "invoke");
    CHECK(count_tag(app, w.stage, "stage_dummy") >= 1);

    /* the contacts */
    const MovePreviewContact *c0 = first_contact(m);
    CHECK(c0 != NULL);
    int32_t t0 = c0 ? c0->tick : -1;
    size_t n_contacts = m->contacts.n;
    bool multi = false;
    for (size_t i = 0; i < m->shots.n; i++) {
        size_t n = 0;
        for (size_t k = 0; k < m->contacts.n; k++) n += (size_t)m->contacts.v[k].shot == i;
        multi |= n > 1;
    }
    CHECK((strstr(dtext, "multi-hit") != NULL) == multi);
    free(dtext);
    if (c0) {
        fprintf(stderr, "  first contact: tick %d shot %d (%s) attack slot %d box %d, body slot %d box %d; %zu contacts\n",
                c0->tick, c0->shot, m->shots.v[c0->shot].stem, c0->attack_slot, c0->attack_box, c0->body_slot,
                c0->body_box, n_contacts);
        app_move_preview_seek(app, c0->tick);
        size_t fill_a = count_tag(app, w.stage, "shot_contact"), fill_b = count_tag(app, w.stage, "stage_dummy_contact");
        CHECK(fill_a >= 1 && fill_b >= 1);
        TKC(tk, w.stage, "find", "withtag", "stage_dummy_contact");
        StrList fl = tkc_result_list(tk);
        const char *want = APP_BOX_COLORS[1 + c0->body_slot].color;
        for (size_t i = 0; i < fl.n; i++) CHECK_STR_EQ(R(w.stage, "itemcget", fl.v[i], "-fill"), want);
        strlist_free(&fl);
        TKC(tk, w.stage, "find", "withtag", "shot_contact");
        fl = tkc_result_list(tk);
        for (size_t i = 0; i < fl.n; i++) CHECK(R(w.stage, "itemcget", fl.v[i], "-fill")[0] == '#');
        strlist_free(&fl);
        char *st = status_text(app, &w);
        char want_text[160];
        snprintf(want_text, sizeof want_text, "Contact: %s met the dummy: %s", m->shots.v[c0->shot].stem,
                 APP_BOX_COLORS[c0->attack_slot - 1].label);
        CHECK(strstr(st, want_text) != NULL);
        fprintf(stderr, "  status on the contact tick: %s\n", st);
        free(st);
        /* the lane of that shot has a mark at the middle of the tick */
        double sw = strip_w(app, &w), x0 = 0, x1 = 0;
        int32_t end = model_end(m);
        size_t marks = count_tag(app, w.strip, "lane_contact");
        CHECK_INT_EQ(marks, n_contacts);
        bool found = false;
        for (size_t i = 0; i < marks; i++)
            if (item_x(app, w.strip, "lane_contact", i, &x0, &x1) && nearly(x0, ((double)c0->tick + 0.5) * sw / end, 0.01))
                found = true;
        CHECK(found);
        /* a tick with no contact: no fill, nothing said */
        int32_t quiet = -1;
        for (int32_t t = 0; t < end && quiet < 0; t++) {
            bool hit = false;
            for (size_t k = 0; k < m->contacts.n; k++) hit |= m->contacts.v[k].tick == t;
            if (!hit) quiet = t;
        }
        CHECK(quiet >= 0);
        app_move_preview_seek(app, quiet);
        CHECK_INT_EQ(count_tag(app, w.stage, "shot_contact"), 0);
        CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy_contact"), 0);
        st = status_text(app, &w);
        CHECK(strstr(st, "Contact:") == NULL);
        free(st);
    }

    /* the drag: press on the dummy, move to the side (and up: ignored), release */
    app_move_preview_seek(app, 0);
    CHECK(tag_bbox(app, w.stage, "stage_dummy", db));
    double cx = (db[0] + db[2]) / 2.0, cy = (db[1] + db[3]) / 2.0;
    int front = (m->dummy.dir ^ 1) ? 1 : -1;
    double dx = front * 54.0; /* 54 pixels = 36 dots = 60 game units farther from the attacker */
    mouse(app, w.stage, "<ButtonPress-1>", cx, cy);
    mouse(app, w.stage, "<B1-Motion>", cx + dx, cy - 40.0);
    double mid = app_move_preview_distance(app);
    fprintf(stderr, "  while dragging 54 px: D %.2f (was %.2f)\n", mid, def);
    CHECK(nearly(mid, def + 60.0, 0.5));
    CHECK(nearly(m->dummy.distance, def, 0.01));          /* not rebuilt yet */
    CHECK_INT_EQ(m->contacts.n, n_contacts);
    double db2[4];
    CHECK(tag_bbox(app, w.stage, "stage_dummy_sprite", db2));
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy_dist"), 1); /* the distance is shown while dragging */
    TKC(tk, w.stage, "find", "withtag", "stage_dummy_dist");
    StrList dl = tkc_result_list(tk);
    if (dl.n) CHECK(strstr(R(w.stage, "itemcget", dl.v[0], "-text"), "D = 4") != NULL);
    strlist_free(&dl);
    dist = label_text(app, w.dist);
    CHECK(strstr(dist, "Distance D: 486") != NULL);
    free(dist);
    mouse(app, w.stage, "<ButtonRelease-1>", cx + dx, cy - 40.0);
    CHECK(nearly(m->dummy.distance, def + 60.0, 0.5)); /* rebuilt on release */
    CHECK(nearly(app_move_preview_distance(app), def + 60.0, 0.5));
    CHECK(app->preview_dummy_distance_set && nearly(app->preview_dummy_distance, def + 60.0, 0.5));
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy_dist"), 0);
    CHECK_INT_EQ(atoi(R(w.reset, "instate", "disabled")), 0);
    const MovePreviewContact *c1 = first_contact(m);
    fprintf(stderr, "  after the release: D %.2f, %zu contacts, first at tick %d (was %d)\n", (double)m->dummy.distance,
            m->contacts.n, c1 ? c1->tick : -1, t0);
    CHECK(c1 != NULL);
    if (c1 && c0) CHECK(c1->tick > t0); /* farther away: the shot gets there later */
    CHECK_INT_EQ(count_tag(app, w.strip, "lane_contact"), m->contacts.n);
    /* a press beside the dummy does not hold it */
    CHECK(tag_bbox(app, w.stage, "stage_dummy", db));
    mouse(app, w.stage, "<ButtonPress-1>", 4.0, 4.0);
    mouse(app, w.stage, "<B1-Motion>", 100.0, 4.0);
    CHECK(nearly(app_move_preview_distance(app), def + 60.0, 0.5));
    mouse(app, w.stage, "<ButtonRelease-1>", 100.0, 4.0);
    /* the drag stops at the limit */
    CHECK(tag_bbox(app, w.stage, "stage_dummy", db));
    cx = (db[0] + db[2]) / 2.0, cy = (db[1] + db[3]) / 2.0;
    mouse(app, w.stage, "<ButtonPress-1>", cx, cy);
    mouse(app, w.stage, "<B1-Motion>", cx + front * 20000.0, cy);
    CHECK(nearly(app_move_preview_distance(app), 1200.0, 0.01));
    mouse(app, w.stage, "<B1-Motion>", cx, cy); /* back where the press was: the release changes nothing */
    CHECK(nearly(app_move_preview_distance(app), def + 60.0, 0.5));
    mouse(app, w.stage, "<ButtonRelease-1>", cx, cy);
    CHECK(nearly(m->dummy.distance, def + 60.0, 0.5));

    /* the distance is kept for the session: a new window of the same move, then another move, start at it */
    app_close_move_preview(app);
    CHECK(open_preview(app, &w));
    m = (MovePreview *)app_move_preview_model_of(app, em);
    CHECK(m != NULL && nearly(m->dummy.distance, def + 60.0, 0.5));
    app_close_move_preview(app);
    const EdMove *other = pick(app, "Sonic Hurricane");
    if (other && open_preview(app, &w)) {
        const MovePreview *mo = app_move_preview_model_of(app, other);
        CHECK(mo != NULL);
        if (mo && mo->shots.n) CHECK(nearly(mo->dummy.distance, def + 60.0, 0.5));
        else fprintf(stderr, "  Sonic Hurricane has no shot in this preview: distance not checked\n");
        app_close_move_preview(app);
    }
    CHECK(pick(app, "Sonic Boom") != NULL);
    CHECK(open_preview(app, &w));
    m = (MovePreview *)app_move_preview_model_of(app, app->current_editor_move);
    CHECK(m != NULL);
    /* Reset distance: the default again, the first contact where it was */
    TKC(tk, w.reset, "invoke");
    m = (MovePreview *)app_move_preview_model_of(app, app->current_editor_move);
    CHECK(m != NULL && nearly(m->dummy.distance, def, 0.01));
    CHECK(!app->preview_dummy_distance_set);
    CHECK(nearly(app_move_preview_distance(app), def, 0.01));
    const MovePreviewContact *c2 = m ? first_contact(m) : NULL;
    CHECK(c2 != NULL && c0 != NULL && c2->tick == t0);
    dist = label_text(app, w.dist);
    CHECK(strstr(dist, "(default)") != NULL);
    free(dist);
    CHECK_INT_EQ(atoi(R(w.reset, "instate", "disabled")), 1);
    app_close_move_preview(app);
    CHECK_INT_EQ(app_move_preview_total(app), 0);
    app_test_shared_end();
}

/* The preview of a move without shots is what it was: no dummy, no distance, no reset button, no grab, and its spans, total
 * and countdowns are those of the build that takes no dummy. */
static void test_a_move_without_shots_has_no_dummy_and_the_same_model(void)
{
    App *app = app_test_shared_get(0x02);
    CHECK(app != NULL);
    if (!app) return;
    CHECK(pick(app, "Forward Heavy Punch") != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) {
        app_test_shared_end();
        return;
    }
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL && m->shots.n == 0);
    CHECK(w.dist[0] == 0 && w.dummy[0] == 0 && w.reset[0] == 0);
    CHECK(isnan(app_move_preview_distance(app)));
    CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy"), 0);
    CHECK_INT_EQ(count_tag(app, w.stage, "shot_highlight"), 0);
    CHECK(!app_move_preview_highlight(app, "shl02_00")); /* nothing to highlight */
    FdPlDatCharData data = {0};
    frame_data_from_char_data(app->char_id, app->char_data, &data);
    MovePreview plain = {0};
    char *reason = NULL;
    const char *source = app->src_stage && app->src_stage->ops.n ? app->src_stage->mirror : app->repo_root;
    CHECK_INT_EQ(move_preview_build_editor_status(app->repo_root, source, &data, em, &plain, &reason), MOVE_PREVIEW_MODELED);
    free(reason);
    if (m) {
        CHECK_INT_EQ(m->total, plain.total);
        CHECK_INT_EQ(m->spans.n, plain.spans.n);
        for (size_t i = 0; i < m->spans.n && i < plain.spans.n; i++) {
            CHECK_INT_EQ(m->spans.v[i].first_tick, plain.spans.v[i].first_tick);
            CHECK_INT_EQ(m->spans.v[i].duration, plain.spans.v[i].duration);
            CHECK_INT_EQ(m->spans.v[i].row, plain.spans.v[i].row);
        }
        CHECK_INT_EQ(m->countdowns.n, plain.countdowns.n);
    }
    move_preview_free(&plain);
    frame_data_free(&data);
    app_close_move_preview(app);
    app_test_shared_end();
}

/* Spider-Man's Web Swing (LK) spawns works of pls0c_04, the web line, and none of them has an attack box on any tick: only
 * a projectile, a shot that can hit, gets the stage (the user's ruling of 2026-12-04), so the window is the plain one. */
static void test_a_move_with_only_sparks_keeps_its_window(void)
{
    App *app = app_test_shared_get(0x0c);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK(pick(app, "Web Swing (LK)") != NULL);
    const EdMove *em = app->current_editor_move;
    Win w;
    if (!open_preview(app, &w)) {
        app_test_shared_end();
        return;
    }
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL);
    if (m) {
        CHECK(m->shots.n > 0);
        FdPlDatCharData data = {0};
        frame_data_from_char_data(app->char_id, app->char_data, &data);
        for (size_t i = 0; i < m->shots.n; i++) {
            CHECK_STR_EQ(m->shots.v[i].stem, "pls0c_04");
            CHECK(!move_preview_shot_attacks(&m->shots.v[i], &data));
        }
        CHECK(!move_preview_has_projectile(m, &data));
        frame_data_free(&data);
        CHECK(w.shots[0] == 0 && w.boxes[0] == 0 && w.dist[0] == 0 && w.reset[0] == 0);
        CHECK_STR_EQ(R(w.stage, "cget", "-height"), "310");
        CHECK_INT_EQ(count_tag(app, w.stage, "stage"), 0);
        CHECK_INT_EQ(count_tag(app, w.stage, "stage_dummy"), 0);
        CHECK_INT_EQ(count_tag(app, w.strip, "lane"), 0);
        CHECK(isnan(app_move_preview_distance(app)));
        CHECK(!app_move_preview_highlight(app, "pls0c_04"));
    }
    app_close_move_preview(app);
    app_test_shared_end();
}

/* ---- the Projectiles tab and the window ---- */

static void tab_walk(Tkc *tk, const char *path, StrList *out)
{
    strlist_push(out, path);
    if (!TKC_TRY(tk, "winfo", "children", path)) return;
    StrList ch = tkc_result_list(tk);
    for (size_t i = 0; i < ch.n; i++) tab_walk(tk, ch.v[i], out);
    strlist_free(&ch);
}

/* The widgets of the Projectiles tab of class `cls`, in order. */
static StrList tab_widgets(App *app, const char *cls)
{
    Tkc *tk = app->tk;
    StrList all = {0}, out = {0};
    if (app->proj_tab) tab_walk(tk, app->proj_tab, &all);
    for (size_t i = 0; i < all.n; i++)
        if (TKC_TRY(tk, "winfo", "class", all.v[i]) && !strcmp(tkc_result(tk), cls)) strlist_push(&out, all.v[i]);
    strlist_free(&all);
    return out;
}

static size_t tracks_of(const MovePreview *m, const char *stem)
{
    size_t n = 0;
    for (size_t i = 0; m && i < m->shots.n; i++) n += m->shots.v[i].stem && !strcmp(m->shots.v[i].stem, stem);
    return n;
}

/* A tick on which a track of `stem` is placed, else -1. */
static int32_t placed_tick(const MovePreview *m, const char *stem)
{
    for (int32_t t = 0; t < model_end(m); t++)
        for (size_t i = 0; i < m->shots.n; i++) {
            const MovePreviewShot *s = &m->shots.v[i];
            if (!s->stem || strcmp(s->stem, stem) || t < s->first_tick || t > s->last_tick) continue;
            const MovePreviewShotTick *q = NULL;
            for (size_t k = 0; k < s->ticks.n && s->ticks.v[k].tick <= t; k++) q = &s->ticks.v[k];
            if (q && q->x_known && q->y_known && q->dir >= 0 && q->row >= 0) return t;
        }
    return -1;
}

/* The highlighted shot's lane and parts, as the strip and the stage hold them. */
static void check_highlight(App *app, const Win *w, const MovePreview *m, const char *stem)
{
    CHECK(stem != NULL);
    if (!stem) return;
    CHECK_INT_EQ(count_tag(app, w->strip, "lane_highlight"), tracks_of(m, stem) < 40 ? tracks_of(m, stem) : 40);
    int32_t t = placed_tick(m, stem);
    CHECK(t >= 0);
    if (t >= 0) {
        app_move_preview_seek(app, t);
        CHECK(count_tag(app, w->stage, "shot_highlight") >= 1);
    }
}

/* "Show with the move" opens the window with that block's shot highlighted (its lane and its parts); a click on another
 * block, with the window open, moves the highlight; a click with no window open does nothing. Ryu's Shinkuu Hadouken
 * spawns the beam's files and sparks, so it has several blocks. */
static void test_the_projectiles_tab_highlights_its_shot_in_the_window(void)
{
    App *app = app_test_shared_get(0x00);
    CHECK(app != NULL);
    if (!app) return;
    Tkc *tk = app->tk;
    CHECK(pick(app, "Shinkuu Hadouken") != NULL);
    const EdMove *em = app->current_editor_move;
    CHECK(app->proj_tab != NULL);
    StrList boxes = tab_widgets(app, "TLabelframe");
    fprintf(stderr, "app_move_preview_shots: Shinkuu Hadouken: %zu Projectiles blocks\n", boxes.n);
    CHECK(boxes.n >= 1);
    if (!boxes.n) {
        strlist_free(&boxes);
        app_test_shared_end();
        return;
    }
    /* a click with no window open does nothing and is not an error */
    {
        StrList lab = {0};
        tab_walk(tk, boxes.v[0], &lab);
        for (size_t i = 0; i < lab.n; i++)
            if (TKC_TRY(tk, "winfo", "class", lab.v[i]) && !strcmp(tkc_result(tk), "TLabel")) {
                TKC(tk, "event", "generate", lab.v[i], "<Button-1>");
                break;
            }
        strlist_free(&lab);
        CHECK(app_move_preview_highlighted(app) == NULL);
    }
    /* the button of the first block */
    char *show = NULL;
    {
        StrList lab = {0};
        tab_walk(tk, boxes.v[0], &lab);
        for (size_t i = 0; i < lab.n && !show; i++)
            if (TKC_TRY(tk, "winfo", "class", lab.v[i]) && !strcmp(tkc_result(tk), "TButton") &&
                TKC_TRY(tk, lab.v[i], "cget", "-text") && !strcmp(tkc_result(tk), "Show with the move"))
                show = util_xstrdup(lab.v[i]);
        strlist_free(&lab);
    }
    CHECK(show != NULL);
    if (!show) {
        strlist_free(&boxes);
        app_test_shared_end();
        return;
    }
    char title[256];
    snprintf(title, sizeof title, "%s", R(boxes.v[0], "cget", "-text")); /* the block's title names its shot */
    TKC(tk, show, "invoke"); /* the tab is rebuilt: the widgets of the old blocks are gone */
    free(show);
    Win w;
    CHECK(find_window(app, &w));
    const MovePreview *m = app_move_preview_model_of(app, em);
    CHECK(m != NULL);
    const char *first = app_move_preview_highlighted(app);
    fprintf(stderr, "  Show with the move on block 0 highlights %s\n", first ? first : "(none)");
    CHECK(first != NULL);
    if (m && first && w.stage[0]) {
        CHECK(tracks_of(m, first) >= 1);
        CHECK(strstr(title, first) != NULL);
        char *keep_first = util_xstrdup(first);
        check_highlight(app, &w, m, keep_first);
        /* a click on another block, with the window open, moves the highlight there */
        StrList now = tab_widgets(app, "TLabelframe"); /* the tab was refreshed when the window opened */
        size_t moved = 0;
        for (size_t b = 1; b < now.n; b++) {
            char t2[256];
            snprintf(t2, sizeof t2, "%s", R(now.v[b], "cget", "-text"));
            StrList lab = {0};
            tab_walk(tk, now.v[b], &lab);
            const char *label = NULL;
            for (size_t i = 0; i < lab.n && !label; i++)
                if (TKC_TRY(tk, "winfo", "class", lab.v[i]) && !strcmp(tkc_result(tk), "TLabel")) label = lab.v[i];
            if (label) TKC(tk, "event", "generate", label, "<Button-1>");
            const char *cur = app_move_preview_highlighted(app);
            if (cur && strcmp(cur, keep_first) && strstr(t2, cur) != NULL) {
                moved++;
                fprintf(stderr, "  a click on block %zu highlights %s\n", b, cur);
                char *keep_cur = util_xstrdup(cur);
                CHECK(tracks_of(m, keep_cur) >= 1);
                check_highlight(app, &w, m, keep_cur);
                /* the old shot is no longer outlined: the highlighted lanes are the new one's alone */
                CHECK_INT_EQ(count_tag(app, w.strip, "lane_highlight"), tracks_of(m, keep_cur) < 40 ? tracks_of(m, keep_cur) : 40);
                free(keep_cur);
            }
            strlist_free(&lab);
            if (moved) break;
        }
        fprintf(stderr, "  %zu other blocks in the tab; the highlight moved on a click on one: %s\n", now.n - 1,
                moved ? "yes" : "no");
        CHECK(now.n < 2 || moved);
        strlist_free(&now);
        free(keep_first);
        /* clearing it removes the lane's and parts' highlight */
        CHECK(app_move_preview_highlight(app, NULL));
        CHECK(app_move_preview_highlighted(app) == NULL);
        CHECK_INT_EQ(count_tag(app, w.strip, "lane_highlight"), 0);
        CHECK_INT_EQ(count_tag(app, w.stage, "shot_highlight"), 0);
    }
    strlist_free(&boxes);
    app_close_move_preview(app);
    CHECK(app_move_preview_highlighted(app) == NULL);
    app_test_shared_end();
}

void suite_app_move_preview_shots(void)
{
    test_a_shot_whose_position_is_not_known_is_never_drawn_at_a_guess();
    test_a_move_without_shots_keeps_its_window();
    test_guile_sonic_boom_has_the_stage_and_its_lanes();
    test_ryu_shinkuu_hadouken_has_the_stage_and_its_lanes();
    test_akuma_fireballs_spawn_as_projectiles();
    test_the_dummy_the_contacts_the_drag_and_the_reset();
    test_a_move_without_shots_has_no_dummy_and_the_same_model();
    test_a_move_with_only_sparks_keeps_its_window();
    test_the_projectiles_tab_highlights_its_shot_in_the_window();
    app_test_shared_close();
}
