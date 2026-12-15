/* Tests of the second half of move_catalog (tools/move_editor/move_catalog.py from `_derive_move` to the end):
 * move_catalog_derive.c, move_catalog_build.c and move_catalog_ovr.c.
 *
 * The fixed cases are in move_catalog2_cases.inc, which handoff/py/catalog2_cases.py writes from the real move_catalog.py: the hand
 * texts of tools/move_editor/test_catalog_forms.py, hand-made inputs, real files of src/ and real characters, with the Python's
 * result in the line format of lib/dump_catalog2.c. Each case is run here and printed through the same printers, and the text is
 * compared with the Python's. The arguments of a case are one JSON object:
 *   _derive_move        the hand text, defs of cid; key, roots, sp_types, command [notation, pks, hyper, air], form_env
 *   _overwritten_atck   the hand text or the file; fn, local (the names `local` holds; null: the source's functions)
 *   _stance_states      states, walks [[stance, states]], complete [[stance, bool]]
 *   _stance_hits        hits [[id, hit]], walks [[stance, [[id, hit]]]], complete
 *   _add_vc_states      states, vc
 *   _order_hits         defs of cid; hits
 *   _form_reach         the file, defs of cid; cfg {var, default, forms [[id, value, name, short, enter, enter_setup]]}
 *   _entry_signature    m (a move)
 *   _override_versions  move, entry, field
 *   ops                 move, ops [["state" | "hit", entry]]: _add_state and _add_hit_row in turn, then the move
 *   apply_overrides     char, moves, overrides: the catalog of those moves after apply_overrides
 *   build_catalog       cid; use_overrides, overrides (absent: None), actions (true: the character's actions), keys (the moves
 *                       printed)
 *   overrides           steps ["raw", cid, text], ["load", cid], ["save", cid, data], ["dump", data] in a scratch folder of
 *                       test_tmp(), then the files it holds
 * After the cases, the tests of test_catalog_forms.py that Task 10 left are ported by hand: they read the catalogs and the moves the
 * cases built (by label) and check what the Python test checks. No test reads handoff/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "fixtures/dump_catalog2.h"
#include "fixtures/dump_walk.h"
#include "move_catalog.h"
#include "move_catalog_src.h"
#include "pyjson.h"
#include "test.h"
#include "util.h"

#include "move_catalog2_cases.inc"


/* ---- JSON access ---- */

static const PyJson *jget(const PyJson *o, const char *k)
{
    const PyJson *v = pyjson_obj_get(o, k);
    if (!v) util_die("test_move_catalog2: the key %s is missing", k);
    return v;
}

static char *jstr(const PyJson *v)
{
    if (pyjson_type(v) != PYJSON_STRING) util_die("test_move_catalog2: a string was expected");
    return util_xstrndup(pyjson_get_str(v), pyjson_get_strlen(v));
}

static int64_t jint(const PyJson *v)
{
    if (pyjson_type(v) == PYJSON_BOOL) return pyjson_get_bool(v) ? 1 : 0;
    return pyjson_get_int(v);
}

static bool jbool(const PyJson *v)
{
    return pyjson_get_bool(v);
}

static bool jnull(const PyJson *v)
{
    return pyjson_type(v) == PYJSON_NULL;
}

static StrList jstrlist(const PyJson *arr)
{
    StrList l;
    memset(&l, 0, sizeof l);
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) strlist_push(&l, pyjson_get_str(pyjson_arr_get(arr, i)));
    return l;
}

static McIntVec jintvec(const PyJson *arr)
{
    McIntVec v;
    memset(&v, 0, sizeof v);
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) VEC_PUSH(&v, jint(pyjson_arr_get(arr, i)));
    return v;
}

static uint32_t jpks(const PyJson *arr)
{
    uint32_t m = 0;
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) {
        int64_t p = jint(pyjson_arr_get(arr, i));
        if (p != 0 && p != 1) util_die("test_move_catalog2: a button type that is not 0 or 1");
        m |= 1u << p;
    }
    return m;
}

static CVer jver(const PyJson *pair)
{
    CVer v;
    v.level = (int)jint(pyjson_arr_get(pair, 0));
    v.pk = (int)jint(pyjson_arr_get(pair, 1));
    return v;
}

static McCommand jcmd(const PyJson *c, size_t off)
{
    McCommand r;
    r.notation = jstr(pyjson_arr_get(c, off));
    r.pks = jpks(pyjson_arr_get(c, off + 1));
    r.is_hyper = jbool(pyjson_arr_get(c, off + 2));
    r.is_air = jbool(pyjson_arr_get(c, off + 3));
    return r;
}

static McState *jstate(const PyJson *e)
{
    const PyJson *hs = jget(e, "hits"), *tg = jget(e, "tags");
    McState *s = move_catalog_state_new(jint(jget(e, "group")), jint(jget(e, "anim")));
    StrList vs = jstrlist(jget(e, "versions"));
    free(s->label);
    s->label = jstr(jget(e, "label"));
    s->funcs = jstrlist(jget(e, "funcs"));
    for (size_t j = 0; j < vs.n; j++) move_catalog_strset_add(&s->versions, vs.v[j]);
    strlist_free(&vs);
    for (size_t j = 0; j < pyjson_obj_len(hs); j++) {
        char *hk = util_xstrndup(pyjson_obj_key(hs, j), pyjson_obj_keylen(hs, j));
        McIntVec *dst = move_catalog_hitmap_setdefault(&s->hits, hk);
        McIntVec ids = jintvec(pyjson_obj_val(hs, j));
        for (size_t q = 0; q < ids.n; q++) VEC_PUSH(dst, ids.v[q]);
        VEC_FREE(&ids);
        free(hk);
    }
    s->effect = jbool(jget(e, "effect"));
    for (size_t j = 0; j < pyjson_arr_len(tg); j++) {
        const PyJson *t = pyjson_arr_get(tg, j);
        CTag ct;
        ct.name = jstr(pyjson_arr_get(t, 0));
        ct.value = jint(pyjson_arr_get(t, 1));
        VEC_PUSH(&s->tags, ct);
    }
    s->custom_label = jbool(jget(e, "custom_label"));
    free(s->stance);
    s->stance = jstr(jget(e, "stance"));
    s->vc_only = jbool(jget(e, "vc_only"));
    return s;
}

static McHit *jhit(const PyJson *e)
{
    McHit *h = move_catalog_hit_new(jint(jget(e, "atck_no")));
    StrList vs = jstrlist(jget(e, "versions"));
    for (size_t j = 0; j < vs.n; j++) move_catalog_strset_add(&h->versions, vs.v[j]);
    strlist_free(&vs);
    free(h->label);
    h->label = jstr(jget(e, "label"));
    free(h->sym);
    h->sym = jstr(jget(e, "sym"));
    free(h->note);
    h->note = jstr(jget(e, "note"));
    h->variable_counter = jbool(jget(e, "variable_counter"));
    h->effect = jbool(jget(e, "effect"));
    free(h->stance);
    h->stance = jstr(jget(e, "stance"));
    h->vc_only = jbool(jget(e, "vc_only"));
    return h;
}

static McMove *jmove(const PyJson *m)
{
    char *key = jstr(jget(m, "key")), *name = jstr(jget(m, "name"));
    McMove *mv = move_catalog_move_new(key, name);
    const PyJson *a;
    free(key);
    free(name);
    free(mv->command);
    mv->command = jstr(jget(m, "command"));
    free(mv->kind);
    mv->kind = jstr(jget(m, "kind"));
    mv->sp_types = jintvec(jget(m, "sp_types"));
    a = jget(m, "versions");
    for (size_t i = 0; i < pyjson_arr_len(a); i++) {
        const PyJson *e = pyjson_arr_get(a, i);
        McVersion v;
        const PyJson *cs = jget(e, "combos");
        memset(&v, 0, sizeof v);
        v.key = jstr(jget(e, "key"));
        v.label = jstr(jget(e, "label"));
        for (size_t j = 0; j < pyjson_arr_len(cs); j++) {
            CVer cv = jver(pyjson_arr_get(cs, j));
            VEC_PUSH(&v.combos, cv);
        }
        VEC_PUSH(&mv->versions, v);
    }
    a = jget(m, "states");
    for (size_t i = 0; i < pyjson_arr_len(a); i++) {
        McState *s = jstate(pyjson_arr_get(a, i));
        VEC_PUSH(&mv->states, s);
    }
    a = jget(m, "hits");
    for (size_t i = 0; i < pyjson_arr_len(a); i++) {
        McHit *h = jhit(pyjson_arr_get(a, i));
        VEC_PUSH(&mv->hits, h);
    }
    a = jget(m, "timers");
    for (size_t i = 0; i < pyjson_arr_len(a); i++) {
        const PyJson *e = pyjson_arr_get(a, i), *vals = jget(e, "values");
        char *func = jstr(jget(e, "func")), *field = jstr(jget(e, "field_name")), *text = jstr(jget(e, "text"));
        McTimer *t = move_catalog_timer_new(func, jint(jget(e, "line")), field, text);
        for (size_t j = 0; j < pyjson_obj_len(vals); j++) {
            char *vk = util_xstrndup(pyjson_obj_key(vals, j), pyjson_obj_keylen(vals, j));
            move_catalog_keyint_set(&t->values, vk, jint(pyjson_obj_val(vals, j)));
            free(vk);
        }
        free(func);
        free(field);
        free(text);
        VEC_PUSH(&mv->timers, t);
    }
    mv->notes = jstrlist(jget(m, "notes"));
    mv->alt_commands = jstrlist(jget(m, "alt_commands"));
    if (!jnull(jget(m, "form"))) mv->form = jstr(jget(m, "form"));
    free(mv->form_label);
    mv->form_label = jstr(jget(m, "form_label"));
    mv->funcs_seen = jstrlist(jget(m, "funcs_seen"));
    mv->hit_from_mark = jbool(jget(m, "hit_from_mark"));
    a = jget(m, "start_routine_2");
    for (size_t j = 0; j < pyjson_obj_len(a); j++) {
        char *k = util_xstrndup(pyjson_obj_key(a, j), pyjson_obj_keylen(a, j));
        const PyJson *v = pyjson_obj_val(a, j);
        move_catalog_optmap_set(&mv->start_routine_2, k, !jnull(v), jnull(v) ? 0 : jint(v));
        free(k);
    }
    a = jget(m, "version_levels");
    for (size_t j = 0; j < pyjson_obj_len(a); j++) {
        char *k = util_xstrndup(pyjson_obj_key(a, j), pyjson_obj_keylen(a, j));
        move_catalog_keyint_set(&mv->version_levels, k, jint(pyjson_obj_val(a, j)));
        free(k);
    }
    mv->super_freeze = jbool(jget(m, "super_freeze"));
    return mv;
}

