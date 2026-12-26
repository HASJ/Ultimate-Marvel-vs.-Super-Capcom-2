/* Recorded movelist pages shared by the page builder and the output writers. */
#ifndef MVC2TOOLS_GEN_PAGE_H
#define MVC2TOOLS_GEN_PAGE_H

#include "input_log.h"
#include "pyjson.h"
#include "training_measure_fmt.h"
#include "util.h"

#define GEN_ALL_CHARS 0x3b
#define GEN_MAX_FIELD 7
#define GEN_ML_MAGIC "MVC2ML 1"
#define GEN_JOB_MAGIC TM_MAGIC_JOB
#define GEN_RES_MAGIC TM_MAGIC_RES

typedef VEC(int64_t) GenCharIds;

typedef struct {
    bool present;
    int64_t value;
} GenOptionalInt;

typedef struct {
    bool present;
    bool value;
} GenOptionalBool;

typedef struct {
    int64_t group, anim;
    bool effect;
} GenState;

typedef struct {
    char *sec, *name, *input;
    char *st, *act, *rec, *hit, *blk, *src;
    StrList props;
    char *move_id, *measure_input, *guard, *setup;
    StrList timers, notes;
    PyJson *computed;
    char *measured_note;
    bool non_attack, child;
    VEC(GenState) states;
    GenOptionalInt atck_no;
    PyJson *routines; /* group:anim -> array of function names */
    PyJson *spawn;
    bool unused;
    char *form; /* NULL for all forms */
    PyJson *recipe;
    StrList adv_dash;
    GenOptionalInt run_busy;
    /* The outcome the data gives the move against an opponent in the air (HKD, KD, Launch ...) and against one lying
     * down (OTG, Snap, Hold), NULL when it was not worked out (gen_build_air_outcomes and gen_build_down_outcomes fill
     * them; a page file does not keep them). */
    char *air, *down;
} GenRow;

typedef struct {
    char *slot, *name, *kind, *thc;
    StrList props;
    GenOptionalBool air;
} GenAssistRow;

typedef struct {
    int64_t char_id;
    char *name;
    bool full;
    bool stances_built;
    VEC(GenAssistRow) assists;
    StrList traits;
    VEC(GenRow) rows;
    StrList notes;
} GenCharPage;

typedef VEC(GenCharPage) GenPages;

GenRow gen_row_new(const char *sec, const char *name, const char *input);
GenAssistRow gen_assist_new(const char *slot, const char *name, const char *kind, const char *thc);
GenCharPage gen_page_new(int64_t char_id, const char *name);
void gen_row_free(GenRow *row);
void gen_assist_free(GenAssistRow *assist);
void gen_page_free(GenCharPage *page);
void gen_pages_free(GenPages *pages);

GenCharPage gen_page_read(const char *path);
void gen_page_write(const GenCharPage *page, const char *path);
char *gen_page_char_name(int64_t char_id);
char *gen_page_slug(const GenCharPage *page);
GenCharIds gen_page_parse_chars(const char *spec);
void gen_page_format_id(int64_t id, char buf[24]);
size_t gen_page_text_width(const char *s);

char *gen_render_clean(const char *text);
char *gen_render_row_props(const GenRow *row, bool abbreviated);
char *gen_render_ml(const GenCharPage *page);
char *gen_render_txt(const GenCharPage *page);
char *gen_render_jobs(const GenCharPage *page);
char *gen_render_index(const GenPages *pages, const char *previous);
char *gen_render_mismatch_index(const PyJson *entries);
char *gen_render_mismatches(const PyJson *entries, const char *title);
PyJson *gen_render_mismatch_files(const PyJson *entries);

typedef struct {
    char *ml_dir, *docs_dir, *jobs, *measured;
} GenOutputs;

GenOutputs gen_outputs_under(const char *root);
void gen_outputs_free(GenOutputs *outs);
char *gen_outputs_char_file(const char *folder, int64_t id, const char *ext);
GenCharIds gen_outputs_char_files(const char *folder, const char *ext);
void gen_outputs_write_text(const char *path, const char *text);
PyJson *gen_outputs_read_mismatches(const char *folder);
void gen_outputs_write_mismatches(const char *folder, const PyJson *entries, const GenCharIds *chars);
void gen_outputs_write_all(const GenPages *pages, const GenOutputs *outs, bool subset);
/* The same, with a log per page (logs[i] for pages->v[i], NULL entries allowed, logs NULL for none): each log is pushed
 * while its page is rendered and written, and afterwards holds the page's three output files (.ml, text, jobs). */
