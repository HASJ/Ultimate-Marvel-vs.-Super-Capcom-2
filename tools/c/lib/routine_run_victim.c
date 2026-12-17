/* routine_run_victim: see routine_run_victim.h. */
#include "routine_run_victim.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "char_props.h"
#include "pl_dat.h"
#include "routine_run_float.h"
#include "routine_run_machine.h"

static void rrv_data_free(void *p) { frame_data_free(p); }

/* ---- Work field helpers ---- */

bool rrv_get_int(const RrWork *w, const char *name, int64_t *out)
{
    CalcSym s = calc_sym(name);
    CalcVal v;
    if (calc_set_has(w->poisoned, s) || !calc_map_get(w->fields, s, &v) || v.kind != CV_INT) return false;
    *out = v.u.i;
    return true;
}

bool rrv_get_int_dflt(const RrWork *w, const char *name, int64_t *out)
{
    CalcSym s = calc_sym(name);
    if (calc_set_has(w->poisoned, s)) return false;
    CalcVal v;
    if (!calc_map_get(w->fields, s, &v)) {
        *out = 0;
        return w->zero_default;
    }
    if (v.kind != CV_INT) return false;
    *out = v.u.i;
    return true;
}

bool rrv_get_int_zero(const RrWork *w, const char *name, int64_t *out)
{
    CalcSym s = calc_sym(name);
    if (calc_set_has(w->poisoned, s)) return false;
    CalcVal v;
    if (!calc_map_get(w->fields, s, &v)) {
        *out = 0;
        return true;
    }
    if (v.kind != CV_INT) return false;
    *out = v.u.i;
    return true;
}

void rrv_put_int(RrWork *w, const char *name, int64_t v)
{
    CalcSym s = calc_sym(name);
    calc_set_discard(w->poisoned, s);
    calc_map_set(w->fields, s, calc_int(v));
}

void rrv_put_work(RrWork *w, const char *name, RrWork *x)
{
    CalcSym s = calc_sym(name);
    calc_set_discard(w->poisoned, s);
    calc_map_set(w->fields, s, routine_run_val_work(x));
}

bool rrv_get_work(const RrWork *w, const char *name, RrWork **out)
{
    CalcSym s = calc_sym(name);
    CalcVal v;
    if (calc_set_has(w->poisoned, s) || !calc_map_get(w->fields, s, &v) || v.kind != CV_WORK) return false;
    *out = v.u.work;
    return true;
}

bool rrv_get_float(RrMachine *m, RrWork *w, const char *name, float *out)
{
    if (calc_set_has(w->poisoned, calc_sym(name))) return false;
    CalcVal v = rrf_fget(m, w, name);
    if (v.kind != CV_F32 || !isfinite(v.u.f)) return false;
    *out = v.u.f;
    return true;
}

void rrv_poison(RrWork *w, const char *name) { calc_set_add(w->poisoned, calc_sym(name)); }

/* ---- Ryu DAT, idle loop, grip table and knock-back tables ---- */

RrStatus rrv_load_ryu(RrMachine *m, RrVictim *v, const char *missing)
{
    CharSourceData cd = {0};
    char *err = NULL;
    if (!c_data_load_character(calc_root(), 0, &cd, &err)) {
        free(err);
        return rr_unknown("%s", missing);
    }
    free(err);
    FdPlDatCharData *d = calc_arena_alloc(m->arena, sizeof *d);
    memset(d, 0, sizeof *d);
    frame_data_from_char_data(0, &cd, d);
    c_data_free(&cd);
    calc_arena_on_free(m->arena, rrv_data_free, d);
    v->data = d;
    return RS_OK;
}

