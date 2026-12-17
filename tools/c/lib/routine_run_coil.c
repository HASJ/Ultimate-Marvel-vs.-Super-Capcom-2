/* routine_run_coil: see routine_run_coil.h. */
#include "routine_run_coil.h"
#include "routine_run_coil_jump.h"
#include "routine_run_priv.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_contact.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"
#include "code_timing.h"
#include "char_props.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* pl_def.h, pl_work.h, pl_data.h, key.h */
enum {
    N_CAUGHT = 31, N_DAMAGE = 32,
    HR_HIT = 0x80, HR_GUARD = 0x01, HR_ARMOR = 0x10, HIT_OWNER = 0x01, HIT_PL = 0x80,
    A_SPECIAL = 0x10, A_HYPER = 0x20, NO_SCALE = 0x08, NO_COMBO = 0x10, NO_KO = 0x20,
    DM_NO_MASK = 0x1f, CATCH_NG_MASK = 0x3f,
    KEY_LEVER = 0x3c00, KEY_BUTTON = 0x03f0, KEY_ATCK = 0x0360
};

struct RrCoil {
    RrCoilScenario sc;
    RrVictim v;
    RrWork *head;
    bool assist, air;
    bool contact, captured, released;
    int64_t gauge[2], level[2];      /* 0 Omega, 1 Ryu: *pl_w->gauge, *pl_w->gauge_level */
    int64_t omega_renda_lo, omega_renda_hi, omega_renda_max_lo, omega_renda_max_hi;
    int64_t victim_renda_lo;         /* hold_renda_set: at least 1 (pl_sub.c:1271) */
    float partner_x;                 /* the assist: the point partner, standing at the round-opening X */
    float eye, goal;                 /* scr_work.eye[0].x and eye_goal.x as the last scr_move left them */
    int x_mode;                      /* scr_work.x_mode */
    bool cam_ok;                     /* the camera is tracked (until the release) */
    int32_t turn_tick;               /* the tick coil_turn put the kept stick in pl_sw_new */
    int64_t turn_lever;
    const struct CoilDat *dat;       /* SHL30_01_LOCAL_W::dat */
    int32_t hold_start;              /* Omega's first coil_hold tick (s_pl30.c:1259), after the hit stop */
    bool drain_read;                 /* drain_src/drain_use were read */
    int64_t drain_src[4], drain_use[4]; /* shl30_01_dm amounts: interpreted source, previewed source */
    bool jumps;                      /* the scenario's Ryu performs his vertical jump (sc.victim_jump == 1) */
    RrCoilJump vj;                   /* Ryu's vertical jump frames while free (routine_run_coil_jump.c) */
    RrCoilTrace tr;
};

RrCoilScenario rr_coil_scenario_default(void)
{
    RrCoilScenario s;
    memset(&s, 0, sizeof s);
    s.punch_at = s.kick_at = s.throw_at = s.chain_at = -1;
    s.omega_vital = s.omega_red = 200;
    s.victim_vital = s.victim_red = 200;
    return s;
}

static void coil_log(RrMachine *m, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    char name[32];
    snprintf(name, sizeof name, "coil@%d", m->tick);
    code_timing_log(name, buf);
}

static RrWork *get_work(RrWork *w, const char *name)
{
    CalcSym s = calc_sym(name);
    if (calc_set_has(w->poisoned, s)) return NULL;
    CalcVal x = routine_run_work_get(w, s);
    return x.kind == CV_WORK ? x.u.work : NULL;
}

static bool is_head(const RrWork *w) { return w && w->fx && !strcmp(w->fx->stem, "shl30_01"); }

/* The tracked camera: scr_move runs after the players and the effects of a
   frame (all_move.c), so a routine reads the eye the frame before left.
   X mode 0 is scr_x_normal (scr.c:842-866) with scr_eye_x_set(0, 8); mode 5
   is scr_x_catch (scr.c:939-943) with scr_x_pl1/scr_x_pl2 at 16. Omega is
   side 0's point (scr_pl1w) and Ryu side 1's. scr_x_limit's stage edges
   are the Hyper Grav model's (routine_run_grav.c grav_camera_step). After
   the release Ryu's X is no longer held and neither is the camera. */
static RrStatus camera_step(RrMachine *m, struct RrCoil *c)
{
    if (!c->cam_ok) return RS_OK;
    if (c->released) { c->cam_ok = false; return RS_OK; }
    CalcVal fx = rrf_fget(m, m->fighter, "pos.x"), ex = rrf_fget(m, c->v.work, "pos.x");
    if (fx.kind != CV_F32 || ex.kind != CV_F32)
        return rr_unknown("coil capture: %s X is unknown to the camera at %d", fx.kind != CV_F32 ? "Omega's" : "Ryu's", m->tick);
    /* The assist: side 0's point (scr_pl1w) is the partner, taken to stand
       at the round-opening X the row gives Omega. */
    float p1 = c->assist ? c->partner_x : fx.u.f, p2 = ex.u.f, goal = c->goal, spd;
    if (c->x_mode == 0) {
        goal = rrv_cam_x_normal_goal(p1, p2, goal);
        spd = 8.0f;
    } else if (c->x_mode == 5) {
        int64_t or1, vr1;
        if (!rrv_get_int_dflt(m->fighter, "routine_1", &or1) || !rrv_get_int_dflt(c->v.work, "routine_1", &vr1))
            return rr_unknown("coil camera: a fighter's routine is unknown");
        goal = or1 == RRV_PL_CATCH || vr1 == RRV_PL_CAUGHT ? p1 : p2;
        spd = 16.0f;
    } else return rr_unknown("coil camera X mode %d is not modeled", c->x_mode);
    rrv_cam_x_step(goal, spd, &c->goal, &c->eye);
    return RS_OK;
}

/* pl_wall_ck (pl_sub.c:1089-1120) on Omega or the held Ryu, against the
   tracked eye. */
static RrStatus coil_wall_ck(RrMachine *m, struct RrCoil *c, RrWork *w)
{
    int64_t ng, wide, fly, r1;
    if (!rrv_get_int_zero(w, "wall_ng_timer", &ng) || !rrv_get_int_zero(w, "wall_wide_timer", &wide) || !rrv_get_int_zero(w, "fly_flag", &fly) ||
        !rrv_get_int_zero(w, "routine_1", &r1))
        return rr_unknown("coil wall check state unknown");
    if (ng || wide) return RS_OK;
    if (fly && !(w == c->v.work && r1 == RRV_PL_CAUGHT)) return rr_unknown("coil wall check of a flying work");
    if (!c->cam_ok) return rr_unknown("coil wall check without a tracked camera");
    CalcVal xv = rrf_fget(m, w, "pos.x");
    if (xv.kind != CV_F32) return rr_unknown("coil wall check X unknown");
    int flag;
    float x = xv.u.f;
    rrv_wall_ck(c->eye, &x, &flag);
    if (flag) {
        RrStatus st = rrf_fset(m, w, "pos.x", calc_f32(x));
        if (st != RS_OK) return st;
    }
    rrv_put_int(w, "wall_flag", flag);
    return RS_OK;
}

/* Omega's own pl_wall_ck at the end of pl_move_fight (pl_main.c:275),
   after his routine or his hit stop and before the effects. */
RrStatus rr_coil_after_main(RrMachine *m)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || !c->cam_ok || c->released) return RS_OK;
    return coil_wall_ck(m, c, m->fighter);
}

RrStatus rr_coil_setup(RrMachine *m, const RrRunOpts *opts, const char *entry)
{
    if (!opts->preview_coil) return RS_OK;
    if (!m->preview || m->data->char_id != 0x30 || strcmp(entry, "pl30_sp_atck"))
        return rr_unknown("coil capture scenario outside Omega Red's coil");
    const RrCoilScenario *sc = opts->preview_coil;
    if (!sc->grips) return rr_unknown("coil capture needs Omega Red's DAT grip table");
    if (sc->omega_vital <= 0 || sc->omega_vital > 200 || sc->omega_red < sc->omega_vital || sc->omega_red > 200 ||
        sc->victim_vital <= 0 || sc->victim_vital > 200 || sc->victim_red < sc->victim_vital || sc->victim_red > 200 ||
        sc->omega_gauge < 0 || sc->omega_gauge > 144 || sc->victim_gauge < 0 || sc->victim_gauge > 144 ||
        sc->omega_level < 0 || sc->omega_level > 5 || sc->victim_level < 0 || sc->victim_level > 5)
        return rr_unknown("coil capture scenario values outside a fight's range");
    struct RrCoil *c = calc_arena_alloc(m->arena, sizeof *c);
    memset(c, 0, sizeof *c);
    c->sc = *sc;
    c->assist = opts->assist_init != NULL;
    c->air = opts->airborne == 1;
    c->tr.contact_tick = c->tr.capture_tick = c->tr.drain_tick = c->tr.throw_tick = c->tr.release_tick = -1;
    c->hold_start = -1;
    c->gauge[0] = sc->omega_gauge; c->level[0] = sc->omega_level;
    c->gauge[1] = sc->victim_gauge; c->level[1] = sc->victim_level;
    m->preview_coil = c;
    /* calc_root() has Ryu; the staged source mirror can hold only Omega's files. */
    RrStatus load = rrv_load_ryu(m, &c->v, "coil capture requires Ryu collision data");
    if (load != RS_OK) return load;
    RrVictimIdleResult idle = rrv_idle_bounds(&c->v, RRV_IDLE_LOOP_BACK);
    if (idle == RRV_IDLE_MISSING) return rr_unknown("coil capture rival has no standing animation");
    if (idle != RRV_IDLE_OK) return rr_unknown("coil capture rival idle loop not bounded");
    /* Round init gives every fighter scale 1.0 and pl_scale = scale
       (pl_sub.c:386-388,402); the head copies Omega's scale
       (shl30_01.c:417-422). */
    static const char *const sc_f[] = {"scale.x", "scale.y", "scale.z", "pl_scale.x", "pl_scale.y", "pl_scale.z"};
    for (size_t i = 0; i < sizeof sc_f / sizeof *sc_f; i++) {
        CalcVal cur = rrf_fget(m, m->fighter, sc_f[i]);
        if (cur.kind == CV_F32 && cur.u.f != 1.0f) return rr_unknown("coil capture: Omega scale is not the round's 1.0");
        RrStatus s2 = rrf_fset(m, m->fighter, sc_f[i], calc_f32(1.0f));
        if (s2 != RS_OK) return s2;
    }
    RrWork *f = m->fighter;
    /* The scenario's fight state (pl_work_init in src/pl_sub.c clears hit_flag; a fresh
       work is zeroed, so catch_flag and hit_box_no start at 0). */
    rrv_put_int(f, "vital_new", sc->omega_vital); rrv_put_int(f, "vital_red", sc->omega_red);
    int64_t v;
    if (!rrv_get_int_zero(f, "catch_flag", &v) || v) return rr_unknown("coil capture: Omega already holds a catch flag");
    if (!rrv_get_int_zero(f, "hit_flag", &v) || v) return rr_unknown("coil capture: Omega starts with a hit flag");
    if (!rrv_get_int_zero(f, "hit_box_no", &v) || v) return rr_unknown("coil capture: Omega starts struck");
    rrv_put_int(f, "catch_flag", 0); rrv_put_int(f, "hit_flag", 0); rrv_put_int(f, "hit_box_no", 0);
    /* The first partner of the team (pl_team.c change_delay), as the other
       assist rows that read team_no run (routine_run_machine.c). */
    if (c->assist) rrv_put_int(f, "team_no", 1);
    RrWork *e = routine_run_work_new(m->arena, calc_sym("coil_target"), NULL);
    VEC_PUSH(&m->works, e);
    c->v.work = e;
    e->cur = c->v.row;
    CalcVal fx = rrf_fget(m, m->fighter, "pos.x");
    if (c->air) {
        /* The jump start leaves X at 0. The air Coil jumps from Omega's
           round-opening X (pl_data_tbl.c:150-152), as the ground rows stand. */
        if (fx.kind != CV_F32 || fx.u.f != 0.0f) return rr_unknown("air coil capture: the jump start moved Omega");
        fx = calc_f32((opts->facing ? -128.0f : 128.0f) * 1.6666666f);
        RrStatus xs = rrf_fset(m, m->fighter, "pos.x", fx);
        if (xs != RS_OK) return xs;
    }
    if (fx.kind != CV_F32) return rr_unknown("coil capture needs Omega's round-opening X");
    /* Ryu stands at the other round-opening X, or at an explicit distance
       in front of Omega; either must be clear of the screen walls. */
    float ex = -fx.u.f;
    if (sc->victim_dx < 0 || sc->victim_dx > 400)
        return rr_unknown("coil capture: Ryu's distance is outside the scenario");
    /* Standing Ryu (victim_jump == 0) or Ryu's vertical jump from the
       round-opening X (victim_jump == 1, routine_run_coil_jump.c). */
    if (sc->victim_jump < 0 || sc->victim_jump > 1)
        return rr_unknown("coil capture: Ryu's jump kind is outside the scenario");
    if (!sc->victim_jump && sc->victim_jump_at)
        return rr_unknown("coil capture: Ryu's jump start tick requires a jump");
    if (sc->victim_jump && (sc->victim_jump_at < 0 || sc->victim_jump_at > 600))
        return rr_unknown("coil capture: Ryu's jump start tick is outside the scenario");
    if (sc->victim_jump && sc->victim_dx)
        return rr_unknown("coil capture: a jumping Ryu starts at the round-opening X");
    c->jumps = sc->victim_jump == 1;
    if (c->jumps) {
        const char *why = NULL;
        if (!rr_coil_jump_init(&c->vj, c->v.data, calc_root(), &why))
            return rr_unknown("coil capture: %s", why);
    }
    if (sc->victim_dx) ex = fx.u.f + (opts->facing ? 1.0f : -1.0f) * (float)sc->victim_dx * 1.6666666f;
    c->eye = c->goal = 0.0f;   /* the round opens with the eye between the two (scr.c scr_x_normal's fixed point) */
    c->cam_ok = true;
    c->partner_x = fx.u.f;
    c->turn_tick = -1;
    c->tr.slam_tick = -1;
    if ((int32_t)fabsf(ex) >= 285) return rr_unknown("coil capture: Ryu would stand at a screen wall");
    /* Ryu, the point fighter of the other side, standing in neutral
       with no input: a human in a VS fight, no CPU, no assist. */
    rrv_put_int(e, "disp_dir", opts->facing ^ 1); rrv_put_int(e, "pl_dir", opts->facing ^ 1);
    static const char *const zero[] = {
        "chain_no", "pl_type", "routine_1", "routine_2", "routine_3", "act_st", "pl_stance", "team_no", "team_type",
        "hit_box_no", "hit_stop", "catch_ng_timer", "catch_type", "catch_cnt", "catch_dm_cnt", "renda_cnt",
        "ko_flag", "fly_flag", "armor_flag", "speed_up_flag", "combo_dm_cnt", "dm_hit_cnt", "cpu_flag",
        "change_req", "wall_flag", "catch_flag", "hit_flag"};
    for (size_t i = 0; i < sizeof zero / sizeof *zero; i++) rrv_put_int(e, zero[i], 0);
    rrv_put_int(e, "dm_flag", 0x80);   /* pl_main.c: -128 at the end of a free player's tick */
    rrv_put_int(e, "stun_cnt", 80);    /* round init, pl_sub.c:382 */
    rrv_put_int(e, "auto_guard_timer", 0); rrv_put_int(e, "stun_ng_flag", 0); rrv_put_int(e, "down_lift_flag", 0);
    rrv_put_int(e, "vital_new", sc->victim_vital); rrv_put_int(e, "vital_red", sc->victim_red);
    rrv_put_int(e, "combo_damage", sc->victim_vital);
    RrStatus st = rrv_place_work(m, e, ex);
    coil_log(m, "setup omega x=%g ryu x=%g rows %zu..%zu", fx.u.f, ex, c->v.idle_first, c->v.idle_last);
    return st;
}

