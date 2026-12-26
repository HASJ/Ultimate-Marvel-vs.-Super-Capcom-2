/* Frame-data measurement CLI. The batch runner starts the game only during a measurement.
 *
 * Without --out-dir the rows measured are merged into tools/movelist_measured/char_XX.txt and the movelist pages are
 * regenerated (unless --no-gen). With --out-dir DIR only this run's rows are written, one char_XX.txt per character
 * under DIR (made if missing; a measured character's earlier file there is replaced), and nothing in the repository
 * is written or regenerated (gen_merge_parse_measured of measure_results_path reads such a file).
 * --p2 A,B,C sets MVC2_MEASURE_P2 (player 2's team, three hex ids 00 to 3a) for the game it starts, and --p1 A,B sets
 * MVC2_MEASURE_P1_PARTNERS (player 1's two partners).
 * --dist DIR is the folder of the game to start, in place of ports/build-dist: with one each, runs side by side do not
 * write over each other's files (mvc2_test gives each part such a folder, lib/game_run.h).
 * --cancel-file PATH: while the batches run the tool looks for PATH (before each batch, and while the game runs);
 * once it exists the game is stopped, no further batch starts, nothing is written or regenerated, and the tool
 * prints CANCELLED and exits with code 3. After the "measured " line it is no longer looked for. */
#include "measure.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "mod_version.h"
#include "proc.h"
#include "span.h"

typedef struct {
    const char *chars, *moves, *root, *out_dir, *p1_spec, *p2_spec, *dist, *cancel_file;
    char p1[6], p2[9]; /* --p1, --p2, as "00,27" and "03,05,27" */
    int64_t batch, timeout;
    bool all, no_gen;
} Options;

static const char *const usage =
    "usage: measure_movelists (--chars IDS | --all | --moves KEYS)\n"
    "                         [--batch N] [--timeout SECONDS] [--no-gen]\n"
    "                         [--out-dir DIR] [--p1 A,B] [--p2 A,B,C] [--cancel-file PATH]\n"
    "                         [--repo-root DIR] [--dist DIR]\n";

static bool parse_args(int argc, char **argv, Options *opt)
{
    opt->batch = MEASURE_DEFAULT_BATCH;
    opt->timeout = MEASURE_DEFAULT_TIMEOUT;
    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--all")) {
            opt->all = true;
            continue;
        }
        if (!strcmp(arg, "--no-gen")) {
            opt->no_gen = true;
            continue;
        }
        const char *eq = strchr(arg, '=');
        size_t len = eq ? (size_t)(eq - arg) : strlen(arg);
        const char *value = eq ? eq + 1 : i + 1 < argc ? argv[i + 1] : NULL;
        if (!value || (!eq && util_startswith(value, "--"))) return false;
        const struct { const char *name; const char **target; } strings[] = {
            {"--chars", &opt->chars}, {"--moves", &opt->moves},
            {"--repo-root", &opt->root}, {"--out-dir", &opt->out_dir},
            {"--p2", &opt->p2_spec}, {"--cancel-file", &opt->cancel_file},
            {"--p1", &opt->p1_spec}, {"--dist", &opt->dist},
        };
        bool matched = false;
        for (size_t n = 0; n < sizeof strings / sizeof *strings; n++) {
            if (strlen(strings[n].name) != len || strncmp(arg, strings[n].name, len)) continue;
            *strings[n].target = value;
            matched = true;
            break;
        }
        if (!matched && len == 7 && !strncmp(arg, "--batch", len))
            matched = util_py_int(value, 10, &opt->batch);
        if (!matched && len == 9 && !strncmp(arg, "--timeout", len))
            matched = util_py_int(value, 10, &opt->timeout);
        if (!matched) return false;
        if (!eq) i++;
    }
    if (opt->out_dir && !*opt->out_dir) return false;
    if (opt->cancel_file && !*opt->cancel_file) return false;
    if (opt->dist && !*opt->dist) return false;
    if (opt->p1_spec && !measure_parse_partners(opt->p1_spec, opt->p1)) return false;
    if (opt->p2_spec && !measure_parse_team(opt->p2_spec, opt->p2)) return false;
    return (opt->chars != NULL) + (opt->moves != NULL) + opt->all == 1;
}

