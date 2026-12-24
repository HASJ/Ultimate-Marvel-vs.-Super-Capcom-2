/* Morrigan's Soul Fist (character 03's shot 00): thrown straight from the ground, or down and
   forward from the air until it reaches her ground, or up and forward at 30 or 60 degrees (the
   Diagonal Soul Fist, type 2), or level from the air (the Horizontal Aerial Soul Fist, type 3);
   it flies until it hits or leaves the screen. */
#include "player.h"
#include "pl_char.h"
#include "pl03_def.h"

static void shl03_00_main( PLAYER_WORK *ew );


/*==============================================================*/
/*			The Soul Drain's shots (types 4 to 7) take gauge	*/
/*			from the opponent when they hit a player who is		*/
/*			not guarding: PL03_DRAIN_POINTS, or what the		*/
/*			opponent has if that is less; she gets what was		*/
/*			taken, up to a full gauge. A guarded hit,			*/
/*			a hit on armour or on another work takes nothing.	*/
/*			The gauge of a side is its level (0 to 5) times 144	*/
/*			and its points; at level 5 the points stay 0.		*/
/*			Called on the frame the shot sees it touched		*/
/*			something, before it turns into its hit animation.	*/
/*			MVC2_DRAIN_TRACE=1 logs every touch of such a shot	*/
/*==============================================================*/
static void shl03_00_drain( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = ew->em_w ;
	Sint32 opp = -1, mine = 0, take = 0, opp_before = -1, mine_before = -1 ;
	int on = 0 ;
	const char *ev = "none" ;

	if( ew->type < 4 ) return ;
	if( em ){	/* another work (a projectile or an effect it touched) has no gauge pointers: only a fighter counts */
		int slot ;
		for( slot = 0 ; slot < 6 && em != &pl_work[ slot ] ; slot++ ) ;
		if( slot == 6 ) em = NULL ;
	}
	if( em && em->gauge_level && em->gauge ) opp_before = *em->gauge_level * 144 + *em->gauge ;
	if( pl_w->gauge_level && pl_w->gauge ) mine_before = *pl_w->gauge_level * 144 + *pl_w->gauge ;
#ifdef HOST_PORT
	{
		on = host_env_on( "MVC2_DRAIN_TRACE" ) ;
	}
#endif
	if( !( ew->hit_flag & HR_HIT ) || !em ) ev = "nohit" ;
	else if( ew->hit_flag & ( HR_GUARD | HR_ARMOR | HR_KIND_MASK ) ) ev = "guard" ;
	else if( !em->gauge_level || !em->gauge || !pl_w->gauge_level || !pl_w->gauge ) ev = "nogauge" ;
	else {
		opp = *em->gauge_level * 144 + *em->gauge ;
		mine = *pl_w->gauge_level * 144 + *pl_w->gauge ;
		take = PL03_DRAIN_POINTS ;
		if( take > opp ) take = opp ;
#if defined(HOST_PORT) && defined(TARGET_DC)
		if( Sys->home_mode == HOME_TRAINING && Sys->auto_gauge == TRAINING_GAUGE_INFINITE ) take = 0 ;
#endif
		ev = "hit" ;
		if( take > 0 ){
			opp -= take ;
			mine += take ;
			if( mine > 5 * 144 ) mine = 5 * 144 ;	/* a full gauge gains nothing; the opponent loses the points all the same */
			*em->gauge_level = ( Sint8 )( opp / 144 ) ;
			*em->gauge = ( Sint16 )( opp % 144 ) ;
			*pl_w->gauge_level = ( Sint8 )( mine / 144 ) ;
			*pl_w->gauge = ( Sint16 )( mine % 144 ) ;
		}
	}
#ifdef HOST_PORT
	if( on ){
		host_log( "DRAIN f=%u pl=%d type=%d ev=%s hit_flag=%02x take=%d opp=%d->%d mine=%d->%d",
			host_frame(), pl_w->pl_no, ew->type, ev, ew->hit_flag & 0xff, ( int )take, ( int )opp_before,
			em && em->gauge_level && em->gauge ? *em->gauge_level * 144 + *em->gauge : -1,
			( int )mine_before,
			pl_w->gauge_level && pl_w->gauge ? *pl_w->gauge_level * 144 + *pl_w->gauge : -1 ) ;
	}
#endif
}

/*==============================================================*/
/*			The Soul Drain's palette line, one none of her		*/
/*			sprites uses, filled with lights and shades of her	*/
/*			costume's hair (colour 2 of her first line). Whole	*/
/*			numbers only, so two machines agree. pl_color_set	*/
/*			calls it as well, when it puts all her lines back	*/
/*==============================================================*/
#define	PL03_HAIR_COL		2

