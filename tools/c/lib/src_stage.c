/* src_stage: see src_stage.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "backup_git.h"
#include "input_log.h"
#include "pyfloat.h"
#include "sha256.h"
#include "shot_props.h"
#include "span.h"
#include "src_stage.h"

const char *const src_stage_kinds[SRC_STAGE_N_KINDS] = {"assist", "unison", "counter", "offset", "type",
                                                        "timer",  "prop",   "nml",     "shot"};

static bool fail_os(SrcPatchErr *err, const char *what, const char *path)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "cannot %s %s", what, path);
    err->type = "OSError";
    err->msg = sb_take(&sb);
    return false;
}

static void clear_err(SrcPatchErr *err)
{
    err->type = NULL;
    err->msg = NULL;
}

/* ---- SrcOp ---- */

char *src_stage_shot_key(const char *stem, const char *func, int axis, int64_t ordinal)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s:%s:%c:%lld", stem, func, axis ? 'y' : 'x', (long long)ordinal);
    return sb_take(&sb);
}

bool src_stage_shot_key_parse(const char *key, char **stem, char **func, int *axis, int64_t *ordinal)
{
    const char *a = key ? strchr(key, ':') : NULL, *b = a ? strchr(a + 1, ':') : NULL;
    if (!a || !b || a == key || b == a + 1 || (b[1] != 'x' && b[1] != 'y') || b[2] != ':') return false;
    char *end;
    long long n = strtoll(b + 3, &end, 10);
    if (end == b + 3 || *end || n < 0) return false;
    *stem = util_xstrndup(key, (size_t)(a - key));
    *func = util_xstrndup(a + 1, (size_t)(b - a - 1));
    *axis = b[1] == 'y';
    *ordinal = n;
    return true;
}

char *src_stage_op_describe(const SrcOp *op)
{
    StrBuf sb;
    sb_init(&sb);
    char *stem, *func;
    int axis;
    int64_t ordinal;
    if (!strcmp(op->kind, "shot") && src_stage_shot_key_parse(op->key, &stem, &func, &axis, &ordinal)) {
        /* "shot speed x of shl05_01.c (shl05_01_move) 4 to 7" */
        sb_printf(&sb, "shot speed %c of %s.c (%s) ", axis ? 'y' : 'x', stem, func);
        if (op->has_old) sb_printf(&sb, "%g to ", op->old);
        sb_printf(&sb, "%g", op->value.is_float ? op->value.f : (double)op->value.i);
        free(stem);
        free(func);
        return sb_take(&sb);
    }
    sb_printf(&sb, "%s %s", op->kind, op->key);
    if (op->macro) sb_printf(&sb, " macro=%s", op->macro);
    if (op->level.set) sb_printf(&sb, " level=%lld", (long long)op->level.v);
    if (op->entry.set) sb_printf(&sb, " entry=%lld", (long long)op->entry.v);
    if (op->has_value) {
        if (op->value.is_float) {
            char *r = pyfloat_repr(op->value.f);
            sb_printf(&sb, " value=%s", r);
            free(r);
        } else {
            sb_printf(&sb, " value=%lld", (long long)op->value.i);
        }
    }
    if ((!strcmp(op->kind, "assist") || !strcmp(op->kind, "unison")) && !op->twin) sb_puts(&sb, " twin=False");
    if (op->has_rules) sb_printf(&sb, " %zu rule(s)", op->n_rules);
    return sb_take(&sb);
}

static int64_t int_value(const SrcOp *op)
{
    if (op->value.is_float) util_die("src_stage: a %s op takes an int value", op->kind);
    return op->value.i;
}

