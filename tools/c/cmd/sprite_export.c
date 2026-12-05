/* sprite_export: renders sprites of a PLxx_DAT.BIN to PNG files, for looking at them and for trying a rotation of one
 * part of a sprite (the arm of a firing pose) around a pivot, without touching the archive.
 *
 *   sprite_export --dat FILE (--spr N[,N...|A-B] | --anim GROUP:ANIM) --out DIR [--color IDX] [--scale K] [--grid N]
 *                 [--codes] [--rotate-poly "x,y;x,y;..." --pivot x,y --angle DEG [--rot-mode nearest|rotsprite|both]]
 *                 [--poly-preview]
 *   sprite_export --dat FILE --recipe FILE --out DIR [--spr N[,N...|A-B]] [--color IDX] [--scale K] [--grid N] [--codes]
 *
 * Per sprite it writes DIR/spr_<hex4>.png at 1x and, when K > 1, DIR/spr_<hex4>_x<K>.png. --grid N draws a thin line
 * every N source pixels on the scaled copy (which is then drawn over a grey background, with the coordinates written
 * along the top and the left edge and the sprite's origin marked), so coordinates can be read off. One line per sprite
 * is printed: number, width, height, origin (the anchor, in pixels from the image's top-left corner).
 *
 * --codes also writes DIR/spr_<hex4>.txt: the picture as text, one character per pixel (`.` transparent, a hex digit the
 * colour index, `:` a pixel of another palette bank), one grid per palette bank, with the pixel coordinates along the top
 * and the left edge. It is what the `row` lines of a recipe are written from.
 *
 * --recipe FILE shows the sprites a recipe (data/sprites/char_XX.txt, the input of sprite_import) adds, made in memory
 * from the --dat file: nothing is written to the archive. They are numbered from the recipe's base_sprites on, and --spr
 * then picks among them. The grid of the scaled copy and the --codes text are numbered in the coordinates the recipe's
 * steps use (the canvas of a compose block, the source image's pixels for a sprite line), and the printed line adds where
 * the picture's top-left pixel is in those coordinates.
 *
 * --anim GROUP:ANIM (decimal) prints the rows of that animation of the character (the sprite, duration and attack of
 * each row, from the frame data of the same archive) and takes its sprites, in row order, instead of --spr. Morrigan's
 * Soul Fist is group 21 (Char_Special), anim = the strength (see the report of the run, not this comment).
 *
 * --rotate-poly: the pixels inside the polygon (source pixels of the 1x image) are cut out (they become transparent),
 * turned around --pivot by --angle (positive = counter-clockwise on screen: the arm goes up when she faces right) and
 * drawn back over the rest. The canvas grows to keep the pixels that leave it; the new size and the origin shift are
 * printed. No colour is ever blended: each output pixel is one of the source pixels' exact RGBA values.
 *   nearest   inverse-mapped nearest neighbour.
 *   rotsprite the cut part is scaled 8x by three Scale2x (EPX) passes, rotated by nearest neighbour, then point-sampled
 *             down by 8.
 * The rotation is in lib/pl_spr_rot.c, which tools/c/cmd/sprite_import.c also uses, on palette codes.
 * The result is DIR/spr_<hex4>_rot<angle>_<mode>.png (and its _x<K> copy). --poly-preview writes
 * DIR/spr_<hex4>_poly_x<K>.png: the scaled picture with the polygon and the pivot drawn on it, not rotated.
 * An error prints one line to stderr and exits with status 1; a bad command line exits with status 2. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_data.h"
#include "pl_dat.h"
#include "pl_spr_import.h"
#include "pl_spr_rot.h"
#include "util.h"

static const char *const USAGE =
    "usage: sprite_export --dat FILE (--spr N[,N...|A-B] | --anim GROUP:ANIM) --out DIR [--color IDX] [--scale K] [--grid N]\n"
    "                     [--codes] [--rotate-poly \"x,y;x,y;...\" --pivot x,y --angle DEG [--rot-mode nearest|rotsprite|both]]\n"
    "                     [--poly-preview]\n"
    "       sprite_export --dat FILE --recipe FILE --out DIR [--spr N[,N...|A-B]] [--color IDX] [--scale K] [--grid N] [--codes]\n";

static _Noreturn void usage_error(const char *fmt, const char *arg)
{
    fputs(USAGE, stderr);
    fputs("sprite_export: error: ", stderr);
    fprintf(stderr, fmt, arg);
    fputc('\n', stderr);
    exit(2);
}

typedef struct {
    int w, h;
    uint8_t *p; /* w * h * 4 */
} Img;

