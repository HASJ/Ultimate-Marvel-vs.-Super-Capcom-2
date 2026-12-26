/* char_reach: see char_reach.h.
 *
 * It reads each source twice, with one lexer that knows comments, strings and preprocessor lines:
 *   1. in the characters' files, what they define at file scope (scan with defs set); in every file, the macros;
 *   2. in every file, each place that names such a definition (a Ref), with the function or variable it stands in. A macro
 *      that leads to a definition (`live`) is expanded there, so a name pasted together with ## is seen where it is used.
 * Both branches of an #if count. The port edits some sources as it builds (ports/port/data/<table>.tsv: module, routine, old
 * text, new text): a name that an edit adds counts as one of the module's.
 * The characters' files that shared files reach are then marked until no more are found (spread). */
#include "char_reach.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "util.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define MAX_NESTED 8 /* macros inside macros; deeper ones count as naming all they could */

/* ---- the lexer ---- */

typedef enum { T_END, T_EOL, T_HASH, T_ID, T_NUM, T_STR, T_PUNCT, T_GROUP } Kind; /* T_GROUP: a struct body left out */

typedef struct {
    const char *s; /* points into a file's text */
    uint32_t len;
    uint8_t kind, nested; /* nested: how many macros it came out of */
} Tok;
typedef VEC(Tok) Toks;

typedef struct {
    const char *p, *end;
    bool start; /* nothing but blanks since the line's start */
    bool line;  /* inside a preprocessor line: its end is a T_EOL */
} Lexer;

static bool id_start(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$' || c >= 0x80;
}

static bool id_char(unsigned char c)
{
    return id_start(c) || (c >= '0' && c <= '9');
}

static bool is(const Tok *t, const char *s)
{
    return t->len == strlen(s) && memcmp(t->s, s, t->len) == 0;
}

static bool is_one(const Tok *t, const char *const *names, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (is(t, names[i])) return true;
    return false;
}

static const char *find_text(const char *p, const char *end, const char *what, size_t n)
{
    for (; (size_t)(end - p) >= n; p++) {
        p = memchr(p, what[0], (size_t)(end - p) - n + 1);
        if (!p) return NULL;
        if (memcmp(p, what, n) == 0) return p;
    }
    return NULL;
}

/* p is at the quote of a raw string (R"x( ... )x"): the end of it */
static const char *raw_string_end(const char *p, const char *end)
{
    char close[20] = ")";
    size_t n = 1;
    const char *q = p + 1;
    while (q < end && *q != '(' && n < sizeof close - 2) close[n++] = *q++;
    close[n++] = '"';
    q = q < end ? find_text(q, end, close, n) : NULL;
    return q ? q + n : end;
}

static Tok lex(Lexer *lx)
{
    static const char *const RAW[] = {"R", "LR", "uR", "UR", "u8R"};
    const char *p = lx->p, *end = lx->end;
    Tok t = {0};
    for (;;) {
        if (p >= end) {
            t.kind = T_END;
            t.s = lx->p = end;
            return t;
        }
        if (*p == '\n') {
            lx->start = true;
            if (lx->line) {
                lx->line = false;
                t.kind = T_EOL;
                t.s = p;
                lx->p = p + 1;
                return t;
            }
            p++;
        } else if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\f' || *p == '\v') {
            p++;
        } else if (*p == '/' && end - p > 1 && p[1] == '/') {
            p = memchr(p, '\n', (size_t)(end - p));
            if (!p) p = end;
        } else if (*p == '/' && end - p > 1 && p[1] == '*') {
            p = find_text(p + 2, end, "*/", 2);
            p = p ? p + 2 : end;
        } else {
            break;
        }
    }
    t.s = p;
    if (*p == '#' && lx->start && !lx->line) {
        t.kind = T_HASH;
        lx->line = true;
        p++;
    } else if (id_start((unsigned char)*p)) {
        t.kind = T_ID;
        while (p < end && id_char((unsigned char)*p)) p++;
        t.len = (uint32_t)(p - t.s);
        if (p < end && *p == '"' && is_one(&t, RAW, N(RAW))) {
            t.kind = T_STR;
            p = raw_string_end(p, end);
        }
    } else if ((*p >= '0' && *p <= '9') || (*p == '.' && end - p > 1 && p[1] >= '0' && p[1] <= '9')) {
        t.kind = T_NUM;
        for (; p < end; p++) {
            if ((*p >= '0' && *p <= '9') || id_char((unsigned char)*p) || *p == '.') continue;
            if ((*p == '+' || *p == '-') && strchr("eEpP", p[-1])) continue;
            if (*p == '\'' && end - p > 1 && id_char((unsigned char)p[1])) continue;
            break;
        }
    } else if (*p == '"' || *p == '\'') {
        char quote = *p++;
        t.kind = T_STR;
        while (p < end && *p != quote && *p != '\n') p += *p == '\\' && end - p > 1 && p[1] != '\n' ? 2 : 1;
        if (p < end && *p == quote) p++;
    } else {
        size_t left = (size_t)(end - p);
        t.kind = T_PUNCT;
        if (*p == ',' || *p == ';' || *p == '(' || *p == ')') p++; /* most of them */
        else if (left > 2 && memcmp(p, "...", 3) == 0) p += 3;
        else if (left > 1 && ((p[1] == '=' && strchr("=!<>+-*/%&|^", *p)) || memcmp(p, "->", 2) == 0 || memcmp(p, "##", 2) == 0))
            p += 2;
        else p++;
    }
    lx->start = false;
    t.len = (uint32_t)(p - t.s);
    lx->p = p;
    return t;
}

/* The name after an #include, without its marks. False when it has none (a macro gives it). */
static bool lex_header(Lexer *lx, Tok *t)
{
    const char *p = lx->p, *q;
    while (p < lx->end && (*p == ' ' || *p == '\t')) p++;
    if (p >= lx->end || (*p != '<' && *p != '"')) return false;
    for (q = p + 1; q < lx->end && *q != '\n' && *q != (*p == '<' ? '>' : '"');) q++;
    t->s = p + 1;
    t->len = (uint32_t)(q - p - 1);
    lx->p = q < lx->end && *q != '\n' ? q + 1 : q;
    return true;
}

/* ---- the files, the names and the macros ---- */

typedef struct {
    size_t file;
    bool is_static; /* only the port's edits can name it from another file */
} Def;

typedef struct {
    size_t file;
    const char *name; /* where the #define has it */
    const char *body; /* what follows the name, the parameters included */
    bool call;        /* it takes parameters */
    bool live;        /* it can lead to a name of the characters' files, or calls the macro it is given */
} Macro;

typedef struct {
    const char *s;
    uint32_t len, hash;
    VEC(Def) defs;
    VEC(size_t) macros; /* every #define of it */
    size_t here_file;   /* the file being read, plus one, once it has a #define or #undef of the name */
    VEC(size_t) here;   /* the ones of that file in force */
    size_t ref_file;    /* the last file, plus one, that got a Ref to it */
} Word;

/* a place that names a definition of another file, or includes the file */
typedef struct {
    size_t to;
    const Word *word; /* NULL: an #include */
    const char *caller;
    uint32_t caller_len;
    size_t pos;       /* the number of its token in the file */
    const char *edit; /* the table whose edit adds it, or NULL */
    bool excused;     /* a line of character_calls.txt allows it */
} Ref;

typedef struct {
    const char *path;
    char *text;
    size_t len;
    int family;
    bool code, header;    /* a C source or header; one that others include */
    bool includes_source; /* its macros reach the sources it includes */
    bool listed;          /* character_calls.txt names it */
    const char *unread;   /* why its definitions cannot be trusted, or NULL */
    VEC(Ref) refs;
    size_t next_name, next_stem; /* the next file of the same name, or the same stem, plus one */
    bool shared;
    char *why;
} File;

