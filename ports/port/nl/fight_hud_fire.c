/* The full meter's fire. bake_fire.cjs bakes a book of heat that loops in time; this file colours it once and lays it
   over the bar in two reads behind the frame and a small one in front. A read is a row of tiles which overlap and fade
   into each other, each at a moment of the book and facing a way of its own, so that no shape is seen twice along the
   bar; the row slides slowly, so that a tile is not seen looping in one place. Everything drawn follows from the meter
   and the match's clock: the textures are the only thing kept between calls (fight_hud_art.c has them made).
   Positions are along the bar, in game pixels from the first cell's left wall, and heights are above the cells' top. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include "fight_hud_draw.h"

/* The book, as bake_fire.cjs lays it out */
enum { SHEET_W = 1024, SHEET_H = 512, FRAME_W = 256, FRAME_H = 64, ACROSS = 4, FRAMES = 28, GUARD = 2, BASE_ROW = 60,
       SPARK_ROW = 448, SPARK = 32 };
#define FRAME_TICKS 3.5f
#define INK_TICKS 4.5f      /* and Panel Break's, which holds each drawing and then changes it whole */
#define TILE 126.f          /* a frame's width and height in pixels, at its own size */
#define TALL 29.f
#define RISE 0.5f           /* the gas's speed at the base, in pixels a tick, and what each pixel up adds to it */
#define GAIN 0.03f

#define CEILING 25.f        /* no flame of the calm fire burns higher, */
#define HIGHER 5.f          /* and no driven one more than this above it: the aura is no higher */
#define PAST 5.f            /* or farther past the bar's ends */
#define FADE 26.f           /* how far a tile overlaps the next */

enum { PAINTED, INKED, MAPS };      /* INKED is Panel Break's */
static uint16_t texels[MAPS][SHEET_H][SHEET_W];
static RD_TEXTURE maps[MAPS];

/* Heat to colour, straight alpha. The cold end keeps the flame's edge colour, for the reads between it and nothing. */
typedef struct { float heat; unsigned argb; } Stop;

static const Stop heats[8] = {
    { 0, 0x00780800 }, { .10f, 0x00900c00 }, { .24f, 0x88b81800 }, { .40f, 0xdce84006 },
    { .58f, 0xf4ff8010 }, { .77f, 0xffffba2c }, { .92f, 0xffffe67c }, { 1, 0xfffff8dc } };
#define INK 0xff14060cu
static const unsigned flats[3] = { 0xffe02410, 0xffff8412, 0xffffe650 };

static unsigned ramp(const Stop* s, float heat, float dither) {
    unsigned out = 0;
    while (heat > s[1].heat) s++;
    float t = (heat - s[0].heat) / (s[1].heat - s[0].heat);
    for (int k = 0; k < 32; k += 8) {
        float a = (s[0].argb >> k) & 255, b = (s[1].argb >> k) & 255, c = (a + (b - a) * t) / 17 + dither;
        out |= (unsigned)(c < 0 ? 0 : c > 15 ? 15 : c) << (k / 2);
    }
    return out;
}

static unsigned pack(unsigned c) {
    return (c >> 16 & 0xf000) | (c >> 12 & 0xf00) | (c >> 8 & 0xf0) | (c >> 4 & 15);
}

/* A texel's place dx and dy away inside its own frame, round the tile's seam */
static int beside(int x, int y, int dx, int dy) {
    int left = x & -FRAME_W, top = y & -FRAME_H, tile = FRAME_W - 2 * GUARD;
    int row = y - top + dy, col = x - left - GUARD + dx;
    col += col < 0 ? tile : col >= tile ? -tile : 0;
    row = row < 0 ? 0 : row >= FRAME_H ? FRAME_H - 1 : row;
    return (top + row) * SHEET_W + left + GUARD + col;
}

/* The heat Panel Break draws from: smoothed out, more up than across to keep its tongues pointed, and cooling
   towards a tile's two ends, so that its flames close there inside a pen line of their own. Ink cannot thin out over the next tile as the painted fire does. */
