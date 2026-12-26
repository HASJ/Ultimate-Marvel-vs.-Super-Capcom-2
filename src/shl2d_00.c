/* Shuma-Gorath's effect 00 (character 2d's shot 00): the six eyes that circle him while he gathers
   his Mystic Stare. They keep to a ring of twelve places, then fly at the opponent and stick to him. */
#include "player.h"
#include "pl_char.h"
#include "pl2d_def.h"

/* the twelve places of the ring: x and y */
static Sint16 shl2d_00_ofs[12 * 2] = {
	0, 36, -18, 32, -32, 18, -40, 0, -32, -18, -18, -32,
	0, -36, 18, -32, 32, -18, 40, 0, 32, 18, 18, 32,
} ;

/* the eyes' flying speed by the player's strength (2: LP+HP): 16.16 */
static Sint32 shl2d_00_spd[3] = { -311296, -442368, -442368 } ;

/* where each eye sticks to the opponent, by his stance: x, y, in front and the animation */
static Sint16 shl2d_00_stick_0[6][4] = {
	{ 11, 36, 0, 20 }, { 21, 58, 0, 32 }, { 18, 52, 1, 16 },
	{ -8, 64, 0, 27 }, { -16, 53, 1, 14 }, { -16, 40, 0, 7 },
} ;
static Sint16 shl2d_00_stick_1[6][4] = {
	{ 11, 12, 0, 20 }, { 21, 34, 0, 32 }, { 18, 28, 1, 16 },
	{ -8, 40, 0, 27 }, { -24, 29, 1, 14 }, { -16, 16, 0, 7 },
} ;
static Sint16 shl2d_00_stick_2[6][4] = {
	{ 16, 56, 0, 20 }, { 16, 86, 0, 32 }, { 16, 64, 1, 16 },
	{ -12, 80, 0, 27 }, { -20, 64, 1, 14 }, { -10, 58, 0, 28 },
} ;
static Sint16 shl2d_00_stick_3[6][4] = {
	{ -48, 16, 0, 3 }, { -32, 16, 1, 28 }, { -16, 14, 0, 5 },
	{ 0, 18, 1, 19 }, { -16, 16, 0, 13 }, { -32, 20, 1, 15 },
} ;
static Sint16 ( *shl2d_00_stick_tbl[4] )[4] = {
	shl2d_00_stick_0, shl2d_00_stick_1, shl2d_00_stick_2, shl2d_00_stick_3,
} ;

/* a stuck eye's obj_flag, once Mystic Ray has hit the fighter it is on (pl2d_eyes_ray_hit): the frames until it goes
   off, started again by each hit of the beam. The beam hits every 4 frames (Hyper Mystic Ray's every 2), so they run
   out only when it has left him, about 6 frames before. EYE_RAY_WAIT: hit in the first of the hyper's two sweeps,
   it waits for the second */
#define EYE_RAY_GAP		8
#define EYE_RAY_WAIT	-1

static void shl2d_00_main( PLAYER_WORK *ew );

/****************************************************************/
int shl2d_00_set( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;
	Sint32 no = 1 ;
	int type ;

	if( work_rest_cnt <= 6 ) return 0 ;
	for( ew = Work_chain_top[CHAIN_SHL] ; ew ; ew = ew->work_next ){
		if( ew->ef_no != 0x2d00 ) continue ;
		if( ew->work1 >= no ) no = ew->work1 + 1 ;
		if( ew->master_w == pl_w ) ew->work2 = 1 ;	/* his earlier eyes still stuck to somebody: the flags in his tlocal are the new ones' now */
	}
	for( type = 0 ; type < 6 ; type ++ ){
		if( ( ew = work_get( 0, CHAIN_SHL, LIST_END ) ) != 0 ){
			ew->ef_no = 0x2d00 ;
			ew->type = type ;
			ew->jmp_addr = shl2d_00_main ;
			ew->master_w = pl_w ;
			ew->work1 = no ;
		}
	}
	return type ;
}

static void shl2d_00_init( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );

