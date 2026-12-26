/* The sprites put while nl_sprite_dyed is set are drawn in these colours (nl_sprite.c): dye_base times the texel, its alpha
   too, plus dye_offset. The select screens' way to a darkened or fading sprite and to its silhouette (select_draw.c), and no
   part of the library's state: it is cleared again before the frame ends */
#ifndef NL_SPRITE_DYE_H
#define NL_SPRITE_DYE_H

#include <stdint.h>

extern int nl_sprite_dyed;
extern uint32_t nl_sprite_dye_base, nl_sprite_dye_offset;

#endif