/* ---- the drain amounts (char_props "coil:*") ---- */

/* shl30_01_dm (shl30_01.c:1453-1463) in the order char_props reads it:
   vital_add(pl_w, +a), hold_damage(catch_w, -b), pl_gauge_add(pl_w, +c),
   pl_gauge_add(catch_w, -d). */
static const char *const coil_drain_ids[4] = {"coil:health_gain", "coil:health_loss", "coil:meter_gain", "coil:meter_loss"};

static bool read_drain(const char *root, int64_t out[4])
{
    CharProps cp;
    SrcPatchErr err;
    memset(&cp, 0, sizeof cp);
    memset(&err, 0, sizeof err);
    bool ok = char_props_read_character(root, 0x30, &cp, &err);
    for (int i = 0; ok && i < 4; i++) {
        const CharConstant *k = char_props_constant(&cp, coil_drain_ids[i]);
        if (!k) ok = false;
        else out[i] = (int64_t)k->value;
    }
    if (ok) char_props_free(&cp);
    src_patch_err_free(&err);
    return ok;
}

/* The interpreter runs the shl30_01.c that routine_run_shot_file_root gives (the editor's staged mirror when it holds
   the file, else calc_root's); the preview's source root may hold edited amounts. The call must be the one char_props
   maps (same slot, same interpreted amount); the previewed amount then replaces it, as the staged build would run it. */
static RrStatus drain_amount(RrMachine *m, struct RrCoil *c, const char *name, int side, int64_t *no)
{
    if (!c->drain_read) {
        const char *key;
        const char *run_root = routine_run_shot_file_root("shl30_01", &key);
        if (!read_drain(run_root, c->drain_src) || !read_drain(m->preview_source_root, c->drain_use))
            return rr_unknown("coil drain amounts are not the editor's drain routine");
        c->drain_read = true;
    }
    int slot = !strcmp(name, "vital_add") && side == 0     ? 0
             : !strcmp(name, "hold_damage") && side == 1   ? 1
             : !strcmp(name, "pl_gauge_add") && side == 0  ? 2
             : !strcmp(name, "pl_gauge_add") && side == 1  ? 3 : -1;
    if (slot < 0) return rr_unknown("coil drain %s on an unexpected side", name);
    int64_t sign = slot & 1 ? -1 : 1;
    if (*no != sign * c->drain_src[slot]) return rr_unknown("coil drain %s does not match char_props %s", name, coil_drain_ids[slot]);
    *no = sign * c->drain_use[slot];
    return RS_OK;
}

/* ---- gauges and vitality (pl_dmg.c) ---- */

/* gauge_add, pl_dmg.c:746-784 (TARGET_DC: gauge_double). side 0 Omega, 1 Ryu. */
static RrStatus gauge_add(struct RrCoil *c, RrWork *w, int side, int64_t no)
{
    int64_t r1, tt, hb;
    if (!rrv_get_int_dflt(w, "routine_1", &r1) || !rrv_get_int_dflt(w, "team_type", &tt) || !rrv_get_int_dflt(w, "hit_box_no", &hb))
        return rr_unknown("coil gauge needs its fighter's state");
    if (!r1 && tt == 3 && !hb) return RS_OK;
    if (c->sc.double_gauge) no *= 2;
    if (!no) return RS_OK;
    int64_t g;
    if (no > 0) {
        if (tt == 3) return RS_OK;
        if (c->level[side] >= 5) { c->gauge[side] = 0; return RS_OK; }
        g = c->gauge[side] + no;
        if (g > 144) {
            g -= 144;
            if (++c->level[side] >= 5) { c->level[side] = 5; g = 0; }
        }
    } else {
        g = c->gauge[side] + no;
        if (g < 0) {
            if (c->level[side]) {
                g += 144;
                if (--c->level[side] < 0) { c->level[side] = 0; g = 0; }
            } else g = 0;
        }
    }
    c->gauge[side] = (int16_t)g;
    return RS_OK;
}

/* pl_gauge_add, pl_dmg.c:737-743 */
static RrStatus pl_gauge_add(struct RrCoil *c, RrWork *w, int side, int64_t no)
{
    int64_t sp, r1;
    if (!rrv_get_int_dflt(w, "speed_up_flag", &sp) && !rrv_get_int_zero(w, "speed_up_flag", &sp)) return rr_unknown("coil gauge: unknown speed-up");
    if (!rrv_get_int_dflt(w, "routine_1", &r1)) return rr_unknown("coil gauge: unknown routine");
    if (sp && r1 <= RRV_PL_CATCH) return rr_unknown("coil gauge under a speed-up is not modeled");
    return gauge_add(c, w, side, no);
}

/* dm_red_set, pl_dmg.c:2182-2213: TARGET_DC, no shared vital, red rule 0. */
static RrStatus red_set(RrWork *w, int64_t dmg)
{
    int64_t team, red;
    if (!dmg) return RS_OK;
    if (!rrv_get_int_dflt(w, "team_no", &team) || !rrv_get_int_dflt(w, "vital_red", &red)) return rr_unknown("coil damage: unknown red vitality");
    if (team) return RS_OK;
    float r = (float)dmg * 3 / 4.0f;
    if (r < 1.0f) r = 1.0f;
    int64_t no = (int16_t)r;
    if ((red -= no) < 0) red = 0;
    rrv_put_int(w, "vital_red", red); rrv_put_int(w, "vital_red_dm", no);
    return RS_OK;
}

/* dm_vital_disp, pl_dmg.c:2512-2525 (TARGET_DC) */
static RrStatus vital_disp(struct RrCoil *c, RrWork *w, int64_t dmg)
{
    int64_t combo, vital;
    if (dmg) {
        if (!rrv_get_int_dflt(w, "combo_damage", &combo) || !rrv_get_int_dflt(w, "vital_new", &vital))
            return rr_unknown("coil damage: unknown damage display");
        rrv_put_int(w, "vital_dm", combo - vital); rrv_put_int(w, "combo_damage", vital);
    }
    if (c->sc.no_ko && w == c->v.work) rrv_put_int(w, "vital_fill_cnt", 50);
    return RS_OK;
}

/* vital_add / vital_sub, pl_dmg.c:2218-2233,2261-2277 */
static RrStatus vital_add(struct RrCoil *c, RrWork *w, int64_t no)
{
    int64_t vital, red;
    if (!rrv_get_int_dflt(w, "vital_new", &vital) || !rrv_get_int_dflt(w, "vital_red", &red)) return rr_unknown("coil vitality is unknown");
    if (!vital || !no) return RS_OK;
    if (no < 0) {
        int64_t dmg = -no;
        RrStatus st = red_set(w, dmg);
        if (st != RS_OK) return st;
        if (!rrv_get_int_dflt(w, "vital_red", &red)) return rr_unknown("coil vitality is unknown");
        if ((vital -= dmg) < 0) {
            vital = 0;
            if (w == c->v.work && c->sc.no_ko) { vital = 1; if (red <= 0) red = 1; }
        }
        rrv_put_int(w, "vital_new", vital); rrv_put_int(w, "vital_red", red);
        return RS_OK;
    }
    if ((vital += no) > 200) vital = 200;
    if (vital > red) vital = red;
    rrv_put_int(w, "vital_new", vital);
    return RS_OK;
}

/* hold_damage, pl_dmg.c:2297-2323 */
static RrStatus hold_damage(struct RrCoil *c, RrWork *w, int64_t no)
{
    int64_t vital, red, ko;
    if (!rrv_get_int_dflt(w, "vital_new", &vital)) return rr_unknown("coil vitality is unknown");
    if (!vital) return RS_OK;
    RrStatus st = vital_add(c, w, no);
    if (st != RS_OK) return st;
    if (!rrv_get_int_dflt(w, "vital_new", &vital) || !rrv_get_int_dflt(w, "vital_red", &red) || !rrv_get_int_dflt(w, "ko_flag", &ko))
        return rr_unknown("coil vitality is unknown");
    if (vital <= 0 && w == c->v.work && c->sc.no_ko) {
        vital = 1; if (red <= 0) red = 1;
        rrv_put_int(w, "vital_new", vital); rrv_put_int(w, "vital_red", red);
    }
    if (vital <= 0 && !ko) return rr_unknown("Coil drain KO lifecycle is not modeled");
    return vital_disp(c, w, no);
}

/* ---- the hit (hit.c:136-223,386-409; pl_dmg.c:187-561) ---- */

/* dm_calc, pl_dmg.c:521-561: a human attacker, a point (team_no 0)
   Ryu with no power-ups, standard damage level and handicap (unit
   rates, chrdef.c:110-113) and no Variable Combination. */
static int64_t dm_calc(const HitData *hd, int64_t dm_hit_cnt, int64_t vital, int64_t dmg)
{
    static const uint8_t rate0[20] = {0x20, 0x20, 0x20, 0x20, 0x1e, 0x1c, 0x1a, 0x18, 0x10, 0x0e,
                                      0x0c, 0x0a, 0x08, 0x06, 0x04, 0x02, 0x01, 0x01, 0x01, 0x01};
    static const int16_t vital_rate[4][2] = {{26, 20}, {50, 24}, {999, 32}, {999, 32}};
    float d = (float)dmg, rate = 32.0f, def, f;
    int64_t lv = (uint8_t)dm_hit_cnt;
    if (lv > 19) lv = 19;
    if (!(hd->hit_flag & NO_SCALE)) rate = rate0[lv];  /* not A_HYPER: checked by the caller */
    if ((d = d * rate / 32.0f) < 1.0f) d = 1.0f;
    def = 0x20 / 32.0f;                              /* def_rate_tbl[0], Ryu */
    int i;
    for (i = 0; i < 4; i++) if (vital <= vital_rate[i][0]) break;
    rate = vital_rate[i][1] / 32.0f;
    if ((f = d * def * rate * (0x20 / 32.0f) * (0x20 / 32.0f)) < 1.0f) f = 1.0f;
    if ((f *= 1.0f) < 1.0f) f = 1.0f;
    if (f < 1.0f) f = 1.0f;
    return (int16_t)f;
}

