/* routine_run_effects_walk: engine calls of the effects (`work_get`, `Push_work`, `EF_WK`, `CHAR_PART_COPY`, `CHAR_ANIM_COPY`,
 * `hit_work_set`, `HIT_RESET`, `scr_in_x_ck`, `_wrap_set`) and the hooks (`_on_start`, `_on_spawn`, `_walk`,
 * `_frame`, `_after_fighter`, `_result`). */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "pyre.h"
#include "routine_run.h"
#include "routine_run_effects.h"
#include "routine_run_float.h"
#include "routine_run_grav.h"
#include "routine_run_maximum.h"
#include "routine_run_priv.h"
#include "routine_run_coil.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"
#include <math.h>

/* all_move.c: CHAIN_DM runs after the ordinary shot lists, not in freeze. */
static const int WALK_FREE[] = {RRX_W_PLS, RRX_W_PLS_ST, RRX_W_SHL, RRX_W_SHL_ST, RRX_W_DM};
static const int WALK_STOP[2] = {RRX_W_PLS_ST, RRX_W_SHL_ST};

static PyRe *re_stem(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("^((?:shl|pls|dm)[0-9a-f]{2}_[0-9a-f]{2})", PYRE_I);
    return re;
}

static bool is_effect_work(CalcVal v)
{
    return v.kind == CV_WORK && v.u.work->fx != NULL;
}

static RrStatus rrx_int(CalcVal v, const char *what, int64_t *out)
{
    if (v.kind != CV_INT) return rr_unknown("an argument the run does not hold: %s", what);
    *out = v.u.i;
    return RS_OK;
}

/* ---- engine calls ---- */

RrStatus rrx_c_work_get(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    RrxFx *fx = rrx_fx(m);
    const RrxFile *f = fx->cur_file;
    int64_t kind = 0, mode = 0;
    RrWork *ew, *base;
    StrBuf wname;
    RrStatus st;
    (void)self;
    (void)w;
    if (!f) return rr_unknown("work_get outside an effect's file");
    if (n < 3) return rr_internal("IndexError", "list index out of range");
    if ((st = rrx_int(args[1], "list", &kind)) != RS_OK) return st;
    bool damage = m->preview && kind == RRX_W_DM &&
        (!strcmp(f->stem,"dm00_01") || !strcmp(f->stem,"dm00_09") ||
         (m->preview_corner_whiff && m->data->char_id == 0x0c && m->entry &&
          !strcmp(m->entry,"sp_maximum") && !strcmp(f->stem,"dm00_05")) ||
         (m->preview_coil && !strcmp(f->stem,"dm00_06")));   /* the coil drain's shake, routine_run_coil.c */
    if (kind != RRX_W_SHL && kind != RRX_W_SHL_ST && kind != RRX_W_PLS && kind != RRX_W_PLS_ST && !damage) {
        return rr_unknown("work_get into list %lld, which the run does not walk", (long long)kind);
    }
    if ((st = rrx_int(args[2], "mode", &mode)) != RS_OK) return st;
    sb_init(&wname);
    sb_printf(&wname, "%s@%ld", f->stem, (long)m->tick);
    ew = rrx_work_new(m, calc_sym(wname.s), f, (int)kind);
    sb_free(&wname);
    base = is_effect_work(args[0]) ? args[0].u.work : NULL;
    if ((st = rrx_link(fx, ew, base, mode)) != RS_OK) return st;
    if (m->preview_lunch_rival_data && !strcmp(f->stem,"shl3a_01")) {
        if(m->preview_lunch_count>=41) return rr_unknown("Lunch Rush allocates more than one line and forty pieces");
        m->preview_lunch_works[m->preview_lunch_count++]=ew;
    }
    *out = routine_run_val_work(ew);
    return RS_OK;
}

RrStatus rrx_c_work_free(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    if (is_effect_work(args[0])) {
        RrWork *ew = args[0].u.work;
        RrxFx *fx = rrx_fx(m);
        if (ew->fx->linked)
            rrx_track_close(m, fx, ew, ew->fx->off_screen_tick == m->tick ? RR_SHOT_LEFT_SCREEN : RR_SHOT_FREED, NULL);
        rrx_unlink(fx, ew);
        *out = calc_none();
        return RS_OK;
    }
    return rr_unknown("Push_work of a work the run does not hold");
}

RrStatus rrx_c_ef_wk(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    if (is_effect_work(args[0])) {
        *out = rrx_efwk_new(m, args[0].u.work);
        return RS_OK;
    }
    return rr_unknown("EF_WK of a work the run does not hold");
}

/* The copy of a block of PLAYER_WORK, lo to hi, as one record: each field of it the source holds goes to the
 * destination, and one the source does not hold becomes unknown there. The animation row goes with it. */
static RrStatus rrx_block_copy(RrMachine *m, RrWork *d, RrWork *s, int64_t lo, int64_t hi)
{
    const StrMap *offs;
    VEC(CalcSym) keys = {0};
    size_t it = 0;
    CalcSym k;
    if (s == m->fighter) rrx_sync_master(m);
    offs = routine_run_effects_offsets();
    while (calc_map_next(s->fields, &it, &k, NULL)) VEC_PUSH(&keys, k);
    for (size_t i = 0; i < keys.n; i++) {
        CalcSym key = keys.v[i];
        const char *dot = strchr(key, '.');
        const char *br = strchr(key, '[');
        const char *cut = NULL;
        char *base_owned = NULL;
        const char *base = key;
        SmapVal ov;
        if (dot && br) cut = dot < br ? dot : br;
        else if (dot) cut = dot;
        else if (br) cut = br;
        if (cut) {
            base_owned = util_xstrndup(key, (size_t)(cut - key));
            base = base_owned;
        }
        if (smap_get(offs, base, &ov) && lo <= ov.i && ov.i < hi) {
            if (calc_set_has(s->poisoned, key)) {
                calc_map_set(d->fields, key, calc_none());
            } else {
                CalcVal sv = calc_none();
                calc_map_get(s->fields, key, &sv);
                calc_map_set(d->fields, key, sv);
            }
        }
        free(base_owned);
    }
    VEC_FREE(&keys);
    /* The copied block holds Float members too (include/pl_work.h:91-102 disp_x .. disp_v1 and alpha at 0x108,
     * copied whole by include/pl_work.h:644): each float of the block the destination holds is replaced by the
     * source's, and becomes unknown when the source's is. */
    {
        CalcMap *df = rrf_floats(m, d), *sf = rrf_floats(m, s);
        VEC(CalcSym) fk = {0};
        it = 0;
        while (calc_map_next(df, &it, &k, NULL)) VEC_PUSH(&fk, k);
        it = 0;
        while (calc_map_next(sf, &it, &k, NULL)) VEC_PUSH(&fk, k);
        for (size_t i = 0; i < fk.n; i++) {
            const char *dot = strchr(fk.v[i], '.');
            char *base = dot ? util_xstrndup(fk.v[i], (size_t)(dot - fk.v[i])) : NULL;
            SmapVal ov;
            if (smap_get(offs, base ? base : fk.v[i], &ov) && lo <= ov.i && ov.i < hi) {
                RrStatus st = rrf_fset(m, d, fk.v[i], rrf_fget(m, s, fk.v[i]));
                if (st != RS_OK) { free(base); VEC_FREE(&fk); return st; }
            }
            free(base);
        }
        VEC_FREE(&fk);
    }
    d->cur = s->cur;
    return RS_OK;
}

RrStatus rrx_c_char_part_copy(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 2) return rr_internal("IndexError", "list index out of range");
    if (!routine_run_is_work(args[0]) || !routine_run_is_work(args[1])) {
        return rr_unknown("CHAR_PART_COPY of a work the run does not hold");
    }
    *out = calc_none();
    return rrx_block_copy(m, args[0].u.work, args[1].u.work, RRX_CHAR_PART_LO, RRX_CHAR_PART_HI);
}

