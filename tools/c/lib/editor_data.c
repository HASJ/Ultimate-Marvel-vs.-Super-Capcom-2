/* editor_data: the moves, the caches and the temporary page of tools/move_editor/editor_data.py (see editor_data.h). The child
 * processes of measure_and_sync are in editor_data_run.c. */
#include "editor_data.h"

#include <ctype.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "editor_data_priv.h"
#include "gen_build.h"
#include "move_catalog_src.h"

#include <windows.h> /* last: it defines `hyper`, a parameter name in gen_build.h */

const char *const editor_data_categories[EDITOR_DATA_N_CATEGORIES] = {
    "Normals", "Command Normals", "Target Combos", "Throws", "Specials", "Follow-ups", "Hypers", "Assists",
};

int editor_data_category_index(const char *category)
{
    for (int i = 0; i < EDITOR_DATA_N_CATEGORIES; i++)
        if (category && !strcmp(category, editor_data_categories[i])) return i;
    return -1;
}

/* ---- small helpers ---- */

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

static void set_err(char **err, char *msg)
{
    if (err) *err = msg;
    else free(msg);
}

char *editor_data_full_path(const char *path)
{
    char buf[4096];
    DWORD n = GetFullPathNameA(path && *path ? path : ".", sizeof buf, buf, NULL);
    char *out = n && n < sizeof buf ? util_xstrdup(buf) : util_xstrdup(path);
    for (char *p = out; *p; p++)
        if (*p == '/') *p = '\\';
    size_t len = strlen(out);
    while (len > 3 && out[len - 1] == '\\') out[--len] = '\0';
    return out;
}

static StrList strlist_copy(const StrList *l)
{
    StrList out = {0};
    for (size_t i = 0; i < l->n; i++) strlist_push(&out, l->v[i]);
    return out;
}

static const PyJson *jget(const PyJson *o, const char *key)
{
    return o && pyjson_type(o) == PYJSON_OBJECT ? pyjson_obj_get(o, key) : NULL;
}

/* bool(v) of a loaded JSON value. */
static bool jtruth(const PyJson *v)
{
    if (!v) return false;
    switch (pyjson_type(v)) {
    case PYJSON_NULL: return false;
    case PYJSON_BOOL: return pyjson_get_bool(v);
    case PYJSON_INT: return pyjson_get_int(v) != 0;
    case PYJSON_FLOAT: return pyjson_get_float(v) != 0.0;
    case PYJSON_STRING: return pyjson_get_strlen(v) != 0;
    case PYJSON_ARRAY: return pyjson_arr_len(v) != 0;
    case PYJSON_OBJECT: return pyjson_obj_len(v) != 0;
    }
    return false;
}

/* str(v or ""). */
static char *jstr_or_empty(const PyJson *v)
{
    if (!jtruth(v)) return util_xstrdup("");
    if (pyjson_type(v) == PYJSON_STRING) return util_xstrdup(pyjson_get_str(v));
    if (pyjson_type(v) == PYJSON_INT) return fmt("%" PRId64, pyjson_get_int(v));
    if (pyjson_type(v) == PYJSON_BOOL) return util_xstrdup("True");
    util_die("editor_data: a recipe value that is not a string or an int");
}

/* ---- the data the rows are computed against ---- */

void editor_data_pl_data_from_char(const CharSourceData *cd, FdPlDatCharData *out)
{
    frame_data_from_char_data(cd->char_id, cd, out);
}

/* The maps and rules are on the heap: a pointer the functions returned stays valid when another root's entry makes the vector
 * grow, until editor_data_clear_caches. */
typedef struct {
    char *key;
    FdI64Map *map;
} RefEntry;
typedef struct {
    char *key;
    BounceVec *rules;
} BounceEntry;
typedef struct {
    char *key; /* the folder's full path */
    char *sig;
    EdMeasuredTable *table;
} MeasuredEntry;

static VEC(RefEntry) ref_cache;
static VEC(BounceEntry) bounce_cache;
static VEC(MeasuredEntry) measured_cache;
static VEC(EdMeasuredTable *) old_tables; /* the tables a reload or a drop replaced: callers may still hold them */
/* measured_cache and old_tables: measure_and_sync drops a table on its worker thread while the window's thread may be loading
 * one. SRWLOCK_INIT needs no init call. */
static SRWLOCK measured_lock = SRWLOCK_INIT;

const FdI64Map *editor_data_ref_damage(const char *repo_root, char **err)
{
    char *key = editor_data_full_path(repo_root);
    for (size_t i = 0; i < ref_cache.n; i++) {
        if (!strcmp(ref_cache.v[i].key, key)) {
            free(key);
            return ref_cache.v[i].map;
        }
    }
    FdPlDatCharData ryu;
    char *msg = NULL;
    FdStatus st = frame_data_load_char_binary(key, 0, NULL, &ryu, &msg);
    if (st != FD_OK) {
        set_err(err, fmt("%s: %s", frame_data_status_exc(st), msg ? msg : ""));
        free(msg);
        free(key);
        return NULL;
    }
    RefEntry e = {key, util_xcalloc(1, sizeof(FdI64Map))};
    frame_data_damage_durations(&ryu, e.map);
    frame_data_free(&ryu);
    VEC_PUSH(&ref_cache, e);
    return e.map;
}

