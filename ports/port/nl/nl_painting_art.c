/*
 * nl_painting_art.c  The fighters' pictures made, by a thread (nl_painting.c)
 *
 * A packed map (tools/c's paint_pack) is unpacked, coloured at its own size, scaled, laid over its backdrop and dithered to
 * 16 bits, with its smaller levels. The faces come from the calm painting; the others from the shouting drawing, or from
 * the painting too for a fighter without one.
 *
 * With the parts of the port that keep their memory when the game starts again (mvc2_sys in ports/CMakeLists.txt): the
 * thread may be at work then, and the pictures stay right.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../env/host_env.h"
#include "naomi_host.h"
#include "nl_painting_art.h"
#include "rd_sys.h"
#include "../ext/libchdr/deps/miniz-3.1.2/miniz.h"

#define LEVELS 5            /* the smaller levels */
#define EVEN 14             /* the filters' bits */

/* The sizes made: the drawing's own detail at least, in powers of two for OpenGL 1. frame: which of the file's. half: how
   much of its width a model gives the texture's first half (obj_dm00's 108 is 71.05 units wide there and 78.16 in the
   other half), so that a drawing keeps its shape on it */
static const struct {
    int w, h, frame;
    float half;
} size_of[TURNED] = { [SMALL] = { 1024, 1024, 1, 0.5f }, [FACE_ALPHA ... FACE_GAMMA] = { 256, 256, 2, 0.5f },
                      [LARGE] = { 1024, 2048, 0, 0.4762f } };

/* a packed file (paint_pack.c): where its frames, its colours and its map are */
#define FRAMES_AT 24
#define COLOURS_AT 72
#define MAP_AT 584
#define COLOUR_FIXED 0x8000     /* a colour's number is itself a colour, or a section's number */
#define COLOUR_SECTION 0x4000

PICTURE nl_pictures[PICTURES];
int nl_painting_on, nl_painting_bars;
static char folder[1024];
static int running;                 /* the thread */

typedef struct {
    int w, h;
    uint8_t* rgb;
} GLOW;

/* behind the hyper's picture and the small one, and in the life bars the flat colours of the game's own (part 0 of
   PLxx_FAC.BIN), which tell the assist type */
static uint8_t flat[3][3] = { { 255, 0, 0 }, { 0, 211, 0 }, { 8, 8, 255 } };
static GLOW glow[2], flats[3] = { { 1, 1, flat[0] }, { 1, 1, flat[1] }, { 1, 1, flat[2] } };
static int glow_tried;
static uint32_t serial;

static uint32_t rd32(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float rd_float(const uint8_t* p) {
    uint32_t v = rd32(p);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

/* a file whole, an empty one too: NULL when it is not there */
static uint8_t* read_file(const char* name, size_t* n) {
    char path[1200];
    FILE* f;
    uint8_t* b = NULL;
    long size;
    snprintf(path, sizeof path, "%s/%s", folder, name);
    f = fopen(path, "rb");
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (b = malloc((size_t)size + 1)) != NULL) {
        *n = fread(b, 1, (size_t)size, f);
    }
    fclose(f);
    return b;
}

/* a zlib stream after its size, of n bytes unpacked; *at is moved past it */
static uint8_t* unpacked(const uint8_t* b, size_t size, size_t* at, size_t n) {
    uint32_t m;
    uint8_t* out;
    if (size < *at + 4 || (m = rd32(b + *at)) > size - *at - 4 || (out = malloc(n)) == NULL) {
        return NULL;
    }
    if (tinfl_decompress_mem_to_mem(out, n, b + *at + 4, m, TINFL_FLAG_PARSE_ZLIB_HEADER) != n) {
        free(out);
        return NULL;
    }
    *at += 4 + (size_t)m;
    return out;
}

static void glow_load(void) {
    size_t n = 0, at = 4;
    uint8_t* b = read_file("GLOW.PNT", &n);
    int k;
    glow_tried = 1;
    for (k = 0; k < 2 && b != NULL && n > 12 && memcmp(b, "PNG1", 4) == 0 && n - at > 8; k++) {
        int w = (int)rd32(b + at), h = (int)rd32(b + at + 4);
        at += 8;
        if (w < 1 || h < 1 || w > 4096 || h > 4096) {
            break;
        }
        glow[k].w = w, glow[k].h = h;
        glow[k].rgb = unpacked(b, n, &at, (size_t)w * h * 3);
        if (glow[k].rgb == NULL) {
            break;
        }
    }
    free(b);
}

/* What n places of a line `from` long take of it: `taps` neighbours each, from first[] on, by weights of EVEN bits.
   They take `length` of the line from start on (backwards when it is negative), their first half `half` of it. Cubic, so that the lines stay sharp, and
   wider where it shrinks */
typedef struct {
    int taps;
    int* first;
    int16_t* weight;
} FILTER;

static float cubic(float x) {
    x = fabsf(x);
    return x < 1 ? (1.5f * x - 2.5f) * x * x + 1 : x < 2 ? ((-0.5f * x + 2.5f) * x - 4) * x + 2 : 0;
}

static int filter_make(FILTER* f, int n, float start, float length, float half) {
    float wide = fabsf(length) > n ? fabsf(length) / n : 1;
    int i, k;
    f->taps = (int)ceilf(4 * wide);
    f->first = malloc((size_t)n * sizeof *f->first);
    f->weight = malloc((size_t)n * (size_t)f->taps * sizeof *f->weight);
    if (f->first == NULL || f->weight == NULL) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        float u = 2 * (i + 0.5f) / n, at = start + length * (u < 1 ? u * half : half + (u - 1) * (1 - half)) - 0.5f, sum = 0;
        int16_t* w = f->weight + (size_t)i * f->taps;
        int left = 1 << EVEN, most = 0;
        f->first[i] = (int)floorf(at - 2 * wide) + 1;
        for (k = 0; k < f->taps; k++) {
            sum += cubic((f->first[i] + k - at) / wide);
        }
        for (k = 0; k < f->taps; k++) {
            w[k] = (int16_t)lrintf(cubic((f->first[i] + k - at) / wide) / sum * (1 << EVEN));
            left -= w[k];
            most = w[k] > w[most] ? k : most;
        }
        w[most] = (int16_t)(w[most] + left);
    }
    return 1;
}

