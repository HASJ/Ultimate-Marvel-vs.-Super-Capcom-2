/* app_dock_frame: the frame fields of the dock: the current frame and its duration, the timing summary and the invuln
 * spans, the flag1 jump button, the sync of the fields with the frame on show and their apply, Duplicate Frame and
 * Delete Frame (tools/move_editor/app.py:2927-3168).
 *
 * The rule of app_dock.c's head comment about an unreadable Tk variable, an out-of-range index or an editor_data error
 * (C reports it with app_report_error and returns) holds here too. The public functions are declared in app_dock.h,
 * what the dock's four files share in app_dock_priv.h.
 *
 * Where it differs from app.py, and why:
 * - app_current_invuln_spans returns a malloc'ed flat (start, end) pair array (2 * n ints, NULL for empty);
 * - app_sync_frame_to_ui resets suppress_callbacks under a local util_die_hook before re-raising (Python's try/finally). */
#include "app.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "editor_data.h"
#include "field_bits.h"
#include "frame_data.h"
#include "util.h"

#include "app_dock_priv.h"

static int64_t signed_byte_view(int64_t v)
{
    return v < 128 ? v : v - 256;
}

static bool read_intvar(App *app, const char *var, int64_t *out)
{
    if (app_intvar_get(app->tk, var, out)) return true;
    app_report_error(app, "Expected a number but got \"%s\"", tkc_var_get(app->tk, var));
    return false;
}

/* ---- Current frame, durations, timing summary, invuln (app.py:2927-2980): app_current_frames is above ---- */

CGFrame *app_current_frame(App *app)
{
    size_t n;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return NULL;
    }
    if (app->current_frame_idx >= (int64_t)n) app->current_frame_idx = (int64_t)n - 1;
    if (app->current_frame_idx < 0) app->current_frame_idx = 0;
    CGFrame *fr = frs[app->current_frame_idx];
    free(frs);
    return fr;
}

int64_t app_frame_dur(const App *app, const CGFrame *fr)
{
    (void)app;
    return frame_data_frame_duration(fr, FRAME_DATA_HOLD_DUR, NULL);
}

bool dock_current_state_is_effect(const App *app)
{
    const ActionEntry *act = app->current_action;
    if (!act) return false;
    if (app->current_move) {
        for (size_t i = 0; i < app->current_move->states.n; i++) {
            const McState *st = app->current_move->states.v[i];
            if (st->group == act->group && st->anim == act->anim_idx) return st->effect;
        }
    }
    return act->group == FRAME_DATA_GROUP_EFFECT;
}

int64_t *app_current_invuln_spans(App *app, size_t *n)
{
    *n = 0;
    size_t n_frs = 0;
    CGFrame **frs = app_state_frames(app, &n_frs);
    free(frs);
    const ActionEntry *act = app->current_action;
    if (!n_frs || !act || !app->char_data || dock_current_state_is_effect(app)) return NULL;

    FdPlDatCharData pl;
    editor_data_pl_data_from_char(app->char_data, &pl);
    FdState st = {act->group, act->anim_idx, false};
    FdSpanVec spans = {0};
    frame_data_invuln_spans(&pl, &st, 1, FRAME_DATA_HOLD_DUR, &spans);
    frame_data_free(&pl);
    if (!spans.n) {
        VEC_FREE(&spans);
        return NULL;
    }
    int64_t *out = util_xmalloc(spans.n * 2 * sizeof *out);
    for (size_t i = 0; i < spans.n; i++) {
        out[2 * i] = spans.v[i].first;
        out[2 * i + 1] = spans.v[i].last;
    }
    *n = spans.n;
    VEC_FREE(&spans);
    return out;
}

/* The timing of one state's frames as the timing line computes it (the hold sentinel at FRAME_DATA_HOLD_DUR, the ATK
 * flag alone not active); *arr gets the frames' copy the timing read (the caller frees it). */
