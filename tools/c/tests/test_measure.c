#include "measure.h"
#include "proc.h"
#include "test.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "measure_cases.inc"

static void jobs_and_batches(void)
{
    MeasureGroups blocks;
    char *error = NULL;
    CHECK(measure_parse_jobs(jobs, &blocks, &error));
    CHECK_INT_EQ(blocks.n, 2);
    if (blocks.n == 2) {
        CHECK_INT_EQ(blocks.v[0].char_id, 0);
        CHECK_INT_EQ(blocks.v[1].char_id, 5);
        CHECK_INT_EQ(blocks.v[0].items.n, 3);
        int64_t only[] = {5};
        GenCharIds ids = {only, 1, 1};
        char *text = measure_batch_text(&blocks, &ids);
        CHECK_STR_EQ(text, GEN_JOB_MAGIC "\nCHAR\t05\tStrider\nJOB\tnorm_5lp\tNORM\t5LP\tauto\tclose\n");
        free(text);
    }
    measure_groups_free(&blocks);
    CHECK(!measure_parse_jobs("nope\nCHAR\t00\tRyu\n", &blocks, &error));
    CHECK_STR_EQ(error, "first line must be '" GEN_JOB_MAGIC "'");
    free(error);

    int64_t group[] = {0, 1, 2, 3, 4};
    GenCharIds ids = {group, 5, 5};
    MeasureBatches batches = measure_make_batches(&ids, 2);
    CHECK_INT_EQ(batches.n, 3);
    if (batches.n == 3) {
        size_t offset = 0;
        for (size_t i = 0; i < batches.n; i++) {
            CHECK_INT_EQ(batches.v[i].n, i == 2 ? 1 : 2);
            for (size_t j = 0; j < batches.v[i].n; j++) CHECK_INT_EQ(batches.v[i].v[j], group[offset++]);
        }
    }
    measure_batches_free(&batches);
    ids.n = 2;
    batches = measure_make_batches(&ids, 0);
    CHECK_INT_EQ(batches.n, 2);
    if (batches.n == 2) {
        CHECK_INT_EQ(batches.v[0].n, 1);
        CHECK_INT_EQ(batches.v[1].n, 1);
    }
    measure_batches_free(&batches);
    ids.n = 0;
    batches = measure_make_batches(&ids, 6);
    CHECK_INT_EQ(batches.n, 0);
    measure_batches_free(&batches);
}

static void parsed_and_merged_results(void)
{
    MeasureResults old = measure_parse_results(old_results);
    MeasureResults fresh = measure_parse_results(new_results);
    MeasureResults junk = measure_parse_results("junk\nRES\t00\tx\n");
    CHECK_INT_EQ(old.n, 2);
    CHECK_INT_EQ(fresh.n, 1);
    CHECK_INT_EQ(junk.n, 0);
    MeasureResults merged = measure_merge_results(&old, &fresh);
    char *text = measure_render_results(&merged);
    CHECK_STR_EQ(text, merged_results);
    free(text);
    measure_results_free(&merged);
    measure_results_free(&junk);
    measure_results_free(&fresh);
    measure_results_free(&old);

    measure_results_set(&old, 0, "a", "x");
    measure_results_set(&old, 0, "gone", "y");
    measure_results_set(&old, 5, "b", "z");
    measure_results_set(&fresh, 0, "a", "x2");
    merged = measure_merge_results(&old, &fresh);
    CHECK_INT_EQ(merged.n, 2);
    if (merged.n == 2) {
        CHECK_STR_EQ(merged.v[0].line, "z");
        CHECK_STR_EQ(merged.v[1].line, "x2");
    }
    measure_results_free(&merged);
    merged = measure_merge_moves(&old, &fresh);
    CHECK_INT_EQ(merged.n, 3);
    if (merged.n == 3) {
        CHECK_STR_EQ(merged.v[0].line, "x2");
        CHECK_STR_EQ(merged.v[1].line, "y");
        CHECK_STR_EQ(merged.v[2].line, "z");
    }
    measure_results_free(&merged);
    measure_results_free(&fresh);
    measure_results_free(&old);
}