static void filter_free(FILTER* f) {
    free(f->first);
    free(f->weight);
}

typedef struct {
    int left, top, w, h;            /* the painting's box in the original's coordinates */
    uint32_t* px;                   /* coloured: red, green, blue times the alpha, and it; a byte each from bit 0 on */
} PAINTING;

/* The dither: the eight by eight ordered one, 0 to 63 */
static int dither_at(int x, int y) {
    int q = x ^ y, d = 0, b;
    for (b = 0; b < 3; b++) {
        d = d << 2 | (q >> b & 1) << 1 | (y >> b & 1);
    }
    return d;
}

/* a level's rows, 16 * 255 the most a channel has, in 16 bits */
static void dithered(const uint16_t* rgb, int w, int h, uint16_t* out) {
    int x, y;
    int d[8][8];
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 8; x++) {
            d[y][x] = (2 * dither_at(x, y) + 1) * (16 * 255) / 128;
        }
    }
    for (y = 0; y < h; y++, out += w, rgb += 3 * (size_t)w) {
        const int* t = d[y & 7];
        for (x = 0; x < w; x++) {
            unsigned r = ((unsigned)rgb[3 * x] * 31 + t[x & 7]) / (16 * 255);
            unsigned g = ((unsigned)rgb[3 * x + 1] * 63 + t[x & 7]) / (16 * 255);
            unsigned b = ((unsigned)rgb[3 * x + 2] * 31 + t[x & 7]) / (16 * 255);
            out[x] = (uint16_t)(r << 11 | g << 5 | b);
        }
    }
}

/* one picture's texels, its levels after each other: the painting's frame (left, top, width, height) over the glow.
   The model's v runs up, so the first row is the picture's last */
