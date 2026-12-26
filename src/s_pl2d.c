/* Shuma-Gorath (character 2d): command checks, normal attacks, dashes, appearance, win poses,
   special moves and hyper combos, throws and the partner moves. */
#include "player.h"
#include "pl_char.h"
#include "pl_color.h"
#include "pl_tag.h"
#include "pl_pds.h"
#include "pl2d_def.h"

void pl2d_main( PLAYER_WORK *pl_w );
void pl2d_com_ck( PLAYER_WORK *pl_w );
void pl2d_atck_set( PLAYER_WORK *pl_w );
void pl2d_atck( PLAYER_WORK *pl_w );
void pl2d_dash( PLAYER_WORK *pl_w );
void pl2d_noki( PLAYER_WORK *pl_w );
void pl2d_appear( PLAYER_WORK *pl_w );
void pl2d_win( PLAYER_WORK *pl_w );
void pl2d_sp_atck( PLAYER_WORK *pl_w );
PLAYER_WORK *pl2d_catch_ck( PLAYER_WORK *pl_w );
void pl2d_catch_set( PLAYER_WORK *pl_w );
void pl2d_catch( PLAYER_WORK *pl_w );
void pl2d_hold( PLAYER_WORK *pl_w );
int pl2d_delay_ck( PLAYER_WORK *pl_w );
void pl2d_t_kick( PLAYER_WORK *pl_w );
void pl2d_upper( PLAYER_WORK *pl_w );
void pl2d_sp_unison( PLAYER_WORK *pl_w );
void pl2d_sp_gattai( PLAYER_WORK *pl_w );
void pl2d_sp_assist( PLAYER_WORK *pl_w );
void pl2d_sp_zero( PLAYER_WORK *pl_w );

/* each attack's table */
static Sint8 lp_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 mp_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 hp_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 lk_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 mk_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 hk_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 sj_lp_tbl[4] = {  1,  2,  0,  2 } ;
static Sint8 sj_mp_tbl[4] = { -1,  2,  1,  2 } ;
static Sint8 sj_hp_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 sj_lk_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 sj_mk_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 sj_hk_tbl[4] = { -1, -1, -1, -1 } ;

/* commands: time or steps, kind, the special move, then the stick and buttons */
static Uint16 com_ray[] = { 51, COM_GROUND, pl2d_sp_ray, 0, KEY_DOWN, KEY_UP, KEY_PUNCH } ;
static Uint16 com_stare[] = { 40, COM_GROUND, pl2d_sp_stare, 0, KEY_BACK, KEY_FORWARD, KEY_PUNCH } ;	/* Mystic Stare */
static Uint16 com_smash[] = { 3, 0, pl2d_sp_smash, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;	/* Mystic Smash */
static Uint16 com_devital[] = { 5, COM_GROUND, pl2d_sp_devital, 0, KEY_FORWARD, KEY_DOWN | KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_KICK } ;	/* Devitalization */
static Uint16 com_chaos[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, pl2d_sp_chaos, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ;	/* Chaos Dimension */
static Uint16 com_hsmash[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, pl2d_sp_hsmash, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ;	/* Hyper Mystic Smash */
static Uint16 com_hray[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, pl2d_sp_hray, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_PUNCH } ;	/* Hyper Mystic Ray */

static Uint16 com_sniper_lp[] = { 70, 0, pl2d_sp_sniper, 0, KEY_LP } ;	/* Mystic Sniper: held this many frames, then let go. A reader for each button, so that one cannot take over the other's hold */
static Uint16 com_sniper_hp[] = { 70, 0, pl2d_sp_sniper, 0, KEY_HP } ;
#define SNIPER_SJUMP_MAX	2	/* Snipers in one super jump, both kinds together */
#define HSNIPER_HOLD	70	/* Hyper Mystic Sniper: LP and HP down together this many frames, then either let go (hsniper_hold) */
#define HSNIPER_HOLD_READY	35	/* the same when one of them had Mystic Sniper's charge ready at the press of the other */

/* the win pose for each of 16 random numbers */
static Sint8 win_tbl[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1 } ;

/* The drag: from the Smash's first clean hit the opponent stays at one place from him down to the floor */
#define SMASH_HITS		5		/* its hits, as many as he and his four after-images have without it */
#define SMASH_HIT_WAIT	3		/* the fewest frames between two of them */
#define SMASH_HIT_STOP	2		/* the hit stop of those after the first */
/* the opponent's place from him: ahead, and lower by their height (a flying body is drawn that far above its feet), so
   that the body is in front of the hit box */
#define SMASH_OFS_X		DOT_X( 30.0f )
#define SMASH_OFS_Y( em )	( -( ( em )->size_top * ( em )->scale.y ) )
#define SMASH_WALL		285.0f	/* the screen's walls, from the camera's eye (pl_wall_ck) */
/* The Smash cancelled from an air normal that hit */
#define SMASH_CHASE		12		/* frames he may fly at the opponent */
#define SMASH_CHASE_X	DOT_X( 20.0f )	/* the speed, at most */
#define SMASH_CHASE_Y	DOT_Y( 24.0f )

static Sint32 smash_spd_0[12] = {
	0xfff98000, 0x00000000, 0x0007e000, 0xffff7000,
	0xfff90000, 0x00000000, 0x000d0000, 0xffff7000,
	0xfff98000, 0x00000000, 0x000b0000, 0xffff7000,
} ;
static Sint32 smash_spd_1[12] = {
	0xfffb8000, 0x00000000, 0x00000000, 0xffff9000,
	0xfff90000, 0x00000000, 0x00040000, 0xffff9000,
	0xfffa0000, 0x00000000, 0x00020000, 0xffff9000,
} ;
static Sint32 *smash_spd_tbl[2] = { smash_spd_0, smash_spd_1 } ;
static Sint16 chaos_ofs_tbl[12] = { -72, 48, -88, 40, -96, 80, -48, 48, -64, 0, -80, 96 } ;

static void ( *pl2d_tbl[28])( PLAYER_WORK *pl_w ) = {
	pl2d_main,
	pl2d_com_ck,
	pl2d_atck_set,
	pl2d_atck,
	pl2d_dash,
	pl2d_noki,
	pl2d_appear,
	pl2d_win,
	pl2d_sp_atck,
	( void ( * )( PLAYER_WORK *pl_w ) )pl2d_catch_ck,	/* returns a value */
	pl2d_catch_set,
	pl2d_catch,
	pl2d_hold,
	( void ( * )( PLAYER_WORK *pl_w ) )pl2d_delay_ck,
	pl2d_t_kick,
	pl2d_upper,
	pl2d_sp_unison,
	pl2d_sp_gattai,
	pl2d_sp_assist,
	pl2d_sp_zero,
} ;

static Uint8 ray_ck( PLAYER_WORK *pl_w );
static Uint8 sniper_ck( PLAYER_WORK *pl_w );
static Uint8 hsniper_ck( PLAYER_WORK *pl_w );
static void sniper_hold_keep( PLAYER_WORK *pl_w );
static int dive_hit_ck( PLAYER_WORK *pl_w );
static void dive_sniper_ck( PLAYER_WORK *pl_w );
static Uint8 stare_ck( PLAYER_WORK *pl_w );
static void stare_second_ck( PLAYER_WORK *pl_w );
static Uint8 smash_ck( PLAYER_WORK *pl_w );
static Uint8 devital_ck( PLAYER_WORK *pl_w );
static Uint8 chaos_ck( PLAYER_WORK *pl_w );
static Uint8 hsmash_ck( PLAYER_WORK *pl_w );
static Uint8 hray_ck( PLAYER_WORK *pl_w );
static Uint8 chouhatsu_ck( PLAYER_WORK *pl_w );
static Uint8 snapback_ck( PLAYER_WORK *pl_w );
static int hsmash_delay_ck( PLAYER_WORK *pl_w );
static int hray_delay_ck( PLAYER_WORK *pl_w );
static int hsniper_delay_ck( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_tbl_set( PLAYER_WORK *pl_w )
{
	int i ;
	void ( **tbl )( PLAYER_WORK *pl_w ) = pl_w->pl_tbl ;

	for( i = 0 ; i < 28 ; i++ ) tbl[i] = pl2d_tbl[i] ;
}

/****************************************************************/
/*			Commands: only the hyper combos and throws while	*/
/*			powered up											*/
/****************************************************************/
void pl2d_com_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( pl_w->char_no.w == 0x0201 || lw->dive_flag ){	/* the back dash and the dive take no command, but for a Sniper once the dive has hit */
		if( lw->dive_flag && dive_hit_ck( pl_w ) ) dive_sniper_ck( pl_w ) ;
		else sniper_hold_keep( pl_w ) ;
		return ;
	}
	stare_second_ck( pl_w ) ;
	if( !lw->power_step && pl_v_combi_ck( pl_w ) ) return ;
	if( pl_assist_ck( pl_w ) ) return ;
	if( pl_change_ck( pl_w ) ) return ;
	if( pl_vcounter_ck( pl_w ) ) return ;
	if( !lw->power_step ){
		if( chaos_ck( pl_w ) ) return ;
		if( hsmash_ck( pl_w ) ) return ;
		if( hray_ck( pl_w ) ) return ;
		if( hsniper_ck( pl_w ) ) return ;	/* before Mystic Sniper, whose holds its own release ends */
		if( ray_ck( pl_w ) ) return ;
		if( stare_ck( pl_w ) ) return ;
		if( smash_ck( pl_w ) ) return ;
		if( devital_ck( pl_w ) ) return ;
		if( sniper_ck( pl_w ) ) return ;
		if( chouhatsu_ck( pl_w ) ) return ;
		if( snapback_ck( pl_w ) ) return ;
	} else sniper_hold_keep( pl_w ) ;
	pl_dash_ck( pl_w ) ;
	pl_sjump_ck( pl_w ) ;
}

#define SNIPER_HELD	20	/* a punch held this many frames is being held for a Sniper */

static Uint16 sniper_held_sw( Uint16 *com, COM_WORK *cw )
{
	if( cw->step == 2 || ( cw->step == 1 && cw->timer <= ( int )com[0] - SNIPER_HELD ) ) return com[4] ;
	return 0 ;
}

/*==============================================================*/
/*			His charge moves read without a punch held for a	*/
/*			Sniper: it does not start one, and the other punch	*/
/*			can, so that a Sniper may be held through a Stare	*/
/*==============================================================*/
static Uint8 tame_punch_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 sw = pl_w->pl_sw_new ;
	Uint8 ok ;

	if( !pl_w->cpu_flag )
		pl_w->pl_sw_new &= ~( sniper_held_sw( com_sniper_lp, &pl_w->com_w7 ) | sniper_held_sw( com_sniper_hp, &pl_w->com_w8 ) ) ;
	ok = com_tame_ck( pl_w, com, cw ) ;
	pl_w->pl_sw_new = sw ;
	return ok ;
}

/*==============================================================*/
static Uint8 ray_ck( PLAYER_WORK *pl_w )
{
	COM_WORK *cw = &pl_w->com_w5 ;

	if( !tame_punch_ck( pl_w, com_ray, cw ) ) return 0 ;
	/* Older discs lack the complete sweep and its recovery frames. */
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	com_sw_set( pl_w, cw ) ;
	if( cw->sw == KEY_PUNCH ) pl_w->atck_level = 2 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_ray ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

static Uint8 stare_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !tame_punch_ck( pl_w, com_stare, &pl_w->com_w0 ) ) return 0 ;
	if( lw->orb_flag ) return 0 ;
	if( lw->power_step ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w0 ) ;
	if( pl_w->com_w0.sw == KEY_PUNCH ) pl_w->atck_level = 2 ;
	pl_w->timer1 = pl_w->cpu_flag ? 0 : 2 ;	/* the frames left for the other punch (stare_second_ck) */
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_stare ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/*==============================================================*/
/*			The other punch, up to two frames after the first,	*/
/*			still makes the LP+HP Stare. Asked every frame, the	*/
/*			hit stop's too: a Stare that cancels a hit begins	*/
/*			only after it										*/
/*==============================================================*/
static void stare_second_ck( PLAYER_WORK *pl_w )
{
	Sint8 ctr = pl_w->cg_ctr ;

	if( pl_w->act_st != N_SPECIAL || pl_w->pl_sp_type != pl2d_sp_stare || pl_w->routine_2 > 1 || pl_w->routine_3 ) return ;
	if( !pl_w->timer1 ) return ;
	pl_w->timer1 -- ;
	if( !( pl_w->pl_sw_new & ~pl_w->pl_sw_old & KEY_PUNCH ) || ( pl_w->pl_sw_new & KEY_PUNCH ) != KEY_PUNCH ) return ;
	if( pl_w->routine_2 && !pl_w->atck_level ){
		/* LP's first frame (2 ticks) is still showing: it becomes HP's (6 ticks), less the ticks gone by */
		pl_char_set( pl_w, Char_Special, 2 ) ;
		pl_w->cg_ctr -= 2 - ctr ;
	}
	pl_w->atck_level = 2 ;
	pl_w->timer1 = 0 ;
}

/*==============================================================*/
/*			Whether an air normal of his has just hit an		*/
/*			opponent who is still flying from it				*/
/*==============================================================*/
static int smash_combo_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;

	if( pl_w->pl_stance != STANCE_AIR || pl_w->act_st != N_NML_ATCK ) return 0 ;
	if( !( pl_w->hit_flag & HR_HIT ) || ( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) ) return 0 ;
	return em->routine_1 == PL_DAMAGE && em->dm_at_w == pl_w && em->pl_stance == STANCE_AIR && em->vital_new ;
}

/****************************************************************/
/*			The Smash and Mystic Sniper (not its hyper) also	*/
/*			cancel the aerial finisher, whose					*/
/*			flying screen refuses every special move (com_ok,	*/
/*			src/pl_com.c)										*/
/****************************************************************/
int pl2d_finisher_ck( PLAYER_WORK *pl_w, int sp )
{
	return pl_w->pl_type == PL_SHUMA_GORATH && ( sp == pl2d_sp_smash || sp == pl2d_sp_sniper ) && smash_combo_ck( pl_w ) ;
}

/*==============================================================*/
static Uint8 smash_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !com_nml_ck( pl_w, com_smash, &pl_w->com_w1 ) ) return 0 ;
	if( pl_w->jump_com_cnt || lw->power_step ) return 0 ;
	lw->chase_tm = smash_combo_ck( pl_w ) ? SMASH_CHASE : 0 ;
	com_sw_set( pl_w, &pl_w->com_w1 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_smash ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/****************************************************************/
/*			Mystic Sniper's cancels out of his own special		*/
/*			moves, for sp_ok_common_ck (src/pl_com.c): Mystic	*/
/*			Smash from its flight on, also when it misses, and	*/
/*			Mystic Stare once the eyes have left him, for a		*/
/*			quarter of a level (sniper_ck pays it), or for the	*/
/*			hyper's own level alone. Out of the dive (j.2HK)	*/
/*			that has hit it is free, as out of any normal.		*/
/*			2: whatever the animation's no-attack flag says		*/
/****************************************************************/
Uint8 pl2d_sp_cancel_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !lw->cancel_to ) return 0 ;
	if( pl_w->act_st == N_NML_ATCK ) return lw->dive_flag && dive_hit_ck( pl_w ) ? 2 : 0 ;
	if( lw->cancel_to == pl2d_sp_sniper && *pl_w->gauge_level * 144 + *pl_w->gauge < PL2D_SNIPER_COST ) return 0 ;
	if( pl_w->pl_sp_type == pl2d_sp_smash ) return pl_w->routine_2 == 2 || ( pl_w->routine_2 == 1 && pl_w->routine_3 ) ? 2 : 0 ;	/* not in smash_start */
	if( pl_w->pl_sp_type == pl2d_sp_stare ) return pl_w->routine_2 == 2 && pl_w->routine_3 ? 2 : 0 ;
	return 0 ;
}

/*==============================================================*/
/*			LP and HP held together, HSNIPER_HOLD frames or,	*/
/*			when one punch's charge for Mystic Sniper was ready	*/
/*			at the press of the other, HSNIPER_HOLD_READY (cnt:	*/
/*			the frames it asks), then either let go: 1 for		*/
/*			the 10 frames the release is kept, until the caller	*/
/*			takes it (step 0). With a gauge level it is the		*/
/*			hyper's alone: each button's own hold for Mystic	*/
/*			Sniper starts again. In a Mystic Stare, too short	*/
/*			to hold both in, a punch charged before it and the	*/
/*			one that made it count, that one from 20 frames.	*/
/*			Asked every frame									*/
/*==============================================================*/
static int hsniper_hold( PLAYER_WORK *pl_w, Uint16 sw )
{
	COM_WORK *cw = &pl_w->com_w9 ;
	int down = ( sw & KEY_PUNCH ) == KEY_PUNCH ;

	if( pl_w->cpu_flag ) return 0 ;	/* the computer does not use it */
	switch( cw->step ){
	case 0:
		if( !down ) return 0 ;
		cw->step = 1 ;
		/* off the screen (pl2d_wait_hold) each punch's own hold is not read */
		cw->cnt = pl_w->be_flag && ( pl_w->com_w7.step == 2 || pl_w->com_w8.step == 2 ) ? HSNIPER_HOLD_READY : HSNIPER_HOLD ;
		cw->timer = cw->cnt ;
		return 0 ;
	case 1:
		if( -- cw->timer <= 0 ) cw->step = 2 ;
		else if( !down ) cw->step = 0 ;
		else if( pl_w->act_st == N_SPECIAL && pl_w->pl_sp_type == pl2d_sp_stare && cw->timer <= cw->cnt - SNIPER_HELD
				&& ( pl_w->com_w7.step == 2 || pl_w->com_w8.step == 2 ) ) cw->step = 2 ;
		return 0 ;
	case 2:
		if( down ) return 0 ;
		cw->step = 0 ;
		if( !*pl_w->gauge_level ) return 0 ;
		pl_w->com_w7.step = pl_w->com_w8.step = 0 ;
		cw->step = 3 ;
		cw->timer = 10 ;
		return 1 ;
	default:
		if( vs_sys_work.game_stop || -- cw->timer > 0 ) return 1 ;	/* a hyper combo's freeze keeps it for its end */
		cw->step = 0 ;
		return 0 ;
	}
}

/****************************************************************/
/*			The same while he waits off the screen, from the	*/
/*			pad itself (pl_work_move, src/pl_team.c): a hold	*/
/*			begun before the point's hyper combo, or in its		*/
/*			freeze, brings him in with his (hsniper_delay_ck)	*/
/****************************************************************/
void pl2d_wait_hold( PLAYER_WORK *pl_w )
{
	hsniper_hold( pl_w, pl_w->pad_sw.now ) ;
}

