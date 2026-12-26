/* move_catalog: the walk collector of tools/move_editor/move_catalog.py (lines 697 to 980): `_Collected`, `_dfs_collect`,
 * `_set_params`, `_resolve_spawn`, `_version_set`, `_version_key_for_combo`, `_ck_level_map` and `_entry_type_and_levels`.
 * See move_catalog.h.
 *
 * The effect sources `_resolve_spawn` loads go through a cache of this file (the Python's `_src_cache`, keyed by path and
 * modification time); move_catalog_src_cache_clear drops it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "input_log.h"
#include "move_catalog.h"

/* ---- the effect-source cache ---- */

typedef struct {
    char *path;
    long long mtime;
    long long size;
    McSrc *src;
} CacheEntry;
static VEC(CacheEntry) src_cache;

void move_catalog_src_cache_clear(void)
{
    for (size_t i = 0; i < src_cache.n; i++) {
        free(src_cache.v[i].path);
        move_catalog_src_free(src_cache.v[i].src);
    }
    VEC_FREE(&src_cache);
}

/* _load_src(path) with the cache: NULL when the file does not exist. The result belongs to the cache. */
static const McSrc *load_src_cached(const char *path)
{
    struct stat st;
    McSrc *src;
    CacheEntry e;
    input_log_note_file(path); /* the stat below is the check of the cache and a read of the file */
    if (stat(path, &st) != 0) return NULL;
    for (size_t i = 0; i < src_cache.n; i++) {
        CacheEntry *c = &src_cache.v[i];
        if (!strcmp(c->path, path)) {
            if (c->mtime == (long long)st.st_mtime && c->size == (long long)st.st_size) return c->src;
            move_catalog_src_free(c->src);
            src = move_catalog_src_load(path);
            c->src = src;
            c->mtime = (long long)st.st_mtime;
            c->size = (long long)st.st_size;
            return src;
        }
    }
    src = move_catalog_src_load(path);
    if (!src) return NULL;
    e.path = util_xstrdup(path);
    e.mtime = (long long)st.st_mtime;
    e.size = (long long)st.st_size;
    e.src = src;
    VEC_PUSH(&src_cache, e);
    return src;
}

/* `src.path.parent / name`: the text before the last separator, joined with "/"; just `name` when there is none. */
static char *sibling_path(const char *path, const char *name)
{
    const char *slash = strrchr(path, '/');
    const char *bslash = strrchr(path, '\\');
    const char *cut = slash;
    StrBuf sb;
    if (bslash && (!cut || bslash > cut)) cut = bslash;
    sb_init(&sb);
    if (cut) {
        sb_putn(&sb, path, (size_t)(cut - path));
        sb_putc(&sb, '/');
    }
    sb_puts(&sb, name);
    return sb_take(&sb);
}

/* ---- the visited-effects set ---- */

void move_catalog_visited_free(McVisited *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].name);
        VEC_FREE(&v->v[i].args);
    }
    VEC_FREE(v);
}

static bool same_args(const McIntVec *a, const int64_t *b, size_t nb)
{
    if (a->n != nb) return false;
    for (size_t i = 0; i < nb; i++)
        if (a->v[i] != b[i]) return false;
    return true;
}

static bool visited_has(const McVisited *v, const CEvent *ev)
{
    for (size_t i = 0; i < v->n; i++) {
        const McVisitKey *k = &v->v[i];
        if (k->ver.level == ev->ver.level && k->ver.pk == ev->ver.pk && !strcmp(k->name, ev->name) &&
            same_args(&k->args, ev->args.v, ev->args.n))
            return true;
    }
    return false;
}

static void visited_add(McVisited *v, const CEvent *ev)
{
    McVisitKey k;
    memset(&k, 0, sizeof k);
    k.name = util_xstrdup(ev->name);
    for (size_t i = 0; i < ev->args.n; i++) VEC_PUSH(&k.args, ev->args.v[i]);
    k.ver = ev->ver;
    VEC_PUSH(v, k);
}

/* ---- _Collected ---- */

void move_catalog_collected_init(McCollected *c)
{
    memset(c, 0, sizeof *c);
    smap_init(&c->texts);
}

