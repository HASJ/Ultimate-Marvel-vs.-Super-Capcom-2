/* Unfly (the mod's): a move of the eight characters with a flight mode, 22+KK on the ground or in the air. It was a glitch
   of the original: an air recovery filled the jump attack counters, so a flier went on attacking after every flight cancel.
   The glitch is gone (act_air_recover, src/pl_act.c) and the state is a move with a price. The move is a flight of its own:
   the character's flight, with unfly on and the take-off in half the frames of 214+KK (pl_unfly_rise). Pressed in a flight
   it only puts unfly on; pressed with unfly on it puts it off.
   While it is on, the fighter's air normals are not counted, in any jump and after any flight cancel; it takes one gauge
   level every UNFLY_DRAIN_FRAMES frames, and an assist call costs UNFLY_ASSIST_COST points more (partner_ck, src/pl_com.c).
   It ends by 22+KK again, with the gauge empty, when the fighter is hit or held, off point, at a KO and at the round's end.
   The state is unfly_on, unfly_acc and unfly_up in PLAYER_WORK; the badge is drawn by ef12_badge_draw (src/ef12_bar.c). */
#include "player.h"
#include "pl_unfly.h"
#include "pl0f_def.h"
#include "pl25_def.h"
#include "pl26_def.h"
#include "pl2a_def.h"
#include "pl2c_def.h"
#include "pl2e_def.h"
#include "pl33_def.h"
#include "pl34_def.h"

static Uint16 com_unfly[] = { 3, COM_ALL_SW | COM_FIX_TIME, 0, 0, KEY_DOWN, 0, KEY_DOWN, KEY_KICK } ;	/* 22+KK */

/****************************************************************/
/*			The character's flight (its pl_sp_type), 0 for a	*/
/*			character without one								*/
/****************************************************************/
Uint8 pl_unfly_flight( const PLAYER_WORK *pl_w )
{
	switch( pl_w->pl_type ){
	case PL_DOOM :			return pl0f_sp_fly ;
	case PL_DHALSIM :		return pl25_sp_float ;	/* Yoga Float */
	case PL_BISON :			return pl26_sp_fly ;
	case PL_STORM :			return pl2a_sp_fly ;
	case PL_MAGNETO :		return pl2c_sp_fly ;
	case PL_WAR_MACHINE :	return pl2e_sp_fly ;
	case PL_IRON_MAN :		return pl33_sp_fly ;
	case PL_SENTINEL :		return pl34_sp_fly ;
	}
	return 0 ;
}

/****************************************************************/
/*			On or off, at no cost of its own. Off gives the		*/
/*			fighter a fresh jump's one punch and one kick		*/
/****************************************************************/
void pl_unfly_set( PLAYER_WORK *pl_w, int on )
{
	pl_w->unfly_on = on != 0 ;
	pl_w->unfly_acc = 0 ;
	if( !on ) pl_w->jump_atk_cnt = JATK_ONE ;
}

