/* code_timing_answers: the answers of tools/move_editor/code_timing.py (CT2): `_REFUSALS`, `_refused`, `InitStep`,
 * `_verdict`, `_paths_of`, `handover_by_end`, `_BUMP_RE`, `bumps_on_end`, `init_step`, `_work_entries`,
 * `_fields_written`, `effect_init_step`, `SpawnFlag`, `_spawns_inside`, `_FLAG_NUM`, `_and_terms`, `_flag_test`,
 * `_walk`, `_node_text`, `_prior_type_stages` and `spawn_flag` (ct 1618 to the end).
 *
 * Where the C builds a Python repr: `_refused` writes `internal: <repr>` for a built-in exception, the repr being the one
 * ct_internal built (`KeyError('name')`), and `internal: _NoEval()` for a _NoEval (which code_timing_eval.c never lets
 * out). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing_priv.h"
#include "csrc.h"

/* ---- _refused ---- */

void ct_refused(const char *name, CtStatus st)
{
    if (st == CT_UNSUPPORTED) {
        code_timing_log(name, code_timing_err.text ? code_timing_err.text : "");
    } else {
        StrBuf sb;
        sb_init(&sb);
        if (st == CT_NOEVAL) sb_puts(&sb, "internal: _NoEval()");
        else sb_printf(&sb, "internal: %s", code_timing_err.repr ? code_timing_err.repr : "");
        code_timing_log(name, sb.s);
        sb_free(&sb);
    }
    code_timing_err_clear();
}

/* ---- InitStep, _verdict, _paths_of ---- */

char *code_timing_init_step_cite(const CtInitStep *s)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s:%lld", s->func, (long long)s->line);
    return sb_take(&sb);
}

void code_timing_init_step_free(CtInitStep *s)
{
    if (!s) return;
    free(s->func);
    free(s->why);
    free(s);
}

static CtInitStep *init_step_new(bool steps, int64_t line, const char *func, const char *why)
{
    CtInitStep *s = util_xcalloc(1, sizeof *s);
    s->steps = steps;
    s->line = line;
    s->func = util_xstrdup(func);
    s->why = util_xstrdup(why);
    return s;
}

typedef VEC(const CtState *) StateRefs;

static StateRefs paths_of(const CtStates *finals)
{
    StateRefs armed = {0};
    bool any_certain = false;
    for (size_t i = 0; i < finals->n; i++) {
        const CtState *s = finals->v[i];
        if (s->has_armed && !s->replaced) {
            VEC_PUSH(&armed, s);
            if (s->armed.certain) any_certain = true;
        }
    }
    if (any_certain) {
        size_t k = 0;
        for (size_t i = 0; i < armed.n; i++)
            if (armed.v[i]->armed.certain) armed.v[k++] = armed.v[i];
        armed.n = k;
    }
    return armed;
}

/* The tuples (line, func, stack) compared as Python compares them. */
static int stepped_cmp(const CtStepped *a, const CtStepped *b)
{
    size_t n;
    int c;
    if (a->line != b->line) return a->line < b->line ? -1 : 1;
    c = strcmp(a->func, b->func);
    if (c) return c;
    n = a->stack->n < b->stack->n ? a->stack->n : b->stack->n;
    for (size_t i = 0; i < n; i++) {
        c = strcmp(a->stack->names[i], b->stack->names[i]);
        if (c) return c;
    }
    return (a->stack->n > b->stack->n) - (a->stack->n < b->stack->n);
}

static CtInitStep *verdict(const CtStates *finals)
{
    StateRefs armed = paths_of(finals);
    const CtStepped *best = NULL;
    size_t stepping = 0;
    CtInitStep *out = NULL;
    if (!armed.n) return NULL;
    for (size_t i = 0; i < armed.n; i++)
        if (armed.v[i]->has_stepped) {
            stepping++;
            if (!best || stepped_cmp(&armed.v[i]->stepped, best) < 0) best = &armed.v[i]->stepped;
        }
    if (stepping && stepping == armed.n) {
        if (best->stack->n == 1) {
            out = init_step_new(true, best->line, best->func, "runs pl_char_move");
        } else {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "calls %s, which runs pl_char_move (%s:%lld)", best->stack->names[best->stack->n - 1], best->func,
                      (long long)best->line);
            out = init_step_new(true, best->line, best->func, sb.s);
            sb_free(&sb);
        }
    } else if (!stepping) {
        out = init_step_new(false, armed.v[0]->armed.line, armed.v[0]->armed.func, "returns after pl_char_set");
    }
    VEC_FREE(&armed);
    return out;
}

/* ---- handover_by_end ---- */

const char *code_timing_handover_by_end(const StrMap *funcs, const char *setter, const CtAnim *state, const StrMap *tables,
                                        const StrMap *consts)
{
    CtInterp *it;
    CtStates fin;
    CtStatus st;
    StateRefs paths;
    unsigned kinds = 0; /* 1 end, 2 cond, 4 set */
    if (!csrc_func_get(funcs, setter)) return NULL;
    it = ct_interp_new(funcs, tables, consts, state, false, NULL, NULL);
    st = ct_interp_run_entry(it, setter, NULL, &fin);
    if (st != CT_OK) {
        ct_refused(setter, st);
        ct_interp_free(it);
        return NULL;
    }
    paths = paths_of(&fin);
    for (size_t i = 0; i < paths.n; i++) {
        const CtArmed *a = &paths.v[i]->armed;
        if (a->ended) kinds |= a->econd ? 2u : 1u;
        else kinds |= a->cond ? 2u : 4u;
    }
    VEC_FREE(&paths);
    ct_states_free(it, &fin);
    ct_interp_free(it);
    switch (kinds) {
    case 1:
        return "end";
    case 2:
        return "cond";
    case 4:
        return "set";
    default:
        return NULL;
    }
}