static bool select_characters(const Options *opt, const char *jobs, MeasureGroups *moves, GenCharIds *chars)
{
    if (!opt->moves) {
        *chars = opt->all ? gen_outputs_char_files(jobs, ".txt") : gen_page_parse_chars(opt->chars);
        return true;
    }

    char *error = NULL;
    if (!measure_parse_moves(opt->moves, moves, &error)) {
        fprintf(stderr, "FAIL %s\n", error);
        free(error);
        return false;
    }
    for (size_t i = 0; i < moves->n; i++) VEC_PUSH(chars, moves->v[i].char_id);
    MeasureGroups jobs_by_char;
    if (!measure_read_jobs(jobs, chars, &jobs_by_char, &error)) {
        fprintf(stderr, "FAIL %s\n", error);
        free(error);
        return false;
    }
    StrList unknown = {0};
    MeasureGroups selected = measure_select_moves(&jobs_by_char, moves, &unknown);
    measure_groups_free(&selected);
    measure_groups_free(&jobs_by_char);
    bool valid = chars->n && !unknown.n;
    if (!chars->n) {
        fputs("FAIL --moves names no key\n", stderr);
    } else if (unknown.n) {
        char *keys = strlist_join(&unknown, ", ");
        fprintf(stderr, "FAIL no JOB line in movelist_measure_jobs for %s\n", keys);
        free(keys);
    }
    strlist_free(&unknown);
    return valid;
}

/* gen_movelists.main(["--repo-root", root, "--out-root", root] + extra), extra from measure_regen_args */
static int regenerate(const char *root, const StrList *extra)
{
    char *root_utf8 = proc_utf8_from_ansi(root);
    const char *base[] = {"gen_movelists.exe", "--repo-root", root_utf8, "--out-root", root_utf8};
    size_t base_count = sizeof base / sizeof *base;
    size_t argc = base_count + extra->n;
    const char **args = util_xcalloc(argc, sizeof *args);
    memcpy(args, base, sizeof base);
    for (size_t i = 0; i < extra->n; i++) args[base_count + i] = extra->v[i];
    ProcResult child;
    char *error = NULL;
    fflush(stdout);
    span_begin("measure.gen_after");
    bool ran = proc_run(args, argc, NULL, &child, &error, NULL);
    span_end();
    free(args);
    free(root_utf8);
    if (!ran) {
        fprintf(stderr, "FAIL %s\n", error);
        free(error);
        return 2;
    }
    /* The captured child streams already use Windows line endings. */
    char *out = proc_text(child.out, child.out_len, NULL);
    char *err = proc_text(child.err, child.err_len, NULL);
    fputs(out, stdout);
    fputs(err, stderr);
    free(out);
    free(err);
    int code = child.code;
    proc_result_free(&child);
    return code;
}

static void print_missing(const char *path, const char *hint)
{
    char *windows = util_xstrdup(path);
    for (char *p = windows; *p; p++) if (*p == '/') *p = '\\';
    fprintf(stderr, "FAIL %s is missing: %s\n", windows, hint);
    free(windows);
}

/* --out-dir: this run's rows alone, under DIR. A measured character's earlier file there goes first, so a character
 * that gave no rows this time has no file rather than an older run's. */
