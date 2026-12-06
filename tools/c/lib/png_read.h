/* png_read: reads a PNG file into RGBA bytes. Non-interlaced images of any colour type at 8 bits (indexed also at 1, 2
 * and 4 bits) are supported, with tRNS for indexed images; zlib does the inflating. Written for the sprite recipes'
 * `image` items (docs/SPRITE_TOOLS.md), which read hand-drawn pictures. */
#ifndef MVC2TOOLS_PNG_READ_H
#define MVC2TOOLS_PNG_READ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int width, height;
    uint8_t *rgba; /* malloc'ed, width * height * 4 bytes */
} PngImage;

/* png_read_file: false with a message in err when the file cannot be read, is not a PNG or uses something unsupported. */
bool png_read_file(const char *path, PngImage *out, char *err, size_t err_size);
void png_image_free(PngImage *img);

#endif
