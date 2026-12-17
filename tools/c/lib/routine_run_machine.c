/* routine_run_machine: Machine.__init__ and every method of Machine in routine_run.py (except Machine.truth, which is in
 * routine_run_value.c): animation stepping, field reads/writes, expression evaluation, calls, statement execution,
 * unknown-if joins, snapshots and main-routine path exploration. */
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "code_timing.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_bee.h"
#include "routine_run_grav.h"
#include "char_props.h"
#include "routine_run_coil.h"
#include "routine_run_machine.h"
#include "input_log.h"
#include "frame_data.h"
#include "pl_dat.h"
#include "util.h"

/* ---- small helpers ---- */

static void set_cleanup(void *p) { calc_set_free(p); }

static bool type_width(const char *w, int *bits, bool *is_signed)
{
    static const struct {
        const char *name;
        int bits;
        bool is_signed;
    } tbl[] = {
        {"Uint8", 8, false},  {"Sint8", 8, true},   {"Uint16", 16, false},
        {"Sint16", 16, true}, {"Uint32", 32, false}, {"Sint32", 32, true},
    };
    for (size_t i = 0; i < sizeof tbl / sizeof tbl[0]; i++) {
        if (!strcmp(w, tbl[i].name)) {
            *bits = tbl[i].bits;
            *is_signed = tbl[i].is_signed;
            return true;
        }
    }
    return false;
}

/* Strip leading/trailing Python whitespace and return a slice of at most max_len bytes (malloc'ed). */
static char *strip_clip(const char *s, size_t max_len)
{
    char *st = util_py_strip(s);
    if (strlen(st) > max_len) st[max_len] = 0;
    return st;
}

static bool has_word(const CalcSym *words, size_t nwords, const char *w)
{
    for (size_t i = 0; i < nwords; i++)
        if (!strcmp(words[i], w)) return true;
    return false;
}

/* ---- Machine.__init__ / free ---- */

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
            calc_map_set(fighter->fields,calc_sym("vital_new"),calc_int(200));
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
            calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(200));
        } else if (data->char_id == 0x2d && (opts.normal_init ||
                   (opts.has_sp_type && (opts.sp_type == 0 || (m->preview_corner_whiff && opts.sp_type == 1))))) {
            /* s_pl2d.c:flag_clr, power_color, dive_color; round-local
             * state before any Mystic install, orb, or dive. */
            calc_map_set(fighter->local, calc_sym("power_step"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_fire_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("orb_flag"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("dive_flag"), calc_int(0));
            if (opts.has_sp_type && (opts.sp_type == 0 || (m->preview_corner_whiff && opts.sp_type == 1)))
                calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(200));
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
            calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(200));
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
            calc_map_set(fighter->fields, calc_sym("vital_new"), calc_int(200));
        }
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

void rr_machine_free(RrMachine *m)
{
    size_t it;
    const char *k;
    SmapVal v;
    if (!m) return;
    VEC_FREE(&m->decisions);
    calc_set_free(m->main_writes);
    calc_map_free(m->main_consts);
    calc_map_free(m->main_kept);
    free(m->main_failed);
    VEC_FREE(&m->main_guards);
    if (m->pending) {
        it = 0;
        while (smap_next(m->pending, &it, &k, &v)) {
            strlist_free(v.p);
            free(v.p);
        }
        smap_free(m->pending);
        free(m->pending);
    }
    calc_map_free(m->statics);
    VEC_FREE(&m->works);
    VEC_FREE(&m->trace);
    VEC_FREE(&m->uncounted);
    VEC_FREE(&m->spawns);
    smap_free(&m->inert_memo);
    VEC_FREE(&m->spawned);
    VEC_FREE(&m->states);
    VEC_FREE(&m->ticks);
    VEC_FREE(&m->freeze_ticks);
    VEC_FREE(&m->countdowns);
    VEC_FREE(&m->steppers);
    VEC_FREE(&m->hit_reads);
    calc_set_free(m->expanding);
    if (m->preview) {
        it = 0;
        while (smap_next(&m->ftabs, &it, &k, &v)) {
            csrc_tables_free(v.p);
            free(v.p);
        }
    }
    smap_free(&m->ftabs);
    it = 0;
    while (smap_next(&m->itabs, &it, &k, &v)) {
        csrc_int_tables_free(v.p);
        free(v.p);
    }
    smap_free(&m->itabs);
    calc_set_free(m->main_float_writes);
    calc_map_free(m->main_float_vals);
    VEC_FREE(&m->moved);
    calc_arena_free(m->arena);
    free(m);
}

/* ---- animation ---- */

RrStatus rr_load_row(RrMachine *m, RrWork *w, int32_t idx)
{
    /* the field names, interned once (a symbol lives for the process): a run loads a row at every frame */
    static CalcSym prm, type, ctr, end_flag, flag1, flag2, atck_flag, rival;
    const CGFrame *r;
    if (!prm) {
        type = calc_sym("cg_type");
        ctr = calc_sym("cg_ctr");
        end_flag = calc_sym("cg_end_flag");
        flag1 = calc_sym("cg_flag1");
        flag2 = calc_sym("cg_flag2");
        atck_flag = calc_sym("cg_atck_flag");
        rival = calc_sym("cg_rival");
        prm = calc_sym("cg_prm"); /* last: it marks the others set */
    }
    if (w == m->preview_throw_target)
        return rr_unknown("victim animation is not in the fighter's row table");
    if (idx < 0 || (size_t)idx >= m->data->rows.n) return rr_unknown("the animation runs past the character's rows");
    r = &m->data->rows.v[idx];
    w->cur = idx;
    calc_map_set(w->fields, prm, calc_int(routine_run_wrap(r->prm, 8, true)));
    calc_map_set(w->fields, type, calc_int(routine_run_wrap(r->ftype, 8, true)));
    calc_map_set(w->fields, ctr, calc_int(routine_run_wrap(r->ctr, 8, true)));
    calc_map_set(w->fields, end_flag, calc_int(routine_run_wrap(r->end, 8, true)));
    calc_map_set(w->fields, flag1, calc_int(r->flag1 & 255));
    /* CG( pl_w ) = *( CHAR_DATA * )pl_w->cg_adrs copies the frame's cg_flag2 too (src/pl_char.c:105,121;
     * include/pl_data.h:123); an effect frame has none (make_frame leaves 0), and ef_char_set clears it
     * (src/pl_char.c:28,36). Read by pls15_02_hold (src/pls15_02.c:81). */
    calc_map_set(w->fields, flag2, calc_int(r->flag2 & 255));
    calc_map_set(w->fields, atck_flag, calc_int(r->atck & 255));
    calc_map_set(w->fields, rival, calc_int(routine_run_wrap(r->rival & 0xFFFF, 16, true)));
    return RS_OK;
}

static RrStatus field_int_sub(const RrWork *w, const char *fname, const char *op, int64_t *out)
{
    CalcVal v;
    if (!calc_map_get(w->fields, calc_sym(fname), &v)) return rr_internal("KeyError", "'%s'", fname);
    if (v.kind != CV_INT) return rr_internal("TypeError", "unsupported operand type(s) for %s: 'NoneType' and 'int'", op);
    *out = v.u.i;
    return RS_OK;
}

static RrStatus rr_next_row(RrMachine *m, const RrWork *w, int32_t *out)
{
    int64_t ef;
    RrStatus st = field_int_sub(w, "cg_end_flag", "&", &ef);
    if (st != RS_OK) return st;
    if (ef & 0x80) {
        int64_t tgt = -1;
        frame_data_map_get(&m->data->loop, w->cur, &tgt);
        if (tgt < 0) return rr_unknown("an END row without a loop target");
        *out = (int32_t)tgt;
        return RS_OK;
    }
    *out = w->cur + 1;
    return RS_OK;
}

static RrStatus rr_check_hold(const RrMachine *m, const RrWork *w)
{
    /* pl_char_move decrements the signed byte counter, including -1;
     * it stays on this row until the counter reaches zero (255 calls)
     * or the move's code explicitly changes animation. Preview records
     * the actual visits, rather than assigning a guessed hold duration.
     * Preserve the timing generator's existing conservative policy. */
    if (!m->preview && (m->data->rows.v[w->cur].ctr & 255) == 255)
        return rr_unknown("a hold row (cg_ctr 255)");
    return RS_OK;
}

/* A frame of pl_char_set2 or ef_char_set2 past the animation's END_OF_DATA row (src/pl_char.c:150 cg_adrs +=
 * frame * sizeof( CHAR_DATA ), :55 cg_adrs + frame * sizeof( EF_CHAR_DATA )) reads the bytes that follow that row in
 * the character's file. The game holds the file in one buffer: the port is built with TARGET_DC
 * (ports/CMakeLists.txt:540), which reads PLxx_DAT.BIN whole to pl_data_adrs_tbl (src/dc/am_load.c:896, pl_data_req)
 * and takes char_adrs = FILE_PART( adrs, 5 ) (src/tex_load.c:134); an effect's char_adrs is the fighter's
 * (CHAR_PART_COPY, include/pl_work.h:644). So the layout is the disc's file (ports/build-dist/disc, read once per
 * character; the run's own data when it was read from there): the run's flat row k + 1 is those bytes when an
 * animation of the file starts at the file offset (k + 1 - start_idx) rows after this animation's own, with rows of the
 * same size, the run's rows put that animation's first row at flat row k + 1, and that row is the file's. Cable's 27:17,
 * 27:18 and 27:19 lie back to back in PL17_DAT.BIN Part 5 (offsets 23948, 23972 and 23988, rows of eight bytes, no loop
 * word after 27:17's or 27:18's last row; data/char_17.c:2509-2526 has no CG_NEXT for them, and the compiler lays the
 * declarations end to end, c_data_compile_char_bin), so pls17_00_move2's frames 3 to 7 (src/pls17_00.c:181, cg_rival's
 * high byte 4 to 8 on Viper Beam's rows, data/char_17.c:1336-1366) are 27:18's and 27:19's rows. Another layout of the
 * file (other bytes between the two animations) makes the check fail, and the frame stays unknown. */
static const FdPlDatCharData *rr_disc_data(int64_t char_id)
{
    static FdPlDatCharData cache[256];
    static signed char state[256]; /* 0 not read, 1 read, -1 not readable */
    char *err = NULL;
    if (char_id < 0 || char_id > 255) return NULL;
    if (!state[char_id]) {
        state[char_id] = frame_data_load_char_binary(calc_root(), char_id, NULL, &cache[char_id], &err) == FD_OK ? 1 : -1;
        free(err);
    }
    return state[char_id] > 0 ? &cache[char_id] : NULL;
}

static bool rr_row_after_end_in_file(const FdPlDatCharData *d, int64_t g, int64_t a, int64_t start_idx, int64_t k)
{
    const FdPlDatCharData *f = d->has_image && d->source && !strcmp(d->source, "binary") ? d : rr_disc_data(d->char_id);
    const IntVec *t = f ? frame_data_group_table(&f->group_tables, g) : NULL;
    int64_t size, want, at;
    if (!t || a < 0 || (size_t)a >= t->n || k + 1 >= (int64_t)d->rows.n ||
        d->rows.v[k + 1].is_ef != d->rows.v[start_idx].is_ef)
        return false;
    size = d->rows.v[start_idx].is_ef ? FRAME_DATA_EF_FRAME_SIZE : FRAME_DATA_CG_FRAME_SIZE;
    want = t->v[a] + (k + 1 - start_idx) * size;
    for (size_t i = 0; i < f->start.n; i++) {
        int64_t g2 = frame_data_ga_group(f->start.ent[i].key), a2 = frame_data_ga_anim(f->start.ent[i].key), fi;
        const IntVec *t2 = frame_data_group_table(&f->group_tables, g2);
        const CGFrame *r, *q;
        if (!t2 || a2 < 0 || (size_t)a2 >= t2->n || t2->v[a2] != want) continue;
        if (!frame_data_map_get(&d->start, f->start.ent[i].key, &at) || at != k + 1) continue;
        fi = f->start.ent[i].val;
        if (fi < 0 || fi >= (int64_t)f->rows.n) continue;
        r = &f->rows.v[fi];
        q = &d->rows.v[k + 1];
        if (r->is_ef == q->is_ef && r->prm == q->prm && r->ftype == q->ftype && r->ctr == q->ctr && r->end == q->end &&
            r->spr == q->spr)
            return true;
    }
    return false;
}

RrStatus rr_char_set(RrMachine *m, RrWork *w, int64_t grp, int64_t no, int64_t frame)
{
    if (w == m->preview_throw_target)
        return rr_unknown("victim animation is not in the fighter's row table");
    int64_t g = grp & 255, a = no & 255, start_idx;
    RrStatus st;
    CalcVal ctr;
    RrRunState rs;
    calc_map_set(w->fields, calc_sym("char_no.b.grp"), calc_int(g));
    calc_map_set(w->fields, calc_sym("char_no.b.no"), calc_int(a));
    if (!frame_data_map_get(&m->data->start, frame_data_ga_key(g, a), &start_idx)) {
        return rr_unknown("no animation %lld:%lld", (long long)grp, (long long)no);
    }
    if (frame != 0) {
        /* the frame counts rows from the animation's first (src/pl_char.c:55 cg_adrs + frame * sizeof( EF_CHAR_DATA ));
         * one past its END_OF_DATA row is the file's next bytes, held only where rr_row_after_end_in_file shows them to
         * be the rows of the animation that follows */
        if (frame < 0 || start_idx + frame >= (int64_t)m->data->rows.n)
            return rr_unknown("a frame past the end of animation %lld:%lld: %lld", (long long)g, (long long)a,
                              (long long)frame);
        for (int64_t k = start_idx; k < start_idx + frame; k++) {
            if ((m->data->rows.v[k].end & 0x80) && !rr_row_after_end_in_file(m->data, g, a, start_idx, k))
                return rr_unknown("a frame past the end of animation %lld:%lld: %lld", (long long)g, (long long)a,
                                  (long long)frame);
        }
    }
    rs.tick = m->tick;
    rs.group = (int32_t)g;
    rs.anim = (int32_t)a;
    rs.first_row = (int32_t)(start_idx + frame);
    rs.normal_continuation = m->preview_normal_step && w == m->fighter &&
        !(m->fx && m->fx_ops && m->fx_ops->in_effect(m)) &&
        !calc_set_has(w->poisoned, calc_sym("act_st")) &&
        !calc_set_has(w->poisoned, calc_sym("routine_1")) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("act_st")), calc_int(20)) &&
        routine_run_val_eq(routine_run_work_get(w, calc_sym("routine_1")), calc_int(0));
    VEC_PUSH(&m->states, rs);
    if ((st = rr_load_row(m, w, (int32_t)(start_idx + frame))) != RS_OK) return st;
    if (calc_map_get(w->fields, calc_sym("cg_ctr"), &ctr) && routine_run_val_eq(ctr, calc_int(0))) {
        int n = 0;
        for (;;) {
            int32_t nxt = 0;
            if ((st = rr_next_row(m, w, &nxt)) != RS_OK) return st;
            if ((st = rr_load_row(m, w, nxt)) != RS_OK) return st;
            n++;
            if (!calc_map_get(w->fields, calc_sym("cg_ctr"), &ctr) || !routine_run_val_eq(ctr, calc_int(0))) break;
            if (n > 512) return rr_unknown("rows of ctr 0 without an end");
        }
    }
    return rr_check_hold(m, w);
}

RrStatus rr_char_move(RrMachine *m, RrWork *w, int64_t *out)
{
    int64_t end = 0, ctr, c;
    RrStatus st;
    if (w->cur < 0) return rr_unknown("pl_char_move before any animation is set");
    if ((st = field_int_sub(w, "cg_ctr", "-", &ctr)) != RS_OK) return st;
    c = routine_run_wrap(ctr - 1, 8, true);
    calc_map_set(w->fields, calc_sym("cg_ctr"), calc_int(c));
    if (c == 0) {
        int n = 0;
        for (;;) {
            int64_t ef;
            int32_t nxt = 0;
            CalcVal cur_ctr;
            if ((st = field_int_sub(w, "cg_end_flag", "&", &ef)) != RS_OK) return st;
            end = routine_run_wrap(ef & 0x80, 8, true);
            if ((st = rr_next_row(m, w, &nxt)) != RS_OK) return st;
            if ((st = rr_load_row(m, w, nxt)) != RS_OK) return st;
            n++;
            if (!calc_map_get(w->fields, calc_sym("cg_ctr"), &cur_ctr) || !routine_run_val_eq(cur_ctr, calc_int(0))) break;
            if (n > 512) return rr_unknown("rows of ctr 0 without an end");
        }
        if ((st = rr_check_hold(m, w)) != RS_OK) return st;
    }
    *out = end;
    return RS_OK;
}

RrStatus routine_run_frame_jump(RrMachine *m, RrWork *w)
{
    CalcVal prm = routine_run_work_get(w, calc_sym("cg_prm"));
    int64_t c, dummy, ctr;
    int32_t p, target;
    RrStatus st;
    if (prm.kind != CV_INT || prm.u.i >= 0) return RS_OK;
    c = prm.u.i & 0xFF;
    p = w->cur;
    if ((st = rr_char_move(m, w, &dummy)) != RS_OK) return st;
    if (routine_run_val_eq(calc_int(c), routine_run_work_get(w, calc_sym("cg_prm")))) return RS_OK;
    if (!(c & 0x40)) {
        int64_t off = c & 15;
        if (!off) return RS_OK;
        target = p - (int32_t)(off - 1);
        if (target < 0) return rr_unknown("pl_frame_jump jumps before the animation's rows");
        for (int32_t k = target; k < p; k++) {
            if (m->data->rows.v[k].end & 0x80) return rr_unknown("pl_frame_jump jumps before the animation's rows");
        }
    } else {
        int64_t bytes_fwd = (c & 0x3F) * 4;
        if (bytes_fwd % 20 != 0) return rr_unknown("pl_frame_jump forward offset is not a multiple of sizeof(CHAR_DATA)");
        target = p + (int32_t)(bytes_fwd / 20);
        if (target >= (int32_t)m->data->rows.n) return rr_unknown("pl_frame_jump jumps past the animation's rows");
        for (int32_t k = p; k < target; k++) {
            if (m->data->rows.v[k].end & 0x80) return rr_unknown("pl_frame_jump jumps past the animation's rows");
        }
    }
    if ((st = rr_load_row(m, w, target)) != RS_OK) return st;
    if ((st = field_int_sub(w, "cg_ctr", "+", &ctr)) != RS_OK) return st;
    calc_map_set(w->fields, calc_sym("cg_ctr"), calc_int(routine_run_wrap(ctr + 1, 8, true)));
    return rr_char_move(m, w, &dummy);
}

/* ---- reads and writes ---- */

static RrStatus rr_int_pointer(RrMachine *m, CalcVal base, int64_t delta, int bits, CalcVal *out);

/* PL2F_LOCAL_W overlays the same tlocal words. Keep one canonical
 * storage location for the install timer and level, rather than two
 * independent values. Only the reviewed install context uses this. */
static CalcSym rr_elem_alias(RrMachine *m, RrWork *w, CalcSym name)
{
    if (!m->preview_fresh_main || m->data->char_id != 0x2f || w != m->fighter ||
        !m->entry || strcmp(m->entry,"sp_elem_k")) return NULL;
    if (!strcmp(name,"tlocal[6]")) return calc_sym("elem_timer");
    if (!strcmp(name,"tlocal[21]")) return calc_sym("elem_lv");
    return NULL;
}

RrStatus routine_run_read(RrMachine *m, CalcVal obj, CalcSym name, CalcVal *out)
{
    if (routine_run_is_work(obj)) {
        RrWork *w = obj.u.work;
        CalcSym alias = rr_elem_alias(m,w,name);
        if (alias) {
            RrLocal l = {w};
            *out = routine_run_local_get(&l,alias);
            return RS_OK;
        }
        /* pl_sub.c:780-786: previous relative switch follows the
         * preceding raw input. After the unknown activation window,
         * an explicitly released human Inferno has neither direction. */
        if (m->preview_fresh_main && m->data->char_id == 0x25 &&
            m->entry && !strcmp(m->entry, "sp_inferno") && w == m->fighter &&
            (!m->presses || m->preview_release_after_command) &&
            m->has_held_switch && !m->held_switch &&
            m->tick > ROUTINE_RUN_HOLD_TICKS + 1 && !strcmp(name, "pl_sw_old")) {
            *out = calc_int(0);
            return RS_OK;
        }
        bool is_press = routine_run_is_button_press(name);
        if (is_press || routine_run_is_button_held(name)) {
            /* pl_sub.c:780-786: UP is unchanged by relative facing.
             * This scenario holds UP after activation; the source's
             * maximum_dash_start samples the relative held lever. */
            if (m->preview_dynamic_camera && m->data->char_id==0x0c &&
                w==m->fighter && m->has_held_switch && m->held_switch==0x2000 &&
                m->tick>ROUTINE_RUN_HOLD_TICKS && !strcmp(name,"pl_new_lvbt")) {
                *out=calc_int(0x2000);
                return RS_OK;
            }
            if (m->preview_fresh_main && m->data->char_id == 0x2a && w == m->fighter &&
                !m->preview_assist && m->tick == 1 && !m->held_switch &&
                !strcmp(name,"pl_new_lvbt") && m->cur_func && !strcmp(m->cur_func,"lattack_init")) {
                *out = calc_int(0x0140);
                return RS_OK;
            }
            /* Cable's accepted 236+LP/HP or 236+PP command sets the
             * activation edge on the first action tick (s_pl17.c:
             * viper_ck/hviper_ck; pl_com.c:com_sw_set). Only model
             * this explicit human, fresh-point-fighter scenario. */
            if (m->preview_fresh_main && m->data->char_id == 0x17 && w == m->fighter &&
                !m->preview_assist && !m->presses && m->tick == 1 && !strcmp(name,"pl_now_lvbt")) {
                if (!strcmp(m->entry,"sp_hviper")) { *out = calc_int(0x0300); return RS_OK; }
                if (!strcmp(m->entry,"sp_viper")) {
                    CalcVal level = routine_run_work_get(w,calc_sym("atck_level"));
                    if (!calc_set_has(w->poisoned,calc_sym("atck_level")) && level.kind == CV_INT &&
                        (level.u.i == 0 || level.u.i == 1)) {
                        *out = calc_int(level.u.i ? 0x0100 : 0x0200);
                        return RS_OK;
                    }
                }
            }
            if (m->preview_coil) { /* routine_run_coil.c: Omega's scripted input after the capture */
                RrStatus cs;
                if (rr_coil_input(m, w, name, out, &cs)) return cs;
            }
            int32_t lim = is_press ? 1 : ROUTINE_RUN_HOLD_TICKS;
            RrTraceRec tr;
            bool explicit_switch = w == m->fighter && m->has_held_switch && !strcmp(name, "pl_sw_new");
            bool released_edge = w == m->fighter && ((m->preview_wall_action && is_press) || m->preview_assist ||
                (m->preview_release_after_command && m->tick > 1));
            if (!explicit_switch && !released_edge && m->presses) {
                return rr_unknown("a button read (%s) while the job's input presses buttons during the move", name);
            }
            if (!explicit_switch && !released_edge && m->tick <= lim) {
                if (m->join_unknown) {
                    *out = calc_none();
                    return RS_OK;
                }
                return rr_unknown("%s (%s) read at tick %d, while the command's press is down",
                                  is_press ? "a press edge" : "a held button", name, m->tick);
            }
            tr.tick = m->tick;
            tr.func = m->cur_func;
            tr.line = m->cur_line;
            tr.field = name;
            VEC_PUSH(&m->trace, tr);
            *out = calc_int(explicit_switch ? m->held_switch : 0);
            return RS_OK;
        }
        if (!strcmp(name, "tlocal")) {
            *out = routine_run_val_local(routine_run_local_new(m->arena, w));
            return RS_OK;
        }
        if (routine_run_float_prefix(name) || calc_set_has(m->hooks->float_fields, name)) {
            *out = calc_none();
            return RS_OK;
        }
        if (m->preview_coil && rr_coil_engine_read(m, w, name, out)) return RS_OK; /* routine_run_coil.c */
        if (routine_run_is_engine_field(name) ||
            (m->preview_corner_whiff && m->data->char_id == 0x34 && w->fx &&
             !strcmp(w->fx->stem,"shl34_00") && !strcmp(name,"work_next")))
            return routine_run_work_engine_read(m, w, name, out);
        if (calc_set_has(w->poisoned, name)) {
            *out = calc_none();
            return RS_OK;
        }
        CalcVal held;
        if (m->preview && w == m->fighter && !strcmp(name, "hyper_stop_flag") &&
            !calc_map_get(w->fields, name, &held) && m->flash_tick.kind == CV_INT && m->freeze.kind == CV_INT &&
            m->tick > m->flash_tick.u.i && !(m->stop_lo <= m->tick && m->tick <= m->stop_hi)) {
            /* The fighter's own flash set its bit (src/pl_sub.c:1568-1570 hyper_stop_set) and the stop is over
             * once the run's freeze is: the stop ends by pl_hyper_stop_ck or pl_hyper_stop_clr clearing the flag
             * (src/pl_sub.c:1583,1598, src/all_move.c:59-73), and the run steps the fighter again only after the
             * freeze it measured (vs_sys_work.game_stop is read from the same window). A second flash is refused
             * (rr_c_hyper_start), so nothing sets it again. */
            *out = calc_int(0);
            return RS_OK;
        }
        CalcVal ef = routine_run_work_get(m->fighter,calc_sym("ef_w"));
        if (m->preview && w->fx && !w->fx->linked &&
            ef.kind == CV_WORK && ef.u.work == w &&
            (m->data->char_id == 0x14 || m->data->char_id == 0x37)) {
            *out = calc_none();
            return RS_OK;
        }
        /* These chains traverse the same live list maintained by work_get/free. */
        if (m->preview && m->data->char_id == 0x30 && w->fx && w->fx->linked &&
            !strcmp(w->fx->stem,"shl30_01") && !strcmp(name,"frame_box_tbl")) {
            *out = routine_run_val_opaque(routine_run_opaque_new(m->arena,calc_sym("coil_frame_box_table")));
            return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x30 && w->fx && w->fx->linked &&
            !strcmp(w->fx->stem,"shl30_03") && !strcmp(name,"frame_box_tbl")) {
            *out = routine_run_val_opaque(routine_run_opaque_new(m->arena,calc_sym("strike_frame_box_table")));
            return RS_OK;
        }
        /* hit_work.c:174-195 preserves the freed node's work_next. The
         * Strike retract routines explicitly free a pair in that order. */
        if (m->preview && m->data->char_id == 0x30 && w->fx && !w->fx->linked &&
            !strcmp(w->fx->stem,"shl30_03") && !strcmp(name,"work_next") && m->cur_func &&
            (!strcmp(m->cur_func,"shl30_03_head_wind") || !strcmp(m->cur_func,"shl30_03_part_wind"))) {
            RrWork *next = w->fx->behind;
            if (!next || !next->fx || !next->fx->linked || strcmp(next->fx->stem,"shl30_03"))
                return rr_unknown("Strike retract has no live adjacent part");
            *out = routine_run_val_work(next);
            return RS_OK;
        }
        /* hit_work.c:98-155: a live work's neighbours in its list are the run's own links. */
        if (m->preview && w->fx && w->fx->linked &&
            (!strcmp(name,"work_prev") || !strcmp(name,"work_next"))) {
            bool before = !strcmp(name,"work_prev");
            RrWork *neighbor = before ? w->fx->before : w->fx->behind;
            /* A lost neighbour is still in the game's list: that link is not known. */
            if (before ? w->fx->before_unknown : w->fx->behind_unknown) *out = calc_none();
            else *out = neighbor ? routine_run_val_work(neighbor) : calc_int(0);
            return RS_OK;
        }
        /* shl30_01_end frees each of the 14 parts before walking its
         * retained behind pointer. Only the same head's live parts
         * may be reached through this otherwise dead node. */
        if (m->preview && m->data->char_id == 0x30 && w->fx && !w->fx->linked &&
            !strcmp(w->fx->stem,"shl30_01") && !strcmp(name,"work_next") &&
            m->cur_func && !strcmp(m->cur_func,"shl30_01_end")) {
            RrWork *next = w->fx->behind;
            CalcVal head = routine_run_work_get(w,calc_sym("master_w"));
            if (!next || !next->fx || !next->fx->linked || strcmp(next->fx->stem,"shl30_01") ||
                head.kind != CV_WORK || !routine_run_val_eq(head,routine_run_work_get(next,calc_sym("master_w"))))
                return rr_unknown("Coil free traversal left its chain");
            *out = routine_run_val_work(next);
            return RS_OK;
        }
        /* the still opponent's hit stop, which no shot has written (rrx_still_rival_hit_stop) */
        if (m->preview && w == m->preview_still_rival && !strcmp(name, "hit_stop") &&
            !calc_map_get(w->fields, name, NULL))
            return rrx_still_rival_hit_stop(m, out);
        *out = routine_run_work_get(w, name);
        return RS_OK;
    }
    /* The head's short EF row is distinct from the static CHAR_DATA
     * assigned to nw. Resolve the actual cast, not the static record. */
    if (m->preview && m->data->char_id == 0x30 && obj.kind == CV_OPAQUE &&
        !strcmp(obj.u.opaque->label,"strike_short_row") && !strcmp(name,"frame_box_no") &&
        m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl30_03")) {
        int64_t box;
        if (!frame_data_map_get(&m->data->omega_short_box,obj.u.opaque->row,&box))
            return rr_unknown("Strike head's short-row cast is not a bounded frame-box index");
        *out = calc_int(box);
        return RS_OK;
    }
    if (m->preview && m->data->char_id == 0x30 && obj.kind == CV_OPAQUE &&
        !strcmp(obj.u.opaque->label,"shl30_01_char") && !strcmp(name,"frame_box_no") &&
        m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl30_01")) {
        /* shl30_01.c:109: the dedicated collision record, not the short sprite row.
         * Its twelfth and last initializer is the Uint16 frame_box_no at offset 0x12. */
        PyReMatch *match = pyre_search(pyre_cached("static\\s+CHAR_DATA\\s+shl30_01_char\\s*=\\s*\\{\\s*(?:0\\s*,\\s*){11}0x2e\\s*\\}",0),
            m->fx->cur_file->stripped,0,PYRE_END);
        if (!match || m->data->frame_boxes.n <= 0x2e) { pyre_match_free(match); return rr_unknown("unreviewed Coil collision record"); }
        pyre_match_free(match);
        *out = calc_int(0x2e);
        return RS_OK;
    }
    if (obj.kind == CV_LOCAL || routine_run_is_scratch(obj) || routine_run_is_vssys(obj)) {
        return routine_run_obj_get(m, obj, name, out);
    }
    return rr_unknown("a field of a pointer the run does not hold: %s", name);
}

/* Whether own is the own area (EF_WK( w )->work) of a live effect work of the run. */
static bool rr_fx_own_live(const RrMachine *m, const RrWork *own)
{
    for (int k = 0; k <= RRX_W_DM; k++)
        for (RrWork *w = m->fx->top[k]; w; w = w->fx->behind)
            if (w->fx->linked && w->fx->own == own) return true;
    return false;
}

/* A pointer to a member of a live effect's own area (RX_ADDR makes it). */
static bool rr_lw_member(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->owner && v.u.opaque->member &&
           !strcmp(v.u.opaque->label, "lw_member");
}

/* A pointer to an integer static of an effect file (src/shl12_00.c:7,177 tp = &shl12_00_time): *p reads and writes
 * the static, at its declared width. */
static bool rr_static_ref(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->statics && v.u.opaque->member &&
           !strcmp(v.u.opaque->label, "static_ref");
}

/* &name of a file static declared `static Sint16 name = 20 ;` (or another integer type) in the effect file run now */
static bool rr_static_ref_make(RrMachine *m, CalcMap *vars, const char *name, CalcVal *out)
{
    if (!m->preview || !m->fx || !m->fx->cur_file || !m->fx->cur_file->stripped || !m->statics ||
        calc_map_get(vars, name, NULL) || !calc_map_get(m->statics, name, NULL))
        return false;
    StrBuf pat;
    sb_init(&pat);
    sb_printf(&pat, "^[ \\t]*static[ \\t]+([SU]int(?:8|16|32))[ \\t]+%s[ \\t]*(?:=[^;,]*)?;", name);
    PyReMatch *dm = pyre_search(pyre_cached(pat.s, PYRE_M), m->fx->cur_file->stripped, 0, PYRE_END);
    sb_free(&pat);
    if (!dm) return false;
    char *ty = pyre_m_group(dm, 1);
    int bits = atoi(ty + 4);
    bool uns = ty[0] == 'U';
    free(ty);
    pyre_match_free(dm);
    RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("static_ref"));
    o->member = calc_sym(name);
    o->statics = m->statics;
    o->width = ROUTINE_RUN_WIDTH(bits, !uns);
    *out = routine_run_val_opaque(o);
    return true;
}

static RrStatus rr_static_ref_get(const RrOpaque *o, CalcVal *out)
{
    if (!calc_map_get(o->statics, o->member, out) || out->kind != CV_INT)
        return rr_unknown("a static the run does not hold: %s", o->member);
    return RS_OK;
}

static RrStatus rr_static_ref_set(const RrOpaque *o, CalcVal v)
{
    if (v.kind == CV_INT)
        v = calc_int(routine_run_wrap(v.u.i, routine_run_width_bits(o->width), routine_run_width_signed(o->width)));
    calc_map_set(o->statics, o->member, v.kind == CV_INT ? v : calc_none());
    return RS_OK;
}

static bool rr_field_view(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->owner && v.u.opaque->member &&
           !strcmp(v.u.opaque->label, "field_view");
}

/* The base of base[k] that may be a field view: a variable holding one, or a call of an upper-case macro
 * (SHL06_00_FLASH( ew )[0], shl06_00.c:145). */
static bool rr_struct_view(CalcVal v)
{
    return v.kind == CV_OPAQUE && v.u.opaque && v.u.opaque->vs && !strcmp(v.u.opaque->label, "struct_view");
}

static RrStatus rr_field_view_get(RrMachine *m, const RrOpaque *o, int64_t k, CalcVal *out);

/* view->member of a pointer to a struct laid over a work's fields: the member's elements, as a field view (*scalar
 * false), or the field view of a scalar member (*scalar true), whose element 0 is its value. */
static RrStatus rr_struct_member_view(RrMachine *m, CalcVal v, const char *name, CalcVal *out, bool *scalar)
{
    const RrViewStruct *vs = v.u.opaque->vs;
    for (size_t i = 0; i < vs->n; i++) {
        RrOpaque *o;
        if (strcmp(vs->m[i].name, name)) continue;
        o = routine_run_opaque_new(m->arena, calc_sym("field_view"));
        *o = *v.u.opaque;
        o->label = calc_sym("field_view");
        o->vs = NULL;
        o->row += vs->m[i].off;
        o->width = vs->m[i].width;
        *out = routine_run_val_opaque(o);
        *scalar = vs->m[i].scalar;
        return RS_OK;
    }
    return rr_unknown("a member the struct view does not have: %s", name);
}

/* view->member read: an array member is its field view; a scalar member is its value (src/pls2e_00.c:10-14
 * PLS2E_00_W over spd, lw->anim_no). */
static RrStatus rr_struct_member(RrMachine *m, CalcVal v, const char *name, CalcVal *out)
{
    bool scalar = false;
    RrStatus st = rr_struct_member_view(m, v, name, out, &scalar);
    if (st != RS_OK || !scalar) return st;
    return rr_field_view_get(m, out->u.opaque, 0, out);
}

/* view->member[k] in an expression: the base of an index that may be a field view. */
static bool rr_struct_member_expr(const RrExpr *e, CalcMap *vars)
{
    CalcVal v;
    return e->kind == RX_MEM && e->a && e->a->kind == RX_ID && calc_map_get(vars, e->a->s, &v) && rr_struct_view(v);
}

static bool rr_view_base(const RrExpr *e, CalcMap *vars)
{
    CalcVal v;
    if (e->kind == RX_ID) return calc_map_get(vars, e->s, &v) && rr_field_view(v);
    if (rr_struct_member_expr(e, vars)) return true;
    if (e->kind != RX_CALL || e->a->kind != RX_ID) return false;
    for (const char *p = e->a->s; *p; p++)
        if (islower((unsigned char)*p)) return false;
    return true;
}

/* Element k of a field view (routine_run_effects.c: NAME( w ) of `( ( T * )&( w )->field )`): its byte offset in the
 * field, which must hold it whole; the target is little-endian, as BODY_SIZE_SET's bytes are (include/pl_work.h). */
static RrStatus rr_field_view_at(const RrOpaque *o, int64_t k, int *shift, int *bits, int *field_bits)
{
    SmapVal fw;
    int64_t off;
    *bits = routine_run_width_bits(o->width);
    if (!smap_get(rr_header_types("pl_work.h"), o->member, &fw)) return rr_unknown("a field view of an unknown field");
    *field_bits = routine_run_width_bits(fw.i);
    off = o->row + k * (*bits / 8);
    if (off < 0 || (off + *bits / 8) * 8 > *field_bits) return rr_unknown("a field view outside its field");
    *shift = (int)off * 8;
    return RS_OK;
}

