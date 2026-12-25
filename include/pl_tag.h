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
/* The super tag's timing, in frames of play (the active tag from a hyper combo, partner off the screen): the whole-game
   freeze (half the counter tag's, the colours not inverted), then the partner runs in from the screen edge, hittable,
   with the same locks as the counter tag's partner; it has full control SUPER_TAG_RUN frames after the freeze. */
#define SUPER_TAG_FREEZE	( COUNTER_TAG_FREEZE / 2 )
#define SUPER_TAG_RUN		20
extern Sint16 pl_counter_tag_left_get( const PLAYER_WORK *pl_w );
extern int pl_counter_tag_invuln_ck( const PLAYER_WORK *pl_w );
extern void pl_counter_tag_partner_frame( PLAYER_WORK *pl_w );
extern int pl_active_tag_pending_ck( Uint8 pl_no );
extern int pl_assist_slot_ok_ck( PLAYER_WORK *nw, int is_assist );
extern int pl_active_tag_req_set( const PLAYER_WORK *pl_w, const PLAYER_WORK *nw );
extern Uint8 pl_super_tag_ck( PLAYER_WORK *pl_w );
extern void pl_active_tag_flash_input( const PLAYER_WORK *pl_w );
extern void pl_hyper_flash_move_start( const PLAYER_WORK *pl_w, Uint8 act );
extern void pl_hyper_flash_came( const PLAYER_WORK *pl_w );
extern void pl_gold_tag_set( const PLAYER_WORK *pl_w );
extern int pl_tag_freeze_ck( void );
extern int pl_counter_tag_invert_ck( void );
/* Shows nw's own picture (the one beside a hyper combo's flash, from its picture file), a third of the screen's height, on nw's side of the screen for the given frames of the tag freeze, fading out at its end. */
extern void pl_tag_portrait_show( PLAYER_WORK *nw, int frames );
extern void pl_active_tag_apply( PLAYER_WORK *pl_w );
extern int pl_counter_tag_ok_ck( PLAYER_WORK *nw );
extern Sint16 pl_counter_tag_cost( void );
extern int pl_counter_tag_pending_ck( Uint8 pl_no );
extern int pl_counter_tag_wait_ck( Uint8 pl_no );
extern void pl_counter_tag_req_set( Uint8 pl_no, Uint8 team_idx, Uint8 pos_kind );
extern int pl_active_tag_out_frames( const PLAYER_WORK *pl_w );
extern Uint8 pl_counter_tag_in_pos_get( const PLAYER_WORK *pl_w );
extern Uint16 pl_counter_tag_keys_take( const PLAYER_WORK *pl_w );
extern Float pl_counter_tag_x_get( const PLAYER_WORK *pl_w, int appear );
extern void pl_assist_out_lockout( PLAYER_WORK *pl_w );
extern int pl_in_combo_ck( Uint8 pl_no );
extern int pl_combo_on_ck( const PLAYER_WORK *pl_w );
extern Uint8 pl_counter_tag_ck( PLAYER_WORK *pl_w );

/* The counter tag and active tag state that `pl_team.c`'s team change code and the tag code share: per side (2) or per work_no (6). */
extern Uint8 double_assist_pending[2];
extern Sint8 assist_extra_req[2][3];
extern Sint8 assist_saved_personal[6];
extern Uint8 active_tag_out_pending[6];
extern Uint8 was_actively_tagged_out[6];
extern Uint8 active_tag_no_retag[6];
extern Uint8 active_tag_combo_assist_used[6];
extern Uint8 counter_tag_req[2];
extern Uint8 counter_tag_pos_req[2];
extern Uint8 counter_tag_out_pending[6];
extern Sint16 counter_tag_wait[2];
extern void change_counter_tag( PLAYER_WORK *pl_w, Uint8 idx, Uint8 pos_kind );
extern void act_change_counter_tag( PLAYER_WORK *pl_w );
#ifdef HOST_PORT
extern void counter_tag_trace( const char *what, const PLAYER_WORK *pl_w );
#endif

#endif
