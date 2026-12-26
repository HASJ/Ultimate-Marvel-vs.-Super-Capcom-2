/*
 * paint_pack.c  The fighters' shouting drawings and paintings packed for the port: for the game's pictures of them
 * (ports/port/nl/nl_painting.c), and for the new select screens (ports/port/nl/select_art.c)
 *
 *   paint_pack fighter MAPS NAME FIXED.json FRAMES.json [LIFE.json] OUT.PNT
 *   paint_pack glow HYPER.png TEAM.png OUT.PNT
 *   paint_pack original MAPS NAME PAINTING.png OUT.PNO
 *   paint_pack select MAPS PAINTINGS FRAMES.json LOOKS_RIGHT.json OUT.PNS
 *
 * A fighter's file, little-endian:
 *   "PNT2", the fighter's id (32 bits), the painting's box in the original's coordinates (left, top, width, height,
 *   32 bits each); the hyper's frame, the team picture's and the life bar's (left, top, width, height, floats in the
 *   same coordinates; a mirrored one starts at its right side with a negative width; all 0 without LIFE.json); and 256
 *   numbers of 16 bits, the colour each index of the map has: the fighter's (palette line * 16 + slot), or with 0x8000
 *   on it a fixed colour of 4 bits a channel. An index is a slot, or with palette sections the number the sprites' pixels
 *   have (assets/sections/format.md), 0x4000 on its colour then.
 *   Then the map's four planes (low index, high index, weight, alpha: assets/portraits/maps/format.md, "Reading a
 *   map"), a zlib stream after its size.
 * The glow's: "PNG1", then for the hyper's and the team picture's their width and height, and a zlib stream of RGB
 * rows after its size.
 * An original's: "PNO1", the fighter's id, the width and height of the map's box, the steps of the lightness and of the
 * two colours, and a zlib stream after its size: four planes of a byte a pixel, lightness, orange and green (YCoCg, over
 * their steps, the two colours 128 up) and the map's alpha, each byte less picture_guess's of it (nl_picture.h).
 * The select screens': "PNS1", the number of fighters, and for each the row that select_row writes; then two sheets,
 * the small paintings and the faces (in colour, then in grey), each a zlib stream after its size of ARGB4444 texels:
 * SHEET_W by SHEET_H and its SHEET_LEVELS smaller levels (nl_picture.h)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "../../../ports/port/nl/nl_picture.h"

/* the shapes of the two models' pictures on the screen, height over width: obj_dm00's 108 (304.6 by 149.21
   units), and its 109 to 111 (a texture's whole height is 29.31 units of theirs, its width 33.28) */
#define HYPER_SHAPE (304.6f / 149.21f)
#define TEAM_SHAPE 0.881f

static void die(const char* what, const char* name) {
    fprintf(stderr, "paint_pack: %s: %s\n", name, what);
    exit(1);
}

static void* room(size_t n) {
    void* p = calloc(1, n ? n : 1);
    if (p == NULL) {
        die("no memory", "");
    }
    return p;
}

/* the whole file with a 0 after it; NULL when it is not there */
static uint8_t* read_file(const char* name, size_t* n) {
    FILE* f = fopen(name, "rb");
    uint8_t* b;
    long size;
    if (f == NULL) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        die("cannot be read", name);
    }
    b = room((size_t)size + 1);
    if (fread(b, 1, (size_t)size, f) != (size_t)size) {
        die("cannot be read", name);
    }
    fclose(f);
    *n = (size_t)size;
    return b;
}

static uint8_t* must_read(const char* name, size_t* n) {
    uint8_t* b = read_file(name, n);
    if (b == NULL) {
        die("is not there", name);
    }
    return b;
}

/* the value of a key of the JSON object at p, or NULL */
static const char* member(const char* p, const char* key) {
    size_t n = strlen(key);
    int depth = 0;
    for (; p != NULL && *p != 0; p++) {
        if (*p == '"') {
            const char* s = ++p;
            for (; *p != 0 && *p != '"'; p++) {
                p += *p == '\\' && p[1] != 0;
            }
            if (*p == 0) {
                return NULL;
            }
            if (depth == 1 && (size_t)(p - s) == n && memcmp(s, key, n) == 0) {
                const char* v = p + 1 + strspn(p + 1, " \t\r\n");
                if (*v == ':') {
                    return v + 1 + strspn(v + 1, " \t\r\n");
                }
            }
        } else if (*p == '{' || *p == '[') {
            depth++;
        } else if ((*p == '}' || *p == ']') && --depth <= 0) {
            return NULL;
        }
    }
    return NULL;
}

