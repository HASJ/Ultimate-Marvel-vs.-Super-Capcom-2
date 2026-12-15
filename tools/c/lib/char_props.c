/* char_props: see char_props.h. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backup_git.h"
#include "char_props.h"
#include "code_timing.h"
#include "pyfloat.h"
#include "pyre.h"

const char *const char_props_src_files[3] = {"src/chrmove.c", "src/chrdef.c", "src/pl_fly.c"};
const char *const char_props_read_site_files[6] = {"src/pl_sub.c", "src/pl_act.c", "src/pl_com.c",
                                                    "src/pl_dmg.c", "src/s_pl27.c", "include/pl_def.h"};
const int char_props_air_dash_own[CHAR_PROPS_N_AIR_DASH_OWN] = {0x03, 0x0C, 0x0E, 0x10, 0x14, 0x27, 0x30};

#define X256 (1.0 / 256.0) /* 1/256 dot */

static char *xprintf(const char *fmt, ...) UTIL_PRINTF(1, 2);
static char *xprintf(const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    return sb_take(&sb);
}

/* an error of another type than SrcPatchError (OverflowError, ValueError) */
static bool cp_err(SrcPatchErr *err, const char *type, const char *msg)
{
    err->type = type;
    err->msg = util_xstrdup(msg);
    return false;
}

static double f32(double x)
{
    return (double)(float)x;
}

/* ---------------------------------------------------------------------------
 * Reading C
 * --------------------------------------------------------------------------- */

/* _mask: every comment turned into spaces (newlines kept), so offsets and line numbers stay the same. The Python's
 * re.sub of the block-or-line comment pattern (re.S) as one scan: from left to right, a block opener with a closer after
 * it is a comment up to the first such closer (an opener with none matches neither branch and is passed by one
 * character), and "//" is one up to the line's end. */
static char *cp_mask(const char *text)
{
    size_t n = strlen(text), i = 0;
    char *out = util_xstrndup(text, n);
    bool closer_left = true; /* false once no closer follows: none follows any later opener either */
    while (i + 1 < n) {
        size_t end = 0;
        if (text[i] == '/' && text[i + 1] == '*') {
            const char *close = closer_left ? strstr(text + i + 2, "*/") : NULL;
            if (!close) {
                closer_left = false;
                i++;
                continue;
            }
            end = (size_t)(close - text) + 2;
        } else if (text[i] == '/' && text[i + 1] == '/') {
            const char *nl = strchr(text + i + 2, '\n');
            end = nl ? (size_t)(nl - text) : n;
        } else {
            i++;
            continue;
        }
        for (size_t k = i; k < end; k++)
            if (out[k] != '\n') out[k] = ' ';
        i = end;
    }
    return out;
}

static int64_t cp_line_of(const char *text, size_t offset)
{
    int64_t n = 1;
    for (size_t i = 0; i < offset && text[i]; i++)
        if (text[i] == '\n') n++;
    return n;
}

static int64_t cp_int(const char *tok)
{
    bool hex = false;
    for (const char *p = tok; p[0] && p[1]; p++)
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) hex = true;
    return strtoll(tok, NULL, hex ? 16 : 10);
}

/* the files read so far: their bytes and masked text */
typedef struct {
    char *path, *text, *masked;
} CpFile;
static VEC(CpFile) cp_files;

void char_props_clear_cache(void)
{
    for (size_t i = 0; i < cp_files.n; i++) {
        free(cp_files.v[i].path);
        free(cp_files.v[i].text);
        free(cp_files.v[i].masked);
    }
    VEC_FREE(&cp_files);
}

/* Drops the entries of the files under root (a mirror folder that is about to be deleted). The CharProps it gave out
 * own their strings, so nothing outlives the entries. */
void char_props_forget_root(const char *root)
{
    char *base = backup_git_path_norm(root);
    size_t n = strlen(base), keep = 0;
    for (size_t i = 0; i < cp_files.n; i++) {
        CpFile *f = &cp_files.v[i];
        if (!strncmp(f->path, base, n) && (f->path[n] == '\\' || f->path[n] == '/')) {
            free(f->path);
            free(f->text);
            free(f->masked);
        } else {
            cp_files.v[keep++] = *f;
        }
    }
    cp_files.n = keep;
    free(base);
}

size_t char_props_cache_count(void)
{
    return cp_files.n;
}

/* _file: (text, masked text) of root/rel. The pointers stay valid until the file's bytes change and it is read
 * again. */
static bool cp_file(const char *root, const char *rel, const char **text, const char **masked, SrcPatchErr *err)
{
    char *path = backup_git_path_join(root, rel), *t;
    if (!util_file_exists(path)) {
        char *parent = util_xstrdup(path), *slash = strrchr(parent, '\\'), *r = code_timing_py_repr_str(path);
        bool dir = true;
        if (slash) {
            *slash = 0;
            dir = util_file_exists(parent);
        }
        if (dir)
            src_patch_fail(err, "cannot read %s: [WinError 2] The system cannot find the file specified: %s", path, r);
        else
            src_patch_fail(err, "cannot read %s: [WinError 3] The system cannot find the path specified: %s", path, r);
        free(r);
        free(parent);
        free(path);
        return false;
    }
    t = src_patch_read(path, err);
    if (!t) {
        free(path);
        return false;
    }
    for (size_t i = 0; i < cp_files.n; i++) {
        CpFile *f = &cp_files.v[i];
        if (strcmp(f->path, path)) continue;
        if (strcmp(f->text, t)) {
            free(f->text);
            free(f->masked);
            f->text = t;
            f->masked = cp_mask(t);
        } else {
            free(t);
        }
        free(path);
        *text = f->text;
        *masked = f->masked;
        return true;
    }
    {
        CpFile f;
        f.path = path;
        f.text = t;
        f.masked = cp_mask(t);
        VEC_PUSH(&cp_files, f);
        *text = f.text;
        *masked = f.masked;
    }
    return true;
}

typedef struct {
    size_t s, e;
} CpSpan;

/* _Table: the numbers of one C table, their offsets in the file's text, and the values */
typedef struct {
    char *path;
    const char *text;
    VEC(CpSpan) spans;
    CharPropsInts values;
} CpTable;

static void cp_table_free(CpTable *t)
{
    free(t->path);
    VEC_FREE(&t->spans);
    VEC_FREE(&t->values);
}

static bool cp_table(const char *root, const char *rel, const char *name, CpTable *t, SrcPatchErr *err)
{
    const char *text, *masked;
    char *esc, *pat;
    PyReMatch *m, *n;
    PyReIter *it;
    size_t len, i, base;
    int depth = 0;
    memset(t, 0, sizeof *t);
    if (!cp_file(root, rel, &text, &masked, err)) return false;
    esc = pyre_escape(name);
    pat = xprintf("\\b%s\\s*(?:\\[[^\\]]*\\]\\s*)+=\\s*\\{", esc);
    m = pyre_search(pyre_cached(pat, 0), masked, 0, PYRE_END);
    free(pat);
    free(esc);
    if (!m) return src_patch_fail(err, "%s has no table %s", rel, name);
    len = strlen(masked);
    base = (size_t)pyre_m_end(m, 0);
    i = base - 1;
    pyre_match_free(m);
    while (i < len) {
        if (masked[i] == '{') depth++;
        else if (masked[i] == '}') depth--;
        i++;
        if (depth == 0) break;
    }
    it = pyre_finditer(pyre_cached("-?(?:0[xX][0-9a-fA-F]+|\\d+)", 0), masked, base, i - 1);
    while ((n = pyre_iter_next(it))) {
        CpSpan sp;
        char *g = pyre_m_group(n, 0);
        sp.s = (size_t)pyre_m_start(n, 0);
        sp.e = (size_t)pyre_m_end(n, 0);
        VEC_PUSH(&t->spans, sp);
        VEC_PUSH(&t->values, cp_int(g));
        free(g);
        pyre_match_free(n);
    }
    pyre_iter_free(it);
    t->path = backup_git_path_join(root, rel);
    t->text = text;
    return true;
}

bool char_props_table_values(const char *root, const char *rel, const char *name, CharPropsInts *values,
                             SrcPatchErr *err)
{
    CpTable t;
    VEC_FREE(values);
    err->type = NULL;
    err->msg = NULL;
    if (!cp_table(root, rel, name, &t, err)) return false;
    for (size_t i = 0; i < t.values.n; i++) VEC_PUSH(values, t.values.v[i]);
    cp_table_free(&t);
    return true;
}

