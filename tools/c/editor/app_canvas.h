/* app_canvas.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_CANVAS_H
#define MVC2EDITOR_APP_CANVAS_H

#ifndef MVC2EDITOR_APP_H
#error "app_canvas.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_canvas.c, stage 4: the canvas (app.py:1324-1385, 3388-3769; key_actions.py:359-387) ---- */

void app_build_centre(App *app, const char *parent);
void app_redraw_canvas(App *app);
bool app_try_redraw_canvas(App *app); /* false if the redraw stopped early */
/* While defer is set, app_redraw_canvas and app_refresh_projectiles do no drawing and only note that they are owed: a
 * batch of picks whose canvas and Projectiles tab nobody reads (the whole-cast test picks every row of the Move tree
 * and reads the strip and the cursor) skips decoding a sprite and building the tab per pick. Clearing it pays what is
 * owed once, so the canvas and the tab show the last pick as they would have. */
void app_defer_redraws(App *app, bool defer);
void app_center_canvas(App *app);
/* _get_frame_box: char_data->frame_boxes[fb_idx], or a zero FrameBox that the next call clears when there is no
 * character or fb_idx is out of range (Python's new FrameBox()) */
FrameBox *app_get_frame_box(App *app, int64_t fb_idx);
void app_clear_sprite_cache(App *app); /* sprite_cache.clear() (app.py:2316, 2358, 2383, 3477) */
void app_toggle_layer(App *app, int n);
void app_key_layer(App *app); /* key_layer: the digit of key_ctx_keysym */
void app_key_zoom_in(App *app);
void app_key_zoom_out(App *app);
void app_canvas_free(App *app);

int64_t app_get_slot_raw(const App *app, const FrameBox *fb, const char *slot);   /* _get_slot_raw (3406) */
void app_set_slot_raw(App *app, FrameBox *fb, const char *slot, int64_t value);   /* _set_slot_raw (3411) */
int64_t app_resolve_box_for_slot(App *app, const FrameBox *fb, const char *slot, HitBox **hb); /* (3415); *hb NULL: None */
/* _ensure_unshared_for_drag (3682); also key_actions.py:301. With Clone Shared on Edit on, clones the FrameBox of the
 * frame on show when any other frame names it, then the selected slot's HitBox when another FrameBox names it, once per
 * drag (drag_cloned_done); returns what this call cloned. */
AppBoxClone app_ensure_unshared_for_drag(App *app);
void app_on_canvas_hover(App *app, double x, double y);     /* _on_canvas_hover (3641); also the hover readout */
void app_on_canvas_leave(App *app);                         /* <Leave>: the hover readout is cleared */
void app_on_canvas_lpress(App *app, double x, double y);    /* _on_canvas_lpress (3656) */
void app_on_canvas_ldrag(App *app, double x, double y);     /* _on_canvas_ldrag (3705) */
void app_on_canvas_lrelease(App *app);                      /* _on_canvas_lrelease (3750); the event is unused */
void app_on_canvas_pan_start(App *app, double x, double y); /* _on_canvas_pan_start (3762) */
void app_on_canvas_pan_move(App *app, double x, double y);  /* _on_canvas_pan_move (3765) */

/* app_canvas.c: draws the sprite of fr with its origin at canvas (x, y), tagged `tags`; bbox gets its rectangle (x0 >
 * x1 when nothing is drawn). False when the image would be too large (printed). */
bool app_canvas_sprite_at(App *app, const CGFrame *fr, bool face_right, double sx, double sy, double x, double y,
                          const char *tags, double bbox[4]);
/* The frame's SPR_PRM record (zm_x, zm_y, ang, ofs_x, ofs_y, flip) when it has one (cg_zoom not 0, src/disp.c:555). */
bool app_canvas_frame_prm(const App *app, const CGFrame *fr, int64_t prm[6]);
/* As app_canvas_sprite_at, with the sprite sized and turned as the game draws a work with xf (and the frame's SPR_PRM
 * record) and mirrored about its position when flip; nothing is drawn (bbox empty) at a size of 0. The images are
 * cached with the others; app_canvas_xform_builds counts the ones made. */
bool app_canvas_sprite_xform_at(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                                double x, double y, const char *tags, double bbox[4]);
size_t app_canvas_xform_builds(void);

#endif
