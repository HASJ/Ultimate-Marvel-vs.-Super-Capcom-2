/* The suite pages_generated: the generator's pages equal the tracked files, and the checks that hold on every page.
 *
 * It also holds the store of pages_shared.h, which one run of gen_movelists --dump-pages fills once per process.
 *
 * test_generated_files_equal_the_tracked_ones takes a copy of the 59 shared pages, merges the tracked measured
 * results into it (tools/movelist_measured), and renders what gen_movelists writes on a full run: per character the .ml
 * of ports/port/dist/movelists, the docs/movelists/char_XX_<name>.txt and the tools/movelist_measure_jobs/char_XX.txt,
 * then docs/movelists/INDEX.md and the files of docs/movelists/mismatches. Each text is compared byte for byte with the
 * tracked file of the same path; a difference names the file and its first differing line. A tracked character file
 * that the generator does not write is a failure too. The comparison stands in for the Python cases that pin rows of
 * real pages, for the structure checks of the written files and for gen_movelists --check on a fresh out-root.
 *
 * test_page_invariants holds the whole-page checks of tools/test_movelists.py and test_routine_run.py, on the shared
 * pages as built (with no measured file, as the Python builds them):
 *   - FullPageBatchCTests.test_button_guard_never_doubles_a_pair: no PLP, KLK, KKK or PPP in any page's jobs
 *   - CommandRowTests.test_target_combos_and_unmeasurable_throws_are_skipped: every combo_ or throw_ job ends in skip
 *   - CommandRowTests.test_no_720_rotation_exists: Zangief's docs page has no 720
 *   - GeneratorTests.test_refill_gives_the_page_rows_values (test_routine_run.py): refill gives every special and
 *     hyper row of 0d and 2c its page values
 *   - SpawnRowsTests.test_every_spawn_override_cites_its_source: on the override files
 *   - FormMoveRowTests: the three rules of the measured chain rows, on the tracked measured results and jobs */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "calc_core.h"
#include "code_timing.h"
#include "frame_data.h"
#include "frame_data_cmd.h"
#include "gen_build.h"
#include "gen_build_timing.h"
#include "gen_page.h"
#include "move_catalog.h"
#include "netplay_test.h"
#include "pages_shared.h"
#include "proc.h"
#include "pyjson.h"
#include "pyre.h"
#include "rearm.h"
#include "test.h"
#include "util.h"

#include <windows.h> /* last: it defines hyper and other names the project headers use */

