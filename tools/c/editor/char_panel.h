/* char_panel.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_CHAR_PANEL_H
#define MVC2EDITOR_CHAR_PANEL_H

#ifndef MVC2EDITOR_APP_H
#error "char_panel.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- char_panel.c, stage 5: the Character workspace (char_panel.py, app.py:1884-1899) ---- */

int app_char_columns(int width);
void app_build_character_workspace(App *app, const char *page);
void app_refresh_src_panels(App *app, bool rebuild);
void app_refresh_character_panel(App *app, bool rebuild);
void app_char_layout(App *app, bool force, int width_override); /* <= 0 reads char_box width */
/* _char_commit and _char_commit_const up to _stage_op: true when *op is to be staged (op->key is ident). A bad
 * property value refreshes the panel; a bad constant is marked and reported in the status. */
bool app_char_field_op(App *app, const char *ident, SrcOp *op);
void app_char_panel_free(App *app);

#endif
