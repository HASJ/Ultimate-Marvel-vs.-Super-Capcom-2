/* app_dock_play: the live [C]omputed vs [M]easured readout of the dock and the playback: frame and tick stepping,
 * play and stop, the speed (tools/move_editor/app.py:2716-2780, 3235-3382).
 *
 * The rule of app_dock.c's head comment about an unreadable Tk variable, an out-of-range index or an editor_data error
 * (C reports it with app_report_error and returns) holds here too. The public functions are declared in app_dock.h,
 * what the dock's four files share in app_dock_priv.h.
 *
 * Where it differs from app.py, and why:
 * - app_flush_live_readout catches "tk: ..." dies from app_refresh_live_readout with a local util_die_hook (Python's
 *   except tk.TclError: pass);
 * - app_advance_ticks treats a negative current_frame_idx as out of range, where Python's frs[idx] would wrap; no
 *   code path sets a negative index while frames exist. */
#include "app.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "editor_data.h"
#include "frame_data.h"
#include "util.h"

#include "app_dock_priv.h"

static bool read_doublevar(App *app, const char *var, double *out)
{
    if (tkc_var_get_double(app->tk, var, out)) return true;
    app_report_error(app, "Expected a number but got \"%s\"", tkc_var_get(app->tk, var));
    return false;
}

static char *join_props(const StrList *list)
{
    char *joined = list->n ? strlist_join(list, ", ") : util_xstrdup("");
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Props: %s", joined[0] ? joined : "-");
    free(joined);
    return sb_take(&sb);
}

static void play_step(void *ctx);

/* ---- Live [C]omputed vs [M]easured readout (app.py:2716-2780) ---- */

void app_schedule_live_readout(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    tkc_after(app->tk, &app->live_after_id, APP_LIVE_DEBOUNCE_MS, dock_cb_flush_live, app);
    app_close_move_preview(app);
    app_move_preview_summary(app, NULL);
}

static _Thread_local jmp_buf *flush_jump;
static _Thread_local void (*flush_old_hook)(const char *);

/* The Python catches only tk.TclError (a Tk call that fails, "tk: ..." here); any other error goes on to the caller's
 * hook as the Python's exception would. */
static void flush_die(const char *msg)
{
    if (!util_startswith(msg, "tk: ")) {
        util_die_hook = flush_old_hook;
        util_die("%s", msg);
    }
    longjmp(*flush_jump, 1);
}

void app_flush_live_readout(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    void (*old_hook)(const char *) = util_die_hook;
    void (*old_old_hook)(const char *) = flush_old_hook;
    jmp_buf *old_jump = flush_jump;
    jmp_buf here;
    flush_jump = &here;
    flush_old_hook = old_hook;
    util_die_hook = flush_die;
    if (setjmp(here) == 0) app_refresh_live_readout(app);
    util_die_hook = old_hook;
    flush_jump = old_jump;
    flush_old_hook = old_old_hook;
}

