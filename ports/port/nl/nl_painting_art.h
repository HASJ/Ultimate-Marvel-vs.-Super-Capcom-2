/*
 * nl_painting_art.h  The pictures that nl_painting.c asks for and nl_painting_art.c makes
 */

#ifndef NL_PAINTING_ART_H
#define NL_PAINTING_ART_H

#include "nl_painting.h"
#include "nl_section.h"
#include "rd.h"

#define PICTURES 6          /* the six fighters': those of a fight before give way when they are no longer asked for */

/* a fighter's textures, in the order the renderer takes them, and the parts they are made in, the first first (the faces
   before the small one when the fight is next: thread_main): the small one is the versus screen's (and the team hyper's),
   the faces the life bars', the large one the hyper's and the tag's; turned is the large one at half its size, a negative */
enum { SMALL, FACE_ALPHA, FACE_BETA, FACE_GAMMA, LARGE, TURNED, TEXTURES };
enum { PART_SMALL, PART_FACES, PART_LARGE, PARTS };

/* a part's state: NONE and ASKED are set by the game's side, the others by the thread, which has it from MAKING on */
enum { NONE, ASKED, MAKING, MADE, BROKEN };

typedef struct {
    int held;                       /* it is somebody's: the fields down to asked are set */
    int id, colour;
    uint16_t normal[128];           /* the colour's eight lines */
    uint16_t edit[NL_SECTION_BLOCK];
    uint8_t edited[NL_SECTION_BLOCK];
    uint32_t asked;                 /* the last frame that asked for it */
    int state[PARTS];
    float took[PARTS];              /* a line for the log, which the game's side writes, as the thread may be at work while
                                       the log's own memory is cleared (host_restart): the ms it was made in, or of a file
                                       that is not valid; -1 none */
    int drawing_bad;                /* set with the small picture: the drawing's file is there and is not valid */
    RD_TEXTURE tex[TEXTURES];
    uint16_t* texels[TEXTURES];
} PICTURE;

extern PICTURE nl_pictures[PICTURES];
extern int nl_painting_on;          /* there is a folder to read */
extern int nl_painting_bars;        /* the next screen is the fight: the faces are made before the small pictures (atomic) */
void nl_painting_start(void);       /* the thread, unless it is at work */

#endif