static void summarize(void)
{
    char *values[] = {"RES\t00\ta\tOK\t1", "RES\t00\tb\tOK\t1", "RES\t00\tc\tNO_ATTACK\t-", "bad"};
    StrList rows = {values, 4, 4};
    StrMap counts = measure_summarize(&rows);
    CHECK_INT_EQ(smap_len(&counts), 3);
    SmapVal count = {0};
    CHECK(smap_get(&counts, "OK", &count));
    CHECK_INT_EQ(count.i, 2);
    CHECK(smap_get(&counts, "NO_ATTACK", &count));
    CHECK_INT_EQ(count.i, 1);
    CHECK(smap_get(&counts, "?", &count));
    CHECK_INT_EQ(count.i, 1);
    smap_free(&counts);
}

static MeasureBatchResult fake_runner(const char *dist, const char *jobs_name, const char *out_name,
                                      int64_t timeout, void *context)
{
    (void)timeout;
    size_t *calls = context;
    (*calls)++;
    char *jobs_path = util_path_join(dist, jobs_name);
    char *text = util_read_text(jobs_path);
    CHECK(text != NULL);
    if (text && strstr(text, "CHAR\t00\t")) {
        char *out_path = util_path_join(dist, out_name);
        gen_outputs_write_text(out_path, fake_result);
        free(out_path);
    }
    free(text);
    free(jobs_path);
    return (MeasureBatchResult){0, util_xstrdup("")};
}

/* A batch cut by its time limit: the game wrote one of Ryu's rows and was stopped. */
static MeasureBatchResult cut_runner(const char *dist, const char *jobs_name, const char *out_name,
                                     int64_t timeout, void *context)
{
    (void)jobs_name;
    (void)timeout;
    (void)context;
    char *out_path = util_path_join(dist, out_name);
    gen_outputs_write_text(out_path, fake_result);
    free(out_path);
    return (MeasureBatchResult){-1, util_xstrdup("timed out after 10s")};
}

static void orchestration(void)
{
    char *dist = util_path_join(test_tmp(), "measure_fake_dist");
    char *jobdir = util_path_join(dist, "jobs");
    char *ryu = gen_outputs_char_file(jobdir, 0, ".txt");
    char *strider = gen_outputs_char_file(jobdir, 5, ".txt");
    MeasureGroups blocks;
    if (measure_parse_jobs(jobs, &blocks, NULL)) {
        for (size_t i = 0; i < blocks.n; i++) {
            int64_t id = blocks.v[i].char_id;
            GenCharIds one = {&id, 1, 1};
            char *text = measure_batch_text(&blocks, &one);
            gen_outputs_write_text(id == 0 ? ryu : strider, text);
            free(text);
        }
    }
    measure_groups_free(&blocks);
    int64_t requested[] = {0, 5, 9};
    GenCharIds ids = {requested, 3, 3};
    size_t calls = 0;
    MeasureRun result = measure_run(&ids, dist, jobdir, 1, 10, fake_runner, &calls, NULL, NULL);
    CHECK_INT_EQ(calls, 2);
    CHECK_INT_EQ(result.rows.n, 1);
    if (result.rows.n) {
        CHECK_INT_EQ(result.rows.v[0].char_id, 0);
        CHECK_STR_EQ(result.rows.v[0].move_id, "norm_5lp");
    }
    CHECK_INT_EQ(result.problems.n, 2);
    if (result.problems.n == 2) {
        CHECK_STR_EQ(result.problems.v[0], "no jobs for character 09");
        CHECK_STR_EQ(result.problems.v[1], "character 05: no results");
    }
    StrList entries = util_list_dir(dist, "measure_*.tmp");
    CHECK_INT_EQ(entries.n, 0);
    strlist_free(&entries);
    /* the characters the regeneration is limited to: 09 has no jobs file, so it is not passed to gen_movelists */
    CHECK_INT_EQ(result.measured.n, 2);
    if (result.measured.n == 2) {
        CHECK_INT_EQ(result.measured.v[0], 0);
        CHECK_INT_EQ(result.measured.v[1], 5);
    }
    StrList regen = measure_regen_args(false, false, &result.measured);
    CHECK_INT_EQ(regen.n, 3);
    if (regen.n == 3) CHECK_STR_EQ(regen.v[2], "00,05");
    strlist_free(&regen);
    measure_run_free(&result);

    /* a batch that was cut: a run of whole characters gives none of the rows of a character it left incomplete (its
       file would lose the others), and says so; a run of single moves keeps what was measured */
    int64_t ryu_only[] = {0};
    GenCharIds one_id = {ryu_only, 1, 1};
    result = measure_run(&one_id, dist, jobdir, 1, 10, cut_runner, NULL, NULL, NULL);
    CHECK_INT_EQ(result.rows.n, 0);
    CHECK_INT_EQ(result.problems.n, 2);
    if (result.problems.n == 2) {
        CHECK_STR_EQ(result.problems.v[0], "batch 0 (00): exit code -1 timed out after 10s");
        CHECK_STR_EQ(result.problems.v[1], "character 00: 1 of 2 rows when the batch ended, its earlier rows are kept");
    }
    measure_run_free(&result);
    MeasureGroups picked;
    if (measure_parse_moves("00:norm_5lp,00:norm_5mp", &picked, NULL)) {
        result = measure_run(&one_id, dist, jobdir, 1, 10, cut_runner, NULL, &picked, NULL);
        CHECK_INT_EQ(result.rows.n, 1);
        CHECK_INT_EQ(result.problems.n, 1);
        measure_run_free(&result);
    }
    measure_groups_free(&picked);
    free(strider);
    free(ryu);
    free(jobdir);
    free(dist);
}

