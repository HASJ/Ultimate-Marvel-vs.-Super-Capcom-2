/* The grid on the wall behind a wall splat's victim (src/pl_bounce.c): a lattice of light in the plane of
   the stage's end, running from the screen's edge into the depth, brightest behind the victim. It follows him
   down the wall, and goes out when the splat ends (he is hit again, or reaches the floor).

   No file of the disc holds such a model, so it is built here once, in the NAOMI library's own form
   (ports/port/nl/nl_obj.c): one group of Gouraud strips with a colour at each vertex and no texture, drawn
   additive. It is a kind 7 work (CHAIN_EF), which is drawn a tenth as large and in front of the sprites: to
   stand behind the fighters and in front of the stage it is placed GRID_BACK times as far from the eye and
   made as many times as large, which draws it on the same dots. */
#include "player.h"
#include "pl_bounce.h"

#define GRID_ND			8		/* cells into the depth */
#define GRID_NY			10		/* cells up the wall */
#define GRID_BELOW		4		/* of those, the cells below the victim's middle */
#define GRID_CELL_D		80.0f	/* a cell's depth */
#define GRID_CELL_Y		34.0f	/* a cell's height */
#define GRID_MID_D		110.0f	/* the depth of the brightest place: where the victim's middle is drawn */
#define GRID_LINE		2.5f	/* a line's width on the screen, in dots of 640 by 480 */
#define GRID_BACK		1.45f	/* how many times as far from the eye as the fighters' plane */
#define GRID_EYE_Z		812.3573f	/* the eye's distance at which a unit of the plane is a dot */

#define GRID_LINE_RGB	0x0070E8FFu
#define GRID_FILL_RGB	0x002070FFu
#define GRID_FILL_A		0.35f	/* the cells' own light, beside the lines' 1 */

#define GRID_FLASH		12		/* frames from the hit's flash to the steady light */
#define GRID_STEADY		0.75f
#define GRID_PULSE		0.12f	/* the steady light swells and dims by this much */
#define GRID_PULSE_TIME	30		/* frames of one swell */
#define GRID_OUT		10		/* frames it takes to go out */

/* 2 * ( GRID_NY + 1 ) * ( GRID_ND + 1 ) for the lines each way, 2 * GRID_NY * ( GRID_ND + 1 ) for the cells */
#define GRID_VTX		( 2 * ( GRID_NY + 1 ) * ( GRID_ND + 1 ) * 2 + 2 * GRID_NY * ( GRID_ND + 1 ) )
#define GRID_STRIPS		( ( GRID_NY + 1 ) + ( GRID_ND + 1 ) + GRID_NY )
#define GRID_WORDS		( 6 + 20 + GRID_STRIPS * 2 + GRID_VTX * 8 + 1 )

extern void obj_func_set( PLAYER_WORK *w, void ( *func )( PLAYER_WORK *w ) ) ;

static Uint32 grid_obj[GRID_WORDS] ;
static Uint32 *grid_p ;

/*==============================================================*/
static Uint32 grid_bits( Float f )
{
	union { Float f ; Uint32 u ; } v ;

	v.f = f ;
	return v.u ;
}

/*==============================================================*/
/*			The light at a place of the wall: 1 behind the		*/
/*			victim, 0 at the grid's edges						*/
/*==============================================================*/
static Float grid_light( Float d, Float y )
{
	Float rd = ( d - GRID_MID_D ) / ( GRID_ND * GRID_CELL_D - GRID_MID_D ) ;
	Float ry = y / ( y < 0.0f ? GRID_BELOW * GRID_CELL_Y : ( GRID_NY - GRID_BELOW ) * GRID_CELL_Y ) ;

	if( rd * rd >= 1.0f || ry * ry >= 1.0f ) return 0.0f ;
	return ( 1.0f - rd * rd ) * ( 1.0f - ry * ry ) ;
}

/*==============================================================*/
/*			A vertex of the wall's plane, a tenth as large		*/
/*==============================================================*/
static void grid_vtx( Float d, Float y, Float light, Uint32 rgb )
{
	*grid_p ++ = grid_bits( 0.0f ) | 1 ;	/* bit 0: a whole record */
	*grid_p ++ = grid_bits( y * 0.1f ) ;
	*grid_p ++ = grid_bits( -d * 0.1f ) ;
	*grid_p ++ = 0 ;
	*grid_p ++ = ( Uint32 )( light * 255.0f + 0.5f ) << 24 | rgb ;
	*grid_p ++ = 0 ;
	*grid_p ++ = 0 ;
	*grid_p ++ = 0 ;
}

