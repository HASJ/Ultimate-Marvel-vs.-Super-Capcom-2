/* editor_data: tools/move_editor/editor_data.py, the movelist pipeline's view of one character built from the move editor's
 * in-memory data. gen_movelists turns a character into a page of rows; this module builds the same rows from the editor's
 * CharSourceData, so the editor can list every move the page lists and compute a move's frame data again after each edit
 * (editor_data_live_row) without touching the files on disk.
 *
 *     CharSourceData cd;  c_data_load_character(root, 0x00, &cd, &err);       what the editor holds
 *     McCatalog *cat = move_catalog_build_catalog(root, 0x00, NULL, true, NULL, odir, &err);
 *     EdMoves moves = {0};  editor_data_build_editor_moves(root, 0x00, &cd, cat, NULL, NULL, &moves, &err);
 *     FdPlDatCharData pl;  editor_data_pl_data_from_char(&cd, &pl);           again after an edit
 *     GenRow row;  editor_data_live_row(root, &pl, &moves.v[0], editor_data_ref_damage(root, &err), editor_data_bounce_rules(root),
 *                                       &row, &err);
 *     const GenMeasured *m = editor_data_measured_get(editor_data_load_measured(root), 0x00, moves.v[0].move_id);
 *
 *     editor_data_measure_and_sync(root, 0x00, on_line, ctx, 900000, &msg);   re-measure in game (a worker thread)
 *     EdMlBackup b;  editor_data_write_temp_ml(root, 0x00, &cd, NULL, NULL, NULL, NULL, &b, &err);
 *     ...
 *     editor_data_restore_ml(&b, &err);  editor_data_backup_free(&b);
 *
 * The page rows come from gen_build_page and gen_build_refill (gen_build.h), the measured results from gen_merge, the page
 * text from gen_render and gen_outputs: all called in this process. measure_and_sync runs the two programs
 * tools/c/build/gen_movelists.exe and measure_movelists.exe as hidden child processes (editor_data_run.c).
 *
 * The program calls calc_root_set(root) before building a row, as gen_movelists does (the timing answers read the repo).
 *
 * Conventions, as in move_catalog.h: strings are malloc'ed and owned by the structure that holds them; a Python Optional[str]
 * is NULL, an Optional[int] a GenOptionalInt, an Optional[bool] an int that is MC_NONE, 0 or 1. Where the Python raises, the C
 * returns false with a malloc'ed message in *err ("ValueError: ..." for the one ValueError the module raises itself, the
 * builder's own text for an error of gen_build_page or gen_build_refill).
 *
 * Differences from the Python, none of which changes a row, a page or a file:
 *   - pl_data_from_char copies the character's frame boxes and hit rows (frame_data_from_char_data copies, see frame_data.h),
 *     where the Python's view shares them: call it again after an edit, as the Python's docstring says to.
 *   - live_row takes the repository root: the Python's gen_movelists.refill reads the sources under its module-wide
 *     SRC_ROOT, which is the tree gen_movelists.py is in.
 *   - The caches (ref_damage, bounce_rules, load_measured) are keyed by the full path of the root (GetFullPathNameA, with
 *     backslashes, as str(Path.resolve()) prints it on Windows), the Python's by Path.resolve(). Every pointer they return
 *     stays valid until editor_data_clear_caches, also after calls for other roots; a table load_measured gave stays valid
 *     when it is reloaded or dropped (the Python's
 *     dict lives on while a caller holds it); editor_data_clear_caches frees them all.
 *   - measure_and_sync: the Python lets an exception of Popen out (a program that exists but cannot start); the C returns
 *     false with "cannot start <program>: <reason>". The program is found by editor_data_tool_argv, which the tests replace
 *     (editor_data_set_tool_argv), as the Python tests replace _tool_argv. Where the Python lets an OSError of mkdir or
 *     copyfile out (the page's folder in the game folder, the copy), the C returns false with "OSError: ..." in *msg. The
 *     gen_movelists run before the measure is `--changed --chars XX` (the characters whose inputs changed, and XX), where the
 *     Python runs the full generation; the pages are the same.
 *   - run_streaming at the timeout: the Python's timer kills the child alone, so a process the child started that holds the
 *     pipe (the game measure_movelists starts) keeps reading waiting and stays running. The C runs the child in a job object
 *     and ends the whole job at the timeout: the reading ends and no process of the tree is left. Without a timeout nothing
 *     is ended, as in the Python.
 *   - write_temp_ml and restore_ml: an OSError of the Python (which app.py catches, and goes on restoring PLXX_DAT.BIN and
 *     the program) is false with "OSError: ..." in *err. write_temp_ml puts the old bytes back (or removes the new file)
 *     when the write failed after the file was opened, best effort; restore_ml is false when the file to remove exists and
 *     cannot be removed.
 *   - The measured tables (load_measured, measured_cached, the drop measure_and_sync makes on its worker thread,
 *     clear_caches) are behind one lock, as measure_and_sync runs on another thread than the window. clear_caches is not
 *     called while a measure_and_sync runs (it frees the other caches without a lock).
 *   - The {(char_id, move_id): Measured} dict is an EdMeasuredTable: the results in the dict's order (a key's first place), each
 *     with the last value read for its key. */
