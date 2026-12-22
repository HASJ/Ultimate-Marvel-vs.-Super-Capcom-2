/* The hyper meter's liquid: one body of water across five glass cells, 144 points each.
   A cell's amount decides everything about it. First a puddle runs along the floor from the left wall, then the level
   rises, then the liquid crosses the divider and falls into the next cell. What is drawn is a function of the HudMeter
   alone, so a rolled back or rewound frame comes out the same.
   The cells are drawn under the frame, whose windows cut them, and what crosses a divider over it.
   Inside a cell, u runs right from its left wall and d runs down from its top, both in game pixels. */
#include <math.h>
#include "fight_hud_draw.h"

#define CELL_POINTS  144.f
#define PUDDLE       .185f      /* the puddle's thickness, of a cell's height */
#define LIP_ROUND    1.8f       /* the leading edge: how far back its curve goes, */
#define LIP_TAIL     8.f        /* and where its extra thickness is gone */
#define LIP          .36f       /* that thickness, of the puddle's */
#define SWELL_ROOM   1.5f       /* a swell fades out this near the floor or the top, so it never reaches either */
#define DEEP         26.f       /* the amount at which a puddle has reached the stream's own landing place */
#define SPILL        6.f        /* points before the top at which the liquid starts across the divider */
#define STREAM       2.7f       /* the stream's thickness at its strongest */
#define LANDING      4.2f       /* where it comes down, from the left wall; closer in until the puddle has grown */
#define INLET        4.f        /* the first cell's stream comes from the emblem, this far left of the wall */
#define LIQUID       .95f       /* the liquid's alpha */
#define LINE         1.15f      /* the surface line's thickness */
#define INK          .75f       /* and Panel Break's ink line under it, */
#define INK_FROM     3.f        /* for liquid higher than this: a puddle's thick front is not, and would look hollow */
#define FEATHER      .4f        /* the soft edge over the surface line */
#define MOLTEN_EDGE  14.f       /* how wide the front between liquid and molten is */

enum { ACTIVE = 14, CALM = 6, COLS = ACTIVE + 1 };     /* spans across a moving cell and across a full one */
#define TAU 6.2831853f

typedef struct {
    const HudMeter* m;
    HudCells c;
    int into;                   /* the cell the stream runs into, -1 at rest */
} Pen;

typedef struct {
    int n;
    float u[COLS], high[COLS];  /* columns, and the liquid's height at each */
} Surface;

typedef struct {
    unsigned line, light, mid, low, deep;   /* the surface line, under it, the body, its lower half, the floor */
} Tone;

/* Azure, teal, green, gold, orange, and the red heat the fire starts from */
static const Tone levels[6] = {
    { 0xe8f8ff, 0x7fd0ff, 0x1c86ff, 0x0d5cf0, 0x0838b8 },
    { 0xe8fffa, 0x8cfff0, 0x0fdccb, 0x04a9b4, 0x046f8c },
    { 0xf2ffe0, 0xb8ff70, 0x3ade2c, 0x16b02c, 0x067530 },
    { 0xffffec, 0xfff070, 0xffc808, 0xf09c00, 0xb46600 },
    { 0xfff4e0, 0xffc870, 0xff8a10, 0xf26000, 0xb83c00 },
    { 0xfff0d8, 0xffbe50, 0xff6410, 0xec3c04, 0xac1c04 },
};
/* Phoenix Force and Psycho Power, first and last: nearly white over a strong deep tone, which no level of the liquid has.
   Between them the light sinks to red heat and comes back through magenta, since pale orange blended into pale purple is
   salmon. */
enum { HEATS = 5 };
static const Tone molten[HEATS] = {
    { 0xffffff, 0xfffff0, 0xffea80, 0xff5806, 0xb81400 },
    { 0xfffff0, 0xffc040, 0xff6c10, 0xf02c04, 0xa40c04 },
    { 0xffe8d8, 0xff5a38, 0xff2030, 0xd40838, 0x84002c },
    { 0xffe8ff, 0xff54d0, 0xe81cb4, 0xa808b4, 0x5c0078 },
    { 0xffffff, 0xfff4ff, 0xf6bcff, 0xa41cf0, 0x4c08a4 },
};