static void soften(const uint8_t* sheet, uint8_t* soft) {
    for (int y = 0; y < SPARK_ROW; y++) {
        int column[FRAME_W];
        for (int x = 0; x < SHEET_W; x++) {
            int in = x % FRAME_W - GUARD, end = in < FRAME_W / 2 - GUARD ? in : FRAME_W - 2 * GUARD - 1 - in, sum = 0;
            if (in == -GUARD) {
                for (int i = 0; i < FRAME_W; i++) {
                    column[i] = 0;
                    for (int j = -3; j <= 3; j++) column[i] += sheet[beside(x + i, y, 0, j)];
                }
            }
            for (int i = -1; i <= 1; i++) sum += column[beside(x, y, i, 0) % FRAME_W];
            soft[y * SHEET_W + x] = (uint8_t)(sum / 21 * fmaxf(0, fminf(1, .1f + end / 34.f)));
        }
    }
}

/* Three flat tones, and the line round them */
static unsigned inked(const uint8_t* soft, int x, int y, const unsigned* tone) {
    int heat = soft[y * SHEET_W + x], line = 0;
    if (heat >= 78) return pack(tone[(heat >= 138) + (heat >= 196)]);
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2 && !line; i++) line = i * i + j * j <= 5 && soft[beside(x, y, i, j)] >= 78;
    return line ? pack(INK) : pack(INK) & 0xfff;
}

static const uint8_t* book;     /* the sheet as it came, for hud_fire_heat */

void hud_fire_load(const uint8_t* sheet) {
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    static uint16_t painted[256][16];           /* by heat and dither */
    uint8_t* soft = maps[0].serial ? NULL : malloc(SHEET_W * SHEET_H);
    if (!soft) return;
    book = sheet;
    soften(sheet, soft);
    for (int i = 0; i < 256 * 16; i++) painted[i >> 4][i & 15] = ramp(heats, (i >> 4) / 255.f, ((i & 15) + .5f) / 16);
    for (int y = 0; y < SHEET_H; y++) {
        for (int x = 0; x < SHEET_W; x++) {
            int heat = sheet[y * SHEET_W + x];
            /* the spark is white, for the vertices to colour */
            texels[PAINTED][y][x] = y >= SPARK_ROW ? (unsigned)(heat + 8) / 17 << 12 | 0xfff
                                                   : painted[heat][bayer[y & 3][x & 3]];
            texels[INKED][y][x] = y >= SPARK_ROW ? (heat > 76 ? 0xffff : 0x0fff) : inked(soft, x, y, flats);
        }
    }
    free(soft);
    for (int i = 0; i < MAPS; i++)
        maps[i] = (RD_TEXTURE){ .width = SHEET_W, .height = SHEET_H, .format = RD_ARGB4444, .texels = texels[i], .serial = 1 };
}

static float clamp(float x) {
    return x > 0 ? x < 1 ? x : 1 : 0;       /* not a number is 0 */
}

static float ease(float x) {
    x = clamp(x);
    return x * x * (3 - 2 * x);
}

static float turn(double x, double n) {     /* x round a circle n long */
    double r = fmod(x, n);
    return (float)(r < 0 ? r + n : r);
}

static float chance(unsigned a, unsigned b, unsigned c) {
    unsigned h = a * 0x27d4eb2du ^ b * 0x165667b1u ^ c * 0x9e3779b1u;
    h = (h ^ h >> 15) * 0x2c1b3c6du, h = (h ^ h >> 12) * 0x297a2d39u;
    return (h >> 8 ^ h >> 23) % 65536 / 65536.f;
}

typedef struct {
    const HudMeter* m;
    HudCells cell;
    float length, caught, burn, rise, tall, psycho;     /* tall: the height, 0 the calm fire's, 1 the driven one's */
} Fire;

/* How high the fire stands and how solid it is at x: the bar's ends, the catching front, the gusts. cold: how far it has
   gone out there, 0 to 1 */
typedef struct { float height, alpha, sway, cold; } Stand;

