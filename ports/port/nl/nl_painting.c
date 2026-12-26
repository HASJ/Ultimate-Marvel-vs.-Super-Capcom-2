/*
 * nl_painting.c  The fighters' paintings and shouting drawings in the game's pictures of them
 *
 * The game draws a small picture of each fighter in the hyper cut-in, the tag freeze, the team hyper, the versus screen
 * and the life bars (PLxx_FAC.BIN). In its place the model shows his shouting drawing over the same glow, and in the life
 * bars his painting's face over the colour of his assist type, in the colours he is wearing: textures of the port's own,
 * which no state, hash or replayed frame knows of. The game's texture is loaded all the same, and is what shows when a
 * fighter has no file.
 *
 * disp_host.c names the fighter of the model being drawn, and nl_obj.c or fight_hud.c takes the texture from here.
 * sprite_host.c asks for the pictures of all six fighters from their pick on, and nl_painting_art.c's thread makes them.
 * A picture goes by what is in it (the fighter and his colours), so one of a fighter who is gone is never taken for
 * another's.
 */

#include <string.h>

#include "naomi_host.h"
#include "nl_painting_art.h"
#include "select_art.h"
#include "select_sheet.h"

#ifdef NL_PAINTINGS

#define IDS 0x40
#define KEEP 8              /* the frames a picture is let be after it was last asked for: a renderer may still read it */
#define SETTLE 30           /* the frames of a versus screen (its white fade and slide) or a Classic life bar in which a
                               late picture may still take its place; a cut-in's never does */

static uint32_t frame_no;
_Static_assert(RD_AHEAD >= SELECT_PLACES + TEXTURES * PICTURES, "a place for each texture, after the select screens'");

int nl_painting_index = -1, nl_painting_full;
const RD_TEXTURE* nl_painting_texture;

/* the pictures on the screen: one that began as the game's own stays so for as long as it is up, and never changes */
static struct {
    int index, id, colour, own;
    uint32_t first, last;
} places[24];

static int state_of(PICTURE* p, int part) {
    return __atomic_load_n(&p->state[part], __ATOMIC_ACQUIRE);
}

/* the picture with those colours in it, whatever its parts' states; NULL for none. The edited sections too: their file may be
   another after the game started again */
static PICTURE* find(int id, int colour, const uint16_t normal[128]) {
    uint16_t edit[NL_SECTION_BLOCK] = { 0 };
    uint8_t edited[NL_SECTION_BLOCK] = { 0 };
    int i;
    nl_section_edits(id, colour, edit, edited);
    for (i = 0; i < PICTURES; i++) {
        PICTURE* p = &nl_pictures[i];
        if (p->held && p->id == id && p->colour == colour && memcmp(p->normal, normal, sizeof p->normal) == 0 &&
            memcmp(p->edit, edit, sizeof edit) == 0 && memcmp(p->edited, edited, sizeof edited) == 0) {
            return p;
        }
    }
    return NULL;
}

