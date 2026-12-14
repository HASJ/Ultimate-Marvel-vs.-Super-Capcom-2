/* sound_names: the names files of the game's sounds. See sound_names.h for the number's meaning and the format. */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "sound_names.h"

#define USED_BY "# used by:"

SoundKind sound_names_kind(long long se, int *no)
{
    *no = 0;
    if (se >= 1 && se <= SOUND_NAMES_VOICE_MAX) {
        *no = (int)se;
        return SOUND_VOICE;
    }
    if (se >= 0x80 && se - 0x80 <= SOUND_NAMES_EFFECT_MAX) {
        *no = (int)se - 0x80;
        return SOUND_EFFECT;
    }
    return SOUND_NONE;
}

void sound_names_init(SoundNames *n)
{
    memset(n, 0, sizeof *n);
    n->head = util_xstrdup("");
}

void sound_names_free(SoundNames *n)
{
    free(n->head);
    for (size_t i = 0; i < n->v.n; i++) {
        free(n->v.v[i].name);
        free(n->v.v[i].notes);
    }
    VEC_FREE(&n->v);
    n->head = NULL;
}

char *sound_names_path(const char *dir, int char_id)
{
    char name[32];
    if (char_id == SOUND_NAMES_EFFECTS) snprintf(name, sizeof name, "effects.txt");
    else snprintf(name, sizeof name, "char_%02x.txt", char_id);
    return util_path_join(dir, name);
}

static const SoundName *find(const SoundNames *n, int no)
{
    for (size_t i = 0; i < n->v.n; i++) {
        if (n->v.v[i].no == no) return &n->v.v[i];
    }
    return NULL;
}

const SoundName *sound_names_get(const SoundNames *n, int no)
{
    return find(n, no);
}

void sound_names_set(SoundNames *n, int no, bool heard, const char *name, const char *notes)
{
    size_t at = 0;
    while (at < n->v.n && n->v.v[at].no < no) at++;
    if (at < n->v.n && n->v.v[at].no == no) {
        SoundName *e = &n->v.v[at];
        char *copy = util_xstrdup(name); /* name and notes may be the entry's own */
        free(e->name);
        e->name = copy;
        e->heard = heard;
        if (notes) {
            char *notes_copy = util_xstrdup(notes);
            free(e->notes);
            e->notes = notes_copy;
        }
        return;
    }
    SoundName e = {no, heard, util_xstrdup(name), util_xstrdup(notes ? notes : "")};
    VEC_PUSH(&n->v, e);
    memmove(&n->v.v[at + 1], &n->v.v[at], (n->v.n - 1 - at) * sizeof e);
    n->v.v[at] = e;
}

/* "<number> <use|heard> <name>"; false when the line is not that */
static bool parse_line(const char *line, int *no, bool *heard, char **name)
{
    const char *p = line;
    if (!isdigit((unsigned char)*p)) return false;
    long v = 0;
    while (isdigit((unsigned char)*p)) {
        v = v * 10 + (*p++ - '0');
        if (v > 255) return false;
    }
    if (*p != ' ' && *p != '\t') return false;
    while (*p == ' ' || *p == '\t') p++;
    if (!strncmp(p, "heard", 5) && (p[5] == ' ' || p[5] == '\t')) {
        *heard = true;
        p += 5;
    } else if (!strncmp(p, "use", 3) && (p[3] == ' ' || p[3] == '\t')) {
        *heard = false;
        p += 3;
    } else {
        return false;
    }
    char *text = util_py_strip(p);
    if (!*text) {
        free(text);
        return false;
    }
    *no = (int)v;
    *name = text;
    return true;
}

static void append(char **s, const char *line)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, *s);
    sb_puts(&sb, line);
    sb_putc(&sb, '\n');
    free(*s);
    *s = sb_take(&sb);
}

static char *error_of(const char *path, const char *what)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s: %s", path, what);
    return sb_take(&sb);
}

