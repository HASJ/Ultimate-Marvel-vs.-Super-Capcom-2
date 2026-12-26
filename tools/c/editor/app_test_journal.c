#include "app_test_journal.h"
#include "input_log.h"
#include "sha256.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

struct AppTestBackup {
    char *root, *dir;
    StrList paths;
    IntVec states; /* '+' original exists, '-' absent, '=' already restored */
    StrList hashes; /* SHA-256 of existing original, or '-' for absence */
    StrList replacements; /* exact bytes permitted to exist after publication */
};

static char *full(const char *p)
{
    char buf[MAX_PATH * 4];
    DWORD n = GetFullPathNameA(p, (DWORD)sizeof buf, buf, NULL);
    return n && n < sizeof buf ? util_xstrdup(buf) : NULL;
}

static bool stat_path(const char *path, DWORD *attr)
{
    *attr = GetFileAttributesA(path);
    if (*attr != INVALID_FILE_ATTRIBUTES) return true;
    DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}

/* Refuse aliases/reparse points below the chosen root. */
static bool safe_path(const char *root, const char *path)
{
    size_t n = strlen(root);
    if (strlen(path) <= n || _strnicmp(root, path, n) || path[n] != '\\') return false;
    char *tmp = util_xstrdup(path);
    bool ok = true;
    for (char *s = tmp + n + 1; ; s++) {
        if (*s && *s != '\\') continue;
        char c = *s;
        *s = 0;
        DWORD a;
        ok = stat_path(tmp, &a) &&
             (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_REPARSE_POINT));
        *s = c;
        if (!ok || !c) break;
    }
    free(tmp);
    return ok;
}

static bool allowed(const TestJournal *j, const char *p)
{
    size_t n = strlen(j->root);
    if (strlen(p) <= n || !safe_path(j->root, p)) return false;
    const char *rel = p + n + 1;
    return !strpbrk(rel, "\r\n:") &&
           (!_strnicmp(rel, "src\\", 4) || !_strnicmp(rel, "include\\", 8) ||
            !_strnicmp(rel, "ports\\build-dist\\", 17));
}

char *test_journal_path(const App *app)
{
    const char *root = app->game_root ? app->game_root : app->repo_root;
    return util_path_join(app->test_temp_parent ? app->test_temp_parent : root,
                          app->test_temp_parent ? "mvc2_test_pending" : "backups/move_editor/test_pending");
}

bool test_journal_pending(const App *app)
{
    char *p = test_journal_path(app);
    DWORD a;
    input_log_note_read(p);
    bool pending = !stat_path(p, &a) || a != INVALID_FILE_ATTRIBUTES;
    free(p);
    return pending;
}

static char *payload(const TestJournal *j, size_t i)
{
    char name[64];
    snprintf(name, sizeof name, "old.%zu", i);
    return util_path_join(j->dir, name);
}

static bool flush(const char *p)
{
    HANDLE h = CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;
    bool ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return ok;
}

static bool publish_manifest(const TestJournal *j)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < j->paths.n; i++)
        sb_printf(&sb, "%c%s %s %s\n", (int)j->states.v[i], j->hashes.v[i], j->replacements.v[i],
                  j->paths.v[i] + strlen(j->root) + 1);
    char hash[65];
    sha256_hex_of(sb.s ? sb.s : "", sb.len, hash);
    StrBuf envelope;
    sb_init(&envelope);
    sb_printf(&envelope, "MVC2-TEST-3 %s\n", hash);
    if (sb.len) sb_putn(&envelope, sb.s, sb.len);
    char *tmp = util_path_join(j->dir, "manifest.tmp");
    char *dst = util_path_join(j->dir, "manifest");
    bool ok = util_write_bytes(tmp, envelope.s, envelope.len) && flush(tmp) &&
              MoveFileExA(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(tmp);
    free(dst);
    sb_free(&sb);
    sb_free(&envelope);
    return ok;
}

static bool ordinary(const char *p, bool *exists)
{
    DWORD a;
    if (!stat_path(p, &a)) return false;
    *exists = a != INVALID_FILE_ATTRIBUTES;
    return !*exists || !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
}

