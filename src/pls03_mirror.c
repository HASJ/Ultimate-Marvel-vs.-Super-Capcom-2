/* Morrigan's Mirror Image (hyper combo, 22PP on the ground): an install that gives her a double,
   Lilith, on the far side of the opponent's point character. The double is a work of the
   stop-proof shot list (CHAIN_SHL_ST) that each frame takes her animation, colours and attack as they
   are, mirrored about the opponent: the same distance from him on his other side, at her height,
   turned to face him, held at neither the screen's edge nor the stage's wall. When it starts,
   Lilith comes out of Morrigan and flies across to her place (the end's flight to her, the other
   way). It strikes with her own boxes and hit data, as her (work_no), and cannot be
   struck, pushed or thrown. Its body counts against the opponent's as hers does (pl03_mirror_push_hold,
   at the end of this file): while it follows, her walking or jumping into him moves her and not him,
   and every other push moves him as before. Its own attacks (its body's, not its twin shots') do damage, gauge,
   mark and sound only: no stun, push, launch, bounce or other change in the opponent, and a guard
   of them gives the chip only (mirror_mark MIRROR_MARK_BODY, hit.c and pl_damage_mirror in
   pl_dmg.c); they add nothing to the combo count or the damage scaling, and a hit that would
   take the last of the vital goes the ordinary way, so the knock-out is the usual one. The install costs a level to start, then drains a level every 600
   frames until the gauge is empty; 22PP again ends it at no cost, and so does any other hyper
   combo of hers. The install's state is in her tlocal (pl03_mirror.h), nothing in file-scope
   variables, so two Morrigans keep their own. */
#include "player.h"
#include "pl_char.h"
#include "pl_color.h"
#include "pl03_mirror.h"


static void mirror_copy_main( PLAYER_WORK *ew );

/* 22PP (down, the stick let go, down again, and both punches together): the array is in s_pl03.c with her other commands */
extern Uint16 com_mirror[] ;

/*==============================================================*/
/*			The port's switches (environment variables), read	*/
/*			once; each is the same for both players. They are	*/
/*			for tests and leave the game as it is when unset		*/
/*==============================================================*/
#ifdef HOST_PORT
static int mirror_env( int *cache, const char *name )
{
	if( *cache < 0 ) *cache = host_env_on( name ) ;
	return *cache ;
}
static int env_test = -1, env_no_auto = -1, env_hit_her = -1, env_hit_early = -1, env_no_push = -1, env_only = -1, env_low = -1 ;
#define	MIRROR_TEST		mirror_env( &env_test, "MVC2_MIRROR_TEST" )		/* the install is on from the fight's start */
#define	MIRROR_TRACE	host_env_on( "MVC2_MIRROR_TRACE" )	/* a line a frame in mvc2.log */
#define	MIRROR_NO_AUTO	mirror_env( &env_no_auto, "MVC2_MIRROR_NO_AUTO_GAUGE" )	/* training's auto gauge off while it is on */
#define	MIRROR_HIT_HER	mirror_env( &env_hit_her, "MVC2_MIRROR_HIT_HER" )	/* the opponent's standing LP strikes her 150 frames into the double's following */
#define	MIRROR_HIT_EARLY	mirror_env( &env_hit_early, "MVC2_MIRROR_HIT_EARLY" )	/* the same 48 frames in, leaving her a point of gauge */
#define	MIRROR_NO_PUSH	mirror_env( &env_no_push, "MVC2_MIRROR_NO_PUSH" )	/* her body shoves the opponent as it did before the double had a position box */
#define	MIRROR_ONLY_DOUBLE	mirror_env( &env_only, "MVC2_MIRROR_ONLY_DOUBLE" )	/* her own attacks never strike: only the double does (a test of its damage-only hits) */
#define	MIRROR_LOW_VITAL	mirror_env( &env_low, "MVC2_MIRROR_LOW_VITAL" )	/* the opponent has 3 points of vital left, and the training knocks out (a test of a knock-out by the double) */
#else
#define	MIRROR_TEST		0
#define	MIRROR_TRACE	0
#define	MIRROR_NO_AUTO	0
#define	MIRROR_HIT_HER	0
#define	MIRROR_HIT_EARLY	0
#define	MIRROR_NO_PUSH	0
#define	MIRROR_ONLY_DOUBLE	0
#define	MIRROR_LOW_VITAL	0
#endif

/*==============================================================*/
/*			Her side's gauge in points: levels of 144 and the	*/
/*			part of the next one								*/
/*==============================================================*/
static int mirror_gauge_points( PLAYER_WORK *pl_w )
{
	if( !pl_w->gauge_level || !pl_w->gauge ) return 0 ;
	return *pl_w->gauge_level * PL03_MIRROR_LEVEL_POINTS + *pl_w->gauge ;
}

