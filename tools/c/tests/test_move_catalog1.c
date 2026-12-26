/* Tests of the first half of move_catalog.c (everything of tools/move_editor/move_catalog.py above `_derive_move`).
 *
 * The fixed cases are in move_catalog1_cases.inc, which handoff/py/catalog1_cases.py writes from the real move_catalog.py: hand-written
 * routines and real files of src/, with the Python's result in the line format of lib/dump_catalog1.c. Each case is run here and
 * printed through the same printers, and the text is compared with the Python's. The case arguments are read as follows:
 *   humanize, _title, _clean_table_comment, _set_params, _routine_2_value  a
 *   phase_label                    a func, b move_key, c effect_prefix
 *   short_comment                  a text, i limit
 *   parse_forms                    a the JSON text of the data (NULL: None)
 *   _version_set                   i bit 0 uses_level, bit 1 uses_pk; j the pks mask
 *   _version_key_for_combo         the versions of that _version_set, ints the combo
 *   _key_token, _all_sw_button     a the parts
 *   _format_command                a kind, b flags, c the keys (items of words separated by spaces), i window
 *   parse_command_infos            the source, i 1 to pass its functions
 *   _parse_commands                the source, i 1 to pass an alts dict, c the names `include` refuses (NULL: no include)
 *   _sp_type_compared              the source, i the sp type
 *   _parse_sp_table                the source (its raw text and its stripped text)
 *   _dfs_collect                   the source, a the roots, b stance (NULL: None), i 1 with j as sp_type; combos (0,0) (0,1) (1,0) (1,1)
 *   _ck_level_map, _check_routine_2, _called_functions  the source, a the name
 *   _entry_type_and_levels, _start_routine_2  the source, ints the sp types
 *   _routine_2_fixed               a the texts, i how many
 *   assist_start                   the source, i personal, j char_id
 *   assist_air                     a the move's start_routine_2, b the start, c the checks: `ground:0,air:none` (NULL: None)
 *   _dfs_collect_kw                _dfs_collect with every keyword: a the roots, c the keywords as JSON; a hand text is read as
 *                                  the file src/<b> (b NULL: "<text>"), so that its spawns find the real effect files
 *   _twin_commands                 a the first notation, i its pks, j its flags (bit 0 hyper, bit 1 air); c the others, items
 *                                  "type;=" (the first itself) or "type;notation;pks;flags"; b the types `compared` accepts
 *   model:<method>                 the data model's methods on the catalog of text (JSON); see run_model
 *   OVERRIDE_DIR                   b the root
 * The tests of TwinTypeCommandTests of tools/move_editor/test_catalog_forms.py are ported by hand in test_twin_commands. No test
 * reads handoff/. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fixtures/dump_catalog1.h"
#include "fixtures/dump_walk.h"
#include "fixtures/line_pins.h"
#include "move_catalog.h"
#include "move_catalog_src.h"
#include "pyjson.h"
#include "test.h"
#include "util.h"

#include "move_catalog1_cases.inc"

/* ---- loading, cached as the cases come in groups ---- */

static McDefs *defs_cache[64];

static McDefs *defs_of(int cid)
{
    if (cid < 0 || cid >= 64) return NULL;
    if (!defs_cache[cid]) defs_cache[cid] = move_catalog_src_parse_defs(test_root(), cid);
    return defs_cache[cid];
}

typedef struct {
    char *name;
    McSrc *src;
    char *raw;
} FileEntry;
static FileEntry file_cache[32];
static size_t nfile_cache;

static const FileEntry *file_of(const char *name)
{
    char *leaf, *path;
    FileEntry *e;
    for (size_t i = 0; i < nfile_cache; i++)
        if (!strcmp(file_cache[i].name, name)) return &file_cache[i];
    if (nfile_cache == sizeof file_cache / sizeof file_cache[0]) util_die("test_move_catalog1: too many files");
    leaf = util_path_join("src", name);
    path = util_path_join(test_root(), leaf);
    e = &file_cache[nfile_cache++];
    e->name = util_xstrdup(name);
    e->src = move_catalog_src_load(path);
    e->raw = util_read_text(path);
    free(path);
    free(leaf);
    return e;
}

static void caches_free(void)
{
    for (size_t i = 0; i < 64; i++) {
        if (defs_cache[i]) move_catalog_src_defs_free(defs_cache[i]);
        defs_cache[i] = NULL;
    }
    for (size_t i = 0; i < nfile_cache; i++) {
        free(file_cache[i].name);
        if (file_cache[i].src) move_catalog_src_free(file_cache[i].src);
        free(file_cache[i].raw);
    }
    nfile_cache = 0;
}

/* ---- argument readers ---- */

/* The items of a list argument, separated by \001; "" is no item. */
static StrList split_list(const char *s, char sep)
{
    StrList l = {0};
    const char *p = s;
    if (!s || !*s) return l;
    for (;;) {
        const char *end = strchr(p, sep);
        if (!end) {
            strlist_push(&l, p);
            break;
        }
        strlist_push_n(&l, p, (size_t)(end - p));
        p = end + 1;
    }
    return l;
}