const BounceVec *editor_data_bounce_rules(const char *repo_root)
{
    char *key = editor_data_full_path(repo_root);
    for (size_t i = 0; i < bounce_cache.n; i++) {
        if (!strcmp(bounce_cache.v[i].key, key)) {
            free(key);
            return bounce_cache.v[i].rules;
        }
    }
    BounceEntry e = {key, util_xcalloc(1, sizeof(BounceVec))};
    c_data_parse_bounce_rules(key, e.rules);
    VEC_PUSH(&bounce_cache, e);
    return e.rules;
}

static void measured_fields_free(GenMeasured *r)
{
    free(r->move_id);
    free(r->status);
    free(r->st);
    free(r->act);
    free(r->act_hits);
    free(r->rec);
    free(r->hit);
    free(r->blk);
    free(r->note);
    free(r->air);
    free(r->down);
}

static void table_free(EdMeasuredTable *t)
{
    if (!t) return;
    gen_merge_measurements_free(&t->items);
    smap_free(&t->index);
    free(t);
}

static char *measured_key(int64_t char_id, const char *move_id)
{
    return fmt("%" PRIx64 "\t%s", char_id, move_id);
}

static const EdMeasuredTable empty_table;

static char *measured_folder(const char *repo_root)
{
    char *root = editor_data_full_path(repo_root);
    char *path = fmt("%s\\tools\\movelist_measured", root);
    free(root);
    return path;
}

static MeasuredEntry *measured_entry(const char *key)
{
    for (size_t i = 0; i < measured_cache.n; i++)
        if (!strcmp(measured_cache.v[i].key, key)) return &measured_cache.v[i];
    return NULL;
}

