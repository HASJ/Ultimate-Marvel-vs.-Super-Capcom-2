/* app_jobs.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_JOBS_H
#define MVC2EDITOR_APP_JOBS_H

#ifndef MVC2EDITOR_APP_H
#error "app_jobs.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_jobs.c, stage 6: Measure & Update Movelist, Rebuild EXE (app.py:5091-5224) ---- */

/* Measure & Update Movelist: the selected move (the Movelist workspace's row when it is on show, else the Move workspace's
 * move with all its versions), measure_movelists --moves; a selection that cannot be measured asks whether to measure the
 * whole character instead. Measure Whole Character: --chars, as app_start_measure (Update movelist (.ml) on Save). */
void app_measure_movelist(App *app);
void app_measure_whole_character(App *app);
/* Save, Rebuild & Measure: Save when anything is unsaved, Rebuild EXE when app_rebuild_needed says so after it, then the
 * measurement of the selection (its question first), with no box between the steps and one result at the end (a status
 * line, or app_report_error naming the step that failed). Cancel cancels the running step and the rest. */
void app_save_rebuild_measure(App *app);
bool app_chain_running(const App *app); /* a Save, Rebuild & Measure is under way */
void app_on_rebuild_exe(App *app);
bool app_measure_running(const App *app);
bool app_rebuild_running(const App *app);
void app_start_measure(App *app, int char_id);
/* Test in Game's temporary build as a job: builds root's ports/build and installs into prefix on a worker thread,
 * under the "Test" mutation the caller holds; the poll that takes the result calls app_test_build_done. False when it
 * did not start (the status and a box say why). */
bool app_start_test_build(App *app, const char *root, const char *prefix);
bool app_test_build_running(const App *app);
/* The status bar's Cancel: stops the running job. A measurement stops its game and writes nothing (its cancel file);
 * a build stops cmake --build (not while it installs). The job then ends as cancelled, with no message box. */
void app_jobs_cancel(App *app);
/* A failed build's message box: the first line of msg, the last 15 lines of the output after it, and a pointer to
 * the Output pane; malloc'ed. */
char *app_failed_build_text(const char *msg);
int app_jobs_live_workers(void); /* worker threads that have not returned yet (tests) */
void app_jobs_free(App *app);

/* app_jobs.c, the push's job: replaces dat_to and page_to with dat_from and page_from through app->test_backup,
 * sends RELOAD char_id to the port of port_file and reports the game's answer. app_push_settle ends a running push and
 * joins its worker (before the journal is restored or freed). */
bool app_start_push_job(App *app, int char_id, const char *dat_from, const char *dat_to, const char *page_from,
                        const char *page_to, const char *port_file);
bool app_push_running(const App *app);
void app_push_settle(App *app);

#endif