/* ---- bumps_on_end ---- */

static PyRe *bump_re(void) /* _BUMP_RE */
{
    return pyre_cached("(?:(\\+\\+|--)\\s*(\\w+)\\s*->\\s*routine_2\\b)|(?:\\b(\\w+)\\s*->\\s*routine_2\\s*(?:\\+\\+|--|[-+*/|&^]?=(?!=)))", 0);
}
#define CT_BUMP_DEPTH 4

enum { IN_FALSE = 0, IN_TRUE = 1, IN_NESTED = 2 }; /* in_end: False, True, "nested" */

typedef struct BumpCtx {
    const StrMap *funcs;
    VEC(int) sites;
} BumpCtx;

typedef struct NameStack {
    const struct NameStack *up;
    const char *name;
    size_t n;
} NameStack;

static bool bound_has(const StrList *bound, const char *name)
{
    for (size_t i = 0; i < bound->n; i++)
        if (!strcmp(bound->v[i], name)) return true;
    return false;
}

static bool bound_cb(void *ctx, const char *name)
{
    return bound_has(ctx, name);
}

static CtStatus bump_visit(BumpCtx *c, const CtNode *n, const StrList *bound, int in_end, const NameStack *stack, bool under);

static CtStatus bump_walk(BumpCtx *c, const char *fname, const StrList *bound, int in_end, const NameStack *stack, bool under)
{
    const CtNode *tree;
    NameStack up;
    CtStatus st;
    for (const NameStack *s = stack; s; s = s->up)
        if (!strcmp(s->name, fname)) return ct_unsupported("%s is recursive or too deep", fname);
    if (stack && stack->n >= CT_BUMP_DEPTH) return ct_unsupported("%s is recursive or too deep", fname);
    st = code_timing_tree(csrc_func_get(c->funcs, fname), &tree);
    if (st != CT_OK) return st;
    up.up = stack;
    up.name = fname;
    up.n = stack ? stack->n + 1 : 1;
    return bump_visit(c, tree, bound, in_end, &up, under);
}

