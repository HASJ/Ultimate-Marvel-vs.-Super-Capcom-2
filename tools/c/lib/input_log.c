/* input_log: see input_log.h. */
#include "input_log.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sha256.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

typedef struct {
    char *dir, *pattern, hash[65];
} DirEntry;

typedef struct {
    char *dir, *pattern, tag[8], hash[65];
} TagEntry;

typedef struct {
    char *domain, *key, *value;
} ValueEntry;

/* The state of a file as the log first saw it: size and last write time (see input_log_file_state). */
typedef struct {
    long long size;
    unsigned long long time;
    bool explicit_; /* noted by input_log_note_file_state: the state of the content a cache holds, not the first state of the thread */
} FileState;

/* The size a file gets in a log that was told two different states of it (input_log_note_file_state): no file has it, so the entry never matches. */
#define STATE_MIXED (-3LL)

struct InputLog {
    StrMap file_set; /* key: the normalised path; value: a FileState * (owned) */
    StrList files;   /* the same paths, sorted once sorted_files is set */
    bool sorted_files;
    StrMap dir_set; /* key: dir \n pattern; only the keys count */
    VEC(DirEntry) dirs;
    bool sorted_dirs;
    StrMap tag_set; /* key: dir, pattern and tag */
    VEC(TagEntry) tags;
    bool sorted_tags;
    StrMap value_set; /* key: domain and key */
    VEC(ValueEntry) values;
    bool sorted_values;
    bool fresh; /* a private log (input_log_private_begin): its owner checks itself against it, so it takes the state of a file now */
};

static _Thread_local InputLog *stack[LOG_STACK_MAX];
static _Thread_local int depth;
static _Thread_local bool noting; /* set while a note lists a folder, so that the listing is not noted again */

/* The paths noted lately, by absolute spelling, with the generation of the stack they were noted under (the logs pushed, which
 * only ever gain entries): a note of a path that is in it, under the same stack, would add nothing. A build reads a few
 * hundred files over and over, so this saves the work of the note for most of them. */
#define NOTE_MEMO 2048
static _Thread_local struct {
    char *path;
    uint64_t gen;
} note_memo[NOTE_MEMO];
static _Thread_local uint64_t stack_gen = 1;

/* The state each file had when this thread FIRST read it (input_log_note_read, whether a log is pushed or not), path -> FileState *.
 * A later read does not change it. Every note of the file under a log (a read, or the note of a cache hit with input_log_note_file)
 * takes the state from here: the state the oldest data in the process was read at, never the state of the file now. A file edited
 * after that first read therefore stamps as it was, and the character is built again next time. input_log_reset_states forgets
 * the table. */
static _Thread_local StrMap fill_states;
static _Thread_local bool fill_states_ready;

InputLog *input_log_new(void)
{
    InputLog *log = util_xcalloc(1, sizeof *log);
    smap_init(&log->file_set);
    smap_init(&log->dir_set);
    smap_init(&log->tag_set);
    smap_init(&log->value_set);
    return log;
}

void input_log_free(InputLog *log)
{
    if (!log) return;
    {
        size_t it = 0;
        const char *k;
        SmapVal v;
        while (smap_next(&log->file_set, &it, &k, &v)) free(v.p);
    }
    smap_free(&log->file_set);
    strlist_free(&log->files);
    smap_free(&log->dir_set);
    for (size_t i = 0; i < log->dirs.n; i++) {
        free(log->dirs.v[i].dir);
        free(log->dirs.v[i].pattern);
    }
    VEC_FREE(&log->dirs);
    smap_free(&log->tag_set);
    for (size_t i = 0; i < log->tags.n; i++) {
        free(log->tags.v[i].dir);
        free(log->tags.v[i].pattern);
    }
    VEC_FREE(&log->tags);
    smap_free(&log->value_set);
    for (size_t i = 0; i < log->values.n; i++) {
        free(log->values.v[i].domain);
        free(log->values.v[i].key);
        free(log->values.v[i].value);
    }
    VEC_FREE(&log->values);
    free(log);
}

void input_log_push(InputLog *log)
{
    if (depth >= LOG_STACK_MAX) util_die("input_log_push: more than %d logs pushed", LOG_STACK_MAX);
    stack[depth++] = log;
    stack_gen++;
}

void input_log_pop(void)
{
    if (depth > 0) depth--;
    stack_gen++;
}

int input_log_depth(void)
{
    return depth;
}

void input_log_pop_to(int to)
{
    while (depth > to && depth > 0) depth--;
    stack_gen++;
}

InputLog *input_log_private_begin(InputLogSaved *saved)
{
    InputLog *log = input_log_new();
    log->fresh = true;
    memcpy(saved->stack, stack, sizeof stack);
    saved->depth = depth;
    saved->noting = noting;
    depth = 0;
    noting = false;
    stack[depth++] = log;
    stack_gen++;
    return log;
}

