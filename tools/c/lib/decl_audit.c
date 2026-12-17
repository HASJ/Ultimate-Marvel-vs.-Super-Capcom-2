/* decl_audit: see decl_audit.h. The reader is in three passes: every file is read once (comments and the inactive arms of
 * the preprocessor blanked, tokens, the declarations at file scope and the simple typedefs); then the types of the
 * declarations are made canonical with every typedef known; then the declarations of one name are compared. */
#include "decl_audit.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

/* ---- the allow-list: each declaration that is known to differ from its definition, with the reason ---- */

#define R_CAPCOM                                                                                                         \
    "Capcom's own declaration (the arcade source): an argument or return of another width or sign, read when decl_audit " \
    "first ran (2026-12-16) and kept as it is"
#define R_WRAPPER(from, to) "port/game/" from "_host.c includes the module with " to ", so the module's own text keeps the name"

static const struct {
    const char *name, *file; /* the function, and the file of the declaration that differs (the second line of an item) */
    const char *reason;
} ALLOW[] = {
    {"burst_pos_set", "include/burst_ef_old.h", R_CAPCOM},
    {"caldir_pos_256", "include/o_sub1_old.h", R_CAPCOM},
    {"dbg_flag_ck", "src/shl0b_01.c", R_CAPCOM},
    {"dbg_flag_ck", "src/sound.c", R_CAPCOM},
    {"ef_char_set", "include/ef_char_old.h", R_CAPCOM},
    {"ef_char_set2", "include/pl_char_old.h", R_CAPCOM},
    {"ef_color_set", "include/pl_sub.h", "pl_sub.h holds both prototypes: the older, which the callers were built against, and the one src/pl_char.c selects with EF_COLOR_SET_NEW"},
    {"file_load", "src/tex_load.c", R_CAPCOM},
    {"file_load", "src/thd_load.c", R_CAPCOM},
    {"hit_mark_rings_set", "src/hit_mark.c", R_CAPCOM},
    {"hit_mark_set", "include/effect.h", R_CAPCOM},
    {"load_side_set", "src/sound_heart.c", R_CAPCOM},
    {"load_speed_set", "src/tex_load.c", R_CAPCOM},
    {"name_pic_set", "src/at02_scene.c", R_CAPCOM},
    {"obj_scale_max", "src/at02_scene.c", R_WRAPPER("at02_scene", "obj_scale_max renamed to at02_obj_scale_max")},
    {"pl_act_set", "include/pl_act_old.h", R_CAPCOM},
    {"pl_char_set", "include/pl_char_old.h", R_CAPCOM},
    {"pl_char_set2", "src/pls09_04.c", R_CAPCOM},
    {"pl_color_set", "include/pl_color.h", R_CAPCOM},
    {"pl_hyper_start", "include/pl_sub.h", "pl_sub.h holds both prototypes: the older, which the callers were built against, and the one src/pl_sub.c selects with PL_HYPER_START_NEW"},
    {"pls36_02_set", "src/shl36_03.c", R_CAPCOM},
    {"shield_req", "include/shl0b_00_old.h", R_CAPCOM},
    {"spline_weight", "src/set05_05.c", R_WRAPPER("set05_05", "spline_weight renamed to set05_spline_weight")},
};
#define N_ALLOW (sizeof ALLOW / sizeof *ALLOW)

const char *decl_audit_allow_name(size_t i, const char **file, const char **reason)
{
    if (i >= N_ALLOW) return NULL;
    if (file) *file = ALLOW[i].file;
    if (reason) *reason = ALLOW[i].reason;
    return ALLOW[i].name;
}

static const char *allowed_reason(bool *used, const char *name, const char *file)
{
    for (size_t i = 0; i < N_ALLOW; i++)
        if (!strcmp(ALLOW[i].name, name) && !strcmp(ALLOW[i].file, file)) {
            used[i] = true;
            return ALLOW[i].reason;
        }
    return NULL;
}


/* ---- structures ---- */

typedef struct {
    char *name, *file, *text;
    int line;
    bool is_static, is_def, local;
    char *ret;      /* the return type's tokens, joined by a space (storage words dropped) */
    StrList params; /* each parameter's tokens, joined by a space */
    char *cret;     /* the canonical forms, made once every typedef is known */
    StrList cparams;
    bool unspec, variadic;
    char *key;
} Decl;
typedef VEC(Decl *) DeclPtrs;

typedef struct {
    char *tsv;
    int line;
    char *stem, *routine, *old_s, *new_s;
    long count;
} EditRow;

struct DeclAudit {
    DeclPtrs decls;
    StrMap typedefs; /* name -> char* the tokens it stands for */
    VEC(DaItem) items;
    StrList edit_misses;
    size_t files, modules;
    VEC(EditRow) rows;
    bool allow_used[N_ALLOW];
};

typedef struct {
    const char *p;
    int len, line;
} Tok;
typedef VEC(Tok) Toks;

