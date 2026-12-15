/* Save generates every output in a private source mirror. Before publication a durable journal records
 * the original (including absence) and replacement bytes. A pending journal is rolled back on restart;
 * the commit marker is published only after all replacements and fallible preparation succeed. While Save, Rebuild
 * & Measure (app_jobs.c) runs a Save, the Save neither asks "C Code Edited" nor measures on its own: the chain does both.
 * After a successful Save the saved changes go into the balance document (app_balance_doc.c), a write that never fails
 * the Save.
 *
 * The destinations are app_save_targets (app_baseline.c). Before any write the preflight compares the disk with the
 * saved baseline: outside changes to files this Save does not write are accepted (app_baseline_settle), one to a file
 * it writes refuses the Save by name (app_baseline_refuse_save), and its Reload runs once the Save has ended. The "C Code
 * Edited" question that follows a Save of C source names the shot files a staged speed edit wrote.
 *
 * app_save_generate runs Save's writers alone on a private mirror, with no preflight, backup or journal and nothing
 * published: a draft (app_drafts.c) is its output. While drafts are on, the close prompt's No keeps the unsaved changes
 * as a draft instead of losing them. */
#include "app.h"
#include "sha256.h"

#include <setjmp.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

/* ---- helpers ---- */

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

static const char *s0(const char *s)
{
    return s ? s : "";
}

static const char *base_name(const char *p)
{
    const char *b = p;
    for (const char *s = p; *s; s++)
        if (*s == '/' || *s == '\\') b = s + 1;
    return b;
}

/* PureWindowsPath(a) == PureWindowsPath(b) for the paths Save builds: '/' is '\', ASCII case does not count */
static bool same_path(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a == '/' ? '\\' : *a, y = *b == '/' ? '\\' : *b;
        if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
        if (x != y) return false;
        if (!x) return true;
    }
}

static bool in_list(const StrList *l, const char *p)
{
    for (size_t i = 0; i < l->n; i++)
        if (same_path(l->v[i], p)) return true;
    return false;
}

/* str(exc) of a typed message: "OSError: x" gives "x" */
static const char *exc_text(const char *msg)
{
    static const char *const prefixes[] = {"OSError: ", "TypeError: ", "ValueError: "};
    if (!msg) return "";
    for (size_t i = 0; i < sizeof prefixes / sizeof prefixes[0]; i++) {
        size_t n = strlen(prefixes[i]);
        if (!strncmp(msg, prefixes[i], n)) return msg + n;
    }
    return msg;
}

/* ---- a local recovery point (the Tk thread) ---- */

typedef struct SaveCatch {
    jmp_buf jump;
    char *volatile msg; /* written by catch_hook after the setjmp and read after the longjmp: volatile keeps it defined */
    void (*old_hook)(const char *);
    struct SaveCatch *prev;
} SaveCatch;

static _Thread_local SaveCatch *catch_top;

static void catch_hook(const char *msg)
{
    SaveCatch *c = catch_top;
    free(c->msg);
    size_t n = strlen(msg) + 1;
    c->msg = malloc(n);
    if (c->msg) memcpy(c->msg, msg, n);
    longjmp(c->jump, 1);
}

typedef struct Save Save;
typedef void (*SaveStepFn)(Save *s);

/* fn(s); false when it died, with the die's text in *msg (the caller's) */
static bool run_caught(SaveStepFn fn, Save *s, char **msg)
{
    SaveCatch c;
    memset(&c, 0, sizeof c);
    c.old_hook = util_die_hook;
    c.prev = catch_top;
    catch_top = &c;
    util_die_hook = catch_hook;
    if (setjmp(c.jump)) {
        util_die_hook = c.old_hook;
        catch_top = c.prev;
        *msg = c.msg ? c.msg : util_xstrdup("MemoryError");
        return false;
    }
    fn(s);
    util_die_hook = c.old_hook;
    catch_top = c.prev;
    *msg = NULL;
    return true;
}

/* ---- save_all ---- */

/* What one Save owns while it runs: freed by save_free on every way out */
struct Save {
    App *app;
    const char *root;  /* game_root or repo_root (borrowed) */
    char hx[8], HX[8]; /* f"{char_id:02x}", f"{char_id:02X}" */
    char *dat_path;
    StrList files;     /* all possible live destinations, including missing originals */
    StrList rel;       /* canonical relative paths in the same order */
    StrList old_hashes, new_hashes;
    char *journal;
    SrcStage prepared, next_stage;
    bool journal_owned, published, committed;
    PyJson *overrides_copy;
    char *ov_dir, *ov_path;
    char *summary;
    BackupGitInfo snap;
    BackupGitErr berr;
    SrcPatchErr perr;
    StrList written;
    StrList shot_files; /* the shot files a staged speed edit wrote, repo-relative */
    char *ov_err;
    char *tmp;         /* a message or a path of the step that runs */
    uint8_t *parts[4];
    PlDatArchive *arc;
    char *key_cat, *key_id, *key_input; /* _rebuild_editor_moves's (category, move_id, input) */
    bool has_key;
    EdMoves moves;
    char *build_err;
    bool code_changed, had_src_ops, ok;
    bool rebuild_requested, measure_requested;
    bool refusal_told, reload_requested; /* an outside change refused by name (app_baseline_refuse_save), and its Reload */
    bool no_dat;                         /* app_save_generate for a draft: PLxx_DAT.BIN is left out */
};

static void save_free(Save *s)
{
    free(s->dat_path);
    strlist_free(&s->files);
    strlist_free(&s->rel);
    strlist_free(&s->old_hashes);
    strlist_free(&s->new_hashes);
    strlist_free(&s->shot_files);
    free(s->journal);
    if (s->prepared.repo_root) src_stage_close(&s->prepared);
    if (s->next_stage.repo_root) src_stage_close(&s->next_stage);
    pyjson_free(s->overrides_copy);
    free(s->ov_dir);
    free(s->ov_path);
    free(s->summary);
    backup_git_info_free(&s->snap);
    free(s->berr.msg);
    src_patch_err_free(&s->perr);
    strlist_free(&s->written);
    free(s->ov_err);
    free(s->tmp);
    for (int i = 0; i < 4; i++) free(s->parts[i]);
    if (s->arc) {
        pl_dat_close(s->arc);
        free(s->arc);
    }
    free(s->key_cat);
    free(s->key_id);
    free(s->key_input);
    editor_data_moves_free(&s->moves);
    free(s->build_err);
    memset(s, 0, sizeof *s);
}

