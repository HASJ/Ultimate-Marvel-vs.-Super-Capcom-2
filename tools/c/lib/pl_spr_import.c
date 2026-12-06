/* pl_spr_import: see pl_spr_import.h. The code of cmd/sprite_import.c, with its fatal errors turned into false returns. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "pl_spr_import.h"
#include "pl_spr_pack.h"

static void set_err(char *err, size_t err_size, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void set_err(char *err, size_t err_size, const char *fmt, ...)
{
    va_list ap;
    if (!err || !err_size) return;
    va_start(ap, fmt);
    vsnprintf(err, err_size, fmt, ap);
    va_end(ap);
}

static uint32_t rd_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static void wr_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* ---- the recipe ---- */

static bool parse_pt(const char *s, PlPt *p, const char **end_out)
{
    char *end;
    p->x = strtod(s, &end);
    if (end == s || *end != ',') return false;
    s = end + 1;
    p->y = strtod(s, &end);
    if (end == s) return false;
    *end_out = end;
    return true;
}

static int parse_poly(const char *s, PlPt **out)
{
    int n = 0;
    PlPt *v = NULL;
    for (;;) {
        PlPt p;
        const char *end;
        if (!parse_pt(s, &p, &end)) {
            free(v);
            return -1;
        }
        v = util_xrealloc(v, (size_t)(n + 1) * sizeof *v);
        v[n++] = p;
        if (*end == ';') {
            s = end + 1;
            continue;
        }
        if (*end != '\0') {
            free(v);
            return -1;
        }
        break;
    }
    if (n < 3) {
        free(v);
        return -1;
    }
    *out = v;
    return n;
}

void pl_spr_recipe_free(PlSprRecipe *rc)
{
    for (size_t i = 0; i < rc->items.n; i++) {
        PlSprItem *it = &rc->items.v[i];
        free(it->poly);
        free(it->poly_text);
        free(it->path);
        free(it->alt);
        for (size_t k = 0; k < it->ops.n; k++) {
            free(it->ops.v[k].poly);
            free(it->ops.v[k].text);
        }
        VEC_FREE(&it->ops);
    }
    VEC_FREE(&rc->items);
    free(rc->dir);
    rc->dir = NULL;
}

static bool parse_mode(const char *s, PlRotMode *m)
{
    if (!strcmp(s, "rotsprite")) *m = PL_ROT_ROTSPRITE;
    else if (!strcmp(s, "nearest")) *m = PL_ROT_NEAREST;
    else return false;
    return true;
}

/* the fields ANGLE MODE PIVOT POLYGON starting at f->v[at], for a turn or a paste; false with a message in err */
static bool parse_turn_fields(const StrList *f, size_t at, double *angle, PlRotMode *mode, PlPt *pivot, PlPt **poly, int *npoly,
                              const char *path, size_t lineno, char *err, size_t err_size)
{
    char *end;
    const char *pe;
    *angle = strtod(f->v[at], &end);
    if (*end || end == f->v[at]) {
        set_err(err, err_size, "%s:%zu: bad angle %s", path, lineno, f->v[at]);
        return false;
    }
    if (!parse_mode(f->v[at + 1], mode)) {
        set_err(err, err_size, "%s:%zu: mode is nearest or rotsprite, not %s", path, lineno, f->v[at + 1]);
        return false;
    }
    if (!parse_pt(f->v[at + 2], pivot, &pe) || *pe) {
        set_err(err, err_size, "%s:%zu: bad pivot %s", path, lineno, f->v[at + 2]);
        return false;
    }
    *npoly = parse_poly(f->v[at + 3], poly);
    if (*npoly < 0) {
        set_err(err, err_size, "%s:%zu: bad polygon %s", path, lineno, f->v[at + 3]);
        return false;
    }
    return true;
}

/* x,y as two whole numbers */
static bool parse_int_pt(const char *s, int *x, int *y)
{
    char *end;
    *x = (int)strtol(s, &end, 10);
    if (end == s || *end != ',') return false;
    s = end + 1;
    *y = (int)strtol(s, &end, 10);
    return end != s && !*end;
}

/* the words f->v[from] and on of a step are each one of the flags; false with a message in err */
static bool parse_flags(const StrList *f, size_t from, PlSprOp *op, bool allow_behind, bool allow_flip, const char *path, size_t lineno, char *err,
                        size_t err_size)
{
    for (size_t i = from; i < f->n; i++) {
        const char *w = f->v[i];
        if (allow_behind && !strcmp(w, "behind")) op->behind = true;
        else if (allow_flip && !strcmp(w, "flip")) op->flip = true;
        else if (!strncmp(w, "only=", 5) && w[5]) {
            for (const char *p = w + 5; *p; p++) {
                int v = *p >= '1' && *p <= '9' ? *p - '0' : *p >= 'a' && *p <= 'f' ? *p - 'a' + 10 : 0;
                if (!v) {
                    set_err(err, err_size, "%s:%zu: only= lists colour indices 1 to f, not %c", path, lineno, *p);
                    return false;
                }
                op->only |= 1u << v;
            }
        } else {
            set_err(err, err_size, "%s:%zu: unknown word %s after a %s step", path, lineno, w, f->v[0]);
            return false;
        }
    }
    return true;
}

