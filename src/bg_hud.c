/* The two numbers bg_init puts on the fight's screen: the round's clock, two digits at the top, and
   under each side's vital gauge the level of its hyper combo gauge. Each is a work of kind 11 whose
   main picks its object by the value each frame. */
#include "player.h"
#ifdef MVC2_FIGHT_HUD
#include "fight_hud.h"
#endif

/* where the clock's tens and ones stand, and where each side's level does */
static VEC3 hud_clock_pos_tbl[] = {
	{ -5.0f, 104.0f, -160.0f },
	{ 5.0f, 104.0f, -160.0f },
} ;
static VEC3 hud_lv_pos_tbl[] = {
	{ -61.3f, -45.5f, -70.0f },
	{ 61.3f, -45.5f, -70.0f },
} ;
static VEC3 hud_zero_vec = { 0.0f, 0.0f, 0.0f } ;
VEC3 hud_unit_vec = { 1.0f, 1.0f, 1.0f } ;

static void bg_clock_set( int no );
static void bg_lv_set( int no );

/****************************************************************/
void bg_hud_set( void )
{
#ifdef TARGET_DC
	if( Sys->round_time_no != 3 )	/* a fight with no time limit has one mark for its clock */
#endif
	bg_clock_set( 0 ) ;
	bg_clock_set( 1 ) ;
	bg_lv_set( 0 ) ;
	bg_lv_set( 1 ) ;
}

extern void bg_clock_main( PLAYER_WORK *ew );
extern void bg_lv_main( PLAYER_WORK *ew );
#ifdef TARGET_DC
extern void bg_clock_inf_main( PLAYER_WORK *ew );
#endif

/*==============================================================*/
/*			One digit of the clock: 0 the tens, 1 the ones		*/
/*==============================================================*/
static void bg_clock_set( int no )
{
	PLAYER_WORK *ew ;

	if( ( ew = work_get( 0, CHAIN_PIT, LIST_END ) ) ){
		ew->disp_flag = 1 ;
		ew->jmp_addr = bg_clock_main ;
		ew->obj = obj_dm00->obj[85] ;
		ew->pos = hud_clock_pos_tbl[no] ;
		ew->obj_flag = 0x10801 ;
		ew->type = no ;
#ifdef TARGET_DC
		if( Sys->round_time_no == 3 ){
			ew->jmp_addr = bg_clock_inf_main ;
			ew->obj = obj_dm00->obj[95] ;
		}
#endif
	}
}

/*==============================================================*/
/*			A side's gauge level, shown while the side is in	*/
/*			the fight											*/
/*==============================================================*/
static void bg_lv_set( int no )
{
	PLAYER_WORK *ew ;

	if( FLAG_CK( pl_work[no].pl_bit, 0x7000000, 0 ) ) return ;
	if( ( ew = work_get( 0, CHAIN_PIT, LIST_END ) ) ){
		ew->disp_flag = 1 ;
		ew->jmp_addr = bg_lv_main ;
		ew->obj = obj_dm00->obj[96] ;
		ew->pos = hud_lv_pos_tbl[no] ;
		ew->obj_flag = 0x10c11 ;
		ew->type = no ;
		ew->timer0 = 0 ;
		ew->timer1 = 0 ;
		ew->rot[0] = ew->rot[1] = ew->rot[2] = 0 ;
		ew->routine_1 = ew->routine_2 = ew->routine_3 = 0 ;
		ew->work1 = ew->work2 = ew->work3 = 0 ;
		ew->id = ew->sub_type = ew->dir = 0 ;
		ew->scale = hud_unit_vec ;
		ew->fade.r = ew->fade.g = ew->fade.b = 1.0f ;
		ew->acc.x = 0.0f ;
		ew->acc.y = 21845.0f ;
		ew->acc.z = 43690.0f ;
		ew->clash_key[0] = ew->clash_key[1] = ew->clash_key[2] = ew->clash_key[3] = 0 ;
	}
}

/* the colours a level's number blinks between (the first two); the rest are read elsewhere */
static FADE_COL hud_fade_tbl[] = {
	{ 1.0f, 0.0f, 1.0f, 0.875f },
	{ 1.0f, 0.25f, 1.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f, 0.0f },
	{ 1.0f, 0.0f, 1.0f, 1.0f },
	{ 1.0f, 1.0f, 0.5f, 0.0f },
	{ 1.0f, 0.0f, 0.0f, 1.0f },
	{ 1.0f, 1.0f, 1.0f, 0.0f },
	{ 1.0f, DOT_X( 0.375f ), 0.0f, 1.0f },
	{ 1.0f, 0.25f, 1.0f, 0.0f },
	{ 1.0f, 1.0f, 0.0f, 0.875f },
	{ 1.0f, 1.0f, 0.0f, 0.0f },
} ;