static uint16_t* picture_make(const PAINTING* p, const float frame[4], const GLOW* g, int w, int h, float half,
                              uint16_t* texels) {
    FILTER fx = { 0 }, fy = { 0 };
    int16_t* across = NULL;         /* the painting's rows that show, scaled to the width */
    int32_t* line = malloc((size_t)w * 4 * sizeof *line);
    uint16_t *rgb = malloc((size_t)w * h * 3 * sizeof *rgb), *out = NULL;
    int x, y, c, k, y0, y1, ok;
    size_t total = 0;
    for (k = 0; k <= LEVELS; k++) {
        total += (size_t)(w >> k) * (size_t)(h >> k);
    }
    ok = filter_make(&fx, w, frame[0] - p->left, frame[2], half) & filter_make(&fy, h, frame[1] - p->top, frame[3], 0.5f);
    y0 = ok ? fy.first[0] : 0, y1 = ok ? fy.first[h - 1] + fy.taps : 0;
    y0 = y0 < 0 ? 0 : y0, y1 = y1 > p->h ? p->h : y1;
    if (ok && y1 > y0) {
        across = malloc((size_t)(y1 - y0) * w * 4 * sizeof *across);
        ok = across != NULL;
    }
    if (texels == NULL) {
        texels = malloc(total * sizeof *texels);
    }
    if (!ok || line == NULL || rgb == NULL || texels == NULL) {
        goto end;
    }
    for (y = y0; y < y1; y++) {
        const uint32_t* s = p->px + (size_t)y * p->w;
        int16_t* o = across + (size_t)(y - y0) * w * 4;
        for (x = 0; x < w; x++, o += 4) {
            const int16_t* t = fx.weight + (size_t)x * fx.taps;
            int first = fx.first[x], from = first < 0 ? -first : 0, to = first + fx.taps > p->w ? p->w - first : fx.taps;
            int r = 0, gr = 0, b = 0, a = 0;
            for (k = from; k < to; k++) {
                uint32_t v = s[first + k];
                r += (int)(v & 255) * t[k], gr += (int)(v >> 8 & 255) * t[k];
                b += (int)(v >> 16 & 255) * t[k], a += (int)(v >> 24) * t[k];
            }
            o[0] = (int16_t)(r >> (EVEN - 4)), o[1] = (int16_t)(gr >> (EVEN - 4));
            o[2] = (int16_t)(b >> (EVEN - 4)), o[3] = (int16_t)(a >> (EVEN - 4));
        }
    }
    for (y = 0; y < h; y++) {
        const int16_t* t = fy.weight + (size_t)y * fy.taps;
        uint16_t* o = rgb + (size_t)(h - 1 - y) * w * 3;
        float gy = (y + 0.5f) * g->h / h - 0.5f;
        int first = fy.first[y], u, v, ay;
        const uint8_t *g0, *g1;
        gy = gy < 0 ? 0 : gy > g->h - 1 ? g->h - 1 : gy;
        v = (int)gy, ay = (int)((gy - v) * 256);
        g0 = g->rgb + (size_t)v * g->w * 3, g1 = v + 1 < g->h ? g0 + (size_t)g->w * 3 : g0;
        memset(line, 0, (size_t)w * 4 * sizeof *line);
        for (k = 0; k < fy.taps; k++) {
            const int16_t* s;
            int q = t[k];
            if (first + k < y0 || first + k >= y1 || q == 0) {
                continue;
            }
            s = across + (size_t)(first + k - y0) * w * 4;
            for (x = 0; x < 4 * w; x++) {
                line[x] += s[x] * q;
            }
        }
        for (x = 0; x < w; x++, o += 3) {
            float gx = (x + 0.5f) * g->w / w - 0.5f;
            int ax, a = line[4 * x + 3] >> EVEN;
            gx = gx < 0 ? 0 : gx > g->w - 1 ? g->w - 1 : gx;
            u = (int)gx, ax = (int)((gx - u) * 256);
            a = a < 0 ? 0 : a > 16 * 255 ? 16 * 255 : a;
            for (c = 0; c < 3; c++) {
                int i = 3 * u + c, j = u + 1 < g->w ? i + 3 : i, q = line[4 * x + c] >> EVEN;
                int light = ((g0[i] * (256 - ax) + g0[j] * ax) * (256 - ay) + (g1[i] * (256 - ax) + g1[j] * ax) * ay) >> 12;
                q = q < 0 ? 0 : q > a ? a : q;
                o[c] = (uint16_t)(q + light * (16 * 255 - a) / (16 * 255));
            }
        }
    }
    out = texels;
    dithered(rgb, w, h, out);
    for (k = 1; k <= LEVELS; k++) {
        out += (size_t)(w >> (k - 1)) * (size_t)(h >> (k - 1));
        for (y = 0; y < h >> k; y++) {
            const uint16_t* s = rgb + (size_t)(2 * y) * (w >> (k - 1)) * 3;
            const uint16_t* below = s + (size_t)(w >> (k - 1)) * 3;
            uint16_t* o = rgb + (size_t)y * (w >> k) * 3;
            for (x = 0; x < w >> k; x++) {
                for (c = 0; c < 3; c++) {
                    o[3 * x + c] = (uint16_t)((s[6 * x + c] + s[6 * x + 3 + c] + below[6 * x + c] + below[6 * x + 3 + c] + 2) >> 2);
                }
            }
        }
        dithered(rgb, w >> k, h >> k, out);
    }
    out = texels;
end:
    filter_free(&fx);
    filter_free(&fy);
    free(across);
    free(line);
    free(rgb);
    if (out == NULL) {
        free(texels);
    }
    return out;
}

