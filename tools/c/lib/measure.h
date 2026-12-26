#ifndef MVC2TOOLS_MEASURE_H
#define MVC2TOOLS_MEASURE_H

#include "gen_page.h"

#define MEASURE_EXE "mvc2dc.exe"
#define MEASURE_DEFAULT_BATCH 6
/* Seconds a batch may run. Six characters took up to about 200 s on 2026-12-14, with the passes against an airborne
 * and a lying opponent; the old limit of 180 s cut two batches of the whole roster. */
#define MEASURE_DEFAULT_TIMEOUT 600

typedef struct {
    int64_t char_id;
    StrList items; /* complete lines for parsed jobs, move IDs for parsed --moves */
} MeasureGroup;

typedef VEC(MeasureGroup) MeasureGroups;
typedef VEC(GenCharIds) MeasureBatches;

/* A measured row. STAMP is NULL, or the line `STAMP<TAB>patch id<TAB>data hash<TAB>job hash` that stands before the row's RES
 * line in the file: the patch the game was (the id the game wrote on its BUILD line), the first 16 hex digits of the sha256 of the
 * character's PLxx_DAT.BIN that run read, and the first 16 of the sha256 of the job line it measured. A row with no stamp (made
 * before stamps, or by a game that wrote no BUILD line) writes none. */
typedef struct {
    int64_t char_id;
    char *move_id, *line, *stamp;
} MeasureResult;

typedef VEC(MeasureResult) MeasureResults;

typedef struct {
    int code;
    char *note; /* malloc'ed */
} MeasureBatchResult;

typedef MeasureBatchResult (*MeasureRunner)(const char *dist, const char *jobs_name,
                                           const char *out_name, int64_t timeout, void *context);

typedef struct {
    MeasureResults rows;
    StrList problems;
    GenCharIds measured; /* the requested characters that have a jobs file: the ones the run measured (or tried to) */
    bool cancelled;      /* the cancel file appeared: the run stopped, its rows must not be written */
} MeasureRun;

const MeasureGroup *measure_find_group(const MeasureGroups *groups, int64_t id);
void measure_groups_free(MeasureGroups *groups);
bool measure_parse_jobs(const char *text, MeasureGroups *out, char **error);
bool measure_read_jobs(const char *folder, const GenCharIds *chars, MeasureGroups *out, char **error);
char *measure_batch_text(const MeasureGroups *blocks, const GenCharIds *chars);
bool measure_parse_moves(const char *spec, MeasureGroups *out, char **error);
MeasureGroups measure_select_moves(const MeasureGroups *blocks, const MeasureGroups *moves, StrList *unknown);
MeasureBatches measure_make_batches(const GenCharIds *chars, int64_t size);
void measure_batches_free(MeasureBatches *batches);

/* A row set again replaces the old row whole, its stamp too: measure_results_set leaves it with none. */
void measure_results_set(MeasureResults *rows, int64_t cid, const char *move, const char *line);
void measure_results_set_stamped(MeasureResults *rows, int64_t cid, const char *move, const char *line, const char *stamp);
void measure_results_free(MeasureResults *results);
MeasureResults measure_parse_results(const char *text);
MeasureResults measure_read_results(const char *folder);
/* The path of character CHAR_ID's results file under FOLDER (tools/movelist_measured, or a measure_movelists --out-dir
 * folder): FOLDER/char_XX.txt, malloc'ed. measure_parse_results reads its text, measure_read_results the whole folder. */
char *measure_results_path(const char *folder, int64_t char_id);
StrList measure_write_results(const char *folder, const MeasureResults *rows);
MeasureResults measure_merge_results(const MeasureResults *old, const MeasureResults *fresh);
MeasureResults measure_merge_moves(const MeasureResults *old, const MeasureResults *fresh);
char *measure_render_results(const MeasureResults *rows);
StrMap measure_summarize(const StrList *lines);

#define MEASURE_STAMP_TAG "STAMP"
#define MEASURE_BUILD_TAG "BUILD"

