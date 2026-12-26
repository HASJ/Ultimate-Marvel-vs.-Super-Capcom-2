/* Movelist writers and output validation from tools/gen_movelists.py. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "calc_core.h"
#include "gen_build.h"
#include "gen_stamp.h"
#include "input_log.h"
#include "measure.h"
#include "mod_version.h"
#include "span.h"
#include "proc.h"

#include <windows.h> /* last: it defines names the project headers use */

typedef struct {
    char *text;
    char *next;
    size_t number;
} Lines;

static Lines read_lines(const char *path)
{
    char *text = util_read_text(path);
    if (!text && util_file_exists(path)) util_die("cannot read %s", path);
    return (Lines){text, text, 0};
}

static char *next_line(Lines *lines)
{
    char *line = lines->next;
    if (!line || !*line) return NULL;
    char *end = line + strcspn(line, "\n\v\f\034\035\036");
    lines->next = *end ? end + 1 : NULL;
    *end = '\0';
    lines->number++;
    return line;
}

/* Record the fields in place, counting every tab even after the field array fills. */
static size_t split_tabs(char *line, char **fields, size_t cap)
{
    size_t count = 0;
    do {
        if (count < cap) fields[count] = line;
        count++;
        char *tab = strchr(line, '\t');
        if (!tab) break;
        *tab = '\0';
        line = tab + 1;
    } while (true);
    return count;
}

static bool valid_section(const char *section)
{
    return !strcmp(section, "NORM") || !strcmp(section, "CMD") ||
           !strcmp(section, "SPEC") || !strcmp(section, "HYPER");
}

static int64_t char_id(const char *text)
{
    int64_t id;
    if (!util_py_int(text, 16, &id)) util_die("invalid hexadecimal character id: %s", text);
    return id;
}

static char *windows_path(const char *base, const char *relative)
{
    char *path = util_path_join(base, relative);
    for (char *p = path; *p; p++)
        if (*p == '/') *p = '\\';
    return path;
}

/* The job file of one character, tools/movelist_measure_jobs/char_XX.txt; a message names it by its folder and name. */
static void check_jobs(const char *jobs_dir, int64_t cid, size_t *errors)
{
    char id[24], name[64];
    gen_page_format_id(cid, id);
    snprintf(name, sizeof name, "movelist_measure_jobs/char_%s.txt", id);
    char *path = windows_path(jobs_dir, name + strlen("movelist_measure_jobs/"));
    Lines lines = read_lines(path);
    if (!lines.text) {
        printf("FAIL missing %s\n", path);
        (*errors)++;
        free(path);
        return;
    }
    free(path);
    char *line = next_line(&lines);
    if (!line || strcmp(line, "MVC2MJOB 1")) {
        printf("FAIL %s: bad header\n", name);
        (*errors)++;
    }
    StrMap seen;
    smap_init(&seen);
    bool in_block = false, duplicate = false;
    while ((line = next_line(&lines))) {
        char *original = util_xstrdup(line);
        char *f[6];
        size_t n = split_tabs(line, f, sizeof f / sizeof *f);
        if (n == 3 && !strcmp(f[0], "CHAR")) {
            in_block = true;
            duplicate = false;
            smap_free(&seen);
            smap_init(&seen);
        } else if (n == 6 && !strcmp(f[0], "JOB") && in_block) {
            if (smap_get(&seen, f[1], NULL)) duplicate = true;
            else smap_set(&seen, f[1], smap_val_i(1));
        } else {
            char *repr = mod_version_repr(original, strlen(original));
            printf("FAIL %s:%zu: bad line %s\n", name, lines.number, repr);
            free(repr);
            (*errors)++;
        }
        free(original);
    }
    if (duplicate) {
        printf("FAIL %s: duplicate move ids\n", name);
        (*errors)++;
    }
    smap_free(&seen);
    free(lines.text);
}

static size_t expected_fields(const char *kind)
{
    if (!strcmp(kind, "CHAR")) return 4;
    if (!strcmp(kind, "ASSIST")) return 6;
    if (!strcmp(kind, "TRAIT") || !strcmp(kind, "NOTE")) return 2;
    if (!strcmp(kind, "MOVE")) return 11;
    return 0;
}

static void check_move(char *const *f, const char *name, size_t line, size_t *errors)
{
    if (!valid_section(f[1])) {
        printf("FAIL %s:%zu: section %s\n", name, line, f[1]);
        (*errors)++;
    }
    if (strcmp(f[9], "M") && strcmp(f[9], "C") && strcmp(f[9], "-")) {
        printf("FAIL %s:%zu: src %s\n", name, line, f[9]);
        (*errors)++;
    }
    for (size_t i = 4; i <= 8; i++) {
        size_t width = gen_page_text_width(f[i]);
        if (width && width <= GEN_MAX_FIELD) continue;
        char *repr = mod_version_repr(f[i], strlen(f[i]));
        printf("FAIL %s:%zu: field %s\n", name, line, repr);
        free(repr);
        (*errors)++;
    }
}

