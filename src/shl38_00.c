/* Captain Commando's effects (character 38's shot 00): the hits and shots of his moves, a
   kind of work for each, picked by type. */
#include "player.h"
#include "pl_char.h"
#include "pl38_def.h"

/* the effect's own work, from obj_flag */
typedef struct SHL38_00_LOCAL_W {
	Sint32	unk_00;
	Sint32	let_go;		/* 004: 1 once Commando cancelled Captain Corridor into a jump: the effect plays on alone, hitting nothing (corridor_owner_gone) */
	CHAR_NO	char_no;	/* 008: Captain Commando's animation when it was put out */
} SHL38_00_LOCAL_W;
#define SHL38_00_LW( w )	( ( SHL38_00_LOCAL_W * )&( w )->obj_flag )

static Float shl38_00_x_tbl[] = { -40.0f, -DOT_X( 88.0f ), -40.0f } ;

/* one step of the mark: its place from him, its draw order and animation */
typedef struct SHL38_00_MARK_STEP {
	Float	x, y;
	Sint16	sub_prio;
	Sint16	no;
} SHL38_00_MARK_STEP;

/* the marks' steps */
static SHL38_00_MARK_STEP shl38_00_mark_tbl[] = {
	{ 0.0f, 0.0f, 0, 0 },
	{ DOT_X( 29.0f ), DOT_Y( 52.0f ), -1, 1 },
	{ -DOT_X( 41.0f ), 0.0f, -1, 2 },
	{ 35.0f, DOT_Y( 117.0f ), -1, 3 },
	{ -35.0f, DOT_Y( 72.0f ), -1, 7 },
} ;

static void shl38_00_main( PLAYER_WORK *ew );

/****************************************************************/
PLAYER_WORK *Shl38_set( PLAYER_WORK *pl_w, Uint8 type, Uint8 b )
{
	PLAYER_WORK *ew ;

	if( ( ew = work_get( 0, CHAIN_SHL, LIST_TOP ) ) ){
		ew->jmp_addr = shl38_00_main ;
		ew->type = type ;
		ew->sub_type = b ;
		ew->master_w = pl_w ;
		ew->pl_type = pl_w->pl_type ;
		ew->ef_no = ew->type | 0x3800 ;
		SHL38_00_LW( ew )->char_no = pl_w->char_no ;
	}
	return ew ;
}

/****************************************************************/
PLAYER_WORK *Shl38_set2( PLAYER_WORK *w, Uint8 type, Uint8 b )
{
	PLAYER_WORK *ew ;

	if( ( ew = work_get( w, CHAIN_SHL, LIST_BEHIND ) ) ){
		ew->jmp_addr = shl38_00_main ;
		ew->type = type ;
		ew->sub_type = b ;
		ew->master_w = w->master_w ;
		ew->ef_w = w ;
		ew->ef_no = w->type | 0x3800 ;
		ew->pl_type = w->pl_type ;
		SHL38_00_LW( ew )->char_no = SHL38_00_LW( w )->char_no ;
		SHL38_00_LW( ew )->let_go = SHL38_00_LW( w )->let_go ;
	}
	return w ;
}

static void shl38_00_fire_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_corridor_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_corridor_side_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_mark_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_l_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_h_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t08_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_dust_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t11_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t12_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t13_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t14_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t15_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_h_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_l_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_stuck_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_wave_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_genity_up_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_hoover_flame_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_hoover_flame_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_main( PLAYER_WORK *ew )
{
	static void ( *shl38_00_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_fire_main, shl38_00_corridor_main, shl38_00_corridor_side_main, shl38_00_mark_main, shl38_00_fire_main, shl38_00_strike_l_main, shl38_00_strike_h_main,
		shl38_00_strike_x_main, shl38_00_t08_main, shl38_00_strike_x_shot_main,
		shl38_00_dust_main,
		shl38_00_t11_main,
		shl38_00_t12_main,
		shl38_00_t13_main,
		shl38_00_t14_main,
		shl38_00_t15_main,
		shl38_00_catch_h_main,
		shl38_00_catch_x_main,
		shl38_00_catch_l_main,
		shl38_00_fire_main, shl38_00_fire_main,
		shl38_00_catch_x_shot_main,
		shl38_00_fire_main,
		shl38_00_shuriken_main,
		shl38_00_shuriken_shot_main,
		shl38_00_shuriken_stuck_main,
		shl38_00_genity_up_main,
		shl38_00_hoover_flame_main,
		shl38_00_hoover_flame_shot_main,
		shl38_00_shuriken_wave_main,
		shl38_00_strike_x_main,	/* SHL38_HOOVER_ASSIST */
	} ;

	shl38_00_jmp[ew->type]( ew, ew->master_w ) ;
}

static void shl38_00_fire_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_fire_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_fire_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_fire_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_fire_init, shl38_00_fire_move, shl38_00_end, shl38_00_free,
	} ;

	if( SHL38_00_LW( ew )->char_no.w != pl_w->char_no.w ){
		Push_work( ew ) ;
		return ;
	}
	shl38_00_fire_jmp[ew->routine_0]( ew, pl_w ) ;
}

static Uint8 shl38_00_fire_atck[] = { 0x30, 0x4a, 0x33, 0x4c } ;

/*==============================================================*/
static void shl38_00_fire_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Uint8 atck ;
	Float s, c ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->atck_flag = HIT_SHOT ;
	ew->atck_flag = HIT_SHOT ;
	atck = shl38_00_fire_atck[( ew->type >> 1 ) + ew->atck_level] ;
	ew->atck_no = atck ;
	HIT_RESET( ew ) ;
	if( ew->type ){
		ew->spd.x = -DOT_X( 16.0f ) ;
		ew->spd.y = DOT_Y( 32.0f ) ;
		if( ew->type == 4 && ew->sub_type ){
			/* Captain Fire aimed down (air 214P, sub_type 1 LP and 2 HP): the flame turns with his body (fire_init,
			   s_pl38.c) about the point PL38_JDFIRE_PIVOT_Y dots up over his position, so its place, 16 dots ahead
			   and 32 up, is turned about that point by the same angle, forward-down: 1 dot ahead and 28.2 up (LP),
			   5.2 dots behind him and 28.6 up (HP). Its animations 39 and 40 are the straight one with the boxes
			   turned about the flame's own place (frame boxes 173 to 184), so the first box's nearest edge is 23
			   (LP) and 21.8 (HP) dots ahead of him, as the straight flame's is 22 */
			ew->rot[2] = ew->sub_type == 1 ? PL38_JDFIRE_L_ANG : PL38_JDFIRE_H_ANG ;
			s = nlSin( ew->rot[2] ) ;
			c = nlCos( ew->rot[2] ) ;
			ew->spd.x = -DOT_X( 16.0f * c + ( 32.0f - PL38_JDFIRE_PIVOT_Y ) * s ) ;
			ew->spd.y = DOT_Y( PL38_JDFIRE_PIVOT_Y - 16.0f * s + ( 32.0f - PL38_JDFIRE_PIVOT_Y ) * c ) ;
		}
		if( ew->disp_dir ) ew->spd.x = -ew->spd.x ;
	} else ew->spd.x = ew->spd.y = 0.0f ;
	if( ew->type == 4 && ew->sub_type ) pl_char_set( ew, 21, 38 + ew->sub_type ) ;
	else pl_char_set( ew, 21, ( ew->atck_level << 1 ) + 3 ) ;
	shl38_00_fire_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_fire_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x = pl_w->pos.x + ew->spd.x ;
	ew->pos.y = pl_w->pos.y + ew->spd.y ;
	ew->pos.z = pl_w->pos.z ;
	ew->prio = pl_w->prio ;
	ew->sub_prio = -1 ;
	if( pl_char_move( ew ) < 0 ) Push_work( ew ) ;
	else if( !ew->hit_box_no ) hit_work_set( ew ) ;
}

static void shl38_00_corridor_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_corridor_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			Whether a Captain Corridor effect ends: when Commando's	*/
/*			animation is no longer the one that put it out, as in	*/
/*			the stock game, unless he cancelled the move into a		*/
/*			jump or a super jump (pl_com.c cancel_rules): then it	*/
/*			plays on alone and hits nothing (let_go)				*/
/*==============================================================*/
static int corridor_owner_gone( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Uint8 act = pl_w->act_st ;

	if( SHL38_00_LW( ew )->char_no.w == pl_w->char_no.w || SHL38_00_LW( ew )->let_go ) return 0 ;
	if( act == N_JUMP || act == N_JUMP_AIR || act == N_SJUMP || act == N_SJUMP_AIR ){
		SHL38_00_LW( ew )->let_go = 1 ;
		return 0 ;
	}
	return 1 ;
}

/*==============================================================*/
static void shl38_00_corridor_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_corridor_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_corridor_init, shl38_00_corridor_move, shl38_00_end, shl38_00_free,
	} ;

	if( corridor_owner_gone( ew, pl_w ) ){
		Push_work( ew ) ;
		return ;
	}
	shl38_00_corridor_jmp[ew->routine_0]( ew, pl_w ) ;
}

static Float shl38_00_corridor_y[] = { 120.0f, DOT_Y( 119.0f ), DOT_Y( 111.0f ), DOT_Y( 111.0f ), DOT_Y( 111.0f ) } ;

/*==============================================================*/
static void shl38_00_corridor_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int no ;
	Sint16 x ;
	PLAYER_WORK *w ;

	if( !ew->sub_type ){
		Shl38_set2( ew, 1, 4 ) ;
		Shl38_set2( ew, 1, 3 ) ;
		Shl38_set2( ew, 1, 2 ) ;
		Shl38_set2( ew, 1, 1 ) ;
	}
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	x = shl38_00_x_tbl[( pl_w->pl_sp_type == 6 ) ? 2 : ew->atck_level] ;
	if( pl_w->disp_dir ) x = -x ;
	ew->pos.x = pl_w->pos.x + x ;
	ew->size_top = ew->size_bottom = ew->size_front = ew->size_back = 64 ;
	ew->atck_flag = HIT_SHOT | HIT_OWNER ;
	ew->dm_flag = 0 ;
	if( pl_w->pl_sp_type == 6 ) x = 64 ;
	else if( !ew->atck_level ) x = 49 ;
	else x = 78 ;
	ew->atck_no = x ;
	ew->hit_flag = ew->atck_attr = 0 ;
	ew->unk_1c4 = 0 ;
	vs_sys_w->atck_cnt[ew->pl_no] ++ ;
	if( ew->sub_type == 4 ) no = ew->atck_level * 8 + 11 ;
	else no = ew->atck_level * 8 + ew->sub_type + 9 ;
	pl_char_set( ew, 22, no ) ;
	if( !ew->sub_type ) w = pl_w ;
	else w = ew->work_prev ;
	ew->pos.y = w->pos.y + shl38_00_corridor_y[ew->sub_type] ;
	shl38_00_corridor_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_corridor_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->prio = pl_w->prio ;
	ew->sub_prio = -1 ;
	if( pl_char_move( ew ) < 0 ){
		Push_work( ew ) ;
		return ;
	}
	else if( !ew->sub_type && ew->cg_type ){
		ew->cg_type = 0 ;
		Shl38_set2( ew, 2, 0 ) ;
		Shl38_set2( ew, 2, 1 ) ;
	}
	if( !pl_w->hit_flag && !SHL38_00_LW( ew )->let_go ) hit_work_set( ew ) ;
	if( !scr_in_ck( ew ) ) ew->disp_flag = 0 ;
	else ew->disp_flag = 1 ;
}

