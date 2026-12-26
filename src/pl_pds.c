/* PDS, the property deterioration system (v0.9.50 specification, updated 2026-12-15):
   - pds_rules is a whitelist: every non-hyper hit is under PDS by default, and rows listed in pds_rules are exempt.
   - Repeated moves in one combo deal PDS_DMG_PCT percent of the last use's damage on each repeat (1% floor frees the
     victim with PDS_STEP_ALL), keep their properties for their free uses (PDS_FREE_USES, PDS_FREE_USES_NML for normals and
     command normals, or pds_move_opts), and then
     lose properties step by step (PDS_NO_BOUNCE, PDS_NO_HARD, PDS_TECH, 3 hitstun cuts, PDS_END).
   - Special move hits (N_SPECIAL, including spawned shots) group by (pl_type, pl_sp_type) by default; normals and
     assists group by (pl_type, atck_no). Explicit pds_move_opts rows override group (1..255) and free_uses.
   - Air tech rules: before PDS kicks in and on PDS stage S1 (first hitstun cut), air recovery is automatic (game's
     normal behavior, never directional). Under PDS step 3 (T), stages S2/S3, and step 5 (E), air recovery is manual
     (LP/LK/HP/HK once the hitstun bar fills) and directional (holding numpad 1..9 picks direction, 5 = normal). */
#include <stddef.h>
#include "player.h"
#include "pl_pds.h"
#include "pl_act.h"
#include "em_play.h"
#include "pl03_mirror.h"
#include "pl05_def.h"
#include "pl12_def.h"
#include "pl29_def.h"
#include "pl2d_def.h"
#include "pl2f_def.h"
#include "pl31_def.h"
#include "pl32_def.h"

#define PDS_TECH_BUF_FRAMES	6	/* manual air tech button buffer frames */
#define PDS_TECH_INVULN		10	/* throw/hit invulnerability frames on air tech (no_atk_frame prevents button leak) */

typedef struct PDS_RULE {
	Uint8 pl_type;
	Uint8 atck_no;		/* the exempt hit row */
} PDS_RULE;

typedef struct PDS_OPT {
	Uint8 pl_type;
	Uint8 atck_no;		/* the hit row */
	Uint8 group;		/* 0: default (sp_type for specials, row otherwise); 1..255: explicit shared group */
	Uint8 free_uses;	/* 0: PDS_FREE_USES, or PDS_FREE_USES_NML for a normal or command normal */
} PDS_OPT;

/* Exempt moves (whitelist). Move editor owns the region between the two marks. */
static const PDS_RULE pds_rules[] = {
#include "rules/pds_rules.h"
	{ 0xff, 0xff },	/* the end; no character has this number */
} ;

/* Per-move overrides (group & free uses). Move editor owns the region between the two marks. */
static const PDS_OPT pds_move_opts[] = {
#include "rules/pds_move_opts.h"
	{ 0xff, 0xff, 0, 0 },	/* the end */
} ;

/* The exempt installs (PDS_INST_..., pl_pds.h): while its fighter is in one, moves lose no properties past their
   free uses (though uses still count and damage still scales; 1% floor still frees). Move editor owns the region. */
static const Uint8 pds_exempt_installs[] = {
#include "rules/pds_exempt_installs.h"
	0,	/* the end */
} ;

#ifdef HOST_PORT
extern int tr_dummy_bypass_host ;

/* MVC2_PDS_TEST=1 enables test helpers (Ryu standing normals share group 1; Morrigan Mirror Image is exempt install).
   MVC2_PDS_TEST_EXEMPT=1 (with TEST) exempts Ryu 5LP. MVC2_PDS_TEST_STEP1/_STEP2/_STEP4 add steps. */
static const PDS_OPT pds_test_opts[] = {
	{ PL_RYU, ATCK_STAND_LP,     1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 1, 1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 2, 1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 3, 1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 4, 1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 5, 1, 0 },
	{ 0xff, 0xff, 0, 0 },
} ;
static const Uint8 pds_test_exempt_installs[] = { PDS_INST_MORRIGAN_MIRROR, 0 } ;

static int pds_env( int *cache, const char *name )
{
	if( *cache < 0 ) *cache = host_env_on( name ) ;
	return *cache ;
}
static int env_test = -1, env_step1 = -1, env_step2 = -1, env_step4 = -1, env_floor = -1, env_exempt = -1 ;
#define	PDS_TEST		pds_env( &env_test, "MVC2_PDS_TEST" )
#define	PDS_TRACE		host_env_on( "MVC2_PDS_TRACE" )
#define	PDS_TEST_EXEMPT	( PDS_TEST && pds_env( &env_exempt, "MVC2_PDS_TEST_EXEMPT" ) )
#define	PDS_TEST_FLOOR	( PDS_TEST && pds_env( &env_floor, "MVC2_PDS_TEST_FLOOR" ) )
#define	PDS_TEST_STEP	( PDS_TEST ? pds_env( &env_step1, "MVC2_PDS_TEST_STEP1" ) + pds_env( &env_step2, "MVC2_PDS_TEST_STEP2" ) * 2 + pds_env( &env_step4, "MVC2_PDS_TEST_STEP4" ) * 4 : 0 )
#else
#define	PDS_TEST_STEP	0
#define	PDS_TEST_FLOOR	0
#define	PDS_TEST_EXEMPT	0
#define	PDS_TEST		0
#define	PDS_TRACE		0
#endif

/* Out-of-PLAYER_WORK storage so sizeof(PLAYER_WORK) (0x5a4) never changes and Global_work pool items (0x1d0)
   never suffer out-of-bounds reads/writes. */
