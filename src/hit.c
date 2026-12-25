/* The hit check: each side's attacks against the other side's works, box against box, the
   throw checks and the push between players. */
#include "player.h"
#include "pl2d_def.h"
#include "pl38_def.h"

extern void clash_mark_set( PLAYER_WORK *pl_w, PLAYER_WORK *em );
extern void pl_damage_mirror( PLAYER_WORK *dm_w, PLAYER_WORK *at_w );	/* pl_dmg.c */

/* a hit of Morrigan's Mirror Image double's body: damage only (pl_damage_mirror) */
#define MIRROR_BODY_HIT( at_w, dm_w )	( ( at_w )->mirror_mark == MIRROR_MARK_BODY && ( ( dm_w )->chain_no != CHAIN_PL || !ABYSS_CK( dm_w ) ) )

/* attacks (atck_flag) against works (dm_flag) by their kinds: 1 where they never meet */
static const Uint8 hit_ng_tbl[4][4] = {
	{ 0, 1, 0, 0 },
	{ 0, 0, 0, 1 },
	{ 0, 0, 0, 1 },
	{ 0, 1, 1, 1 },
} ;

/* how far each of the struck work's four boxes overlaps the attack */
static Float hit_len0, hit_len1, hit_len2, hit_len3;

static void hit_ck_all( void );
static void hit_ck_side( int side );
static void hit_ck_work( PLAYER_WORK *at_w, PLAYER_WORK *dm_w );
static void hit_box_ck_all( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 no );
static void hit_set( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 no );
static void hit_data_set( PLAYER_WORK *at_w, PLAYER_WORK *dm_w );
static void hit_box_ck( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 at_no, Uint16 dm_no, Float *len );
static void hit_work_next( void );
static int catch_stance_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 no );
static int catch_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 no );
static int catch_box_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 at_no, Sint16 dm_no );
static void pl_hit_ck( void );
static void push_ck_all( void );
static void push_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em );

/****************************************************************/
void hit_ck0( void )
{
	push_ck_all() ;
	if( !vs_sys_w->game_stop && !( vs_sys_w->ctrl_flag & CTRL_READY ) ){
		hit_ck_all() ;
		pl_hit_ck() ;
	}
	hit_work_next() ;
}

/*==============================================================*/
static void hit_ck_all( void )
{
	hit_ck_side( 0 ) ;
	hit_ck_side( 1 ) ;
}

/*==============================================================*/
/*			Durability of a shot (shot_clash_absorb_n):			*/
/*			a shot that calls it takes its collisions with		*/
/*			other projectiles, up to a count it names, and		*/
/*			flies on. It keeps in unk_1c4, which HIT_RESET		*/
/*			clears when the shot is made, how many it has		*/
/*			taken (SHOT_CLASH_N) and the last one: the			*/
/*			projectile's slot in the pool and its ef_no			*/
/*			(SHOT_CLASH_KEY). The ones before it are in its		*/
/*			clash_key, one word each. Not in tlocal: a shot is	*/
/*			a work of the pool, WORK_SIZE long, and a player's	*/
/*			fields from act_st on are past its end				*/
/*==============================================================*/
#define SHOT_CLASH_KEY		0x00ffffff
#define SHOT_CLASH_N_ONE	0x01000000	/* the count, in bits 24 to 27 (0x01000000 is one, what a Soul Fist's one taken was) */
#define SHOT_CLASH_N_MASK	0x0f000000
#define SHOT_CLASH_BODY		0x10000000	/* the shot has struck a fighter (hit_set): it ends as it always did */
#define SHOT_CLASH_GROW		0x20000000	/* each projectile taken adds SHOT_CLASH_GROW_PCT percent of the hit's damage (shot_clash_dmg_mul) */
#define SHOT_CLASH_GROW_PCT	50
#define SHOT_CLASH_MAX		7	/* the keys of the ones before the last: clash_key[0 .. 5] */