static Stand stand(const Fire* f, float x) {
    float t = f->m->beat, end = fminf(x + PAST, f->length + PAST - x);
    /* it catches along the bar, and dies down all at once wherever it had got to */
    float lit = ease((f->caught * (f->length + 60) - x) / 48);
    float flare = f->caught < 1 ? 4 * lit * (1 - lit) * f->burn : 0;
    /* it does not go out evenly: here a tongue is gone early, there one holds on to the end */
    float holds = .5f + .28f * sinf(x * .083f + t * .013f) + .22f * sinf(x * .191f - t * .021f + 2);
    float left = clamp(f->burn * 1.7f - .7f * holds);
    float gust = .13f * sinf(x * .061f + t * .047f) + .09f * sinf(x * .107f - t * .083f + 2) + .05f * sinf(x * .023f + t * .19f);
    /* driven hard, some of it leaps and some of it is torn down, and it whips about */
    float wild = f->rise, leap = .10f * sinf(x * .149f + t * .071f) + .07f * sinf(x * .083f - t * .137f + 1);
    gust = .92f + gust * (1 + .5f * wild) + leap * wild;
    /* a drawn flame that is cut off by the bar's end shows it, so those shrink to nothing there */
    int ink = f->m->style == HUD_PANEL;
    float low = ink ? .12f * clamp(end / 7) : .35f;
    /* and ink does not fade: it goes down into the bar */
    float sinks = ink ? ease(2.2f * left) : 1;
    return (Stand){ (low + (1 - low) * ease(end / 24)) * (.25f + .75f * lit) * (.45f + .55f * left) * sinks
                        * (gust * (1 + .24f * f->tall) + .25f * flare),
                    ease(end / (ink ? 3 : 9)) * clamp(lit * 1.6f) * clamp(left * (ink ? 20 : 2.6f)),
                    (1 + 1.2f * wild) * (1.6f * sinf(x * .037f - t * .052f) + .9f * sinf(x * .09f - t * .121f)),
                    1 - left };
}

/* One read of the book. wide and tall scale it, rate is its speed, drift its slide along the bar in pixels a tick
   (kept slow: a slide, not a wind), foot the height it stands at, melt how far up from there it comes out of nothing,
   light how bright its red heat is. */
typedef struct {
    float wide, tall, rate, drift, foot, melt, alpha, light;
    unsigned tint;
} Read;

/* The screen's x for a place along the bar, leaning as the cells do and held to the bar's ends */
static float place(const Fire* f, float x, float up) {
    x = fmaxf(-PAST, fminf(f->length + PAST, x - f->cell.slant * up / f->cell.h));
    return hud_mirror(f->m->side, f->cell.x + x);
}

/* Where a tile needs its columns: its own fades, its middle and thirds for the gusts, and the bar's ends,
   where the fire dies away */
static int columns(float* x, float from, float to, float left, float tile) {
    float a = fmaxf(from, left), z = fminf(to, left + tile);
    float want[] = { left + FADE, left + tile * .34f, left + tile / 2, left + tile * .66f, left + tile - FADE,
                     from + 7, from + 26, to - 26, to - 7, z };
    int n = 0;
    x[n++] = a;
    for (int i = 0; i < (int)(sizeof want / sizeof *want); i++) {
        int k = n;
        if (want[i] <= a || want[i] > z || (want[i] < z && want[i] > z - 2)) continue;
        for (; x[k - 1] > want[i]; k--) x[k] = x[k - 1];
        x[k] = want[i], n++;
    }
    return n;
}

/* A dying flame cools from its tips down, to a dark red, before the smoke has it (fight_hud_smoke.c) */
static unsigned cooled(const Fire* f, unsigned tint, float cold, int foot) {
    if (f->m->style == HUD_PANEL) foot = 0;     /* flat colours cool as one */
    return hud_blend(tint, hud_heat(0xff902810, 0xff581c98, f->psycho), ease(2 * cold - (foot ? .8f : 0)));
}