void nl_painting_want(int id, int colour, const uint16_t normal[128]) {
    PICTURE* p;
    int i, k;
    if (!nl_painting_on || (rd_discard && !rd_lead_in) || id < 0 || id >= IDS || colour < 0 || colour >= 6) {
        return;
    }
    p = find(id, colour, normal);
    if (p == NULL) {
        /* a free one, or the one asked for longest ago */
        for (i = 0; i < PICTURES; i++) {
            PICTURE* q = &nl_pictures[i];
            if ((!q->held || frame_no - q->asked > KEEP) &&
                (p == NULL || (p->held && (!q->held || frame_no - q->asked > frame_no - p->asked)))) {
                p = q;
            }
        }
        if (p == NULL) {
            return;     /* asked again next frame */
        }
        for (k = 0; k < PARTS; k++) {
            i = state_of(p, k);
            if (i == MAKING || !__atomic_compare_exchange_n(&p->state[k], &i, NONE, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
                return;     /* the same: the parts it lost meanwhile are asked for below if its own fighter is again */
            }
        }
        p->id = id, p->colour = colour;
        memcpy(p->normal, normal, sizeof p->normal);
        memset(p->edit, 0, sizeof p->edit);
        memset(p->edited, 0, sizeof p->edited);
        nl_section_edits(id, colour, p->edit, p->edited);
        p->held = 1;
    }
    p->asked = frame_no;
    for (k = 0; k < PARTS; k++) {
        if (state_of(p, k) == NONE) {
            p->took[k] = -1;
            __atomic_store_n(&p->state[k], ASKED, __ATOMIC_RELEASE);
        }
    }
}

static const char* const part_name[PARTS] = { "small picture", "faces", "large picture" };
static const uint8_t part_of[TEXTURES] = { PART_SMALL, PART_FACES, PART_FACES, PART_FACES, PART_LARGE, PART_LARGE };

int nl_painting_asks(int bars) {
    if (!nl_painting_on || (rd_discard && !rd_lead_in)) {
        return 0;
    }
    __atomic_store_n(&nl_painting_bars, bars || rd_lead_in, __ATOMIC_RELEASE);
    return 1;
}

void nl_painting_frame(void) {
    int i, k, waiting = 0;
    if (!rd_discard) {
        select_sheet_frame();
    }
    if (!nl_painting_on || (rd_discard && !rd_lead_in)) {
        return;
    }
    for (i = 0; i < PICTURES; i++) {
        PICTURE* p = &nl_pictures[i];
        for (k = 0; k < PARTS && p->held; k++) {
            int state = state_of(p, k);
            waiting |= state == ASKED;
            if (state == MADE && p->took[k] >= 0) {
                host_log("paintings: PL%02X in colour %d: %s made in %.0f ms, frame %u", (unsigned)p->id, p->colour,
                         part_name[k], (double)p->took[k], (unsigned)host_frame());
                if (k == PART_SMALL && p->drawing_bad) {
                    host_log("paintings: PL%02XS.PNT is not valid: that fighter has his painting in the drawing's places",
                             (unsigned)p->id);
                }
                p->took[k] = -1;
            } else if (state == BROKEN && p->took[k] >= 0) {
                host_log("paintings: a file of PL%02X or GLOW.PNT is not valid: that fighter has the game's %s", (unsigned)p->id,
                         part_name[k]);
                p->took[k] = -1;
            }
        }
        /* the renderer takes those made, of the fighters asked for, ahead of the first model that shows them: all the small
           ones first, which the versus screen needs */
        for (k = 0; k < TEXTURES; k++) {
            rd_ahead[SELECT_PLACES + k * PICTURES + i] =
                p->held && p->asked == frame_no && state_of(p, part_of[k]) == MADE ? &p->tex[k] : NULL;
        }
    }
    frame_no++;
    if (waiting) {
        nl_painting_start();
    }
    select_art_frame();
}

/* 1 when a picture may be drawn in that place now, ready or not: see places[] */
static int place(int index, int id, int colour, int ready, uint32_t settle) {
    int i, k = -1, old = 0;
    for (i = 0; i < (int)(sizeof places / sizeof places[0]) && k < 0; i++) {
        if (places[i].index == index && places[i].id == id && places[i].colour == colour) {
            k = i;
        } else if (frame_no - places[i].last > frame_no - places[old].last) {
            old = i;
        }
    }
    if (k < 0 || frame_no - places[k].last > KEEP) {
        k = k < 0 ? old : k;
        places[k].index = index, places[k].id = id, places[k].colour = colour;
        places[k].own = 0;
        places[k].first = frame_no;
        host_log("paintings: PL%02X in colour %d: texture %X is up in frame %u, its picture %s", (unsigned)id, colour,
                 (unsigned)index, (unsigned)host_frame(), ready ? "made" : "not made yet");
    }
    places[k].last = frame_no;
    if (!ready && !places[k].own && frame_no - places[k].first >= settle) {
        places[k].own = 1;
        host_log("paintings: PL%02X in colour %d was not ready for texture %X in frame %u: the game's picture stays",
                 (unsigned)id, colour, (unsigned)index, (unsigned)host_frame());
    }
    return ready && !places[k].own;
}

static void draw(int index, int id, int colour, const uint16_t normal[128], int k, uint32_t settle) {
    PICTURE* p = nl_painting_on && !rd_discard ? find(id, colour, normal) : NULL;
    int state = p != NULL ? state_of(p, part_of[k]) : NONE;
    if (!nl_painting_on || rd_discard || state == BROKEN || !place(index, id, colour, state == MADE, settle)) {
        return;
    }
    nl_painting_index = index;
    nl_painting_full = k == TURNED;
    nl_painting_texture = &p->tex[k];
}

void nl_painting_draw(int index, int id, int colour, const uint16_t normal[128]) {
    int versus = index >= NL_PAINTING_VERSUS && index < NL_PAINTING_VERSUS + 6;
    draw(index, id, colour, normal, index == NL_PAINTING_HYPER ? LARGE : SMALL, versus ? SETTLE : 0);
}

void nl_painting_face(int index, int id, int colour, const uint16_t normal[128], int type, int window) {
    PICTURE* p;
    int state;
    if (type < 0 || type > 2) {
        return;
    }
    if (!window) {
        draw(index, id, colour, normal, FACE_ALPHA + type, SETTLE);
        return;
    }
    if (!nl_painting_on || rd_discard || colour < 0 || colour > 5) {
        return;
    }
    p = find(id, colour, normal);
    if (p == NULL) {
        nl_painting_want(id, colour, normal);   /* a fight's first frame, drawn ahead of its first request */
        p = find(id, colour, normal);
    }
    state = p != NULL ? state_of(p, PART_FACES) : BROKEN;
    if (state != BROKEN) {
        place(index, id, colour, state == MADE, UINT32_MAX);    /* for the log: a late one always takes its place */
        nl_painting_index = index;
        nl_painting_texture = state == MADE ? &p->tex[FACE_ALPHA + type] : NULL;
    }
}

void nl_painting_turned(int id, int colour, const uint16_t normal[128]) {
    draw(NL_PAINTING_HYPER, id, colour, normal, TURNED, 0);
}

void nl_painting_plain(int id, int colour, const uint16_t normal[128]) {
    draw(NL_PAINTING_HYPER, id, colour, normal, LARGE, 0);
    nl_painting_full = nl_painting_index >= 0;
}

int nl_painting_shown(void) {
    return nl_painting_index >= 0;
}

void nl_painting_done(void) {
    nl_painting_index = -1;
    nl_painting_full = 0;
}

#endif