static void intmap(const PyJson *o, StrMap *m)
{
    smap_init(m);
    for (size_t i = 0; i < pyjson_obj_len(o); i++) {
        char *k = util_xstrndup(pyjson_obj_key(o, i), pyjson_obj_keylen(o, i));
        smap_set(m, k, smap_val_i(jint(pyjson_obj_val(o, i))));
        free(k);
    }
}

/* ---- one call ---- */

static McStanceWalks jwalks(const PyJson *walks, const PyJson *complete, bool hits)
{
    McStanceWalks w;
    memset(&w, 0, sizeof w);
    if (pyjson_arr_len(walks) != pyjson_arr_len(complete)) util_die("test_move_catalog2: `walks` and `complete` differ in length");
    for (size_t i = 0; i < pyjson_arr_len(walks); i++) {
        const PyJson *e = pyjson_arr_get(walks, i), *c = pyjson_arr_get(complete, i), *items = pyjson_arr_get(e, 1);
        McStanceWalk sw;
        memset(&sw, 0, sizeof sw);
        sw.stance = pyjson_get_str(pyjson_arr_get(e, 0));
        if (strcmp(sw.stance, pyjson_get_str(pyjson_arr_get(c, 0)))) util_die("test_move_catalog2: `walks` and `complete` differ in order");
        sw.complete = jbool(pyjson_arr_get(c, 1));
        for (size_t j = 0; j < pyjson_arr_len(items); j++) {
            const PyJson *it = pyjson_arr_get(items, j);
            if (hits) {
                McHit *h = jhit(pyjson_arr_get(it, 1));
                if (h->atck_no != jint(pyjson_arr_get(it, 0))) util_die("test_move_catalog2: a hit keyed by another id");
                VEC_PUSH(&sw.hits, h);
            } else {
                McState *s = jstate(it);
                VEC_PUSH(&sw.states, s);
            }
        }
        VEC_PUSH(&w, sw);
    }
    return w;
}

static void put_raised(StrBuf *out, const char *err)
{
    const char *colon = strstr(err, ": ");
    sb_puts(out, "= raised ");
    if (colon) {
        sb_putn(out, err, (size_t)(colon - err) + 2);
        dump_walk_put_q(out, colon + 2);
    } else {
        sb_puts(out, err);
    }
    sb_putc(out, '\n');
}

static void put_ints_line(StrBuf *out, const int64_t *v, size_t n)
{
    sb_puts(out, "= [");
    for (size_t i = 0; i < n; i++) sb_printf(out, "%s%lld", i ? " " : "", (long long)v[i]);
    sb_puts(out, "]\n");
}

static void put_names_line(StrBuf *out, const StrList *l)
{
    sb_puts(out, "= [");
    for (size_t i = 0; i < l->n; i++) {
        if (i) sb_putc(out, ' ');
        dump_walk_put_q(out, l->v[i]);
    }
    sb_puts(out, "]\n");
}


/* ---- the texts of a case, and what the cases load and build ---- */

static char *joined(const char *const *parts)
{
    StrBuf sb;
    if (!parts) return NULL;
    sb_init(&sb);
    for (size_t i = 0; parts[i]; i++) sb_puts(&sb, parts[i]);
    return sb.s;
}

static PyJson *json_of(const char *text)
{
    char *jerr = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &jerr);
    if (!v) util_die("test_move_catalog2: %s", jerr);
    return v;
}

static McDefs *g_defs[64];

static const McDefs *defs_of(int cid)
{
    if (cid < 0 || cid >= 64) util_die("test_move_catalog2: no defs for %d", cid);
    if (!g_defs[cid]) g_defs[cid] = move_catalog_src_parse_defs(test_root(), cid);
    return g_defs[cid];
}

typedef struct {
    char *name;
    McSrc *src;
} FileEnt;
static FileEnt g_files[8];
static size_t g_nfiles;

static const McSrc *file_src(const char *name)
{
    char *leaf, *path;
    for (size_t i = 0; i < g_nfiles; i++)
        if (!strcmp(g_files[i].name, name)) return g_files[i].src;
    if (g_nfiles == sizeof g_files / sizeof g_files[0]) util_die("test_move_catalog2: too many files");
    leaf = util_path_join("src", name);
    path = util_path_join(test_root(), leaf);
    g_files[g_nfiles].name = util_xstrdup(name);
    g_files[g_nfiles].src = move_catalog_src_load(path);
    if (!g_files[g_nfiles].src) util_die("test_move_catalog2: cannot load %s", path);
    free(path);
    free(leaf);
    return g_files[g_nfiles++].src;
}

/* The catalogs of the build_catalog cases and the moves of the _derive_move cases, by the case's label. */
typedef struct {
    const char *label;
    McCatalog *cat;
    McMove *move;
} Built;
static VEC(Built) g_built;

static void keep_built(const char *label, McCatalog *cat, McMove *move)
{
    Built b;
    b.label = label;
    b.cat = cat;
    b.move = move;
    VEC_PUSH(&g_built, b);
}

static const Built *built_of(const char *label)
{
    for (size_t i = 0; i < g_built.n; i++)
        if (!strcmp(g_built.v[i].label, label)) return &g_built.v[i];
    return NULL;
}

/* The catalog of a build_catalog case; NULL (a failed check) when the case built none. */
static const McCatalog *cat_of(const char *label)
{
    const Built *b = built_of(label);
    if (!b || !b->cat) {
        printf("  no catalog for the case %s\n", label);
        CHECK(b && b->cat);
        return NULL;
    }
    return b->cat;
}

static const McMove *mv(const char *label, const char *key)
{
    const McCatalog *c = cat_of(label);
    const McMove *m = c ? move_catalog_catalog_move_by_key(c, key) : NULL;
    if (c && !m) {
        printf("  no move %s in the case %s\n", key, label);
        CHECK(m != NULL);
    }
    return m;
}

/* The move of a _derive_move case. */
static const McMove *derived(const char *label)
{
    const Built *b = built_of(label);
    if (!b || !b->move) {
        printf("  no move for the case %s\n", label);
        CHECK(b && b->move);
        return NULL;
    }
    return b->move;
}

/* ---- running a case ---- */

static int i64_cmp(const void *x, const void *y)
{
    int64_t p = *(const int64_t *)x, q = *(const int64_t *)y;
    return p < q ? -1 : p > q;
}

static void put_q_line(StrBuf *out, const char *head, const char *s)
{
    sb_puts(out, head);
    dump_walk_put_q(out, s);
    sb_putc(out, '\n');
}

static void put_err_q(StrBuf *out, const char *err)
{
    const char *colon = strstr(err, ": ");
    if (!colon) util_die("test_move_catalog2: an error without a name: %s", err);
    sb_putn(out, err, (size_t)(colon - err) + 2);
    dump_walk_put_q(out, colon + 2);
}

static McStatePtrs jstates(const PyJson *arr)
{
    McStatePtrs v;
    memset(&v, 0, sizeof v);
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) {
        McState *s = jstate(pyjson_arr_get(arr, i));
        VEC_PUSH(&v, s);
    }
    return v;
}

static void put_states(StrBuf *out, McStatePtrs *v)
{
    sb_printf(out, "= %zu\n", v->n);
    for (size_t i = 0; i < v->n; i++) {
        dump_catalog2_put_state(out, "", v->v[i]);
        move_catalog_state_free(v->v[i]);
    }
    VEC_FREE(v);
}

static McForms *jforms(const PyJson *cj)
{
    const PyJson *fl = jget(cj, "forms");
    McForms *cfg = util_xcalloc(1, sizeof *cfg);
    cfg->var = jstr(jget(cj, "var"));
    cfg->default_form = jstr(jget(cj, "default"));
    for (size_t i = 0; i < pyjson_arr_len(fl); i++) {
        const PyJson *e = pyjson_arr_get(fl, i);
        McFormInfo fi;
        fi.id = jstr(pyjson_arr_get(e, 0));
        fi.value = jint(pyjson_arr_get(e, 1));
        fi.name = jstr(pyjson_arr_get(e, 2));
        fi.short_name = jstr(pyjson_arr_get(e, 3));
        fi.enter = jstr(pyjson_arr_get(e, 4));
        fi.enter_setup = jstr(pyjson_arr_get(e, 5));
        VEC_PUSH(&cfg->forms, fi);
    }
    return cfg;
}

static McActions actions_of(int cid)
{
    CharSourceData cd;
    char *lerr = NULL;
    McActions acts;
    memset(&acts, 0, sizeof acts);
    if (!c_data_load_character(test_root(), cid, &cd, &lerr)) util_die("load_character(%02x): %s", (unsigned)cid, lerr ? lerr : "");
    for (size_t a = 0; a < cd.actions.n; a++) {
        McAction ma;
        SmapVal sv;
        const CharSequence *seq = smap_get(&cd.sequences, cd.actions.v[a].seq_name, &sv) ? sv.p : NULL;
        ma.group = cd.actions.v[a].group;
        ma.anim = cd.actions.v[a].anim_idx;
        ma.seq_name = util_xstrdup(cd.actions.v[a].seq_name);
        ma.comment = util_xstrdup(seq && seq->comment ? seq->comment : "");
        VEC_PUSH(&acts, ma);
    }
    c_data_free(&cd);
    return acts;
}

