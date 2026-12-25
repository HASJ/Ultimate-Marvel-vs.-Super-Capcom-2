/* Psycho Power's aura, which the full meter's fire turns into: a lava lamp gone wild. Heavy masses swell out of the
   bar, neck, part and float; tendrils wind up between and out of them; balls, specks and lumps of every size rise,
   hop, go round each other, run together and split. Unlike the fire and the smoke it has no baked book and no loop:
   every piece follows a path of its own, dealt from its number and from which round of its own period it is in
   (round_of). So the picture follows from the meter and the match's clock like the rest, needs no memory, and never
   comes round. What is made is not a picture but how far each place is from the liquid's surface. Distances can be
   melted together, worn down and swollen, and grow out of the flames' own shapes (hud_fire_heat) on the way from
   orange. Only then is it coloured, by two things: the distance, which gives a contour, a glow outside it and a
   see-through body inside, and how much light falls there, which makes the contour wide and bright on a tip and soft
   in a hollow. That is a small picture for each side, 512 by 112, made anew with each frame that shows it and laid
   down in a few strips. What it costs. All of the above is done at the corners of cells of 2 by 2 pixels, and only
   near each piece. Only the colouring goes down to the texels, 16 to a cell, and it passes over each cell whose four
   corners are too far from the surface for any glow; the smallest balls are measured again there, since a cell is too
   coarse for them. Positions are along the bar, in game pixels from the first cell's left wall, and heights are above
   the cells' top. */
#include <math.h>
#include <stdint.h>
#include <string.h>
#ifdef __SSE2__
#include <emmintrin.h>
#endif
#include "fight_hud_draw.h"

#define PACE 3.6f           /* the aura's own clock against the fire's: how fast all of it moves, but for its end */

/* The picture: two texels a pixel, what stands behind the frame above what lies in front of it */
enum { BACK = 40, FRONT = 16, MAP_W = 512, MAP_H = 2 * (BACK + FRONT), CELL = 4, STEP = CELL / 2,
       GRID_W = MAP_W / CELL + 1, BACK_ROWS = BACK / STEP, FRONT_ROWS = FRONT / STEP };
#define LEFT 14.f           /* the picture begins this far left of the first cell */
#define FRONT_FOOT (-4.f)     /* and its front part this far above the cells' top */
#define GONE 13.5f          /* worn down by this many pixels nothing is left of it, its glow neither */

/* Distances count 256 to a pixel, from ZERO at the surface, and a palette has a colour for every FINE of them, a 16th
   of a pixel. From UNSEEN of those on nothing shows, no glow either. Light counts 0 to 15 times FINE: none at 0, at
   SEEN it is all there but dull, and from there on it only gets brighter. */
enum { FINE = 16, ZERO = 128 * FINE, MOST = 255 * FINE, SEEN = 4, SHADES = 256, LIGHTS = 16, UNSEEN = 212 };
#define PIXEL (16.f * FINE)

typedef int16_t Grid[GRID_W];
static uint16_t texels[2][MAP_H][MAP_W];
static RD_TEXTURE maps[2];

static float clamp(float x) {
    return x > 0 ? x < 1 ? x : 1 : 0;
}

static float ease(float x) {
    x = clamp(x);
    return x * x * (3 - 2 * x);
}

/* Some hundreds of these are needed for each frame, and a thousandth more or less cannot be seen: two parabolas */
static inline float sine(float x) {
    x *= .15915494f, x -= floorf(x + .5f), x *= 8 - 16 * fabsf(x);
    return x * (.776f + .224f * fabsf(x));
}

static inline float cosine(float x) {
    return sine(x + 1.5707963f);
}

static float turn(double x, double n) {     /* x round a circle n long */
    double r = fmod(x, n);
    return (float)(r < 0 ? r + n : r);
}

static int within(int x, int low, int high) {
    return x < low ? low : x > high ? high : x;
}

/* ---- its colours ---- */

typedef struct { float far; unsigned argb; } Stop;
enum { STOPS = 11 };
/* by light and distance; each channel is 0 to 240, so that a dither of 0 to 15 can be added to it */
typedef uint32_t Palette[LIGHTS][SHADES];
enum { FLAME, HALFWAY, LIQUID, BEHIND, PAINTS };

/* the dull and the bright end of each */
static const Stop painted[PAINTS - 1][2][STOPS] = {
    /* halfway: hot red with a core that still glows, brightest at the edge */
    { { { -8, 0xe8ff7030 }, { -5.8f, 0xe0f84c30 }, { -4, 0xdce83048 }, { -2.5f, 0xe0e83460 }, { -1.4f, 0xe8f05070 },
        { -.7f, 0xf0ff8080 }, { -.1f, 0xecff8c80 }, { .5f, 0xc8f85850 }, { 1.3f, 0x80e02830 }, { 2.8f, 0x38b01030 },
        { 5.2f, 0x00800828 } },
      { { -8, 0xecff9840 }, { -5.8f, 0xe8ff6c40 }, { -4, 0xe4ff4860 }, { -2.5f, 0xf0ff5c78 }, { -1.4f, 0xffff9c94 },
        { -.7f, 0xffffd8c8 }, { -.1f, 0xffffe8d8 }, { .5f, 0xf0ff9070 }, { 1.3f, 0xa8f83838 }, { 2.8f, 0x50c01830 },
        { 5.2f, 0x00800828 } } },
    /* the liquid */
    { { { -8, 0xc4340898 }, { -5.8f, 0xc4380aa2 }, { -4, 0xc4420eb0 }, { -2.5f, 0xc85818c0 }, { -1.4f, 0xd88c2ad4 },
        { -.7f, 0xe0c04ce8 }, { -.1f, 0xdcb850ee }, { .5f, 0xb48c34e4 }, { 1.3f, 0x746018d0 }, { 2.8f, 0x303c08b8 },
        { 5.2f, 0x003008a8 } },
      { { -8, 0xc84610b8 }, { -5.8f, 0xc84c14c2 }, { -4, 0xcc641cd0 }, { -2.5f, 0xdcac3cea }, { -1.4f, 0xfcf484fa },
        { -.7f, 0xffffecff }, { -.1f, 0xfffffaff }, { .5f, 0xf4ffa4f8 }, { 1.3f, 0xb8c838fa }, { 2.8f, 0x506814e4 },
        { 5.2f, 0x004008c8 } } },
    /* what lies behind: a soft, see-through body with hardly a rim, which shows on yellow as well as on black */
    { { { -8, 0x74440aac }, { -5.8f, 0x74460cb2 }, { -4, 0x744a0eb8 }, { -2.5f, 0x745212c0 }, { -1.4f, 0x7c6018c8 },
        { -.7f, 0x846c1ed0 }, { -.1f, 0x7c681ed0 }, { .5f, 0x585818c8 }, { 1.3f, 0x344810bc }, { 2.8f, 0x143c08b0 },
        { 5.2f, 0x003404a0 } },
      { { -8, 0x80540eb8 }, { -5.8f, 0x805810c0 }, { -4, 0x805e14c8 }, { -2.5f, 0x846c1cd4 }, { -1.4f, 0x988828e0 },
        { -.7f, 0xac9c38ea }, { -.1f, 0xa09838ec }, { .5f, 0x747c28e0 }, { 1.3f, 0x445c18d0 }, { 2.8f, 0x1c4410bc },
        { 5.2f, 0x003c08a8 } } },
};
static Palette tables[PAINTS];

static uint32_t mixed(uint32_t a, uint32_t b, int t) {      /* t of 256 of b */
    uint32_t odd = ((a >> 8 & 0xff00ff) * (256 - t) + (b >> 8 & 0xff00ff) * t) & 0xff00ff00;
    return odd | (((a & 0xff00ff) * (256 - t) + (b & 0xff00ff) * t) >> 8 & 0xff00ff);
}

static uint32_t shade(const Stop* s, float far) {
    if (far <= s[0].far) return s[0].argb;
    if (far >= s[STOPS - 1].far) return s[STOPS - 1].argb;
    while (far > s[1].far) s++;
    return mixed(s[0].argb, s[1].argb, (int)(256 * (far - s[0].far) / (s[1].far - s[0].far)));
}

/* The flames' own colours, for a distance made from their heat (from_flames) */
#define DEPTH 7.5f          /* how many pixels deep a flame of heat 1 would be, */
#define OUT 5.2f            /* and how far from its surface no heat at all is */
#define EDGE .2f            /* the heat at a flame's surface, for the paint and for the ink */
#define INK_EDGE .3f
static uint32_t flame_at(float far) {
    return hud_fire_colour(clamp(far < 0 ? EDGE - far / DEPTH : EDGE * (1 - far / OUT)));
}

static void colours(void) {
    for (int i = 0; i < PAINTS * LIGHTS * SHADES; i++) {
        int paint = i / (LIGHTS * SHADES), l = i / SHADES % LIGHTS;
        float far = (i % SHADES - 128) / 16.f, light = clamp((l - SEEN) / (float)(LIGHTS - 1 - SEEN));
        uint32_t c;
        if (paint == FLAME) c = flame_at(far);
        else {
            const Stop (*ends)[STOPS] = painted[paint - 1];
            far /= far < 0 ? .55f + .4f * light : .66f + .45f * light;
            c = mixed(shade(ends[0], far), shade(ends[1], far), (int)(256 * light));
        }
        c = mixed(c & 0xffffff, c, 256 * within(l, 0, SEEN) / SEEN);
        tables[paint][l][i % SHADES] = mixed(0, c, 241);
    }
}

/* The way over goes through red heat, as the fire's colours do (hud_heat): from the flames' colours to halfway's and on
   from there to the liquid's */
typedef const uint32_t (*Shades)[SHADES];
static Shades palette(float psycho, int back, Palette own) {
    int late = psycho >= .5f, t = (int)(256 * ease(2 * psycho - late));
    const uint32_t *a = tables[late ? HALFWAY : FLAME][0], *b = tables[late ? LIQUID + back : HALFWAY][0];
    if (psycho >= 1) return (Shades)tables[LIQUID + back];
    for (int i = 0; i < LIGHTS * SHADES; i++) (&own[0][0])[i] = mixed(a[i], b[i], t);
    return (Shades)own;
}

static uint8_t wave[256];               /* 128 + 127 sin */

void hud_aura_load(void) {
    if (maps[0].width) return;
    for (int i = 0; i < 256; i++) wave[i] = (uint8_t)(128.5f + 127 * sinf(i * 6.2831853f / 256));
    colours();
    for (int i = 0; i < 2; i++)
        maps[i] = (RD_TEXTURE){ .width = MAP_W, .height = MAP_H, .format = RD_ARGB4444, .texels = texels[i],
                                .serial = 1 };
}

/* ---- the liquid ---- */

typedef struct {
    const HudMeter* m;
    HudCells cell;
    int ink;                        /* Panel Break's: drawn, not painted */
    float length, beat, turned;     /* beat: the aura's clock; turned: 0 flames, 1 the aura */
    /* by column: how high it stands, by how much it is worn down, how far the light goes, how far up it has come while
       it catches, and how far it has sunk once meter is spent */
    float high[GRID_W], worn[GRID_W], dim[GRID_W], reach[GRID_W], sunk[GRID_W];
} Aura;

