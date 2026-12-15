/* pyre: see pyre.h. */
#include "pyre.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef PCRE2_STATIC
#define PCRE2_STATIC
#endif
#ifndef PCRE2_CODE_UNIT_WIDTH
#define PCRE2_CODE_UNIT_WIDTH 8
#endif
#include <pcre2.h>

#include "util.h"

/* The three compiled forms of one pattern: a search, a match anchored at the start offset, and a full match
 * (anchored at both ends). JIT only takes ANCHORED and ENDANCHORED at compile time, so each form is its own code. */
enum { MODE_SEARCH = 0, MODE_MATCH = 1, MODE_FULL = 2, MODE_COUNT = 3 };

struct PyRe {
    char *pattern;    /* as Python's source gave it */
    char *xpattern;   /* what PCRE2 compiles */
    int flags;
    uint32_t options; /* PCRE2 compile options for the search form */
    int ngroups;
    pcre2_code *code[MODE_COUNT];
    pcre2_match_data *md[MODE_COUNT];
};

/* ---- the pattern rewrite ---- */

static void set_err(char **err, const char *fmt, ...) UTIL_PRINTF(2, 3);
static void set_err(char **err, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    if (!err) return;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    *err = sb_take(&sb);
}

static const char *const SPACE_OUT = "[\\t-\\r \\x1c-\\x1f]";
static const char *const NOTSPACE_OUT = "[^\\t-\\r \\x1c-\\x1f]";
static const char *const SPACE_IN = "\\t-\\r \\x1c-\\x1f";