/*==============================================================*/
/*			Hyper Mystic Sniper, wherever a hyper combo may		*/
/*			start, and out of Mystic Smash and Mystic Stare as	*/
/*			Mystic Sniper (pl2d_sp_cancel_ck)					*/
/*==============================================================*/
static Uint8 hsniper_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	int jump = pl_w->pl_stance == STANCE_AIR && !pl_w->sjump_flag ;
	Uint8 ok ;

	if( !hsniper_hold( pl_w, pl_w->pl_sw_new ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	if( jump && pl_w->jump_com_cnt ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR && lw->sniper_cnt >= SNIPER_SJUMP_MAX ) return 0 ;	/* also in the dive, which ends the super jump (sjump_flag) */
	if( pl_w->act_st == N_SPECIAL && pl_w->pl_sp_type == pl2d_sp_devital ) return 0 ;	/* its throw leaves them lying for longer than the startup */
	lw->cancel_to = pl2d_sp_hsniper ;
	ok = sp_ok_hyper_ck( pl_w ) || sp_ok_ck( pl_w ) ;
	lw->cancel_to = 0 ;
	if( !ok ) return 0 ;
	pl_w->com_w9.step = 0 ;
	if( jump ) pl_w->jump_com_cnt ++ ;
	else if( pl_w->pl_stance == STANCE_AIR ) lw->sniper_cnt ++ ;
	pl_w->atck_pk = 0 ;
	pl_w->atck_level = 1 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_hsniper ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
/*			LP or HP held and let go, on the ground or in the	*/
/*			air (once a jump, SNIPER_SJUMP_MAX in a super jump)	*/
/*==============================================================*/
static Uint8 sniper_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	Uint8 lp, hp ;

	lw->cancel_to = pl2d_sp_sniper ;
	lp = com_hold_ck( pl_w, com_sniper_lp, &pl_w->com_w7 ) ;
	hp = com_hold_ck( pl_w, com_sniper_hp, &pl_w->com_w8 ) ;
	lw->cancel_to = 0 ;
	if( !lp && !hp ) return 0 ;
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;	/* older discs lack the aiming poses */
	if( pl_w->pl_stance == STANCE_AIR && ( lw->sniper_cnt >= SNIPER_SJUMP_MAX || ( !pl_w->sjump_flag && pl_w->jump_com_cnt ) ) ) return 0 ;
	if( pl_w->act_st == N_SPECIAL && !pl_gauge_pay( pl_w, PL2D_SNIPER_COST ) ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR && !pl_w->sjump_flag ) pl_w->jump_com_cnt ++ ;
	else if( pl_w->pl_stance == STANCE_AIR ) lw->sniper_cnt ++ ;
	if( smash_combo_ck( pl_w ) ) pl_w->target_w->fly_screen_flag = 0 ;	/* an aerial finisher's */
	pl_w->atck_pk = 0 ;
	pl_w->atck_level = hp ? 1 : 0 ;	/* the same move from either */
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_sniper ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/*==============================================================*/
/*			The same holds where no Sniper may start: the		*/
/*			charge goes on, and a release still runs out		*/
/*==============================================================*/
static void sniper_hold_keep_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint8 step = cw->step ;

	if( !com_hold_ck( pl_w, com, cw ) ) return ;
	if( step == 2 ) cw->timer = 10 ;	/* let go now: as com_hold_release (src/pl_com.c) keeps a refused one */
	cw->step = 3 ;
}

static void sniper_hold_keep( PLAYER_WORK *pl_w )
{
	hsniper_hold( pl_w, pl_w->pl_sw_new ) ;
	sniper_hold_keep_sw( pl_w, com_sniper_lp, &pl_w->com_w7 ) ;
	sniper_hold_keep_sw( pl_w, com_sniper_hp, &pl_w->com_w8 ) ;
}

/*==============================================================*/
/*			The dive (j.2HK) has hit a player who did not		*/
/*			guard and whose armour did not take it (pl_damage)	*/
/*==============================================================*/
static int dive_hit_ck( PLAYER_WORK *pl_w )
{
	return ( pl_w->hit_flag & HR_HIT ) && !( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) ;
}

/*==============================================================*/
/*			A Sniper of either kind out of a dive that has hit.	*/
/*			The dive falls through the floor before it bounces,	*/
/*			where no move can start: a release waits there		*/
/*			for the bounce. The limit of one a normal jump		*/
/*			holds: after a Sniper or a Smash he has no normal	*/
/*			left to dive with. A super jump's two count on		*/
/*			through the dive (sniper_cnt)						*/
/*==============================================================*/
static void dive_sniper_ck( PLAYER_WORK *pl_w )
{
	COM_WORK *cw[3] = { &pl_w->com_w7, &pl_w->com_w8, &pl_w->com_w9 } ;
	int i ;

	if( pl_w->pl_stance == STANCE_AIR && !( pl_w->pos.y > pl_w->ground_y ) ){
		sniper_hold_keep( pl_w ) ;
		for( i = 0 ; i < 3 ; i ++ ) if( cw[i]->step == 3 ) cw[i]->timer = 10 ;
		return ;
	}
	if( hsniper_ck( pl_w ) ) return ;
	sniper_ck( pl_w ) ;
}

/*==============================================================*/
static Uint8 devital_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_devital, &pl_w->com_w2 ) ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w2 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_devital ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/*==============================================================*/
/*			A hyper combo of three levels						*/
/*==============================================================*/
static Uint8 chaos_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !com_nml_ck( pl_w, com_chaos, &pl_w->com_w3 ) ) return 0 ;
	if( *pl_w->gauge_level < 3 ) return 0 ;
	if( lw->power_step ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w4 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_chaos ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 hsmash_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !com_nml_ck( pl_w, com_hsmash, &pl_w->com_w4 ) ) return 0 ;
	if( *pl_w->gauge_level < 1 ) return 0 ;
	if( lw->power_step ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w4 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_hsmash ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 hray_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !com_nml_ck( pl_w, com_hray, &pl_w->com_w6 ) ) return 0 ;
	if( *pl_w->gauge_level < 1 ) return 0 ;
	if( lw->power_step ) return 0 ;
	/* Older discs lack the complete sweep and its recovery frames. */
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w6 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_hray ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 chouhatsu_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !pl_chouhatsu_ck( pl_w, 6 ) ) return 0 ;
	if( lw->power_step ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_chouhatsu ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 snapback_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !pl_snapback_ck( pl_w ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( lw->power_step ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 0 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_snapback ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/****************************************************************/
/*			Hyper combos entered during another move, done		*/
/*			when it ends										*/
/****************************************************************/
int pl2d_delay_ck( PLAYER_WORK *pl_w )
{
	if( hsmash_delay_ck( pl_w ) ) return 1 ;
	if( hray_delay_ck( pl_w ) ) return 1 ;
	if( hsniper_delay_ck( pl_w ) ) return 1 ;
	return 0 ;
}

/*==============================================================*/
static int hsmash_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_hsmash, &pl_w->com_w4 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->delay_sp_type = pl2d_sp_hsmash ;
	return 1 ;
}

/*==============================================================*/
static int hray_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_hray, &pl_w->com_w6 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ) return 0 ;
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	pl_w->delay_sp_type = pl2d_sp_hray ;
	return 1 ;
}

/*==============================================================*/
/*			The release that pl2d_wait_hold keeps				*/
/*==============================================================*/
static int hsniper_delay_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->com_w9.step != 3 ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	pl_w->com_w9.step = 0 ;
	pl_w->delay_sp_type = pl2d_sp_hsniper ;
	return 1 ;
}

static void flag_clr( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void power_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void catch_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void dive_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void punch_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static int sniper_step( PLAYER_WORK *pl );
static void smash_drag_ck( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void sniper_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );

/****************************************************************/
void pl2d_main( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	flag_clr( pl_w, lw ) ;
	power_color( pl_w, lw ) ;
	catch_color( pl_w, lw ) ;
	dive_color( pl_w, lw ) ;
	punch_color( pl_w, lw ) ;
	smash_drag_ck( pl_w, lw ) ;
	if( pl_w->pl_stance != STANCE_AIR ) lw->sniper_cnt = pl_w->jump_com_cnt = 0 ;	/* a Sniper out of a ground Smash's flight counts one too, and no jump comes to clear it */
	if( lw->sniper_tilt && !sniper_step( pl_w ) ){	/* cut short: upright at once */
		pl_w->rot[2] = 0 ;
		pl_w->rot_ofs_x = pl_w->rot_ofs_y = 0.0f ;
		lw->sniper_tilt = 0 ;
	}
	sniper_color( pl_w, lw ) ;
}

/*==============================================================*/
static void flag_clr( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( !lw->orb_fire_flag ) lw->orb_flag = 0 ;
}

/*==============================================================*/
/*			The power-up's colour cycle, until it runs out		*/
/*			or he is knocked down								*/
/*==============================================================*/
static void power_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( !lw->power_step ) return ;
	if( pl_w->act_st == N_CHANGE || pl_w->act_st == N_WIN || !pl_w->vital_new ) lw->power_timer = 1 ;
	if( !-- lw->power_timer ){
		lw->power_step = 0 ;
		lw->col_timer = 0 ;
		lw->col_cnt = 0 ;
		pl_color_set( pl_w, PC_DEFAULT ) ;
		return ;
	}
	if( !-- lw->col_cnt ){
		lw->col_cnt = 8 ;
		ef_color_set( pl_w, 0, pl_w->pl_color * 48 + lw->col_no + 37, 2 ) ;
		lw->col_no += lw->power_step ;
		if( !lw->col_no || lw->col_no == 4 ) lw->power_step = -lw->power_step ;
	}
}

/*==============================================================*/
static void catch_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( pl_w->char_no.b.grp == Char_Catch && pl_w->char_no.b.no == 2 ){
		if( pl_w->timer0 ){
			ef_color_set( pl_w, 0, pl_w->pl_color * 48 + lw->col_cnt + 20, 1 ) ;
			if( !-- lw->col_timer ){
				lw->col_timer = 9 ;
				lw->col_no = -lw->col_no ;
			}
			lw->col_cnt += lw->col_no ;
		} else pl_color_set( pl_w, PC_DEFAULT ) ;
	}
}

/*==============================================================*/
static void dive_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( !lw->dive_flag ) return ;
	lw->dive_flag = 0 ;
	if( pl_w->char_no.b.grp == Char_Jump_K && pl_w->char_no.b.no == 5 ){
		lw->dive_flag = 1 ;
		ef_color_set( pl_w, 0, pl_w->pl_color * 48 + pl_w->cg_type + 5, 1 ) ;
	} else {
		pl_color_set( pl_w, PC_DEFAULT ) ;
	}
}

/*==============================================================*/
static void punch_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( ( pl_w->char_no.b.grp == Char_Stand_P || pl_w->char_no.b.grp == Char_Crouch_P || pl_w->char_no.b.grp == Char_Jump_P ) && pl_w->atck_level )
		ef_color_set( pl_w, 0, pl_w->pl_color * 48 + 34, 1 ) ;
}

static void nml_atck( PLAYER_WORK *pl_w );
static void jump_atck_ck( PLAYER_WORK *pl_w );
static void jump_atck( PLAYER_WORK *pl_w );
static void stand_punch( PLAYER_WORK *pl_w );
static void crouch_punch( PLAYER_WORK *pl_w );
static void stand_kick( PLAYER_WORK *pl_w );
static void crouch_kick( PLAYER_WORK *pl_w );
static void jump_punch( PLAYER_WORK *pl_w );
static void jump_kick( PLAYER_WORK *pl_w );
static void power_atck( PLAYER_WORK *pl_w );
static void power_jump_atck( PLAYER_WORK *pl_w );
static void power_move( PLAYER_WORK *pl_w );
static void power_jump_move( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_atck_set( PLAYER_WORK *pl_w )
{
	static void ( *atck_set_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_atck, jump_atck_ck, jump_atck, nml_atck,
	} ;

	atck_set_jmp[pl_w->atck_type]( pl_w ) ;
}

/*==============================================================*/
static void nml_atck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_brake_set( pl_w ) ;
	if( lw->power_step && pl_w->nml_no == 2 ){
		power_atck( pl_w ) ;
		return ;
	}
	if( pl_w->atck_pk == 0 ){
		if( pl_w->pl_stance == STANCE_STAND ) stand_punch( pl_w ) ;
		else crouch_punch( pl_w ) ;
	} else {
		if( pl_w->pl_stance == STANCE_STAND ) stand_kick( pl_w ) ;
		else crouch_kick( pl_w ) ;
	}
}

/*==============================================================*/
static void stand_punch( PLAYER_WORK *pl_w )
{
	Uint8 no, atck ;

	switch( pl_w->nml_no ){
	case 0:
		atck = 0 ;
		no = 0 ;
		pl_w->chain_tbl = lp_tbl ;
		pl_w->nml_level = 0 ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		break ;
	case 1:
		atck = 1 ;
		no = 1 ;
		pl_w->chain_tbl = mp_tbl ;
		pl_w->nml_level = 1 ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		break ;
	case 2:
		atck = 2 ;
		no = 2 ;
		pl_w->chain_tbl = hp_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Stand_P, no ) ;
}

/*==============================================================*/
static void crouch_punch( PLAYER_WORK *pl_w )
{
	Uint8 no, atck ;

	switch( pl_w->nml_no ){
	case 0:
		no = 0 ;
		atck = 6 ;
		pl_w->chain_tbl = lp_tbl ;
		pl_w->nml_level = 0 ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		break ;
	case 1:
		no = 1 ;
		atck = 7 ;
		pl_w->chain_tbl = mp_tbl ;
		pl_w->nml_level = 1 ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		break ;
	case 2:
		no = 2 ;
		atck = 8 ;
		pl_w->chain_tbl = hp_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Crouch_P, no ) ;
}

/*==============================================================*/
static void stand_kick( PLAYER_WORK *pl_w )
{
	Uint8 no, atck ;

	switch( pl_w->nml_no ){
	case 0:
		no = 0 ;
		atck = 3 ;
		pl_w->chain_tbl = lk_tbl ;
		pl_w->nml_level = 0 ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		break ;
	case 1:
		no = 1 ;
		atck = 4 ;
		pl_w->chain_tbl = mk_tbl ;
		pl_w->nml_level = 1 ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		break ;
	case 2:
		no = 2 ;
		atck = 5 ;
		pl_w->chain_tbl = hk_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Stand_K, no ) ;
}

/*==============================================================*/
static void crouch_kick( PLAYER_WORK *pl_w )
{
	Uint8 no, atck ;
	int voice ;

	switch( pl_w->nml_no ){
	case 0:
		atck = 9 ;
		no = 0 ;
		voice = 20 ;
		pl_w->chain_tbl = lk_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		atck = 10 ;
		no = 1 ;
		voice = 21 ;
		pl_w->chain_tbl = mk_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		no = 2 ;
		voice = 22 ;
		atck = 11 ;
		pl_w->chain_tbl = hk_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_se_req( pl_w, voice ) ;
	pl_char_set( pl_w, Char_Crouch_K, no ) ;
}

/*==============================================================*/
static void jump_atck_ck( PLAYER_WORK *pl_w )
{
	if( !pl_w->atck_pk && ( pl_w->jump_atk_cnt & JATK_P_MASK ) ){
		jump_atck( pl_w ) ;
		return ;
	}
	if( pl_w->atck_pk && ( pl_w->jump_atk_cnt & JATK_K_MASK ) ) jump_atck( pl_w ) ;
}

/*==============================================================*/
static void jump_atck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( lw->power_step && pl_w->nml_no == 2 ){
		power_jump_atck( pl_w ) ;
		return ;
	}
	if( !pl_w->atck_pk ) jump_punch( pl_w ) ;
	else jump_kick( pl_w ) ;
}

/*==============================================================*/
static void jump_punch( PLAYER_WORK *pl_w )
{
	Uint8 no, atck ;

	switch( pl_w->nml_no ){
	case 0:
		atck = 12 ;
		no = 0 ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = lp_tbl ;
		else pl_w->chain_tbl = sj_lp_tbl ;
		pl_w->nml_level = 0 ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		break ;
	case 1:
		atck = 13 ;
		no = 1 ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = mp_tbl ;
		else pl_w->chain_tbl = sj_mp_tbl ;
		pl_w->nml_level = 1 ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		break ;
	case 2:
		no = 5 ;
		atck = 14 ;
		if( pl_w->atck_lever & KEY_UP ){
			no = 2 ;
			atck = 19 ;
		}
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = hp_tbl ;
		else pl_w->chain_tbl = sj_hp_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Jump_P, no ) ;
	if( pl_w->jump_atk_cnt & JATK_P_MASK ) pl_w->jump_atk_cnt -= 0x01 ;
}

/*==============================================================*/
/*			The heavy kick with the stick down, high enough,	*/
/*			dives												*/
/*==============================================================*/
static void jump_kick( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	int voice ;
	Uint8 no, atck ;

	switch( pl_w->nml_no ){
	case 0:
		atck = 15 ;
		no = 0 ;
		voice = 20 ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = lk_tbl ;
		else pl_w->chain_tbl = sj_lk_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		atck = 16 ;
		no = 1 ;
		voice = 21 ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = mk_tbl ;
		else pl_w->chain_tbl = sj_mk_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		atck = 17 ;
		no = 2 ;
		voice = 22 ;
		if( ( pl_w->atck_lever & KEY_DOWN ) && pl_w->pos.y > pl_w->ground_y + DOT_Y( 88.0f ) ){
			atck = 18 ;
			no = 5 ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_w->routine_2 = 0 ;
			pl_w->sjump_flag = 0 ;
			pl_w->jump_atk_cnt = 0 ;
			pl_w->jump_com_cnt = 0 ;
			lw->dive_flag = 1 ;
		}
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = hk_tbl ;
		else pl_w->chain_tbl = sj_hk_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_se_req( pl_w, voice ) ;
	pl_char_set( pl_w, Char_Jump_K, no ) ;
}

static void nml_move_dash( PLAYER_WORK *pl_w );
static void nml_move( PLAYER_WORK *pl_w );
static void sjump_move( PLAYER_WORK *pl_w );
static void jump_move( PLAYER_WORK *pl_w );
static void stand_punch_move( PLAYER_WORK *pl_w );
static void crouch_punch_move( PLAYER_WORK *pl_w );
static void stand_kick_move( PLAYER_WORK *pl_w );
static void crouch_kick_move( PLAYER_WORK *pl_w );
static void jump_punch_move( PLAYER_WORK *pl_w );
static void jump_kick_move( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_atck( PLAYER_WORK *pl_w )
{
	static void ( *atck_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_move, jump_move, sjump_move, nml_move_dash,
	} ;

	atck_jmp[pl_w->atck_type]( pl_w ) ;
}

/*==============================================================*/
static void nml_move_dash( PLAYER_WORK *pl_w )
{
	pl_smoke_set( pl_w ) ;
	nml_move( pl_w ) ;
}

/*==============================================================*/
static void nml_move( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_brake_stop( pl_w ) ;
	if( lw->power_step && pl_w->atck_level ){
		power_move( pl_w ) ;
		return ;
	}
	if( pl_w->atck_pk == 0 ){
		if( pl_w->pl_stance == STANCE_STAND ) stand_punch_move( pl_w ) ;
		else crouch_punch_move( pl_w ) ;
	} else {
		if( pl_w->pl_stance == STANCE_STAND ) stand_kick_move( pl_w ) ;
		else crouch_kick_move( pl_w ) ;
	}
}

/*==============================================================*/
static void stand_punch_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
/*			The medium punch hits again							*/
/*==============================================================*/
static void crouch_punch_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
	else switch( pl_w->nml_no ){
	case 0:
	case 2:
		break ;
	case 1:
		if( pl_w->cg_type ){
			pl_w->atck_no = pl2d_at_crouch_mp_2 ;
			pl_w->hit_flag = pl_w->atck_attr = 0 ;
			pl_w->unk_1c4 = 0 ;
			vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
			pl_w->cg_type = 0 ;
		}
		break ;
	}
}

/*==============================================================*/
/*			The heavy kick hits again							*/
/*==============================================================*/
static void stand_kick_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
	else switch( pl_w->nml_no ){
	case 0:
	case 1:
		break ;
	case 2:
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->atck_no = ATCK_STAND_HK ;
			pl_w->hit_flag = pl_w->atck_attr = 0 ;
			pl_w->unk_1c4 = 0 ;
			vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
		}
		break ;
	}
}