void move_catalog_collected_free(McCollected *c)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    csrc_events_free(&c->events);
    for (size_t i = 0; i < c->effect_events.n; i++) {
        csrc_event_free(&c->effect_events.v[i].ev);
        free(c->effect_events.v[i].prefix);
    }
    VEC_FREE(&c->effect_events);
    strlist_free(&c->funcs_seen);
    while (smap_next(&c->texts, &it, &k, &v)) free(v.p);
    smap_free(&c->texts);
    for (size_t i = 0; i < c->unread_chars.n; i++) free(c->unread_chars.v[i].func);
    VEC_FREE(&c->unread_chars);
    VEC_FREE(&c->missing_idx);
    memset(c, 0, sizeof *c);
}

/* out.texts[name] = text, the value replaced in place when the key is there. Takes the text. */
static void texts_put(StrMap *m, const char *name, char *text)
{
    SmapVal old;
    if (smap_get(m, name, &old)) free(old.p);
    smap_set(m, name, smap_val_p(text));
}

void move_catalog_collect_opts_init(McCollectOpts *o)
{
    memset(o, 0, sizeof *o);
    o->effect_prefix = "";
    o->read_tables = true;
    o->standard = true;
}

/* ---- _set_params ---- */

StrList move_catalog_set_params(const char *head)
{
    StrList names = {0};
    PyReMatch *m = pyre_search(pyre_cached("\\(([^)]*)\\)", 0), head ? head : "", 0, PYRE_END);
    char *inner;
    StrList parts;
    if (!m) return names;
    inner = pyre_m_group(m, 1);
    pyre_match_free(m);
    parts = util_py_split(inner, ",");
    for (size_t i = 1; i < parts.n; i++) {
        PyReFindall w = pyre_findall(pyre_cached("[A-Za-z_]\\w*", 0), parts.v[i], 0, PYRE_END);
        if (w.n == 0) {
            pyre_findall_free(&w);
            strlist_free(&names);
            strlist_free(&parts);
            free(inner);
            return names;
        }
        strlist_push(&names, w.v[w.n - 1]);
        pyre_findall_free(&w);
    }
    strlist_free(&parts);
    free(inner);
    return names;
}

/* ---- _dfs_collect ---- */

typedef struct {
    const McSrc *src;
    const McDefs *defs;
    const McCollectOpts *o;
    CWalker *w;
    McCollected *out;
    StrMap visited; /* name -> 1 */
    McVisited *veff;
    CLineSet more;
    int depth;
    const char **err;
    const CVer *combos;
    size_t ncombos;
} Dfs;

static int cmp_unread(const void *a, const void *b)
{
    const CUnread *x = a, *y = b;
    int c = strcmp(x->func, y->func);
    if (c) return c;
    return x->line < y->line ? -1 : x->line > y->line;
}

/* The live set the walker has for `name`, or an empty set. */
static bool uses_live(const McCollectOpts *o)
{
    return (o->form_env && smap_len(o->form_env) > 0) || (o->stance && o->stance[0]);
}

