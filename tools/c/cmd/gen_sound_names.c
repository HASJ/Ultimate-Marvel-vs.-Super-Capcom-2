/* gen_sound_names: fills the sound names files (lib/sound_names.h) from where each sound is used. Nobody hears anything:
 * every name it writes is "use"; a "heard" line is left as a person wrote it.
 *
 * The banks under DIR/ports/build-dist/disc say which numbers play nothing (sound_names_bank_silent): one nothing uses is
 * named "empty", one with a name from use keeps it and gets a "# silent:" comment under it, as does a "heard" line. A
 * number with a recording that nothing uses is "unused". Without a bank file nothing is said about silence.
 *
 *   gen_sound_names [--root DIR] [--out DIR] [--char N]...
 *
 * --root is the game folder (default: the nearest folder above the current one that holds VERSION and .git), --out the
 * folder of the files (default DIR/tools/move_editor/sound_names). With no --char it does the 56 characters (Abyss, ids
 * 0x18 to 0x1a, is left out) and effects.txt, which needs the whole cast, so with --char it is not written. A
 * character's voice numbers are the ones its PLxx_VOI.BIN has (0 to 43 when the bank is not there to read), the effects
 * 0 to 80. A use is found in three places:
 *
 *   - a move: its animation frames ask for the sound, or a routine of the move's calls it (the names are the move
 *     tree's: the input of a normal, the name of anything else);
 *   - the other animations of the character, by their group (win pose, intro, getting hit);
 *   - the code: the calls in the character's s_plXX.c, plsXX_*.c and shlXX_*.c that no move reaches, named after the
 *     routine when its name says what it is, and the calls in shared code, listed by hand below. */
#include <ctype.h>
#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "calc_core.h"
#include "constants.h"
#include "csrc.h"
#include "editor_data.h"
#include "mod_version.h"
#include "move_catalog.h"
#include "move_catalog_src.h"
#include "sound_names.h"
#include "util.h"

#define NAME_MAX_SHOWN 39
#define DEFAULT_VOICES 44

/* a use of one sound by one character */
typedef enum { USE_MOVE, USE_SYSTEM, USE_CODE, USE_SHARED } UseKind;

typedef struct {
    UseKind kind;
    int char_id;
    char *text;     /* "5LP", "Hadouken", "win pose" */
    char *category; /* a move's category, else "" */
} Use;
typedef VEC(Use) Uses;

typedef struct {
    Uses voice[SOUND_NAMES_VOICE_MAX + 1];
    Uses effect[SOUND_NAMES_EFFECT_MAX + 1];
} CharUses;

static void add_use(Uses *u, UseKind kind, int char_id, const char *text, const char *category)
{
    for (size_t i = 0; i < u->n; i++) {
        if (u->v[i].kind == kind && u->v[i].char_id == char_id && !strcmp(u->v[i].text, text)) return;
    }
    Use x = {kind, char_id, util_xstrdup(text), util_xstrdup(category ? category : "")};
    VEC_PUSH(u, x);
}

static void add_sound(CharUses *c, SoundKind kind, int no, UseKind use, int char_id, const char *text,
                      const char *category)
{
    if (kind == SOUND_VOICE && no >= 0 && no <= SOUND_NAMES_VOICE_MAX)
        add_use(&c->voice[no], use, char_id, text, category);
    if (kind == SOUND_EFFECT && no >= 0 && no <= SOUND_NAMES_EFFECT_MAX)
        add_use(&c->effect[no], use, char_id, text, category);
}

static void uses_free(Uses *u)
{
    for (size_t i = 0; i < u->n; i++) {
        free(u->v[i].text);
        free(u->v[i].category);
    }
    VEC_FREE(u);
}

/* ---- shared code ---- */

#define ANY_CHAR (-1)

typedef struct {
    SoundKind kind;
    int no;
    int char_id; /* ANY_CHAR, or the one character the shared code plays it for */
    bool first;  /* the name even when moves use the number too: the code asks every character for it */
    const char *name;
    const char *where;
} Shared;