/* A view that starts at spd (include/pl_work.h:72-73: spd VEC3 at 0x5c and acc VEC3 at 0x68 follow each other, six floats of
 * four bytes): element k is bytes of one of those floats, read and written through the float's bits as the target
 * (little-endian) lays them out. */
static bool rr_float_span_view(const RrOpaque *o) { return !strcmp(o->member, "spd"); }

static RrStatus rr_float_span_at(const RrOpaque *o, int64_t k, const char **comp, int *shift, int *bits)
{
    static const char *const names[] = {"spd.x", "spd.y", "spd.z", "acc.x", "acc.y", "acc.z"};
    int64_t off;
    *bits = routine_run_width_bits(o->width);
    off = o->row + k * (*bits / 8);
    if (off < 0 || off + *bits / 8 > 24 || off % 4 + *bits / 8 > 4) return rr_unknown("a field view outside its floats");
    *comp = names[off / 4];
    *shift = (int)(off % 4) * 8;
    return RS_OK;
}

/* The bits of a span float: the float the run holds, or, for a pattern that is not a finite number (two Sint16 whose
 * upper half has the exponent all ones: a NaN the run cannot hold as a float), the bits kept beside it. */
static bool rr_float_span_bits(RrMachine *m, RrWork *w, const char *comp, uint32_t *u)
{
    CalcVal fv = rrf_fget(m, w, comp), sv;
    char key[16];
    if (fv.kind == CV_F32) {
        memcpy(u, &fv.u.f, sizeof *u);
        return true;
    }
    snprintf(key, sizeof key, "%s#bits", comp);
    if (fv.kind == CV_NONE && calc_map_get(w->fields, calc_sym(key), &sv) && sv.kind == CV_INT) {
        *u = (uint32_t)sv.u.i;
        return true;
    }
    return false;
}

static RrStatus rr_float_span_get(RrMachine *m, const RrOpaque *o, int64_t k, CalcVal *out)
{
    const char *comp = NULL;
    int shift = 0, bits = 0;
    uint32_t u;
    RrStatus st;
    if ((st = rr_float_span_at(o, k, &comp, &shift, &bits)) != RS_OK) return st;
    if (!rr_float_span_bits(m, o->owner, comp, &u)) return rr_unknown("a field view of a float the run does not hold: %s", comp);
    *out = calc_int(routine_run_wrap((int64_t)(u >> shift), bits, routine_run_width_signed(o->width)));
    return RS_OK;
}

static RrStatus rr_float_span_set(RrMachine *m, const RrOpaque *o, int64_t k, CalcVal v)
{
    const char *comp = NULL;
    int shift = 0, bits = 0;
    uint32_t u, mask;
    float f;
    char key[16];
    RrStatus st;
    if ((st = rr_float_span_at(o, k, &comp, &shift, &bits)) != RS_OK) return st;
    snprintf(key, sizeof key, "%s#bits", comp);
    if (v.kind != CV_INT || !rr_float_span_bits(m, o->owner, comp, &u)) {
        calc_map_del(o->owner->fields, calc_sym(key));
        return rrf_fset(m, o->owner, comp, calc_none()); /* its other bytes are lost too */
    }
    mask = (bits >= 32 ? 0xffffffffu : ((1u << bits) - 1u)) << shift;
    u = (u & ~mask) | (((uint32_t)v.u.i << shift) & mask);
    memcpy(&f, &u, sizeof f);
    if (isfinite(f)) {
        calc_map_del(o->owner->fields, calc_sym(key));
        return rrf_fset(m, o->owner, comp, calc_f32(f));
    }
    calc_map_set(o->owner->fields, calc_sym(key), calc_int((int64_t)u));
    return rrf_fset(m, o->owner, comp, calc_none());
}

static RrStatus rr_field_view_get(RrMachine *m, const RrOpaque *o, int64_t k, CalcVal *out)
{
    int shift, bits, fbits;
    CalcVal fv;
    RrStatus st;
    if (rr_float_span_view(o)) return rr_float_span_get(m, o, k, out);
    if ((st = rr_field_view_at(o, k, &shift, &bits, &fbits)) != RS_OK) return st;
    if ((st = routine_run_read(m, routine_run_val_work(o->owner), o->member, &fv)) != RS_OK) return st;
    if (fv.kind != CV_INT) return rr_unknown("a field view of a field the run does not hold: %s", o->member);
    *out = calc_int(routine_run_wrap((int64_t)((uint64_t)fv.u.i >> shift), bits, routine_run_width_signed(o->width)));
    return RS_OK;
}

static RrStatus rr_field_view_set(RrMachine *m, const RrOpaque *o, int64_t k, CalcVal v)
{
    int shift, bits, fbits;
    CalcVal fv;
    RrStatus st;
    uint64_t mask;
    if (rr_float_span_view(o)) return rr_float_span_set(m, o, k, v);
    if ((st = rr_field_view_at(o, k, &shift, &bits, &fbits)) != RS_OK) return st;
    if ((st = routine_run_read(m, routine_run_val_work(o->owner), o->member, &fv)) != RS_OK) return st;
    if (fv.kind != CV_INT || v.kind != CV_INT) {
        /* the other bytes of the field are lost with the unknown write */
        return routine_run_work_set(m, o->owner, o->member, calc_none());
    }
    mask = (bits >= 64 ? ~(uint64_t)0 : (((uint64_t)1 << bits) - 1)) << shift;
    return routine_run_work_set(m, o->owner, o->member,
                                calc_int((int64_t)(((uint64_t)fv.u.i & ~mask) | (((uint64_t)v.u.i << shift) & mask))));
}

bool routine_run_view_base(const RrExpr *base, CalcMap *vars) { return rr_view_base(base, vars); }

RrStatus routine_run_view_store(RrMachine *m, CalcVal view, CalcVal idx, CalcVal v)
{
    if (!rr_field_view(view)) return rr_unknown("a store through something that is not a field view");
    if (idx.kind != CV_INT) return rr_unknown("a field view with an unknown index");
    if (v.kind == CV_F32 || v.kind == CV_DBL) {
        /* a float stored into an integer element: C truncates it toward zero */
        double d = rrf_as_double(v);
        if (!(d > -2147483648.0 && d < 2147483648.0))
            return rr_unknown("a float outside the integer range stored through a field view");
        v = calc_int((int64_t)d);
    }
    return rr_field_view_set(m, view.u.opaque, idx.u.i, v);
}

RrStatus routine_run_write(RrMachine *m, CalcVal obj, CalcSym name, CalcVal v)
{
    if (routine_run_is_work(obj)) {
        if (m->preview_coil && rr_coil_key_set(m, obj.u.work, name, v)) return RS_OK; /* routine_run_coil.c */
        CalcSym alias = rr_elem_alias(m,obj.u.work,name);
        if (m->preview && m->data->char_id == 0x30 && obj.u.work->fx && obj.u.work->fx->linked &&
            !strcmp(obj.u.work->fx->stem,"shl30_03") && !strcmp(name,"cg_adrs") &&
            v.kind == CV_OPAQUE && !strcmp(v.u.opaque->label,"shl30_03_char")) {
            calc_map_set(obj.u.work->fields,name,v);
            return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x30 && obj.u.work->fx && obj.u.work->fx->linked &&
            !strcmp(obj.u.work->fx->stem,"shl30_01") && !strcmp(name,"cg_adrs") &&
            v.kind == CV_OPAQUE && !strcmp(v.u.opaque->label,"shl30_01_char")) {
            calc_map_set(obj.u.work->fields,name,v);
            return RS_OK;
        }
        if (alias) {
            RrLocal l = {obj.u.work};
            routine_run_local_set(&l,alias,v);
            return RS_OK;
        }
        /* PLAYER_WORK::chain_tbl is a Sint8*. Retain its immutable parsed
         * array identity for preview cancellation checks. The strict frame
         * data interpreter continues to discard pointer-valued fields. */
        if (m->preview && obj.u.work == m->fighter) {
            /* These constructors return the live work subsequently polled
             * by the master's state machine. Keep only the reviewed
             * effect identity, not an untracked allocation stub. */
            if (!strcmp(name,"ef_w") && v.kind == CV_WORK && v.u.work->fx &&
                v.u.work->fx->linked &&
                ((m->data->char_id == 0x14 &&
                  (!strcmp(v.u.work->fx->stem,"shl14_03") ||
                   (!strcmp(v.u.work->fx->stem,"shl14_02") && m->entry && !strcmp(m->entry,"sp_pow")))) ||
                 (m->data->char_id == 0x26 && m->entry && !strcmp(m->entry,"sp_crusher") &&
                  !strcmp(v.u.work->fx->stem,"shl26_02")) ||
                 (m->data->char_id == 0x37 &&
                  !strcmp(v.u.work->fx->stem,"shl37_01")))) {
                calc_map_set(obj.u.work->fields,name,v);
                return RS_OK;
            }
            if (!strcmp(name, "chain_tbl")) {
                if (v.kind == CV_TBL) {
                    RrStatus st = rr_int_pointer(m, v, 0, 8, &v);
                    if (st != RS_OK) return st;
                } else if (v.kind != CV_NONE && (v.kind != CV_INT || v.u.i != 0)) {
                    return rr_unknown("chain_tbl assignment without a modeled Sint8 pointer");
                }
                calc_map_set(obj.u.work->fields, name, v);
                return RS_OK;
            }
            if (!strncmp(name, "chain_tbl[", 10))
                return rr_unknown("a write through an immutable chain table");
        }
        if (routine_run_float_prefix(name) || calc_set_has(m->hooks->float_fields, name)) return RS_OK;
        return routine_run_work_set(m, obj.u.work, name, v);
    }
    if (m->preview_corner_whiff && m->data->char_id == 0x16 &&
        obj.kind == CV_LOCAL && obj.u.local->work == m->fighter &&
        !strcmp(name, "scr_x") && (v.kind == CV_F32 || v.kind == CV_NONE)) {
        calc_map_set(m->fighter->local, name, v);
        return RS_OK;
    }
    /* s_pl0c.c:2021,2213: Maximum Spider retains its actual opponent.
     * Only retain the known live rival in this scoped player overlay. */
    if (m->preview_dynamic_camera && m->data->char_id == 0x0c && m->entry &&
        !strcmp(m->entry,"sp_maximum") && obj.kind == CV_LOCAL &&
        obj.u.local->work == m->fighter && !strcmp(name,"maximum_em_w")) {
        if (v.kind != CV_WORK || v.u.work != m->preview_wall_target)
            return rr_unknown("Maximum Spider opponent identity is unknown");
        calc_map_set(m->fighter->local,name,v);
        return RS_OK;
    }
    if (m->preview_coil && obj.kind == CV_LOCAL && rr_coil_local_set(m, obj.u.local->work, name, v))
        return RS_OK; /* routine_run_coil.c: the head's hold_w */
    /* The coil head retains a real pointer to its tail in the typed
     * obj_mtx overlay. Preserve only a same-chain live allocation. */
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        obj.kind == CV_LOCAL && v.kind == CV_WORK && v.u.work->fx && v.u.work->fx->linked &&
        ((!strcmp(m->fx->cur_file->stem,"shl30_03") && !strcmp(name,"tip_w") &&
          !strcmp(v.u.work->fx->stem,"shl30_03")) ||
         (!strcmp(m->fx->cur_file->stem,"shl30_01") && !strcmp(name,"last_w") &&
          !strcmp(v.u.work->fx->stem,"shl30_01")))) {
        for (RrWork *w = m->fx->top[v.u.work->fx->kind]; w; w = w->fx->behind) {
            if (w->fx->own == obj.u.local->work && !strcmp(w->fx->stem,v.u.work->fx->stem)) {
                calc_map_set(obj.u.local->work->local,name,v);
                return RS_OK;
            }
        }
        return rr_unknown("coil tail pointer has no live owner");
    }
    /* SHL36_04_LOCAL_W::pl_w holds the owning point fighter,
     * shared by the hand, root and six trailing parts. */
    if (m->preview && m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl36_04") &&
        obj.kind == CV_LOCAL && !strcmp(name,"pl_w") && v.kind == CV_WORK && v.u.work == m->fighter) {
        for (RrWork *w=m->fx->top[RRX_W_SHL]; w; w=w->fx->behind)
            if (w->fx->linked && !strcmp(w->fx->stem,"shl36_04") && w->fx->own == obj.u.local->work) {
                calc_map_set(obj.u.local->work->local,name,v);
                return RS_OK;
            }
        return rr_unknown("Soul Gem owner overlay is not live");
    }
    /* A pointer member of a live effect's own area (its obj_flag or obj_mtx overlay, such as SHL06_01_LOCAL_W's
     * parent): it keeps the work the code stores, when that work is the fighter or a live effect work. */
    if (m->preview && m->fx && obj.kind == CV_LOCAL && v.kind == CV_WORK &&
        (v.u.work == m->fighter || (v.u.work->fx && v.u.work->fx->linked)) &&
        !(obj.u.local->work->ltypes && smap_get(obj.u.local->work->ltypes, name, NULL)) &&
        !strchr(name, '[') && !strchr(name, '.') && rr_fx_own_live(m, obj.u.local->work)) {
        calc_map_set(obj.u.local->work->local, name, v);
        return RS_OK;
    }
    if (obj.kind == CV_LOCAL || routine_run_is_scratch(obj) || routine_run_is_vssys(obj)) {
        return routine_run_obj_set(m, obj, name, v);
    }
    return rr_unknown("a write through a pointer the run does not hold");
}

/* ---- evaluation ---- */

static const StrMap *rr_ftables(RrMachine *m, const CFunc *fn)
{
    SmapVal v;
    const StrMap *hit;
    if (smap_get(&m->ftabs, fn->name, &v)) return v.p;
    if (m->preview) {
        char *text = csrc_func_text(fn);
        StrMap *tabs = util_xmalloc(sizeof *tabs);
        *tabs = csrc_parse_tables(text, NULL);
        free(text);
        smap_set(&m->ftabs, fn->name, smap_val_p(tabs));
        return tabs;
    }
    if (code_timing_local_tables(fn, &hit) != CT_OK) {
        code_timing_err_clear();
        return NULL;
    }
    smap_set(&m->ftabs, fn->name, smap_val_p((void *)hit));
    return hit;
}

static const StrMap *rr_itables(RrMachine *m, const CFunc *fn)
{
    SmapVal v;
    StrMap *hit;
    char *text;
    if (smap_get(&m->itabs, fn->name, &v)) return v.p;
    text = csrc_func_text(fn);
    hit = util_xmalloc(sizeof *hit);
    *hit = csrc_parse_int_tables(text);
    rrx_flat_local_tables(hit, text); /* NAME"[]" keys: only the preview's row-pointer walk reads them */
    free(text);
    smap_set(&m->itabs, fn->name, smap_val_p(hit));
    return hit;
}

static RrStatus rr_test(RrMachine *m, CalcVal v, const char *what, bool *out)
{
    if (m->join_unknown && (v.kind == CV_NONE || v.kind == CV_GROUND)) {
        if (m->dpos < m->decisions.n) {
            *out = m->decisions.v[m->dpos++];
            return RS_OK;
        }
        return RS_FORK;
    }
    return routine_run_truth(v, what, out);
}

RrStatus routine_run_ev_text(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    RrStatus st = RS_OK;
    bool handled = false;
    for (size_t i = 0; i < m->hooks->expr.n; i++) {
        bool taken = false;
        st = m->hooks->expr.v[i](m, text, vars, fn, &taken, out);
        if (st != RS_OK) break;
        if (taken) {
            handled = true;
            break;
        }
    }
    if (st == RS_OK && !handled) {
        const RrExpr *tree = NULL;
        st = routine_run_parse_expr(text, &tree);
        if (st == RS_OK) st = routine_run_ev(m, tree, vars, fn, out);
    }
    if (st == RS_UNKNOWN && !routine_run_err.has_where && routine_run_err.why && routine_run_err.why[0] &&
        routine_run_is_float_text(text) && !strstr(routine_run_err.why, "float")) {
        char *clip = strip_clip(text, 60);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s (float: %s)", routine_run_err.why, clip);
        free(routine_run_err.why);
        routine_run_err.why = sb_take(&sb);
        free(clip);
    }
    return st;
}

RrStatus rr_ev_int(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, int64_t *out)
{
    CalcVal v;
    RrStatus st = routine_run_ev_text(m, text, vars, fn, &v);
    if (st != RS_OK) return st;
    if (v.kind != CV_INT) {
        char *clip = strip_clip(text, 60);
        st = rr_unknown("a value the run does not hold: %s", clip);
        free(clip);
        return st;
    }
    *out = v.u.i;
    return RS_OK;
}

static CalcVal make_fn_tbl(RrMachine *m, const StrList *rows)
{
    RrTbl *t = calc_arena_alloc(m->arena, sizeof *t);
    t->kind = 'f';
    t->fn_rows = rows;
    return routine_run_val_tbl(t);
}

static CalcVal make_int_tbl(RrMachine *m, const CItem *rows)
{
    RrTbl *t = calc_arena_alloc(m->arena, sizeof *t);
    t->kind = 'i';
    t->int_rows = rows;
    return routine_run_val_tbl(t);
}

static CalcVal make_fn_matrix(RrMachine *m, const CTable *table)
{
    RrTbl *t = calc_arena_alloc(m->arena, sizeof *t);
    t->kind = 'F';
    t->fn_matrix = &table->rows;
    return routine_run_val_tbl(t);
}

static RrStatus rr_lookup(RrMachine *m, CalcSym name, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    SmapVal sv;
    const StrMap *edefs;
    if (calc_map_get(vars, name, out)) return RS_OK;
    if (calc_map_get(m->statics, name, out)) return RS_OK;
    if (fn) {
        const StrMap *ft = rr_ftables(m, fn);
        const StrMap *it;
        if (ft && smap_get(ft, name, &sv)) {
            if (m->preview) {
                const CTable *ct = sv.p;
                if (!ct->rows.n) return rr_unknown("an empty function table");
                *out = ct->rows.n > 1 ? make_fn_matrix(m, ct) : make_fn_tbl(m, &ct->rows.v[0]);
            } else *out = make_fn_tbl(m, sv.p);
            return RS_OK;
        }
        it = rr_itables(m, fn);
        if (it && smap_get(it, name, &sv)) {
            *out = make_int_tbl(m, sv.p);
            return RS_OK;
        }
    }
    if (m->consts && smap_get(m->consts, name, &sv)) {
        *out = calc_int(sv.i);
        return RS_OK;
    }
    /* Roll uses Mega Man's arm effect, which includes pl1c_def.h, not
     * pl1d_def.h (shl1c_08.c:4,73,78; pl1c_def.h:25,32). */
    if (m->preview && m->data->char_id == 0x1d && m->entry &&
        !strcmp(m->entry,"sp_beat") && fn && !strcmp(fn->name,"shl1c_08_init") &&
        m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl1c_08")) {
        if (!strcmp(name,"pl1c_at_beat")) { *out=calc_int(0x4e); return RS_OK; }
        if (!strcmp(name,"pl1c_at_beat_2")) { *out=calc_int(0x3f); return RS_OK; }
    }
    if (m->int_tables && smap_get(m->int_tables, name, &sv)) {
        *out = make_int_tbl(m, sv.p);
        return RS_OK;
    }
    if (m->tables && smap_get(m->tables, name, &sv)) {
        const CTable *ct = sv.p;
        if (ct && ct->rows.n > 0) {
            *out = make_fn_tbl(m, &ct->rows.v[0]);
            return RS_OK;
        }
    }
    if (m->funcs && smap_get(m->funcs, name, NULL)) {
        *out = routine_run_val_fn(name);
        return RS_OK;
    }
    if (!strcmp(name, "vs_sys_work") || !strcmp(name, "vs_sys_w")) {
        CalcVal v = {0};
        v.kind = CV_VSSYS;
        v.u.vs = m->vs;
        *out = v;
        return RS_OK;
    }
    if (!strcmp(name, "scr_work")) {
        CalcVal v = {0};
        v.kind = CV_SCRWORK;
        v.u.vs = m->scr;
        *out = v;
        return RS_OK;
    }
    if (!strcmp(name, "col_work")) {
        *out = routine_run_val_scratch(routine_run_scratch_new(m->arena));
        return RS_OK;
    }
    if (!strcmp(name, "Sys")) {
        *out = routine_run_val_opaque(routine_run_opaque_new(m->arena, calc_sym("Sys")));
        return RS_OK;
    }
    /* the global pl_work[6] read by a shot's code: a pointer the run walks by index and reads through rrv_pl_work_elem */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "pl_work")) {
        RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("pl_work"));
        o->row = 0;
        *out = routine_run_val_opaque(o);
        return RS_OK;
    }
    if (!strcmp(name, "work_rest_cnt")) {
        size_t used = (m->fx && m->fx_ops) ? m->fx_ops->live_count(m) : 0;
        *out = calc_int(246 - (int64_t)used);
        return RS_OK;
    }
    if (m->file_defs && smap_get(m->file_defs, name, &sv) && !calc_set_has(m->expanding, name)) {
        RrStatus st;
        calc_set_add(m->expanding, name);
        st = routine_run_ev_text(m, sv.p, vars, fn, out);
        calc_set_discard(m->expanding, name);
        return st;
    }
    edefs = routine_run_engine_defs();
    if (smap_get(edefs, name, &sv) && !calc_set_has(m->expanding, name)) {
        CalcMap *empty = calc_map_new();
        RrStatus st;
        calc_set_add(m->expanding, name);
        st = routine_run_ev_text(m, sv.p, empty, NULL, out);
        calc_set_discard(m->expanding, name);
        calc_map_free(empty);
        return st;
    }
    if (!strcmp(name, "TRUE")) {
        *out = calc_int(1);
        return RS_OK;
    }
    if (!strcmp(name, "FALSE") || !strcmp(name, "NULL")) {
        *out = calc_int(0);
        return RS_OK;
    }
    return rr_unknown("a name the run does not know: %s", name);
}

/* Preview-only, bounded pointers into the immutable parsed integer rows.
 * No host address is exposed; pointer movement never crosses the row. */
static RrStatus rr_int_pointer(RrMachine *m, CalcVal base, int64_t delta, int bits, CalcVal *out)
{
    if (base.kind != CV_TBL) return rr_unknown("an integer pointer without a modeled array");
    const RrTbl *t = base.u.tbl;
    RrTbl whole;
    if (t->kind == 'i' && t->flat) {
        /* a row of a table declared [A][B]: the pointer walks the A * B values (src/pls0e_00.c:117-120) */
        unsigned w = t->flat->pointer_bits;
        whole = (RrTbl){.kind = 'p', .int_rows = t->flat, .offset = t->flat_off,
                        .bits = t->flat->pointer_unsigned ? -(int)w : (int)w};
        t = &whole;
    }
    if ((t->kind != 'i' && t->kind != 'p') || !t->int_rows || !t->int_rows->n)
        return rr_unknown("an integer pointer without a modeled array");
#if SIZE_MAX > INT64_MAX
    if (t->int_rows->n > (size_t)INT64_MAX)
        return rr_unknown("an integer array too large to model");
#endif
    unsigned width = t->int_rows->pointer_bits;
    int type = t->int_rows->pointer_unsigned ? -(int)width : (int)width;
    if ((width != 8 && width != 16 && width != 32) || (bits && bits != type) ||
        (t->kind == 'p' && t->bits != type))
        return rr_unknown("an integer pointer with an incompatible pointee type");
    for (size_t i = 0; i < t->int_rows->n; i++)
        if (!t->int_rows->items[i].text) return rr_unknown("an integer pointer to a multidimensional array");
    int64_t off = t->kind == 'p' ? t->offset : 0, len = (int64_t)t->int_rows->n;
    if (off < 0 || off > len || delta < -off || delta > len - off)
        return rr_unknown("an integer pointer moved outside its array");
    RrTbl *p = calc_arena_alloc(m->arena, sizeof *p);
    p->kind = 'p';
    p->int_rows = t->int_rows;
    p->offset = off + delta;
    p->bits = type;
    *out = routine_run_val_tbl(p);
    return RS_OK;
}

static CalcSym rr_iptr_key(CalcSym name)
{
    StrBuf b;
    sb_init(&b);
    sb_printf(&b, "$iptr:%s", name);
    CalcSym key = calc_sym(b.s);
    sb_free(&b);
    return key;
}

/* A scalar local that effect code declares with a sized type (Sint8 no ; shl28_00.c:163) keeps that width on every
 * store, as C converts on assignment: "no &= 0xfe" of -2 stays -2 (shl28_00.c:169,174). Recorded at the
 * declaration, in effect code of a preview only, as the bits (negative when unsigned). */
static CalcSym rr_lwidth_key(CalcSym name)
{
    StrBuf b;
    sb_init(&b);
    sb_printf(&b, "$lwidth:%s", name);
    CalcSym key = calc_sym(b.s);
    sb_free(&b);
    return key;
}

/* PL3A_LOCAL_W.piece_cnt at offset 0x10 overlays four Uint32 words
 * and sixteen Sint8 bytes (include/pl3a_def.h). Dreamcast is little
 * endian. The source indexes the first fifteen kinds; no other local
 * storage or pointer arithmetic is exposed. Read and write the same
 * four words the parsed lunch_init initializes, preserving snapshots. */
static bool lunch_bytes_context(const RrMachine *m)
{
    return m->preview && m->preview_corner_whiff && m->data->char_id==0x3a &&
        m->entry && !strcmp(m->entry,"pl3a_sp_atck") && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"shl3a_01") && m->cur_func && !strcmp(m->cur_func,"shl3a_01_mode_set");
}

static RrStatus lunch_byte(RrMachine *m,const RrTbl *p,CalcVal idx,CalcVal *out,const CalcVal *write)
{
    if(!lunch_bytes_context(m) || p->byte_owner!=m->fighter || idx.kind!=CV_INT || idx.u.i<0 || idx.u.i>=15)
        return rr_unknown("Lunch Rush piece pointer outside its owned fifteen kinds");
    char key[32];
    snprintf(key,sizeof key,"piece_cnt.w[%d]",(int)idx.u.i/4);
    RrLocal l={m->fighter};
    CalcVal word=routine_run_local_get(&l,calc_sym(key));
    if(word.kind!=CV_INT) return rr_unknown("Lunch Rush piece word unknown");
    unsigned shift=(unsigned)(idx.u.i%4)*8;
    uint32_t bits=(uint32_t)word.u.i;
    int64_t count=routine_run_wrap((bits>>shift)&255u,8,true);
    if(count<0 || count>40) return rr_unknown("Lunch Rush piece count invalid");
    if(write) {
        if(write->kind!=CV_INT || count<=0 || write->u.i!=count-1)
            return rr_unknown("Lunch Rush piece count write is not the source decrement");
        bits=(bits&~(UINT32_C(255)<<shift))|((uint32_t)write->u.i<<shift);
        routine_run_local_set(&l,calc_sym(key),calc_int(bits));
    }
    if(out) *out=calc_int(count);
    return RS_OK;
}

static RrStatus rr_iptr_assignment(RrMachine *m, CalcMap *vars, CalcSym name, CalcVal *v)
{
    CalcVal width;
    if (m->preview && calc_map_get(vars, rr_iptr_key(name), &width) && width.kind == CV_INT) {
        if (v->kind == CV_TBL && v->u.tbl->kind=='b') {
            if(lunch_bytes_context(m) && !strcmp(name,"cnt") && width.u.i==8 && v->u.tbl->byte_owner==m->fighter) return RS_OK;
            return rr_unknown("Lunch Rush piece pointer assigned outside its source binding");
        }
        if (v->kind == CV_TBL) return rr_int_pointer(m, *v, 0, (int)width.u.i, v);
        /* &name of an integer static kept in a pointer of its own type (src/shl12_00.c:7,165,177) */
        if (rr_static_ref(*v)) {
            int64_t vw = v->u.opaque->width;
            int bits = routine_run_width_bits(vw);
            if ((routine_run_width_signed(vw) ? bits : -bits) != (int)width.u.i)
                return rr_unknown("an integer pointer with an incompatible pointee type");
            return RS_OK;
        }
        /* A field view kept in a pointer of its own element type: Uint16 *anim = PLS0D_00_ANIM( ew ), the macro
         * ( ( Uint16 * )&( ew )->obj_flag ) (src/pls0d_00.c:8,38-39,96-98). *anim reads and writes the view. */
        if (rr_field_view(*v)) {
            int64_t vw = v->u.opaque->width;
            int bits = routine_run_width_bits(vw);
            if ((routine_run_width_signed(vw) ? bits : -bits) != (int)width.u.i)
                return rr_unknown("an integer pointer with an incompatible pointee type");
            return RS_OK;
        }
        if (v->kind != CV_NONE && (v->kind != CV_INT || v->u.i != 0))
            return rr_unknown("an integer pointer assignment without a modeled array");
    }
    return RS_OK;
}

static RrStatus rr_index(RrMachine *m, CalcVal base, CalcVal idx, CalcVal *out)
{
    const RrTbl *tbl;
    if (rr_static_ref(base)) {
        if (idx.kind != CV_INT || idx.u.i != 0) return rr_unknown("an index past a static: %s", base.u.opaque->member);
        return rr_static_ref_get(base.u.opaque, out);
    }
    if (rr_lw_ptr(base)) return rr_lw_ptr_load(m, base, idx, out); /* src/pls00_01.c:62-64 ofs_p[k] */
    if (m->preview && rr_own_view(base)) { /* src/shl2d_02.c:155 rec[1], a struct of the own area */
        if (idx.kind != CV_INT) return rr_unknown("an index over a work's own area the run does not hold");
        return rr_own_view_move(m, base, idx.u.i, out);
    }
    if (routine_run_is_scratch(base)) {
        if (base.kind == CV_SCRATCH && base.u.scratch->vec_array[0]) {
            if (idx.kind != CV_INT || idx.u.i < 0 || idx.u.i >= 2)
                return rr_unknown("automatic vector index out of bounds");
            *out = routine_run_val_scratch(base.u.scratch->vec_array[idx.u.i]);
            return RS_OK;
        }
        *out = base;
        return RS_OK;
    }
    if (idx.kind != CV_INT) return rr_unknown("a table index the run does not hold");
    if (base.kind != CV_TBL) return rr_unknown("an index into something that is not a table");
    tbl = base.u.tbl;
    if (tbl->kind == 'b') return lunch_byte(m,tbl,idx,out,NULL);
    if (tbl->kind == 'p') {
        CalcVal p;
        RrStatus st = rr_int_pointer(m, base, idx.u.i, 0, &p);
        if (st != RS_OK) return st;
        if (!tbl->bits || p.u.tbl->offset == (int64_t)tbl->int_rows->n)
            return rr_unknown("an untyped or one-past-end integer pointer dereference");
        CalcMap *empty = calc_map_new();
        st = routine_run_ev_text(m, tbl->int_rows->items[p.u.tbl->offset].text, empty, NULL, out);
        calc_map_free(empty);
        if (st != RS_OK) return st;
        if (out->kind != CV_INT) return rr_unknown("an integer pointer points to a noninteger initializer");
        *out = calc_int(routine_run_wrap(out->u.i, abs(tbl->bits), tbl->bits > 0));
        return RS_OK;
    }
    if (tbl->kind == 'f') {
        if (!tbl->fn_rows || idx.u.i < 0 || (uint64_t)idx.u.i >= tbl->fn_rows->n) return rr_unknown("a table index out of range: %lld of a table of %zu", (long long)idx.u.i, tbl->fn_rows ? tbl->fn_rows->n : (size_t)0);
        *out = routine_run_val_fn(calc_sym(tbl->fn_rows->v[idx.u.i]));
        return RS_OK;
    } else if (tbl->kind == 'F') {
        if (!tbl->fn_matrix || idx.u.i < 0 || (uint64_t)idx.u.i >= tbl->fn_matrix->n)
            return rr_unknown("a function table row index out of range");
        *out = make_fn_tbl(m, &tbl->fn_matrix->v[idx.u.i]);
        return RS_OK;
    } else {
        const CItem *item;
        CalcMap *empty;
        RrStatus st;
        if (!tbl->int_rows || idx.u.i < 0 || (uint64_t)idx.u.i >= tbl->int_rows->n) return rr_unknown("a table index out of range: %lld of a table of %zu", (long long)idx.u.i, tbl->int_rows ? tbl->int_rows->n : (size_t)0);
        item = &tbl->int_rows->items[idx.u.i];
        if (!item->text) {
            *out = make_int_tbl(m, item);
            return RS_OK;
        }
        empty = calc_map_new();
        st = routine_run_ev_text(m, item->text, empty, NULL, out);
        calc_map_free(empty);
        return st;
    }
}

RrStatus routine_run_key(RrMachine *m, const RrExpr *node, CalcMap *vars, const CFunc *fn, CalcVal *obj_out,
                         CalcSym *name_out)
{
    RrStatus st;
    if (node->kind == RX_MEM) {
        if ((st = routine_run_ev(m, node->a, vars, fn, obj_out)) != RS_OK) return st;
        *name_out = node->s;
        return RS_OK;
    }
    if (node->kind == RX_IDX) {
        CalcVal obj, iv;
        CalcSym name;
        char buf[256]; /* the key "name[i]", on the stack: this runs for every store into an array */
        int len;
        if ((st = routine_run_key(m, node->a, vars, fn, &obj, &name)) != RS_OK) return st;
        if ((st = routine_run_ev(m, node->b, vars, fn, &iv)) != RS_OK) return st;
        if (iv.kind != CV_INT) {
            if (routine_run_is_scratch(obj) && obj.kind != CV_OPAQUE) {
                len = snprintf(buf, sizeof buf, "%s[?]", name);
            } else {
                return rr_unknown("an array index the run does not hold");
            }
        } else {
            len = snprintf(buf, sizeof buf, "%s[%lld]", name, (long long)iv.u.i);
        }
        *obj_out = obj;
        if (len >= 0 && (size_t)len < sizeof buf) {
            *name_out = calc_sym_n(buf, (size_t)len);
        } else { /* a name too long for the buffer */
            StrBuf sb;
            sb_init(&sb);
            if (iv.kind != CV_INT) sb_printf(&sb, "%s[?]", name);
            else sb_printf(&sb, "%s[%lld]", name, (long long)iv.u.i);
            *name_out = calc_sym(sb.s);
            sb_free(&sb);
        }
        return RS_OK;
    }
    return rr_unknown("an assignment target the run does not read");
}

CalcVal routine_run_cast(const CalcSym *words, size_t nwords, CalcVal v)
{
    if (has_word(words, nwords, "*")) return v;
    for (size_t i = 0; i < nwords; i++) {
        int bits;
        bool is_signed;
        if (type_width(words[i], &bits, &is_signed)) {
            /* A work pointer kept in a 32-bit integer keeps all its bits on the target, whose pointers are 32 bits
             * (src/shl36_00.c:64 w->work3 = ( Sint32 )ew, read back as a pointer at :24) */
            if (v.kind == CV_WORK && bits == 32) return v;
            return v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i, bits, is_signed)) : calc_none();
        }
    }
    if (has_word(words, nwords, "int") || has_word(words, nwords, "long")) {
        return v.kind == CV_INT ? calc_int(routine_run_s32(v.u.i)) : calc_none();
    }
    if (has_word(words, nwords, "short")) {
        return v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i, 16, true)) : calc_none();
    }
    if (has_word(words, nwords, "char")) {
        return v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i, 8, !has_word(words, nwords, "unsigned"))) : calc_none();
    }
    if (has_word(words, nwords, "unsigned")) {
        return v.kind == CV_INT ? calc_int((int64_t)((uint64_t)v.u.i & 0xFFFFFFFFu)) : calc_none();
    }
    return calc_none();
}