static int shot_clash_n( Sint32 st )
{
	return ( int )( ( st & SHOT_CLASH_N_MASK ) / SHOT_CLASH_N_ONE ) ;
}

/* the slot and effect of a work of the pool, or -1 for any other work (a player's) */
static Sint32 shot_clash_key( PLAYER_WORK *w )
{
	long ofs = ( long )( ( char * )w - ( char * )Global_work ) ;

	if( ofs < 0 || ofs >= ( long )sizeof( Global_work ) || ofs % ( long )sizeof( Global_work[0] ) ) return -1 ;
	return ( Sint32 )( ofs / ( long )sizeof( Global_work[0] ) ) | ( ( Sint32 )w->ef_no << 8 ) ;
}

/* whether w is a shot that has taken the projectile with this key: any of the ones it took, not only the last */
static int shot_clash_has( const PLAYER_WORK *w, Sint32 key )
{
	int n = shot_clash_n( w->unk_1c4 ), i ;

	if( !n ) return 0 ;
	if( ( w->unk_1c4 & SHOT_CLASH_KEY ) == key ) return 1 ;
	for( i = 0 ; i < n - 1 && i < SHOT_CLASH_MAX - 1 ; i ++ ){
		if( ( w->clash_key[i] & SHOT_CLASH_KEY ) == key ) return 1 ;
	}
	return 0 ;
}

/* whether w is a shot that has already taken its collision with o: the pair is then not tested again, so a
   beam that overlaps it for many frames is one collision, and o is struck or struck back once, as it was when
   the shot ended at the first one */
static int shot_clash_done( PLAYER_WORK *w, PLAYER_WORK *o )
{
	Sint32 key ;

	if( !shot_clash_n( w->unk_1c4 ) || ( key = shot_clash_key( o ) ) < 0 ) return 0 ;
	return shot_clash_has( w, key ) ;
}

/* how many projectiles the shot has taken (0 for any work that has not called shot_clash_absorb_n) */
int shot_clash_count( const PLAYER_WORK *ew )
{
	return shot_clash_n( ew->unk_1c4 ) ;
}

/* the damage rate of a shot's hit on a fighter: 1 plus SHOT_CLASH_GROW_PCT percent for each projectile it took, for a
   shot that asked for it (grow of shot_clash_absorb_n), else 1 */
Float shot_clash_dmg_mul( const PLAYER_WORK *at_w )
{
	if( !( at_w->unk_1c4 & SHOT_CLASH_GROW ) ) return 1.0f ;
	return 1.0f + ( Float )( shot_clash_n( at_w->unk_1c4 ) * SHOT_CLASH_GROW_PCT ) / 100.0f ;
}

