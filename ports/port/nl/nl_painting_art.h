/*
 * nl_painting_art.h  The pictures that nl_painting.c asks for and nl_painting_art.c makes
 */

#ifndef NL_PAINTING_ART_H
#define NL_PAINTING_ART_H

#include "nl_painting.h"
#include "nl_section.h"
#include "rd.h"

#define PICTURES 8          /* the six fighters', and two of those before them */

/* a picture's state: NONE and ASKED are set by the game's side, the others by the thread, which has it from MAKING on */
enum { NONE, ASKED, MAKING, MADE, BROKEN };

typedef struct {
    int state;
    int id, colour;
    uint16_t normal[128];           /* the colour's eight lines */
    uint16_t edit[NL_SECTION_BLOCK];
    uint8_t edited[NL_SECTION_BLOCK];
    uint32_t asked;                 /* the last frame that asked for it */
    float took;                     /* a line for the log, which the game's side writes, as the thread may be at work while
                                       the log's own memory is cleared (host_restart): the ms it was made in, or of a file
                                       that is not valid; -1 none */
    RD_TEXTURE tex[2];              /* the hyper's (and the tag's), the team's */
    uint16_t* texels[2];
} PICTURE;

extern PICTURE nl_pictures[PICTURES];
extern int nl_painting_on;          /* there is a folder to read */
void nl_painting_start(void);       /* the thread, unless it is at work */

#endif
