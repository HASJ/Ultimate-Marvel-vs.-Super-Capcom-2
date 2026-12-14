/* sound_names: the names of the sounds a frame or the code asks for, kept in text files of tools/move_editor/sound_names/.
 *
 * What the number is (src/sound.c, src/voice_tbl.c, src/pl_char.c):
 *
 *   - A frame's `se` field (cg_se), played when the frame starts by cg_se_req: 0 none; 1 to 63 a voice, number se of the
 *     character's own bank (PLxx_VOI.BIN); 64 to 127 nothing; 0x80 to 0xD0 (128 to 208) the shared sound effect se - 0x80,
 *     0 to 80, of SE_COMN.BIN; 209 to 255 nothing.
 *   - The code asks with pl_voice_req(work, no), no 0 to 63 (above that nothing), a voice of the bank of the work's
 *     character, and with pl_se_req(work, no), the shared effect no.
 *   - A voice number is one line per character: the same number is another recording in another bank. The code asks every
 *     character for some numbers at the same moments (0 when knocked out, 1 or 2 when a knockdown hurts, 42 and 43 when
 *     hit and in other shared moves), so where a bank has a sound there it is the same kind in each. With the test menu's
 *     voice type 1 the number goes through the character's voice_tbl first (another number, or none).
 *   - A character's bank has a table of 44 to 58 voice numbers (0 to 43 in most), SE_COMN.BIN one of effects 0 to 80. A
 *     number past the table plays nothing, and so do many within it: an empty entry, or one that names the bank's dummy
 *     sample (1288 of the 2534 voice numbers of the 56 characters and 17 of the 81 effects). sound_names_bank_silent says
 *     which.
 *
 * A names file is one line per sound, "<number> <source> <name>" (the separators are spaces or tabs): source "use" for a
 * name derived from where the sound is used, which nobody has heard, and "heard" for one a person confirmed. A line that
 * starts with "#" is a comment and stays with the line above it (above the first sound: with the file). The generator
 * (cmd/gen_sound_names.c) writes the comments "# used by: ..." and "# silent: ..." and replaces them; it never changes a
 * "heard" name. A "use" name "empty" is a number that plays nothing and that nothing was found to use.
 * The voices of character XX are in char_XX.txt, the shared effects in effects.txt. */
#ifndef MVC2TOOLS_SOUND_NAMES_H
#define MVC2TOOLS_SOUND_NAMES_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

#define SOUND_NAMES_DIR "tools/move_editor/sound_names" /* under the repository's root */
#define SOUND_NAMES_EFFECTS (-1)                        /* the char_id of the shared effects' file */
#define SOUND_NAMES_VOICE_MAX 63                        /* the highest voice the code can ask for */
#define SOUND_NAMES_EFFECT_MAX 80                       /* the highest effect a frame can ask for */
#define SOUND_NAMES_NAME_MAX 60                         /* a name typed by a person, in bytes */
#define SOUND_NAMES_DISC_DIR "ports/build-dist/disc"    /* under the repository's root: where the banks are */
#define SOUND_NAMES_SILENT "# silent:"                  /* the start of the generator's comment on a silent number */

typedef enum { SOUND_NONE, SOUND_VOICE, SOUND_EFFECT } SoundKind;

/* What a frame's se value asks for; *no is the voice or effect number (0 for SOUND_NONE). */
SoundKind sound_names_kind(long long se, int *no);

typedef struct {
    int no;
    bool heard;    /* a person confirmed the name */
    char *name;
    char *notes;   /* the comment lines under it, each ended with '\n'; "" none */
} SoundName;

typedef struct {
    char *head; /* the comment lines above the first sound, each ended with '\n'; "" none */
    VEC(SoundName) v;
} SoundNames;

void sound_names_init(SoundNames *n);
void sound_names_free(SoundNames *n);
/* The file of a character's voices (char_id 0 to 0x3a) or of the effects (SOUND_NAMES_EFFECTS) in dir. Malloc'ed. */
char *sound_names_path(const char *dir, int char_id);
/* Reads a names file over *out (initialised or zeroed). A missing file is an empty table and true. False with *err
 * (malloc'ed) on a file that cannot be read or a line that is not a comment, blank or a sound; *out is then empty. */
bool sound_names_load(const char *path, SoundNames *out, char **err);
/* The file's text, malloc'ed. */
char *sound_names_render(const SoundNames *n);
/* Writes the file through a temporary file renamed over it, making its folder. False with *err (malloc'ed). */
bool sound_names_save(const char *path, const SoundNames *n, char **err);
const SoundName *sound_names_get(const SoundNames *n, int no); /* NULL: the file has no line for it */
/* Sets or adds the line for no (kept in number order); notes NULL keeps the ones it has. */
void sound_names_set(SoundNames *n, int no, bool heard, const char *name, const char *notes);
/* The generator's table put into the file's: a "heard" name stays, every other line takes the generated name, and the
 * "# used by:" and "# silent:" comments are the generated ones (other comments stay). A line the generator has nothing
 * for stays. */
void sound_names_merge(SoundNames *file, const SoundNames *generated);
/* A person's name for one sound: reads the file of char_id in dir, sets the line "heard" and writes it. The name is
 * trimmed; control characters become spaces. False with *err (malloc'ed) on an empty or too long name, or a file that
 * cannot be read or written. */
bool sound_names_rename(const char *dir, int char_id, int no, const char *name, char **err);

/* The sound numbers a bank file (PLxx_VOI.BIN, SE_COMN.BIN) has an entry for: the table of sounds of its DTPK header, the
 * entry of requests 0xA9 (side 1). An entry can still play nothing (see above). Appends them to *out in order. False with *err (malloc'ed) when
 * the file cannot be read or has no such table. Nothing is decoded. */
typedef VEC(int) SoundNumbers;
bool sound_names_bank_numbers(const char *path, SoundNumbers *out, char **err);

/* The bank file of a character's voices (PLxx_VOI.BIN) or of the effects (SE_COMN.BIN) in disc_dir. Malloc'ed. */
char *sound_names_bank_path(const char *disc_dir, int char_id);
typedef struct {
    bool no[256]; /* true: a request of this number plays nothing */
} SoundSilent;
/* Which numbers of that bank file play nothing, read from its data as the driver reads it: no entry (or a number past
 * the table), or an entry whose events start no sample but the bank's silent one. Nothing is decoded or rendered. A
 * number whose entry holds anything this does not know is not called silent. False with *err (malloc'ed) when the file
 * cannot be read or is not such a bank; *out is then all false. */
bool sound_names_bank_silent(const char *path, int char_id, SoundSilent *out, char **err);

#endif
