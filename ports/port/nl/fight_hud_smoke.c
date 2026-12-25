/* The smoke the full meter's fire goes out in. bake_smoke.cjs bakes a book of it, the 92 ticks from the first haze over
   the dying flames to the last shred; this file colours it once and plays it from each spend on: a row of plumes as long
   as the bar, and a lower, fainter one behind it. The book goes round, so each row begins at a place of its own in it,
   either way round, and no two spends look alike. Panel Break has the same smoke drawn, in the same sheet: flat tones and
   a loose brush, each drawing held and then changed whole, and stretched meanwhile so that its rise goes on.
   What rises, curls and wears through is in the book. Here is only what is the bar's: where it burned, the glow from
   below, and the last embers. As with the fire, everything drawn follows from the match's state. Positions are along the
   bar, in game pixels from the first cell's left wall, and heights are above the cells' top. */
#include <math.h>
#include <stdint.h>
#include "fight_hud_draw.h"

/* The book, as bake_smoke.cjs lays it out: how dense the smoke is, under that how lit, and under that the drawings */
enum { FRAME_W = 256, FRAME_H = 84, ACROSS = 4, FRAMES = 24, GUARD = 2, LIT_ROW = 504, INK_ROW = 1008, INK_ROWS = 510,
       MAP_H = 512 };
#define FRAME_TICKS 4.f
#define TILE 232.f          /* a frame's width in pixels, the whole bar's and a little more: it goes round, */
#define TALL 62.f           /* and its height */

enum { INK_W = 340, INK_ACROSS = 3, DRAWINGS = 18 };
#define INK_TICKS 5         /* a drawing is held that long, */
#define MELT 45.f           /* and from this age on it goes out under the next one */

#define GLOWS 46.f          /* ticks the dying fire lights it for */
#define PAST 7.f            /* past the bar's ends it thins out over */
#define THIN 22.f

static uint16_t painted[MAP_H][HUD_SMOKE_W], inked[MAP_H][HUD_SMOKE_W];
static RD_TEXTURE maps[2];  /* the painted smoke, Panel Break's */

static float clamp(float x) {
    return x > 0 ? x < 1 ? x : 1 : 0;       /* not a number is 0 */
}

static float ease(float x) {
    x = clamp(x);
    return x * x * (3 - 2 * x);
}

static float chance(unsigned a, unsigned b, unsigned c) {
    unsigned h = a * 0x27d4eb2du ^ b * 0x165667b1u ^ c * 0x9e3779b1u;
    h = (h ^ h >> 15) * 0x2c1b3c6du, h = (h ^ h >> 12) * 0x297a2d39u;
    return (h >> 8 ^ h >> 23) % 65536 / 65536.f;
}

/* How high above the cells' top a frame's lower edge is: it follows the smoke up as it leaves the bar */
static float foot(float frame) {
    return -3 + 13 * ease((frame - 7) / 12);
}

/* The painted smoke is grey here, dark in its folds and near white where the light falls on it; the vertices tint it */
void hud_smoke_load(const uint8_t* sheet) {
    static const uint8_t bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    if (maps[0].serial) return;
    for (int y = 0; y < LIT_ROW; y++) {
        for (int x = 0; x < HUD_SMOKE_W; x++) {
            int i = y * HUD_SMOKE_W + x, dither = 2 * bayer[y & 3][x & 3] + 1;
            unsigned solid = (sheet[i] * 15 * 32 + 31 * dither) / (31 * 32);
            unsigned grey = (sheet[LIT_ROW * HUD_SMOKE_W + i] * 14 * 32 + 15 * (32 + dither)) / (15 * 32);
            painted[y][x] = (solid > 15 ? 15 : solid) << 12 | (grey > 15 ? 15 : grey) * 0x111;
        }
    }
    /* the drawings come as they are, grey in the upper half of a byte and how solid in the lower */
    for (int y = 0; y < INK_ROWS; y++) {
        for (int x = 0; x < HUD_SMOKE_W; x++) {
            unsigned c = sheet[(INK_ROW + y) * HUD_SMOKE_W + x];
            inked[y][x] = (uint16_t)(c << 12 | (c >> 4) * 0x111);
        }
    }
    for (int i = 0; i < 2; i++)
        maps[i] = (RD_TEXTURE){ .width = HUD_SMOKE_W, .height = MAP_H, .format = RD_ARGB4444,
                                .texels = i ? inked : painted, .serial = 1 };
}

typedef struct {
    const HudMeter* m;
    HudCells cell;
    float length, age, caught, psycho;
    unsigned seed;
} Smoke;

/* How much of it there is at x: it came only from where the fire had caught (stand, fight_hud_fire.c) */
static float burnt(const Smoke* s, float x) {
    return ease((s->caught * (s->length + 60) - x) / 48);
}

/* It does not stand equally high all along the bar. About -1 to 1 */
static float uneven(const Smoke* s, float x, int which) {
    float a = 6.2831853f * chance(s->seed, which, 18), b = 6.2831853f * chance(s->seed, which, 19);
    return .6f * sinf(x * .045f + a) + .4f * sinf(x * .083f + b);
}

