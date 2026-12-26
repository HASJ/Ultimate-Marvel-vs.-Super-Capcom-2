/* test_probe: see test_probe.h. */
#include "test_probe.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "build_inputs.h"
#include "game_data.h"
#include "game_run.h"
#include "measure.h"
#include "netplay_test.h"
#include "sha256.h"
#include "test_files.h"
#include "test_inputs.h"
#include "test_run.h"
#include "test_store.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define PART "game"
#define JOBS "jobs.txt"
#define ROWS "out.txt"
/* The safety net by the clock, for what neither limit of processor time sees: far more than 25 s of work take on a PC
 * that gives the game a thirtieth of a processor. */
#define WALL_MS (15UL * 60 * 1000)
#define WALL_LONG_MS (4UL * 60 * 60 * 1000)

typedef struct {
    const TestProbeOptions *o;
    TestStore *store;
    TestTree *tree; /* of the build's folder */
    char *dist, *patch; /* patch: the one the build's list names; NULL without a list */
    unsigned char *jobs;
    size_t njobs_bytes, njobs;
    char p1[6], p2[9]; /* player 1's partners, player 2's team */
    StrList env;       /* the settings beyond the standard ones */
    StrList args;      /* the game's arguments */
    char *command;     /* the run in one line, for the record */
    unsigned long limit_ms;
    char asked[32]; /* test_run_asked */
} Probe;

/* ---- what is asked ---- */

/* The standard partners of player 1 (training_measure_run_cli). */
static const char *partners_of(int id)
{
    return id == 0x00 ? "05,27" : id == 0x27 ? "00,06" : "00,27";
}

/* Reads the job file: how many jobs, and whose. A message when it cannot be used. */
static char *read_jobs(Probe *p, StrList *ids)
{
    char *text;
    StrList lines;
    int64_t id = -1;
    p->jobs = util_read_bytes_utf8(p->o->jobs, &p->njobs_bytes);
    if (!p->jobs) return test_files_format("the job file %s cannot be read", p->o->jobs);
    text = util_xstrndup((char *)p->jobs, p->njobs_bytes);
    lines = util_py_splitlines(text, false);
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        if (strcmp(f.v[0], "CHAR") == 0 && f.n > 1 && util_py_int(f.v[1], 16, &id)) {
            /* the character of the lines after it */
        } else if (strcmp(f.v[0], "JOB") == 0 && id >= 0) {
            char hex[8];
            bool known = false;
            snprintf(hex, sizeof hex, "%02x", (unsigned)id & 0xff);
            for (size_t k = 0; k < ids->n; k++) known |= strcmp(ids->v[k], hex) == 0;
            if (!known) strlist_push(ids, hex);
            p->njobs++;
        }
        strlist_free(&f);
    }
    if (!lines.n || strcmp(lines.v[0], "MVC2MJOB 1") != 0 || !p->njobs) {
        strlist_free(&lines);
        free(text);
        return test_files_format("%s is no job file with a job in it (MVC2MJOB 1, a CHAR line, JOB lines)", p->o->jobs);
    }
    strlist_free(&lines);
    free(text);
    return NULL;
}

static char *set_teams(Probe *p, const StrList *ids)
{
    const char *slash = p->o->teams ? strchr(p->o->teams, '/') : NULL;
    if (p->o->teams) {
        char *first = test_files_format("0,%.*s", slash ? (int)(slash - p->o->teams) : 0, p->o->teams), three[9];
        bool ok = slash && measure_parse_team(first, three) && measure_parse_team(slash + 1, p->p2);
        free(first);
        if (!ok) return test_files_format("--teams %s: player 1's two partners, '/', player 2's three, as ids: 00,27/00,05,27", p->o->teams);
        snprintf(p->p1, sizeof p->p1, "%s", three + 3);
        return NULL;
    }
    snprintf(p->p1, sizeof p->p1, "%s", ids->n ? partners_of((int)strtol(ids->v[0], NULL, 16)) : partners_of(-1));
    snprintf(p->p2, sizeof p->p2, "00,05,27");
    for (size_t i = 1; i < ids->n; i++)
        if (strcmp(partners_of((int)strtol(ids->v[i], NULL, 16)), p->p1) != 0)
            return test_files_format("the standard partners of %s and %s differ: give --teams, or a job file for each", ids->v[0], ids->v[i]);
    return NULL;
}