/****************************************************************/
/*			Called by a shot's own routine before it reads		*/
/*			hit_flag and hit_box_no. Returns 1 when everything	*/
/*			it touched since its last call was projectiles and	*/
/*			each is one it already took or one it can still		*/
/*			take (fewer than max taken so far): the flags are	*/
/*			cleared (so it can hit again) and the shot goes on.	*/
/*			Returns 0 and leaves the flags as they are for a	*/
/*			fighter, a guard, armour, or a projectile past max	*/
/*			(the shot ends). grow: the hit it then deals to a	*/
/*			fighter rises with the count (shot_clash_dmg_mul)	*/
/****************************************************************/
int shot_clash_absorb_n( PLAYER_WORK *ew, int max, int grow )
{
	PLAYER_WORK *c[2], *a ;
	Sint32 st = ew->unk_1c4, key, add[2] ;
	int n = 0, i, taken, added = 0 ;

	if( max > SHOT_CLASH_MAX ) max = SHOT_CLASH_MAX ;
	if( max < 1 ) return 0 ;
	if( !ew->hit_flag && !ew->hit_box_no ) return 0 ;
	if( st & SHOT_CLASH_BODY ) return 0 ;
	if( ew->hit_flag ){	/* what it struck: a work of kind shot or object (HR_KIND_MASK), not a fighter, a guard or armour */
		if( !( ew->hit_flag & HR_HIT ) || ( ew->hit_flag & ( HR_GUARD | HR_ARMOR ) ) || !( ew->hit_flag & HR_KIND_MASK ) || !ew->em_w ) return 0 ;
		c[n ++] = ew->em_w ;
	}
	if( ew->hit_box_no ){	/* what struck it: only a shot or an object can */
		a = ew->dm_hit_w ;
		if( !a || !( a->atck_flag & HIT_KIND_MASK ) ) return 0 ;
		if( !n || a != c[0] ) c[n ++] = a ;
	}
	taken = shot_clash_n( st ) ;
	for( i = 0 ; i < n ; i ++ ){
		if( ( key = shot_clash_key( c[i] ) ) < 0 ) return 0 ;
		if( shot_clash_has( ew, key ) ) continue ;	/* one it took already: the same collision */
		if( taken + added >= max ) return 0 ;	/* one more than it can take: the shot ends as it always did */
		add[added ++] = key ;
	}
	for( i = 0 ; i < added ; i ++ ){	/* the last one goes to clash_key, the new one takes its place in unk_1c4 */
		if( taken ) ew->clash_key[taken - 1] = st & SHOT_CLASH_KEY ;
		taken ++ ;
		st = ( st & ~( SHOT_CLASH_N_MASK | SHOT_CLASH_KEY ) ) | ( taken * SHOT_CLASH_N_ONE ) | add[i] ;
	}
	if( grow ) st |= SHOT_CLASH_GROW ;
	ew->unk_1c4 = st ;
	ew->hit_flag = 0 ;
	ew->hit_box_no = 0 ;
	return 1 ;
}

/* the shot that takes one projectile and no more (Morrigan's Soul Fist, Shuma-Gorath's eyes) */
int shot_clash_absorb( PLAYER_WORK *ew )
{
	return shot_clash_absorb_n( ew, 1, 0 ) ;
}

/*==============================================================*/
static void hit_ck_side( int side )
{
	PLAYER_WORK *at_w, *dm_w ;
	Sint8 i, j ;
	Uint8 at, dm ;

	for( i = hit_work_cnt[side] - 1 ; i >= 0 ; i -- ){
		at_w = hit_work_w[side][i] ;
		if( at_w->hit_flag || !( at = at_w->atck_flag ) ) continue ;
		at = ( at & HIT_KIND_MASK ) >> 1 ;
		for( j = hit_work_cnt[side ^ 1] - 1 ; j >= 0 ; j -- ){
			dm_w = hit_work_w[side ^ 1][j] ;
			/* a partner's item meets fighters only: an effect with a body box would take it, and no one would get it */
			if( ( at_w->atck_flag & HIT_TOUCH ) && ( at_w->atck_flag & HIT_KIND_MASK ) == HIT_PL_ONLY && dm_w->chain_no != CHAIN_PL ) continue ;
			if( !dm_w->hit_box_no && ( dm = dm_w->dm_flag ) ){
				if( pl38_kick_over_ck( at_w, dm_w ) ) continue ;
				dm = ( dm & HIT_KIND_MASK ) >> 1 ;
				if( !hit_ng_tbl[at][dm] && !shot_clash_done( at_w, dm_w ) && !shot_clash_done( dm_w, at_w ) ) hit_ck_work( at_w, dm_w ) ;
			}
		}
	}
}

/*==============================================================*/
static void hit_ck_work( PLAYER_WORK *at_w, PLAYER_WORK *dm_w )
{
	FRAME_BOX *ab ;
	Uint16 no ;
	Uint16 mask = 0x1fff ;

	hit_len0 = 0.0f ;
	hit_len1 = 0.0f ;
	hit_len2 = 0.0f ;
	hit_len3 = 0.0f ;
	ab = at_w->frame_box ;
	if( ( no = ab->atck_box & mask ) ){
		hit_box_ck_all( at_w, dm_w, no ) ;
		if( dm_w->hit_box_no ){
			hit_set( at_w, dm_w, no ) ;
			return ;
		}
	}
	if( ab->atck_box2 > 0 ){
		hit_box_ck_all( at_w, dm_w, ab->atck_box2 & mask ) ;
		if( dm_w->hit_box_no ) hit_set( at_w, dm_w, ab->atck_box2 & mask ) ;
	}
}

