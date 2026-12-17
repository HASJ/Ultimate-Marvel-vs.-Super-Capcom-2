/* hit_audit: see hit_audit.h. */
#include "hit_audit.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "c_data.h"
#include "csrc.h"
#include "input_log.h"
#include "src_regions.h"

/* The opponent's fields that decide how a hit's reaction goes. A write to one of them through a pointer that is not
 * the function's own work is a finding. */
static const char *const REACTION_FIELDS[] = {
    "ukemi_flag", "recover_ng_flag", "dm_no", "dm_dir", "dm_lv", "recover_timer",
    "dm_recover_time", "dm_down_time", "down_hit_flag", "down_lift_flag", "fly_screen_flag",
};
#define N_REACTION_FIELDS (sizeof REACTION_FIELDS / sizeof REACTION_FIELDS[0])

/* The tables the move editor edits: their rows are in its form already. */
static const char *const EDITED_TABLES[] = {"bounce_rules", "air_hit_rules", "ground_hit_rules", "pds_rules", "pds_move_opts"};

enum { HA_MAX_REACTIONS = 40, HA_DISPATCH = 12, HA_SHARED = 4, HA_UP = 3, HA_DOWN = 4, HA_ROWS = 128 };

typedef struct {
    int64_t char_id;
    HaItems items;
    bool pds_skip[HA_ROWS];
} HaCharCache;

typedef struct {
    char *path;
    long long size;
    unsigned long long time;
} HaTableFile;

/* The row files spliced into a file of src/ that holds rule tables (src_read_spliced), repo-relative */
typedef struct {
    char *file; /* "src/pl_bounce.c" */
    StrList rows;
} HaSpliced;

/* The effects of a character's table rows, by hit row (hit_audit_row_effects). */
typedef struct {
    int64_t char_id;
    unsigned bits[HA_ROWS];
} HaCharEffects;

struct HitAudit {
    char *root;
    HaItems found;                       /* HA_TABLE and HA_ENGINE of every character; `func` holds the unresolved row name */
    char *dm[4][HA_MAX_REACTIONS];       /* dm_tbl */
    size_t n_dm;
    VEC(HaCharCache *) chars;
    VEC(HaCharEffects *) effects;
    VEC(HaTableFile) table_files;        /* the files that hold a rule table, as they were when read, the row files spliced into them too */
    VEC(HaSpliced) spliced;              /* the row files of each file that holds a rule table */
};

/* ---- small helpers ---- */

static bool ident_char(int c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    return p;
}

/* s without the white space at its ends, runs of white space inside made one space. Malloc'ed. */
static char *squeeze(const char *s, size_t n)
{
    StrBuf sb;
    bool gap = false;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        if (isspace((unsigned char)s[i])) {
            gap = sb.len > 0;
            continue;
        }
        if (gap) sb_putc(&sb, ' ');
        gap = false;
        sb_putc(&sb, s[i]);
    }
    return sb_take(&sb);
}

static bool parse_int(const char *s, int64_t *out)
{
    char *end = NULL;
    if (!*s) return false;
    long long v = strtoll(s, &end, 0);
    if (end == s || *skip_ws(end)) return false;
    *out = v;
    return true;
}

static void item_free(HaItem *it)
{
    free(it->file);
    free(it->what);
    free(it->text);
    free(it->func);
    strlist_free(&it->family);
    VEC_FREE(&it->atcks);
}

static void items_free(HaItems *v)
{
    for (size_t i = 0; i < v->n; i++) item_free(&v->v[i]);
    VEC_FREE(v);
}

static HaItem item_copy(const HaItem *s)
{
    HaItem d = *s;
    d.file = util_xstrdup(s->file);
    d.what = util_xstrdup(s->what);
    d.text = util_xstrdup(s->text);
    d.func = util_xstrdup(s->func);
    memset(&d.family, 0, sizeof d.family);
    memset(&d.atcks, 0, sizeof d.atcks);
    for (size_t i = 0; i < s->family.n; i++) strlist_push(&d.family, s->family.v[i]);
    for (size_t i = 0; i < s->atcks.n; i++) VEC_PUSH(&d.atcks, s->atcks.v[i]);
    return d;
}

/* The 1-based line of offset pos in text. */
static int64_t line_of(const char *text, size_t pos)
{
    int64_t line = 1;
    for (size_t i = 0; i < pos && text[i]; i++)
        if (text[i] == '\n') line++;
    return line;
}

/* A file of a character's own: s_plXX.c, plsXX*.c, shlXX_*.c, plXX*.c. */
static bool own_file(const char *name, int64_t char_id)
{
    char p[4][16];
    snprintf(p[0], sizeof p[0], "s_pl%02x", (unsigned)char_id);
    snprintf(p[1], sizeof p[1], "pls%02x", (unsigned)char_id);
    snprintf(p[2], sizeof p[2], "shl%02x", (unsigned)char_id);
    snprintf(p[3], sizeof p[3], "pl%02x", (unsigned)char_id);
    for (int i = 0; i < 4; i++)
        if (!_strnicmp(name, p[i], strlen(p[i]))) return true;
    return false;
}

/* ---- the engine-wide pass: rule tables, hit row names, dm_tbl ---- */

typedef struct {
    size_t a, b;
} Span;
typedef VEC(Span) Spans;

/* The position after the brace that closes the one at open, 0 when it never closes. */
static size_t brace_end(const char *s, size_t open)
{
    int depth = 0;
    for (size_t i = open; s[i]; i++) {
        if (s[i] == '{') depth++;
        else if (s[i] == '}' && --depth == 0) return i + 1;
    }
    return 0;
}