/* One tile, at one frame of the book. lift moves it with the gas, by that many ticks. */
static void tile(const Fire* f, const Read* r, const RD_TEXTURE* map, unsigned tint, float left, int flip, int frame,
                 float lift, float alpha) {
    float wide = TILE * r->wide, x[11];
    int n = columns(x, -PAST, f->length + PAST, left, wide);
    float u0 = (frame % ACROSS * FRAME_W + GUARD) / (float)SHEET_W, us = (FRAME_W - 2 * GUARD) / (float)SHEET_W;
    float v1 = (frame / ACROSS * FRAME_H + BASE_ROW) / (float)SHEET_H, vs = 2 * TALL / SHEET_H;
    HudBrush b = { f->m->side, f->m->style, 0, 1 };
    RD_VTX v[22], low[22];
    float seen = 0;
    int ink = f->m->style == HUD_PANEL;
    for (int i = 0; i < n; i++) {
        Stand s = stand(f, x[i]);
        float h = s.height * r->tall, u = (x[i] - left) / wide;
        float fade = ink ? 1 : clamp(fminf(u, 1 - u) * wide / FADE);
        float foot = r->foot + lift * RISE * h, top = r->foot + h * (TALL + lift * (RISE + GAIN * TALL));
        top = fminf(top, CEILING + HIGHER * clamp(f->tall));
        b.alpha = clamp(alpha * s.alpha * fade), seen += b.alpha;
        unsigned c = hud_shade(b, cooled(f, tint, s.cold, 0)), hot = hud_shade(b, cooled(f, tint, s.cold, 1));
        u = u0 + us * (flip ? 1 - u : u);
        v[2 * i] = (RD_VTX){ place(f, x[i] + s.sway * h, top), f->cell.y - top, .02f, u, v1 - vs, c, 0 };
        v[2 * i + 1] = (RD_VTX){ place(f, x[i], foot), f->cell.y - foot, .02f, u, v1, hot, 0 };
        if (r->melt > 0) {
            RD_VTX *a = &v[2 * i], *z = &v[2 * i + 1];
            float t = fminf(1, r->melt / fmaxf(top - foot, .1f));
            low[2 * i + 1] = *z, low[2 * i + 1].base &= 0xffffff;
            z->x += (a->x - z->x) * t, z->y += (a->y - z->y) * t, z->v += (a->v - z->v) * t;
            low[2 * i] = *z;
        }
    }
    if (seen <= 0) return;
    hud_strip(map, HUD_OVER, v, 2 * n);
    if (r->melt > 0) hud_strip(map, HUD_OVER, low, 2 * n);
}

static void row(const Fire* f, const Read* r, const RD_TEXTURE* map, unsigned tint, int frame, float lift, float alpha) {
    float pitch = TILE * r->wide - FADE;
    double slid = (double)f->m->beat * r->drift;
    int first = (int)floor((-PAST - FADE - slid) / pitch);
    for (int i = first; i < first + 7; i++) {
        float left = (float)(i * (double)pitch + slid);
        if (left > f->length + PAST - 2 || left + pitch + FADE < 2 - PAST) continue;
        unsigned own = (unsigned)(chance(i, (unsigned)(r->wide * 100), 6) * 2 * FRAMES);
        tile(f, r, map, tint, left, own & 1, (frame + own / 2) % FRAMES, lift, alpha);
    }
}

/* A read's place in the book. Whole new drawings at the driven fire's speed would flicker, so ink has only half of what
   that gains: its clock is the mean of the fire's and the match's, which cannot jump as both only ever go on. */
static float clock_of(const Fire* f, const Read* r) {
    double clock = f->m->style == HUD_PANEL ? (f->m->beat + (double)f->m->tick) / 2 / INK_TICKS
                                            : (double)f->m->beat / FRAME_TICKS;
    return turn(clock * r->rate, FRAMES);
}

/* Two frames of the book over each other, each carried along at the gas's own speed, so that the tongues climb
   between frames instead of dissolving. The two weights add up to about one solid flame.
   On the way to Psycho Power the flames redden, and the aura takes their shapes over and goes on from there
   (fight_hud_aura.c). So a side's fire is only ever drawn in one colour, in up to 490 vertices. */