static void state_timing(const App *app, CGFrame *const *frs, size_t n, CGFrame **arr, FdTiming *t)
{
    *arr = util_xmalloc((n ? n : 1) * sizeof **arr);
    for (size_t i = 0; i < n; i++) (*arr)[i] = *frs[i];
    const FrameBox *boxes = app->char_data ? app->char_data->frame_boxes.v : NULL;
    size_t n_boxes = app->char_data ? app->char_data->frame_boxes.n : 0;
    frame_data_compute_sequence_timing(*arr, n, boxes, n_boxes, FRAME_DATA_HOLD_DUR, false, t);
}

/* The brackets of one state of the strip, its frames at flat index `base`: the startup frames, each active run and the
 * recovery frames of the state's timing (state_timing). The rows are walked with the timing's own test for an active
 * frame; a state the timing calls no attack has none, and a walk that does not give the timing's startup, run count and
 * recovery adds none. */
static void part_brackets(const App *app, CGFrame *const *frs, size_t n, int64_t base, AppStripBrackets *out)
{
    CGFrame *arr;
    FdTiming t;
    state_timing(app, frs, n, &arr, &t);
    if (t.has_startup) {
        const FrameBox *boxes = app->char_data ? app->char_data->frame_boxes.v : NULL;
        size_t n_boxes = app->char_data ? app->char_data->frame_boxes.n : 0;
        AppStripBrackets mine = {0};
        int64_t first_act = -1, last_act = -1, startup_ticks = 0, recovery_ticks = 0;
        int runs = 0;
        bool in_run = false;
        for (size_t i = 0; i < n; i++) {
            int64_t ticks = t.rows.v[i].ticks;
            if (!ticks) continue; /* a row of no ticks is crossed: it neither starts nor ends a run */
            if (frame_data_frame_is_active(&arr[i], boxes, n_boxes, false)) {
                if (first_act < 0) first_act = (int64_t)i;
                last_act = (int64_t)i;
                if (!in_run) {
                    AppStripBracket b = {base + (int64_t)i, base + (int64_t)i, APP_BRACKET_ACTIVE, ++runs};
                    VEC_PUSH(&mine, b);
                }
                mine.v[mine.n - 1].last = base + (int64_t)i;
                in_run = true;
            } else {
                in_run = false;
            }
        }
        int64_t s_first = -1, s_last = -1, r_first = -1, r_last = -1;
        for (size_t i = 0; i < n; i++) {
            int64_t ticks = t.rows.v[i].ticks;
            if (!ticks) continue;
            if ((int64_t)i < first_act) {
                if (s_first < 0) s_first = (int64_t)i;
                s_last = (int64_t)i;
                startup_ticks += ticks;
            } else if ((int64_t)i > last_act) {
                if (r_first < 0) r_first = (int64_t)i;
                r_last = (int64_t)i;
                recovery_ticks += ticks;
            }
        }
        if (runs == t.run_count && startup_ticks == t.startup - 1 && recovery_ticks == t.recovery) {
            if (s_first >= 0) {
                AppStripBracket b = {base + s_first, base + s_last, APP_BRACKET_STARTUP, 0};
                VEC_PUSH(out, b);
            }
            for (size_t k = 0; k < mine.n; k++) VEC_PUSH(out, mine.v[k]);
            if (r_first >= 0) {
                AppStripBracket b = {base + r_first, base + r_last, APP_BRACKET_RECOVERY, 0};
                VEC_PUSH(out, b);
            }
        }
        VEC_FREE(&mine);
    }
    free(arr);
    frame_data_timing_free(&t);
}

AppStripBrackets app_strip_brackets(App *app)
{
    AppStripBrackets out = {0};
    if (!app->timeline || app_shots_row_active(app)) return out;
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    for (size_t p = 0; p < np; p++)
        if (parts[p].nframes && parts[p].first + parts[p].nframes <= n)
            part_brackets(app, frs + parts[p].first, parts[p].nframes, (int64_t)parts[p].first, &out);
    free(parts);
    free(frs);
    return out;
}

