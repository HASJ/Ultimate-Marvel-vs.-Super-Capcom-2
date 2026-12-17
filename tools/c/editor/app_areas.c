/* app_areas: the list of the editor's rule tables and of the source files they are saved to (app_areas.h says what each
 * column is). The adapters give the library's typed functions one signature each: the vector tables share their
 * shape, the PDS table is a struct and the gauge table an IntVec. The equality functions are the ones app_undo.c used
 * to keep: the editor decides with them whether a table is edited (app_recompute_dirty), what an undo step writes and
 * which steps take an outside change. */
#include "app_areas.h"

#include <stddef.h>
#include <string.h>

const AppSrcFile app_src_files[APP_SRC_COUNT] = {
    [APP_SRC_ACT] = {"src/pl_act.c", "src\\pl_act.c"},
    [APP_SRC_BOUNCE] = {"src/pl_bounce.c", "src\\pl_bounce.c"},
    [APP_SRC_COM] = {"src/pl_com.c", "src\\pl_com.c"},
    [APP_SRC_PDS] = {"src/pl_pds.c", "src\\pl_pds.c"},
};

static bool same_text(const char *a, const char *b)
{
    return a == b || (a && b && !strcmp(a, b));
}

static bool same_bytes(const void *a, size_t na, const void *b, size_t nb)
{
    return na == nb && (!na || !memcmp(a, b, na));
}

/* ---- the equality of each table ---- */

static bool bounce_equal(const void *pa, const void *pb)
{
    const BounceVec *a = pa, *b = pb;
    if (a->n != b->n) return false;
    /* Compare per-key rule order, ignoring reorderings between independent keys. */
    for (size_t i = 0; i < a->n; i++) {
        const BounceRule *x = &a->v[i];
        size_t ordinal = 0, j = 0;
        for (size_t k = 0; k < i; k++)
            if (a->v[k].pl_type == x->pl_type && a->v[k].atck_no == x->atck_no) ordinal++;
        for (; j < b->n; j++)
            if (b->v[j].pl_type == x->pl_type && b->v[j].atck_no == x->atck_no && !ordinal--) break;
        if (j == b->n) return false;
        const BounceRule *y = &b->v[j];
        if (x->need_air != y->need_air || x->prop != y->prop || x->no_fly_screen != y->no_fly_screen ||
            x->height != y->height || !same_text(x->comment, y->comment)) return false;
        for (int s = 0; s < 4; s++) { /* air_hit_rules' two versions, then ground_hit_rules' */
            const BounceAir *p = s < 2 ? &x->air[s] : &x->ground[s - 2], *q = s < 2 ? &y->air[s] : &y->ground[s - 2];
            if (!p->on != !q->on) return false;
            if (!p->on) continue;
            if (p->down != q->down || !p->launch != !q->launch) return false;
            if (p->launch && (p->vector != q->vector || p->power != q->power)) return false;
        }
    }
    return true;
}