/*==============================================================*/
/*			The attack box against each of the struck work's	*/
/*			four boxes											*/
/*==============================================================*/
static void hit_box_ck_all( register PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 no )
{
	FRAME_BOX *db = dm_w->frame_box ;
	Uint16 d ;
	Float *len ;

	if( ( d = db->body_box0 & BOX_MASK ) ){
		len = &hit_len0 ;
		hit_box_ck( at_w, dm_w, no, d, len ) ;
	}
	if( ( d = db->body_box1 & BOX_MASK ) ){
		len = &hit_len1 ;
		hit_box_ck( at_w, dm_w, no, d, len ) ;
	}
	if( ( d = db->body_box2 & BOX_MASK ) ){
		len = &hit_len2 ;
		hit_box_ck( at_w, dm_w, no, d, len ) ;
	}
	if( ( Sint16 )( d = db->body_box3 & BOX_MASK ) > 0 ){
		len = &hit_len3 ;
		hit_box_ck( at_w, dm_w, no, d, len ) ;
	}
	if( 0 ) dm_w->frame_box = db ;
}

/*==============================================================*/
/*			The struck work's box is the one the attack			*/
/*			overlaps most; the fourth box's upper bits are		*/
/*			read after they are masked off, so its type is		*/
/*			always 4											*/
/*==============================================================*/
static void hit_set( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 no )
{
	FRAME_BOX *db = dm_w->frame_box ;
	Uint8 type ;
	Uint16 box ;
	Float len ;
	int flag ;
	Uint16 kind ;

	at_w->at_box_no = no ;
	dm_w->dm_hit_w = at_w ;
	at_w->em_w = dm_w ;
	pl38_hit_touch( at_w, dm_w ) ;
	flag = dm_w->dm_flag ;
	flag &= HIT_KIND_MASK ;
	flag |= HR_HIT ;
	at_w->hit_flag |= flag ;
	if( !( flag & HIT_KIND_MASK ) && !( at_w->atck_flag & HIT_PL ) ) at_w->unk_1c4 |= SHOT_CLASH_BODY ;	/* a shot that touches a fighter, beside a projectile, must not take it for the projectile alone */
	type = 1 ;
	box = db->body_box0 & BOX_MASK ;
	len = hit_len0 ;
	if( len < hit_len1 ){
		box = db->body_box1 & BOX_MASK ;
		type = 2 ;
		len = hit_len1 ;
	}
	if( len < hit_len2 ){
		box = db->body_box2 & BOX_MASK ;
		type = 3 ;
		len = hit_len2 ;
	}
	if( len < hit_len3 ){
		box = db->body_box3 & BOX_MASK ;
		kind = box ;
		kind &= 0x6000 ;
		kind = kind >> 13 ;
		kind |= 4 ;
		box &= 0x1fff ;
		type = kind ;
	}
	dm_w->hit_box_no = type ;
	dm_w->dm_box_no = box ;
	hit_data_set( at_w, dm_w ) ;
}