static bool tok_is(const Tok *t, const char *s)
{
    size_t n = strlen(s);
    return (size_t)t->len == n && !memcmp(t->p, s, n);
}

static bool is_idc(int c) { return isalnum(c) || c == '_'; }

/* ---- comments and the preprocessor ---- */

/* The text without comments (spaces for their characters, newlines kept). Strings and character constants are skipped whole. */
static char *strip_comments(const char *s)
{
    size_t n = strlen(s);
    char *out = util_xmalloc(n + 1);
    size_t i = 0;
    while (i < n) {
        if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
            out[i] = out[i + 1] = ' ';
            i += 2;
            while (i < n && !(s[i] == '*' && i + 1 < n && s[i + 1] == '/')) {
                out[i] = s[i] == '\n' ? '\n' : ' ';
                i++;
            }
            if (i < n) {
                out[i] = out[i + 1] = ' ';
                i += 2;
            }
        } else if (s[i] == '/' && i + 1 < n && s[i + 1] == '/') {
            while (i < n && s[i] != '\n') out[i++] = ' ';
        } else if (s[i] == '"' || s[i] == '\'') {
            char q = s[i];
            out[i] = s[i];
            i++;
            while (i < n && s[i] != q && s[i] != '\n') {
                if (s[i] == '\\' && i + 1 < n && s[i + 1] != '\n') {
                    out[i] = s[i];
                    i++;
                }
                out[i] = s[i];
                i++;
            }
            if (i < n && s[i] == q) {
                out[i] = s[i];
                i++;
            }
        } else {
            out[i] = s[i];
            i++;
        }
    }
    out[n] = '\0';
    return out;
}

typedef struct {
    char *name;
    long long val;
} Macro;
typedef VEC(Macro) Macros;

static bool macro_get(const Macros *m, const char *name, long long *v)
{
    for (size_t i = 0; i < m->n; i++)
        if (!strcmp(m->v[i].name, name)) {
            if (v) *v = m->v[i].val;
            return true;
        }
    return false;
}

static void macro_set(Macros *m, const char *name, long long v)
{
    for (size_t i = 0; i < m->n; i++)
        if (!strcmp(m->v[i].name, name)) {
            m->v[i].val = v;
            return;
        }
    Macro k = {util_xstrdup(name), v};
    VEC_PUSH(m, k);
}

static void macro_del(Macros *m, const char *name)
{
    for (size_t i = 0; i < m->n; i++)
        if (!strcmp(m->v[i].name, name)) {
            free(m->v[i].name);
            m->v[i] = m->v[--m->n];
            return;
        }
}

typedef struct {
    const char *s;
    const Macros *m;
} PE;

static void pe_ws(PE *e)
{
    while (*e->s == ' ' || *e->s == '\t') e->s++;
}

static long long pe_or(PE *e);

static long long pe_primary(PE *e)
{
    pe_ws(e);
    if (*e->s == '(') {
        e->s++;
        long long v = pe_or(e);
        pe_ws(e);
        if (*e->s == ')') e->s++;
        return v;
    }
    if (*e->s == '!') {
        e->s++;
        return !pe_primary(e);
    }
    if (*e->s == '-') {
        e->s++;
        return -pe_primary(e);
    }
    if (isdigit((unsigned char)*e->s)) {
        char *end;
        long long v = strtoll(e->s, &end, 0);
        while (*end == 'u' || *end == 'U' || *end == 'l' || *end == 'L') end++;
        e->s = end;
        return v;
    }
    if (isalpha((unsigned char)*e->s) || *e->s == '_') {
        char name[128];
        size_t n = 0;
        while (is_idc((unsigned char)*e->s) && n < sizeof name - 1) name[n++] = *e->s++;
        name[n] = '\0';
        if (!strcmp(name, "defined")) {
            bool paren;
            pe_ws(e);
            paren = *e->s == '(';
            if (paren) e->s++;
            pe_ws(e);
            n = 0;
            while (is_idc((unsigned char)*e->s) && n < sizeof name - 1) name[n++] = *e->s++;
            name[n] = '\0';
            pe_ws(e);
            if (paren && *e->s == ')') e->s++;
            return macro_get(e->m, name, NULL) ? 1 : 0;
        }
        long long v = 0;
        macro_get(e->m, name, &v);
        return v;
    }
    if (*e->s) e->s++; /* anything else: skip it */
    return 0;
}

static long long pe_rel(PE *e)
{
    long long a = pe_primary(e);
    for (;;) {
        pe_ws(e);
        if (e->s[0] == '<' && e->s[1] == '=') {
            e->s += 2;
            a = a <= pe_primary(e);
        } else if (e->s[0] == '>' && e->s[1] == '=') {
            e->s += 2;
            a = a >= pe_primary(e);
        } else if (e->s[0] == '<' && e->s[1] != '<') {
            e->s++;
            a = a < pe_primary(e);
        } else if (e->s[0] == '>' && e->s[1] != '>') {
            e->s++;
            a = a > pe_primary(e);
        } else {
            return a;
        }
    }
}