/* The light on it: grey, and at first the flames' own colour from below. low: 1 at the bar, 0 where the glow ends */
static unsigned light(const Smoke* s, float low) {
    static const unsigned grey[2][2] = { { 0xfffff4ea, 0xffeeeeff }, { 0xfffff2dc, 0xfff8ecf6 } };  /* After Hours: warmer */
    int jazz = s->m->style == HUD_JAZZ;
    float glow = ease(1.3f * (1 - s->age / GLOWS));
    return hud_blend(hud_blend(grey[jazz][0], grey[jazz][1], s->psycho), hud_heat(0xffff5c12, 0xffc046ff, s->psycho),
                     glow * low);
}

static RD_VTX spot(const Smoke* s, float x, float up, float u, float v, unsigned color, float alpha) {
    /* fresh off the flames it is sooty, and gets lighter as it spreads. Flat tones have no dark folds to stand out by */
    float soot = (s->m->style == HUD_PANEL ? .45f : .3f) * (1 - ease((s->age - 14) / 30));
    HudBrush b = { s->m->side, s->m->style, clamp(alpha), 1 - soot };
    return (RD_VTX){ hud_mirror(s->m->side, s->cell.x + x - s->cell.slant * up / s->cell.h), s->cell.y - up, .02f, u, v,
                     hud_shade(b, color), 0 };
}

/* How far the air of the place has carried it to one side: slower and slower, and less near the bar */
static float drift(const Smoke* s, float up) {
    float way = chance(s->seed, 1, 1) * 2 - 1;
    return (way < 0 ? way - .6f : way + .6f) * 11 * (1 - expf(-s->age / 45)) * clamp(up / 45);
}

/* A row of plumes along the whole bar: its scale, its share, how fast its book is played, how many pixels lie
   between its corners at least, and which row it is */
typedef struct { float wide, tall, alpha, haste, pitch; int no; } Row;

/* A book: its texture, a frame's width in texels and how many stand side by side */
typedef struct { const RD_TEXTURE* map; int w, across; } Book;

/* One frame of a book, low pixels above the cells' top, a little higher or lower than it was baked: grown is by how much
   of its height. Where in the frame the bar begins is each spend's own, so it may go over the frame's end once or twice: a
   strip for each part. The front row has a line of corners more, for the glow at its foot, while there is any. All else is
   straight from the foot to the top, so nothing moves when that line goes. */
static void page(const Smoke* s, const Row* r, const Book* b, int frame, float low, float grown, float alpha) {
    enum { COLUMNS = 8, LEVELS = 3 };
    int glows = r->no && s->age < GLOWS, high = glows ? 3 : 2;
    const float levels[LEVELS] = { 0, glows ? .3f : 1, 1 };
    float wide = TILE * r->wide, start = -PAST - THIN / 2, stop = s->length + PAST + THIN / 2;
    float left = start - wide * chance(s->seed, r->no, 5);
    float u0 = (frame % b->across * b->w + GUARD) / (float)HUD_SMOKE_W, us = (b->w - 2 * GUARD) / (float)HUD_SMOKE_W;
    float v0 = frame / b->across * FRAME_H / (float)MAP_H, vs = FRAME_H / (float)MAP_H;
    int flip = chance(s->seed, r->no, 4) < .5f;
    for (; left < stop; left += wide) {
        float from = fmaxf(left, start), to = fminf(left + wide, stop);
        int n = 2 + (int)fminf(COLUMNS - 2, (to - from) / r->pitch);
        RD_VTX v[LEVELS][COLUMNS];
        if (to <= from) continue;
        for (int i = 0; i < n; i++) {
            float x = from + (to - from) * i / (n - 1), u = (x - left) / wide, end = fminf(x, s->length - x) + PAST + THIN / 2;
            float much = alpha * ease(end / THIN) * burnt(s, x) * ease((s->age + 1) / 9);
            float grow = r->tall * (1 + .16f * uneven(s, x, 1)) * (1 + grown);
            u = u0 + us * (flip ? 1 - u : u);
            for (int k = 0; k < high; k++) {
                float up = low + levels[k] * TALL;
                up *= up > 0 ? grow : 1;
                v[k][i] = spot(s, x + drift(s, 45) * up / 60, up, u, v0 + vs * (1 - levels[k]), light(s, 1 - .8f * clamp(up / 17)), much);
            }
        }
        for (int k = 0; k + 1 < high; k++) {
            RD_VTX strip[2 * COLUMNS];
            for (int i = 0; i < n; i++) strip[2 * i] = v[k + 1][i], strip[2 * i + 1] = v[k][i];
            hud_strip(b->map, HUD_OVER, strip, 2 * n);
        }
    }
}

/* The share of its height the smoke gains in a tick */
static float grows(const Smoke* s) {
    return fminf(.055f, .036f * expf((24 - s->age) / 27));
}

