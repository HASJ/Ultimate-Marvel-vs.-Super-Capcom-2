/* app_keys.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_KEYS_H
#define MVC2EDITOR_APP_KEYS_H

#ifndef MVC2EDITOR_APP_H
#error "app_keys.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_keys.c, stage 3 (Task 3.7): the key dispatcher, the panes, the state step ---- */

void app_bind_shortcuts(App *app);
bool app_press_key(App *app, const char *spec, const char *widget, unsigned state);
void app_cycle_pane(App *app, int delta);
void app_step_state(App *app, int delta);
void app_keys_free(App *app);

#endif