static bool cancel_equal(const void *pa, const void *pb)
{
    const CancelVec *a = pa, *b = pb;
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const CancelRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->act_kind != y->act_kind || x->move_id != y->move_id ||
            x->flags != y->flags || x->vers != y->vers || !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

static bool rbeat_equal(const void *pa, const void *pb)
{
    const RbeatVec *a = pa, *b = pb;
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const RbeatRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->pct != y->pct || !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

static bool chain_off_equal(const void *pa, const void *pb)
{
    const ChainOffVec *a = pa, *b = pb;
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (a->v[i].pl_type != b->v[i].pl_type || !same_text(a->v[i].comment, b->v[i].comment)) return false;
    return true;
}

static bool from_equal(const void *pa, const void *pb)
{
    const NmlFromVec *a = pa, *b = pb;
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const NmlFromRule *x = &a->v[i], *y = &b->v[i];
        if (x->pl_type != y->pl_type || x->tgt != y->tgt || x->dirs != y->dirs || x->src != y->src ||
            !same_text(x->comment, y->comment)) return false;
    }
    return true;
}

static bool pds_equal(const void *a, const void *b)
{
    return c_data_pds_equal(a, b);
}

static bool gauge_equal(const void *pa, const void *pb)
{
    const IntVec *a = pa, *b = pb;
    return same_bytes(a->v, a->n * sizeof(int64_t), b->v, b->n * sizeof(int64_t));
}

/* ---- the adapters: parse, copy, free and save behind one signature each ---- */

/* the tables that are a vector of rows: Type, its parse, copy, free and save */
#define VEC_ADAPTERS(name, Type, parse_fn, copy_fn, free_fn, save_fn)                                                  \
    static void name##_parse(const char *root, void *table)                                                            \
    {                                                                                                                  \
        parse_fn(root, table);                                                                                         \
    }                                                                                                                  \
    static void name##_copy(void *to, const void *from)                                                                \
    {                                                                                                                  \
        const Type *f = from;                                                                                          \
        *(Type *)to = copy_fn(f->v, f->n);                                                                             \
    }                                                                                                                  \
    static void name##_free(void *table)                                                                               \
    {                                                                                                                  \
        free_fn(table);                                                                                                \
    }                                                                                                                  \
    static bool name##_save(const char *root, const void *table)                                                       \
    {                                                                                                                  \
        const Type *t = table;                                                                                         \
        return save_fn(root, t->v, t->n);                                                                              \
    }

VEC_ADAPTERS(bounce, BounceVec, c_data_parse_bounce_rules, c_data_bounce_rules_copy, c_data_bounce_rules_free,
             c_data_save_bounce_rules)
VEC_ADAPTERS(cancel, CancelVec, c_data_parse_cancel_rules, c_data_cancel_rules_copy, c_data_cancel_rules_free,
             c_data_save_cancel_rules)
VEC_ADAPTERS(rbeat, RbeatVec, c_data_parse_rbeat_rules, c_data_rbeat_rules_copy, c_data_rbeat_rules_free,
             c_data_save_rbeat_rules)
VEC_ADAPTERS(chain_off, ChainOffVec, c_data_parse_chain_off_rules, c_data_chain_off_rules_copy,
             c_data_chain_off_rules_free, c_data_save_chain_off_rules)
VEC_ADAPTERS(from, NmlFromVec, c_data_parse_nml_from_rules, c_data_nml_from_rules_copy, c_data_nml_from_rules_free,
             c_data_save_nml_from_rules)

static void pds_parse(const char *root, void *table)
{
    c_data_parse_pds(root, table);
}

static void pds_copy(void *to, const void *from)
{
    *(PdsData *)to = c_data_pds_copy(from);
}

static void pds_free(void *table)
{
    c_data_pds_free(table);
}

static bool pds_save(const char *root, const void *table)
{
    return c_data_save_pds(root, table);
}

static void gauge_parse(const char *root, void *table)
{
    (void)c_data_parse_atck_gauge_tbl(root, table);
}

static void gauge_copy(void *to, const void *from)
{
    const IntVec *f = from;
    *(IntVec *)to = c_data_intvec_copy(f->v, f->n);
}

static void gauge_free(void *table)
{
    VEC_FREE((IntVec *)table);
}

static bool gauge_save(const char *root, const void *table)
{
    const IntVec *t = table;
    return c_data_save_atck_gauge_tbl(root, t->v, t->n);
}

/* ---- the list ---- */

#define AREA_ROW(id, area_name, draft_key, src, change_kind, Type, field, flag, fn)                                    \
    [id] = {area_name,                                                                                                 \
            draft_key,                                                                                                 \
            src,                                                                                                       \
            change_kind,                                                                                               \
            offsetof(App, field),                                                                                      \
            offsetof(App, flag),                                                                                       \
            offsetof(AppTableSet, field),                                                                              \
            sizeof(Type),                                                                                              \
            fn##_parse,                                                                                                \
            fn##_copy,                                                                                                 \
            fn##_free,                                                                                                 \
            fn##_equal,                                                                                                \
            fn##_save}

const AppArea app_areas[APP_AREA_COUNT] = {
    AREA_ROW(APP_AREA_BOUNCE, "bounces", "bounce", APP_SRC_BOUNCE, APP_CH_BOUNCE, BounceVec, bounce_rules, bounce_dirty,
             bounce),
    AREA_ROW(APP_AREA_CANCEL, "cancels", "cancel", APP_SRC_COM, APP_CH_CANCEL, CancelVec, cancel_rules, cancel_dirty,
             cancel),
    AREA_ROW(APP_AREA_RBEAT, "reverse beat", "rbeat", APP_SRC_COM, APP_CH_RBEAT, RbeatVec, rbeat_rules, rbeat_dirty,
             rbeat),
    AREA_ROW(APP_AREA_CHAINS, "chains", "chain", APP_SRC_COM, APP_CH_CHAINS, ChainOffVec, chain_off_rules, chain_dirty,
             chain_off),
    AREA_ROW(APP_AREA_FROM, "from limits", "from", APP_SRC_COM, APP_CH_FROM, NmlFromVec, from_rules, from_dirty, from),
    AREA_ROW(APP_AREA_PDS, "PDS", "pds", APP_SRC_PDS, APP_CH_PDS, PdsData, pds_data, pds_dirty, pds),
    AREA_ROW(APP_AREA_GAUGE, "gauge", "gauge", APP_SRC_ACT, APP_CH_GAUGE, IntVec, atck_gauge_tbl, normal_whiff_dirty,
             gauge),
};

/* The table and flag columns name the App's fields: a row whose field has another type than the set's would copy the
 * wrong number of bytes. */
#define AREA_TYPES(Type, field)                                                                                        \
    _Static_assert(sizeof(((App *)0)->field) == sizeof(Type) && sizeof(((AppTableSet *)0)->field) == sizeof(Type),     \
                   #field ": the App's and the set's field are not the row's type");
AREA_TYPES(BounceVec, bounce_rules)
AREA_TYPES(CancelVec, cancel_rules)
AREA_TYPES(RbeatVec, rbeat_rules)
AREA_TYPES(ChainOffVec, chain_off_rules)
AREA_TYPES(NmlFromVec, from_rules)
AREA_TYPES(PdsData, pds_data)
AREA_TYPES(IntVec, atck_gauge_tbl)
#undef AREA_TYPES

/* ---- what is walked ---- */

bool app_areas_file_dirty(const App *app, AppSrcId file)
{
    for (int i = 0; i < APP_AREA_COUNT; i++)
        if (app_areas[i].file == file && app_area_dirty(app, &app_areas[i])) return true;
    return false;
}

int app_src_file_of(const char *rel)
{
    for (int f = 0; f < APP_SRC_COUNT; f++)
        if (app_same_path(rel, app_src_files[f].slash)) return f;
    return -1;
}

int app_areas_write(const App *app, const char *root, int first, int last, bool *wrote)
{
    if (wrote) *wrote = false;
    for (int i = first; i <= last && i < APP_AREA_COUNT; i++) {
        const AppArea *a = &app_areas[i];
        if (!app_area_dirty(app, a)) continue;
        if (!a->save(root, app_area_table_ro(app, a))) return i;
        if (wrote) *wrote = true;
    }
    return -1;
}

void app_areas_parse(App *app, const char *root)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) app_areas[i].parse(root, app_area_table(app, &app_areas[i]));
}

void app_areas_free(App *app)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) app_areas[i].free(app_area_table(app, &app_areas[i]));
}

