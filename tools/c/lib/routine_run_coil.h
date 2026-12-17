/* routine_run_coil: Omega Red's Carbonadium Coil capture scenario.
 * Ryu at the ordinary round-opening X — standing, or performing his vertical
 * jump (victim_jump = 1, routine_run_coil_jump.c) — is struck by the live coil
 * head (shl30_01), then captured, drained, thrown and released through the
 * game's own routines (src/shl30_01.c, src/s_pl30.c, src/hit.c, src/pl_dmg.c).
 * Every value outside the interpreter is read from source or the DAT. */
#ifndef MVC2TOOLS_ROUTINE_RUN_COIL_H
#define MVC2TOOLS_ROUTINE_RUN_COIL_H

#include <stdbool.h>
#include <stdint.h>

#include "routine_run.h"

/* What the captured run did; filled by a successful run only. Ticks are the
 * run's 1-based ticks, -1 when the event did not happen. */
typedef struct RrCoilTrace {
    int32_t contact_tick;  /* hit check that registered the head on Ryu */
    int32_t capture_tick;  /* shl30_01_hit: head enters its hold */
    int32_t drain_tick;    /* first drain_set */
    int32_t throw_tick;    /* first throw_set */
    int32_t release_tick;  /* victim's catch_type leaves 0 */
    int64_t release_type;  /* victim catch_type at release */
    int64_t damage;        /* contact damage */
    int64_t hit_stop;      /* contact hit stop */
    int hp_events, meter_events;
    int32_t slam_tick;     /* shl30_01_catch_hold: the kept button slams the victim and re-enters the hold */
    int64_t slam_damage;
    int64_t omega_vital, omega_red, omega_gauge, omega_level;
    int64_t victim_vital, victim_red, victim_gauge, victim_level; /* vitality: at the release */
} RrCoilTrace;

/* The explicit success scenario. Ticks are relative to Omega's first
 * coil_hold tick (0 = that tick); -1 for none. The assist ignores input. */
typedef struct RrCoilScenario {
    int32_t punch_at, kick_at, throw_at;
    uint16_t throw_lever;          /* stick held with the throw's punch press */
    bool throw_kick;               /* the throw's button is a kick, not a punch (coil_hold, s_pl30.c:1265-1267) */
    int32_t chain_at;              /* a second stick-and-button press during the throw (shl30_01_catch_set) */
    uint16_t chain_lever;
    bool chain_kick;
    int32_t victim_dx;             /* Ryu's X in dots in front of Omega; 0: the other round-opening X (ground only) */
    int32_t victim_jump;           /* 0: Ryu stands; 1: his vertical jump (the air-victim rows) */
    int32_t victim_jump_at;        /* the tick, relative to the coil's first tick (0), Ryu's jump starts on */
    int64_t omega_vital, omega_red, omega_gauge, omega_level;
    int64_t victim_vital, victim_red, victim_gauge, victim_level;
    bool no_ko;                    /* victim no_ko_flag */
    bool double_gauge;             /* gauge_double for both sides */
    RrCoilTrace *trace;            /* optional out */
    const uint8_t *grips;          /* Omega's DAT part 3: 128 grip records of 8 bytes (catch_pos_tbl) */
} RrCoilScenario;

/* The scenario's defaults: full health and empty gauges, no input. */
RrCoilScenario rr_coil_scenario_default(void);

RrStatus rr_coil_setup(RrMachine *m, const RrRunOpts *opts, const char *entry);
/* After the effects walk of an unstopped tick (hit.c's hit check order). */
RrStatus rr_coil_contact(RrMachine *m);
/* Omega's pl_wall_ck after his routine or hit stop (pl_main.c:275). */
RrStatus rr_coil_after_main(RrMachine *m);
RrStatus rr_coil_end_tick(RrMachine *m);
/* The captured Ryu's own tick (pl_main, pl_caught), after Omega's. */
RrStatus rr_coil_victim_tick(RrMachine *m);
/* Omega is in PL_CATCH (pl_main's hit-stop branch sets catch_flag then). */
bool rr_coil_omega_catches(RrMachine *m);
/* Omega's scripted input after the capture; true when it answered. */
bool rr_coil_input(RrMachine *m, RrWork *w, const char *name, CalcVal *out, RrStatus *st);
/* hit_flag, catch_flag and hit_box_no of the three works of the capture. */
bool rr_coil_engine_read(RrMachine *m, RrWork *w, const char *name, CalcVal *out);
/* The engine routines of the capture (pl_act.c, pl_dm.c, pl_dmg.c, pl_sub.c). */
bool rr_coil_claims(RrMachine *m, const char *name);
RrStatus rr_coil_call(RrMachine *m, const char *name, const CalcVal *args, size_t n, CalcVal *out);
/* A pointer the head keeps in its local work; true when it was stored. */
bool rr_coil_local_set(RrMachine *m, RrWork *owner, const char *name, CalcVal v);
/* Wraps a store to a typed automatic variable of the capture's routines. */
void rr_coil_auto_wrap(RrMachine *m, const char *func, const char *name, CalcVal *v);
/* shl30_01_tbl_e[idx].field (an anonymous struct table). */
RrStatus rr_coil_tbl_e(RrMachine *m, CalcVal idx, const char *field, CalcVal *out);
/* &lw->timer of the head and its dereference by the drain parts. */
bool rr_coil_timer_addr(RrMachine *m, CalcVal base, CalcVal *out);
bool rr_coil_timer_deref(RrMachine *m, CalcVal p, CalcVal *out);
/* pls30_00_move, whose record-typed local the interpreter cannot declare. */
RrStatus rr_coil_pls30_00_move(RrMachine *m, const CalcVal *args, size_t n, CalcVal *out);
/* shl30_01_head_throw_set / shl30_01_head_throw (shl30_01.c:810-832): the
   throw chain, whose routines declare the file's SHL30_01_DATA records. */
RrStatus rr_coil_throw(RrMachine *m, const char *name, const CalcVal *args, size_t n, CalcVal *out);
/* coil_turn puts the kept stick in pl_sw_new (s_pl30.c:1288, 1496); true when taken. */
bool rr_coil_key_set(RrMachine *m, RrWork *w, const char *name, CalcVal v);
/* End of run: refuses a run without the full capture, and fills the trace. */
RrStatus rr_coil_finish(RrMachine *m);

#endif
