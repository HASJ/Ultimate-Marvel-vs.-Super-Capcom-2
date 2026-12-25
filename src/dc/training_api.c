/* The training mode's bridge to the PC port (the port's Dreamcast build only): dc_training_api, the table of routines
   the port's training page and tools call (mvc2_training_api.h). They read the fight's state, the starting places,
   the settings, a snapshot of the fighters with their boxes on the screen, the dummy's state and a character's
   gauges and buffs, set them, reset the fight, run the tabbed training menu's pages and the jukebox, and reload a
   character's data file. */

#ifdef HOST_PORT
#ifdef TARGET_DC
#include "player.h"
#include "pl_bounce.h"
#include "pl_pds.h"
#include "pl_pbgc.h"
#include "pl_punish.h"
#include <stddef.h>
#include <stdint.h>
#include "pl05_def.h"
#include "pl07_def.h"
#include "pl0a_def.h"
#include "pl0f_def.h"
#include "pl25_def.h"
#include "pl26_def.h"
#include "pl2a_def.h"
#include "pl2c_def.h"
#include "pl2e_def.h"
#include "pl2f_def.h"
#include "pl31_def.h"
#include "pl32_def.h"
#include "pl33_def.h"
#include "pl34_def.h"
#include "pl03_mirror.h"
#include "shinobi.h"
#include "load.h"
#include "mvc2_training_api.h"

int tr_dummy_bypass_host = 0 ;
int tr_turbo_bypass_host = 0 ;

#define TR_CLOSE_GAP 120.0f
#define TR_DEG_ANG( n ) ( ( Sint32 )( ( n ) * 65536.0f / 360.0f + 0.5f ) & 0xffff )

extern int work_fail_take( char *buf, int cap ) ;	/* hit_work.c: the failed work allocations, MVC2_WORK_TRACE */
extern void training_restart_host( void ) ;
extern void rnd_set( Uint32 seed ) ;
extern Uint16 rnd_state_get( void ) ;
extern void nlRandomSeed( int seed ) ;
extern Uint32 stream_started_count( void ) ;
extern Sint32 stream_is_playing( void ) ;
extern Sint32 training_jukebox_host( Sint32 song, Sint32 play ) ;
extern Uint8 scr_fly_cam ;	/* scr.c: the Flying Screen camera taken this frame, the watch's g.fly_cam */
extern void scr_eye_x_set( int no, int spd ) ;
extern void scr_target_x_set( int no, int spd ) ;
extern void scr_edge_set( void ) ;
extern void sys_set_load( void ) ;
extern void training_rule_set_host( void ) ;
extern int training_menu_native_host( int op, int a, int b ) ;
extern int training_option_host( int f, int v, int write ) ;	/* pl_sw.c: a training option put at a value, the harness's tropt: */
extern void training_saved_set( const Sint8 *v ) ;
extern void training_saved_keep( void ) ;
extern int sprintf( char *s, const char *fmt, ... ) ;	/* the game's headers declare memset by hand and clash with <string.h>; the port gives the game these libc calls (gen_host.py LIBC) but not snprintf or strtoul */
extern unsigned long strlen( const char *s ) ;
extern int strcmp( const char *a, const char *b ) ;
extern int strncmp( const char *a, const char *b, unsigned long n ) ;
extern char *strchr( const char *s, int c ) ;
extern char *strcpy( char *d, const char *s ) ;
extern Uint8 dm_hit_rate_tbl[][20] ;
extern int pl_team_active_tag_lockout_get( int work_no ) ;
extern int pl_team_counter_tag_used_get( int work_no ) ;
extern Uint16 pl_counter_tag_input_options_host( const PLAYER_WORK *pl_w ) ;
extern int pl_team_active_tag_pending_get( int side ) ;
extern void pl_bounce_used_get( int work_no, int *gb, int *wb ) ;
extern void atck_plus_set( PLAYER_WORK *pl_w, int time, int pow ) ;
extern void def_plus_set( PLAYER_WORK *pl_w, int time, int pow ) ;
extern void armor_set( PLAYER_WORK *pl_w, Sint16 a, Sint8 b, Uint8 c ) ;
extern void armor_init( PLAYER_WORK *pl_w ) ;
extern void speed_up_set( PLAYER_WORK *pl_w, int time ) ;
extern void Timer_Gauge_Set( PLAYER_WORK *pl_w, Sint16 *timer, int no ) ;
extern void pl_color_set( PLAYER_WORK *pl_w, int no ) ;
extern void pl_gauge_add( PLAYER_WORK *pl_w, Sint16 no ) ;
extern char *file_name_tbl[] ;
extern Sint32 load_ck( void ) ;
extern void pl_data_load( PLAYER_WORK *pl_w, int no ) ;
extern int sprite_set_load( PLAYER_WORK *w, int no ) ;
extern void sprite_set_free( PLAYER_WORK *w, int no ) ;
extern void Push_work( PLAYER_WORK *w ) ;
extern void *shl05_00_set( PLAYER_WORK *pl_w ) ;
extern void *pls2f_01_set( PLAYER_WORK *pl_w ) ;
extern void *pls2f_02_set( PLAYER_WORK *pl_w ) ;
extern void *pls2f_03_set( PLAYER_WORK *pl_w ) ;
extern void *pls2f_04_set( PLAYER_WORK *pl_w ) ;

static int tr_req = 0 ;
static int tr_swap = 0 ;
static int tr_place_pending = 0 ;
static int tr_seen_not_fight = 0 ;

static int tr_combo_dmg[2] = { 0, 0 } ;
static int tr_last_dmg[2] = { 0, 0 } ;
static unsigned char tr_last_chip[2] = { 0, 0 } ;
static unsigned char tr_combo_sealed[2] = { 1, 1 } ;

void training_note_combo_reset_host( int at_side )
{
	if( at_side >= 0 && at_side <= 1 ) tr_combo_sealed[at_side] = 1 ;
}

void training_note_damage_host( int at_side, int dmg, int is_chip )
{
	if( at_side < 0 || at_side > 1 || dmg < 0 ) return ;
	tr_last_dmg[at_side] = dmg ;
	tr_last_chip[at_side] = is_chip ? 1 : 0 ;
	if( !is_chip ){
		if( tr_combo_sealed[at_side] ){
			tr_combo_dmg[at_side] = 0 ;
			tr_combo_sealed[at_side] = 0 ;
		}
		tr_combo_dmg[at_side] += dmg ;
	}
}

static int dc_training_reset_pending( void )
{
	return tr_req || tr_place_pending ;
}

/* A round of the training that ended in a knock-out (the no-knock-out rule is off for a pass of the harness's noheal token) and has
   not left the fight yet: the round's end steps (the end wait, the winner's pose, the fade, the exit) run in play_move (r_no_4 2),
   and the exit sets r_no_4 3, which play_end takes on to the next stage of the game. Until then training_restart_host brings the
   fight back as it does from the pause, so a reset is taken in these steps as it is in VS_FIGHT (training_host_frame). */
static int dc_training_round_over( void )
{
	return Sys != NULL && Sys->home_mode == HOME_TRAINING && Sys->r_no_0 == 2 && Sys->r_no_1 == 1 && Sys->r_no_2 == 2 &&
	       Sys->r_no_3 == 3 && Sys->r_no_4 == 2 && pause_work.pause_flag == 0 &&
	       ( vs_sys_work.vs_st == VS_END_WAIT || vs_sys_work.vs_st == VS_WIN || vs_sys_work.vs_st == VS_BONUS || vs_sys_work.vs_st == VS_EXIT ) ;
}

static int dc_training_state( void )
{
	if( Sys == NULL || Sys->home_mode != HOME_TRAINING || Sys->r_no_0 != 2 ){
		return MVC2_TRAINING_OFF ;
	}
	if( Sys->r_no_1 == 1 && Sys->r_no_2 == 2 && Sys->r_no_3 == 3 &&
	    vs_sys_work.vs_st == VS_FIGHT && pause_work.pause_flag == 0 &&
	    !dc_training_reset_pending() ){
		return MVC2_TRAINING_FIGHT ;
	}
	return MVC2_TRAINING_MODE ;
}

static void dc_training_request_reset( int place, int swap )
{
	if( dc_training_state() != MVC2_TRAINING_FIGHT && !dc_training_round_over() ) return ;
	if( dc_training_reset_pending() ) return ;
	if( place < MVC2_TRAINING_PLACE_CENTER || place > MVC2_TRAINING_PLACE_RIGHT ) return ;
	tr_req = place + 1 ;
	tr_swap = swap ? 1 : 0 ;
}

static void training_place_points( int place, int swap )
{
	int player = ( Sys->play_side & 1 ) ? 0 : 1 ;
	int dummy = 1 - player ;
	PLAYER_WORK *pw = vs_sys_work.team_w[player][0] ;
	PLAYER_WORK *dw = vs_sys_work.team_w[dummy][0] ;
	float wl = scr_work.stage_left + 35.0f ;
	float wr = scr_work.stage_right - 35.0f ;
	float px, dx ;

	if( place == MVC2_TRAINING_PLACE_LEFT ){
		dx = wl ;
		px = wl + TR_CLOSE_GAP ;
	} else if( place == MVC2_TRAINING_PLACE_RIGHT ){
		dx = wr ;
		px = wr - TR_CLOSE_GAP ;
	} else {
		px = -DOT_X( 128.0f ) ;
		dx = DOT_X( 128.0f ) ;
	}
	if( pw != NULL ){
		pw->pos.x = swap ? dx : px ;
		pw->spd.x = 0.0f ;
	}
	if( dw != NULL ){
		dw->pos.x = swap ? px : dx ;
		dw->spd.x = 0.0f ;
	}
	{
		float cx = ( px + dx ) * 0.5f ;
		float min_cx = scr_work.stage_left + 285.0f ;
		float max_cx = scr_work.stage_right - 285.0f ;

		if( cx < min_cx ) cx = min_cx ;
		if( cx > max_cx ) cx = max_cx ;
		scr_work.eye_goal.x = cx ;
		scr_work.target_goal.x = cx ;
		scr_eye_x_set( 0, 1 ) ;
		scr_target_x_set( 0, 1 ) ;
		scr_edge_set() ;
	}
}

int training_host_frame( void )
{
	if( Sys == NULL || Sys->home_mode != HOME_TRAINING || Sys->r_no_0 != 2 ){
		tr_req = 0 ;
		tr_swap = 0 ;
		tr_place_pending = 0 ;
		tr_seen_not_fight = 0 ;
		tr_dummy_bypass_host = 0 ;
		tr_turbo_bypass_host = 0 ;
		return 0 ;
	}
	if( tr_req && ( vs_sys_work.vs_st == VS_FIGHT || dc_training_round_over() ) ){
		tr_place_pending = tr_req ;
		tr_req = 0 ;
		tr_seen_not_fight = 0 ;
		tr_combo_dmg[0] = tr_combo_dmg[1] = 0 ;
		tr_last_dmg[0] = tr_last_dmg[1] = 0 ;
		tr_last_chip[0] = tr_last_chip[1] = 0 ;
		tr_combo_sealed[0] = tr_combo_sealed[1] = 1 ;
		if( tr_turbo_bypass_host ){	/* the headless measurement: every pass starts from the same random state, so a move's result does not depend on the passes before it */
			rnd_set( 1u ) ;
			nlRandomSeed( 1 ) ;
			Sys->game_timer0 = 0 ;
		}
		training_restart_host() ;
		return 1 ;
	}
	if( tr_place_pending ){
		if( vs_sys_work.vs_st != VS_FIGHT ){
			tr_seen_not_fight = 1 ;
		} else if( tr_seen_not_fight ){
			training_place_points( tr_place_pending - 1, tr_swap ) ;
			tr_place_pending = 0 ;
			tr_seen_not_fight = 0 ;
		}
	}
	return 0 ;
}

static void dc_training_get_points( MVC2_TRAINING_POINTS *out )
{
	int side ;

	if( out == NULL ) return ;
	memset( out, 0, sizeof( *out ) ) ;
	if( dc_training_state() != MVC2_TRAINING_FIGHT ) return ;
	for( side = 0 ; side < 2 ; side ++ ){
		PLAYER_WORK *pl_w = vs_sys_work.team_w[side][0] ;
		if( pl_w != NULL ){
			out->x[side] = pl_w->pos.x ;
			out->y[side] = pl_w->pos.y ;
			out->dir[side] = ( signed char )pl_w->pl_dir ;
		}
	}
	out->stage_left = scr_work.stage_left ;
	out->stage_right = scr_work.stage_right ;
}

/* the side's point character is free on the ground and not attacking */
static int dc_training_side_idle( int side )
{
	PLAYER_WORK *pw ;

	if( side < 0 || side > 1 || dc_training_state() != MVC2_TRAINING_FIGHT ) return 0 ;
	pw = vs_sys_work.team_w[side][0] ;
	if( pw == NULL ) return 0 ;
	return pw->routine_0 == PL_FIGHT && pw->routine_1 == PL_NORM &&
	       ( pw->act_st == N_STAND || pw->act_st == N_CROUCHING ) &&
	       pw->guard_timer == 0 && pw->hit_stop <= 0 ;
}

/* version, flags (1: the training menu's settings follow), the options, the button config, the training menu's */
#define TR_SETTINGS_VERSION MVC2_TR_BLOB_VERSION
#define TR_SETTINGS_BYTES ( 2 + ( int )sizeof( OPTION_WORK ) + 24 + TRAINING_TAIL_COUNT )
/* the host names the last bytes and the flags (MVC2_TR_BT_*, MVC2_TR_BLOB_*): the tail's order is the table's
   (training_setting_tbl in pl_sw.c, its tail column) */
_Static_assert( TRAINING_TAIL_COUNT == MVC2_TR_BLOB_TAIL, "the host's blob tail" ) ;
_Static_assert( TRAINING_SAVED_COUNT == MVC2_TR_SAVED_COUNT, "the host's saved settings" ) ;
_Static_assert( TRAINING_SETTING_COUNT == MVC2_TR_NF_COUNT + 2, "the host's native settings, and the gauge and the limitless counter-tags" ) ;

static int dc_training_get_settings( unsigned char *out, int cap )
{
	TRAINING_WORK *tw = &training_work ;
	int i, j, n = 0 ;

	if( out == NULL || cap < TR_SETTINGS_BYTES || Sys == NULL ) return 0 ;
	out[n ++] = TR_SETTINGS_VERSION ;
	out[n ++] = ( unsigned char )( Sys->home_mode == HOME_TRAINING ? ( 5 | ( tw->limit_counter_tags ? 2 : 0 ) ) : 0 ) ;
	memcpy( out + n, &option_w, sizeof( OPTION_WORK ) ) ;
	n += ( int )sizeof( OPTION_WORK ) ;
	for( i = 0 ; i < 2 ; i ++ ){
		for( j = 0 ; j < 6 ; j ++ ){
			out[n ++] = ( unsigned char )( button_cfg[i][j] & 0xff ) ;
			out[n ++] = ( unsigned char )( button_cfg[i][j] >> 8 ) ;
		}
	}
	/* the tail, MVC2_TR_BT_DUMMY_MODE to MVC2_TR_BT_DELAY_HYPER: each setting at its row's tail position */
	for( i = 0 ; i < TRAINING_SETTING_COUNT ; i ++ ){
		const TRAINING_SETTING *s = &training_setting_tbl[i] ;

		if( s->tail >= 0 ) out[n + s->tail] = ( unsigned char )*TRAINING_SETTING_AT( tw, s ) ;
	}
	n += TRAINING_TAIL_COUNT ;
	return n ;
}

/* the options as sys_set_load reads them (like the versus carry, system.c), then the training menu's over them */
static void dc_training_set_settings( const unsigned char *in, int len )
{
	TRAINING_WORK *tw = &training_work ;
	OPTION_WORK *ow = &option_w ;
	int i, j, n = 2 ;

	if( in == NULL || len < TR_SETTINGS_BYTES || in[0] != TR_SETTINGS_VERSION || Sys == NULL ) return ;
	memcpy( ow, in + n, sizeof( OPTION_WORK ) ) ;
	n += ( int )sizeof( OPTION_WORK ) ;
	conf_difficulty = ow->difficulty ;
	conf_round_time = ow->round_time ;
	conf_damage_level = ow->damage_level ;
	conf_speed_fix = ow->speed_fix ;
	conf_stereo = ow->stereo ;
	sys_set_load() ;
	for( i = 0 ; i < 2 ; i ++ ){
		for( j = 0 ; j < 6 ; j ++ ){
			button_cfg[i][j] = ( Uint16 )( in[n] | ( in[n + 1] << 8 ) ) ;
			n += 2 ;
		}
	}
	if( in[1] & 1 ){
		for( i = 0 ; i < TRAINING_SETTING_COUNT ; i ++ ){
			const TRAINING_SETTING *s = &training_setting_tbl[i] ;

			if( s->tail >= 0 ) *TRAINING_SETTING_AT( tw, s ) = ( Sint8 )in[n + s->tail] ;
		}
		n += TRAINING_TAIL_COUNT ;
		if( tw->auto_gauge < 0 || tw->auto_gauge > TRAINING_GAUGE_INFINITE ) tw->auto_gauge = TRAINING_GAUGE_NORMAL ;
		/* Recordings with no fight-rule flag used the match limit. */
		tw->limit_counter_tags = !( in[1] & 4 ) || ( in[1] & 2 ) ;
		if( Sys->home_mode == HOME_TRAINING ) training_saved_keep() ;	/* the training start after a canonical boot runs on them */
	}
	if( Sys->home_mode == HOME_TRAINING ){
		/* training's own rules over what sys_set_load put there, as the menu's training start sets them after it
		   (home_menu.c): no speed prompt and no timer at the select, no challenger */
		Sys->no_challenge_flag = -1 ;
		Sys->round_time_no = 3 ;
		Sys->speed_fix = 1 ;
		training_rule_set_host() ;	/* then the training menu's settings */
	}
}

typedef struct TR_MTX {
	float m[16] ;
} TR_MTX ;

static void tr_mtx_unit( TR_MTX *d )
{
	memset( d->m, 0, sizeof( d->m ) ) ;
	d->m[0] = d->m[5] = d->m[10] = d->m[15] = 1.0f ;
}

