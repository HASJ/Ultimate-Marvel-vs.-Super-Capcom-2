/* test_store_notes: what the store keeps beside the records: the log of overrides, the marks of flaky parts, and the room
 * that traces may take. See test_store.h. */
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "test_files.h"
#include "test_run.h"
#include "test_store.h"

#define LOG_FILE "overrides.txt"
#define UNDER_WAY ".overrides"
#define GONE "traces-removed" /* in the folder of a record that had some */
#define UNSEEN " (its end was not seen: killed?)"
#define ROOM (5ULL * 1024 * 1024 * 1024)

/* ---- the override log ---- */

struct TestOverride {
    HANDLE h; /* a file of UNDER_WAY that nobody else can open while this process lives */
    char *line;
};

/* The text with blanks for whatever would end a line or a column: the controls, NEL, and the two separators of Unicode. */
static char *one_field(const char *text)
{
    char *s = util_xstrdup(text), *to = s;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        if (p[0] == 0xc2 && p[1] == 0x85) p += 1, *to++ = ' ';
        else if (p[0] == 0xe2 && p[1] == 0x80 && (p[2] == 0xa8 || p[2] == 0xa9)) p += 2, *to++ = ' ';
        else *to++ = *p < 0x20 || *p == 0x7f ? ' ' : (char)*p;
    }
    *to = '\0';
    return s;
}

static char *line_of(const char *worktree, const char *what, const char *kind, const char *reason)
{
    char now[32], *a = one_field(worktree), *b = one_field(what), *c = one_field(reason), *line;
    test_run_utc(now);
    line = test_files_format("%s\t%s\t%s\t%s\t%s", now, a, b, kind, c);
    free(a);
    free(b);
    free(c);
    return line;
}

/* Adds the line in one write at the end of the file, wherever that is by then: Windows moves nobody's line for it. */
static bool append(TestStore *s, const char *line, const char *end)
{
    char *path = test_files_join(test_store_folder(s), LOG_FILE), *text = test_files_format("%s%s\n", line, end);
    wchar_t *w = test_files_wide(path);
    HANDLE h = INVALID_HANDLE_VALUE;
    DWORD got = 0, n = (DWORD)strlen(text);
    bool ok;
    test_files_mkdirs(test_store_folder(s));
    for (int tries = 0; h == INVALID_HANDLE_VALUE && tries < 50; tries++) { /* an editor may have it for a moment */
        if (tries) Sleep(100);
        h = CreateFileW(w, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE && GetLastError() != ERROR_SHARING_VIOLATION) break;
    }
    ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text, n, &got, NULL) && got == n;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    free(w);
    free(path);
    free(text);
    return ok;
}

static void delete_open(HANDLE h)
{
    FILE_DISPOSITION_INFO gone = {.DeleteFile = TRUE};
    SetFileInformationByHandle(h, FileDispositionInfo, &gone, sizeof gone);
}