#ifndef MVC2TOOLS_EDITOR_DATA_H
#define MVC2TOOLS_EDITOR_DATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "c_data.h"
#include "frame_data.h"
#include "gen_page.h"
#include "move_catalog.h"
#include "pyjson.h"
#include "state_groups.h"
#include "util.h"

#define EDITOR_DATA_N_CATEGORIES 8
/* CATEGORIES, in order: "Normals", "Command Normals", "Target Combos", "Throws", "Specials", "Follow-ups", "Hypers", "Assists". */
extern const char *const editor_data_categories[EDITOR_DATA_N_CATEGORIES];
/* CATEGORIES.index(category): -1 when it is not one. */
int editor_data_category_index(const char *category);

/* ---- the data the rows are computed against ---- */

/* pl_data_from_char(cd): the frame-data view of the editor's character (copies, see above). *out is overwritten. */
void editor_data_pl_data_from_char(const CharSourceData *cd, FdPlDatCharData *out);
/* ref_damage(root): Ryu's hitstun by damage animation (PL00_DAT.BIN), cached. NULL with *err when PL00_DAT.BIN cannot be loaded
 * (the Python raises there). The map stays valid until editor_data_clear_caches. */
const FdI64Map *editor_data_ref_damage(const char *repo_root, char **err);
/* bounce_rules(root): the rules of src/pl_bounce.c, cached (none when the file is missing); valid until editor_data_clear_caches. */
const BounceVec *editor_data_bounce_rules(const char *repo_root);

typedef struct {
    GenMeasurements items; /* one per (char_id, move_id), in the dict's order */
    StrMap index;          /* "<char_id hex>\t<move_id>" -> SmapVal.i index into items */
} EdMeasuredTable;
/* load_measured(root): {(char_id, move_id): Measured} from tools/movelist_measured/, re-read only when a file is added, removed
 * or changed (name, modification time in 100 ns, size). Never NULL: an empty table when the folder is missing or has no file
 * (that table is not cached, as in the Python). The program stops on a file whose first line is not MVC2MRES 1 (the Python's
 * ValueError, which no caller catches). */
const EdMeasuredTable *editor_data_load_measured(const char *repo_root);
/* table.get((char_id, move_id)): NULL when absent. */
const GenMeasured *editor_data_measured_get(const EdMeasuredTable *t, int64_t char_id, const char *move_id);
/* root / MEASURED_NAME in _measured_cache: whether load_measured holds a table for the root. */
bool editor_data_measured_cached(const char *repo_root);
/* measured_page_values(m, computed): gen_merge_measured_page_values. A new object. */
PyJson *editor_data_measured_page_values(const GenMeasured *m, const PyJson *computed);
/* Drops every cache of this module (and frees the tables load_measured gave). Not called while a measure_and_sync runs. */
void editor_data_clear_caches(void);

/* ---- the moves of one character ---- */

/* A list of (group, anim, played by an effect object) states. */
typedef VEC(GenState) EdStates;

/* ThcLink: a hyper the partner does in a team hyper combo. catalog_key and vkey are "" when the catalog has no move for it. */
typedef struct {
    char *macro, *name, *catalog_key, *vkey;
    EdStates states;
} EdThcLink;

/* AssistLink: what an assist entry adds to an EdMove. */
typedef struct {
    char *slot;        /* alpha | beta | gamma */
    FdAssistInfo info; /* owned */
    GenAssistRow row;  /* owned: the page's line */
    VEC(EdThcLink) thc;
} EdAssistLink;