static void tr_mtx_mul( TR_MTX *d, const TR_MTX *a, const TR_MTX *b )
{
	TR_MTX t ;
	int r, c ;
	for( r = 0 ; r < 4 ; r ++ ){
		for( c = 0 ; c < 4 ; c ++ ){
			t.m[r * 4 + c] = a->m[r * 4] * b->m[c] + a->m[r * 4 + 1] * b->m[4 + c]
			               + a->m[r * 4 + 2] * b->m[8 + c] + a->m[r * 4 + 3] * b->m[12 + c] ;
		}
	}
	*d = t ;
}

static void tr_build_view_proj_conv( TR_MTX *out_full )
{
	VEC3 f, r, u, eye, obj ;
	TR_MTX view, shift, pers, proj, vp, conv ;
	Float len ;
	Sint32 fov_ang, half_fov ;
	Float focal ;
	Float znear = 0.1f, zfar = 12000.0f, aspect = 1.3333334f ;

	eye = scr_work.eye[0] ;
	obj = scr_work.target[0] ;

	f.x = eye.x - obj.x ;
	f.y = eye.y - obj.y ;
	f.z = eye.z - obj.z ;
	len = sqrtf( f.x * f.x + f.y * f.y + f.z * f.z ) ;
	if( len > 0.0f ){
		Float inv = 1.0f / len ;
		f.x *= inv ; f.y *= inv ; f.z *= inv ;
	}
	r.x = f.z ; r.y = 0.0f ; r.z = -f.x ;
	len = sqrtf( r.x * r.x + r.y * r.y + r.z * r.z ) ;
	if( len > 0.0f ){
		Float inv = 1.0f / len ;
		r.x *= inv ; r.y *= inv ; r.z *= inv ;
	} else {
		r.x = 1.0f ;
	}
	u.x = f.y * r.z - f.z * r.y ;
	u.y = f.z * r.x - f.x * r.z ;
	u.z = f.x * r.y - f.y * r.x ;

	tr_mtx_unit( &view ) ;
	view.m[0] = r.x ; view.m[1] = u.x ; view.m[2] = f.x ;
	view.m[4] = r.y ; view.m[5] = u.y ; view.m[6] = f.y ;
	view.m[8] = r.z ; view.m[9] = u.z ; view.m[10] = f.z ;
	view.m[12] = -( eye.x * r.x + eye.y * r.y + eye.z * r.z ) ;
	view.m[13] = -( eye.x * u.x + eye.y * u.y + eye.z * u.z ) ;
	view.m[14] = -( eye.x * f.x + eye.y * f.y + eye.z * f.z ) ;

	if( scr_work.roll != 0 ){
		TR_MTX rz ;
		tr_mtx_unit( &rz ) ;
		rz.m[0] = rz.m[5] = nlCos( scr_work.roll ) ;
		rz.m[1] = nlSin( scr_work.roll ) ;
		rz.m[4] = -rz.m[1] ;
		tr_mtx_mul( &view, &view, &rz ) ;
	}

	tr_mtx_unit( &shift ) ;
	shift.m[13] = scr_work.shift_y ;

	fov_ang = TR_DEG_ANG( scr_work.fov_x ) ;
	half_fov = fov_ang >> 1 ;
	focal = nlTan( half_fov ) ;
	if( fabsf( focal ) < 1e-6f ) focal = 1e-6f ;
	focal = 1.0f / focal ;

	memset( pers.m, 0, sizeof( pers.m ) ) ;
	pers.m[0] = focal ;
	pers.m[5] = aspect * focal ;
	pers.m[10] = ( znear + zfar ) / ( znear - zfar ) ;
	pers.m[11] = -1.0f ;
	pers.m[14] = znear * zfar * 2.0f / ( znear - zfar ) ;

	tr_mtx_mul( &proj, &pers, &shift ) ;
	tr_mtx_mul( &vp, &view, &proj ) ;

	memset( conv.m, 0, sizeof( conv.m ) ) ;
	conv.m[0] = 320.0f ;
	conv.m[5] = -240.0f ;
	conv.m[10] = -0.5f ;
	conv.m[12] = 320.0f ;
	conv.m[13] = 240.0f ;
	conv.m[14] = 0.5f ;
	conv.m[15] = 1.0f ;

	tr_mtx_mul( out_full, &vp, &conv ) ;
}

static int tr_project_point( const TR_MTX *mtx, float x, float y, float z, float *sx, float *sy )
{
	float w = x * mtx->m[3] + y * mtx->m[7] + z * mtx->m[11] + mtx->m[15] ;
	float inv_w ;
	if( w <= 0.001f ) return 0 ;
	inv_w = 1.0f / w ;
	*sx = ( x * mtx->m[0] + y * mtx->m[4] + z * mtx->m[8] + mtx->m[12] ) * inv_w ;
	*sy = ( x * mtx->m[1] + y * mtx->m[5] + z * mtx->m[9] + mtx->m[13] ) * inv_w ;
	return 1 ;
}

static void tr_emit_box( MVC2_TRAINING_SNAPSHOT *out, const TR_MTX *mtx, const PLAYER_WORK *w,
                         const HIT_BOX *b, int is_push, unsigned char kind, unsigned char active,
                         unsigned short flags )
{
	float cx, cy, hw, hh, x0, y0, x1, y1, sx0, sy0, sx1, sy1 ;
	MVC2_TR_BOX *dst ;

	if( out->box_count >= MVC2_TR_MAX_BOXES || b == NULL ) return ;
	if( is_push ){
		cx = w->pos.x + ( w->pl_dir ? -b->x : b->x ) * w->scale.x * 1.6666666f ;
		cy = w->pos.y + b->y * w->scale.y * 2.142857f ;
	} else {
		cx = w->pos.x + ( w->disp_dir ? -b->x : b->x ) * w->scale.x * 1.6666666f ;
		cy = w->pos.y - b->y * w->scale.y * 2.142857f ;
	}
	hw = fabsf( ( float )b->w * w->scale.x * 1.6666666f ) ;
	hh = fabsf( ( float )b->h * w->scale.y * 2.142857f ) ;
	if( hw <= 0.0f && hh <= 0.0f ) return ;

	if( !tr_project_point( mtx, cx - hw, cy + hh, w->pos.z, &sx0, &sy0 ) ) return ;
	if( !tr_project_point( mtx, cx + hw, cy - hh, w->pos.z, &sx1, &sy1 ) ) return ;
	x0 = sx0 < sx1 ? sx0 : sx1 ;
	x1 = sx0 > sx1 ? sx0 : sx1 ;
	y0 = sy0 < sy1 ? sy0 : sy1 ;
	y1 = sy0 > sy1 ? sy0 : sy1 ;

	dst = &out->boxes[out->box_count ++] ;
	dst->x0 = x0 ;
	dst->y0 = y0 ;
	dst->x1 = x1 ;
	dst->y1 = y1 ;
	dst->kind = kind ;
	dst->side = w->pl_no & 1 ;
	dst->work_no = w->work_no < 6 ? w->work_no : 255 ;
	dst->active = active ;
	dst->flags = flags ;
	dst->reserved = 0 ;
}

/* Strider hanging still on the wall (Kabe Hari Tsuki, stick_wait in src/s_pl05.c): he can act from here */
static int tr_stick_wait( const PLAYER_WORK *w )
{
	return w->pl_type == PL_STRIDER && w->act_st == N_SPECIAL && w->pl_sp_type == pl05_sp_kabe &&
	       w->routine_2 == 3 && w->timer1 == 0 ;
}

static int tr_fighter_actionable( const PLAYER_WORK *w )
{
	if( !w->be_flag || w->team_no != 0 || w->vital_new <= 0 || w->ko_flag ) return 0 ;
	if( w->routine_0 != PL_FIGHT || w->routine_1 != PL_NORM ) return 0 ;
	if( w->hit_stop || w->auto_guard_timer || w->guard_timer ) return 0 ;
	if( tr_stick_wait( w ) ) return 1 ;
	switch( w->act_st ){
	case N_STAND :
	case N_WALK :
	case N_JUMP_AIR :
	case N_LAND :
	case N_CROUCH :
	case N_CROUCHING :
	case N_STAND_UP :
	case N_TURN :
	case N_CROUCH_TURN :
	case N_SJUMP_AIR :
	case N_FLY :
	case N_AIR_DASH :
		return 1 ;
	case N_DASH :
		if( w->pl_type == PL_BLACKHEART && !w->cg_prm ) return 0 ;
		return 1 ;
	case N_GUARD :
		return ( w->guard_back_flag >= 0 && w->routine_2 != 3 ) ? 1 : 0 ;
	case N_AIR_GUARD :
		return ( w->guard_back_flag >= 0 && w->routine_2 != 2 ) ? 1 : 0 ;
	default :
		return 0 ;
	}
}

static int tr_dc_snapshot_active_atck( const PLAYER_WORK *w, const FRAME_BOX *fb )
{
	/* Match src/hit.c:84,91: negative atck_box2 (0x8000 bit set) is a throw/proximity/counter box, not an attack hitbox. */
	int has_box = ( ( fb->atck_box & BOX_MASK ) != 0 ) || ( fb->atck_box2 > 0 ) ;
	if( !has_box ) return 0 ;
	if( w->cg_atck_flag & CG_ATCK_ALL ) return ( w->cg_atck_flag & CG_ATCK_ON ) ? 1 : 0 ;
	return ( w->atck_flag != 0 ) ? 1 : 0 ;
}

/* MVC2_CS_READY_SNAPSHOT: 1 lets dc_training_get_snapshot succeed during VS_READY too, and dc_training_get_dummy_info and
   dc_training_get_char_state in a versus fight (default 0, so no other caller sees it) */
static int tr_ready_snapshot ;

/* MVC2_TR_SIDE.point_air_used: the game's counts of the jump, each cut to its two bits */
static unsigned char tr_air_used( const PLAYER_WORK *w )
{
	int dash = w->jump_dash_cnt, jump = w->air_jump_cnt & 0x7f, com = ( Uint8 )w->jump_com_cnt ;
	unsigned char u ;

	u = ( unsigned char )( ( dash > 3 ? 3 : dash ) | ( jump > 3 ? 3 : jump ) << 2 | ( com > 3 ? 3 : com ) << 4 ) ;
	if( !( w->jump_atk_cnt & JATK_P_MASK ) ) u |= MVC2_TR_AIR_NO_PUNCH ;
	if( !( w->jump_atk_cnt & JATK_K_MASK ) ) u |= MVC2_TR_AIR_NO_KICK ;
	return u ;
}

static int dc_training_get_snapshot( MVC2_TRAINING_SNAPSHOT *out )
{
	TR_MTX mtx ;
	int i, s, l ;
	unsigned char proj_atck[6] ;
	int lists[4] = { CHAIN_SHL, CHAIN_SHL_ST, CHAIN_PLS, CHAIN_PLS_ST } ;

	if( out == NULL ) return 0 ;
	memset( out, 0, sizeof( *out ) ) ;
	if( Sys == NULL || Sys->r_no_2 != 2 ) return 0 ;
	if( vs_sys_work.vs_st != VS_FIGHT && !( tr_ready_snapshot && vs_sys_work.vs_st == VS_READY ) ) return 0 ;

	tr_build_view_proj_conv( &mtx ) ;

	out->frame_counter = ( unsigned int )Sys->game_timer0 ;
	out->vs_st = vs_sys_work.vs_st ;
	out->game_stop = vs_sys_work.game_stop ;
	out->paused = pause_work.pause_flag ? 1 : 0 ;
	out->hyper_stop = ( pl_work[0].hyper_stop_flag || pl_work[1].hyper_stop_flag || vs_sys_work.game_stop ) ? 1 : 0 ;

	memset( proj_atck, 0, sizeof( proj_atck ) ) ;
	for( l = 0 ; l < 4 ; l ++ ){
		const PLAYER_WORK *w ;
		for( w = Work_chain_top[lists[l]] ; w != NULL ; w = w->work_next ){
			const FRAME_BOX *fb ;
			int owner ;
			unsigned short no ;
			unsigned char a_live, d_live ;

			if( w->frame_box == NULL || w->hit_box_tbl == NULL || ( !w->atck_flag && !w->dm_flag ) ) continue ;
			fb = w->frame_box ;
			owner = w->work_no < 6 ? w->work_no : 255 ;
			a_live = ( w->atck_flag != 0 && !w->hit_flag ) ? 1 : 0 ;
			d_live = ( w->dm_flag != 0 ) ? 1 : 0 ;

			no = ( unsigned short )( fb->atck_box & BOX_MASK ) ;
			if( no ){
				tr_emit_box( out, &mtx, w, &w->hit_box_tbl[no], 0, MVC2_TR_BOX_PROJ_ATCK, a_live, 0 ) ;
				if( owner < 6 && w->atck_flag != 0 ) proj_atck[owner] = 1 ;
			}
			if( fb->atck_box2 > 0 ){
				no = ( unsigned short )( fb->atck_box2 & BOX_MASK ) ;
				if( no ){
					tr_emit_box( out, &mtx, w, &w->hit_box_tbl[no], 0, MVC2_TR_BOX_PROJ_ATCK, a_live, 0 ) ;
					if( owner < 6 && w->atck_flag != 0 ) proj_atck[owner] = 1 ;
				}
			}
			if( d_live ){
				Sint16 bodies[4] ;
				int b ;
				bodies[0] = fb->body_box0 ;
				bodies[1] = fb->body_box1 ;
				bodies[2] = fb->body_box2 ;
				bodies[3] = ( Sint16 )fb->body_box3 ;
				for( b = 0 ; b < 4 ; b ++ ){
					unsigned short bno = ( unsigned short )( bodies[b] & BOX_MASK ) ;
					if( bno ){
						tr_emit_box( out, &mtx, w, &w->hit_box_tbl[bno], 0, MVC2_TR_BOX_PROJ_HURT, 1,
						             ( unsigned short )( ( ( unsigned short )bodies[b] >> 13 ) & 7 ) ) ;
					}
				}
			}
		}
	}

	for( i = 0 ; i < 6 ; i ++ ){
		const PLAYER_WORK *w = &pl_work[i] ;
		MVC2_TR_FIGHTER *f = &out->fighters[i] ;
		int gb = 0, wb = 0 ;
		int has_box = 0 ;

		f->work_no = ( unsigned char )i ;
		f->side = w->pl_no & 1 ;
		f->team_no = w->team_no ;
		f->char_no = w->pl_type ;
		f->dir = ( signed char )( w->pl_dir ? 1 : 0 ) ;
		f->vital = w->vital_new ;
		f->vital_red = w->vital_red ;
		f->vital_red_wait = w->vital_red_wait ;
		f->active_slot = w->be_flag ? 1 : 0 ;
		f->routine_0 = w->routine_0 ;
		f->routine_1 = w->routine_1 ;
		f->act_st = w->act_st ;
		f->team_type = w->team_type ;
		f->atck_no = w->atck_no ;
		f->cg_atck_flag = w->cg_atck_flag ;
		f->dm_flag = ( unsigned char )w->dm_flag ;
		f->x = w->pos.x ;
		f->y = w->pos.y ;
		f->anim_no = ( unsigned short )( ( w->char_no.b.grp << 8 ) | w->char_no.b.no ) ;
		f->active_tag_lockout = ( unsigned char )pl_team_active_tag_lockout_get( i ) ;
		f->counter_tag_used = ( unsigned char )pl_team_counter_tag_used_get( i ) ;
		pl_bounce_used_get( i, &gb, &wb ) ;
		f->gb_used = ( unsigned char )gb ;
		f->wb_used = ( unsigned char )wb ;
		f->nml_chained = w->nml_chained ? 1 : 0 ;
		f->hop_active = w->hop_active ? 1 : 0 ;
		f->shot_dash_cnt = ( w->pl_type == 3 ) ? ( ( const PL03_LOCAL_W * )w->tlocal )->shot_dash_cnt : 0 ;
		{	/* PDS: the flagged moves the combo on this fighter has used (the bits of lost are pl_pds.h's) */
			PDS_SLOT_INFO si ;
			int k ;
			f->pds_n = 0 ;
			for( k = 0 ; k < PDS_SLOTS && f->pds_n < MVC2_TR_PDS_MAX ; k ++ ){
				if( !pl_pds_slot_get( w, k, &si ) ) continue ;
				f->pds[f->pds_n].char_no = si.pl_type ;
				f->pds[f->pds_n].group = si.group ;
				f->pds[f->pds_n].cnt = si.cnt ;
				f->pds[f->pds_n].pct = si.pct ;
				f->pds[f->pds_n].free_uses = si.free_uses ;
				f->pds[f->pds_n].lost = si.lost ;
				f->pds[f->pds_n].kind = si.kind ;
				f->pds_n ++ ;
			}
		}

		if( w->be_flag ){
			f->actionable = ( unsigned char )tr_fighter_actionable( w ) ;
			f->in_hitstop = w->hit_stop ? 1 : 0 ;
			f->in_hitstun = ( w->routine_0 == PL_FIGHT && ( w->routine_1 == PL_DAMAGE || w->routine_1 == PL_CAUGHT ) ) ? 1 : 0 ;
			f->in_blockstun = ( w->routine_0 == PL_FIGHT && w->routine_1 == PL_NORM &&
			                    ( w->act_st == N_GUARD || w->act_st == N_AIR_GUARD ) && w->guard_timer > 0 ) ? 1 : 0 ;
			f->is_attacking = ( w->routine_0 == PL_FIGHT && !tr_stick_wait( w ) &&
			                    ( w->routine_1 == PL_CATCH ||
			                      w->act_st == N_NML_ATCK || w->act_st == N_SPECIAL ||
			                      w->act_st == N_SUPER || w->act_st == N_CMD_ATCK ||
			                      ( w->act_st == N_CHANGE && w->team_type == 8 ) ) ) ? 1 : 0 ;
			f->has_proj_box = proj_atck[i] ;

			if( w->hit_box_tbl != NULL ){
				if( w->frame_box != NULL ){
					const FRAME_BOX *fb = w->frame_box ;
					Sint16 bodies[4] ;
					int b ;
					unsigned char h_live = w->dm_flag ? 1 : 0 ;
					unsigned char a_live ;

					has_box = tr_dc_snapshot_active_atck( w, fb ) ;
					f->has_atck_box = ( unsigned char )has_box ;
					a_live = ( unsigned char )( ( w->atck_flag != 0 && has_box ) ? 1 : 0 ) ;

					if( ( fb->atck_box & BOX_MASK ) != 0 ){
						tr_emit_box( out, &mtx, w, &w->hit_box_tbl[fb->atck_box & BOX_MASK], 0,
						             MVC2_TR_BOX_ATCK, a_live, ( unsigned short )w->hit_flag ) ;
					}
					if( fb->atck_box2 > 0 ){
						tr_emit_box( out, &mtx, w, &w->hit_box_tbl[fb->atck_box2 & BOX_MASK], 0,
						             MVC2_TR_BOX_ATCK, a_live, ( unsigned short )w->hit_flag ) ;
					} else if( fb->atck_box2 < 0 ){
						unsigned short tno = ( unsigned short )( fb->atck_box2 & BOX_MASK ) ;
						if( tno ){
							tr_emit_box( out, &mtx, w, &w->hit_box_tbl[tno], 0,
							             MVC2_TR_BOX_THROW, a_live, 0 ) ;
						}
					}

					bodies[0] = fb->body_box0 ;
					bodies[1] = fb->body_box1 ;
					bodies[2] = fb->body_box2 ;
					bodies[3] = ( Sint16 )fb->body_box3 ;
					for( b = 0 ; b < 4 ; b ++ ){
						unsigned short bno = ( unsigned short )( bodies[b] & BOX_MASK ) ;
						if( bno ){
							tr_emit_box( out, &mtx, w, &w->hit_box_tbl[bno], 0, MVC2_TR_BOX_HURT, h_live,
							             ( unsigned short )( ( ( unsigned short )bodies[b] >> 13 ) & 7 ) ) ;
						}
					}

					if( fb->catch_box ){
						unsigned short cno = ( unsigned short )( fb->catch_box & BOX_MASK ) ;
						if( cno ){
							unsigned char c_live = ( h_live && !w->change_req && !w->team_no && w->catch_cnt < 2 && !w->routine_1 && !w->catch_ng_timer ) ? 1 : 0 ;
							tr_emit_box( out, &mtx, w, &w->hit_box_tbl[cno], 0, MVC2_TR_BOX_CATCH, c_live, 0 ) ;
						}
					}
					if( fb->catch_box2 > 0 ){
						unsigned short cno = ( unsigned short )( fb->catch_box2 & BOX_MASK ) ;
						if( cno ){
							unsigned char c_live = ( h_live && !w->change_req && !w->team_no && w->catch_cnt < 2 && !w->routine_1 && !w->catch_ng_timer ) ? 1 : 0 ;
							tr_emit_box( out, &mtx, w, &w->hit_box_tbl[cno], 0, MVC2_TR_BOX_CATCH, c_live, 0 ) ;
						}
					}
				}
				if( w->team_no == 0 && w->pl_stance <= STANCE_DOWN ){
					unsigned char p_live = ( !w->push_ng_timer && w->routine_1 != PL_CATCH ) ? 1 : 0 ;
					tr_emit_box( out, &mtx, w, &w->hit_box_tbl[PUSH_BOX + w->pl_stance], 1,
					             MVC2_TR_BOX_PUSH, p_live, 0 ) ;
				}
			}
		}
	}

	for( s = 0 ; s < 2 ; s ++ ){
		MVC2_TR_SIDE *sd = &out->sides[s] ;
		const PLAYER_WORK *pt = vs_sys_work.team_w[s][0] ;
		const PLAYER_WORK *opp = vs_sys_work.team_w[s ^ 1][0] ;
		int lv = 0, m, opp_in_combo = 0, ctags = 0 ;
		float pct ;

		sd->point_work_no = vs_sys_work.team_w[s][0] ? vs_sys_work.team_w[s][0]->work_no : ( unsigned char )s ;
		sd->assist1_work_no = vs_sys_work.team_w[s][1] ? vs_sys_work.team_w[s][1]->work_no : 255 ;
		sd->assist2_work_no = vs_sys_work.team_w[s][2] ? vs_sys_work.team_w[s][2]->work_no : 255 ;

		for( m = 0 ; m < 3 ; m ++ ){
			const PLAYER_WORK *mw = vs_sys_work.team_w[s][m] ;
			if( mw != NULL && mw->vital_new > 0 && !pl_team_counter_tag_used_get( mw->work_no ) ){
				ctags ++ ;
			}
			{
				const PLAYER_WORK *omw = vs_sys_work.team_w[s ^ 1][m] ;
				if( omw != NULL && omw->be_flag && ( omw->routine_1 == PL_DAMAGE || omw->routine_1 == PL_CAUGHT || omw->dm_hit_cnt > 0 ) ){
					opp_in_combo = 1 ;
				}
			}
		}
		if( vs_sys_work.combo_total[s] == 0 && !opp_in_combo ){
			tr_combo_sealed[s] = 1 ;
		}

		sd->counter_tags_left = ( unsigned char )ctags ;
		sd->active_tag_pending = ( unsigned char )pl_team_active_tag_pending_get( s ) ;
		sd->hyper_chain_cnt = ( unsigned char )vs_sys_work.hyper_chain_cnt[s] ;
		sd->combo_count = vs_sys_work.combo_total[s] ;
		sd->combo_damage = ( short )tr_combo_dmg[s] ;
		sd->last_hit_damage = ( short )tr_last_dmg[s] ;
		sd->last_hit_chip = tr_last_chip[s] ;
		if( pt != NULL && pt->be_flag ) sd->point_air_used = tr_air_used( pt ) ;
		sd->gauge = vs_sys_work.gauge[s] ;
		sd->gauge_level = vs_sys_work.gauge_level[s] ;

		if( opp != NULL ){
			lv = opp->dm_hit_cnt ;
			if( lv < 0 ) lv = 0 ;
			if( lv > 19 ) lv = 19 ;
		}
		pct = ( float )dm_hit_rate_tbl[0][lv] / 32.0f * 100.0f ;
		if( opp != NULL && ( m = pl_wall_splat_next_pct( opp, pct ) ) ) pct = ( float )m ;	/* the move after a wall splat: the step in the scaling's place (src/pl_bounce.c) */
		if( pt != NULL && pt->v_combi_cnt >= 2 ) pct *= 0.875f ;
		sd->damage_scale_pct = ( short )( pct + 0.5f ) ;
	}

	return 1 ;
}

