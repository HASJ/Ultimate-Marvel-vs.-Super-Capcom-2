/* The cases of tools/test_movelists.py that replace a reader with mock.patch and run it on made-up input, as the
 * suite pages_movelists5.
 *
 * Each case names its Python class and method; the expected values are the Python tests'. Where the Python patches a
 * reader, the C sets that reader's test override (gen_build_set_spawn_flag_override,
 * move_catalog_set_ck_level_map_override) to a function that returns what the mock returns, and restores NULL
 * afterwards. CHECK does not return early, so the restore always runs. The caches of the readers are cleared before and
 * after each override, so no result built with one is kept, and none built without one is reused.
 *
 * No page is built here. The Python cases that switch a reader off on a real page only to show which reader a value
 * comes from (StartRoutineRowTests, StanceHitRowTests, ShotAnimationRowTests and AssistStanceRowTests, each
 * test_without_the_reader(s)_..._as_before) are not ported. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "calc_core.h"
#include "code_timing.h"
#include "frame_data.h"
#include "frame_data_cmd.h"
#include "gen_build.h"
#include "gen_build_timing.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "rearm.h"
#include "test.h"
#include "util.h"

void suite_pages_movelists5(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

static void clear_caches(void)
{
    gen_build_timing_clear_caches();
    move_catalog_src_cache_clear();
    frame_data_cmd_caches_clear();
    frame_data_clear_source_caches();
    rearm_src_cache_clear();
    code_timing_reader_caches_clear();
}

static PyJson *jloads(const char *s)
{
    PyJson *v = pyjson_loads(s, strlen(s), NULL);
    CHECK(v != NULL);
    return v;
}

static McCatalog *catalog(int cid, const PyJson *overrides)
{
    char *ov_dir = move_catalog_override_dir(test_root());
    char *err = NULL;
    McCatalog *cat = move_catalog_build_catalog(test_root(), cid, NULL, true, overrides, ov_dir, &err);
    if (!cat) fprintf(stderr, "pages_movelists5: build_catalog %02x: %s\n", (unsigned)cid, err ? err : "");
    CHECK(cat != NULL);
    free(err);
    free(ov_dir);
    return cat;
}

static const McMove *by_key(const McCatalog *cat, const char *key)
{
    const McMove *m = cat ? move_catalog_catalog_move_by_key(cat, key) : NULL;
    if (!m) fprintf(stderr, "pages_movelists5: no move %s\n", key);
    CHECK(m != NULL);
    return m;
}

/* ---- SpawnFlagValueTests and SpawnFlagMaskHintTests: mock.patch.object(gm.code_timing, "spawn_flag") ---- */

static struct {
    const char *kind;
    int64_t mask;
    bool has_value;
    int64_t value;
} spawn_mock;

/* return_value=ct.SpawnFlag(kind, mask, False, 1, "kikou_move"[, value]): a new flag at each call, which the caller
 * frees */
static CtStatus mock_spawn_flag(const StrMap *funcs, const char *setter, const StrMap *tables, const StrMap *consts,
                                CtSpawnFlag **out)
{
    (void)funcs, (void)setter, (void)tables, (void)consts;
    CtSpawnFlag *f = calloc(1, sizeof *f);
    if (!f) util_die("out of memory");
    f->kind = spawn_mock.kind;
    f->mask = spawn_mock.mask;
    f->late = false;
    f->line = 1;
    f->func = util_xstrdup("kikou_move");
    f->has_value = spawn_mock.has_value;
    f->value = spawn_mock.value;
    *out = f;
    return CT_OK;
}