static const Shared SHARED_CALLS[] = {
    /* voices */
    {SOUND_VOICE, 0, ANY_CHAR, true, "knocked out", "src/pl_dmg.c: pl_damage and the throws' KO"},
    {SOUND_VOICE, 1, ANY_CHAR, true, "hurt, knocked down (1 of 2)", "src/sound.c: dm_voice_req"},
    {SOUND_VOICE, 2, ANY_CHAR, true, "hurt, knocked down (2 of 2)", "src/sound.c: dm_voice_req"},
    {SOUND_VOICE, 42, ANY_CHAR, true, "hit or thrown", "src/sound.c: dm_se_req, nage_se_req"},
    {SOUND_VOICE, 43, ANY_CHAR, true, "hit, hyper flash, tag, jump",
     "src/sound.c: dm_se_req, hyper_se_req, sjump_se_req, fall_se_req; src/pl_sub.c, src/pl_team.c"},
    {SOUND_VOICE, 32, 0x10, false, "lands after a jump", "src/sound.c: fall_se_req"},
    {SOUND_VOICE, 31, 0x34, false, "lands after a jump", "src/sound.c: fall_se_req"},
    {SOUND_VOICE, 32, 0x1E, false, "KO with attack row 0x22", "src/pl_dmg.c: ko_se_req"},
    {SOUND_VOICE, 34, 0x2E, false, "starts flying", "src/pl_fly.c: fly_start3_init"},
    {SOUND_VOICE, 34, 0x33, false, "starts flying", "src/pl_fly.c: fly_start3_init"},
    {SOUND_VOICE, 36, 0x0F, false, "starts flying", "src/pl_fly.c: fly_start3_init"},
    /* effects */
    {SOUND_EFFECT, 0, ANY_CHAR, true, "hit, light", "src/sound.c: dm_se_req (hit_se_tbl)"},
    {SOUND_EFFECT, 1, ANY_CHAR, true, "hit, medium", "src/sound.c: dm_se_req (hit_se_tbl)"},
    {SOUND_EFFECT, 2, ANY_CHAR, true, "hit, heavy", "src/sound.c: dm_se_req (hit_se_tbl)"},
    {SOUND_EFFECT, 3, ANY_CHAR, true, "hit, special", "src/sound.c: dm_se_req (hit_se_tbl)"},
    {SOUND_EFFECT, 17, ANY_CHAR, true, "hit on a heavy body, light", "src/sound.c: heavy_se (heavy_se_tbl)"},
    {SOUND_EFFECT, 18, ANY_CHAR, true, "hit on a heavy body, medium", "src/sound.c: heavy_se (heavy_se_tbl)"},
    {SOUND_EFFECT, 19, ANY_CHAR, true, "hit on a heavy body, heavy", "src/sound.c: heavy_se (heavy_se_tbl)"},
    {SOUND_EFFECT, 20, ANY_CHAR, true, "swing, light", "include/pl_def.h: SE_SWING_L"},
    {SOUND_EFFECT, 21, ANY_CHAR, true, "swing, medium", "include/pl_def.h: SE_SWING_M"},
    {SOUND_EFFECT, 22, ANY_CHAR, true, "swing, heavy", "include/pl_def.h: SE_SWING_H"},
    {SOUND_EFFECT, 30, ANY_CHAR, true, "hyper flash", "src/sound.c: hyper_flash_se_req; src/pl_sub.c"},
    {SOUND_EFFECT, 31, ANY_CHAR, true, "hyper background ends", "src/pl_team.c: hyper_bg_se_ck"},
    {SOUND_EFFECT, 35, ANY_CHAR, true, "throw grabs", "src/sound.c: nage_se_req"},
    {SOUND_EFFECT, 37, ANY_CHAR, true, "block", "src/pl_dmg.c: guard_mark_set"},
    {SOUND_EFFECT, 38, ANY_CHAR, true, "block, metal body", "src/pl_dmg.c: guard_mark_set"},
    {SOUND_EFFECT, 40, ANY_CHAR, true, "blown off screen, snapback", "src/pl_dmg.c: pl_damage"},
    {SOUND_EFFECT, 44, ANY_CHAR, true, "lands after knockdown", "src/sound.c: land_se_req"},
    {SOUND_EFFECT, 45, ANY_CHAR, true, "lands after knockdown, heavy", "src/sound.c: land_se_req"},
    {SOUND_EFFECT, 48, ANY_CHAR, true, "hits the floor", "src/sound.c: down_se_req, catch_se_req"},
    {SOUND_EFFECT, 49, ANY_CHAR, true, "hits the floor, heavy", "src/sound.c: down_se_req, catch_se_req"},
    {SOUND_EFFECT, 50, ANY_CHAR, true, "super jump, wall bounce", "src/sound.c: sjump_se_req; src/pl_bounce.c"},
    {SOUND_EFFECT, 51, ANY_CHAR, true, "dash", "src/pl_act.c: act_dash"},
    {SOUND_EFFECT, 52, ANY_CHAR, true, "lands after a jump", "src/sound.c: fall_se_req"},
    {SOUND_EFFECT, 53, ANY_CHAR, true, "lands after a jump, heavy", "src/sound.c: fall_se_req"},
    {SOUND_EFFECT, 58, ANY_CHAR, true, "thrown (1 of 2)", "src/sound.c: nage_se_req"},
    {SOUND_EFFECT, 59, ANY_CHAR, true, "thrown (2 of 2)", "src/sound.c: nage_se_req"},
    {SOUND_EFFECT, 60, ANY_CHAR, true, "hyper starts, 1st level", "src/sound.c: hyper_se_req (dm_se_tbl)"},
    {SOUND_EFFECT, 61, ANY_CHAR, true, "hyper starts, 2nd level", "src/sound.c: hyper_se_req (dm_se_tbl)"},
    {SOUND_EFFECT, 62, ANY_CHAR, true, "hyper starts, 3rd level", "src/sound.c: hyper_se_req (dm_se_tbl)"},
    {SOUND_EFFECT, 63, ANY_CHAR, true, "tag in, attacks clash", "src/pl_team.c, src/pl_main.c; src/pl_dmg.c: clash_mark_set"},
    {SOUND_EFFECT, 64, ANY_CHAR, true, "snapback flash", "src/pl_sub.c: pl_snap_flash"},
    {SOUND_EFFECT, 67, ANY_CHAR, true, "knock-out blow", "src/pl_dmg.c: ko_se_req"},
    {SOUND_EFFECT, 68, ANY_CHAR, true, "pushes away while blocking", "src/pl_main.c: act_guard_back_init"},
    {SOUND_EFFECT, 69, ANY_CHAR, true, "hyper gauge level up", "src/pl_dmg.c: gauge_add"},
};
#define N_SHARED (sizeof SHARED_CALLS / sizeof SHARED_CALLS[0])

/* src/sound.c: the effect of each attack row's hit_se (the Hit Sound field); 0xff none */
static const int HIT_SE_TBL[29] = {0xff, 0x00, 0x01, 0x02, 0x03, 0x00, 0x01, 0x02, 0x03, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05,
                                   0x06, 0x06, 0x08, 0x08, 0x0d, 0x00, 0x07, 0x09, 0x0a, 0x0b, 0x0c, 0x0e, 0x0f, 0x10};

/* ---- the animations' frames ---- */