/*==============================================================*/
static void crouch_kick_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void sjump_move( PLAYER_WORK *pl_w )
{
	pl_jump_hit_ck( pl_w ) ;
	pl_sjump_ctrl( pl_w ) ;
	jump_move( pl_w ) ;
}

/*==============================================================*/
static void jump_move( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_jump_move( pl_w ) ;
	pl_sjump_top_ck( pl_w ) ;
	if( lw->power_step && pl_w->atck_level ){
		power_jump_move( pl_w ) ;
		return ;
	}
	if( !pl_w->atck_pk ) jump_punch_move( pl_w ) ;
	else jump_kick_move( pl_w ) ;
}

/*==============================================================*/
static void jump_punch_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
	else if( pl_land_ck( pl_w ) ) pl_land_set( pl_w ) ;
}

static void dive_init( PLAYER_WORK *pl_w );
static void dive_fall( PLAYER_WORK *pl_w );
static void dive_bound( PLAYER_WORK *pl_w );
static void dive_end( PLAYER_WORK *pl_w );

/*==============================================================*/
static void jump_kick_move( PLAYER_WORK *pl_w )
{
	static void ( *dive_jmp[])( PLAYER_WORK *pl_w ) = {
		dive_init, dive_fall, dive_bound, dive_end,
	} ;
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	switch( pl_w->nml_no ){
	case 0:
	case 1:
		if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
		else if( pl_land_ck( pl_w ) ) pl_land_set( pl_w ) ;
		break ;
	case 2:
		if( lw->dive_flag ) dive_jmp[pl_w->routine_2]( pl_w ) ;
		else {
			if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
			else if( pl_land_ck( pl_w ) ) pl_land_set( pl_w ) ;
		}
		break ;
	}
}

/*==============================================================*/
static void dive_init( PLAYER_WORK *pl_w )
{
	if( dive_hit_ck( pl_w ) ) pl_char_set2( pl_w, Char_Jump_K, 5, 2 ) ;	/* one who meets it as he hangs there: he falls at once */
	else pl_char_move( pl_w ) ;
	if( pl_w->cg_flag1 ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->spd.y = -DOT_Y( 8.0f ) ;
		pl_w->acc.y = -2.142857f ;
	}
}

/*--------------------------------------------------------------*/
static void dive_fall( PLAYER_WORK *pl_w )
{
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y < pl_w->ground_y + -120.0f ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->spd.y = -( pl_w->spd.y / 8.0f ) ;
		pl_char_move( pl_w ) ;
		pl_land_ef_set( pl_w ) ;
		pl_se_req( pl_w, 48 ) ;
	}
}

#define DIVE_REST	8	/* frames after the bounce of a dive that has hit: the last two poses, 4 each */

/*--------------------------------------------------------------*/
static void dive_bound( PLAYER_WORK *pl_w )
{
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_char_move( pl_w ) ;
	if( pl_w->pos.y < pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		if( dive_hit_ck( pl_w ) ) pl_char_set2( pl_w, Char_Jump_K, 5, 9 ) ;	/* DIVE_REST frames; the whole of it on block and on whiff */
	}
}

/*--------------------------------------------------------------*/
static void dive_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

#define DIVE_POP_H	78.0f	/* where the opponent is, in dots over the floor, */
#define DIVE_POP_TM	6		/* this many frames after he can act again */
#define DIVE_POP_G	1.4732143f	/* the pull on them in the flight (dm_buttobi_init, src/pl_dm.c) */
#define DIVE_POP_STUN	18	/* and from then on, the frames before an air recovery */

/****************************************************************/
/*			The dive's hit throws the opponent up from			*/
/*			wherever it met them, so that they come down just	*/
/*			over him as his recovery ends (pl_damage,			*/
/*			src/pl_dmg.c, once the reaction has run): the		*/
/*			frames he has left are the fall to 120 under the	*/
/*			floor, the bounce (dive_fall and dive_bound, with	*/
/*			pl_jump_move's own step: two steps a frame) and the	*/
/*			rest. Across, they come within the reach of the		*/
/*			3HP and the 2HK										*/
/****************************************************************/
void pl2d_dive_pop( PLAYER_WORK *dm_w, PLAYER_WORK *pl_w )
{
	Float y = pl_w->pos.y - pl_w->ground_y, spd = pl_w->routine_2 ? pl_w->spd.y : -DOT_Y( 8.0f ) ;
	Float x = dm_w->pos.x - pl_w->pos.x, to ;
	int side = x ? x > 0.0f : pl_w->pl_dir, tm = pl_w->routine_2 ? 0 : 1 ;

	if( pl_w->routine_2 < 2 ){
		for( ; y >= -120.0f && tm < 120 ; tm ++, spd -= 4.285714f ) y += spd * 2.0f - 2.142857f ;
		y = 0.0f ;
		spd = -spd / 8.0f ;
	}
	for( ; y >= 0.0f && tm < 120 ; tm ++, spd -= 4.285714f ) y += spd * 2.0f - 2.142857f ;
	tm += DIVE_REST + DIVE_POP_TM ;
	dm_w->back_spd_y = ( DOT_Y( DIVE_POP_H ) - ( dm_w->pos.y - dm_w->ground_y ) ) / tm + DIVE_POP_G * ( tm - 1 ) / 2.0f ;
	dm_w->recover_timer = tm + DIVE_POP_STUN ;
	if( x < 0.0f ) x = -x ;
	to = x < DOT_X( 40.0f ) ? DOT_X( 40.0f ) : x > DOT_X( 72.0f ) ? DOT_X( 72.0f ) : x ;
	dm_w->back_spd_x = ( side ? to - x : x - to ) / tm ;
}

/****************************************************************/
/*			The launcher										*/
/****************************************************************/
void pl2d_upper( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ){
		pl_w->routine_2 ++ ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->atck_no = pl2d_at_upper ;
		pl_w->hit_flag = pl_w->atck_attr = 0 ;
		pl_w->unk_1c4 = 0 ;
		vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
		pl_brake_set( pl_w ) ;
		pl_gauge_add( pl_w, 5 ) ;
		pl_char_set( pl_w, Char_Extra, 2 ) ;
		pl_se_req( pl_w, SE_SWING_M ) ;
	}
	if( pl_w->atck_type == 3 ) pl_smoke_set( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_brake_stop( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void dash_init( PLAYER_WORK *pl_w );
static void dash_move( PLAYER_WORK *pl_w );
static void dash_end( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_dash( PLAYER_WORK *pl_w )
{
	static void ( *dash_jmp[])( PLAYER_WORK *pl_w ) = {
		dash_init, dash_move, dash_end,
	} ;

	dash_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void dash_init( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->timer0 = 30 ;
		pl_w->spd.x = -10.0f ;
		pl_w->acc.x = 0.0f ;
		if( pl_w->pl_dir ) pl_w->spd.x = -pl_w->spd.x ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.y = 0.0f ;
	}
}

/*--------------------------------------------------------------*/
static void dash_move( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	if( !-- pl_w->timer0 ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Dash, 2 ) ;
	}
}

/*--------------------------------------------------------------*/
static void dash_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void noki_init( PLAYER_WORK *pl_w );
static void noki_move( PLAYER_WORK *pl_w );

/****************************************************************/
/*			The back dash: he vanishes and reappears further	*/
/*			back												*/
/****************************************************************/
void pl2d_noki( PLAYER_WORK *pl_w )
{
	static void ( *noki_jmp[])( PLAYER_WORK *pl_w ) = {
		noki_init, noki_move,
	} ;

	noki_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void noki_init( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	Float ofs ;

	pl_w->routine_2 ++ ;
	lw->noki_flag = 0 ;
	pl_voice_req( pl_w, 30 ) ;
	pls2d_00_set( pl_w, 0 ) ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	ofs = 160.0f ;
	pl_w->spd.x = DOT_X( 4.125f ) ;
	if( pl_w->pl_dir ){
		ofs = -160.0f ;
		pl_w->spd.x = -pl_w->spd.x ;
	}
	pl_w->pos.x += ofs ;
	pl_w->acc.x = 0.0f ;
}

/*--------------------------------------------------------------*/
static void noki_move( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !lw->noki_flag ){
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
	} else if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void appear_wait( PLAYER_WORK *pl_w );
static void appear_move( PLAYER_WORK *pl_w );
static void appear_end( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_appear( PLAYER_WORK *pl_w )
{
	static void ( *appear_jmp[])( PLAYER_WORK *pl_w ) = {
		appear_wait, appear_move, appear_end,
	} ;

	appear_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void appear_wait( PLAYER_WORK *pl_w )
{
	pl_w->disp_flag = 0 ;
	if( vs_sys_work.vs_st == VS_APPEAR ){
		pl_w->routine_2 ++ ;
		pl_w->disp_flag = 1 ;
		pl_char_set( pl_w, Char_Appear, 0 ) ;
	}
}

/*--------------------------------------------------------------*/
static void appear_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Jump, 3 ) ;
		pl_land_ef_set( pl_w ) ;
		pls2d_00_set( pl_w, 1 ) ;
	}
}

/*--------------------------------------------------------------*/
static void appear_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_1 ++ ;
		pl_char_set( pl_w, Char_Stand, 0 ) ;
		pl_color_set( pl_w, PC_DEFAULT ) ;
	}
}

