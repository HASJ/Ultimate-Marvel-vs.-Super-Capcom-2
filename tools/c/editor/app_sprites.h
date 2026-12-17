/* app_sprites.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_SPRITES_H
#define MVC2EDITOR_APP_SPRITES_H

#ifndef MVC2EDITOR_APP_H
#error "app_sprites.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_sprites.c: the Sprites workspace, a picker of the loaded character's sprites ---- */

/* The thumbnails the workspace keeps at most; past it the least recently drawn goes. */
enum { APP_SPRITES_THUMB_MAX = 300 };
/* Thumbnails made between two frees of the archive's decoded cells (pl_dat_cell_cache_free): the grid's walk through a
 * character does not fill that cache with every cell of the character. */
enum { APP_SPRITES_CELL_FLUSH = 200 };
void app_build_sprites_workspace(App *app, const char *page);
/* A character switch (app_load_char): the grid, its order and its thumbnails go; the next show builds them again. */
void app_sprites_reset(App *app);
/* Brings the page up to date with the loaded character (the order, the layout, the sentence that stands for the grid
 * when there is nothing to show) and draws the visible rows. Called when the page is selected. */
void app_sprites_refresh(App *app);
/* The sprite numbers in the grid's order: the new ones (from the recipe's base_sprites on, data/sprites/char_XX.txt)
 * first, then the rest in number order. *n_new gets how many are new (may be NULL). NULL and 0 before a build. */
const int64_t *app_sprites_order(App *app, size_t *n, size_t *n_new);
/* base_sprites of the character's recipe when the archive holds sprites past it; -1 otherwise. */
int64_t app_sprites_base(App *app);
/* Scrolls the grid so that sprite spr's row is on show and draws the visible rows; false when spr is not in the grid. */
bool app_sprites_scroll_to(App *app, int64_t spr);
/* Draws the rows on show now (and two rows of margin), making the thumbnails they lack. */
void app_sprites_draw_visible(App *app);
/* What the grid holds, for the tests: the thumbnails kept, the thumbnails made so far, whether spr has one kept, and
 * the rows the last draw drew (-1 and -1 for none). */
size_t app_sprites_thumb_count(const App *app);
size_t app_sprites_render_count(const App *app);
bool app_sprites_has_thumb(const App *app, int64_t spr);
void app_sprites_drawn_rows(const App *app, int64_t *first, int64_t *last);
/* The grid's row of spr (headings count as rows); -1 when it is not in the grid. */
int64_t app_sprites_row_of(App *app, int64_t spr);
size_t app_sprites_row_count(const App *app);
/* "Go to number": the entry's text read as a sprite number, scrolled to and picked; false (the status says why) when
 * it is no sprite of the character. */
bool app_sprites_goto_typed(App *app);
/* A single click: sprite spr is picked (marked in the grid) and previewed with the boxes of the frame on show in the
 * Move workspace. It never writes. False when spr is not in the grid. */
bool app_sprites_pick(App *app, int64_t spr);
int64_t app_sprites_picked(const App *app); /* -1: none */
/* "Use for Frame" (double click, Enter, the button): the picked sprite becomes the sprite of the frame on show in the
 * Move workspace, through the frame form's Sprite field (its range check, the undo step, named "set sprite N", the dirty
 * state), then the Move workspace is shown on that frame. With no frame on show, or nothing picked, it says why (and
 * offers the way, app_cannot). False when nothing was set. */
bool app_sprites_use(App *app);
/* "Back" and Escape: the Move workspace, nothing changed. */
void app_sprites_back(App *app);
/* The button beside the frame form's Sprite field: the Sprites workspace, scrolled to the frame's sprite, picked. */
void app_sprites_open_for_frame(App *app);
void app_sprites_free(App *app);

#endif
