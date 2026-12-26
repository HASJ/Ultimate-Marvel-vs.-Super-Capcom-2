/*
 * nl_painting.c  The fighters' paintings in the hyper cut-in, the tag freeze and the team hyper
 *
 * The game draws a small picture of each fighter there (part 1 or 2 of PLxx_FAC.BIN, sent by pl_pic_send and
 * pl_pic_send2) on a model shaped like an arrow. In its place the model shows the fighter's painting over the same
 * glow, in the colours he is wearing: textures of the port's own, which no state, hash or replayed frame knows of. The
 * game's texture is loaded all the same, and is what shows while a painting is not made yet.
 *
 * The life bars of the port's looks (fight_hud.c) show a close-up of the face, over the flat colour that the game's own
 * small picture has there for the assist type.
 *
 * disp_host.c names the fighter of the work being drawn, and nl_obj.c or fight_hud.c takes the texture from here.
 * sprite_host.c asks for the pictures of all six fighters from the fight's start, and nl_painting_art.c's thread makes them. A picture goes
 * by what is in it (the fighter and his colours), so one of a fighter who is gone is never taken for another's.
 */

#include <string.h>

#include "naomi_host.h"
#include "nl_painting_art.h"
#include "select_art.h"
#include "select_sheet.h"

#ifdef NL_PAINTINGS

#define IDS 0x40
#define KEEP 8              /* the frames a picture is let be after it was last asked for: a renderer may still read it */

static uint32_t frame_no;
_Static_assert(RD_AHEAD >= 2 * PICTURES, "a place for each picture's two");

int nl_painting_index = -1;
const RD_TEXTURE* nl_painting_texture;

static int state_of(PICTURE* p) {
    return __atomic_load_n(&p->state, __ATOMIC_ACQUIRE);
}

/* the picture with those colours in it, whatever its state; NULL for none. The edited sections too: their file may be
   another after the game started again */
static PICTURE* find(int id, int colour, const uint16_t normal[128]) {
    uint16_t edit[NL_SECTION_BLOCK] = { 0 };
    uint8_t edited[NL_SECTION_BLOCK] = { 0 };
    int i;
    nl_section_edits(id, colour, edit, edited);
    for (i = 0; i < PICTURES; i++) {
        PICTURE* p = &nl_pictures[i];
        if (state_of(p) != NONE && p->id == id && p->colour == colour && memcmp(p->normal, normal, sizeof p->normal) == 0 &&
            memcmp(p->edit, edit, sizeof edit) == 0 && memcmp(p->edited, edited, sizeof edited) == 0) {
            return p;
        }
    }
    return NULL;
}

void nl_painting_want(int id, int colour, const uint16_t normal[128]) {
    PICTURE *p, *old = NULL;
    int i, faces;
    if (!nl_painting_on || rd_discard || id < 0 || id >= IDS) {
        return;
    }
    p = find(id, colour, normal);
    if (p != NULL) {
        p->asked = frame_no;
        return;
    }
    for (i = 0; i < PICTURES; i++) {
        p = &nl_pictures[i];
        if (state_of(p) != MAKING && (state_of(p) == NONE || frame_no - p->asked > KEEP) &&
            (old == NULL || (state_of(old) != NONE && (state_of(p) == NONE || frame_no - p->asked > frame_no - old->asked)))) {
            old = p;
        }
    }
    /* neither part may be at work, or the place is asked for again next frame */
    if (old == NULL || (faces = __atomic_load_n(&old->faces, __ATOMIC_ACQUIRE)) == MAKING || (i = state_of(old)) == MAKING ||
        !__atomic_compare_exchange_n(&old->faces, &faces, NONE, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return;
    }
    if (!__atomic_compare_exchange_n(&old->state, &i, NONE, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&old->faces, faces, __ATOMIC_RELEASE);
        return;
    }
    old->id = id, old->colour = colour;
    memcpy(old->normal, normal, sizeof old->normal);
    memset(old->edit, 0, sizeof old->edit);
    memset(old->edited, 0, sizeof old->edited);
    nl_section_edits(id, colour, old->edit, old->edited);
    old->asked = frame_no;
    __atomic_store_n(&old->faces, ASKED, __ATOMIC_RELEASE);
    __atomic_store_n(&old->state, ASKED, __ATOMIC_RELEASE);
}

void nl_painting_frame(void) {
    int i, waiting = 0;
    if (!rd_discard) {
        select_sheet_frame();
    }
    if (!nl_painting_on || rd_discard) {
        return;
    }
    /* the renderer takes those made, of the fighters asked for, ahead of their first hyper: the large ones first */
    for (i = 0; i < PICTURES; i++) {
        PICTURE* p = &nl_pictures[i];
        int state = state_of(p), on = state == MADE && p->asked == frame_no;
        waiting |= state == ASKED || __atomic_load_n(&p->faces, __ATOMIC_ACQUIRE) == ASKED;
        if (state == MADE && p->took >= 0) {
            host_log("paintings: PL%02X in colour %d made in %.0f ms", (unsigned)p->id, p->colour, (double)p->took);
            p->took = -1;
        } else if (state == BROKEN && p->took >= 0) {
            host_log("paintings: PL%02X.PNT or GLOW.PNT is not valid: that fighter has the game's picture", (unsigned)p->id);
            p->took = -1;
        }
        rd_ahead[i] = on ? &p->tex[0] : NULL;
        rd_ahead[PICTURES + i] = on ? &p->tex[1] : NULL;
    }
    frame_no++;
    if (waiting) {
        nl_painting_start();
    }
    select_art_frame();
}

void nl_painting_draw(int index, int id, int colour, const uint16_t normal[128]) {
    PICTURE* p = nl_painting_on && !rd_discard ? find(id, colour, normal) : NULL;
    if (p == NULL || state_of(p) != MADE) {
        return;
    }
    nl_painting_index = index;
    nl_painting_texture = &p->tex[index != NL_PAINTING_HYPER];
}

void nl_painting_face(int index, int id, int colour, const uint16_t normal[128], int type) {
    PICTURE* p;
    int state;
    if (!nl_painting_on || rd_discard || colour < 0 || colour > 5 || type < 0 || type > 2) {
        return;
    }
    p = find(id, colour, normal);
    if (p == NULL) {
        nl_painting_want(id, colour, normal);   /* a fight's first frame, drawn ahead of its first request */
        p = find(id, colour, normal);
    }
    state = p != NULL ? __atomic_load_n(&p->faces, __ATOMIC_ACQUIRE) : BROKEN;
    if (state != BROKEN) {
        nl_painting_index = index;
        nl_painting_texture = state == MADE ? &p->tex[NL_PAINTING_FACES + type] : NULL;
    }
}

void nl_painting_done(void) {
    nl_painting_index = -1;
}

#endif
