/* routine_run_expr: the expression reader of routine_run.py (`_TOK_RE`, `_tokenize`, `_ExprParser`, `parse_expr` and its
 * cache, `_is_float_text`, `_pure_expr`, `_split_commas`) and the regexes the run reads names with (`_LOCAL_W_RE`,
 * `_LW_MACRO_RE`, `_SPAWN_RE`, `_DECL_RE`). The trees and the cache live for the process. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "routine_run.h"
#include "routine_run_priv.h"

/* ---- the regexes ---- */

static PyRe *tok_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\s*(?:(0[xX][0-9a-fA-F]+|\\d+\\.\\d*(?:[eE][-+]?\\d+)?|\\d+)([uUlLfF]*)"
                       "|([A-Za-z_]\\w*)"
                       "|(->|\\+\\+|--|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\\|\\||[-+*/%&|^]=|[-+*/%&|^~!<>?:,.()\\[\\]=])"
                       "|('(?:\\\\.|[^'])')|(\"(?:\\\\.|[^\"])*\"))",
                       0);
    return re;
}

PyRe *rr_local_w_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^[A-Z0-9_]+_LOCAL_W$", 0);
    return re;
}
PyRe *rr_lw_macro_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^PL[0-9A-Fa-f]{2}_LW$", 0);
    return re;
}
PyRe *rr_spawn_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^(shl|pls)[0-9a-f]{2}_[0-9a-f]{2}\\w*_set\\w*$", PYRE_I);
    return re;
}

PyRe *rr_decl_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*(?:(?:static|const|register)\\s+)*"
                       "(?P<type>Sint8|Uint8|Sint16|Uint16|Sint32|Uint32|int|short|char|long|unsigned|signed|Float|float|double|VEC3|VEC2|SHL30_01_VEC2"
                       "|PLAYER_WORK|COL_WORK|SHL04_05_MOVE|[A-Z0-9_]+_LOCAL_W|(?:SHL|PLS)[0-9A-F]{2}_[0-9A-F]{2}_[A-Z0-9_]+(?=\\s*\\*)|void(?=\\s*\\*))\\b"
                       "(?P<rest>[\\s*].*)$",
                       PYRE_S);
    return re;
}

static const char *const type_words[] = {
    "Uint8", "Sint8", "Uint16", "Sint16", "Uint32", "Sint32", "int", "short", "char", "long", "unsigned", "signed", "void",
    "Float", "float", "double", "const", "struct", "PLAYER_WORK", "VEC3", "CHAR_DATA", "COL_WORK", NULL,
};

