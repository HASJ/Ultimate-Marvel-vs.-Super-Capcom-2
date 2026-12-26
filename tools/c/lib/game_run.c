/* game_run: see game_run.h. */
#include "game_run.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include <winioctl.h>

#include "build_inputs.h"
#include "game_data.h"
#include "netplay_test.h"
#include "proc.h"
#include "sha256.h"
#include "test_files.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))
#define PATCH_DLL "dc_game.dll"

static const char CONFIG[] = "mode = dc\nlog = on\n";

/* ---- links and copies ---- */

/* A junction at link to the folder target, both full paths. */
static bool make_link(const char *link, const char *target)
{
    typedef struct {
        DWORD tag;
        WORD length, reserved, sub_at, sub_len, print_at, print_len;
        WCHAR text[1];
    } Mount;
    wchar_t *at = test_files_wide(link), full[32768], *part;
    char *native = test_files_native(target);
    wchar_t *to = test_files_wide(native);
    DWORD n = GetFullPathNameW(to, N(full), full, &part), got = 0;
    HANDLE h = INVALID_HANDLE_VALUE;
    bool made, ok = false;
    free(native);
    free(to);
    made = n > 3 && n < 8000 && full[1] == L':' && CreateDirectoryW(at, NULL);
    if (made)
        h = CreateFileW(at, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        size_t head = offsetof(Mount, text), sub = n + 4, text = (sub + 1 + n + 1) * sizeof(WCHAR);
        Mount *m = util_xcalloc(1, head + text);
        m->tag = IO_REPARSE_TAG_MOUNT_POINT;
        m->length = (WORD)(head - offsetof(Mount, sub_at) + text);
        m->sub_len = (WORD)(sub * sizeof(WCHAR));
        m->print_at = (WORD)((sub + 1) * sizeof(WCHAR));
        m->print_len = (WORD)(n * sizeof(WCHAR));
        memcpy(m->text, L"\\??\\", 4 * sizeof(WCHAR));
        memcpy(m->text + 4, full, n * sizeof(WCHAR));
        memcpy(m->text + sub + 1, full, n * sizeof(WCHAR));
        ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, m, (DWORD)(head + text), NULL, 0, &got, NULL) != 0;
        free(m);
        CloseHandle(h);
    }
    if (made && !ok) RemoveDirectoryW(at);
    free(at);
    return ok;
}

static bool copy_file(const char *from, const char *to)
{
    wchar_t *a = test_files_wide(from), *b = test_files_wide(to);
    bool ok = CopyFileW(a, b, TRUE) != 0;
    free(a);
    free(b);
    return ok;
}

/* Tries for 10 s: a scanner may hold a file for a moment, and so does a program that has just ended. */
static bool gone(const wchar_t *w, bool folder)
{
    for (int tries = 0; tries < 100; tries++) {
        if (tries) Sleep(100);
        if (GetFileAttributesW(w) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND) return true;
        if (!folder) SetFileAttributesW(w, FILE_ATTRIBUTE_NORMAL);
        if (folder ? RemoveDirectoryW(w) : DeleteFileW(w)) return true; /* of a link: the link alone */
    }
    return false;
}

static bool is_link(const wchar_t *w)
{
    DWORD a = GetFileAttributesW(w);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) && (a & FILE_ATTRIBUTE_REPARSE_POINT);
}

/* The links to folders directly in dir. */
static bool remove_links(const char *dir)
{
    StrList l = {0};
    bool ok = test_files_state(dir) != TEST_FILES_FOLDER || test_files_list(dir, true, &l);
    for (size_t i = 0; i < l.n; i++) {
        char *path = test_files_join(dir, l.v[i]);
        wchar_t *w = test_files_wide(path);
        if (is_link(w)) ok = gone(w, true) && ok;
        free(w);
        free(path);
    }
    strlist_free(&l);
    return ok;
}

static bool is_program(const char *name)
{
    const char *dot = strrchr(name, '.');
    return _stricmp(name, GAME_RUN_EXE) == 0 || (dot && _stricmp(dot, ".dll") == 0);
}

