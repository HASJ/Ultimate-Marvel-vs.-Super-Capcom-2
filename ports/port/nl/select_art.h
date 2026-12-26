/* The pictures of the new select screens (select_art.c): the fighters' whole paintings, cut out, in their own colours or
   in one of the six palettes, and the roster's faces. Asked for from the drawing of a frame (select_draw.c); a thread
   makes them, the newest request first. Nothing of it is the game's: it is linked with the parts that keep their memory
   when the game starts again (mvc2_sys in ports/CMakeLists.txt), and no state, hash or replayed frame knows of it. */
#ifndef SELECT_ART_H
#define SELECT_ART_H

#include <stdint.h>
#include "rd.h"

/* whose places of rd_ahead (rd.h) are whose: first the layers' pages (select_sheet.c), then the pictures' (select_art.c),
   and from SELECT_PLACES on the fight's (nl_painting.c) */
enum { SELECT_SHEET_PLACES = 6, SELECT_PLACES = 20 };

enum { ART_ORIGINAL = -1 };         /* the painting's own colours, in place of a colour 0 to 5 */

/* a picture in a texture: draw it bilinear, clamped (uv_mode 3) and with hires 2. To mirror it, swap u0 and u1 */
typedef struct {
    const RD_TEXTURE* tex;
    float u0, v0, u1, v1;           /* its upper left corner and its lower right one */
} ART_PIECE;

/* a fighter's painting, in its own pixels: every picture of it is the whole of this box */
typedef struct {
    int w, h;
    int right;                      /* as painted he looks to the right; the others look to the left */
    float face_x, face_y, face_w;   /* the middle of his face, and the width that a banner shows of it */
} ART_FIGURE;

/* what an answer is */
enum {
    ART_NONE,                       /* nothing to draw: no such fighter, or no file (MVC2_PAINTINGS=0) */
    ART_SMALL,                      /* the small painting in its own colours (212 rows), until the one asked for is made */
    ART_OTHER,                      /* the whole painting in its own colours, until the colour asked for is made */
    ART_WHOLE                       /* the picture asked for */
};

/* The scene opens: the small paintings and the faces are given to the renderer, which takes 11 frames, and read first if
   the screen was chosen just now. Again in each frame it is open, as the paintings are let go a second after the last
   request */
void select_art_open(void);

/* A fighter (the game's number, 0 to 0x3a) in his own colours or in colour 0 to 5 with its eight palette lines (normal,
   SELECT_VIEW's; NULL while they are not in: a stand-in). Ask in each frame that shows it, or will soon: twelve are kept,
   the ones asked for last. */
int select_art_painting(int fighter, int colour, const uint16_t normal[128], ART_PIECE* out);

/* the roster's picture of his face, 128 by 113, in colour or in grey; 0 when there is none */
int select_art_face(int fighter, int grey, ART_PIECE* out);

/* NULL: no such fighter, or the files are not read yet */
const ART_FIGURE* select_art_figure(int fighter);

/* once a drawn frame, whatever the scene (nl_painting_frame) */
void select_art_frame(void);

#endif
