/* routine_run_calls_combo: combo_reset of King Kobun and En'Ou, the smash_homing and smash_trade_ck of char 0x2d (src/combo.c, s_pl2d.c)
 * and pl_combo_on_ck in Maximum Spider (src/pl_tag.c).
 * Branches 14 to 16 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_combo has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_combo(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    if (m->maximum && !strcmp(name, "pl_combo_on_ck") && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter) {
        /* pl_tag.c:pl_combo_on_ck: Maximum Spider's fighter is the point and never tags out, so his own count answers.
         * rr_maximum_setup starts it at 0 and each hit adds to it. */
        CalcSym field = calc_sym("combo_cnt");
        CalcVal cnt = calc_set_has(m->fighter->poisoned, field) ? calc_none() : routine_run_work_get(m->fighter, field);
        if (cnt.kind != CV_INT) return rr_unknown("pl_combo_on_ck: the fighter's combo_cnt is unknown");
        *out = calc_int(cnt.u.i != 0);
        return RS_OK;
    }
    if (m->preview_corner_whiff && m->preview_fresh_main && m->data->char_id == 0x3a &&
        m->entry && !strcmp(m->entry,"sp_king") && m->cur_func && !strcmp(m->cur_func,"sp_king") &&
        !strcmp(name,"combo_reset")) {
        if (n != 1 || !routine_run_is_work(args[0]) || args[0].u.work != m->fighter ||
            !m->preview_wall_target || m->preview_assist || m->presses ||
            (m->has_held_switch && m->held_switch) || m->preview_throw_target || m->preview_combo_target ||
            calc_set_has(m->vs->written,calc_sym("combo_total")))
            return rr_unknown("King Kobun combo reset requires the point fighter and a fresh opposing team");
        /* combo.c:110-123 runs these writes, resets this fighter's bounce
         * state, then reads the opposing team's total. vs_sys_init zeros
         * the totals and calls pl_mod_round_reset (pl_bounce_reset_all). This route executes no
         * hit or bounce writers, so the bounce reset is idempotent and
         * the untouched opposing total takes the first return. */
        const char *fields[] = {"stun_ng_flag","combo_reset_flag","assist_dm_cnt","combo_dm_cnt","dm_hit_cnt"};
        for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
            RrStatus st = routine_run_work_set(m,m->fighter,calc_sym(fields[i]),calc_int(0));
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview && !m->preview_assist && m->data->char_id == 0x14 && m->entry &&
        !strcmp(m->entry,"sp_enou") && m->cur_func && !strncmp(m->cur_func,"enou_",5) &&
        !strcmp(name,"combo_reset")) {
        if (n != 1 || !routine_run_is_work(args[0]) || args[0].u.work != m->fighter ||
            m->presses || (m->has_held_switch && m->held_switch) || m->preview_throw_target ||
            m->preview_combo_target || calc_set_has(m->vs->written,calc_sym("combo_total")) ||
            calc_set_has(m->vs->written,calc_sym("combo_hit_total")))
            return rr_unknown("En'Ou combo reset requires the lone fighter and untouched combo totals");
        /* combo.c:110-123 as for King Kobun above: the five writes, the
         * idempotent bounce reset, then the opposing combo total vs_sys_init
         * zeroed (no hit executes in this run) takes the first return. */
        const char *fields[] = {"stun_ng_flag","combo_reset_flag","assist_dm_cnt","combo_dm_cnt","dm_hit_cnt"};
        for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
            RrStatus st = routine_run_work_set(m,m->fighter,calc_sym(fields[i]),calc_int(0));
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview && m->data->char_id == 0x2d && !strcmp(name, "smash_trade_ck") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter && !m->preview_throw_target &&
        !m->preview_combo_target) {
        /* s_pl2d.c:smash_trade_ck, the frame after the Smash's flight: it writes only for an opponent whom the Smash's
         * last frame hit (dm_at_w, attacks 50 to 55, PL_DAMAGE). The preview's Smash hits nobody. */
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview_corner_whiff && m->data->char_id == 0x2d &&
        m->entry && !strcmp(m->entry,"pl2d_sp_atck") && m->cur_func && !strcmp(m->cur_func,"smash_fly") &&
        !strcmp(name,"smash_homing")) {
        CalcSym sp_type = calc_sym("pl_sp_type");
        if (n != 2 || !routine_run_is_work(args[0]) || args[0].u.work != m->fighter ||
            args[1].kind != CV_LOCAL || !args[1].u.local || args[1].u.local->work != m->fighter ||
            !m->preview_wall_target || calc_set_has(m->fighter->poisoned,sp_type) ||
            !routine_run_val_eq(routine_run_work_get(m->fighter,sp_type),calc_int(1)))
            return rr_unknown("Mystic Smash homing requires its own fighter, locals and rival");
        /* s_pl2d.c:1392-1410. Exactly one active opponent in the
         * three-slot loop; inactive reserve slots are skipped. */
        RrWork *em=m->preview_wall_target, *w=m->fighter;
        CalcVal x=rrf_fget(m,w,"pos.x"), y=rrf_fget(m,w,"pos.y"), ex=rrf_fget(m,em,"pos.x"), ey=rrf_fget(m,em,"pos.y");
        CalcVal top=routine_run_work_get(em,calc_sym("size_top")), bottom=routine_run_work_get(em,calc_sym("size_bottom"));
        CalcSym field=calc_sym("smash_type");
        CalcVal type=routine_run_local_get(args[1].u.local,field);
        if (x.kind!=CV_F32 || y.kind!=CV_F32 || ex.kind!=CV_F32 || ey.kind!=CV_F32 ||
            !isfinite(x.u.f) || !isfinite(y.u.f) || !isfinite(ex.u.f) || !isfinite(ey.u.f) ||
            top.kind!=CV_INT || bottom.kind!=CV_INT || top.u.i<0 || top.u.i>255 ||
            bottom.u.i<0 || bottom.u.i>255 || top.u.i+bottom.u.i == 0 ||
            calc_set_has(em->poisoned,calc_sym("be_flag")) ||
            !routine_run_val_eq(routine_run_work_get(em,calc_sym("be_flag")),calc_int(1)) ||
            calc_set_has(em->poisoned,calc_sym("size_top")) || calc_set_has(em->poisoned,calc_sym("size_bottom")) ||
            type.kind!=CV_INT || (type.u.i!=0 && type.u.i!=1))
            return rr_unknown("Mystic Smash homing requires known rival and local geometry");
        float r=(top.u.i+bottom.u.i)*2.142857f, dx=x.u.f-ex.u.f, dy=y.u.f-ey.u.f+bottom.u.i*2.142857f-r;
        bool near=dx*dx+dy*dy<r*r;
        *out = calc_none();
        if (near != (type.u.i != 0)) {
            routine_run_local_set(args[1].u.local,field,calc_int(near));
            return rr_char_set(m,w,21,near?5:9,0);
        }
        return RS_OK;
    }
    *handled = false;
    return RS_OK;
}
