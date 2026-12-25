/* The new select screens, drawn from what the game says of the scene (include/sel_look.h). For now a stand-in for all
   four: a flat backdrop in the theme's colour, a plain rectangle for each fighter's cell and for each member's place, and
   the sprites over them. All coordinates are the 640 by 480 screen's; at 16:9 the view reaches from about -107 to 747. */
#include <string.h>
#include "../../../include/sel_look.h"
#include "fight_hud.h"
#include "fight_hud_draw.h"
#include "naomi_host.h"
#include "rd.h"
#include "select_choice.h"
#include "types.h"
#include "sel_look_tbl.h"

/* depths, as 1 / w: greater is nearer */
#define BACK .005f
#define CELL .006f
#define SPRITE_W 100.f      /* between CELL and what lies in front of the sprites */

void host_select_open(void) {
    select_choice_open();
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

void host_select(const SELECT_VIEW* view) {
    static const unsigned ground[HUD_STYLE_COUNT] = { 0, 0xff102040, 0xff705020, 0xff301840 };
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
    return 1;
}
