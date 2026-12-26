/* test_store: see test_store.h. */
#include "test_store.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "netplay_test.h"
#include "sha256.h"
#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

/* A report as it was read, without the inputs. A run puts another one into its place whole, with another stamp. */
typedef struct {
    TestFileStamp stamp;
    bool ok; /* it is one */
    TestRecord rec;
} Report;

struct TestStore {
    char *folder;
    StrMap reports; /* a record's folder: Report */
};

struct TestLock {
    HANDLE h;
};

/* ---- the folder ---- */

/* test-store beside the main checkout */
static char *beside_main(const char *root, char **err)
{
    char *above = test_inputs_beside_main(root, err), *out = above ? test_files_join(above, "test-store") : NULL;
    free(above);
    return out;
}

bool test_store_open(const char *root, TestStore **out, char **err)
{
    char *folder = test_files_env("MVC2_TEST_STORE");
    if (folder) { /* the commands run in another folder than this one */
        wchar_t *w = test_files_wide(folder), full[32768];
        DWORD n = GetFullPathNameW(w, 32768, full, NULL);
        free(w);
        free(folder);
        folder = NULL;
        if (n && n < 32768) {
            char *s = test_files_utf8(full);
            folder = test_files_join("", s);
            free(s);
        } else {
            *err = util_xstrdup("MVC2_TEST_STORE is no path");
        }
    } else {
        folder = beside_main(root, err);
    }
    if (!folder) return false;
    *out = util_xcalloc(1, sizeof **out);
    (*out)->folder = folder;
    smap_init(&(*out)->reports);
    return true;
}

void test_store_close(TestStore *s)
{
    size_t it = 0;
    const char *key;
    SmapVal v;
    if (!s) return;
    while (smap_next(&s->reports, &it, &key, &v)) {
        test_record_free(&((Report *)v.p)->rec);
        free(v.p);
    }
    smap_free(&s->reports);
    free(s->folder);
    free(s);
}

const char *test_store_folder(const TestStore *s)
{
    return s->folder;
}

char *test_store_setting(const TestStore *s, const char *name)
{
    char *path = test_files_join(s->folder, "settings.txt"), *text = test_files_read_text(path), *out = NULL;
    StrList lines = util_py_splitlines(text ? text : "", false);
    for (size_t i = 0; i < lines.n && !out; i++) {
        size_t cut = strcspn(lines.v[i], "=");
        char *left = util_xstrndup(lines.v[i], cut), *word = util_py_strip(left);
        if (lines.v[i][cut] && strcmp(word, name) == 0) {
            out = util_py_strip(lines.v[i] + cut + 1);
            if (!*out) {
                free(out);
                out = NULL;
            }
        }
        free(left);
        free(word);
    }
    strlist_free(&lines);
    free(text);
    free(path);
    return out;
}

char *test_store_memory(const TestStore *s, const char *root)
{
    char *dir = test_files_join(s->folder, ".hashes"), *out, hex[65];
    sha256_hex_of(root, strlen(root), hex);
    test_files_mkdirs(dir);
    out = test_files_format("%s/%.16s.txt", dir, hex);
    free(dir);
    return out;
}

/* ---- records ---- */

void test_record_free(TestRecord *r)
{
    free(r->test);
    free(r->part);
    free(r->asks);
    free(r->version);
    free(r->worktree);
    free(r->command);
    for (size_t i = 0; i < r->ninputs; i++) free(r->inputs[i].name);
    free(r->inputs);
    free(r->folder);
    memset(r, 0, sizeof *r);
}

static const char *const VERDICTS[] = {"PASS", "FAIL", "ROWS"};

static char *report_text(const TestRecord *r)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "# %s/%s\n\n%s\n\n## Results\n\nverdict: %s\nexit code: %d\nkey: %s\ninputs: %zu (inputs.txt)\n", r->test,
              r->part, r->asks, VERDICTS[r->verdict], r->code, r->key, r->ninputs);
    sb_printf(&sb, "\n## Run metadata\n\nstarted (UTC): %s\nended (UTC): %s\nduration (s): %.3f\nmod version: %s\n", r->started,
              r->ended, r->seconds, r->version);
    sb_printf(&sb, "worktree: %s\ncommand: %s\nprograms: %s\noutput: output.txt, and what the run wrote in files/\n", r->worktree,
              r->command, r->programs);
    /* an older mvc2_test, in another worktree, does not know these lines and must still read the rest: they come last */
    if (r->cpu >= 0) sb_printf(&sb, "processor time (s): %.3f\n", r->cpu);
    if (r->flakes) sb_printf(&sb, "repeats for a suspected flake: %d\n", r->flakes);
    for (size_t i = 0; i < r->nearlier; i++)
        sb_printf(&sb, "earlier run (UTC): %s %.3f %.3f\n", r->earlier[i].ended, r->earlier[i].seconds, r->earlier[i].cpu);
    return sb_take(&sb);
}