/* _site: "rel:line" of the first match of pattern that is not on an extern line; NULL for None */
static char *cp_site(const char *root, const char *rel, const char *pattern)
{
    const char *text, *masked;
    SrcPatchErr e = {0};
    PyReIter *it;
    PyReMatch *m;
    char *out = NULL;
    if (!cp_file(root, rel, &text, &masked, &e)) {
        src_patch_err_free(&e);
        return NULL;
    }
    it = pyre_finditer(pyre_cached(pattern, 0), masked, 0, PYRE_END);
    while (!out && (m = pyre_iter_next(it))) {
        size_t st = (size_t)pyre_m_start(m, 0), ls = st;
        char *seg, *l;
        bool ext;
        while (ls > 0 && masked[ls - 1] != '\n') ls--;
        seg = util_xstrndup(masked + ls, st - ls);
        l = util_py_lstrip(seg);
        ext = util_startswith(l, "extern");
        free(l);
        free(seg);
        if (!ext) out = xprintf("%s:%lld", rel, (long long)cp_line_of(masked, st));
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

/* ---------------------------------------------------------------------------
 * Properties
 * --------------------------------------------------------------------------- */

void char_props_free(CharProps *cp)
{
    for (size_t i = 0; i < cp->props.n; i++) {
        CharProp *p = &cp->props.v[i];
        free(p->id);
        free(p->group);
        free(p->name);
        free(p->table);
        free(p->subscripts);
        free(p->file);
        free(p->unit);
        free(p->dots_unit);
        free(p->ctype);
        strlist_free(&p->read_at);
        free(p->description);
        free(p->note);
    }
    for (size_t i = 0; i < cp->constants.n; i++) {
        CharConstant *c = &cp->constants.v[i];
        free(c->id);
        free(c->group);
        free(c->name);
        free(c->file);
        free(c->function);
        free(c->expr);
        free(c->unit);
        free(c->description);
        free(c->kind);
        free(c->axis);
    }
    for (size_t i = 0; i < cp->readonly.n; i++) {
        CharReadOnly *r = &cp->readonly.v[i];
        free(r->group);
        free(r->name);
        free(r->file);
        free(r->function);
        free(r->expr);
        free(r->why);
    }
    VEC_FREE(&cp->props);
    VEC_FREE(&cp->jumps);
    VEC_FREE(&cp->constants);
    VEC_FREE(&cp->readonly);
}

CharProp *char_props_get(const CharProps *cp, const char *ident)
{
    for (size_t i = 0; i < cp->props.n; i++)
        if (!strcmp(cp->props.v[i].id, ident)) return &cp->props.v[i];
    return NULL;
}

CharConstant *char_props_constant(const CharProps *cp, const char *ident)
{
    for (size_t i = 0; i < cp->constants.n; i++)
        if (!strcmp(cp->constants.v[i].id, ident)) return &cp->constants.v[i];
    return NULL;
}

static void cp_push_unique(StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return;
    strlist_push(l, s);
}

StrList char_props_groups(const CharProps *cp)
{
    StrList seen = {0};
    for (size_t i = 0; i < cp->props.n; i++) cp_push_unique(&seen, cp->props.v[i].group);
    for (size_t i = 0; i < cp->constants.n; i++) cp_push_unique(&seen, cp->constants.v[i].group);
    return seen;
}

bool char_props_prop_dots(const CharProp *p, double *dots)
{
    if (!p->has_scale) return false;
    *dots = (double)p->value * p->scale;
    return true;
}

char *char_props_prop_describe(const CharProp *p)
{
    StrBuf sb;
    double d;
    sb_init(&sb);
    sb_printf(&sb, "%s = %lld (%s)", p->name, (long long)p->value, p->unit);
    if (char_props_prop_dots(p, &d)) {
        sb_puts(&sb, "; = ");
        pyfloat_format_sb(&sb, d, "g");
        sb_printf(&sb, " %s", p->dots_unit);
    }
    sb_printf(&sb, "; %s%s", p->table, p->subscripts);
    if (p->read_at.n) {
        sb_puts(&sb, "; read at ");
        for (size_t i = 0; i < p->read_at.n; i++) sb_printf(&sb, "%s%s", i ? ", " : "", p->read_at.v[i]);
    }
    if (!p->used) sb_printf(&sb, "; NOT READ: %s", p->note);
    return sb_take(&sb);
}

char *char_props_constant_describe(const CharConstant *c)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s = ", c->name);
    pyfloat_format_sb(&sb, c->value, "g");
    sb_printf(&sb, " %s  [%s:%lld %s: %s]", c->unit, c->file, (long long)c->line, c->function, c->expr);
    return sb_take(&sb);
}

char *char_props_readonly_describe(const CharReadOnly *r)
{
    return xprintf("%s: %s  [%s:%lld %s] (%s)", r->name, r->expr, r->file, (long long)r->line, r->function, r->why);
}

/* -- the families of air dash -- */

const char *char_props_air_dash_family(int64_t char_id)
{
    for (int i = 0; i < CHAR_PROPS_N_AIR_DASH_OWN; i++)
        if (char_props_air_dash_own[i] == char_id) return "own";
    switch (char_id) {
    case 0x0A: return "rogue";
    case 0x35: return "blackheart";
    case 0x0F: case 0x2E: case 0x33: return "doom";
    case 0x25: case 0x2A: case 0x2C: return "storm";
    default: return "default";
    }
}

/* the families in the order of the tables below; "own" is not in them */
static const char *const FAMILIES[5] = {"default", "rogue", "doom", "storm", "blackheart"};

static const char *family_text(const char *fam)
{
    static const char *const text[6] = {
        "the hop back that most characters air dash with (fly_start in pl_fly.c)",
        "Rogue's hop back (fly_start2 in pl_fly.c, the default hop with a short lock-out)",
        "the flight dash of Doom, War Machine and Iron Man (fly_start3 in pl_fly.c)",
        "the flight dash of Storm, Magneto and Dhalsim (fly_start4 in pl_fly.c)",
        "Blackheart's jump to the side (fly_start5 in pl_fly.c)",
        "a routine of the character's own (TBL_AIR_DASH): this row is not read",
    };
    for (int i = 0; i < 5; i++)
        if (!strcmp(fam, FAMILIES[i])) return text[i];
    return text[5];
}

static const char *const AD_COLUMNS[5][5] = {
    {"hop-back speed", "hop-back slow-down", "frames of the hop", NULL, NULL},
    {"hop-back speed", "hop-back slow-down", "frames of the hop", NULL, NULL},
    {"dash speed", "dash slow-down", "frames of the dash", NULL, NULL},
    {"dash speed", "dash slow-down", "frames of the dash", NULL, NULL},
    {"sideways speed", "sideways slow-down", NULL, "rise speed", "gravity"},
};
static const char *const AD_UNITS[5][5] = {
    {"1/256 dot per frame", "1/256 dot per frame, each frame", "frames", "", ""},
    {"1/256 dot per frame", "1/256 dot per frame, each frame", "frames", "", ""},
    {"1/100 dot per frame along the stick's angle", "1/100 dot per frame, each frame", "frames", "", ""},
    {"1/100 dot per frame along the stick's angle", "1/100 dot per frame, each frame", "frames", "", ""},
    {"1/256 dot per frame", "1/256 dot per frame, each frame", "frames", "1/256 dot per frame",
     "1/256 dot per frame, each frame"},
};
static const double AD_SCALE[5][5] = {
    {X256, X256, 0, 0, 0}, {X256, X256, 0, 0, 0}, {0.01, 0.01, 0, 0, 0}, {0.01, 0.01, 0, 0, 0},
    {X256, X256, 0, X256, X256},
}; /* 0 is None */

/* -- the specs of the tables -- */

typedef struct {
    const char *file;
    char *pattern;
} CpRead;

typedef struct {
    const char *prefix, *group, *table, *file;
    int stride; /* numbers a character has in the table */
    const char *ctype;
    int n_fields;
    char *suffix[12], *fname[12]; /* (id suffix, name) for each number of a row */
    const char *unit;
    bool has_scale;
    double scale;
    const char *dots_unit;
    int n_reads;
    CpRead reads[2];
    const char *desc;
    bool has_lo, has_hi; /* the lowest and highest number the game can use, when inside the C type's */
    int64_t lo, hi;
} CpSpec;

#define N_SPECS 26
static CpSpec cp_specs[N_SPECS];
static int cp_n_specs;

static CpSpec *spec(const char *prefix, const char *group, const char *table, int stride, const char *ctype,
                    const char *unit, bool has_scale, double scale, const char *dots_unit, const char *desc)
{
    CpSpec *s = &cp_specs[cp_n_specs++];
    s->prefix = prefix;
    s->group = group;
    s->table = table;
    s->file = !strcmp(table, "weight_tbl") || !strcmp(table, "pl_size_tbl") || !strcmp(table, "gauge_rate_tbl") ||
                      !strcmp(table, "def_rate_tbl") || !strcmp(table, "armor_tbl")
                  ? "src/chrdef.c"
                  : "src/chrmove.c";
    s->stride = stride;
    s->ctype = ctype;
    s->unit = unit;
    s->has_scale = has_scale;
    s->scale = scale;
    s->dots_unit = dots_unit;
    s->desc = desc;
    return s;
}

static void field(CpSpec *s, char *suffix, char *name)
{
    s->suffix[s->n_fields] = suffix;
    s->fname[s->n_fields++] = name;
}

static void reads(CpSpec *s, const char *file, char *pattern)
{
    s->reads[s->n_reads].file = file;
    s->reads[s->n_reads++].pattern = pattern;
}

static const char *const JUMP_DIRS[3][2] = {{"neutral", "neutral"}, {"fwd", "forward"}, {"back", "back"}};
static const char *const JUMP_FIELDS[4][2] = {
    {"rise", "rise speed"}, {"grav", "gravity"}, {"dx", "sideways speed"}, {"ddx", "sideways acceleration"}};

static void jump_spec(const char *prefix, const char *group, const char *table, const char *desc, char *pattern)
{
    CpSpec *s = spec(prefix, group, table, 12, "Sint16",
                     "1/256 dot per frame (a rate of change per frame for gravity and acceleration)", true, X256,
                     "dots per frame", desc);
    for (int d = 0; d < 3; d++)
        for (int f = 0; f < 4; f++)
            field(s, xprintf("%s_%s", JUMP_DIRS[d][0], JUMP_FIELDS[f][0]),
                  xprintf("%s, %s: %s", group, JUMP_DIRS[d][1], JUMP_FIELDS[f][1]));
    reads(s, "src/pl_sub.c", pattern);
}

static void two_fields(CpSpec *s, const char *fmt, const char *a, const char *an, const char *b, const char *bn)
{
    field(s, util_xstrdup(a), xprintf(fmt, an));
    field(s, util_xstrdup(b), xprintf(fmt, bn));
}

static void steering_fields(CpSpec *s, const char *fmt)
{
    static const char *const sticks[2][2] = {{"fwd", "forward"}, {"back", "back"}};
    for (int d = 0; d < 3; d++)
        for (int k = 0; k < 2; k++)
            field(s, xprintf("%s_%s", JUMP_DIRS[d][0], sticks[k][0]), xprintf(fmt, JUMP_DIRS[d][1], sticks[k][1]));
}

static void cp_build_specs(void)
{
    static const char *const lim[2][2] = {{"min", "limit toward the front"}, {"max", "limit away from the front"}};
    static const char *const jlims[4][4] = {
        {"jlim", "Jump", "jump_limit_tbl", "Jump"},
        {"jlim_up", "Jump", "jump_limit_up_tbl", "Jump when sped up"},
        {"sjlim", "Super jump", "sjump_limit_tbl", "Super jump"},
        {"sjlim_up", "Super jump", "sjump_limit_up_tbl", "Super jump when sped up"},
    };
    static const char *const hoplims[2][3] = {
        {"hoplim", "hop_limit_tbl", "Super Hop"}, {"hoplim_up", "hop_limit_up_tbl", "Super Hop when sped up"}};
    const char *walk_unit = "1/256 dot per frame";
    CpSpec *s;
    if (cp_n_specs) return;
    s = spec("walk", "Walking", "walk_spd_tbl", 2, "Sint16", walk_unit, true, X256, "dots per frame",
             "The speed of the walk, set when it starts (pl_walk_spd_set). A character who is sped up (Wolverine, "
             "Rogue, "
             "Spiral, Bone Wolverine in their speed-up) walks 1.25 times as fast. Index 0 is walking toward the "
             "opponent, 1 away.");
    two_fields(s, "Walk speed, %s", "fwd", "forward", "back", "backward");
    reads(s, "src/pl_sub.c", util_xstrdup("walk_spd_tbl\\[0\\]"));
    s = spec("walk_up", "Walking", "walk_spd_up_tbl", 2, "Sint16", walk_unit, true, X256, "dots per frame",
             "Only read by the ground brake (pl_brake_set): a sped-up character moving forward is stopped dead once "
             "its speed "
             "is no more than this number. The walk itself does not use it: it is walk_spd_tbl times 1.25.");
    two_fields(s, "Walk speed when sped up, %s", "fwd", "forward", "back", "backward");
    reads(s, "src/pl_act.c", util_xstrdup("walk_spd_up_tbl\\[pl_w->pl_type\\]"));
    s = spec("walk_armor", "Walking", "walk_spd_armor_tbl", 2, "Sint16", walk_unit, true, X256, "dots per frame",
             "The walk while the character has heavy armour (ARMOR_HEAVY, a state some hypers and Juggernaut-style "
             "moves "
             "give), instead of walk_spd_tbl.");
    two_fields(s, "Walk speed with heavy armour, %s", "fwd", "forward", "back", "backward");
    reads(s, "src/pl_sub.c", util_xstrdup("walk_spd_armor_tbl\\[0\\]"));
    reads(s, "src/pl_act.c", util_xstrdup("walk_spd_armor_tbl\\[pl_w->pl_type\\]"));
    jump_spec("jump", "Jump", "jump_spd_tbl",
              "A jump's start (pl_jump_spd_set, pl_sub.c): rise speed and gravity (up), sideways speed and "
              "acceleration. Each "
              "character has three rows of four numbers, in the order neutral (no sideways key), toward the front, "
              "away from "
              "the front; a negative sideways number is toward the front. The jump rises while the speed stays above "
              "0. Only "
              "the first 708 numbers are read (12 for each character); the table's second half is a ROM copy nothing "
              "reads.",
              util_xstrdup("jump_spd_from\\(\\s*pl_w,\\s*jump_spd_tbl"));
    jump_spec("sjump", "Super jump", "sjump_spd_tbl",
              "A super jump's start (pl_jump_spd_set with sjump_flag set): the same twelve numbers as a jump. The rise "
              "lasts "
              "until the speed reaches 0, then the character falls at sjump_fall_tbl's rate.",
              util_xstrdup("jump_spd_from\\(\\s*pl_w,\\s*sjump_spd_tbl"));
    jump_spec("airjump", "Air jump", "air_jump_spd_tbl",
              "The start of an air jump (pl_air_jump_spd_set, called by pl_air_jump_ck): twelve numbers laid out like "
              "a jump's. "
              "After a super jump the air jump keeps the super jump's gravity of -0.375 dot a frame (pl_air_jump_ck "
              "overrides "
              "gravity), so for that case the gravity numbers are not used.",
              util_xstrdup("jump_spd_from\\(\\s*pl_w,\\s*air_jump_spd_tbl"));
    for (int i = 0; i < 4; i++) {
        char *fmt = xprintf("%s: sideways speed %%s", jlims[i][3]);
        s = spec(jlims[i][0], jlims[i][1], jlims[i][2], 2, "Sint16", walk_unit, true, X256, "dots per frame",
                 "The sideways speed in the air is held between these two numbers (pl_jump_move, run every frame of a "
                 "jump). The "
                 "table's sign is the one jump_spd_tbl uses: the first number is the limit toward the front "
                 "(negative), the "
                 "second the limit away from it (positive).");
        two_fields(s, fmt, lim[0][0], lim[0][1], lim[1][0], lim[1][1]);
        reads(s, "src/pl_sub.c", xprintf("tbl = %s\\b", jlims[i][2]));
        free(fmt);
    }
    s = spec("sjfall", "Super jump", "sjump_fall_tbl", 1, "Sint16", "1/256 dot per frame, each frame", true, X256,
             "dots per frame\xc2\xb2",
             "Once a super jump's rise speed is spent (pl_sjump_top_ck), gravity becomes this number for the rest of "
             "the "
             "jump: a more negative number is a faster fall.");
    field(s, util_xstrdup("v"), util_xstrdup("Super jump: gravity after the top"));
    reads(s, "src/pl_sub.c", util_xstrdup("sjump_fall_tbl\\[pl_w->pl_type\\]"));
    s = spec("sjctrl", "Super jump", "sjump_ctrl_tbl", 6, "Sint16", "1/256 dot per frame, added each frame", true, X256,
             "dots per frame\xc2\xb2",
             "Steering a super jump (pl_sjump_ctrl): from the 8th frame, holding forward or back adds this much to the "
             "sideways speed every frame, by the jump's direction and by whether the stick is held forward or back.");
    steering_fields(s, "Super jump steering, %s jump, stick %s");
    reads(s, "src/pl_sub.c", util_xstrdup("sjump_ctrl_tbl\\[pl_w->pl_type\\]"));
    s = spec("hop_min", "Super Hop", "hop_min_rise_tbl", 1, "Sint16", "1/256 dot", true, X256, "dots above the floor",
             "A Super Hop (a super jump with down held for 5 frames, pl_hop_ck) can only start to stop once the "
             "fighter has "
             "risen this far over the floor: a press made lower waits until then. It sets the lowest hop. The stop "
             "itself "
             "(hop_stop) adds to it. The hop's steering (hopctrl, hoplim) starts when the stop does.");
    field(s, util_xstrdup("v"), util_xstrdup("Super Hop: lowest height it can stop at"));
    reads(s, "src/pl_sub.c", util_xstrdup("hop_min_rise_tbl\\[pl_w->pl_type\\]"));
    s->has_lo = true;
    s->lo = 0;
    s = spec("hop_stop", "Super Hop", "hop_stop_tbl", 1, "Uint8", "frames (1 to 63)", false, 0, "",
             "Once a Super Hop starts to stop (pl_hop_ck), the rise speed is multiplied each frame by (n-1)/n with n "
             "counting "
             "down from this number to 1, so 1 stops the rise at once and a bigger number is a longer, gentler stop "
             "that "
             "climbs higher. The game keeps 0x40 and 0x80 in the same counter for the hit lock and the wait, so it is "
             "1 to 63.");
    field(s, util_xstrdup("v"), util_xstrdup("Super Hop: frames its rise takes to stop"));
    reads(s, "src/pl_sub.c", util_xstrdup("hop_stop_tbl\\[pl_w->pl_type\\]"));
    s->has_lo = s->has_hi = true;
    s->lo = 1;
    s->hi = 63;
    s = spec("hop_on", "Super Hop", "hop_on_tbl", 1, "Uint8", "1 allowed, 0 off", false, 0, "",
             "Whether the character may Super Hop at all (pl_hop_ck). 1 lets it hop as above; 0 turns the hop off, so "
             "its super jump with down held stays a plain super jump: no stop, no cooldown, and the super jump's own "
             "steering. Every character starts with 1.");
    field(s, util_xstrdup("v"), util_xstrdup("Super Hop: allowed (1) or off (0)"));
    reads(s, "src/pl_sub.c", util_xstrdup("hop_on_tbl\\[pl_w->pl_type\\]"));
    s->has_lo = s->has_hi = true;
    s->lo = 0;
    s->hi = 1;
    s = spec("hopctrl", "Super Hop", "hop_ctrl_tbl", 6, "Sint16", "1/256 dot per frame, added each frame", true, X256,
             "dots per frame\xc2\xb2",
             "Steering a Super Hop (pl_sjump_ctrl): laid out like the super jump's (sjctrl) and used in its place from "
             "the frame "
             "the hop's stop starts (pl_hop_ck) until the fighter lands or a new jump starts (an air jump or a wall "
             "jump is "
             "a new jump and steers like a super jump). From the 8th frame of the jump, holding forward or back adds "
             "this "
             "much to the sideways speed every frame. It starts as a copy of the super jump's numbers.");
    steering_fields(s, "Super Hop steering, %s jump, stick %s");
    reads(s, "src/pl_sub.c", util_xstrdup("hop_ctrl_tbl\\[pl_w->pl_type\\]"));
    for (int i = 0; i < 2; i++) {
        char *fmt = xprintf("%s: sideways speed %%s", hoplims[i][2]);
        s = spec(hoplims[i][0], "Super Hop", hoplims[i][1], 2, "Sint16", walk_unit, true, X256, "dots per frame",
                 "The sideways speed in the air is held between these two numbers while a Super Hop is under way, in "
                 "place of "
                 "the super jump's (sjlim, pl_jump_move): from the frame the hop's stop starts until the fighter lands "
                 "or a new "
                 "jump starts. The first number is the limit toward the front (negative), the second the limit away "
                 "from it "
                 "(positive). It starts as a copy of the super jump's numbers.");
        two_fields(s, fmt, lim[0][0], lim[0][1], lim[1][0], lim[1][1]);
        reads(s, "src/pl_sub.c", xprintf("tbl = %s\\b", hoplims[i][1]));
        free(fmt);
    }
    s = spec("brake", "Walking", "brake_acc_tbl", 1, "Sint16", "1/256 dot per frame, each frame", true, X256,
             "dots per frame\xc2\xb2",
             "How fast a character stops after a dash or a slide (pl_brake_set): the sideways speed is cut by this "
             "much each "
             "frame until it reaches 0.");
    field(s, util_xstrdup("v"), util_xstrdup("Ground brake: slow-down per frame"));
    reads(s, "src/pl_act.c", util_xstrdup("brake_acc_tbl\\[pl_w->pl_type\\]"));
    s = spec("dash_y", "Air dash", "air_dash_y_tbl", 1, "Sint16", "1/256 dot", true, X256, "dots above the floor",
             "An air dash only starts above this height over the floor (pl_air_dash_ck, pl_air_dash_sw_ck). 0x3000 is "
             "48 dots; "
             "Storm and Magneto need 56. It does not change the dash's speed.");
    field(s, util_xstrdup("v"), util_xstrdup("Air dash height: lowest height an air dash can start at"));
    reads(s, "src/pl_com.c", util_xstrdup("air_dash_y_tbl\\[pl_w->pl_type\\]"));
    reads(s, "src/s_pl27.c", util_xstrdup("air_dash_y_tbl\\[pl_w->pl_type\\]"));
    s = spec("airjump_n", "Air jump", "air_jump_max_tbl", 1, "Uint8", "air jumps (0 none, 1 one, 2 two)", false, 0, "",
             "How many times the stick can make the character jump again in the air (pl_air_jump_ck, tried by "
             "act_jump_air and "
             "act_sjump_air in pl_main.c). 0 means none by the stick; code that calls pl_air_jump_ck itself (Akuma's "
             "air "
             "options, the jump cancels of pl_com.c) still allows one.");
    field(s, util_xstrdup("v"), util_xstrdup("Air jumps allowed"));
    reads(s, "src/pl_act.c", util_xstrdup("air_jump_max_tbl\\[pl_w->pl_type\\]"));
    reads(s, "include/pl_def.h", util_xstrdup("air_jump_max_tbl"));
    s = spec("weight", "Body", "weight_tbl", 1, "Uint8", "weight class (0 to 7)", false, 0, "",
             "Copied to pl_w->weight when the fighter is set up (pl_sub.c). It changes (1) how far a hit knocks the "
             "character "
             "back: a hit with no NO_WEIGHT flag adds weight_diff_tbl[victim weight - attacker weight + 7], from +3 "
             "(much "
             "lighter) to -3 (much heavier), to the knock-back level (dm_back_no_get in pl_dmg.c, 0 to 15); (2) the "
             "screen "
             "shake and the landing sound: 5 or more is heavy, below 5 is light (pl_bounce.c bounce_quake, pl_dm.c "
             "LAND_QUAKE, pl_main.c and sound.c); a weight over 5 also shakes the screen when it lands from a jump "
             "(pl_act.c). It does not change damage, gravity or any speed.");
    field(s, util_xstrdup("v"), util_xstrdup("Weight"));
    reads(s, "src/pl_sub.c", util_xstrdup("weight_tbl\\[pl_w->pl_type\\]"));
    s = spec("size", "Body", "pl_size_tbl", 4, "Uint8",
             "dots (top and bottom in dots up, front and back in dots sideways)", true, 1.0, "dots",
             "The body's box copied to the fighter when it is set up (size_top, size_bottom, size_front, size_back). "
             "The game "
             "uses it for effects (hit sparks, dash dust), for whether the character is on the screen (scr_in_ck in "
             "o_sub1.c: "
             "the camera) and for the computer's spacing. It is not the hit box, so it does not change what hits "
             "what.");
    field(s, util_xstrdup("top"), util_xstrdup("Body size: top"));
    field(s, util_xstrdup("bottom"), util_xstrdup("Body size: bottom"));
    field(s, util_xstrdup("front"), util_xstrdup("Body size: front"));
    field(s, util_xstrdup("back"), util_xstrdup("Body size: back"));
    reads(s, "src/pl_sub.c", util_xstrdup("pl_size_tbl\\[pl_w->pl_type\\]\\[0\\]"));
    s = spec("gauge", "Body", "gauge_rate_tbl", 1, "Sint8", "32nds (32 is normal)", true, 1 / 32.0, "times normal",
             "The meter the character earns when its attack hits is multiplied by this over 32 (dm_gauge_add in "
             "pl_dmg.c): "
             "32 is normal, 16 half, 64 double. It is read for the attacker, so it is the character's own attack gain, "
             "not "
             "what it gets for being hit.");
    field(s, util_xstrdup("v"), util_xstrdup("Meter gain rate"));
    reads(s, "src/pl_dmg.c", util_xstrdup("gauge_rate_tbl\\[at_w->pl_type\\]"));
    s = spec("def_rate", "Body", "def_rate_tbl", 1, "Uint8", "32nds (32 is normal)", true, 1 / 32.0, "times normal",
             "The damage the character takes is multiplied by this over 32 (dm_calc in pl_dmg.c): 32 is normal, 28 "
             "takes "
             "7/8 of it, 38 takes 19/16. It is the game's real difference in health between characters. A hit never "
             "does "
             "less than 1. For a character the computer plays, cpu_def_rate_tbl multiplies it again by the level of "
             "play.");
    field(s, util_xstrdup("v"), util_xstrdup("Damage taken"));
    reads(s, "src/pl_dmg.c", util_xstrdup("def_rate_tbl\\[dm_w->pl_type\\]"));
    s = spec("armor", "Body", "armor_tbl", 2, "Sint8", "frames, hits", false, 0, "",
             "The character's own armour (armor_init in pl_dmg.c): armor_time and armor_max, set when it comes in; "
             "they "
             "are the armour's time and its hit count for the characters with an armour move.");
    field(s, util_xstrdup("time"), util_xstrdup("Armour: frames"));
    field(s, util_xstrdup("max"), util_xstrdup("Armour: hits it takes"));
    reads(s, "src/pl_dmg.c", util_xstrdup("armor_tbl\\[pl_w->pl_type\\]\\[0\\]"));
    if (cp_n_specs != N_SPECS) util_die("char_props: %d specs", cp_n_specs);
}

static void ctype_range(const char *ctype, int64_t *lo, int64_t *hi)
{
    if (!strcmp(ctype, "Sint16")) *lo = -32768, *hi = 32767;
    else if (!strcmp(ctype, "Uint8")) *lo = 0, *hi = 255;
    else if (!strcmp(ctype, "Sint8")) *lo = -128, *hi = 127;
    else *lo = -2147483647LL - 1, *hi = 2147483647LL;
}

static bool cp_spec_props(const char *root, int64_t char_id, const CpSpec *sp, CharProps *cp, SrcPatchErr *err)
{
    CpTable t;
    StrList rd = {0};
    int64_t lo, hi;
    if (!cp_table(root, sp->file, sp->table, &t, err)) return false;
    for (int r = 0; r < sp->n_reads; r++) {
        char *site = cp_site(root, sp->reads[r].file, sp->reads[r].pattern);
        if (site) strlist_push(&rd, site);
        free(site);
    }
    ctype_range(sp->ctype, &lo, &hi);
    if (sp->has_lo) lo = sp->lo;
    if (sp->has_hi) hi = sp->hi;
    for (int k = 0; k < sp->n_fields; k++) {
        int64_t idx = char_id * sp->stride + k;
        CharProp p;
        bool ajm = !strcmp(sp->table, "air_jump_max_tbl");
        if (idx >= (int64_t)t.values.n) {
            src_patch_fail(err, "%s has %zu numbers; %s 0x%02llx is not there", sp->table, t.values.n, sp->prefix,
                           (long long)char_id);
            strlist_free(&rd);
            cp_table_free(&t);
            return false;
        }
        memset(&p, 0, sizeof p);
        p.id = strcmp(sp->suffix[k], "v") ? xprintf("%s_%s", sp->prefix, sp->suffix[k]) : util_xstrdup(sp->prefix);
        p.group = util_xstrdup(sp->group);
        p.name = util_xstrdup(sp->fname[k]);
        p.table = util_xstrdup(sp->table);
        if (sp->stride == 12) p.subscripts = xprintf("[0x%02llx*12+%d]", (long long)char_id, k);
        else if (sp->stride == 6) p.subscripts = xprintf("[0x%02llx][%d][%d]", (long long)char_id, k / 2, k % 2);
        else if (sp->stride == 1) p.subscripts = xprintf("[0x%02llx]", (long long)char_id);
        else p.subscripts = xprintf("[0x%02llx][%d]", (long long)char_id, k);
        p.file = util_xstrdup(sp->file);
        p.index = idx;
        p.value = t.values.v[idx];
        p.unit = util_xstrdup(sp->unit);
        p.has_scale = sp->has_scale;
        p.scale = sp->scale;
        p.dots_unit = util_xstrdup(sp->dots_unit);
        p.ctype = util_xstrdup(sp->ctype);
        p.lo = ajm ? 0 : lo;
        p.hi = ajm ? 2 : hi;
        for (size_t i = 0; i < rd.n; i++) strlist_push(&p.read_at, rd.v[i]);
        p.description = util_xstrdup(sp->desc);
        p.used = true;
        p.note = util_xstrdup("");
        VEC_PUSH(&cp->props, p);
    }
    strlist_free(&rd);
    cp_table_free(&t);
    return true;
}

static void cp_air_dash_props(const char *root, int64_t char_id, const CpTable *tbl, CharProps *cp)
{
    static const char *const names[5] = {"speed", "slow-down", "frames", "rise speed", "gravity"};
    const char *fam = char_props_air_dash_family(char_id);
    char *pl_fly = cp_site(root, "src/pl_fly.c", "Sint16 \\*p = air_dash_spd_tbl\\[pl_w->pl_type\\]");
    int f = -1;
    for (int i = 0; i < 5; i++)
        if (!strcmp(fam, FAMILIES[i])) f = i;
    for (int k = 0; k < 5; k++) {
        const char *col = f >= 0 ? AD_COLUMNS[f][k] : NULL, *unit = f >= 0 ? AD_UNITS[f][k] : "";
        double scale = f >= 0 ? AD_SCALE[f][k] : 0;
        bool used = col != NULL;
        int64_t idx = char_id * 5 + k;
        CharProp p;
        if (!unit[0]) unit = k == 2 && used ? "frames" : "not read";
        if (idx >= (int64_t)tbl->values.n) util_die("IndexError: list index out of range (air_dash_spd_tbl)");
        memset(&p, 0, sizeof p);
        p.id = xprintf("airdash_%d", k);
        p.group = util_xstrdup("Air dash");
        p.name = xprintf("Air dash: %s", col ? col : names[k]);
        p.table = util_xstrdup("air_dash_spd_tbl");
        p.subscripts = xprintf("[0x%02llx][%d]", (long long)char_id, k);
        p.file = util_xstrdup("src/chrmove.c");
        p.index = idx;
        p.value = tbl->values.v[idx];
        p.unit = util_xstrdup(unit);
        p.has_scale = scale != 0;
        p.scale = scale;
        p.dots_unit = util_xstrdup(scale != 0 ? "dots per frame" : "");
        p.ctype = util_xstrdup("Sint16");
        p.lo = -32768;
        p.hi = 32767;
        strlist_push(&p.read_at, pl_fly ? pl_fly : "src/pl_fly.c");
        p.description = xprintf("Air dash speed of %s. Each character has its own row, so changing it leaves the "
                                "others of its family alone.",
                                family_text(fam));
        p.used = used;
        if (!strcmp(fam, "own"))
            p.note = util_xstrdup("this character runs its own air dash routine; the constants of it are listed as "
                                  "Constants");
        else if (!used) p.note = xprintf("the %s take-off does not read this number", fam);
        else p.note = util_xstrdup("");
        VEC_PUSH(&cp->props, p);
    }
    free(pl_fly);
}

/* ---------------------------------------------------------------------------
 * Jumps, worked out
 * --------------------------------------------------------------------------- */

void char_props_simulate_jump(int64_t rise_raw, int64_t grav_raw, bool has_fall, int64_t fall_raw, bool ground,
                              int64_t max_frames, double *peak_out, int64_t *peak_frame_out, int64_t *air_frames)
{
    double k = f32(2.142857);
    double spd = f32(f32((double)rise_raw * k) / 256.0);
    double acc = f32(f32((double)grav_raw * k) / 256.0);
    double fall = has_fall ? f32(f32((double)fall_raw * k) / 256.0) : 0.0;
    double pos = 0.0, peak = 0.0;
    int64_t peak_frame = 0;
    bool top_done = !has_fall;
    (void)ground;
    for (int64_t frame = 1; frame <= max_frames; frame++) {
        pos = f32(pos + spd);
        spd = f32(spd + acc);
        if (pos > peak) {
            peak = pos;
            peak_frame = frame;
        }
        if (!top_done && !(spd > 0.0)) {
            top_done = true;
            acc = fall;
        }
        if (spd < 0.0 && pos <= 0.0) {
            *peak_out = peak;
            *peak_frame_out = peak_frame;
            *air_frames = frame;
            return;
        }
    }
    *peak_out = peak;
    *peak_frame_out = peak_frame;
    *air_frames = max_frames;
}

static void cp_jump_infos(CharProps *cp, int64_t fall_raw)
{
    static const char *const kinds[3][2] = {{"jump", "jump"}, {"super jump", "sjump"}, {"air jump", "airjump"}};
    for (int kd = 0; kd < 3; kd++)
        for (int d = 0; d < 3; d++) {
            char *rid = xprintf("%s_%s_rise", kinds[kd][1], JUMP_DIRS[d][0]);
            char *gid = xprintf("%s_%s_grav", kinds[kd][1], JUMP_DIRS[d][0]);
            const CharProp *rp = char_props_get(cp, rid), *gp = char_props_get(cp, gid);
            int64_t rise, grav;
            CharJump j;
            if (!rp || !gp) util_die("KeyError: %s", rp ? gid : rid);
            rise = rp->value;
            grav = gp->value;
            memset(&j, 0, sizeof j);
            char_props_simulate_jump(rise, grav, kd == 1, fall_raw, true, 2000, &j.peak, &j.peak_frame, &j.air_frames);
            j.note = "";
            if (kd == 2) {
                j.note = "from the height the air jump starts at, not the floor; air_frames is until it is back at "
                         "that height";
                if (rise <= 0 || grav >= 0) j.note = rise <= 0 ? "no rise" : "never falls";
            }
            j.kind = kinds[kd][0];
            j.direction = JUMP_DIRS[d][1];
            j.rise_speed = f32(f32((double)rise * f32(2.142857)) / 256.0);
            j.gravity = f32(f32((double)grav * f32(2.142857)) / 256.0);
            j.peak_dots = j.peak / CHAR_PROPS_DOT_Y;
            VEC_PUSH(&cp->jumps, j);
            free(rid);
            free(gid);
        }
}

/* ---------------------------------------------------------------------------
 * Constants in a character's routines
 * --------------------------------------------------------------------------- */

#define LIT "(?:DOT_(?P<ax>[XY])\\(\\s*(?P<dn>\\d+(?:\\.\\d+)?)f?\\s*\\)|(?P<fl>\\d+\\.\\d+)f)"
#define SINGLE_RE "^-?\\s*(?:DOT_(?P<ax1>[XY])\\(\\s*(?P<dn1>\\d+(?:\\.\\d+)?)f?\\s*\\)|(?P<fl1>\\d+\\.\\d+)f)$"
#define TERN_RE                                                                                                        \
    "^!?pl_w->\\w+\\s*\\?\\s*-?\\s*(?:DOT_[XY]\\(\\s*(?P<a1>\\d+(?:\\.\\d+)?)f?\\s*\\)|"                               \
    "(?P<a2>\\d+\\.\\d+)f)\\s*:\\s*-?\\s*"                                                                             \
    "(?:DOT_[XY]\\(\\s*(?P<b1>\\d+(?:\\.\\d+)?)f?\\s*\\)|(?P<b2>\\d+\\.\\d+)f)$"
#define STMT_RE "pl_w->(?P<f>spd\\.x|spd\\.y|acc\\.x|acc\\.y|timer0)\\s*=\\s*(?P<rhs>[^;{}]+?)\\s*;"
#define FUNC_RE                                                                                                        \
    "^(?:static\\s+)?(?:void|int|Uint8|Sint8|PLAYER_WORK\\s*\\*)\\s*(\\w+)\\s*"                                        \
    "\\(\\s*PLAYER_WORK\\s*\\*\\s*pl_w\\s*\\)\\s*\\n\\{"
#define SENTINEL_RE "case PL_SENTINEL :\\s*fly_pos_move\\(\\s*pl_w,\\s*(\\d+),\\s*ang\\s*\\)"

static const char *field_words(const char *f)
{
    if (!strcmp(f, "spd.x")) return "sideways speed";
    if (!strcmp(f, "acc.x")) return "sideways acceleration";
    if (!strcmp(f, "spd.y")) return "vertical speed";
    if (!strcmp(f, "acc.y")) return "vertical acceleration (gravity)";
    return "frames";
}

static void add_const(CharProps *cp, char *id, const char *group, char *name, const char *file, int64_t line,
                      const char *func, const char *expr, double value, bool is_int, const char *unit, char *desc,
                      const char *kind, const char *axis)
{
    CharConstant c;
    memset(&c, 0, sizeof c);
    c.id = id;
    c.group = util_xstrdup(group);
    c.name = name;
    c.file = util_xstrdup(file);
    c.line = line;
    c.function = util_xstrdup(func);
    c.expr = util_xstrdup(expr);
    c.value = value;
    c.value_is_int = is_int;
    c.unit = util_xstrdup(unit);
    c.description = desc;
    c.kind = util_xstrdup(kind);
    c.axis = util_xstrdup(axis);
    VEC_PUSH(&cp->constants, c);
}

static void add_ro(CharProps *cp, const char *group, const char *name, const char *file, int64_t line, const char *func,
                   const char *expr, const char *why)
{
    CharReadOnly r;
    r.group = util_xstrdup(group);
    r.name = util_xstrdup(name);
    r.file = util_xstrdup(file);
    r.line = line;
    r.function = util_xstrdup(func);
    r.expr = util_xstrdup(expr);
    r.why = util_xstrdup(why);
    VEC_PUSH(&cp->readonly, r);
}

static bool has_match(const char *pattern, const char *s)
{
    PyReMatch *m = pyre_search(pyre_cached(pattern, 0), s, 0, PYRE_END);
    bool found = m != NULL;
    pyre_match_free(m);
    return found;
}

static double to_float(const char *s)
{
    double v;
    char *e = NULL;
    if (!pyfloat_from_str(s, &v, &e)) util_die("%s", e);
    return v;
}

/* " ".join(s.split()) */
static char *squash(const char *s)
{
    StrList w = util_py_split_ws(s);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < w.n; i++) sb_printf(&sb, "%s%s", i ? " " : "", w.v[i]);
    strlist_free(&w);
    return sb_take(&sb);
}

