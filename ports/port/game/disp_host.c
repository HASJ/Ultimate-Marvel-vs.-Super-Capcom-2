/*
 * disp_host.c  disp.c, with one more routine, and the paintings named
 *
 * The drawing makes each model's matrix (obj_calc, into obj_mtx), and one piece of game logic reads it back: stage
 * 02's machine part (set02_00's part 5) takes its place in the world from its matrix when the machine stops. So a
 * frame that rollback replays without drawing still makes those matrices, with disp_matrices, or the two sides of a
 * netplay match end up with that part in different places.
 *
 * Not on the PSP, the 3DS and the MiSTer: before the model of the hyper cut-in, the tag freeze or the team hyper is
 * drawn, the library is told which fighter its picture is of, and draws his painting on it (nl_painting.h). The fighter
 * is the work's own (ef_w: pl_pic_set, pl_tag_portrait_show), read as it is then, and nothing is written. The same for
 * the face in a life bar of the port's looks, whose fighter is the bar's master_w (gauge_set).
 */

#include "player.h"
#include "../nl/nl_painting.h"

#ifdef NL_PAINTINGS
static void painting_named( PLAYER_WORK *w ) ;
/* obj_disp's two ways to draw a model of the front's, the only ones in disp.c that use these */
#define nlObjPut( obj ) ( painting_named( w ), nlObjPut( obj ), nl_painting_done() )
#define nlObjPutTrnsl( obj, trs ) ( painting_named( w ), nlObjPutTrnsl( obj, trs ), nl_painting_done() )
/* the life bars in the port's looks, which it draws itself */
#define gauge_hud_replace hud_replace_named
#endif
#include "disp.c"
#undef gauge_hud_replace

#ifdef NL_PAINTINGS
#define PICTURE_OBJ	108		/* in obj_dm00: the hyper's and the tag's, then the team's three (pl_pic_init, tag_portrait_main) */

static void painting_named( PLAYER_WORK *w )
{
	PLAYER_WORK *pl_w ;
	int i, no ;

	if( !obj_dm00 || w->obj != obj_dm00->obj[PICTURE_OBJ] ){
		if( !obj_dm00 ) return ;
		for( no = 1 ; no < 4 ; no ++ ) if( w->obj == obj_dm00->obj[PICTURE_OBJ + no] ) break ;
		if( no == 4 ) return ;
	} else no = 0 ;
	for( i = 0 ; i < 6 ; i ++ ){
		pl_w = &pl_work[i] ;
		if( pl_w != w->ef_w || pl_w->col_adrs == 0 ) continue ;
		nl_painting_draw( no ? NL_PAINTING_TEAM + no - 1 : NL_PAINTING_HYPER, pl_w->load_type, pl_w->pl_color,
			( Uint16 * )pl_w->col_adrs + pl_w->pl_color * 128 ) ;
	}
}
#endif

#if defined( NL_PAINTINGS ) && defined( MVC2_FIGHT_HUD )
#define FACE_OBJ( no )	( ( ( no ) & 1 ? 73 : 64 ) + ( no ) / 2 )	/* a life bar's face, by its fighter's work (gauge_icon_obj_tbl) */
#define BAR_OBJ( side )	( ( side ) ? 70 : 61 )	/* a life bar's frame, which the port's looks are drawn from */

extern int gauge_hud_replace( PLAYER_WORK *w, const FightHud *hud ) ;
extern Sint8 assist_saved_personal[6] ;

/* his face, over the colour of the assist he was picked with: an extra assist lends him another meanwhile */
int hud_replace_named( PLAYER_WORK *w, const FightHud *hud )
{
	PLAYER_WORK *pl_w = w->master_w ;
	int n, no = pl_w - pl_work ;

	if( ( w->obj == obj_dm00->obj[BAR_OBJ( 0 )] || w->obj == obj_dm00->obj[BAR_OBJ( 1 )] ) && no >= 0 && no < 6 && pl_w->col_adrs ){
		nl_painting_face( obj_dm00->obj[FACE_OBJ( no )][9] & 0x1fffff, pl_w->load_type, pl_w->pl_color,
			( Uint16 * )pl_w->col_adrs + pl_w->pl_color * 128,
			assist_saved_personal[no] >= 0 ? assist_saved_personal[no] : pl_w->pl_personal ) ;
	}
	n = gauge_hud_replace( w, hud ) ;
	nl_painting_done() ;
	return n ;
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
