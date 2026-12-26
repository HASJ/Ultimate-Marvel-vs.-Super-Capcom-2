/* test_training_settings: the training settings that mvc2.cfg keeps, from the file into a live training fight. For each
 * of the two states of the limitless counter-tags it writes a scratch config folder whose mvc2.cfg holds every keyed
 * setting at its highest value (tr_stance=3 ... tr_delay_hyper_free=1, training_gauge=infinite), starts
 * `mvc2dc.exe --training-char=XX` hidden and minimized without focus (a test run: MVC2_FRAMES set; plain --training
 * stops at the select, before any fight) with MVC2_TRAINING_PERSIST=1 and, as no picture is read, the window noted as
 * minimized after the first frame (MVC2_PRESS=1:minimize), and reads the line the host logs once at the
 * first live fight (ports/port/training/training_persist.c): the settings blob's length, an FNV-1a of all of it and the
 * 11 tail bytes. It checks the tail against the values it wrote and, with --baseline, the length and the hash against
 * the report of an earlier build: the blob must be byte for byte what that build gave (the oracle of B14's steps).
 *
 *   test_training_settings [--game DIR] [--report FILE] [--baseline REPORT] [--char XX] [--patch ID]
 *
 * With --game the game is that of DIR, a run folder that mvc2_test prepared, and exit code 2 says that a
 * game could not be started or did not end in time, which is no verdict.
 *
 * --patch ID starts the game with --patch ID (a patch of ports/build-dist/patches): an older one has no settings table,
 * so it shows the host's own numbers standing in for it. Its blob is not the default patch's: give no --baseline.
 *
 * It ends by writing a report (FILE, or report.txt in the scratch folder; the last line printed says where) in two
 * sections: "Results" (deterministic: each case's checks, blob length, hash and tail) and "Run metadata" (times, the
 * build, the scratch folder). TRAINSET_KEEP keeps the scratch folder; TRAINSET_FRAMES sets MVC2_FRAMES (default
 * FRAMES). The program exits 1 when a check failed.
 *
 * It starts the game, so it is not part of tools_c_tests; it needs the port built and installed in ports/build-dist
 * (the disc included). Windows only. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "netplay_test.h"
#include "pyre.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

#define FRAMES "60" /* the host logs the settings at the first tick of the fight */
#define CLOCK "1700000000"

/* every keyed setting at its highest value, in the order of the blob's tail after the dummy mode (which a command
 * sets and which is 0), with the gauge (infinite is 2) and the delay hyper free last */
static const char CFG_COMMON[] = "tr_stance=3\ntr_dummy_guard=2\ntr_air_recover=1\ntr_dummy_change=1\ntr_damage_disp=1\n"
                                 "tr_renda_level=7\ntr_damage_level=3\ntr_game_speed=2\ntr_delay_hyper_free=1\n"
                                 "training_gauge=infinite\n";
static const char TAIL_EXPECTED[] = "00 03 02 01 01 01 07 03 02 02 01";

typedef struct {
    const char *name;
    const char *cfg_limitless; /* the line of mvc2.cfg */
} Case;

static const Case CASES[] = {
    {"limitless_on", "training_limitless_ctags=on\n"},
    {"limitless_off", "training_limitless_ctags=off\n"},
};

typedef struct {
    char name[24];
    bool ran, found, tail_ok, base_ok, table_taken;
    bool base_checked, patch_given;
    int length;
    char hash[12], tail[40];
    double seconds;
    char *why;
} Outcome;

static char *g_repo, *g_dist;

static char *read_text_or_empty(const char *path)
{
    char *t = np_read_text(path);
    return t ? t : util_xstrdup("");
}

/* the line "case NAME: length N fnv1a H tail ..." of an earlier report */
static bool baseline_find(const char *text, const char *name, int *length, char *hash, size_t hn)
{
    char *pat = np_fmt("case %s: length ([0-9]+) fnv1a ([0-9a-f]+)", name), *l, *h;
    bool ok = false;
    l = np_search(pat, text, 1);
    h = np_search(pat, text, 2);
    if (l && h) {
        *length = atoi(l);
        snprintf(hash, hn, "%s", h);
        ok = true;
    }
    free(l);
    free(h);
    free(pat);
    return ok;
}