static void run_build(const Mc2Case *tc, const PyJson *a, StrBuf *out)
{
    char *odir = move_catalog_override_dir(test_root()), *err = NULL;
    const PyJson *keys = jget(a, "keys");
    bool with_actions = jbool(jget(a, "actions"));
    McActions acts;
    McCatalog *cat;
    memset(&acts, 0, sizeof acts);
    if (with_actions) acts = actions_of(tc->cid);
    cat = move_catalog_build_catalog(test_root(), tc->cid, with_actions ? &acts : NULL, jbool(jget(a, "use_overrides")),
                                     pyjson_obj_get(a, "overrides"), odir, &err);
    if (!cat) {
        sb_puts(out, "= raised ");
        put_err_q(out, err);
        sb_putc(out, '\n');
        free(err);
    } else {
        sb_printf(out, "catalog char=%02x moves=%zu overrides_used=%s\n", (unsigned)cat->char_id, cat->moves.n, cat->overrides_used ? "T" : "F");
        dump_catalog2_put_forms(out, cat->forms);
        sb_puts(out, "keys [");
        for (size_t i = 0; i < cat->moves.n; i++) {
            if (i) sb_putc(out, ' ');
            dump_walk_put_q(out, cat->moves.v[i]->key);
        }
        sb_puts(out, "]\n");
        for (size_t i = 0; i < pyjson_arr_len(keys); i++) {
            const char *k = pyjson_get_str(pyjson_arr_get(keys, i));
            const McMove *m = move_catalog_catalog_move_by_key(cat, k);
            if (m) dump_catalog2_put_move(out, m);
            else put_q_line(out, "move none ", k);
        }
    }
    keep_built(tc->label, cat, NULL);
    move_catalog_actions_free(&acts);
    free(odir);
}

/* Removes every file of the scratch folder of the override cases. */
static void clear_dir(const char *dir)
{
    StrList names = util_list_dir(dir, "*");
    for (size_t i = 0; i < names.n; i++) {
        char *p = util_path_join(dir, names.v[i]);
        if (remove(p) != 0) util_die("test_move_catalog2: cannot remove %s", p);
        free(p);
    }
    strlist_free(&names);
}

static void run_overrides(const PyJson *a, StrBuf *out)
{
    const PyJson *steps = jget(a, "steps");
    char *dir = util_path_join(test_tmp(), "move_catalog2_ovr");
    StrList names;
    if (!util_mkdirs(dir)) util_die("test_move_catalog2: cannot create %s", dir);
    clear_dir(dir);
    for (size_t i = 0; i < pyjson_arr_len(steps); i++) {
        const PyJson *st = pyjson_arr_get(steps, i);
        const char *kind = pyjson_get_str(pyjson_arr_get(st, 0));
        if (!strcmp(kind, "dump")) {
            char *t = move_catalog_dump_overrides(pyjson_arr_get(st, 1));
            put_q_line(out, "dump ", t);
            free(t);
            continue;
        }
        {
            int cid = (int)jint(pyjson_arr_get(st, 1));
            if (!strcmp(kind, "raw")) {
                char *p = move_catalog_override_path(dir, cid);
                const PyJson *t = pyjson_arr_get(st, 2);
                if (!util_write_bytes(p, pyjson_get_str(t), pyjson_get_strlen(t))) util_die("test_move_catalog2: cannot write %s", p);
                free(p);
                sb_printf(out, "raw %02x\n", (unsigned)cid);
            } else if (!strcmp(kind, "load")) {
                PyJson *d = move_catalog_load_overrides(dir, cid);
                char *t = move_catalog_dump_overrides(d), head[32];
                snprintf(head, sizeof head, "load %02x ", (unsigned)cid);
                put_q_line(out, head, t);
                free(t);
                pyjson_free(d);
            } else {
                StrList w;
                char *err = NULL;
                memset(&w, 0, sizeof w);
                sb_printf(out, "save %02x ", (unsigned)cid);
                if (move_catalog_save_overrides(dir, cid, pyjson_arr_get(st, 2), &w, &err)) {
                    sb_puts(out, "wrote=[");
                    for (size_t k = 0; k < w.n; k++) {
                        const char *b = strrchr(w.v[k], '/'), *b2 = strrchr(w.v[k], '\\');
                        if (b2 && (!b || b2 > b)) b = b2;
                        if (k) sb_putc(out, ' ');
                        dump_walk_put_q(out, b ? b + 1 : w.v[k]);
                    }
                    sb_putc(out, ']');
                } else {
                    sb_puts(out, "raised ");
                    put_err_q(out, err);
                    free(err);
                }
                sb_putc(out, '\n');
                strlist_free(&w);
            }
        }
    }
    names = util_list_dir(dir, "*");
    sb_puts(out, "files [");
    for (size_t k = 0; k < names.n; k++) {
        if (k) sb_putc(out, ' ');
        dump_walk_put_q(out, names.v[k]);
    }
    sb_puts(out, "]\n");
    for (size_t k = 0; k < names.n; k++) {
        char *p = util_path_join(dir, names.v[k]);
        size_t n;
        unsigned char *b = util_read_bytes(p, &n);
        if (!b) util_die("test_move_catalog2: cannot read %s", p);
        sb_puts(out, "file ");
        dump_walk_put_q(out, names.v[k]);
        put_q_line(out, " ", (const char *)b);
        free(b);
        free(p);
    }
    strlist_free(&names);
    clear_dir(dir);
    free(dir);
}

static void run_case(const Mc2Case *tc, StrBuf *out)
{
    char *atext = joined(tc->args);
    PyJson *a = json_of(atext);
    McSrc *own = NULL;
    const McSrc *src = NULL;
    const char *f = tc->fn;
    if (tc->text) {
        char *t = joined(tc->text);
        own = move_catalog_src_from_text(t, NULL);
        free(t);
        src = own;
    } else if (tc->file) {
        src = file_src(tc->file);
    }
    if (!strcmp(f, "_derive_move")) {
        StrList roots = jstrlist(jget(a, "roots"));
        McIntVec types = jintvec(jget(a, "sp_types"));
        McCommand cmd = jcmd(jget(a, "command"), 0);
        const PyJson *fe = jget(a, "form_env");
        char *key = jstr(jget(a, "key"));
        StrMap env;
        McMove *m = NULL;
        const char *err = NULL;
        if (!jnull(fe)) intmap(fe, &env);
        if (move_catalog_derive_move(key, (const char *const *)roots.v, roots.n, src, defs_of(tc->cid), types.v, types.n, &cmd,
                                     jnull(fe) ? NULL : &env, false, &m, &err)) {
            sb_puts(out, "= move\n");
            dump_catalog2_put_move(out, m);
        } else {
            sb_printf(out, "= raised %s\n", err);
        }
        keep_built(tc->label, NULL, m);
        if (!jnull(fe)) smap_free(&env);
        move_catalog_command_free(&cmd);
        VEC_FREE(&types);
        strlist_free(&roots);
        free(key);
    } else if (!strcmp(f, "_overwritten_atck")) {
        char *name = jstr(jget(a, "fn"));
        const PyJson *lj = jget(a, "local");
        StrMap local;
        SmapVal v;
        CLineSet r;
        if (!smap_get(&src->funcs, name, &v)) util_die("test_move_catalog2: no function %s", name);
        smap_init(&local);
        if (!jnull(lj))
            for (size_t i = 0; i < pyjson_arr_len(lj); i++) smap_set(&local, pyjson_get_str(pyjson_arr_get(lj, i)), smap_val_i(0));
        r = move_catalog_overwritten_atck(v.p, jnull(lj) ? &src->funcs : &local);
        if (r.n) qsort(r.v, r.n, sizeof r.v[0], i64_cmp);
        put_ints_line(out, r.v, r.n);
        VEC_FREE(&r);
        smap_free(&local);
        free(name);
    } else if (!strcmp(f, "_stance_states")) {
        McStatePtrs states = jstates(jget(a, "states"));
        McStanceWalks w = jwalks(jget(a, "walks"), jget(a, "complete"), false);
        move_catalog_stance_states(&states, w.v, w.n);
        put_states(out, &states);
        move_catalog_stance_walks_free(&w);
    } else if (!strcmp(f, "_stance_hits")) {
        const PyJson *ha = jget(a, "hits");
        McHitPtrs hits;
        McStanceWalks w = jwalks(jget(a, "walks"), jget(a, "complete"), true);
        memset(&hits, 0, sizeof hits);
        for (size_t i = 0; i < pyjson_arr_len(ha); i++) {
            McHit *h = jhit(pyjson_arr_get(pyjson_arr_get(ha, i), 1));
            VEC_PUSH(&hits, h);
        }
        move_catalog_stance_hits(&hits, w.v, w.n);
        sb_printf(out, "= %zu\n", hits.n);
        for (size_t i = 0; i < hits.n; i++) {
            char ind[32];
            snprintf(ind, sizeof ind, "%lld ", (long long)hits.v[i]->atck_no);
            dump_catalog2_put_hit(out, ind, hits.v[i]);
            move_catalog_hit_free(hits.v[i]);
        }
        VEC_FREE(&hits);
        move_catalog_stance_walks_free(&w);
    } else if (!strcmp(f, "_add_vc_states")) {
        McStatePtrs states = jstates(jget(a, "states")), vc = jstates(jget(a, "vc"));
        move_catalog_add_vc_states(&states, &vc);
        VEC_FREE(&vc);
        put_states(out, &states);
    } else if (!strcmp(f, "_order_hits")) {
        McIntVec hits = jintvec(jget(a, "hits"));
        McIntVec r = move_catalog_order_hits(hits.v, hits.n, defs_of(tc->cid));
        put_ints_line(out, r.v, r.n);
        VEC_FREE(&r);
        VEC_FREE(&hits);
    } else if (!strcmp(f, "_form_reach")) {
        McForms *cfg = jforms(jget(a, "cfg"));
        McFormReachVec r;
        const char *err = NULL;
        memset(&r, 0, sizeof r);
        if (move_catalog_form_reach(src, defs_of(tc->cid), cfg, tc->cid, &r, &err)) {
            sb_printf(out, "= %zu\n", r.n);
            for (size_t i = 0; i < r.n; i++) {
                sb_puts(out, "reach ");
                dump_walk_put_q(out, r.v[i].fid);
                sb_puts(out, " [");
                for (size_t k = 0; k < r.v[i].names.n; k++) {
                    if (k) sb_putc(out, ' ');
                    dump_walk_put_q(out, r.v[i].names.v[k]);
                }
                sb_puts(out, "]\n");
            }
        } else {
            sb_printf(out, "= raised %s\n", err);
        }
        move_catalog_form_reach_free(&r);
        move_catalog_forms_free(cfg);
    } else if (!strcmp(f, "_entry_signature")) {
        McMove *m = jmove(jget(a, "m"));
        char *sig = move_catalog_entry_signature(m);
        put_q_line(out, "= ", sig);
        free(sig);
        move_catalog_move_free(m);
    } else if (!strcmp(f, "_override_versions")) {
        McMove *m = jmove(jget(a, "move"));
        char *field = jstr(jget(a, "field")), *err = NULL;
        StrList r;
        memset(&r, 0, sizeof r);
        if (move_catalog_override_versions(m, jget(a, "entry"), field, &r, &err)) {
            put_names_line(out, &r);
        } else {
            put_raised(out, err);
            free(err);
        }
        strlist_free(&r);
        free(field);
        move_catalog_move_free(m);
    } else if (!strcmp(f, "ops")) {
        McMove *m = jmove(jget(a, "move"));
        const PyJson *ops = jget(a, "ops");
        for (size_t i = 0; i < pyjson_arr_len(ops); i++) {
            const PyJson *op = pyjson_arr_get(ops, i);
            const char *kind = pyjson_get_str(pyjson_arr_get(op, 0));
            char *err = NULL;
            bool ok = !strcmp(kind, "state") ? move_catalog_add_state(m, pyjson_arr_get(op, 1), &err)
                                             : move_catalog_add_hit_row(m, pyjson_arr_get(op, 1), &err);
            sb_printf(out, "op %s\n", kind);
            if (ok) {
                sb_puts(out, "= ok\n");
            } else {
                put_raised(out, err);
                free(err);
            }
        }
        sb_puts(out, "= move\n");
        dump_catalog2_put_move(out, m);
        move_catalog_move_free(m);
    } else if (!strcmp(f, "apply_overrides")) {
        int cid = (int)jint(jget(a, "char"));
        McCatalog *cat = move_catalog_catalog_new(cid);
        const PyJson *ms = jget(a, "moves");
        char *odir = move_catalog_override_dir(test_root()), *err = NULL;
        for (size_t i = 0; i < pyjson_arr_len(ms); i++) {
            McMove *m = jmove(pyjson_arr_get(ms, i));
            VEC_PUSH(&cat->moves, m);
        }
        if (move_catalog_apply_overrides(cat, odir, cid, jget(a, "overrides"), &err)) {
            sb_puts(out, "= ok\n");
            dump_catalog2_put_catalog(out, cat);
        } else {
            put_raised(out, err);
            free(err);
        }
        move_catalog_catalog_free(cat);
        free(odir);
    } else if (!strcmp(f, "build_catalog")) {
        run_build(tc, a, out);
    } else if (!strcmp(f, "overrides")) {
        run_overrides(a, out);
    } else {
        util_die("test_move_catalog2: no reader for %s", f);
    }
    if (own) move_catalog_src_free(own);
    pyjson_free(a);
    free(atext);
}