void pl03_drain_col( PLAYER_WORK *pl_w )
{
	/* by colour of the shot's picture: 15 is white, 0 her hair and -15 the darkest shade; 1 to 8 are its fire (white to
	   red), 9 to 15 its skull (white to blue) */
	static const Sint8 level[16] = { 0, 15, 11, 6, 0, -3, -5, -8, -11, 13, 9, 4, 0, -3, -6, -9 } ;
	COL_WORK *dst = &col_work[pl_w->col_no + PL03_DRAIN_LINE] ;
	int hair = get_pl_col_adrs( pl_w )[PL03_HAIR_COL] ;
	int max = 0, min = 15 ;
	int i, sh, c, v, dark, col ;

	for( sh = 8 ; sh >= 0 ; sh -= 4 ){
		c = hair >> sh & 15 ;
		if( c > max ) max = c ;
		if( c < min ) min = c ;
	}
	dst->trans_flag = 1 ;
	dst->col[0] = 0 ;
	for( i = 1 ; i < 16 ; i ++ ){
		col = 0xf000 ;
		for( sh = 8 ; sh >= 0 ; sh -= 4 ){
			c = hair >> sh & 15 ;
			if( level[i] >= 0 ) v = c + ( ( 15 - c ) * level[i] + 7 ) / 15 ;
			else {	/* a shade is stronger in colour than the hair, a pale hair's three times as much, or it would be grey */
				dark = -level[i] ;
				v = c * ( 15 - dark ) / 15 - ( max - c ) * ( max - min < 5 ? 3 : 1 ) * dark / 15 ;
				if( v < 0 ) v = 0 ;
			}
			col |= v << sh ;
		}
		dst->col[i] = ( Uint16 )col ;
	}
}

/*==============================================================*/
/*			Draw a Soul Drain's shot in the colour of her hair:	*/
/*			the Soul Fist's pictures (line 3 of her eight),		*/
/*			moved to the Soul Drain's line. Most of them come	*/
/*			from the sprite set loaded with the fight, whose	*/
/*			colours cannot change; without SPR_NO_SET the same	*/
/*			sprite is cut up each frame, in the line asked for.	*/
/*			After the shot's own step, which sets its picture	*/
/*==============================================================*/
static void shl03_00_drain_draw( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	pl03_drain_col( pl_w ) ;
	ew->col_no = pl_w->col_no + PL03_DRAIN_LINE - 3 ;
	if( ew->spr_no != -1 ) ew->spr_no &= SPR_NO_MASK ;
}

/*==============================================================*/
/*			A shot's end frees the flag that stops her next		*/
/*			ground shot, unless a dash cancel has let go of it	*/
/*			since the shot was made (lw->shot_gen moved on):	*/
/*			the flag is then the newer shot's					*/
/*==============================================================*/
static void shl03_00_flag_free( PLAYER_WORK *ew, PL03_LOCAL_W *lw )
{
	if( ew->sub_type == lw->shot_gen ) lw->shot_flag = 0 ;
}

/*==============================================================*/
/*			The Soul Fist (types 0 to 3, every angle and the	*/
/*			Mirror Image's twins) takes its first collision		*/
/*			with another projectile and flies on; the second	*/
/*			ends it, as does any hit or guard of a fighter		*/
/*			(shot_clash_absorb, hit.c). The Soul Drain's shots	*/
/*			(types 4 to 7) end at the first, as before			*/
/*==============================================================*/
static void shl03_00_clash( PLAYER_WORK *ew )
{
	if( ew->type < 4 ) shot_clash_absorb( ew ) ;
}

/****************************************************************/
/*			It returns nothing: its callers test r0, which		*/
/*			is left 0 only when no work was free				*/
/****************************************************************/
int shl03_00_set( PLAYER_WORK *pl_w, Uint8 type, Uint8 no )
{
	PLAYER_WORK *ew ;
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	if( ( ew = work_get( 0, CHAIN_SHL, LIST_END ) ) ){
		ew->jmp_addr = shl03_00_main ;
		ew->master_w = pl_w ;
		ew->pl_type = pl_w->pl_type ;
		ew->type = type ;
		ew->sub_type = lw->shot_gen ;	/* not `no`, which every caller leaves 0: the number of the shot flag's owner, see shl03_00_flag_free */
		ew->ef_no = 0x300 ;
	}
}

static void shl03_00_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w );
static void shl03_00_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w );
static void shl03_00_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w );
static void shl03_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w );

