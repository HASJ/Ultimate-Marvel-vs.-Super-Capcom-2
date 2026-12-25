/*
 * select_art.c  The pool of the select screens' pictures (select_art.h)
 *
 * The build's packer (tools/c/cmd/paint_pack.c) makes two kinds of file. SELECT.PNS has a table of the fighters and two
 * sheets, all the small paintings and all the faces, read as the game starts when a new screen is chosen (11 MB): there
 * is something to show of every fighter, however fast the cursor. PLxx.PNO is a painting in its own colours; in a palette it is made from
 * the fight's PLxx.PNT. A thread unpacks and colours one, scales it into a texture of 1024 by 1024 and gives it smaller
 * levels (nl_picture.h). The renderer then takes it a part a frame (rd_ahead, rd.h), and only one it has whole is drawn.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../env/host_env.h"
#include "naomi_host.h"
#include "nl_painting_art.h"
#include "nl_picture.h"
#include "rd_sys.h"
#include "select_art.h"

#define FIGHTERS 59
/* A painting 590 rows tall in 720 is 885 in 1080, and 393 on the soft renderer's screen */
#define SIDE 1024
#define ROOM 1008               /* what the painting takes of it: a clear texel round it in the smallest level */
#define LEVELS 3
#define SHEET_LEVELS 2
#define POOL 12                 /* eight on the screen, two more while two wipes run, and two just asked for */
#define KEEP 8                  /* the frames a picture is let be after it was last asked for: a renderer may still read it */
#define IDLE 60                 /* the frames without a request after which the paintings are let go */

typedef struct {
    int state;                  /* nl_painting_art.h's */
    int fighter, colour;
    uint16_t normal[128];
    uint16_t edit[NL_SECTION_BLOCK];
    uint8_t edited[NL_SECTION_BLOCK];
    uint32_t born, asked;       /* the frame of the first request, and of the last */
    uint32_t given;             /* the serial that the renderer has whole */
    float took;                 /* as in PICTURE: the ms it was made in, for the log; -1 none */
    RD_TEXTURE tex;
    uint16_t* texels;
} SLOT;

typedef struct {
    int there;
    ART_FIGURE figure;
    ART_PIECE small, face[2];
} ROW;

static SLOT pool[POOL];
static ROW rows[FIGHTERS];
static struct {
    int state;
    float took;
    RD_TEXTURE tex[2];          /* the small paintings, the faces */
    uint16_t* texels[2];
} sheets;
static int running;             /* the thread */
static uint32_t frame_no = KEEP + 1, last_ask, serial;
static int in_use;
static struct { int made; float ms, most; } sum;     /* for the log, since the scene opened */

#define PLACES (2 + POOL)
_Static_assert(RD_AHEAD >= 2 * PICTURES + PLACES, "a place for each picture, after the fight's");

static int state_of(int* state) {
    return __atomic_load_n(state, __ATOMIC_ACQUIRE);
}