static void push_format(StrList *l, const char *name, const char *value)
{
    char *s = test_files_format("%s=%s", name, value);
    strlist_push(l, s);
    free(s);
}

/* Fills in the run. A message for a usage error. */
static char *set_up(Probe *p, StrList *ids)
{
    const TestProbeOptions *o = p->o;
    char *why = o->jobs ? read_jobs(p, ids) : NULL, *line, *env;
    if (!why) why = set_teams(p, ids);
    if (why) return why;
    push_format(&p->env, "MVC2_MEASURE_P1_PARTNERS", p->p1);
    push_format(&p->env, "MVC2_MEASURE_P2", p->p2);
    if (o->jobs) {
        strlist_push(&p->args, "--measure-movelist=" JOBS);
        strlist_push(&p->args, "--measure-out=" ROWS);
    } else { /* a test run even without a check's flag: no window, no focus, no link of the program in the registry */
        strlist_push(&p->env, "MVC2_HEADLESS=1");
        if (o->frames) push_format(&p->env, "MVC2_FRAMES", o->frames);
        for (size_t i = 0; i < o->nargs; i++) strlist_push(&p->args, o->args[i]);
    }
    line = strlist_join(&p->args, " ");
    env = strlist_join(&p->env, " ");
    p->command = test_files_format("%s %s; %s%s%s", GAME_RUN_EXE, line, env, o->trace ? "; trace" : "", o->sound ? "; sound" : "");
    for (char *s = p->command; *s; s++)
        if (*s == '\n' || *s == '\r') *s = ' ';
    free(line);
    free(env);
    return NULL;
}

/* ---- what the answer depends on ---- */

typedef VEC(TestInput) Inputs;

static int by_name(const void *a, const void *b)
{
    return strcmp(((const TestInput *)a)->name, ((const TestInput *)b)->name);
}

static bool add_file(Probe *p, Inputs *l, const char *path, char **err)
{
    TestInput in;
    if (!test_tree_hash(p->tree, path, in.hex, err)) return false;
    in.name = test_files_format("dist:%s", path);
    VEC_PUSH(l, in);
    return true;
}

static void add_text(Inputs *l, const char *name, const void *text, size_t len)
{
    TestInput in;
    in.name = test_files_format("probe:%s", name);
    sha256_hex_of(text, len, in.hex);
    VEC_PUSH(l, in);
}

static void add_list(Inputs *l, const char *name, const StrList *v)
{
    char *text = strlist_join(v, "\n");
    add_text(l, name, text, strlen(text));
    free(text);
}

static void free_inputs(TestInputs *in)
{
    test_inputs_free(in);
    memset(in, 0, sizeof *in);
}

/* Everything the run folder gives the game, and how it is started. Only for a build with a list. */
static bool take_inputs(Probe *p, TestInputs *out, char **err)
{
    char *patch = test_files_format("patches/%s", p->patch), judge[32], *text;
    GameData data;
    Inputs l = {0};
    StrList files = {0}, settings = {0};
    bool ok = game_data_read(p->dist, &data, err);
    if (ok && !(ok = test_files_list(p->dist, false, &files))) *err = test_files_format("%s cannot be listed", p->dist);
    strlist_push(&data.folders, "disc");
    strlist_push(&data.folders, patch);
    for (size_t i = 0; ok && i < files.n; i++)
        if (_stricmp(files.v[i], GAME_RUN_EXE) == 0 || (strlen(files.v[i]) > 4 && _stricmp(files.v[i] + strlen(files.v[i]) - 4, ".dll") == 0))
            ok = add_file(p, &l, files.v[i], err);
    strlist_free(&files);
    for (size_t k = 0; ok && k < data.folders.n; k++) {
        char *dir = test_files_join(p->dist, data.folders.v[k]);
        TestFilesState state = test_files_state(dir);
        if (state == TEST_FILES_FOLDER && (ok = test_files_walk(dir, &files))) {
            for (size_t i = 0; ok && i < files.n; i++) {
                char *path = test_files_join(data.folders.v[k], files.v[i]);
                ok = add_file(p, &l, path, err);
                free(path);
            }
            strlist_free(&files);
        } else if (state != TEST_FILES_NONE) {
            ok = false;
            *err = test_files_format("%s cannot be listed", dir);
        }
        free(dir);
    }
    game_data_free(&data);
    free(patch);
    game_run_settings(&settings, p->o->sound);
    strlist_push(&settings, p->o->trace ? "trace" : "no trace");
    strlist_push(&settings, p->o->sound ? "sound" : "no sound");
    for (size_t i = 0; i < p->env.n; i++) strlist_push(&settings, p->env.v[i]);
    snprintf(judge, sizeof judge, "%d", TEST_JUDGE_VERSION);
    add_text(&l, "how a run is judged", judge, strlen(judge));
    add_text(&l, "the jobs", p->jobs ? (const char *)p->jobs : "", p->njobs_bytes);
    add_list(&l, "the arguments", &p->args);
    add_list(&l, "the settings", &settings);
    strlist_free(&settings);
    if (l.n) qsort(l.v, l.n, sizeof *l.v, by_name);
    memset(out, 0, sizeof *out);
    out->v = l.v;
    out->n = l.n;
    text = test_inputs_text(l.v, l.n);
    sha256_hex_of(text, strlen(text), out->key);
    free(text);
    for (size_t i = 0; i < l.n; i++)
        if (_stricmp(l.v[i].name, "dist:" GAME_RUN_EXE) == 0) memcpy(out->programs, l.v[i].hex, sizeof out->programs);
    if (ok && !out->programs[0]) {
        ok = false;
        *err = test_files_format("%s has no %s", p->dist, GAME_RUN_EXE);
    }
    if (!ok) free_inputs(out);
    return ok;
}