static CtStatus bump_expr(BumpCtx *c, const char *text, const StrList *bound, int in_end, const NameStack *stack, bool under)
{
    CtStatus st = ct_refuse_alias(text, bound_cb, (void *)bound, true);
    PyReIter *iter;
    PyReMatch *m;
    if (st != CT_OK) return st;
    iter = pyre_finditer(bump_re(), text, 0, PYRE_END);
    while ((m = pyre_iter_next(iter))) {
        char *g = pyre_m_group(m, 2);
        if (!g) g = pyre_m_group(m, 3);
        if (g && bound_has(bound, g)) {
            int site = in_end;
            if (in_end == IN_TRUE) {
                PyReMatch *q = pyre_search(pyre_cached("\\?|&&|\\|\\|", 0), text, 0, (size_t)pyre_m_start(m, 0));
                if (q) site = IN_NESTED;
                pyre_match_free(q);
            }
            VEC_PUSH(&c->sites, site);
        }
        free(g);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    iter = pyre_finditer(ct_call_re(), text, 0, PYRE_END);
    while (st == CT_OK && (m = pyre_iter_next(iter))) {
        char *callee = pyre_m_group(m, 1);
        char bracket = text[pyre_m_start(m, 2)];
        int64_t end = pyre_m_end(m, 0), close;
        if (ct_is_keyword(callee) || ct_is_engine_call(callee)) {
            /* skipped */
        } else if (bracket == '[') {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                const char *rest = text + close + 1;
                while (*rest && util_py_isspace((unsigned char)*rest)) rest++;
                if (*rest == ')') {
                    rest++;
                    while (*rest && util_py_isspace((unsigned char)*rest)) rest++;
                }
                if (*rest == '(') st = ct_unsupported("a call through %s[]", callee);
            }
        } else if (csrc_func_get(c->funcs, callee)) {
            st = ct_match_close(text, end - 1, &close);
            if (st == CT_OK) {
                char *inner = util_xstrndup(text + end, (size_t)(close - end));
                StrList args = {0}, params, sub = {0};
                {
                    char *s = util_py_strip(inner);
                    bool blank = !s[0];
                    free(s);
                    if (!blank) {
                        StrList parts = ct_split_top(inner, ',');
                        for (size_t i = 0; i < parts.n && st == CT_OK; i++) {
                            char *a;
                            st = ct_strip_ptr_cast(parts.v[i], &a);
                            if (st == CT_OK) {
                                VEC_PUSH(&args, a);
                            }
                        }
                        strlist_free(&parts);
                    }
                }
                free(inner);
                if (st == CT_OK) {
                    params = code_timing_params(csrc_func_get(c->funcs, callee));
                    for (size_t i = 0; i < params.n && i < args.n; i++)
                        if (bound_has(bound, args.v[i]) && !bound_has(&sub, params.v[i])) strlist_push(&sub, params.v[i]);
                    strlist_free(&params);
                    st = bump_walk(c, callee, &sub, in_end, stack, under);
                }
                strlist_free(&sub);
                strlist_free(&args);
            }
        }
        free(callee);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    return st;
}

static bool is_control(CtKind k)
{
    return k == CTK_IF || k == CTK_WHILE || k == CTK_FOR || k == CTK_DO || k == CTK_SWITCH;
}

static CtStatus bump_visit(BumpCtx *c, const CtNode *n, const StrList *bound, int in_end, const NameStack *stack, bool under)
{
    CtStatus st;
    bool leaving = false, above = false;
    if (!n) return CT_OK;
    if (n->kind == CTK_EXPR || n->kind == CTK_RETURN || n->kind == CTK_GOTO) return bump_expr(c, n->text, bound, in_end, stack, under);
    if (is_control(n->kind)) {
        st = bump_expr(c, n->text, bound, in_end, stack, under);
        if (st != CT_OK) return st;
    }
    if (n->kind == CTK_IF) {
        char *arg;
        st = ct_end_arg(n->text, &arg);
        if (st != CT_OK) return st;
        if (arg && bound_has(bound, arg)) {
            int inner = under && !in_end ? IN_NESTED : (in_end ? in_end : IN_TRUE);
            free(arg);
            st = bump_visit(c, n->a, bound, inner, stack, under);
            if (st == CT_OK) st = bump_visit(c, n->b, bound, in_end, stack, under);
        } else {
            int inside = in_end ? IN_NESTED : in_end;
            free(arg);
            st = bump_visit(c, n->a, bound, inside, stack, true);
            if (st == CT_OK) st = bump_visit(c, n->b, bound, inside, stack, true);
        }
        return st;
    }
    if (n->kind == CTK_WHILE || n->kind == CTK_FOR || n->kind == CTK_DO || n->kind == CTK_SWITCH) {
        under = true;
        if (in_end) in_end = IN_NESTED;
    }
    st = bump_visit(c, n->a, bound, in_end, stack, under);
    if (st == CT_OK) st = bump_visit(c, n->b, bound, in_end, stack, under);
    for (size_t i = 0; i < n->items.n && st == CT_OK; i++) {
        const CtNode *item = n->items.v[i];
        st = bump_visit(c, item, bound, leaving && in_end == IN_TRUE ? IN_NESTED : in_end, stack, under || above);
        if (st != CT_OK) break;
        if (is_control(item->kind) && ct_leaves(item)) {
            char *arg = NULL;
            if (in_end == IN_TRUE) leaving = true;
            if (item->kind == CTK_IF) {
                st = ct_end_arg(item->text, &arg);
                if (st != CT_OK) break;
            }
            if (!arg || !bound_has(bound, arg)) above = true;
            free(arg);
        }
    }
    return st;
}

int code_timing_bumps_on_end(const StrMap *funcs, const char *name)
{
    const CFunc *fn = csrc_func_get(funcs, name);
    BumpCtx c;
    StrList params, bound = {0};
    CtStatus st;
    bool all = true, any = false;
    int out;
    if (!fn) return -1;
    memset(&c, 0, sizeof c);
    c.funcs = funcs;
    params = code_timing_params(fn);
    if (params.n && params.v[0][0]) strlist_push(&bound, params.v[0]);
    strlist_free(&params);
    st = bump_walk(&c, name, &bound, IN_FALSE, NULL, false);
    strlist_free(&bound);
    if (st != CT_OK) {
        ct_refused(name, st);
        VEC_FREE(&c.sites);
        return -1;
    }
    if (!c.sites.n) {
        VEC_FREE(&c.sites);
        return 0;
    }
    for (size_t i = 0; i < c.sites.n; i++) {
        if (c.sites.v[i] == IN_NESTED) {
            VEC_FREE(&c.sites);
            return -1;
        }
        if (c.sites.v[i]) any = true;
        else all = false;
    }
    VEC_FREE(&c.sites);
    if (all) out = 1;
    else out = any ? -1 : 0;
    return out;
}

/* ---- init_step ---- */

CtInitStep *code_timing_init_step(const StrMap *funcs, const char *setter, const CtAnim *state, const StrMap *tables,
                                  const StrMap *consts)
{
    CtInterp *it;
    CtStates fin;
    CtStatus st;
    CtInitStep *out;
    if (!csrc_func_get(funcs, setter)) return NULL;
    it = ct_interp_new(funcs, tables, consts, state, false, NULL, NULL);
    st = ct_interp_run_entry(it, setter, NULL, &fin);
    if (st != CT_OK) {
        ct_refused(setter, st);
        ct_interp_free(it);
        return NULL;
    }
    out = verdict(&fin);
    ct_states_free(it, &fin);
    ct_interp_free(it);
    return out;
}

/* ---- effect_init_step ---- */

static PyRe *work_func_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\bjmp_addr\\s*=(?!=)([^;]*);", 0);
    return re;
}
static PyRe *work_func_target_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^\\s*(?:\\(.*\\)\\s*)?&?\\s*(\\w+)\\s*$", 0);
    return re;
}
static PyRe *field_set_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("->\\s*(\\w+)\\s*(?:=(?!=)|\\+\\+|--|[-+|&^]=)", 0);
    return re;
}
static PyRe *pre_field_set_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("(?:\\+\\+|--)\\s*\\w+\\s*->\\s*(\\w+)", 0);
    return re;
}