void app_tables_capture(AppTableSet *set, const App *app)
{
    for (int i = 0; i < APP_AREA_COUNT; i++)
        app_areas[i].copy(app_set_table(set, &app_areas[i]), app_area_table_ro(app, &app_areas[i]));
}

void app_tables_restore(App *app, const AppTableSet *set)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) {
        const AppArea *a = &app_areas[i];
        int64_t copy[sizeof(AppTableSet) / sizeof(int64_t) + 1]; /* made before the old table goes */
        a->copy(copy, app_set_table_ro(set, a));
        a->free(app_area_table(app, a));
        memcpy(app_area_table(app, a), copy, a->size);
    }
}

void app_tables_parse(AppTableSet *set, const char *root)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) app_areas[i].parse(root, app_set_table(set, &app_areas[i]));
}

void app_tables_free(AppTableSet *set)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) app_areas[i].free(app_set_table(set, &app_areas[i]));
}

void app_tables_detach(AppTableSet *set, App *app)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) {
        const AppArea *a = &app_areas[i];
        memcpy(app_set_table(set, a), app_area_table(app, a), a->size);
        memset(app_area_table(app, a), 0, a->size);
    }
}

void app_tables_attach(App *app, AppTableSet *set)
{
    for (int i = 0; i < APP_AREA_COUNT; i++) {
        const AppArea *a = &app_areas[i];
        memcpy(app_area_table(app, a), app_set_table(set, a), a->size);
        memset(app_set_table(set, a), 0, a->size);
    }
}

bool app_tables_file_differs(const AppTableSet *a, const AppTableSet *b, AppSrcId file)
{
    for (int i = 0; i < APP_AREA_COUNT; i++)
        if (app_areas[i].file == file && !app_areas[i].equal(app_set_table_ro(a, &app_areas[i]), app_set_table_ro(b, &app_areas[i])))
            return true;
    return false;
}
