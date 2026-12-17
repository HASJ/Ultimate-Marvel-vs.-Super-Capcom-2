/* app_inspector.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_INSPECTOR_H
#define MVC2EDITOR_APP_INSPECTOR_H

#ifndef MVC2EDITOR_APP_H
#error "app_inspector.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_inspector.c, stage 4: the inspector notebook (app.py:1454-1750; key_actions.py:59-74) ---- */

void app_build_inspector(App *app, const char *parent);
void app_key_inspector(App *app, int delta);
void app_key_inspector_next(App *app);
void app_key_inspector_prev(App *app);
void app_inspector_free(App *app);

#endif