static float column(int i) {
    return i * (float)STEP - LEFT;
}

static void columns(Aura* a) {
    const HudMeter* m = a->m;
    float t = a->beat, caught = clamp(m->caught), burn = clamp(m->burn), rise = ease(m->rise);
    for (int i = 0; i < GRID_W; i++) {
        float x = column(i), lit = caught < 1 ? ease((caught * (a->length + 60) - x) / 48) : 1;
        float flare = caught < 1 ? 4 * lit * (1 - lit) * burn : 0, dead = 0;
        if (a->ink) flare *= .4f;
        /* it does not go out evenly, as the fire does not (stand, fight_hud_fire.c) */
        float holds = burn < 1 ? .5f + .3f * sine(x * .071f + t * .011f) + .2f * sine(x * .167f - t * .017f + 2) : 0;
        if (burn < 1) dead = 1 - clamp(burn * 1.9f - .6f * holds);
        a->high[i] = (.78f + .22f * rise) * (.3f + .7f * lit) + .1f * flare;
        a->worn[i] = GONE * (1 - lit) - 1.4f * flare + GONE * dead * dead * dead + .12f
            + .3f * sine(x * .053f - t * .019f + 1);
        a->dim[i] = 4 * dead * dead + 4 * (1 - lit);
        a->sunk[i] = 13 * ease((1 - burn) * (1.5f - .5f * holds));
        /* no drop is in the air before the liquid under it has come up */
        a->reach[i] = caught < 1 ? 6 + 60 * ease((caught * (a->length + 140) - x - 10) / 130) : 99;
    }
}

static float along(const float* by, float x) {      /* a column's value, between two of them */
    float at = (x + LEFT) / STEP;
    int i = within((int)at, 0, GRID_W - 2);
    return by[i] + (by[i + 1] - by[i]) * clamp(at - i);
}

/* A row of liquid: the one in front or the one behind. All of it is made of knots, circles on a string, and what lies
   between two of them: a ball is one knot, a mass two or three, a tendril a dozen. A radius may go below 0: then
   nothing is left but some glow, and at -GONE / 2 not that either. So nothing ever appears or ends at once. */
typedef struct { float x, y, r; } Knot;
typedef struct { float x, up, r, held; } Ball;      /* held: 1 inside of a body, whose light it then has */
enum { ROW = (GRID_W + 3) & ~3, BALLS = 48 };
typedef struct {
    const Aura* a;
    float time, tall;               /* its own clock; how tall it is of the one in front */
    float lower;                    /* how far under HIGHEST the piece at hand has to stay: with one ceiling for all of
                                       them, neighbours would make a flat top together */
    unsigned who;                   /* side and row, for the chances */
    /* from how far off a body flows into what is there: MELTS, or more for one's own lumps */
    float melts;
    int gap;                        /* a string's knot after which it has parted, or -1 */
    int balls;                      /* the smallest pieces, which colour() draws finer than the grid's cells */
    Ball ball[BALLS];
    float far[BACK_ROWS + 1][ROW];  /* in pixels */
} Pool;

#define NEAR 6.3f           /* pixels round a knot that it matters to */
#define MELTS 3.3f          /* so near to each other two surfaces begin to flow together */
#define HIGHEST 29.2f       /* above the cells: nothing goes higher */

/* The chances. Each draw moves dice on, so an expression has no more than one of them: C leaves it open which half of a
   sum is worked out first. What one place of a plan does in one round of its own is dealt anew from its number and
   the round's, so it takes no memory, is the same whenever that moment is drawn, and never comes round. */
static unsigned dice;

static float chance(void) {
    unsigned t = dice += 0x6d2b79f5u;
    t = (t ^ t >> 15) * (1 | t);
    t ^= t + (t ^ t >> 7) * (61 | t);
    return ((t ^ t >> 14) >> 8) * (1 / 16777216.f);
}

static float between(float a, float b) {
    return a + (b - a) * chance();
}

static float either_way(float a, float b) {         /* between a and b, to one side or to the other */
    float far = between(a, b);
    return chance() < .5f ? -far : far;
}

/* A place's round: it begins by the place's own period, and gives the age in it. from: when this round began */
static float round_of(const Pool* p, int place, float period, float* from) {
    unsigned own = (p->who * 97 + place) * 0x9e3779b1u;
    dice = own;
    double at = p->time / (double)period + chance() + 3;
    int turn = (int)at;
    float age = (float)(at - turn) * period;
    dice = (own ^ (unsigned)turn * 0x85ebca6bu) * 0xc2b2ae35u;
    dice ^= dice >> 13;
    *from = p->time - age;
    return age;
}

/* Where it is crowded for now: two places, which others follow every 500 beats or so */
static float crowd(const Pool* p, float when) {
    unsigned was = dice, second = chance() < .4f;
    dice = (p->who * 31 + second * 7 + (unsigned)(int)floorf((when + 4000 + second * 230) / (460 + 90 * second)))
        * 0x9e3779b1u;
    float x = between(.06f, .94f);
    dice = was, chance();
    return x * p->a->length;
}

/* Past the bar's ends it goes ever more slowly, and so it does near the top */
static float inside(float x, float length) {
    float u = fmaxf(12 - x, x - length + 12), v = 13 * (1 - expf(-u / 13));
    return u <= 0 ? x : x < 12 ? 12 - v : length - 12 + v;
}

static float below(float y, float r, float lower) {
    float room = 7, from = HIGHEST - lower - room - fmaxf(r, 0);
    return y < from ? y : from + room * (1 - expf((from - y) / room));
}

/* How a piece in the air ends, t from 0 to 1: it shrinks as it is, ever more slowly, and only when nothing of it is
   left does its glow go too. */
static float spent(float r, float t) {
    float left = 1 - clamp(t / .74f);
    return r * left * (.35f + .65f * left) - 7 * ease((t - .66f) / .34f);
}

/* A whole body is lowered at once, so that nothing is pressed flat against the top: what stands in the pool is drawn
   in, and what is all in one piece keeps its shape */
static void put(const Pool* p, Knot* k, int n, int whole) {
    float most = 1, thick = 0;
    for (int i = 0; i < n; i++)
        if (k[i].y + fmaxf(k[i].r, 0) > most + thick) most = fmaxf(k[i].y, 1), thick = fmaxf(k[i].r, 0);
    float less = p->tall * below(most, thick, p->lower) / most, down = whole ? most * (1 - less) : 0;
    if (whole) less = 1;
    for (; n--; k++) {
        k->x = inside(k->x, p->a->length);
        float up = (k->y > 0 ? k->y * less : k->y) - down, sinks = 1 - .9f * ease((up - 14) / 20);
        k->y = up * (up > 0 ? along(p->a->high, k->x) : 1) - sinks * along(p->a->sunk, k->x);
    }
}

typedef float Floats __attribute__((vector_size(16)));

static inline Floats root(Floats x) {
#ifdef __SSE2__
    return (Floats)_mm_sqrt_ps((__m128)x);
#else
    return (Floats){ sqrtf(x[0]), sqrtf(x[1]), sqrtf(x[2]), sqrtf(x[3]) };
#endif
}

static inline Floats least_of(Floats a, Floats b) {
    typedef int32_t Ints __attribute__((vector_size(16)));
    Ints less = a < b;
    return (Floats)(((Ints)a & less) | ((Ints)b & ~less));
}

/* d melts into what was there, four places at a time */
static inline void melt(float* there, const float* d, float melts) {
    Floats a, b, none = { 0 };
    memcpy(&a, there, sizeof a), memcpy(&b, d, sizeof b);
    Floats both = least_of(a, b), h = -least_of(a + b - 2 * both - melts, none);
    both -= h * h * (.25f / melts);
    memcpy(there, &both, sizeof both);
}

/* One body, a string of knots that are in their place (put), flows into what is there */
static void flow(Pool* p, const Knot* k, int n) {
    static float one[BACK_ROWS + 1][ROW] __attribute__((aligned(16)));
    float left = 1e9f, right = -1e9f, low = 1e9f, top = -1e9f, thick = -99;
    for (int i = 0; i < n; i++) {
        float room = fmaxf(k[i].r, 0) + NEAR;
        left = fminf(left, k[i].x - room), right = fmaxf(right, k[i].x + room), low = fminf(low, k[i].y - room);
        top = fmaxf(top, k[i].y + room);
        thick = fmaxf(thick, k[i].r);
    }
    int i0 = within((int)((left + LEFT) / STEP), 0, GRID_W - 1) & ~3;
    int i1 = within((int)((right + LEFT) / STEP) + 1, 0, GRID_W - 1);
    int j0 = within((int)(low / STEP), 0, BACK_ROWS), j1 = within((int)(top / STEP) + 1, -1, BACK_ROWS);
    if (thick < -GONE / 2 || top < 0) return;
    Floats nothing = { 40, 40, 40, 40 };
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i += 4) memcpy(&one[j][i], &nothing, sizeof nothing);
    for (int s = 0; s < (n > 1 ? n - 1 : 1); s++) {
        Knot u = k[s], v = k[n > 1 ? s + 1 : s];
        float dx = v.x - u.x, dy = v.y - u.y, long_ = dx * dx + dy * dy, room = fmaxf(fmaxf(u.r, v.r), 0) + NEAR;
        float by = long_ > 1e-4f ? 1 / long_ : 0;
        if ((u.r < -GONE / 2 && v.r < -GONE / 2) || s == p->gap) continue;
        int a0 = within((int)((fminf(u.x, v.x) - room + LEFT) / STEP), 0, GRID_W - 1) & ~3;
        int a1 = within((int)((fmaxf(u.x, v.x) + room + LEFT) / STEP) + 1, 0, GRID_W - 1);
        int b0 = within((int)((fminf(u.y, v.y) - room) / STEP), 0, BACK_ROWS);
        int b1 = within((int)((fmaxf(u.y, v.y) + room) / STEP) + 1, -1, BACK_ROWS);
        for (int j = b0; j <= b1; j++) {
            float y = j * (float)STEP - u.y;
            for (int i = a0; i <= a1; i += 4) {
                Floats x = { 0, STEP, 2 * STEP, 3 * STEP }, was;
                x += column(i) - u.x;
                Floats t = (x * dx + y * dy) * by, none = { 0 }, all = { 1, 1, 1, 1 };
                t = least_of(-least_of(-t, none), all);
                Floats ex = x - t * dx, ey = y - t * dy, d = root(ex * ex + ey * ey) - u.r - t * (v.r - u.r);
                memcpy(&was, &one[j][i], sizeof was);
                was = least_of(was, d);
                memcpy(&one[j][i], &was, sizeof was);
            }
        }
    }
    for (int j = j0; j <= j1; j++)
        for (int i = i0; i <= i1; i += 4) melt(&p->far[j][i], &one[j][i], p->melts);
}

