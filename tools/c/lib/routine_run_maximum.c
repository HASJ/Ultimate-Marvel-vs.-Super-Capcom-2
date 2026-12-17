/* routine_run_maximum: the connecting route of Spider-Man's Maximum Spider. See routine_run_maximum.h for the scope.
 *
 * The fighter's own routines (src/s_pl0c.c:1984-2493, src/dm00_05.c) run in the interpreter. What is native here is the
 * opponent and the engine around both players, each with its source:
 *   - the frame order: pl_list_set (src/pl_tag.c:259-291), both players, pl_push_ck, the effect lists, scr_move, the
 *     CHAIN_DM list, then hit_ck0 (src/all_move.c:15-53);
 *   - the opponent's pl_move_fight (src/pl_main.c:198-294): hit stop with dm_ko_shake (src/pl_dmg.c:2530), the idle
 *     stand, pl_dm_move -> dm_buttobi_move (src/pl_dm.c:277-346), dm_blow_move (src/pl_dmg.c:2029), pl_wall_ck
 *     (src/pl_sub.c:1089-1120);
 *   - the hit: hit_ck_side / hit_ck_work / hit_set (src/hit.c:58-180) with rr_contact_boxes, pl_hit_ck
 *     (src/hit.c:385-407), pl_damage (src/pl_dmg.c:187-361), combo_hit2 (src/combo.c:58), dm_data_set
 *     (src/pl_dmg.c:367-426), dm_buttobi_ng, dm_blow_set, dm_blow_spd_set, blow_spd_fix, blow_spd_nml, dm_spd_get
 *     (src/pl_dmg.c:997-1010, 1293-1307, 1735-1911), the damage animations (src/pl_dmg.c:1714-1757,
 *     src/pl_dm.c:1385-1407) stepped as pl_char_set / pl_char_move do (src/pl_char.c:97-137);
 *   - the end of the flash (src/hyper_ef.c:75-99);
 *   - the fighter's hit stop, pl_stage_end_ck (src/pl_sub.c:1162-1215) and the skipped wall check (src/pl_main.c:273);
 *   - the camera: scr_mode_move's fly-screen follow, scr_x_stop, scr_x_normal, scr_x_pl2, scr_y_pl2 and the other
 *     y modes the move sets (src/scr.c:842-1035, 1377-1418).
 *
 * Anything outside the connecting route is an Unknown, never a guess: a guard, a hit on a downed or recovering
 * opponent, a push between the bodies, the wall push of the attacker, a stage end, a knock-out, a pick that does not
 * aim (maximum_aim_flag 0), the opponent turning or landing before the move ends. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "engine_values.h"
#include "frame_data.h"
#include "routine_run_contact.h"
#include "routine_run_float.h"
#include "routine_run_maximum.h"
#include "routine_run_priv.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"

int rr_maximum_parity = 0;
bool rr_maximum_up_alternate = false;


/* hyper_ef.c:68-84: the stop lasts 45 frames after the frame of pl_hyper_start (timer0 44 counted down past 0). */
#define FLASH_FRAMES 45

#define DOT_X(v) ((v) * 1.6666666f)
#define DOT_Y(v) ((v) * 2.142857f)

typedef struct RrMaximum {
    RrVictim v;
    int parity;
    int recover_ng_flag, fly_screen_flag, dm_attr, dm_at_dir;
    /* the camera across (the camera up and down is m->preview_camera_eye_y) */
    float eye_x, goal_x;
    float ryu_top;
    int prev_r3; /* the fighter's routine_3 after the previous tick */
    bool moved_this_tick;
    int fighter_hs; /* the fighter's hit stop after the players moved: rrx_frame hides the field while it runs */
    RrMaximumFacts f;
} RrMaximum;

/* ---- the opponent's animation (pl_char.c:97-137 over his flat rows) ---- */

static RrStatus ryu_next(RrMaximum *g)
{
    const FdPlDatCharData *d = g->v.data;
    for (int n = 0; n < 512; n++) {
        int64_t next;
        bool ended;
        if (rrv_anim_next(d, g->v.row, &next, &ended) != RRV_ANIM_OK) {
            if (ended) return rr_unknown("Maximum Spider: the opponent's animation ends without a loop");
            return rr_unknown("Maximum Spider: the opponent's animation runs off its table");
        }
        g->v.row = (int32_t)next;
        g->v.ctr = (int)(int8_t)d->rows.v[g->v.row].ctr;
        if (g->v.ctr) return RS_OK;
    }
    return rr_unknown("Maximum Spider: the opponent's animation has rows of ctr 0 without an end");
}

