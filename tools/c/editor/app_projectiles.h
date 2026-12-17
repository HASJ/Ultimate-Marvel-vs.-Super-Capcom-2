/* app_projectiles.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_PROJECTILES_H
#define MVC2EDITOR_APP_PROJECTILES_H

#ifndef MVC2EDITOR_APP_H
#error "app_projectiles.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_projectiles.c: the inspector's Projectiles tab (docs/superpowers/specs/2026-12-03-move-projectiles-view-design.md, part 4) ---- */

/* Adds the tab when the selected move's tree entry has a shot (an "fx" state), removes it when it has none, and
 * rebuilds its blocks when the move changed, when the tab is the selected one, or when force is true. */
void app_refresh_projectiles(App *app, bool force);
void app_projectiles_free(App *app);
/* The previews the tab built for itself so far (it builds one, once per move, only while it is the selected tab and
 * no "Preview whole move" window shows the move), and how long the last one took in seconds. For the tests. */
int app_projectiles_preview_builds(const App *app);
double app_projectiles_preview_secs(const App *app);
/* True when the selected move spawns a shot (the tab lists one); cached per move and tree. */
bool app_projectiles_move_has_shots(App *app);
/* The shot files ("shl00_01") the move mv spawns under the tree entry e, as the Projectiles tab lists them, appended to
 * stems in that order; calls gets, for each, the first set call that spawns it ("sp_shinkuu (s_pl00.c:1563)") or "". */
void app_projectiles_shot_files(App *app, const SgEntry *e, const McMove *mv, StrList *stems, StrList *calls);

#endif
