/* The frame's drawing: the stage's models and the works' models in their lists, the sprites by
   draw priority, and the screen fade. */
#include "player.h"
#include "pl2d_def.h"
#include "pl2d_eye.h"
#include "char_tbl.h"
#ifdef MVC2_FIGHT_HUD
#include "fight_hud.h"
extern int gauge_hud_replace( PLAYER_WORK *w, const FightHud *hud ) ;
#endif
#ifdef MVC2_SELECT_LOOK
#include "sel_look.h"
extern void sel_look_disp( void ) ;	/* sel_look.c */
#endif

extern int gauge_bloom_draw( PLAYER_WORK *bar ) ;
extern void ef12_disp( PLAYER_WORK *w ) ;
extern void scr_matrix_set( void ) ;	/* the camera for the stage */
extern void scr_far_matrix_set( void ) ;	/* the camera for the far stage */
extern void scr_2d_matrix_set( void ) ;	/* the camera for the front */
extern void scr_matrix_set3( void ) ;
extern void sel_mes_disp( void ) ;
extern void sel_preview_disp( void ) ;
extern void spr_mark_disp( void ) ;
extern int sprite_disp( PLAYER_WORK *w ) ;
extern int pl_counter_tag_invert_ck( void ) ;
extern void nlInvertScreen( void ) ;
#ifdef TARGET_DC
extern void vs_record_disp( void ) ;
extern void menu_obj_disp( PLAYER_WORK *w ) ;
extern void pause_obj_disp( PLAYER_WORK *w ) ;
extern int *training_dome_get( int *obj, int *next, Float up ) ;	/* training_dome.c */
#endif

static void obj_calc_list( Uint8 list ) ;
static void obj_calc( PLAYER_WORK *w, Uint8 list ) ;
static void obj_disp_list( Uint8 list ) ;
static void obj_disp( PLAYER_WORK *w, Uint8 list ) ;
static void obj_fade_set( PLAYER_WORK *w ) ;
static void obj_func( PLAYER_WORK *w ) ;
static void prio_disp( void ) ;
static void pl_disp( PLAYER_WORK *w ) ;
static void sniper_ready_disp( PLAYER_WORK *w, Float zoom ) ;
static void ef_disp( PLAYER_WORK *w ) ;
static void stage_disp( void ) ;
static void stage_fade_set( void ) ;
static void stage_obj_disp( void ) ;
static void stage_obj2_disp( void ) ;
static void far_obj_disp( void ) ;
static void far_obj2_disp( void ) ;
static void front_ef_disp( void ) ;
static void front_disp( void ) ;

/* the box drawn over the screen in a scene's colour */
static NLVERTEX00 scene_vtx[4] = {
	{ 0.0f, 0.0f, 10.0f, 0x30202020 },
	{ 0.0f, 480.0f, 10.0f, 0x30202020 },
	{ 640.0f, 0.0f, 10.0f, 0x30202020 },
	{ 640.0f, 480.0f, 10.0f, 0x30202020 },
} ;

/* the box the fade draws */
static NLVERTEX00 fade_vtx[4] = {
	{ 0.0f, 0.0f, 10.0f, 0xffffffff },
	{ 0.0f, 480.0f, 10.0f, 0xffffffff },
	{ 640.0f, 0.0f, 10.0f, 0xffffffff },
	{ 640.0f, 480.0f, 10.0f, 0xffffffff },
} ;

/****************************************************************/
/*			The largest of a scale's three parts				*/
/****************************************************************/
Float obj_scale_max( VEC3 *scale )
{
	Float max ;

	max = scale->x ;
	if( scale->y > max ) max = scale->y ;
	if( scale->z > max ) max = scale->z ;
	return max ;
}

/*==============================================================*/
/*			Make the matrices of a list's models				*/
/*==============================================================*/
static void obj_calc_list( Uint8 list )
{
	PLAYER_WORK *w ;

	w = Work_chain_top[list] ;
	if( !w ) return ;
	do {
		obj_calc( w, list ) ;
		w = w->work_next ;
	} while( w ) ;
}

