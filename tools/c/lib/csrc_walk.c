/* csrc_walk: class FunctionWalker of tools/move_editor/csrc.py, with _fields_of, _stepped_in and _tag.
 *
 * The C walker is an object: csrc_walker_new, csrc_walker_walk (many times, the state carries over) and csrc_walker_free. Every
 * set of versions is a bit mask over the walker's distinct versions in sorted order, so `sorted(allowed)` and `min(allowed)`
 * are the bit order. The Python's merged env dict (defs, the version's fields, the combo, the form) is a stack of layers.
 *
 * A c_eval that raises something other than Unknown (the name `__tables__`, a TypeError) leaves the walk through longjmp:
 * the walker keeps the state the walk had reached, as the Python's does, and the strings the walk held at that moment leak.
 * An int64 overflow in c_eval stops the program (util.h). */
#include <stdio.h>
#include <string.h>

#include "csrc.h"

/* ---- small helpers ---- */

static CVerSet bit(size_t i)
{
    return (CVerSet)1 << i;
}

static CVerSet all_set(const CWalker *w)
{
    return w->nvers >= 64 ? ~(CVerSet)0 : (bit(w->nvers) - 1);
}

static size_t lowest_bit(CVerSet s)
{
    size_t i = 0;
    while (!(s & bit(i))) i++;
    return i;
}

static int64_t count_char(const char *s, char c)
{
    int64_t n = 0;
    for (; *s; s++)
        if (*s == c) n++;
    return n;
}

/* s[a:b] for 0 <= a, b <= len. Malloc'ed. */
static char *substr(const char *s, int64_t a, int64_t b)
{
    if (b <= a) return util_xstrdup("");
    return util_xstrndup(s + a, (size_t)(b - a));
}

static void set_str(char **field, const char *s)
{
    char *n = util_xstrdup(s);
    free(*field);
    *field = n;
}

static int ver_cmp(const CVer *a, const CVer *b)
{
    if (a->level != b->level) return a->level < b->level ? -1 : 1;
    if (a->pk != b->pk) return a->pk < b->pk ? -1 : 1;
    return 0;
}

static int ver_qcmp(const void *a, const void *b)
{
    return ver_cmp(a, b);
}

static int ver_index(const CWalker *w, CVer v)
{
    for (size_t i = 0; i < w->nvers; i++)
        if (ver_cmp(&w->vers[i], &v) == 0) return (int)i;
    return -1;
}

static void lineset_del(CLineSet *s, int64_t line)
{
    for (size_t i = 0; i < s->n; i++) {
        if (s->v[i] == line) {
            memmove(s->v + i, s->v + i + 1, (s->n - 1 - i) * sizeof *s->v);
            s->n--;
            return;
        }
    }
}

static _Noreturn void raise_exc(CWalker *w, const char *name)
{
    w->raised = name;
    longjmp(w->jb, 1);
}

/* ---- events ---- */

void csrc_events_free(CEventVec *ev)
{
    for (size_t i = 0; i < ev->n; i++) csrc_event_free(&ev->v[i]);
    VEC_FREE(ev);
}

static CEvent *push_event(CEventVec *evs, const char *kind, const CFunc *fn, int64_t lineno, CVer v)
{
    CEvent e;
    csrc_event_init(&e, kind, fn->name, lineno, v);
    VEC_PUSH(evs, e);
    return &evs->v[evs->n - 1];
}

/* ---- _fields_of, _stepped_in, _tag ---- */

/* _fields_of: the names an expression reads. */
static StrList fields_of(const char *expr)
{
    char *n = csrc_normalize_expr(expr);
    PyReFindall fa = pyre_findall(pyre_cached("(?:\\b\\w+\\s*->\\s*)?\\b([A-Za-z_]\\w*)\\b(?!\\s*\\()", 0), n, 0, PYRE_END);
    StrList out = {0};
    for (size_t i = 0; i < fa.n; i++) strlist_push(&out, fa.v[i]);
    pyre_findall_free(&fa);
    free(n);
    return out;
}

/* _stepped_in over the function's text. */
static bool stepped_in(const char *text, const char *name)
{
    char *n = pyre_escape(name);
    StrBuf pat;
    bool hit;
    sb_init(&pat);
    sb_printf(&pat, "(?:\\+\\+|--)\\s*(?:\\w+\\s*->\\s*)?%s\\b|\\b%s\\s*(?:\\+\\+|--|(?:<<|>>|[-+*/%%&|^])=)", n, n);
    hit = csrc_re_search(pat.s, 0, text);
    sb_free(&pat);
    free(n);
    return hit;
}

/* _tag(combo, parts, extra) into e->tag. */
static void tag_into(const CWalker *w, CEvent *e, size_t ci, const char *const *parts, size_t nparts)
{
    StrList norm = {0};
    for (size_t i = 0; i < nparts; i++) {
        char *n = csrc_normalize_expr(parts[i]);
        strlist_push(&norm, n);
        free(n);
    }
    for (size_t k = 0; k < w->nextra; k++) {
        char *esc = pyre_escape(w->extra[k].name);
        StrBuf pat;
        bool used = false;
        SmapVal v;
        sb_init(&pat);
        sb_printf(&pat, "\\b%s\\b", esc);
        for (size_t i = 0; i < norm.n && !used; i++) used = csrc_re_search(pat.s, 0, norm.v[i]);
        if (used && smap_get(&w->combos[ci], w->extra[k].name, &v)) {
            CTag t;
            t.name = util_xstrdup(w->extra[k].name);
            t.value = v.i;
            VEC_PUSH(&e->tag, t);
        }
        sb_free(&pat);
        free(esc);
    }
    strlist_free(&norm);
}

/* ---- construction ---- */

static void maps_copy_or_init(StrMap *dst, const StrMap *src)
{
    if (src) smap_copy(dst, src);
    else smap_init(dst);
}

