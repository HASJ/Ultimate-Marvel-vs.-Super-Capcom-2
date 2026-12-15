/* gen_build_timing: the timing half of tools/gen_movelists.py (lines 211 to 1326, disp_name through fill_timing). */
#include "gen_build_timing.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "input_log.h"
#include "pyre.h"
#include "rearm.h"

/* ---- module state and caches ---- */

static char *src_root_buf;
static bool routine_run_on = true;

typedef struct {
    McSrc *src;
    StrMap file_defs;
    bool has_file_defs;
    StrMap chain_ptrs;
    StrMap preview_tables;
    bool has_preview_tables;
} CachedSrc;

static StrMap src_cache;
static bool src_cache_init;

typedef struct {
    bool found;
    StrMap defs;
} HdrDefCacheEnt;

static StrMap hdr_defs_cache; /* "<path>" -> HdrDefCacheEnt * */
static bool hdr_defs_cache_init;

static StrMap defs_cache; /* "<root>\x1f<cid>" -> McDefs * */
static bool defs_cache_init;

typedef struct {
    bool found;
    bool steps;
} EffStepCacheEnt;

static StrMap eff_step_cache; /* "<path>\x1f<g>:<a" -> EffStepCacheEnt * */
static bool eff_step_cache_init;

static StrMap freeze_cache; /* "<root>" -> SmapVal.i */
static bool freeze_cache_init;

/* What state each file was in when a cache of this module read it. These caches are cleared (every move preview and every write of
 * the editor clear them) and filled again while the process runs, so the text they serve can be NEWER than the first read of the
 * file by the thread, which is the state input_log_note_file would give a hit (input_log.h). A hit notes the state the text was
 * read at instead (input_log_note_file_state), so a file put back to an older state on disk does not make a log that holds the newer
 * text current. The state is statted once per cache generation (the first fill of an entry since the caches were cleared), just before
 * the cache's read: for an entry filled by one read that is the state of the text. A file the entry rereads on its own (include/pl_def.h,
 * which the definitions of every character read again into defs->pl_values) is statted once per generation but read per character, so
 * its recorded state can be older than the text of a later fill; that is harmless, because this cache keeps only defs->values (from
 * plXX_def.h) and nothing here reads pl_values. A failed freeze fill forgets its state (fill_forget); a failed source load caches
 * NULL and keeps it. Keyed by a letter for the cache ("s" source, "d" definitions, "f" freeze) and the path; cleared with the caches. */
typedef struct {
    long long size;
    unsigned long long time;
} FillState;

static StrMap fill_states;
static bool fill_states_init;

static char *fill_key(char cache, const char *path)
{
    size_t n = strlen(path);
    char *key = util_xmalloc(n + 3);
    key[0] = cache;
    key[1] = '\x1f';
    memcpy(key + 2, path, n + 1);
    return key;
}

/* Before a cache reads path: remembers the state the file has now (the first fill since the caches were cleared). */
static void fill_remember(char cache, const char *path)
{
    char *key = fill_key(cache, path);
    if (!fill_states_init) {
        smap_init(&fill_states);
        fill_states_init = true;
    }
    if (!smap_get(&fill_states, key, NULL)) {
        FillState *fs = util_xmalloc(sizeof *fs);
        input_log_file_state(path, &fs->size, &fs->time);
        smap_set(&fill_states, key, smap_val_p(fs));
    }
    free(key);
}

/* A fill that failed: the next call stats the file again. */
static void fill_forget(char cache, const char *path)
{
    SmapVal sv;
    char *key = fill_key(cache, path);
    if (fill_states_init && smap_get(&fill_states, key, &sv)) {
        free(sv.p);
        smap_del(&fill_states, key);
    }
    free(key);
}

/* A hit of the cache on path: the log takes the state the text was read at (the state of the first note when none was remembered). */
static void fill_hit(char cache, const char *path)
{
    SmapVal sv;
    char *key;
    if (!input_log_active()) return; /* nothing to note: no allocation, no lookup */
    key = fill_key(cache, path);
    if (fill_states_init && smap_get(&fill_states, key, &sv)) {
        const FillState *fs = sv.p;
        input_log_note_file_state(path, fs->size, fs->time);
    } else {
        input_log_note_file(path);
    }
    free(key);
}

static char *defs_path(const char *root, int char_id, bool char_file)
{
    char name[64];
    if (char_file) snprintf(name, sizeof name, "include/pl%02x_def.h", (unsigned)char_id);
    else snprintf(name, sizeof name, "include/pl_def.h");
    return util_path_join(root, name);
}

/* The two files the definitions of a character are read from (move_catalog_src_parse_defs): before the read, and at a hit. */
static void defs_fill_remember(const char *root, int char_id)
{
    for (int k = 0; k < 2; k++) {
        char *p = defs_path(root, char_id, k == 0);
        fill_remember('d', p);
        free(p);
    }
}

static void defs_hit(const char *root, int char_id)
{
    for (int k = 0; k < 2; k++) {
        char *p = defs_path(root, char_id, k == 0);
        fill_hit('d', p);
        free(p);
    }
}

void gen_build_set_src_root(const char *root)
{
    free(src_root_buf);
    src_root_buf = root ? util_xstrdup(root) : NULL;
}

const char *gen_build_src_root(void)
{
    return src_root_buf ? src_root_buf : calc_root();
}

void gen_build_set_routine_run(bool on) { routine_run_on = on; }
bool gen_build_routine_run_enabled(void) { return routine_run_on; }

static GenSpawnFlagFn spawn_flag_override;
void gen_build_set_spawn_flag_override(GenSpawnFlagFn fn) { spawn_flag_override = fn; }

void gen_build_timing_clear_caches(void)
{
    size_t it;
    const char *k;
    SmapVal v;
    if (src_cache_init) {
        code_timing_reader_caches_clear();
        it = 0;
        while (smap_next(&src_cache, &it, &k, &v)) {
            CachedSrc *cs = v.p;
            if (cs) {
                if (cs->has_preview_tables) {
                    smap_free(&cs->preview_tables);
                    csrc_int_tables_free(&cs->chain_ptrs);
                }
                if (cs->has_file_defs) routine_run_defines_free(&cs->file_defs);
                move_catalog_src_free(cs->src);
                free(cs);
            }
        }
        smap_free(&src_cache);
        src_cache_init = false;
    }
    if (hdr_defs_cache_init) {
        it = 0;
        while (smap_next(&hdr_defs_cache, &it, &k, &v)) {
            HdrDefCacheEnt *ent = v.p;
            if (ent) {
                if (ent->found) smap_free(&ent->defs);
                free(ent);
            }
        }
        smap_free(&hdr_defs_cache);
        hdr_defs_cache_init = false;
    }
    if (defs_cache_init) {
        it = 0;
        while (smap_next(&defs_cache, &it, &k, &v)) move_catalog_src_defs_free(v.p);
        smap_free(&defs_cache);
        defs_cache_init = false;
    }
    if (eff_step_cache_init) {
        it = 0;
        while (smap_next(&eff_step_cache, &it, &k, &v)) free(v.p);
        smap_free(&eff_step_cache);
        eff_step_cache_init = false;
    }
    if (freeze_cache_init) {
        smap_free(&freeze_cache);
        freeze_cache_init = false;
    }
    if (fill_states_init) {
        size_t fit = 0;
        while (smap_next(&fill_states, &fit, &k, &v)) free(v.p);
        smap_free(&fill_states);
        fill_states_init = false;
    }
}


static CachedSrc *load_cached_src(const char *path)
{
    SmapVal sv;
    McSrc *src;
    CachedSrc *cs;
    if (!src_cache_init) {
        smap_init(&src_cache);
        src_cache_init = true;
    }
    if (smap_get(&src_cache, path, &sv)) {
        fill_hit('s', path); /* a hit reads nothing but still depends on the file (or on its absence), as it was when the text was read */
        return sv.p;
    }
    fill_remember('s', path);
    src = move_catalog_src_load(path);
    if (!src) {
        smap_set(&src_cache, path, smap_val_p(NULL));
        return NULL;
    }
    cs = util_xcalloc(1, sizeof *cs);
    cs->src = src;
    smap_set(&src_cache, path, smap_val_p(cs));
    return cs;
}

const McSrc *gen_build_load_src(const char *path)
{
    CachedSrc *cs = load_cached_src(path);
    return cs ? cs->src : NULL;
}

static CachedSrc *load_char_src(int char_id)
{
    char rel[32];
    char *path;
    CachedSrc *cs;
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)(char_id & 0xFF));
    path = util_path_join(gen_build_src_root(), rel);
    cs = load_cached_src(path);
    free(path);
    return cs;
}

static const StrMap *load_header_defines(const char *root, const char *rel)
{
    char *path = util_path_join(root, rel);
    SmapVal sv;
    HdrDefCacheEnt *ent;
    char *raw;
    if (!hdr_defs_cache_init) {
        smap_init(&hdr_defs_cache);
        hdr_defs_cache_init = true;
    }
    if (smap_get(&hdr_defs_cache, path, &sv)) {
        ent = sv.p;
        fill_hit('h', path);
        free(path);
        return ent->found ? &ent->defs : NULL;
    }
    fill_remember('h', path);
    raw = util_read_text(path);
    ent = util_xcalloc(1, sizeof *ent);
    if (raw) {
        char *stripped = csrc_strip_comments(raw);
        ent->found = true;
        ent->defs = code_timing_parse_defines(stripped);
        free(stripped);
        free(raw);
    }
    smap_set(&hdr_defs_cache, path, smap_val_p(ent));
    free(path);
    return ent->found ? &ent->defs : NULL;
}

static const McDefs *cached_defs(int char_id)
{
    StrBuf key;
    SmapVal sv;
    McDefs *defs;
    const char *root = gen_build_src_root();
    if (!defs_cache_init) {
        smap_init(&defs_cache);
        defs_cache_init = true;
    }
    sb_init(&key);
    sb_printf(&key, "%s\x1f%d", root, char_id);
    if (smap_get(&defs_cache, key.s, &sv)) {
        defs_hit(root, char_id);
        sb_free(&key);
        return sv.p;
    }
    defs_fill_remember(root, char_id);
    defs = move_catalog_src_parse_defs(root, char_id);
    smap_set(&defs_cache, key.s, smap_val_p(defs));
    sb_free(&key);
    return defs;
}

StrMap gen_build_consts_for(int char_id, const McSrc *src)
{
    const McDefs *defs = cached_defs(char_id);
    StrMap file_d = code_timing_parse_defines(src->stripped);
    StrMap out;
    size_t it = 0;
    const char *k;
    SmapVal v;
    smap_copy(&out, &defs->values);
    while (smap_next(&file_d, &it, &k, &v)) smap_set(&out, k, v);
    smap_free(&file_d);
    return out;
}

/* ---- small helpers ---- */

static void set_err(char **err, char *msg)
{
    if (err) *err = msg;
    else free(msg);
}

static void replace_str(char **dst, const char *s)
{
    char *copy = util_xstrdup(s);
    free(*dst);
    *dst = copy;
}

static const PyJson *routines_get(const PyJson *routines, int64_t g, int64_t a)
{
    char key[48];
    const PyJson *arr;
    if (!routines || pyjson_type(routines) != PYJSON_OBJECT) return NULL;
    snprintf(key, sizeof key, "%lld:%lld", (long long)g, (long long)a);
    arr = pyjson_obj_get(routines, key);
    if (!arr || pyjson_type(arr) != PYJSON_ARRAY || pyjson_arr_len(arr) == 0) return NULL;
    return arr;
}

static bool json_truthy(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(v);
    case PYJSON_INT: return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(v) != 0.0;
    case PYJSON_STRING: return pyjson_get_str(v)[0] != '\0';
    case PYJSON_ARRAY: return pyjson_arr_len(v) > 0;
    case PYJSON_OBJECT: return pyjson_obj_len(v) > 0;
    default: return false;
    }
}

static char *json_to_str(const PyJson *v)
{
    if (!v || pyjson_type(v) == PYJSON_NULL) return util_xstrdup("None");
    if (pyjson_type(v) == PYJSON_STRING) return util_xstrdup(pyjson_get_str(v));
    if (pyjson_type(v) == PYJSON_INT) {
        char buf[32];
        snprintf(buf, sizeof buf, "%lld", (long long)pyjson_get_int(v));
        return util_xstrdup(buf);
    }
    if (pyjson_type(v) == PYJSON_BOOL) return util_xstrdup(pyjson_get_bool(v) ? "True" : "False");
    return pyjson_dumps(v, -1, false, false);
}

static bool parse_int_val(const PyJson *v, int64_t *out)
{
    if (!v) return false;
    if (pyjson_type(v) == PYJSON_INT) {
        *out = pyjson_get_int(v);
        return true;
    }
    if (pyjson_type(v) == PYJSON_STRING) return util_py_int(pyjson_get_str(v), 0, out);
    return false;
}

static bool ends_with_c(const char *s)
{
    size_t n = strlen(s);
    return n >= 2 && s[n - 2] == '.' && (s[n - 1] == 'c' || s[n - 1] == 'C');
}

static StrList effect_file_paths(int char_id)
{
    char *srcdir = util_path_join(gen_build_src_root(), "src");
    char pat1[32], pat2[32];
    StrList l1, l2, out = {0};
    snprintf(pat1, sizeof pat1, "shl%02x_*.c", (unsigned)(char_id & 0xFF));
    snprintf(pat2, sizeof pat2, "pls%02x_*.c", (unsigned)(char_id & 0xFF));
    l1 = util_list_dir(srcdir, pat1);
    l2 = util_list_dir(srcdir, pat2);
    for (size_t i = 0; i < l1.n; i++) {
        if (ends_with_c(l1.v[i])) {
            char *p = util_path_join(srcdir, l1.v[i]);
            strlist_push(&out, p);
            free(p);
        }
    }
    for (size_t i = 0; i < l2.n; i++) {
        if (ends_with_c(l2.v[i])) {
            char *p = util_path_join(srcdir, l2.v[i]);
            strlist_push(&out, p);
            free(p);
        }
    }
    strlist_free(&l1);
    strlist_free(&l2);
    free(srcdir);
    return out;
}

/* ---- row display and property helpers ---- */

