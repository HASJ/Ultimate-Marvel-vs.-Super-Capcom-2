/* test_env_list: end-to-end check of the table of MVC2_* environment variables (ports/port/env/host_env.c).
 *
 * It starts the installed port, `ports/build-dist/mvc2dc.exe --env-list=FILE` (the program returns before it opens a window
 * or a log: nothing shows), and checks
 *   - that the page it wrote is ports/ENV.md, byte for byte (a CR before an LF is ignored: a checkout may add them);
 *   - that no name has two rows;
 *   - that every MVC2_ name which the tools, the scripts and the workflows of this repository use is a row: the names in
 *     the string literals of tools/c (cmd, lib, tests, editor), any name in the .ps1 scripts of ports/tools and the .yml workflows of .github,
 *     less NOT_ENV (macros and CMake options that look the same);
 *   - that every row of the port or the game is a string literal somewhere in ports/port, include or src (a row for a
 *     name nobody reads is stale), and every row of the tools is used by the tools' sources.
 * A new name in a tool or a script, or a name that a row outlives, fails this test: add the row, or take it out.
 *
 *   test_env_list [--game DIR] [--report FILE]
 *
 * --game takes the game from DIR, a run folder that mvc2_test prepared, and not from ports/build-dist; exit code 2 then
 * says that it did not run, which is no verdict.
 * It ends with a report of two sections: results (the same every run) and run metadata (times, folders). It starts the
 * game's program, so it is not part of tools_c_tests; it needs the port built and installed in ports/build-dist.
 * Windows only. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#include "netplay_test.h"
#include "proc.h"
#include "util.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* names that start with MVC2_ and are not environment variables: macros, CMake options and cache variables */
static const char *const NOT_ENV[] = {
    "MVC2_ARCADE",       "MVC2_DEFAULT_PATCH_ID", "MVC2_EDITOR",         "MVC2_GAME_ID",   "MVC2_HOST_API",
    "MVC2_HOST_API_FN_COUNT", "MVC2_HOST_API_SYM_HASH", "MVC2_HOST_API_VERSION", "MVC2_HOST_PATCH_API",
    "MVC2_OTHER_PORTS",  "MVC2_PATCH_ABI",        "MVC2_REPO_ROOT",      "MVC2_TEST_TMP",  "MVC2_VERSION",
};

typedef struct {
    char *name[64];
    bool ok[64];
    char *detail[64];
    int n;
} Checks;

static void check(Checks *c, bool ok, const char *detail, const char *fmt, ...) UTIL_PRINTF(4, 5);
static void check(Checks *c, bool ok, const char *detail, const char *fmt, ...)
{
    va_list ap;
    char buf[300];
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (c->n >= 64) util_die("too many checks");
    c->name[c->n] = util_xstrdup(buf);
    c->ok[c->n] = ok;
    c->detail[c->n] = detail && *detail ? util_xstrdup(detail) : NULL;
    c->n++;
}

static bool is_name_char(int ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static bool not_env(const char *name)
{
    for (size_t i = 0; i < N(NOT_ENV); i++)
        if (strcmp(NOT_ENV[i], name) == 0) return true;
    return false;
}

static bool in_list(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (strcmp(l->v[i], s) == 0) return true;
    return false;
}

static void add_unique(StrList *l, const char *s)
{
    if (!in_list(l, s)) strlist_push(l, s);
}

/* every MVC2_ token of text: with in_string_only, only those inside a double-quoted string of their line */
static void tokens(const char *text, bool in_string_only, StrList *out)
{
    for (const char *line = text; *line;) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        int quotes = 0;
        for (size_t i = 0; i < len; i++) {
            if (line[i] == '\\' && i + 1 < len) {
                i++;
                continue;
            }
            if (line[i] == '"') quotes++;
            if (strncmp(line + i, "MVC2_", 5) == 0 && (i == 0 || !is_name_char((unsigned char)line[i - 1])) &&
                (!in_string_only || (quotes & 1))) {
                size_t k = i + 5;
                while (k < len && is_name_char((unsigned char)line[k])) k++;
                if (k > i + 5) {
                    char *t = util_xmalloc(k - i + 1);
                    memcpy(t, line + i, k - i);
                    t[k - i] = 0;
                    add_unique(out, t);
                    free(t);
                }
                i = k - 1;
            }
        }
        line = end ? end + 1 : line + len;
    }
}

static void scan_files(const StrList *files, bool in_string_only, StrList *out)
{
    for (size_t i = 0; i < files->n; i++) {
        char *text = np_read_text(files->v[i]);
        if (text) tokens(text, in_string_only, out);
        free(text);
    }
}

