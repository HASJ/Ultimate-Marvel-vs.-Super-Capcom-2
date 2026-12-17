/* The counter tag and the assist extras: the timing of the counter tag in frames, and what the fighters ask of it. */
#ifndef PL_TAG_H
#define PL_TAG_H

extern void pl_assist_extra_set( Uint8 pl_no, Uint8 team_idx, Sint8 assist_type );
/* The counter tag's timing, in frames of play: the whole-game freeze, then the partner away off screen, then walking in
   (it may block, jump and super jump but not attack, use specials, throw, dash or call partners); it has full control
   COUNTER_TAG_TOTAL frames after the activation, and cannot be hit or thrown until COUNTER_TAG_INVULN frames after it. */
#define COUNTER_TAG_TOTAL	50
#define COUNTER_TAG_INVULN	40
#define COUNTER_TAG_FREEZE	13
#define COUNTER_TAG_AWAY	20
#define COUNTER_TAG_RUN		( COUNTER_TAG_TOTAL - COUNTER_TAG_FREEZE )	/* frames of play from the freeze's end to the control */
#define COUNTER_TAG_WALK	( COUNTER_TAG_RUN - COUNTER_TAG_AWAY )
extern Sint16 pl_counter_tag_left_get( const PLAYER_WORK *pl_w );
extern int pl_counter_tag_invuln_ck( const PLAYER_WORK *pl_w );
extern void pl_counter_tag_partner_frame( PLAYER_WORK *pl_w );
extern int pl_active_tag_ok_ck( PLAYER_WORK *nw );
extern int pl_active_tag_pending_ck( Uint8 pl_no );
extern int pl_assist_slot_ok_ck( PLAYER_WORK *nw, int is_assist );
extern void pl_active_tag_req_set( Uint8 pl_no, Uint8 team_idx );
extern int pl_counter_tag_ok_ck( PLAYER_WORK *nw );
extern Sint16 pl_counter_tag_cost( void );
extern int pl_counter_tag_pending_ck( Uint8 pl_no );
extern int pl_counter_tag_wait_ck( Uint8 pl_no );
extern void pl_counter_tag_req_set( Uint8 pl_no, Uint8 team_idx, Uint8 pos_kind );
extern int pl_active_tag_out_ck( PLAYER_WORK *pl_w );
extern Uint8 pl_counter_tag_in_pos_get( const PLAYER_WORK *pl_w );
extern Uint16 pl_counter_tag_keys_take( const PLAYER_WORK *pl_w );
extern Float pl_counter_tag_x_get( const PLAYER_WORK *pl_w, int appear );
extern void pl_assist_out_lockout( PLAYER_WORK *pl_w );
extern Uint8 pl_counter_tag_ck( PLAYER_WORK *pl_w );

#endif
