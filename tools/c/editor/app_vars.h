/* app_vars.h: the section of app.h that the banner below names. app.h includes it, at the place the section
 * stood, and nothing else does: it needs App and the types above struct App. */
#ifndef MVC2EDITOR_APP_VARS_H
#define MVC2EDITOR_APP_VARS_H

#ifndef MVC2EDITOR_APP_H
#error "app_vars.h is included by app.h only: it needs App and the types above struct App"
#endif

/* ---- app_vars.c, stage 3 (Task 3.4): the constants of app.py:149-191 the sections share, and the state ---- */

extern const AppBoxColor APP_BOX_COLORS[8];      /* BOX_COLORS */
extern const char *const APP_BOX_SLOT_ORDER[8];  /* BOX_SLOT_ORDER */
extern const char *const APP_LIVE_COLS[5];       /* LIVE_COLS: "st", "act", "rec", "hit", "blk" */
enum { APP_LIVE_DEBOUNCE_MS = 150 };             /* LIVE_DEBOUNCE_MS */
extern const char *const APP_LIVE_DIFF_BG;       /* LIVE_DIFF_BG: "#ffb3b3" */
/* The state of __init__ (app.py:345-448) and _init_vars with the choice models (451-459): parses the bounce rules,
 * the cancel rules and the whiff gauge table of repo_root, makes every Tk variable once with its Python default. Run
 * once by app_new, after the theme and before the widgets. */
void app_vars_init(App *app);
void app_vars_free(App *app); /* frees what app_vars_fields.inc owns; cancels live_after_id and play_after_id */

/* time.perf_counter (app.py:3355, 3372) and time.monotonic (key_actions.py:277), both QueryPerformanceCounter on
 * Windows CPython 3.13+: seconds. Tests put a fake clock here and put it back. */
extern double (*app_clock)(void);
/* self.pl_archive.render_sprite as _redraw_canvas calls it (app.py:3468): pl_dat_render_sprite. Tests put a spy here
 * (the mock.patch.object of test_editor.py:1368, 1408). */
extern bool (*app_render_sprite)(PlDatArchive *a, int64_t spr_no, int64_t color_idx, bool flip_h, const int64_t *spr_prm,
                                 int64_t form, PlImage *out);
/* self._wire_field (app.py:822-905): app_wire_field on app->tk with var_status, recorded in app->fields under the
 * widget until the widget's <Destroy>. */
AppField *app_wire(App *app, const char *widget, const char *var, AppFieldApplyFn apply, void *ctx, bool numeric,
                   int64_t lo, int64_t hi, const char *name, bool real, bool is_spinbox);
AppField *app_field_of(const App *app, const char *widget); /* w._mv_commit's field (app.py:901), for tests; NULL: none */

#endif