/* ---- stamps (C4 step 1): a STAMP line before a RES row belongs to that row ---- */

static const char stamped_old[] = GEN_RES_MAGIC "\n"
    "STAMP\tpatch-a\t1111111111111111\taaaaaaaaaaaaaaaa\n"
    "RES\t00\tnorm_5lp\tOK\t3\t2\t2\t7\t+4\t+3\t\n"
    "RES\t00\tnorm_5mp\tOK\t6\t4\t4\t16\t-1\t-6\t\n"
    "STAMP\tpatch-a\t2222222222222222\tbbbbbbbbbbbbbbbb\n"
    "RES\t05\tnorm_5lp\tOK\t1\t1\t1\t1\t+0\t+0\t\n";

static void stamped_results(void)
{
    MeasureResults old = measure_parse_results(stamped_old);
    CHECK_INT_EQ(old.n, 3);
    if (old.n == 3) {
        CHECK_STR_EQ(old.v[0].stamp, "STAMP\tpatch-a\t1111111111111111\taaaaaaaaaaaaaaaa");
        CHECK(old.v[1].stamp == NULL); /* a stamp belongs to the one row after it */
        CHECK_STR_EQ(old.v[2].stamp, "STAMP\tpatch-a\t2222222222222222\tbbbbbbbbbbbbbbbb");
        CHECK_STR_EQ(old.v[1].line, "RES\t00\tnorm_5mp\tOK\t6\t4\t4\t16\t-1\t-6\t");
    }
    char *text = measure_render_results(&old);
    CHECK_STR_EQ(text, stamped_old); /* the stamps come back before their rows, byte for byte */
    free(text);

    /* an unstamped file read and merged with a stamped one keeps each row's stamp, in either direction */
    MeasureResults plain = measure_parse_results(old_results);
    MeasureResults merged = measure_merge_moves(&plain, &old);
    text = measure_render_results(&merged);
    CHECK_STR_EQ(text, stamped_old);
    free(text);
    measure_results_free(&merged);
    merged = measure_merge_moves(&old, &plain); /* the unstamped rows are fresh: they replace the stamped ones, stamp too */
    CHECK_INT_EQ(merged.n, 3);
    for (size_t i = 0; i < merged.n; i++) CHECK(merged.v[i].stamp == NULL);
    measure_results_free(&merged);

    /* a whole character measured again replaces the character, and the other characters keep their stamps */
    MeasureResults fresh = {0};
    measure_results_set_stamped(&fresh, 0, "norm_5lp", "RES\t00\tnorm_5lp\tOK\t4\t2\t2\t7\t+4\t+3\t",
                                "STAMP\tpatch-b\t1111111111111111\tcccccccccccccccc");
    merged = measure_merge_results(&old, &fresh);
    CHECK_INT_EQ(merged.n, 2);
    if (merged.n == 2) {  /* the untouched character first, then the fresh rows */
        CHECK_STR_EQ(merged.v[1].stamp, "STAMP\tpatch-b\t1111111111111111\tcccccccccccccccc");
        CHECK_STR_EQ(merged.v[0].stamp, "STAMP\tpatch-a\t2222222222222222\tbbbbbbbbbbbbbbbb");
    }
    measure_results_free(&merged);
    /* one move measured again replaces its row and its stamp (even with none), and leaves the character's other rows as they were */
    measure_results_set(&fresh, 0, "norm_5lp", "RES\t00\tnorm_5lp\tOK\t5\t2\t2\t7\t+4\t+3\t");
    merged = measure_merge_moves(&old, &fresh);
    CHECK_INT_EQ(merged.n, 3);
    if (merged.n == 3) {
        CHECK(merged.v[0].stamp == NULL);
        CHECK_STR_EQ(merged.v[0].line, "RES\t00\tnorm_5lp\tOK\t5\t2\t2\t7\t+4\t+3\t");
        CHECK(merged.v[1].stamp == NULL);
        CHECK_STR_EQ(merged.v[2].stamp, "STAMP\tpatch-a\t2222222222222222\tbbbbbbbbbbbbbbbb");
    }
    measure_results_free(&merged);
    measure_results_free(&fresh);

    /* the stale classes of character 00: no stamp, the data hash differs (first), the patch id differs, current */
    MeasureResults classes = {0};
    measure_results_set(&classes, 0, "a", "RES\t00\ta\tOK");
    measure_results_set_stamped(&classes, 0, "b", "RES\t00\tb\tOK", "STAMP\tpatch-a\tdddddddddddddddd\tj");
    measure_results_set_stamped(&classes, 0, "c", "RES\t00\tc\tOK", "STAMP\tpatch-old\tdddddddddddddddd\tj");
    measure_results_set_stamped(&classes, 0, "d", "RES\t00\td\tOK", "STAMP\tpatch-a\teeeeeeeeeeeeeeee\tj");
    measure_results_set_stamped(&classes, 0, "e", "RES\t00\te\tOK", "STAMP\tpatch-old\teeeeeeeeeeeeeeee\tj");
    measure_results_set(&classes, 5, "z", "RES\t05\tz\tOK");
    MeasureStale stale = measure_stale_count(&classes, 0, "patch-a", "dddddddddddddddd");
    CHECK_INT_EQ(stale.rows, 5);
    CHECK_INT_EQ(stale.no_stamp, 1);
    CHECK_INT_EQ(stale.data_changed, 2);   /* d and e: another data hash, whatever the patch */
    CHECK_INT_EQ(stale.engine_changed, 1); /* c */
    CHECK_INT_EQ(stale.current, 1);        /* b */
    stale = measure_stale_count(&classes, 0, "patch-a", NULL); /* no data file: nothing is "data changed" */
    CHECK_INT_EQ(stale.data_changed, 0);
    CHECK_INT_EQ(stale.engine_changed, 2);
    CHECK_INT_EQ(stale.current, 2);
    stale = measure_stale_count(&classes, 5, "patch-a", "dddddddddddddddd");
    CHECK_INT_EQ(stale.rows, 1);
    CHECK_INT_EQ(stale.no_stamp, 1);
    measure_results_free(&classes);

    /* the game's BUILD line */
    char *id = measure_build_id(GEN_RES_MAGIC "\nBUILD\tumvsc2-20000529-abc\nRES\t00\tx\tOK\n");
    CHECK_STR_EQ(id, "umvsc2-20000529-abc");
    free(id);
    CHECK(measure_build_id(GEN_RES_MAGIC "\nRES\t00\tx\tOK\n") == NULL); /* a game that predates it */
    CHECK(measure_build_id("BUILD\t\n") == NULL);

    measure_results_free(&plain);
    measure_results_free(&old);

    /* every tracked measured file reads and renders back byte for byte, the stamps of the future included */
    char *dir = util_path_join(test_root(), "tools/movelist_measured");
    GenCharIds ids = gen_outputs_char_files(dir, ".txt");
    CHECK(ids.n > 0);
    for (size_t i = 0; i < ids.n; i++) {
        char *path = measure_results_path(dir, ids.v[i]);
        char *file = util_read_text(path);
        CHECK(file != NULL);
        if (file) {
            MeasureResults rows = measure_parse_results(file);
            char *again = measure_render_results(&rows);
            if (strcmp(file, again)) fprintf(stderr, "measured file %s does not render back as it is\n", path);
            CHECK(!strcmp(file, again));
            free(again);
            measure_results_free(&rows);
        }
        free(file);
        free(path);
    }
    VEC_FREE(&ids);
    free(dir);
}