/*==============================================================*/
/*			The hit's data, for the attacker and for the		*/
/*			one it hit											*/
/*==============================================================*/
static void hit_data_set( PLAYER_WORK *at_w, PLAYER_WORK *dm_w )
{
	HIT_DATA *hd ;
	PLAYER_WORK *ow ;
	HIT_DATA *dh ;
	Uint8 no ;

	if( !( at_w->atck_flag & HIT_PL ) ){
		hd = at_w->hit_data_tbl ;
		no = at_w->atck_no ;
		no &= 0x7f ;
		hd = hd + no ;
		at_w->hit_data_adrs = hd ;
		if( !MIRROR_BODY_HIT( at_w, dm_w ) ) at_w->hit_stop = hd->hit_stop ;
		if( at_w->atck_flag & HIT_OWNER ){
			ow = &pl_work[at_w->work_no] ;
			ow->hit_flag = at_w->hit_flag ;
			ow->em_w = dm_w ;
		}
	}
	if( !( dm_w->dm_flag & HIT_PL ) && !MIRROR_BODY_HIT( at_w, dm_w ) ){	/* the double's hit leaves the one hit as it is: pl_damage_mirror takes what it needs */
		hd = at_w->hit_data_tbl ;
		no = at_w->atck_no ;
		no &= 0x7f ;
		hd = hd + no ;
		dm_w->hit_data_adrs = hd ;
#if BUILD_DATE >= 20000529
		dm_w->hit_stop = hd->hit_stop ;
#elif !defined( HOST_PORT )
		dh->hit_stop = at_w->hit_stop ;	/* dh is never set: the hit stop is lost */
#endif		/* (on the arcade dh is r15, so the byte lands in hit_ck_side's frame, where nothing reads it) */
		ow = &pl_work[at_w->work_no] ;
		dm_w->dm_at_w = ow ;
		dm_w->dm_atck_no = at_w->atck_no ;
		if( dm_w->dm_flag & HIT_OWNER ){
			ow = &pl_work[dm_w->work_no] ;
			ow->dm_hit_w = at_w ;
			ow->hit_box_no = dm_w->hit_box_no ;
		}
	}
}

/*==============================================================*/
/*			Whether the two boxes overlap, and by how much		*/
/*			(box sizes are scaled by 5/3 across and 15/7		*/
/*			down)												*/
/*==============================================================*/
static void hit_box_ck( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Uint16 at_no, Uint16 dm_no, Float *len )
{
	HIT_BOX *ab, *db ;
	register Float d0 ;
	Float d1 ;

	if( PL2D_IS_RAY( at_w ) ){
		pl2d_ray_hit( at_w, dm_w, dm_no, len ) ;
		return ;
	}
	ab = &at_w->hit_box_tbl[at_no] ;
	d0 = ab->x * at_w->scale.x * 1.6666666f ;
	db = &dm_w->hit_box_tbl[dm_no] ;
	d1 = db->x * dm_w->scale.x * 1.6666666f ;
	if( at_w->disp_dir ) d0 = -d0 ;
	d0 += at_w->pos.x ;
	if( dm_w->disp_dir ) d1 = -d1 ;
	d1 += dm_w->pos.x ;
	d0 -= d1 ;
	if( d0 < 0.0f ) d0 = -d0 ;
	if( ( d1 = db->w * dm_w->scale.x * 1.6666666f ) == 0.0f ) return ;
	d1 += ab->w * at_w->scale.x * 1.6666666f ;
	if( !( d1 > d0 ) ) return ;
	d0 = ab->y * at_w->scale.y * 2.142857f ;
	d0 = -d0 ;
	d0 += at_w->pos.y ;
	d1 = db->y * dm_w->scale.y * 2.142857f ;
	d1 = -d1 ;
	d1 += dm_w->pos.y ;
	d0 -= d1 ;
	if( d0 < 0.0f ) d0 = -d0 ;
	if( ( d1 = db->h * dm_w->scale.y * 2.142857f ) == 0.0f ) return ;
	d1 += ab->h * at_w->scale.y * 2.142857f ;
	if( !( d1 > d0 ) ) return ;
	*len = d1 - d0 ;
	dm_w->hit_box_no = 1 ;
}

/****************************************************************/
void hit_work_init( void )
{
	hit_work_cnt[0] = hit_work_cnt[1] = 0 ;
	hit_work_old[0] = hit_work_old[1] = 0 ;
}