static void check_page(const char *ml_dir, const char *docs_dir, int64_t cid, size_t *errors)
{
    char id[24], name[40], pattern[40];
    gen_page_format_id(cid, id);
    snprintf(name, sizeof name, "char_%s.ml", id);
    char *path = windows_path(ml_dir, name);
    Lines lines = read_lines(path);
    if (!lines.text) {
        printf("FAIL missing %s\n", path);
        (*errors)++;
        free(path);
        return;
    }
    free(path);
    char *line = next_line(&lines);
    if (!line || strcmp(line, "MVC2ML 1")) {
        printf("FAIL %s: bad header\n", name);
        (*errors)++;
        free(lines.text);
        return;
    }

    bool has_char = false;
    while ((line = next_line(&lines))) {
        char *f[11];
        if (!strncmp(line, "CHAR\t", 5)) has_char = true;
        size_t n = split_tabs(line, f, sizeof f / sizeof *f);
        if (n != expected_fields(f[0])) {
            printf("FAIL %s:%zu: bad %s line (%zu fields)\n", name, lines.number, f[0], n);
            (*errors)++;
        } else if (!strcmp(f[0], "CHAR") && char_id(f[1]) != cid) {
            printf("FAIL %s:%zu: id %s != %s\n", name, lines.number, f[1], id);
            (*errors)++;
        } else if (!strcmp(f[0], "MOVE")) {
            check_move(f, name, lines.number, errors);
        }
    }
    free(lines.text);
    if (!has_char) {
        printf("FAIL %s: no CHAR line\n", name);
        (*errors)++;
    }

    snprintf(pattern, sizeof pattern, "char_%s_*.txt", id);
    StrList text_pages = util_list_dir(docs_dir, pattern);
    if (!text_pages.n) {
        printf("FAIL char %s: no text page\n", id);
        (*errors)++;
    }
    strlist_free(&text_pages);
}

static int check_outputs(const char *root, const GenCharIds *chars)
{
    char *jobs = windows_path(root, "tools/movelist_measure_jobs");
    char *ml_dir = windows_path(root, "ports/port/dist/movelists");
    char *docs_dir = windows_path(root, "docs/movelists");
    char *index = windows_path(docs_dir, "INDEX.md");
    size_t errors = 0;

    for (size_t i = 0; i < chars->n; i++) {
        check_jobs(jobs, chars->v[i], &errors);
        check_page(ml_dir, docs_dir, chars->v[i], &errors);
    }
    if (!util_file_exists(index)) {
        puts("FAIL missing INDEX.md");
        errors++;
    }
    if (errors) printf("CHECK FAIL (%zu problems) %zu characters\n", errors, chars->n);
    else printf("CHECK PASS %zu characters\n", chars->n);

    free(index);
    free(docs_dir);
    free(ml_dir);
    free(jobs);
    return errors ? 1 : 0;
}

/* --stale-measured: for each character with a measured file, how its rows stand against this build: the patch id of the build
 * (PATCH_ID, or the file the port's build writes, ports/build/gen/patch_api/patch_id.txt, under REPO_ROOT) and the character's
 * PLxx_DAT.BIN now (in DISC, or REPO_ROOT/ports/build-dist/disc). Reports only: no page, stamp or measured file is written. */
static int stale_measured(const char *out_root, const char *repo_root, const char *disc, const char *patch_id_option,
                          const GenCharIds *chars)
{
    char *patch_id = NULL, *patch_file = NULL;
    if (patch_id_option && *patch_id_option) {
        patch_id = util_xstrdup(patch_id_option);
    } else {
        patch_file = windows_path(repo_root, "ports/build/gen/patch_api/patch_id.txt");
        char *text = util_read_text(patch_file);
        if (!text) {
            fprintf(stderr, "gen_movelists: cannot read %s: build the port, or give --patch-id\n", patch_file);
            free(patch_file);
            return 2;
        }
        patch_id = util_py_strip(text);
        free(text);
    }
    char *disc_dir = disc ? util_xstrdup(disc) : windows_path(repo_root, "ports/build-dist/disc");
    GenOutputs outs = gen_outputs_under(out_root);
    MeasureResults rows = measure_read_results(outs.measured);
    size_t total = 0, no_stamp = 0, data_changed = 0, engine_changed = 0, current = 0, listed = 0;

    printf("stale-measured: patch id %s%s%s%s\n", patch_id, patch_file ? " (read from " : "", patch_file ? patch_file : "",
           patch_file ? ")" : "");
    printf("stale-measured: data files in %s\n", disc_dir);
    for (size_t i = 0; i < chars->n; i++) {
        char *hash = measure_data_hash(disc_dir, chars->v[i]);
        MeasureStale s = measure_stale_count(&rows, chars->v[i], patch_id, hash);
        if (s.rows) {
            printf("char %02llx: %zu rows: no stamp %zu, data changed %zu, engine changed %zu, current %zu%s\n",
                   (unsigned long long)chars->v[i], s.rows, s.no_stamp, s.data_changed, s.engine_changed, s.current,
                   hash ? "" : " (no data file)");
            listed++;
            total += s.rows;
            no_stamp += s.no_stamp;
            data_changed += s.data_changed;
            engine_changed += s.engine_changed;
            current += s.current;
        }
        free(hash);
    }
    printf("stale-measured: %zu characters, %zu rows: no stamp %zu, data changed %zu, engine changed %zu, current %zu\n", listed, total,
           no_stamp, data_changed, engine_changed, current);
    measure_results_free(&rows);
    gen_outputs_free(&outs);
    free(disc_dir);
    free(patch_file);
    free(patch_id);
    return 0;
}

static double clock_ms(void)
{
    LARGE_INTEGER freq, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
}

/* The pages of chars. With logs_out, each page gets an InputLog (*logs_out is an array parallel to the pages, malloc'ed) that holds
 * what its build read: the reads made before the loop (Ryu's DAT, the bounce rules), the generator's own executable and the
 * reads of the page build itself; a page whose build failed gets NULL, so that it is never stamped. With ms_out, *ms_out is an array
 * parallel to the pages (malloc'ed) of the milliseconds each build took, 0 for a page that was not built (read, or failed). */