/* a line of character_calls.txt */
typedef struct {
    int no;
    char *path, *caller, *callee, *guard_in; /* guard_in: the function that holds the guard */
    char *guard_text;
    bool chars[CHAR_REACH_CHARS]; /* whose match runs it */
    bool every;                   /* the callee holds XX: a call for each character */
    Toks guard;
    size_t guard_pos, hits;
    bool guard_found, before_call;
} Line;

typedef struct {
    File *files;
    size_t nfiles;
    Word **slots;
    size_t nslots, nwords;
    VEC(Word *) defined; /* those with a Def */
    VEC(Macro) macros;
    VEC(Line) lines;
    StrMap names, stems; /* lowercase file name -> a file, plus one: the characters' files; the stem of any source */
    StrList made;        /* the texts of pasted names */
    bool reach[CHAR_REACH_CHARS][CHAR_REACH_CHARS];
} Reader;

static const char SOURCES[][5] = {".c", ".cpp", ".h", ".hpp", ".inc"};

static bool ends_with(const char *s, size_t n, const char *tail)
{
    size_t k = strlen(tail);
    return n >= k && memcmp(s + n - k, tail, k) == 0;
}

int char_reach_family(const char *repo_path)
{
    static const struct {
        const char *head, *tail; /* tail NULL: a '_' and anything but another folder */
    } NAMES[] = {{"src/s_pl", ".c"},   {"src/pls", NULL},     {"src/shl", NULL},
                 {"include/pl", NULL}, {"include/shl", NULL}, {"ports/port/game/shl", NULL}};
    for (size_t i = 0; i < N(NAMES); i++) {
        size_t n = strlen(NAMES[i].head);
        const char *p = repo_path + n;
        int id;
        if (strncmp(repo_path, NAMES[i].head, n) != 0) continue;
        if (p[0] < '0' || p[0] > '3' || !p[1] || !strchr("0123456789abcdef", p[1])) continue;
        id = (p[0] - '0') * 16 + (p[1] <= '9' ? p[1] - '0' : p[1] - 'a' + 10);
        if (id >= CHAR_REACH_CHARS) continue;
        if (NAMES[i].tail ? strcmp(p + 2, NAMES[i].tail) == 0 : p[2] == '_' && !strchr(p, '/')) return id;
    }
    return -1;
}

static uint32_t hash_of(const char *s, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u;
    return h;
}

/* __wrap_name and __real_name are the linker's names for name */
static void drop_wrap(const char **s, uint32_t *len)
{
    if (*len > 7 && (memcmp(*s, "__wrap_", 7) == 0 || memcmp(*s, "__real_", 7) == 0)) {
        *s += 7;
        *len -= 7;
    }
}

/* The slot that holds the word, or the free one where it belongs. */
static size_t slot_of(Word *const *slots, size_t nslots, const char *s, uint32_t len, uint32_t hash)
{
    size_t i = hash & (nslots - 1);
    for (const Word *w; (w = slots[i]); i = (i + 1) & (nslots - 1))
        if (w->hash == hash && w->len == len && memcmp(w->s, s, len) == 0) break;
    return i;
}

static Word *find_word(const Reader *r, const char *s, uint32_t len)
{
    drop_wrap(&s, &len);
    return r->slots[slot_of(r->slots, r->nslots, s, len, hash_of(s, len))];
}

static Word *make_word(Reader *r, const char *s, uint32_t len)
{
    Word *word = find_word(r, s, len);
    if (word) return word;
    if (++r->nwords * 2 > r->nslots) {
        size_t n = r->nslots * 2;
        Word **slots = util_xcalloc(n, sizeof *slots);
        for (size_t i = 0; i < r->nslots; i++) {
            Word *w = r->slots[i];
            if (w) slots[slot_of(slots, n, w->s, w->len, w->hash)] = w;
        }
        free(r->slots);
        r->slots = slots;
        r->nslots = n;
    }
    drop_wrap(&s, &len);
    word = util_xcalloc(1, sizeof *word);
    word->s = s;
    word->len = len;
    word->hash = hash_of(s, len);
    r->slots[slot_of(r->slots, r->nslots, s, len, word->hash)] = word;
    return word;
}

static const Word *word_of(const Reader *r, const Tok *t)
{
    return find_word(r, t->s, t->len);
}

static void add_def(Reader *r, size_t file, const Tok *name, bool is_static)
{
    Word *w = make_word(r, name->s, name->len);
    Def d = {file, is_static};
    for (size_t i = 0; i < w->defs.n; i++)
        if (w->defs.v[i].file == file) {
            w->defs.v[i].is_static &= is_static;
            return;
        }
    if (!w->defs.n) VEC_PUSH(&r->defined, w);
    VEC_PUSH(&w->defs, d);
}

/* the macros of a file, and whether it includes a source; an #define inside a comment counts too, which does no harm */
static void find_macros(Reader *r, size_t file)
{
    File *f = &r->files[file];
    const char *p = f->text, *end = f->text + f->len;
    while ((p = memchr(p, '#', (size_t)(end - p)))) {
        Lexer lx = {++p, end, false, true};
        Tok t = lex(&lx);
        if (t.kind != T_ID) continue;
        if (is(&t, "define")) {
            Macro m = {0};
            Word *w;
            t = lex(&lx);
            if (t.kind != T_ID) continue;
            m.file = file;
            m.name = t.s;
            m.body = lx.p;
            m.call = lx.p < end && *lx.p == '(';
            w = make_word(r, t.s, t.len);
            VEC_PUSH(&w->macros, r->macros.n);
            VEC_PUSH(&r->macros, m);
            p = lx.p;
        } else if (is(&t, "include") && lex_header(&lx, &t)) {
            if (ends_with(t.s, t.len, ".c") || ends_with(t.s, t.len, ".cpp") || ends_with(t.s, t.len, ".inc"))
                f->includes_source = true;
        }
    }
}

/* ---- a macro's text ---- */

/* Reads a macro: its parameters, then the tokens of its text. */
static void read_macro(const Reader *r, const Macro *m, Toks *params, Toks *text)
{
    const File *f = &r->files[m->file];
    Lexer lx = {m->body, f->text + f->len, false, true};
    Tok t;
    params->n = text->n = 0;
    if (m->call) {
        lex(&lx);
        while ((t = lex(&lx)).kind != T_END && t.kind != T_EOL && !is(&t, ")")) {
            if (t.kind == T_ID) VEC_PUSH(params, t);
            else if (is(&t, "...")) {
                static const char VA[] = "__VA_ARGS__";
                t.s = VA;
                t.len = sizeof VA - 1;
                VEC_PUSH(params, t);
            }
        }
        if (t.kind == T_END || t.kind == T_EOL) return;
    }
    while ((t = lex(&lx)).kind != T_END && t.kind != T_EOL) VEC_PUSH(text, t);
}

static size_t param_no(const Toks *params, const Tok *t)
{
    for (size_t i = 0; i < params->n; i++)
        if (t->kind == T_ID && params->v[i].len == t->len && memcmp(params->v[i].s, t->s, t->len) == 0) return i;
    return SIZE_MAX;
}

/* '*' in the pattern is any text */
static bool fits(const char *pat, const char *pat_end, const char *s, const char *end)
{
    for (; pat < pat_end; pat++, s++) {
        if (*pat == '*') {
            for (const char *q = s; q <= end; q++)
                if (fits(pat + 1, pat_end, q, end)) return true;
            return false;
        }
        if (s >= end || *s != *pat) return false;
    }
    return s == end;
}

