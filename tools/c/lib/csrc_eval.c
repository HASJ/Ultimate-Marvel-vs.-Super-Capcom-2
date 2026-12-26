/* csrc_eval: normalize_expr, the tokenizer, the parser, the evaluator and c_eval of tools/move_editor/csrc.py.
 *
 * Exceptions become statuses. The parser and the evaluator return 0 for a value, 1 for Unknown (the message in
 * EvErr.msg) and 2 for another Python exception (its name in EvErr.err). c_eval's `||`/`&&` fallback catches Unknown only.
 *
 * What C leaves undefined has no value here: a division by zero is Unknown "div0", a shift by a negative count Unknown "shift".
 * The walker follows both branches of an `if` it cannot decide, so an expression meets values the game never gives it
 * (`x - 24` with x still 0): a negative operand is a number like any other.
 *
 * Quirks kept from the Python:
 *   - `/` is int(a / b) on floats, `%` floors, `~v` is -v - 1.
 *   - A table entry is evaluated with c_eval on the same env, so a table that names itself recurses without end in Python
 *     (RecursionError); here the nesting depth is limited to CSRC_MAX_DEPTH and the program stops.
 *   - A name equal to "__tables__" gives the tables dict in Python. Here it is a TypeError status when the env has tables. */
#include <string.h>

#include "csrc.h"


/* ---- normalize_expr and the tokenizer ---- */

char *csrc_normalize_expr(const char *expr)
{
    const CsrcRegexes *r = csrc_res();
    char *e1 = pyre_sub(r->cast, "", expr, 0);
    char *e2 = pyre_sub(pyre_cached("\\b\\w+\\s*->\\s*", 0), "", e1, 0);
    char *e3 = pyre_sub(pyre_cached("(?<=\\w)\\s*\\.\\s*(?=[A-Za-z_])", 0), "_", e2, 0);
    char *out = util_py_strip(e3);
    free(e1);
    free(e2);
    free(e3);
    return out;
}

bool csrc_tokenize(const char *expr0, StrList *toks, char **msg)
{
    const CsrcRegexes *r = csrc_res();
    char *expr = util_py_strip(expr0);
    size_t pos = 0, len = strlen(expr);
    memset(toks, 0, sizeof *toks);
    while (pos < len) {
        PyReMatch *m = pyre_match(r->token, expr, pos, PYRE_END);
        char *tok;
        if (!m) {
            strlist_free(toks);
            *msg = expr;
            return false;
        }
        tok = pyre_m_group(m, 1);
        strlist_push(toks, tok);
        free(tok);
        pos = (size_t)pyre_m_end(m, 0);
        pyre_match_free(m);
    }
    free(expr);
    return true;
}

/* ---- the parser ---- */

typedef enum { OP_OROR, OP_ANDAND, OP_OR, OP_XOR, OP_AND, OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE, OP_SHL, OP_SHR, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD } Op;

/* _Parser.PREC, lowest precedence first. */
static const struct {
    const char *tok;
    int level;
    Op op;
} OPS[] = {
    {"||", 0, OP_OROR}, {"&&", 1, OP_ANDAND}, {"|", 2, OP_OR},  {"^", 3, OP_XOR}, {"&", 4, OP_AND},  {"==", 5, OP_EQ},
    {"!=", 5, OP_NE},   {"<", 6, OP_LT},      {"<=", 6, OP_LE}, {">", 6, OP_GT},  {">=", 6, OP_GE}, {"<<", 7, OP_SHL},
    {">>", 7, OP_SHR},  {"+", 8, OP_ADD},     {"-", 8, OP_SUB}, {"*", 9, OP_MUL}, {"/", 9, OP_DIV},  {"%", 9, OP_MOD},
};
#define PREC_LEVELS 10

typedef enum { N_NUM, N_VAR, N_IDX, N_UN, N_TERN, N_BIN } NodeKind;