static RrStatus apply_hit(RrMachine *m, struct RrCoil *c, RrWork *head, const RrContact *ct, bool box_agree)
{
    RrWork *f = m->fighter, *e = c->v.work;
    int64_t af, ano, vital, red, dm_hit_cnt, combo_dm, combo_cnt, ko;
    if (!rrv_get_int_dflt(head, "atck_flag", &af) || !rrv_get_int_dflt(head, "atck_no", &ano))
        return rr_unknown("coil head attack is unknown");
    const HitData *hd = frame_data_hit(m->data, ano & 0x7f);
    if (!hd) return rr_unknown("coil head hit data missing");
    if ((hd->atck_kind & A_HYPER) || hd->damage < 0 || hd->hit_stop <= 0 || hd->hit_stop > 127)
        return rr_unknown("coil head hit data outside the reviewed special hit");
    /* hit_set, hit.c:145-175 */
    rrv_put_int(head, "at_box_no", ct->attack_box);
    rrv_put_work(e, "dm_hit_w", head);
    rrv_put_work(head, "em_w", e);
    int64_t hf;
    if (!rrv_get_int_zero(head, "hit_flag", &hf)) return rr_unknown("coil head hit flag unknown");
    hf |= (0x80 & 0x06) | HR_HIT;  /* Ryu's dm_flag is -128 */
    rrv_put_int(head, "hit_flag", hf);
    rrv_put_int(e, "hit_box_no", ct->body_kind);
    rrv_put_int(e, "dm_box_no", ct->body_box);
    if (!box_agree) { rrv_poison(e, "hit_box_no"); rrv_poison(e, "dm_box_no"); }
    /* hit_data_set, hit.c:190-202; Ryu's dm_flag has HIT_PL, so 199-218 are skipped */
    if (af & HIT_PL) return rr_unknown("coil head is not a shot");
    rrv_put_int(head, "hit_stop", hd->hit_stop);
    if (!(af & HIT_OWNER)) return rr_unknown("coil head does not report to Omega");
    rrv_put_int(f, "hit_flag", hf);
    rrv_put_work(f, "em_w", e);
    /* pl_hit_ck, hit.c:386-409 */
    rrv_put_int(e, "dm_atck_no", ano);
    rrv_put_work(e, "dm_at_w", f);
    rrv_poison(e, "dm_at_dir"); rrv_poison(e, "dm_pl_dir");
    /* pl_damage, pl_dmg.c:196-361: no shot hold, no armour character,
       no guard (no input, VS mode, no training dummy). */
    rrv_put_int(e, "dm_elem_old", 0); rrv_put_int(e, "dm_elem", 0);
    rrv_put_int(e, "hit_stop", hd->hit_stop); rrv_put_int(head, "hit_stop", hd->hit_stop); rrv_put_int(f, "hit_stop", hd->hit_stop);
    rrv_put_int(e, "renda_cnt", 0); rrv_put_int(e, "guard_cnt", 0); rrv_put_int(e, "hop_active", 0);
    rrv_poison(f, "hop_lock");
    /* combo_hit2, combo.c:58-90 */
    if (!rrv_get_int_dflt(e, "combo_dm_cnt", &combo_dm) || !rrv_get_int_dflt(e, "vital_new", &vital) || !rrv_get_int_dflt(e, "dm_hit_cnt", &dm_hit_cnt))
        return rr_unknown("coil victim combo state unknown");
    rrv_put_int(e, "combo_dm_cnt_old", combo_dm);
    if (!combo_dm) { rrv_put_int(e, "combo_vital", vital); rrv_put_int(e, "combo_damage", vital); rrv_put_int(e, "vital_dm", 0); }
    if (!(hd->hit_flag & NO_COMBO)) {
        if (!rrv_get_int_zero(f, "combo_cnt", &combo_cnt)) return rr_unknown("coil combo count unknown");
        rrv_put_int(f, "combo_cnt", combo_cnt + 1 > 999 ? 999 : combo_cnt + 1);
        rrv_put_int(e, "combo_dm_cnt", combo_dm + 1);
        rrv_put_int(e, "dm_hit_cnt", ++dm_hit_cnt);
        rrv_poison(f, "combo_kind"); rrv_poison(f, "combo_kind_old");
    }
    rrv_put_int(e, "combo_reset_flag", 0xff);
    /* dm_data_set, pl_dmg.c:367-426 */
    rrv_put_int(e, "dm_kind", hd->damage_kind); rrv_put_int(e, "snap_partner", 0);
    int64_t dmg = hd->damage;
    if (dmg) dmg = dm_calc(hd, dm_hit_cnt, vital, dmg);
    c->tr.damage = dmg;
    if (vital) {
        RrStatus st = red_set(e, dmg);
        if (st != RS_OK) return st;
        if (!rrv_get_int_dflt(e, "vital_red", &red)) return rr_unknown("coil victim red vitality unknown");
        if ((vital -= dmg) <= 0) {
            if (!(hd->hit_flag & NO_KO) && !c->sc.no_ko) return rr_unknown("coil contact KO lifecycle is not modeled");
            vital = 1; if (red <= 0) red = 1;
        }
        rrv_put_int(e, "vital_new", vital); rrv_put_int(e, "vital_red", red);
        if ((st = vital_disp(c, e, dmg)) != RS_OK) return st;
    }
    rrv_put_int(e, "dm_guard_type", hd->atck_kind); rrv_put_int(e, "dm_recover_time", hd->sandbag_time); rrv_put_int(e, "dm_down_time", hd->sleep_time);
    rrv_put_int(e, "dm_no", hd->damage_type & DM_NO_MASK);
    if (hd->catch_ng_time) { rrv_put_int(e, "catch_ng_timer", hd->catch_ng_time & CATCH_NG_MASK); rrv_put_int(e, "dm_flag", 0); }
    if (hd->piyo) rrv_poison(e, "stun_cnt");     /* stun_rnd_tbl[Rnd() & 31] */
    rrv_put_int(e, "dm_dir", hd->vector); rrv_put_int(e, "dm_lv", hd->power);
    if (ano & 0x80) rrv_poison(e, "dm_dir");
    /* pl_dmg.c:419-422, 246-254, 320: no knock-away attribute, a stun count
       left (piyo 0), no snap partner, no AERIAL_FINISH (0x40). On the ground
       (stance 0) dm_tbl[0][0] is dm_zuri (dm_no 0, keeps STANCE_STAND); in
       the air (stance 2) dm_tbl[2][0] is dm_buttobi (pl_dmg.c:1373-1387 ->
       dm_blow_set -> dm_air_char_set: dm_no 1, ukemi_flag 120, keeps
       STANCE_AIR, which pl_sp_catch_ck accepts on the next tick). Omega Red
       has no bounce rule (pl_bounce.c:45-59). */
    {
        int64_t attr, stun, stance;
        if (!rrv_get_int_dflt(head, "atck_attr", &attr) && !rrv_get_int_zero(head, "atck_attr", &attr)) return rr_unknown("coil head attribute unknown");
        if (!rrv_get_int_dflt(e, "stun_cnt", &stun) || !rrv_get_int_dflt(e, "pl_stance", &stance)) return rr_unknown("coil victim stun count unknown");
        if ((attr & 0x0400) || (hd->damage_type & DM_NO_MASK) != 0 || !stun || hd->piyo ||
            (stance != 0 && (stance != 2 || (hd->hit_flag & 0x40))))
            return rr_unknown("coil head reaction outside dm_zuri / dm_buttobi");
        rrv_put_int(e, "dm_no", stance == 2 ? 1 : 0);
        rrv_put_int(e, "recover_ng_flag", 0);
        if (stance == 2) rrv_put_int(e, "ukemi_flag", 120);
    }
    rrv_put_int(e, "stun_reset_timer", 60);
    rrv_put_int(e, "fly_flag", 0);
    /* dm_gauge_add, pl_dmg.c:806-838 */
    {
        int64_t no = hd->shc & 63, gno;
        if (!no) {
            if ((hd->atck_kind & 0x40) || (hd->atck_kind & A_SPECIAL)) no = 8;
            else { if (!rrv_get_int_dflt(f, "gauge_no", &gno)) return rr_unknown("coil gauge rate unknown"); no = gno; }
        }
        RrStatus st;
        if (!(no & 0x80) && (st = gauge_add(c, e, 1, no)) != RS_OK) return st;
        if (!(hd->shc & 0x40)) {
            no = hd->shc & 63;
            if (!no) {
                if ((hd->atck_kind & 0x40) || (hd->atck_kind & A_SPECIAL)) no = 8;
                else { if (!rrv_get_int_dflt(f, "gauge_no", &gno)) return rr_unknown("coil gauge rate unknown"); no = gno; }
            }
            static const int8_t combo_tbl[12] = {32, 32, 30, 28, 16, 8, 4, 2, 1, 1, 1, 1};
            if (!rrv_get_int_zero(f, "combo_cnt", &combo_cnt)) return rr_unknown("coil combo count unknown");
            int64_t lv = combo_cnt > 10 ? 10 : combo_cnt;
            if (!(no = no * 32 >> 5)) no = 1;
            if (!(no = no * combo_tbl[lv] >> 5)) no = 1;
            if (!(no = no * 32 >> 5)) no = 1;  /* gauge_rate_tbl[0x30] */
            if ((st = pl_gauge_add(c, f, 0, no)) != RS_OK) return st;
        }
    }
    if (!rrv_get_int_dflt(e, "ko_flag", &ko)) return rr_unknown("coil victim KO flag unknown");
    /* The reaction (dm_tbl) sets the victim's knock-back, animation and
       facing; Ryu stays in hit stop until the head takes him. */
    static const char *const react[] = {"spd", "acc", "char_no", "cg_type", "rot", "back_spd_x",
                                         "back_spd_y", "dm_elem", "pl_dir", "dm_at_dir"};
    for (size_t i = 0; i < sizeof react / sizeof *react; i++) rrv_poison(e, react[i]);
    e->cur = -1;
    rrv_put_int(e, "routine_1", RRV_PL_DAMAGE); rrv_put_int(e, "routine_2", 0); rrv_put_int(e, "routine_3", 0);
    rrv_put_int(e, "wall_hit_flag", 0); rrv_put_int(e, "act_st", N_DAMAGE);
    c->tr.hit_stop = hd->hit_stop;
    return RS_OK;
}

/* scr_move runs after the players and the effects (all_move.c), also on a stopped tick */
RrStatus rr_coil_end_tick(RrMachine *m)
{
    struct RrCoil *c = m->preview_coil;
    return c ? camera_step(m, c) : RS_OK;
}

/* hit_ck_side's view of this tick: the live head against Ryu's idle
   body (hit.c:56-102). Every phase of the idle loop must agree. */
RrStatus rr_coil_contact(RrMachine *m)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || !m->fx || c->contact) return RS_OK;
    RrxFx *fx = m->fx;
    RrWork *head = NULL;
    for (size_t i = 0; i <= RRX_W_DM; i++)
        for (RrWork *w = fx->top[i]; w; w = w->fx->behind) {
            if (!w->fx->in_hit_list) continue;
            CalcVal af = routine_run_work_get(w, calc_sym("atck_flag"));
            if (calc_set_has(w->poisoned, calc_sym("atck_flag")) || af.kind != CV_INT)
                return rr_unknown("coil capture: unknown attack flag on a live effect");
            if (!af.u.i) continue;
            CalcVal ty = routine_run_work_get(w, calc_sym("type"));
            if (is_head(w) && ty.kind == CV_INT && ty.u.i == 0 && !head) { head = w; continue; }
            return rr_unknown("coil capture: another live attack (%s) in the hit check", w->fx->stem);
        }
    if (!head) return RS_OK;
    RrWork *e = c->v.work;
    int64_t hf, af, fb, hb, dmf, r1, hng;
    if (!rrv_get_int_zero(head, "hit_flag", &hf) || !rrv_get_int_dflt(head, "atck_flag", &af) || !rrv_get_int_dflt(head, "frame_box", &fb))
        return rr_unknown("coil head hit state unknown");
    if (hf) return RS_OK;
    if (!rrv_get_int_dflt(e, "hit_box_no", &hb) || !rrv_get_int_dflt(e, "dm_flag", &dmf) || !rrv_get_int_dflt(e, "routine_1", &r1))
        return rr_unknown("coil victim hit state unknown");
    if (hb || !dmf || r1 != RRV_PL_NORM) return rr_unknown("coil victim is not the idle point Ryu");
    /* hit_ng_tbl[2][0] and [0][2] are both 0 (hit.c) */
    if (((af & 6) >> 1) != 2 || ((dmf & 6) >> 1) != 0) return rr_unknown("coil hit kinds outside the reviewed pair");
    /* Omega's body cannot strike: sp_coil keeps hit_ng_timer at 3, so pl_main leaves atck_flag 0 */
    if (!rrv_get_int_dflt(m->fighter, "hit_ng_timer", &hng) || hng <= 0)
        return rr_unknown("coil capture: Omega's own body may attack");
    int n = 0, k = 0;
    RrContact first = {0};
    bool agree = true;
    size_t r0 = c->jumps && c->vj.cur >= 0 ? (size_t)c->vj.cur : c->v.idle_first;
    size_t r1_row = c->jumps && c->vj.cur >= 0 ? (size_t)c->vj.cur : c->v.idle_last;
    if (r0 >= c->v.data->rows.n || r1_row >= c->v.data->rows.n) return rr_unknown("coil victim animation row out of bounds");
    for (size_t r = r0; r <= r1_row; r++, k++) {
        RrContact ct;
        RrStatus st = rr_contact_boxes(m, head, e, m->data, fb, c->v.data, c->v.data->rows.v[r].box, &ct);
        if (st != RS_OK) return st;
        if (!ct.body_kind) continue;
        if (!n) first = ct;
        else if (ct.body_kind != first.body_kind || ct.body_box != first.body_box || ct.attack_box != first.attack_box) agree = false;
        n++;
    }
    if (!n) return RS_OK;
    if (n != k) return rr_unknown("coil contact depends on Ryu's idle phase (%d of %d)", n, k);
    coil_log(m, "contact box %lld body %lld kind %lld agree %d", (long long)first.attack_box, (long long)first.body_box,
             (long long)first.body_kind, agree);
    c->contact = true;
    c->head = head;
    c->tr.contact_tick = m->tick;
    return apply_hit(m, c, head, &first, agree);
}

/* ---- the captured Ryu's own tick (pl_main.c:208-294, pl_caught) ---- */

static RrStatus release(RrMachine *m, struct RrCoil *c, int64_t type)
{
    RrWork *e = c->v.work, *f = m->fighter;
    c->released = true;
    c->tr.release_tick = m->tick;
    c->tr.release_type = type;
    coil_log(m, "release type %lld", (long long)type);
    /* The trace keeps Ryu's vitality as the hold left it. */
    int64_t v;
    c->tr.victim_vital = rrv_get_int_dflt(e, "vital_new", &v) ? v : -1;
    c->tr.victim_red = rrv_get_int_dflt(e, "vital_red", &v) ? v : -1;
    /* caught_move's flight, landing and recovery are the victim's own;
       nothing of it may drive Omega's clock (throw model precedent). */
    static const char *const vf[] = {"routine_1", "routine_2", "routine_3", "catch_type", "pl_stance", "vital_new",
                                     "vital_red", "dm_flag", "catch_cnt", "pos", "pos.x", "pos.y", "hit_stop",
                                     "catch_ng_timer", "catch_w", "hit_box_no", "disp_dir", "pl_dir"};
    for (size_t i = 0; i < sizeof vf / sizeof *vf; i++) rrv_poison(e, vf[i]);
    e->cur = -1;
    (void)f;
    return RS_OK;
}

