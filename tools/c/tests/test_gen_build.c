#include "gen_build.h"
#include "gen_build_timing.h"
#include "test.h"

#include <string.h>

typedef struct {
    const char *command, *version;
    bool hyper;
    const char *display, *measure;
} InputCase;

typedef struct {
    int char_id;
    const char *slot, *prop, *absent;
} AssistCase;

typedef struct {
    int char_id;
    const char *include[6], *exclude;
} PageTextCase;

typedef struct {
    int char_id;
    const char *ids[3];
} MissingRowCase;

#include "gen_build_cases.inc"

static void test_inputs(void)
{
    for (size_t i = 0; i < sizeof inputs / sizeof *inputs; i++) {
        const InputCase *c = &inputs[i];
        GenBuildInput got = gen_build_input_for(c->command, c->version, c->hyper);
        if (c->display) CHECK_STR_EQ(got.display, c->display);
        if (c->measure) CHECK_STR_EQ(got.measure, c->measure);
        free(got.display);
        free(got.measure);
    }
    char *setup = gen_build_setup_for("[4]6+P", false, false, "close", false);
    CHECK_STR_EQ(setup, "close,charge_back:50");
    free(setup);
    setup = gen_build_setup_for("[2]8+K", false, true, "close", false);
    CHECK_STR_EQ(setup, "close,charge_down:50,gauge:3");
    free(setup);
    setup = gen_build_setup_for("", true, false, "close", false);
    CHECK_STR_EQ(setup, "close,air:12");
    free(setup);
}

static const GenRow *find_row(const GenCharPage *page, const char *id)
{
    for (size_t i = 0; i < page->rows.n; i++) {
        if (!strcmp(page->rows.v[i].move_id, id)) return &page->rows.v[i];
    }
    return NULL;
}

static const GenAssistRow *find_assist(const GenCharPage *page, const char *slot)
{
    for (size_t i = 0; i < page->assists.n; i++) {
        if (!strcmp(page->assists.v[i].slot, slot)) return &page->assists.v[i];
    }
    return NULL;
}

static bool has_prop(const StrList *props, const char *expected)
{
    for (size_t i = 0; i < props->n; i++) if (!strcmp(props->v[i], expected)) return true;
    return false;
}

static bool load_page(const GenBuildOptions *options, int id, const FdPlDatCharData *data, const McCatalog *catalog,
                      GenCharPage *page)
{
    char *error = NULL;
    bool ok = gen_build_page(options, id, data, catalog, NULL, page, &error);
    if (!ok && error) CHECK_STR_EQ(error, "");
    CHECK(ok);
    free(error);
    return ok;
}

static void check_sakura_row(const GenCharPage *page, const char *id, const char *name, const char *input,
                             const char *form, const char *setup_part)
{
    const GenRow *row = find_row(page, id);
    CHECK(row != NULL);
    if (!row) return;
    if (name) CHECK_STR_EQ(row->name, name);
    if (input) CHECK_STR_EQ(row->input, input);
    if (form) CHECK_STR_EQ(row->form ? row->form : "", form);
    if (setup_part) CHECK(strstr(row->setup, setup_part) != NULL);
}