bool sound_names_load(const char *path, SoundNames *out, char **err)
{
    sound_names_free(out);
    sound_names_init(out);
    if (!util_file_exists(path)) return true;
    size_t len = 0;
    unsigned char *bytes = util_read_bytes(path, &len);
    if (!bytes) {
        if (err) *err = error_of(path, "cannot be read");
        return false;
    }
    char *text = util_xstrndup((const char *)bytes, len);
    free(bytes);
    StrList lines = util_py_splitlines(text, false);
    free(text);
    bool ok = true;
    for (size_t i = 0; i < lines.n && ok; i++) {
        const char *line = lines.v[i];
        if (i == 0 && !strncmp(line, "\xef\xbb\xbf", 3)) line += 3; /* an editor's byte order mark */
        char *bare = util_py_strip(line);
        int no = 0;
        bool heard = false;
        char *name = NULL;
        if (!*bare) {
            /* a blank line means nothing */
        } else if (*bare == '#') {
            append(out->v.n ? &out->v.v[out->v.n - 1].notes : &out->head, bare);
        } else if (parse_line(bare, &no, &heard, &name) && !find(out, no)) {
            SoundName e = {no, heard, name, util_xstrdup("")};
            VEC_PUSH(&out->v, e); /* in the file's order: a person's order is kept */
        } else {
            free(name);
            ok = false;
            if (err) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s: line %zu is not \"<number> use|heard <name>\", or repeats a number", path, i + 1);
                *err = sb_take(&sb);
            }
        }
        free(bare);
    }
    strlist_free(&lines);
    if (!ok) {
        sound_names_free(out);
        sound_names_init(out);
    }
    return ok;
}

char *sound_names_render(const SoundNames *n)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, n->head ? n->head : "");
    for (size_t i = 0; i < n->v.n; i++) {
        const SoundName *e = &n->v.v[i];
        sb_printf(&sb, "%d\t%s\t%s\n%s", e->no, e->heard ? "heard" : "use", e->name, e->notes);
    }
    return sb_take(&sb);
}

bool sound_names_save(const char *path, const SoundNames *n, char **err)
{
    char *dir = util_xstrdup(path);
    char *cut = dir + strlen(dir);
    while (cut > dir && cut[-1] != '/' && cut[-1] != '\\') cut--;
    if (cut > dir) {
        cut[-1] = '\0';
        util_mkdirs(dir);
    }
    free(dir);
    char *text = sound_names_render(n);
    StrBuf tmp;
    sb_init(&tmp);
    sb_printf(&tmp, "%s.%lu.tmp", path, (unsigned long)GetCurrentProcessId());
    bool ok = util_write_bytes(tmp.s, text, strlen(text)) && MoveFileExA(tmp.s, path, MOVEFILE_REPLACE_EXISTING);
    if (!ok) {
        DeleteFileA(tmp.s);
        if (err) *err = error_of(path, "cannot be written");
    }
    sb_free(&tmp);
    free(text);
    return ok;
}

void sound_names_merge(SoundNames *file, const SoundNames *generated)
{
    if (generated->head && *generated->head && !*file->head) {
        free(file->head);
        file->head = util_xstrdup(generated->head);
    }
    for (size_t i = 0; i < generated->v.n; i++) {
        const SoundName *g = &generated->v.v[i];
        const SoundName *old = find(file, g->no);
        if (!old) {
            sound_names_set(file, g->no, g->heard, g->name, g->notes);
            continue;
        }
        StrBuf notes;
        sb_init(&notes);
        sb_puts(&notes, g->notes);
        StrList kept = util_py_splitlines(old->notes, false);
        for (size_t k = 0; k < kept.n; k++) {
            if (!util_startswith(kept.v[k], USED_BY) && !util_startswith(kept.v[k], SOUND_NAMES_SILENT))
                sb_printf(&notes, "%s\n", kept.v[k]);
        }
        strlist_free(&kept);
        sound_names_set(file, g->no, old->heard, old->heard ? old->name : g->name, notes.s);
        sb_free(&notes);
    }
}