/* one line inside a compose block */
static bool parse_op(PlSprItem *it, const StrList *f, const char *path, size_t lineno, char *err, size_t err_size)
{
    PlSprOp op;
    const char *kw = f->v[0];
    memset(&op, 0, sizeof op);
    op.lineno = lineno;
    if (!strcmp(kw, "turn")) {
        op.kind = PL_OP_TURN;
        if (f->n < 5) {
            set_err(err, err_size, "%s:%zu: turn needs: angle mode pivot polygon [behind]", path, lineno);
            return false;
        }
        if (!parse_turn_fields(f, 1, &op.angle, &op.mode, &op.pivot, &op.poly, &op.npoly, path, lineno, err, err_size)) return false;
        if (!parse_flags(f, 5, &op, true, false, path, lineno, err, err_size)) goto bad;
    } else if (!strcmp(kw, "move")) {
        op.kind = PL_OP_MOVE;
        if (f->n < 3) {
            set_err(err, err_size, "%s:%zu: move needs: polygon dx,dy [behind]", path, lineno);
            return false;
        }
        op.npoly = parse_poly(f->v[1], &op.poly);
        if (op.npoly < 0) {
            set_err(err, err_size, "%s:%zu: bad polygon %s", path, lineno, f->v[1]);
            return false;
        }
        if (!parse_int_pt(f->v[2], &op.x, &op.y)) {
            set_err(err, err_size, "%s:%zu: bad shift %s (dx,dy in whole pixels)", path, lineno, f->v[2]);
            goto bad;
        }
        if (!parse_flags(f, 3, &op, true, false, path, lineno, err, err_size)) goto bad;
    } else if (!strcmp(kw, "erase")) {
        op.kind = PL_OP_ERASE;
        if (f->n < 2) {
            set_err(err, err_size, "%s:%zu: erase needs: polygon [only=...]", path, lineno);
            return false;
        }
        op.npoly = parse_poly(f->v[1], &op.poly);
        if (op.npoly < 0) {
            set_err(err, err_size, "%s:%zu: bad polygon %s", path, lineno, f->v[1]);
            return false;
        }
        if (!parse_flags(f, 2, &op, false, false, path, lineno, err, err_size)) goto bad;
    } else if (!strcmp(kw, "paste")) {
        char *end;
        const char *pe;
        op.kind = PL_OP_PASTE;
        if (f->n < 7) {
            set_err(err, err_size, "%s:%zu: paste needs: source angle mode pivot polygon x,y [behind] [flip]", path, lineno);
            return false;
        }
        op.source = (int)strtol(f->v[1], &end, 10);
        if (*end || op.source < 0) {
            set_err(err, err_size, "%s:%zu: bad source sprite %s", path, lineno, f->v[1]);
            return false;
        }
        if (!parse_turn_fields(f, 2, &op.angle, &op.mode, &op.pivot, &op.poly, &op.npoly, path, lineno, err, err_size)) return false;
        if (!parse_pt(f->v[6], &op.at, &pe) || *pe) {
            set_err(err, err_size, "%s:%zu: bad target point %s", path, lineno, f->v[6]);
            goto bad;
        }
        if (!parse_flags(f, 7, &op, true, true, path, lineno, err, err_size)) goto bad;
    } else if (!strcmp(kw, "bank")) {
        char *end;
        long v = f->n == 2 ? strtol(f->v[1], &end, 10) : -1;
        op.kind = PL_OP_BANK;
        if (f->n != 2 || *end || end == f->v[1] || v < 0 || v > 63) {
            set_err(err, err_size, "%s:%zu: bank needs the palette bank, 0 to 63", path, lineno);
            return false;
        }
        op.x = (int)v;
    } else if (!strcmp(kw, "row")) {
        op.kind = PL_OP_ROW;
        if (f->n != 3 || !parse_int_pt(f->v[1], &op.x, &op.y)) {
            set_err(err, err_size, "%s:%zu: row needs: x,y pixels", path, lineno);
            return false;
        }
        for (const char *p = f->v[2]; *p; p++)
            if (*p != '.' && !(*p >= '0' && *p <= '9') && !(*p >= 'a' && *p <= 'f')) {
                set_err(err, err_size, "%s:%zu: row: a pixel is . (left as it is), 0 (cleared) or a colour index 1 to f, not %c", path, lineno, *p);
                return false;
            }
        op.text = util_xstrdup(f->v[2]);
    } else if (!strcmp(kw, "stripes")) {
        char *end;
        long v = f->n == 3 ? strtol(f->v[1], &end, 10) : -1;
        op.kind = PL_OP_STRIPES;
        if (f->n != 3 || *end || end == f->v[1] || v < 2 || v > 10) {
            set_err(err, err_size, "%s:%zu: stripes needs: period (2 to 10) residues", path, lineno);
            return false;
        }
        for (const char *q = f->v[2]; *q; q++)
            if (*q < '0' || *q >= '0' + v) {
                set_err(err, err_size, "%s:%zu: stripes: a residue is a digit below the period %ld, not %c", path, lineno, v, *q);
                return false;
            }
        if (!*f->v[2]) {
            set_err(err, err_size, "%s:%zu: stripes needs at least one residue", path, lineno);
            return false;
        }
        op.x = (int)v;
        op.text = util_xstrdup(f->v[2]);
    } else if (!strcmp(kw, "origin")) {
        op.kind = PL_OP_ORIGIN;
        if (f->n != 2 || !parse_int_pt(f->v[1], &op.x, &op.y)) {
            set_err(err, err_size, "%s:%zu: origin needs: x,y", path, lineno);
            return false;
        }
    } else {
        set_err(err, err_size, "%s:%zu: unknown line \"%s\" inside a compose block", path, lineno, kw);
        return false;
    }
    VEC_PUSH(&it->ops, op);
    return true;
bad:
    free(op.poly);
    return false;
}