/* The fields of a struct body ("Uint8 pl_type; Float spd[2];"): the name of each declaration. */
static StrList struct_fields(const char *s, size_t a, size_t b)
{
    StrList out = {0};
    size_t start = a;
    for (size_t i = a; i <= b; i++) {
        if (i < b && s[i] != ';') continue;
        size_t e = i;
        while (e > start && isspace((unsigned char)s[e - 1])) e--;
        if (e > start && s[e - 1] == ']') { /* an array: the name is before its brackets */
            while (e > start && s[e - 1] != '[') e--;
            if (e > start) e--;
            while (e > start && isspace((unsigned char)s[e - 1])) e--;
        }
        size_t n = e;
        while (n > start && ident_char(s[n - 1])) n--;
        if (e > n) strlist_push_n(&out, s + n, e - n);
        start = i + 1;
    }
    return out;
}

/* The values of one row body ("PL_KEN, ATCK_STAND_HK, 5.0f"), split at its top-level commas. */
static StrList row_values(const char *s, size_t a, size_t b)
{
    StrList out = {0};
    int depth = 0;
    size_t start = a;
    for (size_t i = a; i <= b; i++) {
        if (i < b) {
            if (s[i] == '(' || s[i] == '{') depth++;
            else if (s[i] == ')' || s[i] == '}') depth--;
            if (s[i] != ',' || depth) continue;
        }
        char *v = squeeze(s + start, i - start);
        if (*v) strlist_push(&out, v);
        free(v);
        start = i + 1;
    }
    return out;
}

/* The comment that follows a row on its line, from the text with its comments. Malloc'ed, "" when none. */
static char *row_comment(const char *raw, size_t after)
{
    const char *eol = strchr(raw + after, '\n');
    const char *open = strstr(raw + after, "/*");
    if (!open || (eol && open > eol)) return util_xstrdup("");
    const char *close = strstr(open + 2, "*/");
    if (!close) return util_xstrdup("");
    return squeeze(open + 2, (size_t)(close - open - 2));
}

/* Every table of the file whose row type starts with pl_type and atck_no: one HA_TABLE item a row. */
static void scan_tables(HitAudit *a, const char *rel, const char *s, const char *raw, Spans *spans)
{
    const char *p = s;
    while ((p = strstr(p, "typedef struct")) != NULL) {
        const char *open = strchr(p, '{');
        const char *semi = strchr(p, ';');
        p += 14;
        if (!open || (semi && semi < open)) continue;
        size_t o = (size_t)(open - s), e = brace_end(s, o);
        if (!e) continue;
        const char *name = skip_ws(s + e);
        size_t nlen = 0;
        while (ident_char(name[nlen])) nlen++;
        if (!nlen) continue;
        StrList fields = struct_fields(s, o + 1, e - 1);
        bool keyed = fields.n >= 2 && !strcmp(fields.v[0], "pl_type") && !strcmp(fields.v[1], "atck_no");
        if (keyed) {
            char *type = util_xstrndup(name, nlen);
            const char *q = s + e;
            while ((q = strstr(q, type)) != NULL) {
                const char *t = q + nlen;
                bool word = (q == s || !ident_char(q[-1])) && !ident_char(*t);
                q = t;
                if (!word) continue;
                t = skip_ws(t);
                size_t tl = 0;
                while (ident_char(t[tl])) tl++;
                const char *u = skip_ws(t + tl);
                if (!tl || *u != '[') continue;
                u = strchr(u, ']');
                if (!u) continue;
                u = skip_ws(u + 1);
                if (*u != '=') continue;
                u = skip_ws(u + 1);
                if (*u != '{') continue;
                size_t bo = (size_t)(u - s), be = brace_end(s, bo);
                if (!be) continue;
                char *table = util_xstrndup(t, tl);
                Span sp = {bo, be};
                VEC_PUSH(spans, sp);
                for (size_t i = bo + 1; i < be - 1; i++) {
                    if (s[i] != '{') continue;
                    size_t re = brace_end(s, i);
                    if (!re || re > be) break;
                    StrList vals = row_values(s, i + 1, re - 1);
                    int id = 0;
                    int64_t pl = -1, at = -1;
                    if (vals.n >= 2) {
                        if (constants_char_sym_to_id(vals.v[0], &id)) pl = id;
                        else if (!parse_int(vals.v[0], &pl)) pl = -1;
                    }
                    if (pl >= 0 && pl != 0xff) {
                        HaItem it;
                        StrBuf text;
                        memset(&it, 0, sizeof it);
                        if (constants_atck_name_to_id(vals.v[1], &id)) at = id;
                        else if (!parse_int(vals.v[1], &at)) at = -1;
                        sb_init(&text);
                        for (size_t k = 2; k < vals.n; k++)
                            sb_printf(&text, "%s%s %s", k > 2 ? ", " : "", k < fields.n ? fields.v[k] : "?", vals.v[k]);
                        char *cmt = row_comment(raw, re);
                        if (*cmt) sb_printf(&text, "%s(%s)", text.len ? " " : "", cmt);
                        free(cmt);
                        it.kind = HA_TABLE;
                        it.char_id = pl;
                        it.atck_no = at < 0 ? -1 : (at & 0x7f);
                        it.file = util_xstrdup(rel);
                        it.line = line_of(s, i);
                        it.what = util_xstrdup(table);
                        it.text = sb_take(&text);
                        it.func = util_xstrdup(at < 0 ? vals.v[1] : ""); /* a row name the character's header gives */
                        VEC_PUSH(&a->found, it);
                    }
                    strlist_free(&vals);
                    i = re - 1;
                }
                free(table);
                q = s + be;
            }
            free(type);
        }
        strlist_free(&fields);
    }
}