CWalker *csrc_walker_new(const CWalkerOpts *o)
{
    CWalker *w = util_xcalloc(1, sizeof *w);
    CVer *tmp;
    size_t n = 0;
    if (!o->defs) util_die("csrc_walker_new: defs is NULL");
    w->defs = o->defs;
    smap_init(&w->live);
    smap_init(&w->assigned);
    smap_init(&w->empty);
    /* the distinct versions, sorted; `versions` as given keeps its repeats and order */
    tmp = util_xcalloc(o->nversions ? o->nversions : 1, sizeof *tmp);
    memcpy(tmp, o->versions, o->nversions * sizeof *tmp);
    qsort(tmp, o->nversions, sizeof *tmp, ver_qcmp);
    w->vers = util_xcalloc(o->nversions ? o->nversions : 1, sizeof *w->vers);
    for (size_t i = 0; i < o->nversions; i++)
        if (n == 0 || ver_cmp(&w->vers[n - 1], &tmp[i]) != 0) w->vers[n++] = tmp[i];
    free(tmp);
    w->nvers = n;
    if (n > 64) util_die("csrc_walker_new: more than 64 distinct versions");
    w->norder = o->nversions;
    w->order = util_xcalloc(o->nversions ? o->nversions : 1, sizeof *w->order);
    for (size_t i = 0; i < o->nversions; i++) w->order[i] = (size_t)ver_index(w, o->versions[i]);
    /* extra: a deep copy */
    w->nextra = o->nextra;
    w->extra = util_xcalloc(o->nextra ? o->nextra : 1, sizeof *w->extra);
    for (size_t k = 0; k < o->nextra; k++) {
        int64_t *vals = util_xcalloc(o->extra[k].n ? o->extra[k].n : 1, sizeof *vals);
        memcpy(vals, o->extra[k].vals, o->extra[k].n * sizeof *vals);
        w->extra[k].name = util_xstrdup(o->extra[k].name);
        w->extra[k].vals = vals;
        w->extra[k].n = o->extra[k].n;
    }
    maps_copy_or_init(&w->form_env, o->form_env);
    w->has_form_env = smap_len(&w->form_env) > 0;
    maps_copy_or_init(&w->tables, o->tables);
    maps_copy_or_init(&w->atck_tables, o->atck_tables);
    smap_copy(&w->tbl, &w->tables);
    smap_init(&w->atck_tbl);
    {
        size_t it = 0;
        const char *key;
        SmapVal val;
        while (smap_next(&w->atck_tables, &it, &key, &val)) smap_set(&w->atck_tbl, key, val);
    }
    smap_init(&w->own_tables);
    w->refs = o->refs;
    w->ternary_targets = o->ternary_targets;
    w->has_sp_type = o->has_sp_type;
    w->sp_type = o->sp_type;
    smap_init(&w->sp_map);
    if (o->has_sp_type) smap_set(&w->sp_map, "pl_sp_type", smap_val_i(o->sp_type));
    w->has_level = util_xcalloc(n ? n : 1, sizeof *w->has_level);
    w->level_maps = util_xcalloc(n ? n : 1, sizeof *w->level_maps);
    for (size_t i = 0; i < n; i++) smap_init(&w->level_maps[i]);
    for (size_t k = 0; k < o->nlevel_map; k++) {
        int idx = ver_index(w, o->level_map[k].ver);
        if (idx >= 0) {
            w->has_level[idx] = true;
            smap_set(&w->level_maps[idx], "atck_level", smap_val_i(o->level_map[k].level));
        }
    }
    w->track_level = o->track_level;
    w->stance = NULL;
    if (o->stance) {
        /* the constants, so the pointer stays valid whatever the caller does with the text */
        if (!strcmp(o->stance, "ground")) w->stance = "ground";
        else if (!strcmp(o->stance, "crouch")) w->stance = "crouch";
        else if (!strcmp(o->stance, "air")) w->stance = "air";
    }
    maps_copy_or_init(&w->start, o->start);
    w->standard = o->standard;
    strlist_free(&w->switch_decided);
    /* _combos(): itertools.product over the extra values, the first key varying slowest */
    if (o->nextra == 0) {
        w->ncombos = 1;
        w->combos = util_xcalloc(1, sizeof *w->combos);
        smap_init(&w->combos[0]);
    } else {
        size_t total = 1;
        for (size_t k = 0; k < o->nextra; k++) total *= o->extra[k].n;
        w->ncombos = total;
        w->combos = util_xcalloc(total ? total : 1, sizeof *w->combos);
        for (size_t c = 0; c < total; c++) {
            size_t rest = c;
            smap_init(&w->combos[c]);
            for (size_t k = o->nextra; k-- > 0;) {
                size_t len = o->extra[k].n;
                smap_set(&w->combos[c], o->extra[k].name, smap_val_i(o->extra[k].vals[rest % len]));
                rest /= len;
            }
            /* the keys must be in the extra order: rebuild in that order */
            {
                StrMap ordered;
                smap_init(&ordered);
                for (size_t k = 0; k < o->nextra; k++) {
                    SmapVal v;
                    smap_get(&w->combos[c], o->extra[k].name, &v);
                    smap_set(&ordered, o->extra[k].name, v);
                }
                smap_free(&w->combos[c]);
                w->combos[c] = ordered;
            }
        }
    }
    /* self.env[v] = {"atck_level": v[0], "atck_pk": v[1], **self.start} */
    w->env = util_xcalloc(n ? n : 1, sizeof *w->env);
    for (size_t i = 0; i < n; i++) {
        size_t it = 0;
        const char *key;
        SmapVal val;
        smap_init(&w->env[i]);
        smap_set(&w->env[i], "atck_level", smap_val_i(w->vers[i].level));
        smap_set(&w->env[i], "atck_pk", smap_val_i(w->vers[i].pk));
        while (smap_next(&w->start, &it, &key, &val)) smap_set(&w->env[i], key, val);
    }
    return w;
}

void csrc_walker_free(CWalker *w)
{
    size_t it = 0;
    const char *key;
    SmapVal val;
    if (!w) return;
    while (smap_next(&w->live, &it, &key, &val)) {
        CLineSet *s = val.p;
        VEC_FREE(s);
        free(s);
    }
    smap_free(&w->live);
    for (size_t i = 0; i < w->dispatch.n; i++) {
        free(w->dispatch.v[i].table);
        free(w->dispatch.v[i].idx);
        free(w->dispatch.v[i].fn);
        VEC_FREE(&w->dispatch.v[i].vals);
    }
    VEC_FREE(&w->dispatch);
    it = 0;
    while (smap_next(&w->assigned, &it, &key, &val)) {
        CAssigned *a = val.p;
        VEC_FREE(&a->vals);
        free(a);
    }
    smap_free(&w->assigned);
    for (size_t i = 0; i < w->unread_chars.n; i++) free(w->unread_chars.v[i].func);
    VEC_FREE(&w->unread_chars);
    for (size_t i = 0; i < w->nvers; i++) {
        smap_free(&w->env[i]);
        smap_free(&w->level_maps[i]);
    }
    free(w->env);
    free(w->level_maps);
    free(w->has_level);
    free(w->vers);
    free(w->order);
    free(w->inline_guard);
    strlist_free(&w->switch_decided);
    for (size_t k = 0; k < w->nextra; k++) {
        free((char *)w->extra[k].name);
        free((int64_t *)w->extra[k].vals);
    }
    free(w->extra);
    for (size_t c = 0; c < w->ncombos; c++) smap_free(&w->combos[c]);
    free(w->combos);
    smap_free(&w->form_env);
    smap_free(&w->tables);
    smap_free(&w->atck_tables);
    smap_free(&w->tbl);
    smap_free(&w->atck_tbl);
    smap_free(&w->sp_map);
    smap_free(&w->start);
    smap_free(&w->empty);
    if (w->has_own) csrc_int_tables_free(&w->own_tables);
    free(w);
}

const CLineSet *csrc_walker_live(const CWalker *w, const char *name)
{
    SmapVal v;
    return smap_get(&w->live, name, &v) ? v.p : NULL;
}

static void live_add(CWalker *w, const char *name, int64_t line)
{
    SmapVal v;
    CLineSet *s;
    if (smap_get(&w->live, name, &v)) {
        s = v.p;
    } else {
        s = util_xcalloc(1, sizeof *s);
        smap_set(&w->live, name, smap_val_p(s));
    }
    csrc_lineset_add(s, line);
}

static CAssigned *assigned_for(CWalker *w, const char *name)
{
    SmapVal v;
    CAssigned *a;
    if (smap_get(&w->assigned, name, &v)) return v.p;
    a = util_xcalloc(1, sizeof *a);
    smap_set(&w->assigned, name, smap_val_p(a));
    return a;
}

/* ---- evaluation on the walker's layers ---- */

typedef struct {
    const StrMap *top[3]; /* layers above the form: single-key overrides */
    size_t ntop;
    const StrMap *tables; /* when tables_set: the env's __tables__ (NULL for the key absent) */
    bool tables_set;
} EnvX;

/* c_eval(expr, env) on the layers: true with *out, false for Unknown. Another exception leaves the walk. */
static bool eval_layers(CWalker *w, const char *expr, const StrMap *const *layers, size_t n, const StrMap *tables, int64_t *out)
{
    CEnv env;
    CEvalResult r;
    env.vars = NULL;
    env.tables = tables;
    r = csrc_c_eval_layered(expr, &env, layers, n);
    if (r.status == CEVAL_OK) {
        *out = r.value;
        return true;
    }
    if (r.status == CEVAL_UNKNOWN) {
        csrc_eval_free(&r);
        return false;
    }
    raise_exc(w, r.err);
}

/* c_eval(expr, self._env_for(vers[vi], combo)) with the layers of `x` on top. */
static bool eval_env(CWalker *w, const char *expr, size_t vi, const StrMap *combo, const EnvX *x, int64_t *out)
{
    const StrMap *layers[8];
    size_t n = 0;
    const StrMap *tables;
    if (x)
        for (size_t i = 0; i < x->ntop; i++) layers[n++] = x->top[i];
    layers[n++] = &w->form_env;
    layers[n++] = combo;
    layers[n++] = &w->env[vi];
    layers[n++] = w->defs;
    tables = (x && x->tables_set) ? x->tables : (smap_len(&w->tbl) ? &w->tbl : NULL);
    return eval_layers(w, expr, layers, n, tables, out);
}

/* ---- the methods ---- */

static bool uses_form(const CWalker *w, const char *expr)
{
    char *n;
    size_t it = 0;
    const char *key;
    SmapVal val;
    bool hit = false;
    if (!w->has_form_env) return false;
    n = csrc_normalize_expr(expr);
    while (!hit && smap_next(&w->form_env, &it, &key, &val)) {
        char *esc = pyre_escape(key);
        StrBuf pat;
        sb_init(&pat);
        sb_printf(&pat, "\\b%s\\b", esc);
        hit = csrc_re_search(pat.s, 0, n);
        sb_free(&pat);
        free(esc);
    }
    free(n);
    return hit;
}