PyJson *gen_build_row_values(const GenRow *row)
{
    PyJson *obj = pyjson_new_object();
    pyjson_obj_set(obj, "st", pyjson_new_cstr(row->st));
    pyjson_obj_set(obj, "act", pyjson_new_cstr(row->act));
    pyjson_obj_set(obj, "rec", pyjson_new_cstr(row->rec));
    pyjson_obj_set(obj, "hit", pyjson_new_cstr(row->hit));
    pyjson_obj_set(obj, "blk", pyjson_new_cstr(row->blk));
    return obj;
}

char *gen_build_disp_name(const GenRow *row)
{
    char *cl = gen_render_clean(row->name);
    if (!row->child) return cl;
    {
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "  > ");
        sb_puts(&sb, cl);
        free(cl);
        return sb_take(&sb);
    }
}

const char *gen_build_code_defence_prop(const char *flag, const StrList *props)
{
    if (!flag) return "";
    if (!strcmp(flag, "Armor")) return "Armor";
    if (!strcmp(flag, "NoHurt")) {
        if (props) {
            for (size_t i = 0; i < props->n; i++)
                if (util_startswith(props->v[i], "Invuln")) return "";
        }
        return "Invuln";
    }
    return "";
}

/* ---- code readers ---- */

CtInitStep *gen_build_init_step_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                   const PyJson *routines)
{
    CachedSrc *cs;
    StrMap consts;
    CtInitStep *result = NULL;
    if (!data) return NULL;
    cs = load_char_src((int)data->char_id);
    if (!cs) return NULL;
    consts = gen_build_consts_for((int)data->char_id, cs->src);
    for (size_t i = 0; i < n_states; i++) {
        const PyJson *names;
        size_t nn;
        CtAnim anim;
        CtInitStep **found;
        bool all_ok = true, all_same = true;
        if (states[i].effect) continue;
        names = routines_get(routines, states[i].group, states[i].anim);
        if (!names) continue;
        nn = pyjson_arr_len(names);
        anim.group = states[i].group;
        anim.anim = states[i].anim;
        found = util_xcalloc(nn, sizeof *found);
        for (size_t j = 0; j < nn; j++) {
            found[j] = code_timing_init_step(&cs->src->funcs, pyjson_get_str(pyjson_arr_get(names, j)), &anim,
                                             &cs->src->tables, &consts);
            if (!found[j]) all_ok = false;
        }
        if (all_ok) {
            for (size_t j = 1; j < nn; j++) {
                if (found[j]->steps != found[0]->steps) {
                    all_same = false;
                    break;
                }
            }
            if (all_same) {
                result = found[0];
                found[0] = NULL;
            }
        }
        for (size_t j = 0; j < nn; j++) code_timing_init_step_free(found[j]);
        free(found);
        break;
    }
    smap_free(&consts);
    return result;
}

FcCall *gen_build_flash_call_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                const PyJson *routines)
{
    CachedSrc *cs;
    VEC(FcStateFuncs) fighter = {0};
    StrMap consts;
    FcCall *res = NULL;
    if (!data) return NULL;
    cs = load_char_src((int)data->char_id);
    if (!cs) return NULL;
    for (size_t i = 0; i < n_states; i++) {
        const PyJson *names;
        size_t pos = fighter.n;
        if (states[i].effect) continue;
        names = routines_get(routines, states[i].group, states[i].anim);
        if (!names) continue;
        for (size_t j = 0; j < fighter.n; j++) {
            if (fighter.v[j].state.group == states[i].group && fighter.v[j].state.anim == states[i].anim) {
                pos = j;
                break;
            }
        }
        if (pos < fighter.n) {
            strlist_free(&fighter.v[pos].funcs);
        } else {
            FcStateFuncs item = {{states[i].group, states[i].anim}, {0}};
            VEC_PUSH(&fighter, item);
        }
        for (size_t j = 0; j < pyjson_arr_len(names); j++) {
            strlist_push(&fighter.v[pos].funcs, pyjson_get_str(pyjson_arr_get(names, j)));
        }
    }
    if (fighter.n > 0) {
        consts = gen_build_consts_for((int)data->char_id, cs->src);
        res = flash_call_find(&cs->src->funcs, fighter.v, fighter.n, &cs->src->tables, &consts);
        smap_free(&consts);
    }
    for (size_t i = 0; i < fighter.n; i++) strlist_free(&fighter.v[i].funcs);
    VEC_FREE(&fighter);
    return res;
}

void gen_build_end_entered_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, FdGAVec *out)
{
    CachedSrc *cs;
    StrMap consts;
    FdGAVec fighter = {0};
    out->n = 0;
    if (!data) return;
    cs = load_char_src((int)data->char_id);
    if (!cs) return;
    consts = gen_build_consts_for((int)data->char_id, cs->src);
    for (size_t i = 0; i < n_states; i++) {
        if (!states[i].effect) {
            FdGA ga = {states[i].group, states[i].anim};
            VEC_PUSH(&fighter, ga);
        }
    }
    for (size_t i = 0; i + 1 < fighter.n; i++) {
        FdGA before = fighter.v[i], after = fighter.v[i + 1];
        const PyJson *after_r = routines_get(routines, after.group, after.anim);
        CtAnim after_anim = {after.group, after.anim};
        bool all_end = true, all_set = true;
        if (!after_r) continue;
        for (size_t j = 0; j < pyjson_arr_len(after_r); j++) {
            const char *k = code_timing_handover_by_end(&cs->src->funcs, pyjson_get_str(pyjson_arr_get(after_r, j)),
                                                        &after_anim, &cs->src->tables, &consts);
            if (!k || strcmp(k, "end") != 0) all_end = false;
            if (!k || strcmp(k, "set") != 0) all_set = false;
        }
        if (all_end) {
            VEC_PUSH(out, after);
        } else if (all_set) {
            const PyJson *before_r = routines_get(routines, before.group, before.anim);
            if (before_r) {
                for (size_t j = 0; j < pyjson_arr_len(before_r); j++) {
                    if (code_timing_bumps_on_end(&cs->src->funcs, pyjson_get_str(pyjson_arr_get(before_r, j))) == 1) {
                        VEC_PUSH(out, after);
                        break;
                    }
                }
            }
        }
    }
    VEC_FREE(&fighter);
    smap_free(&consts);
}

void gen_build_effect_steps_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                               const PyJson *routines, GenEffSteps *out)
{
    StrList paths = {0};
    bool paths_loaded = false;
    out->n = 0;
    if (!data) return;
    if (!eff_step_cache_init) {
        smap_init(&eff_step_cache);
        eff_step_cache_init = true;
    }
    for (size_t i = 0; i < n_states; i++) {
        const PyJson *names;
        if (!states[i].effect) continue;
        names = routines_get(routines, states[i].group, states[i].anim);
        if (!names) continue;
        if (!paths_loaded) {
            paths = effect_file_paths((int)data->char_id);
            paths_loaded = true;
        }
        for (size_t pi = 0; pi < paths.n; pi++) {
            const McSrc *src = gen_build_load_src(paths.v[pi]);
            bool has_any = false;
            StrBuf key;
            SmapVal sv;
            EffStepCacheEnt *ent;
            if (!src) continue;
            for (size_t j = 0; j < pyjson_arr_len(names); j++) {
                if (smap_get(&src->funcs, pyjson_get_str(pyjson_arr_get(names, j)), NULL)) {
                    has_any = true;
                    break;
                }
            }
            if (!has_any) continue;
            sb_init(&key);
            sb_printf(&key, "%s\x1f%lld:%lld", paths.v[pi], (long long)states[i].group, (long long)states[i].anim);
            if (smap_get(&eff_step_cache, key.s, &sv)) {
                defs_hit(gen_build_src_root(), (int)data->char_id); /* the consts of the miss */
                ent = sv.p;
            } else {
                CtAnim anim = {states[i].group, states[i].anim};
                StrMap consts = gen_build_consts_for((int)data->char_id, src);
                CtInitStep *st = code_timing_effect_init_step(&src->funcs, &anim, &src->tables, &consts);
                smap_free(&consts);
                ent = util_xcalloc(1, sizeof *ent);
                ent->found = st != NULL;
                ent->steps = st != NULL && st->steps;
                code_timing_init_step_free(st);
                smap_set(&eff_step_cache, key.s, smap_val_p(ent));
            }
            sb_free(&key);
            if (ent->found) {
                if (ent->steps) {
                    FdEffStep es = {states[i].group, states[i].anim, 1};
                    VEC_PUSH(out, es);
                }
                break;
            }
        }
    }
    strlist_free(&paths);
}

void gen_build_spawn_hint_free(GenSpawnHint *h)
{
    if (!h) return;
    free(h->signal_buf);
    VEC_FREE(&h->eff_step);
    VEC_FREE(&h->end_entered);
    VEC_FREE(&h->flag_prior);
    memset(h, 0, sizeof *h);
}

bool gen_build_spawn_hint_for(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, const PyJson *over, GenSpawnHint *out, char **err)
{
    bool over_obj = over && pyjson_type(over) == PYJSON_OBJECT && pyjson_obj_len(over) > 0;
    CtInitStep *step;
    bool has_first = false;
    FdGA first = {0, 0};
    int64_t rival = 0, late = 0, type_mask = 0, delay = 0;
    const char *flag_field = "";
    bool has_flag_value = false;
    int64_t flag_value = 0;
    bool steps, flagged;

    memset(out, 0, sizeof *out);
    if (over_obj && !json_truthy(pyjson_obj_get(over, "source"))) {
        set_err(err, util_xstrdup("a `spawn` override needs a `source` (s_plXX.c:line)"));
        return false;
    }

    step = gen_build_init_step_of(data, states, n_states, routines);
    for (size_t i = 0; i < n_states; i++) {
        if (!states[i].effect && routines_get(routines, states[i].group, states[i].anim)) {
            has_first = true;
            first.group = states[i].group;
            first.anim = states[i].anim;
            break;
        }
    }
    steps = step != NULL && step->steps;
    code_timing_init_step_free(step);

    if (over_obj) {
        const PyJson *sv = pyjson_obj_get(over, "signal");
        const PyJson *step_v = pyjson_obj_get(over, "step");
        const PyJson *rv = pyjson_obj_get(over, "rival");
        const PyJson *dv = pyjson_obj_get(over, "delay");
        out->signal_buf = sv ? json_to_str(sv) : util_xstrdup("");
        if (step_v) steps = json_truthy(step_v);
        if (json_truthy(rv)) {
            char *rs = json_to_str(rv);
            if (!util_py_int(rs, 0, &rival)) {
                free(rs);
                gen_build_spawn_hint_free(out);
                set_err(err, util_xstrdup("invalid spawn rival"));
                return false;
            }
            free(rs);
        }
        if (dv && pyjson_type(dv) == PYJSON_INT) delay = pyjson_get_int(dv);
    } else {
        out->signal_buf = util_xstrdup("");
    }
    flagged = out->signal_buf[0] != '\0';

    if (data && !flagged) {
        CachedSrc *cs = load_char_src((int)data->char_id);
        StrList names = {0};
        for (size_t i = 0; i < n_states; i++) {
            const PyJson *arr;
            if (states[i].effect) continue;
            arr = routines_get(routines, states[i].group, states[i].anim);
            if (!arr) continue;
            for (size_t j = 0; j < pyjson_arr_len(arr); j++) {
                strlist_push(&names, pyjson_get_str(pyjson_arr_get(arr, j)));
            }
        }
        if (cs && names.n > 0) {
            StrMap consts = gen_build_consts_for((int)data->char_id, cs->src);
            CtSpawnFlag *flag = NULL;
            CtStatus st = spawn_flag_override
                              ? spawn_flag_override(&cs->src->funcs, names.v[0], &cs->src->tables, &consts, &flag)
                              : code_timing_spawn_flag(&cs->src->funcs, names.v[0], &cs->src->tables, &consts, &flag);
            smap_free(&consts);
            if (st != CT_OK) {
                code_timing_err_clear();
                flag = NULL;
            }
            if (flag && !flag->same_anim) {
                for (size_t i = 2; i < names.n; i++) {
                    if (!strcmp(flag->func, names.v[i])) {
                        code_timing_spawn_flag_free(flag);
                        flag = NULL;
                        break;
                    }
                }
            }
            if (flag) {
                flagged = true;
                if (!strcmp(flag->kind, "end")) {
                    replace_str(&out->signal_buf, "end");
                } else {
                    rival = !strcmp(flag->kind, "rival") ? flag->mask : 0;
                    type_mask = (!strcmp(flag->kind, "type") || !strcmp(flag->kind, "flag1") || !strcmp(flag->kind, "prm"))
                                    ? flag->mask
                                    : 0;
                    has_flag_value = flag->has_value;
                    flag_value = flag->value;
                    for (size_t i = 0; i < flag->prior.n; i++) {
                        FdFlagPrior fp = {flag->prior.v[i].mask, flag->prior.v[i].has_value, flag->prior.v[i].value};
                        VEC_PUSH(&out->flag_prior, fp);
                    }
                    if (!strcmp(flag->kind, "flag1") || !strcmp(flag->kind, "prm") || flag->has_value || flag->prior.n > 0) {
                        flag_field = flag->kind;
                    }
                    late = flag->late ? 1 : 0;
                }
                code_timing_spawn_flag_free(flag);
            }
        }
        strlist_free(&names);
    }

    gen_build_effect_steps_of(data, states, n_states, routines, &out->eff_step);
    gen_build_end_entered_of(data, states, n_states, routines, &out->end_entered);
    if (over_obj) {
        const PyJson *ee = pyjson_obj_get(over, "end_entered");
        if (ee && pyjson_type(ee) == PYJSON_ARRAY) {
            for (size_t i = 0; i < pyjson_arr_len(ee); i++) {
                int64_t eg = 0, ea = 0;
                char *rerr = NULL;
                if (!move_catalog_ref(pyjson_arr_get(ee, i), &eg, &ea, &rerr)) {
                    gen_build_spawn_hint_free(out);
                    set_err(err, rerr);
                    return false;
                }
                {
                    FdGA ga = {eg, ea};
                    VEC_PUSH(&out->end_entered, ga);
                }
            }
        }
    }

    out->hint.step = steps ? 1 : 0;
    out->hint.rival = rival;
    out->hint.signal = out->signal_buf;
    out->hint.delay = delay;
    out->hint.late = late;
    out->hint.flagged = flagged;
    out->hint.has_step_state = has_first;
    out->hint.step_state = first;
    out->hint.eff_step = out->eff_step.v;
    out->hint.n_eff_step = out->eff_step.n;
    out->hint.end_entered = out->end_entered.v;
    out->hint.n_end_entered = out->end_entered.n;
    out->hint.type_mask = type_mask;
    out->hint.flag_field = flag_field;
    out->hint.has_flag_value = has_flag_value;
    out->hint.flag_value = flag_value;
    out->hint.flag_prior = out->flag_prior.v;
    out->hint.n_flag_prior = out->flag_prior.n;
    return true;
}