/* the texture of a picture's texels, for the renderers: they know it by its place and its serial */
static void texture_set(RD_TEXTURE* t, uint16_t* texels, int w, int h, int levels) {
    int k;
    memset(t, 0, sizeof *t);
    t->width = w, t->height = h;
    t->format = RD_RGB565;
    t->texels = texels;
    t->serial = ++serial;
    t->levels = levels;
    for (k = 1; k <= levels; k++) {
        texels += (size_t)(w >> (k - 1)) * (size_t)(h >> (k - 1));
        t->mip[k] = texels;
    }
}

/* half the large picture, as a negative: its smaller levels, each texel's bits turned */
static uint16_t* turned_make(const uint16_t* large, uint16_t* texels) {
    size_t n = 0, i;
    int k, w = size_of[LARGE].w, h = size_of[LARGE].h;
    for (k = 1; k <= LEVELS; k++) {
        n += (size_t)(w >> k) * (size_t)(h >> k);
    }
    large += (size_t)w * h;
    if (texels == NULL && (texels = malloc(n * sizeof *texels)) == NULL) {
        return NULL;
    }
    for (i = 0; i < n; i++) {
        texels[i] = (uint16_t)~large[i];
    }
    return texels;
}

/* a fighter's file unpacked and coloured, with its frames; 0 when it is not there, or (pic->took[part] 0) not valid */
static int painting_load(PICTURE* pic, int part, const char* name, PAINTING* p, float frames[3][4]) {
    size_t n = 0, at = MAP_AT, count = 0, i;
    uint8_t *b = read_file(name, &n), *planes = NULL;
    uint8_t col[256][3];
    int k;
    if (b == NULL) {
        return 0;
    }
    if (n > at && memcmp(b, "PNT2", 4) == 0 && (int)rd32(b + 4) == pic->id) {
        p->left = (int)rd32(b + 8), p->top = (int)rd32(b + 12);
        p->w = (int)rd32(b + 16), p->h = (int)rd32(b + 20);
        if (p->w > 0 && p->h > 0 && p->w <= 4096 && p->h <= 4096) {
            count = (size_t)p->w * p->h;
            planes = unpacked(b, n, &at, 4 * count);
            p->px = malloc(count * sizeof *p->px);
        }
    }
    if (planes == NULL || p->px == NULL) {
        pic->took[part] = 0;
        free(p->px);
        p->px = NULL;
    } else {
        for (k = 0; k < 256; k++) {
            unsigned c = b[COLOURS_AT + 2 * k] | (unsigned)b[COLOURS_AT + 2 * k + 1] << 8;
            c = c & COLOUR_FIXED ? c : c & COLOUR_SECTION && pic->edited[k] ? pic->edit[k] : pic->normal[c & 127];
            col[k][0] = (uint8_t)((c >> 8 & 15) * 17);
            col[k][1] = (uint8_t)((c >> 4 & 15) * 17);
            col[k][2] = (uint8_t)((c & 15) * 17);
        }
        for (i = 0; i < count; i++) {
            const uint8_t *lo = col[planes[i]], *hi = col[planes[count + i]];
            uint32_t t = planes[2 * count + i], a = planes[3 * count + i], v = a << 24;
            for (k = 0; a != 0 && k < 3; k++) {
                uint32_t q = ((255 - t) * lo[k] + t * hi[k]) * a;       /* 255 * 255 * 255 at the most */
                v |= (q + 32512) / 65025 << 8 * k;
            }
            p->px[i] = v;
        }
        for (i = 0; i < 12; i++) {
            frames[i / 4][i % 4] = rd_float(b + FRAMES_AT + 4 * i);
        }
    }
    free(planes);
    free(b);
    return p->px != NULL;
}

