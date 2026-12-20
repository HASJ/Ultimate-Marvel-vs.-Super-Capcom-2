/* The PC fight HUD. The atlas contains the surrounds, lettering, digits and trim.
   The game supplies the portraits, fighter IDs, position and live resources.
   All coordinates are in the game's 640 by 480 front plane. */
#include <math.h>
#include <string.h>
#include "fight_hud.h"
#include "naomi_host.h"
#include "nl_port.h"
#include "../ext/libchdr/deps/miniz-3.1.2/miniz.h"

static const unsigned char packed[] = {
#include "fight_hud_bytes.inc"
};
static uint16_t pixels[512][1024];
static RD_TEXTURE art = { .width = 1024, .height = 512, .format = RD_ARGB4444, .texels = pixels };

int host_hud_styles(FightHud* hud) {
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
    if (any && !art.serial) {
        if (tinfl_decompress_mem_to_mem(pixels, sizeof pixels, packed, sizeof packed, 0) != sizeof pixels) return 0;
        art.serial = 1;
    }
    return any && !rd_discard;
}

#define WHITE 0xffffffffu
#define EMPTY 0xff21152fu
#define COST  0xffff494cu

typedef struct {
    int side, style;
    float alpha, light;
} Brush;

static float mirror(int side, float x) {
    return side ? 640 - x : x;
}

static unsigned blend(unsigned a, unsigned b, float t) {
    unsigned out = 0xff000000;
    if (t <= 0) return a;
    if (t >= 1) return b;
    for (int k = 0; k < 24; k += 8) {
        int from = (a >> k) & 255, to = (b >> k) & 255;
        out |= (unsigned)(from + (to - from) * t + 0.5f) << k;
    }
    return out;
}

static unsigned shade(Brush b, unsigned c) {
    return ((unsigned)(255 * b.alpha) << 24) | (blend(0xff000000, c, b.light) & 0xffffff);
}

static void strip(const RD_TEXTURE* tex, RD_VTX* v, int n) {
    RD_STATE state = { .list = RD_TRANS, .depth = RD_GREATER, .src = RD_SRC_ALPHA, .dst = RD_INV_SRC_ALPHA,
                       .shading = RD_MODULATE_ALPHA, .use_alpha = 1, .tex_alpha = 1, .fog = RD_FOG_NONE,
                       .uv_mode = 3, .origin = RD_FRONT, .tex = tex };
    rd_strip(&state, v, n);
}

/* Positive widths run towards the middle from either player. Keep text upright. */
static void quad(Brush b, float x, float y, float w, float h, float skew, unsigned top, unsigned bottom,
                 const RD_TEXTURE* tex, float u, float v, float du, float dv) {
    if (w <= 0 || h <= 0) return;
    float l = mirror(b.side, x), r = mirror(b.side, x + w);
    float offset = b.side ? -skew : skew;
    unsigned a = shade(b, top), z = shade(b, bottom);
    RD_VTX p[] = {
        { l, y, .02f, u, v, a, 0 }, { r, y, .02f, u + du, v, a, 0 },
        { l + offset, y + h, .02f, u, v + dv, z, 0 }, { r + offset, y + h, .02f, u + du, v + dv, z, 0 }
    };
    strip(tex, p, 4);
}

static void box(Brush b, float x, float y, float w, float h, float skew, unsigned top, unsigned bottom) {
    quad(b, x, y, w, h, skew, top, bottom, NULL, 0, 0, 0, 0);
}

static void tile(Brush b, float x, float y, float w, float h, int u, int v, int tw, int th,
                 int upright, unsigned tint) {
    int flip = b.side && upright;
    quad(b, x, y, w, h, 0, tint, tint, &art, (u + (flip ? tw : 0)) / 1024.f,
         ((b.style - 1) * 168 + v) / 512.f, (flip ? -tw : tw) / 1024.f, th / 512.f);
}