/*==============================================================*/
static void hit_work_next( void )
{
	hit_work_old[0] = hit_work_cnt[0] ;
	hit_work_old[1] = hit_work_cnt[1] ;
	hit_work_cnt[0] = hit_work_cnt[1] = 0 ;
}

/****************************************************************/
void hit_work_set( PLAYER_WORK *w )
{
	if( !vs_sys_w->game_stop ){
		w->hit_box_no = 0 ;
		if( hit_work_cnt[w->pl_no] < HIT_W_MAX ){
			hit_work_w[w->pl_no][hit_work_cnt[w->pl_no] ++] = w ;
		}
	}
}

/****************************************************************/
PLAYER_WORK *pl_catch_ck( PLAYER_WORK *pl_w )
{
	VS_SYS_WORK *vs = &vs_sys_work ;
	Sint16 no ;

	if( vs->ctrl_flag & CTRL_NO_THROW ) return 0 ;
	no = pl_w->frame_box->atck_box2 ;
	if( no >= 0 ) return 0 ;
	if( vs->vs_st != VS_FIGHT ) return 0 ;
	no &= 0x1fff ;
	if( !pl_w->catch_atck_ng_timer && catch_stance_ck( pl_w, pl_w->target_w, no ) ) return pl_w->target_w ;
	return 0 ;
}

/****************************************************************/
PLAYER_WORK *pl_catch_ck2( PLAYER_WORK *pl_w )
{
	VS_SYS_WORK *vs = &vs_sys_work ;
	Sint16 no ;

	if( vs->ctrl_flag & CTRL_NO_THROW ) return 0 ;
	no = pl_w->frame_box->atck_box2 ;
	if( no >= 0 ) return 0 ;
	if( vs->vs_st != VS_FIGHT ) return 0 ;
	no &= 0x1fff ;
	if( !pl_w->catch_atck_ng_timer && catch_ck( pl_w, pl_w->target_w, no ) ) return pl_w->target_w ;
	return 0 ;
}

/*==============================================================*/
static int catch_stance_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 no )
{
	if( em->pl_stance == STANCE_DOWN ) return 0 ;
	if( em->routine_1 == PL_CAUGHT ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ){
		if( em->pl_stance != STANCE_AIR ) return 0 ;
	} else {
		if( em->pl_stance == STANCE_AIR ) return 0 ;
		if( !( em->pos.y < em->ground_y + DOT_Y( 15.0f ) ) ) return 0 ;
	}
	return catch_ck( pl_w, em, no ) ;
}

/*==============================================================*/
static int catch_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 no )
{
	if( ABYSS_CK( em ) ) return 0 ;
	if( !em->be_flag ) return 0 ;
	if( !em->vital_new || em->nml_catch_ng_timer
	 || !em->dm_flag || em->change_req || em->team_no || em->catch_cnt >= 2 || em->routine_1
	 || em->act_st == N_GUARD || em->act_st == N_AIR_GUARD ) return 0 ;
	else if( em->frame_box->catch_box ){
		if( catch_box_ck( pl_w, em, no, em->frame_box->catch_box ) ) return 1 ;
	}
	if( em->frame_box->catch_box2 > 0 ){
		if( catch_box_ck( pl_w, em, no, em->frame_box->catch_box2 ) ) return 1 ;
	}
	return 0 ;
}

/*==============================================================*/
static int catch_box_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em, Sint16 at_no, Sint16 dm_no )
{
	return box_ck( pl_w, em, at_no, dm_no ) ;
}