/*--------------------------------------------------------------*/
static void mirror_gauge_take( PLAYER_WORK *pl_w, int no )
{
#if defined(HOST_PORT) && defined(TARGET_DC)
	if( Sys->home_mode == HOME_TRAINING && Sys->auto_gauge == TRAINING_GAUGE_INFINITE ) return ;
#endif
	while( no -- > 0 ){
		if( *pl_w->gauge > 0 ) -- *pl_w->gauge ;
		else if( *pl_w->gauge_level > 0 ){
			-- *pl_w->gauge_level ;
			*pl_w->gauge = PL03_MIRROR_LEVEL_POINTS - 1 ;
		} else return ;
	}
}

/*==============================================================*/
/*			Her double, if the work she holds is still hers		*/
/*			(a new round's work_init clears every work)			*/
/*==============================================================*/
static PLAYER_WORK *mirror_copy_get( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;
	PLAYER_WORK *ew = mw->copy_w ;

	if( ew && ( ew->jmp_addr != mirror_copy_main || ew->master_w != pl_w || ew->chain_no != CHAIN_SHL_ST ) ){
		ew = 0 ;
		mw->copy_w = 0 ;
	}
	return ew ;
}

/*==============================================================*/
/*			Makes her double										*/
/*==============================================================*/
static PLAYER_WORK *mirror_copy_set( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;
	PLAYER_WORK *ew ;

	if( ( ew = mirror_copy_get( pl_w ) ) ) return ew ;
	if( !( ew = work_get( 0, CHAIN_SHL_ST, LIST_END ) ) ) return 0 ;
	ew->jmp_addr = mirror_copy_main ;
	ew->master_w = pl_w ;
	ew->pl_type = pl_w->pl_type ;
	ew->pl_no = pl_w->pl_no ;
	ew->work_no = pl_w->work_no ;
	ew->ef_no = 0x0380 ;
	ew->mirror_mark = MIRROR_MARK_BODY ;	/* its hits do damage only (hit.c, pl_damage_mirror) */
	mw->copy_w = ew ;
	return ew ;
}

/*==============================================================*/
/*			Whether she is where the double can show: the		*/
/*			point character, in the fight						*/
/*==============================================================*/
static int mirror_master_ok( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_type != PL_MORRIGAN ) return 0 ;
	if( !pl_w->be_flag || pl_w->team_no ) return 0 ;
	if( vs_sys_work.vs_st != VS_FIGHT ) return 0 ;
	if( !pl_w->target_w || !pl_w->target_w->be_flag ) return 0 ;
	return 1 ;
}

/*==============================================================*/
static void mirror_log( PLAYER_WORK *pl_w, const char *ev )
{
#ifdef HOST_PORT
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	if( !MIRROR_TRACE ) return ;
	host_log( "MIRROR_EV f=%u pl=%d ev=%s on=%d why=%d gauge=%d lv=%d acc=%d r1=%d act=%d sp=%d copy=%d",
		host_frame(), pl_w->pl_no, ev, mw->on, mw->end_why, mirror_gauge_points( pl_w ),
		pl_w->gauge_level ? *pl_w->gauge_level : -1, ( int )mw->drain_acc, pl_w->routine_1, pl_w->act_st,
		pl_w->pl_sp_type, mw->copy_w != 0 ) ;
#endif
}

/*==============================================================*/
/*			The install starts: Lilith comes out of Morrigan at once, so	*/
/*			that she flies out while the hyper's flash stops the	*/
/*			game (the double's list runs through it)			*/
/*==============================================================*/
static void mirror_on( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	mw->on = 1 ;
	mw->end_why = 0 ;
	mw->drain_acc = 0 ;
	if( mirror_master_ok( pl_w ) ) mirror_copy_set( pl_w ) ;
	mirror_log( pl_w, "on" ) ;
}

/*--------------------------------------------------------------*/
static void mirror_off( PLAYER_WORK *pl_w, Uint8 why )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	if( !mw->on ) return ;
	mw->on = 0 ;
	mw->end_why = why ;
	mw->drain_acc = 0 ;
#ifdef HOST_PORT
	if( MIRROR_NO_AUTO ) Sys->auto_gauge = 1 ;
#endif
	mirror_log( pl_w, "off" ) ;
}