/* ---- the answer ---- */

/* Shows a measuring run's rows. How many there are, or -1 when a fighter could not be brought into the match. */
static long say_rows(const char *files)
{
    char *path = test_files_join(files, ROWS), *text = test_files_read_text(path);
    StrList lines = util_py_splitlines(text ? text : "", false);
    long n = 0;
    bool boot_failed = false;
    for (size_t i = 0; i < lines.n; i++) {
        if (util_startswith(lines.v[i], "MVC2MRES ") || util_startswith(lines.v[i], "BUILD\t")) continue;
        test_run_say("%s", lines.v[i]);
        if (!util_startswith(lines.v[i], "RES\t")) continue;
        n++;
        boot_failed |= strstr(lines.v[i], "\tUNSELECTABLE\t") && strstr(lines.v[i], "\tboot_failed");
    }
    strlist_free(&lines);
    free(text);
    free(path);
    return boot_failed ? -1 : n;
}

/* The end of what the game printed, without the library calls that every run names. */
static void say_output(const char *text)
{
    StrList lines = util_py_splitlines(text ? text : "", false), kept = {0};
    char *all;
    for (size_t i = 0; i < lines.n; i++)
        if (!util_startswith(lines.v[i], "calls:") && !util_startswith(lines.v[i], "stub:")) strlist_push(&kept, lines.v[i]);
    all = strlist_join(&kept, "\n");
    test_run_tail(all, strlen(all));
    free(all);
    strlist_free(&kept);
    strlist_free(&lines);
}

static void say_kept(const char *folder)
{
    test_run_say("  Kept in %s (files/ has the log and what else the game wrote)", folder);
}

/* A record that stands: its answer again. */
static int say_again(const Probe *p, const TestRecord *rec)
{
    char *when = test_run_moment(rec->ended), *files = test_files_join(rec->folder, "files");
    if (p->jobs) {
        say_rows(files);
    } else {
        char *path = test_files_join(rec->folder, "output.txt"), *text = test_files_read_text(path);
        say_output(text);
        free(text);
        free(path);
    }
    test_run_say("STANDS: this probe ran %s on %s, and the build, the jobs and the settings are the same. Nothing was run.", when, rec->version);
    test_run_say("  To run it anyway: --again \"<reason>\"");
    if (rec->code) test_run_say("  The game ended with %d.", rec->code);
    say_kept(rec->folder);
    free(when);
    free(files);
    return rec->verdict == TEST_PASS ? TEST_EXIT_PASS : TEST_EXIT_FAILED;
}

static void say_teams(const Probe *p, const StrList *ids)
{
    char *who = ids->n ? strlist_join(ids, ", ") : util_xstrdup("the character of a job");
    const char *how = p->o->teams ? "" : " (the standard teams)";
    if (p->jobs) test_run_say("teams: %s with %s against %s%s", who, p->p1, p->p2, how);
    else test_run_say("teams of a measuring run: %s with %s against %s%s", who, p->p1, p->p2, how);
    free(who);
}