static bool load_manifest(TestJournal *j)
{
    char *p = util_path_join(j->dir, "manifest");
    bool exists;
    bool ok = ordinary(p, &exists);
    if (!ok || !exists) {
        free(p);
        return false; /* A missing manifest is not proof that the originals are expendable. */
    }
    size_t len = 0;
    unsigned char *bytes = util_read_bytes(p, &len);
    free(p);
    if (!bytes) return false;
    const char prefix[] = "MVC2-TEST-3 ";
    size_t head = sizeof prefix - 1 + 64 + 1;
    char digest[65];
    if (len < head || memcmp(bytes, prefix, sizeof prefix - 1) || bytes[head - 1] != '\n') {
        free(bytes);
        return false;
    }
    sha256_hex_of(bytes + head, len - head, digest);
    if (memcmp(bytes + sizeof prefix - 1, digest, 64)) {
        free(bytes);
        return false;
    }
    size_t at = head;
    while (at < len && ok) {
        unsigned char *end = memchr(bytes + at, '\n', len - at);
        if (!end || end <= bytes + at + 1 || memchr(bytes + at, 0, (size_t)(end - bytes - at))) {
            ok = false;
            break;
        }
        int state = bytes[at];
        unsigned char *sep = memchr(bytes + at + 1, ' ', (size_t)(end - bytes - at - 1));
        if (!sep || sep + 1 == end) { ok = false; break; }
        char *hash = util_xstrndup((char *)bytes + at + 1, (size_t)(sep - bytes - at - 1));
        bool hashed = strlen(hash) == 64 && strspn(hash, "0123456789abcdef") == 64;
        unsigned char *sep2 = memchr(sep + 1, ' ', (size_t)(end - sep - 1));
        if (!sep2 || sep2 + 1 == end) { free(hash); ok = false; break; }
        char *replacement = util_xstrndup((char *)sep + 1, (size_t)(sep2 - sep - 1));
        bool replacement_valid = !strcmp(replacement, "-") ||
            (strlen(replacement) == 64 && strspn(replacement, "0123456789abcdef") == 64);
        char *rel = util_xstrndup((char *)sep2 + 1, (size_t)(end - sep2 - 1));
        char *joined = util_path_join(j->root, rel);
        char *path = full(joined);
        /* Require the recorded spelling to be exactly root-relative, not a traversal. */
        ok = replacement_valid && path && allowed(j, path) && !_stricmp(rel, path + strlen(j->root) + 1) &&
             ((state == '+' && hashed) || (state == '-' && !strcmp(hash, "-")) ||
              (state == '=' && (hashed || !strcmp(hash, "-"))));
        for (size_t i = 0; ok && i < j->paths.n; i++)
            if (!_stricmp(j->paths.v[i], path)) ok = false;
        if (ok) {
            strlist_push(&j->paths, path);
            VEC_PUSH(&j->states, state);
            strlist_push(&j->hashes, hash);
            strlist_push(&j->replacements, replacement);
        }
        free(path);
        free(joined);
        free(rel);
        free(hash);
        free(replacement);
        at = (size_t)(end - bytes) + 1;
    }
    free(bytes);
    return ok;
}

void test_journal_free(TestJournal *j)
{
    if (!j) return;
    free(j->root);
    free(j->dir);
    strlist_free(&j->paths);
    VEC_FREE(&j->states);
    strlist_free(&j->hashes);
    strlist_free(&j->replacements);
    free(j);
}

/* An interrupted initialization cannot have published any replacement. Keep
 * the incomplete directory outside the pending name until its manifest is
 * durable; never remove a pre-existing pending directory or staging alias. */
static bool create_journal(TestJournal *j)
{
    char *pending = j->dir;
    char *parent = util_xstrdup(pending);
    char *slash = strrchr(parent, '\\');
    if (slash) *slash = 0;
    bool ok = slash && util_mkdirs(parent);
    free(parent);
    if (!ok) return false;
    StrBuf staging;
    sb_init(&staging);
    sb_printf(&staging, "%s.initializing.%lu.%llu", pending,
              (unsigned long)GetCurrentProcessId(), (unsigned long long)GetTickCount64());
    j->dir = staging.s;
    ok = CreateDirectoryA(j->dir, NULL) != 0;
    if (ok) {
        ok = publish_manifest(j) && MoveFileExA(j->dir, pending, MOVEFILE_WRITE_THROUGH);
        /* On failure, preserve any partial staging evidence. No live file
         * could have been changed, and another attempt uses a fresh name. */
    }
    j->dir = pending;
    sb_free(&staging);
    return ok;
}