/* _assigned_value: true with *out, false where the Python raises Unknown. */
static bool assigned_value(CWalker *w, const char *rhs, size_t vi, int64_t *out)
{
    int64_t first = 0, v;
    size_t distinct = 0;
    int64_t *seen;
    if (eval_env(w, rhs, vi, &w->empty, NULL, out)) return true;
    if (w->nextra == 0) return false;
    seen = util_xcalloc(w->ncombos ? w->ncombos : 1, sizeof *seen);
    for (size_t ci = 0; ci < w->ncombos; ci++) {
        bool dup = false;
        if (!eval_env(w, rhs, vi, &w->combos[ci], NULL, &v)) {
            free(seen);
            return false;
        }
        for (size_t k = 0; k < distinct; k++)
            if (seen[k] == v) dup = true;
        if (!dup) seen[distinct++] = v;
    }
    if (distinct == 1) first = seen[0];
    free(seen);
    if (distinct != 1) return false;
    *out = first;
    return true;
}

/* _switch_value as the callback of csrc_value_switch_skips: true with *value, false for None. */
static bool switch_value(void *ctx, const char *expr, int64_t *value)
{
    CWalker *w = ctx;
    char *n = csrc_normalize_expr(expr);
    PyReFindall fa = pyre_findall(pyre_cached("\\b[A-Za-z_]\\w*\\b", 0), n, 0, PYRE_END);
    bool ok = fa.n > 0;
    int64_t vals[256];
    size_t nvals = 0;
    for (size_t i = 0; ok && i < fa.n; i++) {
        bool pinned = smap_get(&w->form_env, fa.v[i], NULL);
        for (size_t k = 0; !pinned && k < w->nextra; k++) pinned = !strcmp(w->extra[k].name, fa.v[i]);
        if (!pinned) ok = false;
    }
    pyre_findall_free(&fa);
    if (!ok) {
        free(n);
        return false;
    }
    for (size_t oi = 0; oi < w->norder; oi++) {
        for (size_t ci = 0; ci < w->ncombos; ci++) {
            int64_t v;
            bool dup = false;
            if (!eval_env(w, n, w->order[oi], &w->combos[ci], NULL, &v)) {
                free(n);
                return false;
            }
            for (size_t k = 0; k < nvals; k++)
                if (vals[k] == v) dup = true;
            if (!dup) {
                if (nvals == sizeof vals / sizeof vals[0]) util_die("switch_value: too many distinct values");
                vals[nvals++] = v;
            }
        }
    }
    free(n);
    if (nvals != 1) return false;
    *value = vals[0];
    return true;
}

/* _guards: the `pl_sp_type` conditions the statement sits under (enclosing_guards plus the inline one). */
static CGuards guards_for(const CWalker *w, const CFunc *fn, int64_t lineno)
{
    CGuards all = csrc_enclosing_guards(fn, lineno);
    CGuards out = {0};
    PyRe *re = pyre_cached("\\bpl_sp_type\\b", 0);
    if (w->inline_guard) {
        CGuard g;
        g.cond = util_xstrdup(w->inline_guard);
        g.truth = w->inline_guard_truth;
        VEC_PUSH(&all, g);
    }
    for (size_t i = 0; i < all.n; i++) {
        char *n = csrc_normalize_expr(all.v[i].cond);
        PyReMatch *m = pyre_search(re, n, 0, PYRE_END);
        if (m) {
            CGuard g;
            g.cond = util_xstrdup(all.v[i].cond);
            g.truth = all.v[i].truth;
            VEC_PUSH(&out, g);
        }
        pyre_match_free(m);
        free(n);
    }
    csrc_guards_free(&all);
    return out;
}

/* _guards_hold(guards, env): `x` gives the env's overrides and tables as the caller built them. */
static bool guards_hold(CWalker *w, const CGuards *guards, size_t vi, const StrMap *combo, const EnvX *x)
{
    EnvX y;
    if (guards->n == 0) return true;
    if (x) y = *x;
    else memset(&y, 0, sizeof y);
    if (w->has_sp_type) y.top[y.ntop++] = &w->sp_map;
    /* the later key wins: pl_sp_type goes above the level override */
    if (w->has_sp_type && y.ntop == 2) {
        const StrMap *t = y.top[0];
        y.top[0] = y.top[1];
        y.top[1] = t;
    }
    for (size_t i = 0; i < guards->n; i++) {
        int64_t v;
        if (!eval_env(w, guards->v[i].cond, vi, combo, &y, &v)) return false;
        if ((v != 0) != guards->v[i].truth) return false;
    }
    return true;
}

/* _guards_refuted: an undecidable condition refutes nothing. */
static bool guards_refuted(CWalker *w, const CGuards *guards, size_t vi, const StrMap *combo)
{
    EnvX y;
    memset(&y, 0, sizeof y);
    y.top[y.ntop++] = &w->sp_map;
    for (size_t i = 0; i < guards->n; i++) {
        int64_t v;
        if (!eval_env(w, guards->v[i].cond, vi, combo, &y, &v)) continue;
        if ((v != 0) != guards->v[i].truth) return true;
    }
    return false;
}