static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float smooth(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
static float wave(float turns) { return sinf(TAU * turns); }

static unsigned fade(unsigned c, float alpha) {
    return (unsigned)(255 * clamp01(alpha) + .5f) << 24 | (c & 0xffffff);
}

static float amount(float points, int cell) {
    float a = points - CELL_POINTS * cell;
    return a < 0 ? 0 : a > CELL_POINTS ? CELL_POINTS : a;
}

static RD_VTX spot(const Pen* p, int cell, float u, float d, unsigned c) {
    float x = p->c.x + cell * (p->c.w + p->c.gap) + u + p->c.slant * d / p->c.h;
    return (RD_VTX){ hud_mirror(p->m->side, x), p->c.y + d, .02f, 0, 0, c, 0 };
}

/* In a cell. What reaches a wall, the floor or the top goes on under the frame. */
static RD_VTX at(const Pen* p, int cell, float u, float d, unsigned c) {
    u += u <= 0 ? -LAP : u >= p->c.w ? LAP : 0;
    d += d <= 0 ? -LAP : d >= p->c.h ? LAP : 0;
    return spot(p, cell, u, d, c);
}

static void quad(const Pen* p, int cell, float u0, float d0, float u1, float d1, unsigned top, unsigned bottom) {
    RD_VTX v[4] = { at(p, cell, u0, d0, top), at(p, cell, u1, d0, top), at(p, cell, u0, d1, bottom), at(p, cell, u1, d1, bottom) };
    hud_strip(NULL, HUD_OVER, v, 4);
}

/* A drop or a bubble, kept inside its cell */
static void bead(const Pen* p, int cell, float u, float d, float r, unsigned c) {
    float top = fmaxf(0, d - r), bottom = fminf(p->c.h, d + r), l = fmaxf(0, u - r), right = fminf(p->c.w, u + r);
    if (bottom <= top || right <= l) return;
    RD_VTX v[4] = { at(p, cell, u, top, c), at(p, cell, l, d, c), at(p, cell, right, d, c), at(p, cell, u, bottom, c) };
    hud_strip(NULL, HUD_OVER, v, 4);
}

/* ---- colour ---- */

static Tone mix(Tone a, Tone b, float t) {
    return (Tone){ hud_blend(a.line, b.line, t), hud_blend(a.light, b.light, t), hud_blend(a.mid, b.mid, t),
                   hud_blend(a.low, b.low, t), hud_blend(a.deep, b.deep, t) };
}

/* The whole body has the level's colour */
static Tone body_tone(const Pen* p) {
    float level = clamp01(p->m->level / 5) * 5;
    int whole = level >= 5 ? 5 : (int)level;
    Tone t = whole == 5 ? levels[5] : mix(levels[whole], levels[whole + 1], smooth(level - whole));
    if (p->m->style == HUD_JAZZ) t.line = hud_blend(t.line, 0xffe9b4, .6f), t.light = hud_blend(t.light, 0xffe2a0, .22f);
    return t;
}

static Tone molten_tone(float psycho) {
    float at = clamp01(psycho) * (HEATS - 1);
    int i = at < HEATS - 1 ? (int)at : HEATS - 2;
    return mix(molten[i], molten[i + 1], at - i);
}

/* How molten a column is: all of it behind the fire's front, while the fire burns */
static float lit_at(const Pen* p, float x) {
    float bar = 5 * p->c.w + 4 * p->c.gap;
    return p->m->burn * smooth((p->m->caught * (bar + MOLTEN_EDGE) - x) / MOLTEN_EDGE);
}

/* At one column: light that wanders through the body, and the molten part */
static Tone tone_at(const Pen* p, Tone t, int cell, float u) {
    float x = cell * (p->c.w + p->c.gap) + u, tick = p->m->tick, lit = lit_at(p, x);
    if (lit > 0) {
        float heat = .5f + .3f * wave(x / 31 - tick / 83) + .2f * wave(x / 13.7f + tick / 47);
        Tone hot = molten_tone(p->m->psycho * lit);     /* purple catches and dies by way of red, too */
        if (p->m->style != HUD_PANEL) {
            hot.mid = hud_blend(hot.mid, hot.light, .75f * smooth(heat));
            hot.low = hud_blend(hot.low, hot.mid, .35f * smooth(heat));
        }
        t = mix(t, hot, lit);
    } else if (p->m->style != HUD_PANEL) {
        float glint = clamp01(wave(x / 37 - tick / 170) * .6f + wave(x / 21 + tick / 230) * .4f);
        t.mid = hud_blend(t.mid, t.light, .38f * glint);
        t.low = hud_blend(t.low, t.mid, .45f * glint);
    }
    return t;
}

/* ---- the surface ---- */

/* The ticks since the stream's head came down on this many points (below 0: it is still in the air) */
static float landed(const Pen* p, float points) {
    return p->m->fall - sqrtf(HUD_FALL * (1 - points / CELL_POINTS));
}

/* The swell at u, without its mean: long slow waves at rest, a slosh and rings from the landing while it pours */
static float swell(const Pen* p, float u, float pour) {
    float t = p->m->tick, still = .34f * wave(u / 27 - t / 97) + .22f * wave(u / 15.5f + t / 71);
    float slosh = .5f * cosf(TAU / 2 * u / p->c.w) * wave(t / 41);
    float rings = .52f * expf(-u / 15) * wave(u / 9.5f - t / 17);
    return still + pour * (slosh + rings);
}

/* The puddle's outline, s back from its front: a round nose a little thicker than what follows it */
static float puddle(float s, float lip) {
    if (s <= 0) return 0;
    float back = 1 - s / LIP_ROUND, nose = s < LIP_ROUND ? sqrtf(1 - back * back) : 1;
    return nose * (1 + lip * (1 - smooth((s - LIP_ROUND) / (LIP_TAIL - LIP_ROUND))));
}

/* The still surface for one "reach": how far the puddle's front has come, and past the right wall how far the level is
   up. Returns its area. Columns are closer together at both ends, where the nose and the wet walls are. */
static float shape(const Pen* p, Surface* s, float reach, float room) {
    float w = p->c.w, thick = PUDDLE * p->c.h, end = fminf(reach, w), area = 0;
    float rise = fmaxf(0, reach - w - LIP_TAIL);
    s->n = ACTIVE;
    for (int i = 0; i <= ACTIVE; i++) {
        float t = (float)i / ACTIVE, u = end * (t - .1f * wave(t));
        float wet = .75f * (expf(-u / 1.2f) + expf(-(w - u) / 1.2f));
        float base = puddle(reach - u, LIP), high = base * thick + rise + wet * room * fminf(1, base);
        s->u[i] = u;
        s->high[i] = high < 0 ? 0 : high > p->c.h ? p->c.h : high;
        if (i) area += (s->high[i] + s->high[i - 1]) * .5f * (u - s->u[i - 1]);
    }
    return area;
}

/* Waves on it, which take nothing from the amount: their mean comes off again. A puddle's front stays where it is, so
   that no wave and no new stream draws back water that lies there. */
static void stir(const Pen* p, Surface* s, float room, float pour) {
    float wave_at[COLS], part[COLS], sum = 0, all = 0;
    for (int i = 0; i <= s->n; i++) {
        float wide = s->u[i < s->n ? i + 1 : i] - s->u[i ? i - 1 : 0];
        part[i] = fminf(1, s->high[i] / (PUDDLE * p->c.h)), wave_at[i] = swell(p, s->u[i], pour);
        sum += wave_at[i] * part[i] * wide, all += part[i] * wide;
    }
    for (int i = 0; i <= s->n && all > 0; i++)
        s->high[i] = fmaxf(0, fminf(p->c.h, s->high[i] + (wave_at[i] - sum / all) * part[i] * room));
}

/* The surface that holds exactly this many points. The reach is searched for, since the columns and the wet walls count
   towards the area too. */
static void settle(const Pen* p, Surface* s, float points, float pour) {
    float w = p->c.w, h = p->c.h, mean = h * points / CELL_POINTS;
    if (points <= 0 || points >= CELL_POINTS) {
        s->n = points > 0 ? CALM : 0;
        for (int i = 0; i <= s->n; i++) s->u[i] = w * i / CALM, s->high[i] = points > 0 ? h : 0;
        return;
    }
    float room = smooth(mean / (2 * SWELL_ROOM)) * smooth((h - mean) / (2 * SWELL_ROOM));
    float lo = 0, hi = w + LIP_TAIL + h + 2;
    for (int i = 0; i < 20; i++) {
        float reach = (lo + hi) / 2;
        if (shape(p, s, reach, room) < mean * w) lo = reach;
        else hi = reach;
    }
    shape(p, s, hi, room);
    stir(p, s, room, pour);
}

static float height_at(const Surface* s, float u) {
    for (int i = 1; i <= s->n; i++) {
        if (u > s->u[i]) continue;
        float span = s->u[i] - s->u[i - 1];
        return span > 0 ? s->high[i - 1] + (s->high[i] - s->high[i - 1]) * (u - s->u[i - 1]) / span : s->high[i];
    }
    return 0;
}

static float landing(float points) { return LANDING * (.35f + .65f * smooth(points / DEEP)); }

/* ---- the parts, back to front ---- */

static void glass(const Pen* p, int cell) {
    /* After Hours' is the thickest and leans to violet: a yellow hyper background would turn a brown one olive */
    static const unsigned tint[HUD_STYLE_COUNT] = { 0, 0x0a1430, 0x14102c, 0x1e0c1a };
    static const unsigned rim[HUD_STYLE_COUNT] = { 0, 0xa8d0ff, 0xffffff, 0xffd890 };
    unsigned c = tint[p->m->style], light = rim[p->m->style];
    float w = p->c.w, h = p->c.h;
    if (p->m->style == HUD_PANEL) {
        quad(p, cell, 0, 0, w, h, fade(c, .84f), fade(c, .84f));
        quad(p, cell, 0, h - 1.5f, w, h, fade(0, .45f), fade(0, .45f));
        return;
    }
    int jazz = p->m->style == HUD_JAZZ;
    quad(p, cell, 0, 0, w, h - 2, fade(hud_blend(c, light, jazz ? .1f : .16f), jazz ? .88f : .74f), fade(c, jazz ? .92f : .82f));
    quad(p, cell, 0, h - 2, w, h, fade(0, .72f), fade(0, .86f));
    quad(p, cell, 0, 0, w, .8f, fade(light, .34f), fade(light, .16f));
}

/* What was spent, from the liquid's surface up to where it stood. It flashes at first: a small spend is only a few
   pixels high. */
static void ghost(const Pen* p, int cell, const Surface* liquid) {
    int panel = p->m->style == HUD_PANEL;
    float flash = smooth(p->m->spent * 2.2f), alpha = .72f + .24f * flash;
    unsigned upper = fade(hud_blend(panel ? 0xc80a3c : 0xd8143f, 0xff4664, flash), alpha);
    unsigned lower = fade(hud_blend(panel ? 0xc80a3c : 0xa40a34, panel ? 0xff4664 : 0xf01c44, flash), alpha);
    unsigned edge_line = fade(hud_blend(0xff7a92, 0xffe6ec, flash), .85f + .15f * flash);
    Surface s;
    RD_VTX body[2 * COLS], line[2 * COLS];
    settle(p, &s, amount(p->m->trail, cell), 0);
    if (!s.n) return;
    for (int i = 0; i <= s.n; i++) {
        float top = p->c.h - s.high[i], under = p->c.h - height_at(liquid, s.u[i]);
        float bottom = fminf(p->c.h, fmaxf(top, under)), edge = fminf(bottom, top + .8f + .3f * flash);
        body[2 * i] = at(p, cell, s.u[i], edge, upper);
        body[2 * i + 1] = at(p, cell, s.u[i], bottom, lower);
        line[2 * i] = at(p, cell, s.u[i], top, edge_line);
        line[2 * i + 1] = at(p, cell, s.u[i], edge, edge_line);
    }
    hud_strip(NULL, HUD_OVER, body, 2 * s.n + 2);
    hud_strip(NULL, HUD_OVER, line, 2 * s.n + 2);
}

/* The liquid in rows: the soft edge, the surface line, the light under it, the body, its lower half. The step
   between the last two is a slow wave of its own, which keeps even a full cell looking wet; molten, the deep tone
   comes up higher. */
static void liquid(const Pen* p, int cell, const Surface* s, Tone base) {
    int panel = p->m->style == HUD_PANEL, full = s->high[0] >= p->c.h && s->high[s->n] >= p->c.h && s->n == CALM;
    float h = p->c.h, t = p->m->tick;
    RD_VTX v[5][2 * COLS];
    for (int i = 0; i <= s->n; i++) {
        float u = s->u[i], high = s->high[i], thin = fminf(1, high / 5.5f), x = cell * (p->c.w + p->c.gap) + u;
        Tone c = tone_at(p, base, cell, u);
        float top = h - high, line = top + LINE * fminf(1, high / 2.4f), ink = panel ? INK * fminf(clamp01((high - INK_FROM) / 2), top / 1.5f) : 0;
        float glow = line + ink + (panel ? 1.9f : 2.5f) * thin, step = h * (.64f - .12f * lit_at(p, x)) + .8f * wave(x / 33 + t / 113) + .5f * wave(x / 19 - t / 151);
        step = fminf(h, fmaxf(glow, step));
        /* each row's top, bottom and the colours there */
        float d[5][2] = { { fmaxf(0, top - FEATHER), top }, { top, line }, { line + ink, glow }, { glow, step }, { step, h } };
        unsigned a[5] = { fade(c.line, 0), fade(c.line, 1), fade(c.light, LIQUID), fade(c.mid, LIQUID), fade(c.low, LIQUID) };
        unsigned b[5] = { fade(c.line, 1), fade(hud_blend(c.line, c.light, .25f), 1), fade(c.mid, LIQUID), fade(c.mid, LIQUID), fade(c.deep, LIQUID) };
        if (panel) {        /* flat tones, and ink under the surface line in place of the soft edge over it */
            d[0][0] = line, d[0][1] = line + ink;
            a[0] = b[0] = fade(0x0c0a1c, 1);
            b[1] = a[1], a[2] = b[2], b[4] = a[4];
        }
        for (int row = 0; row < 5; row++) {
            v[row][2 * i] = at(p, cell, u, d[row][0], a[row]);
            v[row][2 * i + 1] = at(p, cell, u, d[row][1], b[row]);
        }
    }
    for (int row = full ? 1 : 0; row < 5; row++) hud_strip(NULL, HUD_OVER, v[row], 2 * s->n + 2);
}

/* Bubbles rise from the floor and are gone at the surface; each climb takes a new place from the clock */
static void bubbles(const Pen* p, int cell, const Surface* s, Tone c) {
    int jazz = p->m->style == HUD_JAZZ, count = jazz ? 3 : 1;
    for (int i = 0; i < count; i++) {
        int period = (jazz ? 74 : 118) + 13 * i + 7 * cell, clock = p->m->tick + 47 * i + 31 * cell;
        unsigned place = ((unsigned)(clock / period) * 15 + (unsigned)(cell * 3 + i)) * 2654435761u;
        float t = (float)(clock % period) / period, u = 4 + (p->c.w - 8) * ((place >> 22) / 1023.f);
        float high = height_at(s, u) - 2.2f, r = jazz ? .55f : .85f;
        if (high < 2) continue;
        bead(p, cell, u + .6f * wave(t * 2.5f), p->c.h - 1 - (high - 1) * t, r * (.7f + .3f * t),
             fade(c.line, .8f * smooth(t * 6) * smooth((1 - t) * 8)));
    }
}

/* Liquid crossing the gap at a cell's left, as far as `across`, over the frame. It overlaps the liquid on both sides,
   so the soft edges of the frame's windows show no line there. */
static void crossing(const Pen* p, int cell, float across, Tone base) {
    float gap = cell ? p->c.gap : INLET, thick = STREAM * smooth(p->m->pour / .4f);
    Tone c = tone_at(p, base, cell, 0);
    if (across <= 0 || thick < .2f) return;
    unsigned line = c.line, ends[2] = { fade(line, cell ? 1 : 0), fade(c.mid, cell ? 1 : 0) };
    float from = -gap - LAP, u = -gap + (gap + LAP) * across, edge = thick * .42f;
    RD_VTX a[4] = { spot(p, cell, from, 0, ends[0]), spot(p, cell, u, 0, fade(line, 1)),
                    spot(p, cell, from, edge, ends[0]), spot(p, cell, u, edge, fade(line, 1)) };
    RD_VTX b[4] = { spot(p, cell, from, edge, ends[1]), spot(p, cell, u, edge, fade(c.mid, 1)),
                    spot(p, cell, from, thick, ends[1]), spot(p, cell, u, thick * (across < 1 ? .7f : 1), fade(c.mid, 1)) };
    hud_strip(NULL, HUD_OVER, a, 4);
    hud_strip(NULL, HUD_OVER, b, 4);
}

/* The stream into the cell being filled: off the divider's top, over in a curve and down to the surface. Its bright
   side is the outer one, which carries the full cell's surface line on. */
static void stream(const Pen* p, int cell, const Surface* s, float points, Tone base) {
    enum { STEPS = 7 };
    float thick = STREAM * smooth(p->m->pour / .4f), reach = landing(points), land = p->c.h - height_at(s, reach);
    float head = fminf(fminf(p->c.h, land + .4f), p->c.h * p->m->fall * p->m->fall / HUD_FALL + thick);
    Tone c = tone_at(p, base, cell, 0);
    RD_VTX out[2 * STEPS + 2], in[2 * STEPS + 2];
    if (thick < .2f || head <= thick) return;
    for (int i = 0; i <= STEPS; i++) {
        float t = (float)i / STEPS, down = t * t * .4f + t * .6f;
        /* the outer edge starts at the top of the glass and the inner at the foot of the crossing */
        float outer = head * down, inner = thick + (head - thick) * down;
        float arc = reach * sqrtf(outer / p->c.h), wide = thick * (1 - .3f * t) * sqrtf(t);
        wide += .3f * p->m->pour * t * wave(outer / 7 - p->m->tick / 9.f);
        float right = fmaxf(0, arc + wide * .5f), left = fmaxf(0, right - fmaxf(.3f, wide)), bright = right - (right - left) * .42f;
        float mid = outer + (inner - outer) * .42f;
        unsigned line = fade(c.line, 1), body = fade(c.mid, 1);
        out[2 * i] = at(p, cell, right, outer, line), out[2 * i + 1] = at(p, cell, bright, mid, line);
        in[2 * i] = at(p, cell, bright, mid, body), in[2 * i + 1] = at(p, cell, left, inner, fade(c.low, 1));
    }
    hud_strip(NULL, HUD_OVER, in, 2 * STEPS + 2);
    hud_strip(NULL, HUD_OVER, out, 2 * STEPS + 2);
}

/* Where the stream lands: a low mound of foam and drops thrown up from it */
static void splash(const Pen* p, int cell, const Surface* s, float points, Tone c) {
    float since = landed(p, points);
    float strength = smooth(p->m->pour / .5f) * smooth(since / 6) * smooth(points / 10) * smooth((CELL_POINTS - points) / 14);
    float hit = landing(points), top = p->c.h - height_at(s, hit), t = p->m->tick;
    if (strength <= 0) return;
    RD_VTX v[10];
    for (int i = 0; i < 5; i++) {
        float a = i / 4.f, u = fminf(fmaxf(0, hit + 4.2f * strength * (2 * a - 1)), s->u[s->n] - LIP_ROUND), dome = 1 - (2 * a - 1) * (2 * a - 1);
        float lift = strength * dome * (1.5f + .5f * wave(t / 11 + a * 1.7f)), surface = p->c.h - height_at(s, u);
        v[2 * i] = at(p, cell, u, fmaxf(0, surface - lift), fade(c.line, 1));
        v[2 * i + 1] = at(p, cell, u, fminf(p->c.h, surface + .9f * dome), fade(c.line, 1));
    }
    hud_strip(NULL, HUD_OVER, v, 10);
    for (int i = 0; i < 3; i++) {
        int clock = p->m->tick + 8 * i, period = 23;
        if (clock % period > since) continue;       /* thrown before the stream was there to throw it */
        float a = (float)(clock % period) / period, throw = 4 + 3 * ((clock / period * 5 + i * 3) % 4);
        float lift = fminf(top - 1, 4.5f + i) * 4 * a * (1 - a);
        if (lift > .5f) bead(p, cell, hit + 1.5f + throw * a, top - lift, 1.05f * strength * (1 - .4f * a), fade(c.line, 1));
    }
}

/* Light on the outside of the glass: strong over liquid, faint over an empty cell so that it is no water line */
static void gloss(const Pen* p, int cell, float filled) {
    float w = p->c.w, h = p->c.h;
    if (p->m->style == HUD_PANEL) {
        quad(p, cell, w - 5, 1.6f, w - 3.2f, h * .55f, fade(0xffffff, .1f + .75f * filled), fade(0xffffff, .1f + .75f * filled));
        return;
    }
    unsigned c = p->m->style == HUD_JAZZ ? 0xffeccc : 0xffffff;
    quad(p, cell, 0, h * .14f, w, h * .46f, fade(c, .07f + .09f * filled), fade(c, .02f));
    quad(p, cell, 0, 0, .8f, h, fade(c, .4f), fade(c, .1f));
    quad(p, cell, w - .8f, 0, w, h, fade(c, .22f), fade(c, .05f));
}

void hud_meter_draw(const HudMeter* m, int over) {
    int filling = m->shown >= 5 * CELL_POINTS ? 5 : m->shown > 0 ? (int)(m->shown / CELL_POINTS) : 0;
    /* a pour that ends as a cell is full thins out over that one: nothing falls into the next */
    int into = m->pour <= 0 ? -1 : m->points > m->shown || m->shown > CELL_POINTS * filling ? filling : filling - 1;
    Pen p = { m, hud_cells[m->style], into };
    Tone base = body_tone(&p);
    for (int i = 0; i < 5; i++) {
        float a = amount(m->shown, i);
        if (over) {
            if (i <= p.into) crossing(&p, i, 1, base);
            else if (p.into >= 0 && i == p.into + 1 && m->points > CELL_POINTS * i)
                crossing(&p, i, smooth((amount(m->shown, p.into) - CELL_POINTS + SPILL) / SPILL), base);
            continue;
        }
        Surface s;
        settle(&p, &s, a, i == p.into ? m->pour * smooth(landed(&p, a) / 8) : 0);
        glass(&p, i);
        if (m->trail > m->points && amount(m->trail, i) > a) ghost(&p, i, &s);
        if (i == p.into) stream(&p, i, &s, a, base);
        if (s.n) {
            liquid(&p, i, &s, base);
            bubbles(&p, i, &s, tone_at(&p, base, i, p.c.w / 2));
        }
        if (i == p.into) splash(&p, i, &s, a, tone_at(&p, base, i, LANDING));
        gloss(&p, i, smooth(a / CELL_POINTS));
    }
}