typedef struct {
    int64_t g, a;
    FdTiming t;
} EffSeq;

static int boxed_cb(void *ctx, int64_t g, int64_t a)
{
    const FdPlDatCharData *data = ctx;
    const FdFrames *fr = frame_data_frames(data, g, a);
    FdTiming t;
    int res;
    if (!fr || fr->n == 0) return -1;
    frame_data_compute_sequence_timing(fr->v, fr->n, data->frame_boxes.v, data->frame_boxes.n, FRAME_DATA_HOLD_DUR,
                                       false, &t);
    res = (t.has_startup && t.startup == 1) ? 1 : 0;
    frame_data_timing_free(&t);
    return res;
}

static bool pick_effect_file(const FdPlDatCharData *data, const GenState *states, size_t n_states, const PyJson *routines,
                             const FdTiming *timing, const McSrc **src_out, StrList *anchors_out, EffSeq *chosen_out)
{
    VEC(EffSeq) seqs = {0};
    size_t chosen_idx;
    const PyJson *names;
    StrList paths;
    bool found = false;

    if (!data || !timing->projectile) return false;
    for (size_t i = 0; i < n_states; i++) {
        const FdFrames *fr;
        EffSeq s;
        if (!states[i].effect) continue;
        fr = frame_data_frames(data, states[i].group, states[i].anim);
        if (!fr || fr->n == 0) continue;
        s.g = states[i].group;
        s.a = states[i].anim;
        frame_data_compute_sequence_timing(fr->v, fr->n, data->frame_boxes.v, data->frame_boxes.n, FRAME_DATA_HOLD_DUR,
                                           false, &s.t);
        VEC_PUSH(&seqs, s);
    }
    if (!seqs.n) return false;
    chosen_idx = 0;
    for (size_t i = 0; i < seqs.n; i++) {
        if (frame_data_timing_is_attack(&seqs.v[i].t)) {
            chosen_idx = i;
            break;
        }
    }
    names = routines_get(routines, seqs.v[chosen_idx].g, seqs.v[chosen_idx].a);
    if (!names) {
        for (size_t i = 0; i < seqs.n; i++) frame_data_timing_free(&seqs.v[i].t);
        VEC_FREE(&seqs);
        return false;
    }

    paths = effect_file_paths((int)data->char_id);
    for (size_t pi = 0; pi < paths.n; pi++) {
        const McSrc *src = gen_build_load_src(paths.v[pi]);
        bool any = false;
        if (!src) continue;
        for (size_t j = 0; j < pyjson_arr_len(names); j++) {
            if (smap_get(&src->funcs, pyjson_get_str(pyjson_arr_get(names, j)), NULL)) {
                any = true;
                break;
            }
        }
        if (!any) continue;
        *src_out = src;
        for (size_t si = 0; si < seqs.n; si++) {
            const PyJson *rn = routines_get(routines, seqs.v[si].g, seqs.v[si].a);
            if (!rn) continue;
            for (size_t j = 0; j < pyjson_arr_len(rn); j++) {
                const char *fn = pyjson_get_str(pyjson_arr_get(rn, j));
                if (smap_get(&src->funcs, fn, NULL)) strlist_push(anchors_out, fn);
            }
        }
        chosen_out->g = seqs.v[chosen_idx].g;
        chosen_out->a = seqs.v[chosen_idx].a;
        frame_data_timing_copy(&chosen_out->t, &seqs.v[chosen_idx].t);
        found = true;
        break;
    }

    strlist_free(&paths);
    for (size_t i = 0; i < seqs.n; i++) frame_data_timing_free(&seqs.v[i].t);
    VEC_FREE(&seqs);
    return found;
}

bool gen_build_shot_hit_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           const PyJson *routines, const FdTiming *timing, ShotHit *out)
{
    const McSrc *src = NULL;
    StrList anchors = {0}, aux_texts = {0};
    EffSeq chosen = {0};
    StrMap consts;
    int owner;
    bool has_lag = false, has_rearm = false;
    int64_t lag = 0;
    ShotRearm sr = {0};

    memset(out, 0, sizeof *out);
    if (!pick_effect_file(data, states, n_states, routines, timing, &src, &anchors, &chosen)) return false;

    consts = gen_build_consts_for((int)data->char_id, src);
    owner = shot_hit_owner_stop(&src->funcs, &anchors, &src->tables);
    if (!chosen.t.has_startup || chosen.t.startup == 0 || chosen.t.startup == 1) {
        has_lag = shot_hit_register_lag(&src->funcs, &anchors, boxed_cb, (void *)data, &src->tables, &consts,
                                        src->stripped, &lag);
    }
    {
        char *srcdir = util_path_join(gen_build_src_root(), "src");
        char pat[32];
        StrList pls;
        snprintf(pat, sizeof pat, "pls%02x_*.c", (unsigned)(data->char_id & 0xFF));
        pls = util_list_dir(srcdir, pat);
        for (size_t i = 0; i < pls.n; i++) {
            if (ends_with_c(pls.v[i])) {
                char *p = util_path_join(srcdir, pls.v[i]);
                const McSrc *ps = gen_build_load_src(p);
                if (ps) strlist_push(&aux_texts, ps->stripped);
                free(p);
            }
        }
        strlist_free(&pls);
        free(srcdir);
    }
    if (shot_hit_rearm(&src->funcs, &anchors, &src->tables, &aux_texts, &has_rearm, &sr) != CT_OK) {
        code_timing_err_clear();
        has_rearm = false;
    }

    smap_free(&consts);
    strlist_free(&aux_texts);
    strlist_free(&anchors);
    frame_data_timing_free(&chosen.t);

    if (owner == -1 && !has_lag && !has_rearm) return false;
    out->owner_stop = owner;
    out->has_lag = has_lag;
    out->lag = lag;
    if (has_rearm) {
        out->has_rearm_hits = true;
        out->rearm_hits = sr.hits;
        out->has_rearm_period = true;
        out->rearm_period = sr.period;
        out->rearm_pre_dec = sr.pre_dec;
    }
    return true;
}

bool gen_build_shot_atck_no_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                               const PyJson *routines, const FdTiming *timing, GenOptionalInt level, int64_t *out)
{
    const McSrc *src = NULL;
    StrList anchors = {0};
    EffSeq chosen = {0};
    StrMap consts;
    CtAnim target;
    bool ok;

    if (!pick_effect_file(data, states, n_states, routines, timing, &src, &anchors, &chosen)) return false;
    consts = gen_build_consts_for((int)data->char_id, src);
    target.group = chosen.g;
    target.anim = chosen.a;
    ok = shot_hit_atck_no(&src->funcs, &anchors, &target, level.present ? &level.value : NULL, &src->tables, &consts,
                          src->stripped, out);
    smap_free(&consts);
    strlist_free(&anchors);
    frame_data_timing_free(&chosen.t);
    return ok;
}

/* ---- busy_timer, loops, freeze, hit row ---- */

static int64_t state_ref_length(const FdPlDatCharData *data, const GenState *states, size_t n_states, const PyJson *ref)
{
    char *s = json_to_str(ref);
    StrList parts = util_py_split(s, ":");
    int64_t g = 0, a = 0, total = 0;
    bool has_state = false;
    free(s);
    if (parts.n >= 2 && util_py_int(parts.v[0], 10, &g) && util_py_int(parts.v[1], 10, &a)) {
        for (size_t i = 0; i < n_states; i++) {
            if (states[i].group == g && states[i].anim == a && !states[i].effect) {
                has_state = true;
                break;
            }
        }
        if (has_state) {
            const FdFrames *fr = frame_data_frames(data, g, a);
            if (fr && fr->n > 0) {
                FdTiming t;
                frame_data_compute_sequence_timing(fr->v, fr->n, data->frame_boxes.v, data->frame_boxes.n,
                                                   FRAME_DATA_HOLD_DUR, false, &t);
                total = t.total;
                frame_data_timing_free(&t);
            }
        }
    }
    strlist_free(&parts);
    return total;
}

int64_t gen_build_busy_timer_extra(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                   const PyJson *busy_timer, bool summed)
{
    const PyJson *tv, *rv, *fv, *then_v;
    int64_t ticks = 0, overlap = 0, then = 0;
    if (!busy_timer || pyjson_type(busy_timer) != PYJSON_OBJECT) return 0;
    tv = pyjson_obj_get(busy_timer, "ticks");
    if (tv && json_truthy(tv)) parse_int_val(tv, &ticks);
    rv = pyjson_obj_get(busy_timer, "state");
    if (rv && json_truthy(rv)) {
        int64_t total = state_ref_length(data, states, n_states, rv);
        if (total) {
            int64_t from_v = total;
            fv = pyjson_obj_get(busy_timer, "from");
            if (fv && pyjson_type(fv) != PYJSON_NULL) parse_int_val(fv, &from_v);
            overlap = total - from_v > 0 ? total - from_v : 0;
        }
    }
    if (!summed) {
        then_v = pyjson_obj_get(busy_timer, "then");
        if (then_v && pyjson_type(then_v) == PYJSON_ARRAY) {
            for (size_t i = 0; i < pyjson_arr_len(then_v); i++) {
                then += state_ref_length(data, states, n_states, pyjson_arr_get(then_v, i));
            }
        }
    }
    return ticks - overlap + then;
}

static bool is_state_ref_str(const PyJson *v)
{
    PyReMatch *m;
    if (!v || pyjson_type(v) != PYJSON_STRING) return false;
    m = pyre_fullmatch(pyre_cached("\\d+:\\d+", 0), pyjson_get_str(v), 0, PYRE_END);
    if (!m) return false;
    pyre_match_free(m);
    return true;
}

static bool is_whole_ge(const PyJson *v, int64_t low)
{
    return v && pyjson_type(v) == PYJSON_INT && pyjson_get_int(v) >= low;
}

static bool is_nonblank_str(const PyJson *v)
{
    char *st;
    bool ok;
    if (!v || pyjson_type(v) != PYJSON_STRING) return false;
    st = util_py_strip(pyjson_get_str(v));
    ok = st[0] != '\0';
    free(st);
    return ok;
}

static char *fmt_bad_val(const char *where, const char *why, const char *label, const PyJson *obj)
{
    char *js = obj ? pyjson_dumps(obj, -1, false, false) : util_xstrdup("null");
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s: %s (%s is %s)", where, why, label, js);
    free(js);
    return sb_take(&sb);
}

bool gen_build_validate_busy_timer(const PyJson *bt, const char *where, char **err)
{
    static const char *const keys[5] = {"ticks", "state", "from", "then", "source"};
    const PyJson *v;
    if (!bt || pyjson_type(bt) != PYJSON_OBJECT) {
        set_err(err, fmt_bad_val(where, "busy_timer must be an object", "busy_timer", bt));
        return false;
    }
    for (size_t i = 0; i < pyjson_obj_len(bt); i++) {
        const char *k = pyjson_obj_key(bt, i);
        bool known = false;
        for (size_t j = 0; j < 5; j++)
            if (!strcmp(k, keys[j])) known = true;
        if (!known) {
            char *rk = code_timing_py_repr_str(k);
            StrBuf why;
            sb_init(&why);
            sb_printf(&why, "unknown field %s (known: ticks, state, from, then, source)", rk);
            free(rk);
            set_err(err, fmt_bad_val(where, why.s, "busy_timer", bt));
            sb_free(&why);
            return false;
        }
    }
    if (!is_whole_ge(pyjson_obj_get(bt, "ticks"), 0)) {
        set_err(err, fmt_bad_val(where, "`ticks` must be a whole number, 0 or more", "busy_timer", bt));
        return false;
    }
    v = pyjson_obj_get(bt, "state");
    if (v && !is_state_ref_str(v)) {
        set_err(err, fmt_bad_val(where, "`state` must be a string like \"21:9\" (animation group:animation)", "busy_timer", bt));
        return false;
    }
    v = pyjson_obj_get(bt, "from");
    if (v) {
        if (!pyjson_obj_get(bt, "state")) {
            set_err(err, fmt_bad_val(where, "`from` counts ticks of `state`, so it needs a `state`", "busy_timer", bt));
            return false;
        }
        if (!is_whole_ge(v, 0)) {
            set_err(err, fmt_bad_val(where, "`from` must be a whole number, 0 or more", "busy_timer", bt));
            return false;
        }
    }
    v = pyjson_obj_get(bt, "then");
    if (v) {
        bool ok = pyjson_type(v) == PYJSON_ARRAY;
        for (size_t i = 0; ok && i < pyjson_arr_len(v); i++) {
            if (!is_state_ref_str(pyjson_arr_get(v, i))) ok = false;
        }
        if (!ok) {
            set_err(err, fmt_bad_val(where, "`then` must be a list of strings like \"21:3\"", "busy_timer", bt));
            return false;
        }
    }
    if (!is_nonblank_str(pyjson_obj_get(bt, "source"))) {
        set_err(err, fmt_bad_val(where, "`source` must name the lines the timer was read from", "busy_timer", bt));
        return false;
    }
    return true;
}