typedef struct {
	Uint32 key ;		/* ((pl_type << 16) | (kind << 8) | id), nonzero while slot is in use */
	Uint8  cnt ;		/* uses in this combo (1..255) */
	Uint8  free_uses ;	/* effective free uses for this move */
	Uint8  lost ;		/* latest strip bits or PDS_LOST_EXEMPT */
	Uint8  last_owner ;	/* work_no (0..5, 0xff fallback) that last incremented cnt */
	Uint32 last_seq ;	/* action sequence / fallback token that last incremented cnt */
} PDS_VICTIM_SLOT ;

typedef struct {
	Uint8  active ;		/* 1 while hitstun / untechable bar should display for current damage/caught state */
	Uint8  air_tech ;	/* 1 for air-techable launches; 0 for grounded hitstun or untechable launch/bounce */
	Uint8  ready ;		/* 1 once untechable frames reached 0 and air recovery is live */
	Uint8  auto_tech ;	/* 1 before PDS kicks in or on PDS stage S1 (automatic normal air recovery, never directional) */
	Uint8  dir_ok ;		/* 1 if PDS step 3 (T), S2, S3 or step 5 (E) occurred (enables 1..9 directional tech) */
	Uint8  buf_timer ;	/* frames left in manual tech KEY_ATCK press buffer */
	Uint8  buf_dir ;	/* facing-relative numpad direction (1..9, 5=neutral) captured with buffered press */
	Uint8  no_atk_frame ;	/* 1 on frame immediately after manual tech to prevent button leak */
	Uint8  cpu_checked ;	/* 1 once CPU decided whether to air tech on this tech window */
	Uint8  cpu_will_tech ;	/* cached em_rate_ck decision */
	Uint16 total ;		/* total initial frames for bar ratio */
	Uint16 rem ;		/* remaining frames for bar fill */
	Uint8  missed ;		/* 1 once a hit landed while a manual air tech was open: the combo could have been teched out of */
} PDS_TECH_STATE ;

static int pds_strip_is_auto( Uint8 strip )
{
	int cut = ( strip & PDS_STUN_MASK ) >> PDS_STUN_SHIFT ;

	if( strip & PDS_END ) return 0 ;
	if( cut >= 2 ) return 0 ;
	if( cut == 1 ) return 1 ;	/* PDS stage S1: auto-tech (never directional) */
	if( strip & PDS_TECH ) return 0 ;	/* PDS step 3 (T): manual + directional */
	return 1 ;	/* Before PDS kicks in: auto-tech (game's normal behavior) */
}

static Uint32 pds_act_seq[6] ;
static Uint8  pds_pool_owner[WORK_MAX] ;
static Uint32 pds_pool_seq[WORK_MAX] ;
static Uint8  pds_pool_sp[WORK_MAX] ;
static int    pds_ctx_kind ;		/* 0: none, 1: player_move, 2: Work_move */
static Uint8  pds_ctx_owner ;
static int    pds_ctx_work_idx ;

static PDS_VICTIM_SLOT pds_victims[6][PDS_SLOTS] ;
static PDS_TECH_STATE  pds_tech[6] ;

/*==============================================================*/
static int pds_exempt_find( Uint8 pl_type, Uint8 atck_no )
{
	const PDS_RULE *r ;

#ifdef HOST_PORT
	if( PDS_TEST_EXEMPT && pl_type == PL_RYU && atck_no == ATCK_STAND_LP ) return 1 ;
#endif
	for( r = pds_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type == pl_type && r->atck_no == atck_no ) return 1 ;
	}
	return 0 ;
}

/*==============================================================*/
static const PDS_OPT *pds_opt_find( Uint8 pl_type, Uint8 atck_no )
{
	const PDS_OPT *o ;

#ifdef HOST_PORT
	if( PDS_TEST ){
		for( o = pds_test_opts ; o->pl_type != 0xff ; o ++ ){
			if( o->pl_type == pl_type && o->atck_no == atck_no ) return o ;
		}
	}
#endif
	for( o = pds_move_opts ; o->pl_type != 0xff ; o ++ ){
		if( o->pl_type == pl_type && o->atck_no == atck_no ) return o ;
	}
	return 0 ;
}

/****************************************************************/
/*			The install pl_w, a fighter, is in (PDS_INST_...),	*/
/*			0 for none. Each is read where its character keeps	*/
/*			it													*/
/****************************************************************/
int pl_pds_install( const PLAYER_WORK *pl_w )
{
	const void *lw = pl_w->tlocal ;

	switch( pl_w->pl_type ){
	case PL_HAYATO :
		return ( ( const PL12_LOCAL_W * )lw )->hyper_timer > 0 ? PDS_INST_HAYATO_FIELD : 0 ;
	case PL_STRIDER :
		return ( ( const PL05_LOCAL_W * )lw )->option_flag ? PDS_INST_STRIDER_OUROBOROS : 0 ;
	case PL_WOLVERINE :
	case PL_BONE_WOLVERINE :
		return pl_w->speed_up_timer > 0 ? PDS_INST_WOLVERINE_CHARGE : 0 ;
	case PL_JUGGERNAUT :
		return ( ( const PL29_LOCAL_W * )lw )->pw_on ? PDS_INST_JUGGERNAUT_POWERUP : 0 ;
	case PL_SILVER_SAMURAI : {
		const PL2F_LOCAL_W *sw = ( const PL2F_LOCAL_W * )lw ;
		return sw->elem_flag && sw->elem_timer > 0 ? PDS_INST_SAMURAI_ELEMENT : 0 ;
	}
	case PL_ZANGIEF :
		return pl_w->armor_flag & ARMOR_HEAVY ? PDS_INST_ZANGIEF_MECHA : 0 ;
	case PL_COLOSSUS :
		return pl_w->armor_flag && ( ( const PL32_LOCAL_W * )lw )->armor_timer > 0 ? PDS_INST_COLOSSUS_ARMOR : 0 ;
	case PL_SPIRAL : {
		const PL31_LOCAL_W *sw = ( const PL31_LOCAL_W * )lw ;
		return ( sw->glow && sw->glow_timer > 0 ) || sw->maxspeed_flag ? PDS_INST_SPIRAL_DANCE : 0 ;
	}
	case PL_MORRIGAN :
		return PL03_MIRROR( pl_w )->on ? PDS_INST_MORRIGAN_MIRROR : 0 ;
	case PL_SHUMA_GORATH :
		return ( ( const PL2D_LOCAL_W * )lw )->power_step ? PDS_INST_SHUMA_CHAOS : 0 ;
	}
	return 0 ;
}

