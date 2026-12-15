/* src_stage: tools/move_editor/src_stage.py, the editor's changes to the game's C source (assist moves, entry offsets,
 * assist types, timer lengths, character properties, normal cancel rules, the literal speeds of shot files) staged
 * until Save.
 *
 * The writers of src_patch, char_props and nml_cancels change a file on disk at once and make no backup. A SrcStage
 * keeps the edits as a list of SrcOps and applies each one to a private mirror of the few source files the writers and
 * readers use (src_stage_stage_files). The mirror checks an edit at once (a refusal returns false and stages nothing),
 * gives the panel the values as they will be after Save (src_stage_assists, _timers, _unison_entries, _properties,
 * _type_names), and is rebuilt from the real files plus a list of ops, which is how Undo and Redo work. Save calls
 * src_stage_preflight (the ops must still apply to a fresh copy of the real files), backs up src_stage_backup_files,
 * then src_stage_commit replays the ops on the real source with the same writers.
 *
 * The mirror is a new folder named "mvc2_src_g_plXX_" plus eight characters (tempfile.mkdtemp's alphabet) in
 * the system's temporary folder, or in the folder src_stage_set_temp_dir names (the tests use test_tmp()); the "g" says that
 * the process holds a guard handle on it (the Python's prefix was mvc2_src_plXX_, which the sweep never touches). The mirrors
 * not closed are removed when the program exits (atexit), as the Python's _remove_mirrors does (a closed or exiting stage hands
 * its folder to a worker thread: src_stage_trash_wait, src_stage_sweep). Every error text is the
 * Python's. Differences from the Python:
 *  - the value of an "offset", "type" or "timer" op is an int (CHAR_PROPS_INT): a float there stops the program,
 *    where the Python hands it to the writer;
 *  - a mirror that cannot be made or a file that cannot be copied gives err->type "OSError" with "cannot create PATH"
 *    "cannot copy PATH" or "cannot lock PATH" (the guard handle on the mirror could not be opened, twice), where the Python raises
 *    the OSError of mkdtemp or copyfile;
 *  - commit returns false at the first op that fails, with the files written before it in *written; the Python raises
 *    and its list is lost;
 *  - the readers of the mirror stop the program where frame_data's do (a missing src/sel_light.c, for one);
 *  - the mirror also holds a copy of every include/plXX_def.h of the root (ids 0x00 to 0x3a), which stage_files does
 *    not list: frame_data's C move names read the headers of all 59 characters under the root they are given, where
 *    the Python reads those of its own tree, so the C readers stop on a mirror without them. The headers that are not
 *    stage files (no writer changes them and neither Save nor Test in Game copies onto them) are hard links to the
 *    root's files when the two folders share an NTFS volume and the source is a plain file (not read-only, hidden or
 *    system), and copies otherwise; a link keeps the source's write time (it is never touched) and shows an edit made
 *    in place to the source, which src_stage_reuse sees as a changed source. util_write_bytes replaces a file with more
 *    than one name instead of writing it in place, so a write into the mirror never reaches the root through a link. */
#ifndef MVC2TOOLS_SRC_STAGE_H
#define MVC2TOOLS_SRC_STAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "char_props.h"
#include "frame_data.h"
#include "nml_cancels.h"
#include "src_patch.h"
#include "util.h"

/* KINDS: assist, unison, counter, offset, type, timer, prop, nml, shot */
#define SRC_STAGE_N_KINDS 9
extern const char *const src_stage_kinds[SRC_STAGE_N_KINDS];

/* SrcOp: one staged change. key is the assist slot (alpha, beta, gamma), the move macro of a timer, the id of a
 * character property or constant (char_props), or "rules" for an nml op. NULL macro, an unset level or entry, no value
 * and no rules are the Python's None. The strings and rules are the caller's; a stage keeps copies of its own.
 *
 * A "shot" op (not in the Python) sets one literal speed of a shot file (shot_props_set_speed): key is
 * "<stem>:<function>:<x|y>:<ordinal>" (src_stage_shot_key), value the new number (a float, in the literal's own unit),
 * old the number read there (has_old), and macro the name the editor shows for it ("Hadouken (LP)"), which the op
 * does not use to find the literal. */
