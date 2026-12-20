/* The punish (the mod's): a hit that starts a combo on a fighter who is in the recovery of its own attack, after the
   attack's last frame that can hit, whether it whiffed or was guarded. A hit on a fighter in the attack's startup or active
   frames is a counter hit; a hit on a fighter that is not attacking is neither. Both are counted for the side that
   hit (the training API's get_punish_info reads them) and a punish also puts the word PUNISH on the front words (ef12.c).

   The game has no table of startup, active and recovery frames, but its animation data says which is which: a frame's
   atck byte is ATK while the attack is on its way or can hit and ATE in the frames after the last that can hit
   (include/char_tbl.h). The phase of a fighter is read from the frame it is on (pl_punish_phase): ATE is the recovery,
   ATK is startup until a frame of the animation has an attack box, and active from then on (the gaps between the hits of a
   multi-hit move stay active, as the data keeps ATK through them). Once either flag has appeared, the unmarked tail
   of the same action is recovery too, even across animations (Excalibur's fall and landing). act_st_set starts a
   fresh action even on a cancel into the same act. A routine that starts another attack within an act or returns
   to a stance calls pl_punish_move_start itself. Only the point's own attacks, specials, hyper combos,
   command normals and the call of an assist are read. State is the file's own (bss, kept by the rollback with the
   rest, not part of the checksum: nothing in the fight reads it). include/pl_mod.h lists what is reset and where. */
#include "player.h"
#include "char_tbl.h"
#include "pl_punish.h"

#define PUN_STEPS	128		/* the most lines of an animation the walks below read */
#define PUN_LINE( p )	( ( const CHAR_DATA * )( p ) )

static PUNISH_SIDE pun_side[2] ;	/* by the side that hit */
static Uint8 pun_act[6] ;			/* by work_no: the action that has shown ATK or ATE, zero before it does */
static Uint16 pun_rec[6] ;			/* by work_no: the frames its recovery has lasted */
static Uint8 pun_msg[2] ;			/* by the side that hit: a punish whose word the front words have not taken yet */

#ifdef HOST_PORT
/* MVC2_PUNISH_TRACE=1 logs a PUNISH line for the first hit of each combo: what the fighter hit was doing and what it was called */
int pl_punish_trace_on( void )
{
	return host_env_on( "MVC2_PUNISH_TRACE" ) ;
}
#endif

/****************************************************************/
/*			The round starts, or training restarts				*/
/****************************************************************/
void pl_punish_reset_all( void )
{
	memset( pun_side, 0, sizeof( pun_side ) ) ;
	memset( pun_act, 0, sizeof( pun_act ) ) ;
	memset( pun_rec, 0, sizeof( pun_rec ) ) ;
	memset( pun_msg, 0, sizeof( pun_msg ) ) ;
}

/* A new move can have the same act, attack number and animation as the last one. */
void pl_punish_move_start( const PLAYER_WORK *w )
{
	if( w->work_no >= 6 ) return ;
	pun_act[w->work_no] = 0 ;
	pun_rec[w->work_no] = 0 ;
}

/*==============================================================*/
/*			The first line of the animation under way			*/
/*==============================================================*/
static const Uint8 *pun_anim_start( const PLAYER_WORK *w )
{
	const Uint32 *tbl ;

	if( !w->char_adrs ) return 0 ;
	tbl = ( const Uint32 * )( w->char_adrs + w->char_ofs ) ;
	tbl = ( const Uint32 * )( w->char_adrs + tbl[w->char_no.b.grp] ) ;
	return ( const Uint8 * )( tbl[w->char_no.b.no] + w->char_adrs ) ;
}

/* a frame's boxes: one that attacks (an attack box, a second one or a throw's), and no body box at all */
static int pun_box_atck( const FRAME_BOX *fb )
{
	return fb && ( ( fb->atck_box & BOX_MASK ) || fb->atck_box2 ) ;
}

static int pun_box_free( const FRAME_BOX *fb )
{
	return fb && !( ( fb->body_box0 & BOX_MASK ) || ( fb->body_box1 & BOX_MASK ) || ( fb->body_box2 & BOX_MASK ) || ( fb->body_box3 & BOX_MASK ) ) ;
}