/****************************************************************/
/*			Her part, each frame she moves, from pl03_main:		*/
/*			the ends, the drain and the double					*/
/****************************************************************/
void pl03_mirror_main( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	mirror_copy_get( pl_w ) ;
	if( mw->col_on && ( pl_w->act_st != N_SUPER || pl_w->pl_sp_type != pl03_sp_mirror ) ){
		mw->col_on = 0 ;	/* her start pose cut short (a hit): her own colours back */
		pl_color_set( pl_w, PC_DEFAULT ) ;
	}
	if( MIRROR_TEST && !mw->on && !mw->end_why && mirror_master_ok( pl_w ) ) mirror_on( pl_w ) ;
	if( !mw->on ) return ;
	if( vs_sys_work.vs_st > VS_FIGHT ){
		mirror_off( pl_w, PL03_MIRROR_END_ROUND ) ;
		return ;
	}
	if( pl_w->vital_new <= 0 ){	/* she is knocked out: she lies there until her partner comes in */
		mirror_off( pl_w, PL03_MIRROR_END_KO ) ;
		return ;
	}
	if( pl_w->routine_1 == PL_NORM && pl_w->act_st == N_SUPER
	 && pl_w->pl_sp_type != pl03_sp_mirror && pl_w->pl_sp_type != pl03_sp_snapback ){
		mirror_off( pl_w, PL03_MIRROR_END_HYPER ) ;
		return ;
	}
	if( !mirror_master_ok( pl_w ) ) return ;	/* tagged out: no drain, no double */
#ifdef HOST_PORT
	if( MIRROR_NO_AUTO ) Sys->auto_gauge = 0 ;
#endif
	mw->drain_acc += PL03_MIRROR_LEVEL_POINTS ;
	while( mw->drain_acc >= PL03_MIRROR_DRAIN_FRAMES ){
		mw->drain_acc -= PL03_MIRROR_DRAIN_FRAMES ;
		mirror_gauge_take( pl_w, 1 ) ;
	}
	if( !mirror_gauge_points( pl_w ) ){
		mirror_off( pl_w, PL03_MIRROR_END_GAUGE ) ;
		return ;
	}
	if( !mw->copy_w && mirror_copy_set( pl_w ) ) mirror_log( pl_w, "copy_in" ) ;
}