/* A game that names its patch: its rows get the stamp of the patch, of the character's data file and of the job line; no stamp
 * without the BUILD line, or when the data file changed while the batch ran. */
static MeasureBatchResult build_runner(const char *dist, const char *jobs_name, const char *out_name,
                                       int64_t timeout, void *context)
{
    (void)jobs_name;
    (void)timeout;
    const char *change = context; /* NULL, or a data file the "game" rewrites during the run */
    char *out_path = util_path_join(dist, out_name);
    gen_outputs_write_text(out_path, GEN_RES_MAGIC "\nBUILD\tumvsc2-test\nRES\t00\tnorm_5lp\tOK\t3\t2\t2\t7\t+4\t+3\t\n");
    free(out_path);
    if (change) util_write_text(change, "changed");
    return (MeasureBatchResult){0, util_xstrdup("")};
}

static void stamped_orchestration(void)
{
    char *dist = util_path_join(test_tmp(), "measure_stamp_dist");
    char *jobdir = util_path_join(dist, "jobs");
    char *disc = util_path_join(dist, "disc");
    char *data = util_path_join(disc, "PL00_DAT.BIN");
    char *ryu = gen_outputs_char_file(jobdir, 0, ".txt");
    const char job_line[] = "JOB\tnorm_5lp\tNORM\t5LP\tauto\tclose";
    char *job_file = NULL;
    StrBuf file;
    sb_init(&file);
    sb_printf(&file, GEN_JOB_MAGIC "\nCHAR\t00\tRyu\n%s\n", job_line);
    gen_outputs_write_text(ryu, file.s);
    sb_free(&file);
    CHECK(util_mkdirs(disc) && util_write_text(data, "abc"));
    int64_t id = 0;
    GenCharIds ids = {&id, 1, 1};
    char *job_hash = measure_job_hash(job_line), *want = NULL;
    StrBuf expect;
    sb_init(&expect);
    sb_printf(&expect, "STAMP\tumvsc2-test\tba7816bf8f01cfea\t%s", job_hash);
    want = sb_take(&expect);

    MeasureRun run = measure_run(&ids, dist, jobdir, 1, 10, build_runner, NULL, NULL, NULL);
    CHECK_INT_EQ(run.rows.n, 1);
    if (run.rows.n == 1) CHECK_STR_EQ(run.rows.v[0].stamp, want); /* sha256("abc") starts ba7816bf8f01cfea */
    CHECK_INT_EQ(strlen(job_hash), 16);
    measure_run_free(&run);

    run = measure_run(&ids, dist, jobdir, 1, 10, build_runner, data, NULL, NULL);
    CHECK_INT_EQ(run.rows.n, 1);
    if (run.rows.n == 1) CHECK(run.rows.v[0].stamp == NULL); /* the data file changed during the run */
    measure_run_free(&run);

    CHECK(util_write_text(data, "abc"));
    size_t calls = 0;
    run = measure_run(&ids, dist, jobdir, 1, 10, fake_runner, &calls, NULL, NULL);
    CHECK_INT_EQ(run.rows.n, 1);
    if (run.rows.n == 1) CHECK(run.rows.v[0].stamp == NULL); /* no BUILD line: an older game */
    measure_run_free(&run);

    DeleteFileA(data);
    run = measure_run(&ids, dist, jobdir, 1, 10, build_runner, NULL, NULL, NULL);
    CHECK_INT_EQ(run.rows.n, 1);
    if (run.rows.n == 1) CHECK(run.rows.v[0].stamp == NULL); /* no data file to vouch for */
    measure_run_free(&run);

    free(want);
    free(job_hash);
    free(job_file);
    free(ryu);
    free(data);
    free(disc);
    free(jobdir);
    free(dist);
}