static const char *const assign_ops[] = {"=", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>=", NULL};

/* _BIN, one NULL-terminated row per level, lowest precedence first */
static const char *const bin_ops[][5] = {
    {"||", NULL}, {"&&", NULL}, {"|", NULL}, {"^", NULL}, {"&", NULL}, {"==", "!=", NULL}, {"<", ">", "<=", ">=", NULL},
    {"<<", ">>", NULL}, {"+", "-", NULL}, {"*", "/", "%", NULL},
};
#define N_BIN (sizeof bin_ops / sizeof bin_ops[0])

static bool in_words(const char *const *list, const char *s)
{
    for (size_t i = 0; list[i]; i++)
        if (!strcmp(list[i], s)) return true;
    return false;
}

const char *routine_run_expr_kind_name(int kind)
{
    static const char *const names[] = {"num", "flt",   "str",  "id",   "mem",    "idx", "un",   "bin",  "tern",
                                        "cast", "comma", "addr", "deref", "assign", "pre", "post", "call"};
    return kind >= 0 && (size_t)kind < sizeof names / sizeof names[0] ? names[kind] : "?";
}

/* ---- _tokenize ---- */

typedef struct {
    char kind;   /* n f i o s */
    int64_t num; /* n */
    CalcSym s;   /* f i o: the text; s: unused */
    size_t at, end; /* the token's place in the stripped text */
} Tok;
typedef VEC(Tok) TokVec;

static CalcArena *expr_arena(void)
{
    static CalcArena *a;
    if (!a) a = calc_arena_new();
    return a;
}

/* RS_OK, RS_UNKNOWN or RS_INTERNAL (a ValueError of ct._number) */
static RrStatus tokenize(const char *raw, TokVec *out, char **kept)
{
    char *text = util_py_strip(raw);
    size_t len = strlen(text), pos = 0;
    RrStatus st = RS_OK;
    while (pos < len) {
        PyReMatch *m = pyre_match(tok_re(), text, pos, PYRE_END);
        Tok t = {0};
        if (!m || (size_t)pyre_m_end(m, 0) == pos) {
            size_t n = len - pos < 20 ? len - pos : 20;
            pyre_match_free(m);
            st = rr_unknown("cannot read `%.*s`", (int)n, text + pos);
            break;
        }
        if (pyre_m_start(m, 1) >= 0) {
            char *num = pyre_m_group(m, 1), *suf = pyre_m_group(m, 2);
            bool has_f = strchr(suf, 'f') || strchr(suf, 'F');
            bool hex = num[0] == '0' && (num[1] == 'x' || num[1] == 'X');
            if (strchr(num, '.') || (has_f && !hex)) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s%s", num, suf);
                t.kind = 'f';
                t.s = calc_sym(sb.s);
                sb_free(&sb);
            } else {
                t.kind = 'n';
                if (!code_timing_number(num, &t.num)) st = rr_internal("ValueError", "invalid literal for int() with base 8: '%s'", num);
            }
            free(num);
            free(suf);
        } else if (pyre_m_start(m, 3) >= 0) {
            char *g = pyre_m_group(m, 3);
            t.kind = 'i';
            t.s = calc_sym(g);
            free(g);
        } else if (pyre_m_start(m, 4) >= 0) {
            char *g = pyre_m_group(m, 4);
            t.kind = 'o';
            t.s = calc_sym(g);
            free(g);
        } else if (pyre_m_start(m, 5) >= 0) {
            ptrdiff_t s = pyre_m_start(m, 5), e = pyre_m_end(m, 5);
            t.kind = 'n';
            t.num = e - s == 3 ? (unsigned char)text[s + 1] : 0;
        } else {
            t.kind = 's';
        }
        t.at = pos;
        while (t.at < len && isspace((unsigned char)text[t.at])) t.at++;
        pos = (size_t)pyre_m_end(m, 0);
        t.end = pos;
        pyre_match_free(m);
        if (st != RS_OK) break;
        VEC_PUSH(out, t);
    }
    if (kept) *kept = text;
    else free(text);
    return st;
}

/* ---- _ExprParser ---- */

typedef struct {
    const TokVec *t;
    size_t i;
    bool failed; /* routine_run_err holds the Unknown */
    const char *src; /* the stripped text the tokens index */
} Parser;

/* The source text of tokens [from, to), kept in the trees' arena (an operand's own text for a reason). */
static const char *span_text(const Parser *p, size_t from, size_t to)
{
    size_t a, b;
    char *s;
    if (!p->src || from >= to || to > p->t->n) return NULL;
    a = p->t->v[from].at;
    b = p->t->v[to - 1].end;
    s = calc_arena_alloc(expr_arena(), b - a + 1);
    memcpy(s, p->src + a, b - a);
    s[b - a] = 0;
    return s;
}

static const Tok *peek(const Parser *p, size_t k) { return p->i + k < p->t->n ? &p->t->v[p->i + k] : NULL; }

static bool is_op(const Tok *t, const char *o) { return t && t->kind == 'o' && !strcmp(t->s, o); }

/* self.op(*ops): the operator taken, or NULL */
static CalcSym take_op(Parser *p, const char *const *ops)
{
    const Tok *t = peek(p, 0);
    if (t && t->kind == 'o' && in_words(ops, t->s)) {
        p->i++;
        return t->s;
    }
    return NULL;
}

static CalcSym take1(Parser *p, const char *o)
{
    const char *ops[2] = {o, NULL};
    return take_op(p, ops);
}

static const RrExpr *fail(Parser *p, RrStatus st)
{
    (void)st;
    p->failed = true;
    return NULL;
}

static bool need(Parser *p, const char *o)
{
    if (take1(p, o)) return true;
    rr_unknown("expected %s", o);
    p->failed = true;
    return false;
}