/****************************************************************/
/*			The phase of the fighter's own attack (PUNISH_*)	*/
/****************************************************************/
Uint8 pl_punish_phase( const PLAYER_WORK *w )
{
	Uint8 f ;
	const Uint8 *p ;
	int n ;

	if( !w->be_flag || w->routine_0 != PL_FIGHT || w->routine_1 != PL_NORM || w->vital_new <= 0 || w->ko_flag ) return PUNISH_NONE ;
	switch( w->act_st ){
	case N_NML_ATCK : case N_CMD_ATCK : case N_SPECIAL : case N_SUPER : case N_CHANGE :
		break ;
	default :
		return PUNISH_NONE ;
	}
	f = w->cg_atck_flag & ( ATK | ATE ) ;
	if( f & ATK ){
		if( !w->frame_box_tbl ) return PUNISH_STARTUP ;
		if( pun_box_atck( w->frame_box ) ) return PUNISH_ACTIVE ;
		p = pun_anim_start( w ) ;	/* an earlier frame of the animation with an attack box: this is a gap in the move's hits */
		for( n = 0 ; p && p < ( const Uint8 * )w->cg_adrs && n < PUN_STEPS ; n ++, p += sizeof( CHAR_DATA ) ){
			if( pun_box_atck( &w->frame_box_tbl[PUN_LINE( p )->frame_box_no] ) ) return PUNISH_ACTIVE ;
		}
		return PUNISH_STARTUP ;
	}
	if( f & ATE ) return PUNISH_RECOVERY ;
	if( w->work_no < 6 && pun_act[w->work_no] == w->act_st ) return PUNISH_RECOVERY ;
	return PUNISH_NONE ;
}

/*==============================================================*/
/*			The consecutive ATE frames left (this one		*/
/*			included), before a loop or change of flag		*/
/*==============================================================*/
static Uint16 pun_left( const PLAYER_WORK *w )
{
	const Uint8 *p = ( const Uint8 * )w->cg_adrs ;
	int rem = w->cg_ctr > 0 ? w->cg_ctr : 0, end = ( Uint8 )w->cg_end_flag, n ;

	for( n = 0 ; !( end & CG_END ) && n < PUN_STEPS ; n ++ ){
		p += sizeof( CHAR_DATA ) ;
		if( ( PUN_LINE( p )->cg_atck_flag & ( ATK | ATE ) ) != ATE ) break ;
		rem += p[2] ;
		end = p[3] ;
	}
	return rem > 999 ? 999 : rem ;
}

/* the frames of the whole animation flagged ATE */
static Uint16 pun_script_total( const PLAYER_WORK *w )
{
	const Uint8 *p = pun_anim_start( w ) ;
	int tot = 0, n ;

	for( n = 0 ; p && n < PUN_STEPS ; n ++, p += sizeof( CHAR_DATA ) ){
		if( ( PUN_LINE( p )->cg_atck_flag & ( ATK | ATE ) ) == ATE ) tot += p[2] ;
		if( p[3] & CG_END ) break ;
	}
	return tot > 999 ? 999 : tot ;
}

/* the frames from this one on that have no body box, up to a frame that has one or the animation's last */
static Uint16 pun_free_run( const PLAYER_WORK *w )
{
	const Uint8 *p = ( const Uint8 * )w->cg_adrs ;
	int rem = w->cg_ctr > 0 ? w->cg_ctr : 0, end = ( Uint8 )w->cg_end_flag, n ;

	for( n = 0 ; !( end & CG_END ) && n < PUN_STEPS ; n ++ ){
		p += sizeof( CHAR_DATA ) ;
		if( !pun_box_free( &w->frame_box_tbl[PUN_LINE( p )->frame_box_no] ) ) break ;
		rem += p[2] ;
		end = p[3] ;
	}
	return rem > 254 ? 254 : rem ;
}

/****************************************************************/
/*			What is known of one fighter now					*/
/****************************************************************/
void pl_punish_fighter_get( const PLAYER_WORK *w, PUNISH_FIGHTER *out )
{
	Uint16 left, total, run, tim ;
	int bodyfree ;

	memset( out, 0, sizeof( *out ) ) ;
	if( !w->be_flag || w->work_no >= 6 ) return ;
	out->phase = pl_punish_phase( w ) ;
	if( out->phase ){
		total = pun_script_total( w ) ;
		if( out->phase == PUNISH_RECOVERY ){
			/* An unmarked animation can loop or end on contact with the ground. Only this frame is certain.
			   Both elapsed and left include it, so count it once. */
			left = ( w->cg_atck_flag & ATE ) ? pun_left( w ) : 1 ;
			out->rec_elapsed = pun_rec[w->work_no] ;
			out->rec_left = left ;
			run = out->rec_elapsed ? out->rec_elapsed - 1 + left : left ;
			if( run > total ) total = run ;
		}
		out->rec_total = total ;
		out->risky = total >= PUNISH_RISKY_MIN ? 1 : 0 ;
	}
	if( w->routine_0 != PL_FIGHT || w->vital_new <= 0 || w->ko_flag || !w->frame_box || !w->frame_box_tbl ) return ;
	/* hit: no hurt box (dm_flag, which pl_move_fight clears for a throw, a throw's catch, a PBGC and a counter tag's partner,
	   or a frame without a body box); thrown: no live catch box, as the snapshot's box list has it */
	bodyfree = pun_box_free( w->frame_box ) ;
	if( !w->dm_flag || bodyfree ){
		out->invincible |= PUNISH_INV_STRIKE ;
		run = bodyfree ? pun_free_run( w ) : 0 ;
		tim = w->pbgc_inv ? w->pbgc_inv : ( w->catch_ng_timer > 0 ? w->catch_ng_timer : 0 ) ;
		if( !w->dm_flag ){
			out->invuln_left = ( Uint8 )( run > tim ? run : tim ) ;
			if( !out->invuln_left ) out->invuln_left = PUNISH_INV_UNKNOWN ;
		} else out->invuln_left = ( Uint8 )run ;
	}
	if( !( w->dm_flag && !w->change_req && !w->team_no && w->catch_cnt < 2 && !w->routine_1 && !w->catch_ng_timer
	    && ( ( w->frame_box->catch_box & BOX_MASK ) || w->frame_box->catch_box2 > 0 ) ) ) out->invincible |= PUNISH_INV_NO_THROW ;
}

