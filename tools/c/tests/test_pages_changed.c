/* The suite pages_changed: `gen_movelists --changed` builds only the characters whose inputs changed.
 *
 * Everything runs on a copy of the repository's inputs under test_tmp() (the sources and headers the pages read, the
 * 59 PLxx_DAT.BIN, the overrides, fmac_dc.tsv; hard links where the filesystem allows, so that nothing is copied and an edit
 * replaces the file instead of writing through to the original) and, for the --changed cases, on two out-roots holding a copy of
 * tools/movelist_measured. "All the characters" are the six of CAST here: the suite sets MVC2_GEN_TEST_ALL, which stands for the
 * 59 in this process and in the programs it starts (gen_outputs_all_chars). What the 59 themselves give is checked by
 * pages_generated, which builds them with no list; here only the default list is looked at (case_all_chars).
 * The built gen_movelists.exe (next to the runner) builds the whole set in three runs (the starting
 * run, the reference tree, and the full run with failing children at the end; all with the default --jobs, so in child
 * processes), once more on out2 (--changed after INDEX.md damaged there: all of them, written as a full run writes them) and, for
 * single characters, a few times more; the selections that name all the characters (pl_bounce.c touched, the
 * executable changed or moved, another repository root or disc folder, INDEX.md missing, INDEX.md or the mismatch index changed)
 * call gen_outputs_changed_chars, the function --changed calls, and build nothing; the program run through another spelling of
 * its path (upper case, its 8.3 name) builds nothing either. Three more cases are about --jobs: --chars 00,05,22 with --jobs 1 and --jobs 2
 * (equal files and stamps, children shown by the gen.jobs span,
 * the parallel --dump-pages equal to the serial one), a run whose children all fail (a repository folder with no data/char_00.c)
 * and, last, one full run on out1 in which the children of some characters fail on purpose (MVC2_GEN_TEST_FAIL_CHAR, read only by a
 * --dump-pages run): the files of the failed characters stay and their stamps are gone.
 * Part 1 tests --jobs and missing measurements without a full run. Part 2 checks stamps, selection and the executable.
 * Part 3 compares with a second full run and checks recovery after INDEX.md damage. Part 4 tests failing children.
 * A whole run shares one initial tree. In parallel, parts 2 and 4 run in the same child. Part 4 rechecks the stamps
 * and reuses the tree only if part 2 just passed in the same scratch folder. Otherwise it builds a fresh tree.
 * A part whose first full run fails ends there: every later case compares with the tree of that run.
 *
 * The out-roots start with the char_XX.ms times of the last pages store fill (seed_times), so that the full runs split the
 * characters between their jobs by weight from the start. A run that names no --jobs is given MVC2_GEN_JOBS's value, at
 * least 2, when a parallel test run sets it (jobs_for_runs), else gen_movelists' default. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gen_page.h"
#include "gen_stamp.h"
#include "input_log.h"
#include "netplay_test.h"
#include "proc.h"
#include "test.h"
#include "util.h"

#include <windows.h> /* last: it defines names the project headers use */

void suite_pages_changed(void);

TEST_SUITE_PARTS(4)

/* What "all characters" means here, sorted: 00, 05, 0e and 22 are the ones the cases name, 29 and 38 are quick to build. */
#define CAST "00,05,0e,22,29,38"

/* ---- files ---- */

static char *program_path(const char *name)
{
    return util_path_join(test_build_dir(), name);
}

static void make_parent(const char *path)
{
    char *dir = util_xstrdup(path), *cut = strrchr(dir, '/'), *back = strrchr(dir, '\\');
    if (back && (!cut || back > cut)) cut = back;
    if (cut) {
        *cut = 0;
        util_mkdirs(dir);
    }
    free(dir);
}

/* to_root/rel becomes a hard link of from_root/rel (a copy when the filesystem has no links). */
static void link_one(const char *from_root, const char *to_root, const char *rel, bool copy)
{
    char *a = util_path_join(from_root, rel), *b = util_path_join(to_root, rel);
    make_parent(b);
    if (copy || !CreateHardLinkA(b, a, NULL)) CHECK(CopyFileA(a, b, FALSE) != 0);
    free(a);
    free(b);
}

static void link_glob(const char *from_root, const char *to_root, const char *dir, const char *pattern, bool copy)
{
    char *from = util_path_join(from_root, dir);
    StrList names = util_list_dir(from, pattern);
    for (size_t i = 0; i < names.n; i++) {
        char *rel = util_path_join(dir, names.v[i]);
        link_one(from_root, to_root, rel, copy);
        free(rel);
    }
    strlist_free(&names);
    free(from);
}

static bool get_mtime(const char *path, FILETIME *ft)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    bool ok;
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = GetFileTime(h, NULL, NULL, ft) != 0;
    CloseHandle(h);
    return ok;
}

static void set_mtime(const char *path, const FILETIME *ft)
{
    HANDLE h = CreateFileA(path, GENERIC_READ | FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    if (h == INVALID_HANDLE_VALUE) return;
    SetFileTime(h, NULL, NULL, ft);
    CloseHandle(h);
}

/* Replaces the file at path by new text: the old name is deleted first, so that a hard link of an original is never
 * written through. With restore_time, the file gets that last write time (the state it had). */
static void replace_file(const char *path, const char *text, const FILETIME *restore_time)
{
    DeleteFileA(path);
    CHECK(util_write_bytes(path, text, strlen(text)));
    if (restore_time) set_mtime(path, restore_time);
}

/* One edit of a file of the copy; undo puts the old text and time back. */
typedef struct {
    char *path, *old_text;
    FILETIME old_time;
} Edit;

static Edit edit_start(const char *root, const char *rel, const char *from, const char *to_or_append)
{
    Edit e = {0};
    e.path = util_path_join(root, rel);
    e.old_text = util_read_text(e.path);
    CHECK(e.old_text != NULL);
    CHECK(get_mtime(e.path, &e.old_time));
    if (e.old_text) {
        StrBuf sb;
        sb_init(&sb);
        if (from) {
            char *at = strstr(e.old_text, from);
            CHECK(at != NULL);
            if (at) sb_printf(&sb, "%.*s%s%s", (int)(at - e.old_text), e.old_text, to_or_append, at + strlen(from));
            else sb_printf(&sb, "%s", e.old_text);
        } else {
            sb_printf(&sb, "%s%s", e.old_text, to_or_append);
        }
        replace_file(e.path, sb.s, NULL);
        sb_free(&sb);
    }
    return e;
}

static void edit_undo(Edit *e)
{
    if (e->old_text) replace_file(e->path, e->old_text, &e->old_time);
    free(e->old_text);
    free(e->path);
    memset(e, 0, sizeof *e);
}

/* ---- trees ---- */

/* Every file under dir, as a path relative to base with / (without the stamps folder), in the order found. */
static void walk(const char *base, const char *dir, StrList *out)
{
    char *pattern = util_path_join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pattern, &fd);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char *path;
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        path = util_path_join(dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            walk(base, path, out);
        } else {
            const char *rel = path + strlen(base);
            while (*rel == '/' || *rel == '\\') rel++;
            strlist_push(out, rel);
        }
        free(path);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static StrList tree_files(const char *root)
{
    StrList files = {0}, kept = {0};
    walk(root, root, &files);
    for (size_t i = 0; i < files.n; i++) {
        for (char *p = files.v[i]; *p; p++)
            if (*p == '\\') *p = '/';
        if (strncmp(files.v[i], "tools/movelist_stamps/", 22)) strlist_push(&kept, files.v[i]);
    }
    strlist_free(&files);
    qsort(kept.v, kept.n, sizeof *kept.v, cmp_str);
    return kept;
}

/* The stamp files with their sizes and times. */
static StrList stamp_states(const char *root)
{
    StrList lines = {0};
    char *dir = util_path_join(root, "tools/movelist_stamps");
    StrList names = util_list_dir(dir, "char_*.txt");
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(dir, names.v[i]);
        long long size;
        unsigned long long time;
        StrBuf sb;
        input_log_file_state(path, &size, &time);
        sb_init(&sb);
        sb_printf(&sb, "%s\t%lld\t%llu", names.v[i], size, time);
        strlist_push(&lines, sb.s);
        sb_free(&sb);
        free(path);
    }
    strlist_free(&names);
    free(dir);
    return lines;
}

