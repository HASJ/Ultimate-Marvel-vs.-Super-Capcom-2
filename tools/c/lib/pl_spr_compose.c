/* pl_spr_compose: the picture of one recipe item (see pl_spr_import.h): a `sprite` line is the source sprite with one
 * polygon turned, a compose block is the base sprite's image taken through its steps in order. All on palette codes
 * (bank << 4 | colour index), so every pixel keeps its palette line and colour index and no value is ever blended. */
#include <stdarg.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "pl_spr_import.h"
#include "png_read.h"

static void set_err(char *err, size_t err_size, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void set_err(char *err, size_t err_size, const char *fmt, ...)
{
    va_list ap;
    if (!err || !err_size) return;
    va_start(ap, fmt);
    vsnprintf(err, err_size, fmt, ap);
    va_end(ap);
}

void pl_spr_render_free(PlSprRender *r)
{
    free(r->code);
    memset(r, 0, sizeof *r);
}

/* ---- the canvas: x0, y0 are the canvas coordinates of the top-left pixel ---- */

typedef struct {
    int x0, y0, w, h;
    uint32_t *p;
} Canvas;

static uint32_t *cv_at(const Canvas *c, int x, int y)
{
    return c->p + (size_t)(y - c->y0) * (size_t)c->w + (size_t)(x - c->x0);
}

/* grows the canvas to contain the rectangle [x0, x1) x [y0, y1) */
static void cv_grow(Canvas *c, int x0, int y0, int x1, int y1)
{
    int nx0 = x0 < c->x0 ? x0 : c->x0, ny0 = y0 < c->y0 ? y0 : c->y0;
    int nx1 = x1 > c->x0 + c->w ? x1 : c->x0 + c->w, ny1 = y1 > c->y0 + c->h ? y1 : c->y0 + c->h;
    Canvas n;
    if (nx0 == c->x0 && ny0 == c->y0 && nx1 == c->x0 + c->w && ny1 == c->y0 + c->h) return;
    n.x0 = nx0;
    n.y0 = ny0;
    n.w = nx1 - nx0;
    n.h = ny1 - ny0;
    n.p = util_xcalloc((size_t)n.w * (size_t)n.h, sizeof *n.p);
    for (int y = 0; y < c->h; y++) memcpy(cv_at(&n, c->x0, c->y0 + y), c->p + (size_t)y * (size_t)c->w, (size_t)c->w * sizeof *n.p);
    free(c->p);
    *c = n;
}

static bool in_poly(const PlPt *v, int n, double x, double y)
{
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++)
        if ((v[i].y > y) != (v[j].y > y) && x < (v[j].x - v[i].x) * (y - v[i].y) / (v[j].y - v[i].y) + v[i].x) in = !in;
    return in;
}

static PlPt *poly_shifted(const PlPt *poly, int n, double dx, double dy)
{
    PlPt *q = util_xmalloc((size_t)n * sizeof *q);
    for (int i = 0; i < n; i++) {
        q[i].x = poly[i].x + dx;
        q[i].y = poly[i].y + dy;
    }
    return q;
}

/* ---- the steps ---- */

/* a part cut loose from a picture: w by h codes whose top-left pixel is the pixel (x0, y0) of the picture it was cut from */
typedef struct {
    int x0, y0, w, h;
    uint32_t *p;
} Part;

/* Turns the part around the pivot (in the coordinates of the picture it was cut from) and draws it on the canvas, moved by
 * (dx, dy): over what is there or, with `behind`, only where the canvas is still empty. Frees the part. */