typedef struct Node Node;
struct Node {
    NodeKind kind;
    int64_t num;
    char *name; /* N_VAR, N_IDX */
    char un;    /* N_UN: '-', '!', '~', '+' */
    Op op;      /* N_BIN */
    Node *a, *b, *c;
    Node **idx; /* N_IDX */
    size_t nidx;
};

static void node_free(Node *n)
{
    if (!n) return;
    node_free(n->a);
    node_free(n->b);
    node_free(n->c);
    for (size_t i = 0; i < n->nidx; i++) node_free(n->idx[i]);
    free(n->idx);
    free(n->name);
    free(n);
}

static Node *node_new(NodeKind kind)
{
    Node *n = util_xcalloc(1, sizeof *n);
    n->kind = kind;
    return n;
}

typedef struct {
    const StrList *t;
    size_t i;
    char *msg; /* the Unknown's message */
    int depth;
} Parser;

static Node *p_fail(Parser *p, const char *msg)
{
    free(p->msg);
    p->msg = util_xstrdup(msg);
    return NULL;
}

static const char *p_peek(const Parser *p)
{
    return p->i < p->t->n ? p->t->v[p->i] : NULL;
}

/* eat(tok): false (and the Unknown "syntax") when the next token is missing or is not `tok`. */
static bool p_eat(Parser *p, const char *tok)
{
    const char *cur = p_peek(p);
    if (cur == NULL || (tok != NULL && strcmp(cur, tok) != 0)) {
        p_fail(p, "syntax");
        return false;
    }
    p->i++;
    return true;
}

static void p_enter(Parser *p)
{
    if (++p->depth > CSRC_MAX_DEPTH) util_die("c_eval: expression nested deeper than %d levels (Python would raise RecursionError)", CSRC_MAX_DEPTH);
}

static Node *p_ternary(Parser *p);

static Node *p_primary(Parser *p)
{
    const char *tok = p_peek(p);
    if (!p_eat(p, NULL)) return NULL;
    if (!strcmp(tok, "(")) {
        Node *node = p_ternary(p);
        if (!node) return NULL;
        if (!p_eat(p, ")")) {
            node_free(node);
            return NULL;
        }
        return node;
    }
    /* an integer constant's U and L suffixes do not change its value */
    if (csrc_re_fullmatch("0[xX][0-9a-fA-F]+[uUlL]*", 0, tok) || csrc_re_fullmatch("\\d+[uUlL]*", 0, tok)) {
        char *digits = util_py_rstrip_chars(tok, "uUlL");
        bool hex = csrc_re_fullmatch("0[xX][0-9a-fA-F]+[uUlL]*", 0, tok);
        int64_t v = 0;
        Node *n = node_new(N_NUM);
        if (!util_py_int(digits, hex ? 16 : 10, &v)) util_die("c_eval: int() rejected the token %s", tok);
        free(digits);
        n->num = v;
        return n;
    }
    if (csrc_re_match("\\d", 0, tok)) return p_fail(p, "float");
    if (csrc_re_fullmatch("[A-Za-z_]\\w*", 0, tok)) {
        const char *next = p_peek(p);
        if (next && !strcmp(next, "(")) return p_fail(p, "call");
        if (next && !strcmp(next, "[")) {
            Node *n = node_new(N_IDX);
            n->name = util_xstrdup(tok);
            while ((next = p_peek(p)) != NULL && !strcmp(next, "[")) {
                Node *ix;
                p_eat(p, "[");
                ix = p_ternary(p);
                if (!ix || !p_eat(p, "]")) {
                    node_free(ix);
                    node_free(n);
                    return NULL;
                }
                n->idx = util_xrealloc(n->idx, (n->nidx + 1) * sizeof *n->idx);
                n->idx[n->nidx++] = ix;
            }
            return n;
        }
        {
            Node *n = node_new(N_VAR);
            n->name = util_xstrdup(tok);
            return n;
        }
    }
    return p_fail(p, tok);
}