void input_log_private_end(const InputLogSaved *saved)
{
    memcpy(stack, saved->stack, sizeof stack);
    depth = saved->depth;
    noting = saved->noting;
    stack_gen++;
}

bool input_log_active(void)
{
    return depth > 0 && !noting;
}

bool input_log_suspend(bool on)
{
    bool was = noting;
    noting = on;
    return was;
}

/* True for a path GetFullPathName would give back as it is (up to the separators and the drive letter): `X:/` or `X:\`,
 * then names with no empty, `.` or `..` part and no name ending in a dot or a space or holding a colon. It saves the system
 * call for the paths the build reads, which are almost all of this kind. */
static bool already_full(const char *p)
{
    if (!((p[0] >= 'a' && p[0] <= 'z') || (p[0] >= 'A' && p[0] <= 'Z')) || p[1] != ':' || (p[2] != '/' && p[2] != '\\'))
        return false;
    for (const char *name = p + 3; *name;) {
        const char *end = name + strcspn(name, "/\\");
        size_t len = (size_t)(end - name);
        if (len == 0) return !*end; /* a trailing separator is as it is; an empty part (//) is not */
        if (name[len - 1] == '.' || name[len - 1] == ' ' || memchr(name, ':', len)) return false;
        name = *end ? end + 1 : end;
    }
    return true;
}

char *input_log_normalize(const char *path)
{
    char *out;
#ifdef _WIN32
    char full[MAX_PATH * 4];
    DWORD n = already_full(path) ? 0 : GetFullPathNameA(path, sizeof full, full, NULL);
    out = util_xstrdup(n > 0 && n < sizeof full ? full : path);
#else
    out = util_xstrdup(path);
#endif
    for (char *p = out; *p; p++)
        if (*p == '\\') *p = '/';
    if (out[0] && out[1] == ':' && out[0] >= 'A' && out[0] <= 'Z') out[0] = (char)(out[0] + 32);
    return out;
}

/* Adds the file at norm with the state st; a file the log has keeps its first state, unless replace is set. */
static void add_file(InputLog *log, const char *norm, const FileState *st, bool replace)
{
    SmapVal v;
    if (smap_get(&log->file_set, norm, &v)) {
        FileState *old = v.p;
        if (replace) {
            *old = *st;
        } else if ((old->explicit_ || st->explicit_) && (old->size != st->size || old->time != st->time)) {
            /* the content of a cache and the first state of the thread disagree about this file: no state of the file is the right one */
            old->size = STATE_MIXED;
            old->time = 0;
            old->explicit_ = true;
        }
        return;
    }
    FileState *copy = util_xmalloc(sizeof *copy);
    *copy = *st;
    smap_set(&log->file_set, norm, smap_val_p(copy));
    strlist_push(&log->files, norm);
    log->sorted_files = false;
}

/* The state of the file at norm now: one stat, made only when a log lacks the file. */
static void state_now(const char *norm, FileState *st)
{
    input_log_file_state(norm, &st->size, &st->time);
    st->explicit_ = false;
}

void input_log_add_file_state(InputLog *log, const char *path, long long size, unsigned long long time)
{
    char *norm = input_log_normalize(path);
    FileState st = {size, time, false};
    add_file(log, norm, &st, false);
    free(norm);
}

void input_log_add_file(InputLog *log, const char *path)
{
    char *norm = input_log_normalize(path);
    FileState st;
    state_now(norm, &st);
    add_file(log, norm, &st, false);
    free(norm);
}

bool input_log_file_recorded(const InputLog *log, const char *norm_path, long long *size, unsigned long long *time)
{
    SmapVal v;
    if (!smap_get(&log->file_set, norm_path, &v)) return false;
    *size = ((const FileState *)v.p)->size;
    *time = ((const FileState *)v.p)->time;
    return true;
}

static void remember_fill_state(const char *norm, const FileState *st)
{
    SmapVal v;
    if (!fill_states_ready) {
        smap_init(&fill_states);
        fill_states_ready = true;
    }
    if (smap_get(&fill_states, norm, &v)) {
        *(FileState *)v.p = *st;
    } else {
        FileState *copy = util_xmalloc(sizeof *copy);
        *copy = *st;
        smap_set(&fill_states, norm, smap_val_p(copy));
    }
}

void input_log_reset_states(void)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    if (!fill_states_ready) return;
    while (smap_next(&fill_states, &it, &k, &v)) free(v.p);
    smap_free(&fill_states);
    smap_init(&fill_states);
}

void input_log_forget_state(const char *path)
{
    char *norm;
    SmapVal v;
    if (!path || !*path || !fill_states_ready) return;
    norm = input_log_normalize(path);
    if (smap_get(&fill_states, norm, &v)) {
        free(v.p);
        smap_del(&fill_states, norm);
    }
    free(norm);
}