const EdMeasuredTable *editor_data_load_measured(const char *repo_root)
{
    char *path = measured_folder(repo_root);
    GenCharIds ids = gen_outputs_char_files(path, ".txt");
    StrBuf sig;
    sb_init(&sig);
    bool ok = true;
    for (size_t i = 0; i < ids.n && ok; i++) {
        char *file = gen_outputs_char_file(path, ids.v[i], ".txt");
        WIN32_FILE_ATTRIBUTE_DATA fa;
        if (GetFileAttributesExA(file, GetFileExInfoStandard, &fa)) {
            uint64_t mtime = ((uint64_t)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
            uint64_t size = ((uint64_t)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
            sb_printf(&sig, "char_%02" PRIx64 ".txt\t%" PRIu64 "\t%" PRIu64 "\n", ids.v[i], mtime, size);
        } else {
            ok = false; /* the OSError of p.stat() */
        }
        free(file);
    }
    size_t nfiles = ids.n;
    VEC_FREE(&ids);
    if (!ok || !nfiles) {
        sb_free(&sig);
        free(path);
        return &empty_table;
    }
    AcquireSRWLockExclusive(&measured_lock);
    MeasuredEntry *hit = measured_entry(path);
    if (hit && !strcmp(hit->sig, sig.s)) {
        EdMeasuredTable *same = hit->table;
        ReleaseSRWLockExclusive(&measured_lock);
        sb_free(&sig);
        free(path);
        return same;
    }
    EdMeasuredTable *t = util_xcalloc(1, sizeof *t);
    smap_init(&t->index);
    GenMeasurements all = gen_merge_parse_measured(path);
    for (size_t i = 0; i < all.n; i++) {
        char *k = measured_key(all.v[i].char_id, all.v[i].move_id);
        SmapVal at;
        if (smap_get(&t->index, k, &at)) {
            measured_fields_free(&t->items.v[at.i]);
            t->items.v[at.i] = all.v[i];
        } else {
            smap_set(&t->index, k, smap_val_i((int64_t)t->items.n));
            VEC_PUSH(&t->items, all.v[i]);
        }
        free(k);
    }
    VEC_FREE(&all);
    if (hit) {
        VEC_PUSH(&old_tables, hit->table);
        hit->table = t;
        free(hit->sig);
        hit->sig = sb_take(&sig);
        free(path);
    } else {
        MeasuredEntry e = {path, sb_take(&sig), t};
        VEC_PUSH(&measured_cache, e);
    }
    ReleaseSRWLockExclusive(&measured_lock);
    return t;
}

const GenMeasured *editor_data_measured_get(const EdMeasuredTable *t, int64_t char_id, const char *move_id)
{
    if (!t || !t->items.n) return NULL;
    char *k = measured_key(char_id, move_id);
    SmapVal at;
    bool found = smap_get(&t->index, k, &at);
    free(k);
    return found ? &t->items.v[at.i] : NULL;
}

bool editor_data_measured_cached(const char *repo_root)
{
    char *path = measured_folder(repo_root);
    AcquireSRWLockShared(&measured_lock);
    bool found = measured_entry(path) != NULL;
    ReleaseSRWLockShared(&measured_lock);
    free(path);
    return found;
}

void editor_data_drop_measured(const char *repo_root)
{
    char *path = measured_folder(repo_root);
    AcquireSRWLockExclusive(&measured_lock);
    for (size_t i = 0; i < measured_cache.n; i++) {
        MeasuredEntry *e = &measured_cache.v[i];
        if (strcmp(e->key, path)) continue;
        VEC_PUSH(&old_tables, e->table);
        free(e->key);
        free(e->sig);
        memmove(e, e + 1, (measured_cache.n - i - 1) * sizeof *e);
        measured_cache.n--;
        break;
    }
    ReleaseSRWLockExclusive(&measured_lock);
    free(path);
}

PyJson *editor_data_measured_page_values(const GenMeasured *m, const PyJson *computed)
{
    return gen_merge_measured_page_values(m, computed);
}

void editor_data_clear_caches(void)
{
    for (size_t i = 0; i < ref_cache.n; i++) {
        free(ref_cache.v[i].key);
        frame_data_map_free(ref_cache.v[i].map);
        free(ref_cache.v[i].map);
    }
    VEC_FREE(&ref_cache);
    for (size_t i = 0; i < bounce_cache.n; i++) {
        free(bounce_cache.v[i].key);
        BounceVec *rules = bounce_cache.v[i].rules;
        for (size_t j = 0; j < rules->n; j++) free(rules->v[j].comment);
        VEC_FREE(rules);
        free(rules);
    }
    VEC_FREE(&bounce_cache);
    AcquireSRWLockExclusive(&measured_lock);
    for (size_t i = 0; i < measured_cache.n; i++) {
        free(measured_cache.v[i].key);
        free(measured_cache.v[i].sig);
        table_free(measured_cache.v[i].table);
    }
    VEC_FREE(&measured_cache);
    for (size_t i = 0; i < old_tables.n; i++) table_free(old_tables.v[i]);
    VEC_FREE(&old_tables);
    ReleaseSRWLockExclusive(&measured_lock);
}

/* ---- the moves ---- */

EdMove editor_data_move_new(const char *category, const char *label, const char *input, const char *move_id)
{
    return (EdMove){
        .category = util_xstrdup(category), .label = util_xstrdup(label), .input = util_xstrdup(input),
        .move_id = util_xstrdup(move_id), .catalog_key = util_xstrdup(""), .vkey = util_xstrdup(""),
        .setup = util_xstrdup(""), .air = MC_NONE,
    };
}

static void thc_free(EdThcLink *t)
{
    free(t->macro);
    free(t->name);
    free(t->catalog_key);
    free(t->vkey);
    VEC_FREE(&t->states);
}

static void assist_link_free(EdAssistLink *a)
{
    if (!a) return;
    free(a->slot);
    FdAssists one = {0};
    VEC_PUSH(&one, a->info);
    frame_data_assists_free(&one);
    gen_assist_free(&a->row);
    for (size_t i = 0; i < a->thc.n; i++) thc_free(&a->thc.v[i]);
    VEC_FREE(&a->thc);
    free(a);
}

void editor_data_move_free(EdMove *m)
{
    free(m->category);
    free(m->label);
    free(m->input);
    free(m->move_id);
    VEC_FREE(&m->states);
    free(m->catalog_key);
    free(m->vkey);
    free(m->setup);
    strlist_free(&m->props);
    if (m->row) {
        gen_row_free(m->row);
        free(m->row);
    }
    free(m->form);
    assist_link_free(m->assist);
    *m = (EdMove){0};
}

void editor_data_moves_free(EdMoves *v)
{
    for (size_t i = 0; i < v->n; i++) editor_data_move_free(&v->v[i]);
    VEC_FREE(v);
}

bool editor_data_primary_state(const EdMove *m, GenState *out)
{
    for (size_t i = 0; i < m->states.n; i++) {
        if (!m->states.v[i].effect) {
            *out = m->states.v[i];
            return true;
        }
    }
    if (!m->states.n) return false;
    *out = m->states.v[0];
    return true;
}

static const char *category_of(const GenRow *row)
{
    const PyJson *k = jget(row->recipe, "kind");
    char *kind = jstr_or_empty(k);
    static const char *const kinds[][2] = {
        {"norm", "Normals"}, {"cmd", "Command Normals"}, {"combo", "Target Combos"}, {"throw", "Throws"},
        {"spec", "Specials"}, {"followup", "Follow-ups"}, {"hyper", "Hypers"},
    };
    const char *found = NULL;
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0] && !found; i++)
        if (!strcmp(kind, kinds[i][0])) found = kinds[i][1];
    free(kind);
    if (found) return found;
    static const char *const secs[][2] = {{"NORM", "Normals"}, {"CMD", "Command Normals"}, {"SPEC", "Specials"}, {"HYPER", "Hypers"}};
    for (size_t i = 0; i < sizeof secs / sizeof secs[0]; i++)
        if (row->sec && !strcmp(row->sec, secs[i][0])) return secs[i][1];
    return "Command Normals";
}

