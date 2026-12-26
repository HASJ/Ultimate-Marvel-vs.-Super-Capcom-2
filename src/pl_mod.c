/* The mod's resets (include/pl_mod.h holds the list of what is reset and where). Capcom's lifecycle functions call these
   in place of the statements they once held. Functions only: no table, no static (the game's data lies in the order of
   the objects). State stays in its system's file; its reset is called from here. */
#include "player.h"
#include "pl_mod.h"
#include "pl_tag.h"
#include "pl_bounce.h"
#include "pl_pds.h"
#include "pl_punish.h"

/****************************************************************/
/*			The round starts, or training restarts				*/
/*			(vs_round_init)										*/
/****************************************************************/
void pl_mod_round_reset( void )
{
	pl_bounce_reset_all() ;
	pl_pds_reset_all() ;
	pl_counter_tag_reset_all() ;
	pl_tag_pre_fight_clear() ;
	pl_punish_reset_all() ;
}

/****************************************************************/
/*			The match starts (pl_work_clear)					*/
/****************************************************************/
void pl_mod_match_reset( void )
{
	pl_counter_tag_reset_all() ;
}

/****************************************************************/
/*			A fighter is set up for the round (pl_work_set,		*/
/*			before em_round_init and pl_work_init)				*/
/****************************************************************/
void pl_mod_fighter_init( PLAYER_WORK *pl_w )
{
	/* the mod's fields at the tail of PLAYER_WORK, from hop_stop_cnt (0x55d) to the end of the struct, start every round and
	   every training restart clean: a timer left by the round before (PBGC, guard protection, the hop, the dash slide, the
	   reverse beat, PDS) cannot cross it. Not on a tag or an assist: those go through the change functions, not here */
	memset( &pl_w->hop_stop_cnt, 0, ( Uint8 * )( pl_w + 1 ) - ( Uint8 * )&pl_w->hop_stop_cnt ) ;
}

/****************************************************************/
/*			The combo on pl_w ends (combo_reset, before			*/
/*			Capcom's early returns)								*/
/****************************************************************/
void pl_mod_combo_reset( PLAYER_WORK *pl_w )
{
	/* a fighter still under Anakaris's curse (reaction 20; timer0 is what is left of the doll, dm_curse_move): its landing
	   ends the combo for the counter, the scaling and the stun, but not for the rules against loops */
	int doll = pl_w->routine_1 == PL_DAMAGE && pl_w->dm_no == 20 && pl_w->timer0 > 0 ;

	pl_w->rb_pen = 0 ;	/* the reverse beat's penalty lasts the combo on pl_w */
	pl_w->full_hits = 0 ;	/* and so does the one time a chain is left in it */
	if( !doll ) pl_bounce_combo_reset( pl_w ) ;
	pl_pds_combo_reset( pl_w, doll ) ;
}

/****************************************************************/
/*			pl_w starts the action act (act_st_set, once		*/
/*			act_st and old_act_st are set)						*/
/****************************************************************/
void pl_mod_move_start( PLAYER_WORK *pl_w, Uint8 act )
{
	if( pl_w->work_no >= 6 ) return ;	/* no fighter: the select label's question (sel_assist_move, src/sel_label.c) */
	pl_chain_leave_ck( pl_w, act ) ;	/* out of a Plasma Combo: the next hits do 100% */
	pl_punish_move_start( pl_w ) ;
	pl_pds_move_start( pl_w ) ;	/* PDS: a new action's flagged hit is a new use */
	pl_hyper_flash_move_start( pl_w, act ) ;	/* a tag waits for a hyper combo's flash */
	pl_wall_splat_move_start( pl_w ) ;	/* the wall splat's damage rule is on one move: a new action is another */
	if( act != N_NML_ATCK || pl_w->old_act_st != N_NML_ATCK ){	/* the string of normals ends: the one reset point */
		memset( pl_w->nml_used, 0, sizeof( pl_w->nml_used ) ) ;
		pl_w->rb_cmd = 0 ;
	}
}
