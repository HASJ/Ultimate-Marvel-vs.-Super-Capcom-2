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

/* deletes a folder under test_tmp(); a link is removed as a link and never entered (a path outside it fails a check) */
void fx_remove_tree(const char *dir);

/* copies a folder (files and folders, a link is never followed) with CopyFileA, one check per file */
void fx_copy_tree(const char *src, const char *dst);

/* runs the editor's Tk events until cond(app) holds or ms milliseconds pass; the last answer of cond */
bool fx_spin_until(App *app, bool (*cond)(App *), unsigned ms);

#endif