bool gen_build_validate_loops(const PyJson *lp, const char *where, char **err)
{
    static const char *const keys[5] = {"state", "count", "enter", "then", "source"};
    const PyJson *v;
    if (!lp || pyjson_type(lp) != PYJSON_OBJECT) {
        set_err(err, fmt_bad_val(where, "loops must be an object", "loops", lp));
        return false;
    }
    for (size_t i = 0; i < pyjson_obj_len(lp); i++) {
        const char *k = pyjson_obj_key(lp, i);
        bool known = false;
        for (size_t j = 0; j < 5; j++)
            if (!strcmp(k, keys[j])) known = true;
        if (!known) {
            char *rk = code_timing_py_repr_str(k);
            StrBuf why;
            sb_init(&why);
            sb_printf(&why, "unknown field %s (known: state, count, enter, then, source)", rk);
            free(rk);
            set_err(err, fmt_bad_val(where, why.s, "loops", lp));
            sb_free(&why);
            return false;
        }
    }
    if (!is_state_ref_str(pyjson_obj_get(lp, "state"))) {
        set_err(err, fmt_bad_val(where, "`state` must be a string like \"21:6\" (animation group:animation)", "loops", lp));
        return false;
    }
    if (!is_whole_ge(pyjson_obj_get(lp, "count"), 1)) {
        set_err(err, fmt_bad_val(where, "`count` must be a whole number, 1 or more", "loops", lp));
        return false;
    }
    if (!is_whole_ge(pyjson_obj_get(lp, "enter"), 0)) {
        set_err(err, fmt_bad_val(where, "`enter` must be a whole number, 0 or more", "loops", lp));
        return false;
    }
    v = pyjson_obj_get(lp, "then");
    if (v && !is_state_ref_str(v)) {
        set_err(err, fmt_bad_val(where, "`then` must be a string like \"21:5\"", "loops", lp));
        return false;
    }
    if (!is_nonblank_str(pyjson_obj_get(lp, "source"))) {
        set_err(err, fmt_bad_val(where, "`source` must name the lines the loop was read from", "loops", lp));
        return false;
    }
    return true;
}

bool gen_build_validate_busy_timers(const PyJson *over, int char_id, char **err)
{
    const PyJson *moves, *cns;
    if (!over || pyjson_type(over) != PYJSON_OBJECT) return true;
    moves = pyjson_obj_get(over, "moves");
    if (moves && pyjson_type(moves) == PYJSON_OBJECT) {
        for (size_t i = 0; i < pyjson_obj_len(moves); i++) {
            const char *key = pyjson_obj_key(moves, i);
            const PyJson *mv = pyjson_obj_val(moves, i);
            const PyJson *meas, *fus;
            if (!mv || pyjson_type(mv) != PYJSON_OBJECT) continue;
            meas = pyjson_obj_get(mv, "measure");
            if (meas && pyjson_type(meas) == PYJSON_OBJECT) {
                for (size_t j = 0; j < pyjson_obj_len(meas); j++) {
                    const char *ver = pyjson_obj_key(meas, j);
                    const PyJson *ov = pyjson_obj_val(meas, j);
                    if (!ov || pyjson_type(ov) != PYJSON_OBJECT) continue;
                    if (pyjson_obj_get(ov, "busy_timer")) {
                        StrBuf w;
                        sb_init(&w);
                        sb_printf(&w, "char_%02x.json: moves.%s.measure.%s.busy_timer", (unsigned)(char_id & 0xFF), key, ver);
                        if (!gen_build_validate_busy_timer(pyjson_obj_get(ov, "busy_timer"), w.s, err)) {
                            sb_free(&w);
                            return false;
                        }
                        sb_free(&w);
                    }
                    if (pyjson_obj_get(ov, "loops")) {
                        StrBuf w;
                        sb_init(&w);
                        sb_printf(&w, "char_%02x.json: moves.%s.measure.%s.loops", (unsigned)(char_id & 0xFF), key, ver);
                        if (!gen_build_validate_loops(pyjson_obj_get(ov, "loops"), w.s, err)) {
                            sb_free(&w);
                            return false;
                        }
                        sb_free(&w);
                    }
                }
            }
            fus = pyjson_obj_get(mv, "followups");
            if (fus && pyjson_type(fus) == PYJSON_ARRAY) {
                for (size_t j = 0; j < pyjson_arr_len(fus); j++) {
                    const PyJson *fu = pyjson_arr_get(fus, j);
                    const PyJson *fm = (fu && pyjson_type(fu) == PYJSON_OBJECT) ? pyjson_obj_get(fu, "measure") : NULL;
                    if (fm && pyjson_type(fm) == PYJSON_OBJECT && pyjson_obj_get(fm, "busy_timer")) {
                        char *fid = json_to_str(pyjson_obj_get(fu, "id"));
                        StrBuf w;
                        sb_init(&w);
                        sb_printf(&w, "char_%02x.json: moves.%s.followups.%s.busy_timer", (unsigned)(char_id & 0xFF), key,
                                  fid);
                        free(fid);
                        if (!gen_build_validate_busy_timer(pyjson_obj_get(fm, "busy_timer"), w.s, err)) {
                            sb_free(&w);
                            return false;
                        }
                        sb_free(&w);
                    }
                }
            }
        }
    }
    cns = pyjson_obj_get(over, "command_normals");
    if (cns && pyjson_type(cns) == PYJSON_ARRAY) {
        for (size_t i = 0; i < pyjson_arr_len(cns); i++) {
            const PyJson *cn = pyjson_arr_get(cns, i);
            const PyJson *cm = (cn && pyjson_type(cn) == PYJSON_OBJECT) ? pyjson_obj_get(cn, "measure") : NULL;
            if (cm && pyjson_type(cm) == PYJSON_OBJECT && pyjson_obj_get(cm, "busy_timer")) {
                char *ck = json_to_str(pyjson_obj_get(cn, "key"));
                StrBuf w;
                sb_init(&w);
                sb_printf(&w, "char_%02x.json: command_normals.%s.busy_timer", (unsigned)(char_id & 0xFF), ck);
                free(ck);
                if (!gen_build_validate_busy_timer(pyjson_obj_get(cm, "busy_timer"), w.s, err)) {
                    sb_free(&w);
                    return false;
                }
                sb_free(&w);
            }
        }
    }
    return true;
}

void gen_build_apply_loops(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           const FdTiming *timing, const PyJson *loops, FdTiming *out)
{
    char *s;
    StrList parts;
    int64_t g = 0, a = 0, count = 0, enter = 0, then = 0;
    bool in_states = false;
    const FdFrames *fr;
    FdTiming seq;

    frame_data_timing_copy(out, timing);
    if (!loops || pyjson_type(loops) != PYJSON_OBJECT || !pyjson_obj_len(loops) || !frame_data_timing_is_attack(timing) ||
        timing->projectile) {
        return;
    }
    s = json_to_str(pyjson_obj_get(loops, "state"));
    parts = util_py_split(s, ":");
    free(s);
    if (parts.n < 2 || !util_py_int(parts.v[0], 10, &g) || !util_py_int(parts.v[1], 10, &a)) {
        strlist_free(&parts);
        return;
    }
    strlist_free(&parts);
    for (size_t i = 0; i < n_states; i++) {
        if (states[i].group == g && states[i].anim == a && !states[i].effect) {
            in_states = true;
            break;
        }
    }
    if (!in_states) return;
    fr = frame_data_frames(data, g, a);
    if (!fr || fr->n == 0) return;
    frame_data_compute_sequence_timing(fr->v, fr->n, data->frame_boxes.v, data->frame_boxes.n, FRAME_DATA_HOLD_DUR,
                                       false, &seq);
    if (!frame_data_timing_is_attack(&seq)) {
        frame_data_timing_free(&seq);
        return;
    }
    parse_int_val(pyjson_obj_get(loops, "count"), &count);
    parse_int_val(pyjson_obj_get(loops, "enter"), &enter);
    if (json_truthy(pyjson_obj_get(loops, "then"))) {
        then = state_ref_length(data, states, n_states, pyjson_obj_get(loops, "then"));
    }
    {
        int64_t last_end = enter + (count - 1) * seq.total + seq.last_active_end;
        int64_t hits = timing->active_hits + count * seq.active_hits;
        int64_t active = last_end - (timing->has_startup ? timing->startup : 0) + 1;
        out->active = active;
        out->active_hits = hits;
        out->active_gaps = active - hits;
        out->last_active_end = last_end;
        out->recovery = seq.total - seq.last_active_end + then;
        out->total = enter + count * seq.total + then;
        out->hit_tick = enter + (count - 1) * seq.total + seq.hit_tick;
        out->run_count = timing->run_count + count * seq.run_count;
        VEC_FREE(&out->rows);
        out->hit_row = -1;
    }
    frame_data_timing_free(&seq);
}

bool gen_build_super_freeze_ticks(const char *root, int64_t *out, char **err)
{
    char *path;
    SmapVal sv;
    char *text;
    PyReMatch *m;
    if (!freeze_cache_init) {
        smap_init(&freeze_cache);
        freeze_cache_init = true;
    }
    path = util_path_join(root, "src/hyper_ef.c");
    if (smap_get(&freeze_cache, path, &sv)) {
        fill_hit('f', path);
        free(path);
        *out = sv.i;
        return true;
    }
    fill_remember('f', path);
    text = util_read_text(path);
    if (!text) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s: cannot read file", path);
        fill_forget('f', path);
        free(path);
        set_err(err, sb_take(&sb));
        return false;
    }
    m = pyre_search(pyre_cached("hyper_ef_nml_init\\s*\\([^)]*\\)\\s*\\{[^}]*?timer0\\s*=\\s*(\\d+)\\s*;", 0), text, 0,
                    PYRE_END);
    if (!m) {
        StrBuf sb;
        free(text);
        sb_init(&sb);
        sb_printf(&sb, "%s: the super freeze length (`timer0 = N` in hyper_ef_nml_init) was not found", path);
        fill_forget('f', path);
        free(path);
        set_err(err, sb_take(&sb));
        return false;
    }
    {
        char *num = pyre_m_group(m, 1);
        int64_t val = 0;
        pyre_match_free(m);
        free(text);
        if (!util_py_int(num, 10, &val)) util_die("super_freeze_ticks: bad int %s", num);
        free(num);
        val += 1;
        smap_set(&freeze_cache, path, smap_val_i(val));
        free(path);
        *out = val;
        return true;
    }
}

GenOptionalInt gen_build_mark_hit_row(const FdPlDatCharData *data, const GenState *states, size_t n_states)
{
    GenOptionalInt last = {false, 0};
    for (size_t i = 0; i < n_states; i++) {
        const FdFrames *fr;
        if (states[i].effect) continue;
        fr = frame_data_frames(data, states[i].group, states[i].anim);
        if (!fr) continue;
        for (size_t j = 0; j < fr->n; j++) {
            if (fr->v[j].flag1) {
                last.present = true;
                last.value = fr->v[j].flag1;
            }
        }
    }
    return last;
}

GenOptionalInt gen_build_move_hit_row(const McMove *m, const char *vkey, const FdPlDatCharData *data,
                                      const GenState *states, size_t n_states, int air)
{
    int64_t v = 0;
    if (move_catalog_move_primary_hit(m, vkey, air, &v)) return (GenOptionalInt){true, v};
    if (m->hit_from_mark) return gen_build_mark_hit_row(data, states, n_states);
    return (GenOptionalInt){false, 0};
}

/* ---- routine_run_of ---- */

GenRunOpts gen_build_run_opts_default(void)
{
    GenRunOpts o;
    memset(&o, 0, sizeof o);
    o.use_run = true;
    return o;
}

static bool state_in_listed(const GenState *states, size_t n_states, int64_t g, int64_t a)
{
    for (size_t i = 0; i < n_states; i++) {
        if (!states[i].effect && states[i].group == g && states[i].anim == a) return true;
    }
    return false;
}