/* _from_row(row): the row moves into the new EdMove (the caller's row is left empty). */
static EdMove from_row(GenRow *row)
{
    EdMove m = editor_data_move_new(category_of(row), row->name, row->input, row->move_id);
    for (size_t i = 0; i < row->states.n; i++) VEC_PUSH(&m.states, row->states.v[i]);
    m.atck_no = row->atck_no;
    free(m.catalog_key);
    m.catalog_key = jstr_or_empty(jget(row->recipe, "key"));
    free(m.vkey);
    m.vkey = jstr_or_empty(jget(row->recipe, "vkey"));
    m.unused = row->unused;
    free(m.setup);
    m.setup = util_xstrdup(row->setup);
    m.props = strlist_copy(&row->props);
    m.form = row->form ? util_xstrdup(row->form) : NULL;
    const PyJson *air = jget(row->recipe, "air");
    m.air = air ? (jtruth(air) ? 1 : 0) : MC_NONE;
    m.row = util_xmalloc(sizeof *m.row);
    *m.row = *row;
    *row = (GenRow){0};
    return m;
}

static bool same_nullable(const char *a, const char *b)
{
    return a && b ? !strcmp(a, b) : a == b;
}

static bool covers_version(const StrList *versions, const char *key)
{
    return !versions->n || move_catalog_strset_has(versions, key);
}

const McVersion *editor_data_hyper_representative(const McMove *move)
{
    if (!move || strcmp(move->kind, "Hyper") || move->versions.n != 2 || move->alt_commands.n)
        return NULL;
    /* Both buttons are required by this command. com_sw_set (src/pl_com.c:1478-1481)
     * assigns the heavy level last, so there is no separately selectable light version. */
    int pk = util_endswith(move->command, "+PP") ? 0 : util_endswith(move->command, "+KK") ? 1 : -1;
    if (pk < 0) return NULL;
    const McVersion *low = move_catalog_move_version(move, pk ? "LK" : "LP");
    const McVersion *high = move_catalog_move_version(move, pk ? "HK" : "HP");
    if (!low || !high) return NULL;
    if (low->combos.n != 1 || high->combos.n != 1 ||
        low->combos.v[0].level != 0 || high->combos.v[0].level != 1 ||
        low->combos.v[0].pk != pk || high->combos.v[0].pk != pk) return NULL;
    int64_t ll = 0, hl = 0;
    bool lm = move_catalog_keyint_get(&move->version_levels, low->key, &ll);
    bool hm = move_catalog_keyint_get(&move->version_levels, high->key, &hl);
    if (lm != hm || (lm && ll != hl)) return NULL;
    /* Keep distinct branch/stance/hit coverage. The raw catalog remains available even
     * when every state and hit belongs equally to both inferred aliases. */
    for (size_t i = 0; i < move->states.n; i++) {
        const McState *s = move->states.v[i];
        if (covers_version(&s->versions, low->key) != covers_version(&s->versions, high->key)) return NULL;
        const McIntVec *a = move_catalog_hitmap_get(&s->hits, low->key);
        const McIntVec *b = move_catalog_hitmap_get(&s->hits, high->key);
        if ((a ? a->n : 0) != (b ? b->n : 0)) return NULL;
        for (size_t j = 0; a && j < a->n; j++) if (a->v[j] != b->v[j]) return NULL;
    }
    for (size_t i = 0; i < move->hits.n; i++)
        if (covers_version(&move->hits.v[i]->versions, low->key) !=
            covers_version(&move->hits.v[i]->versions, high->key)) return NULL;
    return high;
}

bool editor_data_hyper_grouped(const EdMoves *moves, const McMove *move)
{
    bool found = false;
    if (!editor_data_hyper_representative(move)) return false;
    for (size_t i = 0; i < moves->n; i++) {
        const EdMove *m = &moves->v[i];
        if (strcmp(m->category, "Hypers") || strcmp(m->catalog_key, move->key) ||
            !same_nullable(m->form, move->form)) continue;
        if (!m->grouped_hyper) return false;
        found = true;
    }
    return found;
}

static bool same_recipe_except_strength(const PyJson *a, const PyJson *b)
{
    PyJson *x = pyjson_copy(a), *y = pyjson_copy(b);
    pyjson_obj_del(x, "level");
    pyjson_obj_del(y, "level");
    pyjson_obj_del(x, "vkey");
    pyjson_obj_del(y, "vkey");
    bool equal = pyjson_equal(x, y);
    pyjson_free(x);
    pyjson_free(y);
    return equal;
}

