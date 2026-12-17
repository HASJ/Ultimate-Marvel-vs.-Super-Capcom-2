/* app_test_game.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_TEST_GAME_H
#define MVC2EDITOR_APP_TEST_GAME_H

#ifndef MVC2EDITOR_APP_H
#error "app_test_game.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_test_game.c, stage 6: Test in Game (app.py:5392-5557) ---- */

void app_test_in_game(App *app);
/* Push Edits to Game: the data edits sent to the running test game, which reads the character again; says why with
 * app_cannot when it cannot. */
void app_push_edits(App *app);
/* app_jobs.c, the push's job: replaces dat_to and page_to with dat_from and page_from through app->test_backup,
 * sends RELOAD char_id to the port of port_file and reports the game's answer. app_push_settle ends a running push and
 * joins its worker (before the journal is restored or freed). */
bool app_start_push_job(App *app, int char_id, const char *dat_from, const char *dat_to, const char *page_from,
                        const char *page_to, const char *port_file);
bool app_push_running(const App *app);
void app_push_settle(App *app);
bool app_test_game_running(App *app);
/* The whole preparation on the calling thread, a source build included (the tests' synchronous form; Test in Game
 * runs the build as a job). err, when set, is the caller's. */
bool app_prepare_temp_test_patch(App *app, bool include_src_c, char **err);
/* app_jobs.c's poll calls it with the test build's result: on success the runtime is published, the live sources are
 * restored and the game starts; otherwise every file is restored and the failure is reported. */
void app_test_build_done(App *app, bool ok, bool cancelled, const char *msg);
/* The editor goes away during the test build: the journal stays on disk for the next start's recovery. */
void app_test_build_abandoned(App *app);
bool app_restore_temp_test_patch(App *app);
bool app_test_recover(App *app);
bool app_test_pending(const App *app);
void app_stop_test_for_close(App *app);
void app_test_game_free(App *app);

#endif