/****************************************************************/
/*			One fighter's frame (pl_move_fight, after it moved,	*/
/*			not in a hit stop): the recovery's length so far	*/
/****************************************************************/
void pl_punish_tick( PLAYER_WORK *pl_w )
{
	Uint8 wn = pl_w->work_no, phase ;

	if( wn >= 6 ) return ;
	phase = pl_punish_phase( pl_w ) ;
	pun_act[wn] = phase ? pl_w->act_st : 0 ;
	if( phase == PUNISH_RECOVERY ){
		if( pun_rec[wn] < 999 ) pun_rec[wn] ++ ;
	} else pun_rec[wn] = 0 ;
}

/****************************************************************/
/*			A hit lands (pl_damage before the combo counts it,	*/
/*			and the throws before the victim is taken): the		*/
/*			first hit of a combo on a point fighter in the		*/
/*			recovery of its own attack is a punish, in its		*/
/*			startup or active frames a counter hit				*/
/****************************************************************/
void pl_punish_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w )
{
	PLAYER_WORK *ow = &pl_work[at_w->work_no < 6 ? at_w->work_no : at_w->pl_no & 1] ;
	PUNISH_FIGHTER pf ;
	PUNISH_SIDE *sd ;
	Uint8 side = ow->pl_no & 1, ph ;

	if( vs_sys_work.vs_st != VS_FIGHT || dm_w->work_no >= 6 ) return ;
	if( dm_w->team_no || dm_w->pl_no == ow->pl_no ) return ;
	if( dm_w->routine_0 != PL_FIGHT || dm_w->routine_1 != PL_NORM || dm_w->dm_hit_cnt || vs_sys_work.combo_total[side] ) return ;
	pl_punish_fighter_get( dm_w, &pf ) ;
	ph = pf.phase ;
	sd = &pun_side[side] ;
	if( ph == PUNISH_RECOVERY ){
		if( sd->punish_cnt < 65535 ) sd->punish_cnt ++ ;
		sd->punish_frame = Sys->game_timer0 ;
		sd->last_left = pf.rec_left ;
		sd->last_total = pf.rec_total ;
		sd->last_risky = pf.risky ;
		sd->last_victim = dm_w->work_no ;
		sd->last_act = dm_w->act_st ;
		sd->last_anim = ( Uint16 )( ( dm_w->char_no.b.grp << 8 ) | dm_w->char_no.b.no ) ;
		pun_msg[side] = 1 ;
	} else if( ph ){
		if( sd->counter_cnt < 65535 ) sd->counter_cnt ++ ;
		sd->counter_frame = Sys->game_timer0 ;
	}
#ifdef HOST_PORT
	if( pl_punish_trace_on() ) host_log( "PUNISH f=%u kind=%s side=%d victim=%d act=%d anim=%02x%02x atck=%02x phase=%d rec=%d+%d total=%d risky=%d by_work=%d punish=%d counter=%d", host_frame(),
		ph == PUNISH_RECOVERY ? "punish" : ph ? "counter" : "none", side, dm_w->work_no, dm_w->act_st, dm_w->char_no.b.grp, dm_w->char_no.b.no,
		dm_w->cg_atck_flag, ph, pf.rec_elapsed, pf.rec_left, pf.rec_total, pf.risky, at_w->work_no, sd->punish_cnt, sd->counter_cnt ) ;
#endif
}

/****************************************************************/
/*			The front words ask whether the side has a punish	*/
/*			to show: 1 once for each punish						*/
/****************************************************************/
int pl_punish_msg_take( Uint8 side )
{
	if( side > 1 || !pun_msg[side] ) return 0 ;
	pun_msg[side] = 0 ;
	return 1 ;
}

/****************************************************************/
/*			What the side has done since the round started		*/
/****************************************************************/
void pl_punish_side_get( Uint8 side, PUNISH_SIDE *out )
{
	*out = pun_side[side & 1] ;
}