bool sound_names_rename(const char *dir, int char_id, int no, const char *name, char **err)
{
    char *clean = util_xstrdup(name);
    for (char *p = clean; *p; p++) {
        if ((unsigned char)*p < 0x20 || *p == 0x7f) *p = ' ';
    }
    char *trimmed = util_py_strip(clean);
    free(clean);
    if (!*trimmed || strlen(trimmed) > SOUND_NAMES_NAME_MAX) {
        if (err) *err = util_xstrdup(*trimmed ? "the name is longer than 60 bytes" : "the name is empty");
        free(trimmed);
        return false;
    }
    char *path = sound_names_path(dir, char_id);
    SoundNames n = {0};
    bool ok = sound_names_load(path, &n, err);
    if (ok) {
        sound_names_set(&n, no, true, trimmed, NULL);
        ok = sound_names_save(path, &n, err);
    }
    sound_names_free(&n);
    free(path);
    free(trimmed);
    return ok;
}

static uint32_t le32(const unsigned char *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* The pack's table of sounds (the driver's sound_start, ports/port/snd/snd_drv.c): at the offset the header holds at
 * 0x2C, a count byte n and n + 1 words; a word's high half is the request's first two bytes (0xA9 or 0xAA, the side,
 * then the bank), its low half the offset in the table of a list: a count byte m and m + 1 words, one per sound number,
 * 0 none. */
bool sound_names_bank_numbers(const char *path, SoundNumbers *out, char **err)
{
    size_t len = 0;
    unsigned char *b = util_read_bytes(path, &len);
    if (!b) {
        if (err) *err = error_of(path, "cannot be read");
        return false;
    }
    bool found = false;
    if (len >= 0x30 && !memcmp(b, "DTPK", 4)) {
        size_t table = le32(b + 0x2C);
        if (table >= 0x30 && table + 4 <= len) {
            size_t n = b[table];
            for (size_t k = 0; k <= n && table + 8 + k * 4 <= len && !found; k++) {
                uint32_t entry = le32(b + table + 4 + k * 4);
                if (entry >> 24 != 0xA9) continue;
                size_t list = table + (entry & 0xFFFF);
                if (list + 4 > len) break;
                size_t max = b[list];
                if (list + 8 + max * 4 > len) break;
                for (size_t v = 0; v <= max; v++) {
                    if (le32(b + list + 4 + v * 4)) VEC_PUSH(out, (int)v);
                }
                found = true;
            }
        }
    }
    free(b);
    if (!found && err) *err = error_of(path, "has no table of sounds");
    return found;
}

char *sound_names_bank_path(const char *disc_dir, int char_id)
{
    char name[32];
    if (char_id == SOUND_NAMES_EFFECTS) snprintf(name, sizeof name, "SE_COMN.BIN");
    else snprintf(name, sizeof name, "PL%02X_VOI.BIN", (unsigned)char_id);
    return util_path_join(disc_dir, name);
}

/* What silence is read from: the bank's drum kit (header 0x30), which gives each note its voice, and its samples
 * (header 0x3C). Offsets into the file. */
typedef struct {
    const unsigned char *b;
    size_t len;
    size_t split;   /* the kit's split: the highest note, then a 64-byte voice for each note from split + 64 */
    size_t samples; /* the highest sample, then 16 bytes for each from samples + 4 */
} Bank;

/* 1 the note starts a sample that sounds, 0 it starts none that does, -1 the data is not what this reads */
static int note_sounds(const Bank *k, unsigned note, unsigned velocity)
{
    if (note > (le32(k->b + k->split) & 0xFFFF)) return 0;
    size_t voice = k->split + 64 + (size_t)note * 64;
    if (voice + 64 > k->len) return -1;
    if (velocity < k->b[voice + 32] || velocity > k->b[voice + 33]) return 0;
    unsigned id = k->b[voice + 2] | (unsigned)k->b[voice + 3] << 8;
    if (id < 256 || id - 256 > le32(k->b + k->samples)) return -1;
    size_t at = k->samples + 4 + (size_t)(id - 256) * 16;
    if (at + 16 > k->len) return -1;
    uint32_t word = le32(k->b + at), size = le32(k->b + at + 12);
    size_t start = word & 0x7FFFFF;
    if (!size || start >= k->len || size > k->len - start) return -1;
    /* the dummy sample: nothing but the silence of its format (1 8-bit PCM, 6 ADPCM) */
    unsigned format = word >> 23;
    if (format != 1 && format != 6) return 1;
    unsigned char quiet = format == 1 ? 0x00 : 0x80;
    for (size_t i = 0; i < size; i++) {
        if (k->b[start + i] != quiet) return 1;
    }
    return 0;
}

