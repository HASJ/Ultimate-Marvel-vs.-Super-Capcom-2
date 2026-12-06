/* png_read: see png_read.h. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

#include "png_read.h"
#include "util.h"

static void set_err(char *err, size_t err_size, const char *fmt, ...) UTIL_PRINTF(3, 4);
static void set_err(char *err, size_t err_size, const char *fmt, ...)
{
    va_list ap;
    if (!err || !err_size) return;
    va_start(ap, fmt);
    vsnprintf(err, err_size, fmt, ap);
    va_end(ap);
}

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int paeth(int a, int b, int c)
{
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

void png_image_free(PngImage *img)
{
    free(img->rgba);
    memset(img, 0, sizeof *img);
}

bool png_read_file(const char *path, PngImage *out, char *err, size_t err_size)
{
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    size_t len = 0, pos = 8, idat_len = 0, bpp, stride, raw_len;
    uint8_t *file = util_read_bytes(path, &len), *idat = NULL, *raw = NULL;
    uint8_t pal[256][4];
    uint32_t w = 0, h = 0;
    int depth = 0, ctype = -1, npal = 0;
    bool ok = false;

    memset(out, 0, sizeof *out);
    for (int i = 0; i < 256; i++) {
        pal[i][0] = pal[i][1] = pal[i][2] = 0;
        pal[i][3] = 255;
    }
    if (!file) {
        set_err(err, err_size, "cannot read %s", path);
        return false;
    }
    if (len < 8 || memcmp(file, sig, 8)) {
        set_err(err, err_size, "%s is not a PNG file", path);
        goto done;
    }
    while (pos + 12 <= len) {
        uint32_t n = be32(file + pos);
        const uint8_t *type = file + pos + 4, *d = file + pos + 8;
        if (pos + 12 + (size_t)n > len) {
            set_err(err, err_size, "%s: a chunk runs past the end of the file", path);
            goto done;
        }
        if (!memcmp(type, "IHDR", 4) && n >= 13) {
            w = be32(d);
            h = be32(d + 4);
            depth = d[8];
            ctype = d[9];
            if (d[12]) {
                set_err(err, err_size, "%s: interlaced PNG files are not supported", path);
                goto done;
            }
        } else if (!memcmp(type, "PLTE", 4)) {
            npal = (int)(n / 3) > 256 ? 256 : (int)(n / 3);
            for (int i = 0; i < npal; i++) memcpy(pal[i], d + 3 * i, 3);
        } else if (!memcmp(type, "tRNS", 4) && ctype == 3) {
            for (uint32_t i = 0; i < n && i < 256; i++) pal[i][3] = d[i];
        } else if (!memcmp(type, "IDAT", 4)) {
            idat = util_xrealloc(idat, idat_len + n + 1);
            memcpy(idat + idat_len, d, n);
            idat_len += n;
        } else if (!memcmp(type, "IEND", 4)) {
            break;
        }
        pos += 12 + (size_t)n;
    }
    if (!w || !h || w > 16384 || h > 16384 || !idat) {
        set_err(err, err_size, "%s: no usable image data", path);
        goto done;
    }
    {
        int chans = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
        bool bad = !chans || (ctype == 3 ? !(depth == 1 || depth == 2 || depth == 4 || depth == 8) : depth != 8);
        if (bad) {
            set_err(err, err_size, "%s: colour type %d at %d bits is not supported (8-bit, or indexed at 1 to 8 bits)", path, ctype, depth);
            goto done;
        }
        bpp = (size_t)(chans * depth + 7) / 8;
        stride = ((size_t)w * (size_t)chans * (size_t)depth + 7) / 8;
    }
    raw_len = (stride + 1) * h;
    raw = util_xmalloc(raw_len);
    {
        uLongf dl = (uLongf)raw_len;
        if (uncompress(raw, &dl, idat, (uLong)idat_len) != Z_OK || dl != raw_len) {
            set_err(err, err_size, "%s: the image data is damaged", path);
            goto done;
        }
    }
    /* undo the row filters, in place */
    for (uint32_t y = 0; y < h; y++) {
        uint8_t *row = raw + (size_t)y * (stride + 1) + 1, *up = y ? row - (stride + 1) : NULL;
        int f = raw[(size_t)y * (stride + 1)];
        for (size_t x = 0; x < stride; x++) {
            int a = x >= bpp ? row[x - bpp] : 0, b = up ? up[x] : 0, c = up && x >= bpp ? up[x - bpp] : 0, v = row[x];
            switch (f) {
            case 0: break;
            case 1: v += a; break;
            case 2: v += b; break;
            case 3: v += (a + b) / 2; break;
            case 4: v += paeth(a, b, c); break;
            default:
                set_err(err, err_size, "%s: bad row filter %d", path, f);
                goto done;
            }
            row[x] = (uint8_t)v;
        }
    }
    out->width = (int)w;
    out->height = (int)h;
    out->rgba = util_xmalloc((size_t)w * h * 4);
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *row = raw + (size_t)y * (stride + 1) + 1;
        for (uint32_t x = 0; x < w; x++) {
            uint8_t *o = out->rgba + ((size_t)y * w + x) * 4;
            switch (ctype) {
            case 0: o[0] = o[1] = o[2] = row[x]; o[3] = 255; break;
            case 2: memcpy(o, row + 3 * x, 3); o[3] = 255; break;
            case 3: {
                unsigned idx = depth == 8 ? row[x] : (unsigned)((row[x * (unsigned)depth / 8] >> (8 - depth - (int)(x * (unsigned)depth % 8))) & ((1u << depth) - 1));
                if ((int)idx >= npal) {
                    set_err(err, err_size, "%s: pixel %u,%u uses palette entry %u of %d", path, x, y, idx, npal);
                    png_image_free(out);
                    goto done;
                }
                memcpy(o, pal[idx], 4);
                break;
            }
            case 4: o[0] = o[1] = o[2] = row[2 * x]; o[3] = row[2 * x + 1]; break;
            default: memcpy(o, row + 4 * x, 4); break;
            }
        }
    }
    ok = true;
done:
    free(file);
    free(idat);
    free(raw);
    return ok;
}