/*==============================================================*/
static void shl2d_00_main( PLAYER_WORK *ew )
{
	PLAYER_WORK *pl_w ;
	static void ( *shl2d_00_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw ) = {
		shl2d_00_init, shl2d_00_move, shl2d_00_free,
	} ;

	PL2D_LOCAL_W *lw ;
	pl_w = ew->master_w ;
	lw = PL2D_LW( pl_w ) ;
	shl2d_00_jmp[ew->routine_0]( ew, pl_w, lw ) ;
}

static void shl2d_00_acc_set( PLAYER_WORK *ew );
static void shl2d_00_stick( PLAYER_WORK *ew );
static void shl2d_00_body_set( PLAYER_WORK *ew );
static void shl2d_00_old_off( PLAYER_WORK *ew );
static void shl2d_00_set_off( PLAYER_WORK *ew );
static int shl2d_00_new_ck( PLAYER_WORK *ew );
static int shl2d_00_em_in( PLAYER_WORK *em_w );
static int shl2d_00_em_held( PLAYER_WORK *em_w );

/*==============================================================*/
static void shl2d_00_init( register PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	Sint16 *ofs ;
	Float ofs_x ;
	Float ofs_y ;

	CHAR_PART_COPY( ew, pl_w ) ;
	ew->disp_flag = 1 ;
	ew->pl_no = pl_w->pl_no ;
	ew->pl_type = pl_w->pl_type ;
	ew->scale.x = pl_w->scale.x ;
	ew->scale.y = pl_w->scale.y ;
	ew->atck_level = pl_w->atck_level ;
	ew->work_no = pl_w->work_no ;
	ew->col_cnt = pl_w->col_cnt ;
	ew->scale = pl_w->scale ;
	ew->prio = pl_w->prio ;
	ew->routine_0 ++ ;
	ew->prio = 0 ;
	if( pl_w->routine_1 || pl_w->act_st != N_SPECIAL || pl_w->pl_sp_type != 0 || pl_w->hit_box_no ) lw->orb_flag = -1 ;
	ew->atck_flag = HIT_ON | HIT_SHOT ;
	ew->dm_flag = HIT_ON | HIT_SHOT ;
	ew->atck_no = pl2d_at_stare ;
	HIT_RESET( ew ) ;
	ew->timer1 = ew->type * 2 ;
	ofs = &shl2d_00_ofs[ew->timer1 << 1] ;
	ofs_x = -90.0f ;
	ofs_y = DOT_Y( 69.0f ) ;
	ew->timer0 = 1 ;
	if( ew->disp_dir ){
		ofs_x = 90.0f ;
		ew->timer0 = -1 ;
	}
	ew->pos.x = pl_w->pos.x + ofs_x + *ofs ++ * 1.6666666f ;
	ew->pos.y = pl_w->pos.y + ofs_y + *ofs * DOT_Y( 1.0f ) ;
	hit_work_set( ew ) ;
	pl_char_set( ew, Char_Effect, 3 ) ;
}

