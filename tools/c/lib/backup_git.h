/* backup_git: tools/move_editor/backup_git.py, the move editor's backups (an untouched `original/` baseline per character
 * and timestamped snapshots, each with a manifest of SHA-256 sums), its git helper (status, diff, log, commit groups and
 * commit) and the port rebuild helper.
 *
 * Every path and every text is UTF-8, and the files are reached through the wide Windows API, so a path outside the ANSI
 * code page works. A path is written as pathlib writes it on Windows: "/" becomes "\", empty and "." parts go, and a
 * part is joined to another as ntpath.join joins them (an absolute part replaces the path before it, "X:name" on another
 * drive replaces it too). The root is kept as given, normalised that way.
 *
 * Where the Python raises, the call returns false with a BackupGitErr that names the exception's class. Its text is the
 * Python's own (exact true) for the exceptions the module or the interpreter words (`Backup files missing: ...`,
 * AttributeError, TypeError, the git status RuntimeError); for an OSError it is the C's own text. The work done before
 * the failure stays done, as in the Python: the C keeps the Python's order of operations.
 *
 * Deliberate differences from the Python:
 *  - git runs without GIT_DIR, GIT_WORK_TREE, GIT_COMMON_DIR, GIT_INDEX_FILE and GIT_OBJECT_DIRECTORY in its environment
 *    (the Python passes them on, and inside a git hook GIT_DIR makes `git -C ROOT` act on another repository), and its
 *    standard input is NUL;
 *  - backup_git_commit_files commits only when `git -C ROOT rev-parse --show-toplevel` is ROOT itself (the same
 *    directory after both are resolved); otherwise it returns false with a message and runs neither `add` nor `commit`.
 *    The Python would commit to an enclosing repository when ROOT is a plain folder inside one;
 *  - a character's default backup (backup_git_default_char_files) also holds src/pl_com.c and src/pl_pds.c (the cancel
 *    rules, the reverse beat, chains, From rules and PDS), which the Python's list, written before those tables lived
 *    there, lacks;
 *  - the clock is a function pointer (default: the local time) and the build program is an argument (default "cmake"),
 *    so that the tests can fix both.
 * Limits, where the C stops with an error instead of guessing:
 *  - a manifest number beyond int64 or a lone surrogate escape (pyjson cannot hold them) gives NotImplementedError where
 *    the Python would read it;
 *  - an original baseline's old manifest whose "sha256" is a list of pairs with keys that are not strings gives
 *    NotImplementedError (the Python keeps int or None keys);
 *  - str() of a manifest value prints a non-ASCII character as it is unless it is in a table of the characters that
 *    str.isprintable() rejects (C1 controls, the Unicode spaces, the format characters, surrogates and private use); the
 *    Python's table also rejects unassigned code points;
 *  - path comparisons ignore case through CharLowerBuffW, which is Unicode's simple lowercase mapping; str.lower() uses
 *    the full mapping, which differs for a handful of characters (U+0130 and the like). */
#ifndef MVC2TOOLS_BACKUP_GIT_H
#define MVC2TOOLS_BACKUP_GIT_H

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "pyjson.h"
#include "util.h"

/* ---- errors ---- */

typedef struct {
    const char *type; /* the Python exception's class ("FileNotFoundError", "ValueError", ...), NULL for none */
    char *msg;        /* malloc'ed */
    bool exact;       /* msg is the Python's str(exception) byte for byte */
} BackupGitErr;

void backup_git_err_free(BackupGitErr *e);

/* ---- BackupManager ---- */

/* The clock: fills *now with the time that datetime.now() would give. */
typedef void (*BackupGitClock)(struct tm *now, void *ctx);

typedef struct {
    char *repo_root, *backup_root, *original_dir, *snapshots_dir;
    BackupGitClock clock; /* NULL: the local time */
    void *clock_ctx;
} BackupGitManager;

/* BackupInfo. char_id is the manifest's value as read (JSON null for None); files is a JSON array (of strings, except in
 * a hand-made manifest). */
typedef struct {
    char *backup_dir;
    char *kind, *timestamp, *label, *summary;
    PyJson *char_id;
    PyJson *files;
} BackupGitInfo;

