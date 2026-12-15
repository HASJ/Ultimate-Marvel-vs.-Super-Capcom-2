/* code_timing_eval.c: the expression half of the CT1 reader (code_timing.py 340-686, 1433-1462, 1557-1608).
 *
 * evaluate keeps the Python's two kinds of failure apart. An operator's own error (ZeroDivisionError, a shift count
 * outside 0-63, `%` of a negative) makes the left operand None and the parse goes on (ct 456). Every other error (_NoEval,
 * the ValueError of `08`, the IndexError of take() past the end) stops the whole evaluate with None (ct 398, 405, 555).
 * The C returns CT_OK with a CtOpt for the first kind and a non-OK status for the second; the evaluator never writes the
 * error slot, since evaluate swallows every one of them.
 *
 * Python's ints are unbounded: a value past int64 stops the program here (Part 7, Part 10 question 3), with the operator
 * and the expression text. */
#include <stdio.h>
#include <string.h>

#include "code_timing.h"
#include "code_timing_priv.h"
#include "pyre.h"
#include "util.h"

/* ---- constants ---- */

const char *const CT_ASSIGN_OPS[CT_N_ASSIGN_OPS] = {"<<=", ">>=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^="};
const char *const CT_KEYWORDS[CT_N_KEYWORDS] = {"if", "while", "for", "switch", "return", "sizeof", "case"};
const char *const CT_ENGINE_CALLS[CT_N_ENGINE_CALLS] = {"pl_char_move", "pl_char_set", "pl_char_set2", "pl_char_move2"};

static bool in_list(const char *const *list, size_t n, const char *s)
{
    for (size_t i = 0; i < n; i++)
        if (strcmp(list[i], s) == 0) return true;
    return false;
}

bool ct_is_keyword(const char *name)
{
    return in_list(CT_KEYWORDS, CT_N_KEYWORDS, name);
}

bool ct_is_engine_call(const char *name)
{
    return in_list(CT_ENGINE_CALLS, CT_N_ENGINE_CALLS, name);
}

/* ---- the regexes, as the Python's text ---- */

PyRe *ct_word_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("[A-Za-z_]\\w*", 0);
    return re;
}

PyRe *ct_tok_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\s*(?:(0[xX][0-9a-fA-F]+|\\d+)[uUlL]*(?![\\w.])|([A-Za-z_]\\w*(?:\\s*->\\s*[A-Za-z_]\\w*)*)|"
                       "(==|!=|<=|>=|&&|\\|\\||<<|>>|[-+*/%&|^~!<>()?:,]))",
                       0);
    return re;
}

PyRe *ct_lv_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*([A-Za-z_]\\w*)\\s*->\\s*([A-Za-z_]\\w*)\\s*$", 0);
    return re;
}

PyRe *ct_id_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*([A-Za-z_]\\w*)\\s*$", 0);
    return re;
}

PyRe *ct_call_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("([A-Za-z_]\\w*)\\s*([(\\[])", 0);
    return re;
}

PyRe *ct_end_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*pl_char_move2?\\s*\\((.+)\\)\\s*<\\s*0\\s*$", PYRE_S);
    return re;
}

PyRe *ct_ptr_cast_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\(\\s*[A-Za-z_]\\w*(?:\\s+[A-Za-z_]\\w*)*\\s*\\*+\\s*\\)\\s*", 0);
    return re;
}

PyRe *ct_alias_name_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("([A-Za-z_]\\w*\\s*->\\s*[A-Za-z_]\\w*|[A-Za-z_]\\w*)\\s*$", 0);
    return re;
}

static PyRe *ws_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\s+", 0);
    return re;
}

static PyRe *defines_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^[ \\t]*#[ \\t]*define[ \\t]+(\\w+)[ \\t]+(0[xX][0-9a-fA-F]+|\\d+)[uUlL]*\\b", PYRE_M);
    return re;
}

/* ---- repr ---- */