/* the exempt install pl_w is in, 0 for none */
static int pds_exempt_install( const PLAYER_WORK *pl_w )
{
	const Uint8 *p ;
	int inst = pl_pds_install( pl_w ) ;

	if( !inst ) return 0 ;
	for( p = pds_exempt_installs ; *p ; p ++ ) if( *p == inst ) return inst ;
#ifdef HOST_PORT
	if( PDS_TEST ) for( p = pds_test_exempt_installs ; *p ; p ++ ) if( *p == inst ) return inst ;
#endif
	return 0 ;
}

/****************************************************************/
/*			Match / reset clear: wipes all PDS and tech state	*/
/****************************************************************/
void pl_pds_reset_all( void )
{
	int i ;

	memset( pds_victims, 0, sizeof( pds_victims ) ) ;
	memset( pds_tech, 0, sizeof( pds_tech ) ) ;
	memset( pds_pool_seq, 0, sizeof( pds_pool_seq ) ) ;
	memset( pds_pool_owner, 0xff, sizeof( pds_pool_owner ) ) ;
	memset( pds_pool_sp, 0xff, sizeof( pds_pool_sp ) ) ;
	for( i = 0 ; i < 6 ; i ++ ) pds_act_seq[i] = 1 ;
	pds_ctx_kind = 0 ;
	pds_ctx_owner = 0xff ;
	pds_ctx_work_idx = -1 ;
}

/****************************************************************/
/*			Spawner context tracking (OOB-safe Global_work)		*/
/****************************************************************/
void pl_pds_ctx_player( const PLAYER_WORK *pl_w )
{
	if( pl_w && pl_w->chain_no == CHAIN_PL && pl_w->work_no < 6 ){
		if( !pds_act_seq[pl_w->work_no] ) pds_act_seq[pl_w->work_no] = 1 ;
		pds_ctx_kind = 1 ;
		pds_ctx_owner = pl_w->work_no ;
		pds_ctx_work_idx = -1 ;
	} else {
		pds_ctx_kind = 0 ;
	}
}

void pl_pds_ctx_work( const PLAYER_WORK *work )
{
	ptrdiff_t idx ;

	if( !work || work->chain_no == CHAIN_PL ){
		pds_ctx_kind = 0 ;
		return ;
	}
	idx = ( const WORK_BUFF * )work - Global_work ;
	if( idx >= 0 && idx < WORK_MAX ){
		pds_ctx_kind = 2 ;
		pds_ctx_work_idx = ( int )idx ;
	} else {
		pds_ctx_kind = 0 ;
	}
}

void pl_pds_ctx_clear( void )
{
	pds_ctx_kind = 0 ;
}

void pl_pds_work_alloc( const PLAYER_WORK *work )
{
	ptrdiff_t idx ;

	if( !work || work->chain_no == CHAIN_PL ) return ;
	idx = ( const WORK_BUFF * )work - Global_work ;
	if( idx < 0 || idx >= WORK_MAX ) return ;
	if( pds_ctx_kind == 1 && pds_ctx_owner < 6 ){
		const PLAYER_WORK *pw = &pl_work[pds_ctx_owner] ;
		if( !pds_act_seq[pds_ctx_owner] ) pds_act_seq[pds_ctx_owner] = 1 ;
		pds_pool_owner[idx] = pds_ctx_owner ;
		pds_pool_seq[idx] = pds_act_seq[pds_ctx_owner] ;
		pds_pool_sp[idx] = ( pw->act_st == N_SPECIAL ) ? pw->pl_sp_type : 0xff ;
	} else if( pds_ctx_kind == 2 && pds_ctx_work_idx >= 0 && pds_ctx_work_idx < WORK_MAX ){
		pds_pool_owner[idx] = pds_pool_owner[pds_ctx_work_idx] ;
		pds_pool_seq[idx] = pds_pool_seq[pds_ctx_work_idx] ;
		pds_pool_sp[idx] = pds_pool_sp[pds_ctx_work_idx] ;
	} else {
		pds_pool_owner[idx] = 0xff ;
		pds_pool_seq[idx] = 0 ;
		pds_pool_sp[idx] = 0xff ;
	}
}

/*==============================================================*/
/*			Whether a snapback is taking the side's point off	*/
/*			the screen (dm_snap, dm_snap_move)					*/
/*==============================================================*/
static int pds_snap_out( int side )
{
	const PLAYER_WORK *pw = vs_sys_work.team_w[side][0] ;

	return pw->be_flag && pw->routine_1 == PL_DAMAGE && pw->dm_no == 12 && pw->snap_partner ;
}

/*==============================================================*/
/*			A hit on dm_w for the snapback juggle's rule: the	*/
/*			same move again makes the fighter fall faster		*/
/*			(dm_blow_move), another one sets it back. key 0 is	*/
/*			a hit PDS does not count, and is always another		*/
/*			move; use says whether the hit is a new use			*/
/*==============================================================*/
static void pds_snap_hit( PLAYER_WORK *dm_w, const HIT_DATA *hd, Uint32 key, int use )
{
	Uint8 *k = dm_w->snap_fall_key ;

	if( ( hd->damage_type & DM_NO_MASK ) == 12 || pds_snap_out( dm_w->pl_no ) ) dm_w->snap_fall_on = 1 ;
	if( !dm_w->snap_fall_on ) return ;
	if( !key || key != ( ( Uint32 )k[0] << 16 | ( Uint32 )k[1] << 8 | k[2] ) ){
		dm_w->snap_fall_cnt = 0 ;
		k[0] = ( Uint8 )( key >> 16 ) ;
		k[1] = ( Uint8 )( key >> 8 ) ;
		k[2] = ( Uint8 )key ;
	} else if( use && dm_w->snap_fall_cnt < 255 ) dm_w->snap_fall_cnt ++ ;
}