/* One line per file of the tree: its path, size and last write time. */
static StrList tree_states(const char *root)
{
    StrList files = tree_files(root), lines = {0};
    for (size_t i = 0; i < files.n; i++) {
        char *path = util_path_join(root, files.v[i]);
        long long size;
        unsigned long long time;
        StrBuf sb;
        input_log_file_state(path, &size, &time);
        sb_init(&sb);
        sb_printf(&sb, "%s\t%lld\t%llu", files.v[i], size, time);
        strlist_push(&lines, sb.s);
        sb_free(&sb);
        free(path);
    }
    strlist_free(&files);
    return lines;
}

static bool same_lines(const StrList *a, const StrList *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (strcmp(a->v[i], b->v[i])) return false;
    return true;
}

/* The files of the trees (without the stamps) equal byte for byte; the first difference is printed. */
static bool trees_equal(const char *a, const char *b)
{
    StrList fa = tree_files(a), fb = tree_files(b);
    bool ok = fa.n == fb.n;
    printf("pages_changed: comparing %zu files of %s with %zu of %s\n", fa.n, a, fb.n, b);
    for (size_t i = 0; ok && i < fa.n; i++) {
        if (strcmp(fa.v[i], fb.v[i])) {
            printf("pages_changed: the lists differ at %s and %s\n", fa.v[i], fb.v[i]);
            ok = false;
            break;
        }
        char *pa = util_path_join(a, fa.v[i]), *pb = util_path_join(b, fb.v[i]);
        size_t na = 0, nb = 0;
        unsigned char *da = util_read_bytes(pa, &na), *db = util_read_bytes(pb, &nb);
        if (!da || !db || na != nb || memcmp(da, db, na)) {
            printf("pages_changed: %s differs\n", fa.v[i]);
            ok = false;
        }
        free(da);
        free(db);
        free(pa);
        free(pb);
    }
    strlist_free(&fa);
    strlist_free(&fb);
    return ok;
}

/* ---- runs of gen_movelists ---- */

/* The --jobs given to a run that names none, as text in buf, or NULL to give none (gen_movelists' own default). Under a
 * parallel test run MVC2_GEN_JOBS caps the processes of a run that names no --jobs (tests/runner.c); the cases here need a full
 * run made by child processes (case_jobs_partial makes some of them fail on purpose), so the value is at least 2. */
static const char *jobs_for_runs(char buf[16])
{
    const char *env = getenv("MVC2_GEN_JOBS");
    int64_t n;
    if (!env || !*env || !util_py_int(env, 10, &n) || n < 1 || n > 64) return NULL;
    snprintf(buf, 16, "%d", n < 2 ? 2 : (int)n);
    return buf;
}

/* The char_XX.ms times of the last pages store fill (<build>/suite_times/gen_ms, test_pages_generated.c) copied into
 * out_root's stamps folder, where gen_movelists reads them to balance the characters between its jobs: a full run on a fresh
 * out-root would otherwise split them blindly. Only files of 1 to 10 digits are copied (gen_movelists reads nothing else);
 * a run writes its own times over them. The stamps folder holds them beside the stamps, which they are not
 * (stamp_states and tree_files look at neither). */
static void seed_times(const char *out_root)
{
    char *from = util_path_join(test_build_dir(), "suite_times/gen_ms"), *to = util_path_join(out_root, "tools/movelist_stamps");
    StrList names = util_list_dir(from, "char_*.ms");
    if (names.n) util_mkdirs(to);
    for (size_t i = 0; i < names.n; i++) {
        char *a = util_path_join(from, names.v[i]), *b = util_path_join(to, names.v[i]);
        size_t len = 0, n, digits;
        unsigned char *data = util_read_bytes(a, &len);
        if (data) {
            n = len;
            while (n && (data[n - 1] == '\n' || data[n - 1] == '\r')) n--;
            for (digits = 0; digits < n && data[digits] >= '0' && data[digits] <= '9'; digits++) {}
            if (digits == n && n >= 1 && n <= 10) util_write_bytes(b, data, n); /* a file that cannot be written only costs balance */
        }
        free(data);
        free(a);
        free(b);
    }
    strlist_free(&names);
    free(to);
    free(from);
}

/* Runs the built gen_movelists with the arguments after --repo-root and --out-root; the standard output goes to *out, the
 * standard error to *err (either may be NULL). A run whose arguments name no --jobs gets jobs_for_runs' value. */
static int run_gen_exe(const char *program, const char *repo, const char *out_root, const char *const *extra, size_t n_extra,
                       char **out, char **errout)
{
    char *exe = program ? util_xstrdup(program) : program_path("gen_movelists.exe");
    const char *argv[14];
    size_t argc = 0;
    ProcResult res;
    ProcOptions opt = {0};
    char *err = NULL, jobs_buf[16];
    const char *jobs = jobs_for_runs(jobs_buf);
    int code = -1;
    argv[argc++] = exe;
    argv[argc++] = "--repo-root";
    argv[argc++] = repo;
    argv[argc++] = "--out-root";
    argv[argc++] = out_root;
    for (size_t i = 0; i < n_extra && argc < sizeof argv / sizeof *argv; i++) {
        if (!strcmp(extra[i], "--jobs")) jobs = NULL;
        argv[argc++] = extra[i];
    }
    if (jobs && argc + 2 <= sizeof argv / sizeof *argv) {
        argv[argc++] = "--jobs";
        argv[argc++] = jobs;
    }
    opt.timeout_ms = 900000;
    if (out) *out = util_xstrdup("");
    if (errout) *errout = util_xstrdup("");
    if (proc_run(argv, argc, &opt, &res, &err, NULL)) {
        code = res.code;
        if (code) fprintf(stderr, "pages_changed: gen_movelists exit %d: %s%s\n", code, res.out ? res.out : "", res.err ? res.err : "");
        if (out) {
            free(*out);
            *out = util_xstrdup(res.out ? res.out : "");
        }
        if (errout) {
            free(*errout);
            *errout = util_xstrdup(res.err ? res.err : "");
        }
        proc_result_free(&res);
    } else {
        fprintf(stderr, "pages_changed: cannot run %s: %s\n", exe, err ? err : "");
        free(err);
    }
    free(exe);
    return code;
}

