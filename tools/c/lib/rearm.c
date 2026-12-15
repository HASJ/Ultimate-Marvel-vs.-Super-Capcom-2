/* rearm.c: the reader half of tools/move_editor/rearm.py (lines 1 to 542): Rearm, the re-arm sites of a file,
 * `_ShortCircuit` and `_Watch` as CtInterpHooks on code_timing's path runner, `rearms_in`, `normal_rearm` and
 * `normal_prm_clear`. See rearm.h. */
#include "rearm.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing_priv.h"
#include "input_log.h"
#include "move_catalog_src.h"
#include "pyre.h"

/* ---- unknown_log ---- */

CtLog rearm_unknown_log;

void rearm_log(const char *name, const char *text)
{
    CtLogLine l;
    l.name = util_xstrdup(name);
    l.text = util_xstrdup(text);
    VEC_PUSH(&rearm_unknown_log, l);
}

void rearm_log_clear(void)
{
    for (size_t i = 0; i < rearm_unknown_log.n; i++) {
        free(rearm_unknown_log.v[i].name);
        free(rearm_unknown_log.v[i].text);
    }
    VEC_FREE(&rearm_unknown_log);
}

static void rearm_logf(const char *name, const char *fmt, ...) UTIL_PRINTF(2, 3);
static void rearm_logf(const char *name, const char *fmt, ...)
{
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    rearm_log(name, sb.s);
    sb_free(&sb);
}

/* `except ct._REFUSALS as err`: str(err) for Unsupported, "internal: {err!r}" for the rest */
static void log_refusal(const char *name, CtStatus st)
{
    if (st == CT_UNSUPPORTED) {
        rearm_log(name, code_timing_err.text ? code_timing_err.text : "");
    } else {
        StrBuf sb;
        sb_init(&sb);
        if (st == CT_NOEVAL) sb_puts(&sb, "internal: _NoEval()");
        else sb_printf(&sb, "internal: %s", code_timing_err.repr ? code_timing_err.repr : "");
        rearm_log(name, sb.s);
        sb_free(&sb);
    }
    code_timing_err_clear();
}

/* int(s, 0): ValueError where Python raises it */
static CtStatus py_int0(const char *s, int64_t *out)
{
    if (!util_py_int(s, 0, out)) {
        char *r = code_timing_py_repr_str(s);
        StrBuf sb;
        CtStatus st;
        sb_init(&sb);
        sb_printf(&sb, "invalid literal for int() with base 0: %s", r);
        st = ct_internal("ValueError", sb.s);
        sb_free(&sb);
        free(r);
        return st;
    }
    return CT_OK;
}

/* ---- Rearm ---- */

const char *rearm_signal_name(RearmSignal s)
{
    switch (s) {
    case REARM_TYPE: return "type";
    case REARM_FLAG1: return "flag1";
    case REARM_PRM: return "prm";
    default: return "rival";
    }
}

static RearmSignal signal_of(const char *g) /* m.group(1) or "rival" */
{
    if (!g) return REARM_RIVAL;
    if (!strcmp(g, "type")) return REARM_TYPE;
    if (!strcmp(g, "flag1")) return REARM_FLAG1;
    return REARM_PRM;
}

void rearm_copy(Rearm *dst, const Rearm *src)
{
    *dst = *src;
    dst->values = NULL;
    if (src->n_values) {
        dst->values = util_xmalloc(src->n_values * sizeof *dst->values);
        memcpy(dst->values, src->values, src->n_values * sizeof *dst->values);
    }
}

void rearm_free(Rearm *r)
{
    free(r->values);
    r->values = NULL;
    r->n_values = 0;
}

void rearm_list_free(RearmList *l)
{
    for (size_t i = 0; i < l->n; i++) rearm_free(&l->v[i]);
    VEC_FREE(l);
}

int64_t rearm_field_value(const CGFrame *fr, RearmSignal signal)
{
    switch (signal) {
    case REARM_TYPE: return fr->ftype & 0xFF;
    case REARM_FLAG1: return fr->flag1 & 0xFF;
    case REARM_PRM: return fr->prm & 0xFF;
    default: return (fr->rival >> 8) & 0xFF;
    }
}

bool rearm_fires(const Rearm *r, const CGFrame *fr)
{
    int64_t v = rearm_field_value(fr, r->signal);
    if (r->has_values) {
        for (size_t i = 0; i < r->n_values; i++)
            if (r->values[i] == v) return true;
        return false;
    }
    return (v & r->mask) != 0;
}

/* ---- NML_GROUPS, STANCE ---- */

static const int64_t NML_GROUPS[6][4] = {
    {7, 0, 0, 0}, {8, 0, 1, 0}, {9, 1, 0, 0}, {10, 1, 1, 0}, {11, 2, 0, 1}, {12, 2, 1, 1},
};
static const char *const STANCE_NAMES[3] = {"STANCE_STAND", "STANCE_CROUCH", "STANCE_AIR"};
#define STANCE_AIR 2

bool rearm_nml_group(int64_t group, int64_t *stance, int64_t *pk, int64_t *atck_type)
{
    for (size_t i = 0; i < 6; i++)
        if (NML_GROUPS[i][0] == group) {
            *stance = NML_GROUPS[i][1];
            *pk = NML_GROUPS[i][2];
            *atck_type = NML_GROUPS[i][3];
            return true;
        }
    return false;
}

/* ---- the regexes ---- */

#define NUM_RE "(0[xX][0-9a-fA-F]+|\\d+)[uUlL]*"
#define FIELD_PAT "(?:pl_w->cg_(type|flag1|prm)|HI_BYTE\\(pl_w->cg_rival\\))"

static PyRe *reset_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*(?:HIT_RESET\\s*\\(\\s*pl_w\\s*\\)|pl_w->hit_flag\\s*=(?!=)(?:[^;]*=)?\\s*0\\s*)\\s*$", 0);
    return re;
}

