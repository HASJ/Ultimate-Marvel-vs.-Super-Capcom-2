/* app_tree.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_TREE_H
#define MVC2EDITOR_APP_TREE_H

#ifndef MVC2EDITOR_APP_H
#error "app_tree.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_tree.c, stage 3 (Task 3.7): the Move workspace's panes, sashes, tree foot and move tree ---- */

void app_build_move_workspace(App *app, const char *page);
void app_populate_move_tree(App *app);
void app_sync_tree_highlight(App *app);
/* The strip cursor went into another state: the highlight follows to that state's row under the highlighted row's entry. */
void app_follow_tree_highlight(App *app);
bool app_apply_saved_sashes(App *app);
void app_read_sashes(App *app, PyJson *sashes_obj);
void app_tree_free(App *app);

/* The tree entry of the current move (app->tree_prefer first, when it holds the current state), NULL for none. */
const SgEntry *app_current_tree_entry(const App *app);
/* The tree entry with this key, NULL for none. */
const SgEntry *app_tree_entry_by_key(const App *app, const char *key);
/* The tree key of an editor move and of a catalog move; malloc'ed. */
char *app_editor_move_key(const EdMove *em);
char *app_catalog_move_key(const McMove *mv);

#endif
