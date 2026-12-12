/* Tests of pl_dat_build.c and pl_spr_import.c on a copy of the disc's PL03_DAT.BIN (skipped when the file is absent):
 * building is idempotent, it leaves parts 2-4 and 9-15 as they are, it adds the recipe's sprites, a second build finds
 * nothing to change and does not touch the file, and a write keeps another name of the old file (a hard link) intact. */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <windows.h>

#include "pl_dat.h"
#include "pl_dat_build.h"
#include "pl_spr_import.h"
#include "test.h"
#include "util.h"

void suite_pl_dat_build(void);

static char *disc_file(void)
{
    char *dir = util_path_join(test_root(), "ports/build-dist/disc");
    char *path = util_path_join(dir, "PL03_DAT.BIN");
    free(dir);
    return path;
}

/* the bytes of a file, or NULL */
static unsigned char *read_all(const char *path, size_t *n)
{
    return util_read_bytes(path, n);
}

static void test_find_root(void)
{
    char *root = pl_dat_find_root(test_tmp()); /* <build>/test_tmp is inside the repository */
    char *probe;
    CHECK(root != NULL);
    if (!root) return;
    probe = util_path_join(root, "data/char_03.c");
    CHECK(util_file_exists(probe));
    free(probe);
    free(root);
}

static void test_build_copy(void)
{
    char *src = disc_file(), *dir = util_path_join(test_tmp(), "pl_dat_build"), *copy, err[512] = "";
    size_t n0 = 0, n1 = 0, n2 = 0;
    unsigned char *orig, *written, *again;
    PlDatBuild b;
    PlDatArchive a0, a1;
    struct stat st1, st2;

    if (!util_file_exists(src)) {
        printf("note: test_pl_dat_build skipped the real file: no %s\n", src);
        free(src);
        free(dir);
        return;
    }
    CHECK(util_mkdirs(dir));
    copy = util_path_join(dir, "PL03_DAT.BIN");
    orig = read_all(src, &n0);
    CHECK(orig != NULL && n0 > 64);
    CHECK(util_write_bytes(copy, orig, n0));

    /* the first build: parts 2-4 and 9-15 as they were, the recipe's ten sprites after the originals */
    CHECK(pl_dat_build_char(test_root(), 3, copy, &b, err, sizeof err));
    CHECK(b.has_recipe);
    CHECK(b.file != NULL);
    CHECK(pl_dat_build_write(copy, &b, err, sizeof err));
    CHECK(pl_dat_open(&a0, src, err, sizeof err));
    CHECK(pl_dat_open(&a1, copy, err, sizeof err));
    for (int i = 2; i < 16; i++) {
        if (i >= 5 && i <= 8) continue;
        CHECK_INT_EQ(a0.parts[i].len, a1.parts[i].len);
        if (a0.parts[i].len == a1.parts[i].len && a0.parts[i].len) CHECK_MEM_EQ(a0.parts[i].ptr, a1.parts[i].ptr, a0.parts[i].len);
    }
    CHECK(pl_dat_spr_count(&a1) >= 953);
    CHECK(pl_dat_cell_count(&a1) >= 3242);
    pl_dat_close(&a0);
    pl_dat_close(&a1);
    pl_dat_build_free(&b);

    /* the second build: the file is what the sources give, so there is nothing to write and the file is not touched */
    written = read_all(copy, &n1);
    CHECK(stat(copy, &st1) == 0);
    CHECK(pl_dat_build_char(test_root(), 3, copy, &b, err, sizeof err));
    CHECK(!b.differs);
    CHECK_INT_EQ(b.file_len, n1);
    CHECK_MEM_EQ(b.file, written, n1 < b.file_len ? n1 : b.file_len);
    for (int i = 0; i < 16; i++) CHECK(!b.part_differs[i]);
    Sleep(1100); /* a rewrite would move the modification time */
    CHECK(pl_dat_build_write(copy, &b, err, sizeof err));
    CHECK(stat(copy, &st2) == 0);
    CHECK(st1.st_mtime == st2.st_mtime);
    again = read_all(copy, &n2);
    CHECK_INT_EQ(n1, n2);
    CHECK_MEM_EQ(written, again, n1 < n2 ? n1 : n2);
    {
        char *line = pl_dat_build_describe(&b);
        CHECK(strstr(line, "up to date") != NULL);
        free(line);
    }
    pl_dat_build_free(&b);
    free(again);
    free(written);
    free(orig);
    free(copy);
    free(dir);
    free(src);
}