RrStatus rr_coil_victim_tick(RrMachine *m)
{
    struct RrCoil *c = m->preview_coil;
    if (!c) return RS_OK;
    if (!c->contact) {
        if (!c->jumps) return RS_OK;
        const char *why = NULL;
        if (!rr_coil_jump_frame(&c->vj, m->tick - 1 == c->sc.victim_jump_at, &why))
            return rr_unknown("coil capture: %s", why);
        rrv_put_int(c->v.work, "act_st", c->vj.act);
        rrv_put_int(c->v.work, "pl_stance", c->vj.stance);
        c->v.work->cur = (int32_t)c->vj.cur;
        return rrf_fset(m, c->v.work, "pos.y", calc_f32(c->vj.y));
    }
    if (c->released) return RS_OK;
    RrWork *e = c->v.work, *f = m->fighter;
    int64_t hs, r1, timer;
    if (!rrv_get_int_dflt(e, "hit_stop", &hs) || !rrv_get_int_dflt(e, "routine_1", &r1)) return rr_unknown("coil victim state unknown");
    if (hs > 0) {
        /* pl_main.c: hit stop; RRV_PL_DAMAGE skips pl_frame_jump */
        rrv_put_int(e, "hit_stop", hs - 1);
        if (r1 != RRV_PL_DAMAGE) e->cur = -1;
    } else {
        if (!rrv_get_int_dflt(e, "catch_ng_timer", &timer)) return rr_unknown("coil victim timer unknown");
        if (timer > 0) rrv_put_int(e, "catch_ng_timer", timer - 1);
        if (r1 == RRV_PL_DAMAGE) return rr_unknown("coil victim left hit stop before the capture");
        if (r1 != RRV_PL_CAUGHT) return rr_unknown("coil victim in an unmodeled routine");
        /* pl_caught, pl_main.c:1729-1763 */
        int64_t vital, ty, whs, wch, wcf, r3, et;
        rrv_put_int(e, "hop_active", 0); rrv_put_int(e, "fly_flag", 0); rrv_put_int(e, "push_ng_timer", 1);
        if (!rrv_get_int_dflt(e, "vital_new", &vital)) return rr_unknown("coil victim vitality unknown");
        RrWork *wk = get_work(e, "catch_w");
        if (vital) {
            /* pl_catch_escape: no CPU, no input (pl_act.c:424-500) */
            if (!wk || !rrv_get_int_dflt(wk, "hit_stop", &whs)) return rr_unknown("coil victim holder unknown");
            if (!whs) {
                if (!rrv_get_int_dflt(e, "routine_3", &r3)) return rr_unknown("coil victim escape state unknown");
                if (r3 == 0) { rrv_put_int(e, "escape_timer", 4); rrv_put_int(e, "routine_3", r3 = 1); }
                if (r3 == 1) {
                    if (!rrv_get_int_dflt(e, "escape_timer", &et)) return rr_unknown("coil victim escape timer unknown");
                    if (--et <= 0) { et = 0; rrv_put_int(e, "routine_3", 2); }
                    rrv_put_int(e, "escape_timer", et);
                } else if (r3 == 2) {
                    if (!rrv_get_int_dflt(e, "escape_timer", &et) || et) return rr_unknown("coil victim escape timer unknown");
                } else return rr_unknown("coil victim escape step unmodeled");
            }
        }
        if (!rrv_get_int_dflt(e, "catch_type", &ty)) return rr_unknown("coil victim catch type unknown");
        if (ty) return release(m, c, ty);
        if (!wk) return rr_unknown("coil victim holder unknown");
        if (wk != f) return rr_unknown("coil victim held by another work");
        if (!rrv_get_int_dflt(f, "hit_stop", &whs) || !rrv_get_int_zero(f, "change_req", &wch) || !rrv_get_int_zero(f, "catch_flag", &wcf))
            return rr_unknown("coil holder state unknown");
        if (!whs && !wch) {
            if (!wcf) {
                if (!vital) return rr_unknown("coil victim KO release unmodeled");
                return release(m, c, 0);
            }
            rrv_put_int(f, "catch_flag", 0);
        }
        /* move: pl30_hold returns for catch_no 0xc0 (s_pl30.c:2402) */
        int64_t cn;
        if (!rrv_get_int_dflt(e, "catch_no", &cn) || (cn & 0xff) != 0xc0) return rr_unknown("coil victim catch number unknown");
    }
    /* pl_main.c end of tick */
    int64_t ty = 0, cng;
    if (!rrv_get_int_dflt(e, "catch_ng_timer", &cng) || !rrv_get_int_dflt(e, "routine_1", &r1)) return rr_unknown("coil victim state unknown");
    if (r1 == RRV_PL_CAUGHT && !rrv_get_int_dflt(e, "catch_type", &ty)) return rr_unknown("coil victim catch type unknown");
    rrv_put_int(e, "dm_flag", (cng || (r1 == RRV_PL_CAUGHT && !ty)) ? 0 : 0x80);
    return RS_OK;
}

bool rr_coil_omega_catches(RrMachine *m)
{
    int64_t r1;
    return rrv_get_int_dflt(m->fighter, "routine_1", &r1) && r1 == RRV_PL_CATCH;
}

/* ---- Omega's input (an explicit script relative to his first hold tick) ---- */

static int64_t script_bits(const struct RrCoil *c, int32_t t)
{
    int64_t b = 0;
    if (t < 0) return 0;
    if (c->sc.punch_at == t) b |= 0x0200;                     /* KEY_LP */
    if (c->sc.kick_at == t) b |= 0x0040;                      /* KEY_LK */
    if (c->sc.throw_at == t) b |= (c->sc.throw_kick ? 0x0040 : 0x0200) | (c->sc.throw_lever & KEY_LEVER);
    if (c->sc.chain_at == t) b |= (c->sc.chain_kick ? 0x0040 : 0x0200) | (c->sc.chain_lever & KEY_LEVER);
    return b;
}

static int32_t script_tick(const struct RrCoil *c, int tick)
{
    return c->captured && c->hold_start >= 0 ? tick - c->hold_start : -1;
}

bool rr_coil_input(RrMachine *m, RrWork *w, const char *name, CalcVal *out, RrStatus *st)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || w != m->fighter || !c->captured) return false;
    /* s_pl30.c:1259 coil_hold, 1473 jcoil_hold: the first read of the hold */
    if (c->hold_start < 0 && m->cur_func && (!strcmp(m->cur_func, "coil_hold") || !strcmp(m->cur_func, "jcoil_hold")))
        c->hold_start = m->tick;
    int32_t t = script_tick(c, m->tick);
    int64_t now = script_bits(c, t), last = script_bits(c, t - 1);
    *st = RS_OK;
    if (c->assist) { now = last = 0; }
    if (c->turn_tick == m->tick && !strcmp(name, "pl_sw_new")) *out = calc_int(c->turn_lever);   /* s_pl30.c:1288 */
    else if (!strcmp(name, "pl_sw_new") || !strcmp(name, "pl_new_lvbt")) *out = calc_int(now & ~last);
    else if (!strcmp(name, "pl_sw_now") || !strcmp(name, "pl_now_lvbt")) *out = calc_int(now);
    else if (!strcmp(name, "pl_last_lvbt") || !strcmp(name, "pl_sw_old")) *out = calc_int(last);
    else { *st = rr_unknown("coil capture: unmodeled input read %s", name); }
    return true;
}

/* renda_get, pl_sub.c:1334-1342 */
static int64_t renda_get(struct RrCoil *c, RrWork *w, int tick)
{
    if (w != NULL && c->assist) return 0;
    if (!w) return 0;
    int32_t t = script_tick(c, tick);
    int64_t now = script_bits(c, t), last = script_bits(c, t - 1), n = 0;
    if (!(last & KEY_LEVER) && (now & KEY_LEVER)) n = 2;
    if (now & KEY_BUTTON) n++;
    return n;
}

/* ---- engine fields the head and Omega read ---- */

bool rr_coil_engine_read(RrMachine *m, RrWork *w, const char *name, CalcVal *out)
{
    struct RrCoil *c = m->preview_coil;
    if (!c) return false;
    bool hf = !strcmp(name, "hit_flag"), cf = !strcmp(name, "catch_flag"), hb = !strcmp(name, "hit_box_no");
    if (!hf && !cf && !hb) return false;
    if (w == m->fighter && hf) return false;   /* the base read keeps its trace */
    if (w == m->fighter || w == c->v.work || (is_head(w) && w == c->head && (hf || cf))) {
        CalcSym s = calc_sym(name);
        CalcVal v;
        if (calc_set_has(w->poisoned, s)) *out = calc_none();
        else if (calc_map_get(w->fields, s, &v)) *out = v;
        else *out = calc_int(0);
        return true;
    }
    if (is_head(w) && hf && !c->head) { *out = calc_int(0); return true; }
    return false;
}

/* shl30_01_catch_pos declares Uint8 kind and idx (shl30_01.c:1554-1555);
   idx = LO_BYTE(cg_rival) + 0xff (1569) relies on that width. */
void rr_coil_auto_wrap(RrMachine *m, const char *func, const char *name, CalcVal *v)
{
    if (!m->preview_coil || v->kind != CV_INT || strcmp(func, "shl30_01_catch_pos") ||
        !m->fx || !m->fx->cur_file || strcmp(m->fx->cur_file->stem, "shl30_01") ||
        (strcmp(name, "idx") && strcmp(name, "kind")))
        return;
    *v = calc_int(routine_run_wrap(v->u.i, 8, false));
}

/* Reads a static table of records of plain integers from an effect file's
   own text: after "key", an opening brace, then exactly count records of
   width integers each, in braces (nested row braces are allowed), then the
   closing brace. True when the whole table was read. */
static bool parse_records(const char *stem, const char *key, int count, int width, int *out)
{
    const RrxFile *f = routine_run_effects_file(stem);
    const char *p = f && f->stripped ? strstr(f->stripped, key) : NULL;
    if (!p || !(p = strchr(p, '{'))) return false;
    int depth = 1, k = 0;
    p++;
    while (*p && depth > 0) {
        if (*p == '{') {
            const char *q = p + 1;
            int got = 0;
            while (got < width) {
                char *e;
                while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
                long v = strtol(q, &e, 0);
                if (e == q) break;
                if (k >= count) return false;
                out[k * width + got++] = (int)v;
                q = e;
                while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
                if (*q == ',') q++;
            }
            while (*q == ' ' || *q == '\t' || *q == '\n' || *q == '\r') q++;
            if (got == width && *q == '}') { k++; p = q + 1; continue; }
            if (got) return false;
            depth++; p++;
            continue;
        }
        if (*p == '}') depth--;
        p++;
    }
    return depth == 0 && k == count;
}

/* shl30_01.c:143-146, static struct { Uint8 no, dir ; } shl30_01_tbl_e[16],
   read from the effect file's own text. */
RrStatus rr_coil_tbl_e(RrMachine *m, CalcVal idx, const char *field, CalcVal *out)
{
    static int rows[16][2];
    static int have = -1;
    if (have < 0) have = parse_records("shl30_01", "shl30_01_tbl_e[]", 16, 2, &rows[0][0]);
    if (!have) return rr_unknown("coil hold table shl30_01_tbl_e not parsed");
    if (!m->fx || !m->fx->cur_file || strcmp(m->fx->cur_file->stem, "shl30_01") || !m->cur_func ||
        strcmp(m->cur_func, "shl30_01_catch_pos"))
        return rr_unknown("coil hold table read outside shl30_01_catch_pos");
    if (idx.kind != CV_INT || idx.u.i < 0 || idx.u.i >= 16) return rr_unknown("coil hold table index out of range");
    if (!strcmp(field, "no")) *out = calc_int(rows[idx.u.i][0]);
    else if (!strcmp(field, "dir")) *out = calc_int(rows[idx.u.i][1]);
    else return rr_unknown("coil hold table field %s", field);
    return RS_OK;
}

/* pls30_00_move (pls30_00.c:94-124): the pieces on Omega during a drain.
   The file declares a local of its own record type (PLS30_00_REC, 8-13),
   which the interpreter cannot declare; these are its statements. */
RrStatus rr_coil_pls30_00_move(RrMachine *m, const CalcVal *args, size_t n, CalcVal *out)
{
    static int tbl[2][9][4];
    static int have = -1;
    struct RrCoil *c = m->preview_coil;
    if (have < 0) have = parse_records("pls30_00", "pls30_00_tbl[2][9]", 18, 4, &tbl[0][0][0]);
    if (!have) return rr_unknown("coil drain pieces: pls30_00_tbl not parsed");
    if (!c || n != 1 || args[0].kind != CV_WORK || !args[0].u.work->fx || !args[0].u.work->fx->linked ||
        strcmp(args[0].u.work->fx->stem, "pls30_00"))
        return rr_unknown("coil drain pieces: pls30_00_move outside its work");
    RrWork *ew = args[0].u.work, *pl = m->fighter;
    CalcVal mw = routine_run_work_get(ew, calc_sym("master_w"));
    if (mw.kind != CV_WORK || mw.u.work != pl) return rr_unknown("coil drain pieces: master is not Omega");
    *out = calc_none();
#define WS(w, f, v) do { RrStatus ws_ = routine_run_work_set(m, (w), calc_sym(f), (v)); if (ws_ != RS_OK) return ws_; } while (0)
    WS(ew, "disp_flag", calc_int(0));                                                     /* 101 */
    int64_t act, r2;
    if (!rrv_get_int_dflt(pl, "act_st", &act) || !rrv_get_int_dflt(pl, "routine_2", &r2)) return rr_unknown("coil drain pieces: Omega state unknown");
    if (act != 21 || (r2 != 9 && r2 != 10))                                     /* 102-105, N_SPECIAL */
        return routine_run_call(m, ew, calc_sym("pls30_00_next"), args, 1, out);
    CalcVal pr = routine_run_work_get(pl, calc_sym("prio"));                    /* 107 */
    if (calc_set_has(pl->poisoned, calc_sym("prio"))) WS(ew, "prio", calc_none()); else WS(ew, "prio", pr);
    static const char *const axis[] = {"pos.x", "pos.y", "pos.z"};              /* 108 */
    CalcVal pos[3];
    for (int i = 0; i < 3; i++) {
        pos[i] = rrf_fget(m, pl, axis[i]);
        RrStatus st = rrf_fset(m, ew, axis[i], pos[i]);
        if (st != RS_OK) return st;
    }
    int64_t type, t0;
    if (!rrv_get_int_dflt(ew, "type", &type) || !rrv_get_int_dflt(ew, "timer0", &t0) || type < 0 || type > 1 || t0 < 0 || t0 > 8)
        return rr_unknown("coil drain pieces: record index unknown");
    const int *rec = tbl[type][t0];                                             /* 109 */
    WS(ew, "timer0", calc_int((t0 + 1) % 9));                                            /* 110 */
    if (rec[0] > 0) {                                                           /* 111 */
        CalcVal ca[4] = {args[0], calc_int(27), calc_int(10), calc_int(rec[0])};
        CalcVal ign;
        RrStatus st = routine_run_call_named(m, calc_sym("ef_char_set2"), ca, 4, &ign);  /* 112 */
        if (st != RS_OK) return st;
        int64_t dd, stance;
        if (!rrv_get_int_dflt(pl, "disp_dir", &dd) || !rrv_get_int_dflt(pl, "pl_stance", &stance)) return rr_unknown("coil drain pieces: Omega facing unknown");
        if (pos[0].kind != CV_F32 || pos[1].kind != CV_F32) return rr_unknown("coil drain pieces: Omega position unknown");
        volatile float x = (float)rec[1] * 1.6666666f;                         /* 113, DOT_X */
        if (dd) x = -x;                                                         /* 114 */
        volatile float px = pos[0].u.f + x;                                     /* 115 */
        volatile float y = (float)rec[2] * (1.0f * 2.142857f);                 /* 116, DOT_Y(1.0f) */
        volatile float py = pos[1].u.f + y;                                     /* 117 */
        if (stance == 2) py = py + 16.0f * 2.142857f;                           /* 118, STANCE_AIR */
        RrStatus s2 = rrf_fset(m, ew, "pos.x", calc_f32(px));
        if (s2 == RS_OK) s2 = rrf_fset(m, ew, "pos.y", calc_f32(py));
        if (s2 != RS_OK) return s2;
        if (rec[3] & 1) {                                                       /* 119 */
            int64_t edd;
            if (!rrv_get_int_dflt(ew, "disp_dir", &edd)) WS(ew, "disp_dir", calc_none()); else WS(ew, "disp_dir", calc_int(edd ^ 1));
        }
        if (rec[3] & 2) {                                                       /* 120 */
            CalcVal sy = rrf_fget(m, ew, "scale.y");
            s2 = rrf_fset(m, ew, "scale.y", sy.kind == CV_F32 ? calc_f32(-sy.u.f) : calc_none());
            if (s2 != RS_OK) return s2;
        }
        WS(ew, "disp_flag", calc_int(1));                                                /* 121 */
    }
    return RS_OK;
#undef WS
}

