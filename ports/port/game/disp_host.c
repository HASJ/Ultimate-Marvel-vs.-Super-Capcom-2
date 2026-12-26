/*
 * disp_host.c  disp.c, with one more routine, and the paintings named
 *
 * The drawing makes each model's matrix (obj_calc, into obj_mtx), and one piece of game logic reads it back: stage
 * 02's machine part (set02_00's part 5) takes its place in the world from its matrix when the machine stops. So a
 * frame that rollback replays without drawing still makes those matrices, with disp_matrices, or the two sides of a
 * netplay match end up with that part in different places.
 *
 * Not on the PSP, the 3DS and the MiSTer: before a model that shows a fighter's picture is drawn, the library is told
 * which fighter it is of, and draws his shouting drawing or his painting's face on it (nl_painting.h). In the hyper
 * cut-in, the tag freeze and the team hyper he is the work's own (ef_w: pl_pic_set, pl_tag_portrait_show), in a life bar
 * its master_w (gauge_set, gauge_icon_set), and on the versus screen the model tells (st_demo_ef1_set). All of it is read
 * as it is then, and nothing is written.
 *
 * A variable counter, which has no picture in the game, gets the tag's here, from what the fight's memory says.
 */

#include "player.h"
#include "naomi_state.h"
#include "../nl/nl_painting.h"

#ifdef NL_PAINTINGS
static void painting_named( PLAYER_WORK *w ) ;
static void painting_versus( int *obj ) ;
/* obj_disp's two ways to draw a model of the front's, the only ones in disp.c that use these */
#define nlObjPut( obj ) ( painting_named( w ), nlObjPut( obj ), nl_painting_done() )
#define nlObjPutTrnsl( obj, trs ) ( painting_named( w ), nlObjPutTrnsl( obj, trs ), nl_painting_done() )
/* the versus screen's, among the stage's */
#define nlObjPutUseViewMatrix( obj ) ( painting_versus( obj ), nlObjPutUseViewMatrix( obj ), nl_painting_done() )
/* the life bars in the port's styles, which it draws itself */
#define gauge_hud_replace hud_replace_named
#define game_disp game_disp_all
#endif
#include "disp.c"

#ifdef NL_PAINTINGS
#undef gauge_hud_replace
#undef game_disp
#undef nlObjPutTrnsl

#define PICTURE_OBJ	108		/* in obj_dm00: the hyper's and the tag's, then the team's three (pl_pic_init, tag_portrait_main) */
#define FACE_OBJ( no )	( ( ( no ) & 1 ? 73 : 64 ) + ( no ) / 2 )	/* a life bar's face, by its fighter's work (gauge_icon_obj_tbl) */
#define BAR_OBJ( no )	( ( no ) & 1 ? 70 : 61 )	/* a life bar's frame, which the port's styles are drawn from */

extern const Uint16 *painting_lines( PLAYER_WORK *w, int *color ) ;	/* sprite_host.c */
extern Sint8 assist_saved_personal[6] ;

/* a fighter's face, over the colour of the assist he was picked with: an extra assist lends him another meanwhile */
static void painting_face( PLAYER_WORK *pl_w, int window )
{
	const Uint16 *lines ;
	int color, no = pl_w - pl_work ;

	if( no < 0 || no >= 6 || !( lines = painting_lines( pl_w, &color ) ) ) return ;
	nl_painting_face( obj_dm00->obj[FACE_OBJ( no )][9] & 0x1fffff, pl_w->load_type, color, lines,
		assist_saved_personal[no] >= 0 ? assist_saved_personal[no] : pl_w->pl_personal, window ) ;
}

static void painting_named( PLAYER_WORK *w )
{
	const Uint16 *lines ;
	int i, no, color ;

	if( !obj_dm00 ) return ;
	for( i = 0 ; i < 6 ; i ++ ){
		if( w->obj == obj_dm00->obj[FACE_OBJ( i )] ){
			painting_face( w->master_w, 0 ) ;
			return ;
		}
	}
	for( no = 0 ; w->obj != obj_dm00->obj[PICTURE_OBJ + no] ; ) if( ++ no == 4 ) return ;
	for( i = 0 ; i < 6 && w->ef_w != &pl_work[i] ; i ++ ) ;
	if( i == 6 || !( lines = painting_lines( w->ef_w, &color ) ) ) return ;
	if( no ) nl_painting_draw( NL_PAINTING_TEAM + no - 1, w->ef_w->load_type, color, lines ) ;
	else if( pl_counter_tag_invert_ck() ) nl_painting_turned( w->ef_w->load_type, color, lines ) ;
	else nl_painting_draw( NL_PAINTING_HYPER, w->ef_w->load_type, color, lines ) ;
}