/* Every hit row name of a character (plXX_at_name) in a file that is not that character's own, outside the rule
 * tables: one HA_ENGINE item a line and name. */
static void scan_row_names(HitAudit *a, const char *name, const char *rel, const char *s, const Spans *spans)
{
    static const char hex[] = "0123456789abcdef";
    const char *p = s;
    size_t last_pos = 0;
    int64_t last_line = 1, seen_line = -1;
    char seen[96] = "";
    while ((p = strstr(p, "_at_")) != NULL) {
        const char *b = p - 4;
        p += 4;
        if (b < s || b[0] != 'p' || b[1] != 'l' || !strchr(hex, b[2]) || !strchr(hex, b[3]) || !b[2] || !b[3]) continue;
        if (b > s && ident_char(b[-1])) continue;
        size_t len = 0;
        while (ident_char(b[len])) len++;
        if (len >= sizeof seen) continue;
        size_t pos = (size_t)(b - s);
        bool in_table = false;
        for (size_t i = 0; i < spans->n && !in_table; i++) in_table = pos >= spans->v[i].a && pos < spans->v[i].b;
        if (in_table) continue;
        int64_t char_id = (int64_t)((strchr(hex, b[2]) - hex) * 16 + (strchr(hex, b[3]) - hex));
        if (own_file(name, char_id)) continue;
        for (; last_pos < pos; last_pos++)
            if (s[last_pos] == '\n') last_line++;
        if (seen_line == last_line && !strncmp(seen, b, len) && !seen[len]) continue; /* twice on one line */
        seen_line = last_line;
        memcpy(seen, b, len);
        seen[len] = '\0';
        const char *ls = b, *le = b;
        while (ls > s && ls[-1] != '\n') ls--;
        while (*le && *le != '\n') le++;
        HaItem it;
        memset(&it, 0, sizeof it);
        it.kind = HA_ENGINE;
        it.char_id = char_id;
        it.atck_no = -1;
        it.file = util_xstrdup(rel);
        it.line = last_line;
        it.what = util_xstrndup(b, len);
        it.text = squeeze(ls, (size_t)(le - ls));
        it.func = util_xstrndup(b, len);
        VEC_PUSH(&a->found, it);
    }
}

/* dm_tbl[4][N] of src/pl_dmg.c: the handler of each reaction by the opponent's stance. */
static void scan_dm_tbl(HitAudit *a, const char *s)
{
    const char *p = strstr(s, "dm_tbl[");
    if (!p) return;
    p = strchr(p, '=');
    if (!p) return;
    p = strchr(p, '{');
    if (!p) return;
    size_t o = (size_t)(p - s), e = brace_end(s, o);
    int row = 0;
    if (!e) return;
    for (size_t i = o + 1; i < e - 1 && row < 4; i++) {
        if (s[i] != '{') continue;
        size_t re = brace_end(s, i);
        if (!re) break;
        StrList vals = row_values(s, i + 1, re - 1);
        for (size_t k = 0; k < vals.n && k < HA_MAX_REACTIONS; k++) a->dm[row][k] = util_xstrdup(vals.v[k]);
        if (vals.n > a->n_dm) a->n_dm = vals.n < HA_MAX_REACTIONS ? vals.n : HA_MAX_REACTIONS;
        strlist_free(&vals);
        row++;
        i = re - 1;
    }
}

HitAudit *hit_audit_new(const char *root)
{
    HitAudit *a = util_xcalloc(1, sizeof *a);
    char *src = util_path_join(root, "src");
    /* a mass read of which a caller uses a little: not noted file by file (hit_audit_note_inputs notes what counts) */
    bool noting = input_log_suspend(true);
    StrList files = util_list_dir(src, "*.c");
    a->root = util_xstrdup(root);
    for (size_t i = 0; i < files.n; i++) {
        /* the file as the compiler sees it: a table whose rows are in a file of their own (src/rules/NAME.h) is read with them */
        char rel[300];
        StrList rows = {0};
        SrcLineMap lines = {0};
        snprintf(rel, sizeof rel, "src/%s", files.v[i]);
        char *raw = src_read_spliced(root, rel, &rows, &lines);
        if (!raw) {
            strlist_free(&rows);
            VEC_FREE(&lines);
            continue;
        }
        size_t first_item = a->found.n;
        bool tables = strstr(raw, "pl_type") && strstr(raw, "atck_no") && strstr(raw, "typedef struct");
        bool names = strstr(raw, "_at_") != NULL;
        bool dm = !_stricmp(files.v[i], "pl_dmg.c");
        if (tables || names || dm) {
            char *s = csrc_strip_comments(raw);
            Spans spans = {0};
            if (tables) scan_tables(a, rel, s, raw, &spans);
            if (spans.n) {
                HaTableFile tf = {util_path_join(src, files.v[i]), 0, 0};
                input_log_file_state(tf.path, &tf.size, &tf.time);
                VEC_PUSH(&a->table_files, tf);
                for (size_t k = 0; k < rows.n; k++) { /* a row file changed is a table changed */
                    HaTableFile rf = {util_path_join(root, rows.v[k]), 0, 0};
                    input_log_file_state(rf.path, &rf.size, &rf.time);
                    VEC_PUSH(&a->table_files, rf);
                }
                if (rows.n) {
                    HaSpliced sp = {util_xstrdup(rel), {0}};
                    for (size_t k = 0; k < rows.n; k++) strlist_push(&sp.rows, rows.v[k]);
                    VEC_PUSH(&a->spliced, sp);
                }
            }
            if (names) scan_row_names(a, files.v[i], rel, s, &spans);
            if (dm) scan_dm_tbl(a, s);
            VEC_FREE(&spans);
            free(s);
        }
        /* an item found in a spliced line is in the row file: its file and line are the row file's */
        for (size_t k = first_item; k < a->found.n; k++) {
            HaItem *it = &a->found.v[k];
            if (strcmp(it->file, rel) || it->line < 1 || (size_t)it->line > lines.n) continue;
            SrcLineOrigin o = lines.v[it->line - 1];
            if (o.file < 1 || (size_t)o.file > rows.n) continue;
            free(it->file);
            it->file = util_xstrdup(rows.v[o.file - 1]);
            it->line = o.line;
        }
        strlist_free(&rows);
        VEC_FREE(&lines);
        free(raw);
    }
    strlist_free(&files);
    free(src);
    input_log_suspend(noting);
    return a;
}

