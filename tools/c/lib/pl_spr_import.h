/* pl_spr_import: adds sprites made from existing ones to a PLxx_DAT.BIN: the recipe file (data/sprites/char_XX.txt), the
 * new parts 0 and 1 and the checks of the result. What cmd/sprite_import.c does, here so that char_dat_build can call it
 * too. A recipe item is a `sprite` line (one polygon of a sprite turned around a pivot, as sprite_export --rotate-poly
 * shows it), a `compose` block (a base sprite taken through steps: see PlSprOp) or an `image` line (a picture read from a PNG
 * file: see PlSprItem); docs/SPRITE_TOOLS.md has the format.
 *
 * The build drops every cell and sprite past the recipe's base_cells and base_sprites first (what an earlier build
 * appended), so building from its own output gives the same bytes. Existing cell and sprite numbers never change (their
 * offsets move, the tables grow). The new sprite i of the recipe is sprite base_sprites + i. */
#ifndef MVC2TOOLS_PL_SPR_IMPORT_H
#define MVC2TOOLS_PL_SPR_IMPORT_H

#include <stdbool.h>
#include <stdio.h>

#include "pl_dat.h"
#include "pl_spr_rot.h"
#include "util.h"

/* the buffer of the game for a character file is 0x145000 bytes (include/load.h PL_SPR_SET_BUFF) */
enum { PL_SPR_IMPORT_MAX_FILE_SIZE = 0x140000 };

/* One step of a compose block. The canvas of a block starts as the base sprite's image; its coordinates are the pixels of
 * that image (the same numbers sprite_export's grid shows on the base sprite), negative or past its size once the canvas
 * has grown. TURN, MOVE, ERASE, ROW and ORIGIN use canvas coordinates; PASTE cuts from the sprite `source` (an original
 * sprite, in pixels of its image, or a sprite an earlier item of the recipe makes, in that item's coordinates), turns the
 * part around `pivot` and puts it where the pivot lands on the canvas point `at`. */
typedef enum { PL_OP_TURN, PL_OP_MOVE, PL_OP_ERASE, PL_OP_PASTE, PL_OP_BANK, PL_OP_ROW, PL_OP_ORIGIN, PL_OP_STRIPES } PlSprOpKind;

typedef struct {
    PlSprOpKind kind;
    int source;      /* PASTE */
    double angle;    /* TURN, PASTE */
    PlRotMode mode;  /* TURN, PASTE */
    PlPt pivot;      /* TURN, PASTE */
    PlPt *poly;      /* TURN, MOVE, ERASE, PASTE */
    int npoly;
    PlPt at;         /* PASTE */
    bool behind;     /* TURN, MOVE, PASTE: only where the canvas is still empty */
    bool flip;       /* PASTE: the part mirrored left to right around the pivot before the turn */
    unsigned only;   /* TURN, MOVE, ERASE, PASTE: when not 0, bit i set = the pixels of colour index i are taken, the others left */
    int x, y;        /* MOVE: the shift; ROW: the canvas pixel of the first character; ORIGIN: the point; BANK: x is the bank */
    char *text;      /* ROW: one character per pixel: `.` leaves it, `0` clears it, `1`-`f` sets that colour index */
    size_t lineno;
} PlSprOp;

typedef struct {
    int source; /* the sprite turned (a `sprite` line) or the base of the block (a `compose` block) */
    double angle;
    PlRotMode mode;
    PlPt pivot;
    PlPt *poly;
    int npoly;
    char *poly_text;
    bool compose;
    VEC(PlSprOp) ops;
    /* an `image` item: a picture read from a PNG file (source is -1). Its opaque pixels become palette codes: a colour listed
     * in `colors` is that line's colour index 1, 2, ... in the order listed, otherwise the colour is looked for in palette
     * line `bank` of the input file at costume colour 0. `flip` mirrors the picture left to right (the origin with it). */
    bool image;
    char *path;       /* as written in the recipe */
    char *alt;        /* `alt=FILE`: a mask PNG of the picture's size; where it is opaque, a colour the palette line has at two indices takes the higher one (default: the lower) */
    bool flip;
    int bank;
    int ox, oy;       /* the sprite's origin, in the PNG's pixels as drawn, before the flip */
    int ncolors;
    uint32_t colors[15]; /* 0xRRGGBB */
    int nmap;            /* `map=RRGGBB:I,...`: a colour made colour index I, ahead of the colors list and the palette search */
    uint32_t map_rgb[16];
    int map_idx[16];
} PlSprItem;