/* a die whose text Save formatted: the text is kept in s->tmp, which save_free frees */
static void save_die(Save *s, char *msg)
{
    free(s->tmp);
    s->tmp = msg;
    util_die("%s", msg);
}

/* the "except SrcPatchError" test: any other stage error is an exception the Python does not catch */
static bool is_patch_error(const SrcPatchErr *e)
{
    return e->type && !strcmp(e->type, "SrcPatchError");
}

static void die_stage_error(Save *s)
{
    save_die(s, fmt("%s: %s", s0(s->perr.type), s0(s->perr.msg)));
}

/* ---- recoverable publication ---- */

static char *journal_path(const char *root)
{
    return util_path_join(root, "backups/move_editor/save_pending");
}

/* Canonicalize and constrain the manifest to ordinary paths within the game root. */
static char *relative_path(const char *root, const char *path)
{
    char r[MAX_PATH], p[MAX_PATH];
    DWORD nr = GetFullPathNameA(root, MAX_PATH, r, NULL);
    DWORD np = GetFullPathNameA(path, MAX_PATH, p, NULL);
    if (!nr || nr >= MAX_PATH || !np || np >= MAX_PATH) return NULL;
    while (nr && r[nr - 1] == '\\') r[--nr] = 0;
    if (np <= nr || _strnicmp(r, p, nr) || p[nr] != '\\') return NULL;
    char *rel = p + nr + 1;
    if (strpbrk(rel, "\r\n:\t") ||
        (_strnicmp(rel, "data\\", 5) && _strnicmp(rel, "src\\", 4) &&
         _strnicmp(rel, "include\\", 8) &&
         _strnicmp(rel, "ports\\build-dist\\disc\\", 22) &&
         _strnicmp(rel, "tools\\move_editor\\move_overrides\\", 33))) return NULL;
    /* Reject reparse points below the root, including the final destination. */
    for (char *q = rel; ; q++) {
        if (*q && *q != '\\') continue;
        char c = *q;
        *q = 0;
        DWORD attr = GetFileAttributesA(p), e = GetLastError();
        *q = c;
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return NULL;
        if (attr == INVALID_FILE_ATTRIBUTES && e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return NULL;
        if (!c) break;
    }
    return util_xstrdup(rel);
}

static bool safe_journal_parents(const char *root)
{
    const char *const names[] = {"backups", "backups/move_editor"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        char *p = util_path_join(root, names[i]);
        DWORD a = GetFileAttributesA(p), e = GetLastError();
        free(p);
        if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        if (a == INVALID_FILE_ATTRIBUTES && e != ERROR_PATH_NOT_FOUND && e != ERROR_FILE_NOT_FOUND) return false;
    }
    return true;
}

static char *numbered(const char *dir, const char *kind, size_t i)
{
    return fmt("%s\\%s.%zu", dir, kind, i);
}

static bool flush_file(const char *path)
{
    HANDLE h = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return ok;
}

static bool copy_durable(const char *from, const char *to)
{
    if (!CopyFileA(from, to, TRUE)) return false;
    /* Read-only live files are refused before copying; a journal copy must be flushable. */
    return flush_file(to);
}

static bool ordinary_file(const char *p, bool *exists)
{
    DWORD a = GetFileAttributesA(p);
    *exists = a != INVALID_FILE_ATTRIBUTES;
    if (!*exists) {
        DWORD e = GetLastError();
        return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
    }
    return !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

/* "-" represents absence, never an unreadable file. */
static bool hash_matches(const char *path, const char *expected)
{
    bool exists;
    char actual[65];
    if (!ordinary_file(path, &exists)) return false;
    if (!strcmp(expected, "-")) return !exists;
    return exists && sha256_file(path, actual, NULL) && !strcmp(actual, expected);
}

static bool ensure_parent(const char *p)
{
    char *dir = util_xstrdup(p);
    char *a = strrchr(dir, '\\'), *b = strrchr(dir, '/');
    if (!a || (b && b > a)) a = b;
    if (a) *a = 0;
    bool ok = a && util_mkdirs(dir);
    free(dir);
    return ok;
}

/* Copy rather than move the journal payload: it must survive an interrupted rollback. */
static bool replace_from(const char *journal, const char *from, const char *to, const char *expected)
{
    char *tmp = util_path_join(journal, "publish.tmp");
    bool exists;
    bool ok = ordinary_file(tmp, &exists) && (!exists || DeleteFileA(tmp)) &&
              ensure_parent(to) && copy_durable(from, tmp) &&
              hash_matches(tmp, expected) &&
              MoveFileExA(tmp, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(tmp);
    return ok;
}

static bool payload_name(const char *name)
{
    if (!strcmp(name, "pending") || !strcmp(name, "committed") ||
        !strcmp(name, "manifest.tmp") || !strcmp(name, "publish.tmp")) return true;
    const char *p = !strncmp(name, "old.", 4) || !strncmp(name, "new.", 4) ? name + 4 :
                    !strncmp(name, "removed.", 8) ? name + 8 : NULL;
    return p && *p && strspn(p, "0123456789") == strlen(p);
}

/* Only delete our own ordinary files, and never traverse directories or links. */
static bool journal_clear(const char *dir)
{
    DWORD a = GetFileAttributesA(dir);
    if (a == INVALID_FILE_ATTRIBUTES) return GetLastError() == ERROR_FILE_NOT_FOUND ||
                                             GetLastError() == ERROR_PATH_NOT_FOUND;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    char *pattern = util_path_join(dir, "*");
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA(pattern, &f);
    free(pattern);
    bool ok = true;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(f.cFileName, ".") || !strcmp(f.cFileName, "..")) continue;
            if (!payload_name(f.cFileName) || (f.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                ok = false;
                continue;
            }
            char *p = util_path_join(dir, f.cFileName);
            if (!DeleteFileA(p)) ok = false;
            free(p);
        } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    return ok && RemoveDirectoryA(dir);
}

static bool finish_journal(const char *dir)
{
    char *p = util_path_join(dir, "pending"), *c = util_path_join(dir, "committed");
    bool ok = MoveFileExA(p, c, MOVEFILE_WRITE_THROUGH) != 0;
    free(p);
    free(c);
    return ok;
}

/* Roll back only destinations still holding our replacement, never unrelated external changes.
 * Validate the whole manifest and payload set before touching any live path. */
static const char save_manifest_prefix[] = "MVC2-SAVE-2 ";

static bool recover_journal(const char *root, const char *dir)
{
    if (!safe_journal_parents(root)) return false;
    DWORD attr = GetFileAttributesA(dir);
    if (attr == INVALID_FILE_ATTRIBUTES) return GetLastError() == ERROR_FILE_NOT_FOUND ||
                                                GetLastError() == ERROR_PATH_NOT_FOUND;
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY) || (attr & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    char *pending = util_path_join(dir, "pending");
    bool has_pending;
    if (!ordinary_file(pending, &has_pending)) { free(pending); return false; }
    if (!has_pending) { free(pending); return journal_clear(dir); }
    size_t n;
    unsigned char *raw = util_read_bytes(pending, &n);
    free(pending);
    size_t prefix_len = sizeof save_manifest_prefix - 1, header_len = prefix_len + 65;
    if (!raw || n <= header_len || raw[n - 1] != '\n' || memchr(raw, 0, n) ||
        memcmp(raw, save_manifest_prefix, prefix_len) || raw[header_len - 1] != '\n') {
        free(raw);
        return false;
    }
    char digest[65];
    sha256_hex_of(raw + header_len, n - header_len, digest);
    if (memcmp(raw + prefix_len, digest, 64)) { free(raw); return false; }
    char *manifest = util_xstrndup((char *)raw + header_len, n - header_len);
    free(raw);
    StrList lines = util_py_splitlines(manifest, false), paths = {0}, old_hashes = {0}, new_hashes = {0};
    free(manifest);
    bool ok = lines.n > 0;
    for (size_t i = 0; ok && i < lines.n; i++) {
        char *line = lines.v[i];
        if ((*line != '+' && *line != '-' && *line != '=') || !line[1]) { ok = false; break; }
        char *oh = strchr(line + 1, '\t');
        char *nh = oh ? strchr(oh + 1, '\t') : NULL;
        if (!oh || !nh) { ok = false; break; }
        *oh++ = 0;
        *nh++ = 0;
        if ((*line == '+' ? strlen(oh) != 64 : strcmp(oh, "-")) ||
            (*line == '=' ? strcmp(nh, "-") : strlen(nh) != 64)) { ok = false; break; }
        char *p = util_path_join(root, line + 1), *rel = relative_path(root, p);
        char *old = numbered(dir, "old", i), *next = numbered(dir, "new", i);
        bool live_exists;
        ok = rel && same_path(rel, line + 1) && !in_list(&paths, p) &&
             hash_matches(old, oh) && hash_matches(next, nh) &&
             ordinary_file(p, &live_exists);
        if (ok) {
            strlist_push(&paths, p);
            strlist_push(&old_hashes, oh);
            strlist_push(&new_hashes, nh);
        }
        free(p); free(rel); free(old); free(next);
    }
    bool restored = ok;
    for (size_t i = ok ? paths.n : 0; i > 0; i--) {
        size_t j = i - 1;
        const char *p = paths.v[j];
        char *old = numbered(dir, "old", j);
        const char *oh = old_hashes.v[j], *nh = new_hashes.v[j];
        bool had = lines.v[j][0] == '+';
        char *rel = relative_path(root, p);
        bool entry_ok = rel != NULL;
        free(rel);
        if (entry_ok && hash_matches(p, oh)) {
            /* Already original (including an earlier, interrupted rollback). */
        } else if (entry_ok && strcmp(nh, "-") && hash_matches(p, nh)) {
            if (had) entry_ok = hash_matches(old, oh) && replace_from(dir, old, p, oh);
            else {
                char *removed = numbered(dir, "removed", j);
                bool occupied;
                entry_ok = ordinary_file(removed, &occupied) && !occupied &&
                           MoveFileExA(p, removed, MOVEFILE_WRITE_THROUGH) != 0;
                free(removed);
            }
        } else {
            entry_ok = false;
        }
        restored = restored && entry_ok;
        free(old);
    }
    strlist_free(&paths);
    strlist_free(&lines);
    strlist_free(&old_hashes);
    strlist_free(&new_hashes);
    ok = restored;
    if (ok) {
        ok = finish_journal(dir);
        if (ok) (void)journal_clear(dir);
    }
    return ok;
}

bool app_save_pending(const App *app)
{
    const char *root = app->game_root ? app->game_root : app->repo_root;
    char *dir = journal_path(root), *pending = util_path_join(dir, "pending");
    bool exists = false;
    bool ok = safe_journal_parents(root) && ordinary_file(pending, &exists);
    free(dir);
    free(pending);
    return !ok || exists;
}

bool app_save_recover(App *app)
{
    const char *root = app->game_root ? app->game_root : app->repo_root;
    char *dir = journal_path(root);
    bool ok = recover_journal(root, dir);
    app_keep_clear(app); /* the recovery wrote or restored files */
    if (!ok) {
        char *body = fmt("A previous Save could not be recovered. Keep the journal at %s and resolve the file conflict before editing.", dir);
        tkc_msg_error(app->tk, NULL, "Save recovery required", body);
        free(body);
    }
    free(dir);
    return ok;
}

/* app.py:4964-4971: the hit flush and the preflight; false is the refusal (nothing was written) */
static bool preflight(Save *s)
{
    App *app = s->app;
    if (!app->no_active_hit_data && !app_on_hit_data_changed(app)) {
        tkc_msg_error(app->tk, NULL, "Save", "Correct the invalid hit data fields before saving.");
        return false;
    }
    if (app->src_stage && app->src_stage->ops.n && !src_stage_preflight(app->src_stage, &s->perr)) {
        if (!is_patch_error(&s->perr)) die_stage_error(s);
        char *body = fmt("%s\n\nNothing was saved.", s0(s->perr.msg));
        tkc_msg_error(app->tk, NULL, "Cannot save the assist and timer edits", body);
        free(body);
        return false;
    }
    char *dat = fmt("%s\\ports\\build-dist\\disc\\PL%s_DAT.BIN", s->root, s->HX);
    bool dat_exists;
    if (!ordinary_file(dat, &dat_exists)) {
        char *body = fmt("Cannot access installed DAT: %s", dat);
        tkc_msg_error(app->tk, NULL, "Save failed", body);
        free(body);
        free(dat);
        return false;
    }
    free(dat);
    /* outside changes to files this Save does not write are taken as the new baseline (app_baseline.c) */
    StrList conflicts = {0};
    AppSettle settled = !app->src_stage || _stricmp(app->src_stage->repo_root, s->root)
                        ? APP_SETTLE_BROKEN : app_baseline_settle(app, NULL, &conflicts);
    if (settled == APP_SETTLE_CONFLICT) { /* the file, the changes that write it, Reload or keep editing */
        s->reload_requested = app_baseline_refuse_save(app, &conflicts);
        s->refusal_told = true;
        strlist_free(&conflicts);
        return false;
    }
    strlist_free(&conflicts);
    if (settled == APP_SETTLE_BROKEN || !app_source_baseline_matches(app)) {
        tkc_msg_error(app->tk, NULL, "Save failed",
                      "Source files changed outside the editor. Reload the character before saving. Nothing was saved.");
        return false;
    }
    return true;
}

/* app.py:4973-5004: files_to_backup, in the Python's order: app_save_targets (app_baseline.c), which the check of the
 * saved baseline reads too */
static void backup_list(Save *s)
{
    App *app = s->app;
    s->dat_path = fmt("%s\\ports\\build-dist\\disc\\PL%s_DAT.BIN", s->root, s->HX);
    bool dat_exists;
    if (!ordinary_file(s->dat_path, &dat_exists))
        save_die(s, fmt("Cannot access installed DAT: %s", s->dat_path));
    s->files = app_save_targets(app, s->root);
    s->ov_dir = move_catalog_override_dir(s->root);
    s->ov_path = move_catalog_override_path(s->ov_dir, app->char_id);
}

/* app.py:5007-5012: the original baseline and the snapshot, before any write */
static void snapshot(Save *s)
{
    App *app = s->app;
    char name[64];
    int64_t no = app->current_atck_no; /* f"{no:02x}": a negative number is "-" and its digits */
    unsigned long long mag = no < 0 ? 0ULL - (unsigned long long)no : (unsigned long long)no;
    s->summary = fmt(no < 0 ? "Pre-save backup for %s (atck 0x-%llx)" : "Pre-save backup for %s (atck 0x%02llx)",
                     c_data_char_name(app->char_id, name, sizeof name), mag);
    BackupGitCharId cid = {true, app->char_id};
    StrList existing = {0};
    for (size_t i = 0; i < s->files.n; i++)
        if (util_file_exists(s->files.v[i])) strlist_push(&existing, s->files.v[i]);
    bool ok = backup_git_create_snapshot(&app->backup_mgr, cid, "pre_save", s->summary, &existing, &s->snap, &s->berr);
    strlist_free(&existing);
    if (!ok)
        save_die(s, s->berr.type ? fmt("%s: %s", s->berr.type, s0(s->berr.msg)) : util_xstrdup(s0(s->berr.msg)));
    /* The regular backup must survive after the transaction journal is discarded. */
    char *files_root = util_path_join(s->snap.backup_dir, "files");
    for (size_t i = 0; ok && i < pyjson_arr_len(s->snap.files); i++) {
        const char *rel = pyjson_get_str(pyjson_arr_get(s->snap.files, i));
        char *path = util_path_join(files_root, rel);
        ok = flush_file(path);
        free(path);
    }
    free(files_root);
    char *manifest = util_path_join(s->snap.backup_dir, "manifest.json");
    ok = ok && flush_file(manifest);
    free(manifest);
    if (!ok) save_die(s, fmt("Cannot flush Save backup: %s", s->snap.backup_dir));
}

static void prepare_files(Save *s)
{
    App *app = s->app;
    s->journal = journal_path(s->root);
    if (!safe_journal_parents(s->root) || !ensure_parent(s->journal) || !CreateDirectoryA(s->journal, NULL))
        save_die(s, fmt("Cannot create Save journal: %s", s->journal));
    s->journal_owned = true;
    if (!src_stage_open(&s->prepared, s->root, app->char_id, &s->perr)) die_stage_error(s);
    for (size_t i = 0; i < s->files.n; i++) {
        const char *p = s->files.v[i];
        char *rel = relative_path(s->root, p);
        bool exists;
        if (!rel || in_list(&s->rel, rel) || !ordinary_file(p, &exists)) {
            free(rel);
            save_die(s, fmt("Invalid Save destination: %s", p));
        }
        VEC_PUSH(&s->rel, rel);
        char *old = numbered(s->journal, "old", i), *dst = util_path_join(s->prepared.mirror, rel);
        bool ok = ensure_parent(dst);
        if (ok && exists) {
            DWORD attr = GetFileAttributesA(p);
            ok = !(attr & FILE_ATTRIBUTE_READONLY) && copy_durable(p, old) && CopyFileA(old, dst, FALSE);
        }
        free(old);
        free(dst);
        if (!ok) save_die(s, fmt("Cannot prepare Save destination: %s", p));
    }
}

/* Journal entries use the original index, even when a writer legitimately produces no file
 * (e.g. an empty override with no original). The latter is represented by an absent marker. */
static void prepare_journal(Save *s)
{
    StrBuf body;
    sb_init(&body);
    for (size_t i = 0; i < s->files.n; i++) {
        char *old = numbered(s->journal, "old", i), *next = numbered(s->journal, "new", i);
        char *staged = util_path_join(s->prepared.mirror, s->rel.v[i]);
        bool had, generated;
        char oh[65] = "-", nh[65] = "-";
        bool ok = ordinary_file(old, &had) && ordinary_file(staged, &generated);
        if (ok && had) ok = sha256_file(old, oh, NULL);
        if (ok && generated) ok = sha256_file(staged, nh, NULL) && copy_durable(staged, next) &&
                                  hash_matches(next, nh);
        if (ok && !generated && had) ok = false;
        if (ok) {
            strlist_push(&s->old_hashes, oh);
            strlist_push(&s->new_hashes, nh);
            sb_printf(&body, "%c%s\t%s\t%s\n", generated ? (had ? '+' : '-') : '=', s->rel.v[i], oh, nh);
        }
        free(old); free(next); free(staged);
        if (!ok) {
            sb_free(&body);
            save_die(s, fmt("Cannot prepare replacement for %s", s->files.v[i]));
        }
    }
    char digest[65];
    sha256_hex_of(body.s, body.len, digest);
    StrBuf manifest;
    sb_init(&manifest);
    sb_printf(&manifest, "%s%s\n", save_manifest_prefix, digest);
    sb_putn(&manifest, body.s, body.len);
    sb_free(&body);
    char *tmp = util_path_join(s->journal, "manifest.tmp"), *pending = util_path_join(s->journal, "pending");
    bool ok = util_write_bytes(tmp, manifest.s, manifest.len) && flush_file(tmp) &&
              MoveFileExA(tmp, pending, MOVEFILE_WRITE_THROUGH);
    sb_free(&manifest);
    free(tmp); free(pending);
    if (!ok) save_die(s, fmt("Cannot publish Save journal: %s", s->journal));
    s->published = true;
}

static void publish_files(Save *s)
{
    /* Check every original before publication, then check again immediately before its replacement. */
    for (int pass = 0; pass < 2; pass++) {
        for (size_t i = 0; i < s->files.n; i++) {
            const char *p = s->files.v[i];
            char *old = numbered(s->journal, "old", i), *next = numbered(s->journal, "new", i);
            const char *oh = s->old_hashes.v[i], *nh = s->new_hashes.v[i];
            char *rel = relative_path(s->root, p);
            bool ok = rel && hash_matches(old, oh) && hash_matches(next, nh) && hash_matches(p, oh);
            free(rel);
            if (ok && pass && strcmp(nh, "-")) ok = replace_from(s->journal, next, p, nh);
            free(old); free(next);
            if (!ok) save_die(s, fmt("Cannot replace Save destination: %s", p));
        }
    }
}

/* app.py:5015-5028: the four character files, the normal whiff table, the special whiffs */
static void write_tables(Save *s)
{
    App *app = s->app;
    char *(*const writers[4])(const char *, const CharSourceData *) = {c_data_save_hit_c, c_data_save_frame_box_c,
                                                                       c_data_save_hit_dt_c, c_data_save_char_c};
    for (int i = 0; i < 4; i++) {
        free(s->tmp);
        s->tmp = NULL;
        s->tmp = writers[i](s->prepared.mirror, app->char_data);
    }
    free(s->tmp);
    s->tmp = NULL;
    if (app->normal_whiff_dirty) {
        if (!c_data_save_atck_gauge_tbl(s->prepared.mirror, app->atck_gauge_tbl.v, app->atck_gauge_tbl.n))
            util_die("Normal whiff table no longer matches the source");
        s->code_changed = true;
    }
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        WhiffGaugeEntry entry = *app->edited_whiffs.v[i].entry;
        char *rel = relative_path(s->root, entry.file_path);
        if (!rel) util_die("Invalid special whiff destination");
        s->tmp = util_path_join(s->prepared.mirror, rel);
        free(rel);
        entry.file_path = s->tmp;
        if (!c_data_save_whiff_gauge_entry(&entry, app->edited_whiffs.v[i].amount))
            util_die("Special whiff entry no longer matches the source");
        free(s->tmp);
        s->tmp = NULL;
        s->code_changed = true;
    }
}

/* _write_src_stage (app.py:4936-4945) inside the try of 5030-5036 */
static void write_src_stage(Save *s)
{
    App *app = s->app;
    SrcStage *stage = app->src_stage;
    s->had_src_ops = stage && stage->ops.n;
    if (!s->had_src_ops) return;
    for (size_t i = 0; i < stage->ops.n; i++) {
        strlist_free(&s->written);
        if (!src_stage_run_op(s->prepared.mirror, stage->char_id, &stage->ops.v[i].op, &s->written, &s->perr))
            die_stage_error(s);
        for (size_t j = 0; j < s->written.n; j++) {
            char *rel = relative_path(s->prepared.mirror, s->written.v[j]);
            bool covered = rel && in_list(&s->rel, rel);
            if (covered && !strcmp(stage->ops.v[i].op.kind, "shot") && !in_list(&s->shot_files, rel))
                strlist_push(&s->shot_files, rel);
            free(rel);
            if (!covered) util_die("Source replay changed a destination outside the Save manifest");
            s->code_changed = true;
        }
    }
    strlist_free(&s->written);
}

/* app.py:5037-5042 */
static void write_overrides(Save *s)
{
    App *app = s->app;
    if (!app_overrides_dirty(app)) return;
    char *dir = move_catalog_override_dir(s->prepared.mirror);
    bool ok = move_catalog_save_overrides(dir, app->char_id, app->overrides, &s->written, &s->ov_err);
    free(dir);
    strlist_free(&s->written);
    if (!ok) save_die(s, fmt("%s could not be written: %s", base_name(s->ov_path), exc_text(s->ov_err)));
    s->overrides_copy = pyjson_copy(app->overrides);
}

/* app.py:5043-5059: the bounce and cancel tables, then the DAT */
static void write_rules_and_dat(Save *s)
{
    App *app = s->app;
    if (app->bounce_dirty) {
        if (!c_data_save_bounce_rules(s->prepared.mirror, app->bounce_rules.v, app->bounce_rules.n))
            util_die("Bounce rules table no longer matches the source");
        s->code_changed = true;
    }
    if (app->cancel_dirty) {
        if (!c_data_save_cancel_rules(s->prepared.mirror, app->cancel_rules.v, app->cancel_rules.n))
            util_die("Cancel rules table no longer matches the source");
        s->code_changed = true;
    }
    if (app->rbeat_dirty) {
        if (!c_data_save_rbeat_rules(s->prepared.mirror, app->rbeat_rules.v, app->rbeat_rules.n))
            util_die("Reverse beat table no longer matches the source");
        s->code_changed = true;
    }
    if (app->chain_dirty) {
        if (!c_data_save_chain_off_rules(s->prepared.mirror, app->chain_off_rules.v, app->chain_off_rules.n))
            util_die("Chain rules table no longer matches the source");
        s->code_changed = true;
    }
    if (app->from_dirty) {
        if (!c_data_save_nml_from_rules(s->prepared.mirror, app->from_rules.v, app->from_rules.n))
            util_die("From rules table no longer matches the source");
        s->code_changed = true;
    }
    if (app->pds_dirty) {
        if (!c_data_save_pds(s->prepared.mirror, &app->pds_data))
            util_die("PDS rules table no longer matches the source");
        s->code_changed = true;
    }
    if (!in_list(&s->files, s->dat_path)) return;
    char *rel = relative_path(s->root, s->dat_path);
    if (!rel) util_die("Invalid DAT destination");
    s->tmp = util_path_join(s->prepared.mirror, rel);
    free(rel);
    const CharSourceData *cd = app->char_data;
    size_t n[4];
    s->parts[0] = c_data_compile_char_bin(cd, &n[0]);
    s->parts[1] = c_data_compile_frame_box_bin(cd->frame_boxes.v, cd->frame_boxes.n, &n[1]);
    s->parts[2] = c_data_compile_hit_box_bin(cd->hit_boxes.v, cd->hit_boxes.n, &n[2]);
    s->parts[3] = c_data_compile_hit_data_bin(cd->hit_data.v, cd->hit_data.n, 128, &n[3]);
    char err[1024] = "";
    if (pl_dat_patch_pl_dat(s->tmp, (PlSlice){s->parts[0], n[0]}, (PlSlice){s->parts[1], n[1]},
                            (PlSlice){s->parts[2], n[2]}, (PlSlice){s->parts[3], n[3]}, NULL, err, sizeof err) < 0)
        save_die(s, util_xstrdup(err));
    s->arc = calloc(1, sizeof *s->arc);
    if (!s->arc) util_die("MemoryError");
    if (!pl_dat_open(s->arc, s->tmp, err, sizeof err)) {
        free(s->arc);
        s->arc = NULL;
        save_die(s, util_xstrdup(err));
    }
    free(s->arc->path);
    s->arc->path = util_xstrdup(s->dat_path);
    free(s->tmp);
    s->tmp = NULL;
}

static char *editor_key(const EdMove *m)
{
    SgEditorMove sg;
    editor_data_sg_move(m, &sg);
    char *k = state_groups_editor_key(&sg);
    state_groups_editor_move_free(&sg);
    return k;
}

/* _rebuild_editor_moves (app.py:4947-4956) */
static void prepare_editor_moves(Save *s)
{
    App *app = s->app;
    const EdMove *old = app->current_editor_move;
    if (old) {
        s->has_key = true;
        s->key_cat = util_xstrdup(s0(old->category));
        s->key_id = util_xstrdup(s0(old->move_id));
        s->key_input = util_xstrdup(s0(old->input));
    }
    if (!editor_data_build_editor_moves(app->repo_root, app->char_id, app->char_data, app->char_catalog,
                                        &app->bounce_rules, app->overrides, &s->moves, &s->build_err))
        save_die(s, util_xstrdup(s0(s->build_err)));
}

static void install_editor_moves(Save *s)
{
    App *app = s->app;
    const EdMove *match = NULL;
    for (size_t i = 0; s->has_key && !match && i < s->moves.n; i++) {
        const EdMove *m = &s->moves.v[i];
        if (!strcmp(s0(m->category), s->key_cat) && !strcmp(s0(m->move_id), s->key_id) &&
            !strcmp(s0(m->input), s->key_input))
            match = m;
    }
    /* what points into the old moves goes first */
    VEC_FREE(&app->move_dd);
    smap_free(&app->em_by_key);
    smap_init(&app->em_by_key);
    app->current_editor_move = NULL;
    editor_data_moves_free(&app->editor_moves);
    app->editor_moves = s->moves;
    s->moves = (EdMoves){0};
    if (match) app->current_editor_move = match;
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        char *k = editor_key(&app->editor_moves.v[i]);
        smap_set(&app->em_by_key, k, smap_val_p(&app->editor_moves.v[i]));
        free(k);
    }
    app_refresh_move_dropdown(app);
    app_refresh_movelist_table(app);
}