static RrStatus rr_store(RrMachine *m, const RrExpr *target, CalcVal v, CalcMap *vars, const CFunc *fn)
{
    CalcVal obj;
    CalcSym name;
    RrStatus st;
    if (target->kind == RX_ID) {
        if ((st = rr_iptr_assignment(m, vars, target->s, &v)) != RS_OK) return st;
        CalcVal lw;
        if (m->preview && v.kind == CV_INT && calc_map_get(vars, rr_lwidth_key(target->s), &lw) && lw.kind == CV_INT)
            v = calc_int(routine_run_wrap(v.u.i, (int)(lw.u.i < 0 ? -lw.u.i : lw.u.i), lw.u.i > 0));
        if (m->preview_coil && fn) rr_coil_auto_wrap(m, fn->name, target->s, &v); /* routine_run_coil.c */
        if (!calc_map_get(vars, target->s, NULL) && calc_map_get(m->statics, target->s, NULL)) {
            calc_map_set(m->statics, target->s, v);
        } else {
            calc_map_set(vars, target->s, v);
        }
        return RS_OK;
    }
    if (lunch_bytes_context(m) && target->kind==RX_IDX && target->a->kind==RX_ID && !strcmp(target->a->s,"cnt")) {
        CalcVal idx;
        if ((st=routine_run_ev(m,target->a,vars,fn,&obj))!=RS_OK ||
            (st=routine_run_ev(m,target->b,vars,fn,&idx))!=RS_OK) return st;
        if(obj.kind!=CV_TBL || obj.u.tbl->kind!='b') return rr_unknown("Lunch Rush piece pointer lost");
        return lunch_byte(m,obj.u.tbl,idx,NULL,&v);
    }
    /* pls17_04_set stores through a static Uint16 pointer to its own
     * newly allocated effect's char_no. Keep that exact object binding,
     * without permitting arbitrary writes through integer pointers. */
    if (m->preview && m->data->char_id == 0x17 && m->entry &&
        !strcmp(m->entry,"sp_timeflip") && fn && !strcmp(fn->name,"pls17_04_set") &&
        target->kind == RX_DEREF && target->a->kind == RX_ID &&
        !strcmp(target->a->s,"pls17_04_char_no_p")) {
        if ((st = routine_run_ev(m,target->a,vars,fn,&obj)) != RS_OK) return st;
        if (obj.kind != CV_WORK || !obj.u.work->fx || !obj.u.work->fx->linked ||
            strcmp(obj.u.work->fx->stem,"pls17_04"))
            return rr_unknown("Time Flip char_no pointer requires live owned effect work");
        CalcVal owner = routine_run_work_get(obj.u.work,calc_sym("master_w"));
        if (owner.kind != CV_WORK || owner.u.work != m->fighter || v.kind != CV_INT)
            return rr_unknown("Time Flip char_no pointer has unknown owner or animation");
        RrLocal l = {obj.u.work->fx->own};
        routine_run_local_set(&l,calc_sym("char_no"),calc_int(routine_run_wrap(v.u.i,16,false)));
        return RS_OK;
    }
    if (m->preview && target->kind == RX_DEREF && target->a->kind == RX_ID) {
        if ((st = routine_run_ev(m, target->a, vars, fn, &obj)) != RS_OK) return st;
        if (rr_lw_member(obj))
            return routine_run_write(m, routine_run_val_local(routine_run_local_new(m->arena, obj.u.opaque->owner)),
                                     obj.u.opaque->member, v);
        if (rr_field_view(obj)) return rr_field_view_set(m, obj.u.opaque, 0, v);
        if (rr_static_ref(obj)) return rr_static_ref_set(obj.u.opaque, v);
        if (rr_own_view(obj)) { /* src/shl2d_02.c:155 *rec = rec[1] */
            if (!rr_own_view(v)) return rr_unknown("a struct copy over a work's own area from something else");
            return rr_own_view_copy(m, obj, v);
        }
    }
    /* p[k] = v of a pointer to a member of a live effect's own area (src/pls00_01.c:51,87-88) */
    if (m->preview && target->kind == RX_IDX && target->a->kind == RX_ID) {
        if ((calc_map_get(vars, target->a->s, &obj) || (m->statics && calc_map_get(m->statics, target->a->s, &obj))) &&
            rr_lw_ptr(obj)) {
            CalcVal idx;
            if ((st = routine_run_ev(m, target->b, vars, fn, &idx)) != RS_OK) return st;
            return rr_lw_ptr_store(m, obj, idx, v);
        }
    }
    if (m->preview && target->kind == RX_IDX && rr_view_base(target->a, vars)) {
        CalcVal idx;
        if ((st = routine_run_ev(m, target->a, vars, fn, &obj)) != RS_OK) return st;
        if (rr_field_view(obj)) {
            if ((st = routine_run_ev(m, target->b, vars, fn, &idx)) != RS_OK) return st;
            if (idx.kind != CV_INT) return rr_unknown("a field view with an unknown index");
            return rr_field_view_set(m, obj.u.opaque, idx.u.i, v);
        }
    }
    /* view->member = v of a scalar member of a struct laid over a work's fields (src/pls2e_00.c:298 lw->anim_no = 0,
     * PLS2E_00_W over spd at :10-14): its bytes in the field take it */
    if (m->preview && target->kind == RX_MEM && target->a && target->a->kind == RX_ID &&
        calc_map_get(vars, target->a->s, &obj) && rr_struct_view(obj)) {
        CalcVal fv;
        bool scalar = false;
        if ((st = rr_struct_member_view(m, obj, target->s, &fv, &scalar)) != RS_OK) return st;
        if (scalar) return routine_run_view_store(m, fv, calc_int(0), v);
    }
    /* view->member = v and view->member[k] = v of a struct laid over a work's own area (src/shl17_00.c:257-300
     * SHL17_00_CV( ew )): the own members at its bytes take it */
    if (m->preview && target->kind == RX_MEM && rr_own_view_base(m, target->a, vars, fn, &obj))
        return rr_own_view_set(m, obj, target->s, -1, v);
    if (m->preview && target->kind == RX_IDX && target->a->kind == RX_MEM &&
        rr_own_view_base(m, target->a->a, vars, fn, &obj)) {
        CalcVal idx;
        if ((st = routine_run_ev(m, target->b, vars, fn, &idx)) != RS_OK) return st;
        if (idx.kind != CV_INT) return rr_unknown("an index over a work's own area the run does not hold");
        return rr_own_view_set(m, obj, target->a->s, idx.u.i, v);
    }
    /* NAME( w ) = p of a pointer kept in a work field, `( *( T ** )&( w )->field )` (src/shl1c_06.c:16,342,429): the
     * field holds an integer pointer of T, which the macro reads back (rrx_ops_lw_local). */
    CalcSym slot_field;
    int slot_type;
    if (m->preview && target->kind == RX_CALL && target->a->kind == RX_ID && target->n == 1 &&
        rr_slot_macro(m, target->a->s, &slot_field, &slot_type)) {
        if ((st = routine_run_ev(m, target->items[0], vars, fn, &obj)) != RS_OK) return st;
        if (obj.kind != CV_WORK) return rr_unknown("a pointer kept in a work the run does not hold: %s", target->a->s);
        if (v.kind != CV_TBL) return rr_unknown("an integer pointer assignment without a modeled array");
        if ((st = rr_int_pointer(m, v, 0, slot_type, &v)) != RS_OK) return st;
        calc_map_set(obj.u.work->fields, slot_field, v);
        return RS_OK;
    }
    if ((st = routine_run_key(m, target, vars, fn, &obj, &name)) != RS_OK) return st;
    return routine_run_write(m, obj, name, v);
}

/* Whether the cast ( T * ) of &w->field names the file's own struct over its works: T is a `*_LOCAL_W` the file declares,
 * field is obj_flag or obj_mtx (include/pl_work.h:76-77), and every &w->obj_flag and &w->obj_mtx of the file, in its
 * code and its macros, is that one cast, so no other struct is laid over the area (src/shl11_01.c:10-23,86,
 * src/shl25_04.c:8-12,42,63, src/pls11_00.c:85). Cached for the process. */
static bool rr_own_area_cast(const RrxFile *f, const CalcSym *words, size_t nwords, const char *field)
{
    static StrMap cache;
    static bool init;
    SmapVal sv;
    StrBuf key, pat;
    bool ok;
    size_t tl;
    if (!f || !f->stripped || nwords != 2 || strcmp(words[1], "*") || (strcmp(field, "obj_flag") && strcmp(field, "obj_mtx")))
        return false;
    tl = strlen(words[0]);
    if (tl <= 8 || strcmp(words[0] + tl - 8, "_LOCAL_W")) return false;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    sb_init(&key);
    sb_printf(&key, "%s:%s:%s", f->stem, words[0], field);
    if (smap_get(&cache, key.s, &sv)) {
        sb_free(&key);
        return sv.i != 0;
    }
    sb_init(&pat);
    sb_printf(&pat, "\\}\\s*%s\\s*;", words[0]);
    PyReMatch *decl = pyre_search(pyre_cached(pat.s, 0), f->stripped, 0, PYRE_END);
    ok = decl != NULL;
    pyre_match_free(decl);
    sb_free(&pat);
    if (ok) {
        PyReFindall all = pyre_findall(pyre_cached("&\\s*\\(?\\s*\\w+\\s*\\)?\\s*->\\s*(?:obj_flag|obj_mtx)\\b", 0),
                                       f->stripped, 0, PYRE_END);
        sb_init(&pat);
        sb_printf(&pat, "\\(\\s*%s\\s*\\*\\s*\\)\\s*\\(?\\s*&\\s*\\(?\\s*\\w+\\s*\\)?\\s*->\\s*%s\\b", words[0], field);
        PyReFindall own = pyre_findall(pyre_cached(pat.s, 0), f->stripped, 0, PYRE_END);
        ok = own.n > 0 && own.n == all.n;
        pyre_findall_free(&own);
        pyre_findall_free(&all);
        sb_free(&pat);
    }
    smap_set(&cache, key.s, smap_val_i(ok));
    sb_free(&key);
    return ok;
}

/* The `typedef struct ... { BODY } NAME ;` body of NAME in the comment-stripped text, malloc'ed; NULL when it is not there. */
static char *rr_struct_body(const char *text, const char *name)
{
    StrBuf pat;
    char *esc = pyre_escape(name), *body = NULL;
    sb_init(&pat);
    sb_printf(&pat, "typedef\\s+struct\\s*\\w*\\s*\\{([^}]*)\\}\\s*%s\\s*;", esc);
    PyReMatch *dm = text ? pyre_search(pyre_cached(pat.s, 0), text, 0, PYRE_END) : NULL;
    if (dm) body = pyre_m_group(dm, 1);
    pyre_match_free(dm);
    sb_free(&pat);
    free(esc);
    return body;
}

/* How many dimensions the array member MEMBER has in the struct that the pointer VAR of FN points to: VAR is declared
 * `T *VAR` in FN (a single star), T is a `typedef struct` of the file or of a header the file includes by name, and
 * MEMBER is declared there as `MEMBER[A][B]...` (not an array of pointers). 0 otherwise. src/shl0b_01.c:205,213
 * `SHL0B_00_FRAME *fr` and `fr->part[0]`, with include/pl0b_def.h:64-70 `Sint8 part[2][4]`. Cached for the process. */
static int rr_member_array_dims(const RrxFile *f, const CFunc *fn, const char *var, const char *member)
{
    static StrMap cache;
    static bool init;
    SmapVal sv;
    StrBuf key, pat, text;
    int dims = 0;
    if (!f || !f->stripped || !fn || !var || !member) return 0;
    if (!init) {
        smap_init(&cache);
        init = true;
    }
    sb_init(&key);
    sb_printf(&key, "%s:%s:%s:%s", f->stem, fn->name, var, member);
    if (smap_get(&cache, key.s, &sv)) {
        sb_free(&key);
        return (int)sv.i;
    }
    sb_init(&text);
    if (fn->head) sb_printf(&text, "%s\n", fn->head);
    for (size_t i = 0; i < fn->lines.n; i++) sb_printf(&text, "%s\n", fn->lines.v[i].text);
    char *evar = pyre_escape(var), *emem = pyre_escape(member);
    sb_init(&pat);
    sb_printf(&pat, "\\b([A-Za-z_]\\w*)\\s*\\*\\s*%s\\b", evar);
    PyReFindall decl = pyre_findall(pyre_cached(pat.s, 0), text.s, 0, PYRE_END);
    sb_free(&pat);
    /* one declaration of VAR as a pointer, of a type that is not a keyword of the code around it */
    if (decl.n == 1 && strcmp(decl.v[0], "return") && strcmp(decl.v[0], "sizeof")) {
        char *body = rr_struct_body(f->stripped, decl.v[0]);
        if (!body) {
            PyReFindall inc = pyre_findall(pyre_cached("#\\s*include\\s*\"([\\w.]+)\"", 0), f->stripped, 0, PYRE_END);
            for (size_t i = 0; !body && i < inc.n; i++) {
                char rel[128];
                snprintf(rel, sizeof rel, "include/%s", inc.v[i]);
                char *path = util_path_join(calc_root(), rel);
                char *raw = util_read_text(path);
                free(path);
                if (!raw) continue;
                input_log_note_join(calc_root(), rel);
                char *hs = csrc_strip_comments(raw);
                free(raw);
                body = rr_struct_body(hs, decl.v[0]);
                free(hs);
            }
            pyre_findall_free(&inc);
        }
        if (body) {
            StrBuf b;
            sb_init(&b);
            sb_printf(&b, ";%s", body);
            sb_init(&pat);
            sb_printf(&pat, "(\\S)\\s*\\b%s\\s*((?:\\[[^\\]]*\\]\\s*)+)[;,]", emem);
            PyReFindall mm = pyre_findall(pyre_cached(pat.s, 0), b.s, 0, PYRE_END);
            sb_free(&pat);
            if (mm.n == 1 && strcmp(mm.v[0], "*"))
                for (const char *c = mm.v[1]; *c; c++) dims += *c == '[';
            pyre_findall_free(&mm);
            sb_free(&b);
            free(body);
        }
    }
    pyre_findall_free(&decl);
    free(evar);
    free(emem);
    sb_free(&text);
    smap_set(&cache, key.s, smap_val_i(dims));
    sb_free(&key);
    return dims;
}

bool rr_own_view_base(RrMachine *m, const RrExpr *e, CalcMap *vars, const CFunc *fn, CalcVal *view)
{
    if (!m->preview || !e) return false;
    if (e->kind == RX_ID) return calc_map_get(vars, e->s, view) && rr_own_view(*view);
    if (e->kind != RX_CALL || !e->a || e->a->kind != RX_ID) return false;
    for (const char *c = e->a->s; *c; c++)
        if (islower((unsigned char)*c)) return false;
    return routine_run_ev(m, e, vars, fn, view) == RS_OK && rr_own_view(*view);
}

static RrStatus rr_assign(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    CalcSym op = n->s;
    const RrExpr *lhs = n->a, *rhs = n->b;
    RrStatus st;
    CalcVal v;
    if (m->preview && fn && !strcmp(fn->name,"pls0c_04_init") &&
        !strcmp(op,"=") && lhs->kind==RX_CALL && lhs->a->kind==RX_ID &&
        !strcmp(lhs->a->s,"PLS0C_02_KEY") && lhs->n==1 &&
        rhs->kind==RX_ID && !strcmp(rhs->s,"pls0c_04_list")) {
        if ((st=routine_run_ev(m,lhs->items[0],vars,fn,&v))!=RS_OK) return st;
        if (!routine_run_is_work(v) || !v.u.work->fx ||
            strcmp(v.u.work->fx->stem,"pls0c_04"))
            return rr_unknown("web key cursor requires swing work");
        const RrxFile *f=routine_run_effects_file("pls0c_04");
        PyReMatch *decl=f?pyre_search(pyre_cached("static\\s+Sint16\\s*\\*\\s*pls0c_04_list\\s*\\[\\s*\\]\\s*=\\s*\\{\\s*pls0c_04_key\\s*\\[0\\]\\s*,\\s*pls0c_04_key\\s*\\[1\\]\\s*,\\s*0\\s*,?\\s*\\}",0),f->stripped,0,PYRE_END):NULL;
        if (!decl) return rr_unknown("unreviewed swing key list layout");
        pyre_match_free(decl);
        *out=calc_none();
        return routine_run_work_set(m,v.u.work,calc_sym("$web_key_cursor"),calc_int(0));
    }
    if (lhs->kind == RX_CALL && lhs->a->kind == RX_ID && lhs->n == 1 &&
        (!strcmp(lhs->a->s, "HI_BYTE") || !strcmp(lhs->a->s, "LO_BYTE"))) {
        bool hi = !strcmp(lhs->a->s, "HI_BYTE");
        const RrExpr *target = lhs->items[0];
        CalcVal cur;
        if ((st = routine_run_ev(m, rhs, vars, fn, &v)) != RS_OK) return st;
        if (strcmp(op, "=") != 0) {
            CalcVal old_b;
            CalcSym binop = calc_sym_n(op, strlen(op) - 1);
            if ((st = routine_run_ev(m, lhs, vars, fn, &old_b)) != RS_OK) return st;
            if ((st = routine_run_compound(m, binop, old_b, v, &v)) != RS_OK) return st;
        }
        if ((st = routine_run_ev(m, target, vars, fn, &cur)) != RS_OK) return st;
        /* shl30_01_head_wind uses two automatic ints as byte temporaries.
         * Before a full assignment their high bits are never observable:
         * the source masks them or assigns to Uint8 dir/wind_turn. */
        if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_01") && fn && !strcmp(fn->name,"shl30_01_head_wind") &&
            !hi && target->kind == RX_ID && (!strcmp(target->s,"ang") || !strcmp(target->s,"turn")) &&
            cur.kind == CV_NONE && !strcmp(op,"=")) cur = calc_int(0);
        if (cur.kind == CV_INT && v.kind == CV_INT) {
            int64_t nv = hi ? ((cur.u.i & 0x00FF) | ((v.u.i & 0xFF) << 8)) : ((cur.u.i & 0xFF00) | (v.u.i & 0xFF));
            if ((st = rr_store(m, target, calc_int(nv), vars, fn)) != RS_OK) return st;
        } else {
            if ((st = rr_store(m, target, calc_none(), vars, fn)) != RS_OK) return st;
        }
        *out = v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i, 8, true)) : calc_none();
        return RS_OK;
    }
    if (lhs->kind == RX_MEM && (routine_run_float_prefix(lhs->s) || calc_set_has(m->hooks->float_fields, lhs->s)) &&
        !rrf_own_int_member(lhs, vars)) {
        if ((st = routine_run_skippable(rhs)) != RS_OK) return st;
        if (m->join_unknown) {
            CalcVal owner;
            if ((st = routine_run_ev(m, lhs->a, vars, fn, &owner)) != RS_OK) return st;
            if (owner.kind == CV_WORK && owner.u.work == m->fighter) {
                calc_set_add(m->main_float_writes, lhs->s);
                if (m->main_float_vals) {
                    /* a float constant, as pl14_main's scale.x = 1.0f (src/s_pl14.c:383-387) */
                    const RrExpr *r = rhs;
                    bool neg = false;
                    CalcVal fv = calc_none();
                    if (r->kind == RX_UN && r->s && !strcmp(r->s, "-") && r->a) { neg = true; r = r->a; }
                    if (!strcmp(op, "=") && r->kind == RX_FLT && r->s) {
                        char *end = NULL;
                        volatile float x = strtof(r->s, &end);
                        if (end && end != r->s && (!*end || ((*end == 'f' || *end == 'F') && !end[1])) && isfinite(x))
                            fv = calc_f32(neg ? -x : x);
                    }
                    calc_map_set(m->main_float_vals, lhs->s, fv);
                }
            }
        }
        *out = calc_none();
        return RS_OK;
    }
    if ((st = routine_run_ev(m, rhs, vars, fn, &v)) != RS_OK) return st;
    if (strcmp(op, "=") != 0) {
        CalcVal old;
        CalcSym binop = calc_sym_n(op, strlen(op) - 1);
        if ((st = routine_run_ev(m, lhs, vars, fn, &old)) != RS_OK) return st;
        if ((st = routine_run_compound(m, binop, old, v, &v)) != RS_OK) return st;
    }
    if (lhs->kind == RX_ID) {
        CalcVal cur;
        if (calc_map_get(vars, lhs->s, &cur) && routine_run_is_scratch(cur) && !rrv_is_pl_work(cur)) {
            *out = calc_none();
            return RS_OK;
        }
    }
    if ((st = rr_store(m, lhs, v, vars, fn)) != RS_OK) return st;
    *out = v;
    return RS_OK;
}

static RrStatus rr_call_expr(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out);

/* Routines of the fighter's own code (each name is defined once in src/) that read Sys->game_timer0 only to pick how
 * a work looks this frame: nothing they decide reaches a hit, a speed, a spawn or a value read back by the move. A
 * preview reads the clock as the convention below does, (tick - 1) & 15. (A shot's code reads rrx_preview_clock.)
 * - hyper_rock_burst, s_pl1c.c:3892 and hyper_roll_burst, s_pl1d.c:3794: pl_w->dir = Sys->game_timer0 & 1; during
 *   the hyper only pls1c_00_t6 reads it back, to pick ew->disp_flag (pls1c_00.c:294-303); the other readers of a
 *   fighter's dir (pl_fly.c:80-123, dir_move of Beat s_pl1c.c:3262-3264, em_script.c:635, pl_com.c:204,247) run
 *   outside the hyper and write dir first or are not reached in a preview. */
static bool rr_clock_picks_look(CalcSym fn)
{
    static const char *const names[] = {"hyper_rock_burst", "hyper_roll_burst"};
    if (!fn) return false;
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strcmp(fn, names[i])) return true;
    return false;
}