static RrExpr *node(int kind)
{
    RrExpr *e = calc_arena_alloc(expr_arena(), sizeof *e);
    e->kind = (uint8_t)kind;
    return e;
}

typedef VEC(const RrExpr *) ExprVec;

static const RrExpr **arena_items(const ExprVec *v)
{
    const RrExpr **items = calc_arena_alloc(expr_arena(), v->n * sizeof *items);
    if (v->n) memcpy(items, v->v, v->n * sizeof *items);
    return items;
}

static const RrExpr *p_comma(Parser *p);
static const RrExpr *p_assign(Parser *p);
static const RrExpr *p_unary(Parser *p);

static const RrExpr *p_comma(Parser *p)
{
    const RrExpr *e = p_assign(p);
    ExprVec items = {0};
    RrExpr *c;
    if (!e) return NULL;
    if (!is_op(peek(p, 0), ",")) return e;
    VEC_PUSH(&items, e);
    while (take1(p, ",")) {
        const RrExpr *x = p_assign(p);
        if (!x) {
            VEC_FREE(&items);
            return NULL;
        }
        VEC_PUSH(&items, x);
    }
    c = node(RX_COMMA);
    c->items = arena_items(&items);
    c->n = items.n;
    VEC_FREE(&items);
    return c;
}

static const RrExpr *p_binary(Parser *p, size_t lvl);

static const RrExpr *p_ternary(Parser *p)
{
    const RrExpr *c = p_binary(p, 0), *a, *b;
    RrExpr *t;
    if (!c) return NULL;
    if (!take1(p, "?")) return c;
    if (!(a = p_comma(p)) || !need(p, ":") || !(b = p_ternary(p))) return NULL;
    t = node(RX_TERN);
    t->a = c;
    t->b = a;
    t->c = b;
    return t;
}

static const RrExpr *p_assign(Parser *p)
{
    const RrExpr *lhs = p_ternary(p), *rhs;
    const Tok *t;
    RrExpr *e;
    if (!lhs) return NULL;
    t = peek(p, 0);
    if (!t || t->kind != 'o' || !in_words(assign_ops, t->s)) return lhs;
    p->i++;
    if (!(rhs = p_assign(p))) return NULL;
    e = node(RX_ASSIGN);
    e->s = t->s;
    e->a = lhs;
    e->b = rhs;
    return e;
}

static const RrExpr *p_binary(Parser *p, size_t lvl)
{
    const RrExpr *e;
    size_t from = p->i;
    if (lvl == N_BIN) return p_unary(p);
    if (!(e = p_binary(p, lvl + 1))) return NULL;
    for (;;) {
        size_t op_at = p->i;
        CalcSym o = take_op(p, bin_ops[lvl]);
        const RrExpr *r;
        RrExpr *b;
        bool logic = o && (!strcmp(o, "&&") || !strcmp(o, "||"));
        if (!o) return e;
        if (!(r = p_binary(p, lvl + 1))) return NULL;
        b = node(RX_BIN);
        b->s = o;
        b->a = e;
        b->b = r;
        if (logic) { /* the operands' own text, for a branch the run cannot take */
            b->ta = span_text(p, from, op_at);
            b->tb = span_text(p, op_at + 1, p->i);
        }
        e = b;
    }
}

static bool is_cast(const Parser *p)
{
    bool saw = false;
    if (!is_op(peek(p, 0), "(")) return false;
    for (size_t k = 1;; k++) {
        const Tok *t = peek(p, k);
        PyReMatch *m;
        if (!t) return false;
        if (t->kind == 'i' && (in_words(type_words, t->s) || ((m = pyre_match(rr_local_w_re(), t->s, 0, PYRE_END)) != NULL && (pyre_match_free(m), true))))
            saw = true;
        else if (is_op(t, "*"))
            ;
        else if (is_op(t, ")"))
            return saw;
        else
            return false;
    }
}

/* The text of a token as the Python's p[1] prints it (the cast's words are the tokens' second items). */
static CalcSym tok_text(const Tok *t)
{
    char buf[32];
    if (t->kind == 'n') {
        snprintf(buf, sizeof buf, "%lld", (long long)t->num);
        return calc_sym(buf);
    }
    return t->s ? t->s : calc_sym("");
}

