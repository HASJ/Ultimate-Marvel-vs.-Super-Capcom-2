/* app_pds.h: the section of app.h that the banner below names. app.h includes it, at its end, and nothing else
 * does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_PDS_H
#define MVC2EDITOR_APP_PDS_H

#ifndef MVC2EDITOR_APP_H
#error "app_pds.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_pds.c: the Inspector's PDS controls and their sync with src/pl_pds.c (pds_rules, pds_move_opts,
 * pds_exempt_installs) ---- */

void app_sync_pds_to_ui(App *app);             /* refreshes Inspector Tab 2 PDS controls */
void app_on_pds_exempt_changed(App *app);      /* toggles active hit row in pds_rules[] */
void app_on_pds_opt_changed(App *app);         /* updates active hit row in pds_move_opts[] */
void app_on_pds_share_move(App *app);          /* assigns shared group ID across current move's hit rows */
void app_on_pds_split_move(App *app);          /* assigns distinct explicit group IDs across current move's hit rows */
void app_on_pds_install_changed(App *app);     /* toggles current character's install in pds_exempt_installs[] */

#endif