static bool visit(Dfs *d, const char *name)
{
    const CFunc *fn;
    CEventVec evs;
    char *text;
    const char *err = NULL;
    StrList kids;
    CLineSet empty = {0};
    const CLineSet *live = NULL;
    VEC(CIndexKey) idx = {0};
    CLineSet *owned = NULL;
    size_t nowned = 0;

    if (smap_get(&d->visited, name, NULL)) return true;
    fn = csrc_func_get(&d->src->funcs, name);
    if (!fn) return true;
    smap_set(&d->visited, name, smap_val_i(1));
    strlist_push(&d->out->funcs_seen, fn->name);
    text = csrc_func_text(fn);
    texts_put(&d->out->texts, name, text);
    if (!csrc_walker_walk(d->w, fn, NULL, 0, &evs, &err)) {
        *d->err = err;
        return false;
    }
    for (size_t i = 0; i < evs.n; i++) {
        CEvent *ev = &evs.v[i];
        if (!strcmp(ev->kind, "spawn") && d->depth < 3) {
            if (!move_catalog_resolve_spawn(ev, d->src, d->defs, d->out, d->depth, d->veff, d->o->standard, d->o->read_tables, d->o->level_map,
                                            d->o->nlevel_map, d->err)) {
                for (size_t k = i; k < evs.n; k++) csrc_event_free(&evs.v[k]);
                VEC_FREE(&evs);
                return false;
            }
        }
        if (d->o->effect_prefix && d->o->effect_prefix[0]) {
            McEffectEvent ee;
            ee.ev = *ev;
            ee.prefix = util_xstrdup(d->o->effect_prefix);
            VEC_PUSH(&d->out->effect_events, ee);
        } else {
            VEC_PUSH(&d->out->events, *ev);
        }
    }
    VEC_FREE(&evs);

    if (uses_live(d->o)) {
        live = csrc_walker_live(d->w, name);
        if (!live) live = &empty;
    }
    /* fixed(name): the jump-table calls of `name` whose index the walk knows */
    if (d->o->start && smap_len(d->o->start) > 0) {
        for (size_t i = 0; i < d->w->dispatch.n; i++) {
            const CDispatch *c = &d->w->dispatch.v[i];
            if (c->unknown || !c->fn || strcmp(c->fn, name) != 0) continue;
            owned = util_xrealloc(owned, (nowned + 1) * sizeof *owned);
            memset(&owned[nowned], 0, sizeof owned[nowned]);
            csrc_lineset_union(&owned[nowned], &c->vals);
            csrc_lineset_union(&owned[nowned], &d->more);
            nowned++;
        }
        {
            size_t at = 0;
            for (size_t i = 0; i < d->w->dispatch.n; i++) {
                const CDispatch *c = &d->w->dispatch.v[i];
                CIndexKey k;
                if (c->unknown || !c->fn || strcmp(c->fn, name) != 0) continue;
                k.line = c->line;
                k.table = c->table;
                k.idx = c->idx;
                k.vals = &owned[at++];
                VEC_PUSH(&idx, k);
            }
        }
    }
    kids = csrc_referenced_functions(fn, &d->src->funcs, &d->src->tables, d->o->bindings, d->o->nbindings, live, idx.v, idx.n);
    VEC_FREE(&idx);
    for (size_t i = 0; i < nowned; i++) VEC_FREE(&owned[i]);
    free(owned);
    for (size_t i = 0; i < kids.n; i++) {
        if (!visit(d, kids.v[i])) {
            strlist_free(&kids);
            return false;
        }
    }
    strlist_free(&kids);
    return true;
}