/* path is prefix itself or a path inside it (prefix of plen bytes, no trailing '/' unless it is a root). Windows compares
 * without case, so another spelling of the same temporary folder still matches. */
static bool path_under_prefix(const char *path, const char *prefix, size_t plen)
{
#ifdef _WIN32
    if (_strnicmp(path, prefix, plen)) return false;
#else
    if (strncmp(path, prefix, plen)) return false;
#endif
    return !path[plen] || path[plen] == '/' || prefix[plen - 1] == '/';
}

/* Removes (and frees the value of) every key of m under prefix; with normalize the keys are spelled as callers gave them. */
static void forget_matching(StrMap *m, const char *prefix, size_t plen, bool normalize)
{
    StrList keys = {0};
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(m, &it, &k, &v)) {
        char *norm = normalize ? input_log_normalize(k) : NULL;
        if (path_under_prefix(norm ? norm : k, prefix, plen)) strlist_push(&keys, k);
        free(norm);
    }
    for (size_t i = 0; i < keys.n; i++)
        if (smap_get(m, keys.v[i], &v)) {
            free(v.p);
            smap_del(m, keys.v[i]);
        }
    strlist_free(&keys);
}

static _Thread_local StrMap tag_memo; /* path -> TagMemo * */
static _Thread_local bool tag_memo_ready;

void input_log_forget_prefix(const char *dir)
{
    char *prefix;
    size_t plen;
    if (!dir || !*dir) return;
    prefix = input_log_normalize(dir);
    plen = strlen(prefix);
    /* a trailing '/' goes, except on a root ("/" or "c:/") */
    while (plen > 1 && prefix[plen - 1] == '/' && !(plen == 3 && prefix[1] == ':')) prefix[--plen] = '\0';
    if (fill_states_ready) forget_matching(&fill_states, prefix, plen, false);
    if (tag_memo_ready) forget_matching(&tag_memo, prefix, plen, true);
    for (size_t i = 0; i < NOTE_MEMO; i++)
        if (note_memo[i].path) {
            char *norm = input_log_normalize(note_memo[i].path);
            if (path_under_prefix(norm, prefix, plen)) {
                free(note_memo[i].path);
                note_memo[i].path = NULL;
                note_memo[i].gen = 0;
            }
            free(norm);
        }
    free(prefix);
}

size_t input_log_state_count(void)
{
    return fill_states_ready ? smap_len(&fill_states) : 0;
}

/* The state the logs of the stack take for norm: the first state of this thread's reads (from the table; when there is none, the
 * state now), for a private log the state now. Lazy: the stat is made only when a log lacks the file and needs it. */
typedef struct {
    FileState first, now;
    bool have_first, have_now;
} StateSource;

static const FileState *state_for(const InputLog *log, const char *norm, StateSource *src)
{
    if (log->fresh || !src->have_first) {
        if (!src->have_now) {
            state_now(norm, &src->now);
            src->have_now = true;
        }
        if (log->fresh) return &src->now;
    }
    return &src->first;
}

void input_log_note_read(const char *path)
{
    char *norm;
    SmapVal v;
    StateSource src = {0};
    if (!path || !*path) return;
    /* nothing records (no log is pushed, or notes are suspended): all this call can do is keep the state of a first read, so a path that
     * is already kept needs no more than its lookup, with no copy of the path when it is already_full (a drive letter, a separator, no ".", ".." or empty part) */
    if (!input_log_active() && fill_states_ready && strlen(path) < 512 && already_full(path)) {
        char buf[512];
        size_t n = 0;
        for (; path[n]; n++) buf[n] = path[n] == '\\' ? '/' : path[n];
        buf[n] = '\0';
        if (buf[0] >= 'A' && buf[0] <= 'Z') buf[0] = (char)(buf[0] + 32);
        if (smap_get(&fill_states, buf, &v)) return;
    }
    norm = input_log_normalize(path);
    if (fill_states_ready && smap_get(&fill_states, norm, &v)) {
        src.first = *(const FileState *)v.p; /* the first read wins */
        src.have_first = true;
    } else {
        state_now(norm, &src.now);
        src.have_now = true;
        src.first = src.now;
        src.have_first = true;
        remember_fill_state(norm, &src.first);
    }
    if (input_log_active())
        for (int i = 0; i < depth; i++) add_file(stack[i], norm, state_for(stack[i], norm, &src), false);
    free(norm);
}