RrStatus routine_run_ev(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    RrStatus st;
    switch (n->kind) {
    case RX_NUM: *out = calc_int(n->num); return RS_OK;
    case RX_FLT:
    case RX_STR: *out = calc_none(); return RS_OK;
    case RX_ID: return rr_lookup(m, n->s, vars, fn, out);
    case RX_MEM: {
        CalcVal obj;
        /* shl30_01_tbl_e[idx].no / .dir: an anonymous struct table (routine_run_coil.c) */
        if (m->preview_coil && n->a && n->a->kind == RX_IDX && n->a->a && n->a->a->kind == RX_ID &&
            !strcmp(n->a->a->s, "shl30_01_tbl_e")) {
            CalcVal iv;
            if ((st = routine_run_ev(m, n->a->b, vars, fn, &iv)) != RS_OK) return st;
            return rr_coil_tbl_e(m, iv, n->s, out);
        }
        /* Sys->game_timer0 (include/system.h:33) read by a shot's code (a routine of an src/shlXX_YY.c or
         * src/plsXX_YY.c file the effects stage is running): src/sys_task.c:239-243 counts it on every frame, and
         * nothing ties it to the move, so a preview shows one version: 0 on the move's first frame and one more each
         * frame of the game from there (rrx_preview_clock). The preview's chosen version (user ruling, 2026-12-03), not
         * the only one. A read by the fighter's own code keeps the conventions below. */
        if (m->preview && m->fx && m->fx->cur_file && !strcmp(n->s, "game_timer0") && n->a &&
            n->a->kind == RX_ID && !strcmp(n->a->s, "Sys")) {
            *out = calc_int(rrx_preview_clock(m));
            return RS_OK;
        }
        /* Offline sys_task increments the game clock after each task tick.
         * Choose a reachable activation phase divisible by 16 for Tron's
         * dust-only normal: pls10_05.c neither hits nor writes the fighter.
         * No absolute clock value or gameplay timer is inferred. */
        if (m->preview &&
            (rr_clock_picks_look(m->cur_func) ||
             (m->data->char_id == 0x10 && !strcmp(m->cur_func, "crouch_kick_move")) ||
             (m->preview_heal_partner && !strcmp(m->cur_func,"heal_init")) ||
             /* s_pl14.c:enou_rush 2381-2383: the clock only picks the rush's colour
              * entry and gates one dust_set; neither is read back by the move. */
             (m->preview_giant == 3 && !strcmp(m->cur_func, "enou_rush"))) &&
            !strcmp(n->s, "game_timer0") && n->a && n->a->kind == RX_ID &&
            !strcmp(n->a->s, "Sys")) {
            *out = calc_int((m->tick - 1) & 15);
            return RS_OK;
        }
        /* s_pl0c.c:2400 only compares the system task with the attract demo's 1. The connecting route is a round
         * being played from the menus: task 2 (sys_mode.c:720, select.c:420). */
        if (m->maximum && fn && !strcmp(fn->name, "maximum_turn") && !strcmp(n->s, "r_no_0") && n->a &&
            n->a->kind == RX_ID && !strcmp(n->a->s, "Sys")) {
            *out = calc_int(2);
            return RS_OK;
        }
        /* The wall dash selects camera X mode 1 (scr_x_stop). Its
         * stationary eye is the coordinate origin of this scenario. */
        if (m->preview && !strcmp(n->s, "x") && n->a && n->a->kind == RX_IDX &&
            n->a->b && n->a->b->kind == RX_NUM && n->a->b->num == 0 &&
            n->a->a && n->a->a->kind == RX_MEM && !strcmp(n->a->a->s, "eye") &&
            n->a->a->a && n->a->a->a->kind == RX_ID && !strcmp(n->a->a->a->s, "scr_work")) {
            /* The general camera coordinate is unknown, not zero.
             * Position-only assignments may propagate it; a branch
             * requiring its value must still refuse execution. */
            *out = m->bee ? calc_f32(rr_bee_eye_x(m)) : m->preview_wall_action == 5 ? calc_f32(0.0f) :
                m->preview_corner_whiff && (m->data->char_id == 0x16 || m->data->char_id == 0x05 ||
                    (m->data->char_id == 0x11 && m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl11_00")) ||
                    (m->data->char_id == 0x26 && !strcmp(m->entry,"sp_warp")) ||
                    (m->data->char_id == 0x28 && (!strcmp(m->entry,"sp_strike") || !strcmp(m->entry,"sp_escape") || !strcmp(m->entry,"sp_explosion"))) ||
                    (m->data->char_id == 0x14 && !strcmp(m->entry,"sp_wall")) ||
                    (m->data->char_id == 0x20 && m->entry && !strcmp(m->entry,"help_main") && m->fx &&
                     m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl20_01"))) ?
                calc_f32(m->preview_corner_eye_x) : calc_none();
            return RS_OK;
        }
        /* s_pl14.c:enou_atck_ck/enou_rush with the installed giant: a single tap.
         * The button goes down on the command tick (pad_sw.on, include/key.h:
         * LP 0x0200, HP 0x0100, a kick 0x0040) and is up from the next tick
         * (pad_sw.now). The stick stays neutral. No other read is answered. */
        if (m->preview_giant && n->a && fn &&
            ((!strcmp(n->s, "pad_sw.on") && !strcmp(fn->name, "enou_atck_ck")) ||
             (!strcmp(n->s, "pad_sw.now") && !strcmp(fn->name, "enou_rush")))) {
            CalcVal owner;
            if ((st = routine_run_ev(m, n->a, vars, fn, &owner)) != RS_OK) return st;
            bool on = !strcmp(n->s, "pad_sw.on");
            if (routine_run_is_work(owner) && owner.u.work == m->fighter &&
                ((on && m->tick == 1) || (!on && m->tick > 1))) {
                RrTraceRec tr;
                tr.tick = m->tick; tr.func = m->cur_func; tr.line = m->cur_line;
                tr.field = calc_sym(n->s);
                VEC_PUSH(&m->trace, tr);
                *out = calc_int(on ? (m->preview_giant == 1 ? 0x0200 : m->preview_giant == 2 ? 0x0100 : 0x0040) : 0);
                return RS_OK;
            }
            return rr_unknown("the giant's button word is read outside its tap scenario");
        }
        /* pl_sub.c:780-781 and the pad's edge word: pad_sw.on is set only on the
         * frame a button goes down. Wall Walk's wall_off_ck (s_pl14.c:2962,2975)
         * reads it after the command's window; with no scripted presses it is 0. */
        if (m->preview && m->preview_corner_whiff && m->data->char_id == 0x14 && !strcmp(n->s, "pad_sw.on") &&
            n->a && m->entry &&
            !strcmp(m->entry, "sp_wall") && fn && !strcmp(fn->name, "wall_off_ck")) {
            CalcVal owner;
            if ((st = routine_run_ev(m, n->a, vars, fn, &owner)) != RS_OK) return st;
            if (routine_run_is_work(owner) && owner.u.work == m->fighter && !m->presses &&
                (!m->has_held_switch || !m->held_switch) && m->tick > ROUTINE_RUN_HOLD_TICKS + 1) {
                RrTraceRec tr;
                tr.tick = m->tick; tr.func = m->cur_func; tr.line = m->cur_line;
                tr.field = calc_sym("pad_sw.on");
                VEC_PUSH(&m->trace, tr);
                *out = calc_int(0);
                return RS_OK;
            }
            return rr_unknown("pad_sw.on read before the command's input window ends");
        }
        if ((st = routine_run_ev(m, n->a, vars, fn, &obj)) != RS_OK) return st;
        if (rrv_is_pl_work(obj) && (st = rrv_pl_work_elem(m, obj, &obj)) != RS_OK) return st;
        /* The fighter's gauge and gauge_level pointers read by a shot's code: pl_init's pl_work_set points them at the
         * versus system's gauge[pl_no] and gauge_level[pl_no] for every fighter of both teams (src/pl_sub.c:181,
         * :313-314), and no other code writes the pointers. The run holds them as set (an opaque pointer, true in a
         * branch) and not the amounts behind them: the fighter's own moves fill the gauge, so a dereference reads
         * unknown (vs_gauge, RX_DEREF). Met on Morrigan's shl03_00_drain (src/shl03_00.c:38-39), whose amounts feed only
         * the HOST_PORT trace. False if a fighter's work could lack pl_init's set-up. */
        if (m->preview && m->fx && m->fx->cur_file && (!strcmp(n->s, "gauge") || !strcmp(n->s, "gauge_level")) &&
            routine_run_is_work(obj) && obj.u.work == m->fighter &&
            routine_run_work_get(m->fighter, calc_sym(n->s)).kind == CV_NONE) {
            *out = routine_run_val_opaque(routine_run_opaque_new(m->arena, calc_sym("vs_gauge")));
            return RS_OK;
        }
        if (m->preview && rr_struct_view(obj)) return rr_struct_member(m, obj, n->s, out);
        if (m->preview && rr_own_view(obj)) return rr_own_view_member(m, obj, n->s, out);
        return routine_run_read(m, obj, n->s, out);
    }
    case RX_IDX: {
        const RrExpr *inner = n->a;
        /* view->member[k] of a struct over a work's own area (src/shl17_00.c:257-300 cv->step[k]) */
        if (m->preview && n->a->kind == RX_MEM) {
            CalcVal view, iv;
            if (rr_own_view_base(m, n->a->a, vars, fn, &view)) {
                if ((st = routine_run_ev(m, n->b, vars, fn, &iv)) != RS_OK) return st;
                if (iv.kind != CV_INT) return rr_unknown("an index over a work's own area the run does not hold");
                return rr_own_view_elem(m, view, n->a->s, iv.u.i, out);
            }
        }
        /* view->member[k] of a struct view over a work's fields (shl33_02.c: trail->x[i]) */
        if (m->preview && rr_struct_member_expr(n->a, vars)) {
            CalcVal base, iv;
            if ((st = routine_run_ev(m, n->a, vars, fn, &base)) != RS_OK) return st;
            if ((st = routine_run_ev(m, n->b, vars, fn, &iv)) != RS_OK) return st;
            if (iv.kind != CV_INT) return rr_unknown("a field view with an unknown index");
            return rr_field_view_get(m, base.u.opaque, iv.u.i, out);
        }
        CalcVal base, iv;
        /* s_pl11.c:2626,2673: resolve the point slot of this assist's
         * own side. No other team array or index is supplied. */
        if (m->preview_heal_partner && m->cur_func && !strcmp(m->cur_func,"heal_hit") &&
            n->b->kind==RX_NUM && n->b->num==0 && inner->kind==RX_IDX &&
            inner->a->kind==RX_MEM && !strcmp(inner->a->s,"team_w") &&
            inner->a->a->kind==RX_ID && !strcmp(inner->a->a->s,"vs_sys_work")) {
            if ((st=routine_run_ev(m,inner->b,vars,fn,&iv))!=RS_OK) return st;
            if (!routine_run_val_eq(iv,routine_run_work_get(m->fighter,calc_sym("pl_no"))) ||
                !routine_run_val_eq(iv,calc_int(0)))
                return rr_unknown("Heal requires its own point teammate");
            *out=routine_run_val_work(m->preview_heal_partner);
            return RS_OK;
        }
        /* shl2c_03.c:hold: the team's point slot of the magnets' own side (Hyper Grav's scenario). */
        if (m->grav && fn && !strcmp(fn->name,"shl2c_03_hold") &&
            n->b->kind==RX_NUM && n->b->num==0 && inner->kind==RX_IDX &&
            inner->a->kind==RX_MEM && !strcmp(inner->a->s,"team_w") &&
            inner->a->a->kind==RX_ID && !strcmp(inner->a->a->s,"vs_sys_work")) {
            if ((st=routine_run_ev(m,inner->b,vars,fn,&iv))!=RS_OK) return st;
            if (!routine_run_val_eq(iv,routine_run_work_get(m->fighter,calc_sym("pl_no"))))
                return rr_unknown("Hyper Grav hold reads a team slot other than its own side");
            return rr_grav_team_point(m,&iv,out);
        }
        if (m->preview && inner->kind == RX_MEM && !strcmp(inner->s, "chain_tbl")) {
            if ((st = routine_run_ev(m, inner, vars, fn, &base)) != RS_OK ||
                (st = routine_run_ev(m, n->b, vars, fn, &iv)) != RS_OK) return st;
            return rr_index(m, base, iv, out);
        }
        int subs = 0;
        while (inner->kind == RX_IDX) {
            inner = inner->a;
            subs++;
        }
        /* p->member[i] with member an array of more dimensions than the subscripts is an array, which C turns into its
         * address: nothing is read (src/shl0b_01.c:213 `part = fr->part[0]`, Sint8 part[2][4] at include/pl0b_def.h:69).
         * Over a pointer the run does not hold, that address is a pointer the run does not hold either; a read through
         * it stays lost where it happens. */
        if (m->preview && inner->kind == RX_MEM && inner->a && inner->a->kind == RX_ID && m->fx && m->fx->cur_file &&
            subs < rr_member_array_dims(m->fx->cur_file, fn, inner->a->s, inner->s)) {
            CalcVal p;
            if ((st = routine_run_ev(m, inner->a, vars, fn, &p)) != RS_OK) return st;
            if (!(routine_run_is_work(p) || p.kind == CV_LOCAL || routine_run_is_vssys(p) || routine_run_is_scratch(p) ||
                  rr_struct_view(p) || rr_own_view(p) || rr_field_view(p))) {
                *out = calc_none();
                return RS_OK;
            }
        }
        if (inner->kind == RX_MEM) {
            CalcVal obj;
            CalcSym name;
            if ((st = routine_run_key(m, n, vars, fn, &obj, &name)) != RS_OK) return st;
            if (obj.kind == CV_LOCAL || routine_run_is_vssys(obj) || routine_run_is_scratch(obj)) {
                return routine_run_obj_get(m, obj, name, out);
            }
            if (routine_run_is_work(obj)) return routine_run_read(m, obj, name, out);
        }
        if ((st = routine_run_ev(m, n->a, vars, fn, &base)) != RS_OK) return st;
        if ((st = routine_run_ev(m, n->b, vars, fn, &iv)) != RS_OK) return st;
        if (m->preview && rr_field_view(base)) {
            if (iv.kind != CV_INT) return rr_unknown("a field view with an unknown index");
            return rr_field_view_get(m, base.u.opaque, iv.u.i, out);
        }
        /* shl30_01_init takes the first row and advances by level*4
         * over the contiguous Sint16 offset records. Restrict the
         * flattened extent to the two named arrays and their actual shape. */
        if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_01") && fn && !strcmp(fn->name,"shl30_01_init") &&
            n->a->kind == RX_ID && (!strcmp(n->a->s,"shl30_01_ofs_a") || !strcmp(n->a->s,"shl30_01_ofs_b")) &&
            n->b->kind == RX_NUM && n->b->num == 0 && iv.kind == CV_INT && iv.u.i == 0 &&
            base.kind == CV_TBL && base.u.tbl->kind == 'i') {
            const CItem *table = base.u.tbl->int_rows;
            size_t rows = !strcmp(n->a->s,"shl30_01_ofs_a") ? 4 : 5;
            if (!table || table->n != rows || table->pointer_bits != 16 || table->pointer_unsigned)
                return rr_unknown("unexpected Coil offset table layout");
            CItem *flat = calc_arena_alloc(m->arena,sizeof *flat);
            CItem *items = calc_arena_alloc(m->arena,rows * 4 * sizeof *items);
            for (size_t r = 0; r < rows; r++) {
                const CItem *row = &table->items[r];
                if (row->text || row->n != 4 || row->pointer_bits != 16 || row->pointer_unsigned)
                    return rr_unknown("unexpected Coil offset row layout");
                for (size_t c = 0; c < 4; c++) {
                    if (!row->items[c].text) return rr_unknown("unexpected Coil offset component");
                    items[r*4+c] = row->items[c];
                }
            }
            *flat = (CItem){.items=items,.n=rows*4,.pointer_bits=16};
            *out = make_int_tbl(m,flat);
            return RS_OK;
        }
        /* s_pl0c.c: sting_spd_set deliberately walks the two contiguous
         * four-component strength records of one phase on the target ABI.
         * Preserve that specific eight-element extent, not arbitrary
         * multidimensional pointer arithmetic. */
        if (m->preview && m->data->char_id == 0x0c && fn &&
            !strcmp(fn->name, "sting_spd_set") && n->a->kind == RX_IDX &&
            n->a->a->kind == RX_ID && !strcmp(n->a->a->s, "pl0c_sting_spd_tbl") &&
            n->b->kind == RX_NUM && n->b->num == 0 &&
            iv.kind == CV_INT && iv.u.i == 0 && base.kind == CV_TBL &&
            base.u.tbl->kind == 'i') {
            const CItem *phase = base.u.tbl->int_rows;
            if (!phase || phase->pointer_bits != 32 || phase->pointer_unsigned || phase->n != 2)
                return rr_unknown("unexpected Spider Sting speed phase layout");
            for (size_t r = 0; r < 2; r++) {
                const CItem *row = &phase->items[r];
                if (row->text || row->pointer_bits != 32 || row->pointer_unsigned || row->n != 4)
                    return rr_unknown("unexpected Spider Sting strength record layout");
                for (size_t c = 0; c < 4; c++)
                    if (!row->items[c].text)
                        return rr_unknown("unexpected Spider Sting speed component");
            }
            CItem *flat = calc_arena_alloc(m->arena, sizeof *flat);
            CItem *items = calc_arena_alloc(m->arena, 8 * sizeof *items);
            *flat = (CItem){.items = items, .n = 8, .pointer_bits = 32};
            for (size_t r = 0; r < 2; r++)
                for (size_t c = 0; c < 4; c++)
                    items[r * 4 + c] = phase->items[r].items[c];
            *out = make_int_tbl(m, flat);
            return RS_OK;
        }
        if (m->preview && n->a->kind == RX_ID && iv.kind == CV_INT && base.kind == CV_TBL &&
            base.u.tbl->kind == 'i' && (m->int_tables || fn)) {
            /* NAME[r] of a table declared [A][B] with full rows: the row, which a pointer made from it may walk
             * past (routine_run_effects.c rrx_preview_tables, src/pls0e_00.c:117-120). The routine's own tables come
             * first, as NAME resolves to them first (rr_itables in the RX_ID read above; rrx_flat_local_tables,
             * src/shl28_01.c:105,161-166). */
            char key[160];
            SmapVal fv, tv;
            const StrMap *tabs = fn ? rr_itables(m, fn) : NULL;
            if (!tabs || !smap_get(tabs, n->a->s, NULL)) tabs = m->int_tables;
            snprintf(key, sizeof key, "%s[]", n->a->s);
            if (tabs && smap_get(tabs, key, &fv) && smap_get(tabs, n->a->s, &tv) &&
                tv.p == base.u.tbl->int_rows && base.u.tbl->int_rows->n &&
                iv.u.i >= 0 && (uint64_t)iv.u.i < base.u.tbl->int_rows->n) {
                const CItem *fl = fv.p;
                size_t rows = base.u.tbl->int_rows->n;
                if ((st = rr_index(m, base, iv, out)) != RS_OK) return st;
                if (out->kind == CV_TBL && out->u.tbl->kind == 'i' && fl->n % rows == 0) {
                    RrTbl *row = calc_arena_alloc(m->arena, sizeof *row);
                    *row = *out->u.tbl;
                    row->flat = fl;
                    row->flat_off = iv.u.i * (int64_t)(fl->n / rows);
                    *out = routine_run_val_tbl(row);
                }
                return RS_OK;
            }
        }
        return rr_index(m, base, iv, out);
    }
    case RX_UN: {
        CalcVal v;
        if ((st = routine_run_ev(m, n->a, vars, fn, &v)) != RS_OK) return st;
        if (!strcmp(n->s, "!") &&
            (v.kind == CV_WORK || v.kind == CV_LOCAL || v.kind == CV_FN || v.kind == CV_OPAQUE ||
             (m->preview && v.kind == CV_TBL && v.u.tbl->kind == 'p'))) {
            *out = calc_int(0);
            return RS_OK;
        }
        if (v.kind != CV_INT) {
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(n->s, "!")) *out = calc_int(v.u.i == 0 ? 1 : 0);
        else if (!strcmp(n->s, "~")) *out = calc_int(routine_run_s32((int64_t)(~(uint64_t)v.u.i)));
        else if (!strcmp(n->s, "-")) *out = calc_int(routine_run_s32((int64_t)(-(uint64_t)v.u.i)));
        else *out = v;
        return RS_OK;
    }
    case RX_BIN: return routine_run_bin(m, n, vars, fn, out);
    case RX_TERN: {
        CalcVal c;
        bool cond;
        if ((st = routine_run_ev(m, n->a, vars, fn, &c)) != RS_OK) return st;
        if ((st = rr_test(m, c, "a ?: condition", &cond)) != RS_OK) return st;
        return routine_run_ev(m, cond ? n->b : n->c, vars, fn, out);
    }
    case RX_CAST: {
        CalcVal v;
        /* ( T * )&ew->obj_flag of the file's own struct T over a work that runs the file: the work's own area, as its
         * SHLxx_yy_LW macro gives it (src/shl11_01.c:86, src/shl25_04.c:42,63, src/pls11_00.c:85). */
        if (m->preview && m->fx && m->fx->cur_file && n->a && n->a->kind == RX_ADDR && n->a->a &&
            n->a->a->kind == RX_MEM && n->a->a->a && n->a->a->a->kind == RX_ID &&
            rr_own_area_cast(m->fx->cur_file, n->words, n->nwords, n->a->a->s)) {
            if ((st = routine_run_ev(m, n->a->a->a, vars, fn, &v)) != RS_OK) return st;
            if (v.kind == CV_WORK && v.u.work->fx && v.u.work->fx->linked && v.u.work->fx->own &&
                v.u.work->fx->stem && !strcmp(v.u.work->fx->stem, m->fx->cur_file->stem)) {
                *out = routine_run_val_local(routine_run_local_new(m->arena, v.u.work->fx->own));
                return RS_OK;
            }
        }
        if ((st = routine_run_ev(m, n->a, vars, fn, &v)) != RS_OK) return st;
        *out = routine_run_cast(n->words, n->nwords, v);
        return RS_OK;
    }
    case RX_COMMA: {
        CalcVal v = calc_none();
        for (size_t i = 0; i < n->n; i++) {
            if ((st = routine_run_ev(m, n->items[i], vars, fn, &v)) != RS_OK) return st;
        }
        *out = v;
        return RS_OK;
    }
    case RX_ADDR: {
        const RrExpr *inner = n->a;
        CalcVal v;
        /* shl2c_03_fly: em == &pl_work[ew->work3], the target on the frame of the hit (Hyper Grav's scenario). */
        if (m->grav && fn && !strcmp(fn->name, "shl2c_03_fly") && inner->kind == RX_IDX && inner->a->kind == RX_ID &&
            !strcmp(inner->a->s, "pl_work")) {
            if ((st = routine_run_ev(m, inner->b, vars, fn, &v)) != RS_OK) return st;
            return rr_grav_pl_work(m, &v, out);
        }
        if (lunch_bytes_context(m) && inner->kind==RX_IDX && inner->a->kind==RX_MEM &&
            !strcmp(inner->a->s,"tlocal") && inner->b->kind==RX_ID && !strcmp(inner->b->s,"TM_PIECE")) {
            CalcVal index;
            if ((st=routine_run_ev(m,inner->a->a,vars,fn,&v))!=RS_OK ||
                (st=routine_run_ev(m,inner->b,vars,fn,&index))!=RS_OK) return st;
            if(v.kind!=CV_WORK || v.u.work!=m->fighter || !routine_run_val_eq(index,calc_int(4)))
                return rr_unknown("Lunch Rush piece overlay owner or offset differs");
            RrTbl *p=calc_arena_alloc(m->arena,sizeof *p);
            memset(p,0,sizeof *p); p->kind='b'; p->byte_owner=m->fighter;
            *out=routine_run_val_tbl(p); return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_03") && inner->kind == RX_ID &&
            !strcmp(inner->s,"shl30_03_char")) {
            PyReMatch *decl = pyre_search(pyre_cached("static\\s+CHAR_DATA\\s+shl30_03_char\\s*=\\s*\\{\\s*(?:0\\s*,\\s*){11}0x2e\\s*\\}",0),
                m->fx->cur_file->stripped,0,PYRE_END);
            if (!decl) return rr_unknown("unreviewed Strike static collision record");
            pyre_match_free(decl);
            *out = routine_run_val_opaque(routine_run_opaque_new(m->arena,inner->s));
            return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_01") && inner->kind == RX_ID && !strcmp(inner->s,"shl30_01_char")) {
            *out = routine_run_val_opaque(routine_run_opaque_new(m->arena,inner->s));
            return RS_OK;
        }
        if (m->preview_corner_whiff && m->data->char_id == 0x0c &&
            m->entry && !strcmp(m->entry,"sp_maximum") && fn &&
            (!strcmp(fn->name,"maximum_y_ck") || !strcmp(fn->name,"maximum_x_ck")) &&
            inner->kind == RX_ID && !strcmp(inner->s,"scr_work")) {
            *out = (CalcVal){.kind=CV_SCRWORK,.u.vs=m->scr};
            return RS_OK;
        }
        if (m->preview && m->data->char_id == 0x17 && m->entry &&
            !strcmp(m->entry,"sp_timeflip") && fn && !strcmp(fn->name,"pls17_04_set") &&
            inner->kind == RX_MEM && !strcmp(inner->s,"char_no") &&
            inner->a->kind == RX_CALL && inner->a->a->kind == RX_ID &&
            !strcmp(inner->a->a->s,"PLS17_04_LW") && inner->a->n == 1) {
            if ((st = routine_run_ev(m,inner->a->items[0],vars,fn,&v)) != RS_OK) return st;
            if (v.kind != CV_WORK || !v.u.work->fx || !v.u.work->fx->linked ||
                strcmp(v.u.work->fx->stem,"pls17_04"))
                return rr_unknown("Time Flip char_no address requires live effect work");
            *out = v;
            return RS_OK;
        }
        if (inner->kind == RX_ID && rr_static_ref_make(m, vars, inner->s, out)) return RS_OK; /* src/shl12_00.c:177 */
        if (inner->kind == RX_ID && calc_map_get(vars, inner->s, &v) && routine_run_is_scratch(v)) {
            *out = rr_vec_cell_addr(m, vars, inner->s, v);
            return RS_OK;
        }
        if (m->preview_coil && inner->kind == RX_MEM && !strcmp(inner->s, "timer")) {
            /* &lw->timer of the coil head (shl30_01.c:1348), routine_run_coil.c */
            if ((st = routine_run_ev(m, inner->a, vars, fn, &v)) != RS_OK) return st;
            if (rr_coil_timer_addr(m, v, out)) return RS_OK;
        }
        /* &view[k] of a field view: a pointer k elements further into the same field */
        if (m->preview && inner->kind == RX_IDX && rr_view_base(inner->a, vars)) {
            CalcVal base, index;
            if ((st = routine_run_ev(m, inner->a, vars, fn, &base)) != RS_OK) return st;
            if (rr_field_view(base)) {
                RrOpaque *o;
                if ((st = routine_run_ev(m, inner->b, vars, fn, &index)) != RS_OK) return st;
                if (index.kind != CV_INT) return rr_unknown("a field view with an unknown index");
                o = routine_run_opaque_new(m->arena, base.u.opaque->label);
                *o = *base.u.opaque;
                o->row += index.u.i * (routine_run_width_bits(o->width) / 8);
                *out = routine_run_val_opaque(o);
                return RS_OK;
            }
        }
        /* &lw->member of a live effect's own area (shl06_01.c:264 passes &lw->flash_timer): read and written
         * through * only (rr_lw_member). */
        if (m->preview && m->fx && inner->kind == RX_MEM) {
            CalcVal obj;
            CalcSym key;
            if ((st = routine_run_key(m, inner, vars, fn, &obj, &key)) != RS_OK) return st;
            if (obj.kind == CV_LOCAL && !strchr(key, '[') && rr_fx_own_live(m, obj.u.local->work)) {
                RrOpaque *o = routine_run_opaque_new(m->arena, calc_sym("lw_member"));
                o->owner = obj.u.local->work;
                o->member = key;
                *out = routine_run_val_opaque(o);
                return RS_OK;
            }
        }
        if (inner->kind == RX_IDX && inner->a->kind == RX_MEM && !strcmp(inner->a->s, "tlocal") &&
            inner->b->kind == RX_NUM && inner->b->num == 0) {
            return routine_run_ev(m, inner->a, vars, fn, out);
        }
        if (m->preview && inner->kind == RX_IDX && inner->a->kind == RX_ID) {
            SmapVal known;
            const StrMap *local = fn ? rr_itables(m, fn) : NULL;
            bool table = (local && smap_get(local, inner->a->s, &known)) ||
                         (m->int_tables && smap_get(m->int_tables, inner->a->s, &known));
            if (table || (calc_map_get(vars, inner->a->s, &v) && v.kind == CV_TBL && v.u.tbl->kind == 'p')) {
                CalcVal base, index;
                if ((st = routine_run_ev(m, inner->a, vars, fn, &base)) != RS_OK ||
                    (st = routine_run_ev(m, inner->b, vars, fn, &index)) != RS_OK) return st;
                if (index.kind != CV_INT) return rr_unknown("an integer pointer with an unknown offset");
                return rr_int_pointer(m, base, index.u.i, 0, out);
            }
        }
        *out = routine_run_val_scratch(routine_run_scratch_new(m->arena));
        return RS_OK;
    }
    case RX_DEREF: {
        CalcVal v;
        if ((st = routine_run_ev(m, n->a, vars, fn, &v)) != RS_OK) return st;
        if (v.kind == CV_FN) {
            *out = v;
            return RS_OK;
        }
        if (m->preview && v.kind == CV_TBL && v.u.tbl->kind == 'p')
            return rr_index(m, v, calc_int(0), out);
        if (m->preview_coil && rr_coil_timer_deref(m, v, out)) return RS_OK; /* routine_run_coil.c */
        if (rr_static_ref(v)) return rr_static_ref_get(v.u.opaque, out); /* src/shl12_00.c:178 *tp */
        if (rr_lw_member(v)) {
            RrLocal l = {v.u.opaque->owner};
            *out = routine_run_local_get(&l, v.u.opaque->member);
            return RS_OK;
        }
        if (rr_field_view(v)) return rr_field_view_get(m, v.u.opaque, 0, out);
        if (v.kind == CV_OPAQUE && v.u.opaque && !strcmp(v.u.opaque->label, "vs_gauge")) {
            *out = calc_none(); /* the gauge's amount is not held (RX_MEM, vs_gauge) */
            return RS_OK;
        }
        return rr_unknown("a dereference the run does not read");
    }
    case RX_ASSIGN: return rr_assign(m, n, vars, fn, out);
    case RX_PRE:
    case RX_POST: {
        CalcVal old, nv;
        if ((st = routine_run_ev(m, n->a, vars, fn, &old)) != RS_OK) return st;
        if (m->preview && old.kind == CV_TBL && old.u.tbl->kind == 'p') {
            if ((st = rr_int_pointer(m, old, !strcmp(n->s, "++") ? 1 : -1, 0, &nv)) != RS_OK) return st;
        } else if (m->preview && rr_own_view(old)) { /* src/shl2d_02.c:131 rec ++ */
            if ((st = rr_own_view_move(m, old, !strcmp(n->s, "++") ? 1 : -1, &nv)) != RS_OK) return st;
        } else nv = old.kind == CV_INT ? calc_int(util_add(old.u.i, !strcmp(n->s, "++") ? 1 : -1)) : calc_none();
        if ((st = rr_store(m, n->a, nv, vars, fn)) != RS_OK) return st;
        *out = n->kind == RX_PRE ? nv : old;
        return RS_OK;
    }
    case RX_CALL: return rr_call_expr(m, n, vars, fn, out);
    default: return rr_unknown("an expression the run does not read (%s)", routine_run_expr_kind_name(n->kind));
    }
}

static RrStatus bin_int_op(const char *op, int64_t a, int64_t b, CalcVal *out)
{
    uint64_t ua = (uint64_t)a, ub = (uint64_t)b;
    if (!strcmp(op, "+")) {
        *out = calc_int(routine_run_s32((int64_t)(ua + ub)));
        return RS_OK;
    }
    if (!strcmp(op, "-")) {
        *out = calc_int(routine_run_s32((int64_t)(ua - ub)));
        return RS_OK;
    }
    if (!strcmp(op, "*")) {
        *out = calc_int(routine_run_s32((int64_t)(ua * ub)));
        return RS_OK;
    }
    if (!strcmp(op, "/") || !strcmp(op, "%")) {
        uint64_t aa, bb, q;
        int64_t sq;
        if (b == 0) return rr_unknown("a division by zero");
        aa = a < 0 ? 0u - (uint64_t)a : (uint64_t)a;
        bb = b < 0 ? 0u - (uint64_t)b : (uint64_t)b;
        q = aa / bb;
        sq = (a < 0) == (b < 0) ? (int64_t)q : (int64_t)(0u - q);
        if (!strcmp(op, "/")) *out = calc_int(routine_run_s32(sq));
        else *out = calc_int(routine_run_s32((int64_t)(ua - (uint64_t)sq * ub)));
        return RS_OK;
    }
    if (!strcmp(op, "<<")) {
        *out = calc_int(routine_run_s32((int64_t)(ua << (b & 31))));
        return RS_OK;
    }
    if (!strcmp(op, ">>")) {
        *out = calc_int(util_shr(a, b & 31));
        return RS_OK;
    }
    if (!strcmp(op, "&")) {
        *out = calc_int(a & b);
        return RS_OK;
    }
    if (!strcmp(op, "|")) {
        *out = calc_int(a | b);
        return RS_OK;
    }
    if (!strcmp(op, "^")) {
        *out = calc_int(a ^ b);
        return RS_OK;
    }
    if (!strcmp(op, "==")) *out = calc_int(a == b ? 1 : 0);
    else if (!strcmp(op, "!=")) *out = calc_int(a != b ? 1 : 0);
    else if (!strcmp(op, "<")) *out = calc_int(a < b ? 1 : 0);
    else if (!strcmp(op, ">")) *out = calc_int(a > b ? 1 : 0);
    else if (!strcmp(op, "<=")) *out = calc_int(a <= b ? 1 : 0);
    else if (!strcmp(op, ">=")) *out = calc_int(a >= b ? 1 : 0);
    else return rr_internal("KeyError", "'%s'", op);
    return RS_OK;
}

/* pl_work + k and pl_work - k (rrv_pl_work_elem): the same pointer k works on. Whether it may be read is decided there. */
static bool rr_pl_work_step(RrMachine *m, const char *op, CalcVal a, CalcVal b, CalcVal *out)
{
    RrOpaque *o;
    if (!rrv_is_pl_work(a) || b.kind != CV_INT || (strcmp(op, "+") && strcmp(op, "-")) || b.u.i < -64 || b.u.i > 64)
        return false;
    o = routine_run_opaque_new(m->arena, a.u.opaque->label);
    o->row = a.u.opaque->row + (op[0] == '+' ? b.u.i : -b.u.i);
    *out = routine_run_val_opaque(o);
    return true;
}

/* `x & 0` is 0 for every integer x (C's bitwise AND; only integers can be its operands), so an operand the run does
 * not hold gives 0 there, as pl17_main's `sw_hold[0] &= pl_new_lvbt` (src/s_pl17.c:301) once nothing is pressed
 * after the command: shl17_01_move then reads the cleared switch (src/shl17_01.c:144,147). */
static bool rr_and_zero(const char *op, CalcVal a, CalcVal b)
{
    if (strcmp(op, "&") != 0) return false;
    return (a.kind == CV_NONE && b.kind == CV_INT && b.u.i == 0) || (b.kind == CV_NONE && a.kind == CV_INT && a.u.i == 0);
}

RrStatus routine_run_bin(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    const char *op = n->s;
    RrStatus st;
    CalcVal a, b;
    bool is_and = !strcmp(op, "&&"), is_or = !strcmp(op, "||");
    if ((is_and || is_or) && m->join_unknown) {
        CalcVal lv, rv;
        bool at, bt;
        if ((st = routine_run_ev(m, n->a, vars, fn, &lv)) != RS_OK) return st;
        if ((st = rr_test(m, lv, rr_logic_what(n, true), &at)) != RS_OK) return st;
        if (is_and && !at) {
            *out = calc_int(0);
            return RS_OK;
        }
        if (is_or && at) {
            *out = calc_int(1);
            return RS_OK;
        }
        if ((st = routine_run_ev(m, n->b, vars, fn, &rv)) != RS_OK) return st;
        if ((st = rr_test(m, rv, rr_logic_what(n, false), &bt)) != RS_OK) return st;
        *out = calc_int(bt ? 1 : 0);
        return RS_OK;
    }
    if (is_and || is_or) {
        CalcVal lv, rv;
        bool at, bt;
        st = routine_run_ev(m, n->a, vars, fn, &lv);
        if (st == RS_UNKNOWN) {
            if (!m->has_guard || !(rr_pure_expr(n->a) && rr_pure_expr(n->b))) return st;
            routine_run_err_clear();
            lv = calc_none();
        } else if (st != RS_OK) {
            return st;
        }
        if (lv.kind == CV_NONE && rr_pure_expr(n->b)) {
            if ((st = routine_run_ev(m, n->b, vars, fn, &rv)) != RS_OK) return st;
            if (is_and && routine_run_val_eq(rv, calc_int(0))) {
                *out = calc_int(0);
                return RS_OK;
            }
            if (is_or && rv.kind == CV_INT && rv.u.i != 0) {
                *out = calc_int(1);
                return RS_OK;
            }
        }
        if ((st = routine_run_truth(lv, rr_logic_what(n, true), &at)) != RS_OK) return st;
        if (is_and) {
            if (!at) {
                *out = calc_int(0);
                return RS_OK;
            }
            if ((st = routine_run_ev(m, n->b, vars, fn, &rv)) != RS_OK) return st;
            if ((st = routine_run_truth(rv, rr_logic_what(n, false), &bt)) != RS_OK) return st;
            *out = calc_int(bt ? 1 : 0);
            return RS_OK;
        }
        if (at) {
            *out = calc_int(1);
            return RS_OK;
        }
        if ((st = routine_run_ev(m, n->b, vars, fn, &rv)) != RS_OK) return st;
        if ((st = routine_run_truth(rv, rr_logic_what(n, false), &bt)) != RS_OK) return st;
        *out = calc_int(bt ? 1 : 0);
        return RS_OK;
    }
    if ((st = routine_run_ev(m, n->a, vars, fn, &a)) != RS_OK) return st;
    if ((st = routine_run_ev(m, n->b, vars, fn, &b)) != RS_OK) return st;
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"shl30_03") && !strcmp(op,"+") &&
        a.kind == CV_OPAQUE && !strcmp(a.u.opaque->label,"strike_frame_box_table")) {
        if (b.kind != CV_INT || b.u.i < 0 || (uint64_t)b.u.i >= m->data->frame_boxes.n)
            return rr_unknown("Strike frame-box index outside its table");
        *out = b;
        return RS_OK;
    }
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"shl30_01") && !strcmp(op,"+") &&
        a.kind == CV_OPAQUE && !strcmp(a.u.opaque->label,"coil_frame_box_table") &&
        b.kind == CV_INT && b.u.i == 0x2e && (uint64_t)b.u.i < m->data->frame_boxes.n) {
        *out = b; /* Store a bounded index, never a host pointer. */
        return RS_OK;
    }
    if (a.kind == CV_GROUND || b.kind == CV_GROUND) {
        CalcVal other = a.kind == CV_GROUND ? b : a;
        if ((!strcmp(op, "==") || !strcmp(op, "!=")) && routine_run_val_eq(other, calc_int(ROUTINE_RUN_STANCE_AIR))) {
            *out = calc_int(!strcmp(op, "!=") ? 1 : 0);
            return RS_OK;
        }
        return rr_unknown("pl_stance is stand or crouch on the ground, and the run does not tell which");
    }
    if ((!strcmp(op, "==") || !strcmp(op, "!=")) &&
        (((a.kind == CV_WORK || a.kind == CV_OPAQUE) && routine_run_val_eq(b, calc_int(0))) ||
         ((b.kind == CV_WORK || b.kind == CV_OPAQUE) && routine_run_val_eq(a, calc_int(0))))) {
        *out = calc_int(!strcmp(op, "!=") ? 1 : 0);
        return RS_OK;
    }
    if (m->preview && (!strcmp(op, "==") || !strcmp(op, "!="))) {
        if (m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_01") && fn && !strcmp(fn->name,"shl30_01_follow") &&
            a.kind == CV_WORK && b.kind == CV_WORK && a.u.work->fx && b.u.work->fx &&
            a.u.work->fx->linked && b.u.work->fx->linked &&
            !strcmp(a.u.work->fx->stem,"shl30_01") && !strcmp(b.u.work->fx->stem,"shl30_01")) {
            *out = calc_int((a.u.work == b.u.work) == !strcmp(op,"=="));
            return RS_OK;
        }
        /* shl30_03.c:197: distinguish the chain's own live work callbacks
         * from another list entry. Both values are parsed function identities. */
        if (m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl30_03") && fn &&
            !strcmp(fn->name,"shl30_03_move") && a.kind == CV_FN && b.kind == CV_FN) {
            *out = calc_int(routine_run_val_eq(a,b) == !strcmp(op,"=="));
            return RS_OK;
        }
        /* Hyper Grav: shl2c_03_fly:150 compares the hit's owner (em_w) with the fighter's target, shl2c_03_hold:203 the
         * catch pair's back link with the magnet; all are the scenario's own concrete works, so identity is the
         * answer. */
        if (m->grav && fn && (!strcmp(fn->name,"shl2c_03_fly") || !strcmp(fn->name,"shl2c_03_hold")) &&
            a.kind == CV_WORK && b.kind == CV_WORK) {
            *out = calc_int((a.u.work == b.u.work) == !strcmp(op,"=="));
            return RS_OK;
        }
        /* Only owned, concrete work identities in the combo scenario.
         * In particular, chain08_atck checks the last attack's owner. */
        if (m->preview_combo_target && a.kind == CV_WORK && b.kind == CV_WORK &&
            (a.u.work == m->fighter || a.u.work == m->preview_combo_target) &&
            (b.u.work == m->fighter || b.u.work == m->preview_combo_target)) {
            *out = calc_int((a.u.work == b.u.work) == !strcmp(op, "=="));
            return RS_OK;
        }
        if (m->preview_corner_whiff && m->data->char_id == 0x34 && fn &&
            !strcmp(fn->name,"shl34_00_link_init") && a.kind == CV_WORK && b.kind == CV_WORK &&
            a.u.work->fx && b.u.work->fx && a.u.work->fx->linked && b.u.work->fx->linked &&
            !strcmp(a.u.work->fx->stem,"shl34_00") && !strcmp(b.u.work->fx->stem,"shl34_00")) {
            *out = calc_int((a.u.work == b.u.work) == !strcmp(op,"=="));
            return RS_OK;
        }
        bool ap = a.kind == CV_TBL && a.u.tbl->kind == 'p';
        bool bp = b.kind == CV_TBL && b.u.tbl->kind == 'p';
        if (ap && bp && a.u.tbl->int_rows != b.u.tbl->int_rows &&
            (a.u.tbl->offset == (int64_t)a.u.tbl->int_rows->n || b.u.tbl->offset == (int64_t)b.u.tbl->int_rows->n))
            return rr_unknown("comparison of one-past pointers to distinct arrays");
        if ((ap && bp) || (ap && b.kind == CV_INT && b.u.i == 0) ||
            (bp && a.kind == CV_INT && a.u.i == 0)) {
            bool equal = ap && bp && routine_run_val_eq(a, b);
            *out = calc_int(equal == !strcmp(op, "=="));
            return RS_OK;
        }
    }
    if ((!strcmp(op, "+") || !strcmp(op, "-")) && routine_run_is_scratch(a) && a.kind != CV_OPAQUE && b.kind == CV_INT) {
        *out = a;
        return RS_OK;
    }
    if (m->preview && a.kind == CV_TBL &&
        (a.u.tbl->kind == 'p' || (a.u.tbl->kind == 'i' && a.u.tbl->int_rows &&
                                  a.u.tbl->int_rows->pointer_bits)) && b.kind == CV_INT &&
        (!strcmp(op, "+") || !strcmp(op, "-"))) {
        if (op[0] == '-' && b.u.i == INT64_MIN) return rr_unknown("integer pointer offset overflow");
        return rr_int_pointer(m, a, op[0] == '+' ? b.u.i : -b.u.i, 0, out);
    }
    if (rr_pl_work_step(m, op, a, b, out)) return RS_OK;
    if (rr_and_zero(op, a, b)) {
        *out = calc_int(0);
        return RS_OK;
    }
    if (a.kind != CV_INT || b.kind != CV_INT) {
        *out = calc_none();
        return RS_OK;
    }
    return bin_int_op(op, a.u.i, b.u.i, out);
}

RrStatus routine_run_compound(RrMachine *m, CalcSym op, CalcVal a, CalcVal b, CalcVal *out)
{
    if (m->preview && a.kind == CV_TBL && a.u.tbl->kind == 'p' && b.kind == CV_INT &&
        (!strcmp(op, "+") || !strcmp(op, "-"))) {
        if (op[0] == '-' && b.u.i == INT64_MIN) return rr_unknown("integer pointer offset overflow");
        return rr_int_pointer(m, a, op[0] == '+' ? b.u.i : -b.u.i, 0, out);
    }
    if (rr_pl_work_step(m, op, a, b, out)) return RS_OK;
    if (rr_and_zero(op, a, b)) {
        *out = calc_int(0);
        return RS_OK;
    }
    if (a.kind != CV_INT || b.kind != CV_INT) {
        *out = calc_none();
        return RS_OK;
    }
    return bin_int_op(op, a.u.i, b.u.i, out);
}

RrStatus routine_run_skippable(const RrExpr *rhs)
{
    VEC(const RrExpr *) stack = {0};
    RrStatus st = RS_OK;
    VEC_PUSH(&stack, rhs);
    while (stack.n) {
        const RrExpr *x = stack.v[--stack.n];
        if (x->kind == RX_ASSIGN || x->kind == RX_PRE || x->kind == RX_POST) {
            st = rr_unknown("a float write whose right side changes something");
            break;
        }
        if (x->kind == RX_CALL &&
            !(x->a->kind == RX_ID && (!strcmp(x->a->s, "DOT_X") || !strcmp(x->a->s, "DOT_Y") || !strcmp(x->a->s, "DOT_Z")))) {
            st = rr_unknown("a float write whose right side calls a routine");
            break;
        }
        if (x->a) VEC_PUSH(&stack, x->a);
        if (x->b) VEC_PUSH(&stack, x->b);
        if (x->c) VEC_PUSH(&stack, x->c);
        for (size_t i = 0; i < x->n; i++) VEC_PUSH(&stack, x->items[i]);
    }
    VEC_FREE(&stack);
    return st;
}

/* ---- calls ---- */

static RrStatus rr_byte_of(RrMachine *m, const char *name, const RrExpr *arg, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    CalcVal obj, v;
    CalcSym field_name;
    RrStatus st;
    SmapVal tv;
    bool has_t = false;
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"shl30_01") && fn && !strcmp(fn->name,"shl30_01_head_wind") &&
        !strcmp(name,"LO_BYTE") && arg->kind == RX_ID && (!strcmp(arg->s,"ang") || !strcmp(arg->s,"turn"))) {
        if ((st = routine_run_ev(m,arg,vars,fn,&v)) != RS_OK) return st;
        *out = v.kind == CV_INT ? calc_int(routine_run_wrap(v.u.i & 255,8,true)) : calc_none();
        return RS_OK;
    }
    if (arg->kind != RX_MEM) return rr_unknown("%s of a value that is not a field", name);
    if ((st = routine_run_key(m, arg, vars, fn, &obj, &field_name)) != RS_OK) return st;
    if (routine_run_is_work(obj)) {
        has_t = smap_get(rr_header_types("pl_work.h"), field_name, &tv);
    } else if (obj.kind == CV_LOCAL) {
        const char *br = strchr(field_name, '[');
        CalcSym base = br ? calc_sym_n(field_name, (size_t)(br - field_name)) : field_name;
        has_t = obj.u.local->work->ltypes && smap_get(obj.u.local->work->ltypes, base, &tv);
    } else {
        return rr_unknown("%s of a field of a pointer the run does not hold", name);
    }
    if (!has_t || routine_run_width_bits(tv.i) < 16) {
        return rr_unknown("%s of a field the run does not know as 16 bits or more: %s", name, field_name);
    }
    if ((st = routine_run_ev(m, arg, vars, fn, &v)) != RS_OK) return st;
    if (v.kind != CV_INT) {
        *out = calc_none();
        return RS_OK;
    }
    {
        int64_t byte = !strcmp(name, "HI_BYTE") ? (util_shr(v.u.i, 8) & 255) : (v.u.i & 255);
        *out = calc_int(routine_run_wrap(byte, 8, true));
    }
    return RS_OK;
}

static RrStatus eval_args(RrMachine *m, const RrExpr *const *items, size_t n, CalcMap *vars, const CFunc *fn,
                          CalcVal **args_out)
{
    CalcVal *args = n ? util_xmalloc(n * sizeof *args) : NULL;
    for (size_t i = 0; i < n; i++) {
        RrStatus st = routine_run_ev(m, items[i], vars, fn, &args[i]);
        if (st != RS_OK) {
            free(args);
            return st;
        }
    }
    *args_out = args;
    return RS_OK;
}

/* Mega Man/Roll's COLOR_STEP sequences are not merely cosmetic: several
 * transformations branch on color_move's completion. Model the actual
 * Uint8 countdown and bounded table cursor, while omitting palette pixels.
 * Store the cursor in the fighter-local map so main-path snapshots and
 * joins retain ownership/unknown semantics. No raw pointer is fabricated. */
static bool rr_preview_color_cycle(const RrMachine *m)
{
    return m->preview && (m->data->char_id == 0x1c || m->data->char_id == 0x1d) &&
           !(m->fx && m->fx_ops && m->fx_ops->in_effect(m));
}

static bool rr_color_literal(const CItem *item, int64_t *out)
{
    if (!item->text || item->n) return false;
    char *end;
    errno = 0;
    long long v = strtoll(item->text, &end, 0);
    if (errno || end == item->text) return false;
    while (isspace((unsigned char)*end)) end++;
    if (*end) return false;
    *out = (int64_t)v;
    return true;
}

static RrStatus rr_color_start(RrMachine *m, int64_t table, int64_t index)
{
    char rel[32], pattern[96];
    if (table < 0 || table > 99 || index < 0 || !m->preview_source_root)
        return rr_unknown("invalid COLOR_STEP cursor");
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)m->data->char_id);
    snprintf(pattern, sizeof pattern, "\\bstatic\\s+COLOR_STEP\\s+col_%02d\\s*\\[\\s*\\]\\s*=\\s*\\{", (int)table);
    char *path = util_path_join(m->preview_source_root, rel);
    char *raw = util_read_text(path);
    free(path);
    if (!raw) return rr_unknown("COLOR_STEP source is unavailable");
    char *src = csrc_strip_comments(raw);
    free(raw);
    PyReMatch *match = pyre_search(pyre_cached(pattern, 0), src, 0, PYRE_END);
    if (!match) { free(src); return rr_unknown("missing COLOR_STEP table"); }
    int64_t open = pyre_m_end(match, 0) - 1;
    pyre_match_free(match);
    int64_t close = csrc_match_brace(src, open);
    if (close <= open || src[close] != '}') { free(src); return rr_unknown("invalid COLOR_STEP table"); }
    char *body = util_xstrndup(src + open + 1, (size_t)(close - open - 1));
    CItem rows = csrc_brace_items(body);
    free(body); free(src);
    RrStatus st = RS_UNKNOWN;
    for (size_t steps = 0; steps < rows.n && index >= 0 && (uint64_t)index < rows.n; steps++) {
        const CItem *row = &rows.items[index];
        int64_t v[5];
        if (row->text || row->n != 5) break;
        bool valid = true;
        for (size_t i = 0; i < 5; i++) {
            if (!rr_color_literal(&row->items[i], &v[i]) ||
                (i < 4 && (v[i] < 0 || v[i] > 255)) ||
                (i == 4 && (v[i] < INT32_MIN || v[i] > INT32_MAX))) { valid = false; break; }
        }
        if (!valid) break;
        int64_t next = index + v[4];
        if (next < 0 || (uint64_t)next >= rows.n) break;
        if (v[0]) {
            CalcMap *local = m->fighter->local;
            calc_map_set(local, calc_sym("col_timer"), calc_int(v[0]));
            calc_map_set(local, calc_sym("col_last_flag"), calc_int(v[4] != 1));
            calc_map_set(local, calc_sym("__preview_color_table"), calc_int(table));
            calc_map_set(local, calc_sym("__preview_color_row"), calc_int(next));
            st = RS_OK;
            break;
        }
        index = next;
    }
    csrc_item_free(&rows);
    return st == RS_OK ? st : rr_unknown("COLOR_STEP has an unknown, out-of-range or nonterminating transition");
}