/* what a frame's group means when no move of the tree plays it */
static const char *group_text(int64_t group)
{
    static const char *const TEXT[] = {
        "standing, walking", "jump, landing", "dash",       "crouch",       "turn",     "block",     "air block",
        "standing punches",  "standing kicks", "crouching punches", "crouching kicks", "jumping punches",
        "jumping kicks",     "getting hit",  "dizzy",      "throw",        "thrown",   "wakeup",    "intro",
        "win pose",          "taunt, command moves", "special moves", "hyper combos", "projectiles, effects", "tag",
        "assist",            "flight",
    };
    return group >= 0 && group < (int64_t)(sizeof TEXT / sizeof TEXT[0]) ? TEXT[group] : "animation";
}

typedef VEC(int64_t) Ses;

/* the se values of a sequence and of the sequences it goes on to */
static void sequence_sounds(const CharSourceData *cd, const char *name, StrList *seen, Ses *out)
{
    for (size_t i = 0; i < seen->n; i++) {
        if (!strcmp(seen->v[i], name)) return;
    }
    strlist_push(seen, name);
    SmapVal v;
    if (!smap_get(&cd->sequences, name, &v)) return;
    const CharSequence *seq = v.p;
    for (size_t i = 0; i < seq->items.n; i++) {
        const SeqItem *it = &seq->items.v[i];
        if (it->kind == SEQ_ITEM_FRAME && it->frame.se) VEC_PUSH(out, it->frame.se);
        else if (it->kind == SEQ_ITEM_NEXT && it->target) sequence_sounds(cd, it->target, seen, out);
    }
}

static bool is_assist(const EdMove *m)
{
    return !strcmp(m->category, "Assists");
}

static bool is_normal(const char *category)
{
    return !strcmp(category, "Normals") || !strcmp(category, "Command Normals") || !strcmp(category, "Target Combos");
}

/* what names a move: a normal's input, else the move tree's name without its strength, so that a move's strengths are
 * one use. Valid until the next call. */
static const char *move_text(const EdMove *m)
{
    static char buf[128];
    if (is_normal(m->category) && m->input && *m->input && strlen(m->input) <= 12) return m->input;
    snprintf(buf, sizeof buf, "%s", m->label);
    size_t len = strlen(buf);
    if (len > 5 && buf[len - 1] == ')' && buf[len - 4] == '(' && buf[len - 5] == ' ' &&
        strchr("LMH", buf[len - 3]) && strchr("PK", buf[len - 2]))
        buf[len - 5] = '\0';
    return buf;
}
static void frame_uses(const CharSourceData *cd, const EdMoves *moves, int char_id, CharUses *out)
{
    for (size_t a = 0; a < cd->actions.n; a++) {
        const ActionEntry *act = &cd->actions.v[a];
        if (!act->seq_name) continue;
        StrList seen = {0};
        Ses ses = {0};
        sequence_sounds(cd, act->seq_name, &seen, &ses);
        for (size_t s = 0; s < ses.n; s++) {
            int no = 0;
            SoundKind kind = sound_names_kind(ses.v[s], &no);
            if (kind == SOUND_NONE) continue;
            bool moved = false;
            for (size_t i = 0; i < moves->n; i++) {
                const EdMove *m = &moves->v[i];
                if (is_assist(m)) continue;
                for (size_t k = 0; k < m->states.n; k++) {
                    if (m->states.v[k].group != act->group || m->states.v[k].anim != act->anim_idx) continue;
                    add_sound(out, kind, no, USE_MOVE, char_id, move_text(m), m->category);
                    moved = true;
                }
            }
            if (!moved) add_sound(out, kind, no, USE_SYSTEM, char_id, group_text(act->group), "");
        }
        strlist_free(&seen);
        VEC_FREE(&ses);
    }
}

/* ---- the character's own code ---- */

/* what a routine's name says it is, or NULL */
static const char *func_meaning(const char *name)
{
    static const struct {
        const char *part, *text;
    } TEXT[] = {
        {"stand_punch", "standing punches"}, {"stand_kick", "standing kicks"}, {"crouch_punch", "crouching punches"},
        {"crouch_kick", "crouching kicks"},  {"jump_punch", "jumping punches"}, {"jump_kick", "jumping kicks"},
        {"appear", "intro"},                 {"intro", "intro"},                {"_win", "win pose"},
        {"win_", "win pose"},                {"win0", "win pose"},               {"app0", "intro"},
        {"chouhatsu", "taunt"},              {"taunt", "taunt"},                {"provoke", "taunt"},
        {"appeal", "taunt"},                 {"assist", "assist"},              {"partner", "assist"},
        {"change", "tag"},                   {"nage", "throw"},                 {"catch", "throw"},
        {"throw", "throw"},                  {"damage", "getting hit"},
    };
    for (size_t i = 0; i < sizeof TEXT / sizeof TEXT[0]; i++) {
        if (strstr(name, TEXT[i].part)) return TEXT[i].text;
    }
    return NULL;
}

/* the text between a call's brackets; NULL when they do not close in the line */
static char *call_args(const char *at)
{
    const char *open = strchr(at, '(');
    if (!open) return NULL;
    int64_t end = csrc_balanced_paren(at, open - at);
    if (end < 0) return NULL;
    return util_xstrndup(open + 1, (size_t)(end - (open - at) - 1));
}

static bool whole_int(const char *s, int64_t *v)
{
    return *s && util_py_int(s, 0, v);
}

static void item_numbers(const CItem *t, Ses *out)
{
    int64_t v = 0;
    if (t->text && whole_int(t->text, &v)) VEC_PUSH(out, v);
    for (size_t i = 0; i < t->n; i++) item_numbers(&t->items[i], out);
}

/* The numbers a call's argument can be: a number, a constant of the headers, Rnd() % K + B, (Rnd() & 1) + B, a ternary
 * of numbers, an entry of one of the file's integer tables, nml_no + B (the three strengths), or a variable the routine
 * sets to numbers. Appends nothing for anything else. */