/****************************************************************/
/*			22+KK (pl_wait_com_ck, src/pl_act.c, before the		*/
/*			character's own commands): takes off with unfly		*/
/*			on, or in a flight puts it on, or puts it off		*/
/****************************************************************/
int pl_unfly_ck( PLAYER_WORK *pl_w )
{
	Uint8 flight = pl_unfly_flight( pl_w ) ;

	if( pl_w->cpu_flag || !flight ) return 0 ;
	if( !com_nml_ck( pl_w, com_unfly, &pl_w->com_w12 ) ) return 0 ;
	/* the stick is still down: the reader takes the kicks up to 13 frames after the motion, wherever the stick is, so a
	   crouch let go and then 214+KK or 236+KK holds "down, neutral, down" too, and those stay the flight and the hyper */
	/* and both kicks are down: the reader counts a kick let go as one pressed, so the end of a KK super jump's press or of a
	   crouching LK rolled into HK would do it too, and in a flight put unfly off */
	if( ( pl_w->pl_sw_new & ( KEY_LEVER | KEY_KICK ) ) != ( KEY_DOWN | KEY_KICK ) ) return 0 ;
	if( !pl_w->unfly_on && !*pl_w->gauge_level && !*pl_w->gauge ) return 0 ;	/* no gauge to spend: the kicks are the kicks */
	pl_unfly_set( pl_w, !pl_w->unfly_on ) ;
	if( pl_w->unfly_on && !pl_w->fly_flag ){	/* the flight starts as each character's 214+KK starts it (fly_ck, float_ck) */
		com_sw_set( pl_w, &pl_w->com_w12 ) ;
		pl_w->routine_1 = PL_NORM ;
		pl_w->routine_2 = pl_w->routine_3 = 0 ;
		pl_w->pl_sp_type = flight ;
		if( pl_w->pl_type == PL_MAGNETO ) pl_w->atck_type = 0 ;	/* only his does */
		act_st_set( pl_w, N_SPECIAL ) ;
		pl_w->unfly_up = 1 ;
		return 1 ;
	}
	pl_w->pl_now_lvbt &= ~KEY_KICK ;	/* the fighter stays as it is: the press must not also start a normal */
	pl_w->pl_sw_now &= ~KEY_KICK ;
	return 1 ;
}

/****************************************************************/
/*			Each frame of a fighter (pl_move_fight,				*/
/*			src/pl_main.c): the ends, the drain and the			*/
/*			attacks left. In a hit stop too; not in the			*/
/*			opponent's hyper combo freeze (player_move)			*/
/****************************************************************/
void pl_unfly_main( PLAYER_WORK *pl_w )
{
	/* the take-off was cut (a hit, a hold, a tag): the next move of the fighter goes at its own speed */
	if( pl_w->unfly_up && ( pl_w->team_no || pl_w->routine_1 || pl_w->act_st != N_SPECIAL
	 || pl_w->pl_sp_type != pl_unfly_flight( pl_w ) ) ) pl_w->unfly_up = 0 ;
	if( !pl_w->unfly_on ) return ;
	if( pl_w->team_no || pl_w->routine_1 == PL_DAMAGE || pl_w->routine_1 == PL_CAUGHT
	 || pl_w->vital_new <= 0 || vs_sys_work.vs_st != VS_FIGHT ){
		pl_unfly_set( pl_w, 0 ) ;
		return ;
	}
	pl_w->unfly_acc += 144 ;
	if( pl_w->unfly_acc >= UNFLY_DRAIN_FRAMES ){
		pl_w->unfly_acc -= UNFLY_DRAIN_FRAMES ;
		if( !pl_gauge_pay( pl_w, 1 ) ){	/* training's infinite gauge pays without losing any */
			pl_unfly_set( pl_w, 0 ) ;
			return ;
		}
	}
	/* a flight's attacks are free anyway; with more than one of each left, Dhalsim's and Storm's own jump_atck_ck would
	   start a flight's attack twice */
	pl_w->jump_atk_cnt = pl_w->fly_flag ? JATK_ONE : -1 ;
}

/****************************************************************/
/*			After a special's frame (act_special, src/			*/
/*			pl_main.c): 22+KK's take-off does a second one of	*/
/*			the character's own flight, so it goes through the	*/
/*			same steps, to the same height, in half the frames	*/
/****************************************************************/
void pl_unfly_rise( PLAYER_WORK *pl_w )
{
	if( !pl_w->unfly_up ) return ;
	if( pl_w->act_st == N_SPECIAL ){
		if( !pl_w->target_w->fly_screen_flag ){	/* the end of a frame between the two (pl_move_fight): a flier low over the ground */
			pl_wall_ck( pl_w ) ;				/* is pushed up, one high over the opponent is pulled down */
			pl_wall_wide_ck( pl_w ) ;
		}
		pl_w->pl_tbl[TBL_SP_ATCK]( pl_w ) ;
	}
	if( pl_w->act_st != N_SPECIAL ) pl_w->unfly_up = 0 ;	/* it flies */
}