static PyRe *prm_clear_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*pl_w->cg_prm\\s*=\\s*0\\s*$", 0);
    return re;
}

static PyRe *field_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("pl_w->cg_(type|flag1|prm)\\b|HI_BYTE\\(\\s*pl_w->cg_rival\\s*\\)", 0);
    return re;
}

/* ---- the re-arm sites of a file ---- */

typedef struct Site {
    const CtNode *node;
    const char *func; /* interned */
    int64_t line;
    bool has_rearm;
    Rearm rearm;
    StrList others;
} Site;
typedef VEC(Site) SiteVec;

static void sites_free(SiteVec *s)
{
    for (size_t i = 0; i < s->n; i++) {
        if (s->v[i].has_rearm) rearm_free(&s->v[i].rearm);
        strlist_free(&s->v[i].others);
    }
    VEC_FREE(s);
}

/* _squeeze: *out malloc'ed */
static CtStatus squeeze(const char *text, char **out)
{
    char *t = pyre_sub(pyre_cached("\\s+", 0), "", text, 0);
    *out = NULL;
    while (t[0] == '(') {
        int64_t c;
        size_t n = strlen(t);
        CtStatus st = ct_match_close(t, 0, &c);
        char *u;
        if (st != CT_OK) {
            free(t);
            return st;
        }
        if (c != (int64_t)n - 1) break;
        u = util_xmalloc(n - 1);
        memcpy(u, t + 1, n - 2);
        u[n - 2] = 0;
        free(t);
        t = u;
    }
    *out = t;
    return CT_OK;
}

/* (signal, mask, values) */
typedef struct Mark {
    RearmSignal signal;
    int64_t mask;
    bool has_values;
    size_t n_values;
    int64_t *values; /* malloc'ed */
} Mark;

/* _mark_term: *has false for None */
static CtStatus mark_term(const char *term, bool *has, Mark *out)
{
    char *t;
    PyReMatch *m;
    CtStatus st = squeeze(term, &t);
    memset(out, 0, sizeof *out);
    *has = false;
    if (st != CT_OK) return st;
    m = pyre_fullmatch(pyre_cached(FIELD_PAT, 0), t, 0, PYRE_END);
    if (m) {
        char *g = pyre_m_group(m, 1);
        out->signal = signal_of(g);
        out->mask = 0xFF;
        *has = true;
        free(g);
        pyre_match_free(m);
        free(t);
        return CT_OK;
    }
    m = pyre_fullmatch(pyre_cached(FIELD_PAT "&" NUM_RE, 0), t, 0, PYRE_END);
    if (m) {
        char *g = pyre_m_group(m, 1), *n = pyre_m_group(m, 2);
        int64_t bits;
        st = py_int0(n, &bits);
        if (st == CT_OK && bits) {
            out->signal = signal_of(g);
            out->mask = bits;
            *has = true;
        }
        free(g);
        free(n);
        pyre_match_free(m);
        free(t);
        return st;
    }
    m = pyre_fullmatch(pyre_cached(FIELD_PAT "==" NUM_RE, 0), t, 0, PYRE_END);
    if (m) {
        char *g = pyre_m_group(m, 1), *n = pyre_m_group(m, 2);
        int64_t v;
        st = py_int0(n, &v);
        if (st == CT_OK) {
            out->signal = signal_of(g);
            out->mask = 0xFF;
            out->has_values = true;
            out->n_values = 1;
            out->values = util_xmalloc(sizeof *out->values);
            out->values[0] = v;
            *has = true;
        }
        free(g);
        free(n);
        pyre_match_free(m);
        free(t);
        return st;
    }
    free(t);
    return CT_OK;
}

static void mark_free(Mark *m)
{
    free(m->values);
    memset(m, 0, sizeof *m);
}

static const char *field_text(RearmSignal s) /* _field_text */
{
    switch (s) {
    case REARM_TYPE: return "pl_w->cg_type";
    case REARM_FLAG1: return "pl_w->cg_flag1";
    case REARM_PRM: return "pl_w->cg_prm";
    default: return "HI_BYTE(pl_w->cg_rival)";
    }
}

/* A run of statements: a block's items, or one statement (_flat), or a slice of items (_tail). */
typedef struct Items {
    CtNode *const *v;
    size_t n;
    CtNode *one[1];
} Items;

static void flat(const CtNode *n, Items *out) /* _flat */
{
    out->n = 0;
    out->v = out->one;
    if (!n) return;
    if (n->kind == CTK_BLOCK) {
        out->v = n->items.v;
        out->n = n->items.n;
        return;
    }
    out->one[0] = (CtNode *)n;
    out->n = 1;
}

static void tail(const CtNode *block, size_t start, Items *out) /* _tail */
{
    size_t k = start;
    while (k < block->items.n) {
        CtKind kd = block->items.v[k]->kind;
        if (kd == CTK_BREAK || kd == CTK_RETURN || kd == CTK_CASE || kd == CTK_DEFAULT) break;
        k++;
    }
    out->v = block->items.v + (start < block->items.n ? start : block->items.n);
    out->n = k > start ? k - start : 0;
}

static bool consts_look(void *ctx, const char *name, int64_t *out)
{
    SmapVal v;
    if (!ctx || !smap_get(ctx, name, &v)) return false;
    *out = v.i;
    return true;
}

