/* The pushblock's guard-back (the advancing guard and its Red Pushblock, the push that moves the opposing
   fighters) and the PBGC (the pushblock guard cancel: the frames of invulnerability the first action after a
   push that cancelled a blow's guard stun gets). The calls are in pl_main.c (act_guard_back and the other
   guard acts, pl_move_fight); the PBGC bar is drawn by ef12_bar.c from pl_pbgc_bar_get. */
#include "player.h"
#include "pl_pbgc.h"
#include "effect.h"

#ifdef HOST_PORT
/* MVC2_PB_TRACE=1 logs a PUSHBLOCK line when an advancing guard starts (red or not, the gauge before and after) and one
   for each fighter each of its steps moves */
int pl_pb_trace_on( void )
{
	return host_env_on( "MVC2_PB_TRACE" ) ;
}
#endif

/* The actions that take the PBGC frames: an attack of any kind, a throw, a jump, a super jump or a dash */
int pbgc_action_ck( const PLAYER_WORK *pl_w )
{
	if( pl_w->routine_1 == PL_CATCH ) return 1 ;
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	switch( pl_w->act_st ){
	case N_NML_ATCK : case N_CMD_ATCK : case N_SPECIAL : case N_SUPER : case N_CATCH :
	case N_JUMP : case N_SJUMP : case N_DASH : case N_BACK_DASH : case N_AIR_DASH :
		return 1 ;
	}
	return 0 ;
}

/* the Red Pushblock: its price, how much farther it pushes, and its guard wave's colour (r, g, b) */
#define RED_PUSH_COST	144	/* a gauge level */
#define RED_PUSH_MUL	2.0f
#define RED_PUSH_COL	1.0f, 0.1f, 0.1f

/*==============================================================*/
/*			The advancing guard starts, on the ground or in		*/
/*			the air: a Red Pushblock asked for is paid here, or	*/
/*			it is an ordinary one. The wave and the sound		*/
/*==============================================================*/
void guard_back_start( PLAYER_WORK *pl_w )
{
	VEC3 pos ;
	Uint8 red, asked = pl_w->guard_back_flag == GUARD_BACK_RED ;
#ifdef HOST_PORT
	int gauge0 = *pl_w->gauge_level * 144 + *pl_w->gauge ;
#endif

	red = asked && pl_gauge_pay( pl_w, RED_PUSH_COST ) ;
	pl_w->guard_back_flag = red ? GUARD_BACK_RED : 0 ;
	pl_w->pbgc_stun = 0 ;
#ifdef HOST_PORT
	if( pl_pb_trace_on() ) host_log( "PUSHBLOCK f=%u start pl%d work=%d red=%d asked=%d air=%d gauge=%d->%d x=%.2f", host_frame(), pl_w->pl_no,
		pl_w->work_no, red, asked, pl_w->act_st == N_AIR_GUARD, gauge0, *pl_w->gauge_level * 144 + *pl_w->gauge, pl_w->pos.x ) ;
#endif
	pos.x = pl_w->guard_pos.x ;
	pos.y = pl_w->guard_pos.y ;
	pos.z = pl_w->pos.z ;
	if( red ) guard_wave_set_col( &pos, pl_w->disp_dir, RED_PUSH_COL ) ;
	else guard_wave_set( &pos, pl_w->disp_dir ) ;
	pl_se_req( pl_w, 68 ) ;
}

/*==============================================================*/
/*			A push update: the guard stun of a blow guarded		*/
/*			during the push runs down (pbgc_stun), as it would	*/
/*			in the guard's hold. At the push's end, stun still	*/
/*			left means the push cancelled it (PBGC): the first	*/
/*			action started in PBGC_WINDOW updates, this one		*/
/*			included, gets the PBGC frames (pbgc_arm,			*/
/*			pl_move_fight, whose timers take one off this		*/
/*			update already)										*/
/*==============================================================*/
void guard_back_tick( PLAYER_WORK *pl_w, Uint8 end )
{
	if( pl_w->pbgc_stun ) pl_w->pbgc_stun -- ;
	if( !end ) return ;
	pl_w->guard_back_flag = 0 ;
	if( pl_w->pbgc_stun ) pl_w->pbgc_arm = PBGC_WINDOW + 1 ;
#ifdef HOST_PORT
	if( pl_pb_trace_on() ) host_log( "PUSHBLOCK f=%u end pl%d work=%d stun_left=%d arm=%d x=%.2f", host_frame(), pl_w->pl_no, pl_w->work_no,
		pl_w->pbgc_stun, pl_w->pbgc_arm, pl_w->pos.x ) ;
#endif
	pl_w->pbgc_stun = 0 ;
}

/* The push updates pl_w has still to make, the one that ends the push included; 0 when it makes none */
static int pbgc_push_left( const PLAYER_WORK *pl_w )
{
	if( pl_w->act_st == N_GUARD && pl_w->routine_2 == 3 ) return PBGC_PUSH - pl_w->timer0 ;	/* the steps made */
	if( pl_w->act_st == N_AIR_GUARD && pl_w->routine_2 == 2 ) return pl_w->timer0 ;	/* counted down */
	return 0 ;
}