/* _measure_after_save (app.py:5078-5085) */
static void measure_after_save(Save *s, bool bin_installed)
{
    App *app = s->app;
    if (!tkc_var_get_bool(app->tk, app->var_update_ml) || !bin_installed) return;
    if (app_rebuild_needed(app)) {
        char *st = fmt("%s Movelist not updated: the EXE needs a rebuild first; Save, Rebuild & Measure (Build menu) "
                       "does both.",
                       tkc_var_get(app->tk, app->var_status));
        app_set_status(app, st);
        free(st);
        return;
    }
    s->measure_requested = true;
}

/* app.py:5061-5076 */
static void install_saved_state(Save *s)
{
    App *app = s->app;
    app->dirty_data = false;
    app->dirty_src_c = false;
    app->normal_whiff_dirty = app->bounce_dirty = app->cancel_dirty = app->rbeat_dirty = app->chain_dirty = app->from_dirty = app->pds_dirty = false;
    for (size_t i = 0; i < app->edited_whiffs.n; i++) {
        app->edited_whiffs.v[i].entry->amount = app->edited_whiffs.v[i].amount;
        free(app->edited_whiffs.v[i].file_path);
    }
    VEC_FREE(&app->edited_whiffs);
    if (s->overrides_copy) {
        pyjson_free(app->overrides_saved);
        app->overrides_saved = s->overrides_copy;
        s->overrides_copy = NULL;
    }
    if (s->arc) {
        if (app->pl_archive) {
            pl_dat_close(app->pl_archive);
            free(app->pl_archive);
        }
        app->pl_archive = s->arc;
        s->arc = NULL;
    }
    if (s->next_stage.repo_root) {
        src_stage_close(app->src_stage);
        *app->src_stage = s->next_stage;
        memset(&s->next_stage, 0, sizeof s->next_stage);
    }
    if (s->code_changed) app_note_sources_saved(app);
    app_capture_baseline(app);
    if (s->had_src_ops) {
        app_refresh_src_panels(app, false);
        install_editor_moves(s);
    }
}