/* _rearm_of: *has false for None. The mark's values are copied. */
static CtStatus rearm_of(const Items *items, const Mark *mark, const StrMap *consts, const char *func, int64_t line,
                         bool *has, Rearm *out)
{
    const char *field = field_text(mark->signal);
    RearmAtckKind kind = REARM_ATCK_NONE;
    int64_t atck = 0, read_at = -1, cleared_at = -1;
    char *eq0, *esc, *pat;
    StrBuf sb;
    PyRe *clear_re;
    CtStatus st = CT_OK;
    *has = false;
    memset(out, 0, sizeof *out);
    sb_init(&sb);
    sb_printf(&sb, "%s=0", field);
    eq0 = sb_take(&sb);
    esc = pyre_escape(field);
    sb_printf(&sb, "%s&=" NUM_RE, esc);
    pat = sb_take(&sb);
    sb_free(&sb);
    clear_re = pyre_cached(pat, 0);
    free(pat);
    free(esc);
    for (size_t k = 0; k < items->n; k++) {
        const CtNode *it = items->v[k];
        StrList parts;
        bool none = false;
        if (it->kind != CTK_EXPR) {
            CtNodeRefs refs = {0};
            ct_walk_nodes(it, &refs);
            for (size_t i = 0; i < refs.n && !none; i++) {
                if (refs.v[i]->kind == CTK_EXPR) {
                    PyReMatch *m = pyre_search(pyre_cached("\\bpl_w->atck_no\\s*=(?!=)", 0), refs.v[i]->text, 0, PYRE_END);
                    if (m) {
                        none = true;
                        pyre_match_free(m);
                    }
                }
            }
            VEC_FREE(&refs);
            if (none) goto none;
            continue;
        }
        parts = ct_split_top(it->text, ',');
        for (size_t p = 0; p < parts.n && !none && st == CT_OK; p++) {
            char *t;
            PyReMatch *m;
            st = squeeze(parts.v[p], &t);
            if (st != CT_OK) break;
            if (!strcmp(t, eq0)) cleared_at = (int64_t)k;
            m = pyre_fullmatch(clear_re, t, 0, PYRE_END);
            if (m && !mark->has_values) {
                char *g = pyre_m_group(m, 1);
                int64_t v;
                st = py_int0(g, &v);
                free(g);
                if (st == CT_OK && !(v & mark->mask)) cleared_at = (int64_t)k;
            }
            if (m) pyre_match_free(m);
            if (st != CT_OK) {
                free(t);
                break;
            }
            m = pyre_fullmatch(pyre_cached("pl_w->atck_no=(.+)", 0), t, 0, PYRE_END);
            if (m) {
                char *rhs = pyre_m_group(m, 1);
                PyReMatch *f;
                if (!strcmp(rhs, field)) {
                    kind = REARM_ATCK_SIGNAL;
                    read_at = (int64_t)k;
                } else if ((f = pyre_search(field_re(), rhs, 0, PYRE_END)) != NULL) {
                    pyre_match_free(f);
                    none = true;
                } else {
                    int64_t v;
                    if (!code_timing_evaluate(rhs, consts_look, (void *)consts, &v)) none = true;
                    else {
                        kind = REARM_ATCK_NO;
                        atck = v;
                    }
                }
                free(rhs);
                pyre_match_free(m);
            }
            free(t);
        }
        strlist_free(&parts);
        if (st != CT_OK) {
            free(eq0);
            return st;
        }
        if (none) goto none;
    }
    free(eq0);
    if (cleared_at < 0 || (read_at >= 0 && cleared_at < read_at)) return CT_OK;
    out->signal = mark->signal;
    out->mask = mark->mask;
    out->atck_kind = kind;
    out->atck = atck;
    out->late = 0;
    out->line = line;
    out->func = func;
    out->has_values = mark->has_values;
    out->n_values = mark->n_values;
    if (mark->n_values) {
        out->values = util_xmalloc(mark->n_values * sizeof *out->values);
        memcpy(out->values, mark->values, mark->n_values * sizeof *out->values);
    }
    *has = true;
    return CT_OK;
none:
    free(eq0);
    return CT_OK;
}

/* one (node, i) or (node, part) of the chain */
typedef struct Link {
    const CtNode *n;
    bool is_idx;
    size_t idx;
    const CtNode *part;
} Link;
typedef VEC(Link) Chain;

static void site_unknown(Site *s, const CtNode *node, const char *func)
{
    memset(s, 0, sizeof *s);
    s->node = node;
    s->func = func;
    s->line = node->line;
}

static void site_set(Site *s, const CtNode *node, const char *func, bool has, Rearm *r)
{
    if (!has) return; /* the unknown site stays */
    s->node = node;
    s->func = func;
    s->line = node->line;
    s->has_rearm = true;
    s->rearm = *r;
}

static bool flat_is_exit(const CtNode *a) /* [s.kind for s in _flat(a)] in (["break"], ["return"]) */
{
    Items f;
    flat(a, &f);
    return f.n == 1 && (f.v[0]->kind == CTK_BREAK || f.v[0]->kind == CTK_RETURN);
}