bool src_stage_run_op(const char *root, int64_t char_id, const SrcOp *op, StrList *written, SrcPatchErr *err)
{
    const char *k = op->kind;
    SrcPatchSlot slot = SRC_PATCH_SLOT_NAME(op->key);
    clear_err(err);
    if (!strcmp(k, "restore-file")) {
        /* Internal undo rebase operation. Its before-image hash prevents
         * overwriting edits made outside the editor since the last Save. */
        StrList paths = src_stage_files_at(root, char_id);
        bool allowed = false;
        for (size_t i = 0; i < paths.n; i++)
            if (!strcmp(paths.v[i], op->key)) allowed = true;
        strlist_free(&paths);
        strlist_free(written);
        if (!allowed || !op->macro || strlen(op->macro) < 65 || op->macro[64] != '\n')
            return src_patch_fail(err, "Invalid source undo image");
        char *path = backup_git_path_join(root, op->key);
        size_t n = 0;
        unsigned char *old = util_read_bytes(path, &n);
        char hash[65] = {0};
        if (old) sha256_hex_of(old, n, hash);
        const char *desired = op->macro + 65;
        size_t desired_n = strlen(desired);
        bool equal = old && n == desired_n && !memcmp(old, desired, n);
        bool matches = old && !strncmp(hash, op->macro, 64);
        free(old);
        if (!matches) {
            bool ok = src_patch_fail(err, "Source changed since the saved baseline: %s", path);
            free(path);
            return ok;
        }
        if (!equal) {
            if (!util_write_bytes(path, desired, desired_n)) {
                bool ok = fail_os(err, "write", path);
                free(path);
                return ok;
            }
            strlist_push(written, path);
        }
        free(path);
        return true;
    }
    if (!strcmp(k, "assist"))
        return src_patch_set_assist(root, char_id, slot, op->macro, op->level, op->twin, written, err);
    if (!strcmp(k, "unison"))
        return src_patch_set_unison(root, char_id, slot, op->macro, op->level, op->entry, op->twin, written, err);
    if (!strcmp(k, "counter")) return src_patch_set_counter(root, char_id, slot, op->macro, op->level, written, err);
    if (!strcmp(k, "offset") && op->has_value)
        return src_patch_set_entry_offset(root, char_id, slot, int_value(op), written, err);
    if (!strcmp(k, "type") && op->has_value)
        return src_patch_set_assist_type(root, char_id, slot, int_value(op), written, err);
    if (!strcmp(k, "timer") && op->has_value) {
        FdTimers t = {0};
        FdTimerDuration *td = NULL;
        bool ok;
        int64_t frames = int_value(op);
        frame_data_editor_timer_durations(root, char_id, &t); /* the installs and the editor's own countdowns */
        for (size_t i = 0; i < t.n && !td; i++)
            if (!strcmp(t.v[i].macro, op->key)) td = &t.v[i];
        if (!td) {
            frame_data_timers_free(&t);
            strlist_free(written);
            return src_patch_fail(err, "%s has no timer in the source any more; read the timers again", op->key);
        }
        ok = src_patch_set_timer_frames(root, td, frames, written, err);
        frame_data_timers_free(&t);
        return ok;
    }
    if (!strcmp(k, "prop") && op->has_value)
        return char_props_apply_change(root, char_id, op->key, op->value, written, err);
    if (!strcmp(k, "nml") && op->has_rules)
        return nml_cancels_apply_change(root, char_id, op->rules, op->n_rules, written, err);
    char *stem, *func;
    int axis;
    int64_t ordinal;
    if (!strcmp(k, "shot") && op->has_value && op->has_old && src_stage_shot_key_parse(op->key, &stem, &func, &axis, &ordinal)) {
        double v = op->value.is_float ? op->value.f : (double)op->value.i;
        bool ok = shot_props_set_speed(root, stem, func, axis, ordinal, op->old, v, written, err);
        free(stem);
        free(func);
        return ok;
    }
    {
        char *d = src_stage_op_describe(op);
        strlist_free(written);
        src_patch_fail(err, "cannot apply %s: not a known change", d);
        free(d);
        return false;
    }
}

static void push_unique(StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return;
    strlist_push(l, s);
}

StrList src_stage_stage_files(int64_t char_id)
{
    StrList rel = {0}, timers = {0}, cpf = char_props_files_for(char_id), nml = nml_cancels_files_for();
    char buf[64];
    snprintf(buf, sizeof buf, "src/s_pl%02llx.c", (long long)char_id);
    push_unique(&rel, buf);
    push_unique(&rel, "src/chrdef.c");
    push_unique(&rel, "src/sel_light.c");
    push_unique(&rel, "src/sel_label.c");
    snprintf(buf, sizeof buf, "include/pl%02llx_def.h", (long long)char_id);
    push_unique(&rel, buf);
    frame_data_timer_source_files(char_id, &timers);
    for (size_t i = 0; i < timers.n; i++) {
        StrBuf sb;
        char *s;
        sb_init(&sb);
        sb_printf(&sb, "src/%s", timers.v[i]);
        s = sb_take(&sb);
        push_unique(&rel, s);
        free(s);
    }
    for (size_t i = 0; i < cpf.n; i++) push_unique(&rel, cpf.v[i]);
    for (size_t i = 0; i < nml.n; i++) push_unique(&rel, nml.v[i]);
    strlist_free(&timers);
    strlist_free(&cpf);
    strlist_free(&nml);
    return rel;
}

StrList src_stage_files_at(const char *root, int64_t char_id)
{
    StrList rel = src_stage_stage_files(char_id), shots = shot_props_files_for(root, char_id);
    for (size_t i = 0; i < shots.n; i++) push_unique(&rel, shots.v[i]);
    strlist_free(&shots);
    return rel;
}

