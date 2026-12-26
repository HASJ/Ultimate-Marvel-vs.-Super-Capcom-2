/* routine_run_machine_new: Machine.__init__ of routine_run.py: rr_machine_new builds a machine from a run's options (the
 * fighter's work, its start fields and locals, the preview scenarios and the scenario objects each option asks for).
 * Moved as it was from routine_run_machine.c, with no change; rr_machine_free stays there. */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "engine_values.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_bee.h"
#include "routine_run_grav.h"
#include "char_props.h"
#include "routine_run_coil.h"
#include "input_log.h"
#include "frame_data.h"
#include "pl_dat.h"
#include "util.h"

RrMachine *rr_machine_new(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const FdPlDatCharData *data,
                          const RrRunOpts *opts_in, RrHooks *hooks)
{
    RrRunOpts opts = opts_in ? *opts_in : routine_run_opts_default();
    RrMachine *m = util_xcalloc(1, sizeof *m);
    char stem[16], hdr[32];
    const CalcSet *fstatics;
    CalcSet *tlocals;
    size_t it;
    CalcSym sym;
    RrWork *fighter;

    m->arena = calc_arena_new();
    m->file_defs = opts.file_defs;
    m->funcs = funcs;
    m->presses = opts.presses;
    m->preview_release_after_command = opts.preview && opts.preview_release_after_command;
    m->has_held_switch = opts.has_held_switch;
    m->held_switch = opts.held_switch;
    m->preview = opts.preview;
    m->preview_fresh_main = opts.preview && opts.preview_fresh_entry;
    m->preview_source_root = opts.preview_source_root ? opts.preview_source_root : calc_root();
    m->preview_wall_action = opts.preview ? opts.preview_wall_action : 0;
    m->preview_corner_whiff = opts.preview && opts.preview_corner_whiff;
    m->preview_drill_cmd = m->preview_corner_whiff && opts.preview_drill_cmd && data->char_id == 0x39 &&
        !opts.assist_init && opts.has_sp_type && opts.sp_type == 1;
    m->preview_assist = opts.preview && opts.assist_init;
    m->preview_giant = opts.preview && !opts.assist_init && data->char_id == 0x14 ? opts.preview_giant : 0;
    if (opts.main && smap_get(funcs, opts.main, NULL)) {
        m->main = calc_sym(opts.main);
        m->main_writes = routine_run_main_routine_writes(funcs, opts.main);
        if (opts.preview) {
            m->main_consts = routine_run_main_const_writes(funcs, opts.main);
            m->main_guards = routine_run_main_const_guards(funcs, opts.main, m->main_consts);
            m->main_kept = calc_map_new();
        }
    } else {
        m->main = NULL;
        m->main_writes = calc_set_new();
    }
    m->pending = util_xmalloc(sizeof *m->pending);
    smap_init(m->pending);
    m->tables = tables;
    m->consts = consts;
    m->data = data;
    m->statics = calc_map_new();
    snprintf(stem, sizeof stem, "s_pl%02x", (unsigned)data->char_id);
    fstatics = routine_run_file_statics(stem);
    it = 0;
    while (calc_set_next(fstatics, &it, &sym)) calc_map_set(m->statics, sym, calc_none());
    m->freeze = opts.has_freeze ? calc_int(opts.freeze) : calc_none();
    m->hooks = hooks;
    m->int_tables = opts.int_tables;

    snprintf(hdr, sizeof hdr, "pl%02x_def.h", (unsigned)data->char_id);
    fighter = routine_run_work_new(m->arena, calc_sym("fighter"), rr_header_types(hdr));
    fighter->foreign = routine_run_foreign_lw_writes((int)data->char_id);
    for (size_t i = 0; i < routine_run_n_start_fields; i++) {
        calc_map_set(fighter->fields, calc_sym(routine_run_start_fields[i].name),
                     calc_int(routine_run_start_fields[i].value));
    }
    calc_map_set(fighter->fields, calc_sym("pl_type"), calc_int(data->char_id));
    if (opts.has_facing) {
        calc_map_set(fighter->fields, calc_sym("pl_dir"), calc_int(opts.facing));
        calc_map_set(fighter->fields, calc_sym("disp_dir"), calc_int(opts.facing));
    }
    if (opts.has_sp_type) calc_map_set(fighter->fields, calc_sym("pl_sp_type"), calc_int(opts.sp_type));
    if (opts.has_act_st) calc_map_set(fighter->fields, calc_sym("act_st"), calc_int(opts.act_st));
    if (opts.has_routine_2) calc_map_set(fighter->fields, calc_sym("routine_2"), calc_int(opts.routine_2));
    /* s_pl03.c:illusion_ck selects the actual grounded/air dispatcher
     * and resets both counters before the first action tick. */
    if (opts.preview && !m->preview_assist && data->char_id == 0x03 &&
        opts.has_sp_type && opts.sp_type == 6 && opts.has_routine_2 &&
        opts.routine_2 == 0 && (opts.airborne == 0 || opts.airborne == 1)) {
        calc_map_set(fighter->fields, calc_sym("type"), calc_int(opts.airborne));
        calc_map_set(fighter->fields, calc_sym("routine_3"), calc_int(0));
    }
    if (opts.has_level && !m->preview_assist) calc_map_set(fighter->fields, calc_sym("atck_level"), calc_int(opts.level));
    /* pl_sub.c:132,151: point character's team slot is zero. */
    if (m->preview && !m->preview_assist && data->char_id == 0x11 &&
        opts.has_sp_type && opts.sp_type == 7)
        calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(0));
    if (opts.preview && !m->preview_assist && opts.preview_special_button >= 1 && opts.preview_special_button <= 2)
        calc_map_set(fighter->fields, calc_sym("atck_pk"), calc_int(opts.preview_special_button - 1));
    /* The row's command's own `_ck` routine sets this tlocal field before the special routine runs: Special Weapon Change's
     * item_sel_ball_ck, item_sel_tornado_ck and item_sel_shield_ck set item_sel 0, 1 or 2 for a player (src/s_pl1c.c:597,
     * 614, 631; src/s_pl1d.c:597, 614, 631), which pls1c_04_set hands to the item's shot (src/s_pl1c.c:4145,
     * src/pls1c_04.c:350). The preview runs the routine without the command check, so the row names the value (the
     * override's `command_versions`). What would make it false: the computer's command, whose item_sel is its atck_pk. */
    if (opts.preview && !m->preview_assist && opts.preview_local_name)
        calc_map_set(fighter->local, calc_sym(opts.preview_local_name), calc_int(opts.preview_local_value));
    /* s_pl22.c: sp_dark toggles obj_flag between the two forms; the
     * catalog explicitly declares 0=normal and 1=dark. Do not infer
     * a form from a failed table lookup or affect strict generator runs. */
    if (opts.preview && data->char_id == 0x22 &&
        (opts.preview_sakura_form == 1 || opts.preview_sakura_form == 2))
        calc_map_set(fighter->fields, calc_sym("obj_flag"), calc_int(opts.preview_sakura_form - 1));
    /* First-round ordinary Zangief, before a Mecha transformation.
     * pl_sub.c:129,148 clear PLAYER_WORK including armor_flag;
     * s_pl01.c:3067 selects the Russian Slam velocity by its heavy bit.
     * Assist personal 2 explicitly selects the same special (4711-4728).
     * Never assume this context for unrelated or strict generator runs. */
    if (opts.preview && data->char_id == 0x01 &&
        ((!m->preview_assist && opts.preview_fresh_entry && opts.has_sp_type && opts.sp_type == 6) ||
         (m->preview_assist && opts.assist_personal == 2 && opts.assist_sp_type == 6)))
        calc_map_set(fighter->fields, calc_sym("armor_flag"), calc_int(0));
    /* s_pl01.c:3798-3799 toggles ARMOR_HEAVY (0x80) in Iron Body.
     * The two corner powerbomb recipes explicitly identify the form. */
    if (opts.preview && opts.preview_corner_whiff && data->char_id == 0x01)
        calc_map_set(fighter->fields, calc_sym("armor_flag"), calc_int(opts.preview_zangief_mecha ? 0x80 : 0));
    if (opts.airborne == 1) calc_map_set(fighter->fields, calc_sym("pl_stance"), calc_int(ROUTINE_RUN_STANCE_AIR));
    else if (opts.airborne == 0) calc_map_set(fighter->fields, calc_sym("pl_stance"), routine_run_val_ground());
    if (opts.preview && opts.normal_init) {
        calc_map_set(fighter->fields, calc_sym("pl_stance"), calc_int(opts.normal_stance));
        calc_map_set(fighter->fields, calc_sym("atck_pk"), calc_int(opts.normal_pk));
        calc_map_set(fighter->fields, calc_sym("atck_type"), calc_int(opts.normal_type));
        calc_map_set(fighter->fields, calc_sym("nml_no"), calc_int(opts.normal_no));
        calc_map_set(fighter->fields, calc_sym("atck_lever"), calc_int(opts.normal_lever));
        calc_map_set(fighter->fields, calc_sym("atck_level"), calc_int(opts.normal_no == 2));
        calc_map_set(fighter->fields, calc_sym("routine_2"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("routine_3"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("act_st"), calc_int(20)); /* N_NML_ATCK */
        if (opts.airborne == 1)
            calc_map_set(fighter->fields, calc_sym("jump_atk_cnt"), calc_int(0x11)); /* JATK_ONE */
    }
    if (opts.preview && opts.preview_wall_action) {
        /* s_pl05.c: kabe_init, kabe_jump, kabe_stick and stick_wait_move.
         * The command has already been accepted by stick_wait_move. */
        calc_map_set(fighter->fields, calc_sym("routine_2"), calc_int(3));
        calc_map_set(fighter->fields, calc_sym("routine_3"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("timer0"), calc_int(opts.preview_wall_timer));
        calc_map_set(fighter->fields, calc_sym("timer1"), calc_int(opts.preview_wall_action));
        calc_map_set(fighter->local, calc_sym("pl05_wall_flag"), calc_int(0));
        calc_map_set(fighter->local, calc_sym("pl05_wall_flag1"), calc_int(1));
        calc_map_set(fighter->local, calc_sym("wall_cnt"), calc_int(2));
        calc_map_set(fighter->local, calc_sym("pl05_com_st"), calc_int(0));
        calc_map_set(fighter->local, calc_sym("com_timer"), calc_int(0));
    }
    if (opts.preview && opts.preview_fresh_entry) {
        /* pl_work_init (src/pl_sub.c): resets the attack fields and clears
         * character locals before a round. This fallback is explicitly
         * a first attack, not a claim about arbitrary prior move history. */
        calc_map_set(fighter->fields, calc_sym("atck_no"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("fly_flag"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("sjump_flag"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("speed_up_flag"), calc_int(0));
        /* select.c:1336, Kobun's first selectable personal type. His
         * ordinary special dispatcher indexes this before the move number. */
        if (data->char_id == 0x3a && !m->preview_assist && opts.has_sp_type)
            calc_map_set(fighter->fields, calc_sym("pl_personal"), calc_int(0));
        if (data->char_id==0x3a && opts.preview_corner_whiff &&
            ((opts.has_sp_type && (opts.sp_type==1 || opts.sp_type==3 || opts.sp_type==5)) || (m->preview_assist && opts.assist_sp_type==1))) {
            /* Fresh local work; king_ck establishes temporary heavy armor
             * before the first action, unlike the ordinary punch command. */
            bool king=!m->preview_assist && opts.has_sp_type && opts.sp_type==5;
            calc_map_set(fighter->fields,calc_sym("tlocal[0]"),calc_int(0));
            calc_map_set(fighter->fields,calc_sym("tlocal[9]"),calc_int(0));
            calc_map_set(fighter->fields,calc_sym("vital_new"),calc_int(ENGINE_VITAL_MAX));
            calc_map_set(fighter->fields,calc_sym("pl_color"),calc_int(0));
            calc_map_set(fighter->fields,calc_sym("obj_flag"),calc_int(king?10:0));
            calc_map_set(fighter->fields,calc_sym("armor_flag"),calc_int(king?0x80:0));
        }
        if (opts.airborne == 0 && !opts.normal_init)
            calc_map_set(fighter->fields, calc_sym("pl_stance"), calc_int(0));
        if (opts.airborne == 1 && opts.preview_jump) {
            /* pl_act.c:1373-1397, pl_main.c:505-541: takeoff is
             * Char_Jump 0/1/2, before attack setup replaces it. */
            calc_map_set(fighter->fields, calc_sym("char_no.b.grp"), calc_int(1));
            calc_map_set(fighter->fields, calc_sym("char_no.b.no"),
                         calc_int(opts.preview_jump_direction == RR_PREVIEW_JUMP_PEAK ? 0 : opts.preview_jump_direction));
        }
        /* Only reviewed fields in the character's main routine. Do not
         * treat unknown locals/pointers or subsequent effects as zero. */
        if (data->char_id == 0x03) {
            calc_map_set(fighter->local, calc_sym("col_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dash_ef_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dash_flag"), calc_int(0));
        } else if (data->char_id == 0x05 && opts.preview_corner_whiff) {
            /* pl05_tlocal_init clears this timer before the first Excalibur. */
            calc_map_set(fighter->local, calc_sym("zanzo_timer"), calc_int(0));
            /* s_pl05.c:kabe_ck: the plain 214+P command leaves Kabe Hari
             * Tsuki aimed at the wall behind him (only the Formation B
             * robot launch sets 1); pl05_tlocal_init clears it as well. */
            calc_map_set(fighter->local, calc_sym("kabe_front_flag"), calc_int(0));
        } else if (data->char_id == 0x09) {
            /* Iceman: no ice arm or colour-cycle history at round entry.
             * Ground attacks can start from the initial standing animation
             * (pl_main.c:appear_move); main never reads its cg_type unless
             * the standing animation is 2 or 3. */
            calc_map_set(fighter->local, calc_sym("arm_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("arm_hit_cnt"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("col_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("col_step"), calc_int(0));
            if (opts.airborne == 1 && opts.preview_throw_opponent) {
                calc_map_set(fighter->fields, calc_sym("char_no.b.grp"), calc_int(1));
                calc_map_set(fighter->fields, calc_sym("char_no.b.no"), calc_int(0));
            } else if (opts.airborne == 0) {
                calc_map_set(fighter->fields, calc_sym("char_no.b.grp"), calc_int(0));
                calc_map_set(fighter->fields, calc_sym("char_no.b.no"), calc_int(0));
            }
        } else if (data->char_id == 0x0a && opts.normal_init) {
            /* Rogue: s_pl0a.c:pl0a_tlocal_init, pl_sub.c:tlocal_clear.
             * Normal attack before any Power Drain. Do not impose this
             * state on recipes that explicitly require a stolen power. */
            calc_map_set(fighter->local, calc_sym("power_type"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("glow_timer"), calc_int(0));
            for (int i = 11; i <= 19; i++) {
                char name[24];
                snprintf(name, sizeof name, "tlocal[%d]", i);
                calc_map_set(fighter->fields, calc_sym(name), calc_int(0));
            }
        } else if (data->char_id == 0x0b &&
                   (opts.normal_init || (opts.has_sp_type && (opts.sp_type == 1 || opts.sp_type == 8)))) {
            /* pl_sub.c:514 and shl0b_00.c:23-38,284-294.
             * The initial shield is held. These attacks do not throw
             * or lose it on a whiff. Never seed the shield pointer. */
            calc_map_set(fighter->local, calc_sym("shield_st"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("guard_flag"), calc_int(0));
        } else if (data->char_id == 0x06 && opts.preview_throw_opponent &&
                   (opts.airborne==1 || opts.preview_throw_no==0x43)) {
            /* pl06_tlocal_init clears these before the first throw. */
            calc_map_set(fighter->local,calc_sym("flash_timer"),calc_int(0));
            calc_map_set(fighter->local,calc_sym("col_step"),calc_int(0));
            calc_map_set(fighter->local,calc_sym("beam_flag"),calc_int(0));
            calc_map_set(fighter->fields,calc_sym("pl_color"),calc_int(0));
        } else if (data->char_id == 0x32 && opts.preview_throw_opponent && opts.airborne==1) {
            /* pl_sub.c:tlocal_clear; no armor install or idle glow in
             * the initial round with the representative RNG state 1. */
            const char *names[]={"idle_step","frame_cnt","voice_cnt","dive_flag","sp_armor_flag"};
            for (size_t i=0;i<sizeof names/sizeof *names;i++)
                calc_map_set(fighter->local,calc_sym(names[i]),calc_int(0));
            calc_map_set(fighter->fields,calc_sym("char_no.b.grp"),calc_int(1));
            calc_map_set(fighter->fields,calc_sym("char_no.w"),calc_int(0x100));
        } else if (data->char_id == 0x11 &&
                   (opts.normal_init || (opts.has_sp_type && opts.sp_type == 4) ||
                    (opts.preview_throw_opponent && opts.airborne == 1))) {
            /* s_pl11.c:361-382: no previously charged Stars command
             * in the first normal after pl_sub.c:tlocal_clear. */
            calc_map_set(fighter->local, calc_sym("charge_flag"), calc_int(0));
            /* stars_ck clears charge_cnt for LP and when beginning HP's
             * charge. pl11_main releases HP before the first charge
             * increment if the button is released immediately. */
            if (opts.has_sp_type && opts.sp_type == 4)
                calc_map_set(fighter->local, calc_sym("charge_cnt"), calc_int(0));
        } else if (data->char_id == 0x12) {
            /* No previous weak attack or Plasma Field install.
             * s_pl12.c:flash_ck, free_hyper_cnt; pl_sub.c:tlocal_clear. */
            calc_map_set(fighter->local, calc_sym("weak_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("flash_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("hyper_timer"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(0));
        } else if (data->char_id == 0x17 && opts.has_sp_type &&
                   (opts.sp_type == 0 || opts.sp_type == 4)) {
            /* s_pl17.c:hviper_ck and viper_ck explicitly reset the beam
             * level and time on accepting either command. Point fighter,
             * no team hyper, as established by the fresh-entry scenario. */
            calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("beam_lv[0]"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("beam_time[0]"), calc_int(0));
        } else if (data->char_id == 0x37) {
            /* First round, full health (pl_sub.c:214), before Saotome
             * Shine (s_pl37.c:267-285). Later-round burning_flag is
             * deliberately not assumed clear outside this scenario. */
            calc_map_set(fighter->local, calc_sym("burning_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("burning_end_flag"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(ENGINE_VITAL_MAX));
        } else if (data->char_id == 0x2d && (opts.normal_init ||
                   (opts.has_sp_type && (opts.sp_type == 0 || (m->preview_corner_whiff && opts.sp_type == 1))))) {
            /* s_pl2d.c:flag_clr, power_color, dive_color; round-local
             * state before any Mystic install, orb, or dive. */
            calc_map_set(fighter->local, calc_sym("power_step"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_fire_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dive_flag"), calc_int(0));
            if (opts.airborne == 0) {
                calc_map_set(fighter->fields, calc_sym("char_no.b.grp"), calc_int(0));
                calc_map_set(fighter->fields, calc_sym("char_no.b.no"), calc_int(0));
            }
        } else if (data->char_id == 0x2f) {
            /* Silver Samurai's main mixes named local members and raw
             * tlocal words (s_pl2f.c: TM_SHURIKEN, FL_STEP/TIME/COL).
             * The reviewed initial element and flash state are all clear. */
            calc_map_set(fighter->local, calc_sym("elem"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("elem_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dash_timer"), calc_int(0));
            if (opts.has_sp_type && opts.sp_type == 3 && !m->preview_assist)
                calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(0));
            if (!m->preview_assist && opts.has_sp_type && opts.sp_type == 2)
                calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(0)); /* pl_sub.c:132,151: point fighter */
            calc_map_set(fighter->fields, calc_sym("tlocal[19]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[0]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[16]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[17]"), calc_int(0));
            if (opts.has_sp_type && opts.sp_type == 11) {
                calc_map_set(fighter->local, calc_sym("elem_timer"), calc_int(0));
                calc_map_set(fighter->local, calc_sym("elem_lv"), calc_int(0));
                calc_map_set(fighter->fields, calc_sym("pl_no"), calc_int(0));
            }
        } else if ((data->char_id == 0x1c || data->char_id == 0x1d) &&
                   opts.has_sp_type && opts.sp_type == 6 && !m->preview_assist) {
            /* First round before a weapon selection: PLAYER_WORK is zeroed
             * in pl_sub.c, and pl1c/pl1d_tlocal_init preserve item only.
             * Item zero is the actual ball dispatcher. */
            calc_map_set(fighter->local, calc_sym("item"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("routine_3"), calc_int(0));
        } else if (data->char_id == 0x26 && opts.preview_corner_whiff && opts.has_sp_type &&
                   (opts.sp_type == 3 || opts.sp_type == 4)) {
            /* head_ck/skull_ck record the ground command's stance. */
            calc_map_set(fighter->local,calc_sym("air"),calc_int(0));
        } else if (data->char_id == 0x26 && opts.preview_corner_whiff && opts.has_sp_type &&
                   opts.sp_type == 2 && opts.has_level && (opts.level == 0 || opts.level == 1)) {
            /* warp_ck: the catalog's measured LP/HP command has atck_pk=0. */
            calc_map_set(fighter->fields,calc_sym("routine_3"),calc_int(opts.level));
            calc_map_set(fighter->fields,calc_sym("atck_pk"),calc_int(0));
        } else if (data->char_id == 0x25 && opts.has_sp_type && opts.sp_type == 5) {
            /* First Inferno before any flame history (pl_sub.c:tlocal_clear). */
            calc_map_set(fighter->local, calc_sym("flame_cnt"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("flame_no"), calc_int(0));
        } else if (data->char_id == 0x31) {
            /* Spiral: no glow or Maximum Speed installed at round entry.
             * Do not override the conservative foreign sword-flag reads. */
            calc_map_set(fighter->local, calc_sym("glow"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("glow_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("maxspeed_flag"), calc_int(0));
            /* First Dancing Sword command before any sword is summoned:
             * pl_sub.c:tlocal_clear, s_pl31.c:sp_sword_ck. */
            if (opts.has_sp_type && opts.sp_type == 0) {
                for (int i = 0; i < 6; i++) {
                    char key[32];
                    snprintf(key, sizeof key, "sword_flag[%d]", i);
                    calc_map_set(fighter->local, calc_sym(key), calc_int(0));
                }
            }
        } else if (data->char_id == 0x23) {
            /* s_pl23.c:kouryuu_init, tlocal_clear at round start. */
            calc_map_set(fighter->local, calc_sym("kouryuu_cnt"), calc_int(0));
        } else if (data->char_id == 0x34) {
            calc_map_set(fighter->local, calc_sym("kick_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("color_flag"), calc_int(0));
        } else if (data->char_id == 0x36) {
            /* Fresh tlocal (pl_sub.c:433-436). pl36_main decrements
             * these timers; the sphere's own effect writes shot_timer[0]
             * in its init and move routines. */
            calc_map_set(fighter->local, calc_sym("titan_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("shot_timer[0]"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("hyper_timer"), calc_int(0));
        } else if (data->char_id == 0x38 && opts.preview_strike) {
            /* s_pl38.c:strike_ck accepts a human LK command at level 0
             * only with no active shot timer. The row's command may set
             * strike_level itself (command_versions: HP+LK sets 2). */
            calc_map_set(fighter->local, calc_sym("shot_timer"), calc_int(0));
            if (!opts.preview_local_name || strcmp(opts.preview_local_name, "strike_level"))
                calc_map_set(fighter->local, calc_sym("strike_level"), calc_int(0));
        }
    }
    if (m->preview_assist) {
        /* pl_team.c: change_delay; pl_main.c: act_change_assist_move.
         * At landing, not at the beginning of the partner's entrance. */
        calc_map_set(fighter->fields, calc_sym("pl_personal"), calc_int(opts.assist_personal));
        calc_map_set(fighter->fields, calc_sym("team_type"), calc_int(8));
        calc_map_set(fighter->fields, calc_sym("routine_0"), calc_int(1)); /* PL_FIGHT */
        calc_map_set(fighter->fields, calc_sym("routine_1"), calc_int(0)); /* PL_NORM */
        calc_map_set(fighter->fields, calc_sym("routine_2"), calc_int(1));
        calc_map_set(fighter->fields, calc_sym("routine_3"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("act_st"), calc_int(28)); /* N_CHANGE */
        calc_map_set(fighter->fields, calc_sym("pl_stance"), calc_int(0)); /* STANCE_STAND */
        calc_map_set(fighter->fields, calc_sym("disp_flag"), calc_int(1));
        calc_map_set(fighter->fields, calc_sym("be_flag"), calc_int(1));
        calc_map_set(fighter->fields, calc_sym("change_type"), calc_int(7));
        if (data->char_id == 0x2a && opts.assist_sp_type == 2 && opts.assist_personal == 1) {
            /* pl_sub.c:tlocal_clear before the first partner appearance.
             * Unlike the human command, pl2a_sp_assist does not set DASH_CNT. */
            calc_map_set(fighter->fields, calc_sym("tlocal[1]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[2]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[4]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("tlocal[15]"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("fly_flag"), calc_int(0));
        }
        if (data->char_id == 0x2f && (opts.assist_sp_type == 0 || opts.assist_sp_type == 3))
            calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(1));
        /* First assist with the initial shield attached (shl0b_00_set).
         * Neither Stars nor Charging Star throws the shield. */
        if (data->char_id == 0x0b && (opts.assist_sp_type == 1 || opts.assist_sp_type == 3)) {
            calc_map_set(fighter->local, calc_sym("shield_st"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("guard_flag"), calc_int(0));
        }
        /* pl11_tlocal_init clears charge_cnt; pl11_sp_assist directly
         * selects Charging Stars without charging on a first assist. */
        if (data->char_id == 0x11 && opts.assist_sp_type == 4) {
            calc_map_set(fighter->local, calc_sym("charge_cnt"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("charge_flag"), calc_int(0));
        }
        if (data->char_id == 0x11 && opts.assist_sp_type == 9 && opts.assist_personal == 0)
            calc_map_set(fighter->local, calc_sym("charge_flag"), calc_int(0));
        if (data->char_id == 0x31 && opts.assist_sp_type == 7) {
            /* First partner appearance: no swords yet summoned. */
            for (int i = 0; i < 6; i++) {
                char key[32];
                snprintf(key, sizeof key, "sword_flag[%d]", i);
                calc_map_set(fighter->local, calc_sym(key), calc_int(0));
            }
            calc_map_set(fighter->local, calc_sym("glow"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("glow_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("maxspeed_flag"), calc_int(0));
        }
        if (data->char_id == 0x2d && (opts.assist_sp_type == 0 ||
            (m->preview_corner_whiff && opts.assist_sp_type == 1 && opts.assist_personal == 1 &&
             !strcmp(opts.assist_init,"pl2d_sp_assist")))) {
            calc_map_set(fighter->local, calc_sym("power_step"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_fire_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dive_flag"), calc_int(0));
        }
        /* pl_main.c:act_change_assist_move selects Char_Stand 0 before
         * calling TBL_SP_ASSIST. This is the animation identity at entry,
         * not an extra displayed tick of standing animation. */
        if (data->char_id == 0x09) {
            calc_map_set(fighter->fields, calc_sym("char_no.b.grp"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("char_no.b.no"), calc_int(0));
        }
        /* Cable's beam level helper returns immediately for a partner.
         * Choose the first partner from pl_team.c:change_delay. */
        if ((data->char_id == 0x17 && opts.assist_sp_type == 4) ||
            (data->char_id == 0x12 && opts.assist_sp_type == 0))
            calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(1));
        /* Amingo's assist: the partner's team_no is its slot, 1 or 2 (vs_sys_work.team_w[pl_no][idx], idx 1..2, which
         * the call-in does not write: change_delay, src/pl_team.c:351-388). shl15_00_set copies it into the shot's
         * id (src/shl15_00.c:19), shl15_00_part_set copies that (:37), and the shot only compares the two
         * (src/shl15_00.c:131,209,283), so slot 1 and slot 2 give the same track; the preview shows the first partner,
         * one version. Nothing else an assist's preview reaches branches on the slot: Amingo's own files read team_no
         * only in shl15_00 (:344 reads the opponent's), the run's press check takes any team_no but 0 alike
         * (rr_c_renda_ck, routine_run_engine.c), and pl_main.c's reads of the slot (:1199-1225 after a KO, :1539 the
         * team hyper's gattai) are not on an assist's path. False if the partner tags in before the shot ends. */
        if (data->char_id == 0x15)
            calc_map_set(fighter->fields, calc_sym("team_no"), calc_int(1));
        if (data->char_id == 0x37 && opts.assist_sp_type == 1) {
            /* First-round partner before Saotome Shine; pl37_tlocal_init
             * clears all remaining local fields. */
            calc_map_set(fighter->local, calc_sym("burning_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("burning_end_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("col_timer"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("col_step"), calc_int(0));
            calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(ENGINE_VITAL_MAX));
        }
    }

    if (opts.preview && data->char_id == 0x03) {
        /* s_pl03.c:pl03_main, what an earlier move or dash of Morrigan's would leave: a move shown alone follows none, so
         * no Shell Pierce has freed her air attacks (jump_atk_cnt), no shot is out to dash from, no Horizontal Aerial Soul
         * Fist has turned her, and no dash or colour is running. She is alive: Silhouette Blade's shots ask
         * (shl03_02.c:shl03_02_move). */
        const char *clear[] = {"pierce_free", "shot_dash_cnt", "dash_up", "shot_out", "turn_flag", "col_timer",
                               "dash_ef_flag", "dash_flag"};
        calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(ENGINE_VITAL_MAX));
        for (size_t i = 0; i < sizeof clear / sizeof *clear; i++)
            calc_map_set(fighter->local, calc_sym(clear[i]), calc_int(0));
    }
    if (opts.preview && data->char_id == 0x2d) {
        /* s_pl2d.c:pl2d_main, what a Smash or a Sniper before this move would leave: a move shown alone follows none, so
         * no opponent is dragged and no Smash flies (smash_drag_ck), no tilt and no Sniper counted. He is alive. */
        const char *clear[] = {"drag_no", "arc_flag", "chase_tm", "sniper_tilt", "sniper_cnt"};
        calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(ENGINE_VITAL_MAX));
        for (size_t i = 0; i < sizeof clear / sizeof *clear; i++)
            calc_map_set(fighter->local, calc_sym(clear[i]), calc_int(0));
    }

    m->fighter = fighter;
    if (m->preview_fresh_main && !m->preview_assist && data->char_id == 0x2a &&
        opts.has_sp_type && opts.sp_type == 4 && opts.airborne == 0) {
        /* s_pl2a.c:lattack_ck, first command rather than a second dash. */
        calc_map_set(fighter->fields, calc_sym("tlocal[1]"), calc_int(2));
        calc_map_set(fighter->fields, calc_sym("tlocal[2]"), calc_int(16));
        calc_map_set(fighter->fields, calc_sym("tlocal[4]"), calc_int(1));
        calc_map_set(fighter->fields, calc_sym("tlocal[15]"), calc_int(0));
        calc_map_set(fighter->fields, calc_sym("jump_com_cnt"), calc_int(1));
    }
    if (opts.preview && !opts.preview_throw_opponent && !opts.preview_combo &&
        ((data->char_id == 0x02 && opts.has_sp_type && opts.sp_type == 7 && opts.airborne == 1) ||
         (data->char_id == 0x04 && ((opts.has_sp_type && opts.sp_type == 3 && !m->preview_assist) ||
                                   (m->preview_assist && opts.assist_sp_type == 3))))) {
        /* A single unchanged ordinary rival for the duration of these
         * whiffs. Mummy Drop cannot catch a crouching opponent; source
         * mummy_catch tests that stance before doing the catch check.
         * Crossfire records and compares only the rival character ID. */
        m->preview_hop_target = routine_run_work_new(m->arena, calc_sym("whiff_target"), NULL);
        calc_map_set(m->preview_hop_target->fields, calc_sym("pl_type"), calc_int(0));
        if (data->char_id == 0x04)
            calc_map_set(m->preview_hop_target->fields, calc_sym("pl_stance"), calc_int(1));
        VEC_PUSH(&m->works, m->preview_hop_target);
    }
    if (opts.preview && opts.normal_init && !opts.preview_combo &&
        !opts.airborne && opts.normal_stance == 0 && opts.normal_pk == 1 &&
        opts.normal_no == 2 && opts.normal_lever == 0x0800 &&
        (data->char_id == 0x00 || data->char_id == 0x1e)) {
        /* s_pl00.c:688 and s_pl1e.c:844: the hop's final tick writes
         * the opponent catch-inhibit timer. Retain an ordinary rival
         * record without supplying any unknown geometry or hit state. */
        m->preview_hop_target = routine_run_work_new(m->arena, calc_sym("hop_target"), NULL);
        VEC_PUSH(&m->works, m->preview_hop_target);
    }
    if (m->preview_wall_action == 5) {
        /* s_pl05.c:stick_dash_jump only tests the target's character
         * identity for the Abyss camera exception. Choose an ordinary
         * Ryu opponent; all positions and other target fields remain unknown. */
        m->preview_wall_target = routine_run_work_new(m->arena, calc_sym("wall_target"), NULL);
        calc_map_set(m->preview_wall_target->fields, calc_sym("pl_type"), calc_int(0));
        VEC_PUSH(&m->works, m->preview_wall_target);
    }
    m->airborne = opts.airborne;
    m->entry = calc_sym("");
    tlocals = routine_run_tlocal_statics(stem);
    it = 0;
    while (calc_set_next(tlocals, &it, &sym)) {
        calc_map_set(m->statics, sym, routine_run_val_local(routine_run_local_new(m->arena, fighter)));
    }
    calc_set_free(tlocals);

    VEC_PUSH(&m->works, fighter);
    smap_init(&m->inert_memo);
    m->stop_lo = 0;
    m->stop_hi = -1;
    m->flash_tick = calc_none();
    m->cur_func = calc_sym("");
    m->vs = routine_run_vssys_new(m->arena, m, false);
    m->scr = routine_run_vssys_new(m->arena, m, true);
    m->expanding = calc_set_new();
    smap_init(&m->ftabs);
    smap_init(&m->itabs);
    m->main_float_writes = calc_set_new();
    return m;
}