static RrStatus rr_color_move(RrMachine *m, CalcVal *out)
{
    RrLocal *local = routine_run_local_new(m->arena, m->fighter);
    CalcVal timer = routine_run_local_get(local, calc_sym("col_timer"));
    CalcVal last = routine_run_local_get(local, calc_sym("col_last_flag"));
    CalcVal table = routine_run_local_get(local, calc_sym("__preview_color_table"));
    CalcVal row = routine_run_local_get(local, calc_sym("__preview_color_row"));
    if (timer.kind != CV_INT || timer.u.i < 1 || timer.u.i > 255 ||
        last.kind != CV_INT || (last.u.i != 0 && last.u.i != 1) ||
        table.kind != CV_INT || row.kind != CV_INT)
        return rr_unknown("color_move requires a live, known COLOR_STEP cursor");
    if (timer.u.i > 1) {
        routine_run_local_set(local, calc_sym("col_timer"), calc_int(timer.u.i - 1));
        *out = calc_int(1);
        return RS_OK;
    }
    *out = calc_int(!last.u.i);
    return rr_color_start(m, table.u.i, row.u.i);
}

static RrStatus rr_call_expr(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out)
{
    const RrExpr *callee = n->a;
    CalcSym name;
    CalcVal *args = NULL;
    RrStatus st;
    if (callee->kind == RX_ID && !calc_map_get(vars, callee->s, NULL)) {
        name = callee->s;
        /* s_pl14.c:enou_stand_set is the giant's own return to its stand,
         * the boundary pl_stand_ret is for other moves; the move ends there. */
        if (m->preview_giant && !strcmp(name, "enou_stand_set") && n->n == 1 && m->cur_func &&
            !strncmp(m->cur_func, "enou_", 5))
            return RS_MOVE_END;
        if (rr_preview_color_cycle(m) && !strcmp(name, "color_start") && n->n == 2 &&
            n->items[1]->kind == RX_ID && strlen(n->items[1]->s) == 6 &&
            !strncmp(n->items[1]->s, "col_", 4) && isdigit((unsigned char)n->items[1]->s[4]) &&
            isdigit((unsigned char)n->items[1]->s[5])) {
            CalcVal owner;
            if ((st = routine_run_ev(m, n->items[0], vars, fn, &owner)) != RS_OK) return st;
            if (!routine_run_is_work(owner) || owner.u.work != m->fighter)
                return rr_unknown("COLOR_STEP owner is not the fighter");
            *out = calc_none();
            return rr_color_start(m, (n->items[1]->s[4] - '0') * 10 + n->items[1]->s[5] - '0', 0);
        }
        if (!strcmp(name, "DOT_X") || !strcmp(name, "DOT_Y") || !strcmp(name, "DOT_Z")) {
            *out = calc_none();
            return RS_OK;
        }
        if ((!strcmp(name, "HI_BYTE") || !strcmp(name, "LO_BYTE")) && n->n == 1) {
            return rr_byte_of(m, name, n->items[0], vars, fn, out);
        }
        /* The sound call is inert, but its argument consumes Rnd().
         * Evaluate it under the existing fixed-point RNG scenario. */
        if (m->preview && m->data->char_id==0x3a && m->fx && m->fx->cur_file &&
            !strcmp(m->fx->cur_file->stem,"shl3a_01") && m->cur_func &&
            !strcmp(m->cur_func,"shl3a_01_mode_lunch") && !strcmp(name,"pl_voice_req") && n->n==2) {
            CalcVal owner,voice;
            if ((st=routine_run_ev(m,n->items[0],vars,fn,&owner))!=RS_OK ||
                (st=routine_run_ev(m,n->items[1],vars,fn,&voice))!=RS_OK) return st;
            if(owner.kind!=CV_WORK || !owner.u.work->fx || !owner.u.work->fx->linked ||
               strcmp(owner.u.work->fx->stem,"shl3a_01") || voice.kind!=CV_INT || voice.u.i<22 || voice.u.i>27)
                return rr_unknown("Lunch Rush voice has unknown owner or index");
            *out=calc_none(); return RS_OK;
        }
        if (m->preview_coil && rr_coil_claims(m, name)) { /* routine_run_coil.c: the capture's engine routines */
            if ((st = eval_args(m, n->items, n->n, vars, fn, &args)) != RS_OK) return st;
            st = rr_coil_call(m, name, args, n->n, out);
            free(args);
            return st;
        }
        if (smap_get(&m->hooks->inert, name, NULL) && !smap_get(&m->hooks->calls, name, NULL) &&
            !(m->preview_dynamic_camera && !strcmp(name,"scr_excep_set")) &&
            !(m->bee && !strcmp(name,"scr_excep_set")) &&
            !((m->preview_cam_x_ok || m->preview_cam_y_ok) &&
              (!strcmp(name, "scr_excep_set") || !strcmp(name, "scr_excep_clr") ||
               !strcmp(name, "scr_excep_x_clr") || !strcmp(name, "scr_excep_y_clr") ||
               !strcmp(name, "scr_demo_set"))) &&
            !(m->preview_corner_whiff && m->preview_wall_target && !strcmp(name,"pl_dir_set") &&
              (m->data->char_id == 0x17 || m->data->char_id == 0x24 || m->data->char_id == 0x26 || m->data->char_id == 0x31))) {
            for (size_t i = 0; i < n->n; i++) {
                if ((st = routine_run_skippable(n->items[i])) != RS_OK) return st;
            }
            *out = calc_none();
            return RS_OK;
        }
        if (smap_get(&m->hooks->calls, name, NULL)) {
            if ((st = eval_args(m, n->items, n->n, vars, fn, &args)) != RS_OK) return st;
            st = routine_run_call_named(m, name, args, n->n, out);
            free(args);
            return st;
        }
        {
            PyReMatch *lm = pyre_match(rr_lw_macro_re(), name, 0, PYRE_END);
            if (lm) {
                CalcVal wv;
                pyre_match_free(lm);
                if (n->n < 1) return rr_internal("IndexError", "list index out of range");
                if ((st = routine_run_ev(m, n->items[0], vars, fn, &wv)) != RS_OK) return st;
                if (!routine_run_is_work(wv)) return rr_unknown("a local work of a pointer the run does not hold");
                *out = routine_run_val_local(routine_run_local_new(m->arena, wv.u.work));
                return RS_OK;
            }
        }
        if (!smap_get(m->funcs, name, NULL)) {
            if ((st = eval_args(m, n->items, n->n, vars, fn, &args)) != RS_OK) return st;
            st = routine_run_call_named(m, name, args, n->n, out);
            free(args);
            return st;
        }
    } else {
        CalcVal c;
        const RrExpr *target = callee->kind == RX_DEREF ? callee->a : callee;
        if ((st = routine_run_ev(m, target, vars, fn, &c)) != RS_OK) return st;
        if (c.kind != CV_FN) return rr_unknown("a call through a value the run does not hold");
        name = c.u.fn;
    }
    if ((st = eval_args(m, n->items, n->n, vars, fn, &args)) != RS_OK) return st;
    st = routine_run_call_named(m, name, args, n->n, out);
    free(args);
    return st;
}

static bool sym_list_has(const CalcSym *seen, size_t nseen, CalcSym name)
{
    for (size_t i = 0; i < nseen; i++)
        if (seen[i] == name) return true;
    return false;
}

static bool rr_pure_inert(RrMachine *m, CalcSym name, const CalcSym *seen, size_t nseen)
{
    SmapVal sv;
    const CFunc *fn;
    bool ok;
    if (smap_get(&m->inert_memo, name, &sv)) return sv.i != 0;
    if (sym_list_has(seen, nseen, name)) return false;
    fn = smap_get(m->funcs, name, &sv) ? sv.p : NULL;
    ok = fn != NULL;
    if (ok) {
        char *text = csrc_func_text(fn);
        const char *brace = strchr(text, '{');
        const char *body = brace ? brace : text;
        PyReMatch *am = pyre_search(rr_assign_re(), body, 0, PYRE_END);
        PyReMatch *sm = am ? NULL : pyre_search(rr_step_re(), body, 0, PYRE_END);
        ok = !am && !sm && !strstr(body, "return");
        pyre_match_free(am);
        pyre_match_free(sm);
        if (ok) {
            PyReFindall calls = pyre_findall(rr_ident_call_re(), body, 0, PYRE_END);
            CalcSym *next_seen = util_xmalloc((nseen + 1) * sizeof *next_seen);
            if (nseen) memcpy(next_seen, seen, nseen * sizeof *next_seen);
            next_seen[nseen] = name;
            for (size_t i = 0; i < calls.n; i++) {
                const char *callee = calls.v[i];
                if (rr_is_keyword(callee) || smap_get(&m->hooks->inert, callee, NULL)) continue;
                if (smap_get(m->funcs, callee, NULL) && rr_pure_inert(m, calc_sym(callee), next_seen, nseen + 1)) continue;
                ok = false;
                break;
            }
            free(next_seen);
            pyre_findall_free(&calls);
        }
        free(text);
    }
    smap_set(&m->inert_memo, name, smap_val_i(ok ? 1 : 0));
    return ok;
}

/* pls0c_02_key_next: the two-entry swing key pointer list followed by
 * its NULL sentinel. Represent the pointer overlay with a bounded cursor;
 * execute the source arithmetic on the actual linked work records. */
static RrStatus rr_web_key_next(RrMachine *m,RrWork *ew,CalcVal *out)
{
    const RrxFile *f=routine_run_effects_file("pls0c_04");
    SmapVal sv;
    CalcVal cursor=routine_run_work_get(ew,calc_sym("$web_key_cursor"));
    CalcVal count=routine_run_work_get(ew,calc_sym("timer1"));
    if (!f || !smap_get(&f->int_tables,"pls0c_04_key",&sv) ||
        cursor.kind!=CV_INT || cursor.u.i<0 || cursor.u.i>2 ||
        count.kind!=CV_INT || count.u.i<1 || count.u.i>12)
        return rr_unknown("invalid swing key cursor or chain");
    const CItem *table=sv.p;
    if (table->n!=8 || table->pointer_bits!=16 || table->pointer_unsigned)
        return rr_unknown("unreviewed swing key table layout");
    int row=cursor.u.i==0?0:1;
    int k[4];
    for (int i=0;i<4;i++) {
        const char *s=table->items[row*4+i].text;
        char *end;
        if (!s) return rr_unknown("non-scalar swing key");
        long v=strtol(s,&end,0);
        if (*end || v<INT16_MIN || v>INT16_MAX) return rr_unknown("nonconstant swing key");
        k[i]=(int)v;
    }
    if (k[2]<=0) return rr_unknown("zero swing key duration");
    CalcVal ax=rrf_fget(m,ew,"acc.x");
    if (ax.kind!=CV_F32) return rr_unknown("unknown swing key starting angle");
    float z=((float)k[0]-ax.u.f)*(float)k[1];
    if (z<0.0f) z+=256.0f;
    z*= (float)k[1];
    z/=12.0f;
    RrStatus st;
    if ((st=routine_run_work_set(m,ew,calc_sym("$web_key_cursor"),calc_int(row+1)))!=RS_OK ||
        (st=rrf_fset(m,ew,"acc.x",calc_f32((float)k[0])))!=RS_OK ||
        (st=rrf_fset(m,ew,"acc.y",calc_f32(0.0f)))!=RS_OK ||
        (st=rrf_fset(m,ew,"acc.z",calc_f32(z)))!=RS_OK ||
        (st=routine_run_work_set(m,ew,calc_sym("timer0"),calc_int(k[2])))!=RS_OK) return st;
    /* key++ occurs after multiplying by the direction; timer is key[2]. */
    for (int i=1;i<count.u.i;i++) {
        RrWork *w=ew->fx->behind;
        if (!w || !w->fx || !w->fx->linked || strcmp(w->fx->stem,"pls0c_04"))
            return rr_unknown("broken swing key chain");
        CalcVal ay=rrf_fget(m,ew,"acc.y"), sy=rrf_fget(m,w,"spd.y");
        if (ay.kind!=CV_F32 || sy.kind!=CV_F32) return rr_unknown("unknown swing link speed");
        float y=ay.u.f+sy.u.f;
        if (y<0.0f) y+=256.0f;
        if (y>=256.0f) y-=256.0f;
        if ((st=rrf_fset(m,w,"acc.y",calc_f32(y)))!=RS_OK ||
            (st=rrf_fset(m,w,"acc.z",calc_f32(z)))!=RS_OK ||
            (st=routine_run_work_set(m,w,calc_sym("timer0"),calc_int(k[2])))!=RS_OK ||
            (st=rrf_fset(m,w,"spd.z",calc_f32(z/(float)k[2])))!=RS_OK) return st;
        ew=w;
    }
    *out=calc_int(cursor.u.i!=2);
    return RS_OK;
}

/* Captain America's shield frames: pl_w->ef_pos_tbl is block 4 of his PL0B_DAT.BIN (src/tex_load.c:121,
 * src/am_load.c:676), an array of SHL0B_00_FRAME of 16 bytes (include/pl0b_def.h:64-70: x, y Sint16, sub_prio,
 * part_flag, anm[2] Uint8, part[2][4] Sint8), indexed by the fighter's cg_rival (src/shl0b_00.c:1055-1073). Read once
 * per repo root and thread; NULL when the file or the block cannot be read. */
static const uint8_t *shield_frames(size_t *count)
{
    static _Thread_local uint8_t *tbl; /* per thread, as move_preview_coil_request (move_preview.h) */
    static _Thread_local size_t len;
    static _Thread_local char *root_of;
    const char *root = calc_root();
    if (!root_of || strcmp(root_of, root)) {
        PlDatArchive a = {0};
        char *disc = frame_data_default_disc_dir(root), *path = frame_data_pl_dat_path(0x0b, disc), msg[256];
        free(tbl);
        tbl = NULL;
        len = 0;
        free(root_of);
        root_of = util_xstrdup(root);
        if (pl_dat_open(&a, path, msg, sizeof msg)) {
            if (a.parts[4].len >= 16) {
                len = a.parts[4].len;
                tbl = util_xmalloc(len);
                memcpy(tbl, a.parts[4].ptr, len);
            }
            pl_dat_close(&a);
        }
        free(path);
        free(disc);
    }
    *count = len / 16;
    return tbl;
}

/* An integer field of w that the run holds (neither it nor its array poisoned). */
static RrStatus shield_int(RrMachine *m, RrWork *w, const char *name, bool *ok, int64_t *out)
{
    CalcSym s = calc_sym(name);
    const char *br = strchr(name, '[');
    CalcVal v = calc_none();
    RrStatus st = routine_run_read(m, routine_run_val_work(w), s, &v);
    if (st != RS_OK) return st;
    if (v.kind != CV_INT || calc_set_has(w->poisoned, s) ||
        (br && calc_set_has(w->poisoned, calc_sym_n(name, (size_t)(br - name)))))
        *ok = false;
    else *out = v.u.i;
    return RS_OK;
}

/* nlCos / nlSin of a Sint32 angle, as the float stage answers them (routine_run_float_eval.c, rrf_preview_nlsin). */
static float shield_trig(int64_t rot, bool cosine)
{
    uint16_t ang = (uint16_t)rot;
    if (cosine) {
        int x = ang;
        if (x > 0x8000) x = 0x10000 - x;
        ang = (uint16_t)(0x4000 - x);
    }
    return rrf_preview_nlsin(ang);
}

/* The offset turned about the fighter's centre, as src/shl0b_00.c:1084-1087 and src/shl0b_01.c:181-184 do: x is
 * DOT_X( ox ) and y is -oy * 2.142857f, each kept in a Sint16, and dx, dy are Sint16 too; each float step is rounded
 * to single precision as the SH-4 does. */
static void shield_turn(int16_t ox, int16_t oy, int64_t rot, int64_t rox, int64_t roy, int16_t *dx, int16_t *dy)
{
    volatile float fx = (float)ox * 1.6666666f, fy = (float)-oy * 2.142857f;
    int16_t x = (int16_t)fx, y = (int16_t)fy;
    volatile float c = shield_trig(rot, true), s = shield_trig(rot, false);
    volatile float a = (float)(x + (int16_t)rox) * c, b = (float)(y + (int16_t)roy * 2) * s, r = a + b;
    r = r - (float)(int16_t)rox;
    *dx = (int16_t)r;
    a = (float)(-x - (int16_t)rox) * s;
    b = (float)(y + (int16_t)roy * 2) * c;
    r = a + b;
    r = r - (float)((int16_t)roy * 2);
    *dy = (int16_t)r;
}

/* The part of the fighter the shield and its parts are drawn from: pos, disp_dir, rot[2], rot_ofs_x, rot_ofs_y.
 * The last three, where the run has not given them a value (absent, not poisoned), are his round-start 0 under the
 * preview's premises (no hit lands): pl_work_clear zeroes his work (src/pl_sub.c:129,148) and pl_work_set his rot
 * (:298); pl_act_set zeroes rot[2] again at each action (src/pl_act.c:1304), Captain America's own code never writes
 * them (src/s_pl0b.c), and the other writes to a fighter's are his being caught or hit (src/pl_dm.c:25-31,68,105,
 * src/pl_main.c:2264 and the rot[2] = 0 of the damage paths) or another fighter's own code (src/s_pl03.c:2002-2014,
 * src/s_pl14.c:1811-1812, src/s_pl32.c:2279). False if he were hit or caught before the shield is drawn. */
typedef struct ShieldPl { float x, y; int64_t dir, rot, rox, roy; } ShieldPl;
static RrStatus shield_int0(RrMachine *m, RrWork *w, const char *name, bool *ok, int64_t *out)
{
    CalcVal v;
    if (!calc_map_get(w->fields, calc_sym(name), &v) && !calc_set_has(w->poisoned, calc_sym(name)) &&
        !(strchr(name, '[') && calc_set_has(w->poisoned, calc_sym_n(name, (size_t)(strchr(name, '[') - name))))) {
        *out = 0;
        return RS_OK;
    }
    return shield_int(m, w, name, ok, out);
}
static RrStatus shield_pl(RrMachine *m, RrWork *pl, bool *ok, ShieldPl *p)
{
    CalcVal x = rrf_fget(m, pl, "pos.x"), y = rrf_fget(m, pl, "pos.y");
    RrStatus st;
    if (x.kind != CV_F32 || y.kind != CV_F32) *ok = false;
    p->x = x.u.f;
    p->y = y.u.f;
    if ((st = shield_int(m, pl, "disp_dir", ok, &p->dir)) != RS_OK || (st = shield_int0(m, pl, "rot[2]", ok, &p->rot)) != RS_OK ||
        (st = shield_int0(m, pl, "rot_ofs_x", ok, &p->rox)) != RS_OK ||
        (st = shield_int0(m, pl, "rot_ofs_y", ok, &p->roy)) != RS_OK) return st;
    return RS_OK;
}

static RrStatus shield_place(RrMachine *m, RrWork *w, const ShieldPl *p, int16_t dx, int16_t dy)
{
    RrStatus st;
    if ((st = rrf_fset(m, w, "pos.x", calc_f32(p->x + (float)dx))) != RS_OK ||
        (st = rrf_fset(m, w, "pos.y", calc_f32(p->y + (float)dy))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("disp_dir"), calc_int(p->dir))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("rot[2]"), calc_int(p->rot))) != RS_OK) return st;
    return RS_OK;
}

static RrStatus shield_anim(RrMachine *m, RrWork *w, int grp, int no, int frame)
{
    CalcVal a[4] = {routine_run_val_work(w), calc_int(grp), calc_int(no), calc_int(frame)}, out;
    RrStatus st;
    if ((st = routine_run_work_set(m, w, calc_sym("char_no.b.grp"), calc_int(grp))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("char_no.b.no"), calc_int(no))) != RS_OK ||
        (st = routine_run_work_set(m, w, calc_sym("char_no.w"), calc_int((grp & 255) << 8 | (no & 255)))) != RS_OK)
        return st;
    return routine_run_call_named(m, calc_sym("pl_char_set2"), a, 4, &out);
}

/* shl0b_00_frame_set (src/shl0b_00.c:1052-1090) with the frame table held: the shield on the fighter, at the offset of
 * his frame cg_rival, with that frame's animation and sub_prio, then its screen check (shl0b_00_disp_ck, :1043-1048,
 * run as the game's code). The frame it points at (lw->frame, read by the parts, src/shl0b_01.c:160,201) is kept as
 * its index in the own work's "frame#tbl", a name no C member has. *done false (nothing written) when the table, the
 * fighter's place or the shield's lw->no is not held. */
static RrStatus shield_frame_set(RrMachine *m, RrWork *ew, RrWork *pl, const CalcVal *args, bool *done)
{
    size_t cnt;
    const uint8_t *tbl = shield_frames(&cnt), *fr;
    bool ok = true;
    ShieldPl p;
    int64_t rival = 0;
    RrStatus st;
    CalcVal lwno, out;
    RrLocal *l;
    *done = false;
    if (!tbl || !ew->fx || !ew->fx->own) return RS_OK;
    l = routine_run_local_new(m->arena, ew->fx->own);
    lwno = routine_run_local_get(l, calc_sym("no"));
    if ((st = shield_pl(m, pl, &ok, &p)) != RS_OK || (st = shield_int(m, pl, "cg_rival", &ok, &rival)) != RS_OK) return st;
    if (!ok || lwno.kind != CV_INT) return RS_OK;
    *done = true;
    int16_t no = (int16_t)rival;
    if ((st = shield_place(m, ew, &p, 0, 0)) != RS_OK) return st;
    if (!no) {
        routine_run_local_set(l, calc_sym("no"), calc_int(0xffff));
        return routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(0));
    }
    if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK) return st;
    if ((int)(uint16_t)lwno.u.i != (int)no) {
        if (no < 0 || (size_t)no >= cnt) return rr_unknown("shield frame %d outside ef_pos_tbl (%u frames)", no, (unsigned)cnt);
        fr = tbl + 16 * (size_t)no;
        routine_run_local_set(l, calc_sym("no"), calc_int((uint16_t)no));
        routine_run_local_set(l, calc_sym("frame#tbl"), calc_int(no));
        routine_run_local_set(l, calc_sym("x"), calc_int((int16_t)(fr[0] | fr[1] << 8)));
        routine_run_local_set(l, calc_sym("y"), calc_int((int16_t)(fr[2] | fr[3] << 8)));
        routine_run_local_set(l, calc_sym("sub_prio"), calc_int(fr[4]));
        if ((st = shield_anim(m, ew, 26, fr[6], fr[7])) != RS_OK) return st;
    }
    CalcVal lx = routine_run_local_get(l, calc_sym("x")), ly = routine_run_local_get(l, calc_sym("y"));
    CalcVal lp = routine_run_local_get(l, calc_sym("sub_prio"));
    if (lx.kind != CV_INT || ly.kind != CV_INT || lp.kind != CV_INT) return rr_unknown("shield frame offset not held");
    if ((st = routine_run_work_set(m, ew, calc_sym("sub_prio"), calc_int((int8_t)lp.u.i))) != RS_OK) return st;
    int16_t ox = (int16_t)lx.u.i, dx, dy;
    if (p.dir) ox = (int16_t)-ox;
    shield_turn(ox, (int16_t)ly.u.i, p.rot, p.rox, p.roy, &dx, &dy);
    if ((st = shield_place(m, ew, &p, dx, dy)) != RS_OK) return st;
    return routine_run_call_named(m, calc_sym("shl0b_00_disp_ck"), args, 2, &out);
}

/* shl0b_01_rot_move and shl0b_01_norm_move (src/shl0b_01.c:158-230): a part drawn on the fighter from the shield's
 * frame (rot) or the shield's animation frame (norm), then its screen check (shl0b_01_disp_ck, :146-150, run as the
 * game's code). dbg_flag_ck( 0, 9 ) is 0 (the rule below in routine_run_call_named). norm_move takes fr->part[0]
 * into a variable it never reads, so it needs no frame. *done false (nothing written) when what it reads is not
 * held. */
static RrStatus shield_part_move(RrMachine *m, RrWork *ew, RrWork *sw, RrWork *mw, bool rot, const CalcVal *args,
                                 bool *done)
{
    size_t cnt;
    const uint8_t *tbl = shield_frames(&cnt), *fr = NULL;
    bool ok = true;
    ShieldPl p;
    int64_t sub = 0, rival = 0;
    RrStatus st;
    CalcVal out;
    *done = false;
    if ((st = shield_int(m, ew, "sub_type", &ok, &sub)) != RS_OK ||
        (st = shield_int(m, rot ? mw : sw, "cg_rival", &ok, &rival)) != RS_OK || (st = shield_pl(m, mw, &ok, &p)) != RS_OK)
        return st;
    if (rot && rival) {
        CalcVal fi = sw->fx && sw->fx->own ? routine_run_local_get(routine_run_local_new(m->arena, sw->fx->own),
                                                                   calc_sym("frame#tbl")) : calc_none();
        if (!tbl || fi.kind != CV_INT || fi.u.i < 0 || (size_t)fi.u.i >= cnt) ok = false;
        else fr = tbl + 16 * (size_t)fi.u.i;
    }
    if (!ok) return RS_OK;
    *done = true;
    if (rot ? (!rival || !fr[5]) : (sub || !rival)) /* rot: fr is read only once cg_rival is nonzero (:163) */ return routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(0));
    if (rot) {
        const int8_t *part = (const int8_t *)fr + 8 + (sub ? 4 : 0);
        int16_t ox = (int16_t)((int16_t)(fr[0] | fr[1] << 8) + part[0]), oy = (int16_t)(part[1] + (int16_t)(fr[2] | fr[3] << 8));
        int16_t dx, dy;
        if ((st = routine_run_work_set(m, ew, calc_sym("sub_prio"), calc_int(part[2]))) != RS_OK) return st;
        if (p.dir) ox = (int16_t)(~ox + 1);
        shield_turn(ox, oy, p.rot, p.rox, p.roy, &dx, &dy);
        if ((st = shield_place(m, ew, &p, dx, dy)) != RS_OK) return st;
        if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK ||
            (st = shield_anim(m, ew, 28, 0, part[3])) != RS_OK) return st;
    } else {
        if ((st = shield_place(m, ew, &p, 0, 0)) != RS_OK) return st;
        if ((st = routine_run_work_set(m, ew, calc_sym("disp_flag"), calc_int(1))) != RS_OK ||
            (st = shield_anim(m, ew, 28, 1, (uint16_t)rival)) != RS_OK) return st;
    }
    return routine_run_call_named(m, calc_sym("shl0b_01_disp_ck"), args, 2, &out);
}

/* routine_run_call_named: a chain of 72 top-level branches. The first branch that matches answers, and the end is
 * rr_unknown( "a call the run does not model" ); so the ORDER IS BEHAVIOUR: a branch moved before or after another that
 * matches the same call changes which one answers. This table is the order, one row per branch (the line is the branch's
 * `if` in this file when the table was written; a commit that moves a branch to another file puts the file's name there).
 *   names:   what the branch matches by name (a nested name is one the branch's body tells apart); [H] the name is also
 *            installed in m->hooks->calls (branch 36 answers it, so only a branch before 36 sees it); [I] it is also in
 *            routine_run_core_inert (routine_run_hooks.c; branch 37 answers it, only a branch before 37 sees it).
 *   falls:   F the branch can match, act or not, and fall through to the next branch (or to rr_unknown); - it answers
 *            (returns) once its condition holds. The condition is the whole `if`, so a `-` row can still be passed over
 *            when its condition fails.
 *   FIXED:   a point the order of the chain turns on: the two scenario hooks (1, 2), the two hook lookups (36, 37), the
 *            routine's own functions (70), the effect stage (71) and the spawn block (72). A run of the carve ends at each.
 *   A name matched by more than one branch, or by a hook or the inert table, keeps its order: scr_excep_set (3, 5, I),
 *   scr_excep_clr (4, 5, 46), scr_excep_x_clr (5, 45), dir_move (6, 34, 35, H), ef_char_set and ef_char_move (8, 10 to 13),
 *   ef_char_set2 (9, 13), combo_reset (14, 15), nlRand (21, 22), pl_dir_set (24, I), act_st_set (53, 54). The branches of
 *   one character are not together: 0x0b 20 and 27 to 30, 0x36 11, 34 and 40, 0x28 35 and 45, 0x17 12 and 24.
 *
 *  no  where    names                                 conditions                                                         falls
 *   1  machine  (any: rr_grav_call)                   m->grav                                                             F FIXED
 *   2  machine  (any: rr_bee_call)                    m->bee                                                              F FIXED
 *   3  L3842    scr_excep_set[I]                      preview_dynamic_camera; reviewed modes else unknown                 -
 *   4  L3851    scr_excep_clr                         preview_dynamic_camera, n 0                                         -
 *   5  L3856    scr_excep_set[I], scr_excep_clr,      the camera observer: no dynamic camera, no bee, no coil, a camera   F
 *               scr_excep_x_clr, scr_excep_y_clr,     x or y still ok; acts on the camera modes, any other name falls
 *               scr_demo_set                          through
 *   6  L3911    dir_move[H]                           bee, cur_func killerbee_dive, n 2                                   -
 *   7  L3916    heal_hit_ck, vital_add_dmg,           preview_heal_partner, cur_func heal_hit; other names fall through   F
 *               puff_ef_set
 *   8  L3987    ef_char_set, ef_char_move             preview_heal_partner, effect stem pls11_00                          -
 *   9  L4021    ef_char_set2                          preview, n 4, effect stem shl30_03, shl30_01 or (coil) pls30_00     -
 *  10  L4047    ef_char_set, ef_char_move             preview, char 0x30, stem pls30_00, cur_func pls30_00_ground         -
 *  11  L4080    ef_char_set, ef_char_move             preview, char 0x36, entry sp_soul, an effect                        -
 *  12  L4117    ef_char_set, ef_char_move             preview, char 0x17, entry sp_timeflip                               -
 *  13  L4154    ef_char_set, ef_char_set2,            preview, any live effect (after the particular ones above)          -
 *               ef_char_move
 *  14  L4198    combo_reset                           corner_whiff, fresh_main, char 0x3a, sp_king                        -
 *  15  L4219    combo_reset                           preview, not assist, char 0x14, sp_enou, cur_func enou_*            -
 *  16  L4238    smash_homing                          corner_whiff, char 0x2d, pl2d_sp_atck, smash_fly                    -
 *  17  L4274    scr_in_ck                             preview, n 1, a work with an effect, the effect stage is in effect  -
 *  18  L4277    pls0c_02_key_next, pls0c_02_spin      preview, char 0x0c, stem pls0c_04; the file missing falls through   F
 *  19  L4289    pls1c_05_box_ck                       preview, an effect file, n 2, stem pls1c_05                         -
 *  20  L4293    shl0b_00_hit_ck                       corner_whiff, char 0x0b, n 2, stem shl0b_00                         -
 *  21  L4351    nlRand, nlRandom                      preview, an effect file, n 0                                        -
 *  22  L4357    nlRand, pls08_01_set                  preview, char 0x08, cur_func thrust_dash; other calls fall through  F
 *  23  L4374    burst_set                             preview, n 4, a work                                                -
 *  24  L4378    pl_dir_set[I]                         corner_whiff, wall_target, char 0x17, 0x24, 0x26 or 0x31            -
 *  25  L4401    shl1b_00_kikoushou_far_ck             preview, char 0x1b, sp_kikoushou, in effect, no throw or combo      -
 *  26  L4412    color_move                            the colour cycle, n 1, the fighter                                  -
 *  27  L4417    shl0b_00_frame_set                    preview, char 0x0b, n 2, stem shl0b_00, type 0, sp_slash (or assist) -  (shield)
 *  28  L4454    shl0b_01_rot_move, shl0b_01_norm_move preview, char 0x0b, n 2, stems shl0b_01 and shl0b_00; not done falls  F  (shield)
 *  29  L4476    shl0b_01_move                         preview, char 0x0b, n 2, the shield's disp_flag not held; else falls F  (shield)
 *  30  L4502    shield_req                            preview, char 0x0b, n 3, a local of the fighter; no file falls      F  (shield)
 *  31  L4515    BODY_SIZE_SET                         preview, an effect file, n 2                                        -
 *  32  L4529    pl_shadow_set                         preview, an effect file, n 1                                        -
 *  33  L4534    color_set                             the colour cycle, n 2, the fighter, a palette below 12 (6 for 0x1c) -
 *  34  L4543    dir_move[H]                           preview, char 0x36, sp_soul, pls36_03_move, n 2                     -
 *  35  L4548    dir_move[H]                           preview, corner_whiff, char 0x28, sp_strike, strike_fall, n 2       -
 *  36  L4552    (every name in m->hooks->calls)       smap_get( hooks->calls )                                            - FIXED
 *  37  L4557    (every name in m->hooks->inert)       smap_get( hooks->inert )                                            - FIXED
 *  38  L4564    dm_ef2_set, pl_land_ef_set            preview                                                             -
 *  39  L4570    dust_ofs_set                          preview, n 4, the fighter                                           -
 *  40  L4577    dm00_0a_set                           preview, char 0x36, n 1, the fighter                                -
 *  41  L4585    pl03_mirror_main                      preview, char 0x03, n 1, the fighter                                -
 *  42  L4593    parts_set                             combo_target, or fresh_main with char 0x12; n 1, the fighter        -
 *  43  L4604    flash_ck                              fresh_main, char 0x2f, n 1, the fighter                             -
 *  44  L4610    dm00_00_set                           wall_action 5, or corner_whiff with char 0x05; n 1                  -
 *  45  L4623    scr_excep_x_clr                       preview, corner_whiff, char 0x28, sp_strike or sp_escape, n 0       -
 *  46  L4632    Timer_Gauge_Set (n 3), scr_excep_clr  preview                                                             -
 *               (n 0)
 *  47  L4639    atck_plus_set                         preview, n 3, the fighter                                           -
 *  48  L4659    pl_hyper_flash (n 3), pl_hyper_flash3 preview, the fighter                                                -
 *               (n 2)
 *  49  L4671    dbg_flag_ck                           preview, n 2                                                        -
 *  50  L4680    host_env_on                           preview, an effect file, n 1                                        -
 *  51  L4686    Rnd                                   preview, n 0                                                        -
 *  52  L4692    abs                                   preview, n 1                                                        -
 *  53  L4701    act_st_set                            assist_init, n 2, the fighter, value 21                             -
 *  54  L4715    act_st_set                            preview, char 0x1a, cur_func act_set, n 2, value 0                  -
 *  55  L4725    com_nml_ck                            throw_command, tick 1, cur_func catch_com_ck, n 3                   -
 *  56  L4750    pl_catch_set                          throw_command, tick 1, cur_func catch_com_ck, n 2                   -
 *  57  L4759    pls09_05_set                          throw_air, char 0x09, n 1, the fighter                              -
 *  58  L4768    hold_renda_set, catch_renda_set,      the crouch or command throw of char 0x01 or 0x25, no presses;       F
 *               hold_renda_ck, catch_renda_ck         any other call falls through
 *  59  L4794    catch_em_pos_set1                     throw_air, char 0x11, n 2, the throw target                         -
 *  60  L4801    catch_damage                          throw_target, n 1, the fighter                                      -
 *  61  L4806    nage_hit_set, catch_gauge_add,        throw_target                                                        -
 *               catch_se_req
 *  62  L4814    land_dust_set                         throw_air, throw_target, char 0x1e or 0x05, n 2                     -
 *  63  L4823    hitmark_set, hit_se_req               throw_target, command 0xc3 or an air throw of 0x28, 0x15, 0x25      -
 *  64  L4834    jump_k_dust                           throw_air, char 0x27, n 1                                           -
 *  65  L4842    hit_mark_set, hit_mark_set1,          throw_target, n >= 2, the fighter, a scratch                        -
 *               catch_hit_mark_set
 *  66  L4851    pls37_00_set                          throw_air, char 0x37, n 3, values 15 and 0                          -
 *  67  L4863    pls16_03_set                          throw_target, char 0x16, n 2                                        -
 *  68  L4873    pl_catch_ck, pl_catch_ck2             preview, n 1, the fighter                                           -
 *  69  L4885    armor_set                             preview, n 4, the fighter                                           -
 *  70  L4914    (every routine of m->funcs)           smap_get( m->funcs )                                                - FIXED
 *  71  L4921    (what m->fx_ops->lw_local takes)      m->fx and m->fx_ops; not taken falls through                        F FIXED
 *  72  L4926    (the spawn block: the names of        rr_spawn_re, Shl38_set, shl35_03_start (char 0x35), shl2f_02_start  - FIXED
 *               rr_spawn_re, Shl38_set,               (0x2f), dm00_01_set, dm00_05_set, dm00_09_set, dm00_06_set (coil);
 *               shl35_03_start, shl2f_02_start,       the rest reaches rr_unknown
 *               dm00_01/05/06/09_set)
 *
 * The runs are the entries of rr_call_runs (below, before routine_run_call_named), in the order of the table; the
 * `where` column says which entry holds a branch ("machine": a static function below, else routine_run_calls_<where>.c).
 * A run answers by setting *handled and returning its status; a call it does not take leaves *handled false and returns
 * RS_OK, so the next entry is tried; the driver ends in rr_unknown. rr_call_chain holds the branches not yet carved out
 * of this function: it is the last entry of the table.
 */