void input_log_note_file(const char *path)
{
    char *norm;
    size_t slot = 0;
    bool memo;
    if (!input_log_active() || !path || !*path) return;
    /* only an absolute spelling means the same file whatever the working folder */
    memo = (path[0] == '/' || path[0] == '\\' || (path[0] && path[1] == ':'));
    if (memo) {
        unsigned h = 2166136261u;
        for (const char *p = path; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
        slot = h % NOTE_MEMO;
        if (note_memo[slot].path && note_memo[slot].gen == stack_gen && !strcmp(note_memo[slot].path, path)) return;
    }
    norm = input_log_normalize(path);
    {
        /* each log that lacks the file takes the thread's first-read state of it (a stat only for a path no read touched, or for a private log) */
        StateSource src = {0};
        SmapVal v;
        bool looked = false;
        for (int i = 0; i < depth; i++) {
            if (smap_get(&stack[i]->file_set, norm, &v)) {
                /* an entry that came from input_log_note_file_state holds the state its cache was filled at; the first state of the thread
                 * is another cache's view of the file, and two states mark the file mixed (add_file). Other entries keep the cheap skip. */
                const FileState *have = v.p;
                if (!have->explicit_ || have->size == STATE_MIXED) continue;
            }
            if (!looked) {
                /* a file this thread read earlier keeps the state of its first read (a cache hit reads nothing now) */
                if (fill_states_ready && smap_get(&fill_states, norm, &v)) {
                    src.first = *(const FileState *)v.p;
                    src.have_first = true;
                }
                looked = true;
            }
            if (!src.have_first && !src.have_now) {
                state_now(norm, &src.now);
                src.have_now = true;
                src.first = src.now;
                src.have_first = true;
            }
            add_file(stack[i], norm, state_for(stack[i], norm, &src), false);
        }
    }
    free(norm);
    if (memo) {
        free(note_memo[slot].path);
        note_memo[slot].path = util_xstrdup(path);
        note_memo[slot].gen = stack_gen;
    }
}

void input_log_note_file_state(const char *path, long long size, unsigned long long time)
{
    char *norm;
    FileState st = {size, time, true};
    if (!input_log_active() || !path || !*path) return;
    norm = input_log_normalize(path);
    for (int i = 0; i < depth; i++) {
        if (stack[i]->fresh) { /* a private log takes the state now, as every note does */
            FileState now;
            state_now(norm, &now);
            add_file(stack[i], norm, &now, false);
        } else {
            add_file(stack[i], norm, &st, false);
        }
    }
    free(norm);
}

void input_log_note_written(const char *path)
{
    char *norm;
    FileState st;
    if (!path || !*path) return;
    norm = input_log_normalize(path);
    state_now(norm, &st);
    remember_fill_state(norm, &st); /* what this build wrote is the state of the file from now on */
    if (input_log_active())
        for (int i = 0; i < depth; i++) add_file(stack[i], norm, &st, true);
    free(norm);
}

bool input_log_exe_path(char *out, size_t cap)
{
#ifdef _WIN32
    DWORD n = GetModuleFileNameA(NULL, out, (DWORD)cap);
    return n > 0 && n < cap; /* n == cap: the path was cut */
#else
    (void)out;
    (void)cap;
    return false;
#endif
}

void input_log_note_join(const char *root, const char *rel)
{
    char buf[512];
    bool absolute;
    size_t la, lb, need_sep;
    if (!input_log_active()) return;
    absolute = rel[0] == '/' || rel[0] == '\\';
#ifdef _WIN32
    absolute = absolute || (((rel[0] | 0x20) >= 'a' && (rel[0] | 0x20) <= 'z') && rel[1] == ':');
#endif
    if (absolute || root[0] == '\0') {
        input_log_note_file(rel);
        return;
    }
    if (rel[0] == '\0') {
        input_log_note_file(root);
        return;
    }
    la = strlen(root);
    lb = strlen(rel);
    need_sep = (root[la - 1] == '/' || root[la - 1] == '\\') ? 0 : 1;
    if (la < sizeof buf && lb < sizeof buf && la + need_sep + lb < sizeof buf) {
        memcpy(buf, root, la);
        if (need_sep) buf[la] = '/';
        memcpy(buf + la + need_sep, rel, lb + 1);
        input_log_note_file(buf);
    } else {
        char *path = util_path_join(root, rel);
        input_log_note_file(path);
        free(path);
    }
}

void input_log_names_hash(const StrList *names, char hex[65])
{
    Sha256 c;
    unsigned char digest[32];
    sha256_init(&c);
    for (size_t i = 0; names && i < names->n; i++) {
        sha256_update(&c, names->v[i], strlen(names->v[i]));
        sha256_update(&c, "\n", 1);
    }
    sha256_final(&c, digest);
    sha256_hex(digest, hex);
}

static char *dir_key(const char *dir, const char *pattern)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s", dir, pattern);
    return sb_take(&sb);
}

static void add_dir(InputLog *log, const char *norm_dir, const char *pattern, const char *hash)
{
    char *key = dir_key(norm_dir, pattern);
    if (smap_get(&log->dir_set, key, NULL)) {
        free(key);
        return; /* the first state of a folder is kept */
    }
    DirEntry e;
    e.dir = util_xstrdup(norm_dir);
    e.pattern = util_xstrdup(pattern);
    memcpy(e.hash, hash, 65);
    smap_set(&log->dir_set, key, smap_val_i(1));
    VEC_PUSH(&log->dirs, e);
    log->sorted_dirs = false;
    free(key);
}