static int run_gen_err(const char *repo, const char *out_root, const char *const *extra, size_t n_extra, char **out, char **errout)
{
    return run_gen_exe(NULL, repo, out_root, extra, n_extra, out, errout);
}

static int run_gen(const char *repo, const char *out_root, const char *const *extra, size_t n_extra, char **out)
{
    return run_gen_err(repo, out_root, extra, n_extra, out, NULL);
}

/* The line of the output that starts with prefix, without it and the line end; "" when there is none. */
static char *line_after(const char *text, const char *prefix)
{
    const char *at = text;
    size_t n = strlen(prefix);
    while ((at = strstr(at, prefix)) != NULL) {
        if (at == text || at[-1] == '\n') {
            size_t len = strcspn(at + n, "\r\n");
            return util_xstrndup(at + n, len);
        }
        at += n;
    }
    return util_xstrdup("");
}

static char *id_list(const GenCharIds *ids)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < ids->n; i++) sb_printf(&sb, "%s%02llx", i ? "," : "", (unsigned long long)ids->v[i]);
    return sb_take(&sb);
}

/* ---- the trees of the suite ---- */

typedef struct {
    char *repo, *out1, *out2;
    char *exe;    /* the built gen_movelists.exe, as the stamps list it */
    char *keys05; /* what the stamp of 05 from the full run lists (stamp_keys) */
    GenCharIds cast; /* the ids of CAST */
} Trees;

static void copy_inputs(const char *to)
{
    link_glob(test_root(), to, "src", "*.c", false);
    link_glob(test_root(), to, "src/dc", "*.c", false);
    link_glob(test_root(), to, "src/rules", "*.h", false); /* the rows of the rule tables, included in pl_bounce.c and the others */
    link_glob(test_root(), to, "include", "*.h", false);
    link_glob(test_root(), to, "ports/build-dist/disc", "PL*_DAT.BIN", false);
    link_glob(test_root(), to, "tools/move_editor/move_overrides", "char_*.json", true);
    link_one(test_root(), to, "ports/port/data/fmac_dc.tsv", true);
    link_one(test_root(), to, "data/char_05.c", true); /* no page reads it: a stamp does not list it */
}

/* Only the next call in this process can reuse a successful part 2. */
static char part2_root[MAX_PATH + 1];

static char *fresh_dir(const char *name)
{
    char *base = util_path_join(test_tmp(), "pages_changed"), *dir;
    util_mkdirs(base);
    dir = util_path_join(base, name);
    np_rmtree(dir);
    CHECK(!util_file_exists(dir));
    CHECK(util_mkdirs(dir));
    free(base);
    return dir;
}

static void put_measured(const char *out_root)
{
    char *to = util_path_join(out_root, "tools/movelist_measured");
    CHECK(util_mkdirs(to));
    link_glob(test_root(), out_root, "tools/movelist_measured", "char_*.txt", true);
    free(to);
}

/* The stamp of id as text (malloc'ed; NULL when missing). */
static char *stamp_text(const char *out_root, int64_t id)
{
    char *path = gen_outputs_stamp_path(out_root, id), *text = util_read_text(path);
    free(path);
    return text;
}

static bool stamp_has_file(const char *out_root, int64_t id, const char *tail)
{
    char *path = gen_outputs_stamp_path(out_root, id);
    InputLog *log = input_log_new();
    bool found = false;
    CHECK(gen_stamp_read(path, log));
    for (size_t i = 0; i < input_log_file_count(log) && !found; i++) {
        const char *p = input_log_file_at(log, i);
        size_t n = strlen(p), t = strlen(tail);
        found = n >= t && !_stricmp(p + n - t, tail);
    }
    input_log_free(log);
    free(path);
    return found;
}

/* What a stamp lists, by what each entry is about and not by the state it holds, one line per entry in the order of the text:
 * `F path`, `D dir pattern`, `T dir pattern tag`, `V domain key`. */
static char *stamp_keys(const char *text)
{
    StrList lines = util_py_splitlines(text, false);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        size_t keep = f.n && !strcmp(f.v[0], "T") ? 4 : f.n && (!strcmp(f.v[0], "D") || !strcmp(f.v[0], "V")) ? 3 : f.n && !strcmp(f.v[0], "F") ? 2 : 0;
        for (size_t j = 0; j < keep && j < f.n; j++) sb_printf(&sb, "%s%s", j ? "\t" : "", f.v[j]);
        if (keep) sb_putc(&sb, '\n');
        strlist_free(&f);
    }
    strlist_free(&lines);
    return sb_take(&sb);
}

static GenCharIds changed_set(const Trees *t, const GenCharIds *extra)
{
    return gen_outputs_changed_chars(t->out1, t->repo, NULL, t->exe, extra);
}

/* The selection of --changed on out_root (built from t's repository copy) is want. */
static void check_set_in(const Trees *t, const char *out_root, const GenCharIds *extra, const char *want, const char *what)
{
    GenCharIds got = gen_outputs_changed_chars(out_root, t->repo, NULL, t->exe, extra);
    char *text = id_list(&got);
    if (strcmp(text, want)) printf("pages_changed: %s: the selection is [%s], expected [%s]\n", what, text, want);
    CHECK_STR_EQ(text, want);
    free(text);
    VEC_FREE(&got);
}

static void check_set(const Trees *t, const GenCharIds *extra, const char *want, const char *what)
{
    check_set_in(t, t->out1, extra, want, what);
}

static char *all_ids(void)
{
    GenCharIds all = gen_outputs_all_chars();
    char *text = id_list(&all);
    VEC_FREE(&all);
    return text;
}

/* ---- the cases ---- */

/* Without MVC2_GEN_TEST_ALL all the characters are the 59, and --changed on an out-root with no outputs selects them; with it they
 * are CAST. Leaves the variable set. */
static void case_all_chars(Trees *t)
{
    char *empty = fresh_dir("empty"), *text;
    StrBuf want;
    sb_init(&want);
    for (int id = 0; id < 59; id++) sb_printf(&want, "%s%02x", id ? "," : "", id);
    _putenv("MVC2_GEN_TEST_ALL=");
    text = all_ids();
    CHECK_STR_EQ(text, want.s);
    free(text);
    check_set_in(t, empty, NULL, want.s, "an empty out-root, the real cast");
    sb_free(&want);
    _putenv_s("MVC2_GEN_TEST_ALL", CAST);
    text = all_ids();
    CHECK_STR_EQ(text, CAST);
    free(text);
    check_set_in(t, empty, NULL, CAST, "an empty out-root, the cast of the suite");
    t->cast = gen_outputs_all_chars();
    free(empty);
}