static void check_sakura_order(const GenCharPage *page)
{
    size_t rank_special = 0, rank_hyper = 0;
    bool shared_hyper = false;
    StrMap ids, names;
    smap_init(&ids);
    smap_init(&names);
    size_t long_names = 0;
    for (size_t i = 0; i < page->rows.n; i++) {
        const GenRow *row = &page->rows.v[i];
        CHECK(!smap_get(&ids, row->move_id, NULL));
        smap_set(&ids, row->move_id, smap_val_i(1));
        StrBuf key;
        sb_init(&key);
        sb_printf(&key, "%s\t%s", row->sec, row->name);
        CHECK(!smap_get(&names, key.s, NULL));
        smap_set(&names, key.s, smap_val_i(1));
        sb_free(&key);
        size_t rank = !row->form ? 0 : !strcmp(row->form, "normal") ? 1 : 2;
        if (!strcmp(row->sec, "SPEC")) {
            CHECK(rank >= rank_special);
            rank_special = rank;
        }
        if (!strcmp(row->sec, "HYPER")) {
            CHECK(rank >= rank_hyper);
            rank_hyper = rank;
            shared_hyper |= rank == 0;
        }
        CHECK(!util_startswith(row->setup, "form:"));
        CHECK_INT_EQ(util_endswith(row->setup, ",form:dark"), rank == 2 && strcmp(row->setup, "skip"));
        if (gen_page_text_width(row->name) > 22) {
            CHECK(!strcmp(row->name, "Dark Air Shououken (LP)") || !strcmp(row->name, "Dark Air Shououken (HP)"));
            long_names++;
        }
    }
    CHECK(shared_hyper);
    CHECK_INT_EQ(long_names, 2);
    smap_free(&ids);
    smap_free(&names);
}

static void test_sakura(const GenBuildOptions *options)
{
    CharSourceData source = {0};
    char *error = NULL;
    bool loaded = c_data_load_character(options->root, 0x22, &source, &error);
    CHECK(loaded);
    free(error);
    if (!loaded) return;
    FdPlDatCharData data;
    frame_data_from_char_data(0x22, &source, &data);
    c_data_free(&source);

    char *override_dir = move_catalog_override_dir(options->root);
    error = NULL;
    McCatalog *catalog = move_catalog_build_catalog(options->root, 0x22, NULL, true, NULL, override_dir, &error);
    CHECK(catalog != NULL);
    free(error);
    free(override_dir);
    if (catalog) {
        const McMove *move = move_catalog_catalog_move_by_key(catalog, "sp_hadou");
        CHECK(move && move->sp_types.n);
        if (move && move->sp_types.n) {
            int64_t first = move->sp_types.v[0];
            for (size_t i = 1; i < move->sp_types.n; i++) if (move->sp_types.v[i] < first) first = move->sp_types.v[i];
            const McMove *assist = move_catalog_catalog_move_for_sp(catalog, true, first);
            CHECK(assist && !strcmp(assist->key, "sp_hadou"));
        }
        CHECK(!move_catalog_catalog_move_for_sp(catalog, false, 0));
        GenCharPage page;
        if (load_page(options, 0x22, &data, catalog, &page)) {
            for (size_t i = 0; i < sizeof sakura_ids / sizeof *sakura_ids; i++) CHECK(find_row(&page, sakura_ids[i]));
            check_sakura_row(&page, "sp_hadou:LP", "Hadouken (LP)", NULL, "normal", NULL);
            check_sakura_row(&page, "sp_hadou@dark:LP", "Dark Hadouken (LP)", NULL, "dark", NULL);
            check_sakura_row(&page, "sp_dshinkuu:*", NULL, NULL, "dark", "gauge:3");
            const GenRow *shunpu = find_row(&page, "sp_shunpu:LK");
            const GenRow *normal = find_row(&page, "norm_5lp");
            const GenRow *shinkuu = find_row(&page, "sp_dshinkuu:*");
            CHECK(shunpu && !shunpu->form);
            CHECK(normal && !normal->form);
            CHECK(shinkuu && !strstr(shinkuu->name, "Dark Dark") && util_endswith(shinkuu->setup, ",form:dark"));
            check_sakura_row(&page, "sp_shouou:LP", NULL, "236+LP", NULL, NULL);
            check_sakura_row(&page, "sp_shouou@dark:LP", NULL, "623+LP", NULL, NULL);
            check_sakura_row(&page, "sp_midare:*", NULL, "236+PP", NULL, NULL);
            check_sakura_row(&page, "sp_midare@dark:*", "Dark Midare Zakura", "236+KK", NULL, NULL);
            check_sakura_row(&page, "sp_jhadou:LP", NULL, "air 214+LP", NULL, "air:12");
            check_sakura_row(&page, "sp_jhadou@dark:LP", NULL, NULL, NULL, "air:12");
            const GenRow *skip = find_row(&page, "sp_jshouou:LP");
            const GenRow *dark_skip = find_row(&page, "sp_jshouou@dark:HP");
            CHECK(skip && !strcmp(skip->setup, "skip"));
            CHECK(dark_skip && !strcmp(dark_skip->setup, "skip"));
            check_sakura_row(&page, "sp_ashura_f:LP", "Ashura Senkuu F (PP)", "623+PP", NULL, NULL);
            const GenRow *ashura_p = find_row(&page, "sp_ashura_f:LP");
            const GenRow *ashura_k = find_row(&page, "sp_ashura_f:LK");
            CHECK(ashura_p && !strcmp(ashura_p->measure_input, "623+PP"));
            CHECK(ashura_k && !strcmp(ashura_k->measure_input, "623+KK"));
            CHECK(!find_row(&page, "sp_ashura_f:HP"));
            check_sakura_order(&page);
            gen_page_free(&page);
        }
        move_catalog_catalog_free(catalog);
    }
    frame_data_free(&data);
}