static char *normalize_dir(const char *dir)
{
    char *norm = input_log_normalize(dir && *dir ? dir : ".");
    size_t n = strlen(norm);
    while (n > 1 && norm[n - 1] == '/' && !(n == 3 && norm[1] == ':')) norm[--n] = '\0';
    return norm;
}

void input_log_note_dir(const char *dir, const char *pattern, const StrList *names)
{
    char *norm, hex[65];
    if (!input_log_active() || !dir || !pattern) return;
    norm = normalize_dir(dir);
    if (names) input_log_names_hash(names, hex);
    else input_log_hash_dir(dir, pattern, hex);
    for (int i = 0; i < depth; i++) add_dir(stack[i], norm, pattern, hex);
    free(norm);
}

void input_log_add_dir_hash(InputLog *log, const char *dir, const char *pattern, const char *hash)
{
    char *norm = normalize_dir(dir);
    add_dir(log, norm, pattern, hash);
    free(norm);
}

static _Thread_local unsigned long stat_count;

unsigned long input_log_stat_count(void)
{
    return stat_count;
}

/* One real stat of path (see input_log_file_state). */
static void stat_state(const char *path, long long *size, unsigned long long *time)
{
    stat_count++;
    *size = -1;
    *time = 0;
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) return;
    if (fa.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        *size = -2;
        return;
    }
    *size = (long long)(((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow);
    *time = ((unsigned long long)fa.ftLastWriteTime.dwHighDateTime << 32) | fa.ftLastWriteTime.dwLowDateTime;
#else
    struct stat st;
    if (stat(path, &st) != 0) return;
    if (S_ISDIR(st.st_mode)) {
        *size = -2;
        return;
    }
    *size = (long long)st.st_size;
    *time = (unsigned long long)st.st_mtime;
#endif
}

/* ---- a check run: each answer computed once ----
 * A caller that checks many stamps against a disk nothing changes meanwhile (gen_movelists --changed) brackets the checks with
 * input_log_check_run_begin/end. While a run is open on this thread, the state of a path, the listing of a folder (and so its hash) and
 * the value of a V entry are computed at the first ask and given again at every later one, so a file or a folder that 59 stamps hold is
 * looked at once. The tables are dropped at the end of the run, so no answer outlives it. Outside a run nothing is kept. */
typedef struct {
    StrList names;
    const uint8_t **masks; /* per name, the tag mask of the file (NULL for a name that is not a .c file); made by the first tag scan */
    char hash[65];         /* of the names, once hashed */
    bool hashed;
} RunListing;

static _Thread_local struct {
    bool on;
    unsigned serial;
    StrMap states;   /* path -> FileState * */
    StrMap listings; /* dir \n pattern -> RunListing * */
    StrMap values;   /* domain \n key -> char *: '0' (no such domain) or '1' and the value */
} run;
static _Thread_local unsigned run_serial_next;
static _Thread_local unsigned long listing_count;

unsigned long input_log_listing_count(void)
{
    return listing_count;
}

static void run_free_map(StrMap *m)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(m, &it, &k, &v)) {
        if (m == &run.listings) {
            strlist_free(&((RunListing *)v.p)->names);
            free(((RunListing *)v.p)->masks);
        }
        free(v.p);
    }
    smap_free(m);
    smap_init(m);
}

void input_log_check_run_begin(void)
{
    if (run.on) return;
    run.on = true;
    run.serial = ++run_serial_next;
    smap_init(&run.states);
    smap_init(&run.listings);
    smap_init(&run.values);
}

void input_log_check_run_end(void)
{
    if (!run.on) return;
    run_free_map(&run.states);
    run_free_map(&run.listings);
    run_free_map(&run.values);
    run.on = false;
    run.serial = 0;
}

unsigned input_log_check_run_serial(void)
{
    return run.on ? run.serial : 0;
}

void input_log_file_state(const char *path, long long *size, unsigned long long *time)
{
    stat_state(path, size, time);
}

void input_log_file_state_cached(const char *path, long long *size, unsigned long long *time)
{
    SmapVal v;
    FileState *st;
    if (!run.on) {
        stat_state(path, size, time);
        return;
    }
    if (smap_get(&run.states, path, &v)) {
        st = v.p;
    } else {
        st = util_xcalloc(1, sizeof *st);
        stat_state(path, &st->size, &st->time);
        smap_set(&run.states, path, smap_val_p(st));
    }
    *size = st->size;
    *time = st->time;
}