static void rglob_both(const char *dir, StrList *out)
{
    StrList c = np_rglob(dir, ".c"), h = np_rglob(dir, ".h");
    for (size_t i = 0; i < c.n; i++) strlist_push(out, c.v[i]);
    for (size_t i = 0; i < h.n; i++) strlist_push(out, h.v[i]);
    strlist_free(&c);
    strlist_free(&h);
}

/* the file's bytes without the CRs */
static char *no_cr(const char *path, size_t *len)
{
    size_t n, k = 0;
    unsigned char *b = util_read_bytes(path, &n);
    if (!b) return NULL;
    for (size_t i = 0; i < n; i++)
        if (b[i] != '\r') b[k++] = b[i];
    b[k] = 0;
    *len = k;
    return (char *)b;
}

/* the names of the rows of a page: the first cell of each table row, `MVC2_X` */
static void page_names(const char *page, StrList *out, int *dups, StrList *dup_names)
{
    for (const char *line = page; *line;) {
        const char *end = strchr(line, '\n');
        if (strncmp(line, "| `MVC2_", 8) == 0) {
            const char *s = line + 3, *e = strchr(s, '`');
            if (e) {
                char *name = util_xmalloc((size_t)(e - s) + 1);
                memcpy(name, s, (size_t)(e - s));
                name[e - s] = 0;
                if (in_list(out, name)) {
                    (*dups)++;
                    add_unique(dup_names, name);
                }
                strlist_push(out, name);
                free(name);
            }
        }
        line = end ? end + 1 : line + strlen(line);
    }
}

/* the rows' owners: a row line's third cell after the first three */
static bool row_owner_is(const char *page, const char *name, const char *owner)
{
    char key[160];
    const char *p;
    snprintf(key, sizeof key, "| `%s` |", name);
    p = strstr(page, key);
    if (!p) return false;
    {
        int bars = 0;
        const char *q = p;
        while (*q && *q != '\n' && bars < 4) {
            if (*q == '|') bars++;
            q++;
        }
        /* q is after the fourth bar: " owner |" follows */
        return strncmp(q, " ", 1) == 0 && strncmp(q + 1, owner, strlen(owner)) == 0 && q[1 + strlen(owner)] == ' ';
    }
}

static char *join_names(const StrList *l, size_t most)
{
    StrList cut = {0};
    char *s;
    for (size_t i = 0; i < l->n && i < most; i++) strlist_push(&cut, l->v[i]);
    s = strlist_join(&cut, ", ");
    strlist_free(&cut);
    return s;
}

static void utc(char *out, size_t n)
{
    time_t t = time(NULL);
    strftime(out, n, "%Y-%m-%d %H:%M:%S", gmtime(&t));
}