/* A row between two frames of the book. The upper smoke climbs faster than the lower, so in between each of the two is
   stretched to where it would be by then: only laid over each other they would blur and clear again every four ticks.
   The weights are such that the two over each other are about as solid as one. */
static void play(const Smoke* s, const Row* r) {
    float at = s->age * r->haste / FRAME_TICKS, part = at - floorf(at);
    static const Book painting = { &maps[0], FRAME_W, ACROSS };
    int frame = (int)floorf(at);
    for (int i = 0; i < 2; i++) {
        float share = powf(i ? part : 1 - part, .86f);
        if (frame + i >= FRAMES || share <= 0) continue;
        page(s, r, &painting, frame + i, foot(frame + i), (part - i) * FRAME_TICKS * grows(s), share * r->alpha);
    }
}

static void rows(const Smoke* s) {
    static const Row both[] = { { .8f, .72f, .4f, 1.06f, 52, 0 }, { 1.08f, .95f, .8f, 1, 40, 1 } };
    for (int i = 0; i < 2; i++) play(s, &both[i]);
}

/* Panel Break's: one drawing at a time in each row. It is of a tick near the middle of its own time (drawnAt,
   bake_smoke.cjs). The faint row changes its drawing between two changes of the other, so that not all of it jumps at once.
   Late in its life so much wears through from one drawing to the next that a whole wisp would be gone in a tick: from then
   on the last one lies under the new one for three ticks more, fainter each time. */
static void drawn(const Smoke* s) {
    static const Book drawings = { &maps[1], INK_W, INK_ACROSS };
    static const Row both[] = { { .8f, .72f, .36f, 1, 52, 0 }, { 1.08f, .95f, 1, 1, 40, 1 } };
    float thins = (1 - .45f * ease((s->age - 50) / 40)) * (1 - ease((s->age - 70) / 19));     /* the last shreds do not just stop */
    for (int i = 0; i < 2; i++) {
        float age = s->age + (i ? 0 : 3), in = (fmodf(age, INK_TICKS) + 1) / 4;
        int n = (int)age / INK_TICKS, last = age >= MELT && in < 1;
        for (int k = n - last; k <= n && k < DRAWINGS; k++) {
            int of = (INK_TICKS * k + 3) / 2 * 2;
            float share = !last ? 1 : powf(k < n ? 1 - in : in, k < n ? .86f : .6f);
            page(s, &both[i], &drawings, k, foot(of / FRAME_TICKS), (age - of) * grows(s), share * both[i].alpha * thins);
        }
    }
}

/* The last sparks, carried up in the smoke and out before it is */
static void embers(const Smoke* s) {
    for (int i = 0; i < 7; i++) {
        float t = (s->age - 14 * chance(s->seed, i, 11)) / (26 + 26 * chance(s->seed, i, 12));
        float x = 8 + (s->length - 16) * chance(s->seed, i, 13);
        if (t <= 0 || t >= 1 || burnt(s, x) < .5f) continue;
        float up = 5 + (14 + 16 * chance(s->seed, i, 14)) * (1 - (1 - t) * (1 - t));
        x += (chance(s->seed, i, 15) - .5f) * 22 * t + 2 * sinf(t * 8 + i);
        unsigned hot = hud_heat(0xffffc050, 0xffff9cff, s->psycho), cold = hud_heat(0xffd02808, 0xff8018c0, s->psycho);
        hud_fire_spark(s->m, x, up, (2.1f + chance(s->seed, i, 16)) * (1 - .6f * t), hud_blend(hot, cold, t * 1.6f),
                       (.85f + .15f * sinf(s->age * .9f + i * 2)) * fminf(1, 8 * t) * fminf(1, 2 * (1 - t)));
    }
}

/* A clear speck of the texture, smoke or not, for the reason the fire has one (hold, fight_hud_fire.c) */
static void hold(const Smoke* s, const RD_TEXTURE* map) {
    RD_VTX v[4];
    for (int k = 0; k < 4; k++) v[k] = spot(s, k & 1, -(k >> 1), 0, 0, 0xffffffff, 0);
    hud_strip(map, HUD_OVER, v, 4);
}

void hud_smoke_draw(const HudMeter* m, const HudSmoke* h) {
    Smoke s = { .m = m };
    if (!maps[0].serial || m->style <= HUD_CLASSIC || m->style >= HUD_STYLE_COUNT) return;
    s.cell = hud_cells[m->style];
    s.length = 5 * s.cell.w + 4 * s.cell.gap;
    hold(&s, &maps[m->style == HUD_PANEL]);
    for (int i = 0; h && i < HUD_SMOKES; i++) {
        if (h->of[i].age < 0 || h->of[i].age >= HUD_SMOKE_LIFE) continue;
        s.age = h->of[i].age, s.caught = clamp(h->of[i].caught), s.psycho = clamp(h->of[i].psycho);
        s.seed = 2u * h->of[i].seed + m->side;      /* two sides that spend at once smoke apart */
        if (m->style == HUD_PANEL) drawn(&s);
        else rows(&s);
        embers(&s);
    }
}