static char *function_at(const char *masked, size_t region_start, size_t pos)
{
    PyReIter *it = pyre_finditer(pyre_cached(FUNC_RE, PYRE_M), masked, region_start, pos);
    PyReMatch *m;
    char *last = NULL;
    while ((m = pyre_iter_next(it))) {
        free(last);
        last = pyre_m_group(m, 1);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    if (!last || !last[0]) {
        free(last);
        last = util_xstrdup("?");
    }
    return last;
}

/* a group of a match, or "" when it did not take part; *took tells which */
static char *named_or_empty(const PyReMatch *m, const char *name, bool *took)
{
    char *g = pyre_m_named(m, name);
    *took = g != NULL;
    return g ? g : util_xstrdup("");
}

static bool cp_scan_region(const char *root, int64_t char_id, const char *rel, const char *routine, const char *group,
                           CharProps *cp, SrcPatchErr *err)
{
    const char *text, *masked;
    char *pat;
    PyReMatch *m, *n;
    PyReIter *it;
    size_t start, end;
    if (!cp_file(root, rel, &text, &masked, err)) return false;
    pat = xprintf("^(?:void|int)\\s*pl%02llx_%s\\s*\\(\\s*PLAYER_WORK\\s*\\*\\s*pl_w\\s*\\)\\s*\\n\\{",
                  (long long)char_id, routine);
    m = pyre_search(pyre_cached(pat, PYRE_M), masked, 0, PYRE_END);
    free(pat);
    if (!m) return true;
    pat = xprintf("^(?:void|int|Uint8|PLAYER_WORK\\s*\\*)\\s*pl%02llx_\\w+\\s*\\(", (long long)char_id);
    n = pyre_search(pyre_cached(pat, PYRE_M), masked, (size_t)pyre_m_end(m, 0), PYRE_END);
    free(pat);
    start = (size_t)pyre_m_start(m, 0);
    end = n ? (size_t)pyre_m_start(n, 0) : strlen(masked);
    pyre_match_free(m);
    pyre_match_free(n);
    it = pyre_finditer(pyre_cached(STMT_RE, 0), masked, start, end);
    while ((m = pyre_iter_next(it))) {
        char *fld = pyre_m_named(m, "f"), *raw = pyre_m_named(m, "rhs"), *rhs = squash(raw);
        int64_t line = cp_line_of(masked, (size_t)pyre_m_start(m, 0));
        char *func = function_at(masked, start, (size_t)pyre_m_start(m, 0));
        char *ident = xprintf("%s:%s:%lld:%s", routine, rel, (long long)line, fld);
        bool timer = !strcmp(fld, "timer0");
        char axis[2] = {timer ? 0 : fld[strlen(fld) - 1], 0};
        const char *word = field_words(fld);
        char *name = xprintf("%s: %s (%s)", group, word, func);
        bool has_digit = has_match("\\d", rhs);
        PyReMatch *sm = NULL, *tm = NULL;
        double val = 0;
        const char *kind = NULL;
        pyre_match_free(m);
        free(raw);
        if (timer) {
            PyReMatch *nm = pyre_fullmatch(pyre_cached("(\\d+)", 0), rhs, 0, PYRE_END);
            if (nm) {
                add_const(cp, ident, group, name, rel, line, func, rhs, (double)strtoll(rhs, NULL, 10), true, "frames",
                          xprintf("How many frames %s runs for.", func), "frames", "");
                ident = name = NULL;
                pyre_match_free(nm);
            } else if (has_digit) {
                add_ro(cp, group, name, rel, line, func, rhs, "the time is not one number");
            }
            goto next;
        }
        if (!has_digit) {
            add_ro(cp, group, name, rel, line, func, rhs, "not a number in the code");
            goto next;
        }
        sm = pyre_match(pyre_cached(SINGLE_RE, 0), rhs, 0, PYRE_END);
        tm = pyre_match(pyre_cached(TERN_RE, 0), rhs, 0, PYRE_END);
        if (sm) {
            bool took;
            char *dn = named_or_empty(sm, "dn1", &took);
            if (took) {
                val = to_float(dn);
                kind = "dots";
            } else {
                char *fl = pyre_m_named(sm, "fl1");
                val = to_float(fl) / (axis[0] == 'x' ? CHAR_PROPS_DOT_X : CHAR_PROPS_DOT_Y);
                kind = "raw";
                free(fl);
            }
            free(dn);
        } else if (tm) {
            bool a1, b1;
            char *a = named_or_empty(tm, "a1", &a1), *b = named_or_empty(tm, "b1", &b1);
            if (!a[0]) {
                free(a);
                a = pyre_m_named(tm, "a2");
            }
            if (!b[0]) {
                free(b);
                b = pyre_m_named(tm, "b2");
            }
            if (to_float(a) != to_float(b)) {
                add_ro(cp, group, name, rel, line, func, rhs, "the two directions use different numbers");
                free(a);
                free(b);
                goto next;
            }
            if (a1) {
                val = to_float(a);
                kind = "dots";
            } else {
                val = to_float(a) / (axis[0] == 'x' ? CHAR_PROPS_DOT_X : CHAR_PROPS_DOT_Y);
                kind = "raw";
            }
            free(a);
            free(b);
        } else {
            add_ro(cp, group, name, rel, line, func, rhs, "not one number");
            goto next;
        }
        if (val == 0) goto next; /* a clearing assignment (spd.y = 0), not a speed */
        {
            bool is_acc = util_startswith(fld, "acc");
            char *cap = util_xstrdup(word);
            for (char *q = cap + 1; *q; q++)
                if (*q >= 'A' && *q <= 'Z') *q = (char)(*q - 'A' + 'a');
            if (cap[0] >= 'a' && cap[0] <= 'z') cap[0] = (char)(cap[0] - 'a' + 'A');
            add_const(cp, ident, group, name, rel, line, func, rhs, pyfloat_round(val, 6), false,
                      is_acc ? "dots/frame\xc2\xb2" : "dots/frame",
                      xprintf("%s in %s, a number in the code. The sign (the direction the character faces) stays "
                              "as it is.",
                              cap, func),
                      kind, axis);
            free(cap);
            ident = name = NULL;
        }
    next:
        pyre_match_free(sm);
        pyre_match_free(tm);
        free(ident);
        free(name);
        free(func);
        free(rhs);
        free(fld);
    }
    pyre_iter_free(it);
    return true;
}

static bool cp_own_air_dash(const char *root, int64_t char_id, CharProps *cp, SrcPatchErr *err)
{
    char *rel = xprintf("src/s_pl%02llx.c", (long long)char_id);
    bool ok = true;
    if (char_id == 0x0C || char_id == 0x0E) {
        const char *text, *masked;
        char *pat, *func;
        PyReMatch *m;
        if (!cp_file(root, rel, &text, &masked, err)) {
            free(rel);
            return false;
        }
        pat = xprintf("^(?:void|int)\\s*pl%02llx_web_swing\\s*\\(", (long long)char_id);
        m = pyre_search(pyre_cached(pat, PYRE_M), masked, 0, PYRE_END);
        func = xprintf("pl%02llx_web_swing", (long long)char_id);
        add_ro(cp, "Air dash", "Air dash: the web swing", rel, m ? cp_line_of(masked, (size_t)pyre_m_start(m, 0)) : 0,
               func, "a swing along the web",
               "this character's TBL_AIR_DASH slot is its web swing (an arc, not a constant speed)");
        pyre_match_free(m);
        free(func);
        free(pat);
    } else {
        ok = cp_scan_region(root, char_id, rel, "air_dash", "Air dash", cp, err);
    }
    free(rel);
    return ok;
}

static int64_t site_line(const char *site)
{
    StrList parts;
    int64_t n = 0;
    if (!site) return 0;
    parts = util_py_split(site, ":");
    if (parts.n < 2 || !util_py_int(parts.v[1], 10, &n)) util_die("ValueError: bad site %s", site);
    strlist_free(&parts);
    return n;
}

/* Morrigan's air dash table (Sint32, 1/65536 dot) and Ken's (Sint8 dots): numbers in the character's file */
static bool cp_tables_as_constants(const char *root, int64_t char_id, CharProps *cp, SrcPatchErr *err)
{
    if (char_id == 0x03) {
        static const char *const names[3] = {"stick level", "stick down", "stick up"};
        static const char *const fields[4][3] = {{"spd.x", "sideways speed", "dots/frame"},
                                                 {"acc.x", "sideways acceleration", "dots/frame\xc2\xb2"},
                                                 {"spd.y", "vertical speed", "dots/frame"},
                                                 {"acc.y", "vertical acceleration", "dots/frame\xc2\xb2"}};
        const char *rel = "src/s_pl03.c", *text, *masked;
        CpTable t;
        char *site;
        int64_t line;
        if (!cp_table(root, rel, "air_dash_spd", &t, err)) return false;
        if (!cp_file(root, rel, &text, &masked, err)) {
            cp_table_free(&t);
            return false;
        }
        site = cp_site(root, rel, "air_dash_spd\\[no\\]\\[0\\]");
        line = site_line(site);
        for (int i = 0; i < 3; i++)
            for (int j = 0; j < 4; j++) {
                int k = i * 4 + j;
                char *expr = xprintf("air_dash_spd[%d][%d]", i, j);
                if ((size_t)k >= t.values.n) util_die("IndexError: list index out of range (air_dash_spd)");
                add_const(cp, xprintf("table:%s:air_dash_spd:%d", rel, k), "Air dash",
                          xprintf("Air dash, %s: %s", names[i], fields[j][1]), rel, line, "air_dash_start", expr,
                          pyfloat_round((double)t.values.v[k] / 65536.0, 6), false, fields[j][2],
                          util_xstrdup("A number of Morrigan's air dash table (1/65536 dot), by the stick's up/down at "
                                       "the start; a negative speed is toward the front. Her dash reads it when the "
                                       "dash starts."),
                          "table", fields[j][0] + 4);
                free(expr);
            }
        free(site);
        cp_table_free(&t);
    }
    if (char_id == 0x27) {
        static const struct {
            int d;
            const char *name;
        } dirs[6] = {{1, "back"},      {2, "forward"},      {4, "down"},
                     {5, "down-back"}, {6, "down-forward"}, {10, "up-forward"}};
        static const char *const fnames[2] = {"speed forward", "speed up"};
        const char *rel = "src/s_pl27.c";
        CpTable t;
        char *site;
        int64_t line;
        if (!cp_table(root, rel, "air_dash_dir_spd_tbl", &t, err)) return false;
        site = cp_site(root, rel, "air_dash_dir_spd_tbl\\[dir\\]\\[0\\]");
        line = site_line(site);
        for (int i = 0; i < 6; i++)
            for (int j = 0; j < 2; j++) {
                int k = dirs[i].d * 2 + j;
                char *expr = xprintf("air_dash_dir_spd_tbl[%d][%d]", dirs[i].d, j);
                if ((size_t)k >= t.values.n) util_die("IndexError: list index out of range (air_dash_dir_spd_tbl)");
                add_const(cp, xprintf("table:%s:air_dash_dir_spd_tbl:%d", rel, k), "Air dash",
                          xprintf("Air dash %s: %s", dirs[i].name, fnames[j]), rel, line, "air_dash_init", expr,
                          (double)t.values.v[k], false, "dots/frame",
                          util_xstrdup("Ken's air dash speed for this direction, in whole dots a frame (a Sint8): the "
                                       "dash runs 16 frames and slows to a stop over 32."),
                          "table", j == 0 ? "x" : "y");
                free(expr);
            }
        free(site);
        cp_table_free(&t);
    }
    return true;
}

/* _flies: the character's own code sets fly_flag */
static bool cp_flies(const char *root, int64_t char_id, bool *flies, SrcPatchErr *err)
{
    char *rel = xprintf("src/s_pl%02llx.c", (long long)char_id), *path = backup_git_path_join(root, rel);
    const char *text, *masked;
    bool ok = true;
    *flies = false;
    if (util_file_exists(path)) {
        ok = cp_file(root, rel, &text, &masked, err);
        if (ok) *flies = has_match("pl_w->fly_flag\\s*=\\s*1\\b", masked);
    }
    free(path);
    free(rel);
    return ok;
}

static bool cp_flight_constants(const char *root, int64_t char_id, CharProps *cp, SrcPatchErr *err)
{
    const char *rel = "src/pl_fly.c", *text, *masked;
    const char *desc = "The speed of flight while the stick is held (pl_fly), in 1/100 dot a frame along the stick's "
                       "angle (up and down in 1/125).";
    PyReMatch *m_sent, *m_def;
    bool flies = false;
    if (!cp_file(root, rel, &text, &masked, err)) return false;
    if (char_id != 0x34) {
        if (!cp_flies(root, char_id, &flies, err)) return false;
        if (!flies) return true;
        /* _flies may have read another file: masked of pl_fly.c is still the one read above */
    }
    m_sent = pyre_search(pyre_cached(SENTINEL_RE, 0), masked, 0, PYRE_END);
    m_def = pyre_search(pyre_cached("default :\\s*fly_pos_move\\(\\s*pl_w,\\s*(\\d+),\\s*ang\\s*\\)", 0), masked, 0,
                        PYRE_END);
    if (char_id == 0x34 && m_sent) {
        int64_t line = cp_line_of(masked, (size_t)pyre_m_start(m_sent, 0));
        char *g = pyre_m_group(m_sent, 1), *expr = xprintf("fly_pos_move( pl_w, %s, ang )", g);
        add_const(cp, xprintf("flight:%s:%lld", rel, (long long)line), "Flight",
                  util_xstrdup("Flight speed (Sentinel's own)"), rel, line, "pl_fly", expr, to_float(g) / 100.0, false,
                  "dots/frame", xprintf("%s Sentinel has a case of its own.", desc), "flight", "x");
        free(expr);
        free(g);
    } else if (m_def) {
        int64_t line = cp_line_of(masked, (size_t)pyre_m_start(m_def, 0));
        char *g = pyre_m_group(m_def, 1), *expr = xprintf("fly_pos_move( pl_w, %s, ang )", g);
        add_ro(cp, "Flight", "Flight speed", rel, line, "pl_fly", expr,
               "one number shared by every flier except Sentinel, so it is not a per-character setting");
        free(expr);
        free(g);
    }
    pyre_match_free(m_sent);
    pyre_match_free(m_def);
    return true;
}

/* The two branches of shl30_01_dm share their amounts between ground,
 * air and assist Coil. Match the complete routine, not an arbitrary
 * call to the same engine function elsewhere in the source. */
static const char *const coil_drain_file = "src/shl30_01.c";
static const struct {
    const char *id, *name, *unit, *desc;
    int max;
} coil_drain_fields[] = {
    {"coil:health_gain", "Punch: health restored", "HP units/event",
     "Health restored to Omega Red each drain event (limited by recoverable health).", 144},
    {"coil:health_loss", "Punch: victim health lost", "HP units/event",
     "Health removed from the held opponent each drain event.", 144},
    {"coil:meter_gain", "Kick: meter gained", "gauge units/event",
     "Hyper meter added to Omega Red's team each drain event. Maximum 72 before the optional double-gauge rule.", 72},
    {"coil:meter_loss", "Kick: victim meter lost", "gauge units/event",
     "Hyper meter removed from the victim's team each drain event. Maximum 72 before the optional double-gauge rule.", 72},
};

/* pl_dmg.c:vital_add/vital_sub clamp health at 0..200. Larger health
 * magnitudes are unnecessary for one event. gauge_add uses Sint16
 * arithmetic and handles only ONE carry/borrow of 144 per call, and
 * TARGET_DC may double the signed argument before that arithmetic.
 * 72 therefore preserves the 0..144 remainder for every legal
 * starting gauge value with either home-rule setting. */
int char_props_coil_drain_max(const char *ident)
{
    for (size_t i = 0; i < sizeof coil_drain_fields / sizeof *coil_drain_fields; i++)
        if (!strcmp(ident, coil_drain_fields[i].id)) return coil_drain_fields[i].max;
    return -1;
}

static PyReMatch *coil_drain_match(const char *masked)
{
    return pyre_search(pyre_cached(
        "static\\s+void\\s+shl30_01_dm\\s*\\(\\s*PLAYER_WORK\\s*\\*ew\\s*,\\s*"
        "SHL30_01_LOCAL_W\\s*\\*lw\\s*,\\s*PLAYER_WORK\\s*\\*pl_w\\s*\\)\\s*\\{\\s*"
        "if\\s*\\(\\s*pl_w->routine_2\\s*==\\s*9\\s*\\)\\s*\\{\\s*"
        "vital_add\\s*\\(\\s*pl_w\\s*,\\s*(0|[1-9][0-9]*)\\s*\\)\\s*;\\s*"
        "hold_damage\\s*\\(\\s*pl_w->catch_w\\s*,\\s*-(0|[1-9][0-9]*)\\s*\\)\\s*;\\s*\\}\\s*"
        "else\\s*\\{\\s*pl_gauge_add\\s*\\(\\s*pl_w\\s*,\\s*(0|[1-9][0-9]*)\\s*\\)\\s*;\\s*"
        "pl_gauge_add\\s*\\(\\s*pl_w->catch_w\\s*,\\s*-(0|[1-9][0-9]*)\\s*\\)\\s*;\\s*\\}\\s*\\}", 0),
        masked, 0, PYRE_END);
}

static bool cp_coil_drain(const char *root, CharProps *cp, SrcPatchErr *err)
{
    const char *text, *masked;
    if (!cp_file(root, coil_drain_file, &text, &masked, err)) return false;
    PyReMatch *m = coil_drain_match(masked);
    if (!m) {
        add_ro(cp, "Carbonadium Coil", "Drain amounts", coil_drain_file, 0,
            "shl30_01_dm", "Unrecognized drain routine",
            "The original two literal drain branches must be present to edit these amounts safely.");
        return true;
    }
    int64_t amounts[4];
    for (int i = 0; i < 4; i++) {
        char *g = pyre_m_group(m,i+1);
        bool ok = util_py_int(g,10,&amounts[i]) && amounts[i] >= 0 && amounts[i] <= coil_drain_fields[i].max;
        free(g);
        if (!ok) {
            pyre_match_free(m);
            add_ro(cp, "Carbonadium Coil", "Drain amounts", coil_drain_file, 0,
                "shl30_01_dm", "Drain value outside safe range",
                "Health amounts must be 0..144 and meter amounts 0..72 (safe with doubled gauge).");
            return true;
        }
    }
    for (int i = 0; i < 4; i++) {
        char *expr = pyre_m_group(m,i+1);
        add_const(cp, util_xstrdup(coil_drain_fields[i].id), "Carbonadium Coil",
            util_xstrdup(coil_drain_fields[i].name), coil_drain_file,
            cp_line_of(masked,(size_t)pyre_m_start(m,i+1)), "shl30_01_dm",
            expr, (double)amounts[i], true, coil_drain_fields[i].unit,
            util_xstrdup(coil_drain_fields[i].desc), "coil_drain", "");
        free(expr);
    }
    pyre_match_free(m);
    return true;
}

/* ---------------------------------------------------------------------------
 * The reader
 * --------------------------------------------------------------------------- */

static bool cp_read(const char *root, int64_t char_id, CharProps *cp, SrcPatchErr *err)
{
    CpTable t;
    char *rel, *path;
    bool ok = true;
    cp_build_specs();
    for (int i = 0; i < cp_n_specs; i++)
        if (!cp_spec_props(root, char_id, &cp_specs[i], cp, err)) return false;
    if (!cp_table(root, "src/chrmove.c", "air_dash_spd_tbl", &t, err)) return false;
    cp_air_dash_props(root, char_id, &t, cp);
    cp_table_free(&t);
    cp_jump_infos(cp, char_props_get(cp, "sjfall")->value);
    rel = xprintf("src/s_pl%02llx.c", (long long)char_id);
    path = backup_git_path_join(root, rel);
    if (util_file_exists(path)) {
        size_t nc = cp->constants.n, nr = cp->readonly.n;
        ok = cp_scan_region(root, char_id, rel, "dash", "Dash", cp, err);
        if (ok && cp->constants.n == nc && cp->readonly.n == nr) {
            const char *text, *masked;
            ok = cp_file(root, rel, &text, &masked, err);
            if (ok) {
                char *pat = xprintf("^(?:void|int)\\s*pl%02llx_dash\\s*\\(", (long long)char_id);
                char *func = xprintf("pl%02llx_dash", (long long)char_id);
                PyReMatch *m = pyre_search(pyre_cached(pat, PYRE_M), masked, 0, PYRE_END);
                add_ro(cp, "Dash", "Dash speed", rel, m ? cp_line_of(masked, (size_t)pyre_m_start(m, 0)) : 0, func,
                       "no speed is written in the routine",
                       "the dash speed comes from the animation or another routine, not a number here");
                pyre_match_free(m);
                free(func);
                free(pat);
            }
        }
        if (ok && !strcmp(char_props_air_dash_family(char_id), "own"))
            ok = cp_own_air_dash(root, char_id, cp, err) && cp_tables_as_constants(root, char_id, cp, err);
    }
    free(path);
    free(rel);
    return ok && cp_flight_constants(root, char_id, cp, err) &&
        (char_id != 0x30 || cp_coil_drain(root, cp, err));
}

bool char_props_read_character(const char *root, int64_t char_id, CharProps *out, SrcPatchErr *err)
{
    memset(out, 0, sizeof *out);
    err->type = NULL;
    err->msg = NULL;
    if (!src_patch_check_char(char_id, err)) return false;
    out->char_id = char_id;
    out->air_dash_family = char_props_air_dash_family(char_id);
    if (!cp_read(root, char_id, out, err)) {
        char_props_free(out);
        return false;
    }
    return true;
}

/* ---------------------------------------------------------------------------
 * Writing
 * --------------------------------------------------------------------------- */

static char *cp_format_like(const char *old, int64_t v)
{
    const char *o = old;
    bool hex = false;
    for (const char *p = old; p[0] && p[1]; p++)
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) hex = true;
    if (!hex) return xprintf("%lld", (long long)v);
    while (*o == '-') o++;
    {
        const char *digits = strlen(o) >= 2 ? o + 2 : "";
        int width = (int)strlen(digits);
        bool lower = true, alpha = false;
        unsigned long long mag = v < 0 ? 0ULL - (unsigned long long)v : (unsigned long long)v;
        for (const char *p = digits; *p; p++) {
            if (*p >= 'A' && *p <= 'Z') lower = false;
            if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) alpha = true;
        }
        return lower && alpha ? xprintf("%s%.2s%0*llx", v < 0 ? "-" : "", o, width, mag)
                              : xprintf("%s%.2s%0*llX", v < 0 ? "-" : "", o, width, mag);
    }
}