/* CHAR_ANIM_COPY( d, s ): cg_prm to cg_rival, 0x140 to 0x154 (include/pl_work.h:112-126,646-650), the frame the
 * source shows with its sprite, priority, attack phase and codes; cg_adrs at 0x154 is not in it. Its two users
 * (src/shl11_01.c:609, src/shl15_00.c:219) copy it every frame onto a work that only stands in for the source's
 * hit boxes, with frame_box after it, and never step their own animation; the run's row is the frame shown. */
RrStatus rrx_c_char_anim_copy(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 2) return rr_internal("IndexError", "list index out of range");
    if (!routine_run_is_work(args[0]) || !routine_run_is_work(args[1])) {
        return rr_unknown("CHAR_ANIM_COPY of a work the run does not hold");
    }
    *out = calc_none();
    return rrx_block_copy(m, args[0].u.work, args[1].u.work, 0x140, 0x154);
}

RrStatus rrx_c_hit_work_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    if (is_effect_work(args[0]) && !rrx_stopped(m)) args[0].u.work->fx->in_hit_list = true;
    *out = calc_none();
    return RS_OK;
}

RrStatus rrx_c_hit_reset(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)w;
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    if (is_effect_work(args[0])) {
        args[0].u.work->fx->hit_zero = true;
        rrx_dummy_hit_reset(args[0].u.work);
    } else if (args[0].kind == CV_WORK && args[0].u.work == m->fighter) {
        RrWork *f = m->fighter;
        RrxFx *fx = rrx_fx(m);
        CalcSym s_ano = calc_sym("atck_no");
        CalcSym s_attr = calc_sym("atck_attr");
        CalcSym s_hf = calc_sym("hit_flag");
        CalcVal ano = calc_none();
        RrHitRec rec;
        if (!calc_set_has(f->poisoned, s_ano)) calc_map_get(f->fields, s_ano, &ano);
        rec.tick = m->tick;
        rec.atck_no.known = ano.kind == CV_INT;
        rec.atck_no.v = ano.kind == CV_INT ? ano.u.i : 0;
        VEC_PUSH(&fx->resets, rec);
        calc_map_set(f->fields, s_attr, calc_int(0));
        calc_set_discard(f->poisoned, s_attr);
        calc_map_set(f->fields, s_hf, calc_int(0));
        calc_set_discard(f->poisoned, s_hf);
    }
    *out = calc_none();
    return RS_OK;
}

/* src/scr.c:163,318,384-391; src/lib/libnaomi/nlproj.c:270-334,446-459; src/o_sub1.c:63-92:
 * The fight camera has fov_x = 43 deg (0x1e94 -> half-angle 0xf4a), aspect = 4/3, shift_y = -0.41, roll = 0,
 * eye.z = 320 / nlTan(0xf4a) = 812.3573, and target = (eye.x, eye.y, 0). At depth (eye.z - z):
 *   scr.x = 320 + (pos.x - eye.x) * (eye.z / (eye.z - pos.z))
 *   scr.y = 240 + 98.4 - (pos.y - eye.y) * (eye.z / (eye.z - pos.z))
 * where 98.4 = -shift_y * 240 (src/scr.c:1455). At pos.z == 0 the ratio is 1. */
#define RRX_CAM_EYE_Z 812.3573f

bool rrx_preview_project_2d(RrMachine *m, RrWork *w, bool need_x, bool need_y, float *sx_out, float *sy_out,
                            const char **why_out)
{
    float eye_x = 0.0f, eye_y = 95.0f;
    if (!m->preview || !w) {
        if (why_out) *why_out = "a work whose position the run does not hold";
        return false;
    }
    if (need_x) {
        if (m->preview_corner_whiff) eye_x = m->preview_corner_eye_x;
        else if (m->preview_cam_x_ok) eye_x = m->preview_cam_eye_x;
        else {
            if (why_out) *why_out = "a work whose camera x the run does not hold";
            return false;
        }
    }
    if (need_y) {
        if (m->preview_dynamic_camera) {
            eye_y = m->preview_camera_eye_y;
        } else if (m->preview_corner_whiff) {
            /* src/scr.c:317,873-890,1455: non-Abyss grounded point fighters have pos.y + DOT_Y(size_top) <= 350. */
            CalcVal my = rrf_fget(m, m->fighter, "pos.y"), gy = rrf_fget(m, m->fighter, "ground_y");
            if (my.kind != CV_F32 || gy.kind != CV_F32 || my.u.f != 0.0f || gy.u.f != 0.0f ||
                (m->data->char_id >= 0x18 && m->data->char_id <= 0x1a)) {
                if (why_out) *why_out = "a work whose camera y the run does not hold";
                return false;
            }
            eye_y = 95.0f;
        } else if (m->preview_cam_y_ok) {
            eye_y = m->preview_cam_eye_y;
        } else {
            if (why_out) *why_out = "a work whose camera y the run does not hold";
            return false;
        }
    }
    CalcVal zv = rrf_fget(m, w, "pos.z");
    if (zv.kind != CV_F32 || !isfinite(zv.u.f) || RRX_CAM_EYE_Z - zv.u.f <= 0.1f) {
        if (why_out) *why_out = "a work whose depth the run does not hold";
        return false;
    }
    float persp = zv.u.f == 0.0f ? 1.0f : RRX_CAM_EYE_Z / (RRX_CAM_EYE_Z - zv.u.f);
    if (need_x) {
        CalcVal xv = rrf_fget(m, w, "pos.x");
        if (xv.kind != CV_F32 || !isfinite(xv.u.f) || !(xv.u.f > -30000.0f && xv.u.f < 30000.0f)) {
            if (why_out) *why_out = "a work whose position the run does not hold";
            return false;
        }
        if (sx_out) *sx_out = zv.u.f == 0.0f ? (xv.u.f - eye_x + 320.0f) : (320.0f + (xv.u.f - eye_x) * persp);
    }
    if (need_y) {
        CalcVal yv = rrf_fget(m, w, "pos.y");
        if (yv.kind != CV_F32 || !isfinite(yv.u.f) || !(yv.u.f >= -30000.0f && yv.u.f <= 30000.0f)) {
            if (why_out) *why_out = "a work whose position the run does not hold";
            return false;
        }
        if (sy_out) *sy_out = zv.u.f == 0.0f ? (eye_y + 98.4f + 240.0f - yv.u.f)
                                             : (240.0f + 98.4f - (yv.u.f - eye_y) * persp);
    }
    return true;
}