static void arg_numbers(const char *arg, const McDefs *defs, const McSrc *src, const CFunc *fn, Ses *out)
{
    StrBuf sb;
    sb_init(&sb);
    for (const char *p = arg; *p; p++) {
        if (!isspace((unsigned char)*p)) sb_putc(&sb, *p);
    }
    const char *a = sb.s ? sb.s : "";
    int64_t v = 0;
    int k = 0, b = 0, c = 0, end = 0;
    SmapVal found;
    const char *q = strchr(a, '?');
    if (whole_int(a, &v)) {
        VEC_PUSH(out, v);
    } else if (smap_get(&defs->pl_values, a, &found) || smap_get(&defs->values, a, &found)) {
        VEC_PUSH(out, found.i);
    } else if (sscanf(a, "Rnd()%%%d+%d%n", &k, &b, &end) == 2 && !a[end] && k > 0 && k <= 16) {
        for (int i = 0; i < k; i++) VEC_PUSH(out, b + i);
    } else if (sscanf(a, "(Rnd()&1)+%d%n", &b, &end) == 1 && !a[end]) {
        VEC_PUSH(out, b);
        VEC_PUSH(out, b + 1);
    } else if (q && sscanf(q, "?%d:%d%n", &b, &c, &end) == 2 && !q[end]) {
        VEC_PUSH(out, b);
        VEC_PUSH(out, c);
    } else if (strstr(a, "->nml_no+") && sscanf(strstr(a, "->nml_no+"), "->nml_no+%d", &b) == 1) {
        for (int i = 0; i < 3; i++) VEC_PUSH(out, b + i);
    } else if (strchr(a, '[') && fn) {
        /* a table of the file, or one the routine declares: every entry it has */
        char *name = util_xstrndup(a, (size_t)(strchr(a, '[') - a));
        if (smap_get(&src->int_tables, name, &found)) {
            item_numbers(found.p, out);
        } else {
            StrBuf head;
            sb_init(&head);
            sb_printf(&head, "%s[]={", name);
            for (size_t i = 0; i < fn->lines.n; i++) {
                StrBuf line;
                sb_init(&line);
                for (const char *p = fn->lines.v[i].text; *p; p++) {
                    if (!isspace((unsigned char)*p)) sb_putc(&line, *p);
                }
                char *at = line.s ? strstr(line.s, head.s) : NULL;
                char *close = at ? strchr(at, '}') : NULL;
                if (close) {
                    *close = '\0';
                    CItem item = csrc_brace_items(at + head.len);
                    item_numbers(&item, out);
                    csrc_item_free(&item);
                }
                sb_free(&line);
            }
            sb_free(&head);
        }
        free(name);
    } else if (fn && (isalpha((unsigned char)*a) || *a == '_')) {
        StrBuf head;
        sb_init(&head);
        sb_printf(&head, "%s=", a);
        for (size_t i = 0; i < fn->lines.n; i++) {
            StrBuf line;
            sb_init(&line);
            for (const char *p = fn->lines.v[i].text; *p; p++) {
                if (!isspace((unsigned char)*p)) sb_putc(&line, *p);
            }
            int n = 0;
            if (line.s && !strncmp(line.s, head.s, head.len) && sscanf(line.s + head.len, "%d;%n", &b, &n) == 1 && n)
                VEC_PUSH(out, b);
            sb_free(&line);
        }
        sb_free(&head);
    }
    sb_free(&sb);
}

typedef struct {
    const char *call;
    SoundKind kind;
    int bank; /* -1 the file's character, else that character's bank */
} Call;

static const Call CALLS[] = {
    {"pl_voice_req", SOUND_VOICE, -1}, {"pl04_voice_req", SOUND_VOICE, 0x04}, {"pl_se_req", SOUND_EFFECT, -1},
    {"hit_se_req", SOUND_EFFECT, -1},  {"com_se_req", SOUND_EFFECT, -1},
};

/* the move tree's moves whose routines include fn */
static void func_uses(const McCatalog *cat, const EdMoves *moves, const char *fn, SoundKind kind, int no, int char_id,
                      CharUses *out)
{
    bool moved = false;
    for (size_t i = 0; i < moves->n; i++) {
        const EdMove *m = &moves->v[i];
        if (is_assist(m) || !m->catalog_key) continue;
        const McMove *mv = move_catalog_catalog_move_by_key(cat, m->catalog_key);
        if (!mv) continue;
        for (size_t k = 0; k < mv->funcs_seen.n; k++) {
            if (strcmp(mv->funcs_seen.v[k], fn)) continue;
            add_sound(out, kind, no, USE_MOVE, char_id, move_text(m), m->category);
            moved = true;
            break;
        }
    }
    if (moved) return;
    const char *meaning = func_meaning(fn);
    if (meaning) {
        add_sound(out, kind, no, USE_CODE, char_id, meaning, "");
        return;
    }
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "in code: %s", fn);
    add_sound(out, kind, no, USE_CODE, char_id, sb.s, "");
    sb_free(&sb);
}

