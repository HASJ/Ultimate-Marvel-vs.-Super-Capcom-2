/* app_dock.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_DOCK_H
#define MVC2EDITOR_APP_DOCK_H

#ifndef MVC2EDITOR_APP_H
#error "app_dock.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_dock.c, stage 4: the player, the timelines, the frame fields, the live readout (app.py:1751-1883,
 * 2716-2853, 2927-3383) ---- */

void app_build_dock(App *app, const char *parent);
void app_schedule_live_readout(App *app);
void app_refresh_move_timeline(App *app);
/* _current_frames: the CGFrame items of the whole animation strip (into the sequences), NULL and 0 for none; the caller frees
 * the array. The strip is every animation state of the current move, in play order, each with its split declarations
 * (app_rebuild_strip); with no strip it is the one state current_seq names. current_frame_idx counts over all of it. */
CGFrame **app_current_frames(const App *app, size_t *n);
/* The frames of the state under the cursor alone (its split declarations included), a slice of the strip, for work on
 * "the current state": its duration, timing summary, cancel panel. NULL and 0 for none; the caller frees the array. */
CGFrame **app_state_frames(const App *app, size_t *n);
/* The frames of the animation state (group, anim), its split declarations included as the strip counts them (into the
 * sequences); NULL and 0 when the character has no such state. The caller frees the array. */
CGFrame **app_anim_frames(const App *app, int64_t group, int64_t anim, size_t *n);
/* The flat index of the first frame of the state under the cursor. */
int64_t app_current_state_first_frame(const App *app);
/* The first frame of the strip state current_action names (0 when it is not in the strip). */
int64_t app_action_first_frame(const App *app);
/* Frame idx of the strip as a step of a state: the state (group, anim), the 1-based step in its frames (app_anim_frames)
 * and how many earlier parts of the strip play the same state that far (0 for its first). False outside the strip. */
bool app_strip_frame_step(const App *app, int64_t idx, int64_t *group, int64_t *anim, int *step, int *nth);
/* Rebuilds app->strip_states for the current state, move and version (the tree entry's non-effect animation states that
 * the version plays, once each), and puts the cursor back in range. Empty strip: the current state alone. On an entry
 * split into a Ground and an Air branch the strip is one branch's (state_groups_strip_items): app->strip_branch when it
 * plays the current state, else the branch that plays it, Ground first; app->strip_branch is set to the branch shown. */
void app_rebuild_strip(App *app);
/* A move or version was picked: the strip for it is built whatever state is current (the current one when it is part of it,
 * else the strip's first), and the cursor goes to the strip's first frame, current_action following it. The hit row, the
 * move and the version stay as they are. */
void app_open_strip(App *app);
/* Puts the Action box on current_action when the list shows it (no selection is made). */
void app_sync_action_choice(App *app);
/* The tree entry of the current move (app->tree_prefer first, when it holds the current state), NULL for none. */
const SgEntry *app_current_tree_entry(const App *app);
/* The tree entry with this key, NULL for none. */
const SgEntry *app_tree_entry_by_key(const App *app, const char *key);
/* A move entry of the tree was picked whatever its kind of row (a movelist row with no state of its own, a throw, a move
 * that only the tree has): when it has an animation state its strip holds, that state is opened, the strip is the
 * entry's, and the cursor is on the strip's first frame. False (nothing changed) when it has none. */
bool app_open_tree_entry(App *app, const SgEntry *entry, bool sync_hit);
/* A branch of a split move entry was picked (`branch` SG_BRANCH_GROUND or SG_BRANCH_AIR; 0 is app_open_tree_entry, which
 * opens the Ground branch of a split entry): its first state is opened, the strip is that branch's and the cursor is on its
 * first frame. False (nothing changed) when the entry has no such branch or the branch no state. */
bool app_open_tree_branch(App *app, const SgEntry *entry, unsigned branch, bool sync_hit);
/* The tree key of an editor move and of a catalog move; malloc'ed. */
char *app_editor_move_key(const EdMove *em);
char *app_catalog_move_key(const McMove *mv);
CGFrame *app_current_frame(App *app); /* _current_frame: clamps current_frame_idx; NULL for none */
void app_sync_frame_to_ui(App *app);
void app_duplicate_current_frame(App *app);
void app_delete_current_frame(App *app);
void app_refresh_timeline(App *app);
void app_first_frame(App *app);
void app_last_frame(App *app);
void app_prev_frame(App *app);
void app_next_frame(App *app);
void app_toggle_play(App *app);
void app_stop_play(App *app);
void app_dock_free(App *app);
/* Read-only runtime playback of the selected move. */
void app_open_move_preview(App *app);
/* As app_open_move_preview, with the shot file `stem` ("shl00_01") highlighted (its lanes and parts); NULL: none. */
void app_open_move_preview_shot(App *app, const char *stem);
/* Highlights the shot file `stem` in the open window (NULL or "" clears it); false when no window of a move with shots is
 * open for the selected move. app_move_preview_highlighted: the stem now highlighted, NULL for none. */
bool app_move_preview_highlight(App *app, const char *stem);
const char *app_move_preview_highlighted(const App *app);
/* The dummy's distance D of the open window (the dragged one while the mouse holds it); NAN when the window has no dummy. */
double app_move_preview_distance(const App *app);
void app_close_move_preview(App *app);
void app_move_preview_seek(App *app, int64_t tick);
int64_t app_move_preview_total(const App *app);
int64_t app_move_preview_ticks(const App *app); /* the strip's ticks: the move's total, or more for a move with shots */
int64_t app_move_preview_tick(const App *app);
/* Caller frees the text. NULL when the tick has no countdown. */
char *app_move_preview_countdown_text(const App *app, int64_t tick);
void app_move_preview_summary(App *app, const GenRow *live_row);
/* The model of the open "Preview whole move" window when it shows the editor move em; NULL otherwise (no window, a
 * ground throw, another move). */
