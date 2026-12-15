/* shot_hit_reg: causes B and C of tools/move_editor/shot_hit.py: `_SET_KEY`, `_REG_KEY`, `_FREED_KEY`, `_UNKNOWN`,
 * `_DOT_FIELD_RE`, `_RegInterp` (as CtInterpHooks on code_timing's path runner), `_STRUCT_RE`, `_table_column`,
 * `shot_register_lag`, `_FLAG_FIELD`, `_STAGE_FIELD_RE`, `_field`, `_flag_set`, `_second_call` and `shot_atck_no`.
 *
 * The env holds numbers, so `O.#set` holds an id: 0 for "?" and k >= 1 for the k-th distinct set of (group, anim) pairs
 * the run made (sorted, so that equal frozensets have one id and states compare as the Python's do). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "shot_hit_priv.h"
#include "repo_values.h"

/* ---- keys and regexes ---- */

static CalcSym sym_obj(void)
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ);
    return s;
}
static CalcSym key_set(void) /* _SET_KEY */
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ ".#set");
    return s;
}
static CalcSym key_reg(void) /* _REG_KEY */
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ ".#reg");
    return s;
}
static CalcSym key_freed(void) /* _FREED_KEY */
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ ".#freed");
    return s;
}
static CalcSym key_level(void)
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ ".atck_level");
    return s;
}
static CalcSym key_atck_no(void)
{
    static CalcSym s;
    if (!s) s = calc_sym(CT_OBJ ".atck_no");
    return s;
}

static PyRe *dot_field_re(void) /* _DOT_FIELD_RE */
{
    return pyre_cached("^\\s*([A-Za-z_]\\w*)\\s*->\\s*([A-Za-z_]\\w*(?:\\s*\\.\\s*[A-Za-z_]\\w*)+)\\s*$", 0);
}
static PyRe *stage_field_re(void) /* _STAGE_FIELD_RE */
{
    return pyre_cached("^routine_\\d$", 0);
}

/* "O." + field, interned */
static CalcSym obj_key(const char *field)
{
    StrBuf sb;
    CalcSym k;
    sb_init(&sb);
    sb_printf(&sb, CT_OBJ ".%s", field);
    k = calc_sym(sb.s);
    sb_free(&sb);
    return k;
}

static bool is_obj(const CtFrame *fr, const char *name)
{
    SmapVal v;
    return smap_get(fr->bind, name, &v) && (CalcSym)v.p == sym_obj();
}

/* fr.bind.get(a.strip()) == _OBJ */
static bool is_obj_stripped(const CtFrame *fr, const char *a)
{
    char *s = util_py_strip(a);
    bool r = is_obj(fr, s);
    free(s);
    return r;
}

/* s.env.get(key): *present false when absent; *known false for None */
static void env_get(const CtState *s, CalcSym key, bool *present, bool *known, int64_t *val)
{
    *val = 0;
    *present = ct_state_get(s, key, known, val);
    if (!*present) *known = false;
}

/* bool(s.env.get(key)) */
static bool env_truthy(const CtState *s, CalcSym key)
{
    bool present, known;
    int64_t v;
    env_get(s, key, &present, &known, &v);
    return present && known && v != 0;
}

/* ---- _RegInterp ---- */

typedef VEC(int64_t) I64Vec;
typedef VEC(StrList) ArgLists;

typedef struct RegCtx {
    const StrMap *family;
    const char *text;
    bool has_level;
    int64_t level;
    bool has_team;
    int64_t team;
    const StrMap *names; /* self.consts */
    StrMap sites;        /* name -> ArgLists* */
    StrMap hits;         /* _hits: name -> 0/1 */
    StrMap visited;
    VEC(I64Vec) sets;    /* id k -> sets.v[k-1]: (group, anim) pairs, flat and sorted */
} RegCtx;

static void rc_init(RegCtx *rc, const StrMap *family, const char *text, const StrMap *names)
{
    memset(rc, 0, sizeof *rc);
    rc->family = family;
    rc->text = text ? text : "";
    rc->names = names;
    smap_init(&rc->sites);
    smap_init(&rc->hits);
    smap_init(&rc->visited);
}

static void rc_free(RegCtx *rc)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&rc->sites, &i, &k, &v)) {
        ArgLists *l = v.p;
        for (size_t j = 0; j < l->n; j++) strlist_free(&l->v[j]);
        VEC_FREE(l);
        free(l);
    }
    smap_free(&rc->sites);
    smap_free(&rc->hits);
    smap_free(&rc->visited);
    for (size_t j = 0; j < rc->sets.n; j++) VEC_FREE(&rc->sets.v[j]);
    VEC_FREE(&rc->sets);
}