static bool place_part(Canvas *c, Part *part, const PlPt *poly, int npoly, PlPt pivot, double angle, PlRotMode mode, int dx, int dy, bool behind,
                       char *err, size_t err_size, size_t lineno, const char *what)
{
    int minx = 1 << 30, miny = 1 << 30, maxx = -(1 << 30), maxy = -(1 << 30);
    if (angle != 0) {
        /* the part alone is in the image, so the turn leaves nothing behind but the turned part */
        PlRotResult r = {0};
        char rerr[160];
        PlPt *q = poly_shifted(poly, npoly, -part->x0, -part->y0);
        PlPt pv = {pivot.x - part->x0, pivot.y - part->y0};
        bool ok = pl_spr_rotate_part(part->p, part->w, part->h, 0xffffffffu, q, npoly, pv, angle, mode, &r, rerr, (int)sizeof rerr);
        free(q);
        free(part->p);
        part->p = NULL;
        if (!ok) {
            set_err(err, err_size, "line %zu: %s: %s", lineno, what, rerr);
            return false;
        }
        part->p = r.p;
        part->w = r.width;
        part->h = r.height;
        part->x0 -= r.shift_x;
        part->y0 -= r.shift_y;
    }
    for (int y = 0; y < part->h; y++)
        for (int x = 0; x < part->w; x++)
            if (part->p[(size_t)y * (size_t)part->w + (size_t)x]) {
                if (x < minx) minx = x;
                if (x > maxx) maxx = x;
                if (y < miny) miny = y;
                if (y > maxy) maxy = y;
            }
    if (maxx >= minx) {
        int offx = part->x0 + dx, offy = part->y0 + dy;
        cv_grow(c, minx + offx, miny + offy, maxx + 1 + offx, maxy + 1 + offy);
        for (int y = miny; y <= maxy; y++)
            for (int x = minx; x <= maxx; x++) {
                uint32_t p = part->p[(size_t)y * (size_t)part->w + (size_t)x];
                uint32_t *d;
                if (!p) continue;
                d = cv_at(c, x + offx, y + offy);
                if (behind && *d) continue;
                *d = p;
            }
    }
    free(part->p);
    part->p = NULL;
    return true;
}

/* whether a step with the colour filter `only` (0: none) takes the pixel */
static bool taken(uint32_t code, unsigned only)
{
    return !only || (only >> (code & 15) & 1);
}

/* the visible pixels of the canvas inside the polygon (and of the filter's colours), taken off the canvas; false when there is none */
static bool cut_canvas(Canvas *c, const PlPt *poly, int npoly, unsigned only, Part *part)
{
    int n = 0;
    part->x0 = c->x0;
    part->y0 = c->y0;
    part->w = c->w;
    part->h = c->h;
    part->p = util_xcalloc((size_t)c->w * (size_t)c->h, sizeof *part->p);
    for (int y = 0; y < c->h; y++)
        for (int x = 0; x < c->w; x++) {
            uint32_t *p = c->p + (size_t)y * (size_t)c->w + (size_t)x;
            if (*p && taken(*p, only) && in_poly(poly, npoly, c->x0 + x + 0.5, c->y0 + y + 0.5)) {
                part->p[(size_t)y * (size_t)c->w + (size_t)x] = *p;
                *p = 0;
                n++;
            }
        }
    if (!n) {
        free(part->p);
        part->p = NULL;
    }
    return n > 0;
}

/* turn and move: a part of the canvas itself, turned around the pivot or shifted */
static bool op_turn_move(Canvas *c, const PlSprOp *op, char *err, size_t err_size)
{
    Part part;
    const char *what = op->kind == PL_OP_TURN ? "turn" : "move";
    if (!cut_canvas(c, op->poly, op->npoly, op->only, &part)) {
        set_err(err, err_size, "line %zu: %s: the polygon covers no visible pixel", op->lineno, what);
        return false;
    }
    if (op->kind == PL_OP_TURN) return place_part(c, &part, op->poly, op->npoly, op->pivot, op->angle, op->mode, 0, 0, op->behind, err, err_size, op->lineno, what);
    return place_part(c, &part, op->poly, op->npoly, op->pivot, 0, PL_ROT_NEAREST, op->x, op->y, op->behind, err, err_size, op->lineno, what);
}

static bool op_erase(Canvas *c, const PlSprOp *op, char *err, size_t err_size)
{
    Part part;
    if (!cut_canvas(c, op->poly, op->npoly, op->only, &part)) {
        set_err(err, err_size, "line %zu: erase: the polygon covers no visible pixel", op->lineno);
        return false;
    }
    free(part.p);
    return true;
}