/****************************************************************/
/*			The combo on dm_w is over: its counts are cleared.	*/
/*			keep_uses: the uses of each move stay (a doll's		*/
/*			landing, pl_mod_combo_reset)						*/
/****************************************************************/
void pl_pds_combo_reset( PLAYER_WORK *dm_w, int keep_uses )
{
	if( dm_w->chain_no == CHAIN_PL && dm_w->work_no < 6 ){
		if( !keep_uses ) memset( pds_victims[dm_w->work_no], 0, sizeof( pds_victims[dm_w->work_no] ) ) ;
		memset( &pds_tech[dm_w->work_no], 0, sizeof( pds_tech[dm_w->work_no] ) ) ;
	}
	dm_w->pds_slot = 0 ;
	dm_w->pds_pct = 0 ;
	dm_w->pds_step = 0 ;
	dm_w->pds_strip = 0 ;
	dm_w->pds_tick = 0 ;
	/* a snapback juggle goes on over the end of a combo while the point is on its way off the screen: the partner left behind can be hit again */
	if( !dm_w->be_flag || !pds_snap_out( dm_w->pl_no ) ){
		dm_w->snap_fall_on = 0 ;
		dm_w->snap_fall_cnt = 0 ;
		memset( dm_w->snap_fall_key, 0, sizeof( dm_w->snap_fall_key ) ) ;
	}
}

/****************************************************************/
/*			at_w starts a new action: its next hit is a new use	*/
/****************************************************************/
void pl_pds_move_start( PLAYER_WORK *at_w )
{
	if( !at_w || at_w->chain_no != CHAIN_PL ) return ;
	if( at_w->work_no < 6 ){
		pds_act_seq[at_w->work_no] ++ ;
		if( !pds_act_seq[at_w->work_no] ) pds_act_seq[at_w->work_no] = 1 ;
		if( at_w->act_st != N_DAMAGE && at_w->act_st != N_CAUGHT ){
			pds_tech[at_w->work_no].active = 0 ;
			pds_tech[at_w->work_no].ready = 0 ;
			pds_tech[at_w->work_no].dir_ok = 0 ;
		}
		if( at_w->act_st != N_AIR_RECOVER ){
			pds_tech[at_w->work_no].no_atk_frame = 0 ;
		}
	}
}

/****************************************************************/
/*			A hit of at_w's (the fighter or its shot) on dm_w	*/
/*			that was not guarded. Counts the use and leaves on	*/
/*			dm_w this hit's damage percent (pds_pct) and steps	*/
/*			past free uses (pds_step)							*/
/****************************************************************/
void pl_pds_on_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, const HIT_DATA *hd )
{
	const PDS_OPT *opt ;
	PDS_VICTIM_SLOT *vs, *s ;
	Uint32 key, seq ;
	Uint8 owner, sp_type, pl_type, atck_no, kind, id, free_uses ;
	int i, slot, n, pct, use, inst = 0, nml = 0 ;
	Float f ;

	dm_w->pds_pct = 0 ;
	dm_w->pds_step = 0 ;
	dm_w->pds_slot = 0 ;
	/* the hit lands while the victim could have teched out by hand (the window the previous reaction opened, not the
	   automatic recovery): the combo counter shows its number in grey (pl_pds_combo_techable, ef12_disp) */
	if( dm_w->chain_no == CHAIN_PL && dm_w->work_no < 6 && pl_pds_can_air_tech( dm_w ) &&
	    pds_tech[dm_w->work_no].air_tech && !pds_tech[dm_w->work_no].auto_tech ){
		pds_tech[dm_w->work_no].missed = 1 ;
#ifdef HOST_PORT
		if( PDS_TRACE ) host_log( "PDS f=%u techable on=%d", host_frame(), dm_w->work_no ) ;
#endif
	}
	if( dm_w->chain_no != CHAIN_PL || dm_w->work_no >= 6 ) return ;
	if( hd->atck_kind & A_HYPER ){
		pds_snap_hit( dm_w, hd, 0, 0 ) ;
		return ;
	}

	if( at_w->chain_no == CHAIN_PL && at_w->work_no < 6 ){
		owner = at_w->work_no ;
		if( !pds_act_seq[owner] ) pds_act_seq[owner] = 1 ;
		seq = pds_act_seq[owner] ;
		sp_type = ( at_w->act_st == N_SPECIAL ) ? at_w->pl_sp_type : 0xff ;
		nml = at_w->act_st == N_NML_ATCK || at_w->act_st == N_CMD_ATCK ;
	} else {
		ptrdiff_t idx = ( const WORK_BUFF * )at_w - Global_work ;
		if( idx >= 0 && idx < WORK_MAX && pds_pool_seq[idx] && pds_pool_owner[idx] < 6 ){
			owner = pds_pool_owner[idx] ;
			seq = pds_pool_seq[idx] ;
			sp_type = pds_pool_sp[idx] ;
		} else {
			if( dm_w->dm_at_w >= &pl_work[0] && dm_w->dm_at_w < &pl_work[6] ){
				owner = dm_w->dm_at_w->work_no ;
			} else if( at_w->work_no < 6 ){
				owner = at_w->work_no ;
			} else {
				owner = 0xff ;
			}
			seq = ( Uint32 )( size_t )at_w | 1u ;
			sp_type = 0xff ;
		}
	}

	pl_type = ( owner < 6 ) ? pl_work[owner].pl_type : at_w->pl_type ;
	atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	if( pds_exempt_find( pl_type, atck_no ) ){
		pds_snap_hit( dm_w, hd, 0, 0 ) ;
		return ;
	}

	opt = pds_opt_find( pl_type, atck_no ) ;
	free_uses = ( opt && opt->free_uses ) ? opt->free_uses : nml ? PDS_FREE_USES_NML : PDS_FREE_USES ;
	if( opt && opt->group ){
		kind = 3 ;
		id = opt->group ;
	} else if( sp_type != 0xff ){
		kind = 2 ;
		id = sp_type ;
	} else {
		kind = 1 ;
		id = atck_no ;
	}
	key = ( ( Uint32 )pl_type << 16 ) | ( ( Uint32 )kind << 8 ) | ( Uint32 )id ;

	vs = pds_victims[dm_w->work_no] ;
	slot = -1 ;
	for( i = 0 ; i < PDS_SLOTS ; i ++ ){
		if( vs[i].key == key ){ slot = i ; break ; }
		if( slot < 0 && !vs[i].key ) slot = i ;
	}
	if( slot < 0 ) return ;

	s = &vs[slot] ;
	s->key = key ;
	s->free_uses = free_uses ;
	use = s->last_seq != seq || s->last_owner != owner ;
	if( use ){
		s->last_seq = seq ;
		s->last_owner = owner ;
		if( s->cnt < 255 ) s->cnt ++ ;
	}
	pds_snap_hit( dm_w, hd, key, use ) ;
	n = s->cnt ;
	f = 100.0f ;
	for( i = 1 ; i < n && f >= 1.0f ; i ++ ) f = f * PDS_DMG_PCT / 100.0f ;
	pct = f < 1.0f ? 1 : ( int )f ;
	dm_w->pds_pct = ( Uint8 )pct ;
	dm_w->pds_step = ( Uint8 )( ( n > free_uses ? n - free_uses : 0 ) + PDS_TEST_STEP ) ;
	if( dm_w->pds_step && owner < 6 && ( inst = pds_exempt_install( &pl_work[owner] ) ) ) dm_w->pds_step = 0 ;
	if( f < 1.0f || PDS_TEST_FLOOR ) dm_w->pds_step = PDS_STEP_ALL ;
	dm_w->pds_slot = ( Uint8 )( slot + 1 ) ;
	s->lost = inst && !dm_w->pds_step ? PDS_LOST_EXEMPT : 0 ;
#ifdef HOST_PORT
	if( PDS_TRACE ) host_log( "PDS f=%u hit p%u work=%d atck=%02x kind=%u group=%u use=%d free=%u pct=%d step=%u on=%d exempt=%d",
		host_frame(), pl_type, owner < 6 ? owner : at_w->work_no, atck_no, kind, id, n, free_uses, pct, dm_w->pds_step, dm_w->work_no, inst ) ;
#endif
}

