/* app_group_edit.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_GROUP_EDIT_H
#define MVC2EDITOR_APP_GROUP_EDIT_H

#ifndef MVC2EDITOR_APP_H
#error "app_group_edit.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_group_edit.c: an edit of a box on every selected frame of the strip (Strip Selection, stage 2) ---- */

/* app_group_targets' flags: make the clones (without it nothing changes, the counts say what would be cloned); stop at
 * the FrameBoxes (an edit of the slot's HitBox ID, which changes no HitBox) */
enum { APP_GROUP_UNSHARE = 1, APP_GROUP_FRAME_BOXES = 2 };
/* The switch "Edit Selected Frames Together" (a checkbutton in the Edit menu, named "group_edit" for app_menu_entry, and
 * in the strip's menu; remembered as "group_edit" in the state file; on by default). Off, every edit acts on the frame
 * on show only. */
#define APP_GROUP_EDIT_LABEL "Edit Selected Frames Together"
bool app_group_edit_on(App *app);
/* The distinct FrameBoxes and HitBoxes of slot on the strip's selected frames. 0: no group edit (the switch is off, the
 * range is one block or does not hold the cursor, the slot is push_box, the shot view, no data): the caller edits the
 * frame on show as before. -1: refused, the reason in why (a table that cannot take the clones, a HitBox not in the
 * table); nothing changed. 1: *out is filled (free it with app_group_targets_free). A selected frame whose FrameBox has
 * nothing in the slot is skipped. With Clone Shared on Edit on, a FrameBox that a frame outside the selection also
 * names is cloned once and every selected frame that named it names the clone; then a HitBox of the slot that any other
 * FrameBox (or another slot of these) names is cloned once and the slot of every FrameBox of the edit that named it
 * names the clone; so the edit changes no frame outside the selection. Without APP_GROUP_UNSHARE the counts say what
 * would be cloned and nothing changes. */
int app_group_targets(App *app, const char *slot, unsigned flags, AppGroupTargets *out, char *why, size_t why_n);
void app_group_targets_free(AppGroupTargets *t);
/* The undo step's name of a group edit: "move atk box on 8 frames" (valid until the next call). */
const char *app_group_undo_name(const char *verb, const char *slot, size_t frames);
/* The status line after a group edit: "Moved atk box on 8 frames (2 FrameBoxes; 1 cloned because frames outside the
 * selection use it; 1 frame has no box in this slot). Ctrl+Z to undo." past is the verb as the line starts it. */
void app_group_status(App *app, const char *past, const char *slot, const AppGroupTargets *t);
void app_group_edit_free(App *app); /* the drag's targets */
/* A change of the HitBoxes' own numbers (x, y, half-width, half-height; the nudge's and the drag's) from each target's
 * orig: false, with the refusal in the status line naming the first frame whose box would leave the box form's range
 * (X and Y -2048 to 2048, Half-W and Half-H 1 to 2048; only the changed fields are checked). what is the step's verb. */
bool app_group_delta_fits(App *app, const AppGroupTargets *t, const char *slot, const char *what, int64_t dx,
                          int64_t dy, int64_t dw, int64_t dh);
/* Each target HitBox becomes its orig plus the change. */
void app_group_apply_delta(App *app, const AppGroupTargets *t, int64_t dx, int64_t dy, int64_t dw, int64_t dh);
/* After a group edit: the frame's fields, the strip's marks and the share label when it cloned rows, else the box form. */
void app_group_refresh(App *app, const AppGroupTargets *t);
/* The canvas drag of a range, at its first motion past the click slop: app_group_targets with the clones, kept in
 * app->group_drag_targets (app->group_drag set). 0: no group drag (the drag edits the frame on show as before); -1:
 * refused, the reason in the status line, nothing changed. Clones count as a change of the drag (drag_moved). */
int app_group_drag_begin(App *app);
/* A motion of a group drag: shown is the new box the drag gives the frame on show (HitBox shown_hb); every target
 * becomes its value at the drag's start plus the same change. False: the change would take a box out of the form's
 * range (the status says which frame), and the boxes keep the last motion's values. */
bool app_group_drag_motion(App *app, int64_t shown_hb, const HitBox *shown);
/* The release: when the group drag changed something, the step's name ("move atk box on 8 frames", valid until the next
 * call), the form, the strip and the status refreshed; NULL otherwise. Ends the group drag either way. */
const char *app_group_drag_end(App *app, bool moved);
int64_t app_frame_dur(const App *app, const CGFrame *fr);   /* _frame_dur (2940) */
int64_t *app_current_invuln_spans(App *app, size_t *n);     /* _current_invuln_spans (2971): n (start, end) pairs, malloc'ed */
void app_advance_ticks(App *app, int64_t ticks);            /* _advance_ticks (3297) */
void app_next_tick(App *app);                               /* next_tick (3293) */
void app_on_frame_fields_changed(App *app);                 /* _on_frame_fields_changed (3031) */

#endif