RrVictimIdleResult rrv_idle_bounds(RrVictim *v, unsigned flags)
{
    const FdPlDatCharData *d = v->data;
    int64_t row;
    if (!frame_data_map_get(&d->start, frame_data_ga_key(0, 0), &row) || row < 0 || (uint64_t)row >= d->rows.n)
        return RRV_IDLE_MISSING;
    if (flags & RRV_IDLE_ALIAS_05) {
        int64_t release_row;
        if (!frame_data_map_get(&d->start, frame_data_ga_key(0, 5), &release_row) || release_row != row)
            return RRV_IDLE_ALIAS;
    }
    bool ended = false, loop_ok = false;
    size_t last = (size_t)row;
    for (size_t i = (size_t)row; i < d->rows.n; i++) {
        if ((flags & RRV_IDLE_CONST_BOX) && d->rows.v[i].box != d->rows.v[row].box)
            return RRV_IDLE_COLLISION;
        if ((flags & RRV_IDLE_NO_NEG_PRM) && (int8_t)d->rows.v[i].prm < 0)
            return RRV_IDLE_COLLISION;
        if (d->rows.v[i].end & 0x80) {
            ended = true;
            last = i;
            if (flags & RRV_IDLE_LOOP_BACK) {
                int64_t next;
                loop_ok = frame_data_map_get(&d->loop, (int64_t)i, &next) && next == row;
            } else {
                loop_ok = true;
            }
            break;
        }
    }
    if (!ended || !loop_ok) return RRV_IDLE_UNBOUNDED;
    v->idle_first = (size_t)row;
    v->idle_last = last;
    v->idle_box = d->rows.v[row].box;
    if ((flags & RRV_IDLE_CHECK_BOX_BOUNDS) && (v->idle_box < 0 || (uint64_t)v->idle_box >= d->frame_boxes.n))
        return RRV_IDLE_BOX;
    v->row = (int32_t)row;
    v->ctr = (int)(int8_t)d->rows.v[row].ctr;
    return RRV_IDLE_OK;
}

RrStatus rrv_check_idle_loop(RrVictim *v, unsigned flags, const char *tag)
{
    switch (rrv_idle_bounds(v, flags)) {
    case RRV_IDLE_OK: return RS_OK;
    case RRV_IDLE_MISSING: return rr_unknown("%s opponent has no standing animation", tag);
    case RRV_IDLE_ALIAS: return rr_unknown("%s opponent no longer uses the reviewed standing alias", tag);
    case RRV_IDLE_COLLISION: return rr_unknown("%s opponent's idle collision changes during the scenario", tag);
    case RRV_IDLE_UNBOUNDED: return rr_unknown("%s opponent's standing loop is not bounded", tag);
    case RRV_IDLE_BOX: return rr_unknown("%s opponent's frame box is unknown", tag);
    }
    return rr_unknown("%s opponent's idle state is unknown", tag);
}

RrStatus rrv_load_grips(RrVictim *v, int char_id, const char *tag)
{
    PlDatArchive a = {0};
    char *disc = frame_data_default_disc_dir(calc_root());
    char *path = frame_data_pl_dat_path(char_id, disc);
    char message[256];
    bool ok = pl_dat_open(&a, path, message, sizeof message);
    free(path);
    free(disc);
    if (!ok) return rr_unknown("%s needs PL%02X_DAT.BIN for the grip table (%s)", tag, char_id, message);
    if (a.parts[3].len < sizeof v->grips) {
        pl_dat_close(&a);
        return rr_unknown("%s grip table in PL%02X_DAT.BIN is shorter than 128 records", tag, char_id);
    }
    memcpy(v->grips, a.parts[3].ptr, sizeof v->grips);
    pl_dat_close(&a);
    return RS_OK;
}

