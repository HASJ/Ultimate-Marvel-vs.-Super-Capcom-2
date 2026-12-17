/* app_cannot.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_CANNOT_H
#define MVC2EDITOR_APP_CANNOT_H

#ifndef MVC2EDITOR_APP_H
#error "app_cannot.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_cannot.c: a command that cannot act says why and offers the way ---- */

typedef void (*AppWayFn)(App *app);
/* The reason as the status line (a status line of the Output pane too) and, with a way, the status bar's way button
 * labelled way_label: pressing it (or Enter on it) runs way, then then (NULL: nothing more). way NULL: no button. */
void app_cannot(App *app, const char *why, const char *way_label, AppWayFn way, AppWayFn then);
void app_cannot_clear(App *app);         /* takes the button away (the next status text, command or workspace does) */
bool app_cannot_offered(const App *app); /* the button is on show with a way */
void app_cannot_press(App *app);         /* what the button does; nothing while none is offered */
void app_build_cannot_button(App *app, const char *bar); /* the status bar's button, unpacked */
void app_cannot_wire(App *app);          /* after the workspaces exist: a switch takes the button away */
void app_cannot_free(App *app);
/* The commands as the keys (app_keys.c) and the menus (app_shell.c) run them: each checks what it needs and, when that
 * is missing, says why with app_cannot instead of acting; else it runs the section's function. */
bool app_move_ws_shown(App *app); /* the Move workspace is the selected one (true before the workspaces exist) */
void app_cmd_dup_frame(App *app);
void app_cmd_del_frame(App *app);
void app_cmd_discard(App *app);
void app_cmd_strip_extend(App *app, int dir); /* the frame strip's range and its Copy / Paste Boxes */
void app_cmd_copy_boxes(App *app);
void app_cmd_paste_boxes(App *app);
void app_cmd_box_add(App *app);
void app_cmd_box_delete(App *app);
void app_cmd_box_move_key(App *app);   /* app_key_box_move: the arrow of key_ctx_keysym */
void app_cmd_box_resize_key(App *app); /* app_key_box_resize */
void app_cmd_nudge(App *app, int dx, int dy, int dw, int dh, const char *what); /* app_nudge_box, what "move"/"resize" */
void app_cmd_play(App *app);
void app_cmd_frame_back(App *app);
void app_cmd_frame_fwd(App *app);
void app_cmd_frame_first(App *app);
void app_cmd_frame_last(App *app);
void app_cmd_state_prev(App *app);
void app_cmd_state_next(App *app);
void app_cmd_tree_pick(App *app);
void app_cmd_tree_fold(App *app);
void app_cmd_tree_unfold(App *app);
void app_cmd_zoom_in(App *app);
void app_cmd_zoom_out(App *app);
void app_cmd_center(App *app);
void app_cmd_layer(App *app, int n);  /* app_toggle_layer */
void app_cmd_layer_key(App *app);     /* app_key_layer: the digit of key_ctx_keysym */
void app_cmd_box_next(App *app);
void app_cmd_box_prev(App *app);
void app_cmd_attack_goto(App *app); /* app_attack_goto_move (app_gauge.c) */
/* The batch commands of the attack rows (app_tables_batch.c): from another workspace they offer the Tables workspace;
 * with no row selected they offer to select every row; Copy with several rows offers the selected row alone; Paste
 * with nothing copied, or a copy of another character, says so. */
void app_cmd_attack_scale(App *app);
void app_cmd_attack_copy(App *app);
void app_cmd_attack_paste(App *app);
void app_cmd_attack_select_all(App *app);

#endif
