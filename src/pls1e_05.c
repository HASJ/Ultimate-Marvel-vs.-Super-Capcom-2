/* Akuma's player effect 05: the fire of the Gou Shouryuuken follow-up (22P), seen in three kinds that
   his routines (s_pl1e.c, fu_dive to fu_land) set; all of it is a picture, none can hit or be hit.

   Kind 0, the streaks: a still copy of his sprite in a near-black purple palette line, made every second frame of the dive and the fall, stretched
   up and thinned, which fades in 4 frames: the dark afterimages that trail above him.
   Kind 1, the flame: from the slam to its end, one of his effect sprites (the flame that plays in Char_Effect 15
   and 16: a thin line, the column, the burst and its dying out), drawn in his orange palette line, grown by the
   table below, standing where his fist meets the floor.
   Kind 2, the ring: the same flame lain flat on the floor, spreading and fading.
   Sub type is the size: 0 for 22LP, 1 for 22HP (a quarter bigger).

   The sprites are Akuma's own and are named by number here, as the animation rows of his Char_Effect 15 and 16
   name them; the work copies his picture's data and sets spr_no itself, as pls2b_03.c does. */
#include "player.h"

#define PLS1E_05_STREAK		0
#define PLS1E_05_FLAME		1
#define PLS1E_05_RING		2

/* the palette line of the effects' fire: the sprites ask for his line 1 (white to violet), the line after it
   (2) is white to yellow, orange and red; col_no counts the line from the player's first */
#define PLS1E_05_FIRE_LINE	1

/* one step of the flame: the sprite, the frames it stays, its size on x and y (1.0 as the sprite is) and how
   solid it is */
typedef struct PLS1E_05_STEP {
	Sint16	spr;
	Uint8	ticks;
	Float	sx, sy;
	Float	alpha;
} PLS1E_05_STEP;

/* the thin line, the column's growth, the burst and its dying out, in the order of the reference */
static const PLS1E_05_STEP pls1e_05_flame_tbl[] = {
	{ 508, 3, 0.30f, 0.80f, 1.0f },
	{ 509, 2, 0.50f, 0.95f, 1.0f },
	{ 510, 2, 0.60f, 1.05f, 1.0f },
	{ 511, 2, 0.72f, 1.15f, 1.0f },
	{ 512, 2, 0.85f, 1.25f, 1.0f },
	{ 513, 2, 0.95f, 1.35f, 1.0f },
	{ 514, 2, 1.25f, 1.40f, 1.0f },	/* the burst: wide */
	{ 515, 2, 1.45f, 1.40f, 1.0f },
	{ 516, 2, 1.60f, 1.35f, 1.0f },
	{ 517, 2, 1.60f, 1.25f, 1.0f },	/* and it dies out */
	{ 518, 2, 1.55f, 1.15f, 0.9f },
	{ 519, 1, 1.50f, 1.05f, 0.8f },
	{ 520, 1, 1.45f, 0.95f, 0.7f },
	{ 521, 1, 1.40f, 0.85f, 0.6f },
	{ 522, 1, 1.35f, 0.75f, 0.5f },
	{ 523, 1, 1.30f, 0.65f, 0.4f },
	{ 524, 1, 1.25f, 0.55f, 0.3f },
} ;
#define PLS1E_05_FLAME_STEPS	( sizeof( pls1e_05_flame_tbl ) / sizeof( pls1e_05_flame_tbl[0] ) )
#define PLS1E_05_BURST_STEP		6	/* the step that starts the burst: the screen flashes */

#define PLS1E_05_STREAK_LIFE	4	/* frames a streak lasts: two are on screen at most */
#define PLS1E_05_RING_LIFE		16	/* frames the ring lasts */
#define PLS1E_05_FIST_X			DOT_X( 41.0f )	/* how far in front of him his fist is in the slam */

static void pls1e_05_main( PLAYER_WORK *ew );

/* the streaks' palette line: the last of his eight (his data leaves lines 3 to 7 empty), which each streak fills
   with his body line (line 0) turned into near-black purple by its brightness, as the sprites of the dive and the
   fall use bank 0 only; the line is written again every frame, as any new colour of his lines would put it back */
#define PLS1E_05_DARK_LINE	7

static void pls1e_05_dark( PLAYER_WORK *ew )
{
	const COL_WORK *src = &col_work[ew->master_w->col_no] ;
	COL_WORK *dst = &col_work[ew->master_w->col_no + PLS1E_05_DARK_LINE] ;
	int i, r, g, b, l ;

	dst->trans_flag = 1 ;
	dst->col[0] = 0 ;
	for( i = 1 ; i < 16 ; i ++ ){
		r = ( src->col[i] >> 8 ) & 15 ;
		g = ( src->col[i] >> 4 ) & 15 ;
		b = src->col[i] & 15 ;
		l = ( r * 3 + g * 6 + b ) / 10 ;
		dst->col[i] = 0xf000 | ( ( l * 4 / 10 ) << 8 ) | ( ( l / 10 ) << 4 ) | ( l * 6 / 10 ) ;
	}
}

/****************************************************************/
/*			kind 0: the streak at his place						*/
/*			kind 1 and 2: the flame and the ring at his fist,	*/
/*			on the floor										*/
/****************************************************************/
PLAYER_WORK *pls1e_05_set( PLAYER_WORK *pl_w, Uint8 kind, Uint8 big )
{
	PLAYER_WORK *ew ;

	if( ( ew = work_get( 0, CHAIN_PLS, LIST_TOP ) ) ){
		ew->jmp_addr = pls1e_05_main ;
		ew->master_w = pl_w ;
		ew->ef_no = 0x1e05 ;
		ew->type = kind ;
		ew->sub_type = big ;
	}
	return ew ;
}

