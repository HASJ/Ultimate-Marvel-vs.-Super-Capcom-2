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

/* The atlas, and what unpacks it with the fire's textures: hud_art_start on a thread, hud_art_load before it returns */
extern RD_TEXTURE hud_art;
void hud_art_start(void);
int hud_art_load(void);         /* 0: the art is broken */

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

typedef struct {
    int style, side;
    int points;         /* the usable balance, 0 to 720, 144 a cell */
    int tick;           /* the match's clock, 60 a second */
    float shown;        /* what the liquid stands at: rises to points over some ticks after a gain, never above it */
    float trail;        /* what was there before a spend: holds, then retracts to points */
    float caught;       /* how far along the bar the fire has run, 0 to 1, */
    float burn;         /* and how strong it is: 1 burning, falling to 0 once meter is spent */
    float psycho;       /* 0 orange (Phoenix Force), 1 purple (Psycho Power) */
} HudMeter;

/* The cells go under the frame, half a pixel past their windows, so the art's own edges cut them */
#define LAP .5f

void hud_meter_draw(const HudMeter* m, int over);       /* 0 glass and liquid, under the frame; 1 what crosses it */
void hud_fire_draw(const HudMeter* m, int front);       /* 0 behind the frame, 1 over it */
void hud_fire_load(const uint8_t* sheet);               /* colours the fire's textures from its book of heat */

#endif