/* SHL30_01_LOCAL_W::timer (shl30_01.c), the head's drain counter: the drain
   parts keep its address (shl30_02.c:61-71) and read it (456). */
static RrLocal *head_local(struct RrCoil *c)
{
    static RrLocal l;
    if (!c->head || !c->head->fx || !c->head->fx->own) return NULL;
    l.work = c->head->fx->own;
    return &l;
}

bool rr_coil_timer_addr(RrMachine *m, CalcVal base, CalcVal *out)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || !c->captured || base.kind != CV_LOCAL || !head_local(c) || base.u.local->work != head_local(c)->work ||
        !m->fx || !m->fx->cur_file || strcmp(m->fx->cur_file->stem, "shl30_01"))
        return false;
    *out = routine_run_val_opaque(routine_run_opaque_new(m->arena, calc_sym("coil_head_timer")));
    return true;
}

static bool is_head_timer(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->label && !strcmp(v.u.opaque->label, "coil_head_timer");
}

bool rr_coil_timer_deref(RrMachine *m, CalcVal p, CalcVal *out)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || !is_head_timer(p) || !head_local(c)) return false;
    *out = routine_run_local_get(head_local(c), calc_sym("timer"));
    return true;
}

/* A live shl30_02 drain part whose local work this is. */
static bool drain_part_local(RrMachine *m, RrWork *owner)
{
    for (RrWork *w = m->fx ? m->fx->top[RRX_W_SHL] : NULL; w; w = w->fx->behind)
        if (w->fx->linked && w->fx->own == owner && !strcmp(w->fx->stem, "shl30_02")) return true;
    return false;
}

/* SHL30_01_LOCAL_W::hold_w (shl30_01.c:24) keeps the shl30_02 hold work
   that shl30_02_hold_set made (748), and 0 once it is released (465, 645). */
bool rr_coil_local_set(RrMachine *m, RrWork *owner, const char *name, CalcVal v)
{
    struct RrCoil *c = m->preview_coil;
    /* SHL30_02_LOCAL_W (shl30_02.c:10-14), written by shl30_02_drain_set (70-71) */
    if (c && c->captured && m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem, "shl30_02") &&
        drain_part_local(m, owner) &&
        ((!strcmp(name, "pl_w") && v.kind == CV_WORK && v.u.work == m->fighter) ||
         (!strcmp(name, "timer") && is_head_timer(v)))) {
        calc_map_set(owner->local, calc_sym(name), v);
        return true;
    }
    if (!c || strcmp(name, "hold_w") || !m->fx || !m->fx->cur_file || strcmp(m->fx->cur_file->stem, "shl30_01") ||
        !c->head || !c->head->fx || owner != c->head->fx->own)
        return false;   /* the local work of the head that made the contact */
    bool zero = v.kind == CV_INT && v.u.i == 0;
    bool hold = v.kind == CV_WORK && v.u.work->fx && v.u.work->fx->linked && !strcmp(v.u.work->fx->stem, "shl30_02");
    if (!zero && !hold) return false;
    calc_map_set(owner->local, calc_sym(name), v);
    return true;
}

/* ---- the engine calls of the capture ---- */

static const char *const claimed[] = {
    "PL_CK", "pl_sp_catch_ck", "pl_ef_catch_set", "catch_pos_set", "vital_add", "hold_damage", "pl_gauge_add",
    "hold_renda_set", "catch_renda_set", "hold_renda_ck", "catch_renda_ck", "pl_wall_ck",
    "scr_excep_set", "scr_excep_clr", "scr_excep_x_clr"};

static RrStatus coil_scr(RrMachine *m, struct RrCoil *c, const char *name, const CalcVal *args, size_t n);

bool rr_coil_claims(RrMachine *m, const char *name)
{
    if (!m->preview_coil) return false;
    for (size_t i = 0; i < sizeof claimed / sizeof *claimed; i++) if (!strcmp(name, claimed[i])) return true;
    return false;
}

static int side_of(struct RrCoil *c, RrMachine *m, RrWork *w) { return w == m->fighter ? 0 : w == c->v.work ? 1 : -1; }

RrStatus rr_coil_call(RrMachine *m, const char *name, const CalcVal *args, size_t n, CalcVal *out)
{
    struct RrCoil *c = m->preview_coil;
    RrWork *f = m->fighter, *e = c->v.work;
    *out = calc_none();
    if (!strncmp(name, "scr_excep_", 10)) return coil_scr(m, c, name, args, n);
    RrWork *a0 = n >= 1 && args[0].kind == CV_WORK ? args[0].u.work : NULL;
    if (!a0) return rr_unknown("coil call %s with an unknown work", name);
    if (!strcmp(name, "pl_sp_catch_ck")) {
        /* pl_act.c:777-794 */
        int64_t hf, wk, team, stance, vital, r1, or1;
        if (n != 1 || !rrv_get_int_zero(a0, "hit_flag", &hf)) return rr_unknown("coil catch check unknown");
        if (!(hf & HR_HIT)) { *out = calc_int(0); return RS_OK; }
        RrWork *em = get_work(a0, "em_w");
        if (em != e || !c->contact) return rr_unknown("coil catch check against an unmodeled work");
        if (!rrv_get_int_dflt(em, "chain_no", &wk)) return rr_unknown("coil catch check unknown");
        if (wk || (hf & (HR_GUARD | HR_ARMOR)) || get_work(em, "dm_hit_w") != a0) { *out = calc_int(0); return RS_OK; }
        if (!rrv_get_int_dflt(em, "team_no", &team) || !rrv_get_int_dflt(em, "pl_stance", &stance) || !rrv_get_int_dflt(em, "vital_new", &vital) ||
            !rrv_get_int_dflt(em, "routine_1", &r1))
            return rr_unknown("coil catch check: unknown victim state");
        RrWork *owner = a0 == f ? f : is_head(a0) ? f : NULL;
        if (!owner || !rrv_get_int_dflt(owner, "routine_1", &or1)) return rr_unknown("coil catch check: unknown owner");
        int64_t ok = !team && stance != RRV_ST_DOWN && vital && r1 == RRV_PL_DAMAGE && or1 != 2 && or1 != 1;
        *out = calc_int(ok);
        return RS_OK;
    }
    if (!strcmp(name, "pl_ef_catch_set")) {
        /* pl_act.c:697-725 */
        RrWork *em = n == 2 && args[1].kind == CV_WORK ? args[1].u.work : NULL;
        int64_t cn, cdm;
        if (!is_head(a0) || a0 != c->head || em != e) return rr_unknown("coil catch set outside the modeled pair");
        if (!rrv_get_int_dflt(f, "catch_no", &cn) || !rrv_get_int_dflt(e, "catch_dm_cnt", &cdm)) return rr_unknown("coil catch set: unknown catch number");
        rrv_ef_catch_set_base(f, a0, e, true, cn);
        rrv_put_int(e, "catch_ng_timer", 2);
        rrv_put_int(e, "old_act_st", N_DAMAGE); rrv_put_int(e, "act_st", N_CAUGHT);
        rrv_put_int(e, "catch_grip_old", -1); rrv_put_int(e, "renda_cnt", 0);
        rrv_put_int(e, "dm_elem_old", 0); rrv_put_int(e, "dm_elem", 0);
        rrv_put_int(e, "ukemi_flag", 120);
        cdm = (uint8_t)(cdm + 2); if (!cdm) cdm = 0xff;
        rrv_put_int(e, "catch_dm_cnt", cdm);
        c->captured = true;
        c->tr.capture_tick = m->tick;
        coil_log(m, "capture");
        return RS_OK;
    }
    if (!strcmp(name, "PL_CK")) {
        /* pl_def.h:37 tests pl_bit, which round init sets to the bit of
           pl_type (pl_sub.c:384-385); only the held Ryu is asked
           (dm00_06.c:82, the Captain America shield case). */
        int64_t pt;
        if (n != 2 || a0 != e || args[1].kind != CV_INT || !rrv_get_int_dflt(e, "pl_type", &pt))
            return rr_unknown("coil PL_CK outside the held victim");
        *out = calc_int(pt == args[1].u.i);
        return RS_OK;
    }
    if (!strcmp(name, "catch_pos_set")) {
        /* pl_dm.c:39-74 with Omega's DAT grips (the head copied
           catch_pos_tbl, shl30_01.c:403-416) */
        RrWork *em = a0, *pl = n == 2 && args[1].kind == CV_WORK ? args[1].u.work : NULL;
        int64_t rival, dd, old;
        if (!is_head(em) || pl != e || !rrv_get_int_dflt(em, "cg_rival", &rival) || !rrv_get_int_dflt(em, "disp_dir", &dd) ||
            !rrv_get_int_zero(e, "catch_grip_old", &old))
            return rr_unknown("coil grip outside the modeled pair");
        int64_t lo = rival & 0xff;
        if (lo >= 128) return rr_unknown("coil grip beyond Ryu's table");
        CalcVal hx = rrf_fget(m, em, "pos.x"), hy = rrf_fget(m, em, "pos.y"), ox = rrf_fget(m, f, "pos.x");
        if (hx.kind != CV_F32 || hy.kind != CV_F32 || ox.kind != CV_F32) return rr_unknown("coil grip: unknown head position");
        RrVictimGrip pos;
        if (!rrv_grip_decode(c->sc.grips, rival, dd, hx.u.f, hy.u.f, &pos))
            return rr_unknown("coil grip beyond Ryu's table");
        RrStatus st = rrf_fset(m, e, "pos.x", calc_f32(pos.vx));
        if (st != RS_OK) return st;
        /* pl_wall_ck(pl); at a wall the catcher is moved back (pl_dm.c:52-58) */
        if ((st = coil_wall_ck(m, c, e)) != RS_OK) return st;
        int64_t wf;
        if (!rrv_get_int_dflt(e, "wall_flag", &wf)) return rr_unknown("coil grip: wall flag unknown");
        if (wf) {
            CalcVal wx = rrf_fget(m, e, "pos.x");
            if (wx.kind != CV_F32) return rr_unknown("coil grip: victim X unknown");
            volatile float back = pos.dx;
            volatile float nx = dd ? wx.u.f + back : wx.u.f - back;
            if ((st = rrf_fset(m, em, "pos.x", calc_f32(nx))) != RS_OK) return st;
        }
        st = rrf_fset(m, e, "pos.y", calc_f32(pos.vy));
        if (st != RS_OK) return st;
        rrv_put_int(e, "char_no.b.no", pos.char_no);
        rrv_put_int(e, "disp_dir", pos.disp_dir);
        rrv_poison(e, "prio"); rrv_poison(em, "prio"); rrv_poison(e, "rot");
        if (lo != old) { e->cur = -1; rrv_put_int(e, "catch_grip_old", lo); }
        /* pl_rot_ofs_set (pl_dm.c:18-33) writes rot_ofs_y only; caught_pos_set has no caller */
        return RS_OK;
    }
    if (!strcmp(name, "vital_add") || !strcmp(name, "hold_damage") || !strcmp(name, "pl_gauge_add")) {
        int s = side_of(c, m, a0);
        bool drain = m->cur_func && !strcmp(m->cur_func, "shl30_01_dm");
        /* coil_init's pl_gauge_add(pl_w, 5) (s_pl30.c:1210) precedes the
           capture; every other call belongs to the captured pair. */
        bool init_gain = a0 == f && !strcmp(name, "pl_gauge_add") && !c->contact;
        if (n != 2 || s < 0 || args[1].kind != CV_INT || (!init_gain && (!c->captured || c->released)))
            return rr_unknown("coil %s outside the captured pair", name);
        int64_t no = (int16_t)args[1].u.i;
        if (drain) {
            RrStatus ds = drain_amount(m, c, name, s, &no);
            if (ds != RS_OK) return ds;
        }
        RrStatus st;
        if (!strcmp(name, "pl_gauge_add")) {
            st = pl_gauge_add(c, a0, s, no);
            if (st == RS_OK && m->cur_func && !strcmp(m->cur_func, "shl30_01_dm")) c->tr.meter_events += s == 0;
        } else if (!strcmp(name, "vital_add")) {
            st = vital_add(c, a0, no);
            if (st == RS_OK && m->cur_func && !strcmp(m->cur_func, "shl30_01_dm")) c->tr.hp_events += s == 0;
        } else st = hold_damage(c, a0, no);
        if (st == RS_OK && c->tr.drain_tick < 0 && m->cur_func && !strcmp(m->cur_func, "shl30_01_dm")) c->tr.drain_tick = m->tick;
        return st;
    }
    if (!strcmp(name, "pl_wall_ck")) {
        /* pl_sub.c:1089-1120 on Omega, the head or the held Ryu */
        if (n != 1 || (a0 != f && a0 != e && !(is_head(a0) && a0 == c->head)))
            return rr_unknown("coil wall check on an unmodeled work");
        return coil_wall_ck(m, c, a0);
    }
    if (!strcmp(name, "hold_renda_set") || !strcmp(name, "catch_renda_set")) {
        if (n != 2 || args[1].kind != CV_INT) return rr_unknown("coil renda set unknown");
        int64_t no = args[1].u.i;
        if (!strcmp(name, "hold_renda_set")) {
            if (a0 != e) return rr_unknown("coil hold renda on another work");
            c->victim_renda_lo = no - 4 > 1 ? no - 4 : 1;   /* renda_rnd: -4 .. 4 */
        } else {
            if (a0 != f) return rr_unknown("coil catch renda on another work");
            c->omega_renda_lo = c->omega_renda_max_lo = no - 3 > 1 ? no - 3 : 1;   /* -3 .. 3 */
            c->omega_renda_hi = c->omega_renda_max_hi = no + 3 > 1 ? no + 3 : 1;
        }
        return RS_OK;
    }
    if (!strcmp(name, "hold_renda_ck")) {
        /* pl_sub.c:1294-1303: Ryu gives no input */
        int64_t vital;
        if (a0 != e || !rrv_get_int_dflt(e, "vital_new", &vital)) return rr_unknown("coil hold renda unknown");
        *out = calc_int(!vital || c->victim_renda_lo <= 0);
        return RS_OK;
    }
    if (!strcmp(name, "catch_renda_ck")) {
        /* pl_sub.c:1323-1328 */
        if (a0 != f) return rr_unknown("coil catch renda unknown");
        int64_t k = renda_get(c, f, m->tick);
        c->omega_renda_lo -= k; c->omega_renda_hi -= k;
        if (c->omega_renda_lo > 0) { *out = calc_int(0); return RS_OK; }
        if (c->omega_renda_hi > 0) return rr_unknown("coil mash count depends on the random renda table");
        c->omega_renda_lo = c->omega_renda_max_lo; c->omega_renda_hi = c->omega_renda_max_hi;
        *out = calc_int(1);
        return RS_OK;
    }
    return rr_unknown("coil call %s unmodeled", name);
}