void suite_pages_generated(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

/* ---- the store of pages_shared.h ---- */

static struct {
    int init; /* 0 not tried, 1 ready, -1 Ryu's data could not be loaded */
    FdI64Map ref_damage;
    BounceVec bounce;
    GenBuildOptions opts;
    GenCharPage pages[GEN_ALL_CHARS];
    bool filled;                      /* the dump run has been made (store_fill) */
    signed char state[GEN_ALL_CHARS]; /* 1 loaded, -1 no page: the run failed or the build of the page failed */
} store;

void pages_shared_clear_caches(void)
{
    gen_build_timing_clear_caches();
    move_catalog_src_cache_clear();
    frame_data_cmd_caches_clear();
    frame_data_clear_source_caches();
    rearm_src_cache_clear();
    code_timing_reader_caches_clear();
}

const GenBuildOptions *pages_shared_options(void)
{
    if (!store.init) {
        FdPlDatCharData ryu;
        char *err = NULL;
        calc_root_set(test_root());
        if (frame_data_load_char_binary(test_root(), 0, NULL, &ryu, &err) != FD_OK) {
            fprintf(stderr, "pages_shared: cannot load Ryu's data: %s\n", err ? err : "");
            free(err);
            store.init = -1;
        } else {
            frame_data_damage_durations(&ryu, &store.ref_damage);
            frame_data_free(&ryu);
            c_data_parse_bounce_rules(test_root(), &store.bounce);
            store.opts.root = test_root();
            store.opts.disc = NULL;
            store.opts.ref_damage = &store.ref_damage;
            store.opts.bounce = &store.bounce;
            store.init = 1;
        }
    }
    CHECK(store.init == 1);
    return store.init == 1 ? &store.opts : NULL;
}

/* Copies every file of from that matches pattern and holds only 1 to 10 digits (and a line end) into to (made when needed): the
 * char_XX.ms files only guide gen_movelists' split of the characters between its jobs, and gen_movelists dies on a number
 * that does not fit, so a bad file is never copied in either direction. A file that cannot be read or written is skipped.
 * Each file is written whole to <file>.<pid>.tmp and moved over the old one, so two runs that share
 * <build>/suite_times/gen_ms never read half a file. */
static void copy_ms_files(const char *from, const char *to)
{
    StrList names = util_list_dir(from, "char_*.ms");
    if (names.n) util_mkdirs(to);
    for (size_t i = 0; i < names.n; i++) {
        char *a = util_path_join(from, names.v[i]), *b = util_path_join(to, names.v[i]);
        size_t len = 0, digits;
        unsigned char *data = util_read_bytes(a, &len);
        if (data) {
            size_t n = len;
            while (n && (data[n - 1] == '\n' || data[n - 1] == '\r')) n--;
            for (digits = 0; digits < n && data[digits] >= '0' && data[digits] <= '9'; digits++) {}
            if (digits == n && n >= 1 && n <= 10) {
                char *tmp = util_xmalloc(strlen(b) + 32);
                sprintf(tmp, "%s.%lu.tmp", b, (unsigned long)GetCurrentProcessId());
                if (!util_write_bytes(tmp, data, len) || !MoveFileExA(tmp, b, MOVEFILE_REPLACE_EXISTING)) DeleteFileA(tmp);
                free(tmp);
            }
        }
        free(data);
        free(a);
        free(b);
    }
    strlist_free(&names);
}

/* Fills the whole store with one parallel run of the built gen_movelists (next to the runner): `--dump-pages
 * <test_tmp>/store_<pid>_<tick> --no-measured --repo-root <root>` with its default jobs (MVC2_GEN_JOBS, which a parallel test
 * run sets for its children, else 4), then loads the pages that run wrote. The run cannot start,
 * ends past the 10 minute timeout or ends with any code but 0 and 1: no character has a page (a run that died may have left
 * a page cut off, which the page reader would die on). The run ends with 1, the code of "jobs failed" that comes after the
 * pages were written: the pages of the jobs that worked are loaded. A character with no page file, or a page whose build
 * failed ("generation failed" note), has state -1, so pages_shared_page reports it and fails a check; nothing is built in
 * process instead. The folder's name is this process's own (its id and tick, hex), so two runs that were given the same
 * MVC2_TEST_TMP never empty each other's store; it is emptied before the run, so no page of an earlier run stands in, and
 * removed after the pages are loaded. The char_XX.ms times that balance the jobs live in <build>/suite_times/gen_ms/: copied
 * into the folder before the run and, after an exit 0 or 1, back. */
static void store_fill(const char *test_chars)
{
    char *exe = util_path_join(test_build_dir(), "gen_movelists.exe");
    char name[64];
    char *dir;
    char *times = util_path_join(test_build_dir(), "suite_times/gen_ms");
    const char *argv[10];
    size_t argc = 0;
    ProcOptions opt = {0};
    ProcResult res;
    char *err = NULL;
    bool ran, loadable = false;
    store.filled = true;
    snprintf(name, sizeof name, "store_%lx_%lx", (unsigned long)GetCurrentProcessId(), (unsigned long)GetTickCount());
    dir = util_path_join(test_tmp(), name);
    np_rmtree(dir); /* a page left by an earlier run must not stand in for one that this run failed to write */
    util_mkdirs(dir);
    if (!test_chars) copy_ms_files(times, dir);
    char *exe_utf8 = proc_utf8_from_ansi(exe);
    char *dir_utf8 = proc_utf8_from_ansi(dir);
    char *root_utf8 = proc_utf8_from_ansi(test_root());
    argv[argc++] = exe_utf8;
    argv[argc++] = "--dump-pages";
    argv[argc++] = dir_utf8;
    argv[argc++] = "--no-measured";
    argv[argc++] = "--repo-root";
    argv[argc++] = root_utf8;
    if (test_chars) {
        argv[argc++] = "--chars";
        argv[argc++] = test_chars;
        argv[argc++] = "--jobs";
        argv[argc++] = "2";
    }
    opt.timeout_ms = 600000; /* 10 minutes: a hang shows its own message before the runner's share timeout */
    opt.use_show_window = true;
    opt.show_window = 7; /* SW_SHOWMINNOACTIVE; the run is also CREATE_NO_WINDOW */
    opt.kill_tree_on_close = true;
    ran = proc_run(argv, argc, &opt, &res, &err, NULL);
    free(root_utf8);
    free(dir_utf8);
    free(exe_utf8);
    if (!ran) {
        fprintf(stderr, "pages_shared: cannot run %s: %s\n", exe, err ? err : "");
        free(err);
    } else {
        if (res.code || res.timed_out || (res.err && *res.err))
            fprintf(stderr, "pages_shared: gen_movelists --dump-pages %s (exit %d%s), standard output:\n%s\n--- standard error:\n%s\n",
                    res.code || res.timed_out ? "failed" : "warned", res.code, res.timed_out ? ", timed out" : "",
                    res.out ? res.out : "", res.err ? res.err : "");
        loadable = !res.timed_out && (res.code == 0 || res.code == 1);
        proc_result_free(&res);
    }
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
        char *path = gen_outputs_char_file(dir, cid, ".json");
        store.state[cid] = -1;
        if (loadable && util_file_exists(path)) {
            store.pages[cid] = gen_page_read(path);
            if (store.pages[cid].notes.n && !strncmp(store.pages[cid].notes.v[0], "generation failed: ", 19)) {
                fprintf(stderr, "pages_shared: build_page %02x failed: %s\n", (unsigned)cid, store.pages[cid].notes.v[0] + 19);
                gen_page_free(&store.pages[cid]);
            } else {
                store.state[cid] = 1;
            }
        }
        free(path);
    }
    if (loadable && !test_chars) copy_ms_files(dir, times);
    np_rmtree(dir);
    free(times);
    free(dir);
    free(exe);
}