TestJournal *test_journal_open(const App *app, bool create)
{
    TestJournal *j = util_xcalloc(1, sizeof *j);
    j->root = full(app->game_root ? app->game_root : app->repo_root);
    char *p = test_journal_path(app);
    j->dir = full(p);
    free(p);
    DWORD a;
    bool ok = j->root && j->dir &&
              (app->test_temp_parent || safe_path(j->root, j->dir)) && stat_path(j->dir, &a);
    if (ok && create) {
        ok = a == INVALID_FILE_ATTRIBUTES && create_journal(j);
    } else if (ok) {
        ok = a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) &&
             !(a & FILE_ATTRIBUTE_REPARSE_POINT) && load_manifest(j);
    }
    if (!ok) {
        test_journal_free(j);
        return NULL;
    }
    return j;
}

const char *test_journal_dir(const TestJournal *j) { return j->dir; }

void test_journal_record(TestJournal *j, const char *path)
{
    char *p = full(path);
    bool exists;
    if (!p || !allowed(j, p) || !ordinary(p, &exists)) {
        free(p);
        util_die("Unsafe temporary test destination: %s", path);
    }
    for (size_t i = 0; i < j->paths.n; i++) {
        if (!_stricmp(p, j->paths.v[i])) {
            free(p);
            if (j->states.v[i] == '=') util_die("Temporary test attempted to rewrite a restored file");
            return;
        }
    }
    char hash[65] = "-";
    if (exists) {
        char *old = payload(j, j->paths.n);
        bool ok = CopyFileA(p, old, TRUE) && flush(old) && sha256_file(old, hash, NULL);
        free(old);
        if (!ok) {
            free(p);
            util_die("Cannot durably back up %s", path);
        }
    }
    strlist_push(&j->paths, p);
    free(p);
    VEC_PUSH(&j->states, exists ? '+' : '-');
    strlist_push(&j->hashes, hash);
    strlist_push(&j->replacements, hash);
    if (!publish_manifest(j)) util_die("Cannot publish temporary test recovery manifest");
}

static bool ensure_parent(const char *p)
{
    char *dir = util_xstrdup(p);
    char *slash = strrchr(dir, '\\');
    if (slash) *slash = 0;
    bool ok = slash && util_mkdirs(dir);
    free(dir);
    return ok;
}

static bool hash_matches(const char *p, const char *expected)
{
    bool exists;
    char hash[65];
    if (!ordinary(p, &exists)) return false;
    if (!strcmp(expected, "-")) return !exists;
    return exists && sha256_file(p, hash, NULL) && !strcmp(hash, expected);
}

static size_t journal_index(TestJournal *j, const char *path)
{
    char *p = full(path);
    size_t i = 0;
    for (; p && i < j->paths.n; i++) if (!_stricmp(p, j->paths.v[i])) break;
    free(p);
    if (i >= j->paths.n) util_die("Temporary test destination not recorded: %s", path);
    return i;
}

