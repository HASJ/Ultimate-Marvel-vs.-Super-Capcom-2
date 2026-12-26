/* runner_reads: see runner_reads.h. */
#include "runner_reads.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "input_log.h"
#include "proc.h"
#include "sha256.h"
#include "test.h"
#include "util.h"

/* The sources that the repo index reads as a whole: a suite that looks one name up in it notes the answer, not the files. */
static const char *const SOURCES[] = {"src", "include"};
/* the build folders of the compiler; ports/build-dist, the installed game, is none */
static const char *const BUILDS[] = {"tools/c/build", "ports/build"};

static InputLog *noted;
static int depth;
static unsigned started;  /* the processes of this one's job, at the start */
static StrMap sources;    /* path: "size time" at the start, of every file below SOURCES */
static StrMap folders;    /* path: the hash of its names at the start, of SOURCES and every folder below them */

/* How many processes the job of this process has had; 0 when it is in none. */
static unsigned processes(void)
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION info;
    return QueryInformationJobObject(NULL, JobObjectBasicAccountingInformation, &info, sizeof info, NULL) ? info.TotalProcesses : 0;
}

static void note_state(const char *path)
{
    long long size;
    unsigned long long time;
    char text[64];
    input_log_file_state(path, &size, &time);
    snprintf(text, sizeof text, "%lld %llu", size, time);
    smap_set(&sources, path, smap_val_p(util_xstrdup(text)));
}

static void walk_sources(const char *dir)
{
    StrList names = util_list_dir(dir, "*");
    char *hash = util_xmalloc(65);
    input_log_names_hash(&names, hash);
    smap_set(&folders, dir, smap_val_p(hash));
    for (size_t i = 0; i < names.n; i++) {
        char *path = util_path_join(dir, names.v[i]), *full = input_log_normalize(path);
        DWORD what = GetFileAttributesA(full);
        if (what != INVALID_FILE_ATTRIBUTES && (what & FILE_ATTRIBUTE_DIRECTORY)) walk_sources(full);
        else note_state(full);
        free(full);
        free(path);
    }
    strlist_free(&names);
}

void runner_reads_begin(void)
{
    smap_init(&sources);
    smap_init(&folders);
    for (size_t i = 0; i < sizeof SOURCES / sizeof *SOURCES; i++) {
        char *dir = util_path_join(test_root(), SOURCES[i]), *full = input_log_normalize(dir);
        walk_sources(full);
        free(full);
        free(dir);
    }
    started = processes();
    noted = input_log_new();
    depth = input_log_depth();
    input_log_push(noted);
}

/* Is path the folder dir or below it? */
static bool within(const char *path, const char *dir)
{
    size_t n = strlen(dir);
    while (n && dir[n - 1] == '/') n--;
    return n && _strnicmp(path, dir, n) == 0 && (path[n] == '/' || !path[n]);
}

typedef struct {
    char *root, *drop, *temp;
    StrList lines;
    char *why; /* there can be no list */
} Writer;

static void no_list(Writer *w, const char *what, const char *why)
{
    StrBuf sb;
    if (w->why) return;
    sb_init(&sb);
    sb_printf(&sb, "%s%s", what, why);
    w->why = sb_take(&sb);
}

/* The path below the repository, "" for itself; NULL when it is no input. One that is elsewhere on the PC is told. Malloc'ed. */
static char *input_path(Writer *w, const char *path)
{
    const char *rel;
    if (within(path, w->drop) || within(path, w->temp)) return NULL;
    if (!within(path, w->root)) {
        no_list(w, path, " is outside the repository, and it read that");
        return NULL;
    }
    rel = path + strlen(w->root);
    rel += *rel == '/';
    if (_stricmp(rel, "VERSION") == 0) return NULL; /* the editor shows it, and it changes with every commit */
    for (size_t i = 0; i < sizeof BUILDS / sizeof *BUILDS; i++)
        if (within(rel, BUILDS[i])) return NULL;
    return proc_utf8_from_ansi(rel);
}

static void add_line(Writer *w, const char *kind, const char *path, const char *hash)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s:%s\t%s", kind, path, hash);
    strlist_push(&w->lines, sb.s);
    sb_free(&sb);
}

