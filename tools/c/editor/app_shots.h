/* app_shots.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_SHOTS_H
#define MVC2EDITOR_APP_SHOTS_H

#ifndef MVC2EDITOR_APP_H
#error "app_shots.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_shots.c: a move's shots on the canvas (the same design, part 5) ---- */

/* A row a shot showed in the preview, as a step of a state: the row, the state, the 1-based step in the state's
 * frames (app_anim_frames) and the frame box the run read on it. owners: the states that hold this row on this step. */
typedef struct {
    int32_t row, box_no;
    int64_t group, anim;
    int step;
    int owners;
} AppShotSeen;
typedef VEC(AppShotSeen) AppShotSeenVec;
/* The states that show `row` of d, each with its step (appended to out): a state's frames are its rows from its first
 * one, on through each END's jump (d->loop) until a jump comes back to a row already walked, as app_anim_frames chains
 * a state's sequences. A state counts only when its frame in the editor on that step is the row's frame. When some
 * states hold the row before any jump, only those count. */
void app_shots_row_owners(App *app, const FdPlDatCharData *d, int32_t row, AppShotSeenVec *out);
/* The move's preview the shots are read from, one cache for the canvas and the Projectiles tab: the open "Preview
 * whole move" window's when it shows the move, else the one built here, only when build is true, once per move,
 * character, loaded data and staged source; kept until one of them changes. *data is the row table the preview ran on;
 * the caller frees *tmp when it is set (frame_data_free, then free). NULL when there is none; *why then says why when
 * it is known. */
const MovePreview *app_shots_model(App *app, bool build, const FdPlDatCharData **data, FdPlDatCharData **tmp,
                                   const char **why);
/* Drops the cached preview when it is of another move or data. */
void app_shots_model_check(App *app);
/* Draws on the canvas the shots of the selected move alive on the tick of the strip's current frame (while the Shots
 * switch is on), or the selected shot row's tick: their sprites and attack boxes placed against the fighter at the
 * canvas origin (ox, oy) with the dot scales sx, sy. Read-only items tagged "shot" (with "shot_sprite", "shot_box" or
 * "shot_note"). False when a redraw must stop (a sprite too large). */
bool app_shots_draw(App *app, double ox, double oy, double sx, double sy, bool face_right);
/* A click at canvas (x, y) on a drawn shot part selects the tree row of the state it shows; false when no part is
 * there. */
bool app_shots_click(App *app, double x, double y);
/* The shot parts the last redraw drew at a place, and those it could not place, for the tests. */
size_t app_shots_drawn(const App *app);
void app_shots_forget_parts(App *app);
/* True when the canvas draws the shots of the move (the switch is on and the move has one): a tick inside a frame
 * changes the picture. */
bool app_shots_follow_ticks(App *app);
/* The preview tick whose shots the last redraw drew; -1 when it drew none (for the tests). */
int32_t app_shots_tick(const App *app);
void app_shots_free(App *app);
/* ---- the preview window's stage (app_move_preview.c): the same drawing on that window's canvas ---- */
/* Draws, on the canvas `canvas`, the works of m alive on preview tick `tick`, with the stage's origin (world x 0, y 0) at
 * canvas (ox, oy) and the dot scales sx, sy: sprites at their positions, attack boxes in the editor's colours when `boxes`
 * is set (a part with no sprite always shows its boxes, with its name). A work whose position is not known is not drawn:
 * a note with its name stands apart (tag "shot_note"). Items are tagged "shot" and "shot_sprite", "shot_box", "shot_name"
 * or "shot_note". False when a redraw must stop (a sprite too large). */
bool app_shots_draw_stage(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                          const MovePreview *m, const FdPlDatCharData *d, int32_t tick);
/* What the stage adds to the drawing of the works: contacts fills the attack box (the slot of MovePreviewContact) of each
 * work that touched the dummy on `tick` (m->contacts), whatever the Boxes switch says, tagged "shot_contact";
 * highlight_stem outlines every part of the works of that shot file with a heavy line, tagged "shot_highlight" (NULL: none). */