/* The next name in a macro's text from *at: a plain name, or one pasted with ##, where a parameter is '*'. False at the end. */
static bool next_name(const Toks *params, const Toks *text, size_t *at, StrBuf *pat)
{
    size_t i = *at;
    sb_clear(pat);
    for (; i < text->n; i++) {
        bool pasted = i + 1 < text->n && is(&text->v[i + 1], "##");
        if (text->v[i].kind != T_ID && !pasted) continue;
        if (!pasted && param_no(params, &text->v[i]) != SIZE_MAX) continue;
        for (;; i += 2) {
            if (param_no(params, &text->v[i]) != SIZE_MAX) sb_putc(pat, '*');
            else sb_putn(pat, text->v[i].s, text->v[i].len);
            if (i + 2 >= text->n || !is(&text->v[i + 1], "##")) break;
        }
        *at = i + 1;
        return true;
    }
    return false;
}

/* Marks the macros that can lead to a name of the characters' files, through other macros too. */
static void mark_live(Reader *r)
{
    Toks params = {0}, text = {0};
    StrBuf pat;
    bool more = true;
    sb_init(&pat);
    while (more) {
        more = false;
        for (size_t i = 0; i < r->macros.n; i++) {
            Macro *m = &r->macros.v[i];
            size_t at = 0;
            if (m->live) continue;
            read_macro(r, m, &params, &text);
            for (size_t k = 0; k + 1 < text.n; k++) /* a list that calls its parameter: `X( a ) X( b )` */
                m->live |= is(&text.v[k + 1], "(") && param_no(&params, &text.v[k]) != SIZE_MAX;
            while (!m->live && next_name(&params, &text, &at, &pat)) {
                const char *s = pat.s;
                uint32_t n = (uint32_t)pat.len;
                drop_wrap(&s, &n);
                if (!memchr(s, '*', n)) {
                    const Word *w = find_word(r, s, n);
                    if (!w) continue;
                    m->live = w->defs.n > 0;
                    for (size_t k = 0; k < w->macros.n; k++) m->live |= r->macros.v[w->macros.v[k]].live;
                    continue;
                }
                for (size_t k = 0; !m->live && k < r->defined.n; k++)
                    m->live = fits(s, s + n, r->defined.v[k]->s, r->defined.v[k]->s + r->defined.v[k]->len);
                for (size_t k = 0; !m->live && k < r->macros.n; k++) {
                    Lexer lx = {r->macros.v[k].name, r->macros.v[k].body, false, true};
                    Tok t = lex(&lx);
                    m->live = r->macros.v[k].live && fits(s, s + n, t.s, t.s + t.len);
                }
            }
            more |= m->live;
        }
    }
    sb_free(&pat);
    VEC_FREE(&params);
    VEC_FREE(&text);
}

/* ---- reading a file ---- */

typedef enum { G_BODY, G_INIT, G_TYPE } Group; /* what the outermost brace opened */

typedef struct {
    int depth, paren, linkage;
    bool init;
    Group group;
} State;

typedef struct {
    Reader *r;
    size_t file;
    bool defs;  /* look for definitions; else for the names of others */
    bool loose; /* the braces do not add up: every name counts */
    Lexer lx;
    Toks back; /* tokens to read before the lexer's, the last one first */
    State st;  /* depth: braces; paren: at file scope; linkage: extern "C" { ; init: after the = of a definition */
    VEC(State) ifs;
    Toks stmt;   /* the statement at file scope so far, without what follows a = */
    size_t part; /* where its last declarator starts */
    bool cond;   /* an #if, #else or #endif stands inside it */
    bool skip;   /* inside a local extern declaration */
    bool broken;
    Tok caller, prev;
    size_t pos;
    Toks item; /* in a listed file: every token of the statement or function, from number item_pos */
    size_t item_pos;
} Scan;

static const char *const TYPE_WORDS[] = {
    "const",    "volatile", "static", "extern", "register", "inline", "__inline", "__inline__", "signed",   "unsigned", "int",
    "char",     "short",    "long",   "float",  "double",   "void",   "struct",   "union",      "enum",     "restrict", "__restrict",
    "_Thread_local", "__thread", "typedef", "_Bool", "__extension__"};
static const char *const GROUP_WORDS[] = {"__attribute__", "__declspec", "_Alignas", "asm", "__asm__", "__asm", "typeof", "__typeof__"};
static const char *const TAG_WORDS[] = {"struct", "union", "enum"};

static bool in_paren(const Tok *t)
{
    return is(t, "(") || is(t, "[");
}

/* the index after the group that opens at i */
static size_t after_group(const Tok *t, size_t n, size_t i)
{
    int level = 0;
    for (; i < n; i++) {
        if (in_paren(&t[i])) level++;
        else if ((is(&t[i], ")") || is(&t[i], "]")) && --level <= 0) return i + 1;
    }
    return n;
}

static bool has_word(const Toks *stmt, const char *word)
{
    for (size_t i = 0; i < stmt->n;) {
        if (in_paren(&stmt->v[i])) i = after_group(stmt->v, stmt->n, i);
        else if (is(&stmt->v[i++], word)) return true;
    }
    return false;
}

/* The name that the declarator t[0..n) declares; false when there is none (`struct x { ... }`). *function: it is one, or a
 * prototype of one. *typed: something stands before it. */
static bool declared_name(const Tok *t, size_t n, Tok *name, bool *function, bool *typed)
{
    bool found = false;
    *function = *typed = false;
    for (size_t i = 0; i < n;) {
        if (t[i].kind == T_ID && is_one(&t[i], GROUP_WORDS, N(GROUP_WORDS))) {
            i = i + 1 < n && in_paren(&t[i + 1]) ? after_group(t, n, i + 1) : i + 1;
        } else if (t[i].kind == T_ID && is_one(&t[i], TAG_WORDS, N(TAG_WORDS))) {
            *typed = true;
            i++;
            if (i < n && t[i].kind == T_ID) i++;
        } else if (t[i].kind == T_ID && is_one(&t[i], TYPE_WORDS, N(TYPE_WORDS))) {
            *typed = true;
            i++;
        } else if (t[i].kind == T_ID) {
            *typed |= found;
            *name = t[i++];
            found = true;
        } else if (is(&t[i], "(")) {
            size_t k = i + 1;
            while (k < n && is(&t[k], "(")) k++;
            if (k < n && is(&t[k], "*")) { /* `( *name[] )( ... )`; what came before is the type */
                while (k < n && (is(&t[k], "*") || is(&t[k], "(") || is_one(&t[k], TYPE_WORDS, N(TYPE_WORDS)))) k++;
                if (k >= n || t[k].kind != T_ID) return false;
                *name = t[k];
                *typed = true;
                *function = k + 1 < n && is(&t[k + 1], "(");
                return true;
            }
            *function = found;
            return found;
        } else if (is(&t[i], "[") || is(&t[i], ":")) {
            return found;
        } else {
            *typed = true; /* a '*', the marker of a struct's body */
            i++;
        }
    }
    return found;
}

static void add_ref(Scan *s, const Word *w)
{
    File *f = &s->r->files[s->file];
    Word *word = (Word *)w;
    if (!f->listed && word->ref_file == s->file + 1) return;
    word->ref_file = s->file + 1;
    for (size_t i = 0; i < w->defs.n; i++) {
        Ref ref = {0};
        if (w->defs.v[i].is_static || w->defs.v[i].file == s->file) continue;
        ref.to = w->defs.v[i].file;
        ref.word = w;
        ref.caller = s->caller.s;
        ref.caller_len = s->caller.len;
        ref.pos = s->pos;
        VEC_PUSH(&f->refs, ref);
    }
}

