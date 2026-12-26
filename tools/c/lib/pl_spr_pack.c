/* pl_spr_pack: see pl_spr_pack.h. */
#include "pl_spr_pack.h"

#include <string.h>

#include "pl_dat.h"
#include "util.h"

size_t pl_spr_lz_pack(const uint8_t *data, size_t n, uint8_t **out)
{
    /* worst case: every item a literal, one flag byte per 8 */
    uint8_t *buf = util_xmalloc(n + n / 8 + 2);
    size_t len = 0, pos = 0, flag_at = 0;
    unsigned bit = 0;
    while (pos < n) {
        size_t best_len = 0, best_back = 0;
        size_t max_back = pos < PL_SPR_LZ_MAX_BACK ? pos : PL_SPR_LZ_MAX_BACK;
        size_t max_len = n - pos < PL_SPR_LZ_MAX_LEN ? n - pos : PL_SPR_LZ_MAX_LEN;
        if (!bit) {
            flag_at = len++;
            buf[flag_at] = 0;
            bit = 0x80;
        }
        for (size_t back = 1; back <= max_back; back++) {
            size_t l = 0;
            while (l < max_len && data[pos + l] == data[pos + l - back]) l++;
            if (l > best_len) {
                best_len = l;
                best_back = back;
            }
        }
        if (best_len >= PL_SPR_LZ_MIN_LEN) {
            buf[flag_at] |= (uint8_t)bit;
            buf[len++] = (uint8_t)(((best_back - 1) << 4) | (best_len - PL_SPR_LZ_MIN_LEN));
            pos += best_len;
        } else {
            buf[len++] = data[pos++];
        }
        bit >>= 1;
    }
    *out = buf;
    return len;
}

/* ---- the shape rules of sprite_tex_set ---- */

/* the lengths of the position tables of src/spr_pos_tbl.c (tile_col_tbl and tile_row_tbl, by tiles across or down) */
static int pos_table_len(bool col, int n)
{
    switch (n) {
    case 1: return 32;
    case 2: return 64;
    case 4: return col ? 128 : 64;
    case 8: return 256;
    case 16: return 512;
    default: return 0;
    }
}

int pl_spr_cell_tiles(int tex_w, int tex_h)
{
    int cw = tex_w * 8, ch = tex_h * 8;
    int nx, ny, tile_size, bytes, size, n;
    if (cw <= 0 || ch <= 0) return 0;
    size = cw * ch / 2;
    if (cw <= ch) {
        nx = 1;
        if (cw == 16) {
            bytes = 0x80;
            tile_size = 16;
        } else if (cw == 8) {
            bytes = 32;
            tile_size = 8;
        } else {
            bytes = 0x200;
            tile_size = 32;
            nx = cw / tile_size;
        }
        if (cw % tile_size || ch % tile_size) return 0;
        ny = ch / tile_size;
        n = size / bytes;
        if (!pos_table_len(true, nx) || !pos_table_len(false, ny) || n > pos_table_len(true, nx)) return 0;
    } else {
        ny = 1;
        if (ch == 16) {
            bytes = 0x80;
            tile_size = 16;
        } else if (ch == 8) {
            bytes = 32;
            tile_size = 8;
        } else {
            bytes = 0x200;
            tile_size = 32;
            ny = ch / tile_size;
        }
        if (cw % tile_size || ch % tile_size) return 0;
        n = size / bytes;
        if (!pos_table_len(false, ny) || n > pos_table_len(false, ny)) return 0;
    }
    if (n * bytes != size) return 0;
    return n;
}

/* ---- the cells of an image ---- */

typedef struct {
    int x, y, size;
} Square;

typedef VEC(Square) SquareList;

static const int sizes[3] = {8, 16, 32};

/* the number of 1s of the w by h image under the square (x0, y0, size), clipped, from its summed-area table */
static int sat_sum(const int *sat, int w, int h, int x0, int y0, int size)
{
    int x1 = x0 + size, y1 = y0 + size;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    if (x1 <= x0 || y1 <= y0) return 0;
    return sat[y1 * (w + 1) + x1] - sat[y0 * (w + 1) + x1] - sat[y1 * (w + 1) + x0] + sat[y0 * (w + 1) + x0];
}

