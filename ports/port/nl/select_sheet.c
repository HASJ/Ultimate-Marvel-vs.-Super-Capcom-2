/* select_sheet.c  The select screens' layers and letters, read from a .SEL file by a thread (select_sheet.h) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../../include/sel_look.h"
#include "../env/host_env.h"
#include "fight_hud.h"
#include "naomi_host.h"
#include "nl_painting_art.h"
#include "rd_sys.h"
#include "select_art.h"
#include "select_choice.h"
#include "select_sheet.h"
#include "../ext/libchdr/deps/miniz-3.1.2/miniz.h"

#define SHEETS 2                /* the one shown, and the one that takes its place when the theme or the aspect changes */
#define KEEP 8                  /* as select_art.c's: the frames a renderer may still read the texels of one let go */
#define IDLE 60

_Static_assert(SHEETS * SHEET_PAGES == SELECT_SHEET_PLACES, "a place of rd_ahead for each page");

typedef struct {
    int state;                  /* nl_painting_art.h's */
    SHEET sheet;
    uint32_t asked;             /* the frame it was last asked for */
    int shown;                  /* a drawn frame wants it: the renderer may take it */
    int whole;                  /* and has */
    float took;                 /* ms, for the log; -1 told */
    int pages;
    RD_TEXTURE tex[SHEET_PAGES];
    SHEET_PIECE* piece;
    SHEET_GLYPH* glyph;
} SLOT;

static SLOT slots[SHEETS];
static int running;
static uint32_t frame_no = KEEP + 1, serial = 0x5e100000;
static int opened;              /* a scene was drawn: what was read ahead of the first has had its use */

static int state_of(const SLOT* s) {
    return __atomic_load_n(&s->state, __ATOMIC_ACQUIRE);
}

/* ---- the thread's ---- */

static unsigned u16(const uint8_t* p) {
    return p[0] | (unsigned)p[1] << 8;
}

static uint32_t u32(const uint8_t* p) {
    return u16(p) | (uint32_t)u16(p + 2) << 16;
}

static uint8_t* file(int layout, int theme, size_t* n) {
    const char* base = SDL_GetBasePath();
    char name[64], path[1100];
    uint8_t* b = NULL;
    snprintf(name, sizeof name, "selects/%s-%s.SEL", select_screen_modes[layout], select_theme_modes[theme]);
    for (int i = 0; i < 2 && b == NULL; i++) {
        FILE* f;
        long size;
        snprintf(path, sizeof path, "%s%s", i == 0 && base != NULL ? base : "", name);
        if ((f = fopen(path, "rb")) == NULL) continue;
        if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 0 && fseek(f, 0, SEEK_SET) == 0 && (b = malloc((size_t)size)) != NULL) {
            *n = fread(b, 1, (size_t)size, f);
        }
        fclose(f);
    }
    return b;
}

static int page(SLOT* s, const uint8_t* b, size_t n, const uint8_t* row) {
    int w = (int)u16(row + 2), h = (int)u16(row + 4);
    uint32_t at = u32(row + 8), packed = u32(row + 12), size = u32(row + 16);
    RD_TEXTURE* t = &s->tex[s->pages];
    size_t texels = (size_t)w * h;
    if (s->pages >= SHEET_PAGES || w < 2 || h < 2 || w > 2048 || h > 2048 || at > n || packed > n - at ||
        size != 2 * (texels + texels / 4) || (t->texels = malloc(size)) == NULL) return 0;
    s->pages++;
    t->width = w, t->height = h;
    t->format = row[1] ? RD_ARGB4444 : RD_RGB565;
    t->levels = 1;
    t->mip[1] = (uint16_t*)t->texels + texels;
    t->serial = __atomic_add_fetch(&serial, 1, __ATOMIC_RELAXED);
    /* little-endian texels, as every machine this is built for reads them */
    return tinfl_decompress_mem_to_mem(t->texels, size, b + at, packed, 0) == size;
}