/****************************************************************/
/*			22PP: starts the install with a level, or ends it	*/
/*			at no cost											*/
/****************************************************************/
int pl03_mirror_ck( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	if( !com_nml_ck( pl_w, com_mirror, &mw->com_w ) ) return 0 ;
	if( mw->on ){
		mirror_off( pl_w, PL03_MIRROR_END_HAND ) ;
		pl_w->pl_now_lvbt &= ~KEY_PUNCH ;	/* she stays as she is: the press must not also start a normal */
		pl_w->pl_sw_now &= ~KEY_PUNCH ;
		return 1 ;
	}
	if( pl_w->team_type > 2 ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_sp_type = pl03_sp_mirror ;
	act_st_set( pl_w, N_SUPER ) ;
	return 1 ;
}

/****************************************************************/
/*			The hyper combo: the flash and the level, then the	*/
/*			end of her intro (Char_Appear 2), its colours		*/
/*			stepping as the animation says (appear_end)			*/
/****************************************************************/
static const Sint32 mirror_appear_color[6] = { 0x42, 0x4b, 0x54, 0x5d, 0x66, 0x6f } ;	/* her intro's colours (s_pl03.c appear_color) */

void pl03_sp_mirror_move( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;
	VEC3 ofs ;

	switch( pl_w->routine_2 ){
	case 0:
		pl_w->routine_2 ++ ;
		pl_w->spd.x = pl_w->spd.y = 0.0f ;
		pl_w->acc.x = pl_w->acc.y = 0.0f ;
		pl_w->sjump_flag = 0 ;
		pl_w->pl_stance = STANCE_STAND ;
		pl_w->pos.y = pl_w->ground_y ;
		pl_dir_set( pl_w ) ;
		pl_color_set( pl_w, PC_DEFAULT ) ;
		pl_char_set( pl_w, Char_Appear, 2 ) ;
		ofs.x = -DOT_X( 8.0f ) ;
		ofs.y = DOT_Y( 52.0f ) ;
		ofs.z = 0.0f ;
		pl_hyper_start( pl_w, &ofs, 1 ) ;
		mirror_on( pl_w ) ;
		mw->col_on = 1 ;
		break ;
	default:
		if( pl_char_move( pl_w ) < 0 ){
			mw->col_on = 0 ;
			pl_color_set( pl_w, PC_DEFAULT ) ;
			pl_stand_ret( pl_w ) ;
			break ;
		}
		if( pl_w->cg_prm ){
			if( pl_w->cg_prm == 96 ) pl_color_set( pl_w, PC_DEFAULT ) ;
			else ef_color_set( pl_w, 0, mirror_appear_color[pl_w->pl_color % 6] + pl_w->cg_prm, 1 ) ;
			pl_w->cg_prm = 0 ;
		}
		break ;
	}
}

/*==============================================================*/
/*			Where the double stands: the true mirror of her		*/
/*			about the opponent, as far beyond him as she is		*/
/*			before him. Nothing holds it: it may be off the		*/
/*			screen and beyond the stage's wall (it is not a		*/
/*			player work, so the camera, the walls and the push	*/
/*			code never see it)									*/
/*==============================================================*/
static Float mirror_copy_x( PLAYER_WORK *pl_w )
{
	return pl_w->target_w->pos.x * 2.0f - pl_w->pos.x ;
}

/*==============================================================*/
/*			The double takes her frame as it is: her sprite,	*/
/*			palette, boxes and attack, turned the other way		*/
/*==============================================================*/
static void mirror_copy_follow( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;

	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_dir = pl_w->disp_dir ^ 1 ;
	ew->frame_box = pl_w->frame_box ;
	ew->rot[0] = pl_w->rot[0] ;
	ew->rot[1] = pl_w->rot[1] ;
	ew->rot[2] = pl_w->rot[2] ;
	ew->rot_ofs_x = pl_w->rot_ofs_x ;
	ew->rot_ofs_y = pl_w->rot_ofs_y ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->sub_prio = pl_w->sub_prio ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->pl_color = pl_w->pl_color ;
	ew->fade = pl_w->fade ;
	ew->obj_flag = pl_w->obj_flag ;
	ew->pos.x = mirror_copy_x( pl_w ) ;
	ew->pos.y = pl_w->pos.y ;
	ew->pos.z = pl_w->pos.z ;
	/* her attack: each new one (HIT_RESET clears her unk_1c4, which nothing else reads) lets the
	   double strike once more */
	if( !pl_w->unk_1c4 ){
		ew->hit_flag = 0 ;
		pl_w->unk_1c4 = 1 ;
	}
	ew->atck_no = pl_w->atck_no ;
	ew->atck_attr = pl_w->atck_attr ;
	ew->atck_level = pl_w->atck_level ;
	ew->nml_level = pl_w->nml_level ;
	ew->nml_chained = pl_w->nml_chained ;	/* so the double's chained 5HP adds no hit stun either (HIT_DATA.stun_add) */
	/* not in the hyper state: her snapback (the one level move that leaves the install on) must
	   throw the opponent out her way, not back through her */
	ew->atck_flag = pl_w->atck_flag && pl_w->act_st != N_SUPER ? HIT_ON | HIT_OWN_DIR : 0 ;
	ew->dm_flag = 0 ;
	if( MIRROR_ONLY_DOUBLE ) pl_w->atck_flag = 0 ;	/* a test: hers never strikes, the double's does */
#ifdef HOST_PORT
	if( MIRROR_LOW_VITAL && pl_w->target_w && !pl_w->target_w->ko_flag ){	/* a test: 3 points of vital, and the training knocks out */
		Sys->no_ko_flag = 0 ;
		if( pl_w->target_w->vital_new > 3 ) pl_w->target_w->vital_new = 3 ;
	}
#endif
}

/*==============================================================*/
/*			Her shots: each new Soul Fist or Soul Drain of hers	*/
/*			(shl03_00) gets a double fired from the double, at	*/
/*			the other angle. It is a shl03_00 work of her own,	*/
/*			made as hers was this frame and then mirrored		*/
/*			about the two doubles, so its hits, gauge and drain	*/
/*			are hers. twin 0 only marks the shots already out	*/
/*==============================================================*/
#define	MIRROR_SHOT_EF_NO	0x300	/* shl03_00's ef_no */

/* the double's shot by hers: level <-> up for the Soul Fist (0 <-> 2), the air ones (1 diagonal <-> 3 level), the
   Soul Drain (4 level <-> 5 at 45 degrees) and the air Soul Drain (6 diagonal <-> 7 level); the strength stays hers */
static const Uint8 mirror_shot_type[] = { 2, 3, 0, 1, 5, 4, 7, 6 } ;

static void mirror_shot_set( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PLAYER_WORK *sw )
{
	PLAYER_WORK *tw ;
	Float d ;

	if( !( tw = work_get( 0, CHAIN_SHL, LIST_END ) ) ) return ;
	tw->jmp_addr = sw->jmp_addr ;
	tw->master_w = pl_w ;
	tw->pl_type = pl_w->pl_type ;
	tw->type = sw->type < sizeof( mirror_shot_type ) ? mirror_shot_type[sw->type] : sw->type ;
	tw->sub_type = sw->sub_type ;
	tw->ef_no = sw->ef_no ;
	tw->mirror_mark = 2 ;	/* 2: a twin (shl03_00 keeps it while it flies in from off the screen) */
	tw->jmp_addr( tw ) ;	/* its start, now, from her as she fired hers */
	d = tw->pos.x - pl_w->pos.x ;
	tw->pos.x = ew->pos.x - d ;
	tw->pos.y += ew->pos.y - pl_w->pos.y ;
	tw->spd.x = -tw->spd.x ;
	tw->acc.x = -tw->acc.x ;
	tw->disp_dir ^= 1 ;
	if( tw->atck_flag ) tw->atck_flag |= HIT_OWN_DIR ;
#ifdef HOST_PORT
	if( MIRROR_TRACE ) host_log( "MIRROR_EV f=%u pl=%d ev=shot type=%d->%d lv=%d her_shot=(%.1f,%.1f spd %.2f,%.2f) copy_shot=(%.1f,%.1f spd %.2f,%.2f)",
		host_frame(), pl_w->pl_no, sw->type, tw->type, tw->atck_level, sw->pos.x, sw->pos.y, sw->spd.x, sw->spd.y,
		tw->pos.x, tw->pos.y, tw->spd.x, tw->spd.y ) ;
#endif
}

static void mirror_shots( PLAYER_WORK *ew, PLAYER_WORK *pl_w, int twin )
{
	PLAYER_WORK *sw ;

	for( sw = Work_chain_top[CHAIN_SHL] ; sw ; sw = sw->work_next ){
		if( sw->ef_no != MIRROR_SHOT_EF_NO || sw->master_w != pl_w ) continue ;
		if( MIRROR_ONLY_DOUBLE && sw->mirror_mark == 1 ) sw->atck_flag = 0 ;	/* a test: her own shots never strike either */
		if( sw->mirror_mark ) continue ;
		sw->mirror_mark = 1 ;
		if( twin && sw->routine_0 == 1 && !sw->routine_1 ) mirror_shot_set( ew, pl_w, sw ) ;
	}
}

/*--------------------------------------------------------------*/
/* MVC2_MIRROR_TRACE: a MIRROR_HIT line for each hit of the double's body (pl_damage_mirror): how 1 damage only, 2 guarded (the chip),
   0 the ordinary way (a knock-out), and the opponent's vital before and after and where he stands */
void pl03_mirror_hit_log( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, int how, int vit_old )
{
#ifdef HOST_PORT
	if( !MIRROR_TRACE ) return ;
	host_log( "MIRROR_HIT f=%u how=%d atck=%d vit=%d->%d r1=%d dm=%d st=%d x=%.1f y=%.1f copy=(%.1f) combo=%d dmhit=%d",
		host_frame(), how, at_w->atck_no, vit_old, dm_w->vital_new, dm_w->routine_1, dm_w->dm_no, dm_w->pl_stance,
		dm_w->pos.x, dm_w->pos.y, at_w->pos.x, pl_work[at_w->work_no].combo_cnt, dm_w->dm_hit_cnt ) ;
#endif
}

/*--------------------------------------------------------------*/
/* MVC2_MIRROR_TRACE: a line a frame for each twin shot still out: where it is, the step it is in (r0 1 flying, 2 and up gone,
   r1 1 once it has touched something) and what it touched */
static void mirror_twin_trace( PLAYER_WORK *pl_w )
{
#ifdef HOST_PORT
	PLAYER_WORK *sw ;

	if( !MIRROR_TRACE ) return ;
	for( sw = Work_chain_top[CHAIN_SHL] ; sw ; sw = sw->work_next ){
		if( sw->ef_no != MIRROR_SHOT_EF_NO || sw->master_w != pl_w || sw->mirror_mark != 2 ) continue ;
		host_log( "MIRROR_TW f=%u type=%d pos=(%.1f,%.1f) spd=(%.2f,%.2f) r0=%d r1=%d hit=%02x box=%d eye=%.1f in=%d",
			host_frame(), sw->type, sw->pos.x, sw->pos.y, sw->spd.x, sw->spd.y, sw->routine_0, sw->routine_1,
			sw->hit_flag & 0xff, sw->hit_box_no, scr_work.eye[0].x, scr_in_x_ck( sw ) ) ;
	}
#endif
}

/****************************************************************/
/*			Her Soul Fist commands, as they pass: while the		*/
/*			install is on each takes PL03_MIRROR_SHOT_POINTS,	*/
/*			and without them she cannot throw one (0)			*/
/****************************************************************/
int pl03_mirror_shot_pay( PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	if( !mw->on ) return 1 ;
	if( mirror_gauge_points( pl_w ) < PL03_MIRROR_SHOT_POINTS ){
		mirror_log( pl_w, "shot_ng" ) ;
		return 0 ;
	}
	mirror_gauge_take( pl_w, PL03_MIRROR_SHOT_POINTS ) ;
	mirror_log( pl_w, "shot_pay" ) ;
	return 1 ;
}

/****************************************************************/
/*			Training's character state: on at no cost and		*/
/*			without her start pose (Lilith still flies out),	*/
/*			off as 22PP again; the drain runs as usual			*/
/****************************************************************/
int pl03_mirror_train_set( PLAYER_WORK *pl_w, int on )
{
	if( pl_w->pl_type != PL_MORRIGAN ) return -1 ;
	if( on && !PL03_MIRROR( pl_w )->on ){
		mirror_on( pl_w ) ;
		mirror_log( pl_w, "train_on" ) ;
	} else if( !on && PL03_MIRROR( pl_w )->on ){
		mirror_off( pl_w, PL03_MIRROR_END_HAND ) ;
		mirror_log( pl_w, "train_off" ) ;
	}
	return 1 ;
}

int pl03_mirror_train_get( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_type != PL_MORRIGAN ) return -1 ;
	return PL03_MIRROR( pl_w )->on ;
}