/* The kept listing of dir for pattern; only inside a run. No note is made. */
static RunListing *run_listing(const char *dir, const char *pattern)
{
    StrBuf sb;
    char *key;
    SmapVal v;
    RunListing *rl;
    bool was = input_log_suspend(true);
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s", dir, pattern);
    key = sb_take(&sb);
    if (smap_get(&run.listings, key, &v)) {
        rl = v.p;
    } else {
        rl = util_xcalloc(1, sizeof *rl);
        listing_count++;
        rl->names = util_list_dir(dir, pattern);
        smap_set(&run.listings, key, smap_val_p(rl));
    }
    free(key);
    input_log_suspend(was);
    return rl;
}

/* ---- tag entries: the files of a folder that hold the tag PLxx_L of a character ---- */

static void tag_text(int char_id, char tag[8])
{
    snprintf(tag, 8, "PL%02X_L", (unsigned)(char_id & 0xFF));
}

static char *tag_key(const char *dir, const char *pattern, const char *tag)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s\n%s", dir, pattern, tag);
    return sb_take(&sb);
}

static void add_tag(InputLog *log, const char *norm_dir, const char *pattern, const char *tag, const char *hash)
{
    char *key = tag_key(norm_dir, pattern, tag);
    TagEntry e;
    if (smap_get(&log->tag_set, key, NULL)) {
        free(key);
        return; /* the first state is kept */
    }
    e.dir = util_xstrdup(norm_dir);
    e.pattern = util_xstrdup(pattern);
    memcpy(e.tag, tag, 8);
    memcpy(e.hash, hash, 65);
    smap_set(&log->tag_set, key, smap_val_i(1));
    VEC_PUSH(&log->tags, e);
    log->sorted_tags = false;
    free(key);
}

bool input_log_tag_well_formed(const char *tag)
{
    return strlen(tag) == 6 && tag[0] == 'P' && tag[1] == 'L' && isxdigit((unsigned char)tag[2]) &&
           !islower((unsigned char)tag[2]) && isxdigit((unsigned char)tag[3]) && !islower((unsigned char)tag[3]) &&
           tag[4] == '_' && tag[5] == 'L';
}

bool input_log_add_tag(InputLog *log, const char *dir, const char *pattern, const char *tag, const char *hash)
{
    char *norm;
    if (!input_log_tag_well_formed(tag) || strlen(hash) != 64) return false;
    norm = normalize_dir(dir);
    add_tag(log, norm, pattern, tag, hash);
    free(norm);
    return true;
}

void input_log_note_char_tag(const char *dir, const char *pattern, int char_id, const char hash[65])
{
    char *norm, tag[8];
    if (!input_log_active() || !dir || !pattern) return;
    norm = normalize_dir(dir);
    tag_text(char_id, tag);
    for (int i = 0; i < depth; i++) add_tag(stack[i], norm, pattern, tag, hash);
    free(norm);
}

/* The scan of each file for tags is kept while the file's size and time stay the same, so that checking 59 stamps does
 * not read the 676 sources 59 times. mask has bit id set when the text holds PLxx_L for that id (xx in either case). */