/* src/o_sub1.c:98-151: scr_in_ck (both), scr_in_x_ck (x only), scr_in_y_ck (y only). */
static RrStatus rrx_screen_check(RrMachine *m, RrWork *ew, bool check_x, bool check_y, CalcVal *out)
{
    const char *cname = check_x && check_y ? "scr_in_ck" : check_x ? "scr_in_x_ck" : "scr_in_y_ck";
    if (ew && m->preview) {
        float sx = 0.0f, sy = 0.0f;
        const char *why = NULL;
        if (rrx_preview_project_2d(m, ew, check_x, check_y, &sx, &sy, &why)) {
            bool ok = true;
            if (check_x) {
                CalcVal front = routine_run_work_get(ew, calc_sym("size_front"));
                CalcVal back = routine_run_work_get(ew, calc_sym("size_back"));
                CalcVal dir = routine_run_work_get(ew, calc_sym("disp_dir"));
                CalcVal scx = rrf_fget(m, ew, "scale.x");
                if (front.kind != CV_INT || back.kind != CV_INT || dir.kind != CV_INT ||
                    scx.kind != CV_F32 || !isfinite(scx.u.f) ||
                    calc_set_has(ew->poisoned, calc_sym("size_front")) ||
                    calc_set_has(ew->poisoned, calc_sym("size_back")) ||
                    calc_set_has(ew->poisoned, calc_sym("disp_dir"))) {
                    ok = false;
                    why = "a work whose horizontal size or scale the run does not hold";
                } else {
                    float f = (float)(uint8_t)front.u.i * scx.u.f * 1.6666666f;
                    float b = (float)(uint8_t)back.u.i * scx.u.f * 1.6666666f;
                    float x_ofs = !dir.u.i ? b : f;
                    float size0 = f + b + 128.0f * 1.6666666f;
                    uint16_t at = (uint16_t)(int)(sx + 64.0f * 1.6666666f + x_ofs);
                    uint16_t limit = (uint16_t)(int)(size0 + 640.0f);
                    if (at > limit) {
                        *out = calc_int(0);
                        return RS_OK;
                    }
                }
            }
            if (ok && check_y) {
                CalcVal top = routine_run_work_get(ew, calc_sym("size_top"));
                CalcVal bottom = routine_run_work_get(ew, calc_sym("size_bottom"));
                CalcVal scy = rrf_fget(m, ew, "scale.y");
                if (top.kind != CV_INT || bottom.kind != CV_INT ||
                    scy.kind != CV_F32 || !isfinite(scy.u.f) ||
                    calc_set_has(ew->poisoned, calc_sym("size_top")) ||
                    calc_set_has(ew->poisoned, calc_sym("size_bottom"))) {
                    ok = false;
                    why = "a work whose vertical size or scale the run does not hold";
                } else {
                    float top_px = (float)(uint8_t)top.u.i * scy.u.f * 2.142857f;
                    float bot_px = (float)(uint8_t)bottom.u.i * scy.u.f * 2.142857f;
                    float size0 = top_px + bot_px + 32.0f * 2.142857f;
                    float size1 = 16.0f * 2.142857f + bot_px;
                    uint16_t py = (uint16_t)(int)(sy + size1);
                    uint16_t ly = (uint16_t)(int)(size0 + 480.0f);
                    if (py > ly) {
                        *out = calc_int(0);
                        return RS_OK;
                    }
                }
            }
            if (ok) {
                *out = calc_int(1);
                return RS_OK;
            }
        }
        if (check_x && !check_y) {
            const RrxFile *f = routine_run_effects_file(ew->fx->stem);
            if (f && f->anchored) {
                RrTraceRec tr = {m->tick, m->cur_func, m->cur_line, calc_sym("scr_in_x_ck")};
                VEC_PUSH(&m->trace, tr);
                *out = calc_int(1);
                return RS_OK;
            }
        }
        return rr_unknown("%s of %s", cname, why ? why : "a work whose position the run does not hold");
    }
    if (ew && check_x && !check_y) {
        const RrxFile *f = routine_run_effects_file(ew->fx->stem);
        if (f && f->anchored) {
            RrTraceRec tr = {m->tick, m->cur_func, m->cur_line, calc_sym("scr_in_x_ck")};
            VEC_PUSH(&m->trace, tr);
            *out = calc_int(1);
            return RS_OK;
        }
    }
    return rr_unknown("%s of a work whose position the run does not hold", cname);
}

/* A screen check that answered 0 for an effect work: a free in this pass is the shot leaving the screen. */
static RrStatus note_off_screen(RrMachine *m, RrWork *ew, RrStatus st, const CalcVal *out)
{
    if (st == RS_OK && ew && ew->fx && out->kind == CV_INT && out->u.i == 0) ew->fx->off_screen_tick = m->tick;
    return st;
}

RrStatus rrx_preview_scr_in_ck(RrMachine *m, RrWork *work, CalcVal *out)
{
    return note_off_screen(m, work, rrx_screen_check(m, work, true, true, out), out);
}

RrStatus rrx_c_scr_in_x_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    RrWork *ew;
    (void)self;
    (void)w;
    (void)rrx_fx(m);
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    ew = is_effect_work(args[0]) ? args[0].u.work : NULL;
    return note_off_screen(m, ew, rrx_screen_check(m, ew, true, false, out), out);
}

RrStatus rrx_c_scr_in_y_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    RrWork *ew;
    (void)self;
    (void)w;
    (void)rrx_fx(m);
    if (n < 1) return rr_internal("IndexError", "list index out of range");
    ew = is_effect_work(args[0]) ? args[0].u.work : NULL;
    if (!m->preview) return rr_unknown("a call the run does not model: scr_in_y_ck");
    return note_off_screen(m, ew, rrx_screen_check(m, ew, false, true, out), out);
}

RrStatus rrx_wrap_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    const RrCall *orig = self->inner;
    size_t saved_n;
    RrStatus st;
    if (w == m->fighter) return orig->fn(orig, m, w, args, n, out);
    saved_n = m->states.n;
    st = orig->fn(orig, m, w, args, n, out);
    m->states.n = saved_n;
    return st;
}

/* ---- hooks ---- */

static bool work_in(const RrxWorkVec *v, const RrWork *w)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == w) return true;
    return false;
}

RrStatus rrx_on_start(RrMachine *m)
{
    rrx_refresh(m, rrx_fx(m));
    return RS_OK;
}

RrStatus rrx_on_spawn(RrMachine *m, CalcSym name, const CalcVal *args, size_t n)
{
    /* Speculative main-routine path exploration (routine_run_machine.c:4655-4679): rr_run_main rejects any path
     * that spawns a shot and discards its state, so do not allocate live effect works or tracks here. */
    if (m->join_unknown) return RS_OK;
    RrxFx *fx = rrx_fx(m);
    PyReMatch *sm = pyre_match(re_stem(), name, 0, PYRE_END);
    char *stem_buf = m->preview && !strcmp(name, "Shl38_set") ? util_xstrdup("shl38_00") :
                     sm ? pyre_m_group(sm, 1) : util_xstrdup(name);
    CalcSym stem;
    const RrxFile *f;
    int64_t stype = 0;
    bool has_type;
    size_t rec_idx;
    RrxWorkVec before = {0};
    CalcVal ew = calc_none();
    RrStatus st;

    pyre_match_free(sm);
    for (char *p = stem_buf; *p; p++) *p = (char)tolower((unsigned char)*p);
    stem = calc_sym(stem_buf);
    free(stem_buf);
    /* A new line must not inherit a prior line's terminal-state proof. */
    if (fx->preview_released_line == stem) fx->preview_released_line = NULL;

    f = routine_run_effects_file(stem);
    if (m->preview && (!f || !smap_get(f->funcs, name, NULL))) {
        /* A set routine kept in another of the character's effect files (pls06_01.c defines shl06_01_set2):
         * its works are that file's. */
        const RrxFile *home = routine_run_effects_func_home(name);
        if (home) {
            f = home;
            stem = home->stem;
        }
    }
    has_type = routine_run_shot_type_of(stem, args, n, &stype);
    {
        RrxSpawned rec = {m->tick, stem, has_type, stype, false};
        rec_idx = fx->spawned.n;
        VEC_PUSH(&fx->spawned, rec);
    }
    if (!f || !smap_get(f->funcs, name, NULL)) {
        if (!strncmp(stem,"dm",2)) return rr_unknown("missing damage-work constructor: %s",name);
        code_timing_log(name, "effect: the set routine is not in its file");
        calc_set_add(fx->lost, stem);
        if (!fx->has_lost_attack_tick) {
            fx->has_lost_attack_tick = true;
            fx->lost_attack_tick = m->tick;
        }
        rrx_refresh(m, fx);
        return RS_OK;
    }

    rrx_alive(fx, &before);
    if (m->fighter) rrx_sync_master(m);
    {
        CalcSym old_set = fx->cur_set;
        fx->cur_set = name;
        st = rrx_in_file_call(m, fx, f, m->fighter, name, args, n, &ew);
        fx->cur_set = old_set;
    }
    if (st == RS_UNKNOWN) {
        RrxWorkVec after = {0};
        StrBuf msg;
        rrx_alive(fx, &after);
        for (size_t i = 0; i < after.n; i++) {
            if (!work_in(&before, after.v[i])) {
                StrBuf why;
                sb_init(&why);
                if (routine_run_err.has_where)
                    sb_printf(&why, "%s:%d: %s", routine_run_err.where_func, routine_run_err.where_line,
                              routine_run_err.why ? routine_run_err.why : "");
                else
                    sb_printf(&why, "%s: %s", name, routine_run_err.why ? routine_run_err.why : "");
                rrx_track_close(m, fx, after.v[i], RR_SHOT_LOST, why.s);
                sb_free(&why);
                rrx_mark_lost_neighbours(fx, after.v[i]);
                rrx_unlink(fx, after.v[i]);
            }
        }
        VEC_FREE(&after);
        VEC_FREE(&before);
        if (!strncmp(stem,"dm",2)) return st;
        sb_init(&msg);
        if (routine_run_err.has_where) {
            sb_printf(&msg, "effect: %s:%d: %s", routine_run_err.where_func, routine_run_err.where_line,
                      routine_run_err.why ? routine_run_err.why : "");
        } else {
            sb_printf(&msg, "effect: %s: %s", name, routine_run_err.why ? routine_run_err.why : "");
        }
        code_timing_log(name, msg.s);
        sb_free(&msg);
        routine_run_err_clear();
        calc_set_add(fx->lost, stem);
        if (f->attacks && !fx->has_lost_attack_tick) {
            fx->has_lost_attack_tick = true;
            fx->lost_attack_tick = m->tick;
        }
        rrx_refresh(m, fx);
        return RS_OK;
    }
    VEC_FREE(&before);
    if (st != RS_OK) return st;

    fx->spawned.v[rec_idx].exact = true;
    if (is_effect_work(ew)) m->spawned.v[m->spawned.n - 1] = ew.u.work;
    rrx_refresh(m, fx);
    return RS_OK;
}