/* `ground:0,air:none` into a McOptMap. */
static void opt_map(const char *spec, McOptMap *out)
{
    StrList items = split_list(spec, ',');
    for (size_t i = 0; i < items.n; i++) {
        char *colon = strchr(items.v[i], ':');
        if (!colon) util_die("test_move_catalog1: bad map item %s", items.v[i]);
        *colon = '\0';
        if (!strcmp(colon + 1, "none")) move_catalog_optmap_set(out, items.v[i], false, 0);
        else move_catalog_optmap_set(out, items.v[i], true, strtoll(colon + 1, NULL, 10));
    }
    strlist_free(&items);
}

static bool include_fn(void *ctx, const char *name)
{
    const StrList *refused = ctx;
    for (size_t i = 0; i < refused->n; i++)
        if (!strcmp(refused->v[i], name)) return false;
    return true;
}

/* ---- JSON readers of the Task 10b cases ---- */

static PyJson *json_of(const char *text)
{
    char *jerr = NULL;
    PyJson *v = pyjson_loads(text, strlen(text), &jerr);
    if (!v) util_die("test_move_catalog1: %s", jerr);
    return v;
}

static const PyJson *jget(const PyJson *obj, const char *key)
{
    const PyJson *v = pyjson_obj_get(obj, key);
    if (!v) util_die("test_move_catalog1: no key %s", key);
    return v;
}

static bool jnull(const PyJson *v)
{
    return pyjson_type(v) == PYJSON_NULL;
}

static char *jstrdup(const PyJson *obj, const char *key)
{
    return util_xstrdup(pyjson_get_str(jget(obj, key)));
}

static int64_t jint(const PyJson *obj, const char *key)
{
    return pyjson_get_int(jget(obj, key));
}

static bool jbool(const PyJson *obj, const char *key)
{
    return pyjson_get_bool(jget(obj, key));
}

static void jstrset(const PyJson *arr, StrList *set)
{
    for (size_t i = 0; i < pyjson_arr_len(arr); i++) move_catalog_strset_add(set, pyjson_get_str(pyjson_arr_get(arr, i)));
}

/* ---- _dfs_collect with keywords: c is the JSON of the keywords ---- */

/* A JSON object of int lists into CNameVals; the names point into the JSON. */
static CNameVals *name_vals(const PyJson *obj, size_t *n)
{
    CNameVals *nv;
    *n = pyjson_obj_len(obj);
    nv = util_xcalloc(*n + 1, sizeof *nv);
    for (size_t i = 0; i < *n; i++) {
        const PyJson *arr = pyjson_obj_val(obj, i);
        int64_t *vals = util_xcalloc(pyjson_arr_len(arr) + 1, sizeof *vals);
        for (size_t k = 0; k < pyjson_arr_len(arr); k++) vals[k] = pyjson_get_int(pyjson_arr_get(arr, k));
        nv[i].name = pyjson_obj_key(obj, i);
        nv[i].vals = vals;
        nv[i].n = pyjson_arr_len(arr);
    }
    return nv;
}

static void name_vals_free(CNameVals *nv, size_t n)
{
    for (size_t i = 0; nv && i < n; i++) free((void *)nv[i].vals);
    free(nv);
}

static void int_map(const PyJson *obj, StrMap *m)
{
    smap_init(m);
    for (size_t i = 0; i < pyjson_obj_len(obj); i++) smap_set(m, pyjson_obj_key(obj, i), smap_val_i(pyjson_get_int(pyjson_obj_val(obj, i))));
}