/* ---- the mirror folders ---- */

/* The name of the mirrors and the trash of this code. The guard (below) is what tells a live one; a folder of a build that has no
 * guard keeps the old prefix, "mvc2_src_pl", which the sweep never touches. */
#define MIRROR_PREFIX "mvc2_src_g_"

static char *temp_dir;

/* A live mirror: its folder and its guard, a handle on the folder opened without FILE_SHARE_DELETE, so that no other process can
 * rename or remove the folder while this one owns it (the sweep claims a folder by renaming it, which a guarded folder refuses).
 * The system closes the guard when the process ends, however it ends, and the folder is then an orphan the next sweep removes. */
typedef struct {
    char *path;
    HANDLE guard;
} Mirror;
static VEC(Mirror) mirrors; /* _MIRRORS: mirror folders still on disk */
static bool atexit_set;

void src_stage_set_temp_dir(const char *dir)
{
    free(temp_dir);
    temp_dir = dir ? util_xstrdup(dir) : NULL;
}

static void rm_tree(const char *dir)
{
    char pat[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            char sub[MAX_PATH * 2];
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
                /* a junction or a link is removed itself; what it points at is not ours */
                SetFileAttributesA(sub, fd.dwFileAttributes & ~(DWORD)FILE_ATTRIBUTE_READONLY);
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) RemoveDirectoryA(sub);
                else DeleteFileA(sub);
            } else if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                rm_tree(sub);
            } else if (!DeleteFileA(sub) && (fd.dwFileAttributes & FILE_ATTRIBUTE_READONLY)) {
                /* the attributes are tried only when the removal fails: they belong to the file, not the name, and a mirror's
                 * linked header shares them with the repository's */
                SetFileAttributesA(sub, fd.dwFileAttributes & ~(DWORD)FILE_ATTRIBUTE_READONLY);
                DeleteFileA(sub);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* ---- removal off the caller's thread ----
 * A mirror that is dropped is renamed to a trash name in its own parent (one call, no walk of the folder) and a worker thread
 * removes the trash, so closing a stage costs the caller about a millisecond where the removal took 13 to 26 ms, and a Save, a
 * Measure or the exit that drops every kept mirror does not wait for it. A folder the worker did not finish (the process ended
 * first) is trash the next sweep removes. */

static CRITICAL_SECTION trash_lock;
static VEC(char *) trash_q;
static size_t trash_pending; /* queued and being removed */
static HANDLE trash_event;
static bool trash_ready;
static LONG trash_serial;

static DWORD WINAPI trash_worker(LPVOID arg)
{
    (void)arg;
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); /* low CPU and I/O priority: the editor stays ahead */
    for (;;) {
        char *p = NULL;
        EnterCriticalSection(&trash_lock);
        if (trash_q.n) {
            p = trash_q.v[0];
            memmove(&trash_q.v[0], &trash_q.v[1], (trash_q.n - 1) * sizeof trash_q.v[0]);
            trash_q.n--;
        }
        LeaveCriticalSection(&trash_lock);
        if (!p) {
            WaitForSingleObject(trash_event, INFINITE);
            continue;
        }
        rm_tree(p);
        free(p);
        EnterCriticalSection(&trash_lock);
        trash_pending--;
        LeaveCriticalSection(&trash_lock);
    }
    return 0;
}

static void trash_init(void)
{
    HANDLE th;
    if (trash_ready) return;
    InitializeCriticalSection(&trash_lock);
    trash_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    th = trash_event ? CreateThread(NULL, 0, trash_worker, NULL, 0, NULL) : NULL;
    if (th) {
        CloseHandle(th);
        trash_ready = true;
    }
}

static void trash_push(const char *path)
{
    char *p = util_xstrdup(path);
    if (!trash_ready) { /* no worker: remove here */
        rm_tree(p);
        free(p);
        return;
    }
    EnterCriticalSection(&trash_lock);
    VEC_PUSH(&trash_q, p);
    trash_pending++;
    LeaveCriticalSection(&trash_lock);
    SetEvent(trash_event);
}

bool src_stage_trash_wait(unsigned ms)
{
    ULONGLONG end = GetTickCount64() + ms;
    for (;;) {
        size_t n;
        if (!trash_ready) return true;
        EnterCriticalSection(&trash_lock);
        n = trash_pending;
        LeaveCriticalSection(&trash_lock);
        if (!n) return true;
        if (GetTickCount64() >= end) return false;
        Sleep(2);
    }
}

/* A new name for a folder that is renamed away, in the folder's own parent: the guard-aware prefix, the process, the tick and a
 * serial, so that a reused process id, or a rename that failed once (a scanner holding a file), does not meet an old name */