/* out1 is the tree of a full run: every character has a current stamp that lists what every stamp lists, and --changed
 * selects nothing. */
static void check_full_stamps(Trees *t)
{
    for (size_t i = 0; i < t->cast.n; i++) {
        int64_t id = t->cast.v[i];
        char *text = stamp_text(t->out1, id);
        CHECK(text != NULL);
        if (text) {
            CHECK(gen_stamp_text_current(text));
            CHECK(strstr(text, "gen_movelists.exe") != NULL); /* the generator's own executable */
        }
        if (text && id == 0x05) t->keys05 = stamp_keys(text);
        free(text);
        CHECK(stamp_has_file(t->out1, id, "/src/pl_bounce.c"));
        CHECK(stamp_has_file(t->out1, id, "/src/rules/bounce_rules.h")); /* and the row file the bounce rules are read from */
        CHECK(stamp_has_file(t->out1, id, "/ports/build-dist/disc/PL00_DAT.BIN")); /* the reads before the loop */
    }
    check_set(t, NULL, "", "after the full run");
}

/* False when the run failed (run_gen_exe prints its message, which names the characters): there is no tree to go on with. */
static bool case_full_run(Trees *t)
{
    int code = run_gen(t->repo, t->out1, NULL, 0, NULL);
    CHECK_INT_EQ(code, 0);
    if (code) return false;
    check_full_stamps(t);
    return true;
}

/* A character's stamp lists its own outputs, and not another's. */
static void case_stamp_content(const Trees *t)
{
    CHECK(stamp_has_file(t->out1, 0x05, "/ports/port/dist/movelists/char_05.ml"));
    CHECK(stamp_has_file(t->out1, 0x05, "/tools/movelist_measure_jobs/char_05.txt"));
    CHECK(stamp_has_file(t->out1, 0x05, "/tools/movelist_measured/char_05.txt"));
    CHECK(stamp_has_file(t->out1, 0x05, "/docs/movelists/mismatches/char_05.json"));
    CHECK(!stamp_has_file(t->out1, 0x05, "/ports/port/dist/movelists/char_00.ml"));
    CHECK(!stamp_has_file(t->out1, 0x00, "/tools/movelist_measured/char_05.txt"));
}

/* R7: the files a stamp lists decide; a shared file listed by every stamp stales every character. */
static void case_selection_shared(const Trees *t)
{
    GenCharIds listed = {0};
    char *want_list, *all = all_ids();
    Edit e;
    for (size_t i = 0; i < t->cast.n; i++)
        if (stamp_has_file(t->out1, t->cast.v[i], "/src/pl_bounce.c")) VEC_PUSH(&listed, t->cast.v[i]);
    printf("pages_changed: src/pl_bounce.c is listed by %zu of %zu stamps\n", listed.n, t->cast.n);
    want_list = id_list(&listed);
    CHECK_INT_EQ(listed.n, t->cast.n);

    e = edit_start(t->repo, "src/pl_bounce.c", NULL, "\n/* touched by the test */\n");
    check_set(t, NULL, want_list, "pl_bounce.c touched: the characters whose stamps list it");
    check_set(t, NULL, all, "pl_bounce.c touched: all");
    edit_undo(&e);
    check_set(t, NULL, "", "pl_bounce.c back as it was");

    /* the bounce rules' row file is read by every build too: an edit of a rule row stales every character */
    e = edit_start(t->repo, "src/rules/bounce_rules.h", NULL, "\n/* touched by the test */\n");
    check_set(t, NULL, all, "bounce_rules.h touched: all");
    edit_undo(&e);
    check_set(t, NULL, "", "bounce_rules.h back as it was");

    /* the program at another path (another worktree, a copied exe): its code may differ, so every stamp is out of date */
    {
        char *other = program_path("gen_movelists_copy.exe");
        GenCharIds got = gen_outputs_changed_chars(t->out1, t->repo, NULL, other, NULL);
        char *text = id_list(&got);
        CHECK_STR_EQ(text, all);
        free(text);
        VEC_FREE(&got);
        free(other);
    }

    /* the executable's entry with another size, in every stamp: another build of the generator is not the same build */
    {
        char *texts[GEN_ALL_CHARS];
        for (size_t i = 0; i < t->cast.n; i++) {
            char *path = gen_outputs_stamp_path(t->out1, t->cast.v[i]), *at, *line_end, *size_end;
            StrBuf sb;
            texts[i] = stamp_text(t->out1, t->cast.v[i]);
            CHECK(texts[i] != NULL);
            if (!texts[i]) texts[i] = util_xstrdup("");
            at = strstr(texts[i], "gen_movelists.exe\t");
            CHECK(at != NULL);
            sb_init(&sb);
            if (at) {
                at += strlen("gen_movelists.exe\t"); /* the size field */
                size_end = strchr(at, '\t');
                line_end = size_end;
                sb_printf(&sb, "%.*s%s%s", (int)(at - texts[i]), texts[i], "1", line_end ? line_end : "");
            } else {
                sb_printf(&sb, "%s", texts[i]);
            }
            replace_file(path, sb.s, NULL);
            sb_free(&sb);
            free(path);
        }
        check_set(t, NULL, all, "the exe entry with another size: all");
        for (size_t i = 0; i < t->cast.n; i++) {
            char *path = gen_outputs_stamp_path(t->out1, t->cast.v[i]);
            replace_file(path, texts[i], NULL);
            free(path);
            free(texts[i]);
        }
        check_set(t, NULL, "", "the stamps put back");
    }
    VEC_FREE(&listed);
    free(want_list);
    free(all);
}