static long long pe_eq(PE *e)
{
    long long a = pe_rel(e);
    for (;;) {
        pe_ws(e);
        if (e->s[0] == '=' && e->s[1] == '=') {
            e->s += 2;
            a = a == pe_rel(e);
        } else if (e->s[0] == '!' && e->s[1] == '=') {
            e->s += 2;
            a = a != pe_rel(e);
        } else {
            return a;
        }
    }
}

static long long pe_and(PE *e)
{
    long long a = pe_eq(e);
    for (;;) {
        pe_ws(e);
        if (e->s[0] == '&' && e->s[1] == '&') {
            e->s += 2;
            long long b = pe_eq(e);
            a = a && b;
        } else {
            return a;
        }
    }
}

static long long pe_or(PE *e)
{
    long long a = pe_and(e);
    for (;;) {
        pe_ws(e);
        if (e->s[0] == '|' && e->s[1] == '|') {
            e->s += 2;
            long long b = pe_and(e);
            a = a || b;
        } else {
            return a;
        }
    }
}

typedef struct {
    bool parent, taken, active;
} IfFrame;

/* The text with each directive line and each line of an inactive arm blanked (newlines kept). `defs` is the file's macros. */
static char *preprocess(const char *s, Macros *defs)
{
    size_t n = strlen(s);
    char *out = util_xmalloc(n + 1);
    VEC(IfFrame) st = {0};
    bool active = true;
    size_t i = 0;
    while (i < n) {
        size_t ls = i, le = i;
        while (le < n && s[le] != '\n') le++;
        size_t k = ls;
        while (k < le && (s[k] == ' ' || s[k] == '\t')) k++;
        if (k < le && s[k] == '#') {
            /* the directive and its continuation lines */
            StrBuf sb;
            sb_init(&sb);
            size_t e = le;
            for (;;) {
                size_t kk = k;
                sb_putn(&sb, s + kk, e - kk);
                if (e > kk && s[e - 1] == '\\' && e < n) {
                    sb.s[sb.len - 1] = ' ';
                    k = e + 1;
                    size_t ne = k;
                    while (ne < n && s[ne] != '\n') ne++;
                    for (size_t j = e; j < ne; j++) out[j] = s[j] == '\n' ? '\n' : ' ';
                    e = ne;
                    continue;
                }
                break;
            }
            const char *d = sb.s + 1;
            while (*d == ' ' || *d == '\t') d++;
            char word[32];
            size_t wn = 0;
            while (isalpha((unsigned char)*d) && wn < sizeof word - 1) word[wn++] = *d++;
            word[wn] = '\0';
            while (*d == ' ' || *d == '\t') d++;
            if (!strcmp(word, "if") || !strcmp(word, "ifdef") || !strcmp(word, "ifndef")) {
                bool v;
                if (!strcmp(word, "if")) {
                    PE pe = {d, defs};
                    v = pe_or(&pe) != 0;
                } else {
                    char name[128];
                    size_t nn = 0;
                    while (is_idc((unsigned char)*d) && nn < sizeof name - 1) name[nn++] = *d++;
                    name[nn] = '\0';
                    v = macro_get(defs, name, NULL);
                    if (!strcmp(word, "ifndef")) v = !v;
                }
                IfFrame f = {active, active && v, active && v};
                VEC_PUSH(&st, f);
                active = f.active;
            } else if (!strcmp(word, "elif") && st.n) {
                IfFrame *f = &st.v[st.n - 1];
                if (f->parent && !f->taken) {
                    PE pe = {d, defs};
                    bool v = pe_or(&pe) != 0;
                    f->active = v;
                    f->taken = v;
                } else {
                    f->active = false;
                }
                active = f->active;
            } else if (!strcmp(word, "else") && st.n) {
                IfFrame *f = &st.v[st.n - 1];
                f->active = f->parent && !f->taken;
                f->taken = true;
                active = f->active;
            } else if (!strcmp(word, "endif") && st.n) {
                st.n--;
                active = st.n ? st.v[st.n - 1].active : true;
            } else if (active && !strcmp(word, "define")) {
                char name[128];
                size_t nn = 0;
                while (is_idc((unsigned char)*d) && nn < sizeof name - 1) name[nn++] = *d++;
                name[nn] = '\0';
                if (*d != '(') { /* an object-like macro: its value when it is an integer, else 1 */
                    char *end;
                    long long v = strtoll(d, &end, 0);
                    macro_set(defs, name, end == d ? 1 : v);
                }
            } else if (active && !strcmp(word, "undef")) {
                char name[128];
                size_t nn = 0;
                while (is_idc((unsigned char)*d) && nn < sizeof name - 1) name[nn++] = *d++;
                name[nn] = '\0';
                macro_del(defs, name);
            }
            sb_free(&sb);
            for (size_t j = ls; j < e; j++) out[j] = s[j] == '\n' ? '\n' : ' ';
            le = e;
        } else {
            for (size_t j = ls; j < le; j++) out[j] = active ? s[j] : ' ';
        }
        if (le < n) out[le] = '\n';
        i = le + 1;
    }
    out[n] = '\0';
    VEC_FREE(&st);
    return out;
}

