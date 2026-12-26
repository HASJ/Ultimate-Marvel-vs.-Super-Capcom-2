/* The player's shared acts: the returns to standing and jumping that every character's moves end
   in, the checks that start a walk, a jump or an attack from them, throws, landing and act_st_set. */
#include "player.h"
#include "pl_rule.h"
#include "pl_hop.h"
#include "pl_tag.h"
#include "pl_bounce.h"
#include "pl_char.h"
#include "pl_color_old.h"
#include "pl_act.h"
#include "pl_pds.h"
#include "pl_mod.h"
#include "pl_punish.h"
#include "pl_unfly.h"
#include "pl1e_def.h"

static void jump_ret_set( PLAYER_WORK *pl_w );
static void atck_type_set( PLAYER_WORK *pl_w );
static Uint8 jump_atck_ck( PLAYER_WORK *pl_w );
static Uint8 jump_guard_ck( PLAYER_WORK *pl_w );
static void nml_atck_set( PLAYER_WORK *pl_w );
static Uint8 nml_stance_pred( const PLAYER_WORK *pl_w );
static Uint8 nml_dir_cls( const PLAYER_WORK *pl_w, Uint16 bit );
static Uint8 nml_id( Uint8 stance, Uint8 pk, Sint8 lv, Uint8 dircls );
static Uint8 nml_used_ck( const PLAYER_WORK *pl_w, Uint8 id );
static void nml_used_set( PLAYER_WORK *pl_w, Uint8 id );
static Sint8 chain_step( const Sint8 *chain, Uint16 sw, Uint16 *bit );
static Sint8 rbeat_level( const PLAYER_WORK *pl_w, Uint16 bit );
static void rbeat_mark( PLAYER_WORK *pl_w, Uint8 st, Sint8 no, Uint8 dc, Uint8 pct, Uint8 beat );
static Uint8 rbeat_air_ck( const PLAYER_WORK *pl_w );
/* On trial (bead mvc2-naomi-dc-ntd): in a reverse-beat string, a press that gives a normal already used is dropped
   and the next button pressed with it is tried (HK, then HP, LK, LP). A press made during a hit's freeze is held in
   pl_stop_now until the next normal starts, so without the drop a used one is refused on every frame and blocks the
   cancel the player wanted. 0 turns it off: the first used press refuses the cancel, as before. */
#define RBEAT_DROP_USED		1
#define RB_STEP		0x80	/* in rb_no: the normal under way is a chain step (chain_step) */
#define FULL_HITS	3		/* the hits at 100% after a chain is left (pl_chain_leave_ck) */
#ifdef HOST_PORT
static void rbeat_refuse_log( const PLAYER_WORK *pl_w, const char *why, Uint16 keys );
#endif
static Uint8 pl_air_guard_req_ck( PLAYER_WORK *pl_w );
static Uint8 em_atck_out_ck( Uint8 pl_no );
Uint8 pl_guard_req_ck( PLAYER_WORK *pl_w );
Uint8 pl_guard_req_now_ck( PLAYER_WORK *pl_w );
Uint8 pl_guard_ok( PLAYER_WORK *pl_w );
Uint8 pl_nml_atck_ck( PLAYER_WORK *pl_w );
void pl_sp_catch_no_set( PLAYER_WORK *pl_w, PLAYER_WORK *em_w, Uint8 no );
Uint8 pl_guard_dir_ck( PLAYER_WORK *pl_w );
Uint8 pl_crouch_now_ck( PLAYER_WORK *pl_w );
int pl_crouch_end_ck( PLAYER_WORK *pl_w );
Uint8 pl_fall_ck( PLAYER_WORK *pl_w );
int pl_stand_ck( PLAYER_WORK *pl_w );
void pl_change_in_set( PLAYER_WORK *pl_w );
void pl_change_in_set2( PLAYER_WORK *pl_w );
void pl_assist_in_set( PLAYER_WORK *pl_w );

/* tables by character, kept with the character data */
extern Uint16 cmd_atck_sw_tbl[];		/* the buttons of its down-forward attack */
extern Sint16 change_in_ofs_tbl[][3];	/* how far in a partner lands, by pl_personal */
extern Sint16 brake_acc_tbl[];		/* the ground brake on acc.x */

extern void pl_tlocal_init( PLAYER_WORK *pl_w );

/****************************************************************/
/*			Back to standing, or on into whatever the stick		*/
/*			and buttons start									*/
/****************************************************************/
void pl_stand_ret( PLAYER_WORK *pl_w )
{
	pl_w->disp_flag = 1 ;
	if( pl_w->pl_stance != STANCE_AIR && pl_w->pos.y > pl_w->ground_y ){
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->acc.y = -DOT_Y( 0.375f ) ;
	}
	if( pl_w->fly_flag ){
		pl_act_set( pl_w, N_FLY ) ;
		return ;
	}
	pl_w->disp_dir = pl_w->pl_dir ;
	if( pl_turn_ck( pl_w ) ) return ;
	if( pl_guard_req_ck( pl_w ) ) return ;
	if( pl_w->pl_stance != STANCE_AIR && pl_w->pl_sw_new & KEY_UP ){
		pl_act_set( pl_w, N_JUMP ) ;
		return ;
	}
	if( pl_w->pl_stance == STANCE_CROUCH ){
		if( pl_w->pl_sw_new & KEY_DOWN ) pl_act_set( pl_w, N_CROUCHING ) ;
		else pl_act_set( pl_w, N_STAND_UP ) ;
		return ;
	}
	if( pl_w->pl_stance == STANCE_STAND && pl_w->pl_sw_new & KEY_DOWN ){
		pl_act_set( pl_w, N_CROUCH ) ;
		return ;
	}
	if( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) ){
		pl_act_set( pl_w, N_WALK ) ;
		return ;
	}
	if( pl_w->pl_sw_new & ( KEY_HP | KEY_HK ) ){
		if( pl_cmd_atck_ck( pl_w ) ) return ;
	}
	if( pl_w->pl_sw_new & KEY_ATCK ){
		if( pl_nml_atck_ck( pl_w ) ) return ;
	}
	pl_act_set( pl_w, N_STAND ) ;
}

/****************************************************************/
/*			Back into a jump's fall								*/
/****************************************************************/
void pl_jump_ret( PLAYER_WORK *pl_w )
{
	pl_dir_set( pl_w ) ;
	pl_jump_ret2( pl_w ) ;
}

/****************************************************************/
/*			The same, keeping the way the player faces			*/
/****************************************************************/
void pl_jump_ret2( PLAYER_WORK *pl_w )
{
	pl_w->disp_flag = 1 ;
	if( pl_w->fly_flag ) pl_act_set( pl_w, N_FLY ) ;
	else if( pl_w->sjump_flag ) pl_sjump_ret( pl_w ) ;
	else {
		act_st_set( pl_w, N_JUMP_AIR ) ;
		pl_w->routine_2 = 1 ;
		jump_ret_set( pl_w ) ;
	}
}

/****************************************************************/
/*			Back into a super jump's fall						*/
/****************************************************************/
void pl_sjump_ret( PLAYER_WORK *pl_w )
{
	act_st_set( pl_w, N_SJUMP_AIR ) ;
	pl_w->routine_2 = 1 ;
	pl_w->sjump_flag = pl_w->spd.y > 0.0f ? 1 : 2 ;
	jump_ret_set( pl_w ) ;
}

/*==============================================================*/
/*			In the air, falling, in the jump pose for			*/
/*			jump_dir											*/
/*==============================================================*/
static void jump_ret_set( PLAYER_WORK *pl_w )
{
	pl_w->rot[2] = 0 ;	/* upright: a grip can leave him turned, and nothing else clears it before the landing (pl_act_set) */
	pl_w->rot_ofs_y = 0 ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->acc.y = -DOT_Y( 0.375f ) ;
	pl_w->routine_1 = PL_NORM ;
	if( pl_w->jump_dir < 0 ) pl_w->char_no.b.no = 9 ;
	else if( pl_w->jump_dir == 1 ) pl_w->char_no.b.no = 11 ;
	else pl_w->char_no.b.no = 10 ;
	pl_w->jump_dir = -1 ;
	pl_char_set( pl_w, Char_Jump, pl_w->char_no.b.no ) ;
	if( pl_w->old_act_st == N_AIR_DASH ) pl_guard_req_ck( pl_w ) ;
}

/****************************************************************/
/*			Stop dead, and back to standing						*/
/****************************************************************/
void pl_stop_stand_ret( PLAYER_WORK *pl_w )
{
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_stand_ret( pl_w ) ;
}

/****************************************************************/
/*			A walk, if the stick is held back or forward		*/
/****************************************************************/
int pl_walk_ck( PLAYER_WORK *pl_w, int now )
{
	Uint16 sw ;

	sw = now ? pl_w->pl_now_lvbt : pl_w->pl_new_lvbt ;
	if( !( sw & ( KEY_FORWARD | KEY_BACK ) ) ) return 0 ;
	pl_act_set( pl_w, N_WALK ) ;
	return 1 ;
}