bool game_folder_strip(const char *folder, char **err)
{
    char *patches = test_files_join(folder, "patches");
    StrList l = {0};
    bool ok = remove_links(folder);
    ok = remove_links(patches) && ok;
    if (ok) { /* only now: nothing leads out of the folder any more */
        np_rmtree(patches);
        ok = test_files_state(patches) == TEST_FILES_NONE && test_files_list(folder, false, &l);
    }
    for (size_t i = 0; ok && i < l.n; i++) {
        char *path = test_files_join(folder, l.v[i]);
        wchar_t *w = test_files_wide(path);
        if (is_program(l.v[i])) ok = gone(w, false);
        free(w);
        free(path);
    }
    if (!ok) *err = test_files_format("the run's folder %s cannot be cleaned up", folder);
    strlist_free(&l);
    free(patches);
    return ok;
}

/* ---- the folder ---- */

static const char *listed_hash(const BuildInputs *in, const char *name)
{
    for (size_t i = 0; i < in->nprograms; i++)
        if (_stricmp(in->programs[i].path, name) == 0) return in->programs[i].hex;
    return "";
}

/* Copies a file and, with a list, checks the copy. NULL or a message. */
static char *borrow(const char *from, const char *to, const BuildInputs *list, const char *name)
{
    char hex[65];
    if (!copy_file(from, to)) return test_files_format("%s cannot be copied (Windows error %lu)", from, GetLastError());
    if (list && !sha256_file(to, hex, NULL)) return test_files_format("%s cannot be read", to);
    if (list && strcmp(hex, listed_hash(list, name)) != 0)
        return test_files_format("the installed %s is not the one that build_inputs.txt describes: build and install again", name);
    return NULL;
}

static char *copy_programs(const char *dist, const char *folder, const BuildInputs *list)
{
    StrList l;
    char *why = NULL;
    if (!test_files_list(dist, false, &l)) return test_files_format("%s cannot be listed", dist);
    for (size_t i = 0; i < l.n && !why; i++) {
        char *from = test_files_join(dist, l.v[i]), *to = test_files_join(folder, l.v[i]);
        if (is_program(l.v[i])) why = borrow(from, to, _stricmp(l.v[i], GAME_RUN_EXE) == 0 ? list : NULL, l.v[i]);
        free(from);
        free(to);
    }
    strlist_free(&l);
    return why;
}

/* The folder patches is the run's own, because a self-check of the game writes into it. The build's patch is copied; of a
 * build without a list, which does not say which one that is, every patch is linked. */
static char *add_patches(const char *dist, const char *folder, const BuildInputs *list)
{
    char *from = test_files_join(dist, "patches"), *to = test_files_join(folder, "patches"), *why = NULL;
    StrList l = {0};
    if (!test_files_mkdirs(to)) {
        why = test_files_format("%s cannot be made", to);
    } else if (list) {
        char *a = test_files_join(from, list->patch_id), *b = test_files_join(to, list->patch_id), *dll = test_files_join(b, PATCH_DLL);
        if (!*list->patch_id) why = util_xstrdup("build_inputs.txt names no patch");
        else if (!test_files_list(a, false, &l) || !test_files_mkdirs(b)) why = test_files_format("the patch %s cannot be copied", a);
        for (size_t i = 0; i < l.n && !why; i++) {
            char *x = test_files_join(a, l.v[i]), *y = test_files_join(b, l.v[i]);
            why = borrow(x, y, _stricmp(l.v[i], PATCH_DLL) == 0 ? list : NULL, l.v[i]);
            free(x);
            free(y);
        }
        if (!why && test_files_state(dll) != TEST_FILES_FILE) why = test_files_format("the patch %s has no %s", list->patch_id, PATCH_DLL);
        free(a);
        free(b);
        free(dll);
    } else if (test_files_state(from) == TEST_FILES_FOLDER) {
        if (!test_files_list(from, true, &l)) why = test_files_format("%s cannot be listed", from);
        for (size_t i = 0; i < l.n && !why; i++) {
            char *x = test_files_join(from, l.v[i]), *y = test_files_join(to, l.v[i]);
            if (!make_link(y, x)) why = test_files_format("%s cannot be linked to (Windows error %lu)", x, GetLastError());
            free(x);
            free(y);
        }
    }
    strlist_free(&l);
    free(from);
    free(to);
    return why;
}