static void run_dfs_kw(const Mc1Case *tc, const McSrc *src, const McDefs *defs, StrBuf *out)
{
    PyJson *kw = json_of(tc->c);
    const PyJson *jc = jget(kw, "combos"), *v;
    StrList roots = split_list(tc->a, '\001');
    size_t ncombos = pyjson_arr_len(jc);
    CVer *combos = util_xcalloc(ncombos + 1, sizeof *combos);
    CNameVals *extra = NULL, *bindings = NULL;
    CLevelEntry *lv = NULL;
    StrMap form_env, start;
    CLineSet more = {0};
    McCollectOpts o;
    McCollected col;
    const char *err = NULL;

    move_catalog_collect_opts_init(&o);
    for (size_t i = 0; i < ncombos; i++) {
        combos[i].level = (int)pyjson_get_int(pyjson_arr_get(pyjson_arr_get(jc, i), 0));
        combos[i].pk = (int)pyjson_get_int(pyjson_arr_get(pyjson_arr_get(jc, i), 1));
    }
    if (!jnull(v = jget(kw, "extra"))) {
        extra = name_vals(v, &o.nextra);
        o.extra = extra;
    }
    if (!jnull(v = jget(kw, "bindings"))) {
        bindings = name_vals(v, &o.nbindings);
        o.bindings = bindings;
    }
    o.effect_prefix = pyjson_get_str(jget(kw, "effect_prefix"));
    o.depth = (int)jint(kw, "depth");
    if (!jnull(v = jget(kw, "form_env"))) {
        int_map(v, &form_env);
        o.form_env = &form_env;
    }
    o.read_tables = jbool(kw, "read_tables");
    if (!jnull(v = jget(kw, "sp_type"))) {
        o.has_sp_type = true;
        o.sp_type = pyjson_get_int(v);
    }
    if (!jnull(v = jget(kw, "level_map"))) {
        o.nlevel_map = pyjson_arr_len(v);
        lv = util_xcalloc(o.nlevel_map + 1, sizeof *lv);
        for (size_t i = 0; i < o.nlevel_map; i++) {
            const PyJson *e = pyjson_arr_get(v, i);
            lv[i].ver.level = (int)pyjson_get_int(pyjson_arr_get(e, 0));
            lv[i].ver.pk = (int)pyjson_get_int(pyjson_arr_get(e, 1));
            lv[i].level = pyjson_get_int(pyjson_arr_get(e, 2));
        }
        o.level_map = lv;
    }
    if (!jnull(v = jget(kw, "stance"))) o.stance = pyjson_get_str(v);
    if (!jnull(v = jget(kw, "start"))) {
        int_map(v, &start);
        o.start = &start;
    }
    if (!jnull(v = jget(kw, "more_idx"))) {
        for (size_t i = 0; i < pyjson_arr_len(v); i++) csrc_lineset_add(&more, pyjson_get_int(pyjson_arr_get(v, i)));
        o.more_idx = &more;
    }
    o.standard = jbool(kw, "standard");

    move_catalog_collected_init(&col);
    if (move_catalog_dfs_collect((const char *const *)roots.v, roots.n, src, defs, combos, ncombos, &o, &col, &err))
        dump_catalog1_put_collected(out, &col);
    else dump_catalog1_put_raised(out, err);
    move_catalog_collected_free(&col);

    if (o.form_env) smap_free(&form_env);
    if (o.start) smap_free(&start);
    VEC_FREE(&more);
    free(lv);
    name_vals_free(extra, o.nextra);
    name_vals_free(bindings, o.nbindings);
    free(combos);
    strlist_free(&roots);
    pyjson_free(kw);
}

/* ---- _twin_commands on data: a the first notation, i its pks, j its flags; c the others; b the types `compared` accepts ---- */

static bool compared_in(void *ctx, int64_t sp_type)
{
    const StrList *acc = ctx;
    for (size_t i = 0; i < acc->n; i++)
        if (strtoll(acc->v[i], NULL, 10) == sp_type) return true;
    return false;
}

static void run_twin(const Mc1Case *tc, StrBuf *out)
{
    McCommand first;
    StrList items = split_list(tc->c, '\001'), acc = split_list(tc->b, ',');
    McTwinOther *others = util_xcalloc(items.n + 1, sizeof *others);
    McCommand *own = util_xcalloc(items.n + 1, sizeof *own);
    StrList alts = {0};
    McCommand r;
    first.notation = (char *)tc->a;
    first.pks = (uint32_t)tc->i;
    first.is_hyper = (tc->j & 1) != 0;
    first.is_air = (tc->j & 2) != 0;
    for (size_t i = 0; i < items.n; i++) {
        StrList f = split_list(items.v[i], ';');
        others[i].sp_type = strtoll(f.v[0], NULL, 10);
        if (f.n == 2 && !strcmp(f.v[1], "=")) {
            others[i].cmd = &first;
        } else {
            int64_t flags;
            if (f.n != 4) util_die("test_move_catalog1: bad twin item %s", items.v[i]);
            own[i].notation = util_xstrdup(f.v[1]);
            own[i].pks = (uint32_t)strtoul(f.v[2], NULL, 10);
            flags = strtoll(f.v[3], NULL, 10);
            own[i].is_hyper = (flags & 1) != 0;
            own[i].is_air = (flags & 2) != 0;
            others[i].cmd = &own[i];
        }
        strlist_free(&f);
    }
    r = move_catalog_twin_commands(&first, others, items.n, &alts, compared_in, &acc);
    dump_catalog1_put_twin(out, &r, &alts);
    move_catalog_command_free(&r);
    for (size_t i = 0; i < items.n; i++) free(own[i].notation);
    free(own);
    free(others);
    strlist_free(&alts);
    strlist_free(&acc);
    strlist_free(&items);
}

/* ---- the data model: text is the catalog as JSON (handoff/py/catalog1_cases.py, build_model) ----
 *   MoveEntry.version              i the move, b the key
 *   states_for, hits_for           i the move, b the version key, j air (-1 None), ints[0] vc
 *   primary_hit                    i the move, b the version key, j air
 *   dropdown_label                 i the move
 *   move_for_sp                    i 0 for None, j sp
 *   moves_for_state, state_label, state_info  i group, j anim
 *   moves_for_hit, hit_label       i atck_no
 *   move_by_key                    b the key
 * A move is printed as "m<index>", a state as "s<index>" and a hit as "h<index>", found by pointer. */

static void replace_str(char **dst, const PyJson *obj, const char *key)
{
    free(*dst);
    *dst = jstrdup(obj, key);
}

