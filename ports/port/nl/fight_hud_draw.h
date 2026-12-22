/* What the fight HUD's own files share: the brush, the strips and the meter's cells.
   Positions are in the game's 640 by 480 front plane, drawn at up to several times that on the GPU. */
#ifndef FIGHT_HUD_DRAW_H
#define FIGHT_HUD_DRAW_H

#include <stdint.h>
#include "rd.h"
#include "fight_hud.h"

typedef struct {
    int side, style;
    float alpha, light;
} HudBrush;

enum { HUD_OVER, HUD_ADD };     /* src alpha over, src alpha added */

float hud_mirror(int side, float x);                        /* player 2's x is 640 - x */
unsigned hud_blend(unsigned a, unsigned b, float t);        /* ARGB, t of b; the alpha comes out 255 */
unsigned hud_shade(HudBrush b, unsigned c);                 /* c at the brush's alpha and light */
void hud_strip(const RD_TEXTURE* tex, int blend, const RD_VTX* v, int n);   /* a triangle strip, x already mirrored */

/* The meter's five glass cells, player 1's side: the windows of the frames in fight_hud.svg */
typedef struct {
    float x, y, w, h, gap, slant;       /* slant: how far a cell's bottom is moved in x from its top */
} HudCells;

static const HudCells hud_cells[HUD_STYLE_COUNT] = {
    { 0 },
    { 56, 447, 41, 13, 3, 0 },          /* Chrome Circuit */
    { 62, 449, 37, 12, 3, -5 },         /* Panel Break */
    { 56, 443, 34, 12, 3, 0 },          /* After Hours */
};

#endif