static int cmp_pair(const void *a, const void *b)
{
    const int64_t *x = a, *y = b;
    if (x[0] != y[0]) return x[0] < y[0] ? -1 : 1;
    if (x[1] != y[1]) return x[1] < y[1] ? -1 : 1;
    return 0;
}

/* frozenset(pairs): its id, taking pairs */
static int64_t intern_set(RegCtx *rc, I64Vec *pairs)
{
    size_t k = 0, n = pairs->n / 2;
    qsort(pairs->v, n, 2 * sizeof(int64_t), cmp_pair);
    for (size_t i = 0; i < n; i++) {
        if (k && pairs->v[2 * (k - 1)] == pairs->v[2 * i] && pairs->v[2 * (k - 1) + 1] == pairs->v[2 * i + 1]) continue;
        pairs->v[2 * k] = pairs->v[2 * i];
        pairs->v[2 * k + 1] = pairs->v[2 * i + 1];
        k++;
    }
    pairs->n = 2 * k;
    for (size_t j = 0; j < rc->sets.n; j++)
        if (rc->sets.v[j].n == pairs->n && !memcmp(rc->sets.v[j].v, pairs->v, pairs->n * sizeof(int64_t))) {
            VEC_FREE(pairs);
            return (int64_t)j + 1;
        }
    VEC_PUSH(&rc->sets, *pairs);
    memset(pairs, 0, sizeof *pairs);
    return (int64_t)rc->sets.n;
}

static bool hook_reaches(void *ctx, const char *name)
{
    RegCtx *rc = ctx;
    return sh_set_has(rc->family, name);
}

static bool hook_lookup_in(void *ctx, const CtState *st, const CtFrame *fr, const char *name, int64_t *out)
{
    RegCtx *rc = ctx;
    PyReMatch *m = pyre_match(ct_lv_re(), name, 0, PYRE_END);
    bool r = false;
    (void)st;
    if (m) {
        char *base = pyre_m_group(m, 1);
        if (!is_obj(fr, base)) {
            char *fld = pyre_m_group(m, 2);
            if (!strcmp(fld, "atck_level") && rc->has_level) {
                *out = rc->level;
                r = true;
            } else if (!strcmp(fld, "team_type") && rc->has_team) {
                *out = rc->team;
                r = true;
            }
            free(fld);
        }
        free(base);
        pyre_match_free(m);
    }
    return r;
}

static CtStatus hook_assign(void *ctx, CtInterp *it, const char *text, const CtStates *states, const CtFrame *fr)
{
    RegCtx *rc = ctx;
    CtAssign parts = ct_split_assign(text);
    if (parts.lvs.n < 1) {
        ct_assign_free(&parts);
        return CT_OK;
    }
    for (size_t i = 0; i < states->n; i++) {
        CtState *s = states->v[i];
        for (size_t j = 0; j < parts.lvs.n; j++) {
            const char *lv = parts.lvs.v[j].lv;
            PyReMatch *m;
            if (parts.lvs.v[j].op[0]) continue;
            if (rc->has_level) {
                PyReMatch *mlv = pyre_match(ct_lv_re(), lv, 0, PYRE_END);
                if (mlv) {
                    char *b = pyre_m_group(mlv, 1), *fld = pyre_m_group(mlv, 2);
                    if (is_obj(fr, b) && !strcmp(fld, "atck_level")) {
                        bool present, known;
                        int64_t v;
                        env_get(s, key_level(), &present, &known, &v);
                        if (!known) {
                            PyReMatch *r = pyre_search(pyre_cached("->\\s*atck_level\\b", 0), parts.rhs, 0, PYRE_END);
                            if (r) ct_state_set(s, key_level(), true, rc->level);
                            pyre_match_free(r);
                        }
                    }
                    free(b);
                    free(fld);
                    pyre_match_free(mlv);
                }
            }
            m = pyre_match(dot_field_re(), lv, 0, PYRE_END);
            if (m) {
                char *b = pyre_m_group(m, 1);
                if (is_obj(fr, b)) {
                    char *g2 = pyre_m_group(m, 2), *nm = sh_norm(g2);
                    int64_t v = 0;
                    bool known = ct_interp_value_of(it, parts.rhs, s, fr, &v);
                    ct_state_set(s, obj_key(nm), known, v);
                    free(nm);
                    free(g2);
                }
                free(b);
                pyre_match_free(m);
            }
        }
    }
    ct_assign_free(&parts);
    return CT_OK;
}