static McCatalog *model_build(const char *text)
{
    PyJson *spec = json_of(text);
    const PyJson *moves = jget(spec, "moves");
    McCatalog *cat = move_catalog_catalog_new((int)jint(spec, "char_id"));
    cat->forms = move_catalog_parse_forms(jget(spec, "forms_data"));
    for (size_t i = 0; i < pyjson_arr_len(moves); i++) {
        const PyJson *md = pyjson_arr_get(moves, i), *arr;
        McMove *m = move_catalog_move_new(pyjson_get_str(jget(md, "key")), pyjson_get_str(jget(md, "name")));
        replace_str(&m->command, md, "command");
        replace_str(&m->kind, md, "kind");
        replace_str(&m->form_label, md, "form_label");
        if (!jnull(jget(md, "form"))) m->form = jstrdup(md, "form");
        arr = jget(md, "sp_types");
        for (size_t k = 0; k < pyjson_arr_len(arr); k++) VEC_PUSH(&m->sp_types, pyjson_get_int(pyjson_arr_get(arr, k)));
        arr = jget(md, "versions");
        for (size_t k = 0; k < pyjson_arr_len(arr); k++) {
            const PyJson *vd = pyjson_arr_get(arr, k), *cs = pyjson_arr_get(vd, 2);
            McVersion v;
            memset(&v, 0, sizeof v);
            v.key = util_xstrdup(pyjson_get_str(pyjson_arr_get(vd, 0)));
            v.label = util_xstrdup(pyjson_get_str(pyjson_arr_get(vd, 1)));
            for (size_t c = 0; c < pyjson_arr_len(cs); c++) {
                CVer cv;
                cv.level = (int)pyjson_get_int(pyjson_arr_get(pyjson_arr_get(cs, c), 0));
                cv.pk = (int)pyjson_get_int(pyjson_arr_get(pyjson_arr_get(cs, c), 1));
                VEC_PUSH(&v.combos, cv);
            }
            VEC_PUSH(&m->versions, v);
        }
        arr = jget(md, "states");
        for (size_t k = 0; k < pyjson_arr_len(arr); k++) {
            const PyJson *sd = pyjson_arr_get(arr, k);
            McState *s = move_catalog_state_new(jint(sd, "g"), jint(sd, "a"));
            replace_str(&s->label, sd, "label");
            replace_str(&s->stance, sd, "stance");
            jstrset(jget(sd, "versions"), &s->versions);
            s->effect = jbool(sd, "effect");
            s->vc_only = jbool(sd, "vc_only");
            VEC_PUSH(&m->states, s);
        }
        arr = jget(md, "hits");
        for (size_t k = 0; k < pyjson_arr_len(arr); k++) {
            const PyJson *hd = pyjson_arr_get(arr, k);
            McHit *h = move_catalog_hit_new(jint(hd, "n"));
            replace_str(&h->label, hd, "label");
            replace_str(&h->stance, hd, "stance");
            jstrset(jget(hd, "versions"), &h->versions);
            h->effect = jbool(hd, "effect");
            h->variable_counter = jbool(hd, "vc");
            h->vc_only = jbool(hd, "vc_only");
            VEC_PUSH(&m->hits, h);
        }
        VEC_PUSH(&cat->moves, m);
    }
    pyjson_free(spec);
    return cat;
}

/* The index of a pointer in its list; one function per element type, so that no pointer is read through another type. */
#define DEF_INDEX(name, T)                                                           static size_t name(T *const *v, size_t n, const T *p)                            {                                                                                    for (size_t i = 0; i < n; i++)                                                       if (v[i] == p) return i;                                                     util_die("test_move_catalog1: pointer not in its list");                         return 0;                                                                    }
DEF_INDEX(idx_move, McMove)
DEF_INDEX(idx_state, McState)
DEF_INDEX(idx_hit, McHit)

static void push_ref(StrList *l, char tag, size_t a)
{
    char buf[32];
    snprintf(buf, sizeof buf, "%c%zu", tag, a);
    strlist_push(l, buf);
}

static void put_move_ref(StrBuf *out, const McCatalog *cat, const McMove *m)
{
    StrList l = {0};
    if (!m) {
        sb_puts(out, "= none\n");
        return;
    }
    push_ref(&l, 'm', idx_move(cat->moves.v, cat->moves.n, m));
    dump_catalog1_put_str(out, l.v[0]);
    strlist_free(&l);
}

static void put_moves(StrBuf *out, const McCatalog *cat, const McMovePtrs *ms)
{
    StrList l = {0};
    for (size_t i = 0; i < ms->n; i++) push_ref(&l, 'm', idx_move(cat->moves.v, cat->moves.n, ms->v[i]));
    dump_catalog1_put_names(out, &l);
    strlist_free(&l);
}