/*==============================================================*/
static void shl03_00_main( PLAYER_WORK *ew )
{
	static void ( *shl03_00_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_init, shl03_00_move, shl03_00_end, shl03_00_free,
	} ;
	PLAYER_WORK *pl_w = ew->master_w ;

	ew->prio = pl_w->prio ;
	shl03_00_jmp[ew->routine_0]( ew, pl_w ) ;
	if( ew->type >= 4 && ew->disp_flag ) shl03_00_drain_draw( ew, pl_w ) ;
}

/*==============================================================*/
/*			From the ground: straight out at her chest			*/
/*==============================================================*/
static void shl03_00_soul_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static Sint32 shl03_00_spd[] = { 0x50000, 0x60000 } ;	/* by strength, in 16.16 */

	BODY_SIZE_SET( ew, 0x20202424 ) ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	if( pl_w->team_type == 3 ){	/* as a variable counter: the same attack */
		ew->atck_no = pl03_at_soul ;
		HIT_RESET( ew ) ;
	}
	else {
		ew->atck_no = pl03_at_soul ;
		HIT_RESET( ew ) ;
	}
	ew->pos.x = DOT_X( 32.0f ) ;
	ew->spd.x = shl03_00_spd[ew->atck_level] * 1.6666666f / 65536.0f ;
	if( ew->disp_dir ) ew->pos.x = ew->pos.x + pl_w->pos.x ;
	else {
		ew->pos.x = -ew->pos.x + pl_w->pos.x ;
		ew->spd.x = -ew->spd.x ;
	}
	ew->pos.y = pl_w->pos.y + DOT_Y( 48.0f ) ;
	ew->spd.y = 0.0f ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->char_no.b.grp = 21 ;
	ew->char_no.b.no = 11 ;
	pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
}

/*==============================================================*/
/*			From the air: down and forward						*/
/*==============================================================*/
static void shl03_00_jsoul_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static Sint32 shl03_00_jspd[][2] = { { 0x30000, 0x30000 }, { 0x38000, 0x38000 } } ;	/* x and y, by strength */

	BODY_SIZE_SET( ew, 0x20202424 ) ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	ew->atck_no = pl03_at_jsoul ;
	HIT_RESET( ew ) ;
	ew->pos.x = DOT_X( 32.0f ) ;
	ew->spd.x = shl03_00_jspd[ew->atck_level][0] * 1.6666666f / 65536.0f ;
	ew->spd.y = -( shl03_00_jspd[ew->atck_level][1] * 2.142857f / 65536.0f ) ;
	if( ew->disp_dir ) ew->pos.x = ew->pos.x + pl_w->pos.x ;
	else {
		ew->pos.x = -ew->pos.x + pl_w->pos.x ;
		ew->spd.x = -ew->spd.x ;
	}
	ew->pos.y = pl_w->pos.y + DOT_Y( 64.0f ) ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->char_no.b.grp = 21 ;
	ew->char_no.b.no = 13 ;
	pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
}

/*==============================================================*/
/*			Diagonal, from the ground: up and forward at 30 or	*/
/*			60 degrees by strength (the fist her turned body	*/
/*			sprites hold). The speed is the straight one's, split	*/
/*			by the angle; the fireball is turned to point along	*/
/*			its flight (rot[2], a 16-bit angle: the art faces	*/
/*			left, so a negative angle raises it; the draw code	*/
/*			mirrors it with the facing)							*/
/*==============================================================*/
static void shl03_00_dsoul_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static Sint32 shl03_00_spd[] = { 0x50000, 0x60000 } ;	/* by strength, in 16.16: the straight shot's */
	/* where the shot starts, in dots forward and up from her feet: the straight shot's (32, 48) turned about her
	   hip (PL03_AIM_PIVOT_BACK dots behind her and PL03_AIM_PIVOT_Y up, the pivot the turned body sprites were made
	   with) by the angle (pl03_aim: 30, 60, and 45 for the Soul Drain double's twin, type 5: no command fires it) */
	static Float shl03_00_start[][2] = { { 18.0f, 85.0f }, { -12.0f, 110.0f }, { 5.0f, 100.0f } } ;
	int lv = ew->atck_level ;
	int ang = ew->type == 5 ? 2 : lv ;	/* the angle by strength (30, 60), or 45 for the double's Soul Drain twin */

	BODY_SIZE_SET( ew, 0x20202424 ) ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	/* the 60 degree shot of the Diagonal Soul Fist (type 2, HP; the double's twin of 236HP is the same) has a hit row of its own,
	   a copy of the straight shot's, so that pl_bounce.c can give it alone a soft knockdown; the 30 degree and the Soul Drain's
	   45 degree shot (type 5) keep the shared row */
	ew->atck_no = ( ew->type == 2 && lv == 1 ) ? pl03_at_dsoul_h : pl03_at_soul ;
	HIT_RESET( ew ) ;
	ew->pos.x = DOT_X( shl03_00_start[ang][0] ) ;
	ew->spd.x = shl03_00_spd[lv] * pl03_aim( ang )->cos * 1.6666666f / 65536.0f ;
	ew->spd.y = shl03_00_spd[lv] * pl03_aim( ang )->sin * 2.142857f / 65536.0f ;
	if( ew->disp_dir ) ew->pos.x = ew->pos.x + pl_w->pos.x ;
	else {
		ew->pos.x = -ew->pos.x + pl_w->pos.x ;
		ew->spd.x = -ew->spd.x ;
	}
	ew->pos.y = pl_w->pos.y + DOT_Y( shl03_00_start[ang][1] ) ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->rot[2] = pl03_aim( ang )->rot & 0xffff ;
	ew->char_no.b.grp = 21 ;
	ew->char_no.b.no = 11 ;
	pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
}