/*==============================================================*/
static void mirror_copy_trace( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
#ifdef HOST_PORT
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;
	PLAYER_WORK *em = pl_w->target_w ;

	if( !MIRROR_TRACE ) return ;
	host_log( "MIRROR f=%u pl=%d her=(%.1f,%.1f) dir=%d r1=%d act=%d grp=%d no=%d spr=%d atck=%02x box=%d copy=(%.1f,%.1f) dir=%d disp=%d hit=%02x combo=%d opp=(%.1f) vit=%d gauge=%d acc=%d eye=%.1f walls=(%.1f,%.1f) in=%d",
		host_frame(), pl_w->pl_no, pl_w->pos.x, pl_w->pos.y, pl_w->disp_dir, pl_w->routine_1, pl_w->act_st,
		pl_w->char_no.b.grp, pl_w->char_no.b.no, ( int )pl_w->spr_no, pl_w->atck_no,
		pl_w->frame_box ? pl_w->frame_box->atck_box : -1,
		ew->pos.x, ew->pos.y, ew->disp_dir, ew->disp_flag, ew->hit_flag & 0xff, pl_w->combo_cnt,
		em ? em->pos.x : 0.0f, em ? em->vital_new : -1, mirror_gauge_points( pl_w ), ( int )mw->drain_acc,
		scr_work.eye[0].x, scr_work.stage_left, scr_work.stage_right, scr_in_x_ck( ew ) ) ;
#endif
}