static void run_model(const Mc1Case *tc, const char *method, StrBuf *out)
{
    McCatalog *cat = model_build(tc->text);
    const McMove *m = (tc->i >= 0 && (size_t)tc->i < cat->moves.n) ? cat->moves.v[tc->i] : NULL;
    if (!strcmp(method, "version")) {
        const McVersion *v = move_catalog_move_version(m, tc->b);
        if (!v) {
            sb_puts(out, "= none\n");
        } else {
            sb_puts(out, "= key=");
            dump_walk_put_q(out, v->key);
            sb_puts(out, " label=");
            dump_walk_put_q(out, v->label);
            sb_puts(out, " combos=[");
            for (size_t k = 0; k < v->combos.n; k++) sb_printf(out, "%s%d,%d", k ? " " : "", v->combos.v[k].level, v->combos.v[k].pk);
            sb_puts(out, "]\n");
        }
    } else if (!strcmp(method, "dropdown_label")) {
        char *r = move_catalog_move_dropdown_label(m);
        dump_catalog1_put_str(out, r);
        free(r);
    } else if (!strcmp(method, "states_for")) {
        McStatePtrs r = move_catalog_move_states_for(m, tc->b, (int)tc->j, tc->ints[0] != 0);
        StrList l = {0};
        for (size_t k = 0; k < r.n; k++) push_ref(&l, 's', idx_state(m->states.v, m->states.n, r.v[k]));
        dump_catalog1_put_names(out, &l);
        strlist_free(&l);
        VEC_FREE(&r);
    } else if (!strcmp(method, "hits_for")) {
        McHitPtrs r = move_catalog_move_hits_for(m, tc->b, (int)tc->j, tc->ints[0] != 0);
        StrList l = {0};
        for (size_t k = 0; k < r.n; k++) push_ref(&l, 'h', idx_hit(m->hits.v, m->hits.n, r.v[k]));
        dump_catalog1_put_names(out, &l);
        strlist_free(&l);
        VEC_FREE(&r);
    } else if (!strcmp(method, "primary_hit")) {
        int64_t v = 0;
        bool has = move_catalog_move_primary_hit(m, tc->b, (int)tc->j, &v);
        dump_catalog1_put_optint(out, has, v);
    } else if (!strcmp(method, "move_for_sp")) {
        put_move_ref(out, cat, move_catalog_catalog_move_for_sp(cat, tc->i != 0, tc->j));
    } else if (!strcmp(method, "moves_for_state")) {
        McMovePtrs r = move_catalog_catalog_moves_for_state(cat, tc->i, tc->j);
        put_moves(out, cat, &r);
        VEC_FREE(&r);
    } else if (!strcmp(method, "state_label")) {
        dump_catalog1_put_str(out, move_catalog_catalog_state_label(cat, tc->i, tc->j));
    } else if (!strcmp(method, "state_info")) {
        McMoveStates r = move_catalog_catalog_state_info(cat, tc->i, tc->j);
        StrList l = {0};
        for (size_t k = 0; k < r.n; k++) {
            const McMove *rm = r.v[k].move;
            char buf[48];
            snprintf(buf, sizeof buf, "m%zu.s%zu", idx_move(cat->moves.v, cat->moves.n, rm), idx_state(rm->states.v, rm->states.n, r.v[k].state));
            strlist_push(&l, buf);
        }
        dump_catalog1_put_names(out, &l);
        strlist_free(&l);
        VEC_FREE(&r);
    } else if (!strcmp(method, "moves_for_hit")) {
        McMovePtrs r = move_catalog_catalog_moves_for_hit(cat, tc->i);
        put_moves(out, cat, &r);
        VEC_FREE(&r);
    } else if (!strcmp(method, "hit_label")) {
        dump_catalog1_put_str(out, move_catalog_catalog_hit_label(cat, tc->i));
    } else if (!strcmp(method, "move_by_key")) {
        put_move_ref(out, cat, move_catalog_catalog_move_by_key(cat, tc->b));
    } else {
        util_die("test_move_catalog1: no model reader for %s", method);
    }
    move_catalog_catalog_free(cat);
}

/* ---- one case ---- */

