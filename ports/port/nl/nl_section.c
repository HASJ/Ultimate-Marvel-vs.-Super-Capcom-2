/*
 * nl_section.c  A fighter's palette sections: parts of the sprites (a cape's outside, the boots) with colours of their
 * own, drawn past the 16 of a palette line
 *
 * The game loads its cells with 4 bits a pixel and its textures stay so: the state, its hashes and a replayed frame
 * know nothing of this. As a sprite is drawn, sprite_host.c names the cell each of its textures holds; the fighter's
 * section file (assets/sections/format.md) says which section each pixel is of, and the sprite is drawn from a copy
 * with 8 bits a pixel, kept here by the texture's serial. A copy is made from the texture's own texels, checked against
 * the cell, so that what it shows is what the texture shows.
 *
 * Its colours are the block of the place whose lines the sprite asks for, in rd_palette after the game's: worked out
 * with the palette from the game's lines alone. A section nobody edited has its parent's colour, so the picture is the
 * same as without it. MVC2_SECTION_COLOURS edits them.
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../env/host_env.h"
#include "naomi_host.h"
#include "nl_port.h"
#include "nl_section.h"

#ifdef NL_SECTIONS

#define IDS 0x40
#define COLOURS 6               /* a fighter's */
#define CELL_MOST (1 << 16)     /* the pixels of the largest cell taken */
#define UNPACK_OVER 16          /* what lz_unpack can write past a cell's end */

/* a labelled cell made once: its n pixels as they are drawn, then the same unpacked */
typedef struct {
    int place;                  /* its line's among the file's */
    uint8_t px[];
} MADE;

typedef struct {
    int tried;
    uint8_t* bytes;             /* NULL: this fighter has none */
    size_t n;
    int sections, colours, lines, cells, exceptions;
    const uint8_t *names, *pairs, *cell, *exception;    /* the file's tables */
    int8_t line_at[8];          /* a palette line's place among the file's, -1 none */
    uint8_t line_of[8];
    uint8_t* pixel;             /* [place of the line][section][slot]: what a pixel is drawn as */
    MADE** made;                /* a cell by its row, then an exception by its own; NULL: not made yet */
    uint16_t edit[COLOURS][NL_SECTION_BLOCK];
    uint8_t edited[COLOURS][NL_SECTION_BLOCK];
} SECTIONS;

static SECTIONS files[IDS];
static char folder[1024];
static char* edits;             /* MVC2_SECTION_COLOURS' text */
static int ready;

static struct {
    int who, colour;            /* who: the fighter's id + 1, 0 for nobody with sections */
    uint16_t normal[128];
} owner[NL_SECTION_PLACES];
static int made_of[NL_SECTION_PLACES];     /* `who` of the block rd_palette has for each place */
static int changed = 1;

static uint32_t rd16(const uint8_t* p) {
    return (uint32_t)(p[0] | p[1] << 8);
}

static uint32_t rd32(const uint8_t* p) {
    return rd16(p) | rd16(p + 2) << 16;
}

/* the runs at `at` as n labels, into out if it is not NULL; 0 when they are not n of the file's sections */
static int labels_at(const SECTIONS* f, uint32_t at, int n, uint8_t* out) {
    int i = 0;
    while (i < n) {
        int run;
        if (at > f->n || f->n - at < 2 || f->bytes[at] > f->sections || (run = f->bytes[at + 1]) == 0 || run > n - i) {
            return 0;
        }
        if (out != NULL) {
            memset(out + i, f->bytes[at], (size_t)run);
        }
        i += run;
        at += 2;
    }
    return 1;
}