/* ---- tokens ---- */

static Toks tokenize(const char *s)
{
    Toks t = {0};
    int line = 1;
    size_t i = 0, n = strlen(s);
    while (i < n) {
        unsigned char c = (unsigned char)s[i];
        if (c == '\n') {
            line++;
            i++;
        } else if (isspace(c)) {
            i++;
        } else if (isalpha(c) || c == '_') {
            size_t b = i;
            while (i < n && is_idc((unsigned char)s[i])) i++;
            Tok k = {s + b, (int)(i - b), line};
            VEC_PUSH(&t, k);
        } else if (isdigit(c)) {
            size_t b = i;
            while (i < n && (is_idc((unsigned char)s[i]) || s[i] == '.')) i++;
            Tok k = {s + b, (int)(i - b), line};
            VEC_PUSH(&t, k);
        } else if (c == '"' || c == '\'') {
            size_t b = i++;
            while (i < n && s[i] != (char)c && s[i] != '\n') {
                if (s[i] == '\\' && i + 1 < n) i++;
                i++;
            }
            if (i < n && s[i] == (char)c) i++;
            Tok k = {s + b, (int)(i - b), line};
            VEC_PUSH(&t, k);
        } else if (c == '.' && i + 2 < n && s[i + 1] == '.' && s[i + 2] == '.') {
            Tok k = {s + i, 3, line};
            VEC_PUSH(&t, k);
            i += 3;
        } else if ((c == '=' || c == '!' || c == '<' || c == '>') && i + 1 < n && s[i + 1] == '=') {
            Tok k = {s + i, 2, line};
            VEC_PUSH(&t, k);
            i += 2;
        } else {
            Tok k = {s + i, 1, line};
            VEC_PUSH(&t, k);
            i++;
        }
    }
    return t;
}

static bool tok_ident(const Tok *t) { return isalpha((unsigned char)t->p[0]) || t->p[0] == '_'; }

static const char *const TYPE_WORDS[] = {"char", "short", "int", "long", "unsigned", "signed", "float", "double", "void"};
static const char *const QUALIFIERS[] = {"const", "volatile", "register", "auto", "restrict", "__restrict"};
static const char *const STORAGE[] = {"extern", "static", "inline", "__inline__", "__inline"};

static bool in_list(const char *s, const char *const *l, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(s, l[i])) return true;
    return false;
}
#define IN_LIST(s, l) in_list((s), (l), sizeof(l) / sizeof *(l))

static char *join_toks(const Tok *t, size_t n)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        if (i) sb_putc(&sb, ' ');
        sb_putn(&sb, t[i].p, (size_t)t[i].len);
    }
    return sb_take(&sb);
}

/* ---- the declarations of one file ---- */

static size_t skip_braces(const Toks *t, size_t i) /* i is at `{`; the index after its `}` */
{
    int depth = 0;
    for (; i < t->n; i++) {
        if (tok_is(&t->v[i], "{")) depth++;
        else if (tok_is(&t->v[i], "}") && --depth == 0) return i + 1;
    }
    return t->n;
}

static void add_decl(DeclAudit *a, const char *file, const Tok *c, size_t n, bool is_def)
{
    size_t p = 0;
    while (p < n && !tok_is(&c[p], "(")) {
        if (tok_is(&c[p], "=") || tok_is(&c[p], ",")) return;
        p++;
    }
    if (p < 2 || p >= n || !tok_ident(&c[p - 1])) return;
    {
        char nm[160];
        size_t l = (size_t)c[p - 1].len < sizeof nm - 1 ? (size_t)c[p - 1].len : sizeof nm - 1;
        memcpy(nm, c[p - 1].p, l);
        nm[l] = '\0';
        if (IN_LIST(nm, TYPE_WORDS) || IN_LIST(nm, QUALIFIERS) || IN_LIST(nm, STORAGE) || !strcmp(nm, "__attribute__") ||
            !strcmp(nm, "sizeof") || !strcmp(nm, "return"))
            return;
    }
    size_t q = p;
    for (int depth = 0; q < n; q++) {
        if (tok_is(&c[q], "(")) depth++;
        else if (tok_is(&c[q], ")") && --depth == 0) break;
    }
    if (q >= n || q != n - 1) return; /* a function pointer, or something follows the parameters */
    Decl *d = util_xcalloc(1, sizeof *d);
    d->name = util_xstrndup(c[p - 1].p, (size_t)c[p - 1].len);
    d->file = util_xstrdup(file);
    d->line = c[p - 1].line;
    d->is_def = is_def;
    StrBuf ret;
    sb_init(&ret);
    for (size_t k = 0; k + 1 < p; k++) {
        char w[160];
        size_t l = (size_t)c[k].len < sizeof w - 1 ? (size_t)c[k].len : sizeof w - 1;
        memcpy(w, c[k].p, l);
        w[l] = '\0';
        if (!strcmp(w, "static")) d->is_static = true;
        if (IN_LIST(w, STORAGE)) continue;
        if (ret.len) sb_putc(&ret, ' ');
        sb_puts(&ret, w);
    }
    d->ret = sb_take(&ret);
    if (!*d->ret) { /* a macro call, not a function */
        free(d->name);
        free(d->file);
        free(d->ret);
        free(d);
        return;
    }
    /* the parameters, cut at the commas outside brackets */
    size_t b = p + 1;
    int depth = 0;
    for (size_t k = p + 1; k <= q; k++) {
        bool last = k == q;
        if (!last) {
            if (tok_is(&c[k], "(") || tok_is(&c[k], "[")) depth++;
            else if (tok_is(&c[k], ")") || tok_is(&c[k], "]")) depth--;
        }
        if (last || (depth == 0 && tok_is(&c[k], ","))) {
            if (k > b) {
                char *s = join_toks(c + b, k - b);
                strlist_push(&d->params, s);
                free(s);
            }
            b = k + 1;
        }
    }
    d->text = join_toks(c, n);
    VEC_PUSH(&a->decls, d);
}