/*==============================================================*/
/*			A test (MVC2_MIRROR_HIT_HER, _HIT_EARLY): the		*/
/*			opponent's standing LP strikes her, as pl_hit_ck	*/
/*			would, that many frames into the double's following	*/
/*==============================================================*/
static void mirror_hit_her_test( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->target_w ;

	if( !( MIRROR_HIT_HER && ew->timer1 == 150 ) && !( MIRROR_HIT_EARLY && ew->timer1 == 48 ) ) return ;
	if( !em || pl_w->routine_1 != PL_NORM ) return ;
	em->atck_no = ATCK_STAND_LP ;
	pl_w->dm_hit_w = em ;
	pl_w->hit_box_no = 1 ;
	pl_w->dm_box_no = 0 ;
	pl_w->dm_atck_no = em->atck_no ;
	pl_w->dm_at_w = em ;
	pl_w->dm_at_dir = em->pl_dir ;
	pl_w->dm_pl_dir = pl_w->pl_dir ;
	pl_damage( pl_w, em ) ;
	if( MIRROR_HIT_EARLY && ew->timer1 == 48 ){	/* and her gauge runs out while she reels */
		*pl_w->gauge_level = 0 ;
		*pl_w->gauge = 1 ;
	}
	mirror_log( pl_w, "hit_her" ) ;
}

/*==============================================================*/
/*			The double's own moves: Lilith of her intro			*/
/*			(Char_Appear 5, going into her), on the double's	*/
/*			side: she comes out of Morrigan and flies to her	*/
/*			place, and flies back into her when it ends. The	*/
/*			same flight both ways, in the same frames			*/
/*==============================================================*/
#define	MIRROR_FLY_FRAMES	28	/* her flight, in frames: Char_Appear 5 up to its loop */

