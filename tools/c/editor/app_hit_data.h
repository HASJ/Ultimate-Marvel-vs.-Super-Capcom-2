/* app_hit_data.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_HIT_DATA_H
#define MVC2EDITOR_APP_HIT_DATA_H

#ifndef MVC2EDITOR_APP_H
#error "app_hit_data.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_hit_data.c, stage 4: the HitData fields (app.py:3968-4250) ---- */

void app_sync_whiff_special_ui(App *app);
void app_sync_hit_data_to_ui(App *app);
void app_hit_data_free(App *app);

HitData *app_current_hit_data(App *app); /* _current_hit_data (3968); NULL: None */
bool app_on_hit_data_changed(App *app);  /* false when a pending form edit is invalid */
void app_on_vector_slider(App *app);     /* _on_vector_slider (4087) */
void app_apply_kd_preset(App *app);      /* _apply_kd_preset (4185) */
void app_on_bounce_changed(App *app);    /* _on_bounce_changed (4222) */
/* "Against an Airborne Opponent" (air_hit_rules, src/pl_bounce.c; kept in the hit row's BounceRule) */
extern const char *const APP_AIR_LEVELS[3]; /* Both versions, Light version, Heavy version */
extern const char *const APP_AIR_DOWNS[3];  /* the hit row's own reaction, soft knockdown, hard knockdown */
void app_on_air_changed(App *app);       /* a field of the block was edited */
/* "Also Decided Outside This Hit Row": what lib/hit_audit.h finds for the hit row and state on show */
#define APP_AUDIT_NONE "Nothing found: the hit row and the rules on this tab decide this hit."
void app_sync_hit_audit(App *app);
void app_on_air_level_selected(App *app); /* the Version choice: the fields show that version */
/* The airborne rule of the version on show for the current hit row, NULL when it has none; mutable for the canvas's
 * drag, which goes through app_air_launch_set. */
const BounceAir *app_air_shown(const App *app);
void app_air_launch_set(App *app, int64_t vector, int64_t power); /* the canvas's drag of the arrow's tip */
/* "Against a Grounded Opponent" (ground_hit_rules, src/pl_bounce.c; kept in the hit row's BounceRule): the same form
 * as the airborne block, with its own Version choice */
void app_on_ground_changed(App *app);
void app_on_ground_level_selected(App *app);
const BounceAir *app_ground_shown(const App *app); /* the grounded rule of the version on show, NULL when none */

#endif