void hit_audit_free(HitAudit *a)
{
    if (!a) return;
    items_free(&a->found);
    for (size_t i = 0; i < a->chars.n; i++) {
        items_free(&a->chars.v[i]->items);
        free(a->chars.v[i]);
    }
    VEC_FREE(&a->chars);
    for (size_t i = 0; i < a->effects.n; i++) free(a->effects.v[i]);
    VEC_FREE(&a->effects);
    for (size_t i = 0; i < a->table_files.n; i++) free(a->table_files.v[i].path);
    VEC_FREE(&a->table_files);
    for (size_t i = 0; i < a->spliced.n; i++) {
        free(a->spliced.v[i].file);
        strlist_free(&a->spliced.v[i].rows);
    }
    VEC_FREE(&a->spliced);
    for (int r = 0; r < 4; r++)
        for (size_t k = 0; k < HA_MAX_REACTIONS; k++) free(a->dm[r][k]);
    free(a->root);
    free(a);
}

/* ---- one character: its own code ---- */

/* The hit row names of include/plXX_def.h: "#define plXX_at_name value". */
static StrMap load_defs(const char *root, int64_t char_id)
{
    StrMap defs;
    char rel[64];
    smap_init(&defs);
    snprintf(rel, sizeof rel, "include/pl%02x_def.h", (unsigned)char_id);
    char *path = util_path_join(root, rel);
    char *text = util_read_text(path);
    free(path);
    if (!text) return defs;
    for (const char *p = text; (p = strstr(p, "#define")) != NULL;) {
        p = skip_ws(p + 7);
        size_t n = 0;
        while (ident_char(p[n])) n++;
        const char *v = p + n;
        while (*v == ' ' || *v == '\t') v++;
        size_t vn = 0;
        while (ident_char(v[vn])) vn++;
        if (n && vn) {
            char *name = util_xstrndup(p, n), *val = util_xstrndup(v, vn);
            int64_t num;
            if (parse_int(val, &num)) smap_set(&defs, name, smap_val_i(num));
            free(name);
            free(val);
        }
        p = v;
    }
    free(text);
    return defs;
}

typedef struct {
    const CFunc *fn;
    char *file;  /* "src/s_pl12.c" */
    char *stem;  /* the file's name without ".c" for a shot's file, else "" */
    char *param; /* the name of the first parameter */
    HaInts refs; /* the character's functions its body names */
    size_t n_referrers;
} FnInfo;
typedef VEC(FnInfo) FnVec;

/* The name of a function's first parameter, from its head line. Malloc'ed, "" when it has none. */
static char *first_param(const char *head)
{
    const char *o = head ? strchr(head, '(') : NULL;
    if (!o) return util_xstrdup("");
    const char *e = o + 1;
    while (*e && *e != ',' && *e != ')') e++;
    const char *b = e;
    while (b > o + 1 && !ident_char(b[-1])) b--;
    e = b;
    while (b > o + 1 && ident_char(b[-1])) b--;
    return util_xstrndup(b, (size_t)(e - b));
}

static void ints_add(HaInts *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return;
    VEC_PUSH(v, x);
}

/* Whether what follows a field is a write to it: =, an operator with =, ++ or --. */
static bool is_write(const char *p)
{
    p = skip_ws(p);
    if (p[0] == '=' && p[1] != '=') return true;
    if (strchr("|&+-^*/", p[0]) && p[0] && p[1] == '=') return true;
    return (p[0] == '+' && p[1] == '+') || (p[0] == '-' && p[1] == '-');
}

/* The function, the ones that dispatch to it (three levels up, a dispatcher of more than HA_DISPATCH functions
 * left out) and what those reach (a function shared by more than HA_SHARED others left out). */
static void family_of(const FnVec *fns, size_t start, HaInts *out)
{
    HaInts level = {0};
    ints_add(out, (int64_t)start);
    VEC_PUSH(&level, (int64_t)start);
    for (int up = 0; up < HA_UP && level.n; up++) {
        HaInts next = {0};
        for (size_t g = 0; g < fns->n; g++) {
            const FnInfo *gf = &fns->v[g];
            bool has = false, in = false;
            if (gf->refs.n > HA_DISPATCH) continue;
            for (size_t i = 0; i < out->n && !in; i++) in = out->v[i] == (int64_t)g;
            if (in) continue;
            for (size_t r = 0; r < gf->refs.n && !has; r++)
                for (size_t l = 0; l < level.n && !has; l++) has = gf->refs.v[r] == level.v[l];
            if (has) VEC_PUSH(&next, (int64_t)g);
        }
        for (size_t i = 0; i < next.n; i++) ints_add(out, next.v[i]);
        VEC_FREE(&level);
        level = next;
    }
    VEC_FREE(&level);
    size_t done = 0;
    for (int down = 0; down < HA_DOWN && done < out->n; down++) {
        size_t end = out->n;
        for (; done < end; done++) {
            const FnInfo *f = &fns->v[out->v[done]];
            for (size_t r = 0; r < f->refs.n; r++)
                if (fns->v[f->refs.v[r]].n_referrers <= HA_SHARED) ints_add(out, f->refs.v[r]);
        }
    }
}