static void compute_timing_summary(App *app)
{
    size_t n = 0;
    CGFrame **frs = app_state_frames(app, &n);
    if (!n) {
        free(frs);
        tkc_var_set(app->tk, app->var_timing_summary, "No frames");
        return;
    }
    CGFrame *arr;
    FdTiming t;
    state_timing(app, frs, n, &arr, &t);
    free(frs);
    free(arr);

    size_t n_spans = 0;
    int64_t *raw_spans = app_current_invuln_spans(app, &n_spans);
    FdSpan *spans = n_spans ? util_xmalloc(n_spans * sizeof *spans) : NULL;
    for (size_t i = 0; i < n_spans; i++) spans[i] = (FdSpan){raw_spans[2 * i], raw_spans[2 * i + 1]};
    free(raw_spans);
    char *inv = frame_data_invuln_label(spans, n_spans);
    free(spans);

    StrBuf sb;
    sb_init(&sb);
    if (t.has_startup) {
        if (t.active_gaps > 0) {
            sb_printf(&sb, "Startup: %lldF | Active: %lldF (%lldF hit) | Recovery: %lldF | Total: %lldF",
                      (long long)t.startup, (long long)t.active, (long long)t.active_hits, (long long)t.recovery,
                      (long long)t.total);
        } else {
            sb_printf(&sb, "Startup: %lldF | Active: %lldF | Recovery: %lldF | Total: %lldF", (long long)t.startup,
                      (long long)t.active, (long long)t.recovery, (long long)t.total);
        }
    } else {
        sb_printf(&sb, "Non-attack / Neutral | Frames: %zu | Total: %lldF", n, (long long)t.total);
    }
    if (inv && *inv) sb_printf(&sb, " | %s", inv);
    tkc_var_set(app->tk, app->var_timing_summary, sb.s);
    sb_free(&sb);
    free(inv);
    frame_data_timing_free(&t);
}

/* ---- flag1 jump button (app.py:3075-3117) ---- */

static int64_t flag1_target_atck(const App *app, const CGFrame *fr)
{
    if (!app->char_data || !fr->flag1) return -1;
    int64_t n = fr->flag1;
    if (n > 0 && (uint64_t)n < app->char_data->hit_data.n && !c_data_hit_data_is_empty(&app->char_data->hit_data.v[n]))
        return n;
    return -1;
}

static void update_flag1_button(App *app, const CGFrame *fr)
{
    if (!app->btn_flag1_jump) return;
    int64_t n = flag1_target_atck(app, fr);
    const char *base_tip = tooltip_field("fr_flag1_jump");
    if (n < 0) {
        tkc_var_set(app->tk, app->var_flag1_text, "flag1 \xe2\x86\x92 atck"); /* U+2192 */
        TKC(app->tk, app->btn_flag1_jump, "configure", "-state", "disabled");
        if (app->tip_flag1_jump) tooltip_set_text(app->tip_flag1_jump, base_tip ? base_tip : "");
        return;
    }
    bool has_known = app->current_move && app->current_move->hits.n > 0;
    bool in_known = false;
    if (has_known) {
        for (size_t i = 0; i < app->current_move->hits.n; i++) {
            if (app->current_move->hits.v[i]->atck_no == n) {
                in_known = true;
                break;
            }
        }
    }
    bool listed = !has_known || in_known;
    StrBuf txt;
    sb_init(&txt);
    sb_printf(&txt, "flag1 \xe2\x86\x92 atck 0x%02llX%s", (unsigned long long)n, listed ? "" : " (?)"); /* U+2192 */
    tkc_var_set(app->tk, app->var_flag1_text, txt.s);
    sb_free(&txt);
    TKC(app->tk, app->btn_flag1_jump, "configure", "-state", "normal");

    if (app->tip_flag1_jump) {
        if (listed) {
            tooltip_set_text(app->tip_flag1_jump, base_tip ? base_tip : "");
        } else {
            StrBuf tip;
            sb_init(&tip);
            sb_printf(&tip,
                      "%s This atck_no is not listed for the selected move: its code may add a base offset, "
                      "so check before editing.",
                      base_tip ? base_tip : "");
            tooltip_set_text(app->tip_flag1_jump, tip.s);
            sb_free(&tip);
        }
    }
}