/* EditorMove: every field of the dataclass, in its order. */
typedef struct {
    char *category;  /* one of editor_data_categories */
    char *label;
    char *input;
    char *move_id;   /* "" for an assist */
    EdStates states;
    GenOptionalInt atck_no;
    char *catalog_key;
    char *vkey;
    bool unused;
    char *setup;
    StrList props;
    GenRow *row;     /* owned; NULL for an assist */
    char *form;      /* NULL: every form's */
    GenOptionalInt form_index;
    EdAssistLink *assist; /* owned; NULL but on an assist entry */
    int air;         /* MC_NONE, 0 or 1 */
    bool grouped_hyper; /* editor-only: a fixed PP/KK command's inferred strength aliases */
} EdMove;
typedef VEC(EdMove) EdMoves;

/* EditorMove(category, label, input, move_id, [], None) with the defaults: "" strings, setup "", air None. */
EdMove editor_data_move_new(const char *category, const char *label, const char *input, const char *move_id);
void editor_data_move_free(EdMove *m);   /* frees what it owns, not m */
void editor_data_moves_free(EdMoves *v); /* the moves and the array */
/* Raw canonical version of a grouped PP/KK hyper; NULL when the catalog has distinct or ambiguous variants. */
const McVersion *editor_data_hyper_representative(const McMove *move);
/* Whether the editor's rows for this catalog move have all been grouped. */
bool editor_data_hyper_grouped(const EdMoves *moves, const McMove *move);
/* primary_state: the first fighter state, else the first state; false for None. */
bool editor_data_primary_state(const EdMove *m, GenState *out);

/* default_air(move) and move_air(move, em, hit): MC_NONE, 0 or 1. em and hit may be NULL. */
int editor_data_default_air(const McMove *move);
int editor_data_move_air(const McMove *move, const EdMove *em, const McHit *hit);
/* _assist_version(move, level). A pointer into move (or "*"). */
const char *editor_data_assist_version(const McMove *move, bool has_level, int64_t level);

/* _assist_moves(root, char_id, cat, assists): the assist entries, appended to *out. */
void editor_data_assist_moves(const char *repo_root, int64_t char_id, const McCatalog *cat, const GenAssistRow *assists, size_t n,
                              EdMoves *out);
/* build_editor_moves(root, char_id, cd, catalog, bounce, overrides): page moves with artificial hyper strength aliases
 * grouped for display, then the assists; grouped by
 * CATEGORIES, in page order inside a group. bounce NULL is the cached disk rules; overrides NULL reads the override file. On
 * true *out holds the moves (it is overwritten). */
bool editor_data_build_editor_moves(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                                    const BounceVec *bounce, const PyJson *overrides, EdMoves *out, char **err);
/* live_row(pl_data, move, ref_damage, bounce_rules): the move's row computed again (a new row in *out). False with
 * "ValueError: '<label>' is an assist entry: it has no frame data row of its own" for an assist. */
bool editor_data_live_row(const char *repo_root, const FdPlDatCharData *pl_data, const EdMove *move, const FdI64Map *ref_damage,
                          const BounceVec *bounce_rules, GenRow *out, char **err);
/* The outcome the move's data gives against an opponent in the air (down false) or lying down (down true): the row
 * computed once more with that stance's reactions (gen_build_stance_outcome). NULL when the data names none, for an
 * assist entry and when the row could not be computed. A static string. */
const char *editor_data_live_outcome(const char *repo_root, const FdPlDatCharData *pl_data, const EdMove *move,
                                     const FdI64Map *ref_damage, const BounceVec *bounce_rules, bool down);
/* The fields of an EdMove that state_groups reads (SgEditorMove); *out is overwritten, free it with

 * state_groups_editor_move_free. */
void editor_data_sg_move(const EdMove *m, SgEditorMove *out);

/* ---- the movelist pages in the game folder ---- */

/* dist_movelist_dir(root): <root>/ports/build-dist/movelists (the full path). Malloc'ed. */
char *editor_data_dist_movelist_dir(const char *repo_root);

/* _tool_argv(root, name): the argv prefix of tools/c/build/<name>.exe; false when it is not built. The tests replace it. */
typedef bool (*EdToolArgvFn)(void *ctx, const char *root, const char *name, StrList *argv);
bool editor_data_tool_argv(void *ctx, const char *root, const char *name, StrList *argv);
/* NULL restores editor_data_tool_argv. */
void editor_data_set_tool_argv(EdToolArgvFn fn, void *ctx);

/* One output line of a child, without its line end. */
typedef void (*EdLineFn)(void *ctx, const char *line);
/* _run_streaming(cmd, cwd, on_line, timeout): runs cmd hidden (no window, no focus), hands each output line (standard output and
 * standard error, as they come) to on_line on the calling thread, and fills *lines with all of them. timeout_ms (0: none) is
 * a deadline on the whole run: when it passes, the child and every process it started are ended (a job object) and the exit
 * code is -1. False with *err when the program cannot be started. */
