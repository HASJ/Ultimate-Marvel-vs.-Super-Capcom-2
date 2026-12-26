/* The engine of the new select screens (select_draw.c), for the files that each draw one: select_ribbon.c and those of the
   Globe, the Spread and the Reels. A screen draws a whole frame from SELECT_VIEW (include/sel_look.h) in its draw(); the
   engine knows what happened when, moves things, and draws the parts that all four have.

   Places are in units of the baked pages' stage, 1280 wide and 720 or 960 (4:3) high, as in select_geom.h, and go through
   the transforms, the clips and the alpha that are pushed. What is drawn later lies over what is drawn before it at the
   same depth. Times are counted in the frames drawn, 60 a second, so a run gives the same pictures each time, and a frame
   that the game goes through again after a rollback moves nothing. Everything here is linked with the parts of the port
   that keep their memory when the game starts again (mvc2_sys): a static of these files is no part of the game's state. */
#ifndef SELECT_ENGINE_H
#define SELECT_ENGINE_H

#include <stddef.h>
#include "../../../include/types.h"
#include "../../../include/sel_look.h"
#include "../../../tools/select_bake/out/select_geom.h"
#include "select_art.h"
#include "select_sheet.h"

#define SEL_WHITE 0xffffffffu

/* ---- a screen */
typedef struct {
    const SEL_NAME_TEXT* name;
    const SEL_ASSIST_TEXT* assist;
    const SEL_CLOCK_FACE* clock;
    float plate_w, assist_w;
    unsigned player[2], ink;
} SEL_PARTS;

typedef struct {
    int layout;                                             /* SELECT_RIBBON... */
    void (*parts)(int theme, int aspect, SEL_PARTS* out);   /* SEL_CHROME..., SEL_WIDE or SEL_TALL */
    void (*draw)(const SELECT_VIEW* view);
} SEL_SCREEN;

extern const SEL_SCREEN select_ribbon;
extern const SEL_SCREEN select_globe;
extern const SEL_SCREEN select_spread;
extern const SEL_SCREEN select_reels;

/* ---- what the engine knows of the scene, as of this frame */
typedef struct {
    int cursor;         /* when the fighter under its cursor changed, */
    int pick, undo;     /* he was taken, and given back, */
    int assist;         /* the assist under the plate's cursor changed */
    int join[3];        /* the assist was confirmed: the member is a banner */
    int full;           /* the team was whole (the computer's: it came up) */
    int away;           /* the side's player came */
    int solid;          /* the team is whole: solid banners, no large painting, no cursor */
    int last;           /* the member whose painting leaves when the team is whole */
} SEL_SIDE;

typedef struct {
    int theme, aspect;          /* select_geom.h's */
    int now;                    /* the frames drawn: sel_ms( at ) is the time since */
    int have;                   /* the layers and the letters are there. Without them sel_layer and sel_text draw nothing, and
                                   the screen draws plain shapes instead */
    int roster;                 /* the sides choose, or have chosen: 0 in the versus until the stage is */
    float height;               /* 720 or 960 */
    SEL_PARTS parts;
    SEL_SIDE side[2];
} SEL_STATE;

extern SEL_STATE sel;

float sel_ms(int at);
/* where a place of the game's 640 x 480 screen is, in these units */
float sel_across(float x);
float sel_down(float y);

/* ---- transforms, alpha, light, depth: each push is undone by a sel_pop */
void sel_push(void);
void sel_pop(void);
void sel_move(float x, float y);
void sel_scale(float x, float y);
void sel_turn(float degrees);
void sel_alpha(float a);        /* times what is pushed */
void sel_light(float l);        /* the colours times l; over 1 pictures and layers are added a second time */

enum { SEL_UNDER,               /* behind every sprite */
       SEL_BETWEEN,             /* over the sprites that stand behind, under the others */
       SEL_OVER };              /* over all sprites */
void sel_depth(int depth);      /* until the next; a frame begins with SEL_UNDER */

/* ---- entrances (select_geom.h's sel_moves): pushes where a thing is now, at being when it was set off (a SEL_SIDE's; for
   SEL_ON_IN it is not used: the engine knows when each part comes and goes). x, y, w, h: its box, for the pivot. Answers
   the key, whose bright and reveal the caller applies; with no such move, or once it is over, the thing is at rest */
SEL_KEY sel_enter(int when, int what, int side, int member, int at, float x, float y, float w, float h);
int sel_moving(int when, int what, int member, int at);         /* it has begun, or waits to, and is not over */
float sel_ease(float t, float x1, float y1, float x2, float y2);    /* CSS's cubic-bezier */