static void test_spawn_flags(void)
{
    FdPlDatCharData data;
    char *ferr = NULL;
    if (frame_data_load_char_binary(test_root(), 0x1B, NULL, &data, &ferr) != FD_OK) {
        free(ferr);
        CHECK(false);
        return;
    }
    const GenState states[] = {{21, 0, false}};
    /* s_pl1b.c: kikou_move tests a rival bit before the shot */
    PyJson *routines = jloads("{\"21:0\": [\"kikou_init\", \"kikou_move\"]}");
    GenSpawnHint sh;
    char *err = NULL;

    /* SpawnFlagValueTests.test_a_flag_compared_with_a_value_reaches_the_hint */
    clear_caches();
    CHECK(gen_build_spawn_hint_for(&data, states, N_OF(states), routines, NULL, &sh, &err));
    CHECK(sh.hint.flagged);
    gen_build_spawn_hint_free(&sh);
    free(err);
    err = NULL;
    /* as for "if( pl_w->cg_type == 3 )" */
    spawn_mock.kind = "type", spawn_mock.mask = 0, spawn_mock.has_value = true, spawn_mock.value = 3;
    clear_caches();
    gen_build_set_spawn_flag_override(mock_spawn_flag);
    bool ok = gen_build_spawn_hint_for(&data, states, N_OF(states), routines, NULL, &sh, &err);
    gen_build_set_spawn_flag_override(NULL);
    clear_caches();
    CHECK(ok);
    if (ok) {
        CHECK(sh.hint.flagged);
        CHECK_STR_EQ(sh.hint.flag_field ? sh.hint.flag_field : "", "type");
        CHECK(sh.hint.has_flag_value);
        CHECK_INT_EQ(sh.hint.flag_value, 3);
        gen_build_spawn_hint_free(&sh);
    }
    free(err);

    /* SpawnFlagMaskHintTests.test_the_mask_of_a_type_flag_reaches_the_hint */
    static const struct {
        const char *kind;
        int64_t mask, want_type_mask, want_rival;
    } masks[] = {{"type", 0x10, 0x10, 0}, {"type", 0, 0, 0}, {"rival", 0x0100, 0, 0x0100}};
    for (size_t i = 0; i < N_OF(masks); i++) {
        err = NULL;
        spawn_mock.kind = masks[i].kind, spawn_mock.mask = masks[i].mask, spawn_mock.has_value = false;
        spawn_mock.value = 0;
        clear_caches();
        gen_build_set_spawn_flag_override(mock_spawn_flag);
        ok = gen_build_spawn_hint_for(&data, states, N_OF(states), routines, NULL, &sh, &err);
        gen_build_set_spawn_flag_override(NULL);
        clear_caches();
        CHECK(ok);
        if (ok) {
            CHECK(sh.hint.flagged);
            CHECK_INT_EQ(sh.hint.type_mask, masks[i].want_type_mask);
            CHECK_INT_EQ(sh.hint.rival, masks[i].want_rival);
            gen_build_spawn_hint_free(&sh);
        }
        free(err);
    }
    pyjson_free(routines);
    frame_data_free(&data);
}

/* ---- CatalogHitRowsTests.test_a_command_check_that_cannot_be_read_leaves_the_table_unread ---- */

/* mock.patch.object(mc, "_ck_level_map", return_value=None) */
static bool mock_ck_level_map(const McSrc *src, const McDefs *defs, const char *ck_name, McLevelMap *out,
                              const char **err)
{
    (void)src, (void)defs, (void)ck_name, (void)err;
    memset(out, 0, sizeof *out);
    out->is_none = true;
    return true;
}

static void test_unread_command_check(void)
{
    clear_caches();
    move_catalog_set_ck_level_map_override(mock_ck_level_map);
    McCatalog *cat = catalog(0x30, NULL);
    move_catalog_set_ck_level_map_override(NULL);
    clear_caches();
    const McMove *coil = by_key(cat, "sp_coil"), *jcoil = by_key(cat, "sp_jcoil");
    int64_t hit = -1;
    CHECK(coil && !move_catalog_move_primary_hit(coil, "LP", MC_NONE, &hit));
    CHECK(jcoil && !move_catalog_move_primary_hit(jcoil, "LK", MC_NONE, &hit));
    move_catalog_catalog_free(cat);
}

void suite_pages_movelists5(void)
{
    calc_root_set(test_root());
    gen_build_set_src_root(test_root());
    gen_build_set_routine_run(true);

    test_spawn_flags();
    test_unread_command_check();
    clear_caches();
}