const GenCharPage *pages_shared_page(int cid)
{
    if (cid < 0 || cid >= GEN_ALL_CHARS) {
        fprintf(stderr, "pages_shared: no character %d\n", cid);
        CHECK(false);
        return NULL;
    }
    if (!store.filled) store_fill(NULL);
    if (store.state[cid] < 0) {
        fprintf(stderr, "pages_shared: character %02x has no page\n", (unsigned)cid);
        CHECK(false);
        return NULL;
    }
    return &store.pages[cid];
}

bool pages_shared_copy(int cid, GenCharPage *out)
{
    const GenCharPage *page = pages_shared_page(cid);
    char name[32];
    char *path;
    if (!page) return false;
    snprintf(name, sizeof name, "pages_shared_%02x.json", (unsigned)cid);
    path = util_path_join(test_tmp(), name);
    gen_page_write(page, path);
    *out = gen_page_read(path);
    remove(path);
    free(path);
    return true;
}

void pages_shared_check_fresh_row(int cid, const char *mid, const char *hit, const char *blk)
{
    const GenBuildOptions *opts = pages_shared_options();
    bool run = gen_build_routine_run_enabled();
    GenCharPage page;
    char *err = NULL;
    bool ok;
    if (!opts) return;
    calc_root_set(test_root());
    gen_build_set_src_root(test_root());
    gen_build_set_routine_run(true);
    pages_shared_clear_caches();
    ok = gen_build_page(opts, cid, NULL, NULL, NULL, &page, &err);
    if (!ok) fprintf(stderr, "pages_shared: build_page %02x failed: %s\n", (unsigned)cid, err ? err : "");
    free(err);
    CHECK(ok);
    if (ok) {
        const GenRow *r = pages_shared_row(&page, mid);
        const PyJson *jh = r && r->computed ? pyjson_obj_get(r->computed, "hit") : NULL;
        const PyJson *jb = r && r->computed ? pyjson_obj_get(r->computed, "blk") : NULL;
        if (!r) fprintf(stderr, "pages_shared: %02x has no row %s\n", (unsigned)cid, mid);
        CHECK(r != NULL);
        CHECK(jh && pyjson_type(jh) == PYJSON_STRING);
        CHECK(jb && pyjson_type(jb) == PYJSON_STRING);
        if (jh && jb && pyjson_type(jh) == PYJSON_STRING && pyjson_type(jb) == PYJSON_STRING) {
            CHECK_STR_EQ(pyjson_get_str(jh), hit);
            CHECK_STR_EQ(pyjson_get_str(jb), blk);
        }
        gen_page_free(&page);
    }
    pages_shared_clear_caches();
    gen_build_set_routine_run(run);
}