/* str(value) */
static char *num_str(CharPropsNum v)
{
    return v.is_float ? pyfloat_repr(v.f) : xprintf("%lld", (long long)v.i);
}

static double num_float(CharPropsNum v)
{
    return v.is_float ? v.f : (double)v.i;
}

/* the error of int(x) or round(x) for an infinite or NaN float */
static bool int_error(double x, SrcPatchErr *err)
{
    if (isnan(x)) return cp_err(err, "ValueError", "cannot convert float NaN to integer");
    return cp_err(err, "OverflowError", "cannot convert float infinity to integer");
}

static void begin(StrList *written, SrcPatchErr *err)
{
    strlist_free(written);
    err->type = NULL;
    err->msg = NULL;
}

/* one edit of the file's text, written */
static bool write_edit(const char *path, const char *text, size_t s, size_t e, const char *repl, StrList *written,
                       SrcPatchErr *err)
{
    SrcPatchEdits edits = {0};
    char *new_text;
    bool ok;
    src_patch_edit_push(&edits, s, e, repl);
    new_text = src_patch_apply(text, &edits);
    ok = src_patch_write(path, text, new_text, written, err);
    free(new_text);
    src_patch_edits_free(&edits);
    return ok;
}

static bool cp_set_property(const char *root, const CharProp *p, CharPropsNum value, StrList *written, SrcPatchErr *err)
{
    CpTable t;
    char *old, *repl;
    int64_t v;
    bool ok;
    if (value.is_float) {
        if (!isfinite(value.f)) return int_error(value.f, err);
        if (value.f != trunc(value.f)) {
            char *s = pyfloat_repr(value.f);
            src_patch_fail(err, "%s is a whole number of %s; %s is not", p->name, p->unit, s);
            free(s);
            return false;
        }
        if (!((double)p->lo <= value.f && value.f <= (double)p->hi)) {
            char *s = pyfloat_format(value.f == 0 ? 0.0 : value.f, ".0f"); /* int(value): -0.0 is 0 */
            src_patch_fail(err, "%s %s is outside %lld..%lld (%s)", p->name, s, (long long)p->lo, (long long)p->hi,
                           p->ctype);
            free(s);
            return false;
        }
        v = (int64_t)value.f;
    } else {
        v = value.i;
    }
    if (!(p->lo <= v && v <= p->hi))
        return src_patch_fail(err, "%s %lld is outside %lld..%lld (%s)", p->name, (long long)v, (long long)p->lo,
                              (long long)p->hi, p->ctype);
    if (!p->used && p->note[0] && !strcmp(p->table, "air_dash_spd_tbl"))
        return src_patch_fail(err, "%s: %s", p->name, p->note);
    if (!cp_table(root, p->file, p->table, &t, err)) return false;
    if ((size_t)p->index >= t.spans.n) util_die("IndexError: list index out of range (%s)", p->table);
    old = util_xstrndup(t.text + t.spans.v[p->index].s, t.spans.v[p->index].e - t.spans.v[p->index].s);
    repl = cp_format_like(old, v);
    ok = write_edit(t.path, t.text, t.spans.v[p->index].s, t.spans.v[p->index].e, repl, written, err);
    free(repl);
    free(old);
    cp_table_free(&t);
    return ok;
}