/* _scan_refs */
static void scan_refs(CWalker *w, const char *text, int64_t lineno, const CFunc *fn, CVerSet allowed, CEventVec *events)
{
    CVer v;
    PyReIter *it;
    PyReMatch *m;
    if (!w->refs || allowed == 0) return;
    v = w->vers[lowest_bit(allowed)];
    it = pyre_finditer(pyre_cached("\\b(com_\\w+)\\b", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *g = pyre_m_group(m, 1);
        CEvent *e = push_event(events, "comref", fn, lineno, v);
        set_str(&e->name, g);
        set_str(&e->text, text);
        free(g);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    it = pyre_finditer(pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\(", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *g = pyre_m_group(m, 1);
        if (!csrc_in_not_func(g)) {
            CEvent *e = push_event(events, "call", fn, lineno, v);
            set_str(&e->name, g);
            set_str(&e->text, text);
        }
        free(g);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
}

/* _scan_cond_refs */
static void scan_cond_refs(CWalker *w, const char *cond, int64_t lineno, const CFunc *fn, CVerSet allowed, CEventVec *events)
{
    char *n;
    StrList parts;
    if (!w->has_form_env) {
        scan_refs(w, cond, lineno, fn, allowed, events);
        return;
    }
    n = csrc_normalize_expr(cond);
    parts = csrc_split_logic(n, "&&");
    for (size_t i = 0; i < parts.n; i++) {
        int64_t v;
        scan_refs(w, parts.v[i], lineno, fn, allowed, events);
        /* env = {**self.form_env}: the form's names alone, no tables */
        if (eval_layers(w, parts.v[i], (const StrMap *const[]){&w->form_env}, 1, NULL, &v) && v == 0) break;
    }
    strlist_free(&parts);
    free(n);
}

typedef struct {
    bool none;
    CVerSet set;
} OptSet;

/* _cond_set */
static OptSet cond_set(CWalker *w, const char *cond)
{
    OptSet r = {true, 0};
    int on_air = w->stance ? csrc_stance_test(cond) : -1;
    int vc;
    CVerSet out = 0;
    if (on_air >= 0) {
        r.none = false;
        r.set = ((on_air == 1) == (strcmp(w->stance, "air") == 0)) ? all_set(w) : 0;
        return r;
    }
    vc = w->standard ? csrc_vc_test(cond) : -1;
    if (vc >= 0) {
        r.none = false;
        r.set = vc ? 0 : all_set(w);
        return r;
    }
    if (!(csrc_uses_version(cond) || uses_form(w, cond))) return r;
    for (size_t oi = 0; oi < w->norder; oi++) {
        int64_t v;
        if (!eval_env(w, cond, w->order[oi], &w->empty, NULL, &v)) return r;
        if (v) out |= bit(w->order[oi]);
    }
    r.none = false;
    r.set = out;
    return r;
}

static void set_inline(CWalker *w, const char *cond, bool truth)
{
    char *c = util_xstrdup(cond);
    free(w->inline_guard);
    w->inline_guard = c;
    w->inline_guard_truth = truth;
}

static void clear_inline(CWalker *w)
{
    free(w->inline_guard);
    w->inline_guard = NULL;
}

/* _runs_for_sure */
static bool runs_for_sure(CWalker *w, const CFunc *fn, int64_t lineno)
{
    const CsrcRegexes *R = csrc_res();
    StrList blocks = csrc_enclosing_blocks(fn, lineno);
    CGuards guards;
    char *loose;
    bool result = true;
    for (size_t i = 0; i < blocks.n && result; i++) {
        PyReMatch *m = pyre_match(R->header, blocks.v[i], 0, PYRE_END);
        if (m == NULL && strcmp(blocks.v[i], "else") != 0) {
            PyReMatch *sw = pyre_match(R->stance_switch_header, blocks.v[i], 0, PYRE_END);
            bool decided = false;
            for (size_t k = 0; k < w->switch_decided.n; k++)
                if (!strcmp(w->switch_decided.v[k], fn->name)) decided = true;
            if (sw && decided) {
                /* the case the walk's stance takes: the lines of the other cases do not reach here */
            } else {
                result = false;
            }
            pyre_match_free(sw);
        }
        pyre_match_free(m);
    }
    strlist_free(&blocks);
    if (!result) return false;
    guards = csrc_enclosing_guards(fn, lineno);
    if (w->inline_guard) {
        CGuard g;
        g.cond = util_xstrdup(w->inline_guard);
        g.truth = w->inline_guard_truth;
        VEC_PUSH(&guards, g);
    }
    for (size_t i = 0; i < guards.n && result; i++)
        if (cond_set(w, guards.v[i].cond).none) result = false;
    csrc_guards_free(&guards);
    if (!result) return false;
    loose = csrc_braceless_header_before(fn, lineno);
    if (loose != NULL) {
        PyReMatch *m = pyre_match(R->header, loose, 0, PYRE_END);
        if (m == NULL || util_startswith(loose, "else")) {
            result = false;
        } else {
            int64_t end = csrc_balanced_paren(loose, pyre_m_end(m, 0) - 1);
            if (end != (int64_t)strlen(loose) - 1) {
                result = false;
            } else {
                char *c = substr(loose, pyre_m_end(m, 0), end);
                if (cond_set(w, c).none) result = false;
                free(c);
            }
        }
        pyre_match_free(m);
        free(loose);
    }
    return result;
}

/* _track_start */
static void track_start(CWalker *w, const char *stmt, int64_t lineno, const CFunc *fn, CVerSet allowed)
{
    const CsrcRegexes *R = csrc_res();
    PyReIter *it = pyre_finditer(R->dispatch, stmt, 0, PYRE_END);
    PyReMatch *m;
    size_t sit = 0;
    const char *key;
    SmapVal sval;
    while ((m = pyre_iter_next(it)) != NULL) {
        char *g1 = pyre_m_group(m, 1);
        char *g2 = pyre_m_group(m, 2);
        char *idx = csrc_normalize_expr(g2);
        CLineSet vals = {0};
        bool unknown = false;
        CDispatch *d = NULL;
        if (smap_get(&w->start, idx, NULL)) {
            for (size_t vi = 0; vi < w->nvers; vi++) {
                int64_t v;
                if (!(allowed & bit(vi))) continue;
                if (eval_env(w, idx, vi, &w->empty, NULL, &v)) {
                    csrc_lineset_add(&vals, v);
                } else {
                    unknown = true;
                    break;
                }
            }
            for (size_t i = 0; i < w->dispatch.n; i++)
                if (w->dispatch.v[i].line == lineno && !strcmp(w->dispatch.v[i].table, g1) && !strcmp(w->dispatch.v[i].idx, idx)) d = &w->dispatch.v[i];
            if (d == NULL) {
                CDispatch nd;
                memset(&nd, 0, sizeof nd);
                nd.line = lineno;
                nd.table = util_xstrdup(g1);
                nd.idx = util_xstrdup(idx);
                nd.fn = util_xstrdup(fn->name);
                VEC_PUSH(&w->dispatch, nd);
                d = &w->dispatch.v[w->dispatch.n - 1];
            }
            if (unknown || d->unknown) {
                d->unknown = true;
                VEC_FREE(&d->vals);
            } else {
                csrc_lineset_union(&d->vals, &vals);
            }
            set_str(&d->fn, fn->name);
        }
        VEC_FREE(&vals);
        free(g1);
        free(g2);
        free(idx);
        pyre_match_free(m);
    }
    pyre_iter_free(it);
    while (smap_next(&w->start, &sit, &key, &sval)) {
        StrBuf pat;
        bool hit;
        sb_init(&pat);
        sb_printf(&pat, "\\bpl_w\\s*->\\s*%s\\s*(?:\\+\\+|--|[-+*/%%&|^]=)|(?:\\+\\+|--)\\s*pl_w\\s*->\\s*%s\\b", key, key);
        hit = csrc_re_search(pat.s, 0, stmt);
        sb_free(&pat);
        if (hit) {
            for (size_t vi = 0; vi < w->nvers; vi++)
                if (allowed & bit(vi)) smap_del(&w->env[vi], key);
            assigned_for(w, key)->has_none = true;
        }
    }
}

/* _spawn_events */
static void spawn_events(CWalker *w, const CSpawn *sp, const char *stmt, int64_t lineno, const CFunc *fn, CEventVec *events, CVerSet allowed,
                         bool need_args)
{
    StrList all = csrc_split_top_level(sp->args, ',');
    size_t first = all.n ? 1 : 0;
    StrBuf nm;
    if (need_args) {
        char *text = csrc_func_text(fn);
        bool stepped = false;
        for (size_t i = first; i < all.n && !stepped; i++) {
            StrList fields = fields_of(all.v[i]);
            for (size_t k = 0; k < fields.n && !stepped; k++) stepped = stepped_in(text, fields.v[k]);
            strlist_free(&fields);
        }
        free(text);
        if (stepped) {
            strlist_free(&all);
            return;
        }
    }
    sb_init(&nm);
    sb_printf(&nm, "%s%s_set", sp->prefix, sp->mid);
    for (size_t vi = 0; vi < w->nvers; vi++) {
        if (!(allowed & bit(vi))) continue;
        for (size_t ci = 0; ci < w->ncombos; ci++) {
            int64_t *vals = util_xcalloc(all.n ? all.n : 1, sizeof *vals);
            size_t nv = 0;
            bool ok = true;
            for (size_t i = first; i < all.n; i++) {
                int64_t v;
                if (!eval_env(w, all.v[i], vi, &w->combos[ci], NULL, &v)) {
                    ok = false;
                    break;
                }
                vals[nv++] = v;
            }
            if (!(need_args && !ok)) {
                CEvent *e = push_event(events, "spawn", fn, lineno, w->vers[vi]);
                set_str(&e->name, nm.s);
                if (ok)
                    for (size_t i = 0; i < nv; i++) VEC_PUSH(&e->args, vals[i]);
                set_str(&e->text, stmt);
            }
            free(vals);
        }
    }
    sb_free(&nm);
    strlist_free(&all);
}

static void unread_add(CWalker *w, const char *func, int64_t line)
{
    CUnread u;
    for (size_t i = 0; i < w->unread_chars.n; i++)
        if (w->unread_chars.v[i].line == line && !strcmp(w->unread_chars.v[i].func, func)) return;
    u.func = util_xstrdup(func);
    u.line = line;
    VEC_PUSH(&w->unread_chars, u);
}

static bool in_list(const char *s, const char *const *list, size_t n)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(s, list[i])) return true;
    return false;
}

/* _handle_statement. `stmt_in` ends with " ;". */
static void handle_statement(CWalker *w, const char *stmt_in, int64_t lineno, const CFunc *fn, CVerSet allowed, CEventVec *events)
{
    const CsrcRegexes *R = csrc_res();
    char *stmt = util_xstrdup(stmt_in);
    PyReMatch *m;
    scan_refs(w, stmt, lineno, fn, allowed, events);
    if (smap_len(&w->start) > 0) track_start(w, stmt, lineno, fn, allowed);

    m = pyre_search(R->char_set, stmt, 0, PYRE_END);
    if (m) {
        char *obj = pyre_m_group(m, 1);
        char *g2 = pyre_m_group(m, 2);
        StrList parts = csrc_split_top_level(g2, ',');
        pyre_match_free(m);
        if (parts.n >= 2) {
            bool from_frame = csrc_re_search("\\bpl_char_set2\\s*\\(", 0, stmt);
            CGuards sp_guards = {0};
            if (w->has_sp_type) sp_guards = guards_for(w, fn, lineno);
            for (size_t vi = 0; vi < w->nvers; vi++) {
                if (!(allowed & bit(vi))) continue;
                for (size_t ci = 0; ci < w->ncombos; ci++) {
                    const StrMap *combo = &w->combos[ci];
                    int64_t grp = 0, nos[2], fv;
                    size_t nn = 0;
                    if (sp_guards.n && guards_refuted(w, &sp_guards, vi, combo)) continue;
                    if (from_frame) {
                        if (parts.n != 3) continue;
                        if (!eval_env(w, parts.v[2], vi, combo, NULL, &fv)) continue;
                        if (fv != 0) continue;
                    }
                    if (eval_env(w, parts.v[0], vi, combo, NULL, &grp) && eval_env(w, parts.v[1], vi, combo, NULL, &nos[0])) {
                        nn = 1;
                    } else {
                        /* `cond ? a : b` whose condition is not known here: the call can go to either state */
                        CTernary tern;
                        bool has_tern = (w->ternary_targets || w->stance != NULL) ? csrc_ternary_branches(parts.v[1], &tern) : false;
                        int on_air = (has_tern && w->stance != NULL) ? csrc_stance_test(tern.cond) : -1;
                        bool ok = false;
                        if (!has_tern || (on_air < 0 && !w->ternary_targets)) {
                            if (has_tern) csrc_ternary_free(&tern);
                            unread_add(w, fn->name, lineno);
                            continue;
                        }
                        if (eval_env(w, parts.v[0], vi, combo, NULL, &grp)) {
                            if (on_air >= 0) {
                                bool is_air = strcmp(w->stance, "air") == 0;
                                const char *pick = ((on_air == 1) == is_air) ? tern.a : tern.b;
                                if (eval_env(w, pick, vi, combo, NULL, &nos[0])) {
                                    nn = 1;
                                    ok = true;
                                }
                            } else if (eval_env(w, tern.a, vi, combo, NULL, &nos[0]) && eval_env(w, tern.b, vi, combo, NULL, &nos[1])) {
                                nn = 2;
                                ok = true;
                            }
                        }
                        csrc_ternary_free(&tern);
                        if (!ok) {
                            unread_add(w, fn->name, lineno);
                            continue;
                        }
                    }
                    for (size_t k = 0; k < nn; k++) {
                        CEvent *e = push_event(events, "char", fn, lineno, w->vers[vi]);
                        e->value = nos[k];
                        e->group = grp;
                        set_str(&e->obj, obj);
                        tag_into(w, e, ci, (const char *const *)parts.v, parts.n);
                        set_str(&e->text, stmt);
                    }
                }
            }
            csrc_guards_free(&sp_guards);
        }
        strlist_free(&parts);
        free(obj);
        free(g2);
        free(stmt);
        return;
    }

    {
        PyReMatch *sm = pyre_search(R->spawn, stmt, 0, PYRE_END);
        if (sm) {
            CSpawn sp = csrc_spawn_from_match(sm);
            pyre_match_free(sm);
            spawn_events(w, &sp, stmt, lineno, fn, events, allowed, false);
            csrc_spawn_free(&sp);
            free(stmt);
            return;
        }
    }

    m = pyre_match(R->timer, stmt, 0, PYRE_END);
    if (m) {
        char *g1 = pyre_m_group(m, 1);
        char *g2 = pyre_m_group(m, 2);
        pyre_match_free(m);
        for (size_t vi = 0; vi < w->nvers; vi++) {
            int64_t val;
            if (!(allowed & bit(vi))) continue;
            if (!eval_env(w, g2, vi, &w->empty, NULL, &val)) continue;
            {
                CEvent *e = push_event(events, "timer", fn, lineno, w->vers[vi]);
                e->value = val;
                set_str(&e->name, g1);
                set_str(&e->text, stmt);
            }
        }
        free(g1);
        free(g2);
    }
    if (w->has_form_env) {
        PyReMatch *cm = pyre_match(R->compound, stmt, 0, PYRE_END);
        if (cm) { /* `no <<= 1` is `no = no << 1` */
            char *c1 = pyre_m_group(cm, 1);
            char *c2 = pyre_m_group(cm, 2);
            char *c3 = pyre_m_group(cm, 3);
            StrBuf nb;
            sb_init(&nb);
            sb_printf(&nb, "%s = %s %s ( %s ) ;", c1, c1, c2, c3);
            free(stmt);
            stmt = sb_take(&nb);
            sb_free(&nb);
            free(c1);
            free(c2);
            free(c3);
            pyre_match_free(cm);
        }
    }
    m = pyre_match(R->assign, stmt, 0, PYRE_END);
    if (m) {
        char *lead = util_py_lstrip(stmt);
        bool control = util_startswith(lead, "if") || util_startswith(lead, "for") || util_startswith(lead, "while");
        free(lead);
        if (control) {
            pyre_match_free(m);
            m = NULL;
        }
    }
    if (m) {
        char *g1 = pyre_m_group(m, 1);
        char *g2 = pyre_m_group(m, 2);
        char *g3 = pyre_m_group(m, 3);
        char *g4 = pyre_m_group(m, 4);
        char *obj = util_xstrdup(g1 ? g1 : "");
        char *lhs, *rhs, *t;
        StrBuf lb;
        pyre_match_free(m);
        sb_init(&lb);
        if (g3 && g3[0]) sb_printf(&lb, "%s_%s", g2, g3);
        else sb_puts(&lb, g2);
        lhs = util_replace(lb.s, ".", "_");
        sb_free(&lb);
        t = util_py_rstrip_chars(g4, ";");
        rhs = util_py_strip(t);
        free(t);
        if (!strcmp(lhs, "pl_stance") && !strcmp(obj, "pl_w")) {
            /* the move changes its stance: directly in a branch the walk decides it is the one assigned, elsewhere not known */
            w->stance = w->stance_direct ? csrc_stance_of(rhs) : NULL;
        }
        {
            static const char *const not_atck_obj[] = {"em", "em_w", "target_w", "tw"};
            static const char *const ver_names[] = {"atck_level", "atck_pk"};
            if (!strcmp(lhs, "atck_no") && !in_list(obj, not_atck_obj, 4)) {
                PyReFindall fa = pyre_findall(pyre_cached("\\b(\\w+)\\s*\\[", 0), rhs, 0, PYRE_END);
                bool from_table = false;
                CGuards guards = {0};
                StrMap merged;
                bool have_merged = false;
                for (size_t i = 0; i < fa.n && !from_table; i++) from_table = smap_get(&w->atck_tbl, fa.v[i], NULL);
                pyre_findall_free(&fa);
                if (from_table) {
                    size_t it = 0;
                    const char *key;
                    SmapVal val;
                    guards = guards_for(w, fn, lineno);
                    /* env[TABLES_KEY] = {**(env.get(TABLES_KEY) or {}), **self._atck_tbl} */
                    smap_copy(&merged, &w->tbl);
                    have_merged = true;
                    while (smap_next(&w->atck_tbl, &it, &key, &val)) smap_set(&merged, key, val);
                }
                for (size_t vi = 0; vi < w->nvers; vi++) {
                    if (!(allowed & bit(vi))) continue;
                    for (size_t ci = 0; ci < w->ncombos; ci++) {
                        EnvX x;
                        int64_t val;
                        memset(&x, 0, sizeof x);
                        if (from_table) {
                            x.tables = &merged;
                            x.tables_set = true;
                            if (w->has_level[vi]) x.top[x.ntop++] = &w->level_maps[vi]; /* the level the command check enters with */
                            if (!guards_hold(w, &guards, vi, &w->combos[ci], &x)) continue;
                        }
                        if (!eval_env(w, rhs, vi, &w->combos[ci], from_table ? &x : NULL, &val)) continue;
                        val &= 0x7F;
                        {
                            CEvent *e = push_event(events, "atck", fn, lineno, w->vers[vi]);
                            const char *one[1];
                            e->value = val;
                            set_str(&e->obj, obj[0] ? obj : "pl_w");
                            one[0] = rhs;
                            tag_into(w, e, ci, one, 1);
                            set_str(&e->text, stmt);
                        }
                        smap_set(&w->env[vi], "atck_no", smap_val_i(val));
                    }
                }
                csrc_guards_free(&guards);
                if (have_merged) smap_free(&merged);
                goto assign_done;
            }
            if (in_list(lhs, ver_names, 2)) {
                if (w->track_level && !strcmp(lhs, "atck_level") && (obj[0] == '\0' || !strcmp(obj, "pl_w"))) {
                    for (size_t vi = 0; vi < w->nvers; vi++) {
                        int64_t val = 0;
                        bool known;
                        CEvent *e;
                        if (!(allowed & bit(vi))) continue;
                        known = eval_env(w, rhs, vi, &w->empty, NULL, &val);
                        e = push_event(events, "level", fn, lineno, w->vers[vi]);
                        e->value = known ? val : -1;
                        set_str(&e->name, known ? "" : "unknown");
                        set_str(&e->text, stmt);
                    }
                }
                goto assign_done;
            }
        }
        if (csrc_uses_version(rhs) && !csrc_re_search("\\b(?:pl_char_set|pl_)\\w*\\(", 0, rhs)) {
            /* something other than animation or hit data differs by button (positions, speeds, ...) */
            for (size_t vi = 0; vi < w->nvers; vi++) {
                if (!(allowed & bit(vi))) continue;
                {
                    CEvent *e = push_event(events, "vercode", fn, lineno, w->vers[vi]);
                    set_str(&e->name, lhs);
                    set_str(&e->text, stmt);
                }
            }
        }
        if (smap_get(&w->form_env, lhs, NULL)) goto assign_done; /* the form is pinned for the whole walk */
        {
            bool in_start = smap_get(&w->start, lhs, NULL) && !strcmp(obj, "pl_w");
            bool sure = !in_start || runs_for_sure(w, fn, lineno);
            for (size_t vi = 0; vi < w->nvers; vi++) {
                int64_t val;
                if (!(allowed & bit(vi))) continue;
                if (assigned_value(w, rhs, vi, &val)) smap_set(&w->env[vi], lhs, smap_val_i(val));
                else smap_del(&w->env[vi], lhs);
                if (in_start) {
                    SmapVal cur;
                    CAssigned *a;
                    if (!sure) smap_del(&w->env[vi], lhs); /* the field is the start value or this one: a jump table takes every entry */
                    a = assigned_for(w, lhs);
                    if (smap_get(&w->env[vi], lhs, &cur)) csrc_lineset_add(&a->vals, cur.i);
                    else a->has_none = true;
                }
            }
        }
    assign_done:
        free(g1);
        free(g2);
        free(g3);
        free(g4);
        free(obj);
        free(lhs);
        free(rhs);
        free(stmt);
        return;
    }
    if (csrc_uses_version(stmt) && !util_startswith(stmt, "if") && !util_startswith(stmt, "else") && !util_startswith(stmt, "for") &&
        !util_startswith(stmt, "while")) {
        for (size_t vi = 0; vi < w->nvers; vi++) {
            if (!(allowed & bit(vi))) continue;
            {
                CEvent *e = push_event(events, "vercode", fn, lineno, w->vers[vi]);
                set_str(&e->name, "");
                set_str(&e->text, stmt);
            }
        }
    }
    free(stmt);
}

/* _handle_statement_text */
static void handle_statement_text(CWalker *w, const char *text, int64_t lineno, const CFunc *fn, CVerSet allowed, CEventVec *events)
{
    StrList parts;
    if (!allowed) return;
    live_add(w, fn->name, lineno);
    parts = csrc_split_top_level(text, ';');
    for (size_t i = 0; i < parts.n; i++) {
        char *a = util_py_strip(parts.v[i]);
        char *b = util_py_lstrip_chars(a, "{}");
        char *stmt = util_py_strip(b);
        free(a);
        free(b);
        if (stmt[0]) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "%s ;", stmt);
            handle_statement(w, sb.s, lineno, fn, allowed, events);
            sb_free(&sb);
        }
        free(stmt);
    }
    strlist_free(&parts);
}