static void string(Pool* p, Knot* k, int n) {
    put(p, k, n, 0);
    flow(p, k, n);
}

/* A small ball. The cells are too coarse for it, so it is also kept for colour(). free: 0 while it hangs on something
   */
static void ball(Pool* p, float x, float y, float r, float free) {
    Knot k = { x, y, r };
    if (r < 4 && r > -GONE / 2 && p->balls < BALLS) {
        Knot at = k;
        put(p, &at, 1, 0);
        if (at.y > -8) p->ball[p->balls++] = (Ball){ at.x, at.y, at.r - 3 * (1 - free), 0 };
        /* the smallest leave hardly a mark in the cells, which would be a scrap */
        k.r -= 1.6f * (1 - clamp(r / 2.5f));
    }
    string(p, &k, 1);
}

/* A winding string: from its root on it turns to and fro, with bends that travel up along it, and may curl up at the
   tip. Its direction is what bends, so it is equally thick round a bend and can overhang. All but the last two of its n
   knots lie below cut, which is where it may neck and part. */
typedef struct { float lean, bend, wave, at, pace, curl, half, slim, lump; } Wind;
static Knot wind(const Wind* w, float x, float y, float age, float length, float cut, float half, Knot* k, int n) {
    for (int i = 0; i < n; i++) {
        float s = i < n - 2 ? cut * i / (n - 3) : cut + (length - cut) * (i - n + 3) / 2, tip = length - s;
        float step = i < n - 3 ? cut / (n - 3) : (length - cut) / 2;
        k[i] = (Knot){ x, y, half * (1 - w->slim * s / length + w->lump * sine(s * .31f - age * .03f + w->at)) };
        float turn = w->lean + ease((s + 3) / 14) * w->bend * sine(6.2832f * (s / w->wave - age / w->pace) + w->at)
            + w->curl * ease((13 - tip) / 13);
        x += sine(turn) * step, y += cosine(turn) * step;
    }
    return k[n - 1];
}

static Wind some_wind(float half, float bend) {
    Wind w = { .half = half };
    w.lean = between(-.5f, .5f), w.bend = between(.8f, 1.35f) * bend, w.wave = between(18, 31);
    w.at = between(0, 6.28f);
    w.pace = between(260, 460), w.curl = either_way(.2f, 1.7f), w.slim = between(-.4f, .15f);
    w.lump = between(.05f, .18f);
    return w;
}

/* A heavy mass. It swells out of the bar on a neck like an hourglass, or on one that winds; most narrow until they
   part, and then what is above draws up into a drop that turns, wobbles and floats, and thins away or sinks back. On
   it sit lumps that wander round it, and some let a small ball go round them, or reach out with an arm. */
static void mass(Pool* p, int place, float period, float home, float big) {
    float from, age = round_of(p, place, period, &from), life = period * between(.88f, 1), s = age / life;
    float kind = chance();
    int heap = kind < .22f, small = kind > .72f;
    float size = big * (heap ? between(6.6f, 10) : small ? between(3.5f, 5.2f) : between(5.4f, 8.2f));
    float top = heap ? between(12, 21) : small ? between(14, 27) : between(17, 26);
    float at = home + between(-.09f, .09f) * p->a->length, x = crowd(p, from);
    x = at + (x - at) * between(0, .38f);
    float parts = heap ? 9 : between(.3f, .5f), sinks = heap || chance() < .5f, lean = either_way(5, 20);
    float sway = between(1.4f, 3.6f), wave = between(150, 260);
    float phase = between(0, 6.28f), swirl = between(-.022f, .022f), neck = between(.5f, .95f);
    float winds = chance() < .5f ? between(2, 5) : 0;
    p->lower = between(0, 10);
    if (s >= 1) return;

    float low = -size - 7, rises = heap ? .55f : between(.5f, .7f), up = ease(s / rises);
    float y = low + (top - size - low) * up, since = age - parts * life;
    if (sinks) y -= (top - size - low) * ease((s - .58f) / .42f);
    float t = sinks ? 0 : clamp((s - .52f) / .48f), r = spent(size * ease(s / .3f + .15f), t);
    x += lean * (s - .5f);
    #define SWAY(up) (sway * ease((up) / 14) * sine(6.2832f * age / wave + phase + (up) * .05f))
    float cx = x + SWAY(y), cy = y;

    /* itself: an egg that turns over, drawn out for a moment when it lets go */
    float ring = since > 0 ? .3f * ease(since / 12) * expf(-since / 50) * cosine(since * .15f) : 0;
    float out = fmaxf(r, 0) * (between(.12f, .4f) + ring), way = phase + age * swirl;
    float egg = between(.52f, .8f);     /* two of a size side by side would make a box */
    Knot body[5] = { { cx + out * sine(way), cy + out * cosine(way), r > 0 ? r * .93f : r },
                     { cx - out * sine(way), cy - out * cosine(way), r > 0 ? r * egg : r } };
    int n = 2 + (int)between(1, 3.99f);
    for (int i = 0; i + 2 < n; i++) {
        float turn = between(0, 6.28f), spin = either_way(.005f, .016f), own = between(.45f, .68f) + .06f;
        float far = between(.22f, .5f) + .08f * sine(age * .035f + i * 2 + phase);
        turn += age * spin;
        body[2 + i] = (Knot){ cx + r * far * sine(turn), cy + r * far * cosine(turn), r > 0 ? r * own : r };
    }
    put(p, body, n, 1);     /* the lumps with it, or they would be pressed flat against the top each for itself */
    flow(p, body, 2);
    p->melts = 2 * MELTS;   /* and they flow into it from farther off than a stranger, or it would have corners */
    for (int i = 2; i < n && r > -GONE / 2; i++) flow(p, &body[i], 1);
    p->melts = MELTS;
    /* a ball that leaves it, goes round and comes back */
    if (chance() < .6f) {
        float trip = age / between(190, 340);
        trip += chance();
        float away = sine(3.1416f * (trip - floorf(trip))), turn = between(0, 6.28f);
        turn += age * either_way(.005f, .013f);
        float own = between(1.3f, 2.7f), back = sinks ? ease((s - .55f) / .3f) : 0;
        float far = fmaxf(r, 0) * .5f + away * away * between(8, 15) * ease((s - .12f) / .25f) * (1 - back);
        ball(p, cx + far * sine(turn), cy + far * cosine(turn), spent(own, t * 1.08f), 1);
    }
    /* an arm */
    if (chance() < .55f) {
        Wind w = some_wind(between(2, 2.9f), 1.1f);
        float shown = ease((s - .2f) / .3f) * (1 - ease((s - .5f) / .32f));
        Knot arm[8];
        w.lean = either_way(.5f, 2.2f), w.slim = between(-.6f, -.2f);
        /* while it is not shown all of it is inside of the body, tip and all */
        float thick = r > 0 ? fminf(w.half, r * .66f / (1 - w.slim)) : r;
        float length = fmaxf(r, 1) * .2f + between(8, 16) * shown;
        wind(&w, cx, cy, age, length, length * 5 / 7, thick, arm, 8);
        /* it goes up over the body or hangs from its side, or the two would make one flat top */
        for (int i = 0; i < 8 && r > 0; i++) {
            float off = fabsf(arm[i].x - cx), most = cy + r - arm[i].r - .5f * off + 2.5f * fmaxf(r - off, 0);
            arm[i].y = fminf(arm[i].y - .03f * off * off, most);
        }
        string(p, arm, 8);
    }
    /* What it stands on. The waist goes on narrowing past nothing, which draws the two halves apart. */
    if (heap || since < 78) {
        Knot k[8];
        float part = low + (top - size - low) * ease(parts / rises);
        float waist = heap ? size * neck * (1 - 1.6f * ease((s - .45f) / .5f))
            : size * neck * (1 - ease((s / parts - .1f) / .9f)) - .08f * fmaxf(since, 0);
        float middle = heap || since < 0 ? 2 + y * .52f : 2 + part * .52f + since * .02f;
        float foot = size * 1.05f * ease(s / .2f), sink = heap ? (s - .66f) / .34f : (since - 4) / 74;
        float over = fmaxf(2, (heap || since < 0 ? y : part) - middle);
        float gone = heap ? 0 : ease((since - 2) / 60), end = fmaxf(y, -3);
        for (int i = 0; i < 8; i++) {
            float h = -4 + (end + 4) * i / 7, u = h > middle ? (h - middle) / over : (middle - h) / (middle + 4);
            float wide = h > middle ? r * .9f * (1 - gone) : foot;
            float thick = fminf(wide, waist + fmaxf(0, wide - fmaxf(waist, 0)) * u * u * (h > middle ? u : 1))
                - (h > middle ? 7 * gone * gone : 0);
            float wave_ = winds * sine(h * .3f - age * .025f + phase) * ease(h / 9) * ease((end - h) / 7);
            /* and what is left below sinks as it is */
            k[i] = (Knot){ x + SWAY(h) + wave_, h - (h > middle && !heap ? 0 : (foot + 5) * ease(sink)), thick };
        }
        string(p, k, 8);
    }
}

/* A tendril out of the pool. It winds up, thick or thin, curls, may swell at its tip, neck and let a ball go, and draws
   back. */
static void tendril(Pool* p, int place, float period, float home) {
    float from, age = round_of(p, place, period, &from), life = period * between(.85f, 1), s = age / life;
    int broad = chance() < .3f, lets = chance() < .6f;
    Wind w = some_wind(broad ? between(2.8f, 3.9f) : between(1.8f, 2.6f), broad ? .8f : 1);
    float at = home + between(-.1f, .1f) * p->a->length, x = crowd(p, from);
    x = at + (x - at) * between(0, .7f);
    float length = between(26, broad ? 42 : 60), go = life * between(.42f, .6f), size = between(1.9f, 4);
    float up = between(3, 13), side = between(-13, 13), wobble = between(1, 3);
    p->lower = between(0, 5);
    if (s >= 1) return;
    if (lets && size < w.half + .3f) size = w.half + .3f;       /* or the string would stand out round its ball */
    float in = ease(s * 7) * ease((1 - s) * 7), since = age - go;
    /* it leaves by its length, as thick as it was: down the way it came */
    #define LONG_AT(t) (length * ease((t) / life / .44f) * (1 - ease(((t) / life - .47f) / .53f)) + 1)
    #define ROOT (-w.half - 7 + 5 * in)
    #define BALLS_OWN (size * .9f + 1)      /* from the neck to the middle of the ball */
    float long_ = LONG_AT(age), cut = lets ? fmaxf(long_ - BALLS_OWN - 7 * ease(since / 36), 1) : long_ * 11 / 13;
    float tight = !lets ? 0 : since < 0 ? ease((since + 45) / 45) : expf(-since / 14);
    Knot k[14], tip = wind(&w, x, ROOT, age, fmaxf(long_, cut), cut, w.half, k, 14);
    /* the neck, and then a round end */
    k[10].r *= 1 - .3f * tight, k[12].r *= 1 - .4f * tight;
    k[11].r = k[11].r * (1 + (since > 0 ? .2f * lets * (1 - tight) : 0)) - (w.half + .4f) * tight;
    string(p, k, lets && since > 0 ? 12 : 14);
    if (!lets || since < -90) return;
    if (since > 0) {
        Knot was[14], left = wind(&w, x, -w.half - 2, go, LONG_AT(go), LONG_AT(go) - BALLS_OWN, w.half, was, 14);
        float t = clamp(since / (life - go));
        tip.x = left.x + side * ease(t) + wobble * sine(since * .045f), tip.y = left.y + up * (1 - expf(-since / 40));
        size = spent(size, (t - .15f) / .85f);
    } else size -= (size + 7) * (1 - ease((since + 90) / 70));
    ball(p, tip.x, tip.y, size, ease(since / 24));
}

