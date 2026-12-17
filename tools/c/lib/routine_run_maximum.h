/* routine_run_maximum: Spider-Man's hyper Maximum Spider (character 0x0c, src/s_pl0c.c:1984-2493 sp_maximum,
 * src/dm00_05.c) through its connecting route: the neutral homing dashes strike a living, standing Ryu, juggle him,
 * the last dash (hit data 93) sends him off the screen, and the move ends where the game ends it.
 *
 * Everything here is reached only when m->maximum is set, and rr_maximum_setup sets it only for character 0x0c, the
 * entry sp_maximum, a fresh round-opening point-fighter preview with neutral input. The UP-held first dash (the tested
 * miss alternate) never sets it.
 *
 * Scenario inputs (explicit; see rr_maximum_setup): round-opening positions (+-128 dots, pl_data_tbl.c:150-152), the
 * camera at the middle (eye x 0, eye y 95), the opponent a neutral Ryu with full health who does not guard, and which
 * side pl_list_set (src/pl_tag.c:268) moves first on the move's first tick (rr_maximum_parity).
 *
 * Unmodeled on the victim's side (ruling 2 of handoff/answer-spider.md; the throw model's precedent): hit marks, hit
 * and landing sounds, voices, wall and landing dust, colours, vibration, the score, the gauge, combo damage scaling
 * (the health kept is 144 minus the plain hit-data damage, a floor of the real value). */
#ifndef MVC2TOOLS_ROUTINE_RUN_MAXIMUM_H
#define MVC2TOOLS_ROUTINE_RUN_MAXIMUM_H

#include "routine_run.h"
#include "routine_run_effects.h"

/* Which side pl_list_set puts first on the move's first tick: 0 the fighter (even game_timer0, the scenario default),
 * 1 the opponent. A scenario input; the tests run both. */
extern int rr_maximum_parity;

/* The tested alternate, never the row: UP held after activation steers the first dash over the opponent at the stage
 * end (the miss route). move_preview.c reads it when it builds the row's scenario; the connecting model stays off. */
extern bool rr_maximum_up_alternate;

/* The scenario guard: character 0x0c, sp_maximum, point fighter, fresh entry, neutral input, known facing. */
bool rr_maximum_scenario(const RrRunOpts *opts, const FdPlDatCharData *data, const char *entry, bool neutral_input);

/* Builds m->maximum on top of the camera route's works (m->preview_wall_target is the opponent). */
RrStatus rr_maximum_setup(RrMachine *m, const RrRunOpts *opts);

/* Start of a tick, before the fighter's hit stop test: the flash's end (hyper_ef.c:84-99), the opponent's move when
 * his side is first, and the fighter's pl_stage_end_ck (pl_main.c:233). RS_MOVE_END when that check ends the move. */
RrStatus rr_maximum_before(RrMachine *m, int32_t tick);

/* The fighter's hit stop (pl_main.c:239-246): *stopped is true when this tick is one. */
RrStatus rr_maximum_hit_stop(RrMachine *m, bool *stopped);

/* pl_main.c:273: the fighter's wall check is skipped while the opponent flies off the screen. */
bool rr_maximum_skips_wall(const RrMachine *m, bool stopped);

/* After the fighter's move and wall check: the opponent's move when his side is second, then pl_push_ck. */
RrStatus rr_maximum_after(RrMachine *m, int32_t tick, bool stopped);

/* scr_move of this frame (src/scr.c): replaces the camera route's fixed-x camera. flash is a frame of the stop. */
RrStatus rr_maximum_camera(RrMachine *m, bool flash);

/* hit_ck0 of this frame (src/hit.c), after the effect lists. */
RrStatus rr_maximum_hits(RrMachine *m, bool flash);

/* The move returned at tick end: the route must be the connecting one, with its work cleaned up. */
RrStatus rr_maximum_finish(RrMachine *m, int32_t end);

void rr_maximum_result(const RrMachine *m, RrMaximumFacts *out);

#endif