/* ---- walk ---- */

typedef struct {
    int64_t depth;
    bool has_restrict;
    CVerSet restrict_;
    bool has_cond;
    CVerSet cond;
    bool has_return;
} Scope;

typedef struct {
    VEC(Scope) scopes;
    CLineSet skip;
    CLineSet stance_depths; /* the depths of the open blocks of an `if` the walk's stance decides */
} WalkLocals;

static void push_scope(WalkLocals *L, int64_t depth, bool has_restrict, CVerSet restrict_, bool has_cond, CVerSet cond)
{
    Scope s;
    s.depth = depth;
    s.has_restrict = has_restrict;
    s.restrict_ = restrict_;
    s.has_cond = has_cond;
    s.cond = cond;
    s.has_return = false;
    VEC_PUSH(&L->scopes, s);
}

static CVerSet current_allowed(const WalkLocals *L, CVerSet base)
{
    CVerSet a = base;
    for (size_t i = 0; i < L->scopes.n; i++)
        if (L->scopes.v[i].has_restrict) a &= L->scopes.v[i].restrict_;
    return a;
}

static void do_walk(CWalker *w, const CFunc *fn, CVerSet base, WalkLocals *L, CEventVec *events)
{
    const CsrcRegexes *R = csrc_res();
    CVerSet allowed_base = base;
    CVerSet all = all_set(w);
    bool pending_set = false;
    CVerSet pending_else = 0;
    int64_t depth = 0;
    bool stance_closed = false;
    bool pending_stance = false;
    bool has_stop = false;
    int64_t stop = 0;
    char *text = csrc_func_text(fn);

    /* a walk with a pinned form, or with pinned `extra` values, reads the function's own `static` tables */
    if (w->has_own) csrc_int_tables_free(&w->own_tables);
    w->own_tables = csrc_parse_int_tables(text);
    w->has_own = true;
    smap_free(&w->tbl);
    if (w->has_form_env) {
        size_t it = 0;
        const char *key;
        SmapVal val;
        smap_copy(&w->tbl, &w->tables);
        while (smap_next(&w->own_tables, &it, &key, &val)) smap_set(&w->tbl, key, val);
    } else if (w->nextra > 0) {
        smap_copy(&w->tbl, &w->own_tables);
    } else {
        smap_init(&w->tbl);
    }
    smap_free(&w->atck_tbl);
    {
        size_t it = 0;
        const char *key;
        SmapVal val;
        smap_copy(&w->atck_tbl, &w->atck_tables);
        while (smap_next(&w->own_tables, &it, &key, &val)) smap_set(&w->atck_tbl, key, val);
    }

    if (w->stance != NULL && csrc_re_search("\\bswitch\\s*\\(\\s*pl_w\\s*->\\s*pl_stance\\s*\\)", 0, text)) {
        CSkips sk;
        if (csrc_stance_switch_skips(fn, w->stance, &sk)) {
            VEC_FREE(&L->skip);
            L->skip = sk.skip;
            has_stop = sk.has_stop;
            stop = sk.stop;
            {
                bool seen = false;
                for (size_t k = 0; k < w->switch_decided.n; k++)
                    if (!strcmp(w->switch_decided.v[k], fn->name)) seen = true;
                if (!seen) strlist_push(&w->switch_decided, fn->name);
            }
        }
    }
    if ((w->nextra > 0 || w->has_form_env) && csrc_re_search("\\bswitch\\s*\\(", 0, text)) {
        CSkips vs;
        CEnv defs_env;
        const char *err = NULL;
        defs_env.vars = w->defs;
        defs_env.tables = NULL;
        if (!csrc_value_switch_skips(fn, switch_value, w, &defs_env, &vs, &err)) raise_exc(w, err);
        csrc_lineset_union(&L->skip, &vs.skip);
        if (vs.has_stop) {
            stop = !has_stop ? vs.stop : (vs.stop < stop ? vs.stop : stop);
            has_stop = true;
        }
        csrc_skips_free(&vs);
    }
    free(text);

    for (size_t li = 0; li < fn->lines.n; li++) {
        int64_t lineno = fn->lines.v[li].line;
        char *line = NULL, *rest = NULL, *body = NULL;
        int64_t opens, closes;
        bool starts_close;
        if (has_stop && lineno > stop) allowed_base = 0;
        if (csrc_lineset_has(&L->skip, lineno)) continue;
        line = util_py_strip(fn->lines.v[li].text);
        if (!line[0]) {
            free(line);
            continue;
        }
        opens = count_char(line, '{');
        closes = count_char(line, '}');
        starts_close = line[0] == '}';
        if (starts_close) {
            int64_t reps = closes ? closes : 1;
            char *t, *u;
            for (int64_t r = 0; r < reps; r++) {
                bool has_popped = false;
                Scope popped;
                memset(&popped, 0, sizeof popped);
                depth--;
                stance_closed = false;
                while (L->scopes.n && L->scopes.v[L->scopes.n - 1].depth > depth) {
                    popped = L->scopes.v[--L->scopes.n];
                    has_popped = true;
                    stance_closed = csrc_lineset_has(&L->stance_depths, popped.depth);
                    lineset_del(&L->stance_depths, popped.depth);
                }
                if (has_popped && popped.has_cond) {
                    /* block of a version-dependent `if`: remember for an `else` and for an early `return` */
                    pending_set = true;
                    pending_else = popped.cond;
                    pending_stance = stance_closed;
                    if (popped.has_return && depth == 1 && !csrc_re_match("^\\}\\s*else", 0, line)) {
                        allowed_base &= all & ~popped.cond;
                        pending_set = false;
                    }
                } else if (has_popped) {
                    pending_set = false;
                }
            }
            t = util_py_lstrip_chars(line, "}");
            u = util_py_strip(t);
            free(t);
            rest = u;
            if (util_startswith(rest, "else") && pending_set) {
                CVerSet restrict_else = all & ~pending_else;
                bool m_ei;
                body = util_py_strip(rest + 4);
                if (pending_stance && body[0] && body[0] != '{' && !csrc_re_match("if\\s*\\(", 0, body)) {
                    /* `} else stmt ;` after a decided stance test: the statement is the whole else branch */
                    w->stance_direct = true;
                    handle_statement_text(w, body, lineno, fn, restrict_else & current_allowed(L, allowed_base), events);
                    w->stance_direct = false;
                    pending_set = false;
                    goto next_line;
                }
                m_ei = csrc_re_match("else\\s+if\\s*\\(", 0, rest);
                if (m_ei) {
                    const char *op = strchr(rest, '(');
                    int64_t open_idx = op - rest;
                    int64_t cond_end = csrc_balanced_paren(rest, open_idx);
                    OptSet cset = {true, 0};
                    if (cond_end > 0) {
                        char *c = substr(rest, open_idx + 1, cond_end);
                        cset = cond_set(w, c);
                        free(c);
                    }
                    if (cond_end > 0 && (restrict_else & current_allowed(L, allowed_base))) {
                        char *c = substr(rest, open_idx + 1, cond_end);
                        live_add(w, fn->name, lineno);
                        scan_cond_refs(w, c, lineno, fn, restrict_else & current_allowed(L, allowed_base), events);
                        free(c);
                    }
                    if (!cset.none) restrict_else &= cset.set;
                }
                push_scope(L, depth + 1, true, restrict_else, false, 0);
                depth++;
                if (pending_stance && !m_ei) csrc_lineset_add(&L->stance_depths, depth);
                pending_set = false;
                goto next_line;
            }
            if (util_startswith(rest, "else")) {
                push_scope(L, depth + 1, false, 0, false, 0);
                depth++;
                pending_set = false;
                goto next_line;
            }
            free(line);
            line = rest;
            rest = NULL;
            opens = count_char(line, '{');
            if (!line[0]) goto next_line;
        }

        if (util_startswith(line, "else") && pending_set && !starts_close) {
            CVerSet restrict_else = all & ~pending_else;
            pending_set = false;
            body = util_py_strip(line + 4);
            if (body[0] == '{' || !body[0]) {
                push_scope(L, depth + 1, true, restrict_else, false, 0);
                depth++;
                if (pending_stance) csrc_lineset_add(&L->stance_depths, depth);
                goto next_line;
            }
            w->stance_direct = pending_stance;
            handle_statement_text(w, body, lineno, fn, restrict_else & current_allowed(L, allowed_base), events);
            w->stance_direct = false;
            goto next_line;
        }

        {
            PyReMatch *m_if = pyre_match(R->if_re, line, 0, PYRE_END);
            if (m_if) {
                const char *op = strchr(line, '(');
                int64_t open_idx = op - line;
                int64_t close_idx = csrc_balanced_paren(line, open_idx);
                pyre_match_free(m_if);
                if (close_idx > 0) {
                    char *cond = substr(line, open_idx + 1, close_idx);
                    char *t = util_py_strip(line + close_idx + 1);
                    OptSet cset = cond_set(w, cond);
                    free(rest);
                    rest = t;
                    if (current_allowed(L, allowed_base)) {
                        CSpawn spawn;
                        live_add(w, fn->name, lineno);
                        scan_cond_refs(w, cond, lineno, fn, current_allowed(L, allowed_base), events);
                        if (csrc_cond_spawn(cond, &spawn)) {
                            spawn_events(w, &spawn, cond, lineno, fn, events, current_allowed(L, allowed_base), true);
                            csrc_spawn_free(&spawn);
                        }
                    }
                    if (!rest[0] || !strcmp(rest, "{")) {
                        push_scope(L, depth + 1, !cset.none, cset.set, !cset.none, cset.set);
                        depth++;
                        if (w->stance != NULL && csrc_stance_test(cond) >= 0) csrc_lineset_add(&L->stance_depths, depth);
                        pending_set = false;
                        free(cond);
                        goto next_line;
                    }
                    /* same-line statement(s): `if( c ) A ; [else B ;]` */
                    {
                        char *then_txt, *else_txt;
                        PyReMatch *em = pyre_search(pyre_cached(";\\s*else\\b", 0), rest, 0, PYRE_END);
                        CVerSet allowed;
                        bool decided;
                        if (em) {
                            then_txt = substr(rest, 0, pyre_m_start(em, 0) + 1);
                            else_txt = util_py_strip(rest + pyre_m_end(em, 0));
                        } else {
                            then_txt = util_xstrdup(rest);
                            else_txt = util_xstrdup("");
                        }
                        pyre_match_free(em);
                        allowed = current_allowed(L, allowed_base);
                        decided = w->stance != NULL && csrc_stance_test(cond) >= 0;
                        w->stance_direct = decided;
                        if (cset.none) {
                            set_inline(w, cond, true);
                            handle_statement_text(w, then_txt, lineno, fn, allowed, events);
                            if (else_txt[0]) {
                                set_inline(w, cond, false);
                                handle_statement_text(w, else_txt, lineno, fn, allowed, events);
                            }
                            clear_inline(w);
                        } else {
                            set_inline(w, cond, true);
                            handle_statement_text(w, then_txt, lineno, fn, allowed & cset.set, events);
                            if (else_txt[0]) {
                                set_inline(w, cond, false);
                                handle_statement_text(w, else_txt, lineno, fn, allowed & ~cset.set, events);
                            }
                            clear_inline(w);
                            if (!else_txt[0] && csrc_re_search("\\breturn\\b", 0, then_txt) && L->scopes.n == 0) allowed_base &= all & ~cset.set;
                        }
                        w->stance_direct = false;
                        pending_set = !cset.none ? !else_txt[0] : false;
                        if (!cset.none && else_txt[0]) pending_set = false;
                        if (!cset.none && !else_txt[0]) pending_else = cset.set;
                        pending_stance = decided && !else_txt[0];
                        free(then_txt);
                        free(else_txt);
                        free(cond);
                        goto next_line;
                    }
                }
            }
        }

        if (!strcmp(line, "{")) {
            depth++;
            push_scope(L, depth, false, 0, false, 0);
            goto next_line;
        }

        if (csrc_re_match("^else\\b", 0, line)) {
            /* `else stmt ;` after a one-line `if` whose condition did not depend on the button */
            char *t = util_py_strip(line + 4);
            free(line);
            line = t;
            pending_set = false;
            if (!line[0]) goto next_line;
            if (line[0] == '{') {
                depth++;
                push_scope(L, depth, false, 0, false, 0);
                goto next_line;
            }
        }

        {
            CVerSet allowed = current_allowed(L, allowed_base);
            w->stance_direct = L->scopes.n > 0 && csrc_lineset_has(&L->stance_depths, L->scopes.v[L->scopes.n - 1].depth);
            if (csrc_re_search("\\breturn\\b", 0, line) && L->scopes.n > 0) L->scopes.v[L->scopes.n - 1].has_return = true;
            handle_statement_text(w, line, lineno, fn, allowed, events);
            if (opens || closes) depth += opens - (!starts_close ? closes : 0);
            pending_set = false;
        }
    next_line:
        free(line);
        free(rest);
        free(body);
    }
}