/* What else the selection takes into account, without building. */
static void case_selection_other(const Trees *t)
{
    GenCharIds extra = {0}, none;
    char *all = all_ids(), *stamp, *kept, *index, *hidden;
    VEC_PUSH(&extra, 0x22);
    check_set(t, &extra, "22", "--chars 22 with every stamp current");
    VEC_PUSH(&extra, 0x40); /* not a character of the game: built as asked */
    check_set(t, &extra, "22,40", "an id beyond the 59");
    VEC_FREE(&extra);

    stamp = gen_outputs_stamp_path(t->out1, 0x0e);
    kept = util_read_text(stamp);
    CHECK(kept != NULL);
    remove(stamp);
    check_set(t, NULL, "0e", "a stamp deleted");
    if (kept) replace_file(stamp, kept, NULL);
    free(kept);
    free(stamp);

    none = gen_outputs_changed_chars(t->out1, test_root(), NULL, t->exe, NULL); /* the stamps were made for the copy */
    {
        char *text = id_list(&none);
        CHECK_STR_EQ(text, all);
        free(text);
    }
    VEC_FREE(&none);
    none = gen_outputs_changed_chars(t->out1, t->repo, test_root(), t->exe, NULL); /* another disc folder than the one used */
    {
        char *text = id_list(&none);
        CHECK_STR_EQ(text, all);
        free(text);
    }
    VEC_FREE(&none);

    index = util_path_join(t->out1, "docs/movelists/INDEX.md");
    hidden = util_path_join(t->out1, "docs/movelists/INDEX.md.hidden");
    CHECK(MoveFileA(index, hidden) != 0);
    check_set(t, NULL, all, "INDEX.md missing: a subset run could not merge into it");
    CHECK(MoveFileA(hidden, index) != 0);
    check_set(t, NULL, "", "INDEX.md back");
    {
        /* the shared outputs changed outside the generator: a subset run would merge into a damaged INDEX.md (and leave a damaged
         * report index as it is), so every character is built, as a full run builds them */
        static const char *const shared[] = {"docs/movelists/INDEX.md", "docs/movelists/mismatches/INDEX.md"};
        for (size_t i = 0; i < sizeof shared / sizeof *shared; i++) {
            char what[96];
            Edit e = edit_start(t->out1, shared[i], NULL, "\ndamaged outside the generator\n");
            snprintf(what, sizeof what, "%s damaged: all", shared[i]);
            check_set(t, NULL, all, what);
            edit_undo(&e);
            snprintf(what, sizeof what, "%s put back", shared[i]);
            check_set(t, NULL, "", what);
        }
    }
    {
        /* the stamps and INDEX.md copied to another out-root: they list the first root's outputs, so none counts there */
        char *other = fresh_dir("copied"), *stamps = util_path_join(other, "tools/movelist_stamps");
        char *docs = util_path_join(other, "docs/movelists"), *index2 = util_path_join(docs, "INDEX.md"), *text;
        GenCharIds ids = gen_outputs_all_chars(), got;
        CHECK(util_mkdirs(stamps) && util_mkdirs(docs));
        CHECK(CopyFileA(index, index2, FALSE) != 0);
        for (size_t i = 0; i < ids.n; i++) {
            char *from = gen_outputs_stamp_path(t->out1, ids.v[i]), *to = gen_outputs_stamp_path(other, ids.v[i]);
            CHECK(CopyFileA(from, to, FALSE) != 0);
            free(from);
            free(to);
        }
        got = gen_outputs_changed_chars(other, t->repo, NULL, t->exe, NULL);
        text = id_list(&got);
        CHECK_STR_EQ(text, all);
        free(text);
        VEC_FREE(&got);
        VEC_FREE(&ids);
        free(index2);
        free(docs);
        free(stamps);
        free(other);
    }
    free(hidden);
    free(index);
    free(all);
}

/* What a touched file selects, without building: the DAT of 05 only 05; data/char_05.c nothing (no page reads it). */
static void case_selection_files(const Trees *t)
{
    char *dat = util_path_join(t->repo, "ports/build-dist/disc/PL05_DAT.BIN");
    Edit e = edit_start(t->repo, "data/char_05.c", NULL, "\n/* touched by the test */\n");
    check_set(t, NULL, "", "data/char_05.c touched: no stamp lists it");
    edit_undo(&e);
    DeleteFileA(dat); /* the copy is a hard link: the name is replaced, the original is not written */
    CHECK(util_write_bytes(dat, "not a DAT", 9));
    check_set(t, NULL, "05", "PL05_DAT.BIN touched: 05 only");
    DeleteFileA(dat);
    link_one(test_root(), t->repo, "ports/build-dist/disc/PL05_DAT.BIN", false);
    check_set(t, NULL, "", "PL05_DAT.BIN put back");
    free(dat);
}