static void read_book(const Fire* f, const Read* r) {
    float at = clock_of(f, r), part = at - floorf(at), p = f->psycho;
    int inks = f->m->style == HUD_PANEL, frame = (int)at % FRAMES;
    float weight = (inks ? 1 : r->alpha) * clamp(1.6f - 1.6f * ease(HUD_AURA_TAKES * p));
    unsigned tint = hud_blend(r->tint, hud_blend(0, inks ? 0xffff7a5c : 0xffff8a48, r->light), ease(2 * p));
    const RD_TEXTURE* map = &maps[inks ? INKED : PAINTED];
    Read sinking = *r;
    /* drawn flames do not fade: they sink into the aura, which has no ink of its own until they are gone */
    if (inks && p > 0) {
        sinking.tall *= 1 - ease(5.2f * p), r = &sinking, weight = 1;
        if (sinking.tall < .2f) return;
    }
    if (weight <= 0) return;
    if (inks) {                 /* drawn frames, held, as a cartoon's are */
        row(f, r, map, tint, frame, 0, weight);
    } else {
        row(f, r, map, tint, frame, part * FRAME_TICKS, weight * cosf(part * 1.5707963f));
        row(f, r, map, tint, (frame + 1) % FRAMES, (part - 1) * FRAME_TICKS, weight * sinf(part * 1.5707963f));
    }
}

/* The heat at a place of the sheet, between its texels */
static float heat_at(float x, float y) {
    int xi = (int)x, yi = (int)y;
    float fx = x - xi, fy = y - yi;
    const uint8_t* p = book + yi * SHEET_W + xi;
    return ((p[0] * (1 - fx) + p[1] * fx) * (1 - fy) + (p[SHEET_W] * (1 - fx) + p[SHEET_W + 1] * fx) * fy) / 255;
}

/* Places to read the fire back at: w columns from x0 on, rows from low on upwards, step pixels apart */
typedef struct {
    float* heat;
    int w, rows;
    float x0, low, step;
    const Stand* stands;        /* how the fire stands at each column */
} Grid;

/* What tile lays down, read back at a grid's places */
static void tile_heat(const Fire* f, const Read* r, float left, int flip, int frame, float lift, float share,
                      const Grid* g) {
    float wide = TILE * r->wide;
    int ink = f->m->style == HUD_PANEL;
    for (int i = (int)fmaxf(0, ceilf((left - g->x0) / g->step)); i < g->w && g->x0 + i * g->step < left + wide; i++) {
        float x = g->x0 + i * g->step, u = (x - left) / wide, fade = ink ? 1 : clamp(fminf(u, 1 - u) * wide / FADE);
        if (x < -PAST || x > f->length + PAST) continue;
        Stand s = g->stands[i];
        float h = s.height * r->tall, much = share * s.alpha * fade * (ink ? 1 : r->alpha);
        float foot = r->foot + lift * RISE * h, top = r->foot + h * (TALL + lift * (RISE + GAIN * TALL));
        top = fminf(top, CEILING + HIGHER * clamp(f->tall));
        if (much <= 0) continue;
        float per = 1 / fmaxf(top - foot, .1f), span = flip ? -(FRAME_W - 2 * GUARD) : FRAME_W - 2 * GUARD;
        float first = frame % ACROSS * FRAME_W + (flip ? FRAME_W - GUARD : GUARD) - .5f;
        float base = frame / ACROSS * FRAME_H + BASE_ROW - .5f;
        for (int j = (int)fmaxf(0, ceilf((foot - g->low) / g->step)); j < g->rows && g->low + j * g->step <= top; j++) {
            float t = (g->low + j * g->step - foot) * per, at = u - s.sway * h * t / wide;
            if (at >= 0 && at <= 1) g->heat[j * g->w + i] += much * heat_at(first + at * span, base - t * 2 * TALL);
        }
    }
}

/* Light on the air round the bar, added: brightest at the cells' top, breathing */
static void glow(const Fire* f) {
    enum { STEPS = 4 };
    const float rows[4][2] = { { CEILING + HIGHER * f->rise, 0 }, { 13 + 4 * f->rise, .30f }, { 0, 1 }, { -18, 0 } };
    unsigned c = hud_heat(0xffff5a10, 0xffb428ff, f->psycho);
    float t = f->m->beat, breath = .36f + .05f * f->rise + .035f * sinf(t * .071f) + .025f * sinf(t * .173f + 1);
    HudBrush b = { f->m->side, f->m->style, 0, 1 };
    for (int j = 0; j < 3; j++) {
        RD_VTX v[2 * STEPS + 2];
        for (int i = 0; i <= STEPS; i++) {
            float x = -PAST + (f->length + 2 * PAST) * i / STEPS;
            float lit = i % STEPS ? stand(f, x).alpha * (.92f + .08f * sinf(x * .05f - t * .06f)) : 0;
            for (int k = 0; k < 2; k++) {
                b.alpha = clamp(breath * lit * rows[j + k][1]);
                v[2 * i + k] = (RD_VTX){ place(f, x, 0), f->cell.y - rows[j + k][0], .02f, 0, 0, hud_shade(b, c), 0 };
            }
        }
        hud_strip(NULL, HUD_ADD, v, 2 * STEPS + 2);
    }
}