typedef PlPt Pt;

static Img img_new(int w, int h)
{
    Img im;
    im.w = w;
    im.h = h;
    im.p = util_xcalloc((size_t)w * (size_t)h * 4, 1);
    return im;
}

static void img_free(Img *im)
{
    free(im->p);
    im->p = NULL;
}

static uint8_t *px_at(const Img *im, int x, int y)
{
    return im->p + ((size_t)y * (size_t)im->w + (size_t)x) * 4;
}


static void write_png(const char *dir, const char *name, const Img *im)
{
    size_t n;
    uint8_t *png = pl_dat_rgba_to_png_bytes(im->w, im->h, im->p, &n);
    char *path = util_path_join(dir, name);
    if (!util_write_bytes(path, png, n)) util_die("cannot write %s", path);
    free(path);
    free(png);
}

/* ---- scaling, drawing ---- */

static Img scale_nearest(const Img *im, int k)
{
    PlImage s;
    Img o;
    pl_dat_scale_rgba_nearest(im->w, im->h, im->p, 0, 0, k, k, &s);
    o.w = (int)s.width;
    o.h = (int)s.height;
    o.p = s.rgba;
    return o;
}

static void put_over(Img *im, int x, int y, const uint8_t col[3], int alpha /* 0..255 */)
{
    uint8_t *p;
    if (x < 0 || y < 0 || x >= im->w || y >= im->h) return;
    p = px_at(im, x, y);
    for (int c = 0; c < 3; c++) p[c] = (uint8_t)((p[c] * (255 - alpha) + col[c] * alpha + 127) / 255);
}

/* Fills the transparent pixels with a grey, so a drawn overlay shows on a viewer's transparent background. */
static void flatten_on_grey(Img *im)
{
    for (int i = 0; i < im->w * im->h; i++) {
        uint8_t *p = im->p + (size_t)i * 4;
        if (p[3] == 0) {
            p[0] = p[1] = p[2] = 190;
            p[3] = 255;
        }
    }
}

static void draw_line(Img *im, double x0, double y0, double x1, double y1, const uint8_t col[3])
{
    double dx = x1 - x0, dy = y1 - y0;
    int steps = (int)(fmax(fabs(dx), fabs(dy)) + 1);
    for (int i = 0; i <= steps; i++) {
        double t = (double)i / steps;
        put_over(im, (int)floor(x0 + dx * t), (int)floor(y0 + dy * t), col, 255);
    }
}

static const char *const DIGITS[10] = {"111101101101111", "010110010010111", "111001111100111", "111001111001111", "101101111001001",
                                       "111100111001111", "111100111101111", "111001001001001", "111101111101111", "111101111001111"};

static void draw_number(Img *im, int x, int y, int v, int scale)
{
    static const uint8_t black[3] = {0, 0, 0}, white[3] = {255, 255, 255};
    char buf[16];
    int n = snprintf(buf, sizeof buf, "%d", v);
    /* a white backing, then black digits */
    for (int by = -1; by <= 5 * scale; by++)
        for (int bx = -1; bx <= n * 4 * scale; bx++) put_over(im, x + bx, y + by, white, 255);
    for (int i = 0; i < n; i++) {
        int d = buf[i] == '-' ? -1 : buf[i] - '0';
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < 3; c++) {
                bool on = d < 0 ? r == 2 : DIGITS[d][r * 3 + c] == '1';
                if (!on) continue;
                for (int sy = 0; sy < scale; sy++)
                    for (int sx = 0; sx < scale; sx++) put_over(im, x + (i * 4 + c) * scale + sx, y + r * scale + sy, black, 255);
            }
    }
}