bool gen_build_routine_run_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, const GenRunOpts *opts_in, RrRoutineRun *out)
{
    GenRunOpts opts = opts_in ? *opts_in : gen_build_run_opts_default();
    bool has_first = false;
    FdGA first = {0, 0};
    const PyJson *first_r = NULL;
    CachedSrc *cs;
    const char **setters;
    size_t nsetters;
    CalcSym entry;
    CalcSet *reach;
    VEC(StrList) groups = {0};
    StrMap consts;
    RrRunOpts rro;
    char main_buf[32], normal_init[32], normal_move[32], assist_init[32], assist_move[32];
    int64_t stance = 0, pk = 0, atck_type = 0;
    int64_t wall_timer = 0;
    float wall_height = 0.0f;
    GenState kouryuu_states[2];
    GenState strike_state = {21, 12, false};
    bool ok = false;
    RrStatus st;

    memset(out, 0, sizeof *out);
    if (!data || !opts.use_run || !routine_run_on) return false;
    GenState lightning_states[] = {{22,0,false},{22,7,false},{21,20,false}};
    GenState heal_states[] = {{21,19,false},{21,21,false}};
    GenState samurai_states[2];
    GenState omega_states[2];
    GenState smash_states[] = {{21,3,false},{21,6,false},{21,7,false},{21,11,false},{21,9,false},{21,5,false}};
    /* smash_init selects ground startup 3 indirectly, before smash_start
     * selects 6. Preserve the strict catalog's literal state scan. */
    if (opts.preview && data->char_id==0x2d && !opts.airborne &&
        opts.preview_fresh_entry && state_in_listed(states,n_states,21,6) &&
        ((!opts.assist_macro && opts.sp_type.present && opts.sp_type.value==1 &&
          opts.level.present && (opts.level.value==0 || opts.level.value==1)) ||
         (opts.assist_macro && !strcmp(opts.assist_macro,"pl2d_sp_smash") && opts.assist_personal==1))) {
        states=smash_states; n_states=sizeof smash_states/sizeof *smash_states;
        if (!opts.assist_macro) {
            cs=load_char_src(0x2d); entry=calc_sym("pl2d_sp_atck");
            if (!cs || !smap_get(&cs->src->funcs,entry,NULL)) return false;
            opts.routine_2=(GenOptionalInt){true,0};
            first=(FdGA){21,3}; goto run;
        }
    }
    if (opts.preview && opts.preview_fresh_entry && data->char_id == 0x2f &&
        !opts.airborne && !opts.presses && opts.level.present &&
        (opts.level.value == 0 || opts.level.value == 1) &&
        ((!opts.assist_macro && opts.sp_type.present &&
          (opts.sp_type.value == 0 || opts.sp_type.value == 3)) ||
         (opts.assist_macro && opts.level.value == 1 &&
          ((!strcmp(opts.assist_macro,"pl2f_sp_rapid") && opts.assist_personal == 0) ||
           (!strcmp(opts.assist_macro,"pl2f_sp_shuriken") && opts.assist_personal == 1))))) {
        bool rapid = opts.assist_macro ? opts.assist_personal == 0 : opts.sp_type.value == 3;
        /* sp_shuriken selects elem+56; rapid_init's non-element row
         * selects 0x29/0x2b, with recovery incremented by rapid_move.
         * The interpreter must still execute the table and transitions. */
        int anim = rapid ? 0x29 + 2*(int)opts.level.value : 56;
        samurai_states[0] = (GenState){21,anim,false};
        samurai_states[1] = (GenState){21,anim+1,false};
        states = samurai_states;
        n_states = rapid ? 2 : 1;
        if (!opts.assist_macro) {
            cs = load_char_src(0x2f);
            entry = calc_sym("pl2f_sp_atck");
            if (!cs || !smap_get(&cs->src->funcs,entry,NULL)) return false;
            first = (FdGA){21,anim};
            goto run;
        }
    }
    if (opts.preview && opts.preview_fresh_entry && data->char_id == 0x2a &&
        !opts.airborne && !opts.assist_macro && !opts.held_switch &&
        opts.sp_type.present && opts.sp_type.value == 4 &&
        opts.level.present && opts.level.value == 0 &&
        opts.act_st.present && opts.act_st.value == 21 &&
        opts.routine_2.present && opts.routine_2.value == 0 &&
        n_states == 1 && !states[0].effect && states[0].group == 22 && states[0].anim == 0) {
        /* lattack_init selects direction 24 (8 if mirrored), then
         * lattack_start mirrors it back and selects (24>>2)+1. */
        cs = load_char_src(0x2a);
        entry = calc_sym("pl2a_sp_atck");
        if (!cs || !smap_get(&cs->src->funcs, entry, NULL)) return false;
        states = lightning_states;
        n_states = sizeof lightning_states / sizeof *lightning_states;
        first = (FdGA){22,0};
        goto run;
    }
    if (opts.preview && opts.preview_giant) {
        /* s_pl14.c:enou_atck_ck, run from the installed giant (routine_2 1,
         * enou_grow_end/enou_stand_set). The row's first state is the one
         * the button selects: LP 22:32, HP 22:52, a kick 22:33. */
        static const int64_t giant_first[] = {0, 32, 52, 33};
        if (data->char_id != 0x14 || opts.preview_giant > 3 || opts.airborne || opts.assist_macro ||
            opts.held_switch || opts.presses || n_states < 1 || states[0].effect ||
            states[0].group != 22 || states[0].anim != giant_first[opts.preview_giant] ||
            !opts.sp_type.present || opts.sp_type.value != 7 ||
            !opts.routine_2.present || opts.routine_2.value != 1) return false;
        cs = load_char_src(0x14);
        entry = calc_sym("sp_enou");
        if (!cs || !smap_get(&cs->src->funcs, entry, NULL)) return false;
        first = (FdGA){22, giant_first[opts.preview_giant]};
        goto run;
    }
    if (opts.preview && opts.preview_fresh_entry && !opts.airborne &&
        !opts.assist_macro && !opts.held_switch &&
        (data->char_id == 0x2e || data->char_id == 0x33) &&
        opts.sp_type.present && opts.sp_type.value == 3 &&
        opts.level.present && opts.level.value == 1 &&
        opts.act_st.present && opts.act_st.value == 21 &&
        opts.routine_2.present && opts.routine_2.value == 0 &&
        n_states == 1 && !states[0].effect && states[0].group == 21 &&
        states[0].anim == (data->char_id == 0x2e ? 16 : 10)) {
        /* The command recipe has no special setter metadata. Execute
         * the public dispatcher, which supplies the local-work pointer. */
        cs = load_char_src((int)data->char_id);
        entry = calc_sym(data->char_id == 0x2e ? "pl2e_sp_atck" : "pl33_sp_atck");
        if (!cs || !smap_get(&cs->src->funcs, entry, NULL)) return false;
        first = (FdGA){states[0].group,states[0].anim};
        goto run;
    }
    if (opts.preview && opts.preview_fresh_entry && opts.preview_drill_cmd &&
        data->char_id == 0x39 && !opts.airborne && !opts.assist_macro && !opts.held_switch &&
        opts.sp_type.present && opts.sp_type.value == 1 &&
        opts.act_st.present && opts.act_st.value == 21 &&
        opts.routine_2.present && opts.routine_2.value == 0 &&
        n_states == 1 && !states[0].effect && states[0].group == 21 && states[0].anim == 8) {
        /* The command recipe has no special setter metadata. Execute the
         * public dispatcher after drill_ck's acceptance (s_pl39.c:161-190). */
        cs = load_char_src(0x39);
        entry = calc_sym("pl39_sp_atck");
        if (!cs || !smap_get(&cs->src->funcs, entry, NULL)) return false;
        first = (FdGA){21,8};
        goto run;
    }
    if (opts.preview && opts.preview_throw_opponent) {
        if (n_states || (!(opts.airborne==0 && routine_run_command_throw_supported(data->char_id,
                          opts.preview_throw_button,opts.preview_throw_no)) && !(opts.airborne ?
            routine_run_air_throw_supported(data->char_id, opts.preview_throw_button) :
            routine_run_ground_throw_supported(data->char_id, opts.preview_throw_button)))) return false;
        cs = load_char_src((int)data->char_id);
        if (!cs) return false;
        snprintf(normal_move, sizeof normal_move, "pl%02x_catch", (unsigned)data->char_id);
        entry = calc_sym(normal_move);
        if (!smap_get(&cs->src->funcs, entry, NULL)) return false;
        goto run;
    }
    if (opts.preview && opts.preview_strike) {
        /* s_pl38.c:strike_ck selects atck_level for human commands.
         * For LK, sp_strike's (strike_level << 1) + 12 selects 21:12.
         * Validate the real dispatch and its observed state, not a duration. */
        if (data->char_id != 0x38 || !opts.preview_fresh_entry || n_states || opts.assist_macro ||
            !opts.level.present || opts.level.value != 0 || !opts.sp_type.present || opts.sp_type.value != 8 ||
            opts.airborne || (opts.routine_2.present && opts.routine_2.value)) return false;
        cs = load_char_src(0x38);
        if (!cs || !smap_get(&cs->src->funcs, "pl38_sp_atck", NULL)) return false;
        states = &strike_state;
        n_states = 1;
        first = (FdGA){strike_state.group, strike_state.anim};
        entry = calc_sym("pl38_sp_atck");
        goto run;
    }
    if (opts.preview && data->char_id == 0x30 && opts.level.present &&
        n_states == 2 && states[0].effect && states[1].effect &&
        states[0].group == 27 && states[0].anim == 10 &&
        states[1].group == 27 && states[1].anim == 11 &&
        !opts.presses && !opts.held_switch &&
        ((!opts.assist_macro && opts.sp_type.present && opts.routine_2.present && !opts.routine_2.value &&
          ((!opts.airborne && opts.sp_type.value == 2 && (opts.level.value == 1 || opts.level.value == 2)) ||
           (opts.airborne && opts.sp_type.value == 3 && (opts.level.value == 2 || opts.level.value == 3)))) ||
         (opts.assist_macro && !strcmp(opts.assist_macro,"pl30_sp_coil") && opts.assist_personal == 0 &&
          !opts.airborne && opts.level.value == 2))) {
        /* s_pl30.c:1193-1195,1382-1384: the literal catalog scan only
         * found effect states. Validate the real startup and miss-table
         * selections executed by the original coil dispatcher. */
        int anim = (opts.airborne ? 0x14 : 0) + 2 * (int)opts.level.value;
        omega_states[0] = (GenState){21,anim,false};
        omega_states[1] = (GenState){21,anim+1,false};
        states = omega_states;
        n_states = 2;
        if (!opts.assist_macro) {
            cs = load_char_src(0x30);
            entry = calc_sym("pl30_sp_atck");
            if (!cs || !smap_get(&cs->src->funcs,entry,NULL)) return false;
            first = (FdGA){21,anim};
            goto run;
        }
    }
    if (opts.preview && data->char_id == 0x30 && !opts.assist_macro && opts.preview_corner_whiff &&
        opts.preview_fresh_entry && !opts.airborne && opts.sp_type.present && opts.sp_type.value == 4 &&
        opts.level.present && (opts.level.value == 0 || opts.level.value == 1) &&
        opts.routine_2.present && !opts.routine_2.value && n_states) {
        /* s_pl30.c:strike_ck -> pl30_sp_atck special 4 -> sp_strike. strike_init
         * picks its animation through strike_tbl[level][0] (a table index the
         * catalog scan cannot follow), so the human row lists 21:44/21:43 but no
         * routine owns it. The listed fighter state is the one the run must start
         * with; the first-state check below compares it with the executed state. */
        cs = load_char_src(0x30);
        if (!cs || !smap_get(&cs->src->funcs, "pl30_sp_atck", NULL)) return false;
        for (size_t i = 0; i < n_states; i++) if (!states[i].effect) {
            first = (FdGA){states[i].group, states[i].anim};
            has_first = true;
            break;
        }
        if (!has_first || first.group != 21 || first.anim != 44 - opts.level.value) return false;
        entry = calc_sym("pl30_sp_atck");
        goto run;
    }
    if (opts.preview && opts.preview_kouryuu) {
        /* s_pl23.c:kouryuu_init first sets the alternate arm, then replaces
         * it before the display tick on the first uppercut of the round.
         * Both state selections come from the actual staged source table. */
        if (data->char_id != 0x23 || !opts.preview_fresh_entry || n_states ||
            !opts.level.present || opts.level.value < 0 || opts.level.value > 1) return false;
        cs = load_char_src(0x23);
        SmapVal tab;
        if (!cs || !smap_get(&cs->src->int_tables, "kouryuu_char", &tab)) return false;
        const CItem *items = tab.p;
        if (items->n != 4) return false;
        for (size_t i = 0; i < 2; i++) {
            const CItem *item = &items->items[opts.level.value + (i == 0 ? 2 : 0)];
            int64_t anim;
            if (!item->text || !util_py_int(item->text, 10, &anim) || anim < 0 || anim > 255) return false;
            kouryuu_states[i] = (GenState){21, anim, false};
        }
        states = kouryuu_states;
        n_states = 2;
        if (!opts.assist_macro) {
            if (!opts.sp_type.present || opts.sp_type.value != 1 || opts.airborne ||
                (opts.routine_2.present && opts.routine_2.value) ||
                !smap_get(&cs->src->funcs, "pl23_sp_atck", NULL)) return false;
            first = (FdGA){states[0].group, states[0].anim};
            entry = calc_sym("pl23_sp_atck");
            goto run;
        }
    }
    if (opts.preview && opts.assist_macro) {
        cs = load_char_src((int)data->char_id);
        if (!cs || opts.assist_personal < 0 || opts.assist_personal > 2) return false;
        snprintf(assist_init, sizeof assist_init, "pl%02x_sp_assist", (unsigned)(data->char_id & 0xff));
        snprintf(assist_move, sizeof assist_move, "pl%02x_sp_atck", (unsigned)(data->char_id & 0xff));
        if (!smap_get(&cs->src->funcs, assist_init, NULL) || !smap_get(&cs->src->funcs, assist_move, NULL)) return false;
        entry = calc_sym(assist_move);
        /* s_pl11.c: heal_init and heal_hit select 19+timer1 and
         * 21+timer1 indirectly; the strict catalog's literal scan
         * cannot identify those fighter states. Use the even-clock
         * assist scenario only, with the real dispatcher. */
        if (data->char_id==0x11 && !strcmp(opts.assist_macro,"pl11_sp_heal") &&
            opts.assist_personal==0 && opts.preview_fresh_entry && !opts.airborne &&
            !opts.held_switch && !opts.presses) {
            states=heal_states;
            n_states=sizeof heal_states/sizeof *heal_states;
        }
        if (data->char_id == 0x2a && !strcmp(opts.assist_macro,"pl2a_sp_lattack_a") &&
            opts.assist_personal == 1 && !opts.airborne && !opts.held_switch) {
            states = lightning_states;
            n_states = sizeof lightning_states / sizeof *lightning_states;
        }
        for (size_t i = 0; i < n_states; i++) if (!states[i].effect) {
            first = (FdGA){states[i].group, states[i].anim};
            has_first = true;
            break;
        }
        if (!has_first) return false;
        goto run;
    }
    if (opts.preview && opts.preview_wall_action) {
        /* s_pl05.c: kabe_stick sets the fresh timer, then sp_stick
         * decrements it before stick_wait_move accepts LP on the next tick.
         * Read the staged source, not the override's descriptive duration. */
        if (data->char_id != 0x05 || !n_states || states[0].effect) return false;
        int64_t expected_group = opts.preview_wall_action == 7 ? 1 : 20;
        int64_t expected_anim = opts.preview_wall_action == 3 ? 9 :
            opts.preview_wall_action == 4 ? (opts.level.value ? 12 : 10) :
            opts.preview_wall_action == 5 ? 7 : opts.preview_wall_action == 6 ? 14 : opts.preview_wall_action == 1 ? 4 : 1;
        if (states[0].group != expected_group || states[0].anim != expected_anim) return false;
        cs = load_char_src(0x05);
        if (!cs || !smap_get(&cs->src->funcs, "sp_kabe", NULL)) return false;
        const CFunc *fn = csrc_func_get(&cs->src->funcs, "kabe_stick");
        if (!fn) return false;
        char *body = csrc_func_text(fn);
        PyReMatch *match = pyre_search(pyre_cached("pl_w->timer0\\s*=\\s*(\\d+)\\s*;", 0), body, 0, PYRE_END);
        if (match) {
            char *num = pyre_m_group(match, 1);
            if (!util_py_int(num, 10, &wall_timer)) wall_timer = 0;
            free(num);
            pyre_match_free(match);
        }
        free(body);
        if (wall_timer <= 1 || wall_timer > INT16_MAX) return false;
        wall_timer--;
        /* BACK edge, then FORWARD edge on the next tick. Both command
         * ticks pass through sp_stick's countdown before dispatch. */
        if (opts.preview_wall_action == 5 && --wall_timer <= 0) return false;
        if (opts.preview_wall_action != 3) {
            /* Conditional on contact at the first eligible tick of the LP
             * approach. kabe_jump integrates y once per timer decrement,
             * and kabe_stick does not move y. Read the staged constants;
             * no horizontal position or opponent geometry is invented. */
            const CFunc *init = csrc_func_get(&cs->src->funcs, "kabe_init");
            const CFunc *jump = csrc_func_get(&cs->src->funcs, "kabe_jump");
            if (!init || !jump) return false;
            char *init_body = csrc_func_text(init);
            char *jump_body = csrc_func_text(jump);
            PyReMatch *kin = pyre_search(pyre_cached(
                "pl_w->timer0\\s*=\\s*(\\d+)\\s*;.*?pl_w->spd\\.y\\s*=\\s*pl_w->atck_level\\s*\\?\\s*DOT_Y\\(\\s*[0-9.]+f\\s*\\)\\s*:\\s*DOT_Y\\(\\s*([0-9.]+)f\\s*\\)\\s*;\\s*pl_w->acc\\.y\\s*=\\s*-DOT_Y\\(\\s*([0-9.]+)f\\s*\\)", PYRE_S),
                init_body, 0, PYRE_END);
            PyReMatch *step = pyre_search(pyre_cached(
                "pl_w->pos\\.y\\s*\\+=\\s*pl_w->spd\\.y\\s*;\\s*pl_w->spd\\.y\\s*\\+=\\s*pl_w->acc\\.y\\s*;.*?if\\(\\s*--pl_w->timer0\\s*>=\\s*0\\s*\\)\\s*return\\s*;", PYRE_S),
                jump_body, 0, PYRE_END);
            bool valid = kin && step;
            if (valid) {
                char *ticks = pyre_m_group(kin, 1), *speed = pyre_m_group(kin, 2), *acc = pyre_m_group(kin, 3);
                int64_t n = 0;
                char *se, *ae;
                float v = strtof(speed, &se) * 2.142857f;
                float a = -strtof(acc, &ae) * 2.142857f;
                valid = util_py_int(ticks, 10, &n) && n >= 0 && n < 600 && !*se && !*ae &&
                        isfinite(v) && isfinite(a);
                for (int64_t i = 0; valid && i <= n; i++) {
                    wall_height += v;
                    v += a;
                    valid = isfinite(wall_height) && wall_height > 0.0f;
                }
                free(ticks); free(speed); free(acc);
            }
            if (kin) pyre_match_free(kin);
            if (step) pyre_match_free(step);
            free(init_body); free(jump_body);
            if (!valid) return false;
        }
        first = (FdGA){expected_group, expected_anim};
        entry = calc_sym("sp_kabe");
        goto run;
    }
    if (opts.preview && opts.normal_preview) {
        if (!rearm_nml_group(opts.normal_group, &stance, &pk, &atck_type)) return false;
        cs = load_char_src((int)data->char_id);
        if (!cs) return false;
        snprintf(normal_init, sizeof normal_init, "pl%02x_atck_set", (unsigned)(data->char_id & 0xff));
        snprintf(normal_move, sizeof normal_move, "pl%02x_atck", (unsigned)(data->char_id & 0xff));
        if (!smap_get(&cs->src->funcs, normal_init, NULL) || !smap_get(&cs->src->funcs, normal_move, NULL)) return false;
        entry = calc_sym(normal_move);
        for (size_t i = 0; i < n_states; i++) if (!states[i].effect) {
            first.group = states[i].group;
            first.anim = states[i].anim;
            has_first = true;
            break;
        }
        if (!has_first) return false;
        goto run;
    }
    /* s_pl0e.c:1626-1640,1646-1681: Death Bite's actual special routine
     * is sp_bite (routine_2 stage table); bite_start alone would re-enter
     * bite_init after bite_shot advances routine_2. Scoped to the ground
     * hyper command (pl0e_sp_bite) of character 0e only. */
    if (opts.preview && data->char_id == 0x0e && !opts.airborne &&
        !opts.assist_macro && opts.sp_type.present && opts.sp_type.value == 4 &&
        state_in_listed(states, n_states, 22, 7) && state_in_listed(states, n_states, 22, 8)) {
        cs = load_char_src(0x0e);
        if (!cs || !smap_get(&cs->src->funcs, "sp_bite", NULL)) return false;
        opts.routine_2 = (GenOptionalInt){true,0};
        first = (FdGA){22,7};
        entry = calc_sym("sp_bite");
        goto run;
    }
    /* s_pl16.c:burst_ck selects the ground dispatch before burst_init.
     * The scanner includes two mutually exclusive initializers; the
     * actual command determines which one is reachable. */
    if (opts.preview && data->char_id == 0x16 && !opts.airborne &&
        !opts.assist_macro && opts.sp_type.present && opts.sp_type.value == 5 &&
        n_states && !states[0].effect && states[0].group == 22 && states[0].anim == 0) {
        cs = load_char_src(0x16);
        if (!cs || !smap_get(&cs->src->funcs, "sp_burst", NULL)) return false;
        opts.routine_2 = (GenOptionalInt){true,0};
        first = (FdGA){22,0};
        entry = calc_sym("sp_burst");
        goto run;
    }
    /* s_pl3a.c:pl_sp_tbl[0][pl3a_sp_lunch] selects Alpha's
     * lunch_init/start/move/wait/end. The catalog combines partner types. */
    if (opts.preview && opts.preview_fresh_entry && data->char_id == 0x3a &&
        !opts.airborne && !opts.assist_macro && opts.sp_type.present &&
        opts.sp_type.value == 3 && state_in_listed(states,n_states,22,2) &&
        state_in_listed(states,n_states,22,3) && state_in_listed(states,n_states,22,4)) {
        cs = load_char_src(0x3a);
        if (!cs || !smap_get(&cs->src->funcs,"pl3a_sp_atck",NULL)) return false;
        opts.routine_2 = (GenOptionalInt){true,0};
        first = (FdGA){22,2};
        entry = calc_sym("pl3a_sp_atck");
        goto run;
    }
    for (size_t i = 0; i < n_states; i++) {
        if (!states[i].effect) {
            const PyJson *arr = routines_get(routines, states[i].group, states[i].anim);
            if (arr) {
                has_first = true;
                first.group = states[i].group;
                first.anim = states[i].anim;
                first_r = arr;
                break;
            }
        }
    }
    if (!has_first) return false;
    /* s_pl0e.c:fang_init: on the ground the leap is Char_Special 0 + atck_level, which the catalog's literal scan
     * cannot attribute to a routine; the ground row lists it (21:0 LP, 21:1 HP, the override's states_add) before the
     * 21:4 whose routine reaches the move. The run must start in the leap. */
    if (opts.preview && data->char_id == 0x0e && !opts.airborne && !opts.assist_macro && first.group == 21 &&
        first.anim == 4 && opts.level.present && (opts.level.value == 0 || opts.level.value == 1) &&
        n_states && !states[0].effect && states[0].group == 21 && states[0].anim == opts.level.value)
        first.anim = opts.level.value;
    cs = load_char_src((int)data->char_id);
    if (!cs) return false;

    nsetters = pyjson_arr_len(first_r);
    setters = util_xmalloc((nsetters + 1) * sizeof *setters);
    for (size_t i = 0; i < nsetters; i++) setters[i] = pyjson_get_str(pyjson_arr_get(first_r, i));
    entry = routine_run_entry_for(&cs->src->funcs, setters, nsetters);
    /* The ground row of Psycho Crusher (s_pl26.c:sp_crusher) and Teleport Dance (s_pl31.c:sp_tele) starts in a
     * state only the ground branch sets, so the smallest dispatcher found is that branch (crusher_ground,
     * tele_tele); the move starts in the special's own dispatcher, which picks the branch by routine_2 (0). */
    if (entry && opts.preview && !opts.airborne && !opts.assist_macro &&
        ((data->char_id == 0x26 && !strcmp(entry, "crusher_ground")) ||
         (data->char_id == 0x31 && !strcmp(entry, "tele_tele")))) {
        CalcSym top = calc_sym(data->char_id == 0x26 ? "sp_crusher" : "sp_tele");
        if (smap_get(&cs->src->funcs, top, NULL)) entry = top;
    }
    if (!entry) {
        code_timing_log(setters[0], "run: no single dispatcher starts the move's first state");
        free(setters);
        return false;
    }
    reach = routine_run_reach_of(&cs->src->funcs, entry);
    for (size_t i = 0; i < n_states; i++) {
        const PyJson *arr;
        bool any = false;
        if (states[i].effect) continue;
        arr = routines_get(routines, states[i].group, states[i].anim);
        if (!arr) continue;
        for (size_t j = 0; j < pyjson_arr_len(arr); j++) {
            if (calc_set_has(reach, calc_sym(pyjson_get_str(pyjson_arr_get(arr, j))))) {
                any = true;
                break;
            }
        }
        if (!any) {
            StrList g = {0};
            if (groups.n == 0) {
                StrList f0 = {0};
                for (size_t j = 0; j < nsetters; j++) strlist_push(&f0, setters[j]);
                VEC_PUSH(&groups, f0);
            }
            for (size_t j = 0; j < pyjson_arr_len(arr); j++) strlist_push(&g, pyjson_get_str(pyjson_arr_get(arr, j)));
            VEC_PUSH(&groups, g);
        }
    }
    calc_set_free(reach);
    if (groups.n > 0) {
        entry = routine_run_entry_covering(&cs->src->funcs, groups.v, groups.n);
        for (size_t i = 0; i < groups.n; i++) strlist_free(&groups.v[i]);
        VEC_FREE(&groups);
        if (!entry) {
            code_timing_log(setters[0], "run: no single dispatcher reaches every state the row lists");
            free(setters);
            return false;
        }
    }
    free(setters);

run:
    if (!cs->has_file_defs) {
        cs->file_defs = routine_run_file_defines(cs->src->stripped);
        cs->has_file_defs = true;
    }
    consts = gen_build_consts_for((int)data->char_id, cs->src);
    if (opts.preview) {
        /* Character identity checks (e.g. Strider's Abyss camera
         * exception, Kobun's Tron branch) are engine constants, not
         * per-character move numbers. Read the actual fighter header. */
        const StrMap *fighters = load_header_defines(calc_root(), "include/fighter.h");
        if (fighters) {
            size_t it = 0;
            const char *name;
            SmapVal value;
            while (smap_next(fighters, &it, &name, &value))
                if (util_startswith(name, "PL_") && !smap_get(&consts, name, NULL)) smap_set(&consts, name, value);
        }
    }
    if (opts.preview && opts.preview_throw_opponent && opts.airborne==0 &&
        routine_run_command_throw_supported(data->char_id,opts.preview_throw_button,opts.preview_throw_no)) {
        const char *headers[]={"include/com.h","include/key.h"};
        for (size_t i=0;i<sizeof headers/sizeof *headers;i++) {
            const StrMap *defs = load_header_defines(calc_root(), headers[i]);
            if (defs) {
                size_t it=0; const char *name; SmapVal value;
                while (smap_next(defs,&it,&name,&value))
                    if (!smap_get(&consts,name,NULL)) smap_set(&consts,name,value);
            }
        }
    }
    rro = routine_run_opts_default();
    rro.has_level = opts.level.present;
    rro.level = opts.level.value;
    rro.has_freeze = opts.freeze != 0;
    rro.freeze = opts.freeze;
    rro.int_tables = &cs->src->int_tables;
    rro.airborne = opts.airborne ? 1 : 0;
    rro.has_facing = opts.facing.present;
    rro.facing = opts.facing.value;
    snprintf(main_buf, sizeof main_buf, "pl%02x_main", (unsigned)(data->char_id & 0xFF));
    rro.main = main_buf;
    rro.has_sp_type = opts.sp_type.present;
    rro.sp_type = opts.sp_type.value;
    rro.presses = opts.presses;
    rro.has_act_st = opts.act_st.present;
    rro.act_st = opts.act_st.value;
    rro.file_defs = &cs->file_defs;
    rro.has_routine_2 = opts.routine_2.present;
    rro.routine_2 = opts.routine_2.value;
    rro.has_guard = opts.has_guard;
    rro.guard_tick = opts.guard_tick;
    rro.guard_stop = opts.guard_stop;
    rro.has_held_switch = opts.has_held_switch;
    rro.held_switch = opts.held_switch;
    rro.preview = opts.preview;
    rro.preview_jump = opts.preview_jump;
    rro.preview_jump_direction = opts.preview_jump_direction;
    rro.preview_jump_min_height = opts.preview_jump_min_height;
    rro.preview_fresh_entry = opts.preview_fresh_entry;
    rro.preview_strike = opts.preview_strike;
    rro.preview_coil = opts.preview_coil;
    rro.preview_special_button = opts.preview_special_button;
    rro.preview_local_name = opts.preview_local_name;
    rro.preview_local_value = opts.preview_local_value;
    rro.preview_sakura_form = opts.preview_sakura_form;
    rro.preview_release_after_command = opts.preview_release_after_command;
    rro.preview_range = opts.preview_range;
    rro.preview_throw_opponent = opts.preview_throw_opponent;
    rro.preview_throw_grips = opts.preview_throw_grips;
    rro.preview_throw_button = opts.preview_throw_button;
    rro.preview_throw_no = opts.preview_throw_no;
    rro.preview_wall_action = opts.preview_wall_action;
    rro.preview_corner_whiff = opts.preview_corner_whiff;
    rro.preview_anchor_start = opts.preview_anchor_start;
    rro.preview_dummy = opts.preview_dummy;
    rro.preview_dummy_distance = opts.preview_dummy_distance;
    rro.preview_zangief_mecha = opts.preview_zangief_mecha;
    rro.preview_drill_cmd = opts.preview_drill_cmd;
    rro.preview_giant = opts.preview_giant;
    rro.preview_wall_height = wall_height;
    rro.preview_wall_timer = wall_timer;
    rro.preview_source_root = gen_build_src_root();
    /* The source decrements TM_KING from 600 after its startup. The
     * ordinary 600-tick safety limit cannot include startup and recovery. */
    if (opts.preview && opts.preview_fresh_entry && opts.preview_corner_whiff &&
        !opts.assist_macro && !opts.airborne && !opts.presses &&
        (!opts.has_held_switch || !opts.held_switch) && data->char_id == 0x3a &&
        !strcmp(entry,"sp_king") && opts.sp_type.present && opts.sp_type.value == 5)
        rro.limit = 900;
    if (opts.preview && opts.assist_macro) {
        SmapVal sp;
        if (!smap_get(&consts, opts.assist_macro, &sp)) {
            smap_free(&consts);
            return false;
        }
        rro.assist_init = assist_init;
        rro.assist_personal = opts.assist_personal;
        rro.assist_sp_type = sp.i;
        /* Validate the level after executing the entry, never seed it. */
        rro.airborne = 0;
    }
    if (opts.preview && opts.normal_preview) {
        rro.normal_init = normal_init;
        rro.normal_stance = stance;
        rro.normal_pk = pk;
        rro.normal_type = atck_type;
        rro.normal_no = opts.normal_no;
        rro.normal_lever = opts.normal_lever;
        rro.preview_normal_continuations = opts.preview_normal_continuations && !opts.preview_combo;
        rro.preview_combo = opts.preview_combo;
    }

    if (opts.preview) {
        if (!cs->has_preview_tables) {
            size_t it = 0;
            const char *key;
            SmapVal val;
            cs->chain_ptrs = csrc_parse_chain_ptr_tables(cs->src->stripped, &cs->src->int_tables);
            smap_copy(&cs->preview_tables, &cs->src->int_tables);
            while (smap_next(&cs->chain_ptrs, &it, &key, &val)) smap_set(&cs->preview_tables, key, val);
            cs->has_preview_tables = true;
        }
        rro.int_tables = &cs->preview_tables;
    }
    st = routine_run_run(&cs->src->funcs, &cs->src->tables, &consts, data, entry, &rro, &ok, out);
    smap_free(&consts);
    if (st != RS_OK) {
        routine_run_err_clear();
        return false;
    }
    if (!ok) return false;
    if (opts.preview && opts.preview_throw_opponent) {
        if (out->states.n) {
            bool valid = true;
            /* s_pl05.c:3900-3943: Strider's air throw releases its
             * victim and then performs the actual backwards dash and
             * dash recovery. The throw executor has checked release. */
            bool strider_air=data->char_id==5 && opts.airborne==1 &&
                opts.preview_throw_no==1 && opts.preview_throw_button==1;
            size_t dash=0;
            bool jill_air=data->char_id==0x11 && opts.airborne==1 &&
                opts.preview_throw_no==1 && opts.preview_throw_button==1;
            size_t land=0;
            for (size_t i = 0; i < out->states.n; i++) {
                if (strider_air && i>0 && out->states.v[i].group==2) {
                    if ((dash==0 && out->states.v[i].anim==1) ||
                        (dash==1 && out->states.v[i].anim==3)) dash++;
                    else valid=false;
                } else if (jill_air && i>0 && out->states.v[i].group==1 &&
                           out->states.v[i].anim==5 && i+1==out->states.n) {
                    land++;
                } else if (out->states.v[i].group != 15 || dash || land) valid=false;
            }
            if (strider_air && dash!=2) valid=false;
            if (jill_air && land!=1) valid=false;
            if (valid) return true;
        }
        routine_run_result_free(out);
        memset(out, 0, sizeof *out);
        return false;
    }

    {
        bool r2_truthy = (opts.routine_2.present && opts.routine_2.value != 0) || (opts.preview && opts.assist_macro);
        size_t first_state = 0;
        /* Some normal entry routines select a default row, then replace it
         * before the very first displayed tick (e.g. Storm's up/down MP).
         * Recognize only an exact matching final selection on tick one;
         * never hide a displayed animation or a freeze-frame selection. */
        if (opts.preview && opts.normal_preview && !opts.preview_combo && !r2_truthy &&
            out->states.n && out->states.v[0].tick == 1 && out->ticks.n &&
            out->ticks.v[0].tick == 1 && !out->freeze_ticks.n &&
            (out->states.v[0].group != first.group || out->states.v[0].anim != first.anim) &&
            out->ticks.v[0].group == first.group && out->ticks.v[0].anim == first.anim) {
            size_t k = 0;
            while (k + 1 < out->states.n && out->states.v[k + 1].tick == 1) k++;
            if (out->states.v[k].group == first.group && out->states.v[k].anim == first.anim)
                first_state = k;
        }
        /* The catalog's literal scan selects the team-hyper startup
         * (6). The ordinary team_type=0 barrage_x_init selects 5. */
        bool solo_barrage_x = opts.preview && opts.preview_corner_whiff &&
            !opts.assist_macro && first.group == 22 && first.anim == 6 &&
            ((data->char_id == 0x07 && !strcmp(entry, "sp_barrage_x")) ||
             (data->char_id == 0x39 && !strcmp(entry, "sp_berserker_x")));
        if (solo_barrage_x) first.anim = 5;
        /* powerbomb_init selects the team-only state 61 for team_type=8,
         * but the reviewed point-fighter entry uses 15:22. Both states
         * are listed by the catalog. */
        if (opts.preview && opts.preview_corner_whiff && data->char_id == 0x01 &&
            !strcmp(entry, "sp_powerbomb") && first.group == 15 && first.anim == 61 &&
            state_in_listed(states, n_states, 15, 22)) first.anim = 22;
        /* fang_init's airborne branch selects 2/3, which the literal
         * catalog scan records even for ground commands. A ground
         * command (including alpha assist) actually starts in 0/1. */
        bool ground_fang = opts.preview && data->char_id == 0x0e && !opts.airborne &&
            first.group == 21 && (first.anim == 2 || first.anim == 3) &&
            ((!opts.assist_macro && !strcmp(entry, "sp_fang") && opts.level.present &&
              opts.level.value == first.anim - 2) ||
             (opts.assist_macro && !strcmp(opts.assist_macro, "pl0e_sp_fang") &&
              opts.assist_personal == 0 && first.anim == 2));
        if (ground_fang) first.anim -= 2;
        /* Gamma assist personal 2 dispatches charge_air with type=1,
         * sub_type=2; charge_a_char[5] is 9, not the ground entry 0. */
        bool gamma_charge = opts.preview && data->char_id == 0x0d &&
            opts.assist_macro && !strcmp(opts.assist_macro,"pl0d_sp_charge") &&
            opts.assist_personal == 2 && first.group == 21 && first.anim == 0;
        if (gamma_charge) first.anim = 9;
        /* mega_init selects team-only 8 or solo-ground 0; shock_init
         * writes standing stance (0) as the animation argument. */
        bool solo_mega = opts.preview && data->char_id == 0x06 &&
            !opts.airborne && !opts.assist_macro && !strcmp(entry,"sp_mega") &&
            first.group == 22 && first.anim == 8;
        if (solo_mega) first.anim = 0;
        /* s_pl08.c:thrust_init uses 32 when grounded; the literal scan
         * sees the airborne branch 31 first. The neutral command's
         * default direction is 8 (thrust_init), selecting 25 through
         * pl08_thrust_char_tbl. thrust_end then enters jump 2. The
         * ground row starts at 32 itself when its air_variant takes the
         * air start 31 off it. */
        bool ground_thrust = opts.preview && data->char_id == 0x08 &&
            !opts.airborne && !opts.assist_macro && !strcmp(entry,"sp_thrust") &&
            first.group == 21 && (first.anim == 31 || first.anim == 32) && state_in_listed(states,n_states,21,32);
        if (ground_thrust) first.anim = 32;
        /* s_pl08.c:spin_init starts Psy-Blade in 21:(11 + atck_level), but
         * the literal scan lists the follow-up setters' 21:11..13 for both
         * versions, so the HK row (level 1) also reads 21:11 as its first
         * state. Take the state the run really enters: LK 21:11, HK 21:12
         * (already in the row). */
        bool psy_blade = opts.preview && data->char_id == 0x08 &&
            !opts.airborne && !opts.assist_macro && !strcmp(entry,"sp_spin") &&
            opts.level.present && (opts.level.value == 0 || opts.level.value == 1) &&
            first.group == 21 && first.anim == 11 &&
            state_in_listed(states,n_states,21,11 + (int)opts.level.value);
        if (psy_blade) first.anim = 11 + (int)opts.level.value;
        /* s_pl28.c:1974: explosion_init selects 22:15 (pl_sp_type is not
         * pl28_sp_explosion_f) through a ternary the catalog's literal scan
         * does not read. The row lists the later states 22:7 and 1:4 only. */
        bool cajun_explosion = opts.preview && opts.preview_corner_whiff && data->char_id == 0x28 &&
            !opts.airborne && !opts.assist_macro && !strcmp(entry,"sp_explosion") &&
            opts.sp_type.present && opts.sp_type.value == 10 && first.group == 1 && first.anim == 4 &&
            out->states.n && out->states.v[0].group == 22 && out->states.v[0].anim == 15 &&
            state_in_listed(states,n_states,22,7);
        if (cajun_explosion) { first.group = 22; first.anim = 15; }
        /* bull_init (s_pl3a.c) selects 8 when the presentation work is
         * allocated, 11 only on allocation failure. bull_roll and
         * bull_wait each increment the animation on the whiff route.
         * Verify that complete allocated-work route, not an arbitrary
         * alternate state picked from the catalog. */
        bool bull_allocated = opts.preview && data->char_id == 0x3a &&
            !opts.airborne && !opts.assist_macro && !strcmp(entry,"sp_bull") &&
            first.group == 21 && first.anim == 11 && out->states.n == 3 &&
            out->states.v[0].group == 21 && out->states.v[0].anim == 8 &&
            out->states.v[1].group == 21 && out->states.v[1].anim == 9 &&
            out->states.v[2].group == 21 && out->states.v[2].anim == 10;
        if (bull_allocated) first.anim = 8;
        if (opts.preview && data->char_id == 0x2c && !opts.airborne &&
            !opts.assist_macro && !strcmp(entry,"sp_shock") &&
            first.group == 22 && first.anim == 1 &&
            state_in_listed(states,n_states,22,0)) first.anim = 0;
        /* stars_init selects the shield branch when shield_st == 0.
         * Both actual initial animations are already in the row. */
        if (opts.preview && data->char_id == 0x0b && !opts.assist_macro &&
            !opts.airborne && !strcmp(entry,"sp_stars") &&
            first.group == 21 && (first.anim == 5 || first.anim == 6) &&
            out->states.n && out->states.v[first_state].group == 21 &&
            out->states.v[first_state].anim == first.anim + 4 &&
            state_in_listed(states,n_states,21,first.anim+4))
            first.anim += 4;
        bool bad_first = out->states.n == 0 ||
                         (!r2_truthy && (out->states.v[first_state].group != first.group || out->states.v[first_state].anim != first.anim)) ||
                         (r2_truthy && !state_in_listed(states, n_states, out->states.v[first_state].group, out->states.v[first_state].anim) &&
                          !((ground_fang || gamma_charge) && out->states.v[first_state].group == first.group &&
                            out->states.v[first_state].anim == first.anim));
        if (bad_first) {
            StrBuf msg;
            sb_init(&msg);
            sb_printf(&msg, "run: the first state is not %lld:%lld, the row's first state", (long long)first.group,
                      (long long)first.anim);
            code_timing_log(entry, msg.s);
            sb_free(&msg);
            routine_run_result_free(out);
            memset(out, 0, sizeof *out);
            return false;
        }
        bool extra = false;
        for (size_t i = first_state; i < out->states.n; i++) {
            if (!state_in_listed(states, n_states, out->states.v[i].group, out->states.v[i].anim)) {
                /* This fallback never substitutes a different entry or
                 * relaxes the strict generator. It accepts only normal
                 * dispatcher-owned states after the actual matching entry,
                 * and only normal/command-normal or jump animations. */
                const RrRunState *s = &out->states.v[i];
                if ((ground_fang || gamma_charge) && i == first_state && s->group == first.group && s->anim == first.anim)
                    continue;
                if (solo_mega && i == first_state && s->group == 22 && s->anim == 0)
                    continue;
                if (cajun_explosion && i == first_state && s->group == 22 && s->anim == 15)
                    continue;
                if (bull_allocated && s->group == 21 && s->anim == 8 + (int)i)
                    continue;
                if (ground_thrust && i > first_state) {
                    const RrRunState *prev = &out->states.v[i-1];
                    if ((s->group == 21 && s->anim == 25 && prev->group == 21 && prev->anim == 32) ||
                        (s->group == 1 && s->anim == 2 && prev->group == 21 && prev->anim == 25))
                        continue;
                }
                /* s_pl0c.c: sting_land selects the heavy landing (6),
                 * not the light landing (5) listed by the static scan.
                 * Accept only the actual final transition of Spider Sting. */
                if (opts.preview && data->char_id == 0x0c &&
                    (strcmp(entry, "sp_sting") == 0 ||
                     (opts.assist_macro && strcmp(entry, "pl0c_sp_atck") == 0)) &&
                    first.group == 21 && first.anim == 1 && i > first_state &&
                    i + 1 == out->states.n && s->group == 21 && s->anim == 6 &&
                    out->states.v[i - 1].group == 21 &&
                    (out->states.v[i - 1].anim == 3 || out->states.v[i - 1].anim == 4))
                    continue;
                /* s_pl17.c: viper_wait and hviper_wait select recovery
                 * through char_no.b.no. The static catalog misses these
                 * indirect setters. Verify their grounded sequence. */
                if (opts.preview && data->char_id == 0x17 && i > first_state &&
                    i + 1 == out->states.n &&
                    ((first.group == 21 && (first.anim == 2 || first.anim == 3) &&
                      (!strcmp(entry, "sp_viper") ||
                       (opts.assist_macro && !strcmp(entry, "pl17_sp_atck"))) &&
                      s->group == 21 && s->anim == 5 &&
                      out->states.v[i - 1].group == 21 && out->states.v[i - 1].anim == 4) ||
                     (first.group == 22 && first.anim == 0 && !strcmp(entry, "sp_hviper") &&
                      s->group == 22 && s->anim == 2 &&
                      out->states.v[i - 1].group == 22 && out->states.v[i - 1].anim == 1)))
                    continue;
                /* s_pl24.c:2361-2383: killerbee_atck_set selects each dive's
                 * animation from killerbee_char_tbl by its direction (22:3
                 * to 22:11), which the catalog's literal scan cannot list.
                 * Only the hit route's run (routine_run_bee.c) plays them. */
                if (opts.preview && data->char_id == 0x24 && !strcmp(entry, "sp_killerbee") &&
                    out->bee.present && i > first_state && s->group == 22 && s->anim >= 3 && s->anim <= 11)
                    continue;
                /* Recovery setters which the catalog's literal scan misses.
                 * Each exception is restricted to the matching source
                 * dispatcher, predecessor and exact recovery animation. */
                if (solo_barrage_x && i == first_state && s->group == 22 && s->anim == 5)
                    continue;
                /* barrage_x_move / berserker_x_move select timer1 + 7
                 * after toggling timer1. The second slash is 22:8. */
                if (solo_barrage_x && i > first_state && s->group == 22 && s->anim == 8 &&
                    out->states.v[i - 1].group == 22 && out->states.v[i - 1].anim == 7)
                    continue;
                if (opts.preview && opts.preview_corner_whiff && i > first_state &&
                    first.group == 21 && (first.anim == 22 || first.anim == 23) &&
                    ((data->char_id == 0x07 && (!strcmp(entry, "sp_barrage") ||
                       (opts.assist_macro && !strcmp(opts.assist_macro, "pl07_sp_barrage")))) ||
                     (data->char_id == 0x39 && !strcmp(entry, "sp_berserker") &&
                      opts.level.present && (opts.level.value == 0 || opts.level.value == 1)))) {
                    /* barrage_move / berserker_move toggle timer1 and
                     * set timer1 * 3 + atck_level + 25. The static scan
                     * misses the alternate slash, not a new move. */
                    const RrRunState *prev = &out->states.v[i - 1];
                    /* Bone-claw Wolverine shares startup 22 for both
                     * strengths; his follow-up still uses atck_level. */
                    int level = data->char_id == 0x39 ? opts.level.value : first.anim - 22;
                    if (s->group == 21 && s->anim == 28 + level &&
                        prev->group == 21 && prev->anim == 25 + level)
                        continue;
                }
                /* s_pl32.c:tackle_rush chooses animation 2 when grounded.
                 * The literal scan records the airborne ending (3).
                 * Restrict the alternative to the actual light tackle. */
                if (opts.preview && opts.preview_corner_whiff && data->char_id == 0x32 &&
                    (!strcmp(entry, "sp_tackle") ||
                     (opts.assist_macro && !strcmp(opts.assist_macro, "pl32_sp_tackle"))) &&
                    i > first_state && i + 1 == out->states.n &&
                    s->group == 21 && s->anim == 2 &&
                    out->states.v[i-1].group == 21 && out->states.v[i-1].anim == 0)
                    continue;
                if (opts.preview && i > first_state) {
                    const RrRunState *prev = &out->states.v[i - 1];
                    bool last = i + 1 == out->states.n;
                    /* s_pl30.c:1196-1197, 1383-1384: coil_act and coil_end_set pick the
                     * captured throw's animation by the stick (coil_act_tbl, coil_end_tbl and
                     * the air tables); only the capture scenario reaches them. */
                    if (data->char_id == 0x30 && opts.preview_coil && s->group == 21 &&
                        ((s->anim >= 8 && s->anim <= 19) || (s->anim >= 0x1e && s->anim <= 0x29) ||
                         s->anim == 0x36 || s->anim == 0x37)) continue;
                    /* s_pl3a.c:sp_engo sets 21:5 then 21:6 when its
                     * actual countdown reaches zero. The static scan
                     * misses the timer-driven recovery in the punch row. */
                    if (data->char_id == 0x3a && opts.preview_corner_whiff &&
                        ((!opts.assist_macro && (!strcmp(entry,"sp_engo") ||
                            (!strcmp(entry,"pl3a_sp_atck") && opts.sp_type.present && opts.sp_type.value==1))) ||
                         (opts.assist_macro && !strcmp(opts.assist_macro,"pl3a_sp_engo"))) &&
                        first.group==21 && first.anim==5 && out->states.n==first_state+2 && last &&
                        prev->group==21 && prev->anim==5 && s->group==21 && s->anim==6) continue;
                    /* s_pl07.c:2880-2883,1830-1832,1653-1654:
                     * gamma assist uses direction 2/6 (14), then the
                     * incremented recovery (15) on the no-contact fall.
                     * c_land_set checks the executed ground crossing.
                     * The row lists the air start 9 first, or the ground
                     * start 8 once its air_variant takes 9 off it. */
                    if (data->char_id == 0x07 && opts.preview_corner_whiff &&
                        opts.assist_macro && !strcmp(opts.assist_macro,"pl07_sp_drill") &&
                        opts.assist_personal == 2 && first.group == 21 && (first.anim == 9 || first.anim == 8) &&
                        out->states.n == first_state + 3 &&
                        out->states.v[first_state].group == 21 && out->states.v[first_state].anim == 8 &&
                        s->group == 21 && prev->group == 21 &&
                        ((s->anim == 14 && prev->anim == 8) ||
                         (last && s->anim == 15 && prev->anim == 14))) continue;
                    /* s_pl39.c:drill_init/drill_fly/drill_fall: the neutral
                     * command selects direction 2 (14 = 2*2+10), whose
                     * no-contact fall plays 15 (char_no.b.no + 1). The row
                     * lists only the ground startup 21:8. */
                    if (data->char_id == 0x39 && opts.preview_corner_whiff && opts.preview_drill_cmd &&
                        !opts.assist_macro && !strcmp(entry,"pl39_sp_atck") &&
                        first.group == 21 && first.anim == 8 &&
                        out->states.n == first_state + 3 &&
                        out->states.v[first_state].group == 21 && out->states.v[first_state].anim == 8 &&
                        s->group == 21 && prev->group == 21 &&
                        ((s->anim == 14 && prev->anim == 8) ||
                         (last && s->anim == 15 && prev->anim == 14))) continue;
                    /* s_pl06.c:super_start uses caldir_pos_256, then
                     * mirrors the angle and selects beam_dir+10. The
                     * level ground target with the reviewed corner
                     * facing gives direction 12. super_stop then selects
                     * the fixed ground recovery 26. */
                    if (data->char_id == 0x06 && opts.preview_corner_whiff &&
                        !strcmp(entry,"sp_super") && !opts.airborne &&
                        first.group == 21 && first.anim == 9 && s->group == 21 &&
                        prev->group == 21 &&
                        ((s->anim == 22 && (prev->anim == 9 || prev->anim == 22)) ||
                         (last && s->anim == 26 && prev->anim == 22))) continue;
                    /* s_pl34.c:rocket_wait selects recovery after the fist returns. */
                    if (data->char_id == 0x34 && opts.preview_corner_whiff && !opts.airborne &&
                        opts.level.present &&
                        ((opts.assist_macro && opts.assist_personal == 0 &&
                          !strcmp(opts.assist_macro,"pl34_sp_rocket") && !strcmp(entry,"pl34_sp_atck") &&
                          opts.level.value == 0) ||
                         (!opts.assist_macro && !strcmp(entry,"sp_rocket") &&
                          (opts.level.value == 0 || opts.level.value == 1))) &&
                        out->states.n == first_state + 2 && first.group == 21 && first.anim == 0 &&
                        last && prev->group == 21 && prev->anim == 0 &&
                        s->group == 21 && s->anim == 1)
                        continue;
                    /* s_pl0c.c:2190,2314 compute a Super pose from the
                     * six-bit movement direction; 2375 selects landing.
                     * These are actual interpreted source states, not a
                     * replacement for the strict catalog's listed states. */
                    if (data->char_id==0x0c && opts.preview_corner_whiff &&
                        !strcmp(entry,"sp_maximum") && first.group==22 &&
                        (first.anim==0 || first.anim==1) && prev->group==22 &&
                        ((s->group==22 && s->anim>=2 && s->anim<=27 && prev->anim>=0 && prev->anim<=27) ||
                         (last && s->group==1 && s->anim==3 && (prev->anim==2 || prev->anim==3))))
                        continue;
                    /* s_pl30.c:1586,1654: the released Strike selects
                     * its final retract animation through strike_ret_tbl. */
                    if (data->char_id == 0x30 && !strcmp(entry,"pl30_sp_atck") &&
                        opts.preview_corner_whiff && opts.level.present &&
                        (opts.level.value == 0 || opts.level.value == 1) &&
                        ((!opts.assist_macro && opts.sp_type.present && opts.sp_type.value == 4) ||
                         (opts.assist_macro && !strcmp(opts.assist_macro,"pl30_sp_strike") && opts.level.value == 1)) &&
                        first.group == 21 && first.anim == 44 - opts.level.value && last &&
                        prev->group == 21 && prev->anim == first.anim &&
                        s->group == 21 && s->anim == 47 - opts.level.value)
                        continue;
                    /* s_pl17.c:crackdown_dash selects the recovery
                     * by attack strength, not the catalog's literal scan. */
                    if (data->char_id == 0x17 && !strcmp(entry,"sp_crackdown") &&
                        opts.preview_corner_whiff && opts.level.present &&
                        (opts.level.value == 0 || opts.level.value == 1) &&
                        first.group == 21 && first.anim == 18 && last &&
                        prev->group == 21 && prev->anim == 18 &&
                        s->group == 21 && s->anim == 19 + opts.level.value)
                        continue;
                    /* Far Dhalsim kicks use atck_level+6 (light/heavy
                     * input), not nml_no+6. A medium is a light chain. */
                    if (data->char_id == 0x25 && opts.normal_preview && !opts.preview_combo &&
                        first.group == 10 && (first.anim == 4 || first.anim == 5) &&
                        opts.normal_group == 10 && opts.normal_no == first.anim - 3 &&
                        last && prev->group == 10 && prev->anim == first.anim &&
                        s->group == 10 && s->anim == first.anim + 2 &&
                        state_in_listed(states,n_states,10,first.anim+3))
                        continue;
                    if (data->char_id == 0x07 && !strcmp(entry, "sp_fatal") &&
                        first.group == 22 && (first.anim == 11 || first.anim == 12) &&
                        ((s->group == 1 && s->anim == 1 && prev->group == 22 && prev->anim == 13) ||
                         (last && s->group == 1 && s->anim == 4 && prev->group == 1 && prev->anim == 1)))
                        continue; /* fatal_slash, fatal_fall */
                    if (data->char_id == 0x09 && !strcmp(entry, "sp_arctic") &&
                        first.group == 22 && (first.anim == 0 || first.anim == 1) && last &&
                        s->group == 22 && prev->group == 22 &&
                        ((prev->anim == 2 && s->anim == 6) || (prev->anim == 3 && s->anim == 7)))
                        continue; /* arctic_keep: pl_char_set2 */
                    if (data->char_id == 0x15 && !strcmp(entry, "sp_midori") &&
                        first.group == 21 && first.anim == 10 && last &&
                        s->group == 21 && s->anim == 11 && prev->group == 21 &&
                        (prev->anim == 2 || prev->anim == 12 || prev->anim == 15))
                        continue; /* s_pl15.c:midori_land selects 21:11 row 5 */
                    if (data->char_id == 0x25 && !strcmp(entry, "sp_inferno") &&
                        first.group == 22 && first.anim == 0 && last &&
                        prev->group == 22 && prev->anim == 0 &&
                        s->group == 22 && s->anim == 2)
                        continue; /* s_pl25.c:inferno_flame grounded recovery */
                    if (data->char_id == 0x0c && !strcmp(entry, "sp_hwebthrow") &&
                        first.group == 22 && first.anim == 32 && last &&
                        prev->group == 22 && prev->anim == 34 && s->group == 1 && s->anim == 3)
                        continue; /* hwebthrow_fall: missed web */
                    if (data->char_id == 0x1b && opts.normal_preview && first.group == 21 &&
                        first.anim == 21 && last && prev->group == 21 && prev->anim == 21 &&
                        s->group == 21 && s->anim == 24)
                        continue; /* lever_atck0_set: end of Reishiki hold */
                    /* s_pl14.c:enou_rush_wait selects 22:37 when the rush's
                     * timer runs out; the row lists the wind-up and the rush
                     * loop (33, 41), not this fixed run-out. */
                    if (data->char_id == 0x14 && opts.preview_giant == 3 && last &&
                        first.group == 22 && first.anim == 33 &&
                        s->group == 22 && s->anim == 37 && prev->group == 22 && prev->anim == 41)
                        continue;
                    if (data->char_id == 0x21 && !strcmp(entry, "sp_break") &&
                        first.group == 21 && first.anim == 25 && s->group == 21 &&
                        s->anim >= 7 && s->anim <= 14 && prev->group == 21 &&
                        (prev->anim == 25 || (prev->anim >= 7 && prev->anim <= 14)))
                        continue; /* break_shot: break_char indexed by shot number */
                }
                if (opts.preview && opts.normal_preview && opts.preview_normal_continuations &&
                    !opts.preview_combo && i > 0 && s->tick > out->states.v[0].tick &&
                    s->normal_continuation && (s->group == 1 || s->group == 20 ||
                    (s->group >= 7 && s->group <= 12))) {
                    extra = true;
                    continue;
                }
                StrBuf msg;
                sb_init(&msg);
                sb_printf(&msg, "run: plays %ld:%ld, which the row does not list", (long)out->states.v[i].group,
                          (long)out->states.v[i].anim);
                code_timing_log(entry, msg.s);
                sb_free(&msg);
                routine_run_result_free(out);
                memset(out, 0, sizeof *out);
                return false;
            }
        }
        if (extra) for (size_t j = 0; j < n_states; j++) {
            if (states[j].effect) continue;
            bool observed = false;
            for (size_t i = first_state; i < out->states.n; i++)
                if (out->states.v[i].group == states[j].group &&
                    out->states.v[i].anim == states[j].anim) observed = true;
            if (!observed) {
                code_timing_log(entry, "run: normal continuation omits a declared fighter state");
                routine_run_result_free(out);
                memset(out, 0, sizeof *out);
                return false;
            }
        }
    }
    return true;
}