/* The rest of the first line at or after *p that starts with "word: "; *p moves past it. NULL when there is none. */
static char *field(const char **p, const char *word)
{
    size_t n = strlen(word);
    for (const char *s = *p; s && *s; s = strchr(s, '\n'), s = s ? s + 1 : NULL) {
        const char *end = strchr(s, '\n');
        if (!end) return NULL; /* cut off */
        if (strncmp(s, word, n) != 0 || strncmp(s + n, ": ", 2) != 0) continue;
        *p = end + 1;
        return util_xstrndup(s + n + 2, (size_t)(end - s) - n - 2);
    }
    return NULL;
}

/* What a report may say after its last fixed line; one of an older mvc2_test says none of it. */
static void read_counts(TestRecord *out, const char *p)
{
    char *s = field(&p, "processor time (s)");
    out->cpu = s ? strtod(s, NULL) : -1;
    free(s);
    s = field(&p, "repeats for a suspected flake");
    if (s) out->flakes = atoi(s);
    free(s);
    while (out->nearlier < N(out->earlier) && (s = field(&p, "earlier run (UTC)")) != NULL) {
        TestTime *t = &out->earlier[out->nearlier];
        char day[11], hour[13];
        if (sscanf(s, "%10s %12s %lf %lf", day, hour, &t->seconds, &t->cpu) == 4 && strlen(day) == 10 && strlen(hour) == 12) {
            snprintf(t->ended, sizeof t->ended, "%s %s", day, hour);
            out->nearlier++;
        }
        free(s);
    }
}

/* The report in a record's folder, without the inputs. False when it is not one of this test, part and key. */
static bool read_report(const char *folder, const char *test, const char *part, const char *key, TestRecord *out)
{
    char *path = test_files_join(folder, "report.md"), *text = test_files_read_text(path);
    char *title = test_files_format("# %s/%s\n\n", test, part);
    const char *p = text ? strstr(text, "\n## Results\n") : NULL;
    char *verdict = NULL, *code = NULL, *own = NULL, *start = NULL, *end = NULL, *seconds = NULL, *programs = NULL;
    bool ok;
    memset(out, 0, sizeof *out);
    ok = p && util_startswith(text, title) && (verdict = field(&p, "verdict")) && (code = field(&p, "exit code")) &&
         (own = field(&p, "key")) && (start = field(&p, "started (UTC)")) && (end = field(&p, "ended (UTC)")) &&
         (seconds = field(&p, "duration (s)")) && (out->version = field(&p, "mod version")) &&
         (out->worktree = field(&p, "worktree")) && (out->command = field(&p, "command")) &&
         (programs = field(&p, "programs")) && strcmp(own, key) == 0 && strlen(programs) == 64 && strlen(start) == 23 &&
         strlen(end) == 23;
    for (ok = ok && verdict; ok && out->verdict < N(VERDICTS) && strcmp(verdict, VERDICTS[out->verdict]) != 0;) out->verdict++;
    ok = ok && out->verdict < N(VERDICTS);
    if (ok) {
        const char *asks = text + strlen(title);
        out->asks = util_xstrndup(asks, strcspn(asks, "\n"));
        out->test = util_xstrdup(test);
        out->part = util_xstrdup(part);
        out->folder = util_xstrdup(folder);
        out->code = atoi(code);
        out->seconds = strtod(seconds, NULL);
        snprintf(out->key, sizeof out->key, "%s", key);
        snprintf(out->programs, sizeof out->programs, "%s", programs);
        snprintf(out->started, sizeof out->started, "%s", start);
        snprintf(out->ended, sizeof out->ended, "%s", end);
        ok = (out->code == 0 || out->verdict == TEST_FAIL) && strlen(key) == 64;
        read_counts(out, p);
    }
    if (!ok) test_record_free(out);
    free(path);
    free(text);
    free(title);
    free(verdict);
    free(code);
    free(own);
    free(start);
    free(end);
    free(seconds);
    free(programs);
    return ok;
}