/* A token where code or data stands: a name, or a text that holds one (assembly, a look-up by name). */
static void note(Scan *s, const Tok *t)
{
    if (s->defs) return;
    if (t->kind == T_ID) {
        const Word *w = word_of(s->r, t);
        if (w && w->defs.n) add_ref(s, w);
    } else if (t->kind == T_STR) {
        for (const char *p = t->s, *end = t->s + t->len; p < end;) {
            const char *q = p;
            while (q < end && id_char((unsigned char)*q)) q++;
            if (q > p) {
                const Word *w = find_word(s->r, p, (uint32_t)(q - p));
                if (w && w->defs.n) add_ref(s, w);
                if (*p == '_' && q - p > 1 && (w = find_word(s->r, p + 1, (uint32_t)(q - p - 1))) && w->defs.n)
                    add_ref(s, w); /* assembly writes a C name with an underscore */
            }
            p = q + (q == p);
        }
    }
}

/* ---- macros where they are used ---- */

/* The macros that a name stands for here: this file's, or else those of the headers and of the sources that include others. */
static size_t macros_here(const Scan *s, const Word *w, const Macro **out, size_t max)
{
    size_t n = 0;
    bool own = w->here_file == s->file + 1;
    size_t count = own ? w->here.n : w->macros.n;
    for (size_t i = 0; i < count && n < max; i++) {
        const Macro *m = &s->r->macros.v[own ? w->here.v[i] : w->macros.v[i]];
        const File *f = &s->r->files[m->file];
        if (m->live && (own || f->header || f->includes_source)) out[n++] = m;
    }
    return n;
}

/* Counts every name that a macro could lead to, for a use that cannot be followed. */
static void note_all_of(Scan *s, const Macro *m, int nested)
{
    Toks params = {0}, text = {0};
    StrBuf pat;
    size_t at = 0;
    sb_init(&pat);
    read_macro(s->r, m, &params, &text);
    while (next_name(&params, &text, &at, &pat)) {
        const char *p = pat.s;
        uint32_t n = (uint32_t)pat.len;
        drop_wrap(&p, &n);
        if (memchr(p, '*', n)) {
            for (size_t i = 0; i < s->r->defined.n; i++)
                if (fits(p, p + n, s->r->defined.v[i]->s, s->r->defined.v[i]->s + s->r->defined.v[i]->len))
                    add_ref(s, s->r->defined.v[i]);
        } else {
            const Word *w = find_word(s->r, p, n);
            if (w && w->defs.n) add_ref(s, w);
            for (size_t i = 0; w && nested < MAX_NESTED && i < w->macros.n; i++)
                if (s->r->macros.v[w->macros.v[i]].live) note_all_of(s, &s->r->macros.v[w->macros.v[i]], nested + 1);
        }
    }
    sb_free(&pat);
    VEC_FREE(&params);
    VEC_FREE(&text);
}

static Tok next_tok(Scan *s)
{
    return s->back.n ? s->back.v[--s->back.n] : lex(&s->lx);
}

static void give_back(Scan *s, const Toks *t)
{
    for (size_t i = t->n; i > 0; i--) VEC_PUSH(&s->back, t->v[i - 1]);
}

/* The arguments of a call, whose '(' is already in *all: *all gets every token, *ends the index after each argument.
 * False when the ')' does not come. */
static bool read_args(Scan *s, Toks *all, size_t **ends, size_t *n)
{
    VEC(size_t) e = {0};
    int level = 1;
    bool ok = false;
    while (!ok) {
        Tok t = next_tok(s);
        if (t.kind == T_END || t.kind == T_EOL || t.kind == T_HASH) {
            VEC_PUSH(&s->back, t);
            break;
        }
        if (is(&t, "(")) level++;
        else if (is(&t, ")")) ok = --level == 0;
        if (ok || (level == 1 && is(&t, ","))) VEC_PUSH(&e, all->n);
        VEC_PUSH(all, t);
    }
    *ends = e.v;
    *n = e.n;
    return ok;
}

/* The text of m with the arguments put in, added to out. */
static void put_in(Scan *s, const Macro *m, const Toks *all, const size_t *ends, size_t nargs, uint8_t nested, Toks *out)
{
    Toks params = {0}, text = {0};
    bool paste = false;
    read_macro(s->r, m, &params, &text);
    for (size_t i = 0; i < text.n; i++) {
        Tok t = text.v[i];
        size_t no = param_no(&params, &t), from, to, first = out->n;
        bool quote = m->call && is(&t, "#") && i + 1 < text.n && param_no(&params, &text.v[i + 1]) != SIZE_MAX;
        if (is(&t, "##")) {
            paste = out->n > 0;
            continue;
        }
        if (quote) no = param_no(&params, &text.v[++i]);
        if (no != SIZE_MAX && no < nargs) {
            from = no ? ends[no - 1] + 1 : 1;
            to = no + 1 == params.n ? ends[nargs - 1] : ends[no]; /* the last one takes what is left */
            for (; from < to; from++) {
                t = all->v[from];
                if (quote) t.kind = T_STR;
                VEC_PUSH(out, t);
            }
        } else if (no == SIZE_MAX) {
            t.nested = nested;
            VEC_PUSH(out, t);
        }
        if (paste && out->n > first && out->v[first - 1].kind != T_STR) {
            Tok *a = &out->v[first - 1];
            const Tok *b = &out->v[first];
            char *made = util_xmalloc((size_t)a->len + b->len + 1);
            memcpy(made, a->s, a->len);
            memcpy(made + a->len, b->s, b->len);
            made[a->len + b->len] = '\0';
            a->s = made;
            a->len += b->len;
            VEC_PUSH(&s->r->made, made);
            memmove(&out->v[first], &out->v[first + 1], (out->n - first - 1) * sizeof *out->v);
            out->n--;
        }
        paste = false;
    }
    VEC_FREE(&params);
    VEC_FREE(&text);
}

/* The next token, with the macros that lead to a name of the characters' files expanded. */
static Tok next(Scan *s)
{
    for (;;) {
        Tok t = next_tok(s), open;
        const Macro *m[8];
        const Word *w;
        size_t n, nargs = 0, *ends = NULL;
        bool call = false, ok = true;
        Toks all = {0}, out = {0};
        if (t.kind != T_ID || s->defs || s->lx.line || !(w = word_of(s->r, &t)) || !(n = macros_here(s, w, m, N(m)))) return t;
        for (size_t i = 0; i < n; i++) call |= m[i]->call;
        if (call) {
            open = next_tok(s);
            if (is(&open, "(")) {
                VEC_PUSH(&all, open);
                ok = read_args(s, &all, &ends, &nargs);
            } else {
                VEC_PUSH(&s->back, open);
                ok = false;
            }
        }
        if (n == N(m) || t.nested >= MAX_NESTED) ok = false;
        for (size_t i = 0; i < n; i++) {
            if (!ok) note_all_of(s, m[i], 0);
            else put_in(s, m[i], &all, ends, nargs, (uint8_t)(t.nested + 1), &out);
        }
        if (!ok) out.n = 0;
        if (!ok || !call)
            for (size_t i = 0; i < all.n; i++) VEC_PUSH(&out, all.v[i]);
        give_back(s, &out);
        free(ends);
        VEC_FREE(&all);
        VEC_FREE(&out);
    }
}

/* ---- the statements of a file ---- */