static int cmp_i64(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static CtStatus site_of(const CtNode *reset, const char *func, const StrMap *consts, const Chain *chain, Site *out)
{
    const CtNode *parent = NULL;
    bool is_idx = false;
    size_t idx = 0;
    CtStatus st;
    site_unknown(out, reset, func);
    if (chain->n) {
        parent = chain->v[chain->n - 1].n;
        is_idx = chain->v[chain->n - 1].is_idx;
        idx = chain->v[chain->n - 1].idx;
    }
    /* `if( !mark ) break ;` above the reset in the same statement list */
    if (parent && parent->kind == CTK_BLOCK && is_idx) {
        for (size_t k = idx; k-- > 0;) {
            const CtNode *it = parent->items.v[k];
            if (it->kind == CTK_CASE || it->kind == CTK_DEFAULT || it->kind == CTK_LABEL) break;
            if (it->kind == CTK_IF && !it->b && flat_is_exit(it->a)) {
                char *t;
                bool has = false, hr;
                Mark mark;
                Items tl;
                Rearm r;
                memset(&mark, 0, sizeof mark);
                st = squeeze(it->text, &t);
                if (st != CT_OK) return st;
                if (t[0] == '!') st = mark_term(t + 1, &has, &mark);
                free(t);
                if (st != CT_OK) return st;
                if (!has || mark.has_values) {
                    mark_free(&mark);
                    return CT_OK;
                }
                tail(parent, k + 1, &tl);
                st = rearm_of(&tl, &mark, consts, func, it->line, &hr, &r);
                mark_free(&mark);
                if (st != CT_OK) return st;
                site_set(out, it, func, hr, &r);
                return CT_OK;
            }
            if (it->kind != CTK_EXPR) break;
        }
    }
    /* a `case N:` of a `switch( field )` */
    if (chain->n >= 2 && parent && parent->kind == CTK_BLOCK && chain->v[chain->n - 2].n->kind == CTK_SWITCH) {
        const CtNode *sw = chain->v[chain->n - 2].n;
        VEC(size_t) labels = {0};
        bool has = false, bad, hr;
        Mark mark;
        int64_t *values;
        Items tl;
        Rearm r;
        if (!is_idx) util_die("rearm: a block reached by its branch");
        for (size_t k = idx; k-- > 0;) {
            const CtNode *it = parent->items.v[k];
            if (it->kind == CTK_CASE || it->kind == CTK_DEFAULT) VEC_PUSH(&labels, k);
            else if (labels.n || (it->kind != CTK_EXPR && it->kind != CTK_EMPTY)) break;
        }
        st = mark_term(sw->text, &has, &mark);
        if (st != CT_OK) {
            VEC_FREE(&labels);
            return st;
        }
        bad = !labels.n || !has || mark.mask != 0xFF || mark.has_values;
        for (size_t i = 0; i < labels.n && !bad; i++)
            if (parent->items.v[labels.v[i]]->kind == CTK_DEFAULT) bad = true;
        if (bad) {
            mark_free(&mark);
            VEC_FREE(&labels);
            return CT_OK;
        }
        values = util_xmalloc(labels.n * sizeof *values);
        for (size_t i = 0; i < labels.n; i++)
            if (!code_timing_evaluate(parent->items.v[labels.v[i]]->text, consts_look, (void *)consts, &values[i])) bad = true;
        if (bad) {
            free(values);
            mark_free(&mark);
            VEC_FREE(&labels);
            return CT_OK;
        }
        qsort(values, labels.n, sizeof *values, cmp_i64);
        mark_free(&mark);
        mark.mask = 0xFF;
        mark.has_values = true;
        mark.n_values = labels.n;
        mark.values = values;
        tail(parent, labels.v[0] + 1, &tl);
        st = rearm_of(&tl, &mark, consts, func, sw->line, &hr, &r);
        mark_free(&mark);
        VEC_FREE(&labels);
        if (st != CT_OK) return st;
        site_set(out, sw, func, hr, &r);
        return CT_OK;
    }
    /* the innermost `if` whose own branch holds the reset, with only blocks between them */
    {
        ptrdiff_t k = (ptrdiff_t)chain->n - 1;
        const Link *g;
        CtSpans spans = {0};
        StrList terms = {0};
        size_t nmarks = 0, mi = 0;
        bool has = false, hr;
        Mark mark;
        Items fl;
        Rearm r;
        while (k >= 0 && chain->v[k].n->kind == CTK_BLOCK) k--;
        if (k < 0) return CT_OK;
        g = &chain->v[k];
        if (g->n->kind != CTK_IF || g->is_idx || g->part != g->n->a) return CT_OK;
        if (!ct_and_terms(g->n->text, &spans)) {
            VEC_FREE(&spans);
            return CT_OK;
        }
        for (size_t i = 0; i < spans.n; i++) {
            PyReMatch *m;
            strlist_push_n(&terms, g->n->text + spans.v[i].a, (size_t)(spans.v[i].b - spans.v[i].a));
            m = pyre_search(field_re(), terms.v[i], 0, PYRE_END);
            if (m) {
                if (!nmarks) mi = i;
                nmarks++;
                pyre_match_free(m);
            }
        }
        VEC_FREE(&spans);
        if (nmarks != 1) {
            strlist_free(&terms);
            return CT_OK;
        }
        st = mark_term(terms.v[mi], &has, &mark);
        if (st != CT_OK || !has) {
            strlist_free(&terms);
            return st;
        }
        flat(g->n->a, &fl);
        st = rearm_of(&fl, &mark, consts, func, g->n->line, &hr, &r);
        mark_free(&mark);
        if (st != CT_OK || !hr) {
            strlist_free(&terms);
            return st;
        }
        site_set(out, g->n, func, hr, &r);
        for (size_t i = 0; i < terms.n; i++)
            if (i != mi) strlist_push(&out->others, terms.v[i]);
        strlist_free(&terms);
        return CT_OK;
    }
}

static CtStatus scan(const CtNode *n, const char *func, const StrMap *consts, Chain *chain, SiteVec *out, PyRe *pattern);

static CtStatus scan_one(const CtNode *n, const char *func, const StrMap *consts, Chain *chain, SiteVec *out, PyRe *pattern)
{
    if (n->kind == CTK_EXPR) {
        PyReMatch *m = pyre_match(pattern, n->text, 0, PYRE_END);
        if (m) {
            Site s;
            CtStatus st;
            pyre_match_free(m);
            st = site_of(n, func, consts, chain, &s);
            if (st != CT_OK) return st;
            VEC_PUSH(out, s);
            return CT_OK;
        }
    }
    return scan(n, func, consts, chain, out, pattern);
}

static CtStatus scan(const CtNode *n, const char *func, const StrMap *consts, Chain *chain, SiteVec *out, PyRe *pattern)
{
    CtStatus st;
    for (size_t i = 0; i < n->items.n; i++) {
        Link l = {n, true, i, NULL};
        VEC_PUSH(chain, l);
        st = scan_one(n->items.v[i], func, consts, chain, out, pattern);
        chain->n--;
        if (st != CT_OK) return st;
    }
    for (int p = 0; p < 2; p++) {
        const CtNode *part = p ? n->b : n->a;
        if (part) {
            Link l = {n, false, 0, part};
            VEC_PUSH(chain, l);
            st = scan_one(part, func, consts, chain, out, pattern);
            chain->n--;
            if (st != CT_OK) return st;
        }
    }
    return CT_OK;
}

/* _sites */
static CtStatus sites_of(const StrMap *funcs, const StrMap *consts, bool prm_clears, SiteVec *out)
{
    size_t it = 0;
    const char *name;
    SmapVal v;
    Chain chain = {0};
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    while (smap_next(funcs, &it, &name, &v)) {
        const CFunc *fn = v.p;
        char *text = csrc_func_text(fn);
        const CtNode *tree;
        bool skip;
        if (prm_clears) skip = !strstr(text, "cg_prm");
        else skip = !strstr(text, "hit_flag") && !strstr(text, "HIT_RESET");
        free(text);
        if (skip) continue;
        if (code_timing_tree(fn, &tree) != CT_OK) {
            code_timing_err_clear(); /* a routine the reader cannot parse: the run refuses it if a path reaches it */
            continue;
        }
        chain.n = 0;
        st = scan(tree, calc_sym(name), consts, &chain, out, prm_clears ? prm_clear_re() : reset_re());
        if (st != CT_OK) break;
    }
    VEC_FREE(&chain);
    return st;
}

/* ---- the run: _ShortCircuit and _Watch ---- */

static bool sc_value(void *ctx, const CtInterp *it, const char *text, const CtState *st, const CtFrame *fr, int64_t *out)
{
    char *t = util_py_strip(text);
    StrList q, c;
    bool settled = false;
    (void)ctx;
    while (t[0] == '(') {
        int64_t close;
        char *u;
        if (ct_match_close(t, 0, &close) != CT_OK) util_die("rearm: unbalanced brackets in a condition: %s", text);
        if (close != (int64_t)strlen(t) - 1) break;
        t[close] = 0;
        u = util_py_strip(t + 1);
        free(t);
        t = u;
    }
    q = ct_split_op(t, "?");
    c = ct_split_op(t, ",");
    if (q.n == 1 && c.n == 1) {
        StrList ors = ct_split_op(t, "||");
        if (ors.n > 1) {
            bool any_true = false, all_zero = true;
            for (size_t i = 0; i < ors.n; i++) {
                int64_t v;
                bool k = ct_interp_value_of(it, ors.v[i], st, fr, &v);
                if (k && v) any_true = true;
                if (!(k && v == 0)) all_zero = false;
            }
            strlist_free(&ors);
            strlist_free(&q);
            strlist_free(&c);
            free(t);
            if (any_true) {
                *out = 1;
                return true;
            }
            if (all_zero) {
                *out = 0;
                return true;
            }
            return ct_interp_value_base(it, text, st, fr, out);
        }
        strlist_free(&ors);
        {
            StrList ands = ct_split_op(t, "&&");
            if (ands.n > 1) {
                for (size_t i = 0; i < ands.n && !settled; i++) {
                    int64_t v;
                    if (ct_interp_value_of(it, ands.v[i], st, fr, &v) && v == 0) settled = true;
                }
            }
            strlist_free(&ands);
        }
    }
    strlist_free(&q);
    strlist_free(&c);
    free(t);
    if (settled) {
        *out = 0;
        return true;
    }
    return ct_interp_value_base(it, text, st, fr, out);
}

#define V_NO 1u
#define V_UNKNOWN 2u
#define V_AFTER 4u
#define V_BEFORE 8u

static const char ENDED[] = "the animation ran out and the routine set what follows";

typedef struct Watch {
    const SiteVec *sites;
    uint8_t *seen; /* site -> the verdicts (V_*) the paths that reached it showed */
    CalcSym ended;
} Watch;

static unsigned judge(const Watch *w, const CtInterp *it, const Site *site, const CtState *s, const CtFrame *fr)
{
    if (s->taint == w->ended) return V_NO;
    if (s->taint || s->cond || !site->has_rearm) return V_UNKNOWN;
    for (size_t i = 0; i < site->others.n; i++) {
        int64_t v;
        if (!ct_interp_value_of(it, site->others.v[i], s, fr, &v)) return V_UNKNOWN;
        if (!v) return V_NO;
    }
    return s->moved ? V_AFTER : V_BEFORE;
}

static void watch_run(void *ctx, CtInterp *it, const CtNode *n, const CtStates *states, const CtFrame *fr)
{
    Watch *w = ctx;
    for (size_t k = 0; k < w->sites->n; k++) {
        if (w->sites->v[k].node != n) continue;
        for (size_t i = 0; i < states->n; i++) w->seen[k] |= (uint8_t)judge(w, it, &w->sites->v[k], states->v[i], fr);
    }
}

static CtStatus watch_opaque(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                             const CtFrame *fr, CtStates *out)
{
    Watch *w = ctx;
    CtStates res = {0};
    CtStatus st;
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < states->n; i++) {
        CtState *s = states->v[i];
        CtStates one, r;
        one.v = &states->v[i];
        one.n = one.cap = 1;
        st = ct_interp_opaque_base(it, name, args, &one, fr, &r);
        if (st != CT_OK) {
            ct_states_free(it, &res);
            return st;
        }
        if (s->ended && !s->taint)
            for (size_t j = 0; j < r.n; j++)
                if (r.v[j]->taint) r.v[j]->taint = w->ended;
        for (size_t j = 0; j < r.n; j++) VEC_PUSH(&res, r.v[j]);
        VEC_FREE(&r);
    }
    st = ct_interp_uniq_states(it, &res);
    if (st != CT_OK) {
        ct_states_free(it, &res);
        return st;
    }
    *out = res;
    return CT_OK;
}

