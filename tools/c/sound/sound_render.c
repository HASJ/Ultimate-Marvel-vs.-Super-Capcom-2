/* sound_render: see sound_render.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "snd.h"
#include "sound_render.h"
#include "util.h"

/* snd_nl.c, the NAOMI library's calls as the game makes them */
int32_t nlsndInit(const void *driver, int32_t mode);
int32_t nlsndPackLoad(const void *pack, int32_t port);
int32_t nlsndPackFree(int32_t port);
int32_t nlsndSeqRequest(uint32_t request);
int32_t nlsndSystemControl(uint16_t pack, uint32_t command, int32_t param);
int32_t nlsndControlChange(uint32_t pack, uint32_t midich, uint32_t command, int32_t param);

/* src/sound.c: the ports the game loads the banks at, its requests and their banks */
#define PORT_COMMON 1
#define PORT_VOICE 2
#define ALL_SOUND_OFF 0x0100a0
#define MIDI_PAN 0x002ab0
#define SEQ_SE 0xa9
#define BANK_COMMON 0x3c
#define BOARD_NAOMI 0x200 /* src/system.c starts the driver so: 8 MB of sound RAM */

#define QUIET 8          /* a sample this near zero is silence */
#define SILENT_FRAMES 30 /* so many silent game frames after a sound end it */
#define WAIT_FRAMES 120  /* a sound that has not begun by then has none */

static int started;    /* 0 not yet, 1 the driver runs with the shared effects, -1 it could not */
static int voice_char = -1;

static unsigned char *read_bank(const char *disc_dir, const char *name, char **err)
{
    char *path = util_path_join(disc_dir, name);
    size_t len = 0;
    unsigned char *bytes = util_read_bytes(path, &len);
    uint32_t size = 0;
    if (bytes && len >= 16 && !memcmp(bytes, "DTPK", 4)) memcpy(&size, bytes + 8, 4);
    if (!bytes || !size || size > len) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s: %s", path, bytes ? "is not a sound bank" : "cannot be read");
        *err = sb_take(&sb);
        free(bytes);
        bytes = NULL;
    }
    free(path);
    return bytes;
}

static bool start(const char *disc_dir, char **err)
{
    if (started > 0) return true;
    if (!snd_enabled()) {
        *err = util_xstrdup("the sound is off (MVC2_SOUND, or a test run's environment)");
        return false;
    }
    char *path = util_path_join(disc_dir, "AICADRV.BIN");
    size_t len = 0;
    unsigned char *driver = util_read_bytes(path, &len);
    if (!driver || len < 0x100) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s: cannot be read", path);
        *err = sb_take(&sb);
        free(driver);
        free(path);
        return false;
    }
    free(path);
    unsigned char *common = read_bank(disc_dir, "SE_COMN.BIN", err);
    if (!common) {
        free(driver);
        return false;
    }
    int32_t init = nlsndInit(driver, BOARD_NAOMI), load = init == 0 ? nlsndPackLoad(common, PORT_COMMON) : 0;
    free(common);
    free(driver);
    bool ok = init == 0 && load == 0;
    started = ok ? 1 : -1;
    if (!ok) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "the sound driver did not start (start %d, shared effects %d)", (int)init, (int)load);
        *err = sb_take(&sb);
    }
    return ok;
}
static bool load_voices(const char *disc_dir, int char_id, char **err)
{
    if (voice_char == char_id) return true;
    char name[32];
    snprintf(name, sizeof name, "PL%02X_VOI.BIN", (unsigned)char_id);
    unsigned char *bank = read_bank(disc_dir, name, err);
    if (!bank) return false;
    if (voice_char >= 0) nlsndPackFree(PORT_VOICE);
    voice_char = -1;
    bool ok = nlsndPackLoad(bank, PORT_VOICE) == 0;
    free(bank);
    if (ok) voice_char = char_id;
    else *err = util_xstrdup("the voice bank did not load");
    return ok;
}

/* every sound stopped, and a few frames for the driver to do it */
static void silence(void)
{
    const int16_t *out;
    nlsndSystemControl(0, ALL_SOUND_OFF, 0);
    for (int i = 0; i < 8; i++) snd_frame(&out);
}

bool sound_render_clip(const char *disc_dir, int char_id, SoundKind kind, int no, SoundClip *out, char **err)
{
    *out = (SoundClip){0};
    *err = NULL;
    if ((kind != SOUND_VOICE && kind != SOUND_EFFECT) || no < 0 || no > 0xFF || char_id < 0 || char_id > 0xFF) {
        *err = util_xstrdup("no sound of that number");
        return false;
    }
    if (!start(disc_dir, err) || (kind == SOUND_VOICE && !load_voices(disc_dir, char_id, err))) return false;
    silence();
    int port = kind == SOUND_VOICE ? PORT_VOICE : PORT_COMMON;
    nlsndControlChange((uint32_t)port, 16, MIDI_PAN, 0);
    uint32_t bank = kind == SOUND_VOICE ? (uint32_t)char_id : BANK_COMMON;
    nlsndSeqRequest((uint32_t)no << 16 | bank << 8 | SEQ_SE);

    size_t cap = (size_t)SOUND_RENDER_SECONDS * SOUND_RENDER_RATE, n = 0, first = 0, last = 0;
    int16_t *pcm = util_xmalloc(cap * 2 * sizeof *pcm);
    bool heard = false;
    int quiet = 0;
    for (int frame = 0; n < cap; frame++) {
        const int16_t *samples;
        size_t got = (size_t)snd_frame(&samples);
        if (!got) break;
        if (got > cap - n) got = cap - n;
        memcpy(pcm + n * 2, samples, got * 2 * sizeof *pcm);
        bool loud = false;
        for (size_t i = n; i < n + got; i++) {
            if (abs(pcm[i * 2]) <= QUIET && abs(pcm[i * 2 + 1]) <= QUIET) continue;
            if (!heard) first = i;
            heard = loud = true;
            last = i;
        }
        n += got;
        quiet = loud ? 0 : quiet + 1;
        if ((heard && quiet >= SILENT_FRAMES) || (!heard && frame >= WAIT_FRAMES)) break;
    }
    silence();
    if (!heard) {
        free(pcm);
        return true;
    }
    out->frames = last + 1 - first;
    memmove(pcm, pcm + first * 2, out->frames * 2 * sizeof *pcm);
    out->pcm = pcm;
    return true;
}

void sound_clip_free(SoundClip *clip)
{
    free(clip->pcm);
    *clip = (SoundClip){0};
}

static void put32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

unsigned char *sound_render_wav(const SoundClip *clip, size_t *len)
{
    uint32_t data = (uint32_t)(clip->frames * 4);
    unsigned char *w = util_xmalloc(44 + (size_t)data);
    memcpy(w, "RIFF", 4);
    put32(w + 4, 36 + data);
    memcpy(w + 8, "WAVEfmt ", 8);
    put32(w + 16, 16);
    put32(w + 20, 1 | 2u << 16); /* PCM, 2 channels */
    put32(w + 24, SOUND_RENDER_RATE);
    put32(w + 28, SOUND_RENDER_RATE * 4);
    put32(w + 32, 4 | 16u << 16); /* bytes a frame, bits a sample */
    memcpy(w + 36, "data", 4);
    put32(w + 40, data);
    memcpy(w + 44, clip->pcm, data); /* little-endian, as the machine */
    *len = 44 + (size_t)data;
    return w;
}
