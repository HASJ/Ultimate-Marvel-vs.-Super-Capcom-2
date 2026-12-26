/* Cammy's Killer Bee Assault against a living Ryu: see routine_run_bee.h.
 *
 * Frame order (src/all_move.c:15-53, src/pl_tag.c:184-223, src/hit.c:38-46): pl_list_set builds the move list starting
 * with side game_timer0 & 1 (a caught player goes to the second list), the players move, pl_push_ck, the effect lists,
 * scr_move, then the hit check. Cammy's routine is interpreted by the machine; everything of Ryu's and the camera is
 * here, from the lines cited at each function.
 *
 * The opponent is a dummy: he never guards, holds no direction and presses nothing, so he cannot tech the knock-up or
 * break the hold (catch_no 0xc6 forbids the break anyway). His reactions modeled are the ones this move causes: the
 * knock-up of dm_buttobi_ng, the hold and the slam. Anything else (a KO, a stun, another reaction number, lying down
 * before the capture, getting up before the move ends) makes the run unknown.
 *
 * Rnd() in killerbee_dir_ck is the preview's fixed 1 (routine_run_machine.c); the game draws it at random, so a real
 * pass bounces along other angles. tests/test_preview_bee.c feeds the four values of a measured pass and gets the
 * game's positions on every frame.
 *
 * Unmodeled victim side (the throw model's precedent): hit marks, the throw spark (nage_hit_set), wall and landing dust,
 * the slam's quake (it moves only the eye's height, after the last read of it), sounds and voices, colours, the combo
 * counter display and damage scaling (vital is a floor: 200 minus the hit data's damage). pl_push_ck never acts in the
 * route (rr_bee_after refuses the run if it would). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "char_props.h"
#include "code_timing.h"
#include "engine_values.h"
#include "frame_data.h"
#include "routine_run_bee.h"
#include "routine_run_contact.h"
#include "routine_run_float.h"
#include "routine_run_priv.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"

#define DX RR_VICTIM_DOT_X
#define DY RR_VICTIM_DOT_Y
/* src/hyper_ef.c:68-89: the flash effect counts 44 down to -1 after its own first pass, all with the game stopped. */
#define BEE_FLASH_FRAMES 45
#define RR_BEE_RND 8

typedef struct RrBee {
    RrVictim v;
    int parity;
    int32_t frames;      /* passes the game has run since the move's first one (game_timer0's advance) */
    bool flashed;
    /* scr_work (src/scr.c) */
    float eye_x, goal_x, eye_now_y, eye_y, goal_y, center_y;
    int x_mode, y_mode;
    float top_f, top_r;  /* DOT_Y(size_top), src/chrdef.c pl_size_tbl */
    bool moved;          /* he has run his move on this pass */
    int rnd[RR_BEE_RND], rnd_n, rnd_at; /* tests only: the values Rnd() returns in killerbee_dir_ck */
    RrBeeFacts f;
} RrBee;

static int bee_parity_next, bee_rnd_next[RR_BEE_RND], bee_rnd_next_n;
void rr_bee_parity_set(int parity) { bee_parity_next = parity & 1; }
void rr_bee_rnd_set(const int *seq, int n)
{
    bee_rnd_next_n = n < 0 ? 0 : n > RR_BEE_RND ? RR_BEE_RND : n;
    for (int i = 0; i < bee_rnd_next_n; i++) bee_rnd_next[i] = seq[i];
}

/* ---- scenario ---- */

bool rr_bee_scenario(const RrRunOpts *o, const FdPlDatCharData *data, const char *entry)
{
    return o->preview && o->preview_fresh_entry && o->airborne == 0 && data && data->char_id == 0x24 && o->has_facing &&
           (o->facing == 0 || o->facing == 1) && entry && !strcmp(entry, "sp_killerbee") && !o->assist_init &&
           !o->preview_corner_whiff && !o->preview_throw_opponent && !o->preview_combo;
}

static RrStatus bee_sync(RrMachine *m, RrBee *g)
{
    RrWork *w = g->v.work;
    RrStatus st = rrf_fset(m, w, "pos.x", calc_f32(g->v.x));
    if (st == RS_OK) st = rrf_fset(m, w, "pos.y", calc_f32(g->v.y));
    if (st == RS_OK) st = rrf_fset(m, w, "spd.x", calc_f32(g->v.spx));
    if (st == RS_OK) st = rrf_fset(m, w, "spd.y", calc_f32(g->v.spy));
    rrv_sync_fields(&g->v);
    rrv_put_int(w, "dm_flag", g->v.dm_flag);
    rrv_put_int(w, "catch_type", g->v.catch_type);
    rrv_put_int(w, "atck_no", g->v.atck_no);
    return st;
}

