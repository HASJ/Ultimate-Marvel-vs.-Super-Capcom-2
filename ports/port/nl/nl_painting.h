/*
 * nl_painting.h  The fighters' paintings in the hyper cut-in, the tag freeze, the team hyper and the life bars
 *                (nl_painting.c)
 */

#ifndef NL_PAINTING_H
#define NL_PAINTING_H

#include <stdint.h>

/* the consoles' builds and the MiSTer's show the game's own pictures */
#if !defined(__PSP__) && !defined(__psp__) && !defined(__3DS__) && !defined(MVC2_MISTER)
#define NL_PAINTINGS 1
#endif

/* the common textures the three models are drawn with: the hyper's and the tag's, and a team's fighter's */
#define NL_PAINTING_HYPER 0xc99
#define NL_PAINTING_TEAM 0xca6

/* set by a front end before the game starts: where the packed paintings are (PL2A.PNT, GLOW.PNT), MVC2_PAINTINGS over
   it. NULL, or not set: every picture is the game's. It holds when the game starts again (port/sys/restart.c) */
void nl_painting_folder(const char* folder);

/* once a drawn frame, nl_painting_want for each fighter in the fight, with the colour he is in (0 to 5) and its eight
   lines, then nl_painting_frame: their pictures are made by a thread, and kept while they are asked for */
void nl_painting_want(int id, int colour, const uint16_t normal[128]);
void nl_painting_frame(void);

/* the model drawn next shows this fighter: its texture `index` is drawn as his painting until nl_painting_done, or as
   the game's own while his is not made yet or he has none */
void nl_painting_draw(int index, int id, int colour, const uint16_t normal[128]);
void nl_painting_done(void);

/* the same for his face in a life bar, over the colour of his assist type (pl_personal: 0 to 2). The texture is
   NULL while it is being made, the first frames of a fight; with no painting nl_painting_index stays -1 */
void nl_painting_face(int index, int id, int colour, const uint16_t normal[128], int type);

/* nl_obj.c and fight_hud.c: the texture drawn in the place of texture nl_painting_index (-1: none is) */
struct rd_texture;
extern int nl_painting_index;
extern const struct rd_texture* nl_painting_texture;

#endif
