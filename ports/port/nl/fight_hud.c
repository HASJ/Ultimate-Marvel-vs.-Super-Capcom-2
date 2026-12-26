/* The PC fight HUD. The atlas contains the surrounds, lettering, digits and trim.
   The game supplies the portraits, fighter IDs, position and live resources.
   All coordinates are in the game's 640 by 480 front plane. */
#include <math.h>
#include <string.h>
#include "fight_hud.h"
#include "fight_hud_draw.h"
#include "naomi_host.h"
#include "nl_painting.h"
#include "nl_port.h"

static int looks(FightHud* hud) {
    int any = 0;
    for (int i = 0; i < HUD_PARTS; ++i) {
        const char* value = config_get(fight_hud_keys[i]);
        hud->style[i] = HUD_CHROME;
        for (int j = 0; value && j < HUD_STYLE_COUNT; ++j) {
            if (!strcmp(value, fight_hud_modes[j])) {
                hud->style[i] = j;
                break;
            }
        }
        if (hud->style[i] != HUD_CLASSIC) any = 1;
    }
    return any;
}

void fight_hud_start(void) {
    FightHud hud;
    if (looks(&hud)) hud_art_start();
}

int host_hud_styles(FightHud* hud) {
    return looks(hud) && hud_art_load() && !rd_discard;
}

#define WHITE 0xffffffffu
#define EMPTY 0xff21152fu

/* where a look's band of the atlas has its halftone, as long and as high as the longest bar */
#define HALFTONE_X 784
#define HALFTONE_Y 8

float hud_mirror(int side, float x) {
    return side ? 640 - x : x;
}

unsigned hud_blend(unsigned a, unsigned b, float t) {
    unsigned out = 0xff000000;
    if (t <= 0) return a | out;
    if (t >= 1) return b | out;
    for (int k = 0; k < 24; k += 8) {
        int from = (a >> k) & 255, to = (b >> k) & 255;
        out |= (unsigned)(from + (to - from) * t + 0.5f) << k;
    }
    return out;
}

/* Straight from orange to purple goes through salmon and grey pink, which no fire has. This goes through red heat. */
unsigned hud_heat(unsigned orange, unsigned purple, float t) {
    return t < .5f ? hud_blend(orange, 0xffff1838, t * 2) : hud_blend(0xffff1838, purple, t * 2 - 1);
}

unsigned hud_shade(HudBrush b, unsigned c) {
    return ((unsigned)(255 * b.alpha) << 24) | (hud_blend(0xff000000, c, b.light) & 0xffffff);
}

/* own: the port's art, finer than the game's pixels, which no pixel art filter may touch (RD_STATE's hires) */
static void strip(const RD_TEXTURE* tex, int own, int blend, const RD_VTX* v, int n) {
    RD_STATE state = { .list = RD_TRANS, .depth = RD_GREATER, .src = RD_SRC_ALPHA,
                       .dst = blend == HUD_ADD ? RD_ONE : RD_INV_SRC_ALPHA,
                       .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .fog = RD_FOG_NONE,
                       .uv_mode = 3, .origin = RD_FRONT, .tex = tex,
                       .bilinear = own != 0, .hires = own };
    rd_strip(&state, v, n);
}

void hud_strip(const RD_TEXTURE* tex, int blend, const RD_VTX* v, int n) {
    strip(tex, tex != NULL, blend, v, n);
}

/* A part of the atlas. x and w run towards the middle from either player; upright keeps text readable on both sides. */
static void tile(HudBrush b, float x, float y, float w, float h, int u, int v, int tw, int th,
                 int upright, unsigned tint) {
    int flip = b.side && upright;
    float l = hud_mirror(b.side, x), r = hud_mirror(b.side, x + w), top = ((b.style - 1) * 168 + v) / 512.f;
    float from = (u + (flip ? tw : 0)) / 1024.f, to = (u + (flip ? 0 : tw)) / 1024.f, foot = top + th / 512.f;
    unsigned c = hud_shade(b, tint);
    RD_VTX p[] = { { l, y, .02f, from, top, c, 0 }, { r, y, .02f, to, top, c, 0 },
                   { l, y + h, .02f, from, foot, c, 0 }, { r, y + h, .02f, to, foot, c, 0 } };
    hud_strip(&hud_art, HUD_OVER, p, 4);
}

