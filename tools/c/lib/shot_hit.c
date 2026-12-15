/* shot_hit: tools/move_editor/shot_hit.py, the routines of one shot and causes A and D: `ShotHit`, `NO_SHOT`, `_STAGE_RE`,
 * `_ATCK_STORE_RE`, `_HIT_STOP_STORE_RE`, `_HIT_STOP_READ_RE`, `_norm`, `_callees`, `_closure`, `shot_family`, `_family`,
 * `_call_sites`, `_shot_names`, `shot_owner_stop`, `_hit_defines`, `_REARM_RESET_RE`, `_HIT_STOP_POST_RE`,
 * `_HIT_STOP_PRE_RE`, `_DIVIDER_RE`, `_counter_in`, `_initial_counter` and `shot_rearm`. Cause B and C (`_RegInterp`,
 * `shot_register_lag`, `shot_atck_no`) are in shot_hit_reg.c.
 *
 * Python's sets are StrMaps whose values are 1; where the Python iterates a set in hash order, the result does not depend
 * on the order, and the C takes the order of insertion. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input_log.h"
#include "shot_hit_priv.h"

const ShotHit SHOT_HIT_NO_SHOT = {-1, false, 0, false, 0, false, 0, false};

/* ---- regexes ---- */

static PyRe *stage_re(void) /* _STAGE_RE */
{
    return pyre_cached("routine_\\d", 0);
}
static PyRe *atck_store_re(void) /* _ATCK_STORE_RE */
{
    return pyre_cached("\\b(\\w+)\\s*->\\s*atck_flag\\s*(\\|=|&=|\\^=|=(?!=))\\s*([^;]*);", 0);
}
static PyRe *hit_stop_store_re(void) /* _HIT_STOP_STORE_RE */
{
    return pyre_cached("(\\w+)\\s*->\\s*hit_stop\\s*(?:\\+=|-=|=(?!=))\\s*([^;]*);", 0);
}
static PyRe *hit_stop_read_re(void) /* _HIT_STOP_READ_RE */
{
    return pyre_cached("^\\s*\\w+\\s*->\\s*hit_stop\\s*$", 0);
}
static PyRe *call_paren_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\(", 0);
    return re;
}
static PyRe *call_bracket_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\b([A-Za-z_]\\w*)\\s*\\[", 0);
    return re;
}
static PyRe *site_re(void) /* _call_sites */
{
    return pyre_cached("\\b([A-Za-z_]\\w*)\\s*([(\\[])", 0);
}
static PyRe *rearm_reset_re(void) /* _REARM_RESET_RE */
{
    return pyre_cached("\\bHIT_RESET\\s*\\(\\s*(\\w+)\\s*\\)|\\b(\\w+)\\s*->\\s*hit_flag\\s*=\\s*(?:\\w+\\s*->\\s*atck_attr\\s*=\\s*)?0\\b", 0);
}
static PyRe *hit_stop_post_re(void) /* _HIT_STOP_POST_RE */
{
    return pyre_cached("if\\s*\\(\\s*(\\w+)\\s*->\\s*hit_stop\\s*\\)\\s*\\{\\s*\\1\\s*->\\s*hit_stop\\s*--\\s*;\\s*return\\s*;\\s*\\}", 0);
}
static PyRe *hit_stop_pre_re(void) /* _HIT_STOP_PRE_RE */
{
    return pyre_cached("if\\s*\\(\\s*(\\w+)\\s*->\\s*hit_stop\\s*\\)\\s*\\{[^}]*if\\s*\\(\\s*--\\s*\\1\\s*->\\s*hit_stop\\s*\\)\\s*return\\s*;", 0);
}
static PyRe *divider_re(void) /* _DIVIDER_RE */
{
    return pyre_cached("!\\s*\\(\\s*([^;=]+?)\\s*\\+=\\s*(0[xX][0-9a-fA-F]+|\\d+)\\s*\\)", 0);
}

/* ---- small helpers ---- */

void sh_set_add(StrMap *s, const char *name)
{
    smap_set(s, name, smap_val_i(1));
}

bool sh_set_has(const StrMap *s, const char *name)
{
    return smap_get(s, name, NULL);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

StrList sh_set_sorted(const StrMap *s)
{
    StrList out = {0};
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(s, &i, &k, &v)) strlist_push(&out, k);
    if (out.n > 1) qsort(out.v, out.n, sizeof *out.v, cmp_str);
    return out;
}

char *sh_norm(const char *s)
{
    return pyre_sub(pyre_cached("\\s+", 0), "", s, 0);
}

/* e.strip().lstrip("&") */
static char *entry_name(const char *e)
{
    char *t = util_py_strip(e);
    char *u = util_py_lstrip_chars(t, "&");
    free(t);
    return u;
}

static bool is_blank(const char *s)
{
    for (; *s; s++)
        if (!util_py_isspace((unsigned char)*s)) return false;
    return true;
}

void sh_funcs_init(ShFuncs *f, const StrMap *funcs, const StrMap *tables)
{
    f->funcs = funcs;
    f->tables = tables;
    smap_init(&f->texts);
}