/* ---- the throw chain (shl30_01.c:810-1145, 1595-1747) ---- */

static RrWork *own(RrWork *w) { return w && w->fx ? w->fx->own : NULL; }

/* A member of a chain work's SHL30_01_LOCAL_W; a zeroed work reads 0. */
static bool lgeti(RrWork *w, const char *name, int64_t *v)
{
    RrWork *o = own(w);
    CalcVal x;
    if (!o) return false;
    if (!calc_map_get(o->local, calc_sym(name), &x)) { *v = 0; return true; }
    if (x.kind != CV_INT) return false;
    *v = x.u.i;
    return true;
}

static bool lgetf(RrWork *w, const char *name, float *v)
{
    RrWork *o = own(w);
    CalcVal x;
    if (!o) return false;
    if (!calc_map_get(o->local, calc_sym(name), &x)) { *v = 0.0f; return true; }
    if (x.kind != CV_F32) return false;
    *v = x.u.f;
    return true;
}

static void lputi(RrWork *w, const char *name, int64_t v) { calc_map_set(own(w)->local, calc_sym(name), calc_int(v)); }
static void lputf(RrWork *w, const char *name, float v) { calc_map_set(own(w)->local, calc_sym(name), calc_f32(v)); }

static bool wgetf(RrMachine *m, RrWork *w, const char *name, float *v)
{
    CalcVal x = rrf_fget(m, w, name);
    if (x.kind != CV_F32) return false;
    *v = x.u.f;
    return true;
}

/* A member of Omega's PL30_LOCAL_W (tlocal, pl30_def.h:39-48). */
static bool plgeti(RrMachine *m, const char *name, int64_t *v)
{
    CalcVal x;
    if (!calc_map_get(m->fighter->local, calc_sym(name), &x) || x.kind != CV_INT) return false;
    *v = x.u.i;
    return true;
}

static void plputi(RrMachine *m, const char *name, int64_t v) { calc_map_set(m->fighter->local, calc_sym(name), calc_int(v)); }

/* SHL30_01_DATA (shl30_01.c:112-125), the 104 records of shl30_01_dat
   (221-325), each member wrapped to its declared type. */
struct CoilDat {
    int8_t no; uint8_t dir, unk_02; int8_t join_flag; int16_t x, y;
    int8_t aim_dir, turn_spd, aim_step, aim_acc, aim_limit; uint8_t unk_0d;
};
enum { COIL_DAT_N = 104 };

static const struct CoilDat *coil_dat(int64_t idx)
{
    static struct CoilDat recs[COIL_DAT_N];
    static int have = -1;
    if (have < 0) {
        static int raw[COIL_DAT_N][12];
        have = parse_records("shl30_01", "shl30_01_dat[]", COIL_DAT_N, 12, &raw[0][0]);
        for (int i = 0; have && i < COIL_DAT_N; i++) {
            const int *r = raw[i];
            recs[i] = (struct CoilDat){(int8_t)r[0], (uint8_t)r[1], (uint8_t)r[2], (int8_t)r[3], (int16_t)r[4], (int16_t)r[5],
                                       (int8_t)r[6], (int8_t)r[7], (int8_t)r[8], (int8_t)r[9], (int8_t)r[10], (uint8_t)r[11]};
        }
    }
    return have && idx >= 0 && idx < COIL_DAT_N ? &recs[idx] : NULL;
}

/* SHL30_01_CHAR_SET (shl30_01.c:40-47) */
static RrStatus chain_char_set(RrMachine *m, struct RrCoil *c, RrWork *w, int no)
{
    static int circle[32][4];
    static int have = -1;
    if (have < 0) have = parse_records("shl30_01", "shl30_01_circle[32][4]", 32, 4, &circle[0][0]);
    if (!have || no < 0 || no > 31) return rr_unknown("coil throw: shl30_01_circle not parsed");
    CalcVal ca[4] = {routine_run_val_work(w), calc_int(27), calc_int(1), calc_int(no)}, ign, adr;
    RrStatus st = routine_run_call_named(m, calc_sym("ef_char_set2"), ca, 4, &ign);
    if (st != RS_OK) return st;
    /* cg_adrs = &shl30_01_char, frame_box = frame_box_tbl + its frame_box_no:
       the values the head's own SHL30_01_CHAR_SET left (shl30_01.c:462) */
    int64_t fb;
    if (!calc_map_get(c->head->fields, calc_sym("cg_adrs"), &adr) || adr.kind != CV_OPAQUE || !rrv_get_int_dflt(c->head, "frame_box", &fb))
        return rr_unknown("coil throw: the head's collision record is unknown");
    calc_map_set(w->fields, calc_sym("cg_adrs"), adr);
    rrv_put_int(w, "frame_box", fb);
    volatile float r;
    r = (float)circle[no][0] * 1.6666666f; lputi(w, "rect[0]", (int16_t)r);
    r = (float)circle[no][1] * (1.0f * 2.142857f); lputi(w, "rect[1]", (int16_t)r);
    r = (float)circle[no][2] * 1.6666666f; lputi(w, "rect[2]", (int16_t)r);
    r = (float)circle[no][3] * (1.0f * 2.142857f); lputi(w, "rect[3]", (int16_t)r);
    return RS_OK;
}

/* shl30_01_dat_set, shl30_01.c:1626-1693 */
static RrStatus coil_dat_set(RrMachine *m, RrWork *head, const struct CoilDat *dat)
{
    RrWork *pl = m->fighter;
    int64_t dd, part_cnt;
    float px, py;
    if (get_work(head, "ef_w") != pl || !rrv_get_int_dflt(pl, "disp_dir", &dd) || !wgetf(m, pl, "pos.x", &px) || !wgetf(m, pl, "pos.y", &py) ||
        !lgeti(head, "part_cnt", &part_cnt))
        return rr_unknown("coil throw: dat_set state unknown");
    volatile float v0 = (float)dat->x * 1.6666666f, v1 = (float)dat->y * (1.0f * 2.142857f);
    lputi(head, "unk_0a", dat->no);
    lputi(head, "join_flag", dat->join_flag);
    int8_t cur = dat->aim_dir, limit = dat->aim_limit;
    uint8_t step = (uint8_t)dat->aim_step, accel = (uint8_t)dat->aim_acc;
    lputi(head, "turn_spd", dat->turn_spd);
    if (dd) {
        v0 = -v0; cur = (int8_t)-cur; step = (uint8_t)-step; accel = (uint8_t)-accel; limit = (int8_t)-limit;
    }
    lputf(head, "ofs_x", v0);
    lputf(head, "ofs_y", v1);
    volatile float sx = px + v0, sy = py + v1;
    lputf(head, "start_x", sx);
    lputf(head, "start_y", sy);
    CalcVal pr = routine_run_work_get(pl, calc_sym("prio"));
    if (calc_set_has(pl->poisoned, calc_sym("prio"))) rrv_poison(head, "prio");
    else { calc_set_discard(head->poisoned, calc_sym("prio")); calc_map_set(head->fields, calc_sym("prio"), pr); }
    RrWork *w = head;
    for (int i = 0; i <= (int8_t)part_cnt; i++) {
        if (!w || !is_head(w)) return rr_unknown("coil throw: the chain ends before its part count");
        lputi(w, "aim_dir", cur);
        cur = (int8_t)(cur + step);
        bool keep = (int8_t)step >= 0 ? (int8_t)(limit - cur) >= 0 : (int8_t)(limit - cur) < 0;
        if (!keep) cur = limit;
        step = (uint8_t)(step + accel);
        if (accel) {
            if ((int8_t)accel < 0) { if (!((int8_t)step > 0)) step = 1; }
            else if (!((int8_t)step < 0)) step = 0xff;
        }
        w = w->fx->behind;
    }
    return RS_OK;
}

/* The camera's X mode (scr.c:1271-1297, 1346-1363). */
static RrStatus coil_scr(RrMachine *m, struct RrCoil *c, const char *name, const CalcVal *args, size_t n)
{
    if (!strcmp(name, "scr_excep_clr") && n == 0) { c->x_mode = 0; return RS_OK; }
    if (!strcmp(name, "scr_excep_x_clr") && n == 0) { if (c->x_mode != 2) c->x_mode = 0; return RS_OK; }
    int64_t team;
    if (strcmp(name, "scr_excep_set") || n != 3 || args[0].kind != CV_WORK || args[0].u.work != m->fighter ||
        args[1].kind != CV_INT || args[2].kind != CV_INT || !rrv_get_int_zero(m->fighter, "team_no", &team))
        return rr_unknown("coil camera call %s unmodeled", name);
    if (team) return RS_OK;
    int64_t a = routine_run_wrap(args[1].u.i, 8, true);
    if (a != 13) c->x_mode = (int)a;
    return RS_OK;
}

/* shl30_01_catch_pos (shl30_01.c:1547-1589), the game's own routine. */
static RrStatus call_catch_pos(RrMachine *m, struct RrCoil *c, RrWork *w)
{
    CalcVal hw, ign;
    if (!calc_map_get(own(c->head)->local, calc_sym("hold_w"), &hw)) hw = calc_int(0);
    CalcVal a[4] = {routine_run_val_work(w), routine_run_val_local(routine_run_local_new(m->arena, own(w))), hw,
                    routine_run_val_work(m->fighter)};
    return routine_run_call(m, w, calc_sym("shl30_01_catch_pos"), a, 4, &ign);
}

/* The stick and buttons of this tick as Omega's routines read them. */
static void coil_keys(struct RrCoil *c, int tick, int64_t *sw_new, int64_t *sw_now)
{
    int32_t t = script_tick(c, tick);
    int64_t now = script_bits(c, t), last = script_bits(c, t - 1);
    if (c->assist) now = last = 0;
    *sw_now = now;
    *sw_new = now & ~last;
    if (c->turn_tick == tick) *sw_new = c->turn_lever;   /* coil_turn, s_pl30.c:1288 */
}

/* shl30_01_catch_set, shl30_01.c:1705-1718 */
static RrStatus coil_catch_set(RrMachine *m, struct RrCoil *c)
{
    int64_t cnt, sw_new, sw_now, k;
    if (!rrv_get_int_dflt(c->v.work, "catch_cnt", &cnt)) return rr_unknown("coil throw: the victim's catch count is unknown");
    if (cnt >= 1) return RS_OK;
    coil_keys(c, m->tick, &sw_new, &sw_now);
    if (!(sw_new & KEY_LEVER)) return RS_OK;
    if (sw_now & 0x0300) k = 0;          /* KEY_PUNCH */
    else if (sw_now & 0x0060) k = 1;     /* KEY_KICK */
    else return RS_OK;
    rrv_put_int(c->v.work, "catch_cnt", (uint8_t)(cnt + 2));
    plputi(m, "type", k);
    plputi(m, "lever", sw_new & 0xffff);
    plputi(m, "key_flag", 1);
    return RS_OK;
}

/* catch_damage (pl_dmg.c:2326-2332): catch_hit_set (2040-2058) over
   dm_data_set (346-425) and dm_gauge_add (709-741), Omega the attacker. */