const GenRow *pages_shared_row(const GenCharPage *page, const char *move_id)
{
    for (size_t i = 0; page && i < page->rows.n; i++)
        if (!strcmp(page->rows.v[i].move_id, move_id)) return &page->rows.v[i];
    return NULL;
}

/* ---- the generated files against the tracked ones ---- */

/* the line of text that starts at s and ends before its \n or the end, cut to 160 bytes for the report */
static int line_len(const char *s, const char *end)
{
    const char *e = s;
    while (e < end && *e != '\n') e++;
    return (int)(e - s > 160 ? 160 : e - s);
}

static void report_difference(const char *path, const char *got, size_t got_len, const char *want)
{
    const char *a = want, *a_end = want + strlen(want), *b = got, *b_end = got + got_len;
    size_t line = 1;
    for (;;) {
        const char *na = a, *nb = b;
        while (na < a_end && *na != '\n') na++;
        while (nb < b_end && *nb != '\n') nb++;
        if (na - a != nb - b || memcmp(a, b, (size_t)(na - a)) || (na < a_end) != (nb < b_end)) break;
        if (na >= a_end) break;
        a = na + 1, b = nb + 1, line++;
    }
    fprintf(stderr, "pages_generated: %s differs from the generator's text at line %zu\n", path, line);
    if (a < a_end) fprintf(stderr, "  generated: %.*s\n", line_len(a, a_end), a);
    else fprintf(stderr, "  generated: (the end of the text)\n");
    if (b < b_end) fprintf(stderr, "  tracked:   %.*s\n", line_len(b, b_end), b);
    else fprintf(stderr, "  tracked:   (the end of the file)\n");
}

/* the tracked file at path holds exactly want; name is the file's name, recorded in written */
static void compare_file(const char *path, const char *want, StrMap *written)
{
    size_t len = 0;
    unsigned char *got = util_read_bytes(path, &len);
    bool same = got && len == strlen(want) && !memcmp(got, want, len);
    if (!got) fprintf(stderr, "pages_generated: %s is not tracked or cannot be read\n", path);
    else if (!same) report_difference(path, (const char *)got, len, want);
    CHECK(same);
    smap_set(written, path, smap_val_i(1));
    free(got);
}

/* every tracked file of folder that matches pattern is one the generator writes */
static void check_no_stale(const char *folder, const char *pattern, const StrMap *written)
{
    StrList names = util_list_dir(folder, pattern);
    CHECK(names.n > 0);
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(folder, names.v[i]);
        bool ok = smap_get(written, path, NULL);
        if (!ok) fprintf(stderr, "pages_generated: %s is tracked but the generator does not write it\n", path);
        CHECK(ok);
        free(path);
    }
    strlist_free(&names);
}

static void compare_and_free(const char *path, char *want, StrMap *written)
{
    compare_file(path, want, written);
    free(want);
}