static void test_write_keeps_hard_link(void)
{
    char *src = disc_file(), *dir = util_path_join(test_tmp(), "pl_dat_build_link"), err[512] = "";
    char *copy, *link;
    size_t n = 0, off5, n_link = 0, n_copy = 0;
    unsigned char *orig, *flipped, *via_link, *via_copy;
    PlDatBuild b;

    if (!util_file_exists(src)) {
        free(src);
        free(dir);
        return;
    }
    CHECK(util_mkdirs(dir));
    copy = util_path_join(dir, "PL03_DAT.BIN");
    link = util_path_join(dir, "PL03_LINK.BIN");
    DeleteFileA(link);
    orig = read_all(src, &n);
    CHECK(orig != NULL && n > 64);
    /* one byte of part 5 changed, so the build has something to put back */
    off5 = (size_t)orig[20] | ((size_t)orig[21] << 8) | ((size_t)orig[22] << 16) | ((size_t)orig[23] << 24);
    CHECK(off5 + 64 < n);
    flipped = util_xmalloc(n);
    memcpy(flipped, orig, n);
    flipped[off5 + 40] ^= 0x5a;
    CHECK(util_write_bytes(copy, flipped, n));
    CHECK(CreateHardLinkA(link, copy, NULL) != 0);

    CHECK(pl_dat_build_char(test_root(), 3, copy, &b, err, sizeof err));
    CHECK(b.differs);
    CHECK(b.part_differs[5]);
    CHECK(pl_dat_build_write(copy, &b, err, sizeof err));
    via_link = read_all(link, &n_link);
    via_copy = read_all(copy, &n_copy);
    CHECK_INT_EQ(n_link, n);
    CHECK_MEM_EQ(via_link, flipped, n_link < n ? n_link : n); /* the other name still has the old bytes */
    CHECK_INT_EQ(n_copy, b.file_len);
    CHECK_MEM_EQ(via_copy, b.file, n_copy < b.file_len ? n_copy : b.file_len);

    pl_dat_build_free(&b);
    free(via_link);
    free(via_copy);
    free(flipped);
    free(orig);
    DeleteFileA(link);
    free(link);
    free(copy);
    free(dir);
    free(src);
}

static void test_recipe_errors(void)
{
    char *dir = util_path_join(test_tmp(), "pl_dat_build_recipe"), *path, err[256] = "";
    PlSprRecipe rc;
    CHECK(util_mkdirs(dir));
    path = util_path_join(dir, "r.txt");
    CHECK(util_write_text(path, "base_sprites 10\nbase_cells 20\nsprite 3 -30 nearest 1,1 0,0;5,0;5,5\n"));
    CHECK(pl_spr_recipe_load(path, &rc, err, sizeof err));
    CHECK_INT_EQ(rc.base_sprites, 10);
    CHECK_INT_EQ(rc.base_cells, 20);
    CHECK_INT_EQ(rc.items.n, 1);
    CHECK_INT_EQ(rc.items.v[0].npoly, 3);
    pl_spr_recipe_free(&rc);
    CHECK(util_write_text(path, "base_sprites 10\nbase_cells 20\nsprite 3 -30 sideways 1,1 0,0;5,0;5,5\n"));
    CHECK(!pl_spr_recipe_load(path, &rc, err, sizeof err));
    CHECK(strstr(err, "mode is nearest or rotsprite") != NULL);
    CHECK(util_write_text(path, "base_sprites 10\n"));
    CHECK(!pl_spr_recipe_load(path, &rc, err, sizeof err));
    free(path);
    free(dir);
}

/* A recipe on the disc's PL1E_DAT.BIN: the file builds, every check of sprite_import --verify passes, and a build from its
 * own output gives the same bytes. `first` says which kind the recipe's first item must be: 'i' an image, 'c' a compose block. */