static void tail(Save *s)
{
    App *app = s->app;
    const char *snap_name = base_name(s0(s->snap.backup_dir));
    bool bin_installed = in_list(&s->files, s->dat_path);
    if (s->code_changed) {
        char *st = bin_installed
            ? fmt("Saved C + PL%s_DAT.BIN + Backup (%s). Click 'Rebuild EXE' to compile src/*.c edits.", s->HX, snap_name)
            : fmt("Saved C sources and backup (%s); DAT not installed. Click 'Rebuild EXE' to compile src/*.c edits.", snap_name);
        app_set_status(app, st);
        free(st);
        /* in Save, Rebuild & Measure the chain rebuilds and measures itself: no question, no measurement here */
        /* a shot's speed names its files; the other edits keep the old question */
        StrBuf q;
        sb_init(&q);
        sb_puts(&q, "Changes were written to src/*.c (bounce rules or whiff meter");
        for (size_t i = 0; i < s->shot_files.n; i++)
            sb_printf(&q, "%s%s", i ? ", " : "; the speed of a shot in ", s->shot_files.v[i]);
        sb_puts(&q, "). Rebuild mvc2dc.exe now so the PC port uses them?");
        s->rebuild_requested =
            !app->closing && !app_chain_running(app) && tkc_msg_yesno(app->tk, NULL, "C Code Edited", q.s);
        sb_free(&q);
    } else {
        char *st = bin_installed
            ? fmt("Saved C sources, patched PL%s_DAT.BIN, and kept backup '%s'.", s->HX, snap_name)
            : fmt("Saved C sources and kept backup '%s'; PL%s_DAT.BIN not installed.", snap_name, s->HX);
        app_set_status(app, st);
        free(st);
    }
    if (!app->closing && !app_chain_running(app)) measure_after_save(s, bin_installed);
}

