/* PDS, the property deterioration system (the user's design of 2026-12-01 and 2026-12-14; the roadmap's v0.9.50
   section is the specification). A flagged move that is repeated in one combo:
   - deals PDS_DMG_PCT percent of its last use's damage on every repeat, on top of the game's own rates (dm_calc);
   - keeps its other properties for its free uses (PDS_FREE_USES), then loses the strongest one it still has on each
     use (pds_step counts those uses; the reactions read it).
   Only the moves in pds_rules are counted, once per move and not once per hit, and the versions of one move share a
   count through their group. Hyper combos are never counted.

   The count is kept on the victim, like dm_hit_cnt: pds_key and pds_cnt, a slot for each flagged move the combo has
   used, cleared by combo_reset. The attacking work (the fighter, or its shot) remembers which move it last counted and
   on whom (pds_at_key, pds_at_vict), so the later hits of the same move are the same use; a fighter's new action
   clears that (pl_pds_move_start), and a new shot is a cleared work.

   Entry points: pl_pds_combo_reset (combo_reset), pl_pds_move_start (act_st_set), pl_pds_on_hit (pl_damage, for a hit
   that was not guarded) and pl_pds_dmg (dm_calc). */
#include "player.h"
#include "pl_pds.h"
#include "pl03_mirror.h"
#include "pl05_def.h"
#include "pl12_def.h"
#include "pl29_def.h"
#include "pl2d_def.h"
#include "pl2f_def.h"
#include "pl31_def.h"
#include "pl32_def.h"

typedef struct PDS_RULE {
	Uint8 pl_type;
	Uint8 atck_no;		/* the hit row */
	Uint8 group;		/* 1 to 255: the rows of one character with the same group are one move */
	Uint8 free_uses;	/* 0: PDS_FREE_USES */
} PDS_RULE;

/* The flagged moves. The move editor will own the region between the two marks; it ships empty, so nothing is
   counted until a move is flagged. */
static const PDS_RULE pds_rules[] = {
	/* PDS_RULES_BEGIN */
	/* PDS_RULES_END */
	{ 0xff, 0xff, 0, 0 },	/* the end; no character has this number */
} ;

/* The exempt installs (PDS_INST_..., pl_pds.h): while its fighter is in one, a flagged move of the fighter's or of its
   shots loses no property past its free uses. The uses are still counted and each repeat still deals less, so the
   steps come at once when the install ends; the damage floor still frees the opponent. The move editor will own the
   region between the two marks. Hayato's is the user's example of 2026-12-14. */
static const Uint8 pds_exempt_installs[] = {
	/* PDS_INSTALLS_BEGIN */
	PDS_INST_HAYATO_FIELD,
	/* PDS_INSTALLS_END */
	0,	/* the end */
} ;

#ifdef HOST_PORT
/* MVC2_PDS_TEST=1: Ryu's six standing normals are one flagged move and Ken's 5HK (a wall bounce) another, for a test
   run; MVC2_PDS_TEST_STEP1, _STEP2 and _STEP4 add 1, 2 and 4 to the step of every flagged hit, so a test reaches a
   step with one use. MVC2_PDS_TRACE=1: a line in mvc2.log for every hit of a flagged move. */
static const PDS_RULE pds_test_rules[] = {
	{ PL_RYU, ATCK_STAND_LP, 1, 0 }, { PL_RYU, ATCK_STAND_LP + 1, 1, 0 }, { PL_RYU, ATCK_STAND_LP + 2, 1, 0 },
	{ PL_RYU, ATCK_STAND_LP + 3, 1, 0 }, { PL_RYU, ATCK_STAND_LP + 4, 1, 0 }, { PL_RYU, ATCK_STAND_LP + 5, 1, 0 },
	{ PL_KEN, ATCK_STAND_HK, 1, 0 },
	{ PL_MORRIGAN, ATCK_STAND_LP, 1, 0 },	/* with MVC2_PDS_TEST her Mirror Image is an exempt install (MVC2_MIRROR_TEST=1 starts her in it) */
	{ 0xff, 0xff, 0, 0 },
} ;
static const Uint8 pds_test_exempt_installs[] = { PDS_INST_MORRIGAN_MIRROR, 0 } ;

static int pds_env( int *cache, const char *name )
{
	if( *cache < 0 ) *cache = host_env_on( name ) ;
	return *cache ;
}
static int env_test = -1, env_trace = -1, env_step1 = -1, env_step2 = -1, env_step4 = -1, env_floor = -1 ;
#define	PDS_TEST	pds_env( &env_test, "MVC2_PDS_TEST" )
#define	PDS_TRACE	pds_env( &env_trace, "MVC2_PDS_TRACE" )
#define	PDS_TEST_FLOOR	( PDS_TEST && pds_env( &env_floor, "MVC2_PDS_TEST_FLOOR" ) )	/* every flagged hit is as one under the damage floor */
#define	PDS_TEST_STEP	( PDS_TEST ? pds_env( &env_step1, "MVC2_PDS_TEST_STEP1" ) + pds_env( &env_step2, "MVC2_PDS_TEST_STEP2" ) * 2 + pds_env( &env_step4, "MVC2_PDS_TEST_STEP4" ) * 4 : 0 )
#else
#define	PDS_TEST_STEP	0
#define	PDS_TEST_FLOOR	0
#define	PDS_TEST	0
#define	PDS_TRACE	0
#endif