/* a part of a picture; 0 when its fighter has no file for it */
static int make(PICTURE* pic, int part) {
    static const uint8_t from[PARTS + 1] = { SMALL, FACE_ALPHA, LARGE, TURNED };    /* turned is made from the large one */
    char name[16];
    PAINTING p = { 0 };
    float f[3][4];
    int k, ok;
    pic->took[part] = -1;
    if (!glow_tried) {
        glow_load();
    }
    snprintf(name, sizeof name, "PL%02X%s.PNT", (unsigned)pic->id, part == PART_FACES ? "" : "S");
    ok = painting_load(pic, part, name, &p, f);
    if (part == PART_SMALL) {
        pic->drawing_bad = !ok && pic->took[part] == 0;
    }
    if (!ok && part != PART_FACES) {
        snprintf(name, sizeof name, "PL%02X.PNT", (unsigned)pic->id);
        ok = painting_load(pic, part, name, &p, f);
    }
    if (ok && (glow[0].rgb == NULL || glow[1].rgb == NULL)) {
        pic->took[part] = 0;
        ok = 0;
    }
    for (k = from[part]; k < from[part + 1] && ok; k++) {
        const float* frame = f[size_of[k].frame];
        const GLOW* behind = k == SMALL ? &glow[1] : k == LARGE ? &glow[0] : &flats[k - FACE_ALPHA];
        pic->texels[k] = frame[2] > -16384 && frame[2] < 16384 && frame[2] != 0 && frame[3] > 0 && frame[3] < 32768
                             ? picture_make(&p, frame, behind, size_of[k].w, size_of[k].h, size_of[k].half, pic->texels[k])
                             : NULL;
        ok = pic->texels[k] != NULL;
        if (ok) {
            texture_set(&pic->tex[k], pic->texels[k], size_of[k].w, size_of[k].h, LEVELS);
        }
    }
    if (ok && part == PART_LARGE) {
        pic->texels[TURNED] = turned_make(pic->texels[LARGE], pic->texels[TURNED]);
        ok = pic->texels[TURNED] != NULL;
        if (ok) {
            texture_set(&pic->tex[TURNED], pic->texels[TURNED], size_of[LARGE].w / 2, size_of[LARGE].h / 2, LEVELS - 1);
        }
    }
    free(p.px);
    return ok;
}

static int thread_main(void* unused) {
    /* the versus screen comes before the life bars, but not when the fight is up already */
    static const uint8_t order[2][PARTS] = { { PART_SMALL, PART_FACES, PART_LARGE }, { PART_FACES, PART_SMALL, PART_LARGE } };
    int i;
    (void)unused;
    /* the first part of every picture, then the next: what the next screen needs is there before what comes later */
    for (i = 0; i < PARTS * PICTURES; i++) {
        PICTURE* p = &nl_pictures[i % PICTURES];
        int part = order[__atomic_load_n(&nl_painting_bars, __ATOMIC_ACQUIRE)][i / PICTURES], state = ASKED;
        if (__atomic_compare_exchange_n(&p->state[part], &state, MAKING, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            uint64_t from = SDL_GetPerformanceCounter();
            state = make(p, part) ? MADE : BROKEN;
            if (state == MADE) {
                p->took[part] =
                    (float)((double)(SDL_GetPerformanceCounter() - from) * 1000. / (double)SDL_GetPerformanceFrequency());
            }
            __atomic_store_n(&p->state[part], state, __ATOMIC_RELEASE);
            i = -1;
        }
    }
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);     /* one asked for just now: the next frame starts another */
    return 0;
}

void nl_painting_start(void) {
    const char* rate = host_env_str("MVC2_FPS");
    if (!__atomic_exchange_n(&running, 1, __ATOMIC_ACQ_REL)) {
        SDL_Thread* t = SDL_CreateThread(thread_main, "paintings", NULL);
        if (t != NULL) {
            SDL_DetachThread(t);
        } else {
            __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
        }
    }
    /* a scripted run (MVC2_FRAMES) and a measuring one go on when they are made: their frames may take no time at all, and
       their shots must be the same each run. One at a rate of its own (MVC2_FPS) does not wait, as a player's game: it shows what is late */
    while ((host_scripted_run() || cli_get_opt("measure-movelist") != NULL) && atof(rate != NULL ? rate : "0") <= 0 && __atomic_load_n(&running, __ATOMIC_ACQUIRE)) {
        SDL_Delay(1);
    }
}

void nl_painting_folder(const char* path) {
    const char* e = host_env_str("MVC2_PAINTINGS");
    if (nl_painting_on) {
        return;     /* the game started again: the thread may be reading */
    }
    if (e != NULL && strcmp(e, "0") == 0) {
        path = NULL;
    } else if (path != NULL && e != NULL && e[0] != 0) {
        path = e;
    }
    snprintf(folder, sizeof folder, "%s", path != NULL ? path : "");
    nl_painting_on = folder[0] != 0;
}