static void follow_up(Save *s)
{
    if (s->rebuild_requested) app_on_rebuild_exe(s->app);
    if (s->measure_requested) app_start_measure(s->app, s->app->char_id);
}

static void save_body(Save *s)
{
    if (!preflight(s)) {
        if (!s->refusal_told) app_set_status(s->app, "Save refused; edits remain unsaved.");
        s->ok = false;
        return;
    }
    backup_list(s);
    snapshot(s);
    prepare_files(s);
    if (!app_source_baseline_matches(s->app)) util_die("Source or Save destination changed during preparation");
    write_src_stage(s);
    write_tables(s);
    write_overrides(s);
    write_rules_and_dat(s);
    prepare_journal(s);
    if (!app_source_baseline_matches(s->app)) util_die("Source or Save destination changed before publication");
    if (s->code_changed && !app_mark_rebuild_needed(s->app))
        util_die("Cannot persist rebuild-required state; source publication refused");
    publish_files(s);
    if ((s->code_changed || s->had_src_ops) && s->app->src_stage) {
        if (!src_stage_open(&s->next_stage, s->root, s->app->char_id, &s->perr)) die_stage_error(s);
    }
    if (s->had_src_ops) {
        prepare_editor_moves(s);
    }
    if (!finish_journal(s->journal)) save_die(s, fmt("Cannot commit Save journal: %s", s->journal));
    s->committed = true;
    (void)journal_clear(s->journal);
    install_saved_state(s);
    s->ok = true;
}

