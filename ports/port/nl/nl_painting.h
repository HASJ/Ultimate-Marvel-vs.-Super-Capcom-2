/*
 * nl_painting.h  The fighters' paintings and shouting drawings in the game's pictures of them (nl_painting.c)
 */

#ifndef NL_PAINTING_H
#define NL_PAINTING_H

#include <stdint.h>

/* the consoles' builds and the MiSTer's show the game's own pictures */
#if !defined(__PSP__) && !defined(__psp__) && !defined(__3DS__) && !defined(MVC2_MISTER)
#define NL_PAINTINGS 1
#endif

/* the common textures the models are drawn with: the hyper's and the tag's; a team's fighter's; the versus screen's
   six; the life bars' six */
#define NL_PAINTING_HYPER 0xc99
#define NL_PAINTING_TEAM 0xca6
#define NL_PAINTING_VERSUS 0x812
#define NL_PAINTING_LIFE 0xc9a

/* set by a front end before the game starts: where the packed pictures are (PL2A.PNT, PL2AS.PNT, GLOW.PNT),
   MVC2_PAINTINGS over it. NULL, or not set: every picture is the game's. It holds when the game starts again
   (port/sys/restart.c) */
void nl_painting_folder(const char* folder);

/* The game's code calls these, a saved patch's too, which has the names and arguments of its own time: none of them
   changes, and what a later game has to say more goes into a new call.

   Once a drawn frame, nl_painting_want for each fighter the next screens show, with the colour he is in (0 to 5) and
   its eight lines, then nl_painting_frame: their pictures are made by a thread, and kept while they are asked for */
void nl_painting_want(int id, int colour, const uint16_t normal[128]);
void nl_painting_frame(void);
/* before those two: 0 when this frame asks for none, as it is not drawn (a replay's lead-in asks all the same, for the
   fight it opens at). bars: the versus screen is over or was not there, so the life bars' faces are made first */
int nl_painting_asks(int bars);
/* a fighter's eight lines in each colour as the disc has them (0x80 numbers a colour), for the screens before the fight
   loads them, on the game's thread; NULL when he has no file. The home game's alone (port/dc/dc_gd.c) */
const uint16_t* nl_painting_colours(int id);

/* the model drawn next shows this fighter: its texture `index` is drawn as his drawing until nl_painting_done, or as the
   game's own while his is not made yet or he has none */
void nl_painting_draw(int index, int id, int colour, const uint16_t normal[128]);
/* the same for his face in a life bar, over the colour of his assist type (pl_personal: 0 to 2). window: 1 for the bars
   the port draws itself, which show that colour alone (nl_painting_texture is NULL) while the face is being made; the
   Classic bars, 0, show the game's picture then */
void nl_painting_face(int index, int id, int colour, const uint16_t normal[128], int type, int window);
/* the same for the hyper's or the tag's in a frame that nlInvertScreen turns to its negative: drawn turned, in full
   light, so that it comes out in its own colours */
void nl_painting_turned(int id, int colour, const uint16_t normal[128]);
/* the same for a picture of the hyper's that the port alone draws: in full light, and with no fade colour, so that its
   drawing needs none set, which the state would keep */
void nl_painting_plain(int id, int colour, const uint16_t normal[128]);
void nl_painting_done(void);
int nl_painting_shown(void);        /* 1 when the last of these has a picture, 0 when the game's will show */

/* nl_obj.c and fight_hud.c: the texture drawn in the place of texture nl_painting_index (-1: none is) */
struct rd_texture;
extern int nl_painting_index, nl_painting_full;     /* full: the model's light and fade colour are left out */
extern const struct rd_texture* nl_painting_texture;

#endif