/****************************************************************/
int box_ck( PLAYER_WORK *at_w, PLAYER_WORK *dm_w, Sint16 at_no, Sint16 dm_no )
{
	HIT_BOX *ab = &at_w->hit_box_tbl[at_no] ;
	HIT_BOX *db = &dm_w->hit_box_tbl[dm_no] ;
	Float d[2] ;

	d[0] = ab->x * at_w->scale.x * 1.6666666f ;
	if( at_w->disp_dir ) d[0] = -d[0] ;
	d[0] += at_w->pos.x ;
	d[1] = db->x * dm_w->scale.x * 1.6666666f ;
	if( dm_w->disp_dir ) d[1] = -d[1] ;
	d[1] += dm_w->pos.x ;
	d[0] -= d[1] ;
	if( d[0] < 0.0f ) d[0] = -d[0] ;
	if( ( d[1] = ab->w * at_w->scale.x * 1.6666666f ) == 0.0f ) return 0 ;
	d[1] += db->w * dm_w->scale.x * 1.6666666f ;
	if( d[0] > d[1] ) return 0 ;
	d[0] = -( ab->y * at_w->scale.y * 2.142857f ) + at_w->pos.y ;
	d[1] = -( db->y * dm_w->scale.y * 2.142857f ) + dm_w->pos.y ;
	d[0] -= d[1] ;
	if( d[0] < 0.0f ) d[0] = -d[0] ;
	if( ( d[1] = ab->h * at_w->scale.y * 2.142857f ) == 0.0f ) return 0 ;
	d[1] += db->h * dm_w->scale.y * 2.142857f ;
	if( d[0] > d[1] ) return 0 ;
	return 1 ;
}

/*==============================================================*/
static void pl_hit_ck( void )
{
	register PLAYER_WORK *pl_w, *at_w, *em ;
	int i ;

	if( vs_sys_work.vs_st >= VS_FIGHT ){
		for( i = 0 ; i < 6 ; i ++ ){
			pl_w = &pl_work[i] ;
			if( pl_w->be_flag && pl_w->hit_box_no ){
				at_w = pl_w->dm_hit_w ;
				if( at_w->atck_flag & HIT_TOUCH ) pl_w->hit_box_no |= 0x40 ;
				else if( MIRROR_BODY_HIT( at_w, pl_w ) ) pl_damage_mirror( pl_w, at_w ) ;
				else {
					pl_w->dm_atck_no = at_w->atck_no ;
					pl_w->dm_at_w = em = &pl_work[at_w->work_no] ;
					pl_w->dm_at_dir = em->pl_dir ;
					if( at_w->atck_flag & HIT_OWN_DIR ) pl_w->dm_at_dir = at_w->disp_dir ;
					pl_w->dm_pl_dir = pl_w->pl_dir ;
					pl_damage( pl_w, at_w ) ;
				}
			}
		}
	}
}

/*==============================================================*/
static void push_ck_all( void )
{
	int i, j, k ;

	for( i = 0 ; i < 2 ; i ++ ){
		for( j = 0 ; j < 3 ; j ++ ){
			for( k = 0 ; k < 3 ; k ++ ) push_ck( vs_sys_work.team_w[i][j], vs_sys_work.team_w[i ^ 1][k] ) ;
		}
	}
}

/*==============================================================*/
static void push_ck( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	Sint16 no, dm ;
	int hit ;

	if( !pl_w->be_flag || !( pl_w->dm_attr & ATR_COUNTER ) || ( no = pl_w->frame_box->atck_box2 ) > 0 || !em->be_flag ) return ;
	hit = 0 ;
	no &= 0x1fff ;
	if( ( dm = em->frame_box->atck_box ) > 0 ){
		hit = box_ck( pl_w, em, no, dm ) ;
		em->at_box_no = dm ;
	}
	if( !hit && ( dm = em->frame_box->atck_box2 ) > 0 ){
		hit = box_ck( pl_w, em, no, dm ) ;
		em->at_box_no = dm ;
	}
	if( !hit ) return ;
	pl_w->hit_stop = 10 ;
	em->hit_stop = 11 ;
	pl_w->dm_flag = 0 ;
	pl_w->catch_ng_timer = 8 ;
	pl_w->dm_attr &= ATR_ELEM_MASK | ATR_BACK_POS | ATR_BACK_TURN | ATR_DOWN_LIFT ;
	pl_w->dm_box_no = no ;
	clash_mark_set( pl_w, em ) ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "hit.c" End of File	*/
