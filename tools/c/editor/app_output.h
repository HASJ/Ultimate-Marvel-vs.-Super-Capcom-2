/* app_output.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_OUTPUT_H
#define MVC2EDITOR_APP_OUTPUT_H

#ifndef MVC2EDITOR_APP_H
#error "app_output.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_output.c: the Output pane and the day's log file ---- */

typedef enum { APP_OUT_STATUS, APP_OUT_JOB, APP_OUT_ERROR } AppOutKind;
enum { APP_OUTPUT_MAX_LINES = 3000 }; /* the lines the pane keeps when output_max_lines is 0 */
extern const char APP_OUTPUT_OPEN_NAME[]; /* "Output pane open": in app->folded_groups while the pane is open */
/* Builds the pane, folded, packed at the bottom of the root: call it after the status bar is packed and before the
 * workspaces. Lines appended before it are shown then. */
void app_build_output_pane(App *app);
/* One line "HH:MM:SS  text" of the kind (its tag) at the end of the pane and in the day's log file. */
void app_output_append(App *app, AppOutKind kind, const char *text);
/* The text the pane got last, as given; NULL for none. */
const char *app_output_last(const App *app);
/* An error the user must see: an error line in the pane, the same text as the status line (not logged twice), the pane
 * unfolded, and "error: <text>" on stderr as before. */
void app_report_error(App *app, const char *fmt, ...) UTIL_PRINTF(2, 3);
/* app_report_error for a helper that has only the Tkc: the App whose pane was built on tk (stderr alone when none).
 * The same text twice in a row adds one line and opens the pane once. */
void app_report_error_tk(Tkc *tk, const char *fmt, ...) UTIL_PRINTF(2, 3);
char *app_output_text(const App *app); /* the pane's whole text; malloc'ed */
bool app_output_folded(const App *app);
void app_output_show(App *app);       /* unfolds the pane */
void app_output_sync_fold(App *app);  /* folds or unfolds the pane as app->folded_groups says */
void app_output_apply_theme(App *app); /* the text's colours and the error tag's, from the theme */
/* The folder of the day's log files (NULL: none); the pane's text so far is appended to today's file at once. The
 * start-up gives <repo>/backups/move_editor/logs when it remembers state; the tests give a folder under test_tmp(). */
void app_output_set_log_dir(App *app, const char *dir);
void app_output_free(App *app);

#endif