/* A bow from one place of the pool to another, which thins somewhere and parts there */
static void bow(Pool* p, int place, float period) {
    float from, age = round_of(p, place, period, &from), life = period * between(.75f, .95f), s = age / life;
    float half = between(1.8f, 3);
    float wide = between(9, 21), x = between(20, p->a->length - 20), high = between(13, 25), lean = between(-12, 12);
    float at = between(.25f, .75f), phase = between(0, 6.28f);
    Knot k[16];
    p->lower = between(0, 4);
    if (s >= 1) return;
    float up = (high + 9 + half) * ease(s / .4f) * (1 - .8f * ease((s - .62f) / .38f)) - 9 - half;
    float parts = between(.52f, .62f), since = age - parts * life;
    float back = clamp((s - parts) / (.98f - parts)), left = clamp(1 - back * (1.4f - .4f * back));
    /* the ends grow round no sooner than they are apart */
    float tight = since < 0 ? ease((since + 34) / 34) : expf(-20 * back);
    /* two halves, from the feet to where they part, which then draw back with round ends */
    for (int i = 0; i < 16; i++) {
        float u = i < 8 ? at * left * i / 7 : 1 - (1 - at) * left * (15 - i) / 7, h = sine(3.1416f * u);
        k[i].x = x - wide * cosine(3.1416f * u) + (lean + 4 * sine(age * .03f + phase)) * h * h
            + 2.6f * sine(u * 9 - age * .028f + phase) * h;
        k[i].y = -9 - half + (up + 9 + half) * h + 2 * sine(u * 7 + age * .025f + phase) * h;
        k[i].r = half * (1.15f + .3f * sine(u * 11 + age * .03f + phase));
        if (i == 7 || i == 8) k[i].r = k[i].r * (1 + (since > 0 ? .25f * (1 - tight) : 0)) - (half * 1.3f) * tight;
        if (i == 6 || i == 9) k[i].r *= 1 - .15f * tight;
    }
    p->gap = since > 0 ? 7 : -1;
    string(p, k, 16);
    p->gap = -1;
}

/* How much room there is at x for now, 0 to 1. It goes by what has been poured so far and lets go little by little,
   so what follows it neither comes nor goes at once. */
static float room_at(const Pool* p, float x) {
    float at = clamp((x + LEFT) / (STEP * (GRID_W - 2))) * (GRID_W - 2), u;
    int i = within((int)at, 0, GRID_W - 2);
    u = at - i;
    const float *low = p->far[4], *up = p->far[9];
    return ease((fminf(low[i] * (1 - u) + low[i + 1] * u, up[i] * (1 - u) + up[i + 1] * u) - .5f) / 5);
}

/* The small things, from specks to lumps, each for itself: some rise and thin away, some hop out of the pool and fall
   back into it, some roll along under its surface. home: where it stays about, and only while there is room; or -1, and
   then it goes with the others or anywhere. */
static void small_thing(Pool* p, int place, float period, float home) {
    float from, age = round_of(p, place, period, &from), life = period * between(.7f, 1), s = age / life;
    float kind = chance(), big = chance(), room = 0;
    float x, off;
    if (chance() < .6f) x = crowd(p, from), off = between(-22, 22), x += (off + between(-22, 22)) * .7f;
    else x = between(4, p->a->length - 4);
    float wobble = between(.6f, 4), pace = either_way(.014f, .042f), phase = between(0, 6.28f);
    p->lower = 0;
    if (s >= 1) return;
    if (home >= 0) x = home + between(-.06f, .06f) * p->a->length, big = .45f + .55f * big, kind = .3f + .7f * kind;
    x = x < 4 ? 8 - x : x > p->a->length - 4 ? 2 * p->a->length - 8 - x : x;
    if (home >= 0) room = 1 - room_at(p, x);
    if (kind < .5f) {
        float r = .9f + 3.9f * big * big, high = between(9, 27), low = -r - 6.5f;
        float y = low + (high - low) * (1 - powf(1 - s, between(1.3f, 2.2f)));
        x += between(-14, 14) * s + wobble * sine(age * pace + phase);
        ball(p, x, y, spent(r, fmaxf((s - .42f) / .58f, room)), 1);
    } else if (kind < .76f) {
        float r = .9f + 3.3f * big * big, high = between(9, 24), low = -r - 6.5f;
        x += either_way(9, 26) * (s - .5f);
        ball(p, x + wobble * .4f * sine(age * pace + phase), low + (high - low) * powf(4 * s * (1 - s), .8f),
             spent(r, room), 1);
    } else {
        float r = 3 + 3.6f * big, low = -r - 7, high = between(0, 6);
        if (home >= 0) high = 1 + 1.6f * high, high += (low - high) * room;
        Knot k[2] = { { x + either_way(8, 34) * (s - .5f),
                        low + (high - low) * (home >= 0 ? sine(3.1416f * s) : ease(4.2f * s * (1 - s))), r } };
        k[1] = k[0], k[1].x += between(2, 7) * sine(age * pace + phase);
        k[1].y += between(0, 4) * cosine(age * pace * .7f), k[1].r = r * between(.4f, .9f);
        string(p, k, 2);
    }
}

/* What lies on the bar: low, uneven, and here and there nothing */
static void level(Pool* p, float rest) {
    float t = p->time, own = p->who * 1.9f, end_at = p->a->length;
    for (int i = 0; i < GRID_W; i++) {
        float x = column(i), one = x * .083f + t * .0083f + own, two = x * .151f - t * .0117f + 2 * own;
        float three = x * .031f - t * .0049f + 3 * own, end = fminf(x + 3, end_at + 3 - x);
        float high = rest + 1.5f * sine(one) + 1.f * sine(two) + 2.2f * sine(three) - 15 * (1 - ease(end / 16));
        float slope = 1.5f * .083f * cosine(one) + .151f * cosine(two), steep = 1 / sqrtf(1 + slope * slope);
        high = high * along(p->a->high, x) - p->a->sunk[i];
        for (int j = 0; j <= BACK_ROWS; j++) p->far[j][i] = (j * STEP - high) * steep;
    }
}

/* Surface tension: the distances are smoothed, which takes the corners off */
static void tighten(float far[][ROW], float much) {
    float by = much / 4, was[ROW], here[ROW];
    for (int j = 0; j <= BACK_ROWS; j++) {
        memcpy(was, far[j], sizeof was);
        for (int i = 1; i + 1 < GRID_W; i++) far[j][i] = was[i] + by * (was[i - 1] - 2 * was[i] + was[i + 1]);
    }
    memcpy(was, far[0], sizeof was);
    for (int j = 0; j < BACK_ROWS; j++) {
        memcpy(here, far[j], sizeof here);
        for (int i = 0; i < GRID_W; i++) far[j][i] = here[i] + by * (was[i] - 2 * here[i] + far[j + 1][i]);
        memcpy(was, here, sizeof was);
    }
}

/* The periods are all different and share no measure, so no two moments have the same neighbours. */
static void pour(const Aura* a, int behind, Pool* p, Grid* far) {
    static const float masses[9] = { 347, 277, 409, 317, 373, 293, 431, 263, 359 };
    static const float tendrils[8] = { 397, 317, 467, 367, 421, 337, 449, 379 },
        small[7] = { 271, 211, 337, 241, 307, 223, 293 };
    int side = a->m->side, back = behind != 0;
    p->a = a, p->time = a->beat * (back ? .81f : 1), p->tall = back ? .8f : 1, p->who = 2 * side + back + 1;
    p->balls = 0, p->melts = MELTS, p->gap = -1;
    level(p, back ? 1.5f : 2.4f);
    int n = back ? 4 : 6;
    for (int i = 0; i < n; i++)
        mass(p, i, masses[(i + 3 * side + 5 * back) % 9], (i + .5f) / n * a->length, back ? 1.08f : 1.2f);
    n = back ? 3 : 6;
    for (int i = 0; i < n; i++)
        tendril(p, 16 + i, tendrils[(i + 3 * side + 4 * back) % 8], ((i * 5 + 2) % n + .5f) / n * a->length);
    if (!back) tendril(p, 22, 353, (.5f + .3f * sine(a->beat * .0013f + side)) * a->length);
    for (int i = 0; i < 2 - back; i++) bow(p, 32 + i, i ? 503 : 401);
    n = back ? 5 : 20;
    for (int i = 0; i < n; i++) small_thing(p, 40 + i, small[i % 7] * (1 + .083f * (i / 7)), -1);
    n = back ? 0 : 13;      /* and some for the open stretches between the crowds */
    for (int i = 0; i < n; i++)
        small_thing(p, 70 + i, small[(i + 3) % 7] * (.93f + .06f * (i / 7)), (i + .5f) / n * a->length);
    static float was[BACK_ROWS + 1][ROW];
    memcpy(was, p->far, sizeof was);
    tighten(p->far, 1);
    tighten(p->far, .9f);
    for (int j = 0; j <= BACK_ROWS; j++) {
        float up = j * (float)STEP;
        for (int i = 0; i < GRID_W; i++) {
            /* but it may not take much, or what is small or thin would be gone between two updates */
            float d = fminf(p->far[j][i], was[j][i] + .8f) + a->worn[i];
            if (up > a->reach[i]) d += (up - a->reach[i]) * 1.1f;
            if (d < 0) d *= 1.25f;      /* what the smoothing took of its depth */
            far[j][i] = (int16_t)within(ZERO + (int)(d * PIXEL), 0, MOST);
        }
    }
    for (int k = 0; k < p->balls; k++) {        /* the same wear, and none of it while there are flames or in a body */
        Ball* b = &p->ball[k];
        int i = within((int)((b->x + LEFT) / STEP), 0, GRID_W - 2), j = within((int)(b->up / STEP), 0, BACK_ROWS - 1);
        float u = clamp((b->x - column(i)) / STEP), v = clamp(b->up / STEP - j), *q = &p->far[j][i];
        float deep = (q[0] * (1 - u) + q[1] * u) * (v - 1) - (q[ROW] * (1 - u) + q[ROW + 1] * u) * v;
        b->held = clamp(1.6f * (deep - b->r) + .7f);
        b->r -= 4 * b->held;
        b->r -= along(a->worn, b->x) + fmaxf(0, b->up - along(a->reach, b->x)) * 1.1f + GONE * (1 - a->turned);
    }
}