static void check_recipe_roundtrip(const char *src, const char *recipe, const char *dir, size_t min_items, char first)
{
    char *out1, *report, err[512] = "";
    PlSprRecipe rc;
    PlDatArchive a, b;
    PlSprParts p1, p2;
    uint8_t *f1, *f2;
    size_t n1 = 0, n2 = 0;
    int colors[3] = {0, 2, 5};
    FILE *rep;

    CHECK(util_mkdirs(dir));
    out1 = util_path_join(dir, "PL1E_DAT.BIN");
    report = util_path_join(dir, "verify.txt");
    CHECK(pl_spr_recipe_load(recipe, &rc, err, sizeof err));
    CHECK(rc.items.n >= min_items);
    if (rc.items.n) CHECK(first == 'i' ? rc.items.v[0].image : rc.items.v[0].compose);
    CHECK(pl_dat_open(&a, src, err, sizeof err));
    CHECK(pl_spr_import_build(&a, &rc, NULL, &p1, err, sizeof err));
    f1 = pl_spr_import_assemble(&a, &p1, NULL, &n1, err, sizeof err);
    CHECK(f1 != NULL);
    if (f1) {
        CHECK(util_write_bytes(out1, f1, n1));
        CHECK(pl_dat_open(&b, out1, err, sizeof err));
        CHECK_INT_EQ(pl_dat_spr_count(&b), rc.base_sprites + (long)rc.items.n);
        rep = fopen(report, "w");
        CHECK(rep != NULL);
        if (rep) {
            CHECK_INT_EQ(pl_spr_import_verify(&a, &b, n1, &rc, colors, 3, rep, err, sizeof err), 0);
            fclose(rep);
        }
        /* the output as the input: what the first build appended is dropped first, so the bytes are the same */
        CHECK(pl_spr_import_build(&b, &rc, NULL, &p2, err, sizeof err));
        f2 = pl_spr_import_assemble(&b, &p2, NULL, &n2, err, sizeof err);
        CHECK(f2 != NULL);
        CHECK_INT_EQ(n1, n2);
        if (f2 && n1 == n2) CHECK_MEM_EQ(f1, f2, n1);
        free(f2);
        pl_spr_parts_free(&p2);
        pl_dat_close(&b);
    }
    free(f1);
    pl_spr_parts_free(&p1);
    pl_dat_close(&a);
    pl_spr_recipe_free(&rc);
    free(report);
    free(out1);
}

/* The tracked recipe of Akuma (data/sprites/char_1e.txt: `image` items, the hand-drawn follow-up and its impact fire) on
 * the disc's PL1E_DAT.BIN (skipped when the file is absent): the body and fire pictures, then the vanish and reappear blocks. */
static void test_image_recipe(void)
{
    char *disc = util_path_join(test_root(), "ports/build-dist/disc"), *src = util_path_join(disc, "PL1E_DAT.BIN");
    char *recipe = util_path_join(test_root(), "data/sprites/char_1e.txt");
    char *dir = util_path_join(test_tmp(), "pl_dat_build_image");

    free(disc);
    if (!util_file_exists(src) || !util_file_exists(recipe)) {
        printf("note: test_pl_dat_build skipped the image recipe: no %s or no %s\n", src, recipe);
    } else {
        check_recipe_roundtrip(src, recipe, dir, 21, 'i');
    }
    free(dir);
    free(recipe);
    free(src);
}

/* The two kinds of item the tracked recipe no longer shows, on a recipe made here: a compose block (parts erased and set
 * by hand) and an `image` item from a small PNG with colors= and map=, and the error of a colour that maps to nothing,
 * which names the pixel. */
