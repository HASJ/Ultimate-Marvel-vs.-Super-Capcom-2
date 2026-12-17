/* app_changes.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_CHANGES_H
#define MVC2EDITOR_APP_CHANGES_H

#ifndef MVC2EDITOR_APP_H
#error "app_changes.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_changes.c: the list of unsaved changes against the saved files ---- */

/* The list, computed when asked after an invalidation and kept until the next: every field that differs from the
 * saved baseline, in the order of AppChangeKind, then by place. Empty exactly when the status bar names no unsaved
 * area. Valid until the next invalidation. */
const AppChangeVec *app_changes(App *app);
/* An edit, undo, redo, Save or load may have changed the data: the list is computed again when next asked, and the
 * views that show it (the Changes tab, the tree marks) are refreshed once, 150 ms after the last of a burst. */
void app_changes_invalidate(App *app);
/* Builds the "Changes" tab after "Output" in the Output pane's notebook (app_build_output_pane calls it). */
void app_build_changes_tab(App *app);
/* Fills the tab (one row per line, its title "Changes (N)", plain "Changes" at 0) now; the timer does it otherwise. */
void app_changes_refresh_views(App *app);
/* What a double click or Enter on line i does: the place of the change, when it has one (the state and frame in the
 * Move workspace with the box's slot, the attack row's first move, the Tables, Movelist, Character or Assists
 * workspace); the status names the line. False when it has no place or the place is not found. */
bool app_changes_goto(App *app, size_t i);
/* While the "Saved" switch is on: for every shown layer of the current frame whose saved box (the same frame of the
 * same sequence in the baseline) is somewhere else now, a dashed, disabled rectangle tagged "ghost" at the saved place,
 * drawn before the boxes (so under them) and never in box_screen_rects. app->changes_ghosts counts them. */
bool app_changes_draw_ghosts(App *app, double ox, double oy, double sx, double sy);
/* The first max lines of the list, one a line, then "and N more" when there are more; "" with none. Malloc'ed. The
 * unsaved-changes prompts put it under their question. */
char *app_changes_summary(App *app, size_t max);
/* The list as records for the saved-changes file: "place\tfield\told\tnew\tline" ("-" for a value not given). */
StrList app_changes_records(App *app);
/* The folder of the saved changes, char_XX.txt per character (NULL: none is written). The start-up gives
 * <repo>/backups/move_editor/changes only when it remembers state; the tests give a folder under test_tmp(). */
void app_changes_set_dir(App *app, const char *dir);
/* After a successful Save: the records Save wrote are added to the character's file; a field already in it (saved
 * again before a commit) keeps one record with its first old value and the last new one, and goes when they are equal.
 * False when the file could not be written; true when there is no folder. */
bool app_changes_note_saved(App *app, const StrList *records);
/* The commit text of the saved changes: *subject is head ("pl05 (Strider): ") and the lines joined with "; " up to 72
 * characters, then "; and N more"; *body every line, one a line. False (both NULL) when the file is empty or missing. */
bool app_changes_commit_text(const App *app, const char *head, char **subject, char **body);
bool app_changes_clear_saved(App *app); /* empties the character's file after a commit; false when it cannot */
/* The five fields of a record of app_changes_records (place, field, old, new, line; "-" for a value not given), each
 * malloc'ed into f; false (nothing allocated) when the record has fewer. */
bool app_changes_record_fields(const char *record, char *f[5]);
/* The move tree's "move" entry a change belongs to: the move that plays its state (as its place names it), else the
 * first move that lists its attack row; NULL for a change of no move (a rule of no row, a property, a timer). */
const SgEntry *app_changes_move_of(const App *app, const AppChange *c);

/* The look of the marked move tree rows (tag "changed": the theme's info colour, bold); the theme change calls it. */
void app_changes_apply_theme(App *app);
void app_changes_free(App *app);

#endif