RrStatus rr_bee_setup(RrMachine *m, const RrRunOpts *opts, const char *entry)
{
    (void)entry;
    RrBee *g = calc_arena_alloc(m->arena, sizeof *g);
    memset(g, 0, sizeof *g);
    m->bee = g;
    g->parity = bee_parity_next;
    bee_parity_next = 0;
    g->rnd_n = bee_rnd_next_n;
    memcpy(g->rnd, bee_rnd_next, sizeof g->rnd);
    bee_rnd_next_n = 0;
    g->f.present = true;
    g->f.parity = g->parity;
    g->f.flash_tick = g->f.catch_tick = g->f.slam_tick = g->f.land_tick = g->f.fighter_end = -1;
    for (int i = 0; i < RR_BEE_HITS; i++) g->f.hit_tick[i] = g->f.hit_atck[i] = -1;
    RrStatus st = rrv_load_ryu(m, &g->v, "Killer Bee Assault requires Ryu's collision data");
    if (st == RS_OK)
        st = rrv_check_idle_loop(&g->v, RRV_IDLE_CONST_BOX | RRV_IDLE_LOOP_BACK, "Killer Bee Assault");
    if (st == RS_OK) st = rrv_load_grips(&g->v, 0x24, "Killer Bee Assault");
    g->v.ctr = 0; /* Bee leaves the idle clock stopped before the first hit. */
    if (st != RS_OK) return st;
    CharPropsInts body = {0};
    SrcPatchErr be = {0};
    bool ok = char_props_table_values(m->preview_source_root, "src/chrdef.c", "pl_size_tbl", &body, &be) &&
              body.n == 59 * 4 && body.v[0x24 * 4] >= 0 && body.v[0x24 * 4] <= 255 && body.v[0] >= 0 && body.v[0] <= 255;
    if (ok) {
        g->top_f = (float)body.v[0x24 * 4] * DY;
        g->top_r = (float)body.v[0] * DY;
    }
    VEC_FREE(&body);
    src_patch_err_free(&be);
    if (!ok) return rr_unknown("Killer Bee Assault requires the body heights of pl_size_tbl");
    st = rrv_load_dm_tables(m, &g->v, 0x24, true, "Killer Bee Assault");
    if (st != RS_OK) return st;
    /* Round opening (src/pl_data_tbl.c:150-152): 128 dots each side of the stage centre, the camera at rest. */
    float fx = (opts->facing ? -128.0f : 128.0f) * DX;
    g->eye_x = g->goal_x = 0.0f;
    g->eye_now_y = g->eye_y = g->goal_y = 95.0f;
    g->center_y = g->eye_y + 98.4f;
    g->v.x = -fx;
    g->v.y = 0.0f;
    g->v.r1 = RRV_PL_NORM;
    g->v.stance = RRV_ST_STAND;
    g->v.pl_dir = g->v.disp_dir = (int)(opts->facing ^ 1);
    g->v.dm_flag = 0x80;
    g->v.vital = ENGINE_VITAL_MAX;
    RrWork *w = routine_run_work_new(m->arena, calc_sym("bee_rival"), NULL);
    VEC_PUSH(&m->works, w);
    g->v.work = w;
    rrv_put_int(w, "pl_type", 0);
    rrv_put_int(w, "pl_no", 1);
    rrv_put_int(w, "team_no", 0);
    rrv_put_int(w, "chain_no", 0);
    rrv_put_int(w, "be_flag", 1);
    rrv_put_int(w, "catch_type", 0);
    rrv_put_int(w, "atck_no", 0);
    const char *zero[] = {"pos.z", "ground_y", "acc.x", "acc.y"};
    for (size_t i = 0; st == RS_OK && i < 4; i++) st = rrf_fset(m, w, zero[i], calc_f32(0.0f));
    const char *one[] = {"scale.x", "scale.y", "scale.z"};
    for (size_t i = 0; st == RS_OK && i < 3; i++) st = rrf_fset(m, w, one[i], calc_f32(1.0f));
    if (st == RS_OK) st = bee_sync(m, g);
    RrWork *f = m->fighter;
    if (st == RS_OK) st = rrf_fset(m, f, "pos.x", calc_f32(fx));
    const char *fz[] = {"pos.y", "pos.z", "ground_y"};
    for (size_t i = 0; st == RS_OK && i < 3; i++) st = rrf_fset(m, f, fz[i], calc_f32(0.0f));
    for (size_t i = 0; st == RS_OK && i < 3; i++) st = rrf_fset(m, f, one[i], calc_f32(1.0f));
    if (st != RS_OK) return st;
    /* The point fighter of side 0 in a fresh round, a human with no direction held. */
    const char *fzero[] = {"pl_no", "team_no", "team_type", "cpu_flag", "pl_new_lvbt", "hit_flag", "wall_flag",
                           "combo_cnt", "hit_stop", "push_ng_timer", "wall_ng_timer", "wall_wide_timer", "fly_flag"};
    for (size_t i = 0; i < sizeof fzero / sizeof *fzero; i++) rrv_put_int(f, fzero[i], 0);
    rrv_put_work(f, "target_w", w);
    return RS_OK;
}

float rr_bee_eye_x(const RrMachine *m) { return m->bee ? m->bee->eye_x : 0.0f; }
float rr_bee_center_y(const RrMachine *m) { return m->bee ? m->bee->center_y : 95.0f + 98.4f; }

void rr_bee_result(const RrMachine *m, RrBeeFacts *out)
{
    if (m->bee) *out = m->bee->f;
}

/* ---- the camera (src/scr.c:461-474, 1377-1421) ---- */

static void cam_y_follow(RrBee *g, float top)
{
    /* scr_y_pl1 / scr_y_pl2 (scr.c:970-1024), scr_y_limit, scr_eye_yz_set(0, 4) */
    rrv_cam_y_follow(top, true, &g->goal_y, &g->eye_now_y);
    g->eye_y = g->eye_now_y;
}