static RrStatus rr_call_chain(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *answered)
{
    SmapVal sv;
    PyReMatch *sm;
    *answered = true;
    if (m->preview_dynamic_camera && !strcmp(name,"scr_excep_set")) {
        if(n!=3 || args[0].kind!=CV_WORK || args[0].u.work!=m->fighter ||
            args[1].kind!=CV_INT || args[2].kind!=CV_INT ||
            (args[1].u.i!=0 && args[1].u.i!=1 && args[1].u.i!=7) ||
            (args[2].u.i!=0 && args[2].u.i!=3 && args[2].u.i!=4 && args[2].u.i!=7))
            return rr_unknown("unreviewed camera exception mode");
        m->preview_camera_y_mode=(unsigned)args[2].u.i;
        *out=calc_none(); return RS_OK;
    }
    if (m->preview_dynamic_camera && !strcmp(name,"scr_excep_clr") && n==0) {
        m->preview_camera_y_mode=0;
        *out=calc_none(); return RS_OK;
    }
    /* Observe camera mode changes in an ordinary preview without failing the move (src/scr.c:620,1271-1363). */
    if (!m->preview_dynamic_camera && !m->bee && !m->preview_coil && (m->preview_cam_x_ok || m->preview_cam_y_ok)) {
        if (!strcmp(name, "scr_excep_set")) {
            if (n == 3 &&((args[0].kind == CV_INT && args[0].u.i == 0) ||
                           (args[0].kind == CV_WORK && args[0].u.work == m->fighter))) {
                bool ignore = args[0].kind == CV_WORK && m->preview_assist; /* src/scr.c:1353: team_no != 0 */
                if (!ignore) {
                    if (args[1].kind != CV_INT) m->preview_cam_x_ok = false;
                    else if (args[1].u.i != 13) {
                        m->preview_cam_x_mode = (unsigned)args[1].u.i;
                        if (args[1].u.i != 0 && args[1].u.i != 1 && args[1].u.i != 2) m->preview_cam_x_ok = false;
                    }
                    if (args[2].kind != CV_INT) m->preview_cam_y_ok = false;
                    else if (args[2].u.i != 13) {
                        m->preview_cam_y_mode = (unsigned)args[2].u.i;
                        /* Y modes 3 and 4 follow side 0's or side 1's point (src/scr.c:281, 970-1006 scr_y_pl1 and
                         * scr_y_pl2; scr_pl1w = team_w[0][0], src/scr.c:637-638): the fighter itself when the mode
                         * is 3 + its pl_no and it is the point, as scr_y_normal follows it (rrx_preview_cam_step). */
                        CalcVal pn = routine_run_work_get(m->fighter, calc_sym("pl_no"));
                        bool own = (args[2].u.i == 3 || args[2].u.i == 4) && !m->preview_assist &&
                                   pn.kind == CV_INT && !calc_set_has(m->fighter->poisoned, calc_sym("pl_no")) &&
                                   pn.u.i == args[2].u.i - 3;
                        if (args[2].u.i != 0 && args[2].u.i != 1 && args[2].u.i != 2 && args[2].u.i != 7 && !own)
                            m->preview_cam_y_ok = false;
                    }
                }
            } else {
                m->preview_cam_x_ok = false;
                m->preview_cam_y_ok = false;
            }
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_clr") && n == 0) {
            m->preview_cam_x_mode = 0;
            m->preview_cam_y_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_x_clr") && n == 0) {
            if (m->preview_cam_x_mode != 2) m->preview_cam_x_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_y_clr") && n == 0) {
            if (m->preview_cam_y_mode != 2) m->preview_cam_y_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_demo_set")) {
            m->preview_cam_x_ok = false;
            m->preview_cam_y_ok = false;
            *out = calc_none();
            return RS_OK;
        }
    }
    if(m->bee && m->cur_func &&
       !strcmp(m->cur_func,"killerbee_dive") && !strcmp(name,"dir_move") && n==2) {
        *out=calc_none();
        return rrf_preview_dir_move(m,args[0],args[1]);
    }
    if (m->preview_heal_partner && m->cur_func && !strcmp(m->cur_func,"heal_hit")) {
        RrWork *partner=m->preview_heal_partner;
        if (!strcmp(name,"heal_hit_ck")) {
            if (n!=1 || args[0].kind!=CV_WORK || args[0].u.work!=m->fighter)
                return rr_unknown("Heal overlap requires the assisting fighter");
            const FdPlDatCharData *d=m->data,*p=m->preview_heal_data;
            RrWork *f=m->fighter;
            if (!p || f->cur<0 || (uint64_t)f->cur>=d->rows.n ||
                partner->cur<0 || (uint64_t)partner->cur>=p->rows.n)
                return rr_unknown("Heal overlap requires valid animation rows");
            int64_t fb=d->rows.v[f->cur].box,pb=p->rows.v[partner->cur].box;
            if (fb<0 || (uint64_t)fb>=d->frame_boxes.n || pb<0 || (uint64_t)pb>=p->frame_boxes.n)
                return rr_unknown("Heal overlap requires valid frame boxes");
            int64_t ai=d->frame_boxes.v[fb].atck_box2&255;
            const FrameBox *body=&p->frame_boxes.v[pb];
            int64_t ids[]={body->body_box0,body->body_box1,body->body_box2,body->body_box3};
            if ((uint64_t)ai>=d->hit_boxes.n) return rr_unknown("Heal reach box out of bounds");
            CalcVal fx=rrf_fget(m,f,"pos.x"),fy=rrf_fget(m,f,"pos.y"),
                    px=rrf_fget(m,partner,"pos.x"),py=rrf_fget(m,partner,"pos.y");
            CalcVal fd=routine_run_work_get(f,calc_sym("disp_dir")),
                    pd=routine_run_work_get(partner,calc_sym("disp_dir"));
            if (fx.kind!=CV_F32 || fy.kind!=CV_F32 || px.kind!=CV_F32 || py.kind!=CV_F32 ||
                fd.kind!=CV_INT || pd.kind!=CV_INT || fd.u.i<0 || fd.u.i>1 || pd.u.i<0 || pd.u.i>1 ||
                !routine_run_val_eq(rrf_fget(m,f,"scale.x"),calc_f32(1.0f)) ||
                !routine_run_val_eq(rrf_fget(m,f,"scale.y"),calc_f32(1.0f)))
                return rr_unknown("Heal reach requires known unit-scale geometry");
            /* hit.c:358-382, atck_box2 low byte vs body0..3,
             * with body3 checked only when nonzero (heal_hit_ck). */
            const HitBox *a=&d->hit_boxes.v[ai];
            bool hit=false;
            for(size_t i=0;i<4;i++) {
                if(i==3 && !ids[i]) continue;
                if(ids[i]<0 || (uint64_t)ids[i]>=p->hit_boxes.n)
                    return rr_unknown("Heal teammate body box out of bounds");
                const HitBox *b=&p->hit_boxes.v[ids[i]];
                float ax=(float)routine_run_wrap(a->x,16,true)*1.6666666f;
                float bx=(float)routine_run_wrap(b->x,16,true)*1.6666666f;
                float aw=(float)routine_run_wrap(a->w,16,true)*1.6666666f;
                float bw=(float)routine_run_wrap(b->w,16,true)*1.6666666f;
                float ay=-(float)routine_run_wrap(a->y,16,true)*2.142857f+fy.u.f;
                float by=-(float)routine_run_wrap(b->y,16,true)*2.142857f+py.u.f;
                float ah=(float)routine_run_wrap(a->h,16,true)*2.142857f;
                float bh=(float)routine_run_wrap(b->h,16,true)*2.142857f;
                ax=(fd.u.i?-ax:ax)+fx.u.f; bx=(pd.u.i?-bx:bx)+px.u.f;
                if(aw!=0 && ah!=0 && fabsf(ax-bx)<=aw+bw && fabsf(ay-by)<=ah+bh) {hit=true;break;}
            }
            *out=calc_int(hit);
            return RS_OK;
        }
        if (!strcmp(name,"vital_add_dmg")) {
            if(n!=2 || args[0].kind!=CV_WORK || args[0].u.work!=partner ||
               args[1].kind!=CV_INT || (args[1].u.i!=10 && args[1].u.i!=20) || m->preview_heal_applied)
                return rr_unknown("Heal requires one source recovery event");
            CalcVal v=routine_run_work_get(partner,calc_sym("vital_new")),
                    red=routine_run_work_get(partner,calc_sym("vital_red"));
            if(v.kind!=CV_INT || red.kind!=CV_INT || v.u.i<=0 || v.u.i>red.u.i || red.u.i>200)
                return rr_unknown("Heal teammate vitality is unknown");
            int64_t next=v.u.i+args[1].u.i;
            if(next>red.u.i) next=red.u.i;
            m->preview_heal_applied=true;
            *out=calc_none();
            return routine_run_work_set(m,partner,calc_sym("vital_new"),calc_int(next));
        }
        /* hit_puff.c:puff_ef_set -> puff_set creates only cosmetic
         * particles, no teammate vitality, animation or action writes. */
        if (!strcmp(name,"puff_ef_set") && n==2 && args[0].kind==CV_WORK &&
            args[0].u.work==partner && routine_run_val_eq(args[1],calc_int(4))) {
            *out=calc_none();
            return RS_OK;
        }
    }
    if (m->preview_heal_partner && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"pls11_00") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set=!strcmp(name,"ef_char_set");
        if(n!=(set?3u:1u) || args[0].kind!=CV_WORK || !args[0].u.work->fx ||
           !args[0].u.work->fx->linked || strcmp(args[0].u.work->fx->stem,"pls11_00"))
            return rr_unknown("Heal sprite must be a live effect");
        RrWork *w=args[0].u.work;
        CalcVal sub=routine_run_work_get(w,calc_sym("sub_type"));
        if(!routine_run_val_eq(routine_run_work_get(w,calc_sym("type")),calc_int(8)) ||
           !routine_run_val_eq(routine_run_work_get(w,calc_sym("master_w")),routine_run_val_work(m->fighter)) ||
           sub.kind!=CV_INT || sub.u.i<0 || sub.u.i>1)
            return rr_unknown("Heal sprite has wrong subtype or owner");
        if(set) {
            int64_t row,anim=16+sub.u.i;
            if(!routine_run_val_eq(args[1],calc_int(27)) || !routine_run_val_eq(args[2],calc_int(anim)) ||
               !frame_data_map_get(&m->data->start,frame_data_ga_key(27,anim),&row) ||
               row<0 || (uint64_t)row>=m->data->rows.n || !m->data->rows.v[row].is_ef)
                return rr_unknown("Heal requires actual short sprite animation");
            size_t saved=m->states.n;
            RrStatus st=rr_char_set(m,w,27,anim,0);
            m->states.n=saved;
            *out=calc_none();
            return st;
        }
        if(w->cur<0 || (uint64_t)w->cur>=m->data->rows.n || !m->data->rows.v[w->cur].is_ef)
            return rr_unknown("Heal sprite animation row is invalid");
        int64_t end;
        RrStatus st=rr_char_move(m,w,&end);
        if(st==RS_OK)*out=calc_int(end);
        return st;
    }
    /* pl_char.c:46-72: select the actual short effect row. The chain's
     * sprite selections are not fighter animation transitions. */
    if (m->preview && !strcmp(name, "ef_char_set2") && n == 4 && m->fx && m->fx->cur_file &&
        (!strcmp(m->fx->cur_file->stem, "shl30_03") || !strcmp(m->fx->cur_file->stem, "shl30_01") ||
         (m->preview_coil && !strcmp(m->fx->cur_file->stem, "pls30_00"))) &&   /* pls30_00.c:112, the drain pieces */
        args[0].kind == CV_WORK && args[0].u.work->fx && args[0].u.work->fx->linked &&
        !strcmp(args[0].u.work->fx->stem, m->fx->cur_file->stem)) {
        int64_t idx;
        if (args[1].kind != CV_INT || args[1].u.i != 27 || args[2].kind != CV_INT ||
            args[2].u.i < 0 || args[2].u.i > 255 || args[3].kind != CV_INT || args[3].u.i < 0 ||
            !frame_data_map_get(&m->data->start,frame_data_ga_key(27,args[2].u.i),&idx) ||
            idx < 0 || (uint64_t)idx >= m->data->rows.n ||
            (uint64_t)args[3].u.i >= m->data->rows.n-(uint64_t)idx ||
            !m->data->rows.v[idx+args[3].u.i].is_ef)
            return rr_unknown("Omega chain requires a known short effect row");
        size_t saved = m->states.n;
        RrStatus st = rr_char_set(m,args[0].u.work,27,args[2].u.i,args[3].u.i);
        m->states.n = saved;
        if (st == RS_OK && !strcmp(m->fx->cur_file->stem,"shl30_03")) {
            RrOpaque *ptr = routine_run_opaque_new(m->arena,calc_sym("strike_short_row"));
            ptr->row = args[0].u.work->cur;
            calc_map_set(args[0].u.work->fields,calc_sym("cg_adrs"),routine_run_val_opaque(ptr));
        }
        *out = calc_none();
        return st;
    }
    /* pls30_00.c:130-149: ground contact starts the separate short
     * sprite effect, which advances to END and frees itself. */
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"pls30_00") && m->cur_func &&
        !strcmp(m->cur_func,"pls30_00_ground") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked ||
            strcmp(args[0].u.work->fx->stem,"pls30_00"))
            return rr_unknown("Coil ground effect requires its live sprite work");
        RrWork *ew = args[0].u.work;
        if (!routine_run_val_eq(routine_run_work_get(ew,calc_sym("master_w")),routine_run_val_work(m->fighter)) ||
            !routine_run_val_eq(routine_run_work_get(ew,calc_sym("type")),calc_int(2)))
            return rr_unknown("Coil ground effect requires its source type and owner");
        if (set) {
            int64_t idx;
            if (args[1].kind != CV_INT || args[1].u.i != 27 ||
                args[2].kind != CV_INT || args[2].u.i != 11 ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,11),&idx) ||
                idx < 0 || (uint64_t)idx >= m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Coil ground effect requires its short sprite rows");
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,27,11,0);
            m->states.n = saved;
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (uint64_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Coil ground effect has no short sprite row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
    }
    if (m->preview && m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move")) && m->fx && m->fx->cur_file) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked)
            return rr_unknown("Soul Gem effect animation requires live work");
        RrWork *ew=args[0].u.work;
        bool circle=!strcmp(ew->fx->stem,"pls36_03") && !strcmp(m->fx->cur_file->stem,"pls36_03") &&
            routine_run_val_eq(routine_run_work_get(ew,calc_sym("master_w")),routine_run_val_work(m->fighter)) &&
            routine_run_val_eq(routine_run_work_get(ew,calc_sym("type")),calc_int(6));
        CalcVal master=routine_run_work_get(ew,calc_sym("master_w"));
        CalcVal type=routine_run_work_get(ew,calc_sym("type"));
        bool part=!strcmp(ew->fx->stem,"shl36_04") && !strcmp(m->fx->cur_file->stem,"shl36_04") &&
            master.kind==CV_WORK && master.u.work->fx && master.u.work->fx->linked &&
            !strcmp(master.u.work->fx->stem,"shl36_04") &&
            routine_run_val_eq(routine_run_work_get(master.u.work,calc_sym("master_w")),routine_run_val_work(m->fighter)) &&
            type.kind==CV_INT && type.u.i>=2 && type.u.i<=7;
        if (!circle && !part) return rr_unknown("Soul Gem animation outside reviewed hand parts/circles");
        if (set) {
            int64_t idx, anim=circle?20:15;
            if (!routine_run_val_eq(args[1],calc_int(27)) || !routine_run_val_eq(args[2],calc_int(anim)) ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,anim),&idx) ||
                idx<0 || (uint64_t)idx>=m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Soul Gem effect requires the source short animation rows");
            size_t saved=m->states.n;
            RrStatus st=rr_char_set(m,ew,27,anim,0);
            m->states.n=saved;
            *out=calc_none();
            return st;
        }
        if (ew->cur<0 || (uint64_t)ew->cur>=m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Soul Gem effect has no short animation row");
        int64_t end;
        RrStatus st=rr_char_move(m,ew,&end);
        if(st==RS_OK)*out=calc_int(end);
        return st;
    }
    if (m->preview && m->data->char_id == 0x17 && m->entry &&
        !strcmp(m->entry,"sp_timeflip") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked ||
            strcmp(args[0].u.work->fx->stem,"pls17_04"))
            return rr_unknown("Time Flip effect animation requires live sprite effect");
        RrWork *ew = args[0].u.work;
        CalcVal owner = routine_run_work_get(ew,calc_sym("master_w"));
        if (owner.kind != CV_WORK || owner.u.work != m->fighter)
            return rr_unknown("Time Flip sprite effect has unknown owner");
        /* pl_char.c:17-40,76-90 use the same signed byte counter and
         * END loop as pl_char_* but with the short EF_FRAME rows. */
        if (set) {
            int64_t idx;
            if (args[1].kind != CV_INT || args[1].u.i != 27 ||
                args[2].kind != CV_INT || args[2].u.i < 6 || args[2].u.i > 9 ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,args[2].u.i),&idx) ||
                idx < 0 || (size_t)idx >= m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Time Flip requires its short effect animation rows");
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,27,args[2].u.i,0);
            m->states.n = saved;
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (size_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Time Flip sprite effect has no short animation row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
    }
    /* pl_char.c:17-40 ef_char_set, 46-72 ef_char_set2, 76-90 ef_char_move on any live effect work of a preview: the
     * effect's short EF_CHAR_DATA rows of group:no, stepped with the same signed byte counter and END loop as
     * pl_char_*. A group:no without a short row, or a value the run does not hold, stays unknown. */
    if (m->preview && m->fx && m->fx->cur_file &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_set2") || !strcmp(name,"ef_char_move"))) {
        bool set = strcmp(name,"ef_char_move") != 0, set2 = !strcmp(name,"ef_char_set2");
        if (n != (set2 ? 4u : set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked)
            return rr_unknown("%s of a work the run does not hold", name);
        RrWork *ew = args[0].u.work;
        if (set) {
            int64_t idx, frame = set2 ? (args[3].kind == CV_INT ? args[3].u.i : -1) : 0;
            if (args[1].kind != CV_INT || args[2].kind != CV_INT || frame < 0)
                return rr_unknown("an argument the run does not hold: %s", name);
            /* the parameters are Uint8 (include/ef_char.h:22) */
            int64_t grp = args[1].u.i & 255, no = args[2].u.i & 255;
            if (!frame_data_map_get(&m->data->start,frame_data_ga_key(grp,no),&idx) ||
                idx < 0 || (uint64_t)idx >= m->data->rows.n ||
                (uint64_t)frame >= m->data->rows.n-(uint64_t)idx)
                return rr_unknown("%s of %lld:%lld, which has no short effect row", name, (long long)grp, (long long)no);
            /* An animation of full CHAR_DATA rows (data/char_17.c:1772-1782 pl17_effect_03, set by src/pls17_00.c:71
             * ef_char_set( ew, 23, 3 ) and stepped by pl_char_move at src/pls17_00.c:86): the short record is the first
             * eight bytes of the row (include/char_tbl.h:31-38), and ef_char_set clears the three words after it
             * (src/pl_char.c:26-29: cg_prio to cg_flag1, cg_se to cg_flag2, cg_rival and the frame box). It stays on
             * that row when its counter is not 0; otherwise it would step eight bytes into the row, and a frame of
             * ef_char_set2 would land inside a row too. */
            bool full = !m->data->rows.v[idx+frame].is_ef;
            if (full && (frame != 0 || (m->data->rows.v[idx].ctr & 255) == 0))
                return rr_unknown("%s of %lld:%lld, which has no short effect row", name, (long long)grp, (long long)no);
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,grp,no,frame);
            m->states.n = saved;
            if (st == RS_OK && full) {
                calc_map_set(ew->fields, calc_sym("cg_flag1"), calc_int(0));
                calc_map_set(ew->fields, calc_sym("cg_atck_flag"), calc_int(0));
                calc_map_set(ew->fields, calc_sym("cg_rival"), calc_int(0));
            }
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (uint64_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("ef_char_move of a work with no short effect row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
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
    /* o_sub1.c:98-115: a shot's whole-body screen check (shl2b_01.c:123, pls2b_00.c:101, shl0e_03.c:157) answers as
     * scr_in_x_ck does, from the work's position, or loses the shot for the position it does not hold. */
    if (m->preview && m->cur_func && !strcmp(name,"scr_in_ck") && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work->fx && m->fx_ops && m->fx_ops->in_effect(m))
        return rrx_preview_scr_in_ck(m,args[0].u.work,out);
    if (m->preview && m->data->char_id==0x0c && n>=1 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"pls0c_04")) {
        if (!strcmp(name,"pls0c_02_key_next") && n==1)
            return rr_web_key_next(m,args[0].u.work,out);
        if (!strcmp(name,"pls0c_02_spin") && n==2) {
            const RrxFile *f=routine_run_effects_file("pls0c_02");
            if (f) return rrx_in_file_call(m,rrx_fx(m),f,args[0].u.work,name,args,n,out);
        }
    }
    /* pls1c_05_box_ck (src/pls1c_05.c:405-425): the Special Weapon Change item against a fighter's catch box, which
     * the run reads from the character's frame data (rrx_item_catch_ck). */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name,"pls1c_05_box_ck") && n == 2 &&
        routine_run_is_work(args[0]) && routine_run_is_work(args[1]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"pls1c_05"))
        return rrx_item_catch_ck(m,args[0].u.work,args[1].u.work,out);
    if (m->preview_corner_whiff && m->data->char_id == 0x0b &&
        !strcmp(name,"shl0b_00_hit_ck") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"shl0b_00")) {
        /* hit.c:358-382 and shl0b_00.c:1113-1125: the shield can
         * collide with its own master even on a whiff. */
        RrWork *a = args[0].u.work, *b = m->fighter;
        const FdPlDatCharData *d = m->data;
        if (a->cur < 0 || b->cur < 0 || (size_t)a->cur >= d->rows.n || (size_t)b->cur >= d->rows.n)
            return rr_unknown("shield catch requires live frames");
        int64_t ai = d->rows.v[a->cur].box, bi = d->rows.v[b->cur].box;
        if (ai < 0 || bi < 0 || (size_t)ai >= d->frame_boxes.n || (size_t)bi >= d->frame_boxes.n)
            return rr_unknown("shield catch requires frame boxes");
        const FrameBox *ab = &d->frame_boxes.v[ai], *db = &d->frame_boxes.v[bi];
        CalcVal ax = rrf_fget(m,a,"pos.x"), ay = rrf_fget(m,a,"pos.y");
        CalcVal bx = rrf_fget(m,b,"pos.x"), by = rrf_fget(m,b,"pos.y");
        CalcVal ad = routine_run_work_get(a,calc_sym("disp_dir")), bd = routine_run_work_get(b,calc_sym("disp_dir"));
        if (ax.kind != CV_F32 || ay.kind != CV_F32 || bx.kind != CV_F32 || by.kind != CV_F32 ||
            ad.kind != CV_INT || bd.kind != CV_INT || ad.u.i < 0 || ad.u.i > 1 || bd.u.i < 0 || bd.u.i > 1 ||
            calc_set_has(a->poisoned,calc_sym("disp_dir")) || calc_set_has(b->poisoned,calc_sym("disp_dir")))
            return rr_unknown("shield catch requires known positions and facing");
        CalcVal sx = rrf_fget(m,a,"scale.x"), sy = rrf_fget(m,a,"scale.y");
        CalcVal tx = rrf_fget(m,b,"scale.x"), ty = rrf_fget(m,b,"scale.y");
        if (sx.kind != CV_F32 || sy.kind != CV_F32 || tx.kind != CV_F32 || ty.kind != CV_F32 ||
            sx.u.f != 1.0f || sy.u.f != 1.0f || tx.u.f != 1.0f || ty.u.f != 1.0f)
            return rr_unknown("shield catch requires unit scale");
        size_t ia = (size_t)(ab->catch_box & 255);
        if (ia >= d->hit_boxes.n) return rr_unknown("shield catch box out of bounds");
        const HitBox *h = &d->hit_boxes.v[ia];
        int64_t ids[] = {db->body_box0,db->body_box1,db->body_box2,db->body_box3};
        for (size_t i=0; i<4; i++) {
            if (i==3 && !ids[i]) break;
            size_t ib=(size_t)(ids[i]&255);
            if (ib>=d->hit_boxes.n) return rr_unknown("shield master body box out of bounds");
            const HitBox *g=&d->hit_boxes.v[ib];
            float dx=(float)routine_run_wrap(h->x,16,true)*1.6666666f;
            float ex=(float)routine_run_wrap(g->x,16,true)*1.6666666f;
            if(ad.u.i) dx=-dx;
            if(bd.u.i) ex=-ex;
            dx=(dx+ax.u.f)-(ex+bx.u.f);
            if(dx<0) dx=-dx;
            float aw=(float)routine_run_wrap(h->w,16,true)*1.6666666f;
            float bw=(float)routine_run_wrap(g->w,16,true)*1.6666666f;
            if(aw==0 || dx>aw+bw) continue;
            float dy=(-(float)routine_run_wrap(h->y,16,true)*2.142857f+ay.u.f)-
                     (-(float)routine_run_wrap(g->y,16,true)*2.142857f+by.u.f);
            if(dy<0) dy=-dy;
            float ah=(float)routine_run_wrap(h->h,16,true)*2.142857f;
            float bh=(float)routine_run_wrap(g->h,16,true)*2.142857f;
            if(ah!=0 && dy<=ah+bh) { *out=calc_int(1); return RS_OK; }
        }
        *out=calc_int(0);
        return RS_OK;
    }
    /* nlRand and nlRandom (include/nl.h:123, src/lib/libnaomi/nlmath.c:352-362) drawn by a shot's code (a routine of
     * an src/shlXX_YY.c or src/plsXX_YY.c file the effects stage runs): the preview's generator (rrx_preview_rand),
     * the preview's chosen version (user ruling, 2026-12-03), not the only one. The fighter's own code is not
     * answered here (thrust_dash below keeps its own rule). */
    if (m->preview && m->fx && m->fx->cur_file && n == 0 && (!strcmp(name, "nlRand") || !strcmp(name, "nlRandom")))
        return rrx_preview_rand(m, !strcmp(name, "nlRandom"), out);
    /* s_pl08.c:1920-1922: RNG selects only a non-attacking spark.
     * pls08_01.c:9-108 reads its master and updates/frees itself;
     * neither path changes fighter state. Keep the RNG unknown and
     * permit the interpreter to join both fighter-state branches. */
    if (m->preview && m->data->char_id == 0x08 && m->cur_func &&
        !strcmp(m->cur_func, "thrust_dash")) {
        if (!strcmp(name, "nlRand") && n == 0) {
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "pls08_01_set") && n == 2 &&
            routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
            routine_run_val_eq(args[1], calc_int(0xff))) {
            *out = calc_none();
            return RS_OK;
        }
    }
    /* burst_ef.c:368-420: burst_set only allocates CHAIN_EF works (burst_smoke/ring/flash/spark_set, which
     * write the new work), counts them in vs_sys_work.burst_cnt and draws nlRand; its first argument is
     * only read (burst_ef.c:373-379, 191-192). Nothing of the fighter or of the shot changes, so in a
     * preview every caller (pl_main.c:2487, pl_appear.c:80, shl13_00.c, shl33_02.c:189) can skip it. */
    if (m->preview && !strcmp(name, "burst_set") && n == 4 && routine_run_is_work(args[0])) {
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview_corner_whiff && m->preview_wall_target && !strcmp(name,"pl_dir_set") &&
        (m->data->char_id == 0x17 || m->data->char_id == 0x24 || m->data->char_id == 0x26 || m->data->char_id == 0x31)) {
        /* pl_act.c:570-579: face the stationary corner rival, preserving
         * the real 14-dot hysteresis even after crossing its position. */
        if (n != 1 || args[0].kind != CV_WORK || args[0].u.work != m->fighter)
            return rr_unknown("corner facing requires the selected fighter");
        CalcVal x = rrf_fget(m,m->fighter,"pos.x"), rival = rrf_fget(m,m->preview_wall_target,"pos.x");
        CalcSym f = calc_sym("pl_dir");
        CalcVal dir = routine_run_work_get(m->fighter,f);
        if (x.kind != CV_F32 || rival.kind != CV_F32 || dir.kind != CV_INT ||
            (dir.u.i != 0 && dir.u.i != 1) || calc_set_has(m->fighter->poisoned,f))
            return rr_unknown("corner facing requires known geometry");
        float threshold = rival.u.f + (dir.u.i ? 14.0f : -14.0f)*1.6666666f;
        if (dir.u.i ? threshold < x.u.f : threshold >= x.u.f) dir.u.i ^= 1;
        RrStatus st = routine_run_work_set(m,m->fighter,f,dir);
        if (st == RS_OK) st = routine_run_work_set(m,m->fighter,calc_sym("disp_dir"),dir);
        *out = calc_none();
        return st;
    }
    /* shl1b_00.c:279-289 only selects the knockback attribute of
     * an actual hit. In a no-contact preview this cannot change the
     * shot's timer, hit cadence, or master's recovery. Execute the
     * surrounding effect normally; do not invent target geometry. */
    if (m->preview && m->data->char_id == 0x1b &&
        !m->preview_throw_target && !m->preview_combo_target &&
        m->fx && m->fx_ops && m->fx_ops->in_effect(m) &&
        m->entry && !strcmp(m->entry, "sp_kikoushou") &&
        !strcmp(name, "shl1b_00_kikoushou_far_ck") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem, "shl1b_00") &&
        routine_run_val_eq(routine_run_work_get(args[0].u.work, calc_sym("type")), calc_int(1))) {
        *out = calc_none();
        return RS_OK;
    }
    if (rr_preview_color_cycle(m) && !strcmp(name, "color_move") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter)
        return rr_color_move(m, out);
    /* The shield request is implemented in its own source file, not
     * s_pl0b.c. Execute it on the same fighter-local record. */
    if (m->preview && m->data->char_id == 0x0b &&
        !strcmp(name,"shl0b_00_frame_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"shl0b_00") &&
        routine_run_val_eq(routine_run_work_get(args[0].u.work,calc_sym("type")),calc_int(0)) &&
        (!strcmp(m->entry,"sp_slash") || (m->preview_assist && !strcmp(m->entry,"pl0b_sp_atck")))) {
        /* Held shield positioning is display-only in Slash. The actual
         * throw_init resets position, direction, animation and attack data. */
        /* The shield's parts read what the skipped call writes: its disp_flag and its animation group (read at
         * src/shl0b_01.c:122,126). With the fighter's cg_rival 0 the call only hides the shield and forgets its frame
         * (src/shl0b_00.c:1062-1066); otherwise it shows it, turns its animation to group 26 and checks the screen
         * (src/shl0b_00.c:1067-1077,1088), which the run does not follow: those stay values the run does not hold
         * until the shield sets them again. */
        CalcVal rival = calc_none(), master = routine_run_work_get(args[0].u.work, calc_sym("master_w"));
        RrStatus st;
        bool done = false;
        /* With his frame table held (PL0B_DAT.BIN block 4) the call is the game's (shield_frame_set above). */
        if (routine_run_is_work(master) && master.u.work == m->fighter &&
            (st = shield_frame_set(m, args[0].u.work, master.u.work, args, &done)) != RS_OK) return st;
        if (done) {
            *out = calc_none();
            return RS_OK;
        }
        if (routine_run_is_work(master) &&
            (st = routine_run_read(m, master, calc_sym("cg_rival"), &rival)) != RS_OK) return st;
        if (rival.kind == CV_INT && rival.u.i == 0) {
            if ((st = routine_run_work_set(m, args[0].u.work, calc_sym("disp_flag"), calc_int(0))) != RS_OK) return st;
        } else {
            static const char *const wrote[] = {"disp_flag", "char_no.b.grp", "char_no.b.no", "char_no.w"};
            for (size_t i = 0; i < sizeof wrote / sizeof *wrote; i++)
                if ((st = routine_run_work_set(m, args[0].u.work, calc_sym(wrote[i]), calc_none())) != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    /* A part of the shield drawn from the shield's frame (shl0b_01_rot_move) or animation (shl0b_01_norm_move): the
     * game's code with the frame table held (shield_part_move above); otherwise as the interpreter runs it. */
    if (m->preview && m->data->char_id == 0x0b && n == 2 &&
        (!strcmp(name, "shl0b_01_rot_move") || !strcmp(name, "shl0b_01_norm_move")) &&
        routine_run_is_work(args[0]) && args[0].u.work->fx && !strcmp(args[0].u.work->fx->stem, "shl0b_01") &&
        routine_run_is_work(args[1]) && args[1].u.work->fx && !strcmp(args[1].u.work->fx->stem, "shl0b_00")) {
        CalcVal master = routine_run_work_get(args[0].u.work, calc_sym("master_w"));
        bool done = false;
        RrStatus st;
        if (routine_run_is_work(master) && master.u.work == m->fighter &&
            (st = shield_part_move(m, args[0].u.work, args[1].u.work, master.u.work, name[9] == 'r', args, &done)) !=
                RS_OK) return st;
        if (done) {
            *out = calc_none();
            return RS_OK;
        }
    }
    /* A part of the shield (shl0b_01_move, src/shl0b_01.c:110-133) whose shield's disp_flag the run does not hold (the
     * skipped frame_set above): past its end check (:115-119, routine_0 2 once the fighter's routine_0 reaches 2) and
     * the shield_st check (:120-123), every way through it, :124-132 and shl0b_01_rot_move / shl0b_01_norm_move
     * (:158-230), only writes the part's own display: disp_flag, sub_prio, pos, disp_dir, rot[2] and its animation
     * (pl_char_set2, src/pl_char.c:141-160). None frees the part, spawns or writes another work, so its life is the
     * end check's alone, and those fields stay values the run does not hold. False if a later edit of that code freed
     * the part or wrote outside it. */
    if (m->preview && m->data->char_id == 0x0b && !strcmp(name, "shl0b_01_move") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx && !strcmp(args[0].u.work->fx->stem, "shl0b_01") &&
        routine_run_is_work(args[1]) && args[1].u.work->fx && !strcmp(args[1].u.work->fx->stem, "shl0b_00")) {
        RrWork *ew = args[0].u.work, *sw = args[1].u.work, *mw = m->fighter;
        CalcVal master = routine_run_work_get(ew, calc_sym("master_w"));
        CalcVal r0 = routine_run_work_get(mw, calc_sym("routine_0"));
        CalcVal held = calc_none(), disp = routine_run_work_get(sw, calc_sym("disp_flag"));
        bool has_held = calc_map_get(mw->local, calc_sym("shield_st"), &held);
        if (routine_run_is_work(master) && master.u.work == mw &&
            r0.kind == CV_INT && r0.u.i < 2 && !calc_set_has(mw->poisoned, calc_sym("routine_0")) &&
            has_held && held.kind == CV_INT && held.u.i == 0 && !calc_set_has(mw->poisoned, calc_sym("shield_st")) &&
            (disp.kind != CV_INT || calc_set_has(sw->poisoned, calc_sym("disp_flag")))) {
            static const char *const ints[] = {"disp_flag", "sub_prio", "disp_dir", "char_no.b.grp", "char_no.b.no",
                                               "char_no.w", "cg_prm", "cg_type", "cg_ctr", "cg_end_flag", "cg_flag1",
                                               "cg_flag2", "cg_atck_flag", "cg_rival"};
            static const char *const floats[] = {"pos.x", "pos.y", "rot[2]"};
            RrStatus st;
            for (size_t i = 0; i < sizeof ints / sizeof *ints; i++)
                if ((st = routine_run_work_set(m, ew, calc_sym(ints[i]), calc_none())) != RS_OK) return st;
            for (size_t i = 0; i < sizeof floats / sizeof *floats; i++)
                if ((st = rrf_fset(m, ew, floats[i], calc_none())) != RS_OK) return st;
            ew->cur = -1; /* its animation is no longer a row the run holds */
            *out = calc_none();
            return RS_OK;
        }
    }
    if (m->preview && m->data->char_id == 0x0b &&
        !strcmp(name, "shield_req") && n == 3 && args[0].kind == CV_LOCAL &&
        args[0].u.local->work == m->fighter &&
        args[1].kind == CV_INT && args[2].kind == CV_INT &&
        ((args[1].u.i == 0 && args[2].u.i == 1) ||
         (args[1].u.i == 1 && (args[2].u.i == 1 || args[2].u.i == 2)))) {
        const RrxFile *f = routine_run_effects_file("shl0b_00");
        if (f) return rrx_in_file_call(m, rrx_fx(m), f, m->fighter, name, args, n, out);
    }
    /* s_pl1c.c/s_pl1d.c: color_set only writes the palette through
     * ef_color_set, unlike color_start/color_move which control timing. */
    /* BODY_SIZE_SET( w, l ) is *( Uint32 * )&( w )->size_top = ( l ) (include/pl_work.h:653): four adjacent unsigned
     * byte extents, size_top to size_back, in little-endian order; an unknown l leaves all four unknown. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "BODY_SIZE_SET") &&
        n == 2 && routine_run_is_work(args[0]) && args[0].u.work->fx) {
        static const char *const fields[] = {"size_top","size_bottom","size_front","size_back"};
        for (unsigned i = 0; i < 4; i++) {
            RrStatus st = routine_run_work_set(m, args[0].u.work, calc_sym(fields[i]),
                                               args[1].kind == CV_INT
                                               ? calc_int(((uint32_t)args[1].u.i >> (i*8)) & 255) : calc_none());
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    /* shadow.c:13-72: the shadow is a CHAIN_BACK sprite that only reads its master (and frees itself once the master's
     * routine_0 reaches 2); it never writes the master, so a shot's shadow changes nothing the preview follows. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "pl_shadow_set") &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work->fx) {
        *out = calc_none();
        return RS_OK;
    }
    if (rr_preview_color_cycle(m) && !strcmp(name, "color_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[1].u.i >= 0 &&
        args[1].u.i < (m->data->char_id == 0x1c ? 6 : 12)) {
        *out = calc_none();
        return RS_OK;
    }
    /* o_sub1.c:dir_move, Cajun Strike's fall only (s_pl28.c:1604). These come before the dir_move call hook
     * (routine_run_float_eval.c c_dir_move), which takes only a live effect work moving itself. */
    if (m->preview && m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        n == 2 && !strcmp(name,"dir_move") && !strcmp(m->cur_func,"pls36_03_move")) {
        *out=calc_none();
        return rrf_preview_dir_move(m,args[0],args[1]);
    }
    if (m->preview && m->preview_corner_whiff && m->data->char_id == 0x28 && n == 2 &&
        !strcmp(name, "dir_move") && m->entry && !strcmp(m->entry, "sp_strike") &&
        !strcmp(m->cur_func, "strike_fall"))
        { *out = calc_none(); return rrf_preview_dir_move(m, args[0], args[1]); }
    if (smap_get(&m->hooks->calls, name, &sv)) {
        const RrCall *c = sv.p;
        RrWork *w = (n > 0 && routine_run_is_work(args[0])) ? args[0].u.work : m->fighter;
        return c->fn(c, m, w, args, n, out);
    }
    if (smap_get(&m->hooks->inert, name, NULL)) {
        *out = calc_none();
        return RS_OK;
    }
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
    /* pl_com.c:901-959,1229-1261. The representative fresh standing
     * command uses consecutive direction changes and a new button on
     * the final direction (timer 14, enough for light or heavy).
     * Validate the actual command array before admitting its final edge;
     * the character's catch check and dispatch still execute. */
    if (m->preview_throw_command && m->tick==1 && m->cur_func &&
        !strcmp(m->cur_func,"catch_com_ck") && !strcmp(name,"com_nml_ck") &&
        n==3 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        args[1].kind==CV_TBL && routine_run_is_scratch(args[2]) &&
        m->preview_fresh_main && !m->presses) {
        static const int64_t qcb[]={3,0x1000,0,0,0x1000,0x1400,0x0400,0x0200};
        static const int64_t hcb[]={5,0x1000,0,0,0x0800,0x1800,0x1000,0x1400,0x0400,0x0100};
        int64_t seq[10];
        bool short_command=m->data->char_id==1;
        size_t count=short_command?8:10;
        memcpy(seq,short_command?qcb:hcb,count*sizeof *seq);
        if(m->data->char_id==6){seq[2]=13;seq[9]=0x0300;}
        if(m->data->char_id==0x1e)seq[9]=0x0020;
        if (!args[1].u.tbl->int_rows || args[1].u.tbl->int_rows->n!=count)
            return rr_unknown("command throw table shape changed");
        for (size_t i=0;i<count;i++) {
            CalcVal v;
            RrStatus st=rr_index(m,args[1],calc_int(i),&v);
            if (st!=RS_OK) return st;
            if (!routine_run_val_eq(v,calc_int(seq[i])))
                return rr_unknown("command throw input table changed");
        }
        *out=calc_int(1);
        return RS_OK;
    }
    if (m->preview_throw_command && m->tick==1 && m->cur_func &&
        !strcmp(m->cur_func,"catch_com_ck") && !strcmp(name,"pl_catch_set") &&
        n==2 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        routine_run_is_work(args[1]) && args[1].u.work==m->preview_throw_target) {
        *out=calc_none();
        return rr_ground_throw_init(m);
    }
    /* pls09_05.c:17-134: held-victim tint and sparks do not change
     * the thrower or the victim's animation clock. */
    if (m->preview_throw_air && m->data->char_id==9 &&
        !strcmp(name,"pls09_05_set") && n==1 &&
        routine_run_is_work(args[0]) && args[0].u.work==m->fighter) {
        *out=calc_none();
        return RS_OK;
    }
    /* pl_sub.c:1264-1342. Both mash thresholds are strictly positive
     * regardless of RNG; with no inputs after the initial throw, neither
     * count decreases. Keep the random counters unknown to direct reads. */
    if (((m->preview_throw_crouch && m->data->char_id==1 && m->tick>10) ||
         (m->preview_throw_command==0xc3 && m->data->char_id==0x25)) &&
        !m->presses && (!m->has_held_switch || !m->held_switch) &&
        !m->preview_throw_released && n>=1 &&
        routine_run_is_work(args[0])) {
        RrWork *w=args[0].u.work;
        bool victim=w==m->preview_throw_target, fighter=w==m->fighter;
        unsigned bit=victim?1:2;
        if (n==2 && ((victim && !strcmp(name,"hold_renda_set")) ||
                     (fighter && !strcmp(name,"catch_renda_set"))) &&
            routine_run_val_eq(args[1],calc_int(victim?20:3))) {
            m->preview_throw_renda|=bit;
            calc_set_add(w->poisoned,calc_sym("renda_timer"));
            if (fighter) calc_set_add(w->poisoned,calc_sym("renda_max"));
            *out=calc_none();
            return RS_OK;
        }
        if (n==1 && m->tick>10 && (m->preview_throw_renda&bit) &&
            calc_set_has(w->poisoned,calc_sym("renda_timer")) &&
            m->preview_throw_damage_bound<144 &&
            ((victim && !strcmp(name,"hold_renda_ck")) ||
             (fighter && !strcmp(name,"catch_renda_ck")))) {
            *out=calc_int(0);
            return RS_OK;
        }
    }
    if (m->preview_throw_air && m->data->char_id==0x11 &&
        !strcmp(name,"catch_em_pos_set1") && n==2 &&
        routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        routine_run_is_work(args[1]) && args[1].u.work==m->preview_throw_target) {
        *out=calc_none();
        return rr_ground_throw_inverse(m);
    }
    if (m->preview_throw_target && !strcmp(name,"catch_damage") &&
        n==1 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter) {
        *out=calc_none();
        return rr_ground_throw_damage(m);
    }
    if (m->preview_throw_target && (!strcmp(name, "nage_hit_set") || !strcmp(name, "catch_gauge_add") ||
        !strcmp(name, "catch_se_req"))) {
        /* Presentation/gauge only in reviewed ordinary throw routes. */
        *out = calc_none();
        return RS_OK;
    }
    /* Akuma's air throw requests landing dust (s_pl1e.c:3049).
     * land_dust.c:230-240 updates effects, vibration and land_flag only. */
    if (m->preview_throw_air && m->preview_throw_target &&
        (m->data->char_id == 0x1e || m->data->char_id==0x05) &&
        !strcmp(name,"land_dust_set") && n == 2 && routine_run_is_scratch(args[0]) &&
        args[1].kind == CV_INT) {
        *out = calc_none();
        return RS_OK;
    }
    /* Gambit's throw release requests a hit mark and sound only
     * (s_pl28.c:2516-2517, hit_mark.c:44, sound.c:843). */
    if (m->preview_throw_target && (m->preview_throw_command==0xc3 ||
        (m->preview_throw_air && (m->data->char_id == 0x28 || m->data->char_id == 0x15 || m->data->char_id == 0x25))) &&
        ((!strcmp(name,"hitmark_set") && n == 4 && routine_run_is_scratch(args[0]) &&
          args[1].kind == CV_INT && args[2].kind == CV_INT && args[3].kind == CV_INT) ||
         (!strcmp(name,"hit_se_req") && n == 2 && routine_run_is_work(args[0]) &&
          args[0].u.work == m->preview_throw_target && args[1].kind == CV_INT))) {
        *out = calc_none();
        return RS_OK;
    }
    /* Ken's jump_k_dust only requests landing sound and dust effects
     * (s_pl27.c:3051, sound.c:812, ef_dust.c:92). */
    if (m->preview_throw_air && m->data->char_id == 0x27 &&
        !strcmp(name,"jump_k_dust") && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter) {
        *out=calc_none();
        return RS_OK;
    }
    /* hit_mark.c:118-153: these spawn marks at an offset; neither
     * helper writes to the attacker or victim animation clock. */
    if (m->preview_throw_target && n >= 2 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter && routine_run_is_scratch(args[1]) &&
        (((!strcmp(name,"hit_mark_set") || !strcmp(name,"hit_mark_set1")) && n == 3 && args[2].kind == CV_INT) ||
         (!strcmp(name,"catch_hit_mark_set") && n == 2))) {
        *out = calc_none();
        return RS_OK;
    }
    /* Jin's type-15 wall effect has timing feedback: the approach is
     * stepped after player movement in rr_ground_throw_tick. */
    if (m->preview_throw_air && m->data->char_id==0x37 &&
        !strcmp(name,"pls37_00_set") && n==3 && routine_run_is_work(args[0]) &&
        args[0].u.work==m->fighter && routine_run_val_eq(args[1],calc_int(15)) &&
        routine_run_val_eq(args[2],calc_int(0))) {
        if (m->preview_throw_wall_running || m->preview_throw_wall_dist)
            return rr_unknown("duplicate Jin throw wall effect");
        m->preview_throw_wall_running=true;
        *out=calc_none();
        return RS_OK;
    }
    /* Marrow's throw overlay only follows the master's CG flag and
     * position; src/pls16_03.c never writes back to the fighter. */
    if (m->preview_throw_target && m->data->char_id == 0x16 &&
        !strcmp(name, "pls16_03_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        (routine_run_val_eq(args[1],calc_int(0)) ||
         (m->preview_throw_air && routine_run_val_eq(args[1],calc_int(1))))) {
        *out = calc_none();
        return RS_OK;
    }
    /* hit.c:291-318: both catch checks return NULL when no throw box
     * overlaps the target. A preview is explicitly a no-contact whiff. */
    if (m->preview && (!strcmp(name, "pl_catch_ck") || !strcmp(name, "pl_catch_ck2")) &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        if (m->preview_throw_target) {
            if (strcmp(name, "pl_catch_ck") || m->tick != 1) return rr_unknown("unmodeled additional catch check");
            return rr_ground_throw_check(m, out);
        }
        *out = calc_int(0);
        return RS_OK;
    }
    /* pl_dmg.c:2589-2600. Model the explicit armour parameters; resetting to
     * character defaults requires armor_tbl (not modeled here). No hit occurs
     * in preview, but retain the actual fields rather than making the call inert. */
    if (m->preview && !strcmp(name, "armor_set") && n == 4 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[2].kind == CV_INT && args[3].kind == CV_INT) {
        int64_t a = routine_run_wrap(args[2].u.i, 8, true);
        int64_t b = routine_run_wrap(args[3].u.i, 8, false);
        if (!a && !b) {
            CharPropsInts values = {0};
            SrcPatchErr err = {0};
            int64_t cid = m->data->char_id;
            bool valid = cid >= 0 && cid < 59 &&
                char_props_table_values(m->preview_source_root, "src/chrdef.c", "armor_tbl", &values, &err) &&
                values.n == 59 * 2;
            if (valid) {
                a = routine_run_wrap(values.v[cid * 2], 8, true);
                b = routine_run_wrap(values.v[cid * 2 + 1], 8, true);
            }
            src_patch_err_free(&err);
            VEC_FREE(&values);
            if (!valid) return rr_unknown("armor_set needs the character's default armor table");
        }
        const char *fields[] = {"armor_timer", "armor_hit_flag", "armor_cnt", "armor_time", "armor_max"};
        int64_t vals[] = {routine_run_wrap(args[1].u.i, 16, true), 0, 0, a, b};
        for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
            RrStatus st = routine_run_work_set(m, m->fighter, calc_sym(fields[i]), calc_int(vals[i]));
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    if (smap_get(m->funcs, name, NULL)) {
        if (rr_pure_inert(m, name, NULL, 0)) {
            *out = calc_none();
            return RS_OK;
        }
        return routine_run_call(m, m->fighter, name, args, n, out);
    }
    if (m->fx && m->fx_ops) {
        bool taken = false;
        RrStatus st = m->fx_ops->lw_local(m, name, args, n, &taken, out);
        if (st != RS_OK || taken) return st;
    }
    sm = pyre_match(rr_spawn_re(), name, 0, PYRE_END);
    /* Captain Commando's constructor is named Shl38_set, not after
     * its file stem. Keep strict source generation unchanged. */
    bool commando_spawn = m->preview && !strcmp(name, "Shl38_set");
    /* shl35_03_start is the actual four-work Inferno constructor.
     * Run it through the normal effect dispatcher, not a dummy call. */
    bool inferno_spawn = m->preview && m->data->char_id == 0x35 &&
        !strcmp(name, "shl35_03_start") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    /* shl2f_02_start (shl2f_02.c:66-91) is Raimeiken's constructor: 24 effect works from eight Rnd()-chosen
     * rows. The master's own timeline never reads them; run it through the effect dispatcher. */
    bool raimei_spawn = m->preview && m->data->char_id == 0x2f && m->entry &&
        !strcmp(m->entry,"sp_raimei") && !strcmp(name, "shl2f_02_start") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    /* Execute reviewed damage-work constructors and their actual list
     * lifecycle. Only these two source files are supported here. */
    bool damage_spawn = m->preview_corner_whiff && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter && m->entry && m->cur_func &&
        ((m->data->char_id == 0x07 && m->preview_assist && !strcmp(m->entry,"pl07_sp_atck") &&
          !strcmp(name,"dm00_01_set")) ||
         (m->preview_drill_cmd && !m->preview_assist && !strcmp(m->entry,"pl39_sp_atck") &&
          !strcmp(m->cur_func,"drill_init") && !strcmp(name,"dm00_01_set")) ||
         (m->data->char_id == 0x2d && !strcmp(m->entry,"pl2d_sp_atck") &&
          !strcmp(m->cur_func,"smash_init") && !strcmp(name,"dm00_09_set")) ||
         (m->data->char_id == 0x0c && !strcmp(m->entry,"sp_maximum") &&
          !strcmp(m->cur_func,"maximum_dash_start") && !strcmp(name,"dm00_05_set")));
    /* shl30_01.c:1361: the drain's shake work dm00_06 (routine_run_coil.c) */
    bool coil_spawn = m->preview_coil && m->data->char_id == 0x30 && n == 3 && m->cur_func &&
        !strcmp(m->cur_func, "shl30_01_head_drain_set") && !strcmp(name, "dm00_06_set") &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    if (sm || commando_spawn || inferno_spawn || raimei_spawn || damage_spawn || coil_spawn) {
        PyReMatch *stem_m;
        RrSpawn sp = {m->tick, name};
        RrWork *stub;
        pyre_match_free(sm);
        VEC_PUSH(&m->spawns, sp);
        stem_m = pyre_match(pyre_cached("^((?:shl|pls)[0-9a-f]{2}_[0-9a-f]{2})", PYRE_I), name, 0, PYRE_END);
        if (stem_m || commando_spawn) {
            char *stem = commando_spawn ? util_xstrdup("shl38_00") : pyre_m_group(stem_m, 1);
            int64_t stype = 0;
            bool has_type;
            const StrMap *writes;
            size_t wi = 0;
            const char *wk;
            SmapVal wv;
            pyre_match_free(stem_m);
            for (char *p = stem; *p; p++) *p = (char)tolower((unsigned char)*p);
            has_type = routine_run_shot_type_of(stem, args, n, &stype);
            writes = routine_run_shot_writes(stem, has_type, stype);
            while (smap_next(writes, &wi, &wk, &wv)) {
                const StrList *src_l = wv.p;
                SmapVal pv;
                StrList *dst_l;
                if (smap_get(m->pending, wk, &pv)) {
                    dst_l = pv.p;
                } else {
                    dst_l = util_xcalloc(1, sizeof *dst_l);
                    smap_set(m->pending, wk, smap_val_p(dst_l));
                }
                for (size_t j = 0; j < src_l->n; j++) strlist_push(dst_l, src_l->v[j]);
            }
            free(stem);
        }
        stub = routine_run_work_new(m->arena, name, NULL);
        VEC_PUSH(&m->spawned, stub);
        for (size_t i = 0; i < m->hooks->on_spawn.n; i++) {
            RrStatus st = m->hooks->on_spawn.v[i](m, name, args, n);
            if (st != RS_OK) return st;
        }
        *out = routine_run_val_work(m->spawned.v[m->spawned.n - 1]);
        return RS_OK;
    }
    *answered = false;
    return RS_OK;
}

/* Branches 1 and 2 of the table: the scenario of Magneto's Hyper Grav and the one of Cammy's Killer Bee Assault answer
 * first, through the same seam (rr_grav_call and rr_bee_call set *handled themselves). */
static RrStatus rr_call_grav(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    if (!m->grav) return RS_OK;
    return rr_grav_call(m, name, args, n, out, handled);
}

static RrStatus rr_call_bee(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    if (!m->bee) return RS_OK;
    return rr_bee_call(m, name, args, n, out, handled);
}

/* The runs of routine_run_call_named, tried in this order (the table above says what each branch is): the first that
 * answers (sets *handled, or returns an error) is the answer. */
static const RrCallRun rr_call_runs[] = {
    rr_call_grav,
    rr_call_bee,
    rr_call_chain,
};

RrStatus routine_run_call_named(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out)
{
    for (size_t i = 0; i < sizeof rr_call_runs / sizeof *rr_call_runs; i++) {
        bool handled = false;
        RrStatus st = rr_call_runs[i](m, name, args, n, out, &handled);
        if (handled || st != RS_OK) return st;
    }
    return rr_unknown("a call the run does not model: %s", name);
}

static RrStatus rr_exec_node(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn);

/* Resume at a label in a block, conditional arm or switch body, then
 * execute the enclosing block's remaining statements. Loops still require
 * their own continuation semantics. */
static size_t rr_label_count(const CtNode *n, CalcSym label)
{
    if (!n) return 0;
    if (n->kind == CTK_LABEL) return !strcmp(n->text, label);
    size_t count = rr_label_count(n->a, label) + rr_label_count(n->b, label);
    for (size_t i = 0; i < n->items.n; i++) count += rr_label_count(n->items.v[i], label);
    return count;
}

static RrStatus rr_resume_label(RrMachine *m, const CtNode *n, CalcSym label, CalcMap *vars,
                                const CFunc *fn, bool *found)
{
    if (!n) return RS_OK;
    if (n->kind == CTK_LABEL && !strcmp(n->text, label)) { *found = true; return RS_OK; }
    if (n->kind == CTK_BLOCK) {
        for (size_t i = 0; i < n->items.n; i++) {
            RrStatus st = *found ? rr_exec_node(m, n->items.v[i], vars, fn) :
                rr_resume_label(m, n->items.v[i], label, vars, fn, found);
            if (st != RS_OK) return st;
        }
    } else if (n->kind == CTK_IF) {
        RrStatus st = rr_resume_label(m, n->a, label, vars, fn, found);
        if (st != RS_OK || *found) return st;
        return rr_resume_label(m, n->b, label, vars, fn, found);
    } else if (n->kind == CTK_SWITCH && n->a && n->a->kind == CTK_BLOCK) {
        /* A goto enters the selected label directly, without evaluating
         * the switch expression; a subsequent break exits this switch. */
        RrStatus st = rr_resume_label(m, n->a, label, vars, fn, found);
        return *found && st == RS_BREAK ? RS_OK : st;
    }
    return RS_OK;
}

RrStatus routine_run_call(RrMachine *m, RrWork *work, CalcSym name, const CalcVal *args, size_t n, CalcVal *out)
{
    SmapVal fv;
    const CFunc *fn;
    StrList params;
    CalcMap *vars;
    const CtNode *tree = NULL;
    CtStatus ct_st;
    RrStatus st;
    CalcSym saved_func;
    int32_t saved_line;
    (void)work;
    if (m->preview_coil && !strcmp(name, "pls30_00_move")) return rr_coil_pls30_00_move(m, args, n, out); /* routine_run_coil.c */
    if (m->preview_coil && (!strcmp(name, "shl30_01_head_throw_set") || !strcmp(name, "shl30_01_head_throw")))
        return rr_coil_throw(m, name, args, n, out); /* routine_run_coil.c: the throw chain */
    if (!smap_get(m->funcs, name, &fv)) return rr_unknown("no routine %s", name);
    fn = fv.p;
    /* Akuma's zankuu_fall( cur ) (src/s_pl1e.c:2070-2076): ZK_FALL_STEP, DOT_Y( 1.0f ), for each Zankuu Hadouken of the
     * stay in the air past ZK_FALL_FREE (2), at most ZK_FALL_MAX (4) of them. Its Float return is given here: the
     * run's own return of the int-times-float product loses it. */
    if (m->preview && m->data->char_id == 0x1e && !strcmp(name, "zankuu_fall") && n == 1) {
        CalcVal k;
        if (args[0].kind != CV_INT) return rr_unknown("zankuu_fall of a count the run does not hold");
        int64_t past = args[0].u.i > 2 ? args[0].u.i - 2 : 0;
        if (past > 4) past = 4;
        RrStatus fst = rrf_literal("2.142857f", &k);
        if (fst != RS_OK) return fst;
        fst = rrf_arith("*", calc_int(past), k, out);
        return fst;
    }
    if (m->depth >= ROUTINE_RUN_MAX_DEPTH) return rr_unknown("calls nested too deep");
    params = code_timing_params(fn);
    vars = calc_map_new();
    /* In C, passing an integer to a sized-type parameter (Uint8/Sint8/Uint16/Sint16/Uint32/Sint32)
     * converts to that parameter's width on entry (e.g. src/s_pl09.c:256 -> src/pls09_01.c:11 Uint8 no;
     * src/shl0b_00.c Uint8 no). Keep that width in vars for any subsequent store to the parameter. */
    StrList param_decls = {0};
    if (m->preview && m->fx_ops && m->fx_ops->in_effect(m) && fn->head) {
        PyReMatch *pm = pyre_search(pyre_cached("\\((.*)\\)", 0), fn->head, 0, PYRE_END);
        if (pm) {
            char *g = pyre_m_group(pm, 1);
            param_decls = util_py_split(g, ",");
            free(g);
            pyre_match_free(pm);
        }
    }
    for (size_t i = 0; i < params.n; i++) {
        CalcVal arg = i < n ? args[i] : calc_none();
        CalcSym psym = calc_sym(params.v[i]);
        if (i < param_decls.n && !strchr(param_decls.v[i], '*') && !strchr(param_decls.v[i], '[')) {
            char *p = util_py_strip(param_decls.v[i]);
            const char *q = p;
            if (util_startswith(q, "const") && isspace((unsigned char)q[5])) {
                q += 5;
                while (isspace((unsigned char)*q)) q++;
            }
            const char *e = q;
            while (isalnum((unsigned char)*e) || *e == '_') e++;
            char tbuf[32];
            size_t tlen = (size_t)(e - q);
            if (tlen > 0 && tlen < sizeof tbuf) {
                memcpy(tbuf, q, tlen);
                tbuf[tlen] = 0;
                int pbits = 0;
                bool psigned = false;
                if (type_width(tbuf, &pbits, &psigned)) {
                    if (arg.kind == CV_INT) arg = calc_int(routine_run_wrap(arg.u.i, pbits, psigned));
                    calc_map_set(vars, rr_lwidth_key(psym), calc_int(psigned ? pbits : -pbits));
                }
            }
            free(p);
        }
        calc_map_set(vars, psym, arg);
    }
    strlist_free(&param_decls);
    strlist_free(&params);
    ct_st = code_timing_tree(fn, &tree);
    if (ct_st == CT_UNSUPPORTED) {
        st = rr_unknown("the routine %s cannot be read: %s", name, code_timing_err.text ? code_timing_err.text : "");
        code_timing_err_clear();
        calc_map_free(vars);
        return st;
    }
    if (ct_st != CT_OK) {
        const char *cls = code_timing_err.cls ? code_timing_err.cls : "RuntimeError";
        st = rr_internal(cls, "%s", code_timing_err.repr ? code_timing_err.repr : cls);
        code_timing_err_clear();
        calc_map_free(vars);
        return st;
    }
    m->depth++;
    saved_func = m->cur_func;
    saved_line = m->cur_line;
    CalcSym saved_jump = m->jump_label;
    m->jump_label = NULL;
    st = rr_exec_node(m, tree, vars, fn);
    while (st == RS_GOTO) {
        CalcSym label = m->jump_label;
        m->jump_label = NULL;
            if (!label || rr_label_count(tree, label) != 1) {
            st = rr_unknown("a goto target outside supported blocks or conditional arms");
            break;
        }
        bool found = false;
        st = rr_resume_label(m, tree, label, vars, fn, &found);
        if (!found) { st = rr_unknown("a goto target was not reached"); break; }
    }
    m->jump_label = saved_jump;
    m->depth--;
    m->cur_func = saved_func;
    m->cur_line = saved_line;
    calc_map_free(vars);
    if (st == RS_OK) {
        *out = calc_none();
        return RS_OK;
    }
    if (st == RS_RETURN) {
        *out = m->ret;
        m->ret = calc_none();
        return RS_OK;
    }
    return st;
}

/* ---- snapshots ---- */

void rr_snapshot(RrMachine *m, const CalcMap *vars, RrSnap *out)
{
    RrWork *f = m->fighter;
    out->fields = calc_map_copy(f->fields);
    out->local = calc_map_copy(f->local);
    out->cur = f->cur;
    out->n_states = m->states.n;
    out->n_spawns = m->spawns.n;
    out->n_trace = m->trace.n;
    out->vars = vars ? calc_map_copy(vars) : calc_map_new();
    out->statics = calc_map_copy(m->statics);
}

void rr_restore(RrMachine *m, const RrSnap *s, CalcMap *vars)
{
    RrWork *f = m->fighter;
    calc_map_assign(f->fields, s->fields);
    calc_map_assign(f->local, s->local);
    f->cur = s->cur;
    calc_map_free(m->statics);
    m->statics = calc_map_copy(s->statics);
    m->states.n = s->n_states;
    m->spawns.n = s->n_spawns;
    m->spawned.n = s->n_spawns;
    m->trace.n = s->n_trace;
    if (vars) calc_map_assign(vars, s->vars);
}

void rr_snap_free(RrSnap *s)
{
    calc_map_free(s->fields);
    calc_map_free(s->local);
    calc_map_free(s->vars);
    calc_map_free(s->statics);
    memset(s, 0, sizeof *s);
}

static void rr_full_snap(RrMachine *m, const CalcMap *vars, RrFullSnap *out)
{
    RrWork *f = m->fighter;
    memset(out, 0, sizeof *out);
    rr_snapshot(m, vars, &out->snap);
    out->had_floats = f->floats != NULL;
    out->floats = f->floats ? calc_map_copy(f->floats) : calc_map_new();
    for (size_t i = 0; i < m->uncounted.n; i++) VEC_PUSH(&out->uncounted, m->uncounted.v[i]);
    out->flash_tick = m->flash_tick;
    out->stop_lo = m->stop_lo;
    out->stop_hi = m->stop_hi;
    for (size_t i = 0; i < m->moved.n; i++) VEC_PUSH(&out->moved, m->moved.v[i]);
    if (m->fx && m->fx_ops) {
        out->has_fx = true;
        m->fx_ops->snap(m, &out->fx);
    }
}

static void rr_full_restore(RrMachine *m, const RrFullSnap *full, CalcMap *vars)
{
    RrWork *f = m->fighter;
    rr_restore(m, &full->snap, vars);
    calc_map_free(f->floats);
    f->floats = full->had_floats ? calc_map_copy(full->floats) : NULL;
    m->uncounted.n = 0;
    for (size_t i = 0; i < full->uncounted.n; i++) VEC_PUSH(&m->uncounted, full->uncounted.v[i]);
    m->flash_tick = full->flash_tick;
    m->stop_lo = full->stop_lo;
    m->stop_hi = full->stop_hi;
    m->moved.n = 0;
    for (size_t i = 0; i < full->moved.n; i++) VEC_PUSH(&m->moved, full->moved.v[i]);
    if (m->fx && m->fx_ops && full->has_fx) m->fx_ops->restore(m, &full->fx);
}

static void rr_full_snap_free(RrFullSnap *full)
{
    rr_snap_free(&full->snap);
    calc_map_free(full->floats);
    VEC_FREE(&full->uncounted);
    VEC_FREE(&full->moved);
    memset(full, 0, sizeof *full);
}

/* ---- statements ---- */

static void auto_int_matrix_cleanup(void *p)
{
    csrc_item_free(p);
    free(p);
}

/* Preview-only bounded automatic integer matrix: `Uint8 name[R][C] = { {...}, ... };`. The declared extents must be
 * exactly the initializer's, every leaf a plain integer literal that fits the element type, so no element is ever
 * padded, truncated or guessed. The matrix is read-only data of the routine's frame; it is indexed like the
 * routine's static integer tables. *handled is false when the text is not such a declaration. */
static bool auto_int_matrix_shape(const CItem *it, const int64_t *dims, int nd, int bits, bool is_signed)
{
    if (it->text || (int64_t)it->n != dims[0]) return false;
    for (size_t i = 0; i < it->n; i++) {
        const CItem *c = &it->items[i];
        if (nd > 1) {
            if (!auto_int_matrix_shape(c, dims + 1, nd - 1, bits, is_signed)) return false;
        } else {
            char *end = NULL;
            const char *s = c->text;
            long long v;
            if (!s || c->n) return false;
            while (isspace((unsigned char)*s)) s++;
            if (!*s) return false;
            errno = 0;
            v = strtoll(s, &end, 0);
            if (errno || end == s) return false;
            while (isspace((unsigned char)*end)) end++;
            if (*end) return false;
            if (v != routine_run_wrap(v, bits, is_signed)) return false;
        }
    }
    return true;
}

static RrStatus rr_declare_int_matrix(RrMachine *m, const char *ty, const char *rest, CalcMap *vars, bool *handled)
{
    int bits;
    bool is_signed;
    int64_t dims[4];
    int nd = 0;
    const char *p = rest, *lb, *eq;
    char *name, *body;
    int64_t open, close;
    CItem *item;
    *handled = false;
    if (!m->preview || !type_width(ty, &bits, &is_signed) || !(eq = strchr(rest, '=')) || !strchr(rest, '{')) return RS_OK;
    while (isspace((unsigned char)*p)) p++;
    if (!(isalpha((unsigned char)*p) || *p == '_')) return RS_OK;
    lb = p;
    while (isalnum((unsigned char)*p) || *p == '_') p++;
    name = util_xstrndup(lb, (size_t)(p - lb));
    while (isspace((unsigned char)*p)) p++;
    while (*p == '[' && nd < 4) {
        char *end = NULL;
        long long d;
        p++;
        d = strtoll(p, &end, 10);
        if (end == p || d <= 0 || d > 4096) { free(name); return RS_OK; }
        p = end;
        while (isspace((unsigned char)*p)) p++;
        if (*p++ != ']') { free(name); return RS_OK; }
        dims[nd++] = d;
        while (isspace((unsigned char)*p)) p++;
    }
    if (nd < 1 || p != eq) { free(name); return RS_OK; }
    *handled = true;
    p = eq + 1;
    while (isspace((unsigned char)*p)) p++;
    if (*p != '{') { free(name); return rr_unknown("an automatic integer matrix initializer the run does not read"); }
    open = p - rest;
    close = csrc_match_brace(rest, open);
    if (close <= open || rest[close] != '}') { free(name); return rr_unknown("an automatic integer matrix initializer the run does not read"); }
    for (p = rest + close + 1; *p; p++)
        if (!isspace((unsigned char)*p) && *p != ';') {
            free(name);
            return rr_unknown("an automatic integer matrix initializer the run does not read");
        }
    body = util_xstrndup(rest + open + 1, (size_t)(close - open - 1));
    item = util_xmalloc(sizeof *item);
    *item = csrc_brace_items(body);
    free(body);
    if (!auto_int_matrix_shape(item, dims, nd, bits, is_signed)) {
        csrc_item_free(item);
        free(item);
        free(name);
        return rr_unknown("an automatic integer matrix whose extents or elements are not exactly its initializer");
    }
    calc_arena_on_free(m->arena, auto_int_matrix_cleanup, item);
    calc_map_set(vars, calc_sym(name), make_int_tbl(m, item));
    free(name);
    return RS_OK;
}

/* Whether the function uses its automatic array name only as name[i] read: every use but the declaration indexes it
 * and none is written (=, op=, ++, --), has its address taken or is passed or kept whole (src/shl2f_00.c:59,87 spd_tbl). */
static bool rr_local_array_read_only(const CFunc *fn, const char *name)
{
    StrBuf all_p, read_p;
    size_t all = 0, reads = 0;
    if (!fn) return false;
    char *esc = pyre_escape(name);
    sb_init(&all_p);
    sb_init(&read_p);
    sb_printf(&all_p, "(?<![\\w.>])%s\\b", esc);
    sb_printf(&read_p, "(?<![\\w.>&])(?<!\\+\\+)(?<!--)%s\\s*\\[[^\\[\\]]*\\](?!\\s*(?:[-+*/%%|&^]|<<|>>)?=(?!=))"
                       "(?!\\s*(?:\\+\\+|--))(?!\\s*\\[)", esc);
    for (size_t i = 0; i < fn->lines.n; i++) {
        PyReFindall a = pyre_findall(pyre_cached(all_p.s, 0), fn->lines.v[i].text, 0, PYRE_END);
        PyReFindall r = pyre_findall(pyre_cached(read_p.s, 0), fn->lines.v[i].text, 0, PYRE_END);
        all += a.n;
        reads += r.n;
        pyre_findall_free(&a);
        pyre_findall_free(&r);
    }
    sb_free(&all_p);
    sb_free(&read_p);
    free(esc);
    return reads > 0 && all == reads + 1;
}

static RrStatus rr_declare(RrMachine *m, const char *text, const PyReMatch *dm_outer, CalcMap *vars, const CFunc *fn)
{
    PyReMatch *st_m = pyre_match(pyre_cached("^\\s*static\\b", 0), text, 0, PYRE_END);
    char *ty, *rest;
    StrList parts;
    bool is_float_ty;
    RrStatus st = RS_OK;
    if (st_m) {
        pyre_match_free(st_m);
        if (strchr(text, '{')) return RS_OK;
    }
    ty = pyre_m_named(dm_outer, "type");
    rest = pyre_m_named(dm_outer, "rest");
    is_float_ty = !strcmp(ty, "Float") || !strcmp(ty, "float") || !strcmp(ty, "double");
    if (m->preview && (!strcmp(ty, "Float") || !strcmp(ty, "float")) &&
        strchr(rest, '{')) {
        PyReMatch *array = pyre_match(pyre_cached("^\\s*\\w+\\s*(?:\\[[^\\]]*\\]\\s*){2,4}=\\s*\\{.*\\}\\s*$", PYRE_S), rest, 0, PYRE_END);
        /* `Float spd_tbl[3] = { -DOT_X( 6.5f ), ... } ;` (src/shl2f_00.c:59,87): a one-dimensional array the function
         * only reads by index, held as the same read-only table */
        if (!array) {
            array = pyre_match(pyre_cached("^\\s*(\\w+)\\s*\\[[^\\]]*\\]\\s*=\\s*\\{.*\\}\\s*$", PYRE_S), rest, 0, PYRE_END);
            if (array) {
                char *an = pyre_m_group(array, 1);
                if (!rr_local_array_read_only(fn, an)) {
                    pyre_match_free(array);
                    array = NULL;
                }
                free(an);
            }
        }
        if (array) {
            pyre_match_free(array);
            st = rrf_preview_local_table(m, text, vars);
            free(ty);
            free(rest);
            return st;
        }
    }
    {
        bool handled = false;
        st = rr_declare_int_matrix(m, ty, rest, vars, &handled);
        if (handled) {
            free(ty);
            free(rest);
            return st;
        }
    }
    parts = routine_run_split_commas(rest);
    for (size_t i = 0; i < parts.n; i++) {
        const char *part = parts.v[i];
        PyReMatch *dm = pyre_match(pyre_cached("^[\\s*]*([A-Za-z_]\\w*)\\s*(\\[[^\\]]*\\])?\\s*(?:=(.*))?$", PYRE_S), part, 0,
                                   PYRE_END);
        char *name, *init;
        bool has_star, has_init;
        CalcSym nsym;
        if (!dm) {
            st = rr_unknown("a declaration the run does not read: %.50s", text);
            break;
        }
        name = pyre_m_group(dm, 1);
        has_init = pyre_m_start(dm, 3) >= 0;
        init = has_init ? pyre_m_group(dm, 3) : NULL;
        pyre_match_free(dm);
        nsym = calc_sym(name);
        has_star = strchr(part, '*') != NULL;
        int ptr_bits;
        bool ptr_signed;
        if (m->preview && type_width(ty, &ptr_bits, &ptr_signed)) {
            const char *p = part;
            while (isspace((unsigned char)*p)) p++;
            if (*p++ == '*') {
                while (isspace((unsigned char)*p)) p++;
                if (isalpha((unsigned char)*p) || *p == '_')
                    calc_map_set(vars, rr_iptr_key(nsym), calc_int(ptr_signed ? ptr_bits : -ptr_bits));
            }
        }
        if (m->preview && !has_star && !strchr(part, '[') && m->fx_ops && m->fx_ops->in_effect(m) &&
            type_width(ty, &ptr_bits, &ptr_signed))
            calc_map_set(vars, rr_lwidth_key(nsym), calc_int(ptr_signed ? ptr_bits : -ptr_bits));
        if (is_float_ty && !has_star) {
            CalcSym fkey = calc_sym("$float");
            CalcVal fv;
            CalcSet *fset;
            if (calc_map_get(vars, fkey, &fv) && fv.kind == CV_NAMES) {
                fset = fv.u.names;
            } else {
                fset = calc_set_new();
                calc_arena_on_free(m->arena, set_cleanup, fset);
                fv.kind = CV_NAMES;
                fv.u.names = fset;
                calc_map_set(vars, fkey, fv);
            }
            calc_set_add(fset, nsym);
        }
        if ((!strcmp(ty, "VEC3") || !strcmp(ty, "VEC2") || (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file && !strcmp(m->fx->cur_file->stem,"shl30_01") && !strcmp(ty,"SHL30_01_VEC2"))) && !has_star) {
            RrScratch *scratch=routine_run_scratch_new(m->arena);
            /* A VEC3 local of a shot file is held by value, axis by axis (src/shl36_00.c:268,279-281 pos =
             * pl_w->target_w->pos, src/shl35_02.c:355-361): a plain one or a VEC3[2]. */
            bool shot_vec = m->preview && m->fx && m->fx->cur_file && !strcmp(ty,"VEC3") &&
                (!strchr(part,'[') || strstr(part,"[2]"));
            /* an automatic VEC2 of effect code (include/player.h:10-13: Float x, y) is a vector whose members it
             * writes before it reads them (src/shl1c_02.c:129-150, src/pls10_07.c:56-84) */
            if (shot_vec || !strcmp(ty,"SHL30_01_VEC2") || (!strcmp(ty,"VEC2") && m->preview && m->fx && m->fx->cur_file && !strchr(part,'[')) || (m->preview_throw_air && m->data->char_id==0x11 &&
                (!strcmp(m->cur_func,"jump_p_set") || !strcmp(m->cur_func,"nml_catch_init"))) ||
                (m->preview && m->data->char_id==0x0c && !strcmp(m->cur_func,"pls0c_04_aim")) ||
                (m->grav && (!strcmp(m->cur_func,"shl2c_03_start") || !strcmp(m->cur_func,"shl2c_03_hold"))) ||
                (m->preview && m->data->char_id==0x36 && !strcmp(m->cur_func,"shl36_04_init")) ||
                (m->bee && !strcmp(m->cur_func,"killerbee_dir_ck")) ||
                (m->preview_corner_whiff && m->data->char_id==0x06 && !strcmp(m->cur_func,"super_start"))) {
                if (strchr(part,'[')) {
                    if (!strstr(part,"[2]")) {
                        st=rr_unknown("unreviewed automatic vector array extent");
                        break;
                    }
                    for (int j=0;j<2;j++) {
                        scratch->vec_array[j]=routine_run_scratch_new(m->arena);
                        scratch->vec_array[j]->vector=true;
                        for(int k=0;k<3;k++) scratch->vec_array[j]->xyz[k]=calc_none();
                    }
                } else {
                    scratch->vector=true;
                    scratch->cell=!strcmp(ty,"VEC2");
                    for(int k=0;k<3;k++) scratch->xyz[k]=calc_none();
                }
            }
            calc_map_set(vars, nsym, routine_run_val_scratch(scratch));
        } else if (has_init && !strchr(init, '{')) {
            CalcVal v;
            st = routine_run_ev_text(m, init, vars, fn, &v);
            if (st == RS_OK) {
                if (routine_run_is_float(v) && !is_float_ty && !has_star) {
                    double dv = v.kind == CV_F32 ? (double)v.u.f : v.u.d;
                    if (isnan(dv)) st = rr_internal("ValueError", "cannot convert float NaN to integer");
                    else if (isinf(dv)) st = rr_internal("OverflowError", "cannot convert float infinity to integer");
                    else if (dv >= 9223372036854775808.0 || dv < -9223372036854775808.0)
                        util_die("routine_run _declare: float out of int64 range");
                    else v = calc_int((int64_t)dv);
                }
                if (st == RS_OK && m->preview && is_float_ty && has_star && v.kind == CV_FARR)
                    st = rrf_decay(m->arena, v.u.fref, &v);
                if (st == RS_OK) {
                    int bits;
                    bool is_signed;
                    if (v.kind == CV_INT && !has_star && type_width(ty, &bits, &is_signed)) {
                        v = calc_int(routine_run_wrap(v.u.i, bits, is_signed));
                    }
                    st = rr_iptr_assignment(m, vars, nsym, &v);
                    if (st == RS_OK) calc_map_set(vars, nsym, v);
                }
            }
        } else {
            calc_map_set(vars, nsym, calc_none());
        }
        free(name);
        free(init);
        if (st != RS_OK) break;
    }
    strlist_free(&parts);
    free(ty);
    free(rest);
    return st;
}

static RrStatus rr_expr_stmt(RrMachine *m, const char *raw, CalcMap *vars, const CFunc *fn)
{
    char *text = util_py_strip(raw);
    RrStatus st = RS_OK;
    /* include/pl_def.h:19 expands this object-like macro using the
     * caller's pl_w, not a global macro evaluation environment. */
    if ((m->preview_dynamic_camera || m->bee || m->preview_cam_x_ok || m->preview_cam_y_ok) &&
        !strcmp(text,"SCR_EXCEP_SET")) {
        CalcVal owner, ignored;
        if (!calc_map_get(vars,calc_sym("pl_w"),&owner) || owner.kind != CV_WORK ||
            owner.u.work != m->fighter) {
            if (m->preview_dynamic_camera || m->bee) st=rr_unknown("camera reset owner is unknown");
            else { m->preview_cam_x_ok = false; m->preview_cam_y_ok = false; }
        } else {
            CalcVal args[]={owner,calc_int(0),calc_int(0)};
            st=routine_run_call_named(m,calc_sym("scr_excep_set"),args,3,&ignored);
        }
        free(text);
        return st;
    }
    /* s_pl0c.c:2418,2447: only the reviewed camera alias declaration. */
    if (m->preview_corner_whiff && m->data->char_id==0x0c && m->entry &&
        !strcmp(m->entry,"sp_maximum") && fn &&
        (!strcmp(fn->name,"maximum_y_ck") || !strcmp(fn->name,"maximum_x_ck"))) {
        PyReMatch *bg = pyre_match(pyre_cached("^SCR_WORK\\s*\\*\\s*bg\\s*(?:=\\s*&\\s*scr_work\\s*)?$",0),text,0,PYRE_END);
        if (bg) {
            calc_map_set(vars,calc_sym("bg"),strchr(text,'=') ?
                (CalcVal){.kind=CV_SCRWORK,.u.vs=m->scr} : calc_none());
            pyre_match_free(bg);
            free(text);
            return RS_OK;
        }
    }
    if (!*text || (util_startswith(text, "static") && strchr(text, '{'))) {
        free(text);
        return RS_OK;
    }
    {
        PyReMatch *dm = pyre_match(rr_decl_re(), text, 0, PYRE_END);
        if (dm) {
            const char *eq = strchr(text, '=');
            const char *lp = strchr(text, '(');
            bool lp_before_eq = lp && (!eq || lp < eq);
            PyReMatch *call_m = lp_before_eq ? NULL : pyre_match(pyre_cached("^\\s*(?:static\\s+)?\\w+\\s*\\(", 0), text, 0, PYRE_END);
            bool is_decl = !lp_before_eq && !call_m;
            pyre_match_free(call_m);
            if (is_decl) {
                st = rr_declare(m, text, dm, vars, fn);
                pyre_match_free(dm);
                free(text);
                return st;
            }
            pyre_match_free(dm);
        }
    }
    {
        CalcVal dummy;
        st = routine_run_ev_text(m, text, vars, fn, &dummy);
    }
    free(text);
    return st;
}

static bool states_eq(const RrRunStateVec *a, const RrRunStateVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i].tick != b->v[i].tick || a->v[i].group != b->v[i].group || a->v[i].anim != b->v[i].anim ||
            a->v[i].first_row != b->v[i].first_row ||
            a->v[i].normal_continuation != b->v[i].normal_continuation) {
            return false;
        }
    }
    return true;
}

static bool spawns_eq(const RrSpawnVec *a, const RrSpawnVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i].tick != b->v[i].tick || a->v[i].func != b->v[i].func) return false;
    }
    return true;
}