/*==============================================================*/
/*			Horizontal, from the air: the straight shot's speed	*/
/*			by strength, level, with the air shot's hit and the	*/
/*			ground shot's picture (no turn); it starts where the	*/
/*			fist of her turned body is							*/
/*==============================================================*/
static void shl03_00_hsoul_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static Sint32 shl03_00_spd[] = { 0x50000, 0x60000 } ;	/* by strength, in 16.16: the straight shot's */
	/* where the shot starts, in dots forward and up from her feet: the glove of the firing pose (sprite 0x24a: 54 dots
	   forward, 52 up) turned about her body (0, PL03_JHSOUL_PIVOT_Y up) by PL03_JHSOUL_TURN (30 degrees, cos 0.8660254,
	   sin 0.5) */
	static Float shl03_00_start[2] = { 41.0f, 77.0f } ;
	int lv = ew->atck_level ;

	BODY_SIZE_SET( ew, 0x20202424 ) ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	ew->atck_no = pl03_at_jsoul ;
	HIT_RESET( ew ) ;
	ew->pos.x = DOT_X( shl03_00_start[0] ) ;
	ew->spd.x = shl03_00_spd[lv] * 1.6666666f / 65536.0f ;
	if( ew->disp_dir ) ew->pos.x = ew->pos.x + pl_w->pos.x ;
	else {
		ew->pos.x = -ew->pos.x + pl_w->pos.x ;
		ew->spd.x = -ew->spd.x ;
	}
	ew->pos.y = pl_w->pos.y + DOT_Y( shl03_00_start[1] ) ;
	ew->spd.y = 0.0f ;
	ew->acc.x = ew->acc.y = 0.0f ;
	ew->char_no.b.grp = 21 ;
	ew->char_no.b.no = 11 ;
	pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
}

/*==============================================================*/
static void shl03_00_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl03_00_init_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_soul_init, shl03_00_jsoul_init, shl03_00_dsoul_init, shl03_00_hsoul_init,
		shl03_00_soul_init, shl03_00_dsoul_init, shl03_00_jsoul_init, shl03_00_hsoul_init,	/* the Soul Drain's shots, types 4 to 7: the same four, which take gauge when they hit */
	} ;

	ew->routine_0 ++ ;
	CHAR_PART_COPY( ew, ew->master_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = ew->master_w->pl_no ;
	ew->pl_type = ew->master_w->pl_type ;
	ew->scale.x = ew->master_w->scale.x ;
	ew->scale.y = ew->master_w->scale.y ;
	ew->atck_level = ew->master_w->atck_level ;
	ew->work_no = ew->master_w->work_no ;
	ew->col_cnt = ew->master_w->col_cnt ;
	ew->scale = ew->master_w->scale ;
	ew->prio = ew->master_w->prio ;
	shl03_00_init_jmp[ew->type]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl03_00_soul_fly( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	shl03_00_clash( ew ) ;
	if( ew->hit_flag || ew->hit_box_no ){
		shl03_00_drain( ew, pl_w ) ;
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_1 ++ ;
		ew->char_no.b.grp = 21 ;
		ew->char_no.b.no = 12 ;
		pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	pl_char_move( ew ) ;
	hit_work_set( ew ) ;
}

/*--------------------------------------------------------------*/
static void shl03_00_soul_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( pl_char_move( ew ) < 0 ){
		ew->disp_flag = 0 ;
		ew->routine_0 ++ ;
	}
}

/*==============================================================*/
/*			Whether the shot is kept: it is on the screen		*/
/*			(across, or across and up and down when y is set).	*/
/*			The twin of a Mirror Image double (mirror_mark 2)	*/
/*			fired from off the screen is kept as well while it	*/
/*			still flies toward the screen's middle				*/
/*==============================================================*/
static int shl03_00_scr_ck( PLAYER_WORK *ew, int y )
{
	Float mid ;

	if( ew->mirror_mark == 2 ){
		mid = scr_work.eye[0].x ;
		if( ( ew->pos.x < mid && ew->spd.x > 0.0f ) || ( ew->pos.x > mid && ew->spd.x < 0.0f ) ){
			if( y ) return scr_in_y_ck( ew ) ;
			return 1 ;
		}
	}
	return y ? scr_in_ck( ew ) : scr_in_x_ck( ew ) ;
}

/*==============================================================*/
static void shl03_00_soul_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl03_00_soul_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_soul_fly, shl03_00_soul_hit,
	} ;
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	ew->sub_prio = -6 ;
	if( !shl03_00_scr_ck( ew, 0 ) ){
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_0 ++ ;
		ew->disp_flag = 0 ;
		return ;
	}
	shl03_00_soul_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*==============================================================*/