static size_t strength_suffix_base(const EdMove *m)
{
    size_t n = strlen(m->label), v = strlen(m->vkey);
    if (n <= v + 3 || m->label[n - v - 3] != ' ' ||
        m->label[n - v - 2] != '(' || m->label[n - 1] != ')' ||
        strncmp(m->label + n - v - 1, m->vkey, v)) return 0;
    return n - v - 3;
}

static bool alias_rows(const EdMove *a, const EdMove *b)
{
    size_t n = strength_suffix_base(a);
    if (!n || n != strength_suffix_base(b) || strncmp(a->label, b->label, n) ||
        strcmp(a->input, b->input) || strcmp(a->setup, b->setup) ||
        a->air != b->air || a->unused != b->unused || !same_nullable(a->form, b->form) ||
        !a->row || !b->row || strcmp(a->row->measure_input, b->row->measure_input) ||
        strcmp(a->row->guard, b->row->guard) || a->row->child || b->row->child ||
        a->row->non_attack != b->row->non_attack ||
        a->atck_no.present != b->atck_no.present ||
        (a->atck_no.present && a->atck_no.value != b->atck_no.value) ||
        a->states.n != b->states.n ||
        !pyjson_equal(a->row->routines, b->row->routines) ||
        !pyjson_equal(a->row->spawn, b->row->spawn) ||
        !same_recipe_except_strength(a->row->recipe, b->row->recipe)) return false;
    for (size_t i = 0; i < a->states.n; i++) {
        const GenState *x = &a->states.v[i], *y = &b->states.v[i];
        if (x->group != y->group || x->anim != y->anim || x->effect != y->effect) return false;
    }
    return true;
}

void editor_data_group_hyper_rows(EdMoves *moves, const McCatalog *catalog)
{
    for (size_t i = 0; i < moves->n; i++) {
        EdMove *a = &moves->v[i];
        if (strcmp(a->category, "Hypers") || a->grouped_hyper) continue;
        const McMove *mv = move_catalog_catalog_move_by_key(catalog, a->catalog_key);
        const McVersion *rep = editor_data_hyper_representative(mv);
        if (!rep || strcmp(a->input, mv->command) || !same_nullable(a->form, mv->form)) continue;
        if (!strcmp(a->vkey, "*")) {
            a->grouped_hyper = true; /* the generator already emits the canonical PP/KK input */
            continue;
        }
        const char *low = !strcmp(rep->key, "HP") ? "LP" : "LK";
        if (strcmp(a->vkey, low) && strcmp(a->vkey, rep->key)) continue;
        for (size_t j = i + 1; j < moves->n; j++) {
            EdMove *b = &moves->v[j];
            if (strcmp(b->category, "Hypers") || strcmp(a->catalog_key, b->catalog_key) ||
                strcmp(b->vkey, !strcmp(a->vkey, low) ? rep->key : low) || !alias_rows(a, b)) continue;
            size_t base = strength_suffix_base(a);
            if (!strcmp(a->vkey, low)) {
                editor_data_move_free(a);
                *a = *b;
            } else editor_data_move_free(b);
            a->label[base] = '\0';
            a->grouped_hyper = true;
            /* Keep the representative row, including its actual move_id, recipe and measurement key. */
            memmove(moves->v + j, moves->v + j + 1, (moves->n - j - 1) * sizeof *moves->v);
            moves->n--;
            break;
        }
    }
}

int editor_data_default_air(const McMove *move)
{
    bool any = false, all_air = true;
    const char *first = move->command;
    if (first && *first) {
        any = true;
        all_air = util_startswith(first, "air ");
    }
    for (size_t i = 0; i < move->alt_commands.n; i++) {
        const char *c = move->alt_commands.v[i];
        if (!c || !*c) continue;
        any = true;
        if (!util_startswith(c, "air ")) all_air = false;
    }
    if (!any) return MC_NONE;
    return all_air ? 1 : 0;
}

int editor_data_move_air(const McMove *move, const EdMove *em, const McHit *hit)
{
    if (hit && hit->stance && (!strcmp(hit->stance, "ground") || !strcmp(hit->stance, "air"))) return !strcmp(hit->stance, "air");
    if (em && em->catalog_key && !strcmp(em->catalog_key, move->key) &&
        (!strcmp(em->category, "Specials") || !strcmp(em->category, "Hypers") || !strcmp(em->category, "Assists")))
        return em->air;
    return editor_data_default_air(move);
}

const char *editor_data_assist_version(const McMove *move, bool has_level, int64_t level)
{
    if (!move->versions.n) return "*";
    for (size_t i = 0; i < move->versions.n; i++) {
        const char *key = move->versions.v[i].key;
        int64_t v;
        bool has = move_catalog_keyint_get(&move->version_levels, key, &v);
        if (has == has_level && (!has || v == level)) return key;
    }
    int want = has_level && level == 0 ? 'L' : 'H';
    for (size_t i = 0; i < move->versions.n; i++) {
        const char *key = move->versions.v[i].key;
        if (toupper((unsigned char)*key) == want) return key;
    }
    return move->versions.v[0].key;
}