static RrStatus bee_camera(RrMachine *m, RrBee *g, bool stop)
{
    float fy;
    int64_t fr1;
    if (!rrv_get_float(m, m->fighter, "pos.y", &fy) || !rrv_get_int(m->fighter, "routine_1", &fr1))
        return rr_unknown("Killer Bee Assault camera needs the fighter's height and state");
    int ym = stop ? 10 : g->y_mode; /* pl_sub.c:1575 hyper_stop_set */
    if (g->x_mode != 1 && g->x_mode != 0) return rr_unknown("Killer Bee Assault camera x mode %d is not modeled", g->x_mode);
    if (g->x_mode == 0 && !stop) { /* scr_x_normal (scr.c:842-867), scr_x_limit, scr_eye_x_set(0, 8) */
        float p1, p2 = g->v.x;
        if (!rrv_get_float(m, m->fighter, "pos.x", &p1)) return rr_unknown("Killer Bee Assault camera needs the fighter's position");
        rrv_cam_x_normal(p1, p2, &g->goal_x, &g->eye_x);
    }
    switch (ym) {
    case 1: /* scr_y_stop: the eye stays */
        break;
    case 3:
    case 10: /* scr_y_stop_pl: the side that stops the game is the fighter's */
        cam_y_follow(g, fy + g->top_f);
        break;
    case 8: /* scr_y_dm */
        if (fr1 == RRV_PL_DAMAGE) cam_y_follow(g, fy + g->top_f);
        else cam_y_follow(g, g->v.y + g->top_r);
        break;
    case 0: { /* scr_y_normal */
        float h1 = fy + g->top_f, h2 = g->v.y + g->top_r;
        cam_y_follow(g, h1 > h2 ? h1 : h2);
        break;
    }
    default:
        return rr_unknown("Killer Bee Assault camera y mode %d is not modeled", ym);
    }
    g->center_y = g->eye_y + 98.4f; /* scr_edge_set */
    return RS_OK;
}

/* ---- the engine calls ---- */

RrStatus rr_bee_call(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    RrBee *g = m->bee;
    *handled = false;
    if (!g) return RS_OK;
    /* src/pl_act.c: it differs from pl_sp_catch_ck only when a teammate has hit the opponent, and there is none here */
    if (!strcmp(name, "pl_sp_catch_team_ck")) name = "pl_sp_catch_ck";
    if (!strcmp(name, "scr_excep_set") && n == 3) {
        /* scr.c:1346-1363 for the point fighter (team_no 0); 13 leaves a mode alone, 0 is the fight's own */
        if (args[0].kind != CV_WORK || args[0].u.work != m->fighter || args[1].kind != CV_INT || args[2].kind != CV_INT)
            return rr_unknown("scr_excep_set with arguments the Killer Bee Assault run does not hold");
        if (args[1].u.i != 13) g->x_mode = (int)args[1].u.i;
        if (args[2].u.i != 13) g->y_mode = (int)args[2].u.i;
        *handled = true;
        *out = calc_none();
        return RS_OK;
    }
    if (!strcmp(name, "pl_combo_on_ck") && n == 1 && args[0].kind == CV_WORK && args[0].u.work == m->fighter) {
        /* src/pl_tag.c: the fighter is the point here, never tagged out, so her own count answers */
        int64_t cnt;
        if (!rrv_get_int(m->fighter, "combo_cnt", &cnt)) return rr_unknown("pl_combo_on_ck: the fighter's combo_cnt is unknown");
        *handled = true;
        *out = calc_int(cnt != 0);
        return RS_OK;
    }
    if (!strcmp(name, "pl_sp_catch_ck") && n == 1 && args[0].kind == CV_WORK && args[0].u.work == m->fighter) {
        /* pl_act.c:777-794 with the fighter as the attacker */
        int64_t hf, fr1;
        if (!rrv_get_int(m->fighter, "hit_flag", &hf) || !rrv_get_int(m->fighter, "routine_1", &fr1))
            return rr_unknown("pl_sp_catch_ck: the fighter's hit_flag or state is unknown");
        bool ok = (hf & 0x80) && !(hf & (0x01 | 0x10)) && g->v.stance != RRV_ST_DOWN && g->v.vital > 0 && g->v.r1 == RRV_PL_DAMAGE &&
                  fr1 != RRV_PL_CAUGHT && fr1 != RRV_PL_CATCH;
        *handled = true;
        *out = calc_int(ok);
        return RS_OK;
    }
    if (!strcmp(name, "pl_sp_catch_set") && n == 2 && args[0].kind == CV_WORK && args[0].u.work == m->fighter) {
        /* pl_act.c:666-692 */
        RrWork *f = m->fighter;
        int64_t cno;
        if (args[1].kind != CV_WORK || args[1].u.work != g->v.work || g->v.r1 != RRV_PL_DAMAGE || !rrv_get_int(f, "catch_no", &cno))
            return rr_unknown("pl_sp_catch_set outside the Killer Bee Assault capture");
        rrv_put_work(f, "catch_w", g->v.work);
        rrv_put_int(f, "catch_flag", 1);
        rrv_put_int(f, "catch_ng_timer", 2);
        rrv_put_int(f, "push_ng_timer", 2);
        rrv_put_work(g->v.work, "catch_w", f);
        rrv_put_int(g->v.work, "catch_no", cno);
        g->v.r1 = RRV_PL_CAUGHT;
        g->v.r2 = 0;
        g->v.catch_type = 0;
        g->v.grip_old = -1;
        g->v.hit_stop = 0;
        g->f.catch_tick = m->tick;
        *handled = true;
        *out = calc_none();
        return bee_sync(m, g);
    }
    if ((!strcmp(name, "nage_hit_set") && n == 2) || (!strcmp(name, "catch_se_req") && n == 1)) {
        /* the throw's spark and its sound: presentation only */
        *handled = true;
        *out = calc_none();
        return RS_OK;
    }
    if (!strcmp(name, "Rnd") && n == 0 && g->rnd_at < g->rnd_n) {
        *handled = true;
        *out = calc_int(g->rnd[g->rnd_at++]);
        return RS_OK;
    }
    if (!strcmp(name, "HIT_RESET") && n == 1 && args[0].kind == CV_WORK && args[0].u.work == m->fighter) {
        /* include/pl_def.h: atck_attr, hit_flag and unk_1c4 cleared */
        rrv_put_int(m->fighter, "hit_flag", 0);
        rrv_put_int(m->fighter, "atck_attr", 0);
        *handled = true;
        *out = calc_none();
        return RS_OK;
    }
    return RS_OK;
}

