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
unsigned hud_heat(unsigned orange, unsigned purple, float t);  /* the way from the fire's colours to the aura's */
unsigned hud_shade(HudBrush b, unsigned c);                 /* c at the brush's alpha and light */
void hud_strip(const RD_TEXTURE* tex, int blend, const RD_VTX* v, int n);   /* a triangle strip, x already mirrored */

/* The atlas, and what unpacks it and makes the colours of the fire, the smoke and the aura: hud_art_start on a thread,
   hud_art_load before it returns */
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
    float trail;        /* what was there before a spend: holds, then retracts to points */
    int tick;           /* the rest is HudLiquid's (fight_hud.h) */
    float shown, level, pour, fall, spent, caught, burn, rise, psycho, beat;
} HudMeter;

/* The cells go under the frame, half a pixel past their windows, so the art's own edges cut them */
#define LAP .5f

void hud_meter_draw(const HudMeter* m, int over);       /* 0 glass and liquid, under the frame; 1 what crosses it */
void hud_fire_draw(const HudMeter* m, int front);       /* 0 behind the frame, 1 over it */
void hud_fire_load(const uint8_t* sheet);               /* colours the fire's textures from its book of heat */
/* one of the fire's sparks, x along the bar and up from the cells' top, in game pixels */
void hud_fire_spark(const HudMeter* m, float x, float up, float size, unsigned color, float alpha);

enum { HUD_SMOKE_W = 1024, HUD_SMOKE_H = 1518 };         /* bake_smoke.cjs's sheet, a byte a texel */
void hud_smoke_draw(const HudMeter* m, const HudSmoke* s);  /* between the fire behind the frame and the frame */
void hud_smoke_load(const uint8_t* sheet);              /* colours the smoke's textures */

/* Psycho Power's aura, which the fire turns into. The aura takes the flames' own shapes over in the first
   HUD_AURA_TAKES-th of the way, and past that the fire is not drawn. Panel Break's flames are ink and do not fade: the
   aura is there at once, behind them, and they sink into it (read_book, fight_hud_fire.c). */
#define HUD_AURA_TAKES 4
void hud_aura_draw(const HudMeter* m, int front);       /* with the fire: 0 behind the frame, 1 over it */
void hud_aura_load(void);                               /* makes its colours */
/* The fire's heat, 0 to 1, at each of a grid's places, step pixels apart: w from x on, in rows from low on upwards */
void hud_fire_heat(const HudMeter* m, int front, float* heat, int w, int rows, float x, float low, float step);
unsigned hud_fire_colour(float heat);                   /* the orange fire's colour for it */

#endif