static const McMove *move_for_macro(const McCatalog *cat, const McDefs *defs, const char *macro)
{
    SmapVal v;
    bool has = macro && smap_get(&defs->values, macro, &v);
    return move_catalog_catalog_move_for_sp(cat, has, has ? v.i : 0);
}

static void push_states(EdStates *dst, const McStatePtrs *states)
{
    for (size_t i = 0; i < states->n; i++) {
        GenState s = {states->v[i]->group, states->v[i]->anim, states->v[i]->effect};
        VEC_PUSH(dst, s);
    }
}

static GenAssistRow assist_row_copy(const GenAssistRow *a)
{
    GenAssistRow out = gen_assist_new(a->slot, a->name, a->kind, a->thc);
    out.props = strlist_copy(&a->props);
    out.air = a->air;
    return out;
}

void editor_data_assist_moves(const char *repo_root, int64_t char_id, const McCatalog *cat, const GenAssistRow *assists, size_t n,
                              EdMoves *out)
{
    FdAssists info = {0};
    frame_data_parse_assist_details(repo_root, char_id, &info);
    if (!info.n) {
        frame_data_assists_free(&info);
        return;
    }
    McDefs *defs = move_catalog_src_parse_defs(repo_root, (int)char_id);
    for (size_t i = 0; i < info.n; i++) {
        FdAssistInfo *a = &info.v[i];
        const GenAssistRow *arow = NULL;
        for (size_t j = 0; j < n; j++)
            if (!strcmp(assists[j].slot, a->slot)) arow = &assists[j]; /* {a.slot: a for a in assists}: the last one */
        if (!arow) continue;
        const McMove *move = move_for_macro(cat, defs, a->macro);
        const char *vkey = move ? editor_data_assist_version(move, a->has_level, a->level) : "";
        int air = arow->air.present ? (arow->air.value ? 1 : 0) : MC_NONE;
        EdMove em = editor_data_move_new("Assists", arow->name, a->slot, "");
        if (move) {
            McStatePtrs st = move_catalog_move_states_for(move, vkey, air, false);
            push_states(&em.states, &st);
            VEC_FREE(&st);
            int64_t hit;
            if (move_catalog_move_primary_hit(move, vkey, air, &hit)) em.atck_no = (GenOptionalInt){true, hit};
            free(em.catalog_key);
            em.catalog_key = util_xstrdup(move->key);
        }
        free(em.vkey);
        em.vkey = util_xstrdup(vkey);
        em.props = strlist_copy(&arow->props);
        em.air = air;
        EdAssistLink *link = util_xcalloc(1, sizeof *link);
        link->slot = util_xstrdup(a->slot);
        for (size_t t = 0; t < a->thc_macros.n; t++) {
            const char *macro = a->thc_macros.v[t];
            const McMove *tm = move_for_macro(cat, defs, macro);
            EdThcLink l = {0};
            l.macro = util_xstrdup(macro);
            if (tm) {
                const char *tv = tm->versions.n ? tm->versions.v[0].key : "*";
                l.name = util_xstrdup(tm->name);
                l.catalog_key = util_xstrdup(tm->key);
                l.vkey = util_xstrdup(tv);
                McStatePtrs st = move_catalog_move_states_for(tm, tv, editor_data_default_air(tm), false);
                push_states(&l.states, &st);
                VEC_FREE(&st);
            } else {
                l.name = move_catalog_humanize(macro);
                l.catalog_key = util_xstrdup("");
                l.vkey = util_xstrdup("");
            }
            VEC_PUSH(&link->thc, l);
        }
        link->info = *a;
        *a = (FdAssistInfo){0};
        link->row = assist_row_copy(arow);
        em.assist = link;
        VEC_PUSH(out, em);
    }
    move_catalog_src_defs_free(defs);
    frame_data_assists_free(&info);
}

bool editor_data_build_editor_moves(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                                    const BounceVec *bounce, const PyJson *overrides, EdMoves *out, char **err)
{
    if (err) *err = NULL;
    *out = (EdMoves){0};
    char *root = editor_data_full_path(repo_root);
    const FdI64Map *ref = editor_data_ref_damage(root, err);
    if (!ref) {
        free(root);
        return false;
    }
    GenBuildOptions opt = {root, NULL, ref, bounce ? bounce : editor_data_bounce_rules(root)};
    FdPlDatCharData data;
    editor_data_pl_data_from_char(cd, &data);
    GenCharPage page;
    bool ok = gen_build_page(&opt, char_id, &data, catalog, overrides, &page, err);
    frame_data_free(&data);
    if (!ok) {
        free(root);
        return false;
    }
    EdMoves moves = {0};
    for (size_t i = 0; i < page.rows.n; i++) VEC_PUSH(&moves, from_row(&page.rows.v[i]));
    editor_data_group_hyper_rows(&moves, catalog);
    if (catalog->forms) {
        for (size_t i = 0; i < moves.n; i++) {
            EdMove *m = &moves.v[i];
            m->form_index = (GenOptionalInt){false, 0};
            for (size_t f = 0; m->form && f < catalog->forms->forms.n; f++) {
                if (!strcmp(catalog->forms->forms.v[f].id, m->form)) {
                    m->form_index = (GenOptionalInt){true, (int64_t)f};
                    break;
                }
            }
        }
    }
    /* moves.sort(key=CATEGORIES.index): stable, so the page order is kept inside a category */
    for (int c = 0; c < EDITOR_DATA_N_CATEGORIES; c++)
        for (size_t i = 0; i < moves.n; i++)
            if (editor_data_category_index(moves.v[i].category) == c) VEC_PUSH(out, moves.v[i]);
    if (out->n != moves.n) util_die("editor_data: a row of an unknown category");
    VEC_FREE(&moves);
    editor_data_assist_moves(root, char_id, catalog, page.assists.v, page.assists.n, out);
    gen_page_free(&page);
    free(root);
    return true;
}