/****************************************************************/
void bg_clock_main( PLAYER_WORK *ew )
{
	int n = vs_sys_work.round_time ;

	if( ew->type == 0 ) n /= 10 ;
	else n %= 10 ;
	n += 85 ;
	ew->obj = obj_dm00->obj[n] ;
}

#ifdef MVC2_FIGHT_HUD
/* The PC HUD's meter keeps its state in the level's work, in whole numbers, so a rollback, a replay and both ends of
   a network game carry the same. bg_lv_set starts it at 0, and it runs in Classic too:
     timer0     the balance in points at the last update
     timer1     the red trail, in fortieths of a point, and routine_2 the updates left to it
     rot[0]     what the liquid stands at, in fortieths of a point (the work is never turned: obj_flag has no OBJ_ROT)
     work1      the updates the meter has run. The drawing's clock: it stops with the works, so with a pause too
     work2      how strong the stream runs, of HUD_POUR, and id the updates since it began to fall into its cell
     work3      the level whose colour the liquid has, HUD_TURN a level, and sub_type the updates left to its way
                there after a spend
     rot[1]     the fire at five levels: how far along the bar it has caught, of HUD_FIRE_CATCH
     dir        and how strong it burns, of HUD_FIRE_DIE
     routine_3  how far its flames have risen to the purple fire's height, of HUD_FIRE_RISE
     routine_1  and how far its colour has turned to purple, of HUD_FIRE_TURN
     rot[2]     the fire's own clock, HUD_FIRE_BEAT an update and more the higher it burns: kept here, since a clock
                multiplied by a speed that changes would jump
     clash_key  the smoke of the last two spends from a burning bar, two words each (they are a shot's in the works
                that hit; this one never does):
                [0] the update of the spend (work1), 0 for none. The smoke's age is counted from it, and it is the
                    number its shapes are drawn from, so that no two are alike
                [1] how far the fire had caught (rot[1]) and, 256 a step, its colour (routine_1)
                [2] and [3] the same of the other one */
#define HUD_POINT 40
#define HUD_CELL ( 144 * HUD_POINT )
#define HUD_FULL ( 5 * HUD_CELL )
#define HUD_POUR 256
#define HUD_FALL_MAX 30		/* a drop thrown up by the landing is down again within it */
#define HUD_TURN ( HUD_CELL / 4 )	/* a cell's last quarter turns the colour */
#define HUD_EBB 10
#define HUD_FIRE_CATCH 28
#define HUD_FIRE_DIE 24		/* long enough for the flames to cool into the smoke */
#define HUD_FIRE_RISE 24
#define HUD_FIRE_TURN 16
#define HUD_FIRE_BEAT 16
#define HUD_FIRE_HASTE 8	/* what the purple fire's clock gains on the orange one's */

/* In hit or block stun, as the training mode's display counts it (src/dc/training_api.c) */
static int hud_stun_ck( PLAYER_WORK *pl_w )
{
	if( !pl_w || !pl_w->be_flag || pl_w->routine_0 != PL_FIGHT ) return 0 ;
	if( pl_w->routine_1 == PL_DAMAGE || pl_w->routine_1 == PL_CAUGHT ) return 1 ;
	return pl_w->routine_1 == PL_NORM && ( pl_w->act_st == N_GUARD || pl_w->act_st == N_AIR_GUARD ) && pl_w->guard_timer > 0 ;
}

/* The stream swells and thins out over a few updates: towards the half of its strength at 3 points still to come */
static void hud_pour_step( PLAYER_WORK *ew, int left )
{
	int d = HUD_POUR * left / ( left + HUD_POINT * 3 ) - ew->work2 ;

	ew->work2 += d > 32 ? 32 : d < -10 ? -10 : d ;
}

/* The liquid pours up to the balance and drops to it at once. Before it rises in a cell the stream has to fall to what
   lies there, so the water at rest is never moved by one that has not landed. */
static void hud_liquid_step( PLAYER_WORK *ew, int target )
{
	int left = target - ew->rot[0], in = ew->rot[0] % HUD_CELL, step ;

	if( vs_sys_work.vs_st != VS_FIGHT || left < 0 ){
		ew->rot[0] = target ;
		ew->work2 = ew->id = 0 ;
		return ;
	}
	if( left ){
		if( !ew->work2 ) ew->id = 0 ;
		if( ew->id < HUD_FALL_MAX ) ew->id ++ ;
		if( ew->id * ew->id * HUD_CELL >= HUD_FALL * ( HUD_CELL - in ) ){
			step = left * 3 / 20 ;
			if( step < HUD_POINT * 2 / 5 ) step = HUD_POINT * 2 / 5 ;
			if( step > left ) step = left ;
			if( step >= HUD_CELL - in ){	/* full: the next cell's stream starts at its top */
				step = HUD_CELL - in ;
				ew->id = 0 ;
			}
			ew->rot[0] += step ;
		}
	}
	hud_pour_step( ew, left ) ;
}