/* The whole record: its inputs must have the hash that it is kept under. */
static bool read_record(const char *folder, const char *test, const char *part, const char *key, TestRecord *out)
{
    char *path, *text = NULL, hex[65];
    size_t n = 0;
    bool ok;
    if (!read_report(folder, test, part, key, out)) return false;
    path = test_files_join(folder, "inputs.txt");
    text = (char *)util_read_bytes_utf8(path, &n);
    if (text) sha256_hex_of(text, n, hex);
    ok = text && strcmp(hex, key) == 0 && test_inputs_parse(text, &out->inputs, &out->ninputs);
    free(path);
    free(text);
    if (!ok) test_record_free(out);
    return ok;
}

static char *part_folder(const TestStore *s, const char *test, const char *part)
{
    return test_files_format("%s/%s/%s", s->folder, test, part);
}

bool test_store_find(TestStore *s, const char *test, const char *part, const char *key, TestRecord *out)
{
    char *dir = part_folder(s, test, part), *folder = test_files_join(dir, key);
    bool ok = read_record(folder, test, part, key, out);
    free(dir);
    free(folder);
    return ok;
}

/* The report in a record's folder, read once and again only when it is another one. NULL when it is none. */
static const TestRecord *report_of(TestStore *s, const char *folder, const char *test, const char *part, const char *key)
{
    char *path = test_files_join(folder, "report.md");
    TestFileStamp stamp;
    bool there = test_files_look(path, &stamp) == TEST_FILES_FILE;
    SmapVal v;
    Report *r;
    free(path);
    if (!there) return NULL;
    if (smap_get(&s->reports, folder, &v)) {
        r = v.p;
        if (test_files_same(&stamp, &r->stamp)) return r->ok ? &r->rec : NULL;
        test_record_free(&r->rec);
    } else {
        r = util_xcalloc(1, sizeof *r);
        smap_set(&s->reports, folder, smap_val_p(r));
    }
    r->stamp = stamp; /* taken before: one that comes while this reads is read again the next time */
    r->ok = read_report(folder, test, part, key, &r->rec);
    return r->ok ? &r->rec : NULL;
}

typedef VEC(const TestRecord *) Records;

static int newest_first(const void *a, const void *b)
{
    const TestRecord *x = *(const TestRecord *const *)a, *y = *(const TestRecord *const *)b;
    int c = strcmp(y->ended, x->ended);
    return c ? c : strcmp(x->key, y->key);
}

/* The part's reports, newest first. They are the store's, and good until it is asked for some again. */
static Records records_of(TestStore *s, const char *test, const char *part)
{
    char *dir = part_folder(s, test, part);
    StrList keys = {0};
    Records all = {0};
    if (test_files_state(dir) == TEST_FILES_FOLDER) test_files_list(dir, true, &keys);
    for (size_t i = 0; i < keys.n; i++) {
        char *folder = test_files_join(dir, keys.v[i]);
        const TestRecord *r = report_of(s, folder, test, part, keys.v[i]);
        if (r) VEC_PUSH(&all, r);
        free(folder);
    }
    if (all.n) qsort(all.v, all.n, sizeof *all.v, newest_first);
    strlist_free(&keys);
    free(dir);
    return all;
}

static bool inputs_may_fit(const char *folder, bool (*may_fit)(void *ctx, const char *inputs), void *ctx)
{
    char *path = test_files_join(folder, "inputs.txt"), *text;
    size_t n = 0;
    bool ok;
    text = (char *)util_read_bytes_utf8(path, &n);
    ok = !text || may_fit(ctx, text);
    free(path);
    free(text);
    return ok;
}

bool test_store_match(TestStore *s, const char *test, const char *part, bool (*may_fit)(void *ctx, const char *inputs),
                      bool (*fits)(void *ctx, const TestRecord *r), void *ctx, TestRecord *out)
{
    Records all = records_of(s, test, part);
    bool ok = false;
    for (size_t i = 0; i < all.n && !ok; i++) {
        if (may_fit && !inputs_may_fit(all.v[i]->folder, may_fit, ctx)) continue;
        if (!read_record(all.v[i]->folder, test, part, all.v[i]->key, out)) continue;
        ok = !fits || fits(ctx, out);
        if (!ok) test_record_free(out);
    }
    VEC_FREE(&all);
    return ok;
}

bool test_store_last(TestStore *s, const char *test, const char *part, TestRecord *out)
{
    return test_store_match(s, test, part, NULL, NULL, NULL, out);
}

bool test_store_named(TestStore *s, const char *test, const char *part, const char *version_or_key, TestRecord *out)
{
    Records all = records_of(s, test, part);
    size_t n = strlen(version_or_key);
    bool ok = false;
    for (size_t i = 0; i < all.n && !ok; i++)
        if (strcmp(all.v[i]->version, version_or_key) == 0 || (n >= 8 && strncmp(all.v[i]->key, version_or_key, n) == 0))
            ok = read_record(all.v[i]->folder, test, part, all.v[i]->key, out);
    VEC_FREE(&all);
    return ok;
}