/* stripes: the pixel columns whose x modulo the period is one of the residues are made transparent, over the whole canvas */
static bool op_stripes(Canvas *c, const PlSprOp *op, char *err, size_t err_size)
{
    bool any = false;
    for (int x = c->x0; x < c->x0 + c->w; x++) {
        int r = ((x % op->x) + op->x) % op->x;
        if (!strchr(op->text, '0' + r)) continue;
        for (int y = c->y0; y < c->y0 + c->h; y++) {
            uint32_t *q = cv_at(c, x, y);
            if (*q) any = true;
            *q = 0;
        }
    }
    if (!any) {
        set_err(err, err_size, "line %zu: stripes: the columns cover no visible pixel", op->lineno);
        return false;
    }
    return true;
}

/* row: hand-set pixels, one character per pixel from (x, y) to the right */
static void op_row(Canvas *c, const PlSprOp *op, int bank)
{
    int n = (int)strlen(op->text);
    for (int i = 0; i < n; i++) {
        char ch = op->text[i];
        uint32_t code;
        if (ch == '.') continue;
        code = (uint32_t)(ch <= '9' ? ch - '0' : ch - 'a' + 10);
        if (code) {
            code |= (uint32_t)bank << 4;
            cv_grow(c, op->x + i, op->y, op->x + i + 1, op->y + 1);
        } else if (op->x + i < c->x0 || op->y < c->y0 || op->x + i >= c->x0 + c->w || op->y >= c->y0 + c->h) {
            continue; /* nothing to clear outside the canvas */
        }
        *cv_at(c, op->x + i, op->y) = code;
    }
}

static bool render_item(PlDatArchive *a, const PlSprRecipe *rc, size_t i, PlSprRender *out, char *err, size_t err_size);

/* paste: a part of another sprite. The source is an original sprite (its image's pixels) or a sprite an earlier item of the
 * recipe makes (that item's coordinates, as sprite_export --recipe numbers its grid). */
static bool op_paste(PlDatArchive *a, const PlSprRecipe *rc, size_t item, Canvas *c, const PlSprOp *op, char *err, size_t err_size)
{
    Part part;
    PlPt *poly = op->poly, pivot = op->pivot;
    uint32_t *src;
    int sw, sh, sx0 = 0, sy0 = 0, visible = 0;
    bool ok;
    if (op->source >= rc->base_sprites) {
        PlSprRender r;
        size_t k = (size_t)(op->source - rc->base_sprites);
        if (k >= item) {
            set_err(err, err_size, "line %zu: paste: sprite %d is not an original sprite nor one an earlier item of the recipe makes", op->lineno,
                    op->source);
            return false;
        }
        if (!render_item(a, rc, k, &r, err, err_size)) return false;
        src = r.code;
        sw = r.width;
        sh = r.height;
        sx0 = r.cx0;
        sy0 = r.cy0;
    } else {
        PlIndexed ix;
        if (!pl_dat_render_sprite_indexed(a, op->source, &ix)) {
            set_err(err, err_size, "line %zu: paste: source sprite %d has no image", op->lineno, op->source);
            return false;
        }
        src = ix.code;
        sw = (int)ix.width;
        sh = (int)ix.height;
    }
    part.x0 = sx0;
    part.y0 = sy0;
    part.w = sw;
    part.h = sh;
    part.p = util_xcalloc((size_t)sw * (size_t)sh, sizeof *part.p);
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) {
            uint32_t p = src[(size_t)y * (size_t)sw + (size_t)x];
            if (p && taken(p, op->only) && in_poly(op->poly, op->npoly, sx0 + x + 0.5, sy0 + y + 0.5)) {
                part.p[(size_t)y * (size_t)sw + (size_t)x] = p;
                visible++;
            }
        }
    free(src);
    if (!visible) {
        set_err(err, err_size, "line %zu: paste: the polygon covers no visible pixel of sprite %d", op->lineno, op->source);
        free(part.p);
        return false;
    }
    if (op->flip) {
        /* mirrored left to right around the pivot: the pixel x goes to 2 * pivot.x - 1 - x, and the polygon with it */
        int m = (int)lround(2 * op->pivot.x) - 1, nx0 = m - (sx0 + sw - 1);
        for (int y = 0; y < sh; y++)
            for (int x = 0; x < sw / 2; x++) {
                uint32_t *l = part.p + (size_t)y * (size_t)sw + (size_t)x, *r = part.p + (size_t)y * (size_t)sw + (size_t)(sw - 1 - x), t = *l;
                *l = *r;
                *r = t;
            }
        part.x0 = nx0;
        poly = util_xmalloc((size_t)op->npoly * sizeof *poly);
        for (int k = 0; k < op->npoly; k++) {
            poly[k].x = m + 1 - op->poly[k].x;
            poly[k].y = op->poly[k].y;
        }
        pivot.x = m + 1 - op->pivot.x;
    }
    /* the pivot lands on `at` (the turn leaves it where it is) */
    ok = place_part(c, &part, poly, op->npoly, pivot, op->angle, op->mode, (int)lround(op->at.x - pivot.x), (int)lround(op->at.y - pivot.y),
                    op->behind, err, err_size, op->lineno, "paste");
    if (poly != op->poly) free(poly);
    return ok;
}