/****************************************************************/
/*			A normal attack, if a button was pressed			*/
/****************************************************************/
Uint8 pl_nml_atck_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw, bit ;
	Sint8 no ;
	Sint8 *tbl, *chain ;
	PLAYER_WORK *em ;
	Uint8 rule_src, air_src, id, st, dc, rb_pct = 0, rb_beat = 0, rb_from = 0, rb_air = 0 ;

	if( pl_w->auto_guard_timer || pl_w->atck_ng_timer ) return 0 ;
	combo_reset( pl_w ) ;
	if( pl_w->pl_stance == STANCE_AIR && pl_w->pos.y < pl_w->ground_y ) return 0 ;
	sw = pl_w->pl_now_lvbt ;
	if( pl_w->act_st == N_NML_ATCK ) sw |= pl_w->pl_stop_now ;
	if( !( sw &= KEY_ATCK ) ) return 0 ;
	if( pl_w->act_st == N_NML_ATCK ){
		rule_src = pl_nml_rule_src_ck( pl_w ) ;
		rb_from = pl_w->nml_no ;	/* the strength of the normal being cancelled */
		rb_air = rbeat_air_ck( pl_w ) ;	/* a ground command normal that has left the ground: the press gives an air normal */
		/* reverse beat: strings without a rule, on the ground and in the air; an air normal that has landed
		   (Zangief's j.8MP) keeps its chain table, so no ground normal follows it */
		air_src = pl_w->atck_type == 1 || pl_w->atck_type == 2 ;	/* the normal under way is a jump attack */
		if( !rule_src && ( air_src ? pl_w->pl_stance == STANCE_AIR : ( pl_w->pl_stance != STANCE_AIR || rb_air ) ) ) rb_pct = pl_rbeat_pct( pl_w ) ;
		if( rb_pct ) rb_from = pl_w->rb_no & ~RB_STEP ;	/* as the normal started: Guile's back LK and HK rewrite nml_no */
		chain = pl_chain_on( pl_w ) ? pl_w->chain_tbl : 0 ;	/* chain_off_rules (pl_com.c): a character with its chains off never uses chain_tbl */
		if( !rule_src && !rb_pct && !chain ) return 0 ;
		/* a command normal in a reverse-beat string ignores its no-cancel frames (rb_cmd); it still needs a hit or a block */
		if( ( pl_w->cg_atck_flag & CG_ATCK_NG && !( rb_pct && pl_w->rb_cmd ) ) || !pl_w->hit_flag ){
#ifdef HOST_PORT
			if( rb_pct ) rbeat_refuse_log( pl_w, ( pl_w->cg_atck_flag & CG_ATCK_NG && !pl_w->rb_cmd ) ? "no_cancel" : "no_hit", sw ) ;
#endif
			return 0 ;
		}
		if( pl_w->pl_type == PL_AKUMA && pl_w->atck_no == pl1e_at_fwd_hk && pl_w->fwd_hk_cancel_used && pl_w->combo_cnt ) return 0 ;
		if( sw & KEY_LP ) bit = KEY_LP ;
		if( sw & KEY_LK ) bit = KEY_LK ;
		if( sw & KEY_HP ) bit = KEY_HP ;
		if( sw & KEY_HK ) bit = KEY_HK ;
		if( rule_src ){	/* a normal-cancel rule (pl_com.c): the source's whitelist replaces its chain_tbl */
			no = pl_nml_rule_level( pl_w, nml_stance_pred( pl_w ), ( bit & KEY_PUNCH ) ? 0 : 1, ( bit & KEY_LIGHT ) ? 0 : 1, nml_dir_cls( pl_w, bit ) ) ;
			if( no < 0 ) return 0 ;
			if( nml_used_ck( pl_w, nml_id( nml_stance_pred( pl_w ), ( bit & KEY_PUNCH ) ? 0 : 1, no, nml_dir_cls( pl_w, bit ) ) ) ) return 0 ;
		} else if( rb_pct ){	/* reverse beat: the next step of the character's own chain, else any normal not yet in the string */
			no = rb_air ? -1 : chain_step( chain, sw, &bit ) ;	/* out of a hop: the hop's chain table is the ground's */
			while( no < 0 && ( no = rbeat_level( pl_w, bit ) ) < 0 ){
#ifdef HOST_PORT
				rbeat_refuse_log( pl_w, "used", bit ) ;
#endif
				if( !RBEAT_DROP_USED ) return 0 ;
				/* the press is dropped, and the next button pressed is tried */
				pl_w->pl_stop_now &= ~bit ;
				if( !( sw &= ~bit ) ) return 0 ;
				bit = ( sw & KEY_HK ) ? KEY_HK : ( sw & KEY_HP ) ? KEY_HP : ( sw & KEY_LK ) ? KEY_LK : KEY_LP ;
			}
			rb_beat = ( Uint8 )( no < rb_from && !( pl_w->hit_flag & HR_GUARD ) ) ;	/* never for a chain step (no 3 and up) */
			if( rb_air ){	/* the hop becomes a jump, and the normal a jump attack (atck_type_set) */
				pl_w->pl_stance = STANCE_STAND ;
				pl_air_set( pl_w ) ;
				rb_pct = pl_rbeat_pct( pl_w ) ;	/* its air normal: the jump's chain gives the percent */
			}
		} else {
			tbl = chain ;
			if( bit == KEY_LP ) no = tbl[0] ;
			if( bit == KEY_LK ) no = tbl[2] ;
			if( bit == KEY_HP ) no = tbl[1] ;
			if( bit == KEY_HK ) no = tbl[3] ;
			if( no == -1 ) return 0 ;
		}
		/* nml_from_rules (pl_com.c): a target with from-rows takes a cancel only from a listed source; a chain step is no target */
		if( no <= 2 && !pl_nml_from_ck( pl_w, nml_stance_pred( pl_w ), ( bit & KEY_PUNCH ) ? 0 : 1, ( Uint8 )no, nml_dir_cls( pl_w, bit ) ) ){
#ifdef HOST_PORT
			rbeat_refuse_log( pl_w, "from", bit ) ;
#endif
			return 0 ;
		}
		if( pl_w->hit_flag ){ }
		pl_w->jump_atk_cnt |= JATK_ONE ;
	} else {
		if( sw & KEY_LP ){ no = 0 ; bit = KEY_LP ; }
		if( sw & KEY_LK ){ no = 0 ; bit = KEY_LK ; }
		if( sw & KEY_HP ){ no = 2 ; bit = KEY_HP ; }
		if( sw & KEY_HK ){ no = 2 ; bit = KEY_HK ; }
	}
	if( !jump_atck_ck( pl_w ) ) return 0 ;
	if( pl_w->act_st == N_NML_ATCK && pl_w->pl_type == PL_AKUMA && pl_w->atck_no == pl1e_at_fwd_hk && pl_w->combo_cnt ) pl_w->fwd_hk_cancel_used = 1 ;
	pl_w->nml_no = no ;
	pl_w->atck_lever = pl_w->pl_sw_new & KEY_LEVER ;
	if( bit & KEY_PUNCH ) pl_w->atck_pk = 0 ;
	else pl_w->atck_pk = 1 ;
	if( bit & KEY_LIGHT ) pl_w->atck_level = 0 ;
	else pl_w->atck_level = 1 ;
	if( pl_w->act_st != N_DASH && pl_w->act_st != N_BACK_DASH && !pl_w->speed_up_flag ){
		if( em = pl_tbl_catch_ck( pl_w ) ){
			pl_catch_set( pl_w, em ) ;
			return 1 ;
		}
	}
	atck_type_set( pl_w ) ;
	st = pl_w->pl_stance ;	/* where the normal starts: an air normal may land in its atck_set (Zangief's j.8MP) */
	dc = nml_dir_cls( pl_w, bit ) ;
	id = nml_id( st, pl_w->atck_pk, no, dc ) ;
	if( pl_w->pl_stance != STANCE_AIR || pl_w->pl_stance == STANCE_AIR && pl_w->sjump_flag ) pl_dir_set( pl_w ) ;
	pl_w->nml_chained = pl_w->act_st == N_NML_ATCK ; nml_atck_set( pl_w ) ;	/* nml_chained: the act before this normal is a normal, so it is a chain (or a rule's cancel) */
	if( no <= 2 ) nml_used_set( pl_w, id ) ;	/* a chain step (chain_step) has no id */
	pl_w->rb_no = ( Uint8 )( no <= 2 ? no : RB_STEP | ( pl_w->atck_level ? 2 : 0 ) ) ;	/* a chain step is as strong as its button */
	pl_w->rb_cmd = 0 ;
	if( no <= 2 && pl_rbeat_pct( pl_w ) ){
		/* a listed input that gave the character's own move, not the plain normal (Hayato's 4HP after a light gives 5HP);
		   in the air, the move's atck_no names it (a dive too low gives the plain normal) */
		if( st != STANCE_AIR ){
			pl_w->rb_cmd = pl_rbeat_cmd_ck( pl_w, st, pl_w->atck_pk, ( Uint8 )no, dc )
				&& ( pl_w->atck_no & ATCK_NO_MASK ) != ( st * 2 + pl_w->atck_pk ) * 3 + no ;
		} else pl_w->rb_cmd = pl_rbeat_cmd_atck_key( pl_w, pl_w->atck_pk, ( Uint8 )no, pl_w->atck_no & ATCK_NO_MASK ) != 0 ;
		rbeat_mark( pl_w, st, no, dc, rb_pct, rb_beat ) ;
	}
#ifdef HOST_PORT
	{	/* MVC2_RBEAT_TRACE=1: every normal started, and from what strength when it cancelled one */
		if( host_env_on( "MVC2_RBEAT_TRACE" ) ) host_log( "RBEAT f=%u p%u start char=%02x atck=%02x stance=%u pk=%u lv=%d from=%d chained=%u beat=%u pen=%u combo=%d used=%08x%08x%08x",
			host_frame(), pl_w->pl_no, pl_w->pl_type, pl_w->atck_no & ATCK_NO_MASK, pl_w->pl_stance, pl_w->atck_pk, no, pl_w->nml_chained ? rb_from : -1,
			pl_w->nml_chained, rb_beat, pl_w->target_w ? pl_w->target_w->rb_pen : 0, pl_w->combo_cnt, pl_w->nml_used[2], pl_w->nml_used[1], pl_w->nml_used[0] ) ;
	}
#endif
	return 1 ;
}

/*==============================================================*/
/*			Reverse beat (pl_rbeat_pct, pl_com.c)				*/
/*==============================================================*/
/* The next step of a chain of the character's own: a chain table's level above the heavy (Hayato's Plasma Combos, 3 to
   12). Of the buttons pressed, the first in HK, HP, LK, LP order that gives one: its level, with the button in *bit; -1 if
   none does. A step comes before any reverse beat and is none, so it brings no damage penalty. It marks nothing in
   nml_used and needs no mark: each such chain starts at a command normal (4LP, 4HP), used once a string, and its tables
   never lead back to a step already made. */
static Sint8 chain_step( const Sint8 *chain, Uint16 sw, Uint16 *bit )
{
	if( !chain ) return -1 ;
	if( sw & KEY_HK && chain[3] > 2 ){ *bit = KEY_HK ; return chain[3] ; }
	if( sw & KEY_HP && chain[1] > 2 ){ *bit = KEY_HP ; return chain[1] ; }
	if( sw & KEY_LK && chain[2] > 2 ){ *bit = KEY_LK ; return chain[2] ; }
	if( sw & KEY_LP && chain[0] > 2 ){ *bit = KEY_LP ; return chain[0] ; }
	return -1 ;
}

/****************************************************************/
/*			pl_w starts the act (act_st_set; a normal's nml_no	*/
/*			is already the new one). Out of a chain step		*/
/*			(chain_step) into any attack but the next step, the	*/
/*			next FULL_HITS hits of his in the combo do 100%		*/
/*			(pl_full_hit_ck), once a combo						*/
/****************************************************************/
void pl_chain_leave_ck( PLAYER_WORK *pl_w, Uint8 act )
{
	PLAYER_WORK *em = pl_w->target_w ;

	if( pl_w->old_act_st != N_NML_ATCK || !( pl_w->rb_no & RB_STEP ) ) return ;
	if( act == N_NML_ATCK ? pl_w->nml_no > 2 : act != N_SPECIAL && act != N_SUPER && act != N_CMD_ATCK ) return ;
	if( em && em->dm_hit_cnt && !em->full_hits ) em->full_hits = pl_w->work_no << 4 | ( FULL_HITS + 1 ) ;
}

/****************************************************************/
/*			Whether at_w's next hit on dm_w is one of those:	*/
/*			dm_calc (pl_dmg.c) then leaves out the combo's		*/
/*			scaling and the reverse beat's penalty, and counts	*/
/*			it. At 1 they are used up until the combo ends		*/
/****************************************************************/
int pl_full_hit_ck( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	return ( dm_w->full_hits & 0x0f ) > 1 && dm_w->full_hits >> 4 == at_w->work_no ;
}

/* The strength a press that is no chain step (chain_step) gives in a reverse-beat string, -1 if that normal is used.
   A heavy button gives the heavy. A light button gives what the chain table gives when it gives something, so every
   chain of the game stays as it was; otherwise the medium once a light of that kind (punch or kick, any
   ground stance on the ground, the air in the air) is in the string, else the light, as the game makes a
   medium from a repeated light. If that one is used, the other of the two. */
static Sint8 rbeat_level( const PLAYER_WORK *pl_w, Uint16 bit )
{
	Uint8 st = nml_stance_pred( pl_w ), pk = ( bit & KEY_PUNCH ) ? 0 : 1, dc = nml_dir_cls( pl_w, bit ), s, d ;
	Sint8 lv = 2 ;

	if( bit & KEY_LIGHT ){
		lv = ( pl_w->chain_tbl && pl_chain_on( pl_w ) ) ? pl_w->chain_tbl[( bit == KEY_LP ) ? 0 : 2] : -1 ;
		if( rbeat_air_ck( pl_w ) ) lv = -1 ;	/* out of a hop: the hop's chain table is the ground's */
		if( lv < 0 || lv > 1 ){
			lv = 0 ;
			for( s = ( st == STANCE_AIR ? STANCE_AIR : STANCE_STAND ) ; s <= ( st == STANCE_AIR ? STANCE_AIR : STANCE_CROUCH ) ; s ++ ){
				for( d = 0 ; d < ( st == STANCE_AIR ? 5 : 3 ) ; d ++ ) if( nml_used_ck( pl_w, nml_id( s, pk, 0, d ) ) ) lv = 1 ;
			}
		}
		if( nml_used_ck( pl_w, nml_id( st, pk, lv, dc ) ) ) lv = 1 - lv ;
	}
	if( nml_used_ck( pl_w, nml_id( st, pk, lv, dc ) ) ) return -1 ;
	return lv ;
}

#ifdef HOST_PORT
/* MVC2_RBEAT_TRACE=1: a press a reverse-beat string refused, and why: no_cancel (the move's frame forbids a
   cancel, CG_ATCK_NG), no_hit (it has not hit or been blocked yet) or used (that normal is in the string); and on
   any cancel path, from (the target has from-rows in nml_from_rules, pl_com.c, and none lists this source); keys: the
   buttons (KEY_ bits) of the press refused, all of them for no_cancel and no_hit, the one tried for used and from */
static void rbeat_refuse_log( const PLAYER_WORK *pl_w, const char *why, Uint16 keys )
{
	if( host_env_on( "MVC2_RBEAT_TRACE" ) ) host_log( "RBEAT f=%u p%u refuse char=%02x atck=%02x why=%s keys=%03x held=%03x", host_frame(), pl_w->pl_no, pl_w->pl_type, pl_w->atck_no & ATCK_NO_MASK, why, keys & KEY_ATCK, pl_w->pl_stop_now & KEY_ATCK ) ;
}
#endif

/* After a normal of a reverse-beat character has started in stance st with stick class dc: a plain
   normal is the same move whatever the stick (forward, back or neither on the ground, and up or down
   too in the air), so every class is marked used, except a class in which the character has a command
   normal of its own (pl_rbeat_cmd_ck, pl_com.c: Strider's 3HK, Ryu's j.8HK), so that one can still
   follow; a command normal marks its own inputs only, so the plain one can follow it. On the ground a
   plain normal is the one whose atck_no is the plain number; in the air many plain normals have numbers
   of their own (Ryu's j.MP), so there it is any normal that is not a command normal (rb_cmd). A cancel
   into a lighter normal on hit (rb_beat) gives the fighter in the combo the penalty, which dm_calc
   (pl_dmg.c) applies to every later hit of the combo. */