void host_hud_clock(int style, int seconds) {
    HudBrush b = { 0, style, 1, 1 };
    tile(b, 272, 0, 96, 76, 304, 0, 96, 76, 0, WHITE);
    if (seconds < 0) {
        tile(b, 294, 13, 52, 50, 724, 0, 52, 50, 0, WHITE);
    } else {
        float gap = style == HUD_PANEL ? 9 : 7;
        unsigned color = seconds < 10 ? 0xffff6655 : WHITE;
        for (int i = 0; i < 2; ++i) {
            int digit = (i ? seconds : seconds / 10) % 10;
            tile(b, 304 + (i ? gap : -gap), 13, 32, 50, 400 + digit * 32, 0, 32, 50, 0, color);
        }
    }
}

/* what host_hud_liquid says of the meter drawn next */
static HudLiquid liquid;
static int liquid_given;

void host_hud_liquid(const HudLiquid* l) {
    liquid = *l, liquid_given = 1;
}

/* and what host_hud_smoke says of the smoke over it: nothing, from a patch of an earlier build */
static HudSmoke smoke;
static int smoke_given;

void host_hud_smoke(const HudSmoke* s) {
    smoke = *s, smoke_given = 1;
}

/* Back to front: the fire, its smoke, the cells, the frame that cuts them, what spills over its dividers, the licks in
   front */
void host_hud_meter(int style, int side, int points, float trail) {
    HudBrush b = { side, style, 1, 1 };
    int panel = style == HUD_PANEL, jazz = style == HUD_JAZZ, full = points >= 720;
    /* a patch of an earlier build says nothing of the liquid: it stands at the balance */
    HudLiquid l = { .tick = host_frame(), .shown = points, .level = points / 144, .caught = full, .burn = full,
                    .beat = host_frame() };
    if (liquid_given) l = liquid;
    liquid_given = 0;
    /* player 2's clocks are elsewhere, or the two bars would burn and bubble as mirror images */
    int apart = side ? 1337 : 0;
    HudMeter m = { style, side, points, trail, l.tick + apart, l.shown, l.level, l.pour, l.fall, l.spent, l.caught, l.burn,
                   l.rise, l.psycho, l.beat + apart };
    /* the fire's light on the frame */
    unsigned frame = hud_blend(WHITE, hud_heat(0xffffc896, 0xfff0c4ff, m.psycho), .6f * m.burn * m.caught);
    hud_fire_draw(&m, 0);
    hud_smoke_draw(&m, smoke_given ? &smoke : NULL);
    smoke_given = 0;
    hud_meter_draw(&m, 0);
    tile(b, 0, 423, 300, 56, 0, 100, 300, 56, 0, frame);
    hud_meter_draw(&m, 1);
    hud_fire_draw(&m, 1);
    if (panel) tile(b, 0, 425, 72, 56, 784, 44, 72, 56, 0, side ? 0xffff4662 : 0xff46a2ff);
    tile(b, 14, jazz ? 423 : 427, 36, 50, 400 + 36 * (points / 144), 56, 36, 50, 1, WHITE);
    tile(b, 55, panel ? 464 : jazz ? 455 : 460, 68, 15, 644, 92, 68, 15, 1, WHITE);
}

static const RD_TEXTURE* texture(int index) {
    if ((unsigned)index >= NL_MAX_TEX || !nl_tex[index].loaded) return NULL;
    nl_tex_use(&nl_tex[index]);
    return &nl_tex[index].tex;
}

/* The portraits' windows in the frames, player 1's, y from the row's top, as fight_hud.svg has them: a convex outline's
   corners, or with none a circle about x, y */
typedef struct {
    int corners;
    float at[8][2];
    float x, y, r;
} HudWindow;

static const HudWindow hud_windows[HUD_STYLE_COUNT][2] = {   /* the point fighter's, a partner's */
    { { 0 } },
    { { 8, { { 12.4, 18 }, { 42.8, 18 }, { 50, 25.2 }, { 50, 43.9 }, { 43.7, 51 }, { 12.2, 51 }, { 9, 47.8 }, { 9, 22.1 } } },
      { 4, { { 25.2, 1.2 }, { 43.8, 1.2 }, { 43.8, 17.8 }, { 25.2, 17.8 } } } },
    { { 4, { { 10.7, 16.1 }, { 56, 12.8 }, { 44.6, 51.1 }, { 13.1, 55.9 } } },
      { 4, { { 21.3, 1.5 }, { 43.6, 0.7 }, { 39, 17.6 }, { 19, 20 } } } },
    { { .x = 31, .y = 32, .r = 21 }, { .x = 30, .y = 7, .r = 9.6f } },
};