/* the file's tables found and checked */
static int parse(SECTIONS* f, int id) {
    const uint8_t* b = f->bytes;
    size_t at = 8, n = f->n;
    uint32_t last = 0;
    int i, k;
    if (n < 16 || memcmp(b, "SEC1", 4) != 0 || b[4] != id) {
        return 0;
    }
    f->sections = b[5], f->colours = b[6];
    f->names = b + at, at += 16u * (size_t)f->sections;
    f->pairs = b + at, at += 2u * (size_t)f->colours;
    if (n < at + 4) {
        return 0;
    }
    f->cells = (int)rd32(b + at), at += 4;
    if (f->cells < 0 || (size_t)f->cells > (n - at) / 12) {
        return 0;
    }
    f->cell = b + at, at += 12u * (size_t)f->cells;
    if (n < at + 4) {
        return 0;
    }
    f->exceptions = (int)rd32(b + at), at += 4;
    if (f->exceptions < 0 || (size_t)f->exceptions > (n - at) / 8) {
        return 0;
    }
    f->exception = b + at;
    memset(f->line_at, -1, sizeof f->line_at);
    for (k = 0; k < f->colours; k++) {
        if (f->pairs[2 * k] == 0 || f->pairs[2 * k] > f->sections || f->pairs[2 * k + 1] >= 0x80) {
            return 0;
        }
        f->line_at[f->pairs[2 * k + 1] >> 4] = 0;
    }
    for (i = f->lines = 0; i < 8; i++) {
        if (f->line_at[i] == 0) {
            f->line_of[f->lines] = (uint8_t)i;
            f->line_at[i] = (int8_t)f->lines++;
        }
    }
    if (16 * f->lines + f->colours > NL_SECTION_BLOCK) {
        return 0;
    }
    for (i = 0; i < f->cells; i++) {
        const uint8_t* c = f->cell + 12 * i;
        int pixels = c[2] * 8 * c[3] * 8;
        if ((i > 0 && rd16(c) <= last) || pixels == 0 || pixels > CELL_MOST || !labels_at(f, rd32(c + 8), pixels, NULL)) {
            return 0;
        }
        last = rd16(c);
    }
    for (i = 0; i < f->exceptions; i++) {
        const uint8_t* c = f->exception + 8 * i;
        uint32_t key = rd16(c) << 16 | rd16(c + 2);
        if ((i > 0 && key <= last) || rd32(c + 4) >= n) {
            return 0;
        }
        last = key;
    }
    return 1;
}

