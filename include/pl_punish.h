/* The punish (the mod's, src/pl_punish.c): a hit that starts a combo on a fighter who is in the recovery of its own attack.
   What the hit check, the throws and pl_move_fight in pl_main.c call, what the front words (ef12.c) read, and what the training
   API (src/dc/training_api.c, get_punish_info) hands to the host. */
#ifndef PL_PUNISH_H
#define PL_PUNISH_H

/* the phase of a fighter's own attack (pl_punish_phase) */
#define PUNISH_NONE		0	/* not in an attack of its own */
#define PUNISH_STARTUP	1	/* the attack's frames before its first box (a hit now is a counter hit) */
#define PUNISH_ACTIVE	2	/* from the first attack box to the last frame that can hit, the gaps of a multi-hit included (a counter hit) */
#define PUNISH_RECOVERY	3	/* ATE or the unmarked tail after ATK or ATE in this move (a hit now is a punish) */

/* a move is risky when its recovery is this many frames or more: the frames of its animation after the last that can hit
   (ATE), or the frames its recovery has already lasted and has left, counting this frame once, whichever is more. Ken's jab (stand LP) has 8, his
   stand HP 16 and his Shoryuken 21 (light) to 27 (heavy); the cast's standing and crouching normals have a median of 14
   and nine in ten of them at most 31 */
#define PUNISH_RISKY_MIN	20

/* PUNISH_FIGHTER.invincible */
#define PUNISH_INV_STRIKE	1	/* no hurt box now: nothing can hit it */
#define PUNISH_INV_NO_THROW	2	/* no live catch box now: no throw can take it */
#define PUNISH_INV_UNKNOWN	255	/* PUNISH_FIGHTER.invuln_left: invincible, and the frames left cannot be told */

/* what is known of one fighter now */
typedef struct PUNISH_FIGHTER {
	Uint8	phase ;			/* PUNISH_* */
	Uint8	risky ;			/* 1 when the move under way is risky (PUNISH_RISKY_MIN) */
	Uint8	invincible ;	/* PUNISH_INV_* bits */
	Uint8	invuln_left ;	/* frames of PUNISH_INV_STRIKE left, 0 when it is not on, PUNISH_INV_UNKNOWN when its end cannot be told */
	Uint16	rec_elapsed ;	/* frames the recovery has lasted, this one included (0 outside the recovery) */
	Uint16	rec_left ;		/* consecutive ATE frames left in the animation, including this one. An unmarked tail gives 1, outside recovery 0 */
	Uint16	rec_total ;		/* the recovery's length so far estimated: the larger of the animation's own and elapsed + left less the shared frame */
} PUNISH_FIGHTER ;

/* what each side has done as the attacker since the round started */
typedef struct PUNISH_SIDE {
	Uint16	punish_cnt ;	/* punishes landed */
	Uint16	counter_cnt ;	/* counter hits landed */
	Uint32	punish_frame ;	/* Sys->game_timer0 at the latest punish, 0 none */
	Uint32	counter_frame ;	/* and at the latest counter hit */
	Uint16	last_left ;		/* the punished fighter's rec_left, rec_total and risky at the latest punish, and who it was */
	Uint16	last_total ;
	Uint8	last_risky ;
	Uint8	last_victim ;	/* work_no */
	Uint8	last_act ;		/* its act_st */
	Uint16	last_anim ;		/* its animation, group << 8 | number */
} PUNISH_SIDE ;

extern void pl_punish_move_start( const PLAYER_WORK *w ) ;
extern void pl_punish_reset_all( void ) ;
extern void pl_punish_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w ) ;
extern void pl_punish_tick( PLAYER_WORK *pl_w ) ;
extern int pl_punish_msg_take( Uint8 side ) ;
extern Uint8 pl_punish_phase( const PLAYER_WORK *pl_w ) ;
extern void pl_punish_fighter_get( const PLAYER_WORK *pl_w, PUNISH_FIGHTER *out ) ;
extern void pl_punish_side_get( Uint8 side, PUNISH_SIDE *out ) ;
#ifdef HOST_PORT
extern int pl_punish_trace_on( void ) ;
#endif

#endif