/* Covers the 1s of an image, given as its summed-area table, with squares whose corners are on the grid (8k - ax, 8m - ay).
 * Every square is made of whole 8 by 8 fields of that grid, so the greedy choice works on the counts of the fields alone. */
static void cover_layer(const int *image, int w, int h, int ax, int ay, SquareList *out)
{
    enum { MARGIN = 32, OVER = 3 }; /* corners start this far outside the image; a square reaches 3 fields past its own */
    int cols = (w + ax + MARGIN + 7) / 8, rows = (h + ay + MARGIN + 7) / 8, wide = cols + OVER, high = rows + OVER;
    int *left = util_xcalloc((size_t)wide * (size_t)high, sizeof *left);                /* the 1s still uncovered in each field */
    int *sat = util_xcalloc((size_t)(wide + 1) * (size_t)(high + 1), sizeof *sat);      /* their summed-area table */
    int remaining = 0;
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++)
            remaining += left[y * wide + x] = sat_sum(image, w, h, x * 8 - ax - MARGIN, y * 8 - ay - MARGIN, 8);
    while (remaining > 0) {
        int best_x = 0, best_y = 0, best_fields = 0, best_count = 0;
        Square sq;
        for (int y = 0; y < high; y++) {
            int run = 0;
            for (int x = 0; x < wide; x++) {
                run += left[y * wide + x];
                sat[(y + 1) * (wide + 1) + x + 1] = sat[y * (wide + 1) + x + 1] + run;
            }
        }
        for (int si = 0; si < 3; si++) {
            int fields = sizes[si] / 8;
            for (int y = 0; y < rows; y++) {
                const int *top = sat + y * (wide + 1), *bottom = top + fields * (wide + 1);
                for (int x = 0; x < cols; x++) {
                    int c = bottom[x + fields] - top[x + fields] - bottom[x] + top[x];
                    if (c > best_count) { /* strictly more: on a tie the smaller square, tried first, stays */
                        best_count = c;
                        best_x = x;
                        best_y = y;
                        best_fields = fields;
                    }
                }
            }
        }
        for (int y = best_y; y < best_y + best_fields; y++)
            for (int x = best_x; x < best_x + best_fields; x++) left[y * wide + x] = 0;
        remaining -= best_count;
        sq.x = best_x * 8 - ax - MARGIN;
        sq.y = best_y * 8 - ay - MARGIN;
        sq.size = best_fields * 8;
        VEC_PUSH(out, sq);
    }
    free(left);
    free(sat);
}

/* the squares of the best grid offset for one layer: fewest squares, then least area, then the first offset */
static void best_cover(const uint8_t *mask, int w, int h, SquareList *best)
{
    long best_area = -1;
    int *sat = util_xcalloc((size_t)(w + 1) * (size_t)(h + 1), sizeof *sat);
    for (int y = 0; y < h; y++) {
        int run = 0;
        for (int x = 0; x < w; x++) {
            run += mask[y * w + x];
            sat[(y + 1) * (w + 1) + x + 1] = sat[y * (w + 1) + x + 1] + run;
        }
    }
    for (int ay = 0; ay < 8; ay++)
        for (int ax = 0; ax < 8; ax++) {
            SquareList sq = {0};
            long area = 0;
            cover_layer(sat, w, h, ax, ay, &sq);
            for (size_t i = 0; i < sq.n; i++) area += (long)sq.v[i].size * sq.v[i].size;
            if (best_area < 0 || sq.n < best->n || (sq.n == best->n && area < best_area)) {
                VEC_FREE(best);
                *best = sq;
                best_area = area;
            } else {
                VEC_FREE(&sq);
            }
        }
    free(sat);
}