/* In the shot tail, a reason that reads a field of the fighter (through pl_w->, plw-> or master_w->) the tail made
 * unknown gets the cause routine_run_tail.c gave for it. */
static void rrx_tail_note(RrMachine *m, const RrxFx *fx, StrBuf *why)
{
    static const char *const via[] = {"pl_w->", "plw->", "master_w->"};
    const char *name;
    if (!fx->tail || !why->s) return;
    /* A camera x the tail lost on the fighter's pos.x it made unknown (scr_x_normal, src/scr.c:842-867). */
    if (strstr(why->s, "camera x the run does not hold") && m->preview_cam_x_lost_pos &&
        calc_set_has(m->fighter->poisoned, calc_sym("pos.x"))) {
        const char *note = rr_tail_why(fx->tail, "pos.x", fx->tail_k);
        if (note) {
            sb_printf(why, " (after the end call: the camera follows the fighter's pos.x: %s)", note);
            return;
        }
    }
    for (size_t i = 0; (name = rr_tail_name(fx->tail, i)); i++) {
        const char *note;
        bool hit = false;
        if (!calc_set_has(m->fighter->poisoned, calc_sym(name))) continue;
        for (size_t v = 0; v < sizeof via / sizeof via[0] && !hit; v++) {
            char pat[48];
            const char *p;
            snprintf(pat, sizeof pat, "%s%s", via[v], name);
            for (p = strstr(why->s, pat); p && !hit; p = strstr(p + 1, pat)) {
                char c = p[strlen(pat)];
                hit = !(c == '_' || c == '.' || (c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'z'));
            }
        }
        if (!hit || !(note = rr_tail_why(fx->tail, name, fx->tail_k))) continue;
        sb_printf(why, " (after the end call: %s)", note);
        return;
    }
}

static RrStatus rrx_walk(RrMachine *m, RrxFx *fx, const int *lists, size_t nlists)
{
    CalcSym s_wf = calc_sym("jmp_addr");
    for (size_t li = 0; li < nlists; li++) {
        RrWork *w = fx->top[lists[li]];
        while (w) {
            if (w->fx->linked) {
                CalcVal fn = routine_run_work_get(w, s_wf);
                const RrxFile *f = routine_run_effects_file(w->fx->stem);
                if (fn.kind != CV_FN || !f || !smap_get(f->funcs, fn.u.fn, NULL)) {
                    if (w->fx->kind == RRX_W_DM) return rr_unknown("unknown damage-work routine");
                    StrBuf why;
                    sb_init(&why);
                    sb_printf(&why, "a work whose routine the run does not hold (%s)", w->name);
                    rrx_lose(m, fx, w, why.s);
                    sb_free(&why);
                } else {
                    CalcVal arg = routine_run_val_work(w);
                    CalcVal dummy = calc_none();
                    RrStatus st = rrx_in_file_call(m, fx, f, w, fn.u.fn, &arg, 1, &dummy);
                    if (st == RS_UNKNOWN) {
                        if (w->fx->kind == RRX_W_DM) return st;
                        StrBuf why;
                        sb_init(&why);
                        if (routine_run_err.has_where) {
                            sb_printf(&why, "%s:%d: %s", routine_run_err.where_func, routine_run_err.where_line,
                                      routine_run_err.why ? routine_run_err.why : "");
                        } else {
                            sb_printf(&why, "%s: %s", fn.u.fn, routine_run_err.why ? routine_run_err.why : "");
                        }
                        routine_run_err_clear();
                        rrx_tail_note(m, fx, &why);
                        rrx_lose(m, fx, w, why.s);
                        sb_free(&why);
                    } else if (st == RS_MOVE_END) {
                        StrBuf why;
                        sb_init(&why);
                        sb_printf(&why, "%s: an effect calls a routine that ends the fighter's move", fn.u.fn);
                        rrx_lose(m, fx, w, why.s);
                        sb_free(&why);
                    } else if (st != RS_OK) {
                        return st;
                    }
                }
            }
            w = w->fx->behind;
        }
    }
    return RS_OK;
}

static bool frame_box_has_atck(const FrameBox *fb)
{
    int64_t a2 = fb->atck_box2 >= 0x8000 ? fb->atck_box2 - 0x10000 : fb->atck_box2;
    return (fb->atck_box & RRX_BOX_MASK) != 0 || (a2 > 0 && (a2 & RRX_BOX_MASK) != 0);
}

static bool val_truthy(CalcVal v)
{
    if (v.kind == CV_NONE) return false;
    if (v.kind == CV_INT) return v.u.i != 0;
    if (v.kind == CV_F32) return v.u.f != 0.0f;
    if (v.kind == CV_DBL) return v.u.d != 0.0;
    return true;
}

static bool rrx_shows_box(const RrMachine *m, const RrWork *w)
{
    int64_t b;
    if (!val_truthy(routine_run_work_get(w, calc_sym("atck_flag"))) || w->cur < 0) return false;
    b = m->data->rows.v[w->cur].box;
    if (m->preview && m->data->char_id == 0x30 && w->fx && !strcmp(w->fx->stem,"shl30_01")) {
        CalcVal box = routine_run_work_get(w,calc_sym("frame_box"));
        if (box.kind != CV_INT || box.u.i != 0x2e) return false;
        b = box.u.i;
    }
    if (b < 0 || (size_t)b >= m->data->frame_boxes.n) return false;
    return frame_box_has_atck(&m->data->frame_boxes.v[b]);
}

static bool rrx_fighter_box(const RrMachine *m)
{
    const RrWork *w = m->fighter;
    int64_t b;
    if (w->cur < 0) return false;
    b = m->data->rows.v[w->cur].box;
    if (b < 0 || (size_t)b >= m->data->frame_boxes.n) return false;
    return frame_box_has_atck(&m->data->frame_boxes.v[b]);
}

/* scr.c:461-473 resets rise_y on every fight-camera frame. Modes 0,3,4
 * select the body height, mode 7 returns to base; all use divisor 4.
 * The corner's stationary rival pins the ordinary X goal at the stage end.
 * all_move.c:34 puts the camera after the shot lists, before CHAIN_DM. */