bool editor_data_live_row(const char *repo_root, const FdPlDatCharData *pl_data, const EdMove *move, const FdI64Map *ref_damage,
                          const BounceVec *bounce_rules, GenRow *out, char **err)
{
    if (err) *err = NULL;
    if (!move->row) {
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "ValueError: ");
        move_catalog_repr_str(&sb, move->label, strlen(move->label));
        sb_puts(&sb, " is an assist entry: it has no frame data row of its own");
        set_err(err, sb_take(&sb));
        return false;
    }
    char *root = editor_data_full_path(repo_root);
    GenBuildOptions opt = {root, NULL, ref_damage, bounce_rules};
    bool ok = gen_build_refill(&opt, pl_data, move->row, out, err);
    free(root);
    return ok;
}

const char *editor_data_live_outcome(const char *repo_root, const FdPlDatCharData *pl_data, const EdMove *move,
                                     const FdI64Map *ref_damage, const BounceVec *bounce_rules, bool down)
{
    if (!move->row) return NULL;
    char *root = editor_data_full_path(repo_root), *err = NULL;
    GenBuildOptions opt = {root, NULL, ref_damage, bounce_rules, .air = !down, .down = down};
    GenRow row;
    const char *outcome = NULL;
    if (gen_build_refill(&opt, pl_data, move->row, &row, &err)) {
        outcome = gen_build_stance_outcome(&row, down);
        gen_row_free(&row);
    }
    free(err);
    free(root);
    return outcome;
}

void editor_data_sg_move(const EdMove *m, SgEditorMove *out)

{
    *out = (SgEditorMove){0};
    out->category = util_xstrdup(m->category);
    out->label = util_xstrdup(m->label);
    out->input = util_xstrdup(m->input);
    out->move_id = util_xstrdup(m->move_id);
    for (size_t i = 0; i < m->states.n; i++) {
        SgEmState s = {m->states.v[i].group, m->states.v[i].anim, m->states.v[i].effect};
        VEC_PUSH(&out->states, s);
    }
    out->has_atck_no = m->atck_no.present;
    out->atck_no = m->atck_no.value;
    out->catalog_key = util_xstrdup(m->catalog_key);
    out->form = m->form ? util_xstrdup(m->form) : NULL;
    out->grouped_hyper = m->grouped_hyper;
}

/* ---- the movelist pages in the game folder ---- */

char *editor_data_dist_movelist_dir(const char *repo_root)
{
    char *root = editor_data_full_path(repo_root);
    char *dir = fmt("%s\\ports\\build-dist\\movelists", root);
    free(root);
    return dir;
}

void editor_data_backup_free(EdMlBackup *b)
{
    free(b->path);
    free(b->data);
    *b = (EdMlBackup){0};
}

/* dict(row.computed) if row.computed else row.values() */
static PyJson *computed_of(const GenRow *r)
{
    if (r->computed && pyjson_obj_len(r->computed)) return pyjson_copy(r->computed);
    PyJson *o = pyjson_new_object();
    pyjson_obj_set(o, "st", pyjson_new_cstr(r->st));
    pyjson_obj_set(o, "act", pyjson_new_cstr(r->act));
    pyjson_obj_set(o, "rec", pyjson_new_cstr(r->rec));
    pyjson_obj_set(o, "hit", pyjson_new_cstr(r->hit));
    pyjson_obj_set(o, "blk", pyjson_new_cstr(r->blk));
    return o;
}

/* {r.move_id: computed(r) for r in page.rows} */
static PyJson *values_by_id(const GenCharPage *page)
{
    PyJson *o = pyjson_new_object();
    for (size_t i = 0; i < page->rows.n; i++) pyjson_obj_set(o, page->rows.v[i].move_id, computed_of(&page->rows.v[i]));
    return o;
}