static void win_init( PLAYER_WORK *pl_w );
static void win_move( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_win( PLAYER_WORK *pl_w )
{
	static void ( *win_jmp[])( PLAYER_WORK *pl_w ) = {
		win_init, win_move,
	} ;

	win_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void win_init( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	Uint32 rnd ;

	pl_w->routine_2 ++ ;
	switch( pl_w->type ){
	case 0:
	case 2:
		rnd = Rnd() & 15 ;
		lw->win_no = win_tbl[rnd] ;
		pl_char_set( pl_w, Char_Win, lw->win_no ) ;
		pl_voice_req( pl_w, 10 ) ;
		break ;
	case 1:
	case 3:
	case 4:
		pl_char_set( pl_w, Char_Win, 2 ) ;
		break ;
	}
}

/*--------------------------------------------------------------*/
static void win_move( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	int col ;

	if( pl_w->act_st == N_WIN && pl_win_end_ck( pl_w ) ){
		pl_color_set( pl_w, PC_DEFAULT ) ;
		pl_stand_ret( pl_w ) ;
		return ;
	}
	switch( pl_w->type ){
	case 0:
		if( !lw->win_no ){
			pl_char_move( pl_w ) ;
			break ;
		}
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type ){
			col = pl_w->pl_color * 48 + 35 ;
			if( pl_w->cg_type & 1 ) col ++ ;
			ef_color_set( pl_w, 0, col, 1 ) ;
		}
		break ;
	case 2:
		pl_char_move( pl_w ) ;
		break ;
	case 1:
	case 3:
	case 4:
		pl_char_move( pl_w ) ;
		break ;
	}
}

static void sp_ray( PLAYER_WORK *pl_w );
static void sp_hray( PLAYER_WORK *pl_w );
static void sp_sniper( PLAYER_WORK *pl_w );
static void sp_hsniper( PLAYER_WORK *pl_w );
static void sp_stare( PLAYER_WORK *pl_w );
static void sp_smash( PLAYER_WORK *pl_w );
static void sp_devital( PLAYER_WORK *pl_w );
static void sp_chaos( PLAYER_WORK *pl_w );
static void sp_hsmash( PLAYER_WORK *pl_w );
static void sp_chouhatsu( PLAYER_WORK *pl_w );
static void sp_snapback( PLAYER_WORK *pl_w );

/****************************************************************/
void pl2d_sp_atck( PLAYER_WORK *pl_w )
{
	static void ( *sp_atck_jmp[])( PLAYER_WORK *pl_w ) = {
		sp_stare, sp_smash, sp_devital, sp_chaos, sp_stare, sp_hsmash, sp_chouhatsu, sp_snapback, sp_ray, sp_hray,
		sp_sniper, sp_hsniper,
	} ;

	sp_atck_jmp[pl_w->pl_sp_type]( pl_w ) ;
}

static void stare_init( PLAYER_WORK *pl_w );
static void stare_move( PLAYER_WORK *pl_w );
static void stare_end( PLAYER_WORK *pl_w );
static void stare_charge( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void stare_wait( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );

/*==============================================================*/
static void sp_stare( PLAYER_WORK *pl_w )
{
	static void ( *stare_jmp[])( PLAYER_WORK *pl_w ) = {
		stare_init, stare_move, stare_end,
	} ;

	stare_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void stare_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->sjump_flag = 0 ;
	pl_w->atck_no = pl2d_at_stare ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_char_set( pl_w, Char_Special, pl_w->atck_level ) ;
}

/*--------------------------------------------------------------*/
static void stare_move( PLAYER_WORK *pl_w )
{
	static void ( *stare_move_jmp[])( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw ) = {
		stare_charge, stare_wait,
	} ;

	stare_move_jmp[pl_w->routine_3]( pl_w, PL2D_LW( pl_w ) ) ;
}

/*==============================================================*/
static void stare_charge( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		if( work_rest_cnt > 6 ){
			pl_w->routine_3 ++ ;
			lw->orb_fire_flag = 0 ;
			lw->orb_cnt = 6 ;
			shl2d_00_set( pl_w ) ;
		} else {
			pl_w->routine_2 = 2 ;
		}
	}
}

/*--------------------------------------------------------------*/
static void stare_wait( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( lw->orb_fire_flag >= 0 ){
		if( lw->orb_fire_flag != 63 ) return ;
		lw->orb_flag = 1 ;
		pl_gauge_add( pl_w, 5 ) ;
		pl_voice_req( pl_w, 32 ) ;
	}
	pl_w->routine_2 ++ ;
	pl_w->routine_3 = lw->orb_fire_flag == 63 ;	/* the eyes have left him: Mystic Sniper may cancel the rest (pl2d_sp_cancel_ck) */
}

/*--------------------------------------------------------------*/
static void stare_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/* Separating axes of a half-infinite strip and an axis-aligned box:
   the box axes bound the near end, the beam normal bounds both sides. */
void pl2d_ray_hit( PLAYER_WORK *ray, PLAYER_WORK *dm, Uint16 no, Float *len )
{
	HIT_BOX *db = &dm->hit_box_tbl[no] ;
	Float r = PL2D_RAY( ray )->radius ;
	Float w = DOT_X( db->w * dm->scale.x ) ;
	Float h = DOT_Y( db->h * dm->scale.y ) ;
	Float x = dm->pos.x - PL2D_RAY( ray )->hit_x + DOT_X( db->x * dm->scale.x ) * ( dm->disp_dir ? -1 : 1 ) ;
	Float y = dm->pos.y - PL2D_RAY( ray )->hit_y - DOT_Y( db->y * dm->scale.y ) ;
	Float dx = ray->spd.x, dy = ray->spd.y ;
	Float cross = x * dy - y * dx ;
	Float overlap ;

	if( !w || !h || y + h < PL2D_RAY( ray )->floor_y - PL2D_RAY( ray )->hit_y ) return ;
	/* Hyper Mystic Sniper's first frame reaches any body box of its target: also one behind the eye, or two with the aim between them */
	if( PL2D_RAY( ray )->kind == PL2D_RAY_SNIPER && r == PL2D_HSNIPER_RADIUS && ray->timer0 == 1 && dm == ray->master_w->target_w ){
		*len = r ;
		dm->hit_box_no = 1 ;
		return ;
	}
	if( dx < 0 ){ dx = -dx ; x = -x ; }
	if( dy < 0 ){ dy = -dy ; y = -y ; }
	if( x + w < -r * dy || y + h < -r * dx ) return ;
	if( cross < 0 ) cross = -cross ;
	overlap = r + w * dy + h * dx - cross ;
	if( overlap > 0 ){
		*len = overlap ;
		dm->hit_box_no = 1 ;
	}
}

/****************************************************************/
/*			Whether a player guards Hyper Mystic Ray out of the	*/
/*			stop its flash leaves them in (hyper_ef_nml_move,	*/
/*			src/hyper_ef.c). In it no guard can start, and it	*/
/*			lasts longer than the beam takes to come: a player	*/
/*			who holds back, in an act a guard could start from,	*/
/*			guards here instead. Not on the beam's first frame	*/
/*			when the nearest edge of their body is within		*/
/*			PL2D_HRAY_CLOSE of the eye. One already guarding is	*/
/*			guard_ck's (src/pl_dmg.c), which calls this			*/
/****************************************************************/
int pl2d_hray_guard_ck( PLAYER_WORK *dm_w, PLAYER_WORK *at_w )
{
	Sint16 *no = &dm_w->frame_box->body_box0 ;
	Float gap = 0.0f ;
	int i, n = 0 ;

	if( !PL2D_IS_RAY( at_w ) || PL2D_RAY( at_w )->kind != PL2D_RAY_HYPER || dm_w->cpu_flag || dm_w->routine_1 != PL_NORM ) return 0 ;
	if( dm_w->act_st > N_BACK_DASH && dm_w->act_st != N_SJUMP && dm_w->act_st != N_SJUMP_AIR && dm_w->act_st != N_AIR_RECOVER && dm_w->act_st != N_FALL ) return 0 ;
	/* the ones that can't guard there: act_dash, act_back_dash, act_air_recover (src/pl_main.c) */
	if( dm_w->act_st == N_BACK_DASH && dm_w->pl_type == PL_SHUMA_GORATH ) return 0 ;
	if( ( dm_w->act_st == N_DASH || dm_w->act_st == N_BACK_DASH ) && dm_w->pl_type == PL_BLACKHEART && !dm_w->cg_prm ) return 0 ;
	if( dm_w->act_st == N_AIR_RECOVER && dm_w->pl_type == PL_DHALSIM && dm_w->old_act_st == N_DAMAGE && !dm_w->cg_type ) return 0 ;
	if( !pl_guard_dir_ck( dm_w ) ) return 0 ;
	if( at_w->master_w->routine_3 || at_w->master_w->timer0 ) return 1 ;	/* past the first frame */
	for( i = 0 ; i < 4 ; i ++ ){
		HIT_BOX *b = &dm_w->hit_box_tbl[no[i] & BOX_MASK] ;
		Float x ;

		if( !( no[i] & BOX_MASK ) || !b->w || !b->h ) continue ;
		x = dm_w->pos.x + DOT_X( b->x * dm_w->scale.x ) * ( dm_w->disp_dir ? -1 : 1 ) - PL2D_RAY( at_w )->hit_x ;
		if( !at_w->disp_dir ) x = -x ;
		x -= DOT_X( b->w * dm_w->scale.x ) ;
		if( !n || x < gap ) gap = x ;
		n ++ ;
	}
	return gap > PL2D_HRAY_CLOSE ;
}

static void ray_move( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl = ew->master_w ;
	PL2D_RAY_W *trail = PL2D_RAY( ew ) ;
	int angle, pose, hit_angle, i, active ;

	trail->tick ++ ;
	if( trail->count && ++trail->age >= PL2D_TRAIL_TICKS ) trail->count = 0 ;
	active = trail->kind == PL2D_RAY_HYPER
		? ( pl->routine_1 == PL_NORM && pl->act_st == N_SUPER &&
			pl->pl_sp_type == pl2d_sp_hray && pl->routine_2 == 2 && pl->vital_new )
		: ( ew->atck_flag && pl->routine_1 == PL_NORM && pl->act_st == N_SPECIAL &&
			pl->pl_sp_type == pl2d_sp_ray && pl->routine_2 == 2 && pl->vital_new ) ;
	if( !active ){
		ew->atck_flag = 0 ;
		if( !trail->count ) Push_work( ew ) ;
		return ;
	}
	if( trail->kind == PL2D_RAY_HYPER && pl->routine_3 == 1 ){
		ew->atck_flag = 0 ;
		return ;
	}
	if( trail->kind == PL2D_RAY_HYPER ){
		if( !ew->atck_flag ){
			trail->count = 0 ;
			ew->atck_flag = HIT_ON | HIT_SHOT ;
			HIT_RESET( ew ) ;
			ew->atck_attr = ATR_DOWN_LIFT ;
			ew->timer0 = 0 ;
		}
		angle = -0x2000 + 0x6000 * pl->timer0 / 24 ;
		pose = 36 * pl->timer0 / 24 ;
		pl_char_set2( pl, Char_Special, 21, 3 + pose ) ;
		pose = ( pose - 12 ) * 0x2000 / 12 ;
		ew->pos = pl->pos ;
		ew->pos.x += ( ew->disp_dir ? 1 : -1 ) * DOT_X( 26 + 38 * nlCos( pose ) ) ;
		ew->pos.y += DOT_Y( 68 + 38 * nlSin( pose ) ) ;
		trail->hit_x = ew->pos.x ;
		trail->hit_y = ew->pos.y ;
	} else {
		/* A quarter turn is 0x4000. Sweep from -45 to 0, 45 or 90 degrees. */
		/* Keep the ground pass equally long at all strengths. */
		if( pl->timer0 < 24 ) angle = -0x2000 + 0x2000 * pl->timer0 / 24 ;
		else angle = 0x2000 * ( pl->timer0 - 24 ) / 12 ;
		ew->pos = pl->pos ;
		/* Retain the original 15-degree collision anchors. Moving them
		   with the in-betweens changes when the beam reaches a guard. */
		hit_angle = ( ( angle + 0x2000 ) * 3 + 0x1000 ) / 0x2000 ;
		hit_angle = ( hit_angle - 3 ) * 0x2000 / 3 ;
		trail->hit_x = pl->pos.x + ( ew->disp_dir ? 1 : -1 ) * DOT_X( 26 + 38 * nlCos( hit_angle ) ) ;
		trail->hit_y = pl->pos.y + DOT_Y( 68 + 38 * nlSin( hit_angle ) ) ;

		/* The pupil sits 38 dots from the sweep pivot (26,68) in the aiming poses.
		   The ground pass holds each pose for two ticks, then one per
		   tick from horizontal through vertical. */
		pose = pl->timer0 < 24 ? pl->timer0 / 2 : pl->timer0 - 12 ;
		pl_char_set2( pl, Char_Special, 21, 3 + pose ) ;
		pose = ( pose - 12 ) * 0x2000 / 12 ;
		ew->pos.x += ( ew->disp_dir ? 1 : -1 ) * DOT_X( 26 + 38 * nlCos( pose ) ) ;
		ew->pos.y += DOT_Y( 68 + 38 * nlSin( pose ) ) ;
	}
	ew->spd.x = ew->disp_dir ? nlCos( angle ) : -nlCos( angle ) ;
	ew->spd.y = nlSin( angle ) ;
	/* Intersect the ray with the floor. Keep its track through recovery
	   without registering any further hits after the sweep. */
	if( ew->spd.y < 0 ){
		Float distance = ( trail->floor_y - ew->pos.y ) / ew->spd.y ;
		Float fx = ( ew->pos.x + distance * ew->spd.x ) * 4.0f ;
		if( fx > 32767.0f ) fx = 32767.0f ;
		else if( fx < -32768.0f ) fx = -32768.0f ;
		if( trail->count < PL2D_TRAIL_TICKS ) trail->count ++ ;
		for( i = trail->count - 1 ; i > 0 ; i-- ) trail->x[i] = trail->x[i-1] ;
		trail->x[0] = ( Sint16 )fx ;
		trail->age = 0 ;
	}
	if( !ew->hit_flag || ++ew->timer0 >= ( ( trail->kind == PL2D_RAY_HYPER ) ? 2 : 4 ) ){
		if( ew->hit_flag ){
			HIT_RESET( ew ) ;
			ew->atck_attr = ATR_DOWN_LIFT ;
			ew->timer0 = 0 ;
		}
		hit_work_set( ew ) ;
	}
}

static void sp_ray( PLAYER_WORK *pl )
{
	PLAYER_WORK *ew ;

	switch( pl->routine_2 ){
	case 0:
		pl->routine_2 = 1 ;
		pl->pl_stance = STANCE_STAND ;
		pl->pos.y = pl->ground_y ;
		pl->sjump_flag = 0 ;
		pl->atck_no = pl2d_at_ray ;
		HIT_RESET( pl ) ;
		pl_dir_set( pl ) ;
		pl_sp_ef_set( pl ) ;
		pl_color_set( pl, PC_DEFAULT ) ;
		pl_char_set( pl, Char_Special, 21 ) ;
		pl->cg_ctr += 3 * pl->atck_level ;
		pl->timer1 = 0 ;
		break ;
	case 1:
		/* LP+HP has a 3-frame window: the other punch, pressed up to two
		   frames after the first, still makes the H version. The windup's
		   first frame (6 ticks) is still showing, so it lengthens as ray_ck's
		   H press would have made it. */
		if( !pl->cpu_flag && pl->atck_level < 2 && ++pl->timer1 < 3 &&
			( pl->pl_sw_new & ~pl->pl_sw_old & KEY_PUNCH ) && ( pl->pl_sw_new & KEY_PUNCH ) == KEY_PUNCH ){
			pl->cg_ctr += 3 * ( 2 - pl->atck_level ) ;
			pl->atck_level = 2 ;
		}
		pl_char_move( pl ) ;
		if( !pl->cg_type ) break ;
		ew = work_get( 0, CHAIN_SHL, LIST_END ) ;
		if( !ew ){
			pl_char_set( pl, Char_Special, 22 ) ;
			pl->routine_2 = 3 ;
			break ;
		}
		pl->routine_2 = 2 ;
		pl->timer0 = 0 ;
		pl->timer1 = 25 + 12 * pl->atck_level ;
		pl_gauge_add( pl, 5 ) ;
		pl_voice_req( pl, 24 ) ;
		CHAR_PART_COPY( ew, pl ) ;
		ew->jmp_addr = ray_move ;
		ew->master_w = pl ;
		ew->ef_no = PL2D_RAY_EF ;
		PL2D_RAY( ew )->floor_y = pl->ground_y ;
		PL2D_RAY( ew )->radius = PL2D_RAY_RADIUS ;
		PL2D_RAY( ew )->kind = PL2D_RAY_NML ;
		ew->pl_no = pl->pl_no ;
		ew->pl_type = pl->pl_type ;
		ew->work_no = pl->work_no ;
		ew->scale = pl->scale ;
		ew->disp_flag = 1 ;
		ew->atck_flag = HIT_ON | HIT_SHOT ;
		ew->atck_no = pl2d_at_ray ;
		HIT_RESET( ew ) ;
		ew->atck_attr = ATR_DOWN_LIFT ;	/* it picks up an opponent who lies on the floor */
		pl_char_set2( ew, Char_Effect, 3, 9 ) ; /* the active eye box */
		break ;
	case 2:
		if( ++pl->timer0 >= pl->timer1 ){
			pl_char_set( pl, Char_Special, 22 + pl->atck_level ) ;
			pl->routine_2 = 3 ;
		}
		break ;
	default:
		stare_end( pl ) ;
		break ;
	}
}

static void sp_hray( PLAYER_WORK *pl )
{
	PLAYER_WORK *ew ;
	VEC3 ofs ;

	switch( pl->routine_2 ){
	case 0:
		if( pl->team_type == 6 ){
			pl->stop_move_flag = 0xff ;
			pl->stop_move_timer = 16 ;
		}
		pl->routine_2 = 1 ;
		pl->routine_3 = 0 ;
		pl->pl_stance = STANCE_STAND ;
		pl->pos.y = pl->ground_y ;
		pl->sjump_flag = 0 ;
		pl->spd.x = 0.0f ;
		pl->spd.y = 0.0f ;
		pl->acc.x = 0.0f ;
		pl->acc.y = 0.0f ;
		pl->atck_no = pl2d_at_hray ;
		HIT_RESET( pl ) ;
		pl_dir_set( pl ) ;
		pl_sp_ef_set( pl ) ;
		pl_color_set( pl, PC_DEFAULT ) ;
		pl_char_set( pl, Char_Special, 21 ) ;
		pl->cg_ctr = 4 ;
		pl->timer0 = 0 ;
		break ;
	case 1:
		pl->delay_timer = 2 ;
		pl->hyper_bg_tm = 5 ;
		if( !pl->routine_3 ){
			pl->stop_move_timer = ( pl->team_type == 6 ) ? 2 : 0 ;
			pl_char_move( pl ) ;
			if( ++pl->timer0 >= 4 ){
				pl->stop_move_flag = 0 ;
				pl->stop_move_timer = 0 ;
				pl->routine_3 = 1 ;
				ofs.x = -DOT_X( 20.0f ) ;
				ofs.y = DOT_Y( 50.0f ) ;
				ofs.z = 0.0f ;
				pl_hyper_start( pl, &ofs, 1 ) ;
				pl_voice_req( pl, 25 ) ;
			}
			break ;
		}
		pl_char_move( pl ) ;
		if( !pl->cg_type ) break ;
		ew = work_get( 0, CHAIN_SHL, LIST_END ) ;
		if( !ew ){
			pl->delay_flag = 0 ;
			pl->delay_timer = 0 ;
			pl_char_set( pl, Char_Super, 9 ) ;
			pl->routine_2 = 3 ;
			break ;
		}
		pl->routine_2 = 2 ;
		pl->routine_3 = 0 ;
		pl->timer0 = 0 ;
		CHAR_PART_COPY( ew, pl ) ;
		ew->jmp_addr = ray_move ;
		ew->master_w = pl ;
		ew->ef_no = PL2D_RAY_EF ;
		PL2D_RAY( ew )->floor_y = pl->ground_y ;
		PL2D_RAY( ew )->radius = PL2D_HRAY_RADIUS ;
		PL2D_RAY( ew )->kind = PL2D_RAY_HYPER ;
		PL2D_RAY( ew )->hits[0] = PL2D_RAY( ew )->hits[1] = PL2D_RAY( ew )->hits[2] = 0 ;
		PL2D_RAY( ew )->damage[0] = PL2D_RAY( ew )->damage[1] = PL2D_RAY( ew )->damage[2] = 0 ;
		ew->pl_no = pl->pl_no ;
		ew->pl_type = pl->pl_type ;
		ew->work_no = pl->work_no ;
		ew->scale = pl->scale ;
		ew->disp_flag = 1 ;
		ew->atck_flag = HIT_ON | HIT_SHOT ;
		ew->atck_no = pl2d_at_hray ;
		HIT_RESET( ew ) ;
		ew->atck_attr = ATR_DOWN_LIFT ;
		pl_char_set2( ew, Char_Effect, 3, 9 ) ; /* the active eye box */
		break ;
	case 2:
		pl->delay_timer = 2 ;
		pl->hyper_bg_tm = 5 ;
		if( pl->routine_3 == 0 ){
			if( ++pl->timer0 >= 25 ){
				pl->routine_3 = 1 ;
				pl->timer0 = 0 ;
				pl_char_set2( pl, Char_Special, 21, 3 + 27 ) ;
			}
		} else if( pl->routine_3 == 1 ){
			if( ++pl->timer0 >= 4 ){
				pl->routine_3 = 2 ;
				pl->timer0 = 0 ;
			} else {
				pl_char_set2( pl, Char_Special, 21, 3 + 27 - 9 * pl->timer0 ) ;
			}
		} else {
			if( ++pl->timer0 >= 25 ){
				pl->delay_flag = 0 ;
				pl->delay_timer = 0 ;
				pl_char_set( pl, Char_Super, 9 ) ;
				pl->routine_2 = 3 ;
			}
		}
		break ;
	default:
		pl->hyper_bg_tm = 5 ;
		if( pl_char_move( pl ) < 0 ){
			pl->hyper_bg = 0 ;
			pl->hyper_bg_tm = 0 ;
			pl_stand_ret( pl ) ;
		}
		break ;
	}
}

/* Mystic Sniper, in frames from its start */
#define SNIPER_RAYS		4	/* the gathering rays appear */
#define SNIPER_AIM		7	/* he leans into the aim, and follows the opponent */
#define SNIPER_FAN		0x2c00	/* the rays' spread at first, to each side of the aim (62 degrees), and as they go out */
#define SNIPER_FAN_END	0x0200
#define SNIPER_TURN		4	/* poses he turns through in a frame, at most */
#define SNIPER_POSE_0	12	/* the pose that looks straight ahead */
#define SNIPER_LEVEL	0x1000	/* up to 22.5 degrees over or under level the shot bounces the opponent off the wall */
#define SNIPER_BODY		45.0f	/* the middle of his body, in dots */
#define SNIPER_TINT		16	/* the steps of the eye's colour */
#define SNIPER_AIR_REST	13	/* frames of the second blink in the air, as long as on the ground */

/* the frames of Char_Special 25, his poses in the air */
#define SNIPER_AIR_WAVE	0	/* six, a loop: the tentacles wave behind him */
#define SNIPER_AIR_IN	6	/* they are drawn in */
#define SNIPER_AIR_BLINK 7	/* drawn in as the eye shuts, then with it shut */
#define SNIPER_AIR_SHOT	9	/* four: the shot flings them out, and they come back */
#define SNIPER_AIR_END	13	/* three: they sink, and he blinks */
#define SNIPER_AIR_TIRED 16	/* three, a loop: they hang while the hyper's recovery lasts */

/* what sets one Sniper apart from another */
typedef struct {
	Uint8 kind ;		/* PL2D_RAY_W.kind */
	Uint8 at_wall, at_ground, at_down ;	/* its hit rows, by the angle */
	Float radius ;
	Uint8 lock ;		/* the blink: the rays go out and the aim stays where it is */
	Uint8 open ;		/* the eye is open again */
	Uint8 fire ;		/* the shot */
	Uint8 hold ;		/* frames it lasts */
	Uint8 hyper ;
	Uint8 voice ;
	Uint8 rest ;		/* frames from the shot's end until he may move; 0: the second blink's */
	Uint8 kick ;		/* units the shot pushes him back (sniper_kick) */
} SNIPER_DATA ;
/* in the air, and on the ground, where the planted tentacles hold him and he fires sooner */
static const SNIPER_DATA sniper_nml[2] = {
	{
		PL2D_RAY_SNIPER, pl2d_at_sniper_wall, pl2d_at_sniper_ground, pl2d_at_sniper_down, PL2D_SNIPER_RADIUS,
		22, 29, 32, 14, 0, 26, 0, 24,
	}, {
		PL2D_RAY_SNIPER, pl2d_at_sniper_wall, pl2d_at_sniper_ground, pl2d_at_sniper_down, PL2D_SNIPER_RADIUS,
		14, 21, 24, 14, 0, 26, 0, 12,
	},
} ;
/* The hyper: its startup stands at HSNIPER_FLASH as the screen freezes, goes on in the freeze up to HSNIPER_THAW
   (pl2d_flash_move), and what is left after it is longer than the hit stun of his normals. The blink also waits for an
   opponent who is still in a hit of his own (hsniper_wait_ck). It rests as long as Hyper Mystic Ray */
static const SNIPER_DATA sniper_hyp[2] = {
	{
		PL2D_RAY_SNIPER, pl2d_at_hsniper_wall, pl2d_at_hsniper_ground, pl2d_at_hsniper_down, PL2D_HSNIPER_RADIUS,
		88, 95, 98, 20, 1, 27, 64, 40,
	}, {
		PL2D_RAY_SNIPER, pl2d_at_hsniper_wall, pl2d_at_hsniper_ground, pl2d_at_hsniper_down, PL2D_HSNIPER_RADIUS,
		78, 85, 88, 20, 1, 27, 64, 20,
	},
} ;
#define HSNIPER_REST_HIT	40	/* its recovery after a hit, and after a block; rest is a whiff's */
#define HSNIPER_REST_GUARD	80
#define HSNIPER_FLASH	4
#define HSNIPER_THAW	48
#define HSNIPER_WAIT	60	/* frames the blink waits, at most */
#define SNIPER_DATA_OF( pl )	( ( ( pl )->pl_sp_type == pl2d_sp_hsniper ? sniper_hyp : sniper_nml ) + ( ( pl )->pl_stance != STANCE_AIR ) )

/*==============================================================*/
/*			His step (routine_2) while he is in a Sniper of		*/
/*			either kind, 0 when he is in none					*/
/*==============================================================*/
static int sniper_step( PLAYER_WORK *pl )
{
	if( pl->routine_1 != PL_NORM || !pl->vital_new ) return 0 ;
	if( pl->act_st == N_SPECIAL ? pl->pl_sp_type != pl2d_sp_sniper : pl->act_st != N_SUPER || pl->pl_sp_type != pl2d_sp_hsniper ) return 0 ;
	return pl->routine_2 ;
}

/*==============================================================*/
/*			The middle of the opponent's body, from the boxes	*/
/*			of the pose they are in								*/
/*==============================================================*/
static void sniper_target( PLAYER_WORK *em, Float *x, Float *y )
{
	Sint16 *no = &em->frame_box->body_box0 ;
	Float lo = 0.0f, hi = 0.0f ;
	int i, n = 0 ;

	*x = em->pos.x ;
	*y = em->pos.y + DOT_Y( SNIPER_BODY ) ;
	for( i = 0 ; i < 4 ; i ++ ){
		HIT_BOX *b = &em->hit_box_tbl[no[i] & BOX_MASK] ;

		if( !( no[i] & BOX_MASK ) || !b->w || !b->h ) continue ;
		if( !n || -b->y - b->h < lo ) lo = -b->y - b->h ;
		if( !n || -b->y + b->h > hi ) hi = -b->y + b->h ;
		n ++ ;
	}
	if( n ) *y = em->pos.y + DOT_Y( ( lo + hi ) / 2.0f * em->scale.y ) ;
}

/* The pupil's place in an aiming pose: 38 dots from the pivot (26, 68), as in ray_move. Turned in the air
   (sniper_tilt_set) it goes round on the screen, where a dot across is shorter than one down */
static void sniper_eye( PLAYER_WORK *pl, int pose, Float *x, Float *y )
{
	int ang = ( pose - 12 ) * 0x2000 / 12 ;

	*x = pl->pos.x + ( pl->disp_dir ? 1 : -1 ) * DOT_X( 26 + 38 * nlCos( ang ) ) ;
	*y = pl->pos.y + DOT_Y( 68 ) + ( pl->pl_stance == STANCE_AIR ? DOT_X( 38 * nlSin( ang ) ) : DOT_Y( 38 * nlSin( ang ) ) ) ;
}

/* and in the windup's second and third poses, where it is still on its way there */
static void sniper_windup_eye( PLAYER_WORK *pl, Float *x, Float *y )
{
	int n = pl->timer0 >= SNIPER_AIM - 2 ;

	*x = pl->pos.x + ( pl->disp_dir ? 1 : -1 ) * DOT_X( n ? 49.0f : 44.0f ) ;
	*y = pl->pos.y + DOT_Y( n ? 45.0f : 52.0f ) ;
}

/*==============================================================*/
/*			His body for the aim. On the ground the tentacles	*/
/*			he stands on stay where they are, and the art goes	*/
/*			from 45 degrees down to straight up. In the air he	*/
/*			has poses of his own, with all six tentacles free:	*/
/*			they are drawn level, and all of him turns to the	*/
/*			aim about the art's pivot							*/
/*==============================================================*/
static void sniper_tilt_set( PLAYER_WORK *pl, PL2D_LOCAL_W *lw )
{
	int n = pl->pl_stance == STANCE_AIR ? SNIPER_POSE_0 - lw->sniper_pose : 0 ;

	pl->rot[2] = n * 0x2000 / 12 ;
	pl->rot_ofs_x = n ? -26.0f : 0.0f ;
	pl->rot_ofs_y = n ? -68.0f : 0.0f ;
	lw->sniper_tilt = n ;
}

/* The pose in the air at this frame of the move */
static int sniper_air_frame( PLAYER_WORK *pl, const SNIPER_DATA *d )
{
	int t = pl->timer0 ;

	switch( pl->routine_2 ){
	case 1:
		if( t < 3 ) return SNIPER_AIR_IN ;
		if( t < SNIPER_AIM ) return SNIPER_AIR_SHOT + 2 ;	/* thrown open */
		if( t < d->lock ) return SNIPER_AIR_WAVE + ( t + pl->routine_3 ) / 4 % 6 ;	/* on while the hyper's blink waits */
		if( t >= d->open ) return SNIPER_AIR_IN ;
		return t == d->lock || t == d->open - 1 ? SNIPER_AIR_BLINK : SNIPER_AIR_BLINK + 1 ;
	case 2:
		return SNIPER_AIR_SHOT + t * 4 / d->hold ;
	default:
		if( t < SNIPER_AIR_REST ) return SNIPER_AIR_END + ( t >= 4 ) + ( t >= 7 ) ;
		return SNIPER_AIR_TIRED + ( t - SNIPER_AIR_REST ) / 7 % 3 ;
	}
}

static void sniper_pose_set( PLAYER_WORK *pl, PL2D_LOCAL_W *lw )
{
	sniper_tilt_set( pl, lw ) ;
	if( pl->pl_stance == STANCE_AIR ) pl_char_set2( pl, Char_Special, 25, sniper_air_frame( pl, SNIPER_DATA_OF( pl ) ) ) ;
	else pl_char_set2( pl, Char_Special, 21, 3 + lw->sniper_pose ) ;
}

/* The angle from (x, y) to the target, over 0x4000 for one behind */
static int sniper_angle( PLAYER_WORK *pl, Float x, Float y, Float tx, Float ty )
{
	return ( Sint16 )( nlAtan256( ty - y, pl->disp_dir ? tx - x : x - tx ) << 8 ) ;
}

/*==============================================================*/
/*			Turns to the opponent, up to turn poses, and aims	*/
/*			from the eye. The art goes from 45 degrees down to	*/
/*			straight up: past that he keeps the nearest pose,	*/
/*			and the aim goes on alone							*/
/*==============================================================*/
static void sniper_aim( PLAYER_WORK *pl, PL2D_LOCAL_W *lw, int turn )
{
	Float x, y, tx, ty ;
	int ang, pose, low = pl->pl_stance == STANCE_AIR ? -12 : 0 ;

	pl_dir_set( pl ) ;
	sniper_target( pl->target_w, &tx, &ty ) ;
	ang = sniper_angle( pl, pl->pos.x + ( pl->disp_dir ? 1 : -1 ) * DOT_X( 26.0f ), pl->pos.y + DOT_Y( 68.0f ), tx, ty ) ;
	pose = ( ang + 0x2000 + 0x155 ) * 36 / 0x6000 ;
	if( pose < low ) pose = low ;
	if( pose > 36 ) pose = 36 ;
	if( pose > lw->sniper_pose + turn ) pose = lw->sniper_pose + turn ;
	if( pose < lw->sniper_pose - turn ) pose = lw->sniper_pose - turn ;
	lw->sniper_pose = pose ;
	sniper_eye( pl, pose, &x, &y ) ;
	/* one whose middle is at the eye or inside it is aimed at from the pivot */
	if( ( tx - x ) * ( tx - x ) + ( ty - y ) * ( ty - y ) > DOT_X( 48.0f ) * DOT_X( 48.0f ) ) ang = sniper_angle( pl, x, y, tx, ty ) ;
	lw->sniper_ang = ang ;
}

/*==============================================================*/
/*			The aim is taken: from here on the opponent can get	*/
/*			out of its way (the hyper takes it again as it		*/
/*			fires, sniper_ray_move). Where they are from the middle of	*/
/*			his body, near level, below or above, picks the hit	*/
/*			(from the eye, one standing beside him would be		*/
/*			below)												*/
/*==============================================================*/
static void sniper_lock( PLAYER_WORK *pl, PL2D_LOCAL_W *lw, const SNIPER_DATA *d )
{
	Float x, y ;
	int up ;

	sniper_aim( pl, lw, 36 ) ;
	sniper_target( pl->target_w, &x, &y ) ;
	up = sniper_angle( pl, pl->pos.x, pl->pos.y + DOT_Y( SNIPER_BODY ), x, y ) ;
	if( up > 0x4000 ) up = 0x8000 - up ;
	else if( up < -0x4000 ) up = -0x8000 - up ;
	pl->atck_no = up > SNIPER_LEVEL ? d->at_down : up < -SNIPER_LEVEL ? d->at_ground : d->at_wall ;
}

/*==============================================================*/
/*			The beam's work, from the first thin rays to the	*/
/*			shot. It follows his state: gone when he is hit		*/
/*==============================================================*/
static void sniper_ray_move( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl = ew->master_w ;
	PL2D_LOCAL_W *lw = PL2D_LW( pl ) ;
	PL2D_RAY_W *trail = PL2D_RAY( ew ) ;
	Float t ;
	int now ;

	trail->tick ++ ;
	if( trail->count && ++trail->age >= PL2D_TRAIL_TICKS ) trail->count = 0 ;
	now = sniper_step( pl ) ;
	if( ew->routine_2 == PL2D_SNIPER_SHOT && now >= 2 && SNIPER_DATA_OF( pl )->hyper ){	/* what it did sets his recovery (sniper_move) */
		if( ew->hit_flag & HR_GUARD ) pl->timer1 = HSNIPER_REST_GUARD ;
		else if( ( ew->hit_flag & ( HR_HIT | HR_ARMOR ) ) == HR_HIT ) pl->timer1 = HSNIPER_REST_HIT ;
	}
	if( ew->routine_2 == PL2D_SNIPER_GATHER && now == 2 ){
		if( SNIPER_DATA_OF( pl )->hyper ){	/* aimed after both players have moved: only a guard or invincibility saves the opponent */
			sniper_lock( pl, lw, SNIPER_DATA_OF( pl ) ) ;
			sniper_pose_set( pl, lw ) ;
		}
		ew->routine_2 = PL2D_SNIPER_SHOT ;
		ew->timer0 = 0 ;
		ew->atck_no = pl->atck_no ;
		ew->atck_flag = HIT_ON | HIT_SHOT ;
		HIT_RESET( ew ) ;
		ew->atck_attr = ATR_DOWN_LIFT ;
	} else if( now != 1 + ew->routine_2 ){
		ew->routine_2 = PL2D_SNIPER_EMBER ;
		ew->atck_flag = 0 ;
		if( !trail->count ) Push_work( ew ) ;
		return ;
	}
	ew->disp_dir = pl->disp_dir ;
	ew->pos = pl->pos ;
	if( now == 1 && pl->timer0 < SNIPER_AIM && pl->pl_stance != STANCE_AIR ) sniper_windup_eye( pl, &ew->pos.x, &ew->pos.y ) ;
	else sniper_eye( pl, lw->sniper_pose, &ew->pos.x, &ew->pos.y ) ;
	trail->hit_x = ew->pos.x ;
	trail->hit_y = ew->pos.y ;
	ew->spd.x = ew->disp_dir ? nlCos( lw->sniper_ang ) : -nlCos( lw->sniper_ang ) ;
	ew->spd.y = nlSin( lw->sniper_ang ) ;
	if( ew->routine_2 == PL2D_SNIPER_GATHER ){
		int lock = SNIPER_DATA_OF( pl )->lock ;

		ew->disp_flag = pl->timer0 < lock ;	/* they go out with the blink */
		t = 1.0f - ( Float )( pl->timer0 - SNIPER_RAYS ) / ( lock - SNIPER_RAYS ) ;
		if( t < 0.0f ) t = 0.0f ;
		ew->timer1 = ( Sint16 )( SNIPER_FAN_END + ( SNIPER_FAN - SNIPER_FAN_END ) * t ) ;
		return ;
	}
	ew->disp_flag = 1 ;
	ew->timer0 ++ ;
	if( ew->spd.y < 0 ){	/* the mark where it meets the floor */
		Float fx = ( ew->pos.x + ( trail->floor_y - ew->pos.y ) / ew->spd.y * ew->spd.x ) * 4.0f ;

		if( fx > 32767.0f ) fx = 32767.0f ;
		else if( fx < -32768.0f ) fx = -32768.0f ;
		trail->x[0] = ( Sint16 )fx ;
		trail->count = 1 ;
		trail->age = 0 ;
	}
	if( !ew->hit_flag ) hit_work_set( ew ) ;	/* one hit */
}

/*==============================================================*/
static int sniper_ray_set( PLAYER_WORK *pl, const SNIPER_DATA *d )
{
	PLAYER_WORK *ew = work_get( 0, CHAIN_SHL, LIST_END ) ;
	PL2D_RAY_W *trail ;

	if( !ew ) return 0 ;
	CHAR_PART_COPY( ew, pl ) ;
	ew->jmp_addr = sniper_ray_move ;
	ew->master_w = pl ;
	ew->ef_no = PL2D_RAY_EF ;
	ew->pl_no = pl->pl_no ;
	ew->pl_type = pl->pl_type ;
	ew->work_no = pl->work_no ;
	ew->scale = pl->scale ;
	ew->routine_2 = PL2D_SNIPER_GATHER ;
	ew->disp_flag = 0 ;
	ew->atck_flag = 0 ;
	ew->pos = pl->pos ;
	trail = PL2D_RAY( ew ) ;
	trail->floor_y = pl->ground_y ;
	trail->radius = d->radius ;
	trail->kind = d->kind ;
	trail->hold = d->hold ;
	trail->tick = 0 ;
	trail->count = trail->age = 0 ;
	pl_char_set2( ew, Char_Effect, 3, 9 ) ;	/* the active eye box */
	return 1 ;
}

/*==============================================================*/
/*			Hyper Mystic Sniper combos only from an assist, a	*/
/*			partner or the stuck eyes' explosion: while the		*/
/*			opponent is in the hit or the soft knockdown of any	*/
/*			other move of his, the rays stay on them and the	*/
/*			blink waits											*/
/*==============================================================*/
static int hsniper_wait_ck( PLAYER_WORK *pl )
{
	PLAYER_WORK *em = pl->target_w ;

	return em->routine_1 == PL_DAMAGE && em->vital_new && em->dm_at_w == pl && ( em->dm_atck_no & ATCK_NO_MASK ) != pl2d_at_stare_2 ;
}

#define DIVE_FLOAT	5	/* frames before the shot, about as the eye opens, at which the dive's opponent is highest */

/*==============================================================*/
/*			Mystic Sniper out of a dive that has hit: a			*/
/*			lighter pull keeps the opponent in the dive's		*/
/*			flight up until the shot, down to a third of it for	*/
/*			one already near the top. One who is coming down	*/
/*			falls as before										*/
/*==============================================================*/
static void sniper_dive_float( PLAYER_WORK *pl )
{
	PLAYER_WORK *em = pl->target_w ;
	Float acc ;
	int tm = SNIPER_DATA_OF( pl )->fire - DIVE_FLOAT - pl->timer0 ;

	if( tm <= 0 || em->routine_1 != PL_DAMAGE || !em->routine_2 || em->dm_no != 1 || em->pl_stance != STANCE_AIR || !em->vital_new ) return ;
	if( em->dm_at_w != pl || ( em->dm_atck_no & ATCK_NO_MASK ) != pl2d_at_dive || em->spd.y <= 0.0f ) return ;
	acc = em->spd.y / tm ;
	if( acc > DIVE_POP_G ) acc = DIVE_POP_G ;
	if( acc < DIVE_POP_G / 3.0f ) acc = DIVE_POP_G / 3.0f ;
	em->acc.y = -acc ;
	if( em->recover_timer < tm + 10 ) em->recover_timer = tm + 10 ;
}

/*==============================================================*/
/*			One frame of the startup: the windup, the aim that	*/
/*			follows the opponent, the blink on the closed-eye	*/
/*			pose, and the open eye before the shot				*/
/*==============================================================*/
static void sniper_start( PLAYER_WORK *pl, PL2D_LOCAL_W *lw, const SNIPER_DATA *d )
{
	int t = pl->timer0 ;

	if( !d->hyper ) sniper_dive_float( pl ) ;
	if( t < d->lock ) sniper_aim( pl, lw, t < SNIPER_AIM ? 0 : SNIPER_TURN ) ;
	else if( t == d->lock ) sniper_lock( pl, lw, d ) ;
	else if( d->hyper && t >= d->open ) sniper_aim( pl, lw, SNIPER_TURN ) ;
	if( pl->pl_stance == STANCE_AIR ) sniper_pose_set( pl, lw ) ;
	else if( t < SNIPER_AIM ) pl_char_set2( pl, Char_Special, 21, t < SNIPER_AIM - 4 ? 0 : t < SNIPER_AIM - 2 ? 1 : 2 ) ;
	else if( t < d->lock || t >= d->open ) sniper_pose_set( pl, lw ) ;
	else pl_char_set2( pl, Char_Special, 22, t == d->lock || t == d->open - 1 ? 3 : 4 ) ;	/* drawn back, then closed */
}

/*==============================================================*/
/*			The shot pushes him back, away from where it is		*/
/*			aimed, fast at first and over in six frames. On the	*/
/*			ground he only slides, half as far: the tentacles	*/
/*			he stands on hold him								*/
/*==============================================================*/
#define SNIPER_KICK_TM	6
static void sniper_kick( PLAYER_WORK *pl, PL2D_LOCAL_W *lw, const SNIPER_DATA *d )
{
	Float n ;

	if( pl->timer0 > SNIPER_KICK_TM ) return ;
	n = d->kick * ( SNIPER_KICK_TM + 1 - pl->timer0 ) / ( SNIPER_KICK_TM * ( SNIPER_KICK_TM + 1 ) / 2.0f ) ;
	pl->pos.x -= ( pl->disp_dir ? n : -n ) * nlCos( lw->sniper_ang ) ;
	if( pl->pl_stance != STANCE_AIR ) return ;
	pl->pos.y -= n * nlSin( lw->sniper_ang ) ;
	if( pl->pos.y < pl->ground_y ) pl->pos.y = pl->ground_y ;
}

/*==============================================================*/
static void sniper_move( PLAYER_WORK *pl, const SNIPER_DATA *d )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl ) ;
	VEC3 ofs ;

	if( d->hyper ) pl->hyper_bg_tm = 5 ;
	switch( pl->routine_2 ){
	case 0:
		if( pl->team_type == 6 ){	/* a delayed hyper: the freeze is on, and waits for his flash */
			pl->stop_move_flag = 0xff ;
			pl->stop_move_timer = 16 ;
		}
		pl->routine_2 = 1 ;
		pl->routine_3 = 0 ;
		pl->spd.x = pl->spd.y = 0.0f ;	/* in the air he hangs there until it is over */
		pl->acc.x = pl->acc.y = 0.0f ;
		if( pl->pl_stance != STANCE_AIR ){
			pl->pl_stance = STANCE_STAND ;
			pl->pos.y = pl->ground_y ;
			pl->sjump_flag = 0 ;
			pl_sp_ef_set( pl ) ;
		}
		pl->atck_no = d->at_wall ;
		HIT_RESET( pl ) ;
		pl_color_set( pl, PC_DEFAULT ) ;
		lw->sniper_tint = 0 ;
		lw->sniper_pose = pl->pl_stance == STANCE_AIR ? SNIPER_POSE_0 : 0 ;
		pl->timer0 = pl->timer1 = 0 ;
		sniper_start( pl, lw, d ) ;
		if( !d->hyper ) pl_voice_req( pl, d->voice ) ;	/* "Sniper" falls on the shot; the hyper calls at its flash */
		break ;
	case 1:
		if( d->hyper && pl->timer0 < HSNIPER_FLASH ) pl->stop_move_timer = pl->team_type == 6 ? 2 : 0 ;
		else if( d->hyper ) pl->delay_timer = 2 ;
		if( pl->timer1 && pl->timer0 < HSNIPER_THAW ) pl->timer0 = HSNIPER_THAW ;	/* the freeze was cut short */
		if( d->hyper && pl->timer0 == d->lock - 1 && pl->routine_3 < HSNIPER_WAIT && hsniper_wait_ck( pl ) ){
			pl->routine_3 ++ ;
			pl->timer0 -- ;
		}
		if( ++ pl->timer0 >= d->fire ){
			pl->routine_2 = 2 ;
			pl->timer0 = 0 ;
			pl->timer1 = d->rest ;
			sniper_pose_set( pl, lw ) ;
			if( !d->hyper ) pl_gauge_add( pl, 5 ) ;
			break ;
		}
		sniper_start( pl, lw, d ) ;
		if( pl->timer0 == SNIPER_RAYS && !sniper_ray_set( pl, d ) ){
			pl->stop_move_flag = pl->stop_move_timer = 0 ;
			pl->routine_2 = 3 ;
			pl->routine_3 = 0 ;
			pl->timer0 = 0 ;
			pl->timer1 = d->rest ;
			pl_char_set( pl, Char_Special, 22 ) ;
			break ;
		}
		if( d->hyper && pl->timer0 == HSNIPER_FLASH ){
			pl->stop_move_flag = pl->stop_move_timer = 0 ;
			ofs.x = -DOT_X( 20.0f ) ;
			ofs.y = DOT_Y( 50.0f ) ;
			ofs.z = 0.0f ;
			pl_hyper_start( pl, &ofs, 1 ) ;
			pl_voice_req( pl, d->voice ) ;
		}
		break ;
	case 2:
		if( d->hyper ) pl->delay_timer = 2 ;
		pl->timer0 ++ ;
		sniper_kick( pl, lw, d ) ;
		if( pl->timer0 < d->hold ){
			if( pl->pl_stance == STANCE_AIR ) sniper_pose_set( pl, lw ) ;
			break ;
		}
		if( d->hyper ) pl->delay_flag = pl->delay_timer = 0 ;
		pl->routine_2 = 3 ;
		pl->routine_3 = 0 ;
		pl->timer0 = 0 ;
		if( pl->pl_stance == STANCE_AIR ) sniper_pose_set( pl, lw ) ;
		else pl_char_set( pl, Char_Special, lw->sniper_pose < 18 ? 22 : lw->sniper_pose < 30 ? 23 : 24 ) ;	/* its last pose is the second blink */
		break ;
	default:
		pl->timer0 ++ ;
		if( pl->pl_stance == STANCE_AIR ){	/* level again by the end of the second blink */
			if( pl->timer0 >= SNIPER_AIR_REST ) pl->routine_3 = 1 ;
			else lw->sniper_pose = SNIPER_POSE_0 - lw->sniper_tilt * ( SNIPER_AIR_REST - 1 - pl->timer0 ) / ( SNIPER_AIR_REST - pl->timer0 ) ;
			if( !pl->routine_3 || pl->timer0 < pl->timer1 ) sniper_pose_set( pl, lw ) ;
		} else if( pl_char_move( pl ) < 0 && !pl->routine_3 ){
			pl->routine_3 = 1 ;
			if( d->rest ) pl_char_set( pl, Char_Super, 9 ) ;	/* Hyper Mystic Smash's recovery pose, as Hyper Mystic Ray */
		}
		if( !pl->routine_3 || pl->timer0 < pl->timer1 ) break ;
		if( d->hyper ) pl->hyper_bg = pl->hyper_bg_tm = 0 ;
		if( pl->pl_stance == STANCE_AIR ) pl_jump_ret( pl ) ;
		else pl_stand_ret( pl ) ;
		break ;
	}
}