typedef struct {
    long long size;
    unsigned long long time;
    uint8_t mask[32];
} TagMemo;
static int hex_digit(int c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void scan_tags(const char *text, uint8_t mask[32])
{
    memset(mask, 0, 32);
    for (const char *p = text; *p; p++) {
        int h, l;
        if ((p[0] != 'P' && p[0] != 'p') || (p[1] != 'L' && p[1] != 'l') || !p[2] || !p[3] || !p[4] || !p[5]) continue;
        h = hex_digit(p[2]);
        l = hex_digit(p[3]);
        if (h >= 0 && l >= 0 && p[4] == '_' && (p[5] == 'L' || p[5] == 'l')) mask[(h * 16 + l) / 8] |= (uint8_t)(1u << ((h * 16 + l) % 8));
    }
}

static const uint8_t *file_tag_mask(const char *path)
{
    long long size;
    unsigned long long time;
    SmapVal v;
    TagMemo *m;
    char *text;
    input_log_file_state(path, &size, &time);
    if (!tag_memo_ready) {
        smap_init(&tag_memo);
        tag_memo_ready = true;
    }
    if (smap_get(&tag_memo, path, &v)) {
        m = v.p;
        if (m->size == size && m->time == time) return m->mask;
    } else {
        m = util_xcalloc(1, sizeof *m);
        smap_set(&tag_memo, path, smap_val_p(m));
    }
    m->size = size;
    m->time = time;
    text = size >= 0 ? util_read_text(path) : NULL;
    if (text) scan_tags(text, m->mask);
    else memset(m->mask, 0, 32);
    free(text);
    return m->mask;
}

static bool name_ends_c(const char *s)
{
    size_t n = strlen(s);
    return n >= 2 && s[n - 2] == '.' && (s[n - 1] == 'c' || s[n - 1] == 'C');
}

void input_log_char_tag_scan(const char *dir, const char *pattern, int char_id, StrList *tagged, char hash[65])
{
    bool was = input_log_suspend(true);
    StrList own = {0}, mine = {0};
    const StrList *names;
    const uint8_t **masks = NULL;
    int id = char_id & 0xFF;
    if (run.on) {
        /* in a check run the masks of the folder's files are looked up once, for the 59 characters */
        RunListing *rl = run_listing(dir, pattern);
        if (!rl->masks) {
            rl->masks = util_xcalloc(rl->names.n ? rl->names.n : 1, sizeof *rl->masks);
            for (size_t i = 0; i < rl->names.n; i++) {
                char *path;
                if (!name_ends_c(rl->names.v[i])) continue;
                path = util_path_join(dir, rl->names.v[i]);
                rl->masks[i] = file_tag_mask(path);
                free(path);
            }
        }
        names = &rl->names;
        masks = rl->masks;
    } else {
        listing_count++;
        own = util_list_dir(dir, pattern);
        names = &own;
    }
    for (size_t i = 0; i < names->n; i++) {
        const uint8_t *mask;
        if (masks) {
            mask = masks[i];
            if (!mask) continue;
        } else {
            char *path;
            if (!name_ends_c(names->v[i])) continue;
            path = util_path_join(dir, names->v[i]);
            mask = file_tag_mask(path);
            free(path);
        }
        if (mask[id / 8] & (1u << (id % 8))) strlist_push(&mine, names->v[i]);
    }
    input_log_suspend(was);
    input_log_names_hash(&mine, hash);
    if (tagged) *tagged = mine;
    else strlist_free(&mine);
    strlist_free(&own);
}

/* ---- value entries ---- */

typedef struct {
    char *domain;
    InputLogValueFn fn;
} ValueDomain;
static _Thread_local VEC(ValueDomain) value_domains;

void input_log_value_register(const char *domain, InputLogValueFn fn)
{
    ValueDomain d;
    for (size_t i = 0; i < value_domains.n; i++)
        if (!strcmp(value_domains.v[i].domain, domain)) {
            value_domains.v[i].fn = fn;
            return;
        }
    d.domain = util_xstrdup(domain);
    d.fn = fn;
    VEC_PUSH(&value_domains, d);
}

static bool compute_value(const char *domain, const char *key, char *out, size_t cap)
{
    bool was = input_log_suspend(true), ok = false;
    for (size_t i = 0; i < value_domains.n && !ok; i++)
        if (!strcmp(value_domains.v[i].domain, domain)) ok = value_domains.v[i].fn(key, out, cap);
    input_log_suspend(was);
    return ok;
}

bool input_log_value_compute(const char *domain, const char *key, char *out, size_t cap)
{
    StrBuf sb;
    char *k, *kept;
    SmapVal v;
    bool ok;
    if (!run.on) return compute_value(domain, key, out, cap);
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s", domain, key);
    k = sb_take(&sb);
    if (smap_get(&run.values, k, &v)) {
        kept = v.p;
        ok = kept[0] == '1';
        if (ok) snprintf(out, cap, "%s", kept + 1);
    } else {
        char tmp[256] = "";
        ok = compute_value(domain, key, tmp, sizeof tmp);
        kept = util_xmalloc(2 + strlen(tmp));
        kept[0] = ok ? '1' : '0';
        strcpy(kept + 1, ok ? tmp : "");
        smap_set(&run.values, k, smap_val_p(kept));
        if (ok) snprintf(out, cap, "%s", tmp);
    }
    free(k);
    return ok;
}

static char *value_key(const char *domain, const char *key)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s\n%s", domain, key);
    return sb_take(&sb);
}

void input_log_add_value(InputLog *log, const char *domain, const char *key, const char *value)
{
    char *k = value_key(domain, key);
    ValueEntry e;
    if (smap_get(&log->value_set, k, NULL)) {
        free(k);
        return;
    }
    e.domain = util_xstrdup(domain);
    e.key = util_xstrdup(key);
    e.value = util_xstrdup(value);
    smap_set(&log->value_set, k, smap_val_i(1));
    VEC_PUSH(&log->values, e);
    log->sorted_values = false;
    free(k);
}

void input_log_note_value(const char *domain, const char *key, const char *value)
{
    if (!input_log_active()) return;
    for (int i = 0; i < depth; i++) input_log_add_value(stack[i], domain, key, value);
}

