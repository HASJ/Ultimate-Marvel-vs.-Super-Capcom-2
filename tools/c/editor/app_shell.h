/* app_shell.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_SHELL_H
#define MVC2EDITOR_APP_SHELL_H

#ifndef MVC2EDITOR_APP_H
#error "app_shell.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_shell.c, stages 1 and 2 ---- */

/* "Move", "Character", "Assists & Timers", "Movelist", "Tables", "Sprites" */
extern const char *const APP_WORKSPACE_TITLES[APP_N_WORKSPACES];
/* The window's title, and the dot it starts with while anything is unsaved (app_set_title_unsaved). */
#define APP_TITLE_TEXT "UMvSC2 Move Property & Hitbox Editor (mvc2-naomi-dc)"
#define APP_TITLE_DOT "\xe2\x80\xa2 " /* U+2022 and a space */
/* The title with the dot while unsaved is true, without it otherwise (app_refresh_statusbar calls it). */
void app_set_title_unsaved(App *app, bool unsaved);
/* The function the theme reads Windows' app setting with (theme_new's third argument); NULL, the default, is
 * theme_windows_uses_dark. Set it before app_new: the tests give a fake. */
extern bool (*app_theme_uses_dark)(void);
/* find_repo_root: an explicit start must hold data/ and include/fighter.h. Only NULL enables discovery from the
 * executable or working directory; malloc'ed; NULL when none is found. */
char *app_find_repo_root(const char *start);
/* MoveEditorApp(root, repo): builds the window on tk, reads no state. A Tcl error is util_die("tk: ..."). */
App *app_new(Tkc *tk, const char *repo_root);
/* app_new with the character shown first, the one character the window loads (app_new passes 0): the non-exclusive
 * form the tests use, with no repository lock or recovery. The start-up (app_run_gui) takes the lock and recovers,
 * then builds the same window on the character app_initial_char picks, with the remembered one as the fallback of a
 * failed --char, then 00. A character that cannot be read gives the fallback, with the failure as the status. */
App *app_new_with_char(Tkc *tk, const char *repo_root, int char_id);
/* app_new_with_char with the character a failed char_id falls back to before 00 (the start-up gives the remembered one
 * when --char fails). */
App *app_new_with_fallback(Tkc *tk, const char *repo_root, int char_id, int fallback_id);
/* The character the editor opens with: char_id when char_given (the --char argument), else the state's "char" when it
 * is an int from 0 to GEN_ALL_CHARS - 1, else 0. state may be NULL. */
int app_initial_char(const PyJson *state, bool char_given, int char_id);
/* How many characters app_load_char has loaded into app since it was made (a refused or failed load is not counted). */
int app_load_count(const App *app);
/* How many switches app_load_char served from the characters it keeps (char_keep.h) since the App was made. */
int app_keep_hits(const App *app);
/* Forgets the kept characters and the shown character's right to be kept (app_nav.c): the editor is about to write, or has written,
 * files of the repository. */
void app_keep_clear(App *app);
/* No Tk call but tkc_after_cancel of the App's timers and tkc_image_delete of its images
 * (nothing once tkc_free has run): before tkc_free with no event in between, or after it; NULL allowed. */
void app_free(App *app);
/* set_status: var_status, then app_refresh_statusbar; the text also goes to the Output pane as a status line, unless it
 * equals the text the pane got last. */
void app_set_status(App *app, const char *text);
/* app_set_status without the Output pane: the jobs' running clocks ("Rebuilding mvc2dc.exe (0:12)...") and the status
 * of an error app_report_error has put there already. */
void app_set_status_quiet(App *app, const char *text);
void app_set_theme(App *app, const char *mode);  /* View > Theme; the status line names the mode */
bool app_menu_entry(const App *app, const char *name, const char **menu, int *index); /* _menu_items[name] */
bool app_menu_has_key(const App *app, const char *key_id);                           /* key_id in _menu_keys */
void app_menu_state(App *app, const char *name, bool enabled); /* an unknown name is nothing */
/* The pattern of state_snapshot, (\d+)x(\d+)\+(-?\d+)\+(-?\d+) at the start of geometry; false when it does not
 * match or a number does not fit in an int. */
bool app_parse_geometry(const char *geometry, int *w, int *h, int *x, int *y);
PyJson *app_state_snapshot(App *app); /* the caller frees it */
bool app_save_state(App *app);        /* false when state_path is NULL or the file cannot be written */
/* NULL: read state_path; returns what was applied (the cleaned state, an empty object for none); the caller frees
 * it. It applies everything but the character: the window, the theme, the tree search, the folded groups, the tabs and
 * the sashes. The character is chosen by app_initial_char and loaded by the start-up before the restore, so a restore
 * loads nothing. */
PyJson *app_restore_state(App *app, const PyJson *state);
/* What app_run_gui does after the window exists (and its character is loaded): the DPI sizes for scaling, state_path
 * (owned by app from here; freed at once when remember is false: a window never shown has nothing to remember), the
 * rest of the state restored, and the status line the load left put back when the old start-up (00 first, then the
 * remembered or --char character) would have ended on a load: char_given, or a remembered character other than 00.
 * A remembered 00 keeps what the restore says (a theme change names itself). state is read only. */
void app_start_finish(App *app, double scaling, char *state_path, const PyJson *state, bool char_given, bool remember);
/* run_gui: finds the repository, makes the process DPI aware, reads the state, opens the window on the one
 * character app_initial_char picks (char_id when char_given, else the remembered one, else 00), restores the rest of
 * the state, and runs the main loop. 0 when the window was closed; 1 when no repository was found or Tk could
 * not start (a line on stderr). */
int app_run_gui(const char *repo_root, int char_id, bool char_given);
/* The start-up of app_run_gui alone, for move_editor_bench --startup: the same path (Tk, state read
 * and character chosen, app_new_impl with that character (repository lock, recovery, the load), app_start_finish) with the show
 * command forced to SW_HIDE, and the window destroyed at the first idle (where editor.start ends), so the main loop
 * returns. Same results as app_run_gui. */
int app_run_gui_startup(const char *repo_root, int char_id, bool char_given);
/* A program of the GUI subsystem started from a console without a redirection has no standard handles: stream (stdout
 * or stderr) is reopened on the console of the parent, when it has one. Nothing when the handle exists. */
void app_attach_console(FILE *stream);
/* f"{char_id:02X}: {name}" with the name of CHAR_BY_ID, else f"{char_id:02X}: pl{char_id:02x}" (app.py:2297-2298);
 * malloc'ed */
char *app_char_label(int char_id);

#endif