RrStatus rr_bee_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out, bool *handled)
{
    static const char *fighter[] = {"target_w", "hit_flag", "wall_flag", "combo_cnt", "hit_stop", "catch_w", "em_w",
                                    "cpu_flag", "pl_new_lvbt", "team_type", "pl_no", "team_no"};
    RrBee *g = m->bee;
    *handled = false;
    if (!g) return RS_OK;
    if (w == m->fighter) {
        for (size_t i = 0; i < sizeof fighter / sizeof *fighter; i++)
            if (!strcmp(name, fighter[i])) {
                CalcVal v;
                if (calc_set_has(w->poisoned, name) || !calc_map_get(w->fields, name, &v)) return RS_OK;
                *out = v;
                *handled = true;
                return RS_OK;
            }
    } else if (w == g->v.work) {
        CalcVal v;
        if (calc_map_get(w->fields, name, &v)) {
            *out = v;
            *handled = true;
        }
    }
    return RS_OK;
}

/* ---- Ryu ---- */

/* pl_sub.c:1089-1120 with no wall timers and no flight. */
/* His animation, by the rules of pl_char_set / pl_char_move (the machine's rr_char_set and rr_char_move, which only
 * serve the fighter's own rows). */
static RrStatus ryu_row(RrBee *g, int64_t idx)
{
    if (idx < 0 || (uint64_t)idx >= g->v.data->rows.n) return rr_unknown("Killer Bee Assault: the opponent's animation runs past his rows");
    g->v.row = (int32_t)idx;
    g->v.ctr = (int)routine_run_wrap(g->v.data->rows.v[idx].ctr, 8, true);
    return RS_OK;
}

static RrStatus ryu_next(RrBee *g)
{
    int64_t next;
    bool ended;
    RrVictimAnimResult result = rrv_anim_next(g->v.data, g->v.row, &next, &ended);
    if (ended) g->v.anim_end = true;
    if (result == RRV_ANIM_NO_LOOP)
        return rr_unknown("Killer Bee Assault: an END row of the opponent without a loop target");
    return ryu_row(g, next);
}

static RrStatus ryu_char_set(RrBee *g, int grp, int no)
{
    int64_t start;
    if (!frame_data_map_get(&g->v.data->start, frame_data_ga_key(grp, no), &start))
        return rr_unknown("Killer Bee Assault: the opponent has no animation %d:%d", grp, no);
    RrStatus st = ryu_row(g, start);
    for (int n = 0; st == RS_OK && g->v.ctr == 0; n++) {
        if (n > 512) return rr_unknown("Killer Bee Assault: opponent rows of ctr 0 without an end");
        st = ryu_next(g);
    }
    return st;
}

static RrStatus ryu_char_move(RrBee *g)
{
    g->v.anim_end = false;
    g->v.ctr = (int)routine_run_wrap(g->v.ctr - 1, 8, true);
    if (g->v.ctr) return RS_OK;
    RrStatus st = RS_OK;
    for (int n = 0;; n++) {
        if (n > 512) return rr_unknown("Killer Bee Assault: opponent rows of ctr 0 without an end");
        if ((st = ryu_next(g)) != RS_OK || g->v.ctr != 0) return st;
    }
}

/* The knock-back strength (pl_dmg.c:1810-1826 dm_back_no_get). */
static int back_no(const RrBee *g, const HitData *hd)
{
    int no = g->v.dm_lv;
    if (!(hd->hit_flag & 0x04)) {
        no += (int)g->v.wdiff_tbl[(g->v.weight_r - g->v.weight_f + 7) & 15];
        if (no < 0) no = 0;
        if (no > 15) no = 15;
    }
    return no;
}

/* hit.c:136-177 hit_set, hit.c:386-409 pl_hit_ck, pl_dmg.c:187-361 pl_damage for a hit of the fighter's body that knocks
 * the dummy into the air (reaction 2, dm_buttobi_ng). */