void app_refresh_live_readout(App *app)
{
    if (app->live_c) {
        gen_row_free(app->live_c);
        free(app->live_c);
        app->live_c = NULL;
    }
    app->live_m = NULL;
    app->live_outcome_diff = false;
    memset(app->live_diff, 0, sizeof app->live_diff);

    const char *c_vals[5] = {"-", "-", "-", "-", "-"};
    char m_bufs[5][64];
    bool has_m_vals = false;
    for (int i = 0; i < 5; i++) snprintf(m_bufs[i], sizeof m_bufs[i], "-");

    char *props_txt = util_xstrdup("");
    char *measured_txt = util_xstrdup("");
    char *recipe_txt = util_xstrdup("");

    const EdMove *em = app->current_editor_move;
    if (!em || !app->char_data) {
        free(props_txt);
        props_txt = util_xstrdup("No move selected");
    } else if (!em->row) {
        free(props_txt);
        props_txt = join_props(&em->props);
        free(measured_txt);
        measured_txt = util_xstrdup("Assist entry: no frame data row of its own");
    } else {
        FdPlDatCharData pl;
        editor_data_pl_data_from_char(app->char_data, &pl);
        char *err = NULL;
        const FdI64Map *ref = editor_data_ref_damage(app->repo_root, &err);
        if (!ref) {
            app_report_error(app, "Live readout not updated: %s", err ? err : "the reference damage could not be read");
            free(err);
            frame_data_free(&pl);
            free(props_txt);
            free(measured_txt);
            free(recipe_txt);
            return;
        }
        GenRow *row = util_xcalloc(1, sizeof *row);
        if (!editor_data_live_row(app->repo_root, &pl, em, ref, &app->bounce_rules, row, &err)) {
            app_report_error(app, "Live readout not updated: %s", err ? err : "the move's row could not be computed");
            free(err);
            free(row);
            frame_data_free(&pl);
            free(props_txt);
            free(measured_txt);
            free(recipe_txt);
            return;
        }
        app->live_c = row;
        c_vals[0] = row->st ? row->st : "-";
        c_vals[1] = row->act ? row->act : "-";
        c_vals[2] = row->rec ? row->rec : "-";
        c_vals[3] = row->hit ? row->hit : "-";
        c_vals[4] = row->blk ? row->blk : "-";

        free(props_txt);
        props_txt = join_props(&row->props);

        const char *setup = (row->setup && *row->setup) ? row->setup : "-";
        const char *inp = (row->measure_input && *row->measure_input)
                              ? row->measure_input
                              : ((row->input && *row->input) ? row->input : "-");
        const char *guard = row->guard ? row->guard : "";
        StrBuf rsb;
        sb_init(&rsb);
        sb_printf(&rsb, "Measure: setup=%s  input=%s  guard=%s", setup, inp, guard);
        free(recipe_txt);
        recipe_txt = sb_take(&rsb);

        const EdMeasuredTable *mt = editor_data_load_measured(app->repo_root);
        const GenMeasured *meas = editor_data_measured_get(mt, app->char_id, em->move_id ? em->move_id : "");
        app->live_m = meas;

        StrBuf msb;
        sb_init(&msb);
        if (!meas) {
            sb_puts(&msb, "[M] not measured");
        } else if (strcmp(meas->status, "OK") != 0) {
            sb_printf(&msb, "[M] %s", meas->status);
            if (meas->note && *meas->note) sb_printf(&msb, " (%s)", meas->note);
        } else {
            PyJson *fallback = NULL;
            const PyJson *comp = row->computed;
            if (!comp || pyjson_type(comp) != PYJSON_OBJECT || !pyjson_obj_len(comp)) {
                fallback = pyjson_new_object();
                for (int i = 0; i < 5; i++) pyjson_obj_set(fallback, APP_LIVE_COLS[i], pyjson_new_cstr(c_vals[i]));
                comp = fallback;
            }
            PyJson *mv = editor_data_measured_page_values(meas, comp);
            pyjson_free(fallback);
            has_m_vals = true;
            bool any_diff = false;
            for (int i = 0; i < 5; i++) {
                const PyJson *jv = pyjson_obj_get(mv, APP_LIVE_COLS[i]);
                const char *s = (jv && pyjson_type(jv) == PYJSON_STRING) ? pyjson_get_str(jv) : "-";
                snprintf(m_bufs[i], sizeof m_bufs[i], "%s", s);
                if (strcmp(m_bufs[i], c_vals[i]) != 0) {
                    app->live_diff[i] = true;
                    any_diff = true;
                }
            }
            pyjson_free(mv);
            sb_puts(&msb, "[M] OK");
            if (meas->note && *meas->note) sb_printf(&msb, " (%s)", meas->note);
            if (any_diff) {
                sb_puts(&msb, "  differs: ");
                bool first_d = true;
                for (int i = 0; i < 5; i++) {
                    if (!app->live_diff[i]) continue;
                    if (!first_d) sb_puts(&msb, ", ");
                    sb_puts(&msb, APP_LIVE_COLS[i]);
                    first_d = false;
                }
            } else {
                sb_puts(&msb, "  matches [C]");
            }
            /* the measured outcome against an opponent in the air and against one lying down, beside what the data
               on show gives for the same: a difference marks the line (the warning colour) */
            const char *const got[2] = {meas->air, meas->down};
            static const char *const versus[2] = {"vs air", "vs downed"};
            for (int k = 0; k < 2; k++) {
                if (!got[k] || !*got[k] || !strcmp(got[k], "-")) continue;
                const char *want = editor_data_live_outcome(app->repo_root, &pl, em, ref, &app->bounce_rules, k == 1);
                sb_printf(&msb, "  %s: %s", versus[k], got[k]);
                if (want && strcmp(want, got[k])) {
                    sb_printf(&msb, " (the data gives %s)", want);
                    app->live_outcome_diff = true;
                }
            }
        }
        frame_data_free(&pl);
        free(measured_txt);
        measured_txt = sb_take(&msb);
    }

    const char *def_bg = app->live_default_bg ? app->live_default_bg : theme_c(app->theme, "field_bg");
    const char *diff_fg = theme_c(app->theme, "diff_fg");
    const char *field_fg = theme_c(app->theme, "field_fg");
    for (int i = 0; i < 5; i++) {
        bool bad = app->live_diff[i];
        const char *bg = bad ? APP_LIVE_DIFF_BG : def_bg;
        const char *fg = bad ? diff_fg : field_fg;
        if (app->live_cells[0][i])
            TKC(app->tk, app->live_cells[0][i], "configure", "-text", c_vals[i], "-bg", bg, "-fg", fg);
        if (app->live_cells[1][i])
            TKC(app->tk, app->live_cells[1][i], "configure", "-text", has_m_vals ? m_bufs[i] : "-", "-bg", bg, "-fg",
                fg);
    }
    if (app->live_measured_label)
        TKC(app->tk, app->live_measured_label, "configure", "-foreground",
            app->live_outcome_diff ? theme_c(app->theme, "warn") : "");

    tkc_var_set(app->tk, app->var_live_props, props_txt);
    tkc_var_set(app->tk, app->var_live_measured, measured_txt);
    tkc_var_set(app->tk, app->var_live_recipe, recipe_txt);
    app_move_preview_summary(app, app->live_c);
    free(props_txt);
    free(measured_txt);
    free(recipe_txt);
}

