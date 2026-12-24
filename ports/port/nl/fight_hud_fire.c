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

#define CEILING 25.f        /* no orange flame burns higher, */
#define HIGHER 11.f         /* and no purple one more than this above it */
#define PAST 5.f            /* or farther past the bar's ends */
#define FADE 26.f           /* how far a tile overlaps the next */

enum { ORANGE, PURPLE, INKED, MAPS = 4 };       /* INKED + ORANGE and INKED + PURPLE are Panel Break's */
static uint16_t texels[MAPS][SHEET_H][SHEET_W];
static RD_TEXTURE maps[MAPS];

/* Heat to colour, straight alpha. The cold end keeps the flame's edge colour, for the reads between it and nothing. */
typedef struct { float heat; unsigned argb; } Stop;

static const Stop ramps[2][8] = {
    { { 0, 0x00780800 }, { .10f, 0x00900c00 }, { .24f, 0x88b81800 }, { .40f, 0xdce84006 },
      { .58f, 0xf4ff8010 }, { .77f, 0xffffba2c }, { .92f, 0xffffe67c }, { 1, 0xfffff8dc } },
    { { 0, 0x00300070 }, { .10f, 0x003c0088 }, { .24f, 0x8858089c }, { .40f, 0xdc9410c4 },
      { .58f, 0xf4dc2cd0 }, { .78f, 0xffff5cd8 }, { .93f, 0xffffa8f0 }, { 1, 0xfffff0ff } },
};
#define INK 0xff14060cu
static const unsigned flats[2][3] = { { 0xffe02410, 0xffff8412, 0xffffe650 }, { 0xff7414c8, 0xffe838c8, 0xffffbcf4 } };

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