/* Adds an edge to the file that an #include names, by its last part alone. */
static void note_include(Scan *s)
{
    Reader *r = s->r;
    File *f = &r->files[s->file];
    Tok t = {0};
    char name[260];
    size_t n = 0;
    SmapVal v = {0};
    if (s->defs) return;
    if (!lex_header(&s->lx, &t)) { /* a macro names it: any file may be meant */
        for (size_t i = 0; i < r->nfiles; i++) {
            Ref ref = {0};
            ref.to = i;
            if (r->files[i].family >= 0 && i != s->file) VEC_PUSH(&f->refs, ref);
        }
        return;
    }
    for (uint32_t i = 0; i < t.len && n < sizeof name - 1; i++) {
        char c = t.s[i];
        if (c == '/' || c == '\\') n = 0;
        else name[n++] = c >= 'A' && c <= 'Z' ? (char)(c + 32) : c;
    }
    name[n] = '\0';
    if (!smap_get(&r->names, name, &v)) return;
    for (size_t i = (size_t)v.i; i; i = r->files[i - 1].next_name) {
        Ref ref = {0};
        ref.to = i - 1;
        if (i - 1 != s->file) VEC_PUSH(&f->refs, ref);
    }
}

/* s->lx is after the # of a preprocessor line: reads the line. */
static void read_directive(Scan *s)
{
    Tok t = lex(&s->lx), name;
    if (t.kind == T_ID && (is(&t, "define") || is(&t, "undef"))) {
        Word *w;
        name = lex(&s->lx);
        w = name.kind == T_ID ? find_word(s->r, name.s, name.len) : NULL;
        if (w && !s->defs) {
            if (w->here_file != s->file + 1 || is(&t, "undef")) w->here.n = 0;
            w->here_file = s->file + 1;
            for (size_t i = 0; i < w->macros.n; i++)
                if (s->r->macros.v[w->macros.v[i]].name == name.s) VEC_PUSH(&w->here, w->macros.v[i]);
        }
    } else if (t.kind == T_ID && (is(&t, "include") || is(&t, "include_next") || is(&t, "import"))) {
        note_include(s);
    } else if (t.kind == T_ID && is(&t, "pragma")) {
        while (s->lx.line && (t = lex(&s->lx)).kind != T_END) note(s, &t);
    } else if (t.kind == T_ID && (is(&t, "if") || is(&t, "ifdef") || is(&t, "ifndef"))) {
        VEC_PUSH(&s->ifs, s->st);
        s->cond |= s->stmt.n > 0;
    } else if (t.kind == T_ID && (is(&t, "else") || is(&t, "elif"))) {
        if (s->ifs.n) s->st = s->ifs.v[s->ifs.n - 1];
        s->cond |= s->stmt.n > 0;
    } else if (t.kind == T_ID && is(&t, "endif")) {
        if (s->ifs.n) s->ifs.n--;
        s->cond |= s->stmt.n > 0;
    }
    while (s->lx.line && lex(&s->lx).kind != T_END) continue;
}

static bool same_toks(const Tok *a, const Toks *b)
{
    for (size_t i = 0; i < b->n; i++)
        if (a[i].len != b->v[i].len || memcmp(a[i].s, b->v[i].s, a[i].len) != 0) return false;
    return true;
}

/* The end of a function or statement of a listed file: looks in it for the guards of the lines that name it. */
static void end_item(Scan *s)
{
    const File *f = &s->r->files[s->file];
    for (size_t i = 0; f->listed && !s->defs && i < s->r->lines.n; i++) {
        Line *l = &s->r->lines.v[i];
        if (l->guard_found || strcmp(l->path, f->path) != 0 || !is(&s->caller, l->guard_in)) continue;
        for (size_t k = 0; k + l->guard.n <= s->item.n && !l->guard_found; k++) {
            l->guard_found = same_toks(&s->item.v[k], &l->guard);
            l->guard_pos = s->item_pos + k;
        }
    }
    s->item.n = 0;
}

static void end_stmt(Scan *s)
{
    end_item(s);
    s->stmt.n = s->part = 0;
    s->cond = s->st.init = false;
    s->st.paren = 0;
    s->caller = (Tok){0};
}

static void unread(Scan *s, const char *why)
{
    File *f = &s->r->files[s->file];
    if (s->defs && !f->unread) f->unread = why;
}

/* The declarator at the end of the statement so far. body: a function's body follows; init: an initial value. */
static void end_part(Scan *s, bool body, bool init)
{
    static const char *const NONE[] = {"_Static_assert", "static_assert"};
    const Tok *t = s->stmt.v + s->part;
    size_t n = s->stmt.n - s->part;
    Tok name = {0};
    bool function, typed, found, is_static = has_word(&s->stmt, "static") && !s->cond;
    s->part = s->stmt.n;
    if (!n || has_word(&s->stmt, "typedef")) return;
    if (t == s->stmt.v && is_one(&t[0], NONE, N(NONE))) return;
    found = declared_name(t, n, &name, &function, &typed);
    if (found) s->caller = name;
    if (t == s->stmt.v) { /* a call at file scope: a macro, which can stand for anything */
        size_t i = 0;
        while (i + 2 < n && t[i].kind == T_ID && !is_one(&t[i], TYPE_WORDS, N(TYPE_WORDS)) &&
               !is_one(&t[i], GROUP_WORDS, N(GROUP_WORDS)) && is(&t[i + 1], "(") && !is(&t[i + 2], "*")) {
            size_t to = after_group(t, n, i + 1);
            unread(s, "a macro stands at file scope");
            for (; i < to; i++) note(s, &t[i]);
        }
        if (i) typed = true;
    }
    if (!s->defs) return;
    if (!found) {
        if (body || init) unread(s, "a definition has no name that can be read");
        return;
    }
    if (!typed && s->part == n) unread(s, "a definition has no type");
    if (has_word(&s->stmt, "extern") && !init && !body) return;
    if (function && !body) return;
    add_def(s->r, s->file, &name, is_static);
    if (!body) return;
    for (size_t i = 0; i + 1 < n;) { /* the heads of an #if and its #else stand in one statement */
        if (t[i].kind == T_ID && is(&t[i + 1], "(") && !is_one(&t[i], TYPE_WORDS, N(TYPE_WORDS)) &&
            !is_one(&t[i], GROUP_WORDS, N(GROUP_WORDS)))
            add_def(s->r, s->file, &t[i], is_static);
        i = in_paren(&t[i]) ? after_group(t, n, i) : i + 1;
    }
}

/* A token at file scope, outside braces. */
static void outer_tok(Scan *s, const Tok *t)
{
    bool open = is(t, "{");
    if (open && s->st.paren > 0) { /* a statement or a struct inside parentheses */
        s->st.group = G_INIT;
        s->st.depth = 1;
    } else if (open && s->st.init) {
        s->st.group = G_INIT;
        s->st.depth = 1;
    } else if (open && s->stmt.n > 1 && s->prev.kind == T_STR && is(&s->stmt.v[s->stmt.n - 2], "extern")) {
        s->st.linkage++;
        end_stmt(s);
    } else if (open && !is(&s->prev, ")") && (has_word(&s->stmt, "struct") || has_word(&s->stmt, "union") || has_word(&s->stmt, "enum"))) {
        s->st.group = G_TYPE;
        s->st.depth = 1;
    } else if (open) {
        if (!s->stmt.n) unread(s, "a definition has no name that can be read");
        end_part(s, true, false);
        s->st.group = G_BODY;
        s->st.depth = 1;
    } else if (is(t, "}")) {
        if (s->st.linkage) s->st.linkage--;
        else s->broken = true;
        end_stmt(s);
    } else if (is(t, ";") && !s->st.paren) {
        if (!s->st.init) end_part(s, false, false);
        end_stmt(s);
    } else {
        if (in_paren(t)) s->st.paren++;
        else if ((is(t, ")") || is(t, "]")) && --s->st.paren < 0) {
            s->broken = true;
            s->st.paren = 0;
        }
        if (!s->st.paren && is(t, "=")) {
            end_part(s, false, true);
            s->st.init = true;
        } else if (!s->st.paren && is(t, ",")) {
            if (!s->st.init) end_part(s, false, false);
            s->st.init = false;
            s->part = s->stmt.n;
        } else if (s->st.init) {
            note(s, t);
        } else {
            VEC_PUSH(&s->stmt, *t);
            if (t->kind == T_STR) note(s, t);
        }
    }
}