/* one line of the recipe; false with a message in err. *blk is the index of the open compose block or -1. */
static bool parse_line(PlSprRecipe *r, long *blk, const StrList *f, const char *path, size_t lineno, char *err, size_t err_size)
{
    if (*blk >= 0 && strcmp(f->v[0], "end")) return parse_op(&r->items.v[*blk], f, path, lineno, err, err_size);
    if (!strcmp(f->v[0], "end")) {
        if (*blk < 0 || f->n != 1) {
            set_err(err, err_size, "%s:%zu: end outside a compose block", path, lineno);
            return false;
        }
        if (!r->items.v[*blk].ops.n) {
            set_err(err, err_size, "%s:%zu: the compose block has no step", path, lineno);
            return false;
        }
        *blk = -1;
    } else if (!strcmp(f->v[0], "compose")) {
        PlSprItem it;
        char *end;
        memset(&it, 0, sizeof it);
        if (f->n != 2) {
            set_err(err, err_size, "%s:%zu: compose needs the base sprite", path, lineno);
            return false;
        }
        it.source = (int)strtol(f->v[1], &end, 10);
        if (*end || it.source < 0) {
            set_err(err, err_size, "%s:%zu: bad base sprite %s", path, lineno, f->v[1]);
            return false;
        }
        it.compose = true;
        VEC_PUSH(&r->items, it);
        *blk = (long)r->items.n - 1;
    } else if (!strcmp(f->v[0], "base_sprites") || !strcmp(f->v[0], "base_cells")) {
        char *end;
        long v;
        if (f->n != 2) {
            set_err(err, err_size, "%s:%zu: %s needs one number", path, lineno, f->v[0]);
            return false;
        }
        v = strtol(f->v[1], &end, 10);
        if (*end || v < 1) {
            set_err(err, err_size, "%s:%zu: bad number %s", path, lineno, f->v[1]);
            return false;
        }
        if (f->v[0][5] == 's') r->base_sprites = v;
        else r->base_cells = v;
    } else if (!strcmp(f->v[0], "image")) {
        PlSprItem it;
        memset(&it, 0, sizeof it);
        if (f->n < 3) {
            set_err(err, err_size, "%s:%zu: image needs: file x,y [flip] [bank=N] [colors=RRGGBB,...] [map=RRGGBB:I,...] [alt=MASK.png]", path, lineno);
            return false;
        }
        it.image = true;
        it.source = -1;
        if (!parse_int_pt(f->v[2], &it.ox, &it.oy)) {
            set_err(err, err_size, "%s:%zu: bad origin %s (x,y in whole pixels of the picture)", path, lineno, f->v[2]);
            return false;
        }
        for (size_t k = 3; k < f->n; k++) {
            const char *w = f->v[k];
            char *end;
            if (!strcmp(w, "flip")) it.flip = true;
            else if (!strncmp(w, "alt=", 4) && w[4]) {
                free(it.alt);
                it.alt = util_xstrdup(w + 4);
            } else if (!strncmp(w, "bank=", 5)) {
                long v = strtol(w + 5, &end, 10);
                if (end == w + 5 || *end || v < 0 || v > 63) {
                    set_err(err, err_size, "%s:%zu: bank= needs the palette bank, 0 to 63", path, lineno);
                    return false;
                }
                it.bank = (int)v;
            } else if (!strncmp(w, "map=", 4)) {
                const char *p = w + 4;
                while (*p) {
                    unsigned long v = strtoul(p, &end, 16);
                    long ix;
                    if (end - p != 6 || *end != ':' || it.nmap >= 16) {
                        set_err(err, err_size, "%s:%zu: map= lists up to 16 pairs RRGGBB:I (I a colour index 1 to f) separated by commas", path, lineno);
                        return false;
                    }
                    p = end + 1;
                    ix = strtol(p, &end, 16);
                    if (end != p + 1 || ix < 1 || ix > 15 || (*end && *end != ',')) {
                        set_err(err, err_size, "%s:%zu: map= lists up to 16 pairs RRGGBB:I (I a colour index 1 to f) separated by commas", path, lineno);
                        return false;
                    }
                    it.map_rgb[it.nmap] = (uint32_t)v;
                    it.map_idx[it.nmap++] = (int)ix;
                    p = *end ? end + 1 : end;
                }
            } else if (!strncmp(w, "colors=", 7)) {
                const char *p = w + 7;
                while (*p) {
                    unsigned long v = strtoul(p, &end, 16);
                    if (end - p != 6 || it.ncolors >= 15 || (*end && *end != ',')) {
                        set_err(err, err_size, "%s:%zu: colors= lists up to 15 colours as RRGGBB separated by commas", path, lineno);
                        return false;
                    }
                    it.colors[it.ncolors++] = (uint32_t)v;
                    p = *end ? end + 1 : end;
                }
            } else {
                set_err(err, err_size, "%s:%zu: unknown word %s after an image item", path, lineno, w);
                return false;
            }
        }
        it.path = util_xstrdup(f->v[1]);
        VEC_PUSH(&r->items, it);
    } else if (!strcmp(f->v[0], "sprite")) {
        PlSprItem it;
        char *end;
        memset(&it, 0, sizeof it);
        if (f->n != 6) {
            set_err(err, err_size, "%s:%zu: sprite needs: source angle mode pivot polygon", path, lineno);
            return false;
        }
        it.source = (int)strtol(f->v[1], &end, 10);
        if (*end || it.source < 0) {
            set_err(err, err_size, "%s:%zu: bad source sprite %s", path, lineno, f->v[1]);
            return false;
        }
        if (!parse_turn_fields(f, 2, &it.angle, &it.mode, &it.pivot, &it.poly, &it.npoly, path, lineno, err, err_size)) return false;
        it.poly_text = util_xstrdup(f->v[5]);
        VEC_PUSH(&r->items, it);
    } else {
        set_err(err, err_size, "%s:%zu: unknown line \"%s\"", path, lineno, f->v[0]);
        return false;
    }
    return true;
}