int main(int argc, char **argv)
{
    const char *report = NULL, *game = NULL;
    bool lost = false;
    char *repo, *dist, *exe, *tmp, *page_path, *doc_path, start[32], end[32];
    Checks c = {0};
    double t0 = np_time();
    StrList rows = {0}, dup_names = {0}, used = {0}, missing = {0}, stale = {0}, files = {0}, hostside = {0};
    int dups = 0, failed = 0;
    size_t n_scanned = 0;
    char *gen = NULL, *doc = NULL;
    size_t gen_n = 0, doc_n = 0;
    FILE *f;

    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--report") == 0 && i + 1 < argc) report = argv[++i];
        else if (strcmp(argv[i], "--game") == 0 && i + 1 < argc) game = argv[++i];
    repo = np_repo_root();
    dist = game ? util_xstrdup(game) : np_join(repo, "ports\\build-dist");
    exe = np_join(dist, "mvc2dc.exe");
    doc_path = np_join(repo, "ports\\ENV.md");
    tmp = np_mkdtemp("umvsc2_envlist_");
    page_path = np_join(tmp, "env.md");
    utc(start, sizeof start);

    if (!util_file_exists(exe)) {
        lost = true;
        check(&c, false, exe, "the port is installed (ports/build-dist/mvc2dc.exe)");
    } else {
        ProcOptions opt = {0};
        ProcResult res = {0};
        char *arg = np_fmt("--env-list=%s", page_path), *err = NULL;
        const char *av[2] = {exe, arg};
        bool ran;
        opt.cwd = dist;
        opt.timeout_ms = 60000;
        ran = proc_run(av, 2, &opt, &res, &err, NULL);
        lost = !ran || res.timed_out;
        check(&c, ran && res.code == 0 && !res.timed_out, err, "mvc2dc.exe --env-list=FILE exits 0 (no window, no log)");
        proc_result_free(&res);
        free(err);
        free(arg);
        gen = no_cr(page_path, &gen_n);
        doc = no_cr(doc_path, &doc_n);
        check(&c, gen != NULL, NULL, "it wrote the page");
        check(&c, doc != NULL, doc_path, "ports/ENV.md exists");
        check(&c, gen && doc && gen_n == doc_n && memcmp(gen, doc, gen_n) == 0, "run `mvc2dc.exe --env-list=ports/ENV.md` and commit it",
              "the page it wrote is ports/ENV.md, byte for byte");
    }

    if (gen) {
        char *t, *det;
        page_names(gen, &rows, &dups, &dup_names);
        det = join_names(&dup_names, 10);
        check(&c, dups == 0, det, "no name has two rows");
        free(det);

        /* the tools' own names */
        for (const char *d[] = {"tools\\c\\cmd", "tools\\c\\lib", "tools\\c\\tests", "tools\\c\\editor"}, **p = d; p < d + 4; p++) {
            char *dir = np_join(repo, *p);
            rglob_both(dir, &files);
            free(dir);
        }
        n_scanned = files.n;
        scan_files(&files, true, &used);
        strlist_free(&files);
        {
            char *dir = np_join(repo, "ports\\tools");
            StrList ps = util_list_dir(dir, "*.ps1");
            StrList full = {0};
            for (size_t i = 0; i < ps.n; i++) {
                char *p = np_join(dir, ps.v[i]);
                strlist_push(&full, p);
                free(p);
            }
            n_scanned += full.n;
            scan_files(&full, false, &used);
            strlist_free(&full);
            strlist_free(&ps);
            free(dir);
        }
        {
            char *dir = np_join(repo, ".github");
            StrList yml = np_rglob(dir, ".yml");
            n_scanned += yml.n;
            scan_files(&yml, false, &used);
            strlist_free(&yml);
            free(dir);
        }
        for (size_t i = 0; i < used.n; i++)
            if (!not_env(used.v[i]) && !in_list(&rows, used.v[i])) strlist_push(&missing, used.v[i]);
        t = join_names(&missing, 20);
        check(&c, missing.n == 0, t, "every MVC2_ name the tools, scripts and workflows use is a row (%zu files read)", n_scanned);
        free(t);

        /* the port's and the game's names: rows outlive their code */
        for (const char *d[] = {"ports\\port", "src", "include"}, **p = d; p < d + 3; p++) {
            char *dir = np_join(repo, *p);
            rglob_both(dir, &files);
            free(dir);
        }
        scan_files(&files, true, &hostside);
        strlist_free(&files);
        for (size_t i = 0; i < rows.n; i++) {
            if (row_owner_is(gen, rows.v[i], "tools")) {
                if (!in_list(&used, rows.v[i])) strlist_push(&stale, rows.v[i]);
            } else if (!in_list(&hostside, rows.v[i])) {
                strlist_push(&stale, rows.v[i]);
            }
        }
        t = join_names(&stale, 20);
        check(&c, stale.n == 0, t, "every row is read by something (a string literal of the port, the game or the tools)");
        free(t);
    }

    for (int i = 0; i < c.n; i++)
        if (!c.ok[i]) failed++;
    utc(end, sizeof end);
    f = report ? fopen(report, "wb") : stdout;
    if (!f) util_die("cannot write %s", report);
    fprintf(f, "# test_env_list\n\n## Results\n\noverall: %s\n\n", failed ? "FAIL" : "PASS");
    for (int i = 0; i < c.n; i++) {
        fprintf(f, "[%s] %s\n", c.ok[i] ? "PASS" : "FAIL", c.name[i]);
        if (!c.ok[i] && c.detail[i]) fprintf(f, "       %s\n", c.detail[i]);
    }
    fprintf(f, "rows in the page: %zu\n\n", rows.n);
    {
        char *vpath = np_join(repo, "VERSION"), *version = np_read_text(vpath);
        if (version) {
            char *nl = strpbrk(version, "\r\n");
            if (nl) *nl = 0;
        }
        fprintf(f, "## Run metadata\n\nstarted (UTC): %s\nended (UTC): %s\nduration: %.1f s\nmod version: %s\nscratch folder: %s\n",
                start, end, np_time() - t0, version ? version : "?", tmp);
        free(version);
        free(vpath);
    }
    if (report) fclose(f);
    if (failed) fprintf(stderr, "test_env_list: %d check(s) failed\n", failed);
    np_rmtree(tmp);
    return !failed ? 0 : game && lost ? 2 : 1;
}
