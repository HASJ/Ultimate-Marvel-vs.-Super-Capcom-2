/* Akuma (character 1e): command checks, normal attacks, dashes, appearance and win poses, special
   moves and hyper combos, throws, partner moves and the wall kick. */
#include "player.h"
#include "pl_char.h"
#include "pl_color.h"
#include <math.h>
#include "pl1e_def.h"

void pl1e_main( PLAYER_WORK *pl_w );
void pl1e_com_ck( PLAYER_WORK *pl_w );
void pl1e_atck_set( PLAYER_WORK *pl_w );
void pl1e_atck( PLAYER_WORK *pl_w );
void pl1e_dash( PLAYER_WORK *pl_w );
void pl1e_noki( PLAYER_WORK *pl_w );
void pl1e_appear( PLAYER_WORK *pl_w );
void pl1e_win( PLAYER_WORK *pl_w );
void pl1e_sp_atck( PLAYER_WORK *pl_w );
PLAYER_WORK *pl1e_catch_ck( PLAYER_WORK *pl_w );
void pl1e_catch_set( PLAYER_WORK *pl_w );
void pl1e_catch( PLAYER_WORK *pl_w );
void pl1e_hold( PLAYER_WORK *pl_w );
int pl1e_delay_ck( PLAYER_WORK *pl_w );
void pl1e_t_kick( PLAYER_WORK *pl_w );
void pl1e_upper( PLAYER_WORK *pl_w );
void pl1e_sp_unison( PLAYER_WORK *pl_w );
void pl1e_sp_gattai( PLAYER_WORK *pl_w );
void pl1e_sp_assist( PLAYER_WORK *pl_w );
void pl1e_sp_zero( PLAYER_WORK *pl_w );

/* each attack's table: standing and crouching, jumping, super jumping */
static Sint8 lp_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 mp_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 hp_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 fwd_hp_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 lk_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 mk_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 hk_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 fwd_hk_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 j_lp_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 j_mp_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 j_hp_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 j_lk_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 j_mk_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 j_hk_tbl[4] = { -1, -1, -1, -1 } ;
static Sint8 sj_lp_tbl[4] = {  1,  2,  0,  2 } ;
static Sint8 sj_mp_tbl[4] = { -1,  2,  1,  2 } ;
static Sint8 sj_hp_tbl[4] = { -1, -1, -1,  2 } ;
static Sint8 sj_lk_tbl[4] = {  1,  2,  1,  2 } ;
static Sint8 sj_mk_tbl[4] = { -1,  2, -1,  2 } ;
static Sint8 sj_hk_tbl[4] = { -1, -1, -1, -1 } ;

/* commands: time or steps, kind, the special move, then the stick and buttons */
static Uint16 com_hadou[] = { 3, COM_GROUND, pl1e_sp_hadou, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ; /* Gou Hadouken */
static Uint16 com_shouryuu[] = { 3, COM_GROUND, pl1e_sp_shouryuu, 0, KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_PUNCH } ; /* Gou Shouryuuken */
static Uint16 com_tatsumaki[] = { 3, COM_GROUND, pl1e_sp_tatsumaki, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_KICK } ; /* Tatsumaki Zankuukyaku */
static Uint16 com_jtatsumaki[] = { 3, COM_AIR, pl1e_sp_jtatsumaki, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_KICK } ; /* Tatsumaki Zankuukyaku in the air */
static Uint16 com_zankuu[] = { 3, COM_AIR, pl1e_sp_zankuu, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ; /* Zankuu Hadouken */
static Uint16 com_ashura[] = { 3, 0, pl1e_sp_ashura, 0, KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_ATCK } ; /* Ashura Senkuu forward */
static Uint16 com_ashura_b[] = { 3, 0, pl1e_sp_ashura_b, 0, KEY_BACK, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_ATCK } ; /* Ashura Senkuu back */
static Uint16 com_kuujin[] = { 3, COM_AIR, pl1e_sp_kuujin, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ; /* Tenma Kuujinkyaku */
static Uint16 com_gou_hadou[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, pl1e_sp_gou_hadou, 0, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_PUNCH } ; /* Messatsu Gou Hadou */
static Uint16 com_gou_shouryuu[] = { 3, COM_GROUND | COM_HYPER | COM_ALL_SW, pl1e_sp_gou_shouryuu, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ; /* Messatsu Gou Shouryuu */
static Uint16 com_tenma[] = { 3, COM_AIR | COM_HYPER | COM_ALL_SW, pl1e_sp_tenma, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_PUNCH } ; /* Tenma Gou Zankuu */
static Uint16 com_shungoku[] = { 4, COM_HYPER, pl1e_sp_shungoku, 0, KEY_LP, KEY_LP, KEY_FORWARD, KEY_LK, KEY_HP } ; /* Shun Goku Satsu */
static Uint16 com_catch[] = { 5, COM_GROUND, 0, 0, KEY_FORWARD, KEY_DOWN | KEY_FORWARD, KEY_DOWN, KEY_DOWN | KEY_BACK, KEY_BACK, KEY_HK } ; /* Jigoku Guruma */
static Uint16 com_gou_rasen[] = { 3, COM_HYPER | COM_ALL_SW, pl1e_sp_gou_rasen, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_KICK } ; /* Messatsu Gou Rasen */

static void ( *pl1e_tbl[28])( PLAYER_WORK *pl_w ) = {
	pl1e_main,
	pl1e_com_ck,
	pl1e_atck_set,
	pl1e_atck,
	pl1e_dash,
	pl1e_noki,
	pl1e_appear,
	pl1e_win,
	pl1e_sp_atck,
	( void (*)( PLAYER_WORK *pl_w ) )pl1e_catch_ck,	/* returns a value */
	pl1e_catch_set,
	pl1e_catch,
	pl1e_hold,
	( void ( * )( PLAYER_WORK *pl_w ) )pl1e_delay_ck,
	pl1e_t_kick,
	pl1e_upper,
	pl1e_sp_unison,
	pl1e_sp_gattai,
	pl1e_sp_assist,
	pl1e_sp_zero,
} ;

static Uint8 hadou_ck( PLAYER_WORK *pl_w );
static Uint8 shouryuu_ck( PLAYER_WORK *pl_w );
static Uint8 tatsumaki_ck( PLAYER_WORK *pl_w );
static Uint8 catch_com_ck( PLAYER_WORK *pl_w );
static Uint8 jtatsumaki_ck( PLAYER_WORK *pl_w );
static Uint8 zankuu_ck( PLAYER_WORK *pl_w );
static Uint8 ashura_ck( PLAYER_WORK *pl_w );
static Uint8 ashura_b_ck( PLAYER_WORK *pl_w );
static Uint8 kuujin_ck( PLAYER_WORK *pl_w );
static Uint8 gou_hadou_ck( PLAYER_WORK *pl_w );
static Uint8 gou_shouryuu_ck( PLAYER_WORK *pl_w );
static Uint8 tenma_ck( PLAYER_WORK *pl_w );
static Uint8 shungoku_ck( PLAYER_WORK *pl_w );
static int snapback_ck( PLAYER_WORK *pl_w );
static int chouhatsu_ck( PLAYER_WORK *pl_w );
static Uint8 gou_rasen_ck( PLAYER_WORK *pl_w );
static Uint8 followup_ck( PLAYER_WORK *pl_w );

/****************************************************************/
void pl1e_tbl_set( PLAYER_WORK *pl_w )
{
	int i ;
	void ( **tbl )( PLAYER_WORK *pl_w ) = pl_w->pl_tbl ;

	for( i = 0 ; i < 28 ; i++ ) tbl[i] = pl1e_tbl[i] ;
}

/****************************************************************/
/*			Commands											*/
/****************************************************************/
void pl1e_com_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance != STANCE_AIR ) PL1E_LW( pl_w )->zk_air = 0 ;	/* the Zankuu Hadoukens of a stay in the air (zankuu_fall) */
	if( pl_v_combi_ck( pl_w ) ) return ;
	if( pl_assist_ck( pl_w ) ) return ;
	if( pl_change_ck( pl_w ) ) return ;
	if( pl_vcounter_ck( pl_w ) ) return ;
	if( followup_ck( pl_w ) ) return ;
	if( shungoku_ck( pl_w ) ) return ;
	if( ashura_ck( pl_w ) ) return ;
	if( ashura_b_ck( pl_w ) ) return ;
	if( gou_shouryuu_ck( pl_w ) ) return ;
	if( shouryuu_ck( pl_w ) ) return ;
	if( gou_hadou_ck( pl_w ) ) return ;
	if( tenma_ck( pl_w ) ) return ;
	if( catch_com_ck( pl_w ) ) return ;
	if( zankuu_ck( pl_w ) ) return ;
	if( hadou_ck( pl_w ) ) return ;
	if( tatsumaki_ck( pl_w ) ) return ;
	if( jtatsumaki_ck( pl_w ) ) return ;
	if( gou_rasen_ck( pl_w ) ) return ;	/* before the dive kick: in the air 236KK is the hyper, 236K the dive */
	if( kuujin_ck( pl_w ) ) return ;
	if( snapback_ck( pl_w ) ) return ;
	if( chouhatsu_ck( pl_w ) ) return ;
	pl_dash_ck( pl_w ) ;
	pl_sjump_ck( pl_w ) ;
}

/*==============================================================*/
/*			On the ground, only while shot_flag is clear		*/
/*==============================================================*/
static Uint8 hadou_ck( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = ( PL1E_LOCAL_W * )pl_w->tlocal ;

	if( !com_nml_ck( pl_w, com_hadou, &pl_w->com_w ) ) return 0 ;
	if( lw->shot_flag ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_hadou ;
	act_st_set( pl_w, N_SPECIAL ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 shouryuu_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_shouryuu, &pl_w->com_w0 ) ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w0 ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->pl_sp_type = pl1e_sp_shouryuu ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
/*			Gou Shouryuuken's follow-up (the misogi), 22 and a	*/
/*			punch: open from the moment the shouryuuken's last	*/
/*			hit lands (and hit; a guarded one has none) until	*/
/*			he lands; also from the ground Messatsu Gou Rasen's	*/
/*			last hit (on hit) and from a Zankuu Hadouken once	*/
/*			its shot is out, which then turn into it			*/
/*==============================================================*/
#define FU_STEP_TIME	15	/* frames allowed for each step of 22P */

#define FU_FROM_SHOURYUU	1	/* the window's kinds (followup_window_ck) */
#define FU_FROM_GOU_RASEN	2
#define FU_FROM_ZANKUU		3

static void fu_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

static Uint8 followup_window_ck( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_w->routine_1 != PL_NORM || lw->fu_kind ) return 0 ;
	if( pl_w->act_st != N_SPECIAL && !( pl_w->act_st == N_SUPER && pl_w->pl_sp_type == pl1e_sp_gou_rasen ) ) return 0 ;
	if( pl_w->pl_sp_type == pl1e_sp_zankuu ) return lw->shot_live ? FU_FROM_ZANKUU : 0 ;
	if( pl_w->pl_sp_type == pl1e_sp_gou_rasen ){
		/* the ground version's last hit (the air one ends in a wall bounce), from its landing to his fall's end; through
		   the flying screen it sends them into */
		if( lw->rs_air || pl_w->routine_2 < 3 || pl_w->routine_2 > 4 || pl_w->atck_no != pl1e_at_gou_rasen_last ) return 0 ;
		if( !( pl_w->hit_flag & HR_HIT ) || ( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) ) return 0 ;
		return FU_FROM_GOU_RASEN ;
	}
	if( pl_w->pl_sp_type != pl1e_sp_shouryuu || pl_w->routine_2 < 1 || pl_w->routine_2 > 3 ) return 0 ;
	/* the last hit: the count of hits left is 1 while it lands, 0 once the animation's next mark has counted it */
	if( lw->hit_cnt > 1 ) return 0 ;
	if( !( pl_w->hit_flag & HR_HIT ) || ( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) ) return 0 ;
	return FU_FROM_SHOURYUU ;
}

/* 22P out of the Gou Rasen or the Zankuu Hadouken: the move becomes the shouryuuken's follow-up at once (its vanish,
   fu_start). The hyper's slow-down and dark background end, and an opponent in the flying screen leaves it (the camera
   and the walls go back to normal), so the dive finds them on the screen. */
#define FU_VAN_FIRST	554	/* the first of the vertical-line sprites below (data/sprites/char_1e.txt), three a pose */
static const Sint16 fu_van_src[] = {
	257, 258, 193,					/* the Zankuu Hadouken's throw and its end */
	204, 205, 200, 201, 202, 203,	/* the Gou Rasen's last hit (Char_Super 11) */
	252, 253, 254, 255,				/* ... and the spin he falls in after it (Char_Special 5) */
} ;

static void fu_take_over( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Sint32 spr = pl_w->spr_no & SPR_NO_MASK ;
	int i ;

	/* the vanish in vertical lines over the pose he is in (fu_vanish draws them over Char_Special 34's) */
	lw->fu_van = 0 ;
	for( i = 0 ; i < ( int )( sizeof( fu_van_src ) / sizeof( fu_van_src[0] ) ) ; i ++ ){
		if( fu_van_src[i] == spr ) lw->fu_van = FU_VAN_FIRST + 3 * i ;
	}
	pl_w->delay_flag = 0 ;
	pl_w->delay_timer = 0 ;
	pl_w->hyper_bg = 0 ;
	pl_w->hyper_bg_tm = 0 ;
	if( pl_w->target_w ) pl_w->target_w->fly_screen_flag = 0 ;
	pl_w->pl_sp_type = pl1e_sp_shouryuu ;
	if( pl_w->act_st != N_SPECIAL ) act_st_set( pl_w, N_SPECIAL ) ;	/* out of the hyper */
	fu_start( pl_w, lw ) ;
	if( lw->fu_van ) pl_w->spr_no = ( pl_w->spr_no & ~SPR_NO_MASK ) | lw->fu_van ;	/* its first frame, now */
}

/* The reader has its own steps and not com_nml_ck's: com_nml_ck matches the stick's position exactly and takes a step
   that equals the one before it on the next frame, so { down, down } would fire on a held down. Here the first and
   the second down must each be a fresh press (a down held from the shouryuuken's own motion does nothing), with a
   release between them, and then LP or HP pressed (not released) within FU_STEP_TIME frames. Run every frame by
   pl1e_com_ck, which the hit stop does not stop. */
static Uint8 followup_ck( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = PL1E_LW( pl_w ) ;
	Uint16 sw ;
	Uint8 kind, from ;
	int down, cost ;

	if( pl_w->cpu_flag || !( from = followup_window_ck( pl_w, lw ) ) ){
		lw->fu_step = 0 ;
		return 0 ;
	}
	down = ( pl_w->pl_sw_new & KEY_DOWN ) != 0 ;
	switch( lw->fu_step ){
	case 0:
		if( down && !( pl_w->pl_sw_old & KEY_DOWN ) ){
			lw->fu_step = 1 ;
			lw->fu_timer = FU_STEP_TIME ;
		}
		return 0 ;
	case 1:
		if( -- lw->fu_timer <= 0 ){
			lw->fu_step = 0 ;
		} else if( !down ){
			lw->fu_step = 2 ;
			lw->fu_timer = FU_STEP_TIME ;
		}
		return 0 ;
	case 2:
		if( -- lw->fu_timer <= 0 ){
			lw->fu_step = 0 ;
			return 0 ;
		}
		if( !down ) return 0 ;
		lw->fu_step = 3 ;
		lw->fu_timer = FU_STEP_TIME + 1 ;
		/* the punch may come on the same frame */
	default:
		if( -- lw->fu_timer <= 0 ){
			lw->fu_step = 0 ;
			return 0 ;
		}
		sw = pl_w->pl_sw_now & KEY_PUNCH ;
		if( !sw ) return 0 ;
		kind = ( sw & KEY_HP ) ? 2 : 1 ;
		lw->fu_step = 0 ;
		/* no gauge: the input is ignored, nothing is paid and the move goes on */
		cost = from == FU_FROM_ZANKUU ? PL1E_FU_COST_ZANKUU : from == FU_FROM_GOU_RASEN ? PL1E_FU_COST_RASEN
		     : kind == 2 ? PL1E_FU_COST_HP : PL1E_FU_COST_LP ;
		if( !pl_gauge_pay( pl_w, cost ) ) return 0 ;
		lw->fu_kind = kind ;
		lw->fu_hit = from != FU_FROM_ZANKUU ;	/* those windows need an unblocked hit; out of the shot, the dive's own hit counts */
		if( from != FU_FROM_SHOURYUU ) fu_take_over( pl_w, lw ) ;
		return 1 ;
	}
}

/*==============================================================*/
static Uint8 tatsumaki_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_tatsumaki, &pl_w->com_w1 ) ) return 0 ;
	com_sw_set( pl_w, &pl_w->com_w1 ) ;
	pl_w->pl_sp_type = pl1e_sp_tatsumaki ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
/*			Jigoku Guruma, the command throw, when the			*/
/*			opponent is in reach								*/
/*==============================================================*/
static Uint8 catch_com_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( !com_nml_ck( pl_w, com_catch, &pl_w->com_w11 ) ) return 0 ;
	if( !( em = pl_catch_ck( pl_w ) ) ) return 0 ;
	pl_w->catch_no = 0xc4 ;
	pl_catch_set( pl_w, em ) ;
	return 1 ;
}