static void scan_tokens(DeclAudit *a, const char *file, const Toks *t)
{
    Toks ck = {0};
    bool tainted = false;
    size_t first = a->decls.n;
    size_t i = 0;
    while (i < t->n) {
        const Tok *k = &t->v[i];
        if (tok_is(k, "{")) {
            bool fn = ck.n && tok_is(&ck.v[ck.n - 1], ")") && !tainted && !tok_is(&ck.v[0], "typedef");
            size_t e = skip_braces(t, i);
            if (fn) {
                add_decl(a, file, ck.v, ck.n, true);
                ck.n = 0;
            } else {
                tainted = true;
            }
            i = e;
            continue;
        }
        if (tok_is(k, "}")) { /* a stray close: start over */
            ck.n = 0;
            tainted = false;
            i++;
            continue;
        }
        if (tok_is(k, ";")) {
            if (!tainted && ck.n) {
                if (tok_is(&ck.v[0], "typedef")) {
                    bool simple = ck.n >= 3;
                    for (size_t j = 1; j < ck.n && simple; j++)
                        if (!tok_ident(&ck.v[j]) && !tok_is(&ck.v[j], "*")) simple = false;
                    if (simple) { /* typedef <tokens> NAME; */
                        char *name = util_xstrndup(ck.v[ck.n - 1].p, (size_t)ck.v[ck.n - 1].len);
                        char *body = join_toks(ck.v + 1, ck.n - 2);
                        SmapVal v;
                        if (!smap_get(&a->typedefs, name, &v)) smap_set(&a->typedefs, name, smap_val_p(body));
                        else free(body);
                        free(name);
                    }
                } else {
                    add_decl(a, file, ck.v, ck.n, false);
                }
            }
            ck.n = 0;
            tainted = false;
            i++;
            continue;
        }
        VEC_PUSH(&ck, *k);
        i++;
    }
    VEC_FREE(&ck);
    /* a name that is static anywhere in this file makes its declarations of the file local to it */
    for (size_t x = first; x < a->decls.n; x++) {
        if (!a->decls.v[x]->is_static) continue;
        for (size_t y = first; y < a->decls.n; y++)
            if (!strcmp(a->decls.v[y]->name, a->decls.v[x]->name)) a->decls.v[y]->local = true;
    }
}

static void read_source(DeclAudit *a, const char *path, const char *rel, const char *stem, bool module)
{
    char *raw = util_read_text(path);
    if (!raw) return;
    /* the build's statement edits with the routine `-` (a declaration the build corrects) */
    if (stem) {
        for (size_t i = 0; i < a->rows.n; i++) {
            EditRow *r = &a->rows.v[i];
            if (strcmp(r->stem, stem) || strcmp(r->routine, "-")) continue;
            size_t got = util_count(raw, r->old_s);
            if ((long)got != r->count) {
                char msg[600];
                snprintf(msg, sizeof msg, "%s line %d: %s has the text %zu times, the row says %ld", r->tsv, r->line, stem, got,
                         r->count);
                strlist_push(&a->edit_misses, msg);
            }
            if (got) {
                char *s = util_replace(raw, r->old_s, r->new_s);
                free(raw);
                raw = s;
            }
        }
    }
    char *nc = strip_comments(raw);
    Macros defs = {0};
    macro_set(&defs, "HOST_PORT", 1);
    macro_set(&defs, "TARGET_DC", 1);
    macro_set(&defs, "BUILD_DATE", 20000529);
    char *pp = preprocess(nc, &defs);
    Toks t = tokenize(pp);
    scan_tokens(a, rel, &t);
    VEC_FREE(&t);
    for (size_t i = 0; i < defs.n; i++) free(defs.v[i].name);
    VEC_FREE(&defs);
    free(pp);
    free(nc);
    free(raw);
    a->files++;
    if (module) a->modules++;
}