/* n numbers of a list, and where they end; NULL when they are not there */
static const char* numbers(const char* p, double* out, int n) {
    int i;
    if (p == NULL || *p++ != '[') {
        return NULL;
    }
    for (i = 0; i < n; i++) {
        char* end;
        out[i] = strtod(p, &end);
        if (end == p) {
            return NULL;
        }
        p = end + strspn(end, " \t\r\n,");
    }
    return p;
}

static FILE* out_file;
static const char* out_name;

static void put(const void* p, size_t n) {
    if (fwrite(p, 1, n, out_file) != n) {
        die("cannot be written", out_name);
    }
}

static void put32(uint32_t v) {
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put(b, 4);
}

static void put_float(float f) {
    uint32_t v;
    memcpy(&v, &f, 4);
    put32(v);
}

static void put_packed(const uint8_t* b, size_t n) {
    uLongf m = compressBound((uLong)n);
    uint8_t* z = room(m);
    if (compress2(z, &m, b, (uLong)n, 9) != Z_OK) {
        die("cannot be packed", out_name);
    }
    put32((uint32_t)m);
    put(z, m);
    free(z);
}

static void open_out(const char* name) {
    out_name = name;
    out_file = fopen(name, "wb");
    if (out_file == NULL) {
        die("cannot be written", name);
    }
}

/* a frame, [x, y, width], or [x, y, width, true] for one that shows mirrored */
static void frame(const char* list, const char* name, const char* file, float shape) {
    double v[3];
    char what[96];
    const char* rest = numbers(list, v, 3);
    int mirrored = rest != NULL && strncmp(rest, "true", 4) == 0;
    if (rest == NULL || !(v[2] > 0) || rest[mirrored ? 4 : 0] != ']') {
        snprintf(what, sizeof what, "no [x, y, width] for %s", name);
        die(what, file);
    }
    put_float((float)(mirrored ? v[0] + v[2] : v[0])), put_float((float)v[1]);
    put_float((float)(mirrored ? -v[2] : v[2])), put_float((float)v[2] * shape);
}

static int fighter(const char* maps, const char* name, const char* fixed, const char* frames, const char* life,
                   const char* out) {
    char path[1024];
    size_t n, m, i, k;
    double crop[4];
    uint16_t colour[256];
    uint8_t seen[256] = { 0 }, *lut, *own, *planes;
    const char *json, *where, *faces, *id;
    snprintf(path, sizeof path, "%s/%s.json", maps, name);
    json = (const char*)must_read(path, &n);
    id = member(json, "id");
    if (id == NULL || *id != '"' || (where = numbers(member(json, "crop"), crop, 4)) == NULL || *where != ']') {
        die("no \"id\" or \"crop\"", path);
    }
    where = (const char*)must_read(frames, &m);
    faces = life != NULL ? (const char*)must_read(life, &m) : NULL;
    snprintf(path, sizeof path, "%s/%s.lut", maps, name);
    lut = must_read(path, &n);
    if (crop[2] < 1 || crop[3] < 1 || n != 4 * (size_t)crop[2] * (size_t)crop[3]) {
        die("its size is not the one its JSON gives", path);
    }
    for (i = 0; i < 256; i++) {
        colour[i] = (uint16_t)(i & 127);
    }
    /* the numbers with a colour of their own, a mouth's red for one, that no palette changes */
    json = (const char*)must_read(fixed, &m);
    for (i = 128; i < 256; i++) {
        char key[8];
        const char* v;
        snprintf(key, sizeof key, "%u", (unsigned)i);
        v = member(json, key);
        if (v != NULL) {
            colour[i] = (uint16_t)(0x8000 | (strtoul(v + (*v == '"'), NULL, 16) & 0xFFF));
        }
    }
    /* with sections, the same map under the sections' numbers: each number has one slot */
    snprintf(path, sizeof path, "%s/%s.sections.lut", maps, name);
    own = read_file(path, &m);
    if (own != NULL) {
        if (m != n) {
            die("its size is not the map's", path);
        }
        for (i = 0; i < n; i += 4) {
            for (k = 0; k < 2 && lut[i + 3] != 0; k++) {
                uint16_t c = (uint16_t)(0x4000 | lut[i + k]);
                if (colour[lut[i + k]] & 0x8000) {
                    c = colour[lut[i + k]];     /* a fixed one keeps its number */
                }
                if (seen[own[i + k]] && colour[own[i + k]] != c) {
                    die("one number stands for two slots of the map", path);
                }
                seen[own[i + k]] = 1;
                colour[own[i + k]] = c;
            }
        }
    } else {
        own = lut;
    }
    planes = room(n);
    for (i = 0; i < n / 4; i++) {
        for (k = 0; k < 4 && lut[4 * i + 3] != 0; k++) {
            planes[k * (n / 4) + i] = own[4 * i + k];
        }
    }
    open_out(out);
    put("PNT2", 4);
    put32((uint32_t)strtoul(id + 1, NULL, 16));
    for (i = 0; i < 4; i++) {
        put32((uint32_t)(int32_t)crop[i]);
    }
    frame(member(member(where, "hyper"), name), name, frames, HYPER_SHAPE);
    frame(member(member(where, "team"), name), name, frames, TEAM_SHAPE);
    if (faces != NULL) {
        frame(member(faces, name), name, life, 1);
    } else {
        for (i = 0; i < 4; i++) {
            put32(0);
        }
    }
    for (i = 0; i < 256; i++) {
        uint8_t b[2] = { (uint8_t)colour[i], (uint8_t)(colour[i] >> 8) };
        put(b, 2);
    }
    put_packed(planes, n);
    return fclose(out_file) != 0;
}