/* ---- the carried fields ---- */

typedef struct Env {
    size_t n;
    CtEnvEnt *e; /* sorted by key, as the state's env */
} Env;

static bool env_eq(const Env *a, const Env *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        if (a->e[i].key != b->e[i].key || a->e[i].known != b->e[i].known) return false;
        if (a->e[i].known && a->e[i].val != b->e[i].val) return false;
    }
    return true;
}

static Env carry(const CtState *s) /* _carry */
{
    Env out = {0, NULL};
    out.e = util_xmalloc((s->env.n ? s->env.n : 1) * sizeof *out.e);
    for (size_t i = 0; i < s->env.n; i++) {
        const char *k = s->env.v[i].key;
        if (!strncmp(k, CT_OBJ ".", 2) && strncmp(k, CT_OBJ ".cg_", 5)) out.e[out.n++] = s->env.v[i];
    }
    return out;
}

static bool rearm_write(CalcSym k) /* k in _REARM_WRITES */
{
    static CalcSym w[4];
    if (!w[0]) {
        w[0] = calc_sym(CT_OBJ ".atck_no");
        w[1] = calc_sym(CT_OBJ ".atck_attr");
        w[2] = calc_sym(CT_OBJ ".hit_flag");
        w[3] = calc_sym(CT_OBJ ".unk_1c4");
    }
    return k == w[0] || k == w[1] || k == w[2] || k == w[3];
}