static void test_generated_files_equal_the_tracked_ones(void)
{
    GenPages pages = {0};
    GenOutputs outs = gen_outputs_under(test_root());
    char *mm_dir = util_path_join(outs.docs_dir, "mismatches");
    StrMap written;
    PyJson *mismatches = NULL;
    bool all = true;

    smap_init(&written);
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
        GenCharPage copy;
        if (!pages_shared_copy(cid, &copy)) {
            all = false;
            continue;
        }
        VEC_PUSH(&pages, copy);
    }
    if (all) {
        GenMeasurements measured = gen_merge_parse_measured(outs.measured);
        const GenBuildOptions *opts = pages_shared_options();
        CHECK(measured.n > 0);
        /* the outcomes against an opponent in the air and lying down, as gen_movelists's fill_air_outcomes adds them
           to every page that has such a measurement before the merge */
        for (size_t i = 0; opts && i < pages.n; i++) {
            GenCharPage *page = &pages.v[i];
            bool wanted = false, wanted_down = false;
            char *error = NULL;
            for (size_t j = 0; j < measured.n; j++) {
                const GenMeasured *m = &measured.v[j];
                if (m->char_id != page->char_id) continue;
                wanted = wanted || (m->air && *m->air && strcmp(m->air, "-"));
                wanted_down = wanted_down || (m->down && *m->down && strcmp(m->down, "-"));
            }
            calc_root_set(test_root());
            pages_shared_clear_caches();
            if ((wanted && !gen_build_air_outcomes(opts, page, &error)) ||
                (wanted_down && !gen_build_down_outcomes(opts, page, &error))) {
                fprintf(stderr, "pages_generated: %02x: the outcomes were not worked out: %s\n",
                        (unsigned)page->char_id, error ? error : "");
                CHECK(false);
            }
            free(error);
        }
        mismatches = gen_merge_measured(&pages, &measured);
        gen_merge_measurements_free(&measured);
        for (size_t i = 0; i < pages.n; i++) {
            const GenCharPage *page = &pages.v[i];
            char *slug = gen_page_slug(page), *path;
            StrBuf suffix;
            path = gen_outputs_char_file(outs.ml_dir, page->char_id, ".ml");
            compare_and_free(path, gen_render_ml(page), &written);
            free(path);
            sb_init(&suffix);
            sb_printf(&suffix, "_%s.txt", slug);
            path = gen_outputs_char_file(outs.docs_dir, page->char_id, suffix.s);
            compare_and_free(path, gen_render_txt(page), &written);
            free(path);
            sb_free(&suffix);
            free(slug);
            path = gen_outputs_char_file(outs.jobs, page->char_id, ".txt");
            compare_and_free(path, gen_render_jobs(page), &written);
            free(path);
        }
        {
            char *path = util_path_join(outs.docs_dir, "INDEX.md");
            compare_and_free(path, gen_render_index(&pages, NULL), &written);
            free(path);
        }
        {
            PyJson *files = gen_render_mismatch_files(mismatches);
            for (size_t i = 0; i < pyjson_obj_len(files); i++) {
                char *path = util_path_join(mm_dir, pyjson_obj_key(files, i));
                compare_file(path, pyjson_get_str(pyjson_obj_val(files, i)), &written);
                free(path);
            }
            pyjson_free(files);
        }
        check_no_stale(outs.ml_dir, "char_*.ml", &written);
        check_no_stale(outs.docs_dir, "char_*.txt", &written);
        check_no_stale(outs.jobs, "char_*.txt", &written);
        check_no_stale(mm_dir, "*", &written);
    }
    pyjson_free(mismatches);
    gen_pages_free(&pages);
    smap_free(&written);
    free(mm_dir);
    gen_outputs_free(&outs);
}

/* ---- the checks that hold on every page ---- */

static bool has_tok(const char *text, const char *tok)
{
    StrList parts = util_py_split(text, ",");
    bool found = false;
    for (size_t i = 0; i < parts.n && !found; i++) found = !strcmp(parts.v[i], tok);
    strlist_free(&parts);
    return found;
}

static void check_jobs(int cid, const char *jobs)
{
    static const char *const doubled[] = {"PLP", "KLK", "KKK", "PPP"};
    StrList lines = util_py_splitlines(jobs, false);
    for (size_t k = 0; k < N_OF(doubled); k++) {
        bool ok = strstr(jobs, doubled[k]) == NULL;
        if (!ok) fprintf(stderr, "pages_generated: %02x: a job holds %s\n", (unsigned)cid, doubled[k]);
        CHECK(ok);
    }
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (f.n > 1 && (util_startswith(f.v[1], "combo_") || util_startswith(f.v[1], "throw_"))) {
            bool ok = !strcmp(f.v[f.n - 1], "skip");
            if (!ok) fprintf(stderr, "pages_generated: %02x: not skipped: %s\n", (unsigned)cid, lines.v[i]);
            CHECK(ok);
        }
        strlist_free(&f);
    }
    strlist_free(&lines);
}

static void check_refill(int cid, const GenCharPage *page)
{
    const GenBuildOptions *opts = pages_shared_options();
    FdPlDatCharData data;
    char *err = NULL;
    bool run = gen_build_routine_run_enabled();
    if (!opts) return;
    if (frame_data_load_char_binary(test_root(), cid, NULL, &data, &err) != FD_OK) {
        fprintf(stderr, "pages_generated: load_char_binary %02x failed: %s\n", (unsigned)cid, err ? err : "");
        free(err);
        CHECK(false);
        return;
    }
    gen_build_set_routine_run(true);
    for (size_t i = 0; i < page->rows.n; i++) {
        const GenRow *row = &page->rows.v[i];
        const PyJson *kind = row->recipe ? pyjson_obj_get(row->recipe, "kind") : NULL;
        GenRow again = {0};
        bool ok;
        if (!kind || pyjson_type(kind) != PYJSON_STRING) continue;
        if (strcmp(pyjson_get_str(kind), "spec") && strcmp(pyjson_get_str(kind), "hyper")) continue;
        err = NULL;
        ok = gen_build_refill(opts, &data, row, &again, &err);
        if (!ok) fprintf(stderr, "pages_generated: %02x %s: refill failed: %s\n", (unsigned)cid, row->move_id,
                         err ? err : "");
        free(err);
        CHECK(ok);
        if (ok) {
            CHECK_STR_EQ(again.st, row->st);
            CHECK_STR_EQ(again.act, row->act);
            CHECK_STR_EQ(again.rec, row->rec);
            CHECK_STR_EQ(again.hit, row->hit);
            CHECK_STR_EQ(again.blk, row->blk);
        }
        gen_row_free(&again);
    }
    gen_build_set_routine_run(run);
    frame_data_free(&data);
    pages_shared_clear_caches();
}