static void hook_call_func(void *ctx, const char *name, const StrList *args)
{
    RegCtx *rc = ctx;
    SmapVal v;
    StrList copy = {0};
    sh_set_add(&rc->visited, name);
    if (!smap_get(&rc->sites, name, &v)) {
        v.p = util_xcalloc(1, sizeof(ArgLists));
        smap_set(&rc->sites, name, v);
    }
    for (size_t i = 0; i < args->n; i++) strlist_push(&copy, args->v[i]);
    VEC_PUSH((ArgLists *)v.p, copy);
}

/* _arg_val: false for None */
static bool arg_val(const CtInterp *it, const char *expr, const CtState *st, const CtFrame *fr, int64_t *out)
{
    PyReMatch *m;
    bool r = false;
    if (ct_interp_value_of(it, expr, st, fr, out)) return true;
    m = pyre_match(dot_field_re(), expr, 0, PYRE_END);
    if (m) {
        char *b = pyre_m_group(m, 1);
        if (is_obj(fr, b)) {
            char *g2 = pyre_m_group(m, 2), *nm = sh_norm(g2);
            bool present, known;
            env_get(st, obj_key(nm), &present, &known, out);
            r = known;
            free(nm);
            free(g2);
        }
        free(b);
        pyre_match_free(m);
    }
    return r;
}

static bool consts_strip_cb(void *ctx, const char *name, int64_t *out) /* lambda t: self.consts.get(t.strip()) */
{
    const StrMap *names = ctx;
    char *s = util_py_strip(name);
    SmapVal v;
    bool ok = smap_get(names, s, &v);
    free(s);
    if (ok) *out = v.i;
    return ok;
}

static bool consts_cb(void *ctx, const char *name, int64_t *out) /* lambda n: names.get(n) */
{
    SmapVal v;
    if (!smap_get(ctx, name, &v)) return false;
    *out = v.i;
    return true;
}

static PyRe *compile_dyn(const char *pat)
{
    return pyre_cached(pat, 0);
}

/* _table_column: CT_OK with *found false for None; CT_INTERNAL for the IndexError of a declaration without a space */
static CtStatus table_column(const char *text, const char *arg, const char *field, const StrMap *names, I64Vec *out, bool *found)
{
    PyReMatch *m = pyre_match(pyre_cached("^\\s*&\\s*(\\w+)\\s*\\[.*\\]\\s*$", PYRE_S), arg, 0, PYRE_END);
    PyReMatch *head = NULL, *sm = NULL;
    char *table = NULL, *esc = NULL, *body = NULL;
    StrList fields = {0};
    CtStatus st = CT_OK;
    StrBuf sb;
    *found = false;
    memset(out, 0, sizeof *out);
    sb_init(&sb);
    if (!m) goto done;
    table = pyre_m_group(m, 1);
    esc = pyre_escape(table);
    sb_printf(&sb, "\\b(\\w+)\\s+%s\\s*\\[[^\\]]*\\]\\s*=\\s*\\{", esc);
    {
        PyRe *re = compile_dyn(sb.s);
        head = pyre_search(re, text, 0, PYRE_END);
    }
    if (!head) goto done;
    {
        char *hg = pyre_m_group(head, 1), *hesc = pyre_escape(hg);
        PyRe *re;
        sb_clear(&sb);
        sb_printf(&sb, "typedef\\s+struct\\s+\\w*\\s*\\{([^}]*)\\}\\s*%s\\s*;", hesc);
        re = compile_dyn(sb.s);
        sm = pyre_search(re, text, 0, PYRE_END);
        free(hesc);
        free(hg);
    }
    if (!sm) goto done;
    body = pyre_m_group(sm, 1);
    {
        StrList decls = util_py_split(body, ";");
        for (size_t i = 0; i < decls.n && st == CT_OK; i++) {
            char *decl = util_py_strip(decls.v[i]);
            if (decl[0]) {
                size_t w = 0;
                while (decl[w] && !util_py_isspace((unsigned char)decl[w])) w++;
                if (!decl[w]) {
                    st = ct_internal("IndexError", "list index out of range");
                } else {
                    char *rest = util_py_lstrip(decl + w);
                    StrList fs = util_py_split(rest, ",");
                    for (size_t j = 0; j < fs.n; j++) {
                        char *a = util_py_strip(fs.v[j]);
                        VEC_PUSH(&fields, util_py_lstrip_chars(a, "*"));
                        free(a);
                    }
                    strlist_free(&fs);
                    free(rest);
                }
            }
            free(decl);
        }
        strlist_free(&decls);
    }
    if (st != CT_OK) goto done;
    {
        size_t fi = 0;
        int64_t start, close;
        StrList rows;
        bool ok = true;
        while (fi < fields.n && strcmp(fields.v[fi], field) != 0) fi++;
        if (fi == fields.n) goto done;
        start = pyre_m_end(head, 0) - 1;
        if (ct_match_close(text, start, &close) != CT_OK) {
            code_timing_err_clear(); /* except _REFUSALS: return None */
            goto done;
        }
        {
            char *inner = util_xstrndup(text + start + 1, (size_t)(close - start - 1));
            rows = ct_split_top(inner, ',');
            free(inner);
        }
        for (size_t r = 0; r < rows.n && ok; r++) {
            char *row = util_py_strip(rows.v[r]);
            size_t len = strlen(row);
            if (!len) {
                free(row);
                continue;
            }
            if (row[0] != '{' || row[len - 1] != '}') {
                ok = false;
            } else {
                char *in = util_xstrndup(row + 1, len >= 2 ? len - 2 : 0);
                StrList raw = ct_split_top(in, ',');
                StrList cells = {0};
                int64_t v;
                for (size_t c = 0; c < raw.n; c++) {
                    char *cs = util_py_strip(raw.v[c]);
                    if (cs[0]) VEC_PUSH(&cells, cs);
                    else free(cs);
                }
                if (cells.n != fields.n || !code_timing_evaluate(cells.v[fi], consts_strip_cb, (void *)names, &v)) ok = false;
                else VEC_PUSH(out, v);
                strlist_free(&cells);
                strlist_free(&raw);
                free(in);
            }
            free(row);
        }
        strlist_free(&rows);
        if (ok && out->n) *found = true;
    }
done:
    if (!*found) VEC_FREE(out);
    strlist_free(&fields);
    free(body);
    free(esc);
    free(table);
    pyre_match_free(sm);
    pyre_match_free(head);
    pyre_match_free(m);
    sb_free(&sb);
    return st;
}

