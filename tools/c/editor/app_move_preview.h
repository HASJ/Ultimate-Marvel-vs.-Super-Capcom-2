/* app_move_preview.h: the section of app.h that the banner below names. app.h includes it, at its end, and nothing else
 * does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_MOVE_PREVIEW_H
#define MVC2EDITOR_APP_MOVE_PREVIEW_H

#ifndef MVC2EDITOR_APP_H
#error "app_move_preview.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_move_preview.c: the "Preview whole move" window, a read-only runtime playback of the selected move
 * ---- */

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

#endif