static RrStatus ryu_char_set(RrMaximum *g, int grp, int no)
{
    int64_t row;
    if (!frame_data_map_get(&g->v.data->start, frame_data_ga_key(grp, no), &row) || row < 0 || (uint64_t)row >= g->v.data->rows.n)
        return rr_unknown("Maximum Spider: the opponent has no animation %d:%d", grp, no);
    g->v.row = (int)row;
    g->v.ctr = (int)(int8_t)g->v.data->rows.v[row].ctr;
    return g->v.ctr ? RS_OK : ryu_next(g);
}

static RrStatus ryu_char_move(RrMaximum *g, bool *end)
{
    *end = false;
    g->v.ctr = (int)(int8_t)(g->v.ctr - 1);
    if (g->v.ctr) return RS_OK;
    *end = (g->v.data->rows.v[g->v.row].end & 0x80) != 0;
    return ryu_next(g);
}

static RrStatus ryu_sync(RrMachine *m)
{
    RrMaximum *g = m->maximum;
    RrWork *w = g->v.work;
    rrv_sync_fields(&g->v);
    rrv_put_int(w, "fly_screen_flag", g->fly_screen_flag);
    RrStatus st = rrf_fset(m, w, "pos.x", calc_f32(g->v.x));
    if (st == RS_OK) st = rrf_fset(m, w, "pos.y", calc_f32(g->v.y));
    m->preview_camera_rival_top = g->v.y + g->ryu_top;
    return st;
}

/* ---- scenario ---- */

bool rr_maximum_scenario(const RrRunOpts *o, const FdPlDatCharData *data, const char *entry, bool neutral_input)
{
    return o->preview && o->preview_fresh_entry && o->preview_corner_whiff && !o->assist_init && !o->presses &&
           neutral_input && data && data->char_id == 0x0c && entry && !strcmp(entry, "sp_maximum") && o->has_facing &&
           (o->facing == 0 || o->facing == 1) && o->airborne == 0;
}

RrStatus rr_maximum_setup(RrMachine *m, const RrRunOpts *opts)
{
    if (!m->preview_dynamic_camera || !m->preview_wall_target || !m->preview_camera_rival_data)
        return rr_unknown("Maximum Spider's connecting route needs the camera route's opponent");
    RrMaximum *g = calc_arena_alloc(m->arena, sizeof *g);
    memset(g, 0, sizeof *g);
    g->v.work = m->preview_wall_target;
    g->v.data = m->preview_camera_rival_data;
    /* The camera route's whiff test (rr_camera_no_contact) is replaced by the real hit check of this file. */
    m->preview_camera_rival_data = NULL;
    g->parity = rr_maximum_parity & 1;
    RrStatus st = rrv_load_dm_tables(m, &g->v, 0x0c, false, "Maximum Spider");
    if (st != RS_OK) return st;
    st = rrv_check_idle_loop(&g->v, RRV_IDLE_CONST_BOX | RRV_IDLE_NO_NEG_PRM, "Maximum Spider: the");
    if (st != RS_OK) return st;
    /* Round-opening positions (pl_data_tbl.c:150-152), the camera at the middle (scr.c scr_work_init). */
    float fx = (opts->facing ? -128.0f : 128.0f) * 1.6666666f;
    g->v.x = -fx;
    g->v.y = 0.0f;
    g->v.pl_dir = g->v.disp_dir = (int)(opts->facing ^ 1);
    g->v.r1 = RRV_PL_NORM;
    g->v.stance = RRV_ST_STAND;
    g->v.vital = ENGINE_VITAL_MAX;
    g->eye_x = g->goal_x = 0.0f;
    m->preview_corner_eye_x = 0.0f;
    g->ryu_top = m->preview_camera_rival_top; /* DOT_Y(pl_size_tbl[0][0]) */
    g->f.present = true;
    g->f.parity = g->parity;
    g->f.flash_tick = g->f.fly_tick = g->f.end_tick = -1;
    m->maximum = g;
    RrWork *w = g->v.work;
    rrv_put_int(w, "chain_no", 0);
    rrv_put_int(w, "pl_no", 1);
    rrv_put_int(w, "team_no", 0);
    rrv_put_int(w, "be_flag", 1);
    st = rrf_fset(m, m->fighter, "pos.x", calc_f32(fx));
    if (st == RS_OK) st = rrf_fset(m, w, "ground_y", calc_f32(0.0f));
    if (st == RS_OK) st = rrf_fset(m, w, "scale.x", calc_f32(1.0f));
    if (st == RS_OK) st = rrf_fset(m, w, "scale.y", calc_f32(1.0f));
    if (st == RS_OK) st = ryu_sync(m);
    rrv_put_int(m->fighter, "combo_cnt", 0);
    rrv_put_int(m->fighter, "push_ng_timer", 0);
    rrv_put_int(m->fighter, "fly_screen_flag", 0);
    return st;
}