typedef struct {
    const char *kind;
    const char *key;
    const char *macro;     /* assist / unison / counter: the move (a plXX_sp_* name) */
    SrcPatchOpt level;     /* assist / unison / counter: atck_level */
    SrcPatchOpt entry;     /* unison: the entry of a slot that picks among several hypers (Silver Samurai) */
    bool has_value;        /* offset, type (sel_type_name index), timer frames or a property */
    CharPropsNum value;
    bool twin;             /* assist / unison: change the twin routine in the same write (default true) */
    bool has_rules;        /* nml: the character's whole rule list */
    const NmlRule *rules;
    size_t n_rules;
    bool has_old;          /* shot: the literal's value when it was read */
    double old;
} SrcOp;

/* A shot op's key, malloc'ed: "shl05_01:shl05_01_move:x:0" */
char *src_stage_shot_key(const char *stem, const char *func, int axis, int64_t ordinal);
/* The parts of a shot op's key (stem and func malloc'ed); false when key is not one. */
bool src_stage_shot_key_parse(const char *key, char **stem, char **func, int *axis, int64_t *ordinal);

/* SrcOp(kind, key) with the Python's defaults */
#define SRC_OP(kind_, key_)                                                                                          \
    ((SrcOp){(kind_), (key_), NULL, SRC_PATCH_NONE, SRC_PATCH_NONE, false, CHAR_PROPS_INT(0), true, false, NULL, 0, false, 0.0})

/* describe(), malloc'ed: "offset beta value=77", "unison gamma macro=pl2f_sp_homura entry=3", "nml rules 4 rule(s)" */
char *src_stage_op_describe(const SrcOp *op);

/* run_op: apply op to the source under root with the matching writer. *written is cleared first and holds the files
 * written; false with *err set where the Python raises. */
bool src_stage_run_op(const char *root, int64_t char_id, const SrcOp *op, StrList *written, SrcPatchErr *err);

/* stage_files: the repo-relative files the writers change and the readers need for one character, each once */
StrList src_stage_stage_files(int64_t char_id);
/* stage_files, then the character's shot files under root (shot_props_files_for): the files a mirror holds, an undo
 * image keeps and Test in Game stages. */
StrList src_stage_files_at(const char *root, int64_t char_id);

/* The folder new mirrors are made in; NULL (the default) is the system's temporary folder. The string is copied. */
void src_stage_set_temp_dir(const char *dir);

/* A staged op, owning its strings and rules. */
typedef struct {
    SrcOp op;
    char *kind, *key, *macro;
    NmlRule *rules;
} SrcStageOp;
typedef VEC(SrcStageOp) SrcStageOpVec;

/* The state of one source file when the mirror took its copy: size and last write time (size -1: no such file). */
typedef struct {
    char *rel;
    int64_t size;
    uint64_t mtime;
    uint64_t copy_time; /* the write time of the mirror's copy right after the copy (set to the time of the copy) */
    bool linked;        /* the mirror's file is a hard link to the source (an extra header), not a copy */
} SrcStageStamp;
typedef VEC(SrcStageStamp) SrcStageStampVec;

typedef struct {
    char *repo_root;
    int64_t char_id;
    char *mirror;            /* the mirror folder; NULL once closed */
    SrcStageOpVec ops;       /* the staged ops, in order: ops.v[i].op is the SrcOp */
    StrList touched;         /* the set of repo-relative files ("src/chrdef.c") the ops changed */
    SrcStageStampVec stamps; /* the stage files and headers as the copy found them (src_stage_reuse) */
} SrcStage;

SrcStageOpVec src_stage_ops_copy(const SrcStageOp *ops, size_t n);
void src_stage_ops_free(SrcStageOpVec *ops);
bool src_stage_ops_equal(const SrcStageOp *a, size_t na, const SrcStageOp *b, size_t nb);