bool pl_spr_recipe_load(const char *path, PlSprRecipe *out, char *err, size_t err_size)
{
    PlSprRecipe r = {-1, -1, {0}, NULL};
    long blk = -1;
    char *text = util_read_text(path);
    StrList lines;
    bool ok = true;
    if (!text) {
        set_err(err, err_size, "cannot read %s", path);
        return false;
    }
    {
        const char *cut = NULL;
        for (const char *p = path; *p; p++)
            if (*p == '/' || *p == '\\') cut = p;
        r.dir = cut ? util_xstrdup(path) : NULL;
        if (r.dir) r.dir[cut - path] = '\0';
    }
    lines = util_py_splitlines(text, false);
    for (size_t li = 0; li < lines.n && ok; li++) {
        char *hash = strchr(lines.v[li], '#'), *line;
        if (hash) *hash = 0; /* a # starts a comment, also after a command */
        line = util_py_strip(lines.v[li]);
        if (line[0] && line[0] != '#') {
            StrList f = util_py_split_ws(line);
            ok = parse_line(&r, &blk, &f, path, li + 1, err, err_size);
            strlist_free(&f);
        }
        free(line);
    }
    strlist_free(&lines);
    free(text);
    if (ok && blk >= 0) {
        set_err(err, err_size, "%s: a compose block is not closed with end", path);
        ok = false;
    }
    if (ok && (r.base_sprites < 0 || r.base_cells < 0)) {
        set_err(err, err_size, "%s: base_sprites and base_cells are required", path);
        ok = false;
    }
    if (ok && !r.items.n) {
        set_err(err, err_size, "%s: no sprite line", path);
        ok = false;
    }
    if (!ok) {
        pl_spr_recipe_free(&r);
        return false;
    }
    *out = r;
    return true;
}

/* ---- parts 0 and 1 ---- */

typedef struct {
    uint8_t *v;
    size_t n;
} Bytes;

typedef struct {
    Bytes *v; /* the new items (cells or sprite entries) */
    size_t n;
} ItemList;

/* The part with everything past `base` entries dropped and `add` appended: the table of base + add.n offsets, the data
 * of the first base entries (the old part from the end of its table up to the first dropped entry, or its end), the
 * new items. Offsets of the old entries move by the growth of the table. v is NULL with a message in err on an error. */