static void rbeat_mark( PLAYER_WORK *pl_w, Uint8 st, Sint8 no, Uint8 dc, Uint8 pct, Uint8 beat )
{
	PLAYER_WORK *em = pl_w->target_w ;
	Uint8 d, s, pk, key ;
	Sint8 lv ;

	if( st == STANCE_AIR ? !pl_w->rb_cmd : ( pl_w->atck_no & ATCK_NO_MASK ) == ( st * 2 + pl_w->atck_pk ) * 3 + no ){
		for( d = 0 ; d < ( st == STANCE_AIR ? 5 : 3 ) ; d ++ ){
			if( !pl_rbeat_cmd_ck( pl_w, st, pl_w->atck_pk, ( Uint8 )no, d ) ) nml_used_set( pl_w, nml_id( st, pl_w->atck_pk, no, d ) ) ;
		}
	} else if( pl_w->rb_cmd && ( key = ( st == STANCE_AIR ? pl_rbeat_cmd_atck_key( pl_w, pl_w->atck_pk, ( Uint8 )no, pl_w->atck_no & ATCK_NO_MASK )
		: pl_rbeat_cmd_key( pl_w, st, pl_w->atck_pk, ( Uint8 )no, dc ) ) ) != 0 ){
		/* a command normal: every input that gives the same move is used with it (B.B. Hood's 6HP and 4HP; rows of
		   one grp: Anakaris's j.2K with any kick) */
		for( s = STANCE_STAND ; s <= STANCE_AIR ; s ++ ){
			for( pk = 0 ; pk < 2 ; pk ++ ){
				for( lv = 0 ; lv < 3 ; lv ++ ){
					for( d = 0 ; d < 5 ; d ++ ) if( pl_rbeat_cmd_key( pl_w, s, pk, ( Uint8 )lv, d ) == key ) nml_used_set( pl_w, nml_id( s, pk, lv, d ) ) ;
				}
			}
		}
	}
	if( beat && em && em->dm_hit_cnt ) em->rb_pen = pct ;
}

/* 1 while a ground command normal of a reverse-beat string (rb_cmd) has left the ground: Guile's 4HK puts him in
   STANCE_AIR at the ground's height, his 4LK rises and falls in STANCE_STAND. A press then gives an air normal.
   Not an air command normal (rb_cmd in a jump attack, atck_type 1 or 2): that one is in the air already. */
static Uint8 rbeat_air_ck( const PLAYER_WORK *pl_w )
{
	return pl_w->act_st == N_NML_ATCK && pl_w->rb_cmd && pl_w->atck_type != 1 && pl_w->atck_type != 2
		&& ( pl_w->pl_stance == STANCE_AIR || pl_w->pos.y > pl_w->ground_y ) ;
}

/*==============================================================*/
/*			The string of normals: which ones have been used	*/
/*==============================================================*/
/* A normal is named by the input that starts it, not by atck_no: stance, P or K, strength (0 L, 1 M,
   2 H) and the stick's direction class, so nml_id is 0 to 89 and fits the four words of nml_used.
   Every normal that starts through pl_nml_atck_ck is recorded, whether it began the string, was a
   chain or came from a rule; a chain step above the heavy (chain_step) has no name here. act_st_set clears the mask whenever the fighter is not staying in
   N_NML_ATCK, which is the one place a string ends, so nml_used is only ever read inside a string.
   The normal-cancel rules ask nml_used_ck before they cancel (a rule never enters a normal twice).
   A reverse-beat character (pl_rbeat_pct, pl_com.c) checks its ground and air strings here too: rbeat_level
   refuses a normal already in the mask, and rbeat_mark marks a plain normal in every stick class that
   gives it (not one of the character's command normals). */
static Uint8 nml_stance_pred( const PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance == STANCE_AIR || rbeat_air_ck( pl_w ) ) return STANCE_AIR ;
	return ( pl_w->pl_new_lvbt & KEY_DOWN ) ? STANCE_CROUCH : STANCE_STAND ;
}

/* The stick (as atck_lever will hold it): 0 neither forward nor back, 1 forward, 2 back; in the air 3 up and 4 down,
   read before forward and back (j.3HK is 4), except where the character's button bit tests forward first: there
   up-forward and down-forward are 1 (pl_rbeat_fwd_first, pl_com.c: Zangief's j.3HP gives his j.6HP) */
static Uint8 nml_dir_cls( const PLAYER_WORK *pl_w, Uint16 bit )
{
	Uint16 lv = pl_w->pl_sw_new & KEY_LEVER ;
	Uint8 pk = ( bit & KEY_PUNCH ) ? 0 : 1, heavy = ( bit & KEY_LIGHT ) ? 0 : 1 ;

	/* in the air, up and down first: most air command normals test KEY_DOWN or KEY_UP alone, so a diagonal gives them */
	if( pl_w->pl_stance == STANCE_AIR || rbeat_air_ck( pl_w ) ){
		if( lv & KEY_FORWARD && lv & ( KEY_UP | KEY_DOWN ) && pl_rbeat_fwd_first( pl_w, pk, heavy, ( lv & KEY_UP ) != 0 ) ) return 1 ;
		if( lv & KEY_UP ) return 3 ;
		if( lv & KEY_DOWN ) return 4 ;
	}
	if( lv & KEY_FORWARD ) return 1 ;
	if( lv & KEY_BACK ) return 2 ;
	return 0 ;
}

static Uint8 nml_id( Uint8 stance, Uint8 pk, Sint8 lv, Uint8 dircls )
{
	return ( Uint8 )( ( ( stance * 2 + pk ) * 3 + lv ) * 5 + dircls ) ;
}

static Uint8 nml_used_ck( const PLAYER_WORK *pl_w, Uint8 id )
{
	return ( pl_w->nml_used[id >> 5] >> ( id & 31 ) ) & 1 ;
}

static void nml_used_set( PLAYER_WORK *pl_w, Uint8 id )
{
	pl_w->nml_used[id >> 5] |= 1u << ( id & 31 ) ;
}

/*==============================================================*/
/*			The attack's kind, from where it starts				*/
/*==============================================================*/
static void atck_type_set( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance == STANCE_AIR ){
		if( !pl_w->sjump_flag ) pl_w->atck_type = 1 ;
		else pl_w->atck_type = 2 ;
	} else {
		pl_w->pos.y = pl_w->ground_y ;
		if( pl_w->pl_new_lvbt & KEY_DOWN ) pl_w->pl_stance = STANCE_CROUCH ;
		else pl_w->pl_stance = STANCE_STAND ;
		if( pl_w->act_st == N_DASH || pl_w->act_st == N_BACK_DASH ) pl_w->atck_type = 3 ;
		else pl_w->atck_type = 0 ;
	}
}

/****************************************************************/
/*			The attack done with down-forward and the			*/
/*			character's buttons									*/
/****************************************************************/
int pl_cmd_atck_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw ;

	if( pl_w->auto_guard_timer ) return 0 ;
	if( pl_w->atck_ng_timer ) return 0 ;
	combo_reset( pl_w ) ;
	if( pl_w->pl_stance == STANCE_AIR || pl_w->pl_stance == STANCE_DOWN ) return 0 ;
	if( pl_w->cg_atck_flag & CG_ATCK_ALL ) return 0 ;
	if( !( sw = pl_w->pl_now_lvbt & cmd_atck_sw_tbl[pl_w->pl_type] ) ) return 0 ;
	if( ( pl_w->pl_sw_new & KEY_LEVER ) != ( KEY_DOWN | KEY_FORWARD ) ) return 0 ;
	if( !jump_atck_ck( pl_w ) ) return 0 ;
	if( pl_w->act_st == N_NML_ATCK && pl_w->pl_type == PL_AKUMA && pl_w->atck_no == pl1e_at_fwd_hk && pl_w->combo_cnt ) pl_w->fwd_hk_cancel_used = 1 ;
	if( sw & KEY_HP ) pl_w->atck_pk = 0 ;
	else pl_w->atck_pk = 1 ;
	atck_type_set( pl_w ) ;
	pl_dir_set( pl_w ) ;
	pl_act_set( pl_w, N_CMD_ATCK ) ;
	return 1 ;
}

/****************************************************************/
/*			A jump, if the stick is held up						*/
/****************************************************************/
Uint8 pl_jump_ck( PLAYER_WORK *pl_w )
{
	if( !( pl_w->pl_new_lvbt & KEY_UP ) ) return 0 ;
	pl_act_set( pl_w, N_JUMP ) ;
	return 1 ;
}

/****************************************************************/
/*			A jump in the air, for the characters that have		*/
/*			one													*/
/****************************************************************/
int pl_air_jump_ck( PLAYER_WORK *pl_w )
{
	Uint8 max, i ;

	max = air_jump_max_tbl[pl_w->pl_type] ;
	if( !max ) max = 1 ;	/* a character with none still gets one from the code that asks directly */
	if( ( pl_w->air_jump_cnt & 0x7f ) >= max ) return 0 ;
	if( pl_w->cpu_flag ){
		if( !( pl_w->cpu_air_jump_flag & 2 ) ) return 0 ;
		pl_w->cpu_air_jump_flag &= ~2 ;
	} else {
		if( !( pl_w->air_jump_cnt & ~0x7f ) ){
			if( !( pl_w->pl_new_lvbt & KEY_UP ) ) pl_w->air_jump_cnt |= 0x80 ;
			return 0 ;
		}
		if( !( pl_w->pl_sw_new & KEY_UP ) ) return 0 ;
		pl_w->jump_dir = pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) ? ( pl_w->pl_sw_new & KEY_BACK ) >> 10 : -1 ;
	}
	if( !pl_w->jump_dir ) pl_w->char_no.b.no = 1 ;
	else if( pl_w->jump_dir == 1 ) pl_w->char_no.b.no = 2 ;
	else pl_w->char_no.b.no = 0 ;
	if( pl_w->pl_type == PL_STRIDER ) pl_w->char_no.b.no += 6 ;
	i = 1 ;
	do {
		pl_char_set2( pl_w, Char_Jump, pl_w->char_no.b.no, i ) ;
		i ++ ;
	} while( pl_w->cg_type & 15 ) ;
	pl_w->air_jump_cnt = ( pl_w->air_jump_cnt + 1 ) & 0x7f ;
	pl_w->jump_atk_cnt = JATK_ONE ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->hop_stop_cnt = 0 ;	/* a new rise: a Super Hop stop under way doesn't carry over */
	pl_w->hop_active = 0 ;	/* nor does its steering (pl_hop_steer_ck) */
	if( pl_w->sjump_flag ){
		pl_w->sjump_flag = 0 ;
		pl_air_jump_spd_set( pl_w ) ;
		pl_w->sjump_flag = 1 ;
		pl_w->acc.y = -DOT_Y( 0.375f ) ;
	} else pl_air_jump_spd_set( pl_w ) ;
	return 1 ;
}

/****************************************************************/
/*			A jump off the screen edge the player is against	*/
/****************************************************************/
Uint8 pl_wall_jump_ck( PLAYER_WORK *pl_w )
{
	if( !pl_w->wall_flag ) return 0 ;
	if( pl_w->pl_type == PL_FELICIA ){
		if( pl_w->wall_flag ^ ( pl_w->pl_now_lvbt & ( KEY_FORWARD | KEY_BACK ) ) >> 10 ) return 0 ;
	} else {
		if( ( pl_w->wall_flag | ( pl_w->pl_new_lvbt & ( KEY_FORWARD | KEY_BACK ) ) >> 10 ) != 3 ) return 0 ;
	}
	if( pl_w->jump_dash_cnt ) return 0 ;
	if( pl_w->pos.y < pl_w->ground_y + 240.0f ) return 0 ;
	if( pl_w->pos.y >= pl_w->ground_y + DOT_Y( 480.0f ) ) return 0 ;
	if( pl_w->pl_new_lvbt & KEY_UP ){
		pl_w->spd.x = 5.0f ;
		pl_w->spd.y = DOT_Y( 10.0f ) ;
		pl_w->acc.y = -DOT_Y( 0.5f ) ;
	} else {
		pl_w->spd.x = DOT_X( 5.0f ) ;
		pl_w->spd.y = DOT_Y( 6.0f ) ;
		pl_w->acc.y = -0.9375f ;
	}
	pl_w->pl_dir = ( pl_w->wall_flag >> 1 ) & 1 ;
	pl_w->disp_dir = pl_w->pl_dir ^ 1 ;
	if( pl_w->disp_dir ) pl_w->spd.x = -pl_w->spd.x ;
	pl_w->acc.x = 0.0f ;
	act_st_set( pl_w, N_WALL_JUMP ) ;
	pl_w->hop_stop_cnt = 0 ;	/* a new rise: a Super Hop stop under way doesn't carry over */
	pl_w->hop_active = 0 ;	/* nor does its steering (pl_hop_steer_ck) */
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	return 1 ;
}