static char *trash_path(const char *dir)
{
    char name[96];
    snprintf(name, sizeof name, "%strash_%08lx%08lx%08lx", MIRROR_PREFIX, (unsigned long)GetCurrentProcessId(),
             (unsigned long)GetTickCount64(), (unsigned long)InterlockedIncrement(&trash_serial));
    return backup_git_path_join(dir, name);
}

/* Rename path away (its guard is closed) and give the trash to the worker; a rename that fails leaves the removal to the worker
 * under the old name. */
static void discard_folder(const char *path)
{
    char *parent = util_xstrdup(path), *s = strrchr(parent, '\\'), *to;
    if (s) *s = 0;
    if (s && s == parent + 2 && parent[1] == ':') { /* a drive root keeps its backslash: "C:" alone is the drive's current folder */
        parent = util_xrealloc(parent, strlen(parent) + 2);
        strcat(parent, "\\");
    }
    to = trash_path(parent);
    trash_push(MoveFileExA(path, to, 0) ? to : path);
    free(to);
    free(parent);
}

static void forget_mirror(const char *m)
{
    for (size_t i = 0; i < mirrors.n; i++)
        if (!strcmp(mirrors.v[i].path, m)) {
            if (mirrors.v[i].guard != INVALID_HANDLE_VALUE) CloseHandle(mirrors.v[i].guard);
            free(mirrors.v[i].path);
            memmove(&mirrors.v[i], &mirrors.v[i + 1], (mirrors.n - i - 1) * sizeof mirrors.v[0]);
            mirrors.n--;
            return;
        }
}

/* _remove_mirrors: the folders still owned go to the worker and the exit waits until its queue is empty (the window is gone by
 * then); a hang guard of 10 s ends the wait, and what is left is trash for the next sweep. */
static void remove_mirrors(void)
{
    for (size_t i = 0; i < mirrors.n; i++) {
        if (mirrors.v[i].guard != INVALID_HANDLE_VALUE) CloseHandle(mirrors.v[i].guard);
        discard_folder(mirrors.v[i].path);
        free(mirrors.v[i].path);
    }
    VEC_FREE(&mirrors);
    span_begin("src_stage.exit_trash_wait");
    src_stage_trash_wait(10000);
    span_end();
}

/* ---- the sweep of orphans ---- */

static bool folder_older_than(const WIN32_FIND_DATAA *fd, ULONGLONG min_age_ms)
{
    FILETIME now;
    ULARGE_INTEGER a, b;
    GetSystemTimeAsFileTime(&now);
    a.LowPart = now.dwLowDateTime;
    a.HighPart = now.dwHighDateTime;
    b.LowPart = fd->ftCreationTime.dwLowDateTime;
    b.HighPart = fd->ftCreationTime.dwHighDateTime;
    return a.QuadPart >= b.QuadPart && (a.QuadPart - b.QuadPart) / 10000 >= min_age_ms;
}

/* The folders of dir matching pattern that are directories (not links), older than min_age_ms, claimed by a rename and removed */
static size_t sweep_pattern(const char *dir, const char *pattern, ULONGLONG min_age_ms)
{
    char pat[MAX_PATH * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    StrList found = {0};
    size_t removed = 0;
    snprintf(pat, sizeof pat, "%s\\%s", dir, pattern);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) &&
            folder_older_than(&fd, min_age_ms))
            strlist_push(&found, fd.cFileName);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    for (size_t i = 0; i < found.n; i++) {
        char *path = backup_git_path_join(dir, found.v[i]), *claim = trash_path(dir);
        /* the claim: a folder some process still guards cannot be renamed, so a live editor's mirror is never touched */
        if (MoveFileExA(path, claim, 0)) {
            rm_tree(claim);
            removed++;
        }
        free(path);
        free(claim);
    }
    strlist_free(&found);
    return removed;
}

size_t src_stage_sweep(const char *dir, unsigned min_age_ms)
{
    /* Only the folders of this code (mirrors and trash, named MIRROR_PREFIX, which a live process guards with a handle) are
     * swept. The unguarded mvc2_src_pl* folders of older builds and of the retired Python editor are never touched: their
     * owner holds no handle and writes no lock, so nothing proves it is gone, and an age by the wall clock cannot, because a
     * clock that jumps forward makes a live editor's unsaved mirror look as old as any limit. */
    return sweep_pattern(dir, MIRROR_PREFIX "*", min_age_ms);
}

static DWORD WINAPI sweep_thread(LPVOID arg)
{
    char *dir = arg;
    SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN); /* low CPU and I/O priority: the editor stays ahead */
    src_stage_sweep(dir, 60000);
    free(dir);
    return 0;
}