bool move_catalog_dfs_collect(const char *const *roots, size_t nroots, const McSrc *src, const McDefs *defs, const CVer *combos,
                              size_t ncombos, const McCollectOpts *o, McCollected *out, const char **err)
{
    CWalkerOpts wo;
    Dfs d;
    McVisited local = {0};
    bool ok = true;
    const char *dummy = NULL;
    if (!err) err = &dummy;
    memset(&wo, 0, sizeof wo);
    wo.defs = &defs->values;
    wo.versions = combos;
    wo.nversions = ncombos;
    wo.extra = o->extra;
    wo.nextra = o->nextra;
    wo.form_env = o->form_env;
    wo.tables = (o->form_env && smap_len(o->form_env) > 0) ? &src->int_tables : NULL;
    wo.atck_tables = o->read_tables ? &src->int_tables : NULL;
    wo.has_sp_type = o->has_sp_type;
    wo.sp_type = o->sp_type;
    wo.level_map = o->level_map;
    wo.nlevel_map = o->nlevel_map;
    wo.stance = o->stance;
    wo.start = o->start;
    wo.standard = o->standard;

    memset(&d, 0, sizeof d);
    d.src = src;
    d.defs = defs;
    d.o = o;
    d.w = csrc_walker_new(&wo);
    d.out = out;
    smap_init(&d.visited);
    d.veff = o->visited_effects ? o->visited_effects : &local;
    d.depth = o->depth;
    d.err = err;
    d.combos = combos;
    d.ncombos = ncombos;
    if (o->more_idx) csrc_lineset_union(&d.more, o->more_idx);

    for (size_t i = 0; i < nroots && ok; i++) ok = visit(&d, roots[i]);
    if (ok) {
        CWalker *w = d.w;
        size_t it = 0;
        const char *fname;
        SmapVal av;
        for (size_t i = 0; i < w->unread_chars.n; i++) {
            CUnread u;
            u.func = util_xstrdup(w->unread_chars.v[i].func);
            u.line = w->unread_chars.v[i].line;
            VEC_PUSH(&out->unread_chars, u);
        }
        if (out->unread_chars.n > 1) qsort(out->unread_chars.v, out->unread_chars.n, sizeof *out->unread_chars.v, cmp_unread);
        while (ok && smap_next(&w->assigned, &it, &fname, &av)) {
            const CAssigned *values = av.p;
            bool any_known = false;
            for (size_t i = 0; i < w->dispatch.n; i++)
                if (!w->dispatch.v[i].unknown) any_known = true;
            if (values->has_none && any_known) out->open_dispatch = true;
            for (size_t i = 0; i < w->dispatch.n && ok; i++) {
                const CDispatch *c = &w->dispatch.v[i];
                const CFunc *owner;
                if (c->unknown) continue;
                owner = c->fn ? csrc_func_get(&src->funcs, c->fn) : NULL;
                if (!owner) {
                    *err = "KeyError";
                    ok = false;
                    break;
                }
                for (size_t jj = 0; jj < values->vals.n; jj++) {
                    int64_t j = values->vals.v[jj];
                    CLineSet live1 = {0}, jset = {0};
                    CIndexKey key;
                    StrList refs;
                    bool unvisited = false;
                    if (csrc_lineset_has(&c->vals, j) || csrc_lineset_has(&d.more, j)) continue;
                    csrc_lineset_add(&live1, c->line);
                    csrc_lineset_add(&jset, j);
                    key.line = c->line;
                    key.table = c->table;
                    key.idx = c->idx;
                    key.vals = &jset;
                    refs = csrc_referenced_functions(owner, &src->funcs, &src->tables, NULL, 0, &live1, &key, 1);
                    for (size_t r = 0; r < refs.n; r++)
                        if (!smap_get(&d.visited, refs.v[r], NULL)) unvisited = true;
                    if (unvisited) csrc_lineset_add(&out->missing_idx, j);
                    strlist_free(&refs);
                    VEC_FREE(&live1);
                    VEC_FREE(&jset);
                }
            }
        }
    }
    csrc_walker_free(d.w);
    smap_free(&d.visited);
    VEC_FREE(&d.more);
    move_catalog_visited_free(&local);
    return ok;
}

/* ---- _resolve_spawn ---- */

static int cmp_i64(const void *a, const void *b)
{
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return x < y ? -1 : x > y;
}

/* sorted(set(v)) in place. */
static void sort_unique(McIntVec *v)
{
    size_t w = 0;
    if (v->n > 1) qsort(v->v, v->n, sizeof *v->v, cmp_i64);
    for (size_t i = 0; i < v->n; i++)
        if (i == 0 || v->v[i] != v->v[i - 1]) v->v[w++] = v->v[i];
    v->n = w;
}

static bool is_number_text(const char *s)
{
    return csrc_re_fullmatch("0[xX][0-9a-fA-F]+|\\d+", 0, s);
}

static long params_index(const StrList *params, const char *rhs)
{
    for (size_t i = 0; i < params->n; i++)
        if (!strcmp(params->v[i], rhs)) return (long)i;
    return -1;
}