static Bytes rebuild_part(PlSlice old, long base, const ItemList *add, bool even_only, const char *what, char *err, size_t err_size)
{
    long old_count = old.len >= 4 ? (long)(rd_u32(old.ptr) / 4) : 0;
    size_t blob_start, blob_end, new_table, total, pos;
    Bytes out = {NULL, 0};
    if (old_count < base) {
        set_err(err, err_size, "the input has %ld %s, fewer than the recipe's base %ld", old_count, what, base);
        return out;
    }
    blob_start = (size_t)old_count * 4;
    blob_end = old_count > base ? rd_u32(old.ptr + (size_t)base * 4) : old.len;
    if (blob_end < blob_start || blob_end > old.len) {
        set_err(err, err_size, "the %s table of the input is damaged", what);
        return out;
    }
    if (even_only && ((blob_end - blob_start) & 1)) {
        set_err(err, err_size, "the %s data of the input has an odd length", what);
        return out;
    }
    for (long i = 0; i < base; i++) {
        uint32_t o = rd_u32(old.ptr + (size_t)i * 4);
        if (o < blob_start || o > blob_end) {
            set_err(err, err_size, "%s %ld of the input points outside its data", what, i);
            return out;
        }
    }
    new_table = ((size_t)base + add->n) * 4;
    total = new_table + (blob_end - blob_start);
    for (size_t i = 0; i < add->n; i++) total += add->v[i].n;
    out.v = util_xcalloc(total, 1);
    out.n = total;
    for (long i = 0; i < base; i++) {
        uint32_t o = rd_u32(old.ptr + (size_t)i * 4);
        wr_u32(out.v + (size_t)i * 4, (uint32_t)(o - blob_start + new_table));
    }
    memcpy(out.v + new_table, old.ptr + blob_start, blob_end - blob_start);
    pos = new_table + (blob_end - blob_start);
    for (size_t i = 0; i < add->n; i++) {
        wr_u32(out.v + ((size_t)base + i) * 4, (uint32_t)pos);
        memcpy(out.v + pos, add->v[i].v, add->v[i].n);
        pos += add->v[i].n;
    }
    return out;
}

/* the tiles of a sprite entry as sprite_tex_set counts them (every record), or -1 when a cell is refused */
static int sprite_tiles(const PlDatArchive *a, int spr)
{
    const uint8_t *e = a->spr_adrs.ptr + rd_u32(a->spr_adrs.ptr + (size_t)spr * 4);
    int cnt = rd_u16(e), total = 0;
    for (int j = 0; j < cnt; j++) {
        const uint8_t *r = e + 2 + 8 * j;
        unsigned no = rd_u16(r + 6);
        const uint8_t *h = a->cell_adrs.ptr + rd_u32(a->cell_adrs.ptr + (size_t)no * 4);
        int t = pl_spr_cell_tiles(h[2], h[3]);
        if (!t) return -1;
        total += t;
    }
    return total;
}

void pl_spr_parts_free(PlSprParts *p)
{
    free(p->part0);
    free(p->part1);
    memset(p, 0, sizeof *p);
}

bool pl_spr_import_build(PlDatArchive *a, const PlSprRecipe *rc, FILE *log, PlSprParts *out, char *err, size_t err_size)
{
    ItemList cells = {0}, sprites = {0};
    VEC(Bytes) cell_v = {0}, spr_v = {0};
    size_t total_cell_bytes = 0;
    long next_cell = rc->base_cells;
    Bytes new0, new1;
    bool ok = false;

    memset(out, 0, sizeof *out);
    if (pl_dat_spr_count(a) < rc->base_sprites || pl_dat_cell_count(a) < rc->base_cells) {
        set_err(err, err_size, "the input has %lld sprites and %lld cells, fewer than the recipe's base %ld and %ld",
                (long long)pl_dat_spr_count(a), (long long)pl_dat_cell_count(a), rc->base_sprites, rc->base_cells);
        return false;
    }
    if (log) {
        fprintf(log, "sprite_import: %zu new sprites after sprite %ld, new cells after cell %ld\n", rc->items.n, rc->base_sprites - 1,
                rc->base_cells - 1);
        fprintf(log, "  new  src  size     origin    cells tiles (src tiles)  packed bytes\n");
    }
    for (size_t i = 0; i < rc->items.n; i++) {
        const PlSprItem *it = &rc->items.v[i];
        PlSprRender rot;
        PlCellSet cs;
        size_t elen, cbytes = 0;
        int src_tiles;
        uint8_t *entry;
        Bytes e;
        if (!pl_spr_item_render(a, rc, i, &rot, err, err_size)) goto done;
        pl_spr_cut_cells(rot.code, rot.width, rot.height, &cs);
        if (!cs.n) {
            set_err(err, err_size, "sprite %d: the turned image has no pixel", it->source);
            pl_spr_render_free(&rot);
            goto done;
        }
        entry = pl_spr_sprite_entry(&cs, (int)next_cell, rot.origin_x, rot.origin_y, &elen);
        e.v = entry;
        e.n = elen;
        VEC_PUSH(&spr_v, e);
        for (size_t c = 0; c < cs.n; c++) {
            Bytes cb = {cs.v[c].data, cs.v[c].len};
            VEC_PUSH(&cell_v, cb);
            cs.v[c].data = NULL; /* now owned by cell_v */
            cbytes += cb.n;
        }
        src_tiles = it->image || it->source >= rc->base_sprites ? -1 : sprite_tiles(a, it->source);
        if (log) {
            char src_txt[16];
            if (it->image) snprintf(src_txt, sizeof src_txt, "img");
            else if (it->source >= rc->base_sprites) snprintf(src_txt, sizeof src_txt, "%d*", it->source);
            else snprintf(src_txt, sizeof src_txt, "%d", it->source);
            fprintf(log, "  %-4ld %-4s %3dx%-4d %3d,%-4d %-5zu %-5zu (%d)          %zu\n", rc->base_sprites + (long)i, src_txt, rot.width, rot.height,
                    rot.origin_x, rot.origin_y, cs.n, cs.tiles, src_tiles, cbytes);
        }
        total_cell_bytes += cbytes;
        next_cell += (long)cs.n;
        pl_spr_cells_free(&cs);
        pl_spr_render_free(&rot);
    }
    cells.v = cell_v.v;
    cells.n = cell_v.n;
    sprites.v = spr_v.v;
    sprites.n = spr_v.n;
    new0 = rebuild_part(a->cell_adrs, rc->base_cells, &cells, false, "cells", err, err_size);
    if (!new0.v) goto done;
    new1 = rebuild_part(a->spr_adrs, rc->base_sprites, &sprites, true, "sprites", err, err_size);
    if (!new1.v) {
        free(new0.v);
        goto done;
    }
    out->part0 = new0.v;
    out->len0 = new0.n;
    out->part1 = new1.v;
    out->len1 = new1.n;
    out->new_cells = cells.n;
    out->cell_bytes = total_cell_bytes;
    ok = true;
done:
    for (size_t i = 0; i < cell_v.n; i++) free(cell_v.v[i].v);
    for (size_t i = 0; i < spr_v.n; i++) free(spr_v.v[i].v);
    VEC_FREE(&cell_v);
    VEC_FREE(&spr_v);
    return ok;
}