/* The liquid that laps over the frame in front: a surface that rolls along the bar. steep sees to it that the distance
   is taken across its slope and not straight up. */
static void lap(const Aura* a, Grid* far) {
    float t = a->beat + 211 * a->m->side;
    for (int i = 0; i < GRID_W; i++) {
        float x = column(i), p = x * .052f + t * .022f, q = x * .117f - t * .033f + 1, r = x * .023f - t * .014f + 4;
        float end = fminf(x + 4, a->length + 4 - x);
        float high = .6f + 2.4f * sine(p) + 1.6f * sine(q) + 2.2f * sine(r) * sine(x * .081f + t * .01f)
            - 12 * (1 - ease(end / 22));
        float slope = 2.4f * .052f * cosine(p) + 1.6f * .117f * cosine(q), steep = 1 / sqrtf(1 + slope * slope);
        for (int j = 0; j <= FRONT_ROWS; j++) {
            float d = (FRONT_FOOT + j * STEP - high) * steep + a->worn[i];
            far[j][i] = (int16_t)within(ZERO + (int)(d * PIXEL), 0, MOST);
        }
    }
}

/* How much light there is: more on what bulges, as a tip or the outside of a bend does, and less in a hollow; more on
   the side of the light, up and to the left; and it streams, up along the bands. */
static void shine(const Aura* a, float low, int rows, Grid* far, Grid* light) {
    uint8_t one[GRID_W], two[GRID_W];
    int base[GRID_W];
    for (int i = 0; i < GRID_W; i++) {
        float x = column(i);
        one[i] = (uint8_t)(int)(x * 2.3f + 600), two[i] = (uint8_t)(int)(1000 - x * 3.7f);
        base[i] = (int)(a->dim[i] * FINE);
    }
    for (int j = 0; j <= rows; j++) {
        const int16_t *here = far[j], *above = far[j < rows ? j + 1 : j], *under = far[j ? j - 1 : j];
        float up = low + j * STEP;
        uint8_t first = (uint8_t)(int)turn(up * 6.1f - a->beat * 1.3f, 256);
        uint8_t second = (uint8_t)(int)turn(up * 3.7f - a->beat * 1.f + 90, 256);
        for (int i = 0; i < GRID_W; i++) {
            int l = here[i ? i - 1 : 0], r = here[i + 1 < GRID_W ? i + 1 : i];
            int bulge = within((l + r + above[i] + under[i] - 4 * here[i]) >> 3, -44, 40);
            int side = ((above[i] - under[i]) * 3 - (r - l) * 2) >> 6;
            int flow = 3 * (wave[(uint8_t)(one[i] + first)] + wave[(uint8_t)(two[i] + second)] - 256) >> 4;
            int lit = within(7 * FINE + bulge + side + flow, SEEN * FINE, 15 * FINE);
            light[j][i] = (int16_t)within(lit - base[i], 0, 15 * FINE);
        }
    }
}

/* Smoothed out: flames lose their points that way. much: 0 to 1 */
static void round_off(float far[][GRID_W], int rows, float much) {
    float by = much / 4, was[GRID_W];
    for (int j = 0; j <= rows; j++) {
        memcpy(was, far[j], sizeof was);
        for (int i = 1; i + 1 < GRID_W; i++) far[j][i] = was[i] + by * (was[i - 1] - 2 * was[i] + was[i + 1]);
    }
    memcpy(was, far[0], sizeof was);
    for (int j = 1; j < rows; j++) {
        for (int i = 0; i < GRID_W; i++) {
            float c = far[j][i];
            far[j][i] = c + by * (was[i] - 2 * c + far[j + 1][i]), was[i] = c;
        }
    }
}

/* On the way from the fire: the flames, as a distance too, swell and round off and are drawn over into the liquid. In
   between it is neither, and there is always one shape and never two pictures over each other. */
static void from_flames(const Aura* a, int front, float low, int rows, Grid* far) {
    static float heat[BACK_ROWS + 1][GRID_W];
    float q = a->turned, swell = 2.2f * sine(q * 3.1415927f), edge = a->ink ? INK_EDGE + .1f * (1 - ease(6 * q)) : EDGE;
    float out = (a->ink ? OUT / 2 : OUT) / edge;
    hud_fire_heat(a->m, front, heat[0], GRID_W, rows + 1, -LEFT, low, STEP);
    round_off(heat, rows, clamp(q * 2.5f));
    round_off(heat, rows, clamp(q * 2.5f - .6f));
    for (int j = 0; j <= rows; j++) {
        for (int i = 0; i < GRID_W; i++) {
            float h = edge - heat[j][i], flame = h < 0 ? h * DEPTH : h * out;
            float d = flame + ((far[j][i] - ZERO) * (1 / PIXEL) - flame) * q - swell * clamp(1.4f - flame * .3f);
            far[j][i] = (int16_t)within(ZERO + (int)(d * PIXEL), 0, MOST);
        }
    }
    /* in between the distances can rise too slowly, and the ink line would be a blot, or stand where there is no body
       */
    for (int j = 0; a->ink && j <= rows; j++) {
        int16_t *here = far[j], *next = far[j < rows ? j + 1 : j - 1];
        for (int i = 0; i + 1 < GRID_W; i++) {
            float d = here[i] - ZERO, up = next[i] - here[i], on = here[i + 1] - here[i];
            float rises = fmaxf(.15f, fminf(1, .7f / PIXEL * sqrtf(up * up + on * on)));
            if (d > 0) here[i] = (int16_t)within(ZERO + (int)(d / rises), 0, MOST);
        }
    }
}

/* The last drops: once meter is spent they leave the sinking bands, shoot up and burst while the smoke gathers under
   them. They are gone when burn is. Where they leave wanders with the clock, so two spends do not look the same. */
static void last_drops(const Aura* a, Grid* far) {
    enum { DROPS = 8 };
    float age = 24 * (1 - clamp(a->m->burn)), caught = clamp(a->m->caught) * (a->length + 60) - 40;
    for (int k = 0; k < DROPS && age > 0; k++) {
        float own = k * 2.4f + 1.7f * a->m->side, since = age - 2 - 2.5f * (.5f + .5f * sine(own * 3.1f));
        float left = 24.2f - fmodf(k * 1.7f, 2.5f) - age;
        float x = (k + .5f) * a->length / DROPS + 9 * sine(own + a->beat * .006f)
            + 5 * sine(own * 2) * ease((since - 5) / 7);
        float y = 3 + (17 + 8 * sine(own * 1.7f)) * (1 - expf(-since / 7));
        float r = (3.4f + 1.1f * sine(own * 5)) * ease(since / 5) * (1 + .15f * ease((8 - left) / 5));
        if (since <= 0 || x > caught || x < 4 || x > a->length - 4) continue;
        r = left < 3 ? r * clamp(left / 3) - 6 * clamp(1 - left / 3) : r;
        for (int j = within((int)((y - 12) / STEP), 0, BACK_ROWS); j <= BACK_ROWS && j * STEP < y + 12; j++) {
            for (int i = within((int)((x - 12 + LEFT) / STEP), 0, GRID_W - 1); i < GRID_W && column(i) < x + 12; i++) {
                float dx = column(i) - x, dy = (j * STEP - y) * (.6f + .35f * ease(since / 11));
                float d = (sqrtf(dx * dx + dy * dy) - r) * PIXEL + ZERO, was = far[j][i];
                float near_by = fmaxf(0, 2.5f * PIXEL - fabsf(d - was));       /* what comes near melts together */
                far[j][i] = (int16_t)within((int)(fminf(d, was) - near_by * near_by / (10 * PIXEL)), 0, MOST);
            }
        }
    }
}

/* ---- the picture ---- */

/* Four texels at a time, in the compiler's own vectors, which it makes of whatever the processor has */
typedef uint32_t Four __attribute__((vector_size(16)));
typedef uint16_t Halves __attribute__((vector_size(16)));
typedef uint16_t Texels __attribute__((vector_size(8)));

static inline Floats floats(Four x) {
    typedef int32_t Ints __attribute__((vector_size(16)));
    return __builtin_convertvector((Ints)x, Floats);
}

/* u over w: straight alpha, which is all at full */
static inline Four laid(Four u, Four w, float full) {
    typedef int32_t Ints __attribute__((vector_size(16)));
    Floats ua = floats(u >> 24), seen = floats(w >> 24) * (full - ua) * (1 / full), all = ua + seen;
    Four t = (Four)__builtin_convertvector(seen * 256 / (all + 1e-3f), Ints), of = t | t << 16;
    Halves some = (Halves)of, rest = 256 - some;
    Four even = (Four)(((Halves)(u & 0xff00ff) * rest + (Halves)(w & 0xff00ff) * some) >> 8);
    Four odd = (Four)(((Halves)(u >> 8 & 0xff) * rest + (Halves)(w >> 8 & 0xff) * some) >> 8);
    return even | odd << 8 | (Four)__builtin_convertvector(all, Ints) << 24;
}

static inline void write(uint16_t* out, Four c) {
    Texels t = __builtin_convertvector((c >> 16 & 0xf000) | (c >> 12 & 0xf00) | (c >> 8 & 0xf0) | (c >> 4 & 15),
                                       Texels);
    memcpy(out, &t, sizeof t);
}

/* What goes from corner to corner of a cell: its value at a row of texels, and what the next row adds. 64 to one. */
typedef struct { Four now, up; } Slope;

static inline Slope slope(Grid* g, int j, int i) {
    int a = g[j][i], b = g[j][i + 1], c = g[j + 1][i], d = g[j + 1][i + 1];
    int now = 7 * a + c, wide = 7 * b + d - now, up = 2 * (c - a), wider = 2 * (d - b) - up;
    Four n = { now, now, now, now }, w = { wide, wide, wide, wide }, u = { up, up, up, up };
    Four r = { wider, wider, wider, wider };
    /* small products, so shifts and sums will do: 1, 3, 5 and 7 times */
    Four one = { 0, ~0u, ~0u, ~0u }, two = { 0, 0, ~0u, ~0u }, three = { 0, 0, 0, ~0u };
    return (Slope){ (n << 3) + w + (w << 1 & one) + (w << 1 & two) + (w << 1 & three),
                    (u << 3) + r + (r << 1 & one) + (r << 1 & two) + (r << 1 & three) };
}

static int least(Grid* g, int j, int i) {
    int a = g[j][i] < g[j][i + 1] ? g[j][i] : g[j][i + 1];
    int b = g[j + 1][i] < g[j + 1][i + 1] ? g[j + 1][i] : g[j + 1][i + 1];
    return a < b ? a : b;
}

typedef struct { Grid *far, *light; Shades shades; const Pool* pool; } Layer;     /* pool: for its small balls */

static inline Four look_up(const uint32_t* shades, Four far, Four light, Four dither) {
    Four at = (light + dither) >> 10 << 8 | far >> 10;      /* the light's steps are dithered as well */
    return (Four){ shades[at[0]], shades[at[1]], shades[at[2]], shades[at[3]] };
}