static Uint8 escape_init( PLAYER_WORK *pl_w ) ;
static Uint8 escape_first_ck( PLAYER_WORK *pl_w ) ;
static Uint8 escape_wait( PLAYER_WORK *pl_w ) ;
static Uint8 escape_second_ck( PLAYER_WORK *pl_w ) ;
static Uint8 escape_delay( PLAYER_WORK *pl_w ) ;
static Uint8 escape_first( PLAYER_WORK *pl_w ) ;
static Uint8 escape_second( PLAYER_WORK *pl_w ) ;

/****************************************************************/
/*			Breaking free of a throw							*/
/****************************************************************/
Uint8 pl_catch_escape( PLAYER_WORK *pl_w )
{
	static Uint8 ( *escape_jmp[] )( PLAYER_WORK *pl_w ) = {
		escape_init, escape_first_ck, escape_wait, escape_second_ck, escape_delay, escape_first, escape_second,
	} ;

	if( pl_w->catch_w->hit_stop ) return 0 ;
	return escape_jmp[pl_w->routine_3]( pl_w ) ;
}

/*==============================================================*/
static Uint8 escape_init( PLAYER_WORK *pl_w )
{
	pl_w->escape_timer = 4 ;
	pl_w->routine_3 ++ ;
	return escape_first_ck( pl_w ) ;
}

/*--------------------------------------------------------------*/
static Uint8 escape_first_ck( PLAYER_WORK *pl_w )
{
	if( -- pl_w->escape_timer <= 0 ){
		pl_w->escape_timer = 0 ;
		pl_w->routine_3 = 2 ;
	}
	if( !( pl_w->catch_no & CATCH_ESC_NG ) ){
		if( pl_w->cpu_flag ){
			if( em_rate_ck( pl_w, 30, 2 ) ){
				pl_w->routine_3 = 4 ;
				pl_w->escape_timer = 10 ;
				return 0 ;
			} else {
				pl_w->escape_timer = 0 ;
				pl_w->routine_3 = 2 ;
			}
		}
		if( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) && pl_w->pl_sw_now & ( KEY_HP | KEY_HK ) ){
			pl_w->routine_3 = 4 ;
			pl_w->escape_timer = 10 ;
		}
	}
	return 0 ;
}

/*--------------------------------------------------------------*/
static Uint8 escape_wait( PLAYER_WORK *pl_w )
{
	if( pl_w->escape_timer ) pl_w->routine_3 ++ ;
	return 0 ;
}

/*--------------------------------------------------------------*/
static Uint8 escape_second_ck( PLAYER_WORK *pl_w )
{
	if( -- pl_w->escape_timer > 0 ){
		if( pl_w->catch_no & CATCH_ESC2_NG ) return 0 ;
		if( pl_w->cpu_flag ){
			if( em_rate_ck( pl_w, 31, 2 ) ){
				pl_w->routine_3 = 6 ;
				return escape_second( pl_w ) ;
			}
			else pl_w->escape_timer = 0 ;
		}
		if( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) && pl_w->pl_sw_now & ( KEY_HP | KEY_HK ) ){
			pl_w->routine_3 = 6 ;
			return escape_second( pl_w ) ;
		}
	}
	return 0 ;
}

/*--------------------------------------------------------------*/
static Uint8 escape_delay( PLAYER_WORK *pl_w )
{
	if( -- pl_w->escape_timer < 0 ) pl_w->routine_3 ++ ;
	return 0 ;
}

/*==============================================================*/
/*			Both players thrown clear							*/
/*==============================================================*/
static Uint8 escape_first( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em ;
	int ret ;

	nage_nuke( &pl_w->pos ) ;
	score_add( pl_w, 0, 0x700000 ) ;
	em = pl_w->catch_w ;
	pl_w->pl_dir = 0 ;
	if( em->pos.x > pl_w->pos.x ) pl_w->pl_dir = 1 ;
	pl_w->disp_dir = pl_w->pl_dir ;
	em->pl_dir = em->disp_dir = pl_w->pl_dir ^ 1 ;
	em->routine_1 = PL_NORM ;
	em->old_act_st = em->act_st ;
	em->routine_2 = 0 ;
	em->spd.x = 0.0f ;
	em->spd.y = 0.0f ;
	em->acc.x = 0.0f ;
	em->acc.y = 0.0f ;
	em->acc.y = -DOT_Y( 0.375f ) ;
	em->jump_atk_cnt = 0 ;
	pl_color_set( em, 1 ) ;
	pl_jump_ret( em ) ;
	scr_excep_clr() ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->catch_ng_timer = 4 ;
	pl_w->type = 0 ;
	ret = pl_act_set( pl_w, N_ESCAPE ) ;
	return ret ;
}

/*--------------------------------------------------------------*/
static Uint8 escape_second( PLAYER_WORK *pl_w )
{
	int ret ;

	score_add( pl_w, 0, 0x700000 ) ;
	scr_excep_clr() ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->catch_ng_timer = 4 ;
	pl_w->type = 1 ;
	ret = pl_act_set( pl_w, N_ESCAPE ) ;
	return ret ;
}

/****************************************************************/
/*			Turn to face the opponent, if it has gone past		*/
/****************************************************************/
Uint8 pl_turn_ck( PLAYER_WORK *pl_w )
{
	Float ofs ;

	ofs = -DOT_X( 14.0f ) ;
	pl_w->disp_dir = pl_w->pl_dir ;
	if( pl_w->pl_dir ) ofs = DOT_X( 14.0f ) ;
	if( pl_w->pos.x <= pl_w->target_w->pos.x + ofs && pl_w->pl_dir ) return 0 ;
	if( pl_w->pos.x > pl_w->target_w->pos.x + ofs && !pl_w->pl_dir ) return 0 ;
	if( !pl_w->pl_stance ) pl_act_set( pl_w, N_TURN ) ;
	else pl_act_set( pl_w, N_CROUCH_TURN ) ;
	return 1 ;
}

/****************************************************************/
/*			Face the opponent									*/
/****************************************************************/
void pl_dir_set( PLAYER_WORK *pl_w )
{
	Float ofs ;

	ofs = -DOT_X( 14.0f ) ;
	if( pl_w->pl_dir ) ofs = DOT_X( 14.0f ) ;
	if( pl_w->target_w->pos.x + ofs < pl_w->pos.x && pl_w->pl_dir
	 || pl_w->target_w->pos.x + ofs >= pl_w->pos.x && !pl_w->pl_dir ) pl_w->pl_dir ^= 1 ;
	pl_w->disp_dir = pl_w->pl_dir ;
}

/****************************************************************/
/*			Face the player being thrown						*/
/****************************************************************/
void pl_catch_dir_set( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em = pl_w->catch_w ;

	if( pl_w->pos.x > em->pos.x ) pl_w->pl_dir = pl_w->disp_dir = 0 ;
	else pl_w->pl_dir = pl_w->disp_dir = 1 ;
}

/****************************************************************/
/*			Face dm_at_w										*/
/****************************************************************/
void pl_at_dir_set( PLAYER_WORK *pl_w )
{
	Float ofs ;

	ofs = -DOT_X( 14.0f ) ;
	if( pl_w->pl_dir ) ofs = DOT_X( 14.0f ) ;
	if( pl_w->dm_at_w->pos.x + ofs < pl_w->pos.x && pl_w->pl_dir
	 || pl_w->dm_at_w->pos.x + ofs >= pl_w->pos.x && !pl_w->pl_dir ) pl_w->pl_dir ^= 1 ;
	pl_w->disp_dir = pl_w->pl_dir ;
}

/* the gauge a normal attack earns, by its strength */
static Sint16 atck_gauge_tbl[4] = { 2, 6, 8, 8 } ;

/****************************************************************/
void pl_atck_gauge_add( PLAYER_WORK *pl_w )
{
	Sint16 add ;

	add = atck_gauge_tbl[pl_w->nml_level] ;
	if( pl_w->speed_up_flag ){
		if( SPEED_UP_CK( pl_w ) ) add = add >> 1 ;
	}
	pl_w->gauge_no = add ;
	pl_gauge_add( pl_w, add ) ;
}

/****************************************************************/
/*			The character's own throw check						*/
/****************************************************************/
PLAYER_WORK *pl_tbl_catch_ck( PLAYER_WORK *pl_w )
{
	return ( PLAYER_WORK * )( *( int (**)( PLAYER_WORK * ) )( pl_w->pl_tbl + 9 ) )( pl_w ) ;
}

/****************************************************************/
/*			A throw starts: the thrower holds em				*/
/****************************************************************/
void pl_catch_set( PLAYER_WORK *pl_w, PLAYER_WORK *em )
{
	pl_punish_hit( em, pl_w ) ;	/* a throw that starts a combo on a fighter in the recovery of its own attack is a punish */
	pl_w->catch_w = em ;
	pl_w->catch_pair.w = em ;
	em->catch_w = pl_w ;
	em->catch_pair.w = pl_w ;
	( ( void (*)( PLAYER_WORK *, PLAYER_WORK * ) )pl_w->pl_tbl[TBL_CATCH_SET] )( pl_w, em ) ;
	pl_w->routine_1 = PL_CATCH ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->catch_flag = 1 ;
	em->catch_no = pl_w->catch_no ;
	em->routine_1 = PL_CAUGHT ;
	act_st_set( em, N_CAUGHT ) ;
	em->catch_type = 0 ;
	em->routine_2 = em->routine_3 = 0 ;
	em->catch_grip_old = -1 ;
	em->hit_stop = 0 ;
	em->renda_cnt = 0 ;
	em->fly_flag = 0 ;
	em->dm_elem_old = em->dm_elem ;
	em->dm_elem = 0 ;
	vs_sys_work.move_bit |= 1 << em->work_no ;
	memset( &em->sjump_w, 0, sizeof( em->sjump_w ) ) ;
	em->ukemi_flag = 120 ;
	act_st_set( pl_w, N_CATCH ) ;
	pl_color_set( em, 1 ) ;
	combo_hit( em, pl_w ) ;
	if( !( em->catch_dm_cnt += 2 ) ) em->catch_dm_cnt = 0xff ;
}

/****************************************************************/
/*			A special move's throw starts						*/
/****************************************************************/
void pl_sp_catch_set( PLAYER_WORK *pl_w, PLAYER_WORK *em_w )
{
	pl_punish_hit( em_w, pl_w ) ;
	pl_w->catch_w = em_w ;
	pl_w->catch_pair.w = em_w ;
	em_w->catch_w = pl_w ;
	em_w->catch_pair.w = pl_w ;
	pl_w->catch_flag = 1 ;
	pl_w->catch_ng_timer = 2 ;
	pl_w->push_ng_timer = 2 ;
	em_w->catch_no = pl_w->catch_no ;
	em_w->routine_1 = PL_CAUGHT ;
	act_st_set( em_w, N_CAUGHT ) ;
	em_w->catch_type = 0 ;
	em_w->routine_2 = em_w->routine_3 = 0 ;
	em_w->catch_grip_old = -1 ;
	em_w->hit_stop = 0 ;
	em_w->renda_cnt = 0 ;
	em_w->fly_flag = 0 ;
	em_w->dm_elem_old = em_w->dm_elem ;
	em_w->dm_elem = 0 ;
	memset( &em_w->sjump_w, 0, sizeof( em_w->sjump_w ) ) ;
	em_w->ukemi_flag = 120 ;
	vs_sys_work.move_bit |= 1 << em_w->work_no ;
	pl_color_set( em_w, 1 ) ;
	combo_hit( em_w, pl_w ) ;
	if( !( em_w->catch_dm_cnt += 2 ) ) em_w->catch_dm_cnt = 0xff ;
}

/****************************************************************/
/*			A throw made by an effect: its player holds em_w	*/
/****************************************************************/
void pl_ef_catch_set( PLAYER_WORK *pl_w, PLAYER_WORK *em_w )
{
	PLAYER_WORK *ew = &pl_work[pl_w->work_no] ;

	pl_punish_hit( em_w, pl_w ) ;

	ew->catch_pair.w = em_w ;
	ew->catch_w = em_w ;
	pl_w->catch_pair.w = em_w ;
	pl_w->catch_w = em_w ;
	em_w->catch_pair.w = pl_w ;
	em_w->catch_w = ew ;
	ew->catch_flag = 1 ;
	em_w->catch_no = ew->catch_no ;
	em_w->routine_1 = PL_CAUGHT ;
	em_w->dm_flag = 0 ;
	em_w->catch_ng_timer = 2 ;
	act_st_set( em_w, N_CAUGHT ) ;
	em_w->catch_type = 0 ;
	em_w->routine_2 = em_w->routine_3 = 0 ;
	em_w->catch_grip_old = -1 ;
	em_w->hit_stop = 0 ;
	em_w->renda_cnt = 0 ;
	em_w->fly_flag = 0 ;
	em_w->dm_elem_old = em_w->dm_elem ;
	em_w->dm_elem = 0 ;
	memset( &em_w->sjump_w, 0, sizeof( em_w->sjump_w ) ) ;
	em_w->ukemi_flag = 120 ;
	pl_color_set( em_w, 1 ) ;
	if( !( em_w->catch_dm_cnt += 2 ) ) em_w->catch_dm_cnt = 0xff ;
}

