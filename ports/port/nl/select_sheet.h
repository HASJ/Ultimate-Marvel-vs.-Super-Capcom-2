/* The new select screens' own art (select_sheet.c): the layers and the letters of one layout in one theme, from
   selects/<layout>-<theme>.SEL, which tools/select_bake makes (its format.md says what is in one). A thread reads it, only
   the pages of the aspect in use, and the renderer takes them a part a frame. As select_art.h's, nothing of it is the
   game's. */
#ifndef SELECT_SHEET_H
#define SELECT_SHEET_H

#include <stdint.h>
#include "rd.h"

enum { SHEET_PAGES = 3 };           /* the most an aspect of any file has */

typedef struct {
    int16_t x, y;                   /* its place from the layer's origin or the letter's pen, in texels */
    uint16_t u, v, w, h;            /* and in the page */
    const RD_TEXTURE* tex;
} SHEET_PIECE;

typedef struct {
    char name[15];
    int16_t x, y, w, h;             /* the box of its pieces, in texels */
    int pieces;
    const SHEET_PIECE* piece;
} SHEET_LAYER;

typedef struct {
    int code;
    float advance;                  /* texels */
    const SHEET_PIECE *fill, *edge; /* NULL: none */
} SHEET_GLYPH;

typedef struct {
    char name[9];
    int coloured;                   /* its letters are pictures: drawn in white, and with no edge */
    float size;                     /* texels */
    int glyphs;
    const SHEET_GLYPH* glyph;
} SHEET_FONT;

typedef struct {
    int layout, theme, aspect;      /* sel_look.h's SELECT_RIBBON..., fight_hud.h's HUD_CHROME..., 0 16:9 or 1 4:3 */
    int layers, fonts;
    SHEET_LAYER* layer;
    SHEET_FONT* font;
} SHEET;

/* Asked in each drawn frame of the scene: that art, once the renderer has it whole; until then, after a change of theme or
   aspect, the art of the same layout shown so far; NULL while there is none. *broken: it is not coming (no file) */
const SHEET* select_sheet(int layout, int theme, int aspect, int* broken);
/* the scene will open soon: the art is read, and not yet given to the renderer */
void select_sheet_ready(int layout, int theme, int aspect);

const SHEET_LAYER* sheet_layer(const SHEET* s, const char* name);
const SHEET_FONT* sheet_font(const SHEET* s, const char* name);
const SHEET_GLYPH* sheet_glyph(const SHEET_FONT* f, int code);

/* the frames drawn so far, of any scene */
uint32_t select_sheet_now(void);
/* once a drawn frame, whatever the scene (select_art_frame) */
void select_sheet_frame(void);

#endif