/* ---- the opponent's frame (pl_main.c:198-294) ---- */

/* pl_dm.c:1385-1407 */
static RrStatus ryu_dir_char(RrMaximum *g, int base)
{
    int dir = g->v.dm_dir & 255;
    if (dir > 16) dir = (32 - dir) & 31;
    return ryu_char_set(g, 13, (dir + 2) / 4 + base);
}

/* pl_dmg.c:2029-2052 */
static RrStatus ryu_blow_move(RrMaximum *g)
{
    if (g->dm_attr & (0x0010 | 0x1000)) return rr_unknown("Maximum Spider: a knock-back attribute the model does not hold");
    rrv_blow_spd_step(&g->v);
    if (g->v.wall_flag && !g->fly_screen_flag && !(g->v.dm_type & 0x80) && ((g->v.dm_dir + 1) & 31) > 2)
        return rr_unknown("Maximum Spider: the opponent at the wall pushes the attacker back (dm_blow_move), not modeled");
    rrv_blow_move(&g->v);
    return RS_OK;
}

/* pl_dm.c:277-346. recover_ng_flag is 1 on every hit of this move (dm_buttobi_ng), so there is no air recovery. */
static RrStatus ryu_buttobi(RrMachine *m, RrMaximum *g)
{
    RrStatus st;
    bool end;
    if (g->v.r2 == 0) rrv_buttobi_start(&g->v);
    if (g->v.r2 == 2) {
        /* dm_buttobi_down: lying after a landing. */
        if ((st = ryu_char_move(g, &end)) != RS_OK) return st;
        if (end) return rr_unknown("Maximum Spider: the opponent gets up before the move ends (tick %d)", m->tick);
        return RS_OK;
    }
    if ((st = ryu_blow_move(g)) != RS_OK) return st;
    if ((st = ryu_char_move(g, &end)) != RS_OK) return st;
    if (g->v.wall_flag && !g->v.wall_hit) g->v.wall_hit = 1; /* the wall dust and sound are cosmetic */
    if (!g->recover_ng_flag) return rr_unknown("Maximum Spider: the opponent may recover in the air, not modeled");
    if (g->v.timer0) {
        if (--g->v.timer0 == 0 && (st = ryu_dir_char(g, 16)) != RS_OK) return st;
    }
    if (!g->v.timer1) {
        if (g->v.spy >= 0.0f) return RS_OK;
        if (!g->v.timer0) {
            g->v.timer1 = 0xff;
            if ((st = ryu_dir_char(g, 21)) != RS_OK) return st;
        }
    }
    if (g->v.spy < 0.0f) {
        /* pl_land_ck (pl_act.c:1043): act_st is N_DAMAGE, so no offset. */
        if (g->v.y > 0.0f) {
            g->v.stance = RRV_ST_AIR;
            return RS_OK;
        }
        g->v.y = 0.0f;
        if (g->fly_screen_flag)
            return rr_unknown("Maximum Spider: the opponent lands from the fly-screen before the move ends (quake not modeled)");
        g->v.r2 = 2;
        g->v.stance = RRV_ST_DOWN;
        return ryu_char_set(g, 13, 26);
    }
    return RS_OK;
}