/* the texts of the file's functions, joined once */
typedef struct FuncTexts {
    const StrMap *funcs;
    StrMap texts;
} FuncTexts;

static const char *ft_text(FuncTexts *ft, const char *name, const CFunc *fn)
{
    SmapVal v;
    char *t;
    if (smap_get(&ft->texts, name, &v)) return v.p;
    t = csrc_func_text(fn);
    smap_set(&ft->texts, name, smap_val_p(t));
    return t;
}

static void ft_free(FuncTexts *ft)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&ft->texts, &i, &k, &v)) free(v.p);
    smap_free(&ft->texts);
}

/* _work_entries: entry -> StrList* of setters, in order. */
static CtStatus work_entries(FuncTexts *ft, StrMap *out)
{
    size_t i = 0;
    const char *fname;
    SmapVal fv;
    CtStatus st = CT_OK;
    smap_init(out);
    while (st == CT_OK && smap_next(ft->funcs, &i, &fname, &fv)) {
        const char *text = ft_text(ft, fname, fv.p);
        PyReIter *iter = pyre_finditer(work_func_re(), text, 0, PYRE_END);
        PyReMatch *m;
        while (st == CT_OK && (m = pyre_iter_next(iter))) {
            char *g1 = pyre_m_group(m, 1);
            PyReMatch *t = pyre_match(work_func_target_re(), g1, 0, PYRE_END);
            char *target = t ? pyre_m_group(t, 1) : NULL;
            if (!target || !csrc_func_get(ft->funcs, target)) {
                char *s = util_py_strip(g1);
                st = ct_unsupported("%s gives a jmp_addr the reader cannot place: %s", fname, s);
                free(s);
            } else {
                SmapVal ev;
                StrList *setters;
                if (!smap_get(out, target, &ev)) {
                    ev.p = util_xcalloc(1, sizeof(StrList));
                    smap_set(out, target, ev);
                }
                setters = ev.p;
                if (!bound_has(setters, fname)) strlist_push(setters, fname);
            }
            free(target);
            pyre_match_free(t);
            free(g1);
            pyre_match_free(m);
        }
        pyre_iter_free(iter);
    }
    return st;
}

static void work_entries_free(StrMap *m)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(m, &i, &k, &v)) {
        strlist_free(v.p);
        free(v.p);
    }
    smap_free(m);
}

static void add_findall(StrMap *set, PyRe *re, const char *text)
{
    PyReFindall fa = pyre_findall(re, text, 0, PYRE_END);
    for (size_t i = 0; i < fa.n; i++) smap_set(set, fa.v[i * (size_t)fa.width], smap_val_i(1));
    pyre_findall_free(&fa);
}

/* _fields_written, added to the set `out` */
static void fields_written(FuncTexts *ft, const char *start, StrMap *out)
{
    StrMap seen;
    StrList todo = {0};
    smap_init(&seen);
    strlist_push(&todo, start);
    while (todo.n) {
        char *cur = todo.v[--todo.n];
        const CFunc *fn = csrc_func_get(ft->funcs, cur);
        if (fn && !smap_get(&seen, cur, NULL)) {
            const char *text = ft_text(ft, cur, fn);
            PyReFindall fa;
            smap_set(&seen, cur, smap_val_i(1));
            add_findall(out, field_set_re(), text);
            add_findall(out, pre_field_set_re(), text);
            fa = pyre_findall(pyre_cached("\\b(\\w+)\\s*\\(", 0), text, 0, PYRE_END);
            for (size_t i = 0; i < fa.n; i++)
                if (csrc_func_get(ft->funcs, fa.v[i])) strlist_push(&todo, fa.v[i]);
            pyre_findall_free(&fa);
        }
        free(cur);
    }
    strlist_free(&todo);
    smap_free(&seen);
}