bool move_catalog_resolve_spawn(const CEvent *ev, const McSrc *src, const McDefs *defs, McCollected *out, int depth, McVisited *visited,
                                bool standard, bool read_tables, const CLevelEntry *level_map, size_t nlevel_map, const char **err)
{
    PyReMatch *m = pyre_match(pyre_cached("^((?:shl|pls)[0-9a-fA-F]{2}_[0-9a-fA-F]{2})", 0), ev->name, 0, PYRE_END);
    char *prefix, *file, *path, *text, *wfn;
    const McSrc *eff_src;
    const CFunc *set_fn;
    StrList params;
    McIntVec lits = {0}, types = {0}, subs = {0}, sub_vals = {0};
    bool unresolved = false, have_types = false;
    PyReIter *it;
    PyReMatch *tm;
    PyReFindall fa;
    McCollected sub;
    McCollectOpts so;
    CNameVals extra[2], bindings[2];
    size_t nextra = 0;
    CVer combo;
    bool ok;
    const char *dummy = NULL;
    const char *roots[1];

    if (!err) err = &dummy;
    if (!m) return true;
    prefix = pyre_m_group(m, 1);
    pyre_match_free(m);
    file = util_xcalloc(strlen(prefix) + 3, 1);
    strcpy(file, prefix);
    strcat(file, ".c");
    path = sibling_path(src->path, file);
    free(file);
    eff_src = load_src_cached(path);
    free(path);
    set_fn = eff_src ? csrc_func_get(&eff_src->funcs, ev->name) : NULL;
    if (!set_fn) {
        free(prefix);
        return true;
    }
    if (visited_has(visited, ev)) {
        free(prefix);
        return true;
    }
    visited_add(visited, ev);
    text = csrc_func_text(set_fn);
    params = move_catalog_set_params(set_fn->head);

    /* which `type` / `sub_type` values does this spawn create? */
    it = pyre_finditer(pyre_cached("->\\s*type\\s*=\\s*([^;]+);", 0), text, 0, PYRE_END);
    while ((tm = pyre_iter_next(it)) != NULL) {
        char *g = pyre_m_group(tm, 1);
        char *rhs = util_py_strip(g);
        free(g);
        pyre_match_free(tm);
        if (is_number_text(rhs)) {
            int64_t v;
            if (!util_py_int(rhs, 0, &v)) {
                *err = "ValueError";
                free(rhs);
                pyre_iter_free(it);
                goto fail;
            }
            VEC_PUSH(&lits, v);
        } else if (ev->args.n > 0) {
            long idx = params_index(&params, rhs);
            if (idx < 0) idx = 0;
            if ((size_t)idx < ev->args.n) VEC_PUSH(&lits, ev->args.v[idx]);
            else unresolved = true;
        } else {
            unresolved = true;
        }
        free(rhs);
    }
    pyre_iter_free(it);
    if (lits.n > 0 && !unresolved) {
        for (size_t i = 0; i < lits.n; i++) VEC_PUSH(&types, lits.v[i]);
        sort_unique(&types);
        have_types = true;
    }
    fa = pyre_findall(pyre_cached("->\\s*sub_type\\s*=\\s*(0[xX][0-9a-fA-F]+|\\d+)\\s*;", 0), text, 0, PYRE_END);
    for (size_t i = 0; i < fa.n; i++) {
        int64_t v;
        if (!util_py_int(fa.v[i * (size_t)fa.width], 0, &v)) {
            *err = "ValueError";
            pyre_findall_free(&fa);
            goto fail;
        }
        VEC_PUSH(&subs, v);
    }
    pyre_findall_free(&fa);
    sort_unique(&subs);
    /* a `sub_type` the set function copies from one of its parameters is the spawn's argument for it */
    it = pyre_finditer(pyre_cached("->\\s*sub_type\\s*=\\s*([^;]+);", 0), text, 0, PYRE_END);
    while ((tm = pyre_iter_next(it)) != NULL) {
        char *g = pyre_m_group(tm, 1);
        char *rhs = util_py_strip(g);
        long idx;
        free(g);
        pyre_match_free(tm);
        if (is_number_text(rhs)) {
            int64_t v;
            if (!util_py_int(rhs, 0, &v)) {
                *err = "ValueError";
                free(rhs);
                pyre_iter_free(it);
                goto fail;
            }
            VEC_PUSH(&sub_vals, v);
        } else if ((idx = params_index(&params, rhs)) >= 0 && (size_t)idx < ev->args.n) {
            VEC_PUSH(&sub_vals, ev->args.v[idx]);
        } else {
            sub_vals.n = 0;
            free(rhs);
            break;
        }
        free(rhs);
    }
    pyre_iter_free(it);
    if (sub_vals.n > 0) {
        subs.n = 0;
        for (size_t i = 0; i < sub_vals.n; i++) VEC_PUSH(&subs, sub_vals.v[i]);
        sort_unique(&subs);
    }
    if (have_types) {
        extra[nextra].name = "type";
        extra[nextra].vals = types.v;
        extra[nextra].n = types.n;
        bindings[nextra] = extra[nextra];
        nextra++;
    }
    if (subs.n > 0) {
        extra[nextra].name = "sub_type";
        extra[nextra].vals = subs.v;
        extra[nextra].n = subs.n;
        bindings[nextra] = extra[nextra];
        nextra++;
    }
    tm = pyre_search(pyre_cached("jmp_addr\\s*=\\s*(\\w+)\\s*;", 0), text, 0, PYRE_END);
    if (!tm) goto done;
    wfn = pyre_m_group(tm, 1);
    pyre_match_free(tm);

    move_catalog_collected_init(&sub);
    move_catalog_collect_opts_init(&so);
    so.extra = nextra ? extra : NULL;
    so.nextra = nextra;
    so.bindings = nextra ? bindings : NULL;
    so.nbindings = nextra;
    so.effect_prefix = prefix;
    so.depth = depth + 1;
    so.visited_effects = visited;
    so.standard = standard;
    so.read_tables = read_tables;
    so.level_map = level_map;
    so.nlevel_map = nlevel_map;
    combo = ev->ver;
    roots[0] = wfn;
    ok = move_catalog_dfs_collect(roots, 1, eff_src, defs, &combo, 1, &so, &sub, err);
    free(wfn);
    if (!ok) {
        move_catalog_collected_free(&sub);
        goto fail;
    }
    for (size_t i = 0; i < sub.effect_events.n; i++) VEC_PUSH(&out->effect_events, sub.effect_events.v[i]);
    VEC_FREE(&sub.effect_events);
    for (size_t i = 0; i < sub.funcs_seen.n; i++) strlist_push(&out->funcs_seen, sub.funcs_seen.v[i]);
    {
        size_t pos = 0;
        const char *k;
        SmapVal v;
        while (smap_next(&sub.texts, &pos, &k, &v)) {
            texts_put(&out->texts, k, v.p); /* the text moves to out */
        }
        smap_free(&sub.texts);
        smap_init(&sub.texts);
    }
    move_catalog_collected_free(&sub);
done:
    free(prefix);
    free(text);
    strlist_free(&params);
    VEC_FREE(&lits);
    VEC_FREE(&types);
    VEC_FREE(&subs);
    VEC_FREE(&sub_vals);
    return true;
fail:
    free(prefix);
    free(text);
    strlist_free(&params);
    VEC_FREE(&lits);
    VEC_FREE(&types);
    VEC_FREE(&subs);
    VEC_FREE(&sub_vals);
    return false;
}