/*==============================================================*/
static void grid_strip( int n )
{
	*grid_p ++ = 0x40 ;		/* a Gouraud strip, both faces drawn */
	*grid_p ++ = n ;
}

/*==============================================================*/
/*			The model, built at its first use					*/
/*==============================================================*/
static void *grid_obj_get( void )
{
	Uint32 *len ;
	Uint32 *prim ;
	Float y_low = -GRID_BELOW * GRID_CELL_Y ;
	Float y_mid = ( GRID_NY * 0.5f - GRID_BELOW ) * GRID_CELL_Y ;
	Float d_mid = GRID_ND * GRID_CELL_D * 0.5f ;
	Float d, y, t ;
	int i, j ;

	if( grid_obj[0] ) return grid_obj ;
	grid_p = grid_obj ;
	/* the model's header */
	*grid_p ++ = 1 ;
	*grid_p ++ = 2 ;		/* no lighting */
	*grid_p ++ = grid_bits( 0.0f ) ;
	*grid_p ++ = grid_bits( y_mid * 0.1f ) ;
	*grid_p ++ = grid_bits( -d_mid * 0.1f ) ;
	*grid_p ++ = grid_bits( ( d_mid + GRID_NY * GRID_CELL_Y * 0.5f ) * 0.1f ) ;	/* no less than the half diagonal */
	/* its one group's */
	*grid_p ++ = 0x82000002 ;	/* the translucent list, Gouraud, no texture */
	*grid_p ++ = 0xC4000000 ;	/* in front of what is farther, and the depth is not written */
	*grid_p ++ = 0x849000C0 ;	/* the source's alpha, added to what is there; no fog */
	*grid_p ++ = 0 ;
	*grid_p ++ = grid_obj[2] ;	/* the bounding sphere */
	*grid_p ++ = grid_obj[3] ;
	*grid_p ++ = grid_obj[4] ;
	*grid_p ++ = grid_obj[5] ;
	*grid_p ++ = 0xFFFFFFFF ;	/* no texture */
	*grid_p ++ = 0xFFFFFFFD ;	/* -3: each vertex has its colour */
	*grid_p ++ = grid_bits( 1.0f ) ;
	for( i = 0 ; i < 4 ; i ++ ) *grid_p ++ = grid_bits( 1.0f ) ;
	for( i = 0 ; i < 4 ; i ++ ) *grid_p ++ = 0 ;
	len = grid_p ++ ;
	prim = grid_p ;
	/* the cells' own light */
	for( j = 0 ; j < GRID_NY ; j ++ ){
		grid_strip( 2 * ( GRID_ND + 1 ) ) ;
		for( i = 0 ; i <= GRID_ND ; i ++ ){
			d = i * GRID_CELL_D ;
			y = y_low + j * GRID_CELL_Y ;
			grid_vtx( d, y, grid_light( d, y ) * GRID_FILL_A, GRID_FILL_RGB ) ;
			grid_vtx( d, y + GRID_CELL_Y, grid_light( d, y + GRID_CELL_Y ) * GRID_FILL_A, GRID_FILL_RGB ) ;
		}
	}
	/* the lines into the depth: as wide on the screen at every depth */
	for( j = 0 ; j <= GRID_NY ; j ++ ){
		grid_strip( 2 * ( GRID_ND + 1 ) ) ;
		for( i = 0 ; i <= GRID_ND ; i ++ ){
			d = i * GRID_CELL_D ;
			y = y_low + j * GRID_CELL_Y ;
			t = GRID_LINE * 0.5f * ( GRID_EYE_Z + d ) / GRID_EYE_Z ;
			grid_vtx( d, y - t, grid_light( d, y ), GRID_LINE_RGB ) ;
			grid_vtx( d, y + t, grid_light( d, y ), GRID_LINE_RGB ) ;
		}
	}
	/* the lines up the wall: a depth seen from its side is narrow, the more so the deeper */
	for( i = 0 ; i <= GRID_ND ; i ++ ){
		grid_strip( 2 * ( GRID_NY + 1 ) ) ;
		for( j = 0 ; j <= GRID_NY ; j ++ ){
			d = i * GRID_CELL_D ;
			y = y_low + j * GRID_CELL_Y ;
			t = GRID_LINE * 0.5f * ( GRID_EYE_Z + d ) * ( GRID_EYE_Z + d ) / ( 320.0f * GRID_EYE_Z ) ;
			grid_vtx( d - t < 0.0f ? 0.0f : d - t, y, grid_light( d, y ), GRID_LINE_RGB ) ;
			grid_vtx( d + t, y, grid_light( d, y ), GRID_LINE_RGB ) ;
		}
	}
	*len = ( Uint32 )( ( grid_p - prim ) * 4 ) ;
	*grid_p ++ = 0 ;		/* no more groups */
	return grid_obj ;
}