static void test_cases(void)
{
    size_t n = sizeof MC2_CASES / sizeof MC2_CASES[0];
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        const Mc2Case *tc = &MC2_CASES[i];
        int before = test_failures;
        char *want = joined(tc->expected);
        sb_clear(&sb);
        run_case(tc, &sb);
        CHECK_STR_EQ(sb.s, want);
        free(want);
        if (test_failures != before) printf("  case %zu: %s (%s)\n", i, tc->label, tc->fn);
    }
    sb_free(&sb);
}

/* ---- helpers of the hand-ported tests ---- */

static VEC(char *) g_keep; /* the strings the helpers return, freed at the end */

static const char *keep(char *s)
{
    VEC_PUSH(&g_keep, s);
    return s;
}

typedef struct {
    int64_t g, a;
    const char *stance;
} Ref;

static int ref_cmp(const void *x, const void *y)
{
    const Ref *p = x, *q = y;
    if (p->g != q->g) return p->g < q->g ? -1 : 1;
    if (p->a != q->a) return p->a < q->a ? -1 : 1;
    return strcmp(p->stance, q->stance);
}

/* "21,7 21,9" (or "21,7,ground 21,9,air" with the stance): the states of v whose effect flag is `eff` (-1: every state), sorted as
 * Python sorts the tuples when `sort`. */
static const char *refs_list(McState *const *v, size_t n, int eff, bool stance, bool sort)
{
    Ref *r = util_xcalloc(n + 1, sizeof *r);
    size_t k = 0;
    StrBuf sb;
    for (size_t i = 0; i < n; i++) {
        if (eff >= 0 && (int)v[i]->effect != eff) continue;
        r[k].g = v[i]->group;
        r[k].a = v[i]->anim;
        r[k].stance = v[i]->stance;
        k++;
    }
    if (sort) qsort(r, k, sizeof *r, ref_cmp);
    sb_init(&sb);
    for (size_t i = 0; i < k; i++) {
        sb_printf(&sb, "%s%lld,%lld", i ? " " : "", (long long)r[i].g, (long long)r[i].a);
        if (stance) sb_printf(&sb, ",%s", r[i].stance);
    }
    free(r);
    return keep(sb.s);
}

static const char *sfor(const McMove *m, const char *vkey, int air, bool vc, int eff, bool stance, bool sort)
{
    McStatePtrs v = move_catalog_move_states_for(m, vkey, air, vc);
    const char *s = refs_list(v.v, v.n, eff, stance, sort);
    VEC_FREE(&v);
    return s;
}

static const char *sall(const McMove *m, int eff, bool stance, bool sort)
{
    return refs_list(m->states.v, m->states.n, eff, stance, sort);
}

/* "54 57": the hits of v whose effect flag is `eff` (-1: every hit); `vc_only` 1 keeps the marked ones alone. */
static const char *hits_list(McHit *const *v, size_t n, int eff, int vc_only, bool sort)
{
    int64_t *ids = util_xcalloc(n + 1, sizeof *ids);
    size_t k = 0;
    StrBuf sb;
    for (size_t i = 0; i < n; i++) {
        if (eff >= 0 && (int)v[i]->effect != eff) continue;
        if (vc_only >= 0 && (int)v[i]->vc_only != vc_only) continue;
        ids[k++] = v[i]->atck_no;
    }
    if (sort) qsort(ids, k, sizeof *ids, i64_cmp);
    sb_init(&sb);
    for (size_t i = 0; i < k; i++) sb_printf(&sb, "%s%lld", i ? " " : "", (long long)ids[i]);
    free(ids);
    return keep(sb.s);
}

static const char *hfor(const McMove *m, const char *vkey, int air, bool vc, int eff)
{
    McHitPtrs v = move_catalog_move_hits_for(m, vkey, air, vc);
    const char *s = hits_list(v.v, v.n, eff, -1, false);
    VEC_FREE(&v);
    return s;
}

static const char *hall(const McMove *m, int eff, int vc_only, bool sort)
{
    return hits_list(m->hits.v, m->hits.n, eff, vc_only, sort);
}

/* Whether the space-separated list holds the item. */
static bool has(const char *list, const char *item)
{
    size_t n = strlen(item);
    const char *p = list;
    while (*p) {
        const char *end = strchr(p, ' ');
        size_t len = end ? (size_t)(end - p) : strlen(p);
        if (len == n && !strncmp(p, item, n)) return true;
        if (!end) break;
        p = end + 1;
    }
    return false;
}

/* The first n items of a list. */
static const char *head_of(const char *list, size_t n)
{
    const char *p = list;
    for (size_t i = 0; i < n && p; i++) {
        p = strchr(p, ' ');
        if (p && i + 1 < n) p++;
    }
    return keep(p ? util_xstrndup(list, (size_t)(p - list)) : util_xstrdup(list));
}

static int64_t prim(const McMove *m, const char *vkey, int air)
{
    int64_t o;
    return move_catalog_move_primary_hit(m, vkey, air, &o) ? o : -1;
}

/* _lk_hk_move(): MoveEntry("sp_x", "X") with LK (0, 1) and HK (1, 1). */
static McMove *lk_hk_move(void)
{
    McMove *m = move_catalog_move_new("sp_x", "X");
    const char *keys[2] = {"LK", "HK"}, *labels[2] = {"Light Kick (LK)", "Heavy Kick (HK)"};
    for (int i = 0; i < 2; i++) {
        McVersion v;
        CVer c;
        memset(&v, 0, sizeof v);
        v.key = util_xstrdup(keys[i]);
        v.label = util_xstrdup(labels[i]);
        c.level = i;
        c.pk = 1;
        VEC_PUSH(&v.combos, c);
        VEC_PUSH(&m->versions, v);
    }
    return m;
}

static bool add_json(McMove *m, bool state, const char *json, char **err)
{
    PyJson *v = json_of(json);
    bool ok = state ? move_catalog_add_state(m, v, err) : move_catalog_add_hit_row(m, v, err);
    pyjson_free(v);
    return ok;
}

/* ---- SakuraCatalogTests ---- */