static void check_spawn_sources(void)
{
    PyRe *re = pyre_cached("(?:s_pl[0-9a-f]{2}|(?:shl|pls)[0-9a-f]{2}_[0-9a-f]{2})\\.c:\\d+", 0);
    int found = 0;
    char *dir = move_catalog_override_dir(test_root());
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
        PyJson *ov = move_catalog_load_overrides(dir, cid);
        const PyJson *moves = pyjson_obj_get(ov, "moves");
        for (size_t i = 0; moves && pyjson_type(moves) == PYJSON_OBJECT && i < pyjson_obj_len(moves); i++) {
            const PyJson *mo = pyjson_obj_val(moves, i);
            const PyJson *sp = mo && pyjson_type(mo) == PYJSON_OBJECT ? pyjson_obj_get(mo, "spawn") : NULL;
            const PyJson *src;
            PyReMatch *m;
            if (!sp || pyjson_type(sp) != PYJSON_OBJECT) continue;
            src = pyjson_obj_get(sp, "source");
            m = src && pyjson_type(src) == PYJSON_STRING ? pyre_search(re, pyjson_get_str(src), 0, PYRE_END) : NULL;
            if (!m) fprintf(stderr, "pages_generated: %02x %s: the spawn override cites no source\n", (unsigned)cid,
                            pyjson_obj_key(moves, i));
            found++;
            CHECK(m != NULL);
            pyre_match_free(m);
        }
        pyjson_free(ov);
    }
    free(dir);
    CHECK(found > 0);
}

typedef VEC(StrList) Rows;

static void rows_free(Rows *rows)
{
    for (size_t i = 0; i < rows->n; i++) strlist_free(&rows->v[i]);
    VEC_FREE(rows);
}

/* the RES lines of tools/movelist_measured, each split on tabs and padded with 11 empty fields */
static Rows measured_rows(void)
{
    char *dir = util_path_join(test_root(), "tools/movelist_measured");
    GenCharIds ids = gen_outputs_char_files(dir, ".txt");
    Rows rows = {0};
    for (size_t i = 0; i < ids.n; i++) {
        char *path = gen_outputs_char_file(dir, ids.v[i], ".txt");
        char *text = util_read_text(path);
        StrList lines = util_py_splitlines(text ? text : "", false);
        for (size_t k = 0; k < lines.n; k++) {
            if (!util_startswith(lines.v[k], "RES\t")) continue;
            StrList f = util_py_split(lines.v[k], "\t");
            for (int pad = 0; pad < 11; pad++) strlist_push(&f, "");
            VEC_PUSH(&rows, f);
        }
        strlist_free(&lines);
        free(text);
        free(path);
    }
    VEC_FREE(&ids);
    free(dir);
    return rows;
}

static char *join_key(const char *a, const char *b)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\t%s", a, b);
    return sb_take(&sb);
}

/* the (char, key) of the tracked air chain jobs: MP or MK in the buttons, air: or air_fwd: in the setup */
static void air_chain_jobs(StrMap *air_chain)
{
    char *dir = util_path_join(test_root(), "tools/movelist_measure_jobs");
    GenCharIds ids = gen_outputs_char_files(dir, ".txt");
    char *cur = util_xstrdup("");
    for (size_t i = 0; i < ids.n; i++) {
        char *path = gen_outputs_char_file(dir, ids.v[i], ".txt");
        char *text = util_read_text(path);
        StrList lines = util_py_splitlines(text ? text : "", false);
        for (size_t k = 0; k < lines.n; k++) {
            StrList f = util_py_split(lines.v[k], "\t");
            if (f.n > 1 && !strcmp(f.v[0], "CHAR")) {
                free(cur);
                cur = util_xstrdup(f.v[1]);
            } else if (f.n > 5 && !strcmp(f.v[0], "JOB") && (strstr(f.v[3], "MP") || strstr(f.v[3], "MK")) &&
                       (strstr(f.v[5], "air:") || strstr(f.v[5], "air_fwd:"))) {
                char *key = join_key(cur, f.v[1]);
                smap_set(air_chain, key, smap_val_i(1));
                free(key);
            }
            strlist_free(&f);
        }
        strlist_free(&lines);
        free(text);
        free(path);
    }
    free(cur);
    VEC_FREE(&ids);
    free(dir);
}