static Node *p_unary(Parser *p)
{
    const char *tok = p_peek(p);
    Node *n, *inner;
    if (tok && tok[1] == '\0' && (tok[0] == '-' || tok[0] == '!' || tok[0] == '~' || tok[0] == '+')) {
        char c = tok[0];
        p_enter(p);
        p->i++;
        inner = p_unary(p);
        p->depth--;
        if (!inner) return NULL;
        n = node_new(N_UN);
        n->un = c;
        n->a = inner;
        return n;
    }
    return p_primary(p);
}

/* The operator that is the next token if it belongs to `level`, else -1. */
static int p_op_at(const Parser *p, int level)
{
    const char *cur = p_peek(p);
    if (!cur) return -1;
    for (size_t k = 0; k < sizeof OPS / sizeof OPS[0]; k++)
        if (OPS[k].level == level && !strcmp(OPS[k].tok, cur)) return (int)k;
    return -1;
}

static Node *p_binary(Parser *p, int level)
{
    Node *node;
    int k;
    if (level >= PREC_LEVELS) return p_unary(p);
    node = p_binary(p, level + 1);
    if (!node) return NULL;
    while ((k = p_op_at(p, level)) >= 0) {
        Node *rhs, *bin;
        p->i++;
        rhs = p_binary(p, level + 1);
        if (!rhs) {
            node_free(node);
            return NULL;
        }
        bin = node_new(N_BIN);
        bin->op = OPS[k].op;
        bin->a = node;
        bin->b = rhs;
        node = bin;
    }
    return node;
}

static Node *p_ternary(Parser *p)
{
    Node *cond, *a, *b, *n;
    const char *cur;
    p_enter(p);
    cond = p_binary(p, 0);
    p->depth--;
    if (!cond) return NULL;
    cur = p_peek(p);
    if (cur && !strcmp(cur, "?")) {
        p_enter(p);
        p->i++;
        a = p_ternary(p);
        if (!a || !p_eat(p, ":")) {
            node_free(a);
            node_free(cond);
            p->depth--;
            return NULL;
        }
        b = p_ternary(p);
        p->depth--;
        if (!b) {
            node_free(a);
            node_free(cond);
            return NULL;
        }
        n = node_new(N_TERN);
        n->a = cond;
        n->b = a;
        n->c = b;
        return n;
    }
    return cond;
}

/* _Parser.parse: NULL on Unknown. */
static Node *parse_tokens(Parser *p)
{
    Node *node = p_ternary(p);
    if (!node) return NULL;
    if (p_peek(p) != NULL) {
        node_free(node);
        return p_fail(p, "trailing");
    }
    return node;
}

/* ---- the evaluator ---- */

typedef struct {
    char *msg;       /* an Unknown's message, malloc'ed */
    const char *err; /* another exception's name */
} EvErr;

static int unknown(EvErr *e, const char *msg)
{
    free(e->msg);
    e->msg = util_xstrdup(msg);
    return 1;
}

static int raise_err(EvErr *e, const char *name)
{
    e->err = name;
    return 2;
}

static int g_eval_depth;
/* The layers of csrc_c_eval_layered: names looked up after env->vars, in order. They stay set across the nested calls of one
 * evaluation (a table entry is evaluated on the same env). */
static const StrMap *const *g_layers;
static size_t g_nlayers;