void sh_funcs_free(ShFuncs *f)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&f->texts, &i, &k, &v)) free(v.p);
    smap_free(&f->texts);
}

const char *sh_text(ShFuncs *f, const char *name)
{
    SmapVal v;
    char *t;
    if (smap_get(&f->texts, name, &v)) return v.p;
    t = csrc_func_text(csrc_func_get(f->funcs, name));
    smap_set(&f->texts, name, smap_val_p(t));
    return t;
}

static bool in_funcs(const ShFuncs *f, const char *name)
{
    return csrc_func_get(f->funcs, name) != NULL;
}

/* rows = local.get(name); if rows is None and name in tables and tables[name].rows: rows = tables[name].rows[0]; NULL
 * for `not rows` */
static const StrList *table_rows(const ShFuncs *f, const StrMap *local, const char *name)
{
    SmapVal v;
    const StrList *rows = NULL;
    if (smap_get(local, name, &v)) {
        rows = v.p;
    } else if (f->tables && smap_get(f->tables, name, &v)) {
        const CTable *t = v.p;
        if (t && t->rows.n) rows = &t->rows.v[0];
    }
    return rows && rows->n ? rows : NULL;
}

static const StrMap *local_tables(ShFuncs *f, const char *name)
{
    const StrMap *local;
    code_timing_local_tables(csrc_func_get(f->funcs, name), &local);
    return local;
}

/* ---- _callees ---- */

typedef struct ShVariant {
    char *idx;       /* _norm of the index */
    StrList entries; /* e.strip().lstrip("&") of every entry, in order */
} ShVariant;

typedef struct ShCallees {
    StrMap direct, stage; /* sets */
    VEC(ShVariant) variant;
} ShCallees;

static void callees_free(ShCallees *c)
{
    smap_free(&c->direct);
    smap_free(&c->stage);
    for (size_t i = 0; i < c->variant.n; i++) {
        free(c->variant.v[i].idx);
        strlist_free(&c->variant.v[i].entries);
    }
    VEC_FREE(&c->variant);
}

static void callees(ShFuncs *f, const char *fname, ShCallees *out)
{
    const char *text = sh_text(f, fname);
    const StrMap *local = local_tables(f, fname);
    PyReFindall fa = pyre_findall(call_paren_re(), text, 0, PYRE_END);
    StrMap names;
    StrList sorted;
    smap_init(&out->direct);
    smap_init(&out->stage);
    memset(&out->variant, 0, sizeof out->variant);
    for (size_t i = 0; i < fa.n; i++)
        if (in_funcs(f, fa.v[i]) && strcmp(fa.v[i], fname) != 0) sh_set_add(&out->direct, fa.v[i]);
    pyre_findall_free(&fa);
    smap_init(&names);
    fa = pyre_findall(call_bracket_re(), text, 0, PYRE_END);
    for (size_t i = 0; i < fa.n; i++) sh_set_add(&names, fa.v[i]);
    pyre_findall_free(&fa);
    sorted = sh_set_sorted(&names);
    smap_free(&names);
    for (size_t n = 0; n < sorted.n; n++) {
        const char *name = sorted.v[n];
        const StrList *rows = table_rows(f, local, name);
        StrList entries = {0}, idx = {0};
        char *esc, *pat;
        PyRe *re;
        bool all_stage = true;
        StrBuf sb;
        if (!rows) continue;
        for (size_t e = 0; e < rows->n; e++) VEC_PUSH(&entries, entry_name(rows->v[e]));
        esc = pyre_escape(name);
        sb_init(&sb);
        sb_printf(&sb, "\\b%s\\s*\\[([^\\]]*)\\]", esc);
        pat = sb_take(&sb);
        re = pyre_cached(pat, 0);
        fa = pyre_findall(re, text, 0, PYRE_END);
        for (size_t i = 0; i < fa.n; i++)
            if (!is_blank(fa.v[i])) strlist_push(&idx, fa.v[i]);
        pyre_findall_free(&fa);
        free(pat);
        free(esc);
        for (size_t i = 0; i < idx.n; i++) {
            PyReMatch *m = pyre_search(stage_re(), idx.v[i], 0, PYRE_END);
            if (!m) all_stage = false;
            pyre_match_free(m);
        }
        if (idx.n && all_stage) {
            for (size_t e = 0; e < entries.n; e++)
                if (in_funcs(f, entries.v[e])) sh_set_add(&out->stage, entries.v[e]);
        } else {
            StrMap seen;
            smap_init(&seen);
            for (size_t i = 0; i < idx.n; i++) { /* set(idx) */
                ShVariant v;
                if (sh_set_has(&seen, idx.v[i])) continue;
                sh_set_add(&seen, idx.v[i]);
                v.idx = sh_norm(idx.v[i]);
                memset(&v.entries, 0, sizeof v.entries);
                for (size_t e = 0; e < entries.n; e++) strlist_push(&v.entries, entries.v[e]);
                VEC_PUSH(&out->variant, v);
            }
            smap_free(&seen);
        }
        strlist_free(&entries);
        strlist_free(&idx);
    }
    strlist_free(&sorted);
}