static void test_sakura(void)
{
    static const char *const split[][3] = {
        {"sp_hadou", "normal", "214+P"},          {"sp_hadou@dark", "dark", "236+P"},  {"sp_shouou", "normal", "236+P"},
        {"sp_shouou@dark", "dark", "623+P"},      {"sp_jshouou", "normal", "air 236+P"}, {"sp_jshouou@dark", "dark", "air 623+P"},
        {"sp_jhadou", "normal", "air 214+P"},     {"sp_jhadou@dark", "dark", "air 236+P"}, {"sp_midare", "normal", "236+PP"},
        {"sp_midare@dark", "dark", "236+KK"},
    };
    static const char *const shared[] = {"sp_shunpu", "sp_jshunpu", "sp_haru", "sp_dark", "sp_chouhatsu", "sp_snapback"};
    const McCatalog *cat = cat_of("b:22");
    const McMove *m, *n, *d;
    if (!cat) return;
    /* test_form_moves_are_split */
    for (size_t i = 0; i < sizeof split / sizeof split[0]; i++) {
        if (!(m = mv("b:22", split[i][0]))) continue;
        CHECK_STR_EQ(m->form, split[i][1]);
        CHECK_STR_EQ(m->command, split[i][2]);
    }
    /* test_form_only_moves_keep_their_key */
    if ((m = mv("b:22", "sp_shinkuu"))) {
        CHECK_STR_EQ(m->form, "normal");
        CHECK_STR_EQ(m->command, "214+PP");
    }
    if ((m = mv("b:22", "sp_dshinkuu"))) {
        CHECK_STR_EQ(m->form, "dark");
        CHECK_STR_EQ(m->command, "236+PP");
    }
    if ((m = mv("b:22", "sp_ashura_f"))) CHECK_STR_EQ(m->form, "dark");
    if ((m = mv("b:22", "sp_shungoku"))) CHECK_STR_EQ(m->form, "dark");
    CHECK(move_catalog_catalog_move_by_key(cat, "sp_shinkuu@dark") == NULL);
    CHECK(move_catalog_catalog_move_by_key(cat, "sp_dshinkuu@dark") == NULL);
    /* test_shared_moves_stay_single */
    for (size_t i = 0; i < sizeof shared / sizeof shared[0]; i++) {
        char key[64];
        if ((m = mv("b:22", shared[i]))) CHECK(m->form == NULL);
        snprintf(key, sizeof key, "%s@dark", shared[i]);
        CHECK(move_catalog_catalog_move_by_key(cat, key) == NULL);
    }
    /* test_every_form_move_has_a_label */
    for (size_t i = 0; i < cat->moves.n; i++) {
        const McMove *x = cat->moves.v[i];
        CHECK_INT_EQ(x->form && *x->form, *x->form_label != '\0');
    }
    if ((m = mv("b:22", "sp_hadou@dark"))) CHECK_STR_EQ(m->form_label, "Dark Sakura");
    /* test_hadouken_states_and_hits_differ_by_form */
    n = mv("b:22", "sp_hadou");
    d = mv("b:22", "sp_hadou@dark");
    if (n && d) {
        bool shot = false, fire = false;
        CHECK_STR_EQ(sall(n, 0, false, false), "21,17 21,18 21,19 21,20");
        CHECK_STR_EQ(sall(d, 0, false, false), "21,45 21,46 21,47 21,48");
        CHECK_STR_EQ(head_of(hall(n, 0, -1, false), 2), "68 70");
        CHECK_STR_EQ(head_of(hall(d, 0, -1, false), 2), "109 110");
        for (size_t i = 0; i < n->states.n; i++)
            for (size_t k = 0; n->states.v[i]->effect && k < n->states.v[i]->funcs.n; k++) shot |= !strcmp(n->states.v[i]->funcs.v[k], "shl22_00_shot_fly");
        for (size_t i = 0; i < d->states.n; i++)
            for (size_t k = 0; d->states.v[i]->effect && k < d->states.v[i]->funcs.n; k++) fire |= !strcmp(d->states.v[i]->funcs.v[k], "shl22_00_fire_fly");
        CHECK(shot);
        CHECK(fire);
    }
    /* test_dark_shinkuu_is_not_midare */
    n = mv("b:22", "sp_dshinkuu");
    d = mv("b:22", "sp_midare@dark");
    if (n && d) CHECK(strcmp(sall(n, -1, false, false), sall(d, -1, false, false)) != 0);
    /* test_no_forms_without_the_block, test_other_characters_have_no_forms */
    {
        const char *labels[3] = {"b:22:no-forms", "b:00", "b:05"};
        for (int k = 0; k < 3; k++) {
            const McCatalog *c = cat_of(labels[k]);
            if (!c) continue;
            CHECK(c->forms == NULL);
            for (size_t i = 0; i < c->moves.n; i++) {
                CHECK(c->moves.v[i]->form == NULL);
                CHECK(strchr(c->moves.v[i]->key, '@') == NULL);
            }
        }
    }
    /* test_override_can_tag_a_move */
    if ((m = mv("b:22:haru-dark", "sp_haru"))) {
        CHECK_STR_EQ(m->form, "dark");
        CHECK_STR_EQ(m->form_label, "Dark Sakura");
    }
}

/* ---- GroundOrAirStatesTests ---- */