static RrStatus coil_catch_damage(RrMachine *m, struct RrCoil *c)
{
    RrWork *f = m->fighter, *e = c->v.work;
    int64_t ano, vital, red, dm_hit_cnt, attr, team, combo_cnt;
    if (!rrv_get_int_dflt(e, "atck_no", &ano) || !rrv_get_int_dflt(e, "vital_new", &vital) || !rrv_get_int_dflt(e, "dm_hit_cnt", &dm_hit_cnt) ||
        !rrv_get_int_zero(f, "atck_attr", &attr) || !rrv_get_int_zero(f, "team_no", &team))
        return rr_unknown("coil slam: the victim's state is unknown");
    const HitData *hd = frame_data_hit(m->data, ano & 0x7f);
    if (!hd) return rr_unknown("coil slam hit data missing");
    int64_t kind = hd->damage_type & DM_NO_MASK;
    if ((hd->atck_kind & A_HYPER) || hd->damage < 0 || attr || kind == 9 || kind == 20 || (ano & 0x80))
        return rr_unknown("coil slam hit data outside the reviewed throw");
    rrv_put_work(e, "dm_at_w", f); rrv_put_int(e, "dm_atck_no", ano);
    rrv_put_int(e, "dm_kind", hd->damage_kind); rrv_put_int(e, "snap_partner", 0);
    if (team) rrv_poison(e, "assist_dm_cnt");
    int64_t dmg = hd->damage;
    if (dmg) dmg = dm_calc(hd, dm_hit_cnt, vital, dmg);
    c->tr.slam_damage = dmg;
    if (vital) {
        RrStatus st = red_set(e, dmg);
        if (st != RS_OK) return st;
        if (!rrv_get_int_dflt(e, "vital_red", &red)) return rr_unknown("coil victim red vitality unknown");
        if ((vital -= dmg) <= 0) {
            if (!(hd->hit_flag & NO_KO) && !c->sc.no_ko) return rr_unknown("coil slam KO lifecycle is not modeled");
            vital = 1; if (red <= 0) red = 1;
        }
        rrv_put_int(e, "vital_new", vital); rrv_put_int(e, "vital_red", red);
        if ((st = vital_disp(c, e, dmg)) != RS_OK) return st;
    }
    rrv_put_int(e, "dm_guard_type", hd->atck_kind); rrv_put_int(e, "dm_recover_time", hd->sandbag_time); rrv_put_int(e, "dm_down_time", hd->sleep_time);
    rrv_put_int(e, "dm_no", kind);
    if (hd->catch_ng_time) {
        rrv_put_int(e, "catch_ng_timer", hd->catch_ng_time & CATCH_NG_MASK); rrv_put_int(e, "dm_flag", 0);
        rrv_put_int(f, "catch_ng_timer", hd->catch_ng_time & CATCH_NG_MASK); rrv_put_int(f, "dm_flag", 0);   /* at_w is a player */
    }
    if (hd->piyo) rrv_poison(e, "stun_cnt");     /* stun_rnd_tbl[Rnd() & 31] */
    rrv_put_int(e, "dm_dir", hd->vector); rrv_put_int(e, "dm_lv", hd->power);
    rrv_put_int(e, "stun_reset_timer", 60);
    if (kind == 21) { rrv_put_int(e, "dm_no", 2); rrv_put_int(e, "ukemi_flag", 0); }
    if (hd->power < 11) rrv_put_int(e, "dm_lv", 11);
    /* dm_gauge_add */
    int64_t no = hd->shc & 63, gno;
    if (!no) {
        if ((hd->atck_kind & 0x40) || (hd->atck_kind & A_SPECIAL)) no = 8;
        else { if (!rrv_get_int_dflt(f, "gauge_no", &gno)) return rr_unknown("coil gauge rate unknown"); no = gno; }
    }
    RrStatus st;
    if (!(no & 0x80) && (st = gauge_add(c, e, 1, no)) != RS_OK) return st;
    if (!(hd->shc & 0x40)) {
        static const int8_t combo_tbl[12] = {32, 32, 30, 28, 16, 8, 4, 2, 1, 1, 1, 1};
        if (!rrv_get_int_zero(f, "combo_cnt", &combo_cnt)) return rr_unknown("coil combo count unknown");
        int64_t lv = combo_cnt > 10 ? 10 : combo_cnt;
        if (!(no = no * 32 >> 5)) no = 1;
        if (!(no = no * combo_tbl[lv] >> 5)) no = 1;
        if (!(no = no * 32 >> 5)) no = 1;  /* gauge_rate_tbl[0x30] */
        if ((st = pl_gauge_add(c, f, 0, no)) != RS_OK) return st;
    }
    return RS_OK;
}

/* shl30_01_catch_hold, shl30_01.c:1723-1747 */
static RrStatus coil_catch_hold(RrMachine *m, struct RrCoil *c, RrWork *head)
{
    RrWork *f = m->fighter, *e = c->v.work;
    int64_t key, level, lever, vital;
    if (!plgeti(m, "key_flag", &key)) return rr_unknown("coil slam: key flag unknown");
    if (!key) return RS_OK;
    plputi(m, "key_flag", 0);
    if (!plgeti(m, "level", &level) || !plgeti(m, "lever", &lever)) return rr_unknown("coil slam: the kept stick is unknown");
    int64_t k = 0;
    if (level < 10) {
        k = 1;
        if (lever & 0xc00) plputi(m, "lever", lever ^ 0xc00);
    }
    plputi(m, "turn", k);
    rrv_put_work(e, "dm_hit_w", f);
    rrv_put_int(e, "atck_no", 0x38);            /* pl30_at_coil_throw, pl30_def.h:30 */
    RrStatus st = coil_catch_damage(m, c);
    if (st != RS_OK) return st;
    if (!rrv_get_int_dflt(e, "vital_new", &vital)) return rr_unknown("coil slam: victim vitality unknown");
    if (vital) {
        /* land_dust_set: dust only */
        rrv_put_int(head, "routine_1", 3);
        rrv_put_int(f, "routine_2", 11);
        if (c->tr.slam_tick < 0) c->tr.slam_tick = m->tick;
    }
    return RS_OK;
}

/* The end shared by shl30_01_chase_0 (1115-1144) and shl30_01_chase_1
   (953-980): the kept button, the slam, or the throw that lets go. */
static RrStatus coil_throw_end(RrMachine *m, struct RrCoil *c, RrWork *head, RrWork *last)
{
    RrWork *f = m->fighter, *e = c->v.work;
    int64_t ld, hd, r1, team, pdir, level, part_cnt;
    RrStatus st = coil_catch_set(m, c);
    if (st != RS_OK) return st;
    if (!rrv_get_int_dflt(last, "dir", &ld) || !rrv_get_int_dflt(head, "dir", &hd)) return rr_unknown("coil throw: a part's direction is unknown");
    CalcVal hw;
    bool held = calc_map_get(own(head)->local, calc_sym("hold_w"), &hw) && hw.kind == CV_WORK;
    if ((uint8_t)ld != (uint8_t)hd) {
        float hy, gy;
        if (!held) return RS_OK;
        if (!wgetf(m, hw.u.work, "pos.y", &hy) || !wgetf(m, f, "ground_y", &gy)) return rr_unknown("coil throw: the hold's height is unknown");
        if (hy > gy) return RS_OK;
        /* down_se_req: sound only */
        if ((st = coil_catch_hold(m, c, head)) != RS_OK) return st;
        if (!rrv_get_int_dflt(head, "routine_1", &r1)) return rr_unknown("coil throw: head state unknown");
        if (r1 == 3) return RS_OK;      /* pl_voice_req: voice only */
    }
    if (!rrv_get_int_zero(f, "team_no", &team) || !rrv_get_int_dflt(f, "pl_dir", &pdir) || !plgeti(m, "level", &level) || !lgeti(head, "part_cnt", &part_cnt))
        return rr_unknown("coil throw: release state unknown");
    static const uint8_t hold_no[8] = {0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x00};   /* shl30_01_hold_no, shl30_01.c:70-72 */
    if (level / 2 > 7) return rr_unknown("coil throw: level beyond shl30_01_hold_no");
    rrv_put_work(e, "dm_hit_w", f);
    rrv_put_int(e, "catch_type", team ? 16 : 1);
    rrv_put_int(e, "pl_dir", pdir);
    rrv_put_int(e, "atck_no", hold_no[level / 2]);
    /* scr_excep_set(pl_w, 13, 6): the Y mode only */
    rrv_put_int(head, "routine_1", 2);
    lputi(head, "timer", (int16_t)(((uint8_t)part_cnt) << 8));
    lputi(head, "unk_0a", (uint8_t)hd);
    lputi(head, "wind_turn", 0);
    if (held) {
        rrv_put_int(hw.u.work, "routine_0", 2);
        calc_map_set(own(head)->local, calc_sym("hold_w"), calc_int(0));
    }
    return RS_OK;
}

/* shl30_01_chase_0, shl30_01.c:1008-1145 */
static RrStatus coil_chase_0(RrMachine *m, struct RrCoil *c, RrWork *head)
{
    RrWork *f = m->fighter;
    int64_t cgt, part_cnt, turn_spd, join, unk;
    rrv_put_int(f, "catch_ng_timer", 3); rrv_put_int(f, "sp_ng_timer", 3);
    if (!rrv_get_int_dflt(f, "cg_type", &cgt)) return rr_unknown("coil throw: Omega's animation code is unknown");
    if ((int8_t)cgt >= 0) {
        const struct CoilDat *dat = coil_dat((int8_t)cgt);
        if (!dat) return rr_unknown("coil throw: animation code %lld beyond shl30_01_dat", (long long)cgt);
        c->dat = dat;
        RrStatus st = coil_dat_set(m, head, dat);
        if (st != RS_OK) return st;
        if (dat->no >= 0 && c->x_mode != 2) c->x_mode = 0;   /* scr_excep_x_clr */
    }
    if (!lgeti(head, "part_cnt", &part_cnt) || !lgeti(head, "turn_spd", &turn_spd) || !lgeti(head, "join_flag", &join))
        return rr_unknown("coil throw: chain state unknown");
    RrWork *w = head, *last = NULL;
    for (int i = 0; i <= (int8_t)part_cnt; i++) {
        int64_t aim, dir;
        if (!w || !is_head(w)) return rr_unknown("coil throw: the chain ends before its part count");
        if (!lgeti(w, "aim_dir", &aim) || !rrv_get_int_dflt(w, "dir", &dir)) return rr_unknown("coil throw: a part's direction is unknown");
        uint8_t tgt = (uint8_t)aim, diff = (uint8_t)dir, cur = diff;
        int turn = (int8_t)turn_spd;
        diff = (uint8_t)(diff - tgt);
        if (diff) {
            if ((int8_t)diff < 0) {
                turn = -turn;
                if ((uint8_t)turn > diff) { cur = (uint8_t)(cur + (int8_t)turn_spd); tgt = cur; }
            } else if ((uint8_t)turn < diff) { cur = (uint8_t)(cur - turn); tgt = cur; }
        }
        rrv_put_int(w, "dir", tgt);
        RrStatus st = chain_char_set(m, c, w, ((tgt + 4) & 0xf8) / 8);
        if (st != RS_OK) return st;
        int64_t r2, r3;
        if (!lgeti(w, "rect[2]", &r2) || !lgeti(w, "rect[3]", &r3)) return rr_unknown("coil throw: part size unknown");
        volatile float x, y;
        if (!i) {
            float sx, sy;
            if (!lgetf(w, "start_x", &sx) || !lgetf(w, "start_y", &sy)) return rr_unknown("coil throw: chain start unknown");
            x = sx; y = sy;
            if (join) { x = x - (float)r2; y = y + (float)r3; }
        } else {
            RrWork *bw = w->fx->before;
            float bx, by;
            int64_t b0, b1;
            if (!bw || !wgetf(m, bw, "pos.x", &bx) || !wgetf(m, bw, "pos.y", &by) || !lgeti(bw, "rect[0]", &b0) || !lgeti(bw, "rect[1]", &b1))
                return rr_unknown("coil throw: the part before is unknown");
            x = bx + (float)b0; x = x - (float)r2;
            y = by - (float)b1; y = y + (float)r3;
        }
        lputf(w, "old_x", x);
        if ((st = rrf_fset(m, w, "pos.x", calc_f32(x))) != RS_OK || (st = rrf_fset(m, w, "pos.y", calc_f32(y))) != RS_OK) return st;
        rrv_put_int(w, "disp_flag", 1);
        last = w;
        w = w->fx->behind;
    }
    RrStatus st = call_catch_pos(m, c, last);
    if (st != RS_OK) return st;
    float lx, ox;
    if (!wgetf(m, last, "pos.x", &lx) || !lgetf(last, "old_x", &ox)) return rr_unknown("coil throw: the last part is unknown");
    volatile float d = lx - ox;
    if (d != 0) {                                                   /* 1104-1114: catch_pos_set pushed the part off a wall */
        float px;
        if (!wgetf(m, f, "pos.x", &px)) return rr_unknown("coil throw: Omega's X is unknown");
        volatile float nx = px + d;
        if ((st = rrf_fset(m, f, "pos.x", calc_f32(nx))) != RS_OK) return st;
        RrWork *bw = head;
        for (int i = 0; i < (int8_t)part_cnt; i++) {
            float bx;
            if (!bw || !wgetf(m, bw, "pos.x", &bx)) return rr_unknown("coil throw: a part's X is unknown");
            nx = bx + d;
            if ((st = rrf_fset(m, bw, "pos.x", calc_f32(nx))) != RS_OK) return st;
            bw = bw->fx->behind;
        }
    }
    if (!lgeti(head, "unk_0a", &unk)) return rr_unknown("coil throw: record number unknown");
    if (!unk) return RS_OK;
    return coil_throw_end(m, c, head, last);
}

static void copy_prio(RrWork *dst, RrWork *src)
{
    CalcSym s = calc_sym("prio");
    if (calc_set_has(src->poisoned, s)) { rrv_poison(dst, "prio"); return; }
    calc_set_discard(dst->poisoned, s);
    calc_map_set(dst->fields, s, routine_run_work_get(src, s));
}