/* ---- _version_set ---- */

void move_catalog_version_set_free(McVersionSet *s)
{
    move_catalog_versions_free(&s->versions);
    VEC_FREE(&s->combos);
}

static McVersion make_version(const char *key, const char *label)
{
    McVersion v;
    memset(&v, 0, sizeof v);
    v.key = util_xstrdup(key);
    v.label = util_xstrdup(label);
    return v;
}

static McVersion strength_version(int lv, int pk, const char *key_or_null, const char *label_or_null)
{
    char key[8], label[48];
    McVersion v;
    CVer c;
    snprintf(key, sizeof key, "%c%c", lv ? 'H' : 'L', pk == 0 ? 'P' : 'K');
    snprintf(label, sizeof label, "%s %s (%s)", lv ? "Heavy" : "Light", pk == 0 ? "Punch" : "Kick", key);
    v = make_version(key_or_null ? key_or_null : key, label_or_null ? label_or_null : label);
    c.level = lv;
    c.pk = pk;
    VEC_PUSH(&v.combos, c);
    return v;
}

McVersionSet move_catalog_version_set(bool uses_level, bool uses_pk, uint32_t pks)
{
    McVersionSet out;
    int pk_vals[2];
    int npk = 0;
    memset(&out, 0, sizeof out);
    if (pks & 1u) pk_vals[npk++] = 0;
    if (pks & 2u) pk_vals[npk++] = 1;
    if (npk == 0) {
        pk_vals[0] = 0;
        pk_vals[1] = 1;
        npk = 2;
    }
    for (int lv = 0; lv < 2; lv++) {
        for (int k = 0; k < npk; k++) {
            CVer c;
            c.level = lv;
            c.pk = pk_vals[k];
            VEC_PUSH(&out.combos, c);
        }
    }
    if (!uses_level && !uses_pk) {
        McVersion v = make_version("*", "All versions");
        for (size_t i = 0; i < out.combos.n; i++) VEC_PUSH(&v.combos, out.combos.v[i]);
        VEC_PUSH(&out.versions, v);
        return out;
    }
    if (uses_pk && npk > 1) {
        /* punch and kick are different versions */
        if (uses_level) {
            for (int k = 0; k < npk; k++)
                for (int lv = 0; lv < 2; lv++) {
                    McVersion v = strength_version(lv, pk_vals[k], NULL, NULL);
                    VEC_PUSH(&out.versions, v);
                }
        } else {
            for (int k = 0; k < npk; k++) {
                McVersion v = make_version(pk_vals[k] == 0 ? "P" : "K", pk_vals[k] == 0 ? "Punch" : "Kick");
                for (size_t i = 0; i < out.combos.n; i++)
                    if (out.combos.v[i].pk == pk_vals[k]) VEC_PUSH(&v.combos, out.combos.v[i]);
                VEC_PUSH(&out.versions, v);
            }
        }
        return out;
    }
    /* strength only (or the button type is fixed by the command) */
    for (int lv = 0; lv < 2; lv++) {
        McVersion v;
        char btn[4];
        if (npk == 1) {
            char label[48];
            snprintf(btn, sizeof btn, "%c%c", lv ? 'H' : 'L', pk_vals[0] == 0 ? 'P' : 'K');
            snprintf(label, sizeof label, "%s %s (%s)", lv ? "Heavy" : "Light", pk_vals[0] == 0 ? "Punch" : "Kick", btn);
            v = make_version(btn, label);
        } else {
            v = make_version(lv ? "H" : "L", lv ? "Heavy (HP/HK)" : "Light (LP/LK)");
        }
        for (size_t i = 0; i < out.combos.n; i++)
            if (out.combos.v[i].level == lv) VEC_PUSH(&v.combos, out.combos.v[i]);
        VEC_PUSH(&out.versions, v);
    }
    return out;
}