static void test_assists(const GenBuildOptions *options)
{
    for (size_t i = 0; i < sizeof assists / sizeof *assists;) {
        int id = assists[i].char_id;
        GenCharPage page;
        bool ok = load_page(options, id, NULL, NULL, &page);
        do {
            const AssistCase *c = &assists[i++];
            if (!ok) continue;
            const GenAssistRow *a = find_assist(&page, c->slot);
            CHECK(a != NULL);
            if (!a) continue;
            CHECK(has_prop(&a->props, c->prop));
            if (c->absent) CHECK(!has_prop(&a->props, c->absent));
            if (id == 0x0c && !strcmp(c->slot, "beta")) CHECK(a->air.present && !a->air.value);
        } while (i < sizeof assists / sizeof *assists && assists[i].char_id == id);
        if (ok) gen_page_free(&page);
    }
}

static void test_followup_jobs(const GenBuildOptions *options)
{
    GenCharPage page;
    if (load_page(options, 0x05, NULL, NULL, &page)) {
        const GenRow *lp = find_row(&page, "sp_kabe:LP");
        CHECK(lp && !strcmp(lp->st, "-") && !strcmp(lp->act, "-"));
        CHECK(lp && has_prop(&lp->props, "Stance") && has_prop(&lp->props, "Dur:300F"));
        CHECK(lp && util_endswith(lp->setup, "left,non_attack"));
        const GenRow *parent = find_row(&page, "sp_kabe:HP");
        CHECK(parent != NULL);
        if (parent) {
            size_t first = (size_t)(parent - page.rows.v) + 1;
            size_t count = sizeof wall_children / sizeof *wall_children;
            CHECK(first + count <= page.rows.n);
            for (size_t i = 0; i < count && first + i < page.rows.n; i++) {
                const GenRow *row = &page.rows.v[first + i];
                CHECK(row->child);
                CHECK_STR_EQ(row->name, wall_children[i]);
                if (!strcmp(row->move_id, "sp_kabe>wall_climb")) {
                    CHECK_STR_EQ(row->setup, "skip");
                } else {
                    CHECK(strstr(row->setup, "left,pre:214+LP|wait_act") != NULL);
                }
                if (!strcmp(row->move_id, "sp_kabe>wall_dash")) {
                    CHECK(has_prop(&row->props, "Dur:240F"));
                    CHECK(util_endswith(row->setup, "non_attack"));
                }
                if (!i) CHECK_STR_EQ(row->input, "[Wall] P");
            }
        }
        gen_page_free(&page);
    }
    if (load_page(options, 0x2f, NULL, NULL, &page)) {
        const GenRow *row = find_row(&page, "sp_dash:*");
        CHECK(row != NULL);
        if (row) {
            CHECK_STR_EQ(row->setup, "close,pre:623+LP;6|0");
            CHECK_STR_EQ(row->measure_input, "6+LP");
            CHECK_STR_EQ(row->input, "6,6+P");
            CHECK(!find_row(&page, "cmd_214_pp"));
            const GenRow *toki = find_row(&page, "sp_elem_k:*");
            CHECK(toki && !strcmp(toki->input, "214+KK/PP") && has_prop(&toki->props, "Dur:1152F"));
        }
        gen_page_free(&page);
    }
}