static void tr_dummy_sides( int *out_dummy, int *out_player )
{
	int dummy = ( training_work.side > 0 )
		? ( 2 - training_work.side )
		: ( ( Sys != NULL && ( Sys->play_side & 1 ) ) ? 1 : 0 ) ;
	if( dummy < 0 || dummy > 1 ) dummy = 1 ;
	if( out_dummy ) *out_dummy = dummy ;
	if( out_player ) *out_player = 1 - dummy ;
}

static short tr_anim_remain( const PLAYER_WORK *w )
{
	const Sint8 *adrs ;
	int rem ;
	int end_flag ;
	int steps ;

	if( w == NULL || !w->be_flag || w->cg_adrs == NULL || w->char_adrs == NULL ) return 0 ;
	adrs = w->cg_adrs ;
	rem = ( w->cg_ctr > 0 ) ? ( int )( Uint8 )w->cg_ctr : 0 ;
	end_flag = ( int )( Uint8 )w->cg_end_flag ;
	steps = 0 ;
	while( !( end_flag & CG_END ) && rem < 120 && steps < 64 ){
		int ctr ;
		adrs += sizeof( CHAR_DATA ) ;
		ctr = ( int )( Uint8 )adrs[2] ;
		end_flag = ( int )( Uint8 )adrs[3] ;
		rem += ctr ;
		steps++ ;
	}
	if( rem > 120 ) rem = 120 ;
	return ( short )rem ;
}

static short tr_anim_total_frames( const PLAYER_WORK *w, int group, int no )
{
	const Uint32 *tbl ;
	const Sint8 *adrs ;
	int ctr ;
	int end_flag ;
	int total ;
	int steps ;

	if( w == NULL || w->char_adrs == NULL ) return 0 ;
	tbl = ( const Uint32 * )( w->char_adrs + w->char_ofs ) ;
	tbl = ( const Uint32 * )( w->char_adrs + tbl[group] ) ;
	adrs = ( const Sint8 * )( tbl[( Uint8 )no] + w->char_adrs ) ;
	ctr = ( int )( Uint8 )adrs[2] ;
	end_flag = ( int )( Uint8 )adrs[3] ;
	steps = 0 ;
	while( ctr == 0 && !( end_flag & CG_END ) && steps < 64 ){
		adrs += sizeof( CHAR_DATA ) ;
		ctr = ( int )( Uint8 )adrs[2] ;
		end_flag = ( int )( Uint8 )adrs[3] ;
		steps++ ;
	}
	total = ctr ;
	while( !( end_flag & CG_END ) && total < 120 && steps < 64 ){
		adrs += sizeof( CHAR_DATA ) ;
		ctr = ( int )( Uint8 )adrs[2] ;
		end_flag = ( int )( Uint8 )adrs[3] ;
		total += ctr ;
		steps++ ;
	}
	if( total > 120 ) total = 120 ;
	return ( short )total ;
}

static short tr_dummy_stun_remain( const PLAYER_WORK *w, short anim_remain )
{
	if( w == NULL || !w->be_flag ) return 0 ;
	if( w->routine_0 != PL_FIGHT || w->vital_new <= 0 || w->ko_flag ) return -1 ;
	if( tr_fighter_actionable( w ) ) return 0 ;

	if( w->routine_1 == PL_NORM && ( w->act_st == N_GUARD || w->act_st == N_AIR_GUARD ) ){
		if( w->act_st == N_GUARD && w->routine_2 == 3 ){
			int rem = ( w->timer0 < 27 ) ? ( 27 - w->timer0 ) : 0 ;
			return ( short )( rem + w->hit_stop ) ;
		}
		if( w->act_st == N_AIR_GUARD && w->routine_2 == 2 ){
			int rem = ( w->timer0 > 0 ) ? ( int )w->timer0 : 0 ;
			return ( short )( rem + w->hit_stop ) ;
		}
		if( w->guard_back_flag < 0 && w->guard_timer > 0 ){
			return ( short )( w->hit_stop + ( w->act_st == N_GUARD ? 28 : 29 ) ) ;
		}
		if( w->guard_timer > 0 ) return ( short )( w->guard_timer + w->hit_stop ) ;
		if( w->hit_stop > 0 ) return ( short )w->hit_stop ;
		if( w->guard_back_flag < 0 ) return anim_remain ;
		if( w->auto_guard_timer > 0 ) return ( short )w->auto_guard_timer ;
		return 0 ;
	}
	if( w->routine_1 == PL_DAMAGE ){
		if( w->dm_no == 0 || w->dm_no == 13 ){
			int rem = ( anim_remain > 0 ) ? ( int )( anim_remain - 1 ) : 0 ;
			return ( short )( rem + w->hit_stop + ( w->routine_2 == 0 ? 1 : 0 ) ) ;
		}
		return -1 ;
	}
	if( w->routine_1 == PL_NORM && w->act_st == N_DOWN ){
		if( w->routine_2 == 0 && !ABYSS_CK( w ) ){
			int down_rem = ( w->renda_cnt && w->down_timer > 0 ) ? ( int )w->down_timer : 1 ;
			int wakeup = ( int )tr_anim_total_frames( w, Char_Get_Up, 0 ) ;
			int total = down_rem + wakeup - 2 ;
			return ( short )( total > 0 ? total : 0 ) ;
		}
		return -1 ;
	}
	if( w->routine_1 == PL_NORM && w->act_st == N_GET_UP ){
		if( w->routine_2 == 0 ){
			int wakeup = ( int )tr_anim_total_frames( w, Char_Get_Up, 0 ) ;
			return ( short )( wakeup > 0 ? wakeup - 1 : 0 ) ;
		}
		return ( short )( anim_remain > 0 ? anim_remain - 1 : 0 ) ;
	}
	return -1 ;
}

static void dc_training_set_dummy_bypass( int on )
{
	tr_dummy_bypass_host = on ? 1 : 0 ;
}

static void dc_training_set_turbo_bypass( int on )
{
	tr_turbo_bypass_host = on ? 1 : 0 ;
}

static int dc_training_get_dummy_info( MVC2_TR_DUMMY_INFO *out )
{
	int dummy_side, player_side ;
	int i, l ;
	int opp_atk = 0 ;
	static const int lists[4] = { CHAIN_SHL, CHAIN_SHL_ST, CHAIN_PLS, CHAIN_PLS_ST } ;

	if( out == NULL || Sys == NULL ) return 0 ;
	{
		unsigned char *p = ( unsigned char * )out ;
		for( i = 0 ; i < ( int )sizeof( *out ) ; i++ ) p[i] = 0 ;
	}
	if( dc_training_state() != MVC2_TRAINING_FIGHT && !( tr_ready_snapshot && Sys->r_no_2 == 2 && ( vs_sys_work.vs_st == VS_FIGHT || vs_sys_work.vs_st == VS_READY ) ) ) return 0 ;

	tr_dummy_sides( &dummy_side, &player_side ) ;
	out->dummy_side = ( unsigned char )dummy_side ;
	out->player_side = ( unsigned char )player_side ;
	{
		Uint16 inputs = pl_counter_tag_input_options_host( vs_sys_work.team_w[dummy_side][0] ) ;
		if( inputs & KEY_LP ) out->counter_tag |= MVC2_TR_CT_A1 ;
		if( inputs & KEY_HP ) out->counter_tag |= MVC2_TR_CT_A2 ;
		if( inputs & KEY_RIGHT ) out->counter_tag |= MVC2_TR_CT_BACK_RIGHT ;
	}

	for( i = 0 ; i < 6 ; i++ ){
		const PLAYER_WORK *w = &pl_work[i] ;
		MVC2_TR_DUMMY_FIGHTER *f = &out->fighters[i] ;
		short anim_rem = tr_anim_remain( w ) ;

		f->pl_stance = ( unsigned char )w->pl_stance ;
		f->dm_no = ( unsigned char )w->dm_no ;
		/* The measurement harness reads a hard knockdown here: a reaction that ends lying down (the launch without
		   the air recovery, 2; the launch, 1, once something has refused its air recovery; the knock away, 10; the
		   sweep, 4; reaction 7; the slam, 17) whose ground recovery is gone (ukemi_flag 0: dm_buttobi_down,
		   dm_away_down, dm_sweep_move, dm_07_3 and dm_slam_down then leave the fighter down for the full time),
		   whatever took it: the hit row's own reaction 21 (dm_buttobi_ukemi_ng changes dm_no from 21 to 2 before the
		   snapshot), a row of air_hit_rules or ground_hit_rules, or a move's own code. A bounce
		   (src/pl_bounce.c) holds ukemi_flag at 0 while it flies, whatever it ends in: there the bounce says which
		   knockdown it is (hard only with a row of hard_down_rules). A knocked-out fighter is not counted. */
		if( !w->ukemi_flag && w->vital_new > 0
		 && ( ( w->dm_no == 2 && ( w->routine_1 == PL_DAMAGE || w->routine_1 == PL_CAUGHT ) )
		   || ( w->routine_1 == PL_DAMAGE && ( w->dm_no == 10 || w->dm_no == 4 || w->dm_no == 7 || w->dm_no == 17
		                                    || ( w->dm_no == 1 && w->recover_ng_flag ) ) ) )

		 && pl_bounce_down_kind( w ) != 0 ){
			f->reserved[0] = 21 ;
		}
		f->change_type = ( unsigned char )w->change_type ;
		f->routine_2 = ( unsigned char )w->routine_2 ;
		f->incoming = ( unsigned char )(
			( w->be_flag && w->team_no == 0 && w->routine_0 == PL_FIGHT &&
			  w->routine_1 == PL_NORM && w->act_st == N_JUMP_AIR &&
			  w->team_type == 2 && w->routine_3 == 1 ) ? 1 : 0 ) ;
		f->can_pushblock = ( unsigned char )( ( w->guard_back_flag > 0 && w->guard_timer > 0 ) ? 1 : 0 ) ;
		f->can_air_tech = ( unsigned char )pl_pds_can_air_tech( w ) ;
		f->can_ground_tech = ( unsigned char )(
			( w->be_flag && w->vital_new > 0 && w->routine_0 == PL_FIGHT &&
			  ( w->routine_1 == PL_DAMAGE || w->routine_1 == PL_CAUGHT ) &&
			  w->ukemi_flag > 0 && !w->fly_screen_flag ) ? 1 : 0 ) ;
		f->pl_personal = ( signed char )w->pl_personal ;
		f->guard_timer = ( short )w->guard_timer ;
		f->hit_stop = ( short )w->hit_stop ;
		f->down_timer = ( unsigned short )w->down_timer ;
		f->recover_timer = ( short )w->recover_timer ;
		f->anim_remain = anim_rem ;
		f->stun_remain = tr_dummy_stun_remain( w, anim_rem ) ;

		if( w->be_flag && w->pl_no == player_side && w->routine_0 == PL_FIGHT ){
			if( w->routine_1 == PL_CATCH ||
			    w->act_st == N_NML_ATCK || w->act_st == N_SPECIAL ||
			    w->act_st == N_SUPER || w->act_st == N_CMD_ATCK ||
			    ( w->act_st == N_CHANGE && w->team_type == 8 ) ||
			    ( w->cg_atck_flag & CG_ATCK_ALL ) ){
				opp_atk = 1 ;
			}
		}
	}

	if( !opp_atk ){
		for( l = 0 ; l < 4 && !opp_atk ; l++ ){
			const PLAYER_WORK *ew ;
			for( ew = Work_chain_top[lists[l]] ; ew != NULL ; ew = ew->work_next ){
				if( ew->pl_no == player_side && ew->atck_flag != 0 && !ew->hit_flag ){
					opp_atk = 1 ;
					break ;
				}
			}
		}
	}
	out->opp_attacking = ( unsigned char )opp_atk ;
	return 1 ;
}