bool csrc_walker_walk(CWalker *w, const CFunc *fn, const CVer *base, size_t nbase, CEventVec *events, const char **err)
{
    WalkLocals *L = util_xcalloc(1, sizeof *L);
    CVerSet bmask = 0;
    memset(events, 0, sizeof *events);
    if (base != NULL) {
        for (size_t i = 0; i < nbase; i++) {
            int idx = ver_index(w, base[i]);
            if (idx < 0) util_die("csrc_walker_walk: base_allowed holds a version the walker does not have");
            bmask |= bit((size_t)idx);
        }
    }
    w->cur_events = events;
    w->cur_locals = L;
    if (setjmp(w->jb) != 0) {
        WalkLocals *k = w->cur_locals;
        csrc_events_free(events);
        VEC_FREE(&k->scopes);
        VEC_FREE(&k->skip);
        VEC_FREE(&k->stance_depths);
        free(k);
        w->cur_locals = NULL;
        w->cur_events = NULL;
        *err = w->raised;
        return false;
    }
    do_walk(w, fn, base != NULL ? bmask : all_set(w), L, events);
    VEC_FREE(&L->scopes);
    VEC_FREE(&L->skip);
    VEC_FREE(&L->stance_depths);
    free(L);
    w->cur_locals = NULL;
    w->cur_events = NULL;
    return true;
}