static double middle(double *v, size_t n)
{
    for (size_t i = 1; i < n; i++) {
        double x = v[i];
        size_t k = i;
        for (; k && v[k - 1] > x; k--) v[k] = v[k - 1];
        v[k] = x;
    }
    return !n ? -1 : n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

static int latest_first(const void *a, const void *b)
{
    return strcmp(((const TestTime *)b)->ended, ((const TestTime *)a)->ended);
}

static void add_run(TestTime *t, const char *ended, double seconds, double cpu)
{
    snprintf(t->ended, sizeof t->ended, "%s", ended);
    t->seconds = seconds;
    t->cpu = cpu;
}

bool test_store_usual(TestStore *s, const char *test, const char *part, TestUsual *out)
{
    Records all = records_of(s, test, part);
    TestTime *runs = util_xcalloc(all.n * TEST_STORE_RUNS + 1, sizeof *runs);
    double clock[TEST_STORE_RUNS], cpu[TEST_STORE_RUNS], need[TEST_STORE_RUNS];
    size_t n = 0, known = 0, k;
    for (size_t i = 0; i < all.n; i++) {
        const TestRecord *r = all.v[i];
        add_run(&runs[n++], r->ended, r->seconds, r->cpu);
        for (k = 0; k < r->nearlier; k++) runs[n++] = r->earlier[k];
    }
    if (n) qsort(runs, n, sizeof *runs, latest_first);
    if (n > TEST_STORE_RUNS) n = TEST_STORE_RUNS;
    for (size_t i = 0; i < n; i++) {
        double least = runs[i].seconds / 3;
        clock[i] = need[i] = runs[i].seconds;
        if (runs[i].cpu < 0) continue;
        cpu[known++] = runs[i].cpu;
        if (runs[i].cpu < need[i]) need[i] = runs[i].cpu < least ? least : runs[i].cpu;
    }
    out->clock = middle(clock, n);
    out->need = middle(need, n);
    out->cpu = middle(cpu, known);
    free(runs);
    VEC_FREE(&all);
    return n > 0;
}

void test_record_follow(TestRecord *rec, const TestRecord *there)
{
    rec->flakes += there->flakes;
    add_run(&rec->earlier[0], there->ended, there->seconds, there->cpu);
    rec->nearlier = 1;
    for (size_t i = 0; i < there->nearlier && rec->nearlier < N(rec->earlier); i++) rec->earlier[rec->nearlier++] = there->earlier[i];
}

/* ---- locks ---- */

static TestLock *lock(TestStore *s, const char *test, const char *part, const char *key, bool wait, void (*waiting)(void *ctx),
                      void *ctx, char **err)
{
    char *dir = test_files_join(s->folder, ".locks"), *path = test_files_format("%s/%s~%s~%.16s", dir, test, part, key);
    wchar_t *w = test_files_wide(path);
    HANDLE h = INVALID_HANDLE_VALUE;
    OVERLAPPED at = {0};
    TestLock *l = NULL;
    if (test_files_mkdirs(dir))
        h = CreateFileW(w, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        bool ok = LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &at);
        if (!ok && GetLastError() == ERROR_LOCK_VIOLATION) {
            if (!wait) {
                CloseHandle(h);
                free(w);
                free(path);
                free(dir);
                return NULL;
            }
            if (waiting) waiting(ctx);
            ok = LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &at);
        }
        if (ok) {
            l = util_xcalloc(1, sizeof *l);
            l->h = h;
        }
    }
    if (!l) {
        *err = test_files_format("%s cannot be locked (Windows error %lu)", path, (unsigned long)GetLastError());
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    free(w);
    free(path);
    free(dir);
    return l;
}

TestLock *test_store_lock(TestStore *s, const char *test, const char *part, const char *key, void (*waiting)(void *ctx),
                          void *ctx, char **err)
{
    return lock(s, test, part, key, true, waiting, ctx, err);
}

TestLock *test_store_try_lock(TestStore *s, const char *test, const char *part, const char *key, char **err)
{
    return lock(s, test, part, key, false, NULL, NULL, err);
}

void test_store_unlock(TestLock *l)
{
    OVERLAPPED at = {0};
    if (!l) return;
    UnlockFileEx(l->h, 0, 1, 0, &at);
    CloseHandle(l->h);
    free(l);
}

/* ---- the folder of a run ---- */