static RrStatus rrx_camera_frame(RrMachine *m, unsigned mode)
{
    CalcVal y=rrf_fget(m,m->fighter,"pos.y");
    if(y.kind!=CV_F32 || !isfinite(y.u.f)) return rr_unknown("camera requires finite fighter height");
    float h=y.u.f+m->preview_camera_self_top;
    float eh=m->preview_camera_rival_top;
    float rise;
    switch(mode) {
        case 0: rise=fmaxf(h,eh); break;
        case 3: rise=h; break;
        case 4: rise=eh; break;
        case 7: rise=350.0f; break;
        default: return rr_unknown("unknown vertical camera mode");
    }
    float goal=fminf(900.0f,95.0f+fmaxf(0.0f,rise-350.0f));
    m->preview_camera_eye_y+=(goal-m->preview_camera_eye_y)/4.0f;
    return RS_OK;
}

/* scr_quake( scr_work.quake_level ) after the camera's mode move (src/scr.c:461-473,1136-1179): quake_type_tbl sends
 * every level to scr_quake_0 (src/scr.c:286-289), which shakes eye[0].y up and down for 20 frames, shrinking by a
 * twentieth each frame, then clears quake_level. */
static void rrx_preview_quake(RrMachine *m)
{
    static const float size_tbl[3] = {5.0f, 12.5f, 20.0f}; /* src/scr.c:286 */
    static const int32_t time_tbl[3] = {20, 20, 20};        /* src/scr.c:287 */
    unsigned lv = (uint8_t)m->preview_quake_level;
    if (!lv) return;
    if (lv > 3) { m->preview_cam_y_ok = false; return; } /* past quake_type_tbl[3] */
    if (m->preview_quake_flag) {
        m->preview_quake_flag = 0;
        m->preview_quake_on = false;
        m->preview_quake_known = true;
    }
    if (!m->preview_quake_known) { m->preview_cam_y_ok = false; return; } /* quake_on and timer from before the run */
    if (!m->preview_quake_on) {
        m->preview_quake_timer = time_tbl[lv - 1];
        m->preview_quake_dir = 1;
        m->preview_quake_on = true;
        m->preview_quake_size = size_tbl[lv - 1];
        volatile float step = m->preview_quake_size / (float)m->preview_quake_timer;
        m->preview_quake_step = step;
    }
    if (m->preview_quake_timer) {
        m->preview_quake_timer--;
        volatile float d = m->preview_quake_size * (float)m->preview_quake_dir;
        volatile float y = m->preview_cam_eye_y + d;
        m->preview_cam_eye_y = y;
        m->preview_quake_dir = -m->preview_quake_dir;
        volatile float s = m->preview_quake_size - m->preview_quake_step;
        m->preview_quake_size = s;
        return;
    }
    m->preview_quake_on = false;
    m->preview_quake_level = 0;
}

/* Ordinary preview fight camera step (src/all_move.c:34, src/scr.c:461-474,842-890,1069-1085,1377-1421). */
static void rrx_preview_cam_step(RrMachine *m, bool stopped)
{
    if (m->scr && m->scr->written) {
        if (calc_set_has(m->scr->written, calc_sym("scr_type")) ||
            calc_set_has(m->scr->written, calc_sym("eye"))) {
            m->preview_cam_x_ok = false;
            m->preview_cam_y_ok = false;
            return;
        }
        if (calc_set_has(m->scr->written, calc_sym("quake_level")))
            m->preview_cam_y_ok = false; /* src/scr.c:1136-1179: quake shifts eye.y only */
    }
    if (m->preview_cam_fixed) {
        /* assist: point fighters stay at round-start (src/scr.c:637-638), so scr_y_normal's goal stays 95
         * (src/scr.c:873-890); only a quake moves eye.y off it, and the follow brings it back */
        if (m->preview_cam_y_ok && (m->preview_quake_level || m->preview_cam_eye_y != 95.0f)) {
            if (m->preview_cam_y_mode != 0) m->preview_cam_y_ok = false;
            else rrv_cam_y_follow(0.0f, false, NULL, &m->preview_cam_eye_y);
        }
        if (m->preview_cam_y_ok) rrx_preview_quake(m);
        return;
    }
    float rival_top = 0.0f;
    bool has_rival_top = false;
    if (m->preview_cam_throw) {
        /* side 1's point is the held target (src/scr.c:637-638): scr_x_normal reads its pos.x and scr_y_normal its
         * pos.y + DOT_Y(size_top) (src/scr.c:842-890) */
        RrWork *e = m->preview_throw_target;
        CalcVal ex = e ? rrf_fget(m, e, "pos.x") : calc_none();
        CalcVal ey = e ? rrf_fget(m, e, "pos.y") : calc_none();
        bool pos_lost = !e || calc_set_has(e->poisoned, calc_sym("pos"));
        if (pos_lost || ex.kind != CV_F32 || !isfinite(ex.u.f) || calc_set_has(e->poisoned, calc_sym("pos.x")))
            m->preview_cam_x_ok = false;
        else
            m->preview_cam_rival_x = ex.u.f;
        if (pos_lost || ey.kind != CV_F32 || !isfinite(ey.u.f) || calc_set_has(e->poisoned, calc_sym("pos.y"))) {
            m->preview_cam_y_ok = false;
        } else {
            volatile float t = ey.u.f + m->preview_cam_rival_top;
            rival_top = t;
            has_rival_top = true;
        }
    }
    if (m->preview_cam_x_ok) {
        if (stopped) {
            /* src/pl_sub.c:1575, src/scr.c:1069-1075,1379-1382: x_mode 1 stays; stop_x_mode 10 holds goal_x. */
            if (m->preview_cam_x_mode != 1)
                rrv_cam_x_step(m->preview_cam_goal_x, 8.0f, &m->preview_cam_goal_x, &m->preview_cam_eye_x);
        } else if (m->preview_cam_x_mode == 0) {
            CalcVal fx = rrf_fget(m, m->fighter, "pos.x");
            if (fx.kind == CV_F32 && isfinite(fx.u.f))
                rrv_cam_x_normal(fx.u.f, m->preview_cam_rival_x, &m->preview_cam_goal_x, &m->preview_cam_eye_x);
            else
                m->preview_cam_x_ok = false, m->preview_cam_x_lost_pos = true;
        } else if (m->preview_cam_x_mode == 1 || m->preview_cam_x_mode == 2) {
            /* scr_x_stop (src/scr.c:895-903): eye.x stays */
        } else {
            m->preview_cam_x_ok = false;
        }
    }
    if (m->preview_cam_y_ok) {
        /* y modes 3 and 4 stay held only while they follow this fighter (scr_excep_set, routine_run_machine.c). */
        if (stopped || m->preview_cam_y_mode == 0 || m->preview_cam_y_mode == 3 || m->preview_cam_y_mode == 4) {
            /* scr_y_normal (src/scr.c:873-890) and scr_y_stop_pl (src/scr.c:970-988,1081-1085): a stationary
             * grounded non-Abyss opponent has size_top * DOT_Y(1) <= 342.86 <= 350, so rise_y depends only on
             * this fighter's height. */
            CalcVal fy = rrf_fget(m, m->fighter, "pos.y");
            if (fy.kind == CV_F32 && isfinite(fy.u.f)) {
                volatile float top = fy.u.f + m->preview_cam_self_top;
                float t = top;
                /* scr_y_normal: the higher of the two tops (src/scr.c:881-884); in a throw the target's is held
                 * each frame. A stop's scr_y_stop_pl and modes 3 and 4 follow the fighter alone (src/scr.c:970-988,
                 * 1081-1085). */
                if (has_rival_top && !stopped && m->preview_cam_y_mode == 0 && !(t > rival_top)) t = rival_top;
                rrv_cam_y_follow(t, true, NULL, &m->preview_cam_eye_y);
            } else
                m->preview_cam_y_ok = false;
        } else if (m->preview_cam_y_mode == 7) {
            rrv_cam_y_follow(0.0f, false, NULL, &m->preview_cam_eye_y); /* scr_y_base (src/scr.c:1029-1036) */
        } else if (m->preview_cam_y_mode == 1 || m->preview_cam_y_mode == 2) {
            /* scr_y_stop (src/scr.c:908-914): eye.y stays */
        } else {
            m->preview_cam_y_ok = false;
        }
    }
    if (m->preview_cam_y_ok) rrx_preview_quake(m); /* after scr_mode_move (src/scr.c:470-471) */
}