void gen_outputs_write_all_logged(const GenPages *pages, const GenOutputs *outs, bool subset, InputLog *const *logs);

/* The stamps of the characters, one text file each: <out_root>/tools/movelist_stamps/char_XX.txt (gen_stamp.h). */
char *gen_outputs_stamp_path(const char *out_root, int64_t id);
/* The characters a build that names none is about: the 59, or the ids the environment variable MVC2_GEN_TEST_ALL lists
 * (hexadecimal, as --chars takes them; sorted, no duplicates). Only a test sets it, so that a "whole" build is a few characters. */
GenCharIds gen_outputs_all_chars(void);
/* The characters --changed builds: every id of extra, and every one of the 59 (gen_outputs_all_chars) whose stamp is not current (missing,
 * unreadable, damaged, made for another repository root, disc folder or generator program, or with an entry that no longer matches
 * the disk).
 * All of them when <out_root>/docs/movelists/INDEX.md is missing or the shared stamp is not current (gen_outputs_shared_current),
 * since a subset run merges into INDEX.md. Sorted by id (an id of extra beyond the 59
 * follows them), no duplicates. repo_root is the repository the pages are built from, disc the folder given with --disc (NULL: the default),
 * exe the path of the generator program that would build them (NULL: the running program): a stamp that does not list that
 * program was made by another program, which may differ in code. The program is compared by its canonical path
 * (gen_outputs_canonical_path), so another spelling of the same file (case, 8.3 short names, a link) is the same program. */
GenCharIds gen_outputs_changed_chars(const char *out_root, const char *repo_root, const char *disc, const char *exe,
                                     const GenCharIds *extra);
/* The canonical path of an existing file (malloc'ed): long names, the case the filesystem keeps, links resolved, no \\?\
 * prefix. NULL when the file cannot be opened. */
char *gen_outputs_canonical_path(const char *path);
/* The canonical path of the running program (gen_outputs_canonical_path; the path Windows gives when it cannot be opened), as
 * the stamps list it. False when the path does not fit in cap. */
bool gen_outputs_exe_path(char *out, size_t cap);

/* The shared outputs, docs/movelists/INDEX.md and docs/movelists/mismatches/INDEX.md, belong to no character's stamp (a subset
 * run rewrites them). <out_root>/tools/movelist_stamps/shared.txt is their own stamp: the state of both after the last run that
 * wrote them whole or merged into ones it vouched for. */
char *gen_outputs_shared_stamp_path(const char *out_root);
/* True when the shared stamp lists both shared outputs of out_root and they are as it recorded them. */
bool gen_outputs_shared_current(const char *out_root);
/* After a run wrote the shared outputs: with trusted (a full run, or a subset run that merged into shared outputs the stamp
 * vouched for) the stamp records their state now, otherwise it is removed. False when the stamp could not be written. */
bool gen_outputs_shared_stamp_put(const char *out_root, bool trusted);

typedef struct {
    int64_t char_id;
    char *move_id, *status, *st, *act, *act_hits, *rec, *hit, *blk, *note;
    /* The measured outcomes against an airborne opponent and against one lying down, the results line's twelfth and
     * thirteenth fields: a reaction's name, "-" when the move did not touch him, "" (or NULL) when it was not tried. */
    char *air, *down;
} GenMeasured;


typedef VEC(GenMeasured) GenMeasurements;

GenMeasurements gen_merge_parse_measured(const char *path);
void gen_merge_measurements_free(GenMeasurements *measurements);
PyJson *gen_merge_measured_page_values(const GenMeasured *res, const PyJson *computed);
/* Mutates the pages and returns an owned array of mismatches. */
PyJson *gen_merge_measured(GenPages *pages, const GenMeasurements *measurements);
/* Groups are returned in character ID order. Entries within each group retain their input order. */
PyJson *gen_merge_mismatch_groups(const PyJson *entries);
PyJson *gen_merge_mismatches(const PyJson *entries, const PyJson *previous, const GenCharIds *chars);

#endif