bool editor_data_run_streaming(const StrList *cmd, const char *cwd, EdLineFn on_line, void *ctx, unsigned long timeout_ms,
                               int *code, StrList *lines, char **err);
/* measure_and_sync(root, char_id, on_line, timeout): (ok, message) as the return and *msg (malloc'ed). It takes minutes: call it
 * from a worker thread. on_line may be NULL. moves (NULL or empty: the whole character, measure_movelists --chars XX) are
 * move ids as tools/movelist_measure_jobs/char_XX.txt writes them: the measurement then runs --moves XX:id[,XX:id...]
 * (seconds a move). The gen_movelists run before it and everything after it are the same either way. */
bool editor_data_measure_and_sync(const char *repo_root, int64_t char_id, const StrList *moves, EdLineFn on_line,
                                  void *ctx, unsigned long timeout_ms, char **msg);
/* The final-copy gate of measure_and_sync_gated: called once, on the calling thread, just before the page is copied
 * into the game folder. false skips the copy and the drop of the measured cache. */
typedef bool (*EdBeforeSyncFn)(void *ctx);
/* measure_and_sync with a gate (NULL: always copy, which is editor_data_measure_and_sync). A gate that says false gives
 * false with *msg NULL: the publication was cancelled (the move editor closed while the measurement ran).
 * cancel_file (NULL: none) is the user's Cancel: when it exists after gen_movelists, the measurement is skipped; it is
 * passed to measure_movelists as --cancel-file, whose exit code 3 with a last line CANCELLED means it stopped and
 * wrote nothing. Either way the
 * result is false, *msg "cancelled", no page is copied, and *cancelled (when not NULL) is true. */
bool editor_data_measure_and_sync_gated(const char *repo_root, int64_t char_id, const StrList *moves,
                                        EdLineFn on_line, void *line_ctx,
                                        unsigned long timeout_ms, EdBeforeSyncFn before_sync, void *sync_ctx,
                                        const char *cancel_file, bool *cancelled, char **msg);
/* The move editor's Try This Move: measure_movelists --moves XX:id[,XX:id...] --no-gen --out-dir OUT_DIR [--p2 P2]
 * --repo-root ROOT [--cancel-file F] alone (no gen_movelists before it, nothing copied after it): the rows go to
 * OUT_DIR/char_XX.txt and nothing in the repository is written. True when it exited 0 or 1 (some moves had no result),
 * with its "measured " line as *msg; false with the failure, or with *msg "cancelled" and *cancelled true when it
 * stopped on the cancel file (exit code 3, last line CANCELLED). p2 NULL or "": the game's default victim. */
bool editor_data_measure_try(const char *repo_root, int64_t char_id, const StrList *moves, const char *out_dir,
                             const char *p2, EdLineFn on_line, void *ctx, unsigned long timeout_ms,
                             const char *cancel_file, bool *cancelled, char **msg);

/* MlBackup. */
typedef struct {
    char *path;
    bool has_data; /* false: the file did not exist */
    unsigned char *data;
    size_t len;
} EdMlBackup;
void editor_data_backup_free(EdMlBackup *b);

/* render_temp_ml(root, char_id, cd, catalog, bounce, overrides): the text of char_XX.ml for the editor's character (malloc'ed),
 * or NULL with *err. catalog, bounce and overrides may be NULL. */
char *editor_data_render_temp_ml(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                                 const BounceVec *bounce, const PyJson *overrides, char **err);
/* write_temp_ml(..., dist_dir, overrides): writes render_temp_ml over char_XX.ml in dist_dir (NULL: dist_movelist_dir) and
 * fills *backup. False with *err when the old page cannot be read, the page cannot be rendered, or the folder or the file
 * cannot be written ("OSError: ..."; the old bytes are put back first, best effort). */
bool editor_data_write_temp_ml(const char *repo_root, int64_t char_id, const CharSourceData *cd, const McCatalog *catalog,
                               const BounceVec *bounce, const char *dist_dir, const PyJson *overrides, EdMlBackup *backup,
                               char **err);
/* restore_ml(backup): the old bytes, or no file when there was none. False with "OSError: ..." in *err when the folder
 * cannot be made, the bytes cannot be written or the file cannot be removed (a file already gone is true). */
bool editor_data_restore_ml(const EdMlBackup *backup, char **err);

#endif