void src_stage_sweep_start(void)
{
    char base[MAX_PATH + 1];
    DWORD n = GetTempPathA(sizeof base, base);
    HANDLE th;
    if (n == 0 || n > sizeof base) return;
    if (n > 3 && (base[n - 1] == '\\' || base[n - 1] == '/')) base[n - 1] = 0; /* a drive root ("C:\") keeps its backslash */
    th = CreateThread(NULL, 0, sweep_thread, util_xstrdup(base), 0, NULL);
    if (th) CloseHandle(th);
}

/* tempfile.mkdtemp(prefix=prefix): a new folder, NULL when none could be made */
static char *make_temp(const char *prefix)
{
    static const char chars[] = "abcdefghijklmnopqrstuvwxyz0123456789_";
    static unsigned long long seed;
    char base[MAX_PATH + 1];
    const char *dir = temp_dir;
    if (!dir) {
        DWORD n = GetTempPathA(sizeof base, base);
        if (n == 0 || n > sizeof base) return NULL;
        if (n > 3 && (base[n - 1] == '\\' || base[n - 1] == '/')) base[n - 1] = 0;
        dir = base;
    }
    if (!seed) seed = (unsigned long long)GetTickCount64() * 6364136223846793005ULL ^ GetCurrentProcessId();
    for (int tries = 0; tries < 10000; tries++) {
        char name[64], *path;
        size_t p = (size_t)snprintf(name, sizeof name, "%s", prefix);
        for (int i = 0; i < 8; i++) {
            seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
            name[p++] = chars[(seed >> 33) % (sizeof chars - 1)];
        }
        name[p] = 0;
        path = backup_git_path_join(dir, name);
        if (CreateDirectoryA(path, NULL)) return path;
        free(path);
        if (GetLastError() != ERROR_ALREADY_EXISTS) return NULL;
    }
    return NULL;
}

static char *parent_of(const char *path)
{
    char *d = util_xstrdup(path), *s = strrchr(d, '\\');
    if (s) *s = 0;
    return d;
}

static size_t files_copied;

size_t src_stage_files_copied(void)
{
    return files_copied;
}

/* size and last write time of a file, size -1 when there is none */
static void file_stamp(const char *path, int64_t *size, uint64_t *mtime)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        *size = -1;
        *mtime = 0;
        return;
    }
    *size = (int64_t)(((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow);
    *mtime = ((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
}

/* The write time of path set to now (a failure leaves the time the copy has; the stamp records what the file shows) */
static void touch_now(const char *path)
{
    HANDLE h = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                           0, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        FILETIME ft;
        GetSystemTimeAsFileTime(&ft);
        SetFileTime(h, NULL, NULL, &ft);
        CloseHandle(h);
    }
}

/* dst made a hard link to src, for a file no writer changes in a mirror: false (nothing made) when src is not a plain file or
 * the system refuses; *again false when no link can be made between the two folders at all (another volume, a filesystem
 * without links), so the open stops asking */
static bool link_file(const char *src, const char *dst, DWORD attr, bool *again)
{
    const DWORD not_plain = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM |
                            FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_ENCRYPTED | FILE_ATTRIBUTE_DIRECTORY;
    DWORD e;
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & not_plain)) return false;
    if (CreateHardLinkA(dst, src, NULL)) return true;
    e = GetLastError();
    if (e == ERROR_NOT_SAME_DEVICE || e == ERROR_NOT_SUPPORTED || e == ERROR_INVALID_FUNCTION) *again = false;
    return false;
}

/* _copy_files. The mirror also gets every character's include/plXX_def.h (0x00..0x3a) that is not in the list: the C
 * move names of frame_data read them under the root they are given, where the Python reads the real tree's. Those extra
 * headers are only read: they are hard links to the root's files where the system allows it (link_file), which costs no
 * copy of their bytes; the stage files the writers change, and that Save and Test in Game copy onto, are always copies. */
