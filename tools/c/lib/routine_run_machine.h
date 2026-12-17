/* routine_run_machine: struct RrMachine, the machine a run is made on (Part 3). routine_run.h declares the type
 * (`typedef struct RrMachine RrMachine;`) and holds everything else; only a file that reads or writes a member includes this
 * header, so a field added for one scenario recompiles those files and not every file that uses the result types, the
 * hooks and the entry points. routine_run_priv.h names RrMachine * only and does not include it. */
#ifndef MVC2TOOLS_ROUTINE_RUN_MACHINE_H
#define MVC2TOOLS_ROUTINE_RUN_MACHINE_H

#include "routine_run.h"

/* Machine: the members of Machine.__init__ in its order, then the ones the stages and the C add. */
struct RrMachine {
    const StrMap *file_defs; /* name -> const char * (file_defines) */
    VEC(bool) decisions;
    size_t dpos;
    const StrMap *funcs; /* name -> const CFunc *; rrx._in_file swaps it */
    bool presses;
    bool has_held_switch;
    uint16_t held_switch;
    bool preview;
    bool preview_normal_step; /* set only around the original normal dispatcher */
    bool preview_fresh_main; /* reviewed first attack after round initialization */
    const char *preview_source_root; /* borrowed for the duration of the run */
    bool preview_jump;   /* representative unboosted normal jump */
    bool preview_stationary_rival; /* reviewed first standing normal from round positions */
    float preview_start_x, preview_rival_x;
    float preview_jump_lo, preview_jump_hi;
    unsigned preview_range; /* 0 unknown, 1 within range, 2 beyond range; normal entry only */
    bool preview_range_used;
    unsigned preview_wall_action; /* no new button edge after accepted wall command */
    bool preview_corner_whiff;
    bool preview_drill_cmd; /* s_pl39.c:drill_ck neutral HP+LK; only with preview_corner_whiff */
    unsigned preview_giant; /* s_pl14.c:enou_atck_ck, installed giant: 1 LP, 2 HP, 3 K */
    float preview_corner_eye_x;
    bool preview_dynamic_camera;
    unsigned preview_camera_y_mode, preview_camera_stop_y_mode;
    float preview_camera_eye_y, preview_camera_self_top, preview_camera_rival_top;
    /* Ordinary preview fight camera (src/scr.c:309-368, 461-474, 842-890, 1069-1085). */
    bool preview_cam_x_ok, preview_cam_y_ok, preview_cam_fixed;
    /* the camera x was lost because scr_x_normal's fighter pos.x is unknown (rrx_preview_cam_step); the shot tail
     * reads it to name the cause (rrx_tail_note) */
    bool preview_cam_x_lost_pos;
    float preview_cam_eye_x, preview_cam_goal_x, preview_cam_rival_x;
    /* the opponent standing still at its round-start place (pos.x preview_cam_rival_x, pos.y and ground_y 0), the
     * fighter's target_w as a shot reads it; every other field unknown. NULL until a shot reads target_w. */
    RrWork *preview_still_rival;
    /* the still opponent's two partners as a shot reads them through pl_work (rrv_pl_work_elem): be_flag 0, every other
     * field unknown. NULL until read. */
    RrWork *preview_still_rival_partner[2];
    float preview_cam_eye_y, preview_cam_self_top;
    unsigned preview_cam_x_mode, preview_cam_y_mode;
    /* A ground throw under the ordinary camera: side 1's point is the held target (src/scr.c:637-638), whose x and
     * height the camera follows each frame; preview_cam_rival_top is its DOT_Y(size_top) (src/pl_sub.c:377). */
    bool preview_cam_throw;
    float preview_cam_rival_top;
    /* The screen quake under the ordinary camera (src/scr.c:286-302,1136-1179): scr_work.quake_level and quake_flag
     * as the run wrote them (0 at the start, src/hit_work.c:20), and scr_quake_0's quake_on, timer, dir, quake_size
     * and step. A quake starts only on a write of quake_flag, which resets quake_on (src/scr.c:1141-1144).
     * quake_on is a file static no round start resets (src/scr.c:302), so it is known only after that reset. */
    int64_t preview_quake_level, preview_quake_flag;
    bool preview_quake_on, preview_quake_known;
    int32_t preview_quake_timer, preview_quake_dir;
    float preview_quake_size, preview_quake_step;
    FdPlDatCharData *preview_camera_rival_data;
    size_t preview_camera_rival_last;
    RrWork *preview_wall_target; /* non-boss target identity only; no geometry */
    RrWork *preview_combo_target; /* ordinary blocking rival, no geometry */
    RrWork *preview_hop_target; /* hop kick's target catch-inhibit timer */
    RrWork *preview_heal_partner; /* stationary living point teammate in Jill's heal assist */
    FdPlDatCharData *preview_heal_data; /* owned by the arena */
    struct RrGrav *grav; /* Magneto's Hyper Grav scenario (routine_run_grav.c); NULL elsewhere */
    struct RrBee *bee;   /* Cammy's Killer Bee Assault scenario (routine_run_bee.c); NULL elsewhere */
    bool preview_heal_applied;
    FdPlDatCharData *preview_lunch_rival_data;
    size_t preview_lunch_rival_last;
    struct RrMaximum *maximum; /* routine_run_maximum.c: Maximum Spider's connecting route, else NULL */
    RrWork *preview_lunch_works[41];
    size_t preview_lunch_count;
    struct RrCoil *preview_coil; /* routine_run_coil.c: Carbonadium Coil capture scenario */
    RrWork *preview_throw_target;
    const FdPlDatCharData *preview_throw_data;
    const uint8_t *preview_throw_grips; /* Ryu's 128 eight-byte DAT grip records */
    bool preview_throw_released;
    bool preview_throw_wall_running;
    int preview_throw_wall_dist;
    int64_t preview_throw_release_type, preview_throw_release_atck;
    int64_t preview_throw_damage_bound;
    bool preview_throw_air;
    bool preview_throw_crouch;
    unsigned preview_throw_command;
    unsigned preview_throw_renda;
    bool preview_assist; /* partner input is released */
    bool end_air;        /* the move ended in pl_jump_ret, pl_jump_ret2 or pl_sjump_ret (rr_c_end_air) */
    bool end_act_held;   /* and end_act is the act_st that call gave the fighter (rr_c_end_air) */
    int64_t end_act;
    bool end_ground;     /* the move ended in pl_stand_ret or pl_stop_stand_ret, called by the fighter's own code (rr_c_end) */
    int8_t end_air_call; /* the air end call the fighter's own code made (RR_END_JUMP_RET ...), 0 for none */
    bool end_land;       /* the move ended at the fighter's own pl_land_set( pl_w ) (c_land_set, routine_run_float_eval.c) */
    bool preview_assist_init; /* executing the actual assist selection routine */
    bool preview_release_after_command;
    CalcSym main;        /* NULL for None */
    CalcSet *main_writes;
    char *main_failed;   /* NULL for None; malloc'ed */
    CalcMap *main_consts; /* routine_run_main_const_writes of the main (preview only, else NULL) */
    CalcMap *main_kept;   /* the names of main_consts a failed main left known (rr_main_failed_keep), with their K */
    RrMainGuardVec main_guards; /* routine_run_main_const_guards of the main (preview only) */
    bool join_unknown;
    StrMap *pending;     /* field -> StrList * (see the top of this header) */
    const StrMap *tables; /* name -> const CTable * */
    const StrMap *consts; /* name -> SmapVal.i; rrx._in_file swaps it */
    const FdPlDatCharData *data;
    CalcMap *statics;
    CalcVal freeze;      /* an int or None */
    RrHooks *hooks;
    const StrMap *int_tables; /* name -> const CItem * (a list) */
    RrWork *fighter;
    int8_t airborne;     /* -1 None, 0 False, 1 True */
    CalcSym entry;
    VEC(RrWork *) works;
    int32_t tick;
    RrTraceVec trace;
    RrIntVec uncounted;
    RrSpawnVec spawns;
    StrMap inert_memo;   /* name -> SmapVal.i 0 or 1 */
    VEC(RrWork *) spawned;
    RrRunStateVec states;
    RrRunTickVec ticks;
    RrRunTickVec freeze_ticks;
    RrStepperVec steppers; /* (tick, routine) of each pl_char_move of the fighter by its move's routines */
    bool shot_anim;        /* a shot wrote the fighter's cg_ctr or set or stepped its animation (rr_shot_anim_of_fighter) */
    RrIntVec hit_reads;    /* the ticks on which a routine reads the fighter's hit_flag */
    bool has_guard;        /* guard: (hit tick, hit stop) of the guarded pass; has_guard false is None */
    int32_t guard_tick, guard_stop;
    int32_t stop_lo, stop_hi; /* stop_window, (0, -1) at start */
    CalcVal flash_tick;    /* an int or None */
    CalcSym cur_func;
    CalcSym jump_label;
    int32_t cur_line;
    int64_t steps;
    int32_t depth;
    RrVsSys *vs, *scr;
    CalcSet *expanding;
    StrMap ftabs, itabs;   /* see the top of this header */
    int32_t branch_depth;
    bool freeze_stepped;
    CalcSet *main_float_writes;
    /* the current path of the main routine: each fighter float it writes -> the float constant it wrote last, or
     * none for any other value (rr_run_main keeps a write every path makes with the same constant) */
    CalcMap *main_float_vals;
    /* added by the stages and the C */
    CalcArena *arena;      /* the run's small objects (Part 5) */
    CalcVal ret;           /* the value of RS_RETURN */
    RrMovedVec moved;      /* routine_run_float's m.__dict__["moved"]; empty at start */
    struct RrxFx *fx;      /* m._fx: NULL until FX makes it */
    const RrFxOps *fx_ops; /* set by FX together with fx */
    RrCountdownVec countdowns;
};

#endif
