/* routine_run_bee: Cammy's Killer Bee Assault (src/s_pl24.c sp_killerbee) through its real hit route: the dives hit
 * a living, neutral, standing Ryu at round-opening separation, juggle him, the fifth hit catches him, he is held,
 * slammed and released, and Cammy hops back and recovers.
 *
 * Everything here is scoped to character 0x24 and the move sp_killerbee, and is reached only when m->bee is set. The
 * opponent is modeled natively (the engine's own player code for him is not interpreted): his hit stop, the knock-up
 * (pl_dmg.c dm_blow_set, pl_dm.c dm_buttobi_move), the capture (pl_act.c pl_sp_catch_set, pl_dm.c catch_pos_set), the
 * slam (pl_main.c caught_slam) and the fight camera (scr.c) that Cammy's routine reads every pass. */
#ifndef MVC2TOOLS_ROUTINE_RUN_BEE_H
#define MVC2TOOLS_ROUTINE_RUN_BEE_H

#include "routine_run.h"

/* The scenario guard: character 0x24, a fresh round-opening ground entry of sp_killerbee with a known facing. */
bool rr_bee_scenario(const RrRunOpts *opts, const FdPlDatCharData *data, const char *entry);

/* Builds m->bee and the rival, places both works. RS_UNKNOWN with the reason when the DAT or the source tables do not
 * supply what the scenario needs. */
RrStatus rr_bee_setup(RrMachine *m, const RrRunOpts *opts, const char *entry);

/* scr_work.eye[0].x and scr_work.center_y as the previous pass's scr_move left them (src/scr.c:1451-1457). */
float rr_bee_eye_x(const RrMachine *m);
float rr_bee_center_y(const RrMachine *m);

/* The engine calls of sp_killerbee the generic machine has no model for. *handled is false when the call is not one. */
RrStatus rr_bee_call(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);

/* The engine-field reads of the fighter and the rival the generic work reads cannot give. */
RrStatus rr_bee_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out, bool *handled);

/* One pass (src/all_move.c:15-53, src/pl_tag.c:184-223): before the fighter's routine (the rival moves first on the
 * passes pl_list_set puts his side first), and after it (the fighter's wall check, the rival's move, the push, the
 * camera, the hit check). stopped: the fighter spent the pass in hit stop. */
RrStatus rr_bee_before(RrMachine *m, int32_t t);
RrStatus rr_bee_after(RrMachine *m, int32_t t, bool stopped);

/* The fighter's move returned on tick end: the route must be complete. */
RrStatus rr_bee_end(RrMachine *m, int32_t end);

void rr_bee_result(const RrMachine *m, RrBeeFacts *out);

/* Tests only: which side pl_list_set puts first on the move's first pass (0: the fighter's). Applies to the next run. */
void rr_bee_parity_set(int parity);
/* Tests only: the values the next run's first n (at most 8) Rnd() calls return; after them, and by default, Rnd() is
 * the preview's fixed 1 (routine_run_machine.c). */
void rr_bee_rnd_set(const int *seq, int n);

#endif