/* ---- Frame stepping & playback (app.py:3235-3382) ---- */

void app_first_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_SET, INT32_MIN)) return;
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_last_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_SET, INT32_MAX)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = (int64_t)n - 1;
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_prev_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, -1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = util_py_mod(app->current_frame_idx - 1, (int64_t)n);
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_next_frame(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, 1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n) return;
    app->current_frame_idx = util_py_mod(app->current_frame_idx + 1, (int64_t)n);
    app->current_tick_in_frame = 0;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void dock_prev_tick(App *app)
{
    app_stop_play(app);
    if (app_shots_row_move(app, SHOT_ROW_STEP, -1)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    if (app->current_tick_in_frame > 0) {
        app->current_tick_in_frame--;
    } else {
        for (size_t k = 0; k < n; k++) {
            app->current_frame_idx = util_py_mod(app->current_frame_idx - 1, (int64_t)n);
            if (app_frame_dur(app, frs[app->current_frame_idx])) break;
        }
        int64_t d = app_frame_dur(app, frs[app->current_frame_idx]);
        app->current_tick_in_frame = d > 1 ? d - 1 : 0;
    }
    free(frs);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_next_tick(App *app)
{
    app_stop_play(app);
    app_advance_ticks(app, 1);
}

void app_advance_ticks(App *app, int64_t ticks)
{
    if (ticks > 0 && app_shots_row_move(app, SHOT_ROW_PLAY, ticks)) return;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n || ticks <= 0) {
        free(frs);
        return;
    }
    bool changed_frame = false;
    for (int64_t step = 0; step < ticks; step++) {
        bool any_dur = false;
        for (size_t i = 0; i < n && !any_dur; i++)
            if (app_frame_dur(app, frs[i])) any_dur = true;
        if (!any_dur) {
            app_stop_play(app);
            break;
        }
        if (app->current_frame_idx < 0 || (uint64_t)app->current_frame_idx >= n) {
            app_report_error(app, "Playback step skipped: frame %lld is outside the strip", (long long)app->current_frame_idx);
            free(frs);
            return;
        }
        while (!app_frame_dur(app, frs[app->current_frame_idx])) {
            if (app->current_frame_idx + 1 < (int64_t)n) {
                app->current_frame_idx++;
            } else {
                bool loop = false;
                if (!dock_read_boolvar(app, app->var_loop, &loop)) {
                    free(frs);
                    return;
                }
                if (loop) {
                    app->current_frame_idx = 0;
                } else {
                    app_stop_play(app);
                    break;
                }
            }
            changed_frame = true;
        }
        if (!app_frame_dur(app, frs[app->current_frame_idx])) break;

        int64_t dur = app_frame_dur(app, frs[app->current_frame_idx]);
        app->current_tick_in_frame++;
        if (app->current_tick_in_frame >= dur) {
            app->current_tick_in_frame = 0;
            if (app->current_frame_idx + 1 < (int64_t)n) {
                app->current_frame_idx++;
                changed_frame = true;
            } else {
                bool loop = false;
                if (!dock_read_boolvar(app, app->var_loop, &loop)) {
                    free(frs);
                    return;
                }
                if (loop) {
                    app->current_frame_idx = 0;
                    changed_frame = true;
                } else {
                    app->current_tick_in_frame = dur > 1 ? dur - 1 : 0;
                    app_stop_play(app);
                    break;
                }
            }
            /* Zero-duration rows are crossed in this same tick. */
            while (!app_frame_dur(app, frs[app->current_frame_idx])) {
                if (app->current_frame_idx + 1 < (int64_t)n) {
                    app->current_frame_idx++;
                } else {
                    bool loop = false;
                    if (!dock_read_boolvar(app, app->var_loop, &loop)) {
                        free(frs);
                        return;
                    }
                    if (loop) {
                        app->current_frame_idx = 0;
                    } else {
                        app_stop_play(app);
                        break;
                    }
                }
            }
        }
    }
    free(frs);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    /* the shots drawn with the frame follow the ticks inside it (app_shots.c) */
    if (changed_frame || !app->is_playing || app_shots_follow_ticks(app)) app_redraw_canvas(app);
}

void app_toggle_play(App *app)
{
    if (app->is_playing) {
        app_stop_play(app);
        return;
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (!n && !app_shots_row_active(app)) return;
    app->is_playing = true;
    if (app->btn_play) TKC(app->tk, app->btn_play, "configure", "-text", "Pause");
    app->tick_accum = 0.0;
    app->last_play_time = app_clock();
    play_step(app);
}

void app_stop_play(App *app)
{
    app->is_playing = false;
    tkc_after_cancel(app->tk, &app->play_after_id);
    if (app->btn_play) TKC_TRY(app->tk, app->btn_play, "configure", "-text", "Play");
}

static void play_step(void *ctx)
{
    App *app = ctx;
    if (!app->is_playing) return;
    double now = app_clock();
    double dt = now - app->last_play_time;
    if (dt < 0.001) dt = 0.001;
    if (dt > 0.1) dt = 0.1;
    app->last_play_time = now;

    double raw_speed = 0.0;
    if (!read_doublevar(app, app->var_speed, &raw_speed)) return;
    if (raw_speed == 0.0) raw_speed = 1.0;
    double speed = raw_speed > 0.01 ? raw_speed : 0.01;

    app->tick_accum += dt * 60.0 * speed;
    int64_t step = (int64_t)app->tick_accum;
    if (step >= 1) {
        app->tick_accum -= (double)step;
        app_advance_ticks(app, step);
    }
    if (app->is_playing) tkc_after(app->tk, &app->play_after_id, 16, play_step, app);
}