/* The hit rows a function's code sets: "atck_no = name | number". */
static void func_atcks(const FnInfo *f, const StrMap *defs, HaInts *out)
{
    for (size_t li = 0; li < f->fn->lines.n; li++) {
        const char *t = f->fn->lines.v[li].text;
        for (const char *p = t; (p = strstr(p, "atck_no")) != NULL;) {
            const char *q = skip_ws(p + 7);
            p += 7;
            if (q[0] != '=' || q[1] == '=') continue;
            q = skip_ws(q + 1);
            size_t n = 0;
            while (ident_char(q[n])) n++;
            if (!n) continue;
            char *tok = util_xstrndup(q, n);
            SmapVal v;
            int64_t num;
            int id;
            if (smap_get(defs, tok, &v)) ints_add(out, v.i & 0x7f);
            else if (constants_atck_name_to_id(tok, &id)) ints_add(out, id);
            else if (parse_int(tok, &num)) ints_add(out, num & 0x7f);
            free(tok);
        }
    }
}

static void push_code_item(HaItems *out, HaKind kind, int64_t char_id, const FnVec *fns, size_t fi, int64_t line,
                           const char *what, const char *text, const StrMap *defs)
{
    const FnInfo *f = &fns->v[fi];
    HaItem it;
    HaInts fam = {0};
    memset(&it, 0, sizeof it);
    it.kind = kind;
    it.char_id = char_id;
    it.atck_no = -1;
    it.file = util_xstrdup(f->file);
    it.line = line;
    it.what = util_xstrdup(what);
    it.text = squeeze(text, strlen(text));
    it.func = util_xstrdup(f->fn->name);
    family_of(fns, fi, &fam);
    for (size_t i = 0; i < fam.n; i++) {
        const FnInfo *m = &fns->v[fam.v[i]];
        strlist_push(&it.family, m->fn->name);
        func_atcks(m, defs, &it.atcks);
    }
    if (*f->stem) strlist_push(&it.family, f->stem);
    VEC_FREE(&fam);
    VEC_PUSH(out, it);
}

/* The findings in one function's lines. */
static void scan_func(HaItems *out, int64_t char_id, const FnVec *fns, size_t fi, const StrMap *defs)
{
    const FnInfo *f = &fns->v[fi];
    for (size_t li = 0; li < f->fn->lines.n; li++) {
        const char *t = f->fn->lines.v[li].text;
        int64_t line = f->fn->lines.v[li].line;
        if (!strstr(t, "->") && !strstr(t, "atck_attr") && !strstr(t, "ATCK_DIR")) continue;
        /* a write to one of the opponent's reaction fields */
        for (size_t k = 0; k < N_REACTION_FIELDS; k++) {
            size_t fl = strlen(REACTION_FIELDS[k]);
            bool found = false;
            for (const char *p = t; !found && (p = strstr(p, REACTION_FIELDS[k])) != NULL; p += fl) {
                if (p < t + 3 || p[-1] != '>' || p[-2] != '-' || ident_char(p[fl]) || !is_write(p + fl)) continue;
                const char *e = p - 2, *b = e;
                while (b > t && ident_char(b[-1])) b--;
                size_t n = (size_t)(e - b);
                bool chained = b > t && (b[-1] == '>' || b[-1] == '.');
                if (n && !chained && strlen(f->param) == n && !strncmp(b, f->param, n)) continue; /* its own work */
                found = true;
            }
            if (found) push_code_item(out, HA_CODE, char_id, fns, fi, line, REACTION_FIELDS[k], t, defs);
        }
        /* an attribute given to the attack */
        const char *at = strstr(t, "atck_attr");
        if (at && is_write(at + 9) && strstr(at, "ATR_")) {
            StrBuf names;
            sb_init(&names);
            for (const char *p = at; (p = strstr(p, "ATR_")) != NULL;) {
                size_t n = 0;
                while (ident_char(p[n])) n++;
                if (p == t || !ident_char(p[-1])) {
                    if (names.len) sb_puts(&names, " | ");
                    sb_putn(&names, p, n);
                }
                p += n;
            }
            if (names.len) push_code_item(out, HA_ATTR, char_id, fns, fi, line, names.s, t, defs);
            sb_free(&names);
        }
        if (strstr(t, "ATCK_DIR") && strstr(t, "atck_no")) push_code_item(out, HA_ATTR, char_id, fns, fi, line, "ATCK_DIR", t, defs);
    }
}