/****************************************************************/
/*			The same, with the throw given						*/
/****************************************************************/
void pl_sp_catch_no_set( PLAYER_WORK *pl_w, PLAYER_WORK *em_w, Uint8 no )
{
	PLAYER_WORK *ew = &pl_work[pl_w->work_no] ;

	ew->catch_pair.w = em_w ;
	ew->catch_w = em_w ;
	pl_w->catch_pair.w = em_w ;
	pl_w->catch_w = em_w ;
	em_w->catch_pair.w = pl_w ;
	em_w->catch_w = ew ;
	ew->catch_flag = 1 ;
	em_w->catch_no = no ;
	em_w->routine_1 = PL_CAUGHT ;
	em_w->dm_flag = 0 ;
	em_w->catch_ng_timer = 2 ;
	act_st_set( em_w, N_CAUGHT ) ;
	em_w->catch_type = 0 ;
	em_w->routine_2 = em_w->routine_3 = 0 ;
	em_w->catch_grip_old = -1 ;
	em_w->hit_stop = 0 ;
	em_w->renda_cnt = 0 ;
	em_w->fly_flag = 0 ;
	em_w->dm_elem_old = em_w->dm_elem ;
	em_w->dm_elem = 0 ;
	memset( &em_w->sjump_w, 0, sizeof( em_w->sjump_w ) ) ;
	em_w->ukemi_flag = 120 ;
	pl_color_set( em_w, 1 ) ;
	if( !( em_w->catch_dm_cnt += 2 ) ) em_w->catch_dm_cnt = 0xff ;
}

/****************************************************************/
/*			The thrown player passes to ew						*/
/****************************************************************/
void pl_catch_pass( PLAYER_WORK *pl_w, PLAYER_WORK *ew )
{
	PLAYER_WORK *em = pl_w->catch_w ;

	em->catch_w = pl_w ;
	em->catch_pair.w = ew ;
	ew->catch_w = em ;
	ew->catch_pair.w = em ;
}

/****************************************************************/
/*			Whether the last hit em took came from a partner	*/
/*			of w's fighter (w: a fighter or his shot). Such a	*/
/*			hit, landed between w's own and w's test for a		*/
/*			catch, does not undo the catch. w's own shots do	*/
/*			not count: their hits are their player's too		*/
/*			(HIT_OWNER), from any distance						*/
/****************************************************************/
int pl_mate_hit_ck( PLAYER_WORK *w, PLAYER_WORK *em )
{
	PLAYER_WORK *at_w = em->dm_at_w ;

	return at_w && at_w->work_no != w->work_no && at_w->pl_no == pl_work[w->work_no].pl_no ;
}

/****************************************************************/
/*			The last question of a catch, after every other,	*/
/*			when em is on the floor: whether w's hit takes him	*/
/*			up. Only a hyper combo's does, and only when a		*/
/*			partner of w's fighter put him there (floor_no).	*/
/*			The hit then counts as one that struck him standing	*/
/*			(pl_floor_react). w: a fighter or his shot, its		*/
/*			atck_no still the hit's								*/
/****************************************************************/
int pl_floor_catch_ck( PLAYER_WORK *w, PLAYER_WORK *em )
{
	int no = em->floor_no - 1 ;

	if( !( w->hit_data_tbl[w->atck_no & ATCK_NO_MASK].atck_kind & A_HYPER ) ) return 0 ;
	if( em->team_no || !em->vital_new ) return 0 ;
	if( no < 0 || no == w->work_no || pl_work[no].pl_no != pl_work[w->work_no].pl_no ) return 0 ;
	pl_floor_react( em, w ) ;
	return 1 ;
}

/****************************************************************/
/*			Whether a special move's hit can turn into a		*/
/*			throw. Ask it last: a 1 has already taken a lying	*/
/*			opponent off the floor (pl_floor_catch_ck)			*/
/****************************************************************/
int pl_sp_catch_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *em, *ew ;

	if( !( pl_w->hit_flag & HR_HIT ) ) return 0 ;
	if( pl_w->em_w->chain_no ) return 0 ;
	if( pl_w->hit_flag & ( HR_GUARD | HR_ARMOR ) ) return 0 ;
	if( pl_w != pl_w->em_w->dm_hit_w && !pl_mate_hit_ck( pl_w, pl_w->em_w ) ) return 0 ;
	em = pl_w->em_w ;
	if( em->team_no ) return 0 ;
	if( !em->vital_new ) return 0 ;
	if( ABYSS_CK( em ) ) return 0 ;
	if( em->routine_1 != PL_DAMAGE ) return 0 ;
	ew = &pl_work[pl_w->work_no] ;
	if( ew->routine_1 == 2 || ew->routine_1 == 1 ) return 0 ;
	if( em->pl_stance == STANCE_DOWN && !pl_floor_catch_ck( pl_w, em ) ) return 0 ;
	return 1 ;
}

/****************************************************************/
/*			A guard, if the stick is held away from the			*/
/*			opponent while he has an attack out					*/
/****************************************************************/
Uint8 pl_guard_req_ck( PLAYER_WORK *pl_w )
{
	Float ofs ;
	Uint8 dir ;

	if( pl_w->pl_stance == STANCE_AIR ) return pl_air_guard_req_ck( pl_w ) ;
	combo_reset( pl_w ) ;
	if( pl_w->armor_flag & ARMOR_HEAVY || pl_w->guard_ng_timer || pl_w->team_no ) return 0 ;
	if( !pl_w->pl_dir ) ofs = -DOT_X( 14.0f ) ;
	else ofs = DOT_X( 14.0f ) ;
	dir = pl_w->pos.x > pl_w->target_w->pos.x + ofs ? 0 : 1 ;
	if( !( pl_w->pl_new_lvbt & 1 << ( dir + 10 ) ) ) return 0 ;
	if( pl_w->pl_new_lvbt & KEY_DOWN ) pl_w->pl_stance = STANCE_CROUCH ;
	if( !em_atck_out_ck( pl_w->pl_no ) ) return 0 ;
	return pl_act_set( pl_w, N_GUARD ) ;
}

/*==============================================================*/
/*			The same in the air									*/
/*==============================================================*/
static Uint8 pl_air_guard_req_ck( PLAYER_WORK *pl_w )
{
	Uint8 dir ;

	combo_reset( pl_w ) ;
	if( pl_w->armor_flag & ARMOR_HEAVY || pl_w->guard_ng_timer || pl_w->fly_flag || pl_w->team_no ) return 0 ;
	if( !pl_guard_ok( pl_w ) ) return 0 ;
	dir = pl_w->pos.x >= pl_w->target_w->pos.x ? 0 : 1 ;	/* as the hold (pl_guard_dir_ck): the key that starts it keeps it */
	if( !( pl_w->pl_new_lvbt & 1 << ( dir + 10 ) ) ) return 0 ;
	if( !em_atck_out_ck( pl_w->pl_no ) ) return 0 ;
	return pl_act_set( pl_w, N_AIR_GUARD ) ;
}

/****************************************************************/
/*			Pl_guard_req_ck() read from pl_now_lvbt				*/
/****************************************************************/
Uint8 pl_guard_req_now_ck( PLAYER_WORK *pl_w )
{
	Float ofs ;
	Uint8 dir ;

	combo_reset( pl_w ) ;
	if( pl_w->armor_flag & ARMOR_HEAVY || pl_w->guard_ng_timer || pl_w->team_no ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ) return pl_air_guard_req_ck( pl_w ) ;
	if( !pl_w->pl_dir ) ofs = -DOT_X( 14.0f ) ;
	else ofs = DOT_X( 14.0f ) ;
	dir = pl_w->pos.x > pl_w->target_w->pos.x + ofs ? 0 : 1 ;
	if( !( pl_w->pl_now_lvbt & 1 << ( dir + 10 ) ) ) return 0 ;
	if( pl_w->pl_new_lvbt & KEY_DOWN ) pl_w->pl_stance = STANCE_CROUCH ;
	if( !em_atck_out_ck( pl_w->pl_no ) ) return 0 ;
	return pl_act_set( pl_w, N_GUARD ) ;
}

/****************************************************************/
/*			Whether a guard can start: always in an air			*/
/*			guard, otherwise where an attack could				*/
/****************************************************************/
Uint8 pl_guard_ok( PLAYER_WORK *pl_w )
{
	if( pl_w->armor_flag & ARMOR_HEAVY || pl_w->guard_ng_timer || pl_w->team_no ) return 0 ;
	if( pl_w->act_st == N_AIR_DASH ) return 0 ;
	if( pl_w->act_st == N_AIR_GUARD ) return 1 ;
	return jump_guard_ck( pl_w ) ;
}

/*==============================================================*/
/*			Whether a guard can start in a jump: always. The	*/
/*			original asked what an attack asks: in a normal		*/
/*			jump, no guard after an air guard (air_guard_cnt:	*/
/*			one air guard per jump, the incoming and snapback	*/
/*			guard breaks), an air special (jump_com_cnt) or a	*/
/*			spent jump attack, until landing. Now a fighter		*/
/*			whose air attack has recovered guards again; the	*/
/*			jump's attacks and specials are counted as before	*/
/*			(jump_atck_ck)										*/
/*==============================================================*/
static Uint8 jump_guard_ck( PLAYER_WORK *pl_w )
{
	( void )pl_w ;
	return 1 ;
}

/*==============================================================*/
/*			Whether an attack can start: in a jump, only		*/
/*			while it has attacks left							*/
/*==============================================================*/
static Uint8 jump_atck_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance != STANCE_AIR || pl_w->sjump_flag || pl_w->fly_flag ) return 1 ;
	if( pl_w->jump_com_cnt || pl_w->air_guard_cnt ) return 0 ;
	if( !( pl_w->jump_atk_cnt & JATK_P_MASK ) || !( pl_w->jump_atk_cnt & JATK_K_MASK ) ) return 0 ;
	return 1 ;
}

/****************************************************************/
/*			Whether the stick is held away from the opponent	*/
/*			while he has an attack out							*/
/****************************************************************/
Uint8 pl_guard_dir_ck( PLAYER_WORK *pl_w )
{
	Float ofs ;
	Uint8 dir ;

	if( pl_w->pl_stance == STANCE_AIR ){
		dir = pl_w->pos.x >= pl_w->target_w->pos.x ? 0 : 1 ;
	} else {
		if( !pl_w->pl_dir ) ofs = -DOT_X( 14.0f ) ;
		else ofs = DOT_X( 14.0f ) ;
		dir = pl_w->pos.x > pl_w->target_w->pos.x + ofs ? 0 : 1 ;
	}
	if( !( pl_w->pl_new_lvbt & 1 << ( dir + 10 ) ) ) return 0 ;
	if( !em_atck_out_ck( pl_w->pl_no ) ) return 0 ;
	return 1 ;
}

/*==============================================================*/
/*			Whether the other side has an attack out			*/
/*==============================================================*/
static Uint8 em_atck_out_ck( Uint8 pl_no )
{
	Sint8 i ;
	PLAYER_WORK *ew ;

	for( i = 0 ; i < hit_work_old[pl_no ^ 1] ; i ++ ){
		ew = hit_work_w[pl_no ^ 1][i] ;
		if( ew->chain_no <= 4 ){
			if( ( ew->cg_atck_flag & CG_ATCK_ALL ) >= 0x80 ) return 1 ;
		}
	}
	return 0 ;
}

/****************************************************************/
/*			A crouch, if the stick is held down					*/
/****************************************************************/
Uint8 pl_crouch_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance == STANCE_AIR ) return 0 ;
	if( !( pl_w->pl_new_lvbt & KEY_DOWN ) ) return 0 ;
	pl_act_set( pl_w, N_CROUCH ) ;
	return 1 ;
}

/****************************************************************/
/*			The same, on the stick just pushed down				*/
/****************************************************************/
Uint8 pl_crouch_now_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance == STANCE_AIR ) return 0 ;
	if( !( pl_w->pl_now_lvbt & KEY_DOWN ) ) return 0 ;
	pl_act_set( pl_w, N_CROUCH ) ;
	return 1 ;
}

/****************************************************************/
/*			Up from a crouch, once the stick leaves down		*/
/****************************************************************/
int pl_crouch_end_ck( PLAYER_WORK *pl_w )
{
	if( !( vs_sys_work.ctrl_flag & CTRL_NO_INPUT ) && pl_w->pl_new_lvbt & KEY_DOWN ) return 0 ;
	pl_act_set( pl_w, N_STAND_UP ) ;
	return 1 ;
}

/****************************************************************/
/*			A fall, if the player is off the ground				*/
/****************************************************************/
Uint8 pl_fall_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pos.y == pl_w->ground_y ) return pl_w->air_guard_cnt = 0 ;
	pl_jump_ret( pl_w ) ;
	return 1 ;
}

