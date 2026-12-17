/* app_cancel.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_CANCEL_H
#define MVC2EDITOR_APP_CANCEL_H

#ifndef MVC2EDITOR_APP_H
#error "app_cancel.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_cancel.c, stage 4: the bounce and cancel fields and the physics readouts (app.py:4251-4456) ---- */

void app_sync_cancel_to_ui(App *app);
void app_update_physics_readouts(App *app);
void app_cancel_free(App *app);

void app_on_cancel_changed(App *app);         /* _on_cancel_changed (4345) */
void app_on_cancel_separate_changed(App *app);
void app_on_rbeat_changed(App *app);           /* reverse beat on/off or percent: the character's override row */
void app_on_rbeat_default_changed(App *app);   /* reverse beat "Use Default": removes or writes the override row */
void app_on_chains_changed(App *app);          /* "Chains": writes or removes the character's row of chain_off_rules[] */
void app_on_from_add(App *app);                /* "Add From": the selected normal may be cancelled into from the source */
void app_on_from_remove(App *app);             /* "Remove From": drops the selected normal's rows for the source */
void app_sync_pds_to_ui(App *app);             /* refreshes Inspector Tab 2 PDS controls */
void app_on_pds_exempt_changed(App *app);      /* toggles active hit row in pds_rules[] */
void app_on_pds_opt_changed(App *app);         /* updates active hit row in pds_move_opts[] */
void app_on_pds_share_move(App *app);          /* assigns shared group ID across current move's hit rows */
void app_on_pds_split_move(App *app);          /* assigns distinct explicit group IDs across current move's hit rows */
void app_on_pds_install_changed(App *app);     /* toggles current character's install in pds_exempt_installs[] */
void app_apply_normal_whiff_table(App *app);  /* _apply_normal_whiff_table (4377); also the Gauge workspace (1948) */
void app_apply_special_whiff(App *app);       /* _apply_special_whiff (4386) */

#endif