typedef struct TR_PL29_LOCAL_W {
	Uint8	rush_col ;
	Sint8	flash ;
	Sint8	pw_timer ;
	Uint8	unk_03 ;
	Uint8	pw_on ;
	Uint8	pw_set ;
	Sint8	pw_used ;
	Sint8	pw_glow ;
	Uint8	unk_08[2] ;
	Sint16	rush_time ;
	Sint8	rush_hits ;
} TR_PL29_LOCAL_W ;

static void tr_clear_ruby_buff( PLAYER_WORK *w )
{
	w->atck_plus_timer = 0 ;
	w->atck_plus = 0 ;
	w->def_plus_timer = 0 ;
	w->def_plus = 0 ;
	w->speed_plus_timer = 0 ;
	if( w->speed_up_timer <= 0 ) w->speed_up_flag = 0 ;
	if( w->armor_timer_flag || ( !w->armor_flag && w->armor_timer > 0 ) ){
		w->armor_timer_flag = 0 ;
		w->armor_timer = 0 ;
		armor_init( w ) ;
	}
}

static void tr_clear_rogue_buff( PLAYER_WORK *w )
{
	w->armor_flag = 0 ;
	w->armor_timer = 0 ;
	w->armor_timer_flag = 0 ;
	armor_init( w ) ;
	w->atck_pow = 0 ;
	w->def_pow = 0 ;
	if( w->speed_plus_timer <= 0 ) w->speed_up_flag = 0 ;
	w->speed_up_timer = 0 ;
	w->obj_flag = 0 ;
	w->tlocal[TM_WAIT] = 0 ;
	w->tlocal[TM_POWER_1] = 0 ;
	w->tlocal[TM_POWER_2] = 0 ;
	w->tlocal[TM_POWER_3] = 0 ;
	w->tlocal[TM_POWER_4] = 0 ;
	w->tlocal[TM_POWER_5] = 0 ;
	w->tlocal[TM_POWER_7] = 0 ;
	w->tlocal[TM_POWER_8] = 0 ;
	w->tlocal[TM_POWER_9] = 0 ;
}

static void tr_clear_strider_orbs( PLAYER_WORK *w )
{
	PLAYER_WORK *ew = Work_chain_top[CHAIN_SHL] ;
	while( ew != NULL ){
		PLAYER_WORK *next = ew->work_next ;
		if( ew->master_w == w && ew->ef_no == 0x500 ){
			ew->timer0 = 0 ;
			ew->disp_flag = 0 ;
			Push_work( ew ) ;
		}
		ew = next ;
	}
	( ( PL05_LOCAL_W * )w->tlocal )->option_flag = 0 ;
}

/* the training fight, live or held by the pause: the training menu's page of the port's options (pl_sw.c) reads and
   sets the character states while the pause holds the fight */
static int tr_fight_or_held( void )
{
	if( dc_training_state() == MVC2_TRAINING_FIGHT ) return 1 ;
	return Sys != NULL && Sys->home_mode == HOME_TRAINING && Sys->r_no_0 == 2 && Sys->r_no_1 == 1 &&
	       Sys->r_no_2 == 2 && Sys->r_no_3 == 3 && vs_sys_work.vs_st == VS_FIGHT && pause_work.pause_flag &&
	       !dc_training_reset_pending() ;
}

/* live training fight (or paused training), or a live versus fight (same condition as dc_training_get_snapshot, so the
   READY step too once MVC2_CS_READY_SNAPSHOT is on) */
static int tr_any_fight_or_held( void )
{
	if( tr_fight_or_held() ) return 1 ;
	if( Sys == NULL || Sys->r_no_2 != 2 ) return 0 ;
	return vs_sys_work.vs_st == VS_FIGHT || ( tr_ready_snapshot && vs_sys_work.vs_st == VS_READY ) ;
}

/* The measuring harness's field watch (MVC2_MEASURE_WATCH, ports/port/training/training_measure.c): a list of fields of the
   six player works, of a work's own local work (tlocal) and of the game's globals, read each tick and printed as one line.
   MVC2_CS_WATCH_SET gives the list (a = the text, b = a buffer for the errors, one line each), MVC2_CS_WATCH_LINE has the
   line written (a = the buffer, b = its size). The port and this patch are both 32 bit programs, so the two addresses go
   through the two ints of set_char_state / get_char_state. The watch reads only; tr_watch_write below is the one writer. */
#define TRW_MAX 64	/* items in a list */
#define TRW_NAME 32	/* the item's text, who and field */
enum { TRW_S, TRW_U, TRW_F, TRW_P, TRW_G } ;	/* signed, unsigned, float, a pointer to a work, a global */
enum { TRW_WORK, TRW_LOCAL } ;	/* where a field is: the player work, its tlocal */
enum { TRG_REST, TRG_FREE, TRG_SLOW, TRG_KO0, TRG_KO1, TRG_HIT0, TRG_HIT1, TRG_EXCEP, TRG_XMODE, TRG_YMODE, TRG_EXSIDE, TRG_FLYCAM, TRG_HBIT0, TRG_HBIT1, TRG_HCNT0, TRG_HCNT1, TRG_COUNT } ;

typedef struct TR_WATCH_FIELD {
	const char *name ;
	Uint16 ofs ;
	Uint8 size ;
	Uint8 type ;
	Uint8 base ;
} TR_WATCH_FIELD ;

/* a field of PLAYER_WORK by its name: its type (signed, unsigned or float) from the declaration */
#define TRW_M( f ) ( ( ( PLAYER_WORK * )0 )->f )
#define TRW_AUTO( f ) { #f, offsetof( PLAYER_WORK, f ), sizeof( TRW_M( f ) ), \
	__builtin_types_compatible_p( __typeof__( TRW_M( f ) ), float ) ? TRW_F : ( ( __typeof__( TRW_M( f ) ) )-1 < 0 ? TRW_S : TRW_U ), TRW_WORK }
/* a member of an array or struct inside it, or one whose type the macro cannot test, with its type given */
#define TRW_AS( n, f, t ) { n, offsetof( PLAYER_WORK, f ), sizeof( TRW_M( f ) ), t, TRW_WORK }

static const TR_WATCH_FIELD tr_watch_fields[] = {
	/* state */
	TRW_AUTO( be_flag ), TRW_AUTO( pl_type ), TRW_AUTO( pl_no ), TRW_AUTO( chain_no ), TRW_AUTO( work_no ), TRW_AUTO( routine_0 ),
	TRW_AUTO( routine_1 ), TRW_AUTO( routine_2 ), TRW_AUTO( routine_3 ), TRW_AUTO( act_st ), TRW_AUTO( old_act_st ),
	TRW_AUTO( pl_stance ), TRW_AUTO( pl_sp_type ), TRW_AUTO( team_no ), TRW_AUTO( team_no_org ), TRW_AUTO( team_type ),
	TRW_AUTO( ko_flag ), TRW_AUTO( ef_no ), TRW_AUTO( type ), TRW_AUTO( sub_type ), TRW_AUTO( id ), TRW_AUTO( load_type ),
	TRW_AUTO( fly_flag ), TRW_AUTO( fly_screen_flag ), TRW_AUTO( float_flag ), TRW_AUTO( sjump_flag ), TRW_AUTO( wall_flag ),
	/* catch */
	TRW_AUTO( catch_type ), TRW_AUTO( catch_no ), TRW_AUTO( catch_cnt ), TRW_AUTO( catch_flag ), TRW_AUTO( catch_ng_timer ),
	TRW_AUTO( nml_catch_ng_timer ), TRW_AUTO( catch_dm_cnt ), TRW_AUTO( catch_atck_ng_timer ), TRW_AUTO( escape_timer ),
	TRW_AUTO( renda_timer ),
	TRW_AS( "catch_w", catch_w, TRW_P ), TRW_AS( "catch_pair", catch_pair, TRW_P ), TRW_AS( "dm_hit_w", dm_hit_w, TRW_P ),
	TRW_AS( "dm_at_w", dm_at_w, TRW_P ), TRW_AS( "em_w", em_w, TRW_P ), TRW_AS( "target_w", target_w, TRW_P ),
	TRW_AS( "ef_w", ef_w, TRW_P ), TRW_AS( "master_w", master_w, TRW_P ), TRW_AS( "em_atck_w", em_atck_w, TRW_P ),
	/* damage */
	TRW_AUTO( atck_flag ), TRW_AUTO( dm_flag ), TRW_AUTO( hit_flag ), TRW_AUTO( hit_box_no ), TRW_AUTO( hit_stop ),
	TRW_AUTO( atck_no ), TRW_AUTO( dm_atck_no ), TRW_AUTO( dm_no ), TRW_AUTO( dm_dir ), TRW_AUTO( dm_lv ), TRW_AUTO( dm_kind ),
	TRW_AUTO( dm_hit_cnt ), TRW_AUTO( combo_cnt ), TRW_AUTO( combo_dm_cnt ), TRW_AUTO( combo_kind ), TRW_AUTO( combo_hit_type ),
	TRW_AUTO( renda_cnt ), TRW_AUTO( down_timer ), TRW_AUTO( down_hit_flag ), TRW_AUTO( stun_cnt ), TRW_AUTO( dizzy_timer ),
	TRW_AUTO( recover_timer ), TRW_AUTO( recover_ng_flag ), TRW_AUTO( ukemi_flag ), TRW_AUTO( hit_ng_timer ),
	TRW_AUTO( guard_timer ), TRW_AUTO( guard_cnt ), TRW_AUTO( vital_new ), TRW_AUTO( vital_red ), TRW_AUTO( vital_dm ),
	/* armour, display and position */
	TRW_AUTO( armor_flag ), TRW_AUTO( armor_timer_flag ), TRW_AUTO( armor_timer ), TRW_AUTO( armor_back_timer ),
	TRW_AUTO( armor_cnt ), TRW_AUTO( armor_max ), TRW_AUTO( disp_flag ), TRW_AUTO( disp_dir ), TRW_AUTO( pl_dir ),
	TRW_AUTO( alpha ), TRW_AUTO( rot_ofs_x ), TRW_AUTO( rot_ofs_y ), TRW_AUTO( cg_type ), TRW_AUTO( cg_prm ),
	TRW_AS( "char_no", char_no, TRW_U ), TRW_AUTO( spr_no ), TRW_AUTO( ground_y ), TRW_AUTO( em_dist ), TRW_AUTO( prio ),
	TRW_AS( "rot0", rot[0], TRW_S ), TRW_AS( "rot1", rot[1], TRW_S ), TRW_AS( "rot2", rot[2], TRW_S ),
	TRW_AS( "pos_x", pos.x, TRW_F ), TRW_AS( "pos_y", pos.y, TRW_F ), TRW_AS( "spd_x", spd.x, TRW_F ),
	TRW_AS( "spd_y", spd.y, TRW_F ), TRW_AS( "acc_y", acc.y, TRW_F ),
	/* timers */
	TRW_AUTO( timer0 ), TRW_AUTO( timer1 ), TRW_AUTO( delay_flag ), TRW_AUTO( delay_timer ), TRW_AUTO( hyper_bg ),
	TRW_AUTO( hyper_bg_tm ), TRW_AUTO( hyper_stop_flag ), TRW_AUTO( hyper_stop_timer ), TRW_AUTO( wall_hit_flag ),
	TRW_AUTO( wall_ng_timer ), TRW_AUTO( wall_wide_timer ), TRW_AUTO( jump_atk_cnt ), TRW_AUTO( jump_com_cnt ),
	TRW_AUTO( jump_dash_cnt ), TRW_AUTO( air_jump_cnt ), TRW_AUTO( sp_ng_timer ), TRW_AUTO( atck_ng_timer ),
	TRW_AUTO( team_ng_timer ), TRW_AUTO( push_ng_timer ), TRW_AUTO( guard_ng_timer ), TRW_AUTO( cancel_timer ),
	TRW_AUTO( atck_plus_timer ), TRW_AUTO( def_plus_timer ), TRW_AUTO( speed_up_timer ), TRW_AUTO( speed_plus_timer ),
	TRW_AUTO( stop_move_flag ), TRW_AUTO( stop_move_timer ), TRW_AUTO( partner_no ), TRW_AUTO( change_req ),
	/* the computer's player (em_play, src/em_play.c): a set: token sets cpu_flag to hand a side to it */
	TRW_AUTO( cpu_flag ), TRW_AUTO( cpu_routine_1 ), TRW_AUTO( cpu_routine_2 ), TRW_AUTO( cpu_routine_3 ), TRW_AUTO( cpu_cmd ),
	TRW_AUTO( cpu_cmd_old ), TRW_AUTO( cpu_lv ), TRW_AUTO( cpu_lock_flag ), TRW_AUTO( cpu_ev_lv ),
	/* the one local-work field the spec names: Wolverine's (character 07) */
	{ "hold_st", offsetof( PL07_LOCAL_W, hold_st ), sizeof( ( ( PL07_LOCAL_W * )0 )->hold_st ), TRW_S, TRW_LOCAL },
} ;
#define TRW_FIELDS ( sizeof( tr_watch_fields ) / sizeof( tr_watch_fields[0] ) )

static const char *const tr_watch_globals[TRG_COUNT] = {
	"work_rest_cnt", "work_free_ctr", "slow_bit", "ko_cnt0", "ko_cnt1", "hit_work_cnt0", "hit_work_cnt1", "scr_excep",
	"scr_x_mode", "scr_y_mode", "scr_excep_side", "fly_cam", "hyper_bit0", "hyper_bit1", "hyper_cnt0", "hyper_cnt1",
} ;

typedef struct TR_WATCH_ITEM {
	Uint8 who ;	/* 0 to 5: p1, p2, p1a, p1b, p2a, p2b by the slot in vs_sys_work.team_w; 6 the globals */
	Uint8 type ;
	Uint8 size ;
	Uint8 base ;
	Uint16 ofs ;	/* the field's offset, or the global's TRG_ */
	char text[TRW_NAME] ;	/* as written in the list: it names the value in the line */
} TR_WATCH_ITEM ;

static TR_WATCH_ITEM tr_watch_item[TRW_MAX] ;
static int tr_watch_count ;

static void tr_watch_err( char *err, int cap, const char *what, const char *tok )
{
	char line[160] ;	/* what is under 60 characters and tok under TRW_NAME, bar a list too long to hold, which is cut here */
	int n ;

	if( err == NULL || cap < 2 ) return ;
	n = ( int )strlen( err ) ;
	if( strlen( what ) + strlen( tok ) > 100 ) return ;
	sprintf( line, "%s '%s'", what, tok ) ;
	if( n + ( int )strlen( line ) + ( n ? 1 : 0 ) >= cap ) return ;	/* no room: the first lines have said it */
	if( n ) err[n ++] = '\n' ;
	strcpy( err + n, line ) ;
}

/* one "<who>.<field>" token into an item; 0 and a line in err when it is not one */
static int tr_watch_parse( const char *tok, TR_WATCH_ITEM *it, char *err, int cap )
{
	static const char *const whos[] = { "p1", "p2", "p1a", "p1b", "p2a", "p2b", "g" } ;
	const char *dot = strchr( tok, '.' ) ;
	const char *f ;
	char who[8] ;
	int i, wi = -1, n ;

	if( strlen( tok ) >= TRW_NAME ){ tr_watch_err( err, cap, "item too long", tok ) ; return 0 ; }
	if( dot == NULL || dot - tok >= ( int )sizeof who ){ tr_watch_err( err, cap, "not who.field", tok ) ; return 0 ; }
	memcpy( who, tok, dot - tok ) ;
	who[dot - tok] = 0 ;
	for( i = 0 ; i < 7 ; i ++ ) if( !strcmp( who, whos[i] ) ) wi = i ;
	if( wi < 0 ){ tr_watch_err( err, cap, "unknown who", tok ) ; return 0 ; }
	f = dot + 1 ;
	memset( it, 0, sizeof *it ) ;
	it->who = ( Uint8 )wi ;
	strcpy( it->text, tok ) ;
	if( wi == 6 ){
		for( i = 0 ; i < TRG_COUNT ; i ++ ){
			if( !strcmp( f, tr_watch_globals[i] ) ){ it->type = TRW_G ; it->ofs = ( Uint16 )i ; return 1 ; }
		}
		tr_watch_err( err, cap, "unknown global", tok ) ;
		return 0 ;
	}
	if( ( !strncmp( f, "w+", 2 ) && ( n = 2 ) ) || ( !strncmp( f, "lw+", 3 ) && ( n = 3 ) ) ){
		/* a raw read: <offset in hex>:<1, 2 or 4>, in the work (PLAYER_WORK) or in its tlocal */
		const char *end = f + n ;
		unsigned long ofs = 0 ;
		int sz = 0, local = f[0] == 'l' ;
		unsigned long room = local ? sizeof( ( ( PLAYER_WORK * )0 )->tlocal ) : sizeof( PLAYER_WORK ) ;

		while( ( *end >= '0' && *end <= '9' ) || ( *end >= 'a' && *end <= 'f' ) || ( *end >= 'A' && *end <= 'F' ) ){
			ofs = ofs * 16 + ( *end <= '9' ? *end - '0' : ( *end | 0x20 ) - 'a' + 10 ) ;
			end ++ ;
			if( ofs > 0xffff ) break ;
		}
		if( end == f + n || ofs > 0xffff || *end != ':' || end[1] == 0 || end[2] != 0 ) sz = 0 ;
		else sz = end[1] - '0' ;
		if( sz != 1 && sz != 2 && sz != 4 ){ tr_watch_err( err, cap, "bad raw read (w+<hex>:<1|2|4>)", tok ) ; return 0 ; }
		if( ofs + sz > room ){ tr_watch_err( err, cap, "raw read past the work", tok ) ; return 0 ; }
		it->type = TRW_U ;
		it->size = ( Uint8 )sz ;
		it->base = local ? TRW_LOCAL : TRW_WORK ;
		it->ofs = ( Uint16 )ofs ;
		return 1 ;
	}
	for( i = 0 ; i < ( int )TRW_FIELDS ; i ++ ){
		if( !strcmp( f, tr_watch_fields[i].name ) ){
			it->type = tr_watch_fields[i].type ;
			it->size = tr_watch_fields[i].size ;
			it->base = tr_watch_fields[i].base ;
			it->ofs = tr_watch_fields[i].ofs ;
			return 1 ;
		}
	}
	tr_watch_err( err, cap, "unknown field", tok ) ;
	return 0 ;
}