/* How far a stopped run came, and the way on. */
static void say_stopped(const Probe *p, const GameRunResult *r)
{
    size_t done = r->output ? util_count(r->output, "\njob ") + (strncmp(r->output, "job ", 4) == 0) : 0;
    test_run_say("STOPPED %s: %s.%s Nothing was recorded.", TEST_PROBE, r->note,
                 p->o->reason ? "" : " A probe answers a small question.");
    if (p->jobs) test_run_say("  %zu of its %zu jobs were done.", done, p->njobs);
    if (p->o->reason) return;
    test_run_say("To go on: ask for less (%s), or", p->jobs ? "fewer jobs in the file" : "fewer frames");
    test_run_say("  mvc2_test probe --long \"<reason>\" ...  without this limit, through the PC's queue");
}

static void say_costs(const Probe *p, const GameRunResult *r, long rows)
{
    StrBuf sb;
    sb_init(&sb);
    if (p->jobs) sb_printf(&sb, "%ld row%s in ", rows, rows == 1 ? "" : "s");
    else sb_printf(&sb, "The game ended with %d after ", r->code);
    sb_printf(&sb, "%.1f s, %.1f s of processor time", (double)r->wall_ms / 1000, (double)r->cpu_ms / 1000);
    if (r->frames > 0 && r->restarts >= 0)
        sb_printf(&sb, "; %ld frames after the boots, %ld%% of them round restarts", r->frames, r->restarts * 100 / r->frames);
    test_run_say("%s.", sb.s);
    sb_free(&sb);
}

/* One run. in: its inputs, NULL for a build without a list, whose answer is not kept. */
static int run_game(Probe *p, const TestInputs *in, const char *version)
{
    TestWork work;
    TestRecord rec = {0};
    TestInputs after = {0};
    GameRunResult r = {0};
    char *err = NULL, *why = NULL, *path;
    long rows = 0;
    int code = TEST_EXIT_NO_RESULT;
    GameRun g = {.dist = p->dist, .args = (const char *const *)p->args.v, .nargs = p->args.n, .env = (const char *const *)p->env.v,
                 .nenv = p->env.n, .sound = p->o->sound, .trace = p->o->trace, .cpu_limit_ms = p->limit_ms,
                 .wall_limit_ms = p->o->reason ? WALL_LONG_MS : WALL_MS};
    if (!test_store_work(p->store, &work, &err)) {
        test_run_say("COULD NOT RUN %s: %s", TEST_PROBE, err);
        free(err);
        return code;
    }
    g.folder = work.files;
    path = test_files_join(work.files, JOBS);
    test_run_utc(rec.started);
    if (p->jobs && !test_files_write(path, p->jobs, p->njobs_bytes)) why = test_files_format("%s cannot be written", path);
    else if (!game_run(&g, &r, &why)) rows = 0;
    test_run_utc(rec.ended);
    free(path);
    if (!why && r.stopped) {
        say_output(r.output);
        say_stopped(p, &r);
        if (!test_store_log(p->store, p->o->root, TEST_PROBE, "stopped", r.note, (double)r.wall_ms / 1000))
            test_run_say("  The log %s/overrides.txt cannot be written.", test_store_folder(p->store));
        goto done;
    }
    if (!why && p->jobs) {
        rows = say_rows(work.files);
        if (rows < 0) why = util_xstrdup("a fighter could not be brought into the match");
        else if (r.code != 0) why = test_files_format("the game ended with %d (0x%x)", r.code, (unsigned)r.code);
        else if ((size_t)rows != p->njobs) why = test_files_format("the game wrote %ld rows for %zu jobs", rows, p->njobs);
    } else if (!why) {
        say_output(r.output);
        if (r.code != 0 && r.code != 1) why = test_files_format("the game ended with %d (0x%x), which is no verdict", r.code, (unsigned)r.code);
    }
    if (!why && in) { /* the same build after the run, or the answer belongs to neither */
        char *diff;
        test_tree_refresh(p->tree, true);
        if (!take_inputs(p, &after, &why)) {
            /* why says it */
        } else if ((diff = test_inputs_diff(in->v, in->n, after.v, after.n)) != NULL) {
            why = test_files_format("while it ran, %s", diff);
            free(diff);
        }
    }
    if (!why && in) {
        path = test_files_join(work.folder, "output.txt");
        rec.test = util_xstrdup(TEST_PROBE);
        rec.part = util_xstrdup(PART);
        rec.asks = util_xstrdup("A probe: one game run to find something out.");
        rec.version = util_xstrdup(version);
        rec.worktree = util_xstrdup(p->o->root);
        rec.command = util_xstrdup(p->command);
        rec.code = r.code;
        rec.verdict = r.code == 0 ? TEST_PASS : TEST_FAIL;
        rec.seconds = (double)r.wall_ms / 1000;
        rec.cpu = (double)r.cpu_ms / 1000;
        memcpy(rec.key, in->key, sizeof rec.key);
        memcpy(rec.programs, in->programs, sizeof rec.programs);
        rec.inputs = after.v;
        rec.ninputs = after.n;
        after.v = NULL;
        after.n = 0;
        if (!test_files_write(path, r.output, r.output_len)) why = util_xstrdup("its output could not be kept");
        else if (test_store_put(p->store, &rec, &work, &why) && p->o->trace) test_store_tidy(p->store, TEST_PROBE, PART, true);
        free(path);
    }
    if (why) {
        if (p->jobs && r.code != 0) say_output(r.output);
        test_run_say("COULD NOT RUN %s: %s. Nothing was recorded.", TEST_PROBE, why);
        goto done;
    }
    code = r.code == 0 ? TEST_EXIT_PASS : TEST_EXIT_FAILED;
    say_costs(p, &r, rows);
    if (in) {
        path = test_files_format("%s/%s/%s/%s", test_store_folder(p->store), TEST_PROBE, PART, in->key);
        say_kept(path);
        free(path);
    } else {
        test_run_say("  Nothing was kept: %s has no build_inputs.txt, so it is not known what it was made from.", p->dist);
    }
done:
    free(why);
    game_run_result_free(&r);
    free_inputs(&after);
    test_record_free(&rec);
    test_store_work_end(&work);
    return code;
}