static RrStatus rrx_frame(RrMachine *m, RrxFx *fx, bool stopped, bool in_freeze)
{
    int32_t saved_lo = m->stop_lo, saved_hi = m->stop_hi;
    CalcSym s_hs = calc_sym("hit_stop");
    CalcVal saved_hs = calc_none();
    bool had_hs;
    RrStatus st;
    RrxWorkVec alive = {0};

    rrx_sync_master(m);
    fx->fx_stop = stopped;
    if (stopped) m->stop_lo = m->stop_hi = m->tick;
    if (!stopped && rrx_fighter_box(m)) fx->contact = true;

    had_hs = calc_map_get(m->fighter->fields, s_hs, &saved_hs);
    /* The coil capture keeps Omega's real hit stop: shl30_02.c:198 waits on it. */
    if (!m->preview_coil) calc_map_set(m->fighter->fields, s_hs, fx->contact && !m->preview ? calc_none() : calc_int(0));

    if (m->preview_dynamic_camera) {
        st = stopped ? rrx_walk(m,fx,WALK_STOP,2) : rrx_walk(m,fx,WALK_FREE,4);
        if (st==RS_OK) st=m->maximum ? rr_maximum_camera(m, stopped) :
            rrx_camera_frame(m, stopped ? m->preview_camera_stop_y_mode : m->preview_camera_y_mode);
        if (st==RS_OK && !stopped) st=rrx_walk(m,fx,WALK_FREE+4,1);
    } else if (m->preview_cam_x_ok || m->preview_cam_y_ok) {
        st = stopped ? rrx_walk(m, fx, WALK_STOP, 2) : rrx_walk(m, fx, WALK_FREE, 4);
        if (st == RS_OK) rrx_preview_cam_step(m, stopped);
        if (st == RS_OK && !stopped) st = rrx_walk(m, fx, WALK_FREE + 4, 1);
    } else st = stopped ? rrx_walk(m, fx, WALK_STOP, 2) : rrx_walk(m, fx, WALK_FREE, sizeof WALK_FREE / sizeof *WALK_FREE);

    /* finally */
    m->stop_lo = saved_lo;
    m->stop_hi = saved_hi;
    fx->fx_stop = false;
    if (m->preview_coil) {}
    else if (had_hs) calc_map_set(m->fighter->fields, s_hs, saved_hs);
    else calc_map_del(m->fighter->fields, s_hs);

    if (st != RS_OK) return st;

    if (m->grav && !stopped) {
        /* Hyper Grav: observe the magnets and make the hit pass while in_hit_list is still set. */
        st = rr_grav_frame(m, fx, stopped);
        if (st != RS_OK) return st;
    }
    rrx_alive(fx, &alive);
    if (m->maximum && (st = rr_maximum_hits(m, stopped)) != RS_OK) { VEC_FREE(&alive); return st; }
    if (!stopped && m->preview_camera_rival_data) {
        st=rr_camera_no_contact(m,m->fighter);
        for(size_t i=0;st==RS_OK && i<alive.n;i++) {
            RrWork *w=alive.v[i];
            if(w->fx->in_hit_list) st=rr_camera_no_contact(m,w);
        }
        if(st!=RS_OK) { VEC_FREE(&alive); return st; }
    }
    if (!stopped && m->preview_lunch_rival_data) {
        st=rr_lunch_no_contact(m,m->fighter);
        for(size_t i=0;st==RS_OK && i<alive.n;i++) {
            RrWork *w=alive.v[i];
            if(w->fx->in_hit_list) st=rr_lunch_no_contact(m,w);
        }
        if(st!=RS_OK) { VEC_FREE(&alive); return st; }
    }
    if (m->preview_coil && (st = rr_coil_end_tick(m)) != RS_OK) { VEC_FREE(&alive); return st; }
    if (!stopped && m->preview_coil && (st = rr_coil_contact(m)) != RS_OK) { VEC_FREE(&alive); return st; }
    for (size_t i = 0; i < alive.n; i++) {
        RrWork *w = alive.v[i];
        bool shows = rrx_shows_box(m, w);
        if (!stopped && fx->dummy.enabled && w->fx->in_hit_list) rrx_dummy_test(m, fx, w);
        if (!stopped && w->fx->in_hit_list && shows) fx->contact = true;
        if (!fx->has_box_tick && !fx->box_in_freeze && shows) {
            if (in_freeze) {
                fx->box_in_freeze = true;
            } else {
                fx->has_box_tick = true;
                fx->box_tick = m->tick;
            }
        }
        if (!stopped && w->fx->in_hit_list && val_truthy(routine_run_work_get(w, calc_sym("atck_flag"))) && shows) {
            if (w->fx->hit_zero) {
                CalcVal ano = routine_run_work_get(w, calc_sym("atck_no"));
                RrxEffectHit h;
                h.tick = m->tick;
                h.atck_no.known = ano.kind == CV_INT;
                h.atck_no.v = ano.kind == CV_INT ? ano.u.i : 0;
                h.stem = w->fx->stem;
                VEC_PUSH(&fx->hits, h);
            }
            w->fx->hit_zero = false;
        }
        w->fx->in_hit_list = false;
    }
    VEC_FREE(&alive);
    return RS_OK;
}

RrStatus rrx_after_fighter(RrMachine *m, int tick)
{
    RrxFx *fx = m->fx;
    RrWork *f;
    bool stopped;
    RrStatus st;
    if (!fx) return RS_OK;
    f = m->fighter;
    {
        CalcSym s_attr = calc_sym("atck_attr");
        while (fx->reset_attrs.n < fx->resets.n) {
            CalcVal av = calc_none();
            RrOptInt oi = {false, 0};
            if (!calc_set_has(f->poisoned, s_attr) && calc_map_get(f->fields, s_attr, &av) && av.kind == CV_INT) {
                oi.known = true;
                oi.v = av.u.i;
            }
            VEC_PUSH(&fx->reset_attrs, oi);
        }
    }
    stopped = (m->flash_tick.kind == CV_INT && m->flash_tick.u.i == tick) || (m->stop_lo <= tick && tick <= m->stop_hi);
    if (calc_set_len(fx->lost) > 0) rrx_refresh(m, fx);
    if (m->preview_dynamic_camera && m->flash_tick.kind==CV_INT && m->flash_tick.u.i==tick)
        m->preview_camera_stop_y_mode=m->preview_camera_y_mode; /* hyper_ef.c:191 */
    if ((st = rrx_frame(m, fx, stopped, false)) != RS_OK) return st;

    if (m->flash_tick.kind == CV_INT && m->flash_tick.u.i == tick && m->stop_hi < tick) {
        RrxWorkVec alive = {0}, st_works = {0};
        CalcVal prm = calc_none();
        bool need_jump;
        rrx_alive(fx, &alive);
        for (size_t i = 0; i < alive.n; i++) {
            int k = alive.v[i]->fx->kind;
            if (k == RRX_W_SHL_ST || k == RRX_W_PLS_ST) VEC_PUSH(&st_works, alive.v[i]);
        }
        VEC_FREE(&alive);
        need_jump = calc_map_get(f->fields, calc_sym("cg_prm"), &prm) && prm.kind == CV_INT && prm.u.i < 0;
        if ((st_works.n > 0 || need_jump) && m->freeze.kind == CV_NONE) {
            if (need_jump) {
                VEC_FREE(&st_works);
                return rr_unknown("a flash on a row with cg_prm < 0 and no freeze length");
            }
            for (size_t i = 0; i < st_works.n; i++) {
                rrx_lose(m, fx, st_works.v[i], "a work in an _ST list through a freeze whose length the run does not hold");
            }
        } else if (st_works.n > 0 || need_jump || (m->preview_dynamic_camera && m->freeze.kind==CV_INT)) {
            m->freeze_stepped = true;
            for (int64_t k = 0; k < m->freeze.u.i; k++) {
                if ((st = routine_run_frame_jump(m, f)) != RS_OK) {
                    VEC_FREE(&st_works);
                    return st;
                }
                if (st_works.n > 0 || m->preview_dynamic_camera) {
                    fx->in_freeze = true; /* rrx_preview_clock: this frame is not in freeze_ticks yet */
                    st = rrx_frame(m, fx, true, true);
                    fx->in_freeze = false;
                    if (st != RS_OK) {
                        VEC_FREE(&st_works);
                        return st;
                    }
                }
                if ((st = rr_record_freeze_tick(m)) != RS_OK) {
                    VEC_FREE(&st_works);
                    return st;
                }
            }
        }
        VEC_FREE(&st_works);
    }
    rrx_record_pass(m, fx, true);
    return RS_OK;
}

