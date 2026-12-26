/* Tests of pl_dat. Expected values for the small cases come from running Python 3 on tools/move_editor/pl_dat.py.
 * The tests that read the disc use <root>/ports/build-dist/disc; the files they write go to <build>/test_tmp/. */
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "constants.h"
#include "pl_dat.h"
#include "test.h"
#include "util.h"

void suite_pl_dat(void);

/* ---- helpers ---- */

static jmp_buf die_jmp;

static void on_die(const char *msg)
{
    (void)msg;
    longjmp(die_jmp, 1);
}

#define DIES(expr)                                             \
    do {                                                       \
        volatile int died_ = 0;                                \
        util_die_hook = on_die;                                \
        if (setjmp(die_jmp) == 0) {                            \
            (void)(expr);                                      \
        } else {                                               \
            died_ = 1;                                         \
        }                                                      \
        util_die_hook = NULL;                                  \
        test_check(__FILE__, __LINE__, died_, "dies: " #expr); \
    } while (0)

static char *disc_dir(void)
{
    return util_path_join(test_root(), "ports/build-dist/disc");
}

static char *tmp_dir(const char *sub)
{
    char *dir = util_path_join(test_tmp(), sub);
    if (!util_mkdirs(dir)) util_die("cannot create %s", dir);
    return dir;
}

static char *dat_path(int cid)
{
    char name[32];
    char *dir = disc_dir(), *path;
    snprintf(name, sizeof name, "PL%02X_DAT.BIN", cid);
    path = util_path_join(dir, name);
    free(dir);
    return path;
}

/* ---- pad32, lz_unpack, bit spreading, twiddle ---- */

static void test_pad32(void)
{
    static const uint8_t src[40] = {1, 2, 3};
    size_t n;
    uint8_t *p = pl_dat_pad32(NULL, 0, &n);
    CHECK_INT_EQ(n, 0);
    free(p);
    p = pl_dat_pad32(src, 32, &n);
    CHECK_INT_EQ(n, 32);
    CHECK_MEM_EQ(p, src, 32);
    free(p);
    p = pl_dat_pad32(src, 1, &n);
    CHECK_INT_EQ(n, 32);
    CHECK_INT_EQ(p[0], 1);
    CHECK_INT_EQ(p[1], 0);
    CHECK_INT_EQ(p[31], 0);
    free(p);
    p = pl_dat_pad32(src, 33, &n);
    CHECK_INT_EQ(n, 64);
    free(p);
}

static void test_lz_unpack(void)
{
    uint8_t *o;
    /* eight literals under one flag byte */
    static const uint8_t lit[] = {0x00, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
    o = pl_dat_lz_unpack(lit, sizeof lit, 0, 8);
    CHECK_MEM_EQ(o, "ABCDEFGH", 8);
    free(o);
    /* literal A, then a copy of five bytes from one back: 'A' x 6 */
    {
        static const uint8_t d[] = {0x40, 0x41, 0x03};
        o = pl_dat_lz_unpack(d, sizeof d, 0, 6);
        CHECK_MEM_EQ(o, "AAAAAA", 6);
        free(o);
    }
    /* a copy from before the start of the output reads zeros */
    {
        static const uint8_t d[] = {0x80, 0x13};
        static const uint8_t zeros[5] = {0};
        o = pl_dat_lz_unpack(d, sizeof d, 0, 5);
        CHECK_MEM_EQ(o, zeros, 5);
        free(o);
    }
    /* an overlapping copy: A B then six bytes from two back */
    {
        static const uint8_t d[] = {0x20, 0x41, 0x42, 0x14};
        o = pl_dat_lz_unpack(d, sizeof d, 0, 8);
        CHECK_MEM_EQ(o, "ABABABAB", 8);
        free(o);
    }
    /* a start offset */
    {
        static const uint8_t d[] = {'x', 'x', 0x00, 'Q', 'R', 'S'};
        o = pl_dat_lz_unpack(d, sizeof d, 2, 3);
        CHECK_MEM_EQ(o, "QRS", 3);
        free(o);
    }
    /* the stream ends before the output is full: the rest stays zero */
    {
        static const uint8_t d[] = {0x00, 'A', 'B'};
        static const uint8_t want[5] = {'A', 'B', 0, 0, 0};
        o = pl_dat_lz_unpack(d, sizeof d, 0, 5);
        CHECK_MEM_EQ(o, want, 5);
        free(o);
    }
    /* a flag byte as the last byte: Python indexes past the data (IndexError) */
    {
        static const uint8_t d[] = {0x00};
        DIES(pl_dat_lz_unpack(d, sizeof d, 0, 4));
    }
    /* a copy whose operand byte is missing stops quietly */
    {
        static const uint8_t d[] = {0x80};
        static const uint8_t zeros[3] = {0};
        o = pl_dat_lz_unpack(d, sizeof d, 0, 3);
        CHECK_MEM_EQ(o, zeros, 3);
        free(o);
    }
}

static void test_spread_and_twiddle(void)
{
    static const int64_t in[] = {0, 1, 2, 3, 5, 7, 255, 1000};
    static const int64_t want[] = {0, 1, 4, 5, 17, 21, 21845, 349248};
    const int32_t *tcol, *trow;
    for (size_t i = 0; i < sizeof in / sizeof in[0]; i++) CHECK_INT_EQ(pl_dat_spread_bits(in[i]), want[i]);
    DIES(pl_dat_spread_bits(-1));

    pl_dat_twiddle_axes(16, 8, &tcol, &trow);
    {
        static const int32_t c[16] = {0, 2, 8, 10, 32, 34, 40, 42, 64, 66, 72, 74, 96, 98, 104, 106};
        static const int32_t r[8] = {0, 1, 4, 5, 16, 17, 20, 21};
        CHECK_MEM_EQ(tcol, c, sizeof c);
        CHECK_MEM_EQ(trow, r, sizeof r);
    }
    pl_dat_twiddle_axes(8, 16, &tcol, &trow);
    {
        static const int32_t c[8] = {0, 2, 8, 10, 32, 34, 40, 42};
        static const int32_t r[16] = {0, 1, 4, 5, 16, 17, 20, 21, 64, 65, 68, 69, 80, 81, 84, 85};
        CHECK_MEM_EQ(tcol, c, sizeof c);
        CHECK_MEM_EQ(trow, r, sizeof r);
    }
    {
        /* the cache gives the same arrays again */
        const int32_t *tcol2, *trow2;
        pl_dat_twiddle_axes(8, 16, &tcol2, &trow2);
        CHECK(tcol == tcol2);
        CHECK(trow == trow2);
    }
    pl_dat_twiddle_axes(24, 8, &tcol, &trow);
    CHECK_INT_EQ(tcol[23], 170);
    CHECK_INT_EQ(tcol[8], 64); /* (8 // 8) * 8 * 8 + 0 */
    CHECK_INT_EQ(trow[7], 21);
}

static void test_argb4444(void)
{
    PlRgba c = pl_dat_argb4444_to_rgba(0xF123);
    CHECK_INT_EQ(c.r, 17);
    CHECK_INT_EQ(c.g, 34);
    CHECK_INT_EQ(c.b, 51);
    CHECK_INT_EQ(c.a, 255);
    c = pl_dat_argb4444_to_rgba(0x0000);
    CHECK_INT_EQ(c.r | c.g | c.b | c.a, 0);
    c = pl_dat_argb4444_to_rgba(0x8ABC);
    CHECK_INT_EQ(c.r, 170);
    CHECK_INT_EQ(c.g, 187);
    CHECK_INT_EQ(c.b, 204);
    CHECK_INT_EQ(c.a, 136);
}

/* ---- scale_rgba_nearest ---- */

static void check_scale(const uint8_t *img, int w, int h, double sx, double sy, int want_w, int want_h, const char *want_hex, double want_ox,
                        double want_oy, int line)
{
    PlImage out;
    char hex[512];
    size_t n = (size_t)want_w * (size_t)want_h * 4;
    pl_dat_scale_rgba_nearest(w, h, img, 1.5, 2.5, sx, sy, &out);
    test_check_int(__FILE__, line, out.width, want_w, "scaled width", "expected");
    test_check_int(__FILE__, line, out.height, want_h, "scaled height", "expected");
    if (out.width == want_w && out.height == want_h) {
        for (size_t i = 0; i < n; i++) snprintf(hex + 2 * i, 3, "%02x", out.rgba[i]);
        test_check_str(__FILE__, line, hex, want_hex, "scaled pixels", "expected");
    }
    test_check(__FILE__, line, out.origin_x == want_ox, "origin_x");
    test_check(__FILE__, line, out.origin_y == want_oy, "origin_y");
    pl_image_free(&out);
}

static void test_scale(void)
{
    uint8_t img[24], img5[20];
    PlImage out;
    for (int i = 0; i < 24; i++) img[i] = (uint8_t)i;
    for (int i = 0; i < 20; i++) img5[i] = (uint8_t)i;
    /* 3 x 2 by 1.5: 4.5 rounds to 4 (half to even), 3.0 */
    check_scale(img, 3, 2, 1.5, 1.5, 4, 3, "00010203000102030405060708090a0b00010203000102030405060708090a0b0c0d0e0f0c0d0e0f1011121314151617", 2.25,
                3.75, __LINE__);
    /* by 0.5: 1.5 rounds to 2, 1.0 */
    check_scale(img, 3, 2, 0.5, 0.5, 2, 1, "0001020304050607", 0.75, 1.25, __LINE__);
    /* a scale of 1 within 1e-6 is the image itself */
    check_scale(img, 3, 2, 1.0, 1.0, 3, 2, "000102030405060708090a0b0c0d0e0f1011121314151617", 1.5, 2.5, __LINE__);
    check_scale(img, 3, 2, 1.0000001, 1.0, 3, 2, "000102030405060708090a0b0c0d0e0f1011121314151617", 1.5, 2.5, __LINE__);
    /* one axis only */
    check_scale(img, 3, 2, 2.0, 0.4, 6, 1, "0001020300010203040506070405060708090a0b08090a0b", 3.0, 1.0, __LINE__);
    /* a size that would round to 0 is 1 */
    check_scale(img, 3, 2, 0.1, 0.1, 1, 1, "00010203", 0.15000000000000002, 0.25, __LINE__);
    /* 5 x 1 by (0.5, 1.5): 2.5 rounds to 2, 1.5 rounds to 2 */
    pl_dat_scale_rgba_nearest(5, 1, img5, 0.0, 0.0, 0.5, 1.5, &out);
    CHECK_INT_EQ(out.width, 2);
    CHECK_INT_EQ(out.height, 2);
    {
        static const uint8_t want[16] = {0, 1, 2, 3, 8, 9, 10, 11, 0, 1, 2, 3, 8, 9, 10, 11};
        CHECK_MEM_EQ(out.rgba, want, 16);
    }
    pl_image_free(&out);
    /* an empty image comes back as it is */
    pl_dat_scale_rgba_nearest(0, 5, img, 1.0, 2.0, 2.0, 2.0, &out);
    CHECK_INT_EQ(out.width, 0);
    CHECK_INT_EQ(out.height, 5);
    CHECK(out.origin_x == 1.0 && out.origin_y == 2.0);
    pl_image_free(&out);
}

/* ---- PNG ---- */

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

/* Decode a PNG made by pl_dat_rgba_to_png_bytes: check its chunks and CRCs, undo the stored deflate blocks and compare the
 * scanlines with the pixels. Returns true when all of it holds. */
static bool png_matches(const uint8_t *png, size_t n, int64_t w, int64_t h, const uint8_t *rgba)
{
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    size_t pos = 8;
    bool saw_ihdr = false, saw_iend = false;
    const uint8_t *idat = NULL;
    size_t idat_len = 0;
    VEC(uint8_t) raw = {0};
    bool ok = true;
    if (n < 8 || memcmp(png, sig, 8) != 0) return false;
    while (pos + 12 <= n) {
        uint32_t len = be32(png + pos);
        const uint8_t *tag = png + pos + 4;
        if (pos + 12 + len > n) return false;
        if (be32(png + pos + 8 + len) != pl_dat_crc32(tag, 4 + len)) return false;
        if (!memcmp(tag, "IHDR", 4)) {
            saw_ihdr = len == 13 && be32(tag + 4) == (uint32_t)w && be32(tag + 8) == (uint32_t)h && tag[12] == 8 && tag[13] == 6 && tag[14] == 0 &&
                       tag[15] == 0 && tag[16] == 0;
            if (!saw_ihdr) return false;
        } else if (!memcmp(tag, "IDAT", 4)) {
            idat = tag + 4;
            idat_len = len;
        } else if (!memcmp(tag, "IEND", 4)) {
            saw_iend = len == 0;
        }
        pos += 12 + len;
    }
    if (!saw_ihdr || !saw_iend || pos != n || !idat || idat_len < 6) return false;
    /* zlib header, stored blocks, Adler-32 */
    if (idat[0] != 0x78 || idat[1] != 0x01) return false;
    {
        size_t p = 2;
        bool final = false;
        while (!final) {
            size_t blen;
            if (p + 5 > idat_len) return false;
            final = idat[p] == 1;
            if (idat[p] > 1) return false;
            blen = (size_t)idat[p + 1] | ((size_t)idat[p + 2] << 8);
            if ((uint16_t)(~blen) != (uint16_t)(idat[p + 3] | (idat[p + 4] << 8))) return false;
            p += 5;
            if (p + blen > idat_len) return false;
            for (size_t i = 0; i < blen; i++) VEC_PUSH(&raw, idat[p + i]);
            p += blen;
        }
        if (p + 4 != idat_len || be32(idat + p) != pl_dat_adler32(raw.v, raw.n)) ok = false;
    }
    if (ok && raw.n != (size_t)h * (1 + (size_t)w * 4)) ok = false;
    for (int64_t y = 0; ok && y < h; y++) {
        const uint8_t *line = raw.v + (size_t)y * (1 + (size_t)w * 4);
        if (line[0] != 0 || memcmp(line + 1, rgba + (size_t)y * (size_t)w * 4, (size_t)w * 4) != 0) ok = false;
    }
    VEC_FREE(&raw);
    return ok;
}

static void test_png(void)
{
    uint8_t *png;
    size_t n;
    static const uint8_t px[8] = {1, 2, 3, 4, 250, 251, 252, 253};
    CHECK_INT_EQ(pl_dat_crc32((const uint8_t *)"123456789", 9), 0xCBF43926u);
    CHECK_INT_EQ(pl_dat_crc32((const uint8_t *)"", 0), 0);
    CHECK_INT_EQ(pl_dat_crc32((const uint8_t *)"a", 1), 0xE8B7BE43u);
    CHECK_INT_EQ(pl_dat_adler32((const uint8_t *)"Wikipedia", 9), 0x11E60398u);
    CHECK_INT_EQ(pl_dat_adler32((const uint8_t *)"123456789", 9), 0x091E01DEu);
    CHECK_INT_EQ(pl_dat_adler32((const uint8_t *)"", 0), 1);

    png = pl_dat_rgba_to_png_bytes(2, 1, px, &n);
    CHECK(n > 8 && !memcmp(png, "\x89PNG\r\n\x1a\n", 8));
    CHECK(png_matches(png, n, 2, 1, px));
    /* IHDR of 2 x 1: 8-bit RGBA */
    CHECK_INT_EQ(be32(png + 8), 13);
    CHECK(!memcmp(png + 12, "IHDR", 4));
    CHECK_INT_EQ(be32(png + 16), 2);
    CHECK_INT_EQ(be32(png + 20), 1);
    free(png);

    /* an empty image still carries one (empty) stored block */
    png = pl_dat_rgba_to_png_bytes(0, 0, px, &n);
    CHECK(png_matches(png, n, 0, 0, px));
    free(png);

    /* more than 65535 bytes of scanlines take two stored blocks */
    {
        enum { W = 200, H = 100 };
        uint8_t *big = util_xmalloc((size_t)W * H * 4);
        for (size_t i = 0; i < (size_t)W * H * 4; i++) big[i] = (uint8_t)(i * 7 + (i >> 8));
        png = pl_dat_rgba_to_png_bytes(W, H, big, &n);
        CHECK(png_matches(png, n, W, H, big));
        CHECK(n > (size_t)W * H * 4);
        free(png);
        free(big);
    }
    DIES(pl_dat_rgba_to_png_bytes(-1, 1, px, &n));
}

/* ---- file names and archives ---- */

static void test_file_names(void)
{
    int id = -1;
    CHECK(pl_dat_parse_name("pl00_dat.bin", &id));
    CHECK_INT_EQ(id, 0);
    CHECK(pl_dat_parse_name("PL3A_DAT.BIN", &id));
    CHECK_INT_EQ(id, 0x3A);
    CHECK(pl_dat_parse_name("PL3a_dat.Bin", &id));
    CHECK_INT_EQ(id, 0x3A);
    CHECK(pl_dat_parse_name("Pl0f_DAT.bin", &id));
    CHECK_INT_EQ(id, 0x0F);
    CHECK(!pl_dat_parse_name("PL0G_DAT.BIN", &id));
    CHECK(!pl_dat_parse_name("PL00_DAT.BINX", &id));
    CHECK(!pl_dat_parse_name("XPL00_DAT.BIN", &id));
    CHECK(!pl_dat_parse_name("PL0_DAT.BIN", &id));
    CHECK(!pl_dat_parse_name("PL000_DAT.BIN", &id));
    CHECK(!pl_dat_parse_name("PL00-DAT.BIN", &id));
    CHECK(!pl_dat_parse_name("PL00_DAT.BI", &id));
    CHECK(!pl_dat_parse_name("", &id));
}

static void test_open_errors(void)
{
    PlDatArchive a;
    char err[256];
    char *dir = tmp_dir("test_pl_dat");
    char *small = util_path_join(dir, "PL00_DAT.BIN");
    char *missing = util_path_join(dir, "PL01_DAT.BIN");
    char want[512];
    CHECK(util_write_bytes(small, "0123456789", 10));
    CHECK(!pl_dat_open(&a, small, err, sizeof err));
    snprintf(want, sizeof want, "%s is too small (10 bytes)", small);
    CHECK_STR_EQ(err, want);
    remove(missing);
    CHECK(!pl_dat_open(&a, missing, err, sizeof err));
    CHECK(strstr(err, "cannot read") != NULL);
    /* 63 bytes is too small, 64 is enough for the header */
    {
        uint8_t z[64] = {0};
        CHECK(util_write_bytes(small, z, 63));
        CHECK(!pl_dat_open(&a, small, err, sizeof err));
        CHECK(util_write_bytes(small, z, 64));
        CHECK(pl_dat_open(&a, small, err, sizeof err));
        CHECK(a.has_char_id);
        CHECK_INT_EQ(a.char_id, 0);
        CHECK_INT_EQ(pl_dat_cell_count(&a), 0);
        CHECK_INT_EQ(pl_dat_spr_count(&a), 0);
        CHECK_INT_EQ(a.n_palettes, 0);
        CHECK_INT_EQ(a.parts[0].len, 0);
        /* with no palettes the form line is a zero line */
        CHECK_INT_EQ(pl_dat_form_palette_line(&a, 0, 0)->c[3].a, 0);
        pl_dat_close(&a);
    }
    remove(small);
    free(small);
    free(missing);
    free(dir);
}

static void test_forms_table(void)
{
    int n = -1;
    const char *const *labels;
    CHECK_INT_EQ(pl_dat_form_palettes[0].char_id, 0x01);
    CHECK_INT_EQ(pl_dat_form_palettes[1].char_id, 0x14);
    CHECK_INT_EQ(pl_dat_form_palettes[2].char_id, 0x22);
    CHECK_INT_EQ(pl_dat_form_palettes[3].char_id, 0x37);
    labels = pl_dat_form_labels(0x22, &n);
    CHECK_INT_EQ(n, 2);
    CHECK_STR_EQ(labels[0], "Sakura");
    CHECK_STR_EQ(labels[1], "Dark Sakura");
    labels = pl_dat_form_labels(0x37, &n);
    CHECK_STR_EQ(labels[1], "Burning Jin");
    CHECK_STR_EQ(pl_dat_form_labels(0x01, &n)[1], "Mecha Zangief");
    CHECK_STR_EQ(pl_dat_form_labels(0x14, &n)[1], "Giant SonSon");
    CHECK(pl_dat_form_labels(0x05, &n) == NULL);
    CHECK_INT_EQ(n, 0);
    CHECK(pl_dat_char_forms(0x00) == NULL);
    CHECK(pl_dat_char_forms(0x22) != NULL);
    CHECK_INT_EQ(pl_dat_char_forms(0x37)->ef_line[0](4), 24);
    CHECK_INT_EQ(pl_dat_char_forms(0x22)->ef_line[0](4), 24);
    CHECK_INT_EQ(pl_dat_char_forms(0x01)->ef_line[0](4), 12);
    CHECK_INT_EQ(pl_dat_char_forms(0x14)->ef_line[0](4), 10);
}

/* Port of test_editor.py test_03_sprite_decoding_and_png. */
static void test_sprite_decoding_and_png(void)
{
    static const int cases[][2] = {{0x00, 61}, {0x03, 1}, {0x1E, 61}, {0x2C, 1}, {0x34, 1}, {0x3A, 1}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        PlDatArchive a;
        PlImage img;
        char err[256];
        char *path = dat_path(cases[i][0]);
        bool any = false;
        size_t n;
        uint8_t *png;
        CHECK(pl_dat_open(&a, path, err, sizeof err));
        CHECK(pl_dat_render_sprite(&a, cases[i][1], 0, true, NULL, 0, &img));
        CHECK(img.width > 8);
        CHECK(img.height > 8);
        for (int64_t k = 3; k < img.width * img.height * 4; k += 4)
            if (img.rgba[k]) any = true;
        CHECK(any);
        png = pl_dat_rgba_to_png_bytes(img.width, img.height, img.rgba, &n);
        CHECK(n > 8 && !memcmp(png, "\x89PNG\r\n\x1a\n", 8));
        CHECK(png_matches(png, n, img.width, img.height, img.rgba));
        free(png);
        pl_image_free(&img);
        pl_dat_close(&a);
        free(path);
    }
}

/* Writes the PNG of ten sprites of each of three characters to <build>/test_tmp/png/ for the scratch script handoff/py/png_check.py. The file
 * name carries the render call: PLxx_sNNNN_cC_fF.png (character, sprite number, colour, flip). */
static void test_png_files(void)
{
    static const int chars[3] = {0x00, 0x03, 0x2C};
    char *dir = tmp_dir("png");
    for (int ci = 0; ci < 3; ci++) {
        PlDatArchive a;
        char err[256];
        char *path = dat_path(chars[ci]);
        int64_t sc, step, written = 0;
        CHECK(pl_dat_open(&a, path, err, sizeof err));
        sc = pl_dat_spr_count(&a);
        step = sc / 12 > 0 ? sc / 12 : 1;
        for (int64_t no = 1; no < sc && written < 10; no += step) {
            PlImage img;
            int color = (int)(written % 6);
            bool flip = (written & 1) != 0;
            if (!pl_dat_render_sprite(&a, no, color, flip, NULL, 0, &img)) continue;
            {
                size_t n;
                uint8_t *png = pl_dat_rgba_to_png_bytes(img.width, img.height, img.rgba, &n);
                char name[64];
                char *file;
                snprintf(name, sizeof name, "PL%02X_s%04lld_c%d_f%d.png", chars[ci], (long long)no, color, flip ? 1 : 0);
                file = util_path_join(dir, name);
                CHECK(util_write_bytes(file, png, n));
                CHECK(png_matches(png, n, img.width, img.height, img.rgba));
                free(file);
                free(png);
            }
            pl_image_free(&img);
            written++;
        }
        CHECK_INT_EQ(written, 10);
        pl_dat_close(&a);
        free(path);
    }
    free(dir);
}

/* Port of test_editor.py test_04_pl_dat_patch_and_grow. The Python edits the character data through c_data, which is not
 * ported yet: here part 6 grows by 16 bytes and byte 0x02 * 28 of part 8 is set to 25, which the patch must carry over the
 * same way (part 6 grows by 32 after padding, the other parts stay as they were). */
static void test_patch_and_grow(void)
{
    PlDatArchive before, after;
    char err[256];
    char *src = dat_path(0x00);
    char *dir = tmp_dir("test_pl_dat");
    char *dst = util_path_join(dir, "PL00_DAT.BIN");
    char *tmp = util_path_join(dir, "PL00_DAT.BIN.tmp");
    size_t blen;
    unsigned char *bytes = util_read_bytes(src, &blen);
    uint8_t *p6, *p8;
    int64_t n;
    CHECK(bytes != NULL);
    CHECK(util_write_bytes(dst, bytes, blen));
    free(bytes);
    CHECK(pl_dat_open(&before, dst, err, sizeof err));

    p6 = util_xmalloc(before.parts[6].len + 16);
    memcpy(p6, before.parts[6].ptr, before.parts[6].len);
    memset(p6 + before.parts[6].len, 0xAB, 16);
    p8 = util_xmalloc(before.parts[8].len);
    memcpy(p8, before.parts[8].ptr, before.parts[8].len);
    p8[0x02 * 28] = 25;
    {
        PlSlice s6 = {p6, before.parts[6].len + 16}, s8 = {p8, before.parts[8].len};
        n = pl_dat_patch_pl_dat(dst, before.parts[5], s6, before.parts[7], s8, NULL, err, sizeof err);
    }
    CHECK(n > 0);
    CHECK(!util_file_exists(tmp)); /* the .BIN.tmp beside the target is gone */
    CHECK(pl_dat_open(&after, dst, err, sizeof err));
    CHECK_INT_EQ(after.raw_len, n);
    CHECK_INT_EQ(after.offsets[0] % 32, 0);
    {
        static const int same[] = {0, 1, 2, 3, 4, 5, 7, 9, 10, 11, 12, 13, 14, 15};
        for (size_t i = 0; i < sizeof same / sizeof same[0]; i++) {
            int idx = same[i];
            CHECK_INT_EQ(before.parts[idx].len, after.parts[idx].len);
            if (before.parts[idx].len == after.parts[idx].len && before.parts[idx].len) CHECK_MEM_EQ(before.parts[idx].ptr, after.parts[idx].ptr, before.parts[idx].len);
        }
    }
    CHECK_INT_EQ(after.parts[6].len, before.parts[6].len + 32); /* +16 bytes rounded to 32 */
    CHECK_INT_EQ(after.parts[6].ptr[before.parts[6].len], 0xAB);
    CHECK_INT_EQ(after.parts[6].ptr[before.parts[6].len + 15], 0xAB);
    CHECK_INT_EQ(after.parts[6].ptr[before.parts[6].len + 16], 0);
    CHECK_INT_EQ(after.parts[8].ptr[0x02 * 28], 25);
    CHECK_INT_EQ(after.parts[8].len, before.parts[8].len);

    /* a patch to another path leaves the source alone, and an unreadable source is an error */
    {
        char *other = util_path_join(dir, "PL00_other.BIN");
        char *missing = util_path_join(dir, "nothing_here.BIN");
        n = pl_dat_patch_pl_dat(dst, before.parts[5], before.parts[6], before.parts[7], before.parts[8], other, err, sizeof err);
        CHECK(n > 0);
        CHECK(util_file_exists(other));
        CHECK(pl_dat_patch_pl_dat(missing, before.parts[5], before.parts[6], before.parts[7], before.parts[8], NULL, err, sizeof err) < 0);
        remove(other);
        free(other);
        free(missing);
    }
    pl_dat_close(&before);
    pl_dat_close(&after);
    remove(dst);
    free(p6);
    free(p8);
    free(tmp);
    free(dst);
    free(dir);
    free(src);
}

/* ---- ports of test_form_palettes.py (the tests that use pl_dat and the source text only) ---- */

typedef struct {
    int id;
    const char *pl_name;
} Mode;

static const Mode MODES[4] = {{0x01, "PL_ZANGIEF"}, {0x14, "PL_SONSON"}, {0x22, "PL_SAKURA"}, {0x37, "PL_JIN"}};

static char *read_repo_text(const char *rel)
{
    char *path = util_path_join(test_root(), rel);
    char *text = util_read_text(path);
    if (!text) util_die("cannot read %s", path);
    free(path);
    return text;
}

/* A tiny evaluator for the engine's arithmetic: integers, pl_w->pl_color, + - * and parentheses (the Python eval()s it). */
typedef struct {
    const char *p;
    int64_t color;
} Ev;

static int64_t ev_sum(Ev *e);

static void ev_ws(Ev *e)
{
    while (*e->p == ' ' || *e->p == '\t' || *e->p == '\n' || *e->p == '\r') e->p++;
}

static int64_t ev_atom(Ev *e)
{
    int64_t v;
    ev_ws(e);
    if (*e->p == '(') {
        e->p++;
        v = ev_sum(e);
        ev_ws(e);
        if (*e->p != ')') util_die("engine expression: missing ')'");
        e->p++;
        return v;
    }
    if (!strncmp(e->p, "pl_w->pl_color", 14)) {
        e->p += 14;
        return e->color;
    }
    if (*e->p >= '0' && *e->p <= '9') {
        v = 0;
        while (*e->p >= '0' && *e->p <= '9') v = v * 10 + (*e->p++ - '0');
        return v;
    }
    util_die("engine expression: unexpected text '%s'", e->p);
}

static int64_t ev_prod(Ev *e)
{
    int64_t v = ev_atom(e);
    for (;;) {
        ev_ws(e);
        if (*e->p != '*') return v;
        e->p++;
        v *= ev_atom(e);
    }
}

static int64_t ev_sum(Ev *e)
{
    int64_t v = ev_prod(e);
    for (;;) {
        ev_ws(e);
        if (*e->p == '+') {
            e->p++;
            v += ev_prod(e);
        } else if (*e->p == '-') {
            e->p++;
            v -= ev_prod(e);
        } else {
            return v;
        }
    }
}

typedef struct {
    char name[32];
    char *expr; /* with the trailing "* 16" removed */
} EngineLine;

/* _engine_lines(): in the body of get_pl_col_adrs, each `case PL_X :` followed by the first `adrs = EF_COL_ADRS( pl_w ) + expr ;`. */
static size_t engine_lines(EngineLine *out, size_t max)
{
    char *src = read_repo_text("src/pl_char.c");
    const char *start = strstr(src, "Uint16 *get_pl_col_adrs(");
    const char *end;
    size_t n = 0;
    const char *p;
    if (!start) util_die("get_pl_col_adrs not found");
    end = strstr(start, "\n}");
    if (!end) util_die("get_pl_col_adrs has no end");
    p = start;
    while ((p = strstr(p, "case PL_")) != NULL && p < end) {
        const char *q = p + 5, *r;
        size_t len = 0;
        const char *ef;
        const char *semi;
        char *expr;
        size_t el;
        while ((q[len] >= 'A' && q[len] <= 'Z') || (q[len] >= '0' && q[len] <= '9') || q[len] == '_' || (q[len] >= 'a' && q[len] <= 'z')) len++;
        ef = strstr(q + len, "adrs = EF_COL_ADRS( pl_w ) + ");
        if (!ef || ef > end) break;
        r = ef + strlen("adrs = EF_COL_ADRS( pl_w ) + ");
        semi = strstr(r, " ;");
        if (!semi) util_die("no ';' after an engine expression");
        expr = util_xstrndup(r, (size_t)(semi - r));
        el = strlen(expr);
        while (el && (expr[el - 1] == ' ' || expr[el - 1] == '\t')) expr[--el] = '\0';
        if (el >= 4 && !strcmp(expr + el - 4, "* 16")) {
            el -= 4;
            while (el && (expr[el - 1] == ' ' || expr[el - 1] == '\t')) el--;
            expr[el] = '\0';
        }
        if (n < max) {
            snprintf(out[n].name, sizeof out[n].name, "%.*s", (int)len, q);
            out[n].expr = expr;
            n++;
        } else {
            free(expr);
        }
        p = semi;
    }
    free(src);
    return n;
}

static int64_t engine_eval(const EngineLine *l, int64_t color)
{
    Ev e = {l->expr, color};
    return ev_sum(&e);
}

static const EngineLine *find_line(const EngineLine *lines, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(lines[i].name, name)) return &lines[i];
    return NULL;
}

/* PL_ name -> id, from the #define lines of include/fighter.h. */
static bool fighter_id(const char *sym, int *id)
{
    char *src = read_repo_text("include/fighter.h");
    StrList lines = util_py_splitlines(src, false);
    bool found = false;
    for (size_t i = 0; i < lines.n && !found; i++) {
        StrList w = util_py_split_ws(lines.v[i]);
        if (w.n >= 3 && !strcmp(w.v[0], "#define") && !strcmp(w.v[1], sym)) {
            int64_t v;
            if (util_py_int(w.v[2], 0, &v)) {
                *id = (int)v;
                found = true;
            }
        }
        strlist_free(&w);
    }
    strlist_free(&lines);
    free(src);
    return found;
}

/* col_cnt_tbl[60] of src/pl_data_tbl.c: the number at index cid. */
static int col_cnt(int cid)
{
    char *src = read_repo_text("src/pl_data_tbl.c");
    const char *p = strstr(src, "col_cnt_tbl[60]");
    int idx = -1, value = -1;
    if (!p) util_die("col_cnt_tbl not found");
    p = strchr(p, '{');
    if (!p) util_die("col_cnt_tbl has no initialiser");
    p++;
    while (*p && *p != '}') {
        if (*p >= '0' && *p <= '9') {
            int v = 0;
            while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
            if (++idx == cid) value = v;
        } else {
            p++;
        }
    }
    free(src);
    return value;
}

static void test_engine_formulas(void)
{
    EngineLine lines[8];
    size_t n = engine_lines(lines, 8);
    /* test_every_engine_branch_is_modelled */
    CHECK_INT_EQ(n, 4);
    for (int i = 0; i < 4; i++) CHECK(find_line(lines, n, MODES[i].pl_name) != NULL);
    for (int i = 0; i < PL_DAT_N_FORM_PALETTES; i++) {
        bool in_modes = false;
        for (int j = 0; j < 4; j++)
            if (MODES[j].id == pl_dat_form_palettes[i].char_id) in_modes = true;
        CHECK(in_modes);
    }
    /* test_formulas_col_cnt_and_labels_match_the_engine */
    for (int i = 0; i < 4; i++) {
        const PlCharForms *cf = pl_dat_char_forms(MODES[i].id);
        const EngineLine *l = find_line(lines, n, MODES[i].pl_name);
        int id = -1, ln = -1;
        CHECK(fighter_id(MODES[i].pl_name, &id));
        CHECK_INT_EQ(id, MODES[i].id);
        CHECK(cf != NULL);
        if (!cf || !l) continue;
        CHECK_INT_EQ(cf->col_cnt, col_cnt(MODES[i].id));
        CHECK_INT_EQ(cf->n_labels, 2);
        CHECK(pl_dat_form_labels(MODES[i].id, &ln) == cf->labels);
        CHECK_INT_EQ(ln, 2);
        for (int color = 0; color < 6; color++) CHECK_INT_EQ(cf->ef_line[0](color), engine_eval(l, color));
    }
    for (size_t i = 0; i < n; i++) free(lines[i].expr);
}

static bool rgba_eq(PlRgba a, PlRgba b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static bool line_eq(const PlPalLine *a, const PlPalLine *b)
{
    for (int i = 0; i < 16; i++)
        if (!rgba_eq(a->c[i], b->c[i])) return false;
    return true;
}

static void test_mode_palettes(void)
{
    for (int m = 0; m < 4; m++) {
        PlDatArchive a;
        char err[256];
        char *path = dat_path(MODES[m].id);
        const PlCharForms *cf = pl_dat_char_forms(MODES[m].id);
        CHECK(pl_dat_open(&a, path, err, sizeof err));
        /* test_the_mode_line_is_the_ef_line_of_the_file_and_differs_from_the_costume */
        for (int color = 0; color < 6; color++) {
            size_t ef_word = (size_t)((cf->col_cnt * 128 + 0x300 + cf->ef_line[0](color) * 16) * 2);
            PlPalLine want;
            const PlPalLine *got = pl_dat_form_palette_line(&a, 1, color);
            memset(&want, 0, sizeof want);
            for (int i = 1; i < 16; i++) {
                const uint8_t *w = a.col_adrs.ptr + ef_word + 2 * (size_t)i;
                want.c[i] = pl_dat_argb4444_to_rgba(w[0] | (w[1] << 8));
            }
            CHECK(line_eq(got, &want));
            CHECK(!line_eq(got, pl_dat_form_palette_line(&a, 0, color)));
            CHECK(line_eq(pl_dat_form_palette_line(&a, 0, color), pl_dat_palette_line(&a, 0, color, true, 0)));
        }
        /* test_the_mode_replaces_bank_zero_only */
        {
            static const int banks[5] = {1, 5, 7, 8, 12};
            for (int i = 0; i < 5; i++) CHECK(line_eq(pl_dat_palette_line(&a, banks[i] << 4, 2, true, 1), pl_dat_palette_line(&a, banks[i] << 4, 2, true, 0)));
            CHECK(line_eq(pl_dat_palette_line(&a, 0, 2, true, 1), pl_dat_form_palette_line(&a, 1, 2)));
            CHECK(line_eq(pl_dat_palette_line(&a, 0, 2, true, 0), pl_dat_palette_line(&a, 0, 2, true, 0)));
        }
        pl_dat_close(&a);
        free(path);
    }
    /* a form past the labels, or a character with no forms, falls back to the costume line */
    {
        PlDatArchive a;
        char err[256];
        char *path = dat_path(0x22);
        CHECK(pl_dat_open(&a, path, err, sizeof err));
        CHECK(line_eq(pl_dat_form_palette_line(&a, 2, 3), pl_dat_form_palette_line(&a, 0, 3)));
        CHECK(line_eq(pl_dat_form_palette_line(&a, 0, 9), pl_dat_form_palette_line(&a, 0, 3))); /* the colour is taken mod 6 */
        DIES(pl_dat_form_palette_line(&a, -1, 3));
        pl_dat_close(&a);
        free(path);
        path = dat_path(0x00);
        CHECK(pl_dat_open(&a, path, err, sizeof err));
        CHECK(line_eq(pl_dat_form_palette_line(&a, 1, 2), pl_dat_form_palette_line(&a, 0, 2)));
        pl_dat_close(&a);
        free(path);
    }
}

/* Port of test_form_pages.py test_form_index_is_the_palette_selector_index, as far as it needs only pl_dat: the Sakura
 * labels in selector order (the Python compares them with the move catalog's form names, which are not ported). */
static void test_sakura_labels(void)
{
    int n = 0;
    const char *const *l = pl_dat_form_labels(0x22, &n);
    CHECK_INT_EQ(n, 2);
    CHECK_STR_EQ(l[0], "Sakura");
    CHECK_STR_EQ(l[1], "Dark Sakura");
}

/* Spot checks of a real archive against values read from the Python. */
static void test_ryu_archive(void)
{
    PlDatArchive a;
    char err[256];
    char *path = dat_path(0x00);
    CHECK(pl_dat_open(&a, path, err, sizeof err));
    CHECK(a.has_char_id);
    CHECK_INT_EQ(a.char_id, 0);
    CHECK_INT_EQ(a.raw_len, 557408);
    CHECK_INT_EQ(a.offsets[1], 425792);
    CHECK_INT_EQ(a.offsets[4], 0);
    CHECK_INT_EQ(a.parts[0].len, 425728);
    CHECK_INT_EQ(a.parts[3].len, 65536);
    CHECK_INT_EQ(a.parts[4].len, 0);
    CHECK_INT_EQ(pl_dat_cell_count(&a), 1533);
    CHECK_INT_EQ(pl_dat_spr_count(&a), 441);
    CHECK_INT_EQ(a.n_palettes, 57);
    CHECK_INT_EQ(a.palettes[0].c[0].a, 0);
    CHECK_INT_EQ(a.palettes[0].c[1].r, 0x11);
    CHECK_INT_EQ(a.palettes[0].c[2].r, 0xff);
    CHECK_INT_EQ(a.palettes[0].c[2].g, 0xcc);
    CHECK_INT_EQ(a.palettes[0].c[2].b, 0x99);
    CHECK_INT_EQ(a.palettes[0].c[2].a, 0xff);
    {
        PlCell c = pl_dat_decode_cell(&a, -1);
        CHECK(c.idx == NULL && c.w == 0 && c.h == 0);
        c = pl_dat_decode_cell(&a, 1533);
        CHECK(c.idx == NULL);
        c = pl_dat_decode_cell(&a, 0);
        {
            PlCell again = pl_dat_decode_cell(&a, 0);
            CHECK(c.idx == again.idx); /* the cache hands out the same buffer */
        }
    }
    {
        PlImage img;
        CHECK(!pl_dat_render_sprite(&a, -1, 0, false, NULL, 0, &img));
        CHECK(!pl_dat_render_sprite(&a, 441, 0, false, NULL, 0, &img));
        /* the number is masked with 0x7fff */
        CHECK(pl_dat_render_sprite(&a, 61, 0, false, NULL, 0, &img));
        {
            PlImage masked;
            CHECK(pl_dat_render_sprite(&a, 0x8000 | 61, 0, false, NULL, 0, &masked));
            CHECK_INT_EQ(masked.width, img.width);
            CHECK_INT_EQ(masked.height, img.height);
            CHECK_MEM_EQ(masked.rgba, img.rgba, (size_t)(img.width * img.height * 4));
            pl_image_free(&masked);
        }
        {
            /* a flip mirrors the rows and turns the origin around the width */
            PlImage flipped;
            CHECK(pl_dat_render_sprite(&a, 61, 0, true, NULL, 0, &flipped));
            CHECK_INT_EQ(flipped.width, img.width);
            CHECK(flipped.origin_x == (double)img.width - img.origin_x);
            CHECK(flipped.origin_y == img.origin_y);
            for (int64_t y = 0; y < img.height; y++)
                for (int64_t x = 0; x < img.width; x++)
                    if (memcmp(img.rgba + ((size_t)y * (size_t)img.width + (size_t)x) * 4,
                               flipped.rgba + ((size_t)y * (size_t)img.width + (size_t)(img.width - 1 - x)) * 4, 4) != 0)
                        CHECK(0);
            pl_image_free(&flipped);
        }
        {
            /* spr_prm zoom 2000 x 1000 doubles the width and keeps the height; a prm flip turns it the other way */
            static const int64_t prm[8] = {2000, 1000, 0, 0, 0, 0, 0, 0};
            static const int64_t prm_flip[8] = {0, 0, 0, 0, 0, 1, 0, 0};
            PlImage z, f;
            CHECK(pl_dat_render_sprite(&a, 61, 0, false, prm, 0, &z));
            CHECK_INT_EQ(z.width, 2 * img.width);
            CHECK_INT_EQ(z.height, img.height);
            CHECK(z.origin_x == img.origin_x * 2.0);
            pl_image_free(&z);
            CHECK(pl_dat_render_sprite(&a, 61, 0, false, prm_flip, 0, &f));
            CHECK(f.origin_x == (double)img.width - img.origin_x);
            pl_image_free(&f);
        }
        pl_image_free(&img);
    }
    pl_dat_close(&a);
    free(path);
}

static void test_malformed_dat_bounds(void)
{
    static const uint8_t bad_offsets[16] = {8, 0, 0, 0, 255, 255, 255, 255};
    static const uint8_t bad_count[4] = {255, 255, 255, 255};
    static const uint8_t cell[8] = {4, 0, 0, 0, 1, 1, 1, 1};
    static const uint8_t sprite[22] = {4, 0, 0, 0, 2, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 255, 127, 255, 127, 0, 0, 0, 0};
    static const uint8_t pixel[4] = {0};
    PlDatArchive a = {0};
    PlImage img = {0};
    a.cell_adrs.ptr = bad_offsets; a.cell_adrs.len = sizeof bad_offsets;
    a.spr_adrs.ptr = bad_offsets; a.spr_adrs.len = sizeof bad_offsets;
    CHECK_INT_EQ(pl_dat_cell_count(&a), 2);
    CHECK(pl_dat_decode_cell(&a, 1).idx == NULL);
    CHECK(!pl_dat_render_sprite(&a, 1, 0, false, NULL, 0, &img));
    a.cell_adrs.ptr = bad_count; a.cell_adrs.len = sizeof bad_count;
    a.spr_adrs.ptr = bad_count; a.spr_adrs.len = sizeof bad_count;
    CHECK_INT_EQ(pl_dat_cell_count(&a), 0);
    CHECK_INT_EQ(pl_dat_spr_count(&a), 0);
    a.cell_adrs.ptr = cell; a.cell_adrs.len = sizeof cell;
    a.spr_adrs.ptr = sprite; a.spr_adrs.len = sizeof sprite;
    CHECK(pl_dat_decode_cell(&a, 0).idx != NULL);
    CHECK(pl_dat_decode_cell(&a, INT64_C(4294967296)).idx == NULL);
    CHECK(!pl_dat_render_sprite(&a, 0, 0, false, NULL, 0, &img));
    pl_dat_close(&a);
    DIES(pl_dat_pad32(pixel, SIZE_MAX, NULL));
    DIES(pl_dat_scale_rgba_nearest(1, 1, pixel, 0, 0, NAN, 1, &img));
    DIES(pl_dat_scale_rgba_nearest(1, 1, pixel, 0, 0, 65536, 65536, &img));
    DIES(pl_dat_scale_rgba_nearest(65536, 65536, pixel, 0, 0, 1, 1, &img));
    size_t len;
    DIES(pl_dat_rgba_to_png_bytes(65536, 65536, pixel, &len));
}

static void test_patch_refuses_malformed_archive(void)
{
    uint8_t raw[96] = {64};
    char err[256];
    char *dir = tmp_dir("test_pl_dat");
    char *src = util_path_join(dir, "malformed.BIN");
    char *dst = util_path_join(dir, "malformed-out.BIN");
    static const uint8_t sentinel[] = {1, 2, 3};
    PlSlice empty = {0};
    CHECK(util_write_bytes(dst, sentinel, sizeof sentinel));
    for (int i = 0; i < 3; i++) {
        /* Header overlap, beyond EOF, decreasing nonzero offsets. */
        raw[4] = i == 0 ? 63 : i == 1 ? 97 : 80;
        raw[8] = i == 2 ? 64 : 0;
        CHECK(util_write_bytes(src, raw, sizeof raw));
        CHECK(pl_dat_patch_pl_dat(src, empty, empty, empty, empty, dst, err, sizeof err) < 0);
        size_t n;
        uint8_t *copy = util_read_bytes(src, &n);
        CHECK(copy && n == sizeof raw && !memcmp(copy, raw, n));
        free(copy);
        copy = util_read_bytes(dst, &n);
        CHECK(copy && n == sizeof sentinel && !memcmp(copy, sentinel, n));
        free(copy);
    }
    raw[4] = raw[8] = 96; /* legal repeated empty EOF boundaries */
    CHECK(util_write_bytes(src, raw, sizeof raw));
    PlSlice huge = {sentinel, UINT32_MAX - 31u};
    CHECK(pl_dat_patch_pl_dat(src, huge, empty, empty, empty, dst, err, sizeof err) < 0);
    huge.len = SIZE_MAX;
    CHECK(pl_dat_patch_pl_dat(src, huge, empty, empty, empty, dst, err, sizeof err) < 0);
    size_t n;
    uint8_t *copy = util_read_bytes(dst, &n);
    CHECK(copy && n == sizeof sentinel && !memcmp(copy, sentinel, n));
    free(copy);
    CHECK(pl_dat_patch_pl_dat(src, empty, empty, empty, empty, dst, err, sizeof err) > 0);
    remove(src);
    remove(dst);
    free(src);
    free(dst);
    free(dir);
}

void suite_pl_dat(void)
{
    if (!test_disc()) return;
    test_pad32();
    test_lz_unpack();
    test_spread_and_twiddle();
    test_argb4444();
    test_scale();
    test_png();
    test_file_names();
    test_open_errors();
    test_forms_table();
    test_ryu_archive();
    test_sprite_decoding_and_png();
    test_png_files();
    test_patch_and_grow();
    test_engine_formulas();
    test_mode_palettes();
    test_sakura_labels();
    test_malformed_dat_bounds();
    test_patch_refuses_malformed_archive();
}