static void say_waiting(void *ctx)
{
    (void)ctx;
    test_run_say("The same probe is under way; waiting for its answer.");
}

/* A run, with a line in the log for each reason that it needed. */
static int run_logged(Probe *p, const TestInputs *in, const char *version, bool stands)
{
    TestOverride *again = NULL, *longer = NULL;
    char *err = NULL;
    double t0 = np_time();
    int code = TEST_EXIT_NO_RESULT;
    if (stands && p->o->again) again = test_store_override(p->store, p->o->root, TEST_PROBE, "again", p->o->again, &err);
    if (!err && p->o->reason) longer = test_store_override(p->store, p->o->root, TEST_PROBE, "long", p->o->reason, &err);
    if (err) test_run_say("COULD NOT RUN %s: %s", TEST_PROBE, err);
    else code = run_game(p, in, version);
    test_store_override_end(p->store, again, np_time() - t0);
    test_store_override_end(p->store, longer, np_time() - t0);
    free(err);
    return code;
}

/* The answer on record, when it still is one: not one from before --again, nor one whose trace is gone and asked for. stands: there
 * is one, whatever it is worth. */
static bool find_answer(Probe *p, const char *key, TestRecord *rec, bool *stands)
{
    bool ok = *stands = test_store_find(p->store, TEST_PROBE, PART, key, rec);
    if (ok && ((p->o->again && strcmp(rec->ended, p->asked) < 0) || (p->o->trace && test_store_trace_gone(rec->folder)))) {
        test_record_free(rec);
        ok = false;
    }
    return ok;
}