RrStatus rrv_load_dm_tables(RrMachine *m, RrVictim *v, int attacker_char_id, bool with_weights, const char *tag)
{
    struct {
        const char *name;
        int64_t *dst;
        size_t n, at;
        bool exact;
    } tb[5] = {
        {"dm_pow_tbl", v->pow_tbl, 16, 0, !with_weights},
        {"back_spd_tbl", v->back_tbl, 16, 0, !with_weights},
        {"weight_diff_tbl", v->wdiff_tbl, 16, 0, false},
        {"weight_tbl", &v->weight_f, 1, (size_t)attacker_char_id, false},
        {"weight_tbl", &v->weight_r, 1, 0, false}
    };
    size_t count = with_weights ? 5u : 2u;
    for (size_t i = 0; i < count; i++) {
        CharPropsInts vals = {0};
        SrcPatchErr e = {0};
        bool ok = char_props_table_values(m->preview_source_root, "src/chrdef.c", tb[i].name, &vals, &e) &&
                  (tb[i].exact ? vals.n == tb[i].n : vals.n >= tb[i].at + tb[i].n);
        for (size_t k = 0; ok && k < tb[i].n; k++) tb[i].dst[k] = vals.v[tb[i].at + k];
        VEC_FREE(&vals);
        src_patch_err_free(&e);
        if (!ok) {
            if (!with_weights) return rr_unknown("%s needs the 16 entries of %s (src/chrdef.c)", tag, tb[i].name);
            return rr_unknown("%s requires %s of src/chrdef.c", tag, tb[i].name);
        }
    }
    return RS_OK;
}

RrStatus rrv_place_work(RrMachine *m, RrWork *w, float x)
{
    RrStatus st = rrf_fset(m, w, "pos.x", calc_f32(x));
    if (st == RS_OK) st = rrf_fset(m, w, "pos.y", calc_f32(0.0f));
    if (st == RS_OK) st = rrf_fset(m, w, "ground_y", calc_f32(0.0f));
    if (st == RS_OK) st = rrf_fset(m, w, "scale.x", calc_f32(1.0f));
    if (st == RS_OK) st = rrf_fset(m, w, "scale.y", calc_f32(1.0f));
    return st;
}

void rrv_sync_fields(const RrVictim *v)
{
    RrWork *w = v->work;
    w->cur = v->row;
    rrv_put_int(w, "routine_1", v->r1);
    rrv_put_int(w, "routine_2", v->r2);
    rrv_put_int(w, "pl_stance", v->stance);
    rrv_put_int(w, "pl_dir", v->pl_dir);
    rrv_put_int(w, "disp_dir", v->disp_dir);
    rrv_put_int(w, "hit_stop", v->hit_stop);
    rrv_put_int(w, "vital_new", v->vital);
    rrv_put_int(w, "wall_flag", v->wall_flag);
}

/* ---- Animation stepping (pl_char.c:97-137) ---- */

RrVictimAnimResult rrv_anim_next(const FdPlDatCharData *d, int64_t row, int64_t *next, bool *ended)
{
    *ended = (d->rows.v[row].end & 0x80) != 0;
    if (*ended) {
        if (!frame_data_map_get(&d->loop, row, next) || *next < 0) return RRV_ANIM_NO_LOOP;
    } else {
        *next = row + 1;
    }
    if ((uint64_t)*next >= d->rows.n) return RRV_ANIM_OUT_OF_BOUNDS;
    return RRV_ANIM_OK;
}

/* ---- Camera (src/scr.c) ---- */

void rrv_cam_x_limit(float *goal_x)
{
    if (*goal_x + 320.0f > 1280.0f) *goal_x = 1280.0f - 320.0f;
    if (-1280.0f > *goal_x - 320.0f) *goal_x = -1280.0f + 320.0f;
}

float rrv_cam_x_normal_goal(float p1, float p2, float goal)
{
    float d1 = fabsf(p1 - goal) - 200.0f, d2 = fabsf(p2 - goal) - 200.0f;
    if (d1 < 0.0f) d1 = 0.0f;
    if (d2 < 0.0f) d2 = 0.0f;
    if (fabsf(p1 - p2) > 400.0f) goal = (p1 + p2) / 2.0f;
    else if (d1 >= d2 && d1 > 0.0f) goal += p1 > goal ? d1 : -d1;
    else if (d2 > 0.0f) goal += p2 > goal ? d2 : -d2;
    return goal;
}

void rrv_cam_x_normal(float p1, float p2, float *goal_x, float *eye_x)
{
    rrv_cam_x_step(rrv_cam_x_normal_goal(p1, p2, *goal_x), 8.0f, goal_x, eye_x);
}