/* the versus screen's six (st_demo_ef1_set, tex_set_st_demo): the first side's three, then the other's */
static void painting_versus( int *obj )
{
	PLAYER_WORK *pl_w ;
	const Uint16 *lines ;
	int no, color ;

	if( Sys->r_no_2 != 2 || Sys->r_no_3 != 2 || !obj_dm02 ) return ;
	for( no = 0 ; obj != obj_dm02->obj[1 + no] ; ) if( ++ no == 6 ) return ;
	pl_w = &pl_work[no % 3 * 2 + no / 3] ;
	if( ( lines = painting_lines( pl_w, &color ) ) ) nl_painting_draw( NL_PAINTING_VERSUS + no, pl_w->load_type, color, lines ) ;
}

#ifdef MVC2_FIGHT_HUD
extern int gauge_hud_replace( PLAYER_WORK *w, const FightHud *hud ) ;
int hud_replace_named( PLAYER_WORK *w, const FightHud *hud )
{
	int n ;

	if( w->obj == obj_dm00->obj[BAR_OBJ( 0 )] || w->obj == obj_dm00->obj[BAR_OBJ( 1 )] ) painting_face( w->master_w, 1 ) ;
	n = gauge_hud_replace( w, hud ) ;
	nl_painting_done() ;
	return n ;
}
#endif

/* The variable counter's picture: the partner who comes in (change_vcounter), where the super tag shows one and as large
   (pl_tag_portrait_show), for as long as the counter stops the fight. No work is made for it, and the library's own
   memory, which the state keeps, is left as it was */
#define COUNTER_FADE	4		/* frames it fades in over */

static void counter_picture( void )
{
	PLAYER_WORK *pl_w ;
	const Uint16 *lines ;
	VEC3 pos, scale ;
	Float trnsl ;
	int i, color, age ;

	if( !board_drawn() || !obj_dm00 || !vs_sys_work.game_stop || Sys->game_status == 64 || flash_flag_get() > 1 ) return ;
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		if( !pl_w->be_flag || !pl_w->hyper_stop_flag || pl_w->routine_1 != PL_NORM || pl_w->act_st != N_CHANGE
		 || pl_w->change_type != 5 || !( lines = painting_lines( pl_w, &color ) ) ) continue ;
		nl_painting_plain( pl_w->load_type, color, lines ) ;
		if( nl_painting_shown() ){
			age = ( Uint8 )-pl_w->hyper_stop_timer ;	/* it counts down from 0 (hyper_stop_set, pl_hyper_stop_ck) */
			trnsl = age < COUNTER_FADE ? ( Float )( age + 1 ) / ( COUNTER_FADE + 1 ) : 1.0f ;
			scr_2d_matrix_set() ;
			nlPushMatrix( 0 ) ;
			nlUnitMatrix() ;
			pos.x = pl_w->pl_no ? 48.0f : -48.0f ;
			pos.y = 5.0f ;
			pos.z = -60.0f ;
			scale.x = scale.y = scale.z = 0.11f ;
#ifdef TARGET_DC
			if( option_w.adjust_size == 1 ){	/* as obj_calc fits the front's models (OBJ_FIT) */
				pos.y *= 0.93f ;
				scale.y *= 0.93f ;
			}
#endif
			nlTranslateV( &pos ) ;
			nlRotateAY( pl_w->pl_no ? 0x8000 : 0 ) ;
			nlScaleV( &scale ) ;
			nlSetScaleFactor( 0.11f ) ;
			nlObjPutTrnsl( obj_dm00->obj[PICTURE_OBJ], trnsl ) ;
			nlPopMatrix( 1 ) ;
		}
		nl_painting_done() ;
	}
}

void game_disp( void )
{
	game_disp_all() ;
	counter_picture() ;
}
#endif

/* the stage objects' matrices as game_disp makes them, and nothing drawn: on stage 02 alone, whose machine's parts
   are all in list 5 */
void disp_matrices( void )
{
	if( stage_no != 2 || flash_flag_get() || Sys->hyper_bg ) return ;
	scr_matrix_set() ;
	obj_calc_list( 5 ) ;
}