static void pls1e_05_init( PLAYER_WORK *ew );
static void pls1e_05_move( PLAYER_WORK *ew );
static void pls1e_05_end( PLAYER_WORK *ew );
static void pls1e_05_free( PLAYER_WORK *ew );

/*==============================================================*/
static void pls1e_05_main( PLAYER_WORK *ew )
{
	static void ( *pls1e_05_jmp[] )( PLAYER_WORK *ew ) = {
		pls1e_05_init, pls1e_05_move, pls1e_05_end, pls1e_05_free,
	} ;

	pls1e_05_jmp[ew->routine_0]( ew ) ;
}

/*==============================================================*/
static void pls1e_05_init( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->master_w ;
	Float fwd ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->pos = pl_w->pos ;
	ew->disp_dir = pl_w->disp_dir ;
	ew->alpha = 1.0f ;
	ew->rot[2] = 0 ;
	ew->timer0 = 0 ;
	ew->timer1 = 0 ;
	if( ew->type == PLS1E_05_STREAK ){
		ew->prio = 7 ;
		ew->alpha = 0.8f ;
		ew->col_no = pl_w->col_no + PLS1E_05_DARK_LINE ;
		ew->scale.x = pl_w->scale.x * 0.6f ;
		ew->scale.y = pl_w->scale.y * 1.9f ;
		pls1e_05_dark( ew ) ;
	} else {
		/* a picture of its own: no animation, no zoom record, the fire's palette line */
		fwd = pl_w->pl_dir ? 1.0f : -1.0f ;
		ew->pos.x = pl_w->pos.x + fwd * PLS1E_05_FIST_X ;
		ew->pos.y = pl_w->ground_y ;
		ew->cg_zoom = 0 ;
		ew->col_flag = -1 ;
		ew->col_no = pl_w->col_no + PLS1E_05_FIRE_LINE ;
		ew->prio = ew->type == PLS1E_05_FLAME ? 5 : 3 ;
		ew->disp_dir = 0 ;
	}
	pls1e_05_move( ew ) ;
}

/*--------------------------------------------------------------*/
/* the size the work was asked for (22HP is a quarter bigger) */
static Float pls1e_05_size( PLAYER_WORK *ew )
{
	return ew->sub_type ? 1.25f : 1.0f ;
}

/*--------------------------------------------------------------*/
static void pls1e_05_streak( PLAYER_WORK *ew )
{
	pls1e_05_dark( ew ) ;
	ew->timer0 ++ ;
	if( ew->timer0 >= PLS1E_05_STREAK_LIFE ){
		ew->routine_0 ++ ;
		return ;
	}
	ew->alpha = 0.8f * ( PLS1E_05_STREAK_LIFE - ew->timer0 ) / PLS1E_05_STREAK_LIFE ;
}

/*--------------------------------------------------------------*/
/* the step that the work's age falls in: timer0 is the age, timer1 the step and the age it started at is
   found by adding the steps' frames up */
static void pls1e_05_flame( PLAYER_WORK *ew )
{
	const PLS1E_05_STEP *st ;
	Float size = pls1e_05_size( ew ) ;
	Sint16 age = ew->timer0 ;
	int i ;

	for( i = 0 ; i < ( int )PLS1E_05_FLAME_STEPS ; i ++ ){
		if( age < pls1e_05_flame_tbl[i].ticks ) break ;
		age -= pls1e_05_flame_tbl[i].ticks ;
	}
	if( i >= ( int )PLS1E_05_FLAME_STEPS ){
		ew->routine_0 ++ ;
		return ;
	}
	st = &pls1e_05_flame_tbl[i] ;
	if( !age && i == PLS1E_05_BURST_STEP ) flash_blink_set() ;
	ew->spr_no = st->spr ;
	ew->scale.x = ew->master_w->scale.x * st->sx * size ;
	ew->scale.y = ew->master_w->scale.y * st->sy * size ;
	ew->alpha = st->alpha ;
	ew->timer0 ++ ;
}

/*--------------------------------------------------------------*/
/* the ring: one of the column's sprites lain flat (a tenth of its height, three times its width), spreading */
static void pls1e_05_ring( PLAYER_WORK *ew )
{
	Float size = pls1e_05_size( ew ) ;
	Float t ;

	if( ew->timer0 >= PLS1E_05_RING_LIFE ){
		ew->routine_0 ++ ;
		return ;
	}
	t = ( Float )ew->timer0 / PLS1E_05_RING_LIFE ;
	ew->spr_no = 513 ;
	ew->scale.x = ew->master_w->scale.x * ( 1.3f + 2.0f * t ) * size ;
	ew->scale.y = ew->master_w->scale.y * 0.16f * size ;
	ew->alpha = 1.0f - t * t ;
	ew->timer0 ++ ;
}

/*--------------------------------------------------------------*/
static void pls1e_05_move( PLAYER_WORK *ew )
{
	switch( ew->type ){
	case PLS1E_05_STREAK :
		pls1e_05_streak( ew ) ;
		break ;
	case PLS1E_05_FLAME :
		pls1e_05_flame( ew ) ;
		break ;
	default :
		pls1e_05_ring( ew ) ;
		break ;
	}
}

/*--------------------------------------------------------------*/
static void pls1e_05_end( PLAYER_WORK *ew )
{
	ew->routine_0 ++ ;
	ew->disp_flag = 0 ;
	pls1e_05_free( ew ) ;
}

/*--------------------------------------------------------------*/
static void pls1e_05_free( PLAYER_WORK *ew )
{
	Push_work( ew ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "pls1e_05.c" End of File	*/