const char *move_catalog_version_key_for_combo(const McVersion *versions, size_t nversions, CVer combo)
{
    for (size_t i = 0; i < nversions; i++)
        for (size_t k = 0; k < versions[i].combos.n; k++)
            if (versions[i].combos.v[k].level == combo.level && versions[i].combos.v[k].pk == combo.pk) return versions[i].key;
    return "*";
}

/* ---- _ck_level_map, _entry_type_and_levels ---- */

void move_catalog_level_map_free(McLevelMap *m)
{
    VEC_FREE(&m->map);
    m->is_none = false;
}

/* The routines of the same file that `name` calls, and theirs, in order of discovery: `called` of the Python, starting with `name`. */
StrList move_catalog_called_functions(const McSrc *src, const char *name)
{
    StrList called = {0};
    strlist_push(&called, name);
    for (size_t i = 0; i < called.n; i++) {
        const CFunc *f = csrc_func_get(&src->funcs, called.v[i]);
        StrList refs;
        if (!f) util_die("KeyError: %s", called.v[i]);
        refs = csrc_referenced_functions(f, &src->funcs, &src->tables, NULL, 0, NULL, NULL, 0);
        for (size_t r = 0; r < refs.n; r++) {
            bool seen = false;
            for (size_t k = 0; k < called.n; k++)
                if (!strcmp(called.v[k], refs.v[r])) seen = true;
            if (!seen) strlist_push(&called, refs.v[r]);
        }
        strlist_free(&refs);
    }
    return called;
}

typedef struct {
    CVer ver;
    bool has_none;
    McIntVec vals; /* distinct, in insertion order */
} LevelSet;

static McCkLevelMapFn ck_level_map_override;
void move_catalog_set_ck_level_map_override(McCkLevelMapFn fn) { ck_level_map_override = fn; }

/* The line of the check asks for both buttons of the pair, as stare_ck's `if( pl_w->com_w0.sw == KEY_PUNCH )
 * pl_w->atck_level = 2` (src/s_pl2d.c): a level of LP+HP, which is no level of the LP or the HP version. */
static bool both_buttons_line(const CFunc *fn, int64_t line)
{
    for (size_t i = 0; i < fn->lines.n; i++)
        if (fn->lines.v[i].line == line)
            return csrc_re_search("\\bsw\\s*==\\s*KEY_(?:PUNCH|KICK)\\s*\\)", 0, fn->lines.v[i].text);
    return false;
}