static void scan_char_code(HitAudit *a, int64_t char_id, const StrMap *defs, HaItems *out)
{
    char *src = util_path_join(a->root, "src");
    char pats[3][24];
    VEC(StrMap) maps = {0};
    FnVec fns = {0};
    StrMap index;
    smap_init(&index);
    snprintf(pats[0], sizeof pats[0], "s_pl%02x.c", (unsigned)char_id);
    snprintf(pats[1], sizeof pats[1], "pls%02x*.c", (unsigned)char_id);
    snprintf(pats[2], sizeof pats[2], "shl%02x_*.c", (unsigned)char_id);
    for (int w = 0; w < 3; w++) {
        StrList files = util_list_dir(src, pats[w]);
        for (size_t i = 0; i < files.n; i++) {
            char *path = util_path_join(src, files.v[i]);
            char *raw = util_read_text(path);
            free(path);
            if (!raw) continue;
            char *s = csrc_strip_comments(raw);
            StrMap funcs = csrc_parse_functions(s);
            size_t it = 0;
            const char *key;
            SmapVal val;
            char rel[300];
            snprintf(rel, sizeof rel, "src/%s", files.v[i]);
            while (smap_next(&funcs, &it, &key, &val)) {
                FnInfo f;
                memset(&f, 0, sizeof f);
                f.fn = val.p;
                f.file = util_xstrdup(rel);
                f.stem = w ? util_xstrndup(files.v[i], strlen(files.v[i]) - 2) : util_xstrdup("");
                f.param = first_param(f.fn->head);
                if (!smap_get(&index, key, NULL)) smap_set(&index, key, smap_val_i((int64_t)fns.n));
                VEC_PUSH(&fns, f);
            }
            VEC_PUSH(&maps, funcs);
            free(s);
            free(raw);
        }
        strlist_free(&files);
    }
    /* which of the character's functions each one names */
    for (size_t i = 0; i < fns.n; i++) {
        FnInfo *f = &fns.v[i];
        for (size_t li = 0; li < f->fn->lines.n; li++) {
            const char *t = f->fn->lines.v[li].text;
            for (const char *p = t; *p;) {
                if (!ident_char(*p) || isdigit((unsigned char)*p)) {
                    p++;
                    continue;
                }
                size_t n = 0;
                char name[128];
                SmapVal v;
                while (ident_char(p[n])) n++;
                if (n < sizeof name) {
                    memcpy(name, p, n);
                    name[n] = '\0';
                    if (smap_get(&index, name, &v) && (size_t)v.i != i) ints_add(&f->refs, v.i);
                }
                p += n;
            }
        }
    }
    for (size_t i = 0; i < fns.n; i++)
        for (size_t r = 0; r < fns.v[i].refs.n; r++) fns.v[fns.v[i].refs.v[r]].n_referrers++;
    for (size_t i = 0; i < fns.n; i++) scan_func(out, char_id, &fns, i, defs);

    for (size_t i = 0; i < fns.n; i++) {
        free(fns.v[i].file);
        free(fns.v[i].stem);
        free(fns.v[i].param);
        VEC_FREE(&fns.v[i].refs);
    }
    VEC_FREE(&fns);
    for (size_t i = 0; i < maps.n; i++) csrc_funcs_free(&maps.v[i]);
    VEC_FREE(&maps);
    smap_free(&index);
    free(src);
}

const HaItems *hit_audit_char(HitAudit *a, int64_t char_id)
{
    for (size_t i = 0; i < a->chars.n; i++)
        if (a->chars.v[i]->char_id == char_id) return &a->chars.v[i]->items;
    HaCharCache *c = util_xcalloc(1, sizeof *c);
    c->char_id = char_id;
    HaItems code = {0};
    StrMap defs = load_defs(a->root, char_id);
    scan_char_code(a, char_id, &defs, &code);
    for (int kind = HA_CODE; kind <= HA_ATTR; kind++)
        for (size_t i = 0; i < code.n; i++)
            if ((int)code.v[i].kind == kind) VEC_PUSH(&c->items, item_copy(&code.v[i]));
    items_free(&code);
    for (int kind = HA_TABLE; kind <= HA_ENGINE; kind++)
        for (size_t i = 0; i < a->found.n; i++) {
            const HaItem *s = &a->found.v[i];
            if ((int)s->kind != kind || s->char_id != char_id) continue;
            HaItem it = item_copy(s);
            SmapVal v;
            if (it.atck_no < 0 && smap_get(&defs, s->func, &v)) it.atck_no = v.i & 0x7f;
            free(it.func);
            it.func = util_xstrdup("");
            VEC_PUSH(&c->items, it);
        }
    smap_free(&defs);
    /* Only the whitelist and hyper flag exclude a row. Group overrides never do. */
    char rel[48];
    snprintf(rel, sizeof rel, "data/hit_dt%02llx.c", (long long)char_id);
    char *path = util_path_join(a->root, rel), *err = NULL;
    HitDataVec hits = {0};
    if (util_file_exists(path) && c_data_parse_hit_dt_c(path, &hits, &err)) {
        for (size_t i = 0; i < hits.n && i < HA_ROWS; i++)
            c->pds_skip[i] = (hits.v[i].atck_kind & CONST_A_HYPER) != 0;
        c_data_hit_data_free(&hits);
    }
    free(err);
    free(path);
    for (size_t i = 0; i < c->items.n; i++) {
        const HaItem *it = &c->items.v[i];
        if (it->kind == HA_TABLE && !strcmp(it->what, "pds_rules") && it->atck_no >= 0 && it->atck_no < HA_ROWS)
            c->pds_skip[it->atck_no] = true;
    }
    VEC_PUSH(&a->chars, c);
    return &c->items;
}

/* ---- reading the findings ---- */

bool hit_audit_table_edited(const char *table)
{
    for (size_t i = 0; i < sizeof EDITED_TABLES / sizeof EDITED_TABLES[0]; i++)
        if (!strcmp(table, EDITED_TABLES[i])) return true;
    return false;
}

/* What each rule table does to its hit, for the move list. A new table of the source belongs here. */
static const struct {
    const char *table;
    HaEffect effect;
} TABLE_EFFECTS[] = {
    {"bounce_rules", HA_EFFECT_NONE},       /* the move list's builder reads it itself (c_data_parse_bounce_rules) */
    {"air_hit_rules", HA_EFFECT_NONE},      /* the same */
    {"ground_hit_rules", HA_EFFECT_NONE},   /* the same (c_data_ground_down) */
    {"launch_rules", HA_EFFECT_NONE},       /* the speed of a launch */
    {"catch_bounce_rules", HA_EFFECT_NONE}, /* a throw's release: a plain throw has no hit row in the move list */
    {"pds_rules", HA_EFFECT_NONE},          /* PDS whitelist of exempt moves */
    {"pds_move_opts", HA_EFFECT_NONE},      /* PDS group & free-use overrides */
    {"pds_test_opts", HA_EFFECT_NONE},
    {"soft_down_rules", HA_EFFECT_SOFT_DOWN},
    {"hard_down_rules", HA_EFFECT_HARD_DOWN},
};