static void regen_args(void)
{
    int64_t one[] = {5}, two[] = {5, 0x0a};
    GenCharIds ids = {one, 1, 1}, both = {two, 2, 2};
    StrList a = measure_regen_args(false, false, &ids); /* --chars 05 */
    CHECK_INT_EQ(a.n, 3);
    if (a.n == 3) {
        CHECK_STR_EQ(a.v[0], "--changed");
        CHECK_STR_EQ(a.v[1], "--chars");
        CHECK_STR_EQ(a.v[2], "05");
    }
    strlist_free(&a);
    a = measure_regen_args(false, false, &both); /* --chars 05,0a */
    CHECK_INT_EQ(a.n, 3);
    if (a.n == 3) CHECK_STR_EQ(a.v[2], "05,0a");
    strlist_free(&a);
    a = measure_regen_args(true, false, &ids); /* --moves 05:x */
    CHECK_INT_EQ(a.n, 2);
    if (a.n == 2) {
        CHECK_STR_EQ(a.v[0], "--chars");
        CHECK_STR_EQ(a.v[1], "05");
    }
    strlist_free(&a);
    a = measure_regen_args(false, true, &both); /* --all */
    CHECK_INT_EQ(a.n, 0);
    strlist_free(&a);
}

static void batch_note(void)
{
    char *note = measure_batch_note(batch_stderr, sizeof batch_stderr - 1);
    CHECK_STR_EQ(note, "  last diagnostic");
    free(note);
    note = measure_batch_note(" \r\n\t", 4);
    CHECK_STR_EQ(note, "");
    free(note);
}