static const PDS_RULE *pds_rule_find( Uint8 pl_type, Uint8 atck_no )
{
	const PDS_RULE *r ;

#ifdef HOST_PORT
	if( PDS_TEST ){
		for( r = pds_test_rules ; r->pl_type != 0xff ; r ++ ){
			if( r->pl_type == pl_type && r->atck_no == atck_no ) return r ;
		}
	}
#endif
	for( r = pds_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type == pl_type && r->atck_no == atck_no ) return r ;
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
/*			The combo on dm_w is over: its counts are cleared	*/
/****************************************************************/
void pl_pds_combo_reset( PLAYER_WORK *dm_w )
{
	int i ;

	for( i = 0 ; i < PDS_SLOTS ; i ++ ){
		dm_w->pds_key[i] = 0 ;
		dm_w->pds_cnt[i] = 0 ;
		dm_w->pds_lost[i] = 0 ;
	}
	dm_w->pds_slot = 0 ;
	dm_w->pds_pct = 0 ;
	dm_w->pds_step = 0 ;
	dm_w->pds_strip = 0 ;
}

/****************************************************************/
/*			at_w starts a new action: its next flagged hit is	*/
/*			a new use											*/
/****************************************************************/
void pl_pds_move_start( PLAYER_WORK *at_w )
{
	at_w->pds_at_key = 0 ;
	at_w->pds_at_vict = 0 ;
}

/****************************************************************/
/*			A hit of at_w's (the fighter or its shot) on dm_w	*/
/*			that was not guarded. Counts the use and leaves on	*/
/*			dm_w this hit's damage percent (pds_pct, 0 when the	*/
/*			move is not flagged) and its steps past the free	*/
/*			uses (pds_step)										*/
/****************************************************************/
void pl_pds_on_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, const HIT_DATA *hd )
{
	const PDS_RULE *r ;
	Uint16 key ;
	Uint8 bit, free_uses ;
	int i, slot, n, pct, inst = 0 ;
	Float f ;

	dm_w->pds_pct = 0 ;
	dm_w->pds_step = 0 ;
	dm_w->pds_slot = 0 ;
	if( dm_w->work_no >= 6 || ( hd->atck_kind & A_HYPER ) ) return ;
	if( !( r = pds_rule_find( at_w->pl_type, ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ) ) || !r->group ) return ;
	key = ( Uint16 )( ( at_w->pl_type << 8 ) | r->group ) ;
	slot = -1 ;
	for( i = 0 ; i < PDS_SLOTS ; i ++ ){
		if( dm_w->pds_key[i] == key ){ slot = i ; break ; }
		if( slot < 0 && !dm_w->pds_key[i] ) slot = i ;
	}
	if( slot < 0 ) return ;	/* more flagged moves in one combo than slots: this one is not followed */
	dm_w->pds_key[slot] = key ;
	bit = ( Uint8 )( 1 << dm_w->work_no ) ;
	if( at_w->pds_at_key != key ){
		at_w->pds_at_key = key ;
		at_w->pds_at_vict = 0 ;
	}
	if( !( at_w->pds_at_vict & bit ) ){
		at_w->pds_at_vict |= bit ;
		if( dm_w->pds_cnt[slot] < 255 ) dm_w->pds_cnt[slot] ++ ;
	}
	n = dm_w->pds_cnt[slot] ;
	f = 100.0f ;
	for( i = 1 ; i < n && f >= 1.0f ; i ++ ) f = f * PDS_DMG_PCT / 100.0f ;
	pct = f < 1.0f ? 1 : ( int )f ;
	dm_w->pds_pct = ( Uint8 )pct ;
	free_uses = r->free_uses ? r->free_uses : PDS_FREE_USES ;
	dm_w->pds_step = ( Uint8 )( ( n > free_uses ? n - free_uses : 0 ) + PDS_TEST_STEP ) ;
	/* an exempt install of the fighter behind the hit (its own, or its shot's): the use is counted, no step is taken */
	if( dm_w->pds_step && ( inst = pds_exempt_install( &pl_work[at_w->work_no] ) ) ) dm_w->pds_step = 0 ;
	/* the floor (the user, 2026-12-14): a use whose damage would go under 1 percent (the 22nd at 80 percent a repeat)
	   deals the 1 percent and frees the opponent, whatever the move's own free uses: every step at once */
	if( f < 1.0f || PDS_TEST_FLOOR ) dm_w->pds_step = PDS_STEP_ALL ;
	dm_w->pds_slot = ( Uint8 )( slot + 1 ) ;
	dm_w->pds_lost[slot] = inst && !dm_w->pds_step ? PDS_LOST_EXEMPT : 0 ;	/* what a step takes is noted by pl_pds_lost_note */
#ifdef HOST_PORT
	if( PDS_TRACE ) host_log( "PDS f=%u hit p%u work=%d atck=%02x group=%u use=%d pct=%d step=%u on=%d exempt=%d", host_frame(), at_w->pl_no,
		at_w->work_no, dm_w->dm_atck_no & ATCK_NO_MASK, r->group, n, pct, dm_w->pds_step, dm_w->work_no, inst ) ;
#endif
}