static void check_measured_chain_rows(void)
{
    Rows rows = measured_rows();
    StrMap air_chain;
    size_t until_land = 0, unproven_pass = 0, n = 0, bad1 = 0, bad2 = 0;
    bool unproven = false;

    CHECK(rows.n > 0);
    smap_init(&air_chain);
    air_chain_jobs(&air_chain);
    for (size_t i = 0; i < rows.n; i++) {
        const StrList *f = &rows.v[i];
        bool ok = !strcmp(f->v[3], "OK"), st_none = !strcmp(f->v[4], "0") || !strcmp(f->v[4], "-");
        bool no_adv = !strcmp(f->v[8], "-") && !strcmp(f->v[9], "-");
        char *key = join_key(f->v[1], f->v[2]);
        bool in = smap_get(&air_chain, key, NULL);
        free(key);
        /* test_no_chained_normal_is_marked_as_lasting_until_the_landing */
        if (has_tok(f->v[10], "until_land") && has_tok(f->v[10], "chain")) until_land++;
        /* test_no_measured_chain_row_is_an_unproven_pass */
        if (ok && has_tok(f->v[10], "chain") && st_none && no_adv) unproven_pass++;
        /* test_an_air_chain_row_is_ok_only_with_a_measured_column */
        if (!in) continue;
        n++;
        /* an airborne dummy (tm_air_dummy_chain, tag air_dummy) proves only the chained normal's startup: hit and block stay '-' */
        if (ok && no_adv && !(has_tok(f->v[10], "air_dummy") && strcmp(f->v[4], "-") != 0 && strcmp(f->v[4], "0") != 0)) bad1++;
        if (ok && st_none && !has_tok(f->v[10], "keep_st")) bad2++;
        /* since the airborne dummy no air chain row stays unproven for want of one (v0.6.50.50.0) */
        if (!strcmp(f->v[3], "RANGE_UNPROVEN") && util_startswith(f->v[10], "chain_not_air")) unproven = true;
    }
    CHECK_INT_EQ((int64_t)until_land, 0);
    CHECK_INT_EQ((int64_t)unproven_pass, 0);
    CHECK(n > 50);
    CHECK_INT_EQ((int64_t)bad1, 0);
    CHECK_INT_EQ((int64_t)bad2, 0);
    CHECK(!unproven);
    smap_free(&air_chain);
    rows_free(&rows);
}

static void test_page_invariants(void)
{
    for (int cid = 0; cid < GEN_ALL_CHARS; cid++) {
        const GenCharPage *page = pages_shared_page(cid);
        char *text;
        if (!page) continue;
        text = gen_render_jobs(page);
        check_jobs(cid, text);
        free(text);
        if (cid == 0x01) {
            text = gen_render_txt(page);
            CHECK(strstr(text, "720") == NULL);
            free(text);
        }
        if (cid == 0x0D || cid == 0x2C) check_refill(cid, page);
    }
    check_spawn_sources();
    check_measured_chain_rows();
}

/* Run the real generator in a fresh copy of the runner, since the normal store is populated once per process. */
static void pages_store_failure_helper(bool partial)
{
    store_fill(partial ? "00,05" : "00");
    bool missing = pages_shared_page(0) == NULL;
    bool other_loaded = !partial || pages_shared_page(5) != NULL;
    exit(missing && other_loaded && test_failures == 1 ? 0 : 2);
}