/* Run the tool (the fixture stands in for the game); its stdout, or NULL when it could not start. Its output goes to
 * stderr when the exit code is not EXPECTED. */
static char *run_cli(const ProcOptions *options, const char *const *argv, size_t argc, int expected, int *code)
{
    ProcResult result;
    char *error = NULL;
    bool ran = proc_run(argv, argc, options, &result, &error, NULL);
    CHECK(ran);
    if (!ran) {
        if (error) fprintf(stderr, "%s\n", error);
        free(error);
        return NULL;
    }
    char *out = proc_text(result.out, result.out_len, NULL);
    *code = result.code;
    if (result.code != expected) {
        char *err = proc_text(result.err, result.err_len, NULL);
        fprintf(stderr, "%s%s", out, err);
        free(err);
    }
    proc_result_free(&result);
    return out;
}

static const char fixture_row[] = "RES\t00\tnorm_5lp\tOK\t3\t2\t2\t7\t+4\t+3\t";

/* The rows of character 00 under FOLDER hold exactly the fixture's row. */
static void check_try_rows(const char *folder)
{
    MeasureResults rows = measure_read_results(folder);
    CHECK_INT_EQ(rows.n, 1);
    if (rows.n == 1) {
        CHECK_INT_EQ(rows.v[0].char_id, 0);
        CHECK_STR_EQ(rows.v[0].move_id, "norm_5lp");
        CHECK_STR_EQ(rows.v[0].line, fixture_row);
    }
    measure_results_free(&rows);
}

/* --out-dir: the run's rows alone land under the folder, replacing a measured character's earlier file there; the
 * tracked results stay byte-identical and no regeneration starts. A missing folder is made. */