void test_journal_replace(TestJournal *j, const char *from, const char *to)
{
    test_journal_record(j, to);
    size_t i = journal_index(j, to);
    char *tmp = util_path_join(j->dir, "publish.tmp");
    bool exists;
    char hash[65];
    /* Only a first replacement is permitted; never authorize loss of an intervening edit. */
    bool ok = ordinary(tmp, &exists) && (!exists || DeleteFileA(tmp)) &&
              ensure_parent(to) && CopyFileA(from, tmp, TRUE) && flush(tmp) && sha256_file(tmp, hash, NULL) &&
              !strcmp(j->hashes.v[i], j->replacements.v[i]) && hash_matches(to, j->hashes.v[i]);
    if (ok) {
        free(j->replacements.v[i]);
        j->replacements.v[i] = util_xstrdup(hash);
        ok = publish_manifest(j) && allowed(j, j->paths.v[i]) && hash_matches(to, j->hashes.v[i]) &&
             MoveFileExA(tmp, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
    free(tmp);
    if (!ok) util_die("Could not publish temporary test file %s", to);
}

static bool restore_one(TestJournal *j, size_t i, bool source)
{
    const char *p = j->paths.v[i];
    bool exists, ok = allowed(j, p) && ordinary(p, &exists);
    if (!ok) return false;
    if (hash_matches(p, j->hashes.v[i])) return true;
    if (!hash_matches(p, j->replacements.v[i])) return false; /* external edit: preserve both copies */
    if (j->states.v[i] == '-') return !exists || DeleteFileA(p);
    char *old = payload(j, i);
    char *tmp = util_path_join(j->dir, "restore.tmp");
    bool old_exists, tmp_exists;
    char hash[65];
    ok = ordinary(old, &old_exists) && old_exists && sha256_file(old, hash, NULL) &&
         !strcmp(hash, j->hashes.v[i]) && ordinary(tmp, &tmp_exists) &&
         (!tmp_exists || DeleteFileA(tmp)) && ensure_parent(p) &&
         CopyFileA(old, tmp, TRUE) && flush(tmp);
    if (ok && source) {
        /* Restoring the old timestamp could make a later incremental build reuse
         * object files compiled against the temporary edits. */
        HANDLE h = CreateFileA(tmp, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        FILETIME now;
        GetSystemTimeAsFileTime(&now);
        ok = h != INVALID_HANDLE_VALUE && SetFileTime(h, NULL, NULL, &now);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }
    if (ok) ok = hash_matches(p, j->replacements.v[i]) &&
                 MoveFileExA(tmp, p, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    free(old);
    free(tmp);
    return ok;
}

/* the recorded file's index; j->paths.n when path is not recorded */
static size_t recorded(const TestJournal *j, const char *path)
{
    char *p = full(path);
    size_t i = 0;
    for (; p && i < j->paths.n; i++) if (!_stricmp(p, j->paths.v[i])) break;
    if (!p) i = j->paths.n;
    free(p);
    return i;
}

char *test_journal_original(const TestJournal *j, const char *path)
{
    size_t i = recorded(j, path);
    return i < j->paths.n && j->states.v[i] == '+' ? payload(j, i) : NULL;
}

typedef enum { REPUBLISHED, REPUBLISH_BUSY, REPUBLISH_EDITED, REPUBLISH_UNREADABLE } Republish;

static Republish republish_once(TestJournal *j, size_t i, const char *from)
{
    const char *to = j->paths.v[i];
    bool exists;
    char now[65] = "-", next[65];
    if (!ordinary(to, &exists) || (exists && !sha256_file(to, now, NULL))) return REPUBLISH_BUSY;
    if (strcmp(now, j->hashes.v[i]) && strcmp(now, j->replacements.v[i])) return REPUBLISH_EDITED;
    if (!sha256_file(from, next, NULL)) return REPUBLISH_UNREADABLE;
    if (!strcmp(now, next) && !strcmp(j->replacements.v[i], next)) return REPUBLISHED;
    /* The manifest permits the original and one replacement, so the original goes back before the replacement is
     * changed: a crash at any step leaves a file the restore accepts. */
    if (!restore_one(j, i, false)) return REPUBLISH_BUSY;
    char *tmp = util_path_join(j->dir, "publish.tmp");
    bool tmp_exists;
    bool ok = ordinary(tmp, &tmp_exists) && (!tmp_exists || DeleteFileA(tmp)) && ensure_parent(to) &&
              CopyFileA(from, tmp, TRUE) && flush(tmp);
    if (ok) {
        free(j->replacements.v[i]);
        j->replacements.v[i] = util_xstrdup(next);
        ok = publish_manifest(j) && allowed(j, to) &&
             MoveFileExA(tmp, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
    free(tmp);
    return ok ? REPUBLISHED : REPUBLISH_BUSY;
}

bool test_journal_republish(TestJournal *j, const char *from, const char *to, unsigned retry_ms, char **error)
{
    *error = NULL;
    size_t i = recorded(j, to);
    StrBuf why;
    sb_init(&why);
    if (i >= j->paths.n || j->states.v[i] == '=') {
        sb_printf(&why, "%s is not one of the running test's files", to);
        *error = sb_take(&why);
        return false;
    }
    ULONGLONG t0 = GetTickCount64();
    for (;;) {
        Republish r = republish_once(j, i, from);
        if (r == REPUBLISHED) {
            sb_free(&why);
            return true;
        }
        if (r == REPUBLISH_BUSY && GetTickCount64() - t0 < retry_ms) {
            Sleep(50);
            continue;
        }
        if (r == REPUBLISH_EDITED) sb_printf(&why, "%s was changed outside the editor, so it is left as it is", to);
        else if (r == REPUBLISH_UNREADABLE) sb_printf(&why, "cannot read %s", from);
        else sb_printf(&why, "Windows refused to replace %s for %u s (another program holds it open)", to,
                       retry_ms / 1000);
        *error = sb_take(&why);
        return false;
    }
}

/* Only the journal's private directory is removed. Never recurse into a reparse point. */
static bool remove_tree(const char *dir)
{
    char *pat = util_path_join(dir, "*");
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat, &fd);
    free(pat);
    bool ok = true;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char *p = util_path_join(dir, fd.cFileName);
            bool child = false;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) child = remove_tree(p);
                else child = DeleteFileA(p) != 0;
            }
            ok = child && ok;
            free(p);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    } else if (GetLastError() != ERROR_FILE_NOT_FOUND) ok = false;
    return ok && RemoveDirectoryA(dir);
}

bool test_journal_restore(TestJournal *j, bool sources_only, char **error)
{
    if (error) *error = NULL;
    bool ok = true;
    for (size_t i = 0; i < j->paths.n; i++) {
        int state = (int)j->states.v[i];
        const char *rel = j->paths.v[i] + strlen(j->root) + 1;
        bool source = !_strnicmp(rel, "src\\", 4) || !_strnicmp(rel, "include\\", 8);
        if (state == '=' || (sources_only && !source)) continue;
        if (restore_one(j, i, source)) {
            j->states.v[i] = '=';
            if (publish_manifest(j)) continue;
            j->states.v[i] = state;
        }
        if (error && !*error) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "Could not restore %s; originals retained in %s", j->paths.v[i], j->dir);
            *error = sb_take(&sb);
        }
        ok = false;
    }
    if (ok && !sources_only) {
        /* Retire atomically before deletion: a crash in cleanup must not make a
         * fully restored journal appear unresolved on restart. */
        StrBuf done;
        sb_init(&done);
        sb_printf(&done, "%s.completed.%lu.%llu", j->dir, (unsigned long)GetCurrentProcessId(),
                  (unsigned long long)GetTickCount64());
        ok = MoveFileExA(j->dir, done.s, MOVEFILE_WRITE_THROUGH) != 0;
        if (ok) {
            /* Only discard the known editor-created payloads and private install. */
            char *install = util_path_join(done.s, "installed");
            DWORD attr;
            if (stat_path(install, &attr) && attr != INVALID_FILE_ATTRIBUTES &&
                (attr & FILE_ATTRIBUTE_DIRECTORY) && !(attr & FILE_ATTRIBUTE_REPARSE_POINT)) remove_tree(install);
            free(install);
            for (size_t i = 0; i < j->paths.n; i++) {
                char name[64];
                snprintf(name, sizeof name, "old.%zu", i);
                char *path = util_path_join(done.s, name);
                DeleteFileA(path);
                free(path);
            }
            const char *files[] = {"manifest", "manifest.tmp", "publish.tmp", "restore.tmp", "page.tmp", "dat.tmp",
                                   "push_page.tmp", "push_dat.tmp"};
            for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
                char *path = util_path_join(done.s, files[i]);
                DeleteFileA(path);
                free(path);
            }
            RemoveDirectoryA(done.s); /* preserve unknown additions; no longer pending */
        } else if (error) *error = util_xstrdup("Files restored, but temporary test journal retirement failed.");
        sb_free(&done);
    }
    return ok;
}