static uint32_t rd32(const uint8_t* p) {
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static float rd_float(const uint8_t* p) {
    uint32_t v = rd32(p);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

/* ---- the thread's ---- */

/* the texels that a texture of w by h with its smaller levels has */
static size_t texels_of(int w, int h, int levels) {
    size_t n = 0;
    for (int k = 0; k <= levels; k++) {
        n += (size_t)(w >> k) * (h >> k);
    }
    return n;
}

static void texture_set(RD_TEXTURE* t, uint16_t* texels, int w, int h, int levels) {
    memset(t, 0, sizeof *t);
    t->width = w, t->height = h, t->levels = levels;
    t->format = RD_ARGB4444;
    t->texels = texels;
    t->serial = __atomic_add_fetch(&serial, 1, __ATOMIC_RELAXED);
    for (int k = 1; k <= levels; k++) {
        texels += (size_t)(w >> (k - 1)) * (h >> (k - 1));
        t->mip[k] = texels;
    }
}

static ART_PIECE piece(const RD_TEXTURE* t, const uint8_t* at, const uint8_t* size) {
    float x = (float)rd32(at) / t->width, y = (float)rd32(at + 4) / t->height;
    return (ART_PIECE){ t, x, y, x + (float)rd32(size) / t->width, y + (float)rd32(size + 4) / t->height };
}

/* SELECT.PNS: its rows are select_row's in paint_pack.c */
static int sheets_make(void) {
    enum { ROW_BYTES = 17 * 4, W = 2048, H = 1024 };
    size_t n = 0, at, texels = texels_of(W, H, SHEET_LEVELS);
    uint8_t* b = nl_painting_file("SELECT.PNS", &n);
    uint32_t count = n > 8 && memcmp(b, "PNS1", 4) == 0 ? rd32(b + 4) : 0;
    int ok = count > 0 && count <= 256 && n > 8 + count * ROW_BYTES;
    at = 8 + count * ROW_BYTES;
    for (int i = 0; i < 2 && ok; i++) {
        /* little-endian texels, as every machine this is built for reads them */
        sheets.texels[i] = (uint16_t*)(void*)nl_painting_unpack(b, n, &at, 2 * texels);
        ok = sheets.texels[i] != NULL;
        texture_set(&sheets.tex[i], sheets.texels[i], W, H, SHEET_LEVELS);
    }
    for (uint32_t i = 0; i < count && ok; i++) {
        const uint8_t* r = b + 8 + i * ROW_BYTES;
        uint32_t id = rd32(r);
        if (id < FIGHTERS) {
            ROW* row = &rows[id];
            row->figure = (ART_FIGURE){ (int)rd32(r + 4), (int)rd32(r + 8), (int)rd32(r + 12), rd_float(r + 16),
                                        rd_float(r + 20), rd_float(r + 24) };
            row->small = piece(&sheets.tex[0], r + 28, r + 36);
            row->face[0] = piece(&sheets.tex[1], r + 44, r + 60);
            row->face[1] = piece(&sheets.tex[1], r + 52, r + 60);
            row->there = row->figure.w > 0 && row->figure.h > 0;
        }
    }
    free(b);
    return ok;
}

static int byte(int v) {
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* a painting in its own colours; its layout is at the top of paint_pack.c */
static int original(PAINTING* p, int id) {
    char name[16];
    size_t n = 0, at = 24, count = 0;
    uint8_t *b, *v = NULL;
    snprintf(name, sizeof name, "PL%02X.PNO", (unsigned)id);
    b = nl_painting_file(name, &n);
    if (n > at && memcmp(b, "PNO1", 4) == 0 && (int)rd32(b + 4) == id) {
        p->w = (int)rd32(b + 8), p->h = (int)rd32(b + 12);
        if (p->w > 0 && p->h > 0 && p->w <= 4096 && p->h <= 4096) {
            count = (size_t)p->w * p->h;
            v = nl_painting_unpack(b, n, &at, 4 * count);
            p->px = malloc(count * sizeof *p->px);
        }
    }
    if (v != NULL && p->px != NULL) {
        const uint8_t *co = v + count, *cg = co + count, *alpha = cg + count;
        int light = (int)rd32(b + 16), colour = (int)rd32(b + 20);
        for (int k = 0; k < 4; k++) {
            uint8_t* o = v + k * count;
            for (int y = 0; y < p->h; y++) {
                for (int x = 0; x < p->w; x++, o++) {
                    *o = (uint8_t)(*o + picture_guess(o, p->w, x, y));
                }
            }
        }
        for (size_t i = 0; i < count; i++) {
            uint32_t a = alpha[i];
            p->px[i] = 0;
            if (a != 0) {
                int o = (co[i] - 128) * colour, q = (cg[i] - 128) * colour, t = byte(v[i] * light) - q / 2, blue = t - o / 2;
                p->px[i] = a << 24 | ((uint32_t)byte(blue) * a + 127) / 255 << 16 |
                           ((uint32_t)byte(q + t) * a + 127) / 255 << 8 | ((uint32_t)byte(blue + o) * a + 127) / 255;
            }
        }
    }
    free(v);
    free(b);
    return p->px != NULL;
}

static int make(SLOT* s) {
    PAINTING p = { 0 };
    uint16_t* level[LEVELS + 1];
    int w, h, ok;
    if (s->colour == ART_ORIGINAL) {
        ok = original(&p, s->fighter);
    } else {
        char name[16];
        size_t n = 0;
        uint8_t* b;
        snprintf(name, sizeof name, "PL%02X.PNT", (unsigned)s->fighter);
        b = nl_painting_file(name, &n);
        ok = nl_painting_coloured(&p, b, n, s->fighter, s->normal, s->edit, s->edited);
        free(b);
    }
    if (s->texels == NULL) {
        s->texels = malloc(texels_of(SIDE, SIDE, LEVELS) * sizeof *s->texels);
    }
    if (ok && s->texels != NULL) {
        h = p.w > p.h ? (int)((float)ROOM * p.h / p.w + .5f) : ROOM;
        w = p.w > p.h ? ROOM : (int)((float)ROOM * p.w / p.h + .5f);
        texture_set(&s->tex, s->texels, SIDE, SIDE, LEVELS);
        level[0] = s->texels;
        for (int k = 1; k <= LEVELS; k++) {
            level[k] = level[k - 1] + (size_t)(SIDE >> (k - 1)) * (SIDE >> (k - 1));
        }
        ok = w > 0 && h > 0 && picture_cutout(p.px, p.w, p.h, w, h, (SIDE - w) / 2, (SIDE - h) / 2, SIDE, SIDE, level, SIDE, LEVELS);
    } else {
        ok = 0;
    }
    free(p.px);
    return ok;
}

static float since(uint64_t from) {
    return (float)((double)(SDL_GetPerformanceCounter() - from) * 1000. / (double)SDL_GetPerformanceFrequency());
}

static int thread_main(void* unused) {
    (void)unused;
    for (;;) {
        uint64_t from = SDL_GetPerformanceCounter();
        int state = ASKED;
        SLOT* s = NULL;
        if (__atomic_compare_exchange_n(&sheets.state, &state, MAKING, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            state = sheets_make() ? MADE : BROKEN;
            sheets.took = since(from);
            __atomic_store_n(&sheets.state, state, __ATOMIC_RELEASE);
            continue;
        }
        for (int i = 0; i < POOL; i++) {
            if (state_of(&pool[i].state) == ASKED && (s == NULL || (int32_t)(pool[i].born - s->born) > 0)) {
                s = &pool[i];
            }
        }
        if (s == NULL) {
            break;
        }
        state = ASKED;
        if (__atomic_compare_exchange_n(&s->state, &state, MAKING, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            state = make(s) ? MADE : BROKEN;
            s->took = since(from);
            __atomic_store_n(&s->state, state, __ATOMIC_RELEASE);
        }
    }
    __atomic_store_n(&running, 0, __ATOMIC_RELEASE);     /* one asked for just now: the next frame starts another */
    return 0;
}

static void start(void) {
    if (!__atomic_exchange_n(&running, 1, __ATOMIC_ACQ_REL)) {
        SDL_Thread* t = SDL_CreateThread(thread_main, "select art", NULL);
        if (t != NULL) {
            SDL_DetachThread(t);
        } else {
            __atomic_store_n(&running, 0, __ATOMIC_RELEASE);
        }
    }
    /* as nl_painting_start: a scripted run's shots must be the same each time. Not in the test of a fast cursor, which
       has to see what a player would */
    while (host_scripted_run() && host_env_int("MVC2_SELECT_ART", 0) != 3 && __atomic_load_n(&running, __ATOMIC_ACQUIRE)) {
        SDL_Delay(1);
    }
}

/* ---- the drawing's ---- */

void select_art_open(void) {
    if (!nl_painting_on || rd_discard) {
        return;
    }
    last_ask = frame_no;
    in_use = 1;
    if (state_of(&sheets.state) == NONE) {
        __atomic_store_n(&sheets.state, ASKED, __ATOMIC_RELEASE);
    }
}

/* the slot of that picture, and with `want` one is taken for it; NULL for none */
static SLOT* slot(int fighter, int colour, const uint16_t* normal, int want) {
    uint16_t edit[NL_SECTION_BLOCK] = { 0 };
    uint8_t edited[NL_SECTION_BLOCK] = { 0 };
    SLOT* old = NULL;
    int state;
    if (colour != ART_ORIGINAL) {
        nl_section_edits(fighter, colour, edit, edited);
    }
    for (int i = 0; i < POOL; i++) {
        SLOT* s = &pool[i];
        if (state_of(&s->state) != NONE && s->fighter == fighter && s->colour == colour &&
            (colour == ART_ORIGINAL || (memcmp(s->normal, normal, sizeof s->normal) == 0 &&
                                        memcmp(s->edit, edit, sizeof edit) == 0 && memcmp(s->edited, edited, sizeof edited) == 0))) {
            s->asked = frame_no;
            return s;
        }
    }
    /* the one asked for the longest ago; one the thread has not begun may go as soon as it is not asked for */
    for (int i = 0; i < POOL && want; i++) {
        SLOT* s = &pool[i];
        uint32_t age = frame_no - s->asked;
        state = state_of(&s->state);
        if (state != MAKING && (state == NONE || age > (state == ASKED ? 1 : KEEP)) &&
            (old == NULL || (state_of(&old->state) != NONE && (state == NONE || age > frame_no - old->asked)))) {
            old = s;
        }
    }
    if (old == NULL || (state = state_of(&old->state)) == MAKING ||
        !__atomic_compare_exchange_n(&old->state, &state, NONE, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        return NULL;    /* asked again next frame */
    }
    old->fighter = fighter, old->colour = colour;
    if (colour != ART_ORIGINAL) {
        memcpy(old->normal, normal, sizeof old->normal);
    }
    memcpy(old->edit, edit, sizeof edit);
    memcpy(old->edited, edited, sizeof edited);
    old->born = old->asked = frame_no;
    old->given = 0;
    old->took = -1;
    __atomic_store_n(&old->state, ASKED, __ATOMIC_RELEASE);
    return old;
}

static int shown(const SLOT* s, ART_PIECE* out) {
    const ART_FIGURE* f;
    float w, h;
    if (s == NULL || state_of((int*)&s->state) != MADE || s->given != s->tex.serial) {
        return 0;
    }
    f = &rows[s->fighter].figure;
    h = f->w > f->h ? (float)(int)((float)ROOM * f->h / f->w + .5f) : ROOM;
    w = f->w > f->h ? ROOM : (float)(int)((float)ROOM * f->w / f->h + .5f);
    out->tex = &s->tex;
    out->u0 = (float)((SIDE - (int)w) / 2) / SIDE, out->v0 = (float)((SIDE - (int)h) / 2) / SIDE;
    out->u1 = out->u0 + w / SIDE, out->v1 = out->v0 + h / SIDE;
    return 1;
}

int select_art_painting(int fighter, int colour, const uint16_t normal[128], ART_PIECE* out) {
    if (select_art_figure(fighter) == NULL) {
        return ART_NONE;
    }
    if (colour == ART_ORIGINAL || normal != NULL) {
        if (shown(slot(fighter, colour, normal, 1), out)) {
            return ART_WHOLE;
        }
    }
    if (colour != ART_ORIGINAL && shown(slot(fighter, ART_ORIGINAL, NULL, 0), out)) {
        return ART_OTHER;
    }
    *out = rows[fighter].small;
    return ART_SMALL;
}

int select_art_face(int fighter, int grey, ART_PIECE* out) {
    if (select_art_figure(fighter) == NULL) {
        return 0;
    }
    *out = rows[fighter].face[grey != 0];
    return 1;
}

const ART_FIGURE* select_art_figure(int fighter) {
    select_art_open();
    if (state_of(&sheets.state) != MADE || fighter < 0 || fighter >= FIGHTERS || !rows[fighter].there) {
        return NULL;
    }
    return &rows[fighter].figure;
}

/* a new screen is chosen: its sheets are read long before the scene opens, and kept after it */
static int chosen(void) {
    const char* screen = config_get("select_screen");
    return screen != NULL && screen[0] != 0 && strcmp(screen, "classic") != 0;
}

/* the paintings are let go, once no renderer reads them and the thread is at rest */
static void let_go(void) {
    for (int i = 0; i < POOL; i++) {
        free(pool[i].texels);
    }
    memset(pool, 0, sizeof pool);
    if (!chosen()) {
        free(sheets.texels[0]);
        free(sheets.texels[1]);
        memset(rows, 0, sizeof rows);
        memset(&sheets, 0, sizeof sheets);
    }
    in_use = 0;
    if (sum.made > 0) {
        host_log("select art: closed: %d paintings, each made in %.0f ms, at most %.0f", sum.made, (double)(sum.ms / sum.made),
                 (double)sum.most);
    }
    memset(&sum, 0, sizeof sum);
}

void select_art_frame(void) {
    static uint32_t whose[PLACES];      /* a slot's place in the pool + 1 */
    const RD_TEXTURE** place = &rd_ahead[2 * PICTURES];
    int n = 0, waiting = 0;
    if (rd_discard) {
        return;
    }
    if (!in_use) {
        if (state_of(&sheets.state) == NONE && frame_no % 64 == 0 && chosen()) {
            __atomic_store_n(&sheets.state, ASKED, __ATOMIC_RELEASE);
        }
        if (state_of(&sheets.state) == ASKED) {
            start();
        }
        frame_no++;
        return;
    }
    /* what the renderer has whole since the last frame */
    for (int i = 0; i < PLACES; i++) {
        if (whose[i] != 0 && place[i] != NULL && rd_ahead_whole[2 * PICTURES + i] == place[i]->serial) {
            pool[whose[i] - 1].given = place[i]->serial;
        }
        place[i] = NULL, whose[i] = 0;
    }
    rd_ahead_bytes = 2 * RD_AHEAD_BYTES;
    if (frame_no - last_ask > IDLE) {
        rd_ahead_bytes = RD_AHEAD_BYTES;
        if (!__atomic_load_n(&running, __ATOMIC_ACQUIRE)) {
            let_go();
        }
        frame_no++;
        return;
    }
    waiting = state_of(&sheets.state) == ASKED;
    if (sheets.took > 0 && state_of(&sheets.state) >= MADE) {
        if (state_of(&sheets.state) == MADE) {
            host_log("select art: SELECT.PNS read in %.0f ms", (double)sheets.took);
        } else {
            host_log("select art: SELECT.PNS is missing or not valid: the select screen has no paintings");
        }
        sheets.took = 0;
    }
    if (state_of(&sheets.state) == MADE) {
        place[n++] = &sheets.tex[0];
        place[n++] = &sheets.tex[1];
    }
    /* then the paintings asked for, the newest first */
    for (int i = 0; i < POOL; i++) {
        SLOT* s = &pool[i];
        int state = state_of(&s->state), at;
        waiting |= state == ASKED;
        if (state >= MADE && s->took >= 0) {
            if (state == MADE) {
                sum.made++, sum.ms += s->took, sum.most = s->took > sum.most ? s->took : sum.most;
            } else {
                host_log("select art: PL%02X.PN%c is missing or not valid", (unsigned)s->fighter, s->colour == ART_ORIGINAL ? 'O' : 'T');
            }
            s->took = -1;
        }
        if (state != MADE || s->asked != frame_no) {
            continue;
        }
        for (at = n++; at > 0 && whose[at - 1] != 0 && (int32_t)(pool[whose[at - 1] - 1].born - s->born) < 0; at--) {
            place[at] = place[at - 1], whose[at] = whose[at - 1];
        }
        place[at] = &s->tex, whose[at] = (uint32_t)i + 1;
    }
    frame_no++;
    if (waiting) {
        start();
    }
}