/* what is behind the faces, alpha, beta and gamma, as in the game's own pictures (flat, nl_painting_art.c) */
static const unsigned type_grounds[] = { 0xffff0000, 0xff00d300, 0xff0808ff };

/* a circle is drawn with this many corners: none shows at several times the game's size */
#define ROUND 64

/* the box round a window: its middle, and half its width and height */
static void window_box(const HudWindow* w, float* cx, float* cy, float* rx, float* ry) {
    float l = w->x - w->r, r = w->x + w->r, t = w->y - w->r, b = w->y + w->r;
    if (w->corners) l = r = w->at[0][0], t = b = w->at[0][1];
    for (int i = 1; i < w->corners; ++i) {
        l = fminf(l, w->at[i][0]), r = fmaxf(r, w->at[i][0]);
        t = fminf(t, w->at[i][1]), b = fmaxf(b, w->at[i][1]);
    }
    *cx = (l + r) / 2, *cy = (t + b) / 2, *rx = (r - l) / 2, *ry = (b - t) / 2;
}

/* The fighter's picture fills the window, cut at the top and bottom or at the sides where that is no square, and goes on
   half a pixel (LAP) under the frame, whose edge cuts it. It is the face of the fighter's painting, in the first frames
   of a fight, while that is made, only the flat colour behind it, or with no painting the game's own small picture.
   Both sides read the same bottom-up picture with their outside edge first. */
static void portrait(HudBrush b, const HudLife* f, float y) {
    const HudWindow* w = &hud_windows[b.style][f->slot != 0];
    int painted = 0, n = w->corners ? w->corners : ROUND;
    const RD_TEXTURE* pic;
    float cx, cy, rx, ry;
    RD_VTX v[ROUND];
#ifdef NL_PAINTINGS
    painted = f->portrait == nl_painting_index;
#endif
    pic = painted ? nl_painting_texture : texture(f->portrait);
    if (!pic && !painted) return;
    window_box(w, &cx, &cy, &rx, &ry);
    /* half of the picture across half the window; the game's own has an edge that is not to be seen */
    float part = (painted ? .5f : .482f) / (fmaxf(rx, ry) + LAP);
    for (int i = 0; i < n; ++i) {
        int k = i & 1 ? (i + 1) / 2 : (n - i / 2) % n;      /* from side to side, as a strip goes over a convex shape */
        float dx, dy;
        if (w->corners) {
            dx = (w->at[k][0] - cx) * (rx + LAP) / rx, dy = (w->at[k][1] - cy) * (ry + LAP) / ry;
        } else {
            dx = (w->r + LAP) * cosf(k * 6.2831853f / ROUND), dy = (w->r + LAP) * sinf(k * 6.2831853f / ROUND);
        }
        v[i] = (RD_VTX){hud_mirror(b.side, cx + dx), y + cy + dy, .02f, .5f - dx * part, .5f - dy * part,
                        hud_shade(b, pic ? WHITE : (unsigned)f->assist < 3 ? type_grounds[f->assist] : EMPTY), 0};
    }
    strip(pic, painted ? 2 : 0, HUD_OVER, v, n);
}

static void identity(HudBrush b, const HudLife* f, float y, int bench) {
    int jazz = b.style == HUD_JAZZ;
    if ((unsigned)f->fighter < 59) {
        int id = f->fighter;
        HudBrush names = b;
        names.style = id / 24 + 1;
        tile(names, bench ? 46 : 53, y + (bench ? (jazz ? 8 : 10) : 39),
             bench ? 84 : 104, bench ? 10 : 14,
             304 + id % 6 * 120, 110 + id % 24 / 6 * 14, 120, 14, 1, jazz ? 0xfffff4d9 : WHITE);
    }
    if (f->waiting) {
        float cx, cy, rx, ry;
        window_box(&hud_windows[b.style][bench], &cx, &cy, &rx, &ry);
        float r = fminf(rx, ry);
        tile(b, cx - r, y + cy - r, 2*r, 2*r, 735, 54, 26, 28, 1, WHITE);
    }
}

