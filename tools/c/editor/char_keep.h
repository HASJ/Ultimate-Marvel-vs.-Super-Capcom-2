/* char_keep: the characters the editor opened lately, kept in memory so that switching back to one skips most of its read.
 *
 * What is kept is a NavLoad: everything app_load_char reads before it changes the App (the CharSourceData, the catalog, the
 * editor moves, the PL archive, the tables), and nothing of the window (the panels show it in the widget groups they have and build only those that do not match, char_panel.c; the source
 * stage is part of it, with its mirror folder, which the entry owns: it is used again when every source file is as the copy found it
 * (src_stage_reuse) and removed with the entry). The entry holds the InputLog of the
 * read that made it and a snapshot of that log (gen_stamp_snapshot): char_keep_take gives the entry back only when every
 * file, folder listing and value the read saw still looks as the snapshot says. The states in the snapshot are those the log
 * recorded: for a file a process cache may hold (src/, include/, the data the page build caches) the FIRST state the process saw
 * of it (input_log.h), which can be OLDER than the content the entry holds (a file saved or restored since). Four rules keep an
 * entry from being shown stale: an entry is not kept unless its log is current at the end of its own read (nav_read_guarded); the
 * store is emptied, and the shown character loses its right to be kept, whenever the editor writes the repository (app_keep_clear:
 * Save, Restore, Measure, Test, ...), which also empties the text caches of the timing build; the files every load reads fresh take
 * the state of their own read (nav_forget_fresh_states); and the caches of the timing build, which are cleared and filled again
 * while the process runs, note the state their text was read at (input_log_note_file_state), a log with two states of one file
 * never being current. They hold for the caches that are filled with the first state or noted by state; one case is not covered
 * (app_nav.c, nav_forget_fresh_states: a cache never cleared and first filled after a file changed, the file then put back). The
 * snapshot is checked against the disk at every take.
 *
 * A character the user edited is not put back (app_nav.c decides: no staged op, no undo or redo history, nothing unsaved).
 * The store holds at most max entries and drops the one put first when a new one is put. */
#ifndef MVC2EDITOR_CHAR_KEEP_H
#define MVC2EDITOR_CHAR_KEEP_H

#include <setjmp.h>
#include <stdbool.h>

#include "app.h"
#include "input_log.h"

/* What a load reads before the App changes: owned until it is swapped in, kept or freed. */
typedef struct NavLoad {
    jmp_buf jb;
    char die_msg[512];
    char *err; /* malloc'ed: why the load failed; NULL: it worked */
    CharSourceData *cd;
    bool cd_loaded;
    StrMap chain;
    AppPlainRedirects redirect;
    McActions acts;
    char *odir;
    PyJson *ov_saved, *ov;
    McCatalog *cat;
    SgLinks links;
    PlDatArchive *arc;
    EdMoves moves;
    SrcStage *stage;
    BounceVec bounce;
    CancelVec cancel;
    RbeatVec rbeat;
    int64_t rbeat_default;
    int64_t rbeat_default_air[2];
    ChainOffVec chain_off;
    NmlFromVec from;
    PdsData pds;
    IntVec gauge;
    InputLog *log;  /* what the read saw: owned; the App keeps it while the character is shown, a kept entry while it waits */
    int spans_open; /* the read's timing spans still open: a die jumps out of them, nav_read_guarded ends them */
    /* 1 when every V entry of the log came from the page-build index and the process has made only that one
     * (ct_repo_index_generation), else 0 (not known). char_keep_take uses it to check the V entries without computing them: see
     * char_keep.c. */
    unsigned long long idx_gen;
} NavLoad;

/* Frees a NavLoad and everything it owns (app_nav.c). */
void nav_load_free(NavLoad *ld);

/* The count of entries to keep: MVC2_EDITOR_KEEP when it is a whole number from 0 to 255 (0 keeps nothing), else the default
 * (CHAR_KEEP_DEFAULT_MAX). */
int char_keep_max_from_env(void);

/* A store that keeps up to max entries (max < 0 is 0). */
CharKeep *char_keep_new(int max);
/* The entry of char_id, when it has one and its inputs are current: it is copied to *out (every pointer moves to it; its log
 * is out->log) and it leaves the store. False when there is none or it is not current (then it is freed and leaves the store
 * too: an entry that failed its check is never kept for a later try). */
bool char_keep_take(CharKeep *keep, int char_id, NavLoad *out);
/* Puts ld, owned from now on, with the log of its read as the entry of char_id (a snapshot of the log is made now); an older
 * entry of char_id is freed, and the oldest ones beyond max with it. ld->stage (its mirror parked, src_stage_park) goes with the entry:
 * the folder is removed when the entry is freed. With a store that keeps nothing, or a log that gives no snapshot, ld is freed. */
void char_keep_put(CharKeep *keep, int char_id, NavLoad *ld, InputLog *log);
/* Frees the entry of char_id, if any. */
void char_keep_drop(CharKeep *keep, int char_id);
/* Frees every entry; the store stays and takes new ones. */
void char_keep_clear(CharKeep *keep);
/* Frees every entry and the store. NULL is allowed. */
void char_keep_free(CharKeep *keep);
/* How many entries are kept now. */
int char_keep_count(const CharKeep *keep);

/* The entries a store keeps by default: the largest count whose worst case keeps the process's peak under 600 MB. Measured
 * (2026-12-02, a hidden editor loading all 58 other characters in turn): with nothing kept the process peaked at 195 MB (its
 * caches grow about 1.9 MB a character), with every one kept at 350 MB, so a kept character costs 2.7 MB on average; the largest
 * growth of any one load was 10 MB (character 1a), taken as the worst entry. (600 - 195) / 10 = 40. */
#define CHAR_KEEP_DEFAULT_MAX 40

#endif