static Env steer(const Env *e) /* _steer */
{
    Env out = {0, NULL};
    out.e = util_xmalloc((e->n ? e->n : 1) * sizeof *out.e);
    for (size_t i = 0; i < e->n; i++)
        if (!rearm_write(e->e[i].key)) out.e[out.n++] = e->e[i];
    return out;
}

static CtState *state_of(CtInterp *it, const Env *e) /* ct._State(dict(e)) */
{
    CtState *s = ct_state_new(it);
    for (size_t i = 0; i < e->n; i++) ct_state_set(s, e->e[i].key, e->e[i].known, e->e[i].val);
    return s;
}

/* (e, c, r) of the todo list and of seen_envs */
typedef struct Todo {
    Env e;
    bool c;
    size_t r;
} Todo;
typedef VEC(Todo) TodoVec;

static void todos_free(TodoVec *t)
{
    for (size_t i = 0; i < t->n; i++) free(t->v[i].e.e);
    VEC_FREE(t);
}

static bool todo_in(const TodoVec *t, const Todo *x)
{
    for (size_t i = 0; i < t->n; i++)
        if (t->v[i].c == x->c && t->v[i].r == x->r && env_eq(&t->v[i].e, &x->e)) return true;
    return false;
}

static Env env_dup(const Env *e)
{
    Env out;
    out.n = e->n;
    out.e = util_xmalloc((e->n ? e->n : 1) * sizeof *out.e);
    if (e->n) memcpy(out.e, e->e, e->n * sizeof *out.e);
    return out;
}

typedef struct Changed {
    size_t r;
    uint8_t *got;
} Changed;

#define PASSES 8 /* _PASSES */