bool move_catalog_ck_level_map(const McSrc *src, const McDefs *defs, const char *ck_name, McLevelMap *out, const char **err)
{
    if (ck_level_map_override) return ck_level_map_override(src, defs, ck_name, out, err);
    const CFunc *fn = csrc_func_get(&src->funcs, ck_name);
    CVer combos[4];
    CWalkerOpts wo;
    CWalker *w;
    CEventVec evs;
    VEC(LevelSet) levels = {0};
    StrList called;
    bool none = false;
    const char *dummy = NULL;
    if (!err) err = &dummy;
    memset(out, 0, sizeof *out);
    if (!fn) return true; /* {} */
    for (int lv = 0; lv < 2; lv++)
        for (int pk = 0; pk < 2; pk++) {
            combos[lv * 2 + pk].level = lv;
            combos[lv * 2 + pk].pk = pk;
        }
    memset(&wo, 0, sizeof wo);
    wo.defs = &defs->values;
    wo.versions = combos;
    wo.nversions = 4;
    wo.track_level = true;
    w = csrc_walker_new(&wo);
    if (!csrc_walker_walk(w, fn, NULL, 0, &evs, err)) {
        csrc_walker_free(w);
        return false;
    }
    for (size_t i = 0; i < evs.n; i++) {
        const CEvent *ev = &evs.v[i];
        LevelSet *ls = NULL;
        if (strcmp(ev->kind, "level") != 0) continue;
        if (!strcmp(ev->func, fn->name) && both_buttons_line(fn, ev->line)) continue;
        for (size_t k = 0; k < levels.n; k++)
            if (levels.v[k].ver.level == ev->ver.level && levels.v[k].ver.pk == ev->ver.pk) ls = &levels.v[k];
        if (!ls) {
            LevelSet fresh;
            memset(&fresh, 0, sizeof fresh);
            fresh.ver = ev->ver;
            VEC_PUSH(&levels, fresh);
            ls = &levels.v[levels.n - 1];
        }
        if (!strcmp(ev->name, "unknown")) {
            ls->has_none = true;
        } else {
            bool have = false;
            for (size_t k = 0; k < ls->vals.n; k++)
                if (ls->vals.v[k] == ev->value) have = true;
            if (!have) VEC_PUSH(&ls->vals, ev->value);
        }
    }
    csrc_events_free(&evs);
    csrc_walker_free(w);
    called = move_catalog_called_functions(src, fn->name);
    for (size_t i = 1; i < called.n && !none; i++) {
        const CFunc *f = csrc_func_get(&src->funcs, called.v[i]);
        char *t = csrc_func_text(f);
        if (csrc_re_search("\\batck_level\\s*=(?!=)", 0, t)) none = true;
        free(t);
    }
    strlist_free(&called);
    for (size_t k = 0; k < levels.n && !none; k++) {
        size_t count = levels.v[k].vals.n + (levels.v[k].has_none ? 1 : 0);
        if (count != 1 || levels.v[k].has_none) {
            none = true;
        } else {
            CLevelEntry e;
            e.ver = levels.v[k].ver;
            e.level = levels.v[k].vals.v[0];
            VEC_PUSH(&out->map, e);
        }
    }
    for (size_t k = 0; k < levels.n; k++) VEC_FREE(&levels.v[k].vals);
    VEC_FREE(&levels);
    if (none) {
        VEC_FREE(&out->map);
        out->is_none = true;
    }
    return true;
}

bool move_catalog_entry_type_and_levels(const McSrc *src, const McDefs *defs, const int64_t *sp_types, size_t ntypes, bool *has_type,
                                        int64_t *type, McLevelMap *levels, const char **err)
{
    McCommandInfoVec infos = move_catalog_parse_command_infos(src->stripped, defs, &src->funcs);
    memset(levels, 0, sizeof *levels);
    for (size_t i = 0; i < ntypes; i++) {
        for (size_t k = 0; k < infos.n; k++) {
            const McCommandInfo *c = &infos.v[k];
            if (!c->has_sp_type || c->sp_type != sp_types[i]) continue;
            *has_type = true;
            *type = sp_types[i];
            if (c->func[0]) {
                bool ok = move_catalog_ck_level_map(src, defs, c->func, levels, err);
                move_catalog_command_infos_free(&infos);
                return ok;
            }
            move_catalog_command_infos_free(&infos);
            return true;
        }
    }
    move_catalog_command_infos_free(&infos);
    *has_type = ntypes > 0;
    *type = ntypes > 0 ? sp_types[0] : 0;
    return true;
}