static bool copy_files(SrcStage *st, SrcPatchErr *err)
{
    span_begin("stage.list");
    StrList rel = src_stage_files_at(st->repo_root, st->char_id);
    const size_t n_stage = rel.n; /* rel.v[n_stage..] are the extra headers */
    bool ok = true, try_link = true;
    size_t n_files = 0, n_bytes = 0, n_links = 0;
    char *last_dir = NULL;
    for (int ch = 0; ch < 0x3B; ch++) {
        char hdr[32];
        snprintf(hdr, sizeof hdr, "include/pl%02x_def.h", ch);
        push_unique(&rel, hdr);
    }
    span_end();
    span_begin("stage.copy");
    for (size_t i = 0; i < rel.n && ok; i++) {
        char *src = backup_git_path_join(st->repo_root, rel.v[i]), *dst = backup_git_path_join(st->mirror, rel.v[i]);
        SrcStageStamp stamp = {util_xstrdup(rel.v[i]), 0, 0, 0, false};
        size_t si = st->stamps.n;
        file_stamp(src, &stamp.size, &stamp.mtime); /* before the read: a change after it shows at the next reuse */
        VEC_PUSH(&st->stamps, stamp);
        if (util_file_exists(src)) { /* (notes the read in the input log) */
            char *dir = parent_of(dst);
            if (!last_dir || strcmp(dir, last_dir)) {
                if (!util_mkdirs(dir)) ok = fail_os(err, "copy", src);
                free(last_dir);
                last_dir = util_xstrdup(dir);
            }
            /* the kernel's copy; the copy is a plain file (a writer opens it, and the copy of a hidden or system file is no use) */
            const DWORD plain = FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
            DWORD attr = GetFileAttributesA(src);
            if (ok && i >= n_stage && try_link && link_file(src, dst, attr, &try_link)) {
                int64_t dsize;
                n_files++, n_links++, files_copied++;
                /* never touched: a link shares its write time with the source. The stamp keeps the time the link shows (the
                 * source's), which src_stage_reuse compares; an edit in place to the source changes both, and its mtime too. */
                st->stamps.v[si].linked = true;
                file_stamp(dst, &dsize, &st->stamps.v[si].copy_time);
            } else if (ok && (!CopyFileA(src, dst, FALSE) || ((attr & plain) && !SetFileAttributesA(dst, attr & ~plain))))
                ok = fail_os(err, "copy", src);
            else if (ok) {
                int64_t dsize;
                n_files++, n_bytes += stamp.size > 0 ? (size_t)stamp.size : 0, files_copied++;
                /* the copy's write time is now, not the source's (a cleaner of old temp files must not take a live mirror), and the
                 * stamp keeps the time the copy has, which src_stage_reuse compares with the mirror's file */
                touch_now(dst);
                file_stamp(dst, &dsize, &st->stamps.v[si].copy_time);
            }
            free(dir);
        }
        free(src);
        free(dst);
    }
    strlist_free(&rel);
    free(last_dir);
    span_end();
    {
        char note[96];
        snprintf(note, sizeof note, "stage.copy.files=%zu.bytes=%zu.links=%zu", n_files, n_bytes, n_links);
        span_note(note, 0);
    }
    frame_data_clear_source_caches();
    return ok;
}

static HANDLE open_guard(const char *folder)
{
    return CreateFileA(folder, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                       FILE_FLAG_BACKUP_SEMANTICS, NULL);
}

bool src_stage_open(SrcStage *st, const char *repo_root, int64_t char_id, SrcPatchErr *err)
{
    char prefix[32];
    memset(st, 0, sizeof *st);
    clear_err(err);
    st->repo_root = util_xstrdup(repo_root);
    st->char_id = char_id;
    snprintf(prefix, sizeof prefix, MIRROR_PREFIX "pl%02llx_", (long long)char_id);
    span_begin("stage.mkdir");
    st->mirror = make_temp(prefix);
    span_end();
    if (!st->mirror) {
        fail_os(err, "create", temp_dir ? temp_dir : "a folder in the temporary folder");
        free(st->repo_root);
        st->repo_root = NULL;
        return false;
    }
    if (!atexit_set) {
        trash_init();
        atexit(remove_mirrors);
        atexit_set = true;
    }
    {
        /* the guard: without it a sweep of another editor could take the folder (a failed open is tried once more, then fails) */
        HANDLE g = open_guard(st->mirror);
        if (g == INVALID_HANDLE_VALUE) {
            Sleep(20);
            g = open_guard(st->mirror);
        }
        if (g == INVALID_HANDLE_VALUE) {
            fail_os(err, "lock", st->mirror);
            RemoveDirectoryA(st->mirror);
            free(st->mirror);
            st->mirror = NULL;
            free(st->repo_root);
            st->repo_root = NULL;
            return false;
        }
        Mirror m = {util_xstrdup(st->mirror), g};
        VEC_PUSH(&mirrors, m);
    }
    if (!copy_files(st, err)) {
        src_stage_close(st);
        return false;
    }
    return true;
}

/* ---- staged ops ---- */