/* the palette bank most of the visible pixels use */
static int main_bank(const uint32_t *code, size_t n)
{
    size_t count[64] = {0};
    int best = 0;
    for (size_t i = 0; i < n; i++)
        if (code[i]) count[(code[i] >> 4) & 63]++;
    for (int b = 1; b < 64; b++)
        if (count[b] > count[best]) best = b;
    return best;
}

/* an `image` item: the PNG file read, its opaque pixels turned into palette codes and the picture (mirrored when asked)
 * cropped to its visible pixels. A pixel must be fully opaque or fully transparent; a colour that is not in the item's
 * `colors` list (or, without a list, in palette line `bank` of the input at costume colour 0) is an error naming the pixel. A colour
 * the line has at two indices takes the lower, or the higher where the item's `alt=` mask PNG is opaque at that pixel. */
static bool render_image(PlDatArchive *a, const PlSprRecipe *rc, const PlSprItem *it, PlSprRender *out, char *err, size_t err_size)
{
    PngImage png, alt;
    char *path = pl_spr_image_path(rc, it);
    char perr[200];
    bool have_alt = false;
    const PlPalLine *line = pl_dat_palette_line(a, (int64_t)it->bank << 4, 0, true, 0);
    uint32_t *code;
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
    bool ok = true;

    if (!png_read_file(path, &png, perr, sizeof perr)) {
        set_err(err, err_size, "image %s: %s", it->path, perr);
        free(path);
        return false;
    }
    free(path);
    if (it->alt) {
        char *ap = rc->dir ? util_path_join(rc->dir, it->alt) : util_xstrdup(it->alt);
        bool good = png_read_file(ap, &alt, perr, sizeof perr);
        free(ap);
        if (!good) {
            set_err(err, err_size, "image %s: alt= %s: %s", it->path, it->alt, perr);
            png_image_free(&png);
            return false;
        }
        if (alt.width != png.width || alt.height != png.height) {
            set_err(err, err_size, "image %s: alt= %s is %dx%d, the picture %dx%d", it->path, it->alt, alt.width, alt.height, png.width, png.height);
            png_image_free(&alt);
            png_image_free(&png);
            return false;
        }
        have_alt = true;
    }
    code = util_xcalloc((size_t)png.width * (size_t)png.height, sizeof *code);
    for (int y = 0; y < png.height && ok; y++)
        for (int x = 0; x < png.width && ok; x++) {
            const uint8_t *p = png.rgba + ((size_t)y * (size_t)png.width + (size_t)x) * 4;
            uint32_t rgb = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | p[2];
            int idx = 0;
            if (p[3] == 0) continue;
            if (p[3] != 255) {
                set_err(err, err_size, "image %s: pixel %d,%d is partly transparent (alpha %d): a pixel is opaque or transparent", it->path, x, y, p[3]);
                ok = false;
                break;
            }
            for (int k = 0; k < it->nmap && !idx; k++)
                if (it->map_rgb[k] == rgb) idx = it->map_idx[k];
            if (idx) {
                /* mapped by hand */
            } else if (it->ncolors) {
                for (int k = 0; k < it->ncolors && !idx; k++)
                    if (it->colors[k] == rgb) idx = k + 1;
            } else {
                bool hi = have_alt && alt.rgba[((size_t)y * (size_t)png.width + (size_t)x) * 4 + 3] != 0;
                for (int n = 1; n < 16 && !idx; n++) {
                    int k = hi ? 16 - n : n;
                    if (line->c[k].r == p[0] && line->c[k].g == p[1] && line->c[k].b == p[2]) idx = k;
                }
            }
            if (!idx) {
                set_err(err, err_size, "image %s: pixel %d,%d has colour %06X, which is not in %s", it->path, x, y, (unsigned)rgb,
                        it->ncolors ? "the colors= list or map=" : "map= or the palette line of the bank (colors at costume 0)");
                ok = false;
                break;
            }
            code[(size_t)y * (size_t)png.width + (size_t)x] = (uint32_t)idx | ((uint32_t)it->bank << 4);
        }
    if (ok && it->flip)
        for (int y = 0; y < png.height; y++)
            for (int x = 0; x < png.width / 2; x++) {
                uint32_t *l = code + (size_t)y * (size_t)png.width + (size_t)x, *r = code + (size_t)y * (size_t)png.width + (size_t)(png.width - 1 - x), t = *l;
                *l = *r;
                *r = t;
            }
    if (ok) {
        for (int y = 0; y < png.height; y++)
            for (int x = 0; x < png.width; x++)
                if (code[(size_t)y * (size_t)png.width + (size_t)x]) {
                    if (x < x0) x0 = x;
                    if (x + 1 > x1) x1 = x + 1;
                    if (y < y0) y0 = y;
                    if (y + 1 > y1) y1 = y + 1;
                }
        if (x1 <= x0) {
            set_err(err, err_size, "image %s: no visible pixel", it->path);
            ok = false;
        }
    }
    if (ok) {
        out->width = x1 - x0;
        out->height = y1 - y0;
        out->code = util_xmalloc((size_t)out->width * (size_t)out->height * sizeof *out->code);
        for (int y = 0; y < out->height; y++)
            memcpy(out->code + (size_t)y * (size_t)out->width, code + (size_t)(y0 + y) * (size_t)png.width + (size_t)x0, (size_t)out->width * sizeof *out->code);
        out->origin_x = (it->flip ? png.width - it->ox : it->ox) - x0;
        out->origin_y = it->oy - y0;
        out->cx0 = x0;
        out->cy0 = y0;
    }
    free(code);
    if (have_alt) png_image_free(&alt);
    png_image_free(&png);
    return ok;
}