static RrStatus ryu_damage(RrMachine *m, RrBee *g)
{
    RrWork *f = m->fighter;
    int64_t atck_no, attr, fdir, combo;
    float fx;
    if (!rrv_get_int(f, "atck_no", &atck_no) || !rrv_get_int(f, "pl_dir", &fdir) || !rrv_get_int(f, "combo_cnt", &combo) || !rrv_get_float(m, f, "pos.x", &fx))
        return rr_unknown("Killer Bee Assault hit: the fighter's attack, facing or combo count is unknown");
    if (!rrv_get_int(f, "atck_attr", &attr)) attr = 0; /* HIT_RESET cleared it and sp_killerbee never sets it */
    if (attr) return rr_unknown("Killer Bee Assault hit: attack attribute %#llx is not modeled", (unsigned long long)attr);
    if (atck_no & 0x80) return rr_unknown("Killer Bee Assault hit: ATCK_DIR is not modeled");
    const HitData *hd = frame_data_hit(m->data, atck_no & 0x7f);
    if (!hd) return rr_unknown("Killer Bee Assault hit: attack %d has no hit data", (int)(atck_no & 0x7f));
    if ((hd->damage_type & 0x1f) != 2 || (hd->damage_type & 0x20) || !(hd->damage_type & 0x40))
        return rr_unknown("Killer Bee Assault hit: reaction %#x of attack %d is not modeled", (unsigned)hd->damage_type, (int)atck_no);
    if (hd->piyo || hd->catch_ng_time)
        return rr_unknown("Killer Bee Assault hit: attack %d carries stun or throw protection the run does not model", (int)atck_no);
    if (g->v.stance == RRV_ST_DOWN) return rr_unknown("Killer Bee Assault hit: the opponent is hit while down");
    if (g->f.hit_n >= RR_BEE_HITS) return rr_unknown("Killer Bee Assault: more hits than the move has");
    g->f.hit_tick[g->f.hit_n] = m->tick;
    g->f.hit_atck[g->f.hit_n++] = (int32_t)atck_no;
    /* hit_set */
    rrv_set_hit_target(f, g->v.work);
    rrv_put_work(g->v.work, "dm_hit_w", f);
    /* pl_damage */
    g->v.hit_stop = (int)hd->hit_stop;
    rrv_put_int(f, "hit_stop", hd->hit_stop);
    if (!(hd->hit_flag & 0x10)) rrv_put_int(f, "combo_cnt", combo + 1); /* combo.c:73-74 */
    g->v.vital -= (int)hd->damage; /* a floor: dm_calc only scales the damage down on the default settings */
    if (g->v.vital <= 0) return rr_unknown("Killer Bee Assault hit: the damage would not leave the opponent alive");
    rrv_set_blow_hit(&g->v, hd, fx);
    /* dm_buttobi_ng -> dm_blow_set -> dm_blow_spd_set -> blow_spd_fix */
    int no = back_no(g, hd);
    if (no < 0 || no > 15) return rr_unknown("Killer Bee Assault hit: knock-back strength %d is outside the tables", no);
    rrv_blow_spd_init(&g->v, no);
    float sx, sy;
    rrv_dm_spd_get(&g->v, g->v.dm_dir, no, &sx, &sy);
    if (fdir) sx = -sx; /* dm_at_dir */
    g->v.back_x = sx;
    g->v.back_y = sy;
    g->v.acx = 0.0f;
    g->v.acy = -(0.375f * DY);
    int pose = rrv_dm_hit_animation(&g->v, 0x08, false);
    RrStatus st = ryu_char_set(g, 13, pose);
    g->v.timer0 = g->v.stance == RRV_ST_AIR ? 10 : 2;
    g->v.stance = RRV_ST_AIR;
    if (st != RS_OK) return st;
    g->v.r1 = RRV_PL_DAMAGE;
    g->v.r2 = 0;
    g->v.wall_hit = 0;
    return bee_sync(m, g);
}

/* pl_dm.c:277-346 dm_buttobi_move with recover_ng_flag set (dm_buttobi_ng) and a neutral stick. */
static RrStatus ryu_buttobi(RrMachine *m, RrBee *g)
{
    RrStatus st;
    if (g->v.r2 == 2) return rr_unknown("Killer Bee Assault: the opponent lies down before the capture (tick %d)", m->tick);
    if (g->v.r2 == 0) rrv_buttobi_start(&g->v);
    /* dm_blow_move (pl_dmg.c:2029-2054) */
    rrv_blow_spd_step(&g->v);
    if (g->v.wall_flag && !(g->v.dm_type & 0x80) && ((g->v.dm_dir + 1) & 31) > 2) {
        int64_t fw;
        float fx;
        if (!rrv_get_int(m->fighter, "wall_flag", &fw) || !rrv_get_float(m, m->fighter, "pos.x", &fx))
            return rr_unknown("Killer Bee Assault: the fighter's wall state is unknown");
        if ((g->v.wall_flag ^ 3) != fw && (st = rrf_fset(m, m->fighter, "pos.x", calc_f32(fx - g->v.blow_spd))) != RS_OK) return st;
    }
    rrv_blow_move(&g->v);
    if ((st = ryu_char_move(g)) != RS_OK) return st;
    if (g->v.wall_flag && !g->v.wall_hit) g->v.wall_hit = 1;
    int dir = g->v.dm_dir;
    if (dir > 16) dir = (32 - dir) & 31;
    if (g->v.timer0 && --g->v.timer0 == 0 && (st = ryu_char_set(g, 13, (dir + 2) / 4 + 16)) != RS_OK) return st;
    if (!g->v.timer1) {
        if (g->v.spy >= 0.0f) return RS_OK;
        if (!g->v.timer0) {
            g->v.timer1 = 0xff;
            if ((st = ryu_char_set(g, 13, (dir + 2) / 4 + 21)) != RS_OK) return st;
        }
    }
    if (g->v.spy < 0.0f) { /* pl_land_ck (pl_act.c:1043-1065) */
        if (g->v.y > 0.0f) g->v.stance = RRV_ST_AIR;
        else {
            g->v.y = 0.0f;
            g->v.r2 = 2;
            g->v.stance = RRV_ST_DOWN;
            if ((st = ryu_char_set(g, 13, 26)) != RS_OK) return st;
        }
    }
    return RS_OK;
}