/*==============================================================*/
/*			Before it is drawn: its matrix from the eye of		*/
/*			this frame (pos is its place on the wall, in the	*/
/*			fighters' plane)									*/
/*==============================================================*/
static void wall_grid_disp( PLAYER_WORK *ew )
{
	VEC3 pos ;

	pos.x = ( scr_work.eye[0].x + ( ew->pos.x - scr_work.eye[0].x ) * GRID_BACK ) * 0.1f ;
	pos.y = ( scr_work.eye[0].y + ( ew->pos.y - scr_work.eye[0].y ) * GRID_BACK ) * 0.1f ;
	pos.z = ( scr_work.eye[0].z + ( ew->pos.z - scr_work.eye[0].z ) * GRID_BACK ) * 0.1f ;
	nlPushMatrix( 0 ) ;
	nlUnitMatrix() ;
	nlTranslateV( &pos ) ;
	nlScaleV( &ew->scale ) ;
	nlGetMatrix( &ew->obj_mtx ) ;
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
/*			The middle of the victim's body, and never so low	*/
/*			that the grid would go under the floor				*/
/*==============================================================*/
static Float wall_grid_y( const PLAYER_WORK *pl_w )
{
	Float y = pl_w->pos.y + ( pl_w->size_top / 2 ) * pl_w->scale.y * 2.142857f ;
	Float low = pl_w->ground_y + GRID_BELOW * GRID_CELL_Y ;

	return y < low ? low : y ;
}

/*==============================================================*/
static void wall_grid_main( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->ef_w ;
	Float light ;

	if( !ew->routine_0 ){
		if( pl_wall_splat_ck( pl_w ) ) ew->pos.y = wall_grid_y( pl_w ) ;
		else ew->routine_0 = 1 ;
	}
	if( ew->routine_0 && ++ ew->timer1 > GRID_OUT ){
		Push_work( ew ) ;
		return ;
	}
	if( ew->timer0 < GRID_FLASH ) ew->timer0 ++ ;
	else if( ++ ew->work1 >= GRID_PULSE_TIME ) ew->work1 = 0 ;
	light = 1.0f - ( 1.0f - GRID_STEADY ) * ew->timer0 / GRID_FLASH ;
	light += GRID_PULSE * nlSin( ( int )( ew->work1 * 65536.0f / GRID_PULSE_TIME + 0.5f ) & 0xffff ) ;
	light *= 1.0f - ( Float )ew->timer1 / GRID_OUT ;
	ew->fade.r = light ;
	ew->fade.g = light ;
	ew->fade.b = light ;
}

/****************************************************************/
/*			The grid behind a victim that has just stuck to		*/
/*			the stage's end										*/
/****************************************************************/
void wall_grid_set( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;
	int dir = pl_wall_splat_ck( pl_w ) ;

	if( !dir ) return ;
	if( ( ew = work_get( 0, CHAIN_EF, LIST_END ) ) ){
		ew->disp_flag = 1 ;
		ew->jmp_addr = wall_grid_main ;
		ew->obj = grid_obj_get() ;
		ew->obj_flag = OBJ_POS | OBJ_SCALE | OBJ_FADE ;
		ew->ef_w = pl_w ;
		ew->pos.x = dir > 0 ? scr_work.stage_right : scr_work.stage_left ;
		ew->pos.y = wall_grid_y( pl_w ) ;
		ew->pos.z = 0.0f ;
		ew->scale.x = GRID_BACK ;
		ew->scale.y = GRID_BACK ;
		ew->scale.z = GRID_BACK ;
		ew->fade.r = 1.0f ;
		ew->fade.g = 1.0f ;
		ew->fade.b = 1.0f ;
		obj_func_set( ew, wall_grid_disp ) ;
	}
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "wall_grid.c" End of File	*/