/* candidates: *id the set's id, 0 for "?" */
static CtStatus candidates(RegCtx *rc, const CtInterp *it, const char *g, const char *a, const CtState *st, const CtFrame *fr,
                           int64_t *id)
{
    int64_t gv = 0, av = 0;
    bool gk = arg_val(it, g, st, fr, &gv), ak = arg_val(it, a, st, fr, &av);
    PyReMatch *m;
    char *param, *field;
    StrList params;
    size_t pi = 0;
    SmapVal sv;
    I64Vec pairs = {0};
    CtStatus status = CT_OK;
    *id = 0;
    if (gk && ak) {
        VEC_PUSH(&pairs, gv);
        VEC_PUSH(&pairs, av);
        *id = intern_set(rc, &pairs);
        return CT_OK;
    }
    m = pyre_match(pyre_cached("^\\s*(\\w+)\\s*->\\s*(\\w+)\\s*$", 0), a, 0, PYRE_END);
    if (!gk || !m) {
        pyre_match_free(m);
        return CT_OK;
    }
    param = pyre_m_group(m, 1);
    field = pyre_m_group(m, 2);
    pyre_match_free(m);
    params = code_timing_params(fr->fn);
    while (pi < params.n && strcmp(params.v[pi], param) != 0) pi++;
    if (pi < params.n && smap_get(&rc->sites, fr->name, &sv) && ((ArgLists *)sv.p)->n) {
        const ArgLists *sites = sv.p;
        bool unknown = false;
        for (size_t s = 0; s < sites->n && !unknown && status == CT_OK; s++) {
            I64Vec vals;
            bool found;
            if (pi >= sites->v[s].n) {
                unknown = true;
                break;
            }
            status = table_column(rc->text, sites->v[s].v[pi], field, rc->names, &vals, &found);
            if (status != CT_OK) break;
            if (!found) {
                unknown = true;
                break;
            }
            for (size_t k = 0; k < vals.n; k++) {
                VEC_PUSH(&pairs, gv);
                VEC_PUSH(&pairs, vals.v[k]);
            }
            VEC_FREE(&vals);
        }
        if (status == CT_OK && !unknown && pairs.n) *id = intern_set(rc, &pairs);
    }
    VEC_FREE(&pairs);
    strlist_free(&params);
    free(param);
    free(field);
    return status;
}

static CtStatus hook_engine_call(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                                 const CtFrame *fr, CtStates *out)
{
    RegCtx *rc = ctx;
    if ((!strcmp(name, "pl_char_set") || !strcmp(name, "pl_char_set2")) && args->n && is_obj_stripped(fr, args->v[0]) && args->n > 2) {
        for (size_t i = 0; i < states->n && i < out->n; i++) {
            int64_t id;
            CtStatus st = candidates(rc, it, args->v[1], args->v[2], states->v[i], fr, &id);
            if (st != CT_OK) return st;
            ct_state_set(out->v[i], key_set(), true, id);
        }
    }
    return CT_OK;
}