static RrStatus ryu_move(RrMachine *m)
{
    RrMaximum *g = m->maximum;
    RrStatus st = RS_OK;
    float fx;
    if (!rrv_get_float(m, m->fighter, "pos.x", &fx)) return rr_unknown("Maximum Spider: the fighter's position is unknown");
    if (g->v.hit_stop) {
        rrv_hit_stop_step(&g->v);
        /* pl_frame_jump: his idle rows have cg_prm 0 (checked at setup); a damage row is not jumped. */
    } else if (g->v.r1 == RRV_PL_NORM) {
        /* act_stand: pl_turn_ck (pl_act.c:553-564) must leave him standing. */
        float ofs = g->v.pl_dir ? DOT_X(14.0f) : -DOT_X(14.0f);
        bool keep = (g->v.x <= fx + ofs && g->v.pl_dir) || (g->v.x > fx + ofs && !g->v.pl_dir);
        if (!keep) return rr_unknown("Maximum Spider: the idle opponent turns around at tick %d, not modeled", m->tick);
        bool end;
        st = ryu_char_move(g, &end);
    } else {
        st = ryu_buttobi(m, g);
    }
    if (st != RS_OK) return st;
    rrv_wall_ck(g->eye_x, &g->v.x, &g->v.wall_flag); /* the fighter never has fly_screen_flag, so the check is never skipped */
    return ryu_sync(m);
}

/* Elapsed frames since the move's first tick decide which side pl_list_set takes first. */
static bool ryu_first(const RrMachine *m, const RrMaximum *g, int32_t tick)
{
    int64_t frames = tick - 1;
    if (m->flash_tick.kind == CV_INT && tick > m->flash_tick.u.i) frames += FLASH_FRAMES;
    return ((g->parity + frames) & 1) != 0;
}

/* pl_sub.c:1162-1215 for the fighter while the opponent flies off the screen. */
static RrStatus fighter_stage_end(RrMachine *m, RrMaximum *g)
{
    float px;
    if (!rrv_get_float(m, m->fighter, "pos.x", &px)) return rr_unknown("Maximum Spider: the fighter's position is unknown");
    float lo = g->eye_x - 285.0f, hi = g->eye_x + 285.0f;
    bool left = (int32_t)px < (int32_t)lo, right = !left && (int32_t)px > (int32_t)hi;
    if (!left && !right) {
        if (g->v.r1 == RRV_PL_NORM) g->fly_screen_flag = 0;
        return RS_OK;
    }
    if (left ? px < -1280.0f + 35.0f : px > 1280.0f - 35.0f)
        return rr_unknown("Maximum Spider: the fighter is held at the stage's end, not modeled");
    /* lever_clear: atck_ng_timer and the stick bits; the input is neutral and nothing reads the timer here. */
    float x = left ? g->eye_x - 445.0f : g->eye_x + 445.0f;
    if (left ? px <= x : px >= x) {
        /* stage_end_l / stage_end_r: the opponent is in his damage (routine_1 != 0), so the fighter is put at the
         * edge on the ground and pl_stand_ret ends the move. */
        if (g->v.r1 == RRV_PL_NORM) return rr_unknown("Maximum Spider: a stage end against an idle opponent, not modeled");
        RrStatus st = rrf_fset(m, m->fighter, "pos.x", calc_f32(x));
        if (st == RS_OK) st = rrf_fset(m, m->fighter, "pos.y", calc_f32(0.0f));
        if (st != RS_OK) return st;
        g->f.end_by_stage_end = true;
        return RS_MOVE_END;
    }
    if (g->v.r1 == RRV_PL_NORM) return rr_unknown("Maximum Spider: a stage end against an idle opponent, not modeled");
    return RS_OK;
}

RrStatus rr_maximum_before(RrMachine *m, int32_t tick)
{
    RrMaximum *g = m->maximum;
    RrStatus st;
    g->moved_this_tick = false;
    if (m->flash_tick.kind == CV_INT && tick == m->flash_tick.u.i + 1) {
        /* hyper_ef_nml_move (hyper_ef.c:84-99): the stop's last frame. */
        g->v.hit_stop = 10;
        if ((st = ryu_sync(m)) != RS_OK) return st;
        g->f.flash_tick = (int32_t)m->flash_tick.u.i;
    }
    if (ryu_first(m, g, tick)) {
        if ((st = ryu_move(m)) != RS_OK) return st;
        g->moved_this_tick = true;
    }
    if (g->fly_screen_flag) return fighter_stage_end(m, g);
    return RS_OK;
}