void hud_fire_spark(const HudMeter* m, float x, float up, float size, unsigned color, float alpha) {
    HudCells cell = hud_cells[m->style];
    HudBrush b = { m->side, m->style, clamp(alpha), 1 };
    unsigned c = hud_shade(b, color);
    RD_VTX v[4];
    for (int k = 0; k < 4; k++) {
        float dx = k & 1 ? size : -size, dy = k & 2 ? -size : size;
        v[k] = (RD_VTX){ hud_mirror(m->side, cell.x + x + dx - cell.slant * up / cell.h), cell.y - up - dy, .02f,
                         (k & 1 ? SPARK : 0) / (float)SHEET_W, (SPARK_ROW + (k & 2 ? SPARK : 0)) / (float)SHEET_H, c, 0 };
    }
    hud_strip(&maps[m->style == HUD_PANEL ? INKED : PAINTED], HUD_OVER, v, 4);
}

/* Sparks thrown up by the fire. Each slot throws one, waits its period out and throws another somewhere else. The last
   slots are the driven fire's. The aura has none: it lets go of drops. */
static void embers(const Fire* f, int front) {
    enum { SLOTS = 8, CALM = 5 };
    if (f->psycho >= 1) return;
    unsigned hot = hud_heat(0xffffd868, 0xffffb8ff, f->psycho), cool = hud_heat(0xffff5010, 0xffc030ff, f->psycho);
    HudBrush b = { f->m->side, f->m->style, 0, 1 };
    for (int i = 0; i < (f->rise > 0 ? SLOTS : CALM); i++) {
        unsigned id = i * 2 + front, period = 41 + 7 * i + 3 * front;
        float clock = f->m->beat + id * 37;
        unsigned turn_no = (unsigned)(clock / period);
        float age = (clock - turn_no * period) / (30 + 14 * chance(id, turn_no, 1));
        if (age >= 1) continue;
        float x = 6 + (f->length - 12) * chance(id, turn_no, 2);
        Stand s = stand(f, x);
        float up = 2 + (13 + 9 * chance(id, turn_no, 3)) * (1 - (1 - age) * (1 - age)) * fminf(1, s.height + .15f) * (1 + .75f * f->rise);
        x += (chance(id, turn_no, 4) - .4f) * 14 * (1 + .6f * f->rise) * age + 1.8f * sinf(age * 7 + id) * age;
        x = fmaxf(-2, fminf(f->length + 2, x));
        float size = (2.0f + 1.2f * chance(id, turn_no, 5)) * (1 - .55f * age);
        float flicker = .8f + .2f * sinf(clock * .9f + id);
        b.alpha = clamp(s.alpha * (1 - f->psycho) * (i < CALM ? 1 : f->rise) * flicker * fminf(1, 9 * age)
                        * fminf(1, 2.6f * (1 - age)));
        hud_fire_spark(f->m, x, up, size, hud_blend(hot, cool, age * 1.2f), b.alpha);
    }
}

/* A clear speck of the look's texture, whether it burns or not. The GPU renderer uploads a texture, megabytes of
   it, in the first frame that draws from it. This does not save that work, it moves it: to the first frame with the
   meter in it, which has the atlas to upload anyway, from the one in which the fire catches. */
static void hold(const HudMeter* m) {
    HudCells c = hud_cells[m->style];
    RD_VTX v[4];
    for (int k = 0; k < 4; k++)
        v[k] = (RD_VTX){ hud_mirror(m->side, c.x + (k & 1)), c.y + (k >> 1), .02f, 0, 0, 0xffffff, 0 };
    hud_strip(&maps[m->style == HUD_PANEL ? INKED : PAINTED], HUD_OVER, v, 4);
}

/* Ink draws every tongue as wide as its line makes it, so Panel Break has the book narrower and a little taller, or its
   flames would be lumps */