typedef struct {
    bool contacts;
    const char *highlight_stem;
} AppShotsMarks;
bool app_shots_draw_stage_marked(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                                 const MovePreview *m, const FdPlDatCharData *d, int32_t tick, const AppShotsMarks *marks);
/* The sprite of fr at canvas (x, y) on `canvas`, as app_canvas_sprite_at on the Move workspace's. */
bool app_shots_sprite_at(App *app, const char *canvas, const CGFrame *fr, bool flip, double sx, double sy, double x,
                         double y, const char *tags, double bbox[4]);
/* 0: the shot's track is not alive on the tick; 1: alive, its position not known (draw_tick draws no part of it); 2: alive
 * and placed. */
int app_shots_track_state(const MovePreviewShot *s, int32_t tick);
/* How the track ended, for a lane's end: "freed", "left screen", "lost: <reason>", "cut" or "run ended". */
void app_shots_end_label(const MovePreviewShot *s, char *out, size_t n);
/* ---- the shot row: a "shot" item of the move tree (key: the shot file's stem) plays that shot on the canvas ---- */
/* The ticks of the selected shot row's strip: the first tick of the file's first work to the last tick of its last
 * (tail included), the tick the cursor is on, and the move's length in ticks; preview ticks, counted from 0 (the strip
 * and the Projectiles tab show them counted from 1). */
typedef struct {
    int32_t first, last, cur, total;
} AppShotRow;
/* Opens the shot row `item` of entry e: its strip and canvas show the shot from its first tick. */
void app_shots_open_row(App *app, const SgEntry *e, const SgItem *item);
/* True while the move tree's selected row is the shot row opened last: the strip and the canvas show it. */
bool app_shots_row_active(App *app);
/* The selected shot row's ticks; false when it has none (the move is not modeled, or the run made no work of it). *kinds
 * (when kinds is not NULL; the caller frees it) gets one byte per tick from first: 2 when a work alive on it has an
 * attack box, 1 when one is alive, else 0. */
bool app_shots_row_ticks(App *app, AppShotRow *out, unsigned char **kinds);
/* Moves the shot row's cursor: SHOT_ROW_SET to tick n, SHOT_ROW_STEP by n ticks (wrapping), SHOT_ROW_PLAY n ticks
 * on (looping with the Loop switch, else stopping the play on the last tick); then redraws the strip and the canvas.
 * False when no shot row is shown (nothing is done). */
enum { SHOT_ROW_SET, SHOT_ROW_STEP, SHOT_ROW_PLAY };
bool app_shots_row_move(App *app, int how, int64_t n);
/* Draws the shot row's tick on the canvas: every work of its file alive on the tick and, while the move lasts, the
 * fighter's sprite with the frame the preview shows, against the fighter's place on the shot's first tick at (ox, oy).
 * False when a redraw must stop. */
bool app_shots_draw_row(App *app, double ox, double oy, double sx, double sy, bool face_right);
/* app_canvas.c: draws the sprite of fr with its origin at canvas (x, y), tagged `tags`; bbox gets its rectangle (x0 >
 * x1 when nothing is drawn). False when the image would be too large (printed). */
bool app_canvas_sprite_at(App *app, const CGFrame *fr, bool face_right, double sx, double sy, double x, double y,
                          const char *tags, double bbox[4]);
/* A work's scale (kx, ky: scale.x, scale.y), its turn ang (rot[2], 65536 to a circle) and the dots from its position
 * it turns about (rot_ofs_x, rot_ofs_y), as src/disp.c:540-562 takes them. */
typedef struct { double kx, ky; int32_t ang; int ofs_x, ofs_y; } AppSpriteXform;
/* The frame's SPR_PRM record (zm_x, zm_y, ang, ofs_x, ofs_y, flip) when it has one (cg_zoom not 0, src/disp.c:555). */
bool app_canvas_frame_prm(const App *app, const CGFrame *fr, int64_t prm[6]);
/* As app_canvas_sprite_at, with the sprite sized and turned as the game draws a work with xf (and the frame's SPR_PRM
 * record) and mirrored about its position when flip; nothing is drawn (bbox empty) at a size of 0. The images are
 * cached with the others; app_canvas_xform_builds counts the ones made. */
bool app_canvas_sprite_xform_at(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                                double x, double y, const char *tags, double bbox[4]);
size_t app_canvas_xform_builds(void);

#endif