void ct_fields_written(const StrMap *funcs, const char *start, StrMap *out)
{
    FuncTexts ft;
    ft.funcs = funcs;
    smap_init(&ft.texts);
    fields_written(&ft, start, out);
    ft_free(&ft);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

CtInitStep *code_timing_effect_init_step(const StrMap *funcs, const CtAnim *state, const StrMap *tables, const StrMap *consts)
{
    FuncTexts ft;
    StrMap entries;
    VEC(CtInitStep *) verdicts = {0};
    CtStatus st;
    CtInitStep *out = NULL;
    ft.funcs = funcs;
    smap_init(&ft.texts);
    st = work_entries(&ft, &entries);
    if (st == CT_OK) {
        size_t i = 0;
        const char *entry;
        SmapVal ev;
        while (st == CT_OK && smap_next(&entries, &i, &entry, &ev)) {
            const StrList *setters = ev.p;
            StrMap assigned;
            StrList fields = {0};
            size_t j = 0;
            const char *k;
            SmapVal v;
            CtInterp *it;
            CtStates fin;
            smap_init(&assigned);
            for (size_t s = 0; s < setters->n; s++) fields_written(&ft, setters->v[s], &assigned);
            while (smap_next(&assigned, &j, &k, &v)) strlist_push(&fields, k);
            smap_free(&assigned);
            if (fields.n > 1) qsort(fields.v, fields.n, sizeof *fields.v, cmp_str);
            it = ct_interp_new(funcs, tables, consts, state, true, &fields, NULL);
            st = ct_interp_run_entry(it, entry, NULL, &fin);
            if (st == CT_OK) {
                CtInitStep *vd = verdict(&fin);
                if (vd) VEC_PUSH(&verdicts, vd);
                ct_states_free(it, &fin);
            }
            ct_interp_free(it);
            strlist_free(&fields);
        }
    }
    work_entries_free(&entries);
    ft_free(&ft);
    if (st != CT_OK) {
        ct_refused("effect_init_step", st);
    } else if (verdicts.n) {
        bool same = true;
        for (size_t i = 1; i < verdicts.n; i++)
            if (verdicts.v[i]->steps != verdicts.v[0]->steps) same = false;
        if (same) {
            out = verdicts.v[0];
            verdicts.v[0] = NULL;
        }
    }
    for (size_t i = 0; i < verdicts.n; i++) code_timing_init_step_free(verdicts.v[i]);
    VEC_FREE(&verdicts);
    return out;
}

/* ---- spawn_flag ---- */

static PyRe *rival_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("HI_BYTE\\(\\s*pl_w->cg_rival\\s*\\)\\s*(?:&\\s*(0x[0-9a-fA-F]+|\\d+))?", 0);
    return re;
}
static PyRe *type_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\bpl_w->cg_type\\b", 0);
    return re;
}
static PyRe *flag1_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\bpl_w->cg_flag1\\b", 0);
    return re;
}
static PyRe *prm_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\bpl_w->cg_prm\\b", 0);
    return re;
}
static PyRe *spawn_call_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\bshl[0-9a-f]{2}_\\w+_set\\s*\\(", 0);
    return re;
}
#define CT_FLAG_NUM "(0[xX][0-9a-fA-F]+|\\d+)[uUlL]*"

static bool re_found(PyRe *re, const char *text)
{
    PyReMatch *m = pyre_search(re, text, 0, PYRE_END);
    pyre_match_free(m);
    return m != NULL;
}

void code_timing_spawn_flag_free(CtSpawnFlag *f)
{
    if (!f) return;
    free(f->func);
    VEC_FREE(&f->prior);
    free(f);
}

static bool spawns_inside(const CtNode *n)
{
    if (!n) return false;
    if ((n->kind == CTK_EXPR || n->kind == CTK_RETURN) && re_found(spawn_call_re(), n->text)) return true;
    if (is_control(n->kind) && re_found(spawn_call_re(), n->text)) return true;
    if (spawns_inside(n->a) || spawns_inside(n->b)) return true;
    for (size_t i = 0; i < n->items.n; i++)
        if (spawns_inside(n->items.v[i])) return true;
    return false;
}

typedef CtSpan Span;
typedef CtSpans Spans;

/* _and_terms: false for None. */
bool ct_and_terms(const char *text, Spans *out)
{
    int64_t depth = 0, first = 0, i = 0, n = (int64_t)strlen(text);
    Span s;
    memset(out, 0, sizeof *out);
    while (i < n) {
        char c = text[i];
        if (c == '(' || c == '[') {
            depth++;
        } else if (c == ')' || c == ']') {
            depth--;
        } else if (depth == 0 && ((c == '|' && text[i + 1] == '|') || c == '?')) {
            VEC_FREE(out);
            return false;
        } else if (depth == 0 && c == '&' && text[i + 1] == '&') {
            s.a = first;
            s.b = i;
            VEC_PUSH(out, s);
            first = i + 2;
            i++;
        }
        i++;
    }
    s.a = first;
    s.b = n;
    VEC_PUSH(out, s);
    return true;
}

static char *squeeze(const char *x)
{
    return pyre_sub(pyre_cached("\\s+", 0), "", x, 0);
}

static size_t lead_ws(const char *s)
{
    size_t k = 0;
    while (s[k] && util_py_isspace((unsigned char)s[k])) k++;
    return k;
}

typedef CtFlagTest FlagTest;

static char *substr_dup(const char *s, int64_t a, int64_t b)
{
    return util_xstrndup(s + a, (size_t)(b - a));
}