static void case_run(const Case *c, const char *tmp, const char *frames, const char *chr, const char *patch,
                     const char *baseline, Outcome *o)
{
    char *dir = np_join(tmp, c->name), *cfgfile = np_join(dir, "mvc2.cfg"), *exe = np_join(g_dist, "mvc2dc.exe"),
         *log = NULL, *err = NULL, *arg = np_fmt("--training-char=%s", chr);
    const char *args[3];
    size_t nargs = 1;
    const char *env[10];
    char *len = NULL, *hash = NULL, *tail = NULL;
    double t0 = np_time();
    FILE *f;

    snprintf(o->name, sizeof o->name, "%s", c->name);
    o->patch_given = patch != NULL;
    util_mkdirs(dir);
    f = fopen(cfgfile, "wb");
    if (!f) {
        o->why = np_fmt("cannot write %s", cfgfile);
        goto done;
    }
    fputs(CFG_COMMON, f);
    fputs(c->cfg_limitless, f);
    fclose(f);
    args[0] = arg;
    if (patch) {
        args[nargs++] = "--patch";
        args[nargs++] = patch;
    }
    env[0] = "MVC2_FRAMES";
    env[1] = frames;
    env[2] = "MVC2_CLOCK";
    env[3] = CLOCK;
    env[4] = "MVC2_RENDERER";
    env[5] = "soft";
    env[6] = "MVC2_TRAINING_PERSIST";
    env[7] = "1";
    env[8] = "MVC2_PRESS";
    env[9] = "1:minimize";
    if (!np_run_mvc2dc(exe, g_dist, dir, args, nargs, env, 5, 300, &log, &err)) {
        o->why = err ? err : util_xstrdup("the game did not run to its end");
        goto done;
    }
    o->ran = true;
    o->table_taken = strstr(log, "training_persist: the game's settings table (") != NULL;
    len = np_search("training_persist: settings blob ([0-9]+) bytes, fnv1a ([0-9a-f]+), tail ([0-9a-f ]+)", log, 1);
    hash = np_search("training_persist: settings blob ([0-9]+) bytes, fnv1a ([0-9a-f]+), tail ([0-9a-f ]+)", log, 2);
    tail = np_search("training_persist: settings blob ([0-9]+) bytes, fnv1a ([0-9a-f]+), tail ([0-9a-f ]+)", log, 3);
    if (len && hash && tail) {
        o->found = true;
        o->length = atoi(len);
        snprintf(o->hash, sizeof o->hash, "%s", hash);
        snprintf(o->tail, sizeof o->tail, "%s", tail);
        o->tail_ok = strcmp(o->tail, TAIL_EXPECTED) == 0;
    }
    if (baseline) {
        int bl = 0;
        char bh[12];
        o->base_checked = true;
        o->base_ok = o->found && baseline_find(baseline, c->name, &bl, bh, sizeof bh) && bl == o->length &&
                     strcmp(bh, o->hash) == 0;
    }
done:
    o->seconds = np_time() - t0;
    free(len);
    free(hash);
    free(tail);
    free(log);
    free(arg);
    free(cfgfile);
    free(exe);
    free(dir);
}

static bool outcome_pass(const Outcome *o)
{
    return o->ran && o->found && o->tail_ok && (!o->base_checked || o->base_ok) && (o->patch_given || o->table_taken);
}

static void utc(char *out, size_t n)
{
    time_t t = time(NULL);
    struct tm *g = gmtime(&t);
    strftime(out, n, "%Y-%m-%d %H:%M:%S", g);
}

static void report_write(FILE *f, const Outcome *o, int n, const char *start, const char *end, double total,
                         const char *frames, const char *tmp, const char *chr, const char *patch,
                         const char *baseline_path)
{
    char *vpath = np_join(g_repo, "VERSION"), *version = np_read_text(vpath), *pid, *pp;
    int failed = 0;
    for (int i = 0; i < n; i++)
        if (!outcome_pass(&o[i])) failed++;
    if (version) {
        char *nl = strpbrk(version, "\r\n");
        if (nl) *nl = 0;
    }
    pp = np_join(g_repo, "ports\\build\\gen\\patch_api\\patch_id.txt");
    pid = read_text_or_empty(pp);
    {
        char *nl = strpbrk(pid, "\r\n");
        if (nl) *nl = 0;
    }
    fprintf(f, "# test_training_settings\n\n## Results\n\n");
    fprintf(f, "overall: %s\n\n", failed ? "FAIL" : "PASS");
    fprintf(f, "expected tail: %s\nbaseline: %s\n\n", TAIL_EXPECTED, baseline_path ? "compared" : "none given");
    for (int i = 0; i < n; i++) {
        fprintf(f, "case %s: length %d fnv1a %s tail %s\n", o[i].name, o[i].found ? o[i].length : 0,
                o[i].found ? o[i].hash : "-", o[i].found ? o[i].tail : "-");
        fprintf(f, "  [%s] the game ran to its end%s%s\n", o[i].ran ? "PASS" : "FAIL", o[i].why ? ": " : "", o[i].why ? o[i].why : "");
        fprintf(f, "  [%s] the host logged the settings blob at the first live fight\n", o[i].found ? "PASS" : "FAIL");
        fprintf(f, "  [%s] the tail holds every keyed setting at its highest value, the gauge infinite\n",
                o[i].tail_ok ? "PASS" : "FAIL");
        if (o[i].patch_given)
            fprintf(f, "  [info] the host took the game's settings table: %s\n", o[i].table_taken ? "yes" : "no (its own numbers)");
        else
            fprintf(f, "  [%s] the host took the game's settings table (ABI 14)\n", o[i].table_taken ? "PASS" : "FAIL");
        if (o[i].base_checked)
            fprintf(f, "  [%s] the blob's length and hash are the baseline's\n", o[i].base_ok ? "PASS" : "FAIL");
        fprintf(f, "\n");
    }
    fprintf(f, "## Run metadata\n\n");
    fprintf(f, "started (UTC): %s\nended (UTC): %s\nduration: %.0f s\n", start, end, total);
    fprintf(f, "mod version: %s\npatch id: %s\ngame started with --patch: %s\ncharacter: %s\nMVC2_FRAMES: %s\n"
               "scratch folder: %s\n", version ? version : "?", pid, patch ? patch : "(none)", chr, frames, tmp);
    if (baseline_path) fprintf(f, "baseline report: %s\n", baseline_path);
    for (int i = 0; i < n; i++) fprintf(f, "case %s: %.0f s\n", o[i].name, o[i].seconds);
    free(pid);
    free(pp);
    free(version);
    free(vpath);
}