bool rearm_rearms_in(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const char *set_entry,
                     const char *move_entry, int64_t nml_group, int64_t nml_no, int64_t lever, bool prm_clears,
                     RearmList *out)
{
    int64_t stance, pk, atck_type;
    StrMap cs;
    CtInterpHooks sc_hooks, w_hooks;
    CtInterp *it1 = NULL, *itw = NULL;
    CtState *init;
    CtStates finals = {0};
    CtStatus st;
    SiteVec sites = {0};
    Watch w;
    uint8_t *seen = NULL;
    VEC(Env) roots = {0};
    uint8_t *steady = NULL; /* roots.n rows of sites.n verdict sets */
    VEC(Changed) changed = {0};
    TodoVec todo = {0}, seen_envs = {0};
    bool done = false, ok = false;
    static CtNode no_mark; /* _NO_MARK: a mark no statement is */
    memset(out, 0, sizeof *out);
    if (!rearm_nml_group(nml_group, &stance, &pk, &atck_type) || !csrc_func_get(funcs, set_entry) ||
        !csrc_func_get(funcs, move_entry)) {
        rearm_log(move_entry, "no attack routine");
        return false;
    }
    if (stance == STANCE_AIR && !(consts && smap_get(consts, "JATK_ONE", NULL) && smap_get(consts, "JATK_P_MASK", NULL) &&
                                  smap_get(consts, "JATK_K_MASK", NULL))) {
        rearm_log(move_entry, "no jump attack allowance (include/pl_work.h:615-617)");
        return false;
    }
    if (consts) smap_copy(&cs, consts);
    else smap_init(&cs);
    for (int i = 0; i < 3; i++)
        if (!smap_get(&cs, STANCE_NAMES[i], NULL)) smap_set(&cs, STANCE_NAMES[i], smap_val_i(i));

    memset(&sc_hooks, 0, sizeof sc_hooks);
    sc_hooks.value = sc_value;
    it1 = ct_interp_new(funcs, tables, &cs, NULL, false, NULL, NULL);
    ct_interp_set_hooks(it1, &sc_hooks);
    init = ct_state_new(it1);
    ct_state_set(init, calc_sym(CT_OBJ ".pl_stance"), true, stance);
    ct_state_set(init, calc_sym(CT_OBJ ".atck_pk"), true, pk);
    ct_state_set(init, calc_sym(CT_OBJ ".atck_type"), true, atck_type);
    ct_state_set(init, calc_sym(CT_OBJ ".nml_no"), true, nml_no);
    ct_state_set(init, calc_sym(CT_OBJ ".atck_lever"), true, lever);
    ct_state_set(init, calc_sym(CT_OBJ ".atck_level"), true, nml_no == 2 ? 1 : 0);
    ct_state_set(init, calc_sym(CT_OBJ ".routine_2"), true, 0);
    ct_state_set(init, calc_sym(CT_OBJ ".routine_3"), true, 0);
    if (stance == STANCE_AIR) {
        SmapVal v;
        smap_get(consts, "JATK_ONE", &v);
        ct_state_set(init, calc_sym(CT_OBJ ".jump_atk_cnt"), true, v.i);
    }
    st = ct_interp_run_entry(it1, set_entry, init, &finals);
    ct_state_free(it1, init);
    if (st != CT_OK) goto refused;
    for (size_t i = 0; i < finals.n; i++) {
        Env e = carry(finals.v[i]);
        bool dup = false;
        for (size_t j = 0; j < roots.n && !dup; j++) dup = env_eq(&roots.v[j], &e);
        if (dup) free(e.e);
        else VEC_PUSH(&roots, e);
    }
    ct_states_free(it1, &finals);
    ct_interp_free(it1);
    it1 = NULL;

    st = sites_of(funcs, &cs, prm_clears, &sites);
    if (st != CT_OK) goto refused;
    w.sites = &sites;
    seen = util_xcalloc(sites.n ? sites.n : 1, 1);
    w.seen = seen;
    w.ended = calc_sym(ENDED);
    memset(&w_hooks, 0, sizeof w_hooks);
    w_hooks.ctx = &w;
    w_hooks.value = sc_value;
    w_hooks.run = watch_run;
    w_hooks.opaque_replace = watch_opaque;
    no_mark.kind = CTK_EMPTY;
    no_mark.text = (char *)"";
    itw = ct_interp_new(funcs, tables, &cs, NULL, false, NULL, &no_mark);
    ct_interp_set_hooks(itw, &w_hooks);
    steady = util_xcalloc((roots.n ? roots.n : 1) * (sites.n ? sites.n : 1), 1);
    for (size_t r = 0; r < roots.n; r++) {
        Todo t;
        t.e = env_dup(&roots.v[r]);
        t.c = false;
        t.r = r;
        VEC_PUSH(&todo, t);
    }
    for (int pass = 0; pass < PASSES && st == CT_OK; pass++) {
        TodoVec fresh = {0};
        for (size_t i = 0; i < todo.n; i++) {
            if (todo_in(&seen_envs, &todo.v[i])) continue;
            VEC_PUSH(&fresh, todo.v[i]);
            todo.v[i].e.e = NULL;
        }
        todos_free(&todo);
        if (!fresh.n) {
            done = true;
            break;
        }
        for (size_t i = 0; i < fresh.n; i++) {
            Todo t = fresh.v[i];
            t.e = env_dup(&fresh.v[i].e);
            VEC_PUSH(&seen_envs, t);
        }
        for (size_t i = 0; i < fresh.n && st == CT_OK; i++) {
            const Todo *x = &fresh.v[i];
            CtStates res;
            VEC(Env) outs = {0};
            Env se;
            bool forked = false;
            memset(w.seen, 0, sites.n ? sites.n : 1);
            init = state_of(itw, &x->e);
            st = ct_interp_run_entry(itw, move_entry, init, &res);
            ct_state_free(itw, init);
            if (st != CT_OK) break;
            for (size_t j = 0; j < res.n; j++)
                if (res.v[j]->taint != w.ended) VEC_PUSH(&outs, carry(res.v[j]));
            ct_states_free(itw, &res);
            if (x->c) {
                Changed ch;
                ch.r = x->r;
                ch.got = util_xcalloc(sites.n ? sites.n : 1, 1);
                for (size_t k = 0; k < sites.n; k++) ch.got[k] = (uint8_t)(w.seen[k] & ~V_NO);
                VEC_PUSH(&changed, ch);
            } else {
                for (size_t k = 0; k < sites.n; k++) steady[x->r * sites.n + k] |= (uint8_t)(w.seen[k] & ~V_NO);
            }
            /* forked: the outs leave more than one set of fields, the re-arm's own writes aside */
            if (outs.n > 1) {
                Env s0 = steer(&outs.v[0]);
                for (size_t j = 1; j < outs.n && !forked; j++) {
                    Env sj = steer(&outs.v[j]);
                    if (!env_eq(&s0, &sj)) forked = true;
                    free(sj.e);
                }
                free(s0.e);
            }
            se = steer(&x->e);
            for (size_t j = 0; j < outs.n; j++) {
                Todo t;
                bool differs = false;
                if (forked) {
                    Env so = steer(&outs.v[j]);
                    differs = !env_eq(&so, &se);
                    free(so.e);
                }
                t.e = outs.v[j];
                t.c = x->c || (forked && differs);
                t.r = x->r;
                VEC_PUSH(&todo, t);
            }
            free(se.e);
            VEC_FREE(&outs);
        }
        todos_free(&fresh);
    }
    if (st != CT_OK) goto refused;
    if (!done) {
        rearm_log(move_entry, "the routine keeps leaving new values");
        goto end;
    }
    /* the set routine's paths that lead to different re-arms */
    for (size_t r = 1; r < roots.n; r++) {
        const uint8_t *a = steady + r * sites.n, *b = steady;
        if (memcmp(a, b, sites.n)) {
            size_t k = sites.n;
            for (size_t i = 0; i < sites.n && k == sites.n; i++)
                if (!a[i] != !b[i]) k = i;
            for (size_t i = 0; i < sites.n && k == sites.n; i++)
                if (a[i]) k = i;
            rearm_logf(move_entry, "paths of the set routine disagree on the re-arms (%s:%lld)", sites.v[k].func,
                       (long long)sites.v[k].line);
            goto end;
        }
    }
    /* a re-arm an undecided change turns on or off */
    for (size_t i = 0; i < changed.n; i++) {
        const uint8_t *a = changed.v[i].got, *b = steady + changed.v[i].r * sites.n;
        for (size_t k = 0; k < sites.n; k++)
            if (a[k] != b[k]) {
                rearm_logf(move_entry, "a re-arm an undecided change turns on or off (%s:%lld)", sites.v[k].func,
                           (long long)sites.v[k].line);
                goto end;
            }
    }
    for (size_t k = 0; k < sites.n; k++) {
        unsigned v = roots.n ? steady[k] : 0;
        Rearm r;
        if (!v) continue;
        if ((v & V_UNKNOWN) || (v & (v - 1))) {
            const char *why = sites.v[k].has_rearm ? "a re-arm on an undecided path" : "a reset the reader does not tie to a mark";
            rearm_logf(move_entry, "%s (%s:%lld)", why, sites.v[k].func, (long long)sites.v[k].line);
            rearm_list_free(out);
            goto end;
        }
        rearm_copy(&r, &sites.v[k].rearm);
        r.late = (v & V_BEFORE) ? 1 : 0;
        VEC_PUSH(out, r);
    }
    /* sorted by (func, line), stable */
    for (size_t i = 1; i < out->n; i++) {
        Rearm x = out->v[i];
        size_t j = i;
        while (j > 0) {
            const Rearm *p = &out->v[j - 1];
            int c = strcmp(p->func, x.func);
            if (c < 0 || (c == 0 && p->line <= x.line)) break;
            out->v[j] = out->v[j - 1];
            j--;
        }
        out->v[j] = x;
    }
    ok = true;
    goto end;
refused:
    log_refusal(move_entry, st);
end:
    if (it1) {
        ct_states_free(it1, &finals);
        ct_interp_free(it1);
    }
    if (itw) ct_interp_free(itw);
    free(seen);
    sites_free(&sites);
    for (size_t i = 0; i < roots.n; i++) free(roots.v[i].e);
    VEC_FREE(&roots);
    free(steady);
    for (size_t i = 0; i < changed.n; i++) free(changed.v[i].got);
    VEC_FREE(&changed);
    todos_free(&todo);
    todos_free(&seen_envs);
    smap_free(&cs);
    return ok;
}