/****************************************************************/
/*			pds_strip is worked out for this hit				*/
/*			(pl_bounce_on_damage_pre): kept with the hit's move	*/
/*			for the training display							*/
/****************************************************************/
void pl_pds_lost_note( PLAYER_WORK *dm_w )
{
	if( dm_w->chain_no == CHAIN_PL && dm_w->work_no < 6 && dm_w->pds_slot && dm_w->pds_slot <= PDS_SLOTS && dm_w->pds_strip ){
		pds_victims[dm_w->work_no][dm_w->pds_slot - 1].lost = dm_w->pds_strip ;
	}
}

/****************************************************************/
/*			The move in a slot of the combo on dm_w, for		*/
/*			the training display. 0 when the slot is empty		*/
/****************************************************************/
int pl_pds_slot_get( const PLAYER_WORK *dm_w, int slot, PDS_SLOT_INFO *out )
{
	const PDS_VICTIM_SLOT *s ;
	Float f = 100.0f ;
	int i ;

	if( !dm_w || dm_w->chain_no != CHAIN_PL || dm_w->work_no >= 6 || slot < 0 || slot >= PDS_SLOTS ) return 0 ;
	s = &pds_victims[dm_w->work_no][slot] ;
	if( !s->key ) return 0 ;
	out->pl_type = ( Uint8 )( ( s->key >> 16 ) & 0xff ) ;
	out->kind = ( Uint8 )( ( s->key >> 8 ) & 0xff ) ;
	out->group = ( Uint8 )( s->key & 0xff ) ;
	out->cnt = s->cnt ;
	for( i = 1 ; i < out->cnt && f >= 1.0f ; i ++ ) f = f * PDS_DMG_PCT / 100.0f ;
	out->pct = ( Uint8 )( f < 1.0f ? 1 : ( int )f ) ;
	out->free_uses = s->free_uses ? s->free_uses : PDS_FREE_USES ;
	out->lost = s->lost ;
	return 1 ;
}

/****************************************************************/
/*			Input helpers for manual & directional air tech		*/
/****************************************************************/
static Uint8 pds_dir_from_sw( Uint16 sw )
{
	int dx = 0, dy = 0 ;

	if( ( sw & KEY_FORWARD ) && !( sw & KEY_BACK ) ) dx = 1 ;
	else if( ( sw & KEY_BACK ) && !( sw & KEY_FORWARD ) ) dx = -1 ;
	if( ( sw & KEY_UP ) && !( sw & KEY_DOWN ) ) dy = 1 ;
	else if( ( sw & KEY_DOWN ) && !( sw & KEY_UP ) ) dy = -1 ;
	return ( Uint8 )( 5 + dx + dy * 3 ) ;
}

static int pds_anim_total_frames( const PLAYER_WORK *w )
{
	const Sint8 *adrs ;
	int rem, end_flag, steps ;

	if( !w || !w->be_flag || !w->cg_adrs || !w->char_adrs ) return 0 ;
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
		steps ++ ;
	}
	return rem ;
}