void input_log_merge(InputLog *into, const InputLog *from)
{
    for (size_t i = 0; i < from->files.n; i++) {
        SmapVal v;
        if (smap_get(&from->file_set, from->files.v[i], &v)) add_file(into, from->files.v[i], v.p, false);
    }
    for (size_t i = 0; i < from->dirs.n; i++) add_dir(into, from->dirs.v[i].dir, from->dirs.v[i].pattern, from->dirs.v[i].hash);
    for (size_t i = 0; i < from->tags.n; i++) add_tag(into, from->tags.v[i].dir, from->tags.v[i].pattern, from->tags.v[i].tag, from->tags.v[i].hash);
    for (size_t i = 0; i < from->values.n; i++) input_log_add_value(into, from->values.v[i].domain, from->values.v[i].key, from->values.v[i].value);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static int cmp_dir(const void *a, const void *b)
{
    const DirEntry *x = a, *y = b;
    int c = strcmp(x->dir, y->dir);
    return c ? c : strcmp(x->pattern, y->pattern);
}

size_t input_log_file_count(const InputLog *log)
{
    return log->files.n;
}

const char *input_log_file_at(const InputLog *log, size_t i)
{
    InputLog *l = (InputLog *)log;
    if (!l->sorted_files) {
        if (l->files.n > 1) qsort(l->files.v, l->files.n, sizeof *l->files.v, cmp_str);
        l->sorted_files = true;
    }
    return i < l->files.n ? l->files.v[i] : NULL;
}

size_t input_log_dir_count(const InputLog *log)
{
    return log->dirs.n;
}

void input_log_dir_at(const InputLog *log, size_t i, const char **dir, const char **pattern, const char **hash)
{
    InputLog *l = (InputLog *)log;
    if (!l->sorted_dirs) {
        if (l->dirs.n > 1) qsort(l->dirs.v, l->dirs.n, sizeof *l->dirs.v, cmp_dir);
        l->sorted_dirs = true;
    }
    *dir = l->dirs.v[i].dir;
    *pattern = l->dirs.v[i].pattern;
    *hash = l->dirs.v[i].hash;
}

void input_log_hash_dir(const char *dir, const char *pattern, char hex[65])
{
    if (run.on) {
        RunListing *rl = run_listing(dir, pattern);
        if (!rl->hashed) {
            input_log_names_hash(&rl->names, rl->hash);
            rl->hashed = true;
        }
        memcpy(hex, rl->hash, 65);
    } else {
        bool was = input_log_suspend(true);
        StrList names;
        listing_count++;
        names = util_list_dir(dir, pattern);
        input_log_suspend(was);
        input_log_names_hash(&names, hex);
        strlist_free(&names);
    }
}

void input_log_note_log(const InputLog *from)
{
    if (!input_log_active() || !from) return;
    for (int i = 0; i < depth; i++)
        if (stack[i] != from) input_log_merge(stack[i], from);
}

InputLog *input_log_capture_begin(void)
{
    InputLog *log = input_log_new();
    input_log_push(log);
    return log;
}

void input_log_capture_end(StrMap *table, const char *key, InputLog *log)
{
    SmapVal old;
    input_log_pop();
    if (smap_get(table, key, &old)) input_log_free(old.p);
    smap_set(table, key, smap_val_p(log));
}

void input_log_capture_replay(const StrMap *table, const char *key)
{
    SmapVal v;
    if (input_log_active() && smap_get(table, key, &v)) input_log_note_log(v.p);
}

void input_log_capture_table_free(StrMap *table)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    while (smap_next(table, &it, &k, &v)) input_log_free(v.p);
    smap_free(table);
    smap_init(table);
}

static int cmp_tag(const void *a, const void *b)
{
    const TagEntry *x = a, *y = b;
    int c = strcmp(x->dir, y->dir);
    if (!c) c = strcmp(x->pattern, y->pattern);
    return c ? c : strcmp(x->tag, y->tag);
}

static int cmp_value(const void *a, const void *b)
{
    const ValueEntry *x = a, *y = b;
    int c = strcmp(x->domain, y->domain);
    return c ? c : strcmp(x->key, y->key);
}

size_t input_log_tag_count(const InputLog *log)
{
    return log->tags.n;
}

void input_log_tag_at(const InputLog *log, size_t i, const char **dir, const char **pattern, const char **tag, const char **hash)
{
    InputLog *l = (InputLog *)log;
    if (!l->sorted_tags) {
        if (l->tags.n > 1) qsort(l->tags.v, l->tags.n, sizeof *l->tags.v, cmp_tag);
        l->sorted_tags = true;
    }
    *dir = l->tags.v[i].dir;
    *pattern = l->tags.v[i].pattern;
    *tag = l->tags.v[i].tag;
    *hash = l->tags.v[i].hash;
}

size_t input_log_value_count(const InputLog *log)
{
    return log->values.n;
}

void input_log_value_at(const InputLog *log, size_t i, const char **domain, const char **key, const char **value)
{
    InputLog *l = (InputLog *)log;
    if (!l->sorted_values) {
        if (l->values.n > 1) qsort(l->values.v, l->values.n, sizeof *l->values.v, cmp_value);
        l->sorted_values = true;
    }
    *domain = l->values.v[i].domain;
    *key = l->values.v[i].key;
    *value = l->values.v[i].value;
}
