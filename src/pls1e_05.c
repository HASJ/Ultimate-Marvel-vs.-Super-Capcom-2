/* Akuma's player effect 05: the impact fire of the Gou Shouryuuken follow-up (22P), drawn by hand (the user's
   misogi-impact art, data/sprites/char_1e/misogi_fx_1.png to _8.png). His routine (s_pl1e.c, fu_fall) sets it once,
   when he lands from the dive and the slam starts (his body frame 9); all of it is a picture, none can hit or be hit.

   Eight sprites (Akuma's sprites 552 to 559, the recipe data/sprites/char_1e.txt): the streak, the ground ring, the
   ignition, the column, the flare, the breakup, the embers and the last sparks, 1, 1, 2, 2, 2, 2, 2 and 3 frames.
   They are drawn in his palette line 7, which his data leaves empty and the work fills with the picture's seven fire
   colours every frame (a new colour of his lines would put it back otherwise). The picture stays where it was set: its
   pivot, the point on the floor under the burst, is on the body's cell point (101,148) of the impact frame, which
   lies 23 sprite pixels from his origin in front of him (the art faces right, the recipe flips it to the game's left;
   the fire mirrors with his facing); it does not follow him, and it is drawn in front of him. 22LP and 22HP show the same fire.

   The sprites are Akuma's own and are named by number here, as the animation rows of his Char_Effect 15 and 16
   name them; the work copies his picture's data and sets spr_no itself, as pls2b_03.c does. */
#include "player.h"

/* the first of the eight sprites, and how many frames each shows */
#define PLS1E_05_SPR		552
static const Uint8 pls1e_05_ticks[] = { 1, 1, 2, 2, 2, 2, 2, 3 } ;
#define PLS1E_05_FRAMES		( sizeof( pls1e_05_ticks ) / sizeof( pls1e_05_ticks[0] ) )

/* where the pivot is from his origin, in sprite pixels, on the floor: the art's cell point (101,148) less his origin
   (78,148), seen from the front */
#define PLS1E_05_ANCHOR_X	DOT_X( 23.0f )

/* the palette line of the fire (bank 7 of the recipe) and its seven colours, darkest first, as the pictures have them
   (the recipe's colors=, 0xRRGGBB); a channel is rounded to 4 bits */
#define PLS1E_05_LINE		7
#define PLS1E_05_COLORS		7
#define PLS1E_05_C4( v )	( ( ( v ) * 15 + 127 ) / 255 )
#define PLS1E_05_RGB( r, g, b )	( 0xf000 | PLS1E_05_C4( r ) << 8 | PLS1E_05_C4( g ) << 4 | PLS1E_05_C4( b ) )
static const Uint16 pls1e_05_col[PLS1E_05_COLORS] = {
	PLS1E_05_RGB( 0xA1, 0x26, 0x10 ), PLS1E_05_RGB( 0xD7, 0x41, 0x0E ), PLS1E_05_RGB( 0xFF, 0x70, 0x10 ),
	PLS1E_05_RGB( 0xFF, 0xA3, 0x1A ), PLS1E_05_RGB( 0xFF, 0xD8, 0x35 ), PLS1E_05_RGB( 0xFF, 0xF3, 0x8B ),
	PLS1E_05_RGB( 0xFF, 0xFD, 0xE8 ),
} ;

static void pls1e_05_main( PLAYER_WORK *ew );

static void pls1e_05_pal( PLAYER_WORK *ew )
{
	COL_WORK *dst = &col_work[ew->master_w->col_no + PLS1E_05_LINE] ;
	int i ;

	dst->trans_flag = 1 ;
	dst->col[0] = 0 ;
	for( i = 1 ; i < 16 ; i ++ ) dst->col[i] = pls1e_05_col[i <= PLS1E_05_COLORS ? i - 1 : PLS1E_05_COLORS - 1] ;
}

/****************************************************************/
/*			The fire at his fist on the floor					*/
/****************************************************************/
PLAYER_WORK *pls1e_05_set( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;

	if( ( ew = work_get( 0, CHAIN_PLS, LIST_TOP ) ) ){
		ew->jmp_addr = pls1e_05_main ;
		ew->master_w = pl_w ;
		ew->ef_no = 0x1e05 ;
		ew->type = 0 ;
		ew->sub_type = 0 ;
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
	Float side ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->disp_dir = pl_w->disp_dir ;
	ew->alpha = 1.0f ;
	ew->rot[2] = 0 ;
	ew->timer0 = 0 ;
	ew->timer1 = 0 ;
	/* a picture of its own: no animation, no zoom record; the cells ask for line 7 of his palette (the line after
	   col_no is added to) */
	side = pl_w->pl_dir ? 1.0f : -1.0f ;	/* in front of him, toward the opponent */
	ew->pos = pl_w->pos ;
	ew->pos.x = pl_w->pos.x + side * PLS1E_05_ANCHOR_X ;
	ew->pos.y = pl_w->ground_y ;
	ew->cg_zoom = 0 ;
	ew->col_flag = -1 ;
	ew->col_no = pl_w->col_no ;
	ew->prio = 11 ;	/* in front of the fighters, as pls00_01.c's */
	pls1e_05_pal( ew ) ;
	pls1e_05_move( ew ) ;
}

/*--------------------------------------------------------------*/
/* the frame the work's age falls in: timer0 is the age */
static void pls1e_05_move( PLAYER_WORK *ew )
{
	Sint16 age = ew->timer0 ;
	int i ;

	for( i = 0 ; i < ( int )PLS1E_05_FRAMES ; i ++ ){
		if( age < pls1e_05_ticks[i] ) break ;
		age -= pls1e_05_ticks[i] ;
	}
	if( i >= ( int )PLS1E_05_FRAMES ){
		ew->routine_0 ++ ;
		return ;
	}
	pls1e_05_pal( ew ) ;
	ew->spr_no = PLS1E_05_SPR + i ;
	ew->timer0 ++ ;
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