static void shl38_00_corridor_side_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_corridor_side_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_corridor_side_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_corridor_side_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_corridor_side_init, shl38_00_corridor_side_move, shl38_00_end, shl38_00_free,
	} ;

	if( corridor_owner_gone( ew, pl_w ) ){
		Push_work( ew ) ;
		return ;
	}
	shl38_00_corridor_side_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_corridor_side_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Sint32 i ;
	Uint8 atck ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	if( !ew->atck_level ) atck = 72 ;
	else atck = 80 ;
	ew->atck_no = atck ;
	HIT_RESET( ew ) ;
	if( ew->sub_type ) ew->disp_dir ^= 1 ;
	if( pl_w->pl_sp_type == 6 ) i = 2 ;
	else i = ew->atck_level ;
	if( !pl_w->disp_dir ) ew->pos.x = pl_w->pos.x + shl38_00_x_tbl[i] ;
	else ew->pos.x = pl_w->pos.x - shl38_00_x_tbl[i] ;
	ew->pos.y = pl_w->pos.y ;
	pl_char_set( ew, 22, ( ew->atck_level << 1 ) + 21 ) ;
	shl38_00_corridor_side_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_corridor_side_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->prio = pl_w->prio ;
	ew->sub_prio = -1 ;
	if( pl_char_move( ew ) < 0 ) Push_work( ew ) ;
	else if( !SHL38_00_LW( ew )->let_go ) hit_work_set( ew ) ;
}

static void shl38_00_mark_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_mark_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_mark_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_mark_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_mark_init, shl38_00_mark_move, shl38_00_end, shl38_00_free,
	} ;

	if( SHL38_00_LW( ew )->char_no.w != pl_w->char_no.w ){
		Push_work( ew ) ;
		return ;
	}
	shl38_00_mark_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_mark_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->disp_flag = 0 ;
	ew->dir = 255 ;
	shl38_00_mark_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_mark_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x ;

	if( pl_w->cg_prm < 0 ){
		Push_work( ew ) ;
		return ;
	}
	else if( !pl_w->cg_prm ) return ;
	if( pl_w->cg_prm != ew->dir ){
		ew->dir = pl_w->cg_prm ;
		x = shl38_00_mark_tbl[ew->dir].x ;
		ew->spd.y = shl38_00_mark_tbl[ew->dir].y ;
		ew->sub_prio = shl38_00_mark_tbl[ew->dir].sub_prio ;
		ew->disp_flag = 1 ;
		pl_char_set( ew, 25, shl38_00_mark_tbl[ew->dir].no ) ;
		if( pl_w->disp_dir ) x = -x ;
		ew->spd.x = x ;
	}
	ew->disp_dir = pl_w->disp_dir ;
	ew->pos.x = pl_w->pos.x ;
	ew->pos.y = pl_w->pos.y ;
	ew->prio = pl_w->prio ;
	ew->pos.x += ew->spd.x ;
	ew->pos.y += ew->spd.y ;
	pl_char_move( ew ) ;
}

static void shl38_00_strike_l_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_l_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/* Sho called in the air during a special move (sub_type 2, s_pl38.c:strike_call), as when Captain Kick is cut into 896LK:
   he comes in this many dots over the opponent (never higher than the top of the screen), already diving at
   STRIKE_L_CUT_SPD dots a frame, and moves from his first frame, so he reaches an opponent the move sent up before
   they land. From the top of the screen he took 40 frames, and the opponent of Captain Kick was up 30 */
#define STRIKE_L_CUT_HEIGHT	120.0f
#define STRIKE_L_CUT_SPD	4.0f

/*==============================================================*/
static void shl38_00_strike_l_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_strike_l_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_strike_l_init, shl38_00_strike_l_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;	/* no hyper or helper throw of his while it is out; team moves stay free */
	PL38_LW( pl_w )->strike_out = 3 ;	/* another Commando Strike may now be called (s_pl38.c strike_mode); 3, as pl38_main runs twice in a frame his act changes */
	shl38_00_strike_l_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_strike_l_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->dm_flag = HIT_ON | HIT_OBJ ;
	ew->atck_flag = HIT_ON | HIT_OBJ ;
	ew->size_top = ew->size_bottom = ew->size_front = ew->size_back = 64 ;
	ew->sub_prio = -8 ;
	ew->atck_no = pl38_at_strike_l ;
	HIT_RESET( ew ) ;
	ew->timer1 = pl_w->ground_y ;
	ew->pos.y = pl_w->ground_y + DOT_Y( 96.0f ) ;
	if( ( ew->disp_dir = pl_w->disp_dir ) ){
		ew->pos.x = pl_w->pos.x + DOT_X( 16.0f ) ;
		ew->spd.x = DOT_X( 4.0f ) ;
		ew->spd.y = 0.0f ;
	} else {
		ew->pos.x = pl_w->pos.x - DOT_X( 16.0f ) ;
		ew->spd.x = -DOT_X( 4.0f ) ;
		ew->spd.y = 0.0f ;
	}
	ew->acc.y = -DOT_Y( 0.375f ) ;
	/* The ground dive aims its slash (54 dots forward) at landing height.
	   Air Sho intercepts the opponent higher up when they jump. */
	{
		PLAYER_WORK *em = pl_w->target_w ;
		Float y = ew->sub_type ? scr_work.scr_top + DOT_Y( 16.0f ) : ew->pos.y, vy = 0.0f, aim ;
		int n = 0 ;

		if( ew->sub_type == 2 ){	/* cut into a special move: close over the opponent, already diving */
			if( em->pos.y + DOT_Y( STRIKE_L_CUT_HEIGHT ) < y ) y = em->pos.y + DOT_Y( STRIKE_L_CUT_HEIGHT ) ;
			vy = ew->spd.y = -DOT_Y( STRIKE_L_CUT_SPD ) ;
		}
		ew->pos.y = y ;
		while( y > ( ew->sub_type == 1 ? em->pos.y : pl_w->ground_y ) + DOT_Y( 36.0f ) && n < 120 ){
			y += vy ;
			vy += ew->acc.y ;
			n ++ ;
		}
		if( ew->sub_type ) ew->disp_dir = em->pos.x >= ew->pos.x ;
		aim = em->pos.x + ( ew->disp_dir ? -DOT_X( 54.0f ) : DOT_X( 54.0f ) ) ;
		ew->spd.x = ( aim - ew->pos.x ) / ( n ? n : 1 ) ;
		if( ew->sub_type == 1 ){
			if( ew->spd.x > DOT_X( 22.0f ) ) ew->spd.x = DOT_X( 22.0f ) ;
			if( ew->spd.x < -DOT_X( 22.0f ) ) ew->spd.x = -DOT_X( 22.0f ) ;
		} else if( !ew->sub_type ){
			if( ew->spd.x > DOT_X( 4.0f ) ) ew->spd.x = DOT_X( 4.0f ) ;
			if( ew->spd.x < -DOT_X( 4.0f ) ) ew->spd.x = -DOT_X( 4.0f ) ;
		}
	}
	ew->timer0 = 2 ;
	pl_char_set( ew, 21, 18 ) ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
}

/*==============================================================*/
/*			It leaves upward, drifting the way it faces			*/
/*==============================================================*/
static void shl38_00_strike_out_set( PLAYER_WORK *ew )
{
	Float spd ;

	ew->acc.x = 0.0f ;
	ew->acc.y = 0.0f ;
	spd = -DOT_X( 4.0f ) ;
	if( ew->disp_dir ) spd = DOT_X( 4.0f ) ;
	ew->spd.x = spd ;
	ew->spd.y = DOT_Y( 12.0f ) ;
	if( !ew->hit_box_no ) hit_work_set( ew ) ;
}

/*==============================================================*/
static void shl38_00_strike_l_hit( PLAYER_WORK *ew )
{
	ew->routine_1 = 3 ;
	pl_voice_req( ew->master_w, 1 ) ;
	pl_char_set( ew, 20, 3 ) ;
	catch_hitmark( ew ) ;
	shl38_00_strike_out_set( ew ) ;
}

static void shl38_00_strike_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*--------------------------------------------------------------*/
/* Test the slash centre against the target, not the height of the stage.
   Ground Sho starts five ticks earlier. The air dive retains its landing fallback. */
static int strike_l_in_range( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float dx, dy ;

	if( !ew->sub_type ) return ew->pos.y < pl_w->ground_y + DOT_Y( 90.0f ) ;
	if( em->pl_stance != STANCE_AIR )
		return ew->pos.y < pl_w->ground_y + DOT_Y( 72.0f ) ;
	dx = em->pos.x - ew->pos.x - ( ew->disp_dir ? DOT_X( 54.0f ) : -DOT_X( 54.0f ) ) ;
	dy = ew->pos.y - em->pos.y ;
	return dx > -DOT_X( 32.0f ) && dx < DOT_X( 32.0f ) && dy > -DOT_Y( 56.0f ) && dy < DOT_Y( 62.0f ) ;
}