void pl_pds_tech_input_tick( PLAYER_WORK *pl_w )
{
	PDS_TECH_STATE *st ;

	if( !pl_w || pl_w->chain_no != CHAIN_PL || pl_w->work_no >= 6 ) return ;
	st = &pds_tech[pl_w->work_no] ;
	if( st->buf_timer > 0 && !pl_w->hit_stop ) st->buf_timer -- ;
	if( !pl_w->cpu_flag && ( pl_w->pl_now_lvbt & KEY_ATCK ) ){
		st->buf_timer = PDS_TECH_BUF_FRAMES ;
		st->buf_dir = pds_dir_from_sw( pl_w->pl_sw_new ) ;
	}
}

/****************************************************************/
/*			The hit's reaction is set. Step 4 cuts hit stun,	*/
/*			step 5 ends it, and pds_tech tracks bar & tech.		*/
/****************************************************************/
void pl_pds_react( PLAYER_WORK *dm_w )
{
	int cut = ( dm_w->pds_strip & PDS_STUN_MASK ) >> PDS_STUN_SHIFT ;
	int left = dm_w->pds_strip & PDS_END ? 0 : 4 - cut ;

	dm_w->pds_tick = 0 ;
	if( left < 4 ){
		if( dm_w->dm_no == 0 ) dm_w->timer1 = ( Sint16 )( dm_w->timer1 * left / 4 ) ;
		else if( ( dm_w->dm_no == 1 || dm_w->dm_no == 7 || dm_w->dm_no == 17 ) && !dm_w->recover_ng_flag ){
			dm_w->recover_timer = ( Sint8 )( dm_w->recover_timer * left / 4 ) ;
		}
	}
	if( dm_w->chain_no == CHAIN_PL && dm_w->work_no < 6 ){
		PDS_TECH_STATE *st = &pds_tech[dm_w->work_no] ;
		st->ready = 0 ;
		st->cpu_checked = 0 ;
		st->cpu_will_tech = 0 ;
		st->no_atk_frame = 0 ;
		st->auto_tech = ( Uint8 )pds_strip_is_auto( dm_w->pds_strip ) ;
		st->dir_ok = st->auto_tech ? 0 : 1 ;
		if( !dm_w->vital_new ){
			st->active = 0 ;
		} else if( ( dm_w->dm_no == 0 || dm_w->dm_no == 13 ) && dm_w->pl_stance != STANCE_AIR ){
			int anim = pds_anim_total_frames( dm_w ) ;
			int scaled = ( dm_w->pds_strip & PDS_END ) ? 0 : ( cut == 1 ? ( anim * 3 + 3 ) / 4 : cut == 2 ? ( anim + 1 ) / 2 : cut == 3 ? ( anim + 3 ) / 4 : anim ) ;
			int tot = scaled + ( dm_w->timer1 > 0 ? dm_w->timer1 : 0 ) ;
			if( tot < 1 ) tot = 1 ;
			st->active = 1 ;
			st->air_tech = 0 ;
			st->total = ( Uint16 )tot ;
			st->rem = ( Uint16 )tot ;
		} else if( dm_w->pl_stance == STANCE_AIR &&
		           ( dm_w->dm_no == 1 || dm_w->dm_no == 2 || dm_w->dm_no == 7 || dm_w->dm_no == 8 ||
		             dm_w->dm_no == 17 || dm_w->dm_no == 18 || dm_w->dm_no == 10 || dm_w->dm_no == 4 ) ){
			st->active = 1 ;
			if( !dm_w->recover_ng_flag && ( dm_w->dm_no == 1 || dm_w->dm_no == 7 || dm_w->dm_no == 17 ) ){
				st->air_tech = 1 ;
				if( dm_w->recover_timer <= 0 ){
					st->total = 1 ;
					st->rem = 0 ;
					st->ready = 1 ;
				} else {
					st->total = ( Uint16 )dm_w->recover_timer ;
					st->rem = st->total ;
				}
			} else {
				st->air_tech = 0 ;
				st->total = 1 ;
				st->rem = 1 ;
			}
		} else {
			st->active = 0 ;
		}
	}
#ifdef HOST_PORT
	if( PDS_TRACE && dm_w->pds_step ) host_log( "PDS f=%u react on=%d step=%u strip=%02x dm_no=%d stance=%d recover_ng=%d ukemi=%d recover_timer=%d hold=%d", host_frame(),
		dm_w->work_no, dm_w->pds_step, dm_w->pds_strip, dm_w->dm_no, dm_w->pl_stance, dm_w->recover_ng_flag, dm_w->ukemi_flag, dm_w->recover_timer, dm_w->timer1 ) ;
#endif
}

void pl_pds_tech_init_caught( PLAYER_WORK *pl_w )
{
	PDS_TECH_STATE *st ;

	if( !pl_w || pl_w->chain_no != CHAIN_PL || pl_w->work_no >= 6 ) return ;
	st = &pds_tech[pl_w->work_no] ;
	st->ready = 0 ;
	st->cpu_checked = 0 ;
	st->cpu_will_tech = 0 ;
	st->auto_tech = ( Uint8 )pds_strip_is_auto( pl_w->pds_strip ) ;
	st->dir_ok = st->auto_tech ? 0 : 1 ;
	st->no_atk_frame = 0 ;
	if( !pl_w->vital_new ){
		st->active = 0 ;
		return ;
	}
	st->active = 1 ;
	if( pl_w->dm_no != 2 && !pl_w->recover_ng_flag ){
		st->air_tech = 1 ;
		if( pl_w->recover_timer <= 0 ){
			st->total = 1 ;
			st->rem = 0 ;
			st->ready = 1 ;
		} else {
			st->total = ( Uint16 )pl_w->recover_timer ;
			st->rem = st->total ;
		}
	} else {
		st->air_tech = 0 ;
		st->total = 1 ;
		st->rem = 1 ;
	}
}