static void sp_sniper( PLAYER_WORK *pl )
{
	sniper_move( pl, SNIPER_DATA_OF( pl ) ) ;
}

static void sp_hsniper( PLAYER_WORK *pl )
{
	sniper_move( pl, SNIPER_DATA_OF( pl ) ) ;
}

/****************************************************************/
/*			A frame of the freeze of his own side's flash, for	*/
/*			player_move (src/pl_main.c): Hyper Mystic Sniper's	*/
/*			startup goes on, a step a frame (two in a delayed	*/
/*			hyper's, whose freeze is about half as long), with	*/
/*			the eye's colour and the rays, whose				*/
/*			work the freeze stops. 0: he stands still as		*/
/*			anyone does											*/
/****************************************************************/
int pl2d_flash_move( PLAYER_WORK *pl )
{
	PLAYER_WORK *ew ;

	if( sniper_step( pl ) != 1 || pl->act_st != N_SUPER || pl->timer0 < HSNIPER_FLASH || pl->timer0 > HSNIPER_THAW ) return 0 ;
	pl->timer1 ++ ;
	pl->timer0 += pl->team_type == 6 ? 2 : 1 ;
	if( pl->timer0 > HSNIPER_THAW ) pl->timer0 = HSNIPER_THAW ;
	sniper_start( pl, PL2D_LW( pl ), SNIPER_DATA_OF( pl ) ) ;
	sniper_color( pl, PL2D_LW( pl ) ) ;
	for( ew = Work_chain_top[CHAIN_SHL] ; ew ; ew = ew->work_next ){
		if( ew->jmp_addr == sniper_ray_move && ew->master_w == pl && ew->routine_2 == PL2D_SNIPER_GATHER ) sniper_ray_move( ew ) ;
	}
	return 1 ;
}