typedef struct {
    long base_sprites, base_cells;
    VEC(PlSprItem) items;
    char *dir; /* the recipe file's folder: the paths of `image` items are relative to it (NULL: the current folder) */
} PlSprRecipe;

/* pl_spr_recipe_load: false with a message in err (it names the file and line) when the file is missing or wrong. */
bool pl_spr_recipe_load(const char *path, PlSprRecipe *out, char *err, size_t err_size);
void pl_spr_recipe_free(PlSprRecipe *rc);

/* The path of an `image` item's PNG file: its path from the recipe, made relative to the recipe file's folder. Malloc'ed. */
char *pl_spr_image_path(const PlSprRecipe *rc, const PlSprItem *it);

/* The picture of recipe item i: palette codes, the origin (pixels from the picture's top-left corner) and the canvas
 * coordinates of the picture's top-left corner (for a `sprite` line the pixel of the source image, which may be negative
 * where the turned part left the image; for a compose block the canvas coordinate, see PlSprOp). Free with
 * pl_spr_render_free. False with a message in err. */
typedef struct {
    int width, height;
    uint32_t *code;
    int origin_x, origin_y;
    int cx0, cy0;
} PlSprRender;

bool pl_spr_item_render(PlDatArchive *a, const PlSprRecipe *rc, size_t i, PlSprRender *out, char *err, size_t err_size);
void pl_spr_render_free(PlSprRender *r);

/* The colours of codes at costume colour `color` (the render_sprite palette rule), as RGBA bytes; code 0 is transparent. */
uint8_t *pl_spr_codes_to_rgba(const PlDatArchive *a, const uint32_t *code, int w, int h, int color);

/* The new parts 0 and 1 (malloc'ed). */
typedef struct {
    uint8_t *part0, *part1;
    size_t len0, len1;
    size_t new_cells, cell_bytes;
} PlSprParts;

/* pl_spr_import_build: the parts 0 and 1 of the archive `a` with the recipe's sprites added. When log is not NULL it gets
 * the table of the new sprites. False with a message in err when the archive has fewer sprites or cells than the recipe's
 * base, a source sprite has no image or is not an original, or a turn fails. Free with pl_spr_parts_free. */
bool pl_spr_import_build(PlDatArchive *a, const PlSprRecipe *rc, FILE *log, PlSprParts *out, char *err, size_t err_size);
void pl_spr_parts_free(PlSprParts *p);

/* pl_spr_import_assemble: the file image of `a` with its parts 0 and 1 replaced by `p` and, when repl is not NULL, every
 * part i of repl with a non-NULL ptr replacing the part i (as a PlSlice whose ptr is NULL stays as it is). Malloc'ed,
 * *out_len bytes; NULL with a message in err when the file passes PL_SPR_IMPORT_MAX_FILE_SIZE or a part is invalid. */
uint8_t *pl_spr_import_assemble(const PlDatArchive *a, const PlSprParts *p, const PlSlice repl[16], size_t *out_len, char *err,
                                size_t err_size);

/* pl_spr_import_verify: reads the output archive `b` (the file's length is out_len) back against the input `a` and checks it:
 * the new sprites render, at each of the colours, as the RGBA rotation of the source sprite of the input does, compared from
 * the sprite origin outwards (a pixel outside either image is transparent), and the sprite of a compose block has the
 * palette codes of the block made again from the input; every old sprite renders as before at colour 0;
 * parts 2 to 15 are the input's; the old cells and sprites are the input's; every new cell passes the shape rules of
 * sprite_tex_set; the file is under the size limit. The report goes to `report`. Returns the number of failed checks, or -1
 * with a message in err when a check could not run. */
int pl_spr_import_verify(PlDatArchive *a, PlDatArchive *b, size_t out_len, const PlSprRecipe *rc, const int *colors, int ncolors,
                         FILE *report, char *err, size_t err_size);

#endif