/* runs_hit_work_set: whether a routine the repository index reaches from name (itself included) through the calls in
 * its definitions names hit_work_set. The Python's search with its stack finds the same: a path cut at a routine already
 * on the stack is searched from that routine. The index is always built here, so None does not occur. */
static int runs_hit_work_set_answer = -1; /* sh_test_set_runs_hit_work_set */

void sh_test_set_runs_hit_work_set(int answer)
{
    runs_hit_work_set_answer = answer;
}

bool sh_hit_work_set_search(const CtRepoIndex *idx, const char *name)
{
    StrMap seen;
    StrList todo = {0};
    bool found = false;
    smap_init(&seen);
    strlist_push(&todo, name);
    while (todo.n && !found) {
        char *cur = todo.v[--todo.n];
        size_t n;
        if (!sh_set_has(&seen, cur)) {
            sh_set_add(&seen, cur);
            if (ct_repo_index_defs(idx, cur, &n)) {
                for (size_t i = 0; i < n && !found; i++) {
                    const char *body = ct_repo_index_def_body(idx, cur, i);
                    PyReMatch *m = pyre_search(pyre_cached("\\bhit_work_set\\b", 0), body, 0, PYRE_END);
                    if (m) {
                        found = true;
                        pyre_match_free(m);
                    } else {
                        PyReFindall fa = pyre_findall(pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\(", 0), body, 0, PYRE_END);
                        size_t dn;
                        for (size_t k = 0; k < fa.n; k++)
                            if (strcmp(fa.v[k], cur) != 0 && !sh_set_has(&seen, fa.v[k]) && ct_repo_index_defs(idx, fa.v[k], &dn))
                                strlist_push(&todo, fa.v[k]);
                        pyre_findall_free(&fa);
                    }
                }
            }
        }
        free(cur);
    }
    strlist_free(&todo);
    smap_free(&seen);
    return found;
}

static bool runs_hit_work_set(RegCtx *rc, const char *name)
{
    SmapVal v;
    bool found;
    if (runs_hit_work_set_answer >= 0) return runs_hit_work_set_answer != 0;
    if (smap_get(&rc->hits, name, &v)) {
        found = v.i != 0;
    } else {
        found = sh_hit_work_set_search(ct_repo_index_current(), name);
        smap_set(&rc->hits, name, smap_val_i(found));
    }
    repo_values_note_hit_work(name, found); /* a hit of the cache above still depends on the definitions */
    return found;
}

static CtStatus hook_opaque(void *ctx, CtInterp *it, const char *name, const StrList *args, const CtStates *states,
                            const CtFrame *fr, CtStates *out)
{
    RegCtx *rc = ctx;
    bool on_obj = false;
    CtStates cur = ct_states_dup(states);
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    for (size_t i = 0; i < args->n && !on_obj; i++) on_obj = is_obj_stripped(fr, args->v[i]);
    if (on_obj && !strcmp(name, "Push_work")) {
        CtStates nw = {0};
        for (size_t i = 0; i < cur.n; i++) {
            CtState *t = ct_state_copy(it, cur.v[i]);
            ct_state_set(t, key_freed(), true, 1);
            VEC_PUSH(&nw, t);
        }
        ct_states_free(it, &cur);
        cur = nw;
        st = ct_interp_uniq_states(it, &cur);
    }
    if (st == CT_OK && on_obj && (!strcmp(name, "hit_work_set") || runs_hit_work_set(rc, name))) {
        bool hws = !strcmp(name, "hit_work_set");
        CtStates nw = {0};
        for (size_t i = 0; i < cur.n; i++) {
            CtState *t = ct_state_copy(it, cur.v[i]);
            bool present, known;
            int64_t v;
            env_get(t, key_reg(), &present, &known, &v);
            if (!(known && v == 1)) ct_state_set(t, key_reg(), hws, hws ? 1 : 0);
            VEC_PUSH(&nw, t);
        }
        ct_states_free(it, &cur);
        cur = nw;
        st = ct_interp_uniq_states(it, &cur);
    }
    if (st != CT_OK) {
        ct_states_free(it, &cur);
        return st;
    }
    *out = cur;
    return CT_OK;
}

static void rc_hooks(RegCtx *rc, CtInterpHooks *h)
{
    h->ctx = rc;
    h->reaches = hook_reaches;
    h->lookup_in = hook_lookup_in;
    h->assign = hook_assign;
    h->call_func = hook_call_func;
    h->engine_call = hook_engine_call;
    h->opaque = hook_opaque;
}

/* ---- the run of one work routine ---- */

typedef struct RegRun {
    RegCtx rc;
    CtInterpHooks hooks;
    StrMap assigned; /* unknown_fields, as a set */
    StrList unknown; /* sorted(assigned) */
    CtInterp *it;
    CtStates finals;
} RegRun;

/* the setters' fields, a _RegInterp, the first call and the finals that set an animation and keep the work */
static CtStatus reg_run(RegRun *r, const StrMap *funcs, const StrMap *tables, const StrMap *names, const StrMap *family,
                        const char *text, const StrList *setters, const char *entry, const int64_t *level, bool team)
{
    CtStates res;
    CtState *init;
    CtStatus st;
    smap_init(&r->assigned);
    memset(&r->finals, 0, sizeof r->finals);
    for (size_t i = 0; i < setters->n; i++) ct_fields_written(funcs, setters->v[i], &r->assigned);
    r->unknown = sh_set_sorted(&r->assigned);
    r->it = ct_interp_new(funcs, tables, names, NULL, true, &r->unknown, NULL);
    rc_init(&r->rc, family, text, names);
    if (level) {
        r->rc.has_level = true;
        r->rc.level = *level;
    }
    if (team) {
        r->rc.has_team = true;
        r->rc.team = 0;
    }
    rc_hooks(&r->rc, &r->hooks);
    ct_interp_set_hooks(r->it, &r->hooks);
    init = ct_state_new(r->it);
    if (level) ct_state_set(init, key_level(), true, *level);
    st = ct_interp_run_entry(r->it, entry, init, &res);
    ct_state_free(r->it, init);
    if (st != CT_OK) return st;
    for (size_t i = 0; i < res.n; i++) {
        bool present, known;
        int64_t v;
        env_get(res.v[i], key_set(), &present, &known, &v);
        if (present && !env_truthy(res.v[i], key_freed())) VEC_PUSH(&r->finals, res.v[i]);
        else ct_state_free(r->it, res.v[i]);
    }
    VEC_FREE(&res);
    return CT_OK;
}

static void reg_run_free(RegRun *r)
{
    if (r->it) {
        ct_states_free(r->it, &r->finals);
        ct_interp_free(r->it);
    }
    rc_free(&r->rc);
    strlist_free(&r->unknown);
    smap_free(&r->assigned);
}

/* _field: false for None */
static bool field_of(const RegRun *r, const CtState *s, const char *field, int64_t *out)
{
    bool present, known;
    env_get(s, obj_key(field), &present, &known, out);
    if (present) return known;
    *out = 0;
    return !sh_set_has(&r->assigned, field);
}

static bool flag_set(const RegRun *r, const CtState *s) /* _flag_set */
{
    int64_t v;
    return field_of(r, s, "atck_flag", &v) && v != 0;
}

static bool is_stage_field(const char *f)
{
    PyReMatch *m = pyre_match(stage_field_re(), f, 0, PYRE_END);
    pyre_match_free(m);
    return m != NULL;
}

/* the stage fields of s.env: "O.routine_N" without the "O." */
static void env_stages(const CtState *s, StrMap *out)
{
    for (size_t i = 0; i < s->env.n; i++) {
        const char *k = s->env.v[i].key;
        if (util_startswith(k, CT_OBJ ".") && is_stage_field(k + 2)) sh_set_add(out, k + 2);
    }
}

/* _second_call */
static CtStatus second_call(RegRun *r, const char *entry, const CtState *first, bool *ok)
{
    StrMap stage_set;
    StrList stages;
    I64Vec before = {0};
    CtState *ns;
    CtStates res;
    CtStatus st;
    size_t staying = 0;
    *ok = false;
    smap_init(&stage_set);
    env_stages(first, &stage_set);
    for (size_t i = 0; i < r->unknown.n; i++)
        if (is_stage_field(r->unknown.v[i])) sh_set_add(&stage_set, r->unknown.v[i]);
    stages = sh_set_sorted(&stage_set);
    smap_free(&stage_set);
    for (size_t i = 0; i < stages.n; i++) {
        int64_t v;
        if (!field_of(r, first, stages.v[i], &v)) {
            strlist_free(&stages);
            VEC_FREE(&before);
            return CT_OK;
        }
        VEC_PUSH(&before, v);
    }
    ns = ct_state_new(r->it);
    for (size_t i = 0; i < first->env.n; i++) {
        const CtEnvEnt *e = &first->env.v[i];
        if (e->key != key_reg() && e->key != key_set()) ct_state_set(ns, e->key, e->known, e->val);
    }
    st = ct_interp_run_entry(r->it, entry, ns, &res);
    ct_state_free(r->it, ns);
    if (st != CT_OK) {
        strlist_free(&stages);
        VEC_FREE(&before);
        return st;
    }
    *ok = true;
    for (size_t i = 0; i < res.n && *ok; i++) {
        const CtState *s = res.v[i];
        StrMap after_set;
        StrList after;
        bool none = false, moved = false;
        int64_t reg;
        bool present, known;
        smap_init(&after_set);
        for (size_t j = 0; j < stages.n; j++) sh_set_add(&after_set, stages.v[j]);
        env_stages(s, &after_set);
        after = sh_set_sorted(&after_set);
        smap_free(&after_set);
        if (env_truthy(s, key_freed())) {
            strlist_free(&after);
            continue;
        }
        for (size_t j = 0; j < after.n; j++) {
            int64_t v, b = 0;
            if (!field_of(r, s, after.v[j], &v)) {
                none = true;
                break;
            }
            for (size_t k = 0; k < stages.n; k++)
                if (!strcmp(stages.v[k], after.v[j])) b = before.v[k];
            if (v != b) moved = true;
        }
        strlist_free(&after);
        if (none) {
            *ok = false;
            break;
        }
        if (moved) continue;
        staying++;
        env_get(s, key_reg(), &present, &known, &reg);
        if (!present) {
            known = true;
            reg = 0;
        }
        if (!known || reg != 1 || !flag_set(r, s)) *ok = false;
    }
    if (*ok && !staying) *ok = false;
    ct_states_free(r->it, &res);
    strlist_free(&stages);
    VEC_FREE(&before);
    return CT_OK;
}

/* names = dict(_hit_defines()); names.update(consts or {}) */
static void names_init(StrMap *names, const StrMap *consts)
{
    smap_copy(names, sh_hit_defines());
    if (consts) {
        size_t i = 0;
        const char *k;
        SmapVal v;
        while (smap_next(consts, &i, &k, &v)) smap_set(names, k, v);
    }
}

/* ---- Cause B: shot_register_lag ---- */

bool shot_hit_register_lag(const StrMap *funcs, const StrList *anchors, ShotBoxed boxed, void *boxed_ctx, const StrMap *tables,
                           const StrMap *consts, const char *text, int64_t *out)
{
    ShFuncs f;
    StrMap family, names, entries;
    StrList roots;
    bool v0 = false, v1 = false, none = false;
    CtStatus st;
    size_t i = 0;
    const char *entry;
    SmapVal ev;
    if (sh_test_readers_none()) return false;
    sh_funcs_init(&f, funcs, tables);
    if (!sh_family(&f, anchors, &family, &roots)) {
        sh_funcs_free(&f);
        return false;
    }
    strlist_free(&roots);
    names_init(&names, consts);
    st = ct_work_entries(funcs, &entries);
    while (st == CT_OK && !none && smap_next(&entries, &i, &entry, &ev)) {
        RegRun r;
        if (!sh_set_has(&family, entry)) continue;
        memset(&r, 0, sizeof r);
        st = reg_run(&r, funcs, tables, &names, &family, text, ev.p, entry, NULL, false);
        for (size_t k = 0; st == CT_OK && !none && k < r.finals.n; k++) {
            const CtState *s = r.finals.v[k];
            bool present, known;
            int64_t reg, set_id;
            bool bad = false, second;
            env_get(s, key_reg(), &present, &known, &reg);
            if (!present) {
                known = true;
                reg = 0;
            }
            if (!known || !flag_set(&r, s)) {
                none = true;
                break;
            }
            if (reg == 1) {
                v0 = true;
                continue;
            }
            env_get(s, key_set(), &present, &known, &set_id);
            if (set_id == 0) {
                none = true;
                break;
            }
            {
                const I64Vec *pairs = &r.rc.sets.v[set_id - 1];
                for (size_t p = 0; p + 1 < pairs->n; p += 2)
                    if (boxed(boxed_ctx, pairs->v[p], pairs->v[p + 1]) != 1) bad = true;
            }
            if (bad) {
                none = true;
                break;
            }
            st = second_call(&r, entry, s, &second);
            if (st == CT_OK && !second) none = true;
            if (st == CT_OK && second) v1 = true;
        }
        reg_run_free(&r);
    }
    if (st != CT_OK) ct_refused("shot_register_lag", st);
    ct_work_entries_free(&entries);
    smap_free(&names);
    smap_free(&family);
    sh_funcs_free(&f);
    if (st != CT_OK || none || v0 == v1) return false;
    *out = v1 ? 1 : 0;
    return true;
}

/* ---- Cause C: shot_atck_no ---- */

static bool set_has(const RegCtx *rc, int64_t id, const CtAnim *a)
{
    const I64Vec *pairs = &rc->sets.v[id - 1];
    for (size_t p = 0; p + 1 < pairs->n; p += 2)
        if (pairs->v[p] == a->group && pairs->v[p + 1] == a->anim) return true;
    return false;
}

bool shot_hit_atck_no(const StrMap *funcs, const StrList *anchors, const CtAnim *target, const int64_t *level, const StrMap *tables,
                      const StrMap *consts, const char *text, int64_t *out)
{
    ShFuncs f;
    StrMap family, names, entries, shot, visited;
    StrList roots;
    I64Vec verdicts = {0};
    bool none = false, have_shot = false;
    int64_t verdict = 0;
    CtStatus st;
    sh_funcs_init(&f, funcs, tables);
    if (!sh_family(&f, anchors, &family, &roots)) {
        sh_funcs_free(&f);
        return false;
    }
    names_init(&names, consts);
    smap_init(&visited);
    st = ct_work_entries(funcs, &entries);
    if (st == CT_OK) {
        st = sh_shot_names(&f, &family, &roots, &shot);
        have_shot = true;
    }
    if (st == CT_OK) {
        size_t i = 0;
        const char *entry;
        SmapVal ev;
        while (smap_next(&entries, &i, &entry, &ev)) sh_set_add(&visited, entry);
        i = 0;
        while (st == CT_OK && !none && smap_next(&entries, &i, &entry, &ev)) {
            RegRun r;
            if (!sh_set_has(&family, entry)) continue;
            sh_set_add(&visited, entry);
            memset(&r, 0, sizeof r);
            st = reg_run(&r, funcs, tables, &names, &family, text, ev.p, entry, level, true);
            if (st == CT_OK) {
                CtStates use = {0};
                size_t j = 0;
                const char *k;
                SmapVal kv;
                while (smap_next(&r.rc.visited, &j, &k, &kv)) sh_set_add(&visited, k);
                if (target)
                    for (size_t s = 0; s < r.finals.n; s++) {
                        bool present, known;
                        int64_t id;
                        env_get(r.finals.v[s], key_set(), &present, &known, &id);
                        if (id == 0 || set_has(&r.rc, id, target)) VEC_PUSH(&use, r.finals.v[s]);
                    }
                if (!use.n)
                    for (size_t s = 0; s < r.finals.n; s++) VEC_PUSH(&use, r.finals.v[s]);
                for (size_t s = 0; s < use.n && !none; s++) {
                    bool present, known, dup = false;
                    int64_t v;
                    env_get(use.v[s], key_atck_no(), &present, &known, &v);
                    if (!present || !known || v <= 0) {
                        none = true;
                        break;
                    }
                    for (size_t d = 0; d < verdicts.n; d++)
                        if (verdicts.v[d] == v) dup = true;
                    if (!dup) VEC_PUSH(&verdicts, v);
                }
                VEC_FREE(&use);
            }
            reg_run_free(&r);
        }
    }
    if (st == CT_OK && !none) {
        if (verdicts.n != 1) {
            none = true;
        } else {
            StrList sorted = sh_set_sorted(&family);
            PyRe *write_re = pyre_cached("\\b(\\w+)\\s*->\\s*atck_no\\s*=(?!=)\\s*([^;]+);", 0);
            verdict = verdicts.v[0];
            for (size_t n = 0; n < sorted.n && !none; n++) {
                SmapVal ov;
                const StrMap *own;
                PyReIter *iter;
                PyReMatch *m;
                if (sh_set_has(&visited, sorted.v[n])) continue;
                own = smap_get(&shot, sorted.v[n], &ov) ? ov.p : NULL;
                if (!own || !smap_len(own)) continue;
                iter = pyre_finditer(write_re, sh_text(&f, sorted.v[n]), 0, PYRE_END);
                while (!none && (m = pyre_iter_next(iter))) {
                    char *g1 = pyre_m_group(m, 1);
                    if (sh_set_has(own, g1)) {
                        char *g2 = pyre_m_group(m, 2), *rhs = util_py_strip(g2);
                        int64_t v;
                        if (!code_timing_evaluate(rhs, consts_cb, &names, &v) || v != verdict) none = true;
                        free(rhs);
                        free(g2);
                    }
                    free(g1);
                    pyre_match_free(m);
                }
                pyre_iter_free(iter);
            }
            strlist_free(&sorted);
        }
    }
    if (st != CT_OK) ct_refused("shot_atck_no", st);
    if (have_shot) sh_bound_free(&shot);
    ct_work_entries_free(&entries);
    VEC_FREE(&verdicts);
    smap_free(&visited);
    smap_free(&names);
    smap_free(&family);
    strlist_free(&roots);
    sh_funcs_free(&f);
    if (st != CT_OK || none) return false;
    *out = verdict;
    return true;
}