static const RrExpr *p_postfix(Parser *p);

static const RrExpr *p_unary(Parser *p)
{
    const Tok *t = peek(p, 0);
    const RrExpr *x;
    RrExpr *e;
    if (!t) {
        rr_unknown("expression ends early");
        return fail(p, RS_UNKNOWN);
    }
    if (t->kind == 'o') {
        if (is_op(t, "!") || is_op(t, "~") || is_op(t, "-") || is_op(t, "+") || is_op(t, "++") || is_op(t, "--")) {
            int kind = is_op(t, "++") || is_op(t, "--") ? RX_PRE : RX_UN;
            p->i++;
            if (!(x = p_unary(p))) return NULL;
            e = node(kind);
            e->s = t->s;
            e->a = x;
            return e;
        }
        if (is_op(t, "&") || is_op(t, "*")) {
            int kind = is_op(t, "&") ? RX_ADDR : RX_DEREF;
            p->i++;
            if (!(x = p_unary(p))) return NULL;
            e = node(kind);
            e->a = x;
            return e;
        }
        if (is_cast(p)) {
            VEC(CalcSym) words = {0};
            p->i++;
            while (!take1(p, ")")) {
                VEC_PUSH(&words, tok_text(peek(p, 0)));
                p->i++;
            }
            if (!(x = p_unary(p))) {
                VEC_FREE(&words);
                return NULL;
            }
            e = node(RX_CAST);
            e->words = calc_arena_alloc(expr_arena(), words.n * sizeof *e->words);
            if (words.n) memcpy(e->words, words.v, words.n * sizeof *e->words);
            e->nwords = words.n;
            e->a = x;
            VEC_FREE(&words);
            return e;
        }
    }
    if (t->kind == 'i' && !strcmp(t->s, "sizeof")) {
        rr_unknown("sizeof");
        return fail(p, RS_UNKNOWN);
    }
    return p_postfix(p);
}

static const RrExpr *p_primary(Parser *p)
{
    const Tok *t = peek(p, 0);
    RrExpr *e;
    if (!t) {
        rr_unknown("expression ends early");
        return fail(p, RS_UNKNOWN);
    }
    p->i++;
    switch (t->kind) {
    case 'n':
        e = node(RX_NUM);
        e->num = t->num;
        return e;
    case 'f':
        e = node(RX_FLT);
        e->s = t->s;
        return e;
    case 's': return node(RX_STR);
    case 'i':
        e = node(RX_ID);
        e->s = t->s;
        return e;
    default:
        if (is_op(t, "(")) {
            const RrExpr *x = p_comma(p);
            if (!x || !need(p, ")")) return NULL;
            return x;
        }
        rr_unknown("unexpected `%s`", t->s);
        return fail(p, RS_UNKNOWN);
    }
}

static const RrExpr *p_postfix(Parser *p)
{
    const RrExpr *e = p_primary(p);
    if (!e) return NULL;
    for (;;) {
        const Tok *t;
        RrExpr *x;
        if (take1(p, "(")) {
            ExprVec args = {0};
            if (!take1(p, ")")) {
                const RrExpr *a = p_assign(p);
                if (!a) return NULL;
                VEC_PUSH(&args, a);
                while (take1(p, ",")) {
                    if (!(a = p_assign(p))) {
                        VEC_FREE(&args);
                        return NULL;
                    }
                    VEC_PUSH(&args, a);
                }
                if (!need(p, ")")) {
                    VEC_FREE(&args);
                    return NULL;
                }
            }
            x = node(RX_CALL);
            x->a = e;
            x->items = arena_items(&args);
            x->n = args.n;
            VEC_FREE(&args);
            e = x;
        } else if (take1(p, "[")) {
            size_t from = p->i;
            const RrExpr *idx = p_comma(p);
            const char *text = span_text(p, from, p->i);
            if (!idx || !need(p, "]")) return NULL;
            x = node(RX_IDX);
            x->a = e;
            x->b = idx;
            x->tb = text; /* the index's own text, for a reason */
            e = x;
        } else if (is_op(peek(p, 0), "->") || is_op(peek(p, 0), ".")) {
            bool arrow = is_op(peek(p, 0), "->");
            const Tok *n;
            p->i++;
            n = peek(p, 0);
            if (!n || n->kind != 'i') {
                rr_unknown("member name expected");
                return fail(p, RS_UNKNOWN);
            }
            p->i++;
            x = node(RX_MEM);
            if (!arrow && e->kind == RX_MEM) {
                StrBuf sb;
                sb_init(&sb);
                sb_printf(&sb, "%s.%s", e->s, n->s);
                x->a = e->a;
                x->s = calc_sym(sb.s);
                sb_free(&sb);
            } else {
                x->a = e;
                x->s = n->s;
            }
            e = x;
        } else if ((t = peek(p, 0)) && (is_op(t, "++") || is_op(t, "--"))) {
            p->i++;
            x = node(RX_POST);
            x->s = t->s;
            x->a = e;
            e = x;
        } else {
            return e;
        }
    }
}