static int ev(const Node *n, const CEnv *env, EvErr *e, int64_t *out)
{
    int64_t a, b;
    int st;
    switch (n->kind) {
    case N_NUM:
        *out = n->num;
        return 0;
    case N_VAR: {
        SmapVal v;
        if (env->tables && !strcmp(n->name, CSRC_TABLES_KEY)) return raise_err(e, "TypeError");
        if (env->vars && smap_get(env->vars, n->name, &v)) {
            *out = v.i;
            return 0;
        }
        for (size_t k = 0; k < g_nlayers; k++) {
            if (g_layers[k] && smap_get(g_layers[k], n->name, &v)) {
                *out = v.i;
                return 0;
            }
        }
        return unknown(e, n->name);
    }
    case N_IDX: {
        SmapVal tv;
        const CItem *cur;
        CEvalResult r;
        if (!env->tables || !smap_get(env->tables, n->name, &tv)) return unknown(e, n->name);
        cur = tv.p;
        for (size_t k = 0; k < n->nidx; k++) {
            int64_t i;
            st = ev(n->idx[k], env, e, &i);
            if (st) return st;
            if (cur->text != NULL || i < 0 || i >= (int64_t)cur->n) return unknown(e, "index");
            cur = &cur->items[i];
        }
        if (cur->text == NULL) return unknown(e, "index");
        r = csrc_c_eval(cur->text, env);
        if (r.status == CEVAL_OK) {
            *out = r.value;
            return 0;
        }
        if (r.status == CEVAL_UNKNOWN) {
            free(e->msg);
            e->msg = r.msg;
            return 1;
        }
        return raise_err(e, r.err);
    }
    case N_UN: {
        int64_t v;
        st = ev(n->a, env, e, &v);
        if (st) return st;
        switch (n->un) {
        case '-': *out = util_sub(0, v); break;
        case '!': *out = v == 0; break;
        case '~': *out = ~v; break;
        default: *out = v; break;
        }
        return 0;
    }
    case N_TERN: {
        int64_t cond;
        st = ev(n->a, env, e, &cond);
        if (st) return st;
        return ev(cond ? n->b : n->c, env, e, out);
    }
    case N_BIN:
        break;
    }
    if (n->op == OP_ANDAND || n->op == OP_OROR) {
        st = ev(n->a, env, e, &a);
        if (st) return st;
        if (n->op == OP_ANDAND ? a == 0 : a != 0) {
            *out = n->op == OP_OROR;
            return 0;
        }
        st = ev(n->b, env, e, &b);
        if (st) return st;
        *out = b != 0;
        return 0;
    }
    st = ev(n->a, env, e, &a);
    if (st) return st;
    st = ev(n->b, env, e, &b);
    if (st) return st;
    if ((n->op == OP_DIV || n->op == OP_MOD) && b == 0) return unknown(e, "div0");
    if ((n->op == OP_SHL || n->op == OP_SHR) && b < 0) return unknown(e, "shift");
    switch (n->op) {
    case OP_OR: *out = a | b; break;
    case OP_XOR: *out = a ^ b; break;
    case OP_AND: *out = a & b; break;
    case OP_EQ: *out = a == b; break;
    case OP_NE: *out = a != b; break;
    case OP_LT: *out = a < b; break;
    case OP_LE: *out = a <= b; break;
    case OP_GT: *out = a > b; break;
    case OP_GE: *out = a >= b; break;
    case OP_SHL: *out = util_shl(a, b); break;
    case OP_SHR: *out = util_shr(a, b); break;
    case OP_ADD: *out = util_add(a, b); break;
    case OP_SUB: *out = util_sub(a, b); break;
    case OP_MUL: *out = util_mul(a, b); break;
    case OP_DIV: {
        const int64_t lim = (int64_t)1 << 53;
        if (a > lim || a < -lim || b > lim || b < -lim) util_die("c_eval: / on operands beyond 2^53 (%lld / %lld)", (long long)a, (long long)b);
        *out = (int64_t)((double)a / (double)b);
        break;
    }
    case OP_MOD: *out = util_py_mod(a, b); break;
    default: break;
    }
    return 0;
}

/* ---- c_eval ---- */