/* The events of one sound's entry: true when they are read to their end and no note of theirs sounds. The entry is a
 * flags byte, then events as a track's (snd_drv.c, track_read): a status 0xDx with a note, a velocity and a third byte,
 * or 0xA0 with two bytes that ask the driver for nothing when the first is 0; a top bit on an event's last byte says
 * another follows at once, else a time of one or two bytes does; 0xFF ends. Any other event is not read. */
static bool entry_is_silent(const Bank *k, size_t data)
{
    const unsigned char *b = k->b;
    if (data + 2 > k->len || (b[data] & 0x90) != 0x80 || !(b[data + 1] & 0x80)) return false;
    size_t p = data + 1;
    unsigned status = 0;
    while (p < k->len) {
        if (b[p] == 0xFF) return true;
        if (b[p] & 0x80) status = b[p++];
        unsigned last = 0;
        if ((status & 0xF0) == 0xD0) {
            if (p + 3 > k->len || note_sounds(k, b[p] & 0x7F, b[p + 1] & 0x7F) != 0) return false;
            last = b[p + 2];
            p += 3;
        } else if (status == 0xA0) {
            if (p + 2 > k->len || (b[p] & 0x7F)) return false;
            last = b[p + 1];
            p += 2;
        } else {
            return false;
        }
        if (!(last & 0x80)) {
            if (p >= k->len) return false;
            p += b[p] & 0x80 ? 2 : 1;
        }
    }
    return false;
}

bool sound_names_bank_silent(const char *path, int char_id, SoundSilent *out, char **err)
{
    memset(out, 0, sizeof *out);
    size_t len = 0;
    unsigned char *b = util_read_bytes(path, &len);
    if (!b) {
        if (err) *err = error_of(path, "cannot be read");
        return false;
    }
    Bank k = {b, len, 0, 0};
    size_t table = 0, list = 0;
    if (len >= 0x40 && !memcmp(b, "DTPK", 4)) {
        uint32_t kit = le32(b + 0x30), samples = le32(b + 0x3C);
        /* a kit of kind 2, "a voice by note", with the one split every bank of the disc has */
        if (kit >= 0x40 && (size_t)kit + 16 <= len && b[kit] == 2 && samples >= 0x40 && (size_t)samples + 4 <= len) {
            size_t split = kit + (b[kit + 8] | (size_t)b[kit + 9] << 8);
            bool one = split > kit && split + 64 <= len;
            for (int i = 10; i < 16; i++) one = one && !b[kit + i];
            if (one) {
                k.split = split;
                k.samples = samples;
            }
        }
        /* the request is 0xA9, the bank's number (a character's id; 0x3C the effects), the sound's number */
        uint32_t want = 0xA900u | (char_id == SOUND_NAMES_EFFECTS ? 0x3Cu : (unsigned)char_id);
        table = le32(b + 0x2C);
        if (table >= 0x40 && table + 4 <= len) {
            for (size_t i = 0; i <= b[table] && table + 8 + i * 4 <= len && !list; i++) {
                uint32_t entry = le32(b + table + 4 + i * 4);
                if (entry >> 16 == want) list = table + (entry & 0xFFFF);
            }
        }
    }
    bool ok = k.split && list && list + 4 <= len && list + 8 + (size_t)b[list] * 4 <= len;
    if (ok) {
        for (size_t v = 0; v < 256; v++) {
            uint32_t at = v <= b[list] ? le32(b + list + 4 + v * 4) : 0;
            out->no[v] = !at || entry_is_silent(&k, table + at);
        }
    } else if (err) {
        *err = error_of(path, "is not a sound bank of this number");
    }
    free(b);
    return ok;
}
