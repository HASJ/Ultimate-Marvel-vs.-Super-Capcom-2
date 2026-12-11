/* Keyboard commands that need no inspector/canvas panel and the shell's tooltips / key-hint wiring, ported from
 * tools/move_editor/key_actions.py lines 26-242 and 389-408.
 *
 * Python methods of KeyActionsMixin deferred to later stages:
 *   - Stage 3 (Move workspace and key dispatcher):
 *       key_workspace_n and app.py's key dispatcher.
 *   - Stage 4+ (inspector notebook, canvas hitbox editing, box layers, and zoom):
 *       key_inspector, key_inspector_next, key_inspector_prev,
 *       _key_shift, _frame_slots, key_box_cycle, key_box_next, key_box_prev, _box_undo, _nudge_box,
 *       key_box_move, key_box_resize, key_box_delete, key_box_add, toggle_layer, key_layer,
 *       _zoom, key_zoom_in, key_zoom_out.
 *
 * Withdrawn-root behaviour: when "." is withdrawn (headless tests), key_goto and key_help immediately withdraw their
 * transient toplevels and keep them withdrawn on reuse so no window flashes or steals focus. */
#ifndef MVC2EDITOR_KEY_ACTIONS_H
#define MVC2EDITOR_KEY_ACTIONS_H

#include "app.h"
#include "move_tree_view.h"

void key_actions_init(App *app);                           /* _init_key_state */
void key_show_move_workspace(App *app);                    /* _show_move_workspace */
void key_find(App *app);
void key_workspace(App *app, int n);                       /* 1 to 5; anything else is nothing */
void key_tree_pick(App *app);
void key_tree_fold(App *app);
void key_tree_unfold(App *app);
MtvMatches key_goto_results(App *app, const char *query);  /* goto_results, then character rows (entry NULL); the caller frees */
void key_goto(App *app);
void key_goto_choose(App *app, int index);                 /* index below 0: the highlighted row */
void key_goto_close(App *app);
void key_help(App *app);
void key_help_close(App *app);
void key_add_hints(App *app);                              /* _add_key_hints */

#endif