static int hex(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* a word of a line, its end put at *p */
static size_t word(const char** p, const char** at) {
    while (**p == ' ' || **p == '\t') {
        (*p)++;
    }
    for (*at = *p; **p != 0 && !isspace((unsigned char)**p); (*p)++) {
    }
    return (size_t)(*p - *at);
}

/* the fighter's lines of MVC2_SECTION_COLOURS: <id> <colour 0-5 or *> <section> <slot>=<ARGB4444> ..., in hex; a slot of
   two digits has its palette line first. What names no section colour of the file is logged */
static void take_edits(SECTIONS* f, int id) {
    const char *p = edits, *w;
    int row = 0;
    memset(f->edited, 0, sizeof f->edited);
    while (p != NULL && *p != 0) {
        const char* end = strchr(p, '\n');
        size_t n = word(&p, &w);
        int who = n == 2 && hex(w[0]) >= 0 && hex(w[1]) >= 0 ? hex(w[0]) * 16 + hex(w[1]) : -1;
        row++;
        if (n != 0 && w[0] != '#' && who < 0) {
            host_log("sections: line %d of MVC2_SECTION_COLOURS does not start with a fighter's id", row);
        } else if (who == id && n != 0) {
            int c0, c1, section = 0, i, bad = 0;
            n = word(&p, &w);
            c0 = n == 1 && w[0] >= '0' && w[0] < '0' + COLOURS ? w[0] - '0' : 0;
            c1 = n == 1 && w[0] == '*' ? COLOURS - 1 : c0;
            bad = n != 1 || (w[0] != '*' && w[0] != '0' + c0);
            n = word(&p, &w);
            for (i = 0; i < f->sections; i++) {
                const char* name = (const char*)f->names + 16 * i;
                if (n < 16 && strncmp(name, w, n) == 0 && name[n] == 0) {
                    section = i + 1;
                }
            }
            while (!bad && section != 0 && (n = word(&p, &w)) != 0) {
                size_t eq = n > 1 && w[1] == '=' ? 1 : 2, d;
                int parent = 0, colour = 0, k, found = 0;
                bad = n != eq + 5 || w[eq] != '=';
                for (d = 0; !bad && d < n; d++) {
                    if (d != eq) {
                        bad = hex(w[d]) < 0;
                        *(d < eq ? &parent : &colour) = (d < eq ? parent : colour) * 16 + hex(w[d]);
                    }
                }
                for (k = 0; !bad && k < f->colours; k++) {
                    if (f->pairs[2 * k] == section && f->pairs[2 * k + 1] == parent) {
                        for (i = c0; i <= c1; i++) {
                            f->edit[i][k] = (uint16_t)colour;
                            f->edited[i][k] = 1;
                        }
                        found = 1;
                    }
                }
                bad |= !found;
            }
            if (bad || section == 0) {
                host_log("sections: line %d of MVC2_SECTION_COLOURS names no section colour of %02X's", row, (unsigned)id);
            }
        }
        p = end != NULL ? end + 1 : NULL;
    }
}

static void file_let_go(SECTIONS* f) {
    int i;
    for (i = 0; f->made != NULL && i < f->cells + f->exceptions; i++) {
        free(f->made[i]);
    }
    free(f->made);
    free(f->pixel);
    free(f->bytes);
    memset(f, 0, sizeof *f);
}

int nl_section_load(int id, const void* file, size_t n) {
    SECTIONS f = { 0 };
    int j, s, k;
    if (id < 0 || id >= IDS || n == 0) {
        return 0;
    }
    f.tried = 1, f.n = n;
    f.bytes = host_try_malloc(n);
    if (f.bytes == NULL) {
        return 0;
    }
    memcpy(f.bytes, file, n);
    if (!parse(&f, id) || (f.pixel = host_try_malloc(16u * 256 * (size_t)(f.lines + 1))) == NULL ||
        (f.made = host_try_calloc((size_t)f.cells + (size_t)f.exceptions + 1, sizeof *f.made)) == NULL) {
        free(f.pixel);
        free(f.bytes);
        return 0;
    }
    for (j = 0; j < f.lines; j++) {
        for (s = 0; s < 256; s++) {
            for (k = 0; k < 16; k++) {
                f.pixel[(j * 256 + s) * 16 + k] = (uint8_t)(16 * j + k);
            }
        }
    }
    for (k = 0; k < f.colours; k++) {
        int parent = f.pairs[2 * k + 1];
        f.pixel[(f.line_at[parent >> 4] * 256 + f.pairs[2 * k]) * 16 + (parent & 15)] = (uint8_t)(16 * f.lines + k);
    }
    file_let_go(&files[id]);
    files[id] = f;
    take_edits(&files[id], id);
    changed = 1;
    return 1;
}

static uint8_t* read_file(const char* path, size_t* n) {
    FILE* f = fopen(path, "rb");
    uint8_t* b = NULL;
    long size;
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) >= 0 && fseek(f, 0, SEEK_SET) == 0 &&
        (b = host_try_malloc((size_t)size + 1)) != NULL) {
        *n = fread(b, 1, (size_t)size, f);
        b[*n] = 0;
    }
    fclose(f);
    return b;
}

static void copies_let_go(void);

void nl_section_folder(const char* path) {
    const char* e = host_env_str("MVC2_SECTIONS");
    size_t n;
    int id;
    copies_let_go();
    for (id = 0; id < IDS; id++) {
        file_let_go(&files[id]);
    }
    memset(owner, 0, sizeof owner);
    changed = 1;
    free(edits);
    edits = NULL;
    if (e != NULL && strcmp(e, "0") == 0) {
        path = NULL;
    } else if (path != NULL && e != NULL && e[0] != 0) {
        path = e;
    }
    snprintf(folder, sizeof folder, "%s", path != NULL ? path : "");
    ready = folder[0] != 0;
    e = host_env_str("MVC2_SECTION_COLOURS");
    if (ready && e != NULL && e[0] != 0) {
        edits = (char*)read_file(e, &n);
        if (edits == NULL) {
            host_log("sections: MVC2_SECTION_COLOURS cannot be read: %s", e);
        }
    }
}

