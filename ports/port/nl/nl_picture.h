/*
 * nl_picture.h  A painting made another size, and cut out for a texture of 16 bits (ARGB4444) with its smaller levels
 *
 * For the thread that makes the paintings' pictures (nl_painting_art.c, select_art.c) and for the build's packer of them
 * (tools/c/cmd/paint_pack.c): plain C, with nothing of the port's.
 */

#ifndef NL_PICTURE_H
#define NL_PICTURE_H

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define EVEN 14             /* the filters' bits */

/* What n places of a line `from` long take of it: `taps` neighbours each, from first[] on, by weights of EVEN bits.
   They take `length` of the line from start on, their first half `half` of it. Cubic, so that the lines stay sharp, and
   wider where it shrinks */
typedef struct {
    int taps;
    int* first;
    int16_t* weight;
} FILTER;

static inline float cubic(float x) {
    x = fabsf(x);
    return x < 1 ? (1.5f * x - 2.5f) * x * x + 1 : x < 2 ? ((-0.5f * x + 2.5f) * x - 4) * x + 2 : 0;
}

static inline int filter_make(FILTER* f, int n, float start, float length, float half) {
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

static inline void filter_free(FILTER* f) {
    free(f->first);
    free(f->weight);
}

/* Pixels are red, green and blue times the alpha, and it: a byte each from bit 0 on. The rows y0 to y1 of them, w wide,
   scaled to the filter's n places: four numbers each, 16 * 255 at the most but for what the filter puts over it */
static inline void picture_across(const FILTER* f, const uint32_t* px, int w, int y0, int y1, int16_t* out, int n) {
    int x, y, k;
    for (y = y0; y < y1; y++) {
        const uint32_t* s = px + (size_t)y * w;
        int16_t* o = out + (size_t)(y - y0) * n * 4;
        for (x = 0; x < n; x++, o += 4) {
            const int16_t* t = f->weight + (size_t)x * f->taps;
            int first = f->first[x], from = first < 0 ? -first : 0, to = first + f->taps > w ? w - first : f->taps;
            int r = 0, g = 0, b = 0, a = 0;
            for (k = from; k < to; k++) {
                uint32_t v = s[first + k];
                if (v == 0) {
                    continue;
                }
                r += (int)(v & 255) * t[k], g += (int)(v >> 8 & 255) * t[k];
                b += (int)(v >> 16 & 255) * t[k], a += (int)(v >> 24) * t[k];
            }
            o[0] = (int16_t)(r >> (EVEN - 4)), o[1] = (int16_t)(g >> (EVEN - 4));
            o[2] = (int16_t)(b >> (EVEN - 4)), o[3] = (int16_t)(a >> (EVEN - 4));
        }
    }
}

/* the filter's row y of those rows, n places wide, EVEN bits up */
static inline void picture_down(const FILTER* f, int y, const int16_t* across, int y0, int y1, int32_t* line, int n) {
    const int16_t* t = f->weight + (size_t)y * f->taps;
    int first = f->first[y], x, k;
    memset(line, 0, (size_t)n * 4 * sizeof *line);
    for (k = 0; k < f->taps; k++) {
        const int16_t* s;
        int q = t[k];
        if (first + k < y0 || first + k >= y1 || q == 0) {
            continue;
        }
        s = across + (size_t)(first + k - y0) * n * 4;
        for (x = 0; x < 4 * n; x++) {
            line[x] += s[x] * q;
        }
    }
}

/* The dither: the eight by eight ordered one, 0 to 63 */
static inline int dither_at(int x, int y) {
    int q = x ^ y, d = 0, b;
    for (b = 0; b < 3; b++) {
        d = d << 2 | (q >> b & 1) << 1 | (y >> b & 1);
    }
    return d;
}

/* a row of a level as ARGB4444. A clear texel beside the painting takes its neighbours' colour, for the bilinear ones
   between them; the picture's margin keeps the row's ends clear */
static inline void cutout_row(const uint16_t* s, int w, int inner, int y, uint16_t* out) {
    int t[8], x, c, k;
    for (x = 0; x < 8; x++) {
        t[x] = 2 * dither_at(x, y & 7) + 1;
    }
    for (x = 0; x < w; x++, s += 4) {
        int a = s[3], q = t[x & 7], v[3];
        if (a == 16 * 255) {
            for (c = 0; c < 3; c++) {
                v[c] = (s[c] * 8 / 17 + q) >> 7;
            }
        } else if (a > 0) {
            for (c = 0; c < 3; c++) {
                v[c] = (s[c] * 1920 / a + q) >> 7;
            }
        } else {
            const uint16_t *up = s - 4 * w, *down = s + 4 * w;
            int sum[4] = { 0 };
            if (!inner || x == 0 || x == w - 1) {
                out[x] = 0;
                continue;
            }
            if (up[-1] | up[3] | up[7] | s[-1] | s[7] | down[-1] | down[3] | down[7]) {
                for (k = -1; k <= 1; k++) {
                    const uint16_t* n = s + 4 * k * w;
                    for (c = 0; c < 4; c++) {
                        sum[c] += n[c - 4] + n[c] + n[c + 4];
                    }
                }
            }
            for (c = 0; c < 3; c++) {
                v[c] = sum[3] > 0 ? sum[c] * 15 / sum[3] : 0;
            }
        }
        out[x] = (uint16_t)(((a * 8 / 17 + q) >> 7) << 12 | v[0] << 8 | v[1] << 4 | v[2]);
    }
}

/* The painting px (w by h) scaled to pw by ph, cut out at (x, y) of a cell of cw by ch that is clear round it; the cell
   and its smaller levels, each half the one before, written at level[k], whose rows are `pitch` >> k texels long. cw and
   ch are multiples of 1 << levels. 0: no memory */
static inline int picture_cutout(const uint32_t* px, int w, int h, int pw, int ph, int x, int y, int cw, int ch,
                                 uint16_t* const* level, int pitch, int levels) {
    FILTER fx = { 0 }, fy = { 0 };
    int16_t* across = malloc((size_t)pw * h * 4 * sizeof *across);
    int32_t* line = malloc((size_t)pw * 4 * sizeof *line);
    uint16_t* cell = calloc((size_t)cw * ch * 4, sizeof *cell);
    int i, j, c, k, ok;
    ok = filter_make(&fx, pw, 0, (float)w, 0.5f) & filter_make(&fy, ph, 0, (float)h, 0.5f);
    ok = ok && across != NULL && line != NULL && cell != NULL;
    if (ok) {
        picture_across(&fx, px, w, 0, h, across, pw);
        for (j = 0; j < ph; j++) {
            uint16_t* o = cell + ((size_t)(y + j) * cw + x) * 4;
            picture_down(&fy, j, across, 0, h, line, pw);
            for (i = 0; i < pw; i++, o += 4) {
                int a = line[4 * i + 3] >> EVEN;
                a = a < 0 ? 0 : a > 16 * 255 ? 16 * 255 : a;
                for (c = 0; c < 3; c++) {
                    int q = line[4 * i + c] >> EVEN;
                    o[c] = (uint16_t)(q < 0 ? 0 : q > a ? a : q);
                }
                o[3] = (uint16_t)a;
            }
        }
        for (k = 0; k <= levels; k++) {
            int lw = cw >> k, lh = ch >> k;
            for (j = 0; j < lh; j++) {
                cutout_row(cell + (size_t)j * lw * 4, lw, j > 0 && j < lh - 1, j, level[k] + (size_t)j * (pitch >> k));
            }
            for (j = 0; k < levels && j < lh >> 1; j++) {
                const uint16_t *s = cell + (size_t)(2 * j) * lw * 4, *below = s + (size_t)lw * 4;
                uint16_t* o = cell + (size_t)j * (lw >> 1) * 4;
                for (i = 0; i < lw >> 1; i++) {
                    for (c = 0; c < 4; c++) {
                        o[4 * i + c] = (uint16_t)((s[8 * i + c] + s[8 * i + 4 + c] + below[8 * i + c] + below[8 * i + 4 + c] + 2) >> 2);
                    }
                }
            }
        }
    }
    filter_free(&fx);
    filter_free(&fy);
    free(across);
    free(line);
    free(cell);
    return ok;
}

/* How the originals are packed: a byte's neighbour to the left, the one over it and the one between tell it, and the file
   has what they get wrong. The rows of `out` over y are there */
static inline uint8_t picture_guess(const uint8_t* out, int w, int x, int y) {
    int a = x > 0 ? out[-1] : y > 0 ? out[-w] : 0, b = y > 0 ? out[-w] : a, c = x > 0 && y > 0 ? out[-w - 1] : b;
    int lo = a < b ? a : b, hi = a < b ? b : a;
    return (uint8_t)(c >= hi ? lo : c <= lo ? hi : a + b - c);
}

#endif