/* the list as the harness wrote it, one "<who>.<field>" a comma; the items that are good are kept, each bad one is a line in err */
static int tr_watch_set( const char *spec, char *err, int cap )
{
	char buf[2048], *tok, *next ;

	tr_watch_count = 0 ;
	if( err != NULL && cap > 0 ) err[0] = 0 ;
	if( spec == NULL ) return 0 ;
	if( strlen( spec ) >= sizeof buf ){ tr_watch_err( err, cap, "list too long", "" ) ; return 0 ; }
	strcpy( buf, spec ) ;
	for( tok = buf ; tok != NULL ; tok = next ){
		next = strchr( tok, ',' ) ;
		if( next != NULL ) *next ++ = 0 ;
		while( *tok == ' ' ) tok ++ ;
		if( *tok == 0 ){ tr_watch_err( err, cap, "empty item", "" ) ; continue ; }
		if( tr_watch_count >= TRW_MAX ){ tr_watch_err( err, cap, "too many items", tok ) ; continue ; }
		if( tr_watch_parse( tok, &tr_watch_item[tr_watch_count], err, cap ) ) tr_watch_count ++ ;
	}
	return tr_watch_count ;
}

/* a pointer to a work as the work number it points to: -1 for NULL, -2 for one that is neither a player's work nor in the pool */
static int tr_watch_work_no( const PLAYER_WORK *p )
{
	if( p == NULL ) return -1 ;
	if( ( p >= &pl_work[0] && p < &pl_work[6] ) ||
	    ( ( const Uint8 * )p >= ( const Uint8 * )Global_work && ( const Uint8 * )p < ( const Uint8 * )&Global_work[WORK_MAX] ) ){
		return p->work_no ;
	}
	return -2 ;
}

static int tr_watch_global( const TR_WATCH_ITEM *it, char *out, int cap )
{
	switch( it->ofs ){
	case TRG_REST : return sprintf( out, "%d", work_rest_cnt ) ;
	case TRG_FREE : return sprintf( out, "%d", Work_free_ctr ) ;
	case TRG_SLOW : return sprintf( out, "%u", ( unsigned )vs_sys_work.slow_bit ) ;
	case TRG_KO0 : return sprintf( out, "%d", vs_sys_work.ko_cnt[0] ) ;
	case TRG_KO1 : return sprintf( out, "%d", vs_sys_work.ko_cnt[1] ) ;
	/* the frame's hit works: hit_ck0 ends in hit_work_next, which moves hit_work_cnt to hit_work_old and clears it, so by the
	   time the harness reads (after the tick) hit_work_cnt is always 0 and hit_work_old holds the count the tick had */
	case TRG_HIT0 : return sprintf( out, "%d", hit_work_old[0] ) ;
	case TRG_HIT1 : return sprintf( out, "%d", hit_work_old[1] ) ;
	case TRG_EXCEP : return sprintf( out, "%d/%d", scr_work.x_mode, scr_work.y_mode ) ;	/* the camera's move modes, across / up and down (scr_excep_set) */
	case TRG_XMODE : return sprintf( out, "%d", scr_work.x_mode ) ;
	case TRG_YMODE : return sprintf( out, "%d", scr_work.y_mode ) ;
	case TRG_FLYCAM : return sprintf( out, "%d", scr_fly_cam ) ;	/* 1 when scr_mode_move took the Flying Screen camera this tick (src/scr.c) */
	/* each side's hyper combo chain (act_st_set, src/pl_act.c, writes them at an N_SUPER): the bits of the players in it, and the count */
	case TRG_HBIT0 : return sprintf( out, "%u", ( unsigned )vs_sys_work.hyper_bit[0] ) ;
	case TRG_HBIT1 : return sprintf( out, "%u", ( unsigned )vs_sys_work.hyper_bit[1] ) ;
	case TRG_HCNT0 : return sprintf( out, "%u", ( unsigned )vs_sys_work.hyper_cnt[0] ) ;
	case TRG_HCNT1 : return sprintf( out, "%u", ( unsigned )vs_sys_work.hyper_cnt[1] ) ;
	default : return sprintf( out, "%d", scr_work.excep_side ) ;
	}
}

/* the line's items, " <text>=<value>" each, into buf; its length */
static int tr_watch_line( char *buf, int cap )
{
	int i, n = 0 ;

	if( buf == NULL || cap < 2 ) return 0 ;
	buf[0] = 0 ;
	for( i = 0 ; i < tr_watch_count && n < cap - 1 ; i ++ ){
		const TR_WATCH_ITEM *it = &tr_watch_item[i] ;
		char val[48] ;
		const PLAYER_WORK *w = NULL ;
		const Uint8 *base ;
		Sint32 sv = 0 ;
		Uint32 uv = 0 ;

		if( it->type == TRW_G ){
			tr_watch_global( it, val, sizeof val ) ;
		} else {
			static const Uint8 slot[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 2 }, { 1, 1 }, { 1, 2 } } ;
			w = vs_sys_work.team_w[slot[it->who][0]][slot[it->who][1]] ;
			if( w == NULL ){
				strcpy( val, "-" ) ;
			} else {
				base = ( const Uint8 * )w + ( it->base == TRW_LOCAL ? offsetof( PLAYER_WORK, tlocal ) : 0 ) + it->ofs ;
				if( it->type == TRW_F ){
					float fv ;
					memcpy( &fv, base, sizeof fv ) ;
					sprintf( val, "%.2f", fv ) ;
				} else if( it->type == TRW_P ){
					const PLAYER_WORK *pw ;
					memcpy( &pw, base, sizeof pw ) ;
					sprintf( val, "%d", tr_watch_work_no( pw ) ) ;
				} else {
					if( it->size == 1 ){ Uint8 v ; memcpy( &v, base, 1 ) ; sv = ( Sint8 )v ; uv = v ; }
					else if( it->size == 2 ){ Uint16 v ; memcpy( &v, base, 2 ) ; sv = ( Sint16 )v ; uv = v ; }
					else { Uint32 v ; memcpy( &v, base, 4 ) ; sv = ( Sint32 )v ; uv = v ; }
					if( it->type == TRW_S ) sprintf( val, "%d", ( int )sv ) ;
					else sprintf( val, "%u", ( unsigned )uv ) ;
				}
			}
		}
		{
			char piece[TRW_NAME + 56] ;
			sprintf( piece, " %s=%s", it->text, val ) ;
			if( n + ( int )strlen( piece ) >= cap ){	/* no room for it: the line says so, not just ends */
				if( n + 4 < cap ) strcpy( buf + n, " ..." ) ;
				break ;
			}
			strcpy( buf + n, piece ) ;
			n += ( int )strlen( piece ) ;
		}
	}
	return n < cap ? n : cap - 1 ;
}

/* The harness's set: / seton: tokens (MVC2_CS_WATCH_WRITE): one field the watch can name, written with the value of a text. The item
   goes through tr_watch_parse, so it is the watch's own syntax and table; the value is cut to the field's size and signedness (a
   value past 32 bits is refused). Refused: the globals and the pointers to a work (a field the game follows). With rq->check the
   item and the value are only tested, which needs no fight. */
static int tr_write_value( const char *s, int is_float, double *fv, long long *iv )
{
	int neg = 0, hex = 0 ;
	unsigned long long u = 0 ;
	int digits = 0 ;

	if( is_float ){
		/* a decimal: sign, digits, one point, digits; no exponent, no hex, no inf */
		const char *p = s ;
		double v = 0.0, frac = 0.1 ;
		int point = 0 ;
		if( *p == '-' || *p == '+' ){ neg = *p == '-' ; p ++ ; }
		for( ; *p ; p ++ ){
			if( *p >= '0' && *p <= '9' ){
				digits ++ ;
				if( point ){ v += ( *p - '0' ) * frac ; frac *= 0.1 ; }
				else v = v * 10.0 + ( *p - '0' ) ;
			} else if( *p == '.' && !point ) point = 1 ;
			else return 0 ;
		}
		if( !digits || v > 1.0e30 ) return 0 ;
		*fv = neg ? -v : v ;
		return 1 ;
	}
	if( *s == '-' || *s == '+' ){ neg = *s == '-' ; s ++ ; }
	if( s[0] == '0' && ( s[1] == 'x' || s[1] == 'X' ) ){ hex = 1 ; s += 2 ; }
	for( ; *s ; s ++ ){
		int d ;
		if( *s >= '0' && *s <= '9' ) d = *s - '0' ;
		else if( hex && ( ( *s | 0x20 ) >= 'a' && ( *s | 0x20 ) <= 'f' ) ) d = ( *s | 0x20 ) - 'a' + 10 ;
		else return 0 ;
		if( u > 0x0fffffffffffffffULL ) return 0 ;
		u = u * ( hex ? 16 : 10 ) + d ;
		digits ++ ;
	}
	if( !digits ) return 0 ;
	if( neg ? u > 0x80000000ULL : u > 0xffffffffULL ) return -1 ;	/* past 32 bits */
	*iv = neg ? -( long long )u : ( long long )u ;
	return 1 ;
}

static int tr_watch_write( MVC2_TR_WRITE *rq )
{
	TR_WATCH_ITEM it ;
	const char *msg = NULL ;
	double fv = 0.0 ;
	long long iv = 0 ;
	int r ;
	PLAYER_WORK *w ;
	Uint8 *base ;

	if( rq == NULL ) return 0 ;
	rq->item[sizeof rq->item - 1] = 0 ;
	rq->value[sizeof rq->value - 1] = 0 ;
	rq->err[0] = 0 ;
	if( !tr_watch_parse( rq->item, &it, rq->err, sizeof rq->err ) ) return 0 ;
	if( it.type == TRW_G ){ tr_watch_err( rq->err, sizeof rq->err, "cannot write a global", rq->item ) ; return 0 ; }
	if( it.type == TRW_P ){ tr_watch_err( rq->err, sizeof rq->err, "cannot write a work pointer", rq->item ) ; return 0 ; }
	r = tr_write_value( rq->value, it.type == TRW_F, &fv, &iv ) ;
	if( r == 0 ) msg = it.type == TRW_F ? "a float field takes a decimal (-1.5)" : "the value is a whole number, decimal or 0x hex" ;
	if( r < 0 ) msg = "the value is past 32 bits" ;
	if( msg != NULL ){
		strcpy( rq->err, msg ) ;
		return 0 ;
	}
	if( rq->check ) return 1 ;
	if( !tr_any_fight_or_held() ){ strcpy( rq->err, "no fight is running" ) ; return 0 ; }
	{
		static const Uint8 slot[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 2 }, { 1, 1 }, { 1, 2 } } ;
		w = vs_sys_work.team_w[slot[it.who][0]][slot[it.who][1]] ;
	}
	if( w == NULL ){ strcpy( rq->err, "no fighter in that team slot" ) ; return 0 ; }
	/* A side that becomes the computer's mid-fight (cpu_flag 0 to 1) has none of what the game gives a computer side at a round's start
	   (em_round_init, src/em_cmd.c): its command scripts were never picked, so em_play's mode 0 reads a null script when em_norm_set
	   finds a mode set (cmd_start, src/em_script.c, dc_game.dll+0x10C1D). Give it the same start; held writes of 1 over ticks change nothing. */
	if( it.base == TRW_WORK && it.ofs == offsetof( PLAYER_WORK, cpu_flag ) && ( Uint8 )iv && !w->cpu_flag ){
		w->cpu_loop_max = 0 ;
		w->cpu_routine_2 = 0 ;
		em_init( w ) ;
	}
	base = ( Uint8 * )w + ( it.base == TRW_LOCAL ? offsetof( PLAYER_WORK, tlocal ) : 0 ) + it.ofs ;
	if( it.type == TRW_F ){
		float f = ( float )fv ;
		memcpy( base, &f, sizeof f ) ;
	} else if( it.size == 1 ){ Uint8 v = ( Uint8 )iv ; memcpy( base, &v, 1 ) ; }
	else if( it.size == 2 ){ Uint16 v = ( Uint16 )iv ; memcpy( base, &v, 2 ) ; }
	else { Uint32 v = ( Uint32 )iv ; memcpy( base, &v, 4 ) ; }
	return 1 ;
}

/* The harness's until: conditions (MVC2_CS_WATCH_READ, get): one field the watch can name, read as a number each tick. The item goes
   through tr_watch_parse, so it is the watch's own syntax and table, and need not be in the watch's list. The read is the one
   tr_watch_line makes (the same slot table, the same size and signedness), as a double. A read-out only: nothing is written. */
static int tr_watch_read( MVC2_TR_READ *rq )
{
	TR_WATCH_ITEM it ;
	const PLAYER_WORK *w ;
	const Uint8 *base ;

	if( rq == NULL ) return 0 ;
	rq->item[sizeof rq->item - 1] = 0 ;
	rq->err[0] = 0 ;
	rq->ok = 0 ;
	rq->value = 0.0 ;
	if( !tr_watch_parse( rq->item, &it, rq->err, sizeof rq->err ) ) return 0 ;
	if( it.type == TRW_G && it.ofs == TRG_EXCEP ){
		tr_watch_err( rq->err, sizeof rq->err, "two numbers (use g.scr_x_mode or g.scr_y_mode)", rq->item ) ;
		return 0 ;
	}
	if( !tr_any_fight_or_held() ) return 1 ;
	if( it.type == TRW_G ){
		switch( it.ofs ){	/* the numbers tr_watch_global prints */
		case TRG_REST : rq->value = work_rest_cnt ; break ;
		case TRG_FREE : rq->value = Work_free_ctr ; break ;
		case TRG_SLOW : rq->value = ( unsigned )vs_sys_work.slow_bit ; break ;
		case TRG_KO0 : rq->value = vs_sys_work.ko_cnt[0] ; break ;
		case TRG_KO1 : rq->value = vs_sys_work.ko_cnt[1] ; break ;
		case TRG_HIT0 : rq->value = hit_work_old[0] ; break ;
		case TRG_HIT1 : rq->value = hit_work_old[1] ; break ;
		case TRG_XMODE : rq->value = scr_work.x_mode ; break ;
		case TRG_YMODE : rq->value = scr_work.y_mode ; break ;
		case TRG_FLYCAM : rq->value = scr_fly_cam ; break ;
		case TRG_HBIT0 : rq->value = vs_sys_work.hyper_bit[0] ; break ;
		case TRG_HBIT1 : rq->value = vs_sys_work.hyper_bit[1] ; break ;
		case TRG_HCNT0 : rq->value = vs_sys_work.hyper_cnt[0] ; break ;
		case TRG_HCNT1 : rq->value = vs_sys_work.hyper_cnt[1] ; break ;
		default : rq->value = scr_work.excep_side ; break ;
		}
		rq->ok = 1 ;
		return 1 ;
	}
	{
		static const Uint8 slot[6][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { 0, 2 }, { 1, 1 }, { 1, 2 } } ;
		w = vs_sys_work.team_w[slot[it.who][0]][slot[it.who][1]] ;
	}
	if( w == NULL ) return 1 ;
	base = ( const Uint8 * )w + ( it.base == TRW_LOCAL ? offsetof( PLAYER_WORK, tlocal ) : 0 ) + it.ofs ;
	if( it.type == TRW_F ){
		float fv ;
		memcpy( &fv, base, sizeof fv ) ;
		rq->value = fv ;
	} else if( it.type == TRW_P ){
		const PLAYER_WORK *pw ;
		memcpy( &pw, base, sizeof pw ) ;
		rq->value = tr_watch_work_no( pw ) ;
	} else if( it.size == 1 ){
		Uint8 v ;
		memcpy( &v, base, 1 ) ;
		rq->value = it.type == TRW_S ? ( double )( Sint8 )v : ( double )v ;
	} else if( it.size == 2 ){
		Uint16 v ;
		memcpy( &v, base, 2 ) ;
		rq->value = it.type == TRW_S ? ( double )( Sint16 )v : ( double )v ;
	} else {
		Uint32 v ;
		memcpy( &v, base, 4 ) ;
		rq->value = it.type == TRW_S ? ( double )( Sint32 )v : ( double )v ;
	}
	rq->ok = 1 ;
	return 1 ;
}

/* The harness's rule:<n>:<v> token (MVC2_CS_RULE): the versus home rule n (0 to 15, the order of net_w.rule[] and of net_rule_set,
   src/pl_sw.c) put at v in the Sys field the fight reads: net_rule_set copies net_w.rule[] into Sys only when a network game
   starts, so in the training fight the Sys field is the rule, and net_w is left alone. tr_rule_max is the largest value each
   rule takes (system.h): the flags 0 or 1, the levels and modes to the largest the game's own menus give. Rule 11 is two bits
   (one_char, unk_b7) and rule 15 a choice of partner_ng (1) or partner_free (2), as net_rule_set splits them. */
static const Uint8 tr_rule_max[16] = { 3, 3, 3, 2, 2, 1, 1, 1, 2, 2, 1, 3, 1, 1, 1, 2 } ;

static int tr_rule_set( int n, int v, int write )
{
	if( Sys == NULL || n < 0 || n > 15 || v < 0 || v > tr_rule_max[n] ) return 0 ;
	if( !write ) return 1 ;
	switch( n ){
	case 0 : Sys->damage_level = v ; break ;
	case 1 : Sys->time_speed = v ; break ;
	case 2 : Sys->round_time_no = v ; break ;
	case 3 : Sys->speed_fix = v ; break ;
	case 4 : Sys->auto_gauge = v ; break ;
	case 5 : Sys->gauge_double = v ; break ;
	case 6 : Sys->red_vital_keep = v ; break ;
	case 7 : Sys->vital_drain = v ; break ;
	case 8 : Sys->red_vital_rule = v ; break ;
	case 9 : Sys->guard_dm_rule = v ; break ;
	case 10 : Sys->share_vital = v ; break ;
	case 11 : Sys->one_char = v & 1 ; Sys->unk_b7 = ( v & 2 ) ? 1 : 0 ; break ;
	case 12 : Sys->delay_hyper_free = v ; break ;
	case 13 : Sys->armor_all = v ; break ;
	case 14 : Sys->unk_b4 = v ; break ;
	default : Sys->partner_ng = v == 1 ; Sys->partner_free = v == 2 ; break ;
	}
	return 1 ;
}