void pl_pds_tech_zuri_tick( PLAYER_WORK *pl_w )
{
	PDS_TECH_STATE *st ;

	if( !pl_w || pl_w->chain_no != CHAIN_PL || pl_w->work_no >= 6 ) return ;
	st = &pds_tech[pl_w->work_no] ;
	if( st->active && !st->air_tech && st->rem > 0 ) st->rem -- ;
}

/****************************************************************/
/*			Flying state check: counts down untechable frames	*/
/*			and triggers auto-tech (pre-PDS / S1) or manual		*/
/*			directional air tech (T / S2 / S3 / E).				*/
/*			Returns 1 when N_AIR_RECOVER starts.				*/
/****************************************************************/
int pl_pds_tech_fly_ck( PLAYER_WORK *pl_w )
{
	PDS_TECH_STATE *st ;
	int do_tech = 0, dir_ok, dir ;
	Float fsign ;

	if( !pl_w || pl_w->chain_no != CHAIN_PL || pl_w->work_no >= 6 ) return 0 ;
	st = &pds_tech[pl_w->work_no] ;
	if( !pl_w->vital_new || pl_w->recover_ng_flag ){
		st->ready = 0 ;
		return 0 ;
	}
	st->active = 1 ;
	st->air_tech = 1 ;
	st->auto_tech = ( Uint8 )pds_strip_is_auto( pl_w->pds_strip ) ;
	st->dir_ok = st->auto_tech ? 0 : 1 ;
	if( pl_w->recover_timer > 0 ) pl_w->recover_timer -- ;
	st->rem = pl_w->recover_timer > 0 ? ( Uint16 )pl_w->recover_timer : 0 ;
	if( pl_w->recover_timer > 0 ){
		st->ready = 0 ;
		return 0 ;
	}
	pl_w->recover_timer = 0 ;
	st->ready = 1 ;

	if( st->auto_tech ){
		if( pl_w->routine_1 != PL_CAUGHT && pl_w->spd.y >= -DOT_Y( 6.0f ) ) return 0 ;
		if( pl_w->routine_1 == PL_CAUGHT && pl_w->catch_pair.w ){
			pl_w->catch_pair.w->catch_pair.w = 0 ;
			pl_w->catch_pair.w = 0 ;
		}
		pl_act_set( pl_w, N_AIR_RECOVER ) ;
#ifdef HOST_PORT
		if( PDS_TRACE ) host_log( "PDS f=%u tech on=%d auto=1 dir=5 dir_ok=0 sx=%.2f sy=%.2f",
			host_frame(), pl_w->work_no, pl_w->spd.x, pl_w->spd.y ) ;
#endif
		return 1 ;
	}

	if( !pl_w->cpu_flag && st->buf_timer > 0 ) do_tech = 1 ;
#ifdef TARGET_DC
#ifdef HOST_PORT
	if( Sys->dummy_air_recover &&
	    !( tr_dummy_bypass_host && pl_w->pl_no == ( training_work.side > 0 ? 2 - training_work.side : ( ( Sys->play_side & 1 ) ? 1 : 0 ) ) ) ){
		do_tech = 1 ;
	}
#else
	if( Sys->dummy_air_recover ) do_tech = 1 ;
#endif
#endif
	if( pl_w->cpu_flag ){
		if( !st->cpu_checked ){
			st->cpu_checked = 1 ;
			st->cpu_will_tech = em_rate_ck( pl_w, 29, 2 ) ? 1 : 0 ;
		}
		if( st->cpu_will_tech ) do_tech = 1 ;
	}
	if( !do_tech ) return 0 ;

	/* Save dir state before pl_act_set(N_AIR_RECOVER), which invokes combo_reset -> pl_pds_combo_reset */
	dir_ok = st->dir_ok ;
	dir = 5 ;
	if( dir_ok && !pl_w->cpu_flag ){
		dir = pds_dir_from_sw( pl_w->pl_sw_new ) ;
		if( dir == 5 && st->buf_dir ) dir = st->buf_dir ;
	}
	if( pl_w->routine_1 == PL_CAUGHT && pl_w->catch_pair.w ){
		pl_w->catch_pair.w->catch_pair.w = 0 ;
		pl_w->catch_pair.w = 0 ;
	}
	pl_act_set( pl_w, N_AIR_RECOVER ) ;

	pl_w->pl_now_lvbt &= ( Uint16 )~KEY_ATCK ;
	pl_w->pl_sw_now &= ( Uint16 )~KEY_ATCK ;
	pl_w->pl_stop_now &= ( Uint16 )~KEY_ATCK ;
	pds_tech[pl_w->work_no].no_atk_frame = 1 ;
	pl_w->catch_ng_timer = PDS_TECH_INVULN ;

	fsign = pl_w->pl_dir ? 1.0f : -1.0f ;
	/* Neutral keeps the same velocity and acceleration as ordinary air recovery. */
	if( dir != 5 ){
		int dx = ( ( dir - 1 ) % 3 ) - 1 ;
		int dy = ( ( dir - 1 ) / 3 ) - 1 ;
		pl_w->spd.x = fsign * ( Float )dx * DOT_X( 7.5f ) ;
		pl_w->acc.x = 0.0f ;
		if( dy > 0 ){
			pl_w->spd.y = DOT_Y( 10.5f ) ;
			pl_w->acc.y = -DOT_Y( 0.55f ) ;
		} else if( dy == 0 ){
			pl_w->spd.y = DOT_Y( 4.0f ) ;
			pl_w->acc.y = -DOT_Y( 0.45f ) ;
		} else {
			pl_w->spd.y = -DOT_Y( 5.0f ) ;
			pl_w->acc.y = -DOT_Y( 0.75f ) ;
		}
	}
#ifdef HOST_PORT
	if( PDS_TRACE ) host_log( "PDS f=%u tech on=%d auto=0 dir=%d dir_ok=%d sx=%.2f sy=%.2f",
		host_frame(), pl_w->work_no, dir, dir_ok, pl_w->spd.x, pl_w->spd.y ) ;
#endif
	return 1 ;
}