/* A life bar's outline, player 1's, y from its row's top: from the portrait's frame, over its last tip pixels
   closing to a point, at its top (point 0) or halfway down (.5), or, where round is set, to half a circle. Health
   fills it from that end outwards, so the last of it is the end. The frames in fight_hud.svg have a window of the
   same outline. */
typedef struct {
    float x, y, w, h, tip, point;
    int round;
} HudBar;

static const HudBar hud_bars[HUD_STYLE_COUNT][2] = {   /* the point fighter's, a partner's */
    { { 0 } },
    { { 54, 23, 234, 15, 8, .5f }, { 47, 3, 170, 7, 5, .5f } },
    { { 57, 19, 224, 16, 8, 0 }, { 45, 3, 170.5f, 7, 6.5f, 0 } },
    { { 55, 22, 218, 14, 7, .5f, 1 }, { 42, 2, 166, 6, 3, .5f, 1 } },
};

/* The bars go under the portrait and the frame, whose edges cut them: half a pixel (LAP) above and below, the point a
   pixel longer than its window, a round end half a pixel all round, and a full bar on under the portrait's frame, which
   has no upright side */
#define POINT_LAP 1
#define UNDER 6

/* a round end is drawn in this many steps of its quarter turn: no corner shows at several times the game's size */
#define ARC 14

static float bar_end(const HudBar* bar) {
    return bar->x + bar->w + (bar->round ? LAP : POINT_LAP);
}

/* the columns from which the outline takes a new direction, outside to end; the first is where the end begins */
static int bar_bends(const HudBar* bar, float* x) {
    float reach = bar->round ? bar->tip + LAP : bar->tip;
    x[0] = bar_end(bar) - reach;
    if (!bar->round) return 1;
    for (int i = 1; i < ARC; ++i) x[i] = x[0] + reach * sinf(i * 1.5707963f / ARC);
    return ARC;
}

/* how far down the bar is at x: part 0 its upper edge, 1 its lower */
static float bar_y(const HudBar* bar, float x, float part) {
    float reach = bar->round ? bar->tip + LAP : bar->tip, t = (x - (bar_end(bar) - reach)) / reach;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    if (bar->round) t = 1 - sqrtf(1 - t * t);
    return bar->y + bar->h * (t * bar->point + (1 - t) * part);
}

/* from and to: along the bar; upper and lower: parts of its height, squeezed together in the end */
static void bar_band(HudBrush b, const HudBar* bar, float from, float to, float upper, float lower,
                     unsigned top, unsigned bottom, const RD_TEXTURE* tex) {
    float x[ARC + 2], bends[ARC];
    int n = 0, count = bar_bends(bar, bends);
    if (to >= bar->x + bar->w) to = bar_end(bar);
    x[n++] = from;
    for (int i = 0; i < count; ++i) {
        if (bends[i] > from && bends[i] < to) x[n++] = bends[i];
    }
    x[n++] = to;
    RD_VTX v[2 * (ARC + 2)];
    for (int i = 0; i < 2 * n; ++i) {
        float px = x[i/2], py = bar_y(bar, px, i & 1 ? lower : upper);
        v[i] = (RD_VTX){hud_mirror(b.side, px), py, .02f, (HALFTONE_X + px - bar->x) / 1024,
                        ((b.style - 1) * 168 + HALFTONE_Y + py - bar->y) / 512, hud_shade(b, i & 1 ? bottom : top), 0};
    }
    hud_strip(tex, HUD_OVER, v, 2 * n);
}

/* The arcade bar's colours (gauge_vtx_col_tbl, src/gauge.c): the assist type's, alpha, beta or gamma, at the inner end,
   running to yellow where the health ends */
static const unsigned type_colors[] = { 0xffff40ff, 0xff00ff00, 0xff00c0ff };
#define BAR_YELLOW 0xffffff00u

/* The fill reuses the game's drop samples, including a frozen, partially spread drop on an early tag. Outside the
   transition a two-column gradient suffices, with more where the outline bends. */