char *editor_data_render_temp_ml(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                                 const BounceVec *bounce, const PyJson *overrides, char **err)
{
    if (err) *err = NULL;
    char *root = editor_data_full_path(repo_root);
    McCatalog *own = NULL;
    if (!catalog) {
        char *odir = move_catalog_override_dir(root);
        own = move_catalog_build_catalog(root, (int)char_id, NULL, true, overrides, odir, err);
        free(odir);
        if (!own) {
            free(root);
            return NULL;
        }
        catalog = own;
    }
    const BounceVec *rules = bounce ? bounce : editor_data_bounce_rules(root);
    const FdI64Map *ref = editor_data_ref_damage(root, err);
    char *text = NULL;
    if (!ref) goto done;
    GenBuildOptions opt = {root, NULL, ref, rules};
    FdPlDatCharData data;
    editor_data_pl_data_from_char(cd, &data);
    GenPages pages = {0};
    GenCharPage page, base;
    bool ok = gen_build_page(&opt, char_id, &data, catalog, overrides, &page, err);
    frame_data_free(&data);
    if (!ok) goto done;
    if (!gen_build_page(&opt, char_id, NULL, catalog, overrides, &base, err)) {
        gen_page_free(&page);
        goto done;
    }
    PyJson *base_vals = values_by_id(&base), *live_vals = values_by_id(&page);
    gen_page_free(&base);
    const EdMeasuredTable *table = editor_data_load_measured(root);
    GenMeasurements keep = {0}; /* shallow copies: the table owns the strings */
    for (size_t i = 0; i < table->items.n; i++) {
        const GenMeasured *m = &table->items.v[i];
        if (m->char_id != char_id) continue;
        const PyJson *live = pyjson_obj_get(live_vals, m->move_id), *was = pyjson_obj_get(base_vals, m->move_id);
        if (live && was && pyjson_equal(live, was)) VEC_PUSH(&keep, *m);
    }
    pyjson_free(base_vals);
    pyjson_free(live_vals);
    VEC_PUSH(&pages, page);
    pyjson_free(gen_merge_measured(&pages, &keep));
    VEC_FREE(&keep);
    text = gen_render_ml(&pages.v[0]);
    gen_pages_free(&pages);
done:
    if (own) move_catalog_catalog_free(own);
    free(root);
    return text;
}

static char *parent_dir(const char *path)
{
    const char *slash = NULL;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\') slash = p;
    return slash && slash != path ? util_xstrndup(path, (size_t)(slash - path)) : NULL;
}

bool editor_data_write_temp_ml(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                               const BounceVec *bounce, const char *dist_dir, const PyJson *overrides, EdMlBackup *backup,
                               char **err)
{
    if (err) *err = NULL;
    *backup = (EdMlBackup){0};
    char *dir = dist_dir ? util_xstrdup(dist_dir) : editor_data_dist_movelist_dir(repo_root);
    char name[32];
    snprintf(name, sizeof name, "char_%02" PRIx64 ".ml", char_id);
    char *path = util_path_join(dir, name);
    free(dir);
    EdMlBackup b = {path, false, NULL, 0};
    DWORD attrs = GetFileAttributesA(path);
    if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        b.data = util_read_bytes(path, &b.len);
        if (!b.data) {
            set_err(err, fmt("OSError: cannot read %s", path));
            editor_data_backup_free(&b);
            return false;
        }
        b.has_data = true;
    }
    char *text = editor_data_render_temp_ml(repo_root, char_id, cd, catalog, bounce, overrides, err);
    if (!text) {
        editor_data_backup_free(&b);
        return false;
    }
    /* gm.write_text: the folder, then the bytes; an OSError there reaches the caller (app.py reports it and goes on) */
    char *dir2 = parent_dir(path);
    bool made = !dir2 || util_mkdirs(dir2);
    if (!made) set_err(err, fmt("OSError: cannot create %s", dir2));
    free(dir2);
    if (made && !util_write_bytes(path, text, strlen(text))) {
        set_err(err, fmt("OSError: cannot write %s", path));
        made = false;
        /* the file may have been cut before the failure: put the old bytes back (or remove the new file), best effort */
        if (b.has_data) util_write_bytes(path, b.data, b.len);
        else DeleteFileA(path);
    }
    free(text);
    if (!made) {
        editor_data_backup_free(&b);
        return false;
    }
    *backup = b;
    return true;
}

bool editor_data_restore_ml(const EdMlBackup *backup, char **err)
{
    if (err) *err = NULL;
    if (!backup->has_data) { /* unlink(missing_ok=True) */
        if (DeleteFileA(backup->path)) return true;
        DWORD e = GetLastError();
        if (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) return true;
        set_err(err, fmt("OSError: cannot remove %s: [WinError %lu]", backup->path, (unsigned long)e));
        return false;
    }
    char *dir = parent_dir(backup->path);
    bool ok = !dir || util_mkdirs(dir);
    if (!ok) set_err(err, fmt("OSError: cannot create %s", dir));
    free(dir);
    if (ok && !util_write_bytes(backup->path, backup->data, backup->len)) {
        set_err(err, fmt("OSError: cannot write %s", backup->path));
        ok = false;
    }
    return ok;
}