void host_hud_clock(int style, int seconds) {
    Brush b = { 0, style, 1, 1 };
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

static float part(float points, int slot) {
    float n = points - 144 * slot;
    return n <= 0 ? 0 : n >= 144 ? 1 : n / 144.f;
}

void host_hud_meter(int style, int side, int points, float trail) {
    Brush b = { side, style, 1, 1 };
    int panel = style == HUD_PANEL, jazz = style == HUD_JAZZ;
    float x = panel ? 60 : 54, y = 448, w = jazz ? 35 : 38, slant = panel ? -5 : 0;
    unsigned top = jazz ? 0xffffea91 : 0xffa4ffff;
    unsigned bottom = jazz ? 0xffff9435 : panel ? 0xff00cafa : 0xff0071ef;
    unsigned tint = panel ? (side ? 0xffff4662 : 0xff46a2ff) : WHITE;
    tile(b, 0, 423, 300, 56, 0, 100, 300, 56, 0, tint);
    box(b, x-2, y-1, 5*(w+2)+1, 13, slant, 0xff080918, 0xff080918);
    for (int i = 0; i < 5; ++i) {
        float dx = x + i * (w + 2), fill = w * part(points, i);
        box(b, dx, y, w, 11, slant, 0xff443954, 0xff302641);
        box(b, dx, y, w * part(trail, i), 11, slant, 0xffffae83, COST);
        box(b, dx, y, fill, 11, slant, top, bottom);
        if (fill >= 2) box(b, dx, y, fill, 1, 0, WHITE, WHITE);
    }
    tile(b, 14, jazz ? 423 : 427, 36, 50, 400 + 36 * (points / 144), 56, 36, 50, 1, WHITE);
    tile(b, 55, 458, 68, 15, 644, 92, 68, 15, 1, WHITE);
}

static const RD_TEXTURE* texture(int index) {
    if ((unsigned)index >= NL_MAX_TEX || !nl_tex[index].loaded) return NULL;
    nl_tex_use(&nl_tex[index]);
    return &nl_tex[index].tex;
}

/* Both sides read the same bottom-up portrait with their outside edge first. */
static void identity(Brush b, const HudLife* f, float y, int bench) {
    const RD_TEXTURE *pic = texture(f->portrait);
    int jazz = b.style == HUD_JAZZ, panel = b.style == HUD_PANEL;
    float cx = bench ? (jazz ? 30 : panel ? 31 : 34) : (jazz ? 31 : 30);
    float cy = y + (bench ? (jazz ? 7 : 9) : (jazz ? 32 : 34));
    float r = bench ? 9 : (panel ? 17 : jazz ? 18 : 16);
    if (pic) {
        int slices = jazz ? 16 : 1;
        RD_VTX v[34];
        for (int i = 0; i <= slices; ++i) {
            float t = 2.f * i / slices - 1;
            float edge = jazz ? sqrtf(1 - t * t) : 1;
            for (int j = 0; j < 2; ++j) {
                float dx = (j ? edge : -edge);
                v[2*i+j] = (RD_VTX){mirror(b.side, cx + r * (dx - (panel ? t * .2f : 0))),
                    cy + r*t, .02f, .5f - dx * .482f, .5f - t * .482f, shade(b, WHITE), 0};
            }
        }
        strip(pic, v, 2 * (slices + 1));
    }
    if ((unsigned)f->fighter < 59) {
        int id = f->fighter;
        Brush names = b;
        names.style = id / 24 + 1;
        tile(names, bench ? 46 : 53, y + (bench ? (jazz ? 8 : 10) : 39),
             bench ? 84 : 104, bench ? 10 : 14,
             304 + id % 6 * 120, 110 + id % 24 / 6 * 14, 120, 14, 1, jazz ? 0xfffff4d9 : WHITE);
    }
    if (bench && (unsigned)f->assist < 3)
        tile(b, 131, y + (jazz ? 5 : 8), 17, 13, 640 + 22*f->assist, 64, 22, 17, 1, WHITE);
    if (f->waiting) tile(b, cx - r, cy - r, 2*r, 2*r, 735, 54, 26, 28, 1, WHITE);
}

/* Reuse the game's drop samples, including a frozen, partially spread drop
   on an early tag. Outside the transition a two-column gradient suffices. */
static void health(Brush b, const HudLife* f, float x, float y, float w, float h) {
    float hp = w * f->health / f->max_health;
    float red = w * f->recoverable / f->max_health;
    int jazz = b.style == HUD_JAZZ;
    int rows = f->bloom ? 6 : 1, cols = f->bloom ? 64 : 1;
    box(b, x, y, w, h, 0, EMPTY, EMPTY);
    box(b, x + w - red, y, red, h, 0, 0xffff5362, 0xffcb1037);
    if (hp <= 0) return;
    x += w - hp;
    for (int j = 0; j < rows; ++j) {
        RD_VTX v[130];
        for (int i = 0; i <= cols; ++i) {
            float t = (float)i / cols;
            unsigned base = jazz ? blend(0xff00a29d, 0xffcaffcf, t)
                                 : blend(0xffffb511, 0xfffffa79, t);
            for (int k = 0; k < 2; ++k) {
                int weight = f->bloom ? f->bloom[j+k][cols-i] : f->strength;
                unsigned c = blend(base, f->paint, weight / 32.f);
                v[2*i+k] = (RD_VTX){mirror(b.side, x + t*hp), y + h*(j+k)/rows, .02f,
                                     0, 0, shade(b, c), 0};
            }
        }
        strip(NULL, v, 2 * (cols + 1));
    }
    if (b.style == HUD_PANEL) {
        tile(b, x, y, hp, h, 800, 8, (int)hp, (int)h, 0, WHITE);
    } else {
        b.alpha *= .43f;
        box(b, x, y, hp, 1, 0, WHITE, WHITE);
    }
}

void host_hud_life(const HudLife* f) {
    Brush b = { f->side, f->style, f->opacity, f->brightness };
    int bench = f->slot != 0, panel = f->style == HUD_PANEL, jazz = f->style == HUD_JAZZ;
    float pitch = jazz ? 19 : panel ? 23 : 21;
    float y0 = f->old_slot ? 55 + pitch * (f->old_slot - 1) : 0;
    float y1 = bench ? 55 + pitch * (f->slot - 1) : 0;
    float y = roundf(y0 + (y1 - y0) * f->move);
    unsigned frame = WHITE;
    if (f->spread > 5)
        frame = blend(WHITE, f->paint, (f->spread - 5) * f->strength / (27.f * 32));
    if (bench) {
        tile(b, 0, y - 6, 230, 32, 0, jazz ? 68 : 66, 230, 32, 0, frame);
        health(b, f, jazz ? 42 : panel ? 44 : 47, y + (jazz ? 2 : 3),
               jazz ? 162 : panel ? 166 : 165, jazz ? 6 : 7);
    } else {
        tile(b, 0, y, 302, 64, 0, 0, 302, 64, 0, frame);
        health(b, f, jazz ? 51 : panel ? 48 : 49, y + (jazz ? 22 : panel ? 19 : 23),
               jazz ? 213 : panel ? 225 : 231, jazz ? 13 : panel ? 16 : 15);
    }
    identity(b, f, y, bench);
}