bool char_props_set_property(const char *root, int64_t char_id, const char *prop_id, CharPropsNum value,
                             StrList *written, SrcPatchErr *err)
{
    CharProps cp;
    CharProp *p;
    bool ok;
    begin(written, err);
    if (!src_patch_check_char(char_id, err)) return false;
    if (!char_props_read_character(root, char_id, &cp, err)) return false;
    p = char_props_get(&cp, prop_id);
    if (!p) {
        char *r = code_timing_py_repr_str(prop_id);
        ok = src_patch_fail(err, "character 0x%02llx has no property %s", (long long)char_id, r);
        free(r);
    } else {
        ok = cp_set_property(root, p, value, written, err);
    }
    char_props_free(&cp);
    return ok;
}

/* _fmt_float: "%.8f" without its trailing zeros, one kept after the point */
static char *fmt_float(double x)
{
    char *s = pyfloat_percent(x, "%.8f");
    size_t n = strlen(s);
    while (n && s[n - 1] == '0') s[--n] = 0;
    if (n && s[n - 1] == '.') {
        char *t = xprintf("%s0", s);
        free(s);
        s = t;
    }
    return s;
}

static bool cp_set_constant(const char *root, const CharConstant *c, const char *const_id, CharPropsNum value,
                            StrList *written, SrcPatchErr *err)
{
    const char *text, *masked;
    char *path, *pat, *esc, *rhs = NULL;
    const char *fld;
    size_t nlines = 1, ls = 0, line_len, i;
    PyReMatch *m;
    bool ok = false;
    double mag;
    SrcPatchEdits edits = {0};
    if (!cp_file(root, c->file, &text, &masked, err)) return false;
    path = backup_git_path_join(root, c->file);
    if (!strcmp(c->kind, "coil_drain")) {
        double amount = num_float(value);
        int field = -1;
        for (int j = 0; j < 4; j++)
            if (!strcmp(const_id,coil_drain_fields[j].id)) field = j;
        int max = char_props_coil_drain_max(const_id);
        if (field < 0 || !isfinite(amount) || amount != trunc(amount) || amount < 0 || amount > max) {
            src_patch_fail(err, "%s: enter a whole number from 0 to %d units per drain event", c->name, max);
            goto done;
        }
        m = coil_drain_match(masked);
        if (!m) {
            src_patch_fail(err, "Carbonadium Coil drain routine changed; read the properties again");
            goto done;
        }
        char *old = pyre_m_group(m,field+1);
        if (strcmp(old,c->expr)) {
            src_patch_fail(err, "Carbonadium Coil drain amount changed; read the properties again");
        } else {
            char *repl = xprintf("%lld",(long long)amount);
            ok = write_edit(path,text,(size_t)pyre_m_start(m,field+1),(size_t)pyre_m_end(m,field+1),repl,written,err);
            free(repl);
        }
        free(old);
        pyre_match_free(m);
        goto done;
    }
    if (!strcmp(c->kind, "table")) {
        StrList parts = util_py_split(const_id, ":");
        CpTable t;
        int64_t idx;
        bool morrigan;
        double raw;
        int64_t lo, hi;
        if (parts.n < 4 || !util_py_int(parts.v[3], 10, &idx)) util_die("ValueError: bad constant id %s", const_id);
        morrigan = !strcmp(parts.v[2], "air_dash_spd");
        ok = cp_table(root, c->file, parts.v[2], &t, err);
        strlist_free(&parts);
        if (!ok) goto done;
        ok = false;
        raw = num_float(value) * (morrigan ? 65536.0 : 1.0);
        if (!isfinite(raw)) {
            int_error(raw, err);
            cp_table_free(&t);
            goto done;
        }
        raw = nearbyint(raw);
        lo = morrigan ? -2147483647LL - 1 : -128;
        hi = morrigan ? 2147483647LL : 127;
        if (!((double)lo <= raw && raw <= (double)hi)) {
            char *s = num_str(value);
            src_patch_fail(err, "%s %s does not fit the table", c->name, s);
            free(s);
            cp_table_free(&t);
            goto done;
        }
        if (idx < 0 || (size_t)idx >= t.spans.n) util_die("IndexError: list index out of range (%s)", const_id);
        {
            char *old = util_xstrndup(t.text + t.spans.v[idx].s, t.spans.v[idx].e - t.spans.v[idx].s);
            char *repl = cp_format_like(old, (int64_t)raw);
            ok = write_edit(t.path, t.text, t.spans.v[idx].s, t.spans.v[idx].e, repl, written, err);
            free(repl);
            free(old);
        }
        cp_table_free(&t);
        goto done;
    }
    if (!strcmp(c->kind, "flight")) {
        double raw;
        m = pyre_search(pyre_cached(SENTINEL_RE, 0), masked, 0, PYRE_END);
        if (!m) {
            src_patch_fail(err, "pl_fly.c no longer has Sentinel's flight speed");
            goto done;
        }
        raw = num_float(value) * 100;
        if (!isfinite(raw)) {
            int_error(raw, err);
        } else if (raw = nearbyint(raw), !(1 <= raw && raw <= 32767)) {
            char *s = num_str(value);
            src_patch_fail(err, "flight speed %s does not fit a Sint16", s);
            free(s);
        } else {
            char *repl = xprintf("%lld", (long long)raw);
            ok = write_edit(path, text, (size_t)pyre_m_start(m, 1), (size_t)pyre_m_end(m, 1), repl, written, err);
            free(repl);
        }
        pyre_match_free(m);
        goto done;
    }
    for (i = 0; masked[i]; i++)
        if (masked[i] == '\n') nlines++;
    if (!(1 <= c->line && (size_t)c->line <= nlines)) {
        src_patch_fail(err, "%s has no line %lld; read the properties again", c->file, (long long)c->line);
        goto done;
    }
    for (int64_t k = 1; k < c->line; k++) ls = (size_t)(strchr(masked + ls, '\n') - masked) + 1;
    line_len = strcspn(masked + ls, "\n");
    fld = strrchr(c->id, ':') + 1;
    esc = pyre_escape(fld);
    pat = xprintf("pl_w->%s\\s*=\\s*(?P<rhs>[^;{}]+?)\\s*;", esc);
    m = pyre_search(pyre_cached(pat, 0), masked, ls, ls + line_len + 1);
    free(pat);
    free(esc);
    if (m) {
        char *g = pyre_m_named(m, "rhs");
        rhs = squash(g);
        free(g);
    }
    if (!m || strcmp(rhs, c->expr)) {
        src_patch_fail(err, "%s:%lld no longer reads `%s`; read the properties again", c->file, (long long)c->line,
                       c->expr);
        goto done_m;
    }
    if (!strcmp(c->kind, "frames")) {
        double f = num_float(value);
        if (value.is_float && !isfinite(f)) {
            int_error(f, err);
        } else if ((value.is_float && f != trunc(f)) || !(1 <= f && f <= 32767)) {
            char *s = num_str(value);
            src_patch_fail(err, "%s: %s is not 1..32767 frames", c->name, s);
            free(s);
        } else {
            char *repl = xprintf("%lld", (long long)(value.is_float ? (int64_t)f : value.i));
            ok = write_edit(path, text, (size_t)pyre_m_start(m, 1), (size_t)pyre_m_end(m, 1), repl, written, err);
            free(repl);
        }
        goto done_m;
    }
    mag = num_float(value);
    if (mag < 0) {
        src_patch_fail(err, "%s: give the size of the speed; its direction stays as it is", c->name);
        goto done_m;
    }
    {
        size_t rhs0 = (size_t)pyre_m_start(m, 1);
        char *grp = pyre_m_group(m, 1);
        PyReIter *it = pyre_finditer(pyre_cached(LIT, 0), grp, 0, PYRE_END);
        PyReMatch *lit;
        int dn = pyre_group_index(pyre_cached(LIT, 0), "dn"), fl = pyre_group_index(pyre_cached(LIT, 0), "fl");
        bool failed = false;
        while (!failed && (lit = pyre_iter_next(it))) {
            if (pyre_m_start(lit, dn) >= 0) {
                char *d = pyre_m_group(lit, dn), *repl = NULL;
                if (strchr(d, '.')) {
                    repl = pyfloat_repr(isfinite(mag) ? pyfloat_round(mag, 6) : mag);
                } else if (!isfinite(mag)) {
                    int_error(mag, err);
                    failed = true;
                } else {
                    repl = mag != trunc(mag) ? pyfloat_repr(pyfloat_round(mag, 6)) : pyfloat_percent(mag, "%.1f");
                }
                if (repl) src_patch_edit_push(&edits, rhs0 + (size_t)pyre_m_start(lit, dn),
                                              rhs0 + (size_t)pyre_m_end(lit, dn), repl);
                free(repl);
                free(d);
            } else {
                double raw = mag * (!strcmp(c->axis, "x") ? CHAR_PROPS_DOT_X : CHAR_PROPS_DOT_Y);
                char *repl = fmt_float(raw);
                src_patch_edit_push(&edits, rhs0 + (size_t)pyre_m_start(lit, fl), rhs0 + (size_t)pyre_m_end(lit, fl),
                                    repl);
                free(repl);
            }
            pyre_match_free(lit);
        }
        pyre_iter_free(it);
        free(grp);
        if (failed) goto done_m;
    }
    if (!edits.n) {
        src_patch_fail(err, "%s:%lld has no number to change", c->file, (long long)c->line);
        goto done_m;
    }
    {
        char *new_text = src_patch_apply(text, &edits);
        ok = src_patch_write(path, text, new_text, written, err);
        free(new_text);
    }
done_m:
    pyre_match_free(m);
done:
    src_patch_edits_free(&edits);
    free(rhs);
    free(path);
    return ok;
}