HaEffect hit_audit_table_effect(const char *table)
{
    for (size_t i = 0; i < sizeof TABLE_EFFECTS / sizeof TABLE_EFFECTS[0]; i++)
        if (!strcmp(table, TABLE_EFFECTS[i].table)) return TABLE_EFFECTS[i].effect;
    return HA_EFFECT_UNKNOWN;
}

/* The effects of a character's table rows, from the table rows alone (the character's code is not read):
 * hit_audit_note_inputs names what this reads. */
static const HaCharEffects *char_effects(HitAudit *a, int64_t char_id)
{
    for (size_t i = 0; i < a->effects.n; i++)
        if (a->effects.v[i]->char_id == char_id) return a->effects.v[i];
    bool noting = input_log_suspend(true);
    StrMap defs = load_defs(a->root, char_id);
    input_log_suspend(noting);
    HaCharEffects *e = util_xcalloc(1, sizeof *e);
    e->char_id = char_id;
    for (size_t i = 0; i < a->found.n; i++) {
        const HaItem *it = &a->found.v[i];
        int64_t row = it->atck_no;
        SmapVal v;
        if (it->kind != HA_TABLE || it->char_id != char_id) continue;
        if (row < 0 && smap_get(&defs, it->func, &v)) row = v.i & 0x7f;
        if (row < 0 || row >= HA_ROWS) continue;
        e->bits[row] |= 1u << hit_audit_table_effect(it->what);
    }
    smap_free(&defs);
    VEC_PUSH(&a->effects, e);
    return e;
}

unsigned hit_audit_row_effects(HitAudit *a, int64_t char_id, int64_t atck_no)
{
    if (atck_no < 0 || atck_no >= HA_ROWS) return 0;
    return char_effects(a, char_id)->bits[atck_no];
}


void hit_audit_note_inputs(const HitAudit *a, int64_t char_id)
{
    StrList noted = {0};
    char rel[64];
    for (size_t i = 0; i < a->found.n; i++) {
        const HaItem *it = &a->found.v[i];
        bool skip = it->kind != HA_TABLE || hit_audit_table_effect(it->what) == HA_EFFECT_NONE;
        for (size_t k = 0; k < noted.n && !skip; k++) skip = !strcmp(noted.v[k], it->file);
        if (skip) continue;
        strlist_push(&noted, it->file);
        input_log_note_join(a->root, it->file);
        /* a row in a file of its own: the table's declaration, in the file that includes it, decides what it is */
        for (size_t k = 0; k < a->spliced.n; k++)
            for (size_t j = 0; j < a->spliced.v[k].rows.n; j++)
                if (!strcmp(a->spliced.v[k].rows.v[j], it->file)) input_log_note_join(a->root, a->spliced.v[k].file);
    }
    strlist_free(&noted);
    snprintf(rel, sizeof rel, "include/pl%02x_def.h", (unsigned)char_id);
    input_log_note_join(a->root, rel);
}

void hit_audit_tables(const HitAudit *a, StrList *out)
{
    for (size_t i = 0; i < a->found.n; i++) {
        const HaItem *it = &a->found.v[i];
        bool listed = it->kind != HA_TABLE;
        for (size_t k = 0; k < out->n && !listed; k++) listed = !strcmp(out->v[k], it->what);
        if (!listed) strlist_push(out, it->what);
    }
}

HitAudit *hit_audit_shared(const char *root)
{
    static VEC(HitAudit *) kept;
    for (size_t i = 0; i < kept.n; i++) {
        HitAudit *a = kept.v[i];
        bool same = true;
        if (strcmp(a->root, root)) continue;
        for (size_t k = 0; k < a->table_files.n && same; k++) {
            long long size;
            unsigned long long time;
            input_log_file_state(a->table_files.v[k].path, &size, &time);
            same = size == a->table_files.v[k].size && time == a->table_files.v[k].time;
        }
        if (same) return a;
        hit_audit_free(a); /* a file of rule tables was written since: read again */
        kept.v[i] = hit_audit_new(root);
        return kept.v[i];
    }
    HitAudit *a = hit_audit_new(root);
    VEC_PUSH(&kept, a);
    return a;
}

/* What PDS takes from a hit, step by step (pds_strip_set, src/pl_bounce.c): the fields that hold it. */
static const char *const PDS_FIELDS[] = {"ukemi_flag", "recover_ng_flag", "recover_timer", "dm_recover_time", "dm_no"};

/* The family scan also associates ordinary hit rows with a move's scripted
 * catches. These writes belong to the catch or hold, outside pds_strip_set.
 * Keep them visible in the general audit. */
