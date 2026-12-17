/* The scratch-root helpers the editor's suites share (scratch_fixture.c): formatting, reading and writing files, copying
 * and removing a tree under test_tmp(), and waiting for the editor. A suite keeps the parts that are its own (its root,
 * the files its builder copies, its clock) and calls these. */
#ifndef MVC2EDITOR_SCRATCH_FIXTURE_H
#define MVC2EDITOR_SCRATCH_FIXTURE_H

#include <stdbool.h>
#include <time.h>

#include "app.h"
#include "util.h"

/* printf into a malloc'ed string */
char *fx_fmt(const char *f, ...) UTIL_PRINTF(1, 2);

/* the file's bytes as a malloc'ed text, or NULL when it cannot be read */
char *fx_read_all(const char *path);

/* makes the folder that holds path (a path with back slashes) */
void fx_mkparent(const char *path);

/* copies the file rel of repo into root (its folders made, a read-only name replaced, a check on the copy); a file the
 * repository lacks is skipped */
void fx_copy_in(const char *repo, const char *root, const char *rel);

/* writes text to path (a check on the write), making the folder that holds it first */
void fx_put_file(const char *path, const char *text);

/* the same, after the name's attributes are made normal (a read-only file a test left there is replaced) */
void fx_put_file_attrs(const char *path, const char *text);

/* deletes a folder under test_tmp(); a link is removed as a link and never entered (a path outside it fails a check) */
void fx_remove_tree(const char *dir);

/* copies a folder (files and folders, a link is never followed) with CopyFileA, one check per file */
void fx_copy_tree(const char *src, const char *dst);

/* runs the editor's Tk events until cond(app) holds or ms milliseconds pass; the last answer of cond */
bool fx_spin_until(App *app, bool (*cond)(App *), unsigned ms);

/* What a scratch game root is made of (fx_fresh_root). The files that every suite's root holds are in the function: the
 * game source files of the rule tables (src_files, lib/src_regions.h: engine files and row files) and the include tree.
 * The suite names the rest, and puts what is its own into the root after the call. */
typedef struct {
    const char *repo;         /* the repository the files are copied from (test_root()) */
    const char *root;         /* the scratch root, under test_tmp(): deleted if it is there, made again */
    const int *char_ids;      /* of each character: data/char_XX.c, frame_box, hit, hit_dt and its stage files */
    size_t n_char_ids;
    bool shot_files;          /* the stage files are src_stage_files_at(repo, id): the repository's shot files too */
    const char *const *files; /* more repository files, copied as they are; NULL ends the list (NULL: none) */
} FxRootSpec;

/* makes a fresh scratch root of the spec: the root deleted and made again, then the files copied (each copy a check) */
void fx_fresh_root(const FxRootSpec *spec);

/* The clock of a scratch backup manager (backup_mgr.clock, with clock_ctx an FxClock the suite owns): 2026-12-11 12:00:00 at
 * the first call, one second more at each. */
typedef struct {
    int n; /* the calls so far */
} FxClock;
void fx_clock(struct tm *now, void *ctx);

#endif