static GenPages collect_pages(const GenCharIds *chars, const char *page_dir, const char *root, const char *disc,
                              InputLog ***logs_out, uint32_t **ms_out)
{
    GenPages pages = {0};
    InputLog *shared = logs_out && !page_dir ? input_log_new() : NULL;
    InputLog **logs = logs_out ? util_xcalloc(chars->n ? chars->n : 1, sizeof *logs) : NULL;
    uint32_t *ms = util_xcalloc(chars->n ? chars->n : 1, sizeof *ms);
    FdI64Map ref_damage = {0};
    BounceVec bounce = {0};
    GenBuildOptions options = {root, disc, &ref_damage, &bounce};
    if (!page_dir) {
        if (shared) {
            char *exe = util_xmalloc(32768); /* the longest path Windows gives */
            if (!gen_outputs_exe_path(exe, 32768)) util_die("cannot get the path of this program");
            input_log_push(shared);
            input_log_note_file(exe); /* by its canonical path: another spelling of the same program is the same program */
            free(exe);
        }
        calc_root_set(root);
        FdPlDatCharData ref;
        char *error = NULL;
        if (frame_data_load_char_binary(root, 0, disc, &ref, &error) != FD_OK)
            util_die("%s", error ? error : "cannot load reference character data");
        frame_data_damage_durations(&ref, &ref_damage);
        frame_data_free(&ref);
        c_data_parse_bounce_rules(root, &bounce);
        if (shared) input_log_pop();
    }
    for (size_t i = 0; i < chars->n; i++) {
        int64_t id = chars->v[i];
        GenCharPage page;
        if (page_dir) {
            char *path = gen_outputs_char_file(page_dir, id, ".json");
            page = gen_page_read(path);
            free(path);
        } else {
            char *error = NULL;
            char span_name[32];
            snprintf(span_name, sizeof span_name, "gen.char.%02llx", (unsigned long long)id);
            InputLog *log = shared ? input_log_new() : NULL;
            double started = clock_ms();
            span_begin(span_name);
            if (log) input_log_push(log);
            bool built = gen_build_page(&options, id, NULL, NULL, NULL, &page, &error);
            if (log) input_log_pop();
            span_end();
            if (built) {
                double took = clock_ms() - started;
                ms[i] = took < 1 ? 1 : took > 4e9 ? 4000000000u : (uint32_t)took;
            }
            if (log && built) {
                input_log_merge(log, shared);
                logs[i] = log;
            } else if (log) {
                input_log_free(log);
            }
            if (!built) {
                char hex[24];
                gen_page_format_id(id, hex);
                const char *why = error ? error : "could not build the page";
                fprintf(stderr, "WARN char %s: ValueError: %s\n", hex, why);
                char *name = gen_page_char_name(id);
                page = gen_page_new(id, name);
                free(name);
                StrBuf note;
                sb_init(&note);
                sb_printf(&note, "generation failed: %s", why);
                VEC_PUSH(&page.notes, sb_take(&note));
                free(error);
            }
        }
        VEC_PUSH(&pages, page);
    }
    c_data_bounce_rules_free(&bounce);
    frame_data_map_free(&ref_damage);
    if (shared) input_log_free(shared);
    if (logs_out) *logs_out = logs;
    if (ms_out) *ms_out = ms;
    else free(ms);
    return pages;
}

/* The outcome the data gives each move against an opponent in the air and against one lying down (GenRow.air and
 * GenRow.down), for every page that has such a measurement: gen_merge_measured then reports a difference. The page is
 * built once more for each, so only those pages. */
static void fill_air_outcomes(GenPages *pages, const GenMeasurements *measured, const char *root, const char *disc)
{
    FdI64Map ref_damage = {0};
    BounceVec bounce = {0};
    GenBuildOptions options = {root, disc, &ref_damage, &bounce};
    bool loaded = false;
    for (size_t i = 0; i < pages->n; i++) {
        GenCharPage *page = &pages->v[i];
        bool wanted = false, wanted_down = false;
        char *error = NULL;
        for (size_t j = 0; j < measured->n; j++) {
            const GenMeasured *m = &measured->v[j];
            if (m->char_id != page->char_id) continue;
            wanted = wanted || (m->air && *m->air && strcmp(m->air, "-"));
            wanted_down = wanted_down || (m->down && *m->down && strcmp(m->down, "-"));
        }
        if (!wanted && !wanted_down) continue;
        if (!loaded) {
            FdPlDatCharData ref;
            calc_root_set(root);
            if (frame_data_load_char_binary(root, 0, disc, &ref, &error) != FD_OK)
                util_die("%s", error ? error : "cannot load reference character data");
            frame_data_damage_durations(&ref, &ref_damage);
            frame_data_free(&ref);
            c_data_parse_bounce_rules(root, &bounce);
            loaded = true;
        }
        if ((wanted && !gen_build_air_outcomes(&options, page, &error)) ||
            (wanted_down && !gen_build_down_outcomes(&options, page, &error))) {
            char hex[24];
            gen_page_format_id(page->char_id, hex);
            fprintf(stderr, "WARN char %s: the outcome against an opponent in the air or lying down was not worked out: %s\n",
                    hex, error ? error : "could not build the page");
            free(error);
        }

    }
    c_data_bounce_rules_free(&bounce);
    frame_data_map_free(&ref_damage);
}

static void dump_pages(const GenPages *pages, const char *folder)
{
    for (size_t i = 0; i < pages->n; i++) {
        const GenCharPage *page = &pages->v[i];
        char *path = gen_outputs_char_file(folder, page->char_id, ".json");
        gen_page_write(page, path);
        free(path);
    }
}

/* ---- how long each character took, to split the next parallel run ---- */

/* <out-root>/tools/movelist_stamps/char_XX.ms holds the milliseconds the last build of that character took, as decimal text: one
 * small file per character. A file that is missing or unreadable means the time is not known (-1). */
static char *stamps_folder(const char *out_root)
{
    return util_path_join(out_root, "tools/movelist_stamps");
}