/* ---- the edit rows ---- */

static void read_rows(DeclAudit *a, const char *root, const char *name)
{
    char *rel = util_xmalloc(strlen("ports/port/data/") + strlen(name) + 1);
    strcpy(rel, "ports/port/data/");
    strcat(rel, name);
    char *path = util_path_join(root, rel);
    char *text = util_read_text(path);
    free(path);
    if (text) {
        StrList lines = util_py_splitlines(text, false);
        for (size_t i = 0; i < lines.n; i++) {
            StrList f = util_py_split(lines.v[i], "\t");
            if (f.n >= 5) {
                EditRow r;
                r.tsv = util_xstrdup(rel);
                r.line = (int)i + 1;
                r.stem = util_xstrdup(f.v[0]);
                r.routine = util_xstrdup(f.v[1]);
                r.old_s = util_xstrdup(f.v[2]);
                r.new_s = util_xstrdup(f.v[3]);
                r.count = atol(f.v[4]);
                VEC_PUSH(&a->rows, r);
            }
            strlist_free(&f);
        }
        strlist_free(&lines);
        free(text);
    }
    free(rel);
}

/* ---- canonical types ---- */

static bool is_type_word(const char *w) { return IN_LIST(w, TYPE_WORDS); }

/* The canonical text of a type given as space-separated tokens (no parameter name): typedefs expanded, qualifiers dropped,
 * the arithmetic types by width and sign, a pointer or array as `*`. */
static void canon_expand(const DeclAudit *a, const char *text, StrBuf *words, int depth)
{
    StrList w = util_py_split_ws(text);
    for (size_t i = 0; i < w.n; i++) {
        SmapVal v;
        if (depth < 8 && smap_get(&a->typedefs, w.v[i], &v)) canon_expand(a, (const char *)v.p, words, depth + 1);
        else {
            sb_puts(words, w.v[i]);
            sb_putc(words, ' ');
        }
    }
    strlist_free(&w);
}

static char *canon_type(const DeclAudit *a, const char *text)
{
    StrBuf all;
    sb_init(&all);
    canon_expand(a, text, &all, 0);
    StrList w = util_py_split_ws(all.s);
    sb_free(&all);
    int stars = 0, uns = 0, sig = 0, nchar = 0, nshort = 0, nlong = 0, nint = 0, nfloat = 0, ndouble = 0, nvoid = 0;
    StrBuf other;
    sb_init(&other);
    bool arr = false;
    for (size_t i = 0; i < w.n; i++) {
        const char *s = w.v[i];
        if (arr) {
            if (!strcmp(s, "]")) arr = false;
            continue;
        }
        if (!strcmp(s, "*")) stars++;
        else if (!strcmp(s, "[")) {
            stars++;
            arr = true;
        } else if (IN_LIST(s, QUALIFIERS)) continue;
        else if (!strcmp(s, "unsigned")) uns = 1;
        else if (!strcmp(s, "signed")) sig = 1;
        else if (!strcmp(s, "char")) nchar++;
        else if (!strcmp(s, "short")) nshort++;
        else if (!strcmp(s, "long")) nlong++;
        else if (!strcmp(s, "int")) nint++;
        else if (!strcmp(s, "float")) nfloat++;
        else if (!strcmp(s, "double")) ndouble++;
        else if (!strcmp(s, "void")) nvoid++;
        else {
            if (other.len) sb_putc(&other, ' ');
            sb_puts(&other, s);
        }
    }
    (void)sig;
    StrBuf out;
    sb_init(&out);
    if (other.len) sb_puts(&out, other.s);
    else if (nvoid) sb_puts(&out, "void");
    else if (nfloat) sb_puts(&out, "f32");
    else if (ndouble) sb_puts(&out, "f64");
    else if (nchar) sb_puts(&out, uns ? "u8" : "s8");
    else if (nshort) sb_puts(&out, uns ? "u16" : "s16");
    else if (nlong >= 2) sb_puts(&out, uns ? "u64" : "s64");
    else if (nlong || nint || uns || sig) sb_puts(&out, uns ? "u32" : "s32");
    else sb_puts(&out, "s32"); /* nothing left: the implicit int */
    (void)nint;
    if (stars) { /* every pointer is one type here: they pass the same way */
        sb_free(&out);
        sb_init(&out);
        sb_puts(&out, "ptr");
    }
    sb_free(&other);
    strlist_free(&w);
    return sb_take(&out);
}