/* what the fight holds for rule n now, -1 for no such rule */
static int tr_rule_get( int n )
{
	if( Sys == NULL || n < 0 || n > 15 ) return -1 ;
	switch( n ){
	case 0 : return Sys->damage_level ;
	case 1 : return Sys->time_speed ;
	case 2 : return Sys->round_time_no ;
	case 3 : return Sys->speed_fix ;
	case 4 : return Sys->auto_gauge ;
	case 5 : return Sys->gauge_double ;
	case 6 : return Sys->red_vital_keep ;
	case 7 : return Sys->vital_drain ;
	case 8 : return Sys->red_vital_rule ;
	case 9 : return Sys->guard_dm_rule ;
	case 10 : return Sys->share_vital ;
	case 11 : return ( Sys->one_char ? 1 : 0 ) | ( Sys->unk_b7 ? 2 : 0 ) ;
	case 12 : return Sys->delay_hyper_free ;
	case 13 : return Sys->armor_all ;
	case 14 : return Sys->unk_b4 ;
	default : return Sys->partner_ng ? 1 : ( Sys->partner_free ? 2 : 0 ) ;
	}
}

/* The measuring harness's setup tokens for state its probe cannot set (fillworks:, ko:, pos:, gauge2:, vit1b: and the like,
   ports/port/training/training_measure.c). They write the game's state the way the game itself leaves it, once, at the pass's
   start; nothing here runs by itself and nothing is read back each frame.

   fillworks: takes works from the pool with Pull_work (hit_work.c) until work_rest_cnt is the asked number, into the list CHAIN_PAUSE,
   which Work_move runs only while the game is paused and work_list_disp draws only a work with disp_flag set, with a routine that does
   nothing and disp_flag 0: they do not draw, hit or move. The harness gives them back at the pass's end (Push_work). A reset runs
   work_init, which zeroes the whole pool at once, so the given-back test keeps only a work that still carries the idle routine: after
   a reset the old pointers match nothing and nothing is pushed twice. The effect trace leaves these works out (tr_ef_lines). */
#define TR_FILL_MAX WORK_MAX
#define TR_WORK_KEEP 10	/* the works only Pull_work can take: WORK_KEEP in hit_work.c, which keeps it to itself */
static PLAYER_WORK *tr_fill_w[TR_FILL_MAX] ;
static int tr_fill_n ;

static void tr_fill_idle( PLAYER_WORK *w )
{
}

/* gives back the works fillworks took that are still its; how many */
static int tr_fill_release( void )
{
	int i, n = 0 ;

	for( i = tr_fill_n - 1 ; i >= 0 ; i -- ){
		PLAYER_WORK *w = tr_fill_w[i] ;
		if( w->jmp_addr == tr_fill_idle && w->chain_no == CHAIN_PAUSE ){
			Push_work( w ) ;
			n ++ ;
		}
	}
	tr_fill_n = 0 ;
	return n ;
}

/* the pool down to n free works (work_rest_cnt == n); 1 when it is, 0 when it could not be: n out of 0 to WORK_MAX - TR_WORK_KEEP, or
   the pool already holds more than that (fewer than n free) */
static int tr_fill_set( int n )
{
	if( n < 0 || n > WORK_MAX - TR_WORK_KEEP || !tr_fight_or_held() ) return 0 ;
	tr_fill_release() ;
	while( work_rest_cnt > n && tr_fill_n < TR_FILL_MAX ){
		PLAYER_WORK *w = Pull_work( NULL, CHAIN_PAUSE, LIST_END ) ;

		if( w == NULL ) break ;
		w->jmp_addr = tr_fill_idle ;
		w->disp_flag = 0 ;
		tr_fill_w[tr_fill_n ++] = w ;
	}
	return work_rest_cnt == n ;
}

/* ko:<side>:<n>: the last n of the side's partners, as the game leaves a partner it has knocked out: vital 0 (vital_new and vital_red as
   dm_ko_req leaves them), ko_flag 0xff, off the field (be_flag and disp_flag 0, as change_next in pl_team.c takes the dead point
   off), in the slots at the back of the team (team_w[side][2], then [1]: change_next puts a dead point in the last slot there is),
   and vs_sys_work.ko_cnt[side] = n, which dm_ko_req counts one for each knock-out. The point stays the point. Nothing in the
   training rules writes these again: vital_drain_move fills only team_w[side][0], vital_red_recover only a fighter with
   vital_red above vital_new, and the next reset runs vs_round_init (ko_cnt back to 0) and pl_restart_set (vital_new and
   ko_flag back). */
static int tr_ko_set( int side, int n )
{
	int i ;

	if( side < 0 || side > 1 || n < 0 || n > 2 || !tr_any_fight_or_held() ) return 0 ;
	for( i = 0 ; i < n ; i ++ ){
		PLAYER_WORK *w = vs_sys_work.team_w[side][2 - i] ;

		if( w == NULL ) return 0 ;
		w->vital_new = w->vital_red = w->combo_vital = w->combo_damage = 0 ;
		w->vital_dm = 0 ;
		w->ko_flag = 0xff ;
		w->be_flag = w->disp_flag = 0 ;
	}
	vs_sys_work.ko_cnt[side] = ( Sint8 )n ;
	return 1 ;
}

/* the vital of a fighter (team_no 0 the point, 1 or 2 a partner), in training or a live versus fight */
static int tr_partner_vital_set( int side, int vital, int slot )
{
	PLAYER_WORK *w ;

	if( side < 0 || side > 1 || slot < 0 || slot > 2 || !tr_any_fight_or_held() ) return 0 ;
	w = vs_sys_work.team_w[side][slot] ;
	if( w == NULL ) return 0 ;
	if( vital < 1 ) vital = 1 ;
	if( vital > VITAL_MAX ) vital = VITAL_MAX ;
	w->vital_new = w->vital_red = w->combo_vital = w->combo_damage = ( Sint16 )vital ;
	w->vital_dm = 0 ;
	return 1 ;
}

/* gauge2:<n>: the side's hyper gauge at n levels (0 to 5), its points within the level 0, as the training's auto gauge leaves it
   (gauge_auto_add in pl_team.c adds to team_w[side][0] each frame unless the setup turns it off with gauge_off) */
static int tr_gauge_set( int side, int level )
{
	if( side < 0 || side > 1 || level < 0 || level > 5 || !tr_any_fight_or_held() ) return 0 ;
	vs_sys_work.gauge_level[side] = ( Sint8 )level ;
	vs_sys_work.gauge[side] = 0 ;
	return 1 ;
}

/* pos:<p1x>:<p2x>: the side's point fighter at stage x (a = hundredths of a unit: the units of the trace's x= and of
   training_place_points), still, and the camera centred between the two points as training_place_points does it, so a fighter at
   the wall is on screen. Between stage_left + 35 and stage_right - 35, the limits pl_stage_end_ck keeps him in. The game turns a
   free fighter to face the other one by itself. */
static int tr_pos_set( int side, int hundredths )
{
	PLAYER_WORK *w, *o ;
	float x = ( float )hundredths / 100.0f, cx, min_cx, max_cx ;

	if( side < 0 || side > 1 || !tr_fight_or_held() ) return 0 ;
	w = vs_sys_work.team_w[side][0] ;
	o = vs_sys_work.team_w[side ^ 1][0] ;
	if( w == NULL || o == NULL ) return 0 ;
	if( x < scr_work.stage_left + 35.0f || x > scr_work.stage_right - 35.0f ) return 0 ;
	w->pos.x = x ;
	w->spd.x = 0.0f ;
	cx = ( w->pos.x + o->pos.x ) * 0.5f ;
	min_cx = scr_work.stage_left + 285.0f ;
	max_cx = scr_work.stage_right - 285.0f ;
	if( cx < min_cx ) cx = min_cx ;
	if( cx > max_cx ) cx = max_cx ;
	scr_work.eye_goal.x = cx ;
	scr_work.target_goal.x = cx ;
	scr_eye_x_set( 0, 1 ) ;
	scr_target_x_set( 0, 1 ) ;
	scr_edge_set() ;
	return 1 ;
}

/* The measuring harness's effect trace (MVC2_MEASURE_EF=<ef_no hex>,...|all): the live works of the game's pool whose ef_no is in
   the list, one line each. A work of the pool is live while it is in one of the 13 lists (Work_chain_top[1] to [13], hit_work.c);
   a freed one keeps its old fields but leaves its list. The fighters (pl_work[6], chain 0) are not effects and are not listed.
   MVC2_CS_EF_SET gives the list, MVC2_CS_EF_LINES has the lines written. Reads only. */
#define TRE_MAX 64	/* items in a list */
static Uint16 tr_ef_item[TRE_MAX] ;
static int tr_ef_count ;
static int tr_ef_all ;

static int tr_ef_set( const char *spec, char *err, int cap )
{
	char buf[1024], *tok, *next ;
	int items = 0 ;

	tr_ef_count = 0 ;
	tr_ef_all = 0 ;
	if( err != NULL && cap > 0 ) err[0] = 0 ;
	if( spec == NULL ) return 0 ;
	if( strlen( spec ) >= sizeof buf ){ tr_watch_err( err, cap, "list too long", "" ) ; return 0 ; }
	strcpy( buf, spec ) ;
	for( tok = buf ; tok != NULL ; tok = next ){
		const char *p ;
		unsigned long v = 0 ;
		int digits = 0 ;

		next = strchr( tok, ',' ) ;
		if( next != NULL ) *next ++ = 0 ;
		while( *tok == ' ' ) tok ++ ;
		if( *tok == 0 ){ tr_watch_err( err, cap, "empty item", "" ) ; continue ; }
		if( strlen( tok ) >= TRW_NAME ){ tr_watch_err( err, cap, "item too long", tok ) ; continue ; }
		if( !strcmp( tok, "all" ) ){ tr_ef_all = 1 ; items ++ ; continue ; }
		p = tok ;
		if( p[0] == '0' && ( p[1] == 'x' || p[1] == 'X' ) ) p += 2 ;
		for( ; ( *p >= '0' && *p <= '9' ) || ( *p >= 'a' && *p <= 'f' ) || ( *p >= 'A' && *p <= 'F' ) ; p ++, digits ++ ){
			v = v * 16 + ( *p <= '9' ? *p - '0' : ( *p | 0x20 ) - 'a' + 10 ) ;
			if( v > 0xffff ) break ;
		}
		if( digits == 0 || *p != 0 || v > 0xffff ){ tr_watch_err( err, cap, "not an ef_no (hex, up to ffff) or all", tok ) ; continue ; }
		if( tr_ef_count >= TRE_MAX ){ tr_watch_err( err, cap, "too many items", tok ) ; continue ; }
		tr_ef_item[tr_ef_count ++] = ( Uint16 )v ;
		items ++ ;
	}
	return items ;
}

/* the live works of the list's effects into buf, one line each and "more=<n>" for those past MVC2_TR_EF_MAX; the text's length */
static int tr_ef_lines( char *buf, int cap )
{
	int chain, i, n = 0, shown = 0, total = 0 ;

	if( buf == NULL || cap < 2 ) return 0 ;
	buf[0] = 0 ;
	if( !tr_ef_all && tr_ef_count == 0 ) return 0 ;
	for( chain = 1 ; chain < LIST_MAX ; chain ++ ){
		const PLAYER_WORK *w ;
		int guard = 0 ;

		for( w = Work_chain_top[chain] ; w != NULL && guard < WORK_MAX ; w = w->work_next, guard ++ ){
			char line[160] ;
			int len, mw = -1, pl = -1 ;

			if( w->jmp_addr == tr_fill_idle ) continue ;	/* a work fillworks holds is not an effect */
			if( !tr_ef_all ){
				for( i = 0 ; i < tr_ef_count && tr_ef_item[i] != w->ef_no ; i ++ ) ;
				if( i == tr_ef_count ) continue ;
			}
			total ++ ;
			if( shown >= MVC2_TR_EF_MAX ) continue ;
			if( w->master_w >= &pl_work[0] && w->master_w < &pl_work[6] ){	/* made by a fighter: his side and work number */
				mw = w->master_w->work_no ;
				pl = w->master_w->pl_no ;
			}
			len = sprintf( line, "%sw=%d ef=%04x pl=%d r0=%d r1=%d x=%.1f y=%.1f disp=%d hit=%d anim=%04x mw=%d", n ? "\n" : "",
				( int )( ( ( const Uint8 * )w - ( const Uint8 * )Global_work ) / WORK_SIZE ), ( unsigned )w->ef_no, pl, w->routine_0, w->routine_1,
				w->pos.x, w->pos.y, w->disp_flag, w->hit_flag, ( unsigned )w->char_no.w, mw ) ;
			if( n + len >= cap ) continue ;	/* no room: it is counted in more= */
			strcpy( buf + n, line ) ;
			n += len ;
			shown ++ ;
		}
	}
	if( total > shown ){
		char line[40] ;
		int len = sprintf( line, "%smore=%d", n ? "\n" : "", total - shown ) ;
		if( n + len < cap ){ strcpy( buf + n, line ) ; n += len ; }
	}
	return n ;
}

/* versus: a live versus fight will do too */
static PLAYER_WORK *tr_point_fighter( int side, int versus )
{
	PLAYER_WORK *w ;
	if( side < 0 || side > 1 || !( versus ? tr_any_fight_or_held() : tr_fight_or_held() ) ) return NULL ;
	w = vs_sys_work.team_w[side][0] ;
	if( w == NULL || !w->be_flag ) return NULL ;
	return w ;
}