static void make_cell(const uint32_t *code, int w, int h, int bank, const Square *sq, PlNewCell *cell)
{
    int s = sq->size;
    size_t raw_len = (size_t)s * (size_t)s / 2;
    uint8_t *raw = util_xcalloc(raw_len, 1), *packed;
    const int32_t *tcol, *trow;
    size_t plen;
    pl_dat_twiddle_axes(s, s, &tcol, &trow);
    for (int dy = 0; dy < s; dy++) {
        int y = sq->y + dy;
        if (y < 0 || y >= h) continue;
        for (int dx = 0; dx < s; dx++) {
            int x = sq->x + dx, k;
            uint32_t c;
            if (x < 0 || x >= w) continue;
            c = code[(size_t)y * (size_t)w + (size_t)x];
            if (!c || (int)(c >> 4) != bank) continue;
            k = tcol[dx] + trow[s - 1 - dy];
            raw[k >> 1] |= (uint8_t)((c & 15) << ((k & 1) * 4));
        }
    }
    plen = pl_spr_lz_pack(raw, raw_len, &packed);
    cell->x = sq->x;
    cell->y = sq->y;
    cell->size = s;
    cell->bank = bank;
    cell->len = 4 + plen;
    cell->data = util_xmalloc(cell->len);
    cell->data[0] = cell->data[1] = cell->data[2] = cell->data[3] = (uint8_t)(s / 8);
    memcpy(cell->data + 4, packed, plen);
    free(packed);
    free(raw);
}

void pl_spr_cut_cells(const uint32_t *code, int w, int h, PlCellSet *out)
{
    uint8_t *mask = util_xmalloc((size_t)w * (size_t)h + 1);
    VEC(PlNewCell) cells = {0};
    bool used[64] = {false};
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++)
        if (code[i] && code[i] >> 4 < 64) used[code[i] >> 4] = true;
    for (int bank = 0; bank < 64; bank++) {
        SquareList sq = {0};
        if (!used[bank]) continue;
        for (size_t i = 0; i < (size_t)w * (size_t)h; i++) mask[i] = code[i] && (int)(code[i] >> 4) == bank;
        best_cover(mask, w, h, &sq);
        for (size_t i = 0; i < sq.n; i++) {
            PlNewCell c;
            make_cell(code, w, h, bank, &sq.v[i], &c);
            VEC_PUSH(&cells, c);
            out->tiles += (size_t)pl_spr_cell_tiles(c.size / 8, c.size / 8);
            out->bytes += c.len;
        }
        VEC_FREE(&sq);
    }
    free(mask);
    out->v = cells.v;
    out->n = cells.n;
}

void pl_spr_cells_free(PlCellSet *cs)
{
    for (size_t i = 0; i < cs->n; i++) free(cs->v[i].data);
    free(cs->v);
    memset(cs, 0, sizeof *cs);
}

uint8_t *pl_spr_sprite_entry(const PlCellSet *cs, int first_cell, int origin_x, int origin_y, size_t *len)
{
    uint8_t *e = util_xmalloc(2 + 8 * cs->n + 1);
    int prev_x = 0, prev_y = 0;
    e[0] = (uint8_t)(cs->n & 0xff);
    e[1] = (uint8_t)(cs->n >> 8);
    for (size_t i = 0; i < cs->n; i++) {
        const PlNewCell *c = &cs->v[i];
        int x = c->x - origin_x, y = c->y - origin_y; /* the cell's corner in sprite coordinates */
        int px = prev_x - x, py = prev_y - y;
        unsigned attr = (unsigned)c->bank << 4, no = (unsigned)first_cell + (unsigned)i;
        uint8_t *r = e + 2 + 8 * i;
        r[0] = (uint8_t)(px & 0xff);
        r[1] = (uint8_t)((px >> 8) & 0xff);
        r[2] = (uint8_t)(py & 0xff);
        r[3] = (uint8_t)((py >> 8) & 0xff);
        r[4] = (uint8_t)(attr & 0xff);
        r[5] = (uint8_t)(attr >> 8);
        r[6] = (uint8_t)(no & 0xff);
        r[7] = (uint8_t)(no >> 8);
        prev_x = x;
        prev_y = y;
    }
    *len = 2 + 8 * cs->n;
    return e;
}