/* _flag_test(text, start, end, masked) */
CtStatus ct_flag_test(const char *text, int64_t start, int64_t end, bool masked, FlagTest *out)
{
    char *t = util_py_strip(text), *term = NULL, *flag, *esc;
    int64_t lead = (int64_t)lead_ws(text), at, k;
    Spans spans;
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    while (t[0] == '(') {
        int64_t n = (int64_t)strlen(t);
        char *u;
        st = ct_match_close(t, 0, &k);
        if (st != CT_OK) {
            free(t);
            return st;
        }
        if (k != n - 1) break;
        lead += 1 + (int64_t)lead_ws(t + 1);
        u = util_xstrndup(t + 1, (size_t)(n - 2));
        free(t);
        t = util_py_strip(u);
        free(u);
    }
    if (!ct_and_terms(t, &spans)) {
        free(t);
        return CT_OK;
    }
    at = start - lead;
    for (size_t i = 0; i < spans.n; i++)
        if (spans.v[i].a <= at && at < spans.v[i].b) {
            char *raw = substr_dup(t, spans.v[i].a, spans.v[i].b);
            term = squeeze(raw);
            free(raw);
            break;
        }
    VEC_FREE(&spans);
    free(t);
    if (!term) return CT_OK;
    {
        char *raw = substr_dup(text, start, end);
        flag = squeeze(raw);
        free(raw);
    }
    while (term[0] == '(') {
        int64_t n = (int64_t)strlen(term);
        char *u;
        st = ct_match_close(term, 0, &k);
        if (st != CT_OK) break;
        if (k != n - 1) break;
        u = util_xstrndup(term + 1, (size_t)(n - 2));
        free(term);
        term = u;
    }
    if (st != CT_OK) {
        free(term);
        free(flag);
        return st;
    }
    if (!strcmp(term, flag)) {
        out->plain = true;
    } else if (!masked) {
        StrBuf sb;
        PyReMatch *m;
        esc = pyre_escape(flag);
        sb_init(&sb);
        sb_printf(&sb, "%s&" CT_FLAG_NUM, esc);
        m = pyre_fullmatch(pyre_cached(sb.s, 0), term, 0, PYRE_END);
        if (m) {
            char *g = pyre_m_group(m, 1);
            int64_t bits;
            if (code_timing_number(g, &bits) && bits) {
                out->plain = true;
                out->bits = bits;
            }
            free(g);
            pyre_match_free(m);
        } else {
            sb_clear(&sb);
            sb_printf(&sb, "\\(?%s\\)?==" CT_FLAG_NUM, esc);
            m = pyre_fullmatch(pyre_cached(sb.s, 0), term, 0, PYRE_END);
            if (m) {
                char *g = pyre_m_group(m, 1);
                int64_t v;
                if (code_timing_number(g, &v)) {
                    out->plain = true;
                    out->has_value = true;
                    out->value = v;
                }
                free(g);
                pyre_match_free(m);
            }
        }
        sb_free(&sb);
        free(esc);
    }
    free(term);
    free(flag);
    return CT_OK;
}

typedef CtNodeRefs NodeRefs;

/* _walk: pre-order, a, b, then the items */
void ct_walk_nodes(const CtNode *n, NodeRefs *out)
{
    if (!n) return;
    VEC_PUSH(out, n);
    ct_walk_nodes(n->a, out);
    ct_walk_nodes(n->b, out);
    for (size_t i = 0; i < n->items.n; i++) ct_walk_nodes(n->items.v[i], out);
}

static void node_text_into(const CtNode *n, StrBuf *sb)
{
    sb_puts(sb, n->text);
    if (n->a) {
        sb_putc(sb, '\n');
        node_text_into(n->a, sb);
    }
    if (n->b) {
        sb_putc(sb, '\n');
        node_text_into(n->b, sb);
    }
    for (size_t i = 0; i < n->items.n; i++) {
        sb_putc(sb, '\n');
        node_text_into(n->items.v[i], sb);
    }
}

/* _node_text */
static char *node_text(const CtNode *n)
{
    StrBuf sb;
    sb_init(&sb);
    if (n) node_text_into(n, &sb);
    return sb_take(&sb);
}

/* ---- the helpers another module of the port reads (shot_hit) ---- */

static bool work_entries_unsupported; /* ct_test_set_work_entries_unsupported */

void ct_test_set_work_entries_unsupported(bool on)
{
    work_entries_unsupported = on;
}

CtStatus ct_work_entries(const StrMap *funcs, StrMap *out)
{
    FuncTexts ft;
    CtStatus st;
    if (work_entries_unsupported) {
        smap_init(out);
        return ct_unsupported("edited data");
    }
    ft.funcs = funcs;
    smap_init(&ft.texts);
    st = work_entries(&ft, out);
    ft_free(&ft);
    return st;
}

void ct_work_entries_free(StrMap *m)
{
    work_entries_free(m);
}

char *ct_node_text(const CtNode *n)
{
    return node_text(n);
}

typedef VEC(CtSpawnPrior) Priors;