static int dc_training_set_char_state( int side, int kind, int a, int b )
{
	PLAYER_WORK *w ;

	if( kind == MVC2_CS_WATCH_SET ){	/* the harness's field watch: a list of fields, no fight needed (see tr_watch_set) */
		return tr_watch_set( ( const char * )( intptr_t )a, ( char * )( intptr_t )b, MVC2_TR_WATCH_ERR ) ;
	}
	if( kind == MVC2_CS_WATCH_WRITE ){	/* the harness's set: / seton: tokens: one field written (see tr_watch_write) */
		return tr_watch_write( ( MVC2_TR_WRITE * )( intptr_t )a ) ;
	}
	if( kind == MVC2_CS_EF_SET ){	/* the harness's effect trace: a list of ef_no, no fight needed (see tr_ef_set) */
		return tr_ef_set( ( const char * )( intptr_t )a, ( char * )( intptr_t )b, MVC2_TR_WATCH_ERR ) ;
	}
	if( kind == MVC2_CS_TRAINING_KO ){
		/* a = 1: the training's no-knock-out rule off (Sys->no_ko_flag 0: vital is not filled again after a hit, a fighter
		   at 0 is knocked out and the round's KO path runs); a = 0: the rule on again, as training makes it. Before the
		   point fighter is looked up: after a knock-out the round is over, there is no live fight, and the rule has to go
		   back on all the same, or no later pass would be safe from a knock-out. */
		if( Sys == NULL || Sys->home_mode != HOME_TRAINING ) return 0 ;
		Sys->no_ko_flag = a ? 0 : 1 ;
		return 1 ;
	}
	if( kind == MVC2_CS_READY_SNAPSHOT ){	/* the trainer's pre-fight positioning: set only, no fight needed, outside the training-only gate */
		tr_ready_snapshot = a ? 1 : 0 ;
		return 1 ;
	}
	if( kind == MVC2_CS_RULE ) return tr_rule_set( a, b, side != 1 ) ;	/* the harness's rule: token (side 1: only test n and v) */
	if( kind == MVC2_CS_TROPT ) return Sys != NULL && training_option_host( a, b, side != 1 ) >= 0 ;	/* the harness's tropt: token (side 1: only test) */
	if( kind == MVC2_CS_KO ) return tr_ko_set( side, a ) ;	/* the harness's ko: token: the side's last a partners knocked out */
	if( kind == MVC2_CS_POS ) return tr_pos_set( side, a ) ;	/* the harness's pos: token: the point at x = a / 100 */
	if( kind == MVC2_CS_GAUGE ) return tr_gauge_set( side, a ) ;	/* the harness's gauge2: token */
	if( kind == MVC2_CS_FILL_WORKS ){	/* the harness's fillworks: token: a >= 0 pool down to a free works, a < 0 give them back */
		if( a < 0 ) return tr_fill_release() >= 0 ;
		return tr_fill_set( a ) ;
	}
	if( kind == MVC2_CS_VITAL ) return tr_partner_vital_set( side, a, b ) ;	/* b = the team slot (0 the point, 1 or 2 a partner) */
	w = tr_point_fighter( side, 0 ) ;
	if( w == NULL ) return 0 ;

	switch( kind ){
	case MVC2_CS_RUBY_BUFF : {
		int dur = ( b <= 0 ) ? 300 : ( b <= 30 ? b * 60 : b ) ;
		tr_clear_ruby_buff( w ) ;
		if( a == 0 ) return 1 ;
		if( a == 1 ){
			atck_plus_set( w, dur, 40 ) ;
			Timer_Gauge_Set( w, &w->atck_plus_timer, 0 ) ;
			return 1 ;
		}
		if( a == 2 ){
			def_plus_set( w, dur, 16 ) ;
			Timer_Gauge_Set( w, &w->def_plus_timer, 1 ) ;
			return 1 ;
		}
		if( a == 3 ){
			speed_up_set( w, dur ) ;
			Timer_Gauge_Set( w, &w->speed_plus_timer, 2 ) ;
			return 1 ;
		}
		if( a == 4 ){
			armor_set( w, ( Sint16 )dur, 0, 0 ) ;
			w->armor_timer_flag = 1 ;
			Timer_Gauge_Set( w, &w->armor_timer, 3 ) ;
			return 1 ;
		}
		return 0 ;
	}
	case MVC2_CS_SENTINEL_UNFLY :
		if( w->pl_type != PL_SENTINEL ) return 0 ;
		if( a ){
			w->jump_atk_cnt = -1 ;
			w->jump_com_cnt = 0 ;
			w->air_guard_cnt = 0 ;
		} else {
			w->jump_atk_cnt = JATK_ONE ;
		}
		return 1 ;
	case MVC2_CS_ROGUE_BUFF : {
		Sint32 *tm = NULL ;
		int disp = 0 ;
		int dur = ( b > 0 ) ? b : 0 ;
		if( w->pl_type != PL_ROGUE ) return 0 ;
		tr_clear_rogue_buff( w ) ;
		if( a <= 0 ) return 1 ;
		if( a > 9 ) return 0 ;
		switch( a ){
		case 1 :
			w->tlocal[TM_POWER_1] = dur ? dur : 900 ;
			w->atck_pow = 40 ;
			tm = &w->tlocal[TM_POWER_1] ;
			disp = 0 ;
			break ;
		case 2 :
			w->tlocal[TM_POWER_2] = dur ? dur : 900 ;
			w->def_pow = 16 ;
			tm = &w->tlocal[TM_POWER_2] ;
			disp = 1 ;
			break ;
		case 3 :
			w->tlocal[TM_POWER_3] = dur ? dur : 600 ;
			w->speed_up_flag = 1 ;
			w->speed_up_timer = 3 ;
			tm = &w->tlocal[TM_POWER_3] ;
			disp = 2 ;
			break ;
		case 4 : {
			int d = dur ? dur : 900 ;
			w->tlocal[TM_POWER_4] = d ;
			armor_set( w, ( Sint16 )d, 0, 0 ) ;
			tm = &w->tlocal[TM_POWER_4] ;
			disp = 3 ;
			break ;
		}
		case 5 : {
			int d = dur ? dur : ( w->vital_red - w->vital_new ) * 8 ;
			if( d <= 0 ) return 1 ;
			w->tlocal[TM_POWER_5] = d ;
			tm = &w->tlocal[TM_POWER_5] ;
			disp = 4 ;
			break ;
		}
		case 6 :
			pl_gauge_add( w, 0x90 ) ;
			return 1 ;
		case 7 :
			w->tlocal[TM_POWER_7] = dur ? dur : 900 ;
			w->armor_flag |= ARMOR_HEAVY ;
			tm = &w->tlocal[TM_POWER_7] ;
			disp = 8 ;
			break ;
		case 8 :
			w->tlocal[TM_POWER_8] = dur ? dur : 900 ;
			w->armor_flag = ARMOR_ON ;
			tm = &w->tlocal[TM_POWER_8] ;
			disp = 7 ;
			break ;
		case 9 : {
			int d = dur ? dur : 900 ;
			w->tlocal[TM_POWER_9] = d ;
			w->atck_pow = 40 ;
			w->def_pow = 40 ;
			armor_set( w, ( Sint16 )d, 0, 0 ) ;
			tm = &w->tlocal[TM_POWER_9] ;
			disp = 9 ;
			break ;
		}
		}
		w->obj_flag = ( Uint32 )a ;
		w->tlocal[TM_WAIT] = 10 ;
		Timer_Gauge_Set( w, ( Sint16 * )tm, disp ) ;
		return 1 ;
	}
	case MVC2_CS_STRIDER_OUROBOROS :
		if( w->pl_type != PL_STRIDER ) return 0 ;
		tr_clear_strider_orbs( w ) ;
		if( a ){
			shl05_00_set( w ) ;
			( ( PL05_LOCAL_W * )w->tlocal )->option_flag = 1 ;
		}
		return 1 ;
	case MVC2_CS_WOLVERINE_CHARGE : {
		int dur = ( b > 0 ) ? b : 480 ;
		if( w->pl_type != PL_WOLVERINE && w->pl_type != PL_BONE_WOLVERINE ) return 0 ;
		if( a ){
			w->speed_up_flag = 1 ;
			w->speed_up_timer = ( Sint16 )dur ;
			w->atck_pow = 24 ;
			Timer_Gauge_Set( w, &w->speed_up_timer, 2 ) ;
		} else {
			w->speed_up_flag = 0 ;
			w->speed_up_timer = 0 ;
			w->atck_pow = 0 ;
		}
		return 1 ;
	}
	case MVC2_CS_JUGGERNAUT_POWERUP : {
		TR_PL29_LOCAL_W *lw = ( TR_PL29_LOCAL_W * )w->tlocal ;
		if( w->pl_type != PL_JUGGERNAUT ) return 0 ;
		lw->pw_used = 0 ;
		lw->pw_glow = 0 ;
		if( a ){
			lw->pw_set = 1 ;
			lw->pw_on = 1 ;
			w->atck_pow = 48 ;
		} else {
			lw->pw_set = 0 ;
			lw->pw_on = 0 ;
			w->atck_pow = 0 ;
			pl_color_set( w, PC_DEFAULT ) ;
		}
		return 1 ;
	}
	case MVC2_CS_SILVER_SAMURAI_INSTALL : {
		static const Uint8 ss_atck_tbl[3][4] = {
			{ 0x00, 0x10, 0x10, 0x28 },
			{ 0x00, 0x18, 0x18, 0x28 },
			{ 0x00, 0x18, 0x20, 0x30 },
		} ;
		static const Uint8 ss_def_tbl[3][4] = {
			{ 0x00, 0x28, 0x10, 0x30 },
			{ 0x00, 0x28, 0x10, 0x28 },
			{ 0x00, 0x20, 0x10, 0x20 },
		} ;
		PL2F_LOCAL_W *lw = ( PL2F_LOCAL_W * )w->tlocal ;
		int old_elem = lw->elem ;
		int elem = 0 ;
		int lv = ( b <= 0 ) ? 0 : ( b > 2 ? 2 : b ) ;

		if( w->pl_type != PL_SILVER_SAMURAI ) return 0 ;
		if( a < 0 || a > 3 ) return 0 ;
		if( a == 1 ) elem = 3 ;      /* fire -> elem 3 (ATR_FIRE) */
		else if( a == 2 ) elem = 2 ; /* ice -> elem 2 (ATR_ICE) */
		else if( a == 3 ) elem = 1 ; /* thunder -> elem 1 (ATR_THUNDER) */

		w->armor_flag = 0 ;
		w->armor_timer = 0 ;
		w->armor_timer_flag = 0 ;
		armor_init( w ) ;

		if( elem == 0 ){
			lw->elem = 0 ;
			lw->elem_flag = 0 ;
			lw->elem_timer = 0 ;
			lw->elem_lv = 0 ;
			w->atck_pow = 0 ;
			w->def_pow = 0 ;
			pl_color_set( w, PC_DEFAULT ) ;
			return 1 ;
		}
		lw->elem = elem ;
		lw->elem_flag = 0xff ;
		lw->elem_lv = lv ;
		lw->elem_timer = 0x480 ;
		w->atck_pow = ss_atck_tbl[lv][elem] ;
		w->def_pow = ss_def_tbl[lv][elem] ;
		if( old_elem != elem ) pls2f_04_set( w ) ;
		switch( elem ){
		case 1 :
			pls2f_03_set( w ) ;
			break ;
		case 2 :
			pls2f_02_set( w ) ;
			if( lv < 2 ) armor_set( w, 0x480, 0, 0 ) ;
			else w->armor_flag = ARMOR_ON ;
			break ;
		case 3 :
			pls2f_01_set( w ) ;
			break ;
		}
		Timer_Gauge_Set( w, ( Sint16 * )&lw->elem_timer, lv + 10 ) ;
		pl_color_set( w, 1 ) ;
		return 1 ;
	}
	case MVC2_CS_ZANGIEF_MECH :
		if( w->pl_type != PL_ZANGIEF ) return 0 ;
		if( a ){
			w->armor_flag = ARMOR_HEAVY ;
		} else {
			w->armor_flag = 0 ;
			w->armor_timer = 0 ;
			w->armor_timer_flag = 0 ;
			armor_init( w ) ;
		}
		pl_color_set( w, PC_DEFAULT ) ;
		return 1 ;
	case MVC2_CS_COLOSSUS_ARMOR : {
		PL32_LOCAL_W *lw = ( PL32_LOCAL_W * )w->tlocal ;
		int dur = ( b > 0 ) ? b : 600 ;
		if( w->pl_type != PL_COLOSSUS ) return 0 ;
		lw->armor_col = 0 ;
		if( a ){
			w->armor_flag = ARMOR_ON ;
			lw->armor_timer = ( Sint16 )dur ;
			Timer_Gauge_Set( w, &lw->armor_timer, 7 ) ;
		} else {
			w->armor_flag = 0 ;
			w->armor_timer = 0 ;
			w->armor_timer_flag = 0 ;
			armor_init( w ) ;
			lw->armor_timer = 0 ;
			pl_color_set( w, PC_DEFAULT ) ;
		}
		return 1 ;
	}
	case MVC2_CS_SPIRAL_INSTALL : {
		PL31_LOCAL_W *lw = ( PL31_LOCAL_W * )w->tlocal ;
		int dur = ( b > 0 ) ? b : ( a == 3 ? 420 : 600 ) ;
		if( w->pl_type != PL_SPIRAL ) return 0 ;
		if( a < 0 || a > 3 ) return 0 ;
		lw->glow = 0 ;
		lw->glow_timer = 0 ;
		lw->col_timer = 0 ;
		lw->glow_col = 0 ;
		lw->maxspeed_flag = 0 ;
		w->atck_plus_timer = 0 ;
		w->atck_plus = 0 ;
		w->speed_up_timer = 0 ;
		w->speed_up_flag = 0 ;
		w->speed_plus_timer = 0 ;
		if( a == 0 ){
			pl_color_set( w, PC_DEFAULT ) ;
			return 1 ;
		}
		if( a == 1 ){
			lw->glow = 1 ;
			lw->glow_timer = ( Sint16 )dur ;
			atck_plus_set( w, dur, 40 ) ;
			Timer_Gauge_Set( w, &lw->glow_timer, 0 ) ;
		} else if( a == 2 ){
			lw->glow = 2 ;
			lw->glow_timer = ( Sint16 )dur ;
			w->speed_up_timer = ( Sint16 )dur ;
			Timer_Gauge_Set( w, &lw->glow_timer, 2 ) ;
		} else {
			lw->glow = 3 ;
			lw->glow_timer = ( Sint16 )dur ;
			lw->maxspeed_flag = 1 ;
			Timer_Gauge_Set( w, &lw->glow_timer, 6 ) ;
		}
		return 1 ;
	}
	case MVC2_CS_MORRIGAN_MIRROR :
		return pl03_mirror_train_set( w, a ) > 0 ;
	case MVC2_CS_HOLD_AIR :
		/* A fighter in a jump of its own is put back at the height, with no fall speed, once it has risen there or
		   is on the way down: called after each frame, it hangs in the air (in STANCE_AIR) until something hits it. */
		if( w->routine_1 != PL_NORM || w->act_st != N_JUMP_AIR || w->pl_stance != STANCE_AIR ) return 0 ;
		if( w->pos.y < w->ground_y + ( Float )a && w->spd.y > 0.0f ) return 0 ;
		w->pos.y = w->ground_y + ( Float )a ;
		w->spd.y = 0.0f ;
		return 1 ;
	case MVC2_CS_LIE_DOWN :
		/* The lying step of the launch's routine (dm_buttobi_down, src/pl_dm.c: reaction 2, routine_2 2, the pose
		   dm_buttobi_fly gives on landing), entered here without a hit. The pose is set again each call, so the
		   step never ends by itself; a hit on the fighter (dm_air, reaction 24) takes it out of it. */
		if( w->routine_1 == PL_NORM && w->act_st == N_STAND && w->pl_stance != STANCE_AIR && w->pl_stance != STANCE_DOWN ){
			w->routine_1 = PL_DAMAGE ;
			w->routine_2 = 2 ;
			w->routine_3 = 0 ;
			w->dm_no = 2 ;
			act_st_set( w, N_DAMAGE ) ;
			w->pl_stance = STANCE_DOWN ;
			w->pos.y = w->ground_y ;
			w->spd.x = w->spd.y = 0.0f ;
			w->acc.x = w->acc.y = 0.0f ;
			w->recover_ng_flag = 1 ;
			w->down_hit_flag = 0 ;
			w->fly_screen_flag = 0 ;
		} else if( !( w->routine_1 == PL_DAMAGE && w->dm_no == 2 && w->routine_2 == 2 && w->pl_stance == STANCE_DOWN
		            && !w->down_hit_flag ) ){
			return 0 ;
		}
		w->ukemi_flag = 0 ;
		pl_char_set( w, Char_Damage, 26 ) ;
		return 1 ;
	case MVC2_CS_VITAL :
		/* The point fighter's vital (the game's 200 scale) with the bar and the combo's reference set to it: the measuring
		   harness's way to a knock-out in one hit. */
		if( a < 1 ) a = 1 ;
		if( a > VITAL_MAX ) a = VITAL_MAX ;
		w->vital_new = w->vital_red = w->combo_vital = w->combo_damage = ( Sint16 )a ;
		w->vital_dm = 0 ;
		return 1 ;
	case MVC2_CS_RANDOM_SEED :
		/* the game's random numbers from seed a, as a measurement's training reset starts them (src/dc/training_api.c
		   training_host_frame: rnd_set and nlRandomSeed) */
		rnd_set( ( Uint32 )a ) ;
		nlRandomSeed( a ) ;
		return 1 ;
	default :

		return 0 ;
	}
}


static int dc_training_get_char_state( int side, int kind, int *out_a, int *out_b )
{
	PLAYER_WORK *w ;
	int a = 0, b = 0 ;

	if( kind == MVC2_CS_WATCH_LINE ){	/* the harness's field watch: the line of the list's values (see tr_watch_line) */
		if( out_a == NULL || out_b == NULL || !tr_fight_or_held() ) return 0 ;
		return tr_watch_line( ( char * )( intptr_t )*out_a, *out_b ) ;
	}
	if( kind == MVC2_CS_WATCH_READ ){	/* the harness's until: conditions: one field as a number (see tr_watch_read) */
		if( out_a == NULL ) return 0 ;
		return tr_watch_read( ( MVC2_TR_READ * )( intptr_t )*out_a ) ;
	}
	if( kind == MVC2_CS_RULE || kind == MVC2_CS_TROPT ){	/* the harness's rule: / tropt: read-back: *out_a = the rule or option in, its value out */
		int v ;

		if( out_a == NULL || Sys == NULL ) return 0 ;
		v = kind == MVC2_CS_RULE ? tr_rule_get( *out_a ) : training_menu_native_host( MVC2_TR_NM_GET, *out_a, 0 ) ;
		if( v < 0 ) return 0 ;
		*out_a = v ;
		return 1 ;
	}
	if( kind == MVC2_CS_EF_LINES ){	/* the harness's effect trace: the live works of the list's effects (see tr_ef_lines) */
		if( out_a == NULL || out_b == NULL || !tr_fight_or_held() ) return 0 ;
		return tr_ef_lines( ( char * )( intptr_t )*out_a, *out_b ) ;
	}
	if( kind == MVC2_CS_WORK_FAIL ){	/* the work allocations that failed (src/hit_work.c, kept with MVC2_WORK_TRACE=1) */
		if( out_a == NULL || out_b == NULL ) return 0 ;
		return work_fail_take( ( char * )( intptr_t )*out_a, *out_b ) ;
	}
	if( kind == MVC2_CS_FILL_WORKS ){	/* a = the works fillworks holds, b = work_rest_cnt now */
		if( out_a ) *out_a = tr_fill_n ;
		if( out_b ) *out_b = work_rest_cnt ;
		return 1 ;
	}
	if( kind == MVC2_CS_GAUGE ){
		if( side < 0 || side > 1 || !tr_any_fight_or_held() ) return 0 ;
		if( out_a ) *out_a = vs_sys_work.gauge_level[side] ;
		return 1 ;
	}
	if( kind == MVC2_CS_KO || kind == MVC2_CS_VITAL ){	/* read back for the trace: a = ko_cnt / vital, b = the vital of a partner's slot */
		PLAYER_WORK *p ;

		if( side < 0 || side > 1 || !tr_any_fight_or_held() ) return 0 ;
		if( kind == MVC2_CS_KO ){
			if( out_a ) *out_a = vs_sys_work.ko_cnt[side] ;
			return 1 ;
		}
		if( out_b == NULL || *out_b < 0 || *out_b > 2 ) return 0 ;	/* VITAL: b in = the slot (0 the point) */
		p = vs_sys_work.team_w[side][*out_b] ;
		if( p == NULL ) return 0 ;
		if( out_a ) *out_a = p->vital_new ;
		return 1 ;
	}
	w = tr_point_fighter( side, tr_ready_snapshot ) ;
	if( out_a ) *out_a = 0 ;
	if( out_b ) *out_b = 0 ;
	if( w == NULL ) return 0 ;

	switch( kind ){
	case MVC2_CS_RUBY_BUFF :
		if( w->atck_plus_timer > 0 ){ a = 1 ; b = w->atck_plus_timer ; }
		else if( w->def_plus_timer > 0 ){ a = 2 ; b = w->def_plus_timer ; }
		else if( w->speed_plus_timer > 0 ){ a = 3 ; b = w->speed_plus_timer ; }
		else if( w->armor_timer_flag && w->armor_timer > 0 ){ a = 4 ; b = w->armor_timer ; }
		break ;
	case MVC2_CS_SENTINEL_UNFLY :
		if( w->pl_type != PL_SENTINEL ) return 0 ;
		a = ( ( ( ( Uint8 )w->jump_atk_cnt ) & JATK_P_MASK ) > 1 ||
		      ( ( ( Uint8 )w->jump_atk_cnt ) & JATK_K_MASK ) > 0x10 ) ? 1 : 0 ;
		b = ( int )( Uint8 )w->jump_atk_cnt ;
		break ;
	case MVC2_CS_ROGUE_BUFF :
		if( w->pl_type != PL_ROGUE ) return 0 ;
		a = ( int )w->obj_flag ;
		switch( a ){
		case 1 : b = w->tlocal[TM_POWER_1] ; break ;
		case 2 : b = w->tlocal[TM_POWER_2] ; break ;
		case 3 : b = w->tlocal[TM_POWER_3] ; break ;
		case 4 : b = w->tlocal[TM_POWER_4] ; break ;
		case 5 : b = w->tlocal[TM_POWER_5] ; break ;
		case 7 : b = w->tlocal[TM_POWER_7] ; break ;
		case 8 : b = w->tlocal[TM_POWER_8] ; break ;
		case 9 : b = w->tlocal[TM_POWER_9] ; break ;
		default : a = 0 ; b = 0 ; break ;
		}
		if( b <= 0 ){ a = 0 ; b = 0 ; }
		break ;
	case MVC2_CS_STRIDER_OUROBOROS :
		if( w->pl_type != PL_STRIDER ) return 0 ;
		if( ( ( PL05_LOCAL_W * )w->tlocal )->option_flag ){
			PLAYER_WORK *ew ;
			a = 1 ;
			b = 240 ;
			for( ew = Work_chain_top[CHAIN_SHL] ; ew != NULL ; ew = ew->work_next ){
				if( ew->master_w == w && ew->ef_no == 0x500 && ew->timer0 > 0 ){
					b = ew->timer0 ;
					break ;
				}
			}
		}
		break ;
	case MVC2_CS_WOLVERINE_CHARGE :
		if( w->pl_type != PL_WOLVERINE && w->pl_type != PL_BONE_WOLVERINE ) return 0 ;
		if( w->speed_up_flag && w->speed_up_timer > 0 ){
			a = 1 ;
			b = w->speed_up_timer ;
		}
		break ;
	case MVC2_CS_JUGGERNAUT_POWERUP : {
		const TR_PL29_LOCAL_W *lw = ( const TR_PL29_LOCAL_W * )w->tlocal ;
		if( w->pl_type != PL_JUGGERNAUT ) return 0 ;
		a = ( lw->pw_on || lw->pw_set ) ? 1 : 0 ;
		break ;
	}
	case MVC2_CS_SILVER_SAMURAI_INSTALL : {
		PL2F_LOCAL_W *lw = ( PL2F_LOCAL_W * )w->tlocal ;
		if( w->pl_type != PL_SILVER_SAMURAI ) return 0 ;
		if( lw->elem_flag && lw->elem_timer > 0 ){
			if( lw->elem == 3 ) a = 1 ;
			else if( lw->elem == 2 ) a = 2 ;
			else if( lw->elem == 1 ) a = 3 ;
			b = a ? lw->elem_lv : 0 ;
		}
		break ;
	}
	case MVC2_CS_ZANGIEF_MECH :
		if( w->pl_type != PL_ZANGIEF ) return 0 ;
		a = w->armor_flag ? 1 : 0 ;
		break ;
	case MVC2_CS_COLOSSUS_ARMOR : {
		PL32_LOCAL_W *lw = ( PL32_LOCAL_W * )w->tlocal ;
		if( w->pl_type != PL_COLOSSUS ) return 0 ;
		if( w->armor_flag && lw->armor_timer > 0 ){
			a = 1 ;
			b = lw->armor_timer ;
		}
		break ;
	}
	case MVC2_CS_SPIRAL_INSTALL : {
		PL31_LOCAL_W *lw = ( PL31_LOCAL_W * )w->tlocal ;
		if( w->pl_type != PL_SPIRAL ) return 0 ;
		if( lw->glow >= 1 && lw->glow <= 3 && lw->glow_timer > 0 ){
			a = lw->glow ;
			b = lw->glow_timer ;
		} else if( lw->maxspeed_flag ){
			a = 3 ;
			b = lw->glow_timer ;
		}
		break ;
	}
	case MVC2_CS_MORRIGAN_MIRROR :
		if( ( a = pl03_mirror_train_get( w ) ) < 0 ) return 0 ;
		break ;
	case MVC2_CS_RANDOM_SEED :
		a = ( int )rnd_state_get() ;	/* the random state now: Krnd0 in the high byte, Krnd1 in the low */
		break ;
	default :
		return 0 ;
	}
	if( out_a ) *out_a = a ;
	if( out_b ) *out_b = b ;
	return 1 ;
}