char *pl_spr_image_path(const PlSprRecipe *rc, const PlSprItem *it)
{
    return rc->dir ? util_path_join(rc->dir, it->path) : util_xstrdup(it->path);
}

static bool render_item(PlDatArchive *a, const PlSprRecipe *rc, size_t i, PlSprRender *out, char *err, size_t err_size)
{
    const PlSprItem *it = &rc->items.v[i];
    PlIndexed ix;
    int item_x0 = 0, item_y0 = 0;
    memset(out, 0, sizeof *out);
    if (it->image) return render_image(a, rc, it, out, err, err_size);
    if (it->source >= rc->base_sprites) {
        /* a compose block on a sprite an earlier item makes (an image item, say): that item's picture is the canvas, in its own
         * coordinates (canvas x0,y0 = its cx0,cy0), with its origin */
        PlSprRender r;
        size_t k = (size_t)(it->source - rc->base_sprites);
        if (!it->compose || k >= i) {
            set_err(err, err_size, "source sprite %d is not an original sprite (base %ld)%s", it->source, rc->base_sprites,
                    it->compose ? " nor one an earlier item of the recipe makes" : "");
            return false;
        }
        if (!render_item(a, rc, k, &r, err, err_size)) return false;
        ix.code = r.code;
        ix.width = (uint32_t)r.width;
        ix.height = (uint32_t)r.height;
        ix.origin_x = (int32_t)(r.origin_x + r.cx0);
        ix.origin_y = (int32_t)(r.origin_y + r.cy0);
        item_x0 = r.cx0;
        item_y0 = r.cy0;
    } else if (!pl_dat_render_sprite_indexed(a, it->source, &ix)) {
        set_err(err, err_size, "source sprite %d has no image", it->source);
        return false;
    }
    if (!it->compose) {
        PlRotResult rot;
        char rerr[160];
        if (!pl_spr_rotate_part(ix.code, (int)ix.width, (int)ix.height, 0xffffffffu, it->poly, it->npoly, it->pivot, it->angle, it->mode, &rot,
                                rerr, (int)sizeof rerr)) {
            set_err(err, err_size, "sprite %d: %s", it->source, rerr);
            pl_indexed_free(&ix);
            return false;
        }
        out->width = rot.width;
        out->height = rot.height;
        out->code = rot.p;
        out->origin_x = (int)ix.origin_x + rot.shift_x;
        out->origin_y = (int)ix.origin_y + rot.shift_y;
        out->cx0 = -rot.shift_x;
        out->cy0 = -rot.shift_y;
        pl_indexed_free(&ix);
        return true;
    }
    {
        Canvas c;
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30);
        int ox = (int)ix.origin_x, oy = (int)ix.origin_y; /* the origin, in canvas coordinates */
        int bank = main_bank(ix.code, (size_t)ix.width * (size_t)ix.height);
        bool ok = true;
        c.x0 = item_x0;
        c.y0 = item_y0;
        c.w = (int)ix.width;
        c.h = (int)ix.height;
        c.p = util_xmalloc((size_t)c.w * (size_t)c.h * sizeof *c.p);
        memcpy(c.p, ix.code, (size_t)c.w * (size_t)c.h * sizeof *c.p);
        pl_indexed_free(&ix);
        for (size_t k = 0; k < it->ops.n && ok; k++) {
            const PlSprOp *op = &it->ops.v[k];
            switch (op->kind) {
            case PL_OP_TURN:
            case PL_OP_MOVE: ok = op_turn_move(&c, op, err, err_size); break;
            case PL_OP_ERASE: ok = op_erase(&c, op, err, err_size); break;
            case PL_OP_STRIPES: ok = op_stripes(&c, op, err, err_size); break;
            case PL_OP_PASTE: ok = op_paste(a, rc, i, &c, op, err, err_size); break;
            case PL_OP_BANK: bank = op->x; break;
            case PL_OP_ROW: op_row(&c, op, bank); break;
            case PL_OP_ORIGIN:
                ox = op->x;
                oy = op->y;
                break;
            }
        }
        if (ok) {
            for (int y = 0; y < c.h; y++)
                for (int x = 0; x < c.w; x++)
                    if (c.p[(size_t)y * (size_t)c.w + (size_t)x]) {
                        if (c.x0 + x < x0) x0 = c.x0 + x;
                        if (c.x0 + x + 1 > x1) x1 = c.x0 + x + 1;
                        if (c.y0 + y < y0) y0 = c.y0 + y;
                        if (c.y0 + y + 1 > y1) y1 = c.y0 + y + 1;
                    }
            if (x1 <= x0) {
                set_err(err, err_size, "the compose block of sprite %d ends with no pixel", it->source);
                ok = false;
            }
        }
        if (ok) {
            out->width = x1 - x0;
            out->height = y1 - y0;
            out->code = util_xmalloc((size_t)out->width * (size_t)out->height * sizeof *out->code);
            for (int y = 0; y < out->height; y++)
                memcpy(out->code + (size_t)y * (size_t)out->width, cv_at(&c, x0, y0 + y), (size_t)out->width * sizeof *out->code);
            out->origin_x = ox - x0;
            out->origin_y = oy - y0;
            out->cx0 = x0;
            out->cy0 = y0;
        }
        free(c.p);
        return ok;
    }
}

bool pl_spr_item_render(PlDatArchive *a, const PlSprRecipe *rc, size_t i, PlSprRender *out, char *err, size_t err_size)
{
    return render_item(a, rc, i, out, err, err_size);
}

uint8_t *pl_spr_codes_to_rgba(const PlDatArchive *a, const uint32_t *code, int w, int h, int color)
{
    uint8_t *rgba = util_xcalloc((size_t)w * (size_t)h, 4);
    for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
        uint32_t cd = code[i];
        const PlPalLine *pal;
        PlRgba c;
        if (!cd) continue;
        pal = pl_dat_palette_line(a, (int64_t)((cd >> 4) << 4), color, true, 0);
        c = pal->c[cd & 15];
        rgba[i * 4] = c.r;
        rgba[i * 4 + 1] = c.g;
        rgba[i * 4 + 2] = c.b;
        rgba[i * 4 + 3] = c.a;
    }
    return rgba;
}