uint8_t *pl_spr_import_assemble(const PlDatArchive *a, const PlSprParts *p, const PlSlice repl[16], size_t *out_len, char *err,
                                size_t err_size)
{
    PlSlice parts[16];
    uint8_t *bytes;
    for (int i = 0; i < 16; i++) {
        parts[i] = a->parts[i];
        if (repl && repl[i].ptr) parts[i] = repl[i];
    }
    parts[0].ptr = p->part0;
    parts[0].len = p->len0;
    parts[1].ptr = p->part1;
    parts[1].len = p->len1;
    bytes = pl_dat_assemble(parts, out_len, err, err_size);
    if (!bytes) return NULL;
    if (*out_len > PL_SPR_IMPORT_MAX_FILE_SIZE) {
        set_err(err, err_size, "the new file would be %zu bytes, over the limit %d", *out_len, PL_SPR_IMPORT_MAX_FILE_SIZE);
        free(bytes);
        return NULL;
    }
    return bytes;
}

/* ---- the verification ---- */

typedef struct {
    int failures;
    FILE *out;
} Checks;

static void check(Checks *c, bool ok, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void check(Checks *c, bool ok, const char *fmt, ...)
{
    va_list ap;
    if (ok) return;
    c->failures++;
    fputs("FAIL: ", c->out);
    va_start(ap, fmt);
    vfprintf(c->out, fmt, ap);
    va_end(ap);
    fputc('\n', c->out);
}

/* The RGBA rotation of a source sprite, the way sprite_export --rotate-poly draws it: the render_sprite image through
 * the lib's rotation on its RGBA words. */
static PlRotResult rotate_rgba(const PlImage *im, const PlSprItem *it, char *err, int err_size)
{
    PlRotResult r = {0};
    size_t n = (size_t)im->width * (size_t)im->height;
    uint32_t *px = util_xmalloc(n * 4 + 4);
    memcpy(px, im->rgba, n * 4);
    if (!pl_spr_rotate_part(px, (int)im->width, (int)im->height, 0xff000000u, it->poly, it->npoly, it->pivot, it->angle, it->mode, &r,
                            err, err_size))
        r.p = NULL;
    free(px);
    return r;
}

/* the number of pixels in which the render `im` (origin ox, oy) and the expected picture `want` (origin wx, wy) differ,
 * both read from the sprite origin outwards, a pixel outside an image being transparent */
static int64_t compare_from_origin(const PlImage *im, const uint32_t *want, int ww, int wh, double wx, double wy)
{
    int64_t differing = 0;
    int ox = (int)im->origin_x, oy = (int)im->origin_y, wox = (int)wx, woy = (int)wy;
    int u0 = -(ox > wox ? ox : wox), v0 = -(oy > woy ? oy : woy);
    int u1 = (int)im->width - ox > ww - wox ? (int)im->width - ox : ww - wox;
    int v1 = (int)im->height - oy > wh - woy ? (int)im->height - oy : wh - woy;
    for (int v = v0; v < v1; v++)
        for (int u = u0; u < u1; u++) {
            uint32_t a = 0, b = 0;
            int ix = u + ox, iy = v + oy, wx2 = u + wox, wy2 = v + woy;
            if (ix >= 0 && iy >= 0 && ix < im->width && iy < im->height) memcpy(&a, im->rgba + ((size_t)iy * (size_t)im->width + (size_t)ix) * 4, 4);
            if (wx2 >= 0 && wy2 >= 0 && wx2 < ww && wy2 < wh) b = want[(size_t)wy2 * (size_t)ww + (size_t)wx2];
            if ((a & 0xff000000u) == 0) a = 0;
            if ((b & 0xff000000u) == 0) b = 0;
            if (a != b) differing++;
        }
    return differing;
}

/* A compose block has no RGBA rotation of a source sprite to compare with: its picture is rebuilt from the recipe on the
 * input file and the output file's sprite is read back as palette codes (bank and colour index per pixel), compared from
 * the sprite origin outwards. Equal codes mean equal pixels at every costume colour. Returns the differing pixels, or -1. */
static int64_t verify_compose(PlDatArchive *a, PlDatArchive *b, const PlSprRecipe *rc, size_t i, int spr, FILE *report, char *err, size_t err_size)
{
    PlSprRender want;
    PlIndexed got;
    int64_t differing = 0;
    int gox, goy, u0, v0, u1, v1;
    if (rc->items.v[i].image) fprintf(report, "  sprite %d (image %s):", spr, rc->items.v[i].path);
    else fprintf(report, "  sprite %d (compose on %d, %zu steps):", spr, rc->items.v[i].source, rc->items.v[i].ops.n);
    if (!pl_spr_item_render(a, rc, i, &want, err, err_size)) return -1;
    if (!pl_dat_render_sprite_indexed(b, spr, &got)) {
        fprintf(report, " no image in the output\n");
        pl_spr_render_free(&want);
        return 1;
    }
    gox = (int)got.origin_x;
    goy = (int)got.origin_y;
    u0 = -(gox > want.origin_x ? gox : want.origin_x);
    v0 = -(goy > want.origin_y ? goy : want.origin_y);
    u1 = (int)got.width - gox > want.width - want.origin_x ? (int)got.width - gox : want.width - want.origin_x;
    v1 = (int)got.height - goy > want.height - want.origin_y ? (int)got.height - goy : want.height - want.origin_y;
    for (int v = v0; v < v1; v++)
        for (int u = u0; u < u1; u++) {
            uint32_t x = 0, y = 0;
            int gx = u + gox, gy = v + goy, wx = u + want.origin_x, wy = v + want.origin_y;
            if (gx >= 0 && gy >= 0 && gx < got.width && gy < got.height) x = got.code[(size_t)gy * (size_t)got.width + (size_t)gx];
            if (wx >= 0 && wy >= 0 && wx < want.width && wy < want.height) y = want.code[(size_t)wy * (size_t)want.width + (size_t)wx];
            if (x != y) differing++;
        }
    fprintf(report, " %lld codes differ (%lldx%lld, expected %dx%d)\n", (long long)differing, (long long)got.width, (long long)got.height, want.width,
            want.height);
    pl_indexed_free(&got);
    pl_spr_render_free(&want);
    return differing;
}

int pl_spr_import_verify(PlDatArchive *a, PlDatArchive *b, size_t out_len, const PlSprRecipe *rc, const int *colors, int ncolors,
                         FILE *report, char *err, size_t err_size)
{
    Checks ck = {0, report};
    fprintf(report, "verify:\n");

    /* the new sprites against the rotation of the source sprites */
    for (size_t i = 0; i < rc->items.n; i++) {
        const PlSprItem *it = &rc->items.v[i];
        int spr = (int)rc->base_sprites + (int)i;
        if (it->compose || it->image) {
            int64_t d = verify_compose(a, b, rc, i, spr, report, err, err_size);
            if (d < 0) return -1;
            check(&ck, d == 0, "sprite %d: %lld pixels differ", spr, (long long)d);
            continue;
        }
        fprintf(report, "  sprite %d (from %d, %g deg):", spr, it->source, it->angle);
        for (int ci = 0; ci < ncolors; ci++) {
            PlImage src, got;
            PlRotResult want;
            char rerr[160];
            if (!pl_dat_render_sprite(a, it->source, colors[ci], false, NULL, 0, &src)) {
                set_err(err, err_size, "verify: source sprite %d has no image", it->source);
                return -1;
            }
            want = rotate_rgba(&src, it, rerr, sizeof rerr);
            if (!want.p) {
                set_err(err, err_size, "verify: %s", rerr);
                pl_image_free(&src);
                return -1;
            }
            if (!pl_dat_render_sprite(b, spr, colors[ci], false, NULL, 0, &got)) {
                check(&ck, false, "sprite %d has no image in the output", spr);
                fprintf(report, " color %d no image", colors[ci]);
            } else {
                int64_t d = compare_from_origin(&got, want.p, want.width, want.height, src.origin_x + want.shift_x, src.origin_y + want.shift_y);
                check(&ck, d == 0, "sprite %d color %d: %lld pixels differ", spr, colors[ci], (long long)d);
                fprintf(report, " color %d: %lld differ (%lldx%lld, expected %dx%d)", colors[ci], (long long)d, (long long)got.width,
                        (long long)got.height, want.width, want.height);
                pl_image_free(&got);
            }
            pl_spr_rot_free(&want);
            pl_image_free(&src);
        }
        fprintf(report, "\n");
    }

    /* the old sprites and cells */
    {
        int64_t n_old = rc->base_sprites, same = 0, bad = 0;
        for (int64_t s = 0; s < n_old; s++) {
            PlImage x, y;
            bool hx = pl_dat_render_sprite(a, s, 0, false, NULL, 0, &x), hy = pl_dat_render_sprite(b, s, 0, false, NULL, 0, &y);
            bool eq = hx == hy;
            if (eq && hx) {
                eq = x.width == y.width && x.height == y.height && x.origin_x == y.origin_x && x.origin_y == y.origin_y &&
                     !memcmp(x.rgba, y.rgba, (size_t)x.width * (size_t)x.height * 4);
            }
            if (hx) pl_image_free(&x);
            if (hy) pl_image_free(&y);
            if (eq) same++;
            else bad++;
        }
        check(&ck, bad == 0, "%lld old sprites render differently", (long long)bad);
        fprintf(report, "  old sprites 0-%lld at colour 0: %lld identical, %lld different\n", (long long)n_old - 1, (long long)same,
                (long long)bad);
        check(&ck, pl_dat_spr_count(b) == rc->base_sprites + (long)rc->items.n, "sprite count %lld", (long long)pl_dat_spr_count(b));
        check(&ck, pl_dat_cell_count(b) >= rc->base_cells, "cell count %lld below the base", (long long)pl_dat_cell_count(b));
    }
    {
        int parts_same = 1;
        for (int i = 2; i < 16; i++)
            if (a->parts[i].len != b->parts[i].len || (a->parts[i].len && memcmp(a->parts[i].ptr, b->parts[i].ptr, a->parts[i].len))) {
                parts_same = 0;
                check(&ck, false, "part %d differs", i);
            }
        fprintf(report, "  parts 2-15 byte-identical: %s\n", parts_same ? "yes" : "NO");
    }
    {
        /* the old cells' bytes: each old cell's header and data are the input's */
        int64_t bad = 0;
        for (long c = 0; c < rc->base_cells; c++) {
            PlCell ca = pl_dat_decode_cell(a, c), cb = pl_dat_decode_cell(b, c);
            if (ca.w != cb.w || ca.h != cb.h || (ca.idx && memcmp(ca.idx, cb.idx, (size_t)ca.w * (size_t)ca.h))) bad++;
        }
        check(&ck, bad == 0, "%lld old cells decode differently", (long long)bad);
        fprintf(report, "  old cells 0-%ld decode identically: %s\n", rc->base_cells - 1, bad ? "NO" : "yes");
    }
    {
        /* every new cell's shape, by the rules of sprite_tex_set */
        int64_t n = pl_dat_cell_count(b), bad = 0;
        int64_t tiles_over = 0;
        for (int64_t c = rc->base_cells; c < n; c++) {
            const uint8_t *h = b->cell_adrs.ptr + rd_u32(b->cell_adrs.ptr + (size_t)c * 4);
            if (!pl_spr_cell_tiles(h[2], h[3])) bad++;
        }
        for (size_t i = 0; i < rc->items.n; i++)
            if (sprite_tiles(b, (int)rc->base_sprites + (int)i) < 0 || sprite_tiles(b, (int)rc->base_sprites + (int)i) > 0x180) tiles_over++;
        check(&ck, bad == 0, "%lld new cells have a shape sprite_tex_set refuses", (long long)bad);
        check(&ck, tiles_over == 0, "%lld new sprites need more than 0x180 tiles", (long long)tiles_over);
        fprintf(report, "  new cells %lld-%lld: %lld refused by the shape rules; sprites over 0x180 tiles: %lld\n", (long long)rc->base_cells,
                (long long)n - 1, (long long)bad, (long long)tiles_over);
    }
    check(&ck, out_len < PL_SPR_IMPORT_MAX_FILE_SIZE, "the output is %zu bytes, over the limit %d", out_len, PL_SPR_IMPORT_MAX_FILE_SIZE);
    fprintf(report, "  output size %zu bytes (limit %d, the game's buffer 0x145000)\n", out_len, PL_SPR_IMPORT_MAX_FILE_SIZE);
    fprintf(report, "verify: %s\n", ck.failures ? "FAILED" : "all checks passed");
    return ck.failures;
}