static void file_uses(const char *path, const McDefs *defs, const McCatalog *cat, const EdMoves *moves, int char_id,
                      CharUses *all, int *unread)
{
    McSrc *src = move_catalog_src_load(path);
    if (!src) return;
    size_t it = 0;
    const char *name;
    SmapVal val;
    while (smap_next(&src->funcs, &it, &name, &val)) {
        const CFunc *fn = val.p;
        for (size_t l = 0; l < fn->lines.n; l++) {
            const char *line = fn->lines.v[l].text;
            for (size_t c = 0; c < sizeof CALLS / sizeof CALLS[0]; c++) {
                const char *at = line;
                while ((at = strstr(at, CALLS[c].call)) != NULL) {
                    const char *after = at + strlen(CALLS[c].call);
                    bool whole = (at == line || !(isalnum((unsigned char)at[-1]) || at[-1] == '_')) &&
                                 (*after == '(' || *after == ' ');
                    char *args = whole ? call_args(at) : NULL;
                    at = after;
                    if (!args) continue;
                    StrList parts = csrc_split_top_level(args, ',');
                    Ses numbers = {0};
                    if (parts.n >= 2) arg_numbers(parts.v[parts.n - 1], defs, src, fn, &numbers);
                    if (!numbers.n) (*unread)++;
                    for (size_t n = 0; n < numbers.n; n++) {
                        /* a bank of another character: the use is that character's */
                        int owner = CALLS[c].bank < 0 || CALLS[c].kind == SOUND_EFFECT ? char_id : CALLS[c].bank;
                        if (owner == char_id)
                            func_uses(cat, moves, name, CALLS[c].kind, (int)numbers.v[n], char_id, all);
                    }
                    VEC_FREE(&numbers);
                    strlist_free(&parts);
                    free(args);
                }
            }
        }
    }
    move_catalog_src_free(src);
}

static void code_uses(const char *root, const McCatalog *cat, const EdMoves *moves, int char_id, CharUses *out, int *unread)
{
    McDefs *defs = move_catalog_src_parse_defs(root, char_id);
    char *dir = util_path_join(root, "src");
    char pattern[3][32];
    snprintf(pattern[0], sizeof pattern[0], "s_pl%02x.c", char_id);
    snprintf(pattern[1], sizeof pattern[1], "pls%02x_*.c", char_id);
    snprintf(pattern[2], sizeof pattern[2], "shl%02x_*.c", char_id);
    for (size_t p = 0; p < 3; p++) {
        StrList files = util_list_dir(dir, pattern[p]);
        for (size_t i = 0; i < files.n; i++) {
            char *path = strchr(files.v[i], '/') || strchr(files.v[i], '\\') ? util_xstrdup(files.v[i])
                                                                             : util_path_join(dir, files.v[i]);
            file_uses(path, defs, cat, moves, char_id, out, unread);
            free(path);
        }
        strlist_free(&files);
    }
    free(dir);
    move_catalog_src_defs_free(defs);
}

/* ---- names ---- */

static void truncate_name(StrBuf *sb)
{
    if (sb->len <= NAME_MAX_SHOWN) return;
    size_t cut = NAME_MAX_SHOWN - 3;
    while (cut && ((unsigned char)sb->s[cut] & 0xC0) == 0x80) cut--; /* not inside a UTF-8 character */
    sb->s[cut] = '\0';
    sb->len = cut;
    sb_puts(sb, "...");
}

/* the common kind of several moves, or NULL */
static const char *common_kind(const Uses *u)
{
    bool normals = true, specials = true, hypers = true, throws = true;
    bool light = true, medium = true, heavy = true;
    size_t n = 0;
    for (size_t i = 0; i < u->n; i++) {
        const Use *x = &u->v[i];
        if (x->kind != USE_MOVE) continue;
        n++;
        bool normal = is_normal(x->category);
        size_t len = strlen(x->text);
        char strength = normal && len >= 2 && (x->text[len - 1] == 'P' || x->text[len - 1] == 'K') ? x->text[len - 2] : 0;
        normals = normals && normal;
        specials = specials && (!strcmp(x->category, "Specials") || !strcmp(x->category, "Follow-ups"));
        hypers = hypers && !strcmp(x->category, "Hypers");
        throws = throws && !strcmp(x->category, "Throws");
        light = light && strength == 'L';
        medium = medium && strength == 'M';
        heavy = heavy && strength == 'H';
    }
    if (n < 2) return NULL;
    if (light) return "light attacks";
    if (medium) return "medium attacks";
    if (heavy) return "heavy attacks";
    if (normals) return "normal attacks";
    if (specials) return "special moves";
    if (hypers) return "hyper combos";
    if (throws) return "throws";
    return NULL;
}

/* the code routines of several strengths' normals, in one word; NULL when something else is among them */
static const char *common_code_kind(const Uses *u)
{
    size_t punches = 0, kicks = 0, n = 0;
    for (size_t i = 0; i < u->n; i++) {
        if (u->v[i].kind != USE_CODE) continue;
        n++;
        punches += util_endswith(u->v[i].text, " punches");
        kicks += util_endswith(u->v[i].text, " kicks");
    }
    if (n < 2 || punches + kicks != n) return NULL;
    return !kicks ? "punches" : !punches ? "kicks" : "normal attacks";
}

/* The kinds of animations a shared effect is used in across the cast, the two commonest: "specials, hypers". */
static void effect_kinds(StrBuf *sb, const CharUses *casts, size_t ncasts, int no)
{
    static const char *const TEXT[] = {"normals", "specials", "hypers", "throws", "other animations", "code"};
    size_t count[6] = {0};
    for (size_t c = 0; c < ncasts; c++) {
        const Uses *u = &casts[c].effect[no];
        for (size_t i = 0; i < u->n; i++) {
            const Use *x = &u->v[i];
            int k = x->kind == USE_SYSTEM ? 4 : 5;
            if (x->kind == USE_MOVE)
                k = is_normal(x->category) ? 0 : !strcmp(x->category, "Hypers") ? 2 : !strcmp(x->category, "Throws") ? 3 : 1;
            count[k]++;
        }
    }
    int first = 0, second = -1;
    for (int k = 1; k < 6; k++) {
        if (count[k] > count[first]) first = k;
    }
    for (int k = 0; k < 6; k++) {
        if (k != first && count[k] && (second < 0 || count[k] > count[second])) second = k;
    }
    sb_puts(sb, TEXT[first]);
    if (second >= 0) sb_printf(sb, ", %s", TEXT[second]);
}