static SrcStageOp op_copy(const SrcOp *op)
{
    SrcStageOp o;
    o.kind = util_xstrdup(op->kind);
    o.key = util_xstrdup(op->key);
    o.macro = op->macro ? util_xstrdup(op->macro) : NULL;
    o.rules = NULL;
    if (op->has_rules && op->n_rules) {
        o.rules = calloc(op->n_rules, sizeof *o.rules);
        if (!o.rules) util_die("out of memory");
        for (size_t i = 0; i < op->n_rules; i++) {
            o.rules[i] = op->rules[i];
            o.rules[i].comment = op->rules[i].comment ? util_xstrdup(op->rules[i].comment) : NULL;
        }
    }
    o.op = *op;
    o.op.kind = o.kind;
    o.op.key = o.key;
    o.op.macro = o.macro;
    o.op.rules = o.rules;
    return o;
}

static void op_free(SrcStageOp *o)
{
    if (o->rules)
        for (size_t i = 0; i < o->op.n_rules; i++) free(o->rules[i].comment);
    free(o->rules);
    free(o->kind);
    free(o->key);
    free(o->macro);
}

void src_stage_ops_free(SrcStageOpVec *ops)
{
    for (size_t i = 0; i < ops->n; i++) op_free(&ops->v[i]);
    VEC_FREE(ops);
}

SrcStageOpVec src_stage_ops_copy(const SrcStageOp *ops, size_t n)
{
    SrcStageOpVec out = {0};
    if (!n) return out;
    out.v = util_xcalloc(n, sizeof *out.v);
    out.n = out.cap = n;
    for (size_t i = 0; i < n; i++) out.v[i] = op_copy(&ops[i].op);
    return out;
}

static bool opt_str_eq(const char *a, const char *b)
{
    if (a == b) return true;
    if (!a || !b) return false;
    return !strcmp(a, b);
}

static bool op_equal(const SrcOp *a, const SrcOp *b)
{
    if (!opt_str_eq(a->kind, b->kind) || !opt_str_eq(a->key, b->key) || !opt_str_eq(a->macro, b->macro)) return false;
    if (a->level.set != b->level.set || (a->level.set && a->level.v != b->level.v)) return false;
    if (a->entry.set != b->entry.set || (a->entry.set && a->entry.v != b->entry.v)) return false;
    if (a->has_value != b->has_value) return false;
    if (a->has_value) {
        if (a->value.is_float != b->value.is_float) return false;
        if (a->value.is_float ? a->value.f != b->value.f : a->value.i != b->value.i) return false;
    }
    if (a->has_old != b->has_old || (a->has_old && a->old != b->old)) return false;
    if (a->twin != b->twin || a->has_rules != b->has_rules) return false;
    if (a->n_rules != b->n_rules) return false;
    for (size_t i = 0; i < a->n_rules; i++) {
        const NmlRule *ra = &a->rules[i], *rb = &b->rules[i];
        if (ra->src != rb->src || ra->tgt != rb->tgt || ra->dirs != rb->dirs) return false;
        if (!opt_str_eq(ra->comment, rb->comment)) return false;
    }
    return true;
}

bool src_stage_ops_equal(const SrcStageOp *a, size_t na, const SrcStageOp *b, size_t nb)
{
    if (na != nb) return false;
    for (size_t i = 0; i < na; i++)
        if (!op_equal(&a[i].op, &b[i].op)) return false;
    return true;
}

void src_stage_close(SrcStage *st)
{
    char *mirror = st->mirror;
    st->mirror = NULL;
    if (mirror) {
        char_props_forget_root(mirror);
        forget_mirror(mirror); /* closes the guard: a guarded folder cannot be renamed */
        span_begin("stage.discard");
        discard_folder(mirror);
        span_end();
    }
    frame_data_clear_source_caches();
    if (mirror) {
        /* after the readers' caches are gone: the first-read states of the retired folder's files (each open makes a new folder, so
         * they would pile up at every reload); a parked mirror (src_stage_park) keeps them, it is read again */
        input_log_forget_prefix(mirror);
        free(mirror);
    }
    src_stage_ops_free(&st->ops);
    strlist_free(&st->touched);
    for (size_t i = 0; i < st->stamps.n; i++) free(st->stamps.v[i].rel);
    VEC_FREE(&st->stamps);
    free(st->repo_root);
    st->repo_root = NULL;
}

void src_stage_park(SrcStage *st)
{
    if (st->mirror) char_props_forget_root(st->mirror);
    frame_data_clear_source_caches();
}