/* A parameter's canonical type: its name dropped, a function pointer as `fnptr`. */
static char *canon_param(const DeclAudit *a, const char *text)
{
    if (strchr(text, '(')) return util_xstrdup("ptr");
    StrList w = util_py_split_ws(text);
    size_t used = w.n;
    bool array = false;
    /* a trailing array `name [ 3 ]` or `name [ ]` is the name and a `*` */
    for (size_t i = 0; i < w.n; i++)
        if (!strcmp(w.v[i], "[")) {
            used = i;
            array = true;
            break;
        }
    if (used >= 2) {
        const char *last = w.v[used - 1];
        const char *prev = w.v[used - 2];
        SmapVal v;
        bool last_is_type = is_type_word(last) || smap_get(&a->typedefs, last, &v) || IN_LIST(last, QUALIFIERS);
        bool prev_tag = !strcmp(prev, "struct") || !strcmp(prev, "union") || !strcmp(prev, "enum");
        if ((isalpha((unsigned char)last[0]) || last[0] == '_') && !last_is_type && !prev_tag) used--;
    }
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < used; i++) {
        sb_puts(&sb, w.v[i]);
        sb_putc(&sb, ' ');
    }
    if (array) sb_puts(&sb, "*");
    char *c = canon_type(a, sb.s ? sb.s : "");
    sb_free(&sb);
    strlist_free(&w);
    return c;
}

static void canon_decl(const DeclAudit *a, Decl *d)
{
    d->cret = canon_type(a, d->ret);
    if (d->params.n == 0) d->unspec = true;
    for (size_t i = 0; i < d->params.n; i++) {
        const char *p = d->params.v[i];
        if (!strcmp(p, "...")) {
            d->variadic = true;
            continue;
        }
        if (d->params.n == 1 && !strcmp(p, "void")) continue;
        char *c = canon_param(a, p);
        strlist_push(&d->cparams, c);
        free(c);
    }
}

/* Whether `d` agrees with the reference `ref`. A declaration that says `void` agrees with any return (the caller reads
 * nothing); a reference that only declares `void` agrees with any declaration (it says nothing); a definition that
 * returns nothing disagrees with a declaration that promises a value. */
static bool sig_equal(const Decl *ref, const Decl *d)
{
    bool dv = !strcmp(d->cret, "void"), rv = !strcmp(ref->cret, "void");
    if (strcmp(ref->cret, d->cret) && !dv && !(rv && !ref->is_def)) return false;
    if (ref->variadic != d->variadic) return false;
    if (ref->unspec || d->unspec) return true;
    if (ref->cparams.n != d->cparams.n) return false;
    for (size_t i = 0; i < ref->cparams.n; i++)
        if (strcmp(ref->cparams.v[i], d->cparams.v[i])) return false;
    return true;
}

/* ---- the run ---- */

static int cmp_decl(const void *pa, const void *pb)
{
    const Decl *x = *(Decl *const *)pa, *y = *(Decl *const *)pb;
    int c = strcmp(x->key, y->key);
    if (c) return c;
    if (x->is_def != y->is_def) return x->is_def ? -1 : 1;
    c = strcmp(x->file, y->file);
    if (c) return c;
    return x->line - y->line;
}

static int cmp_item(const void *pa, const void *pb)
{
    const DaItem *x = pa, *y = pb;
    int c = strcmp(x->name, y->name);
    if (c) return c;
    c = strcmp(x->file_b, y->file_b);
    if (c) return c;
    return x->line_b - y->line_b;
}

static void add_modules(DeclAudit *a, const char *root)
{
    char *srcdir = util_path_join(root, "src");
    char *dcdir = util_path_join(srcdir, "dc");
    StrList base = util_list_dir(srcdir, "*.c");
    StrList dc = util_list_dir(dcdir, "*.c");
    for (size_t i = 0; i < base.n; i++) {
        bool replaced = false;
        for (size_t j = 0; j < dc.n; j++)
            if (!strcmp(base.v[i], dc.v[j])) replaced = true;
        if (replaced) continue;
        char *path = util_path_join(srcdir, base.v[i]);
        char *rel = util_path_join("src", base.v[i]);
        char *stem = util_xstrndup(base.v[i], strlen(base.v[i]) - 2);
        read_source(a, path, rel, stem, true);
        free(path);
        free(rel);
        free(stem);
    }
    for (size_t j = 0; j < dc.n; j++) {
        if (!strcmp(dc.v[j], "strt2.c")) continue;
        char *path = util_path_join(dcdir, dc.v[j]);
        char *rel = util_path_join("src/dc", dc.v[j]);
        char *stem = util_xstrndup(dc.v[j], strlen(dc.v[j]) - 2);
        read_source(a, path, rel, stem, true);
        free(path);
        free(rel);
        free(stem);
    }
    strlist_free(&base);
    strlist_free(&dc);
    free(srcdir);
    free(dcdir);
}

static void add_headers(DeclAudit *a, const char *root, const char *reldir)
{
    char *dir = util_path_join(root, reldir);
    StrList hs = util_list_dir(dir, "*.h");
    for (size_t i = 0; i < hs.n; i++) {
        char *path = util_path_join(dir, hs.v[i]);
        char *rel = util_path_join(reldir, hs.v[i]);
        read_source(a, path, rel, NULL, false);
        free(path);
        free(rel);
    }
    strlist_free(&hs);
    free(dir);
}