/* ---- the generation alone (a draft, app_drafts.c) ---- */

/* Save's destinations, each copied from root into the private mirror (a missing original is left missing), then every
 * writer of a Save on the mirror: no preflight, no backup, no journal, nothing published. */
static void generate_body(Save *s)
{
    App *app = s->app;
    s->dat_path = fmt("%s\\ports\\build-dist\\disc\\PL%s_DAT.BIN", s->root, s->HX);
    StrList all = app_save_targets(app, s->root);
    for (size_t i = 0; i < all.n; i++)
        if (!s->no_dat || !same_path(all.v[i], s->dat_path)) strlist_push(&s->files, all.v[i]);
    strlist_free(&all);
    s->ov_dir = move_catalog_override_dir(s->root);
    s->ov_path = move_catalog_override_path(s->ov_dir, app->char_id);
    if (!src_stage_open(&s->prepared, s->root, app->char_id, &s->perr)) die_stage_error(s);
    for (size_t i = 0; i < s->files.n; i++) {
        const char *p = s->files.v[i];
        char *rel = relative_path(s->root, p);
        bool exists;
        if (!rel || in_list(&s->rel, rel) || !ordinary_file(p, &exists)) {
            free(rel);
            save_die(s, fmt("Invalid Save destination: %s", p));
        }
        VEC_PUSH(&s->rel, rel);
        char *dst = util_path_join(s->prepared.mirror, rel);
        bool ok = ensure_parent(dst) && (!exists || CopyFileA(p, dst, FALSE));
        free(dst);
        if (!ok) save_die(s, fmt("Cannot prepare Save destination: %s", p));
    }
    write_src_stage(s);
    write_tables(s);
    write_overrides(s);
    write_rules_and_dat(s);
}