static void test_small_recipe(void)
{
    char *disc = util_path_join(test_root(), "ports/build-dist/disc"), *src = util_path_join(disc, "PL1E_DAT.BIN");
    char *dir = util_path_join(test_tmp(), "pl_dat_build_small"), *recipe, *png, *bad, err[512] = "";
    uint8_t rgba[8 * 8 * 4] = {0}, *bytes, mask[8 * 8 * 4] = {0};
    size_t nb = 0;
    PlSprRecipe rc;
    PlDatArchive a;
    PlSprRender r;

    free(disc);
    if (!util_file_exists(src)) {
        printf("note: test_pl_dat_build skipped the small recipe: no %s\n", src);
        free(src);
        free(dir);
        return;
    }
    CHECK(util_mkdirs(dir));
    for (int y = 2; y < 8; y++)
        for (int x = 1; x < 6; x++) {
            uint8_t *p = rgba + ((size_t)y * 8 + (size_t)x) * 4;
            p[0] = x == 3 ? 0xff : 0x20;
            p[1] = x == 3 ? 0x80 : 0x40;
            p[2] = 0x10;
            p[3] = 255;
        }
    bytes = pl_dat_rgba_to_png_bytes(8, 8, rgba, &nb);
    png = util_path_join(dir, "tiny.png");
    CHECK(util_write_bytes(png, bytes, nb));
    free(bytes);
    /* a picture in colour 111111 (index 1 and index c of Akuma's line at costume 0) and an alt mask opaque at its pixel 2,3 */
    for (int y = 2; y < 8; y++)
        for (int x = 1; x < 6; x++) {
            uint8_t *p = rgba + ((size_t)y * 8 + (size_t)x) * 4;
            p[0] = p[1] = p[2] = 0x11;
            p[3] = 255;
        }
    bytes = pl_dat_rgba_to_png_bytes(8, 8, rgba, &nb);
    png = util_path_join(dir, "black.png");
    CHECK(util_write_bytes(png, bytes, nb));
    free(bytes);
    free(png);
    mask[((size_t)3 * 8 + 2) * 4] = mask[((size_t)3 * 8 + 2) * 4 + 3] = 255;
    bytes = pl_dat_rgba_to_png_bytes(8, 8, mask, &nb);
    png = util_path_join(dir, "alt.png");
    CHECK(util_write_bytes(png, bytes, nb));
    free(bytes);
    free(png);
    png = util_path_join(dir, "tiny.png");
    recipe = util_path_join(dir, "small.txt");
    CHECK(util_write_text(recipe,
                          "base_sprites 525\nbase_cells 1759\n"
                          "compose 91\n  erase 0,12;24,12;24,26;21,26;21,40;0,40 only=123456ef\n  row 12,37 06554\nend\n"
                          "image tiny.png 4,7 bank=7 colors=204010,FF8010\n"
                          "image tiny.png 4,7 flip map=204010:3,FF8010:4\n"
                          "image black.png 4,7\n"
                          "image black.png 4,7 alt=alt.png\n"
                          "compose 528\n  stripes 5 0\nend\n"));
    check_recipe_roundtrip(src, recipe, dir, 6, 'c');
    /* the picture of the first image item: 5x6 pixels, the middle column colour 2, the origin as written (4,7 minus the crop 1,2) */
    CHECK(pl_spr_recipe_load(recipe, &rc, err, sizeof err));
    CHECK(pl_dat_open(&a, src, err, sizeof err));
    CHECK(pl_spr_item_render(&a, &rc, 1, &r, err, sizeof err));
    CHECK_INT_EQ(r.width, 5);
    CHECK_INT_EQ(r.height, 6);
    CHECK_INT_EQ(r.origin_x, 3);
    CHECK_INT_EQ(r.origin_y, 5);
    CHECK_INT_EQ(r.code[2], 0x72);
    CHECK_INT_EQ(r.code[0], 0x71);
    pl_spr_render_free(&r);
    /* flipped: the origin mirrored with the picture (8 - 4, less the crop 2) */
    CHECK(pl_spr_item_render(&a, &rc, 2, &r, err, sizeof err));
    CHECK_INT_EQ(r.origin_x, 2);
    pl_spr_render_free(&r);
    /* a colour the line has twice takes the lower index (1), or the higher (c) where the alt mask is opaque: the mask's pixel 2,3
       is the picture's pixel 1,1 after the crop (1,2) */
    CHECK(pl_spr_item_render(&a, &rc, 3, &r, err, sizeof err));
    CHECK_INT_EQ(r.code[1 * r.width + 1], 0x01);
    pl_spr_render_free(&r);
    CHECK(pl_spr_item_render(&a, &rc, 4, &r, err, sizeof err));
    CHECK_INT_EQ(r.code[1 * r.width + 1], 0x0c);
    CHECK_INT_EQ(r.code[0], 0x01);
    pl_spr_render_free(&r);
    /* a compose item on the image item 528 as its base (canvas = the picture's own grid): `stripes 5 0` clears the pixel column 5,
       the picture's last one, and the origin stays */
    CHECK(pl_spr_item_render(&a, &rc, 5, &r, err, sizeof err));
    CHECK_INT_EQ(r.width, 4);
    CHECK_INT_EQ(r.height, 6);
    CHECK_INT_EQ(r.origin_x, 3);
    CHECK_INT_EQ(r.code[0], 0x01);
    pl_spr_render_free(&r);
    pl_dat_close(&a);
    pl_spr_recipe_free(&rc);
    /* a colour in no list and in no palette line: the error names the file and the pixel */
    bad = util_path_join(dir, "bad.txt");
    CHECK(util_write_text(bad, "base_sprites 525\nbase_cells 1759\nimage tiny.png 4,7 colors=204010\n"));
    CHECK(pl_spr_recipe_load(bad, &rc, err, sizeof err));
    CHECK(pl_dat_open(&a, src, err, sizeof err));
    CHECK(!pl_spr_item_render(&a, &rc, 0, &r, err, sizeof err));
    CHECK(strstr(err, "tiny.png") != NULL && strstr(err, "pixel 3,2") != NULL && strstr(err, "FF8010") != NULL);
    pl_dat_close(&a);
    pl_spr_recipe_free(&rc);
    free(bad);
    free(recipe);
    free(png);
    free(dir);
    free(src);
}

void suite_pl_dat_build(void)
{
    test_find_root();
    test_recipe_errors();
    test_image_recipe();
    test_small_recipe();
    test_build_copy();
    test_write_keeps_hard_link();
}
