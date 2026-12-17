/* app_undo.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_UNDO_H
#define MVC2EDITOR_APP_UNDO_H

#ifndef MVC2EDITOR_APP_H
#error "app_undo.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_undo.c, stage 3 (Task 3.6): snapshots, undo and redo, Discard Action ---- */

EditorSnapshot *app_capture_snapshot(App *app);
void app_capture_baseline(App *app);
void app_recompute_dirty(App *app);
bool app_source_baseline_matches(App *app);
void app_snapshot_free(EditorSnapshot *snap); /* NULL allowed */
const HitDataVec *app_saved_hit_data(const App *app); /* the saved baseline's hit data (the files'); NULL: none */
bool app_saved_data(const App *app, AppSavedData *out); /* the saved baseline, read-only; false before a load */
bool app_restore_snapshot(App *app, const EditorSnapshot *snap);
/* Pushes an undo step named by what the user did ("move atk box", "hit row damage"); the Undo and Redo menu entries and
 * buttons name the step they would take ("Undo: move atk box"), and the status after an undo or a redo names it too
 * ("Undid: move atk box"). NULL or "": a step with no name (plain "Undo"; "Undid last change."). */
void app_push_undo(App *app, const char *name);
void app_snapshot_set_name(EditorSnapshot *snap, const char *name); /* NULL snap: nothing */
const char *app_snapshot_name(const EditorSnapshot *snap);           /* "" for none */
/* Step names built from what changed; each is valid until the next of these calls (the Tk thread only). */
const char *app_undo_box_name(const char *verb, const char *slot);   /* ("move", "atck_box"): "move atk box" */
const char *app_undo_frame_name(const CGFrame *before, const CGFrame *after); /* "frame duration" */
const char *app_undo_hit_data_name(const HitData *before, const HitData *after); /* "hit row damage" */
const char *app_undo_op_name(const SrcOp *op);                       /* "assist timer", "character <key>" */
void app_update_undo_buttons(App *app);
void app_undo(App *app);
void app_redo(App *app);
void app_discard_selected_action(App *app);
void app_undo_free(App *app);

/* app_undo.c: the saved baseline against the disk */
bool app_baseline_drift(App *app, StrList *out);  /* changed files, repo-relative; false: cannot compare */
const char *app_baseline_root(const App *app);    /* the root of the baseline's files (the stage's) or NULL */
/* the sha-256 (hex) of the file rel (repo-relative, "/") as the saved baseline holds it, "-" for absent; false when
 * the baseline does not hold the file */
bool app_baseline_digest(const App *app, const char *rel, char out[65]);
bool app_baseline_accept(App *app, const StrList *rels, char **err);

#endif