static void shl38_00_strike_l_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	switch( ew->routine_1 ){
	case 0:
		if( ew->sub_type == 2 ){	/* already diving (STRIKE_L_CUT_SPD) */
			ew->pos.x += ew->spd.x ;
			ew->spd.x += ew->acc.x ;
			ew->pos.y += ew->spd.y ;
			ew->spd.y += ew->acc.y ;
		}
		pl_char_move( ew ) ;
		if( !ew->cg_type ) return ;
		ew->routine_2 = 0 ;
		ew->cg_type = 0 ;
		ew->routine_1 ++ ;
		ew->pos.x += ew->spd.x ;
		ew->spd.x += ew->acc.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y += ew->acc.y ;
		Shl38_set2( ew, 8, 0 ) ;
		pl_voice_req( pl_w, 27 ) ;
		break ;
	case 1:
		if( ew->hit_box_no ){
			shl38_00_strike_l_hit( ew ) ;
			return ;
		} else if( ew->hit_stop ){
			ew->hit_stop -- ;
			pl_frame_jump( ew ) ;
			break ;
		}
		if( ew->hit_flag && ew->timer0 ){
			ew->timer0 -- ;
			ew->atck_no = pl38_at_strike_l ;
			HIT_RESET( ew ) ;
		}
		pl_char_move( ew ) ;
		if( ew->sub_type == 1 && !ew->routine_2 && pl_w->target_w->pl_stance == STANCE_AIR ){
			PLAYER_WORK *em = pl_w->target_w ;
			Float dx = em->pos.x - ew->pos.x - ( ew->disp_dir ? DOT_X( 54.0f ) : -DOT_X( 54.0f ) ) ;
			ew->spd.x = dx * 0.25f ;
			if( ew->spd.x > DOT_X( 22.0f ) ) ew->spd.x = DOT_X( 22.0f ) ;
			if( ew->spd.x < -DOT_X( 22.0f ) ) ew->spd.x = -DOT_X( 22.0f ) ;
		}
		ew->pos.x += ew->spd.x ;
		ew->spd.x += ew->acc.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y += ew->acc.y ;
		if( !ew->routine_2 && strike_l_in_range( ew, pl_w ) ){
			ew->routine_2 ++ ;
			pl_char_set( ew, 21, 20 ) ;
			if( !ew->sub_type ) ew->cg_ctr += 5 ;	/* keep the old late reach against crouchers */
			pl_se_req( pl_w, 26 ) ;
		}
		if( pl_w->ground_y > ew->pos.y ){
			ew->routine_1 ++ ;
			pl_char_set( ew, 21, 21 ) ;
		}
		hit_work_set( ew ) ;
		break ;
	case 2:
		if( ew->hit_box_no ){
			shl38_00_strike_l_hit( ew ) ;
			break ;
		}
		pl_char_move( ew ) ;
		if( ew->cg_type ){
			ew->cg_type = 0 ;
			ew->routine_1 ++ ;
			shl38_00_strike_out_set( ew ) ;
			break ;
		}
		if( !ew->hit_box_no ) hit_work_set( ew ) ;
		break ;
	case 3:
		shl38_00_strike_out( ew, pl_w ) ;
		break ;
	}
}

/*==============================================================*/
static void shl38_00_strike_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->hit_stop ){
		ew->hit_stop -- ;
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( scr_in_ck( ew ) ) ew->disp_flag = 1 ;
	else shl38_00_end( ew, pl_w ) ;
}

static void shl38_00_strike_h_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_h_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/* Genity (Commando Strike with HK) */
#define STRIKE_H_FAST		1.5f			/* the ground version crosses the screen this many times as fast as the stock one */
#define STRIKE_H_AIR_START	DOT_Y( 32.0f )	/* the air version starts this far under the top of the screen (it began 36 dots over the opponent): his body is drawn 26 to 138 dots over his position (hit_38 100 and 157), so it comes in from the ceiling at once */

/*==============================================================*/
static void shl38_00_strike_h_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_strike_h_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_strike_h_init, shl38_00_strike_h_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;	/* no hyper or helper throw of his while it is out; team moves stay free */
	PL38_LW( pl_w )->strike_out = 3 ;	/* another Commando Strike may now be called (s_pl38.c strike_mode); 3, as pl38_main runs twice in a frame his act changes */
	shl38_00_strike_h_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_strike_h_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->dm_flag = HIT_ON | HIT_OBJ ;
	ew->atck_flag = HIT_ON | HIT_OBJ ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = ew->size_back = 64 ;
	ew->sub_prio = -8 ;
	ew->atck_no = pl38_at_strike_h ;
	HIT_RESET( ew ) ;
	ew->spd.x = 0.0f ;
	ew->spd.y = 0.0f ;
	ew->acc.x = 0.0f ;
	ew->acc.y = 0.0f ;
	ew->pos.y = pl_w->ground_y + DOT_Y( 128.0f ) ;
	if( pl_w->disp_dir ){
		ew->pos.x = scr_work.scr_left - DOT_X( 64.0f ) ;
		ew->spd.x = DOT_X( 10.0f ) ;
	} else {
		ew->pos.x = scr_work.scr_right + DOT_X( 64.0f ) ;
		ew->spd.x = -DOT_X( 10.0f ) ;
	}
	ew->spd.y = -15.0f ;
	ew->acc.y = DOT_Y( 0.25f ) ;
	/* called in the air (sub_type 1): Genity drops from the top of the screen, right above the opponent, and
	   dives straight down on him. His attack box is a band 104 to 126 dots over his position (hit_38 87) and his curve
	   is the edge version's (lowest about 101 dots under the start), so his curve starts 36 dots over the opponent's
	   feet, which brings the band down to his middle (50 dots up). Down to there he drops at his curve's first speed
	   (7 dots a frame), already spinning and attacking (routine_2 1, the curve's start in timer1), so he is seen
	   coming */
	if( ew->sub_type ){
		PLAYER_WORK *em = pl_w->target_w ;

		ew->pos.x = em->pos.x ;
		ew->timer1 = ( Sint16 )( em->pos.y + DOT_Y( 36.0f ) ) ;
		ew->pos.y = scr_work.scr_top - STRIKE_H_AIR_START ;
		if( ew->pos.y > ew->timer1 ) ew->routine_2 = 1 ;
		else ew->pos.y = ew->timer1 ;
		ew->spd.x = 0.0f ;
	} else {
		/* the ground version runs the stock path STRIKE_H_FAST times as fast: the same curve, so it hits where it did */
		ew->spd.x *= STRIKE_H_FAST ;
		ew->spd.y *= STRIKE_H_FAST ;
		ew->acc.y *= STRIKE_H_FAST * STRIKE_H_FAST ;
	}
	ew->timer0 = 2 ;
	pl_char_set( ew, 21, 22 ) ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_h_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int out ;

	if( ew->routine_1 != 0 ){
		shl38_00_strike_out( ew, pl_w ) ;
		return ;
	}
	if( ew->hit_box_no ){
		ew->routine_1 ++ ;
		pl_voice_req( pl_w, 1 ) ;
		pl_char_set( ew, 20, 9 ) ;
		catch_hitmark( ew ) ;
		shl38_00_strike_out_set( ew ) ;
		return ;
	} else if( ew->hit_stop ){
		ew->hit_stop -- ;
		hit_work_set( ew ) ;
		return ;
	}
	pl_char_move( ew ) ;	/* his spin, attacking on each of its frames */
	if( ew->routine_2 ){	/* the air version's drop to where his curve starts (strike_h_init), spinning */
		ew->pos.y += ew->spd.y ;
		if( ew->pos.y <= ew->timer1 ){
			ew->pos.y = ew->timer1 ;
			ew->routine_2 = 0 ;
		}
	} else {
		ew->pos.x += ew->spd.x ;
		ew->spd.x += ew->acc.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y += ew->acc.y ;
	}
	if( ew->timer0 && ew->cg_flag1 && ew->hit_flag ){
		ew->timer0 -- ;
		ew->atck_no = ew->cg_flag1 ;
		HIT_RESET( ew ) ;
		ew->cg_prm = 0 ;
	}
	out = 0 ;
	if( ew->sub_type ){	/* the air version leaves by the top, on his way up */
		if( ew->spd.y > 0.0f && ew->pos.y > scr_work.scr_top + DOT_Y( 64.0f ) ) out = 1 ;
	} else if( ew->disp_dir ){
		if( !( scr_work.scr_right + DOT_X( 64.0f ) > ew->pos.x ) ) out = 1 ;
	} else {
		if( !( ew->pos.x > scr_work.scr_left - DOT_X( 64.0f ) ) ) out = 1 ;
	}
	if( out ) shl38_00_end( ew, pl_w ) ;
	else hit_work_set( ew ) ;
}

static void shl38_00_strike_x_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/* the assist's Hoover: how far behind Commando he lands, how near the screen's edge at most, and the frames of his fall (256 dots at 16 a frame, and the one that takes him past the floor) */
#define HOOVER_ASSIST_BACK	DOT_X( 72.0f )
#define HOOVER_ASSIST_EDGE	DOT_X( 32.0f )
#define HOOVER_ASSIST_FALL	17.0f

/*==============================================================*/
static void shl38_00_strike_x_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_strike_x_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_strike_x_init, shl38_00_strike_x_move, shl38_00_end, shl38_00_free,
	} ;

	if( ew->type != SHL38_HOOVER_ASSIST ){	/* the assist's Hoover takes nothing from Commando's own calls */
		PL38_LW( pl_w )->shot_timer = 2 ;	/* no hyper or helper throw of his while it is out; team moves stay free */
		PL38_LW( pl_w )->strike_out = 3 ;	/* another Commando Strike may now be called (s_pl38.c strike_mode); 3, as pl38_main runs twice in a frame his act changes */
	}
	shl38_00_strike_x_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_strike_x_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int x ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->dm_flag = HIT_ON | HIT_OBJ ;
	ew->atck_flag = 0 ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = ew->size_back = 64 ;
	ew->sub_prio = -8 ;
	ew->atck_no = pl38_at_strike_x ;
	HIT_RESET( ew ) ;
	ew->spd.x = 0.0f ;
	ew->spd.y = 0.0f ;
	ew->acc.x = 0.0f ;
	ew->acc.y = 0.0f ;
	ew->pos.y = pl_w->ground_y + DOT_Y( 256.0f ) ;
	if( pl_w->disp_dir ){
		ew->pos.x = scr_work.scr_left - DOT_X( 32.0f ) ;
		x = 160 ;
	} else {
		ew->pos.x = scr_work.scr_right + DOT_X( 32.0f ) ;
		x = -160 ;
	}
	ew->spd.x = x >> 4 ;
	if( ew->type == SHL38_HOOVER_ASSIST ){	/* he lands behind Commando, on the screen */
		Float aim = pl_w->pos.x + ( pl_w->disp_dir ? -HOOVER_ASSIST_BACK : HOOVER_ASSIST_BACK ) ;

		if( aim < scr_work.scr_left + HOOVER_ASSIST_EDGE ) aim = scr_work.scr_left + HOOVER_ASSIST_EDGE ;
		if( aim > scr_work.scr_right - HOOVER_ASSIST_EDGE ) aim = scr_work.scr_right - HOOVER_ASSIST_EDGE ;
		ew->spd.x = ( aim - ew->pos.x ) / HOOVER_ASSIST_FALL ;
	}
	ew->spd.y = -DOT_Y( 16.0f ) ;
	ew->acc.x = 0.0f ;
	ew->acc.y = 0.0f ;
	ew->timer0 = 2 ;
	pl_char_set( ew, 21, 24 ) ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
}