/* his section file, read when he is first asked for; NULL when he has none */
static const SECTIONS* sections_of(int id) {
    SECTIONS* f;
    if (!ready || id < 0 || id >= IDS) {
        return NULL;
    }
    f = &files[id];
    if (!f->tried) {
        char path[1200];
        size_t n = 0;
        uint8_t* b;
        snprintf(path, sizeof path, "%s/PL%02X.SEC", folder, (unsigned)id);
        b = read_file(path, &n);
        f->tried = 1;
        if (b != NULL && nl_section_load(id, b, n)) {
            host_log("sections: %s: %d sections, %d colours, %d cells, %d exceptions", path, f->sections, f->colours, f->cells,
                     f->exceptions);
        } else if (b != NULL) {
            host_log("sections: %s is not valid: that fighter is drawn without it", path);
        }
        free(b);
    }
    return f->bytes != NULL ? f : NULL;
}

int nl_section_has(int id) {
    return sections_of(id) != NULL;
}

void nl_section_edits(int id, int colour, uint16_t block[NL_SECTION_BLOCK], uint8_t edited[NL_SECTION_BLOCK]) {
    const SECTIONS* f = sections_of(id);
    int k;
    for (k = 0; f != NULL && colour >= 0 && colour < COLOURS && k < f->colours; k++) {
        if (f->edited[colour][k]) {
            block[16 * f->lines + k] = f->edit[colour][k];
            edited[16 * f->lines + k] = 1;
        }
    }
}

/* the labels a sprite shows for a cell: the number of its exception's row after the cells', or of the cell's own, -1
   for none; *row gets the cell's row */
static int find_labels(const SECTIONS* f, int sprite, int part, int cell, const uint8_t** row) {
    int lo = 0, hi = f->cells, own;
    uint32_t key = (uint32_t)sprite << 16 | (uint32_t)part;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if ((int)rd16(f->cell + 12 * mid) < cell) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == f->cells || (int)rd16(f->cell + 12 * lo) != cell) {
        return -1;
    }
    own = lo;
    *row = f->cell + 12 * lo;
    for (lo = 0, hi = f->exceptions; lo < hi;) {
        int mid = (lo + hi) / 2;
        const uint8_t* e = f->exception + 8 * mid;
        uint32_t at = rd16(e) << 16 | rd16(e + 2);
        if (at == key) {
            return f->cells + mid;
        }
        if (at < key) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return own;
}

const uint8_t* nl_section_cell(int id, int sprite, int part, int cell, int line, const void* unpacked, int w, int h) {
    static uint8_t out[CELL_MOST];
    const SECTIONS* f = sections_of(id);
    const uint8_t *row = NULL, *b = unpacked, *pixel;
    uint32_t hash = 0x811c9dc5u;
    int n = w * h, i, any = 0, labels;
    if (f == NULL || line < 0 || line > 7 || f->line_at[line] < 0 ||
        (labels = find_labels(f, sprite, part, cell, &row)) < 0 || row[2] * 8 != w || row[3] * 8 != h) {
        return NULL;
    }
    for (i = 0; i < n / 2; i++) {
        hash = (hash ^ b[i]) * 0x01000193u;
    }
    if (hash != rd32(row + 4) ||
        !labels_at(f, rd32(labels < f->cells ? row + 8 : f->exception + 8 * (labels - f->cells) + 4), n, out)) {
        return NULL;
    }
    pixel = f->pixel + f->line_at[line] * 256 * 16;
    for (i = 0; i < n; i++) {
        out[i] = pixel[out[i] * 16 + (b[i >> 1] >> (i & 1) * 4 & 15)];
        any |= out[i] >= 16 * f->lines;
    }
    return any ? out : NULL;
}

/* The copies: one for each texture (by its serial) and the labels it is drawn with. One not drawn for longest is taken
   for a new one, once no frame in flight can read it; its texture's serial is a new one then, as a reload's is. Frames
   are counted as they are drawn, so none is made in one that isn't (rd_discard: a measuring run, a replay's seek) */