static size_t count_kind(const Uses *u, UseKind kind)
{
    size_t n = 0;
    for (size_t i = 0; i < u->n; i++) n += u->v[i].kind == kind;
    return n;
}

/* the uses of one kind, "a, b, c" */
static void list_kind(StrBuf *sb, const Uses *u, UseKind kind)
{
    bool first = true;
    for (size_t i = 0; i < u->n; i++) {
        if (u->v[i].kind != kind) continue;
        sb_printf(sb, "%s%s", first ? "" : ", ", u->v[i].text);
        first = false;
    }
}

static const Shared *shared_of(SoundKind kind, int no, int char_id)
{
    for (size_t i = 0; i < N_SHARED; i++) {
        const Shared *s = &SHARED_CALLS[i];
        if (s->kind == kind && s->no == no && (s->char_id == ANY_CHAR || s->char_id == char_id)) return s;
    }
    return NULL;
}

/* how the generator got a name, for the report */
typedef enum { BY_ONE_MOVE, BY_MOVES, BY_CODE, BY_ANIMATION, BY_NOTHING, BY_EMPTY, N_BY } By;

/* the names of one table: how many each way, and how many names from use belong to numbers that play nothing */
typedef struct {
    int by[N_BY];
    int silent_used;
} Counts;

/* which numbers of a bank play nothing; none, and said so, when the bank is not there to read */
static void load_silent(const char *root, int char_id, SoundSilent *silent)
{
    char *disc = util_path_join(root, SOUND_NAMES_DISC_DIR), *path = sound_names_bank_path(disc, char_id), *err = NULL;
    if (!sound_names_bank_silent(path, char_id, silent, &err))
        fprintf(stderr, "gen_sound_names: %s; nothing said of silence\n", err ? err : path);
    free(err);
    free(path);
    free(disc);
}

/* one generated line put in the table, with what silence changes, and counted */
static void add_name(SoundNames *gen, int no, By by, bool silent, StrBuf *text, StrBuf *notes, Counts *counts)
{
    if (silent && by == BY_NOTHING) {
        sb_clear(text);
        sb_puts(text, "empty");
        by = BY_EMPTY;
    } else if (silent) {
        sb_puts(notes, SOUND_NAMES_SILENT " the bank has no sound of this number (an empty entry), it plays nothing\n");
        counts->silent_used++;
    }
    counts->by[by]++;
    sound_names_set(gen, no, false, text->s, notes->s);
}

/* One character's voice: its name from its uses. */
static By voice_name(const Uses *u, int no, int char_id, StrBuf *name, StrBuf *notes)
{
    const Shared *shared = shared_of(SOUND_VOICE, no, char_id);
    size_t moves = count_kind(u, USE_MOVE), code = count_kind(u, USE_CODE), system = count_kind(u, USE_SYSTEM);
    By by;
    if (shared && (shared->first || !moves)) {
        sb_puts(name, shared->name);
        by = BY_CODE;
    } else if (moves == 1) {
        list_kind(name, u, USE_MOVE);
        by = BY_ONE_MOVE;
    } else if (moves) {
        const char *kind = common_kind(u);
        if (kind) {
            sb_puts(name, kind);
        } else {
            list_kind(name, u, USE_MOVE);
            if (name->len > NAME_MAX_SHOWN) {
                const char *first = NULL;
                for (size_t i = 0; i < u->n && !first; i++) first = u->v[i].kind == USE_MOVE ? u->v[i].text : NULL;
                sb_clear(name);
                sb_printf(name, "%zu moves: %s, ...", moves, first);
            }
        }
        by = BY_MOVES;
    } else if (code) {
        const char *kind = common_code_kind(u);
        if (kind) sb_puts(name, kind);
        else list_kind(name, u, USE_CODE);
        by = BY_CODE;
    } else if (system) {
        list_kind(name, u, USE_SYSTEM);
        by = BY_ANIMATION;
    } else {
        sb_puts(name, "unused");
        return BY_NOTHING;
    }
    truncate_name(name);
    if (moves || code || system) {
        sb_puts(notes, "# used by: ");
        list_kind(notes, u, USE_MOVE);
        if (system) {
            sb_puts(notes, moves ? "; " : "");
            list_kind(notes, u, USE_SYSTEM);
        }
        if (code) {
            sb_puts(notes, moves || system ? "; " : "");
            list_kind(notes, u, USE_CODE);
        }
        sb_putc(notes, '\n');
    }
    if (shared) sb_printf(notes, "# used by: %s (%s)\n", shared->where, shared->name);
    return by;
}