enum { MIRROR_MADE, MIRROR_OUT, MIRROR_FOLLOW, MIRROR_LEAVE, MIRROR_GONE, MIRROR_FREE } ;

/* one frame of the flight: the pose plays and she closes the gap to the target by a share of what is left (the
   whole of it on the last frame), so the target may move on meanwhile; timer0 counts the frames left */
static int mirror_copy_fly( PLAYER_WORK *ew, Float tx, Float ty )
{
	Sint16 t ;

	pl_char_move( ew ) ;
	t = ew->timer0 ;
	if( t < 1 ) t = 1 ;
	ew->pos.x += ( tx - ew->pos.x ) / t ;
	ew->pos.y += ( ty - ew->pos.y ) / t ;
	return -- ew->timer0 <= 0 ;
}

static void mirror_copy_pose( PLAYER_WORK *ew, Uint8 no )
{
	ew->rot[0] = ew->rot[1] = ew->rot[2] = 0 ;
	ew->rot_ofs_x = ew->rot_ofs_y = 0 ;
	ew->atck_flag = 0 ;
	ew->dm_flag = 0 ;
	pl_char_set( ew, Char_Appear, no ) ;
}

/*--------------------------------------------------------------*/
static void mirror_copy_hide( PLAYER_WORK *ew )
{
	ew->routine_0 = MIRROR_GONE ;
	ew->disp_flag = 0 ;
	ew->atck_flag = 0 ;
	ew->be_flag = 0 ;
}

/*==============================================================*/
/*			Whether the double stays: it goes when another		*/
/*			has taken its place, flies back into her when the	*/
/*			install ends (but is gone at once at the round's	*/
/*			end or her knock-out), and is gone while she is not the point		*/
/*			character (it flies out again when she is back)	*/
/*==============================================================*/
static int mirror_copy_stay( PLAYER_WORK *ew, PLAYER_WORK *pl_w )
{
	PL03_MIRROR_W *mw = PL03_MIRROR( pl_w ) ;

	if( mw->copy_w != ew ){
		mirror_copy_hide( ew ) ;
		return 0 ;
	}
	if( !mw->on || !mirror_master_ok( pl_w ) ){
		mw->copy_w = 0 ;
		if( mw->on ) mirror_log( pl_w, "copy_out" ) ;
		if( mw->on || mw->end_why == PL03_MIRROR_END_ROUND || mw->end_why == PL03_MIRROR_END_KO || !mirror_master_ok( pl_w ) ){
			mirror_copy_hide( ew ) ;
			return 0 ;
		}
		ew->routine_0 = MIRROR_LEAVE ;
		ew->timer0 = MIRROR_FLY_FRAMES ;
		ew->disp_dir = pl_w->pos.x > ew->pos.x ;	/* turned to her */
		mirror_copy_pose( ew, 5 ) ;
		return 0 ;
	}
	return 1 ;
}

/*==============================================================*/
/*			The double, each frame (stops included)				*/
/*==============================================================*/
static void mirror_copy_main( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w = ew->master_w ;

	switch( ew->routine_0 ){
	case MIRROR_MADE:	/* her sprites and colours, on Morrigan, where the end's flight finishes */
		ew->routine_0 = MIRROR_OUT ;
		ew->be_flag = 1 ;
		mirror_copy_follow( ew, pl_w ) ;
		ew->disp_flag = 1 ;
		ew->pos.x = pl_w->pos.x ;
		ew->pos.y = pl_w->pos.y ;
		ew->timer0 = MIRROR_FLY_FRAMES ;
		ew->disp_dir = mirror_copy_x( pl_w ) > pl_w->pos.x ;	/* turned the way she goes */
		mirror_copy_pose( ew, 5 ) ;
		mirror_shots( ew, pl_w, 0 ) ;
		pl_shadow_set( ew ) ;
		break ;
	case MIRROR_OUT:	/* out of her and across to her place beyond the opponent (the end's flight the other way) */
		if( !mirror_copy_stay( ew, pl_w ) ) break ;
		if( mirror_copy_fly( ew, mirror_copy_x( pl_w ), pl_w->pos.y ) ){
			ew->routine_0 = MIRROR_FOLLOW ;
			ew->timer1 = 0 ;
		}
		mirror_copy_trace( ew, pl_w ) ;
		break ;
	case MIRROR_FOLLOW:	/* her frame, mirrored; her new shots get theirs */
		if( !mirror_copy_stay( ew, pl_w ) ) break ;
		mirror_copy_follow( ew, pl_w ) ;
		mirror_shots( ew, pl_w, 1 ) ;
		mirror_twin_trace( pl_w ) ;
		hit_work_set( ew ) ;
		mirror_copy_trace( ew, pl_w ) ;
		if( ew->timer1 < 0x7fff ) ew->timer1 ++ ;
		mirror_hit_her_test( ew, pl_w ) ;
		break ;
	case MIRROR_LEAVE:	/* back into her, wherever she is and whatever she does */
		if( mirror_copy_fly( ew, pl_w->pos.x, pl_w->pos.y ) ) mirror_copy_hide( ew ) ;
		mirror_copy_trace( ew, pl_w ) ;
		break ;
	case MIRROR_GONE:	/* a frame for its shadow to go */
		ew->routine_0 = MIRROR_FREE ;
		break ;
	default:
		Push_work( ew ) ;
		break ;
	}
}