/****************************************************************/
/*			The PBGC for the training API (get_punish_info):	*/
/*			the updates after this one in which a first action	*/
/*			still takes the frames (pl_move_fight takes one off	*/
/*			pbgc_arm before it looks, so the last counts		*/
/*			none), and in *wait the updates to the end of a		*/
/*			push that will open the window						*/
/****************************************************************/
Uint8 pl_pbgc_frames_get( const PLAYER_WORK *pl_w, Uint8 *wait )
{
	Float fill ;
	int state = pl_pbgc_bar_get( pl_w, &fill ) ;

	*wait = state == 1 ? ( Uint8 )pbgc_push_left( pl_w ) : 0 ;
	return state == 2 ? ( Uint8 )( pl_w->pbgc_arm - 1 ) : 0 ;
}

/****************************************************************/
/*			The PBGC for the bar under the combo count			*/
/*			(ef12.c): 2 while the window is open, 1 during a	*/
/*			push that will end in a PBGC (a blow guarded in		*/
/*			it will still have stun left on the push's last		*/
/*			update), with *fill the part of the push done;		*/
/*			otherwise 0											*/
/****************************************************************/
int pl_pbgc_bar_get( const PLAYER_WORK *pl_w, Float *fill )
{
	int left ;

	if( !pl_w || !pl_w->be_flag || pl_w->routine_0 != PL_FIGHT || pl_w->routine_1 != PL_NORM ) return 0 ;
	if( pl_w->pbgc_arm ){
		*fill = 1.0f ;
		return 2 ;
	}
	if( !pl_w->pbgc_stun ) return 0 ;
	if( !( left = pbgc_push_left( pl_w ) ) ) return 0 ;
	if( pl_w->pbgc_stun <= left ) return 0 ;	/* each update still to come takes one off it */
	*fill = ( Float )( PBGC_PUSH - left ) / ( Float )PBGC_PUSH ;
	return 1 ;
}

/*--------------------------------------------------------------*/
/*			The Red Pushblock's step on one fighter: away from	*/
/*			the defender (behind its own facing when level		*/
/*			with him), unless it is held at that wall			*/
/*--------------------------------------------------------------*/
static void red_push_one( PLAYER_WORK *pl_w, PLAYER_WORK *ew, Float x )
{
	Uint8 left ;
#ifdef HOST_PORT
	Float x0 = ew->pos.x ;
#endif

	if( ew->pos.x != pl_w->pos.x ) left = ew->pos.x < pl_w->pos.x ;
	else left = ew->disp_dir ;
	if( left ){
		if( !( ew->wall_flag & WALL_LEFT ) ) ew->pos.x -= x ;
	} else if( !( ew->wall_flag & WALL_RIGHT ) ) ew->pos.x += x ;
#ifdef HOST_PORT
	if( pl_pb_trace_on() ) host_log( "PUSHBLOCK f=%u step pl%d red=1 work=%d team=%d dx=%.2f x=%.2f", host_frame(), pl_w->pl_no, ew->work_no,
		ew->team_no, ew->pos.x - x0, ew->pos.x ) ;
#endif
}

/*--------------------------------------------------------------*/
/*			One step of the push, x units: the ordinary one		*/
/*			moves the fighter whose blow was guarded behind its	*/
/*			facing; the Red Pushblock moves every opposing		*/
/*			fighter in the fight (be_flag) RED_PUSH_MUL times	*/
/*			as far												*/
/*--------------------------------------------------------------*/
void guard_back_push( PLAYER_WORK *pl_w, Float x )
{
	PLAYER_WORK *wk, *ew ;
	Uint8 done = 0 ;
	int j ;

	wk = pl_w->dm_at_w ;
	if( !wk ) wk = pl_w->target_w ;
	if( pl_w->guard_back_flag != GUARD_BACK_RED ){
#ifdef HOST_PORT
		Float x0 = wk->pos.x ;
#endif
		if( wk->disp_dir ) x = -x ;
		if( !( wk->wall_flag & 1 << wk->disp_dir ) ) wk->pos.x += x ;
#ifdef HOST_PORT
		if( pl_pb_trace_on() ) host_log( "PUSHBLOCK f=%u step pl%d red=0 work=%d team=%d dx=%.2f x=%.2f", host_frame(), pl_w->pl_no, wk->work_no,
			wk->team_no, wk->pos.x - x0, wk->pos.x ) ;
#endif
		return ;
	}
	x *= RED_PUSH_MUL ;
	for( j = 0 ; j < 3 ; j ++ ){
		ew = vs_sys_work.team_w[( pl_w->pl_no & 1 ) ^ 1][j] ;
		if( !ew || !ew->be_flag ) continue ;
		red_push_one( pl_w, ew, x ) ;
		if( ew == wk ) done = 1 ;
	}
	if( !done && wk->pl_no != pl_w->pl_no ) red_push_one( pl_w, wk, x ) ;
}