/* A shared effect: its name from its uses by the whole cast (casts[c] is the character ids[c]) and the shared code. */
static By effect_name(const CharUses *casts, const int *ids, size_t ncasts, const int *hit_rows, int no, StrBuf *name,
                      StrBuf *notes)
{
    const Shared *shared = shared_of(SOUND_EFFECT, no, ANY_CHAR);
    int hit_se[29], n_hit_se = 0;
    for (int i = 0; i < 29; i++) {
        if (HIT_SE_TBL[i] == no) hit_se[n_hit_se++] = i;
    }
    size_t users = 0, only = 0, moves = 0, code = 0;
    StrBuf who;
    sb_init(&who);
    for (size_t c = 0; c < ncasts; c++) {
        const Uses *u = &casts[c].effect[no];
        if (!u->n) continue;
        users++;
        only = c;
        moves += count_kind(u, USE_MOVE);
        code += count_kind(u, USE_CODE);
        const ConstChar *ch = constants_char_by_id(ids[c]);
        sb_printf(&who, "%s%s: ", who.len ? "; " : "", ch ? ch->name : "?");
        bool first = true;
        for (size_t i = 0; i < u->n; i++) {
            sb_printf(&who, "%s%s", first ? "" : ", ", u->v[i].text);
            first = false;
        }
    }
    By by;
    if (shared) {
        sb_puts(name, shared->name);
        by = BY_CODE;
    } else if (n_hit_se) {
        sb_printf(name, "hit, Hit Sound %d", hit_se[0]);
        for (int i = 1; i < n_hit_se; i++) sb_printf(name, ", %d", hit_se[i]);
        by = BY_CODE;
    } else if (users == 1) {
        const ConstChar *ch = constants_char_by_id(ids[only]);
        const Uses *u = &casts[only].effect[no];
        const char *kind = common_kind(u);
        sb_printf(name, "%s: ", ch ? ch->name : "?");
        if (kind) sb_puts(name, kind);
        else sb_puts(name, u->v[0].text);
        if (!kind && u->n > 1) sb_printf(name, " +%zu", u->n - 1);
        by = moves == 1 ? BY_ONE_MOVE : moves ? BY_MOVES : code ? BY_CODE : BY_ANIMATION;
    } else if (users) {
        effect_kinds(name, casts, ncasts, no);
        sb_printf(name, ": %zu chars", users);
        by = moves ? BY_MOVES : code ? BY_CODE : BY_ANIMATION;
    } else {
        sb_puts(name, "unused");
        by = BY_NOTHING;
    }
    truncate_name(name);
    if (shared) sb_printf(notes, "# used by: %s\n", shared->where);
    if (n_hit_se) {
        sb_puts(notes, "# used by: attack rows with Hit Sound ");
        for (int i = 0; i < n_hit_se; i++) sb_printf(notes, "%s%d", i ? ", " : "", hit_se[i]);
        int rows = 0;
        for (int i = 0; i < n_hit_se; i++) rows += hit_rows[hit_se[i]];
        sb_printf(notes, " (%d rows in the cast)\n", rows);
    }
    if (who.len) sb_printf(notes, "# used by: %s\n", who.s);
    sb_free(&who);
    return by;
}

/* ---- one character ---- */

static bool load_uses(const char *root, int char_id, CharUses *out, int *hit_rows, int *unread)
{
    CharSourceData cd;
    char *err = NULL;
    if (!c_data_load_character(root, char_id, &cd, &err)) {
        fprintf(stderr, "gen_sound_names: character %02x: %s\n", char_id, err ? err : "not loaded");
        free(err);
        return false;
    }
    McActions acts = {0};
    for (size_t i = 0; i < cd.actions.n; i++) {
        const ActionEntry *a = &cd.actions.v[i];
        SmapVal v;
        const CharSequence *seq = a->seq_name && smap_get(&cd.sequences, a->seq_name, &v) ? v.p : NULL;
        McAction ma = {a->group, a->anim_idx, util_xstrdup(a->seq_name ? a->seq_name : ""),
                       util_xstrdup(seq && seq->comment ? seq->comment : "")};
        VEC_PUSH(&acts, ma);
    }
    char *odir = move_catalog_override_dir(root);
    PyJson *ov = move_catalog_load_overrides(odir, char_id);
    McCatalog *cat = move_catalog_build_catalog(root, char_id, &acts, true, ov, odir, &err);
    bool ok = cat != NULL;
    EdMoves moves = {0};
    if (ok) {
        BounceVec bounce = {0};
        c_data_parse_bounce_rules(root, &bounce);
        ok = editor_data_build_editor_moves(root, char_id, &cd, cat, &bounce, ov, &moves, &err);
        c_data_bounce_rules_free(&bounce);
    }
    if (ok) {
        frame_uses(&cd, &moves, char_id, out);
        code_uses(root, cat, &moves, char_id, out, unread);
        for (size_t i = 0; i < cd.hit_data.n; i++) {
            int64_t se = cd.hit_data.v[i].hit_se;
            if (se >= 0 && se < 29) hit_rows[se]++;
        }
    } else {
        fprintf(stderr, "gen_sound_names: character %02x: %s\n", char_id, err ? err : "the moves were not built");
    }
    free(err);
    editor_data_moves_free(&moves);
    move_catalog_catalog_free(cat);
    move_catalog_actions_free(&acts);
    pyjson_free(ov);
    free(odir);
    c_data_free(&cd);
    return ok;
}

/* writes one file: the generated table merged into what the file holds */
static bool write_names(const char *dir, int char_id, const SoundNames *gen)
{
    char *path = sound_names_path(dir, char_id), *err = NULL;
    SoundNames file = {0};
    bool ok = sound_names_load(path, &file, &err);
    if (ok) {
        sound_names_merge(&file, gen);
        ok = sound_names_save(path, &file, &err);
    }
    if (!ok) fprintf(stderr, "gen_sound_names: %s\n", err ? err : path);
    free(err);
    sound_names_free(&file);
    free(path);
    return ok;
}

static bool write_character(const char *root, const char *dir, int char_id, const CharUses *u, Counts *counts)
{
    char *disc = util_path_join(root, SOUND_NAMES_DISC_DIR), *bank = sound_names_bank_path(disc, char_id), *err = NULL;
    free(disc);
    SoundNumbers numbers = {0};
    if (!sound_names_bank_numbers(bank, &numbers, &err)) {
        fprintf(stderr, "gen_sound_names: %s; voices 0 to %d taken\n", err, DEFAULT_VOICES - 1);
        for (int i = 0; i < DEFAULT_VOICES; i++) VEC_PUSH(&numbers, i);
    }
    free(err);
    free(bank);
    SoundSilent silent;
    load_silent(root, char_id, &silent);
    /* a number the bank lacks that something asks for is listed too */
    bool have[SOUND_NAMES_VOICE_MAX + 1] = {false};
    for (size_t i = 0; i < numbers.n; i++) {
        if (numbers.v[i] <= SOUND_NAMES_VOICE_MAX) have[numbers.v[i]] = true;
    }
    const ConstChar *ch = constants_char_by_id(char_id);
    SoundNames gen;
    sound_names_init(&gen);
    StrBuf head;
    sb_init(&head);
    sb_printf(&head,
              "# The voices of %s (PL%02X_VOI.BIN): <number> <use|heard> <name>.\n"
              "# \"use\" is taken from where the sound is used, nobody heard it; \"heard\" is a person's, and stays.\n",
              ch ? ch->name : "?", char_id);
    free(gen.head);
    gen.head = sb_take(&head);
    for (int no = 0; no <= SOUND_NAMES_VOICE_MAX; no++) {
        if (!have[no] && !u->voice[no].n) continue;
        StrBuf text, notes;
        sb_init(&text);
        sb_init(&notes);
        By by = voice_name(&u->voice[no], no, char_id, &text, &notes);
        add_name(&gen, no, by, silent.no[no], &text, &notes, counts);
        sb_free(&text);
        sb_free(&notes);
    }
    VEC_FREE(&numbers);
    bool ok = write_names(dir, char_id, &gen);
    sound_names_free(&gen);
    return ok;
}