/*==============================================================*/
/*			The white of his eye (colours 12 and 13 of his		*/
/*			first line) turns to the iris's colour (10 and 11)	*/
/*			of the costume he wears through a Sniper's startup,	*/
/*			keeps it through the shot and turns back. Each		*/
/*			frame, whatever he does: a Sniper cut short gives	*/
/*			the white back at once								*/
/*==============================================================*/
static void sniper_color( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	COL_WORK *col = &col_work[pl_w->col_no] ;
	Uint16 *org = get_pl_col_adrs( pl_w ) ;
	int i, sh, n, old = lw->sniper_tint ;

	n = 0 ;
	if( sniper_step( pl_w ) ){
		if( pl_w->routine_2 == 1 ) n = SNIPER_TINT * pl_w->timer0 / SNIPER_DATA_OF( pl_w )->open ;
		else if( pl_w->routine_2 == 2 ) n = SNIPER_TINT ;
		else if( pl_w->routine_2 == 3 && old > 1 ) n = old - 2 ;
		if( n > SNIPER_TINT ) n = SNIPER_TINT ;
	}
	if( !n && !old ) return ;
	lw->sniper_tint = n ;
	for( i = 0 ; i < 2 ; i ++ ){
		int from = org[12 + i], to = org[10 + i], c = from & COL_ALPHA ;

		if( !n && col->col[12 + i] != lw->sniper_col[i] ) continue ;
		for( sh = 0 ; sh < 12 ; sh += 4 ){
			int f = ( from >> sh ) & 15, g = ( to >> sh ) & 15 ;

			c |= ( f * ( SNIPER_TINT - n ) + g * n + SNIPER_TINT / 2 ) / SNIPER_TINT << sh ;
		}
		if( col->col[12 + i] != c ){
			col->col[12 + i] = c ;
			col->trans_flag = 1 ;
		}
		lw->sniper_col[i] = c ;
	}
}

/****************************************************************/
/*			The charge he has ready, for the glow on his eye	*/
/*			(sniper_ready_disp, src/disp.c): 1 for Mystic		*/
/*			Sniper's, 2 for the hyper's with a gauge level for	*/
/*			it, 0 for none. It is the readers' own state, so it	*/
/*			ends as they do: with the Sniper, or when a			*/
/*			release's 10 frames are over. Nothing is written.	*/
/*			None in a Sniper's startup and shot, with an eye	*/
/*			of their own, nor for the computer, whose reader	*/
/*			holds the buttons all the time						*/
/****************************************************************/
int pl2d_ready_ck( PLAYER_WORK *pl_w )
{
	int step = sniper_step( pl_w ) ;

	if( pl_w->cpu_flag || !pl_w->be_flag || pl_w->team_no || !pl_w->vital_new ) return 0 ;
	if( vs_sys_work.vs_st != VS_FIGHT || pl_w->routine_0 != PL_FIGHT || pl_w->act_st == N_CHANGE ) return 0 ;
	if( step == 1 || step == 2 || ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) return 0 ;
	if( pl_w->com_w9.step >= 2 && *pl_w->gauge_level ) return 2 ;
	return pl_w->com_w7.step >= 2 || pl_w->com_w8.step >= 2 ;
}