char *code_timing_py_repr_str(const char *s)
{
    StrBuf sb;
    char quote = strchr(s, '\'') && !strchr(s, '"') ? '"' : '\'';
    sb_init(&sb);
    sb_putc(&sb, quote);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '\\') sb_puts(&sb, "\\\\");
        else if (*p == (unsigned char)quote) {
            sb_putc(&sb, '\\');
            sb_putc(&sb, (char)quote);
        } else if (*p == '\n') sb_puts(&sb, "\\n");
        else if (*p == '\r') sb_puts(&sb, "\\r");
        else if (*p == '\t') sb_puts(&sb, "\\t");
        else if (*p < 0x20 || *p == 0x7f) sb_printf(&sb, "\\x%02x", *p);
        else sb_putc(&sb, (char)*p);
    }
    sb_putc(&sb, quote);
    return sb_take(&sb);
}

/* ---- _tokens, _number ---- */

bool ct_tokens(const char *text, StrList *out)
{
    char *t = util_py_strip(text);
    size_t len = strlen(t), pos = 0;
    StrList toks = {0};
    PyRe *re = ct_tok_re();
    while (pos < len) {
        PyReMatch *m = pyre_match(re, t, pos, PYRE_END);
        if (!m) {
            strlist_free(&toks);
            free(t);
            return false;
        }
        if (pyre_m_start(m, 1) >= 0) {
            strlist_push_n(&toks, t + pyre_m_start(m, 1), (size_t)(pyre_m_end(m, 1) - pyre_m_start(m, 1)));
        } else if (pyre_m_start(m, 2) >= 0) {
            char *g = pyre_m_group(m, 0);
            char *s = pyre_sub(ws_re(), "", g, 0);
            strlist_push(&toks, s);
            free(s);
            free(g);
        } else {
            char *g = pyre_m_group(m, 0);
            char *s = util_py_strip(g);
            strlist_push(&toks, s);
            free(s);
            free(g);
        }
        pos = (size_t)pyre_m_end(m, 0);
        pyre_match_free(m);
    }
    free(t);
    *out = toks;
    return true;
}

bool code_timing_number(const char *t, int64_t *out)
{
    if (t[0] == '0' && (t[1] == 'x' || t[1] == 'X')) return util_py_int(t, 16, out);
    if (strlen(t) > 1 && t[0] == '0') return util_py_int(t, 8, out);
    return util_py_int(t, 10, out);
}

/* ---- evaluate ---- */

typedef struct CtOpt {
    bool known;
    int64_t v;
} CtOpt;

typedef struct CtEvalState {
    StrList toks;
    size_t pos;
    CtLookup lookup;
    void *ctx;
    int depth;
    const char *text; /* for a die message */
} CtEvalState;

static const CtOpt NONE = {false, 0};

static CtOpt opt(int64_t v)
{
    CtOpt o;
    o.known = true;
    o.v = v;
    return o;
}

static _Noreturn void ev_overflow(const CtEvalState *s, const char *op)
{
    util_die("code_timing evaluate: an int past int64 at `%s` in %s", op, s->text);
}

static int64_t ev_add(const CtEvalState *s, int64_t a, int64_t b)
{
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) ev_overflow(s, "+");
    return a + b;
}

static int64_t ev_sub(const CtEvalState *s, int64_t a, int64_t b, const char *op)
{
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) ev_overflow(s, op);
    return a - b;
}

static int64_t ev_mul(const CtEvalState *s, int64_t a, int64_t b)
{
    if (a != 0 && b != 0) {
        bool bad;
        if (a > 0) bad = b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a;
        else bad = b > 0 ? a < INT64_MIN / b : b < INT64_MAX / a;
        if (bad) ev_overflow(s, "*");
    }
    return a * b;
}

static int64_t ev_shl(const CtEvalState *s, int64_t a, int64_t count)
{
    if (a == 0) return 0;
    if ((a > 0 && a > (INT64_MAX >> count)) || (a < 0 && a < (INT64_MIN >> count))) ev_overflow(s, "<<");
    return (int64_t)((uint64_t)a << count);
}

static const char *ev_peek(const CtEvalState *s)
{
    return s->pos < s->toks.n ? s->toks.v[s->pos] : "";
}

/* take(): CT_INTERNAL (IndexError) past the end. */
static CtStatus ev_take(CtEvalState *s, const char **t)
{
    if (s->pos >= s->toks.n) return CT_INTERNAL;
    *t = s->toks.v[s->pos++];
    return CT_OK;
}