/* pl_tag.c:710-777, pl_main.c:1873-1886 caught_slam for a victim that stays alive and is knocked down (dm_no 2). */
static RrStatus ryu_slam(RrMachine *m, RrBee *g)
{
    RrWork *f = m->fighter;
    RrStatus st;
    float fx;
    int64_t fdir;
    int dir = g->v.dm_dir;
    if (dir > 16) dir = (32 - dir) & 31;
    switch (g->v.r2) {
    case 0: { /* caught_slam_init: catch_hit_set (pl_dmg.c:2137-2155), catch_blow_spd_set -> catch_blow_spd_fix */
        const HitData *hd = frame_data_hit(m->data, g->v.atck_no & 0x7f);
        if (!hd || !rrv_get_int(f, "pl_dir", &fdir))
            return rr_unknown("Killer Bee Assault slam: the throw's hit data or the fighter's facing is unknown");
        if ((hd->damage_type & 0x1f) != 2 || (hd->damage_type & 0x20) || hd->piyo || hd->catch_ng_time)
            return rr_unknown("Killer Bee Assault slam: reaction %#x of attack %d is not modeled", (unsigned)hd->damage_type,
                              g->v.atck_no);
        g->v.r2 = 1;
        g->v.vital -= (int)hd->damage;
        if (g->v.vital <= 0) return rr_unknown("Killer Bee Assault slam: the damage would not leave the opponent alive");
        g->v.dm_kind = (int)hd->damage_kind;
        g->v.dm_type = (int)hd->damage_type;
        g->v.dm_dir = (int)hd->vector;
        g->v.dm_lv = hd->power < 11 ? 11 : (int)hd->power;
        g->v.stance = RRV_ST_AIR;
        g->v.hit_stop = (int)hd->hit_stop;
        rrv_put_int(f, "hit_stop", hd->hit_stop);
        int no = back_no(g, hd);
        if (no < 0 || no > 15) return rr_unknown("Killer Bee Assault slam: knock-back strength %d is outside the tables", no);
        float sx, sy;
        rrv_dm_spd_get(&g->v, g->v.dm_dir, no, &sx, &sy);
        if (fdir) sx = -sx;
        g->v.back_x = sx;
        g->v.back_y = sy;
        g->v.acx = 0.0f;
        g->v.acy = -1.2053571f;
        g->v.spx = sx;
        g->v.spy = sy;
        g->f.slam_tick = m->tick;
        return RS_OK;
    }
    case 1: /* caught_slam_bound: pl_catch_dir_set, dm_blow_char_set, then the first flight step */
        if (!rrv_get_float(m, f, "pos.x", &fx)) return rr_unknown("Killer Bee Assault slam: the fighter's position is unknown");
        g->v.r2 = 2;
        g->v.pl_dir = g->v.disp_dir = g->v.x > fx ? 0 : 1;
        if ((st = ryu_char_set(g, 13, (dir + 2) / 4 + 16)) != RS_OK) return st;
        if (g->v.y < 0.0f) g->v.y = 0.0f;
        g->v.timer0 = 0;
        /* fall through */
    case 2: /* caught_slam_fly */
        if ((st = ryu_char_move(g)) != RS_OK) return st;
        g->v.x += g->v.spx;
        g->v.spx += g->v.acx;
        g->v.y += g->v.spy;
        g->v.spy += g->v.acy;
        if (g->v.wall_flag && !g->v.wall_hit) g->v.wall_hit = 1;
        if (!g->v.timer0 && g->v.spy <= 0.0f) {
            g->v.timer0 = 1;
            if ((st = ryu_char_set(g, 13, (dir + 2) / 4 + 21)) != RS_OK) return st;
        }
        if (g->v.y > 0.0f) g->v.stance = RRV_ST_AIR;
        else { /* pl_land_ck, then down: dm_no is 2 */
            g->v.y = 0.0f;
            g->v.r2 = 4;
            g->v.stance = RRV_ST_DOWN;
            g->f.land_tick = m->tick;
            if ((st = ryu_char_set(g, 13, 26)) != RS_OK) return st;
            g->v.anim_end = false;
        }
        return RS_OK;
    case 4: /* caught_slam_down: he lies there; getting up (pl_act_set N_DOWN) is outside the model */
        if ((st = ryu_char_move(g)) != RS_OK) return st;
        if (g->v.anim_end) return rr_unknown("Killer Bee Assault: the opponent gets up before the move ends (tick %d)", m->tick);
        return RS_OK;
    default:
        return rr_unknown("Killer Bee Assault slam: state %d is not modeled", g->v.r2);
    }
}

