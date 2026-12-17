/* app_baseline.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_BASELINE_H
#define MVC2EDITOR_APP_BASELINE_H

#ifndef MVC2EDITOR_APP_H
#error "app_baseline.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_baseline.c: the files a Save writes, and the outside changes it accepts or refuses ---- */

/* The files a Save of the pending edits writes, under root (the Save's game root), in Save's order: the installed
 * PLxx_DAT.BIN, the four data files (every Save), each edited special's whiff file, src/pl_act.c, src/pl_bounce.c and
 * src/pl_com.c when their tables are edited, the files the staged source edits change, the overrides file when an
 * override is edited. Save's list of destinations is this list. */
StrList app_save_targets(const App *app, const char *root);
bool app_same_path(const char *a, const char *b); /* '/' is '\', ASCII case does not count */

/* What app_baseline_settle found: the disk as the saved baseline holds it; outside changes, all accepted; an outside
 * change to a file the pending edits (or also_written) write, nothing accepted; a baseline that cannot be compared or a
 * change that could not be taken. */
typedef enum { APP_SETTLE_SAME, APP_SETTLE_ACCEPTED, APP_SETTLE_CONFLICT, APP_SETTLE_BROKEN } AppSettle;
/* Compares the disk with the saved baseline. When every changed file is one that neither app_save_targets nor
 * also_written (absolute paths; NULL: none) names, the changes are accepted (app_baseline_accept) and the status line
 * and the Output pane say "Accepted outside changes to src/pl_com.c (not touched by your edits)."; otherwise
 * *conflicts (repo-relative; the caller frees it) holds the changed files that are written, and nothing is accepted. */
AppSettle app_baseline_settle(App *app, const StrList *also_written, StrList *conflicts);
/* The refusal of a Save whose files changed outside the editor (conflicts, from app_baseline_settle): a yes/no box
 * "Save refused" names the files and the first lines of the Changes list that write them, says nothing was saved, and
 * asks whether to reload the character and lose the unsaved changes it lists; the status line says the same. True:
 * the modder chose Reload (the caller reloads once its Save has ended). */
bool app_baseline_refuse_save(App *app, const StrList *conflicts);

/* app_undo.c: the saved baseline against the disk */
bool app_baseline_drift(App *app, StrList *out);  /* changed files, repo-relative; false: cannot compare */
const char *app_baseline_root(const App *app);    /* the root of the baseline's files (the stage's) or NULL */
/* the sha-256 (hex) of the file rel (repo-relative, "/") as the saved baseline holds it, "-" for absent; false when
 * the baseline does not hold the file */
bool app_baseline_digest(const App *app, const char *rel, char out[65]);
bool app_baseline_accept(App *app, const StrList *rels, char **err);

#endif