/* SrcStage(repo_root, char_id): a new mirror with copies of the stage files that exist. False with *err on failure. */
bool src_stage_open(SrcStage *st, const char *repo_root, int64_t char_id, SrcPatchErr *err);
/* reset: copy the real files into a new mirror and replay ops (n 0: drop every staged edit). ops may be st's own.
 * On failure the old mirror and staged ops are preserved; on success the new stage replaces the old one. */
bool src_stage_reset(SrcStage *st, const SrcOp *ops, size_t n, SrcPatchErr *err);
/* close: free the stage and take the mirror away: the folder is renamed to a trash name in its parent (so it is gone from its
 * name at once) and a worker thread removes it; the exit waits until the worker has emptied its queue (at most 10 s as a guard
 * against a hang). After the readers' caches for the mirror are cleared (char_props_forget_root, frame_data_clear_source_caches),
 * the thread's first-read states of the mirror's files are forgotten (input_log_forget_prefix): every open makes a new folder,
 * so they would otherwise pile up at each reload. The states of the repository's files stay. src_stage_park keeps them. */
void src_stage_close(SrcStage *st);
/* Waits until the worker has removed everything given to it, at most ms; true when it has (the tests use it). */
bool src_stage_trash_wait(unsigned ms);
/* Mirrors and trash that no live process owns: every folder (not a link) named mvc2_src_g_* in dir that is older than min_age_ms
 * (by its creation time) and that a rename claims (a mirror some process owns is guarded by an open handle, which refuses
 * the rename) is removed; the count is returned. Only guarded mvc2_src_g_* folders are swept: the unguarded mvc2_src_pl*
 * folders of older builds and of the retired Python editor are never touched, whatever their age (no handle tells a live one,
 * and an age by the wall clock cannot prove its owner gone across a clock jump). src_stage_sweep_start does it for
 * the system's temporary folder on a background thread of low priority, with a minute as the age (a folder just made may not
 * be guarded yet); the editor calls it once at start-up. */
size_t src_stage_sweep(const char *dir, unsigned min_age_ms);
void src_stage_sweep_start(void);

/* Files copied or linked into mirrors by this process so far (the tests count what a reuse saves). */
size_t src_stage_files_copied(void);
/* A mirror of a stage with no staged op can be kept for the next open of its character instead of being removed:
 * src_stage_park drops what the readers cache for it (the caches are keyed by the mirror's folder), and
 * src_stage_reuse says whether the sources are still as the copy found them (every stage file and header the same
 * size and write time, none made or removed since) and the mirror's copies still are what the copy made (each the same size
 * and the write time the copy had when it was made: the copy's time is set to the time of the copy, so a cleaner of
 * old temporary files does not take a live mirror, and each stamp records it). It returns true and clears the readers' caches, as an open
 * does, when the mirror may be used again as it is; false when a source changed (nothing is done: the caller closes
 * the stage and opens a new one). A stage with a staged op is never current. */
void src_stage_park(SrcStage *st);
bool src_stage_reuse(SrcStage *st);

/* apply: stage op on the mirror. A refusal returns false and stages nothing; an op that changes nothing leaves
 * *written empty and is not kept. */
bool src_stage_apply(SrcStage *st, const SrcOp *op, StrList *written, SrcPatchErr *err);

/* What the panel shows, read from the mirror (out cleared first where the reader clears it). */
void src_stage_assists(const SrcStage *st, FdAssists *out);
void src_stage_timers(const SrcStage *st, FdTimers *out);
void src_stage_unison_entries(const SrcStage *st, FdPersonalSites *out);
bool src_stage_properties(const SrcStage *st, CharProps *out, SrcPatchErr *err);
void src_stage_type_names(const SrcStage *st, StrList *out);

/* backup_files: the real files commit will write (repo_root joined with each touched file, sorted). */
StrList src_stage_backup_files(const SrcStage *st);
/* preflight: replay the ops on a fresh copy of the real files; false when one no longer applies. Nothing real is
 * written. */
bool src_stage_preflight(const SrcStage *st, SrcPatchErr *err);
/* commit: write every staged op to the real source; *written (cleared first) holds the files written, each once. */
bool src_stage_commit(const SrcStage *st, StrList *written, SrcPatchErr *err);

#endif