bool app_save_generate(App *app, const char *root, bool with_dat, AppSaveGen *out, char **err)
{
    memset(out, 0, sizeof *out);
    *err = NULL;
    if (!app || !app->char_data || !root) {
        *err = util_xstrdup("no character is loaded");
        return false;
    }
    Save *s = util_xcalloc(1, sizeof *s);
    s->app = app;
    s->root = root;
    s->no_dat = !with_dat;
    snprintf(s->hx, sizeof s->hx, "%02x", (unsigned)(app->char_id & 0xff));
    snprintf(s->HX, sizeof s->HX, "%02X", (unsigned)(app->char_id & 0xff));
    char *msg = NULL;
    bool ok = run_caught(generate_body, s, &msg);
    if (ok) {
        out->stage = s->prepared;
        memset(&s->prepared, 0, sizeof s->prepared);
        for (size_t i = 0; i < s->rel.n; i++) {
            char *p = util_path_join(out->stage.mirror, s->rel.v[i]);
            bool exists = false;
            if (ordinary_file(p, &exists) && exists) { /* a writer may make nothing (an empty override, no original) */
                char *rel = util_xstrdup(s->rel.v[i]);
                for (char *c = rel; *c; c++)
                    if (*c == '\\') *c = '/';
                VEC_PUSH(&out->rel, rel);
            }
            free(p);
        }
        out->code_changed = s->code_changed;
    } else {
        *err = msg ? msg : util_xstrdup("the generation failed");
        msg = NULL;
    }
    free(msg);
    save_free(s);
    free(s);
    return ok;
}

void app_save_gen_free(AppSaveGen *g)
{
    if (g->stage.repo_root) src_stage_close(&g->stage);
    strlist_free(&g->rel);
    memset(g, 0, sizeof *g);
}