static void shl03_00_jsoul_fly( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	shl03_00_clash( ew ) ;
	if( ew->hit_flag || ew->hit_box_no || ew->pos.y < pl_w->ground_y ){
		shl03_00_drain( ew, pl_w ) ;
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_1 ++ ;
		ew->char_no.b.grp = 21 ;
		ew->char_no.b.no = 14 ;
		pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	pl_char_move( ew ) ;
	hit_work_set( ew ) ;
}

/*--------------------------------------------------------------*/
static void shl03_00_jsoul_hit( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	if( pl_char_move( ew ) < 0 ){
		ew->disp_flag = 0 ;
		ew->routine_0 ++ ;
	}
}

/*==============================================================*/
static void shl03_00_jsoul_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl03_00_jsoul_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_jsoul_fly, shl03_00_jsoul_hit,
	} ;
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	ew->sub_prio = -6 ;
	if( !shl03_00_scr_ck( ew, 0 ) ){
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_0 ++ ;
		ew->disp_flag = 0 ;
		return ;
	}
	shl03_00_jsoul_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*==============================================================*/
/*			Diagonal: as the straight one, turned, and gone		*/
/*			when it leaves the screen on any side				*/
/*==============================================================*/
static void shl03_00_dsoul_fly( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	shl03_00_clash( ew ) ;
	if( ew->hit_flag || ew->hit_box_no ){
		shl03_00_drain( ew, pl_w ) ;
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_1 ++ ;
		ew->rot[2] = 0 ;
		ew->char_no.b.grp = 21 ;
		ew->char_no.b.no = 12 ;
		pl_char_set( ew, ew->char_no.b.grp, ew->char_no.b.no ) ;
		return ;
	}
	ew->pos.x += ew->spd.x ;
	ew->spd.x += ew->acc.x ;
	ew->pos.y += ew->spd.y ;
	ew->spd.y += ew->acc.y ;
	pl_char_move( ew ) ;
	hit_work_set( ew ) ;
}

/*--------------------------------------------------------------*/
static void shl03_00_dsoul_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl03_00_dsoul_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_dsoul_fly, shl03_00_soul_hit,
	} ;
	PL03_LOCAL_W *lw = ( PL03_LOCAL_W * )pl_w->tlocal ;

	ew->sub_prio = -6 ;
	if( !shl03_00_scr_ck( ew, 1 ) ){
		shl03_00_flag_free( ew, lw ) ;
		ew->routine_0 ++ ;
		ew->disp_flag = 0 ;
		return ;
	}
	shl03_00_dsoul_jmp[ew->routine_1]( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl03_00_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	static void ( *shl03_00_move_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w ) = {
		shl03_00_soul_move, shl03_00_jsoul_move, shl03_00_dsoul_move, shl03_00_soul_move,
		shl03_00_soul_move, shl03_00_dsoul_move, shl03_00_jsoul_move, shl03_00_soul_move,
	} ;

	shl03_00_move_jmp[ew->type]( ew, pl_w ) ;
}

/*--------------------------------------------------------------*/
static void shl03_00_end( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	ew->routine_0 ++ ;
	ew->disp_flag = 0 ;
}

/*--------------------------------------------------------------*/
static void shl03_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	Push_work( ew ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "shl03_00.c" End of File	*/