static void ev_enter(CtEvalState *s)
{
    if (++s->depth > CT_MAX_RECURSION)
        util_die("code_timing evaluate: an expression nested past %d frames (the Python raises RecursionError): %s", CT_MAX_RECURSION, s->text);
}

static CtStatus ev_ternary(CtEvalState *s, CtOpt *out);
static CtStatus ev_unary(CtEvalState *s, CtOpt *out);

#define N_LEVELS 10
static const char *const BINARY[N_LEVELS][5] = {
    {"||", NULL}, {"&&", NULL}, {"|", NULL}, {"^", NULL}, {"&", NULL}, {"==", "!=", NULL}, {"<", ">", "<=", ">=", NULL},
    {"<<", ">>", NULL}, {"+", "-", NULL}, {"*", "/", "%", NULL},
};

static bool in_level(int level, const char *t)
{
    for (int i = 0; BINARY[level][i]; i++)
        if (strcmp(BINARY[level][i], t) == 0) return true;
    return false;
}

static bool truthy(CtOpt o)
{
    return o.known && o.v != 0;
}

static bool is_zero(CtOpt o)
{
    return o.known && o.v == 0;
}

static CtOpt apply_op(const CtEvalState *s, const char *op, CtOpt l, CtOpt r)
{
    int64_t a, b;
    if (strcmp(op, "||") == 0) {
        if (truthy(l) || truthy(r)) return opt(1);
        return is_zero(l) && is_zero(r) ? opt(0) : NONE;
    }
    if (strcmp(op, "&&") == 0) {
        if (is_zero(l) || is_zero(r)) return opt(0);
        return l.known && r.known ? opt(1) : NONE;
    }
    if (!l.known || !r.known) return NONE;
    a = l.v;
    b = r.v;
    switch (op[0]) {
    case '|': return opt(a | b);
    case '^': return opt(a ^ b);
    case '&': return opt(a & b);
    case '=': return opt(a == b);
    case '!': return opt(a != b);
    case '<':
        if (op[1] == '<') return b >= 0 && b < 64 ? opt(ev_shl(s, a, b)) : NONE;
        return opt(op[1] == '=' ? a <= b : a < b);
    case '>':
        if (op[1] == '>') return b >= 0 && b < 64 ? opt(a >> b) : NONE;
        return opt(op[1] == '=' ? a >= b : a > b);
    case '+': return opt(ev_add(s, a, b));
    case '-': return opt(ev_sub(s, a, b, "-"));
    case '*': return opt(ev_mul(s, a, b));
    case '/': {
        int64_t aa, ab, qv;
        if (b == 0) return NONE; /* ZeroDivisionError */
        aa = a < 0 ? ev_sub(s, 0, a, "abs") : a;
        ab = b < 0 ? ev_sub(s, 0, b, "abs") : b;
        qv = aa / ab;
        return opt((a < 0) == (b < 0) ? qv : -qv);
    }
    case '%': return a >= 0 && b > 0 ? opt(a % b) : NONE;
    default: util_die("code_timing evaluate: no operator %s", op);
    }
}

static CtStatus ev_binary(CtEvalState *s, int level, CtOpt *out)
{
    CtOpt left, right;
    CtStatus st;
    if (level == N_LEVELS) return ev_unary(s, out);
    ev_enter(s);
    st = ev_binary(s, level + 1, &left);
    while (st == CT_OK && in_level(level, ev_peek(s))) {
        const char *op = s->toks.v[s->pos++];
        st = ev_binary(s, level + 1, &right);
        if (st == CT_OK) left = apply_op(s, op, left, right);
    }
    s->depth--;
    *out = left;
    return st;
}

static CtStatus ev_ternary(CtEvalState *s, CtOpt *out)
{
    CtOpt c, a, b;
    CtStatus st;
    ev_enter(s);
    st = ev_binary(s, 0, &c);
    if (st == CT_OK && strcmp(ev_peek(s), "?") == 0) {
        s->pos++;
        st = ev_ternary(s, &a);
        if (st == CT_OK && strcmp(ev_peek(s), ":") != 0) st = CT_NOEVAL;
        if (st == CT_OK) {
            s->pos++;
            st = ev_ternary(s, &b);
        }
        if (st == CT_OK) {
            if (!c.known) c = a.known && b.known && a.v == b.v ? a : NONE;
            else c = c.v ? a : b;
        }
    }
    s->depth--;
    *out = c;
    return st;
}