/* What the game only reads: the disc's data, and the folders of the install's own (game_data.h). */
static char *add_links(const char *dist, const char *folder)
{
    GameData data;
    char *why = NULL;
    if (!game_data_read(dist, &data, &why)) return why;
    for (size_t i = 0; i <= data.folders.n && !why; i++) {
        const char *name = i ? data.folders.v[i - 1] : "disc";
        char *from = test_files_join(dist, name), *to = test_files_join(folder, name);
        if (test_files_state(from) == TEST_FILES_FOLDER) {
            if (!make_link(to, from)) why = test_files_format("%s cannot be linked to (Windows error %lu)", from, GetLastError());
        } else if (i == 0) {
            why = test_files_format("%s has no disc folder", dist);
        }
        free(from);
        free(to);
    }
    game_data_free(&data);
    return why;
}

bool game_folder_make(const char *dist, const char *folder, char **patch_id, char **err)
{
    char *list_path = test_files_join(dist, "build_inputs.txt"), *exe = test_files_join(dist, GAME_RUN_EXE);
    char *cfg = test_files_join(folder, "mvc2.cfg"), *why = NULL;
    BuildInputs in = {0};
    bool listed = false;
    *patch_id = NULL;
    if (test_files_state(exe) != TEST_FILES_FILE) why = test_files_format("%s has no %s", dist, GAME_RUN_EXE);
    else if (test_files_state(list_path) != TEST_FILES_NONE) listed = build_inputs_read(list_path, &in, &why);
    if (!why && !test_files_mkdirs(folder)) why = test_files_format("%s cannot be made", folder);
    if (!why) {
        why = add_links(dist, folder);
        if (!why) why = copy_programs(dist, folder, listed ? &in : NULL);
        if (!why) why = add_patches(dist, folder, listed ? &in : NULL);
        if (!why && !test_files_write(cfg, CONFIG, sizeof CONFIG - 1)) why = test_files_format("%s cannot be written", cfg);
        if (why) {
            char *also = NULL;
            game_folder_strip(folder, &also);
            free(also);
        }
    }
    if (listed && !why) *patch_id = util_xstrdup(in.patch_id);
    if (listed) build_inputs_free(&in);
    free(list_path);
    free(exe);
    free(cfg);
    *err = why;
    return !why;
}

/* ---- the environment ---- */