typedef VEC(BackupGitInfo) BackupGitInfoList;

/* An optional character id: Python's Optional[int]. */
typedef struct {
    bool set;
    int64_t v;
} BackupGitCharId;

void backup_git_manager_init(BackupGitManager *m, const char *repo_root);
void backup_git_manager_free(BackupGitManager *m);
void backup_git_info_free(BackupGitInfo *info);
void backup_git_info_list_free(BackupGitInfoList *l);

/* pathlib's str(Path(a) / b), malloc'ed. */
char *backup_git_path_join(const char *a, const char *b);
/* pathlib's str(Path(p)), malloc'ed. */
char *backup_git_path_norm(const char *p);

/* default_char_files: the character's files that exist: its PLxx_DAT.BIN, its four data files, src/s_plXX.c, then the
 * game source files of the rule tables in the order of src_regions.h (src/pl_act.c, src/pl_bounce.c, src/pl_com.c,
 * src/pl_pds.c). The Python's list ends at pl_bounce.c; the last two are added here. */
StrList backup_git_default_char_files(const BackupGitManager *m, int64_t char_id);
/* ensure_original_backup(char_id, extra_files); extra may be NULL (None). */
bool backup_git_ensure_original_backup(const BackupGitManager *m, int64_t char_id, const StrList *extra, BackupGitInfo *out,
                                       BackupGitErr *err);
/* create_snapshot(char_id, label, summary, files); files NULL is None, an empty list is []. */
bool backup_git_create_snapshot(const BackupGitManager *m, BackupGitCharId char_id, const char *label, const char *summary,
                                const StrList *files, BackupGitInfo *out, BackupGitErr *err);
/* list_backups(char_id): the originals first, then the rest newest first. */
bool backup_git_list_backups(const BackupGitManager *m, BackupGitCharId char_id, BackupGitInfoList *out, BackupGitErr *err);
/* restore_backup(info): *restored gets the restored paths as the manifest lists them; *has_safety tells whether a safety
 * snapshot was taken, and *safety is it. On failure *restored and *safety are empty. */
bool backup_git_restore_backup(const BackupGitManager *m, const BackupGitInfo *info, StrList *restored, bool *has_safety,
                               BackupGitInfo *safety, BackupGitErr *err);

/* ---- GitManager ---- */

typedef struct {
    char *st, *path;
} BackupGitStatus;
typedef VEC(BackupGitStatus) BackupGitStatusList;

typedef struct {
    char *title, *msg;
    StrList paths;
} BackupGitGroup;
typedef VEC(BackupGitGroup) BackupGitGroupList;

void backup_git_status_list_free(BackupGitStatusList *l);
void backup_git_group_list_free(BackupGitGroupList *l);

/* is_repo(): git's rev-parse --is-inside-work-tree prints "true". Never fails. */
bool backup_git_is_repo(const char *repo_root);
/* get_status(): (xy, path) pairs of git status --porcelain=v1 -uall. A failing git gives RuntimeError. */
bool backup_git_get_status(const char *repo_root, BackupGitStatusList *out, BackupGitErr *err);
/* get_diff(rel_paths, max_chars); paths NULL or empty is None. *out is malloc'ed. */
bool backup_git_get_diff(const char *repo_root, const StrList *paths, int64_t max_chars, char **out, BackupGitErr *err);
/* get_recent_commits(limit). */
bool backup_git_get_recent_commits(const char *repo_root, int64_t limit, StrList *out, BackupGitErr *err);
/* suggest_commit_groups(status_items, active_char_id). Pure: no git. */
void backup_git_suggest_commit_groups(const BackupGitStatusList *items, BackupGitCharId active, BackupGitGroupList *out);
/* Generic commit_files for repositories without VERSION. Versioned repositories must use the explicit bump API.
 * *ok and *msg (malloc'ed) are the Python's (bool, str). Returns false for failure to run git. */
bool backup_git_commit_files(const char *repo_root, const StrList *paths, const char *message, bool *ok, char **msg,
                             BackupGitErr *err);
