/* app_dialogs.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_DIALOGS_H
#define MVC2EDITOR_APP_DIALOGS_H

#ifndef MVC2EDITOR_APP_H
#error "app_dialogs.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_dialogs.c, stage 6: the backup and git windows (app.py:5225-5391) ---- */

void app_open_backup_dialog(App *app);
void app_open_git_dialog(App *app);
void app_dialogs_free(App *app);

#endif