/* the callees direct | stage, and every entry of a variant table that is a routine, pushed on todo */
static void push_all_callees(ShFuncs *f, const ShCallees *c, StrList *todo, bool variants)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(&c->direct, &i, &k, &v)) strlist_push(todo, k);
    i = 0;
    while (smap_next(&c->stage, &i, &k, &v))
        if (!sh_set_has(&c->direct, k)) strlist_push(todo, k);
    if (variants)
        for (size_t j = 0; j < c->variant.n; j++)
            for (size_t e = 0; e < c->variant.v[j].entries.n; e++)
                if (in_funcs(f, c->variant.v[j].entries.v[e])) strlist_push(todo, c->variant.v[j].entries.v[e]);
}

/* ---- _closure ---- */

static void closure(ShFuncs *f, const char *start, StrMap *seen)
{
    StrList todo = {0};
    smap_init(seen);
    strlist_push(&todo, start);
    while (todo.n) {
        char *cur = todo.v[--todo.n];
        if (!sh_set_has(seen, cur) && in_funcs(f, cur)) {
            ShCallees c;
            sh_set_add(seen, cur);
            callees(f, cur, &c);
            push_all_callees(f, &c, &todo, true);
            callees_free(&c);
        }
        free(cur);
    }
    strlist_free(&todo);
}

/* ---- shot_family, _family ---- */

typedef struct ShReach {
    ShFuncs *f;
    const StrMap *wanted;
    StrMap memo; /* name -> 0/1 */
} ShReach;

static bool reaches(ShReach *r, const char *name)
{
    SmapVal v;
    bool hit = false;
    if (smap_get(&r->memo, name, &v)) return v.i != 0;
    if (in_funcs(r->f, name)) {
        StrMap seen;
        size_t i = 0;
        const char *k;
        SmapVal sv;
        closure(r->f, name, &seen);
        while (!hit && smap_next(&seen, &i, &k, &sv))
            if (sh_set_has(r->wanted, k)) hit = true;
        smap_free(&seen);
    }
    smap_set(&r->memo, name, smap_val_i(hit));
    return hit;
}

typedef VEC(int64_t) PosVec;

static void pos_add(PosVec *p, int64_t i)
{
    for (size_t j = 0; j < p->n; j++)
        if (p->v[j] == i) return;
    VEC_PUSH(p, i);
}

bool sh_family(ShFuncs *f, const StrList *anchors, StrMap *family, StrList *roots)
{
    StrMap wanted, entries, kinds;
    ShReach r;
    StrList todo = {0};
    size_t i = 0;
    const char *k;
    SmapVal v;
    CtStatus st;
    smap_init(family);
    memset(roots, 0, sizeof *roots);
    smap_init(&wanted);
    for (size_t a = 0; a < anchors->n; a++)
        if (in_funcs(f, anchors->v[a])) sh_set_add(&wanted, anchors->v[a]);
    if (!smap_len(&wanted)) {
        smap_free(&wanted);
        return false;
    }
    st = ct_work_entries(f->funcs, &entries);
    if (st != CT_OK) {
        ct_refused("shot_family", st);
        ct_work_entries_free(&entries);
        smap_free(&wanted);
        return false;
    }
    r.f = f;
    r.wanted = &wanted;
    smap_init(&r.memo);
    while (smap_next(&entries, &i, &k, &v))
        if (reaches(&r, k)) strlist_push(roots, k);
    smap_init(&kinds); /* index expression -> PosVec* */
    for (size_t ri = 0; ri < roots->n; ri++) {
        StrMap clo;
        size_t ci = 0;
        const char *name;
        SmapVal cv;
        closure(f, roots->v[ri], &clo);
        while (smap_next(&clo, &ci, &name, &cv)) {
            ShCallees c;
            callees(f, name, &c);
            for (size_t j = 0; j < c.variant.n; j++) {
                const ShVariant *var = &c.variant.v[j];
                SmapVal kv;
                if (!smap_get(&kinds, var->idx, &kv)) {
                    kv.p = util_xcalloc(1, sizeof(PosVec));
                    smap_set(&kinds, var->idx, kv);
                }
                for (size_t e = 0; e < var->entries.n; e++)
                    if (reaches(&r, var->entries.v[e])) pos_add(kv.p, (int64_t)e);
            }
            callees_free(&c);
        }
        smap_free(&clo);
    }
    for (size_t ri = 0; ri < roots->n; ri++) strlist_push(&todo, roots->v[ri]);
    while (todo.n) {
        char *cur = todo.v[--todo.n];
        if (!sh_set_has(family, cur) && in_funcs(f, cur)) {
            ShCallees c;
            sh_set_add(family, cur);
            callees(f, cur, &c);
            push_all_callees(f, &c, &todo, false);
            for (size_t j = 0; j < c.variant.n; j++) {
                const ShVariant *var = &c.variant.v[j];
                SmapVal kv;
                if (!smap_get(&kinds, var->idx, &kv)) continue;
                for (size_t p = 0; p < ((PosVec *)kv.p)->n; p++) {
                    int64_t at = ((PosVec *)kv.p)->v[p];
                    if (at < (int64_t)var->entries.n) strlist_push(&todo, var->entries.v[at]);
                }
            }
            callees_free(&c);
        }
        free(cur);
    }
    strlist_free(&todo);
    i = 0;
    while (smap_next(&kinds, &i, &k, &v)) {
        VEC_FREE((PosVec *)v.p);
        free(v.p);
    }
    smap_free(&kinds);
    smap_free(&r.memo);
    ct_work_entries_free(&entries);
    smap_free(&wanted);
    if (!smap_len(family)) {
        smap_free(family);
        strlist_free(roots);
        return false;
    }
    return true;
}