RrStatus rr_maximum_hit_stop(RrMachine *m, bool *stopped)
{
    int64_t hs;
    *stopped = false;
    if (!rrv_get_int(m->fighter, "hit_stop", &hs)) return rr_unknown("Maximum Spider: the fighter's hit stop is unknown");
    if (hs <= 0) return RS_OK;
    *stopped = true;
    rrv_put_int(m->fighter, "hit_stop", hs - 1);
    m->maximum->f.stop_ticks++;
    return routine_run_frame_jump(m, m->fighter);
}

bool rr_maximum_skips_wall(const RrMachine *m, bool stopped)
{
    return m->maximum && !stopped && m->maximum->fly_screen_flag;
}

/* pl_push (pl_sub.c:589-641). The model holds no push: an overlap of the two push boxes is an Unknown. */
static RrStatus push_ck(RrMachine *m, RrMaximum *g)
{
    RrWork *f = m->fighter;
    int64_t fhs, png, fst, fdir;
    float fx, fy;
    if (!rrv_get_int(f, "hit_stop", &fhs) || !rrv_get_int(f, "push_ng_timer", &png) || !rrv_get_int(f, "pl_stance", &fst) ||
        !rrv_get_int(f, "pl_dir", &fdir) || !rrv_get_float(m, f, "pos.x", &fx) || !rrv_get_float(m, f, "pos.y", &fy))
        return rr_unknown("Maximum Spider: the fighter's push state is unknown");
    if (!(fhs && g->v.hit_stop) && !png && fst >= 0 && fst <= 3) {
        if (m->data->hit_boxes.n < 256 || g->v.data->hit_boxes.n < 256)
            return rr_unknown("Maximum Spider: push boxes are missing");
        const HitBox *pb = &m->data->hit_boxes.v[252 + fst], *eb = &g->v.data->hit_boxes.v[252 + g->v.stance];
        float x0 = (float)routine_run_wrap(pb->x, 16, true) * 1.6666666f;
        if (fdir) x0 = -x0;
        x0 += fx;
        float x1 = (float)routine_run_wrap(eb->x, 16, true) * 1.6666666f;
        if (g->v.pl_dir) x1 = -x1;
        x1 += g->v.x;
        float dx = fabsf(x0 - x1);
        float sum = DOT_X((float)routine_run_wrap(pb->w, 16, true)) + DOT_X((float)routine_run_wrap(eb->w, 16, true));
        if (!(sum - dx < 0.0f)) {
            float dy = (float)routine_run_wrap(pb->y, 16, true) * 2.142857f + fy;
            dy -= DOT_Y((float)routine_run_wrap(eb->y, 16, true)) + g->v.y;
            dy = fabsf(dy);
            float hsum = (float)routine_run_wrap(pb->h, 16, true) * 2.142857f + (float)routine_run_wrap(eb->h, 16, true) * 2.142857f;
            if (!(hsum < dy)) return rr_unknown("Maximum Spider: the bodies push apart at tick %d, not modeled", m->tick);
        }
    }
    /* pl_push_ck's tail (pl_sub.c:581-584) */
    if (png && !fhs) rrv_put_int(f, "push_ng_timer", png - 1);
    return RS_OK;
}

RrStatus rr_maximum_after(RrMachine *m, int32_t tick, bool stopped)
{
    RrMaximum *g = m->maximum;
    RrStatus st;
    (void)stopped;
    bool flash = m->flash_tick.kind == CV_INT && tick == m->flash_tick.u.i;
    /* On the flash's own tick the fighter's pl_hyper_start stops the game: an opponent listed second does not move. */
    if (!g->moved_this_tick && !flash) {
        if ((st = ryu_move(m)) != RS_OK) return st;
    }
    if (!flash && (st = push_ck(m, g)) != RS_OK) return st;
    /* s_pl0c.c:2282-2314: every new dash after an edge (routine_3 2 -> 1 through `set`) must have aimed. With the
     * preview's Rnd() of 1 a pick always aims; a pick that would not is refused, not invented (ruling 1). */
    int64_t r2, r3;
    CalcVal aim;
    if (!rrv_get_int(m->fighter, "routine_2", &r2) || !rrv_get_int(m->fighter, "routine_3", &r3))
        return rr_unknown("Maximum Spider: the fighter's routine state is unknown");
    if (!stopped && r2 == 1 && g->prev_r3 == 2 && r3 == 1 &&
        (!calc_map_get(m->fighter->local, calc_sym("maximum_aim_flag"), &aim) || !routine_run_val_eq(aim, calc_int(1))))
        return rr_unknown("Maximum Spider: a dash left its edge with maximum_aim_flag 0 (tick %d), not modeled", tick);
    g->prev_r3 = r2 == 1 ? (int)r3 : -1;
    int64_t fhs_now;
    g->fighter_hs = rrv_get_int(m->fighter, "hit_stop", &fhs_now) ? (int)fhs_now : 0;
    return RS_OK;
}