/* A token inside braces. */
static void inner_tok(Scan *s, const Tok *t)
{
    if (t->kind == T_NUM || (t->kind == T_PUNCT && t->s[0] == ',')) return; /* long tables */
    if (is(t, "{")) {
        s->st.depth++;
        s->skip = false;
    } else if (is(t, "}")) {
        s->skip = false;
        if (--s->st.depth) return;
        if (s->st.group == G_BODY) {
            end_stmt(s);
        } else if (s->st.group == G_TYPE) {
            static const Tok MARK = {"", 0, T_GROUP, 0};
            VEC_PUSH(&s->stmt, MARK);
        }
    } else if (is(t, ";") || is(t, "=")) {
        s->skip = false;
    } else if (is(t, "extern") && t->kind == T_ID) {
        s->skip = true; /* a declaration runs nothing, but a text in it can rename what it declares */
    } else if ((!s->skip || t->kind == T_STR) && !is(&s->prev, ".") && !is(&s->prev, "->")) {
        note(s, t);
    }
}

static void scan(Reader *r, size_t file, bool defs, bool loose)
{
    File *f = &r->files[file];
    Scan s = {0};
    s.r = r;
    s.file = file;
    s.defs = defs;
    s.loose = loose;
    s.lx = (Lexer){f->text, f->text + f->len, true, false};
    for (;;) {
        Tok t = next(&s);
        if (t.kind == T_END) break;
        if (t.kind == T_HASH) {
            read_directive(&s);
            continue;
        }
        s.pos++;
        if (f->listed && !defs) {
            if (!s.item.n) s.item_pos = s.pos;
            VEC_PUSH(&s.item, t);
        }
        if (loose) note(&s, &t);
        else if (s.st.depth) inner_tok(&s, &t);
        else outer_tok(&s, &t);
        s.prev = t;
    }
    if (s.st.depth || s.st.paren || s.st.linkage || s.stmt.n) s.broken = true;
    VEC_FREE(&s.back);
    VEC_FREE(&s.ifs);
    VEC_FREE(&s.stmt);
    VEC_FREE(&s.item);
    if (!s.broken || loose) return;
    if (defs) {
        f->unread = "its braces do not add up";
        return;
    }
    for (size_t i = 0; i < r->defined.n; i++) r->defined.v[i]->ref_file = 0;
    scan(r, file, false, true);
}

/* ---- the port's edits ---- */

static bool defines(const Word *w, size_t file)
{
    for (size_t i = 0; i < w->defs.n; i++)
        if (w->defs.v[i].file == file) return true;
    return false;
}

static size_t count_name(const Reader *r, const char *s, size_t n, const Word *w)
{
    Lexer lx = {s, s + n, false, false};
    size_t count = 0;
    for (Tok t; (t = lex(&lx)).kind != T_END;) count += t.kind == T_ID && word_of(r, &t) == w;
    return count;
}

/* The names in a cell of a table that the cell old lacks, as refs of the module (a file, plus one), or of the table
 * itself when the row is not one of a known module. SH4(name) is the number of an address and runs nothing. */
static void note_cell(Reader *r, size_t table, size_t module, const char *cell, size_t n, const char *old, size_t nold,
                      const char *caller, size_t ncaller)
{
    size_t from = module ? module - 1 : table;
    Lexer lx = {cell, cell + n, false, false};
    for (Tok t; (t = lex(&lx)).kind != T_END;) {
        const Word *w;
        if (t.kind != T_ID) continue;
        if (is(&t, "SH4")) {
            while ((t = lex(&lx)).kind != T_END && !is(&t, ")")) continue;
            continue;
        }
        w = word_of(r, &t);
        if (!w || !w->defs.n || defines(w, from) || (old && count_name(r, cell, n, w) <= count_name(r, old, nold, w))) continue;
        for (size_t i = 0; i < w->defs.n; i++) {
            Ref ref = {0};
            ref.to = w->defs.v[i].file;
            ref.word = w;
            ref.caller = caller;
            ref.caller_len = (uint32_t)ncaller;
            ref.edit = r->files[table].path;
            VEC_PUSH(&r->files[from].refs, ref);
        }
    }
}

static void read_edits(Reader *r, size_t table)
{
    const char *p = r->files[table].text, *end = p + r->files[table].len;
    while (p < end) {
        const char *eol = memchr(p, '\n', (size_t)(end - p)), *cell[5];
        size_t len[5], n = 0;
        char stem[64];
        SmapVal v = {0};
        if (!eol) eol = end;
        for (const char *q = p; q <= eol && n < N(cell); n++) {
            const char *tab = memchr(q, '\t', (size_t)(eol - q));
            if (!tab) tab = eol;
            cell[n] = q;
            len[n] = (size_t)(tab - q);
            q = tab + 1;
        }
        if (len[0] < sizeof stem) {
            memcpy(stem, cell[0], len[0]);
            stem[len[0]] = '\0';
            smap_get(&r->stems, stem, &v);
        }
        if (!v.i) note_cell(r, table, 0, p, (size_t)(eol - p), NULL, 0, "", 0);
        for (size_t f = (size_t)v.i; f; f = r->files[f - 1].next_stem) {
            if (n >= 4) note_cell(r, table, f, cell[3], len[3], cell[2], len[2], cell[1], len[1]);
            else if (n > 1) note_cell(r, table, f, cell[1], (size_t)(eol - cell[1]), NULL, 0, "", 0);
        }
        p = eol + 1;
    }
}

/* ---- the listed calls ---- */

static char *failed(const Line *l, const char *what, const char *more)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s:%d: %s%s", CHAR_REACH_CALLS, l->no, what, more);
    return sb_take(&sb);
}

/* Reads "05 1c" or "XX". False for anything else. */
static bool read_chars(const char *s, Line *l)
{
    if (l->every) return strcmp(s, "XX") == 0;
    for (;; s += 3) {
        char name[] = "src/plsXX_";
        int id;
        if (!s[0] || !s[1]) return false;
        name[7] = s[0];
        name[8] = s[1];
        id = char_reach_family(name);
        if (id < 0) return false;
        l->chars[id] = true;
        if (!s[2]) return true;
        if (s[2] != ' ') return false;
    }
}

/* Reads the list from text, which the caller keeps: cut into its fields here. */
static bool read_lines(Reader *r, char *text, char **err)
{
    int no = 0;
    for (char *p = text, *eol; *p; p = eol) {
        char *cell[5], *q = p;
        size_t n = 0;
        Line l = {0};
        Lexer lx;
        eol = p + strcspn(p, "\n");
        if (*eol) *eol++ = '\0';
        p[strcspn(p, "\r")] = '\0';
        l.no = ++no;
        if (!*p || *p == '#') continue;
        while (n < N(cell) && *q) {
            cell[n++] = q;
            q += strcspn(q, "\t");
            while (*q == '\t') *q++ = '\0';
        }
        if (n < N(cell) || *q) {
            *err = failed(&l, "not five fields with tabs between them: file, function, call, characters, guard", "");
            return false;
        }
        l.path = cell[0];
        l.caller = l.guard_in = cell[1];
        l.callee = cell[2];
        l.guard_text = cell[4];
        l.every = strstr(l.callee, "XX") != NULL;
        l.before_call = *l.guard_text != '@';
        if (!read_chars(cell[3], &l)) {
            *err = failed(&l, "the characters are ids with a blank between them, or XX when the call has XX: ", cell[3]);
            return false;
        }
        if (!l.before_call) { /* @function text */
            l.guard_in = ++l.guard_text;
            l.guard_text += strcspn(l.guard_text, " ");
            if (*l.guard_text) *l.guard_text++ = '\0';
        }
        lx = (Lexer){l.guard_text, l.guard_text + strlen(l.guard_text), false, false};
        for (Tok t; (t = lex(&lx)).kind != T_END;) VEC_PUSH(&l.guard, t);
        VEC_PUSH(&r->lines, l);
        if (!l.guard.n) {
            *err = failed(&l, "no guard", "");
            return false;
        }
        for (size_t i = 0; i < r->nfiles; i++) r->files[i].listed |= strcmp(r->files[i].path, l.path) == 0;
    }
    return true;
}

