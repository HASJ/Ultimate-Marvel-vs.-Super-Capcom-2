/* The new select screens' part of the game: how each side's cursor moves over the roster, and what the port that draws
   them is told each frame (sel_look.h). */
#include "player.h"
#include "select.h"

Uint8 sel_look[2];		/* each side's layout, 0 the game's own grid: its cursor's moves follow it, whatever screen is drawn */
Uint8 sel_look_kept;	/* 1: they came with the match (system.c's canonical starts and the carry), so the host is not asked */

#ifdef MVC2_SELECT_LOOK
#include "sel_look.h"
#include "sel_look_tbl.h"

extern Uint32 sel_char_ck( PLAYER_WORK *tw, Uint8 side );
extern Uint8 sel_preview_drawn( Uint8 side, Uint8 no, Uint8 *posing, Uint16 **normal );
extern void sel_preview_put( Uint8 side, Uint8 no, Float x, Float y, Float scale, Float z );

/****************************************************************/
/*			The scene opens: each side's layout, the match's	*/
/*			own or else from the host							*/
/****************************************************************/
void sel_look_init( void )
{
	int i, no ;

	host_select_open() ;
	if( sel_look_kept ) return ;
	for( i = 0 ; i < 2 ; i ++ ){
		no = host_select_layout( i ) ;
		sel_look[i] = no > 0 && no < SELECT_SCREENS ? no : 0 ;
	}
}

/*==============================================================*/
/*			The cell beside a character's, itself where dir		*/
/*			is -1; -1 when it has no cell						*/
/*==============================================================*/
static Sint8 sel_look_beside( Uint8 side, Sint8 no, int dir )
{
	const Sint8 *next ;

	if( no < 0 || no >= SELECT_CHARS ) return -1 ;
	next = sel_look_next[sel_look[side] - 1][no] ;
	return dir < 0 && next[0] >= 0 ? no : next[dir < 0 ? 0 : dir] ;
}

/****************************************************************/
/*			The cursor steps from the member's character to		*/
/*			the next the side can take that way. A way with		*/
/*			none leaves it where it is, so it always ends		*/
/****************************************************************/
void sel_look_step( PLAYER_WORK *tw, Uint8 side, Uint16 sw )
{
	Sint8 from = tw->load_type, no = from ;
	int across = -1, along = -1, i ;

	if( ( sw & ( KEY_UP | KEY_DOWN ) ) != ( KEY_UP | KEY_DOWN ) ) along = sw & KEY_UP ? 0 : sw & KEY_DOWN ? 1 : -1 ;
	if( ( sw & ( KEY_LEFT | KEY_RIGHT ) ) != ( KEY_LEFT | KEY_RIGHT ) ) across = sw & KEY_LEFT ? 2 : sw & KEY_RIGHT ? 3 : -1 ;
	for( i = 0 ; i < SELECT_CHARS ; i ++ ){
		no = sel_look_beside( side, sel_look_beside( side, no, across ), along ) ;
		if( no < 0 ) break ;
		tw->load_type = no ;
		if( sel_char_ck( tw, side ) ) return ;
	}
	/* where it was, or, from a character that can't be taken, the first that can */
	for( i = -1 ; i < SELECT_CHARS ; i ++ ){
		no = i < 0 ? from : i ;
		if( sel_look_beside( side, no, -1 ) < 0 ) continue ;
		tw->load_type = no ;
		if( sel_char_ck( tw, side ) ) return ;
	}
	tw->load_type = from ;
}

/*==============================================================*/
/*			What a side is doing								*/
/*==============================================================*/
static int sel_look_side_step( Uint8 side, int scene )
{
	PLAYER_WORK *pl_w = &pl_work[side] ;

	if( scene < SELECT_PICK ) return SELECT_AWAY ;
	if( scene > SELECT_PICK ) return SELECT_READY ;
	if( pl_w->routine_0 == 0 ) return SELECT_AWAY ;
	if( pl_w->routine_0 < 4 ) return SELECT_COMING ;
	if( pl_w->routine_0 <= 6 ) return pl_w->routine_0 == 6 && pl_w->routine_1 >= 2 ? SELECT_ASSIST : SELECT_BROWSE ;
	return pl_w->routine_0 == 7 ? SELECT_SPEED : SELECT_READY ;
}