void dock_jump_to_flag1_atck(App *app)
{
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    int64_t n = flag1_target_atck(app, fr);
    if (n < 0) return;
    app_select_atck_no(app, n, true);
    StrBuf msg;
    sb_init(&msg);
    sb_printf(&msg, "Selected Hit Data 0x%02llX (%lld) named by this frame's flag1.", (unsigned long long)n,
              (long long)n);
    app_set_status(app, msg.s);
    sb_free(&msg);
}

/* ---- Frame UI sync & field apply (app.py:2982-3073) ---- */

static _Thread_local jmp_buf *sync_jump;
static _Thread_local char sync_die_msg[512];
static void sync_die(const char *msg)
{
    snprintf(sync_die_msg, sizeof sync_die_msg, "%s", msg ? msg : "");
    longjmp(*sync_jump, 1);
}

void app_sync_frame_to_ui(App *app)
{
    Tkc *tk = app->tk;
    dock_strip_sync_cursor(app);
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    CGFrame *fr = app_current_frame(app);
    compute_timing_summary(app);
    if (!fr) {
        free(frs);
        tkc_var_set(tk, app->var_frame_status, "No animation frames");
        app_sound_refresh(app);
        return;
    }

    int64_t total_ticks = 0;
    for (size_t i = 0; i < n; i++) total_ticks += app_frame_dur(app, frs[i]);
    int64_t dur = app_frame_dur(app, fr);
    int64_t tick_pos = 0;
    for (int64_t i = 0; i < app->current_frame_idx && (size_t)i < n; i++) tick_pos += app_frame_dur(app, frs[i]);
    if (dur) tick_pos += app->current_tick_in_frame + 1;
    free(frs);

    const char *hold_note = (fr->ctr & 0xFF) == 255 ? " (HOLD)" : "";
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Step %lld/%zu (step tick %lld/%lld%s) | Total %lld/%lldF", (long long)(app->current_frame_idx + 1),
              n, (long long)(dur ? app->current_tick_in_frame + 1 : 0), (long long)dur, hold_note,
              (long long)tick_pos, (long long)total_ticks);
    tkc_var_set(tk, app->var_frame_status, sb.s);
    sb_free(&sb);

    /* Python try/finally: suppress_callbacks is always reset even if a variable write dies. */
    app->suppress_callbacks = true;
    void (*old_hook)(const char *) = util_die_hook;
    jmp_buf *old_jump = sync_jump;
    jmp_buf here;
    volatile bool died = false;
    sync_jump = &here;
    util_die_hook = sync_die;
    if (setjmp(here) == 0) {
        tkc_var_set_int(tk, app->var_fr_ctr, signed_byte_view(fr->ctr));
        tkc_var_set_int(tk, app->var_fr_spr, fr->spr);
        tkc_var_set_int(tk, app->var_fr_box, fr->box);
        tkc_var_set(tk, app->var_fr_atk, (fr->atck & CONST_ATK) ? "1" : "0");
        tkc_var_set(tk, app->var_fr_ate, (fr->atck & CONST_ATE) ? "1" : "0");
        tkc_var_set(tk, app->var_fr_ng, (fr->atck & CONST_CG_ATCK_NG) ? "1" : "0");
        tkc_var_set_int(tk, app->var_fr_flag1, fr->flag1);
        tkc_var_set_int(tk, app->var_fr_se, fr->se);
        tkc_var_set_int(tk, app->var_fr_zoom, fr->zoom);
        tkc_var_set_int(tk, app->var_fr_prio, signed_byte_view(fr->prio));
        tkc_var_set_int(tk, app->var_fr_shadow, fr->shadow);
        tkc_var_set_int(tk, app->var_fr_prm, signed_byte_view(fr->prm));
        tkc_var_set_int(tk, app->var_fr_type, signed_byte_view(fr->ftype));
        tkc_var_set(tk, app->var_fr_spawn, (fr->ftype & FRAME_TYPE_SPAWN) ? "1" : "0");
        tkc_var_set_int(tk, app->var_fr_flag2, fr->flag2);
        tkc_var_set_int(tk, app->var_fr_rival, fr->rival);
    } else {
        died = true;
    }
    util_die_hook = old_hook;
    sync_jump = old_jump;
    app->suppress_callbacks = false;
    if (died) util_die("%s", sync_die_msg);

    update_flag1_button(app, fr);
    app_sound_refresh(app);

    const FrameBox *fb = app_get_frame_box(app, fr->box);
    if (strcmp(app->selected_box_slot, "push_box") != 0 &&
        (app_get_slot_raw(app, fb, app->selected_box_slot) & CONST_BOX_MASK) == 0) {
        for (size_t i = 0; i < 7; i++) {
            if ((app_get_slot_raw(app, fb, APP_BOX_SLOT_ORDER[i]) & CONST_BOX_MASK) != 0) {
                app->selected_box_slot = APP_BOX_SLOT_ORDER[i];
                break;
            }
        }
    }
    tkc_var_set(tk, app->var_hb_slot, app->selected_box_slot);
    app_sync_hitbox_fields_to_ui(app);
}