static void shl38_00_strike_x_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_land( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_shot( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_shot_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_shot_miss( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_strike_x_move_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_strike_x_in, shl38_00_strike_x_land, shl38_00_strike_x_shot, shl38_00_strike_x_wait, shl38_00_strike_x_out,
		shl38_00_strike_x_hit, shl38_00_strike_x_shot_hit, shl38_00_strike_x_shot_miss, shl38_00_strike_x_end, shl38_00_strike_x_out,
	} ;

	shl38_00_strike_x_move_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_strike_x_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->hit_box_no ){
		shl38_00_strike_x_hit( ew, pl_w ) ;
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( pl_w->ground_y > ew->pos.y ){
		ew->routine_1 ++ ;
		ew->pos.y = pl_w->ground_y ;
		pl_char_move( ew ) ;
		pl_se_req( pl_w, 52 ) ;
	}
	hit_work_set( ew ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_land( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->hit_box_no ) shl38_00_strike_x_hit( ew, pl_w ) ;
	else {
		if( pl_char_move( ew ) < 0 ){
			ew->routine_1 ++ ;
			if( ew->type != SHL38_HOOVER_ASSIST ) ew->dm_flag = 0 ;	/* the assist's can still be struck while he fires */
			pl_char_set( ew, 21, 25 ) ;
		}
		hit_work_set( ew ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_shot( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->type == SHL38_HOOVER_ASSIST ){
		if( ew->hit_box_no ){
			shl38_00_strike_x_hit( ew, pl_w ) ;
			return ;
		}
		hit_work_set( ew ) ;
	}
	pl_char_move( ew ) ;
	if( ew->cg_type ){
		ew->routine_1 ++ ;
		/* the slow missile lives longer (STRIKE_X_HOME_LIFE, then 62 frames back): Hoover waits it out, as
		   the missile writes his routine when it ends */
		ew->timer0 = ew->sub_type ? 260 : 180 ;
		pl_se_req( pl_w, 75 ) ;
		if( !Shl38_set2( ew, 9, ew->sub_type ) ) ew->timer0 = 0 ;
		if( ew->type == SHL38_HOOVER_ASSIST ) PL38_LW( pl_w )->hoover_out = 1 ;	/* Commando may go */
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->type == SHL38_HOOVER_ASSIST ){	/* struck now, his missile ends too (shl38_00_strike_x_shot_move) */
		if( ew->hit_box_no ){
			shl38_00_strike_x_hit( ew, pl_w ) ;
			return ;
		}
		hit_work_set( ew ) ;
	}
	pl_char_move( ew ) ;
	if( -- ew->timer0 < 0 ){
		ew->routine_1 ++ ;
		pl_char_set( ew, 21, 30 ) ;
		shl38_00_strike_out_set( ew ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( scr_in_ck( ew ) ) ew->disp_flag = 1 ;
	else shl38_00_end( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->type == SHL38_HOOVER_ASSIST && ew->routine_1 < 3 ) PL38_LW( pl_w )->hoover_out = 1 ;	/* no missile comes: Commando need not wait */
	ew->routine_1 = 4 ;
	pl_char_set( ew, 21, 30 ) ;
	shl38_00_strike_out_set( ew ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_shot_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_1 = 8 ;
	pl_char_set( ew, 21, 28 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_shot_miss( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_1 = 8 ;
	pl_char_set( ew, 21, 29 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	pl_char_move( ew ) ;
	if( ew->cg_type ){
		ew->routine_1 ++ ;
		ew->cg_type = 0 ;
		shl38_00_strike_out_set( ew ) ;
	} else if( !ew->hit_box_no ) hit_work_set( ew ) ;
}

static void shl38_00_t08_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t08_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_t08_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t08_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t08_init, shl38_00_t08_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t08_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t08_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w ;
	Float x, spd, acc ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	w = ew->ef_w ;
	ew->pos.y = w->pos.y - DOT_Y( 25.0f ) ;
	x = DOT_X( 46.0f ) ;
	spd = DOT_X( 4.0f ) ;
	acc = -DOT_X( 0.25f ) ;
	if( ew->disp_dir ){
		spd = -DOT_X( 4.0f ) ;
		acc = DOT_X( 0.25f ) ;
		x = -DOT_X( 46.0f ) ;
	}
	ew->pos.x = w->pos.x + x ;
	ew->spd.x = spd ;
	ew->acc.x = acc ;
	ew->spd.y = DOT_Y( 2.0f ) ;
	ew->acc.y = -DOT_Y( 0.25f ) ;
	ew->timer0 = 40 ;
	pl_char_set( ew, 21, 19 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_t08_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int old, now ;

	pl_char_move( ew ) ;
	old = ew->spd.x ;
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	now = ew->spd.x ;
	if( ( old ^ now ) < 0 ){
		ew->spd.x = 0.0f ;
		ew->acc.x = 0.0f ;
	}
	if( -- ew->timer0 < 0 ){
		shl38_00_free( ew, pl_w ) ;
		return ;
	}
	if( ew->timer0 < 30 ){
		if( Sys->game_timer0 & 1 ) ew->disp_flag = 0 ;
		else ew->disp_flag = 1 ;
	}
}

static void shl38_00_strike_x_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_strike_x_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void strike_x_home( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/* Hoover's missile homes in on the opponent. Called with LK (sub_type 1, s_pl38.c:strike_wait_ck) it is slow and takes
   three hits to stop; called with HK (sub_type 0) it is fast, as the stock straight one (4 dots a frame, up to 8), and
   the first hit stops it */
#define STRIKE_X_HOME_DOTS	3.0f	/* the slow one's top speed along each axis, in dots a frame */
#define STRIKE_X_HOME_SPD	DOT_X( STRIKE_X_HOME_DOTS )
#define STRIKE_X_HOME_TURN	0.125f	/* how much the slow one turns toward him each frame, in dots a frame */
#define STRIKE_X_HOME_LIFE	180		/* frames before the slow one gives up, as if it had left the screen */
#define STRIKE_X_HOME_HITS	3		/* the hits the slow one takes from his attacks and shots before it is stopped */
#define STRIKE_X_FAST_DOTS	8.0f	/* the fast one's top speed along each axis */
#define STRIKE_X_FAST_TURN	0.375f	/* how much the fast one turns each frame */
#define STRIKE_X_FAST_LIFE	110		/* its frames before it gives up: Hoover waits 180, and it needs 62 more to end */

/*==============================================================*/
static void shl38_00_strike_x_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_strike_x_shot_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_strike_x_shot_init, shl38_00_strike_x_shot_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_strike_x_shot_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_strike_x_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int x ;
	PLAYER_WORK *w ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->dm_flag = HIT_ON | HIT_OBJ ;
	ew->atck_flag = HIT_ON | HIT_OBJ ;
	ew->size_top = 48 ;
	ew->size_bottom = 16 ;
	ew->size_front = 48 ;
	ew->size_back = 112 ;
	ew->sub_prio = -16 ;
	ew->atck_no = pl38_at_strike_x ;
	HIT_RESET( ew ) ;
	w = ew->ef_w ;
	ew->spd.y = 0.0f ;
	ew->acc.y = 0.0f ;
	ew->spd.x = -DOT_X( 4.0f ) ;
	ew->acc.x = -DOT_X( 0.25f ) ;
	ew->pos.y = w->pos.y + DOT_Y( 64.0f ) ;
	x = -0x180000 ;
	if( ( ew->disp_dir = w->disp_dir ) ){
		ew->spd.x = -ew->spd.x ;
		ew->acc.x = -ew->acc.x ;
		x = 0x180000 ;
	}
	ew->pos.x = w->pos.x + x * 1.6666666f / 65536.0f ;
	if( ew->sub_type ){	/* the slow homing missile (strike_x_home) */
		ew->spd.x = ew->disp_dir ? STRIKE_X_HOME_SPD : -STRIKE_X_HOME_SPD ;
		ew->acc.x = 0.0f ;
		ew->timer1 = STRIKE_X_HOME_LIFE ;
		ew->routine_2 = STRIKE_X_HOME_HITS ;
	} else ew->timer1 = STRIKE_X_FAST_LIFE ;	/* the fast one starts as the stock one and homes in too */
	pl_char_set( ew, 21, 26 ) ;
	Shl38_set2( ew, 14, 0 ) ;
	pl_voice_req( pl_w, 25 ) ;
}

/*==============================================================*/
/*			The missile steers toward the opponent each frame, at	*/
/*			most its top speed along each axis (the slow one's or	*/
/*			the fast one's), and faces the way it flies			*/
/*==============================================================*/
static void strike_x_home( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Float dx = em->pos.x - ew->pos.x ;
	Float dy = em->pos.y + DOT_Y( 56.0f ) - ew->pos.y ;	/* his middle */
	Float top = ew->sub_type ? STRIKE_X_HOME_DOTS : STRIKE_X_FAST_DOTS ;
	Float turn = ew->sub_type ? STRIKE_X_HOME_TURN : STRIKE_X_FAST_TURN ;

	ew->spd.x += dx > 0.0f ? DOT_X( turn ) : -DOT_X( turn ) ;
	ew->spd.y += dy > 0.0f ? DOT_Y( turn ) : -DOT_Y( turn ) ;
	if( ew->spd.x > DOT_X( top ) ) ew->spd.x = DOT_X( top ) ;
	if( ew->spd.x < -DOT_X( top ) ) ew->spd.x = -DOT_X( top ) ;
	if( ew->spd.y > DOT_Y( top ) ) ew->spd.y = DOT_Y( top ) ;
	if( ew->spd.y < -DOT_Y( top ) ) ew->spd.y = -DOT_Y( top ) ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->disp_dir = ew->spd.x >= 0.0f ;
	/* turned to point along its flight: the art points the way it faces (disp_dir), a positive rot[2] turns it
	   counterclockwise on screen and the draw code mirrors the turn with the facing (as shl03_00.c's diagonal
	   fireball), so the angle is the flight's above the horizontal, negated; in dots, so the turn matches the screen */
	ew->rot[2] = ( Uint16 )( nlAtan256( -ew->spd.y / 2.142857f, ( ew->spd.x >= 0.0f ? ew->spd.x : -ew->spd.x ) / 1.6666666f ) << 8 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_strike_x_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	int x ;
	Float spd, lim, stop ;
	VEC3 pos ;
	PLAYER_WORK *w ;

	if( ew->ef_w->type == SHL38_HOOVER_ASSIST && ew->ef_w->routine_1 != 3 ){	/* its Hoover was struck: it bursts where it is */
		ew->atck_flag = 0 ;
		if( !ew->routine_1 ){	/* not if it has hit already: only its rider is left, flying back */
			pos.x = ew->pos.x ;
			pos.y = ew->pos.y ;
			burst_set( pl_w, &pos, 1, 249 ) ;
			pl_se_req( pl_w, 73 ) ;
		}
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	if( !ew->routine_1 ){
		/* the slow missile takes STRIKE_X_HOME_HITS hits before one stops it */
		if( ew->sub_type && ew->hit_box_no && !ew->hit_flag && -- ew->routine_2 > 0 ) ew->hit_box_no = 0 ;
		if( ew->hit_flag || ew->hit_box_no ){
			w = ew->ef_w ;
			ew->routine_1 ++ ;
			ew->timer0 = 62 ;
			ew->rot[2] = 0 ;	/* the missile's turn (strike_x_home) ends with its flight */
			pl_char_set( ew, 21, 27 ) ;
			ew->spd.y = DOT_Y( 8.0f ) ;
			ew->acc.y = -DOT_Y( 0.25f ) ;
			x = -0x80000 ;
			if( w->disp_dir ) x = 0x80000 ;
			ew->spd.x = ( w->pos.x + x * 1.6666666f / 65536.0f - ew->pos.x ) / 64.0f ;
			ew->acc.x = 0.0f ;
			pos.x = -DOT_X( 32.0f ) ;
			if( ew->disp_dir ) pos.x = -pos.x ;
			pos.x += ew->pos.x ;
			pos.y = ew->pos.y ;
			burst_set( pl_w, &pos, 1, 249 ) ;
			pl_se_req( pl_w, 73 ) ;
			goto move ;
		} else {
			pl_char_move( ew ) ;
			strike_x_home( ew, pl_w ) ;
			ew->pos.x += ew->spd.x ;
			ew->spd.x += ew->acc.x ;
			ew->pos.y += ew->spd.y ;
			ew->spd.y += ew->acc.y ;
			spd = ew->spd.x ;
			stop = lim = DOT_X( 8.0f ) ;
			if( ew->acc.x ){
				if( ew->acc.x >= 0.0f ){
					spd = -spd ;
					stop = -DOT_X( 8.0f ) ;
				}
				if( spd >= lim ){
					ew->acc.x = 0.0f ;
					ew->spd.x = stop ;
				}
			}
			if( !scr_in_x_ck( ew ) || -- ew->timer1 <= 0 ){
				PLAYER_WORK *ef_w = ew->ef_w ;

				if( ef_w->routine_1 == 3 ) ef_w->routine_1 = 5 ;
				shl38_00_end( ew, pl_w ) ;
			} else hit_work_set( ew ) ;
			goto end ;
		}
	}
move:
	pl_char_move( ew ) ;
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( -- ew->timer0 <= 0 ){
		PLAYER_WORK *ef_w = ew->ef_w ;
		PLAYER_WORK *master_w = ew->master_w ;

		if( !ew->hit_box_no && ew->hit_flag && ew->em_w && master_w->target_w == ew->em_w && !( ew->hit_flag & HR_GUARD ) ){
			ef_w->routine_1 = 6 ;
			shl38_00_end( ew, pl_w ) ;
		} else {
			ef_w->routine_1 = 7 ;
			shl38_00_end( ew, pl_w ) ;
		}
	}
end:
	;
}

static void shl38_00_dust_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_dust_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_dust_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_dust_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_dust_init, shl38_00_dust_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_dust_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_dust_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x, spd ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->disp_flag = 0 ;
	ew->pos.y = pl_w->ground_y ;
	x = -DOT_X( 112.0f ) ;
	spd = -DOT_X( 44.0f ) ;
	if( !pl_w->disp_dir ){
		ew->pos.x = pl_w->pos.x + x ;
		ew->spd.x = spd ;
	} else {
		ew->pos.x = pl_w->pos.x - x ;
		ew->spd.x = DOT_X( 44.0f ) ;
	}
	ew->timer0 = 0 ;
	ew->timer1 = 2 ;
	ew->size_top = ew->size_bottom = 0 ;
	ew->size_front = ew->size_back = 48 ;
	shl38_00_dust_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_dust_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( scr_in_x_ck( ew ) ){
		if( -- ew->timer0 < 0 ){
			ew->timer0 = ew->timer1 ;
			land_dust_set( &ew->pos, -1 ) ;
		}
	} else shl38_00_end( ew, pl_w ) ;
}

static void shl38_00_t11_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t12_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t13_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_t11_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t11_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t11_free, shl38_00_t11_free, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t11_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t11_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Push_work( ew ) ;
}

/*==============================================================*/
static void shl38_00_t12_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t12_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t12_free, shl38_00_t12_free, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t12_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t12_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Push_work( ew ) ;
}

/*==============================================================*/
static void shl38_00_t13_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t13_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t13_free, shl38_00_t13_free, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t13_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t13_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Push_work( ew ) ;
}

static void shl38_00_t14_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t14_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_t14_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t14_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t14_init, shl38_00_t14_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t14_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t14_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	pl_char_set( ew, 21, 31 ) ;
	shl38_00_t14_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_t14_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;

	if( w->routine_0 >= 2 || w->char_no.b.grp != 21 || w->char_no.b.no != 26 ){
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	ew->pos.x = w->pos.x ;
	ew->pos.y = w->pos.y ;
	ew->disp_dir = w->disp_dir ;	/* the missile's facing and turn: its homing changes both */
	ew->rot[2] = w->rot[2] ;
	ew->prio = w->prio ;
	ew->sub_prio = w->sub_prio ;
	pl_char_move( ew ) ;
}

static void shl38_00_t15_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_t15_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_t15_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_t15_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_t15_init, shl38_00_t15_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_t15_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_t15_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	pl_char_set( ew, 15, 1 ) ;
	shl38_00_t15_move( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_t15_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( pl_w->routine_1 != 1 || SHL38_00_LW( ew )->char_no.w != pl_w->char_no.w || LO_BYTE( pl_w->cg_rival ) != 1 ){
		Push_work( ew ) ;
		return ;
	}
	ew->pos.x = pl_w->pos.x ;
	ew->pos.y = pl_w->pos.y ;
	ew->prio = pl_w->catch_w->prio ;
	ew->sub_prio = 8 ;
}

static void shl38_00_catch_h_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_h_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_catch_h_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_h_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_h_init, shl38_00_catch_h_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	shl38_00_catch_h_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_h_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x, spd ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->sub_prio = 8 ;
	ew->ef_w = pl_w->catch_w ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = ew->size_back = 64 ;
	ew->pos.y = DOT_Y( 480.0f ) ;
	x = 160.0f ;
	spd = -DOT_X( 2.0f ) ;
	if( ew->disp_dir ){
		x = -160.0f ;
		spd = DOT_X( 2.0f ) ;
	}
	ew->pos.x = pl_w->pos.x + x ;
	ew->spd.x = spd ;
	ew->spd.y = -60.0f ;
	ew->acc.y = 0.0f ;
	pl_char_set( ew, 20, 9 ) ;
}

static void shl38_00_catch_h_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_h_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_h_up( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*--------------------------------------------------------------*/
static void shl38_00_catch_h_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_h_move_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_h_in, shl38_00_catch_h_wait, shl38_00_catch_out, shl38_00_catch_h_up,
	} ;

	ew->prio = pl_w->prio ;
	shl38_00_catch_h_move_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_h_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( pl_w->ground_y > ew->pos.y ){
		ew->routine_1 ++ ;
		ew->pos.y = pl_w->pos.y ;
		ew->spd.x = 0.0f ;
		ew->spd.y = 0.0f ;
		ew->acc.x = 0.0f ;
		ew->acc.y = 0.0f ;
		pl_char_set( ew, 20, 14 ) ;
		pl_voice_req( pl_w, 26 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_h_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;
	Float spd ;

	if( w->routine_1 != PL_CAUGHT ){
		ew->routine_1 = 2 ;
		pl_char_set( ew, 20, 9 ) ;
		spd = DOT_X( 2.0f ) ;
		ew->spd.y = 60.0f ;
		ew->acc.y = 0.0f ;
		if( ew->disp_dir ) spd = -DOT_X( 2.0f ) ;
		ew->spd.x = spd ;
		shl38_00_catch_out( ew, pl_w ) ;
	} else {
		if( !w->catch_type || w->pos.y < DOT_Y( 128.0f ) ) return ;
		ew->routine_1 = 3 ;
		ew->pos.x = w->pos.x ;
		ew->atck_flag = HIT_ON | HIT_OBJ ;
		ew->dm_flag = 0 ;
		ew->atck_no = pl38_at_throw_prop ;
		HIT_RESET( ew ) ;
		ew->timer0 = 2 ;
		ew->spd.y = DOT_Y( 12.0f ) ;
		spd = -0.052083332f ;
		if( ew->disp_dir ) spd = 0.052083332f ;
		ew->spd.x = spd ;
		pl_char_set( ew, 20, 26 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_out( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( !scr_in_ck( ew ) ) shl38_00_end( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_h_up( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->hit_stop ) ew->hit_stop -- ;
	else {
		ew->pos.x += ew->spd.x ;
		ew->spd.x += ew->acc.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y += ew->acc.y ;
		pl_char_move( ew ) ;
		if( ew->timer0 && ew->hit_flag ){
			ew->timer0 -- ;
			ew->atck_no = pl38_at_throw_prop ;
			HIT_RESET( ew ) ;
		}
		if( scr_work.scr_top > ew->pos.y ) hit_work_set( ew ) ;
		else shl38_00_end( ew, pl_w ) ;
	}
}

static void shl38_00_catch_x_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_catch_x_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_x_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_x_init, shl38_00_catch_x_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	ew->prio = pl_w->prio ;
	shl38_00_catch_x_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_x_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x, spd ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->sub_prio = 8 ;
	ew->ef_w = pl_w->catch_w ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = 96 ;
	ew->size_back = 64 ;
	ew->pos.y = DOT_Y( 480.0f ) ;
	x = 160.0f ;
	spd = -DOT_X( 2.0f ) ;
	if( ew->disp_dir ){
		x = -160.0f ;
		spd = DOT_X( 2.0f ) ;
	}
	ew->pos.x = pl_w->pos.x + x ;
	ew->spd.x = spd ;
	ew->spd.y = -60.0f ;
	ew->acc.y = 0.0f ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
	pl_char_set( ew, 20, 15 ) ;
}

static void shl38_00_catch_x_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_shot( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_keep( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_x_move_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_x_in, shl38_00_catch_x_wait, shl38_00_catch_out, shl38_00_catch_x_shot, shl38_00_catch_x_keep, shl38_00_catch_x_end,
	} ;

	shl38_00_catch_x_move_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_x_in( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	if( pl_w->ground_y > ew->pos.y ){
		ew->routine_1 ++ ;
		ew->pos.y = pl_w->pos.y ;
		ew->spd.x = 0.0f ;
		ew->spd.y = 0.0f ;
		ew->acc.x = 0.0f ;
		ew->acc.y = 0.0f ;
		pl_char_set( ew, 20, 17 ) ;
		pl_voice_req( pl_w, 25 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_wait( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;
	Float spd ;

	if( w->routine_1 != PL_CAUGHT ){
		ew->routine_1 = 2 ;
		pl_char_set( ew, 20, 15 ) ;
		spd = DOT_X( 2.0f ) ;
		ew->spd.y = 60.0f ;
		ew->acc.y = 0.0f ;
		if( ew->disp_dir ) spd = -DOT_X( 2.0f ) ;
		ew->spd.x = spd ;
		shl38_00_catch_out( ew, pl_w ) ;
	} else {
		if( !w->catch_type || w->pos.y < DOT_Y( 192.0f ) ) return ;
		ew->routine_1 = 3 ;
		pl_char_set( ew, 20, 20 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_shot( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( pl_w->pos.y - pl_w->ground_y < DOT_Y( 96.0f ) ){
		ew->routine_1 ++ ;
		ew->timer0 = 60 ;
		pl_se_req( pl_w, 75 ) ;
		Shl38_set2( ew, 21, 0 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_keep( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( -- ew->timer0 < 0 ){
		ew->routine_1 ++ ;
		pl_char_set( ew, 20, 21 ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float spd ;

	if( pl_char_move( ew ) < 0 ){
		ew->routine_1 = 2 ;
		pl_char_set( ew, 20, 15 ) ;
		spd = DOT_X( 2.0f ) ;
		ew->spd.y = 60.0f ;
		ew->acc.y = 0.0f ;
		if( ew->disp_dir ) spd = -DOT_X( 2.0f ) ;
		ew->spd.x = spd ;
		shl38_00_catch_out( ew, pl_w ) ;
	}
}

static void shl38_00_catch_l_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_l_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_catch_l_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_l_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_l_init, shl38_00_catch_l_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	ew->prio = pl_w->prio ;
	shl38_00_catch_l_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_l_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->sub_prio = 8 ;
	ew->ef_w = pl_w->catch_w ;
	ew->size_top = 80 ;
	ew->size_bottom = 0 ;
	ew->size_front = 80 ;
	ew->size_back = 48 ;
	ew->pos.y = pl_w->ground_y ;
	ew->pos.x = pl_w->pos.x ;
	x = -DOT_X( 80.0f ) ;
	if( ew->disp_dir ) x = DOT_X( 80.0f ) ;
	ew->pos.x = pl_w->pos.x + x ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
	pl_char_set( ew, 20, 8 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_l_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( !ew->routine_1 ){
		if( pl_char_move( ew ) < 0 ){
			ew->routine_1 ++ ;
			ew->disp_dir ^= 1 ;
			ew->spd.x = DOT_X( 2.0f ) ;
			ew->spd.y = 60.0f ;
			pl_char_set( ew, 20, 3 ) ;
		}
	} else {
		ew->pos.x += ew->spd.x ;
		ew->spd.x += ew->acc.x ;
		ew->pos.y += ew->spd.y ;
		ew->spd.y += ew->acc.y ;
		if( !scr_in_ck( ew ) ) shl38_00_end( ew, pl_w ) ;
	}
}

static void shl38_00_catch_x_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_catch_x_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
static void shl38_00_catch_x_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_catch_x_shot_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_catch_x_shot_init, shl38_00_catch_x_shot_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_catch_x_shot_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_catch_x_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	pl_char_set( ew, 20, 25 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_catch_x_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;

	if( w->char_no.w == 0x1414 ){
		ew->pos.x = w->pos.x ;
		ew->pos.y = w->pos.y ;
		ew->prio = 0 ;
		if( pl_char_move( ew ) >= 0 ) return ;
	}
	shl38_00_end( ew, pl_w ) ;
}

/*==============================================================*/
/*			Common setup for Captain Commando's 22P helpers		*/
/*==============================================================*/
static void shl38_00_part_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
}

#define SHURIKEN_STARTUP		17		/* frames from Sho's first to the throw (10 before the user's word of 2026-12-15) */
#define SHURIKEN_JUMP_FRAMES	12		/* of them, his jump in from the rear edge; the rest is the throw pose */
#define SHURIKEN_JUMP_SPD	14.0f	/* the jump's first speed up, dots a frame: about 42 dots high */

static void shl38_00_shuriken_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			22LP: Sho throws from the rear corner or below		*/
/*			an airborne Commando. He throws a single		*/
/*			shuriken, then flips away off the screen			*/
/*==============================================================*/
static void shl38_00_shuriken_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_shuriken_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_shuriken_init, shl38_00_shuriken_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	PL38_LW( pl_w )->strike_out = 3 ;
	ew->prio = pl_w->prio ;
	shl38_00_shuriken_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
/* The rear edge of the current view, including when the camera scrolls. */
static Float squad_corner( PLAYER_WORK *pl_w )
{
	return pl_w->disp_dir ? scr_work.scr_left + DOT_X( 24.0f ) : scr_work.scr_right - DOT_X( 24.0f ) ;
}

static void shl38_00_shuriken_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;

	Float land ;

	shl38_00_part_init( ew, pl_w ) ;
	/* he jumps in from outside the rear edge of the screen (the user, 2026-12-15) and lands where he throws from:
	   the rear corner, or under Commando on an air call */
	land = ew->sub_type ? pl_w->pos.x : squad_corner( pl_w ) ;
	ew->pos.x = pl_w->disp_dir ? scr_work.scr_left - DOT_X( 48.0f ) : scr_work.scr_right + DOT_X( 48.0f ) ;
	ew->pos.y = pl_w->ground_y ;
	ew->pos.z = pl_w->pos.z ;
	ew->disp_dir = em->pos.x >= land ;
	ew->spd.x = ( land - ew->pos.x ) / SHURIKEN_JUMP_FRAMES ;
	ew->spd.y = DOT_Y( SHURIKEN_JUMP_SPD ) ;
	ew->acc.y = -DOT_Y( SHURIKEN_JUMP_SPD ) * 2.0f / ( SHURIKEN_JUMP_FRAMES - 1 ) ;
	ew->atck_flag = 0 ;
	ew->sub_prio = -8 ;
	ew->size_top = 80 ;
	ew->size_bottom = 0 ;
	ew->size_front = 80 ;
	ew->size_back = 48 ;
	ew->timer0 = SHURIKEN_STARTUP ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
	pl_char_set( ew, 20, 3 ) ;	/* his jump pose */
}

/*--------------------------------------------------------------*/
static void shl38_00_shuriken_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	switch( ew->routine_1 ){
	case 0:
		if( ew->timer0 > SHURIKEN_STARTUP - SHURIKEN_JUMP_FRAMES ){	/* the jump in */
			pl_char_move( ew ) ;
			ew->pos.x += ew->spd.x ;
			ew->pos.y += ew->spd.y ;
			ew->spd.y += ew->acc.y ;
			if( -- ew->timer0 == SHURIKEN_STARTUP - SHURIKEN_JUMP_FRAMES ){	/* landed: the throw pose */
				ew->pos.y = pl_w->ground_y ;
				ew->spd.x = ew->spd.y = ew->acc.y = 0.0f ;
				land_dust_set( &ew->pos, -1 ) ;
				pl_char_set( ew, 20, 8 ) ;
			}
			break ;
		}
		pl_char_move( ew ) ;
		/* called in the air, close to the opponent: the shuriken is on him a tick or two after it leaves the hand, so the
		   throw pose is the attack a defender sees (em_atck_out_ck, src/pl_act.c); with no atck_flag it strikes nothing */
		if( ew->sub_type ){
			ew->cg_atck_flag |= CG_ATCK_ON ;
			hit_work_set( ew ) ;
		}
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 ++ ;
			ew->timer0 = 5 ;
			pl_se_req( pl_w, 0x1b ) ;
			Shl38_set2( ew, 24, 0 ) ;
		}
		break ;
	case 1:
		pl_char_move( ew ) ;
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 ++ ;
			ew->disp_dir ^= 1 ;
			pl_char_set( ew, 20, 3 ) ;
			shl38_00_strike_out_set( ew ) ;
		}
		break ;
	case 2:
		shl38_00_strike_out( ew, pl_w ) ;
		break ;
	}
}

#define SHURIKEN_SPEED		12.0f	/* 9 before the user's word of 2026-12-15 ("speedup the projectile by 33%") */
#define SHURIKEN_SPIN_STEP	0x1000	/* one turn every 16 ticks */
#define SHURIKEN_LIFE		120
#define SHURIKEN_HOLD_TIME	40

static void shl38_00_shuriken_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			22LP shuriken projectile: aimed at the opponent,	*/
/*			holds a hit victim ~40f while 7 stuck shurikens		*/
/*			appear, then explodes into a soft knockdown			*/
/*==============================================================*/
static void shl38_00_shuriken_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_shuriken_shot_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_shuriken_shot_init, shl38_00_shuriken_shot_move, shl38_00_end, shl38_00_free,
	} ;

	if( ew->routine_0 < 2 ) PL38_LW( pl_w )->strike_out = 3 ;
	ew->prio = pl_w->prio ;
	shl38_00_shuriken_shot_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
/* The shuriken does not home (the user, 2026-12-14): it is aimed once, as it leaves Sho's hand, at the opponent's
   chest where he is then (lower when he crouches), and flies that straight line to the end. In dots, so the line is
   straight on the screen */
static void shuriken_aim( PLAYER_WORK *ew, PLAYER_WORK *em )
{
	VEC3 dir ;

	dir.x = ( em->pos.x - ew->pos.x ) / DOT_X( 1.0f ) ;
	dir.y = ( em->pos.y - ew->pos.y ) / DOT_Y( 1.0f ) + ( em->pl_stance == STANCE_CROUCH ? 32.0f : 48.0f ) ;
	dir.z = 0.0f ;
	if( nlUnitVector( &dir ) < 1.0f ){
		dir.x = ew->disp_dir ? 1.0f : -1.0f ;
		dir.y = 0.0f ;
	}
	ew->spd.x = DOT_X( dir.x * SHURIKEN_SPEED ) ;
	ew->spd.y = DOT_Y( dir.y * SHURIKEN_SPEED ) ;
}

static void shl38_00_shuriken_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;
	PLAYER_WORK *em = pl_w->target_w ;

	shl38_00_part_init( ew, pl_w ) ;
	ew->disp_dir = w->disp_dir ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->size_top = ew->size_bottom = ew->size_front = ew->size_back = 18 ;
	ew->sub_prio = -1 ;
	ew->atck_no = pl38_at_shuriken_hit ;
	HIT_RESET( ew ) ;
	ew->pos.x = w->pos.x + ( ew->disp_dir ? DOT_X( 32.0f ) : -DOT_X( 32.0f ) ) ;
	ew->pos.y = w->pos.y + DOT_Y( 52.0f ) ;
	ew->pos.z = w->pos.z ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->rot[2] = 0 ;
	ew->timer1 = 0 ;
	shuriken_aim( ew, em ) ;
	ew->timer0 = SHURIKEN_LIFE ;
	ew->be_flag = 0 ;
	pl_char_set( ew, 25, 8 ) ;
	Shl38_set2( ew, 29, 0 ) ;	/* the pressure wave ahead of it */
}

/*--------------------------------------------------------------*/
static void shl38_00_shuriken_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	VEC3 pos ;

	switch( ew->routine_1 ){
	case 0:
		if( ew->hit_flag ){
			em = ew->em_w ;
			if( ( ew->hit_flag & HR_GUARD ) || !em || em != pl_w->target_w || em->routine_1 != PL_DAMAGE || em->dm_no == 24 ){
				shl38_00_end( ew, pl_w ) ;
				return ;
			}
			ew->rot[2] = 0 ;
			ew->acc = em->pos ;
			ew->pos = em->pos ;
			ew->spd.x = ew->spd.y = 0.0f ;
			ew->disp_flag = 0 ;
			ew->atck_flag = ew->dm_flag = 0 ;
			ew->routine_1 = 1 ;
			ew->routine_2 = ( Uint8 )( Sys->play_timer & 7 ) ;
			ew->timer0 = SHURIKEN_HOLD_TIME ;
			ew->timer1 = 0 ;
			if( em->hit_stop < 2 ) em->hit_stop = 2 ;
			pl_char_set( em, Char_Damage, 16 ) ;
			return ;
		}
		if( ew->hit_box_no ){
			shl38_00_end( ew, pl_w ) ;
			return ;
		}
		ew->rot[2] = ( Uint16 )( ew->rot[2] + SHURIKEN_SPIN_STEP ) ;
		ew->pos.x += ew->spd.x ;
		ew->pos.y += ew->spd.y ;
		pl_char_move( ew ) ;
		/* Sho can throw from below the camera during a super jump. */
		if( !( ew->pos.y < scr_work.scr_bottom && ew->spd.y > 0.0f ? scr_in_x_ck( ew ) : scr_in_ck( ew ) ) ||
			ew->pos.y < pl_w->ground_y || -- ew->timer0 <= 0 ){
			shl38_00_end( ew, pl_w ) ;
			return ;
		}
		hit_work_set( ew ) ;
		break ;
	case 1:
		em = ew->em_w ;
		if( !em || em != pl_w->target_w || em->routine_1 != PL_DAMAGE || em->dm_no == 12 || em->dm_no == 24 ){
			shl38_00_end( ew, pl_w ) ;
			return ;
		}
		em->pos = ew->acc ;
		ew->pos = ew->acc ;
		if( ew->timer0 % 4 == 0 && ew->timer1 < 7 ){
			Shl38_set2( ew, 25, ( Uint8 )( ( ew->routine_2 + ew->timer1 * 3 ) & 7 ) ) ;
			ew->timer1 ++ ;
		}
		if( -- ew->timer0 > 0 ){
			if( em->hit_stop < 2 ) em->hit_stop = 2 ;
			if( em->char_no.b.grp != Char_Damage || em->char_no.b.no != 16 ) pl_char_set( em, Char_Damage, 16 ) ;
			return ;
		}
		em->hit_stop = 0 ;
		ew->disp_dir = em->pos.x >= pl_w->pos.x ;
		ew->pos.x = em->pos.x ;
		ew->pos.y = em->pos.y + DOT_Y( 48.0f ) ;
		ew->pos.z = em->pos.z ;
		pos = ew->pos ;
		burst_set( pl_w, &pos, 1, 0xf9 ) ;
		pl_se_req( pl_w, 73 ) ;
		ew->atck_no = pl38_at_shuriken_exp ;
		ew->atck_flag = HIT_ON | HIT_SHOT | HIT_OWN_DIR ;
		ew->dm_flag = 0 ;
		HIT_RESET( ew ) ;
		ew->size_top = ew->size_bottom = ew->size_front = ew->size_back = 56 ;
		pl_char_set( ew, 25, 9 ) ;
		pl_char_move( ew ) ;
		ew->routine_1 = 2 ;
		ew->timer0 = 4 ;
		hit_work_set( ew ) ;
		break ;
	case 2:
		if( ew->hit_flag || -- ew->timer0 <= 0 ){
			shl38_00_end( ew, pl_w ) ;
			return ;
		}
		pl_char_move( ew ) ;
		hit_work_set( ew ) ;
		break ;
	}
}

static Float shl38_00_shuriken_x_tbl[8] = {
	DOT_X( 13.0f ), -1.6666666f, DOT_X( 28.0f ), DOT_X( 2.0f ),
	DOT_X( 2.0f ), -DOT_X( 14.0f ), DOT_X( 14.0f ), -DOT_X( 22.0f ),
} ;
static Float shl38_00_shuriken_y_tbl[8] = {
	DOT_Y( 80.0f ), DOT_Y( 73.0f ), DOT_Y( 67.0f ), DOT_Y( 64.0f ),
	DOT_Y( 47.0f ), DOT_Y( 39.0f ), DOT_Y( 25.0f ), 30.0f,
} ;

static void shl38_00_shuriken_stuck_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_stuck_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			Stuck shuriken visual during 22LP's hold			*/
/*==============================================================*/
static void shl38_00_shuriken_stuck_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_shuriken_stuck_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_shuriken_stuck_init, shl38_00_shuriken_stuck_move, shl38_00_end, shl38_00_free,
	} ;

	ew->prio = pl_w->prio ;
	shl38_00_shuriken_stuck_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_shuriken_stuck_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;
	PLAYER_WORK *em ;
	Uint8 idx = ew->sub_type & 7 ;

	if( !w || w->routine_0 >= 2 || w->routine_1 != 1 || !( em = w->em_w ) ){
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	shl38_00_part_init( ew, pl_w ) ;
	ew->disp_dir = em->disp_dir ;
	ew->sub_prio = -1 ;
	ew->be_flag = 0 ;
	ew->pos.x = em->pos.x + ( ew->disp_dir ? -shl38_00_shuriken_x_tbl[idx] : shl38_00_shuriken_x_tbl[idx] ) ;
	ew->pos.y = em->pos.y + shl38_00_shuriken_y_tbl[idx] ;
	ew->pos.z = em->pos.z ;
	pl_char_set( ew, 25, 4 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_shuriken_stuck_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;
	PLAYER_WORK *em ;

	if( !w || w->routine_0 >= 2 || w->routine_1 != 1 || !( em = w->em_w ) ){
		ew->disp_flag = 0 ;
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	pl_char_move( ew ) ;
	if( ew->cg_type ){
		ew->cg_type = 0 ;
		hit_se_req( em, 4 ) ;
	}
}

static void shl38_00_shuriken_wave_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_shuriken_wave_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			22LP: the pressure wave the flying shuriken			*/
/*			pushes ahead of it (type 29, made by the shot).		*/
/*			It points along the flight while the star spins,	*/
/*			and goes when the shot hits, is guarded or ends		*/
/*==============================================================*/
static void shl38_00_shuriken_wave_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_shuriken_wave_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_shuriken_wave_init, shl38_00_shuriken_wave_move, shl38_00_end, shl38_00_free,
	} ;

	shl38_00_shuriken_wave_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
/* The shot runs before its wave each tick (Shl38_set2 puts the wave behind it in the list), so the wave reads the
   shot's place and speed of this tick. The art is a bow 21 dots ahead of its origin, facing left as the stock sprites:
   on the star's centre and turned as Hoover's missile is (strike_x_home), the bow sits just ahead of the blades */
static int shuriken_wave_follow( PLAYER_WORK *ew )
{
	PLAYER_WORK *w = ew->ef_w ;

	if( !w || w->type != 24 || w->routine_0 >= 2 || w->routine_1 ) return 0 ;
	ew->pos = w->pos ;
	ew->disp_dir = w->spd.x >= 0.0f ;
	ew->rot[2] = ( Uint16 )( nlAtan256( -w->spd.y / 2.142857f, ( w->spd.x >= 0.0f ? w->spd.x : -w->spd.x ) / 1.6666666f ) << 8 ) ;
	ew->prio = w->prio ;
	ew->sub_prio = w->sub_prio - 1 ;	/* in front of the star */
	return 1 ;
}

static void shl38_00_shuriken_wave_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	shl38_00_part_init( ew, pl_w ) ;
	ew->be_flag = 0 ;
	pl_char_set( ew, 25, 10 ) ;
	if( !shuriken_wave_follow( ew ) ){
		ew->disp_flag = 0 ;
		shl38_00_end( ew, pl_w ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl38_00_shuriken_wave_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( !shuriken_wave_follow( ew ) ){
		ew->disp_flag = 0 ;
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	pl_char_move( ew ) ;
}

#define GENITY_UP_WAIT		19
#define GENITY_ARC_FRAMES	37
#define GENITY_UP_RISE_SPD	DOT_Y( 8.0f )

static void shl38_00_genity_up_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_genity_up_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/* 22HP: Genity sweeps up from the rear corner, hitting air only. He comes in as he does in 236HK (the user,
   2026-12-15): from outside the rear edge, already spinning, and glides to the corner during the wait. */
static void shl38_00_genity_up_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_genity_up_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_genity_up_init, shl38_00_genity_up_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	PL38_LW( pl_w )->strike_out = 3 ;
	ew->prio = pl_w->prio ;
	shl38_00_genity_up_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_genity_up_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	shl38_00_part_init( ew, pl_w ) ;
	ew->pos.x = pl_w->disp_dir ? scr_work.scr_left - DOT_X( 64.0f ) : scr_work.scr_right + DOT_X( 64.0f ) ;
	ew->pos.y = scr_work.scr_bottom ;
	if( ew->pos.y < pl_w->ground_y ) ew->pos.y = pl_w->ground_y ;
	ew->disp_dir = pl_w->target_w->pos.x >= ew->pos.x ;
	ew->pos.z = pl_w->pos.z ;
	ew->dm_flag = HIT_ON | HIT_OBJ ;
	ew->atck_flag = 0 ;
	ew->sub_prio = -8 ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = ew->size_back = 64 ;
	ew->spd.x = ( squad_corner( pl_w ) - ew->pos.x ) / GENITY_UP_WAIT ;
	ew->spd.y = 0.0f ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->timer0 = GENITY_UP_WAIT ;
	ew->timer1 = 2 ;
	ew->atck_no = pl38_at_genity_up ;
	pl_voice_req( pl_w, 26 ) ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
	pl_char_set( ew, 20, 28 ) ;	/* the spin, from his first frame */
}

/*--------------------------------------------------------------*/
/* For a stationary target, x eases out and y accelerates quadratically.
   Recompute the remaining distance each tick to follow a moving jump. */
static void genity_arc( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;
	int left = ew->timer0 ;
	int step = GENITY_ARC_FRAMES - left ;
	Float top = em->pos.y - DOT_Y( 12.0f ) ;
	Float rise ;

	if( top < pl_w->ground_y + DOT_Y( 60.0f ) ) top = pl_w->ground_y + DOT_Y( 60.0f ) ;
	ew->pos.x += ( em->pos.x - ew->pos.x ) * 2.0f / ( left + 1 ) ;
	rise = ( top - ew->pos.y ) * ( 2 * step + 1 ) / ( left * ( GENITY_ARC_FRAMES + step ) ) ;
	if( rise < DOT_Y( 0.5f ) ) rise = DOT_Y( 0.5f ) ;
	ew->pos.y += rise ;
	ew->timer0 -- ;
}

static void shl38_00_genity_up_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( ew->routine_1 < 2 && ew->hit_box_no ){
		ew->routine_1 = 2 ;
		ew->atck_flag = ew->dm_flag = 0 ;
		pl_voice_req( pl_w, 1 ) ;
		pl_char_set( ew, 20, 9 ) ;
		catch_hitmark( ew ) ;
		shl38_00_strike_out_set( ew ) ;
		return ;
	}
	switch( ew->routine_1 ){
	case 0:
		if( -- ew->timer0 > 0 ){
			pl_char_move( ew ) ;
			ew->pos.x += ew->spd.x ;
			hit_work_set( ew ) ;
			break ;
		}
		ew->routine_1 = 1 ;
		ew->timer0 = GENITY_ARC_FRAMES ;
		ew->atck_no = pl38_at_genity_up ;
		HIT_RESET( ew ) ;
		/* fall through */
	case 1:
		if( ew->hit_stop ){
			ew->hit_stop -- ;
			hit_work_set( ew ) ;
			return ;
		}
		if( ew->hit_flag && ew->timer1 ){
			ew->timer1 -- ;
			ew->atck_no = pl38_at_genity_up ;
			HIT_RESET( ew ) ;
		}
		if( ew->timer0 ) genity_arc( ew, pl_w ) ;
		else ew->pos.y += GENITY_UP_RISE_SPD ;
		pl_char_move( ew ) ;
		ew->atck_flag = !ew->hit_flag && pl_w->target_w->pl_stance == STANCE_AIR &&
			pl_w->target_w->pos.y > pl_w->ground_y ? HIT_ON | HIT_OBJ : 0 ;
		if( scr_work.scr_top > ew->pos.y ) hit_work_set( ew ) ;
		else shl38_00_end( ew, pl_w ) ;
		break ;
	case 2:
		shl38_00_strike_out( ew, pl_w ) ;
		break ;
	}
}

static void shl38_00_hoover_flame_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_hoover_flame_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			22LP+HP: Hoover drops in beside Commando, aims up,	*/
/*			fires his flamethrower as an anti-air hit, and		*/
/*			jumps off the screen								*/
/*==============================================================*/
static void shl38_00_hoover_flame_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_hoover_flame_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_hoover_flame_init, shl38_00_hoover_flame_move, shl38_00_end, shl38_00_free,
	} ;

	PL38_LW( pl_w )->shot_timer = 2 ;
	PL38_LW( pl_w )->strike_out = 3 ;
	ew->prio = pl_w->prio ;
	shl38_00_hoover_flame_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_hoover_flame_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Float x = pl_w->pos.x + ( pl_w->disp_dir ? -DOT_X( 48.0f ) : DOT_X( 48.0f ) ) ;
	Float left = scr_work.scr_left + DOT_X( 32.0f ) ;
	Float right = scr_work.scr_right - DOT_X( 32.0f ) ;

	shl38_00_part_init( ew, pl_w ) ;
	if( x < left ) x = left ;
	if( x > right ) x = right ;
	ew->pos.x = x ;
	ew->pos.y = pl_w->ground_y + DOT_Y( 240.0f ) ;
	ew->pos.z = pl_w->pos.z ;
	ew->sub_prio = -8 ;
	ew->size_top = 128 ;
	ew->size_bottom = 0 ;
	ew->size_front = 96 ;
	ew->size_back = 64 ;
	ew->spd.x = 0.0f ;
	ew->spd.y = -DOT_Y( 24.0f ) ;
	ew->acc.x = ew->acc.y = 0.0f ;
	pl_shadow_set( ew ) ;
	ew->be_flag = 1 ;
	pl_char_set( ew, 20, 15 ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_hoover_flame_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	switch( ew->routine_1 ){
	case 0:
		ew->pos.y += ew->spd.y ;
		if( ew->pos.y <= pl_w->ground_y ){
			ew->pos.y = pl_w->ground_y ;
			ew->spd.y = 0.0f ;
			ew->routine_1 = 1 ;
			ew->timer0 = 3 ;
			land_dust_set( &ew->pos, -1 ) ;
			pl_voice_req( pl_w, 25 ) ;
			pl_char_set( ew, 20, 17 ) ;
		}
		break ;
	case 1:
		pl_char_move( ew ) ;
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 = 2 ;
			ew->timer0 = 3 ;
			pl_char_set( ew, 20, 20 ) ;
		}
		break ;
	case 2:
		pl_char_move( ew ) ;
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 = 3 ;
			ew->timer0 = 60 ;	/* fallback: 34 frames plus hitstop; the shot normally ends this pose */
			pl_se_req( pl_w, 75 ) ;
			if( !Shl38_set2( ew, 28, 0 ) ) ew->timer0 = 0 ;
		}
		break ;
	case 3:
		pl_char_move( ew ) ;
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 = 4 ;
			ew->timer0 = 10 ;
			pl_char_set( ew, 20, 21 ) ;
		}
		break ;
	case 4:
		pl_char_move( ew ) ;
		if( -- ew->timer0 <= 0 ){
			ew->routine_1 = 5 ;
			pl_char_set( ew, 20, 15 ) ;
			ew->spd.x = ew->disp_dir ? -DOT_X( 2.0f ) : DOT_X( 2.0f ) ;
			ew->spd.y = 60.0f ;
		}
		break ;
	case 5:
		shl38_00_catch_out( ew, pl_w ) ;
		break ;
	}
}

static void shl38_00_hoover_flame_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;
static void shl38_00_hoover_flame_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) ;

/*==============================================================*/
/*			22LP+HP flamethrower burst (muzzle hit box)		*/
/*==============================================================*/
static void shl38_00_hoover_flame_shot_main( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl38_00_hoover_flame_shot_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl38_00_hoover_flame_shot_init, shl38_00_hoover_flame_shot_move, shl38_00_end, shl38_00_free,
	} ;

	ew->prio = pl_w->prio ;
	shl38_00_hoover_flame_shot_jmp[ew->routine_0]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl38_00_hoover_flame_shot_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *w = ew->ef_w ;

	shl38_00_part_init( ew, pl_w ) ;
	ew->disp_dir = w->disp_dir ;
	ew->pos = w->pos ;
	ew->sub_prio = w->sub_prio - 1 ;	/* in front of the muzzle */
	ew->be_flag = 0 ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = 0 ;
	ew->atck_no = pl38_at_hoover_flame ;
	HIT_RESET( ew ) ;
	ew->timer0 = 2 ;
	ew->timer1 = 0 ;	/* visual lead over the collision animation */
	pl_char_set( ew, 20, 30 ) ;
	hit_work_set( ew ) ;	/* include the first displayed frame */
}

/*--------------------------------------------------------------*/
static void shl38_00_hoover_flame_shot_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	/* data/sprites/char_38.txt: 30 active drawings, 12 for hitstop,
	   then one four-frame tail per possible number of completed hits. */
	enum { JET = 748, ACTIVE = 30, STOP = 6, EMBERS = JET + ACTIVE + 2 * STOP, TAIL = 4 } ;
	PLAYER_WORK *w = ew->ef_w ;

	if( !w || w->routine_0 >= 2 || w->char_no.w != 0x1414 ){
		ew->disp_flag = 0 ;
		shl38_00_end( ew, pl_w ) ;
		return ;
	}
	ew->pos = w->pos ;
	/* The last contact consumes the burst, even during its hitstop. */
	if( ew->hit_flag && !ew->timer0 ) goto finished ;
	if( ew->hit_stop ){
		/* Advance only the artwork while collision and re-hit timing pause. */
		if( ew->timer1 < 2 * STOP && ew->spr_no >= JET && ew->spr_no < EMBERS - 1 ){
			ew->spr_no ++ ;
			ew->frame_box = ew->frame_box_tbl + 132 + ( ew->spr_no - JET - 1 ) ;
			ew->timer1 ++ ;
		}
		ew->hit_stop -- ;
		return ;
	}
	if( ew->hit_flag ){
		ew->timer0 -- ;
		ew->atck_no = pl38_at_hoover_flame ;
		HIT_RESET( ew ) ;
	}
	if( pl_char_move( ew ) >= 0 ){
		Sint32 spr = ( ( CHAR_DATA * )ew->cg_adrs )->spr_no ;
		if( ew->timer1 && spr >= JET && spr < JET + ACTIVE ){
			ew->spr_no = spr + ew->timer1 ;
			/* Frame box 124 is the ignition, 132..172 follow sprites 749..789. */
			ew->frame_box = ew->frame_box_tbl + 132 + ( ew->spr_no - JET - 1 ) ;
		}
		if( spr >= EMBERS && spr < EMBERS + TAIL ) ew->spr_no = spr + ( 2 - ew->timer0 ) * TAIL ;
		if( ew->frame_box->atck_box ) hit_work_set( ew ) ;
		return ;
	}
finished:
	if( w->routine_1 == 3 ) w->timer0 = 0 ;
	ew->atck_flag = 0 ;
	ew->disp_flag = 0 ;
	shl38_00_end( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl38_00_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
}

/*--------------------------------------------------------------*/
static void shl38_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Push_work( ew ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "shl38_00.c" End of File	*/