void hud_fire_load(const uint8_t* sheet) {
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    static uint16_t painted[2][256][16];        /* by heat and dither */
    uint8_t* soft = maps[0].serial ? NULL : malloc(SHEET_W * SHEET_H);
    if (!soft) return;
    soften(sheet, soft);
    for (int i = 0; i < 2 * 256 * 16; i++)
        painted[i >> 12][i >> 4 & 255][i & 15] = ramp(ramps[i >> 12], (i >> 4 & 255) / 255.f, ((i & 15) + .5f) / 16);
    for (int y = 0; y < SHEET_H; y++) {
        for (int x = 0; x < SHEET_W; x++) {
            int heat = sheet[y * SHEET_W + x];
            for (int hue = 0; hue < 2; hue++) {
                /* the spark is white, for the vertices to colour */
                texels[hue][y][x] = y >= SPARK_ROW ? (unsigned)(heat + 8) / 17 << 12 | 0xfff
                                                   : painted[hue][heat][bayer[y & 3][x & 3]];
                texels[INKED + hue][y][x] = y >= SPARK_ROW ? (heat > 76 ? 0xffff : 0x0fff)
                                                           : inked(soft, x, y, flats[hue]);
            }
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
    float length, caught, burn, rise, tall, psycho;     /* tall: the height, 0 the orange fire's, 1 the purple one's */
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
    return (Stand){ (low + (1 - low) * ease(end / 24)) * (.25f + .75f * lit) * (.45f + .55f * left) * sinks * (gust * (1 + .42f * f->tall) + .25f * flare),
                    ease(end / (ink ? 3 : 9)) * clamp(lit * 1.6f) * clamp(left * (ink ? 20 : 2.6f)),
                    (1 + 1.2f * wild) * (1.6f * sinf(x * .037f - t * .052f) + .9f * sinf(x * .09f - t * .121f)),
                    1 - left };
}

/* One read of the book. wide and tall scale it, rate is its speed, drift its slide along the bar in pixels a tick
   (kept slow: a slide, not a wind), foot the height it stands at, melt how far up from there it comes out of nothing,
   light how bright its red heat is. */
typedef struct {
    float wide, tall, rate, drift, foot, melt, alpha, light;
    unsigned tint[2];       /* the orange fire's and the purple one's */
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

/* A dying flame cools from its tips down, to a dark red or violet, before the smoke has it (fight_hud_smoke.c) */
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

/* Two frames of the book over each other, each carried along at the gas's own speed, so that the tongues climb
   between frames instead of dissolving. The two weights add up to about one solid flame.
   On the way from one colour to the other the flames go through red heat, which both come to by the light on them: the
   orange ones redden, the purple ones come in over them, as red, and turn. Both have the same shapes, so nothing but the
   colour changes. In the main read that takes the middle half of the way. The painted others change over at once, half
   way, under and over it, so that a side's fire stays within 600 vertices. At rest it has up to 490, driven hard up to
   560. Ink is drawn once and not twice, which leaves room for all of Panel Break's reads to cross over: its flat reds
   lie too far apart to change in one step.
   Whole new drawings at the driven fire's speed would flicker, so ink has only half of what that gains: its clock is the
   mean of the fire's and the match's, which cannot jump as both only ever go on. */
static void read_book(const Fire* f, const Read* r, int main_read) {
    static const unsigned red[2][2] = { { 0xffff5a48, 0xffff6054 }, { 0xffff6a5c, 0xffff7058 } };   /* painted, inked */
    int inks = f->m->style == HUD_PANEL ? INKED : 0;
    double clock = inks ? (f->m->beat + (double)f->m->tick) / 2 / INK_TICKS : (double)f->m->beat / FRAME_TICKS;
    float at = turn(clock * r->rate, FRAMES), part = at - floorf(at), p = f->psycho;
    int frame = (int)at % FRAMES;
    for (int hue = 0; hue < 2; hue++) {
        float weight = (inks ? 1 : r->alpha) * (main_read || inks ? clamp(hue ? 4 * p - 1 : 3 - 4 * p) : hue == (p > .5f));
        unsigned tint = hud_blend(r->tint[hue], hud_blend(0, red[inks != 0][hue], r->light), ease(hue ? 2 - 2 * p : 2 * p));
        const RD_TEXTURE* map = &maps[inks + hue];
        if (weight <= 0) continue;
        if (inks) {                 /* drawn frames, held, as a cartoon's are */
            row(f, r, map, tint, frame, 0, weight);
        } else {
            row(f, r, map, tint, frame, part * FRAME_TICKS, weight * cosf(part * 1.5707963f));
            row(f, r, map, tint, (frame + 1) % FRAMES, (part - 1) * FRAME_TICKS, weight * sinf(part * 1.5707963f));
        }
    }
}

/* Light on the air round the bar, added: brightest at the cells' top, breathing */
static void glow(const Fire* f) {
    enum { STEPS = 4 };
    const float rows[4][2] = { { CEILING + HIGHER * f->rise, 0 }, { 13 + 7 * f->rise, .30f }, { 0, 1 }, { -18, 0 } };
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
    hud_strip(&maps[m->style == HUD_PANEL ? INKED : ORANGE], HUD_OVER, v, 4);
}

/* Sparks thrown up by the fire. Each slot throws one, waits its period out and throws another somewhere else. The last
   slots are the driven fire's. */
static void embers(const Fire* f, int front) {
    enum { SLOTS = 8, CALM = 5 };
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
        b.alpha = clamp(s.alpha * (i < CALM ? 1 : f->rise) * flicker * fminf(1, 9 * age) * fminf(1, 2.6f * (1 - age)));
        hud_fire_spark(f->m, x, up, size, hud_blend(hot, cool, age * 1.2f), b.alpha);
    }
}

/* A clear speck of both the look's textures, whether it burns or not. The GPU renderer uploads a texture, megabytes of
   it, in the first frame that draws from it. This does not save that work, it moves it: to the first frame with the
   meter in it, which has the atlas to upload anyway, from the ones in which the fire catches and first turns. */
static void hold(const HudMeter* m) {
    HudCells c = hud_cells[m->style];
    for (int hue = 0; hue < 2; hue++) {
        RD_VTX v[4];
        for (int k = 0; k < 4; k++)
            v[k] = (RD_VTX){ hud_mirror(m->side, c.x + (k & 1)), c.y + (k >> 1), .02f, 0, 0, 0xffffff, 0 };
        hud_strip(&maps[(m->style == HUD_PANEL ? INKED : 0) + hue], HUD_OVER, v, 4);
    }
}

/* Ink draws every tongue as wide as its line makes it, so Panel Break has the book narrower and a little taller, or its
   flames would be lumps */
static Read drawn(const HudMeter* m, Read r) {
    if (m->style == HUD_PANEL) r.wide *= .76f, r.tall *= 1.12f;
    return r;
}

void hud_fire_draw(const HudMeter* m, int front) {
    static const Read back[] = {
        { 1.23f, .94f, .83f, -.083f, 0, 0, .92f, .8f, { 0xffe08070, 0xffa070e0 } },
        { 1.08f, .82f, 1, .071f, 0, 0, 1, 1, { 0xffffffff, 0xffffffff } },
    };
    static const Read licks = { .86f, .50f, 1.13f, .097f, -4.5f, 5, .9f, 1, { 0xffffffff, 0xffffffff } };
    Fire f = { .m = m, .caught = clamp(m->caught), .burn = clamp(m->burn), .rise = ease(m->rise), .psycho = clamp(m->psycho) };
    /* The colour comes after the height. The gap between them goes on top, so that the flames shoot up while they are
       still orange, and drop while they are still purple */
    f.tall = f.rise + .5f * (f.rise - ease(f.psycho));
    if (!maps[0].serial || m->style <= HUD_CLASSIC || m->style >= HUD_STYLE_COUNT) return;
    if (!front) hold(m);
    if (f.burn <= 0 || f.caught <= 0) return;
    f.cell = hud_cells[m->style];
    f.length = 5 * f.cell.w + 4 * f.cell.gap;
    if (front) {
        Read r = drawn(m, licks);
        float left = clamp(4 * f.burn - 1.8f);     /* the first to go: the smoke needs their share of the vertices */
        if (left <= (m->style == HUD_PANEL ? .25f : 0)) return embers(&f, front);   /* lower ink would be a line */
        *(m->style == HUD_PANEL ? &r.tall : &r.alpha) *= left;
        read_book(&f, &r, 0);
    } else {
        if (m->style != HUD_PANEL) glow(&f);
        for (int i = 0; i < 2; i++) {
            Read r = drawn(m, back[i]);
            read_book(&f, &r, i);
        }
    }
    embers(&f, front);
}