/* Writes the lines of the overrides whose process is gone. */
static void sweep(TestStore *s)
{
    char *dir = test_files_join(test_store_folder(s), UNDER_WAY);
    StrList l = {0};
    if (test_files_state(dir) == TEST_FILES_FOLDER) test_files_list(dir, false, &l);
    for (size_t i = 0; i < l.n; i++) {
        char *path = test_files_join(dir, l.v[i]);
        wchar_t *w = test_files_wide(path);
        HANDLE h = CreateFileW(w, GENERIC_READ | DELETE, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD size = h == INVALID_HANDLE_VALUE ? 0 : GetFileSize(h, NULL), got = 0;
        free(w);
        free(path);
        if (h == INVALID_HANDLE_VALUE) continue; /* it is still under way */
        if (size && size < 1u << 20) {
            char *line = util_xcalloc(size + 1, 1);
            if (ReadFile(h, line, size, &got, NULL) && got == size && append(s, line, UNSEEN "\t-")) delete_open(h);
            free(line);
        } else {
            delete_open(h); /* killed before it had written it, so before anything ran */
        }
        CloseHandle(h);
    }
    strlist_free(&l);
    free(dir);
}

TestOverride *test_store_override(TestStore *s, const char *worktree, const char *what, const char *kind, const char *reason, char **err)
{
    static unsigned count;
    char *dir = test_files_join(test_store_folder(s), UNDER_WAY), *path;
    wchar_t *w;
    TestOverride *o = util_xcalloc(1, sizeof *o);
    LARGE_INTEGER t;
    DWORD got = 0, n;
    test_files_mkdirs(dir);
    sweep(s);
    QueryPerformanceCounter(&t);
    path = test_files_format("%s/%lx-%llx-%u", dir, (unsigned long)GetCurrentProcessId(), (unsigned long long)t.QuadPart, ++count);
    w = test_files_wide(path);
    o->line = line_of(worktree, what, kind, reason);
    n = (DWORD)strlen(o->line);
    o->h = CreateFileW(w, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (o->h == INVALID_HANDLE_VALUE || !WriteFile(o->h, o->line, n, &got, NULL) || got != n) {
        *err = test_files_format("the reason cannot be noted in %s (Windows error %lu)", dir, (unsigned long)GetLastError());
        if (o->h != INVALID_HANDLE_VALUE) delete_open(o->h), CloseHandle(o->h);
        free(o->line);
        free(o);
        o = NULL;
    }
    free(w);
    free(path);
    free(dir);
    return o;
}

void test_store_override_end(TestStore *s, TestOverride *o, double seconds)
{
    char *end;
    if (!o) return;
    end = test_files_format("\t%.0f", seconds);
    if (append(s, o->line, end)) delete_open(o->h); /* else the next one writes it */
    CloseHandle(o->h);
    free(end);
    free(o->line);
    free(o);
}

bool test_store_log(TestStore *s, const char *worktree, const char *what, const char *kind, const char *reason, double seconds)
{
    char *line = line_of(worktree, what, kind, reason), *end = test_files_format("\t%.0f", seconds);
    bool ok = append(s, line, end);
    free(line);
    free(end);
    return ok;
}

char *test_store_log_text(TestStore *s)
{
    char *path = test_files_join(test_store_folder(s), LOG_FILE), *text;
    sweep(s);
    text = test_files_read_text(path);
    free(path);
    return text;
}

/* ---- the marks ---- */

static char *mark_path(const TestStore *s, const char *test, const char *part)
{
    return test_files_format("%s/%s/%s/flaky.txt", test_store_folder(s), test, part);
}

bool test_store_mark(TestStore *s, const char *test, const char *part, TestMark *out)
{
    char *path = mark_path(s, test, part), *text;
    bool there = test_files_state(path) != TEST_FILES_NONE;
    memset(out, 0, sizeof *out);
    if (there) {
        StrList l;
        text = test_files_read_text(path);
        l = util_py_split(text ? text : "", "\n");
        if (l.n >= 4 && strlen(l.v[0]) == 23 && (!*l.v[2] || strlen(l.v[2]) == 64)) {
            snprintf(out->since, sizeof out->since, "%s", l.v[0]);
            out->what = util_xstrdup(l.v[1]);
            snprintf(out->key, sizeof out->key, "%s", l.v[2]);
            out->passes = atoi(l.v[3]);
        } else {
            out->what = util_xstrdup("its mark cannot be read");
        }
        strlist_free(&l);
        free(text);
    }
    free(path);
    return there;
}

bool test_store_mark_set(TestStore *s, const char *test, const char *part, const TestMark *m, char **err)
{
    char *path = mark_path(s, test, part), *made = test_files_format("%s.%lx", path, (unsigned long)GetCurrentProcessId());
    char *dir = test_files_format("%s/%s/%s", test_store_folder(s), test, part);
    wchar_t *to = test_files_wide(path), *from = test_files_wide(made);
    bool ok;
    if (m) {
        char *text = test_files_format("%s\n%s\n%s\n%d\n", m->since, m->what, m->key, m->passes);
        ok = test_files_mkdirs(dir) && test_files_write(made, text, strlen(text)) &&
             MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
        free(text);
    } else {
        ok = DeleteFileW(to) || GetLastError() == ERROR_FILE_NOT_FOUND;
    }
    if (!ok) *err = test_files_format("the mark %s cannot be written (Windows error %lu)", path, (unsigned long)GetLastError());
    free(to);
    free(from);
    free(dir);
    free(made);
    free(path);
    return ok;
}

void test_mark_free(TestMark *m)
{
    free(m->what);
    memset(m, 0, sizeof *m);
}

/* ---- room ---- */

typedef struct {
    char *name;
    unsigned long long size;
} Entry;
typedef VEC(Entry) Entries;

/* The folders or the files in a folder, links and names with a dot in front left out. */
static Entries entries_of(const char *dir, bool folders)
{
    char *pattern = test_files_join(dir, "*");
    wchar_t *w = test_files_wide(pattern);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(w, &fd);
    Entries out = {0};
    free(w);
    free(pattern);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        Entry e = {.size = (unsigned long long)fd.nFileSizeHigh << 32 | fd.nFileSizeLow};
        if (fd.cFileName[0] == L'.' || (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        if (((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != folders) continue;
        e.name = test_files_utf8(fd.cFileName);
        VEC_PUSH(&out, e);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}

static void free_entries(Entries *l)
{
    for (size_t i = 0; i < l->n; i++) free(l->v[i].name);
    VEC_FREE(l);
}

/* The bytes of a record's traces; remove: deletes them. */
static unsigned long long traces(const char *folder, bool remove)
{
    static const char *const PLACES[] = {"files", "run"};
    Entries dirs = entries_of(folder, true);
    unsigned long long sum = 0;
    for (size_t d = 0; d < dirs.n; d++) {
        char *dir = test_files_join(folder, dirs.v[d].name);
        Entries l = {0};
        if (strcmp(dirs.v[d].name, PLACES[0]) == 0 || strcmp(dirs.v[d].name, PLACES[1]) == 0) l = entries_of(dir, false);
        for (size_t i = 0; i < l.n; i++) {
            char *path = test_files_join(dir, l.v[i].name);
            if (strstr(l.v[i].name, "trace")) {
                sum += l.v[i].size;
                if (remove) {
                    wchar_t *w = test_files_wide(path);
                    DeleteFileW(w); /* one that is being read stays until the next time */
                    free(w);
                }
            }
            free(path);
        }
        free_entries(&l);
        free(dir);
    }
    free_entries(&dirs);
    return sum;
}

bool test_store_has_trace(const char *folder)
{
    return traces(folder, false) > 0;
}

bool test_store_trace_gone(const char *folder)
{
    char *path = test_files_join(folder, GONE);
    bool gone = test_files_state(path) != TEST_FILES_NONE;
    free(path);
    return gone;
}

typedef struct {
    char *test, *part, *key, *folder;
    char ended[32];
    unsigned long long size;
} Traced;

static int by_age(const void *a, const void *b)
{
    return strcmp(((const Traced *)b)->ended, ((const Traced *)a)->ended);
}

/* Takes a record's traces away, unless somebody has its lock: a run that may be about to replace it. */
static bool take_away(TestStore *s, const Traced *t)
{
    char *err = NULL, *gone;
    TestLock *l = test_store_try_lock(s, t->test, t->part, t->key, &err);
    free(err);
    if (!l) return false;
    gone = test_files_join(t->folder, GONE); /* first: a record without its traces has to say so */
    if (test_files_write(gone, "", 0)) traces(t->folder, true);
    free(gone);
    test_store_unlock(l);
    return true;
}

void test_store_tidy(TestStore *s, const char *test, const char *part, bool every)
{
    char *setting = test_store_setting(s, "trace room bytes");
    unsigned long long room = setting ? strtoull(setting, NULL, 10) : ROOM, sum = 0;
    VEC(Traced) all = {0};
    Entries tests = entries_of(test_store_folder(s), true);
    size_t newer = 0;
    bool full = false;
    if (room > ROOM) room = ROOM;
    free(setting);
    for (size_t i = 0; i < tests.n; i++) {
        char *in_test = test_files_join(test_store_folder(s), tests.v[i].name);
        Entries parts = entries_of(in_test, true);
        for (size_t k = 0; k < parts.n; k++) {
            char *in_part = test_files_join(in_test, parts.v[k].name);
            Entries keys = entries_of(in_part, true);
            bool own = strcmp(tests.v[i].name, test) == 0 && strcmp(parts.v[k].name, part) == 0;
            for (size_t m = 0; m < keys.n; m++) {
                Traced t = {.folder = test_files_join(in_part, keys.v[m].name)};
                TestRecord r;
                t.size = traces(t.folder, false);
                if ((t.size || own) && test_store_find(s, tests.v[i].name, parts.v[k].name, keys.v[m].name, &r)) {
                    t.test = util_xstrdup(r.test);
                    t.part = util_xstrdup(r.part);
                    t.key = util_xstrdup(r.key);
                    snprintf(t.ended, sizeof t.ended, "%s", r.ended);
                    test_record_free(&r);
                    VEC_PUSH(&all, t);
                } else {
                    free(t.folder);
                }
            }
            free_entries(&keys);
            free(in_part);
        }
        free_entries(&parts);
        free(in_test);
    }
    free_entries(&tests);
    if (all.n) qsort(all.v, all.n, sizeof *all.v, by_age);
    for (size_t i = 0; i < all.n; i++) { /* the newest first, so what goes is always the oldest */
        Traced *t = &all.v[i];
        bool own = strcmp(t->test, test) == 0 && strcmp(t->part, part) == 0;
        bool surplus = own && !every && newer++ >= TEST_STORE_RUNS;
        full |= !surplus && sum + t->size > room; /* from here on all go, also one that would still fit */
        if (t->size && !((surplus || full) && take_away(s, t))) sum += t->size;
        free(t->test);
        free(t->part);
        free(t->key);
        free(t->folder);
    }
    VEC_FREE(&all);
}