static int make(SLOT* s) {
    size_t n = 0;
    uint8_t* b = file(s->sheet.layout, s->sheet.theme, &n);
    int ok = 0, count[5];           /* pages, layers, pieces, fonts, glyphs */
    size_t at[6] = { 16 };
    static const int size[5] = { 20, 28, 14, 16, 8 };
    const RD_TEXTURE* of[256] = { NULL };
    SHEET* o = &s->sheet;
    if (b == NULL || n < 16 || memcmp(b, "SEL1", 4) != 0) goto done;
    for (int i = 0; i < 5; i++) {
        count[i] = (int)u16(b + 4 + 2 * i);
        at[i + 1] = at[i] + (size_t)count[i] * size[i];
    }
    if (at[5] > n || count[0] > 256) goto done;
    s->piece = calloc(count[2] + 1, sizeof *s->piece);
    s->glyph = calloc(count[4] + 1, sizeof *s->glyph);
    o->layer = calloc(count[1] + 1, sizeof *o->layer);
    o->font = calloc(count[3] + 1, sizeof *o->font);
    if (s->piece == NULL || s->glyph == NULL || o->layer == NULL || o->font == NULL) goto done;
    for (int i = 0; i < count[0]; i++) {
        const uint8_t* row = b + at[0] + 20 * i;
        if (row[0] != o->aspect) continue;
        if (!page(s, b, n, row)) goto done;
        of[i] = &s->tex[s->pages - 1];
    }
    for (int i = 0; i < count[2]; i++) {
        const uint8_t* p = b + at[2] + 14 * i;
        s->piece[i] = (SHEET_PIECE){ (int16_t)u16(p + 10), (int16_t)u16(p + 12), u16(p + 2), u16(p + 4), u16(p + 6), u16(p + 8), of[p[0]] };
    }
    for (int i = 0; i < count[1]; i++) {
        const uint8_t* p = b + at[1] + 28 * i;
        SHEET_LAYER* l = &o->layer[o->layers];
        if (p[14] != o->aspect || u16(p + 16) + u16(p + 18) > (unsigned)count[2]) continue;
        memcpy(l->name, p, 14);
        l->piece = s->piece + u16(p + 16), l->pieces = (int)u16(p + 18);
        l->x = (int16_t)u16(p + 20), l->y = (int16_t)u16(p + 22), l->w = (int16_t)u16(p + 24), l->h = (int16_t)u16(p + 26);
        o->layers++;
    }
    for (int i = 0; i < count[4]; i++) {
        const uint8_t* p = b + at[4] + 8 * i;
        unsigned fill = u16(p + 4), edge = u16(p + 6);
        s->glyph[i] = (SHEET_GLYPH){ (int)u16(p), u16(p + 2) / 16.f, fill < (unsigned)count[2] ? s->piece + fill : NULL,
                                     edge < (unsigned)count[2] ? s->piece + edge : NULL };
    }
    for (int i = 0; i < count[3]; i++) {
        const uint8_t* p = b + at[3] + 16 * i;
        SHEET_FONT* f = &o->font[o->fonts];
        if (p[8] != o->aspect || u16(p + 12) + u16(p + 14) > (unsigned)count[4]) continue;
        memcpy(f->name, p, 8);
        f->coloured = p[9], f->size = u16(p + 10) / 16.f;
        f->glyph = s->glyph + u16(p + 12), f->glyphs = (int)u16(p + 14);
        o->fonts++;
    }
    ok = s->pages > 0;
done:
    free(b);
    return ok;
}