/* A file with the state it had when it was first read: hashed now, it must still be that one. */
static void add_file(Writer *w, const char *path, long long size, unsigned long long time)
{
    char *rel = input_path(w, path), *full, hex[65] = "";
    long long now;
    unsigned long long then;
    if (!rel) return;
    full = proc_utf8_from_ansi(path);
    if (size == -1) snprintf(hex, sizeof hex, "absent");
    else if (size == -2) snprintf(hex, sizeof hex, "folder");
    else if (!sha256_file(full, hex, NULL)) no_list(w, rel, " cannot be read now");
    input_log_file_state(path, &now, &then);
    if (now != size || then != time) no_list(w, rel, " changed while it ran");
    if (strpbrk(rel, "\t\r\n")) no_list(w, "a file it read", " has a name that no list can hold");
    add_line(w, "read", rel, hex);
    free(full);
    free(rel);
}

static void add_folder(Writer *w, const char *dir, const char *pattern, const char *hash)
{
    char *rel = input_path(w, dir), now[65], *name;
    if (!rel) return;
    input_log_hash_dir(dir, pattern, now);
    if (strcmp(hash, now) != 0) no_list(w, rel, " got or lost files while it ran");
    name = *rel ? util_path_join(rel, pattern) : util_xstrdup(pattern);
    for (char *p = name; *p; p++)
        if (*p == '\\') *p = '/';
    add_line(w, "list", name, now);
    free(name);
    free(rel);
}

static void add_sources(Writer *w)
{
    size_t it = 0;
    const char *path;
    SmapVal v;
    while (smap_next(&folders, &it, &path, &v)) add_folder(w, path, "*", v.p);
    it = 0;
    while (smap_next(&sources, &it, &path, &v)) {
        long long size = 0;
        unsigned long long time = 0;
        sscanf(v.p, "%lld %llu", &size, &time);
        add_file(w, path, size, time);
    }
}

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static bool write_list(const char *file, const char *first, const StrList *lines)
{
    StrBuf sb;
    bool ok;
    sb_init(&sb);
    sb_printf(&sb, "%s\n", first);
    for (size_t i = 0; lines && i < lines->n; i++)
        if (!i || strcmp(lines->v[i], lines->v[i - 1]) != 0) sb_printf(&sb, "%s\n", lines->v[i]);
    ok = util_write_bytes(file, sb.s, sb.len);
    sb_free(&sb);
    return ok;
}

bool runner_reads_declared(const char *file)
{
    return write_list(file, "declared", NULL);
}

bool runner_reads_end(const char *file, const char *drop)
{
    Writer w = {.root = input_log_normalize(test_root()), .drop = input_log_normalize(drop)};
    char temp[MAX_PATH + 1] = "", *first;
    unsigned now = processes();
    bool ok, all = input_log_value_count(noted) > 0;
    GetTempPathA(sizeof temp, temp);
    w.temp = input_log_normalize(temp);
    input_log_pop_to(depth);
    if (!now || now != started) no_list(&w, "it started a program", ", whose reads nobody notes");
    for (size_t i = 0; i < input_log_file_count(noted); i++) {
        const char *path = input_log_file_at(noted, i);
        long long size = 0;
        unsigned long long time = 0;
        input_log_file_recorded(noted, path, &size, &time);
        add_file(&w, path, size, time);
    }
    for (size_t i = 0; i < input_log_dir_count(noted); i++) {
        const char *dir, *pattern, *hash;
        input_log_dir_at(noted, i, &dir, &pattern, &hash);
        add_folder(&w, dir, pattern, hash);
    }
    for (size_t i = 0; i < input_log_tag_count(noted); i++) { /* the files of a folder that hold a tag: every one was read for it */
        const char *dir, *pattern, *tag, *hash;
        char *rel;
        input_log_tag_at(noted, i, &dir, &pattern, &tag, &hash);
        rel = input_path(&w, dir);
        if (rel && !within(rel, "src")) no_list(&w, rel, " was searched for a character's tag");
        all |= rel != NULL;
        free(rel);
    }
    if (all) add_sources(&w);
    qsort(w.lines.v, w.lines.n, sizeof *w.lines.v, by_text);
    if (w.why) {
        first = util_xmalloc(strlen(w.why) + 16);
        sprintf(first, "no list: %s", w.why);
        ok = write_list(file, first, NULL);
        free(first);
    } else {
        ok = write_list(file, "reads", &w.lines);
    }
    strlist_free(&w.lines);
    free(w.root);
    free(w.drop);
    free(w.temp);
    free(w.why);
    input_log_free(noted);
    noted = NULL;
    return ok;
}