/* ---- the camera (src/scr.c) ---- */

static void cam_y(RrMachine *m, float rise_src, bool has)
{
    rrv_cam_y_follow(rise_src, has, NULL, &m->preview_camera_eye_y);
}

RrStatus rr_maximum_camera(RrMachine *m, bool flash)
{
    RrMaximum *g = m->maximum;
    float fx, fy;
    int64_t fhs = g->fighter_hs;
    if (!rrv_get_float(m, m->fighter, "pos.x", &fx) || !rrv_get_float(m, m->fighter, "pos.y", &fy))
        return rr_unknown("Maximum Spider: the camera needs the fighter's position");
    float h1 = fy + m->preview_camera_self_top, h2 = g->v.y + g->ryu_top;
    unsigned mode = flash ? m->preview_camera_stop_y_mode : m->preview_camera_y_mode;
    /* The move only ever sets (1, 3 or 4) (s_pl0c.c:2032, 2158) and clears to (0, 0) (2221, 2327). */
    bool x_stop = flash || mode != 0;
    if (!flash && g->fly_screen_flag && (fhs != g->v.hit_stop || (!fhs && !g->v.hit_stop))) {
        /* scr_mode_move's fly-screen branch: scr_x_pl2(2), scr_y_pl2(4). */
        g->goal_x = g->v.x;
        rrv_cam_x_limit(&g->goal_x);
        g->eye_x += (g->goal_x - g->eye_x) / 2.0f;
        cam_y(m, h2, true);
    } else {
        if (x_stop) rrv_cam_x_limit(&g->goal_x);
        else {
            rrv_cam_x_normal(fx, g->v.x, &g->goal_x, &g->eye_x);
        }
        switch (mode) {
            case 0: cam_y(m, fmaxf(h1, h2), true); break;
            case 3: cam_y(m, h1, true); break;
            case 4: cam_y(m, h2, true); break;
            case 7: cam_y(m, 0.0f, false); break;
            default: return rr_unknown("Maximum Spider: unknown vertical camera mode %u", mode);
        }
    }
    m->preview_corner_eye_x = g->eye_x;
    return RS_OK;
}

/* ---- the hit (src/hit.c, src/pl_dmg.c) ---- */