/* shl30_01_pos, shl30_01.c:1595-1621 */
static RrStatus coil_pos(RrMachine *m, struct RrCoil *c, RrWork *head, const struct CoilDat *dat)
{
    RrWork *pl = m->fighter;
    int64_t dd, r2, r3;
    float px, py;
    if (get_work(head, "ef_w") != pl || !rrv_get_int_dflt(pl, "disp_dir", &dd) || !wgetf(m, pl, "pos.x", &px) || !wgetf(m, pl, "pos.y", &py))
        return rr_unknown("coil throw: path state unknown");
    volatile float v0 = (float)dat->x * 1.6666666f, v1;
    uint8_t dir = dat->dir;
    if (dd) { v0 = -v0; dir = (uint8_t)-dir; }
    rrv_put_int(head, "dir", dir);
    lputf(head, "ofs_x", v0);
    v1 = (float)dat->y * (1.0f * 2.142857f);
    lputf(head, "ofs_y", v1);
    v0 = px + v0; v1 = py + v1;
    lputf(head, "start_x", v0);
    lputf(head, "start_y", v1);
    RrStatus st = chain_char_set(m, c, head, ((dir + 4) & 0xf8) / 8);
    if (st != RS_OK) return st;
    if (!lgeti(head, "rect[2]", &r2) || !lgeti(head, "rect[3]", &r3)) return rr_unknown("coil throw: head size unknown");
    if (dat->join_flag) { v0 = v0 - (float)r2; v1 = v1 + (float)r3; }
    lputf(head, "old_x", v0);
    if ((st = rrf_fset(m, head, "pos.x", calc_f32(v0))) != RS_OK || (st = rrf_fset(m, head, "pos.y", calc_f32(v1))) != RS_OK) return st;
    copy_prio(head, pl);
    return RS_OK;
}

/* shl30_01_link, shl30_01.c:986-1002 */
static RrStatus coil_link(RrMachine *m, struct RrCoil *c, RrWork *w, uint8_t dir)
{
    rrv_put_int(w, "dir", dir);
    RrStatus st = chain_char_set(m, c, w, ((dir + 4) & 0xf8) / 8);
    if (st != RS_OK) return st;
    RrWork *bw = w->fx->before;
    float bx, by;
    int64_t b0, b1, r2, r3;
    if (!bw || !is_head(bw) || !wgetf(m, bw, "pos.x", &bx) || !wgetf(m, bw, "pos.y", &by) || !lgeti(bw, "rect[0]", &b0) ||
        !lgeti(bw, "rect[1]", &b1) || !lgeti(w, "rect[2]", &r2) || !lgeti(w, "rect[3]", &r3))
        return rr_unknown("coil throw: the part before is unknown");
    volatile float x, y;
    x = bx + (float)b0; x = x - (float)r2;
    y = by - (float)b1; y = y + (float)r3;
    lputf(w, "old_x", x);
    if ((st = rrf_fset(m, w, "pos.x", calc_f32(x))) != RS_OK || (st = rrf_fset(m, w, "pos.y", calc_f32(y))) != RS_OK) return st;
    copy_prio(w, bw);
    rrv_put_int(w, "disp_flag", 1);
    return RS_OK;
}

/* caldir_pos_256 (o_sub1.c:198-201) over nlAtan256 (libnaomi/nlmatha.src:11-65):
   the table and octants of routine_run_float_eval.c's reviewed aim. */
static bool coil_caldir(float fx, float fy, float tx, float ty, uint8_t *out)
{
    static const uint8_t atan_table[129] = {
        0,0,1,1,1,2,2,2,3,3,3,3,4,4,4,5,
        5,5,6,6,6,7,7,7,8,8,8,8,9,9,9,10,
        10,10,11,11,11,11,12,12,12,13,13,13,13,14,14,14,
        15,15,15,15,16,16,16,17,17,17,17,18,18,18,18,19,
        19,19,19,20,20,20,20,21,21,21,21,22,22,22,22,23,
        23,23,23,23,24,24,24,24,25,25,25,25,25,26,26,26,
        26,26,27,27,27,27,27,28,28,28,28,28,29,29,29,29,
        29,29,30,30,30,30,30,31,31,31,31,31,31,32,32,32,32
    };
    static const uint16_t octant[8] = {0x0000, 0x0101, 0x0081, 0x0080, 0x0201, 0x0100, 0x0180, 0x0181};
    volatile float x = tx - fx, y = ty - fy;
    if (!isfinite(x) || !isfinite(y) || (x == 0.0f && y == 0.0f)) return false;
    unsigned oct = (y < 0.0f ? 4u : 0u) | (x < 0.0f ? 1u : 0u);
    float ax = fabsf(x), ay = fabsf(y);
    if (ay > ax) { float t = ax; ax = ay; ay = t; oct |= 2; }
    unsigned i = (unsigned)fmaf(128.0f, ay / ax, 0.5f);
    if (i > 128) return false;
    unsigned o = octant[oct];
    int angle = (int)(o >> 1) + (o & 1 ? -(int)atan_table[i] : (int)atan_table[i]);
    *out = (uint8_t)((64 - angle) & 255);
    return true;
}

/* The wall shift after shl30_01_catch_pos (shl30_01.c:905-914, 943-952). */
static RrStatus coil_shift(RrMachine *m, RrWork *head, RrWork *last, int64_t part_cnt)
{
    RrWork *f = m->fighter;
    float lx, ox, px;
    RrStatus st;
    if (!wgetf(m, last, "pos.x", &lx) || !lgetf(last, "old_x", &ox)) return rr_unknown("coil throw: the last part is unknown");
    volatile float d = lx - ox;
    if (d == 0) return RS_OK;
    if (!wgetf(m, f, "pos.x", &px)) return rr_unknown("coil throw: Omega's X is unknown");
    volatile float nx = px + d;
    if ((st = rrf_fset(m, f, "pos.x", calc_f32(nx))) != RS_OK) return st;
    RrWork *bw = head;
    for (int i = 0; i < (int8_t)part_cnt; i++) {
        float bx;
        if (!bw || !wgetf(m, bw, "pos.x", &bx)) return rr_unknown("coil throw: a part's X is unknown");
        nx = bx + d;
        if ((st = rrf_fset(m, bw, "pos.x", calc_f32(nx))) != RS_OK) return st;
        bw = bw->fx->behind;
    }
    return RS_OK;
}

/* shl30_01_chase_1, shl30_01.c:852-981 */
static RrStatus coil_chase_1(RrMachine *m, struct RrCoil *c, RrWork *head)
{
    RrWork *f = m->fighter, *e = c->v.work;
    int64_t cgt, part_cnt, dd, hdir;
    RrStatus st;
    const struct CoilDat *dat;
    if (!rrv_get_int_dflt(f, "cg_type", &cgt) || !rrv_get_int_dflt(f, "disp_dir", &dd)) return rr_unknown("coil throw: Omega's animation code is unknown");
    if ((int8_t)cgt >= 0) {
        dat = coil_dat((int8_t)cgt);
        if (!dat) return rr_unknown("coil throw: animation code %lld beyond shl30_01_dat", (long long)cgt);
        c->dat = dat;
        if (dat->no < 0) { if (c->x_mode != 2) c->x_mode = 0; }      /* scr_excep_x_clr */
        else {
            if ((st = coil_pos(m, c, head, dat)) != RS_OK) return st;
            rrv_put_int(head, "disp_flag", 1);
            if (!lgeti(head, "part_cnt", &part_cnt) || !rrv_get_int_dflt(head, "dir", &hdir)) return rr_unknown("coil throw: chain state unknown");
            RrWork *w = head;
            for (int i = 0; i < (int8_t)part_cnt; i++) {
                float wx, wy, ex, ey;
                int64_t r0, r1, wd;
                if (!wgetf(m, w, "pos.x", &wx) || !wgetf(m, w, "pos.y", &wy) || !lgeti(w, "rect[0]", &r0) || !lgeti(w, "rect[1]", &r1) ||
                    !rrv_get_int_dflt(w, "dir", &wd))
                    return rr_unknown("coil throw: a part is unknown");
                if (!wgetf(m, e, "pos.x", &ex) || !wgetf(m, e, "pos.y", &ey)) return rr_unknown("coil throw: Ryu's place is unknown");
                volatile float px = wx + (float)r0, py = wy - (float)r1;
                uint8_t tgt, cur = (uint8_t)wd, diff, back, lim;
                if (!coil_caldir(px, py, ex, ey, &tgt)) return rr_unknown("coil throw: a part aims at its own place");
                diff = (uint8_t)(cur - tgt);
                if (diff) {
                    if (!dd) { if (diff > 12) tgt = (uint8_t)(cur + 244); }
                    else if (diff < 244) tgt = (uint8_t)(cur + 12);
                }
                back = (uint8_t)(hdir + 0x80);
                lim = back;
                if (dd) lim = (uint8_t)(lim + 0x80);
                if ((int8_t)(lim - tgt) >= 0) tgt = back;
                w = w->fx->behind;
                if (!w || !is_head(w)) return rr_unknown("coil throw: the chain ends before its part count");
                if ((st = coil_link(m, c, w, tgt)) != RS_OK) return st;
            }
            if ((st = call_catch_pos(m, c, w)) != RS_OK) return st;
            return coil_shift(m, head, w, part_cnt);
        }
    } else dat = c->dat;
    if (!dat) return rr_unknown("coil throw: no path record was kept");
    rrv_put_int(f, "cg_type", -1);
    if ((st = coil_pos(m, c, head, dat)) != RS_OK) return st;
    rrv_put_int(head, "disp_flag", 1);
    if (!lgeti(head, "part_cnt", &part_cnt) || !rrv_get_int_dflt(head, "dir", &hdir)) return rr_unknown("coil throw: chain state unknown");
    RrWork *w = head;
    for (int i = 0; i < (int8_t)part_cnt; i++) {
        int64_t wd;
        w = w->fx->behind;
        if (!w || !is_head(w) || !rrv_get_int_dflt(w, "dir", &wd)) return rr_unknown("coil throw: the chain ends before its part count");
        uint8_t tgt = (uint8_t)hdir, cur = (uint8_t)wd;
        if (dd) { if ((uint8_t)(cur - tgt) > 17) tgt = (uint8_t)(cur + 239); }
        else if ((uint8_t)(tgt - cur) > 17) tgt = (uint8_t)(cur + 17);
        if ((st = coil_link(m, c, w, tgt)) != RS_OK) return st;
    }
    if ((st = call_catch_pos(m, c, w)) != RS_OK) return st;
    if ((st = coil_shift(m, head, w, part_cnt)) != RS_OK) return st;
    return coil_throw_end(m, c, head, w);
}

/* shl30_01_enter_1, shl30_01.c:835-842 */
static RrStatus coil_enter_1(RrMachine *m, struct RrCoil *c, RrWork *head)
{
    RrWork *f = m->fighter, *e = c->v.work;
    float ey, py;
    if (!wgetf(m, e, "pos.y", &ey) || !wgetf(m, f, "pos.y", &py)) return rr_unknown("coil throw: a fighter's height is unknown");
    volatile float top = py + 65.0f * 2.142857f;
    if (ey > top) {
        RrStatus st = rrf_fset(m, e, "pos.y", calc_f32(py));
        if (st != RS_OK) return st;
    }
    rrv_put_int(f, "catch_ng_timer", 3); rrv_put_int(f, "sp_ng_timer", 3);          /* shl30_01_head_throw, 829-830 */
    return coil_chase_1(m, c, head);
}

RrStatus rr_coil_throw(RrMachine *m, const char *name, const CalcVal *args, size_t n, CalcVal *out)
{
    struct RrCoil *c = m->preview_coil;
    RrWork *f = m->fighter;
    *out = calc_none();
    if (!c || !c->captured || c->released || n != 2 || args[0].kind != CV_WORK || args[0].u.work != c->head ||
        get_work(c->head, "master_w") != f)
        return rr_unknown("coil throw outside the captured head");
    RrWork *head = c->head;
    int64_t type;
    if (!rrv_get_int_zero(f, "type", &type)) return rr_unknown("coil throw: Omega's throw type is unknown");
    if (!strcmp(name, "shl30_01_head_throw_set")) {
        rrv_put_int(head, "routine_1", 4);                                  /* 817 */
        if (c->tr.throw_tick < 0) c->tr.throw_tick = m->tick;
        if (type == 0) return coil_chase_0(m, c, head);
        if (type == 1) return coil_enter_1(m, c, head);
        return rr_unknown("coil throw: type %lld is not modeled", (long long)type);
    }
    rrv_put_int(f, "catch_ng_timer", 3); rrv_put_int(f, "sp_ng_timer", 3);          /* 829-830 */
    if (type == 0) return coil_chase_0(m, c, head);
    if (type == 1) return coil_chase_1(m, c, head);
    return rr_unknown("coil throw: type %lld is not modeled", (long long)type);
}

RrStatus rr_coil_finish(RrMachine *m)
{
    struct RrCoil *c = m->preview_coil;
    if (!c) return RS_OK;
    if (!c->contact) return rr_unknown("coil capture: the head never reached Ryu");
    if (!c->captured) return rr_unknown("coil capture: the head struck Ryu but did not take him");
    if (!c->released) return rr_unknown("coil capture: Ryu was never released");
    /* shl30_01_end frees the head and its 14 links (shl30_01.c:1522-1535) and
       sends the hold work home (routine_0 = 2); none may outlive the move. */
    if (!m->fx) return rr_unknown("coil capture: no effect lists");
    for (int k = 0; k <= RRX_W_DM; k++)
        for (RrWork *w = m->fx->top[k]; w; w = w->fx->behind)
            if (w->fx->linked && (!strcmp(w->fx->stem, "shl30_01") || !strcmp(w->fx->stem, "shl30_02")))
                return rr_unknown("coil capture: the chain outlives the move (%s)", w->fx->stem);
    c->tr.omega_gauge = c->gauge[0]; c->tr.omega_level = c->level[0];
    c->tr.victim_gauge = c->gauge[1]; c->tr.victim_level = c->level[1];
    int64_t v;
    c->tr.omega_vital = rrv_get_int_dflt(m->fighter, "vital_new", &v) ? v : -1;
    c->tr.omega_red = rrv_get_int_dflt(m->fighter, "vital_red", &v) ? v : -1;
    if (c->sc.trace) *c->sc.trace = c->tr;
    return RS_OK;
}

bool rr_coil_key_set(RrMachine *m, RrWork *w, const char *name, CalcVal v)
{
    struct RrCoil *c = m->preview_coil;
    if (!c || w != m->fighter || strcmp(name, "pl_sw_new") || v.kind != CV_INT || !m->cur_func ||
        (strcmp(m->cur_func, "coil_turn") && strcmp(m->cur_func, "jcoil_turn")))
        return false;
    c->turn_tick = m->tick;
    c->turn_lever = v.u.i & 0xffff;
    return true;
}