static void out_dir_cli(const ProcOptions *options, const char *measure_utf8, const char *root, const char *root_utf8,
                        const GenOutputs *outputs)
{
    static const char kept[] = GEN_RES_MAGIC "\nRES\t00\tnorm_5lp\tOK\t9\t9\t9\t9\t+9\t+9\t\n";
    char *tracked = measure_results_path(outputs->measured, 0);
    char *try_dir = util_path_join(root, "try out");
    char *try_file = measure_results_path(try_dir, 0);
    char *fresh_dir = util_path_join(try_dir, "fresh/deep");
    const char *dirs[] = {try_dir, fresh_dir};
    bool seeded = util_write_text(tracked, kept) && util_mkdirs(try_dir) &&
                  util_write_text(try_file, GEN_RES_MAGIC "\nRES\t00\told_row\tOK\t1\t1\t1\t1\t+1\t+1\t\n");
    CHECK(seeded);
    for (size_t i = 0; seeded && i < sizeof dirs / sizeof *dirs; i++) {
        /* the first run also passes --p2 (written short, handed to the game as "03,05,27"), --p1 and --dist with the
         * folder that is used without it; the second does not */
        char *dir_utf8 = proc_utf8_from_ansi(dirs[i]), *dist_utf8 = util_path_join(root_utf8, "ports/build-dist");
        const char *argv[] = {measure_utf8, "--repo-root", root_utf8, "--moves", "00:norm_5lp", "--out-dir", dir_utf8,
                              "--p2", "3,5,27", "--p1", "0,27", "--dist", dist_utf8};
        int code = -1;
        char *out = run_cli(options, argv, i == 0 ? sizeof argv / sizeof *argv : 7, 0, &code);
        if (out) {
            CHECK_INT_EQ(code, 0);
            CHECK(strstr(out, i == 0 ? "job paths; MVC2_MEASURE_P2 03,05,27\n" : "job paths; MVC2_MEASURE_P2 unset\n") != NULL);
            CHECK(strstr(out, "\nmeasured 1 rows for 1 characters; ") != NULL);
            CHECK(strstr(out, "fixture verified regeneration") == NULL);
            CHECK(strstr(out, "PROBLEM ") == NULL);
        }
        free(out);
        check_try_rows(dirs[i]);
        char *now = util_read_text(tracked);
        CHECK(now && !strcmp(now, kept));
        free(now);
        free(dir_utf8);
        free(dist_utf8);
    }
    { /* --dist: no other game is started than the one in that folder; --p1 wants two ids */
        static const char *const bad[][2] = {{"--dist", "no such folder"}, {"--p1", "00"}, {"--p1", "00,3b"}, {"--dist", ""}};
        for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
            const char *argv[] = {measure_utf8, "--repo-root", root_utf8, "--moves", "00:norm_5lp", bad[i][0], bad[i][1]};
            int code = -1;
            char *out = run_cli(options, argv, sizeof argv / sizeof *argv, 2, &code);
            if (out) {
                CHECK_INT_EQ(code, 2);
                CHECK(strstr(out, "batch ") == NULL);
            }
            free(out);
        }
    }
    /* a --p2 that is not three hex ids 00 to 3a is a usage error before anything runs */
    static const char *const bad_teams[] = {"03,05,3b", "03,05", "03,05,27,00", "03,,27", "003,05,27", "03,05,2g", ""};
    for (size_t i = 0; i < sizeof bad_teams / sizeof *bad_teams; i++) {
        const char *argv[] = {measure_utf8, "--repo-root", root_utf8, "--moves", "00:norm_5lp", "--p2", bad_teams[i]};
        int code = -1;
        char *out = run_cli(options, argv, sizeof argv / sizeof *argv, 2, &code);
        if (out) {
            CHECK_INT_EQ(code, 2);
            CHECK(strstr(out, "batch ") == NULL);
        }
        free(out);
    }
    char *now = util_read_text(tracked);
    CHECK(now && !strcmp(now, kept));
    free(now);
    free(fresh_dir);
    free(try_file);
    free(try_dir);
    free(tracked);
}

/* --cancel-file: the file appearing while the game runs stops the game at once; nothing is written or regenerated,
 * the tool prints CANCELLED and exits with 3. A file there before the run starts no batch at all. */
static void cancel_cli(const ProcOptions *options, const char *measure_utf8, const char *root, const char *root_utf8,
                       const GenOutputs *outputs)
{
    static const char kept[] = GEN_RES_MAGIC "\nRES\t00\tnorm_5lp\tOK\t9\t9\t9\t9\t+9\t+9\t\n";
    char *tracked = measure_results_path(outputs->measured, 0);
    char *flag = util_path_join(root, "cancel.flag");
    char *flag_utf8 = proc_utf8_from_ansi(flag);
    DeleteFileA(flag);
    CHECK(util_write_text(tracked, kept));
    StrList env = {0};
    for (size_t i = 0; i < options->nenv; i++) strlist_push(&env, options->env[i]);
    proc_env_set(&env, "MEASURE_FIXTURE_CANCEL", flag_utf8);
    ProcOptions with_cancel = *options;
    with_cancel.env = (const char *const *)env.v;
    with_cancel.nenv = env.n;
    const char *argv[] = {measure_utf8, "--repo-root", root_utf8, "--chars", "00", "--cancel-file", flag_utf8};
    for (int pass = 0; pass < 2; pass++) {
        int code = -1;
        ULONGLONG t0 = GetTickCount64();
        char *out = run_cli(pass == 0 ? &with_cancel : options, argv, sizeof argv / sizeof *argv, 3, &code);
        if (out) {
            CHECK_INT_EQ(code, 3);
            CHECK(GetTickCount64() - t0 < 15000); /* the waiting game was stopped, not waited for */
            CHECK(util_endswith(out, "CANCELLED\n"));
            if (pass == 0) CHECK(strstr(out, "batch 0: 00 ...") != NULL);
            else CHECK(strstr(out, "batch ") == NULL); /* the file was there: no batch started */
            CHECK(strstr(out, "measured ") == NULL);
            CHECK(strstr(out, "fixture verified regeneration") == NULL);
        }
        free(out);
        CHECK(util_file_exists(flag)); /* the stand-in game made it on the first pass */
        char *now = util_read_text(tracked);
        CHECK(now && !strcmp(now, kept)); /* nothing merged or written */
        free(now);
    }
    DeleteFileA(flag);
    strlist_free(&env);
    free(flag_utf8);
    free(flag);
    free(tracked);
}

