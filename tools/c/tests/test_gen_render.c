#include "gen_page.h"
#include "test.h"

#include <setjmp.h>
#include <string.h>

enum { NCOLS = 5, DASH_REC = 1 << 2, DASH_HIT = 1 << 3, DASH_BLK = 1 << 4 };

typedef struct {
    const char *computed[NCOLS], *measured[NCOLS], *shown[NCOLS];
    const char *note, *prop, *deltas;
    unsigned dashed;
} MergeCase;

static const MergeCase merge_cases[] = {
#include "gen_render_cases.inc"
};

static GenRow normal(const char *name, const char *input, const char *id, const char *const values[NCOLS])
{
    GenRow row = gen_row_new("NORM", name, input);
    char **fields[] = {&row.st, &row.act, &row.rec, &row.hit, &row.blk};
    for (size_t i = 0; i < NCOLS; i++) {
        free(*fields[i]);
        *fields[i] = util_xstrdup(values[i]);
    }
    free(row.src);
    row.src = util_xstrdup("C");
    free(row.move_id);
    row.move_id = util_xstrdup(id);
    return row;
}

static void fixed_merge_cases(void)
{
    static const char *const keys[] = {"st", "act", "rec", "hit", "blk"};
    for (size_t c = 0; c < sizeof merge_cases / sizeof *merge_cases; c++) {
        const MergeCase *fixture = &merge_cases[c];
        GenRow row = normal("Jump LK", "j.LK", "norm_jlk", fixture->computed);
        for (size_t i = 0; i < NCOLS; i++) {
            if (fixture->dashed & (1u << i)) strlist_push(&row.adv_dash, keys[i]);
        }
        GenCharPage page = gen_page_new(0, "Ryu");
        VEC_PUSH(&page.rows, row);
        GenPages pages = {0};
        VEC_PUSH(&pages, page);
        GenMeasured m = {
            .move_id = "norm_jlk", .status = "OK", .act_hits = "-",
            .st = (char *)fixture->measured[0], .act = (char *)fixture->measured[1],
            .rec = (char *)fixture->measured[2], .hit = (char *)fixture->measured[3],
            .blk = (char *)fixture->measured[4], .note = (char *)(fixture->note ? fixture->note : ""),
        };
        GenMeasurements results = {&m, 1, 1};
        PyJson *mismatches = gen_merge_measured(&pages, &results);
        const GenRow *out = &pages.v[0].rows.v[0];
        const char *shown[] = {out->st, out->act, out->rec, out->hit, out->blk};
        for (size_t i = 0; i < NCOLS; i++) CHECK_STR_EQ(shown[i], fixture->shown[i]);
        CHECK_STR_EQ(out->src, "M");
        CHECK_INT_EQ(out->props.n, fixture->prop != NULL);
        if (fixture->prop && out->props.n) CHECK_STR_EQ(out->props.v[0], fixture->prop);
        CHECK_INT_EQ(pyjson_arr_len(mismatches), fixture->deltas != NULL);
        if (fixture->deltas && pyjson_arr_len(mismatches)) {
            PyJson *entry = pyjson_arr_get(mismatches, 0);
            char *deltas = pyjson_dumps(pyjson_obj_get(entry, "deltas"), -1, false, true);
            CHECK_STR_EQ(deltas, fixture->deltas);
            free(deltas);
        }
        pyjson_free(mismatches);
        gen_pages_free(&pages);
    }
}