static Read drawn(const HudMeter* m, Read r) {
    if (m->style == HUD_PANEL) r.wide *= .76f, r.tall *= 1.12f;
    return r;
}

static const Read back[] = {
    { 1.23f, .94f, .83f, -.083f, 0, 0, .92f, .8f, 0xffe08070 },
    { 1.08f, .82f, 1, .071f, 0, 0, 1, 1, 0xffffffff },
};
static const Read licks = { .86f, .50f, 1.13f, .097f, -4.5f, 5, .9f, 1, 0xffffffff };

/* 0 when nothing burns */
static int kindle(Fire* f, const HudMeter* m) {
    *f = (Fire){ .m = m, .caught = clamp(m->caught), .burn = clamp(m->burn), .rise = ease(m->rise),
                 .psycho = clamp(m->psycho) };
    /* The colour comes after the height. The gap between them goes on top, so that the flames shoot up before
       they turn. On the way back the aura sinks, and they come out of it at their calm height, or just under it */
    f->tall = f->rise + .5f * (f->rise - ease(f->psycho));
    f->cell = hud_cells[m->style];
    f->length = 5 * f->cell.w + 4 * f->cell.gap;
    return f->burn > 0 && f->caught > 0;
}

/* The licks in front. The first to go: the smoke needs their share of the vertices */
static Read in_front(const Fire* f) {
    Read r = drawn(f->m, licks);
    float left = clamp(4 * f->burn - 1.8f);
    if (f->m->style != HUD_PANEL) r.alpha *= left;
    else r.tall *= left > .25f ? left : 0;      /* lower ink would be a line */
    return r;
}

unsigned hud_fire_colour(float heat) {
    unsigned out = 0;
    const Stop* s = heats;
    while (heat > s[1].heat) s++;
    for (int k = 0; k < 32; k += 8) {
        float a = s[0].argb >> k & 255, b = s[1].argb >> k & 255;
        out |= (unsigned)(a + (b - a) * (heat - s[0].heat) / (s[1].heat - s[0].heat)) << k;
    }
    return out;
}

void hud_fire_heat(const HudMeter* m, int front, float* heat, int w, int rows, float x, float low, float step) {
    Fire f;
    Stand stands[w];
    Grid g = { heat, w, rows, x, low, step, stands };
    kindle(&f, m);
    for (int i = 0; i < w; i++) stands[i] = stand(&f, x + i * step);
    for (int i = 0; i < w * rows; i++) heat[i] = 0;
    for (int no = front ? 2 : 0; no < (front ? 3 : 2); no++) {
        Read r = no == 2 ? in_front(&f) : drawn(m, back[no]);
        float at = clock_of(&f, &r), part = at - floorf(at), pitch = TILE * r.wide - FADE;
        double slid = (double)m->beat * r.drift;
        int first = (int)floor((-PAST - FADE - slid) / pitch), ink = m->style == HUD_PANEL;
        for (int i = first; i < first + 7; i++) {
            unsigned own = (unsigned)(chance(i, (unsigned)(r.wide * 100), 6) * 2 * FRAMES);
            for (int k = 0; k < (ink ? 1 : 2); k++)
                tile_heat(&f, &r, (float)(i * (double)pitch + slid), own & 1, ((int)at + k + own / 2) % FRAMES,
                          ink ? 0 : (part - k) * FRAME_TICKS, ink ? 1 : k ? part : 1 - part, &g);
        }
    }
}

void hud_fire_draw(const HudMeter* m, int front) {
    Fire f;
    if (!maps[0].serial || m->style <= HUD_CLASSIC || m->style >= HUD_STYLE_COUNT) return;
    if (!front) hold(m);
    if (!kindle(&f, m)) return;
    if (m->style == HUD_PANEL) hud_aura_draw(m, front);
    if (front) {
        Read r = in_front(&f);
        if (r.alpha * r.tall > 0) read_book(&f, &r);
    } else {
        if (m->style != HUD_PANEL) glow(&f);
        for (int i = 0; i < 2; i++) {
            Read r = drawn(m, back[i]);
            read_book(&f, &r);
        }
    }
    if (m->style != HUD_PANEL) hud_aura_draw(m, front);
    embers(&f, front);
}