#define COPIES 2048
#define COPY_SETS 4096
#define IN_FLIGHT 4             /* frames */

typedef struct COPY {
    RD_TEXTURE tex;
    uint8_t* texels;
    size_t room;
    uint32_t of, labels, at;    /* the texture's serial; the labels' number, and the first of the cell's pixels it shows */
    int16_t id, place;          /* the fighter, and the line's place among his file's */
    int sectioned;              /* 0: nothing of it has a section colour, the game's texture is drawn */
    uint32_t used;
    struct COPY *next, *older, *newer;
} COPY;

static COPY* copy_set[COPY_SETS];
static COPY *newest, *oldest;
static int ncopies;

static struct {
    const COPY* copy;
    uint16_t palette;
} drawn_as[NL_MAX_TEX];
static uint16_t named[NL_MAX_TEX];
static int nnamed;

static unsigned copy_hash(uint32_t of, uint32_t labels, uint32_t at) {
    return ((of * 2654435761u) ^ (labels * 40503u + at) * 0x85EBCA77u) >> 20 & (COPY_SETS - 1);
}

static void unlink_age(COPY* c) {
    *(c->newer != NULL ? &c->newer->older : &newest) = c->older;
    *(c->older != NULL ? &c->older->newer : &oldest) = c->newer;
}

static void link_newest(COPY* c) {
    c->newer = NULL;
    c->older = newest;
    *(newest != NULL ? &newest->newer : &oldest) = c;
    newest = c;
}

static void copies_let_go(void) {
    COPY* c;
    while ((c = newest) != NULL) {
        newest = c->older;
        free(c->texels);
        free(c);
    }
    oldest = NULL;
    ncopies = 0;
    memset(copy_set, 0, sizeof copy_set);
    nl_section_done();
}

static COPY* copy_find(const NL_TEX* t, uint32_t labels, uint32_t at, int id, int place) {
    COPY* c;
    for (c = copy_set[copy_hash(t->tex.serial, labels, at)]; c != NULL; c = c->next) {
        if (c->of == t->tex.serial && c->labels == labels && c->at == at && c->id == id && c->place == place) {
            return c;
        }
    }
    return NULL;
}

static COPY* copy_take(uint32_t now) {
    COPY *c = oldest, **p;
    if (ncopies >= COPIES && now - c->used >= IN_FLIGHT) {
        for (p = &copy_set[copy_hash(c->of, c->labels, c->at)]; *p != c; p = &(*p)->next) {
        }
        *p = c->next;
        unlink_age(c);
        return c;
    }
    c = host_try_calloc(1, sizeof *c);
    ncopies += c != NULL;
    return c;
}

/* the copy of t drawn with a cell's sections: px its n pixels as they are drawn (NULL: none), raw the same unpacked. A
   texel past them, or in a texture that does not hold them, stays the game's own colour */
static COPY* copy_make(NL_TEX* t, uint32_t labels, uint32_t at, int id, int place, const uint8_t* px, const uint8_t* raw,
                       int n) {
    int w = t->tex.width, h = t->tex.height, sw = w, sh = h, side, x, y, same = px != NULL, any = 0;
    const uint32_t *col, *row;
    COPY* c = copy_take(t->used);
    COPY** set;
    if (c == NULL) {
        return NULL;
    }
    if (c->room < (size_t)w * h) {
        free(c->texels);
        c->texels = host_try_malloc((size_t)w * h);
        c->room = c->texels != NULL ? (size_t)w * h : 0;
    }
    if (c->texels == NULL) {
        same = 0;
    }
    memset(&c->tex, 0, sizeof c->tex);
    c->tex.width = w, c->tex.height = h;
    c->tex.format = RD_PAL8;
    c->tex.texels = c->texels;
    c->tex.corner = t->tex.corner;
    if (same && t->tex.unpack != NULL) {
        t->tex.unpack(&t->tex, &c->tex);        /* its texels are its source */
        c->tex.format = RD_PAL8;
    } else if (same) {
        memcpy(c->texels, t->tex.texels, (size_t)w * h);
    }
    if (same) {
        nl_tex_twiddle(w, h, &col, &row);
    }
    for (x = 0; same && place != 0 && x < w * h; x++) {
        c->texels[x] = (uint8_t)(16 * place + c->texels[x]);
    }
    for (side = 8; side < w && side * side < n; side *= 2) {
    }
    if (w == h && side * side == n) {
        sw = sh = side;         /* a small tile's are the texture's corner */
    }
    for (y = 0; same && y < sh; y++) {
        uint8_t* o = c->texels + (size_t)y * w;
        for (x = 0; x < sw; x++) {
            uint32_t i = col[x] + row[y];
            if (i < (uint32_t)n) {
                if ((o[x] & 15) != (raw[i >> 1] >> (i & 1) * 4 & 15)) {
                    same = 0;
                    break;
                }
                any |= px[i] != o[x];
                o[x] = px[i];
            }
        }
    }
    c->sectioned = same && any;
    c->tex.serial = nl_tex_serial();
    c->of = t->tex.serial, c->labels = labels, c->at = at;
    c->id = (int16_t)id, c->place = (int16_t)place;
    set = &copy_set[copy_hash(c->of, labels, at)];
    c->next = *set;
    *set = c;
    link_newest(c);
    return c;
}