/* ABI 7: the training menu's page of the port's training options (pl_sw.c, training_menu_5). The port says each tab's
   rows (0 tabs, as on a port without it, keeps the page shut); the page says each frame that it is up, with its line's
   keys, which the port takes with menu_page and acts on; the port's BACK line comes back through menu_page_set. */
#define TR_MENU_TABS_MAX 8
static int tr_menu_tab_rows[TR_MENU_TABS_MAX] ;
static int tr_menu_tab_count ;
static int tr_menu_what ;	/* since the port's last look: 1 the first page was up, 2 the port's page */
static int tr_menu_keys ;	/* and the keys on its line (TR_MENU_*) */
static int tr_menu_back_req ;

int tr_menu_tabs( void )
{
	return tr_menu_tab_count ;
}

int tr_menu_rows( int tab )
{
	return tab >= 0 && tab < tr_menu_tab_count ? tr_menu_tab_rows[tab] : 0 ;
}

void tr_menu_shown( int what, int keys )
{
	if( what > tr_menu_what ) tr_menu_what = what ;
	tr_menu_keys |= keys ;
}

int tr_menu_back( void )
{
	int back = tr_menu_back_req ;

	tr_menu_back_req = 0 ;
	return back ;
}

static int dc_training_menu_page( int *tab, int *row, int *keys )
{
	int what = tr_menu_what ;

	if( tab ) *tab = training_work.cursor2 ;
	if( row ) *row = training_work.cursor3 ;
	if( keys ) *keys = tr_menu_keys ;
	tr_menu_what = 0 ;
	tr_menu_keys = 0 ;
	return what ;
}

static void dc_training_menu_page_set( const int *rows, int tabs, int back )
{
	int i ;

	if( tabs < 0 ) tabs = 0 ;
	if( tabs > TR_MENU_TABS_MAX ) tabs = TR_MENU_TABS_MAX ;
	for( i = 0 ; i < tabs ; i ++ ) tr_menu_tab_rows[i] = rows ? rows[i] : 0 ;
	tr_menu_tab_count = tabs ;
	if( back ) tr_menu_back_req = 1 ;
}

static int dc_training_fight_rules( int gauge, int limitless )
{
	if( dc_training_state() == MVC2_TRAINING_OFF ) return -1 ;
	if( gauge >= TRAINING_GAUGE_NORMAL && gauge <= TRAINING_GAUGE_INFINITE ){
		training_work.auto_gauge = ( Sint8 )gauge ;
		Sys->auto_gauge = ( Uint8 )gauge ;
	}
	if( limitless >= 0 ) training_work.limit_counter_tags = !limitless ;
	return training_work.auto_gauge | ( training_work.limit_counter_tags ? 0 : 4 ) ;
}

/* ABI 9: the native side of the training menu's tabbed page. A setting, a command for the menu's next frame (pl_sw.c,
   training_menu_native_host), or whether a character is on either team: the fighters the pause holds count, so the
   page can list only the states of the characters in the fight */
static int dc_training_menu_native( int op, int a, int b )
{
	int side, i ;

	if( op != MVC2_TR_NM_HAS_CHAR ) return training_menu_native_host( op, a, b ) ;
	if( !tr_fight_or_held() ) return 0 ;
	for( side = 0 ; side < 2 ; side ++ ){
		if( b >= 0 && b != side ) continue ;
		for( i = 0 ; i < 3 ; i ++ ){
			PLAYER_WORK *w = vs_sys_work.team_w[side][i] ;
			if( w != NULL && w->pl_type == a ) return 1 ;
		}
	}
	return 0 ;
}

/* ABI 10: the training's music jukebox (sound.c); it plays at once only in a training fight, held or live */
static int dc_training_jukebox( int song, int play )
{
	if( dc_training_state() == MVC2_TRAINING_OFF ) return -1 ;
	return training_jukebox_host( song, play && tr_fight_or_held() ) ;
}

/* ABI 11: the training settings saved in mvc2.cfg, for the next training start (training_saved_set in pl_sw.c) */
static void dc_training_set_saved( const signed char *values )
{
	training_saved_set( ( const Sint8 * )values ) ;
}

/* ABI 12: a character's data file read again in the fight (the port's "RELOAD XX").
   The first sector is read on its own and checked before anything of a fighter is overwritten: the file has to fit the
   fighter's buffer below its sprite set's, and the parts pl_data_load points at have to lie inside it. */
#define TR_DAT_PARTS 14

static Uint32 tr_dat_head[0x800 / 4] ;

/* the file's first sectors to adrs, or all of it (sectors 0); its size, or a MVC2_TR_RELOAD_* */
static Sint32 tr_dat_read( const char *name, void *adrs, Sint32 sectors )
{
	GDFS gd ;
	Sint32 size = 0, rc ;

	gd = gdFsOpen( name, NULL ) ;
	if( gd == NULL ) return MVC2_TR_RELOAD_NO_FILE ;
	if( !gdFsGetFileSize( gd, &size ) || size < TR_DAT_PARTS * 4 || size > PL_SPR_SET_BUFF ){
		gdFsClose( gd ) ;
		return MVC2_TR_RELOAD_BAD_FILE ;
	}
	rc = gdFsRead( gd, sectors ? sectors : ( size + 0x7ff ) >> 11, adrs ) ;
	gdFsClose( gd ) ;
	return rc ? MVC2_TR_RELOAD_NO_FILE : size ;
}

static int dc_training_reload_char( int id )
{
	PLAYER_WORK *pl_w ;
	const char *name ;
	Sint32 size ;
	int i, n = 0 ;

	if( dc_training_state() != MVC2_TRAINING_FIGHT ) return MVC2_TR_RELOAD_NOT_LIVE ;
	if( !load_ck() ) return MVC2_TR_RELOAD_LOADING ;
	for( i = 0 ; i < 6 ; i ++ ) n += pl_work[i].load_type == id ;
	if( !n ) return MVC2_TR_RELOAD_ABSENT ;
	name = file_name_tbl[FILE_PL_DAT + id] ;
	size = tr_dat_read( name, tr_dat_head, 1 ) ;
	if( size < 0 ) return size ;
	for( i = 0 ; i < TR_DAT_PARTS ; i ++ ){
		if( tr_dat_head[i] >= ( Uint32 )size ) return MVC2_TR_RELOAD_BAD_FILE ;
	}
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		if( pl_w->load_type != id ) continue ;
		sprite_set_free( pl_w, i ) ;	/* its list is beside the data, which the read leaves */
		size = tr_dat_read( name, pl_data_adrs_tbl[pl_w->pic_buff_no], 0 ) ;
		if( size >= 0 ) pl_data_load( pl_w, pl_w->pic_buff_no ) ;
		sprite_set_load( pl_w, i ) ;
		if( size < 0 ) return size ;
	}
	return n ;
}

/* ABI 13: the sizes of the structs the entries above fill, for a host that reads them with its own (see the layout
   rule in mvc2_training_api.h) */
static void dc_training_sizes( int *snapshot, int *dummy_info )
{
	if( snapshot ) *snapshot = sizeof( MVC2_TRAINING_SNAPSHOT ) ;
	if( dummy_info ) *dummy_info = sizeof( MVC2_TR_DUMMY_INFO ) ;
}

/* ABI 14: the training settings' table (training_setting_tbl in pl_sw.c) for the host, which keeps no copy of its numbers */
static int dc_training_settings_table( MVC2_TR_SETTING *out, int cap, int *tail_count )
{
	int i ;

	if( tail_count ) *tail_count = TRAINING_TAIL_COUNT ;
	for( i = 0 ; out != NULL && i < cap && i < TRAINING_SETTING_COUNT ; i ++ ){
		const TRAINING_SETTING *s = &training_setting_tbl[i] ;

		out[i].nf = s->nf ;
		out[i].saved = s->saved ;
		out[i].tail = s->tail ;
		out[i].max = s->max ;
		out[i].def = s->def ;
		out[i].flags = ( unsigned char )( ( s->flags & TRAINING_SETTING_READ_ONLY ? MVC2_TR_SETTING_READ_ONLY : 0 ) |
		                                  ( s->flags & TRAINING_SETTING_INVERTED ? MVC2_TR_SETTING_INVERTED : 0 ) ) ;
	}
	return TRAINING_SETTING_COUNT ;
}

/* ABI 15: the punish counts of each side and the phase, recovery, invincibility and risk of each fighter (src/pl_punish.c).
   Fills at most cap bytes; live when get_snapshot is. */
/* The frames of flight w has left (each flier's own count, in its tlocal), 0 when it is not flying */
static unsigned short tr_fly_left( const PLAYER_WORK *w )
{
	int left = 0 ;

	if( !w->fly_flag ) return 0 ;
	switch( w->pl_type ){
	case PL_IRON_MAN : left = ( ( const PL33_LOCAL_W * )w->tlocal )->fly_timer ; break ;
	case PL_WAR_MACHINE : left = ( ( const PL2E_LOCAL_W * )w->tlocal )->fly_timer ; break ;
	case PL_DOOM : left = PL0F_LW( w )->fly_timer ; break ;
	case PL_MAGNETO : left = PL2C_LW( w )->fly_timer ; break ;
	case PL_STORM : left = PL2A_LW( w )->fly_timer ; break ;
	case PL_SENTINEL : left = ( ( const PL34_LOCAL_W * )w->tlocal )->fly_timer ; break ;
	case PL_BISON : left = ( ( const PL26_LOCAL_W * )w->tlocal )->fly_timer ; break ;
	case PL_DHALSIM : left = PL25_LW( w )->float_timer ; break ;
	}
	return ( unsigned short )( left > 0 ? left : 0 ) ;
}

static unsigned char tr_buffs( const PLAYER_WORK *w )
{
	unsigned char b = 0 ;

	if( w->armor_flag ) b |= MVC2_TR_BUFF_ARMOR ;
	if( w->armor_flag & ARMOR_HEAVY ) b |= MVC2_TR_BUFF_HEAVY ;
	if( w->armor_timer_flag ) b |= MVC2_TR_BUFF_ARMOR_TIMED ;
	if( w->speed_up_flag ) b |= MVC2_TR_BUFF_SPEED ;
	if( w->atck_plus_timer > 0 ) b |= MVC2_TR_BUFF_ATTACK ;
	if( w->def_plus_timer > 0 ) b |= MVC2_TR_BUFF_DEFENCE ;
	return b ;
}

static int dc_training_get_punish_info( MVC2_TR_PUNISH_INFO *out, int cap )
{
	MVC2_TR_PUNISH_INFO info ;
	unsigned char *src = ( unsigned char * )&info, *dst = ( unsigned char * )out ;
	int i, n ;

	if( out == NULL || cap <= 0 ) return 0 ;
	for( i = 0 ; i < cap && i < ( int )sizeof( *out ) ; i ++ ) dst[i] = 0 ;
	memset( &info, 0, sizeof( info ) ) ;
	if( Sys == NULL || Sys->r_no_2 != 2 ) return 0 ;
	if( vs_sys_work.vs_st != VS_FIGHT && !( tr_ready_snapshot && vs_sys_work.vs_st == VS_READY ) ) return 0 ;
	info.frame_counter = ( unsigned int )Sys->game_timer0 ;
	for( i = 0 ; i < 2 ; i ++ ){
		PUNISH_SIDE ps ;
		const PLAYER_WORK *w ;
		MVC2_TR_PUNISH_SIDE *sd = &info.sides[i] ;

		pl_punish_side_get( ( Uint8 )i, &ps ) ;
		sd->punish_count = ps.punish_cnt ;
		sd->counter_hit_count = ps.counter_cnt ;
		sd->punish_frame = ps.punish_frame ;
		sd->counter_frame = ps.counter_frame ;
		sd->last_recovery_left = ps.last_left ;
		sd->last_recovery_total = ps.last_total ;
		sd->last_risky = ps.last_risky ;
		sd->last_victim = ps.last_victim ;
		sd->last_act_st = ps.last_act ;
		sd->last_anim_no = ps.last_anim ;
		if( ( w = vs_sys_work.team_w[i][0] ) != NULL && w->be_flag ){
			sd->point_buffs = tr_buffs( w ) ;
			sd->point_fly_left = tr_fly_left( w ) ;
		}
	}
	for( i = 0 ; i < 6 ; i ++ ){
		PUNISH_FIGHTER pf ;
		MVC2_TR_PUNISH_FIGHTER *f = &info.fighters[i] ;

		pl_punish_fighter_get( &pl_work[i], &pf ) ;
		f->phase = pf.phase ;
		f->risky = pf.risky ;
		f->invincible = pf.invincible ;
		f->invuln_left = pf.invuln_left ;
		f->recovery_elapsed = pf.rec_elapsed ;
		f->recovery_left = pf.rec_left ;
		f->recovery_total = pf.rec_total ;
		f->pbgc_left = pl_pbgc_frames_get( &pl_work[i], &f->pbgc_wait ) ;
	}
	n = cap < ( int )sizeof( info ) ? cap : ( int )sizeof( info ) ;
	info.size = ( unsigned int )n ;
	for( i = 0 ; i < n ; i ++ ) dst[i] = src[i] ;
	return 1 ;
}

const MVC2_TRAINING_API dc_training_api = {
	dc_training_state,
	dc_training_get_points,
	dc_training_request_reset,
	dc_training_reset_pending,
	stream_is_playing,
	stream_started_count,
	dc_training_side_idle,
	dc_training_get_settings,
	dc_training_set_settings,
	dc_training_get_snapshot,
	dc_training_set_dummy_bypass,
	dc_training_get_dummy_info,
	dc_training_set_char_state,
	dc_training_get_char_state,
	dc_training_set_turbo_bypass,
	dc_training_menu_page,
	dc_training_menu_page_set,
	dc_training_fight_rules,
	dc_training_menu_native,
	dc_training_jukebox,
	dc_training_set_saved,
	dc_training_reload_char,
	dc_training_sizes,
	dc_training_settings_table,
	dc_training_get_punish_info,
} ;
#endif
#endif