StrList csrc_split_logic(const char *text, const char *op)
{
    StrList parts = {0};
    int64_t depth = 0;
    size_t start = 0, i = 0, len = strlen(text), oplen = strlen(op);
    while (i < len) {
        char ch = text[i];
        if (ch == '(' || ch == '[' || ch == '{') {
            depth++;
        } else if (ch == ')' || ch == ']' || ch == '}') {
            depth--;
        } else if (depth == 0 && strncmp(text + i, op, oplen) == 0) {
            char *piece = util_xstrndup(text + start, i - start);
            char *s = util_py_strip(piece);
            strlist_push(&parts, s);
            free(s);
            free(piece);
            start = i + oplen;
            i += oplen - 1;
        }
        i++;
    }
    {
        char *s = util_py_strip(text + start);
        strlist_push(&parts, s);
        free(s);
    }
    return parts;
}

/* The try block of c_eval: tokenize, parse, evaluate `text`. */
static int eval_text(const char *text, const CEnv *env, EvErr *e, int64_t *out)
{
    StrList toks;
    char *msg = NULL;
    Parser p;
    Node *root;
    int st;
    if (!csrc_tokenize(text, &toks, &msg)) {
        free(e->msg);
        e->msg = msg;
        return 1;
    }
    if (toks.n == 0) {
        strlist_free(&toks);
        return unknown(e, "empty");
    }
    memset(&p, 0, sizeof p);
    p.t = &toks;
    root = parse_tokens(&p);
    if (!root) {
        free(e->msg);
        e->msg = p.msg;
        strlist_free(&toks);
        return 1;
    }
    st = ev(root, env, e, out);
    node_free(root);
    strlist_free(&toks);
    return st;
}

CEvalResult csrc_c_eval(const char *expr, const CEnv *env)
{
    CEvalResult res;
    EvErr e = {NULL, NULL};
    char *text;
    int64_t v = 0;
    int st;
    CEnv empty = {NULL, NULL};
    if (!env) env = &empty;
    if (++g_eval_depth > CSRC_MAX_DEPTH) util_die("c_eval: nested more than %d levels (Python would raise RecursionError)", CSRC_MAX_DEPTH);
    memset(&res, 0, sizeof res);
    text = csrc_normalize_expr(expr);
    st = eval_text(text, env, &e, &v);
    if (st == 1) {
        /* `0 && f(x)` and `1 || f(x)` are decided by the known operand even when the other cannot be evaluated */
        static const char *const ops[2] = {"||", "&&"};
        static const int decisive[2] = {1, 0};
        for (int k = 0; k < 2; k++) {
            StrList parts = csrc_split_logic(text, ops[k]);
            if (parts.n > 1) {
                for (size_t i = 0; i < parts.n; i++) {
                    CEvalResult r = csrc_c_eval(parts.v[i], env);
                    if (r.status == CEVAL_OK) {
                        if ((r.value != 0) == (decisive[k] != 0)) {
                            res.status = CEVAL_OK;
                            res.value = decisive[k];
                            strlist_free(&parts);
                            free(e.msg);
                            free(text);
                            g_eval_depth--;
                            return res;
                        }
                    } else if (r.status == CEVAL_ERROR) {
                        res.status = CEVAL_ERROR;
                        res.err = r.err;
                        strlist_free(&parts);
                        free(e.msg);
                        free(text);
                        g_eval_depth--;
                        return res;
                    } else {
                        free(r.msg);
                    }
                }
            }
            strlist_free(&parts);
        }
        res.status = CEVAL_UNKNOWN;
        res.msg = e.msg;
    } else if (st == 2) {
        res.status = CEVAL_ERROR;
        res.err = e.err;
    } else {
        res.status = CEVAL_OK;
        res.value = v;
    }
    free(text);
    g_eval_depth--;
    return res;
}

CEvalResult csrc_c_eval_layered(const char *expr, const CEnv *env, const StrMap *const *layers, size_t nlayers)
{
    const StrMap *const *saved = g_layers;
    size_t saved_n = g_nlayers;
    CEvalResult r;
    g_layers = layers;
    g_nlayers = nlayers;
    r = csrc_c_eval(expr, env);
    g_layers = saved;
    g_nlayers = saved_n;
    return r;
}

void csrc_eval_free(CEvalResult *r)
{
    free(r->msg);
    r->msg = NULL;
}