static RrStatus ryu_damage(RrMachine *m, RrMaximum *g, const HitData *hd, int64_t atck_no)
{
    RrWork *f = m->fighter;
    int64_t attr, fdir, combo, sjump;
    float fx, fsx, fsy;
    RrStatus st;
    if (!rrv_get_int(f, "atck_attr", &attr) || !rrv_get_int(f, "pl_dir", &fdir) || !rrv_get_int(f, "combo_cnt", &combo) ||
        !rrv_get_float(m, f, "pos.x", &fx) || !rrv_get_float(m, f, "spd.x", &fsx) || !rrv_get_float(m, f, "spd.y", &fsy))
        return rr_unknown("Maximum Spider: the attacker's state at the hit is unknown");
    if (!rrv_get_int(f, "sjump_flag", &sjump)) sjump = 0; /* cleared on the ground entry, s_pl0c.c:2041 */
    if (attr & ~0x0020) return rr_unknown("Maximum Spider: attack attribute %llx is not modeled", (long long)attr);
    if (atck_no & 0x80) return rr_unknown("Maximum Spider: an attack that knocks along its own direction");
    if ((hd->damage_type & 0x1f) != 2) return rr_unknown("Maximum Spider: hit data %d is not a knock-away", (int)atck_no);
    if (hd->piyo || hd->catch_ng_time) return rr_unknown("Maximum Spider: hit data %d stuns or guards from throws", (int)atck_no);
    if (!(hd->hit_flag & 0x04)) return rr_unknown("Maximum Spider: hit data %d weighs the players", (int)atck_no);
    if (hd->hit_flag & 0x10) return rr_unknown("Maximum Spider: hit data %d is not counted in the combo", (int)atck_no);
    if (g->v.stance == RRV_ST_DOWN) return rr_unknown("Maximum Spider: a hit on the downed opponent, not modeled");
    if (hd->damage < 0 || g->v.vital - hd->damage <= 0) return rr_unknown("Maximum Spider: the hits would knock the opponent out");
    /* pl_hit_ck (hit.c:398-403) */
    g->dm_at_dir = (int)fdir;
    /* pl_damage: the neutral dummy does not guard (no back input, Sys->dummy_guard 0). */
    g->v.hit_stop = (int)hd->hit_stop;
    rrv_put_int(f, "hit_stop", hd->hit_stop);
    rrv_put_int(f, "combo_cnt", combo + 1 > 999 ? 999 : combo + 1); /* combo_hit2 */
    /* dm_data_set */
    g->v.vital -= (int)hd->damage;
    rrv_set_blow_hit(&g->v, hd, fx);
    /* dm_tbl[stance][2] is dm_buttobi_ng for the standing, crouching and airborne rows. */
    g->recover_ng_flag = 1;
    if (hd->damage_type & 0x20) {
        /* FLY_SCREEN: the attacker has no fly_screen_flag of his own; dm_fly_screen_clr keeps it for a point fighter
         * with idle partners and no team hyper (ruling 3). */
        g->fly_screen_flag = 1;
        if (g->f.fly_tick < 0) g->f.fly_tick = m->tick;
    }
    /* dm_blow_set -> dm_blow_spd_set */
    int no = g->v.dm_lv;
    if (no < 0 || no > 15) return rr_unknown("Maximum Spider: knock-back level %d is outside the tables", no);
    g->dm_attr = (int)attr;
    rrv_blow_spd_init(&g->v, no);
    float sx, sy;
    rrv_dm_spd_get(&g->v, g->v.dm_dir, no, &sx, &sy);
    if (hd->damage_type & 0x40) {
        /* blow_spd_fix */
        if (g->dm_at_dir) sx = -sx;
        g->v.back_x = sx;
        g->v.back_y = sy;
    } else {
        /* blow_spd_nml: the attacker is not caught or damaged. */
        if (g->dm_attr & 0x0020) {
            if (!g->v.pl_dir) sx = -sx;
        } else if (g->dm_at_dir) sx = -sx;
        if (sx != 0.0f) {
            if ((sx < 0.0f && fsx < 1.6666666f) || (sx > 0.0f && fsx > -1.6666666f)) sx += fsx;
            float max = sx > 0.0f ? DOT_X(19.0f) : -DOT_X(19.0f);
            if (sx > 0.0f) {
                if (sx > max) sx = max;
            } else if (sx < max) sx = max;
        }
        g->v.back_x = sx;
        g->v.back_y = sjump ? sy + fsy / 2.0f : sy + fsy;
    }
    g->v.acx = 0.0f;
    g->v.acy = -DOT_Y(0.375f);
    int pose = rrv_dm_hit_animation(&g->v, 0x80, true);
    if ((st = ryu_char_set(g, 13, pose)) != RS_OK) return st;
    g->v.timer0 = g->v.stance == RRV_ST_AIR ? 10 : 2;
    g->v.stance = RRV_ST_AIR;
    g->v.r1 = RRV_PL_DAMAGE;
    g->v.r2 = 0;
    g->v.wall_hit = 0;
    if (g->f.hit_n < RR_MAXIMUM_HITS) {
        g->f.hit_tick[g->f.hit_n] = m->tick;
        g->f.hit_atck[g->f.hit_n] = (int32_t)atck_no;
        g->f.hit_stop[g->f.hit_n] = (int32_t)hd->hit_stop;
    }
    g->f.hit_n++;
    g->f.vital = g->v.vital;
    return ryu_sync(m);
}