/* the cell those labels are of, kept as it is drawn in that line; NULL when it has no sections */
static const MADE* cell_made(SECTIONS* f, int labels, int id, int sprite, int part, int cell, int line,
                             const void* unpacked, int w, int h) {
    MADE** m = &f->made[labels];
    size_t n = (size_t)w * h;
    const uint8_t* px = nl_section_cell(id, sprite, part, cell, line, unpacked, w, h);
    free(*m);
    *m = px != NULL ? host_try_malloc(sizeof **m + n + n / 2) : NULL;
    if (*m != NULL) {
        (*m)->place = f->line_at[line];
        memcpy((*m)->px, px, n);
        memcpy((*m)->px + n, unpacked, n / 2);
    }
    return *m;
}

int nl_section_draw(int id, int sprite, int part, int cell, const void* unpacked, int w, int h, int tex, int tiles) {
    const SECTIONS* f = sections_of(id);
    const uint8_t* row = NULL;
    const MADE* made;
    int k, n, labels, asked = 0;
    if (rd_discard || f == NULL || tiles <= 0 || tex < 0 || tex + tiles > NL_MAX_TEX ||
        (labels = find_labels(f, sprite, part, cell, &row)) < 0 || row[2] * 8 != w || row[3] * 8 != h) {
        return 1;
    }
    n = w * h / tiles;
    made = f->made[labels];
    for (k = 0; k < tiles; k++) {
        NL_TEX* t = &nl_tex[tex + k];
        int bank = t->palette & 63, at = (bank - NL_SECTION_LINE) >> 3, place = f->line_at[bank & 7];
        COPY* c;
        if (!t->loaded || t->tex.format != RD_PAL4 || t->tex.levels != 0 || t->tex.texels == NULL || at < 0 ||
            at >= NL_SECTION_PLACES || owner[at].who != id + 1 || made_of[at] != id + 1 || place < 0) {
            continue;       /* an afterimage's lines, another fighter's, or his before the palette is made with them */
        }
        nl_tex_use(t);
        c = copy_find(t, (uint32_t)labels, (uint32_t)(k * n), id, place);
        if (c == NULL) {
            if ((made == NULL || made->place != place) && !asked) {
                if (unpacked == NULL) {
                    return 0;
                }
                made = cell_made(&files[id], labels, id, sprite, part, cell, bank & 7, unpacked, w, h);
                asked = 1;      /* its textures are all in one line */
            }
            c = made != NULL && made->place == place
                    ? copy_make(t, (uint32_t)labels, (uint32_t)(k * n), id, place, made->px + k * n,
                                made->px + w * h + k * n / 2, n)
                    : copy_make(t, (uint32_t)labels, (uint32_t)(k * n), id, place, NULL, NULL, n);
            if (c == NULL) {
                continue;
            }
        } else if (c != newest) {
            unlink_age(c);
            link_newest(c);
        }
        c->used = t->used;
        if (c->sectioned && drawn_as[tex + k].copy == NULL) {
            drawn_as[tex + k].copy = c;
            drawn_as[tex + k].palette = (uint16_t)(RD_PALETTE_GAME + NL_SECTION_BLOCK * at);
            named[nnamed++] = (uint16_t)(tex + k);
        }
    }
    return 1;
}

