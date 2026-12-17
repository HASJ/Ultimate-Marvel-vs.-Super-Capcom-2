/* app_assists.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_ASSISTS_H
#define MVC2EDITOR_APP_ASSISTS_H

#ifndef MVC2EDITOR_APP_H
#error "app_assists.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_assists.c, stage 5: the Assists & Timers workspace (app.py:1900-1919, 4471-4763) ---- */

enum { APP_SRC_DEBOUNCE_MS = 500 }; /* SRC_DEBOUNCE_MS (app.py:186) */
void app_build_assist_workspace(App *app, const char *page);
void app_refresh_assist_panel(App *app);
char *app_assist_ctx_text(const App *app); /* for tests: the kept slots' jump contexts, one line each; malloc'ed */
void app_assist_changed(App *app, const char *slot, const char *field, bool has_entry, int64_t entry);
void app_timer_changed(App *app, const char *macro);
bool app_stage_op(App *app, const SrcOp *op);
void app_jump_to_assist_move(App *app, const char *slot);
void app_jump_to_macro(App *app, const char *macro, bool has_level, int64_t level);
void app_assists_free(App *app);

#endif