void rrv_cam_x_step(float goal, float spd, float *goal_x, float *eye_x)
{
    rrv_cam_x_limit(&goal);
    *goal_x = goal;
    volatile float step = (goal - *eye_x) / spd;
    *eye_x = *eye_x + step;
}

void rrv_cam_y_follow(float top, bool has_top, float *goal_y_out, float *eye_y)
{
    float rise = has_top && top > 350.0f ? top - 350.0f : 0.0f;
    float goal = rise + 95.0f;
    if (95.0f > goal) goal = 95.0f;
    if (!(900.0f > goal)) goal = 900.0f;
    if (goal_y_out) *goal_y_out = goal;
    *eye_y = *eye_y + (goal - *eye_y) / 4.0f;
}

/* ---- Wall check (src/pl_sub.c:1089-1120) ---- */

void rrv_wall_ck(float eye_x, float *x, int *wall_flag)
{
    volatile float e = eye_x - 285.0f;
    *wall_flag = 0;
    if ((int32_t)*x <= (int32_t)e) {
        *x = e;
        *wall_flag = RRV_WALL_LEFT;
    } else {
        e = eye_x + 285.0f;
        if ((int32_t)*x >= (int32_t)e) {
            *x = e;
            *wall_flag = RRV_WALL_RIGHT;
        }
    }
}

/* ---- Damage, hit-stop shake and knock-back ---- */

void rrv_hit_stop_step(RrVictim *v)
{
    v->hit_stop--;
    if (v->r1 == RRV_PL_DAMAGE) {
        /* dm_ko_shake (pl_dmg.c:2530-2541) */
        float dx = RR_VICTIM_DOT_X;
        if (!(0xCCCCCCCCu & (1u << (v->hit_stop & 31)))) dx = -RR_VICTIM_DOT_X;
        if (v->disp_dir) dx = -dx;
        v->x += dx;
    }
}

static void face_attacker(RrVictim *v, float fx)
{
    /* pl_dir_set (pl_act.c:570-579) */
    float ofs = v->pl_dir ? 14.0f * RR_VICTIM_DOT_X : -(14.0f * RR_VICTIM_DOT_X);
    if ((fx + ofs < v->x && v->pl_dir) || (fx + ofs >= v->x && !v->pl_dir)) v->pl_dir ^= 1;
    v->disp_dir = v->pl_dir;
}

void rrv_set_hit_target(RrWork *attacker, RrWork *victim)
{
    rrv_put_int(attacker, "hit_flag", -128); /* HR_HIT as a Sint8 */
    rrv_put_work(attacker, "em_w", victim);
}

void rrv_set_blow_hit(RrVictim *v, const HitData *hit, float attacker_x)
{
    v->dm_kind = (int)hit->damage_kind;
    v->dm_type = (int)hit->damage_type;
    v->dm_dir = (int)hit->vector;
    v->dm_lv = (int)hit->power;
    if (v->stance != RRV_ST_AIR) {
        if (v->y > 0.0f) v->stance = RRV_ST_AIR;
        else v->y = 0.0f;
    }
    face_attacker(v, attacker_x);
}

void rrv_dm_spd_get(const RrVictim *v, int dir, int no, float *sx, float *sy)
{
    /* pl_dmg.c:2001-2008 */
    float pw = (float)v->pow_tbl[no];
    uint16_t ang = (uint16_t)(((40 - dir) & 31) << 11);
    int c = ang;
    if (c > 0x8000) c = 0x10000 - c;
    *sx = pw * rrf_preview_nlsin((uint16_t)(0x4000 - c)) / 150.0f * RR_VICTIM_DOT_X;
    *sy = pw * rrf_preview_nlsin(ang) / 125.0f * RR_VICTIM_DOT_Y;
}