static int64_t read_ms(const char *folder, int64_t id)
{
    char *path = gen_outputs_char_file(folder, id, ".ms");
    char *text = util_file_exists(path) ? util_read_text(path) : NULL;
    int64_t ms = -1;
    if (text && (!util_py_int(text, 10, &ms) || ms < 1)) ms = -1;
    free(text);
    free(path);
    return ms;
}

static void write_ms(const char *folder, int64_t id, uint32_t ms)
{
    char text[16];
    char *path;
    if (!ms) return; /* not built in this run */
    path = gen_outputs_char_file(folder, id, ".ms");
    snprintf(text, sizeof text, "%lu", (unsigned long)ms);
    util_mkdirs(folder);
    util_write_bytes(path, text, strlen(text)); /* the times only guide the split: a file that cannot be written is not an error */
    free(path);
}

/* ---- a child of --jobs: --dump-pages with the extra files the parent reads ---- */

/* Besides the pages, a job leaves beside them char_XX.ms (the time of the build) and, with --dump-inputs, char_XX.inputs (the
 * stamp text of its input log: what the build read, with the state of each file at its first read in the job). */
static void dump_extras(const GenPages *pages, const char *folder, InputLog *const *logs, const uint32_t *ms)
{
    for (size_t i = 0; i < pages->n; i++) {
        int64_t id = pages->v[i].char_id;
        write_ms(folder, id, ms[i]);
        if (logs && logs[i]) {
            char *path = gen_outputs_char_file(folder, id, ".inputs");
            if (!gen_stamp_write(path, logs[i])) fprintf(stderr, "gen_movelists: cannot write %s\n", path);
            free(path);
        }
    }
}

/* A job that dies leaves its message in <folder>/error.txt, for the parent to report (the standard error of a job is not kept). */
static const char *job_error_file;

static void job_die(const char *msg)
{
    FILE *f = fopen(job_error_file, "wb");
    if (f) {
        fputs(msg, f);
        fclose(f);
    }
    fflush(stdout);
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

/* ---- --jobs: the pages built by child processes ---- */

#define MAX_JOBS 64
/* How many child processes build the pages when --jobs is not given and MVC2_GEN_JOBS does not say. */
#define GEN_JOBS_DEFAULT 4

/* The number of jobs when --jobs is not given: MVC2_GEN_JOBS when it holds a number from 1 to MAX_JOBS (a parallel test run
 * sets it for its children, tests/runner.c, so that its runs of this program do not start more processes than the machine has
 * cores for), else GEN_JOBS_DEFAULT. Another value is ignored. An explicit --jobs always wins. */
static int64_t default_jobs(void)
{
    const char *env = getenv("MVC2_GEN_JOBS");
    int64_t n;
    if (env && *env && util_py_int(env, 10, &n) && n >= 1 && n <= MAX_JOBS) return n;
    return GEN_JOBS_DEFAULT;
}

/* The share of each character: assign[i] in [0, n) for chars->v[i]. With the times of earlier builds (ms[i] > 0; -1 unknown) the
 * characters go heaviest first onto the share with the least load (a character with no time counts as the mean of the known
 * ones); with no time known at all they are interleaved. */
static void split_shares(const GenCharIds *chars, const int64_t *ms, size_t n, size_t *assign)
{
    size_t known = 0;
    double sum = 0, load[MAX_JOBS] = {0};
    for (size_t i = 0; i < chars->n; i++)
        if (ms[i] > 0) {
            known++;
            sum += (double)ms[i];
        }
    if (!known) {
        for (size_t i = 0; i < chars->n; i++) assign[i] = i % n;
        return;
    }
    double mean = sum / (double)known;
    size_t *order = util_xcalloc(chars->n ? chars->n : 1, sizeof *order);
    for (size_t i = 0; i < chars->n; i++) { /* insertion sort of the indexes by weight, heaviest first */
        double w = ms[i] > 0 ? (double)ms[i] : mean;
        size_t at = i;
        while (at > 0) {
            size_t prev = order[at - 1];
            double wp = ms[prev] > 0 ? (double)ms[prev] : mean;
            if (wp >= w) break;
            order[at] = prev;
            at--;
        }
        order[at] = i;
    }
    for (size_t j = 0; j < chars->n; j++) {
        size_t i = order[j], best = 0;
        for (size_t k = 1; k < n; k++)
            if (load[k] < load[best]) best = k;
        assign[i] = best;
        load[best] += ms[i] > 0 ? (double)ms[i] : mean;
    }
    free(order);
}

/* Removes a folder with what it holds. A link (junction or symbolic link: a reparse point) is never followed: the link itself
 * is removed and what it points to stays. */
static void remove_tree(const char *dir)
{
    DWORD top = GetFileAttributesA(dir); /* the attributes of the link itself, not of its target */
    if (top != INVALID_FILE_ATTRIBUTES && (top & FILE_ATTRIBUTE_REPARSE_POINT)) {
        if (!RemoveDirectoryA(dir)) DeleteFileA(dir);
        return;
    }
    StrList names = util_list_dir(dir, "*");
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(dir, names.v[i]);
        DWORD attrs = GetFileAttributesA(path);
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
            if (!RemoveDirectoryA(path)) DeleteFileA(path); /* a link: the link goes, its target stays */
        } else if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) remove_tree(path);
        else remove(path);
        free(path);
    }
    strlist_free(&names);
    RemoveDirectoryA(dir);
}

/* The folder of the jobs of this run, removed when the run dies (util_die) as it is when it ends. */
static const char *job_temp_base;

static void parent_die(const char *msg)
{
    if (job_temp_base) remove_tree(job_temp_base);
    fflush(stdout);
    fprintf(stderr, "error: %s\n", msg);
    exit(2);
}

