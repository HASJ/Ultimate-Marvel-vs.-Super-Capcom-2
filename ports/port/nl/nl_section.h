/*
 * nl_section.h  A fighter's palette sections: parts of the sprites with colours of their own (nl_section.c)
 */

#ifndef NL_SECTION_H
#define NL_SECTION_H

#include <stddef.h>
#include <stdint.h>

/* the consoles' builds draw the sprites with the game's own colours */
#if !defined(__PSP__) && !defined(__psp__) && !defined(__3DS__)
#define NL_SECTIONS 1
#endif

#define NL_SECTION_PLACES 6     /* the fighters' places, eight palette lines each from line NL_SECTION_LINE on */
#define NL_SECTION_LINE 0x10
#define NL_SECTION_BLOCK 256    /* a place's colours in rd_palette, after the game's: its file's lines, its section colours */

/* set by a front end before the game starts, and again after a restart, which clears this library's memory
   (port/sys/restart.c): where the section files are (PL2A.SEC), MVC2_SECTIONS over it. NULL, or not set: no fighter has
   sections. What was read and made before is let go, so no frame that drew it may still be on its way */
void nl_section_folder(const char* folder);

/* a section file taken for a fighter before he is drawn (assets/sections/format.md): 0 when it is not a valid one of that fighter's */
int nl_section_load(int id, const void* file, size_t n);

/* a cell with 8 bits a pixel, in the unpacked cell's order, and valid until the next call: 16 * the cell's line's
   place among the file's lines + the slot, or 16 * the file's lines + the section colour's number. NULL when it has
   none: no labels, a line that is not one of the file's, no pixel with a section colour, or not the cell labelled.
   line: 0 to 7, of the fighter's eight; part: its place in the sprite's list */
const uint8_t* nl_section_cell(int id, int sprite, int part, int cell, int line, const void* unpacked, int w, int h);

/* the fighter who owns a place's eight lines (id -1: nobody), which of his colours he is in (0 to 5) and that
   colour's lines */
void nl_section_lines(int place, int id, int colour, const uint16_t normal[128]);

/* before a sprite of a fighter's is drawn, for each of its cells: the textures `tex` on (tiles of them, the cell's
   pixels in their order) hold it, and are drawn with their sections until nl_section_done. 0 when it takes the
   unpacked cell to tell: called again with it. The textures themselves are not changed, and nothing is done in a frame
   that is not drawn */
int nl_section_draw(int id, int sprite, int part, int cell, const void* unpacked, int w, int h, int tex, int tiles);
void nl_section_done(void);
void* nl_section_room(void);    /* where the game may unpack a cell for it: any nl_section_draw asks for */

/* 1 when that fighter has a section file */
int nl_section_has(int id);

/* the section colours a fighter's colour (0 to 5) has of its own: block[n] and edited[n] set for the number n that the
   sprites' and the paintings' pixels have. The others are their parents', and stay as they are */
void nl_section_edits(int id, int colour, uint16_t block[NL_SECTION_BLOCK], uint8_t edited[NL_SECTION_BLOCK]);

/* nl_tex.c: the places' blocks worked out from the game's palette, and whether they must be though it is the same */
int nl_section_changed(void);
void nl_section_blocks(const uint16_t* pal, uint32_t (*argb)(uint16_t c), uint32_t* out);

/* nl_sprite.c: the texture drawn in the place of texture `index`, or NULL; *palette then is its first colour */
struct rd_texture;
const struct rd_texture* nl_section_texture(int index, uint16_t* palette);

#endif