bool app_save_all(App *app)
{
    if (!app->char_data) return false;
    if (app_measure_running(app)) {
        tkc_msg_error(app->tk, NULL, "Save",
                      "A measurement is running in the game folder. Wait for it to finish, then save.");
        app_set_status(app, "Save refused while measurement is running.");
        return false;
    }
    if (!app_mutation_begin(app, "Save")) return false;
    if (!app_save_recover(app)) {
        app_mutation_end(app);
        return false;
    }
    /* what this Save writes, against the saved files: to the Output pane (and its log file) now, and to the character's
     * file of saved changes once it succeeded (app_changes.c) */
    StrList records = app_changes_records(app);
    BalanceChangeVec balance = app_balance_doc_changes(app, &records); /* the same changes, for the balance document */
    if (records.n) {
        const AppChangeVec *changes = app_changes(app);
        StrBuf text;
        sb_init(&text);
        sb_printf(&text, "Saving %zu change%s:", changes->n, changes->n == 1 ? "" : "s");
        for (size_t i = 0; i < changes->n; i++) sb_printf(&text, "\n%s", changes->v[i].line);
        app_output_append(app, APP_OUT_STATUS, text.s);
        sb_free(&text);
    }
    Save *s = calloc(1, sizeof *s);
    if (!s) {
        app_mutation_end(app);
        util_die("MemoryError");
    }
    s->app = app;
    s->root = app->game_root ? app->game_root : app->repo_root;
    snprintf(s->hx, sizeof s->hx, "%02x", (unsigned)(app->char_id & 0xff));
    snprintf(s->HX, sizeof s->HX, "%02X", (unsigned)(app->char_id & 0xff));
    char *msg = NULL;
    bool done = run_caught(save_body, s, &msg);
    bool ok = done && s->ok;
    if (!done && s->journal_owned && !s->committed) {
        bool restored = s->published ? recover_journal(s->root, s->journal) : journal_clear(s->journal);
        char *body = fmt("%s\n\n%s", s0(msg), restored
                         ? "Nothing was saved. Your edits remain unsaved."
                         : "Save recovery is incomplete. Keep the journal and resolve the conflict before continuing.");
        tkc_msg_error(app->tk, NULL, "Save failed", body);
        free(body);
        app_set_status(app, restored ? "Save failed; edits remain unsaved." : "Save recovery required.");
    } else if (!done) {
        tkc_msg_error(app->tk, NULL, "Save failed", s0(msg));
        app_set_status(app, s->committed ? "Files saved; editor refresh failed. Reload before continuing." : "Save failed.");
    }
    free(msg);
    if (ok && !app_changes_note_saved(app, &records))
        app_report_error(app, "Saved, but the list of saved changes for the commit could not be written (%s).",
                         app->changes_dir ? app->changes_dir : "");
    if (ok) app_balance_doc_write(app, s->root, &balance); /* after the files; a failure is reported, the Save stands */
    balance_changes_free(&balance);
    strlist_free(&records);
    if (ok) {
        char *tail_error = NULL;
        if (!run_caught(tail, s, &tail_error)) {
            tkc_msg_error(app->tk, NULL, "Saved; follow-up failed", s0(tail_error));
            free(tail_error);
            s->rebuild_requested = s->measure_requested = false;
        }
    }
    app_mutation_end(app);
    if (ok) {
        char *follow_error = NULL;
        if (!run_caught(follow_up, s, &follow_error)) {
            tkc_msg_error(app->tk, NULL, "Saved; follow-up failed", s0(follow_error));
            free(follow_error);
        }
    }
    /* Reload, chosen in the refusal of an outside change: what the reload of the menu does, without its question */
    if (s->reload_requested) app_load_char(app, app->char_id, false);
    save_free(s);
    free(s);
    return ok;
}

/* the menu's and Ctrl+R's lambda: self.load_char(self.char_id, prompt_dirty=True) (app.py:967) */
void app_reload_character(App *app)
{
    app_load_char(app, app->char_id, true);
}

/* _on_close (app.py:5562-5594) */
static void close_body(Save *s)
{
    App *app = s->app;
    if (app_measure_running(app)) {
        tkc_msg_error(app->tk, NULL, "Measurement running", "Wait for the measurement to finish before closing.");
        return;
    }
    if (app_rebuild_running(app)) {
        tkc_msg_error(app->tk, NULL, "Rebuild running", "Wait for the rebuild to finish before closing.");
        return;
    }
    if (app_test_build_running(app) || app->test_prep) {
        tkc_msg_error(app->tk, NULL, "Test build running",
                      "Wait for Test in Game's temporary build to finish, or cancel it, before closing.");
        return;
    }
    if (app_mutation_busy(app) && !app->test_proc && !app_test_pending(app)) {
        app_set_status(app, "Wait for the active operation to finish before closing.");
        return;
    }
    StrList areas = app_unsaved_areas(app);
    bool save_first = false, keep_draft = false;
    if (areas.n) {
        StrBuf sb;
        sb_init(&sb);
        sb_puts(&sb, "Save changes before closing?\n\nUnsaved: ");
        for (size_t i = 0; i < areas.n; i++) {
            if (i) sb_puts(&sb, ", ");
            sb_puts(&sb, areas.v[i]);
        }
        sb_puts(&sb, ".");
        strlist_free(&areas);
        if (app->drafts_dir) /* the drafts (app_drafts.c): No keeps the unsaved changes */
            sb_puts(&sb, "\n\nYes: save, then close. No: close; the unsaved changes are kept as a draft and come back when "
                         "the character is loaded again (File > Discard Draft drops them). Cancel: keep editing.");
        char *list = app_changes_summary(app, 12); /* the first 12 lines of the Changes list (app_changes.c) */
        if (*list) sb_printf(&sb, "\n\n%s", list);
        free(list);
        TkcMsgResult res = tkc_msg_yesnocancel(app->tk, NULL, "Unsaved Changes", sb.s);
        sb_free(&sb);
        if (res != TKC_MSG_YES && res != TKC_MSG_NO) return;
        save_first = res == TKC_MSG_YES;
        keep_draft = !save_first && app->drafts_dir;
    } else {
        strlist_free(&areas);
    }
    app_stop_test_for_close(app);
    if (app->test_proc || app_test_pending(app)) {
        app_set_status(app, "Close refused: Test in Game recovery is still pending.");
        return;
    }
    if (app_mutation_busy(app)) {
        app_set_status(app, "Wait for the active operation to finish before closing.");
        return;
    }
    if (app_save_pending(app) && !app_save_recover(app)) return;
    if (save_first && !app_save_all(app)) return;
    if (keep_draft && !app_drafts_write_now(app) &&
        !tkc_msg_yesno(app->tk, NULL, "Draft not written",
                       "The draft of the unsaved changes could not be written (see the Output pane). Close anyway and "
                       "lose them?"))
        return;
    if (app_mutation_busy(app)) return;
    app_save_state(app);
    app_stop_play(app);
    if (app->progress_bar) TKC_TRY(app->tk, app->progress_bar, "stop"); /* its ttk timer would outlive the root */
    app_jobs_free(app);
    tkc_destroy(app->tk, ".");
}

void app_on_close(App *app)
{
    if (app->closing) return;
    app->closing = true;
    Save s = {.app = app};
    char *err = NULL;
    bool ok = run_caught(close_body, &s, &err);
    app->closing = false;
    if (!ok) {
        tkc_msg_error(app->tk, NULL, "Close failed", s0(err));
        free(err);
    }
}

void app_save_free(App *app)
{
    (void)app;
}