RrStatus rr_maximum_hits(RrMachine *m, bool flash)
{
    RrMaximum *g = m->maximum;
    RrWork *f = m->fighter;
    RrStatus st = RS_OK;
    if (!flash) {
        int64_t hf, atck_no;
        if (!rrv_get_int(f, "hit_flag", &hf)) return rr_unknown("Maximum Spider: the fighter's hit_flag is unknown");
        if (f->cur < 0 || (uint64_t)f->cur >= m->data->rows.n) return rr_unknown("Maximum Spider: the fighter's row is unknown");
        const CGFrame *r = &m->data->rows.v[f->cur];
        /* hit_ck_side: an attacker that has not hit yet, against a victim whose dm_flag is set (it always is here:
         * no hit of this move has a catch_ng_time and he is never caught). */
        if (!hf && (r->atck & 0x80) && r->box >= 0 && (uint64_t)r->box < m->data->frame_boxes.n) {
            RrContact c;
            int64_t vbox = g->v.data->rows.v[g->v.row].box;
            st = rr_contact_boxes(m, f, g->v.work, m->data, r->box, g->v.data, vbox, &c);
            if (st != RS_OK) return st;
            if (c.body_kind) {
                if (!rrv_get_int(f, "atck_no", &atck_no)) return rr_unknown("Maximum Spider: the attack number is unknown");
                const HitData *hd = frame_data_hit(m->data, atck_no & 0x7f);
                if (!hd) return rr_unknown("Maximum Spider: attack %d has no hit data", (int)(atck_no & 0x7f));
                /* hit_set */
                rrv_set_hit_target(f, g->v.work);
                st = ryu_damage(m, g, hd, atck_no);
                if (st != RS_OK) return st;
            }
        }
    }
    /* the per-tick track, for the tests against the game's own frames */
    if (m->tick >= 1 && m->tick <= RR_MAXIMUM_TRACK) {
        int i = m->tick - 1;
        float fx = 0.0f, fy = 0.0f;
        rrv_get_float(m, f, "pos.x", &fx);
        rrv_get_float(m, f, "pos.y", &fy);
        g->f.fx[i] = fx;
        g->f.fy[i] = fy;
        g->f.rx[i] = g->v.x;
        g->f.ry[i] = g->v.y;
        g->f.eye_x[i] = g->eye_x;
        g->f.eye_y[i] = m->preview_camera_eye_y;
        g->f.rrow[i] = g->v.row;
        if (g->f.track_n < m->tick) g->f.track_n = m->tick;
    }
    return st;
}

RrStatus rr_maximum_finish(RrMachine *m, int32_t end)
{
    RrMaximum *g = m->maximum;
    CalcVal v;
    g->f.end_tick = end;
    if (g->f.hit_n < 1 || g->f.hit_n > RR_MAXIMUM_HITS)
        return rr_unknown("Maximum Spider: the neutral dashes never struck the opponent (%d hits)", g->f.hit_n);
    if (g->f.hit_atck[g->f.hit_n - 1] != 93 || g->f.fly_tick < 0 || !g->fly_screen_flag)
        return rr_unknown("Maximum Spider: the route ended without the last hit (93) sending the opponent off the screen");
    if (!calc_map_get(m->fighter->local, calc_sym("maximum_hit_flag"), &v) || !routine_run_val_eq(v, calc_int(1)))
        return rr_unknown("Maximum Spider: maximum_hit_flag was not set by the connecting route");
    if (g->v.r1 != RRV_PL_DAMAGE || g->v.vital <= 0) return rr_unknown("Maximum Spider: the opponent's final state is not the fly-away");
    if (g->f.end_by_stage_end) {
        /* pl_stand_ret (pl_act.c:47) leaves act N_SUPER for the stand, so the CHAIN_DM pass of the same frame takes
         * dm00_05_main's Push_work branch (dm00_05.c:25, 52). Run that real routine once. */
        const RrxFile *file = routine_run_effects_file("dm00_05");
        CalcSym stem = calc_sym("dm00_05");
        if (!file || !m->fx) return rr_unknown("Maximum Spider: the edge work's source is unavailable");
        rrv_put_int(m->fighter, "act_st", 0);
        for (RrWork *w = m->fx->top[RRX_W_DM], *next; w; w = next) {
            next = w->fx->behind;
            if (w->fx->stem != stem) continue;
            CalcVal arg = routine_run_val_work(w), dummy;
            RrStatus st = rrx_in_file_call(m, m->fx, file, w, calc_sym("dm00_05_main"), &arg, 1, &dummy);
            if (st != RS_OK) return st;
        }
    }
    return RS_OK;
}

void rr_maximum_result(const RrMachine *m, RrMaximumFacts *out)
{
    if (m->maximum) *out = m->maximum->f;
}