static void sel_look_side_set( SELECT_SIDE *s, Uint8 side, int scene )
{
	PLAYER_WORK *tw ;
	SELECT_MEMBER *m ;
	Uint8 no, posing ;
	Uint16 *normal ;

	s->cpu = ( ( scene == SELECT_CPU && Sys->r_no_4 >= 1 ) || scene == SELECT_NEXT ) && side == sel_w.cpu_side ;
	s->in = s->cpu || ( ( Sys->new_side | Sys->play_side ) >> side & 1 ) ;
	s->step = s->in ? sel_look_side_step( side, scene ) : SELECT_AWAY ;
	s->member = scene == SELECT_PICK && pl_work[side].timer1 < 2 ? pl_work[side].timer1 : scene < SELECT_PICK ? 0 : 2 ;
	s->layout = sel_look[side] ;
	s->handicap = pl_work[side].handicap ;
	/* as entry_wait, entry.c */
	s->call = !( ( Sys->new_side | Sys->play_side ) >> side & 1 ) && !Sys->ending_flag && !Sys->entry_stop && !Sys->join_flag
	 && !Sys->no_challenge_flag ? Sys->disp_line : 0 ;
	for( no = 0 ; no < 2 ; no ++ ){
		s->open[no] = sel_w.char_open[side][no] ;
		s->free[no] = sel_w.char_free[side][no] ;
	}
	for( no = 0 ; no < 3 ; no ++ ){
		tw = &pl_work[no * 2 + side] ;
		m = &s->of[no] ;
		m->fighter = tw->load_type ;
		m->assist = tw->pl_personal ;
		m->picked = s->in && scene >= SELECT_PICK && ( sel_w.pick_flag[side] >> no & 1 ) ;
		m->done = m->picked && ( sel_w.pick_flag[side] >> ( no + 4 ) & 1 ) ;
		m->colour = m->picked ? tw->load_color : 0 ;
		m->shown = sel_preview_drawn( side, no, &posing, &normal ) ;
		m->posing = m->shown && posing ;
		m->normal = m->picked && m->shown ? normal : NULL ;
	}
}

/****************************************************************/
/*			Draw the scene in the host's screen, with the		*/
/*			sprites between its layers. The game's state is		*/
/*			left as it was										*/
/****************************************************************/
void sel_look_disp( void )
{
	SELECT_VIEW view ;
	Uint8 side, no ;
	int pass ;
	Float x, y, scale, w ;

	memset( &view, 0, sizeof( view ) ) ;
	if( Sys->r_no_2 == 2 ) view.scene = SELECT_NEXT ;
	else view.scene = Sys->r_no_3 > 0 && Sys->r_no_3 <= SELECT_NEXT ? Sys->r_no_3 - 1 : SELECT_ENTER ;
	view.step = Sys->r_no_4 ;
	view.substep = Sys->r_no_5 ;
	view.count = Sys->cnt_0 ;
	view.clock = Sys->game_timer0 ;
	view.stage = stage_no ;
	view.speed = Sys->game_speed ;
	view.timer = -1 ;
#ifdef TARGET_DC
	view.versus = Sys->home_mode == HOME_VERSUS ;
	view.stage_cursor = sel_w.stage_cur ;
	if( Sys->home_mode == HOME_NETWORK && view.scene == SELECT_PICK ) view.timer = ( sel_w.sel_timer + 59 ) / 60 ;
#endif
	for( side = 0 ; side < 2 ; side ++ ) sel_look_side_set( &view.side[side], side, view.scene ) ;
	host_select( &view ) ;
	for( side = 0 ; side < 2 ; side ++ ){
		for( no = 0 ; no < 3 ; no ++ ){
			if( !view.side[side].of[no].shown ) continue ;
			for( pass = 0 ; host_select_foot( side, no, pass, &x, &y, &scale, &w ) ; pass ++ ) sel_preview_put( side, no, x, y, scale, w ) ;
		}
	}
}
#endif

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "sel_look.c" End of File	*/