/* ---- clips: only what lies in one of the shapes is drawn, until sel_clip_none. They are placed by the transforms of
   when they are made, and not moved by later ones, and bent when that is while sel_bend is on */
void sel_clip_none(void);
void sel_clip_poly(const float (*p)[2], int n);             /* adds a convex shape, of 12 corners at most */
void sel_clip_rows(const Float (*rows)[3], int n);          /* adds an outline of y, left, right */
void sel_clip_columns(const Float (*columns)[3], int n);    /* adds one of x, top, bottom */

/* and nothing below this row, placed as a clip is: a banner that flies in ends at its box's lower edge */
void sel_clip_foot(float y);
/* from here to sel_bend(NULL, 0) a layer or picture drawn in the square from 0, 0 to size, size is bent on to the four
   corners (upper left, upper right, lower right, lower left), which are placed by the transforms pushed when it is drawn */
void sel_bend(const float (*corner)[2], float size);

/* ---- shapes */
void sel_poly(const float (*p)[2], int n, unsigned colour);     /* convex */
void sel_box(float x, float y, float w, float h, unsigned colour);
void sel_line(const float (*p)[2], int n, float width, unsigned colour, int closed);     /* mitred; closed: a convex one */
void sel_fill(unsigned colour);                                 /* everything the clips leave */

/* ---- the baked art. sx, sy scale the layer from its origin */
void sel_layer(const char* name, float x, float y, float sx, float sy, unsigned colour);
void sel_layerf(float x, float y, const char* format, ...) __attribute__((format(printf, 3, 4)));    /* unscaled, white */
enum { SEL_LEFT_END, SEL_MIDDLE, SEL_RIGHT_END };
/* UTF-8. edge 0: none; max: pressed into that width when longer, 0 never */
void sel_text(const char* font, const char* text, float x, float y, float size, unsigned fill, unsigned edge, int align, float max);
float sel_text_width(const char* font, const char* text, float size);

/* ---- the fighters. A side's pictures look to the middle of the screen */
/* a picture into a box. ink: its outline filled with colour, not the picture */
void sel_picture(const ART_PIECE* p, float x, float y, float w, float h, int mirrored, unsigned colour, int ink);
/* the roster's face; dark below 1: in grey and that much darker */
void sel_face(int fighter, int side, const Float box[4], float dark);
/* the member's whole painting in a box, its feet on the lower edge, align of the spare width on its left: in its own
   colours until he is taken, and then the palette's wipe. Not a hole while a picture is being made */
void sel_painting(const SELECT_VIEW* view, int side, int member, float x, float y, float w, float h, float align,
                  const SEL_SHADOW* shadow, int shadows);
/* the member's painting as a banner in a box: face the place of the face's middle in it, zoom the face's width as part of
   the box's. The caller sets the clip and the alpha */
void sel_banner(const SELECT_VIEW* view, int side, int member, float x, float y, float w, float h, const Float face[2], float zoom);

/* the member's sprite stands at x, y (through the transforms and alpha now pushed), a pixel of his scale units large.
   Drawn by the game after the screen, between the depths; behind: between SEL_UNDER and SEL_BETWEEN; near: over the
   sprites of a lower one; light: 1, or darker; the shadows are his silhouette, the first over the others */
void sel_sprite(int side, int member, float x, float y, float scale, int behind, int near, float light, const SEL_SHADOW* shadow, int shadows);

/* ---- the parts that every screen has */
const char* sel_name(const SELECT_VIEW* view, int side);        /* what the name's plate says now; NULL: nobody is there */
const char* sel_fighter(int fighter);
void sel_capitals(char* out, size_t room, const char* text);
void sel_plate(const char* text, int side, float x, float y, float w);
void sel_assists(int fighter, int chosen, float x, float y, float w);
unsigned sel_assist_colour(int fighter, int assist, const char** name);     /* its kind's; name: the move's, or NULL */
void sel_clock(const SELECT_VIEW* view, float x, float y, float size);

static inline int sel_has(const unsigned* set, int fighter) {
    return set[fighter >> 5] >> (fighter & 31) & 1;
}
/* the side has a cursor on the roster now */
static inline int sel_chooses(const SELECT_SIDE* s) {
    return s->in && (s->step == SELECT_BROWSE || s->step == SELECT_ASSIST);
}
/* the side's members that are confirmed have this fighter among them */
int sel_taken(const SELECT_SIDE* s, int fighter);

#endif