/* Requires a clean, tracked VERSION and an explicit MOD_VERSION_* bump kind (mod_version.h).
 * Commits the selected working-tree files plus VERSION, prefixes the subject and creates the version tag on
 * the exact new commit. Unrelated staged files remain staged. A pre-commit failure restores VERSION;
 * selected files prepared with git add may remain staged after failure.
 * a tag failure after commit leaves the commit intact and explicitly reports the partial outcome.
 * *ok is true only when both commit and tag succeed; *msg is owned by the caller. */
bool backup_git_commit_versioned(const char *repo_root, const StrList *paths, const char *message, int bump_kind,
                                 bool *ok, char **msg, BackupGitErr *err);

/* The 30-second limit of every git call (GitManager._run's timeout), in milliseconds. Tests may lower it. */
extern unsigned long backup_git_timeout_ms;

/* ---- rebuild_pc_port ---- */

/* rebuild_pc_port(repo_root): `cmake --build ROOT\ports\build`, then `cmake --install ROOT\ports\build --prefix
 * ROOT\ports\build-dist`, with C:\msys64\mingw32\bin first on the child's PATH. cmake is the program to run, NULL for
 * "cmake" (found through this process's PATH, as the Python finds it). *ok and *msg are the Python's (bool, str).
 * Returns false only where the Python raises (the program cannot be started). Never call it on a real root: the user
 * and other agents share ports/build. */
bool backup_git_rebuild_pc_port(const char *repo_root, const char *cmake, bool *ok, char **msg, BackupGitErr *err);
/* Test builds install into a private prefix before publishing any runtime files. */
bool backup_git_rebuild_pc_port_to(const char *repo_root, const char *cmake, const char *prefix,
                                   bool *ok, char **msg, BackupGitErr *err);
/* One line of a running child's output, without its newline; called on the thread that runs the child, while the child
 * runs: it must not die (util_die). */
typedef void (*BackupGitLineFn)(void *ctx, const char *line);
/* backup_git_rebuild_pc_port_to (prefix NULL: ROOT\ports\build-dist) with on_line (NULL: none) given each line of both
 * cmake runs' standard output and standard error as it comes; *msg still holds the failed run's whole text. */
bool backup_git_rebuild_pc_port_lines(const char *repo_root, const char *cmake, const char *prefix,
                                      BackupGitLineFn on_line, void *line_ctx, bool *ok, char **msg, BackupGitErr *err);
/* The phases backup_git_rebuild_pc_port_hooked reports. */
enum { BACKUP_GIT_BUILDING = 1, BACKUP_GIT_INSTALLING = 2 };
/* What a running rebuild tells its caller, and how the caller stops it; every member may be NULL. They are called on
 * the thread that runs the rebuild and must not die (util_die). */
typedef struct {
    BackupGitLineFn on_line; /* each line of both runs' output, as it comes */
    void *line_ctx;
    void (*on_phase)(void *ctx, int phase); /* before cmake --build (BUILDING) and before cmake --install (INSTALLING) */
    /* asked while cmake --build runs: true ends its process tree (a stopped ninja build is safe to run again).
     * Never asked during cmake --install, whose half-done copy would not be safe. */
    bool (*should_stop)(void *ctx);
    void *ctx; /* on_phase's and should_stop's */
} BackupGitRebuildHooks;
/* backup_git_rebuild_pc_port_lines with hooks (NULL: none). A build stopped through should_stop gives true with *ok
 * false, *cancelled true and *msg "cmake --build was cancelled."; cancelled may be NULL. */
bool backup_git_rebuild_pc_port_hooked(const char *repo_root, const char *cmake, const char *prefix,
                                       const BackupGitRebuildHooks *hooks, bool *ok, bool *cancelled, char **msg,
                                       BackupGitErr *err);

/* ---- the command line of backup_tool ---- */

/* backup_tool's commands (see cmd/backup_tool.c) on argv, which holds the arguments after the program's name, as UTF-8.
 * The result goes to out in the program's fixed text form, the usage line to errout. Returns the exit code: 0, 1 after
 * an error of the call (printed as "error: CLASS", with ": MESSAGE" when the message is the Python's own), 2 on bad
 * usage. The tests run the comparison's commands through it. */
int backup_git_cli(int argc, char **argv, StrBuf *out, StrBuf *errout);

#endif