static bool trace_eq(const RrTraceVec *a, const RrTraceVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        if (a->v[i].tick != b->v[i].tick || a->v[i].func != b->v[i].func || a->v[i].line != b->v[i].line ||
            a->v[i].field != b->v[i].field) {
            return false;
        }
    }
    return true;
}

static bool intvec_eq(const RrIntVec *a, const RrIntVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++)
        if (a->v[i] != b->v[i]) return false;
    return true;
}

static void join_maps(CalcMap *dst, const CalcMap *a, const CalcMap *b, bool use_same, CalcSym skip_key)
{
    size_t it = 0;
    CalcSym k;
    CalcVal va, vb;
    while (calc_map_next(a, &it, &k, &va)) {
        if (skip_key && k == skip_key) continue;
        if (!calc_map_get(b, k, &vb)) vb = calc_none();
        calc_map_set(dst, k, (use_same ? routine_run_val_same(va, vb) : routine_run_val_eq(va, vb)) ? va : calc_none());
    }
    it = 0;
    while (calc_map_next(b, &it, &k, &vb)) {
        if (skip_key && k == skip_key) continue;
        if (calc_map_get(a, k, NULL)) continue;
        va = calc_none();
        calc_map_set(dst, k, (use_same ? routine_run_val_same(va, vb) : routine_run_val_eq(va, vb)) ? va : calc_none());
    }
}

