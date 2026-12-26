/* The mod's hop, dash and walk rules: the ready dash and slide, the hop and its cooldown, the air dash limit and speeds. */
#ifndef PL_HOP_H
#define PL_HOP_H

extern void pl_ready_dash_ck( PLAYER_WORK *pl_w );
extern void pl_dash_slide_move( PLAYER_WORK *pl_w );
extern void pl_hop_ck( PLAYER_WORK *pl_w );
extern void pl_hop_cool_ck( PLAYER_WORK *pl_w );
extern void pl_hop_lock_set( PLAYER_WORK *pl_w );
extern Uint8 pl_dash_sw_ck( PLAYER_WORK *pl_w );
extern Uint8 pl_dash_button_ck( PLAYER_WORK *pl_w );
extern int pl27_dash_first( PLAYER_WORK *pl_w );
extern Uint8 pl_air_dash_max( const PLAYER_WORK *pl_w );	/* the air dashes a jump allows */
extern void pl_air_jump_spd_set( PLAYER_WORK *pl_w );
extern Float pl_walk_spd_get( const PLAYER_WORK *pl_w, int back );
#ifdef HOST_PORT
extern Uint32 pl_host_ext_now( const PLAYER_WORK *pl_w );
#endif

#endif
