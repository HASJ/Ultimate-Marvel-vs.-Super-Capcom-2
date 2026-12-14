/* sound_render: one of the game's sounds made into samples without the game, by the PC port's own sound code
 * (ports/port/snd: the emulated AICA and sound CPU running the disc's AICADRV.BIN). The sound bank is loaded as the game
 * loads it, the game's request for the sound is made, and what comes out is collected. Nothing is played here and no
 * device is opened. One thread at a time: the sound hardware is one, and it is kept between calls. */
#ifndef MVC2TOOLS_SOUND_RENDER_H
#define MVC2TOOLS_SOUND_RENDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sound_names.h"

#define SOUND_RENDER_RATE 44100
#define SOUND_RENDER_SECONDS 6 /* a sound that goes on (a loop) is cut here */

typedef struct {
    int16_t *pcm;  /* stereo, interleaved; owned */
    size_t frames; /* stereo sample frames */
} SoundClip;

/* The voice no of char_id's bank (PLxx_VOI.BIN), or the shared effect no (SE_COMN.BIN), from the disc folder. Two calls
 * for one sound can differ by a few samples of timing, so compare no clips byte for byte. A number that plays nothing (an
 * empty entry, the bank's dummy sample) is true with no frames. False with *err (malloc'ed): the number is out of range,
 * a file of the disc is missing or is not a bank, or the driver did not start. */
bool sound_render_clip(const char *disc_dir, int char_id, SoundKind kind, int no, SoundClip *out, char **err);
void sound_clip_free(SoundClip *clip);
/* The clip as the bytes of a WAV file (16-bit stereo), malloc'ed; *len its length. */
unsigned char *sound_render_wav(const SoundClip *clip, size_t *len);

#endif
