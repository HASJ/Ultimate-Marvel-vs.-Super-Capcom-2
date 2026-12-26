/* Repository-wide writer exclusion. Windows kernel object lifetime provides crash release.
 * Directory identity (rather than path spelling) also handles case, relative paths and aliases. */
#include "app.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "input_log.h"

static HANDLE lock_root(const char *root)
{
    HANDLE dir = CreateFileA(root, FILE_READ_ATTRIBUTES,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (dir == INVALID_HANDLE_VALUE) return NULL;
    BY_HANDLE_FILE_INFORMATION id;
    BOOL ok = GetFileInformationByHandle(dir, &id);
    CloseHandle(dir);
    if (!ok) return NULL;
    char name[128];
    snprintf(name, sizeof name, "Global\\mvc2-move-editor-%08lx-%08lx-%08lx",
             (unsigned long)id.dwVolumeSerialNumber, (unsigned long)id.nFileIndexHigh,
             (unsigned long)id.nFileIndexLow);
    HANDLE mutex = CreateMutexA(NULL, FALSE, name);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return NULL;
    }
    return mutex;
}

bool app_repository_lock(App *app)
{
    if (app->repo_lock || app->mutation_operation) return false;
    app->repo_lock = lock_root(app->repo_root);
    if (!app->repo_lock) return false;
    app->repo_lock_session = true;
    return true;
}

void app_repository_unlock(App *app)
{
    if (app->repo_lock) CloseHandle((HANDLE)app->repo_lock);
    app->repo_lock = NULL;
    app->repo_lock_session = false;
    app->mutation_operation = NULL;
}

bool app_mutation_busy(const App *app)
{
    return app->mutation_operation != NULL;
}

bool app_mutation_begin(App *app, const char *operation)
{
    if (app->mutation_operation) {
        char status[192];
        snprintf(status, sizeof status, "%s refused: %s is still active.", operation, app->mutation_operation);
        app_set_status(app, status);
        return false;
    }
    if (!app->repo_lock) {
        app->repo_lock = lock_root(app->game_root ? app->game_root : app->repo_root);
        if (!app->repo_lock) {
            app_set_status(app, "Repository is in use by another editor, or its lock could not be acquired.");
            return false;
        }
    }
    if (strcmp(operation, "Save") && app_save_pending(app)) {
        app_set_status(app, "Recover the interrupted Save before starting another operation.");
        if (!app->repo_lock_session) app_repository_unlock(app);
        return false;
    }
    if (strcmp(operation, "Test") && app_test_pending(app)) {
        app_set_status(app, "Restore the interrupted Test in Game before starting another operation.");
        if (!app->repo_lock_session) app_repository_unlock(app);
        return false;
    }
    app->mutation_operation = operation;
    app_keep_clear(app); /* an operation that writes the repository: nothing kept before it is trusted after it */
    return true;
}

void app_mutation_end(App *app)
{
    app_keep_clear(app);
    app->mutation_operation = NULL;
    if (!app->repo_lock_session) app_repository_unlock(app);
}

void app_note_sources_saved(App *app)
{
    app->source_generation++;
    app_keep_clear(app);
}

/* Persist a conservative invalidation before publishing source files or starting
 * a nontransactional install. A failed build or editor crash never makes an
 * older runtime look current merely because the counters reset on restart. */
static char *rebuild_marker(const App *app)
{
    return util_path_join(app->game_root ? app->game_root : app->repo_root,
                          "backups/move_editor/rebuild_required");
}

static bool safe_marker_parent(const App *app)
{
    const char *root = app->game_root ? app->game_root : app->repo_root;
    const char *dirs[] = {"backups", "backups/move_editor"};
    for (size_t i = 0; i < 2; i++) {
        char *p = util_path_join(root, dirs[i]);
        input_log_note_read(p);
        DWORD a = GetFileAttributesA(p), e = GetLastError();
        free(p);
        if (a == INVALID_FILE_ATTRIBUTES) {
            if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return false;
        } else if (!(a & FILE_ATTRIBUTE_DIRECTORY) || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
    }
    return true;
}

bool app_rebuild_needed(const App *app)
{
    if (app->source_generation != app->built_generation) return true;
    if (!safe_marker_parent(app)) return true;
    char *p = rebuild_marker(app);
    input_log_note_read(p);
    DWORD a = GetFileAttributesA(p), e = GetLastError();
    free(p);
    return a != INVALID_FILE_ATTRIBUTES || (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND);
}

bool app_mark_rebuild_needed(const App *app)
{
    if (!safe_marker_parent(app)) return false;
    char *dir = util_path_join(app->game_root ? app->game_root : app->repo_root, "backups/move_editor");
    bool ok = util_mkdirs(dir) && safe_marker_parent(app);
    free(dir);
    if (!ok) return false;
    char *p = rebuild_marker(app);
    DWORD a = GetFileAttributesA(p);
    ok = a == INVALID_FILE_ATTRIBUTES || !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT));
    HANDLE h = ok ? CreateFileA(p, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                                FILE_FLAG_WRITE_THROUGH, NULL) : INVALID_HANDLE_VALUE;
    free(p);
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = FlushFileBuffers(h) != 0;
    CloseHandle(h);
    return ok;
}

bool app_clear_rebuild_needed(const App *app)
{
    if (!safe_marker_parent(app)) return false;
    char *p = rebuild_marker(app);
    DWORD a = GetFileAttributesA(p), e = GetLastError();
    bool ok = a == INVALID_FILE_ATTRIBUTES ? (e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND) :
        !(a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) && DeleteFileA(p);
    free(p);
    return ok;
}