/* The patch id on the BUILD line the game writes after its MVC2MRES line (training_measure_run_cli), malloc'ed; NULL when the
 * text has none (a game that predates it). */
char *measure_build_id(const char *game_output);
/* The first 16 hex digits of the sha256 of DISC/PLxx_DAT.BIN (the file the game reads: the disc folder is DIST/disc), malloc'ed;
 * NULL when it cannot be read. */
char *measure_data_hash(const char *disc, int64_t char_id);
/* The first 16 hex digits of the sha256 of a job line, malloc'ed. */
char *measure_job_hash(const char *job_line);
/* `STAMP<TAB>patch id<TAB>data hash<TAB>job hash`, malloc'ed. */
char *measure_stamp_line(const char *patch_id, const char *data_hash, const char *job_hash);

/* How the rows of one character stand against the engine now (gen_movelists --stale-measured): PATCH_ID is the build's, DATA_HASH
 * the character's PLxx_DAT.BIN now (NULL: unknown, no row is counted as changed data). A row with no stamp counts as no_stamp; one
 * whose stamp holds another data hash as data_changed (the character's data changed, whatever the patch); else one with another
 * patch id as engine_changed; the rest are current. Every row is in exactly one count. */
typedef struct {
    size_t rows, no_stamp, data_changed, engine_changed, current;
} MeasureStale;
MeasureStale measure_stale_count(const MeasureResults *rows, int64_t char_id, const char *patch_id, const char *data_hash);

/* What measure_run_batch gives the game beyond measure_game_env; its CONTEXT, which may be NULL (nothing more). */
typedef struct {
    const char *p2; /* MVC2_MEASURE_P2, player 2's team as "03,05,27"; NULL leaves the variable as this process has it */
    const char *p1; /* MVC2_MEASURE_P1_PARTNERS, player 1's two partners as "00,27"; NULL as for p2 */
    const char *cancel_file; /* NULL, or a file whose appearance stops the running game (the batch gives -1, "cancelled") */
} MeasureGameOptions;

/* SPEC is three character ids in hex, 00 to 3a, separated by commas ("3,5,27" or "03,05,27"); OUT gets them as
 * "03,05,27". False for anything else. */
bool measure_parse_team(const char *spec, char out[9]);
bool measure_parse_partners(const char *spec, char out[6]); /* the same for two ids */

StrList measure_game_env(void);
char *measure_batch_note(const char *stderr_data, size_t stderr_len);
/* CONTEXT: a MeasureGameOptions, or NULL. */
MeasureBatchResult measure_run_batch(const char *dist, const char *jobs_name, const char *out_name,
                                     int64_t timeout, void *context);
/* CANCEL_FILE (NULL: none) is looked for before each batch and after the last: once it exists no further batch
 * starts and the run comes back with cancelled set (the runner is told through its own context, e.g.
 * MeasureGameOptions.cancel_file, to stop the batch that runs).
 * A batch whose runner gives a code other than 0 (its time limit, a crash) is a problem of the run. Without MOVES
 * (whole characters), a character such a batch left with only some of its rows gives none: its rows are not in
 * MeasureRun.rows, so its earlier results stay, and a problem names it. With MOVES every row the batch wrote is
 * kept, as those are merged move by move. */
MeasureRun measure_run(const GenCharIds *chars, const char *dist, const char *jobs_dir,
                       int64_t batch, int64_t timeout, MeasureRunner runner, void *context,
                       const MeasureGroups *moves, const char *cancel_file);
void measure_run_free(MeasureRun *run);

/* The arguments after "--repo-root R --out-root R" of the gen_movelists run that follows a measure. --moves: --chars IDS (the
 * measured characters); --chars: --changed --chars IDS (every character whose stamp is not current, for any changed input, plus those
 * characters); --all: none (every character). MEASURED is MeasureRun.measured: only characters with a jobs file, never an
 * id that was merely requested. StrList of the arguments, to be freed with strlist_free. */
StrList measure_regen_args(bool moves, bool all, const GenCharIds *measured);

#endif
