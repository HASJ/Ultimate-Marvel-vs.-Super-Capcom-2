/* app_movelist.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_MOVELIST_H
#define MVC2EDITOR_APP_MOVELIST_H

#ifndef MVC2EDITOR_APP_H
#error "app_movelist.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_movelist.c, stage 5: the Movelist workspace and the overrides (app.py:1920-1930, 4768-4935) ---- */

void app_build_movelist_workspace(App *app, const char *page);
void app_refresh_override_panel(App *app);
void app_refresh_movelist_table(App *app);
void app_apply_overrides_to_page(App *app);
void app_override_field_edited(App *app, const char *field);
void app_override_flag_edited(App *app, const char *flag);
void app_override_traits_edited(App *app);
void app_movelist_free(App *app);

#endif
