/* The pushblock's guard-back and the PBGC (pl_pbgc.c): what the guard acts and pl_move_fight in pl_main.c call, and what the
   PBGC bar (ef12_bar.c) reads. */
#ifndef PL_PBGC_H
#define PL_PBGC_H

/* PBGC (guard_back_tick): the first action the fighter starts in PBGC_WINDOW updates, the push's last one and those
   after it, gets PBGC_INV frames, from its own first one, in which nothing can hit or throw it (the user, 2026-12-15) */
#define PBGC_WINDOW	10
#define PBGC_INV	6
#define PBGC_PUSH	28	/* the push's updates, its last one included (act_guard_back's table, act_air_guard_back's count) */

extern void guard_back_start( PLAYER_WORK *pl_w );
extern void guard_back_tick( PLAYER_WORK *pl_w, Uint8 end );
extern void guard_back_push( PLAYER_WORK *pl_w, Float x );
extern int pbgc_action_ck( const PLAYER_WORK *pl_w );
extern Uint8 pl_pbgc_frames_get( const PLAYER_WORK *pl_w, Uint8 *wait );
extern int pl_pbgc_bar_get( const PLAYER_WORK *pl_w, Float *fill );
#ifdef HOST_PORT
extern int pl_pb_trace_on( void );
#endif

#endif