/* The colour goes with the liquid, but after a spend it takes HUD_EBB updates to its new level */
static void hud_colour_step( PLAYER_WORK *ew )
{
	int over = ew->rot[0] % HUD_CELL - ( HUD_CELL - HUD_TURN ) ;
	int goal = ew->rot[0] / HUD_CELL * HUD_TURN + ( over > 0 ? over : 0 ), left = ew->sub_type ;

	if( left && ew->work3 > goal ) ew->work3 -= ( ew->work3 - goal + left - 1 ) / left ;
	else ew->work3 = goal ;
	if( left ) ew->sub_type -- ;
}

static int hud_smoke_age( PLAYER_WORK *ew, int no )
{
	int from = ew->clash_key[no * 2] ;

	return from && ew->work1 - from < HUD_SMOKE_LIFE ? ew->work1 - from : HUD_SMOKE_LIFE ;
}

/* A burning bar was spent from: its fire goes out into smoke, also one that caught again before it was out, as long as it
   stood at least half as high as it can. One that had only just gone out into smoke when it caught again has it already.
   What drains a point or two at a time gets none while an earlier one is up: it would leave no place for a spend's own,
   which is a quarter level at least, less what comes in with it.
   With two still up, which takes two refills within one's life, the third fire goes out into what is there, since nothing
   that can be seen may be taken away. */
static void hud_smoke_set( PLAYER_WORK *ew )
{
	int a = hud_smoke_age( ew, 0 ), b = hud_smoke_age( ew, 1 ), no = a < HUD_SMOKE_LIFE ;

	if( vs_sys_work.vs_st != VS_FIGHT || ew->dir * 2 < HUD_FIRE_DIE ) return ;
	if( ( a < HUD_SMOKE_LIFE || b < HUD_SMOKE_LIFE ) && HUD_FULL - ew->rot[0] < HUD_CELL / 8 ) return ;
	if( a < HUD_FIRE_DIE || b < HUD_FIRE_DIE || ( a < HUD_SMOKE_LIFE && b < HUD_SMOKE_LIFE ) ) return ;
	ew->clash_key[no * 2] = ew->work1 ;
	ew->clash_key[no * 2 + 1] = ew->rot[1] | ew->routine_1 << 8 ;
}

/* The fire catches once the liquid is at the top, and dies down when some is spent */
static void hud_fire_step( PLAYER_WORK *ew )
{
	if( ew->rot[0] >= HUD_FULL ){
		if( !ew->rot[1] ) ew->dir = HUD_FIRE_DIE ;
		if( ew->rot[1] < HUD_FIRE_CATCH ) ew->rot[1] ++ ;
		if( ew->dir < HUD_FIRE_DIE ) ew->dir ++ ;
	} else if( ew->dir ){
		hud_smoke_set( ew ) ;
		if( !-- ew->dir ) ew->rot[1] = 0 ;
	}
}

/* Purple (Psycho Power) while the side has the opponent in stun and is not in it itself, orange (Phoenix Force) at any
   other time. The flames follow that at once and the colour follows the flames, once they are half way: they climb before
   it turns and sink before it turns back, and a short gap in a string only makes them dip. This runs whether the bar burns
   or not, so one that fills up in its owner's combo catches in purple. A fire that dies keeps the colour it burned in, and so
   does its smoke: the hyper that was paid for with it strikes while it goes out. */
static void hud_fire_colour_step( PLAYER_WORK *ew )
{
	int hits = !hud_stun_ck( vs_sys_work.team_w[ew->type][0] ) && hud_stun_ck( vs_sys_work.team_w[ew->type ^ 1][0] ) ;

	if( hits ){
		if( ew->routine_3 < HUD_FIRE_RISE ) ew->routine_3 ++ ;
	} else if( ew->routine_3 ) ew->routine_3 -- ;
	if( ew->dir && ew->rot[0] < HUD_FULL ) return ;
	if( ew->routine_3 * 2 > HUD_FIRE_RISE ){
		if( ew->routine_1 < HUD_FIRE_TURN ) ew->routine_1 ++ ;
	} else if( ew->routine_1 ) ew->routine_1 -- ;
}

/* One a frame, also in a frame that runs the works twice (play_move, src/s_play.c) */
static void hud_clock_step( PLAYER_WORK *ew )
{
	if( vs_sys_work.speed_flag ) return ;
	ew->work1 ++ ;
	ew->rot[2] += HUD_FIRE_BEAT + HUD_FIRE_HASTE * ew->routine_3 / HUD_FIRE_RISE ;
}