/* ---- referenced_functions ---- */

typedef struct {
    int64_t pos;
    size_t seq;
    const char *name; /* points into the function map's keys or a table cell: valid for the call */
} Found;

static int found_cmp(const void *a, const void *b)
{
    const Found *x = a, *y = b;
    if (x->pos != y->pos) return x->pos < y->pos ? -1 : 1;
    if (x->seq != y->seq) return x->seq < y->seq ? -1 : 1;
    return 0;
}

typedef VEC(Found) FoundVec;

static void found_add(FoundVec *fv, int64_t pos, const char *name)
{
    Found f;
    f.pos = pos;
    f.seq = fv->n;
    f.name = name;
    VEC_PUSH(fv, f);
}

typedef struct {
    int64_t a, b;
} Range;

StrList csrc_referenced_functions(const CFunc *fn, const StrMap *funcs, const StrMap *tables, const CNameVals *bindings, size_t nbindings,
                                  const CLineSet *live, const CIndexKey *indices, size_t nindices)
{
    const CsrcRegexes *R = csrc_res();
    char *text = csrc_func_text(fn);
    FoundVec found = {0};
    StrMap local; /* name -> StrList* (one row) */
    VEC(Range) local_ranges = {0};
    VEC(Range) dispatch_spans = {0};
    PyReIter *it;
    PyReMatch *m;
    StrList out = {0};
    size_t sit = 0;
    const char *key;
    SmapVal val;
    smap_init(&local);
    it = pyre_finditer(R->table_head, text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        int64_t endb = csrc_match_brace(text, pyre_m_end(m, 0) - 1);
        char *name = pyre_m_group(m, 1);
        char *body = substr(text, pyre_m_end(m, 0), endb);
        StrList cells = util_py_split(body, ",");
        StrList *row = util_xcalloc(1, sizeof *row);
        Range rg;
        SmapVal old;
        for (size_t i = 0; i < cells.n; i++) {
            char *t = util_py_strip(cells.v[i]);
            if (t[0]) strlist_push(row, t);
            free(t);
        }
        if (smap_get(&local, name, &old)) {
            strlist_free(old.p);
            free(old.p);
        }
        smap_set(&local, name, smap_val_p(row));
        rg.a = pyre_m_start(m, 0);
        rg.b = endb;
        VEC_PUSH(&local_ranges, rg);
        strlist_free(&cells);
        free(body);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(it);

    it = pyre_finditer(pyre_cached("\\b(\\w+)\\s*\\[\\s*([^\\]]+?)\\s*\\]\\s*\\(", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *tname = pyre_m_group(m, 1);
        char *g2 = pyre_m_group(m, 2);
        int64_t start = pyre_m_start(m, 0);
        bool in_def = false;
        SmapVal tv;
        const StrList *lrow = NULL;
        const CTable *gt = NULL;
        for (size_t i = 0; i < local_ranges.n; i++)
            if (local_ranges.v[i].a <= start && start <= local_ranges.v[i].b) in_def = true;
        if (smap_get(&local, tname, &tv)) lrow = tv.p;
        else if (smap_get(tables, tname, &tv)) gt = tv.p;
        if ((lrow || gt) && !in_def) {
            Range sp;
            char *idx_expr = csrc_normalize_expr(g2);
            const int64_t *cand = NULL;
            size_t ncand = 0;
            bool has_cand = false;
            int64_t *sorted_cand = NULL;
            size_t nrows = lrow ? 1 : gt->rows.n;
            sp.a = start;
            sp.b = pyre_m_end(m, 0);
            VEC_PUSH(&dispatch_spans, sp);
            if (csrc_re_fullmatch("\\w+", 0, idx_expr)) {
                for (size_t i = 0; i < nbindings; i++) {
                    if (!strcmp(bindings[i].name, idx_expr)) {
                        cand = bindings[i].vals;
                        ncand = bindings[i].n;
                        has_cand = true;
                    }
                }
            }
            if (nindices > 0) {
                int64_t ln = 0;
                int64_t nl = 0;
                for (int64_t i = 0; i < start; i++)
                    if (text[i] == '\n') nl++;
                ln = fn->lines.v[nl].line;
                for (size_t i = 0; i < nindices; i++) {
                    if (indices[i].line == ln && !strcmp(indices[i].table, tname) && !strcmp(indices[i].idx, idx_expr)) {
                        sorted_cand = util_xcalloc(indices[i].vals->n ? indices[i].vals->n : 1, sizeof *sorted_cand);
                        memcpy(sorted_cand, indices[i].vals->v, indices[i].vals->n * sizeof *sorted_cand);
                        cand = sorted_cand;
                        ncand = indices[i].vals->n;
                        has_cand = true;
                    }
                }
            }
            for (size_t r = 0; r < nrows; r++) {
                const StrList *row = lrow ? lrow : &gt->rows.v[r];
                if (!has_cand) {
                    for (size_t k = 0; k < row->n; k++) {
                        SmapVal fv;
                        if (smap_get(funcs, row->v[k], &fv) && strcmp(row->v[k], fn->name) != 0) found_add(&found, start, row->v[k]);
                    }
                } else {
                    for (size_t k = 0; k < ncand; k++) {
                        int64_t c = cand[k];
                        if (c >= 0 && (size_t)c < row->n) {
                            SmapVal fv;
                            if (smap_get(funcs, row->v[c], &fv) && strcmp(row->v[c], fn->name) != 0) found_add(&found, start, row->v[c]);
                        }
                    }
                }
            }
            free(sorted_cand);
            free(idx_expr);
        }
        free(tname);
        free(g2);
        pyre_match_free(m);
    }
    pyre_iter_free(it);

    it = pyre_finditer(pyre_cached("\\b([A-Za-z_]\\w*)\\b", 0), text, 0, PYRE_END);
    while ((m = pyre_iter_next(it)) != NULL) {
        char *nm = pyre_m_group(m, 1);
        int64_t start = pyre_m_start(m, 0);
        SmapVal fv;
        bool skip = strcmp(nm, fn->name) == 0 || !smap_get(funcs, nm, &fv);
        for (size_t i = 0; i < local_ranges.n && !skip; i++)
            if (local_ranges.v[i].a <= start && start <= local_ranges.v[i].b) skip = true;
        for (size_t i = 0; i < dispatch_spans.n && !skip; i++)
            if (dispatch_spans.v[i].a <= start && start < dispatch_spans.v[i].b) skip = true;
        if (!skip) {
            /* the key of the function map outlives the call */
            const char *k2;
            SmapVal v2;
            size_t it2 = 0;
            while (smap_next(funcs, &it2, &k2, &v2))
                if (!strcmp(k2, nm)) break;
            found_add(&found, start, k2);
        }
        free(nm);
        pyre_match_free(m);
    }
    pyre_iter_free(it);

    if (found.n > 1) qsort(found.v, found.n, sizeof *found.v, found_cmp);
    for (size_t i = 0; i < found.n; i++) {
        bool dup = false;
        if (live != NULL) {
            int64_t nl = 0;
            for (int64_t k = 0; k < found.v[i].pos; k++)
                if (text[k] == '\n') nl++;
            if (!csrc_lineset_has(live, fn->lines.v[nl].line)) continue;
        }
        for (size_t k = 0; k < out.n; k++)
            if (!strcmp(out.v[k], found.v[i].name)) dup = true;
        if (!dup) strlist_push(&out, found.v[i].name);
    }
    while (smap_next(&local, &sit, &key, &val)) {
        strlist_free(val.p);
        free(val.p);
    }
    smap_free(&local);
    VEC_FREE(&local_ranges);
    VEC_FREE(&dispatch_spans);
    VEC_FREE(&found);
    free(text);
    return out;
}