static void test_pages_store_failure(void)
{
    char exe[MAX_PATH * 2];
    DWORD len = GetModuleFileNameA(NULL, exe, sizeof exe);
    CHECK(len && len < sizeof exe);
    if (!len || len >= sizeof exe) return;
    char *exe_utf8 = proc_utf8_from_ansi(exe);
    StrList env = proc_env_current();
    proc_env_set(&env, "MVC2_GEN_TEST_FAIL_CHAR", "00");
    ProcOptions opt = {.env = (const char *const *)env.v, .nenv = env.n, .timeout_ms = 60000, .kill_tree_on_close = true};
    const struct { const char *flag, *exit_text; } cases[] = {
        {"--pages-store-partial-helper", "failed (exit 1)"},
        {"--pages-store-fatal-helper", "failed (exit 2)"},
    };
    for (size_t i = 0; i < N_OF(cases); i++) {
        const char *argv[] = {exe_utf8, "pages_generated", cases[i].flag};
        ProcResult res;
        char *error = NULL;
        bool ran = proc_run(argv, N_OF(argv), &opt, &res, &error, NULL);
        CHECK(ran);
        if (ran) {
            if (res.code || res.timed_out) fprintf(stderr, "%s%s", res.out, res.err);
            CHECK(!res.timed_out);
            CHECK_INT_EQ(res.code, 0);
            CHECK(strstr(res.err, cases[i].exit_text) != NULL);
            CHECK(strstr(res.err, "pages_shared: character 00 has no page") != NULL);
            proc_result_free(&res);
        } else if (error) {
            fprintf(stderr, "%s\n", error);
        }
        free(error);
    }
    strlist_free(&env);
    free(exe_utf8);
}

static void test_parallel_dump_with_ansi_paths(void)
{
    bool cp1252 = GetACP() == 1252;
    char *dir = util_path_join(test_tmp(), cp1252 ? "parallel g\xe9n\xe9ration" : "parallel generation");
    char *source = util_path_join(test_build_dir(), "gen_movelists.exe");
    char *exe = util_path_join(dir, "gen_movelists.exe");
    char *dump = util_path_join(dir, "pages");
    bool ready = util_mkdirs(dir) && CopyFileA(source, exe, FALSE);
    CHECK(ready);
    if (ready) {
        char *exe_utf8 = proc_utf8_from_ansi(exe);
        char *dir_utf8 = proc_utf8_from_ansi(dir);
        char *dump_utf8 = proc_utf8_from_ansi(dump);
        char *root_utf8 = proc_utf8_from_ansi(test_root());
        StrList env = proc_env_current();
        proc_env_set(&env, "TEMP", dir_utf8);
        proc_env_set(&env, "TMP", dir_utf8);
        proc_env_remove(&env, "MVC2_GEN_TEST_FAIL_CHAR");
        ProcOptions opt = {.env = (const char *const *)env.v, .nenv = env.n, .timeout_ms = 60000,
                           .kill_tree_on_close = true};
        const char *argv[] = {exe_utf8, "--dump-pages", dump_utf8, "--chars", "00,05", "--jobs", "2",
                              "--repo-root", root_utf8, "--no-measured"};
        ProcResult res;
        char *error = NULL;
        bool ran = proc_run(argv, N_OF(argv), &opt, &res, &error, NULL);
        CHECK(ran);
        if (ran) {
            if (res.code || res.timed_out) fprintf(stderr, "%s%s", res.out, res.err);
            CHECK(!res.timed_out);
            CHECK_INT_EQ(res.code, 0);
            proc_result_free(&res);
        } else if (error) {
            fprintf(stderr, "%s\n", error);
        }
        char *first = gen_outputs_char_file(dump, 0, ".json");
        char *second = gen_outputs_char_file(dump, 5, ".json");
        CHECK(util_file_exists(first));
        CHECK(util_file_exists(second));
        free(first);
        free(second);
        free(error);
        strlist_free(&env);
        free(root_utf8);
        free(dump_utf8);
        free(dir_utf8);
        free(exe_utf8);
    }
    free(dump);
    free(exe);
    free(source);
    free(dir);
}

void suite_pages_generated(void)
{
    if (__argc == 3 && !strcmp(__argv[2], "--pages-store-partial-helper")) pages_store_failure_helper(true);
    if (__argc == 3 && !strcmp(__argv[2], "--pages-store-fatal-helper")) pages_store_failure_helper(false);
    test_pages_store_failure();
    test_parallel_dump_with_ansi_paths();
    calc_root_set(test_root());
    gen_build_set_src_root(test_root());
    test_generated_files_equal_the_tracked_ones();
    test_page_invariants();
    pages_shared_clear_caches();
}