static void test_ground_or_air(void)
{
    static const char *const effects[2] = {"23,1 0,0 23,2", "23,3 23,5 0,0 23,4"};
    const McMove *w = mv("b:0c", "sp_webball"), *wa = mv("b:0c", "sp_webball_air"), *m;
    const char *const vkeys[2] = {"LP", "HP"};
    /* Since the air rows (air_variant, 2026-12-14) the ground move keeps the ground states and its _air move the air
       ones: each stance still has its own animation and its own ball. */
    if (w && wa) {
        /* test_each_stance_has_its_own_animation */
        CHECK_STR_EQ(sfor(w, "LP", 0, false, 0, true, false), "21,7,ground");
        CHECK_STR_EQ(sfor(wa, "LP", 1, false, 0, true, false), "21,9,air");
        CHECK_STR_EQ(sfor(w, "HP", 0, false, 0, true, false), "21,8,ground");
        CHECK_STR_EQ(sfor(wa, "HP", 1, false, 0, true, false), "21,10,air");
        /* test_no_stance_gives_the_rows_own */
        CHECK_STR_EQ(sfor(w, "LP", MC_NONE, false, 0, true, true), "21,7,ground");
        CHECK_STR_EQ(sfor(w, "HP", MC_NONE, false, 0, true, true), "21,8,ground");
        CHECK_STR_EQ(sfor(wa, "LP", MC_NONE, false, 0, true, true), "21,9,air");
        CHECK_STR_EQ(sfor(wa, "HP", MC_NONE, false, 0, true, true), "21,10,air");
        /* test_each_stance_spawns_its_own_ball */
        for (int v = 0; v < 2; v++) {
            CHECK_STR_EQ(sfor(w, vkeys[v], 0, false, 1, false, false), effects[0]);
            CHECK_STR_EQ(sfor(wa, vkeys[v], 1, false, 1, false, false), effects[1]);
        }
    }
    /* test_a_stance_branch_gives_two_states */
    {
        const char *labels[2] = {"routine:ne", "routine:ne-swapped"};
        for (int k = 0; k < 2; k++) {
            if (!(m = derived(labels[k]))) continue;
            CHECK_STR_EQ(sfor(m, "*", MC_NONE, false, -1, true, true), "21,7,ground 21,9,air");
            CHECK_STR_EQ(sfor(m, "*", 0, false, -1, false, false), "21,7");
            CHECK_STR_EQ(sfor(m, "*", 1, false, -1, false, false), "21,9");
        }
    }
    if ((m = derived("routine:eq"))) {
        CHECK_STR_EQ(sfor(m, "*", 0, false, -1, false, false), "21,9");
        CHECK_STR_EQ(sfor(m, "*", 1, false, -1, false, false), "21,7");
    }
    /* test_an_else_statement_on_the_closing_line_ends_the_branch */
    if ((m = derived("routine:else-line"))) CHECK_STR_EQ(sall(m, -1, true, false), "21,6,");
    /* test_a_state_the_other_walk_cannot_read_keeps_no_stance */
    if ((m = derived("routine:unread-other"))) CHECK_STR_EQ(sall(m, -1, true, false), "21,2,");
    /* test_a_stance_assigned_in_a_decided_branch_is_kept */
    if ((m = derived("routine:assigned-direct"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,7,ground 21,9,air");
    if ((m = derived("routine:assigned-nested"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,7,ground 21,9,");
    /* test_a_stance_ternary_picks_its_branch */
    if ((m = derived("routine:ternary"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,14,ground 21,16,air");
    if ((m = derived("routine:ternary-other"))) CHECK_INT_EQ(m->states.n, 0);
    /* test_another_condition_keeps_todays_result */
    if ((m = derived("routine:timer"))) {
        CHECK_STR_EQ(sall(m, -1, true, false), "21,9,");
        for (int air = MC_NONE; air <= 1; air++) CHECK_STR_EQ(sfor(m, "*", air, false, -1, false, false), "21,9");
    }
}

/* ---- StartRoutineStatesTests, ConditionSpawnTests, ShotSwitchTests, SpTypeBranchStateTests ---- */

static void test_start_routine(void)
{
    const McMove *m;
    const char *const vkeys[2] = {"LP", "HP"};
    /* test_the_soul_fist_plays_its_stance_routine */
    if ((m = mv("b:03", "sp_soul_air"))) {
        CHECK_STR_EQ(sfor(m, "LP", 1, false, 0, false, false), "21,2 21,4");
        CHECK_STR_EQ(sfor(m, "HP", 1, false, 0, false, false), "21,3 21,4");
    }
    if ((m = mv("b:03", "sp_soul"))) {
        CHECK_STR_EQ(sfor(m, "LP", 0, false, 0, false, false), "21,0");
        CHECK_STR_EQ(sfor(m, "HP", 0, false, 0, false, false), "21,1");
        /* test_the_ground_soul_fist_has_its_own_shot */
        for (int v = 0; v < 2; v++) {
            const char *shots = sfor(m, vkeys[v], 0, false, 1, false, false);
            CHECK(has(shots, "21,11"));
            CHECK(!has(shots, "21,13"));
        }
    }
    /* test_the_plasma_beam_plays_its_stance_routine */
    if ((m = mv("b:0f", "sp_plasma")))
        for (int v = 0; v < 2; v++) /* 23:24, the beam's body from the ground, is the override's own state */
            CHECK_STR_EQ(sfor(m, vkeys[v], 0, false, 0, false, false), "21,0 23,24");
    if ((m = mv("b:0f", "sp_plasma_air")))
        for (int v = 0; v < 2; v++) CHECK_STR_EQ(sfor(m, vkeys[v], 1, false, 0, false, false), "21,1 21,2");
    /* test_the_buster_plays_its_stance_routine */
    if ((m = mv("b:1c", "sp_buster"))) {
        size_t nv = m->versions.n ? m->versions.n : 1;
        for (size_t v = 0; v < nv; v++) {
            const char *vk = m->versions.n ? m->versions.v[v].key : "*";
            CHECK_STR_EQ(sfor(m, vk, 0, false, 0, false, false), "21,0");
            CHECK(has(sfor(m, vk, MC_NONE, false, -1, true, false), "21,1,crouch"));
        }
    }
    if ((m = mv("b:1c", "sp_buster_air"))) {
        size_t nv = m->versions.n ? m->versions.n : 1;
        for (size_t v = 0; v < nv; v++)
            CHECK_STR_EQ(sfor(m, m->versions.n ? m->versions.v[v].key : "*", 1, false, 0, false, false), "21,2");
    }
    /* test_the_check_sets_the_routine, test_the_move_sets_the_routine_in_the_air */
    if ((m = derived("file:check-sets"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0,ground 21,2,air 21,4,air");
    if ((m = derived("file:move-sets"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0,ground 21,2,air 21,4,air");
    /* test_a_switch_on_the_stance_takes_its_case */
    if ((m = derived("file:switch"))) {
        CHECK_STR_EQ(sall(m, -1, true, true), "21,0,ground 21,1,crouch 21,2,air");
        CHECK_STR_EQ(sfor(m, "*", 0, false, -1, false, false), "21,0");
        CHECK_STR_EQ(sfor(m, "*", 1, false, -1, false, false), "21,2");
    }
    if ((m = derived("file:switch-break"))) {
        CHECK_STR_EQ(sall(m, -1, true, true), "21,0, 21,1,crouch 21,2,air");
        CHECK_STR_EQ(sfor(m, "*", 1, false, -1, false, true), "21,0 21,2");
    }
    /* test_a_routine_counter_keeps_todays_states, test_a_value_the_check_does_not_name_keeps_todays_states */
    if ((m = derived("file:counter"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0, 21,2, 21,4,");
    if ((m = derived("file:unnamed-value"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0, 21,2, 21,4,");

    /* ConditionSpawnTests: test_the_grenade_launcher_has_its_shot, test_the_vodka_fire_has_its_breath,
     * test_an_argument_the_routine_steps_gives_no_shot (its catalog part) */
    if ((m = mv("b:11", "sp_grenade")))
        for (int v = 0; v < 2; v++) CHECK(has(sfor(m, vkeys[v], MC_NONE, false, 1, false, false), "23,20"));
    if ((m = mv("b:01", "sp_vodka"))) CHECK(has(sfor(m, "LP", MC_NONE, false, 1, false, false), "20,1"));
    if ((m = mv("b:04", "sp_magic"))) {
        const char *anims = sall(m, 1, false, false);
        CHECK(!has(anims, "21,19"));
        CHECK(!has(anims, "21,20"));
    }
    /* ShotSwitchTests: test_the_sakura_hadouken_shots_play_their_attacking_animation */
    {
        const char *keys[2] = {"sp_hadou", "sp_jhadou"}, *anims[2] = {"23,6", "23,8"};
        for (int k = 0; k < 2; k++) {
            if (!(m = mv("b:22", keys[k]))) continue;
            for (int v = 0; v < 2; v++) CHECK(has(sfor(m, vkeys[v], MC_NONE, false, 1, false, false), anims[k]));
        }
    }
    /* SpTypeBranchStateTests: test_gambits_cajun_slash_has_no_two_button_state */
    if ((m = mv("b:28", "sp_slash"))) {
        for (int v = 0; v < 2; v++) CHECK(!has(sfor(m, vkeys[v], MC_NONE, false, -1, false, false), "21,14"));
        CHECK_STR_EQ(head_of(sfor(m, "LP", MC_NONE, false, -1, false, false), 1), "21,12");
    }
}

/* ---- TwinTypeCommandTests (the game's entries) ---- */

static void test_twin_entries(void)
{
    const McMove *m;
    /* test_the_game_entries */
    if ((m = mv("b:2f", "sp_elem_k"))) {
        CHECK_STR_EQ(m->command, "214+K");
        CHECK_INT_EQ(m->alt_commands.n, 1);
        if (m->alt_commands.n == 1) CHECK_STR_EQ(m->alt_commands.v[0], "214+P");
    }
    if ((m = mv("b:1f", "sp_cheer"))) CHECK_INT_EQ(m->alt_commands.n, 0);
    if ((m = mv("b:28", "sp_explosion"))) CHECK_INT_EQ(m->alt_commands.n, 0);
    /* test_servbots_engo_kougeki_is_the_punch_command */
    if ((m = mv("b:3a", "sp_engo"))) {
        CHECK_STR_EQ(m->command, "214+P");
        CHECK_INT_EQ(m->alt_commands.n, 0);
        CHECK_STR_EQ(m->name, "Engo Kougeki, punch");
    }
}

/* ---- StanceHitTests, AssistReaderShapeTests (the _overwritten_atck tests) ---- */

/* _overwritten_atck(fn, local) of the function `name` of a case's hand text. */
static CLineSet overwritten_of(const char *label, const char *name, const char *local, int64_t *second_line)
{
    const Mc2Case *tc = NULL;
    char *t;
    McSrc *src;
    SmapVal v;
    StrMap l;
    CLineSet r;
    for (size_t i = 0; i < sizeof MC2_CASES / sizeof MC2_CASES[0]; i++)
        if (!strcmp(MC2_CASES[i].label, label)) tc = &MC2_CASES[i];
    if (!tc || !tc->text) util_die("test_move_catalog2: no case %s", label);
    t = joined(tc->text);
    src = move_catalog_src_from_text(t, NULL);
    if (!smap_get(&src->funcs, name, &v)) util_die("test_move_catalog2: no function %s", name);
    smap_init(&l);
    if (local) smap_set(&l, local, smap_val_i(0));
    r = move_catalog_overwritten_atck(v.p, &l);
    if (second_line) *second_line = ((const CFunc *)v.p)->lines.n > 1 ? ((const CFunc *)v.p)->lines.v[1].line : -1;
    smap_free(&l);
    move_catalog_src_free(src);
    free(t);
    return r;
}

static void test_stance_hits(void)
{
    const McMove *m;
    CLineSet r;
    int64_t line;
    /* test_the_web_ball_hit_follows_the_stance */
    if ((m = mv("b:0c", "sp_webball"))) {
        CHECK_INT_EQ(prim(m, "LP", 0), 54);
        CHECK_INT_EQ(prim(m, "HP", 0), 55);
        CHECK(!has(hfor(m, "LP", 0, false, -1), "57"));
        CHECK(!has(hfor(m, "HP", 0, false, -1), "58"));
    }
    if ((m = mv("b:0c", "sp_webball_air"))) {
        CHECK_INT_EQ(prim(m, "LP", 1), 57);
        CHECK_INT_EQ(prim(m, "HP", 1), 58);
    }
    /* test_the_air_hadouken_takes_its_table */
    if ((m = mv("b:22", "sp_jhadou"))) {
        CHECK_INT_EQ(prim(m, "LP", MC_NONE), 78);
        CHECK_INT_EQ(prim(m, "HP", MC_NONE), 80);
        CHECK(!has(hfor(m, "LP", MC_NONE, false, 0), "68"));
        CHECK(!has(hfor(m, "HP", MC_NONE, false, 0), "69"));
    }
    /* test_a_value_given_again_before_the_animation_is_not_the_hit */
    r = overwritten_of("atck:again", "g_init", NULL, &line);
    CHECK_INT_EQ(r.n, 1);
    if (r.n == 1) CHECK_INT_EQ(r.v[0], line);
    VEC_FREE(&r);
    /* test_a_shape_the_reader_does_not_know_keeps_both */
    for (int k = 0; k < 4; k++) {
        char label[32];
        snprintf(label, sizeof label, "atck:between-%d", k);
        r = overwritten_of(label, "g_init", "g_next", NULL);
        CHECK_INT_EQ(r.n, 0);
        VEC_FREE(&r);
    }
    r = overwritten_of("atck:under-if", "g_init", NULL, NULL);
    CHECK_INT_EQ(r.n, 0);
    VEC_FREE(&r);
    /* AssistReaderShapeTests: test_an_atck_no_the_next_one_reads_stays, test_an_atck_no_under_a_braceless_if_does_not_drop_the_first */
    r = overwritten_of("atck:reads-it", "chk", NULL, NULL);
    CHECK_INT_EQ(r.n, 0);
    VEC_FREE(&r);
    r = overwritten_of("atck:braceless", "chk", NULL, NULL);
    CHECK_INT_EQ(r.n, 0);
    VEC_FREE(&r);
}

/* ---- AssistStartTests (the stance and sp-type tests), UnreadCommandArrayTests (Cable) ---- */

static void test_assist_start(void)
{
    const McMove *m;
    McAssistStart st;
    int64_t v;
    if ((m = mv("b:0c", "sp_swing"))) {
        /* test_the_stance_is_settled_where_the_command_starts_the_same */
        CHECK(move_catalog_optmap_get(&m->start_routine_2, "ground", &v) && v == 0);
        st.stance = "ground";
        st.has_routine = true;
        st.routine = 0;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), 0);
        st.stance = "air";
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), 1);
        CHECK_INT_EQ(move_catalog_assist_air(m, NULL, NULL), MC_NONE);
        st.stance = "ground";
        st.routine = 1;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), MC_NONE);
        st.has_routine = false;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), MC_NONE);
        st.stance = "crouch";
        st.has_routine = true;
        st.routine = 0;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), MC_NONE);
    }
    /* test_the_checks_of_the_assists_own_sp_type */
    if ((m = mv("b:06", "sp_blast"))) {
        const McDefs *d = defs_of(0x06);
        SmapVal sv;
        st.stance = "ground";
        st.has_routine = true;
        st.routine = 0;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), MC_NONE);
        CHECK(smap_get(&d->values, "pl06_sp_blast", &sv));
        if (smap_get(&d->values, "pl06_sp_blast", &sv)) {
            int64_t t = sv.i;
            McOptMap checks = move_catalog_start_routine_2(file_src("s_pl06.c"), d, &t, 1);
            CHECK_INT_EQ(move_catalog_assist_air(m, &st, &checks), 0);
            move_catalog_optmap_free(&checks);
        }
    }
    /* UnreadCommandArrayTests: test_cables_viper_beam_starts_with_routine_2_0 */
    if ((m = mv("b:17", "sp_viper"))) {
        CHECK_INT_EQ(m->start_routine_2.n, 2);
        if (m->start_routine_2.n == 2) {
            CHECK_STR_EQ(m->start_routine_2.v[0].key, "ground");
            CHECK(m->start_routine_2.v[0].has && m->start_routine_2.v[0].val == 0);
            CHECK_STR_EQ(m->start_routine_2.v[1].key, "air");
            CHECK(m->start_routine_2.v[1].has && m->start_routine_2.v[1].val == 0);
        }
        st.stance = "ground";
        st.has_routine = true;
        st.routine = 0;
        CHECK_INT_EQ(move_catalog_assist_air(m, &st, NULL), 0);
    }
}

/* ---- VariableCounterRowTests, TableHitRowTests ---- */

static void test_variable_counter_rows(void)
{
    const McMove *m;
    const char *const vkeys[2] = {"LP", "HP"};
    const int64_t want[2] = {0x31, 0x32};
    if ((m = mv("b:06", "sp_blast"))) {
        /* test_the_optic_blast_takes_the_fighters_row */
        for (int v = 0; v < 2; v++) {
            CHECK_INT_EQ(prim(m, vkeys[v], 0), want[v]);
            CHECK(!has(hfor(m, vkeys[v], MC_NONE, false, -1), "65"));
        }
        /* test_the_editors_lists_keep_the_variable_counter_row_with_a_mark (52, the air blast, is sp_blast_air's) */
        CHECK_STR_EQ(hall(m, -1, -1, true), "49 50 65");
        CHECK_STR_EQ(hall(m, -1, 1, true), "65");
        for (int v = 0; v < 2; v++) {
            CHECK(!has(hfor(m, vkeys[v], 0, false, -1), "65"));
            CHECK(has(hfor(m, vkeys[v], 0, true, -1), "65"));
            CHECK_INT_EQ(prim(m, vkeys[v], 0), want[v]);
        }
    }
    if ((m = mv("b:06", "sp_blast_air")))
        for (int v = 0; v < 2; v++) CHECK_INT_EQ(prim(m, vkeys[v], 1), 0x34);
    /* test_a_shot_that_reads_its_fighters_team_type_keeps_its_own_row */
    if ((m = mv("b:06", "sp_gene"))) {
        CHECK_STR_EQ(hall(m, -1, -1, true), "48 66 72 73");
        CHECK_STR_EQ(hall(m, -1, 1, true), "72 73");
    }
    /* test_a_state_and_a_hit_only_the_variable_counter_reaches_keep_a_mark */
    if ((m = derived("file:vc-mark"))) {
        CHECK_INT_EQ(m->hits.n, 2);
        if (m->hits.n == 2) {
            CHECK(m->hits.v[0]->atck_no == 0x31 && !m->hits.v[0]->vc_only);
            CHECK(m->hits.v[1]->atck_no == 0x41 && m->hits.v[1]->vc_only);
        }
        CHECK_INT_EQ(m->states.n, 2);
        if (m->states.n == 2) {
            CHECK(m->states.v[0]->group == 21 && m->states.v[0]->anim == 1 && !m->states.v[0]->vc_only);
            CHECK(m->states.v[1]->group == 21 && m->states.v[1]->anim == 2 && m->states.v[1]->vc_only);
        }
        CHECK_STR_EQ(sfor(m, "*", MC_NONE, false, -1, false, false), "21,1");
        CHECK_STR_EQ(sfor(m, "*", MC_NONE, true, -1, false, false), "21,1 21,2");
        CHECK_STR_EQ(hfor(m, "*", MC_NONE, false, -1), "49");
        CHECK_INT_EQ(prim(m, "*", MC_NONE), 0x31);
    }
    /* test_a_routine_without_the_test_has_no_mark */
    if ((m = derived("file:vc-none"))) {
        CHECK_STR_EQ(hall(m, -1, 1, false), "");
        for (size_t i = 0; i < m->states.n; i++) CHECK(!m->states.v[i]->vc_only);
    }

    /* TableHitRowTests: test_omega_strike_takes_the_row_of_its_level */
    if ((m = mv("b:30", "sp_strike"))) {
        CHECK_INT_EQ(prim(m, "LK", MC_NONE), 0x39);
        CHECK_INT_EQ(prim(m, "HK", MC_NONE), 0x3A);
        CHECK(!has(hfor(m, "LK", MC_NONE, false, -1), "70"));
        CHECK(!has(hfor(m, "HK", MC_NONE, false, -1), "70"));
        CHECK(has(hfor(m, "LK", MC_NONE, true, -1), "70"));
    }
    /* test_a_hit_row_override_needs_its_source_and_known_versions */
    {
        McMove *x = move_catalog_move_new("sp_x", "x");
        const char *keys[2] = {"LK", "HK"}, *labels[2] = {"L", "H"};
        char *err = NULL;
        for (int i = 0; i < 2; i++) {
            McVersion v;
            CVer c;
            memset(&v, 0, sizeof v);
            v.key = util_xstrdup(keys[i]);
            v.label = util_xstrdup(labels[i]);
            c.level = i;
            c.pk = 0;
            VEC_PUSH(&v.combos, c);
            VEC_PUSH(&x->versions, v);
        }
        CHECK(add_json(x, false, "{\"no\": \"0x39\", \"versions\": [\"LK\"], \"source\": \"s_pl30.c:1607\"}", &err));
        CHECK(add_json(x, false, "{\"no\": 58, \"versions\": [\"HK\"], \"source\": \"s_pl30.c:1607\"}", &err));
        CHECK_INT_EQ(x->hits.n, 2);
        if (x->hits.n == 2) {
            CHECK(x->hits.v[0]->atck_no == 57 && x->hits.v[0]->versions.n == 1 && !strcmp(x->hits.v[0]->versions.v[0], "LK"));
            CHECK(x->hits.v[1]->atck_no == 58 && x->hits.v[1]->versions.n == 1 && !strcmp(x->hits.v[1]->versions.v[0], "HK"));
        }
        CHECK_INT_EQ(prim(x, "HK", MC_NONE), 58);
        CHECK(!add_json(x, false, "{\"no\": 59, \"versions\": [\"HK\"]}", &err));
        CHECK(err && !strncmp(err, "ValueError: ", 12));
        free(err);
        err = NULL;
        CHECK(!add_json(x, false, "{\"no\": 59, \"versions\": [\"PP\"], \"source\": \"s_pl30.c:1607\"}", &err));
        CHECK(err && !strncmp(err, "ValueError: ", 12));
        free(err);
        move_catalog_move_free(x);
    }
}

/* ---- UnreadCommandArrayTests... PinnedFieldAssignTests, IntegerSuffixTests, SetParamSpawnTests ---- */

static void test_shots_and_starts(void)
{
    const McMove *m;
    /* PinnedFieldAssignTests: test_the_psy_blast_shot_plays_its_own_animation */
    if ((m = mv("b:08", "sp_blast"))) {
        const char *lp = sfor(m, "LP", 0, false, 1, false, false), *hp = sfor(m, "HP", 0, false, 1, false, false);
        CHECK(has(lp, "21,2"));
        CHECK(!has(lp, "21,3"));
        CHECK(has(hp, "21,3"));
        CHECK(!has(hp, "21,2"));
    }
    /* IntegerSuffixTests: test_the_start_animations_join_the_moves */
    if ((m = mv("b:20", "sp_delta"))) {
        CHECK_STR_EQ(head_of(sfor(m, "LK", 0, false, -1, false, false), 1), "21,0");
        CHECK_STR_EQ(head_of(sfor(m, "HK", 0, false, -1, false, false), 1), "21,1");
    }
    if ((m = mv("b:24", "sp_spike"))) {
        CHECK_STR_EQ(head_of(sfor(m, "LK", 0, false, -1, false, false), 1), "21,0");
        CHECK_STR_EQ(head_of(sfor(m, "HK", 0, false, -1, false, false), 1), "21,2");
    }
    /* SetParamSpawnTests: test_the_sub_type_argument_picks_the_effect */
    if ((m = mv("b:0d", "sp_charge"))) {
        const char *e = sfor(m, "LK", 0, false, 1, false, false);
        CHECK(has(e, "23,5"));
        CHECK(!has(e, "23,6"));
    }
    if ((m = mv("b:0d", "sp_ucharge"))) {
        const char *e = sfor(m, "LK", 0, false, 1, false, false);
        CHECK(has(e, "23,6"));
        CHECK(!has(e, "23,5"));
    }
}

/* ---- OverrideEntryTests, VariableCounterSyncTests ---- */

static void test_override_entries(void)
{
    static const char *const bad_hits[] = {
        "{\"versions\": [\"LK\"], \"source\": \"s\"}",       "{\"no\": \"row\", \"source\": \"s\"}",
        "{\"no\": 57, \"versions\": \"LK\", \"source\": \"s\"}", "{\"no\": 57, \"versions\": [1], \"source\": \"s\"}",
        "{\"no\": 57, \"versions\": [\"LP\"], \"source\": \"s\"}", "{\"no\": 57}",
    };
    static const char *const bad_states[] = {
        "{\"state\": [21, 44]}", "{\"versions\": [\"LK\"], \"source\": \"s\"}", "{\"state\": [21, 44], \"versions\": \"HK\", \"source\": \"s\"}"};
    const McMove *s;
    McMove *m;
    char *err = NULL;
    /* test_omega_strike_plays_the_reach_of_its_level */
    if ((s = mv("b:30", "sp_strike"))) {
        const char *lk = sfor(s, "LK", MC_NONE, false, -1, false, false), *hk = sfor(s, "HK", MC_NONE, false, -1, false, false);
        CHECK(has(lk, "21,44"));
        CHECK(!has(lk, "21,43"));
        CHECK(has(hk, "21,43"));
        CHECK(!has(hk, "21,44"));
    }
    /* test_a_star_is_every_version */
    m = lk_hk_move();
    CHECK(add_json(m, false, "{\"no\": \"0x39\", \"versions\": [\"*\"], \"source\": \"s\"}", &err));
    CHECK_INT_EQ(prim(m, "LK", MC_NONE), 0x39);
    CHECK_INT_EQ(prim(m, "HK", MC_NONE), 0x39);
    CHECK(add_json(m, true, "{\"state\": [21, 44], \"versions\": [\"*\"], \"source\": \"s\"}", &err));
    CHECK_STR_EQ(sfor(m, "HK", MC_NONE, false, -1, false, false), "21,44");
    move_catalog_move_free(m);
    /* test_a_malformed_entry_names_the_move */
    for (int st = 0; st < 2; st++) {
        size_t n = st ? sizeof bad_states / sizeof bad_states[0] : sizeof bad_hits / sizeof bad_hits[0];
        for (size_t i = 0; i < n; i++) {
            m = lk_hk_move();
            err = NULL;
            CHECK(!add_json(m, st == 1, st ? bad_states[i] : bad_hits[i], &err));
            CHECK(err && !strncmp(err, "ValueError: ", 12) && strstr(err, "sp_x"));
            free(err);
            move_catalog_move_free(m);
        }
    }
    /* test_the_list_forms_read_as_before */
    m = lk_hk_move();
    {
        McState *s1 = move_catalog_state_new(21, 1);
        move_catalog_strset_add(&s1->versions, "LK");
        VEC_PUSH(&m->states, s1);
    }
    CHECK(add_json(m, true, "[21, 1, \"kept\"]", &err));
    CHECK(add_json(m, true, "[21, 2, \"new\"]", &err));
    CHECK_INT_EQ(m->states.n, 2);
    if (m->states.n == 2) {
        CHECK(m->states.v[0]->anim == 1 && m->states.v[0]->versions.n == 1 && !strcmp(m->states.v[0]->versions.v[0], "LK"));
        CHECK(m->states.v[1]->group == 21 && m->states.v[1]->anim == 2 && m->states.v[1]->versions.n == 0);
    }
    move_catalog_move_free(m);
    {
        McCatalog *cat = move_catalog_catalog_new(0x30);
        PyJson *o = json_of("{\"moves\": {\"sp_x\": {\"hits_add\": [[48, \"a row\"]]}}}");
        char *odir = move_catalog_override_dir(test_root());
        McMove *x = lk_hk_move();
        VEC_PUSH(&cat->moves, x);
        CHECK(move_catalog_apply_overrides(cat, odir, 0x30, o, &err));
        CHECK_INT_EQ(prim(cat->moves.v[0], "HK", MC_NONE), 48);
        free(odir);
        pyjson_free(o);
        move_catalog_catalog_free(cat);
    }

    /* VariableCounterSyncTests: test_the_ryu_fireball_state_lists_no_variable_counter_row */
    {
        const char *keys[2] = {"sp_hadou", "sp_jhadou"}, *vkeys[2] = {"LP", "HP"};
        for (int k = 0; k < 2; k++) {
            const McState *st = NULL;
            bool marked = false;
            if (!(s = mv("b:00", keys[k]))) continue;
            for (size_t i = 0; i < s->states.n && !st; i++)
                if (s->states.v[i]->group == 21 && s->states.v[i]->anim == 13) st = s->states.v[i];
            CHECK(st != NULL);
            for (int v = 0; st && v < 2; v++) {
                const McIntVec *row = move_catalog_hitmap_get(&st->hits, vkeys[v]);
                for (size_t i = 0; row && i < row->n; i++) CHECK(row->v[i] != 87);
            }
            for (size_t i = 0; i < s->hits.n; i++) marked |= s->hits.v[i]->atck_no == 87 && s->hits.v[i]->vc_only;
            CHECK(marked);
        }
    }
    /* test_a_version_with_rows_gains_the_variable_counters_after_them */
    {
        McStatePtrs own, vc;
        McState *o = move_catalog_state_new(21, 0), *c = move_catalog_state_new(21, 0);
        const McIntVec *row;
        memset(&own, 0, sizeof own);
        memset(&vc, 0, sizeof vc);
        VEC_PUSH(move_catalog_hitmap_setdefault(&o->hits, "LP"), 49);
        VEC_PUSH(move_catalog_hitmap_setdefault(&c->hits, "LP"), 70);
        VEC_PUSH(move_catalog_hitmap_setdefault(&c->hits, "HP"), 71);
        VEC_PUSH(&own, o);
        VEC_PUSH(&vc, c);
        move_catalog_add_vc_states(&own, &vc);
        CHECK_INT_EQ(own.n, 1);
        CHECK_INT_EQ(o->hits.n, 1);
        row = move_catalog_hitmap_get(&o->hits, "LP");
        CHECK(row && row->n == 2 && row->v[0] == 49 && row->v[1] == 70);
        for (size_t i = 0; i < own.n; i++) move_catalog_state_free(own.v[i]);
        VEC_FREE(&own);
        VEC_FREE(&vc);
    }
}

/* ---- RowlessOverrideTests, EntrySignatureTests, StanceSwitchReaderTests and StartFieldWalkTests (their catalog parts) ---- */

static void test_rowless_and_signatures(void)
{
    static const struct {
        int cid;
        const char *label, *key, *name;
    } rowless[] = {
        {0x1F, "b:1f", "sp02", "Unused 63214+P (no effect)"},
        {0x29, "b:29", "pl_stand_ret", "Unused 214+KK (no effect)"},
        {0x2F, "b:2f", "sp_bushin", "Bushin (not used)"},
        {0x31, "b:31", "sp_hmetamor", "Hyper Metamorphose (gamma team hyper)"},
        {0x39, "b:39", "sp_fatal", "Fatal Claw (not used)"},
        {0x39, "b:39", "sp_charge", "Berserker Charge (not used)"},
    };
    char *odir = move_catalog_override_dir(test_root());
    const McMove *m;
    /* test_no_row_field_sits_on_a_move_with_no_command */
    for (size_t i = 0; i < sizeof rowless / sizeof rowless[0]; i++) {
        PyJson *d;
        const PyJson *moves;
        const McCatalog *c;
        if (i && rowless[i].cid == rowless[i - 1].cid) continue;
        if (!(c = cat_of(rowless[i].label))) continue;
        d = move_catalog_load_overrides(odir, rowless[i].cid);
        moves = pyjson_obj_get(d, "moves");
        for (size_t k = 0; moves && pyjson_type(moves) == PYJSON_OBJECT && k < pyjson_obj_len(moves); k++) {
            const PyJson *mo = pyjson_obj_val(moves, k);
            const McMove *x = move_catalog_catalog_move_by_key(c, pyjson_obj_key(moves, k));
            if (x && (pyjson_obj_get(mo, "skip") || pyjson_obj_get(mo, "measure"))) CHECK(*x->command != '\0');
        }
        pyjson_free(d);
    }
    /* test_the_rowless_moves_keep_their_names */
    for (size_t i = 0; i < sizeof rowless / sizeof rowless[0]; i++) {
        if (!(m = mv(rowless[i].label, rowless[i].key))) continue;
        CHECK_STR_EQ(m->command, "");
        CHECK_STR_EQ(m->name, rowless[i].name);
    }
    free(odir);
    /* EntrySignatureTests: test_a_hit_that_differs_by_stance_differs */
    {
        McMove *a = move_catalog_move_new("k", "k"), *b = move_catalog_move_new("k", "k");
        McHit *ha = move_catalog_hit_new(5), *hb = move_catalog_hit_new(5);
        char *sa, *sb;
        free(hb->stance);
        hb->stance = util_xstrdup("air");
        VEC_PUSH(&a->hits, ha);
        VEC_PUSH(&b->hits, hb);
        sa = move_catalog_entry_signature(a);
        sb = move_catalog_entry_signature(b);
        CHECK(strcmp(sa, sb) != 0);
        free(sa);
        free(sb);
        move_catalog_move_free(a);
        move_catalog_move_free(b);
    }
    /* StanceSwitchReaderTests: test_a_switch_inside_a_block_is_not_decided (the _file_move part) */
    if ((m = derived("file:switch-in-block"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0, 21,2,");
    /* StartFieldWalkTests */
    if ((m = derived("thing:undecided-if"))) {
        CHECK_STR_EQ(sall(m, -1, true, true), "21,0, 21,1,ground");
        CHECK(has(sfor(m, "*", 0, false, -1, false, false), "21,0"));
    }
    if ((m = derived("thing:braceless-if")))
        for (size_t i = 0; i < m->states.n; i++) CHECK_STR_EQ(m->states.v[i]->stance, "");
    if ((m = derived("thing:stance-decided"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0,ground 21,1,air");
    if ((m = derived("thing:two-tables"))) CHECK_STR_EQ(sall(m, -1, true, true), "21,0,ground 21,1,air 21,10, 21,11,");
}

static void free_all(void)
{
    for (size_t i = 0; i < g_built.n; i++) {
        if (g_built.v[i].cat) move_catalog_catalog_free(g_built.v[i].cat);
        if (g_built.v[i].move) move_catalog_move_free(g_built.v[i].move);
    }
    VEC_FREE(&g_built);
    for (size_t i = 0; i < 64; i++) {
        if (g_defs[i]) move_catalog_src_defs_free(g_defs[i]);
        g_defs[i] = NULL;
    }
    for (size_t i = 0; i < g_nfiles; i++) {
        free(g_files[i].name);
        move_catalog_src_free(g_files[i].src);
    }
    g_nfiles = 0;
    for (size_t i = 0; i < g_keep.n; i++) free(g_keep.v[i]);
    VEC_FREE(&g_keep);
    move_catalog_src_cache_clear();
}

/* The keys of the versions of sp_inferno in Blackheart's catalog, joined by spaces ("" when it has no such move). */
static char *pike_inferno_versions(bool use_overrides, const char *json)
{
    PyJson *ovr = json ? pyjson_loads(json, strlen(json), NULL) : NULL;
    char *od = move_catalog_override_dir(test_root()), *err = NULL;
    McCatalog *cat = move_catalog_build_catalog(test_root(), 0x35, NULL, use_overrides, ovr, od, &err);
    StrBuf sb;
    sb_init(&sb);
    CHECK(cat != NULL);
    for (size_t i = 0; cat && i < cat->moves.n; i++)
        if (!strcmp(cat->moves.v[i]->key, "sp_inferno"))
            for (size_t v = 0; v < cat->moves.v[i]->versions.n; v++)
                sb_printf(&sb, "%s%s", sb.len ? " " : "", cat->moves.v[i]->versions.v[v].key);
    if (cat) move_catalog_catalog_free(cat);
    free(err);
    free(od);
    pyjson_free(ovr);
    return sb_take(&sb);
}

/* A move's override `"strength_versions": true` gives it its versions by atck_level although only a shot it starts reads
 * it: Blackheart's Inferno (src/shl35_03.c:147-155), from the override file and from an overrides object; without the
 * key the move keeps its one version "*". */
static void test_strength_versions(void)
{
    char *s = pike_inferno_versions(true, NULL);
    CHECK_STR_EQ(s, "LP HP");
    free(s);
    s = pike_inferno_versions(true, "{\"moves\": {\"sp_inferno\": {\"strength_versions\": true}}}");
    CHECK_STR_EQ(s, "LP HP");
    free(s);
    s = pike_inferno_versions(true, "{\"moves\": {\"sp_inferno\": {\"strength_versions\": false}}}");
    CHECK_STR_EQ(s, "*");
    free(s);
    s = pike_inferno_versions(false, NULL);
    CHECK_STR_EQ(s, "*");
    free(s);
}

void suite_move_catalog2(void);
void suite_move_catalog2(void)
{
    test_cases();
    test_sakura();
    test_ground_or_air();
    test_start_routine();
    test_twin_entries();
    test_stance_hits();
    test_assist_start();
    test_variable_counter_rows();
    test_shots_and_starts();
    test_override_entries();
    test_rowless_and_signatures();
    test_strength_versions();
    free_all();
}
