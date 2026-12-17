/* app_nav.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_NAV_H
#define MVC2EDITOR_APP_NAV_H

#ifndef MVC2EDITOR_APP_H
#error "app_nav.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_nav.c, stage 3 (Task 3.5): loading a character and the navigation ---- */

bool app_load_char(App *app, int char_id, bool prompt_dirty);
void app_set_form(App *app, int form_idx);
void app_refresh_action_list(App *app, bool keep_current);
bool app_jump_to_state(App *app, int64_t group, int64_t anim_idx, bool sync_hit);
void app_refresh_move_dropdown(App *app);
void app_refresh_version_dropdown(App *app);
void app_pick_editor_move(App *app, const EdMove *em);
void app_select_catalog_move(App *app, const McMove *mv);
void app_set_version(App *app, const char *vkey);
void app_sync_hit_from_action(App *app, const ActionEntry *act);
void app_select_action(App *app, const ActionEntry *act, bool sync_hit);
void app_refresh_atck_dropdown(App *app);
void app_select_atck_no(App *app, int64_t atck_no, bool from_sync);
void app_add_hit_data_entry(App *app);
void app_refresh_statusbar(App *app);
StrList app_unsaved_areas(const App *app); /* the caller frees it */
bool app_overrides_dirty(const App *app);
void app_on_char_selected(App *app);
void app_on_palette_selected(App *app);
void app_on_form_selected(App *app);
void app_on_hit_row_spin(App *app);
void app_on_action_selected(App *app);
void app_on_move_selected(App *app);
void app_on_version_selected(App *app);
void app_on_sync_toggled(App *app);
bool app_has_attack_hitbox(const FrameBox *fb); /* _has_attack_hitbox: other sections call it too */
/* _pick_primary_state: the state a move with several states shows first; no item gives (0, 0, false) */
GenState app_pick_primary_state(App *app, const GenState *states, size_t n);
/* The same rule on catalog states (stage 5's callers): a borrowed entry of states; NULL or no item gives NULL */
const McState *app_pick_primary_mc_state(App *app, const McStatePtrs *states);
char *app_action_dropdown_label(const App *app, const ActionEntry *act); /* malloc'ed; the caller frees it */
void app_nav_free(App *app);

/* Puts the Action box on current_action when the list shows it (no selection is made). */
void app_sync_action_choice(App *app);
/* A move entry of the tree was picked whatever its kind of row (a movelist row with no state of its own, a throw, a move
 * that only the tree has): when it has an animation state its strip holds, that state is opened, the strip is the
 * entry's, and the cursor is on the strip's first frame. False (nothing changed) when it has none. */
bool app_open_tree_entry(App *app, const SgEntry *entry, bool sync_hit);
/* A branch of a split move entry was picked (`branch` SG_BRANCH_GROUND or SG_BRANCH_AIR; 0 is app_open_tree_entry, which
 * opens the Ground branch of a split entry): its first state is opened, the strip is that branch's and the cursor is on its
 * first frame. False (nothing changed) when the entry has no such branch or the branch no state. */
bool app_open_tree_branch(App *app, const SgEntry *entry, unsigned branch, bool sync_hit);

/* How many characters app_load_char has loaded into app since it was made (a refused or failed load is not counted). */
int app_load_count(const App *app);
/* How many switches app_load_char served from the characters it keeps (char_keep.h) since the App was made. */
int app_keep_hits(const App *app);
/* Forgets the kept characters and the shown character's right to be kept (app_nav.c): the editor is about to write, or has written,
 * files of the repository. */
void app_keep_clear(App *app);

#endif