static bool tracked_alive(const RrxFx *fx)
{
    for (size_t i = 0; i <= RRX_W_DM; i++)
        for (RrWork *w = fx->top[i]; w; w = w->fx->behind)
            if (w->fx->track >= 0 && (size_t)w->fx->track < fx->tracks.n &&
                fx->tracks.v[w->fx->track].end == RR_SHOT_OPEN) return true;
    return false;
}

/* Captain America's shield (shl0b_00) is his again: the game never frees it (pl_sub.c:514 installs it for the round)
 * nor its two parts (shl0b_01, freed only once his routine_0 reaches 2, src/shl0b_01.c:115-119). Thrown, it is away
 * (type 1, shield_st 1, src/shl0b_00.c:1034); it comes back to him when shl0b_00_back runs with type 0
 * (src/shl0b_00.c:1205-1213): his catch in shl0b_00_dm_ck (:1129-1141, its catch box on his body box) or its own
 * return in shl0b_00_wait_ck (:1093-1109). From then on shield_st is 0, which his own code reads as the shield in his
 * hand (slash_ck and shield_req throw it again only then, src/s_pl0b.c:201, src/shl0b_00.c:1221; the normals pick
 * their with-shield attacks by it, src/s_pl0b.c:329-379), and the shield is drawn from his frame table, part of his
 * own picture (shl0b_00_follow_move, src/shl0b_00.c:284-306,1052-1090; its parts likewise, src/shl0b_01.c:120-129).
 * So at the end of the pass in which the shield's type and his shield_st are both 0 the shot is over: its track and
 * its parts' tracks stop there and stay RR_SHOT_OPEN ("alive when the run stopped": the work is alive, the run stops
 * following it), with end_tick that pass. The tracks are detached from their works, so no later pass is recorded and
 * the tail stops once nothing else is followed. False if the held shield could leave him again with nothing pressed:
 * only another Shield Slash or a throw (shield_req, src/s_pl0b.c:1089) does, which the preview does not press. */
static void shield_held_stop(RrMachine *m, RrxFx *fx)
{
    RrxWorkVec al = {0};
    RrWork *shield = NULL;
    CalcVal ty, st = calc_none();
    if (!m->data || m->data->char_id != 0x0b || !m->fighter) return;
    rrx_alive(fx, &al);
    for (size_t i = 0; i < al.n && !shield; i++)
        if (al.v[i]->fx && !strcmp(al.v[i]->fx->stem, "shl0b_00") && al.v[i]->fx->track >= 0 &&
            (size_t)al.v[i]->fx->track < fx->tracks.n && fx->tracks.v[al.v[i]->fx->track].end == RR_SHOT_OPEN)
            shield = al.v[i];
    if (shield) {
        ty = routine_run_work_get(shield, calc_sym("type"));
        if (ty.kind == CV_INT && ty.u.i == 0 && !calc_set_has(shield->poisoned, calc_sym("type")) &&
            calc_map_get(m->fighter->local, calc_sym("shield_st"), &st) && st.kind == CV_INT && st.u.i == 0 &&
            !calc_set_has(m->fighter->poisoned, calc_sym("shield_st"))) {
            for (size_t i = 0; i < al.n; i++) {
                RrWork *w = al.v[i];
                if (!w->fx || (strcmp(w->fx->stem, "shl0b_00") && strcmp(w->fx->stem, "shl0b_01"))) continue;
                if (w->fx->track < 0 || (size_t)w->fx->track >= fx->tracks.n) continue;
                if (fx->tracks.v[w->fx->track].end != RR_SHOT_OPEN) continue;
                fx->tracks.v[w->fx->track].end_tick = m->tick;
                w->fx->track = -1;
            }
        }
    }
    VEC_FREE(&al);
}

