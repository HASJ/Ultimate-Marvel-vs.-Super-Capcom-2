/* routine_run_grav: Magneto's Hyper Grav (src/shl2c_03.c, src/s_pl2c.c sp_grav) through the real capture:
 * the four staggered magnets register for the hit check, a registered magnet that overlaps the opponent's
 * body boxes hits him (hit.c), the opponent takes the damage and is caught (pl_act.c pl_ef_catch_set), is
 * held and dragged with the aim refreshed every fifth pass (catch_pos_set), is released, and all four magnet
 * flags and every effect work are cleared.
 *
 * Everything here is scoped to character 0x2c, the move sp_grav (special 1) or its assist entry pl2c_sp_atck
 * (assist personal 1, special 1), and is reached only when m->grav is set. The opponent is a living, neutral,
 * standing Ryu with his real idle body boxes (the explicit scenario input of rr_grav_setup).
 *
 * Unmodeled victim side (the throw model's precedent, routine_run_throw.c rr_ground_throw_damage): hit marks,
 * the hit sound and voice, combo scaling and the damage bookkeeping (poisoned), the victim's reaction pose and
 * animation clock, hit-stop (the hit data 0x33 and 0x3b give 0), the victim's wall push beyond +-270. */
#ifndef MVC2TOOLS_ROUTINE_RUN_GRAV_H
#define MVC2TOOLS_ROUTINE_RUN_GRAV_H

#include "routine_run.h"
#include "routine_run_effects.h"

/* The scenario guard: character 0x2c, a fresh round-opening human special entry (sp_grav, special 1) or the
 * assist entry (pl2c_sp_assist, personal 1, special 1) with a known facing. */
bool rr_grav_scenario(const RrRunOpts *opts, const FdPlDatCharData *data, const char *entry);

/* Builds m->grav, the rival and the (assist) point partner, places the works. RS_UNKNOWN with the reason when
 * the DAT or the source tables do not supply what the scenario needs. */
RrStatus rr_grav_setup(RrMachine *m, const RrRunOpts *opts, const char *entry);

/* The engine calls of shl2c_03 that the generic machine has no model for: pl_sp_catch_ck, pl_ef_catch_set,
 * hold_renda_set, hold_renda_ck, catch_pos_set, scr_in_x_ck of a magnet, pls2c_01's ground sprite, and the
 * shl2c_03 table reads. *handled is false when the call is not Hyper Grav's. */
RrStatus rr_grav_call(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);

/* vs_sys_work.team_w[side][0] for shl2c_03_hold: the fighter (special) or Ryu, the point (assist). */
RrStatus rr_grav_team_point(RrMachine *m, const CalcVal *side, CalcVal *out);

/* &pl_work[ew->work3] for shl2c_03_fly: work3 holds the work number of the fighter's target, which in the scenario is
 * always the opponent (nobody counter-tags). */
RrStatus rr_grav_pl_work(RrMachine *m, const CalcVal *index, CalcVal *out);

/* The engine-field reads (hit_flag, hit_box_no, target_w) the generic work reads cannot give: *handled is false when
 * the read is not Hyper Grav's. */
RrStatus rr_grav_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out, bool *handled);

/* The end of one effect pass (rrx_frame): observe the magnets, then the hit pass. */
RrStatus rr_grav_frame(RrMachine *m, RrxFx *fx, bool stopped);

/* The fighter's move returned at tick end: run the surviving magnets to Push_work, up to limit. */
RrStatus rr_grav_tail(RrMachine *m, int32_t end, int32_t limit);

/* The facts for the result; the fighter's end tick is recorded by rr_grav_tail. */
void rr_grav_result(const RrMachine *m, RrGravFacts *out);

/* The scenario inputs, for the report and the tests. */
int rr_grav_level(const RrMachine *m);

#endif