bool shot_hit_family(const StrMap *funcs, const StrList *anchors, const StrMap *tables, StrList *out)
{
    ShFuncs f;
    StrMap family;
    StrList roots;
    bool found;
    sh_funcs_init(&f, funcs, tables);
    found = sh_family(&f, anchors, &family, &roots);
    memset(out, 0, sizeof *out);
    if (found) {
        *out = sh_set_sorted(&family);
        smap_free(&family);
        strlist_free(&roots);
    }
    sh_funcs_free(&f);
    return found;
}

/* ---- _call_sites ---- */

typedef struct ShSite {
    char *target;
    StrList args;
} ShSite;
typedef VEC(ShSite) ShSites;

static void sites_free(ShSites *s)
{
    for (size_t i = 0; i < s->n; i++) {
        free(s->v[i].target);
        strlist_free(&s->v[i].args);
    }
    VEC_FREE(s);
}

static size_t lead_ws(const char *s)
{
    size_t n = 0;
    while (s[n] && util_py_isspace((unsigned char)s[n])) n++;
    return n;
}

static CtStatus call_sites(ShFuncs *f, const char *fname, ShSites *out)
{
    const char *text = sh_text(f, fname);
    const StrMap *local = local_tables(f, fname);
    PyReIter *iter = pyre_finditer(site_re(), text, 0, PYRE_END);
    PyReMatch *m;
    CtStatus st = CT_OK;
    memset(out, 0, sizeof *out);
    while (st == CT_OK && (m = pyre_iter_next(iter))) {
        char *name = pyre_m_group(m, 1);
        bool paren = text[pyre_m_start(m, 2)] == '(';
        int64_t open_at = pyre_m_end(m, 0) - 1, close;
        StrList targets = {0};
        bool skip = false;
        if (paren) {
            if (!in_funcs(f, name) || !strcmp(name, fname)) skip = true;
            else strlist_push(&targets, name);
        } else {
            const StrList *rows = table_rows(f, local, name);
            if (!rows) {
                skip = true;
            } else {
                st = ct_match_close(text, open_at, &close);
                if (st == CT_OK) {
                    int64_t rest_at = close + 1;
                    const char *rest = text + rest_at;
                    size_t sk = lead_ws(rest);
                    if (rest[sk] == ')') sk = sk + 1 + lead_ws(rest + sk + 1);
                    if (text[rest_at + (int64_t)sk] != '(') {
                        skip = true;
                    } else {
                        open_at = rest_at + (int64_t)sk;
                        for (size_t e = 0; e < rows->n; e++) {
                            char *en = entry_name(rows->v[e]);
                            if (in_funcs(f, en)) VEC_PUSH(&targets, en);
                            else free(en);
                        }
                    }
                }
            }
        }
        if (st == CT_OK && !skip) {
            st = ct_match_close(text, open_at, &close);
            if (st == CT_OK) {
                char *inner = util_xstrndup(text + open_at + 1, (size_t)(close - open_at - 1));
                StrList args = {0};
                if (!is_blank(inner)) {
                    StrList parts = ct_split_top(inner, ',');
                    for (size_t i = 0; i < parts.n && st == CT_OK; i++) {
                        char *a;
                        st = ct_strip_ptr_cast(parts.v[i], &a);
                        if (st == CT_OK) VEC_PUSH(&args, a);
                    }
                    strlist_free(&parts);
                }
                if (st == CT_OK) {
                    for (size_t t = 0; t < targets.n; t++) {
                        ShSite s;
                        s.target = util_xstrdup(targets.v[t]);
                        memset(&s.args, 0, sizeof s.args);
                        for (size_t a = 0; a < args.n; a++) strlist_push(&s.args, args.v[a]);
                        VEC_PUSH(out, s);
                    }
                }
                strlist_free(&args);
                free(inner);
            }
        }
        strlist_free(&targets);
        free(name);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    if (st != CT_OK) sites_free(out);
    return st;
}

/* ---- _shot_names ---- */

void sh_bound_free(StrMap *bound)
{
    size_t i = 0;
    const char *k;
    SmapVal v;
    while (smap_next(bound, &i, &k, &v)) {
        smap_free(v.p);
        free(v.p);
    }
    smap_free(bound);
}

static StrMap *bound_set(StrMap *bound, const char *name)
{
    SmapVal v;
    if (!smap_get(bound, name, &v)) {
        v.p = util_xmalloc(sizeof(StrMap));
        smap_init(v.p);
        smap_set(bound, name, v);
    }
    return v.p;
}

CtStatus sh_shot_names(ShFuncs *f, const StrMap *family, const StrList *roots, StrMap *bound)
{
    StrList todo = {0};
    CtStatus st = CT_OK;
    StrMap empty;
    smap_init(bound);
    smap_init(&empty);
    for (size_t r = 0; r < roots->n; r++) {
        StrList params = code_timing_params(csrc_func_get(f->funcs, roots->v[r]));
        if (params.n && params.v[0][0]) {
            StrMap *s = bound_set(bound, roots->v[r]);
            smap_free(s); /* bound[r] = {first[0]} */
            smap_init(s);
            sh_set_add(s, params.v[0]);
        }
        strlist_free(&params);
    }
    {
        size_t i = 0;
        const char *k;
        SmapVal v;
        while (smap_next(bound, &i, &k, &v)) strlist_push(&todo, k);
    }
    while (st == CT_OK && todo.n) {
        char *cur = todo.v[--todo.n];
        SmapVal nv;
        const StrMap *names = smap_get(bound, cur, &nv) ? nv.p : &empty;
        ShSites sites;
        st = call_sites(f, cur, &sites);
        for (size_t i = 0; st == CT_OK && i < sites.n; i++) {
            const ShSite *s = &sites.v[i];
            StrList params;
            StrMap fresh;
            SmapVal cv;
            const StrMap *have;
            bool grows = false;
            if (!sh_set_has(family, s->target)) continue;
            params = code_timing_params(csrc_func_get(f->funcs, s->target));
            smap_init(&fresh);
            for (size_t p = 0; p < params.n; p++) {
                if (params.v[p][0] && p < s->args.n) {
                    char *a = util_py_strip(s->args.v[p]);
                    if (sh_set_has(names, a)) sh_set_add(&fresh, params.v[p]);
                    free(a);
                }
            }
            have = smap_get(bound, s->target, &cv) ? cv.p : &empty;
            {
                size_t j = 0;
                const char *k;
                SmapVal v;
                while (!grows && smap_next(&fresh, &j, &k, &v))
                    if (!sh_set_has(have, k)) grows = true;
            }
            if (grows) {
                StrMap *dst = bound_set(bound, s->target);
                size_t j = 0;
                const char *k;
                SmapVal v;
                while (smap_next(&fresh, &j, &k, &v)) sh_set_add(dst, k);
                strlist_push(&todo, s->target);
                /* `names` may be bound[cur] itself, which the update changed: it is read again from the map */
                names = smap_get(bound, cur, &nv) ? nv.p : &empty;
            }
            smap_free(&fresh);
            strlist_free(&params);
        }
        if (st == CT_OK) sites_free(&sites);
        free(cur);
    }
    strlist_free(&todo);
    smap_free(&empty);
    return st;
}

/* ---- Cause A: shot_owner_stop ---- */

static bool readers_none; /* sh_test_set_readers_none */

void sh_test_set_readers_none(bool on)
{
    readers_none = on;
}

bool sh_test_readers_none(void)
{
    return readers_none;
}

int shot_hit_owner_stop(const StrMap *funcs, const StrList *anchors, const StrMap *tables)
{
    ShFuncs f;
    StrMap family, shot;
    StrList roots, sorted;
    int64_t with_owner = 0, without = 0;
    bool copy = false, none = false;
    CtStatus st;
    int out;
    if (readers_none) return -1;
    sh_funcs_init(&f, funcs, tables);
    if (!sh_family(&f, anchors, &family, &roots)) {
        sh_funcs_free(&f);
        return -1;
    }
    st = sh_shot_names(&f, &family, &roots, &shot);
    if (st != CT_OK) {
        ct_refused("shot_owner_stop", st);
        sh_bound_free(&shot);
        smap_free(&family);
        strlist_free(&roots);
        sh_funcs_free(&f);
        return -1;
    }
    sorted = sh_set_sorted(&family);
    for (size_t n = 0; n < sorted.n && !none; n++) {
        const char *name = sorted.v[n];
        const char *text = sh_text(&f, name);
        StrList params = code_timing_params(csrc_func_get(funcs, name));
        SmapVal sv;
        const StrMap *mine = smap_get(&shot, name, &sv) ? sv.p : NULL;
        PyReIter *iter = pyre_finditer(atck_store_re(), text, 0, PYRE_END);
        PyReMatch *m;
        while (!none && (m = pyre_iter_next(iter))) {
            char *g1 = pyre_m_group(m, 1), *op = pyre_m_group(m, 2), *g3 = pyre_m_group(m, 3), *expr = util_py_strip(g3);
            if (mine && sh_set_has(mine, g1)) {
                if (!strcmp(op, "&=") || !strcmp(op, "^=")) {
                    none = true; /* a flag cleared or toggled */
                } else if (!strcmp(expr, "0")) {
                    /* a clear: the work does not attack */
                } else if (!strcmp(op, "=")) {
                    if (strstr(expr, "HIT_OWNER")) with_owner++;
                    else without++;
                } else if (!strstr(expr, "HIT_OWNER")) {
                    none = true; /* `|=` of a flag that is not HIT_OWNER */
                } else {
                    with_owner++;
                }
            }
            free(g1);
            free(op);
            free(g3);
            free(expr);
            pyre_match_free(m);
        }
        pyre_iter_free(iter);
        if (!none) {
            iter = pyre_finditer(hit_stop_store_re(), text, 0, PYRE_END);
            while (!none && (m = pyre_iter_next(iter))) {
                char *target = pyre_m_group(m, 1), *expr = pyre_m_group(m, 2);
                bool own = (params.n && !strcmp(params.v[0], target)) || (mine && sh_set_has(mine, target));
                if (!own) {
                    PyReMatch *r = pyre_match(hit_stop_read_re(), expr, 0, PYRE_END);
                    if (r) copy = true;
                    else none = true; /* a hit stop given to another work by a value the reader does not follow */
                    pyre_match_free(r);
                }
                free(target);
                free(expr);
                pyre_match_free(m);
            }
            pyre_iter_free(iter);
        }
        strlist_free(&params);
    }
    if (none || with_owner + without == 0) out = -1;
    else if (copy || without == 0) out = 1;
    else if (with_owner == 0) out = 0;
    else out = -1;
    strlist_free(&sorted);
    sh_bound_free(&shot);
    smap_free(&family);
    strlist_free(&roots);
    sh_funcs_free(&f);
    return out;
}

/* ---- _hit_defines ---- */

static struct {
    char *root;
    StrMap names;
} hit_cache;

const StrMap *sh_hit_defines(void)
{
    const char *root = code_timing_source_root();
    input_log_note_join(root, "include/pl_work.h"); /* read once per root, but every call depends on it */
    if (!hit_cache.root || strcmp(hit_cache.root, root) != 0) {
        char *inc = util_path_join(root, "include"), *path = util_path_join(inc, "pl_work.h");
        char *text = util_read_text(path);
        StrMap all = code_timing_parse_defines(text ? text : "");
        size_t i = 0;
        const char *k;
        SmapVal v;
        if (hit_cache.root) smap_free(&hit_cache.names);
        free(hit_cache.root);
        hit_cache.root = util_xstrdup(root);
        smap_init(&hit_cache.names);
        while (smap_next(&all, &i, &k, &v))
            if (util_startswith(k, "HIT_")) smap_set(&hit_cache.names, k, v);
        smap_free(&all);
        free(text);
        free(path);
        free(inc);
    }
    return &hit_cache.names;
}

/* ---- Cause D: shot_rearm ---- */

/* _counter_in: false for None; *field the second element (the first is not read by the caller) */
static bool counter_in(const char *text, char **field)
{
    PyReMatch *m = pyre_search(pyre_cached("--\\s*((?:[A-Za-z_]\\w*\\s*\\([^)]*\\)|[A-Za-z_]\\w*)\\s*->\\s*([A-Za-z_]\\w*(?:\\s*\\[\\s*\\d+\\s*\\])?))", 0),
                               text, 0, PYRE_END);
    char *g;
    if (!m)
        m = pyre_search(pyre_cached("((?:[A-Za-z_]\\w*\\s*\\([^)]*\\)|[A-Za-z_]\\w*)\\s*->\\s*([A-Za-z_]\\w*(?:\\s*\\[\\s*\\d+\\s*\\])?))\\s*--", 0),
                        text, 0, PYRE_END);
    if (!m) return false;
    g = pyre_m_group(m, 2);
    *field = sh_norm(g);
    free(g);
    pyre_match_free(m);
    return true;
}

/* int(s, 0): a ValueError where Python raises one */
static CtStatus py_int0(const char *s, int64_t *out)
{
    if (util_py_int(s, 0, out)) return CT_OK;
    {
        StrBuf sb;
        char *r = code_timing_py_repr_str(s);
        CtStatus st;
        sb_init(&sb);
        sb_printf(&sb, "invalid literal for int() with base 0: %s", r);
        st = ct_internal("ValueError", sb.s);
        sb_free(&sb);
        free(r);
        return st;
    }
}

static PyRe *compile_dyn(const char *pat)
{
    return pyre_cached(pat, 0);
}

/* re.compile(rf"{before}{re.escape(name)}{after}") */
static PyRe *re_with(const char *before, const char *name, const char *after)
{
    char *esc = pyre_escape(name);
    StrBuf sb;
    PyRe *re;
    sb_init(&sb);
    sb_printf(&sb, "%s%s%s", before, esc, after);
    re = compile_dyn(sb.s);
    sb_free(&sb);
    free(esc);
    return re;
}

typedef VEC(int64_t) IntSet;

static void int_add(IntSet *s, int64_t v)
{
    for (size_t i = 0; i < s->n; i++)
        if (s->v[i] == v) return;
    VEC_PUSH(s, v);
}

/* the values of group 1 of re in text, through int(.., 0), each kept when it passes min (or always when keep_all) */
static CtStatus int_finds(PyRe *re, const char *text, IntSet *vals, bool keep_all, int64_t min)
{
    PyReIter *iter = pyre_finditer(re, text, 0, PYRE_END);
    PyReMatch *m;
    CtStatus st = CT_OK;
    while (st == CT_OK && (m = pyre_iter_next(iter))) {
        char *g = pyre_m_group(m, 1);
        int64_t v;
        st = py_int0(g, &v);
        if (st == CT_OK && (keep_all || v > min)) int_add(vals, v);
        free(g);
        pyre_match_free(m);
    }
    pyre_iter_free(iter);
    return st;
}

/* _initial_counter: CT_OK with *found false for None */
static CtStatus initial_counter(ShFuncs *f, const char *field, const StrList *sorted_family, const StrList *setters,
                                const StrList *aux_texts, bool *found, int64_t *out)
{
    PyRe *pat = re_with("->\\s*", field, "\\s*=\\s*(0[xX][0-9a-fA-F]+|\\d+)\\s*;");
    IntSet vals = {0};
    CtStatus st = CT_OK;
    *found = false;
    for (size_t n = 0; n < sorted_family->n && st == CT_OK; n++) st = int_finds(pat, sh_text(f, sorted_family->v[n]), &vals, true, 0);
    if (st != CT_OK) {
        VEC_FREE(&vals);
        return st;
    }
    if (vals.n == 1) {
        if (vals.v[0] > 1) {
            *found = true;
            *out = vals.v[0];
        }
    } else if (!vals.n) {
        PyRe *copy_pat = re_with("->\\s*", field, "\\s*=\\s*\\w+\\s*->\\s*([A-Za-z_]\\w*)\\s*;");
        StrMap src_fields;
        smap_init(&src_fields);
        for (size_t s = 0; s < setters->n; s++) {
            PyReIter *iter;
            PyReMatch *m;
            if (!in_funcs(f, setters->v[s])) continue;
            iter = pyre_finditer(copy_pat, sh_text(f, setters->v[s]), 0, PYRE_END);
            while ((m = pyre_iter_next(iter))) {
                char *g = pyre_m_group(m, 1);
                sh_set_add(&src_fields, g);
                free(g);
                pyre_match_free(m);
            }
            pyre_iter_free(iter);
        }
        if (smap_len(&src_fields) == 1) {
            size_t i = 0;
            const char *sf;
            SmapVal v;
            PyRe *aux_pat;
            smap_next(&src_fields, &i, &sf, &v);
            aux_pat = re_with("->\\s*", sf, "\\s*=\\s*(0[xX][0-9a-fA-F]+|\\d+)\\s*;");
            for (size_t t = 0; aux_texts && t < aux_texts->n && st == CT_OK; t++) st = int_finds(aux_pat, aux_texts->v[t], &vals, false, 1);
            if (st == CT_OK && vals.n == 1) {
                *found = true;
                *out = vals.v[0];
            }
        }
        smap_free(&src_fields);
    }
    VEC_FREE(&vals);
    return st;
}

/* any(t == name for t, _a in _call_sites(funcs[c], ..)) */
static CtStatus calls_name(ShFuncs *f, const char *c, const char *name, bool *yes)
{
    ShSites sites;
    CtStatus st = call_sites(f, c, &sites);
    *yes = false;
    if (st != CT_OK) return st;
    for (size_t i = 0; i < sites.n; i++)
        if (!strcmp(sites.v[i].target, name)) *yes = true;
    sites_free(&sites);
    return CT_OK;
}

/* one `if (ew->hit_flag)` of the routine `name`: *verdict 0 to go on, 1 for a re-arm in (hits, period, pre_dec), -1 for
 * the Python's `return None` */
static CtStatus rearm_node(ShFuncs *f, const char *name, const CtNode *node, const StrMap *own, const StrList *sorted_family,
                           const StrList *setters, const StrList *aux_texts, int *verdict, ShotRearm *got)
{
    char *cond = sh_norm(node->text), *body, *ctr;
    bool match = false, has_post = false, has_pre = false;
    size_t i = 0;
    const char *p;
    SmapVal v;
    PyReMatch *rm, *div;
    CtStatus st = CT_OK;
    int64_t hits = 0, period = 0;
    *verdict = 0;
    while (!match && smap_next(own, &i, &p, &v)) {
        StrBuf a;
        sb_init(&a);
        sb_printf(&a, "%s->hit_flag", p);
        if (!strcmp(cond, a.s)) match = true;
        sb_clear(&a);
        sb_printf(&a, "(%s->hit_flag)", p);
        if (!strcmp(cond, a.s)) match = true;
        sb_free(&a);
    }
    free(cond);
    if (!match) return CT_OK;
    body = ct_node_text(node->a);
    rm = pyre_search(rearm_reset_re(), body, 0, PYRE_END);
    if (rm) {
        char *who = pyre_m_group(rm, 1);
        if (!who) who = pyre_m_group(rm, 2);
        match = who && sh_set_has(own, who);
        free(who);
        pyre_match_free(rm);
    } else {
        match = false;
    }
    if (!match) {
        free(body);
        return CT_OK;
    }
    *verdict = -1;
    if (!counter_in(body, &ctr)) {
        free(body);
        return CT_OK;
    }
    {
        bool found;
        st = initial_counter(f, ctr, sorted_family, setters, aux_texts, &found, &hits);
        free(ctr);
        if (st != CT_OK || !found) {
            free(body);
            return st;
        }
    }
    div = pyre_search(divider_re(), body, 0, PYRE_END);
    if (div) {
        char *g = pyre_m_group(div, 2);
        int64_t step;
        st = py_int0(g, &step);
        free(g);
        pyre_match_free(div);
        if (st != CT_OK) {
            free(body);
            return st;
        }
        if (step <= 0 || util_py_mod((int64_t)1 << 32, step) != 0) {
            free(body);
            return CT_OK;
        }
        period = util_py_floordiv((int64_t)1 << 32, step);
    }
    free(body);
    {
        /* gate_texts: fn.text, then the text of each routine of the family that calls this one */
        StrList gates = {0};
        strlist_push(&gates, sh_text(f, name));
        for (size_t c = 0; c < sorted_family->n && st == CT_OK; c++) {
            bool yes;
            if (!strcmp(sorted_family->v[c], name)) continue;
            st = calls_name(f, sorted_family->v[c], name, &yes);
            if (st == CT_OK && yes) strlist_push(&gates, sh_text(f, sorted_family->v[c]));
        }
        for (size_t g = 0; g < gates.n && st == CT_OK; g++) {
            PyReMatch *m = pyre_search(hit_stop_post_re(), gates.v[g], 0, PYRE_END);
            if (m) has_post = true;
            pyre_match_free(m);
            m = pyre_search(hit_stop_pre_re(), gates.v[g], 0, PYRE_END);
            if (m) has_pre = true;
            pyre_match_free(m);
        }
        strlist_free(&gates);
        if (st != CT_OK) return st;
    }
    if (has_post && !period && !has_pre) got->pre_dec = false;
    else if (has_pre && period > 0 && !has_post) got->pre_dec = true;
    else return CT_OK; /* None */
    got->hits = hits;
    got->period = period;
    *verdict = 1;
    return CT_OK;
}

CtStatus shot_hit_rearm(const StrMap *funcs, const StrList *anchors, const StrMap *tables, const StrList *aux_texts, bool *found,
                        ShotRearm *out)
{
    ShFuncs f;
    StrMap family, entries, shot;
    StrList roots, setters = {0}, sorted;
    bool found_rearm = false, none = false;
    ShotRearm cur = {0, 0, false};
    CtStatus st = CT_OK;
    *found = false;
    memset(out, 0, sizeof *out);
    sh_funcs_init(&f, funcs, tables);
    if (!sh_family(&f, anchors, &family, &roots)) {
        sh_funcs_free(&f);
        return CT_OK;
    }
    st = ct_work_entries(funcs, &entries);
    if (st == CT_OK) {
        st = sh_shot_names(&f, &family, &roots, &shot);
        if (st != CT_OK) sh_bound_free(&shot);
    }
    if (st != CT_OK) { /* except _REFUSALS: return None, without a log */
        code_timing_err_clear();
        ct_work_entries_free(&entries);
        smap_free(&family);
        strlist_free(&roots);
        sh_funcs_free(&f);
        return CT_OK;
    }
    {
        size_t i = 0;
        const char *e;
        SmapVal v;
        while (smap_next(&entries, &i, &e, &v))
            if (sh_set_has(&family, e))
                for (size_t s = 0; s < ((StrList *)v.p)->n; s++) strlist_push(&setters, ((StrList *)v.p)->v[s]);
    }
    sorted = sh_set_sorted(&family);
    for (size_t n = 0; n < sorted.n && !none && st == CT_OK; n++) {
        const char *name = sorted.v[n];
        SmapVal sv;
        const StrMap *own = smap_get(&shot, name, &sv) ? sv.p : NULL;
        const CtNode *tree;
        CtNodeRefs nodes = {0};
        if (!own || !smap_len(own)) continue;
        if (code_timing_tree(csrc_func_get(funcs, name), &tree) != CT_OK) {
            code_timing_err_clear(); /* except _REFUSALS: continue */
            continue;
        }
        ct_walk_nodes(tree, &nodes);
        for (size_t k = 0; k < nodes.n && !none && st == CT_OK; k++) {
            int verdict;
            ShotRearm got = {0, 0, false};
            if (nodes.v[k]->kind != CTK_IF) continue;
            st = rearm_node(&f, name, nodes.v[k], own, &sorted, &setters, aux_texts, &verdict, &got);
            if (st != CT_OK || verdict == 0) continue;
            if (verdict < 0) {
                none = true;
            } else if (found_rearm && (cur.hits != got.hits || cur.period != got.period || cur.pre_dec != got.pre_dec)) {
                none = true;
            } else {
                cur = got;
                found_rearm = true;
            }
        }
        VEC_FREE(&nodes);
    }
    if (st == CT_OK && !none && found_rearm) {
        *found = true;
        *out = cur;
    }
    strlist_free(&sorted);
    strlist_free(&setters);
    sh_bound_free(&shot);
    ct_work_entries_free(&entries);
    smap_free(&family);
    strlist_free(&roots);
    sh_funcs_free(&f);
    return st;
}