/****************************************************************/
/*			Back to standing, while unk_29d is set				*/
/****************************************************************/
int pl_stand_ck( PLAYER_WORK *pl_w )
{
	if( !pl_w->walk_ng_flag ) return 0 ;
	pl_act_set( pl_w, N_STAND ) ;
	return 1 ;
}

/****************************************************************/
/*			Slow down to a stop when the player is moving		*/
/*			forward, and cancel the fall						*/
/****************************************************************/
void pl_brake_set( PLAYER_WORK *pl_w )
{
	Float spd[2] ;

	if( pl_w->pl_dir && pl_w->spd.x > 0.0f || !pl_w->pl_dir && pl_w->spd.x < 0.0f ){
		if( pl_w->speed_up_flag ) spd[0] = walk_spd_up_tbl[pl_w->pl_type][0] * 1.6666666f / 256.0f ;
		else if( pl_w->armor_flag & ARMOR_HEAVY ) spd[0] = walk_spd_armor_tbl[pl_w->pl_type][0] * 1.6666666f / 256.0f ;
		else spd[0] = walk_spd_tbl[pl_w->pl_type][0] * 1.6666666f / 256.0f ;
		if( !pl_w->pl_dir ) spd[0] = -spd[0] ;
		if( ( spd[1] = pl_w->spd.x ) < 0.0f ){
			spd[0] = -spd[0] ;
			spd[1] = -spd[1] ;
		}
		if( spd[0] >= spd[1] ) pl_w->spd.x = 0.0f ;
	}
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	spd[0] = brake_acc_tbl[pl_w->pl_type] * 1.6666666f / 256.0f ;
	spd[1] = pl_w->acc.x ;
	if( pl_w->spd.x ){
		if( pl_w->spd.x < 0.0f ){
			spd[0] = -spd[0] ;
			if( spd[0] > spd[1] ) pl_w->acc.x = spd[0] ;
		} else {
			if( spd[0] < spd[1] ) pl_w->acc.x = spd[0] ;
		}
	}
}

/****************************************************************/
/*			Stop the slide once the brake has turned it			*/
/*			round												*/
/****************************************************************/
void pl_brake_stop( PLAYER_WORK *pl_w )
{
	if( !pl_w->acc.x ) return ;
	if( pl_w->acc.x * pl_w->spd.x > 0.0f ) pl_w->spd.x = pl_w->acc.x = 0.0f ;
}

/****************************************************************/
/*			Dash momentum: a forward dash cancelled into a		*/
/*			crouch. With 2 or 3 the dash's speed at that		*/
/*			moment carries on, slowing to a stop in 20 frames	*/
/*			(DASH_SLIDE_FRAMES), through the crouch, the stand-up	*/
/*			and the start-up of a dash started from it, so		*/
/*			dash, 2, dash keeps moving forward. With 1 the		*/
/*			fighter stops at once. Returns 1 when it set		*/
/*			spd.x and acc.x itself, 0 for the ordinary brake	*/
/****************************************************************/
#define DASH_SLIDE_FRAMES	20.0f	/* a cancelled dash slides to a stop in 20 frames */

static Uint8 pl_dash_slide_set( PLAYER_WORK *pl_w )
{
	Float acc ;

	pl_w->dash_slide = 0 ;
	if( pl_w->old_act_st != N_DASH ) return 0 ;
	if( pl_w->pl_sw_new & KEY_BACK ){
		pl_w->dash_slide_spd = 0.0f ;
		pl_w->spd.x = pl_w->acc.x = 0.0f ;
		return 1 ;
	}
	/* in the new dash's start-up its own speed is still 0: the slide it carries is the speed */
	if( !pl_w->spd.x && pl_w->dash_slide_spd ){
		pl_w->spd.x = pl_w->dash_slide_spd ;
		pl_w->acc.x = pl_w->dash_slide_acc ;
	}
	pl_w->dash_slide_spd = 0.0f ;
	if( !( pl_w->pl_dir ? pl_w->spd.x > 0.0f : pl_w->spd.x < 0.0f ) ) return 0 ;
	/* the slide lasts DASH_SLIDE_FRAMES frames whatever the speed (the user, 2026-12-04) */
	acc = -pl_w->spd.x / DASH_SLIDE_FRAMES ;
	pl_w->acc.x = acc ;
	pl_w->dash_slide = 1 ;
	return 1 ;
}

/****************************************************************/
/*			The slide of a cancelled dash, a frame: while		*/
/*			standing up from its crouch (spd.x and acc.x), or	*/
/*			in the start-up of a dash started from it			*/
/*			(dash_slide_spd, until the dash's own speed is		*/
/*			set). It ends when the brake turns it round			*/
/****************************************************************/
void pl_dash_slide_move( PLAYER_WORK *pl_w )
{
	Float spd ;

	if( !pl_w->dash_slide ) return ;
	if( pl_w->act_st != N_DASH ){
		pl_w->pos.x += pl_w->spd.x ;
		pl_w->spd.x += pl_w->acc.x ;
		pl_brake_stop( pl_w ) ;
		if( !pl_w->spd.x ) pl_w->dash_slide = 0 ;
		return ;
	}
	if( pl_w->spd.x || !pl_w->dash_slide_spd ){
		pl_w->dash_slide = 0 ;
		pl_w->dash_slide_spd = 0.0f ;
		return ;
	}
	spd = pl_w->dash_slide_spd ;
	pl_w->pos.x += spd ;
	pl_w->dash_slide_spd += pl_w->dash_slide_acc ;
	if( spd * pl_w->dash_slide_spd <= 0.0f ){
		pl_w->dash_slide = 0 ;
		pl_w->dash_slide_spd = 0.0f ;
	}
}

