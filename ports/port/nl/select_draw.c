/* The new select screens, drawn from what the game says of the scene (include/sel_look.h). For now a stand-in for all
   four: a flat backdrop in the theme's colour, a plain rectangle for each fighter's cell and for each member's place, and
   the sprites over them. All coordinates are the 640 by 480 screen's; at 16:9 the view reaches from about -107 to 747. */
#include <string.h>
#include "../../../include/sel_look.h"
#include "fight_hud.h"
#include "fight_hud_draw.h"
#include "naomi_host.h"
#include "rd.h"
#include "select_art.h"
#include "select_choice.h"
#include "../env/host_env.h"
#include "types.h"
#include "sel_look_tbl.h"

/* depths, as 1 / w: greater is nearer */
#define BACK .005f
#define CELL .006f
#define SPRITE_W 100.f      /* between CELL and what lies in front of the sprites */

void host_select_open(void) {
    select_choice_open();
    if (select_choice_screen() != SELECT_CLASSIC) select_art_open();
}

int host_select_layout(int side) {
    return select_choice_layout(side);
}

int host_select_on(void) {
    return select_choice_screen() != SELECT_CLASSIC && !rd_discard;
}

/* host_select_on said yes, so the frame is drawn, and is again from hide(0) on */
void host_select_hide(int on) {
    rd_discard = on;
}

static void box(float x, float y, float w, float h, float z, unsigned c) {
    RD_VTX v[] = { { x, y, z, 0, 0, c, 0 }, { x + w, y, z, 0, 0, c, 0 }, { x, y + h, z, 0, 0, c, 0 }, { x + w, y + h, z, 0, 0, c, 0 } };
    hud_strip(NULL, HUD_OVER, v, 4);
}

static int has(const unsigned* set, int fighter) {
    return set[fighter >> 5] >> (fighter & 31) & 1;
}

/* the cells where the stand-in's grid has them: the table walked from its first fighter, 14 to the right and 4 down */
static void cells(const SELECT_VIEW* view, int layout) {
    const Sint8(*next)[4] = sel_look_next[layout - 1];
    int first = 6;      /* Cyclops, the first of the left half */
    for (int row = 0; row < 4 && first >= 0; ++row, first = next[first][1]) {
        for (int col = 0, id = first; col < 14 && id >= 0; ++col, id = next[id][3]) {
            float x = 12 + col * 44, y = 300 + row * 42;
            const SELECT_SIDE* s = &view->side[col > 6];
            box(x, y, 42, 40, CELL, !has(s->open, id) ? 0xff181818 : has(s->free, id) ? 0xffb0b0c0 : 0xff606068);
            for (int side = 0; side < 2; ++side) {
                const SELECT_SIDE* p = &view->side[side];
                if (p->step >= SELECT_BROWSE && p->step <= SELECT_ASSIST && p->of[p->member].fighter == id)
                    box(x + 4 + side * 18, y + 4, 16, 32, CELL, side ? 0xff3060ff : 0xffff3040);
            }
        }
    }
}

static float place(int side, int member) {
    return side ? 640 - 58 - member * 100 : 58 + member * 100;
}

/* MVC2_SELECT_ART: the pool's pictures alone, for its test */
static int art_test(void) {
    return host_env_int("MVC2_SELECT_ART", 0);
}

/* A strip of the port's own art. Not hud_strip: with mvc2.cfg's hud = arcade that one puts its shapes on the game's
   pixels, which are more than two of the screen's, and hires 2 keeps the painting's own */
static void art_strip(const RD_TEXTURE* tex, const RD_VTX* v, int n) {
    RD_STATE state = { .list = RD_TRANS, .depth = RD_GREATER, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                       .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .fog = RD_FOG_NONE, .uv_mode = 3,
                       .origin = RD_FRONT, .tex = tex, .bilinear = 1, .hires = 2 };
    rd_strip(&state, v, n);
}

static void art(const ART_PIECE* p, float x, float y, float w, float h, int mirrored) {
    float l = mirrored ? p->u1 : p->u0, r = mirrored ? p->u0 : p->u1;
    RD_VTX v[] = { { x, y, CELL, l, p->v0, 0xffffffff, 0 }, { x + w, y, CELL, r, p->v0, 0xffffffff, 0 },
                   { x, y + h, CELL, l, p->v1, 0xffffffff, 0 }, { x + w, y + h, CELL, r, p->v1, 0xffffffff, 0 } };
    art_strip(p->tex, v, 4);
}