static bool pds_scripted_write(const HaItem *code)
{
    static const struct { const char *file, *func, *field; } reviewed[] = {
        {"src/s_pl07.c", "weapon_x_float_init", "ukemi_flag"},
        {"src/s_pl0b.c", "justice_hit_wait", "ukemi_flag"},
        {"src/s_pl0b.c", "justice_land_ck", "ukemi_flag"},
        {"src/s_pl0b.c", "justice_throw_init", "ukemi_flag"},
        {"src/s_pl2d.c", "chaos_catch_drop", "ukemi_flag"},
        {"src/s_pl2d.c", "devital_catch", "ukemi_flag"},
        {"src/s_pl2d.c", "devital_throw", "ukemi_flag"},
        {"src/s_pl2d.c", "power_catch", "ukemi_flag"},
        /* Only dm_no 9 and 23, while keeping or releasing the hold. */
        {"src/shl35_04.c", "shl35_04_chk_hold", "recover_timer"},
        {"src/shl35_04.c", "shl35_04_hit_ck", "recover_timer"},
        {"src/shl35_04.c", "shl35_04_hk_hold", "recover_timer"},
    };
    for (size_t i = 0; i < sizeof reviewed / sizeof reviewed[0]; i++)
        if (!strcmp(code->file, reviewed[i].file) && !strcmp(code->func, reviewed[i].func) &&
            !strcmp(code->what, reviewed[i].field)) return true;
    return false;
}

char *hit_audit_pds_conflicts(HitAudit *a, int64_t char_id, int64_t atck_no)
{
    const HaItems *items = hit_audit_char(a, char_id);
    StrBuf sb;
    sb_init(&sb);
    const HaCharCache *ch = NULL;
    for (size_t i = 0; i < a->chars.n; i++)
        if (&a->chars.v[i]->items == items) ch = a->chars.v[i];
    for (size_t c = 0; ch && c < items->n; c++) {
        const HaItem *code = &items->v[c];
        if (code->kind != HA_CODE) continue;
        bool taken = false;
        for (size_t k = 0; k < sizeof PDS_FIELDS / sizeof PDS_FIELDS[0]; k++)
            if (!strcmp(code->what, PDS_FIELDS[k])) taken = true;
        if (!taken || pds_scripted_write(code)) continue;
        for (size_t k = 0; k < code->atcks.n; k++) {
            int64_t row = code->atcks.v[k];
            if (row < 0 || row >= HA_ROWS || ch->pds_skip[row] || (atck_no >= 0 && row != atck_no)) continue;
            if (sb.len) sb_putc(&sb, '\n');
            sb_printf(&sb, "PDS counts hit row 0x%02llx, and the move's code writes the opponent's %s "
                           "(%s, %s:%lld). Check whether this overrides PDS.",
                      (long long)row, code->what, code->func, code->file, (long long)code->line);
        }
    }
    return sb_take(&sb);
}

bool hit_audit_item_applies(const HaItem *it, int64_t atck_no, const StrList *hints)
{
    if (it->kind == HA_TABLE || it->kind == HA_ENGINE) return atck_no >= 0 && it->atck_no == atck_no;
    for (size_t i = 0; atck_no >= 0 && i < it->atcks.n; i++)
        if (it->atcks.v[i] == atck_no) return true;
    for (size_t h = 0; hints && h < hints->n; h++)
        for (size_t f = 0; f < it->family.n; f++)
            if (!strcmp(hints->v[h], it->family.v[f])) return true;
    return false;
}

const char *hit_audit_handler(const HitAudit *a, int stance, int64_t dm_no)
{
    if (stance < 0 || stance > 3 || dm_no < 0 || (size_t)dm_no >= a->n_dm) return NULL;
    return a->dm[stance][dm_no];
}

int64_t hit_audit_reaction_of(const HitAudit *a, const char *handler)
{
    for (size_t k = 0; handler && k < a->n_dm; k++)
        if (a->dm[0][k] && !strcmp(a->dm[0][k], handler)) return (int64_t)k;
    return -1;
}

char *hit_audit_row_text(HitAudit *a, int64_t char_id, int64_t atck_no, int64_t dm_no, const StrList *hints)
{
    static const char *const stance_names[4] = {"standing", "crouching", "in the air", "lying down"};
    const HaItems *items = hit_audit_char(a, char_id);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < items->n; i++) {
        const HaItem *it = &items->v[i];
        if (!hit_audit_item_applies(it, atck_no, hints)) continue;
        if (it->kind == HA_TABLE && (hit_audit_table_edited(it->what) || strstr(it->what, "test"))) continue;
        if (sb.len) sb_putc(&sb, '\n');
        switch (it->kind) {
        case HA_CODE:
            sb_printf(&sb, "Move code changes the opponent's %s, %s:%lld (%s): %s", it->what, it->file, (long long)it->line,
                      it->func, it->text);
            break;
        case HA_ATTR:
            sb_printf(&sb, "Move code gives the attack %s, %s:%lld (%s)", it->what, it->file, (long long)it->line, it->func);
            break;
        case HA_TABLE:
            sb_printf(&sb, "Rule table %s, %s:%lld: %.200s%s", it->what, it->file, (long long)it->line, it->text,
                      strlen(it->text) > 200 ? "..." : "");
            break;
        default:
            sb_printf(&sb, "Engine code names this hit row, %s:%lld: %s", it->file, (long long)it->line, it->text);
            break;
        }
    }
    char *conflicts = hit_audit_pds_conflicts(a, char_id, atck_no);
    if (*conflicts) sb_printf(&sb, "%s%s", sb.len ? "\n" : "", conflicts);
    free(conflicts);
    const char *stand = hit_audit_handler(a, 0, dm_no);
    for (int st = 1; stand && st < 4; st++) {
        const char *h = hit_audit_handler(a, st, dm_no);
        if (!h || !strcmp(h, stand)) continue;
        int64_t as = hit_audit_reaction_of(a, h);
        const ConstIdNameDesc *dm = as >= 0 ? constants_dm_type(as) : NULL;
        if (sb.len) sb_putc(&sb, '\n');
        if (dm) sb_printf(&sb, "Opponent %s: reacts as %s", stance_names[st], dm->name);
        else sb_printf(&sb, "Opponent %s: its own reaction, %s (src/pl_dmg.c)", stance_names[st], h);
    }
    return sb_take(&sb);
}