void game_run_settings(StrList *l, bool sound)
{
    strlist_push(l, "MVC2_ARMFAST=1");
    strlist_push(l, "MVC2_DEV_PATCHES=1");
    strlist_push(l, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0");
    if (!sound) strlist_push(l, "MVC2_SOUND=0");
}

StrList game_run_environment(const StrList *set)
{
    StrList env = proc_env_current();
    size_t n = 0;
    for (size_t i = 0; i < env.n; i++)
        if (_strnicmp(env.v[i], "MVC2_", 5) == 0) free(env.v[i]);
        else env.v[n++] = env.v[i];
    env.n = n;
    for (size_t i = 0; i < set->n; i++) {
        size_t k = strcspn(set->v[i], "=");
        char *name = util_xstrndup(set->v[i], k);
        proc_env_set(&env, name, set->v[i] + k + 1);
        free(name);
    }
    return env;
}

/* ---- the run ---- */

void game_run_result_free(GameRunResult *r)
{
    free(r->patch_id);
    free(r->note);
    free(r->output);
    memset(r, 0, sizeof *r);
}

/* Without NULs: about one log in forty of a build before the end of 2026-12-25 has some. A thread that logged while the
 * game put its own state back for a restart (ports/port/sys/restart.c) found no open log and opened it again, which
 * emptied what was written so far; the next line went to its old place, after a gap. */
char *game_run_log(const char *folder)
{
    char *path = test_files_join(folder, GAME_RUN_LOG);
    size_t n = 0, k = 0;
    char *s = (char *)util_read_bytes_utf8(path, &n);
    free(path);
    if (!s) return NULL;
    for (size_t i = 0; i < n; i++)
        if (s[i]) s[k++] = s[i];
    s[k] = '\0';
    return s;
}

char *game_run_read_log(const char *folder, const char *want, GameRunResult *out)
{
    static const char ACTIVE[] = "patch_dll: activated ", FRAMES[] = "MEASURE_MOVELIST frames after the boots=";
    char *text = game_run_log(folder), *why = NULL;
    const char *p = text;
    while (p && (p = strstr(p, ACTIVE)) != NULL && !why) {
        p += sizeof ACTIVE - 1;
        free(out->patch_id);
        out->patch_id = util_xstrndup(p, strcspn(p, " \r\n"));
        if (want && strcmp(out->patch_id, want) != 0)
            why = test_files_format("the game loaded the patch %s, and build_inputs.txt names %s", out->patch_id, want);
    }
    p = text ? strstr(text, FRAMES) : NULL;
    if (p) {
        const char *restarts = strstr(p, "restarts="), *end = p + strcspn(p, "\n");
        out->frames = strtol(p + sizeof FRAMES - 1, NULL, 10);
        if (restarts && restarts < end) out->restarts = strtol(restarts + 9, NULL, 10);
    }
    if (!why && want && !out->patch_id && !out->stopped)
        why = test_files_format("%s (the game ended with %d)", text ? "the game's log does not say which patch it loaded"
                                                                    : "the game left no log that can be read", out->code);
    free(text);
    return why;
}

static void start(const GameRun *g, GameRunResult *out, char **why)
{
    StrList set = {0}, env;
    char *folder = test_files_native(g->folder), *exe = np_join(folder, GAME_RUN_EXE), *err = NULL;
    const char **argv = util_xcalloc(g->nargs + 1, sizeof *argv);
    ProcOptions opt = {.cwd = folder, .use_show_window = true, .show_window = NP_SW_SHOWMINNOACTIVE, .kill_tree_on_close = true,
                       .timeout_ms = g->wall_limit_ms, .cpu_limit_ms = g->cpu_limit_ms, .idle_limit_ms = GAME_RUN_IDLE_MS,
                       .priority_class = BELOW_NORMAL_PRIORITY_CLASS};
    ProcResult res = {0};
    double t0 = np_time();
    strlist_push(&set, "MVC2_TEST_RUN=1");
    game_run_settings(&set, g->sound);
    if (g->sound) strlist_push(&set, "MVC2_SOUND=1");
    if (g->trace) strlist_push(&set, "MVC2_MEASURE_TRACE=" GAME_RUN_TRACE);
    for (size_t i = 0; i < g->nenv; i++) strlist_push(&set, g->env[i]);
    env = game_run_environment(&set);
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    argv[0] = exe;
    for (size_t i = 0; i < g->nargs; i++) argv[1 + i] = g->args[i];
    out->started = proc_run(argv, g->nargs + 1, &opt, &res, &err, NULL);
    out->wall_ms = (unsigned long long)((np_time() - t0) * 1000);
    if (!out->started) {
        *why = test_files_format("the game could not be started: %s", err ? err : "?");
    } else {
        StrBuf sb;
        out->code = res.code;
        out->cpu_ms = res.cpu_ms;
        out->stopped = res.timed_out || res.cpu_stopped || res.idle_stopped;
        if (res.cpu_stopped) out->note = test_files_format("it had used %.1f s of processor time", (double)res.cpu_ms / 1000);
        else if (res.idle_stopped) out->note = test_files_format("it had used no processor time for %d s", GAME_RUN_IDLE_MS / 1000);
        else if (res.timed_out) out->note = test_files_format("it had run for %.0f s by the clock", (double)out->wall_ms / 1000);
        sb_init(&sb);
        sb_putn(&sb, res.out, res.out_len);
        sb_putn(&sb, res.err, res.err_len);
        out->output_len = sb.len;
        out->output = sb_take(&sb);
        proc_result_free(&res);
    }
    free(err);
    free(folder);
    free(exe);
    free(argv);
    strlist_free(&set);
    strlist_free(&env);
}

bool game_run(const GameRun *g, GameRunResult *out, char **err)
{
    char *want = NULL, *why = NULL, *left = NULL;
    memset(out, 0, sizeof *out);
    out->code = -1;
    out->frames = out->restarts = -1;
    if (!game_folder_make(g->dist, g->folder, &want, err)) return false;
    start(g, out, &why);
    if (!why) why = game_run_read_log(g->folder, want, out);
    if (!game_folder_strip(g->folder, &left) && !why) why = util_xstrdup(left);
    free(left);
    free(want);
    *err = why;
    return !why;
}