/* Whether the line lists a call of w, which the characters' file to defines. */
static bool lists(const Line *l, const Word *w, int family)
{
    const char *at = strstr(l->callee, "XX");
    char name[128];
    if (strlen(l->callee) != w->len || w->len >= sizeof name) return false;
    strcpy(name, l->callee);
    if (at) {
        char id[3];
        snprintf(id, sizeof id, "%02x", (unsigned)family & 0xff);
        memcpy(name + (at - l->callee), id, 2);
    }
    return memcmp(name, w->s, w->len) == 0;
}

/* Finds the line of each call: one line for each time the function has it. */
static bool match_lines(Reader *r, char **err)
{
    for (size_t f = 0; f < r->nfiles; f++) {
        File *file = &r->files[f];
        for (size_t i = 0; file->listed && i < file->refs.n; i++) {
            Ref *ref = &file->refs.v[i];
            int family = r->files[ref->to].family;
            size_t earlier = 0;
            if (!ref->word || ref->edit) continue;
            for (size_t k = 0; k < i; k++) {
                const Ref *o = &file->refs.v[k];
                earlier += o->word == ref->word && !o->edit && o->to == ref->to && o->caller_len == ref->caller_len &&
                           memcmp(o->caller, ref->caller, o->caller_len) == 0;
            }
            for (size_t k = 0; k < r->lines.n; k++) {
                Line *l = &r->lines.v[k];
                if (strcmp(l->path, file->path) != 0 || strlen(l->caller) != ref->caller_len ||
                    memcmp(l->caller, ref->caller, ref->caller_len) != 0 || !lists(l, ref->word, family) || earlier-- > 0)
                    continue;
                l->hits++;
                if (!l->guard_found || (l->before_call && l->guard_pos > ref->pos)) {
                    *err = failed(l, "its guard no longer stands there; read the call again: ", l->guard_text);
                    return false;
                }
                if (!l->every && !l->chars[family]) {
                    *err = failed(l, "its characters lack the one whose file has ", l->callee);
                    return false;
                }
                ref->excused = true;
                for (int c = 0; c < CHAR_REACH_CHARS; c++) r->reach[c][family] |= l->chars[c];
                break;
            }
        }
    }
    for (size_t i = 0; i < r->lines.n; i++)
        if (!r->lines.v[i].hits) {
            *err = failed(&r->lines.v[i], "this call is no longer in the sources the game reads; take the line out: ",
                          r->lines.v[i].callee);
            return false;
        }
    return true;
}

/* ---- the answer ---- */

typedef struct {
    char *path, *why; /* why: NULL when it is not shared */
} Own;

struct CharReach {
    VEC(Own) own; /* the characters' files, in the order of the build's list */
    StrMap index; /* path -> its place in own */
    bool reach[CHAR_REACH_CHARS][CHAR_REACH_CHARS];
};

/* Marks every character's file that shared code reaches, and notes which characters the others use. */
static void spread(Reader *r)
{
    VEC(size_t) todo = {0};
    for (size_t i = 0; i < r->nfiles; i++) {
        File *f = &r->files[i];
        if (f->family >= 0 && f->unread) f->why = util_xstrdup(f->unread);
        f->shared = f->family < 0 || f->unread;
        if (f->shared) VEC_PUSH(&todo, i);
    }
    for (size_t at = 0; at < todo.n; at++) {
        const File *f = &r->files[todo.v[at]];
        for (size_t i = 0; i < f->refs.n; i++) {
            const Ref *ref = &f->refs.v[i];
            File *to = &r->files[ref->to];
            StrBuf sb;
            if (to->shared || ref->excused) continue;
            sb_init(&sb);
            if (!ref->word) sb_printf(&sb, "%s includes it", f->path);
            else {
                sb_printf(&sb, "%s: ", f->path);
                sb_putn(&sb, ref->caller, ref->caller_len);
                sb_puts(&sb, ref->caller_len ? " names " : "names ");
                sb_putn(&sb, ref->word->s, ref->word->len);
                if (ref->edit) sb_printf(&sb, " (by %s)", ref->edit);
            }
            to->why = sb_take(&sb);
            to->shared = true;
            VEC_PUSH(&todo, ref->to);
        }
    }
    VEC_FREE(&todo);
    for (size_t i = 0; i < r->nfiles; i++) {
        const File *f = &r->files[i];
        for (size_t k = 0; !f->shared && k < f->refs.n; k++) {
            const File *to = &r->files[f->refs.v[k].to];
            if (!to->shared) r->reach[f->family][to->family] = true;
        }
    }
    for (int c = 0; c < CHAR_REACH_CHARS; c++) r->reach[c][c] = true;
    for (int via = 0; via < CHAR_REACH_CHARS; via++)
        for (int a = 0; a < CHAR_REACH_CHARS; a++)
            for (int b = 0; r->reach[a][via] && b < CHAR_REACH_CHARS; b++) r->reach[a][b] |= r->reach[via][b];
}

/* The file's text, with the lines that end in a backslash joined; NULL when it cannot be read. */
static char *read_source(const char *root, const char *path, size_t *len)
{
    char *full = util_path_join(root, path), *buf = NULL;
    int n = MultiByteToWideChar(CP_UTF8, 0, full, -1, NULL, 0);
    wchar_t *w = util_xmalloc((size_t)(n + 1) * sizeof *w);
    HANDLE h;
    LARGE_INTEGER size;
    DWORD got = 0;
    w[0] = 0;
    MultiByteToWideChar(CP_UTF8, 0, full, -1, w, n);
    h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    free(full);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &size) && size.QuadPart < 0x40000000) {
        buf = util_xmalloc((size_t)size.QuadPart + 1);
        if (!ReadFile(h, buf, (DWORD)size.QuadPart, &got, NULL) || got != (DWORD)size.QuadPart) {
            free(buf);
            buf = NULL;
        }
    }
    CloseHandle(h);
    if (!buf) return NULL;
    buf[got] = '\0';
    *len = got;
    for (char *p = buf, *out = NULL, *end = buf + got;; ) {
        char *q = memchr(p, '\\', (size_t)(end - p)), *to = q ? q : end;
        if (out) {
            memmove(out, p, (size_t)(to - p));
            out += to - p;
        }
        if (!q) {
            if (out) {
                *out = '\0';
                *len = (size_t)(out - buf);
            }
            break;
        }
        p = q + 1;
        if (*p == '\n' || (*p == '\r' && p[1] == '\n')) {
            if (!out) out = q;
            p += *p == '\n' ? 1 : 2;
        } else if (out) {
            *out++ = '\\';
        }
    }
    return buf;
}