static void run_case(const Mc1Case *tc, StrBuf *out)
{
    const McSrc *src = NULL;
    McSrc *own_src = NULL;
    const char *raw = NULL;
    const McDefs *defs = defs_of(tc->cid);
    const char *fn = tc->fn;
    const char *err = NULL;

    if (tc->kind == 1 && !strcmp(fn, "_dfs_collect_kw") && tc->b) {
        char *leaf = util_path_join("src", tc->b), *path = util_path_join(test_root(), leaf);
        own_src = move_catalog_src_from_text(tc->text, path);
        src = own_src;
        raw = tc->text;
        free(path);
        free(leaf);
    } else if (tc->kind == 1) {
        own_src = move_catalog_src_from_text(tc->text, NULL);
        src = own_src;
        raw = tc->text;
    } else if (tc->kind == 2) {
        const FileEntry *e = file_of(tc->text);
        src = e->src;
        raw = e->raw;
    }
    if (tc->kind && !src) {
        sb_puts(out, "(no source)\n");
        return;
    }

    if (!strcmp(fn, "humanize") || !strcmp(fn, "_title") || !strcmp(fn, "_clean_table_comment")) {
        char *r = !strcmp(fn, "humanize") ? move_catalog_humanize(tc->a) : !strcmp(fn, "_title") ? move_catalog_title(tc->a)
                                                                                                 : move_catalog_clean_table_comment(tc->a);
        dump_catalog1_put_str(out, r);
        free(r);
    } else if (!strcmp(fn, "phase_label")) {
        char *r = move_catalog_phase_label(tc->a, tc->b, tc->c);
        dump_catalog1_put_str(out, r);
        free(r);
    } else if (!strcmp(fn, "short_comment")) {
        char *r = move_catalog_short_comment(tc->a, tc->i);
        dump_catalog1_put_str(out, r);
        free(r);
    } else if (!strcmp(fn, "_set_params")) {
        StrList r = move_catalog_set_params(tc->a);
        dump_catalog1_put_names(out, &r);
        strlist_free(&r);
    } else if (!strcmp(fn, "parse_forms")) {
        PyJson *data = NULL;
        McForms *r;
        if (tc->a) {
            char *jerr = NULL;
            data = pyjson_loads(tc->a, strlen(tc->a), &jerr);
            if (!data) util_die("test_move_catalog1: %s", jerr);
        }
        r = move_catalog_parse_forms(data);
        dump_catalog1_put_forms(out, r);
        if (r) move_catalog_forms_free(r);
        pyjson_free(data);
    } else if (!strcmp(fn, "_version_set") || !strcmp(fn, "_version_key_for_combo")) {
        McVersionSet r = move_catalog_version_set(tc->i & 1, (tc->i >> 1) & 1, (uint32_t)tc->j);
        if (fn[1] == 'v' && fn[9] == 's') {
            dump_catalog1_put_version_set(out, &r);
        } else {
            CVer combo = {(int)tc->ints[0], (int)tc->ints[1]};
            dump_catalog1_put_str(out, move_catalog_version_key_for_combo(r.versions.v, r.versions.n, combo));
        }
        move_catalog_version_set_free(&r);
    } else if (!strcmp(fn, "_key_token") || !strcmp(fn, "_all_sw_button")) {
        StrList parts = split_list(tc->a, '\001');
        char *r = fn[1] == 'k' ? move_catalog_key_token(&parts) : move_catalog_all_sw_button(&parts);
        if (r) dump_catalog1_put_str(out, r);
        else sb_puts(out, "= none\n");
        free(r);
        strlist_free(&parts);
    } else if (!strcmp(fn, "_format_command")) {
        StrList groups = split_list(tc->c, '\001');
        StrList *keys = util_xcalloc(groups.n + 1, sizeof *keys);
        uint32_t pks = 0;
        char *r;
        for (size_t g = 0; g < groups.n; g++) keys[g] = split_list(groups.v[g], ' ');
        r = move_catalog_format_command(tc->a, tc->i, tc->b, keys, groups.n, &pks);
        sb_puts(out, "= ");
        dump_walk_put_q(out, r);
        sb_puts(out, " pks=[");
        if (pks & 1) sb_puts(out, (pks & 2) ? "0 1" : "0");
        else if (pks & 2) sb_puts(out, "1");
        sb_puts(out, "]\n");
        free(r);
        for (size_t g = 0; g < groups.n; g++) strlist_free(&keys[g]);
        free(keys);
        strlist_free(&groups);
    } else if (!strcmp(fn, "parse_command_infos")) {
        McCommandInfoVec r = move_catalog_parse_command_infos(src->stripped, defs, tc->i ? &src->funcs : NULL);
        dump_catalog1_put_command_infos(out, &r);
        move_catalog_command_infos_free(&r);
    } else if (!strcmp(fn, "_parse_commands")) {
        McAlts alts = {0};
        StrList refused = split_list(tc->c, ',');
        McCommandMap r = move_catalog_parse_commands(src->stripped, defs, &src->funcs, tc->i ? &alts : NULL, tc->c ? include_fn : NULL,
                                                     &refused);
        dump_catalog1_put_commands(out, &r, tc->i ? &alts : NULL);
        move_catalog_commands_free(&r);
        move_catalog_alts_free(&alts);
        strlist_free(&refused);
    } else if (!strcmp(fn, "_sp_type_compared")) {
        dump_catalog1_put_bool(out, move_catalog_sp_type_compared(src->stripped, defs, tc->i));
    } else if (!strcmp(fn, "_parse_sp_table")) {
        McSpTable t = move_catalog_parse_sp_table(raw, src->stripped);
        dump_catalog1_put_sp_table(out, &t);
        move_catalog_sp_table_free(&t);
    } else if (!strcmp(fn, "_dfs_collect")) {
        StrList roots = split_list(tc->a, '\001');
        CVer combos[4] = {{0, 0}, {0, 1}, {1, 0}, {1, 1}};
        McCollectOpts o;
        McCollected col;
        move_catalog_collect_opts_init(&o);
        o.stance = tc->b;
        o.has_sp_type = tc->i != 0;
        o.sp_type = tc->j;
        move_catalog_collected_init(&col);
        if (move_catalog_dfs_collect((const char *const *)roots.v, roots.n, src, defs, combos, 4, &o, &col, &err))
            dump_catalog1_put_collected(out, &col);
        else dump_catalog1_put_raised(out, err);
        move_catalog_collected_free(&col);
        strlist_free(&roots);
    } else if (!strcmp(fn, "_ck_level_map")) {
        McLevelMap r = {0};
        if (move_catalog_ck_level_map(src, defs, tc->a, &r, &err)) dump_catalog1_put_level_map(out, &r);
        else dump_catalog1_put_raised(out, err);
        move_catalog_level_map_free(&r);
    } else if (!strcmp(fn, "_called_functions")) {
        StrList r = move_catalog_called_functions(src, tc->a);
        dump_catalog1_put_names(out, &r);
        strlist_free(&r);
    } else if (!strcmp(fn, "_entry_type_and_levels")) {
        McLevelMap lv = {0};
        bool has_type = false;
        int64_t type = 0;
        if (move_catalog_entry_type_and_levels(src, defs, tc->ints, (size_t)tc->nints, &has_type, &type, &lv, &err))
            dump_catalog1_put_entry_type(out, has_type, type, &lv);
        else dump_catalog1_put_raised(out, err);
        move_catalog_level_map_free(&lv);
    } else if (!strcmp(fn, "_routine_2_value")) {
        int64_t v = 0;
        bool has = move_catalog_routine_2_value(tc->a, defs, &v);
        dump_catalog1_put_optint(out, has, v);
    } else if (!strcmp(fn, "_routine_2_fixed")) {
        StrList texts = {0};
        if (tc->i == 1) strlist_push(&texts, tc->a);
        else if (tc->i > 1) texts = split_list(tc->a, '\001');
        CHECK_INT_EQ(texts.n, tc->i);
        dump_catalog1_put_bool(out, move_catalog_routine_2_fixed((const char *const *)texts.v, texts.n, defs));
        strlist_free(&texts);
    } else if (!strcmp(fn, "assist_start")) {
        McAssistStart r;
        bool some = move_catalog_assist_start(src, defs, (int)tc->j, tc->i, &r);
        dump_catalog1_put_assist_start(out, some, &r);
    } else if (!strcmp(fn, "assist_air")) {
        McMove *mv = move_catalog_move_new("sp_x", "X");
        McOptMap checks = {0};
        McAssistStart st = {0};
        char *stance = NULL;
        opt_map(tc->a, &mv->start_routine_2);
        if (tc->b) {
            char *colon;
            stance = util_xstrdup(tc->b);
            colon = strchr(stance, ':');
            *colon = '\0';
            st.stance = stance;
            st.has_routine = strcmp(colon + 1, "none") != 0;
            st.routine = st.has_routine ? strtoll(colon + 1, NULL, 10) : 0;
        }
        if (tc->c) opt_map(tc->c, &checks);
        dump_catalog1_put_assist_air(out, move_catalog_assist_air(mv, tc->b ? &st : NULL, tc->c ? &checks : NULL));
        free(stance);
        move_catalog_optmap_free(&checks);
        move_catalog_move_free(mv);
    } else if (!strcmp(fn, "_check_routine_2")) {
        int64_t v = 0;
        bool has = move_catalog_check_routine_2(src, defs, tc->a, &v);
        dump_catalog1_put_optint(out, has, v);
    } else if (!strcmp(fn, "_start_routine_2")) {
        McOptMap r = move_catalog_start_routine_2(src, defs, tc->ints, (size_t)tc->nints);
        dump_catalog1_put_start_routine_2(out, &r);
        move_catalog_optmap_free(&r);
    } else if (!strcmp(fn, "_dfs_collect_kw")) {
        run_dfs_kw(tc, src, defs, out);
    } else if (!strcmp(fn, "_twin_commands")) {
        run_twin(tc, out);
    } else if (!strncmp(fn, "model:", 6)) {
        run_model(tc, fn + 6, out);
    } else if (!strcmp(fn, "OVERRIDE_DIR")) {
        char *r = move_catalog_override_dir(tc->b);
        dump_catalog1_put_str(out, r);
        free(r);
    } else {
        util_die("test_move_catalog1: no reader for %s", fn);
    }
    if (own_src) move_catalog_src_free(own_src);
}