static void measurement_cli(void)
{
    bool cp1252 = GetACP() == 1252;
    char *root = util_path_join(test_tmp(), cp1252 ? "measure r\xe9gression" : "measure regression");
    char *root_utf8 = proc_utf8_from_ansi(root);
    char *bin = util_path_join(test_tmp(), "measure-cli-bin");
    char *measure = util_path_join(bin, "measure_movelists.exe");
    char *measure_utf8 = proc_utf8_from_ansi(measure);
    char *regen = util_path_join(bin, "gen_movelists.exe");
    char *built = util_path_join(test_build_dir(), "measure_movelists.exe");
    char *fixture = util_path_join(test_build_dir(), "measure_cli_fixture.exe");
    char *dist = util_path_join(root, "ports/build-dist");
    char *game = util_path_join(dist, MEASURE_EXE);
    GenOutputs outputs = gen_outputs_under(root);
    char *job_file = gen_outputs_char_file(outputs.jobs, 0, ".txt");

    bool prepared = util_mkdirs(bin) && util_mkdirs(dist) && util_mkdirs(outputs.jobs) &&
                    CopyFileA(built, measure, FALSE) && CopyFileA(fixture, regen, FALSE) &&
                    CopyFileA(fixture, game, FALSE) &&
                    util_write_text(job_file, GEN_JOB_MAGIC "\nCHAR\t00\tRyu\nJOB\tnorm_5lp\tNORM\t5LP\tauto\tclose\n");
    CHECK(prepared);
    if (prepared) {
        const struct { const char *option, *value, *regen_args; } cases[] = {
            {"--chars", "00", " --changed --chars 00"},
            {"--moves", "00:norm_5lp", " --chars 00"},
            {"--all", NULL, ""},
        };
        StrList env = proc_env_current();
        proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "1");
        proc_env_set(&env, "MVC2_DEV_PATCHES", "0");
        proc_env_set(&env, "MVC2_ARMFAST", "0");
        proc_env_set(&env, "MVC2_SOUND", "1");
        proc_env_remove(&env, "MVC2_MEASURE_P2");
        ProcOptions options = {.env = (const char *const *)env.v, .nenv = env.n, .timeout_ms = 20000,
                               .kill_tree_on_close = true};
        for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
            const char *argv[] = {measure_utf8, "--repo-root", root_utf8, cases[i].option, cases[i].value};
            ProcResult result;
            char *error = NULL;
            bool ran = proc_run(argv, cases[i].value ? 5 : 4, &options, &result, &error, NULL);
            CHECK(ran);
            if (ran) {
                char *out = proc_text(result.out, result.out_len, NULL);
                StrBuf expected;
                sb_init(&expected);
                sb_printf(&expected, "fixture verified regeneration:%s\n", cases[i].regen_args);
                if (result.code != 0) fprintf(stderr, "%s%s", out, result.err);
                CHECK_INT_EQ(result.code, 0);
                CHECK(strstr(out, "fixture verified game environment and job paths; MVC2_MEASURE_P2 unset\n") != NULL);
                CHECK(strstr(out, expected.s) != NULL);
                sb_free(&expected);
                free(out);
                proc_result_free(&result);
            } else if (error) {
                fprintf(stderr, "%s\n", error);
            }
            free(error);
        }
        out_dir_cli(&options, measure_utf8, root, root_utf8, &outputs);
        cancel_cli(&options, measure_utf8, root, root_utf8, &outputs);
        strlist_free(&env);
    }

    free(job_file);
    gen_outputs_free(&outputs);
    free(game);
    free(dist);
    free(fixture);
    free(built);
    free(regen);
    free(measure_utf8);
    free(measure);
    free(bin);
    free(root_utf8);
    free(root);
}

void suite_measure(void);
void suite_measure(void)
{
    jobs_and_batches();
    parsed_and_merged_results();
    stamped_results();
    summarize();
    orchestration();
    stamped_orchestration();
    batch_note();
    regen_args();
    measurement_cli();
}