/* Links file i into the chain that map has for the text s[0..n), in lowercase. */
static void chain(StrMap *map, const char *s, size_t n, size_t i, size_t *next)
{
    char *key = util_xstrndup(s, n);
    SmapVal v = {0};
    for (char *p = key; *p; p++)
        if (*p >= 'A' && *p <= 'Z') *p += 32;
    smap_get(map, key, &v);
    *next = (size_t)v.i;
    smap_set(map, key, smap_val_i((int64_t)i + 1));
    free(key);
}

static bool open_files(Reader *r, const char *root, const BuildInputs *built, char **err)
{
    for (size_t i = 0; i < built->n; i++) {
        const char *path = built->v[i].path, *base = strrchr(path, '/');
        size_t n = strlen(path), tail = 0;
        File *f = &r->files[r->nfiles];
        base = base ? base + 1 : path;
        *f = (File){0};
        f->path = path;
        f->family = char_reach_family(path);
        for (size_t k = 0; k < N(SOURCES); k++)
            if (ends_with(path, n, SOURCES[k])) {
                f->code = true;
                f->header = k >= 2;
                tail = strlen(SOURCES[k]);
            }
        if (!f->code && !ends_with(path, n, ".tsv")) {
            if (f->family < 0) continue;
            f->unread = "it is neither a C source nor a header";
        }
        r->nfiles++;
        f->text = read_source(root, path, &f->len);
        if (!f->text) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s, which the game was built from, cannot be read", path);
            *err = sb_take(&sb);
            return false;
        }
        if (f->family >= 0) chain(&r->names, base, strlen(base), r->nfiles - 1, &f->next_name);
        if (f->code) chain(&r->stems, base, strlen(base) - tail, r->nfiles - 1, &f->next_stem);
    }
    return true;
}

CharReach *char_reach_new(const char *root, const BuildInputs *built, char **err)
{
    Reader r = {0};
    CharReach *out = NULL;
    size_t len = 0;
    char *list = read_source(root, CHAR_REACH_CALLS, &len);
    *err = NULL;
    r.files = util_xcalloc(built->n + 1, sizeof *r.files);
    r.nslots = 1 << 16;
    r.slots = util_xcalloc(r.nslots, sizeof *r.slots);
    smap_init(&r.names);
    smap_init(&r.stems);
    if (!open_files(&r, root, built, err) || (list && !read_lines(&r, list, err))) goto done;
    for (size_t i = 0; i < r.nfiles; i++) {
        if (r.files[i].code) find_macros(&r, i);
        if (r.files[i].code && r.files[i].family >= 0) scan(&r, i, true, false);
    }
    mark_live(&r);
    for (size_t i = 0; i < r.nfiles; i++) {
        if (r.files[i].code) scan(&r, i, false, false);
        else if (r.files[i].family < 0) read_edits(&r, i);
    }
    if (!match_lines(&r, err)) goto done;
    spread(&r);
    out = util_xcalloc(1, sizeof *out);
    smap_init(&out->index);
    memcpy(out->reach, r.reach, sizeof out->reach);
    for (size_t i = 0; i < r.nfiles; i++) {
        Own own = {util_xstrdup(r.files[i].path), r.files[i].why};
        if (r.files[i].family < 0) {
            free(own.path);
            continue;
        }
        r.files[i].why = NULL;
        smap_set(&out->index, own.path, smap_val_i((int64_t)out->own.n));
        VEC_PUSH(&out->own, own);
    }
done:
    for (size_t i = 0; i < built->n + 1; i++) {
        free(r.files[i].text);
        free(r.files[i].why);
        VEC_FREE(&r.files[i].refs);
    }
    for (size_t i = 0; i < r.nslots; i++) {
        if (!r.slots[i]) continue;
        VEC_FREE(&r.slots[i]->defs);
        VEC_FREE(&r.slots[i]->macros);
        VEC_FREE(&r.slots[i]->here);
        free(r.slots[i]);
    }
    for (size_t i = 0; i < r.lines.n; i++) VEC_FREE(&r.lines.v[i].guard);
    VEC_FREE(&r.lines);
    VEC_FREE(&r.macros);
    VEC_FREE(&r.defined);
    strlist_free(&r.made);
    smap_free(&r.names);
    smap_free(&r.stems);
    free(r.slots);
    free(r.files);
    free(list);
    return out;
}

bool char_reach_shared(const CharReach *r, const char *repo_path)
{
    SmapVal v;
    return !smap_get(&r->index, repo_path, &v) || r->own.v[v.i].why;
}

void char_reach_chars(const CharReach *r, int char_id, bool out[CHAR_REACH_CHARS])
{
    memset(out, 0, CHAR_REACH_CHARS * sizeof *out);
    if (char_id >= 0 && char_id < CHAR_REACH_CHARS) memcpy(out, r->reach[char_id], CHAR_REACH_CHARS * sizeof *out);
}

const char *char_reach_shared_file(const CharReach *r, size_t i, const char **why)
{
    for (size_t k = 0; k < r->own.n; k++)
        if (r->own.v[k].why && i-- == 0) {
            *why = r->own.v[k].why;
            return r->own.v[k].path;
        }
    return NULL;
}

/* A line for each character, '1' for each one whose files its files use; then one for each character's file: "1" when it is shared,
 * its path and why. */
char *char_reach_text(const CharReach *r)
{
    StrBuf sb;
    sb_init(&sb);
    for (int c = 0; c < CHAR_REACH_CHARS; c++) {
        for (int to = 0; to < CHAR_REACH_CHARS; to++) sb_putn(&sb, r->reach[c][to] ? "1" : "0", 1);
        sb_putn(&sb, "\n", 1);
    }
    for (size_t i = 0; i < r->own.n; i++) {
        const char *path = r->own.v[i].path, *why = r->own.v[i].why;
        if (strpbrk(path, "\t\r\n") || (why && strpbrk(why, "\t\r\n"))) {
            sb_free(&sb);
            return NULL;
        }
        sb_printf(&sb, "%c\t%s\t%s\n", why ? '1' : '0', path, why ? why : "");
    }
    return sb_take(&sb);
}

CharReach *char_reach_parse(const char *text)
{
    CharReach *out = util_xcalloc(1, sizeof *out);
    StrList lines = util_py_splitlines(text, false);
    bool ok = lines.n >= CHAR_REACH_CHARS;
    smap_init(&out->index);
    for (size_t i = 0; ok && i < CHAR_REACH_CHARS; i++) {
        ok = strlen(lines.v[i]) == CHAR_REACH_CHARS && strspn(lines.v[i], "01") == CHAR_REACH_CHARS;
        for (size_t to = 0; ok && to < CHAR_REACH_CHARS; to++) out->reach[i][to] = lines.v[i][to] == '1';
    }
    for (size_t i = CHAR_REACH_CHARS; ok && i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        ok = f.n == 3 && (strcmp(f.v[0], "0") == 0 || strcmp(f.v[0], "1") == 0) && *f.v[1] && char_reach_family(f.v[1]) >= 0;
        if (ok) {
            Own own = {util_xstrdup(f.v[1]), f.v[0][0] == '1' ? util_xstrdup(f.v[2]) : NULL};
            smap_set(&out->index, own.path, smap_val_i((int64_t)out->own.n));
            VEC_PUSH(&out->own, own);
        }
        strlist_free(&f);
    }
    strlist_free(&lines);
    if (ok) return out;
    char_reach_free(out);
    return NULL;
}

void char_reach_free(CharReach *r)
{
    if (!r) return;
    for (size_t i = 0; i < r->own.n; i++) {
        free(r->own.v[i].path);
        free(r->own.v[i].why);
    }
    VEC_FREE(&r->own);
    smap_free(&r->index);
    free(r);
}