/*==============================================================*/
/*			A normal attack starts								*/
/*==============================================================*/
static void nml_atck_set( PLAYER_WORK *pl_w )
{
	pl_w->routine_1 = PL_NORM ;
	act_st_set( pl_w, N_NML_ATCK ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->pl_stop_new = 0 ;
	pl_w->pl_stop_now = 0 ;
	pl_w->pl_tbl[TBL_ATCK_SET]( pl_w ) ;
	pl_atck_gauge_add( pl_w ) ;
}

/****************************************************************/
/*			Whether the player has landed						*/
/****************************************************************/
Uint8 pl_land_ck( PLAYER_WORK *pl_w )
{
	Float ofs ;
	PLAYER_WORK *em ;

	ofs = 0.0f ;
	if( pl_w->act_st == N_NML_ATCK && !pl_w->hit_flag ){
		em = pl_w->target_w ;
		if( !em->guard_cnt ) ofs = -DOT_Y( 20.0f ) ;
	}
	ofs += pl_w->ground_y ;
	if( pl_w->pos.y > ofs ){
		pl_w->pl_stance = STANCE_AIR ;
		return 0 ;
	}
	pl_w->pos.y = pl_w->ground_y ;
	if( pl_w->fly_flag ) return 0 ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->air_guard_cnt = 0 ;
	pl_w->pl_stance = STANCE_STAND ;
	return 1 ;
}

/****************************************************************/
/*			The same, from height y								*/
/****************************************************************/
Uint8 pl_land_y_ck( PLAYER_WORK *pl_w, Float y )
{
	if( y > pl_w->ground_y ){
		pl_w->pl_stance = STANCE_AIR ;
		return 0 ;
	}
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->air_guard_cnt = 0 ;
	pl_w->pl_stance = STANCE_STAND ;
	return 1 ;
}

/****************************************************************/
/*			The same, leaving pl_stance as it is				*/
/****************************************************************/
Uint8 pl_land_ck3( PLAYER_WORK *pl_w )
{
	if( pl_w->pos.y > pl_w->ground_y ) return 0 ;
	pl_w->pos.y = pl_w->ground_y ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->air_guard_cnt = 0 ;
	return 1 ;
}

/****************************************************************/
/*			The landing from a jump								*/
/****************************************************************/
void pl_land_set( PLAYER_WORK *pl_w )
{
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	act_st_set( pl_w, N_LAND ) ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = 2 ;
	land_ef_set( &pl_w->pos, pl_w->sjump_flag ? 1 : 0 ) ;
	fall_se_req( pl_w ) ;
	if( pl_w->armor_flag & ARMOR_HEAVY || pl_w->weight > 5 ){
		scr_work.quake_level = 1 ;
		scr_work.quake_flag = 1 ;
	}
	if( pl_w->jump_dir == -1 ) pl_w->char_no.b.no = 3 ;
	if( pl_w->jump_dir == 0 ) pl_w->char_no.b.no = 4 ;
	if( pl_w->jump_dir == 1 ) pl_w->char_no.b.no = 5 ;
	pl_char_set( pl_w, Char_Jump, pl_w->char_no.b.no ) ;
}

/****************************************************************/
/*			Empty in the arcade build, and called from			*/
/*			nowhere												*/
/****************************************************************/
void pl_land_dummy( void )
{
}

/****************************************************************/
/*			A partner jumps in from off the screen, placed		*/
/*			by its place in the team							*/
/****************************************************************/
void pl_change_in_set( PLAYER_WORK *pl_w )
{
	Float ofs ;

	if( !( pl_w->wall_flag & 1 << pl_w->disp_dir ) ){
		ofs = DOT_X( 16.0f ) ;
		if( !pl_w->disp_dir ) pl_w->pos.x += pl_w->team_no * ofs ;
		else pl_w->pos.x -= pl_w->team_no * ofs ;
	}
	ofs = 640.0f ;
	if( pl_w->disp_dir ) ofs = -640.0f ;
	pl_w->pos.x += ofs ;
	pl_w->spd.x = -( ofs / 21.0f ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->pos.y = pl_w->ground_y + DOT_Y( 64.0f ) ;
	pl_w->acc.y = -DOT_Y( 0.75f ) ;
	pl_w->spd.y = ( pl_w->ground_y - pl_w->pos.y ) / 20.0f - pl_w->acc.y * 20.0f / 2.0f ;
}

/****************************************************************/
/*			The same, one step in								*/
/****************************************************************/
void pl_change_in_set2( PLAYER_WORK *pl_w )
{
	Float ofs ;

	if( !( pl_w->wall_flag & 1 << pl_w->disp_dir ) ){
		ofs = DOT_X( 16.0f ) ;
		if( !pl_w->disp_dir ) pl_w->pos.x += ofs ;
		else pl_w->pos.x -= ofs ;
	}
	ofs = 640.0f ;
	if( pl_w->disp_dir ) ofs = -640.0f ;
	pl_w->pos.x += ofs ;
	pl_w->spd.x = -( ofs / 21.0f ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->pos.y = pl_w->ground_y + DOT_Y( 64.0f ) ;
	pl_w->acc.y = -DOT_Y( 0.75f ) ;
	pl_w->spd.y = ( pl_w->ground_y - pl_w->pos.y ) / 20.0f - pl_w->acc.y * 20.0f / 2.0f ;
}

/****************************************************************/
/*			The same, placed by the character's own distance	*/
/****************************************************************/
void pl_assist_in_set( PLAYER_WORK *pl_w )
{
	Float ofs ;

	if( pl_w->pl_type == PL_SHUMA_GORATH && pl_w->pl_personal == 2 ){
		/* Shuma-Gorath's gamma assist (H Mystic Ray): in from the corner behind
		   the point, landing on that side's wall (pl_wall_ck, src/pl_sub.c), not
		   by the table. The jump takes 21 steps of act_change_assist_move
		   (src/pl_main.c), so the speed is a 21st of the way in. */
		ofs = 640.0f ;
		if( pl_w->disp_dir ) ofs = -640.0f ;
		pl_w->pos.x = scr_work.eye[0].x + ( pl_w->disp_dir ? -285.0f : 285.0f ) + ofs ;
		pl_w->spd.x = -( ofs / 21.0f ) ;
		pl_w->acc.x = 0.0f ;
		pl_w->pos.y = pl_w->ground_y + DOT_Y( 64.0f ) ;
		pl_w->acc.y = -DOT_Y( 0.75f ) ;
		pl_w->spd.y = ( pl_w->ground_y - pl_w->pos.y ) / 20.0f - pl_w->acc.y * 20.0f / 2.0f ;
		return ;
	}
	if( !( pl_w->wall_flag & 1 << pl_w->disp_dir ) ){
		ofs = DOT_X( change_in_ofs_tbl[pl_w->pl_type][pl_w->pl_personal] ) ;
		if( pl_w->disp_dir ) ofs = -ofs ;
		pl_w->pos.x += ofs ;
	}
	ofs = 640.0f ;
	if( pl_w->disp_dir ) ofs = -640.0f ;
	pl_w->pos.x += ofs ;
	pl_w->spd.x = -( ofs / 21.0f ) ;
	pl_w->acc.x = 0.0f ;
	pl_w->pos.y = pl_w->ground_y + DOT_Y( 64.0f ) ;
	pl_w->acc.y = -DOT_Y( 0.75f ) ;
	pl_w->spd.y = ( pl_w->ground_y - pl_w->pos.y ) / 20.0f - pl_w->acc.y * 20.0f / 2.0f ;
}

/****************************************************************/
/*			Into the air, keeping the act						*/
/****************************************************************/
void pl_air_set( PLAYER_WORK *pl_w )
{
	if( pl_w->pl_stance == STANCE_AIR ) return ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->jump_com_cnt = 0 ;
	pl_w->jump_dash_cnt = 0 ;
	pl_w->jump_atk_cnt = JATK_ONE ;
	pl_w->air_jump_cnt = 0 ;
}

/****************************************************************/
/*			The player's act: keeps the one before, and a		*/
/*			special move or hyper combo counts for the team		*/
/****************************************************************/
void act_st_set( PLAYER_WORK *pl_w, Uint8 act )
{
	PLAYER_WORK *w ;

	pl_w->old_act_st = pl_w->act_st ;
	pl_w->act_st = act ;
	pl_mod_move_start( pl_w, act ) ;
	if( ( pl_w->dm_down_time & ( DOWN_TIME_LOCK | DOWN_TIME_HEAVY ) ) && act != N_DAMAGE && act != N_DOWN ) pl_w->dm_down_time = 0 ;	/* a locked knockdown is over: a throw's does not take its time */
	if( act != N_SPECIAL && act != N_SUPER ){
		if( ( pl_w->old_act_st == N_SPECIAL || pl_w->old_act_st == N_SUPER || pl_w->old_act_st == N_CATCH ) && act != 30
		 && pl_w->team_type != 8 ) pl_w->team_type = 0 ;
		if( act == 32 || act == 31 ) pl_w->team_type = 0 ;
	} else if( act == N_SPECIAL || act == N_SUPER ){
		if( act == N_SPECIAL ) pl_w->cancel_timer = 0xff ;
		if( act == N_SUPER ){
			if( pl_w->old_act_st == N_SPECIAL ) pl_w->team_type = 0 ;
#ifdef TARGET_DC	/* a home rule: a player may join the chain of hyper combos again */
			if( pl_w->team_type != 6 ){
				if( !Sys->delay_hyper_free ) vs_sys_work.hyper_bit[pl_w->pl_no] = ( 1 << pl_w->work_no / 2 ) + 0x10 ;
				else vs_sys_work.hyper_bit[pl_w->pl_no] = 0x10 ;
				vs_sys_work.hyper_cnt[pl_w->pl_no] = 1 ;
				vs_sys_work.hyper_chain_cnt[pl_w->pl_no] = 1 ;
			} else {
				if( !Sys->delay_hyper_free ) vs_sys_work.hyper_bit[pl_w->pl_no] |= 1 << pl_w->work_no / 2 ;
				vs_sys_work.hyper_cnt[pl_w->pl_no] ++ ;
				if( Sys->delay_hyper_free && ( Sint8 )vs_sys_work.hyper_cnt[pl_w->pl_no] > 3 ) vs_sys_work.hyper_cnt[pl_w->pl_no] = 1 ;
				if( ++ vs_sys_work.hyper_chain_cnt[pl_w->pl_no] > 3 ) vs_sys_work.hyper_chain_cnt[pl_w->pl_no] = 3 ;
			}
#else
			if( pl_w->team_type != 6 ){
				vs_sys_work.hyper_bit[pl_w->pl_no] = ( 1 << pl_w->work_no / 2 ) + 0x10 ;
				vs_sys_work.hyper_cnt[pl_w->pl_no] = 1 ;
				vs_sys_work.hyper_chain_cnt[pl_w->pl_no] = 1 ;
			} else {
				vs_sys_work.hyper_bit[pl_w->pl_no] |= 1 << pl_w->work_no / 2 ;
				vs_sys_work.hyper_cnt[pl_w->pl_no] ++ ;
				if( ++ vs_sys_work.hyper_chain_cnt[pl_w->pl_no] > 3 ) vs_sys_work.hyper_chain_cnt[pl_w->pl_no] = 3 ;
			}
#endif
			w = vs_sys_w->team_w[pl_w->pl_no][1] ;
			memset( &w->com_w, 0, 104 ) ;
		}
	}
}

static void act_stand( PLAYER_WORK *pl_w ) ;
static void act_walk( PLAYER_WORK *pl_w ) ;
static void act_jump( PLAYER_WORK *pl_w ) ;
static void act_crouch( PLAYER_WORK *pl_w ) ;
static void act_crouching( PLAYER_WORK *pl_w ) ;
static void act_stand_up( PLAYER_WORK *pl_w ) ;
static void act_turn( PLAYER_WORK *pl_w ) ;
static void act_crouch_turn( PLAYER_WORK *pl_w ) ;
static void act_dash( PLAYER_WORK *pl_w ) ;
static void act_fly( PLAYER_WORK *pl_w ) ;
static void act_wall_jump( PLAYER_WORK *pl_w ) ;
static void act_air_dash( PLAYER_WORK *pl_w ) ;
static void act_back_dash( PLAYER_WORK *pl_w ) ;
static void act_dizzy( PLAYER_WORK *pl_w ) ;
static void act_sjump( PLAYER_WORK *pl_w ) ;
static void act_air_recover( PLAYER_WORK *pl_w ) ;
static void act_fall( PLAYER_WORK *pl_w ) ;
static void act_get_up( PLAYER_WORK *pl_w ) ;
static void act_guard( PLAYER_WORK *pl_w ) ;
static void act_air_guard( PLAYER_WORK *pl_w ) ;
static void act_nml_atck( PLAYER_WORK *pl_w ) ;
static void act_special( PLAYER_WORK *pl_w ) ;
static void act_win( PLAYER_WORK *pl_w ) ;
static void act_down( PLAYER_WORK *pl_w ) ;
static void act_escape( PLAYER_WORK *pl_w ) ;
static void act_change( PLAYER_WORK *pl_w ) ;
static void act_cmd_atck( PLAYER_WORK *pl_w ) ;
static Uint8 sjump_ck( PLAYER_WORK *pl_w ) ;

/****************************************************************/
/*			A new act: its routine sets the player up			*/
/****************************************************************/
int pl_act_set( PLAYER_WORK *pl_w, Uint8 act )
{
	static void ( *act_jmp[] )( PLAYER_WORK *pl_w ) = {
		act_stand, act_walk, act_jump, act_jump, act_jump, act_crouch, act_crouching, act_stand_up,
		act_turn, act_crouch_turn, act_dash, act_back_dash, act_dizzy, act_sjump, act_sjump, act_air_recover,
		act_fall, act_get_up, act_guard, act_air_guard, act_nml_atck, act_special, act_win, act_down,
		act_fly, act_wall_jump, act_air_dash, act_escape, act_change, act_special, act_stand, act_stand,
		act_stand, act_stand, act_cmd_atck,
	} ;

	pl_w->disp_flag = 1 ;
	act_st_set( pl_w, act ) ;
	pl_w->routine_1 = pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->rot[2] = 0 ;
	pl_w->scale = pl_w->pl_scale ;
	if( act != 23 ) pl_w->down_hit_flag = pl_w->down_lift_flag = 0 ;
	vs_sys_work.move_again_flag = 1 ;
	if( act != N_CROUCH && act != N_CROUCHING && act != N_STAND_UP && act != N_DASH ){
		pl_w->dash_slide = 0 ;	/* any other act ends a cancelled dash's slide (pl_dash_slide_set) */
		pl_w->dash_slide_spd = 0.0f ;
	}
	act_jmp[act]( pl_w ) ;
	if( pl_w->act_st != N_DOWN ) combo_reset( pl_w ) ;
	return 1 ;
}

/*==============================================================*/
static void act_stand( PLAYER_WORK *pl_w )
{
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( pl_w->float_flag ){
		pl_w->float_y = pl_w->pos.y ;
		pl_w->float_st = 0 ;
		pl_w->float_wait = 0 ;
	}
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->jump_dir = -1 ;
	switch( pl_w->pl_type ){
	case PL_CABLE:
		if( pl_w->char_no.w == 0x702 || pl_w->char_no.w == 0x703 || pl_w->char_no.w == 0xf01 ) break ;
		pl_char_set( pl_w, Char_Stand, 0 ) ;
		break ;
	case PL_CAPTAIN_COMMANDO:
		pl_w->pl_tbl[TBL_EX2]( pl_w ) ;
		break ;
	case PL_SERVBOT:
		pl_w->pl_tbl[TBL_EX0]( pl_w ) ;
		break ;
	default:
		if( pl_w->armor_flag & ARMOR_HEAVY ) pl_w->char_no.b.no = 1 ;
		else pl_w->char_no.b.no = 0 ;
		pl_char_set( pl_w, Char_Stand, pl_w->char_no.b.no ) ;
	}
}

/*==============================================================*/
static void act_walk( PLAYER_WORK *pl_w )
{
	int no ;

	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->pl_stance = STANCE_STAND ;
	no = ( pl_w->pl_sw_new & KEY_BACK ) >> 10 ;
	pl_w->jump_dir = no ;
	if( pl_w->armor_flag & ARMOR_HEAVY ) no += 6 ;
	pl_char_set( pl_w, Char_Stand, no + 2 ) ;
}

/*==============================================================*/
static void act_jump( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	if( pl_w->cpu_flag ) pl_dir_set( pl_w ) ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->sjump_cnt = 0 ;
	pl_w->sjump_flag = 0 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->jump_com_cnt = 0 ;
	pl_w->jump_dash_cnt = 0 ;
	pl_w->jump_atk_cnt = JATK_ONE ;
	pl_w->air_jump_cnt = 0 ;
	if( sjump_ck( pl_w ) ) return ;
	if( !pl_w->cpu_flag ){
		if( !( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) ) ) pl_w->jump_dir = -1 ;
		else if( pl_w->pl_sw_new & KEY_FORWARD ) pl_w->jump_dir = 0 ;
		else pl_w->jump_dir = 1 ;
	}
	switch( pl_w->jump_dir ){
	case 0:
		no = 1 ;
		break ;
	case 1:
		no = 2 ;
		break ;
	default:
		no = 0 ;
		break ;
	}
	pl_char_set( pl_w, Char_Jump, no ) ;
	pl_jump_spd_set( pl_w ) ;
}

/*==============================================================*/
static void act_crouch( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_CROUCH ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( !pl_dash_slide_set( pl_w ) ) pl_brake_set( pl_w ) ;
	if( sjump_ck( pl_w ) ) return ;
	if( !ABYSS_CK( pl_w ) ) pl_char_set( pl_w, Char_Crouch, 0 ) ;
}

/*==============================================================*/
static void act_crouching( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_CROUCH ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( !pl_w->dash_slide ) pl_brake_set( pl_w ) ;	/* a cancelled dash's slide keeps its speed and brake */
	if( sjump_ck( pl_w ) ) return ;
	switch( pl_w->pl_type ){
	}
	pl_char_set( pl_w, Char_Crouch, 1 ) ;
}

/*==============================================================*/
static void act_stand_up( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_STAND ;
	if( !pl_w->dash_slide ){	/* a cancelled dash's slide goes on while standing up (pl_dash_slide_move) */
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
	}
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Crouch, 2 ) ;
}

/*==============================================================*/
static void act_turn( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_dir_set( pl_w ) ;
	pl_char_set( pl_w, Char_Turn, 0 ) ;
}

/*==============================================================*/
static void act_crouch_turn( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_CROUCH ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_dir_set( pl_w ) ;
	pl_char_set( pl_w, Char_Turn, 1 ) ;
}

/*==============================================================*/
static void act_dash( PLAYER_WORK *pl_w )
{
	if( pl_w->cpu_flag ) pl_dir_set( pl_w ) ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->jump_dir = 0 ;
	if( sjump_ck( pl_w ) ) return ;
	dash_ef_set( pl_w ) ;
	/* a dash out of a cancelled dash's slide carries the slide through its start-up (pl_dash_slide_move) */
	if( pl_w->dash_slide && pl_w->spd.x ){
		pl_w->dash_slide_spd = pl_w->spd.x ;
		pl_w->dash_slide_acc = pl_w->acc.x ;
	} else {
		pl_w->dash_slide = 0 ;
		pl_w->dash_slide_spd = 0.0f ;
	}
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( PL_CK( pl_w, PL_SAKURA ) ) pl_w->pl_tbl[TBL_EX1]( pl_w ) ;
	else pl_char_set( pl_w, Char_Dash, 0 ) ;
	pl_se_req( pl_w, 51 ) ;
}

/*==============================================================*/
static void act_fly( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->jump_com_cnt = 0 ;
	pl_w->jump_dash_cnt = 0 ;
	pl_w->jump_dir = 0 ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_char_set( pl_w, Char_Fly, 1 ) ;
}

/*==============================================================*/
static void act_wall_jump( PLAYER_WORK *pl_w )
{
}

/*==============================================================*/
static void act_air_dash( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->atck_ng_timer = 2 ;
	pl_w->jump_dir = 0 ;
	pl_w->jump_com_cnt = 0 ;
	pl_w->jump_atk_cnt = JATK_ONE ;
}

/*==============================================================*/
static void act_back_dash( PLAYER_WORK *pl_w )
{
	if( pl_w->cpu_flag ) pl_dir_set( pl_w ) ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_w->jump_dir = 1 ;
	if( sjump_ck( pl_w ) ) return ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( PL_CK( pl_w, PL_SAKURA ) ) pl_w->pl_tbl[TBL_EX2]( pl_w ) ;
	else pl_char_set( pl_w, Char_Dash, 1 ) ;
}

/*==============================================================*/
static void act_dizzy( PLAYER_WORK *pl_w )
{
	pl_w->stun_ng_flag = 0xff ;
	pl_w->dm_flag = -128 ;
	pl_w->catch_ng_timer = 0 ;
	if( pl_w->vital_new ){ }
	pl_w->dizzy_timer = 150 ;
	pl_w->renda_cnt = 90 ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->pl_stance = STANCE_STAND ;
	pl_char_set( pl_w, Char_Dizzy, 0 ) ;
}

/*==============================================================*/
static void act_sjump( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	pl_w->pl_stance = STANCE_STAND ;
	pl_w->sjump_flag = 1 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->hop_active = 0 ;	/* a new rise (pl_hop_steer_ck) */
	pl_w->sjump_cnt = 0 ;
	pl_w->jump_hit_flag = 0 ;
	pl_w->jump_com_cnt = 0 ;
	pl_w->jump_dash_cnt = 0 ;
	pl_w->air_jump_cnt = 0 ;
	if( sjump_ck( pl_w ) ) return ;
	if( !pl_w->cpu_flag ){
		if( !( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) ) ){
			pl_w->jump_dir = -1 ;
			pl_w->char_no.b.no = 6 ;
		} else if( pl_w->pl_sw_new & KEY_FORWARD ){
			pl_w->jump_dir = 0 ;
			pl_w->char_no.b.no = 7 ;
		} else {
			pl_w->jump_dir = 1 ;
			pl_w->char_no.b.no = 8 ;
		}
	}
	switch( pl_w->jump_dir ){
	case 0:
		no = 7 ;
		break ;
	case 1:
		no = 8 ;
		break ;
	default:
		no = 6 ;
		break ;
	}
	pl_char_set( pl_w, Char_Jump, no ) ;
	pl_jump_spd_set( pl_w ) ;
}

