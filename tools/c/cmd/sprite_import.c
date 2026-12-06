/* sprite_import: adds sprites made from existing ones to a PLxx_DAT.BIN, as new cells and new sprite entries appended to
 * parts 0 and 1. A new sprite is either one sprite with one polygon turned around a pivot (a `sprite` line, as
 * sprite_export --rotate-poly shows it) or a pose put together in steps (a `compose` block: parts turned, moved, erased,
 * pasted from other sprites, and pixels set by hand), or a picture drawn by hand (an `image` line: a PNG file whose colours become
 * palette codes), as sprite_export --recipe shows it.
 *
 *   sprite_import --dat IN --out OUT --recipe FILE [--verify] [--colors A,B,C]
 *
 * The recipe is a text file (the format is in docs/SPRITE_TOOLS.md; data/sprites/char_03.txt has `sprite` lines,
 * data/sprites/char_1e.txt has `image` lines). The tool first drops every cell and sprite
 * past base_cells and base_sprites (what an earlier run appended), so running it on its own output gives the same file.
 * Existing cell and sprite numbers never change (their offsets move, the tables grow); parts 2 to 15 are copied as they are.
 * The new sprite i of the recipe is sprite base_sprites + i. A turned sprite is made from the indexed image (palette bank
 * and colour index per pixel), so it follows every costume colour; its cells are squares of 8, 16 and 32 dots, one tile
 * each (lib/pl_spr_pack.c).
 *
 * --verify reads OUT back and checks (it exits with status 1 when any of it fails): the new sprites render, at each of
 * the --colors (default 0,2,5), as the RGBA rotation of the source sprite of the input file does, compared from the
 * sprite origin outwards (a pixel outside either image is transparent), with the count of differing pixels printed per
 * sprite (the sprite of a `compose` block or an `image` line is instead read back as palette codes and compared with the item made again
 * from the input file and its PNG: equal codes are equal pixels at every colour); every old sprite renders as before at colour 0; parts 2 to 15 are the input's; the old cells and sprites are
 * the input's; every new cell passes the shape rules of sprite_tex_set; the file is under the size limit.
 * An error prints one line to stderr and exits with status 1; a bad command line exits with status 2. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pl_dat.h"
#include "pl_spr_import.h"
#include "util.h"

static const char *const USAGE = "usage: sprite_import --dat IN --out OUT --recipe FILE [--verify] [--colors A,B,C]\n";

static _Noreturn void usage_error(const char *msg)
{
    fputs(USAGE, stderr);
    fprintf(stderr, "sprite_import: error: %s\n", msg);
    exit(2);
}

static _Noreturn void fail(const char *fmt, ...) UTIL_PRINTF(1, 2);
static _Noreturn void fail(const char *fmt, ...)
{
    va_list ap;
    fputs("sprite_import: error: ", stderr);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    exit(1);
}

int main(int argc, char **argv)
{
    const char *in_path = NULL, *out_path = NULL, *recipe_path = NULL;
    int colors[16] = {0, 2, 5}, ncolors = 3;
    bool do_verify = false;
    PlDatArchive a;
    char err[256];
    PlSprRecipe rc;
    PlSprParts np;
    size_t out_len = 0;
    uint8_t *out_bytes;
    size_t in_size = 0;

    for (int i = 1; i < argc; i++) {
        const char *o = argv[i];
        if (!strcmp(o, "-h") || !strcmp(o, "--help")) {
            fputs(USAGE, stdout);
            return 0;
        }
        if (!strcmp(o, "--verify")) {
            do_verify = true;
            continue;
        }
        if (i + 1 >= argc) usage_error("an option needs a value");
        if (!strcmp(o, "--dat")) in_path = argv[++i];
        else if (!strcmp(o, "--out")) out_path = argv[++i];
        else if (!strcmp(o, "--recipe")) recipe_path = argv[++i];
        else if (!strcmp(o, "--colors")) {
            char *p = argv[++i];
            ncolors = 0;
            while (*p) {
                char *end;
                long v = strtol(p, &end, 10);
                if (end == p || ncolors >= 16) usage_error("bad --colors");
                colors[ncolors++] = (int)v;
                p = *end == ',' ? end + 1 : end;
                if (end == p && *end) usage_error("bad --colors");
            }
            if (!ncolors) usage_error("--colors is empty");
        } else {
            usage_error("unknown option");
        }
    }
    if (!in_path || !out_path || !recipe_path) usage_error("--dat, --out and --recipe are required");

    if (!pl_spr_recipe_load(recipe_path, &rc, err, sizeof err)) fail("%s", err);
    if (!pl_dat_open(&a, in_path, err, sizeof err)) fail("%s", err);
    {
        unsigned char *tmp = util_read_bytes(in_path, &in_size);
        free(tmp);
    }
    if (!pl_spr_import_build(&a, &rc, stdout, &np, err, sizeof err)) fail("%s", err);
    out_bytes = pl_spr_import_assemble(&a, &np, NULL, &out_len, err, sizeof err);
    if (!out_bytes) fail("%s", err);
    {
        char *dir = util_xstrdup(out_path), *cut = NULL;
        for (char *p = dir; *p; p++)
            if (*p == '/' || *p == '\\') cut = p;
        if (cut) {
            *cut = '\0';
            if (!util_mkdirs(dir)) fail("cannot create %s", dir);
        }
        free(dir);
    }
    if (!util_write_bytes(out_path, out_bytes, out_len)) fail("cannot write %s", out_path);
    printf("  %zu new cells, %zu cell bytes; file %zu -> %zu bytes (part 0 %zu -> %zu, part 1 %zu -> %zu)\n", np.new_cells, np.cell_bytes, in_size,
           out_len, a.parts[0].len, np.len0, a.parts[1].len, np.len1);
    free(out_bytes);
    pl_spr_parts_free(&np);
    if (do_verify) {
        PlDatArchive b;
        int failures;
        if (!pl_dat_open(&b, out_path, err, sizeof err)) fail("%s", err);
        failures = pl_spr_import_verify(&a, &b, out_len, &rc, colors, ncolors, stdout, err, sizeof err);
        if (failures < 0) fail("%s", err);
        pl_dat_close(&b);
        pl_dat_close(&a);
        return failures ? 1 : 0;
    }
    pl_dat_close(&a);
    return 0;
}