static void draw_cross(Img *im, double x, double y, int r, const uint8_t col[3])
{
    draw_line(im, x - r, y, x + r, y, col);
    draw_line(im, x, y - r, x, y + r, col);
}

/* The grid on a copy scaled by k of a source image: a line every n source pixels, numbered in source pixels. (gx, gy) is the
 * coordinate of the image's top-left pixel in the numbering (0, 0 for a sprite as it is; a recipe's picture starts where its
 * compose canvas does). */
static void draw_grid(Img *sc, int k, int n, double origin_x, double origin_y, int gx, int gy)
{
    static const uint8_t blue[3] = {0, 70, 255}, orange[3] = {255, 120, 0};
    int stride = 1;
    int spacing = n * k;
    int maxdigits = 3;
    while (stride * spacing < maxdigits * 4 * 2 + 4) stride++;
    int cx0 = (int)ceil((double)gx / n) * n, cy0 = (int)ceil((double)gy / n) * n;
    for (int c = cx0; (c - gx) * k <= sc->w; c += n) {
        bool major = (((c / n) % 4) + 4) % 4 == 0;
        for (int y = 0; y < sc->h; y++) put_over(sc, (c - gx) * k, y, blue, major ? 200 : 90);
    }
    for (int c = cy0; (c - gy) * k <= sc->h; c += n) {
        bool major = (((c / n) % 4) + 4) % 4 == 0;
        for (int x = 0; x < sc->w; x++) put_over(sc, x, (c - gy) * k, blue, major ? 200 : 90);
    }
    for (int c = cx0, i = 0; (c - gx) * k < sc->w; c += n, i++)
        if (i % stride == 0) draw_number(sc, (c - gx) * k + 2, 2, c, 2);
    for (int c = cy0 + (cy0 == gy ? n : 0), i = 1; (c - gy) * k < sc->h; c += n, i++)
        if (i % stride == 0) draw_number(sc, 2, (c - gy) * k + 2, c, 2);
    draw_cross(sc, origin_x * k, origin_y * k, 8, orange);
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* The distinct RGBA values of the visible pixels. */
static int count_colors(const Img *im)
{
    size_t n = 0;
    uint32_t *v = util_xmalloc((size_t)im->w * (size_t)im->h * 4 + 4);
    int distinct = 0;
    for (int i = 0; i < im->w * im->h; i++)
        if (im->p[(size_t)i * 4 + 3]) memcpy(&v[n++], im->p + (size_t)i * 4, 4);
    qsort(v, n, 4, cmp_u32);
    for (size_t i = 0; i < n; i++)
        if (i == 0 || v[i] != v[i - 1]) distinct++;
    free(v);
    return distinct;
}

typedef struct {
    Img img;
    int shift_x, shift_y; /* how far the old top-left moved right/down in the new canvas */
} RotResult;

/* Cuts the polygon out of src, turns it around the pivot (source pixels) by ang_deg (counter-clockwise on screen) and
 * draws it over the rest (lib/pl_spr_rot.c, on the RGBA values as little-endian words). mode 0 nearest, 1 rotsprite. */
static RotResult rotate_part(const Img *src, const Pt *poly, int npoly, Pt pivot, double ang_deg, int mode)
{
    size_t n = (size_t)src->w * (size_t)src->h;
    uint32_t *in = util_xmalloc(n * 4 + 4);
    PlRotResult pr;
    RotResult r;
    char err[160];
    memcpy(in, src->p, n * 4);
    if (!pl_spr_rotate_part(in, src->w, src->h, 0xff000000u, poly, npoly, pivot, ang_deg, mode ? PL_ROT_ROTSPRITE : PL_ROT_NEAREST, &pr,
                            err, (int)sizeof err))
        util_die("%s", err);
    free(in);
    r.img = img_new(pr.width, pr.height);
    memcpy(r.img.p, pr.p, (size_t)pr.width * (size_t)pr.height * 4);
    r.shift_x = pr.shift_x;
    r.shift_y = pr.shift_y;
    pl_spr_rot_free(&pr);
    return r;
}

/* ---- command line ---- */

static bool parse_pt(const char *s, Pt *p)
{
    char *end;
    p->x = strtod(s, &end);
    if (end == s || *end != ',') return false;
    s = end + 1;
    p->y = strtod(s, &end);
    return end != s && (*end == '\0' || *end == ';');
}

static int parse_poly(const char *s, Pt **out)
{
    int n = 0;
    Pt *v = NULL;
    while (*s) {
        Pt p;
        const char *semi;
        if (!parse_pt(s, &p)) usage_error("bad polygon near \"%s\"", s);
        v = util_xrealloc(v, (size_t)(n + 1) * sizeof *v);
        v[n++] = p;
        semi = strchr(s, ';');
        if (!semi) break;
        s = semi + 1;
    }
    if (n < 3) usage_error("%s", "the polygon needs at least 3 points");
    *out = v;
    return n;
}

static int parse_sprites(const char *s, int **out)
{
    int n = 0;
    int *v = NULL;
    while (*s) {
        char *end;
        long a = strtol(s, &end, 0), b;
        if (end == s || a < 0) usage_error("bad sprite list near \"%s\"", s);
        b = a;
        if (*end == '-') {
            s = end + 1;
            b = strtol(s, &end, 0);
            if (end == s || b < a) usage_error("bad sprite range near \"%s\"", s);
        }
        for (long i = a; i <= b; i++) {
            v = util_xrealloc(v, (size_t)(n + 1) * sizeof *v);
            v[n++] = (int)i;
        }
        if (*end == ',') s = end + 1;
        else if (*end == '\0') break;
        else usage_error("bad sprite list near \"%s\"", end);
    }
    if (!n) usage_error("%s", "--spr is empty");
    *out = v;
    return n;
}

/* --anim G:A: prints the rows of an animation (group, anim) and returns its sprite numbers in row order (a sprite shown
 * by several rows appears once per row). */
static int list_anim(const char *dat, int char_id, int group, int anim, int **out)
{
    FdPlDatCharData d;
    char *err = NULL, *disc = util_xstrdup(dat), *cut = NULL;
    const FdFrames *fr;
    int n = 0;
    for (char *p = disc; *p; p++)
        if (*p == '/' || *p == '\\') cut = p;
    if (cut) *cut = '\0';
    else strcpy(disc, ".");
    if (frame_data_load_char_binary(".", char_id, disc, &d, &err) != FD_OK) util_die("cannot load the frame data: %s", err);
    fr = frame_data_frames(&d, group, anim);
    *out = util_xmalloc((fr->n + 1) * sizeof **out);
    printf("anim group %d anim %d: %d rows\n", group, anim, (int)fr->n);
    for (size_t i = 0; i < fr->n; i++) {
        const CGFrame *f = &fr->v[i];
        printf("  row %2d: spr %lld (0x%llx) ctr %lld end %lld ftype %lld atck %lld box %lld flag1 %lld prm %lld se %lld\n", (int)i,
               (long long)f->spr, (long long)f->spr, (long long)f->ctr, (long long)f->end, (long long)f->ftype,
               (long long)f->atck, (long long)f->box, (long long)f->flag1, (long long)f->prm, (long long)f->se);
        if (f->spr >= 0) (*out)[n++] = (int)f->spr;
    }
    frame_data_free(&d);
    free(disc);
    return n;
}

static void write_scaled(const char *dir, const char *stem, const Img *im, int k, int grid, double ox, double oy, int gx, int gy)
{
    char name[160];
    Img sc;
    if (k <= 1) return;
    sc = scale_nearest(im, k);
    if (grid > 0) {
        flatten_on_grey(&sc);
        draw_grid(&sc, k, grid, ox, oy, gx, gy);
    }
    snprintf(name, sizeof name, "%s_x%d.png", stem, k);
    write_png(dir, name, &sc);
    img_free(&sc);
}

/* --codes: DIR/<stem>.txt, the picture as text, one character per pixel, for reading exact coordinates and for writing
 * the `row` lines of a recipe: `.` is a transparent pixel, a hex digit the pixel's colour index, `:` a pixel of another
 * palette bank. One grid per palette bank of the picture. (gx, gy) is the coordinate of the top-left pixel. */
static void write_codes(const char *dir, const char *stem, const uint32_t *code, int w, int h, int ox, int oy, int gx, int gy)
{
    bool seen[64] = {false};
    char name[160], *path;
    FILE *f;
    snprintf(name, sizeof name, "%s.txt", stem);
    path = util_path_join(dir, name);
    f = fopen(path, "wb");
    if (!f) util_die("cannot write %s", path);
    fprintf(f, "%s: %dx%d, origin at %d,%d, top-left pixel %d,%d\n", stem, w, h, ox + gx, oy + gy, gx, gy);
    for (int i = 0; i < w * h; i++)
        if (code[i]) seen[(code[i] >> 4) & 63] = true;
    for (int bank = 0; bank < 64; bank++) {
        if (!seen[bank]) continue;
        fprintf(f, "bank %d\n", bank);
        for (int line = 0; line < 3; line++) {
            fputs("      ", f);
            for (int x = gx; x < gx + w; x++) {
                int v = x < 0 ? -x : x;
                fputc(line == 0 ? (x < 0 && v % 10 == 0 ? '-' : v % 10 == 0 && v >= 100 ? '0' + v / 100 % 10 : ' ')
                                : line == 1 ? (v % 10 == 0 ? '0' + v / 10 % 10 : ' ') : '0' + v % 10,
                      f);
            }
            fputc('\n', f);
        }
        for (int y = 0; y < h; y++) {
            fprintf(f, "%5d ", y + gy);
            for (int x = 0; x < w; x++) {
                uint32_t c = code[(size_t)y * (size_t)w + (size_t)x];
                fputc(!c ? '.' : (int)(c >> 4) != bank ? ':' : "0123456789abcdef"[c & 15], f);
            }
            fputc('\n', f);
        }
    }
    fclose(f);
    free(path);
}

/* --recipe FILE: the sprites the recipe adds (numbered from its base_sprites on), made in memory from the --dat file and
 * drawn as DIR/spr_<hex4>.png; the scaled copy has its grid numbered in the coordinates the recipe's steps use (a compose
 * block's canvas coordinates, the source image's pixels for a sprite line). --spr then names the new sprites (decimal). */
static void preview_recipe(PlDatArchive *a, const char *recipe, const char *spr_arg, const char *out_dir, int color, int scale, int grid, bool codes)
{
    PlSprRecipe rc;
    char err[256];
    int *want = NULL, nwant = 0;
    if (!pl_spr_recipe_load(recipe, &rc, err, sizeof err)) util_die("%s", err);
    if (spr_arg) nwant = parse_sprites(spr_arg, &want);
    for (size_t i = 0; i < rc.items.n; i++) {
        int spr = (int)rc.base_sprites + (int)i;
        PlSprRender r;
        Img im;
        char stem[64], name[96];
        bool pick = !nwant;
        for (int j = 0; j < nwant; j++)
            if (want[j] == spr) pick = true;
        if (!pick) continue;
        if (!pl_spr_item_render(a, &rc, i, &r, err, sizeof err)) util_die("sprite %d: %s", spr, err);
        im.w = r.width;
        im.h = r.height;
        im.p = pl_spr_codes_to_rgba(a, r.code, r.width, r.height, color);
        printf("spr %d (0x%04x): %dx%d origin %d,%d top-left at %d,%d in the recipe's coordinates, colors %d\n", spr, spr, im.w, im.h,
               r.origin_x, r.origin_y, r.cx0, r.cy0, count_colors(&im));
        snprintf(stem, sizeof stem, "spr_%04x", spr);
        snprintf(name, sizeof name, "%s.png", stem);
        write_png(out_dir, name, &im);
        write_scaled(out_dir, stem, &im, scale, grid, r.origin_x, r.origin_y, r.cx0, r.cy0);
        if (codes) write_codes(out_dir, stem, r.code, r.width, r.height, r.origin_x, r.origin_y, r.cx0, r.cy0);
        img_free(&im);
        pl_spr_render_free(&r);
    }
    free(want);
    pl_spr_recipe_free(&rc);
}

int main(int argc, char **argv)
{
    const char *dat = NULL, *spr_arg = NULL, *anim_arg = NULL, *out_dir = NULL, *poly_arg = NULL, *pivot_arg = NULL;
    const char *mode_arg = "nearest", *recipe_arg = NULL;
    int color = 0, scale = 1, grid = 0;
    double angle = 0;
    bool have_angle = false, poly_preview = false, codes = false;
    int *sprs, nspr, npoly = 0;
    Pt *poly = NULL, pivot = {0, 0};
    PlDatArchive a;
    char err[256];

    for (int i = 1; i < argc; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-h") || !strcmp(o, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        }
        if (!strcmp(o, "--codes")) {
            codes = true;
            continue;
        }
        if (!strcmp(o, "--poly-preview")) {
            poly_preview = true;
            continue;
        }
        if (i + 1 >= argc) usage_error("%s needs a value", o);
        if (!strcmp(o, "--dat")) dat = argv[++i];
        else if (!strcmp(o, "--spr")) spr_arg = argv[++i];
        else if (!strcmp(o, "--anim")) anim_arg = argv[++i];
        else if (!strcmp(o, "--recipe")) recipe_arg = argv[++i];
        else if (!strcmp(o, "--out")) out_dir = argv[++i];
        else if (!strcmp(o, "--color")) color = atoi(argv[++i]);
        else if (!strcmp(o, "--scale")) scale = atoi(argv[++i]);
        else if (!strcmp(o, "--grid")) grid = atoi(argv[++i]);
        else if (!strcmp(o, "--rotate-poly")) poly_arg = argv[++i];
        else if (!strcmp(o, "--pivot")) pivot_arg = argv[++i];
        else if (!strcmp(o, "--angle")) {
            angle = atof(argv[++i]);
            have_angle = true;
        } else if (!strcmp(o, "--rot-mode")) mode_arg = argv[++i];
        else usage_error("unknown option %s", o);
    }
    if (!dat || (!spr_arg && !anim_arg && !recipe_arg) || !out_dir) usage_error("%s", "--dat, --out and --spr, --anim or --recipe are required");
    if (recipe_arg && anim_arg) usage_error("%s", "--recipe and --anim do not go together");
    if (scale < 1 || scale > 32) usage_error("%s", "--scale is 1 to 32");
    if (grid < 0) usage_error("%s", "--grid is not negative");
    if (grid > 0 && scale < 2) {
        scale = 4;
        fprintf(stderr, "sprite_export: --grid needs a scaled copy; using --scale 4\n");
    }
    if (strcmp(mode_arg, "nearest") && strcmp(mode_arg, "rotsprite") && strcmp(mode_arg, "both"))
        usage_error("unknown --rot-mode %s", mode_arg);
    if (poly_arg) {
        npoly = parse_poly(poly_arg, &poly);
        if (pivot_arg && !parse_pt(pivot_arg, &pivot)) usage_error("bad --pivot %s", pivot_arg);
        if (!poly_preview && (!pivot_arg || !have_angle)) usage_error("%s", "--rotate-poly needs --pivot and --angle");
    } else if (poly_preview || pivot_arg || have_angle) {
        usage_error("%s", "--poly-preview, --pivot and --angle need --rotate-poly");
    }
    if (!util_mkdirs(out_dir)) util_die("cannot create %s", out_dir);
    if (!pl_dat_open(&a, dat, err, sizeof err)) util_die("%s", err);
    if (recipe_arg) {
        preview_recipe(&a, recipe_arg, spr_arg, out_dir, color, scale, grid, codes);
        pl_dat_close(&a);
        return 0;
    }
    if (anim_arg) {
        int g, an;
        if (sscanf(anim_arg, "%d:%d", &g, &an) != 2) usage_error("bad --anim %s (GROUP:ANIM)", anim_arg);
        if (!a.has_char_id) usage_error("%s", "--anim needs a file named PLxx_DAT.BIN");
        nspr = list_anim(dat, a.char_id, g, an, &sprs);
        if (!nspr) util_die("the animation has no sprite");
    } else {
        nspr = parse_sprites(spr_arg, &sprs);
    }

    for (int si = 0; si < nspr; si++) {
        PlImage im;
        Img src;
        char stem[96];
        bool seen = false;
        for (int j = 0; j < si; j++)
            if (sprs[j] == sprs[si]) seen = true;
        if (seen) continue;
        if (!pl_dat_render_sprite(&a, sprs[si], color, false, NULL, 0, &im)) {
            printf("spr %d: no image\n", sprs[si]);
            continue;
        }
        src.w = (int)im.width;
        src.h = (int)im.height;
        src.p = im.rgba;
        printf("spr %d (0x%04x): %dx%d origin %g,%g colors %d\n", sprs[si], sprs[si], src.w, src.h, im.origin_x, im.origin_y,
               count_colors(&src));
        snprintf(stem, sizeof stem, "spr_%04x", sprs[si]);
        {
            char name[128];
            snprintf(name, sizeof name, "%s.png", stem);
            write_png(out_dir, name, &src);
        }
        write_scaled(out_dir, stem, &src, scale, grid, im.origin_x, im.origin_y, 0, 0);
        if (codes) {
            PlIndexed ix;
            if (pl_dat_render_sprite_indexed(&a, sprs[si], &ix)) {
                write_codes(out_dir, stem, ix.code, (int)ix.width, (int)ix.height, (int)ix.origin_x, (int)ix.origin_y, 0, 0);
                pl_indexed_free(&ix);
            }
        }

        if (poly_preview) {
            static const uint8_t red[3] = {255, 0, 0}, green[3] = {0, 170, 0};
            char name[128];
            int k = scale > 1 ? scale : 4;
            Img sc = scale_nearest(&src, k);
            flatten_on_grey(&sc);
            if (grid > 0) draw_grid(&sc, k, grid, im.origin_x, im.origin_y, 0, 0);
            for (int i = 0; i < npoly; i++) {
                const Pt *p = &poly[i], *q = &poly[(i + 1) % npoly];
                draw_line(&sc, p->x * k, p->y * k, q->x * k, q->y * k, red);
                draw_cross(&sc, p->x * k, p->y * k, 3, red);
            }
            if (pivot_arg) draw_cross(&sc, pivot.x * k, pivot.y * k, 10, green);
            snprintf(name, sizeof name, "%s_poly_x%d.png", stem, k);
            write_png(out_dir, name, &sc);
            img_free(&sc);
        }
        if (poly_arg && have_angle) {
            int before = count_colors(&src);
            for (int m = 0; m < 2; m++) {
                RotResult r;
                char rstem[128], name[160];
                const char *mn = m ? "rotsprite" : "nearest";
                int after;
                if (strcmp(mode_arg, "both") && strcmp(mode_arg, mn)) continue;
                r = rotate_part(&src, poly, npoly, pivot, angle, m);
                snprintf(rstem, sizeof rstem, "%s_rot%g_%s", stem, angle, mn);
                snprintf(name, sizeof name, "%s.png", rstem);
                write_png(out_dir, name, &r.img);
                write_scaled(out_dir, rstem, &r.img, scale, grid, im.origin_x + r.shift_x, im.origin_y + r.shift_y, -r.shift_x, -r.shift_y);
                after = count_colors(&r.img);
                printf("  %s: canvas %dx%d (was %dx%d), origin moved by %d,%d to %g,%g, colors before %d after %d%s\n", mn, r.img.w,
                       r.img.h, src.w, src.h, r.shift_x, r.shift_y, im.origin_x + r.shift_x, im.origin_y + r.shift_y, before,
                       after, after > before ? " (MORE THAN BEFORE)" : "");
                img_free(&r.img);
            }
        }
        pl_image_free(&im);
    }
    pl_dat_close(&a);
    free(sprs);
    free(poly);
    return 0;
}