/* _prior_type_stages: *none true for the Python's (None, False). */
static CtStatus prior_type_stages(FuncTexts *ft, const char *setter, const char *target, Priors *prior, bool *none, bool *same_anim)
{
    StrList order = {0};
    bool found = false;
    size_t i = 0;
    const char *fname;
    SmapVal fv;
    int64_t idx;
    CtStatus st = CT_OK;
    memset(prior, 0, sizeof *prior);
    *none = false;
    *same_anim = false;
    while (!found && smap_next(ft->funcs, &i, &fname, &fv)) {
        const StrMap *tables;
        size_t j = 0;
        const char *tn;
        SmapVal tv;
        code_timing_local_tables(fv.p, &tables);
        while (!found && smap_next(tables, &j, &tn, &tv)) {
            const StrList *entries = tv.p;
            StrList clean = {0};
            for (size_t e = 0; e < entries->n; e++) {
                char *s = util_py_strip(entries->v[e]);
                char *u = util_py_lstrip_chars(s, "&");
                VEC_PUSH(&clean, u);
                free(s);
            }
            if (clean.n && !strcmp(clean.v[0], setter)) {
                for (size_t e = 1; e < clean.n; e++)
                    if (!strcmp(clean.v[e], target)) found = true;
            }
            if (found) order = clean;
            else strlist_free(&clean);
        }
    }
    if (!found) return CT_OK;
    idx = -1;
    for (size_t e = 0; e < order.n; e++)
        if (!strcmp(order.v[e], target)) {
            idx = (int64_t)e;
            break;
        }
    for (int64_t s = 1; s < idx && st == CT_OK; s++) {
        const char *stage = order.v[s];
        const CFunc *s_fn = csrc_func_get(ft->funcs, stage);
        const CtNode *stree;
        NodeRefs nodes = {0};
        if (!s_fn || re_found(pyre_cached("\\bpl_char_set2?\\s*\\(", 0), ft_text(ft, stage, s_fn))) {
            VEC_FREE(prior);
            *none = true;
            strlist_free(&order);
            return CT_OK;
        }
        if (code_timing_tree(s_fn, &stree) != CT_OK) {
            code_timing_err_clear();
            continue;
        }
        ct_walk_nodes(stree, &nodes);
        for (size_t q = 0; q < nodes.n && st == CT_OK; q++) {
            const CtNode *node = nodes.v[q];
            char *body, *squeezed;
            PyReMatch *tm;
            FlagTest ftst;
            bool stop = false;
            if (node->kind != CTK_IF || spawns_inside(node->a)) continue;
            body = node_text(node->a);
            if (!re_found(pyre_cached("\\bpl_w->routine_2\\s*(?:\\+\\+|\\+=|=)", 0), body)) {
                free(body);
                continue;
            }
            squeezed = squeeze(node->text);
            if (!strcmp(squeezed, "!pl_w->cg_type") || !strcmp(squeezed, "(!pl_w->cg_type)") || !strcmp(squeezed, "pl_w->cg_type==0")) {
                CtSpawnPrior p;
                p.mask = 0;
                p.has_value = true;
                p.value = 0;
                VEC_PUSH(prior, p);
                stop = true;
            }
            free(squeezed);
            if (!stop) {
                tm = pyre_search(type_re(), node->text, 0, PYRE_END);
                if (tm) {
                    st = ct_flag_test(node->text, pyre_m_start(tm, 0), pyre_m_end(tm, 0), false, &ftst);
                    pyre_match_free(tm);
                    if (st == CT_OK && ftst.plain && re_found(pyre_cached("\\bpl_w->cg_type\\s*(?:=\\s*0|&=)", 0), body)) {
                        CtSpawnPrior p;
                        p.mask = ftst.bits;
                        p.has_value = ftst.has_value;
                        p.value = ftst.value;
                        VEC_PUSH(prior, p);
                        stop = true;
                    }
                }
            }
            free(body);
            if (stop) break;
        }
        VEC_FREE(&nodes);
    }
    strlist_free(&order);
    if (st != CT_OK) {
        VEC_FREE(prior);
        return st;
    }
    *same_anim = true;
    return CT_OK;
}

static CtSpawnFlag *spawn_new(const char *kind, int64_t mask, bool late, int64_t line, const char *func, bool has_value, int64_t value,
                              const Priors *prior, bool same_anim)
{
    CtSpawnFlag *f = util_xcalloc(1, sizeof *f);
    f->kind = kind;
    f->mask = mask;
    f->late = late;
    f->line = line;
    f->func = util_xstrdup(func);
    f->has_value = has_value;
    f->value = value;
    if (prior)
        for (size_t i = 0; i < prior->n; i++) VEC_PUSH(&f->prior, prior->v[i]);
    f->same_anim = same_anim;
    return f;
}

/* One run with the mark on `n`: false after a refusal (logged under name). */
static bool marked_run(const StrMap *funcs, const char *name, const StrMap *tables, const StrMap *consts, const CtNode *n, bool *mt, bool *mf)
{
    CtInterp *it = ct_interp_new(funcs, tables, consts, NULL, false, NULL, n);
    CtStates fin;
    CtStatus st = ct_interp_run_entry(it, name, NULL, &fin);
    if (st != CT_OK) {
        ct_refused(name, st);
        ct_interp_free(it);
        return false;
    }
    ct_states_free(it, &fin);
    ct_interp_marks(it, mt, mf);
    ct_interp_free(it);
    return true;
}