static void mismatch_outputs(const PyJson *entries)
{
    char *folder = util_path_join(test_tmp(), "gen_mismatches");
    char *ryu_json = gen_outputs_char_file(folder, 0, ".json");
    char *ryu_md = gen_outputs_char_file(folder, 0, ".md");
    char *index_file = util_path_join(folder, "INDEX.md");
    char *invalid = gen_outputs_char_file(folder, 0xff, ".json");

    gen_outputs_write_mismatches(folder, entries, NULL);
    PyJson *roundtrip = gen_outputs_read_mismatches(folder);
    CHECK(pyjson_equal(roundtrip, entries));
    pyjson_free(roundtrip);
    char *index = util_read_text(index_file);
    CHECK(index && strstr(index, "| [Ryu (00)](char_00.md) | 3 |"));
    free(index);
    char *markdown = util_read_text(ryu_md);
    CHECK(markdown && strstr(markdown, "# Computed versus measured mismatches: Ryu (00)\n"));
    CHECK(markdown && strstr(markdown, "Stand MP"));
    CHECK(markdown && strstr(markdown, "| st | 6 | 7 | +1 |"));
    CHECK(markdown && strstr(markdown, "Harness note: dummy out of range"));
    free(markdown);

    gen_outputs_write_text(invalid, "{broken\n");
    int64_t other = 5, ryu = 0;
    GenCharIds chars = {&other, 1, 1};
    PyJson *empty = pyjson_new_array();
    gen_outputs_write_mismatches(folder, empty, &chars);
    CHECK(util_file_exists(ryu_json));
    CHECK(util_file_exists(ryu_md));
    CHECK(util_file_exists(invalid));

    chars.v = &ryu;
    gen_outputs_write_mismatches(folder, empty, &chars);
    CHECK(!util_file_exists(ryu_json));
    CHECK(!util_file_exists(ryu_md));
    CHECK(util_file_exists(invalid));
    gen_outputs_write_mismatches(folder, empty, NULL);
    CHECK(!util_file_exists(invalid));
    index = util_read_text(index_file);
    CHECK(index && strstr(index, "0 move(s) where the in-game measurement differs"));
    free(index);
    pyjson_free(empty);
    free(invalid);
    free(index_file);
    free(ryu_md);
    free(ryu_json);
    free(folder);
}

static void overlay_results(void)
{
    const char *lp[] = {"4", "3", "8", "+4", "+3"};
    const char *mp[] = {"6", "6", "16", "-3", "-8"};
    const char *hp[] = {"-", "-", "-", "-", "-"};
    GenCharPage page = gen_page_new(0, "Ryu");
    VEC_PUSH(&page.rows, normal("Stand LP", "5LP", "norm_5lp", lp));
    VEC_PUSH(&page.rows, normal("Stand MP", "5MP", "norm_5mp", mp));
    VEC_PUSH(&page.rows, normal("Stand HP", "5HP", "norm_5hp", hp));
    VEC_PUSH(&page.rows, normal("Stand LK", "5LK", "norm_5lk", hp));
    VEC_PUSH(&page.rows, normal("Jump LK", "j.LK", "norm_jlk", hp));
    GenPages pages = {0};
    VEC_PUSH(&pages, page);
    char *file = util_path_join(test_tmp(), "gen_render_measured.txt");
    gen_outputs_write_text(file, GEN_RES_MAGIC "\n"
        "RES\t00\tnorm_5lp\tOK\t4\t3\t3\t8\t+4\t+3\t\n"
        "RES\t00\tnorm_5mp\tOK\t7\t6\t6\t16\t-3\t-8\t\n"
        "RES\t00\tnorm_5hp\tNO_HIT\t\t\t\t\t\t\tdummy out of range\n"
        "RES\t00\tnorm_jlk\tOK\t99\t3\t3\t0\t+3\t+1\t\n");
    GenMeasurements results = gen_merge_parse_measured(file);
    CHECK_INT_EQ(results.n, 4);
    PyJson *mismatches = gen_merge_measured(&pages, &results);
    CHECK_INT_EQ(pyjson_arr_len(mismatches), 3);
    if (pyjson_arr_len(mismatches) == 3) {
        const PyJson *stand = pyjson_arr_get(mismatches, 0);
        const PyJson *failed = pyjson_arr_get(mismatches, 1);
        const PyJson *jump = pyjson_arr_get(mismatches, 2);
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(stand, "move_id")), "norm_5mp");
        CHECK_INT_EQ(pyjson_get_int(pyjson_obj_get(pyjson_obj_get(stand, "deltas"), "st")), 1);
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(failed, "status")), "NO_HIT");
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(jump, "kind")), "NORM");
        CHECK(!pyjson_get_bool(pyjson_obj_get(stand, "air")));
        CHECK(pyjson_get_bool(pyjson_obj_get(jump, "air")));
    }
    char *ml = gen_render_ml(&pages.v[0]);
    CHECK(strstr(ml, "MOVE\tNORM\tStand LP\t5LP\t4\t3\t8\t+4\t+3\tM\t"));
    CHECK(strstr(ml, "MOVE\tNORM\tStand MP\t5MP\t7\t6\t16\t-3\t-8\tM\t"));
    CHECK(strstr(ml, "MOVE\tNORM\tStand HP\t5HP\t-\t-\t-\t-\t-\tC\t"));
    CHECK(strstr(ml, "MOVE\tNORM\tStand LK\t5LK\t-\t-\t-\t-\t-\tC\t"));
    free(ml);
    mismatch_outputs(mismatches);
    pyjson_free(mismatches);
    gen_merge_measurements_free(&results);
    gen_pages_free(&pages);
    free(file);
}