/* The mark of a run's folder: a file that only its process has open, and that goes with it. */
static HANDLE hold(const char *folder, DWORD how)
{
    char *mark = test_files_format("%s.held", folder);
    wchar_t *w = test_files_wide(mark);
    HANDLE h = CreateFileW(w, GENERIC_WRITE, 0, NULL, how, FILE_FLAG_DELETE_ON_CLOSE, NULL);
    free(w);
    free(mark);
    return h;
}

static void remove_leftovers(const char *dir)
{
    StrList l = {0};
    test_files_list(dir, true, &l);
    for (size_t i = 0; i < l.n; i++) {
        char *folder = test_files_join(dir, l.v[i]);
        HANDLE h = hold(folder, OPEN_ALWAYS);
        if (h != INVALID_HANDLE_VALUE) { /* nobody has it: its run is over */
            np_rmtree(folder);
            CloseHandle(h);
        }
        free(folder);
    }
    strlist_free(&l);
}

static bool make_folder(const char *path)
{
    wchar_t *w = test_files_wide(path);
    bool ok = CreateDirectoryW(w, NULL) != 0;
    free(w);
    return ok;
}

static char *new_name(const char *dir)
{
    static unsigned count;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return test_files_format("%s/%lx-%llx-%u", dir, (unsigned long)GetCurrentProcessId(), (unsigned long long)t.QuadPart, ++count);
}

bool test_store_work(TestStore *s, TestWork *out, char **err)
{
    char *dir = test_files_join(s->folder, ".tmp");
    HANDLE h = INVALID_HANDLE_VALUE;
    bool ok;
    memset(out, 0, sizeof *out);
    ok = test_files_mkdirs(dir);
    if (ok) {
        remove_leftovers(dir);
        out->folder = new_name(dir);
        out->files = test_files_join(out->folder, "files");
        h = hold(out->folder, CREATE_NEW);
        ok = h != INVALID_HANDLE_VALUE && make_folder(out->folder) && make_folder(out->files);
        out->held = h == INVALID_HANDLE_VALUE ? NULL : h;
    }
    if (!ok) {
        *err = test_files_format("a folder cannot be made in %s (Windows error %lu)", dir, (unsigned long)GetLastError());
        test_store_work_end(out);
    }
    free(dir);
    return ok;
}

void test_store_work_end(TestWork *w)
{
    if (w->held && w->folder) np_rmtree(w->folder);
    if (w->held) CloseHandle(w->held);
    free(w->folder);
    free(w->files);
    memset(w, 0, sizeof *w);
}

/* Renames a folder. A scanner may hold a file of it for a moment, so it tries for a while. */
static bool move_folder(const char *from, const char *to)
{
    wchar_t *a = test_files_wide(from), *b = test_files_wide(to);
    bool ok = false;
    for (int tries = 0; tries < 100 && !ok; tries++) {
        DWORD e;
        if (tries) Sleep(100);
        ok = MoveFileExW(a, b, MOVEFILE_WRITE_THROUGH) != 0;
        e = GetLastError();
        if (!ok && e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION) break;
        if (!ok && test_files_state(to) != TEST_FILES_NONE) break;
    }
    free(a);
    free(b);
    return ok;
}

bool test_store_put(TestStore *s, const TestRecord *r, TestWork *w, char **err)
{
    char *dir = part_folder(s, r->test, r->part), *to = test_files_join(dir, r->key);
    char *report = report_text(r), *inputs = test_inputs_text(r->inputs, r->ninputs);
    char *report_path = test_files_join(w->folder, "report.md"), *inputs_path = test_files_join(w->folder, "inputs.txt");
    TestRecord there;
    bool ok = false;
    if (test_files_mkdirs(dir) && test_files_write(inputs_path, inputs, strlen(inputs)) &&
        test_files_write(report_path, report, strlen(report)) && read_record(w->folder, r->test, r->part, r->key, &there)) {
        test_record_free(&there); /* only what will be read back */
        ok = true;
        if (test_files_state(to) != TEST_FILES_NONE) { /* the one before, or a damaged one: out of the way */
            char *tmp = test_files_join(s->folder, ".tmp"), *away = new_name(tmp);
            ok = move_folder(to, away);
            if (ok && !(ok = move_folder(w->folder, to))) move_folder(away, to);
            else if (ok) np_rmtree(away);
            free(tmp);
            free(away);
        } else {
            ok = move_folder(w->folder, to);
        }
    }
    if (!ok) *err = test_files_format("the result cannot be put into %s", dir);
    free(dir);
    free(to);
    free(report);
    free(inputs);
    free(report_path);
    free(inputs_path);
    return ok;
}