static int hexval(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Rewrite the escape at p (p[0] is the backslash) into sb; returns the number of pattern bytes read, or 0 on an error. */
static size_t rewrite_escape(const char *p, bool in_class, StrBuf *sb, char **err)
{
    int c = (unsigned char)p[1];
    if (!c) {
        set_err(err, "bad escape (end of pattern)");
        return 0;
    }
    if (isalpha(c)) {
        const char *ok = in_class ? "dDsSwWafnrtvxuUNb" : "AbBdDsSwWZzafnrtvxuUN";
        if (!strchr(ok, c)) {
            set_err(err, "bad escape \\%c", c);
            return 0;
        }
        switch (c) {
        case 'Z':
            sb_puts(sb, "\\z");
            return 2;
        case 's':
            sb_puts(sb, in_class ? SPACE_IN : SPACE_OUT);
            return 2;
        case 'S':
            if (in_class) {
                set_err(err, "\\S inside a character class is not supported");
                return 0;
            }
            sb_puts(sb, NOTSPACE_OUT);
            return 2;
        case 'v':
            sb_puts(sb, "\\x0b");
            return 2;
        case 'u': {
            int v = 0;
            for (int k = 0; k < 4; k++) {
                int h = hexval((unsigned char)p[2 + k]);
                if (h < 0) {
                    set_err(err, "incomplete escape \\u");
                    return 0;
                }
                v = v * 16 + h;
            }
            if (v > 0xff) {
                set_err(err, "\\u%.4s above \\u00ff is not supported (the subjects are ASCII)", p + 2);
                return 0;
            }
            sb_printf(sb, "\\x%02x", v);
            return 6;
        }
        case 'U':
        case 'N':
            set_err(err, "\\%c is not supported", c);
            return 0;
        default:
            sb_putc(sb, '\\');
            sb_putc(sb, (char)c);
            return 2;
        }
    }
    sb_putc(sb, '\\');
    sb_putc(sb, (char)c);
    return 2;
}

/* Python's pattern text to PCRE2's. *flags gets the global flags (?i) (?m) (?s) added. NULL on a pattern Python reads
 * in a way this cannot reproduce. */
static char *rewrite_pattern(const char *pat, int *flags, char **err)
{
    StrBuf sb;
    const char *p = pat;
    bool in_class = false;

    /* Global flags at the start. */
    while (p[0] == '(' && p[1] == '?') {
        const char *q = p + 2;
        while (*q && strchr("aiLmsux", *q)) q++;
        if (q == p + 2 || *q != ')') break;
        for (const char *f = p + 2; f < q; f++) {
            switch (*f) {
            case 'i': *flags |= PYRE_I; break;
            case 'm': *flags |= PYRE_M; break;
            case 's': *flags |= PYRE_S; break;
            case 'a':
            case 'u': break;
            default:
                set_err(err, "the global flag (?%c) is not supported", *f);
                return NULL;
            }
        }
        p = q + 1;
    }

    sb_init(&sb);
    while (*p) {
        int c = (unsigned char)*p;
        if (c == '\\') {
            size_t n = rewrite_escape(p, in_class, &sb, err);
            if (!n) {
                sb_free(&sb);
                return NULL;
            }
            p += n;
            continue;
        }
        if (in_class) {
            if (c == '[') sb_puts(&sb, "\\[");
            else {
                sb_putc(&sb, (char)c);
                if (c == ']') in_class = false;
            }
            p++;
            continue;
        }
        if (c == '[') {
            in_class = true;
            sb_putc(&sb, '[');
            p++;
            if (*p == '^') sb_putc(&sb, *p++);
            if (*p == ']') sb_putc(&sb, *p++); /* a ] first in the class is a plain character */
            continue;
        }
        if (c == '^' && (*flags & PYRE_M)) {
            sb_puts(&sb, "(?<![^\\n])");
            p++;
            continue;
        }
        if (c == '(' && p[1] == '?') {
            /* A scoped flag group such as (?m:...) or (?-m:...): the multiline rewrite cannot follow it. */
            const char *q = p + 2;
            while (*q && (isalpha((unsigned char)*q) || *q == '-')) q++;
            if (q > p + 2 && (*q == ':' || *q == ')') && memchr(p + 2, 'm', (size_t)(q - (p + 2)))) {
                set_err(err, "an inline (?m) flag after the start of the pattern is not supported");
                sb_free(&sb);
                return NULL;
            }
        }
        sb_putc(&sb, (char)c);
        p++;
    }
    return sb_take(&sb);
}

/* ---- PCRE2 plumbing ---- */

static bool jit_on(void)
{
    static int state = -1;
    if (state < 0) {
        uint32_t v = 0;
        state = (pcre2_config(PCRE2_CONFIG_JIT, &v) == 0 && v) ? 1 : 0;
    }
    return state == 1;
}

/* One match context for all patterns: big limits and a JIT stack that grows, so a long subject never fails where
 * Python's engine would go on. */
static pcre2_match_context *match_ctx(void)
{
    static pcre2_match_context *ctx = NULL;
    if (!ctx) {
        ctx = pcre2_match_context_create(NULL);
        if (!ctx) util_die("out of memory (pcre2 match context)");
        pcre2_set_match_limit(ctx, 0xffffffffu);
        pcre2_set_depth_limit(ctx, 0xffffffffu);
        pcre2_set_heap_limit(ctx, 512u * 1024u); /* in kibibytes: 512 MiB */
        if (jit_on()) {
            pcre2_jit_stack *st = pcre2_jit_stack_create(64 * 1024, 64 * 1024 * 1024, NULL);
            if (st) pcre2_jit_stack_assign(ctx, NULL, st);
        }
    }
    return ctx;
}

static pcre2_code *compile_form(const PyRe *re, int mode, char **err)
{
    int ec;
    PCRE2_SIZE eo;
    uint32_t opt = re->options;
    pcre2_compile_context *cc = pcre2_compile_context_create(NULL);
    pcre2_code *code;
    if (!cc) util_die("out of memory (pcre2 compile context)");
    pcre2_set_newline(cc, PCRE2_NEWLINE_LF);
    if (mode >= MODE_MATCH) opt |= PCRE2_ANCHORED;
    if (mode == MODE_FULL) opt |= PCRE2_ENDANCHORED;
    code = pcre2_compile((PCRE2_SPTR)re->xpattern, PCRE2_ZERO_TERMINATED, opt, &ec, &eo, cc);
    pcre2_compile_context_free(cc);
    if (!code) {
        PCRE2_UCHAR buf[256];
        pcre2_get_error_message(ec, buf, sizeof buf);
        set_err(err, "%s at offset %zu of the rewritten pattern", (const char *)buf, (size_t)eo);
        return NULL;
    }
    if (jit_on()) (void)pcre2_jit_compile(code, PCRE2_JIT_COMPLETE); /* the interpreter runs when this fails */
    return code;
}

static void ensure_form(PyRe *re, int mode)
{
    char *err = NULL;
    if (re->code[mode]) return;
    re->code[mode] = compile_form(re, mode, &err);
    if (!re->code[mode]) util_die("pyre: %s: %s", re->pattern, err);
    re->md[mode] = pcre2_match_data_create_from_pattern(re->code[mode], NULL);
    if (!re->md[mode]) util_die("out of memory (pcre2 match data)");
}

PyRe *pyre_compile(const char *pattern, int flags, char **err)
{
    PyRe *re;
    char *x;
    int fl = flags;
    if (flags & ~(PYRE_I | PYRE_M | PYRE_S | 32 | 256)) {
        set_err(err, "unsupported flags 0x%x", flags);
        return NULL;
    }
    x = rewrite_pattern(pattern, &fl, err);
    if (!x) return NULL;
    re = util_xcalloc(1, sizeof *re);
    re->pattern = util_xstrdup(pattern);
    re->xpattern = x;
    re->flags = fl & (PYRE_I | PYRE_M | PYRE_S);
    re->options = 0;
    if (fl & PYRE_I) re->options |= PCRE2_CASELESS;
    if (fl & PYRE_M) re->options |= PCRE2_MULTILINE;
    if (fl & PYRE_S) re->options |= PCRE2_DOTALL;
    re->code[MODE_SEARCH] = compile_form(re, MODE_SEARCH, err);
    if (!re->code[MODE_SEARCH]) {
        pyre_free(re);
        return NULL;
    }
    re->md[MODE_SEARCH] = pcre2_match_data_create_from_pattern(re->code[MODE_SEARCH], NULL);
    {
        uint32_t cap = 0;
        pcre2_pattern_info(re->code[MODE_SEARCH], PCRE2_INFO_CAPTURECOUNT, &cap);
        re->ngroups = (int)cap;
    }
    return re;
}

void pyre_free(PyRe *re)
{
    if (!re) return;
    for (int i = 0; i < MODE_COUNT; i++) {
        if (re->md[i]) pcre2_match_data_free(re->md[i]);
        if (re->code[i]) pcre2_code_free(re->code[i]);
    }
    free(re->pattern);
    free(re->xpattern);
    free(re);
}

typedef struct {
    PyRe *re;
    int flags; /* caller's flags argument (pyre_compile normalizes re->flags) */
} PyReCacheSlot;

static uint32_t cache_hash(const char *pattern, int flags)
{
    uint32_t h = 2166136261u;
    for (const unsigned char *p = (const unsigned char *)pattern; *p; p++) h = (h ^ *p) * 16777619u;
    h ^= (uint32_t)flags * 2654435761u;
    return h;
}

static void cache_grow(PyReCacheSlot **slots, size_t *cap)
{
    size_t ncap = *cap ? *cap * 2 : 256, nmask = ncap - 1;
    PyReCacheSlot *nslots = util_xcalloc(ncap, sizeof *nslots);
    for (size_t i = 0; i < *cap; i++) {
        if (!(*slots)[i].re) continue;
        size_t j = (size_t)cache_hash((*slots)[i].re->pattern, (*slots)[i].flags) & nmask;
        while (nslots[j].re) j = (j + 1) & nmask;
        nslots[j] = (*slots)[i];
    }
    free(*slots);
    *slots = nslots;
    *cap = ncap;
}

PyRe *pyre_cached(const char *pattern, int flags)
{
    static PyReCacheSlot *slots;
    static size_t cap, count;
    uint32_t h = cache_hash(pattern, flags);
    size_t idx;
    PyRe *re;
    char *err = NULL;
    if (!slots) cache_grow(&slots, &cap);
    idx = (size_t)h & (cap - 1);
    while (slots[idx].re) {
        if (slots[idx].flags == flags && strcmp(slots[idx].re->pattern, pattern) == 0) return slots[idx].re;
        idx = (idx + 1) & (cap - 1);
    }
    re = pyre_compile(pattern, flags, &err);
    if (!re) util_die("bad regex %s: %s", pattern, err);
    if ((count + 1) * 10 >= cap * 7) {
        cache_grow(&slots, &cap);
        idx = (size_t)h & (cap - 1);
        while (slots[idx].re) idx = (idx + 1) & (cap - 1);
    }
    slots[idx].re = re;
    slots[idx].flags = flags;
    count++;
    return re;
}

int pyre_groups(PyRe *re)
{
    return re->ngroups;
}

int pyre_group_index(PyRe *re, const char *name)
{
    int n = pcre2_substring_number_from_name(re->code[MODE_SEARCH], (PCRE2_SPTR)name);
    return n > 0 ? n : -1;
}

/* ---- running a match ---- */

static PyReMatch *new_match(PyRe *re, const char *s, size_t len, const ptrdiff_t *span)
{
    size_t n = 2 * ((size_t)re->ngroups + 1);
    PyReMatch *m = util_xmalloc(sizeof *m + n * sizeof(ptrdiff_t));
    m->re = re;
    m->subject = s;
    m->len = len;
    m->ngroups = re->ngroups;
    memcpy(m->span, span, n * sizeof(ptrdiff_t));
    return m;
}

/* One match attempt. Returns a match or NULL when there is none; dies on any other PCRE2 error. */
static PyReMatch *run(PyRe *re, int mode, const char *s, size_t len, size_t start, uint32_t opts)
{
    pcre2_match_data *md;
    PCRE2_SIZE *ov;
    int rc;
    size_t npair;
    ptrdiff_t *span;
    PyReMatch *m;
    ensure_form(re, mode);
    md = re->md[mode];
    rc = pcre2_match(re->code[mode], (PCRE2_SPTR)s, len, start, opts, md, match_ctx());
    if (rc == PCRE2_ERROR_JIT_STACKLIMIT || rc == PCRE2_ERROR_MATCHLIMIT || rc == PCRE2_ERROR_DEPTHLIMIT)
        rc = pcre2_match(re->code[mode], (PCRE2_SPTR)s, len, start, opts | PCRE2_NO_JIT, md, match_ctx());
    if (rc == PCRE2_ERROR_NOMATCH) return NULL;
    if (rc < 0) {
        PCRE2_UCHAR buf[256];
        pcre2_get_error_message(rc, buf, sizeof buf);
        util_die("pyre: matching %s failed: %s", re->pattern, (const char *)buf);
    }
    ov = pcre2_get_ovector_pointer(md);
    npair = (size_t)re->ngroups + 1;
    span = util_xmalloc(2 * npair * sizeof *span);
    for (size_t g = 0; g < npair; g++) {
        if ((int)g < rc && ov[2 * g] != PCRE2_UNSET) {
            span[2 * g] = (ptrdiff_t)ov[2 * g];
            span[2 * g + 1] = (ptrdiff_t)ov[2 * g + 1];
        } else {
            span[2 * g] = span[2 * g + 1] = -1;
        }
    }
    m = new_match(re, s, len, span);
    free(span);
    return m;
}

/* The subject length and start for a pos/endpos pair; false when the window is empty of any start (endpos < pos). */
static bool window(const char *s, size_t pos, size_t endpos, size_t *len, size_t *start)
{
    size_t n = strlen(s);
    if (endpos > n) endpos = n;
    if (pos > n) pos = n;
    if (pos > endpos) return false; /* an explicit endpos before pos: no match (Python's match() still finds an empty one here) */
    *len = endpos;
    *start = pos;
    return true;
}

PyReMatch *pyre_match(PyRe *re, const char *s, size_t pos, size_t endpos)
{
    size_t len, start;
    if (!window(s, pos, endpos, &len, &start)) return NULL;
    return run(re, MODE_MATCH, s, len, start, 0);
}

PyReMatch *pyre_search(PyRe *re, const char *s, size_t pos, size_t endpos)
{
    size_t len, start;
    if (!window(s, pos, endpos, &len, &start)) return NULL;
    return run(re, MODE_SEARCH, s, len, start, 0);
}

PyReMatch *pyre_fullmatch(PyRe *re, const char *s, size_t pos, size_t endpos)
{
    size_t len, start;
    if (!window(s, pos, endpos, &len, &start)) return NULL;
    return run(re, MODE_FULL, s, len, start, 0);
}

void pyre_match_free(PyReMatch *m)
{
    free(m);
}

ptrdiff_t pyre_m_start(const PyReMatch *m, int g)
{
    if (g < 0 || g > m->ngroups) util_die("pyre: no such group %d", g);
    return m->span[2 * g];
}

ptrdiff_t pyre_m_end(const PyReMatch *m, int g)
{
    if (g < 0 || g > m->ngroups) util_die("pyre: no such group %d", g);
    return m->span[2 * g + 1];
}

char *pyre_m_group(const PyReMatch *m, int g)
{
    ptrdiff_t a = pyre_m_start(m, g), b = pyre_m_end(m, g);
    if (a < 0) return NULL;
    return util_xstrndup(m->subject + a, (size_t)(b - a));
}

char *pyre_m_named(const PyReMatch *m, const char *name)
{
    int g = pyre_group_index(m->re, name);
    if (g < 0) util_die("pyre: no such group '%s'", name);
    return pyre_m_group(m, g);
}

/* ---- iteration ---- */

struct PyReIter {
    PyRe *re;
    const char *s;
    size_t len;
    size_t cur;
    bool must_advance; /* the last match was empty at cur */
    bool done;
};

PyReIter *pyre_finditer(PyRe *re, const char *s, size_t pos, size_t endpos)
{
    PyReIter *it = util_xcalloc(1, sizeof *it);
    size_t len, start;
    it->re = re;
    it->s = s;
    if (!window(s, pos, endpos, &len, &start)) {
        it->done = true;
        return it;
    }
    it->len = len;
    it->cur = start;
    return it;
}

PyReMatch *pyre_iter_next(PyReIter *it)
{
    PyReMatch *m = NULL;
    if (it->done) return NULL;
    if (it->must_advance) {
        /* Python 3.7+: after an empty match the next one at the same place must not be empty. */
        m = run(it->re, MODE_MATCH, it->s, it->len, it->cur, PCRE2_NOTEMPTY_ATSTART);
        if (!m) {
            if (it->cur >= it->len) {
                it->done = true;
                return NULL;
            }
            m = run(it->re, MODE_SEARCH, it->s, it->len, it->cur + 1, 0);
        }
    } else {
        m = run(it->re, MODE_SEARCH, it->s, it->len, it->cur, 0);
    }
    if (!m) {
        it->done = true;
        return NULL;
    }
    it->cur = (size_t)m->span[1];
    it->must_advance = m->span[0] == m->span[1];
    return m;
}

void pyre_iter_free(PyReIter *it)
{
    free(it);
}

PyReFindall pyre_findall(PyRe *re, const char *s, size_t pos, size_t endpos)
{
    PyReFindall r = {0, re->ngroups > 1 ? re->ngroups : 1, NULL};
    size_t cap = 0;
    PyReIter *it = pyre_finditer(re, s, pos, endpos);
    PyReMatch *m;
    while ((m = pyre_iter_next(it)) != NULL) {
        if (r.n + 1 > cap) {
            cap = cap ? cap * 2 : 16;
            r.v = util_xrealloc(r.v, cap * (size_t)r.width * sizeof *r.v);
        }
        for (int k = 0; k < r.width; k++) {
            int g = re->ngroups == 0 ? 0 : k + 1;
            char *t = pyre_m_group(m, g);
            r.v[r.n * (size_t)r.width + (size_t)k] = t ? t : util_xstrdup("");
        }
        r.n++;
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return r;
}

void pyre_findall_free(PyReFindall *r)
{
    for (size_t i = 0; i < r->n * (size_t)r->width; i++) free(r->v[i]);
    free(r->v);
    r->v = NULL;
    r->n = 0;
}

/* ---- templates ---- */

typedef struct {
    int group;   /* >= 0: a group reference; -1: literal text */
    char *text;
    size_t len;
} TplPart;

typedef VEC(TplPart) Tpl;

static void tpl_free(Tpl *t)
{
    for (size_t i = 0; i < t->n; i++) free(t->v[i].text);
    VEC_FREE(t);
}

static void tpl_lit(Tpl *t, StrBuf *lit)
{
    TplPart p;
    if (!lit->len) return;
    p.group = -1;
    p.len = lit->len;
    p.text = util_xstrndup(lit->s, lit->len);
    VEC_PUSH(t, p);
    sb_clear(lit);
}

static void tpl_group(Tpl *t, StrBuf *lit, int g)
{
    TplPart p;
    tpl_lit(t, lit);
    p.group = g;
    p.text = NULL;
    p.len = 0;
    VEC_PUSH(t, p);
}

static bool is_ident_start(int c)
{
    return isalpha(c) || c == '_';
}

/* Parse a template as Python's re does. Dies on an error, as the Python raises. */
static Tpl tpl_parse(PyRe *re, const char *s)
{
    Tpl t = {0};
    StrBuf lit;
    sb_init(&lit);
    while (*s) {
        int c = (unsigned char)*s;
        if (c != '\\') {
            sb_putc(&lit, (char)c);
            s++;
            continue;
        }
        c = (unsigned char)s[1];
        if (!c) util_die("pyre: bad template: bad escape (end of pattern)");
        if (c == 'g') {
            const char *q = s + 2;
            const char *e;
            int g;
            if (*q != '<') util_die("pyre: bad template: missing < after \\g");
            q++;
            e = strchr(q, '>');
            if (!e) util_die("pyre: bad template: missing > after \\g<");
            if (e == q) util_die("pyre: bad template: missing group name");
            {
                char *name = util_xstrndup(q, (size_t)(e - q));
                bool digits = true, ident = is_ident_start((unsigned char)name[0]);
                for (const char *k = name; *k; k++) {
                    if (!isdigit((unsigned char)*k)) digits = false;
                    if (!isalnum((unsigned char)*k) && *k != '_') ident = false;
                }
                if (digits) {
                    int64_t v;
                    if (!util_py_int(name, 10, &v) || v > re->ngroups) util_die("pyre: bad template: invalid group reference %s", name);
                    g = (int)v;
                } else if (ident) {
                    g = pyre_group_index(re, name);
                    if (g < 0) util_die("pyre: bad template: unknown group name '%s'", name);
                } else {
                    util_die("pyre: bad template: bad character in group name '%s'", name);
                }
                free(name);
            }
            tpl_group(&t, &lit, g);
            s = e + 1;
            continue;
        }
        if (isdigit(c)) {
            if (c == '0') {
                int v = 0, k = 0;
                s += 2;
                while (k < 2 && *s >= '0' && *s <= '7') {
                    v = v * 8 + (*s - '0');
                    s++;
                    k++;
                }
                sb_putc(&lit, (char)v);
            } else {
                int d1 = c - '0';
                const char *q = s + 2;
                if (isdigit((unsigned char)*q)) {
                    int d2 = *q - '0';
                    q++;
                    if (c <= '7' && *(q - 1) <= '7' && *q >= '0' && *q <= '7') {
                        int v = (d1 * 8 + d2) * 8 + (*q - '0');
                        if (v > 0377) util_die("pyre: bad template: octal escape value outside of range 0-0o377");
                        sb_putc(&lit, (char)v);
                        s = q + 1;
                        continue;
                    }
                    d1 = d1 * 10 + d2;
                }
                if (d1 > re->ngroups) util_die("pyre: bad template: invalid group reference %d", d1);
                tpl_group(&t, &lit, d1);
                s = q;
                continue;
            }
            continue;
        }
        if (isalpha(c)) {
            switch (c) {
            case 'a': sb_putc(&lit, '\a'); break;
            case 'b': sb_putc(&lit, '\b'); break;
            case 'f': sb_putc(&lit, '\f'); break;
            case 'n': sb_putc(&lit, '\n'); break;
            case 'r': sb_putc(&lit, '\r'); break;
            case 't': sb_putc(&lit, '\t'); break;
            case 'v': sb_putc(&lit, '\v'); break;
            default: util_die("pyre: bad template: bad escape \\%c", c);
            }
            s += 2;
            continue;
        }
        if (c == '\\') {
            sb_putc(&lit, '\\');
        } else {
            sb_putc(&lit, '\\');
            sb_putc(&lit, (char)c);
        }
        s += 2;
    }
    tpl_lit(&t, &lit);
    sb_free(&lit);
    return t;
}

static void tpl_expand(const Tpl *t, const PyReMatch *m, StrBuf *out)
{
    for (size_t i = 0; i < t->n; i++) {
        const TplPart *p = &t->v[i];
        if (p->group < 0) {
            sb_putn(out, p->text, p->len);
        } else if (m->span[2 * p->group] >= 0) {
            sb_putn(out, m->subject + m->span[2 * p->group], (size_t)(m->span[2 * p->group + 1] - m->span[2 * p->group]));
        }
    }
}

char *pyre_m_expand(const PyReMatch *m, const char *tpl)
{
    Tpl t = tpl_parse(m->re, tpl);
    StrBuf out;
    sb_init(&out);
    tpl_expand(&t, m, &out);
    tpl_free(&t);
    return sb_take(&out);
}

/* ---- sub and split ---- */

static char *sub_impl(PyRe *re, const Tpl *tpl, PyReSubFn fn, void *ctx, const char *s, size_t count, size_t *nsubs)
{
    StrBuf out;
    size_t last = 0, n = 0;
    PyReIter *it = pyre_finditer(re, s, 0, PYRE_END);
    PyReMatch *m;
    sb_init(&out);
    while ((count == 0 || n < count) && (m = pyre_iter_next(it)) != NULL) {
        sb_putn(&out, s + last, (size_t)m->span[0] - last);
        if (fn) {
            char *r = fn(m, ctx);
            sb_puts(&out, r);
            free(r);
        } else {
            tpl_expand(tpl, m, &out);
        }
        last = (size_t)m->span[1];
        n++;
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    sb_puts(&out, s + last);
    if (nsubs) *nsubs = n;
    return sb_take(&out);
}

char *pyre_subn(PyRe *re, const char *repl, const char *s, size_t count, size_t *nsubs)
{
    Tpl t = tpl_parse(re, repl);
    char *r = sub_impl(re, &t, NULL, NULL, s, count, nsubs);
    tpl_free(&t);
    return r;
}

char *pyre_sub(PyRe *re, const char *repl, const char *s, size_t count)
{
    return pyre_subn(re, repl, s, count, NULL);
}

char *pyre_sub_fn(PyRe *re, PyReSubFn fn, void *ctx, const char *s, size_t count, size_t *nsubs)
{
    return sub_impl(re, NULL, fn, ctx, s, count, nsubs);
}

PyReSplit pyre_split(PyRe *re, const char *s, size_t maxsplit)
{
    PyReSplit r = {0, NULL};
    size_t cap = 0, last = 0, nsplit = 0;
    PyReIter *it = pyre_finditer(re, s, 0, PYRE_END);
    PyReMatch *m;
#define SPLIT_PUSH(str)                                                  \
    do {                                                                 \
        if (r.n == cap) {                                                \
            cap = cap ? cap * 2 : 16;                                    \
            r.v = util_xrealloc(r.v, cap * sizeof *r.v);                 \
        }                                                                \
        r.v[r.n++] = (str);                                              \
    } while (0)
    while ((maxsplit == 0 || nsplit < maxsplit) && (m = pyre_iter_next(it)) != NULL) {
        SPLIT_PUSH(util_xstrndup(s + last, (size_t)m->span[0] - last));
        for (int g = 1; g <= re->ngroups; g++) SPLIT_PUSH(pyre_m_group(m, g));
        last = (size_t)m->span[1];
        nsplit++;
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    SPLIT_PUSH(util_xstrdup(s + last));
#undef SPLIT_PUSH
    return r;
}

void pyre_split_free(PyReSplit *r)
{
    for (size_t i = 0; i < r->n; i++) free(r->v[i]);
    free(r->v);
    r->v = NULL;
    r->n = 0;
}

/* ---- escape ---- */

char *pyre_escape(const char *s)
{
    StrBuf out;
    sb_init(&out);
    for (; *s; s++) {
        if (strchr("()[]{}?*+-|^$\\.&~# \t\n\r\v\f", *s)) sb_putc(&out, '\\');
        sb_putc(&out, *s);
    }
    return sb_take(&out);
}