/* Which of the small balls each cell has to look at: those that matter to it up to reach pixels away */
static void list(const Pool* p, float reach, uint64_t near_by[][GRID_W]) {
    memset(near_by, 0, BACK_ROWS * sizeof *near_by);
    for (int k = 0; k < p->balls; k++) {
        const Ball* b = &p->ball[k];
        float r = b->r + reach;
        if (r <= 0) continue;
        int i0 = within((int)((b->x - r + LEFT) / STEP), 0, GRID_W - 1);
        int i1 = within((int)((b->x + r + LEFT) / STEP), -1, GRID_W - 2);
        int j0 = within((int)((b->up - r) / STEP), 0, BACK_ROWS);
        int j1 = within((int)floorf((b->up + r) / STEP), -1, BACK_ROWS - 1);
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) near_by[j][i] |= 1ull << k;
    }
}

/* The distance at four texels, or to the nearest of the balls */
static inline Four finer(const Pool* p, uint64_t these, int i, int j, int y, Four far) {
    typedef int32_t Ints __attribute__((vector_size(16)));
    Floats d = floats(far), x = { .25f, .75f, 1.25f, 1.75f };
    float up = j * STEP + (y + .5f) / 2;
    x += column(i);
    for (; these; these &= these - 1) {
        const Ball* b = &p->ball[__builtin_ctzll(these)];
        Floats dx = x - b->x;
        float dy = up - b->up;
        d = least_of(d, (root(dx * dx + dy * dy) - b->r) * (64 * PIXEL) + 64.f * ZERO);
    }
    Floats none = { 0 };
    return (Four)__builtin_convertvector(-least_of(-d, none), Ints);
}