/* The exe: nothing changed -> nothing built, no file touched. */
static void case_exe_none(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    StrList before = tree_states(t->out1), after;
    StrList stamps_before = stamp_states(t->out1), stamps_after;
    char *out = NULL, *line;
    CHECK_INT_EQ(run_gen(t->repo, t->out1, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    CHECK_STR_EQ(line, "none");
    CHECK(strstr(out, " characters, ") == NULL); /* it built nothing */
    free(line);
    free(out);
    after = tree_states(t->out1);
    CHECK(same_lines(&before, &after)); /* every file, the stamps folder excluded, with its time as it was */
    strlist_free(&before);
    strlist_free(&after);
    stamps_after = stamp_states(t->out1);
    CHECK(same_lines(&stamps_before, &stamps_after)); /* no stamp was written either */
    strlist_free(&stamps_before);
    strlist_free(&stamps_after);
}

/* The same program spelled otherwise (another case, its 8.3 short name when the volume keeps them) is the same program: the stamps
 * stay current, both for the selection given that spelling and for a --changed run started through it, which builds nothing. */
static void case_exe_spelling(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    char *upper = util_xstrdup(t->exe), short_path[MAX_PATH * 4];
    const char *spellings[2];
    size_t n = 0;
    DWORD len = GetShortPathNameA(t->exe, short_path, sizeof short_path);
    for (char *p = upper; *p; p++)
        if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    spellings[n++] = upper;
    if (len > 0 && len < sizeof short_path && _stricmp(short_path, t->exe)) spellings[n++] = short_path;
    else printf("pages_changed: no 8.3 name for %s, only the case is changed\n", t->exe);
    for (size_t i = 0; i < n; i++) {
        GenCharIds got = gen_outputs_changed_chars(t->out1, t->repo, NULL, spellings[i], NULL);
        char *text = id_list(&got), *out = NULL, *line;
        if (*text) printf("pages_changed: the program as %s: the selection is [%s]\n", spellings[i], text);
        CHECK_STR_EQ(text, "");
        free(text);
        VEC_FREE(&got);
        CHECK_INT_EQ(run_gen_exe(spellings[i], t->repo, t->out1, changed, 1, &out, NULL), 0);
        line = line_after(out, "changed: ");
        if (strcmp(line, "none")) printf("pages_changed: the program run as %s: changed: %s\n", spellings[i], line);
        CHECK_STR_EQ(line, "none");
        free(line);
        free(out);
    }
    check_set(t, NULL, "", "after the runs through other spellings");
    free(upper);
}

/* The exe: a touched file of one character -> that character only. */
static void case_exe_one(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    StrList before = tree_states(t->out1), after;
    char *out = NULL, *line;
    Edit e = edit_start(t->repo, "src/s_pl05.c", NULL, "\n/* touched by the test */\n");
    CHECK_INT_EQ(run_gen(t->repo, t->out1, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    CHECK_STR_EQ(line, "05");
    CHECK(strstr(out, "1 characters, ") != NULL);
    free(line);
    free(out);
    {
        /* the stamp this cold single-character run wrote lists what the full run's stamp of 05 listed */
        char *text = stamp_text(t->out1, 0x05), *keys = text ? stamp_keys(text) : NULL;
        CHECK(keys != NULL && t->keys05 != NULL && !strcmp(keys, t->keys05));
        if (keys && t->keys05 && strcmp(keys, t->keys05)) printf("pages_changed: the stamp of 05 lists other entries after the --changed run\n");
        free(keys);
        free(text);
    }
    after = tree_states(t->out1);
    {
        /* every file of another character is untouched (same size and time); 05's own files and the shared ones may change */
        size_t rewritten = 0, other = 0;
        for (size_t i = 0; i < after.n; i++) {
            const char *p = after.v[i];
            bool same = false;
            for (size_t j = 0; j < before.n && !same; j++) same = !strcmp(before.v[j], p);
            if (same) continue;
            rewritten++;
            if (!strstr(p, "char_05") && !strstr(p, "INDEX.md")) {
                other++;
                printf("pages_changed: unexpected rewrite: %s\n", p);
            }
        }
        printf("pages_changed: %zu files of the tree were rewritten for 05\n", rewritten);
        CHECK(rewritten > 0);
        CHECK_INT_EQ(other, 0);
    }
    strlist_free(&before);
    strlist_free(&after);
    check_set(t, NULL, "", "after the run for 05, with its source still touched");
    edit_undo(&e);
    check_set(t, NULL, "05", "the source put back");
}

/* R18: an output damaged outside the generator makes its character stale. */
static void case_exe_output(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    char *out = NULL, *line, *page = NULL, *good;
    StrList names;
    char *docs = util_path_join(t->out1, "docs/movelists");
    names = util_list_dir(docs, "char_05_*.txt");
    CHECK_INT_EQ(names.n, 1);
    if (names.n) page = util_path_join(docs, names.v[0]);
    strlist_free(&names);
    free(docs);
    if (!page) return;
    /* the source of 05 is back to the original: build it once more so that its stamp is current, then damage the page */
    CHECK_INT_EQ(run_gen(t->repo, t->out1, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    CHECK_STR_EQ(line, "05");
    free(line);
    free(out);
    check_set(t, NULL, "", "05 built again");
    good = util_read_text(page);
    CHECK(good != NULL);
    replace_file(page, "this is not the page\n", NULL);
    check_set(t, NULL, "05", "the page of 05 overwritten");
    CHECK_INT_EQ(run_gen(t->repo, t->out1, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    CHECK_STR_EQ(line, "05");
    free(line);
    free(out);
    {
        char *now = util_read_text(page);
        CHECK(now != NULL && good != NULL && !strcmp(now, good)); /* written again as it was */
        free(now);
    }
    check_set(t, NULL, "", "the page written again");
    free(good);
    free(page);
}

/* A --changed run that selects all the characters is a full run: on out2 (a full run's tree, every stamp current) INDEX.md damaged
 * outside the generator and a jobs file of an id no page has (a full run deletes it, a subset run keeps it) give a run of them all whose
 * tree equals out1 (the tree of the same inputs), INDEX.md written whole again and the stray jobs file gone. */
static void case_shared_outputs(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    char *all = all_ids(), *out = NULL, *line, count[40];
    char *index = util_path_join(t->out2, "docs/movelists/INDEX.md");
    char *stray = util_path_join(t->out2, "tools/movelist_measure_jobs/char_3b.txt");
    check_set_in(t, t->out2, NULL, "", "out2 after its full run");
    replace_file(index, "damaged outside the generator\n", NULL);
    replace_file(stray, "MVC2MJOB 1\n", NULL);
    CHECK_INT_EQ(run_gen(t->repo, t->out2, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    if (strcmp(line, all)) printf("pages_changed: INDEX.md damaged: --changed selected [%s]\n", line);
    CHECK_STR_EQ(line, all);
    snprintf(count, sizeof count, "%zu characters, ", t->cast.n);
    CHECK(strstr(out, count) != NULL);
    free(line);
    free(out);
    CHECK(!util_file_exists(stray)); /* a full run deletes the jobs files of ids it did not build */
    CHECK(trees_equal(t->out1, t->out2));
    check_set_in(t, t->out2, NULL, "", "out2 after the --changed run of all");
    free(stray);
    free(index);
    free(all);
}

/* A normal subset run replaces old reports for the built character after the measured folder is removed. */
static void case_missing_measured_reports(const Trees *t)
{
    static const char *args[] = {"--chars", "05"};
    char *out_root = fresh_dir("missing-measured");
    char *folder = util_path_join(out_root, "docs/movelists/mismatches");
    char *index = util_path_join(folder, "INDEX.md");
    char *json = gen_outputs_char_file(folder, 5, ".json");
    char *markdown = gen_outputs_char_file(folder, 5, ".md");
    const char *stale = "stale mismatch index\n";
    CHECK(util_mkdirs(folder));
    replace_file(index, stale, NULL);
    replace_file(json, "[]\n", NULL);
    replace_file(markdown, "stale character report\n", NULL);
    CHECK_INT_EQ(run_gen(t->repo, out_root, args, sizeof args / sizeof *args, NULL), 0);
    char *text = util_read_text(index);
    CHECK(text && !strstr(text, stale));
    CHECK(!util_file_exists(json));
    CHECK(!util_file_exists(markdown));
    free(text);
    free(markdown);
    free(json);
    free(index);
    free(folder);
    free(out_root);
}

/* The tree after a --changed run equals the tree of a full run on the same inputs. */
static void case_equal_to_full(const Trees *t)
{
    static const char *changed[] = {"--changed"};
    char *out = NULL, *line, *page_before = NULL, *page_after = NULL, *docs = util_path_join(t->out1, "docs/movelists");
    StrList names = util_list_dir(docs, "char_05_*.txt");
    char *page = names.n ? util_path_join(docs, names.v[0]) : NULL;
    Edit e;
    strlist_free(&names);
    free(docs);
    CHECK(page != NULL);
    if (page) page_before = util_read_text(page);
    /* a value edit that changes 05's page: a trait line of its overrides */
    e = edit_start(t->repo, "tools/move_editor/move_overrides/char_05.json", "Ouroboros lasts 240F.",
                   "Ouroboros lasts 241F.");
    CHECK_INT_EQ(run_gen(t->repo, t->out1, changed, 1, &out), 0);
    line = line_after(out, "changed: ");
    CHECK_STR_EQ(line, "05");
    free(line);
    free(out);
    if (page) page_after = util_read_text(page);
    CHECK(page_before && page_after && strcmp(page_before, page_after) != 0); /* the edit changed the page */
    check_set(t, NULL, "", "after the run for the value edit");

    put_measured(t->out2);
    seed_times(t->out2);
    CHECK_INT_EQ(run_gen(t->repo, t->out2, NULL, 0, NULL), 0); /* the second full run: the reference */
    CHECK(trees_equal(t->out1, t->out2));
    case_shared_outputs(t); /* with the edit still in place, so that out1 stays the tree of these inputs */
    edit_undo(&e);
    free(page_before);
    free(page_after);
    free(page);
}

/* ---- --jobs ---- */

/* A stamp as text with what a run of another out-root changes taken out: the F entries under out_root keep their path
 * (relative to it) and lose their state (a written output has the time of the run that wrote it); every other line stays whole. */
static char *stamp_without_outputs(const char *text, const char *out_root)
{
    char *base = input_log_normalize(out_root);
    size_t n = strlen(base);
    StrList lines = util_py_splitlines(text, false);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < lines.n; i++) {
        const char *line = lines.v[i];
        if (!strncmp(line, "F\t", 2) && !_strnicmp(line + 2, base, n) && line[2 + n] == '/') {
            size_t keep = strcspn(line + 2 + n, "\t");
            sb_printf(&sb, "F\t<out>%.*s\n", (int)keep, line + 2 + n);
        } else {
            sb_printf(&sb, "%s\n", line);
        }
    }
    strlist_free(&lines);
    free(base);
    return sb_take(&sb);
}

static bool file_has(const char *path, const char *needle)
{
    char *text = util_file_exists(path) ? util_read_text(path) : NULL;
    bool found = text && strstr(text, needle);
    free(text);
    return found;
}

/* --dump-pages with --jobs 2 writes the same page files as with --jobs 1 (byte for byte). */
static void case_jobs_dump(const Trees *t, const int64_t *ids, size_t n_ids)
{
    static const char *one[] = {"--chars", "00,05,22", "--jobs", "1", "--dump-pages", NULL};
    static const char *two[] = {"--chars", "00,05,22", "--jobs", "2", "--dump-pages", NULL};
    char *a = fresh_dir("dump1"), *b = fresh_dir("dump2");
    one[5] = a;
    two[5] = b;
    CHECK_INT_EQ(run_gen(t->repo, a, one, 6, NULL), 0);
    CHECK_INT_EQ(run_gen(t->repo, b, two, 6, NULL), 0);
    for (size_t i = 0; i < n_ids; i++) {
        char *pa = gen_outputs_char_file(a, ids[i], ".json"), *pb = gen_outputs_char_file(b, ids[i], ".json");
        size_t na = 0, nb = 0;
        unsigned char *da = util_read_bytes(pa, &na), *db = util_read_bytes(pb, &nb);
        CHECK(da != NULL && db != NULL && na == nb && !memcmp(da, db, na));
        free(da);
        free(db);
        free(pa);
        free(pb);
    }
    free(a);
    free(b);
}

static bool time_file_exists(const char *out_root, int64_t id)
{
    char *folder = util_path_join(out_root, "tools/movelist_stamps"), *path = gen_outputs_char_file(folder, id, ".ms");
    bool found = util_file_exists(path);
    free(path);
    free(folder);
    return found;
}

/* Pages of 00, 05 and 22 built by two child processes (--jobs 2) are the pages built in process (--jobs 1): the files written
 * are equal byte for byte, and the stamps list the same inputs with the same states. */
static void case_jobs_equal(const Trees *t)
{
    static const char *one[] = {"--chars", "00,05,22", "--jobs", "1"};
    static const char *two[] = {"--chars", "00,05,22", "--jobs", "2"};
    char *a = fresh_dir("jobs1"), *b = fresh_dir("jobs2"), *out = NULL;
    char *spans = fresh_dir("jobs_spans"), *span_a = util_path_join(spans, "a.txt"), *span_b = util_path_join(spans, "b.txt");
    static const int64_t ids[] = {0x00, 0x05, 0x22};
    const char *old_timing = getenv("MVC2_TIMING"); /* the suite sets it for these runs and gives the caller's value back */
    char *saved_timing = old_timing ? strdup(old_timing) : NULL;
    put_measured(a);
    put_measured(b);
    _putenv_s("MVC2_TIMING", span_a); /* the spans of the parent (and of its children) go to a file: gen.jobs shows children ran */
    CHECK_INT_EQ(run_gen(t->repo, a, one, 4, &out), 0);
    free(out);
    _putenv_s("MVC2_TIMING", span_b);
    CHECK_INT_EQ(run_gen(t->repo, b, two, 4, &out), 0);
    CHECK(strstr(out, "3 characters, ") != NULL);
    free(out);
    _putenv_s("MVC2_TIMING", saved_timing ? saved_timing : ""); /* an empty value removes it */
    free(saved_timing);
    CHECK(!file_has(span_a, "\tgen.jobs\t")); /* --jobs 1 builds in the process */
    CHECK(file_has(span_b, "\tgen.jobs\t"));  /* --jobs 2 started children */
    free(span_a);
    free(span_b);
    free(spans);
    CHECK(trees_equal(a, b));
    /* the second run of --jobs 2 splits by the times the first one left beside the stamps: the same files again */
    CHECK_INT_EQ(run_gen(t->repo, b, two, 4, &out), 0);
    free(out);
    CHECK(trees_equal(a, b));
    for (size_t i = 0; i < sizeof ids / sizeof *ids; i++) {
        char *sa = stamp_text(a, ids[i]), *sb = stamp_text(b, ids[i]);
        CHECK(sa != NULL && sb != NULL);
        if (sa && sb) {
            char *na = stamp_without_outputs(sa, a), *nb = stamp_without_outputs(sb, b);
            CHECK(gen_stamp_text_current(sb));
            if (strcmp(na, nb)) printf("pages_changed: the stamps of %02llx differ between --jobs 1 and --jobs 2\n", (unsigned long long)ids[i]);
            CHECK_STR_EQ(na, nb);
            free(na);
            free(nb);
        }
        free(sa);
        free(sb);
        /* the run left the time of each build (for the next split) beside the stamp, with no big file for all */
        CHECK(time_file_exists(a, ids[i]));
        CHECK(time_file_exists(b, ids[i]));
    }
    free(a);
    free(b);
    case_jobs_dump(t, ids, sizeof ids / sizeof *ids);
}

/* A run whose children cannot work (a repository folder with no data/char_00.c) fails, names the characters and writes nothing. */
static void case_jobs_fail(void)
{
    static const char *args[] = {"--chars", "05,22", "--jobs", "2"};
    char *out_root = fresh_dir("jobsfail"), *empty = fresh_dir("jobsfail_repo"), *out = NULL, *err = NULL;
    char *ml = util_path_join(out_root, "ports/port/dist/movelists"), *index = util_path_join(out_root, "docs/movelists/INDEX.md");
    char *stamps = util_path_join(out_root, "tools/movelist_stamps");
    StrList written;
    put_measured(out_root);
    CHECK(run_gen_err(empty, out_root, args, 4, &out, &err) != 0);
    CHECK(strstr(err, "the job for 05 failed") != NULL && strstr(err, "the job for 22 failed") != NULL);
    CHECK(strstr(err, "failed: 05 22") != NULL);
    CHECK(!util_file_exists(index));
    written = util_list_dir(ml, "char_*.ml");
    CHECK_INT_EQ(written.n, 0);
    strlist_free(&written);
    written = util_list_dir(stamps, "char_*");
    CHECK_INT_EQ(written.n, 0);
    strlist_free(&written);
    free(out);
    free(err);
    free(ml);
    free(index);
    free(stamps);
    free(empty);
    free(out_root);
}

/* One full run in which the children of some characters fail on purpose (the child holding 22 dies, with the characters of its
 * share): the parent exits 1 and names them, the files of those characters are as they were (a full run that lost its subset
 * mode would delete their jobs files and mismatch reports), INDEX.md still lists them, and their stamps are gone, so that
 * --changed builds them. Runs on out1 after the last case that needs it. */
static void case_jobs_partial(const Trees *t)
{
    StrList before = tree_states(t->out1), after;
    char *index_path = util_path_join(t->out1, "docs/movelists/INDEX.md"), *index_before = util_read_text(index_path);
    char *out = NULL, *err = NULL, *list = NULL;
    GenCharIds failed = {0}, stale;
    const char *at;
    _putenv_s("MVC2_GEN_TEST_FAIL_CHAR", "22");
    CHECK(run_gen_err(t->repo, t->out1, NULL, 0, &out, &err) != 0);
    _putenv("MVC2_GEN_TEST_FAIL_CHAR=");
    at = strstr(err, "their files were not written:");
    CHECK(at != NULL);
    if (at) {
        const char *p = at + strlen("their files were not written:");
        while (*p == ' ') {
            int64_t id;
            char hex[3] = {p[1], p[2], 0};
            CHECK(util_py_int(hex, 16, &id));
            VEC_PUSH(&failed, id);
            p += 3;
        }
    }
    CHECK(failed.n >= 1);
    {
        bool has22 = false;
        for (size_t i = 0; i < failed.n; i++) has22 = has22 || failed.v[i] == 0x22;
        CHECK(has22);
    }
    CHECK(strstr(out, " characters, ") != NULL); /* the others were written */
    after = tree_states(t->out1);
    for (size_t i = 0; i < failed.n; i++) {
        char key[24];
        size_t seen = 0;
        snprintf(key, sizeof key, "char_%02llx", (unsigned long long)failed.v[i]);
        for (size_t j = 0; j < before.n; j++) {
            bool same = false;
            if (!strstr(before.v[j], key)) continue;
            seen++;
            for (size_t k = 0; k < after.n && !same; k++) same = !strcmp(before.v[j], after.v[k]);
            if (!same) printf("pages_changed: a file of a failed character changed: %s\n", before.v[j]);
            CHECK(same);
        }
        CHECK(seen >= 3); /* its .ml, text page and jobs file at least */
    }
    {
        char *index_after = util_read_text(index_path);
        CHECK(index_before != NULL && index_after != NULL && !strcmp(index_before, index_after));
        free(index_after);
    }
    stale = changed_set(t, NULL);
    list = id_list(&failed);
    {
        char *got = id_list(&stale);
        CHECK_STR_EQ(got, list); /* every failed character has lost its stamp, and no other is stale */
        free(got);
    }
    strlist_free(&before);
    strlist_free(&after);
    VEC_FREE(&failed);
    VEC_FREE(&stale);
    free(list);
    free(index_before);
    free(index_path);
    free(out);
    free(err);
}

/* A setup holds only the tokens the harness reads (training_measure_fmt.h): an override whose setup has a mistyped token stops the
 * generator, which names the move and the token, and writes no job file (gen_render_jobs). The tree is as it was afterwards. */
static void case_bad_setup(const Trees *t)
{
    static const char *args[] = {"--chars", "05", "--jobs", "1"};
    char *out_root = fresh_dir("badsetup"), *out = NULL, *err = NULL;
    char *jobs = util_path_join(out_root, "tools/movelist_measure_jobs");
    StrList written;
    Edit e = edit_start(t->repo, "tools/move_editor/move_overrides/char_05.json", "\"setup\": \"mid,gauge:1,non_attack\"",
                        "\"setup\": \"mid,gauge:1,non_attacc\"");
    put_measured(out_root);
    CHECK(run_gen_err(t->repo, out_root, args, 4, &out, &err) != 0);
    CHECK(strstr(err, "unknown setup token non_attacc") != NULL);
    CHECK(strstr(err, "job ") != NULL);
    written = util_list_dir(jobs, "char_*.txt");
    CHECK_INT_EQ(written.n, 0);
    strlist_free(&written);
    edit_undo(&e);
    free(out);
    free(err);
    free(jobs);
    free(out_root);
}

void suite_pages_changed(void)
{
    if (!test_disc()) return;
    Trees t = {0};
    int failures_before = test_failures;
    const char *tmp = test_tmp();
    bool on_part2 = test_parts() > 1 && test_part() == 3 && part2_root[0] && !strcmp(part2_root, tmp);
    part2_root[0] = '\0'; /* in particular, part 3 replaces the tree */
    t.exe = program_path("gen_movelists.exe");
    if (on_part2) {
        char *base = util_path_join(tmp, "pages_changed");
        t.repo = util_path_join(base, "repo");
        t.out1 = util_path_join(base, "out1");
        free(base);
        if (!util_file_exists(t.repo) || !util_file_exists(t.out1)) {
            free(t.repo);
            free(t.out1);
            on_part2 = false;
        }
    }
    if (!on_part2) {
        t.repo = fresh_dir("repo");
        t.out1 = fresh_dir("out1");
        t.out2 = fresh_dir("out2");
        copy_inputs(t.repo);
        put_measured(t.out1);
        seed_times(t.out1);
    }
    case_all_chars(&t);
    if (test_part_has(0)) {
        case_jobs_equal(&t);
        case_jobs_fail();
        case_missing_measured_reports(&t);
        case_bad_setup(&t);
    }
    if (on_part2) {
        printf("pages_changed: part 4 runs on the tree of part 2 (%s)\n", t.out1);
        check_full_stamps(&t);
    } else if (test_parts() == 1 || test_part() != 0) {
        if (!case_full_run(&t)) goto done;
    }
    if (test_part_has(1)) {
        case_stamp_content(&t);
        case_selection_shared(&t);
        case_selection_other(&t);
        case_selection_files(&t);
        case_exe_none(&t);
        case_exe_one(&t);
        case_exe_output(&t);
        case_exe_spelling(&t);
    }
    if (test_part_has(2)) case_equal_to_full(&t);
    if (test_part_has(3)) case_jobs_partial(&t);
    if (test_parts() > 1 && test_part() == 1 && test_failures == failures_before) {
        tmp = test_tmp(); /* refresh the environment pointer after the generator calls */
        if (strlen(tmp) < sizeof part2_root) strcpy(part2_root, tmp);
    }
done:
    _putenv("MVC2_GEN_TEST_ALL="); /* the other suites of this process are about the 59 */
    VEC_FREE(&t.cast);
    free(t.repo);
    free(t.out1);
    free(t.out2);
    free(t.exe);
    free(t.keys05);
}