void rrx_shot_tail(RrMachine *m, int32_t t)
{
    RrxFx *fx = m->fx;
    if (!m->preview || !fx || m->grav || m->bee || m->maximum || m->preview_coil || m->preview_heal_partner ||
        m->preview_throw_target || m->preview_combo_target || !tracked_alive(fx)) return;
    /* What the result is made of: the tail must change none of it. */
    bool has_box_tick = fx->has_box_tick, box_in_freeze = fx->box_in_freeze, contact = fx->contact;
    bool has_lost_attack_tick = fx->has_lost_attack_tick;
    int32_t box_tick = fx->box_tick, lost_attack_tick = fx->lost_attack_tick;
    size_t n_hits = fx->hits.n, n_resets = fx->resets.n, n_reset_attrs = fx->reset_attrs.n, n_fx_spawned = fx->spawned.n;
    CalcSym released = fx->preview_released_line;
    size_t n_trace = m->trace.n, n_spawns = m->spawns.n, n_uncounted = m->uncounted.n, n_states = m->states.n;
    size_t n_ticks = m->ticks.n, n_freeze = m->freeze_ticks.n, n_steppers = m->steppers.n, n_hit_reads = m->hit_reads.n;
    size_t n_moved = m->moved.n, n_countdowns = m->countdowns.n, n_spawned = m->spawned.n;
    size_t n_log = code_timing_unknown_log.n;
    int32_t stop_lo = m->stop_lo, stop_hi = m->stop_hi;
    CalcVal flash_tick = m->flash_tick;

    /* The move ended in an end call (pl_stand_ret, pl_jump_ret, pl_jump_ret2, pl_sjump_ret, pl_stop_stand_ret), which
     * the run does not step: pl_act.c:47-109 picks the fighter's next action by its stance, flight, facing and
     * stick, and pl_act_set (pl_act.c:1291-1306, act_st_set at :1215-1225) sets act_st, old_act_st, team_type,
     * cancel_timer and routine_1..3 and its action's char_set the char_no. A flight goes on in the character's
     * own main, which ends it on a timer (s_pl2e.c:283-290, pl_fly.c:103-108) the tail does not run either
     * (routine_run_tail.c's flight_end gives Iron Man's from the timer the run holds). With no
     * input after the move those fields are what routine_run_tail.c works out from the game's code, frame by frame;
     * where that depends on something the run does not hold they are unknown to a shot in the tail, and a shot that
     * reads them is lost there, with the cause added to its reason.
     *
     * The values routine_run_round.c gave the fighter stay as they are: only the player's next input changes them (a
     * tag for team_no, be_flag and disp_flag, pl_com.c:596, change_tag at pl_tag.c:430-438 and its change_out at
     * pl_main.c:1339-1342; another special or hyper for the rest, named in each entry's comment), and a preview shows
     * the move alone, with no input after it. An assist is different: it leaves the fight by itself on that change_out
     * once its attack is over (team_end_ck, pl_team.c:507-520; act_change_assist_end, pl_main.c:1606-1631,
     * change_type 2; act_change_out's hop, pl_main.c:1215-1345), which routine_run_tail.c (assist_end) steps through
     * to the frame it leaves the screen: be_flag and disp_flag 0. */
    RrTail tail;
    /* The corner scenario (routine_run_run.c, preview_corner_whiff) holds its camera's x at the stage end,
     * preview_corner_eye_x = sign * (1280 - 320), with the still opponent standing on the outer wall, where its own
     * pl_wall_ck keeps it at eye.x + sign * 285 (src/pl_sub.c:1109-1119). From the end call on the tail reads them as
     * the fight camera's (the turn of pl_jump_ret's pl_dir_set and pl_stand_ret's pl_turn_ck, pl_wall_ck): scr_x_normal
     * then keeps the eye where it is, since for any fighter x inside the screen (eye.x - 285 on) the goal is at or
     * beyond the stage-limited one (src/scr.c:842-866,1427-1436). The move's own run is left as it was. False if
     * the opponent were not on that wall, which is the scenario's own premise. An assist's corner run (move_preview.c,
     * corner_assist) has the same premise: the camera follows the two points (scr_x_normal), and its point partner,
     * standing still, is inside that screen as pl_wall_ck keeps every point (src/pl_sub.c:1109-1119), so the eye stays
     * at the stage end the same way. The round-start places of an assist's other runs (preview_cam_fixed,
     * routine_run_run.c) are not this run's: the corner run does not set them.
     * A corner run with a wall target (routine_run_run.c, preview_corner_whiff: the still Ryu it puts on that wall at
     * preview_corner_eye_x + sign * 285) holds the same camera when that target is still there at the end call: pl_turn_ck
     * and pl_dir_set read the opponent as target_w->pos.x (src/pl_act.c:553-579), which is that target's x, and
     * scr_x_normal with that x and the fighter's anywhere inside the screen gives the stage-limited goal as above
     * (d2 = 85 moves the goal out, scr_x_limit puts it back, src/scr.c:842-866,1427-1436). False if the move had moved
     * that target (its x is then not the wall's, and the rule does not apply), or if the camera were driven by
     * something else (the dynamic camera routes are left out). */
    bool wall_still = !m->preview_wall_target;
    if (m->preview_wall_target) {
        CalcVal wx = rrf_fget(m, m->preview_wall_target, "pos.x");
        float at = m->preview_corner_eye_x + (m->preview_corner_eye_x > 0.0f ? 285.0f : -285.0f);
        wall_still = wx.kind == CV_F32 && wx.u.f == at &&
                     !calc_set_has(m->preview_wall_target->poisoned, calc_sym("pos.x"));
    }
    if (m->preview_corner_whiff && !m->preview_cam_x_ok && !m->preview_dynamic_camera && wall_still) {
        m->preview_cam_x_ok = true;
        m->preview_cam_eye_x = m->preview_cam_goal_x = m->preview_corner_eye_x;
        m->preview_cam_rival_x = m->preview_corner_eye_x + (m->preview_corner_eye_x > 0.0f ? 285.0f : -285.0f);
        m->preview_cam_x_mode = 0;
        m->preview_cam_fixed = false;
    }
    rr_tail_begin(m, &tail);
    fx->tail = &tail;

    for (int32_t k = 0; k < RRX_TAIL_LIMIT && tracked_alive(fx); k++) {
        RrStatus st;
        m->tick = t + k;
        fx->tail_k = k;
        rr_tail_frame(m, &tail, k);
        st = rrx_frame(m, fx, false, false);
        if (st != RS_OK) {
            /* The stage cannot go on: every shot still alive is lost, for the reason the stage gave. */
            RrxWorkVec alive = {0};
            StrBuf why;
            sb_init(&why);
            if (routine_run_err.has_where)
                sb_printf(&why, "tail: %s:%d: %s", routine_run_err.where_func, routine_run_err.where_line,
                          routine_run_err.why ? routine_run_err.why : "");
            else
                sb_printf(&why, "tail: %s", routine_run_err.why ? routine_run_err.why : "the effects stage stopped");
            routine_run_err_clear();
            rrx_alive(fx, &alive);
            for (size_t i = 0; i < alive.n; i++) rrx_lose(m, fx, alive.v[i], why.s);
            VEC_FREE(&alive);
            sb_free(&why);
            break;
        }
        rrx_record_pass(m, fx, false);
        shield_held_stop(m, fx);
    }
    fx->tail = NULL;
    for (size_t i = 0; i < fx->tracks.n; i++) {
        RrShotTrack *tr = &fx->tracks.v[i];
        if (tr->end == RR_SHOT_OPEN && !tr->end_tick) { /* an end_tick: stopped while alive (shield_held_stop) */
            tr->end = RR_SHOT_CUT;
            tr->end_tick = m->tick;
        }
    }

    fx->has_box_tick = has_box_tick;
    fx->box_in_freeze = box_in_freeze;
    fx->contact = contact;
    fx->has_lost_attack_tick = has_lost_attack_tick;
    fx->box_tick = box_tick;
    fx->lost_attack_tick = lost_attack_tick;
    fx->hits.n = n_hits;
    fx->resets.n = n_resets;
    fx->reset_attrs.n = n_reset_attrs;
    fx->spawned.n = n_fx_spawned;
    fx->preview_released_line = released;
    m->trace.n = n_trace;
    m->spawns.n = n_spawns;
    m->uncounted.n = n_uncounted;
    m->states.n = n_states;
    m->ticks.n = n_ticks;
    m->freeze_ticks.n = n_freeze;
    m->steppers.n = n_steppers;
    m->hit_reads.n = n_hit_reads;
    m->moved.n = n_moved;
    m->countdowns.n = n_countdowns;
    m->spawned.n = n_spawned;
    while (code_timing_unknown_log.n > n_log) {
        CtLogLine *l = &code_timing_unknown_log.v[--code_timing_unknown_log.n];
        free(l->name);
        free(l->text);
    }
    m->stop_lo = stop_lo;
    m->stop_hi = stop_hi;
    m->flash_tick = flash_tick;
    rr_tail_end(m, &tail);
    m->tick = t;
}

void rrx_result(RrMachine *m, RrRoutineRun *res)
{
    RrxFx *fx = m->fx;
    if (!fx) return;
    /* Move the shot tracks and the fighter's positions (preview only; empty otherwise). */
    for (size_t i = 0; i < res->shot_tracks.n; i++) VEC_FREE(&res->shot_tracks.v[i].ticks);
    VEC_FREE(&res->shot_tracks);
    VEC_FREE(&res->fighter_pos);
    res->shot_tracks = fx->tracks;
    res->fighter_pos = fx->fighter_pos;
    rrx_dummy_result(m, res);
    memset(&fx->tracks, 0, sizeof fx->tracks);
    memset(&fx->fighter_pos, 0, sizeof fx->fighter_pos);
    for (size_t i = 0; i < fx->resets.n; i++) VEC_PUSH(&res->resets, fx->resets.v[i]);
    for (size_t i = 0; i < fx->reset_attrs.n; i++) VEC_PUSH(&res->reset_attrs, fx->reset_attrs.v[i]);
    if (!fx->has_lost_attack_tick && fx->hits.n > 0) {
        bool all_anchored = true;
        for (size_t i = 0; i < fx->hits.n; i++) {
            const RrxFile *f = routine_run_effects_file(fx->hits.v[i].stem);
            if (!f || !f->anchored) {
                all_anchored = false;
                break;
            }
        }
        if (all_anchored) {
            res->has_shot_hits = true;
            for (size_t i = 0; i < fx->hits.n; i++) {
                RrHitRec hr = {fx->hits.v[i].tick, fx->hits.v[i].atck_no};
                VEC_PUSH(&res->shot_hits, hr);
            }
        }
    }
    if (!fx->has_box_tick) {
        if (!fx->has_lost_attack_tick && !fx->box_in_freeze) {
            for (size_t i = 0; i < fx->spawned.n; i++) {
                const RrxFile *f = routine_run_effects_file(fx->spawned.v[i].stem);
                if (f && f->attacks) {
                    res->shot_box_pending = true;
                    break;
                }
            }
        }
        return;
    }
    if (fx->has_lost_attack_tick && fx->lost_attack_tick <= fx->box_tick) return;
    res->shot_box_tick.known = true;
    res->shot_box_tick.v = fx->box_tick;
}
