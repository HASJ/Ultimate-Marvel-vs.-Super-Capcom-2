/*
 * menu_sdl.c  The controls screen (F1): each player's keys and buttons, the renderer, and on its SYSTEM page full
 * screen, the sound's output, mode and volume, unlock all, the region, netplay (netmenu_sdl.c), the test menu, a restart
 * and exit, over the paused game
 */

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sdl_front.h"

#include "naomi_host.h"
#include "rd.h"
#include "fight_hud.h"
#include "select_choice.h"
#include "input_sdl.h"
#include "menu_sdl.h"
#include "training.h"
#include "training_displays.h"
#include "training_movelist.h"
#include "training_dummy.h"
#include "training_jukebox.h"
#include "training_dummy_rec.h"
#include "training_keys.h"
#include "utf8.h"
#include "unifont.h"
#include "menu_font.h"
#include "snd.h"
#ifdef MVC2_NETPLAY
#include "netmenu_sdl.h"
#endif

/* 5 by 7: rows from the top, bit 4 the left column */
static const struct {
    char c;
    unsigned char row[7];
} font[] = {
    { '0', { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } }, { '1', { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
    { '2', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } }, { '3', { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
    { '4', { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } }, { '5', { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
    { '6', { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } }, { '7', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
    { '8', { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } }, { '9', { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
    { 'A', { 0x0E, 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11 } }, { 'B', { 0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E } },
    { 'C', { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } }, { 'D', { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C } },
    { 'E', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } }, { 'F', { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10 } },
    { 'G', { 0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F } }, { 'H', { 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11 } },
    { 'I', { 0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E } }, { 'J', { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C } },
    { 'K', { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 } }, { 'L', { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F } },
    { 'M', { 0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11 } }, { 'N', { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } },
    { 'O', { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } }, { 'P', { 0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10 } },
    { 'Q', { 0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D } }, { 'R', { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
    { 'S', { 0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E } }, { 'T', { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
    { 'U', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } }, { 'V', { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04 } },
    { 'W', { 0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A } }, { 'X', { 0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11 } },
    { 'Y', { 0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04 } }, { 'Z', { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F } },
    { '-', { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } }, { '+', { 0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00 } },
    { ':', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00 } }, { '.', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C } },
    { ',', { 0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08 } }, { '/', { 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00 } },
    { '(', { 0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02 } }, { ')', { 0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08 } },
    { '<', { 0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02 } }, { '>', { 0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08 } },
    { '?', { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04 } }, { '!', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04 } },
    { '=', { 0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00 } }, { '_', { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F } },
    { '[', { 0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E } }, { ']', { 0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E } },
    { '\'', { 0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00 } }, { ';', { 0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08 } },
    { '*', { 0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00 } }, { '#', { 0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A } },
    { '\\', { 0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00 } }, { '"', { 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00 } },
    { '%', { 0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03 } }, { '@', { 0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E } },
    { '|', { 0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } }, { '&', { 0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D } },
    { '~', { 0x00, 0x00, 0x0C, 0x15, 0x06, 0x00, 0x00 } }, { '$', { 0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04 } },
};

/* TOP 4: page 0's 30 rows and two help lines end on the 480th pixel row */
enum { SCALE = 2, CW = 6 * SCALE, CH = 14, LEFT = 32, TOP = 4 };

#define WHITE 0xFFFFFFFFu
#define YELLOW 0xFFFFE040u
#define GREY 0xFFA0A0A0u

static uint32_t* dst;
static uint32_t over_px(uint32_t d, uint32_t s);
static int dst_w, dst_h;

/* Antialiasing. A glyph is a bitmap of lit pixels with a clear pixel round it. aa_blit enlarges it 4 times each way by
   two passes of the EPX rule (a pixel's corner takes its two neighbours' value when they agree and the other two
   differ: that fills the steps of a diagonal and rounds an outer corner), takes each output pixel's covered fraction
   of its area (any scale), and blends the colour over what is under it with that as its alpha. A pixel lit with
   all its neighbours stays the colour; the rest is coverage, which the blend gives the HUD's transparent layer, the
   menus' opaque frames and the renderers' view the same. */
enum { AA_MAX = 16 + 2 };       /* the widest glyph's pixels and the clear pixel each side */
static uint8_t aa_bm[AA_MAX * AA_MAX], aa_f1[4 * AA_MAX * AA_MAX], aa_f2[16 * AA_MAX * AA_MAX];

/* s, w by h, to d, 2w by 2h */
static void aa_epx(const uint8_t* s, int w, int h, uint8_t* d) {
    int x, y;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            uint8_t p = s[y * w + x], a = y > 0 ? s[(y - 1) * w + x] : 0, b = x < w - 1 ? s[y * w + x + 1] : 0;
            uint8_t c = x > 0 ? s[y * w + x - 1] : 0, e = y < h - 1 ? s[(y + 1) * w + x] : 0;
            uint8_t* q = d + 2 * y * 2 * w + 2 * x;
            q[0] = c == a && c != e && a != b ? a : p;
            q[1] = a == b && a != c && b != e ? b : p;
            q[2 * w] = e == c && e != b && c != a ? c : p;
            q[2 * w + 1] = b == e && b != a && e != c ? e : p;
        }
    }
}

/* the bitmap in aa_bm (w by h, its first pixel the padded array's second) drawn with its first pixel at x, y */
static void aa_blit(int x, int y, int w, int h, uint32_t color, int scale) {
    int pw = w + 2, ph = h + 2, ox, oy, i, j;
    aa_epx(aa_bm, pw, ph, aa_f1);
    aa_epx(aa_f1, 2 * pw, 2 * ph, aa_f2);
    for (oy = 0; oy < ph * scale; oy++) {
        float ylo = 4.0f * (float)oy / (float)scale, yhi = 4.0f * (float)(oy + 1) / (float)scale;
        for (ox = 0; ox < pw * scale; ox++) {
            float xlo = 4.0f * (float)ox / (float)scale, xhi = 4.0f * (float)(ox + 1) / (float)scale, sum = 0.0f;
            int px = x + ox - scale, py = y + oy - scale, a;
            if (px < 0 || px >= dst_w || py < 0 || py >= dst_h) {
                continue;
            }
            for (j = (int)ylo; (float)j < yhi && j < 4 * ph; j++) {
                float wy = (yhi < (float)j + 1.0f ? yhi : (float)j + 1.0f) - (ylo > (float)j ? ylo : (float)j);
                for (i = (int)xlo; (float)i < xhi && i < 4 * pw; i++) {
                    if (aa_f2[j * 4 * pw + i]) {
                        sum += wy * ((xhi < (float)i + 1.0f ? xhi : (float)i + 1.0f) - (xlo > (float)i ? xlo : (float)i));
                    }
                }
            }
            a = (int)(sum / ((xhi - xlo) * (yhi - ylo)) * (float)(color >> 24) + 0.5f);
            if (a > 0) {
                dst[py * dst_w + px] = over_px(dst[py * dst_w + px], (color & 0x00FFFFFFu) | (uint32_t)a << 24);
            }
        }
    }
}

static void draw_char(int x, int y, char c, uint32_t color, int scale) {
    size_t i;
    int r, b;
    if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    for (i = 0; i < sizeof font / sizeof font[0] && font[i].c != c; i++) {
    }
    if (i == sizeof font / sizeof font[0]) {
        return;
    }
    memset(aa_bm, 0, sizeof aa_bm);
    for (r = 0; r < 7; r++) {
        for (b = 0; b < 5; b++) {
            aa_bm[(r + 1) * 7 + b + 1] = (font[i].row[r] >> (4 - b)) & 1;
        }
    }
    aa_blit(x, y, 5, 7, color, scale);
}

/* the index of cp's Unifont glyph, or -1 */
static int glyph_of(uint32_t cp) {
    int lo = 0, hi = (int)unifont_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (unifont_cp[mid] == cp) {
            return mid;
        }
        if (unifont_cp[mid] < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return -1;
}

/* a cased letter in upper case, as the 5 by 7 font has it */
static uint32_t upper_of(uint32_t cp) {
    int lo = 0, hi = (int)unifont_upper_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (unifont_upper[mid][0] == cp) {
            return unifont_upper[mid][1];
        }
        if (unifont_upper[mid][0] < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return cp;
}

/* an accented letter's ASCII letter and marks (unifont_decomp's row), or NULL */
static const uint16_t* decomp_of(uint32_t cp) {
    int lo = 0, hi = (int)unifont_decomp_count - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (unifont_decomp[mid][0] == cp) {
            return unifont_decomp[mid];
        }
        if (unifont_decomp[mid][0] < cp) {
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return NULL;
}

/* Unifont glyph g, its top row at y: 16 rows, bit 7 of each row's byte the left pixel */
static void draw_glyph(int x, int y, int g, uint32_t color, int scale) {
    const uint8_t* bits = unifont_bits + (unifont_info[g] >> 4);
    int wide = (int)(unifont_info[g] & 1u), r, b, gw = wide ? 16 : 8;
    memset(aa_bm, 0, sizeof aa_bm);
    for (r = 0; r < 16; r++) {
        unsigned row = wide ? (unsigned)(bits[r * 2] << 8 | bits[r * 2 + 1]) : (unsigned)bits[r] << 8;
        for (b = 0; b < gw; b++) {
            aa_bm[(r + 1) * (gw + 2) + b + 1] = (row & (0x8000u >> b)) != 0;
        }
    }
    aa_blit(x, y, gw, 16, color, scale);
}

/* the first and last rows of Unifont glyph g with a pixel set (16 and -1 when it has none) */
static void glyph_rows(int g, int* top, int* bot) {
    const uint8_t* bits = unifont_bits + (unifont_info[g] >> 4);
    int wide = (int)(unifont_info[g] & 1u), r;
    *top = 16, *bot = -1;
    for (r = 0; r < 16; r++) {
        if (wide ? (bits[r * 2] | bits[r * 2 + 1]) != 0 : bits[r] != 0) {
            if (*top == 16) {
                *top = r;
            }
            *bot = r;
        }
    }
}

/* the first row of ASCII c's 5 by 7 glyph with a pixel set, in Unifont's rows (the 5 by 7 font starts at row 7) */
static int ascii_top(char c) {
    size_t i;
    int r;
    if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    for (i = 0; i < sizeof font / sizeof font[0] && font[i].c != c; i++) {
    }
    for (r = 0; i < sizeof font / sizeof font[0] && r < 7; r++) {
        if (font[i].row[r] != 0) {
            return 7 + r;
        }
    }
    return 7;
}

/* combining glyph g over the character that ends at x (its advance prev): Unifont's shift after its own glyphs,
   the 6 pixels of ASCII less one. A mark above (all in rows 0 to 7) is moved to end one row over *base_top, the top
   row of what is under it, which is lower on the 5 by 7 font than Unifont puts it; then *base_top is the mark's */
static void draw_mark(int x, int y, int g, int prev, int* base_top, uint32_t color, int scale) {
    int comb = (int)(unifont_info[g] >> 1 & 7u), top, bot, down = 0;
    int back = prev == 6 * scale ? 7 * scale : (comb - 1) * 4 * scale;
    glyph_rows(g, &top, &bot);
    if (bot >= 0 && bot < 8) {
        down = *base_top - 2 - bot;
        *base_top = top + down;
    }
    draw_glyph(x - back, y + (down - 7) * scale, g, color, scale);
}

/* s's first n bytes from x, y: ASCII in the 5 by 7 font (6 pixels a character, times scale), any other character
   in Unifont (8 or 16), on the same base line: Unifont's is under its row 13, the 5 by 7 font's under its row 6, so
   a Unifont glyph reaches 7 rows (times scale) above y. An accented Latin letter is its ASCII letter with Unifont's
   marks over or under it, and a combining character goes over the one before it (draw_mark); a byte that is not
   UTF-8, or a character Unifont lacks, is U+FFFD. With draw 0 it only measures. It stops before a character that
   would end past right (right < 0: never), and gives the pen's end; *used: the bytes it took */
static int text_run(int x, int y, const char* s, size_t n, uint32_t color, int scale, int draw, int right,
                    size_t* used) {
    size_t i = 0;
    int prev = 0;           /* the advance of the character before, for a combining one */
    int base_top = 7;       /* the top row (in Unifont's rows) of what is drawn there, for a mark above */
    while (i < n && s[i] != 0) {
        int len, g = -1, adv, comb = 0;
        uint32_t cp = utf8_decode(s + i, n - i, &len);
        const uint16_t* dec = cp < 0x80 ? NULL : decomp_of(upper_of(cp));
        if (cp < 0x80 || dec != NULL) {
            adv = 6 * scale;
        } else {
            g = glyph_of(upper_of(cp));
            if (g < 0) {
                g = glyph_of(UTF8_BAD);
            }
            comb = (int)(unifont_info[g] >> 1 & 7u);
            adv = comb != 0 ? 0 : ((unifont_info[g] & 1u) ? 16 : 8) * scale;
        }
        if (right >= 0 && x + adv > right) {
            break;
        }
        if (draw) {
            if (cp < 0x80 || dec != NULL) {
                char c = dec != NULL ? (char)dec[1] : (char)cp;
                int k;
                draw_char(x, y, c, color, scale);
                base_top = ascii_top(c);
                for (k = 2; dec != NULL && k < 4 && dec[k] != 0; k++) {
                    draw_mark(x + adv, y, glyph_of(dec[k]), adv, &base_top, color, scale);
                }
            } else if (comb != 0) {
                draw_mark(x, y, g, prev, &base_top, color, scale);
            } else {
                int bot;
                draw_glyph(x, y - 7 * scale, g, color, scale);
                glyph_rows(g, &base_top, &bot);
                if (bot < 0) {
                    base_top = 7;   /* a blank (a no-break space): a mark goes where it would over a space */
                }
            }
        }
        if (adv != 0) {
            prev = adv;
        }
        x += adv;
        i += (size_t)len;
    }
    if (used != NULL) {
        *used = i;
    }
    return x;
}

static void draw_text(int col, int line, const char* s, uint32_t color) {
    text_run(LEFT + col * CW, TOP + line * CH, s, strlen(s), color, SCALE, 1, dst_w - LEFT / 2, NULL);
}

void menu_text(uint32_t* buf, int w, int h, int x, int y, const char* s, uint32_t color, int scale) {
    dst = buf, dst_w = w, dst_h = h;
    text_run(x, y, s, strlen(s), color, scale, 1, -1, NULL);
}

int menu_text_width(const char* s, int scale) {
    return text_run(0, 0, s, strlen(s), 0, scale, 0, -1, NULL);
}

/* the port's pause, over the frame it stopped on: PAUSED in a darkened band across the middle (menu_font.c's, for the
   MiSTer's 5 by 7 font, is this one's twin) */
void menu_paused(uint32_t* buf, int w, int h) {
    const int scale = 4, top = h / 2 - 7 * scale, bottom = h / 2 + 7 * scale;
    int x, y;
    for (y = top; y < bottom; y++) {
        for (x = 0; x < w; x++) {
            uint32_t p = buf[(size_t)y * w + x];
            buf[(size_t)y * w + x] = 0xFF000000u | (p >> 2 & 0x3F3F3F);
        }
    }
    menu_text(buf, w, h, (w - menu_text_width("PAUSED", scale)) / 2, h / 2 - 7 * scale / 2, "PAUSED", 0xFFFFFFFFu, scale);
}

size_t menu_text_fit(const char* s, int max_w, int scale) {
    size_t used;
    text_run(0, 0, s, strlen(s), 0, scale, 0, max_w < 0 ? 0 : max_w, &used);
    return used;
}

/* --text-check: UTF-8 reading and cutting, the glyphs found and drawn, widths */
int menu_text_run_check_cli(void) {
    static const struct {
        uint32_t cp;
        uint8_t first[4];   /* its first rows, from unifont-18.0.01.hex */
        int wide;
    } glyphs[] = {
        { 0x00C9, { 0x0C, 0x30, 0x00, 0x00 }, 0 }, { 0x0416, { 0x00, 0x00, 0x00, 0x00 }, 0 },
        { 0x3042, { 0x00, 0x00, 0x04, 0x00 }, 1 }, { 0x8A9E, { 0x20, 0x00, 0x13, 0xFC }, 1 },
        { 0xAC00, { 0x00, 0x00, 0x00, 0x00 }, 1 },
    };
    static const struct {
        const char* s;
        int w;
    } widths[] = {
        { "AB", 12 }, { "\xC3\x89", 6 }, { "\xE8\xAA\x9E", 16 }, { "e\xCC\x81", 6 }, { "\xFF", 8 },
        { "\xF0\x9F\x98\x80", 8 }, { "A\xC3\xA9\xE8\xAA\x9E", 28 }, { "\xC5\x81", 8 },
    };
    static uint32_t px[32 * 32], px2[32 * 32];
#define LIT(p) (((p) >> 24) >= 0x80u)   /* the glyphs are antialiased: a pixel is lit from half coverage */
    size_t i;
    int found = 0;

    if (utf8_run_check() != 0) {
        return 1;
    }
    for (i = 0; i < sizeof glyphs / sizeof glyphs[0]; i++) {
        int g = glyph_of(glyphs[i].cp);
        if (g < 0 || (int)(unifont_info[g] & 1u) != glyphs[i].wide ||
            memcmp(unifont_bits + (unifont_info[g] >> 4), glyphs[i].first, 4) != 0) {
            host_log("TEXT_CHECK FAIL: the glyph of U+%04X", (unsigned)glyphs[i].cp);
            return 1;
        }
    }
    for (i = 0; i < sizeof widths / sizeof widths[0]; i++) {
        if (menu_text_width(widths[i].s, 1) != widths[i].w || menu_text_width(widths[i].s, 2) != widths[i].w * 2) {
            host_log("TEXT_CHECK FAIL: width %d of vector %u, not %d", menu_text_width(widths[i].s, 1), (unsigned)i,
                     widths[i].w);
            return 1;
        }
    }
    if (upper_of(0xE9) != 0xC9 || upper_of(0x0436) != 0x0416 || upper_of(0x3042) != 0x3042 ||
        menu_text_fit("AB\xE8\xAA\x9E" "C", 30, 1) != 5 || menu_text_fit("AB\xE8\xAA\x9E" "C", 27, 1) != 2 ||
        menu_text_fit("e\xCC\x81" "x", 6, 1) != 3) {
        return host_log("TEXT_CHECK FAIL: upper case or fitting"), 1;
    }
    /* drawn: the top row of U+8A9E (its pixel 2) 7 rows above y; the A of the 5 by 7 font from y */
    memset(px, 0, sizeof px);
    menu_text(px, 32, 32, 2, 10, "\xE8\xAA\x9E" "A", 0xFFFFFFFFu, 1);
    found = LIT(px[3 * 32 + 2 + 2]) && !LIT(px[3 * 32 + 2 + 1]) && !LIT(px[3 * 32 + 2 + 3]) &&
            LIT(px[10 * 32 + 18 + 1]) && !LIT(px[9 * 32 + 18 + 1]);
    if (!found) {
        host_log("TEXT_CHECK FAIL: the glyphs are not where the base line puts them");
        return 1;
    }
    /* a combining accent over an ASCII letter: its last row one row over the letter's top (y), not 7 rows up; and
       E acute drawn just the same, as the E of the 5 by 7 font */
    memset(px, 0, sizeof px);
    menu_text(px, 32, 32, 2, 10, "\xC3\x89", 0xFFFFFFFFu, 1);
    memcpy(px2, px, sizeof px);
    memset(px, 0, sizeof px);
    menu_text(px, 32, 32, 2, 10, "e\xCC\x81", 0xFFFFFFFFu, 1);
    for (i = 0, found = memcmp(px, px2, sizeof px) == 0 && LIT(px[10 * 32 + 2]); found && i < 32; i++) {
        if (LIT(px[9 * 32 + i]) || LIT(px[3 * 32 + i])) {
            found = 0;
        }
    }
    for (i = 0, found = found ? 2 : 0; found == 2 && i < 32; i++) {
        if (LIT(px[8 * 32 + i])) {
            found = 1;
        }
    }
    if (found != 1) {
        host_log("TEXT_CHECK FAIL: a combining accent is not just over the letter before it");
        return 1;
    }
    /* over a no-break space (a blank Unifont glyph) the accent goes where it would over a space, not under the line */
    memset(px, 0, sizeof px);
    menu_text(px, 32, 32, 2, 10, "\xC2\xA0\xCC\x81", 0xFFFFFFFFu, 1);
    for (i = 0, found = 0; i < 32 * 32; i++) {
        if (LIT(px[i])) {
            found = i / 32 == 8 ? (found | 1) : i / 32 > 8 ? 2 : found;
        }
    }
    if (found != 1) {
        host_log("TEXT_CHECK FAIL: a combining accent over a no-break space");
        return 1;
    }
    host_log("TEXT_CHECK PASS (UTF-8 read strictly and cut between characters; %u Unifont glyphs, upper case, "
             "widths, fitting, drawn on the base line)", (unsigned)unifont_count);
    return 0;
}

static const char* const labels[ACTIONS] = {
    "UP", "DOWN", "LEFT", "RIGHT", "LIGHT PUNCH", "HEAVY PUNCH", "ASSIST 1",
    "LIGHT KICK", "HEAVY KICK", "ASSIST 2", "START", "COIN",
    "DASH", "SUPER JUMP",
};

enum {
    ROW_EXTRAS = ACTIONS,
    ROW_DISPLAYS,
    ROW_FIGHT,
    ROW_DUMMY,
    ROW_RENDERER,
    ROW_PICTURE,
    ROW_SPRITES,
    ROW_HUD,
    ROW_ASPECT,
    ROW_TEX_FILTER,
    ROW_FILTER_TARGET,
    ROW_FILTER_SCALE,
    ROW_ANISO,
    ROW_SYSTEM,
    ROW_DEFAULTS,
    ROW_DONE,
    ROWS,
    /* upstream's rows (full screen, the sound's output, mode and volume, unlock all, the region, netplay, the test
       menu, a restart, exit): page 0 has no room for them, so page 5 (SYSTEM >) holds them, its row r being
       ROW_FULL + r; setting() takes these numbers */
    ROW_FULL = ROWS,
    ROW_OUTPUT,
    ROW_MODE,
    ROW_VOLUME,
    ROW_UNLOCK,
    ROW_REGION,
    ROW_HUD_LIFE,
    ROW_HUD_METER,
    ROW_HUD_CLOCK,
    ROW_SELECT_SCREEN,
    ROW_SELECT_THEME,
#ifdef MVC2_NETPLAY
    ROW_NETPLAY,
#endif
    ROW_TEST,
    ROW_RESTART,
    ROW_EXIT
};

/* page 5, SYSTEM: upstream's rows in their order, then BACK */
enum {
    SYS_ROW_FULL = 0,
    SYS_ROW_OUTPUT,
    SYS_ROW_MODE,
    SYS_ROW_VOLUME,
    SYS_ROW_UNLOCK,
    SYS_ROW_REGION,
    SYS_ROW_HUD_LIFE,
    SYS_ROW_HUD_METER,
    SYS_ROW_HUD_CLOCK,
    SYS_ROW_SELECT_SCREEN,
    SYS_ROW_SELECT_THEME,
#ifdef MVC2_NETPLAY
    SYS_ROW_NETPLAY,
#endif
    SYS_ROW_TEST,
    SYS_ROW_RESTART,
    SYS_ROW_EXIT,
    SYS_ROW_BACK,
    SYS_ROWS
};

enum {
    DUMMY_SUB_SCRIPTED = 0,
    DUMMY_SUB_RECORDINGS,
    DUMMY_SUB_CHARS,
    DUMMY_SUBPAGES
};

enum {
    DUMMY_A_SUBPAGE = 0,
    DUMMY_A_OPT0 = 1,
    DUMMY_A_DEFAULTS = DUMMY_A_OPT0 + TDUMMY_OPT_COUNT,
    DUMMY_A_BACK,
    DUMMY_A_ROWS
};

enum {
    DUMMY_B_SUBPAGE = 0,
    DUMMY_B_SLOT,
    DUMMY_B_REC,
    DUMMY_B_PLAY,
    DUMMY_B_CLEAR,
    DUMMY_B_MODE,
    DUMMY_B_TIMING,
    DUMMY_B_TRIGGER,
    DUMMY_B_WEIGHT,
    DUMMY_B_EXPORT,
    DUMMY_B_IMPORT,
    DUMMY_B_BACK,
    DUMMY_B_ROWS
};

enum {
    DUMMY_C_SUBPAGE = 0,
    DUMMY_C_SIDE,       /* the side whose point character the rows change; with no state to change, the line that says so */
    DUMMY_C_CS0,        /* then a row for each character state a team's character has (cs_count), then BACK */
    CS_KINDS = 11       /* the character states there are (MVC2_CS_RUBY_BUFF to MVC2_CS_MORRIGAN_MIRROR) */
};

enum {
    FIGHT_ROW_TAB = 0,
    FIGHT_ROW_GAUGE,
    FIGHT_ROW_LIMITLESS,
    FIGHT_ROW_MUSIC,
    FIGHT_ROW_DEFAULTS,
    FIGHT_ROW_BACK,
    FIGHT_ROWS
};

enum {
    DISP_ROW_BOXES = 0,
    DISP_ROW_METER,
    DISP_ROW_INPUTS,
    DISP_ROW_READOUTS,
    DISP_ROW_MOVELIST,
    DISP_ROW_DEFAULTS,
    DISP_ROW_BACK,
    DISP_ROWS
};

enum {
    EXTRA_ROW_DEFAULTS = INPUT_EXTRAS,
    EXTRA_ROW_BACK,
    EXTRA_ROWS
};

static int row_line(int a) {
    return 2 + a;
}

static const char* const pictures[] = { "exact", "fast", "lite+fast", "fast+half" };
enum { PICTURES = sizeof pictures / sizeof pictures[0] };

static const char* picture(void) {
    return config_get("render") != NULL ? config_get("render") : "exact";
}

/* the GPU's: its resolution and aa */
static const struct {
    const char *name, *resolution, *aa;
} gpu_pictures[] = {
    { "auto", "auto", "1" }, { "auto, aa 2x", "auto", "2" }, { "auto, aa 3x", "auto", "3" }, { "auto, aa 4x", "auto", "4" },
    { "1080p (2.25x)", "2.25", "1" }, { "1440p (3x)", "3", "1" }, { "4k (4.5x)", "4.5", "1" },
    { "2688 by 2016", "4.2", "1" }, { "the arcade's 640 by 480", "1", "1" },
};
enum { GPU_PICTURES = sizeof gpu_pictures / sizeof gpu_pictures[0] };

static int gpu_picture(void) {
    const char* r = config_get("resolution") != NULL ? config_get("resolution") : "auto";
    const char* a = config_get("aa") != NULL ? config_get("aa") : "1";
    int i;
    for (i = 0; i < GPU_PICTURES; i++) {
        if (strcmp(r, gpu_pictures[i].resolution) == 0 && strcmp(a, gpu_pictures[i].aa) == 0) {
            return i;
        }
    }
    return -1;
}

/* texel's choices take its grid too */
static const char* const sprite_modes[] = { "sharp", "texel", "texel, own grids", "smooth", "pixel", "arcade" };
enum { SPRITE_MODES = sizeof sprite_modes / sizeof sprite_modes[0], OBJECT_GRID = 2 };

static int sprites(void) {
    const char* s = config_get("sprites") != NULL ? config_get("sprites") : "sharp";
    const char* g = config_get("texel_grid");
    int i;
    for (i = 0; i < SPRITE_MODES; i++) {
        if (strcmp(s, sprite_modes[i]) == 0) {
            return i == 1 && g != NULL && strcmp(g, "object") == 0 ? OBJECT_GRID : i;
        }
    }
    return 0;
}

static void change_sprites(int way) {
    int now = (sprites() + way + SPRITE_MODES) % SPRITE_MODES;
    config_set("sprites", now == OBJECT_GRID ? "texel" : sprite_modes[now]);
    config_set("texel_grid", now == OBJECT_GRID ? "object" : "shared");
#ifdef MVC2_SDL3
    view_settings();
#endif
}

static const char* const hud_modes[] = { "arcade", "smooth", "sharp" };
enum { HUD_MODES = sizeof hud_modes / sizeof hud_modes[0] };

static const char* hud(void) {
    return config_get("hud") != NULL ? config_get("hud") : "arcade";
}

static void change_hud(int way) {
    int i, now = 0;
    for (i = 0; i < HUD_MODES; i++) {
        if (strcmp(hud(), hud_modes[i]) == 0) {
            now = i;
        }
    }
    config_set("hud", hud_modes[(now + way + HUD_MODES) % HUD_MODES]);
#ifdef MVC2_SDL3
    view_settings();
#endif
}

static void change_picture(int way) {
    int i, now = -1;
#ifdef MVC2_SDL3
    if (renderer_kind() != RENDERER_SOFT) {
        now = gpu_picture();
        now = now < 0 ? 0 : (now + way + GPU_PICTURES) % GPU_PICTURES;
        config_set("resolution", gpu_pictures[now].resolution);
        config_set("aa", gpu_pictures[now].aa);
        view_settings();
        return;
    }
#endif
    for (i = 0; i < PICTURES; i++) {
        if (strcmp(picture(), pictures[i]) == 0) {
            now = i;
        }
    }
    now = now < 0 ? 0 : (now + way + PICTURES) % PICTURES;
    config_set("render", pictures[now]);
    rd_quality(pictures[now]);
}

static const char* renderer_note;

/* GPU, GL and SOFT in turn (dir 1 or -1); the GPU falls to OpenGL and OpenGL to SOFT where they can't start */
static void change_renderer(int dir) {
#ifdef MVC2_SDL3
    int want = (renderer_kind() + (dir < 0 ? 1 : 2)) % 3;
    int now = renderer_set(want);
    config_set("renderer", now == RENDERER_SOFT ? "soft" : want == RENDERER_GL ? "gl" : "gpu");
    renderer_note = now == want           ? NULL
                    : now == RENDERER_GL  ? "NO VULKAN OR D3D12"
                    : want == RENDERER_GL ? "NO OPENGL"
                                          : "NO GPU OR OPENGL";
#else
    (void)dir;
    renderer_note = "THE SDL3 BUILD'S";
#endif
}

static const char* const aspect_modes[] = { "4:3", "16:9" };
enum { ASPECT_MODES = sizeof aspect_modes / sizeof aspect_modes[0] };

static const char* const tex_filter_modes[] = { "off", "bilinear", "cubic", "xbr", "nnedi3", "artcnn" };
enum { TEX_FILTER_MODES = sizeof tex_filter_modes / sizeof tex_filter_modes[0] };

static const char* const ftarget_modes[] = { "all", "sprites", "3d" };
enum { FTARGET_MODES = sizeof ftarget_modes / sizeof ftarget_modes[0] };

static const char* const fscale_modes[] = { "2", "4" };
enum { FSCALE_MODES = sizeof fscale_modes / sizeof fscale_modes[0] };

static const char* const aniso_modes[] = { "on", "off" };
enum { ANISO_MODES = sizeof aniso_modes / sizeof aniso_modes[0] };

static int find_mode(const char* key, const char* def, const char* const* list, int n) {
    const char* v = config_get(key);
    int i;
    if (v == NULL) {
        v = def;
    }
    for (i = 0; i < n; i++) {
        if (strcmp(v, list[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static void cycle_mode(const char* key, const char* def, const char* const* list, int n, int way) {
    int now = (find_mode(key, def, list, n) + way + n) % n;
    config_set(key, list[now]);
#ifdef MVC2_SDL3
    view_settings();
#endif
}

/* the sound's output (sdl_audio.c), at once, kept in mvc2.cfg as audio_device: the default, then each output SDL
   lists, by its name */
static const char* output(void) {
    const char* name = config_get("audio_device");
    return name != NULL && name[0] != 0 ? name : "default";
}

static void change_output(int way) {
    int n = sdl_audio_outputs(), i, now = -1;
    for (i = 0; i < n; i++) {
        if (strcmp(output(), sdl_audio_output(i)) == 0) {
            now = i;
        }
    }
    now = (now + 1 + way + n + 1) % (n + 1) - 1;    /* -1, the default */
    config_set("audio_device", sdl_audio_output(now));
    sdl_audio_use(output());
}

/* the sound's mode (sdl_audio.c), at once, kept in mvc2.cfg as audio_exclusive: exclusive (on) or
   shared (off, the default); Windows only */
static void change_mode(void) {
    if (sdl_audio_mode() >= 0) {
        config_set("audio_exclusive", sdl_audio_mode() == AUDIO_SHARED ? "on" : "off");
        sdl_audio_mode_changed();
    }
}

/* the sound's volume, at once, kept in mvc2.cfg as volume: 0 to 100 in steps of 5 */
static void change_volume(int way) {
    int v = (snd_volume() + 2) / 5 * 5 + way * 5;
    snd_save_volume(v);
}

/* unlock= as mvc2.cfg has it; the game takes it at its start */
static int unlock_saved(void) {
    const char* v = config_get("unlock");
    return v != NULL && strcmp(v, "all") == 0;
}

static int is_arcade(void) {
    return strstr(game_title(), "Dreamcast") == NULL;
}

static int unlock_waiting(void) {
    return unlock_saved() != (host_unlock != 0);
}

/* region= as mvc2.cfg has it against the board's now (the Dreamcast's disc is always the USA's) */
static int region_waiting(void) {
    return is_arcade() && config_region() != host_country;
}

/* page 5's rows that can't be chosen now: the test menu and the region are the arcade's */
static int sys_row_off(int r) {
    return (r == SYS_ROW_TEST || r == SYS_ROW_REGION) && !is_arcade();
}

static const char* setting(int a, char* buf, size_t size) {
    size_t i;
    if (a == ROW_RENDERER) {
        static const char* const kinds[] = { "SOFT", "GL", "GPU" };
        snprintf(buf, size, "%s%s%s", kinds[renderer_kind()], renderer_note != NULL ? "  " : "",
                 renderer_note != NULL ? renderer_note : "");
    } else if (a == ROW_SPRITES) {
        snprintf(buf, size, "%s%s", sprite_modes[sprites()], renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_HUD) {
        snprintf(buf, size, "%s%s", hud(), renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_ASPECT) {
        snprintf(buf, size, "%s%s", aspect_modes[find_mode("aspect", "4:3", aspect_modes, ASPECT_MODES)],
                 renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_TEX_FILTER) {
        snprintf(buf, size, "%s%s", tex_filter_modes[find_mode("tex_filter", "off", tex_filter_modes, TEX_FILTER_MODES)],
                 renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_FILTER_TARGET) {
        snprintf(buf, size, "%s%s", ftarget_modes[find_mode("filter_target", "all", ftarget_modes, FTARGET_MODES)],
                 renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_FILTER_SCALE) {
        snprintf(buf, size, "%sx%s", fscale_modes[find_mode("filter_scale", "2", fscale_modes, FSCALE_MODES)],
                 renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a == ROW_ANISO) {
        snprintf(buf, size, "%s%s", aniso_modes[find_mode("aniso", "on", aniso_modes, ANISO_MODES)],
                 renderer_gpu() ? "" : "  (GPU ONLY)");
    } else if (a >= ROW_HUD_LIFE && a <= ROW_HUD_CLOCK) {
        int style = find_mode(fight_hud_keys[a - ROW_HUD_LIFE], "chrome", fight_hud_modes, HUD_STYLE_COUNT);
        snprintf(buf, size, "%s", fight_hud_labels[style]);
    } else if (a == ROW_SELECT_SCREEN) {
        snprintf(buf, size, "%s",
                 select_screen_labels[find_mode("select_screen", "classic", select_screen_modes, SELECT_SCREEN_MODES)]);
    } else if (a == ROW_SELECT_THEME) {
        snprintf(buf, size, "%s",
                 select_theme_labels[find_mode("select_theme", "auto", select_theme_modes, SELECT_THEME_MODES)]);
    } else if (a == ROW_FULL) {
        static const char* const kinds[] = { "OFF", "DESKTOP", "EXCLUSIVE" };
        snprintf(buf, size, "%s", kinds[fullscreen_kind()]);
    } else if (a == ROW_OUTPUT) {
        /* N/A: not there or didn't open, the default playing; cut to the screen's width */
        size_t fit = (size_t)((dst_w - LEFT - LEFT / 2) / CW - 15 - 4);
        snprintf(buf, size, "%s%s", sdl_audio_on_default() ? "N/A: " : "", output());
        if (fit >= 3 && fit < size && strlen(buf) > fit) {
            strcpy(buf + fit - 2, "..");
        }
        return buf;
    } else if (a == ROW_MODE) {
        static const char* const modes[] = { "SHARED", "EXCLUSIVE", "SHARED (EXCLUSIVE REFUSED)" };
        snprintf(buf, size, "%s", sdl_audio_mode() >= 0 ? modes[sdl_audio_mode()] : "SHARED  (WINDOWS ONLY)");
    } else if (a == ROW_VOLUME) {
        snprintf(buf, size, "%d%s", snd_volume(), snd_volume() == 0 ? "  (OFF)" : "");
    } else if (a == ROW_UNLOCK) {
        snprintf(buf, size, "%s", unlock_saved() ? "ON" : "OFF");
    } else if (a == ROW_REGION) {
        snprintf(buf, size, "%s", region_name(config_region()));
    } else if (renderer_kind() != RENDERER_SOFT) {
        /* OpenGL: the resolution, not the aa */
        int i = gpu_picture(), w = 0, h = 0;
        int aa_off = renderer_kind() == RENDERER_GL && i >= 0 && strcmp(gpu_pictures[i].aa, "1") != 0;
#ifdef MVC2_SDL3
        view_drawn(&w, &h);
#endif
        snprintf(buf, size, "%s: %d by %d%s", i >= 0 ? gpu_pictures[i].name : "mvc2.cfg's", w, h,
                 aa_off ? "  (AA GPU ONLY)" : "");
    } else {
        snprintf(buf, size, "%s", picture());
    }
    for (i = 0; buf[i] != 0; i++) {
        buf[i] = buf[i] >= 'a' && buf[i] <= 'z' ? buf[i] - 'a' + 'A' : buf[i];
    }
    return buf;
}

static int open_, page, player, row, waiting;
static int ask;             /* MENU_ASK_*, for main_sdl.c */
static int dummy_subpage, dummy_char_side;
static char dummy_msg[64];
static int nav_axis[2];     /* so a push moves once */

static const char* const dummy_sub_labels[DUMMY_SUBPAGES] = {
    "SCRIPTED (1/3)", "RECORDINGS (2/3)", "CHARACTERS (3/3)"
};

static const char* const dummy_cs_labels[CS_KINDS] = {
    "RUBY BUFF",
    "SENTINEL UNFLY",
    "ROGUE BUFF",
    "STRIDER OUROBOROS",
    "WOLVERINE CHARGE",
    "JUGGERNAUT POWERUP",
    "S.SAMURAI INSTALL",
    "ZANGIEF MECH",
    "COLOSSUS ARMOR",
    "SPIRAL INSTALL",
    "MORRIGAN MIRROR"
};

static const int rogue_presets[8] = { 0, 1, 2, 3, 4, 7, 8, 9 };

/* the character states a team has the character of (training_dummy_char_state_eligible): how many, and the kind
   (MVC2_CS_*) of the i-th, in order; 0 past the last */
static int cs_count(void) {
    int k, n = 0;
    for (k = 1; k <= CS_KINDS; k++) {
        n += training_dummy_char_state_eligible(k) != 0;
    }
    return n;
}

static int cs_kind_at(int i) {
    int k, n = 0;
    for (k = 1; k <= CS_KINDS; k++) {
        if (training_dummy_char_state_eligible(k) && n++ == i) {
            return k;
        }
    }
    return 0;
}

/* the row of BACK on page 3's characters subpage */
static int dummy_c_back(void) {
    return DUMMY_C_CS0 + cs_count();
}

static const char* char_state_value_label(int kind, int a) {
    static char buf[24];
    switch (kind) {
    case MVC2_CS_RUBY_BUFF:
        switch (a) {
        case 0: return "OFF";
        case 1: return "ATK UP";
        case 2: return "DEF UP";
        case 3: return "SPD UP";
        case 4: return "ARMOR";
        default: break;
        }
        break;
    case MVC2_CS_ROGUE_BUFF:
        switch (a) {
        case 0: return "OFF";
        case 1: return "ATK";
        case 2: return "DEF";
        case 3: return "SPD";
        case 4: return "ARMOR";
        case 5: return "HEAL";
        case 6: return "METER";
        case 7: return "H.ARMOR";
        case 8: return "S.ARMOR";
        case 9: return "ALL UP";
        default: break;
        }
        break;
    case MVC2_CS_SILVER_SAMURAI_INSTALL:
        switch (a) {
        case 0: return "OFF";
        case 1: return "FIRE";
        case 2: return "ICE";
        case 3: return "THUNDER";
        default: break;
        }
        break;
    case MVC2_CS_SPIRAL_INSTALL:
        switch (a) {
        case 0: return "OFF";
        case 1: return "POWER";
        case 2: return "SPEED";
        case 3: return "MAXSPEED";
        default: break;
        }
        break;
    default:
        return a ? "ON" : "OFF";
    }
    snprintf(buf, sizeof buf, "MODE %d", a);
    return buf;
}

/* the game's training menu's page (menu_game_*): its tabs, chosen on its row 0. MENU is the menu itself, DISPLAYS
   F1's page 2, FIGHT the rules (F1's page 4 and the game's own settings), the three after it page 3's subpages, and
   KEYBINDS the training hotkeys, read only */
enum {
    GAME_TAB_MENU = 0, GAME_TAB_DISPLAYS, GAME_TAB_FIGHT, GAME_TAB_DUMMY0,
    GAME_TAB_KEYS = GAME_TAB_DUMMY0 + DUMMY_SUBPAGES, GAME_TABS
};

static const char* const game_tab_labels[GAME_TABS] = {
    "MENU", "TRAINING DISPLAYS", "FIGHT", "DUMMY: SCRIPTED", "DUMMY: RECORDINGS", "DUMMY: CHARACTERS", "KEYBINDS"
};

static void draw_game_tab_row(int tab, int on) {
    char line[64];
    snprintf(line, sizeof line, "< %s >", game_tab_labels[tab]);
    draw_text(0, row_line(0), "PAGE", on ? YELLOW : WHITE);
    draw_text(20, row_line(0), line, on ? YELLOW : WHITE);
}

static void draw_fight_rows(int row, int game) {
    static const char* const labels[] = { "GAUGE", "LIMITLESS C-TAGS", "MUSIC", "SET TO DEFAULT", "BACK" };
    static const char* const gauges[] = { "NORMAL", "REFILL", "INFINITE" };
    int r;
    char line[32];

    draw_text(0, 0, "TRAINING OPTIONS", WHITE);
    if (game) {
        draw_game_tab_row(GAME_TAB_FIGHT, row == FIGHT_ROW_TAB);
    } else {
        draw_text(0, row_line(FIGHT_ROW_TAB), "FIGHT", WHITE);
    }
    for (r = FIGHT_ROW_GAUGE; r < FIGHT_ROWS; r++) {
        uint32_t color = row == r ? YELLOW : WHITE;
        draw_text(0, row_line(r), labels[r - FIGHT_ROW_GAUGE], color);
        if (r == FIGHT_ROW_GAUGE || r == FIGHT_ROW_LIMITLESS || r == FIGHT_ROW_MUSIC) {
            const char* value = r == FIGHT_ROW_GAUGE ? gauges[training_fight_gauge()] :
                                r == FIGHT_ROW_MUSIC ? training_jukebox_label(training_jukebox_get()) :
                                (training_fight_limitless() ? "ON" : "OFF");
            snprintf(line, sizeof line, "< %s >", value);
            draw_text(20, row_line(r), line, color);
        }
    }
}

/* page 3's subpage, with that row chosen; game: drawn for the game's training menu (its row 0 is the tab row
   and its keys are the pad's) */
static void draw_dummy_rows(int dummy_subpage, int row, int game) {
    char line[128];
    int i, rows;

    draw_text(0, 0, game ? "TRAINING OPTIONS" : "TRAINING DUMMY", WHITE);
    draw_text(20, 0, game ? "(ALSO IN F1)" : "L1/R1 OR SUBPAGE TO SWITCH", GREY);

    if (dummy_msg[0] != 0) {
        draw_text(0, 1, dummy_msg, YELLOW);
    } else if (dummy_subpage == DUMMY_SUB_SCRIPTED) {
        draw_text(0, 1, "SCRIPTED P2 CONTROLLER (TRAINING FIGHT)", GREY);
    } else if (dummy_subpage == DUMMY_SUB_RECORDINGS) {
        draw_text(0, 1, "CTRL+R REC  CTRL+P PLAY  CTRL+[/] SLOT", GREY);
    } else {
        draw_text(0, 1, "LIVE FIGHT: POINT CHARACTER STATES", GREY);
    }

    if (game) {
        draw_game_tab_row(GAME_TAB_DUMMY0 + dummy_subpage, row == 0);
    } else {
        snprintf(line, sizeof line, "< %s >", dummy_sub_labels[dummy_subpage]);
        draw_text(0, row_line(0), "SUBPAGE", row == 0 ? YELLOW : WHITE);
        draw_text(20, row_line(0), line, row == 0 ? YELLOW : WHITE);
    }

    if (dummy_subpage == DUMMY_SUB_SCRIPTED) {
        for (i = 0; i < TDUMMY_OPT_COUNT; i++) {
            int r = DUMMY_A_OPT0 + i;
            TDummyOpt opt = (TDummyOpt)i;
            int indent = opt >= TDUMMY_OPT_CT_PARTNER && opt <= TDUMMY_OPT_CT_DELAY;
            uint32_t col = !training_dummy_opt_enabled(opt) ? GREY : (row == r ? YELLOW : WHITE);
            draw_text(indent ? 2 : 0, row_line(r), training_dummy_opt_name(opt), col);
            snprintf(line, sizeof line, "< %s >",
                     training_dummy_opt_value_label((TDummyOpt)i, training_dummy_get_opt((TDummyOpt)i)));
            draw_text(20, row_line(r), line, col);
        }
        draw_text(0, row_line(DUMMY_A_DEFAULTS), "SET TO DEFAULT", row == DUMMY_A_DEFAULTS ? YELLOW : WHITE);
        draw_text(0, row_line(DUMMY_A_BACK), "BACK", row == DUMMY_A_BACK ? YELLOW : WHITE);
        rows = DUMMY_A_ROWS;
    } else if (dummy_subpage == DUMMY_SUB_RECORDINGS) {
        int slot = tdrec_cfg.active_slot;
        int frames = training_dummy_rec_slot_frames(slot);
        TDRecState st = training_dummy_rec_state();
        int pslot = training_dummy_rec_playing_slot();
        int pend = training_dummy_rec_trigger_pending();
        char stbuf[48];

        if (st == TDREC_RECORDING && pslot == slot) {
            snprintf(stbuf, sizeof stbuf, "%dF [REC]", frames);
        } else if (st == TDREC_PLAYING && pslot == slot) {
            snprintf(stbuf, sizeof stbuf, "%d/%d [PLAY]", training_dummy_rec_cursor(), training_dummy_rec_play_len());
        } else if (pend) {
            snprintf(stbuf, sizeof stbuf, "%dF [TRIG]", frames);
        } else if (frames > 0) {
            snprintf(stbuf, sizeof stbuf, "%d FRAMES", frames);
        } else {
            snprintf(stbuf, sizeof stbuf, "EMPTY");
        }

        draw_text(0, row_line(DUMMY_B_SLOT), "ACTIVE SLOT", row == DUMMY_B_SLOT ? YELLOW : WHITE);
        snprintf(line, sizeof line, "< %s >", training_dummy_rec_slot_label(slot));
        draw_text(20, row_line(DUMMY_B_SLOT), line, row == DUMMY_B_SLOT ? YELLOW : WHITE);
        draw_text(32, row_line(DUMMY_B_SLOT), stbuf, st != TDREC_IDLE || pend ? YELLOW : GREY);

        draw_text(0, row_line(DUMMY_B_REC), st == TDREC_RECORDING ? "STOP REC" : "RECORD",
                  row == DUMMY_B_REC ? YELLOW : WHITE);
        draw_text(20, row_line(DUMMY_B_REC), st == TDREC_RECORDING ? "[REC ACTIVE]" : "[CTRL+R]",
                  st == TDREC_RECORDING ? YELLOW : GREY);

        draw_text(0, row_line(DUMMY_B_PLAY), st == TDREC_PLAYING ? "STOP PLAY" : "PLAY",
                  row == DUMMY_B_PLAY ? YELLOW : WHITE);
        draw_text(20, row_line(DUMMY_B_PLAY), st == TDREC_PLAYING ? "[PLAY ACTIVE]" : "[CTRL+P]",
                  st == TDREC_PLAYING ? YELLOW : GREY);

        draw_text(0, row_line(DUMMY_B_CLEAR), "CLEAR SLOT", row == DUMMY_B_CLEAR ? YELLOW : WHITE);

        draw_text(0, row_line(DUMMY_B_MODE), "PLAY MODE", row == DUMMY_B_MODE ? YELLOW : WHITE);
        snprintf(line, sizeof line, "< %s >",
                 training_dummy_rec_opt_value_label(TDREC_OPT_MODE, training_dummy_rec_get_opt(TDREC_OPT_MODE)));
        draw_text(20, row_line(DUMMY_B_MODE), line, row == DUMMY_B_MODE ? YELLOW : WHITE);

        draw_text(0, row_line(DUMMY_B_TIMING), "TIMING", row == DUMMY_B_TIMING ? YELLOW : WHITE);
        snprintf(line, sizeof line, "< %s >",
                 training_dummy_rec_opt_value_label(TDREC_OPT_TIMING, training_dummy_rec_get_opt(TDREC_OPT_TIMING)));
        draw_text(20, row_line(DUMMY_B_TIMING), line, row == DUMMY_B_TIMING ? YELLOW : WHITE);

        draw_text(0, row_line(DUMMY_B_TRIGGER), "TRIGGER", row == DUMMY_B_TRIGGER ? YELLOW : WHITE);
        snprintf(line, sizeof line, "< %s >",
                 training_dummy_rec_opt_value_label(TDREC_OPT_TRIGGER, training_dummy_rec_get_opt(TDREC_OPT_TRIGGER)));
        draw_text(20, row_line(DUMMY_B_TRIGGER), line, row == DUMMY_B_TRIGGER ? YELLOW : WHITE);

        draw_text(0, row_line(DUMMY_B_WEIGHT), "SLOT WEIGHT", row == DUMMY_B_WEIGHT ? YELLOW : WHITE);
        snprintf(line, sizeof line, "< %d >", training_dummy_rec_get_weight(slot));
        draw_text(20, row_line(DUMMY_B_WEIGHT), line, row == DUMMY_B_WEIGHT ? YELLOW : WHITE);

        draw_text(0, row_line(DUMMY_B_EXPORT), "EXPORT (.MVC2D)", row == DUMMY_B_EXPORT ? YELLOW : WHITE);
        snprintf(line, sizeof line, "RECORDINGS/SLOT_%d.MVC2D", slot + 1);
        draw_text(20, row_line(DUMMY_B_EXPORT), line, GREY);

        draw_text(0, row_line(DUMMY_B_IMPORT), "IMPORT (.MVC2D)", row == DUMMY_B_IMPORT ? YELLOW : WHITE);
        draw_text(20, row_line(DUMMY_B_IMPORT), line, GREY);

        draw_text(0, row_line(DUMMY_B_BACK), "BACK", row == DUMMY_B_BACK ? YELLOW : WHITE);
        rows = DUMMY_B_ROWS;
    } else {
        int n = cs_count();
        if (n == 0) {
            draw_text(0, row_line(DUMMY_C_SIDE), "NO CHARACTER WITH A STATE ON EITHER TEAM", GREY);
        } else {
            draw_text(0, row_line(DUMMY_C_SIDE), "TARGET SIDE", row == DUMMY_C_SIDE ? YELLOW : WHITE);
            draw_text(23, row_line(DUMMY_C_SIDE), dummy_char_side == 0 ? "< P1 >" : "< P2 >",
                      row == DUMMY_C_SIDE ? YELLOW : WHITE);
        }
        for (i = 0; i < n; i++) {
            int kind = cs_kind_at(i);
            int r = DUMMY_C_CS0 + i;
            int a = 0, b = 0;
            int avail = training_dummy_query_char_state(dummy_char_side, kind, &a, &b);
            uint32_t col = row == r ? YELLOW : WHITE;
            draw_text(0, row_line(r), dummy_cs_labels[kind - 1], col);
            if (!avail) {
                draw_text(23, row_line(r), "[N/A]", row == r ? YELLOW : GREY);
            } else {
                snprintf(line, sizeof line, "< %s >", char_state_value_label(kind, a));
                draw_text(23, row_line(r), line, col);
            }
        }
        draw_text(0, row_line(DUMMY_C_CS0 + n), "BACK", row == DUMMY_C_CS0 + n ? YELLOW : WHITE);
        rows = DUMMY_C_CS0 + n + 1;
    }

    if (game) {
        draw_text(0, row_line(rows) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE", GREY);
        draw_text(0, row_line(rows) + 2, "LK SELECT   HK BACK", GREY);
        return;
    }
    draw_text(0, row_line(rows) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT/ENTER CHANGE", GREY);
    draw_text(0, row_line(rows) + 2, "DEL/X RESET   L1/R1 SUBPAGE   ESC/B BACK", GREY);
}

static void draw_dummy_page(void) {
    draw_dummy_rows(dummy_subpage, row, 0);
}

/* page 2 with row sel chosen (-1: the game's tab row); game: drawn for the game's training menu, a line lower */
static void draw_displays_rows(int sel, int game) {
    static const char* const hints[TD_COUNT] = {
        "F12 / CTRL+1", "CTRL+2", "CTRL+3", "CTRL+4"
    };
    int a, off = game ? 1 : 0;
    draw_text(0, 0, game ? "TRAINING OPTIONS" : "TRAINING DISPLAYS", WHITE);
    if (game) {
        draw_text(20, 0, "(ALSO IN F1)", GREY);
        draw_game_tab_row(GAME_TAB_DISPLAYS, sel < 0);
    }
    draw_text(0, 1, "WORK IN TRAINING MODE AND REPLAYS", GREY);
    for (a = 0; a < TD_COUNT; a++) {
        uint32_t color = a == sel ? YELLOW : WHITE;
        int on = training_displays_get((TD_FLAG)a);
        draw_text(0, row_line(a + off), training_displays_label((TD_FLAG)a), color);
        draw_text(20, row_line(a + off), on ? "< ON  >" : "< OFF >", color);
        draw_text(30, row_line(a + off), hints[a], GREY);
    }
    {
        uint32_t color = sel == DISP_ROW_MOVELIST ? YELLOW : WHITE;
        draw_text(0, row_line(DISP_ROW_MOVELIST + off), "MOVELIST", color);
        draw_text(20, row_line(DISP_ROW_MOVELIST + off), training_movelist_is_open() ? "< ON  >" : "< OFF >", color);
        draw_text(30, row_line(DISP_ROW_MOVELIST + off), "CTRL+5 / CTRL+M", GREY);
    }
    draw_text(0, row_line(DISP_ROW_DEFAULTS + off), "SET TO DEFAULT", sel == DISP_ROW_DEFAULTS ? YELLOW : WHITE);
    draw_text(0, row_line(DISP_ROW_BACK + off), "BACK", sel == DISP_ROW_BACK ? YELLOW : WHITE);
    if (game) {
        draw_text(0, row_line(DISP_ROWS + off) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE", GREY);
        draw_text(0, row_line(DISP_ROWS + off) + 2, "LK SELECT   HK BACK", GREY);
        return;
    }
    draw_text(0, row_line(DISP_ROWS) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT/ENTER TOGGLE", GREY);
    draw_text(0, row_line(DISP_ROWS) + 2, "DEL/X OFF   ESC/B BACK", GREY);
}

int menu_active(void) {
    return open_;
}

#ifdef MVC2_NETPLAY
void menu_open_join(const char* code) {
    open_ = 1, page = 5, player = 0, row = SYS_ROW_NETPLAY, waiting = 0;   /* its menu's ESC comes back here */
    netmenu_open_code(code);
}
#endif

/* a controller's buttons by their usual letters */
static const char* shown(const BINDING* b, char* buf, size_t size) {
    static const char* const buttons[SDL_GAMEPAD_BUTTON_COUNT] = {
        "A", "B", "X", "Y", "BACK", "GUIDE", "START", "L STICK", "R STICK", "LB", "RB",
        "D-UP", "D-DOWN", "D-LEFT", "D-RIGHT",
    };
    static const char* const axes[SDL_GAMEPAD_AXIS_COUNT][2] = {
        { "STICK LEFT", "STICK RIGHT" }, { "STICK UP", "STICK DOWN" },
        { "R STICK LEFT", "R STICK RIGHT" }, { "R STICK UP", "R STICK DOWN" }, { "LT", "LT" }, { "RT", "RT" },
    };
    if (b->type == BIND_KEY) {
        snprintf(buf, size, "%s", SDL_GetScancodeName(b->code));
    } else if (b->type == BIND_BUTTON && b->code < SDL_GAMEPAD_BUTTON_COUNT && buttons[b->code] != NULL) {
        snprintf(buf, size, "PAD %s", buttons[b->code]);
    } else if (b->type == BIND_AXIS && b->code < SDL_GAMEPAD_AXIS_COUNT) {
        snprintf(buf, size, "PAD %s", axes[b->code][b->dir > 0]);
    } else {
        binding_name(b, buf, size);
    }
    return buf;
}

static void draw_bindings_line(int col, int line_num, const BINDING row_bindings[MAX_BINDINGS], uint32_t color) {
    char line[200], one[60];
    int i, n = 0;
    line[0] = 0;
    for (i = 0; i < MAX_BINDINGS && row_bindings[i].type != BIND_NONE; i++) {
        n += snprintf(line + n, sizeof line - n, "%s%s", i > 0 ? ", " : "",
                      shown(&row_bindings[i], one, sizeof one));
    }
    draw_text(col, line_num, n > 0 ? line : "-", color);
}

/* page 5: upstream's rows (full screen, the sound's output, mode and volume, unlock all, the region, netplay, the
   test menu, a restart, exit), with upstream's labels */
static void draw_system_page(void) {
    static const char* const names[SYS_ROW_BACK] = {
        "FULL SCREEN", "SOUND OUTPUT", "SOUND MODE", "SOUND VOLUME", "UNLOCK ALL*", "REGION*",
        "LIFE BARS", "HYPER METER", "CLOCK", "SELECT SCREEN", "SELECT THEME",
#ifdef MVC2_NETPLAY
        "NETPLAY",
#endif
        "TEST MENU", "RESTART THE GAME", "EXIT THE GAME",
    };
    char line[200], one[60];
    int r;
    draw_text(0, 0, "SYSTEM", WHITE);
    for (r = 0; r < SYS_ROWS; r++) {
        uint32_t color = sys_row_off(r) ? GREY : r == row ? YELLOW : WHITE;
        if (r == SYS_ROW_BACK) {
            draw_text(0, row_line(r), "BACK", color);
            continue;
        }
        draw_text(0, row_line(r),
                  r == SYS_ROW_RESTART && (unlock_waiting() || region_waiting()) ? "RESTART TO TAKE THE CHANGES" : names[r],
                  color);
        if (r == SYS_ROW_REGION && sys_row_off(r)) {
            draw_text(15, row_line(r), "USA  (ARCADE ONLY)", color);
        } else if (r <= SYS_ROW_SELECT_THEME) {     /* the ones with a value */
            snprintf(line, sizeof line, "< %s >%s", setting(ROWS + r, one, sizeof one),
                     (r == SYS_ROW_UNLOCK && unlock_waiting()) || (r == SYS_ROW_REGION && region_waiting()) ? "  (NEW)" : "");
            draw_text(15, row_line(r), line, color);
        } else if (r == SYS_ROW_TEST) {
            draw_text(15, row_line(r), sys_row_off(r) ? "F2  (ARCADE ONLY)" : "F2", color);
        }
    }
    draw_text(0, row_line(SYS_ROWS), "* NEEDS A RESTART", GREY);
    draw_text(0, row_line(SYS_ROWS) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE   ENTER/A SET", GREY);
    draw_text(0, row_line(SYS_ROWS) + 2, "ESC/B BACK   DEL/X RESET VOLUME, HUD OR SELECT", GREY);
    if (row == SYS_ROW_SELECT_SCREEN) {
        draw_text(0, row_line(SYS_ROWS) + 3, "SHOWS AT THE NEXT SELECT; ONLINE, NEXT SESSION", GREY);
    }
}
void menu_draw(uint32_t* frame, int w, int h) {
    char line[200], one[60];
    SDL_Gamepad* pad = input_pad(player);
    int i, a;
    dst = frame, dst_w = w, dst_h = h;
#ifdef MVC2_NETPLAY
    if (netmenu_active()) {
        netmenu_draw(frame, w, h);
        return;
    }
#endif
    for (i = 0; i < w * h; i++) {
        frame[i] = 0xFF000000u | ((frame[i] >> 2) & 0x3F3F3Fu);
    }
    if (page == 5) {
        draw_system_page();
        return;
    }
    if (page == 4) {
        draw_fight_rows(row, 0);
        return;
    }
    if (page == 3) {
        draw_dummy_page();
        return;
    }
    if (page == 2) {
        draw_displays_rows(row, 0);
        return;
    }
    if (page == 1) {
        snprintf(line, sizeof line, "EXTRA BUTTONS   PLAYER %d", player + 1);
        draw_text(0, 0, line, WHITE);
        draw_text(0, 1, pad != NULL ? SDL_GetGamepadName(pad) : "NO CONTROLLER", GREY);
        for (a = 0; a < INPUT_EXTRAS; a++) {
            uint32_t color = a == row ? YELLOW : WHITE;
            int act_idx = extra_action[player][a];
            if (act_idx < 0 || act_idx >= XA_COUNT) {
                act_idx = XA_NONE;
            }
            draw_text(0, row_line(a), extra_slot_labels[a], color);
            snprintf(line, sizeof line, "< %s >", extra_actions[act_idx].label);
            draw_text(8, row_line(a), line, color);
            if (waiting && a == row) {
                draw_text(24, row_line(a), "PRESS A KEY/BUTTON (ESC)", YELLOW);
            } else {
                draw_bindings_line(24, row_line(a), extra_bindings[player][a], color);
            }
        }
        draw_text(0, row_line(EXTRA_ROW_DEFAULTS), "SET TO DEFAULT", row == EXTRA_ROW_DEFAULTS ? YELLOW : WHITE);
        draw_text(0, row_line(EXTRA_ROW_BACK), "BACK", row == EXTRA_ROW_BACK ? YELLOW : WHITE);
        draw_text(0, row_line(EXTRA_ROWS) + 1, "UP/DOWN CHOOSE   LEFT/RIGHT ACTION", GREY);
        draw_text(0, row_line(EXTRA_ROWS) + 2, "ENTER/A SET   DEL/X DEFAULT   ESC/B BACK", GREY);
        return;
    }
    snprintf(line, sizeof line, "CONTROLS     < PLAYER %d >", player + 1);
    draw_text(0, 0, line, WHITE);
    draw_text(0, 1, pad != NULL ? SDL_GetGamepadName(pad) : "NO CONTROLLER", GREY);
    for (a = 0; a < ROWS; a++) {
        uint32_t color = a == row ? YELLOW : WHITE;
        if (a == ROW_EXTRAS) {
            draw_text(0, row_line(a), "EXTRA BUTTONS >", color);
            continue;
        }
        if (a == ROW_DISPLAYS) {
            draw_text(0, row_line(a), "TRAINING DISPLAYS >", color);
            continue;
        }
        if (a == ROW_FIGHT) {
            draw_text(0, row_line(a), "FIGHT >", color);
            continue;
        }
        if (a == ROW_DUMMY) {
            draw_text(0, row_line(a), "TRAINING DUMMY >", color);
            continue;
        }
        if (a == ROW_SYSTEM) {
            draw_text(0, row_line(a), "SYSTEM >", color);
            continue;
        }
        if (a == ROW_DEFAULTS) {
            draw_text(0, row_line(a), "SET TO DEFAULT", color);
            continue;
        }
        if (a == ROW_DONE) {
            draw_text(0, row_line(a), "DONE", color);
            continue;
        }
        if (a >= ROW_RENDERER && a <= ROW_ANISO) {
            static const char* const opt_names[] = {
                "RENDERER", "PICTURE", "SPRITES", "HUD",
                "ASPECT", "TEX FILTER", "FILTER TARGET", "FILTER SCALE", "3D ANISO"
            };
            draw_text(0, row_line(a), opt_names[a - ROW_RENDERER], color);
            snprintf(line, sizeof line, "< %s >", setting(a, one, sizeof one));
            draw_text(15, row_line(a), line, color);
            continue;
        }
        draw_text(0, row_line(a), labels[a], color);
        if (waiting && a == row) {
            draw_text(15, row_line(a), "PRESS A KEY OR BUTTON (ESC: NO CHANGE)", YELLOW);
            continue;
        }
        draw_bindings_line(15, row_line(a), bindings[player][a], color);
    }
    draw_text(0, row_line(ROWS), "UP/DOWN CHOOSE   LEFT/RIGHT CHANGE   ENTER/A SET", GREY);
    draw_text(0, row_line(ROWS) + 1, "ESC/B DONE   DEL/X DEFAULT   F4 NETPLAY   F8 HUD", GREY);
}

static void close_menu(void) {
    open_ = 0;
    page = 0;
    waiting = 0;
    dummy_msg[0] = 0;
    input_save(0);
    input_save(1);
}

int menu_take_ask(void) {
    int a = ask;
    ask = MENU_ASK_NONE;
    return a;
}

static void take(const BINDING* b) {
    if (page == 1) {
        input_extra_set(player, row, b);
    } else {
        input_set(player, row, b);
    }
    waiting = 0;
}

static int dummy_sub_rows(int sub) {
    if (sub == DUMMY_SUB_CHARS) {
        return dummy_c_back() + 1;
    }
    if (sub == DUMMY_SUB_RECORDINGS) {
        return DUMMY_B_ROWS;
    }
    return DUMMY_A_ROWS;
}

static void switch_dummy_subpage(int delta) {
    dummy_subpage = (dummy_subpage + delta + DUMMY_SUBPAGES) % DUMMY_SUBPAGES;
    row = 0;
    dummy_msg[0] = 0;
}

static int dummy_row_act(int dummy_subpage, int row, int left, int right, int enter, int reset);

static void act_dummy(int up, int down, int left, int right, int enter, int reset, int back) {
    int rows = dummy_sub_rows(dummy_subpage);
    int delta = left ? -1 : 1;

    if (up) {
        row = (row + rows - 1) % rows;
        return;
    }
    if (down) {
        row = (row + 1) % rows;
        return;
    }
    if (back) {
        page = 0;
        row = ROW_DUMMY;
        dummy_msg[0] = 0;
        return;
    }
    if (row == 0 && (left || right || enter)) {
        switch_dummy_subpage(delta);
        return;
    }
    if (dummy_row_act(dummy_subpage, row, left, right, enter, reset)) {
        page = 0;
        row = ROW_DUMMY;
        dummy_msg[0] = 0;
    }
}

/* a row of page 3's subpage other than its row 0, for F1 and the game's training menu alike (menu_game_act);
   1 when it was the BACK row's enter */
static int dummy_row_act(int dummy_subpage, int row, int left, int right, int enter, int reset) {
    int delta = left ? -1 : 1;

    if (dummy_subpage == DUMMY_SUB_SCRIPTED) {
        if (row >= DUMMY_A_OPT0 && row < DUMMY_A_DEFAULTS) {
            TDummyOpt opt = (TDummyOpt)(row - DUMMY_A_OPT0);
            if (!training_dummy_opt_enabled(opt)) {
                return 0;
            }
            if (left || right || enter) {
                training_dummy_cycle_opt(opt, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_set_opt(opt, 0);
                snprintf(dummy_msg, sizeof dummy_msg, "%s RESET", training_dummy_opt_name(opt));
            }
        } else if (enter && row == DUMMY_A_DEFAULTS) {
            int i;
            for (i = 0; i < TDUMMY_OPT_COUNT; i++) {
                training_dummy_set_opt((TDummyOpt)i, 0);
            }
            snprintf(dummy_msg, sizeof dummy_msg, "SCRIPTED DUMMY DEFAULTS RESTORED");
        } else if (enter && row == DUMMY_A_BACK) {
            return 1;
        }
        return 0;
    }

    if (dummy_subpage == DUMMY_SUB_RECORDINGS) {
        int slot = tdrec_cfg.active_slot;
        if (row == DUMMY_B_SLOT) {
            if (left || right || enter) {
                training_dummy_rec_cycle_opt(TDREC_OPT_SLOT, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_rec_slot_clear(slot);
                snprintf(dummy_msg, sizeof dummy_msg, "CLEARED SLOT %d", slot + 1);
            }
        } else if (enter && row == DUMMY_B_REC) {
            TDRecState was = training_dummy_rec_state();
            TDRecState now = (TDRecState)training_dummy_rec_toggle_record();
            if (now == TDREC_RECORDING) {
                snprintf(dummy_msg, sizeof dummy_msg, "RECORDING SLOT %d (F1/ESC TO RESUME)", slot + 1);
            } else if (was == TDREC_RECORDING) {
                snprintf(dummy_msg, sizeof dummy_msg, "STOPPED REC SLOT %d (%d FRAMES)",
                         slot + 1, training_dummy_rec_slot_frames(slot));
            } else {
                snprintf(dummy_msg, sizeof dummy_msg, "RECORD REQUIRES LIVE TRAINING FIGHT");
            }
        } else if (enter && row == DUMMY_B_PLAY) {
            TDRecState was = training_dummy_rec_state();
            TDRecState now = (TDRecState)training_dummy_rec_toggle_play();
            if (now == TDREC_PLAYING) {
                snprintf(dummy_msg, sizeof dummy_msg, "PLAYING SLOT %d (F1/ESC TO RESUME)",
                         training_dummy_rec_playing_slot() + 1);
            } else if (was == TDREC_PLAYING) {
                snprintf(dummy_msg, sizeof dummy_msg, "STOPPED PLAYBACK");
            } else {
                snprintf(dummy_msg, sizeof dummy_msg, "PLAY FAILED (EMPTY SLOT OR NOT IN FIGHT)");
            }
        } else if ((enter || reset) && row == DUMMY_B_CLEAR) {
            training_dummy_rec_slot_clear(slot);
            snprintf(dummy_msg, sizeof dummy_msg, "CLEARED SLOT %d", slot + 1);
        } else if (row == DUMMY_B_MODE) {
            if (left || right || enter) {
                training_dummy_rec_cycle_opt(TDREC_OPT_MODE, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_rec_set_opt(TDREC_OPT_MODE, 0);
            }
        } else if (row == DUMMY_B_TIMING) {
            if (left || right || enter) {
                training_dummy_rec_cycle_opt(TDREC_OPT_TIMING, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_rec_set_opt(TDREC_OPT_TIMING, 0);
            }
        } else if (row == DUMMY_B_TRIGGER) {
            if (left || right || enter) {
                training_dummy_rec_cycle_opt(TDREC_OPT_TRIGGER, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_rec_set_opt(TDREC_OPT_TRIGGER, 0);
            }
        } else if (row == DUMMY_B_WEIGHT) {
            if (left || right || enter) {
                training_dummy_rec_cycle_weight(slot, delta);
                dummy_msg[0] = 0;
            } else if (reset) {
                training_dummy_rec_set_weight(slot, 1);
            }
        } else if (enter && row == DUMMY_B_EXPORT) {
            if (training_dummy_rec_export(slot)) {
                snprintf(dummy_msg, sizeof dummy_msg, "EXPORTED SLOT %d (%dF)",
                         slot + 1, training_dummy_rec_slot_frames(slot));
            } else {
                snprintf(dummy_msg, sizeof dummy_msg, "EXPORT FAILED (SLOT %d EMPTY?)", slot + 1);
            }
        } else if (enter && row == DUMMY_B_IMPORT) {
            if (training_dummy_rec_import(slot)) {
                snprintf(dummy_msg, sizeof dummy_msg, "IMPORTED SLOT %d (%dF)",
                         slot + 1, training_dummy_rec_slot_frames(slot));
            } else {
                snprintf(dummy_msg, sizeof dummy_msg, "IMPORT FAILED (MISSING OR INVALID .MVC2D)");
            }
        } else if (enter && row == DUMMY_B_BACK) {
            return 1;
        }
        return 0;
    }

    /* DUMMY_SUB_CHARS */
    if (row == DUMMY_C_SIDE && cs_count() > 0 && (left || right || enter)) {
        dummy_char_side ^= 1;
        dummy_msg[0] = 0;
    } else if (row >= DUMMY_C_CS0 && row < dummy_c_back()) {
        int kind = cs_kind_at(row - DUMMY_C_CS0);
        int cur_a = 0, cur_b = 0;
        if (!training_dummy_query_char_state(dummy_char_side, kind, &cur_a, &cur_b)) {
            if (left || right || enter || reset) {
                snprintf(dummy_msg, sizeof dummy_msg, "%s: N/A FOR P%d POINT CHAR",
                         dummy_cs_labels[kind - 1], dummy_char_side + 1);
            }
            return 0;
        }
        if (reset) {
            training_dummy_apply_char_state(dummy_char_side, kind, 0, 0);
            dummy_msg[0] = 0;
        } else if (left || right || enter) {
            int next_a = 0;
            if (kind == MVC2_CS_RUBY_BUFF) {
                next_a = (cur_a + delta + 5) % 5;
            } else if (kind == MVC2_CS_ROGUE_BUFF) {
                int idx = 0, j;
                for (j = 0; j < 8; j++) {
                    if (rogue_presets[j] == cur_a) {
                        idx = j;
                        break;
                    }
                }
                next_a = rogue_presets[(idx + delta + 8) % 8];
            } else if (kind == MVC2_CS_SILVER_SAMURAI_INSTALL || kind == MVC2_CS_SPIRAL_INSTALL) {
                next_a = (cur_a + delta + 4) % 4;
            } else {
                next_a = cur_a ? 0 : 1;
            }
            if (!training_dummy_apply_char_state(dummy_char_side, kind, next_a, 0)) {
                snprintf(dummy_msg, sizeof dummy_msg, "FAILED TO APPLY %s", dummy_cs_labels[kind - 1]);
            } else {
                dummy_msg[0] = 0;
            }
        }
    } else if (enter && row == dummy_c_back()) {
        return 1;
    }
    return 0;
}

/* a row of page 2, for F1 and the game's training menu alike (menu_game_act); 1 when it was BACK */
static int displays_row_act(int row, int left, int right, int enter, int reset) {
    int a;
    if ((left || right || enter) && row < TD_COUNT) {
        training_displays_toggle((TD_FLAG)row);
    } else if ((left || right || enter) && row == DISP_ROW_MOVELIST) {
        training_movelist_toggle();
    } else if (reset && row < TD_COUNT) {
        training_displays_set((TD_FLAG)row, 0);
    } else if (reset && row == DISP_ROW_MOVELIST) {
        training_movelist_set_open(0);
    } else if (enter && row == DISP_ROW_DEFAULTS) {
        for (a = 0; a < TD_COUNT; a++) {
            training_displays_set((TD_FLAG)a, 0);
        }
        training_movelist_set_open(0);
    } else if (enter && row == DISP_ROW_BACK) {
        return 1;
    }
    return 0;
}

static int fight_row_act(int row, int left, int right, int enter, int reset) {
    if (row == FIGHT_ROW_GAUGE && (left || right || enter || reset)) {
        int mode = training_fight_gauge();
        mode = reset ? TR_GAUGE_NORMAL : (mode + (left ? -1 : 1) + TR_GAUGE_COUNT) % TR_GAUGE_COUNT;
        training_fight_set_gauge(mode);
    } else if (row == FIGHT_ROW_LIMITLESS && (left || right || enter || reset)) {
        training_fight_set_limitless(reset || !training_fight_limitless());
    } else if (row == FIGHT_ROW_MUSIC && (left || right || enter || reset)) {
        int n = training_jukebox_count();
        training_jukebox_set(reset ? 0 : (training_jukebox_get() + (left ? -1 : 1) + n) % n);
    } else if (row == FIGHT_ROW_DEFAULTS && enter) {
        training_fight_set_gauge(TR_GAUGE_NORMAL);
        training_fight_set_limitless(1);
        training_jukebox_set(0);
    }
    return row == FIGHT_ROW_BACK && enter;
}

/* a row of page 5 (row r is ROW_FULL + r); 1 when it goes back to page 0 */
static int system_row_act(int r, int left, int right, int enter, int reset, int back) {
    int a = ROWS + r;
    if (back || (enter && r == SYS_ROW_BACK)) {
        return 1;
    }
    if (a >= ROW_HUD_LIFE && a <= ROW_HUD_CLOCK) {
        const char* key = fight_hud_keys[a - ROW_HUD_LIFE];
        if (reset) {
            config_set(key, "classic");
        } else if (left || right || enter) {
            int style = find_mode(key, "chrome", fight_hud_modes, HUD_STYLE_COUNT);
            config_set(key, fight_hud_modes[(style + (left ? -1 : 1) + HUD_STYLE_COUNT) % HUD_STYLE_COUNT]);
        }
    } else if (a == ROW_SELECT_SCREEN && (left || right || enter || reset)) {
        if (reset) {
            config_set("select_screen", "classic");
        } else {
            cycle_mode("select_screen", "classic", select_screen_modes, SELECT_SCREEN_MODES, left ? -1 : 1);
        }
    } else if (a == ROW_SELECT_THEME && (left || right || enter || reset)) {
        if (reset) {
            config_set("select_theme", "auto");
        } else {
            cycle_mode("select_theme", "auto", select_theme_modes, SELECT_THEME_MODES, left ? -1 : 1);
        }
    } else if ((left || right || enter) && a == ROW_FULL) {
        fullscreen_set((fullscreen_kind() + (left ? 2 : 1)) % 3);     /* off, desktop, exclusive */
    } else if ((left || right || enter) && a == ROW_OUTPUT) {
        change_output(left ? -1 : 1);
    } else if ((left || right || enter) && a == ROW_MODE) {
        change_mode();
    } else if ((left || right || reset) && a == ROW_VOLUME) {
        if (reset) {
            snd_save_volume(100);
        } else {
            change_volume(left ? -1 : 1);
        }
    } else if ((left || right || enter) && a == ROW_UNLOCK) {
        config_set("unlock", unlock_saved() ? "off" : "all");
    } else if ((left || right || enter) && a == ROW_REGION) {
        config_set("region", region_name((config_region() + (left ? REGIONS - 1 : 1)) % REGIONS));
    } else if (enter && a == ROW_TEST) {
        close_menu();
        ask = MENU_ASK_TEST;
    } else if (enter && a == ROW_RESTART) {
        close_menu();
        ask = MENU_ASK_RESTART;
    } else if (enter && a == ROW_EXIT) {
        SDL_Event quit = { SDL_EVENT_QUIT };
        close_menu();
        SDL_PushEvent(&quit);
#ifdef MVC2_NETPLAY
    } else if (enter && a == ROW_NETPLAY) {
        netmenu_open();
#endif
    }
    return 0;
}

static void act(int up, int down, int left, int right, int enter, int reset, int back) {
    int a;
    if (page == 5) {
        if (up || down) {
            do {    /* round, past the rows that are off */
                row = (row + (up ? SYS_ROWS - 1 : 1)) % SYS_ROWS;
            } while (sys_row_off(row));
        } else if (system_row_act(row, left, right, enter, reset, back)) {
            page = 0;
            row = ROW_SYSTEM;
        }
        return;
    }
    if (page == 4) {
        if (up) {
            row = row > FIGHT_ROW_GAUGE ? row - 1 : FIGHT_ROW_BACK;
        } else if (down) {
            row = row < FIGHT_ROW_BACK ? row + 1 : FIGHT_ROW_GAUGE;
        } else if (back || fight_row_act(row, left, right, enter, reset)) {
            page = 0;
            row = ROW_FIGHT;
        }
        return;
    }
    if (page == 3) {
        act_dummy(up, down, left, right, enter, reset, back);
        return;
    }
    if (page == 2) {
        if (up) {
            row = (row + DISP_ROWS - 1) % DISP_ROWS;
        } else if (down) {
            row = (row + 1) % DISP_ROWS;
        } else if (back || displays_row_act(row, left, right, enter, reset)) {
            page = 0;
            row = ROW_DISPLAYS;
        }
        return;
    }
    if (page == 1) {
        if (up) {
            row = (row + EXTRA_ROWS - 1) % EXTRA_ROWS;
        } else if (down) {
            row = (row + 1) % EXTRA_ROWS;
        } else if ((left || right) && row < INPUT_EXTRAS) {
            extra_action[player][row] = (extra_action[player][row] + (right ? 1 : -1) + XA_COUNT) % XA_COUNT;
        } else if (back || (enter && row == EXTRA_ROW_BACK)) {
            page = 0;
            row = ROW_EXTRAS;
        } else if (enter && row == EXTRA_ROW_DEFAULTS) {
            for (a = 0; a < INPUT_EXTRAS; a++) {
                input_extra_defaults(player, a);
            }
        } else if (enter && row < INPUT_EXTRAS) {
            waiting = 1;
        } else if (reset && row < INPUT_EXTRAS) {
            input_extra_defaults(player, row);
        }
        return;
    }
    if (up) {
        row = (row + ROWS - 1) % ROWS;
    } else if (down) {
        row = (row + 1) % ROWS;
    } else if ((left || right) && row == ROW_PICTURE) {
        change_picture(right ? 1 : -1);
    } else if ((left || right || enter) && row == ROW_SPRITES) {
        change_sprites(left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_HUD) {
        change_hud(left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_ASPECT) {
        cycle_mode("aspect", "4:3", aspect_modes, ASPECT_MODES, left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_TEX_FILTER) {
        cycle_mode("tex_filter", "off", tex_filter_modes, TEX_FILTER_MODES, left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_FILTER_TARGET) {
        cycle_mode("filter_target", "all", ftarget_modes, FTARGET_MODES, left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_FILTER_SCALE) {
        cycle_mode("filter_scale", "2", fscale_modes, FSCALE_MODES, left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_ANISO) {
        cycle_mode("aniso", "on", aniso_modes, ANISO_MODES, left ? -1 : 1);
    } else if ((left || right || enter) && row == ROW_RENDERER) {
        change_renderer(left ? -1 : 1);
    } else if (enter && row == ROW_PICTURE) {
        change_picture(1);
    } else if (left || right) {
        player ^= 1;
    } else if (back) {
        close_menu();
    } else if (enter && row == ROW_EXTRAS) {
        page = 1;
        row = 0;
        waiting = 0;
    } else if (enter && row == ROW_DISPLAYS) {
        page = 2;
        row = 0;
        waiting = 0;
    } else if (enter && row == ROW_FIGHT) {
        page = 4;
        row = FIGHT_ROW_GAUGE;
        waiting = 0;
    } else if (enter && row == ROW_DUMMY) {
        page = 3;
        row = 0;
        waiting = 0;
        dummy_msg[0] = 0;
    } else if (enter && row == ROW_SYSTEM) {
        page = 5;
        row = 0;
        waiting = 0;
    } else if (enter && row == ROW_DONE) {
        close_menu();
    } else if (enter && row == ROW_DEFAULTS) {
        for (a = 0; a < ACTIONS; a++) {
            input_defaults(player, a);
        }
        for (a = 0; a < INPUT_EXTRAS; a++) {
            input_extra_defaults(player, a);
        }
    } else if (enter) {
        waiting = 1;
    } else if (reset && row < ACTIONS) {
        input_defaults(player, row);
    }
}

void menu_test_render(int p, int pl, uint32_t* argb) {
    int saved_page = page, saved_player = player, saved_row = row, saved_waiting = waiting;
    page = p;
    player = pl;
    row = 0;
    waiting = 0;
    menu_draw(argb, RD_WIDTH, RD_HEIGHT);
    page = saved_page;
    player = saved_player;
    row = saved_row;
    waiting = saved_waiting;
}

void menu_dummy_test_render(int subpage, uint32_t* argb) {
    int saved_page = page, saved_sub = dummy_subpage, saved_row = row, saved_waiting = waiting;
    page = 3;
    dummy_subpage = (subpage >= 0 && subpage < DUMMY_SUBPAGES) ? subpage : 0;
    row = 0;
    waiting = 0;
    menu_draw(argb, RD_WIDTH, RD_HEIGHT);
    page = saved_page;
    dummy_subpage = saved_sub;
    row = saved_row;
    waiting = saved_waiting;
}

int menu_dummy_bottom(int subpage) {
    int rows = dummy_sub_rows((subpage >= 0 && subpage < DUMMY_SUBPAGES) ? subpage : 0);
    int last = row_line(rows) + 2;
    return TOP + last * CH + 7 * SCALE;
}

int menu_test_bottom(int p) {
    int last;
    if (p == 3) {
        return menu_dummy_bottom(dummy_subpage);
    }
    switch (p) {
    case 0: last = ROWS; break;
    case 2: last = DISP_ROWS; break;
    case 4: last = FIGHT_ROWS; break;
    case 5: last = SYS_ROWS; break;
    default: last = EXTRA_ROWS; break;
    }
    last = row_line(last) + (p == 0 ? 1 : p == 5 ? 3 : 2);
    return TOP + last * CH + 7 * SCALE;
}

int menu_check_layout(void) {
    int p, s;
    for (p = 0; p <= 5; p++) {
        int b = menu_test_bottom(p);
        if (b <= 0 || b > RD_HEIGHT) {
            return 0;
        }
    }
    for (s = 0; s < DUMMY_SUBPAGES; s++) {
        int b = menu_dummy_bottom(s);
        if (b <= 0 || b > RD_HEIGHT) {
            return 0;
        }
    }
    return 1;
}

int menu_headless_action(const char* name) {
    if (name == NULL || !host_is_headless()) {
        return 0;
    }
    if (strcmp(name, "menu0") == 0) {
        open_ = 1;
        page = 0;
        row = ROW_DUMMY;
        waiting = 0;
        dummy_msg[0] = 0;
        return 1;
    }
    if (strcmp(name, "dsub0") == 0) {
        open_ = 1;
        page = 3;
        dummy_subpage = DUMMY_SUB_SCRIPTED;
        row = DUMMY_A_OPT0;
        waiting = 0;
        dummy_msg[0] = 0;
        return 1;
    }
    if (strcmp(name, "dsub1") == 0) {
        open_ = 1;
        page = 3;
        dummy_subpage = DUMMY_SUB_RECORDINGS;
        row = DUMMY_B_SLOT;
        waiting = 0;
        dummy_msg[0] = 0;
        return 1;
    }
    if (strcmp(name, "dsub2") == 0) {
        open_ = 1;
        page = 3;
        dummy_subpage = DUMMY_SUB_CHARS;
        row = DUMMY_C_CS0;
        dummy_char_side = 0;
        waiting = 0;
        dummy_msg[0] = 0;
        return 1;
    }
    if (strcmp(name, "menusys") == 0) {
        /* page 0's SYSTEM > row, then its Enter, as a player reaches page 5 */
        open_ = 1;
        page = 0;
        row = ROW_SYSTEM;
        waiting = 0;
        dummy_msg[0] = 0;
        act(0, 0, 0, 0, 1, 0, 0);
        return 1;
    }
    if (strcmp(name, "menuclose") == 0) {
        open_ = 0;
        page = 0;
        row = 0;
        waiting = 0;
        dummy_msg[0] = 0;
        return 1;
    }
    return 0;
}

/* The game's training menu's page of F1's training options (src/pl_sw.c, training_menu_5): the game keeps its tab
   and row (training_work) and reads the pad; these rows draw and change the options through the same calls as F1's
   pages 2 and 3, so the two menus show one value. */
static int game_tab = -2, game_row;     /* what the game showed last: -2 nothing, else its tab */
static unsigned game_frame;             /* and on which frame */

/* the rows of the MENU tab, and of the FIGHT tab: F1's gauge and limitless counter-tags, then the game's own
   settings (the native pages 2 and 4), which the training API reads and steps (menu_native, ABI 9) */
enum { GMR_RESUME = 1, GMR_RESTART, GMR_CHARSEL, GMR_DUMMY, GMR_EXIT, GMR_ROWS };
enum {
    GFR_GAUGE = 1, GFR_LIMITLESS, GFR_MUSIC, GFR_DELAY_HYPER, GFR_DAMAGE_DISP, GFR_MASH, GFR_DAMAGE_LEVEL, GFR_SPEED,
    GFR_STANCE, GFR_GUARD, GFR_AIR_RECOVER, GFR_CHANGE, GFR_DEFAULTS, GFR_ROWS
};

static int nat_get(int field) {
    const MVC2_TRAINING_API* api = training_api();
    return api != NULL && api->menu_native != NULL ? api->menu_native(MVC2_TR_NM_GET, field, 0) : -1;
}

static int nat_step(int field, int delta) {       /* delta 0: the default */
    const MVC2_TRAINING_API* api = training_api();
    return api != NULL && api->menu_native != NULL ? api->menu_native(MVC2_TR_NM_STEP, field, delta) : -1;
}

/* how many values the native setting takes: the game's table (settings_table, ABI 14), else own (today's number), and at
   most labels, how many names the row has */
static int nat_max(int field, int own, int labels) {
    const MVC2_TRAINING_API* api = training_api();
    MVC2_TR_SETTING rows[16];
    int n = own, count, i;
    if (api != NULL && api->settings_table != NULL) {
        count = api->settings_table(rows, 16, NULL);
        for (i = 0; i < count && i < 16; i++) {
            if (rows[i].nf == field && rows[i].max > 0) {
                n = rows[i].max;
            }
        }
    }
    return n < labels ? n : labels;
}

static void nat_cmd(int cmd) {
    const MVC2_TRAINING_API* api = training_api();
    if (api != NULL && api->menu_native != NULL) {
        api->menu_native(MVC2_TR_NM_CMD, cmd, 0);
    }
}

static int game_dummy_pend = -1;    /* the DUMMY CONTROL row's choice before LK applies it; -1: the game's own */

static int game_menu_act(int r, int left, int right, int enter) {
    int cur, pend;
    if (r == GMR_DUMMY) {
        cur = nat_get(MVC2_TR_NF_DUMMY_MODE);
        if (cur < 0) {
            return 0;
        }
        pend = game_dummy_pend < 0 ? cur : game_dummy_pend;
        if (left || right) {
            game_dummy_pend = (pend + (left ? 2 : 1)) % 3;
        } else if (enter && pend != cur) {
            nat_cmd(MVC2_TR_CMD_DUMMY0 + pend);
            game_dummy_pend = -1;
        }
        return 0;
    }
    if (enter) {
        nat_cmd(r == GMR_RESUME ? MVC2_TR_CMD_RESUME : (r == GMR_RESTART ? MVC2_TR_CMD_RESTART :
                (r == GMR_CHARSEL ? MVC2_TR_CMD_CHARSEL : MVC2_TR_CMD_EXIT)));
    }
    return 0;
}

static int game_fight_act(int r, int left, int right, int enter) {
    static const int natives[] = {      /* the rows from GFR_DELAY_HYPER on, in order */
        MVC2_TR_NF_DELAY_HYPER, MVC2_TR_NF_DAMAGE_DISP, MVC2_TR_NF_MASH, MVC2_TR_NF_DAMAGE_LEVEL,
        MVC2_TR_NF_GAME_SPEED, MVC2_TR_NF_STANCE, MVC2_TR_NF_GUARD, MVC2_TR_NF_AIR_RECOVER, MVC2_TR_NF_DUMMY_CHANGE
    };
    int i;
    if (!left && !right && !enter) {
        return 0;
    }
    if (r == GFR_GAUGE || r == GFR_LIMITLESS) {
        return fight_row_act(r == GFR_GAUGE ? FIGHT_ROW_GAUGE : FIGHT_ROW_LIMITLESS, left, right, enter, 0);
    }
    if (r == GFR_MUSIC) {
        return fight_row_act(FIGHT_ROW_MUSIC, left, right, enter, 0);
    }
    if (r == GFR_DEFAULTS) {
        if (enter) {
            fight_row_act(FIGHT_ROW_DEFAULTS, 0, 0, 1, 0);
            for (i = 0; i < (int)(sizeof natives / sizeof natives[0]); i++) {
                nat_step(natives[i], 0);
            }
        }
        return 0;
    }
    if (r >= GFR_DELAY_HYPER && r < GFR_DEFAULTS) {
        if (r >= GFR_STANCE && nat_get(MVC2_TR_NF_DUMMY_MODE) != 0) {
            return 0;       /* the dummy's behaviour: only while the other side is the dummy */
        }
        nat_step(natives[r - GFR_DELAY_HYPER], left ? -1 : 1);
    }
    return 0;
}

/* the keybinds tab's rows (game_keys_row) */
enum {
    GKB_SAVE, GKB_LOAD, GKB_SLOT, GKB_RESET, GKB_FREEZE, GKB_STEP, GKB_SPEED, GKB_REC, GKB_PLAY, GKB_DSLOT, GKB_DGUARD,
    GKB_BOXES, GKB_METER, GKB_INPUTS, GKB_READOUTS, GKB_MOVELIST, GKB_TAKE, GKB_PAUSE, GKB_OPTIONS, GKB_COUNT
};

static int menu_game_rows(int tab) {
    if (tab == GAME_TAB_MENU) {
        return GMR_ROWS;
    }
    if (tab == GAME_TAB_DISPLAYS) {
        return DISP_ROWS;           /* row 0 and the rows but BACK, which the page has no use for */
    }
    if (tab == GAME_TAB_FIGHT) {
        return GFR_ROWS;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_SCRIPTED) {
        return DUMMY_A_ROWS - 1;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_RECORDINGS) {
        return DUMMY_B_ROWS - 1;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_CHARS) {
        return dummy_c_back();      /* what BACK's row would be: the rows without it */
    }
    if (tab == GAME_TAB_KEYS) {
        return 1 + GKB_COUNT;
    }
    return 1;
}

static int menu_game_act(int tab, int r, int left, int right, int enter) {
    if (r <= 0) {
        return 0;
    }
    if (tab == GAME_TAB_MENU) {
        return game_menu_act(r, left, right, enter);
    }
    if (tab == GAME_TAB_DISPLAYS) {
        return displays_row_act(r - 1, left, right, enter, 0);
    }
    if (tab == GAME_TAB_FIGHT) {
        return game_fight_act(r, left, right, enter);
    }
    if (tab >= GAME_TAB_DUMMY0 && tab < GAME_TAB_KEYS) {
        return dummy_row_act(tab - GAME_TAB_DUMMY0, r, left, right, enter, 0);
    }
    return 0;
}

static void menu_game_show(int tab, int r) {
    if (tab != game_tab) {
        dummy_msg[0] = 0;
    }
    game_tab = tab;
    game_row = r;
    game_frame = host_frame();
}

void menu_game_poll(void) {
    const MVC2_TRAINING_API* api = training_api();
    int rows[GAME_TABS], t, tab = 0, r = 0, keys = 0, what, back = 0;

    if (api == NULL || api->menu_page == NULL || api->menu_page_set == NULL) {
        return;
    }
    if (!menu_game_shown()) {
        game_dummy_pend = -1;
    }
    /* A rendered versus frame must leave the game's training menu state alone. */
    if (api->state() == MVC2_TRAINING_OFF) {
        return;
    }
    for (t = 0; t < GAME_TABS; t++) {
        rows[t] = menu_game_rows(t);
    }
    what = api->menu_page(&tab, &r, &keys);
    if (what == 2 && tab >= 0 && tab < GAME_TABS) {
        if (keys != 0) {
            back = menu_game_act(tab, r, (keys & MVC2_TR_MENU_LEFT) != 0, (keys & MVC2_TR_MENU_RIGHT) != 0,
                                 (keys & MVC2_TR_MENU_ENTER) != 0);
        }
        menu_game_show(tab, r);
    }
    api->menu_page_set(rows, GAME_TABS, back);
}

int menu_game_shown(void) {
    return game_tab != -2 && host_frame() - game_frame <= 2;
}

int menu_game_page_up(void) {
    return game_tab >= 0 && menu_game_shown();
}

/* ---- the game's page, styled (bead mvc2-naomi-dc-5ew): a glass panel over the dimmed fight, a title bar, a tab
   strip, one line per row with the chosen one on a tinted bar, a pip or a switch or a bar for its value, the chosen
   row's description and the footer's keys. Drawn on the HUD layer, which is straight-alpha ARGB (it starts clear), so
   every shape goes through over_px; the text is opaque. All coordinates are the 640 by 480 screen's.

   HOW A ROW SHOWS (for the code that adds rows): game_describe() fills one GROW for a tab's row; the helpers g_act,
   g_sw, g_enum, g_num say what kind it is (an action line, an ON/OFF switch, a choice with its pips, a number) and
   g->flags may carry
     GF_OFF      greyed: the row does nothing now (a child of a rule that is off, a state the character lacks)
     GF_CHILD    indented under the row above it, with a corner mark
     GF_GAP      a line and a space above it, to group rows
     GF_NOARROW  the left and right arrows are never drawn
   and g->key a keycap at the right end (the row's hotkey), g->ext a small text there.
   For the scripted tab the rows are TDummyOpt's, in order: game_opt_flags(opt) and game_opt_desc(opt) are where a new
   option gets its flags and its one-line description; its name, its value and its pips (training_dummy_opt_count)
   come from the option itself. A choice with more than GP_PIPS_MAX values (and a number with a wide range) shows a bar
   instead of the pips. A tab is one line in game_tab_info (its short name, its subtitle, 1 when it is drawn in the
   DUMMY group of the strip). */
#define GC_ACC   0xFF8FE85Au            /* the accent, and the ink on it */
#define GC_INK   0xFF0A1A00u
#define GC_TEXT  0xFFF2F4FFu
#define GC_DIM   0xFF8D97C9u
#define GC_MID   0xFFA7B0DEu
#define GC_SOFT  0xFFC3CBF2u
#define GC_OFF   0xFF6D76A6u
#define GC_PANEL 0xD60A0E28u            /* rgba(10,14,40,.84) */
#define GC_EDGE  0x998CA0FFu            /* rgba(140,160,255,.6) */
#define GC_LINE  0x598CA0FFu            /* rgba(140,160,255,.35) */
#define GC_RULE  0x408CA0FFu            /* rgba(140,160,255,.25) */
#define GC_FAINT 0x38FFFFFFu            /* rgba(255,255,255,.22): the empty pips, the switch's track */
#define GC_CAP   0x8CFFFFFFu            /* a keycap's edge, rgba(255,255,255,.55) */
#define GC_TINT  0x338FE85Au            /* the accent at .20: the chosen row's bar */

enum { PX0 = 40, PY0 = 12, PW = 560, PH = 456 };        /* the panel */
enum { HEAD_H = 32, TABS_H = 30, SUB_H = 20, DESC_H = 24, FOOT_H = 24 };
enum { ROW_H = 21, ROW_GAP = 6, ROW_MIN_H = 14 };
enum { LABX = 54, ARLX = 272, VALX = 284, VALW = 192, ARRX = 483, EXTL = 496, EXTR = 586 };
enum { GP_PIPS_MAX = 11, GP_BAR_W = 80 };
/* set to 1 when the page takes A1 and A2 for the tab before and after (training_menu_5): the strip then shows those
   keys instead of the left and right arrows of its tab line, and the footer lists them */
#define GAME_PAGE_A1A2 0

static uint32_t over_px(uint32_t d, uint32_t s) {
    unsigned as = s >> 24, ad = d >> 24, ao, inv, c, sh;
    uint32_t out = 0;
    if (as == 255u || ad == 0u) {
        return as == 0u ? d : s;
    }
    if (as == 0u) {
        return d;
    }
    inv = ad * (255u - as) / 255u;      /* the destination's weight, its alpha folded in */
    ao = as + inv;
    for (sh = 0; sh < 24; sh += 8) {
        c = (((s >> sh) & 0xFFu) * as + ((d >> sh) & 0xFFu) * inv) / ao;
        out |= (c > 255u ? 255u : c) << sh;
    }
    return out | (ao > 255u ? 255u : ao) << 24;
}

static void put_over(int x, int y, uint32_t c) {
    if (x >= 0 && x < dst_w && y >= 0 && y < dst_h) {
        dst[y * dst_w + x] = over_px(dst[y * dst_w + x], c);
    }
}

static void fillr(int x, int y, int w, int h, uint32_t c) {
    int yy, xx;
    for (yy = y < 0 ? 0 : y; yy < y + h && yy < dst_h; yy++) {
        for (xx = x < 0 ? 0 : x; xx < x + w && xx < dst_w; xx++) {
            dst[yy * dst_w + xx] = over_px(dst[yy * dst_w + xx], c);
        }
    }
}

/* a rectangle's outline, t pixels thick, inside it */
static void frame_rect(int x, int y, int w, int h, int t, uint32_t c) {
    fillr(x, y, w, t, c), fillr(x, y + h - t, w, t, c);
    fillr(x, y + t, t, h - 2 * t, c), fillr(x + w - t, y + t, t, h - 2 * t, c);
}

enum { C_TL = 1, C_TR = 2, C_BL = 4, C_BR = 8, C_ALL = 15 };

/* how much of pixel (px, py) a rounded rectangle covers, 0 to 255; corners: which are round */
static int rr_cover(int px, int py, int x, int y, int w, int h, int r, int corners) {
    float cx, cy, d;
    int c = 0, left, top;
    if (px < x || py < y || px >= x + w || py >= y + h) {
        return 0;
    }
    left = px < x + r, top = py < y + r;
    if (r <= 0 || (!left && px < x + w - r) || (!top && py < y + h - r)) {
        return 255;
    }
    c = left ? (top ? C_TL : C_BL) : (top ? C_TR : C_BR);
    if ((corners & c) == 0) {
        return 255;
    }
    cx = (float)(left ? x + r : x + w - r), cy = (float)(top ? y + r : y + h - r);
    d = sqrtf(((float)px + 0.5f - cx) * ((float)px + 0.5f - cx) + ((float)py + 0.5f - cy) * ((float)py + 0.5f - cy));
    d = (float)r + 0.5f - d;
    return d <= 0.0f ? 0 : (d >= 1.0f ? 255 : (int)(d * 255.0f));
}

static uint32_t with_alpha(uint32_t c, int cover) {
    return (c & 0x00FFFFFFu) | ((uint32_t)((int)(c >> 24) * cover / 255) << 24);
}

/* a filled rounded rectangle; an edge colour with alpha 0 means none, else a 1 pixel ring inside the shape (the
   fill is not under it) */
static void rrect(int x, int y, int w, int h, int r, int corners, uint32_t fill, uint32_t edge) {
    int yy, xx;
    for (yy = y; yy < y + h; yy++) {
        for (xx = x; xx < x + w; xx++) {
            int co = rr_cover(xx, yy, x, y, w, h, r, corners), ci;
            if (co == 0) {
                continue;
            }
            if ((edge >> 24) == 0u) {
                put_over(xx, yy, with_alpha(fill, co));
                continue;
            }
            ci = rr_cover(xx, yy, x + 1, y + 1, w - 2, h - 2, r > 0 ? r - 1 : 0, corners);
            put_over(xx, yy, with_alpha(fill, ci));
            put_over(xx, yy, with_alpha(edge, co - ci));
        }
    }
}

/* text with sp extra pixels between its characters; right: where to stop (-1 never); gives the pen's end */
static int gtext(int x, int y, const char* s, uint32_t color, int scale, int sp, int right, int draw) {
    size_t i = 0, n = strlen(s), used;
    if (sp == 0) {
        return text_run(x, y, s, n, color, scale, draw, right, NULL);
    }
    while (i < n) {
        int len;
        (void)utf8_decode(s + i, n - i, &len);
        x = text_run(x, y, s + i, (size_t)len, color, scale, draw, right, &used);
        if (used == 0) {
            return x;
        }
        x += sp;
        i += (size_t)len;
    }
    return x - sp;
}

static int gwidth(const char* s, int scale, int sp) {
    return gtext(0, 0, s, 0, scale, sp, -1, 0);
}

/* a triangle of len columns whose widest column is 2 * half + 1 high; dir: -1 points left, 1 right (its tip at x,
   centred on y), 2 up, 3 down (its tip at y, centred on x) */
static void tri(int x, int y, int dir, int len, int half, uint32_t c) {
    int i, k;
    for (i = 0; i < len; i++) {
        int hh = half * i / (len > 1 ? len - 1 : 1);
        for (k = -hh; k <= hh; k++) {
            if (dir == -1 || dir == 1) {
                put_over(x - i * dir, y + k, c);
            } else {
                put_over(x + k, y + (dir == 2 ? i : -i), c);
            }
        }
    }
}

enum { KC_TEXT, KC_UPDOWN, KC_LEFTRIGHT, KC_LEFT, KC_RIGHT };

/* a keycap with its text (or arrows) at (x, y), 13 high; gives its width. face: filled with the accent */
static int keycap(int x, int y, const char* s, int kind, int face, int draw) {
    int w = kind == KC_TEXT ? gwidth(s, 1, 0) + 8 : (kind == KC_UPDOWN || kind == KC_LEFTRIGHT ? 22 : 16), cx;
    uint32_t ink = face ? GC_INK : 0xFFDFE4FFu;
    w = w < 14 ? 14 : w;
    if (!draw) {
        return w;
    }
    cx = x + w / 2;
    rrect(x, y, w, 13, 3, C_ALL, face ? GC_ACC : 0, face ? 0 : GC_CAP);
    if (kind == KC_UPDOWN) {
        tri(cx - 4, y + 3, 2, 4, 3, ink);
        tri(cx + 4, y + 9, 3, 4, 3, ink);
    } else if (kind == KC_LEFTRIGHT) {
        tri(cx - 7, y + 6, -1, 4, 3, ink);
        tri(cx + 7, y + 6, 1, 4, 3, ink);
    } else if (kind == KC_LEFT) {
        tri(cx - 3, y + 6, -1, 4, 3, ink);
    } else if (kind == KC_RIGHT) {
        tri(cx + 3, y + 6, 1, 4, 3, ink);
    } else {
        gtext(x + (w - gwidth(s, 1, 0)) / 2, y + 3, s, ink, 1, 0, -1, 1);
    }
    return w;
}

enum { GK_ACT, GK_SW, GK_ENUM, GK_NUM, GK_SLOTS, GK_TEXT };
enum { GF_OFF = 1, GF_CHILD = 2, GF_GAP = 4, GF_NOARROW = 8 };

typedef struct {
    int kind, flags;
    int cur, count, lo, hi;     /* a choice: its place of count; a number: its value in lo to hi; a switch: cur 0 or 1 */
    unsigned slots;             /* GK_SLOTS: the filled ones, a bit each; cur is the active one */
    int ext_lit;                /* the ext text in the accent (something is going on) */
    char label[40], val[44], ext[40], key[44], desc[110];
} GROW;

static void g_begin(GROW* g, int kind, const char* label, const char* desc) {
    memset(g, 0, sizeof *g);
    g->kind = kind;
    snprintf(g->label, sizeof g->label, "%s", label);
    snprintf(g->desc, sizeof g->desc, "%s", desc);
}

static void g_act(GROW* g, const char* label, const char* desc) {
    g_begin(g, GK_ACT, label, desc);
}

static void g_sw(GROW* g, const char* label, int on, const char* desc) {
    g_begin(g, GK_SW, label, desc);
    g->cur = on != 0;
    snprintf(g->val, sizeof g->val, "%s", on ? "ON" : "OFF");
}

/* a choice: its value's text, which one of count it is (a choice of OFF and ON is a switch) */
static void g_enum(GROW* g, const char* label, const char* val, int cur, int count, const char* desc) {
    g_begin(g, GK_ENUM, label, desc);
    snprintf(g->val, sizeof g->val, "%s", val);
    g->cur = cur, g->count = count;
    if (count == 2 && strcmp(val, cur ? "ON" : "OFF") == 0) {
        g->kind = GK_SW;
        g->cur = cur != 0;
    }
}

static void g_num(GROW* g, const char* label, const char* val, int cur, int lo, int hi, const char* desc) {
    g_begin(g, GK_NUM, label, desc);
    snprintf(g->val, sizeof g->val, "%s", val);
    g->cur = cur, g->lo = lo, g->hi = hi;
}

/* the scripted tab's options: flags for those that hang on another one (see the head of this block), and a
   one-line description each; a TDummyOpt with no case here is a plain row with no description */
static unsigned game_opt_flags(TDummyOpt opt) {
    if (opt == TDUMMY_OPT_CT_PARTNER || opt == TDUMMY_OPT_CT_HIT || opt == TDUMMY_OPT_CT_DELAY) {
        return GF_CHILD | (training_dummy_get_opt(TDUMMY_OPT_COUNTER_TAG) == 0 ? GF_OFF : 0);
    }
    return 0;
}

static const char* game_opt_desc(TDummyOpt opt) {
    switch (opt) {
    case TDUMMY_OPT_GUARD:       return "HOW THE DUMMY BLOCKS";
    case TDUMMY_OPT_PUSHBLOCK:   return "WHEN THE DUMMY PUSHES YOU AWAY FROM A BLOCKED HIT";
    case TDUMMY_OPT_AIR_TECH:    return "WHICH WAY THE DUMMY RECOVERS IN THE AIR";
    case TDUMMY_OPT_GROUND_TECH: return "WHAT THE DUMMY DOES AFTER A KNOCKDOWN";
    case TDUMMY_OPT_INCOMING:    return "WHAT THE NEXT CHARACTER DOES AS IT COMES IN";
    case TDUMMY_OPT_VCOUNTER:    return "THE DUMMY COUNTERS OUT OF GUARD WITH THIS PARTNER";
    case TDUMMY_OPT_COUNTER_TAG: return "DUMMY COUNTER-TAGS HERE (100% GAUGE FOR THE FIRST 10 SEC, THEN 250%)";
    case TDUMMY_OPT_CT_PARTNER:  return "COUNTER-TAG: WHICH PARTNER COMES IN";
    case TDUMMY_OPT_CT_HIT:      return "COUNTER-TAG: THE HIT OF YOUR COMBO THAT SETS IT OFF";
    case TDUMMY_OPT_CT_DELAY:    return "COUNTER-TAG: FRAMES THE DUMMY WAITS AFTER THAT HIT, 0 TO 200";
    case TDUMMY_OPT_ASSIST_SLOT: return "WHICH ASSIST THE DUMMY CALLS";
    case TDUMMY_OPT_ASSIST_TYPE: return "THE TYPE THAT ASSIST USES";
    case TDUMMY_OPT_ASSIST_TRIG: return "WHEN THE DUMMY CALLS IT";
    default:                     return "";
    }
}

/* a character state's choices: how many there are, and which one a is (-1: none of them) */
static int char_state_choices(int kind, int a, int* cur) {
    int j;
    *cur = a;
    if (kind == MVC2_CS_RUBY_BUFF) {
        return 5;
    }
    if (kind == MVC2_CS_ROGUE_BUFF) {
        for (j = 0, *cur = -1; j < 8; j++) {
            if (rogue_presets[j] == a) {
                *cur = j;
            }
        }
        return 8;
    }
    if (kind == MVC2_CS_SILVER_SAMURAI_INSTALL || kind == MVC2_CS_SPIRAL_INSTALL) {
        return 4;
    }
    *cur = a != 0;
    return 2;
}

/* one more key on a keycap's text: its name in capitals, with CTRL+ before it when the key is taken with Ctrl held */
static void key_add(GROW* g, const char* sep, int ctrl, int scancode) {
    char name[24], *p;
    size_t n = strlen(g->key);
    const char* sdl_name = SDL_GetScancodeName((SDL_Scancode)scancode);
    snprintf(name, sizeof name, "%s", sdl_name != NULL && sdl_name[0] != 0 ? sdl_name : "?");
    for (p = name; *p != 0; p++) {
        *p = (char)toupper((unsigned char)*p);
    }
    snprintf(g->key + n, sizeof g->key - n, "%s%s%s", n > 0 ? sep : "", ctrl ? "CTRL+" : "", name);
}

/* the keycap text of player 1's pause button: each key or button bound to it (the "start" action) */
static void key_add_start(GROW* g) {
    char one[60], *p;
    int a, i;
    for (a = 0; a < ACTIONS; a++) {
        if (strcmp(input_actions[a].name, "start") != 0) {
            continue;
        }
        for (i = 0; i < MAX_BINDINGS && bindings[0][a][i].type != BIND_NONE; i++) {
            size_t n = strlen(g->key);
            shown(&bindings[0][a][i], one, sizeof one);
            for (p = one; *p != 0; p++) {
                *p = (char)toupper((unsigned char)*p);
            }
            snprintf(g->key + n, sizeof g->key - n, "%s%s", n > 0 ? " / " : "", one);
        }
    }
    if (g->key[0] == 0) {
        snprintf(g->key, sizeof g->key, "NOT BOUND");
    }
}

/* the keybinds tab's row k: the training hotkeys, from the same names the code that takes them uses (training_keys.h) */
static void game_keys_row(int k, GROW* g) {
    static const char* const slash = " / ";
    switch (k) {
    case GKB_SAVE:
        g_begin(g, GK_TEXT, "SAVE STATE", "SAVES THE FIGHT TO THE CHOSEN SLOT");
        key_add(g, slash, 0, TRK_SAVE);
        break;
    case GKB_LOAD:
        g_begin(g, GK_TEXT, "LOAD STATE", "LOADS THE CHOSEN SLOT");
        key_add(g, slash, 0, TRK_LOAD);
        break;
    case GKB_SLOT:
        g_begin(g, GK_TEXT, "STATE SLOT", "CHOOSES THE PREVIOUS OR THE NEXT SLOT");
        key_add(g, slash, 0, TRK_SLOT_PREV);
        key_add(g, slash, 0, TRK_SLOT_NEXT);
        break;
    case GKB_RESET:
        g_begin(g, GK_TEXT, "RESET POSITIONS", "THE LAST PLACE; WITH P1 LEFT, RIGHT OR DOWN HELD: LEFT, RIGHT, MIDDLE. PAD: HOLD START");
        key_add(g, slash, 0, TRK_RESET);
        break;
    case GKB_FREEZE:
        g_begin(g, GK_TEXT, "FREEZE TIME", "STOPS THE FIGHT, AND GOES ON WITH IT");
        key_add(g, slash, 0, TRK_PAUSE);
        g->flags |= GF_GAP;
        break;
    case GKB_STEP:
        g_begin(g, GK_TEXT, "STEP A FRAME", "ADVANCES THE FROZEN FIGHT ONE FRAME");
        key_add(g, slash, 0, TRK_STEP);
        break;
    case GKB_SPEED:
        g_begin(g, GK_TEXT, "FIGHT SPEED", "SLOWER, FASTER, AND BACK TO FULL SPEED");
        key_add(g, slash, 0, TRK_SLOWER);
        key_add(g, slash, 0, TRK_FASTER);
        key_add(g, slash, 0, TRK_SPEED_NORMAL);
        break;
    case GKB_REC:
        g_begin(g, GK_TEXT, "RECORD DUMMY", "STARTS OR STOPS RECORDING INTO THE ACTIVE RECORDING SLOT");
        key_add(g, slash, 1, TRK_REC);
        g->flags |= GF_GAP;
        break;
    case GKB_PLAY:
        g_begin(g, GK_TEXT, "PLAY RECORDING", "PLAYS THE ACTIVE RECORDING SLOT, OR STOPS IT");
        key_add(g, slash, 1, TRK_PLAY);
        break;
    case GKB_DSLOT:
        g_begin(g, GK_TEXT, "RECORDING SLOT", "CHOOSES THE PREVIOUS OR THE NEXT RECORDING SLOT");
        key_add(g, slash, 1, TRK_DSLOT_PREV);
        key_add(g, slash, 1, TRK_DSLOT_NEXT);
        break;
    case GKB_DGUARD:
        g_begin(g, GK_TEXT, "DUMMY GUARD", "TURNS THE SCRIPTED DUMMY'S GUARD ON OR OFF");
        key_add(g, slash, 1, TRK_DGUARD);
        break;
    case GKB_BOXES:
        g_begin(g, GK_TEXT, "HITBOXES", "SHOWS OR HIDES THE HIT, HURT AND PUSH BOXES");
        key_add(g, slash, 0, TRK_DISP_BOXES_F);
        key_add(g, slash, 1, TRK_DISP_BOXES);
        g->flags |= GF_GAP;
        break;
    case GKB_METER:
        g_begin(g, GK_TEXT, "FRAME METER", "SHOWS OR HIDES THE STARTUP, ACTIVE AND RECOVERY OF THE LAST MOVES");
        key_add(g, slash, 1, TRK_DISP_METER);
        break;
    case GKB_INPUTS:
        g_begin(g, GK_TEXT, "INPUT HISTORY", "SHOWS OR HIDES WHAT EACH PLAYER PRESSED");
        key_add(g, slash, 1, TRK_DISP_INPUTS);
        break;
    case GKB_READOUTS:
        g_begin(g, GK_TEXT, "READOUTS", "SHOWS OR HIDES THE DAMAGE, COMBO AND RULE COUNTERS");
        key_add(g, slash, 1, TRK_DISP_READOUTS);
        break;
    case GKB_MOVELIST:
        g_begin(g, GK_TEXT, "MOVELIST", "OPENS OR CLOSES THE POINT CHARACTER'S MOVES");
        key_add(g, slash, 1, TRK_MOVELIST);
        key_add(g, slash, 1, TRK_MOVELIST_ALT);
        g->flags |= GF_GAP;
        break;
    case GKB_TAKE:
        g_begin(g, GK_TEXT, "TAKE OVER A REPLAY", "IN THE REPLAY VIEWER: PLAY P1 OR P2 YOURSELF, OR START THE TAKEOVER AGAIN");
        key_add(g, slash, 0, TRK_TAKE1);
        key_add(g, slash, 0, TRK_TAKE2);
        key_add(g, slash, 0, TRK_TAKE_RESET);
        break;
    case GKB_PAUSE:
        g_begin(g, GK_TEXT, "TRAINING MENU", "PLAYER 1'S START BUTTON, TAPPED IN THE FIGHT, OPENS THIS MENU");
        key_add_start(g);
        g->flags |= GF_GAP;
        break;
    default:
        g_begin(g, GK_TEXT, "CONTROLS", "THE CONTROLS SCREEN: EVERY PLAYER'S KEYS AND BUTTONS, AND THE SYSTEM OPTIONS");
        key_add(g, slash, 0, TRK_OPTIONS);
        break;
    }
    g->flags |= GF_NOARROW;
}

/* the tab's row r (1 and up; row 0 is the tab line) as the page shows it; 0 when the tab has no such row */
static int game_describe(int tab, int r, GROW* g) {
    char buf[32];
    if (tab == GAME_TAB_MENU) {
        static const char* const modes[] = { "DUMMY", "COMPUTER", "SECOND PLAYER" };
        int cur, pend;
        switch (r) {
        case GMR_RESUME:
            g_act(g, "RESUME", "CLOSES THE MENU AND GOES ON WITH THE FIGHT");
            break;
        case GMR_RESTART:
            g_act(g, "RESTART", "THE FIGHT AGAIN FROM ITS START, WITH THE SAME TEAMS");
            break;
        case GMR_CHARSEL:
            g_act(g, "CHARACTER CHANGE", "BACK TO THE CHARACTER SELECT, STILL IN TRAINING WITH ITS RULES");
            break;
        case GMR_DUMMY:
            cur = nat_get(MVC2_TR_NF_DUMMY_MODE);
            pend = game_dummy_pend < 0 ? cur : game_dummy_pend;
            if (cur < 0 || cur > 2 || pend > 2) {
                g_begin(g, GK_TEXT, "DUMMY CONTROL", "WHO PLAYS THE OTHER SIDE");
                snprintf(g->val, sizeof g->val, "--");
                g->flags |= GF_OFF | GF_NOARROW;
                break;
            }
            g_enum(g, "DUMMY CONTROL", modes[pend], pend, 3,
                   pend != cur ? "LK SWITCHES TO THIS: BACK AT THE CHARACTER SELECT"
                               : (cur == 0 ? "WHO PLAYS THE OTHER SIDE. THE DUMMY'S BEHAVIOUR IS ON THE FIGHT TAB"
                                           : "WHO PLAYS THE OTHER SIDE; LEFT AND RIGHT CHOOSE, LK SWITCHES"));
            break;
        case GMR_EXIT:
            g_act(g, "EXIT TRAINING", "ASKS FIRST, THEN LEAVES TRAINING FOR THE MODE SELECT");
            g->flags |= GF_GAP;
            break;
        default:
            return 0;
        }
        return 1;
    }
    if (tab == GAME_TAB_KEYS) {
        return r >= 1 && r <= GKB_COUNT && (game_keys_row(r - 1, g), 1);
    }
    if (tab == GAME_TAB_DISPLAYS) {
        static const char* const keys[] = { "F12", "CTRL+2", "CTRL+3", "CTRL+4" };
        static const char* const descs[] = {
            "HIT, HURT AND PUSH BOXES ON BOTH TEAMS", "STARTUP, ACTIVE AND RECOVERY OF THE LAST MOVES",
            "WHAT EACH PLAYER PRESSED, NEWEST FIRST", "DAMAGE, COMBO AND THE MOD'S RULE COUNTERS",
        };
        int a = r - 1;
        if (a >= 0 && a < TD_COUNT) {
            g_sw(g, training_displays_label((TD_FLAG)a), training_displays_get((TD_FLAG)a), descs[a]);
            snprintf(g->key, sizeof g->key, "%s", keys[a]);
        } else if (a == DISP_ROW_MOVELIST) {
            g_sw(g, "MOVELIST", training_movelist_is_open(), "THE POINT CHARACTER'S MOVES");
            snprintf(g->key, sizeof g->key, "CTRL+M");
        } else if (a == DISP_ROW_DEFAULTS) {
            g_act(g, "SET TO DEFAULT", "PUTS EVERY DISPLAY BACK TO ITS DEFAULT");
            g->flags |= GF_GAP;
        } else {
            return 0;
        }
        return 1;
    }
    if (tab == GAME_TAB_FIGHT) {
        static const char* const gauges[] = { "NORMAL", "REFILL", "INFINITE" };
        static const char* const damage[] = { "50%", "100%", "150%", "200%" };
        static const char* const speeds[] = { "NORMAL 0", "TURBO 1", "TURBO 2" };
        static const char* const stances[] = { "STAND", "CROUCH", "JUMP", "SUPER JUMP" };
        static const char* const guards[] = { "OFF", "AFTER 1ST HIT", "ALWAYS" };
        int v;
        if (r == GFR_GAUGE) {
            g_enum(g, "GAUGE", gauges[training_fight_gauge()], training_fight_gauge(), 3,
                   "NORMAL: SPENT AS IN A MATCH. REFILL: FILLS BACK UP. INFINITE: NEVER DROPS");
        } else if (r == GFR_LIMITLESS) {
            g_sw(g, "LIMITLESS C-TAGS", training_fight_limitless(),
                 "ON: NO LIMIT OF ONE COUNTER-TAG FOR EACH TEAM MEMBER");
        } else if (r == GFR_MUSIC) {
            g_enum(g, "MUSIC", training_jukebox_label(training_jukebox_get()), training_jukebox_get(),
                   training_jukebox_count(), "STAGE: ITS OWN SONG. THE OTHERS PLAY THAT STAGE'S SONG AT ONCE");
        } else if (r == GFR_DELAY_HYPER) {
            g_sw(g, "DELAY HYPER FREE", nat_get(MVC2_TR_NF_DELAY_HYPER) > 0,
                 "ON: DELAYED HYPER COMBOS ARE FREE OF THEIR USUAL LIMIT");
            g->flags |= GF_GAP;
        } else if (r == GFR_DAMAGE_DISP) {
            g_sw(g, "DAMAGE DISPLAY", nat_get(MVC2_TR_NF_DAMAGE_DISP) > 0, "ON: THE DAMAGE AND THE COMBO ARE SHOWN");
        } else if (r == GFR_MASH) {
            int n = nat_max(MVC2_TR_NF_MASH, 8, 99);
            v = nat_get(MVC2_TR_NF_MASH);
            snprintf(buf, sizeof buf, "%d", v);
            g_enum(g, "MASH LEVEL", buf, v < 0 ? 0 : v, n, "HOW HARD THE COMPUTER MASHES BUTTONS, 0 TO 7");
        } else if (r == GFR_DAMAGE_LEVEL) {
            int n = nat_max(MVC2_TR_NF_DAMAGE_LEVEL, 4, 4);
            v = nat_get(MVC2_TR_NF_DAMAGE_LEVEL);
            g_enum(g, "DAMAGE LEVEL", damage[v < 0 || v >= n ? 1 : v], v < 0 || v >= n ? 1 : v, n,
                   "HOW MUCH DAMAGE HITS DO, AGAINST THE NORMAL AMOUNT");
        } else if (r == GFR_SPEED) {
            int n = nat_max(MVC2_TR_NF_GAME_SPEED, 3, 3);
            v = nat_get(MVC2_TR_NF_GAME_SPEED);
            g_enum(g, "GAME SPEED", speeds[v < 0 || v >= n ? 1 : v], v < 0 || v >= n ? 1 : v, n,
                   "THE GAME'S SPEED, AS THE CHARACTER SELECT'S");
        } else if (r >= GFR_STANCE && r <= GFR_CHANGE) {
            int mode = nat_get(MVC2_TR_NF_DUMMY_MODE);
            if (r == GFR_STANCE) {
                int n = nat_max(MVC2_TR_NF_STANCE, 4, 4);
                v = nat_get(MVC2_TR_NF_STANCE);
                g_enum(g, "DUMMY STANCE", stances[v < 0 || v >= n ? 0 : v], v < 0 || v >= n ? 0 : v, n,
                       "WHAT THE DUMMY DOES ON ITS OWN: STANDS, CROUCHES, JUMPS");
                g->flags |= GF_GAP;
            } else if (r == GFR_GUARD) {
                int n = nat_max(MVC2_TR_NF_GUARD, 3, 3);
                v = nat_get(MVC2_TR_NF_GUARD);
                g_enum(g, "DUMMY GUARD", guards[v < 0 || v >= n ? 0 : v], v < 0 || v >= n ? 0 : v, n,
                       "WHEN THE DUMMY BLOCKS: NEVER, AFTER THE FIRST HIT, OR ALWAYS");
            } else if (r == GFR_AIR_RECOVER) {
                g_sw(g, "AIR RECOVERY", nat_get(MVC2_TR_NF_AIR_RECOVER) > 0, "ON: THE DUMMY RECOVERS IN THE AIR BY ITSELF");
            } else {
                g_sw(g, "DUMMY CHANGE", nat_get(MVC2_TR_NF_DUMMY_CHANGE) > 0,
                     "ON: THE DUMMY CHANGES PARTNER WHEN ITS VITAL IS LOW");
            }
            if (mode != 0) {
                g->flags |= GF_OFF;
                snprintf(g->desc, sizeof g->desc, "ONLY WHEN THE OTHER SIDE IS THE DUMMY (MENU TAB: DUMMY CONTROL)");
            }
        } else if (r == GFR_DEFAULTS) {
            g_act(g, "SET TO DEFAULT", "THE RULES, THE MUSIC AND THE DUMMY'S BEHAVIOUR BACK TO THEIR START");
            g->flags |= GF_GAP;
        } else {
            return 0;
        }
        return 1;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_SCRIPTED) {
        if (r >= DUMMY_A_OPT0 && r < DUMMY_A_DEFAULTS) {
            TDummyOpt opt = (TDummyOpt)(r - DUMMY_A_OPT0);
            int v = training_dummy_get_opt(opt);
            g_enum(g, training_dummy_opt_name(opt), training_dummy_opt_value_label(opt, v), v,
                   training_dummy_opt_count(opt), game_opt_desc(opt));
            g->flags |= (int)game_opt_flags(opt);
        } else if (r == DUMMY_A_DEFAULTS) {
            g_act(g, "SET TO DEFAULT", "TURNS THE WHOLE SCRIPTED DUMMY OFF");
            g->flags |= GF_GAP;
        } else {
            return 0;
        }
        return 1;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_RECORDINGS) {
        int slot = tdrec_cfg.active_slot, frames = training_dummy_rec_slot_frames(slot), i;
        TDRecState st = training_dummy_rec_state();
        int pslot = training_dummy_rec_playing_slot(), pend = training_dummy_rec_trigger_pending();
        switch (r) {
        case DUMMY_B_SLOT:
            g_begin(g, GK_SLOTS, "ACTIVE SLOT", "THE SLOT THAT RECORD AND PLAY USE");
            g->cur = slot;
            for (i = 0; i < TDREC_SLOTS; i++) {
                g->slots |= training_dummy_rec_slot_frames(i) > 0 ? 1u << i : 0u;
            }
            if (st == TDREC_RECORDING && pslot == slot) {
                snprintf(g->ext, sizeof g->ext, "%dF [REC]", frames);
            } else if (st == TDREC_PLAYING && pslot == slot) {
                snprintf(g->ext, sizeof g->ext, "%d/%d [PLAY]", training_dummy_rec_cursor(), training_dummy_rec_play_len());
            } else if (pend) {
                snprintf(g->ext, sizeof g->ext, "%dF [TRIG]", frames);
            } else if (frames > 0) {
                snprintf(g->ext, sizeof g->ext, "%d FRAMES", frames);
            } else {
                snprintf(g->ext, sizeof g->ext, "EMPTY");
            }
            g->ext_lit = st != TDREC_IDLE || pend;
            break;
        case DUMMY_B_REC:
        case DUMMY_B_PLAY: {
            int rec = r == DUMMY_B_REC, active = st == (rec ? TDREC_RECORDING : TDREC_PLAYING);
            g_begin(g, GK_TEXT, active ? (rec ? "STOP REC" : "STOP PLAY") : (rec ? "RECORD" : "PLAY"),
                    "STARTS ONLY IN A LIVE FIGHT: CLOSE THE MENU, THEN THE KEY");
            snprintf(g->val, sizeof g->val, "%s", active ? (rec ? "REC ACTIVE" : "PLAY ACTIVE") : "NEEDS A LIVE FIGHT");
            snprintf(g->key, sizeof g->key, "%s", rec ? "CTRL+R" : "CTRL+P");
            g->flags |= (active ? 0 : GF_OFF) | GF_NOARROW;
            break;
        }
        case DUMMY_B_CLEAR:
            g_act(g, "CLEAR SLOT", "EMPTIES THE ACTIVE SLOT");
            break;
        case DUMMY_B_MODE:
        case DUMMY_B_TIMING:
        case DUMMY_B_TRIGGER: {
            TDRecOpt opt = r == DUMMY_B_MODE ? TDREC_OPT_MODE : (r == DUMMY_B_TIMING ? TDREC_OPT_TIMING : TDREC_OPT_TRIGGER);
            int v = training_dummy_rec_get_opt(opt);
            g_enum(g, r == DUMMY_B_MODE ? "PLAY MODE" : (r == DUMMY_B_TIMING ? "TIMING" : "TRIGGER"),
                   training_dummy_rec_opt_value_label(opt, v), v, training_dummy_rec_opt_count(opt),
                   r == DUMMY_B_MODE ? "HOW PLAYBACK GOES THROUGH THE SLOTS"
                   : (r == DUMMY_B_TIMING ? "WHETHER PLAYBACK KEEPS THE WAIT BEFORE THE FIRST INPUT"
                                          : "WHAT STARTS THE PLAYBACK"));
            g->flags |= r == DUMMY_B_MODE ? GF_GAP : 0;
            break;
        }
        case DUMMY_B_WEIGHT:
            snprintf(buf, sizeof buf, "%d", training_dummy_rec_get_weight(slot));
            g_num(g, "SLOT WEIGHT", buf, training_dummy_rec_get_weight(slot), 0, TDREC_MAX_WEIGHT,
                  "HOW OFTEN WEIGHTED MODE PICKS THE ACTIVE SLOT");
            break;
        case DUMMY_B_EXPORT:
        case DUMMY_B_IMPORT:
            g_begin(g, GK_TEXT, r == DUMMY_B_EXPORT ? "EXPORT (.MVC2D)" : "IMPORT (.MVC2D)",
                    r == DUMMY_B_EXPORT ? "WRITES THE ACTIVE SLOT TO A FILE" : "READS THE ACTIVE SLOT FROM THAT FILE");
            snprintf(g->val, sizeof g->val, "RECORDINGS/SLOT_%d.MVC2D", slot + 1);
            g->flags |= (r == DUMMY_B_EXPORT ? GF_GAP : 0) | GF_NOARROW;
            break;
        default:
            return 0;
        }
        return 1;
    }
    if (tab == GAME_TAB_DUMMY0 + DUMMY_SUB_CHARS) {
        if (r == DUMMY_C_SIDE && cs_count() == 0) {
            g_begin(g, GK_TEXT, "NO STATES", "NO CHARACTER ON EITHER TEAM HAS A STATE TO SET");
            snprintf(g->val, sizeof g->val, "NO CHARACTER ON EITHER TEAM HAS ONE");
            g->flags |= GF_OFF | GF_NOARROW;
        } else if (r == DUMMY_C_SIDE) {
            g_enum(g, "TARGET SIDE", dummy_char_side == 0 ? "P1" : "P2", dummy_char_side, 2,
                   "WHOSE POINT CHARACTER THE ROWS BELOW CHANGE");
        } else if (r >= DUMMY_C_CS0 && r < dummy_c_back()) {
            int kind = cs_kind_at(r - DUMMY_C_CS0), a = 0, b = 0, cur, count;
            if (!training_dummy_query_char_state(dummy_char_side, kind, &a, &b)) {
                g_begin(g, GK_TEXT, dummy_cs_labels[kind - 1], "THE POINT CHARACTER ON THIS SIDE HAS NO SUCH STATE");
                snprintf(g->val, sizeof g->val, "--");
                g->flags |= GF_OFF | GF_NOARROW;
            } else {
                count = char_state_choices(kind, a, &cur);
                g_enum(g, dummy_cs_labels[kind - 1], char_state_value_label(kind, a), cur, count,
                       "THE STATE OF THIS CHARACTER, SET NOW");
            }
            g->flags |= r == DUMMY_C_CS0 ? GF_GAP : 0;
        } else {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* the strip: each tab's short name, its subtitle, and whether it sits in the DUMMY group */
static const struct {
    const char *label, *sub;
    int dummy;
} game_tab_info[GAME_TABS] = {
    [GAME_TAB_MENU] = { "MENU", "THE FIGHT IS PAUSED. HK RESUMES IT", 0 },
    [GAME_TAB_DISPLAYS] = { "DISPLAYS", "WORK IN TRAINING MODE AND REPLAYS", 0 },
    [GAME_TAB_FIGHT] = { "FIGHT", "RULES OF THE TRAINING FIGHT, AND HOW THE DUMMY BEHAVES", 0 },
    [GAME_TAB_DUMMY0 + DUMMY_SUB_SCRIPTED] = { "SCRIPTED", "WHAT THE DUMMY DOES BY ITSELF IN A TRAINING FIGHT", 1 },
    [GAME_TAB_DUMMY0 + DUMMY_SUB_RECORDINGS] = { "RECORDINGS", "EIGHT SLOTS OF RECORDED DUMMY INPUTS", 1 },
    [GAME_TAB_DUMMY0 + DUMMY_SUB_CHARS] = { "CHARACTERS", "STATES OF THE POINT CHARACTER, SET WHILE THE FIGHT IS PAUSED", 1 },
    [GAME_TAB_KEYS] = { "KEYBINDS", "THE TRAINING KEYS AS THEY ARE NOW, PRESSED IN THE FIGHT", 0 },
};

/* the tab strip, with focus while the page's cursor is on its tab line */
static void draw_game_tabs(int tab, int focus) {
    enum { LEFT_X = PX0 + 8, TAB_Y = PY0 + HEAD_H + 8, TAB_H = 21, SP = 1 };
    int widths[GAME_TABS], i, total = 0, avail, extra, x, capw, gx0 = -1, gx1 = -1, gaps = 0;
    /* the strip's line under it: the accent while the tab line has the cursor */
    fillr(PX0 + 1, PY0 + HEAD_H + TABS_H - 1, PW - 2, focus ? 2 : 1, focus ? GC_ACC : GC_LINE);
#if GAME_PAGE_A1A2
    capw = keycap(LEFT_X, TAB_Y + 4, "A1", KC_TEXT, focus, 1);
    keycap(PX0 + PW - 8 - capw, TAB_Y + 4, "A2", KC_TEXT, focus, 1);
#else
    capw = keycap(LEFT_X, TAB_Y + 4, "", KC_LEFT, focus, 1);
    keycap(PX0 + PW - 8 - capw, TAB_Y + 4, "", KC_RIGHT, focus, 1);
#endif
    for (i = 0; i < GAME_TABS; i++) {
        widths[i] = gwidth(game_tab_info[i].label, 1, SP) + 12;
        total += widths[i];
        gaps += i > 0 ? (game_tab_info[i].dummy && game_tab_info[i - 1].dummy ? 4 : 6) : 0;
    }
    avail = PW - 16 - 2 * (capw + 6) - gaps;
    extra = avail > total ? (avail - total) / GAME_TABS : 0;
    extra = extra > 60 ? 60 : extra;
    x = LEFT_X + capw + 6;
    for (i = 0; i < GAME_TABS; i++) {
        int w = widths[i] + extra;
        rrect(x, TAB_Y, w, TAB_H, 5, C_TL | C_TR, i == tab ? GC_ACC : 0x0DFFFFFFu, 0);
        gtext(x + (w - gwidth(game_tab_info[i].label, 1, SP)) / 2, TAB_Y + 7, game_tab_info[i].label,
              i == tab ? GC_INK : GC_MID, 1, SP, -1, 1);
        if (game_tab_info[i].dummy) {
            gx0 = gx0 < 0 ? x : gx0;
            gx1 = x + w;
        }
        x += w + (i + 1 < GAME_TABS && game_tab_info[i].dummy && game_tab_info[i + 1].dummy ? 4 : 6);
    }
    if (gx0 >= 0) {     /* the bracket over the DUMMY group, its name set into the line */
        int ly = TAB_Y - 6, lw = gwidth("DUMMY", 1, SP);
        fillr(gx0, ly, 8, 1, GC_LINE);
        gtext(gx0 + 13, ly - 3, "DUMMY", GC_DIM, 1, SP, -1, 1);
        fillr(gx0 + 18 + lw, ly, gx1 - gx0 - 18 - lw, 1, GC_LINE);
    }
}

/* the colour of a row's label and value */
static uint32_t row_ink(int sel, int off) {
    uint32_t c = 0xFF000000u, sh;
    if (!sel || !off) {
        return sel ? GC_ACC : (off ? GC_OFF : GC_TEXT);
    }
    for (sh = 0; sh < 24; sh += 8) {        /* the accent at .6 over the grey */
        c |= ((((GC_ACC >> sh) & 0xFFu) * 6 + ((GC_OFF >> sh) & 0xFFu) * 4) / 10) << sh;
    }
    return c;
}

static void draw_game_row(const GROW* g, int y, int h, int sel) {
    int sc = h < 18 ? 1 : 2;        /* a crowded tab (many rows in little height) draws its text small */
    int sp = sc == 1 ? 1 : 0;
    int off = (g->flags & GF_OFF) != 0, ty = y + (h - 7 * sc) / 2, sy = y + (h - 7) / 2, i;
    uint32_t ink = row_ink(sel, off), lit = sel ? GC_ACC : GC_TEXT;
    int lx = LABX + ((g->flags & GF_CHILD) ? 16 : 0), ext_r = EXTR;

    if (g->flags & GF_GAP) {
        fillr(LABX, y - 4, EXTR - LABX, 1, GC_RULE);
    }
    if (sel) {
        rrect(PX0 + 4, y, PW - 8, h, 4, C_ALL, GC_TINT, 0);
        fillr(PX0 + 4, y + 2, 3, h - 4, GC_ACC);
    }
    if (g->flags & GF_CHILD) {      /* the corner under its parent */
        fillr(LABX + 3, y - 4, 1, h / 2 + 4, GC_CAP);
        fillr(LABX + 3, y + h / 2, 8, 1, GC_CAP);
    }
    gtext(lx, ty, g->label, ink, sc, sp, ARLX, 1);
    if (g->kind != GK_ACT && !(g->flags & GF_NOARROW) && sel) {
        tri(ARLX, y + h / 2, -1, 5, 5, ink);
        tri(ARRX + 5, y + h / 2, 1, 5, 5, ink);
    }
    if (g->key[0] != 0) {           /* the row's hotkey, at the right end */
        int kw = keycap(0, 0, g->key, KC_TEXT, 0, 0);
        keycap(ext_r - kw, y + (h - 13) / 2, g->key, KC_TEXT, 0, 1);
        ext_r -= kw + 6;
    }
    switch (g->kind) {
    case GK_SW: {
        int cy = y + (h - 12) / 2;
        rrect(VALX, cy, 26, 12, 6, C_ALL, g->cur ? lit : GC_FAINT, 0);
        rrect(VALX + (g->cur ? 16 : 2), cy + 2, 8, 8, 4, C_ALL, g->cur ? 0xFF10142Eu : 0xFFCFD5F5u, 0);
        gtext(VALX + 36, ty, g->val, ink, sc, sp, VALX + VALW, 1);
        break;
    }
    case GK_ENUM:
    case GK_NUM:
        gtext(VALX, ty, g->val, ink, sc, sp, VALX + VALW, 1);
        if (g->kind == GK_ENUM && g->count > 1 && g->count <= GP_PIPS_MAX) {
            int pw = g->count * 10 - 4 <= EXTR - EXTL ? 6 : 5, gap = pw == 6 ? 4 : 3;
            int px = ext_r - (g->count * (pw + gap) - gap);
            for (i = 0; i < g->count; i++) {
                fillr(px + i * (pw + gap), y + (h - pw) / 2, pw, pw, i == g->cur ? lit : GC_FAINT);
            }
        } else if (g->kind == GK_ENUM || g->hi - g->lo >= 20) {
            int cnt = g->kind == GK_ENUM ? g->count - 1 : g->hi - g->lo;
            int v = g->kind == GK_ENUM ? g->cur : g->cur - g->lo;
            int bx = ext_r - GP_BAR_W, fw = cnt > 0 && v > 0 ? GP_BAR_W * v / cnt : 0;
            fillr(bx, y + (h - 6) / 2, GP_BAR_W, 6, GC_FAINT);
            fillr(bx, y + (h - 6) / 2, fw, 6, lit);
        }
        break;
    case GK_SLOTS:
        for (i = 0; i < TDREC_SLOTS; i++) {
            int bx = VALX + i * 22, by = y + (h - 14) / 2, full = (g->slots >> i & 1u) != 0, cur = i == g->cur;
            char n[2] = { (char)('1' + i), 0 };
            if (full) {
                fillr(bx, by, 18, 14, GC_FAINT);
            }
            frame_rect(bx, by, 18, 14, cur ? 2 : 1, cur ? GC_ACC : 0x4DFFFFFFu);
            gtext(bx + 6, by + 4, n, cur ? GC_ACC : (full ? GC_TEXT : GC_DIM), 1, 0, -1, 1);
        }
        break;
    case GK_TEXT:
        gtext(VALX, sy, g->val, off ? GC_OFF : GC_DIM, 1, 1, ext_r - 4, 1);
        break;
    default:
        break;
    }
    if (g->ext[0] != 0) {
        gtext(ext_r - gwidth(g->ext, 1, 1), sy, g->ext, g->ext_lit ? GC_ACC : GC_DIM, 1, 1, -1, 1);
    }
}

static void draw_game_page(int tab, int sel_row) {
    enum { ROWS_Y = PY0 + HEAD_H + TABS_H + SUB_H, ROWS_H = PH - HEAD_H - TABS_H - SUB_H - DESC_H - FOOT_H, GROWS_MAX = 40 };
    static GROW rows[GROWS_MAX];
    static const struct {
        int kind;
        const char *cap, *label;
    } keys[] = { { KC_UPDOWN, "", "CHOOSE" }, { KC_LEFTRIGHT, "", "CHANGE" }, { KC_TEXT, "LK", "SELECT" },
                 { KC_TEXT, "HK", "RESUME" } };
    GROW* selg = NULL;
    int n = menu_game_rows(tab) - 1, i, k, gaps = 0, pitch = ROW_H, y, fx, focus = sel_row <= 0;
    int desc_y = PY0 + PH - FOOT_H - DESC_H, foot_y = PY0 + PH - FOOT_H + (FOOT_H - 13) / 2;
    const char* desc = "";

    /* the fight dimmed, and the glass over it; the title bar */
    fillr(0, 0, dst_w, dst_h, 0x73000000u);
    rrect(PX0, PY0, PW, PH, 10, C_ALL, GC_PANEL, GC_EDGE);
    fillr(PX0 + 14, PY0 + 8, 8, 16, GC_ACC);
    gtext(PX0 + 32, PY0 + 9, "TRAINING OPTIONS", GC_TEXT, 2, 0, -1, 1);
    if (tab == GAME_TAB_DISPLAYS || (tab >= GAME_TAB_DUMMY0 && tab < GAME_TAB_KEYS)) {
        gtext(PX0 + PW - 14 - gwidth("ALSO IN F1", 1, 1), PY0 + 13, "ALSO IN F1", GC_DIM, 1, 1, -1, 1);
    }
    draw_game_tabs(tab, focus);
    gtext(PX0 + 14, PY0 + HEAD_H + TABS_H + 6, game_tab_info[tab].sub, GC_DIM, 1, 1, PX0 + PW - 14, 1);

    /* the rows */
    n = n > GROWS_MAX ? GROWS_MAX : n;
    for (i = 0; i < n; i++) {
        if (!game_describe(tab, i + 1, &rows[i])) {
            g_act(&rows[i], "", "");
        }
        gaps += (rows[i].flags & GF_GAP) != 0;
    }
    if (n * ROW_H + gaps * ROW_GAP > ROWS_H) {      /* more rows than fit: the rows and the gaps shrink */
        pitch = (ROWS_H - gaps * (ROW_GAP / 2)) / (n > 0 ? n : 1);
        pitch = pitch < ROW_MIN_H ? ROW_MIN_H : pitch;
    }
    for (i = 0, y = ROWS_Y; i < n; i++) {
        y += (rows[i].flags & GF_GAP) ? (pitch < ROW_H ? ROW_GAP / 2 : ROW_GAP) : 0;
        draw_game_row(&rows[i], y, pitch < ROW_H ? pitch : ROW_H, i + 1 == sel_row);
        selg = i + 1 == sel_row ? &rows[i] : selg;
        y += pitch;
    }

    /* the chosen row's line (an action's message while there is one), and the footer's keys */
    desc = dummy_msg[0] != 0 ? dummy_msg : (selg != NULL ? selg->desc : "LEFT AND RIGHT CHANGE THE TAB");
    fillr(PX0 + 14, desc_y, PW - 28, 1, GC_LINE);
    gtext(PX0 + 14, desc_y + 9, desc, dummy_msg[0] != 0 ? GC_ACC : GC_SOFT, 1, 1, PX0 + PW - 14, 1);
    rrect(PX0 + 1, PY0 + PH - FOOT_H, PW - 2, FOOT_H - 1, 9, C_BL | C_BR, 0x0FFFFFFFu, 0);
    for (k = 0, fx = PX0 + 14; k < 4; k++) {
        fx += keycap(fx, foot_y, keys[k].cap, keys[k].kind, 0, 1) + 5;
        fx = gtext(fx, foot_y + 3, k == 1 && focus ? "PAGE" : keys[k].label, GC_MID, 1, 1, -1, 1) + 11;
    }
#if GAME_PAGE_A1A2
    fx += keycap(fx, foot_y, "A1", KC_TEXT, 0, 1) + 3;
    fx += keycap(fx, foot_y, "A2", KC_TEXT, 0, 1) + 5;
    gtext(fx, foot_y + 3, "PAGE", GC_MID, 1, 1, -1, 1);
#endif
}

void menu_game_draw(uint32_t* argb, int w, int h) {
    if (argb == NULL || !menu_game_shown()) {
        return;
    }
    dst = argb, dst_w = w, dst_h = h;
    if (game_tab >= 0 && game_tab < GAME_TABS) {
        draw_game_page(game_tab, game_row);
    }
}

/* 1 when it took the event */
int menu_event(const SDL_Event* e) {
    if (!open_) {
        int pl;
        if (e->type == SDL_EVENT_KEY_DOWN && key_scancode(e) == SDL_SCANCODE_F1 && !e->key.repeat) {
            open_ = 1, page = 0, player = 0, row = 0, waiting = 0;
            return 1;
        }
        if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && (pl = input_pad_player(e->gbutton.which)) >= 0 &&
            input_menu_combo(pl)) {
            open_ = 1, page = 0, player = pl, row = 0, waiting = 0;
            return 1;
        }
        return 0;
    }
#ifdef MVC2_NETPLAY
    if (netmenu_active()) {
        return netmenu_event(e);
    }
#endif
    if (waiting) {
        BINDING b = { BIND_NONE, 0, 0 };
        if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
            if (key_scancode(e) == SDL_SCANCODE_ESCAPE) {
                waiting = 0;
                return 1;
            }
            b.type = BIND_KEY, b.code = key_scancode(e);
        } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
            b.type = BIND_BUTTON, b.code = e->gbutton.button;
        } else if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (e->gaxis.value > 24000 || e->gaxis.value < -24000)) {
            b.type = BIND_AXIS, b.code = e->gaxis.axis, b.dir = e->gaxis.value < 0 ? -1 : 1;
        }
        if (b.type != BIND_NONE) {
            take(&b);
        }
        return e->type != SDL_EVENT_QUIT;
    }
    if (e->type == SDL_EVENT_KEY_DOWN) {
        SDL_Scancode k = key_scancode(e);
        if (k == SDL_SCANCODE_F1 && !e->key.repeat) {
            close_menu();
            return 1;
        }
        act(k == SDL_SCANCODE_UP, k == SDL_SCANCODE_DOWN, k == SDL_SCANCODE_LEFT, k == SDL_SCANCODE_RIGHT,
            (k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_KP_ENTER) && !e->key.repeat,
            k == SDL_SCANCODE_DELETE || k == SDL_SCANCODE_BACKSPACE,
            k == SDL_SCANCODE_ESCAPE && !e->key.repeat);
    } else if (e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        int b = e->gbutton.button;
        if (page == 3 && (b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER || b == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) {
            switch_dummy_subpage(b == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER ? -1 : 1);
            return 1;
        }
        act(b == SDL_GAMEPAD_BUTTON_DPAD_UP, b == SDL_GAMEPAD_BUTTON_DPAD_DOWN,
            b == SDL_GAMEPAD_BUTTON_DPAD_LEFT, b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT, b == SDL_GAMEPAD_BUTTON_SOUTH,
            b == SDL_GAMEPAD_BUTTON_WEST, b == SDL_GAMEPAD_BUTTON_EAST);
    } else if (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
               (e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX || e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) {
        int way = e->gaxis.value > 24000 ? 1 : e->gaxis.value < -24000 ? -1 : 0;
        int* last = &nav_axis[e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY];
        if (way != *last && way != 0) {
            int y = e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY;
            act(y && way < 0, y && way > 0, !y && way < 0, !y && way > 0, 0, 0, 0);
        }
        *last = way;
    }
    return e->type != SDL_EVENT_QUIT;
}