static int thread_main(void* unused) {
    (void)unused;
    for (int i = 0; i < SHEETS; i++) {
        uint64_t from = SDL_GetPerformanceCounter();
        SLOT* s = &slots[i];
        int state = ASKED;
        if (!__atomic_compare_exchange_n(&s->state, &state, MAKING, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) continue;
        state = make(s) ? MADE : BROKEN;
        s->took = (float)((double)(SDL_GetPerformanceCounter() - from) * 1000. / (double)SDL_GetPerformanceFrequency());
        __atomic_store_n(&s->state, state, __ATOMIC_RELEASE);
        i = -1;
    }
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
    return 0;
}

static void start(void) {
    if (!__atomic_exchange_n(&running, 1, __ATOMIC_ACQ_REL)) {
        SDL_Thread* t = SDL_CreateThread(thread_main, "select sheet", NULL);
        if (t != NULL) SDL_DetachThread(t);
        else __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
    }
    /* as select_art.c's: a scripted run's shots must be the same each time */
    while (host_scripted_run() && __atomic_load_n(&running, __ATOMIC_ACQUIRE)) SDL_Delay(1);
}

/* ---- the drawing's ---- */

static void let_go(SLOT* s) {
    for (int i = 0; i < SHEET_PAGES; i++) free(s->tex[i].texels);
    free(s->piece);
    free(s->glyph);
    free(s->sheet.layer);
    free(s->sheet.font);
    memset(s, 0, sizeof *s);
}

/* its slot; with none, one is taken for it when one may be */
static SLOT* find(int layout, int theme, int aspect) {
    SLOT* spare = NULL;
    for (int i = 0; i < SHEETS; i++) {
        SLOT* s = &slots[i];
        int state = state_of(s);
        if (state != NONE && s->sheet.layout == layout && s->sheet.theme == theme && s->sheet.aspect == aspect) return s;
        if (state == NONE || (state != MAKING && state != ASKED && frame_no - s->asked > KEEP)) spare = s;
    }
    if (spare == NULL || __atomic_load_n(&running, __ATOMIC_ACQUIRE)) return NULL;
    let_go(spare);
    spare->sheet.layout = layout, spare->sheet.theme = theme, spare->sheet.aspect = aspect;
    spare->asked = frame_no;
    __atomic_store_n(&spare->state, ASKED, __ATOMIC_RELEASE);
    return spare;
}

const SHEET* select_sheet(int layout, int theme, int aspect, int* broken) {
    SLOT* s = find(layout, theme, aspect);
    opened = 1;
    if (s != NULL) s->asked = frame_no, s->shown = 1;
    *broken = s != NULL && state_of(s) == BROKEN;
    if (s != NULL && s->whole) return &s->sheet;
    for (int i = 0; i < SHEETS && !*broken; i++) {
        SLOT* old = &slots[i];
        if (old != s && old->whole && old->sheet.layout == layout && frame_no - old->asked <= KEEP) {
            old->asked = frame_no;
            return &old->sheet;
        }
    }
    return NULL;
}

void select_sheet_ready(int layout, int theme, int aspect) {
    SLOT* s = find(layout, theme, aspect);
    if (s != NULL) s->asked = frame_no;
}

const SHEET_LAYER* sheet_layer(const SHEET* s, const char* name) {
    for (int i = 0; s != NULL && i < s->layers; i++) {
        if (!strcmp(s->layer[i].name, name)) return &s->layer[i];
    }
    return NULL;
}

const SHEET_FONT* sheet_font(const SHEET* s, const char* name) {
    for (int i = 0; s != NULL && i < s->fonts; i++) {
        if (!strcmp(s->font[i].name, name)) return &s->font[i];
    }
    return NULL;
}

const SHEET_GLYPH* sheet_glyph(const SHEET_FONT* f, int code) {
    for (int i = 0; f != NULL && i < f->glyphs; i++) {
        if (f->glyph[i].code == code) return &f->glyph[i];
    }
    return NULL;
}

uint32_t select_sheet_now(void) {
    return frame_no;
}

void select_sheet_frame(void) {
    const RD_TEXTURE** place = &rd_ahead[SELECT_PLACES];
    int waiting = 0;
    for (int i = 0; i < SHEETS; i++) {
        SLOT* s = &slots[i];
        int state = state_of(s), whole = 1;
        const RD_TEXTURE** p = place + i * SHEET_PAGES;
        if (state >= MADE && s->took >= 0) {
            host_log(state == MADE ? "select art: %s in %s, %s, read in %.0f ms" : "select art: %s in %s, %s: no such file, or not a valid one (%.0f ms)",
                     select_screen_labels[s->sheet.layout], select_theme_labels[s->sheet.theme], s->sheet.aspect ? "4:3" : "16:9", (double)s->took);
            s->took = -1;
        }
        for (int k = 0; k < SHEET_PAGES; k++) {
            if (k < s->pages && state == MADE) whole &= p[k] == &s->tex[k] && rd_ahead_whole[SELECT_PLACES + i * SHEET_PAGES + k] == s->tex[k].serial;
            p[k] = state == MADE && k < s->pages && s->shown && frame_no - s->asked <= KEEP ? &s->tex[k] : NULL;
        }
        s->whole = state == MADE && s->shown && (s->whole || whole);
        waiting |= state == ASKED;
        if (state >= MADE && s->shown && frame_no - s->asked > IDLE && !__atomic_load_n(&running, __ATOMIC_ACQUIRE)) let_go(s);
    }
    /* before the first select of the run its art is read while the game starts */
    if (!opened && frame_no % 64 == 0 && select_choice_wanted() != SELECT_CLASSIC) {
        select_sheet_ready(select_choice_wanted(), select_choice_theme(), !rd_wide_cull);
    }
    frame_no++;
    if (waiting) start();
}