static void test_cases(void)
{
    size_t n = sizeof MC1_CASES / sizeof MC1_CASES[0];
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < n; i++) {
        const Mc1Case *tc = &MC1_CASES[i];
        int before = test_failures;
        StrBuf want;
        sb_init(&want);
        if (tc->expected_parts)
            for (size_t k = 0; tc->expected_parts[k]; k++) sb_puts(&want, tc->expected_parts[k]);
        else sb_puts(&want, tc->expected);
        sb_clear(&sb);
        run_case(tc, &sb);
        /* a case on a file of src/ holds its lines as offsets from their function (docs/tests.md, "Pins") */
        if (tc->kind == 2 && line_pins_has_relative(want.s)) {
            char *rel = line_pins_relativize(sb.s, &file_of(tc->text)->src->funcs, NULL);
            sb_clear(&sb);
            sb_puts(&sb, rel);
            free(rel);
        }
        CHECK_STR_EQ(sb.s, want.s);
        sb_free(&want);
        if (test_failures != before) printf("  case %zu: %s (%s)\n", i, tc->label, tc->fn);
    }
    sb_free(&sb);
    caches_free();
}

/* ---- _twin_commands, ported from TwinTypeCommandTests ---- */

static bool compared_const(void *ctx, int64_t sp_type)
{
    (void)sp_type;
    return *(const bool *)ctx;
}