void rrv_blow_spd_init(RrVictim *v, int no)
{
    v->blow_spd = (float)v->back_tbl[no] * RR_VICTIM_DOT_X / 256.0f;
    v->blow_acc = 1.9791666f;
    if (!v->pl_dir) {
        v->blow_spd = -v->blow_spd;
        v->blow_acc = -v->blow_acc;
    }
}

void rrv_buttobi_start(RrVictim *v)
{
    v->r2 = 1;
    v->spx = v->back_x;
    v->spy = v->back_y;
    v->acx = 0.0f;
    v->acy = -1.4732143f;
    v->timer1 = 0;
}

void rrv_blow_spd_step(RrVictim *v)
{
    v->blow_spd += v->blow_acc;
    if (v->blow_acc != 0.0f && v->blow_acc * v->blow_spd > 0.0f) v->blow_spd = v->blow_acc = 0.0f;
}

void rrv_blow_move(RrVictim *v)
{
    v->x += v->spx;
    v->spx += v->acx;
    v->y += v->spy;
    v->spy += v->acy;
    if (v->spy > 32.0f * RR_VICTIM_DOT_Y) v->spy = 32.0f * RR_VICTIM_DOT_Y;
    if (v->spy < -(32.0f * RR_VICTIM_DOT_Y)) v->spy = -(32.0f * RR_VICTIM_DOT_Y);
}

int rrv_dm_hit_animation(const RrVictim *v, int low_mask, bool check_crouch)
{
    int lv = v->dm_kind & 0x70;
    if (v->stance == RRV_ST_AIR) return 10 + (lv != 0x10) + (lv != 0x10 && lv != 0x20);
    int no = 3;
    if (check_crouch && v->stance == RRV_ST_CROUCH) no = 6;
    else if (!(v->dm_kind & low_mask) && lv) no = 0;
    if (lv == 0x30) no += 2;
    else if (lv == 0x20) no += 1;
    else if (!lv) no += (v->dm_lv >= 5) + (v->dm_lv >= 12);
    return no;
}
/* ---- Capture helpers (pl_act.c, pl_dm.c) ---- */

void rrv_ef_catch_set_base(RrWork *owner, RrWork *ef, RrWork *victim, bool has_no, int64_t no)
{
    rrv_put_work(owner, "catch_pair.w", victim);
    rrv_put_work(owner, "catch_w", victim);
    rrv_put_work(ef, "catch_pair.w", victim);
    rrv_put_work(ef, "catch_w", victim);
    rrv_put_work(victim, "catch_pair.w", ef);
    rrv_put_work(victim, "catch_w", owner);
    rrv_put_int(owner, "catch_flag", 1);
    if (has_no) rrv_put_int(victim, "catch_no", no);
    rrv_put_int(victim, "routine_1", RRV_PL_CAUGHT);
    rrv_put_int(victim, "dm_flag", 0);
    rrv_put_int(victim, "catch_type", 0);
    rrv_put_int(victim, "routine_2", 0);
    rrv_put_int(victim, "routine_3", 0);
    rrv_put_int(victim, "hit_stop", 0);
    rrv_put_int(victim, "fly_flag", 0);
}

bool rrv_grip_decode(const uint8_t grips[1024], int64_t grip_raw, int64_t catcher_dir, float catcher_x, float catcher_y,
                     RrVictimGrip *out)
{
    int lo = (int)(grip_raw & 255);
    if (lo >= 128) return false;
    const uint8_t *p = grips + 8 * lo;
    int64_t gx = routine_run_wrap((uint16_t)(p[0] | (p[1] << 8)), 16, true);
    int64_t gy = routine_run_wrap((uint16_t)(p[2] | (p[3] << 8)), 16, true);
    float dx = (float)gx * RR_VICTIM_DOT_X;
    out->lo = lo;
    out->dx = dx;
    out->vx = catcher_dir ? catcher_x - dx : catcher_x + dx;
    out->vy = catcher_y + (float)gy * RR_VICTIM_DOT_Y;
    out->disp_dir = (p[5] & 1) ^ catcher_dir;
    out->char_no = p[4];
    return true;
}