static bool write_effects(const char *root, const char *dir, const CharUses *casts, const int *ids, size_t n,
                          const int *hit_rows, Counts *counts)
{
    SoundSilent silent;
    load_silent(root, SOUND_NAMES_EFFECTS, &silent);
    SoundNames gen;
    sound_names_init(&gen);
    free(gen.head);
    gen.head = util_xstrdup(
        "# The shared sound effects (SE_COMN.BIN): <number> <use|heard> <name>. A frame asks for effect N with se 128 + N.\n"
        "# \"use\" is taken from where the sound is used, nobody heard it; \"heard\" is a person's, and stays.\n");
    for (int no = 0; no <= SOUND_NAMES_EFFECT_MAX; no++) {
        StrBuf text, notes;
        sb_init(&text);
        sb_init(&notes);
        By by = effect_name(casts, ids, n, hit_rows, no, &text, &notes);
        add_name(&gen, no, by, silent.no[no], &text, &notes, counts);
        sb_free(&text);
        sb_free(&notes);
    }
    bool ok = write_names(dir, SOUND_NAMES_EFFECTS, &gen);
    sound_names_free(&gen);
    return ok;
}

int main(int argc, char **argv)
{
    const char *root_arg = NULL, *out_arg = NULL;
    int ids[CONSTANTS_N_CHARACTERS], n = 0;
    bool some = false;
    for (int i = 1; i < argc; i++) {
        int64_t v = 0;
        if (!strcmp(argv[i], "--root") && i + 1 < argc) {
            root_arg = argv[++i];
        } else if (!strcmp(argv[i], "--out") && i + 1 < argc) {
            out_arg = argv[++i];
        } else if (!strcmp(argv[i], "--char") && i + 1 < argc && util_py_int(argv[i + 1], 0, &v) && v >= 0 &&
                   v < CONSTANTS_N_CHARACTERS && n < CONSTANTS_N_CHARACTERS) {
            ids[n++] = (int)v;
            some = true;
            i++;
        } else {
            fprintf(stderr, "usage: gen_sound_names [--root DIR] [--out DIR] [--char N]...\n");
            return 2;
        }
    }
    if (!some) {
        for (int c = 0; c < CONSTANTS_N_CHARACTERS; c++) {
            if (c < 0x18 || c > 0x1A) ids[n++] = c;
        }
    }
    char *root;
    if (root_arg) {
        root = util_xstrdup(root_arg);
    } else {
        char *cwd = _getcwd(NULL, 0);
        root = cwd ? mod_version_find_root(cwd) : NULL;
        free(cwd);
        if (!root) {
            fprintf(stderr, "gen_sound_names: no --root given and no VERSION with .git above the current directory\n");
            return 1;
        }
    }
    calc_root_set(root); /* the move rows read the repository */
    char *dir = out_arg ? util_xstrdup(out_arg) : util_path_join(root, SOUND_NAMES_DIR);

    CharUses *casts = util_xcalloc((size_t)n, sizeof *casts);
    int hit_rows[29] = {0}, unread = 0, failed = 0;
    Counts voice_counts = {{0}, 0}, effect_counts = {{0}, 0};
    for (int c = 0; c < n; c++) {
        if (!load_uses(root, ids[c], &casts[c], hit_rows, &unread) ||
            !write_character(root, dir, ids[c], &casts[c], &voice_counts))
            failed++;
        editor_data_clear_caches();
        move_catalog_src_cache_clear();
    }
    if (!some && !failed && !write_effects(root, dir, casts, ids, (size_t)n, hit_rows, &effect_counts)) failed++;

    static const char *const BY_TEXT[N_BY] = {"one move", "several moves", "code", "other animations", "unused", "empty"};
    printf("%d characters, %d failed; %d calls in their code with a number not read\n", n, failed, unread);
    printf("voices:");
    for (int i = 0; i < N_BY; i++) printf(" %s %d%s", BY_TEXT[i], voice_counts.by[i], i + 1 < N_BY ? "," : "\n");
    if (!some) {
        printf("effects:");
        for (int i = 0; i < N_BY; i++) printf(" %s %d%s", BY_TEXT[i], effect_counts.by[i], i + 1 < N_BY ? "," : "\n");
    }
    printf("named from use but play nothing: %d voices, %d effects\n", voice_counts.silent_used, effect_counts.silent_used);
    for (int c = 0; c < n; c++) {
        for (int i = 0; i <= SOUND_NAMES_VOICE_MAX; i++) uses_free(&casts[c].voice[i]);
        for (int i = 0; i <= SOUND_NAMES_EFFECT_MAX; i++) uses_free(&casts[c].effect[i]);
    }
    free(casts);
    free(dir);
    free(root);
    return failed ? 1 : 0;
}