void app_on_frame_fields_changed(App *app)
{
    if (app->suppress_callbacks) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    CGFrame next = *fr;
    int64_t v = 0;
    bool b = false;
#define FRAME_READ(field, var, lo, hi, mask) \
    do { \
        if (!read_intvar(app, app->var_fr_##var, &v)) return; \
        if (v < (lo) || v > (hi)) { \
            app_set_status(app, "Frame field out of range: " #var); \
            return; \
        } \
        /* a field the user did not change keeps the value the file gave it: a data file writes a byte as 0x80 or as \
           -128 (B2 wrote the second), and only a field typed over is a change of the frame */ \
        next.field = ((v & (mask)) == (fr->field & (mask))) ? fr->field : (v & (mask)); \
    } while (0)
    FRAME_READ(ctr, ctr, -128, 255, 0xFF);
    FRAME_READ(spr, spr, INT32_MIN, INT32_MAX, -1);
    FRAME_READ(box, box, 0, 65535, 0xFFFF);
    int64_t atck = 0;
    if (!dock_read_boolvar(app, app->var_fr_atk, &b)) return;
    if (b) atck |= CONST_ATK;
    if (!dock_read_boolvar(app, app->var_fr_ate, &b)) return;
    if (b) atck |= CONST_ATE;
    if (!dock_read_boolvar(app, app->var_fr_ng, &b)) return;
    if (b) atck |= CONST_CG_ATCK_NG;
    next.atck = field_bits_merge_bits(next.atck, atck, 0xE0);
    FRAME_READ(flag1, flag1, 0, 255, 0xFF);
    FRAME_READ(se, se, 0, 255, 0xFF);
    FRAME_READ(zoom, zoom, 0, 255, 0xFF);
    FRAME_READ(prio, prio, -128, 255, 0xFF);
    FRAME_READ(shadow, shadow, 0, 255, 0xFF);
    FRAME_READ(prm, prm, -128, 255, 0xFF);
    FRAME_READ(ftype, type, -128, 255, 0xFF);
    FRAME_READ(flag2, flag2, 0, 255, 0xFF);
    FRAME_READ(rival, rival, -32768, 65535, 0xFFFF);
#undef FRAME_READ

    app_push_undo(app, app_undo_frame_name(fr, &next));
    if (app->char_data) {
        while ((uint64_t)next.box >= app->char_data->frame_boxes.n) {
            FrameBox zero = {0};
            VEC_PUSH(&app->char_data->frame_boxes, zero);
        }
    }
    *fr = next;

    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_on_spawn_toggled(App *app)
{
    if (app->suppress_callbacks) return;
    int64_t cur_v = 0;
    if (!read_intvar(app, app->var_fr_type, &cur_v) || cur_v < -128 || cur_v > 255) return;
    bool spawn = false;
    if (!dock_read_boolvar(app, app->var_fr_spawn, &spawn)) return;
    int64_t cur = cur_v & 0xFF;
    int64_t nw = spawn ? (cur | FRAME_TYPE_SPAWN) : (cur & ~FRAME_TYPE_SPAWN & 0xFF);
    tkc_var_set_int(app->tk, app->var_fr_type, nw < 128 ? nw : nw - 256);
    app_on_frame_fields_changed(app);
}

/* ---- Duplicate & Delete frame (app.py:3119-3168) ---- */

void app_duplicate_current_frame(App *app)
{
    if (!app->current_seq) return;
    CGFrame *fr = app_current_frame(app);
    if (!fr) return;
    size_t i = 0, owner_n = 0;
    CharSequence *owner = dock_current_frame_owner(app, app->current_frame_idx, &i, &owner_n);
    if (!owner) return;
    app_push_undo(app, "duplicate frame");

    SeqItemVec *items = &owner->items; /* the declaration that holds the frame */
    SeqItem dup = {0};
    dup.kind = SEQ_ITEM_FRAME;
    dup.frame = items->v[i].frame;
    if (dup.frame.end & CONST_END_OF_DATA) dup.frame.end &= ~CONST_END_OF_DATA;
    VEC_PUSH(items, dup);
    memmove(&items->v[i + 1], &items->v[i], (items->n - 1 - i) * sizeof *items->v);
    items->v[i] = dup;
    app->dirty_data = true;
    app->current_frame_idx++;
    app_strip_sel_reset(app); /* the strip has another block: the range is the cursor's */
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_delete_current_frame(App *app)
{
    if (!app->current_seq) return;
    size_t i = 0, owner_n = 0;
    CharSequence *owner = dock_current_frame_owner(app, app->current_frame_idx, &i, &owner_n);
    if (!owner) return;
    if (owner_n <= 1) { /* the frame's own declaration keeps a frame (a split animation's later part too) */
        tkc_msg_info(app->tk, NULL, "Delete Frame", "Cannot delete the only frame in a sequence.");
        return;
    }
    size_t state_n = 0;
    CGFrame **state_frs = app_state_frames(app, &state_n);
    free(state_frs);
    bool was_last = app->current_frame_idx - app_current_state_first_frame(app) == (int64_t)state_n - 1;
    app_push_undo(app, "delete frame");

    SeqItemVec *items = &owner->items;
    bool was_end = (items->v[i].frame.end & CONST_END_OF_DATA) != 0;
    memmove(&items->v[i], &items->v[i + 1], (items->n - 1 - i) * sizeof *items->v);
    items->n--;
    if (was_end) { /* the declaration's last frame ends it now */
        for (size_t j = items->n; j-- > 0;)
            if (items->v[j].kind == SEQ_ITEM_FRAME) {
                items->v[j].frame.end |= CONST_END_OF_DATA;
                break;
            }
    }
    if (was_last && app->current_frame_idx > 0) app->current_frame_idx--; /* the state's last frame went: stay in the state */
    size_t n_rem = 0;
    CGFrame **rem = app_current_frames(app, &n_rem);
    if (n_rem > 0 && app->current_frame_idx > (int64_t)n_rem - 1) app->current_frame_idx = (int64_t)n_rem - 1;
    free(rem);
    app->current_tick_in_frame = 0;
    app->dirty_data = true;
    app_strip_sel_reset(app); /* the strip has a block less: the range is the cursor's */
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}