static void add_item(DeclAudit *a, const Decl *ref, const Decl *d)
{
    DaItem it;
    memset(&it, 0, sizeof it);
    it.name = d->name;
    it.file_a = ref->file;
    it.line_a = ref->line;
    it.text_a = ref->text;
    it.file_b = d->file;
    it.line_b = d->line;
    it.text_b = d->text;
    it.allowed = allowed_reason(a->allow_used, d->name, d->file);
    VEC_PUSH(&a->items, it);
}

DeclAudit *decl_audit_run(const char *root)
{
    DeclAudit *a = util_xcalloc(1, sizeof *a);
    smap_init(&a->typedefs);
    read_rows(a, root, "arg_order.tsv");
    read_rows(a, root, "board_reads.tsv");
    read_rows(a, root, "unset_locals.tsv");
    add_headers(a, root, "include");
    add_headers(a, root, "src");
    add_headers(a, root, "src/dc");
    {
        const char *const extra[] = {"ports/port/include/port_prefix.h", "ports/port/include/naomi_host.h"};
        for (size_t i = 0; i < 2; i++) {
            char *path = util_path_join(root, extra[i]);
            if (util_file_exists(path)) read_source(a, path, extra[i], NULL, false);
            free(path);
        }
    }
    add_modules(a, root);
    /* the types, now that every typedef is known */
    for (size_t i = 0; i < a->decls.n; i++) {
        Decl *d = a->decls.v[i];
        canon_decl(a, d);
        if (d->local) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s\x1f%s", d->file, d->name);
            d->key = sb_take(&sb);
        } else {
            d->key = util_xstrdup(d->name);
        }
    }
    Decl **ord = util_xmalloc((a->decls.n ? a->decls.n : 1) * sizeof *ord);
    memcpy(ord, a->decls.v, a->decls.n * sizeof *ord);
    qsort(ord, a->decls.n, sizeof *ord, cmp_decl);
    for (size_t i = 0; i < a->decls.n;) {
        size_t j = i + 1;
        while (j < a->decls.n && !strcmp(ord[j]->key, ord[i]->key)) j++;
        for (size_t k = i + 1; k < j; k++)
            if (!sig_equal(ord[i], ord[k])) add_item(a, ord[i], ord[k]);
        i = j;
    }
    free(ord);
    qsort(a->items.v, a->items.n, sizeof *a->items.v, cmp_item);
    return a;
}

void decl_audit_free(DeclAudit *a)
{
    if (!a) return;
    for (size_t i = 0; i < a->decls.n; i++) {
        Decl *d = a->decls.v[i];
        free(d->name);
        free(d->file);
        free(d->text);
        free(d->ret);
        free(d->cret);
        free(d->key);
        strlist_free(&d->params);
        strlist_free(&d->cparams);
        free(d);
    }
    VEC_FREE(&a->decls);
    {
        const char *key;
        SmapVal v;
        size_t it = 0;
        while (smap_next(&a->typedefs, &it, &key, &v)) free(v.p);
        smap_free(&a->typedefs);
    }
    for (size_t i = 0; i < a->rows.n; i++) {
        free(a->rows.v[i].tsv);
        free(a->rows.v[i].stem);
        free(a->rows.v[i].routine);
        free(a->rows.v[i].old_s);
        free(a->rows.v[i].new_s);
    }
    VEC_FREE(&a->rows);
    VEC_FREE(&a->items);
    strlist_free(&a->edit_misses);
    free(a);
}

size_t decl_audit_count(const DeclAudit *a) { return a->items.n; }
const DaItem *decl_audit_item(const DeclAudit *a, size_t i) { return i < a->items.n ? &a->items.v[i] : NULL; }

size_t decl_audit_stale(const DeclAudit *a)
{
    size_t n = 0;
    for (size_t i = 0; i < N_ALLOW; i++)
        if (!a->allow_used[i]) n++;
    return n;
}

bool decl_audit_allow_stale(const DeclAudit *a, size_t i) { return i < N_ALLOW && !a->allow_used[i]; }

size_t decl_audit_failures(const DeclAudit *a)
{
    size_t n = a->edit_misses.n + decl_audit_stale(a);
    for (size_t i = 0; i < a->items.n; i++)
        if (!a->items.v[i].allowed) n++;
    return n;
}

size_t decl_audit_files(const DeclAudit *a) { return a->files; }
size_t decl_audit_modules(const DeclAudit *a) { return a->modules; }
size_t decl_audit_decls(const DeclAudit *a) { return a->decls.n; }
size_t decl_audit_edit_misses(const DeclAudit *a) { return a->edit_misses.n; }
const char *decl_audit_edit_miss(const DeclAudit *a, size_t i) { return i < a->edit_misses.n ? a->edit_misses.v[i] : NULL; }
