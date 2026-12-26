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

/* the hyper's (and the tag's), the team's, and the life bars' face over the colour of each assist type */
enum { NL_PAINTING_FACES = 2, NL_PAINTING_TEXTURES = NL_PAINTING_FACES + 3 };

typedef struct {
    int state;                      /* of the hyper's and the team's */
    int id, colour;
    uint16_t normal[128];           /* the colour's eight lines */
    uint16_t edit[NL_SECTION_BLOCK];
    uint8_t edited[NL_SECTION_BLOCK];
    uint32_t asked;                 /* the last frame that asked for it */
    float took;                     /* a line for the log, which the game's side writes, as the thread may be at work while
                                       the log's own memory is cleared (host_restart): the ms it was made in, or of a file
                                       that is not valid; -1 none */
    RD_TEXTURE tex[NL_PAINTING_TEXTURES];
    uint16_t* texels[NL_PAINTING_TEXTURES];
    int faces;                      /* the state of the life bars' three, made ahead of all large ones */
} PICTURE;

extern PICTURE nl_pictures[PICTURES];
extern int nl_painting_on;          /* there is a folder to read */
void nl_painting_start(void);       /* the thread, unless it is at work */

/* for select_art.c's thread too. A file of the paintings' folder, to be freed; NULL when it is not there */
uint8_t* nl_painting_file(const char* name, size_t* n);
/* a zlib stream after its size, of n bytes unpacked, to be freed; *at is moved past it. NULL when it is not valid */
uint8_t* nl_painting_unpack(const uint8_t* b, size_t size, size_t* at, size_t n);

typedef struct {
    int left, top, w, h;            /* the painting's box in the original's coordinates */
    uint32_t* px;                   /* coloured: red, green, blue times the alpha, and it; a byte each from bit 0 on */
} PAINTING;

/* a fighter's file (n bytes at b) in those colours, its px to be freed; 0 when it is not valid */
int nl_painting_coloured(PAINTING* p, const uint8_t* b, size_t n, int id, const uint16_t normal[128], const uint16_t* edit,
                         const uint8_t* edited);

#endif