static int write_out_dir(const char *dir, const MeasureRun *run, size_t requested)
{
    for (size_t i = 0; i < run->measured.n; i++) {
        char *path = measure_results_path(dir, run->measured.v[i]);
        bool removed = !remove(path) || errno == ENOENT;
        if (!removed) fprintf(stderr, "FAIL cannot replace %s\n", path);
        free(path);
        if (!removed) return 2;
    }
    StrList written = measure_write_results(dir, &run->rows);
    strlist_free(&written);
    printf("measured %zu rows for %zu characters; --out-dir now holds %zu\n", run->rows.n, requested, run->rows.n);
    for (size_t i = 0; i < run->problems.n; i++) printf("PROBLEM %s\n", run->problems.v[i]);
    return run->problems.n ? 1 : 0;
}

static int run_measurement(const Options *opt, const char *root, const char *dist, const GenOutputs *outs)
{
    MeasureGroups moves = {0};
    GenCharIds chars = {0};
    int status = 2;
    if (!select_characters(opt, outs->jobs, &moves, &chars)) goto done;
    if (opt->out_dir && !util_mkdirs(opt->out_dir)) {
        fprintf(stderr, "FAIL cannot make the folder %s\n", opt->out_dir);
        goto done;
    }
    MeasureGameOptions game = {.p2 = opt->p2_spec ? opt->p2 : NULL, .p1 = opt->p1_spec ? opt->p1 : NULL, .cancel_file = opt->cancel_file};
    MeasureRun run = measure_run(&chars, dist, outs->jobs, opt->batch, opt->timeout, measure_run_batch,
                                 &game, opt->moves ? &moves : NULL, opt->cancel_file);
    if (run.cancelled) { /* nothing of this run is written */
        puts("CANCELLED");
        fflush(stdout);
        measure_run_free(&run);
        status = 3;
        goto done;
    }
    if (opt->out_dir) {
        status = write_out_dir(opt->out_dir, &run, chars.n);
        measure_run_free(&run);
        goto done;
    }
    MeasureResults old = measure_read_results(outs->measured);
    MeasureResults merged = opt->moves ? measure_merge_moves(&old, &run.rows) : measure_merge_results(&old, &run.rows);
    if (run.rows.n) {
        StrList written = measure_write_results(outs->measured, &merged);
        strlist_free(&written);
    }
    printf("measured %zu rows for %zu characters; movelist_measured now holds %zu\n", run.rows.n, chars.n, merged.n);
    for (size_t i = 0; i < run.problems.n; i++) printf("PROBLEM %s\n", run.problems.v[i]);
    status = run.problems.n ? 1 : 0;
    if (!opt->no_gen && run.rows.n) {
        StrList extra = measure_regen_args(opt->moves != NULL, opt->all, &run.measured);
        int generated = regenerate(root, &extra);
        strlist_free(&extra);
        if (generated) status = generated;
    }
    measure_results_free(&merged);
    measure_results_free(&old);
    measure_run_free(&run);

done:
    VEC_FREE(&chars);
    measure_groups_free(&moves);
    return status;
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
            fputs(usage, stdout);
            return 0;
        }
    }
    Options opts = {0};
    if (!parse_args(argc, argv, &opts)) {
        fputs(usage, stderr);
        return 2;
    }
    char *found_root = NULL;
    const char *root = opts.root;
    if (!root) {
        found_root = mod_version_find_root(".");
        if (!found_root) util_die("no repository found above the current directory");
        root = found_root;
    }
    GenOutputs outs = gen_outputs_under(root);
    char *dist = opts.dist ? util_xstrdup(opts.dist) : util_path_join(root, "ports/build-dist");
    char *exe = util_path_join(dist, MEASURE_EXE);

    int status = 2;
    if (!util_file_exists(exe)) {
        print_missing(exe, opts.dist ? "--dist names no folder with the game" : "build and install the port first");
    } else if (!util_file_exists(outs.jobs)) {
        print_missing(outs.jobs, "run tools/c/build/gen_movelists first");
    } else {
        status = run_measurement(&opts, root, dist, &outs);
    }
    free(exe);
    free(dist);
    gen_outputs_free(&outs);
    free(found_root);
    return status;
}
