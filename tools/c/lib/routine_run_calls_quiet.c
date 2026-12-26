/* routine_run_calls_quiet: calls a preview answers without running them: spark and dust effects, palette counters, gauges, flashes,
 * Rnd and abs.
 * Branches 38 to 54 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_quiet has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_quiet(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* Preview only: dm_ef2_set makes CHAIN_EF lightning sparks; it reads the master, writes only the sparks,
     * and does not affect the fighter's pose/clock (src/dm_ef2.c:38-179). Do not change timing-generator coverage. */
    /* pl_land_ef_set emits dust and audio only (src/pl_sub.c:1648-1657). */
    if (m->preview && (!strcmp(name, "dm_ef2_set") || !strcmp(name, "pl_land_ef_set"))) {
        *out = calc_none();
        return RS_OK;
    }
    /* ef_dust.c:dust_ofs_set writes exclusively to a newly allocated CHAIN_EF
     * dust object; it cannot alter the fighter's animation or attack state. */
    if (m->preview && !strcmp(name, "dust_ofs_set") && n == 4 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* pl_punish.c:pl_punish_move_start clears only pun_act and pun_rec, the punish count's own state: it reads
     * work_no and writes nothing of the fighter. */
    if (m->preview && !strcmp(name, "pl_punish_move_start") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* dm00_0a.c:24-34 only cycles the gauntlet palette counter.
     * It never owns shot_timer or the attack animation. */
    if (m->preview && m->data->char_id == 0x36 && !strcmp(name, "dm00_0a_set") &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* pls03_mirror.c:mirror_copy_get and pl03_mirror_main have no
     * effects with fresh mirror work: no copy, palette override, or
     * active install. The install move itself has no preview model. */
    if (m->preview && m->data->char_id == 0x03 && !strcmp(name, "pl03_mirror_main") &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* Hayato's parts_set and its three helpers change only sword palette
     * words (s_pl12.c:415-542). Preserve the actual flash/weak/hyper
     * history in the rest of character main, without palette branching. */
    if ((m->preview_combo_target || (m->preview_fresh_main && m->data->char_id == 0x12)) &&
        !strcmp(name, "parts_set") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* s_pl2d.c, the colours of pl2d_main: catch_color, punch_color and sniper_color write palette words and the
     * counters of the colours alone (col_cnt, col_timer, col_no, sniper_tint, sniper_col), which decide only which
     * palette words come next. Not here: power_color ends Chaos Dimension's power (power_step), and dive_color the dive
     * (dive_flag). */
    if (m->preview && m->data->char_id == 0x2d && n == 2 &&
        (!strcmp(name, "catch_color") || !strcmp(name, "punch_color") || !strcmp(name, "sniper_color")) &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    /* hit.c:shot_clash_absorb_n returns 0 and writes nothing unless the shot struck, or was struck by, another shot or
     * an object. A preview has none of the opponent's: its dummy is a fighter. */
    if (m->preview && !strcmp(name, "shot_clash_absorb") && n == 1 && routine_run_is_work(args[0]) && args[0].u.work->fx) {
        *out = calc_int(0);
        return RS_OK;
    }
    /* s_pl2f.c:389-428: the random flash oscillator updates only its
     * private palette counters and unk_48 (never read by the character).
     * ef_color_set (pl_char.c:342-357) writes palette RAM, not motion.
     * Do not let a cosmetic RNG branch poison the independent element
     * state maintained by pl2f_main. */
    if (m->preview_fresh_main && m->data->char_id == 0x2f &&
        !strcmp(name, "flash_ck") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        *out = calc_none();
        return RS_OK;
    }
    if ((m->preview_wall_action == 5 || (m->preview_corner_whiff && m->data->char_id == 0x05)) &&
        !strcmp(name, "dm00_00_set") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        /* dm00_00.c pins the clinging master to eye.x +/-285. The
         * post-action wall clamp already establishes that exact x. */
        *out = calc_none();
        return RS_OK;
    }
    /* scr.c:1293-1296: the Cajun jump to the screen edge sets camera X mode
     * 1 (a held camera, scr.c scr_excep_set 1,13) and the wall rebound
     * hands it back. The corner scenario already holds the eye at the
     * stage end for both (the stationary rival pins the goal there), so
     * the call writes scr_work.x_mode only. Scoped to these two moves. */
    if (m->preview && m->preview_corner_whiff && m->data->char_id == 0x28 && n == 0 &&
        !strcmp(name, "scr_excep_x_clr") && m->entry &&
        (!strcmp(m->entry, "sp_strike") || !strcmp(m->entry, "sp_escape"))) {
        *out = calc_none();
        return RS_OK;
    }
    /* gauge.c:192-195,437-458: the timer gauge observes the timer but
     * does not write to it; scr.c:1271-1288 only resets camera modes.
     * This preview does not model HUD or camera geometry. */
    if (m->preview && ((!strcmp(name, "Timer_Gauge_Set") && n == 3) ||
                       (!strcmp(name, "scr_excep_clr") && n == 0))) {
        *out = calc_none();
        return RS_OK;
    }
    /* pl_dmg.c:2563-2572: attack power-up writes these exact fields,
     * clearing mutually exclusive defence and speed power-ups. */
    if (m->preview && !strcmp(name,"atck_plus_set") && n==3 &&
        args[0].kind==CV_WORK && args[0].u.work==m->fighter &&
        args[1].kind==CV_INT && args[2].kind==CV_INT) {
        RrStatus st=routine_run_work_set(m,m->fighter,calc_sym("atck_plus_timer"),args[1]);
        if (st!=RS_OK) return st;
        CalcVal timer=routine_run_work_get(m->fighter,calc_sym("atck_plus_timer"));
        if (timer.kind!=CV_INT) return rr_unknown("unknown attack power-up timer");
        if ((st=routine_run_work_set(m,m->fighter,calc_sym("atck_plus"),
            timer.u.i ? args[2] : calc_int(0)))!=RS_OK) return st;
        if (timer.u.i) {
            const char *const fields[]={"def_plus_timer","def_plus","speed_plus_timer","speed_up_flag"};
            for (size_t i=0;i<sizeof fields/sizeof *fields;i++)
                if ((st=routine_run_work_set(m,m->fighter,calc_sym(fields[i]),calc_int(0)))!=RS_OK) return st;
        }
        *out=calc_none();
        return RS_OK;
    }
    /* pl_sub.c:1430-1453,1519-1542: both direct flash helpers call
     * hyper_stop_set, as does ordinary pl_hyper_start. Use the same
     * freeze model, not a separately invented duration. */
    if (m->preview && ((!strcmp(name, "pl_hyper_flash") && n == 3) ||
                       (!strcmp(name, "pl_hyper_flash3") && n == 2)) &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        RrStatus st = rr_c_hyper_start(NULL, m, m->fighter, args, n, out);
        if (st != RS_OK) return st;
        if ((st = routine_run_work_set(m, m->fighter, calc_sym("hyper_bg"), calc_int(1))) != RS_OK) return st;
        return routine_run_work_set(m, m->fighter, calc_sym("hyper_bg_tm"), calc_int(16));
    }
    /* dbg_flag_ck( col, row ) is 0 while Sys->develop_flag is 0 (src/sys_debug.c:56-60). System_Init sets it to 0
     * (src/sys_task.c:67,124), and its only other write is in dbg_menu_ck (src/sys_debug.c:118), which nothing in the
     * game calls (no call in src, no entry in pointers.tsv). It reads nothing the run follows and writes nothing
     * (src/shl0b_01.c:185,218). */
    if (m->preview && !strcmp(name, "dbg_flag_ck") && n == 2) {
        *out = calc_int(0);
        return RS_OK;
    }
    /* host_env_on( name ) in a shot's code: the port's test switches (environment variables, "for tests and leave the
     * game as it is when unset", src/pls03_mirror.c:28-31) are 1 only when the variable is set to something other than
     * "0" (ports/port/naomi/naomi_board.c:91-94). The preview shows the game, so they read unset: 0. Met on
     * MVC2_DRAIN_TRACE (src/shl03_00.c:40-45), which gates only a host_log line. False for a run made with a switch
     * set. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "host_env_on") && n == 1) {
        *out = calc_int(0);
        return RS_OK;
    }
    /* Representative fixed RNG state 0x0001: Rnd() leaves that state unchanged
     * and returns 1 (src/o_sub1.c:41-51). No global RNG state is modified. */
    if (m->preview && !strcmp(name, "Rnd") && n == 0) {
        *out = calc_int(1);
        return RS_OK;
    }
    /* src/lib/sh4nlfzn/abs.c:3-8 int abs( int n ): n when n > 0, else -n, in the SH-4's 32-bit int (the negation of
     * 0x80000000 wraps to itself); called at src/pls03_00.c:164 on Sint32 members. */
    if (m->preview && !strcmp(name, "abs") && n == 1) {
        if (args[0].kind != CV_INT) return rr_unknown("abs of a value the run does not hold");
        int64_t v = routine_run_wrap(args[0].u.i, 32, true);
        *out = calc_int(v > 0 ? v : routine_run_wrap(-v, 32, true));
        return RS_OK;
    }
    /* pl_act.c: act_st_set(N_SPECIAL) at the end of assist selection.
     * The normal string is reset; its unused array remains conservatively
     * unknown in the model. Team type stays 8. */
    if (m->preview_assist_init && !strcmp(name, "act_st_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[1].u.i == 21) {
        RrStatus st = routine_run_work_set(m, m->fighter, calc_sym("old_act_st"),
                                          routine_run_work_get(m->fighter, calc_sym("act_st")));
        if (st != RS_OK) return st;
        if ((st = routine_run_work_set(m, m->fighter, calc_sym("act_st"), calc_int(21))) != RS_OK) return st;
        *out = calc_none();
        return routine_run_work_set(m, m->fighter, calc_sym("cancel_timer"), calc_int(255));
    }
    /* s_pl1a.c:1622-1631,1646-1691: its local stand_ret calls
     * act_set(0), which switches to N_STAND and replaces the attack
     * animation with Char_Stand. This is the same timeline boundary as
     * pl_stand_ret; other act_st_set transitions still need modeling. */
    if (m->preview && m->data->char_id == 0x1a && !strcmp(name, "act_st_set") &&
        m->cur_func && !strcmp(m->cur_func, "act_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[1].u.i == 0)
        return RS_MOVE_END;
    *handled = false;
    return RS_OK;
}