/* The twelfth and thirteenth fields of a results line, the measured outcomes against an airborne opponent and against
 * one lying down: a difference from what the data gives (GenRow.air, GenRow.down) is a mismatch of its own and a line
 * of the report; an equal one, a move that did not touch him ("-") and a line written before the fields existed are
 * none. */
static void air_outcomes(void)
{
    const char *lp[] = {"4", "3", "8", "+4", "+3"};
    static const char *const ids[] = {"norm_5lp", "norm_5mp", "norm_5hp", "norm_5lk"};
    GenCharPage page = gen_page_new(0, "Ryu");
    for (size_t i = 0; i < 4; i++) {
        VEC_PUSH(&page.rows, normal("Stand", "5X", ids[i], lp));
        page.rows.v[i].air = util_xstrdup(i == 1 ? "KD" : "Launch");
        page.rows.v[i].down = util_xstrdup("OTG");
    }
    GenPages pages = {0};
    VEC_PUSH(&pages, page);
    char *file = util_path_join(test_tmp(), "gen_render_air.txt");
    gen_outputs_write_text(file, GEN_RES_MAGIC "\n"
        "RES\t00\tnorm_5lp\tOK\t4\t3\t3\t8\t+4\t+3\t\tLaunch\tOTG\n"
        "RES\t00\tnorm_5mp\tOK\t4\t3\t3\t8\t+4\t+3\t\tHKD\t-\n"
        "RES\t00\tnorm_5hp\tOK\t4\t3\t3\t8\t+4\t+3\t\t-\tSnap\n"
        "RES\t00\tnorm_5lk\tOK\t4\t3\t3\t8\t+4\t+3\t\n");
    GenMeasurements results = gen_merge_parse_measured(file);
    CHECK_INT_EQ(results.n, 4);
    if (results.n == 4) {
        CHECK_STR_EQ(results.v[1].air, "HKD");
        CHECK_STR_EQ(results.v[2].down, "Snap");
        CHECK_STR_EQ(results.v[3].air, "");
        CHECK_STR_EQ(results.v[3].down, "");
    }
    PyJson *mismatches = gen_merge_measured(&pages, &results);
    CHECK_INT_EQ(pyjson_arr_len(mismatches), 2);
    if (pyjson_arr_len(mismatches) == 2) {
        const PyJson *entry = pyjson_arr_get(mismatches, 0);
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(entry, "move_id")), "norm_5mp");
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(pyjson_obj_get(entry, "computed"), "air")), "KD");
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(pyjson_obj_get(entry, "measured"), "air")), "HKD");
        CHECK(pyjson_obj_get(pyjson_obj_get(entry, "computed"), "down") == NULL); /* it did not touch him lying down */
        entry = pyjson_arr_get(mismatches, 1);
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(entry, "move_id")), "norm_5hp");
        CHECK_STR_EQ(pyjson_get_str(pyjson_obj_get(pyjson_obj_get(entry, "measured"), "down")), "Snap");
    }
    char *report = gen_render_mismatches(mismatches, NULL);
    CHECK(strstr(report, "| vs air | KD | HKD |  |\n") != NULL);
    CHECK(strstr(report, "| vs downed | OTG | Snap |  |\n") != NULL);

    free(report);
    pyjson_free(mismatches);
    gen_merge_measurements_free(&results);
    gen_pages_free(&pages);
    free(file);
}

static jmp_buf bad_header_jump;

static void expect_bad_header(const char *message)
{
    CHECK(strstr(message, "first line must be '" GEN_RES_MAGIC "'"));
    longjmp(bad_header_jump, 1);
}

static void bad_header(void)
{
    char *file = util_path_join(test_tmp(), "gen_render_bad_header.txt");
    gen_outputs_write_text(file, "nope\n");
    if (!setjmp(bad_header_jump)) {
        util_die_hook = expect_bad_header;
        GenMeasurements parsed = gen_merge_parse_measured(file);
        CHECK(false);
        gen_merge_measurements_free(&parsed);
    }
    util_die_hook = NULL;
    free(file);
}

void suite_gen_render(void);
void suite_gen_render(void)
{
    fixed_merge_cases();
    overlay_results();
    air_outcomes();
    bad_header();

}