static void test_command_pages(const GenBuildOptions *options)
{
    for (size_t i = 0; i < sizeof command_pages / sizeof *command_pages; i++) {
        const PageTextCase *test = &command_pages[i];
        GenCharPage page;
        if (!load_page(options, test->char_id, NULL, NULL, &page)) continue;
        char *text = gen_render_txt(&page);
        for (size_t j = 0; test->include[j]; j++) CHECK(strstr(text, test->include[j]));
        if (test->exclude) CHECK(!strstr(text, test->exclude));
        for (size_t j = 0; j < page.rows.n; j++) {
            const GenRow *row = &page.rows.v[j];
            if (util_startswith(row->move_id, "combo_") || util_startswith(row->move_id, "throw_"))
                CHECK_STR_EQ(row->setup, "skip");
        }
        if (test->char_id == 0x01) {
            const GenRow *lariat = find_row(&page, "sp_lariat@mecha:*");
            const GenRow *quick = find_row(&page, "sp_qlariat@mecha:*");
            /* the mecha rows enter the form by their own pre: token; form:mecha is no token of the harness (training_measure_fmt.h) */
            CHECK(lariat && strstr(lariat->setup, "pre:421+LK|wait_act") && !strstr(lariat->setup, "form:"));
            CHECK(quick && strstr(quick->setup, "pre:421+LK|wait_act") && !strstr(quick->setup, "form:"));
        } else if (test->char_id == 0x2e) {
            const GenRow *air = find_row(&page, "cmd_j_8hp");
            CHECK(air && !strcmp(air->measure_input, "j.8HP") && !strcmp(air->setup, "close,air:12"));
        }
        free(text);
        gen_page_free(&page);
    }
}

static void test_omitted_commands(const GenBuildOptions *options)
{
    for (size_t i = 0; i < sizeof unread / sizeof *unread; i++) {
        const MissingRowCase *test = &unread[i];
        GenCharPage page;
        if (!load_page(options, test->char_id, NULL, NULL, &page)) continue;
        CHECK(page.rows.n > 0);
        for (size_t j = 0; test->ids[j]; j++) CHECK(!find_row(&page, test->ids[j]));
        gen_page_free(&page);
    }
}

static void test_malformed_timer(const GenBuildOptions *options)
{
    char *dir = move_catalog_override_dir(options->root);
    PyJson *over = move_catalog_load_overrides(dir, 0x36);
    free(dir);
    PyJson *moves = pyjson_obj_get(over, "moves");
    PyJson *reality = moves ? pyjson_obj_get(moves, "sp_reality") : NULL;
    PyJson *measure = reality ? pyjson_obj_get(reality, "measure") : NULL;
    PyJson *version = measure ? pyjson_obj_get(measure, "*") : NULL;
    PyJson *timer = version ? pyjson_obj_get(version, "busy_timer") : NULL;
    CHECK(timer != NULL);
    if (timer) {
        pyjson_obj_set(timer, "from", pyjson_new_null());
        GenCharPage page;
        char *error = NULL;
        bool ok = gen_build_page(options, 0x36, NULL, NULL, over, &page, &error);
        CHECK(!ok);
        CHECK(error && strstr(error, "char_36.json") && strstr(error, "sp_reality"));
        if (ok) gen_page_free(&page);
        free(error);
    }
    pyjson_free(over);
}