/* a whole painting h high, its feet at y, looking inwards from its side */
static int whole(int side, int fighter, int colour, const unsigned short* normal, float x, float y, float h) {
    ART_PIECE p;
    int got = select_art_painting(fighter, colour, normal, &p);
    if (got != ART_NONE) {
        const ART_FIGURE* f = select_art_figure(fighter);
        float w = h * f->w / f->h;
        art(&p, x - w / 2, y - h, w, h, f->right != (side == 0));
    }
    return got;
}

static void art_draw(const SELECT_VIEW* view) {
    int test = art_test();
    box(-107, 0, 854, 480, BACK, 0xff406080);
    if (test == 2) {
        for (int id = 0, n = 0; id < SELECT_CHARS; ++id) {
            ART_PIECE p;
            for (int grey = 0; grey < 2 && select_art_face(id, grey, &p); ++grey) {
                art(&p, 5 + n % 14 * 45, 4 + n / 14 * 58 + grey * 238, 45, 40, 0);
                n += grey;
            }
        }
    } else if (test == 3) {
        static int seen[ART_WHOLE + 1], ticks, wait, whole_at;
        int t = ticks++, at = t % 240 < 180 ? t / 3 : t / 240 * 60 + 60;
        for (int side = 0; side < 2; ++side) {
            int id = (at + side * 28) % 56, got;
            id += id >= 0x18 ? 3 : 0;
            got = whole(side, id, ART_ORIGINAL, NULL, side ? 490 : 150, 440, 393);
            if (view->scene != SELECT_ENTER) ++seen[got];
            if (t % 240 >= 180 && side == 0) {
                if (t % 240 == 180) wait = 0, whole_at = -1;
                if (got == ART_WHOLE && whole_at < 0) whole_at = wait;
                ++wait;
            }
        }
        if (t % 240 == 239)
            host_log("select art test: %d holes, %d small, %d whole; at rest the whole one came after %d frames",
                     seen[ART_NONE], seen[ART_SMALL], seen[ART_WHOLE], whole_at);
    } else {
        int grid = view->side[0].step == SELECT_READY && view->side[1].step == SELECT_READY;
        for (int side = 0; side < 2; ++side) {
            const SELECT_SIDE* s = &view->side[side];
            for (int i = grid ? 0 : s->member; i <= (grid ? 2 : s->member) && s->in; ++i) {
                const SELECT_MEMBER* m = &s->of[i];
                if (!m->shown && !m->picked) continue;
                whole(side, m->fighter, m->picked ? m->colour : ART_ORIGINAL, m->normal,
                      grid ? 107 + i * 213 : side ? 490 : 150, grid ? 238 + side * 240 : 440, grid ? 236 : 393);
            }
        }
    }
}

void host_select(const SELECT_VIEW* view) {
    static const unsigned ground[HUD_STYLE_COUNT] = { 0, 0xff102040, 0xff705020, 0xff301840 };
    select_art_open();
    if (art_test()) {
        art_draw(view);
        return;
    }
    box(-107, 0, 854, 480, BACK, ground[select_choice_theme()]);
    if (view->scene == SELECT_STAGE) {
        box(20 + view->stage_cursor * 34, 230, 30, 20, CELL, 0xffffffff);
        for (int side = 0; side < 2; ++side) {
            for (int i = 0; i <= view->side[side].handicap; ++i) box(place(side, 0) - 6 + (side ? -i : i) * 16, 270, 12, 12, CELL, 0xffffc030);
        }
        return;
    }
    cells(view, select_choice_screen());
    for (int side = 0; side < 2; ++side) {
        const SELECT_SIDE* s = &view->side[side];
        for (int i = 0; i < 3; ++i) {
            const SELECT_MEMBER* m = &s->of[i];
            unsigned c = side ? 0x003060ff : 0x00ff3040;
            if (!s->in || (!m->shown && !m->picked)) continue;
            box(place(side, i) - 46, 20, 92, 260, CELL, c | (m->done ? s->step == SELECT_READY ? 0xc0000000 : 0x80000000 : 0x40000000));
            if (m->picked) box(place(side, i) - 40 + m->assist * 28, 262, 24, 12, CELL, m->done ? 0xffffffff : 0xffffe040);
            /* the colour chosen, as its own palette has it */
            for (int k = 1; m->normal && k < 8; ++k) {
                unsigned n = m->normal[k];
                box(place(side, i) - 46 + k * 10, 26, 10, 10, CELL,
                    0xff000000 | (n >> 8 & 15) * 0x110000 | (n >> 4 & 15) * 0x1100 | (n & 15) * 0x11);
            }
        }
        if (s->step == SELECT_SPEED) box(290, 100 + view->speed * 40, 60, 30, CELL, 0xffffe040);
    }
}

int host_select_foot(int side, int member, float* x, float* y, float* scale, float* w) {
    *x = place(side, member), *y = 256, *scale = 1, *w = SPRITE_W;
    return !art_test();
}
