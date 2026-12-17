/* app_boxes.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_BOXES_H
#define MVC2EDITOR_APP_BOXES_H

#ifndef MVC2EDITOR_APP_H
#error "app_boxes.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_boxes.c, stage 4: the hitbox editor (app.py:1386-1453, 3774-3963; key_actions.py:244-357) ---- */

void app_key_box_next(App *app);
void app_key_box_prev(App *app);
void app_key_box_move(App *app);   /* the arrow of key_ctx_keysym; Shift in key_ctx_state */
void app_key_box_resize(App *app); /* the arrow of key_ctx_keysym; Shift in key_ctx_state */
void app_key_box_delete(App *app);
void app_key_box_add(App *app);
void app_boxes_free(App *app);

void app_build_hitbox_editor(App *app, const char *parent); /* the hitbox part of _build_centre (1386-1452) */
void app_sync_hitbox_fields_to_ui(App *app);                /* _sync_hitbox_fields_to_ui (3798) */
size_t app_frame_slots(App *app, const char *out[8]);       /* _frame_slots (key_actions.py:245); APP_BOX_SLOT_ORDER strings */
void app_add_box_to_slot(App *app);                         /* _add_box_to_slot (3850) */
void app_on_hb_flags_changed(App *app);                     /* _on_hb_flags_changed (3909) */
void app_on_hb_lift_changed(App *app);                      /* _on_hb_lift_changed (3928) */
bool app_nudge_box(App *app, int dx, int dy, int dw, int dh, const char *what); /* _nudge_box (key_actions.py:287) */

/* How many frames besides one name FrameBox fb_idx (app_boxes.c): an edit of a frame clones the row when this is not 0. */
size_t app_box_other_frames(App *app, int64_t fb_idx);
/* " FrameBox cloned because 7 other frames use it." and " HitBox cloned because other FrameBoxes use it.", for the
 * clones c holds (nothing for none): the end of an edit's status line (app_boxes.c). */
void app_box_clone_note(StrBuf *sb, AppBoxClone c);

#endif