int main(int argc, char **argv)
{
    const char *report = NULL, *baseline_path = NULL, *chr = "00", *patch = NULL, *game = NULL, *keep = getenv("TRAINSET_KEEP"),
               *frames = getenv("TRAINSET_FRAMES");
    char *tmp, *report_path, *baseline = NULL, start[32], end[32];
    Outcome out[N(CASES)];
    double t0 = np_time();
    int failed = 0;
    FILE *f;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--report") == 0 && i + 1 < argc) {
            report = argv[++i];
        } else if (strcmp(argv[i], "--baseline") == 0 && i + 1 < argc) {
            baseline_path = argv[++i];
        } else if (strcmp(argv[i], "--char") == 0 && i + 1 < argc) {
            chr = argv[++i];
        } else if (strcmp(argv[i], "--patch") == 0 && i + 1 < argc) {
            patch = argv[++i];
        } else if (strcmp(argv[i], "--game") == 0 && i + 1 < argc) {
            game = argv[++i];
        } else {
            fprintf(stderr, "usage: test_training_settings [--game DIR] [--report FILE] [--baseline REPORT] [--char XX] [--patch ID]\n");
            return 2;
        }
    }
    if (!frames || !*frames) frames = FRAMES;
    if (baseline_path) {
        baseline = np_read_text(baseline_path);
        if (!baseline) {
            fprintf(stderr, "cannot read the baseline %s\n", baseline_path);
            return 2;
        }
    }
    g_repo = np_repo_root();
    g_dist = game ? util_xstrdup(game) : np_join(g_repo, "ports\\build-dist");
    tmp = np_mkdtemp("umvsc2_trainset_");
    report_path = report ? util_xstrdup(report) : np_join(tmp, "report.txt");
    memset(out, 0, sizeof out);
    utc(start, sizeof start);
    for (size_t k = 0; k < N(CASES); k++) {
        case_run(&CASES[k], tmp, frames, chr, patch, baseline, &out[k]);
        printf("[TRAINSET %s] %s (%.0f s)\n", out[k].name, outcome_pass(&out[k]) ? "PASS" : "FAIL", out[k].seconds);
        if (out[k].found) printf("    blob %d bytes, fnv1a %s, tail %s\n", out[k].length, out[k].hash, out[k].tail);
        if (out[k].why) printf("    %s\n", out[k].why);
        fflush(stdout);
        if (!outcome_pass(&out[k])) failed++;
        if (!(keep && *keep)) {
            char *d = np_join(tmp, CASES[k].name);
            np_rmtree(d);
            free(d);
        }
    }
    utc(end, sizeof end);
    f = fopen(report_path, "wb");
    if (f) {
        report_write(f, out, (int)N(CASES), start, end, np_time() - t0, frames, tmp, chr, patch, baseline_path);
        fclose(f);
    } else {
        printf("cannot write the report %s\n", report_path);
        failed++;
    }
    printf("[TRAINSET] %s: %d of %d cases failed\nreport: %s\n", failed ? "FAIL" : "PASS", failed, (int)N(CASES),
           report_path);
    return !failed ? 0 : game && np_no_verdict() ? 2 : 1;
}