/* The recorded answer, a turn in the queue, or a run. */
static int answer(Probe *p, const char *version)
{
    char *queue = p->o->reason ? test_run_queue(p->store) : NULL, *err = NULL;
    TestInputs in = {0};
    int code = -1;
    bool stands = false;
    while (code < 0) {
        TestRecord rec;
        TestLock *lock = NULL;
        char key[65];
        free_inputs(&in);
        if (p->patch && !take_inputs(p, &in, &err)) break;
        if (p->patch && find_answer(p, in.key, &rec, &stands)) {
            code = say_again(p, &rec);
            test_record_free(&rec);
        } else if (queue) {
            code = test_run_queued(queue, p->o->own, false, p->asked, &err);
            break;
        } else if (!p->patch) {
            code = run_logged(p, NULL, version, false);
        } else {
            memcpy(key, in.key, sizeof key);
            lock = test_store_lock(p->store, TEST_PROBE, PART, key, say_waiting, NULL, &err);
            if (!lock) break;
            free_inputs(&in);
            test_tree_refresh(p->tree, false);
            if (!take_inputs(p, &in, &err)) {
                code = TEST_EXIT_NO_RESULT;
            } else if (strcmp(key, in.key) == 0) {
                if (find_answer(p, key, &rec, &stands)) { /* another run has just answered it */
                    code = say_again(p, &rec);
                    test_record_free(&rec);
                } else {
                    code = run_logged(p, &in, version, stands);
                }
            }
            test_store_unlock(lock); /* code < 0: another build, another lock */
        }
    }
    if (err) test_run_say("COULD NOT RUN %s: %s", TEST_PROBE, err);
    free(err);
    free(queue);
    free_inputs(&in);
    return code < 0 ? TEST_EXIT_NO_RESULT : code;
}

/* ---- the program ---- */

/* The build's folder as a full path, and the patch that its list names. */
static char *open_build(Probe *p)
{
    char *given = p->o->build ? util_xstrdup(p->o->build) : test_files_join(p->o->root, TEST_DIST), *path, *full8, *exe, *disc, *why = NULL;
    wchar_t *w = test_files_wide(given), full[32768];
    DWORD n = GetFullPathNameW(w, N(full), full, NULL);
    BuildInputs in;
    free(w);
    if (!n || n >= N(full)) {
        why = test_files_format("%s is no path", given);
        free(given);
        return why;
    }
    free(given);
    full8 = test_files_utf8(full);
    p->dist = test_files_join("", full8);
    free(full8);
    while (strlen(p->dist) > 3 && util_endswith(p->dist, "/")) p->dist[strlen(p->dist) - 1] = '\0';
    exe = test_files_join(p->dist, GAME_RUN_EXE);
    disc = test_files_join(p->dist, "disc");
    path = test_files_join(p->dist, "build_inputs.txt");
    if (test_files_state(exe) != TEST_FILES_FILE || test_files_state(disc) != TEST_FILES_FOLDER) {
        why = test_files_format("no game to start in %s (%s and disc)", p->dist, GAME_RUN_EXE);
    } else if (test_files_state(path) != TEST_FILES_NONE && build_inputs_read(path, &in, &why)) {
        if (in.patch_id[0]) p->patch = util_xstrdup(in.patch_id);
        else why = test_files_format("%s names no patch", path);
        build_inputs_free(&in);
    }
    free(exe);
    free(disc);
    free(path);
    return why;
}

int test_probe_main(const TestProbeOptions *o)
{
    Probe p = {.o = o, .limit_ms = o->reason ? 0 : TEST_PROBE_LIMIT_MS};
    StrList ids = {0};
    char *why, *path = test_files_join(o->root, "VERSION"), *version = test_files_read_text(path);
    int code = TEST_EXIT_NO_RESULT;
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); /* what it starts inherits this */
    test_run_asked(p.asked);
    free(path);
    if (version) version[strcspn(version, "\r\n")] = '\0';
    why = set_up(&p, &ids);
    if (why) {
        code = test_run_complain(TEST_EXIT_USAGE, why);
    } else if (!version || !*version) {
        test_run_complain(code, "the repository has no VERSION that can be read");
    } else if ((why = open_build(&p)) != NULL || !test_store_open(o->root, &p.store, &why)) {
        test_run_say("COULD NOT RUN %s: %s", TEST_PROBE, why);
    } else {
        char *memory = test_store_memory(p.store, p.dist), *less = test_store_setting(p.store, "probe limit ms");
        unsigned long ms = less ? strtoul(less, NULL, 10) : 0;
        if (!o->reason && ms && ms < p.limit_ms) p.limit_ms = ms;
        free(less);
        p.tree = test_tree_open(p.dist, memory);
        free(memory);
        say_teams(&p, &ids);
        code = answer(&p, version);
    }
    free(why);
    test_tree_close(p.tree);
    test_store_close(p.store);
    strlist_free(&ids);
    strlist_free(&p.env);
    strlist_free(&p.args);
    free(p.command);
    free(p.jobs);
    free(p.dist);
    free(p.patch);
    free(version);
    return code;
}