/* ---- parse_expr ---- */

typedef struct {
    const RrExpr *tree;
    char *why; /* the Unknown when tree is NULL */
} ExprHit;

RrStatus routine_run_parse_expr(const char *text, const RrExpr **out)
{
    static StrMap cache;
    static bool init;
    SmapVal v;
    ExprHit *hit;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    if (!smap_get(&cache, text, &v)) {
        TokVec toks = {0};
        char *src = NULL;
        RrStatus st = tokenize(text, &toks, &src);
        if (st == RS_INTERNAL) { /* the ValueError is not cached */
            VEC_FREE(&toks);
            free(src);
            return st;
        }
        hit = calc_arena_alloc(expr_arena(), sizeof *hit);
        if (st == RS_OK) {
            Parser p = {&toks, 0, false, src};
            const RrExpr *e = p_comma(&p);
            if (e && p.i != toks.n) {
                rr_unknown("trailing tokens");
                e = NULL;
            }
            hit->tree = e;
        }
        if (!hit->tree) hit->why = calc_arena_strdup(expr_arena(), routine_run_err.why ? routine_run_err.why : "");
        VEC_FREE(&toks);
        free(src);
        v = smap_val_p(hit);
        smap_set(&cache, text, v);
    }
    hit = v.p;
    if (!hit->tree) return rr_unknown("%s", hit->why);
    *out = hit->tree;
    return RS_OK;
}

/* ---- the text helpers ---- */

bool routine_run_is_float_text(const char *text)
{
    PyReMatch *m = pyre_search(pyre_cached("\\b(?:spd|acc|pos)\\.|\\d\\.\\d*f?\\b|\\bDOT_[XY]\\b", 0), text, 0, PYRE_END);
    pyre_match_free(m);
    return m != NULL;
}

/* As the Python: the items of a comma are a list, not a tuple, so _pure_expr does not look into them (rr_pure does:
 * `(i = 0, bit = 1)` is pure to _pure_expr and not to _pure). */
bool rr_pure_expr(const RrExpr *n)
{
    if (n->kind == RX_ASSIGN || n->kind == RX_PRE || n->kind == RX_POST || n->kind == RX_CALL) return false;
    return (!n->a || rr_pure_expr(n->a)) && (!n->b || rr_pure_expr(n->b)) && (!n->c || rr_pure_expr(n->c));
}

StrList routine_run_split_commas(const char *text)
{
    StrList out = {0};
    StrBuf cur;
    int depth = 0;
    sb_init(&cur);
    for (const char *p = text; *p; p++) {
        char ch = *p;
        if (ch == '(' || ch == '[' || ch == '{') depth++;
        else if (ch == ')' || ch == ']' || ch == '}') depth--;
        if (ch == ',' && depth == 0) {
            strlist_push(&out, cur.s ? cur.s : "");
            sb_free(&cur);
            sb_init(&cur);
        } else {
            sb_putc(&cur, ch);
        }
    }
    strlist_push(&out, cur.s ? cur.s : "");
    sb_free(&cur);
    return out;
}

const char *rr_logic_what(const RrExpr *n, bool left)
{
    bool is_and = !strcmp(n->s, "&&");
    const char *t = left ? n->ta : n->tb;
    if (t && *t) return t;
    return left ? (is_and ? "left of &&" : "left of ||") : (is_and ? "right of &&" : "right of ||");
}