static void test_shot_hit_override(const GenBuildOptions *options)
{
    static const char *const malformed[] = {
        "{\"no\":48}", "{\"source\":\"shl00_00.c:20\"}",
        "{\"no\":49,\"source\":\"shl00_00.c:20\"}",
    };
    char *dir = move_catalog_override_dir(options->root);
    PyJson *over = move_catalog_load_overrides(dir, 0);
    free(dir);
    for (size_t i = 0; i < sizeof malformed / sizeof *malformed; i++) {
        PyJson *assists_override = pyjson_new_object(), *beta = pyjson_new_object();
        PyJson *bad = pyjson_loads(malformed[i], strlen(malformed[i]), NULL);
        pyjson_obj_set(beta, "shot_hit", bad);
        pyjson_obj_set(assists_override, "beta", beta);
        pyjson_obj_set(over, "assists", assists_override);
        GenCharPage page;
        char *error = NULL;
        bool ok = gen_build_page(options, 0, NULL, NULL, over, &page, &error);
        CHECK(!ok);
        CHECK(error && strstr(error, "shot_hit") && strstr(error, "beta"));
        if (ok) gen_page_free(&page);
        free(error);
    }
    pyjson_free(over);
}

/* The outcome the data gives against an opponent in the air (gen_build_air_outcomes): a push-back launches, a bounce
 * that needs an airborne opponent ends in a knockdown, and the knockdown of air_hit_rules is the version's own. */
static void test_air_outcomes(const GenBuildOptions *options)
{
    static const struct { int id; const char *move, *want; } cases[] = {
        {0x1e, "sp_kuujin:LK", "HKD"},   /* air_hit_rules: the light dive is a hard knockdown, the heavy one is not */
        {0x1e, "sp_kuujin:HK", "Launch"},
        {0x1e, "norm_5lp", "Launch"},    /* reaction 0 on the air stance: dm_buttobi */
        {0x03, "norm_5hk", "KD"},        /* a wall bounce only an airborne opponent takes */
    };
    GenCharPage page = {0};
    int loaded = -1;
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        if (loaded != cases[i].id) {
            char *error = NULL;
            if (loaded >= 0) gen_page_free(&page);
            loaded = -1;
            if (!load_page(options, cases[i].id, NULL, NULL, &page)) continue;
            loaded = cases[i].id;
            CHECK(gen_build_air_outcomes(options, &page, &error));
            CHECK(gen_build_down_outcomes(options, &page, &error));
            free(error);
        }
        const char *got = "(no such row)";
        for (size_t j = 0; j < page.rows.n; j++)
            if (!strcmp(page.rows.v[j].move_id, cases[i].move)) got = page.rows.v[j].air ? page.rows.v[j].air : "(none)";
        CHECK_STR_EQ(got, cases[i].want);
        /* lying down every one of these is the hit on a lying fighter (dm_air) */
        for (size_t j = 0; j < page.rows.n; j++)
            if (!strcmp(page.rows.v[j].move_id, cases[i].move)) CHECK_STR_EQ(page.rows.v[j].down ? page.rows.v[j].down : "(none)", "OTG");
    }

    if (loaded >= 0) gen_page_free(&page);
}

/* A row of ground_hit_rules for one version of a move: that version's row reads the knockdown on hit and in its
 * properties, and the other version's row reads the hit row's own reaction. Ryu's Shoryuken launches (a reaction that
 * ends lying down); the rule is put on the hit row each version's row names. */