/****************************************************************/
/*			pds_strip is worked out for this hit					*/
/*			(pl_bounce_on_damage_pre): kept with the hit's move	*/
/*			for the training display								*/
/****************************************************************/
void pl_pds_lost_note( PLAYER_WORK *dm_w )
{
	if( dm_w->pds_slot && dm_w->pds_strip ) dm_w->pds_lost[dm_w->pds_slot - 1] = dm_w->pds_strip ;
}

/****************************************************************/
/*			The flagged move in a slot of the combo on dm_w, for	*/
/*			the training display. 0 when the slot is empty		*/
/****************************************************************/
int pl_pds_slot_get( const PLAYER_WORK *dm_w, int slot, PDS_SLOT_INFO *out )
{
	const PDS_RULE *r, *found = 0 ;
	Uint16 key ;
	Float f = 100.0f ;
	int i ;

	if( slot < 0 || slot >= PDS_SLOTS || !( key = dm_w->pds_key[slot] ) ) return 0 ;
	out->pl_type = ( Uint8 )( key >> 8 ) ;
	out->group = ( Uint8 )key ;
	out->cnt = dm_w->pds_cnt[slot] ;
	for( i = 1 ; i < out->cnt && f >= 1.0f ; i ++ ) f = f * PDS_DMG_PCT / 100.0f ;
	out->pct = ( Uint8 )( f < 1.0f ? 1 : ( int )f ) ;
	/* the free uses are those of the group's first row, as every row of a group should say the same */
#ifdef HOST_PORT
	if( PDS_TEST ) for( r = pds_test_rules ; r->pl_type != 0xff && !found ; r ++ ) if( r->pl_type == out->pl_type && r->group == out->group ) found = r ;
#endif
	for( r = pds_rules ; r->pl_type != 0xff && !found ; r ++ ) if( r->pl_type == out->pl_type && r->group == out->group ) found = r ;
	out->free_uses = found && found->free_uses ? found->free_uses : PDS_FREE_USES ;
	out->lost = dm_w->pds_lost[slot] ;
	return 1 ;
}

/****************************************************************/
/*			The hit's reaction is set. Step 4 cuts its hit stun	*/
/*			to 3/4, 1/2 and 1/4 (PDS_STUN_MASK), step 5 ends it	*/
/*			(PDS_END): a launch's time before the air recovery	*/
/*			(recover_timer, reaction 1), a push-back's hold of	*/
/*			its last frame (timer1, reaction 0). The push-back's	*/
/*			animation, which is the rest of its hit stun, is	*/
/*			stepped faster by dm_zuri_move (pl_pds_zuri_steps),	*/
/*			and dm_zuri_move and dm_buttobi_fly free the victim	*/
/*			at once at step 5									*/
/****************************************************************/
void pl_pds_react( PLAYER_WORK *dm_w )
{
	int cut = ( dm_w->pds_strip & PDS_STUN_MASK ) >> PDS_STUN_SHIFT ;
	int left = dm_w->pds_strip & PDS_END ? 0 : 4 - cut ;

	dm_w->pds_tick = 0 ;
	if( left < 4 ){
		if( dm_w->dm_no == 0 ) dm_w->timer1 = ( Sint16 )( dm_w->timer1 * left / 4 ) ;
		else if( dm_w->dm_no == 1 ) dm_w->recover_timer = ( Sint8 )( dm_w->recover_timer * left / 4 ) ;
	}
#ifdef HOST_PORT
	if( PDS_TRACE && dm_w->pds_step ) host_log( "PDS f=%u react on=%d step=%u strip=%02x dm_no=%d stance=%d recover_ng=%d ukemi=%d recover_timer=%d hold=%d", host_frame(),
		dm_w->work_no, dm_w->pds_step, dm_w->pds_strip, dm_w->dm_no, dm_w->pl_stance, dm_w->recover_ng_flag, dm_w->ukemi_flag, dm_w->recover_timer, dm_w->timer1 ) ;
#endif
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