static uint32_t be32(const uint8_t* p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* a PNG of 8 bits a channel, RGB or RGBA, not interlaced: its rows, RGBA */
static uint8_t* png_read(const char* name, uint32_t* width, uint32_t* height) {
    size_t n, at = 8, got = 0, row, y, x;
    uint8_t *b = must_read(name, &n), *z = room(n), *raw, *rgba;
    uint32_t w = 0, h = 0, bpp = 0;
    uLongf size;
    if (n < 33 || memcmp(b, "\x89PNG\r\n\x1a\n", 8) != 0) {
        die("is not a PNG", name);
    }
    while (n - at >= 12) {
        uint32_t len = be32(b + at);
        const uint8_t* d = b + at + 8;
        if (len > n - at - 12) {
            break;
        }
        if (memcmp(d - 4, "IHDR", 4) == 0 && len == 13) {
            w = be32(d), h = be32(d + 4);
            bpp = d[8] == 8 && d[12] == 0 ? d[9] == 2 ? 3 : d[9] == 6 ? 4 : 0 : 0;
        } else if (memcmp(d - 4, "IDAT", 4) == 0) {
            memcpy(z + got, d, len);
            got += len;
        }
        at += 12 + (size_t)len;
    }
    if (bpp == 0 || w == 0 || h == 0 || w > 4096 || h > 4096) {
        die("is not RGB or RGBA with 8 bits a channel, or too large", name);
    }
    row = (size_t)w * bpp;
    size = (uLongf)((row + 1) * h);
    raw = room(size);
    if (uncompress(raw, &size, z, (uLong)got) != Z_OK || size != (row + 1) * h) {
        die("is damaged", name);
    }
    rgba = room((size_t)w * h * 4);
    for (y = 0; y < h; y++) {
        uint8_t *p = raw + y * (row + 1) + 1, *up = y > 0 ? p - row - 1 : NULL;
        for (x = 0; x < row; x++) {
            int a = x >= bpp ? p[x - bpp] : 0, u = up != NULL ? up[x] : 0, c = up != NULL && x >= bpp ? up[x - bpp] : 0;
            int pa = abs(u - c), pb = abs(a - c), pc = abs(a + u - 2 * c);
            switch (p[-1]) {
            case 1: p[x] = (uint8_t)(p[x] + a); break;
            case 2: p[x] = (uint8_t)(p[x] + u); break;
            case 3: p[x] = (uint8_t)(p[x] + (a + u) / 2); break;
            case 4: p[x] = (uint8_t)(p[x] + (pa <= pb && pa <= pc ? a : pb <= pc ? u : c)); break;
            default: break;
            }
        }
        for (x = 0; x < w; x++) {
            uint8_t* o = rgba + 4 * (y * w + x);
            memcpy(o, p + bpp * x, 3);
            o[3] = bpp == 4 ? p[bpp * x + 3] : 255;
        }
    }
    free(raw), free(z), free(b);
    *width = w, *height = h;
    return rgba;
}

/* its RGB rows into the file */
static void put_png(const char* name) {
    uint32_t w, h;
    uint8_t* b = png_read(name, &w, &h);
    size_t i;
    for (i = 0; i < (size_t)w * h; i++) {
        memmove(b + 3 * i, b + 4 * i, 3);
    }
    put32(w), put32(h);
    put_packed(b, (size_t)w * h * 3);
    free(b);
}

typedef struct {
    int id, left, top, w, h;
    uint32_t pw, ph;
    uint8_t* png;               /* the painting's, pw by ph */
    uint8_t* rgba;              /* the map's box of it, cut out by the map's alpha */
} ORIGINAL;

static ORIGINAL original_read(const char* maps, const char* name, const char* png) {
    char path[1024];
    ORIGINAL o = { 0 };
    double crop[4];
    size_t n;
    const char *json, *id;
    uint8_t* lut;
    int x, y;
    snprintf(path, sizeof path, "%s/%s.json", maps, name);
    json = (const char*)must_read(path, &n);
    id = member(json, "id");
    if (id == NULL || *id != '"' || !numbers(member(json, "crop"), crop, 4)) {
        die("no \"id\" or \"crop\"", path);
    }
    o.id = (int)strtoul(id + 1, NULL, 16);
    o.left = (int)crop[0], o.top = (int)crop[1], o.w = (int)crop[2], o.h = (int)crop[3];
    snprintf(path, sizeof path, "%s/%s.lut", maps, name);
    lut = must_read(path, &n);
    if (o.w < 1 || o.h < 1 || n != 4 * (size_t)o.w * o.h) {
        die("its size is not the one its JSON gives", path);
    }
    o.png = png_read(png, &o.pw, &o.ph);
    o.rgba = room(n);
    for (y = 0; y < o.h; y++) {
        for (x = 0; x < o.w; x++) {
            int px = o.left + x, py = o.top + y;
            uint8_t* q = o.rgba + 4 * ((size_t)y * o.w + x);
            q[3] = lut[4 * ((size_t)y * o.w + x) + 3];
            if (q[3] != 0 && px >= 0 && py >= 0 && px < (int)o.pw && py < (int)o.ph) {
                memcpy(q, o.png + 4 * ((size_t)py * o.pw + px), 3);
            }
        }
    }
    free((void*)json), free(lut);
    return o;
}

/* what the eye does not see of the scan's grain costs most of the bytes: the steps leave it out */
#define STEP_LIGHT 6
#define STEP_COLOUR 10

static int stepped(int v, int step) {
    return v >= 0 ? (v + step / 2) / step : -((step / 2 - v) / step);
}

static int original(const char* maps, const char* name, const char* png, const char* out) {
    ORIGINAL o = original_read(maps, name, png);
    size_t count = (size_t)o.w * o.h, i;
    uint8_t *plane = room(4 * count), *left = room(4 * count);
    int k, x, y;
    for (k = 0; k < 4; k++) {
        for (i = 0, y = 0; y < o.h; y++) {
            for (x = 0; x < o.w; x++, i++) {
                const uint8_t* q = o.rgba + 4 * i;
                uint8_t *p = plane + k * count + i, guess = picture_guess(p, o.w, x, y);
                int co = q[0] - q[2], t = q[2] + co / 2, cg = q[1] - t, l = t + cg / 2;
                l = l < 0 ? 0 : l > 255 ? 255 : l;
                *p = k == 3 ? q[3] : q[3] == 0 ? guess : k == 0 ? (uint8_t)stepped(l, STEP_LIGHT)
                                                                : (uint8_t)(128 + stepped(k == 1 ? co : cg, STEP_COLOUR));
                left[k * count + i] = (uint8_t)(*p - guess);
            }
        }
    }
    open_out(out);
    put("PNO1", 4);
    put32((uint32_t)o.id), put32((uint32_t)o.w), put32((uint32_t)o.h);
    put32(STEP_LIGHT), put32(STEP_COLOUR);
    put_packed(left, 4 * count);
    return fclose(out_file) != 0;
}

/* the select screens' two sheets */
#define SHEET_W 2048
#define SHEET_H 1024
#define SHEET_LEVELS 2
#define SHEET_GAP 4             /* what is clear round a picture: a texel of the smallest level */
#define SMALL_H 212             /* a small painting's height */
#define FACE_W 128
#define FACE_H 113              /* FACE_W by TEAM_SHAPE */

typedef struct {
    uint16_t *texels, *level[SHEET_LEVELS + 1];
    size_t n;
    int x, y, row;              /* where the next cell goes, and how high its row is */
} SHEET;

static void sheet_open(SHEET* s) {
    int k;
    memset(s, 0, sizeof *s);
    s->texels = room(sizeof *s->texels * SHEET_W * SHEET_H * 2);
    for (k = 0; k <= SHEET_LEVELS; k++) {
        s->level[k] = s->texels + s->n;
        s->n += (size_t)(SHEET_W >> k) * (SHEET_H >> k);
    }
}

/* a picture of w by h (RGBA) put on it pw by ph; its corner on the sheet at at[0] */
static void sheet_put(SHEET* s, const uint8_t* rgba, int w, int h, int pw, int ph, uint32_t at[2]) {
    int most = (1 << SHEET_LEVELS) - 1, cw = (pw + 2 * SHEET_GAP + most) & ~most, ch = (ph + 2 * SHEET_GAP + most) & ~most, k;
    size_t i, count = (size_t)w * h;
    uint32_t* px = room(count * sizeof *px);
    uint16_t* level[SHEET_LEVELS + 1];
    if (s->x + cw > SHEET_W) {
        s->x = 0, s->y += s->row, s->row = 0;
    }
    if (s->y + ch > SHEET_H) {
        die("the sheet is full", out_name);
    }
    for (i = 0; i < count; i++) {
        uint32_t a = rgba[4 * i + 3];
        for (px[i] = a << 24, k = 0; k < 3; k++) {
            px[i] |= (rgba[4 * i + k] * a + 127) / 255 << 8 * k;
        }
    }
    for (k = 0; k <= SHEET_LEVELS; k++) {
        level[k] = s->level[k] + (size_t)(s->y >> k) * (SHEET_W >> k) + (s->x >> k);
    }
    if (!picture_cutout(px, w, h, pw, ph, SHEET_GAP, SHEET_GAP, cw, ch, level, SHEET_W, SHEET_LEVELS)) {
        die("no memory", "");
    }
    at[0] = (uint32_t)(s->x + SHEET_GAP), at[1] = (uint32_t)(s->y + SHEET_GAP);
    s->x += cw;
    s->row = ch > s->row ? ch : s->row;
    free(px);
}

/* little-endian, whatever this machine is */
static void put_sheet(SHEET* s) {
    uint8_t* b = room(2 * s->n);
    size_t i;
    for (i = 0; i < s->n; i++) {
        b[2 * i] = (uint8_t)s->texels[i], b[2 * i + 1] = (uint8_t)(s->texels[i] >> 8);
    }
    put_packed(b, 2 * s->n);
    free(b), free(s->texels);
}

/* the next name of a JSON list of names; NULL after the last */
static const char* next_name(const char* p, char* name, size_t room_for) {
    const char* e;
    p = strchr(p, '"');
    e = p != NULL ? strchr(p + 1, '"') : NULL;
    if (e == NULL || (size_t)(e - p) > room_for) {
        return NULL;
    }
    memcpy(name, p + 1, (size_t)(e - p - 1));
    name[e - p - 1] = 0;
    return e + 1;
}

typedef struct {
    ORIGINAL o;
    double face[3];             /* its place in the painting: left, top, width */
    uint32_t right, small[4], colour[2], grey[2];
} SELECT_ROW;

/* id; the box's width and height; 1 when he looks to the right as painted; the middle of his face from the box's corner,
   and its width (floats, in the painting's pixels); on the first sheet the small painting's left, top, width and height;
   on the second his face's left and top in colour, then in grey, and the width and height both have */
static void select_row(const SELECT_ROW* r) {
    int i;
    put32((uint32_t)r->o.id), put32((uint32_t)r->o.w), put32((uint32_t)r->o.h), put32(r->right);
    put_float((float)(r->face[0] + r->face[2] / 2 - r->o.left));
    put_float((float)(r->face[1] + r->face[2] * .44 - r->o.top));
    put_float((float)r->face[2]);
    for (i = 0; i < 4; i++) {
        put32(r->small[i]);
    }
    put32(r->colour[0]), put32(r->colour[1]), put32(r->grey[0]), put32(r->grey[1]);
    put32(FACE_W), put32(FACE_H);
}

static int select_pack(const char* maps, const char* paintings, const char* frames, const char* rights, const char* out) {
    char path[1024], name[64], other[64];
    SELECT_ROW rows[128];
    SHEET small, face;
    uint8_t* grey[128];
    size_t n;
    const char *json, *right = (const char*)must_read(rights, &n), *p;
    const char* where = member((const char*)must_read(frames, &n), "team");
    int count = 0, i, k;
    snprintf(path, sizeof path, "%s/roster.json", maps);
    json = (const char*)must_read(path, &n);
    out_name = out;
    sheet_open(&small), sheet_open(&face);
    while ((json = next_name(json, name, sizeof name)) != NULL) {
        SELECT_ROW* r = &rows[count];
        int w, h, x, y;
        uint8_t* cell;
        if (count == 128) {
            die("too many fighters", path);
        }
        memset(r, 0, sizeof *r);
        snprintf(path, sizeof path, "%s/%s.png", paintings, name);
        r->o = original_read(maps, name, path);
        for (p = right; (p = next_name(p, other, sizeof other)) != NULL;) {
            r->right |= strcmp(name, other) == 0;
        }
        if (!numbers(member(where, name), r->face, 3) || !(r->face[2] >= 1)) {
            die("no [x, y, width] in \"team\" for one of the roster", frames);
        }
        r->small[3] = SMALL_H;
        r->small[2] = (uint32_t)((double)r->o.w * SMALL_H / r->o.h + .5);
        sheet_put(&small, r->o.rgba, r->o.w, r->o.h, (int)r->small[2], SMALL_H, r->small);
        /* the roster cell: the team hyper's frame of the painting with all that is round him */
        w = (int)r->face[2], h = (int)(r->face[2] * TEAM_SHAPE + .5);
        cell = room(4 * (size_t)w * h);
        for (y = 0; y < h; y++) {
            for (x = 0; x < w; x++) {
                int px = (int)r->face[0] + x, py = (int)r->face[1] + y;
                if (px >= 0 && py >= 0 && px < (int)r->o.pw && py < (int)r->o.ph) {
                    memcpy(cell + 4 * ((size_t)y * w + x), r->o.png + 4 * ((size_t)py * r->o.pw + px), 4);
                }
            }
        }
        sheet_put(&face, cell, w, h, FACE_W, FACE_H, r->colour);
        for (i = 0; i < w * h; i++) {
            uint8_t* q = cell + 4 * (size_t)i;
            q[0] = q[1] = q[2] = (uint8_t)(.2126 * q[0] + .7152 * q[1] + .0722 * q[2] + .5);
        }
        grey[count++] = cell;
        free(r->o.png), free(r->o.rgba);
    }
    if (count == 0) {
        die("no fighters", path);
    }
    for (i = 0; i < count; i++) {
        k = (int)rows[i].face[2];
        sheet_put(&face, grey[i], k, (int)(rows[i].face[2] * TEAM_SHAPE + .5), FACE_W, FACE_H, rows[i].grey);
    }
    open_out(out);
    put("PNS1", 4);
    put32((uint32_t)count);
    for (i = 0; i < count; i++) {
        select_row(&rows[i]);
    }
    put_sheet(&small), put_sheet(&face);
    return fclose(out_file) != 0;
}

int main(int argc, char** argv) {
    if ((argc == 7 || argc == 8) && strcmp(argv[1], "fighter") == 0) {
        return fighter(argv[2], argv[3], argv[4], argv[5], argc == 8 ? argv[6] : NULL, argv[argc - 1]);
    }
    if (argc == 5 && strcmp(argv[1], "glow") == 0) {
        open_out(argv[4]);
        put("PNG1", 4);
        put_png(argv[2]);
        put_png(argv[3]);
        return fclose(out_file) != 0;
    }
    if (argc == 6 && strcmp(argv[1], "original") == 0) {
        return original(argv[2], argv[3], argv[4], argv[5]);
    }
    if (argc == 7 && strcmp(argv[1], "select") == 0) {
        return select_pack(argv[2], argv[3], argv[4], argv[5], argv[6]);
    }
    fprintf(stderr, "usage: paint_pack fighter MAPS NAME FIXED.json FRAMES.json [LIFE.json] OUT.PNT\n"
                    "       paint_pack glow HYPER.png TEAM.png OUT.PNT\n"
                    "       paint_pack original MAPS NAME PAINTING.png OUT.PNO\n"
                    "       paint_pack select MAPS PAINTINGS FRAMES.json LOOKS_RIGHT.json OUT.PNS\n");
    return 2;
}