/* rows of cells, from row foot of texels upwards; hind may be left out */
static void colour(uint16_t map[][MAP_W], int foot, int rows, const Layer* fore, const Layer* hind) {
    static const Four bayer[4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    static uint64_t balls[BACK_ROWS][GRID_W];
    if (fore->pool) list(fore->pool, 6, balls);
    for (int j = 0; j < rows; j++) {
        for (int i = 0; i + 1 < GRID_W; i++) {
            uint64_t these = fore->pool ? balls[j][i] : 0;
            int near_by = these != 0 || least(fore->far, j, i) < UNSEEN * FINE;
            int beyond = hind && least(hind->far, j, i) < UNSEEN * FINE;
            uint16_t* out = &map[foot - 1 - CELL * j][CELL * i];
            if (!near_by && !beyond) {
                for (int y = 0; y < CELL; y++) memset(out - y * MAP_W, 0, CELL * sizeof *out);
                continue;
            }
            Slope far = { 0 }, light = { 0 }, far2 = { 0 }, light2 = { 0 };
            if (near_by) far = slope(fore->far, j, i), light = slope(fore->light, j, i);
            if (beyond) far2 = slope(hind->far, j, i), light2 = slope(hind->light, j, i);
            for (int y = 0; y < CELL; y++) {
                Four u = { 0 }, w = { 0 }, dither = bayer[y];
                if (near_by) {
                    Four d = these ? finer(fore->pool, these, i, j, y, far.now) : far.now;
                    u = look_up(fore->shades[0], d, light.now, dither << 6), far.now += far.up, light.now += light.up;
                }
                if (beyond) {
                    w = look_up(hind->shades[0], far2.now, light2.now, dither << 6);
                    far2.now += far2.up, light2.now += light2.up;
                }
                u = !beyond ? u : !near_by ? w : laid(u, w, 240);
                write(out - y * MAP_W, u + (dither | dither << 8 | dither << 16 | dither << 24));
            }
        }
    }
}

/* ---- Panel Break's: the same liquid, cel shaded ----
   Flat tones with hard borders, all lit from one side. A border is the shape's own outline, moved: what lies outside of
   the shape moved away from the light is its light side, what lies outside of the shape moved towards the light is its
   shade, and the gloss is a sickle between the outline drawn in and the outline moved. So the borders are as round as
   the shape is, and slide over it as it turns and wobbles. All of these are distances once more, worked out at the
   cells' corners (form). The tones meet in one texel's width, which is what keeps stairs away at any size. */
enum { TONE, LIT, SHADE, GLOSS, LINE, TONES };
typedef uint32_t Tones[TONES];

/* Four bits a channel, as the texture has them, or a flat tone would be a pattern of dots. The flames' tones lie within
   each other: the yellow core is the tone, orange what is lit, red the shade (measure). */
static const Tones flats[PAINTS] = {
    { 0xffffee55, 0xffff8811, 0xffdd2211, 0xffffffcc, 0xff110000 },
    { 0xeeff3355, 0xffff7766, 0xeecc1144, 0xffffeedd, 0xff110011 },
    { 0x995500dd, 0xbb9933ff, 0xaa220099, 0xffffeeff, 0xff110022 },
    { 0x774400cc, 0x776622dd, 0x77330099, 0x776622dd, 0xcc220055 },
};

/* moved: how far the outline moves; the others are added to the moved distances. inset: the gloss's from the edge */
typedef struct { float moved, lit, shade, gloss, inset; } Measure;

/* thick: half the body's width there. What is thin has no shade, and less and less of the rest */
static inline Measure measure(float thick, float turned) {
    float s = fmaxf(1.1f, fminf(.55f * thick + .6f, 4)), t = turned;
    float lit = 1.3f * s - 2 * clamp(2.2f - thick), shade = 1.72f * s - 3 * clamp((2.9f - thick) / 1.2f);
    float inset = fminf(1.6f, .3f + .4f * thick), wide = fminf(1.5f, .4f * thick);
    return (Measure){ s * t, 3.4f + (lit - s - 3.4f) * t, 1.6f + (shade - s - 1.6f) * t,
                      (inset + wide - s) * t - 4 * (1 - t), inset };
}

/* Each is a distance to a border, less than 0 inside of the outline and more than 0 where there is that tone. Of the
   gloss there are two: it is where gloss is more than 0 and rim less. line: how heavy the ink is, 0 to 1. bright,
   dark: how much there is of the light side and the shade, 0 to 1: see strength */
typedef Grid Field[BACK_ROWS + 1];
typedef struct { Field far, lit, shade, gloss, rim, line, bright, dark; } Form;

/* the light's way, by side: from the left on the screen for both, though the second side's picture is turned over */
static float light_x(const Aura* a) {
    return a->m->side ? .55f : -.55f;
}
#define LIGHT_UP .835f

static inline float at_place(Grid* g, int rows, float x, float y) {     /* in cells */
    int i = within((int)x, 0, GRID_W - 2), j = within((int)y, 0, rows - 1);
    float u = clamp(x - i), v = clamp(y - j);
    return (g[j][i] * (1 - u) + g[j][i + 1] * u) * (1 - v) + (g[j + 1][i] * (1 - u) + g[j + 1][i + 1] * u) * v;
}

/* The least near each place, two cells round, spread evenly; sign -1 for the most */
static void near_least(Grid* of, int rows, int sign, Grid* out) {
    static int16_t side[BACK_ROWS + 1][GRID_W + 4], deep[BACK_ROWS + 1][GRID_W];
    #define LESS(a, b) ((a) < (b) ? (a) : (b))
    for (int j = 0; j <= rows; j++) {
        int16_t row[GRID_W + 4];
        for (int i = 0; i < GRID_W; i++) row[i + 2] = (int16_t)(of[j][i] * sign);
        row[0] = row[1] = row[2], row[GRID_W + 2] = row[GRID_W + 3] = row[GRID_W + 1];
        for (int i = 0; i < GRID_W; i++)
            side[j][i] = LESS(LESS(LESS(row[i], row[i + 1]), LESS(row[i + 2], row[i + 3])), row[i + 4]);
    }
    for (int j = 0; j <= rows; j++) {
        const int16_t *a = side[within(j - 2, 0, rows)], *b = side[within(j - 1, 0, rows)], *c = side[j];
        const int16_t *d = side[within(j + 1, 0, rows)], *e = side[within(j + 2, 0, rows)];
        for (int i = 0; i < GRID_W; i++) deep[j][i] = LESS(LESS(LESS(a[i], b[i]), LESS(c[i], d[i])), e[i]);
    }
    for (int j = 0; j <= rows; j++) {
        const int16_t *u = deep[within(j - 1, 0, rows)], *c = deep[j], *d = deep[within(j + 1, 0, rows)];
        int row[GRID_W + 2];
        for (int i = 0; i < GRID_W; i++) row[i + 1] = u[i] + 2 * c[i] + d[i];
        row[0] = row[1], row[GRID_W + 1] = row[GRID_W];
        for (int i = 0; i < GRID_W; i++) out[j][i] = (int16_t)(sign * ((row[i] + 2 * row[i + 1] + row[i + 2]) >> 4));
    }
}

/* How strong a tone is. Where two bodies flow together or one opens, a patch of shade or light may shrink to nothing
   between two updates. So a patch that is hardly there is hardly another colour than the body: it pales before it
   goes. */
static void strength(Grid* tone, int rows, Grid* out) {
    static Grid most[BACK_ROWS + 1];
    near_least(tone, rows, -1, most);
    for (int j = 0; j <= rows; j++)
        for (int i = 0; i < GRID_W; i++) out[j][i] = (int16_t)within(most[j][i] - ZERO, 0, (int)PIXEL);
}

/* plain: what lies behind, whose tones hardly differ, so that they need no paling */
static void form(const Aura* a, Grid* far, int all, int plain, Form* f) {
    /* soft is what is moved: a little smoother than the outline, or its every dent would show in the tones */
    static Field thick, soft, open;
    float lx = light_x(a) / STEP, ly = LIGHT_UP / STEP;
    int rows = all;     /* the empty rows on top cost nothing */
    for (int least = MOST; rows > 0; rows--) {
        for (int i = 0; i < GRID_W; i++) least = least < far[rows][i] ? least : far[rows][i];
        if (least < ZERO + 3 * PIXEL) break;
    }
    rows = within(rows + 2, 1, all);
    for (int j = rows + 1; j <= all; j++) for (int i = 0; i < GRID_W; i++) f->far[j][i] = MOST;
    near_least(far, rows, 1, thick), near_least(far, rows, -1, open);
    /* A narrow gap in a body, or between two, closes from its end on instead of filling up with ink: open is how far
       from any surface it goes. What is too thin to be drawn is drawn in. And where two bodies come near each other
       the distances rise slowly, which would make a blot of the ink. */
    for (int j = 0; j <= rows; j++) {
        for (int i = 0; i < GRID_W; i++) {
            float gap = clamp((open[j][i] - ZERO) * (1 / (2.8f * PIXEL)));
            float body = clamp((ZERO - thick[j][i]) * (1 / (1.1f * PIXEL)));
            thick[j][i] = (int16_t)within(ZERO - thick[j][i], 0, ZERO), open[j][i] = (int16_t)(gap * PIXEL);
            float less = 1.7f * (1 - body) - 1.2f * (1 - gap) * clamp(1 + (far[j][i] - ZERO) * (.4f / PIXEL));
            far[j][i] = (int16_t)within(far[j][i] + (int)(less * a->turned * PIXEL), 0, MOST);
        }
    }
    for (int j = 0; j <= rows; j++) {
        const int16_t *c = far[j], *u = far[j ? j - 1 : 0], *o = far[j < rows ? j + 1 : j];
        memcpy(f->far[j], c, sizeof(Grid));
        for (int i = 1; i + 1 < GRID_W; i++) {
            int d = c[i] - ZERO;
            if (d <= 0 || d > 3 * PIXEL) continue;
            float across = c[i + 1] - c[i - 1], up = o[i] - u[i];
            float rises = sqrtf(across * across + up * up) * (1 / (2 * STEP * PIXEL));
            if (rises < 1) f->far[j][i] = (int16_t)within(ZERO + (int)(d / fmaxf(rises, .4f)), 0, MOST);
        }
    }
    for (int j = 0; j <= rows; j++) {
        const int16_t *u = far[j ? j - 1 : 0], *c = far[j], *d = far[j < rows ? j + 1 : j];
        int row[GRID_W + 2];
        for (int i = 0; i < GRID_W; i++) row[i + 1] = u[i] + 2 * c[i] + d[i];
        row[0] = row[1], row[GRID_W + 1] = row[GRID_W];
        for (int i = 0; i < GRID_W; i++) soft[j][i] = (int16_t)((row[i] + 2 * row[i + 1] + row[i + 2]) >> 4);
    }
    for (int j = 0; j <= rows; j++) {
        for (int i = 0; i < GRID_W; i++) {
            f->lit[j][i] = f->shade[j][i] = f->gloss[j][i] = f->line[j][i] = 0, f->rim[j][i] = MOST;
            if (far[j][i] > ZERO + 3 * PIXEL) continue;
            float wide = thick[j][i] * (1 / PIXEL);
            Measure m = measure(wide, a->turned);
            float to = at_place(soft, rows, i + lx * m.moved, j + ly * m.moved);
            float away = at_place(soft, rows, i - lx * m.moved, j - ly * m.moved);
            float lit = to + m.lit * PIXEL, shade = away + m.shade * PIXEL;
            float from_light = clamp((shade - lit) / (2 * PIXEL));
            f->lit[j][i] = (int16_t)within((int)lit, 0, MOST), f->shade[j][i] = (int16_t)within((int)shade, 0, MOST);
            f->gloss[j][i] = (int16_t)within((int)(to + m.gloss * PIXEL), 0, MOST);
            f->rim[j][i] = (int16_t)within((int)(far[j][i] + m.inset * PIXEL), 0, MOST);
            float heavy = fminf(clamp((wide - .6f) * .8f) + .5f * (1 - a->turned), 1) * (.8f + .2f * from_light);
            f->line[j][i] = (int16_t)(heavy * (1 - (1 - open[j][i] * (1 / PIXEL)) * a->turned) * PIXEL);
        }
    }
    if (!plain) strength(f->lit, rows, f->bright), strength(f->shade, rows, f->dark);
    for (int j = 0; plain && j <= rows; j++)
        for (int i = 0; i < GRID_W; i++) f->bright[j][i] = f->dark[j][i] = (int16_t)PIXEL;
}

typedef int32_t Whole __attribute__((vector_size(16)));

/* How much of a texel lies inside of a border that is d pixels away: it is half a pixel wide */
static inline Floats inside_of(Floats d) {
    Floats none = { 0 }, one = { 1, 1, 1, 1 };
    d = .5f - 2 * d;
    return least_of(-least_of(-d, none), one);
}

static inline Four over(Four a, Four b, Floats t) {     /* t of b */
    Four w = (Four)__builtin_convertvector(t * 256.f, Whole), of = w | w << 16;
    Halves some = (Halves)of, rest = 256 - some;
    Four even = (Four)(((Halves)(a & 0xff00ff) * rest + (Halves)(b & 0xff00ff) * some) >> 8);
    Four odd = (Four)(((Halves)(a >> 8 & 0xff00ff) * rest + (Halves)(b >> 8 & 0xff00ff) * some) >> 8);
    return even | odd << 8;
}

static inline Four all_four(uint32_t c) {
    return (Four){ c, c, c, c };
}

typedef struct { Floats far, lit, shade, gloss, rim, line; } Place;

/* A ball b is added to a: its outline where it is nearer, and its light where it is hardly farther. What a body holds
   of it has that body's light, which it may add to but not take from. faint: 1 as it ends, when it has no light of
   its own either, but not the ink of what is next to it. */
static inline void add(Place* a, const Place* b, float held, float faint) {
    Floats none = { 0 }, one = { 1, 1, 1, 1 };
    Floats own = -least_of(-least_of(1 + 1.2f * (a->far + .8f - b->far), one), none);
    Floats ink = own * clamp(1 - 2.2f * held);
    held = fmaxf(held, faint), own *= clamp(1 - 2.2f * held);
    float less = clamp(1 - 8 * held);
    #define MORE(x) (-least_of(-(x), none) + least_of(x, none) * less)
    Floats lit = (b->lit - a->lit) * own, gloss = (b->gloss - a->gloss) * own;
    a->lit += MORE(lit), a->gloss += MORE(gloss), a->shade += (b->shade - a->shade) * own;
    a->rim += (b->rim - a->rim) * own, a->line += (b->line - a->line) * ink;
    a->far = least_of(a->far, b->far);
}

/* A small ball for itself: its circle, and the circle moved */
static inline Place round_one(const Ball* b, Floats x, float up, float lx, float turned) {
    float thick = fmaxf(b->r, 0);
    Measure m = measure(thick, turned);
    m.shade -= 3 * (clamp(4 - thick) + b->held);        /* only what is as big as a drop has a shade */
    Floats dx = x - b->x, tx = dx + lx * m.moved, ax = dx - lx * m.moved;
    float dy = up - b->up, ty = dy + LIGHT_UP * m.moved, ay = dy - LIGHT_UP * m.moved;
    Floats to = root(tx * tx + ty * ty) - b->r, far = root(dx * dx + dy * dy) - b->r;
    return (Place){ far, to + m.lit, root(ax * ax + ay * ay) - b->r + m.shade, to + m.gloss, far + m.inset,
                    fminf(clamp((thick - .9f) * .7f) + .5f * (1 - turned), .9f) - (Floats){ 0 } };
}

/* to the nearest of the texture's sixteen steps, on 0 to 255 */
static inline Four whole(Four c) {
    Halves even = (Halves)(c & 0xff00ff), odd = (Halves)(c >> 8 & 0xff00ff);
    even = (even * 15 + 135) >> 4, odd = (odd * 15 + 135) >> 4;     /* 17 to a step, 16 in write */
    return (Four)even | (Four)odd << 8;
}

/* Which side of a border a whole cell lies on, by its corners: -1 below, 1 above, 0 the border goes through it */
static inline int side_of(Grid* g, int j, int i, int at) {
    int a = g[j][i] - at, b = g[j][i + 1] - at, c = g[j + 1][i] - at, d = g[j + 1][i + 1] - at;
    int clear = (int)(.25f * PIXEL) + 1;
    if (a <= -clear && b <= -clear && c <= -clear && d <= -clear) return -1;
    return a >= clear && b >= clear && c >= clear && d >= clear;
}

/* A distance over a cell, four texels at a time */
typedef struct { Slope s; float by, less; } Border;

static inline Border border(Grid* g, int j, int i) {
    return (Border){ slope(g, j, i), 1 / (64 * PIXEL), ZERO / PIXEL };
}

/* The same, but hard also where it rises slowly: only the side it is on matters */
static inline Border hard(Grid* g, int j, int i) {
    int a = g[j][i], b = g[j][i + 1], c = g[j + 1][i], d = g[j + 1][i + 1];
    float on = fabsf((float)(b + d - a - c)), up = fabsf((float)(c + d - a - b));
    float rises = (fmaxf(on, up) + .4f * fminf(on, up)) * (1 / (2 * STEP * PIXEL));
    float by = 1 / fmaxf(.25f, fminf(rises, 1));
    return (Border){ slope(g, j, i), by / (64 * PIXEL), by * (ZERO / PIXEL) };
}

static inline Floats next(Border* b) {
    Floats d = floats(b->s.now) * b->by - b->less;
    b->s.now += b->s.up;
    return d;
}

typedef struct {
    const Aura* a;
    Form* form;
    const uint32_t* tones;
    const Pool* pool;       /* for its small balls, or NULL */
    float line;             /* how many pixels wide the ink is, outside of the outline; and half that inside */
} Sheet;

/* One cell's sixteen texels: the tones, one over the other, and the ink line round them, heavier on the side away
   from the light, thinner round what is thin, and none round what is all but gone, so that no ink is left where a
   piece has ended. Most cells lie on one side of most borders, which are then not worked out. covers: how much of
   each texel is taken */
static void cell_of(const Sheet* k, int j, int i, uint64_t these, Four* out, Floats* covers) {
    Form* f = k->form;
    Four tone = all_four(k->tones[TONE]), light = all_four(k->tones[LIT]), dark = all_four(k->tones[SHADE]);
    Four gleam = all_four(k->tones[GLOSS]), black = all_four(k->tones[LINE]);
    int lit = these ? 0 : side_of(f->lit, j, i, ZERO), shade = these ? 0 : side_of(f->shade, j, i, ZERO);
    int deep = !these && side_of(f->far, j, i, ZERO - (int)(.6f * PIXEL)) < 0;
    int gloss = these || (side_of(f->gloss, j, i, ZERO) >= 0 && side_of(f->rim, j, i, ZERO) <= 0);
    if (!these && side_of(f->far, j, i, ZERO) > 0) lit = 1, shade = -1, gloss = 0;       /* nothing but ink is there */
    Floats all = { 1, 1, 1, 1 }, half = all * .5f, lx = all * light_x(k->a);
    enum { NEARLY = (int)(.74f * PIXEL) };
    /* as strong as it gets */
    int bright = these || lit < 0 || side_of(f->bright, j, i, NEARLY) > 0;
    int deepest = these || shade < 0 || side_of(f->dark, j, i, NEARLY) > 0;
    if (deep && !gloss && ((lit && shade) || shade > 0) && bright && deepest) {
        Four c = shade > 0 ? dark : lit > 0 ? light : tone;
        for (int y = 0; y < CELL; y++) out[y] = c, covers[y] = all;
        return;
    }
    Border far = { 0 }, line = { 0 }, lits = { 0 }, shades = { 0 }, brights = { 0 }, darks = { 0 }, glosses = { 0 };
    Border rims = { 0 };
    if (!deep) far = border(f->far, j, i), line = border(f->line, j, i), line.less = 0;
    /* beside a ball they are left as they are, since its own are added to them */
    if (!lit) lits = these ? border(f->lit, j, i) : hard(f->lit, j, i);
    if (!shade) shades = these ? border(f->shade, j, i) : hard(f->shade, j, i);
    if (gloss) glosses = these ? border(f->gloss, j, i) : hard(f->gloss, j, i), rims = border(f->rim, j, i);
    if (!bright) brights = border(f->bright, j, i), brights.less = 0;
    if (!deepest) darks = border(f->dark, j, i), darks.less = 0;
    for (int y = 0; y < CELL; y++) {
        Place p = { 0 };
        if (!deep) p.far = next(&far), p.line = next(&line);
        if (!lit) p.lit = next(&lits);
        if (!shade) p.shade = next(&shades);
        if (gloss) p.gloss = next(&glosses), p.rim = next(&rims);
        Floats x = { .25f, .75f, 1.25f, 1.75f };
        x += column(i);
        for (uint64_t n = these; n; n &= n - 1) {
            const Ball* own = &k->pool->ball[__builtin_ctzll(n)];
            Place b = round_one(own, x, j * STEP + (y + .5f) / 2, lx[0], k->a->turned);
            add(&p, &b, own->held, 1 - clamp(own->r));
        }
        Four lights = bright ? light : over(tone, light, next(&brights));
        Four shadow = deepest ? dark : over(tone, dark, next(&darks));
        Four c = lit ? lit > 0 ? lights : tone : over(lights, tone, inside_of(p.lit));
        c = shade ? shade > 0 ? shadow : c : over(shadow, c, inside_of(p.shade));
        if (gloss) c = over(c, gleam, inside_of(p.rim) * (1 - inside_of(p.gloss)));
        if (!deep) {
            Floats wide = p.line * k->line;
            c = over(c, black, (1 - inside_of(p.far + .5f * wide)) * (2 * least_of(p.line, half)));
            covers[y] = inside_of(p.far - wide);
            c = (c & 0xffffff) | (Four)__builtin_convertvector(floats(c >> 24) * covers[y], Whole) << 24;
        } else covers[y] = all;
        out[y] = c;
    }
}

/* rows of cells, from row foot of texels upwards; hind may be left out */
static void ink(uint16_t map[][MAP_W], int foot, int rows, const Sheet* fore, const Sheet* hind) {
    int no_ink = ZERO + (int)((fore->line + .27f) * PIXEL);     /* as far as the line and its edge go */
    static uint64_t balls[BACK_ROWS][GRID_W];
    if (fore->pool) list(fore->pool, fore->line + .3f, balls);
    for (int j = 0; j < rows; j++) {
        for (int i = 0; i + 1 < GRID_W; i++) {
            uint64_t these = fore->pool ? balls[j][i] : 0;
            int near_by = these != 0 || least(fore->form->far, j, i) < no_ink;
            int beyond = hind && least(hind->form->far, j, i) < no_ink && side_of(fore->form->far, j, i, ZERO) >= 0;
            uint16_t* out = &map[foot - 1 - CELL * j][CELL * i];
            if (!near_by && !beyond) {
                for (int y = 0; y < CELL; y++) memset(out - y * MAP_W, 0, CELL * sizeof *out);
                continue;
            }
            Four u[CELL] = { 0 }, w[CELL];
            Floats covered[CELL] = { 0 }, unused[CELL];
            if (near_by) cell_of(fore, j, i, these, u, covered);
            if (beyond) cell_of(hind, j, i, 0, w, unused);
            for (int y = 0; y < CELL; y++) {
                /* what is behind is not seen through what is in front: its outline there would look like one more
                   tone */
                if (beyond) {
                    Four seen = (Four)__builtin_convertvector(floats(w[y] >> 24) * (1 - covered[y]), Whole);
                    u[y] = laid(u[y], (w[y] & 0xffffff) | seen << 24, 255);
                }
                write(out - y * MAP_W, whole(u[y]));
            }
        }
    }
}

/* The tones on the way over: the flames', red heat's, the liquid's */
static void tones_of(float psycho, int back, Tones out) {
    int late = psycho >= .5f, t = (int)(256 * ease(2 * psycho - late));
    const uint32_t *a = flats[late ? HALFWAY : FLAME], *b = flats[late ? LIQUID + back : HALFWAY];
    for (int i = 0; i < TONES; i++) out[i] = mixed(a[i], b[i], t);
}

#define OUTLINE .55f
static void draw(const Aura* a, Grid far[][BACK_ROWS + 1], Pool* pools, int behind) {
    static Form fore, hind, low;
    Tones tones, dim;
    float p = clamp(a->m->psycho);
    /* what laps over the frame is rounded off below its picture's edge, or a flame would be cut there */
    for (int j = 5; j <= FRONT_ROWS; j++)
        for (int i = 0; i < GRID_W; i++)
            far[2][j][i] = (int16_t)within(far[2][j][i] + (int)((j - 4.4f) * 1.8f * PIXEL), 0, MOST);
    tones_of(p, 0, tones), tones_of(p, 1, dim);
    /* its outline stands as far out as the other looks' contour, which glows past the surface */
    int out = (int)(OUTLINE * a->turned * PIXEL);
    for (int k = 0; k <= behind; k++)
        for (int j = 0; j <= BACK_ROWS; j++)
            for (int i = 0; i < GRID_W; i++) far[k][j][i] = (int16_t)within(far[k][j][i] - out, 0, MOST);
    for (int k = 0; k < pools[0].balls; k++) {     /* and a speck does not linger */
        Ball* b = &pools[0].ball[k];
        b->r += (OUTLINE - 1.2f * (1 - clamp(b->r))) * a->turned;
    }
    form(a, far[0], BACK_ROWS, 0, &fore), form(a, far[2], FRONT_ROWS, 1, &low);
    if (behind) form(a, far[1], BACK_ROWS, 1, &hind);
    float flame = 1 - a->turned;
    Sheet front = { a, &fore, tones, &pools[0], (.8f + .3f * flame) * clamp(8 * p - .5f) };
    Sheet back = { a, &hind, dim, NULL, .5f }, on_top = { a, &low, tones, NULL, front.line };
    ink(texels[a->m->side], 2 * BACK, BACK_ROWS, &front, behind ? &back : NULL);
    ink(texels[a->m->side], 2 * (BACK + FRONT), FRONT_ROWS, &on_top, NULL);
    maps[a->m->side].serial++;
}

static void make(const Aura* a) {
    static Grid far[3][BACK_ROWS + 1], light[3][BACK_ROWS + 1];
    static Palette mine[2];
    static Pool pools[2];
    /* on the way from the flames what lies behind comes up last: before half of it nothing of it is there */
    int side = a->m->side, behind = a->turned > .5f;
    float p = clamp(a->m->psycho);
    pour(a, 0, &pools[0], far[0]);
    if (behind) pour(a, 1, &pools[1], far[1]);
    lap(a, far[2]);
    if (a->turned < 1) {
        int late = (int)(GONE * (1 - ease(2 * a->turned - 1)) * PIXEL);
        from_flames(a, 0, 0, BACK_ROWS, far[0]);
        from_flames(a, 1, FRONT_FOOT, FRONT_ROWS, far[2]);
        for (int j = 0; behind && j <= BACK_ROWS; j++)
            for (int i = 0; i < GRID_W; i++) far[1][j][i] = (int16_t)within(far[1][j][i] + late, 0, MOST);
    }
    if (a->m->burn < 1) last_drops(a, far[0]);
    if (a->ink) {
        draw(a, far, pools, behind);
        return;
    }
    shine(a, 0, BACK_ROWS, far[0], light[0]);
    if (behind) shine(a, 7, BACK_ROWS, far[1], light[1]);
    shine(a, FRONT_FOOT, FRONT_ROWS, far[2], light[2]);
    Layer f = { far[0], light[0], palette(p, 0, mine[0]), &pools[0] };
    Layer b = { far[1], light[1], behind ? palette(p, 1, mine[1]) : NULL, NULL };
    Layer low = { far[2], light[2], f.shades, NULL };
    colour(texels[side], 2 * BACK, BACK_ROWS, &f, behind ? &b : NULL);
    colour(texels[side], 2 * (BACK + FRONT), FRONT_ROWS, &low, NULL);
    maps[side].serial++;
}

/* The picture's rows, laid down over the bar. It is a little darker and more violet towards the top. */
static void lay(const Aura* a, int front, float alpha, unsigned tint) {
    static const struct { float up, alpha; unsigned tint; } rows[2][4] = {
        { { 0, 1, 0xffffffff }, { 18, 1, 0xfff8ecff }, { 37, 1, 0xfff0e0ff }, { BACK, 0, 0xffe0c0ff } },
        { { FRONT_FOOT, 0, 0xffffffff }, { FRONT_FOOT + 4, 1, 0xffffffff }, { 9, 1, 0xffffffff },
          { FRONT_FOOT + FRONT, 0, 0xffffffff } } };
    const HudMeter* m = a->m;
    HudBrush b = { m->side, m->style, 0, 1 };
    /* flames lean as the cells do, but drops have to stay round, so the liquid leans little */
    float slant = a->cell.slant / a->cell.h * (front ? 1 : 1 - .75f * a->turned);
    for (int j = 0; j < 3; j++) {
        RD_VTX v[4];
        for (int k = 0; k < 4; k++) {
            float up = rows[front != 0][j + !(k & 1)].up, x = k & 2 ? MAP_W / 2 - LEFT : -LEFT;
            float v_at = front ? 2 * BACK + 2 * (FRONT - (up - FRONT_FOOT)) : 2 * (BACK - up);
            unsigned own = rows[front != 0][j + !(k & 1)].tint;
            b.alpha = clamp(alpha * rows[front != 0][j + !(k & 1)].alpha);
            unsigned c = front || a->ink ? tint : hud_blend(own, tint, .5f);
            v[k] = (RD_VTX){ hud_mirror(m->side, a->cell.x + x - slant * up), a->cell.y - up, .02f,
                             k & 2 ? 1 : 0, v_at / MAP_H, hud_shade(b, c), 0 };
        }
        hud_strip(&maps[m->side], HUD_OVER, v, 4);
    }
}

void hud_aura_draw(const HudMeter* m, int front) {
    static Aura a;
    float p = clamp(m->psycho), cold = ease(1.5f - 1.5f * m->burn);
    if (!maps[0].width || p <= 0 || m->burn <= 0 || m->caught <= 0) return;
    a = (Aura){ .m = m, .cell = hud_cells[m->style], .ink = m->style == HUD_PANEL, .beat = m->beat * PACE,
                .turned = ease((p - .05f) / .9f) };
    a.length = 5 * a.cell.w + 4 * a.cell.gap;
    if (!front) columns(&a), make(&a);
    /* it takes over from the drawn flames while it still has their shapes (read_book, fight_hud_fire.c) */
    unsigned lamp = m->style == HUD_JAZZ ? 0xfffff0dc : 0xffffffff;     /* After Hours: warmer */
    lay(&a, front, a.ink ? 1 : ease(HUD_AURA_TAKES * p), hud_blend(lamp, 0xffa060e8, cold));
}