/* pl_main.c:1729-1763 pl_caught. catch_no 0xc6 carries CATCH_ESC_NG, so pl_catch_escape cannot break the hold. */
static RrStatus ryu_caught(RrMachine *m, RrBee *g)
{
    RrWork *f = m->fighter;
    RrStatus st;
    if (g->v.catch_type == 2) return ryu_slam(m, g);
    if (g->v.catch_type) return rr_unknown("Killer Bee Assault: throw type %d is not modeled", g->v.catch_type);
    int64_t hs, cf, cno, flag1, grip, fdd;
    float fx, fy;
    if (!rrv_get_int(f, "hit_stop", &hs) || !rrv_get_int(f, "catch_flag", &cf) || !rrv_get_int(f, "catch_no", &cno) || !rrv_get_int(f, "cg_flag1", &flag1) ||
        !rrv_get_int(f, "cg_rival", &grip) || !rrv_get_int(f, "disp_dir", &fdd) || (fdd != 0 && fdd != 1) || !rrv_get_float(m, f, "pos.x", &fx) ||
        !rrv_get_float(m, f, "pos.y", &fy))
        return rr_unknown("Killer Bee Assault hold: the fighter's catch state, grip row or position is unknown");
    if ((cno & 0x3f) != 6 || !(cno & 0x40)) return rr_unknown("Killer Bee Assault hold: catch_no %#x is not the move's", (unsigned)cno);
    if (!hs) {
        if (!cf) return rr_unknown("Killer Bee Assault: the fighter let the opponent go without the throw (tick %d)", m->tick);
        rrv_put_int(f, "catch_flag", 0);
    }
    /* pl24_hold -> hold (s_pl24.c:3545-3549) -> catch_pos_set (pl_dm.c:39-74) */
    if (flag1) return rr_unknown("Killer Bee Assault hold: catch_em_pos_set0 (cg_flag1 %d) is not modeled", (int)flag1);
    RrVictimGrip pos;
    if (!rrv_grip_decode(g->v.grips, grip, fdd, fx, fy, &pos))
        return rr_unknown("Killer Bee Assault hold: grip %d is outside the 128 records", (int)(grip & 255));
    g->v.x = pos.vx;
    rrv_wall_ck(g->eye_x, &g->v.x, &g->v.wall_flag);
    if (g->v.wall_flag) {
        fx = g->v.x;
        if (fdd) fx += pos.dx;
        else fx -= pos.dx;
        if ((st = rrf_fset(m, f, "pos.x", calc_f32(fx))) != RS_OK) return st;
    }
    g->v.y = pos.vy;
    g->v.disp_dir = pos.disp_dir;
    if (pos.lo != g->v.grip_old) {
        if ((st = ryu_char_set(g, 16, pos.char_no)) != RS_OK) return st;
        g->v.grip_old = pos.lo;
    }
    return RS_OK;
}

/* pl_main.c:198-294 for the dummy. */
static RrStatus ryu_move(RrMachine *m, RrBee *g)
{
    RrStatus st;
    g->moved = true;
    if (g->v.hit_stop) {
        rrv_hit_stop_step(&g->v);
    } else if (g->v.r1 == RRV_PL_DAMAGE) {
        if ((st = ryu_buttobi(m, g)) != RS_OK) return st;
    } else if (g->v.r1 == RRV_PL_CAUGHT) {
        if ((st = ryu_caught(m, g)) != RS_OK) return st;
    } else if (g->v.r1 == RRV_PL_NORM) {
        /* act_stand: he keeps his standing loop. He would turn once the fighter is behind him (pl_act.c pl_turn_ck). */
        float fx;
        if (!rrv_get_float(m, m->fighter, "pos.x", &fx)) return rr_unknown("Killer Bee Assault: the fighter's position is unknown");
        if (g->v.pl_dir ? fx < g->v.x : fx > g->v.x)
            return rr_unknown("Killer Bee Assault: the fighter is behind the standing opponent at tick %d", m->tick);
    } else {
        return rr_unknown("Killer Bee Assault: opponent state %d is not modeled yet", g->v.r1);
    }
    rrv_wall_ck(g->eye_x, &g->v.x, &g->v.wall_flag);
    g->v.dm_flag = 0x80;
    if (g->v.r1 == RRV_PL_CAUGHT && !g->v.catch_type) g->v.dm_flag = 0;
    return bee_sync(m, g);
}

/* ---- the pass ---- */

static bool ryu_first(const RrBee *g) { return ((g->parity + g->frames) & 1) != 0; }

RrStatus rr_bee_before(RrMachine *m, int32_t t)
{
    RrBee *g = m->bee;
    (void)t;
    if (!g) return RS_OK;
    g->moved = false;
    if (ryu_first(g) && g->v.r1 != RRV_PL_CAUGHT) return ryu_move(m, g);
    return RS_OK;
}