void* nl_section_room(void) {
    static uint8_t room[CELL_MOST / 2 + UNPACK_OVER];
    return room;
}

void nl_section_done(void) {
    while (nnamed > 0) {
        drawn_as[named[--nnamed]].copy = NULL;
    }
}

const RD_TEXTURE* nl_section_texture(int index, uint16_t* palette) {
    const COPY* c = drawn_as[index].copy;
    if (c == NULL) {
        return NULL;
    }
    *palette = drawn_as[index].palette;
    return &c->tex;
}

void nl_section_lines(int place, int id, int colour, const uint16_t normal[128]) {
    int who;
    if (place < 0 || place >= NL_SECTION_PLACES) {
        return;
    }
    who = nl_section_has(id) ? id + 1 : 0;
    if (owner[place].who == who && (who == 0 || (owner[place].colour == colour &&
                                                 memcmp(owner[place].normal, normal, sizeof owner[place].normal) == 0))) {
        return;
    }
    owner[place].who = who;
    owner[place].colour = colour;
    if (who != 0) {
        memcpy(owner[place].normal, normal, sizeof owner[place].normal);
    }
    changed = 1;
}

int nl_section_changed(void) {
    return changed;
}

/* as sprite.c's col_send halves a line while a hyper darkens the fight */
static uint16_t halved(uint16_t c) {
    return (uint16_t)((c & 0xF000) | (c >> 1 & 0x0700) | (c >> 1 & 0x0070) | (c >> 1 & 0x0007));
}

enum { OTHER, NORMAL, DARK };

/* how the game shows a line. It writes and halves whole lines, so all 15 colours must be the normal ones: a glow's line
   can share more than half of them (Storm's lightning), and halved a few more */
static int line_state(const uint16_t* now, const uint16_t* normal) {
    int i, same = 1, dark = 1;
    for (i = 1; i < 16; i++) {
        same &= now[i] == normal[i];
        dark &= now[i] == halved(normal[i]);
    }
    return same ? NORMAL : dark ? DARK : OTHER;
}

/* a section nobody edited has its parent's colour; an edited one its own while its parent's line is the fighter's normal
   one, its own halved while that is halved, and the parent's in every other case (a flash, a burn, a glow) */
void nl_section_blocks(const uint16_t* pal, uint32_t (*argb)(uint16_t c), uint32_t* out) {
    int p, j, k;
    changed = 0;
    for (p = 0; p < NL_SECTION_PLACES; p++, out += NL_SECTION_BLOCK) {
        const SECTIONS* f = owner[p].who != 0 ? sections_of(owner[p].who - 1) : NULL;
        const uint16_t* lines = pal + 16 * (NL_SECTION_LINE + 8 * p);
        int state[8], colour = owner[p].colour;
        memset(out, 0, NL_SECTION_BLOCK * sizeof *out);
        made_of[p] = f != NULL ? owner[p].who : 0;
        if (f == NULL) {
            continue;
        }
        for (j = 0; j < f->lines; j++) {
            state[f->line_of[j]] = line_state(lines + 16 * f->line_of[j], owner[p].normal + 16 * f->line_of[j]);
            for (k = 0; k < 16; k++) {
                out[16 * j + k] = argb(lines[16 * f->line_of[j] + k]);
            }
        }
        for (k = 0; k < f->colours; k++) {
            int parent = f->pairs[2 * k + 1], s = state[parent >> 4];
            uint16_t c = lines[parent];
            if (s != OTHER && colour >= 0 && colour < COLOURS && f->edited[colour][k]) {
                c = s == DARK ? halved(f->edit[colour][k]) : f->edit[colour][k];
            }
            out[16 * f->lines + k] = argb(c);
        }
    }
}

#endif