static void smash_init( PLAYER_WORK *pl_w );
static void smash_move( PLAYER_WORK *pl_w );
static void smash_end( PLAYER_WORK *pl_w );
static void smash_start( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_fly( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_fall( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_homing( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static int smash_chase_ck( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_chase( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_drag_hold( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void smash_drag_release( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );

/*==============================================================*/
static void sp_smash( PLAYER_WORK *pl_w )
{
	static void ( *smash_jmp[])( PLAYER_WORK *pl_w ) = {
		smash_init, smash_move, smash_end,
	} ;

	smash_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void smash_init( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_w->routine_2 ++ ;
	pl_w->push_ng_timer = 2 ;
	lw->unk_06 = 0 ;
	lw->smash_type = ( pl_w->pl_stance & 2 ) >> 1 ;
	lw->drag_no = 0 ;
	lw->drag_hits = 0 ;
	if( smash_chase_ck( pl_w, lw ) ) pl_w->target_w->fly_screen_flag = 0 ;	/* an aerial finisher's */
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->atck_no = pl_w->atck_level + 50 ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	if( pl_w->pl_stance == STANCE_AIR ){
		pl_w->pos.y += -DOT_Y( 40.0f ) ;
	} else {
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_sp_ef_set( pl_w ) ;
	}
	pl_dir_set( pl_w ) ;
	dm00_09_set( pl_w ) ;
	pl_char_set( pl_w, Char_Special, lw->smash_type + 3 ) ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	ef_color_set( pl_w, 1, pl_w->pl_color * 48 + 47, 1 ) ;
}

/*--------------------------------------------------------------*/
static void smash_move( PLAYER_WORK *pl_w )
{
	static void ( *smash_move_jmp[])( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw ) = {
		smash_start, smash_fly, smash_fall,
	} ;

	pl_w->push_ng_timer = 2 ;
	smash_move_jmp[pl_w->routine_3]( pl_w, PL2D_LW( pl_w ) ) ;
}

/*==============================================================*/
static void smash_start( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	Sint32 *spd ;

	smash_chase_ck( pl_w, lw ) ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_voice_req( pl_w, 21 ) ;
		if( pl_w->pl_stance == STANCE_AIR ) pl_w->pos.y += DOT_Y( 40.0f ) ;
		shl2d_02_set( pl_w ) ;
		pl_gauge_add( pl_w, 5 ) ;
		spd = smash_spd_tbl[lw->smash_type] ;
		spd += pl_w->atck_level * 4 ;
		pl_w->spd.x = *spd++ * 1.6666666f / 65536.0f ;
		pl_w->acc.x = *spd++ * 1.6666666f / 65536.0f ;
		pl_w->spd.y = *spd++ * 2.142857f / 65536.0f ;
		pl_w->acc.y = *spd * 2.142857f / 65536.0f ;
		if( pl_w->pl_dir ){
			pl_w->spd.x = -pl_w->spd.x ;
			pl_w->acc.x = -pl_w->acc.x ;
		}
		pl_w->atck_no = pl_w->atck_level + 50 ;
		pl_w->hit_flag = pl_w->atck_attr = 0 ;
		pl_w->unk_1c4 = 0 ;
		vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
		pl_w->atck_attr |= ATR_BACK_POS ;	/* draws in an opponent who guards; one it hits goes forward (smash_forward_set) */
		pl_w->routine_3 ++ ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_char_set( pl_w, Char_Special, 6 ) ;
		if( lw->chase_tm ){	/* he can hit from the first frame of the flight */
			lw->smash_type = 1 ;
			pl_char_set( pl_w, Char_Special, 5 ) ;
		}
	}
}

/*--------------------------------------------------------------*/
static void smash_fly( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( pl_w->hit_flag && !lw->drag_no ){
		if( pl_w->hit_flag & HR_GUARD ){
			lw->chase_tm = 0 ;
			pl_w->routine_3 ++ ;
			pl_w->spd.x = -pl_w->spd.x / 4.0f ;
			pl_w->spd.y = DOT_Y( 6.0f ) ;
			pl_w->acc.y = -1.2053571f ;
			pl_char_set( pl_w, Char_Special, 7 ) ;
			return ;
		}
	}
	if( smash_chase_ck( pl_w, lw ) ){
		smash_chase( pl_w, lw ) ;
		return ;
	}
	if( pl_w->pl_sp_type == pl2d_sp_smash && !lw->drag_no ) smash_homing( pl_w, lw ) ;
	if( !pl_w->cg_type ){
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
		if( pl_w->pos.y < pl_w->ground_y ){
			if( lw->drag_no ) smash_drag_release( pl_w, lw ) ;
			pl_w->routine_2 ++ ;
			pl_w->routine_3 = 0 ;
			pl_w->pl_stance = STANCE_STAND ;
			pl_w->pos.y = pl_w->ground_y ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_land_ef_set( pl_w ) ;
			pl_char_set( pl_w, Char_Special, 11 ) ;
			return ;
		}
		if( lw->drag_no ) smash_drag_hold( pl_w, lw ) ;
		pl_char_move( pl_w ) ;	/* a wall only stops him (pl_wall_ck): he goes on down along it */
	} else if( pl_char_move( pl_w ) < 0 ){
		lw->smash_type = 0 ;
		pl_char_set( pl_w, Char_Special, 9 ) ;
	}
}

/*--------------------------------------------------------------*/
static void smash_fall( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( !pl_w->cg_type ){
		pl_char_move( pl_w ) ;
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
	} else if( pl_char_move( pl_w ) < 0 ){
		lw->smash_type = 0 ;
		pl_char_set( pl_w, Char_Special, 9 ) ;
	}
	if( pl_w->pos.y < pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->routine_3 = 0 ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		lw->smash_type = -1 ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_land_ef_set( pl_w ) ;
		pl_char_set( pl_w, Char_Special, 11 ) ;
	}
}

/*--------------------------------------------------------------*/
static void smash_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_color_set( pl_w, PC_DEFAULT ) ;
		pl_stand_ret( pl_w ) ;
	}
}

/*==============================================================*/
/*			Turn to home in on the nearest of the other			*/
/*			side's three characters: the pose that hits			*/
/*==============================================================*/
static void smash_homing( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em ;
	int i, near = 0 ;
	Float r, dx, dy ;

	em = pl_work ;
	em += 1 >> ( pl_w->pl_no & 1 ) ;
	for( i = 0 ; i < 3 ; i++, em += 2 ){
		if( !em->be_flag ) continue ;
		r = ( em->size_top + em->size_bottom ) * 2.142857f ;
		dx = pl_w->pos.x - em->pos.x ;
		dy = pl_w->pos.y - em->pos.y + DOT_Y( em->size_bottom ) - r ;
		if( dx * dx + dy * dy < r * r ) near = 1 ;
	}
	if( near == lw->smash_type ) return ;
	lw->smash_type = near ;
	pl_char_set( pl_w, Char_Special, near ? 5 : 9 ) ;
}

/*==============================================================*/
/*			Cancelled from an air normal that hit: whether he	*/
/*			still has the opponent to fly at. The cancelled		*/
/*			hit's stop goes on, so they hang there until he		*/
/*			hits												*/
/*==============================================================*/
static int smash_chase_ck( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em = pl_w->target_w ;

	if( !lw->chase_tm ) return 0 ;
	if( em->routine_1 != PL_DAMAGE || em->dm_at_w != pl_w || em->pl_stance != STANCE_AIR || !em->vital_new ){
		lw->chase_tm = 0 ;
		return 0 ;
	}
	em->hit_stop = 2 ;
	return 1 ;
}

/*==============================================================*/
static void smash_chase( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float dx, dy ;

	lw->chase_tm -- ;
	dx = em->pos.x - ( pl_w->pl_dir ? SMASH_OFS_X : -SMASH_OFS_X ) - pl_w->pos.x ;
	dy = em->pos.y - SMASH_OFS_Y( em ) - pl_w->pos.y ;
	if( dx > SMASH_CHASE_X ) dx = SMASH_CHASE_X ;
	if( dx < -SMASH_CHASE_X ) dx = -SMASH_CHASE_X ;
	if( dy > SMASH_CHASE_Y ) dy = SMASH_CHASE_Y ;
	if( dy < -SMASH_CHASE_Y ) dy = -SMASH_CHASE_Y ;
	pl_w->pos.x += dx ;
	pl_w->pos.y += dy ;
	pl_char_move( pl_w ) ;
}

/*==============================================================*/
/*			Whether the opponent is still in the drag's own		*/
/*			hits: another hit, a knock-out or an escape takes	*/
/*			them out of it										*/
/*==============================================================*/
static int smash_drag_ok( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	int no = em->dm_atck_no & ATCK_NO_MASK ;

	return em->be_flag && em->routine_1 == PL_DAMAGE && em->dm_at_w == pl_w && em->vital_new
	 && ( em->dm_no == 1 || em->dm_no == 2 ) && em->pl_stance == STANCE_AIR && no >= 50 && no <= 55 ;
}

/*==============================================================*/
/*			An opponent hit by at_w whom the drag does not take	*/
/*			(knocked out, or a second one) flies the way he		*/
/*			does: ATR_BACK_POS alone would send them behind him	*/
/*==============================================================*/
static void smash_forward_set( PLAYER_WORK *pl_w, PLAYER_WORK *at_w )
{
	PLAYER_WORK *em = pl_work + ( 1 >> ( pl_w->pl_no & 1 ) ) ;
	int i ;

	for( i = 0 ; i < 3 ; i ++, em += 2 ){
		if( !em->be_flag || em->routine_1 != PL_DAMAGE || em->routine_2 || em->dm_hit_w != at_w || em->dm_at_w != pl_w ) continue ;
		if( pl_w->pl_dir ? em->back_spd_x < 0.0f : em->back_spd_x > 0.0f ) em->back_spd_x = -em->back_spd_x ;
		if( !em->vital_new ) PL2D_LW( pl_w )->drag_hits = 1 ;	/* no more hits: the after-images would hold the body in their hit stops */
	}
}

/****************************************************************/
/*			The Smash's first clean hit (at_w: he, or the		*/
/*			after-image that hit) starts the drag. Its hits are	*/
/*			spread over the rest of his flight					*/
/****************************************************************/
void pl2d_smash_drag( PLAYER_WORK *pl_w, PLAYER_WORK *at_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	PLAYER_WORK *em = pl_work + ( 1 >> ( pl_w->pl_no & 1 ) ) ;
	Float y, spd ;
	int i ;

	smash_forward_set( pl_w, at_w ) ;
	if( lw->drag_hits || pl_w->routine_2 != 1 || pl_w->routine_3 != 1 ) return ;	/* one drag a Smash */
	for( i = 0 ; em->dm_hit_w != at_w || !smash_drag_ok( pl_w, em ) ; em += 2 ){
		if( ++ i >= 3 ) return ;
	}
	lw->drag_no = em->work_no + 1 ;
	lw->drag_hits = 1 ;
	lw->chase_tm = 0 ;
	lw->drag_ofs.x = em->pos.x - pl_w->pos.x ;
	lw->drag_ofs.y = em->pos.y - pl_w->pos.y ;
	y = pl_w->pos.y ;
	spd = pl_w->spd.y ;
	for( i = 0 ; i < 120 && y > pl_w->ground_y ; i ++ ){
		y += spd ;
		spd += pl_w->acc.y ;
	}
	lw->drag_wait = i / SMASH_HITS ;
	if( lw->drag_wait < SMASH_HIT_WAIT ) lw->drag_wait = SMASH_HIT_WAIT ;
	lw->drag_tm = lw->drag_wait ;
	lw->smash_type = 1 ;
	pl_char_set( pl_w, Char_Special, 5 ) ;
	smash_drag_hold( pl_w, lw ) ;
}

/*==============================================================*/
/*			Holds the opponent ahead of him, inside the			*/
/*			screen's walls (he stops where they do) and above	*/
/*			the floor, and hits them. Their speed is kept at 0	*/
/*			under their own gravity, so it does not matter		*/
/*			which of the two moves first, and one he no longer	*/
/*			holds falls											*/
/*==============================================================*/
static void smash_drag_hold( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em = &pl_work[lw->drag_no - 1] ;
	Float x, lo, hi ;

	if( !smash_drag_ok( pl_w, em ) ){
		lw->drag_no = 0 ;
		return ;
	}
	lw->drag_spd.x = pl_w->spd.x ;
	lw->drag_spd.y = pl_w->spd.y ;
	lw->drag_acc.x = pl_w->acc.x ;
	lw->drag_acc.y = pl_w->acc.y ;
	lw->drag_ofs.x += ( ( pl_w->pl_dir ? SMASH_OFS_X : -SMASH_OFS_X ) - lw->drag_ofs.x ) / 4.0f ;
	lw->drag_ofs.y += ( SMASH_OFS_Y( em ) - lw->drag_ofs.y ) / 4.0f ;
	x = pl_w->pos.x + lw->drag_ofs.x ;
	lo = scr_work.eye[0].x - SMASH_WALL ;
	hi = scr_work.eye[0].x + SMASH_WALL ;
	if( x < lo || x > hi ){
		x = x < lo ? lo : hi ;
		pl_w->pos.x = x - lw->drag_ofs.x ;
	}
	em->pos.x = x ;
	em->pos.y = pl_w->pos.y + lw->drag_ofs.y ;
	if( em->pos.y < em->ground_y + DOT_Y( 4.0f ) ) em->pos.y = em->ground_y + DOT_Y( 4.0f ) ;
	em->back_spd_x = em->back_spd_y = 0.0f ;
	em->blow_spd = em->blow_acc = 0.0f ;
	em->spd.x = em->spd.y = 0.0f ;
	em->acc.x = 0.0f ;
	em->acc.y = -1.4732143f ;
	em->fly_screen_flag = 0 ;
	em->recover_ng_flag = !( em->pds_strip & PDS_TECH ) ;
	if( lw->drag_hits < SMASH_HITS && -- lw->drag_tm == 0 ){
		lw->drag_tm = lw->drag_wait ;
		lw->drag_hits ++ ;
		HIT_RESET( pl_w ) ;
	}
}

/*==============================================================*/
/*			Ends the drag: the opponent flies on alone along	*/
/*			the arc, at the speed and pull he had, into a soft	*/
/*			knockdown on the floor. From here on the arc is		*/
/*			theirs, whatever he does next						*/
/*==============================================================*/
static void smash_drag_release( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em = &pl_work[lw->drag_no - 1] ;

	lw->drag_no = 0 ;
	if( !smash_drag_ok( pl_w, em ) ) return ;
	if( !em->routine_2 ){	/* the last hit's reaction has not begun: past its first step, which takes the hit's own knock-back */
		em->routine_2 = 1 ;
		em->timer1 = 0 ;
	}
	em->back_spd_x = em->back_spd_y = 0.0f ;
	em->blow_spd = em->blow_acc = 0.0f ;
	em->spd.x = lw->drag_spd.x ;
	em->spd.y = lw->drag_spd.y ;
	em->acc.x = lw->drag_acc.x ;
	em->acc.y = lw->drag_acc.y ;
	em->recover_ng_flag = !( em->pds_strip & PDS_TECH ) ;
}

/*==============================================================*/
/*			The flight has just ended. An opponent his last		*/
/*			frame of it hit (he and they hit each other at		*/
/*			once) had no drag: they go straight on along the	*/
/*			arc instead of flying at him. His own direction		*/
/*			may have turned with the hit he took				*/
/*==============================================================*/
static void smash_trade_ck( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em = pl_work + ( 1 >> ( pl_w->pl_no & 1 ) ) ;
	int i, no ;

	for( i = 0 ; i < 3 ; i ++, em += 2 ){
		no = em->dm_atck_no & ATCK_NO_MASK ;
		if( !em->be_flag || em->routine_1 != PL_DAMAGE || em->routine_2 || em->dm_at_w != pl_w || no < 50 || no > 55 ) continue ;
		if( em->back_spd_x * lw->drag_spd.x < 0.0f ) em->back_spd_x = -em->back_spd_x ;	/* one knocked out */
		lw->drag_no = em->work_no + 1 ;
		smash_drag_release( pl_w, lw ) ;
	}
}

/*==============================================================*/
/*			Each frame, the hit stop's too and whatever he		*/
/*			does: his own first hit starts the drag, and the	*/
/*			opponent is let go once the Smash has ended early	*/
/*			(a hit on him, a cancel, a tag)						*/
/*==============================================================*/
static void smash_drag_ck( PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em ;

	int smash = pl_w->routine_1 == PL_NORM && pl_w->act_st == N_SPECIAL && pl_w->pl_sp_type == pl2d_sp_smash ;

	if( !smash ) lw->chase_tm = 0 ;
	if( !smash || pl_w->routine_2 != 1 || pl_w->routine_3 != 1 ){
		if( lw->drag_no ) smash_drag_release( pl_w, lw ) ;
		else if( lw->arc_flag ) smash_trade_ck( pl_w, lw ) ;
		lw->arc_flag = 0 ;
		return ;
	}
	lw->arc_flag = 1 ;
	if( !lw->drag_no ){
		lw->drag_spd.x = pl_w->spd.x ;
		lw->drag_spd.y = pl_w->spd.y ;
		lw->drag_acc.x = pl_w->acc.x ;
		lw->drag_acc.y = pl_w->acc.y ;
		if( ( pl_w->hit_flag & HR_HIT ) && !( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) ) pl2d_smash_drag( pl_w, pl_w ) ;
		return ;
	}
	em = &pl_work[lw->drag_no - 1] ;
	if( lw->drag_hits > 1 && pl_w->hit_stop > SMASH_HIT_STOP && smash_drag_ok( pl_w, em ) ) pl_w->hit_stop = em->hit_stop = SMASH_HIT_STOP ;
}

static void devital_init( PLAYER_WORK *pl_w );
static void devital_move( PLAYER_WORK *pl_w );
static void devital_end( PLAYER_WORK *pl_w );
static void devital_catch( PLAYER_WORK *pl_w );
static void devital_hold( PLAYER_WORK *pl_w );
static void devital_rise( PLAYER_WORK *pl_w );
static void devital_throw( PLAYER_WORK *pl_w );
static void devital_fall( PLAYER_WORK *pl_w );

/*==============================================================*/
static void sp_devital( PLAYER_WORK *pl_w )
{
	static void ( *devital_jmp[])( PLAYER_WORK *pl_w ) = {
		devital_init, devital_move, devital_end,
	} ;

	devital_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void devital_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_gauge_add( pl_w, 5 ) ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_char_set( pl_w, Char_Special, 12 ) ;
}

/*--------------------------------------------------------------*/
static void devital_move( PLAYER_WORK *pl_w )
{
	static void ( *devital_move_jmp[])( PLAYER_WORK *pl_w ) = {
		devital_catch, devital_hold, devital_rise, devital_throw, devital_fall,
	} ;

	devital_move_jmp[pl_w->routine_3]( pl_w ) ;
}

/*==============================================================*/
static void devital_catch( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	VEC3 pos ;	/* never used, but it takes stack space */

	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Special, 17 ) ;
	} else if( ( em = pl_catch_ck( pl_w ) ) ){
		pl_w->routine_3 ++ ;
		pl_w->sp_ng_timer = 3 ;
		pl_w->catch_flag = 1 ;
		pl_w->catch_no = 0xc3 ;
		scr_excep_set( pl_w, 5, 5 ) ;
		pl_sp_catch_set( pl_w, em ) ;
		em->ukemi_flag = 0 ;
		pl_char_set( pl_w, Char_Special, 13 ) ;
		nage_se_req( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void devital_hold( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_w->catch_flag = 1 ;
	pl_w->sp_ng_timer = 3 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_3 ++ ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->spd.y = DOT_Y( 13.0f ) ;
		pl_w->acc.y = -0.6696428f ;
		lw->rise_flag = 0 ;
		pls2d_00_set( pl_w, 3 ) ;
	}
}

/*--------------------------------------------------------------*/
static void devital_rise( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_w->catch_flag = 1 ;
	pl_w->sp_ng_timer = 3 ;
	if( lw->rise_flag >= 0 ){
		pl_char_move( pl_w ) ;
		if( pl_w->spd.y >= 0.0f ){
			pl_w->pos.y += pl_w->spd.y ;
			pl_w->spd.y += pl_w->acc.y ;
		}
		if( lw->rise_flag > 0 ){
			pl_w->routine_3 ++ ;
			pl_char_set( pl_w, Char_Special, 14 ) ;
		}
	} else {
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->catch_flag = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void devital_throw( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	pl_w->catch_flag = 1 ;
	pl_w->sp_ng_timer = 3 ;
	if( pl_w->spd.y >= 0.0f ){
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
	}
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_3 ++ ;
		pl_w->spd.y = -DOT_Y( 11.0f ) ;
		pl_w->acc.y = 0.0f ;
		pl_w->atck_no = pl2d_at_devital ;
		pl_w->hit_flag = pl_w->atck_attr = 0 ;
		pl_w->unk_1c4 = 0 ;
		vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
		pl_char_set( pl_w, Char_Special, 15 ) ;
	} else if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->dir = 16 ;
		pl_w->catch_flag = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_dir = pl_w->pl_dir ;
		em->atck_no = pl2d_at_devital_throw ;
		em->ukemi_flag = 0 ;
		SCR_EXCEP_SET ;
	}
}

/*--------------------------------------------------------------*/
static void devital_fall( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	Float y ;

	if( pl_w->cg_type ){
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
		y = pl_w->ground_y + DOT_Y( 36.0f ) ;
		if( pl_w->pos.y <= y ) pl_w->pos.y = y ;
		else return ;
	}
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 ++ ;
		pl_w->routine_3 = 0 ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		lw->rise_flag = -1 ;
		pl_char_set( pl_w, Char_Special, 16 ) ;
	}
}

/*--------------------------------------------------------------*/
static void devital_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void chaos_init( PLAYER_WORK *pl_w );
static void chaos_move( PLAYER_WORK *pl_w );
static void chaos_end( PLAYER_WORK *pl_w );
static void chaos_catch( PLAYER_WORK *pl_w );

/*==============================================================*/
static void sp_chaos( PLAYER_WORK *pl_w )
{
	static void ( *chaos_jmp[])( PLAYER_WORK *pl_w ) = {
		chaos_init, chaos_move, chaos_end, chaos_catch,
	} ;

	chaos_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void chaos_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 0 ) ;
}

/*--------------------------------------------------------------*/
static void chaos_move( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	VEC3 ofs ;

	pl_char_move( pl_w ) ;
	if( pl_w->cg_type & 1 ){
		pl_w->cg_type ^= 1 ;
		ofs.x = DOT_X( 40.0f ) ;
		ofs.y = DOT_Y( 62.0f ) ;
		pl_hyper_start( pl_w, &ofs, 3 ) ;
		pl_w->atck_no = pl2d_at_chaos ;
		pl_w->hit_flag = pl_w->atck_attr = 0 ;
		pl_w->unk_1c4 = 0 ;
		vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	}
	if( pl_w->cg_type & 2 ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type ^= 2 ;
		pls2d_00_set( pl_w, 5 ) ;
		lw->power_step = 2 ;
		lw->power_timer = 500 ;
		lw->release_flag = 0 ;
		lw->col_cnt = 8 ;
		lw->col_no = 0 ;
		Timer_Gauge_Set( pl_w, &lw->power_timer, 6 ) ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void chaos_catch_start( PLAYER_WORK *pl_w );
static void chaos_catch_wait( PLAYER_WORK *pl_w );
static void chaos_catch_up( PLAYER_WORK *pl_w );
static void chaos_catch_burst( PLAYER_WORK *pl_w );
static void chaos_catch_drop( PLAYER_WORK *pl_w );
static void chaos_catch_appear( PLAYER_WORK *pl_w );
static void chaos_catch_fall( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			The powered-up grab: carried off screen and			*/
/*			dropped back										*/
/*==============================================================*/
static void chaos_catch( PLAYER_WORK *pl_w )
{
	static void ( *chaos_catch_jmp[])( PLAYER_WORK *pl_w ) = {
		chaos_catch_start, chaos_catch_wait, chaos_catch_up, chaos_catch_burst,
		chaos_catch_drop, chaos_catch_appear, chaos_catch_fall,
	} ;

	chaos_catch_jmp[pl_w->routine_3]( pl_w ) ;
}

/*==============================================================*/
static void chaos_catch_start( PLAYER_WORK *pl_w )
{
	Sint16 *ofs ;
	Float x ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_3 ++ ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
	}
	if( pl_w->cg_type & 1 ){
		pl_w->cg_type ^= 1 ;
		ofs = &chaos_ofs_tbl[pl_w->pl_stance * 2] ;
		x = *ofs++ * 1.6666666f ;
		if( pl_w->pl_dir ) x = -x ;
		pl_w->pos.x += x ;
		pl_w->pos.y += *ofs * 2.142857f ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_wait( PLAYER_WORK *pl_w )
{
	SCR_WORK *scr = &scr_work ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	pl_char_move( pl_w ) ;
	if( !pl_w->cg_type ){
		pl_w->routine_3 ++ ;
		scr_excep_set( pl_w, 5, 5 ) ;
		pl_w->spd.x = scr->scr_left + 320.0f ;
		pl_w->spd.y = scr->stage_top + -DOT_Y( 144.0f ) ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_up( PLAYER_WORK *pl_w )
{
	int dx, dy ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	pl_char_move( pl_w ) ;
	pl_w->pos.x += ( pl_w->spd.x - pl_w->pos.x ) / 16.0f ;
	pl_w->pos.y += ( pl_w->spd.y - pl_w->pos.y ) / 16.0f ;
	dx = ( Sint16 )pl_w->pos.x - ( Sint16 )pl_w->spd.x ;
	dy = ( Sint16 )pl_w->pos.y - ( Sint16 )pl_w->spd.y ;
	if( dx < 0 ) dx = -dx ;
	if( dy < 0 ) dy = -dy ;
	if( dx <= 1 && dy <= 1 ){
		pl_w->routine_3 ++ ;
		pl_w->pos.x = pl_w->spd.x ;
		pl_w->pos.y = pl_w->spd.y ;
		pl_char_set( pl_w, Char_Catch, 7 ) ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_burst( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;
	int i ;
	PLAYER_WORK *em ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	if( pl_char_move( pl_w ) >= 0 ){
		if( pl_w->cg_type & 1 ){
			pl_w->cg_type ^= 1 ;
			scr_excep_set( pl_w, 1, 1 ) ;
			pls2d_00_set( pl_w, 6 ) ;
		}
	} else {
		for( i = 0 ; i < 16 ; i++ ){
			if( !( ew = pls2d_00_set( pl_w, 7 ) ) ) break ;
			ew->sub_type = i ;
		}
		em = pl_w->catch_w ;
		em->routine_2 ++ ;
		pl_w->routine_3 ++ ;
		pl_w->disp_flag = 0 ;
		pl_w->timer0 = 48 ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_drop( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	PLAYER_WORK *em ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	if( -- pl_w->timer0 == 0 ){
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_dir = pl_w->pl_dir ;
		em->pl_stance = STANCE_AIR ;
		em->atck_no = pl2d_at_chaos_drop ;
		em->routine_2 = 0 ;
		em->ukemi_flag = 0 ;
		scr_excep_clr() ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		pl_w->routine_3 ++ ;
		pl_w->type = 0 ;
		pl_w->timer0 = 64 ;
		lw->release_flag = -1 ;
		RATE_CLR_X( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_appear( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	if( !pl_w->type ){
		if( -- pl_w->timer0 == 0 ){
			pl_w->type ++ ;
			pl_w->disp_flag = 1 ;
			pl_w->pl_stance = STANCE_AIR ;
			pl_w->pos.y = pl_w->ground_y ;
			pl_w->pos.y += DOT_Y( 64.0f ) ;
			pl_dir_set( pl_w ) ;
			pl_char_set( pl_w, Char_Appear, 0 ) ;
		}
	} else if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_3 ++ ;
		pls2d_00_set( pl_w, 1 ) ;
		pl_w->spd.y = -DOT_Y( 5.0f ) ;
		pl_w->acc.y = -0.9375f ;
		lw->power_step = 0 ;
		pl_char_set( pl_w, Char_Jump, 9 ) ;
	}
}

/*--------------------------------------------------------------*/
static void chaos_catch_fall( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y < pl_w->ground_y ){
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_land_ef_set( pl_w ) ;
		pl_stand_ret( pl_w ) ;
	}
}

static void power_catch( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			A powered-up normal attack							*/
/*==============================================================*/
static void power_atck( PLAYER_WORK *pl_w )
{
	Uint8 atck ;
	Sint8 no ;

	if( !pl_w->pl_stance ){
		no = 1 ;
		atck = 58 ;
	} else {
		no = 2 ;
		atck = 59 ;
	}
	pl_w->atck_no = atck ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Super, no ) ;
}

/*==============================================================*/
static void power_jump_atck( PLAYER_WORK *pl_w )
{
	pl_w->atck_no = pl2d_at_chaos_jump ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Super, 3 ) ;
}

/*==============================================================*/
static void power_move( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type && pl_sp_catch_ck( pl_w ) ){
		power_catch( pl_w ) ;
		return ;
	}
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void power_jump_move( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type && pl_sp_catch_ck( pl_w ) ){
		power_catch( pl_w ) ;
		return ;
	}
	if( pl_char_move( pl_w ) < 0 ){
		pl_jump_ret( pl_w ) ;
		return ;
	}
	if( pl_w->pos.y < pl_w->ground_y ){
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_land_set( pl_w ) ;
	}
}

/*==============================================================*/
/*			A powered-up attack hit: it becomes the grab,		*/
/*			and the power-up ends								*/
/*==============================================================*/
static void power_catch( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;	/* unused */
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	PLAYER_WORK *em = pl_w->em_w ;

	lw->power_timer = 1 ;
	pl_w->catch_flag = 1 ;
	pl_w->catch_no = 0xc4 ;
	pl_sp_catch_set( pl_w, em ) ;
	nage_se_req( pl_w ) ;
	act_st_set( pl_w, N_SUPER ) ;
	pl_hyper_flash_came( pl_w ) ;	/* Chaos Dimension has flashed as it began: a tag waits for no flash here */
	pl_w->routine_2 = 3 ;
	pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl2d_sp_chaos ;
	em->routine_2 = 0 ;
	em->routine_3 = 0 ;
	em->ukemi_flag = 0 ;
	scr_excep_set( pl_w, 5, 0 ) ;
	pl_char_set( pl_w, Char_Catch, pl_w->pl_stance + 3 ) ;
	pl_w->delay_flag = 0xff ;
	pl_w->delay_timer = 16 ;
	pl_w->hyper_bg = 1 ;
	vs_sys_w->hyper_bg_req = ( pl_w->pl_no << 4 ) | 1 ;
	pl_w->hyper_bg_tm = 16 ;
}

static void hsmash_init( PLAYER_WORK *pl_w );
static void hsmash_move( PLAYER_WORK *pl_w );
static void hsmash_end( PLAYER_WORK *pl_w );

/*==============================================================*/
static void sp_hsmash( PLAYER_WORK *pl_w )
{
	static void ( *hsmash_jmp[])( PLAYER_WORK *pl_w ) = {
		hsmash_init, hsmash_move, hsmash_end,
	} ;

	hsmash_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void hsmash_init( PLAYER_WORK *pl_w )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_w->routine_2 ++ ;
	pl_w->routine_3 = 0 ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->timer0 = 10 ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->atck_no = pl2d_at_hsmash ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 7 ) ;
}

/*--------------------------------------------------------------*/
static void hsmash_move( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	if( !pl_w->routine_3 ){
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
		pl_char_move( pl_w ) ;
		if( pl_w->cg_type & 1 ){
			pl_w->stop_move_flag = 0 ;
			pl_w->stop_move_timer = 0 ;
			pl_w->routine_3 ++ ;
			pl_w->cg_type ^= 1 ;
			ofs.x = DOT_X( 40.0f ) ;
			ofs.y = -DOT_Y( 62.0f ) ;
			pl_hyper_start( pl_w, &ofs, 1 ) ;
		}
	} else {
		pl_w->delay_timer = 2 ;
		pl_w->hyper_bg_tm = 5 ;
		if( pl_char_move( pl_w ) >= 0 ){
			if( pl_w->cg_type & 2 ){
				pl_w->cg_type ^= 2 ;
				shl2d_01_set( pl_w ) ;
			}
		} else if( -- pl_w->timer0 == 0 ){
			pl_w->delay_flag = 0 ;
			pl_w->delay_timer = 0 ;
			pl_w->routine_2 ++ ;
			pl_w->routine_3 = 0 ;
			pl_char_set( pl_w, Char_Super, 9 ) ;
		}
	}
}

/*--------------------------------------------------------------*/
static void hsmash_end( PLAYER_WORK *pl_w )
{
	pl_w->hyper_bg_tm = 5 ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

static void chouhatsu_init( PLAYER_WORK *pl_w );
static void chouhatsu_move( PLAYER_WORK *pl_w );

/*==============================================================*/
static void sp_chouhatsu( PLAYER_WORK *pl_w )
{
	static void ( *chouhatsu_jmp[])( PLAYER_WORK *pl_w ) = {
		chouhatsu_init, chouhatsu_move,
	} ;

	chouhatsu_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void chouhatsu_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Extra, 0 ) ;
}

/*--------------------------------------------------------------*/
static void chouhatsu_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void snapback_init( PLAYER_WORK *pl_w );
static void snapback_move( PLAYER_WORK *pl_w );

/*==============================================================*/
static void sp_snapback( PLAYER_WORK *pl_w )
{
	static void ( *snapback_jmp[])( PLAYER_WORK *pl_w ) = {
		snapback_init, snapback_move,
	} ;

	snapback_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void snapback_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->atck_no = pl2d_at_snapback ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	ef_color_set( pl_w, 0, pl_w->pl_color * 48 + 34, 1 ) ;
	pl_char_set( pl_w, Char_Special, 20 ) ;
}

/*--------------------------------------------------------------*/
static void snapback_move( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	if( pl_char_move( pl_w ) < 0 ){
		pl_stand_ret( pl_w ) ;
	} else if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		ofs.x = -DOT_X( 14.0f ) ;
		ofs.y = DOT_Y( 80.0f ) ;
		pl_snap_flash( pl_w, &ofs ) ;
	}
}

/****************************************************************/
/*			The moves done with a partner: a team hyper			*/
/*			combo, a combined hyper and an assist				*/
/****************************************************************/
/* The team hyper combo is Hyper Mystic Ray when the chosen assist is the
   gamma one (Mystic Ray), and Hyper Mystic Smash otherwise. An older disc
   lacks the sweep's frames (as in ray_ck) and keeps Hyper Mystic Smash. */
static void team_hyper_set( PLAYER_WORK *pl_w )
{
	pl_w->routine_3 = pl_w->routine_2 = pl_w->routine_1 = PL_NORM ;
	if( pl_w->pl_personal != 2 || ( ( Sint32 * )pl_w->spr_adrs )[0] < PL2D_SPRITES * 4 ) pl_w->pl_sp_type = pl2d_sp_hsmash ;
	else pl_w->pl_sp_type = pl2d_sp_hray ;
	act_st_set( pl_w, N_SUPER ) ;
}

/****************************************************************/
void pl2d_sp_unison( PLAYER_WORK *pl_w )
{
	team_hyper_set( pl_w ) ;
}

/****************************************************************/
void pl2d_sp_gattai( PLAYER_WORK *pl_w )
{
	team_hyper_set( pl_w ) ;
}

/****************************************************************/
void pl2d_sp_assist( PLAYER_WORK *pl_w )
{
	pl_w->routine_3 = pl_w->routine_2 = pl_w->routine_1 = PL_NORM ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl2d_sp_stare ;
		pl_w->atck_level = 1 ;
		pl_w->timer1 = 0 ;	/* no second punch makes it LP+HP's */
		break ;
	case 1:
		pl_w->pl_sp_type = pl2d_sp_smash ;
		pl_w->atck_level = 2 ;
		break ;
	case 2:
		/* H Mystic Ray, from the corner behind the point (pl_assist_in_set, src/pl_act.c).
		   Only the work's own fields here: the character select asks this slot of a
		   zeroed work (sel_assist_move, src/sel_label.c), which has no spr_adrs. */
		pl_w->pl_sp_type = pl2d_sp_ray ;
		pl_w->atck_level = 2 ;
		break ;
	}
	act_st_set( pl_w, N_SPECIAL ) ;
}

/****************************************************************/
void pl2d_sp_zero( PLAYER_WORK *pl_w )
{
	pl_w->routine_3 = pl_w->routine_2 = pl_w->routine_1 = PL_NORM ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl2d_sp_stare ;
		pl_w->atck_level = 1 ;
		pl_w->timer1 = 0 ;	/* no second punch makes it LP+HP's */
		break ;
	case 1:
	case 2:
		pl_w->pl_sp_type = pl2d_sp_smash ;
		pl_w->atck_level = 2 ;
		break ;
	}
	act_st_set( pl_w, N_SPECIAL ) ;
}

static void t_kick_init( PLAYER_WORK *pl_w );
static void t_kick_jump( PLAYER_WORK *pl_w );
static void t_kick_land( PLAYER_WORK *pl_w );

/****************************************************************/
/*			The partner's jump in								*/
/****************************************************************/
void pl2d_t_kick( PLAYER_WORK *pl_w )
{
	static void ( *t_kick_jmp[])( PLAYER_WORK *pl_w ) = {
		t_kick_init, t_kick_jump, t_kick_land,
	} ;

	t_kick_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void t_kick_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_w->spd.x = -DOT_X( 22.0f ) ;
	if( pl_w->pl_dir ) pl_w->spd.x = -pl_w->spd.x ;
	pl_w->spd.y = -DOT_Y( 4.0f ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->atck_no = pl2d_at_t_kick ;
	pl_w->hit_flag = pl_w->atck_attr = 0 ;
	pl_w->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
	pl_char_set( pl_w, Char_Special, 18 ) ;
}

/*--------------------------------------------------------------*/
static void t_kick_jump( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_land_ef_set( pl_w ) ;
		pl_char_set( pl_w, Char_Special, 19 ) ;
	}
}

/*--------------------------------------------------------------*/
static void t_kick_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stop_stand_ret( pl_w ) ;
}

/****************************************************************/
/*			Can a throw start?									*/
/****************************************************************/
PLAYER_WORK *pl2d_catch_ck( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;
	PLAYER_WORK *em ;

	if( lw->power_step ) return 0 ;
	if( lw->unk_0c ) return 0 ;
	if( !( pl_w->atck_lever & ( KEY_FORWARD | KEY_BACK ) ) ) return 0 ;
	if( !pl_w->atck_level ) return 0 ;
	if( !pl_w->atck_pk ){
		if( pl_w->pl_stance != STANCE_AIR ){
			if( ( em = pl_catch_ck( pl_w ) ) ){
				pl_w->catch_no = 0 ;
				return em ;
			}
		} else {
			if( ( em = pl_catch_ck( pl_w ) ) ){
				pl_w->catch_no = 1 ;
				return em ;
			}
		}
	} else {
		if( ( em = pl_catch_ck( pl_w ) ) ){
			pl_w->catch_no = 2 ;
			return em ;
		}
	}
	return 0 ;
}

static void nml_p_set( PLAYER_WORK *pl_w );
static void jump_p_set( PLAYER_WORK *pl_w );
static void k_set( PLAYER_WORK *pl_w );
static void catch_set_none( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Start the throw that pl2d_catch_ck chose			*/
/****************************************************************/
void pl2d_catch_set( PLAYER_WORK *pl_w )
{
	static void ( *catch_set_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_p_set, jump_p_set, k_set, catch_set_none, catch_set_none,
	} ;

	catch_set_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

/*==============================================================*/
static void nml_p_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	scr_excep_set( pl_w, 5, 5 ) ;
	if( pl_w->atck_lever & KEY_FORWARD ){
		pl_w->disp_dir ^= 1 ;
		pl_w->pl_dir ^= 1 ;
	}
	catch_gauge_add( pl_w ) ;
	ofs.x = -40.0f ;
	ofs.y = DOT_Y( 64.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	pl_w->routine_3 = pl_w->routine_2 = 0 ;
	pl_char_set( pl_w, Char_Catch, 0 ) ;
}

/*==============================================================*/
static void jump_p_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	scr_excep_set( pl_w, 5, 5 ) ;
	if( pl_w->atck_lever & KEY_BACK ){
		pl_w->disp_dir ^= 1 ;
		pl_w->pl_dir ^= 1 ;
	}
	catch_gauge_add( pl_w ) ;
	ofs.x = -DOT_X( 64.0f ) ;
	ofs.y = DOT_Y( 80.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	pl_w->routine_3 = pl_w->routine_2 = 0 ;
	pl_char_set( pl_w, Char_Catch, 1 ) ;
}

/*==============================================================*/
static void k_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	scr_excep_set( pl_w, 5, 5 ) ;
	if( pl_w->atck_lever & KEY_BACK ){
		pl_w->disp_dir ^= 1 ;
		pl_w->pl_dir ^= 1 ;
	}
	catch_gauge_add( pl_w ) ;
	ofs.x = -DOT_X( 80.0f ) ;
	ofs.y = DOT_Y( 48.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	pls2d_00_set( pl_w, 2 ) ;
	hold_renda_set( pl_w->catch_w, 50 ) ;
	catch_renda_set( pl_w, 3 ) ;
	pl_w->routine_3 = pl_w->routine_2 = 0 ;
	pl_char_set( pl_w, Char_Catch, 2 ) ;
}

/*==============================================================*/
static void catch_set_none( PLAYER_WORK *pl_w )
{
}

static void nml_p_catch( PLAYER_WORK *pl_w );
static void jump_p_catch( PLAYER_WORK *pl_w );
static void k_catch( PLAYER_WORK *pl_w );
static void catch_none_devital( PLAYER_WORK *pl_w );
static void catch_none_chaos( PLAYER_WORK *pl_w );

/****************************************************************/
/*			A throw in progress									*/
/****************************************************************/
void pl2d_catch( PLAYER_WORK *pl_w )
{
	static void ( *catch_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_p_catch, jump_p_catch, k_catch, catch_none_devital, catch_none_chaos,
	} ;

	pl_w->catch_flag = 1 ;
	catch_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

static void nml_p_catch_init( PLAYER_WORK *pl_w );
static void nml_p_catch_move( PLAYER_WORK *pl_w );
static void nml_p_catch_end( PLAYER_WORK *pl_w );

/*==============================================================*/
static void nml_p_catch( PLAYER_WORK *pl_w )
{
	static void ( *nml_p_catch_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_p_catch_init, nml_p_catch_move, nml_p_catch_end,
	} ;

	nml_p_catch_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void nml_p_catch_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	nml_p_catch_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void nml_p_catch_move( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_dir = pl_w->pl_dir ;
		em->pl_stance = STANCE_AIR ;
		em->atck_no = pl2d_at_throw_p ;
		pl_w->dir = 5 ;
		if( pl_w->pl_dir ) pl_w->dir = 27 ;
		scr_excep_clr() ;
	}
}

/*--------------------------------------------------------------*/
static void nml_p_catch_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_dir_set( pl_w ) ;
		pl_stand_ret( pl_w ) ;
	}
}

static void jump_p_catch_init( PLAYER_WORK *pl_w );
static void jump_p_catch_move( PLAYER_WORK *pl_w );
static void jump_p_catch_end( PLAYER_WORK *pl_w );

/*==============================================================*/
static void jump_p_catch( PLAYER_WORK *pl_w )
{
	static void ( *jump_p_catch_jmp[])( PLAYER_WORK *pl_w ) = {
		jump_p_catch_init, jump_p_catch_move, jump_p_catch_end,
	} ;

	jump_p_catch_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void jump_p_catch_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	jump_p_catch_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void jump_p_catch_move( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_dir = pl_w->pl_dir ;
		em->pl_stance = STANCE_AIR ;
		em->atck_no = pl2d_at_air_throw ;
		pl_w->dir = 10 ;
		if( pl_w->pl_dir ) pl_w->dir = 22 ;
		scr_excep_clr() ;
	}
}

/*--------------------------------------------------------------*/
static void jump_p_catch_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->spd.y = -DOT_Y( 3.0f ) ;
		pl_w->acc.y = -DOT_Y( 0.25f ) ;
		pl_jump_ret( pl_w ) ;
	}
}

static void k_catch_init( PLAYER_WORK *pl_w );
static void k_catch_move( PLAYER_WORK *pl_w );
static void k_catch_end( PLAYER_WORK *pl_w );

/*==============================================================*/
static void k_catch( PLAYER_WORK *pl_w )
{
	static void ( *k_catch_jmp[])( PLAYER_WORK *pl_w ) = {
		k_catch_init, k_catch_move, k_catch_end,
	} ;

	k_catch_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void k_catch_init( PLAYER_WORK *pl_w )
{
	PL2D_LOCAL_W *lw = PL2D_LW( pl_w ) ;

	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->timer0 = 120 ;
		pl_w->type = ( pl_w->pl_stance & 2 ) >> 1 ;
		lw->col_timer = 9 ;
		lw->col_cnt = 0 ;
		lw->col_no = 1 ;
		pl_w->type = ( pl_w->pl_stance & 2 ) >> 1 ;
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.y = DOT_Y( 0.125f ) ;
		pl_w->pos.y -= DOT_Y( 4.0f ) ;
		pl_voice_req( pl_w, 36 ) ;
	}
}

/*--------------------------------------------------------------*/
static void k_catch_move( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->catch_w ;
	Float spd ;
	Uint8 atck ;

	if( pl_char_move( pl_w ) < 0 ){
		hold_damage( em, -3 ) ;
		if( !em->vital_new ) goto release ;
		vital_add( pl_w, 2 ) ;
	}
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	spd = pl_w->spd.y ;
	if( spd < 0.0f ) spd = -spd ;
	if( spd >= DOT_Y( 1.375f ) ) pl_w->acc.y = -pl_w->acc.y ;
	if( -- pl_w->timer0 == 0 ) goto release ;
	if( catch_renda_ck( pl_w ) ) pl_w->cg_ctr = 1 ;
	if( !hold_renda_ck( em ) ) return ;
release:
	pl_w->routine_2 ++ ;
	pl_w->routine_3 = 0 ;
	pl_w->timer0 = 0 ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_voice_req( pl_w, 43 ) ;
	atck = 37 ;
	if( pl_w->pl_stance != STANCE_AIR ){
		atck = 33 ;
		pl_w->pos.y = pl_w->ground_y ;
	}
	em->dm_hit_w = pl_w ;
	em->catch_type = 1 ;
	em->catch_cnt = 2 ;
	em->pl_dir = pl_w->pl_dir ;
	em->pl_stance = STANCE_AIR ;
	em->atck_no = atck ;
	scr_excep_clr() ;
	pl_w->dir = 24 ;
	pl_w->spd.x = 5.0f ;
	if( pl_w->pl_dir ){
		pl_w->dir = 8 ;
		pl_w->spd.x = -pl_w->spd.x ;
	}
	pl_w->acc.x = 0.0f ;
	pl_w->spd.y = DOT_Y( 5.0f ) ;
	pl_w->acc.y = -0.9375f ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_char_set( pl_w, Char_Catch, 11 ) ;
}

/*--------------------------------------------------------------*/
static void k_catch_end( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->type ){
		if( pl_char_move( pl_w ) < 0 ){
			pl_w->jump_com_cnt = 1 ;
			pl_sjump_ret( pl_w ) ;
		} else {
			if( pl_w->pos.y <= pl_w->ground_y ){
				pl_w->routine_3 ++ ;
				pl_w->pos.y = pl_w->ground_y ;
				pl_w->pl_stance = STANCE_STAND ;
				pl_w->spd.x = 0.0f ;
				pl_w->spd.y = 0.0f ;
				pl_w->acc.x = 0.0f ;
				pl_w->acc.y = 0.0f ;
				pl_land_ef_set( pl_w ) ;
				pl_char_set( pl_w, Char_Catch, 10 ) ;
			}
		}
	} else if( !pl_w->routine_3 ){
		pl_char_move( pl_w ) ;
		if( pl_w->pos.y <= pl_w->ground_y ){
			pl_w->routine_3 ++ ;
			pl_w->pos.y = pl_w->ground_y ;
			pl_w->pl_stance = STANCE_STAND ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_land_ef_set( pl_w ) ;
			pl_char_set( pl_w, Char_Catch, 10 ) ;
		}
	} else if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void catch_none_devital( PLAYER_WORK *pl_w )
{
}

/*==============================================================*/
static void catch_none_chaos( PLAYER_WORK *pl_w )
{
}

static void hold_nml( PLAYER_WORK *pl_w );
static void hold_power( PLAYER_WORK *pl_w );

/****************************************************************/
/*			The throw's hold on the player being thrown			*/
/****************************************************************/
void pl2d_hold( PLAYER_WORK *pl_w )
{
	static void ( *hold_jmp[])( PLAYER_WORK *pl_w ) = {
		hold_nml, hold_nml, hold_nml, hold_nml, hold_power,
	} ;

	hold_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

/*==============================================================*/
static void hold_nml( PLAYER_WORK *pl_w )
{
	catch_pos_set( pl_w->catch_w, pl_w ) ;
}

static void hold_power_keep( PLAYER_WORK *pl_w, PLAYER_WORK *em );
static void hold_power_start( PLAYER_WORK *pl_w, PLAYER_WORK *em );
static void hold_power_float( PLAYER_WORK *pl_w, PLAYER_WORK *em );

/*==============================================================*/
static void hold_power( PLAYER_WORK *pl_w )
{
	static void ( *hold_power_jmp[])( PLAYER_WORK *pl_w, PLAYER_WORK *em ) = {
		hold_power_keep, hold_power_start, hold_power_float,
	} ;

	hold_power_jmp[pl_w->routine_2]( pl_w, pl_w->catch_w ) ;
}

/*==============================================================*/
static void hold_power_keep( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	catch_pos_set( em, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void hold_power_start( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	pl_w->routine_2 ++ ;
	pl_w->spd.x = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->spd.y = DOT_Y( 5.0f ) ;
	pl_w->acc.y = -pl_w->spd.y / 16.0f ;
	pl_char_set( pl_w, Char_Damage, 29 ) ;
}

/*--------------------------------------------------------------*/
static void hold_power_float( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	Float spd ;

	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	spd = pl_w->spd.y ;
	if( spd < 0.0f ) spd = -pl_w->spd.y ;
	if( spd >= DOT_Y( 5.0f ) ) pl_w->acc.y = -( pl_w->acc.y * 2.0f ) ;
	pl_w->cg_ctr = 1 ;
	pl_char_move( pl_w ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "s_pl2d.c" End of File	*/