static void test_ground_rule_by_version(const GenBuildOptions *options)
{
    GenCharPage page;
    if (!load_page(options, 0, NULL, NULL, &page)) return;
    const GenRow *lp = find_row(&page, "sp_shouryu:LP"), *hp = find_row(&page, "sp_shouryu:HP");
    CHECK(lp && hp && lp->atck_no.present && hp->atck_no.present);
    if (!lp || !hp || !lp->atck_no.present || !hp->atck_no.present) {
        gen_page_free(&page);
        return;
    }
    CHECK_STR_EQ(lp->hit, "Launch");
    CHECK_STR_EQ(hp->hit, "Launch");
    int64_t rows[2] = {lp->atck_no.value, hp->atck_no.value};
    gen_page_free(&page);

    for (int heavy = 0; heavy < 2; heavy++) {
        BounceVec with = c_data_bounce_rules_copy(options->bounce->v, options->bounce->n);
        for (int k = 0; k < (rows[0] == rows[1] ? 1 : 2); k++) {
            BounceRule rule;
            memset(&rule, 0, sizeof rule);
            rule.pl_type = 0;
            rule.atck_no = rows[k];
            rule.comment = util_xstrdup("");
            rule.ground[heavy] = (BounceAir){1, 2, 0, 0, 0};
            VEC_PUSH(&with, rule);
        }
        GenBuildOptions changed = *options;
        changed.bounce = &with;
        if (load_page(&changed, 0, NULL, NULL, &page)) {
            const GenRow *ruled = find_row(&page, heavy ? "sp_shouryu:HP" : "sp_shouryu:LP");
            const GenRow *other = find_row(&page, heavy ? "sp_shouryu:LP" : "sp_shouryu:HP");
            CHECK(ruled && other);
            if (ruled && other) {
                CHECK_STR_EQ(ruled->hit, "HKD"); /* the column says it, so the property "Hard KD" is not repeated */
                CHECK_STR_EQ(other->hit, "Launch");
                CHECK(!has_prop(&other->props, "Hard KD") && !has_prop(&other->props, "Hard KD (H)") &&
                      !has_prop(&other->props, "Hard KD (L)"));
            }
            gen_page_free(&page);
        }
        c_data_bounce_rules_free(&with);
    }

    /* A normal has no version of its own in the catalog: its button gives the one the rules see. Ryu's sweep (2HK, a
       heavy button; reaction 4, a knockdown) takes the heavy rule and not the light one. */
    if (!load_page(options, 0, NULL, NULL, &page)) return;
    const GenRow *sweep = find_row(&page, "norm_2hk");
    CHECK(sweep && sweep->atck_no.present);
    int64_t sweep_row = sweep && sweep->atck_no.present ? sweep->atck_no.value : -1;
    if (sweep) CHECK_STR_EQ(sweep->hit, "KD");
    gen_page_free(&page);
    for (int heavy = 0; heavy < 2 && sweep_row >= 0; heavy++) {
        BounceVec with = c_data_bounce_rules_copy(options->bounce->v, options->bounce->n);
        BounceRule rule;
        memset(&rule, 0, sizeof rule);
        rule.pl_type = 0;
        rule.atck_no = sweep_row;
        rule.comment = util_xstrdup("");
        rule.ground[heavy] = (BounceAir){1, 2, 0, 0, 0};
        VEC_PUSH(&with, rule);
        GenBuildOptions changed = *options;
        changed.bounce = &with;
        if (load_page(&changed, 0, NULL, NULL, &page)) {
            sweep = find_row(&page, "norm_2hk");
            CHECK(sweep != NULL);
            if (sweep) {
                CHECK_STR_EQ(sweep->hit, heavy ? "HKD" : "KD");
                CHECK(!has_prop(&sweep->props, "Hard KD (H)") && !has_prop(&sweep->props, "Hard KD (L)"));
            }
            gen_page_free(&page);
        }
        c_data_bounce_rules_free(&with);
    }
}

void suite_gen_build(void);
void suite_gen_build(void)
{
    test_inputs();
    calc_root_set(test_root());
    FdPlDatCharData ryu;
    FdI64Map damage = {0};
    BounceVec bounce = {0};
    char *error = NULL;
    FdStatus status = frame_data_load_char_binary(test_root(), 0, NULL, &ryu, &error);
    CHECK_INT_EQ(status, FD_OK);
    free(error);
    if (status != FD_OK) return;
    frame_data_damage_durations(&ryu, &damage);
    frame_data_free(&ryu);
    c_data_parse_bounce_rules(test_root(), &bounce);
    GenBuildOptions options = {test_root(), NULL, &damage, &bounce};
    test_sakura(&options);
    test_assists(&options);
    test_followup_jobs(&options);
    test_command_pages(&options);
    test_omitted_commands(&options);
    test_malformed_timer(&options);
    test_shot_hit_override(&options);
    test_air_outcomes(&options);
    test_ground_rule_by_version(&options);

    gen_build_timing_clear_caches();
    c_data_bounce_rules_free(&bounce);
    frame_data_map_free(&damage);
}