int pl_pds_tech_atk_ok( PLAYER_WORK *pl_w )
{
	if( pl_w && pl_w->chain_no == CHAIN_PL && pl_w->work_no < 6 && pds_tech[pl_w->work_no].no_atk_frame ){
		pds_tech[pl_w->work_no].no_atk_frame = 0 ;
		return 0 ;
	}
	return 1 ;
}

int pl_pds_tech_auto_on( const PLAYER_WORK *pl_w )
{
	if( !pl_w || pl_w->chain_no != CHAIN_PL || pl_w->work_no >= 6 ) return 1 ;
	return pds_strip_is_auto( pl_w->pds_strip ) ;
}

int pl_pds_can_air_tech( const PLAYER_WORK *dm_w )
{
	return ( dm_w && dm_w->be_flag && dm_w->vital_new > 0 && dm_w->routine_0 == PL_FIGHT &&
	         ( dm_w->routine_1 == PL_DAMAGE || dm_w->routine_1 == PL_CAUGHT ) &&
	         dm_w->pl_stance == STANCE_AIR && !dm_w->recover_ng_flag && dm_w->recover_timer <= 0 ) ? 1 : 0 ;
}

/****************************************************************/
/*			1 while a fighter of side (the victims) is in a		*/
/*			combo it could have teched out of by hand: a hit	*/
/*			landed while its manual air tech was open. The		*/
/*			combo's end clears it (pl_pds_combo_reset)			*/
/****************************************************************/
int pl_pds_combo_techable( int side )
{
	int i ;

	for( i = 0 ; i < 6 ; i ++ ){
		if( pl_work[i].pl_no == side && pds_tech[i].missed ) return 1 ;
	}
	return 0 ;
}

int pl_pds_bar_get( const PLAYER_WORK *dm_w, PDS_BAR_INFO *out )
{
	const PDS_TECH_STATE *st ;
	Float fill ;

	if( out ) memset( out, 0, sizeof( *out ) ) ;
	if( !dm_w || !out || !dm_w->be_flag || dm_w->vital_new <= 0 || dm_w->chain_no != CHAIN_PL || dm_w->work_no >= 6 ) return 0 ;
	if( dm_w->routine_0 != PL_FIGHT || ( dm_w->routine_1 != PL_DAMAGE && dm_w->routine_1 != PL_CAUGHT ) ) return 0 ;
	if( dm_w->pl_stance == STANCE_DOWN ) return 0 ;
	st = &pds_tech[dm_w->work_no] ;
	if( !st->active ) return 0 ;

	out->show = 1 ;
	out->air_tech = st->air_tech ;
	out->ready = ( st->air_tech && !dm_w->recover_ng_flag && dm_w->recover_timer <= 0 ) ? 1 : 0 ;
	out->dir_ready = ( out->ready && !st->auto_tech && st->dir_ok ) ? 1 : 0 ;
	out->total = st->total ? st->total : 1 ;
	if( st->air_tech ){
		out->remain = dm_w->recover_timer > 0 ? ( Uint16 )dm_w->recover_timer : 0 ;
	} else {
		out->remain = st->rem ;
	}
	if( out->ready ){
		fill = 1.0f ;
	} else {
		fill = 1.0f - ( Float )out->remain / ( Float )out->total ;
		if( fill < 0.0f ) fill = 0.0f ;
		if( fill > 1.0f ) fill = 1.0f ;
	}
	out->fill = fill ;
	return 1 ;
}

/****************************************************************/
/*			A trace line when a push-back ends, for a test's	*/
/*			count of the hit stun								*/
/****************************************************************/
void pl_pds_free_trace( const PLAYER_WORK *dm_w )
{
#ifdef HOST_PORT
	if( PDS_TRACE ) host_log( "PDS f=%u free on=%d strip=%02x", host_frame(), dm_w->work_no, dm_w->pds_strip ) ;
#else
	( void )dm_w ;
#endif
}

/****************************************************************/
/*			How many steps a push-back's animation takes this	*/
/*			frame: 1, or 4 in 3 frames, 2 or 4 a frame as its	*/
/*			hit stun is cut to 3/4, 1/2 and 1/4					*/
/****************************************************************/
int pl_pds_zuri_steps( PLAYER_WORK *dm_w )
{
	static const Uint8 num[4] = { 1, 4, 2, 4 }, den[4] = { 1, 3, 1, 1 } ;
	int cut = ( dm_w->pds_strip & PDS_STUN_MASK ) >> PDS_STUN_SHIFT ;
	int n ;

	if( !cut ) return 1 ;
	dm_w->pds_tick = ( Uint8 )( dm_w->pds_tick + num[cut] ) ;
	n = dm_w->pds_tick / den[cut] ;
	dm_w->pds_tick = ( Uint8 )( dm_w->pds_tick % den[cut] ) ;
	return n ;
}

/****************************************************************/
/*			The hit's damage after the repeat's percent, at		*/
/*			least 1. The percent is used once					*/
/****************************************************************/
Float pl_pds_dmg( PLAYER_WORK *dm_w, Float dmg )
{
	Uint8 pct = dm_w->pds_pct ;

	dm_w->pds_pct = 0 ;
	if( !pct || pct >= 100 ) return dmg ;
	if( ( dmg = dmg * pct / 100.0f ) < 1.0f ) dmg = 1.0f ;
#ifdef HOST_PORT
	if( PDS_TRACE ) host_log( "PDS f=%u dmg pct=%u after=%d", host_frame(), pct, ( int )dmg ) ;
#endif
	return dmg ;
}