bool src_stage_reuse(SrcStage *st)
{
    if (!st->mirror || !st->repo_root || st->ops.n || st->touched.n || !st->stamps.n) return false;
    for (size_t i = 0; i < st->stamps.n; i++) {
        const SrcStageStamp *s = &st->stamps.v[i];
        char *src = backup_git_path_join(st->repo_root, s->rel), *dst = backup_git_path_join(st->mirror, s->rel);
        int64_t size, dsize;
        uint64_t mtime, dtime;
        file_stamp(src, &size, &mtime);
        file_stamp(dst, &dsize, &dtime);
        free(src);
        free(dst);
        /* a mirror file is there iff its source is, of the same size, and (the copy has the write time the stamp recorded) not written since */
        if (size != s->size || mtime != s->mtime || dsize != s->size || dtime != s->copy_time) return false;
    }
    src_stage_park(st);
    return true;
}

/* Path(p).resolve().relative_to(mirror.resolve()).as_posix() */
static char *relative_to_mirror(const char *mirror, const char *p)
{
    size_t n = strlen(mirror);
    char *r;
    if (strncmp(p, mirror, n) || (p[n] != '\\' && p[n] != '/'))
        util_die("ValueError: %s is not in the subpath of %s", p, mirror);
    r = util_xstrdup(p + n + 1);
    for (char *c = r; *c; c++)
        if (*c == '\\') *c = '/';
    return r;
}

bool src_stage_apply(SrcStage *st, const SrcOp *op, StrList *written, SrcPatchErr *err)
{
    if (!src_stage_run_op(st->mirror, st->char_id, op, written, err)) return false;
    for (size_t i = 0; i < written->n; i++) {
        char *rel = relative_to_mirror(st->mirror, written->v[i]);
        push_unique(&st->touched, rel);
        free(rel);
    }
    if (written->n) {
        SrcStageOp o = op_copy(op);
        VEC_PUSH(&st->ops, o);
    }
    return true;
}

bool src_stage_reset(SrcStage *st, const SrcOp *ops, size_t n, SrcPatchErr *err)
{
    SrcStage next;
    StrList w = {0};
    clear_err(err);
    bool ok = src_stage_open(&next, st->repo_root, st->char_id, err);
    for (size_t i = 0; i < n && ok; i++) {
        strlist_free(&w);
        ok = src_stage_apply(&next, &ops[i], &w, err);
    }
    strlist_free(&w);
    if (ok) {
        src_stage_close(st);
        *st = next;
    } else if (next.repo_root) {
        src_stage_close(&next);
    }
    return ok;
}

/* ---- what the panel shows ---- */

void src_stage_assists(const SrcStage *st, FdAssists *out)
{
    frame_data_parse_assist_details(st->mirror, st->char_id, out);
}

void src_stage_timers(const SrcStage *st, FdTimers *out)
{
    frame_data_extract_timer_durations(st->mirror, st->char_id, out);
}

void src_stage_unison_entries(const SrcStage *st, FdPersonalSites *out)
{
    frame_data_unison_entries(st->mirror, st->char_id, out);
}

bool src_stage_properties(const SrcStage *st, CharProps *out, SrcPatchErr *err)
{
    return char_props_read_character(st->mirror, st->char_id, out, err);
}

void src_stage_type_names(const SrcStage *st, StrList *out)
{
    frame_data_assist_type_names(st->mirror, out);
}

/* ---- Save ---- */

static int str_cmp(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

StrList src_stage_backup_files(const SrcStage *st)
{
    StrList sorted = {0}, out = {0};
    for (size_t i = 0; i < st->touched.n; i++) strlist_push(&sorted, st->touched.v[i]);
    if (sorted.n > 1) qsort(sorted.v, sorted.n, sizeof sorted.v[0], str_cmp);
    for (size_t i = 0; i < sorted.n; i++) {
        char *p = backup_git_path_join(st->repo_root, sorted.v[i]);
        strlist_push(&out, p);
        free(p);
    }
    strlist_free(&sorted);
    return out;
}

bool src_stage_preflight(const SrcStage *st, SrcPatchErr *err)
{
    SrcStage check;
    StrList w = {0};
    bool ok = src_stage_open(&check, st->repo_root, st->char_id, err);
    for (size_t i = 0; i < st->ops.n && ok; i++)
        ok = src_stage_run_op(check.mirror, st->char_id, &st->ops.v[i].op, &w, err);
    if (check.repo_root) src_stage_close(&check);
    strlist_free(&w);
    return ok;
}

bool src_stage_commit(const SrcStage *st, StrList *written, SrcPatchErr *err)
{
    StrList w = {0};
    bool ok = true;
    strlist_free(written);
    clear_err(err);
    for (size_t i = 0; i < st->ops.n && ok; i++) {
        ok = src_stage_run_op(st->repo_root, st->char_id, &st->ops.v[i].op, &w, err);
        for (size_t k = 0; ok && k < w.n; k++) push_unique(written, w.v[k]);
    }
    strlist_free(&w);
    return ok;
}