static void bar_fill(HudBrush b, const HudBar* bar, const HudLife* f, float from) {
    float end = bar_end(bar), bends[ARC];
    int count = bar_bends(bar, bends);
    unsigned type = (unsigned)f->assist < 3 ? type_colors[f->assist] : BAR_YELLOW;
    int rows = f->bloom ? 6 : 1, cols = f->bloom ? 64 : 1;
    for (int j = 0; j < rows; ++j) {
        RD_VTX v[2 * (65 + ARC)];
        int n = 0, next = 0;
        while (next < count && bends[next] <= from) ++next;
        for (int i = 0; i <= cols; ++i) {
            float t = (float)i / cols;
            if (next < count) {
                float at = (bends[next] - from) / (end - from);
                if (t >= at) ++next;
                if (t > at) t = at, --i;
            }
            float x = from + t * (end - from);
            unsigned base = hud_blend(BAR_YELLOW, type, t);
            float sample = cols * (1 - t);
            int s = (int)sample < cols ? (int)sample : cols - 1;
            for (int k = 0; k < 2; ++k) {
                float weight = f->strength;
                if (f->bloom)
                    weight = f->bloom[j+k][s] + (f->bloom[j+k][s+1] - f->bloom[j+k][s]) * (sample - s);
                unsigned c = hud_blend(base, f->paint, weight / 32);
                v[n++] = (RD_VTX){hud_mirror(b.side, x), bar_y(bar, x, (float)(j+k) / rows), .02f,
                                  0, 0, hud_shade(b, c), 0};
            }
        }
        hud_strip(NULL, HUD_OVER, v, n);
    }
}

static void health(HudBrush b, const HudLife* f, float y) {
    HudBar bar = hud_bars[b.style][f->slot != 0];
    float end = bar.x + bar.w;
    /* multiplied first, so a full bar is exactly its width; the least still shows */
    float hp = fminf(fmaxf(bar.w * f->health / f->max_health, 4), bar.w);
    float red = fminf(bar.w * f->recoverable / f->max_health, bar.w);
    bar.y += y - LAP, bar.h += 2 * LAP;
    float from = hp < bar.w ? end - hp : bar.x - UNDER;
    bar_band(b, &bar, bar.x - UNDER, end, 0, 1, EMPTY, EMPTY, NULL);
    if (f->health <= 0) return;
    if (red > hp) bar_band(b, &bar, red < bar.w ? end - red : bar.x - UNDER, end, 0, 1, 0xffff5362, 0xffcb1037, NULL);
    bar_fill(b, &bar, f, from);
    if (b.style == HUD_PANEL) {
        bar_band(b, &bar, from, end, 0, 1, WHITE, WHITE, &hud_art);
    } else {
        HudBrush gloss = b, floor = b;
        gloss.alpha *= .43f, floor.alpha *= .16f;
        bar_band(gloss, &bar, from, end, 0, (1 + LAP) / bar.h, WHITE, WHITE, NULL);
        bar_band(floor, &bar, from, end, .8f, 1, 0xff2a0c30, 0xff2a0c30, NULL);
    }
    if ((bar.round || hp > bar.tip) && hp < bar.w) bar_band(b, &bar, from, from + 1, 0, 1, WHITE, WHITE, NULL);
}

void host_hud_life(const HudLife* f) {
    HudBrush b = { f->side, f->style, f->opacity, f->brightness };
    int bench = f->slot != 0, panel = f->style == HUD_PANEL, jazz = f->style == HUD_JAZZ;
    float pitch = jazz ? 19 : panel ? 23 : 21;
    float y0 = f->old_slot ? 55 + pitch * (f->old_slot - 1) : 0;
    float y1 = bench ? 55 + pitch * (f->slot - 1) : 0;
    float y = roundf(y0 + (y1 - y0) * f->move);
    unsigned frame = WHITE;
    if (f->spread > 5)
        frame = hud_blend(WHITE, f->paint, (f->spread - 5) * f->strength / (27.f * 32));
    health(b, f, y);
    portrait(b, f, y);
    if (bench) {
        tile(b, 0, y - 6, 232, 32, 0, jazz ? 68 : 66, 232, 32, 0, frame);
    } else {
        tile(b, 0, y, 302, 64, 0, 0, 302, 64, 0, frame);
    }
    identity(b, f, y, bench);
}