/* ---- normal_rearm ---- */

static bool no_jatk; /* the tests' mock of _jatk_defines */

void rearm_set_no_jatk(bool on)
{
    no_jatk = on;
}

void rearm_jatk_defines(const char *root, StrMap *out)
{
    char *inc = util_path_join(root, "include"), *p = util_path_join(inc, "pl_work.h");
    char *text = no_jatk ? NULL : util_read_text(p);
    smap_init(out);
    if (text) {
        StrMap all = code_timing_parse_defines(text);
        size_t it = 0;
        const char *k;
        SmapVal v;
        while (smap_next(&all, &it, &k, &v))
            if (!strncmp(k, "JATK_", 5)) smap_set(out, k, v);
        smap_free(&all);
        free(text);
    }
    free(p);
    free(inc);
}

static StrMap src_cache;    /* path -> McSrc*, for the life of the program (code_timing's trees hold their CFuncs) */
static StrMap consts_cache; /* "<root>\n<char_id>" -> StrMap* (_SRC_CACHE) */

void rearm_src_cache_clear(void)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&consts_cache, &it, &k, &v)) {
        smap_free(v.p);
        free(v.p);
    }
    smap_free(&consts_cache);
    smap_init(&consts_cache);
}

static McSrc *load_src(const char *path)
{
    SmapVal v;
    McSrc *src;
    if (smap_get(&src_cache, path, &v)) {
        input_log_note_file(path);
        return v.p;
    }
    src = move_catalog_src_load(path);
    if (src) smap_set(&src_cache, path, smap_val_p(src));
    return src;
}

static RearmNormalRearmFn normal_rearm_override;

void rearm_set_normal_rearm_override(RearmNormalRearmFn fn) { normal_rearm_override = fn; }

bool rearm_normal_rearm(int64_t char_id, int64_t nml_group, int64_t nml_no, int64_t lever, const char *root,
                        bool prm_clears, RearmList *out)
{
    char name[32], set_e[32], move_e[32];
    char *dir, *path;
    McSrc *src;
    StrMap *consts;
    SmapVal v;
    StrBuf key;
    bool ok;
    if (normal_rearm_override) return normal_rearm_override(char_id, nml_group, nml_no, lever, root, prm_clears, out);
    memset(out, 0, sizeof *out);
    if (!root || !*root) root = code_timing_source_root();
    snprintf(name, sizeof name, "s_pl%02llx.c", (long long)char_id);
    dir = util_path_join(root, "src");
    path = util_path_join(dir, name);
    src = load_src(path);
    free(path);
    free(dir);
    if (!src) return false;
    sb_init(&key);
    sb_printf(&key, "%s\n%lld", root, (long long)char_id);
    if (smap_get(&consts_cache, key.s, &v)) {
        move_catalog_src_note_defs(root, (int)char_id); /* what the miss read */
        input_log_note_join(root, "include/pl_work.h");
        consts = v.p;
    } else {
        McDefs *defs = move_catalog_src_parse_defs(root, (int)char_id);
        StrMap jatk, local;
        size_t it = 0;
        const char *k;
        SmapVal x;
        consts = util_xmalloc(sizeof *consts);
        smap_copy(consts, &defs->values);
        move_catalog_src_defs_free(defs);
        rearm_jatk_defines(root, &jatk);
        while (smap_next(&jatk, &it, &k, &x)) smap_set(consts, k, x);
        smap_free(&jatk);
        local = code_timing_parse_defines(src->stripped);
        it = 0;
        while (smap_next(&local, &it, &k, &x)) smap_set(consts, k, x);
        smap_free(&local);
        smap_set(&consts_cache, key.s, smap_val_p(consts));
    }
    sb_free(&key);
    snprintf(set_e, sizeof set_e, "pl%02llx_atck_set", (long long)char_id);
    snprintf(move_e, sizeof move_e, "pl%02llx_atck", (long long)char_id);
    ok = rearm_rearms_in(&src->funcs, &src->tables, consts, set_e, move_e, nml_group, nml_no, lever, prm_clears, out);
    return ok;
}

bool rearm_prm_clear_of(const RearmList *got)
{
    for (size_t i = 0; i < got->n; i++) {
        const Rearm *r = &got->v[i];
        if (r->signal == REARM_PRM && r->mask == 0xFF && !r->has_values && !r->late) return true;
    }
    return false;
}

bool rearm_normal_prm_clear(int64_t char_id, int64_t nml_group, int64_t nml_no, int64_t lever, const char *root)
{
    RearmList got;
    bool res;
    if (!rearm_normal_rearm(char_id, nml_group, nml_no, lever, root, true, &got)) return false;
    res = rearm_prm_clear_of(&got);
    rearm_list_free(&got);
    return res;
}