/*==============================================================*/
static void act_air_recover( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->jump_atk_cnt = JATK_ONE ;
	pl_w->routine_2 = 2 ;
	pl_w->sjump_flag = 1 ;
	pl_w->hop_stop_cnt = 0 ;
	pl_w->hop_active = 0 ;	/* a new rise (pl_hop_steer_ck) */
	pl_char_set( pl_w, Char_Damage, 30 ) ;
	combo_reset( pl_w ) ;
}

/*==============================================================*/
static void act_fall( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = -DOT_Y( 0.375f ) ;
	pl_char_set( pl_w, Char_Jump, 9 ) ;
}

/*==============================================================*/
static void act_get_up( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	pl_w->pl_stance = STANCE_CROUCH ;
	pl_w->catch_ng_timer = 1 ;
	pl_w->dm_flag = 0 ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->char_no.b.no = 0 ;
	if( pl_w->jump_dir == 0 ){
		if( pl_w->cpu_flag ) pl_w->char_no.b.no = ( Sys->game_timer0 & 1 ) + 1 ;
		if( pl_w->cpu_flag ) no = Rnd() & 1 ;
		else no = pl_w->atck_level ;
		pl_w->char_no.b.no = no + 1 ;
		pl_w->char_no.b.no = 2 ;
	} else if( pl_w->jump_dir == 1 ) pl_w->char_no.b.no = 3 ;
	pl_char_set( pl_w, Char_Get_Up, pl_w->char_no.b.no ) ;
}

Uint16 guard_cmd_data[2] = { 0xffff, 0xffff } ;	/* the command data a guard starts with: none */

/*==============================================================*/
static void act_guard( PLAYER_WORK *pl_w )
{
	pl_dir_set( pl_w ) ;
	pl_brake_set( pl_w ) ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	if( sjump_ck( pl_w ) ) return ;
	pl_w->guard_back_flag = 0 ;
	if( pl_w->old_act_st != N_GUARD && pl_w->old_act_st != N_AIR_GUARD ){
		pl_w->guard_timer = 0 ;
		pl_w->spd.x = 0.0f ;
		pl_w->acc.x = 0.0f ;
	}
	pl_w->hit_data_adrs = 0 ;
	pl_w->step_adrs = guard_cmd_data ;
	if( pl_w->pl_stance != STANCE_CROUCH ){
		pl_w->char_no.b.no = 0 ;
		pl_w->pl_stance = STANCE_STAND ;
	} else {
		pl_w->char_no.b.no = 4 ;
		pl_w->pl_stance = STANCE_CROUCH ;
	}
	pl_char_set( pl_w, Char_Guard, pl_w->char_no.b.no ) ;
}

/*==============================================================*/
static void act_air_guard( PLAYER_WORK *pl_w )
{
	pl_dir_set( pl_w ) ;
	pl_w->pl_stance = STANCE_AIR ;
	pl_w->guard_back_flag = 0 ;
	if( !pl_w->fly_flag && pl_w->acc.y > -0.066964284f ) pl_w->acc.y = -DOT_Y( 0.375f ) ;
	if( pl_w->old_act_st != N_GUARD && pl_w->old_act_st != N_AIR_GUARD ) pl_w->guard_timer = 0 ;
	pl_char_set( pl_w, Char_Air_Guard, 0 ) ;
}

/*==============================================================*/
static void act_nml_atck( PLAYER_WORK *pl_w )
{
}

/*==============================================================*/
static void act_special( PLAYER_WORK *pl_w )
{
}

/*==============================================================*/
static void act_win( PLAYER_WORK *pl_w )
{
	Uint8 type ;
	Sint8 win ;

	pl_tlocal_init( pl_w ) ;
	win = vs_sys_work.winner_id ;
	if( win < 0 ) type = 4 ;
	else {
		type = 0 ;
		if( win != pl_w->pl_no ) type ++ ;
		if( vs_sys_work.time_over ) type += 2 ;
	}
	pl_w->type = type ;
	pl_w->pl_stance = STANCE_STAND ;
}

/*==============================================================*/
static void act_down( PLAYER_WORK *pl_w )
{
	pl_w->pl_stance = STANCE_DOWN ;
	pl_w->spd.x = 0.0f ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.x = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->dm_flag = -128 ;
	pl_w->catch_ng_timer = 0 ;
	if( vs_sys_work.vs_st < VS_END_WAIT && !pl_w->ko_flag ){
		pl_w->catch_ng_timer = 2 ;
		pl_w->dm_flag = 0 ;
	}
	if( ( pl_w->dm_down_time & DOWN_TIME_LOCK ) || !pl_w->down_timer ){
		pl_w->down_timer = pl_w->dm_down_time & ~( DOWN_TIME_LOCK | DOWN_TIME_HEAVY ) ;
		if( pl_w->dm_down_time & DOWN_TIME_LOCK ) pl_w->down_timer ++ ;	/* this frame takes one: the others are the frames he lies */
		if( !pl_w->renda_cnt ) pl_w->renda_cnt = 10 ;
	}
	if( ( Sint8 )pl_w->down_hit_flag < 0 ) pl_w->down_timer = 0 ;
	if( !pl_w->vital_new ) combo_reset( pl_w ) ;
	pl_char_set( pl_w, Char_Damage, 31 ) ;
}

/*==============================================================*/
static void act_escape( PLAYER_WORK *pl_w )
{
	pl_color_set( pl_w, 1 ) ;
	pl_dir_set( pl_w ) ;
	if( !pl_w->type ){
		if( pl_w->pos.y < pl_w->ground_y + DOT_Y( 32.0f ) ) pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_AIR ;
		pl_w->sjump_cnt = 0 ;
		pl_w->sjump_flag = 0 ;
		pl_w->hop_stop_cnt = 0 ;
		pl_w->jump_com_cnt = 0 ;
		pl_w->jump_dash_cnt = 0 ;
		pl_w->jump_atk_cnt = JATK_ONE ;
		pl_w->air_jump_cnt = 0 ;
		pl_w->spd.x = DOT_X( 7.0f ) ;
		if( pl_w->disp_dir ) pl_w->spd.x = -pl_w->spd.x ;
		pl_w->acc.x = 0.0f ;
		pl_w->spd.y = DOT_Y( 5.5f ) ;
		pl_w->acc.y = -DOT_Y( 0.25f ) ;
		pl_w->jump_dir = 1 ;
		pl_char_set( pl_w, Char_Damage, 32 ) ;
	} else {
		pl_w->pos.y = pl_w->ground_y ;
		pl_w->pl_stance = STANCE_CROUCH ;
		pl_w->sjump_cnt = 0 ;
		pl_w->sjump_flag = 0 ;
		pl_w->hop_stop_cnt = 0 ;
		pl_w->jump_com_cnt = 0 ;
		pl_w->jump_dash_cnt = 0 ;
		pl_w->spd.x = DOT_X( 8.0f ) ;
		pl_w->acc.x = -1.25f ;
		if( pl_w->disp_dir ){
			pl_w->spd.x = -pl_w->spd.x ;
			pl_w->acc.x = -pl_w->acc.x ;
		}
		pl_w->spd.y = 0.0f ;
		pl_w->acc.y = 0.0f ;
		pl_char_set( pl_w, Char_Damage, 33 ) ;
		pl_land_ef_set( pl_w ) ;
	}
}

/*==============================================================*/
static void act_change( PLAYER_WORK *pl_w )
{
	switch( pl_w->change_type ){
	case 0:
		break ;
	}
}

/*==============================================================*/
static void act_cmd_atck( PLAYER_WORK *pl_w )
{
}

/*==============================================================*/
/*			A jump started high enough off the ground goes		*/
/*			on as a super jump's fall							*/
/*==============================================================*/
static Uint8 sjump_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->pos.y - pl_w->ground_y < DOT_Y( 32.0f ) ){
		pl_w->pos.y = pl_w->ground_y ;
		return 0 ;
	} else {
		pl_sjump_ret( pl_w ) ;
		return 1 ;
	}
}

/****************************************************************/
/*			The partner's command check, while it waits off		*/
/*			the screen											*/
/****************************************************************/
void pl_wait_com_ck( PLAYER_WORK *pl_w )
{
	pl_w->change_req = 0 ;
	if( pl_w->team_no || vs_sys_work.vs_st < VS_READY ) return ;
	if( vs_sys_work.ctrl_flag & CTRL_READY ){
		if( !pl_w->cpu_flag ) pl_ready_dash_ck( pl_w ) ;
		return ;
	}
	if( pl_counter_tag_ck( pl_w ) ) return ;
	if( pl_super_tag_ck( pl_w ) ) return ;
	if( pl_unfly_ck( pl_w ) ) return ;	/* the fliers' 22+KK (pl_unfly.c) */
	pl_w->pl_tbl[TBL_COM_CK]( pl_w ) ;
}

/****************************************************************/
/*			During a hyper combo, the next partner may join		*/
/*			in with a delayed hyper combo of its own			*/
/****************************************************************/
void pl_delay_hyper_ck( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *ew ;

	if( pl_w->act_st != N_SUPER ) return ;
	if( pl_w->change_req ) return ;
	if( vs_sys_work.ctrl_flag & CTRL_READY ) return ;
	ew = vs_sys_work.team_w[pl_w->pl_no][1] ;
	if( !( vs_sys_w->hyper_bit[ew->pl_no] & 1 << ew->work_no / 2 ) && !ew->be_flag && ew->vital_new > 0
	 && !ew->vital_red_wait ){
		ew->pl_new_lvbt = pl_w->pl_new_lvbt ;
		ew->pl_now_lvbt = pl_w->pl_now_lvbt ;
		ew->pl_last_lvbt = pl_w->pl_last_lvbt ;
		ew->pl_old_lvbt = pl_w->pl_old_lvbt ;
		ew->pl_old2_lvbt = pl_w->pl_old2_lvbt ;
		ew->pl_old3_lvbt = pl_w->pl_old3_lvbt ;
		ew->pl_sw_new = pl_w->pl_sw_new ;
		ew->pl_sw_now = pl_w->pl_sw_now ;
		ew->pl_sw_old = pl_w->pl_sw_old ;
		if( ( ( int (*)( PLAYER_WORK * ) )ew->pl_tbl[TBL_DELAY_CK] )( ew ) ){
			pl_w->change_req = 6 ;
			pl_w->partner_no = 1 ;
		}
	}
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "pl_act.c" End of File	*/