bool char_props_set_constant(const char *root, int64_t char_id, const char *const_id, CharPropsNum value,
                             StrList *written, SrcPatchErr *err)
{
    CharProps cp;
    CharConstant *c;
    bool ok;
    begin(written, err);
    if (!src_patch_check_char(char_id, err)) return false;
    if (!char_props_read_character(root, char_id, &cp, err)) return false;
    c = char_props_constant(&cp, const_id);
    if (!c) {
        char *r = code_timing_py_repr_str(const_id);
        ok = src_patch_fail(err, "character 0x%02llx has no constant %s", (long long)char_id, r);
        free(r);
    } else {
        ok = cp_set_constant(root, c, const_id, value, written, err);
    }
    char_props_free(&cp);
    return ok;
}

bool char_props_apply_change(const char *root, int64_t char_id, const char *ident, CharPropsNum value,
                             StrList *written, SrcPatchErr *err)
{
    if (strchr(ident, ':')) return char_props_set_constant(root, char_id, ident, value, written, err);
    return char_props_set_property(root, char_id, ident, value, written, err);
}

StrList char_props_files_for(int64_t char_id)
{
    StrList l = {0};
    char *own = char_id < 0 ? xprintf("src/s_pl-%llx.c", (long long)-char_id)
                            : xprintf("src/s_pl%02llx.c", (long long)char_id);
    for (int i = 0; i < 3; i++) strlist_push(&l, char_props_src_files[i]);
    for (int i = 0; i < 6; i++) strlist_push(&l, char_props_read_site_files[i]);
    strlist_push(&l, own);
    if (char_id == 0x30) strlist_push(&l, coil_drain_file);
    free(own);
    return l;
}