/*==============================================================*/
/*			Make a model's matrix: its place, its turns			*/
/*			towards the camera and its own, and its scale		*/
/*==============================================================*/
static void obj_calc( PLAYER_WORK *w, Uint8 list )
{
	VEC3 pos ;

	nlPushMatrix( 0 ) ;
	if( w->base_mtx ) nlLoadMatrix( w->base_mtx ) ;
	else nlUnitMatrix() ;
	if( w->obj_flag & OBJ_MTX ) nlMultiMatrix( &w->obj_mtx ) ;
#ifdef TARGET_DC
	/* a screen that shows every line: the front's models are made to fit */
	if( option_w.adjust_size == 1 && ( w->obj_flag & OBJ_FIT ) && list == 11 && !w->base_mtx ){
		nlScale( 1.0f, 0.93f, 1.0f ) ;
	}
#endif
	if( w->obj_flag & OBJ_POS ){
		switch( list ){
		case 5:
		case 6:
		case 11:
		case 13:
			nlTranslateV( &w->pos ) ;
			break ;
		case 7:
		case 8:
		case 9:
			pos = w->pos ;
			pos.x *= 0.1f ;
			pos.y *= 0.1f ;
			pos.z *= 0.1f ;
			nlTranslateV( &pos ) ;
			break ;
		}
	}
	if( w->obj_flag & OBJ_FACE_Y ){
		VEC3 v ;

		v.x = scr_work.eye[1].x - w->pos.x ;
		v.z = scr_work.eye[1].z - w->pos.z ;
		nlRotateAY( nlArcTan( v.x / v.z ) ) ;
	}
	if( w->obj_flag & OBJ_FACE_X ){
		VEC3 v ;

		v.y = scr_work.eye[1].y - w->pos.y ;
		v.z = scr_work.eye[1].z - w->pos.z ;
		nlRotateAX( nlArcTan( -v.y / v.z ) ) ;
	}
	if( w->obj_flag & OBJ_ROT_Z ) nlRotateAZ( w->rot[2] ) ;
	if( w->obj_flag & OBJ_ROT_Y ) nlRotateAY( w->rot[1] ) ;
	if( w->obj_flag & OBJ_ROT_X ) nlRotateAX( w->rot[0] ) ;
	if( w->obj_flag & OBJ_SCALE ) nlScaleV( &w->scale ) ;
	nlGetMatrix( &w->obj_mtx ) ;
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
/*			Draw a list's models								*/
/*==============================================================*/
static void obj_disp_one( PLAYER_WORK *w, Uint8 list )
{
	if( w->disp_func ) obj_func( w ) ;
	obj_disp( w, list ) ;
}

static void obj_disp_list( Uint8 list )
{
	PLAYER_WORK *w ;

	for( w = Work_chain_top[list] ; w ; w = w->work_next ){
		if( w->disp_flag && w->obj ) obj_disp_one( w, list ) ;
	}
}

/*==============================================================*/
/*			Draw a model										*/
/*==============================================================*/
static void obj_disp( PLAYER_WORK *w, Uint8 list )
{
	nlPushMatrix( 0 ) ;
	nlLoadMatrix( &w->obj_mtx ) ;
	if( w->obj_flag & OBJ_SCALE ) nlSetScaleFactor( obj_scale_max( &w->scale ) ) ;
	obj_fade_set( w ) ;
	if( w->obj_flag & OBJ_SHADOW ){
		nlObjPutMvSetIntensity( 0x80 ) ;
		nlObjPutMvClosedVolumeUseViewMatrix( w->obj ) ;
	} else {
		if( w->obj_flag & OBJ_ENV ) nlObjPutCheapEnvMap( w->obj ) ;
		if( w->obj_flag & OBJ_TRNSL ){
			if( list == 11 || list == 13 ) nlObjPutTrnsl( w->obj, w->fade.trnsl ) ;
			else nlObjPutUseViewMatrixTrnsl( w->obj, w->fade.trnsl ) ;
		} else {
			if( list == 11 || list == 13 ){
				if( list != 11 || !gauge_bloom_draw( w ) ) nlObjPut( w->obj ) ;
			}
			else nlObjPutUseViewMatrix( w->obj ) ;
		}
	}
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
/*			A model's fade colour: its own, the stage's,		*/
/*			both, or none										*/
/*==============================================================*/
static void obj_fade_set( PLAYER_WORK *w )
{
	Float r, g, b ;

	if( w->obj_flag & OBJ_FADE ){
		if( w->obj_flag & OBJ_BRIGHT ){
			r = w->fade.r * bright_work.rate[1] ;
			g = w->fade.g * bright_work.rate[2] ;
			b = w->fade.b * bright_work.rate[3] ;
		} else {
			r = w->fade.r ;
			g = w->fade.g ;
			b = w->fade.b ;
		}
	} else if( w->obj_flag & OBJ_BRIGHT ){
		r = bright_work.rate[1] ;
		g = bright_work.rate[2] ;
		b = bright_work.rate[3] ;
	} else {
		r = 1.0f ;
		g = 1.0f ;
		b = 1.0f ;
	}
	nlObjPutSetFadeColor( r, g, b ) ;
}

/****************************************************************/
/*			Give a model a routine to run before it is drawn	*/
/****************************************************************/
void obj_func_set( PLAYER_WORK *w, void ( *func )( PLAYER_WORK *w ) )
{
	w->disp_func = func ;
}

/*==============================================================*/
/*			Run it												*/
/*==============================================================*/
static void obj_func( PLAYER_WORK *w )
{
	w->disp_func( w ) ;
}

/*==============================================================*/
/*			The classic select screen: its pieces, and the		*/
/*			characters' previews								*/
/*==============================================================*/
static void select_disp( void )
{
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
	scr_far_matrix_set() ;
	obj_calc_list( 7 ) ;
	obj_disp_list( 7 ) ;
	obj_calc_list( 1 ) ;
	obj_disp_list( 1 ) ;
	sel_preview_disp() ;
}

/****************************************************************/
/*			Draw the front, and unless only the front is		*/
/*			wanted the stage, the far stage and list 1, then	*/
/*			spr_num_disp's display (at home, the versus			*/
/*			record)												*/
/****************************************************************/
void disp_all( void )
{
#ifndef TARGET_DC
	SYSTEM_WORK *sys ;
#endif

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
#ifdef MVC2_SELECT_LOOK
	if( host_select_on() ){
		/* the host's screen. The classic one is still gone through, undrawn: its matrices, its works' draw routines and
		   the library's state then leave the game as it is with the classic screen, and in a frame run again */
		sel_look_disp() ;
		host_select_hide( 1 ) ;
		select_disp() ;
		host_select_hide( 0 ) ;
	} else
#endif
	select_disp() ;
#ifdef TARGET_DC
	vs_record_disp() ;
#else
	sys = Sys ;
	if( ( Sys->cpu_level_type || sys->vms_mode ) && sys->r_no_2 == 1 && !sys->heart_step ){
		sel_mes_disp() ;
		spr_num_disp( vms_work.point_lv, vms_work.point ) ;
	}
#endif
}

/****************************************************************/
/*			Draw the front, and the stage's objects unless		*/
/*			only the front is wanted							*/
/****************************************************************/
void disp_front_stage( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the front's models								*/
/****************************************************************/
void disp_front_obj( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

/****************************************************************/
/*			Draw the front's models, a box over the screen		*/
/*			and the sprites of list 6							*/
/****************************************************************/
void disp_front_spr( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	nlDispStripTrnsl( 4, scene_vtx ) ;
	nlSetCommonTextureOffset( 0 ) ;
	w = Work_chain_top[CHAIN_BACK] ;
	if( !w ) return ;
	do {
		nlSprPut( &w->tile_top ) ;
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The same as disp_front_stage						*/
/****************************************************************/
void disp_front_stage2( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->heart_step > 1 ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the front's models, then spr_num_disp's		*/
/*			display (the arcade's alone)						*/
/****************************************************************/
void disp_front_info( void )
{
#ifndef TARGET_DC
	SYSTEM_WORK *sys ;
#endif

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
#ifndef TARGET_DC
	sys = Sys ;
	if( sys->cpu_level_type == 0 && sys->vms_mode == 0 ) return ;
	spr_num_disp( vms_work.point_lv, vms_work.point ) ;
#endif
}

/****************************************************************/
/*			Draw the stage's objects from another camera		*/
/****************************************************************/
void disp_stage_obj( void )
{
	scr_matrix_set3() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/****************************************************************/
/*			Draw the stage's objects, then the front's			*/
/****************************************************************/
void disp_stage_front( void )
{
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

#ifdef TARGET_DC
/****************************************************************/
/*			The home menu: the front's models, then list 12		*/
/*			as models or as the menu's own works				*/
/****************************************************************/
void disp_menu( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
	if( Sys->home_mode == HOME_NETWORK ){
		obj_calc_list( 12 ) ;
		obj_disp_list( 12 ) ;
		return ;
	}
	w = Work_chain_top[12] ;
	if( !w ) return ;
	do {
		if( w->disp_flag ) menu_obj_disp( w ) ;
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The pause: list 13, a work with work2 set drawn		*/
/*			by the pause's own routine							*/
/****************************************************************/
void disp_pause( void )
{
	PLAYER_WORK *w ;

	scr_2d_matrix_set() ;
	obj_calc_list( 13 ) ;
	w = Work_chain_top[13] ;
	if( !w ) return ;
	do {
		if( w->disp_flag ){
			if( w->work2 ) pause_obj_disp( w ) ;
			else obj_disp( w, 13 ) ;
		}
		w = w->work_next ;
	} while( w ) ;
}

/****************************************************************/
/*			The same as disp_front_obj							*/
/****************************************************************/
void disp_front_obj2( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
	obj_disp_list( 11 ) ;
}

/****************************************************************/
/*			The end of the start demo: its sprite word			*/
/****************************************************************/
void disp_st_demo_end( void )
{
	spr_mes_put( 12, 12 ) ;
}
#endif

/****************************************************************/
/*			The fight's drawing, in the mode flash_flag_get		*/
/*			gives												*/
/****************************************************************/
void game_disp( void )
{
	int mode ;

	if( ( mode = flash_flag_get() ) ){
		if( mode == 1 ){
			far_obj2_disp() ;
			front_disp() ;
		} else {
			prio_disp() ;
			far_obj_disp() ;
			far_obj2_disp() ;
		}
	} else {
		prio_disp() ;
		if( !Sys->hyper_bg ){
			stage_disp() ;
			stage_obj_disp() ;
		}
		stage_obj2_disp() ;
		far_obj_disp() ;
		front_disp() ;
	}
	if( Sys->cpu_level_max == 1 ) spr_mark_disp() ;
	if( pl_counter_tag_invert_ck() ) nlInvertScreen() ;
}

/*==============================================================*/
/*			Draw the sprites, by priority						*/
/*==============================================================*/
static void prio_disp( void )
{
	int i, j ;
	PLAYER_WORK *w ;

	for( i = 0 ; i < PRIO_MAX ; i ++ ){
		for( j = 0 ; j < disp_prio_cnt[i] ; j ++ ){
			w = disp_prio_w[i][j] ;
			if( w->chain_no == CHAIN_PL ) pl_disp( w ) ;
			else ef_disp( w ) ;
		}
	}
}

/*==============================================================*/
/*			Draw a player's sprite								*/
/*==============================================================*/
static void pl_disp( PLAYER_WORK *w )
{
	Float sx, sy, sz ;
	Float k ;
	SPR_PRM *p ;
	int n ;

	if( !w->disp_flag ) return ;
	scr_matrix_set() ;
	nlMakeModelViewProjectMatrix( 640.0f, 480.0f ) ;
	nlScreenPoint( w->pos.x, w->pos.y, w->pos.z, &sx, &sy, &sz ) ;
	w->disp_x = sx ;
	w->disp_y = sy ;
	w->disp_z = prio_z[w->prio] + scr_work.eye[1].z * 0.1f ;
	w->disp_zm_x = DOT_X( w->scale.x ) ;
	w->disp_zm_y = DOT_Y( w->scale.y ) ;
	w->disp_ang = w->rot[2] ;
	w->disp_flip = w->disp_dir ;
	w->disp_list = 0 ;
	w->disp_ofs_x = w->rot_ofs_x ;
	w->disp_ofs_y = w->rot_ofs_y ;
	k = scr_work.eye[1].z / 812.3573f ;
	w->disp_zm_x /= k ;
	w->disp_zm_y /= k ;
	if( w->cg_zoom ){
		p = ( SPR_PRM * )w->char_adrs + w->cg_zoom ;
		w->disp_zm_x *= p->zm_x / 1000.0f ;
		w->disp_zm_y *= p->zm_y / 1000.0f ;
		w->disp_ang = ( Uint16 )( w->disp_ang + p->ang ) ;
		w->disp_ofs_x = p->ofs_x ;
		w->disp_ofs_y = p->ofs_y ;
		w->disp_flip ^= p->flip ;
	}
	n = sprite_disp( w ) ;
	Sys->spr_cnt += n ;
	prio_z[w->prio] += n * 0.001f ;
	if( w->pl_type == PL_SHUMA_GORATH ) sniper_ready_disp( w, k ) ;
}

/*==============================================================*/
/* Soft diamond for the pupil, floor flare and cooling embers. */
static void ray_glow( Float x, Float y, Float z, Float rx, Float ry, Uint32 color )
{
	NLVERTEX00 v[10] ;
	int i ;

	for( i = 0 ; i <= 4 ; i++ ){
		v[2*i].x = x ;
		v[2*i].y = y ;
		v[2*i].z = z ;
		v[2*i].col = color ;
		v[2*i+1].x = x + rx * nlCos( i * 0x4000 ) ;
		v[2*i+1].y = y + ry * nlSin( i * 0x4000 ) ;
		v[2*i+1].z = z ;
		v[2*i+1].col = 0x00ff00b0 ;
	}
	nlDispStripTrnsl( 10, v ) ;
}

/* A flat ring of light around (x, y): from col_in at radius in to col_out at radius out. */
static void ray_ring( Float x, Float y, Float z, Float in, Float out, Uint32 col_in, Uint32 col_out )
{
	NLVERTEX00 v[34] ;
	int i ;

	for( i = 0 ; i <= 16 ; i ++ ){
		Float c = nlCos( i * 0x1000 ), s = nlSin( i * 0x1000 ) ;

		v[2*i].x = x + in * c ;
		v[2*i].y = y + in * s ;
		v[2*i].z = z ;
		v[2*i].col = col_in ;
		v[2*i+1].x = x + out * c ;
		v[2*i+1].y = y + out * s ;
		v[2*i+1].z = z ;
		v[2*i+1].col = col_out ;
	}
	nlDispStripTrnsl( 34, v ) ;
}

/* The glow of a ready Sniper (pl2d_ready_ck), a halo in Mystic Ray's colour around his pupil, thin in the middle so that
   the eye shows through. The hyper's is wider and brighter, beats, and throws four turning rays. The pupil's place is
   the sprite's (pl2d_eye_tbl), moved, mirrored and turned as sprite_put (src/sprite.c) does its cells. */
static void sniper_ready_disp( PLAYER_WORK *w, Float zoom )
{
	int kind = pl2d_ready_ck( w ), no = w->spr_no & SPR_NO_MASK, tick = Sys->game_timer0, i, j ;
	Float x, y, z, r, beat, side = w->disp_flip ? 1.0f : -1.0f ;
	NLVERTEX00 v[6] ;
	Uint32 a ;

	if( !kind || w->spr_no == -1 || no >= sizeof( pl2d_eye_tbl ) / sizeof( pl2d_eye_tbl[0] ) ) return ;
	if( !pl2d_eye_tbl[no][0] && !pl2d_eye_tbl[no][1] ) return ;
	x = side * pl2d_eye_tbl[no][0] ;
	y = -pl2d_eye_tbl[no][1] ;
	if( w->disp_ang ){
		int ang = w->disp_flip ? -w->disp_ang : w->disp_ang ;
		Float ox = -side * w->disp_ofs_x, oy = w->disp_ofs_y ;
		Float fx = ( x - ox ) * w->disp_zm_x, fy = ( y - oy ) * w->disp_zm_y ;

		x = ox * w->disp_zm_x + fx * nlCos( ang ) + fy * nlSin( ang ) ;
		y = oy * w->disp_zm_y - fx * nlSin( ang ) + fy * nlCos( ang ) ;
	} else {
		x *= w->disp_zm_x ;
		y *= w->disp_zm_y ;
	}
	x += w->disp_x ;
	y += w->disp_y ;
	z = w->disp_z + 0.0005f ;	/* just before his first cell, behind what covers him (a larger z is further away) */
	if( kind == 1 ){
		beat = 0.5f + 0.5f * nlSin( tick * 0x300 ) ;
		r = ( 30.0f + 3.0f * beat ) * w->scale.x / zoom ;
		a = ( Uint32 )( 165 + 30 * beat ) << 24 ;
		ray_ring( x, y, z, 0.0f, r * 0.45f, 0x30ff9cff, a | 0xff5ce4 ) ;
		ray_ring( x, y, z, r * 0.45f, r, a | 0xff5ce4, 0x00f500c8 ) ;
		return ;
	}
	beat = 0.5f + 0.5f * nlSin( tick * 0x0c00 ) ;
	r = ( 42.0f + 12.0f * beat ) * w->scale.x / zoom ;
	a = ( Uint32 )( 165 + 60 * beat ) << 24 ;
	for( i = 0 ; i < 4 ; i ++ ){
		int ang = i * 0x4000 + tick * 0x100 ;
		Float c = nlCos( ang ), s = nlSin( ang ), wide = 5.0f * w->scale.x / zoom ;

		for( j = 0 ; j < 3 ; j ++ ){	/* from the halo's bright ring out to a point */
			v[2*j].x = x + c * r * 0.4f - s * wide * ( j - 1 ) ;
			v[2*j].y = y + s * r * 0.4f + c * wide * ( j - 1 ) ;
			v[2*j].z = z ;
			v[2*j].col = j == 1 ? a | 0xffc5ff : 0x00f500c8 ;
			v[2*j+1].x = x + c * r * 1.5f ;
			v[2*j+1].y = y + s * r * 1.5f ;
			v[2*j+1].z = z ;
			v[2*j+1].col = 0x00f500c8 ;
		}
		nlDispStripTrnsl( 6, v ) ;
	}
	ray_ring( x, y, z, 0.0f, r * 0.4f, 0x28ffc5ff, a | 0xff9cff ) ;
	ray_ring( x, y, z, r * 0.4f, r, a | 0xff9cff, 0x00f500c8 ) ;
}

static void ray_floor_disp( PLAYER_WORK *w, Float zoom )
{
	PL2D_RAY_W *trail = PL2D_RAY( w ) ;
	NLVERTEX00 v[2 * PL2D_TRAIL_TICKS] ;
	Float x, y, z, heat, scale = trail->radius / PL2D_RAY_RADIUS ;
	int i, n, age ;

	n = PL2D_TRAIL_TICKS - trail->age ;
	if( n > trail->count ) n = trail->count ;
	for( i = 0 ; i < n ; i++ ){
		age = trail->age + i ;
		heat = 1.0f - ( Float )age / PL2D_TRAIL_TICKS ;
		nlScreenPoint( trail->x[i] * 0.25f, trail->floor_y, w->pos.z, &x, &y, &z ) ;
		v[2*i].x = x ;
		v[2*i].y = y - heat * 10 * scale / zoom ;
		v[2*i].z = w->disp_z ;
		v[2*i].col = ( ( Uint32 )( 225 * heat ) << 24 ) | 0xff77df ;
		v[2*i+1] = v[2*i] ;
		v[2*i+1].y = y + heat * 4 * scale / zoom ;
		v[2*i+1].col = ( ( Uint32 )( 175 * heat ) << 24 ) | 0x750074 ;
		if( !age ){
			ray_glow( x, y, w->disp_z, 66 * scale / zoom, 20 * scale / zoom, 0xffffbaff ) ;
			ray_glow( x, y, w->disp_z, 24 * scale / zoom, 48 * scale / zoom, 0xffffffff ) ;
		} else {
			Float rise = age * ( 4 + ( ( trail->tick - age ) & 7 ) ) * heat * scale ;
			Float height = 14 * scale + rise ;
			ray_glow( x, y - height * 0.28f / zoom, w->disp_z, 19 * scale * heat / zoom,
				height / zoom, ( ( Uint32 )( 245 * heat ) << 24 ) | 0xf22bff ) ;
			ray_glow( x, y - rise / zoom, w->disp_z, 7 * scale * heat / zoom,
				16 * scale * heat / zoom, ( ( Uint32 )( 255 * heat ) << 24 ) | 0xffe8ff ) ;
		}
	}
	if( n > 1 ) nlDispStripTrnsl( 2 * n, v ) ;
}

/* Mystic Sniper's gathering rays: seven thin beams from the pupil, timer1 to the outermost on each side of the aim.
   They brighten as they close, and stop at the floor. */
static void sniper_gather_disp( PLAYER_WORK *w, Float zoom )
{
	PL2D_RAY_W *trail = PL2D_RAY( w ) ;
	Float scale = trail->radius / PL2D_SNIPER_RADIUS ;
	Float floor_dist = ( w->pos.y - trail->floor_y ) / zoom ;
	Float near_t = 1.0f - ( Float )w->timer1 / 0x2c00 ;
	NLVERTEX00 v[6] ;
	int i, j, layer ;

	if( near_t < 0.0f ) near_t = 0.0f ;
	for( i = -3 ; i <= 3 ; i ++ ){
		/* each trembles a little around its own place in the fan */
		int ang = i * w->timer1 / 3 + ( int )( nlSin( trail->tick * 0x1700 + i * 0x2900 ) * 0x120 ) ;
		Float c = nlCos( ang ), s = nlSin( ang ) ;
		Float dx = w->spd.x * c - w->spd.y * s, dy = -( w->spd.x * s + w->spd.y * c ) ;
		Float full = ( 620.0f + 60.0f * nlCos( i * 0x3700 + trail->tick * 0x900 ) ) / zoom, end = full ;

		if( dy > 0 && floor_dist < end * dy ) end = floor_dist / dy ;
		for( layer = 0 ; layer < 2 ; layer ++ ){
			Float r = ( layer ? 1.6f + near_t : 5.0f + 3.0f * near_t ) * scale / zoom ;
			Uint32 col = layer ? 0xffc5ff : 0xf500c8 ;
			Float a = layer ? 170 + 85 * near_t : 110 + 90 * near_t ;

			for( j = 0 ; j < 3 ; j ++ ){
				v[2*j].x = w->disp_x - dy * r * ( j - 1 ) ;
				v[2*j].y = w->disp_y + dx * r * ( j - 1 ) ;
				v[2*j].z = w->disp_z ;
				v[2*j].col = col | ( j == 1 ? ( Uint32 )a << 24 : 0 ) ;
				v[2*j+1] = v[2*j] ;
				v[2*j+1].x += dx * end ;
				v[2*j+1].y += dy * end ;
				v[2*j+1].col = col | ( j == 1 ? ( Uint32 )( a * ( 1.0f - end / full ) ) << 24 : 0 ) ;
			}
			nlDispStripTrnsl( 6, v ) ;
		}
	}
	ray_glow( w->disp_x, w->disp_y, w->disp_z, ( 10 + 22 * near_t ) * scale / zoom, ( 10 + 22 * near_t ) * scale / zoom, 0xd0ff9cff ) ;
}

/* The beam's body: a strip of ten columns that opens from a point at the pupil, round, to its full width. Each edge is
   clipped on its own, so that even a shallow beam ends flush with the floor. */
#define RAY_NOSE	1.7f	/* where it has its full width, in radii from the pupil */
static void ray_beam( PLAYER_WORK *w, Float zoom, Float radius, const Float *offsets, const Uint32 *colors )
{
	static const Float at[] = { -0.12f, 0.06f, 0.2f, 0.4f, 0.65f, 1.0f, 0.0f } ;
	static const Float open[] = { 0.0f, 0.3f, 0.52f, 0.76f, 0.93f, 1.0f, 1.0f } ;
	Float floor_dist = ( w->pos.y - PL2D_RAY( w )->floor_y ) / zoom ;
	Float dx = w->spd.x, dy = -w->spd.y ;
	NLVERTEX00 v[20] ;
	int i, j, k ;

	for( k = 0 ; k < 6 ; k ++ ){
		for( i = 0 ; i < 10 ; i ++ ){
			for( j = 0 ; j < 2 ; j ++ ){
				Float r = offsets[i] * radius * open[k + j] / zoom ;
				Float t = k + j == 6 ? 1200.0f : at[k + j] * RAY_NOSE * radius / zoom ;

				if( dy > 0 && floor_dist - dx * r < t * dy ) t = ( floor_dist - dx * r ) / dy ;
				v[2*i+j].x = w->disp_x + dx * t - dy * r ;
				v[2*i+j].y = w->disp_y + dy * t + dx * r ;
				v[2*i+j].z = w->disp_z ;
				v[2*i+j].col = colors[i] ;
			}
		}
		nlDispStripTrnsl( 20, v ) ;
	}
}

/* The light in the pupil that the beam comes out of: round, and little wider for a wide beam, so that the eye shows */
static void ray_root_glow( PLAYER_WORK *w, Float zoom, Float scale )
{
	Float r = ( 13.0f + 5.0f * scale ) / zoom ;

	ray_ring( w->disp_x, w->disp_y, w->disp_z, 0.0f, r * 0.4f, 0xffffffff, 0xe0ffe0ff ) ;
	ray_ring( w->disp_x, w->disp_y, w->disp_z, r * 0.4f, r, 0xe0ffe0ff, 0x00f500c8 ) ;
}

/* A ring of air about (x, y), flat to the way (dx, dy) by squash: 1 is round */
#define WIND_SEGS	40
static void wind_ring( Float x, Float y, Float z, Float dx, Float dy, Float squash, Float in, Float out, Uint32 col_in, Uint32 col_out )
{
	NLVERTEX00 v[2 * WIND_SEGS + 2] ;
	int i, k ;

	for( i = 0 ; i <= WIND_SEGS ; i ++ ){
		Float c = nlCos( i * 0x10000 / WIND_SEGS ) * squash, s = nlSin( i * 0x10000 / WIND_SEGS ) ;

		for( k = 0 ; k < 2 ; k ++ ){
			Float r = k ? out : in ;

			v[2*i+k].x = x + ( dx * c - dy * s ) * r ;
			v[2*i+k].y = y + ( dy * c + dx * s ) * r ;
			v[2*i+k].z = z ;
			v[2*i+k].col = k ? col_out : col_in ;
		}
	}
	nlDispStripTrnsl( 2 * WIND_SEGS + 2, v ) ;
}

/* The air the shot blows away from the eye, in its first frames: a round front that runs outwards, three rings around the
   beam that open as they go down it, seen from the side, and streaks that curl away between them. A drawing only. */
#define WIND_TICKS	12	/* frames each part lasts */
#define WIND_NONE	0x00d8ecff
static void sniper_wind_disp( PLAYER_WORK *w, Float zoom )
{
	Float dx = w->spd.x, dy = -w->spd.y, z = w->disp_z ;
	Float big = ( 0.6f + 0.4f * PL2D_RAY( w )->radius / PL2D_SNIPER_RADIUS ) / zoom ;
	int i, j, k, t = w->timer0 > 1 ? w->timer0 - 1 : 0 ;

	if( t < WIND_TICKS ){
		Float fade = 1.0f - ( Float )t / WIND_TICKS, e = 1.0f - fade * fade, r = ( 24.0f + 150.0f * e ) * big ;
		int way = nlAtan256( dy, dx ) * 0x100 ;

		wind_ring( w->disp_x, w->disp_y, z, dx, dy, 1.0f, r * ( 0.55f + 0.3f * e ), r, WIND_NONE, ( Uint32 )( 105 * fade ) << 24 | 0xf4faff ) ;
		wind_ring( w->disp_x, w->disp_y, z, dx, dy, 1.0f, r, r * 1.04f, ( Uint32 )( 170 * fade ) << 24 | 0xffffff, WIND_NONE ) ;
		for( i = 0 ; i < 10 ; i ++ ){	/* all round but for the beam's own way */
			int ang = way + 0x1c00 + i * 0x1400 + ( i * 7 % 5 - 2 ) * 0x140 ;
			Float from = ( 40.0f + ( i * 5 % 4 ) * 12.0f + 130.0f * e ) * big, step = ( 4.0f + ( i * 3 % 4 ) * 1.5f ) * ( 0.4f + 0.6f * fade ) * big ;
			NLVERTEX00 v[16] ;

			for( j = 0 ; j < 8 ; j ++ ){
				int a = ang + 0x1c0 * j ;
				Float c = nlCos( a ), s = nlSin( a ), at = from + step * j, thick = ( j < 4 ? j : 7 - j ) * 0.8f * big ;

				for( k = 0 ; k < 2 ; k ++ ){
					Float d = k ? thick : -thick ;

					v[2*j+k].x = w->disp_x + c * at - s * d ;
					v[2*j+k].y = w->disp_y + s * at + c * d ;
					v[2*j+k].z = z ;
					v[2*j+k].col = ( Uint32 )( 210 * fade ) << 24 | 0xeef8ff ;
				}
			}
			nlDispStripTrnsl( 16, v ) ;
		}
	}
	for( i = 0 ; i < 3 ; i ++ ){
		int age = t - 2 * i ;
		Float fade, e, r, at ;
		Uint32 rim ;

		if( age < 0 || age >= WIND_TICKS ) continue ;
		fade = 1.0f - ( Float )age / WIND_TICKS ;
		e = 1.0f - fade * fade ;
		r = ( 20.0f + ( 92.0f - 18.0f * i ) * e ) * big ;
		at = ( 14.0f + ( 26.0f + 62.0f * i ) * e ) * big ;
		rim = ( Uint32 )( 215 * fade ) << 24 | 0xf8fcff ;
		wind_ring( w->disp_x + dx * at, w->disp_y + dy * at, z, dx, dy, 0.3f, r * 0.68f, r, WIND_NONE, rim ) ;	/* a soft inside and a sharp rim */
		wind_ring( w->disp_x + dx * at, w->disp_y + dy * at, z, dx, dy, 0.3f, r, r * 1.05f, rim, WIND_NONE ) ;
	}
}

/* Mystic Sniper's shot: a white-hot core in a bright shell, wider in its first frames and thin in its last, with two
   filaments wound around it. */
static void sniper_disp( PLAYER_WORK *w, Float zoom )
{
	static const Float offsets[] = { -1.9f, -1, -0.78f, -0.5f, -0.3f, 0.3f, 0.5f, 0.78f, 1, 1.9f } ;
	static const Uint32 colors[] = { 0x00a000ff, 0xb0d000ff, 0xfff500c8, 0xffffa8ff, 0xffffffff,
		0xffffffff, 0xffffa8ff, 0xfff500c8, 0xb0d000ff, 0x00a000ff } ;
	PL2D_RAY_W *trail = PL2D_RAY( w ) ;
	NLVERTEX00 v[128] ;
	Float dx = w->spd.x, dy = -w->spd.y ;
	Float floor_dist = ( w->pos.y - trail->floor_y ) / zoom ;
	Float length = 1200.0f, scale, wide ;
	int i, side, left = trail->hold - w->timer0 ;

	if( trail->count ) ray_floor_disp( w, zoom ) ;
	if( w->routine_2 == PL2D_SNIPER_GATHER ) sniper_gather_disp( w, zoom ) ;
	if( w->routine_2 != PL2D_SNIPER_SHOT ) return ;
	wide = w->timer0 <= 1 ? 0.7f : w->timer0 <= 3 ? 1.3f : 1.0f + 0.06f * nlSin( trail->tick * 0x5000 ) ;
	if( left < 4 ) wide = 0.25f * ( left + 1 ) ;
	scale = trail->radius / PL2D_RAY_RADIUS * wide ;
	if( dy > 0 && floor_dist < length * dy ) length = floor_dist / dy ;
	sniper_wind_disp( w, zoom ) ;
	ray_beam( w, zoom, trail->radius * wide, offsets, colors ) ;
	for( side = -1 ; side <= 1 ; side += 2 ){
		int n = 0 ;

		for( i = 0 ; i < 64 ; i++ ){
			int phase = i * 0x0c00 - trail->tick * 0x1f00 ;
			Float t = i * 20.0f ;
			Float r = side * 15.0f * nlSin( phase ) * scale / zoom ;
			Float width = ( 1.6f + 1.2f * nlCos( phase ) * side ) * scale / zoom ;

			if( t > length ) t = length ;
			if( t < RAY_NOSE * trail->radius / zoom ) r *= t * zoom / ( RAY_NOSE * trail->radius ) ;	/* they too start at the pupil */
			if( dy * t + dx * r > floor_dist ) break ;
			v[n].x = w->disp_x + dx * t - dy * r ;
			v[n].y = w->disp_y + dy * t + dx * r ;
			v[n].z = w->disp_z ;
			v[n].col = 0xeaffc5ff ;
			v[n+1] = v[n] ;
			v[n+1].x -= dy * width ;
			v[n+1].y += dx * width ;
			v[n+1].col = 0x88ff00e2 ;
			n += 2 ;
			if( t >= length ) break ;
		}
		if( n >= 4 ) nlDispStripTrnsl( n, v ) ;
	}
	ray_root_glow( w, zoom, scale ) ;
}

/* Outer glow, bright rails and a dark purple axis. */
static void ray_disp( PLAYER_WORK *w, Float zoom )
{
	static const Float offsets[] = { -2, -1, -0.55f, -0.24f, -0.15f, 0.15f, 0.24f, 0.55f, 1, 2 } ;
	static const Uint32 colors[] = { 0x00a000ff, 0xe0f500ac, 0xfffffaff, 0xffffdfff, 0xff38004c,
		0xff38004c, 0xffffdfff, 0xfffffaff, 0xe0f500ac, 0x00a000ff } ;
	PL2D_RAY_W *trail = PL2D_RAY( w ) ;
	NLVERTEX00 v[128] ;
	Float dx = w->spd.x, dy = -w->spd.y ;
	Float floor_dist = ( w->pos.y - trail->floor_y ) / zoom ;
	Float length = 1200.0f ;
	Float scale = trail->radius / PL2D_RAY_RADIUS ;
	int i, side ;

	if( trail->count ) ray_floor_disp( w, zoom ) ;
	if( !w->atck_flag ) return ;
	if( dy > 0 && floor_dist < length * dy ) length = floor_dist / dy ;
	ray_beam( w, zoom, trail->radius, offsets, colors ) ;

	/* Two moving, irregular filaments. Their phase follows simulation
	   time, so pausing or redrawing a frame never advances the effect. */
	for( side = -1 ; side <= 1 ; side += 2 ){
		int n = 0 ;
		for( i = 0 ; i < 64 ; i++ ){
			int phase = i * 0x1b00 - trail->tick * 0x2500 + side * 0x3000 ;
			Float t = i * 20.0f ;
			Float r = side * ( 15 + 6 * nlSin( phase ) + 3 * nlCos( phase * 3 ) ) * scale / zoom ;
			Float width = side * ( 2 + 1.8f * nlCos( phase ) ) * scale / zoom ;
			if( t > length ) t = length ;
			if( t < RAY_NOSE * trail->radius / zoom ) r *= t * zoom / ( RAY_NOSE * trail->radius ) ;	/* they too start at the pupil */
			if( dy * t + dx * r > floor_dist ) break ;
			v[n].x = w->disp_x + dx * t - dy * r ;
			v[n].y = w->disp_y + dy * t + dx * r ;
			v[n].z = w->disp_z ;
			v[n].col = 0xeaffc5ff ;
			v[n+1] = v[n] ;
			v[n+1].x -= dy * width ;
			v[n+1].y += dx * width ;
			v[n+1].col = 0x88ff00e2 ;
			n += 2 ;
			if( t >= length ) break ;
		}
		if( n >= 4 ) nlDispStripTrnsl( n, v ) ;
	}
	ray_root_glow( w, zoom, scale ) ;
}

static void ef_disp( PLAYER_WORK *w )
{
	Float sx, sy, sz ;
	Float k ;
	SPR_PRM *p ;
	int n ;
	int prio ;

	if( !w->disp_flag ) return ;
	if( w->chain_no <= 0 ) return ;
	if( w->chain_no >= 5 ) return ;
	prio = w->prio ;
	nlScreenPoint( w->pos.x, w->pos.y, w->pos.z, &sx, &sy, &sz ) ;
	w->disp_x = sx ;
	w->disp_y = sy ;
	w->disp_z = prio_z[prio] + scr_work.eye[1].z * 0.1f ;
	w->disp_zm_x = DOT_X( w->scale.x ) ;
	w->disp_zm_y = DOT_Y( w->scale.y ) ;
	w->disp_ang = w->rot[2] ;
	w->disp_flip = w->disp_dir ;
	w->disp_list = 0 ;
	w->disp_ofs_x = w->rot_ofs_x ;
	w->disp_ofs_y = w->rot_ofs_y ;
	k = scr_work.eye[1].z / 812.3573f ;
	w->disp_zm_x /= k ;
	w->disp_zm_y /= k ;
	if( PL2D_IS_RAY( w ) ){
		if( PL2D_RAY( w )->kind == PL2D_RAY_SNIPER ) sniper_disp( w, k ) ;
		else ray_disp( w, k ) ;
		return ;
	}
	if( w->cg_zoom ){
		p = ( SPR_PRM * )pl_work[w->work_no].char_adrs + w->cg_zoom ;
		w->disp_zm_x *= p->zm_x / 1000.0f ;
		w->disp_zm_y *= p->zm_y / 1000.0f ;
		w->disp_ang = ( Uint16 )( w->disp_ang + p->ang ) ;
		w->disp_ofs_x = p->ofs_x ;
		w->disp_ofs_y = p->ofs_y ;
		w->disp_flip ^= p->flip ;
	}
	n = sprite_disp( w ) ;
	Sys->spr_cnt += n ;
	prio_z[prio] += n * 0.001f ;
}

/*==============================================================*/
/*			Draw the stage's model								*/
/*==============================================================*/
static void stage_disp( void )
{
	int *obj ;

	if( stage_no == 8 ) return ;
	obj = obj_stg->obj[0] ;
	scr_matrix_set() ;
	nlPushMatrix( 0 ) ;
	nlUnitMatrix() ;
#ifdef TARGET_DC
	/* the training's dome ends a little over the stage's top: past it the dome goes up with the camera, and its
	   grid rolls down the wall in place of the dome */
	if( stage_no == STAGE_TRAINING && scr_work.eye[0].y > EYE_CEILING ){
		nlTranslate( 0.0f, scr_work.eye[0].y - EYE_CEILING, 0.0f ) ;
		obj = training_dome_get( obj, obj_stg->obj[1], scr_work.eye[0].y - EYE_CEILING ) ;
	}
#endif
	stage_fade_set() ;
	nlObjPutUseViewMatrix( obj ) ;
	nlPopMatrix( 1 ) ;
}

/*==============================================================*/
static void stage_fade_set( void )
{
	nlObjPutSetFadeColor( bright_work.rate[1], bright_work.rate[2], bright_work.rate[3] ) ;
}

/*==============================================================*/
static void stage_obj_disp( void )
{
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
	obj_disp_list( 5 ) ;
}

/*==============================================================*/
static void stage_obj2_disp( void )
{
	scr_matrix_set() ;
	obj_calc_list( 6 ) ;
	obj_disp_list( 6 ) ;
}

/*==============================================================*/
static void far_obj_disp( void )
{
	scr_far_matrix_set() ;
	obj_calc_list( 7 ) ;
	obj_disp_list( 7 ) ;
	scr_far_matrix_set() ;
	obj_calc_list( 8 ) ;
	obj_disp_list( 8 ) ;
}

/*==============================================================*/
static void far_obj2_disp( void )
{
	scr_far_matrix_set() ;
	obj_calc_list( 9 ) ;
	obj_disp_list( 9 ) ;
}

/*==============================================================*/
/*			The effects drawn in front							*/
/*==============================================================*/
static void front_ef_disp( void )
{
	PLAYER_WORK *w ;

	w = Work_chain_top[CHAIN_FRONT] ;
	if( !w ) return ;
	do {
		if( w->disp_flag ) ef12_disp( w ) ;
		w = w->work_next ;
	} while( w ) ;
}

/*==============================================================*/
static void front_disp( void )
{
	scr_2d_matrix_set() ;
	obj_calc_list( 11 ) ;
#ifdef MVC2_FIGHT_HUD
	{
		FightHud hud ;
		if( host_hud_styles( &hud ) ){
			PLAYER_WORK *w ;
			for( w = Work_chain_top[CHAIN_PIT] ; w ; w = w->work_next ){
				if( !w->disp_flag || !w->obj ) continue ;
				/* what the PC HUD draws in its place still leaves its fade colour set: the library keeps the
				   last one in the saved state, and a frame run again is not drawn, so it takes Classic's way */
				if( gauge_hud_replace( w, &hud ) ) obj_fade_set( w ) ;
				else obj_disp_one( w, CHAIN_PIT ) ;
			}
		} else obj_disp_list( 11 ) ;
	}
#else
	obj_disp_list( 11 ) ;
#endif
	if( Sys->game_status == 64 ) return ;
	front_ef_disp() ;
}

/****************************************************************/
/*			Draw the fade's colour over the screen				*/
/****************************************************************/
void fade_disp( void )
{
	int i ;

	for( i = 0 ; i < 4 ; i ++ ) fade_vtx[i].col = fade_work.col ;
	nlDispStripCoordMode( 0 ) ;
	nlDispStripTrnsl( 4, fade_vtx ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "disp.c" End of File	*/
