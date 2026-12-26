/*
 * paint_pack.c  The fighters' shouting drawings and paintings for the game's pictures of them, packed for the port
 * (ports/port/nl/nl_painting.c)
 *
 *   paint_pack fighter MAPS NAME FIXED.json FRAMES.json [LIFE.json] OUT.PNT
 *   paint_pack glow HYPER.png TEAM.png OUT.PNT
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
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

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

/* a PNG of 8 bits a channel, RGB or RGBA, not interlaced: its RGB rows into the file */
static void put_png(const char* name) {
    size_t n, at = 8, got = 0, row, y, x;
    uint8_t *b = must_read(name, &n), *z = room(n), *raw, *rgb;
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
    rgb = room((size_t)w * h * 3);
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
            memcpy(rgb + 3 * (y * w + x), p + bpp * x, 3);
        }
    }
    put32(w), put32(h);
    put_packed(rgb, (size_t)w * h * 3);
    free(rgb), free(raw), free(z), free(b);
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
    fprintf(stderr, "usage: paint_pack fighter MAPS NAME FIXED.json FRAMES.json [LIFE.json] OUT.PNT\n"
                    "       paint_pack glow HYPER.png TEAM.png OUT.PNT\n");
    return 2;
}