static void shl2d_00_appear( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_fly( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_keep( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_atck( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );
static void shl2d_00_stop( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw );

/*--------------------------------------------------------------*/
static void shl2d_00_move( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	static void ( *shl2d_00_jmp[] )( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw ) = {
		shl2d_00_appear, shl2d_00_fly, shl2d_00_keep, shl2d_00_atck, shl2d_00_stop,
	} ;

	shl2d_00_jmp[ew->routine_1]( ew, pl_w, lw ) ;
}

/*==============================================================*/
/*			The eyes come out of the flash and start to			*/
/*			circle												*/
/*==============================================================*/
static void shl2d_00_appear( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( pl_char_move( ew ) < 0 ){
		ew->routine_1 ++ ;
		ew->obj_flag = ew->atck_level ? 30 : 27 ;
		ew->size_top = 16 ;
		ew->size_bottom = 16 ;
		ew->size_front = 16 ;
		ew->size_back = 16 ;
		lw->orb_fire_flag |= 1 << ew->type ;
		lw->orb_cnt -- ;
		ew->spd.x = shl2d_00_spd[ew->atck_level] * 1.6666666f / 65536.0f ;
		if( ew->disp_dir ) ew->spd.x = -ew->spd.x ;
		shl2d_00_acc_set( ew ) ;
	}
	if( pl_w->routine_1 != PL_NORM || !pl_w->vital_new || lw->orb_flag == -1 || vs_sys_work.vs_st == VS_END_WAIT ){
		ew->routine_1 = 4 ;
		lw->orb_flag = -1 ;
		lw->orb_fire_flag |= 1 << ew->type ;
		pl_char_set2( ew, Char_Effect, 5, ew->cg_type ) ;
	}
}

/*==============================================================*/
/*			The eyes circle and fly; a hit, a hit on Shuma or	*/
/*			the time makes them stop. LP+HP's have no time:		*/
/*			they fly on to the edge of the screen				*/
/*==============================================================*/
static void shl2d_00_fly( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em_w ;

	if( lw->orb_cnt == 0 ){
		ew->pos.x += ew->spd.x + ew->acc.x ;
		ew->pos.y += ew->spd.y + ew->acc.y ;
		if( -- ew->id == 0 ){
			ew->timer1 = ( ew->timer1 + ew->timer0 ) % 12 ;
			if( ew->timer1 < 0 ) ew->timer1 = 11 ;
			shl2d_00_acc_set( ew ) ;
		}
	}
	if( !scr_in_x_ck( ew ) ){
		ew->routine_0 = 2 ;
		ew->disp_flag = 0 ;
		return ;
	}
	shot_clash_absorb( ew ) ;	/* each eye takes its first collision with another projectile on its own */
	if( ew->hit_box_no || ( ew->atck_level < 2 && -- ew->obj_flag == 0 ) || !pl_w->vital_new || pl_w->routine_1 >= PL_CAUGHT
		|| lw->orb_flag == -1 || vs_sys_work.vs_st == VS_END_WAIT ){
		ew->routine_1 = 4 ;
		lw->orb_flag = -1 ;
		pl_char_set2( ew, Char_Effect, 5, ew->cg_type ) ;
		return ;
	}
	if( ew->hit_flag ){
		if( ew->hit_flag & HR_GUARD ){
			ew->routine_0 = 2 ;
			ew->disp_flag = 0 ;
			burst_set( ew, &ew->pos, 1, 0x88 ) ;
		} else {
			em_w = ew->em_w ;
			if( em_w->chain_no != CHAIN_PL ){
				ew->routine_0 = 2 ;
				ew->disp_flag = 0 ;
				burst_set( ew, &ew->pos, 1, 0x88 ) ;
			} else {
				ew->routine_1 ++ ;
				ew->col_flag = 1 ;
				ew->id = ew->col_no ;
				ew->timer0 = 120 ;	/* 2 seconds (was 0x1e0 = 480 frames) */
				ew->timer1 = 8 ;
				ew->obj_flag = 0 ;
				ew->sub_type = 0 ;
				shl2d_00_stick( ew ) ;
				shl2d_00_old_off( ew ) ;
			}
		}
		return ;
	}
	hit_work_set( ew ) ;
}

/*==============================================================*/
/*			Stuck to the opponent: it follows him wherever he	*/
/*			goes, and its fuse runs only while he is the point,	*/
/*			on the screen										*/
/*==============================================================*/
static void shl2d_00_keep( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	PLAYER_WORK *em_w = ew->em_w ;

	shl2d_00_stick( ew ) ;
	if( ew->hit_box_no || !pl_w->vital_new || !em_w->vital_new || pl_w->routine_1 >= PL_CAUGHT || vs_sys_work.vs_st == VS_END_WAIT ){
		ew->routine_1 = 4 ;
		if( !ew->work2 ) lw->orb_flag = -1 ;
		pl_char_set2( ew, Char_Effect, 5, ew->cg_type ) ;
		return ;
	}
	if( em_w->team_no && lw->orb_flag && !ew->work2 ){	/* on a partner it can wait without end: it leaves the set, or he could not use his Stare again */
		ew->work2 = 1 ;
		lw->orb_fire_flag &= ~( 1 << ew->type ) ;
	}
	ew->disp_flag = shl2d_00_em_in( em_w ) ;
	ew->col_flag = 1 ;
	ew->col_no = ew->id ;
	if( ew->obj_flag == EYE_RAY_WAIT ){
		if( pl_w->routine_1 != PL_NORM || pl_w->act_st != N_SUPER || pl_w->pl_sp_type != pl2d_sp_hray || pl_w->routine_2 != 2 ) ew->obj_flag = EYE_RAY_GAP ;
	} else if( ew->obj_flag && -- ew->obj_flag == 0 ) ew->work3 = 2 ;
	if( ew->work3 == 2 ) ew->timer0 = 1 ;
	else if( ew->obj_flag ) return ;	/* its fuse does not run while the beam is on him */
	else if( !ew->disp_flag || em_w->team_no || em_w->act_st == N_CHANGE ){
		ew->work3 = 1 ;
		return ;
	}
	if( -- ew->timer1 == 0 ){
		ew->timer1 = ew->timer0 / 8 * 4 ;
		ew->sub_type = 3 ;
	}
	if( ew->sub_type ){
		ew->col_no = ew->id + 1 ;
		ew->sub_type -- ;
	}
	if( ew->timer0 <= 1 && shl2d_00_em_held( em_w ) ){	/* it waits, and goes off 1 frame after the hold ends */
		ew->work3 = 1 ;
		return ;
	}
	if( ew->timer0 <= 1 && shl2d_00_new_ck( ew ) ) return ;	/* a hit of a new Stare's flying eyes would end its knockdown: it goes off after them */
	if( -- ew->timer0 == 0 ){
		shl2d_00_set_off( ew ) ;
		ew->routine_1 ++ ;
		ew->timer0 = 8 ;
		ew->atck_no = pl2d_at_stare_2 ;
		HIT_RESET( ew ) ;
		ew->atck_attr = ATR_DOWN_LIFT ;	/* it launches a fighter who lies on the floor too */
		shl2d_00_body_set( ew ) ;
		hit_work_set( ew ) ;
	}
}

/*--------------------------------------------------------------*/
static void shl2d_00_atck( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( ew->hit_flag ){
		ew->routine_0 = 2 ;
		ew->disp_flag = 0 ;
		burst_set( ew, &ew->pos, 1, 0x88 ) ;
		return ;
	}
	if( -- ew->timer0 == 0 ){
		ew->routine_1 = 4 ;
		pl_char_set2( ew, Char_Effect, 5, ew->cg_type ) ;
		return ;
	}
	shl2d_00_stick( ew ) ;
	shl2d_00_body_set( ew ) ;
	if( ew->work3 ) hit_work_set( ew ) ;	/* the others of its Stare go off with it (shl2d_00_set_off) and one hit a frame lands, so it tries until it hits */
}

/*--------------------------------------------------------------*/
static void shl2d_00_stop( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( pl_char_move( ew ) < 0 || ew->cg_type ){
		ew->routine_0 = 2 ;
		ew->disp_flag = 0 ;
	}
}

/*--------------------------------------------------------------*/
static void shl2d_00_free( PLAYER_WORK *ew, PLAYER_WORK *pl_w, PL2D_LOCAL_W *lw )
{
	if( !ew->work2 ) lw->orb_fire_flag &= ~( 1 << ew->type ) ;
	Push_work( ew ) ;
}

/*==============================================================*/
/*			Aims the eye at the next place of the ring, four	*/
/*			frames away											*/
/*==============================================================*/
static void shl2d_00_acc_set( PLAYER_WORK *ew )
{
	int i = ew->timer1 ;
	Sint16 *p = &shl2d_00_ofs[i * 2] ;
	Sint16 *q ;
	Float x = *p ++ * 1.6666666f ;
	Float y = *p * DOT_Y( 1.0f ) ;
	Float nx ;
	Float ny ;
	int next ;

	next = ( i + ew->timer0 ) % 12 ;
	if( next < 0 ) next = 11 ;
	q = &shl2d_00_ofs[next * 2] ;
	nx = *q ++ * 1.6666666f ;
	ny = *q * DOT_Y( 1.0f ) ;
	ew->acc.x = ( nx - x ) / 4.0f ;
	ew->acc.y = ( ny - y ) / 4.0f ;
	ew->id = 4 ;
}

/*==============================================================*/
/*			Puts the eye on the opponent, where his stance		*/
/*			says												*/
/*==============================================================*/
static void shl2d_00_stick( PLAYER_WORK *ew )
{
	PLAYER_WORK *em_w = ew->em_w ;
	Uint8 stance = em_w->pl_stance ;
	Sint16 *rec ;
	Float x ;
	Float y ;

	if( SMALL_CK( em_w ) ){
		if( stance == 0 ){
			/* nothing is left of what stood here */
		}
	}
	rec = shl2d_00_stick_tbl[em_w->pl_stance][0] ;
	rec += ew->type * 4 ;
	x = *rec ++ * 1.6666666f ;
	y = *rec ++ * DOT_Y( 1.0f ) ;
	if( ew->disp_dir ) x = -x ;
	ew->pos.x = em_w->pos.x + x ;
	ew->pos.y = em_w->pos.y + y ;
	ew->prio = *rec ++ ? 7 : 0 ;
	pl_char_set2( ew, Char_Effect, 4, *rec ) ;
}

/*==============================================================*/
/*			An eye that goes off beside the body of the one it	*/
/*			is on (Servbot and Roll are smaller than the places	*/
/*			it sticks to) moves to the body's nearest edge, so	*/
/*			its explosion hits									*/
/*==============================================================*/
static void shl2d_00_body_set( PLAYER_WORK *ew )
{
	PLAYER_WORK *em_w = ew->em_w ;
	HIT_BOX *ab = &ew->hit_box_tbl[ew->frame_box->atck_box & BOX_MASK] ;
	HIT_BOX *db ;
	Uint16 no[4] ;
	Float ax, ay, x, y, len ;
	Float dx = 0.0f ;
	Float dy = 0.0f ;
	Float min = -1.0f ;
	int i ;

	no[0] = em_w->frame_box->body_box0 & BOX_MASK ;
	no[1] = em_w->frame_box->body_box1 & BOX_MASK ;
	no[2] = em_w->frame_box->body_box2 & BOX_MASK ;
	no[3] = em_w->frame_box->body_box3 & BOX_MASK ;
	ax = ab->x * ew->scale.x * 1.6666666f ;
	if( ew->disp_dir ) ax = -ax ;
	ax += ew->pos.x ;
	ay = ew->pos.y - ab->y * ew->scale.y * DOT_Y( 1.0f ) ;
	for( i = 0 ; i < 4 ; i ++ ){
		db = &em_w->hit_box_tbl[no[i]] ;
		if( !no[i] || !db->w || !db->h ) continue ;
		if( box_ck( ew, em_w, ew->frame_box->atck_box & BOX_MASK, no[i] ) ) return ;
		x = db->x * em_w->scale.x * 1.6666666f ;
		if( em_w->disp_dir ) x = -x ;
		x += em_w->pos.x - ax ;		/* from the eye's box to the middle of the body's, then to its edge */
		y = em_w->pos.y - db->y * em_w->scale.y * DOT_Y( 1.0f ) - ay ;
		len = db->w * em_w->scale.x * 1.6666666f ;
		x = x > len ? x - len : x < -len ? x + len : 0.0f ;
		len = db->h * em_w->scale.y * DOT_Y( 1.0f ) ;
		y = y > len ? y - len : y < -len ? y + len : 0.0f ;
		len = x * x + y * y ;
		if( min < 0.0f || len < min ){
			min = len ;
			dx = x ;
			dy = y ;
		}
	}
	ew->pos.x += dx ;
	ew->pos.y += dy ;
}

/*==============================================================*/
/*			The eyes earlier Stares left on the fighter this	*/
/*			one has just stuck to go off						*/
/*==============================================================*/
static void shl2d_00_old_off( PLAYER_WORK *ew )
{
	PLAYER_WORK *w ;

	for( w = Work_chain_top[CHAIN_SHL] ; w ; w = w->work_next ){
		if( w->ef_no == 0x2d00 && w->em_w == ew->em_w && w->routine_0 == 1 && w->routine_1 == 2 && w->work1 < ew->work1 ) w->work3 = 2 ;
	}
}

/*==============================================================*/
/*			An eye goes off: so do the others its Stare stuck	*/
/*			to the same fighter, one after another. One burst,	*/
/*			one launch, one knockdown							*/
/*==============================================================*/
static void shl2d_00_set_off( PLAYER_WORK *ew )
{
	PLAYER_WORK *w ;

	ew->work3 = 2 ;
	for( w = Work_chain_top[CHAIN_SHL] ; w ; w = w->work_next ){
		if( w->ef_no == 0x2d00 && w->em_w == ew->em_w && w->routine_0 == 1 && w->routine_1 == 2 && w->work1 == ew->work1 ) w->work3 = 2 ;
	}
}

/*==============================================================*/
/*			Whether eyes of a later Stare of the same side are	*/
/*			still on their way									*/
/*==============================================================*/
static int shl2d_00_new_ck( PLAYER_WORK *ew )
{
	PLAYER_WORK *w ;

	for( w = Work_chain_top[CHAIN_SHL] ; w ; w = w->work_next ){
		if( w->ef_no == 0x2d00 && w->pl_no == ew->pl_no && w->routine_0 == 1 && w->routine_1 < 2 && w->work1 > ew->work1 ) return 1 ;
	}
	return 0 ;
}

/****************************************************************/
/*			A hit of Mystic Ray or Hyper Mystic Ray on em_w		*/
/*			(dm_data_set, src/pl_dmg.c): Shuma's eyes stuck to	*/
/*			him go off once the beam has left him				*/
/****************************************************************/
void pl2d_eyes_ray_hit( PLAYER_WORK *em_w, PLAYER_WORK *ray )
{
	PLAYER_WORK *w ;

	if( PL2D_RAY( ray )->kind == PL2D_RAY_SNIPER ) return ;	/* it leaves them their fuse: their explosion would take its bounce */
	for( w = Work_chain_top[CHAIN_SHL] ; w ; w = w->work_next ){
		if( w->ef_no == 0x2d00 && w->em_w == em_w && w->master_w == ray->master_w && w->routine_0 == 1 && w->routine_1 == 2 )
			w->obj_flag = PL2D_RAY( ray )->kind == PL2D_RAY_HYPER && !ray->master_w->routine_3 ? EYE_RAY_WAIT : EYE_RAY_GAP ;
	}
}

/*==============================================================*/
/*			Whether the fighter the eye is stuck to can be		*/
/*			seen: not a partner who is out, one still hidden on	*/
/*			his way in, or a point a snapback has sent past the	*/
/*			screen's edge										*/
/*==============================================================*/
static int shl2d_00_em_in( PLAYER_WORK *em_w )
{
	if( !em_w->be_flag ) return 0 ;
	if( em_w->disp_flag ) return 1 ;
	return em_w->act_st != N_CHANGE && !( em_w->routine_1 == PL_DAMAGE && em_w->dm_no == 12 ) ;
}

/*==============================================================*/
/*			Whether somebody holds the fighter: a throw that	*/
/*			has not let him go yet (nothing can hit him then,	*/
/*			pl_move_fight), one that has but whose damage comes	*/
/*			with his next move (routine_2 still 0), or an		*/
/*			effect that keeps him where he can be hit			*/
/*			(caught_hold, caught_wait)							*/
/*==============================================================*/
static int shl2d_00_em_held( PLAYER_WORK *em_w )
{
	return em_w->routine_1 == PL_CAUGHT && ( !em_w->dm_flag || !em_w->routine_2 || em_w->catch_type == 6 || em_w->catch_type == 12 ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "shl2d_00.c" End of File	*/
