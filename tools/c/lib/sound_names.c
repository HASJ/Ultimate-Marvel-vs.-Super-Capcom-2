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
            if (!util_startswith(kept.v[k], USED_BY)) sb_printf(&notes, "%s\n", kept.v[k]);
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