static bool is_alpha_(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool type_ahead(const CtEvalState *s)
{
    size_t i = s->pos;
    int names = 0, stars = 0;
    const char *nxt;
    while (i < s->toks.n && strcmp(s->toks.v[i], ")") != 0) {
        const char *u = s->toks.v[i];
        if (strcmp(u, "*") == 0) {
            if (!names) return false;
            stars++;
        } else if (is_alpha_(u[0]) && !strstr(u, "->") && !stars) {
            names++;
        } else {
            return false;
        }
        i++;
    }
    if (i >= s->toks.n || !names) return false;
    if (names > 1 || stars) return true;
    nxt = i + 1 < s->toks.n ? s->toks.v[i + 1] : "";
    return nxt[0] && (is_alpha_(nxt[0]) || is_digit(nxt[0]) || strcmp(nxt, "(") == 0 || strcmp(nxt, "!") == 0 ||
                      strcmp(nxt, "~") == 0);
}

static const char *const TYPE_WORDS[] = {"Uint8", "Sint8", "Uint16", "Sint16", "Uint32", "Sint32",
                                         "int",   "short", "char",   "long",   "unsigned", "signed"};

static bool type_word(const char *t)
{
    return in_list(TYPE_WORDS, sizeof TYPE_WORDS / sizeof TYPE_WORDS[0], t);
}

/* _CAST_WIDTH: false for a name outside it. */
static bool cast_width(const char *t, int *bits, bool *sgn)
{
    static const struct {
        const char *name;
        int bits;
        bool sgn;
    } W[] = {{"Uint8", 8, false}, {"Sint8", 8, true}, {"Uint16", 16, false}, {"Sint16", 16, true}, {"Uint32", 32, false}, {"Sint32", 32, true}};
    for (size_t i = 0; i < sizeof W / sizeof W[0]; i++) {
        if (strcmp(W[i].name, t) == 0) {
            *bits = W[i].bits;
            *sgn = W[i].sgn;
            return true;
        }
    }
    return false;
}

static CtStatus ev_primary(CtEvalState *s, CtOpt *out)
{
    const char *t = "", *u;
    CtStatus st;
    *out = NONE;
    if (s->pos < s->toks.n) t = s->toks.v[s->pos++];
    if (strcmp(t, "(") == 0) {
        if (type_word(ev_peek(s))) { /* a cast */
            const char *first = ev_peek(s);
            size_t nwords = 0;
            int bits;
            bool sgn;
            CtOpt v;
            while (ev_peek(s)[0] && strcmp(ev_peek(s), ")") != 0) {
                s->pos++;
                nwords++;
            }
            if ((st = ev_take(s, &u)) != CT_OK) return st;
            if ((st = ev_unary(s, &v)) != CT_OK) return st;
            if (nwords != 1 || !cast_width(first, &bits, &sgn)) return CT_OK;
            if (!v.known) return CT_OK;
            v.v &= (int64_t)(((uint64_t)1 << bits) - 1);
            if (sgn && (v.v >> (bits - 1))) v.v -= (int64_t)1 << bits;
            *out = v;
            return CT_OK;
        }
        if (type_ahead(s)) { /* a cast to a type the reader does not know */
            CtOpt v;
            while (strcmp(ev_peek(s), ")") != 0)
                if ((st = ev_take(s, &u)) != CT_OK) return st;
            if ((st = ev_take(s, &u)) != CT_OK) return st;
            return ev_unary(s, &v); /* the value stays None */
        }
        if ((st = ev_ternary(s, out)) != CT_OK) return st;
        if ((st = ev_take(s, &u)) != CT_OK) return st;
        if (strcmp(u, ")") != 0) return CT_NOEVAL;
        return CT_OK;
    }
    if (!t[0]) return CT_NOEVAL;
    if (is_digit(t[0])) {
        int64_t v;
        if (!code_timing_number(t, &v)) return CT_INTERNAL; /* ValueError */
        *out = opt(v);
        return CT_OK;
    }
    if (is_alpha_(t[0])) {
        int64_t v;
        if (strcmp(ev_peek(s), "(") == 0) { /* a call: its arguments are skipped */
            int depth = 0;
            for (;;) {
                u = s->pos < s->toks.n ? s->toks.v[s->pos++] : "";
                if (!u[0]) return CT_NOEVAL;
                depth += (strcmp(u, "(") == 0) - (strcmp(u, ")") == 0);
                if (depth == 0) return CT_OK;
            }
        }
        if (s->lookup(s->ctx, t, &v)) *out = opt(v);
        return CT_OK;
    }
    return CT_NOEVAL;
}

static CtStatus ev_unary(CtEvalState *s, CtOpt *out)
{
    const char *t = ev_peek(s);
    CtStatus st;
    CtOpt v;
    ev_enter(s);
    if (strcmp(t, "!") == 0 || strcmp(t, "-") == 0 || strcmp(t, "+") == 0 || strcmp(t, "~") == 0) {
        char c = t[0];
        s->pos++;
        st = ev_unary(s, &v);
        if (st == CT_OK && v.known) {
            if (c == '!') v.v = !v.v;
            else if (c == '-') v.v = ev_sub(s, 0, v.v, "unary -");
            else if (c == '~') v.v = ~v.v;
        }
        *out = v;
    } else {
        st = ev_primary(s, out);
    }
    s->depth--;
    return st;
}

/* _evaluate: CT_OK with *out, or a status that evaluate turns into None. */
static CtStatus ct_evaluate_impl(const char *text, CtLookup lookup, void *ctx, CtOpt *out)
{
    CtEvalState s;
    CtStatus st;
    memset(&s, 0, sizeof s);
    *out = NONE;
    if (!ct_tokens(text, &s.toks)) return CT_OK; /* None */
    s.lookup = lookup;
    s.ctx = ctx;
    s.text = text;
    st = ev_ternary(&s, out);
    if (st == CT_OK && s.pos != s.toks.n) *out = NONE;
    strlist_free(&s.toks);
    return st;
}

bool code_timing_evaluate(const char *text, CtLookup lookup, void *ctx, int64_t *out)
{
    CtOpt v;
    if (ct_evaluate_impl(text, lookup, ctx, &v) != CT_OK || !v.known) return false;
    *out = v.v;
    return true;
}

/* ---- text helpers ---- */

static bool is_open(char c)
{
    return c == '(' || c == '[' || c == '{';
}

static bool is_close(char c)
{
    return c == ')' || c == ']' || c == '}';
}

StrList ct_split_top(const char *text, char sep)
{
    StrList out = {0};
    int64_t depth = 0;
    size_t start = 0, i;
    StrBuf cur;
    sb_init(&cur);
    for (i = 0; text[i]; i++) {
        char ch = text[i];
        if (is_open(ch)) depth++;
        else if (is_close(ch)) depth--;
        if (ch == sep && depth == 0) {
            strlist_push(&out, cur.s);
            sb_clear(&cur);
        } else {
            sb_putc(&cur, ch);
        }
    }
    (void)start;
    strlist_push(&out, cur.s);
    sb_free(&cur);
    return out;
}

CtStatus ct_match_close(const char *text, int64_t i, int64_t *out)
{
    int64_t depth = 0, len = (int64_t)strlen(text);
    for (int64_t k = i < 0 ? 0 : i; k < len; k++) {
        if (is_open(text[k])) depth++;
        else if (is_close(text[k])) {
            depth--;
            if (depth == 0) {
                *out = k;
                return CT_OK;
            }
        }
    }
    return ct_unsupported("unbalanced brackets");
}

StrMap code_timing_parse_defines(const char *text)
{
    StrMap out;
    PyReIter *it = pyre_finditer(defines_re(), text, 0, PYRE_END);
    PyReMatch *m;
    smap_init(&out);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *name = pyre_m_group(m, 1), *num = pyre_m_group(m, 2);
        int64_t v;
        if (code_timing_number(num, &v)) smap_set(&out, name, smap_val_i(v)); /* `08` is no number */
        free(name);
        free(num);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    return out;
}

CtStatus ct_unparen(const char *text, char **out)
{
    char *t = util_py_strip(text);
    for (;;) {
        size_t n = strlen(t);
        int64_t k;
        CtStatus st;
        char *inner;
        if (!(n >= 1 && t[0] == '(' && t[n - 1] == ')')) break;
        if ((st = ct_match_close(t, 0, &k)) != CT_OK) {
            free(t);
            return st;
        }
        if (k != (int64_t)n - 1) break;
        inner = util_xstrndup(t + 1, n >= 2 ? n - 2 : 0);
        free(t);
        t = util_py_strip(inner);
        free(inner);
    }
    *out = t;
    return CT_OK;
}

CtStatus ct_strip_ptr_cast(const char *text, char **out)
{
    char *t = util_py_strip(text);
    for (;;) {
        PyReMatch *m;
        char *r;
        if (t[0] == '(') {
            CtStatus st = ct_unparen(t, &r);
            free(t);
            if (st != CT_OK) return st;
            t = r;
        }
        m = pyre_match(ct_ptr_cast_re(), t, 0, PYRE_END);
        if (!m) {
            *out = t;
            return CT_OK;
        }
        r = util_py_strip(t + pyre_m_end(m, 0));
        pyre_match_free(m);
        free(t);
        t = r;
    }
}

StrList ct_paren_segments(const char *text)
{
    StrList out = {0};
    VEC(size_t) stack = {0};
    strlist_push(&out, text);
    for (size_t i = 0; text[i]; i++) {
        if (text[i] == '(') {
            VEC_PUSH(&stack, i);
        } else if (text[i] == ')' && stack.n) {
            size_t open = stack.v[--stack.n];
            strlist_push_n(&out, text + open + 1, i - open - 1);
        }
    }
    VEC_FREE(&stack);
    return out;
}

CtStatus ct_refuse_alias(const char *text, CtIsObj is_obj, void *ctx, bool deep)
{
    StrList pieces = ct_split_top(text, ';');
    CtStatus st = CT_OK;
    for (size_t p = 0; p < pieces.n && st == CT_OK; p++) {
        StrList segs = {0};
        if (deep) segs = ct_paren_segments(pieces.v[p]);
        else strlist_push(&segs, pieces.v[p]);
        for (size_t s = 0; s < segs.n && st == CT_OK; s++) {
            CtAssign parts = ct_split_assign(segs.v[s]);
            char *obj = NULL;
            bool fighter = false;
            if (parts.lvs.n >= 1) {
                st = ct_strip_ptr_cast(parts.rhs, &obj);
                if (st == CT_OK) fighter = is_obj(ctx, obj);
            }
            for (size_t k = 0; st == CT_OK && fighter && k < parts.lvs.n; k++) {
                const char *lv = parts.lvs.v[k].lv;
                PyReMatch *m = pyre_search(ct_alias_name_re(), lv, 0, PYRE_END);
                if (m) {
                    char *name = pyre_m_group(m, 1), *rs = util_py_rstrip(lv);
                    if (!util_endswith(rs, "]") && !strstr(name, "->")) {
                        char *whole = util_py_strip(text);
                        st = ct_unsupported("the fighter is copied into the name %s: %s", name, whole);
                        free(whole);
                    }
                    free(rs);
                    free(name);
                    pyre_match_free(m);
                }
            }
            free(obj);
            ct_assign_free(&parts);
        }
        strlist_free(&segs);
    }
    strlist_free(&pieces);
    return st;
}

bool ct_leaves(const CtNode *n)
{
    if (!n) return false;
    if (n->kind == CTK_RETURN || n->kind == CTK_GOTO || n->kind == CTK_BREAK || n->kind == CTK_CONTINUE) return true;
    if (ct_leaves(n->a) || ct_leaves(n->b)) return true;
    for (size_t i = 0; i < n->items.n; i++)
        if (ct_leaves(n->items.v[i])) return true;
    return false;
}

CtStatus ct_end_arg(const char *text, char **out)
{
    char *u, *g, *arg;
    PyReMatch *m, *idm;
    CtStatus st = ct_unparen(text, &u);
    *out = NULL;
    if (st != CT_OK) return st;
    m = pyre_match(ct_end_re(), u, 0, PYRE_END);
    if (!m) {
        free(u);
        return CT_OK;
    }
    g = pyre_m_group(m, 1);
    pyre_match_free(m);
    free(u);
    st = ct_strip_ptr_cast(g, &arg);
    free(g);
    if (st != CT_OK) return st;
    idm = pyre_match(ct_id_re(), arg, 0, PYRE_END);
    if (idm) {
        pyre_match_free(idm);
        *out = arg;
    } else {
        free(arg);
    }
    return CT_OK;
}

int64_t ct_top_index(const char *text, char ch)
{
    int64_t depth = 0;
    for (int64_t k = 0; text[k]; k++) {
        char c = text[k];
        if (is_open(c)) depth++;
        else if (is_close(c)) depth--;
        else if (c == ch && depth == 0) return k;
    }
    return -1;
}

int64_t ct_colon_of(const char *text, int64_t q)
{
    int64_t depth = 0, level = 0, len = (int64_t)strlen(text);
    for (int64_t k = q + 1 < 0 ? 0 : q + 1; k < len; k++) {
        char c = text[k];
        if (is_open(c)) depth++;
        else if (is_close(c)) depth--;
        else if (depth == 0 && c == '?') level++;
        else if (depth == 0 && c == ':') {
            if (level == 0) return k;
            level--;
        }
    }
    return -1;
}

StrList ct_split_op(const char *text, const char *op)
{
    StrList out = {0};
    StrBuf cur;
    int64_t depth = 0;
    size_t i = 0, len = strlen(text), oplen = strlen(op);
    if (!oplen) util_die("ct_split_op: an empty operator");
    sb_init(&cur);
    while (i < len) {
        char ch = text[i];
        if (is_open(ch)) depth++;
        else if (is_close(ch)) depth--;
        if (depth == 0 && strncmp(text + i, op, oplen) == 0) {
            strlist_push(&out, cur.s);
            sb_clear(&cur);
            i += oplen;
            continue;
        }
        sb_putc(&cur, ch);
        i++;
    }
    strlist_push(&out, cur.s);
    sb_free(&cur);
    return out;
}

CtAssign ct_split_assign(const char *text)
{
    CtAssign out;
    StrBuf cur;
    int64_t depth = 0;
    size_t i = 0, len = strlen(text);
    memset(&out, 0, sizeof out);
    sb_init(&cur);
    while (i < len) {
        char ch = text[i];
        if (is_open(ch)) depth++;
        else if (is_close(ch)) depth--;
        if (depth == 0 && ch == '=') {
            char nxt = i + 1 < len ? text[i + 1] : '\0';
            CtAssignPart part;
            const char *op = "";
            size_t plen = cur.len;
            if (nxt == '=' || (cur.len && strchr("=!<>", cur.s[cur.len - 1]) && !util_endswith(cur.s, "<<") &&
                               !util_endswith(cur.s, ">>"))) {
                sb_putc(&cur, ch);
                i++;
                continue;
            }
            for (size_t c = 0; c < CT_N_ASSIGN_OPS; c++) {
                size_t cl = strlen(CT_ASSIGN_OPS[c]) - 1;
                if (cur.len >= cl && strncmp(cur.s + cur.len - cl, CT_ASSIGN_OPS[c], cl) == 0) {
                    op = CT_ASSIGN_OPS[c];
                    plen = cur.len - cl;
                    break;
                }
            }
            part.lv = util_xstrndup(cur.s, plen);
            part.op = util_xstrdup(op);
            VEC_PUSH(&out.lvs, part);
            sb_clear(&cur);
            i++;
            continue;
        }
        sb_putc(&cur, ch);
        i++;
    }
    out.rhs = sb_take(&cur);
    sb_free(&cur);
    return out;
}

void ct_assign_free(CtAssign *a)
{
    for (size_t i = 0; i < a->lvs.n; i++) {
        free(a->lvs.v[i].lv);
        free(a->lvs.v[i].op);
    }
    VEC_FREE(&a->lvs);
    free(a->rhs);
    memset(a, 0, sizeof *a);
}