/*==============================================================*/
/*			In the air: once a jump, unless super jumping		*/
/*==============================================================*/
static Uint8 jtatsumaki_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_jtatsumaki, &pl_w->com_w2 ) ) return 0 ;
	if( !( pl_w->act_st == N_NML_ATCK && pl_w->atck_no == pl1e_at_fwd_hk ) ){
		if( pl_w->spd.y < 0.0f && pl_w->pos.y - pl_w->ground_y < DOT_Y( 48.0f ) ) return 0 ;
	}
	if( !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	com_sw_set( pl_w, &pl_w->com_w2 ) ;
	pl_w->pl_sp_type = pl1e_sp_jtatsumaki ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
/* Akuma's cancels out of his own specials, for sp_ok_common_ck (pl_com.c): 0 no, 1 yes, 2 yes whatever the
   animation's no-attack flag says. The HP Gou Shouryuuken's second hit, on hit or guard, opens every special (1). Once
   the shot of a Gou Hadouken (236P) or a Zankuu Hadouken (j236P) has started, the move cancels into either Ashura
   Senkuu (623 or 421 with LP+HK or LK+HP) when the side has PL1E_SHOT_TP_COST of the gauge (ashura_take pays it; from
   the air it is the air version, ashura_air_init), and once the shot of a first Zankuu Hadouken has started, it cancels into a second one
   (j236LP or j236HP, any pair), free, which ignores the one-a-jump limit; a third is not taken (2 for these: their
   animations forbid attacks). cancel_to names the move whose reader is asking, so no other special cancels them. */
Uint8 pl1e_sp_cancel_ck( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = PL1E_LW( pl_w ) ;

	if( pl_w->pl_sp_type == pl1e_sp_shouryuu ){
		return pl_w->atck_level && pl_w->routine_2 == 1 && ( pl_w->hit_flag & HR_HIT ) && ( lw->hit_cnt == 2 || lw->guard_cnt == 2 ) ;
	}
	if( !lw->shot_live ) return 0 ;
	if( pl_w->pl_sp_type != pl1e_sp_hadou && pl_w->pl_sp_type != pl1e_sp_zankuu ) return 0 ;
	if( lw->cancel_to == pl1e_sp_ashura || lw->cancel_to == pl1e_sp_ashura_b ){
		return *pl_w->gauge_level * 144 + *pl_w->gauge >= PL1E_SHOT_TP_COST ? 2 : 0 ;
	}
	if( pl_w->pl_sp_type == pl1e_sp_zankuu ){
		return ( lw->cancel_to == pl1e_sp_zankuu && lw->zk_cnt == 1 ) ? 2 : 0 ;
	}
	return 0 ;
}

/*==============================================================*/
/*			One a jump (a super jump: any number), and a second	*/
/*			one cancelled from the first (pl1e_sp_cancel_ck)	*/
/*==============================================================*/
static Uint8 zankuu_ck( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = PL1E_LW( pl_w ) ;
	Uint8 ok, second ;

	second = pl_w->act_st == N_SPECIAL && pl_w->pl_sp_type == pl1e_sp_zankuu ;
	lw->cancel_to = pl1e_sp_zankuu ;
	ok = com_nml_ck( pl_w, com_zankuu, &pl_w->com_w3 ) ;
	lw->cancel_to = 0 ;
	if( !ok ) return 0 ;
	if( !second && !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	lw->zk_cnt = second ? 2 : 1 ;
	com_sw_set( pl_w, &pl_w->com_w3 ) ;
	pl_w->pl_sp_type = pl1e_sp_zankuu ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
/*			The teleports: LP+HK or LK+HP (both punches or		*/
/*			both kicks are the hypers' buttons), and				*/
/*			they drop the hyper combos' commands. On the		*/
/*			ground, or in the air only cancelled from a Zankuu	*/
/*			Hadouken; cancelled from a shot (pl1e_sp_cancel_ck)	*/
/*			they cost PL1E_SHOT_TP_COST of the gauge			*/
/*==============================================================*/
static Uint8 ashura_take( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint8 type )
{
	Uint16 sw ;
	Uint8 ok, from_shot, pk ;

	from_shot = pl_w->act_st == N_SPECIAL && ( pl_w->pl_sp_type == pl1e_sp_hadou || pl_w->pl_sp_type == pl1e_sp_zankuu ) ;
	PL1E_LW( pl_w )->cancel_to = type ;
	ok = com_nml_ck( pl_w, com, cw ) ;
	PL1E_LW( pl_w )->cancel_to = 0 ;
	if( !ok ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR && !( from_shot && pl_w->pl_sp_type == pl1e_sp_zankuu ) ) return 0 ;
	if( sw_on_ck( pl_w, KEY_LP | KEY_HK, &sw ) ) pk = 0 ;		/* the faster, longer slide (was PP) */
	else if( sw_on_ck( pl_w, KEY_LK | KEY_HP, &sw ) ) pk = 1 ;	/* the shorter one (was KK) */
	else return 0 ;
	if( from_shot && !pl_gauge_pay( pl_w, PL1E_SHOT_TP_COST ) ) return 0 ;
	com_sw_set( pl_w, cw ) ;
	pl_w->atck_pk = pk ;
	memset( &pl_w->com_w4, 0, 8 ) ;
	memset( &pl_w->com_w9, 0, 8 ) ;
	memset( &pl_w->com_w12, 0, 8 ) ;
	pl_w->pl_sp_type = type ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

static Uint8 ashura_ck( PLAYER_WORK *pl_w )
{
	return ashura_take( pl_w, com_ashura, &pl_w->com_w5, pl1e_sp_ashura ) ;
}

/*==============================================================*/
static Uint8 ashura_b_ck( PLAYER_WORK *pl_w )
{
	return ashura_take( pl_w, com_ashura_b, &pl_w->com_w6, pl1e_sp_ashura_b ) ;
}

/*==============================================================*/
/*			In the air, high enough above the floor				*/
/*==============================================================*/
static Uint8 kuujin_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_kuujin, &pl_w->com_w10 ) ) return 0 ;
	if( !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	if( !( pl_w->act_st == N_NML_ATCK && pl_w->atck_no == pl1e_at_fwd_hk ) ){
		if( pl_w->pos.y - pl_w->ground_y < DOT_Y( 48.0f ) ) return 0 ;
	}
	com_sw_set( pl_w, &pl_w->com_w10 ) ;
	pl_w->pl_sp_type = pl1e_sp_kuujin ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
static Uint8 gou_hadou_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_hadou, &pl_w->com_w4 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_gou_hadou ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 gou_shouryuu_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_shouryuu, &pl_w->com_w9 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_gou_shouryuu ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static Uint8 tenma_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_tenma, &pl_w->com_w7 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( !pl_w->sjump_flag ){
		if( pl_w->jump_com_cnt ) return 0 ;
		pl_w->jump_com_cnt ++ ;
	}
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_tenma ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
/*			A level 3 hyper combo, done by a run of buttons		*/
/*==============================================================*/
static Uint8 shungoku_ck( PLAYER_WORK *pl_w )
{
	if( !com_seq_ck( pl_w, com_shungoku, &pl_w->com_w8 ) ) return 0 ;
	if( *pl_w->gauge_level < 3 ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_shungoku ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/*==============================================================*/
static int snapback_ck( PLAYER_WORK *pl_w )
{
	if( !pl_snapback_ck( pl_w ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->pl_sp_type = pl1e_sp_snapback ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SUPER ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
static int chouhatsu_ck( PLAYER_WORK *pl_w )
{
	if( !pl_chouhatsu_ck( pl_w, 15 ) ) return 0 ;
	pl_w->pl_sp_type = pl1e_sp_chouhatsu ;
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_SPECIAL ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

/*==============================================================*/
static Uint8 gou_rasen_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_rasen, &pl_w->com_w12 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl1e_sp_gou_rasen ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/****************************************************************/
void pl1e_main( PLAYER_WORK *pl_w )
{
}

static void nml_atck( PLAYER_WORK *pl_w );
static void stand_punch( PLAYER_WORK *pl_w );
static void crouch_punch( PLAYER_WORK *pl_w );
static void stand_kick( PLAYER_WORK *pl_w );
static void crouch_kick( PLAYER_WORK *pl_w );
static void jump_atck( PLAYER_WORK *pl_w );
static void jump_punch( PLAYER_WORK *pl_w );
static void jump_kick( PLAYER_WORK *pl_w );
static void jump_atck_ck( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Normal attacks										*/
/****************************************************************/
void pl1e_atck_set( PLAYER_WORK *pl_w )
{
	static void ( *atck_set_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_atck, jump_atck_ck, jump_atck, nml_atck,
	} ;

	atck_set_jmp[pl_w->atck_type]( pl_w ) ;
}

/*==============================================================*/
static void nml_atck( PLAYER_WORK *pl_w )
{
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_brake_set( pl_w ) ;
	if( pl_w->atck_pk == 1 ){
		if( pl_w->pl_stance == STANCE_CROUCH ) crouch_kick( pl_w ) ;
		else stand_kick( pl_w ) ;
	} else {
		if( pl_w->pl_stance == STANCE_CROUCH ) crouch_punch( pl_w ) ;
		else stand_punch( pl_w ) ;
	}
}

/*==============================================================*/
/*			The heavy punch with the stick forward is a step	*/
/*			and a punch (routine_2 set)							*/
/*==============================================================*/
static void stand_punch( PLAYER_WORK *pl_w )
{
	pl_w->char_no.b.grp = 7 ;
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 0 ;
		pl_w->atck_no = ATCK_STAND_LP ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		pl_w->chain_tbl = lp_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.no = 1 ;
		pl_w->atck_no = ATCK_STAND_MP ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		pl_w->chain_tbl = mp_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 2 ;
		pl_w->atck_no = ATCK_STAND_HP ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		pl_w->routine_2 = 0 ;
		pl_w->chain_tbl = hp_tbl ;
		if( pl_w->atck_lever & KEY_FORWARD ){
			pl_w->routine_2 = 1 ;
			pl_w->char_no.b.grp = 20 ;
			pl_w->char_no.b.no = 0 ;
			pl_w->atck_no = pl1e_at_fwd_hp_1 ;
			pl_w->chain_tbl = fwd_hp_tbl ;
		}
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, pl_w->char_no.b.grp, pl_w->char_no.b.no ) ;
}

/*==============================================================*/
static void crouch_punch( PLAYER_WORK *pl_w )
{
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 0 ;
		pl_w->atck_no = ATCK_CROUCH_LP ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		pl_w->chain_tbl = lp_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.no = 1 ;
		pl_w->atck_no = ATCK_CROUCH_MP ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		pl_w->chain_tbl = mp_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 2 ;
		pl_w->atck_no = ATCK_CROUCH_HP ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		pl_w->chain_tbl = hp_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Crouch_P, pl_w->char_no.b.no ) ;
}

/*==============================================================*/
/*			The heavy kick with the stick forward is a			*/
/*			jumping kick (routine_2 set)						*/
/*==============================================================*/
static void stand_kick( PLAYER_WORK *pl_w )
{
	pl_w->char_no.b.grp = 8 ;
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 0 ;
		pl_w->atck_no = ATCK_STAND_LK ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		pl_w->chain_tbl = lk_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.no = 1 ;
		pl_w->atck_no = ATCK_STAND_MK ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		pl_w->chain_tbl = mk_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 2 ;
		pl_w->atck_no = ATCK_STAND_HK ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		pl_w->routine_2 = 0 ;
		pl_w->chain_tbl = hk_tbl ;
		if( pl_w->atck_lever & KEY_FORWARD ){
			pl_w->routine_2 = 1 ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_w->char_no.b.grp = 20 ;
			pl_w->char_no.b.no = 1 ;
			pl_w->atck_no = pl1e_at_fwd_hk ;
			pl_w->chain_tbl = fwd_hk_tbl ;
		}
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, pl_w->char_no.b.grp, pl_w->char_no.b.no ) ;
}

/*==============================================================*/
static void crouch_kick( PLAYER_WORK *pl_w )
{
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 0 ;
		pl_w->atck_no = ATCK_CROUCH_LK ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		pl_w->chain_tbl = lk_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.no = 1 ;
		pl_w->atck_no = ATCK_CROUCH_MK ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		pl_w->chain_tbl = mk_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 2 ;
		pl_w->atck_no = ATCK_CROUCH_HK ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		pl_w->chain_tbl = hk_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Crouch_K, pl_w->char_no.b.no ) ;
}

/*==============================================================*/
static void jump_atck( PLAYER_WORK *pl_w )
{
	if( pl_w->atck_pk == 1 ) jump_kick( pl_w ) ;
	else jump_punch( pl_w ) ;
}

/*==============================================================*/
static void jump_punch( PLAYER_WORK *pl_w )
{
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 0 ;
		pl_w->atck_no = ATCK_JUMP_LP ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_lp_tbl ;
		else pl_w->chain_tbl = sj_lp_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.no = 1 ;
		pl_w->atck_no = ATCK_JUMP_MP ;
		pl_se_req( pl_w, SE_SWING_M ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_mp_tbl ;
		else pl_w->chain_tbl = sj_mp_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 2 ;
		pl_w->atck_no = ATCK_JUMP_HP ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_hp_tbl ;
		else pl_w->chain_tbl = sj_hp_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Jump_P, pl_w->char_no.b.no ) ;
	if( pl_w->jump_atk_cnt & JATK_P_MASK ) pl_w->jump_atk_cnt -= 0x01 ;
}

/*==============================================================*/
static void jump_kick( PLAYER_WORK *pl_w )
{
	pl_w->char_no.b.grp = 12 ;
	switch( pl_w->nml_no ){
	case 0:
		pl_w->char_no.b.no = 3 ;
		pl_w->atck_no = pl1e_at_jump_lk ;
		pl_w->char_no.b.grp = 20 ;
		pl_se_req( pl_w, SE_SWING_L ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_lk_tbl ;
		else pl_w->chain_tbl = sj_lk_tbl ;
		pl_w->nml_level = 0 ;
		break ;
	case 1:
		pl_w->char_no.b.grp = 20 ;
		pl_w->char_no.b.no = 4 ;
		pl_w->atck_no = pl1e_at_jump_mk ;
		if( pl_w->atck_lever & KEY_UP ){
			pl_w->char_no.b.grp = 12 ;
			pl_w->char_no.b.no = 1 ;
			pl_w->atck_no = ATCK_JUMP_MK ;
		}
		pl_se_req( pl_w, SE_SWING_M ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_mk_tbl ;
		else pl_w->chain_tbl = sj_mk_tbl ;
		pl_w->nml_level = 1 ;
		break ;
	case 2:
		pl_w->char_no.b.no = 5 ;
		pl_w->atck_no = pl1e_at_jump_hk ;
		if( pl_w->atck_lever & KEY_UP ){
			pl_w->char_no.b.no = 2 ;
			pl_w->atck_no = ATCK_JUMP_HK ;
		} else pl_w->char_no.b.grp = 20 ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		if( !pl_w->sjump_flag ) pl_w->chain_tbl = j_hk_tbl ;
		else pl_w->chain_tbl = sj_hk_tbl ;
		pl_w->nml_level = 2 ;
		break ;
	}
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, pl_w->char_no.b.grp, pl_w->char_no.b.no ) ;
	if( pl_w->jump_atk_cnt & JATK_K_MASK ) pl_w->jump_atk_cnt -= 0x10 ;
}

/*==============================================================*/
/*			In the air, only while that button's jump			*/
/*			attacks are left									*/
/*==============================================================*/
static void jump_atck_ck( PLAYER_WORK *pl_w )
{
	if( ( pl_w->atck_pk == 0 && ( pl_w->jump_atk_cnt & JATK_P_MASK ) )
	 || ( pl_w->atck_pk != 0 && ( pl_w->jump_atk_cnt & JATK_K_MASK ) ) ) jump_atck( pl_w ) ;
}

static void nml_move_dash( PLAYER_WORK *pl_w );
static void nml_move( PLAYER_WORK *pl_w );
static void stand_punch_move( PLAYER_WORK *pl_w );
static void crouch_punch_move( PLAYER_WORK *pl_w );
static void stand_kick_move( PLAYER_WORK *pl_w );
static void crouch_kick_move( PLAYER_WORK *pl_w );
static void sjump_move( PLAYER_WORK *pl_w );
static void jump_move( PLAYER_WORK *pl_w );
static void jump_punch_move( PLAYER_WORK *pl_w );
static void jump_kick_move( PLAYER_WORK *pl_w );

/****************************************************************/
void pl1e_atck( PLAYER_WORK *pl_w )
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
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_brake_stop( pl_w ) ;
	if( pl_w->atck_pk == 1 ){
		if( pl_w->pl_stance == STANCE_CROUCH ) crouch_kick_move( pl_w ) ;
		else stand_kick_move( pl_w ) ;
	} else {
		if( pl_w->pl_stance == STANCE_CROUCH ) crouch_punch_move( pl_w ) ;
		else stand_punch_move( pl_w ) ;
	}
}

/*==============================================================*/
/*			The stepping punch hits again on the animation's	*/
/*			mark, and moves on another							*/
/*==============================================================*/
static void stand_punch_move( PLAYER_WORK *pl_w )
{
	switch( pl_w->nml_no ){
	case 0:
	case 1:
		if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
		break ;
	case 2:
		if( pl_char_move( pl_w ) < 0 ){
			pl_stand_ret( pl_w ) ;
			break ;
		}
		if( pl_w->routine_2 ){
			if( pl_w->hit_flag ) pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
			if( pl_w->cg_type ){
				pl_w->cg_type = 0 ;
				pl_w->atck_no = pl1e_at_fwd_hp_2 ;
				HIT_RESET( pl_w ) ;
			}
			if( pl_w->cg_prm ) pl_w->pos.x += pl_w->pl_dir ? DOT_X( 2.0f ) : -DOT_X( 2.0f ) ;
		}
		break ;
	}
}

/*==============================================================*/
static void crouch_punch_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void fwd_hk_vacuum( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	Float tx, dx ;

	if( !( pl_w->hit_flag & HR_HIT ) || !pl_w->em_w ) return ;
	em = pl_w->em_w ;
	if( em->pl_stance != STANCE_DOWN && em->dm_no != 24 ) return ;
	tx = pl_w->pos.x + ( pl_w->pl_dir ? DOT_X( 32.0f ) : -DOT_X( 32.0f ) ) ;
	dx = tx - em->pos.x ;
	if( !em->routine_2 ){
		em->routine_2 = 1 ;
		pl_dir_set( em ) ;
		em->spd.y = DOT_Y( 8.0f ) ;
		em->acc.y = -DOT_Y( 0.75f ) ;
	}
	em->acc.x = 0.0f ;
	if( dx > DOT_X( 24.0f ) ){
		em->pos.x += DOT_X( 24.0f ) ;
		em->spd.x = DOT_X( 4.0f ) ;
	} else if( dx < -DOT_X( 24.0f ) ){
		em->pos.x -= DOT_X( 24.0f ) ;
		em->spd.x = -DOT_X( 4.0f ) ;
	} else {
		em->pos.x = tx ;
		em->spd.x = 0.0f ;
	}
}

/*==============================================================*/
static void stand_kick_move( PLAYER_WORK *pl_w )
{
	switch( pl_w->nml_no ){
	case 0:
		if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
		break ;
	case 1:
		if( pl_char_move( pl_w ) < 0 ){
			pl_stand_ret( pl_w ) ;
			return ;
		}
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			pl_w->atck_no = pl1e_at_stand_mk_2 ;
			pl_w->hit_flag = pl_w->atck_attr = 0 ;
			pl_w->unk_1c4 = 0 ;
			vs_sys_w->atck_cnt[pl_w->pl_no] ++ ;
		}
		break ;
	case 2:
		if( !pl_w->routine_2 ){
			if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
			break ;
		}
		switch( pl_w->routine_3 ){
		case 0:
			pl_char_move( pl_w ) ;
			if( !pl_w->cg_type ) pl_char_move( pl_w ) ;
			if( pl_w->cg_type ){
				pl_w->routine_3 ++ ;
				pl_air_set( pl_w ) ;	/* a fresh jump's allowances, so a stale jump_com_cnt can't block the air cancels */
				pl_w->spd.x = pl_w->pl_dir ? DOT_X( 4.0f ) : -DOT_X( 4.0f ) ;
				pl_w->acc.x = 0.0f ;
				pl_w->spd.y = DOT_Y( 3.0f ) ;
				pl_w->acc.y = -0.7533482f ;
			}
			break ;
		case 1:
			pl_char_move( pl_w ) ;
			if( pl_w->hit_flag ){
				pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
				fwd_hk_vacuum( pl_w ) ;
			}
			if( pl_land_y_ck( pl_w, pl_w->pos.y ) ){
				pl_w->routine_3 ++ ;
				pl_w->pos.y = pl_w->ground_y ;
				pl_w->pl_stance = STANCE_STAND ;
				pl_w->spd.x = 0.0f ;
				pl_w->spd.y = 0.0f ;
				pl_w->acc.x = 0.0f ;
				pl_w->acc.y = 0.0f ;
				pl_land_ef_set( pl_w ) ;
				pl_char_set( pl_w, Char_Extra, 10 ) ;
			}
			break ;
		case 2:
			fwd_hk_vacuum( pl_w ) ;
			if( pl_char_move( pl_w ) < 0 ){
				pl_w->target_w->nml_catch_ng_timer = 5 ;
				pl_stand_ret( pl_w ) ;
			}
			break ;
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
	pl_jump_move( pl_w ) ;
	pl_sjump_top_ck( pl_w ) ;
	if( pl_w->atck_pk == 1 ) jump_kick_move( pl_w ) ;
	else jump_punch_move( pl_w ) ;
	if( pl_land_ck( pl_w ) ) pl_land_set( pl_w ) ;
}

/*==============================================================*/
static void jump_punch_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
}

/*==============================================================*/
static void jump_kick_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
}

/****************************************************************/
/*			The launcher										*/
/****************************************************************/
void pl1e_upper( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ){
		pl_brake_set( pl_w ) ;
		pl_w->routine_2 ++ ;
		pl_w->atck_no = pl1e_at_upper ;
		pl_w->pl_stance = STANCE_CROUCH ;
		pl_char_set( pl_w, Char_Extra, 12 ) ;
		HIT_RESET( pl_w ) ;
		pl_se_req( pl_w, SE_SWING_H ) ;
		pl_gauge_add( pl_w, 5 ) ;
	}
	if( pl_w->atck_type == 3 ) pl_smoke_set( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_brake_stop( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void dash_start( PLAYER_WORK *pl_w );
static void dash_move( PLAYER_WORK *pl_w );
static void dash_end( PLAYER_WORK *pl_w );

/****************************************************************/
/*			The dash: a hop forward								*/
/****************************************************************/
void pl1e_dash( PLAYER_WORK *pl_w )
{
	static void ( *dash_jmp[])( PLAYER_WORK *pl_w ) = {
		dash_start, dash_move, dash_end,
	} ;

	dash_jmp[pl_w->routine_2]( pl_w ) ;
	pl_smoke_set( pl_w ) ;
}

/*==============================================================*/
static void dash_start( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	if( !pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_w->spd.x = pl_w->pl_dir ? 20.0f : -20.0f ;
		pl_w->acc.x = pl_w->pl_dir ? -DOT_X( 0.375f ) : DOT_X( 0.375f ) ;
	}
}

/*==============================================================*/
/*			Until the speed turns round, then down on the		*/
/*			floor												*/
/*==============================================================*/
static void dash_move( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->acc.x * pl_w->spd.x > 0.0f ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_char_set( pl_w, Char_Dash, 2 ) ;
		return ;
	}
	pl_char_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void dash_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void noki_init( PLAYER_WORK *pl_w );
static void noki_start( PLAYER_WORK *pl_w );
static void noki_move( PLAYER_WORK *pl_w );
static void noki_stop( PLAYER_WORK *pl_w );

/****************************************************************/
/*			The back dash										*/
/****************************************************************/
void pl1e_noki( PLAYER_WORK *pl_w )
{
	static void ( *noki_jmp[])( PLAYER_WORK *pl_w ) = {
		noki_init, noki_start, noki_move, noki_stop,
	} ;

	noki_jmp[pl_w->routine_2]( pl_w ) ;
	pl_smoke_set( pl_w ) ;
}

/*==============================================================*/
static void noki_init( PLAYER_WORK *pl_w )
{
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->routine_2 ++ ;
	pl_w->spd.x = pl_w->pl_dir ? -20.0f : 20.0f ;
	pl_w->acc.x = pl_w->pl_dir ? DOT_X( 0.375f ) : -DOT_X( 0.375f ) ;
	pl_char_set( pl_w, Char_Dash, 1 ) ;
}

/*--------------------------------------------------------------*/
static void noki_start( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->routine_2 ++ ;
		noki_move( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void noki_move( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->acc.x * pl_w->spd.x > 0.0f ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Dash, 3 ) ;
		return ;
	}
	pl_char_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void noki_stop( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void appear_init( PLAYER_WORK *pl_w );
static void appear_move( PLAYER_WORK *pl_w );
static void win_init( PLAYER_WORK *pl_w );
static void win_move( PLAYER_WORK *pl_w );

/****************************************************************/
void pl1e_appear( PLAYER_WORK *pl_w )
{
	static void ( *appear_jmp[])( PLAYER_WORK *pl_w ) = {
		appear_init,
		appear_move,
	} ;

	appear_jmp[ pl_w->routine_2 ]( pl_w ) ;
}

/*==============================================================*/
static void appear_init( PLAYER_WORK *pl_w )
{
	pl_w -> routine_2 ++ ;
	pl_w -> disp_flag = 1 ;
	pl_char_set( pl_w, Char_Appear, 0 ) ;
}

/*==============================================================*/
/*			An effect on the animation's mark					*/
/*==============================================================*/
static void appear_move( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w -> routine_1 ++ ;
	}
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pls1e_03_set( pl_w, 0 ) ;
	}
}

/* the win poses for a KO, picked at random, and the pose for each other end of a round */
static Sint8 win_ko_tbl[4] = { 0, 1, 2, 1 } ;
static Sint8 win_tbl[5] = { 4, 4, 3, 4, 4 } ;

/****************************************************************/
void pl1e_win( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ) win_init( pl_w ) ;
	else win_move( pl_w ) ;
}

/*==============================================================*/
/*			The pose picked for a KO is kept in timer0			*/
/*==============================================================*/
static void win_init( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	pl_w->routine_2 ++ ;
	no = win_tbl[pl_w->type] ;
	if( !pl_w->type ){
		pl_w->timer0 = Rnd() & 3 ;
		no = win_ko_tbl[pl_w->timer0] ;
	}
	pl_char_set( pl_w, Char_Win, no ) ;
}

/*==============================================================*/
/*			Two of the KO poses have an effect on the			*/
/*			animation's mark									*/
/*==============================================================*/
static void win_move( PLAYER_WORK *pl_w )
{
	int pose ;

	if( pl_win_end_ck( pl_w ) ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	pl_char_move( pl_w ) ;
	if( pl_w->type ) return ;
	pose = pl_w->timer0 ;
	if( ( pose == 1 || pose == 3 ) && pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pls1e_03_set( pl_w, 1 ) ;
	}
}

static void sp_hadou( PLAYER_WORK *pl_w );
static void sp_shouryuu( PLAYER_WORK *pl_w );
static void sp_tatsumaki( PLAYER_WORK *pl_w );
static void sp_jtatsumaki( PLAYER_WORK *pl_w );
static void sp_zankuu( PLAYER_WORK *pl_w );
static void sp_tenma( PLAYER_WORK *pl_w );
static void sp_ashura( PLAYER_WORK *pl_w );
static void sp_ashura_b( PLAYER_WORK *pl_w );
static void sp_shungoku( PLAYER_WORK *pl_w );
static void sp_gou_shouryuu( PLAYER_WORK *pl_w );
static void sp_gou_hadou( PLAYER_WORK *pl_w );
static void sp_kuujin( PLAYER_WORK *pl_w );
static void sp_chouhatsu( PLAYER_WORK *pl_w );
static void sp_snapback( PLAYER_WORK *pl_w );
static void sp_gou_rasen( PLAYER_WORK *pl_w );

/****************************************************************/
void	pl1e_sp_atck( PLAYER_WORK *pl_w )
{
	static void (*pl_sp_tbl[])( PLAYER_WORK *pl_w ) ={
		sp_hadou,					/* 00 Gou Hadouken */
		sp_shouryuu,					/* 01 Gou Shouryuuken */
		sp_tatsumaki,					/* 02 Tatsumaki Zankuukyaku */
		sp_jtatsumaki,					/* 03 Tatsumaki Zankuukyaku in the air */
		sp_zankuu,					/* 04 Zankuu Hadouken */
		sp_tenma,					/* 05 Tenma Gou Zankuu (air hyper) */
		sp_ashura,					/* 06 Ashura Senkuu forward */
		sp_ashura_b,					/* 07 Ashura Senkuu back */
		sp_shungoku,					/* 08 Shun Goku Satsu (hyper) */
		sp_hadou,					/* 09 */
		sp_hadou,					/* 0a */
		sp_gou_shouryuu,					/* 0b Messatsu Gou Shouryuu (hyper) */
		sp_hadou,					/* 0c */
		sp_gou_hadou,					/* 0d Messatsu Gou Hadou (hyper) */
		sp_kuujin,					/* 0e Tenma Kuujinkyaku */
		sp_chouhatsu,					/* 0f taunt */
		sp_snapback,					/* 10 Snap Back */
		sp_gou_rasen,					/* 11 Messatsu Gou Rasen (hyper) */
	} ;

	pl_sp_tbl[ pl_w->pl_sp_type ]( pl_w ) ;
}

/*==============================================================*/
/*			A hit set by the animation, numbered in cg_flag1	*/
/*==============================================================*/
static void cg_hit( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_flag1 ){
		pl_w->atck_no = pl_w->cg_flag1 ;
		HIT_RESET( pl_w ) ;
		pl_w->cg_flag1 = 0 ;
	}
}

static void hadou_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void hadou_move( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

/*==============================================================*/
/*			A shot along the ground								*/
/*==============================================================*/
static void sp_hadou( PLAYER_WORK *pl_w )
{
	static void ( *hadou_jmp[])( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw ) = {
		hadou_init, hadou_move,
	} ;

	hadou_jmp[pl_w->routine_2]( pl_w, ( PL1E_LOCAL_W * )pl_w->tlocal ) ;
}

/*==============================================================*/
static void hadou_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_gauge_add( pl_w, 5 ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->atck_no = pl_w->atck_level + 48 ;
	HIT_RESET( pl_w ) ;
	lw->shot_live = 0 ;
	pl_char_set( pl_w, Char_Special, pl_w->atck_level ) ;
}

/*--------------------------------------------------------------*/
static void hadou_move( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		shl1e_00_set( pl_w, 0 ) ;
	}
}

/*==============================================================*/
/*			Heavier once past the top of the jump				*/
/*==============================================================*/
static void shouryuu_gravity( PLAYER_WORK *pl_w )
{
	Float old, now ;

	old = pl_w->spd.y ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	now = pl_w->spd.y ;
	if( old > 0.0f && now < 0.0f ) pl_w->acc.y = -DOT_Y( 0.75f ) ;
}

/*==============================================================*/
/*			A hit on the animation's mark, while the hits		*/
/*			left (hit_cnt, guard_cnt) last						*/
/*==============================================================*/
static void shouryuu_hit( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Sint8 no ;

	if( lw->hit_cnt > 0 && lw->guard_cnt > 0 && pl_w->cg_prm ){
		no = pl_w->cg_prm ;
		pl_w->cg_prm = 0 ;
		if( pl_w->hit_flag ){
			if( pl_w->hit_flag & HR_GUARD ){
				if( -- lw->guard_cnt <= 0 ) return ;
			} else {
				if( -- lw->hit_cnt <= 0 ) return ;
			}
		}
		pl_w->atck_no = no ;
		HIT_RESET( pl_w ) ;
	}
}

static void shouryuu_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void shouryuu_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void shouryuu_jump( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void shouryuu_fall( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void shouryuu_land( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_vanish( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_gone( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_cock( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_dive( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_fall( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_land( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void fu_getup( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

/* hits for each strength, counted apart by the side of hit_flag (hit_cnt, guard_cnt) */
static Uint8 shouryuu_hits[4] = { 1, 1, 3, 3 } ;

/*==============================================================*/
/*			A rising uppercut									*/
/*==============================================================*/
static void sp_shouryuu( PLAYER_WORK *pl_w )
{
	static void ( *shouryuu_jmp[])( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw ) = {
		shouryuu_init, shouryuu_start, shouryuu_jump, shouryuu_fall, shouryuu_land,
		fu_cock, fu_dive, fu_fall, fu_land, fu_getup,	/* 5 to 9: the follow-up (22P), from the cock to the get-up */
		fu_vanish, fu_gone,							/* 10 and 11: the follow-up's vanish and the time he is gone, before the cock */
	} ;

	shouryuu_jmp[pl_w->routine_2]( pl_w, ( PL1E_LOCAL_W * )pl_w->tlocal ) ;
}

/*==============================================================*/
static void shouryuu_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Float spd_x ;

	pl_dir_set( pl_w ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->routine_2 ++ ;
	pl_w->sjump_flag = 0 ;
	pl_w->pl_stance = STANCE_STAND ;
	lw->fu_kind = lw->fu_step = 0 ;
	lw->fu_hit = 0 ;
	lw->fu_van = 0 ;
	pl_gauge_add( pl_w, 10 ) ;
	if( !pl_w->atck_level ){
		spd_x = DOT_X( 8.0f ) ;
		pl_w->spd.y = DOT_Y( 8.0f ) ;
	} else {
		spd_x = 20.0f ;
		pl_w->spd.y = DOT_Y( 16.0f ) ;
	}
	if( !pl_w->pl_dir ) spd_x = -spd_x ;
	pl_w->spd.x = spd_x ;
	pl_w->acc.x = pl_w->pl_dir ? -DOT_X( 0.5f ) : DOT_X( 0.5f ) ;
	pl_w->acc.y = -DOT_Y( 0.5f ) ;
	pl_w->atck_no = pl_w->atck_level + 51 ;
	HIT_RESET( pl_w ) ;
	lw->hit_cnt = shouryuu_hits[pl_w->atck_level * 2] ;
	lw->guard_cnt = shouryuu_hits[pl_w->atck_level * 2 + 1] ;
	pl_char_set( pl_w, Char_Special, pl_w->atck_level + 2 ) ;
}

/*--------------------------------------------------------------*/
static void shouryuu_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( lw->fu_kind ){	/* 22P was taken before he left the ground's animation: at once too */
		fu_start( pl_w, lw ) ;
		return ;
	}
	pl_char_move( pl_w ) ;
	shouryuu_hit( pl_w, lw ) ;
	if( pl_w->atck_level && ( pl_w->hit_flag & HR_HIT ) && ( lw->hit_cnt == 2 || lw->guard_cnt == 2 ) ){
		pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
	}
	if( !pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_air_set( pl_w ) ;
		pl_sp_ef_set( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void shouryuu_jump( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Float now, old ;

	if( lw->fu_kind ){	/* 22P was taken (the last hit is out, followup_window_ck): he vanishes at once */
		fu_start( pl_w, lw ) ;
		return ;
	}
	shouryuu_gravity( pl_w ) ;
	old = pl_w->spd.x ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	now = pl_w->spd.x ;
	if( now * old < 0.0f ) pl_w->routine_2 ++ ;
	pl_char_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shouryuu_fall( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( lw->fu_kind && pl_w->pos.y > pl_w->ground_y ){	/* taken while falling */
		fu_start( pl_w, lw ) ;
		return ;
	}
	shouryuu_gravity( pl_w ) ;
	if( pl_w->pos.y > pl_w->ground_y ){
		if( pl_w->cg_type == 0 ) pl_char_move( pl_w ) ;
		return ;
	}
	pl_w->routine_2 ++ ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_land_ef_set( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shouryuu_land( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
/*			The follow-up (22P): the launch cut, the vanish,		*/
/*			the reappear above the opponent, the turn over, a	*/
/*			short drop, the fist down that slams them to the	*/
/*			floor, the kneel and the rise						*/
/*==============================================================*/
#define FU_DIVE_SPD		DOT_Y( 15.0f )	/* what the drop closes of the place to the opponent, a frame: the strike is 3 frames after the wind-up */
#define FU_DIVE_MAX		24		/* frames the drop steers before it falls straight */
#define FU_FALL_MIN		DOT_Y( 16.0f )	/* the slowest he falls after the hit, a frame */
#define FU_FREE_FALL	100000.0f	/* the height kept to the opponent when there is no hit: the fall is FU_FALL_MIN alone */
#define FU_RIDE_Y		DOT_Y( 40.0f )	/* the height over their feet his fist sinks to on the way down: more of them stays on the screen */
#define FU_RIDE_SINK	DOT_Y( 5.0f )	/* ... by this much a frame */
#define FU_REACH_X		DOT_X( 6.0f )	/* how far short of the opponent's middle he aims: his fist is at his origin, so he comes down on top */
#define FU_STRIKE_TICKS	19		/* from the vanish to the strike: the vanish 4, gone 4, the wind-up 8 and the drop 3 */
#define FU_CUT_BELOW	DOT_Y( 245.0f )	/* 22P cuts the launch short: at the strike the opponent is this far under the stage's top, or lower */
#define FU_CUT_FLOOR	DOT_Y( 100.0f )	/* ... but the cut never aims them lower than this above the floor */
#define FU_LAUNCH_GRAVITY	1.4732143f	/* the gravity dm_buttobi_init sets (pl_dm.c), for a reaction that has not begun */

/* the fire where his fist meets the floor (at his origin): the hand-drawn burst (pls1e_05.c, a picture
   only: no box, no hit, nothing a state reads), the same for 22LP and 22HP, and a quake, stronger for 22HP. It shows
   only when the move had an unblocked hit on the opponent (fu_hit), which 22P itself needs from the shouryuuken. */
static void fu_fire( PL1E_LOCAL_W *lw, PLAYER_WORK *pl_w )
{
	if( !lw->fu_hit ) return ;
	pls1e_05_set( pl_w ) ;
	scr_work.quake_level = lw->fu_kind == 2 ? 2 : 1 ;
	scr_work.quake_flag = 1 ;
}

/* the teleport: Strider's Vajra vanish and reappear, in vertical lines. As soon as 22P is taken and the last hit is
   out he stops where he is (rising, at the top or falling), the launch is cut (fu_cut_launch) and the vanish
   plays (Char_Special 34: sprites 541 to 543, the sprite with every fifth pixel column taken out, then three in five, then
   four in five, over 4 ticks as Vajra's), and he is gone (Char_Special 35: no sprite, no shadow, no hurt box, so
   nothing hits him) for FU_GONE_TICKS; then he stands by the opponent, on the side he came from, FU_APPEAR_X dots
   short of them and FU_APPEAR_Y dots above their feet, right over them, and the wind-up plays from the reappear
   (Char_Special 29: sprites 544 and 545, the lines filling in, then the coil, turn and pitch). While he winds up he
   keeps that place to the opponent, who is still flying from the shoryuuken, wherever they go (fu_follow); the dive that
   follows is only the last short drop onto them (and, after a miss, the fall). The walls and the stage's top clamp him
   as the Homing Warp's reappear is (s_pl05.c). */
#define FU_GONE_TICKS	4		/* the frames he is gone: the vanish and the wind-up around it are 4 and 8 */
#define FU_APPEAR_X		DOT_X( 8.0f )	/* the reappear's distance from the opponent, across: FU_REACH_X plus 2 */
#define FU_APPEAR_Y		DOT_Y( 110.0f )	/* ... and above their feet: the coil, turn and pitch play right over them */
#define FU_HEAD_Y		DOT_Y( 100.0f )	/* a standing head's top above the feet: lower than this his fist is not over them (fu_over) */
#define FU_TOP_BELOW	DOT_Y( 120.0f )	/* how far under the stage's top he is kept: the coil and the dive still fit under it */
#define FU_WALL			285.0f		/* how far from the camera's eye the screen's walls are (pl_wall_ck) */

/* put him by the opponent, FU_APPEAR_X short of them on his side and FU_APPEAR_Y above their feet, inside the screen's
   walls and the stage; never across them, and never below the floor */
static void fu_follow( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float fwd = pl_w->pl_dir ? 1.0f : -1.0f ;
	Float x = em->pos.x - fwd * FU_APPEAR_X ;
	Float y = em->pos.y + FU_APPEAR_Y ;
	Float lo = scr_work.eye[0].x - FU_WALL ;
	Float hi = scr_work.eye[0].x + FU_WALL ;
	Float top = scr_work.stage_top - FU_TOP_BELOW ;

	if( lo < scr_work.stage_left + 35.0f ) lo = scr_work.stage_left + 35.0f ;
	if( hi > scr_work.stage_right - 35.0f ) hi = scr_work.stage_right - 35.0f ;
	if( x < lo ) x = lo ;
	if( x > hi ) x = hi ;
	if( fwd * ( em->pos.x - x ) < FU_REACH_X ) x = em->pos.x - fwd * FU_REACH_X ;
	if( y > top ) y = top ;
	if( y < pl_w->ground_y ) y = pl_w->ground_y ;
	pl_w->pos.x = x ;
	pl_w->pos.y = y ;
}

/*--------------------------------------------------------------*/
/* The dive always comes down onto them: when the stage's top kept his fist under the opponent's head (a high shouryuuken
   throws them past the screen's top), he is put FU_APPEAR_Y over them now, above the screen as they are */
static void fu_over( PLAYER_WORK *pl_w )
{
	Float over = pl_w->pos.y - pl_w->target_w->pos.y ;

	if( over < FU_HEAD_Y ) pl_w->pos.y = pl_w->target_w->pos.y + FU_APPEAR_Y ;
}

/*--------------------------------------------------------------*/
/* A rule of the move: 22P cuts the launch short. When he starts to vanish, the opponent's upward speed is capped so that
   at the strike, FU_STRIKE_TICKS later, their feet are no higher than FU_CUT_BELOW under the stage's top: the strike is
   on the screen. A late 22P finds them already high and the cap is below 0: they are sent down. The cap is taken from
   their height and their own gravity; on the frame after the hit stop their reaction has not begun yet (routine_2 0),
   and its start copies back_spd_y into spd.y and sets its own gravity, so both speeds are capped then. */
static void fu_cut_launch( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float top = scr_work.stage_top - FU_CUT_BELOW ;
	Float g, cap ;
	int begun ;

	if( em->routine_1 != PL_DAMAGE ) return ;
	begun = em->routine_2 != 0 ;
	g = begun && em->acc.y < 0.0f ? -em->acc.y : FU_LAUNCH_GRAVITY ;
	if( top < em->ground_y + FU_CUT_FLOOR ) top = em->ground_y + FU_CUT_FLOOR ;
	cap = ( top - em->pos.y ) / FU_STRIKE_TICKS + g * ( FU_STRIKE_TICKS - 1 ) * 0.5f ;
	if( em->spd.y > cap ) em->spd.y = cap ;
	if( !begun && em->back_spd_y > cap ) em->back_spd_y = cap ;
}

/* the vanish: he stops where he is, the launch is cut (fu_cut_launch) and the animation (Char_Special 34) is 4 ticks */
static void fu_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_air_set( pl_w ) ;	/* (from shouryuu_start he is not in the air yet) */
	fu_cut_launch( pl_w ) ;
	pl_w->routine_2 = 10 ;
	pl_w->spd.x = pl_w->spd.y = 0.0f ;
	pl_w->acc.x = pl_w->acc.y = 0.0f ;
	pl_w->cg_type = 0 ;
	pl_w->cg_prm = 0 ;
	pl_w->push_ng_timer = 2 ;
	pl_dir_set( pl_w ) ;
	pl_char_set( pl_w, Char_Special, 34 ) ;
}

/*--------------------------------------------------------------*/
static void fu_vanish( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Sint32 spr ;
	int end ;

	pl_w->push_ng_timer = 2 ;
	end = pl_char_move( pl_w ) < 0 ;
	/* taken out of another move: the same lines over the pose he was in (fu_take_over) */
	spr = pl_w->spr_no & SPR_NO_MASK ;
	if( lw->fu_van && spr >= 541 && spr <= 543 ) pl_w->spr_no = ( pl_w->spr_no & ~SPR_NO_MASK ) | ( lw->fu_van + spr - 541 ) ;
	if( end ){
		lw->fu_van = 0 ;
		pl_w->routine_2 = 11 ;
		lw->fu_timer = FU_GONE_TICKS ;
		pl_char_set( pl_w, Char_Special, 35 ) ;
	}
}

/*--------------------------------------------------------------*/
/* gone: nothing of him shows or can be hit; then by the opponent, the cock from its reappear */
static void fu_gone( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->push_ng_timer = 2 ;
	pl_char_move( pl_w ) ;
	if( -- lw->fu_timer > 0 ) return ;
	pl_w->routine_2 = 5 ;
	fu_follow( pl_w ) ;
	pl_char_set( pl_w, Char_Special, 29 ) ;
}

/*--------------------------------------------------------------*/
/* the cock, 8 ticks: the reappear (the lines filling in), coil, turn and pitch, kept at the same place to the opponent */
static void fu_cock( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->push_ng_timer = 2 ;
	fu_follow( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 = 6 ;
		lw->fu_timer = 0 ;
		fu_over( pl_w ) ;
		pl_w->acc.x = pl_w->pos.x - pl_w->target_w->pos.x ;	/* the place to them that the drop closes */
		pl_w->acc.y = pl_w->pos.y - pl_w->target_w->pos.y ;
		pl_w->atck_no = lw->fu_kind == 2 ? pl1e_at_fu_hp : pl1e_at_fu_lp ;
		HIT_RESET( pl_w ) ;
		pl_char_set( pl_w, Char_Special, 30 ) ;
		fu_dive( pl_w, lw ) ;
	}
}

/*--------------------------------------------------------------*/
/* The last short drop, after the reappear and the cock. His place to the opponent (acc, set by fu_cock) closes on a point
   FU_REACH_X short of their feet by FU_DIVE_SPD a frame, wherever they fly: the drop is as long to a rising opponent as
   to a falling one. The animation (Char_Special 30) can hit from its third frame on, when his fist is down at their
   chest, and holds that pose. A hit ends it at once. */
static void fu_dive( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float dx, dy, len, step, fwd, x, y ;

	pl_char_move( pl_w ) ;
	if( pl_w->hit_flag & HR_HIT ){
		/* the slam: he rides the opponent down (fu_fall), keeping the height between them */
		if( !( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) ) lw->fu_hit = 1 ;
		pl_w->routine_2 = 7 ;
		pl_w->spd.x = pl_w->spd.y = 0.0f ;
		pl_w->acc.y = pl_w->pos.y - em->pos.y ;
		pl_w->acc.x = pl_w->pos.x - em->pos.x ;	/* and the distance across, so the push-back cannot part them */
		lw->fu_timer = -1 ;	/* fu_fall: a hit, follow the opponent */
		pl_char_set( pl_w, Char_Special, 33 ) ;	/* the impact: the fist driven down, held to the floor */
		return ;
	}
	if( ++ lw->fu_timer > FU_DIVE_MAX ){
		/* no hit in time: straight down */
		pl_w->routine_2 = 7 ;
		pl_w->spd.x = pl_w->spd.y = 0.0f ;
		pl_w->acc.y = FU_FREE_FALL ;
		return ;
	}
	fwd = pl_w->pl_dir ? 1.0f : -1.0f ;
	dx = -fwd * FU_REACH_X - pl_w->acc.x ;
	dy = -pl_w->acc.y ;
	len = sqrtf( dx * dx + dy * dy ) ;
	if( len > 0.001f ){
		step = len < FU_DIVE_SPD ? len : FU_DIVE_SPD ;
		pl_w->acc.x += dx * step / len ;
		pl_w->acc.y += dy * step / len ;
	}
	x = em->pos.x + pl_w->acc.x ;
	y = em->pos.y + pl_w->acc.y ;
	pl_w->spd.x = x - pl_w->pos.x ;
	pl_w->spd.y = y - pl_w->pos.y ;
	pl_w->pos.x = x ;
	pl_w->pos.y = y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->pos.y = pl_w->ground_y ;
		fu_fall( pl_w, lw ) ;
	}
}

/*--------------------------------------------------------------*/
/* After the hit: down to the floor with the opponent (his height plus the height between them, acc.y, which a
   miss sets so high that only FU_FALL_MIN counts), never slower than FU_FALL_MIN a frame; after a hit the fist
   sinks into them on the way (acc.y closes to FU_RIDE_Y), and after a hit
   (fu_timer -1) at the distance across the hit left between them (acc.x), so the hit's push-back cannot slide him
   away from the opponent; then the fist on the floor and the legs coming down (Char_Special 31) */
static void fu_fall( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_w->routine_2 == 7 ){
		if( lw->fu_timer < 0 && pl_w->acc.y > FU_RIDE_Y ){
			pl_w->acc.y -= FU_RIDE_SINK ;
			if( pl_w->acc.y < FU_RIDE_Y ) pl_w->acc.y = FU_RIDE_Y ;
		}
		Float follow = pl_w->target_w->pos.y + pl_w->acc.y ;
		Float drop = pl_w->pos.y - FU_FALL_MIN ;

		pl_char_move( pl_w ) ;
		pl_w->pos.y = follow < drop ? follow : drop ;
		if( lw->fu_timer < 0 ) pl_w->pos.x = pl_w->target_w->pos.x + pl_w->acc.x ;
	}
	if( pl_w->pos.y > pl_w->ground_y ) return ;
	pl_w->routine_2 = 8 ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->spd.x = pl_w->spd.y = 0.0f ;
	pl_w->acc.x = pl_w->acc.y = 0.0f ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_land_ef_set( pl_w ) ;
	fu_fire( lw, pl_w ) ;
	pl_char_set( pl_w, Char_Special, 31 ) ;
}

/*--------------------------------------------------------------*/
static void fu_land( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 = 9 ;
		pl_char_set( pl_w, Char_Special, 32 ) ;
	}
}

/*--------------------------------------------------------------*/
static void fu_getup( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_char_move( pl_w ) < 0 ){
		lw->fu_kind = 0 ;
		lw->fu_hit = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

/*==============================================================*/
/*			Another hit on each of the animation's marks		*/
/*==============================================================*/
static void tatsumaki_hit( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type > 0 ){
		pl_w->cg_type = 0 ;
		pl_w->atck_no = pl_w->atck_level + 58 ;
		HIT_RESET( pl_w ) ;
	}
}

static void tatsumaki_init( PLAYER_WORK *pl_w );
static void tatsumaki_rise( PLAYER_WORK *pl_w );
static void tatsumaki_spin( PLAYER_WORK *pl_w );
static void tatsumaki_fall( PLAYER_WORK *pl_w );
static void tatsumaki_land( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			A spinning kick that travels forward				*/
/*==============================================================*/
static void sp_tatsumaki( PLAYER_WORK *pl_w )
{
	static void ( *tatsumaki_jmp[])( PLAYER_WORK *pl_w ) = {
		tatsumaki_init, tatsumaki_rise, tatsumaki_spin, tatsumaki_fall, tatsumaki_land,
	} ;

	tatsumaki_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void tatsumaki_init( PLAYER_WORK *pl_w )
{
	Float spd ;

	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_gauge_add( pl_w, 8 ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->atck_no = pl_w->atck_level + 58 ;
	HIT_RESET( pl_w ) ;
	pl_w->spd.y = DOT_Y( 3.0f ) ;
	pl_w->acc.y = -DOT_Y( 0.375f ) ;
	pl_air_set( pl_w ) ;
	spd = pl_w->atck_level ? 6.25f : DOT_X( 2.5f ) ;
	pl_w->spd.x = pl_w->pl_dir ? spd : -spd ;
	pl_w->acc.x = 0.0f ;
	pl_char_set( pl_w, Char_Special, 4 ) ;
}

/*==============================================================*/
/*			Spins for one more turn (timer0) at each			*/
/*			strength											*/
/*==============================================================*/
static void tatsumaki_rise( PLAYER_WORK *pl_w )
{
	Float spd = pl_w->spd.y ;

	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( spd * pl_w->spd.y > 0.0f ){
		pl_char_move( pl_w ) ;
		return ;
	}
	pl_w->routine_2 ++ ;
	pls1e_04_set( pl_w, 0 ) ;
	pl_w->timer0 = pl_w->atck_level * 2 + 1 ;
	pl_char_set( pl_w, Char_Special, 6 ) ;
	tatsumaki_hit( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void tatsumaki_spin( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type < 0 ){
		pl_w->cg_type = 0 ;
		if( -- pl_w->timer0 < 0 ){
			pl_w->routine_2 ++ ;
			pl_char_set( pl_w, Char_Special, 5 ) ;
			return ;
		}
	}
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_char_move( pl_w ) ;
	tatsumaki_hit( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void tatsumaki_fall( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_char_set( pl_w, Char_Special, 7 ) ;
		pl_land_ef_set( pl_w ) ;
	} else {
		pl_char_move( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void tatsumaki_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void jtatsumaki_hit( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type > 0 ){
		pl_w->cg_type = 0 ;
		pl_w->atck_no = pl_w->atck_level + 61 ;
		HIT_RESET( pl_w ) ;
	}
}

static void jtatsumaki_init( PLAYER_WORK *pl_w );
static void jtatsumaki_spin( PLAYER_WORK *pl_w );
static void jtatsumaki_fall( PLAYER_WORK *pl_w );
static void jtatsumaki_land( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			The spinning kick in the air						*/
/*==============================================================*/
static void sp_jtatsumaki( PLAYER_WORK *pl_w )
{
	static void ( *jtatsumaki_jmp[])( PLAYER_WORK *pl_w ) = {
		jtatsumaki_init, jtatsumaki_spin, jtatsumaki_fall, jtatsumaki_land,
	} ;

	jtatsumaki_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
/*			Adds to the jump's speed, the way it is already		*/
/*			moving												*/
/*==============================================================*/
static void jtatsumaki_init( PLAYER_WORK *pl_w )
{
	Float spd ;

	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 5 ) ;
	pl_w->atck_no = pl_w->atck_level + 61 ;
	HIT_RESET( pl_w ) ;
	spd = pl_w->atck_level ? DOT_X( 2.5f ) : 2.5f ;
	if( pl_w->pl_dir ){
		if( pl_w->spd.x < 0.0f ) spd = -spd ;
	} else {
		spd = -spd ;
		if( pl_w->spd.x > 0.0f ) spd = -spd ;
	}
	pl_w->spd.x += spd ;
	pl_w->acc.x = 0.0f ;
	pls1e_04_set( pl_w, 0 ) ;
	pl_w->timer0 = pl_w->atck_level * 2 + 1 ;
	pl_char_set( pl_w, Char_Special, 8 ) ;
}

/*--------------------------------------------------------------*/
static void jtatsumaki_spin( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 = 3 ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_land_ef_set( pl_w ) ;
		pl_char_set( pl_w, Char_Jump, 3 ) ;
		return ;
	}
	if( pl_w->cg_type < 0 ){
		pl_w->cg_type = 0 ;
		if( -- pl_w->timer0 < 0 ){
			pl_w->routine_2 ++ ;
			pl_char_set( pl_w, Char_Special, 10 ) ;
			return ;
		}
	}
	pl_char_move( pl_w ) ;
	jtatsumaki_hit( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void jtatsumaki_fall( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_land_ef_set( pl_w ) ;
		pl_char_set( pl_w, Char_Jump, 3 ) ;
	} else if( pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void jtatsumaki_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
/*			Moves, and stops on the floor						*/
/*==============================================================*/
static void zankuu_xy_move( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ) pl_w->pos.y = pl_w->ground_y ;
}

/*==============================================================*/
/*			From the third Zankuu Hadouken since he left the	*/
/*			ground, counting only those not cancelled (a pair	*/
/*			counts once, an Ashura Senkuu or a misogi out of	*/
/*			one takes it off the count), each one makes him		*/
/*			fall faster: ZK_FALL_STEP more down a frame for		*/
/*			each past ZK_FALL_FREE, at most ZK_FALL_MAX of		*/
/*			them. cur: the count with the move now playing		*/
/*==============================================================*/
#define	ZK_FALL_FREE	2
#define	ZK_FALL_MAX		4
#define	ZK_FALL_STEP	DOT_Y( 1.0f )

static Float zankuu_fall( int cur )
{
	int n = cur > ZK_FALL_FREE ? cur - ZK_FALL_FREE : 0 ;

	if( n > ZK_FALL_MAX ) n = ZK_FALL_MAX ;
	return n * ZK_FALL_STEP ;
}

static void zankuu_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void zankuu_move( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void zankuu_end( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

/*==============================================================*/
/*			The shot thrown from a jump							*/
/*==============================================================*/
static void sp_zankuu( PLAYER_WORK *pl_w )
{
	static void ( *zankuu_jmp[])( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw ) = {
		zankuu_init, zankuu_move, zankuu_end,
	} ;

	zankuu_jmp[pl_w->routine_2]( pl_w, ( PL1E_LOCAL_W * )pl_w->tlocal ) ;
}

/*==============================================================*/
/*			The jump slows down while the shot is thrown		*/
/*==============================================================*/
static void zankuu_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 2 ) ;
	pl_w->atck_no = pl_w->atck_level + 64 ;
	HIT_RESET( pl_w ) ;
	lw->shot_live = 0 ;
	lw->fu_kind = lw->fu_step = 0 ;	/* its shot opens the follow-up (followup_window_ck) */
	pl_w->spd.x /= 16.0f ;
	pl_w->spd.y /= 8.0f ;
	pl_w->acc.y /= 64.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->spd.y -= zankuu_fall( lw->zk_air + 1 ) ;	/* past the second the stall gives way to a fall */
	pl_char_set( pl_w, Char_Special, pl_w->atck_level + 14 ) ;
}

/*--------------------------------------------------------------*/
static void zankuu_move( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	zankuu_xy_move( pl_w ) ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->routine_2 ++ ;
		shl1e_00_set( pl_w, 1 ) ;
	}
}

/*--------------------------------------------------------------*/
static void zankuu_end( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	zankuu_xy_move( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 ){
		if( lw->zk_air < 255 ) lw->zk_air ++ ;	/* it played out: it counts */
		pl_w->spd.y = -zankuu_fall( lw->zk_air ) ;	/* 0 for the first two: the jump's fall starts from rest */
		pl_w->acc.y = 0.0f ;
		pl_jump_ret( pl_w ) ;
	}
}

static void tenma_init( PLAYER_WORK *pl_w );
static void tenma_wait( PLAYER_WORK *pl_w );
static void tenma_shot( PLAYER_WORK *pl_w );
static void tenma_beam( PLAYER_WORK *pl_w );
static void tenma_end( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			A hyper combo: shots thrown down at a slant from	*/
/*			a jump												*/
/*==============================================================*/
static void sp_tenma( PLAYER_WORK *pl_w )
{
	static void ( *tenma_jmp[])( PLAYER_WORK *pl_w ) = {
		tenma_init, tenma_wait, tenma_shot, tenma_beam, tenma_end,
	} ;

	tenma_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
/*			Moves, and stops on the floor						*/
/*==============================================================*/
static void tenma_xy_move( PLAYER_WORK *pl_w )
{
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.y = 0.0f ;
	}
}

/*==============================================================*/
/*			The jump slows almost to a stop						*/
/*==============================================================*/
static void tenma_init( PLAYER_WORK *pl_w )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_w->spd.x /= 16.0f ;
	pl_w->spd.y /= 16.0f ;
	pl_w->acc.y /= 64.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->atck_no = pl1e_at_tenma ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 3 ) ;
}

/*--------------------------------------------------------------*/
static void tenma_wait( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x = -DOT_X( 56.0f ) ;
		ofs.y = DOT_Y( 47.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, 1 ) ;
	}
}

/*==============================================================*/
/*			The shots last timer1 frames, one every timer0		*/
/*			frames												*/
/*==============================================================*/
static void tenma_shot( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 ++ ;
		pl_w->timer0 = 6 ;
		pl_w->timer1 = 80 ;
		pl_char_set( pl_w, Char_Super, 4 ) ;
	}
}

/*--------------------------------------------------------------*/
static void tenma_beam( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_char_move( pl_w ) ;
	tenma_xy_move( pl_w ) ;
	if( -- pl_w->timer1 <= 0 ){
		pl_w->routine_2 ++ ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		pl_char_set( pl_w, Char_Super, 5 ) ;
	} else if( -- pl_w->timer0 <= 0 ){
		pl_w->timer0 = 4 ;
		shl1e_02_set( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void tenma_end( PLAYER_WORK *pl_w )
{
	tenma_xy_move( pl_w ) ;
	if( pl_char_move( pl_w ) < 0 || pl_char_move( pl_w ) < 0 ) pl_jump_ret( pl_w ) ;
}

static void ashura_init( PLAYER_WORK *pl_w );
static void ashura_move( PLAYER_WORK *pl_w );
static void ashura_stop( PLAYER_WORK *pl_w );
static void ashura_end( PLAYER_WORK *pl_w );
static void ashura_air_aura( PLAYER_WORK *pl_w );
static void ashura_air_glide( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			A fast glide forward, leaving a trail				*/
/*==============================================================*/
static void sp_ashura( PLAYER_WORK *pl_w )
{
	static void ( *ashura_jmp[])( PLAYER_WORK *pl_w ) = {
		ashura_init, ashura_move, ashura_stop, ashura_end,
		ashura_air_aura, ashura_air_glide,
	} ;

	ashura_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
/*			The trail behind the slide, every third frame		*/
/*==============================================================*/
static void ashura_ef_set( PLAYER_WORK *pl_w )
{
	if( -- pl_w->timer0 < 0 ){
		pl_w->timer0 = 2 ;
		pls1e_02_set( pl_w ) ;
	}
}

/*==============================================================*/
/*			In the air (cancelled from a Zankuu Hadouken): he	*/
/*			holds still in the Zankuu Hadouken's pose with the	*/
/*			Tenma Gou Zankuu's flames on his head and shoulders	*/
/*			(Char_Special 36, sprites 546 to 553), then glides	*/
/*			down at a slant in the teleport's pose				*/
/*			(Char_Special 37), forward for 623, back for 421,	*/
/*			and lands into the ground version's slide			*/
/*==============================================================*/
#define ASHURA_AIR_SPD_X0	24.0f	/* LP+HK: the faster (first 16 across and 12 down, raised on the user's word) */
#define ASHURA_AIR_SPD_X1	18.0f	/* LK+HP */
#define ASHURA_AIR_SPD_Y0	-18.0f
#define ASHURA_AIR_SPD_Y1	-14.0f

static void ashura_air_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 = 4 ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 2 ) ;
	pl_w->timer0 = 0 ;
	pl_w->spd.x = pl_w->spd.y = 0.0f ;
	pl_w->acc.x = pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Special, 36 ) ;
}

/*--------------------------------------------------------------*/
static void ashura_air_aura( PLAYER_WORK *pl_w )
{
	Float sx ;

	pl_w->push_ng_timer = 2 ;
	if( pl_char_move( pl_w ) >= 0 ) return ;
	pl_w->routine_2 = 5 ;
	sx = pl_w->atck_pk ? ASHURA_AIR_SPD_X1 : ASHURA_AIR_SPD_X0 ;
	if( pl_w->pl_sp_type == pl1e_sp_ashura_b ) sx = -sx ;
	pl_w->spd.x = pl_w->pl_dir ? sx : -sx ;
	pl_w->spd.y = pl_w->atck_pk ? ASHURA_AIR_SPD_Y1 : ASHURA_AIR_SPD_Y0 ;
	pl_char_set( pl_w, Char_Special, 37 ) ;
}

/*--------------------------------------------------------------*/
static void ashura_air_glide( PLAYER_WORK *pl_w )
{
	Float acc ;

	ashura_ef_set( pl_w ) ;
	pl_w->push_ng_timer = 2 ;
	pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
	pl_w->cancel_timer = 2 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_char_move( pl_w ) ;
	if( pl_w->pos.y > pl_w->ground_y ) return ;
	/* on the floor: the ground version's slide goes on from here, slowing at its own rate (ashura_stop, ashura_b_stop) */
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->spd.y = 0.0f ;
	acc = pl_w->atck_pk ? 0.6770833f : 0.78125f ;
	pl_w->acc.x = pl_w->spd.x > 0.0f ? -acc : acc ;
	pl_w->routine_2 = 2 ;
}

/*==============================================================*/
static void ashura_init( PLAYER_WORK *pl_w )
{
	Float spd, acc ;

	if( pl_w->pl_stance == STANCE_AIR ){
		ashura_air_init( pl_w ) ;
		return ;
	}
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 2 ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->timer0 = 0 ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	spd = pl_w->atck_pk ? DOT_X( 10.0f ) : 25.0f ;
	acc = pl_w->atck_pk ? -0.6770833f : -0.78125f ;
	pl_w->spd.x = pl_w->pl_dir ? spd : -spd ;
	pl_w->acc.x = pl_w->pl_dir ? acc : -acc ;
	pl_char_set( pl_w, Char_Special, 21 ) ;
}

/*==============================================================*/
/*			The animation moves the player cg_prm steps		*/
/*			through the slide									*/
/*==============================================================*/
static void ashura_move( PLAYER_WORK *pl_w )
{
	Float x ;

	pl_dir_set( pl_w ) ;
	ashura_ef_set( pl_w ) ;
	pl_w->push_ng_timer = 2 ;
	pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
	pl_w->cancel_timer = 2 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_prm ){
		x = pl_w->cg_prm ;
		x *= 1.6666666f ;
		pl_w->cg_prm = 0 ;
		pl_w->pos.x += pl_w->pl_dir ? -x : x ;
	}
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->routine_2 ++ ;
	}
}

/*==============================================================*/
/*			Glides until it stops or meets the wall behind		*/
/*==============================================================*/
static void ashura_stop( PLAYER_WORK *pl_w )
{
	pl_dir_set( pl_w ) ;
	ashura_ef_set( pl_w ) ;
	pl_w->push_ng_timer = 2 ;
	pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
	pl_w->cancel_timer = 2 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->acc.x * pl_w->spd.x < 0.0f ){
		if( !( pl_w->wall_flag & ( 1 << ( pl_w->pl_dir ^ 1 ) ) ) ){
			pl_char_move( pl_w ) ;
			return ;
		}
	}
	pl_w->routine_2 ++ ;
	pl_char_set( pl_w, Char_Special, 22 ) ;
}

/*--------------------------------------------------------------*/
static void ashura_end( PLAYER_WORK *pl_w )
{
	pl_w->cg_atck_flag &= ~CG_ATCK_NG ;
	pl_w->cancel_timer = 2 ;
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->cancel_timer = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

static void ashura_b_init( PLAYER_WORK *pl_w );
static void ashura_b_move( PLAYER_WORK *pl_w );
static void ashura_b_stop( PLAYER_WORK *pl_w );
static void ashura_b_end( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			The same glide backward								*/
/*==============================================================*/
static void sp_ashura_b( PLAYER_WORK *pl_w )
{
	static void ( *ashura_b_jmp[])( PLAYER_WORK *pl_w ) = {
		ashura_b_init, ashura_b_move, ashura_b_stop, ashura_b_end,
		ashura_air_aura, ashura_air_glide,
	} ;

	ashura_b_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void ashura_b_init( PLAYER_WORK *pl_w )
{
	Float spd, acc ;

	if( pl_w->pl_stance == STANCE_AIR ){
		ashura_air_init( pl_w ) ;
		return ;
	}
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 2 ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->timer0 = 0 ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	spd = pl_w->atck_pk ? -DOT_X( 10.0f ) : -DOT_X( 14.0f ) ;
	acc = pl_w->atck_pk ? 0.6770833f : 0.78125f ;
	pl_w->spd.x = pl_w->pl_dir ? spd : -spd ;
	pl_w->acc.x = pl_w->pl_dir ? acc : -acc ;
	pl_char_set( pl_w, Char_Special, 21 ) ;
}

/*--------------------------------------------------------------*/
static void ashura_b_move( PLAYER_WORK *pl_w )
{
	Float x ;

	pl_dir_set( pl_w ) ;
	ashura_ef_set( pl_w ) ;
	pl_w->push_ng_timer = 2 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_prm ){
		x = pl_w->cg_prm ;
		x *= 1.6666666f ;
		pl_w->cg_prm = 0 ;
		pl_w->pos.x += pl_w->pl_dir ? -x : x ;
	}
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->routine_2 ++ ;
	}
}

/*==============================================================*/
/*			Glides until it stops or meets the wall ahead		*/
/*==============================================================*/
static void ashura_b_stop( PLAYER_WORK *pl_w )
{
	pl_dir_set( pl_w ) ;
	ashura_ef_set( pl_w ) ;
	pl_w->push_ng_timer = 2 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->acc.x * pl_w->spd.x < 0.0f && !( pl_w->wall_flag & ( 1 << pl_w->pl_dir ) ) ){
		pl_char_move( pl_w ) ;
		return ;
	}
	pl_w->routine_2 ++ ;
	pl_char_set( pl_w, Char_Special, 22 ) ;
}

/*--------------------------------------------------------------*/
static void ashura_b_end( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void shungoku_init( PLAYER_WORK *pl_w );
static void shungoku_wait( PLAYER_WORK *pl_w );
static void shungoku_start( PLAYER_WORK *pl_w );
static void shungoku_run( PLAYER_WORK *pl_w );
static void shungoku_catch( PLAYER_WORK *pl_w );
static void shungoku_hits( PLAYER_WORK *pl_w );
static void shungoku_end( PLAYER_WORK *pl_w );

#define SG_SPD	DOT_X( 10.0f )	/* the Shun Goku Satsu glide a frame: across the whole screen in its 40 frames (was 3.5 dots) */

/*==============================================================*/
/*			A hyper combo: glides in and, if it catches, a		*/
/*			flurry of hits										*/
/*==============================================================*/
static void sp_shungoku( PLAYER_WORK *pl_w )
{
	static void ( *shungoku_jmp[])( PLAYER_WORK *pl_w ) = {
		shungoku_init, shungoku_wait, shungoku_start, shungoku_run,
		shungoku_catch, shungoku_hits, shungoku_end,
	} ;

	pl_w->dm_flag = 0 ;			/* fully invincible from the command to the end: nothing hits him (pl_main sets dm_flag again every frame) */
	pl_w->catch_ng_timer = 2 ;	/* and nothing throws him */
	shungoku_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void shungoku_init( PLAYER_WORK *pl_w )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_w->routine_2 ++ ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_sp_ef_set( pl_w ) ;
	pl_dir_set( pl_w ) ;
	pl_w->spd.x = pl_w->pl_dir ? SG_SPD : -SG_SPD ;
	PL1E_LW( pl_w )->sg_air = pl_w->pl_stance == STANCE_AIR ;	/* in the air: the same straight line across, at his height (no fall) */
	if( !PL1E_LW( pl_w )->sg_air ){
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
	}
	pl_w->timer0 = 40 ;
	pl_char_set( pl_w, Char_Super, 6 ) ;
}

/*--------------------------------------------------------------*/
static void shungoku_wait( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x = -DOT_X( 7.0f ) ;
		ofs.y = DOT_Y( 92.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, 3 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shungoku_start( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->routine_2 ++ ;
	pl_char_set( pl_w, Char_Super, 9 ) ;
}

/*==============================================================*/
/*			Glides in; catches the opponent if it can			*/
/*==============================================================*/
static void shungoku_run( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_char_move( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( ( pl_w->wall_flag & ( 1 << ( pl_w->pl_dir ^ 1 ) ) ) || -- pl_w->timer0 <= 0 ){
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		if( PL1E_LW( pl_w )->sg_air && pl_w->pos.y > pl_w->ground_y ){
			/* a miss in the air: he falls from the end of the line */
			pl_w->spd.x = pl_w->spd.y = 0.0f ;
			pl_w->acc.x = pl_w->acc.y = 0.0f ;
			pl_jump_ret( pl_w ) ;
			return ;
		}
		pl_stand_ret( pl_w ) ;
		return ;
	}
	/* in the air the line grabs an opponent in the air or on the ground alike (pl_catch_ck2: no stance test) */
	if( ( em = PL1E_LW( pl_w )->sg_air ? pl_catch_ck2( pl_w ) : pl_catch_ck( pl_w ) ) ){
		pl_w->routine_2 ++ ;
		scr_excep_set( pl_w, 5, 5 ) ;
		pl_char_set( pl_w, Char_Catch, 2 ) ;
		ofs.x = -DOT_X( 50.0f ) ;
		ofs.y = DOT_Y( 74.0f ) ;
		nage_hit_set( pl_w, &ofs ) ;
		pl_w->timer0 = 16 ;
		pl_w->catch_no = 0xc2 ;
		pl_sp_catch_set( pl_w, em ) ;
	}
}

/*--------------------------------------------------------------*/
static void shungoku_catch( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	pl_w->catch_ng_timer = 2 ;
	pl_w->push_ng_timer = 2 ;
	if( -- pl_w->timer0 <= 0 ){
		pl_w->routine_2 ++ ;
		pl_w->timer0 = 64 ;
		pl_w->timer1 = 4 ;
		pl_char_set( pl_w, Char_Catch, 3 ) ;
		if( PL1E_LW( pl_w )->sg_air ){
			/* the air version: as the screen goes dark he is put on the floor with them, and it ends as on the ground */
			PL1E_LW( pl_w )->sg_air = 0 ;
			pl_w->pos.y = pl_w->ground_y ;
			pl_w->pl_stance = STANCE_STAND ;
		}
		flash_dark_long_set() ;
		flash_work.timer = 2 ;
	}
}

/*==============================================================*/
/*			The flurry of hits, with sparks around him			*/
/*==============================================================*/
static void shungoku_hits( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	VEC3 pos ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->catch_flag = 1 ;
	flash_work.timer = 2 ;
	pl_w->catch_ng_timer = 2 ;
	pl_w->push_ng_timer = 2 ;
	if( -- pl_w->timer1 <= 0 ){
		pl_w->timer1 = 4 ;
		if( Rnd() & 1 ) pl_se_req( pl_w, 0 ) ;
		else pl_se_req( pl_w, 1 ) ;
		pos.x = ( Rnd() & 127 ) * 1.6666666f ;
		pos.y = ( Rnd() & 63 ) * DOT_Y( 1.0f ) ;
		if( Rnd() & 1 ) pos.x = -pos.x ;
		if( Rnd() & 1 ) pos.y = -pos.y ;
		pos.x += pl_w->pos.x ;
		pos.y += pl_w->pos.y + DOT_Y( 96.0f ) ;
		pos.z = pl_w->pos.z ;
		hitmark_set1( &pos, pl_w->disp_dir, 1, 0 ) ;
	}
	if( -- pl_w->timer0 <= 0 ){
		pl_w->routine_2 ++ ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		em = pl_w->catch_w ;
		combo_add( em, pl_w, 14 ) ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 8 ;
		em->pl_stance = STANCE_STAND ;
		scr_excep_set( pl_w, 0, 0 ) ;
		em->atck_no = pl1e_at_shungoku ;
		pl_w->timer0 = 64 ;
		pls1e_03_set( pl_w, 2 ) ;
		flash_work.timer = 0 ;
	}
}

/*--------------------------------------------------------------*/
static void shungoku_end( PLAYER_WORK *pl_w )
{
	pl_w->push_ng_timer = 2 ;
	pl_char_move( pl_w ) ;
	if( -- pl_w->timer0 <= 0 ){
		pl_w->target_w->catch_ng_timer = 48 ;
		pl_stand_ret( pl_w ) ;
	}
}

/*==============================================================*/
/*			Falls, and falls faster once the jump turns over	*/
/*==============================================================*/
static void gou_shouryuu_y_move( PLAYER_WORK *pl_w )
{
	Float spd ;

	spd = pl_w->spd.y ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( spd * pl_w->spd.y < 0.0f ) pl_w->acc.y = -1.2053571f ;
}

/*==============================================================*/
/*			The same as cg_hit									*/
/*==============================================================*/
static void gou_shouryuu_cg_hit( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_flag1 ){
		pl_w->atck_no = pl_w->cg_flag1 ;
		HIT_RESET( pl_w ) ;
		pl_w->cg_flag1 = 0 ;
	}
}

static void gou_shouryuu_init( PLAYER_WORK *pl_w );
static void gou_shouryuu_wait( PLAYER_WORK *pl_w );
static void gou_shouryuu_start( PLAYER_WORK *pl_w );
static void gou_shouryuu_rush( PLAYER_WORK *pl_w );
static void gou_shouryuu_rise( PLAYER_WORK *pl_w );
static void gou_shouryuu_jump( PLAYER_WORK *pl_w );
static void gou_shouryuu_fall( PLAYER_WORK *pl_w );
static void gou_shouryuu_land( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			A hyper combo: a rush forward that ends in a		*/
/*			leap												*/
/*==============================================================*/
static void sp_gou_shouryuu( PLAYER_WORK *pl_w )
{
	static void ( *gou_shouryuu_jmp[])( PLAYER_WORK *pl_w ) = {
		gou_shouryuu_init, gou_shouryuu_wait, gou_shouryuu_start, gou_shouryuu_rush,
		gou_shouryuu_rise, gou_shouryuu_jump, gou_shouryuu_fall, gou_shouryuu_land,
	} ;

	gou_shouryuu_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void gou_shouryuu_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->atck_no = pl1e_at_gou_shouryuu ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 0 ) ;
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_wait( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_w->spd.x = pl_w->pl_dir ? DOT_X( 10.0f ) : -DOT_X( 10.0f ) ;
		pl_w->acc.x = pl_w->pl_dir ? -DOT_X( 0.375f ) : DOT_X( 0.375f ) ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x = -25.0f ;
		ofs.y = DOT_Y( 47.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, 1 ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_start( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->routine_2 ++ ;
	pl_char_set( pl_w, Char_Super, 7 ) ;
	gou_shouryuu_cg_hit( pl_w ) ;
}

/*==============================================================*/
/*			The animation marks a second push (2) and the		*/
/*			jump (any other) in cg_type							*/
/*==============================================================*/
static void gou_shouryuu_rush( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	if( pl_w->acc.x * pl_w->spd.x > 0.0f ){
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
	}
	pl_char_move( pl_w ) ;
	gou_shouryuu_cg_hit( pl_w ) ;
	if( pl_w->cg_type < 0 ) pl_w->cg_type = 0 ;
	if( pl_w->cg_type == 2 ){
		pl_w->cg_type = 0 ;
		pl_w->spd.x = pl_w->pl_dir ? DOT_X( 10.0f ) : -DOT_X( 10.0f ) ;
		pl_w->acc.x = pl_w->pl_dir ? -DOT_X( 0.375f ) : DOT_X( 0.375f ) ;
	}
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = pl_w->pl_dir ? 20.0f : -20.0f ;
		pl_w->acc.x = pl_w->pl_dir ? -DOT_X( 0.375f ) : DOT_X( 0.375f ) ;
		pl_w->spd.y = DOT_Y( 16.0f ) ;
		pl_w->acc.y = -DOT_Y( 0.5f ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_rise( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_char_move( pl_w ) ;
	gou_shouryuu_cg_hit( pl_w ) ;
	if( !pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_air_set( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_jump( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	if( pl_w->acc.x * pl_w->spd.x > 0.0f ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
	}
	gou_shouryuu_fall( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_fall( PLAYER_WORK *pl_w )
{
	gou_shouryuu_y_move( pl_w ) ;
	if( pl_w->pos.y < pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_land_ef_set( pl_w ) ;
		gou_shouryuu_land( pl_w ) ;
	} else if( !pl_w->cg_type ){
		pl_char_move( pl_w ) ;
		gou_shouryuu_cg_hit( pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_shouryuu_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void gou_hadou_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void gou_hadou_wait( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void gou_hadou_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void gou_hadou_shot( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void gou_hadou_beam( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );
static void gou_hadou_end( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

/*==============================================================*/
/*			A hyper combo: a beam that lasts longer for			*/
/*			pressed buttons										*/
/*==============================================================*/
static void sp_gou_hadou( PLAYER_WORK *pl_w )
{
	static void ( *gou_hadou_jmp[])( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw ) = {
		gou_hadou_init, gou_hadou_wait, gou_hadou_start, gou_hadou_shot, gou_hadou_beam, gou_hadou_end,
	} ;

	gou_hadou_jmp[pl_w->routine_2]( pl_w, ( PL1E_LOCAL_W * )pl_w->tlocal ) ;
}

/*==============================================================*/
static void gou_hadou_init( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_w->routine_2 ++ ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->pl_stance = STANCE_STAND ;
	lw->renda_cnt = pl_w->cpu_flag ? 16 : 24 ;
	pl_w->timer0 = 40 ;
	pl_w->atck_no = pl1e_at_gou_hadou ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 1 ) ;
}

/*--------------------------------------------------------------*/
static void gou_hadou_wait( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	VEC3 ofs ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->routine_2 ++ ;
		pl_w->cg_type = 0 ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x = DOT_X( 37.0f ) ;
		ofs.y = DOT_Y( 50.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, 1 ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_hadou_start( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->routine_2 ++ ;
	pl_char_set( pl_w, Char_Super, 8 ) ;
}

/*--------------------------------------------------------------*/
static void gou_hadou_shot( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	Float x, y ;

	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->routine_2 ++ ;
		x = 195.0f ;
		y = DOT_Y( 53.0f ) ;
		pls1e_01_set( pl_w ) ;
		shl1e_01_set( pl_w, 0, x, y ) ;
	}
}

/*==============================================================*/
/*			Each press while lw->renda_cnt lasts holds the		*/
/*			beam a frame longer									*/
/*==============================================================*/
static void gou_hadou_beam( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_char_move( pl_w ) ;
	if( lw->renda_cnt > 0 && sw_renda_ck( pl_w ) ){
		lw->renda_cnt -- ;
		pl_w->timer0 ++ ;
	}
	if( -- pl_w->timer0 <= 0 ){
		pl_w->routine_2 ++ ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		pl_char_set( pl_w, Char_Super, 2 ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_hadou_end( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

static void kuujin_init( PLAYER_WORK *pl_w );
static void kuujin_move( PLAYER_WORK *pl_w );
static void kuujin_end( PLAYER_WORK *pl_w );
static void kuujin_drag( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw );

/*==============================================================*/
/*			A kick diving down from a jump						*/
/*==============================================================*/
static void sp_kuujin( PLAYER_WORK *pl_w )
{
	static void ( *kuujin_jmp[])( PLAYER_WORK *pl_w ) = {
		kuujin_init, kuujin_move, kuujin_end,
	} ;

	kuujin_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void kuujin_init( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 ++ ;
	pl_w->routine_3 = 0 ;
	pl_w->timer0 = 0 ;
	pl_dir_set( pl_w ) ;
	pl_gauge_add( pl_w, 10 ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->atck_no = pl1e_at_kuujin ;
	HIT_RESET( pl_w ) ;
	PL1E_LW( pl_w )->kj_drag = 0 ;
	pl_w->spd.x = pl_w->pl_dir ? DOT_X( 8.0f ) : -DOT_X( 8.0f ) ;
	pl_w->spd.y = -DOT_Y( 8.0f ) ;
	pl_char_set( pl_w, Char_Special, pl_w->atck_level + 25 ) ;
	cg_hit( pl_w ) ;
}

/*==============================================================*/
/*			The animation holds the dive still while cg_type	*/
/*			is set												*/
/*==============================================================*/
static void kuujin_move( PLAYER_WORK *pl_w )
{
	if( pl_w->timer0 < 12 ) pl_w->timer0 ++ ;
	if( !pl_w->routine_3 ){
		Uint32 back_key = pl_w->pl_dir ? KEY_BACK : KEY_FORWARD ;
		Uint32 fwd_key = pl_w->pl_dir ? KEY_FORWARD : KEY_BACK ;
		if( pl_w->pl_now_lvbt & back_key ){
			Float sx = pl_w->atck_level ? DOT_X( 6.0f ) : DOT_X( 4.0f ) ;
			pl_w->spd.x = pl_w->pl_dir ? sx : -sx ;
			pl_w->spd.y = -DOT_Y( 12.0f ) ;
			pl_w->routine_3 = 1 ;
		} else if( pl_w->timer0 >= 4 && ( pl_w->pl_now_lvbt & fwd_key ) ){
			Float sx = pl_w->atck_level ? DOT_X( 16.0f ) : DOT_X( 13.0f ) ;
			Float sy = pl_w->atck_level ? -DOT_Y( 4.5f ) : -DOT_Y( 5.0f ) ;
			pl_w->spd.x = pl_w->pl_dir ? sx : -sx ;
			pl_w->spd.y = sy ;
			pl_w->routine_3 = pl_w->atck_level ? 2 : 3 ;
		} else if( pl_w->timer0 >= 12 ){
			pl_w->routine_3 = 1 ;
		}
	}
	pl_char_move( pl_w ) ;
	if( !pl_w->cg_type ){
		if( !pl_w->atck_level && !( pl_w->hit_flag & HR_HIT ) && pl_air_jump_ck( pl_w ) ){
			pl_w->routine_3 = 0 ;
			pl_w->cg_type = 0 ;
			pl_w->disp_flag = 1 ;
			if( pl_w->sjump_flag ){
				act_st_set( pl_w, N_SJUMP_AIR ) ;
				pl_w->sjump_flag = pl_w->spd.y > 0.0f ? 1 : 2 ;
			} else {
				act_st_set( pl_w, N_JUMP_AIR ) ;
			}
			pl_w->routine_2 = 1 ;
			return ;
		}
		if( pl_w->routine_3 == 2 || ( !pl_w->atck_level && ( pl_w->hit_flag & HR_HIT ) ) ) pl_w->push_ng_timer = 2 ;
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
	}
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_char_set( pl_w, Char_Special, pl_w->atck_level + 27 ) ;
		pl_land_ef_set( pl_w ) ;
	}
	kuujin_drag( pl_w, PL1E_LW( pl_w ) ) ;
	cg_hit( pl_w ) ;
}

/*--------------------------------------------------------------*/
/* Whether Akuma may hold the opponent to him (pl1e_hold_em): knocked into the air by his own hit (dm_buttobi_move,
   reactions 1 and 2) and still alive */
static int pl1e_hold_ok( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	return em && em->routine_1 == PL_DAMAGE && em->dm_at_w == pl_w && em->vital_new
	 && ( em->dm_no == 1 || em->dm_no == 2 ) && em->pl_stance == STANCE_AIR ;
}

/* Holds the opponent at ( dx, dy ) from Akuma: inside the screen's walls and the stage (pl_wall_ck's limits), Akuma held
   at the same distance at a wall, and never under the floor. Their speed is kept at 0 under their own gravity
   (dm_buttobi_init's), so their own routine moves them nowhere whichever of the two runs first, and if Akuma stops
   holding them they fall from there; no air recovery. The floor stops them 4 dots above it (returns 1). */
static int pl1e_hold_em( PLAYER_WORK *pl_w, PLAYER_WORK *em, Float dx, Float dy )
{
	Float x, y, lo, hi ;

	pl_w->push_ng_timer = 2 ;
	em->recover_ng_flag = 1 ;
	em->fly_screen_flag = 0 ;
	em->back_spd_x = em->back_spd_y = 0.0f ;
	em->spd.x = em->spd.y = 0.0f ;
	em->acc.x = 0.0f ;
	em->acc.y = -1.4732143f ;
	x = pl_w->pos.x + dx ;
	lo = scr_work.eye[0].x - FU_WALL ;
	hi = scr_work.eye[0].x + FU_WALL ;
	if( lo < scr_work.stage_left + 35.0f ) lo = scr_work.stage_left + 35.0f ;
	if( hi > scr_work.stage_right - 35.0f ) hi = scr_work.stage_right - 35.0f ;
	if( x < lo ) x = lo ;
	if( x > hi ) x = hi ;
	em->pos.x = x ;
	pl_w->pos.x = x - dx ;
	y = pl_w->pos.y + dy ;
	if( y > em->ground_y ){
		em->pos.y = y ;
		return 0 ;
	}
	em->pos.y = em->ground_y + DOT_Y( 4.0f ) ;	/* above it by more than a frame of their gravity: neither their own routine nor the restart of it a new hit makes lands them while held */
	return 1 ;
}

/*--------------------------------------------------------------*/
/* The light dive (j236LK) drags an opponent it hits in the air down with it: from the hit on they are kept where the
   hit found them to Akuma (kj_dx, kj_dy), and the dive hits them only once (its loop would hit them again on every pass,
   each time with the hit stop). When they reach the floor, or Akuma lands, they land into a hard knockdown, the way
   dm_buttobi_fly (pl_dm.c) lands a fighter that cannot recover. Their speed is kept at 0 under their own gravity, so their
   own routine moves them nowhere whichever of the two runs first, and if the dive stops (Akuma is hit) they fall from
   there. A guarded hit and a hit on a grounded opponent are not dragged.
   While dragged they are eased, a third of the way a frame but at most KJ_EASE_MAX, from where the hit found them to under his extended foot
   (the sole as sprite 279 draws it: KJ_FOOT_X ahead of him, its bottom KJ_FOOT_TOP above his feet, 3 dots under them;
   the attack box, hit_1e 79, stops short of the toe),
   centred under it by the lying pose's first body box that is set (Ryu's is its second) (its middle under the foot's, its top KJ_PRESS into the foot;
   kj_target), or with no box their feet KJ_FOOT_Y under his (Ryu's lying 374 is 32 dots tall), lying on
   their back (Char_Damage 31, the pose every character lies in, drawn from the floor as here) and shaken as a hit's stop
   shakes them (kj_shake, a dot at a time), the sense of the foot hurting them; their own switch to another pose
   (timer0) is held off. The flat knock-back (Char_Damage 18) is drawn about 40 dots higher, so the two cannot loop. */
#define	KJ_FOOT_X		DOT_X( 41.0f )
#define	KJ_FOOT_Y		DOT_Y( 32.0f )
#define	KJ_FOOT_TOP		DOT_Y( -3.0f )
#define	KJ_PRESS		DOT_Y( 3.0f )
#define	KJ_LIE_OFS		11	/* dots: the lying body's drawn middle from its origin, toward the way it faces (Ryu's 374:
							   origin 79 of 136 wide), where its body box is centred on the origin */
#define	KJ_POSE			31

static const Sint8 kj_shake[4] = { 0, -1, -2, -1 } ;
#define	KJ_EASE_MAX		10.0f	/* dots a frame, either way */

static Float kj_ease( Float now, Float to, Float max )
{
	Float d = ( to - now ) / 3.0f ;

	if( d > max ) d = max ;
	if( d < -max ) d = -max ;
	return now + d ;
}

/* where the dragged opponent's position goes to Akuma's, in their lying pose: the middle of its first body box that is
   set under the middle of the foot, the box's top pressed into it */
static void kj_target( PLAYER_WORK *pl_w, PLAYER_WORK *em, Float *tx, Float *ty )
{
	Float fx = pl_w->pl_dir ? KJ_FOOT_X : -KJ_FOOT_X ;
	FRAME_BOX *fb = em->frame_box ;
	Uint16 no = 0 ;
	HIT_BOX *b ;
	Float bx ;

	bx = DOT_X( -KJ_LIE_OFS ) ;	/* a box's x: negative toward the way it faces */
	if( em->disp_dir & 1 ) bx = -bx ;
	*tx = fx - bx ;
	*ty = -KJ_FOOT_Y ;
	if( fb ){
		no = fb->body_box0 & BOX_MASK ;
		if( !no ) no = fb->body_box1 & BOX_MASK ;
		if( !no ) no = fb->body_box2 & BOX_MASK ;
		if( !no ) no = fb->body_box3 & BOX_MASK ;
	}
	if( !no || !em->hit_box_tbl ) return ;
	b = &em->hit_box_tbl[no] ;
	bx = DOT_X( b->x - KJ_LIE_OFS ) ;
	if( em->disp_dir & 1 ) bx = -bx ;	/* as box_pos_get (em_ck.c) reads it */
	*tx = fx - bx ;
	*ty = KJ_FOOT_TOP + KJ_PRESS - DOT_Y( -b->y + b->h ) ;
}

static void kuujin_drag( PLAYER_WORK *pl_w, PL1E_LOCAL_W *lw )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float tx, ty ;

	if( pl_w->atck_level || !( pl_w->hit_flag & HR_HIT ) || lw->kj_drag == 2 ) return ;
	if( lw->kj_drag == 3 ){
		pl_w->cg_flag1 = 0 ;	/* they were dragged down: the dive does not hit them again on the floor */
		return ;
	}
	if( !lw->kj_drag && ( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) ){
		lw->kj_drag = 2 ;
		return ;
	}
	if( !pl1e_hold_ok( pl_w, em ) ){
		/* not in the air, knocked out, or another hit took them: they go their own way */
		if( lw->kj_drag == 1 ) pl_w->cg_flag1 = 0 ;
		lw->kj_drag = lw->kj_drag == 1 ? 3 : 2 ;
		return ;
	}
	if( !lw->kj_drag ){
		lw->kj_drag = 1 ;
		lw->kj_tm = 0 ;
		lw->kj_dx = em->pos.x - pl_w->pos.x ;
		lw->kj_dy = em->pos.y - pl_w->pos.y ;
	}
	pl_w->cg_flag1 = 0 ;	/* no new hit from the loop */
	em->timer0 = 0 ;
	if( em->char_no.b.grp != Char_Damage || em->char_no.b.no != KJ_POSE ) pl_char_set( em, Char_Damage, KJ_POSE ) ;
	kj_target( pl_w, em, &tx, &ty ) ;
	lw->kj_dx = kj_ease( lw->kj_dx, tx, DOT_X( KJ_EASE_MAX ) ) ;
	lw->kj_dy = kj_ease( lw->kj_dy, ty, DOT_Y( KJ_EASE_MAX ) ) ;
	if( !pl1e_hold_em( pl_w, em, lw->kj_dx, lw->kj_dy ) && pl_w->pos.y > pl_w->ground_y ){
		em->pos.x += DOT_X( kj_shake[lw->kj_tm & 3] ) ;	/* set anew from Akuma every frame: the shake does not add up */
		lw->kj_tm ++ ;
		return ;
	}
	/* the floor: down hard (dm_buttobi_down) */
	lw->kj_drag = 3 ;
	em->pos.y = em->ground_y ;
	em->acc.y = 0.0f ;
	em->ukemi_flag = 0 ;
	em->routine_2 = 2 ;
	em->pl_stance = STANCE_DOWN ;
	land_se_req( em ) ;
	land_dust_set( &em->pos, em->pl_no ) ;
	pl_char_set( em, Char_Damage, 26 ) ;
}

/*--------------------------------------------------------------*/
static void kuujin_end( PLAYER_WORK *pl_w )
{
	if( ( pl_w->atck_level && ( pl_char_move( pl_w ) < 0 || pl_char_move( pl_w ) < 0 ) ) || pl_char_move( pl_w ) < 0 ){
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_stand_ret( pl_w ) ;
		return ;
	}
	if( !pl_w->atck_level && !( pl_w->hit_flag & HR_HIT ) && pl_jump_ck( pl_w ) ) return ;
	cg_hit( pl_w ) ;
}

/*==============================================================*/
/*			A pose held for 60 frames							*/
/*==============================================================*/
static void sp_chouhatsu( PLAYER_WORK *pl_w )
{
	if( !pl_w->routine_2 ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Extra, 6 ) ;
		pl_w->timer0 = 60 ;
	} else {
		if( -- pl_w->timer0 <= 0 ){
			pl_stand_ret( pl_w ) ;
			return ;
		}
		pl_char_move( pl_w ) ;
	}
}

static void snapback_init( PLAYER_WORK *pl_w );
static void snapback_move( PLAYER_WORK *pl_w );

/*==============================================================*/
/*			Steps forward on the animation's marks, with an		*/
/*			effect at cg_type									*/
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
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_w->atck_no = pl1e_at_snapback ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Extra, 11 ) ;
}

/*--------------------------------------------------------------*/
static void snapback_move( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;
	Float spd ;

	if( pl_char_move( pl_w ) < 0 ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	if( pl_w->cg_type < 0 ){
		pl_w->cg_type = 0 ;
		ofs.x = DOT_X( 23.0f ) ;
		ofs.y = DOT_Y( 95.0f ) ;
		pl_snap_flash( pl_w, &ofs ) ;
	}
	if( pl_w->cg_prm ){
		spd = pl_w->pl_dir ? DOT_X( 2.0f ) : -DOT_X( 2.0f ) ;
		pl_w->pos.x += spd ;
	}
}

/*==============================================================*/
/*			A new hit on each of the animation's marks			*/
/*==============================================================*/
static void gou_rasen_hit( PLAYER_WORK *pl_w )
{
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		pl_w->atck_no = pl1e_at_gou_rasen ;
		if( PL1E_LW( pl_w )->rs_air ) pl_w->atck_no = pl1e_at_gou_rasen_air ;	/* the air version's stronger hits */
		HIT_RESET( pl_w ) ;
	}
}

static void gou_rasen_init( PLAYER_WORK *pl_w );
static void gou_rasen_wait( PLAYER_WORK *pl_w );
static void gou_rasen_rise( PLAYER_WORK *pl_w );
static void gou_rasen_last( PLAYER_WORK *pl_w );
static void gou_rasen_fall( PLAYER_WORK *pl_w );
static void gou_rasen_land( PLAYER_WORK *pl_w );

/*--------------------------------------------------------------*/
/* The air Gou Rasen (rs_air): he keeps the speed and the gravity of his jump through the wind-up and the hits, and stops
   on the floor. Landing in the wind-up makes it the ground version (the rise from the floor); landing in the hits ends
   them there (gou_rasen_rise). */
static void gou_rasen_air_move( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = PL1E_LW( pl_w ) ;

	if( !lw->rs_air ) return ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y > pl_w->ground_y ) return ;
	pl_w->pos.y = pl_w->ground_y ;
	if( pl_w->routine_2 != 1 ) return ;
	lw->rs_air = 0 ;
	pl_w->spd.x = pl_w->spd.y = 0.0f ;
	pl_w->acc.x = pl_w->acc.y = 0.0f ;
	pl_w->pl_stance = STANCE_STAND ;
}

/* The air Gou Rasen holds an opponent it hits to him (pl1e_hold_em) from its first unguarded hit to its last, so they
   take every hit wherever his momentum carries them both; the floor stops them under him. A guard, a knock-out or
   another hit on them lets them go. */
static void gou_rasen_glue( PLAYER_WORK *pl_w )
{
	PL1E_LOCAL_W *lw = PL1E_LW( pl_w ) ;
	PLAYER_WORK *em = pl_w->target_w ;

	if( !lw->rs_air || lw->rs_glue == 2 ) return ;
	if( !lw->rs_glue && ( !( pl_w->hit_flag & HR_HIT ) || ( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) ) ) return ;
	if( !pl1e_hold_ok( pl_w, em ) ){
		if( lw->rs_glue ) lw->rs_glue = 2 ;
		return ;
	}
	if( !lw->rs_glue ){
		lw->rs_glue = 1 ;
		lw->rs_dx = em->pos.x - pl_w->pos.x ;
		lw->rs_dy = em->pos.y - pl_w->pos.y ;
	}
	pl1e_hold_em( pl_w, em, lw->rs_dx, lw->rs_dy ) ;
}

/*==============================================================*/
/*			A hyper combo: a rising uppercut with many hits		*/
/*==============================================================*/
static void sp_gou_rasen( PLAYER_WORK *pl_w )
{
	static void ( *gou_rasen_jmp[])( PLAYER_WORK *pl_w ) = {
		gou_rasen_init, gou_rasen_wait, gou_rasen_rise, gou_rasen_last, gou_rasen_fall, gou_rasen_land,
	} ;

	gou_rasen_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void gou_rasen_init( PLAYER_WORK *pl_w )
{
	if( pl_w->team_type == 6 ){
		pl_w->stop_move_flag = 0xff ;
		pl_w->stop_move_timer = 16 ;
	}
	pl_w->routine_2 ++ ;
	pl_dir_set( pl_w ) ;
	pl_sp_ef_set( pl_w ) ;
	pl_gauge_add( pl_w, 3 ) ;
	PL1E_LW( pl_w )->rs_air = pl_w->pl_stance == STANCE_AIR ;
	PL1E_LW( pl_w )->rs_glue = 0 ;
	PL1E_LW( pl_w )->fu_kind = PL1E_LW( pl_w )->fu_step = 0 ;	/* its last hit opens the follow-up (followup_window_ck) */
	if( !PL1E_LW( pl_w )->rs_air ) pl_w->pos.y = pl_w->ground_y ;
	pl_w->atck_no = pl1e_at_gou_rasen ;
	if( PL1E_LW( pl_w )->rs_air ) pl_w->atck_no = pl1e_at_gou_rasen_air ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Super, 10 ) ;
}

/*==============================================================*/
/*			Ofs is never set before it is added to, in the		*/
/*			arcade too											*/
/*==============================================================*/
static void gou_rasen_wait( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	gou_rasen_air_move( pl_w ) ;
	pl_w->stop_move_timer = ( pl_w->team_type == 6 ) ? 2 : 0 ;
	pl_char_move( pl_w ) ;
	if( pl_w->cg_type == 2 ){
		pl_w->routine_2 ++ ;
		pl_w->timer0 = 45 ;
		pl_w->timer1 = 0 ;
		if( !PL1E_LW( pl_w )->rs_air ){	/* in the air he keeps his momentum */
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_w->spd.y = DOT_Y( 8.0f ) ;
		}
		pl_air_set( pl_w ) ;
		pls1e_04_set( pl_w, 1 ) ;
		pl_w->stop_move_flag = 0 ;
		pl_w->stop_move_timer = 0 ;
		ofs.x += DOT_X( 20.0f ) ;
		ofs.y += DOT_Y( 40.0f ) ;
		pl_hyper_start( pl_w, &ofs, 1 ) ;
	}
}

/*==============================================================*/
/*			Rises for timer0 frames; timer1 counts the			*/
/*			frames that hit										*/
/*==============================================================*/
static void gou_rasen_rise( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	if( PL1E_LW( pl_w )->rs_air ){
		gou_rasen_air_move( pl_w ) ;
		if( pl_w->pos.y <= pl_w->ground_y ) pl_w->timer0 = 1 ;	/* landed: the hits end here */
	} else {
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
	}
	gou_rasen_glue( pl_w ) ;	/* before the next mark's HIT_RESET clears the hit it starts from */
	pl_char_move( pl_w ) ;
	gou_rasen_hit( pl_w ) ;
	if( pl_w->hit_flag ) pl_w->timer1 ++ ;
	if( -- pl_w->timer0 <= 0 ){
		pl_w->routine_2 ++ ;
		if( pl_w->timer1 ){
			pl_w->atck_no = pl1e_at_gou_rasen_last ;
			if( PL1E_LW( pl_w )->rs_air ) pl_w->atck_no = pl1e_at_gou_rasen_air_last ;
			HIT_RESET( pl_w ) ;
			pl_char_set( pl_w, Char_Super, 11 ) ;
		} else {
			pl_w->routine_2 ++ ;
			pl_char_set( pl_w, Char_Special, 5 ) ;
			pl_w->spd.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->acc.y = 0.0f ;
			pl_w->acc.y = -DOT_Y( 0.375f ) ;
		}
	}
}

/*==============================================================*/
/*			The last, strongest hit								*/
/*==============================================================*/
static void gou_rasen_last( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	if( !( pl_w->hit_flag & HR_HIT ) ) gou_rasen_glue( pl_w ) ;	/* held until the last hit lands, which sends them away */
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Special, 5 ) ;
		pl_w->spd.x = 0.0f ;
		pl_w->spd.y = 0.0f ;
		pl_w->acc.x = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_w->acc.y = -DOT_Y( 0.375f ) ;
	}
}

/*--------------------------------------------------------------*/
static void gou_rasen_fall( PLAYER_WORK *pl_w )
{
	pl_w->delay_timer = 2 ;
	pl_w->hyper_bg_tm = 5 ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_w->pos.y <= pl_w->ground_y ){
		pl_w->routine_2 ++ ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_char_set( pl_w, Char_Special, 7 ) ;
		pl_land_ef_set( pl_w ) ;
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
	} else pl_char_move( pl_w ) ;
}

/*--------------------------------------------------------------*/
static void gou_rasen_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_w->delay_flag = 0 ;
		pl_w->delay_timer = 0 ;
		pl_w->hyper_bg = 0 ;
		pl_w->hyper_bg_tm = 0 ;
		pl_stand_ret( pl_w ) ;
	}
}

static PLAYER_WORK *nml_catch_ck( PLAYER_WORK *pl_w );
static PLAYER_WORK *crouch_catch_ck( PLAYER_WORK *pl_w );
static PLAYER_WORK *jump_catch_ck( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Can a throw start?									*/
/****************************************************************/
PLAYER_WORK *pl1e_catch_ck( PLAYER_WORK *pl_w )
{
	static PLAYER_WORK *( *catch_ck_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_catch_ck, crouch_catch_ck, jump_catch_ck, nml_catch_ck,
	} ;

	return catch_ck_jmp[pl_w->pl_stance]( pl_w ) ;
}

/*==============================================================*/
static PLAYER_WORK *nml_catch_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( !( pl_w->dir = ( pl_w->atck_lever & ( KEY_FORWARD | KEY_BACK ) ) >> 10 ) ) return 0 ;
	if( pl_w->atck_pk == 0 && pl_w->atck_level == 1 ){
		if( ( em = pl_catch_ck( pl_w ) ) ){
			pl_w->catch_no = 1 ;
			return em ;
		}
		return 0 ;
	}
	if( pl_w->atck_pk == 1 && pl_w->atck_level == 1 ){
		if( ( em = pl_catch_ck( pl_w ) ) ){
			pl_w->catch_no = 0 ;
			return em ;
		}
		return 0 ;
	}
	return 0 ;
}

/*==============================================================*/
static PLAYER_WORK *crouch_catch_ck( PLAYER_WORK *pl_w )
{
	return 0 ;
}

/*==============================================================*/
static PLAYER_WORK *jump_catch_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( !( pl_w->dir = ( pl_w->atck_lever & ( KEY_FORWARD | KEY_BACK ) ) >> 10 ) ) return 0 ;
	if( pl_w->atck_pk == 0 && pl_w->atck_level == 1 && pl_w->pos.y > DOT_Y( 64.0f ) ){
		if( ( em = pl_catch_ck( pl_w ) ) ){
			pl_w->catch_no = 3 ;
			return em ;
		}
		return 0 ;
	}
	return 0 ;
}

static void nml_k_set( PLAYER_WORK *pl_w );
static void nml_p_set( PLAYER_WORK *pl_w );
static void jump_k_set( PLAYER_WORK *pl_w );
static void catch_com_set( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Start the throw that pl1e_catch_ck or				*/
/*			catch_com_ck chose									*/
/****************************************************************/
void	pl1e_catch_set( PLAYER_WORK *pl_w )
{
	static void ( *catch_set_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_k_set, nml_p_set, nml_p_set, jump_k_set, catch_com_set,
	} ;

	catch_set_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

/*==============================================================*/
static void nml_k_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	pl_w->pl_dir ^= 1 ;
	pl_w->disp_dir = pl_w->pl_dir ;
	if( !( pl_w->dir & 2 ) ){
		pl_w->pl_dir ^= 1 ;
		pl_w->disp_dir = pl_w->pl_dir ;
	}
	scr_excep_set( pl_w, 5, 5 ) ;
	ofs.x = -DOT_X( 50.0f ) ;
	ofs.y = DOT_Y( 74.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	catch_gauge_add( pl_w ) ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Catch, 0 ) ;
}

/*==============================================================*/
static void nml_p_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	pl_w->pl_dir ^= 1 ;
	pl_w->disp_dir = pl_w->pl_dir ;
	if( !( pl_w->dir & 2 ) ){
		pl_w->pl_dir ^= 1 ;
		pl_w->disp_dir = pl_w->pl_dir ;
	}
	scr_excep_set( pl_w, 5, 5 ) ;
	ofs.x = -DOT_X( 50.0f ) ;
	ofs.y = DOT_Y( 74.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	catch_gauge_add( pl_w ) ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Catch, 1 ) ;
}

/*==============================================================*/
static void jump_k_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	scr_excep_set( pl_w, 5, 5 ) ;
	ofs.x = -DOT_X( 50.0f ) ;
	ofs.y = DOT_Y( 74.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	catch_gauge_add( pl_w ) ;
	pl_w->routine_2 = 0 ;
	pl_char_set( pl_w, Char_Catch, 4 ) ;
}

/*==============================================================*/
static void catch_com_set( PLAYER_WORK *pl_w )
{
	VEC3 ofs ;

	scr_excep_set( pl_w, 5, 5 ) ;
	ofs.x = -DOT_X( 50.0f ) ;
	ofs.y = DOT_Y( 74.0f ) ;
	nage_hit_set( pl_w, &ofs ) ;
	pl_w->hit_stop = 10 ;
	pl_gauge_add( pl_w, 8 ) ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Catch, 6 ) ;
}

static void nml_k_catch( PLAYER_WORK *pl_w );
static void nml_p_catch( PLAYER_WORK *pl_w );
static void jump_k_catch( PLAYER_WORK *pl_w );
static void catch_com_throw( PLAYER_WORK *pl_w );

/****************************************************************/
/*			A throw in progress									*/
/****************************************************************/
void	pl1e_catch( PLAYER_WORK *pl_w )
{
	static void ( *catch_jmp[])( PLAYER_WORK *pl_w ) = {
		nml_k_catch, nml_p_catch, nml_p_catch, jump_k_catch, catch_com_throw,
	} ;

	pl_w->catch_flag = 1 ;
	catch_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

/*==============================================================*/
static void nml_k_catch( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_stance = STANCE_AIR ;
		SCR_EXCEP_SET ;
		em->atck_no = pl1e_at_throw_k ;
		em->pl_dir = pl_w->pl_dir ;
	}
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
static void nml_p_catch( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_stance = STANCE_AIR ;
		SCR_EXCEP_SET ;
		em->atck_no = pl1e_at_throw_p ;
		em->pl_dir = pl_w->pl_dir ;
	}
	if( pl_char_move( pl_w ) < 0 ) pl_stand_ret( pl_w ) ;
}

/*==============================================================*/
/*			The air throw: Akuma lands with the opponent,		*/
/*			then throws											*/
/*==============================================================*/
static void jump_k_catch( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	VEC3 pos ;

	if( !pl_w->routine_2 ){
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
		pl_char_move( pl_w ) ;
		if( pl_w->pos.y <= pl_w->ground_y ){
			pl_w->routine_2 ++ ;
			pl_w->pos.y = pl_w->ground_y ;
			pos.x = pl_w->pos.x ;
			pos.y = pl_w->pos.y ;
			pos.z = pl_w->pos.z ;
			pos.x += pl_w->pl_dir ? DOT_X( 8.0f ) : -DOT_X( 8.0f ) ;
			land_dust_set( &pos, pl_w->catch_w->pl_no ) ;
			scr_work.quake_level = 2 ;
			scr_work.quake_flag = 1 ;
			catch_se_req( pl_w->catch_w ) ;
			pl_char_set( pl_w, Char_Catch, 5 ) ;
		}
	} else {
		if( pl_char_move( pl_w ) < 0 ){
			pl_stand_ret( pl_w ) ;
			return ;
		}
		if( pl_w->cg_type ){
			pl_w->cg_type = 0 ;
			em = pl_w->catch_w ;
			em->dm_hit_w = pl_w ;
			em->catch_type = 1 ;
			em->pl_stance = STANCE_AIR ;
			SCR_EXCEP_SET ;
			em->atck_no = pl1e_at_air_throw ;
			em->pl_dir = pl_w->pl_dir ;
		}
	}
}

/*==============================================================*/
/*			Jigoku Guruma: a hop forward with the opponent		*/
/*==============================================================*/
static void catch_com_throw( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;

	if( !pl_w->routine_2 ){
		pl_w->routine_2 ++ ;
		pl_w->spd.x = pl_w->pl_dir ? -7.5f : 7.5f ;
		pl_w->acc.x = 0.0f ;
		pl_w->spd.y = DOT_Y( 2.0f ) ;
		pl_w->acc.y = -DOT_Y( 0.125f ) ;
	}
	if( pl_char_move( pl_w ) < 0 ){
		pl_stand_ret( pl_w ) ;
		return ;
	}
	if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
		em = pl_w->catch_w ;
		em->dm_hit_w = pl_w ;
		em->catch_type = 1 ;
		em->pl_stance = STANCE_AIR ;
		SCR_EXCEP_SET ;
		em->atck_no = pl1e_at_guruma ;
		em->pl_dir = pl_w->pl_dir ;
	}
	if( !pl_w->cg_prm ){
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_w->pos.y += pl_w->spd.y ;
		pl_w->spd.y += pl_w->acc.y ;
		if( pl_w->pos.y <= pl_w->ground_y ){
			pl_w->pos.y = pl_w->ground_y ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.y = 0.0f ;
		}
	}
}

static void hold( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Holding the opponent								*/
/****************************************************************/
void	pl1e_hold( PLAYER_WORK *pl_w )
{
	static void ( *hold_jmp[])( PLAYER_WORK *pl_w ) = {
		hold, hold, hold, hold, hold,
	} ;

	hold_jmp[pl_w->catch_no & CATCH_NO_MASK]( pl_w ) ;
}

/*==============================================================*/
static void hold( PLAYER_WORK *pl_w )
{
	catch_pos_set( pl_w->catch_w, pl_w ) ;
}

static int shungoku_delay_ck( PLAYER_WORK *pl_w );
static int gou_hadou_delay_ck( PLAYER_WORK *pl_w );
static int gou_shouryuu_delay_ck( PLAYER_WORK *pl_w );
static int gou_rasen_delay_ck( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Hyper combos entered during another move, done		*/
/*			when it ends										*/
/****************************************************************/
int pl1e_delay_ck( PLAYER_WORK *pl_w )
{
	if( shungoku_delay_ck( pl_w ) || gou_hadou_delay_ck( pl_w ) || gou_shouryuu_delay_ck( pl_w ) || gou_rasen_delay_ck( pl_w ) ) return 1 ;
	return 0 ;
}

/*==============================================================*/
static int shungoku_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_seq_ck( pl_w, com_shungoku, &pl_w->com_w8 ) ) return 0 ;
	if( *pl_w->gauge_level < 3 ) return 0 ;
	pl_w->delay_sp_type = 8 ;
	return 1 ;
}

/*==============================================================*/
static int gou_hadou_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_hadou, &pl_w->com_w4 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->delay_sp_type = 13 ;
	return 1 ;
}

/*==============================================================*/
static int gou_shouryuu_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_shouryuu, &pl_w->com_w9 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->delay_sp_type = 11 ;
	return 1 ;
}

/*==============================================================*/
static int gou_rasen_delay_ck( PLAYER_WORK *pl_w )
{
	if( !com_nml_ck( pl_w, com_gou_rasen, &pl_w->com_w12 ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->delay_sp_type = 17 ;
	return 1 ;
}

/****************************************************************/
/*			The moves done with a partner: a team hyper			*/
/*			combo, a combined hyper and an assist				*/
/****************************************************************/
void	pl1e_sp_unison( PLAYER_WORK *pl_w )
{
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl1e_sp_gou_hadou ;
		break ;
	case 1:
		pl_w->pl_sp_type = pl1e_sp_gou_shouryuu ;
		break ;
	case 2:
		pl_w->pl_sp_type = pl1e_sp_gou_rasen ;
		break ;
	}
	act_st_set( pl_w, N_SUPER ) ;
}

/****************************************************************/
void	pl1e_sp_gattai( PLAYER_WORK *pl_w )
{
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl1e_sp_gou_hadou ;
		break ;
	case 1:
		pl_w->pl_sp_type = pl1e_sp_gou_shouryuu ;
		break ;
	case 2:
		pl_w->pl_sp_type = pl1e_sp_gou_rasen ;
		break ;
	}
	act_st_set( pl_w, N_SUPER ) ;
}

/****************************************************************/
void	pl1e_sp_assist( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 = pl_w->routine_3 = pl_w->routine_1 = PL_NORM ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl1e_sp_hadou ;
		pl_w->atck_level = 1 ;
		break ;
	case 1:
		pl_w->pl_sp_type = pl1e_sp_shouryuu ;
		pl_w->atck_level = 1 ;
		break ;
	case 2:
		pl_w->pl_sp_type = pl1e_sp_tatsumaki ;
		pl_w->atck_level = 1 ;
		break ;
	}
	act_st_set( pl_w, N_SPECIAL ) ;
}

/****************************************************************/
void	pl1e_sp_zero( PLAYER_WORK *pl_w )
{
	pl_w->routine_2 = pl_w->routine_3 = pl_w->routine_1 = PL_NORM ;
	switch( pl_w->pl_personal ){
	case 0:
		pl_w->pl_sp_type = pl1e_sp_hadou ;
		pl_w->atck_level = 1 ;
		break ;
	case 1:
		pl_w->pl_sp_type = pl1e_sp_shouryuu ;
		pl_w->atck_level = 1 ;
		break ;
	case 2:
		pl_w->pl_sp_type = pl1e_sp_tatsumaki ;
		pl_w->atck_level = 1 ;
		break ;
	}
	act_st_set( pl_w, N_SPECIAL ) ;
}

static void t_kick_init( PLAYER_WORK *pl_w );
static void t_kick_move( PLAYER_WORK *pl_w );
static void t_kick_land( PLAYER_WORK *pl_w );

/****************************************************************/
/*			A kick that leaps off the wall						*/
/****************************************************************/
void	pl1e_t_kick( PLAYER_WORK *pl_w )
{
	static void ( *t_kick_jmp[])( PLAYER_WORK *pl_w ) = {
		t_kick_init, t_kick_move, t_kick_land,
	} ;

	t_kick_jmp[pl_w->routine_2]( pl_w ) ;
}

/*==============================================================*/
static void t_kick_init( PLAYER_WORK *pl_w )
{
	pl_color_set( pl_w, PC_DEFAULT ) ;
	pl_w->routine_2 ++ ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->spd.x = 30.0f ;
	if( !pl_w->pl_dir ) pl_w->spd.x = -pl_w->spd.x ;
	pl_w->acc.x = 0.0f ;
	pl_w->spd.y = DOT_Y( 2.0f ) ;
	pl_w->acc.y = -DOT_Y( 0.375f ) ;
	pl_w->atck_no = pl1e_at_t_kick ;
	HIT_RESET( pl_w ) ;
	pl_char_set( pl_w, Char_Extra, 8 ) ;
}

/*--------------------------------------------------------------*/
static void t_kick_move( PLAYER_WORK *pl_w )
{
	pl_char_move( pl_w ) ;
	pl_w->pos.x += pl_w->spd.x ;
	pl_w->spd.x += pl_w->acc.x ;
	pl_w->pos.y += pl_w->spd.y ;
	pl_w->spd.y += pl_w->acc.y ;
	if( pl_land_ck( pl_w ) ){
		pl_w->routine_2 ++ ;
		pl_char_set( pl_w, Char_Extra, 9 ) ;
	}
}

/*--------------------------------------------------------------*/
static void t_kick_land( PLAYER_WORK *pl_w )
{
	if( pl_char_move( pl_w ) < 0 ){
		pl_color_set( pl_w, PC_DEFAULT ) ;
		pl_stop_stand_ret( pl_w ) ;
	} else if( pl_w->cg_type ){
		pl_w->cg_type = 0 ;
	}
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "s_pl1e.c" End of File	*/