/****************************************************************/
/*			pl03_tlocal_init keeps the install's state through	*/
/*			a tag-in: save before it clears tlocal, restore		*/
/*			after												*/
/****************************************************************/
void pl03_mirror_tlocal_keep( PLAYER_WORK *pl_w, PL03_MIRROR_W *save, int restore )
{
	if( restore ) *PL03_MIRROR( pl_w ) = *save ;
	else *save = *PL03_MIRROR( pl_w ) ;
}

/****************************************************************/
/*			The double's body against the opponent's: it stands	*/
/*			at the mirror of hers, so it touches him exactly	*/
/*			when she does and pushes him back as hard as she	*/
/*			pushes. Instead of a push box on the double (which	*/
/*			would have to resolve against the walls and the	*/
/*			camera), the push between the two point characters	*/
/*			(pl_push) leaves the opponent the part of its		*/
/*			displacement that his own movement caused, and		*/
/*			gives her the part that hers did					*/
/****************************************************************/
static int mirror_following( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;

	if( pl_w->pl_type != PL_MORRIGAN || !PL03_MIRROR( pl_w )->on || !mirror_master_ok( pl_w ) ) return 0 ;
	return ( ew = mirror_copy_get( pl_w ) ) && ew->routine_0 == MIRROR_FOLLOW ;
}

/*--------------------------------------------------------------*/
/* a and b overlap: when one is a Morrigan whose double follows and the other is her opponent, the Morrigan (0 when
   neither is, or when her body did not close in on him this frame: the push is as it is) and in *keep the share of
   the displacement the push gives him that he keeps (the others pass to her). The shares are those of how far each
   moved toward the other since the last check */
PLAYER_WORK *pl03_mirror_push_hold( PLAYER_WORK *a, PLAYER_WORK *b, Float *keep )
{
	PLAYER_WORK *m, *o ;
	PL03_MIRROR_W *mw ;
	Float s, cm, co ;

	if( MIRROR_NO_PUSH ) return 0 ;
	if( mirror_following( a ) && a->target_w == b ){ m = a ; o = b ; }
	else if( mirror_following( b ) && b->target_w == a ){ m = b ; o = a ; }
	else return 0 ;
	mw = PL03_MIRROR( m ) ;
	if( mw->push_no != o->work_no + 1 ) return 0 ;	/* no earlier place to measure from */
	s = o->pos.x > m->pos.x ? 1.0f : -1.0f ;
	cm = ( m->pos.x - mw->push_x[0] ) * s ;	/* how far she moved toward him */
	co = ( mw->push_x[1] - o->pos.x ) * s ;	/* how far he moved toward her */
	if( cm <= 0.001f ) return 0 ;
	if( co < 0.0f ) co = 0.0f ;
	*keep = co / ( cm + co ) ;
#ifdef HOST_PORT
	if( MIRROR_TRACE ) host_log( "MIRROR_PUSH f=%u pl=%d cm=%.2f co=%.2f keep=%.2f", host_frame(), m->pl_no, cm, co, *keep ) ;
#endif
	return m ;
}

/*--------------------------------------------------------------*/
/* after the pushes: notes where she and her opponent stand, for the next frame's shares */
void pl03_mirror_push_end( void )
{
	PLAYER_WORK *m ;
	PL03_MIRROR_W *mw ;
	int i ;

	for( i = 0 ; i < 6 ; i ++ ){
		m = &pl_work[i] ;
		if( m->pl_type != PL_MORRIGAN ) continue ;
		mw = PL03_MIRROR( m ) ;
		if( mirror_following( m ) ){
			if( !mw->push_no ) mirror_log( m, "push_on" ) ;	/* the double follows: from here her body is held */
			mw->push_no = m->target_w->work_no + 1 ;
			mw->push_x[0] = m->pos.x ;
			mw->push_x[1] = m->target_w->pos.x ;
		} else mw->push_no = 0 ;
	}
}