static bool compared_is_1(void *ctx, int64_t sp_type)
{
    (void)ctx;
    return sp_type == 1;
}

static McCommand cmd(const char *notation, uint32_t pks, bool hyper, bool air)
{
    McCommand c;
    c.notation = (char *)notation;
    c.pks = pks;
    c.is_hyper = hyper;
    c.is_air = air;
    return c;
}

static void check_twin(const McCommand *first, const McTwinOther *others, size_t n, McComparedFn f, void *ctx, const char *notation,
                       uint32_t pks, const char *alts_want)
{
    StrList alts = {0};
    McCommand r = move_catalog_twin_commands(first, others, n, &alts, f, ctx);
    char *joined = strlist_join(&alts, ",");
    CHECK_STR_EQ(r.notation, notation);
    CHECK_INT_EQ(r.pks, pks);
    CHECK_INT_EQ(r.is_hyper, first->is_hyper);
    CHECK_INT_EQ(r.is_air, first->is_air);
    CHECK_STR_EQ(joined, alts_want);
    free(joined);
    move_catalog_command_free(&r);
    strlist_free(&alts);
}

static void test_twin_commands(void)
{
    McCommand k = cmd("214+K", 2, true, false), p = cmd("214+P", 1, true, false);
    bool f = false, t = true;
    /* test_the_other_button_group_of_the_same_motion_joins */
    {
        McTwinOther o[2] = {{10, &k}, {11, &p}};
        check_twin(&k, o, 2, compared_const, &f, "214+K", 3, "214+P");
    }
    /* test_a_compared_type_another_motion_or_kind_stays_apart */
    {
        McCommand motion = cmd("236+P", 1, true, false), plain = cmd("214+P", 1, false, false), pp = cmd("214+PP", 1, true, false);
        McCommand p2 = cmd("214+P", 1, true, false);
        McTwinOther a[2] = {{10, &k}, {11, &p}};
        McTwinOther b[2] = {{10, &k}, {11, &motion}};
        McTwinOther c[2] = {{10, &k}, {11, &plain}};
        McTwinOther d[2] = {{10, &p2}, {11, &pp}};
        check_twin(&k, a, 2, compared_const, &t, "214+K", 2, "");
        check_twin(&k, b, 2, compared_const, &f, "214+K", 2, "");
        check_twin(&k, c, 2, compared_const, &f, "214+K", 2, "");
        check_twin(&p2, d, 2, compared_const, &f, "214+P", 1, "");
    }
    /* test_a_compared_first_type_joins_nothing */
    {
        McTwinOther o[2] = {{1, &p}, {7, &k}};
        check_twin(&p, o, 2, compared_is_1, NULL, "214+P", 1, "");
    }
    /* A first notation that is no twin shape (`P mash`), and an equal tuple that is not `first` (`c is first` is identity), are
     * the "twin ..." cases of move_catalog1_cases.inc, with the Python's results: test_cases runs them. */
}

/* ---- parse_forms: FormsConfigTests.test_parse, and the env of a form ---- */

static void test_forms_env(void)
{
    static const char json[] = "{\"forms\": {\"var\": \"obj_flag\", \"default\": \"normal\", \"forms\": {\"normal\": {\"value\": 0, \"name\": \"Sakura\"}, "
                               "\"dark\": {\"value\": 1, \"name\": \"Dark Sakura\", \"short\": \"Dark\", \"enter\": \"421+LK\", \"enter_setup\": \"gauge:3\"}}}}";
    char *jerr = NULL;
    PyJson *data = pyjson_loads(json, strlen(json), &jerr);
    McForms *cfg;
    StrMap env;
    SmapVal v;
    CHECK(data != NULL);
    if (!data) return;
    cfg = move_catalog_parse_forms(data);
    CHECK(cfg != NULL);
    if (cfg) {
        move_catalog_forms_env(cfg, "dark", &env);
        CHECK_INT_EQ(env.live, 1);
        CHECK(smap_get(&env, "obj_flag", &v));
        CHECK_INT_EQ(v.i, 1);
        smap_free(&env);
        CHECK(move_catalog_forms_get(cfg, "dark") != NULL);
        CHECK(move_catalog_forms_get(cfg, "zz") == NULL);
        move_catalog_forms_free(cfg);
    }
    pyjson_free(data);
}

void suite_move_catalog1(void);
void suite_move_catalog1(void)
{
    test_cases();
    test_twin_commands();
    test_forms_env();
}