/* The state above, for the meter that is drawn next */
void hud_meter_liquid( PLAYER_WORK *ew )
{
	HudLiquid l ;

	l.tick = ew->work1 ;
	l.shown = ew->rot[0] / ( Float )HUD_POINT ;
	l.level = ew->work3 / ( Float )HUD_TURN ;
	l.pour = ew->work2 / ( Float )HUD_POUR ;
	l.fall = ew->id ;
	l.spent = ew->sub_type / ( Float )HUD_EBB ;
	l.caught = ew->rot[1] / ( Float )HUD_FIRE_CATCH ;
	l.burn = ew->dir / ( Float )HUD_FIRE_DIE ;
	l.rise = ew->routine_3 / ( Float )HUD_FIRE_RISE ;
	l.psycho = ew->routine_1 / ( Float )HUD_FIRE_TURN ;
	l.beat = ew->rot[2] / ( Float )HUD_FIRE_BEAT ;
	host_hud_liquid( &l ) ;
}

void hud_meter_smoke( PLAYER_WORK *ew )
{
	HudSmoke s ;
	int no ;

	for( no = 0 ; no < HUD_SMOKES ; no ++ ){
		s.of[no].age = hud_smoke_age( ew, no ) ;
		s.of[no].seed = ew->clash_key[no * 2] ;
		s.of[no].caught = ( ew->clash_key[no * 2 + 1] & 0xff ) / ( Float )HUD_FIRE_CATCH ;
		s.of[no].psycho = ( ew->clash_key[no * 2 + 1] >> 8 ) / ( Float )HUD_FIRE_TURN ;
	}
	host_hud_smoke( &s ) ;
}

static void hud_meter_step( PLAYER_WORK *ew, int lv )
{
	int points = lv >= 5 ? 720 : lv * 144 + vs_sys_work.gauge[ew->type] ;

	int target = points * HUD_POINT ;

	/* Hold a spend for 8 ticks, then catch up over 40. A second spend keeps
	   the first trail. A gain that overtakes it cancels the trail. */
	if( vs_sys_work.vs_st != VS_FIGHT || target >= ew->timer1 ){
		ew->timer1 = target ;
		ew->routine_2 = 0 ;
	} else if( points < ew->timer0 ){
		ew->routine_2 = 48 ;
		ew->sub_type = HUD_EBB ;
	} else if( ew->routine_2 ){
		int left = ew->routine_2 -- ;
		if( left <= 40 ) ew->timer1 -= ( ew->timer1 - target + left - 1 ) / left ;
	}
	ew->timer0 = points ;
	hud_clock_step( ew ) ;
	hud_liquid_step( ew, target ) ;
	hud_colour_step( ew ) ;
	hud_fire_step( ew ) ;
	hud_fire_colour_step( ew ) ;
}
#endif

/****************************************************************/
/*			The number grows and its colour runs through the	*/
/*			three phases at the top level, and blinks			*/
/*			between two colours below it						*/
/****************************************************************/
void bg_lv_main( PLAYER_WORK *ew )
{
	int lv = vs_sys_work.gauge_level[ew->type] ;
	Float s ;
	Float lo, d ;
	FADE_COL *tbl ;

#ifdef MVC2_FIGHT_HUD
	hud_meter_step( ew, lv ) ;
#endif
	if( lv >= 5 ) lv = 5 ;
	if( lv >= 5 ){
		ew->scale.x = ew->scale.y = nlSin( bg_ang2 ) / 16.0f + 1.25f ;
	} else {
		ew->scale = hud_unit_vec ;
	}
	if( lv >= 5 ){
		ew->fade.r = nlSin( bg_ang2 + ( int )ew->acc.x ) / 2.0f + 0.5f ;
		ew->fade.g = nlSin( bg_ang2 + ( int )ew->acc.y ) / 2.0f + 0.5f ;
		ew->fade.b = nlSin( bg_ang2 + ( int )ew->acc.z ) / 2.0f + 0.5f ;
	} else {
		s = nlSin( bg_ang0 ) / 2.0f + 0.5f ;
		tbl = hud_fade_tbl ;
		lo = tbl[1].r ;
		d = tbl[0].r - lo ;
		ew->fade.r = lo + d * s ;
		lo = tbl[1].g ;
		d = tbl[0].g - lo ;
		ew->fade.g = lo + d * s ;
		lo = tbl[1].b ;
		d = tbl[0].b - lo ;
		ew->fade.b = lo + d * s ;
	}
	if( lv >= 5 ) lv = 9 ;
	ew->obj = obj_dm00->obj[96 + lv] ;
}

#ifdef TARGET_DC
/****************************************************************/
/*			The clock's mark when there is no time limit		*/
/****************************************************************/
void bg_clock_inf_main( PLAYER_WORK *ew )
{
}
#endif

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "bg_hud.c" End of File	*/