static RrStatus bee_hit_check(RrMachine *m, RrBee *g)
{
    RrWork *f = m->fighter;
    int64_t hf;
    if (!rrv_get_int(f, "hit_flag", &hf)) return rr_unknown("Killer Bee Assault hit check: the fighter's hit_flag is unknown");
    if (hf || !g->v.dm_flag) return RS_OK;
    if (f->cur < 0 || (uint64_t)f->cur >= m->data->rows.n) return RS_OK;
    int64_t ab = m->data->rows.v[f->cur].box;
    if (ab < 0 || (uint64_t)ab >= m->data->frame_boxes.n) return RS_OK;
    const FrameBox *b = &m->data->frame_boxes.v[ab];
    if (!(b->atck_box & 0x1fff) && routine_run_wrap(b->atck_box2, 16, true) <= 0) return RS_OK;
    if (g->v.row < 0 || (uint64_t)g->v.row >= g->v.data->rows.n) return rr_unknown("Killer Bee Assault hit check: the opponent has no animation row");
    int64_t rb = g->v.data->rows.v[g->v.row].box;
    if (rb < 0 || (uint64_t)rb >= g->v.data->frame_boxes.n) return rr_unknown("Killer Bee Assault hit check: the opponent's frame box is unknown");
    RrContact c;
    RrStatus st = rr_contact_boxes(m, f, g->v.work, m->data, ab, g->v.data, rb, &c);
    if (st != RS_OK) return st;
    if (!c.body_kind) return RS_OK;
    return ryu_damage(m, g);
}

RrStatus rr_bee_after(RrMachine *m, int32_t t, bool stopped)
{
    RrBee *g = m->bee;
    RrWork *f = m->fighter;
    RrStatus st = RS_OK;
    (void)stopped;
    if (!g) return RS_OK;
    /* the fighter's own wall check (pl_main.c:275) */
    float fx, fy;
    int64_t wng, wwd;
    if (!rrv_get_float(m, f, "pos.x", &fx) || !rrv_get_float(m, f, "pos.y", &fy) || !rrv_get_int(f, "wall_ng_timer", &wng) ||
        !rrv_get_int(f, "wall_wide_timer", &wwd) || wng || wwd)
        return rr_unknown("Killer Bee Assault: the fighter's position or wall timers are unknown at tick %d", t);
    int wf = 0;
    rrv_wall_ck(g->eye_x, &fx, &wf);
    if ((st = rrf_fset(m, f, "pos.x", calc_f32(fx))) != RS_OK) return st;
    rrv_put_int(f, "wall_flag", wf);
    bool flash = m->flash_tick.kind == CV_INT && m->flash_tick.u.i == t && !g->flashed;
    if (g->v.r1 == RRV_PL_CAUGHT) { /* what the fighter's routine wrote into the held opponent (s_pl24.c:2267, 2548-2550) */
        static const char *pulled[] = {"pl_dir", "disp_dir", "catch_type", "atck_no"};
        int *dst[] = {&g->v.pl_dir, &g->v.disp_dir, &g->v.catch_type, &g->v.atck_no};
        for (size_t i = 0; i < 4; i++) {
            int64_t v;
            if (!rrv_get_int(g->v.work, pulled[i], &v)) return rr_unknown("Killer Bee Assault: the held opponent's %s is unknown", pulled[i]);
            *dst[i] = (int)v;
        }
    }
    /* A caught player moves after the fighter: in the second list, or again through the left-out pass on the pass
     * that catches him (pl_tag.c:193-217). */
    if ((!g->moved || g->v.r1 == RRV_PL_CAUGHT) && (st = ryu_move(m, g)) != RS_OK) return st;
    if (!rrv_get_float(m, f, "pos.x", &fx)) return rr_unknown("Killer Bee Assault: the fighter's position is unknown at tick %d", t);
    /* pl_push_ck (pl_sub.c:565-675) never acts: the fighter keeps push_ng_timer set from the first dive on, and before
     * it the two stand a screen apart. */
    int64_t png;
    if ((!rrv_get_int(f, "push_ng_timer", &png) || !png) && fabsf(fx - g->v.x) < 160.0f)
        return rr_unknown("Killer Bee Assault: the players would push each other at tick %d", t);
    if ((st = bee_camera(m, g, flash)) != RS_OK) return st;
    if (!flash && (st = bee_hit_check(m, g)) != RS_OK) return st;
    if (stopped) g->f.stop_ticks++;
    if (g->f.track_n < RR_BEE_TRACK && t == g->f.track_n + 1) {
        int k = g->f.track_n++;
        g->f.fx[k] = fx;
        g->f.fy[k] = fy;
        g->f.rx[k] = g->v.x;
        g->f.ry[k] = g->v.y;
    }
    g->frames++;
    if (flash) {
        /* The stop (hyper_ef.c:68-105): nobody moves, the camera runs its stop modes; at its end the opponent's side
         * gets ten frames of hit stop. */
        g->flashed = true;
        g->f.flash_tick = t;
        for (int k = 0; k < BEE_FLASH_FRAMES; k++) {
            if ((st = bee_camera(m, g, true)) != RS_OK) return st;
            g->frames++;
        }
        if (g->v.r1 != RRV_PL_CAUGHT) g->v.hit_stop = 10;
        st = bee_sync(m, g);
    }
    return st;
}

RrStatus rr_bee_end(RrMachine *m, int32_t end)
{
    RrBee *g = m->bee;
    if (!g) return RS_OK;
    g->f.fighter_end = end;
    g->f.vital = g->v.vital;
    if (g->f.hit_n != RR_BEE_HITS || g->f.catch_tick < 0 || g->f.slam_tick < 0)
        return rr_unknown("Killer Bee Assault ended without its five hits, capture and slam (%d hits)", (int)g->f.hit_n);
    if (g->v.r1 != RRV_PL_CAUGHT || g->v.catch_type != 2 || g->v.r2 < 2)
        return rr_unknown("Killer Bee Assault ended before the opponent left the slam");
    return RS_OK;
}