static RrStatus rr_exec_unknown_if(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn)
{
    RrFullSnap full0, out_snap[2];
    RrRunStateVec out_states[2] = {{0}, {0}};
    RrTraceVec out_trace[2] = {{0}, {0}};
    const CtNode *arms[2] = {n->a, n->b};
    RrStatus st = RS_OK;
    bool diverge;
    int taken = 0;

    rr_full_snap(m, vars, &full0);
    m->branch_depth++;
    for (int i = 0; i < 2; i++) {
        rr_full_restore(m, &full0, vars);
        if (arms[i]) {
            st = rr_exec_node(m, arms[i], vars, fn);
            if (st == RS_UNKNOWN || st == RS_MOVE_END || st == RS_BREAK || st == RS_CONTINUE || st == RS_RETURN || st == RS_GOTO) {
                char *clip = strip_clip(n->text, 60);
                bool dummy;
                rr_full_restore(m, &full0, vars);
                st = routine_run_truth(calc_none(), clip, &dummy);
                free(clip);
                break;
            }
            if (st != RS_OK) break;
        }
        rr_full_snap(m, vars, &out_snap[i]);
        for (size_t j = full0.snap.n_states; j < m->states.n; j++) VEC_PUSH(&out_states[i], m->states.v[j]);
        for (size_t j = full0.snap.n_trace; j < m->trace.n; j++) VEC_PUSH(&out_trace[i], m->trace.v[j]);
        taken = i + 1;
    }
    m->branch_depth--;
    if (st != RS_OK) {
        for (int i = 0; i < taken; i++) rr_full_snap_free(&out_snap[i]);
        VEC_FREE(&out_states[0]);
        VEC_FREE(&out_states[1]);
        VEC_FREE(&out_trace[0]);
        VEC_FREE(&out_trace[1]);
        rr_full_snap_free(&full0);
        return st;
    }

    {
        const RrFullSnap *a = &out_snap[0], *b = &out_snap[1];
        static const char *const rnames[4] = {"routine_0", "routine_1", "routine_2", "routine_3"};
        bool fx_diff = a->has_fx != b->has_fx ||
                       (a->has_fx && (a->fx.n_resets != b->fx.n_resets || a->fx.n_reset_attrs != b->fx.n_reset_attrs ||
                                      a->fx.n_hits != b->fx.n_hits || a->fx.contact != b->fx.contact));
        diverge = a->snap.cur != b->snap.cur || !states_eq(&out_states[0], &out_states[1]) ||
                  a->snap.n_spawns != full0.snap.n_spawns || b->snap.n_spawns != full0.snap.n_spawns ||
                  !trace_eq(&out_trace[0], &out_trace[1]) || !intvec_eq(&a->uncounted, &b->uncounted) ||
                  !routine_run_val_eq(a->flash_tick, b->flash_tick) || a->stop_lo != b->stop_lo ||
                  a->stop_hi != b->stop_hi || fx_diff;
        for (int r = 0; r < 4 && !diverge; r++) {
            CalcSym rk = calc_sym(rnames[r]);
            CalcVal ra = calc_none(), rb = calc_none();
            calc_map_get(a->snap.fields, rk, &ra);
            calc_map_get(b->snap.fields, rk, &rb);
            if (!routine_run_val_eq(ra, rb)) diverge = true;
        }
        if (diverge) {
            char *clip = strip_clip(n->text, 60);
            bool dummy;
            rr_full_restore(m, &full0, vars);
            st = routine_run_truth(calc_none(), clip, &dummy);
            free(clip);
        } else {
            RrWork *f = m->fighter;
            rr_full_restore(m, a, vars);
            /* the shots' nlRand state (rrx_preview_rand): arms that drew it a different number of times leave it
             * unknown, so a later draw is refused rather than taken from one arm's count */
            if (m->fx && a->has_fx && b->has_fx && (a->fx.nl_next != b->fx.nl_next || a->fx.nl_lost != b->fx.nl_lost))
                m->fx->nl_random_lost = true;
            join_maps(f->fields, a->snap.fields, b->snap.fields, true, NULL);
            join_maps(f->local, a->snap.local, b->snap.local, false, NULL);
            join_maps(m->statics, a->snap.statics, b->snap.statics, true, NULL);
            join_maps(vars, a->snap.vars, b->snap.vars, true, calc_sym("$float"));
            if (a->had_floats || b->had_floats) {
                CalcMap *flts = calc_map_new();
                join_maps(flts, a->floats, b->floats, false, NULL);
                calc_map_free(f->floats);
                f->floats = flts;
            }
        }
    }

    rr_full_snap_free(&out_snap[0]);
    rr_full_snap_free(&out_snap[1]);
    VEC_FREE(&out_states[0]);
    VEC_FREE(&out_states[1]);
    VEC_FREE(&out_trace[0]);
    VEC_FREE(&out_trace[1]);
    rr_full_snap_free(&full0);
    return st;
}

typedef struct {
    RrSnap snap;
    RrRunStateVec states;
    RrSpawnVec spawns;
    RrTraceVec trace;
    CalcMap *fvals; /* m->main_float_vals of this path */
} MainOut;
typedef VEC(MainOut) MainOutVec;
typedef VEC(bool) BoolVec;
typedef VEC(BoolVec) BoolVecStack;

static void main_outs_free(MainOutVec *outs)
{
    for (size_t i = 0; i < outs->n; i++) {
        rr_snap_free(&outs->v[i].snap);
        VEC_FREE(&outs->v[i].states);
        VEC_FREE(&outs->v[i].spawns);
        VEC_FREE(&outs->v[i].trace);
        calc_map_free(outs->v[i].fvals);
    }
    VEC_FREE(outs);
}

static void todo_free(BoolVecStack *todo)
{
    for (size_t i = 0; i < todo->n; i++) VEC_FREE(&todo->v[i]);
    VEC_FREE(todo);
}

static RrStatus rr_main_paths(RrMachine *m, MainOutVec *outs)
{
    RrWork *f = m->fighter;
    RrSnap snap;
    BoolVecStack todo = {0};
    BoolVec init_dec = {0};
    RrStatus st = RS_OK;

    /* the shots' nlRand state (rrx_preview_rand) is not in snap: each path starts from the state before it, and paths
     * that end with different states leave it unknown */
    bool has_rng = m->fx != NULL, rng_lost0 = has_rng && m->fx->nl_random_lost, rng_end_set = false;
    bool rng_lost_end = rng_lost0;
    uint32_t rng0 = has_rng ? m->fx->nl_random_next : 0, rng_end = rng0;

    rr_snapshot(m, NULL, &snap);
    VEC_PUSH(&todo, init_dec);
    while (todo.n) {
        BoolVec dec = todo.v[--todo.n];
        CalcVal arg = routine_run_val_work(f);
        CalcVal dummy;
        rr_restore(m, &snap, NULL);
        if (has_rng && m->fx) {
            m->fx->nl_random_next = rng0;
            m->fx->nl_random_lost = rng_lost0;
        }
        m->decisions.n = 0;
        for (size_t i = 0; i < dec.n; i++) VEC_PUSH(&m->decisions, dec.v[i]);
        m->dpos = 0;
        calc_map_free(m->main_float_vals);
        m->main_float_vals = calc_map_new();
        st = routine_run_call(m, f, m->main, &arg, 1, &dummy);
        if (st == RS_FORK) {
            BoolVec d_false = {0}, d_true = {0};
            for (size_t i = 0; i < dec.n; i++) {
                VEC_PUSH(&d_false, dec.v[i]);
                VEC_PUSH(&d_true, dec.v[i]);
            }
            VEC_PUSH(&d_false, false);
            VEC_PUSH(&d_true, true);
            VEC_FREE(&dec);
            VEC_PUSH(&todo, d_false);
            VEC_PUSH(&todo, d_true);
            if (outs->n + todo.n > ROUTINE_RUN_MAX_MAIN_PATHS) {
                rr_restore(m, &snap, NULL);
                st = rr_unknown("the main routine has more than %d paths through values the run does not hold",
                                ROUTINE_RUN_MAX_MAIN_PATHS);
                break;
            }
            st = RS_OK;
            continue;
        }
        VEC_FREE(&dec);
        if (st == RS_UNKNOWN) {
            rr_restore(m, &snap, NULL);
            break;
        }
        if (st == RS_MOVE_END) {
            size_t taken = m->dpos;
            rr_restore(m, &snap, NULL);
            if (taken) {
                st = rr_unknown("a branch of the main routine on a value the run does not hold ends the move");
            }
            break;
        }
        if (st != RS_OK) {
            rr_restore(m, &snap, NULL);
            break;
        }
        {
            MainOut mo;
            memset(&mo, 0, sizeof mo);
            rr_snapshot(m, NULL, &mo.snap);
            for (size_t i = snap.n_states; i < m->states.n; i++) VEC_PUSH(&mo.states, m->states.v[i]);
            for (size_t i = snap.n_spawns; i < m->spawns.n; i++) VEC_PUSH(&mo.spawns, m->spawns.v[i]);
            for (size_t i = snap.n_trace; i < m->trace.n; i++) VEC_PUSH(&mo.trace, m->trace.v[i]);
            mo.fvals = m->main_float_vals;
            m->main_float_vals = NULL;
            VEC_PUSH(outs, mo);
            if (has_rng && m->fx) {
                if (!rng_end_set) {
                    rng_end = m->fx->nl_random_next;
                    rng_lost_end = m->fx->nl_random_lost;
                    rng_end_set = true;
                } else if (rng_end != m->fx->nl_random_next || rng_lost_end != m->fx->nl_random_lost) {
                    rng_lost_end = true;
                }
            }
        }
    }
    calc_map_free(m->main_float_vals);
    m->main_float_vals = NULL;
    if (st == RS_OK) rr_restore(m, &snap, NULL);
    if (has_rng && m->fx) {
        m->fx->nl_random_next = st == RS_OK ? rng_end : rng0;
        m->fx->nl_random_lost = st == RS_OK ? rng_lost_end : rng_lost0;
    }
    todo_free(&todo);
    rr_snap_free(&snap);
    return st;
}

static CalcMap *merge_main_maps(const MainOutVec *outs, int which, bool use_same)
{
    CalcMap *res = calc_map_new();
    for (size_t i = 0; i < outs->n; i++) {
        const CalcMap *src = which == 0 ? outs->v[i].snap.fields : which == 1 ? outs->v[i].snap.local : outs->v[i].snap.statics;
        size_t it = 0;
        CalcSym k;
        while (calc_map_next(src, &it, &k, NULL)) {
            CalcVal v0 = calc_none();
            bool agree = true;
            const CalcMap *m0 = which == 0 ? outs->v[0].snap.fields : which == 1 ? outs->v[0].snap.local : outs->v[0].snap.statics;
            if (calc_map_get(res, k, NULL)) continue;
            calc_map_get(m0, k, &v0);
            for (size_t j = 1; j < outs->n; j++) {
                const CalcMap *mj =
                    which == 0 ? outs->v[j].snap.fields : which == 1 ? outs->v[j].snap.local : outs->v[j].snap.statics;
                CalcVal vj = calc_none();
                calc_map_get(mj, k, &vj);
                if (!(use_same ? routine_run_val_same(vj, v0) : routine_run_val_eq(vj, v0))) {
                    agree = false;
                    break;
                }
            }
            calc_map_set(res, k, agree ? v0 : calc_none());
        }
    }
    return res;
}

static bool trace_has(const RrTraceVec *v, RrTraceRec r)
{
    for (size_t i = 0; i < v->n; i++) {
        if (v->v[i].tick == r.tick && v->v[i].func == r.func && v->v[i].line == r.line && v->v[i].field == r.field) return true;
    }
    return false;
}

/* The integer the fighter holds under name, as a field or a member of its tlocal struct; false when it holds none. */
static bool rr_main_held(const RrWork *f, CalcSym name, int64_t *out)
{
    CalcVal v;
    if (calc_set_has(f->poisoned, name)) return false;
    if (!(calc_map_get(f->fields, name, &v) || (f->local && calc_map_get(f->local, name, &v))) || v.kind != CV_INT)
        return false;
    *out = v.u.i;
    return true;
}

/* The main's write of k does not run on this frame: k has a guard (routine_run_main_const_guards) one of whose terms
 * the fighter holds false now, before the main runs. A term's member is read as the main would read it only when the
 * main writes it nowhere, or it is k itself, whose one write is the guarded one, after the test. Iceman's pl09_main
 * writes arm_flag = 0 only while arm_flag && !arm_hit_cnt (src/s_pl09.c:246); Ice Fist's fist_move sets arm_hit_cnt = 3
 * and arm_flag = 1 (src/s_pl09.c:1253-1254) and only the arm's hits count arm_hit_cnt down (src/shl09_04.c:99), so the
 * failed main leaves arm_flag at 1 and the buff (pls09_02_move, src/pls09_02.c:113) is followed. */
static bool rr_main_guard_false(const RrMachine *m, CalcSym k)
{
    const RrWork *f = m->fighter;
    for (size_t i = 0; i < m->main_guards.n; i++) {
        const RrMainGuard *g = &m->main_guards.v[i];
        if (g->name != k) continue;
        for (size_t j = 0; j < g->n; j++) {
            const RrMainGuardTerm *t = &g->t[j];
            CalcVal v;
            if (t->member != k && calc_set_has(m->main_writes, t->member)) continue;
            if (calc_set_has(f->poisoned, t->member)) continue;
            if (!calc_map_get(t->local ? f->local : f->fields, t->member, &v) || v.kind != CV_INT) continue;
            if (t->neg ? v.u.i != 0 : v.u.i == 0) return true;
        }
    }
    return false;
}

/* The character's main (TBL_MAIN, src/pl_main.c:233) failed in the run, which does not run it again: every frame from
 * now on the game runs it and the run does not know what it writes, so what it writes is unknown. Except a member the
 * main writes only with one integer constant K (routine_run_main_const_writes) that the fighter holds as K: whatever
 * path the main takes, the member is K after it (Silver Samurai's elem_cnt only sets elem = 0, src/s_pl2f.c:373-376;
 * Iceman's pl09_main only arm_flag = 0, src/s_pl09.c:246). It stays known while the run holds K there
 * (rr_main_failed_recheck). Preview only (main_consts); what would make it false is a write the lexical scan does not
 * see, as for main_writes itself (a pointer to the member, a memcpy). A member held as another value stays known too
 * while the guard of its one write is false (rr_main_guard_false). */
static void rr_main_failed_poison(RrMachine *m)
{
    RrWork *f = m->fighter;
    size_t it = 0;
    CalcSym k;
    while (calc_set_next(m->main_writes, &it, &k)) {
        CalcVal c;
        int64_t held;
        if (m->main_consts && calc_map_get(m->main_consts, k, &c) &&
            ((rr_main_held(f, k, &held) && held == c.u.i) || rr_main_guard_false(m, k)))
            calc_map_set(m->main_kept, k, c);
        else
            calc_set_add(f->poisoned, k);
    }
}

/* On each frame after the main failed, before the main would run: a kept member the fighter no longer holds as K (the
 * move wrote another value) becomes unknown, since the main may set it back to K on this frame or any later one, unless
 * the guard of its one write is false on this frame (rr_main_guard_false). */
static void rr_main_failed_recheck(RrMachine *m)
{
    RrWork *f = m->fighter;
    size_t it = 0;
    CalcSym k;
    CalcVal c;
    CalcMap *still;
    if (!m->main_kept || !calc_map_len(m->main_kept)) return;
    still = calc_map_new();
    while (calc_map_next(m->main_kept, &it, &k, &c)) {
        int64_t held;
        if ((rr_main_held(f, k, &held) && held == c.u.i) || rr_main_guard_false(m, k)) calc_map_set(still, k, c);
        else calc_set_add(f->poisoned, k);
    }
    calc_map_free(m->main_kept);
    m->main_kept = still;
}

RrStatus rr_run_main(RrMachine *m)
{
    RrWork *f = m->fighter;
    MainOutVec outs = {0};
    RrStatus st;
    if (m->main && m->main_failed) rr_main_failed_recheck(m);
    if (!m->main || m->main_failed) return RS_OK;
    m->join_unknown = true;
    calc_set_free(m->main_float_writes);
    m->main_float_writes = calc_set_new();

    st = rr_main_paths(m, &outs);
    if (st == RS_OK) {
        const MainOut *first = &outs.v[0];
        if (first->spawns.n) {
            st = rr_unknown("the main routine makes a shot");
        } else {
            for (size_t i = 1; i < outs.n; i++) {
                const MainOut *o = &outs.v[i];
                if (o->snap.cur != first->snap.cur || !states_eq(&o->states, &first->states) ||
                    !spawns_eq(&o->spawns, &first->spawns)) {
                    st = rr_unknown("a branch of the main routine on a value the run does not hold steps the animation");
                    break;
                }
            }
        }
        if (st == RS_OK) {
            CalcMap *fields = merge_main_maps(&outs, 0, true);
            CalcMap *local = merge_main_maps(&outs, 1, false);
            CalcMap *statics = merge_main_maps(&outs, 2, true);
            calc_map_free(f->fields);
            calc_map_free(f->local);
            calc_map_free(m->statics);
            f->fields = fields;
            f->local = local;
            f->cur = first->snap.cur;
            /* a fighter float every path of the main writes with the same float constant holds it after the main
             * (pl14_main's scale.x = 1.0f, src/s_pl14.c:383-387); any other float the main writes is unknown */
            size_t fit = 0;
            CalcSym fname;
            while (calc_set_next(m->main_float_writes, &fit, &fname)) {
                CalcVal v0 = calc_none();
                bool same = outs.n > 0;
                for (size_t i = 0; i < outs.n && same; i++) {
                    CalcVal vi;
                    if (!outs.v[i].fvals || !calc_map_get(outs.v[i].fvals, fname, &vi) || vi.kind != CV_F32) same = false;
                    else if (i == 0) v0 = vi;
                    else if (memcmp(&vi.u.f, &v0.u.f, sizeof vi.u.f) != 0) same = false;
                }
                if (same && rrf_fset(m, f, fname, v0) == RS_OK) calc_set_discard(f->poisoned, fname);
                else calc_set_add(f->poisoned, fname);
            }
            m->statics = statics;
            for (size_t i = 0; i < first->states.n; i++) VEC_PUSH(&m->states, first->states.v[i]);
            for (size_t i = 0; i < outs.n; i++) {
                for (size_t j = 0; j < outs.v[i].trace.n; j++) {
                    RrTraceRec tr = outs.v[i].trace.v[j];
                    if (!trace_has(&m->trace, tr)) VEC_PUSH(&m->trace, tr);
                }
            }
        }
    }
    main_outs_free(&outs);

    if (st == RS_UNKNOWN) {
        m->main_failed = util_xstrdup(routine_run_err.why ? routine_run_err.why : "");
        routine_run_err_clear();
        rr_main_failed_poison(m);
        st = RS_OK;
    } else if (st == RS_MOVE_END) {
        st = rr_unknown("the main routine %s ends the move", m->main);
    }
    m->join_unknown = false;
    m->decisions.n = 0;
    m->dpos = 0;
    return st;
}

static RrStatus rr_loop(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn)
{
    StrList parts = {0};
    const char *init = NULL, *cond = n->text, *step = NULL;
    char *cond_s = NULL, *step_s = NULL;
    int count = 0;
    RrStatus st = RS_OK;

    if (n->kind == CTK_FOR) {
        char *init_s;
        parts = rr_split_semicolons(n->text);
        if (parts.n != 3) {
            strlist_free(&parts);
            return rr_unknown("a for statement the run does not read");
        }
        init = parts.v[0];
        cond = parts.v[1];
        step = parts.v[2];
        init_s = util_py_strip(init);
        if (*init_s) st = rr_expr_stmt(m, init, vars, fn);
        free(init_s);
        if (st != RS_OK) {
            strlist_free(&parts);
            return st;
        }
    }
    cond_s = util_py_strip(cond);
    step_s = step ? util_py_strip(step) : NULL;

    for (;;) {
        if (n->kind != CTK_DO && *cond_s) { /* a do statement tests after its body only (below) */
            CalcVal cv;
            bool ok;
            char *clip;
            if ((st = routine_run_ev_text(m, cond, vars, fn, &cv)) != RS_OK) break;
            clip = strip_clip(cond, 60);
            st = rr_test(m, cv, clip, &ok);
            free(clip);
            if (st != RS_OK) break;
            if (!ok) break;
        }
        count++;
        if (count > 100000) {
            st = rr_unknown("a loop that does not end");
            break;
        }
        st = rr_exec_node(m, n->a, vars, fn);
        if (st == RS_BREAK) {
            st = RS_OK;
            break;
        }
        if (st == RS_CONTINUE) st = RS_OK;
        else if (st != RS_OK) break;

        if (n->kind == CTK_DO) {
            CalcVal cv;
            bool ok;
            char *clip;
            if ((st = routine_run_ev_text(m, cond, vars, fn, &cv)) != RS_OK) break;
            clip = strip_clip(cond, 60);
            st = rr_test(m, cv, clip, &ok);
            free(clip);
            if (st != RS_OK) break;
            if (!ok) break;
        }
        if (step && step_s && *step_s) {
            CalcVal dummy;
            if ((st = routine_run_ev_text(m, step, vars, fn, &dummy)) != RS_OK) break;
        }
    }

    free(cond_s);
    free(step_s);
    strlist_free(&parts);
    return st;
}

static RrStatus rr_switch(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn)
{
    CalcVal v;
    RrStatus st = routine_run_ev_text(m, n->text, vars, fn, &v);
    const CtNode *body;
    bool has_start = false;
    size_t start = 0;
    if (st != RS_OK) return st;
    if (v.kind != CV_INT) {
        char *clip = strip_clip(n->text, 50);
        st = rr_unknown("a switch on a value the run does not hold: %s", clip);
        free(clip);
        return st;
    }
    body = n->a;
    if (!body || body->kind != CTK_BLOCK) return rr_unknown("a switch without a block");
    for (size_t i = 0; i < body->items.n; i++) {
        const CtNode *it = body->items.v[i];
        if (it->kind == CTK_CASE) {
            int64_t cv;
            if ((st = rr_ev_int(m, it->text, vars, fn, &cv)) != RS_OK) return st;
            if (cv == v.u.i) {
                has_start = true;
                start = i;
                break;
            }
        }
    }
    if (!has_start) {
        for (size_t i = 0; i < body->items.n; i++) {
            if (body->items.v[i]->kind == CTK_DEFAULT) {
                has_start = true;
                start = i;
                break;
            }
        }
    }
    if (!has_start) return RS_OK;
    for (size_t i = start; i < body->items.n; i++) {
        st = rr_exec_node(m, body->items.v[i], vars, fn);
        if (st == RS_BREAK) return RS_OK;
        if (st != RS_OK) return st;
    }
    return RS_OK;
}

static RrStatus rr_exec(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn)
{
    RrStatus st;
    switch (n->kind) {
    case CTK_BLOCK:
        for (size_t i = 0; i < n->items.n; i++) {
            if ((st = rr_exec_node(m, n->items.v[i], vars, fn)) != RS_OK) return st;
        }
        return RS_OK;
    case CTK_EXPR: return rr_expr_stmt(m, n->text, vars, fn);
    case CTK_IF: {
        CalcVal v;
        bool in_effect, cond;
        char *clip;
        if ((st = routine_run_ev_text(m, n->text, vars, fn, &v)) != RS_OK) return st;
        in_effect = m->fx && m->fx_ops && m->fx_ops->in_effect(m);
        if (v.kind == CV_NONE && !m->join_unknown && !in_effect && m->branch_depth < 2 &&
            !m->preview_throw_target) {
            return rr_exec_unknown_if(m, n, vars, fn);
        }
        clip = strip_clip(n->text, 60);
        st = rr_test(m, v, clip, &cond);
        free(clip);
        if (st != RS_OK) return st;
        if (cond) return rr_exec_node(m, n->a, vars, fn);
        if (n->b) return rr_exec_node(m, n->b, vars, fn);
        return RS_OK;
    }
    case CTK_WHILE:
    case CTK_DO:
    case CTK_FOR: return rr_loop(m, n, vars, fn);
    case CTK_SWITCH: return rr_switch(m, n, vars, fn);
    case CTK_BREAK: return RS_BREAK;
    case CTK_CONTINUE: return RS_CONTINUE;
    case CTK_GOTO:
        if (!m->preview) return rr_unknown("a goto statement");
        m->jump_label = calc_sym(n->text);
        return RS_GOTO;
    case CTK_RETURN: {
        char *s = util_py_strip(n->text);
        if (*s) {
            free(s);
            /* A nested call consumes m->ret. Evaluating directly into it
             * loses the result of return helper() (including table calls).
             * Keep the strict generator's historical behavior for parity. */
            if (m->preview) {
                CalcVal value;
                if ((st = routine_run_ev_text(m, n->text, vars, fn, &value)) != RS_OK) return st;
                m->ret = value;
            } else if ((st = routine_run_ev_text(m, n->text, vars, fn, &m->ret)) != RS_OK) return st;
        } else {
            free(s);
            m->ret = calc_none();
        }
        return RS_RETURN;
    }
    case CTK_CASE:
    case CTK_DEFAULT:
    case CTK_EMPTY:
    case CTK_LABEL: return RS_OK;
    default: return rr_unknown("a %s statement", code_timing_kind_name(n->kind));
    }
}

static RrStatus rr_exec_node(RrMachine *m, const CtNode *n, CalcMap *vars, const CFunc *fn)
{
    RrStatus st;
    m->steps++;
    if (m->steps > ROUTINE_RUN_MAX_STEPS) return rr_unknown("too many statements");
    m->cur_func = calc_sym(fn->name);
    m->cur_line = (int32_t)n->line;
    st = rr_exec(m, n, vars, fn);
    if (st == RS_UNKNOWN && !routine_run_err.has_where) {
        routine_run_err.has_where = true;
        routine_run_err.where_func = calc_sym(fn->name);
        routine_run_err.where_line = (int)n->line;
    }
    return st;
}

/* &name of an automatic VEC2 (src/pls10_07.c:56-58,77-84 ofs = &ofs_buf): the pointer holds one object that every
 * write through it changes in place (routine_run_float_eval.c fe_store). Reads of the local's own name are unknown
 * from then on: the run does not follow two names of one place. Any other value is its own address, as before. */
CalcVal rr_vec_cell_addr(RrMachine *m, CalcMap *vars, CalcSym name, CalcVal v)
{
    if (v.kind != CV_SCRATCH || !v.u.scratch->cell || !v.u.scratch->vector || v.u.scratch->addressed) return v;
    RrScratch *cell = routine_run_scratch_new(m->arena);
    cell->vector = cell->cell = cell->addressed = true;
    memcpy(cell->xyz, v.u.scratch->xyz, sizeof cell->xyz);
    calc_map_set(vars, name, routine_run_val_scratch(routine_run_scratch_new(m->arena)));
    return routine_run_val_scratch(cell);
}