/* One candidate routine: CT_OK with *done set when spawn_flag returns (*out the result), clear when it goes on. */
static CtStatus spawn_candidate(FuncTexts *ft, const char *setter, bool stem, const char *name, const CtNode *tree, const StrMap *tables,
                                const StrMap *consts, bool *done, CtSpawnFlag **out)
{
    StrList params = code_timing_params(csrc_func_get(ft->funcs, name));
    const char *obj_param = params.n ? params.v[0] : "";
    NodeRefs nodes = {0};
    CtStatus st = CT_OK;
    ct_walk_nodes(tree, &nodes);
    for (size_t q = 0; q < nodes.n && st == CT_OK && !*done; q++) {
        const CtNode *n = nodes.v[q];
        char *end_arg;
        Priors prior = {0};
        bool none = false, same_anim = false, mt = false, mf = false;
        PyReMatch *m_rival, *m_type = NULL, *m_flag1 = NULL, *m_prm = NULL, *flag;
        FlagTest ftst;
        if (n->kind != CTK_IF || !spawns_inside(n->a)) continue;
        st = ct_end_arg(n->text, &end_arg);
        if (st != CT_OK) break;
        if (end_arg && end_arg[0] && !strcmp(end_arg, obj_param)) {
            free(end_arg);
            if (stem) {
                st = prior_type_stages(ft, setter, name, &prior, &none, &same_anim);
                if (st != CT_OK) break;
            }
            VEC_FREE(&prior);
            if (none) continue;
            *done = true;
            if (!marked_run(ft->funcs, name, tables, consts, n, &mt, &mf)) break;
            if (!mt && !mf) break;
            *out = spawn_new("end", 0, false, n->line, name, false, 0, NULL, same_anim);
            break;
        }
        free(end_arg);
        m_rival = pyre_search(rival_re(), n->text, 0, PYRE_END);
        if (!m_rival) m_type = pyre_search(type_re(), n->text, 0, PYRE_END);
        if (!m_rival && !m_type) m_flag1 = pyre_search(flag1_re(), n->text, 0, PYRE_END);
        if (!m_rival && !m_type && !m_flag1) m_prm = pyre_search(prm_re(), n->text, 0, PYRE_END);
        flag = m_rival ? m_rival : m_type ? m_type : m_flag1 ? m_flag1 : m_prm;
        if (!flag) continue;
        {
            bool masked = m_rival && pyre_m_start(m_rival, 1) >= 0 && pyre_m_end(m_rival, 1) > pyre_m_start(m_rival, 1);
            st = ct_flag_test(n->text, pyre_m_start(flag, 0), pyre_m_end(flag, 0), masked, &ftst);
        }
        if (st == CT_OK && !ftst.plain) *done = true;
        if (st == CT_OK && !*done) {
            NodeRefs sub = {0};
            ct_walk_nodes(n->a, &sub);
            for (size_t i = 0; i < sub.n && !*done; i++) {
                const CtNode *x = sub.v[i];
                if (!is_control(x->kind) || !spawns_inside(x)) continue;
                if (re_found(rival_re(), x->text) || re_found(type_re(), x->text) || re_found(flag1_re(), x->text) || re_found(prm_re(), x->text))
                    *done = true;
            }
            VEC_FREE(&sub);
        }
        if (st == CT_OK && !*done) {
            if (!marked_run(ft->funcs, name, tables, consts, n, &mt, &mf) || mt == mf) {
                *done = true;
            } else {
                bool late = !mt;
                if (stem) st = prior_type_stages(ft, setter, name, &prior, &none, &same_anim);
                if (st == CT_OK && !none) {
                    *done = true;
                    if (m_rival) {
                        char *g = pyre_m_group(m_rival, 1);
                        int64_t mask = 0xFF00, num;
                        bool ok = true;
                        if (g && g[0]) {
                            ok = code_timing_number(g, &num);
                            if (ok) mask = util_shl(num, 8);
                        }
                        free(g);
                        if (ok) *out = spawn_new("rival", mask, late, n->line, name, ftst.has_value, ftst.value, NULL, same_anim);
                    } else if (m_type) {
                        *out = spawn_new("type", ftst.bits, late, n->line, name, ftst.has_value, ftst.value, &prior, same_anim);
                    } else {
                        *out = spawn_new(m_flag1 ? "flag1" : "prm", ftst.bits, late, n->line, name, ftst.has_value, ftst.value, NULL, same_anim);
                    }
                }
                VEC_FREE(&prior);
            }
        }
        pyre_match_free(m_rival);
        pyre_match_free(m_type);
        pyre_match_free(m_flag1);
        pyre_match_free(m_prm);
    }
    VEC_FREE(&nodes);
    strlist_free(&params);
    return st;
}

CtStatus code_timing_spawn_flag(const StrMap *funcs, const char *setter, const StrMap *tables, const StrMap *consts, CtSpawnFlag **out)
{
    FuncTexts ft;
    StrList candidates = {0};
    char *stem = NULL;
    bool done = false;
    CtStatus st = CT_OK;
    *out = NULL;
    if (util_endswith(setter, "_init")) {
        size_t n = strlen(setter) - 5;
        stem = util_xmalloc(n + 2);
        memcpy(stem, setter, n);
        stem[n] = '_';
        stem[n + 1] = 0;
    }
    if (stem) {
        size_t i = 0;
        const char *k;
        SmapVal v;
        while (smap_next(funcs, &i, &k, &v))
            if (strcmp(k, setter) != 0 && util_startswith(k, stem)) strlist_push(&candidates, k);
    } else {
        strlist_push(&candidates, setter);
    }
    ft.funcs = funcs;
    smap_init(&ft.texts);
    for (size_t c = 0; c < candidates.n && !done && st == CT_OK; c++) {
        const CFunc *fn = csrc_func_get(funcs, candidates.v[c]);
        const CtNode *tree;
        if (!fn) continue;
        if (code_timing_tree(fn, &tree) != CT_OK) {
            code_timing_err_clear();
            continue;
        }
        st = spawn_candidate(&ft, setter, stem != NULL, candidates.v[c], tree, tables, consts, &done, out);
    }
    ft_free(&ft);
    strlist_free(&candidates);
    free(stem);
    if (st != CT_OK) {
        code_timing_spawn_flag_free(*out);
        *out = NULL;
    }
    return st;
}