const MovePreview *app_move_preview_model_of(const App *app, const EdMove *em);

void app_flush_live_readout(App *app);   /* _flush_live_readout (2725); also jobs (5169) */
void app_refresh_live_readout(App *app); /* _refresh_live_readout (2738); also on_theme (928) */
void app_set_folded_groups(App *app, const StrList *names); /* set_folded_groups (5680); also restore_state (5661) */
void app_on_timeline_click(App *app, double x);             /* _on_timeline_click (3216): a plain press on the blocks */
/* The x layout of the strip: edges[i] is where block i starts and edges[n] where the last one ends (a frame of 0 ticks
 * has no width). Blocks keep their share of view_w when each share is at least min_px; a narrower one gets min_px and
 * the others share what is left; when n blocks of min_px do not fit in view_w every block is min_px wide and the strip
 * is wider than the view. *total_w is the right end. Used by the drawing and by the click. */
void app_timeline_layout(const int64_t *durs, size_t n, double view_w, double min_px, double *edges, double *total_w);
/* The block under canvas x (the last one past the end, the first one before the start); n when no frame has ticks. */
size_t app_timeline_block_at(const double *edges, const int64_t *durs, size_t n, double x);
void app_timeline_key(App *app, int kind);                  /* strip keys: 0 Left, 1 Right, 2 Ctrl+Left, 3 Ctrl+Right */
/* A press on the strip at canvas (x, y): in the band above the blocks it picks the bracket there (its blocks become the
 * range, the cursor goes to its first); on the blocks it moves the cursor to the block under x (the tick under x too)
 * and, with extend (Shift held), makes the range run from the anchor to that block, else makes it that block alone.
 * On a shot row's strip it moves the shot's cursor. app_on_timeline_click is the press on the blocks without Shift. */
void app_on_timeline_press(App *app, double x, double y, bool extend);
/* Scrubbing: after a press on the blocks (not on a bracket), a drag with the left button moves the cursor to the block
 * (and tick) under the pointer, the canvas following; the range stays as the press made it. Release ends it. */
void app_on_timeline_scrub(App *app, double x);
void app_on_timeline_release(App *app);
/* Strip Selection: a contiguous range of blocks (flat frame indices of app_current_frames) kept beside the cursor. On a
 * strip other than the one the range was made on (another character, move, or a change of the strip's blocks) the
 * range is the cursor's block alone. With no frames: first and last are -1 and the count 0. Every command but Paste
 * Boxes and the group edit of a box (app_group_edit.c) acts on the cursor's frame. */
int64_t app_strip_sel_first(const App *app);
int64_t app_strip_sel_last(const App *app);
size_t app_strip_sel_count(const App *app);
bool app_strip_sel_has(const App *app, int64_t idx);
/* The range becomes the cursor's block, which is also the anchor. */
void app_strip_sel_reset(App *app);
/* The range runs from anchor to end (clamped into the strip); the cursor is not moved. */
void app_strip_select(App *app, int64_t anchor, int64_t end);
/* A bracket of the band above the strip's blocks: blocks first..last (flat indices), the startup frames of a state, one
 * active run (run counts them from 1 in the state) or the recovery frames. */
enum { APP_BRACKET_STARTUP, APP_BRACKET_ACTIVE, APP_BRACKET_RECOVERY };
typedef struct {
    int64_t first, last;
    int kind, run;
} AppStripBracket;
typedef VEC(AppStripBracket) AppStripBrackets;
/* The band's brackets, left to right: for each state of the strip that its timing (the numbers of the timing line)
 * calls an attack, its startup, each active run and its recovery; none on a shot row. The caller frees the vector. */
AppStripBrackets app_strip_brackets(App *app);
/* A right click on the strip at canvas x: the cursor goes to the block under x (the range is kept when that block is in
 * it, else it becomes the block) and, when post, the strip's menu (app->strip_menu: Duplicate Frame, Delete Frame, Copy
 * Boxes, Paste Boxes, the checkbutton Edit Selected Frames Together) opens at the screen point (x_root, y_root). False
 * on a shot row or where there is no block. */
bool app_strip_context(App *app, double x, int x_root, int y_root, bool post);
/* Copy Boxes: the cursor frame's FrameBox reference is remembered with its character (in the editor, not the system
 * clipboard). Paste Boxes: every frame of the range names that FrameBox, as one undo step; no box data is written, the
 * frames share the row as the game's data shares rows (the box form's Clone Shared on Edit separates them on an edit).
 * Refused, with the reason in the status line, on the shot view, with nothing copied, and for a copy of another
 * character. Both: Ctrl+Shift+C / Ctrl+Shift+V on the strip, the strip's menu and the Edit menu. */
void app_copy_boxes(App *app);
void app_paste_boxes(App *app);
/* How many frames of the character name FrameBox fb_idx (c_data_frame_box_uses); *outside (may be NULL) gets how many of
 * them lie outside the strip's range. The strip marks the blocks that share the cursor frame's FrameBox when it holds a
 * box and has another use; the box form's share label reads the count outside the range. */
size_t app_strip_box_uses(App *app, int64_t fb_idx, size_t *outside);
/* Shift+Left (-1) / Shift+Right (+1): the cursor moves one drawn block that way (no wrap) and the range runs from the
 * anchor to it; the canvas and the fields follow. Nothing on a shot row or a strip with no frames. */
void app_strip_sel_extend(App *app, int delta);

#endif