/* Is the name exactly gen_movelists_<digits>_<digits> (the folder of a run: its process id and its tick)? */
static bool job_folder_name(const char *name)
{
    const char *p = name;
    if (strncmp(p, "gen_movelists_", 14) != 0) return false;
    p += 14;
    size_t a = strspn(p, "0123456789");
    if (a == 0 || p[a] != '_') return false;
    p += a + 1;
    size_t b = strspn(p, "0123456789");
    return b > 0 && p[b] == '\0';
}

/* The folders of earlier runs that were killed (nothing removed them) and are more than a day old go. */
static void sweep_old_temp(const char *temp)
{
    StrList names = util_list_dir(temp, "gen_movelists_*");
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    ULONGLONG limit = ((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - 24ULL * 3600ULL * 10000000ULL;
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(temp, names.v[i]);
        WIN32_FILE_ATTRIBUTE_DATA data;
        if (job_folder_name(names.v[i]) && GetFileAttributesExA(path, GetFileExInfoStandard, &data) &&
            (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            ((ULONGLONG)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime) < limit)
            remove_tree(path);
        free(path);
    }
    strlist_free(&names);
}

typedef struct {
    char *dir;
    StrBuf list; /* the characters of the share as --chars takes them */
    ProcChild child;
    bool started, ok;
} Job;

static void report_failed_page(const GenCharPage *page)
{
    /* what the in-process build prints (collect_pages) for a page whose build failed */
    if (page->notes.n && !strncmp(page->notes.v[0], "generation failed: ", 19)) {
        char hex[24];
        gen_page_format_id(page->char_id, hex);
        fprintf(stderr, "WARN char %s: ValueError: %s\n", hex, page->notes.v[0] + 19);
    }
}

/* The pages of chars built by min(jobs, chars->n) hidden child processes of this program, each `--chars <share> --dump-pages
 * <temp>/job<k>`, and loaded from what they wrote. With logs_out (and want_inputs) each page's log is the one its child wrote,
 * loaded back with the states it recorded (NULL for a page whose build failed); ms_out and logs_out are parallel to the pages
 * returned. A character of a child that failed gets no page and is added to failed; the children that worked are kept.
 * times_folder holds the char_XX.ms files that guide the split. The children are given --jobs 1, so they build in process. */
static GenPages collect_parallel(const GenCharIds *chars, size_t jobs, const char *times_folder, const char *repo_root,
                                 const char *disc, bool want_inputs, InputLog ***logs_out, uint32_t **ms_out,
                                 GenCharIds *failed)
{
    size_t n = jobs < chars->n ? jobs : chars->n;
    char exe[32768]; /* the longest path Windows gives */
    char temp[MAX_PATH + 1], name[64];
    GenPages pages = {0};
    char *base;
    long long exe_size;
    unsigned long long exe_time;
    int64_t *known = util_xcalloc(chars->n, sizeof *known);
    size_t *assign = util_xcalloc(chars->n, sizeof *assign);
    Job *job = util_xcalloc(n, sizeof *job);
    InputLog **logs = want_inputs ? util_xcalloc(chars->n, sizeof *logs) : NULL;
    uint32_t *ms = util_xcalloc(chars->n, sizeof *ms);
    size_t kept = 0;

    if (!gen_outputs_exe_path(exe, sizeof exe)) util_die("cannot get the path of this program");
    DWORD len = GetTempPathA(sizeof temp, temp);
    if (!len || len >= sizeof temp) util_die("cannot find the temporary folder");
    snprintf(name, sizeof name, "gen_movelists_%lu_%llu", (unsigned long)GetCurrentProcessId(),
             (unsigned long long)GetTickCount64());
    sweep_old_temp(temp);
    base = util_path_join(temp, name);
    job_temp_base = base;
    util_die_hook = parent_die;
    /* the state of this program before the children start: a build that replaced the file meanwhile must not make the stamps
     * claim the new program (the children record the file as they find it) */
    input_log_file_state(exe, &exe_size, &exe_time);

    for (size_t i = 0; i < chars->n; i++) known[i] = read_ms(times_folder, chars->v[i]);
    split_shares(chars, known, n, assign);
    for (size_t k = 0; k < n; k++) {
        char sub[16];
        snprintf(sub, sizeof sub, "job%zu", k);
        job[k].dir = util_path_join(base, sub);
        sb_init(&job[k].list);
        if (!util_mkdirs(job[k].dir)) util_die("cannot create %s", job[k].dir);
    }
    for (size_t i = 0; i < chars->n; i++) {
        StrBuf *list = &job[assign[i]].list;
        char hex[24];
        gen_page_format_id(chars->v[i], hex); /* as --chars reads it: a negative id keeps its sign */
        sb_printf(list, "%s%s", list->len ? "," : "", hex);
    }

    char *exe_utf8 = proc_utf8_from_ansi(exe);
    char *root_utf8 = proc_utf8_from_ansi(repo_root);
    char *disc_utf8 = disc ? proc_utf8_from_ansi(disc) : NULL;
    span_begin("gen.jobs");
    for (size_t k = 0; k < n; k++) {
        const char *argv[14];
        size_t argc = 0;
        ProcSpawnOptions opt = {0};
        char *err = NULL;
        char *dir_utf8 = proc_utf8_from_ansi(job[k].dir);
        argv[argc++] = exe_utf8;
        argv[argc++] = "--chars";
        argv[argc++] = job[k].list.s;
        argv[argc++] = "--dump-pages";
        argv[argc++] = dir_utf8;
        argv[argc++] = "--repo-root";
        argv[argc++] = root_utf8;
        if (disc_utf8) {
            argv[argc++] = "--disc";
            argv[argc++] = disc_utf8;
        }
        if (want_inputs) argv[argc++] = "--dump-inputs";
        argv[argc++] = "--jobs";
        argv[argc++] = "1";
        opt.creation_flags = CREATE_NO_WINDOW;
        opt.show_window = 7; /* SW_SHOWMINNOACTIVE */
        opt.std_nul = true;
        opt.kill_tree_on_close = true;
        job[k].started = proc_spawn(argv, argc, &opt, &job[k].child, &err, NULL);
        free(dir_utf8);
        if (!job[k].started) {
            fprintf(stderr, "gen_movelists: cannot start a job for %s: %s\n", job[k].list.s, err ? err : "");
            free(err);
        }
    }
    free(disc_utf8);
    free(root_utf8);
    free(exe_utf8);
    for (size_t k = 0; k < n; k++) {
        if (!job[k].started) continue;
        proc_wait(&job[k].child, PROC_INFINITE);
        job[k].ok = job[k].child.exited && job[k].child.code == 0;
        if (!job[k].ok) {
            char *path = util_path_join(job[k].dir, "error.txt");
            char *why = util_file_exists(path) ? util_read_text(path) : NULL;
            fprintf(stderr, "gen_movelists: the job for %s failed (exit code %d)%s%s\n", job[k].list.s,
                    job[k].child.code, why ? ": " : "", why ? why : "");
            free(why);
            free(path);
        }
        proc_close(&job[k].child);
    }
    span_end();

    for (size_t k = 0; k < n; k++) { /* a job that worked wrote a page for each of its characters */
        for (size_t i = 0; i < chars->n && job[k].ok; i++) {
            if (assign[i] != k) continue;
            char *path = gen_outputs_char_file(job[k].dir, chars->v[i], ".json");
            if (!util_file_exists(path)) {
                fprintf(stderr, "gen_movelists: the job for %s left no page for %02llx\n", job[k].list.s,
                        (unsigned long long)chars->v[i]);
                job[k].ok = false;
            }
            free(path);
        }
    }
    span_begin("gen.load");
    for (size_t i = 0; i < chars->n; i++) {
        Job *j = &job[assign[i]];
        if (!j->ok) {
            VEC_PUSH(failed, chars->v[i]);
            continue;
        }
        char *path = gen_outputs_char_file(j->dir, chars->v[i], ".json");
        GenCharPage page = gen_page_read(path);
        free(path);
        report_failed_page(&page);
        if (logs) {
            path = gen_outputs_char_file(j->dir, chars->v[i], ".inputs");
            if (util_file_exists(path)) {
                InputLog *log = input_log_new();
                input_log_add_file_state(log, exe, exe_size, exe_time); /* first, so that it is the state the log keeps */
                if (gen_stamp_read(path, log)) {
                    logs[kept] = log;
                } else {
                    fprintf(stderr, "gen_movelists: cannot read %s\n", path);
                    input_log_free(log);
                }
            } /* no inputs file: the build of the page failed, and a failed page is never stamped */
            free(path);
        }
        int64_t took = read_ms(j->dir, chars->v[i]);
        ms[kept] = took > 0 ? (uint32_t)took : 0;
        VEC_PUSH(&pages, page);
        kept++;
    }
    span_end();

    for (size_t k = 0; k < n; k++) {
        free(job[k].dir);
        sb_free(&job[k].list);
    }
    remove_tree(base);
    job_temp_base = NULL;
    util_die_hook = NULL;
    free(base);
    free(job);
    free(assign);
    free(known);
    if (logs_out) *logs_out = logs;
    else free(logs);
    *ms_out = ms;
    return pages;
}

/* The characters whose output is not what a stamp would vouch for are not stamped, and their old stamps go: a run that does
 * not use the measured results of the out-root (--no-measured, --merge-measured, --pages) writes other files than a plain
 * run, so a stamp made before it must not pass for one made after. */
static void remove_stamp(const char *out_root, int64_t id)
{
    char *path = gen_outputs_stamp_path(out_root, id);
    remove(path);
    free(path);
}

/* Are ids exactly the 59 characters, in order (what --changed selects when every character is stale)? */
static bool all_characters(const GenCharIds *ids)
{
    GenCharIds all = gen_outputs_all_chars();
    bool same = ids->n == all.n;
    for (size_t i = 0; same && i < ids->n; i++) same = ids->v[i] == all.v[i];
    VEC_FREE(&all);
    return same;
}

/* The files of the mismatch report that belong to one character, noted in its log (written by this run or left there). */
static void note_report_files(InputLog *log, const char *docs_dir, int64_t id)
{
    char *folder = util_path_join(docs_dir, "mismatches");
    const char *exts[] = {".json", ".md"};
    input_log_push(log);
    for (size_t i = 0; i < sizeof exts / sizeof *exts; i++) {
        char *path = gen_outputs_char_file(folder, id, exts[i]);
        input_log_note_written(path);
        free(path);
    }
    input_log_pop();
    free(folder);
}

int main(int argc, char **argv)
{
    const char *spec = NULL, *out_root = NULL, *page_dir = NULL, *measured_path = NULL;
    const char *repo_root = NULL, *disc = NULL, *dump_dir = NULL, *jobs_text = NULL;
    const char *patch_id_option = NULL;
    bool check = false, no_measured = false, changed = false, dump_inputs = false, stale = false;
    const char *usage = "usage: gen_movelists [--check | --pages DIR | --dump-pages DIR | --changed | --stale-measured] [--chars IDS]\n"
                        "                     [--out-root DIR] [--merge-measured PATH] [--no-measured] [--disc DIR] [--jobs N]\n"
                        "                     [--patch-id ID]\n";

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            fputs(usage, stdout);
            puts("Write or validate the generated movelist outputs.");
            return 0;
        }
        if (!strcmp(arg, "--check")) {
            check = true;
            continue;
        }
        if (!strcmp(arg, "--changed")) {
            changed = true;
            continue;
        }
        if (!strcmp(arg, "--stale-measured")) { /* reports; writes nothing */
            stale = true;
            continue;
        }
        if (!strcmp(arg, "--no-measured")) {
            no_measured = true;
            continue;
        }
        if (!strcmp(arg, "--dump-inputs")) { /* what the children of --jobs get: --dump-pages also writes char_XX.inputs */
            dump_inputs = true;
            continue;
        }

        const char *eq = strchr(arg, '=');
        size_t len = eq ? (size_t)(eq - arg) : strlen(arg);
        const struct { const char *name; const char **value; } options[] = {
            {"--chars", &spec}, {"--out-root", &out_root}, {"--pages", &page_dir},
            {"--merge-measured", &measured_path}, {"--disc", &disc}, {"--repo-root", &repo_root},
            {"--dump-pages", &dump_dir}, {"--jobs", &jobs_text}, {"--patch-id", &patch_id_option},
        };
        const char **option = NULL;
        for (size_t j = 0; j < sizeof options / sizeof *options; j++) {
            if (strlen(options[j].name) == len && !strncmp(arg, options[j].name, len)) {
                option = options[j].value;
                break;
            }
        }
        if (option && eq) *option = eq + 1;
        else if (option && i + 1 < argc && strncmp(argv[i + 1], "--", 2)) *option = argv[++i];
        else {
            fputs(usage, stderr);
            fprintf(stderr, "gen_movelists: invalid argument %s\n", arg);
            return 2;
        }
    }
    int64_t jobs = default_jobs();
    if (jobs_text && (!util_py_int(jobs_text, 10, &jobs) || jobs < 1 || jobs > MAX_JOBS)) {
        fputs(usage, stderr);
        fprintf(stderr, "gen_movelists: --jobs takes a number from 1 to %d\n", MAX_JOBS);
        return 2;
    }
    if ((dump_dir && (check || page_dir)) || (dump_inputs && !dump_dir) || (jobs_text && (check || page_dir)) ||
        (changed && (check || page_dir || dump_dir || measured_path || no_measured)) ||
        (stale && (check || changed || page_dir || dump_dir || measured_path || no_measured || jobs_text)) ||
        (patch_id_option && !stale)) {
        fputs(usage, stderr);
        return 2;
    }

    char *root = NULL;
    if ((!out_root && !dump_dir) || (!check && !page_dir && !repo_root)) {
        root = mod_version_find_root(".");
        if (!root) util_die("no repository found above the current directory");
    }
    if (!out_root) out_root = root;
    if (!repo_root) repo_root = root;
    GenCharIds chars = spec && *spec ? gen_page_parse_chars(spec) : gen_outputs_all_chars();
    int result = 0;
    if (check) {
        result = check_outputs(out_root, &chars);
    } else if (stale) {
        result = stale_measured(out_root, repo_root, disc, patch_id_option, &chars);
    } else if (dump_dir) {
        InputLog **logs = NULL;
        uint32_t *ms = NULL;
        GenCharIds failed = {0};
        GenPages pages;
        char *error_file = util_path_join(dump_dir, "error.txt");
        if (jobs > 1 && chars.n > 1) {
            /* the pages come from children (each given --jobs 1); the times that guide the split are those of the last dump here */
            pages = collect_parallel(&chars, (size_t)jobs, dump_dir, repo_root, disc, dump_inputs, dump_inputs ? &logs : NULL, &ms,
                                     &failed);
        } else {
            job_error_file = error_file; /* a run that dies says why there, for the parent of --jobs */
            util_die_hook = job_die;
            /* a test of the parent of --jobs makes the job of one character fail on purpose (never set outside the tests) */
            const char *fail = getenv("MVC2_GEN_TEST_FAIL_CHAR");
            int64_t fail_id;
            if (fail && *fail && util_py_int(fail, 16, &fail_id))
                for (size_t i = 0; i < chars.n; i++)
                    if (chars.v[i] == fail_id) util_die("test failure requested for character %s", fail);
            pages = collect_pages(&chars, NULL, repo_root, disc, dump_inputs ? &logs : NULL, &ms);
        }
        dump_pages(&pages, dump_dir);
        dump_extras(&pages, dump_dir, logs, ms);
        for (size_t i = 0; logs && i < pages.n; i++)
            if (logs[i]) input_log_free(logs[i]);
        free(logs);
        free(ms);
        gen_pages_free(&pages);
        util_die_hook = NULL;
        free(error_file);
        if (failed.n) {
            fputs("gen_movelists: the jobs of these characters failed, their pages were not written:", stderr);
            for (size_t i = 0; i < failed.n; i++) fprintf(stderr, " %02llx", (unsigned long long)failed.v[i]);
            fputc('\n', stderr);
            result = 1;
        }
        VEC_FREE(&failed);
    } else {
        GenOutputs outs = gen_outputs_under(out_root);
        bool subset = spec && *spec;
        /* The stamps say what a run read; they are written only by a run that uses the out-root's own measured results. */
        bool stamps = !page_dir && !no_measured && !measured_path;
        if (changed) {
            GenCharIds extra = {0}, todo;
            if (spec && *spec) extra = chars;
            span_begin("gen.changed");
            char exe[32768]; /* the longest path Windows gives */
            if (!gen_outputs_exe_path(exe, sizeof exe)) util_die("cannot get the path of this program");
            todo = gen_outputs_changed_chars(out_root, repo_root, disc, exe, &extra);
            span_end();
            VEC_FREE(&chars); /* the ids of extra, when --chars was given, are in todo */
            chars = todo;
            /* a selection of exactly the 59 is a full run: INDEX.md written from the pages alone (not merged into one that may be
             * damaged) and the files of ids no page has removed, as a run without --changed does */
            subset = !all_characters(&chars);
            fputs("changed: ", stdout);
            for (size_t i = 0; i < chars.n; i++) printf("%s%02llx", i ? "," : "", (unsigned long long)chars.v[i]);
            puts(chars.n ? "" : "none");
            if (!chars.n) {
                gen_outputs_free(&outs);
                VEC_FREE(&chars);
                free(root);
                return 0;
            }
        }
        InputLog **logs = NULL;
        uint32_t *ms = NULL;
        GenCharIds failed = {0};
        GenPages pages;
        /* The pages come from child processes when there are two characters or more and --jobs allows two; --pages only reads them. */
        if (!page_dir && jobs > 1 && chars.n > 1) {
            char *times = stamps_folder(out_root);
            pages = collect_parallel(&chars, (size_t)jobs, times, repo_root, disc, stamps, stamps ? &logs : NULL, &ms, &failed);
            free(times);
            if (failed.n) { /* the output of the jobs that worked is written as a subset run writes it; nothing for the others */
                GenCharIds built = {0};
                for (size_t i = 0; i < pages.n; i++) VEC_PUSH(&built, pages.v[i].char_id);
                VEC_FREE(&chars);
                chars = built;
                subset = true;
            }
        } else {
            pages = collect_pages(&chars, page_dir, repo_root, disc, stamps ? &logs : NULL, page_dir ? NULL : &ms);
        }
        if (!pages.n && failed.n) { /* every job failed: there is nothing to write */
            fputs("gen_movelists: nothing written, the jobs of these characters failed:", stderr);
            for (size_t i = 0; i < failed.n; i++) fprintf(stderr, " %02llx", (unsigned long long)failed.v[i]);
            fputc('\n', stderr);
            free(logs);
            free(ms);
            VEC_FREE(&failed);
            gen_pages_free(&pages);
            gen_outputs_free(&outs);
            VEC_FREE(&chars);
            free(root);
            return 1;
        }
        size_t rows = 0;
        for (size_t i = 0; i < pages.n; i++) rows += pages.v[i].rows.n;
        /* each built character's measured file is noted before the measured results are looked for and parsed: a file created or
         * changed after its note makes the stamp stale, so a page merged without it is never stamped with its new state */
        for (size_t i = 0; logs && i < pages.n; i++) {
            if (!logs[i]) continue;
            char *file = gen_outputs_char_file(outs.measured, pages.v[i].char_id, ".txt");
            input_log_push(logs[i]);
            input_log_note_file(file);
            input_log_pop();
            free(file);
        }
        if (!measured_path && !no_measured && util_file_exists(outs.measured)) measured_path = outs.measured;
        PyJson *mismatches = NULL;
        if (measured_path) {
            /* the measured files are noted per character above, not as a listing every character would depend on */
            bool was = input_log_suspend(true);
            GenMeasurements measured = gen_merge_parse_measured(measured_path);
            if (!page_dir) fill_air_outcomes(&pages, &measured, repo_root, disc);
            mismatches = gen_merge_measured(&pages, &measured);

            gen_merge_measurements_free(&measured);
            input_log_suspend(was);
        }
        char *reports = util_path_join(outs.docs_dir, "mismatches");
        if (!mismatches && stamps && util_file_exists(reports))
            mismatches = pyjson_new_array(); /* clear the built characters' old reports when measured results are gone */
        /* the shared stamp vouches for the shared outputs this run writes when it writes them whole, or merges into ones it vouched
         * for (checked before they are written) */
        bool shared_trusted = !subset || gen_outputs_shared_current(out_root);
        span_begin("gen.outputs");
        gen_outputs_write_all_logged(&pages, &outs, subset, logs);
        if (mismatches) gen_outputs_write_mismatches(reports, mismatches, subset ? &chars : NULL);
        free(reports);
        for (size_t i = 0; logs && i < pages.n; i++)
            if (logs[i]) note_report_files(logs[i], outs.docs_dir, pages.v[i].char_id);
        if (!gen_outputs_shared_stamp_put(out_root, shared_trusted)) {
            char *shared_stamp = gen_outputs_shared_stamp_path(out_root);
            fprintf(stderr, "gen_movelists: cannot write %s\n", shared_stamp);
            free(shared_stamp);
        }
        span_end();
        for (size_t i = 0; i < pages.n; i++) {
            if (!logs || !logs[i]) {
                remove_stamp(out_root, pages.v[i].char_id);
                continue;
            }
            char *stamp = gen_outputs_stamp_path(out_root, pages.v[i].char_id);
            if (!gen_stamp_write(stamp, logs[i])) fprintf(stderr, "gen_movelists: cannot write %s\n", stamp);
            free(stamp);
            input_log_free(logs[i]);
        }
        free(logs);
        if (ms) { /* how long each build took, for the split of the next run with --jobs */
            char *folder = stamps_folder(out_root);
            for (size_t i = 0; i < pages.n; i++) write_ms(folder, pages.v[i].char_id, ms[i]);
            free(folder);
            free(ms);
        }
        printf("%zu characters, %zu rows", pages.n, rows);
        if (mismatches) printf(", %zu mismatches", pyjson_arr_len(mismatches));
        putchar('\n');
        pyjson_free(mismatches);
        gen_pages_free(&pages);
        gen_outputs_free(&outs);
        for (size_t i = 0; i < failed.n; i++) remove_stamp(out_root, failed.v[i]); /* their outputs are old: --changed must build them */
        if (failed.n) {
            fputs("gen_movelists: the jobs of these characters failed, their files were not written:", stderr);
            for (size_t i = 0; i < failed.n; i++) fprintf(stderr, " %02llx", (unsigned long long)failed.v[i]);
            fputc('\n', stderr);
            result = 1;
        }
        VEC_FREE(&failed);
    }
    VEC_FREE(&chars);
    free(root);
    return result;
}
