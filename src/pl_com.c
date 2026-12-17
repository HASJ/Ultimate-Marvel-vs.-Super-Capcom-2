/* The player's command checks: dashes and super jumps, the team moves (assists, tags, team hyper
   combos, counters and snapbacks), the taunt, and the readers for motion, charge and button
   commands. */
#include "player.h"
#include "button_timing.h"
#include "button_pair.h"
#include "pl1e_def.h"
#include "pl03_def.h"
#include "pl2f_def.h"
#include "pl_act.h"

/* each character's least height for an air dash, in 256ths of 2.142857 */
extern Sint16 air_dash_y_tbl[];
extern void pl_assist_extra_set( Uint8 pl_no, Uint8 team_idx, Sint8 assist_type );
extern int pl_active_tag_ok_ck( PLAYER_WORK *nw );
extern int pl_active_tag_pending_ck( Uint8 pl_no );
extern int pl_assist_slot_ok_ck( PLAYER_WORK *nw, int is_assist );
extern void pl_active_tag_req_set( Uint8 pl_no, Uint8 team_idx );
extern int pl_super_flashed_ck( const PLAYER_WORK *pl_w );
extern int pl_super_active_tag_ok_ck( PLAYER_WORK *nw );
extern void pl_super_active_tag_req_set( Uint8 pl_no, Uint8 team_idx );
extern int pl_counter_tag_ok_ck( PLAYER_WORK *nw );
extern Sint16 pl_counter_tag_cost( void );
extern int pl_counter_tag_pending_ck( Uint8 pl_no );
extern int pl_counter_tag_wait_ck( Uint8 pl_no );
extern void pl_counter_tag_req_set( Uint8 pl_no, Uint8 team_idx, Uint8 pos_kind );
#ifdef HOST_PORT
extern void host_log( const char *fmt, ... ) ;
extern unsigned host_frame( void ) ;
extern int host_env_on( const char *name ) ;
#endif

/* a command's move number, read as the low byte of com[2] */
#define COM_NO( com )	( ( Uint8 * )&( com )[2] )[0]

/* the frames more that a command's steps are waited for: the home game's option gives each side
   some, but not over the network */
#ifdef TARGET_DC
#if defined(HOST_PORT)
extern int tr_dummy_bypass_host;
#endif
#define COM_TIME_ADD( pl_w )	( Sys->home_mode != HOME_NETWORK ? option_w.com_time[( pl_w )->pl_no] * 10 : 0 )
#else
#define COM_TIME_ADD( pl_w )	0
#endif

static Uint8 dash_cancel_ck( PLAYER_WORK *pl_w );
static Uint8 sjump_ukemi_ck( PLAYER_WORK *pl_w );
static Uint8 cancel_rule_flags( const PLAYER_WORK *pl_w );
static Uint8 assist_ok_ck( PLAYER_WORK *pl_w );
static Uint8 cpu_partner_sel( PLAYER_WORK *pl_w );
static Uint8 cpu_snapback_sel( PLAYER_WORK *pl_w );
static Uint8 com_nml_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_nml_lever( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_nml_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_nml_sw_all( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_nml_04( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_tame_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_tame_hold( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_tame_release( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_tame_lever( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_tame_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_renda_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_renda_count( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_renda_end( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_rot_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_rot_dir( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_rot_turn( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_seq_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_seq_next( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_seq_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw );
static Uint8 com_hold_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 com_hold_wait( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 com_hold_release( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 com_hold_retry( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 com_sw_ok( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 com_ok( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw );
static Uint8 sp_ok_cut_ck( PLAYER_WORK *pl_w );
static void com_timer_set( PLAYER_WORK *pl_w, COM_WORK *cw );
static int cpu_renda_ck( PLAYER_WORK *pl_w );

#ifdef HOST_PORT
#include "naomi_input.h"
#define host_dash_now( pl )		( ( pl_host_ext_now( pl ) & HOST_DASH ) != 0 )
#define host_sjump_now( pl )	( ( pl_host_ext_now( pl ) & HOST_SJUMP ) != 0 )
#else
#define host_dash_now( pl )		0
#define host_sjump_now( pl )	0
#endif

static int action_pair_ck( const PLAYER_WORK *pl_w, Uint16 pair )
{
	return !pl_w->cpu_flag && button_pair_pressed( pair, BUTTON_GAP_FRAMES,
		pl_w->pl_new_lvbt, pl_w->pl_last_lvbt, pl_w->pl_old_lvbt,
		pl_w->pl_old2_lvbt, pl_w->pl_old3_lvbt ) ;
}

/* Counter-tags retain their original timing. */
static Uint8 sw_pair_ck( PLAYER_WORK *pl_w, Uint16 sw, Uint16 *now )
{
	if( pl_w->cpu_flag ) return 0 ;
	if( ( pl_w->pl_new_lvbt & sw ) != sw ) return 0 ;
	if( ( pl_w->pl_last_lvbt & sw ) == sw ) return 0 ;
	if( pl_w->pl_old2_lvbt & sw ) return 0 ;
	if( now ) *now = pl_w->pl_sw_new ;
	return 1 ;
}

/* During READY only the dash reader can see the two-punch shortcut. The
   normal switch words have already been filtered to directions. */
static Uint8 dash_punch_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw ;

	if( vs_sys_work.ctrl_flag & CTRL_READY ){
		return ( pl_w->pad_sw.now & KEY_PUNCH ) == KEY_PUNCH && ( pl_w->pad_sw.old & KEY_PUNCH ) != KEY_PUNCH ;
	}
	return action_pair_ck( pl_w, KEY_PUNCH ) || sw_now_ck( pl_w, KEY_PUNCH, &sw, 0 ) ;
}

/****************************************************************/
Uint8 pl_dash_ck( PLAYER_WORK *pl_w )
{
	COM_WORK *cw = &pl_w->dash_w ;
	Uint16 sw ;

	cw->ok_flag = 0 ;
	if( pl_w->act_st == N_GUARD || pl_w->act_st == N_AIR_GUARD ){
		if( !dash_cancel_ck( pl_w ) ) return 0 ;
	}
	if( pl_w->target_w->fly_screen_flag ) return ;	/* no value, as in the arcade build */
	if( host_dash_now( pl_w ) || dash_punch_ck( pl_w ) ){
		cw->sw = pl_w->pl_sw_new ;
	} else {
		if( !cw->step ){
			sw = pl_w->pl_sw_now ;
			sw &= ( KEY_FORWARD | KEY_BACK ) ;
			if( !sw ) return 0 ;
			if( sw != pl_w->pl_sw_now ) return 0 ;
			cw->step = 1 ;
			cw->sw = sw ;
			cw->timer = 15 ;
			return 0 ;
		}
		if( -- cw->timer < 0 ){
			cw->step = 0 ;
			return 0 ;
		}
		sw = pl_w->pl_sw_now ;
		sw &= ( KEY_FORWARD | KEY_BACK ) ;
		if( !sw ) return 0 ;
		if( sw != pl_w->pl_sw_now ) return 0 ;
		if( sw != cw->sw ) return 0 ;
		if( pl_w->pl_stance == STANCE_CROUCH ) return 0 ;
	}
	cw->step = 0 ;
	cw->ok_flag = 1 ;
	cw->dir = ( cw->sw & 0x0400 ) >> 10 ;
	return 1 ;
}

/****************************************************************/
Uint8 pl_dash_set( PLAYER_WORK *pl_w )
{
	COM_WORK *cw ;
	Uint8 act ;

	if( ABYSS_CK( pl_w ) ) return 0 ;
	cw = &pl_w->dash_w ;
	if( cw->ok_flag != 1 ) return 0 ;
	cw->ok_flag = 0 ;
	if( !cw->dir ){
		act = 10 ;
	} else {
		if( pl_w->pl_type == PL_ZANGIEF ) return 0 ;
		act = 11 ;
	}
	if( pl_w->act_st != act ) return pl_act_set( pl_w, act ) ;
	return 0 ;
}

/****************************************************************/
/*			The air dashes one jump allows: jump_dash_cnt counts	*/
/*			them. Morrigan has three, everyone else one			*/
/****************************************************************/
Uint8 pl_air_dash_max( const PLAYER_WORK *pl_w )
{
	if( pl_w->pl_type == PL_MORRIGAN ) return 3 ;
	return 1 ;
}

/****************************************************************/
Uint8 pl_air_dash_ck( PLAYER_WORK *pl_w, COM_WORK *cw )
{
	Uint16 sw ;
	Uint16 lever ;
	Float y ;

	int kara_dash ;

	if( pl_w->target_w->fly_screen_flag ) return 0 ;
	y = pl_w->ground_y + air_dash_y_tbl[pl_w->pl_type] * 2.142857f / 256.0f ;
	if( pl_w->pos.y < y ) return 0 ;
	kara_dash = host_dash_now( pl_w ) || ( vs_sys_work.ctrl_flag & CTRL_READY ? dash_punch_ck( pl_w ) : action_pair_ck( pl_w, KEY_PUNCH ) ) ;
	if( kara_dash || sw_now_ck( pl_w, 0x0300, &sw, 0 ) ){
		cw->sw = pl_w->pl_sw_new ;
	} else {
		sw = 0x0800 ;
		if( DASH8_CK( pl_w ) ) sw = 0x3c00 ;
		if( DASH2_CK( pl_w ) ) sw = 0x0c00 ;
		if( !cw->step ){
			if( cw->sw = pl_w->pl_sw_now & sw ){
				cw->timer = 15 ;
				cw->step ++ ;
			}
			return 0 ;
		}
		if( -- cw->timer <= 0 ) return cw->step = 0 ;
		if( !( lever = pl_w->pl_sw_now & sw ) ) return 0 ;
		if( lever != cw->sw ) return 0 ;
	}
	cw->step = 0 ;
	if( pl_w->pl_stance != STANCE_AIR ) return 0 ;
	if( pl_w->routine_1 ) return 0 ;
	if( pl_w->cg_atck_flag & CG_ATCK_ALL ){
		if( !( kara_dash && pl_nml_atck_kara_ok( pl_w ) ) ) return 0 ;
	}
	if( pl_w->jump_dash_cnt >= pl_air_dash_max( pl_w ) ) return 0 ;
	if( pl_w->act_st == N_AIR_DASH ){
		if( pl_w->pl_type != PL_MORRIGAN || pl_w->routine_2 < PL03_AIR_DASH_MOVE ) return 0 ;
		/* hers cancels into the next air dash on a fresh input (the press or the double tap this frame) from the
		   tick she moves: pl_act_set starts the dash over (the speeds and the timer are set again when it starts
		   moving) and air_dash_start reads the stick again */
	}
	if( pl_w->act_st == N_AIR_GUARD ) return 0 ;
	if( pl_w->act_st == N_SPECIAL ) return 0 ;
	if( pl_w->act_st == N_SUPER ) return 0 ;
	if( pl_w->act_st == N_ESCAPE ) return 0 ;
	if( pl_w->act_st == N_CHANGE ) return 0 ;
	if( pl_w->act_st == N_NML_ATCK ){
		if( !( kara_dash && pl_nml_atck_kara_ok( pl_w ) ) ) return 0 ;
		pl_w->cg_atck_flag = 0 ;
		pl_w->atck_flag = 0 ;
	}
	if( !pl_w->fly_flag ) pl_w->jump_dash_cnt ++ ;
	sw = 0x0800 ;
	if( DASH8_CK( pl_w ) ) sw = 0x3c00 ;
	if( DASH2_CK( pl_w ) ) sw = 0x0c00 ;
	pl_w->dir = ( cw->sw & sw ) >> 10 ;
	return pl_act_set( pl_w, N_AIR_DASH ) ;
}

/****************************************************************/
/*			The dash buttons this frame: the dash button, or	*/
/*			both punches together								*/
/****************************************************************/
Uint8 pl_dash_sw_ck( PLAYER_WORK *pl_w )
{
	return ( Uint8 )( host_dash_now( pl_w ) || dash_punch_ck( pl_w ) ) ;
}

/****************************************************************/
Uint8 pl_air_dash_sw_ck( PLAYER_WORK *pl_w )
{
	Float y ;

	int kara_ok ;

	if( pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->pl_stance != STANCE_AIR ) return 0 ;
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	if( pl_w->jump_dash_cnt ) return 0 ;
	if( pl_w->act_st == N_AIR_DASH ) return 0 ;
	if( pl_w->act_st == N_AIR_GUARD ) return 0 ;
	if( pl_w->act_st == N_ESCAPE ) return 0 ;
	if( !pl_w->fly_flag ){
		y = pl_w->ground_y + air_dash_y_tbl[pl_w->pl_type] * 2.142857f / 256.0f ;
		if( pl_w->pos.y < y ) return 0 ;
	}
	if( !( host_dash_now( pl_w ) || dash_punch_ck( pl_w ) ) ) return 0 ;
	kara_ok = pl_nml_atck_kara_ok( pl_w ) ;
	if( !kara_ok ){
		if( ( pl_w->cg_atck_flag & CG_ATCK_ALL ) && pl_w->fly_flag ) return 0 ;
		if( !sp_ok_ck( pl_w ) ) return 0 ;
	} else {
		pl_w->cg_atck_flag = 0 ;
		pl_w->atck_flag = 0 ;
	}
	pl_w->dir = ( pl_w->pl_sw_new & KEY_LEVER ) >> 10 ;
	if( !pl_w->fly_flag ) pl_w->jump_dash_cnt ++ ;
	return pl_act_set( pl_w, N_AIR_DASH ) ;
}

/*==============================================================*/
/*			The Red Pushblock's kick: LK or HK down, and not	*/
/*			down three samples ago (the punches' own chord		*/
/*			window, sw_pair_ck)									*/
/*==============================================================*/
static Uint8 red_push_kick_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->cpu_flag ) return 0 ;
	return ( pl_w->pl_new_lvbt & KEY_KICK & ~pl_w->pl_old2_lvbt ) != 0 ;
}

/*==============================================================*/
/*			In a guard: no dash. A guarded hit (guard_back_flag	*/
/*			20) lets both punches ask for the advancing guard	*/
/*			(-1), or with a kick in the chord the Red			*/
/*			Pushblock (GUARD_BACK_RED); a kick pressed while	*/
/*			the punches are still held turns an ordinary		*/
/*			request red before it starts						*/
/*==============================================================*/
static Uint8 dash_cancel_ck( PLAYER_WORK *pl_w )
{

	if( pl_w->guard_back_flag > 0 ){
		if( !( host_dash_now( pl_w ) || dash_punch_ck( pl_w ) ) ) return 1 ;
		pl_w->guard_back_flag = red_push_kick_ck( pl_w ) ? GUARD_BACK_RED : -1 ;
	} else if( pl_w->guard_back_flag == -1 && ( pl_w->pl_now_lvbt & KEY_KICK ) && red_push_kick_ck( pl_w )
	 && ( ( pl_w->pl_new_lvbt & KEY_PUNCH ) == KEY_PUNCH || host_dash_now( pl_w ) ) ){
		pl_w->guard_back_flag = GUARD_BACK_RED ;
	}
	memset( &pl_w->dash_w, 0, sizeof( COM_WORK ) ) ;
	return 0 ;
}

/* READY uses the same dash readers and command work as each character's
   fight controls, without running the character's combat command table. */
void pl_ready_dash_ck( PLAYER_WORK *pl_w )
{
	COM_WORK *air = 0 ;

	switch( pl_w->pl_type ){
	case PL_KEN :
		pl_w->pl_tbl[TBL_COM_CK]( pl_w ) ;	/* Ken's table has a movement-only branch */
		return ;
	case PL_MORRIGAN :
		air = &pl_w->com_w9 ;
		break ;
	case PL_ANAKARIS :
	case PL_BLACKHEART :
		if( pl_air_dash_sw_ck( pl_w ) ) return ;
		air = &pl_w->com_w12 ;
		break ;
	case PL_VENOM :
	case PL_TRON :
	case PL_CHUN_LI :
		air = &pl_w->com_w12 ;
		break ;
	case PL_ROGUE :
		air = &pl_w->com_w5 ;
		break ;
	case PL_SPIDERMAN :
		air = &pl_w->com_w11 ;
		break ;
	case PL_SONSON :
		air = &pl_w->com_w6 ;
		break ;
	case PL_OMEGA_RED :
		air = &pl_w->com_w3 ;
		break ;
	case PL_DOOM :
	case PL_DHALSIM :
	case PL_STORM :
	case PL_MAGNETO :
	case PL_WAR_MACHINE :
	case PL_IRON_MAN :
		if( pl_air_dash_sw_ck( pl_w ) ) return ;
		break ;
	}
	if( air && pl_air_dash_ck( pl_w, air ) ) return ;
	pl_dash_ck( pl_w ) ;
}

/****************************************************************/
Uint8 pl_sjump_ck( PLAYER_WORK *pl_w )
{
	COM_WORK *cw = &pl_w->sjump_w ;
	Uint16 sw ;

	if( pl_w->routine_1 != PL_NORM ) return sjump_ukemi_ck( pl_w ) ;
	if( !pl_w->hit_stop ){
		/* a super jump input made in the hitstop of a move with a custom jump cancel is kept for the frame the hitstop
		   ends, when the cancel can first come out (pl_sjump_set) */
		if( !( cw->ok_flag == 2 && cw->dir ) ) cw->ok_flag = 0 ;
	}
	cw->dir = ( Uint8 )( pl_w->hit_stop && ( cancel_rule_flags( pl_w ) & 0x01 ) ) ;	/* sjump_w.dir: in such a hitstop */
#ifdef TARGET_DC	/* the training's dummy, set to super jump */
#ifdef HOST_PORT
	if( !tr_dummy_bypass_host && Sys->home_mode == HOME_TRAINING && training_work.stance == 3 && training_work.side == 2 - ( pl_w->pl_index & 1 ) ){
#else
	if( Sys->home_mode == HOME_TRAINING && training_work.stance == 3 && training_work.side == 2 - ( pl_w->pl_index & 1 ) ){
#endif
		cw->step = 0 ;
		cw->ok_flag = 2 ;
		return 1 ;
	}
#endif
	if( host_sjump_now( pl_w ) || action_pair_ck( pl_w, KEY_KICK ) ){
		cw->step = 0 ;
		cw->ok_flag = 2 ;
		return 1 ;
	}
	if( !cw->step ){
		if( pl_w->pl_sw_now & KEY_DOWN ){
			cw->step = 1 ;
			cw->timer = 15 ;
		}
		return 0 ;
	}
	if( -- cw->timer < 0 ){
		cw->step = 0 ;
		return 0 ;
	}
	if( !( pl_w->pl_sw_now & KEY_UP ) ) return 0 ;
	cw->step = 0 ;
	cw->ok_flag = 2 ;
	return 1 ;
}

/* the throw escape: back, down-back, down and a button */
static Uint16 com_ukemi[] = { 3, COM_FREE, 0, 0, KEY_BACK, KEY_DOWN | KEY_BACK, KEY_DOWN, KEY_ATCK } ;

/*==============================================================*/
static Uint8 sjump_ukemi_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->ukemi_flag > 0 ){
#ifdef TARGET_DC	/* the training's dummy recovers by itself */
#ifdef HOST_PORT
		if( Sys->dummy_air_recover && !( tr_dummy_bypass_host && pl_w->pl_no == ( training_work.side > 0 ? 2 - training_work.side : ( ( Sys->play_side & 1 ) ? 1 : 0 ) ) ) ){
#else
		if( Sys->dummy_air_recover ){
#endif
			pl_w->ukemi_flag = -1 ;
			pl_w->atck_level = 1 ;
			return 0 ;
		}
#endif
		if( !com_nml_ck( pl_w, com_ukemi, &pl_w->sjump_w ) ) return 0 ;
		pl_w->ukemi_flag = -1 ;
		com_sw_set( pl_w, &pl_w->sjump_w ) ;
	}
	memset( &pl_w->sjump_w, 0, sizeof( COM_WORK ) ) ;
	return 0 ;
}

/* Custom per-move cancel overrides (bit 0: Jump, bit 1: Special, bit 2: Hyper) */
typedef struct CANCEL_RULE {
	Uint8 pl_type;
	Uint8 act_kind;	/* 0 = atck_no, 1 = pl_sp_type */
	Uint8 move_id;
	Uint8 flags;
	Uint8 vers;	/* LP, LK, HP, HK in bits 0 through 3; 0 matches any. */
} CANCEL_RULE;

static const CANCEL_RULE cancel_rules[] = {
	/* CANCEL_RULES_BEGIN */
	{ PL_KEN            , 1, 0             , 0x06 },	/* Ken sp Hadouken, once the shot is out */
	{ PL_KEN            , 1, 4             , 0x06 },	/* Ken sp Hadouken in the air, once the shot is out */
	{ PL_STRIDER        , 0, ATCK_STAND_HP , 0x01 },	/* Strider Hiryu 02: ATCK_STAND_HP */
	{ PL_STRIDER        , 1, 5             , 0x02 },	/* Strider Hiryu Gram */
	{ PL_STRIDER        , 0, 0x12          , 0x06 },	/* Strider Hiryu 12: pl05_at_dfwd_hk, Crouch HK wit */
	{ PL_STRIDER        , 1, 0             , 0x02 },	/* Strider Hiryu Ame no Murakumo */
	{ PL_STRIDER        , 1, 13            , 0x01 },	/* Strider Hiryu Vajra */
	{ PL_STRIDER        , 1, 7             , 0x02 },	/* Strider Hiryu Air Gram */
	{ PL_CAPTAIN_COMMANDO, 1, 2            , 0x01 },	/* Captain Commando Captain Corridor, on hit */
	/* CANCEL_RULES_END */
	{ 0xff, 0, 0, 0 },
} ;

static Uint8 cancel_rule_flags( const PLAYER_WORK *pl_w )
{
	Uint8 atck_no = ( Uint8 )( pl_w->atck_no & ATCK_NO_MASK ) ;
	Uint8 out = 0 ;
	int i ;
	int n = ( int )( sizeof( cancel_rules ) / sizeof( cancel_rules[0] ) ) ;
#ifdef HOST_PORT
	Uint8 vers = ( Uint8 )( 1 << ( 2 * !!pl_w->atck_level + !!pl_w->atck_pk ) ) ;
#endif

	for( i = 0 ; i < n ; i ++ ){
		const CANCEL_RULE *r = &cancel_rules[i] ;
		if( r->pl_type == 0xff ) break ;
		if( r->pl_type != pl_w->pl_type ) continue ;
#ifdef HOST_PORT
		if( r->vers && !( r->vers & vers ) ) continue ;
#endif
		if( r->act_kind == 1 ){
			if( pl_w->act_st == N_SPECIAL && r->move_id == pl_w->pl_sp_type ) out |= r->flags ;
		} else {
			/* only while the normal is out: atck_no keeps its value after the move ends, until the next attack */
			if( ( pl_w->act_st == N_NML_ATCK || pl_w->act_st == N_CMD_ATCK ) && r->move_id == atck_no ) out |= r->flags ;
		}
	}
	return out ;
}

/* Normal-into-normal cancel rules, per character.
   A source move (atck_no) with any rule here is a whitelist: while it is the move out and has hit
   or been blocked, only the listed targets may be cancelled into, and its chain_tbl is ignored.
   A source with no rule keeps its chain_tbl. The empty table changes nothing.
   A target is the input that starts it, not the move number: the stance (NML_STAND, NML_CROUCH,
   NML_AIR), P or K, the strength, and the stick directions that count as it. The strength is
   NML_H for HP/HK; LP/LK give NML_M if the source lists it, else NML_L (the buttons have no medium
   of their own: it comes only from a chain). A direction a character gives a command normal of its
   own (6HP, 4HK, j.2HK ...) is left out of its plain normals' NML_DIR_ keys. */
#define NML_STAND		STANCE_STAND
#define NML_CROUCH		STANCE_CROUCH
#define NML_AIR			STANCE_AIR
#define NML_P			0
#define NML_K			1
#define NML_L			0
#define NML_M			1
#define NML_H			2
#define NML_TGT( stance, pk, lv )	( ( ( ( stance ) * 2 + ( pk ) ) * 3 ) + ( lv ) )
#define NML_DIR_N		0x01	/* neither forward nor back (and not up or down in the air) */
#define NML_DIR_F		0x02	/* in the air, not up or down too (nml_dir_cls reads those first there) */
#define NML_DIR_B		0x04	/* the same */
#define NML_DIR_U		0x08	/* in the air only */
#define NML_DIR_D		0x10	/* in the air only */
#define NML_DIR_ANY		0x1f
/* rbeat_cmd_nmls[] only, on an air row whose dirs has NML_DIR_F: the button tests forward before up or down, so
   up-forward (UF) or down-forward (DF) gives this move too, and nml_dir_cls (pl_act.c) counts that diagonal as F */
#define NML_DIR_UF		0x20
#define NML_DIR_DF		0x40

typedef struct NML_CANCEL_RULE {
	Uint8 pl_type;
	Uint8 src;	/* the source's atck_no */
	Uint8 tgt;	/* NML_TGT of the target */
	Uint8 dirs;	/* the NML_DIR_ keys that give it */
} NML_CANCEL_RULE;

static const NML_CANCEL_RULE nml_cancel_rules[] = {
	/* NML_CANCEL_RULES_BEGIN */
	/* NML_CANCEL_RULES_END */
	{ 0xff, 0, 0, 0 },
} ;

/* Reverse beat, every character (after Melty Blood's): a fighter may cancel any of its ground normals
   into any other not yet used in the string, heavier into lighter too (pl_nml_atck_ck, pl_act.c). A
   cancel into a lighter normal on hit is a reverse beat: every later hit of that combo does pct percent
   of its damage (dm_calc, pl_dmg.c). The percent follows the character's original chain (the user,
   2026-12-14): the fewer normals the game let it chain, the more reverse beat adds to its strings, so the
   heavier the penalty. A chain table that gives the full six normals (Strider) gets RBEAT_DEFAULT_PCT; each
   normal the longest chain lacks takes RBEAT_CHAIN_STEP_PCT more off. A ground string reads the ground chain,
   an air string the chain of its jump (rbeat_chain_len).
   A row of rbeat_rules[] overrides it for one character: pct 1 to 100 (100 for no penalty), or 0 to turn
   reverse beat off for that character (its strings are the game's chains). Per-character tuning waits for
   the open beta. */
#define RBEAT_DEFAULT_PCT	80
#define RBEAT_CHAIN_STEP_PCT	5

/* The longest chain, in normals, that each character's original chain tables allow (lp_tbl to hk_tbl, j_ and sj_
   ones, or nml_tbl and jump_tbl, in its s_plXX.c), by pl_type: on the ground, in a normal jump and in a super jump
   (sjump_flag, which picks the air table in the character's own code). 6: LP > LK > MP > MK > HP > HK (Strider,
   Morrigan, Ken); 5: the same without HP > HK (Wolverine, Anakaris); 3: light > medium > heavy (Ryu, Akuma); 2: light
   > medium or light > heavy, no medium into heavy (Magneto, Zangief); 0: no table read (Abyss), RBEAT_DEFAULT_PCT.
   An air string takes the number of its own jump (the user, 2026-12-14: air combos are free of the ground chain's
   scaling unless the air chain is limited too): Magneto chains all six in the air, Ryu three in a normal jump and
   six in a super jump. */
static const Uint8 rbeat_chain_len[][3] = {
	/* RBEAT_CHAIN_LEN_BEGIN */
	{ 3, 3, 6 },	/* 00 Ryu */
	{ 2, 2, 3 },	/* 01 Zangief */
	{ 3, 3, 6 },	/* 02 Guile */
	{ 6, 6, 6 },	/* 03 Morrigan */
	{ 5, 3, 6 },	/* 04 Anakaris */
	{ 6, 6, 6 },	/* 05 Strider Hiryu */
	{ 5, 3, 6 },	/* 06 Cyclops */
	{ 5, 5, 5 },	/* 07 Wolverine */
	{ 6, 6, 6 },	/* 08 Psylocke */
	{ 3, 3, 6 },	/* 09 Iceman */
	{ 6, 3, 6 },	/* 0a Rogue */
	{ 3, 3, 6 },	/* 0b Captain America */
	{ 3, 5, 5 },	/* 0c Spider Man */
	{ 2, 3, 6 },	/* 0d Hulk */
	{ 2, 2, 5 },	/* 0e Venom */
	{ 3, 3, 5 },	/* 0f Doctor Doom */
	{ 2, 2, 6 },	/* 10 Tron Bonne */
	{ 3, 3, 6 },	/* 11 Jill */
	{ 3, 3, 6 },	/* 12 Hayato */
	{ 6, 6, 6 },	/* 13 Ruby Heart */
	{ 6, 6, 6 },	/* 14 Sonson */
	{ 2, 2, 6 },	/* 15 Amingo */
	{ 5, 3, 6 },	/* 16 Marrow */
	{ 3, 3, 6 },	/* 17 Cable */
	{ 0, 0, 0 },	/* 18 Abyss Form 1 */
	{ 0, 0, 0 },	/* 19 Abyss Form 2 */
	{ 0, 0, 0 },	/* 1a Abyss Form 3 */
	{ 6, 6, 6 },	/* 1b Chun Li */
	{ 3, 3, 5 },	/* 1c Mega Man */
	{ 3, 3, 6 },	/* 1d Roll */
	{ 3, 3, 6 },	/* 1e Akuma */
	{ 5, 3, 6 },	/* 1f B B Hood */
	{ 6, 6, 6 },	/* 20 Felicia */
	{ 3, 3, 6 },	/* 21 Charlie */
	{ 3, 3, 6 },	/* 22 Sakura */
	{ 3, 3, 6 },	/* 23 Dan */
	{ 3, 3, 6 },	/* 24 Cammy */
	{ 3, 3, 6 },	/* 25 Dhalsim */
	{ 3, 3, 6 },	/* 26 M Bison */
	{ 6, 6, 6 },	/* 27 Ken */
	{ 6, 6, 6 },	/* 28 Gambit */
	{ 2, 2, 6 },	/* 29 Juggernaut */
	{ 6, 6, 6 },	/* 2a Storm */
	{ 3, 6, 6 },	/* 2b Sabretooth */
	{ 2, 6, 6 },	/* 2c Magneto */
	{ 2, 2, 5 },	/* 2d Shuma Gorath */
	{ 6, 5, 6 },	/* 2e War Machine */
	{ 2, 2, 6 },	/* 2f Silver Samurai */
	{ 3, 3, 6 },	/* 30 Omega Red */
	{ 3, 3, 6 },	/* 31 Spiral */
	{ 2, 2, 6 },	/* 32 Colossus */
	{ 6, 5, 6 },	/* 33 Iron Man */
	{ 2, 2, 6 },	/* 34 Sentinel */
	{ 2, 2, 5 },	/* 35 Blackheart */
	{ 6, 6, 6 },	/* 36 Thanos */
	{ 2, 2, 6 },	/* 37 Jin */
	{ 6, 3, 6 },	/* 38 Captain Commando */
	{ 5, 5, 5 },	/* 39 Wolverine Bone */
	{ 3, 3, 6 },	/* 3a Servbot */
	/* RBEAT_CHAIN_LEN_END */
} ;
typedef struct RBEAT_RULE {
	Uint8 pl_type;
	Uint8 pct;	/* the damage percent of the hits after a reverse beat */
} RBEAT_RULE;

static const RBEAT_RULE rbeat_rules[] = {
	/* REVERSE_BEAT_BEGIN */
	/* REVERSE_BEAT_END */
	{ 0xff, 0 },
} ;

/* The character's reverse-beat damage percent: its row's, else the one its original chain gives where it is
   (RBEAT_DEFAULT_PCT less RBEAT_CHAIN_STEP_PCT for each normal short of six: the ground chain on the ground, the
   jump's chain in STANCE_AIR); 0 if a row turns it off */
Uint8 pl_rbeat_pct( const PLAYER_WORK *pl_w )
{
	const RBEAT_RULE *r ;
	Uint8 n ;

	for( r = rbeat_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type == pl_w->pl_type ) return r->pct ;
	}
	/* Silver Samurai with the lightning element on (Toki-Rai, elem 1): his code chains every normal, on the ground
	   and in either jump, through the super jump's tables (nml_atck and jump_atck, s_pl2f.c), so that chain (six
	   normals, 80%) is read wherever he is (the user, 2026-12-14) */
	n = pl_w->pl_type < sizeof( rbeat_chain_len ) / sizeof( rbeat_chain_len[0] )
		? rbeat_chain_len[pl_w->pl_type][( pl_w->pl_type == PL_SILVER_SAMURAI && PL2F_LW( pl_w )->elem == 1 ) ? 2
			: pl_w->pl_stance != STANCE_AIR ? 0 : pl_w->sjump_flag ? 2 : 1] : 0 ;
	if( !n || n > 6 ) return RBEAT_DEFAULT_PCT ;
	return RBEAT_DEFAULT_PCT - RBEAT_CHAIN_STEP_PCT * ( 6 - n ) ;
}

/* Chains on or off, per character: every character's chains are on. A row of chain_off_rules[] turns them off for
   one character: its chain_tbl is then never used for a normal-into-normal cancel (pl_nml_atck_ck and rbeat_level,
   pl_act.c), on the ground or in the air. Normal-cancel rules and reverse beat still work; a target combo that only
   chain_tbl gave is lost. */
typedef struct CHAIN_OFF_RULE {
	Uint8 pl_type;
} CHAIN_OFF_RULE;

static const CHAIN_OFF_RULE chain_off_rules[] = {
	/* CHAIN_RULES_BEGIN */
	/* CHAIN_RULES_END */
	{ 0xff },
} ;

/* 1 if the character's chain_tbl may be used (no row of chain_off_rules[] names it), 0 if its chains are off */
Uint8 pl_chain_on( const PLAYER_WORK *pl_w )
{
	const CHAIN_OFF_RULE *r ;

	for( r = chain_off_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type == pl_w->pl_type ) return 0 ;
	}
	return 1 ;
}

/* The characters' command normals in a reverse-beat string: the stick classes (NML_DIR_) in which a button gives a
   move of its own, not the plain normal (the character's atck_set picks it from atck_lever). A plain normal leaves
   these classes free in a string (rbeat_mark, pl_act.c), so the command normal can still follow it, and a command
   normal in a string may be cancelled on hit or block even where its frames say CG_ATCK_NG (rb_cmd,
   pl_nml_atck_ck). One row per command normal, every character but Abyss: a move given by two stick classes is
   one row with both (B.B. Hood's 6HP and 4HP), and rows of one character with the same non-zero grp give the same
   move (Anakaris's air kicks); each move is used once per string, whichever of its inputs started it (rbeat_mark).
   A ground command normal that leaves the ground (Guile's 4LK and 4HK) may be cancelled into an air normal
   (rbeat_air_ck, pl_act.c). A ground row's move is told from the plain normal by its atck_no not being the plain
   one; an air row (NML_AIR) names the atck_no its move has, since many plain air normals have numbers of their own
   (Ryu's j.MP and j.HK) and a dive with a height limit gives the plain normal when too low (Wolverine's j.2HK). In
   the air, nml_dir_cls (pl_act.c) reads up and down before forward and back, as most air command normals test
   KEY_DOWN or KEY_UP, so j.1HK is a D input; where a button tests forward first, its F row has NML_DIR_UF or
   NML_DIR_DF and that diagonal counts as F (pl_rbeat_fwd_first: Zangief's and Colossus's j.9HP and j.3HP, Chun-Li's
   j.9HK give the forward move). Left out: a stick class that keeps the plain normal's atck_no
   (Anakaris's HK forward or back slides the same kick, Omega Red's 2HK aims its shot, Rogue's 6HP with Juggernaut's
   power changes only the animation; in the air Guile's and Storm's up or down normals change only the picture, and
   Rogue's j.2HK dives with the plain j.HK's number), moves picked by distance or state, not the stick (Dhalsim's far
   air normals, Captain America's shield), and the dash's own attacks (B.B. Hood's nml_atck_dash). The down-forward command attack (cmd_atck_sw_tbl,
   N_CMD_ATCK) starts only from neutral and is not one: during a normal, down-forward and its button give the normal
   path's move. */
typedef struct RBEAT_CMD_NML {
	Uint8 pl_type;
	Uint8 tgt;	/* NML_TGT of the plain normal it shares its button with */
	Uint8 dirs;	/* the NML_DIR_ keys that give the command normal */
	Uint8 grp;	/* 0, or a number the character's rows that give the same move share */
	Uint8 atck;	/* an air row: the atck_no the command normal has; 0 on the ground */
} RBEAT_CMD_NML;

static const RBEAT_CMD_NML rbeat_cmd_nmls[] = {
	{ PL_RYU, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl00_at_fwd_hp_1 (stand_punch) */
	{ PL_RYU, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl00_at_fwd_hk (stand_kick) */
	{ PL_ZANGIEF, NML_TGT( NML_STAND, NML_P, NML_L ), NML_DIR_B },	/* 4LP: pl01_at_back_lp, a step and a punch */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl02_at_fwd_hp */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_B },	/* 4HP: pl02_at_back_hp */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_L ), NML_DIR_B },	/* 4LK: pl02_at_back_lk */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl02_at_fwd_hk */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl02_at_back_hk */
	{ PL_MORRIGAN, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_B },	/* 1HP: pl03_at_dback_hp */
	{ PL_MORRIGAN, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl03_at_fwd_hk */
	{ PL_ANAKARIS, NML_TGT( NML_STAND, NML_K, NML_L ), NML_DIR_B },	/* 4LK: pl04_at_back_lk */
	{ PL_STRIDER, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_F },	/* 3HK: pl05_at_dfwd_hk, the slide */
	{ PL_WOLVERINE, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_F },	/* 3HP: atck_no 0x12 (crouch_punch) */
	{ PL_PSYLOCKE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl08_at_fwd_hk */
	{ PL_PSYLOCKE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl08_at_back_hk */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_L ), NML_DIR_B },	/* 4LP: pl12_at_back_lp */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl12_at_fwd_hp */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_B },	/* 4HP: pl12_at_back_hp, only while no light or medium is in the string (weak_flag); else the plain 5HP */
	{ PL_SONSON, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl14_at_fwd_hp */
	{ PL_CABLE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl17_at_fwd_hk */
	{ PL_CHUN_LI, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl1b_at_fwd_hp */
	{ PL_CHUN_LI, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_B },	/* 1HK: pl1b_at_downback_hk (not for the CPU) */
	{ PL_AKUMA, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl1e_at_fwd_hp_1 */
	{ PL_AKUMA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl1e_at_fwd_hk */
	{ PL_BB_HOOD, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F | NML_DIR_B },	/* 6HP or 4HP: pl1f_at_fwd_hp, a hop attack */
	{ PL_BB_HOOD, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: atck_no 0x13 (stand_kick) */
	{ PL_BB_HOOD, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_B },	/* 1HK: atck_no 0x14 (crouch_kick) and a shot; her 1LK and 1MK are her plain 2LK and 2MK */
	{ PL_FELICIA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl20_at_back_hk_1 */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl21_at_fwd_hp */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl21_at_fwd_hk */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl21_at_back_hk */
	{ PL_SAKURA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl22_at_fwd_hk */
	{ PL_CAMMY, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl24_at_back_hk */
	{ PL_KEN, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl27_at_fwd_hk_1 */
	{ PL_JUGGERNAUT, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl29_at_fwd_hp */
	{ PL_THANOS, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl36_at_back_hk */
	{ PL_BONE_WOLVERINE, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_F },	/* 3HP: atck_no 0x12 (crouch_punch) */
	/* the air (jump_punch, jump_kick, jump_atck): the atck_no each one has */
	{ PL_RYU, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, 0x18 },	/* j.8MK: pl00_at_jup_mk */
	{ PL_RYU, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl00_at_jump_hk_b) */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_L ), NML_DIR_D, 0, 0x15 },	/* j.2LP: pl01_at_jdown_lp, the dive */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_U, 0, 0x13 },	/* j.8MP: pl01_at_jup_mp */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F | NML_DIR_UF | NML_DIR_DF, 0, 0x12 },	/* j.6HP, j.9HP or j.3HP: pl01_at_jfwd_hp (HP tests forward first) */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x14 },	/* j.2HP: pl01_at_jdown_hp */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x16 },	/* j.2LK: pl01_at_jdown_lk */
	{ PL_MORRIGAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl03_at_jdown_hk, stops the jump */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 1, 0x14 },	/* j.2K, any kick: pl04_at_jdown_k, the drop */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 1, 0x14 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 1, 0x14 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 1, 0x15 },	/* j.1K or j.3K: pl04_at_jdiag_k, the same use as j.2K */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 1, 0x15 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 1, 0x15 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_F, 2, 0x19 },	/* j.6K, any kick, the stick forward only: pl04_at_jfwd_k, the dive */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_F, 2, 0x19 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_F, 2, 0x19 },
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_D, 0, 0x12 },	/* j.2MP: pl06_at_jdown_mp */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl06_at_jdown_hp */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x14 },	/* j.2LK: pl06_at_jdown_lk */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 0, 0x15 },	/* j.2MK: pl06_at_jdown_mk */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x16 },	/* j.2HK: pl06_at_jdown_hk */
	{ PL_WOLVERINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: atck_no 19, the dive, higher than 240 over the ground */
	{ PL_PSYLOCKE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HK: pl08_at_jup_hk */
	{ PL_ICEMAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x41 },	/* j.2HP: pl09_at_jdown_hp */
	{ PL_ICEMAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl09_at_jdown_hk */
	{ PL_CAPTAIN_AMERICA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x1e },	/* j.2HK: pl0b_at_jdown_hk */
	{ PL_CAPTAIN_AMERICA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x1f },	/* j.8HK: pl0b_at_jup_hk */
	{ PL_DOOM, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, ATCK_JUMP_HK },	/* j.2HK: ATCK_JUMP_HK, the dive, high enough (his plain j.HK is pl0f_at_air_hk) */
	{ PL_HAYATO, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x14 },	/* j.2HK: pl12_at_jdown_hk, the dive */
	{ PL_CHUN_LI, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: pl1b_at_jdown_hk, the stomp */
	{ PL_CHUN_LI, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_F | NML_DIR_UF, 0, 0x14 },	/* j.6HK or j.9HK: pl1b_at_jfwd_hk (HK tests down, then forward: j.3HK is her j.2HK) */
	{ PL_ROLL, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HK: pl1d_at_jup_hk */
	{ PL_AKUMA, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, ATCK_JUMP_MK },	/* j.8MK: ATCK_JUMP_MK (his plain j.MK is pl1e_at_jump_mk) */
	{ PL_AKUMA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl1e_at_jump_hk) */
	{ PL_CHARLIE, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x15 },	/* j.2LK: pl21_at_jdown_lk */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HP: pl25_at_jdown_hp */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x13 },	/* j.2LK: pl25_at_jdown_lk, the drill */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 0, 0x14 },	/* j.2MK: pl25_at_jdown_mk, the drill */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl25_at_jdown_hk, the drill */
	{ PL_KEN, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, ATCK_JUMP_MK },	/* j.8MK: ATCK_JUMP_MK (his plain j.MK is pl27_at_jump_mk2) */
	{ PL_KEN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl27_at_jump_hk2) */
	{ PL_MAGNETO, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x12 },	/* j.2LK: pl2c_at_jdown_lk, the dive */
	{ PL_SHUMA_GORATH, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x13 },	/* j.8HP: atck_no 19 */
	{ PL_SHUMA_GORATH, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: atck_no 18, the dive, higher than 88 over the ground */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HP: pl2e_at_jup_hp */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl2e_at_jdown_hp */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x14 },	/* j.8HK: pl2e_at_jup_hk */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl2e_at_jdown_hk, the dive, high enough */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_D, 0, 0x12 },	/* j.2MP: pl31_at_jdown_mp */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl31_at_jdown_hp */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, 0x14 },	/* j.8MK: pl31_at_jup_mk */
	{ PL_COLOSSUS, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F | NML_DIR_UF | NML_DIR_DF, 0, 0x12 },	/* j.6HP, j.9HP or j.3HP: pl32_at_jfwd_hp (HP tests forward only) */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HP: pl33_at_jup_hp */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl33_at_jdown_hp */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x14 },	/* j.8HK: pl33_at_jup_hk */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl33_at_jdown_hk, the dive, high enough */
	{ PL_THANOS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl36_at_jdown_hk, the stomp, high enough */
	{ PL_JIN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl37_at_jdown_hk, the dive, high enough */
	{ PL_CAPTAIN_COMMANDO, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F, 0, 0x12 },	/* j.6HP: pl38_at_jfwd_hp */
	{ PL_CAPTAIN_COMMANDO, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x13 },	/* j.8HP or j.9HP: pl38_at_jup_hp */
	{ PL_BONE_WOLVERINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: atck_no 19, the dive, higher than 240 over the ground */
	{ 0xff, 0, 0, 0, 0 },
} ;

/* The command normal an input (stance, P or K, strength, stick class as nml_dir_cls gives it) gives: 0 if it is none
   of the character's own, else a number every input that gives the same move shares (its row's, or its group's) */
Uint8 pl_rbeat_cmd_key( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls )
{
	const RBEAT_CMD_NML *r ;
	Uint8 i ;

	for( r = rbeat_cmd_nmls, i = 1 ; r->pl_type != 0xff ; r ++, i ++ ){
		if( r->pl_type == pl_w->pl_type && r->tgt == NML_TGT( stance, pk, lv ) && ( r->dirs >> dircls & 1 ) ) return r->grp ? ( Uint8 )( 0x80 | r->grp ) : i ;
	}
	return 0 ;
}

/* The key of the air command normal (an NML_AIR row) of button P or K and strength lv whose atck_no is atck: 0 if none
   (the plain air normal) */
Uint8 pl_rbeat_cmd_atck_key( const PLAYER_WORK *pl_w, Uint8 pk, Uint8 lv, Uint8 atck )
{
	const RBEAT_CMD_NML *r ;
	Uint8 i ;

	for( r = rbeat_cmd_nmls, i = 1 ; r->pl_type != 0xff ; r ++, i ++ ){
		if( r->pl_type == pl_w->pl_type && r->tgt == NML_TGT( NML_AIR, pk, lv ) && r->atck && r->atck == atck ) return r->grp ? ( Uint8 )( 0x80 | r->grp ) : i ;
	}
	return 0 ;
}

/* 1 if the character's air button (P or K, heavy or light) tests forward before up (up 1) or down (up 0), so that diagonal
   gives the forward move: an NML_AIR row of that button has NML_DIR_UF or NML_DIR_DF */
Uint8 pl_rbeat_fwd_first( const PLAYER_WORK *pl_w, Uint8 pk, Uint8 heavy, Uint8 up )
{
	const RBEAT_CMD_NML *r ;
	Uint8 lv ;

	for( r = rbeat_cmd_nmls ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type != pl_w->pl_type || !( r->dirs & ( up ? NML_DIR_UF : NML_DIR_DF ) ) ) continue ;
		for( lv = heavy ? NML_H : NML_L ; lv <= ( heavy ? NML_H : NML_M ) ; lv ++ ){
			if( r->tgt == NML_TGT( NML_AIR, pk, lv ) ) return 1 ;
		}
	}
	return 0 ;
}

/* 1 if the input is a command normal of the character's own */
Uint8 pl_rbeat_cmd_ck( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls )
{
	return pl_rbeat_cmd_key( pl_w, stance, pk, lv, dircls ) != 0 ;
}

Uint8 pl_nml_rule_src_ck( const PLAYER_WORK *pl_w )
{
	Uint8 src = ( Uint8 )( pl_w->atck_no & ATCK_NO_MASK ) ;
	const NML_CANCEL_RULE *r ;

	for( r = nml_cancel_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type == pl_w->pl_type && r->src == src ) return 1 ;
	}
	return 0 ;
}

/* The strength the source lets this press cancel into: 0 to 2, -1 if its rules allow nothing here.
   heavy: HP or HK was pressed. dircls: 0 N, 1 F, 2 B, 3 U, 4 D (pl_act.c nml_dir_cls). */
Sint8 pl_nml_rule_level( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 heavy, Uint8 dircls )
{
	Uint8 src = ( Uint8 )( pl_w->atck_no & ATCK_NO_MASK ) ;
	const NML_CANCEL_RULE *r ;
	Sint8 lv ;

	for( lv = heavy ? NML_H : NML_M ; lv >= ( heavy ? NML_H : NML_L ) ; lv -- ){
		for( r = nml_cancel_rules ; r->pl_type != 0xff ; r ++ ){
			if( r->pl_type != pl_w->pl_type || r->src != src ) continue ;
			if( r->tgt != NML_TGT( stance, pk, lv ) ) continue ;
			if( r->dirs & ( 1 << dircls ) ) return lv ;
		}
	}
	return -1 ;
}

/* "From" limits of the normal cancels, per character: the other direction of nml_cancel_rules[]. A target normal
   (NML_TGT, pressed with a stick class in dirs) with at least one row here can be cancelled into only from the
   listed sources (src, an atck_no): on every cancel path of pl_nml_atck_ck (pl_act.c): chain_tbl, reverse beat and
   the normal-cancel rules. A start from neutral is never limited. A command normal is its plain NML_TGT with the
   stick classes that give it, as in nml_cancel_rules[]. The empty table changes nothing. */
typedef struct NML_FROM_RULE {
	Uint8 pl_type;
	Uint8 tgt;	/* NML_TGT of the target */
	Uint8 dirs;	/* the NML_DIR_ keys of the target this row limits */
	Uint8 src;	/* an atck_no the target may be cancelled into from */
} NML_FROM_RULE;

static const NML_FROM_RULE nml_from_rules[] = {
	/* NML_FROM_RULES_BEGIN */
	/* NML_FROM_RULES_END */
	{ 0xff, 0, 0, 0 },
} ;

/* 1 if the normal in progress (atck_no) may be cancelled into the target (stance, P or K, strength, stick class as
   nml_dir_cls gives it): the target has no from-row for that class, or one of them lists atck_no; 0 if refused */
Uint8 pl_nml_from_ck( const PLAYER_WORK *pl_w, Uint8 stance, Uint8 pk, Uint8 lv, Uint8 dircls )
{
	Uint8 src = ( Uint8 )( pl_w->atck_no & ATCK_NO_MASK ), tgt = ( Uint8 )NML_TGT( stance, pk, lv ), limited = 0 ;
	const NML_FROM_RULE *r ;

	for( r = nml_from_rules ; r->pl_type != 0xff ; r ++ ){
		if( r->pl_type != pl_w->pl_type || r->tgt != tgt || !( r->dirs >> dircls & 1 ) ) continue ;
		if( r->src == src ) return 1 ;
		limited = 1 ;
	}
	return !limited ;
}

Uint8 pl_cancel_jump_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	if( !( cancel_rule_flags( pl_w ) & 0x01 ) ) return 0 ;
	if( !pl_w->hit_flag || ( pl_w->hit_flag & HR_GUARD ) ) return 0 ;
	if( pl_w->target_w && pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ){
		return ( Uint8 )pl_air_jump_ck( pl_w ) ;
	}
	if( !( pl_w->pl_sw_new & KEY_UP ) ) return 0 ;
	/* a normal jump, or a super jump on a super jump input (pl_sjump_ck) */
	if( pl_w->sjump_w.ok_flag == 2 ){
		pl_w->sjump_w.ok_flag = 0 ;
		return pl_act_set( pl_w, N_SJUMP ) ;
	}
	return pl_act_set( pl_w, N_JUMP ) ;
}

/****************************************************************/
Uint8 pl_sjump_set( PLAYER_WORK *pl_w )
{
	COM_WORK *cw = &pl_w->sjump_w ;
	HIT_DATA *hd ;
	PLAYER_WORK *em ;
	/* a custom jump cancel (cancel_rules bit 0) lets a super jump input cancel the move once it has hit; up alone gives
	   a normal jump (pl_cancel_jump_ck) */
	Uint8 custom_jump = ( Uint8 )( ( cancel_rule_flags( pl_w ) & 0x01 ) && pl_w->hit_flag && !( pl_w->hit_flag & HR_GUARD ) ) ;

	if( cw->ok_flag != 2 ){
		if( ( Sint8 )( pl_w->cg_atck_flag & CG_ATCK_ALL ) >= 0 ) return 0 ;
		if( !pl_w->hit_flag ) return 0 ;
		if( pl_w->hit_flag & HR_GUARD ) return 0 ;
		if( !( pl_w->pl_sw_new & KEY_UP ) ) return 0 ;
		if( 1 ) hd = &pl_w->hit_data_tbl[pl_w->atck_no & ATCK_NO_MASK] ;
		else hd = &pl_w->hit_data_tbl[pl_w->atck_no & ATCK_NO_MASK] ;
		if( !( hd->hit_flag & BLACK_COMBO ) ){
			if( hd->power <= 10 ) return 0 ;
			if( ( ( ( Uint8 )hd->vector + 3 ) & 31 ) > 5 ) return 0 ;
			em = pl_w->em_w ;
			if( em->chain_no ) em = pl_w->target_w ;
			if( em->pl_stance != STANCE_AIR ) return 0 ;
		}
	}
	if( vs_sys_work.vs_st < VS_FIGHT ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ) return 0 ;
	if( !custom_jump && ( pl_w->cg_atck_flag & CG_ATCK_ALL ) ){
		if( ( pl_w->cg_atck_flag & CG_ATCK_ALL ) != CG_ATCK_ON ) return 0 ;
		if( !pl_w->hit_flag || ( pl_w->hit_flag & HR_GUARD ) ) return 0 ;
	}
	if( pl_w->target_w->fly_screen_flag ) return 0 ;
	cw->ok_flag = 0 ;
	return pl_act_set( pl_w, N_SJUMP ) ;
}

/****************************************************************/
Uint8 pl_v_combi_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw ;
	PLAYER_WORK *mw ;
	int lvl ;
	int i, n ;
	Uint8 bit ;

	if( pl_w->cpu_flag && pl_w->cpu_sp_flag && pl_w->cpu_sp_no == 126 ){
	} else if( !sw_on_ck( pl_w, 0x0090, &sw ) ) return 0 ;
	if( !sp_ok_ck( pl_w ) ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ) return 0 ;
	if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
	if( vs_sys_work.be_cnt[pl_w->pl_no] > 1 ) return 0 ;
	if( !( lvl = *pl_w->gauge_level ) ) return 0 ;
	if( pl_w->team_ng_timer ) return 0 ;
	if( lvl > 3 ) lvl = 3 ;
	n = 1 ;
	bit = 1 << pl_w->work_no / 2 ;
	i = 1 ;
	while( i < 3 && n < lvl ){
		mw = vs_sys_w->team_w[pl_w->pl_no][i] ;
		if( mw->vital_new > 0 && !mw->vital_red_wait ){
			n ++ ;
			bit |= 1 << mw->work_no / 2 ;
		}
		i ++ ;
	}
	pl_w->v_combi_cnt = n ;
	pl_w->hyper_team_bit = bit ;
	pl_w->change_req = 4 ;
	return 1 ;
}

/* a partner called in: 1 and 2 tag partner 1 or 2 in, 3 and 4 call them as an assist */
/*==============================================================*/
static Uint16 assist_dir_latched[2][2] ;

/* The assist button stays pending for this many frames waiting for the call to be allowed */
#define ASSIST_PEND_FRAMES	16
/* An extra assist reads up/down only on the frame the button is pressed, plus this many frames
   after it so a slightly late direction still counts as pressed together with the button. */
#define ASSIST_DIR_GRACE	2

static int partner_ck( PLAYER_WORK *pl_w, Uint8 no )
{
	int throw_assist = no >= 3 && pl_w->routine_1 == PL_CATCH ;
	Uint8 idx = no ;
	Uint8 slot = ( no >= 3 ) ? ( no - 3 ) : 0 ;
	Sint8 *cnt ;
	Uint16 sw ;
	Uint16 latched_dir = 0 ;
	Uint16 live_dir = 0 ;

	if( no == 1 ){
		cnt = &pl_w->change_timer[0] ;
		sw = 0x0080 ;
	} else if( no == 2 ){
		cnt = &pl_w->change_timer[1] ;
		sw = 0x0010 ;
	} else {
		if( no == 3 ){
			cnt = &pl_w->assist_timer[0] ;
			sw = 0x0080 ;
			idx -= 2 ;
		} else {
			cnt = &pl_w->assist_timer[1] ;
			sw = 0x0010 ;
			idx -= 2 ;
		}
	}
	if( no >= 3 ){
		PLAYER_WORK *nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
		if( pl_active_tag_pending_ck( pl_w->pl_no ) ) return 0 ;
		if( !nw->vital_new && !nw->be_flag ) nw = vs_sys_w->team_w[pl_w->pl_no][idx ^ 3] ;
		if( nw->be_flag && nw->team_type == 8 ){
			*cnt = 0 ;
			assist_dir_latched[pl_w->pl_no][slot] = 0 ;
			if( pl_w->cpu_flag || !( pl_w->pl_now_lvbt & sw ) ) return 0 ;
			if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
#ifdef TARGET_DC
			if( Sys->partner_ng ) return 0 ;
#endif
			if( pl_w->team_ng_timer ) return 0 ;	/* a counter-tag partner before its full control may not tag */
			if( pl_w->target_w->fly_screen_flag ) return 0 ;
			if( pl_w->vital_new <= 0 || pl_w->routine_1 != PL_NORM
			 || pl_w->act_st == N_DOWN || pl_w->act_st == N_DIZZY || pl_w->act_st == N_CHANGE ) return 0 ;
			if( ( pl_w->act_st == N_GUARD && ( pl_w->guard_timer || pl_w->routine_2 == 3 ) )
			 || ( pl_w->act_st == N_AIR_GUARD && ( pl_w->guard_timer || pl_w->routine_2 == 2 ) ) ) return 0 ;
			if( !nw->disp_flag || nw->vital_new <= 0 || nw->routine_1 != PL_NORM
			 || nw->act_st == N_DOWN || ( nw->act_st == N_CHANGE && nw->change_type == 2 ) ) return 0 ;
			if( !pl_active_tag_ok_ck( nw ) ) return 0 ;
			if( !pl_gauge_pay( pl_w, 72 ) ) return 0 ;
			pl_active_tag_req_set( pl_w->pl_no, nw->team_no ) ;
			return 1 ;
		} else if( pl_w->act_st == N_SUPER ){
			*cnt = 0 ;
			assist_dir_latched[pl_w->pl_no][slot] = 0 ;
			if( pl_w->cpu_flag || !( pl_w->pl_now_lvbt & sw ) ) return 0 ;
			if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
#ifdef TARGET_DC
			if( Sys->partner_ng || Sys->one_char ) return 0 ;
#endif
			if( vs_sys_work.game_stop || pl_w->hyper_stop_flag ) return 0 ;
			if( ( vs_sys_work.team_hyper_flag & ( 1 << pl_w->pl_no ) ) || pl_w->team_type == 4 || pl_w->team_type == 5 ) return 0 ;
			if( !pl_super_flashed_ck( pl_w ) ) return 0 ;
			if( pl_w->team_ng_timer ) return 0 ;
			if( pl_w->target_w->fly_screen_flag ) return 0 ;
			if( pl_w->vital_new <= 0 || pl_w->routine_1 != PL_NORM ) return 0 ;
			if( nw->be_flag || nw->vital_new <= 0 || nw->vital_red_wait ) return 0 ;
			if( pl_w->delay_change_flag & ( 1 << nw->team_no ) ) return 0 ;
			if( !pl_super_active_tag_ok_ck( nw ) ) return 0 ;
			if( ( Sint32 )( *pl_w->gauge_level ) * 144 + *pl_w->gauge < 144 ) return 0 ;
			pl_super_active_tag_req_set( pl_w->pl_no, nw->team_no ) ;
			return 1 ;
		}
	}
	if( pl_w->cpu_flag ) goto cpu ;
	if( !*cnt ){
		if( no < 3 ){
			if( ( pl_w->pl_now_lvbt & sw ) && !( pl_w->pl_sw_new & ( KEY_FORWARD | KEY_BACK ) ) ) *cnt = 16 ;
		} else {
			if( pl_w->pl_now_lvbt & sw ){
				*cnt = ASSIST_PEND_FRAMES ;
				assist_dir_latched[pl_w->pl_no][slot] = pl_w->pl_sw_new & ( KEY_UP | KEY_DOWN ) ;
			}
		}
		return 0 ;
	}
	else {
		if( -- *cnt ){
			if( pl_w->pl_new_lvbt & sw ) return 0 ;
			if( no >= 3 ){
				latched_dir = assist_dir_latched[pl_w->pl_no][slot] ;
				/* up/down held now only counts right after the press, not while the call is still pending */
				if( ASSIST_PEND_FRAMES - *cnt <= ASSIST_DIR_GRACE ) live_dir = pl_w->pl_sw_new & ( KEY_UP | KEY_DOWN ) ;
			}
			goto cpu ;
		}
		if( no >= 3 ) assist_dir_latched[pl_w->pl_no][slot] = 0 ;
		return 0 ;
	}
cpu :
	if( pl_w->routine_1 != PL_NORM && !throw_assist ) return 0 ;
	if( no <= 2 ){
		if( pl_w->pl_stance == STANCE_DOWN || pl_w->pl_stance == STANCE_AIR ) return 0 ;
	} else {
		if( pl_w->pl_stance == STANCE_DOWN ) return 0 ;
		if( !throw_assist && !pl_w->combo_cnt ){
			if( pl_w->pl_stance == STANCE_AIR && pl_w->sjump_flag ) return 0 ;
			if( pl_w->act_st == N_NML_ATCK && pl_w->atck_type == 2 ) return 0 ;
		}
	}
#ifdef TARGET_DC	/* the home rules: no partners, or partners at any time */
	if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
	if( Sys->partner_ng ) goto ng ;
	if( !Sys->partner_free ){
		if( vs_sys_work.be_cnt[pl_w->pl_no] > 2 ) return 0 ;
	}
#else
	if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
	if( vs_sys_work.be_cnt[pl_w->pl_no] > 2 ) return 0 ;
#endif
	if( 0 ) goto ng ;
	if( pl_w->team_ng_timer ) return 0 ;
	if( vs_sys_w->team_w[pl_w->pl_no][idx]->be_flag || ( pl_w->delay_change_flag & ( 1 << idx ) ) ) return 0 ;
	if( !pl_assist_slot_ok_ck( vs_sys_w->team_w[pl_w->pl_no][idx], no >= 3 ) ) return 0 ;
	if( no <= 2 ){
		if( !sp_ok_ck( pl_w ) ) return 0 ;
	} else {
		if( !throw_assist && !assist_ok_ck( pl_w ) ) return 0 ;
	}
	if( !vs_sys_w->team_w[pl_w->pl_no][idx]->vital_new ){
		no = ( ( no - 1 ) ^ 1 ) + 1 ;
		idx = ( ( idx - 1 ) ^ 1 ) + 1 ;
		if( vs_sys_w->team_w[pl_w->pl_no][idx]->be_flag || ( pl_w->delay_change_flag & ( 1 << idx ) ) ) return 0 ;
		if( !pl_assist_slot_ok_ck( vs_sys_w->team_w[pl_w->pl_no][idx], no >= 3 ) ) return 0 ;
		if( !vs_sys_w->team_w[pl_w->pl_no][idx]->vital_new ) goto ng ;
	}
	if( no < 3 ){
		pl_w->partner_no = idx ;
		act_st_set( pl_w, N_CHANGE ) ;
		pl_w->routine_2 = pl_w->routine_3 = 0 ;
		if( pl_w->pl_stance != STANCE_AIR ) pl_w->change_type = 0 ;
		else pl_w->change_type = 1 ;
	} else {
		Sint16 cost = 0 ;
		Sint8 extra = -1 ;
		if( throw_assist || pl_w->act_st == N_SPECIAL ) cost += 36 ;
		if( !pl_w->cpu_flag ){
			Uint16 dir = latched_dir ? latched_dir : live_dir ;
			assist_dir_latched[pl_w->pl_no][slot] = 0 ;
			if( dir == KEY_UP || dir == KEY_DOWN ){
				PLAYER_WORK *nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
				Sint8 base = nw->pl_personal ;
				extra = ( dir == KEY_UP ) ? ( ( base == 0 ) ? 1 : 0 ) : ( ( base == 2 ) ? 1 : 2 ) ;
				cost += 36 ;
			}
		}
		if( !pl_gauge_pay( pl_w, cost ) ){
			*cnt = 0 ;
			goto ng ;
		}
		pl_assist_extra_set( pl_w->pl_no, idx, extra ) ;
		pl_w->partner_no = idx ;
		pl_w->delay_change_flag |= 1 << idx ;
	}
	*cnt = 0 ;
	return 1 ;
ng:
	return 0 ;
}

/****************************************************************/
static int tag_buttons_ck( PLAYER_WORK *pl_w, Uint16 pair )
{
	Uint16 sw ;
	if( sw_now_ck( pl_w, pair, &sw, 0 ) ) return 1 ;
	/* A staggered pair may replace the first normal only during startup.
	   Keep hit and block chains, including hitstop inputs, intact. */
	if( pl_w->act_st == N_NML_ATCK && !pl_nml_atck_kara_ok( pl_w ) ) return 0 ;
	return action_pair_ck( pl_w, pair ) ;
}

Uint8 pl_change_ck( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	if( pl_w->pl_stance == STANCE_AIR || pl_w->pl_stance == STANCE_DOWN ) return 0 ;
	if( vs_sys_w->vs_st >= VS_END_WAIT ) return 0 ;
	if( vs_sys_w->be_cnt[pl_w->pl_no] > 1 ) return 0 ;
	if( pl_w->team_ng_timer ) return 0 ;
	if( pl_w->cpu_flag ){
		if( !pl_w->cpu_sp_flag ) return 0 ;
		if( pl_w->cpu_sp_no != 122 ) return 0 ;
		no = cpu_partner_sel( pl_w ) ;
	} else {
#ifdef TARGET_DC	/* the training's dummy, set to change partners when its vital is low */
#ifdef HOST_PORT
		if( !tr_dummy_bypass_host && Sys->no_ko_flag && training_work.side > 0 && !( training_work.side & 1 << pl_w->pl_no ) && Sys->dummy_change ){
#else
		if( Sys->no_ko_flag && training_work.side > 0 && !( training_work.side & 1 << pl_w->pl_no ) && Sys->dummy_change ){
#endif
			if( pl_w->vital_new > VITAL_PART( 20 ) ) return 0 ;
			no = ( Rnd() & 1 ) + 1 ;
		} else
#endif
		{
			no = 1 ;
			if( !tag_buttons_ck( pl_w, KEY_LIGHT ) ){
				no = 2 ;
				if( !tag_buttons_ck( pl_w, KEY_HEAVY ) ) return 0 ;
			}
		}
	}
	if( !sp_ok_ck( pl_w ) ) return 0 ;
	if( vs_sys_w->team_w[pl_w->pl_no][no]->vital_red_wait ) return 0 ;
	if( !vs_sys_w->team_w[pl_w->pl_no][no]->vital_new ){
		no ^= 3 ;
		if( vs_sys_w->team_w[pl_w->pl_no][no]->vital_red_wait ) return 0 ;
		if( !vs_sys_w->team_w[pl_w->pl_no][no]->vital_new ) return 0 ;
	}
	pl_w->partner_no = no ;
	act_st_set( pl_w, N_CHANGE ) ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	pl_w->change_type = 0 ;
	return 1 ;
}

/****************************************************************/
static int pl_counter_tag_ready_ck( const PLAYER_WORK *pl_w )
{
	Sint16 total ;

	if( pl_w == NULL || pl_w->team_no || pl_w->pl_no >= 2 || pl_w->cpu_flag ) return 0 ;
	if( vs_sys_w->vs_st != VS_FIGHT ) return 0 ;
#ifdef TARGET_DC
	if( Sys->partner_ng || Sys->one_char ) return 0 ;
#endif
	if( pl_w->vital_new <= 0 || pl_w->ko_flag ) return 0 ;
	if( pl_w->routine_1 != PL_DAMAGE && !shl2c_03_held_ck( pl_w ) ) return 0 ;	/* hit, or held by Hyper Grav's magnets */
	if( pl_w->target_w == NULL || pl_w->target_w->fly_screen_flag || pl_w->target_w->hyper_stop_flag ) return 0 ;
	if( pl_counter_tag_pending_ck( pl_w->pl_no ) ) return 0 ;
	if( pl_counter_tag_wait_ck( pl_w->pl_no ) ) return 0 ;
	total = (Sint16)( *pl_w->gauge_level ) * 144 + *pl_w->gauge ;
	return total >= pl_counter_tag_cost() ;
}

static Uint16 pl_counter_tag_back_bit( const PLAYER_WORK *pl_w )
{
	Float ofs = pl_w->pl_dir ? DOT_X( 14.0f ) : -DOT_X( 14.0f ) ;
	return ( pl_w->pos.x > pl_w->target_w->pos.x + ofs ) ? KEY_RIGHT : KEY_LEFT ;
}

static int pl_counter_tag_partner_ck( const PLAYER_WORK *pl_w, Uint8 idx )
{
	PLAYER_WORK *nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
	return nw != NULL && !nw->be_flag && nw->vital_new > 0
		&& !( pl_w->delay_change_flag & ( 1 << idx ) ) && pl_counter_tag_ok_ck( nw ) ;
}

#if defined( HOST_PORT ) && defined( TARGET_DC )
Uint16 pl_counter_tag_input_options_host( const PLAYER_WORK *pl_w )
{
	Uint16 inputs ;

	if( !pl_counter_tag_ready_ck( pl_w ) ) return 0 ;
	inputs = pl_counter_tag_back_bit( pl_w ) ;
	if( pl_counter_tag_partner_ck( pl_w, 1 ) ) inputs |= KEY_LP ;
	if( pl_counter_tag_partner_ck( pl_w, 2 ) ) inputs |= KEY_HP ;
	return inputs ;
}
#endif

Uint8 pl_counter_tag_ck( PLAYER_WORK *pl_w )
{
	Uint16 sw, back_bit, fwd_bit ;
	Uint8 idx, pos_kind ;
	PLAYER_WORK *nw ;

	if( !pl_counter_tag_ready_ck( pl_w ) ) return 0 ;
	idx = 1 ;
	if( !( sw_pair_ck( pl_w, 0x0240, &sw ) || sw_now_ck( pl_w, 0x0240, &sw, 0 ) ) ){
		idx = 2 ;
		if( !( sw_pair_ck( pl_w, 0x0120, &sw ) || sw_now_ck( pl_w, 0x0120, &sw, 0 ) ) ) return 0 ;
	}

	back_bit = pl_counter_tag_back_bit( pl_w ) ;
	fwd_bit = back_bit ^ ( KEY_LEFT | KEY_RIGHT ) ;
	if( !( pl_w->pl_new_lvbt & back_bit ) || ( pl_w->pl_new_lvbt & fwd_bit ) ) return 0 ;

	if( pl_w->pl_new_lvbt & KEY_DOWN ) pos_kind = 0 ;
	else if( pl_w->pl_new_lvbt & KEY_UP ) pos_kind = 2 ;
	else pos_kind = 1 ;

	nw = vs_sys_w->team_w[pl_w->pl_no][idx] ;
	if( nw != NULL && !nw->vital_new && !nw->be_flag ) idx ^= 3 ;
	if( !pl_counter_tag_partner_ck( pl_w, idx ) ) return 0 ;

	pl_counter_tag_req_set( pl_w->pl_no, idx, pos_kind ) ;
#ifdef HOST_PORT
	{
		static int on = -1 ;
		if( on < 0 ) on = host_env_on( "MVC2_GRAV_TRACE" ) ;
		if( on ) host_log( "CTAG f=%u req p%u wn=%u r1=%u ct=%u idx=%u", host_frame(), pl_w->pl_no, pl_w->work_no, pl_w->routine_1, pl_w->catch_type, idx ) ;
	}
#endif
	return 1 ;
}

/****************************************************************/
Uint8 pl_assist_ck( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == 123 ){
			no = cpu_partner_sel( pl_w ) ;
			if( partner_ck( pl_w, no + 2 ) ) return 1 ;
		}
		return 0 ;
	}
	return partner_ck( pl_w, 3 ) | partner_ck( pl_w, 4 ) ;
}

/* the variable counter: back, down-back, down and both assist buttons while guarding */
static Uint16 com_vcounter[] = { 3, COM_GROUND | COM_CUT, 0x007d, 0, KEY_BACK, KEY_DOWN | KEY_BACK, KEY_DOWN, KEY_ASSIST } ;

/*==============================================================*/
static int vcounter_ck( PLAYER_WORK *pl_w, int no )
{
	Uint8 tm ;

	if( pl_w->act_st != N_GUARD ) return 0 ;
	if( vs_sys_work.vs_st >= VS_END_WAIT ) return 0 ;
	if( vs_sys_work.team_w[pl_w->pl_no][no]->vital_red_wait ) return 0 ;
	if( vs_sys_work.be_cnt[pl_w->pl_no] != 1 ) return 0 ;
	if( !com_nml_ck( pl_w, com_vcounter, &pl_w->vcounter_w ) ) return 0 ;
	if( !*pl_w->gauge_level ) return 0 ;
	if( !pl_w->guard_timer ) return 0 ;
	if( pl_w->cpu_flag ) tm = cpu_partner_sel( pl_w ) ;
	else if( pl_w->vcounter_w.sw & 0x0080 ) tm = 1 ;
	else tm = 2 ;
	if( !vs_sys_work.team_w[pl_w->pl_no][tm]->vital_new ){
		tm ^= 3 ;
		if( vs_sys_work.team_w[pl_w->pl_no][tm]->vital_red_wait ) return 0 ;
		if( !vs_sys_work.team_w[pl_w->pl_no][tm]->vital_new ) return 0 ;
	}
	pl_w->hit_stop = 0 ;
	pl_w->partner_no = tm ;
	pl_w->change_type = 4 ;
	pl_w->routine_1 = PL_NORM ;
	pl_w->routine_2 = pl_w->routine_3 = 0 ;
	act_st_set( pl_w, N_CHANGE ) ;
	score_add( pl_w, 0, 0x00700000 ) ;
	return 1 ;
}

/****************************************************************/
Uint8 pl_vcounter_ck( PLAYER_WORK *pl_w )
{
	if( vcounter_ck( pl_w, 1 ) ) return 1 ;
	return 0 ;
}

/* the snapback: down, down-forward, forward and an assist button */
static Uint16 com_snapback[] = { 3, COM_GROUND, 0x007c, 0, KEY_DOWN, KEY_DOWN | KEY_FORWARD, KEY_FORWARD, KEY_ASSIST } ;

/****************************************************************/
int pl_snapback_ck( PLAYER_WORK *pl_w )
{
	Uint8 no ;

	if( !com_nml_ck( pl_w, com_snapback, &pl_w->snapback_w ) ) return 0 ;
	if( pl_w->pl_stance != STANCE_STAND && pl_w->pl_stance != STANCE_CROUCH ) return 0 ;
	if( pl_w->cpu_flag ) no = cpu_snapback_sel( pl_w ) ;
	else if( pl_w->snapback_w.sw & 0x0080 ) no = 1 ;
	else no = 2 ;
	pl_w->atck_level = no ;
	return 1 ;
}

/****************************************************************/
Uint8 pl_chouhatsu_ck( PLAYER_WORK *pl_w, Uint8 no )
{
	if( vs_sys_work.vs_st >= VS_END_WAIT ){ }
	if( pl_w->cpu_flag ){
		if( !pl_w->cpu_sp_flag || pl_w->cpu_sp_flag && pl_w->cpu_sp_no != no ) return 0 ;
	} else {
#ifdef TARGET_DC	/* start alone is the pause: the taunt is start and light kick */
		if( !( pl_w->pl_new_lvbt & KEY_LK ) ) return 0 ;
#endif
		if( !( pl_w->pl_now_lvbt & KEY_START ) ) return 0 ;
	}
	if( pl_w->pl_stance != STANCE_STAND && pl_w->pl_stance != STANCE_CROUCH ){
		if( pl_w->pl_type != PL_DAN ) return 0 ;
		if( pl_w->pl_stance != STANCE_AIR || pl_w->spd.y < 0.0f ) return 0 ;
		if( !sp_ok_ck( pl_w ) ) return 0 ;
	} else {
		if( !sp_ok_ck( pl_w ) ) return 0 ;
		pl_w->pos.y = pl_w->ground_y ;
		if( pl_w->pl_type != PL_SERVBOT ) pl_w->pl_stance = STANCE_STAND ;
	}
	return 1 ;
}

/****************************************************************/
/*			Motion commands: the stick's steps in time, then	*/
/*			the buttons											*/
/****************************************************************/
Uint8 com_nml_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_nml_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw ) = {
		com_nml_start, com_nml_lever, com_nml_sw, com_nml_sw_all, com_nml_04,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
		return 0 ;
	}
	return com_nml_jmp[cw->step]( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_nml_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	cw->cnt = 0 ;
	if( ( pl_w->pl_sw_new & KEY_LEVER ) == com[4] ){
		com_timer_set( pl_w, cw ) ;
		cw->step = 1 ;
		cw->cnt = 1 ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_nml_lever( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( ( pl_w->pl_sw_new & KEY_LEVER ) == com[cw->cnt + 4] ){
		com_timer_set( pl_w, cw ) ;
		if( ++ cw->cnt == com[0] ){
			if( com[1] & COM_NO_SW ) return com_ok( pl_w, com, cw, pl_w->pl_sw_new ) ;
			cw->step = 2 ;
			cw->timer = 15 + COM_TIME_ADD( pl_w ) ;
			return com_nml_sw( pl_w, com, cw ) ;
		}
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_nml_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 sw ;

	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	sw = ( pl_w->pl_sw_new ^ pl_w->pl_sw_old ) & com[cw->cnt + 4] ;
	if( !sw ) return 0 ;
	else {
		if( ( com[1] & COM_ALL_SW ) == COM_ALL_SW ){
			if( sw == com[cw->cnt + 4] ) return com_sw_ok( pl_w, com, cw, sw ) ;
			cw->step ++ ;
		} else if( ( com[1] & COM_SW_NOW ) == COM_SW_NOW ) return com_ok( pl_w, com, cw, sw ) ;
		else return com_sw_ok( pl_w, com, cw, sw ) ;
		return 0 ;
	}
}

/*==============================================================*/
static Uint8 com_nml_sw_all( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 sw ;

	cw->step = 0 ;
	if( sw_on_ck( pl_w, com[cw->cnt + 4], &sw ) ) return com_sw_ok( pl_w, com, cw, sw ) ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_nml_04( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	return 0 ;
}

/****************************************************************/
/*			Charge commands: a direction held, then the			*/
/*			other way and the buttons							*/
/****************************************************************/
Uint8 com_tame_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_tame_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw ) = {
		com_tame_start, com_tame_hold, com_tame_release, com_tame_lever, com_tame_sw,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
		return 0 ;
	}
	return com_tame_jmp[cw->step]( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_tame_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( !( pl_w->pl_sw_new & com[4] ) ) return cw->step = 0 ;
	cw->timer = com[0] ;
	cw->cnt = pl_w->pl_dir ;
	cw->step ++ ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_tame_hold( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer > 0 ){
		if( !( pl_w->pl_sw_new & com[4] ) ) cw->step = 0 ;
	} else {
		cw->step ++ ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_tame_release( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( pl_w->pl_sw_new & com[4] ) return 0 ;
	if( com[4] != 0x1000 && com[4] != 0x2000 && cw->cnt != pl_w->pl_dir ){
		return cw->step = 0 ;
	}
	cw->step ++ ;
	cw->timer = 15 + COM_TIME_ADD( pl_w ) ;
	return com_tame_lever( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_tame_lever( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( com[5] == 0x0800 ){
		if( pl_w->pl_sw_new != com[5] ) return 0 ;
	} else {
		if( !( pl_w->pl_sw_new & com[5] ) ) return 0 ;
	}
	cw->step ++ ;
	cw->timer = 15 + COM_TIME_ADD( pl_w ) ;
	return com_tame_sw( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_tame_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( pl_w->pl_sw_new & com[6] ) return com_ok( pl_w, com, cw, pl_w->pl_sw_new & com[6] ) ;
	return 0 ;
}

/****************************************************************/
/*			Mashing commands: a button pressed com[0] times,	*/
/*			each within com[1] frames							*/
/****************************************************************/
Uint8 com_renda_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_renda_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw ) = {
		com_renda_start, com_renda_count, com_renda_end,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
		return 0 ;
	}
	return com_renda_jmp[cw->step]( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_renda_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( !( pl_w->pl_sw_now & com[4] ) ) return cw->step = 0 ;
	cw->sw = pl_w->pl_sw_now & com[4] ;
	cw->cnt = 1 ;
	cw->step ++ ;
	cw->timer = com[1] ;
	if( com[0] == cw->cnt ){
		cw->step = 2 ;
		cw->timer = 14 + COM_TIME_ADD( pl_w ) ;
		return com_renda_end( pl_w, com, cw ) ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_renda_count( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( !( pl_w->pl_sw_now & com[4] ) ) return 0 ;
	if( ( pl_w->pl_sw_now & com[4] ) != cw->sw ) return 0 ;
	cw->cnt ++ ;
	cw->timer = com[1] ;
	if( com[0] == cw->cnt ){
		cw->step = 2 ;
		cw->timer = 14 + COM_TIME_ADD( pl_w ) ;
		return com_renda_end( pl_w, com, cw ) ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_renda_end( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( ( pl_w->pl_sw_now & com[4] ) == cw->sw ) return 1 ;
	return 0 ;
}

/****************************************************************/
/*			Turns of the stick: com[0] quarter turns either		*/
/*			way, then the buttons as for a motion				*/
/****************************************************************/
Uint8 com_rot_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_rot_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw ) = {
		com_rot_start, com_rot_dir, com_rot_turn, com_nml_sw, com_nml_sw_all, com_nml_04,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
		return 0 ;
	}
	return com_rot_jmp[cw->step]( pl_w, com, cw ) ;
}

/* the stick's four ways in turning order: up, forward, down, back */
static Uint8 rot_tbl[4] = { 0x08, 0x02, 0x04, 0x01 } ;

/*==============================================================*/
static Uint8 com_rot_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 lever ;
	Uint8 dir ;

	lever = pl_w->pl_sw_new & KEY_LEVER ;
	if( !lever ) return cw->step = 0 ;
	if( lever != KEY_UP && lever != KEY_DOWN && lever != KEY_FORWARD && lever != KEY_BACK ) return cw->step = 0 ;
	if( lever == KEY_UP ) dir = 0 ;
	if( lever == KEY_FORWARD ) dir = 1 ;
	if( lever == KEY_DOWN ) dir = 2 ;
	if( lever == KEY_BACK ) dir = 3 ;
	cw->step ++ ;
	cw->cnt = com[0] - 1 ;
	cw->rot_dir = dir ;
	com_timer_set( pl_w, cw ) ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_rot_dir( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 lever ;

	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( !( lever = ( pl_w->pl_sw_new & KEY_LEVER ) >> 10 ) ) return 0 ;
	if( lever == rot_tbl[( cw->rot_dir + 1 ) & 3] ) cw->dir = 1 ;
	else if( lever == rot_tbl[( cw->rot_dir - 1 ) & 3] ) cw->dir = -1 ;
	else return 0 ;
	cw->step ++ ;
	cw->cnt -- ;
	cw->rot_dir = ( cw->rot_dir + cw->dir ) & 3 ;
	com_timer_set( pl_w, cw ) ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_rot_turn( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 lever ;

	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( !( lever = ( pl_w->pl_sw_new & KEY_LEVER ) >> 10 ) ) return 0 ;
	if( lever != rot_tbl[( cw->rot_dir + cw->dir ) & 3] ) return 0 ;
	if( !-- cw->cnt ){
		pl_w->sjump_w.step = 0 ;
		cw->step ++ ;
		cw->timer = 15 + COM_TIME_ADD( pl_w ) ;
		cw->cnt = 0 ;
		return com_nml_sw( pl_w, com, cw ) ;
	}
	cw->rot_dir = ( cw->rot_dir + cw->dir ) & 3 ;
	com_timer_set( pl_w, cw ) ;
	return 0 ;
}

/****************************************************************/
/*			Button sequences: com[0] presses of stick and		*/
/*			buttons, in order, then the buttons					*/
/****************************************************************/
Uint8 com_seq_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_seq_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw ) = {
		com_seq_start, com_seq_next, com_seq_sw, com_nml_sw_all, com_nml_04,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) return com_ok( pl_w, com, cw, 0 ) ;
		return 0 ;
	}
	return com_seq_jmp[cw->step]( pl_w, com, cw ) ;
}

/*==============================================================*/
static Uint8 com_seq_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	cw->cnt = 0 ;
	if( ( pl_w->pl_sw_now & ( KEY_LEVER | KEY_ATCK ) ) == com[4] ){
		com_timer_set( pl_w, cw ) ;
		cw->step = 1 ;
		cw->cnt = 1 ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_seq_next( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	if( ( pl_w->pl_sw_now & ( KEY_LEVER | KEY_ATCK ) ) == com[cw->cnt + 4] ){
		com_timer_set( pl_w, cw ) ;
		if( ++ cw->cnt == com[0] ){
			cw->step = 2 ;
			cw->timer = 15 + COM_TIME_ADD( pl_w ) ;
		}
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_seq_sw( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	Uint16 sw ;

	if( -- cw->timer <= 0 ) return cw->step = 0 ;
	sw = pl_w->pl_sw_now & com[cw->cnt + 4] & ( KEY_LEVER | KEY_ATCK ) ;
	if( !sw ) return 0 ;
	else {
		if( ( com[1] & COM_ALL_SW ) == COM_ALL_SW ){
			if( sw == com[cw->cnt + 4] ) return com_sw_ok( pl_w, com, cw, sw ) ;
			cw->step ++ ;
		} else if( ( com[1] & COM_SW_NOW ) == COM_SW_NOW ) return com_ok( pl_w, com, cw, sw ) ;
		else return com_sw_ok( pl_w, com, cw, sw ) ;
		return 0 ;
	}
}

/****************************************************************/
/*			A button held and let go							*/
/****************************************************************/
Uint8 com_hold_ck( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw )
{
	static Uint8 ( *com_hold_jmp[] )( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw ) = {
		com_hold_start, com_hold_wait, com_hold_release, com_hold_retry,
	} ;

	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == COM_NO( com ) ) pl_w->cpu_hold_sw = ~com[4] ;
		return com_hold_jmp[cw->step]( pl_w, com, cw, pl_w->cpu_hold_sw ) ;
	}
	return com_hold_jmp[cw->step]( pl_w, com, cw, pl_w->pl_sw_new ) ;
}

/*==============================================================*/
static Uint8 com_hold_start( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	if( !( com[4] & sw ) ) return cw->step = 0 ;
	cw->timer = com[0] ;
	cw->step ++ ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_hold_wait( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	if( -- cw->timer > 0 ){
		if( !( com[4] & sw ) ) cw->step = 0 ;
		return 0 ;
	}
	cw->step ++ ;
	return 0 ;
}

/*==============================================================*/
static Uint8 com_hold_release( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	Uint16 now ;

	if( ( now = com[4] & sw ) != 0 ) return 0 ;
	if( com_ok( pl_w, com, cw, now ) ){
		cw->step = 0 ;
		return 1 ;
	} else {
		cw->step ++ ;
		cw->timer = 10 ;
	}
	return 0 ;
}

/*==============================================================*/
static Uint8 com_hold_retry( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	if( !-- cw->timer ) return cw->step = 0 ;
	if( !com_ok( pl_w, com, cw, sw ) ) return 0 ;
	cw->step = 0 ;
	return 1 ;
}

/*==============================================================*/
/*			The buttons that finish a command: a punch or		*/
/*			kick pair needs time left on the clock				*/
/*==============================================================*/
static Uint8 com_sw_ok( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	if( sw & KEY_HEAVY ){
		if( cw->timer - COM_TIME_ADD( pl_w ) - 4 >= 0 ) return com_ok( pl_w, com, cw, sw ) ;
		if( !( com[1] & ( COM_ALL_SW | 0x0600 ) ) ) sw &= ~KEY_HEAVY ;
	}
	if( ( sw & ( KEY_LIGHT | KEY_ASSIST ) ) && cw->timer - COM_TIME_ADD( pl_w ) - 2 >= 0 ) return com_ok( pl_w, com, cw, sw ) ;
	cw->step = 0 ;
	return 0 ;
}

/*==============================================================*/
/*			A command done: check the move may start now		*/
/*==============================================================*/
static Uint8 com_ok( PLAYER_WORK *pl_w, Uint16 *com, COM_WORK *cw, Uint16 sw )
{
	Uint16 attr = com[1] ;

	if( !( attr & COM_FREE ) ){
		if( ( attr & COM_ATCK_NG ) && ( pl_w->cg_atck_flag & CG_ATCK_ALL ) ) return 0 ;
		if( attr & COM_CUT ){
			if( !sp_ok_cut_ck( pl_w ) ) return 0 ;
		} else if( attr & COM_HYPER ){
			if( !sp_ok_hyper_ck( pl_w ) ) return 0 ;
		} else {
			if( !sp_ok_ck( pl_w ) ) return 0 ;
		}
	}
	if( ( attr & COM_AIR ) && pl_w->pl_stance != STANCE_AIR ) return 0 ;
	if( ( attr & COM_GROUND ) && pl_w->pl_stance == STANCE_AIR ) return 0 ;
	cw->step = 0 ;
	cw->sw = sw ;
	return 1 ;
}

/* the acts a special move can't start from */
static Uint8 sp_ng_act_tbl[35] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 1,
	0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0,
} ;

/* the frames allowed for each step of a command, picked at random */
static Sint8 com_time_tbl[32] = {
	12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12, 13, 13, 13, 13,
	13, 13, 13, 13, 14, 14, 14, 14, 14, 14, 15, 15, 15, 16, 16, 17,
} ;

/****************************************************************/
static Uint8 sp_ok_common_ck( PLAYER_WORK *pl_w, int allow_fly_screen )
{
	Uint8 custom_sp = ( Uint8 )( cancel_rule_flags( pl_w ) & 0x02 ) ;
	Uint8 akuma_sp = ( Uint8 )( pl_w->pl_type == PL_AKUMA && pl_w->act_st == N_SPECIAL ? pl1e_sp_cancel_ck( pl_w ) : 0 ) ;

	if( pl_w->sp_ng_timer ) return 0 ;
	if( pl_w->atck_ng_timer ) return 0 ;
	if( ( pl_w->act_st == N_GUARD || pl_w->act_st == N_AIR_GUARD ) && pl_w->guard_timer ) return 0 ;
	if( !custom_sp && akuma_sp != 2 && ( pl_w->cg_atck_flag & CG_ATCK_NG ) ) return 0 ;
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	if( pl_w->act_st == N_SPECIAL ){
		if( custom_sp && ( pl_w->hit_flag || pl_w->cancel_timer > 0 ) ){
			/* custom special-cancellable special move */
		} else if( !akuma_sp ) return 0 ;	/* Akuma's own windows (s_pl1e.c) */
	}
	if( pl_w->act_st == N_CHANGE ) return 0 ;
	if( !allow_fly_screen && pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ){
		if( !( pl_w->pos.y > pl_w->ground_y ) ) return 0 ;
		if( !( pl_w->pos.y < scr_work.stage_top + -DOT_Y( 32.0f ) ) ) return 0 ;
	}
	if( sp_ng_act_tbl[pl_w->act_st] ) return 0 ;
	return 1 ;
}

/****************************************************************/
Uint8 sp_ok_ck( PLAYER_WORK *pl_w )
{
	return sp_ok_common_ck( pl_w, 0 ) ;
}

/*==============================================================*/
static Uint8 assist_ok_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->act_st == N_SPECIAL ){
		if( pl_w->routine_1 != PL_NORM ) return 0 ;
		if( pl_w->pl_stance == STANCE_AIR && !( pl_w->pos.y < scr_work.stage_top + -DOT_Y( 32.0f ) ) ) return 0 ;
		return 1 ;
	}
	return sp_ok_common_ck( pl_w, 1 ) ;
}

/*==============================================================*/
/*			Sp_ok_ck without the timers: for the moves that		*/
/*			may cut into another								*/
/*==============================================================*/
static Uint8 sp_ok_cut_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	if( pl_w->act_st == N_SPECIAL ) return 0 ;
	if( pl_w->act_st == N_CHANGE ) return 0 ;
	if( pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ){
		if( !( pl_w->pos.y > pl_w->ground_y ) ) return 0 ;
		if( !( pl_w->pos.y < scr_work.stage_top + -DOT_Y( 32.0f ) ) ) return 0 ;
	}
	if( sp_ng_act_tbl[pl_w->act_st] ) return 0 ;
	return 1 ;
}

/****************************************************************/
/*			Sp_ok_ck for a hyper combo: from a special move		*/
/*			only while it may still be cancelled				*/
/****************************************************************/
Uint8 sp_ok_hyper_ck( PLAYER_WORK *pl_w )
{
	Uint8 custom_hyp = ( Uint8 )( cancel_rule_flags( pl_w ) & 0x04 ) ;

	if( pl_w->sp_ng_timer ) return 0 ;
	if( pl_w->atck_ng_timer ) return 0 ;
	if( ( pl_w->act_st == N_GUARD || pl_w->act_st == N_AIR_GUARD ) && pl_w->guard_timer ) return 0 ;
	if( !custom_hyp && ( pl_w->cg_atck_flag & CG_ATCK_NG ) ) return 0 ;
	if( pl_w->routine_1 != PL_NORM ) return 0 ;
	if( pl_w->act_st == N_SUPER ) return 0 ;
	if( pl_w->act_st == N_CHANGE ) return 0 ;
	if( pl_w->act_st == N_SPECIAL ){
		if( custom_hyp && ( pl_w->hit_flag || pl_w->cancel_timer > 0 ) ){
			/* custom hyper-cancellable special move */
		} else if( pl_w->cancel_timer < 0 ){
			if( ( pl_w->cg_atck_flag & CG_ATCK_ALL ) != CG_ATCK_ON ) return 0 ;
		} else if( !pl_w->cancel_timer ) return 0 ;
	}
	if( pl_w->target_w->fly_screen_flag ) return 0 ;
	if( pl_w->pl_stance == STANCE_AIR ){
		if( !( pl_w->pos.y > pl_w->ground_y ) ) return 0 ;
		if( !( pl_w->pos.y < scr_work.stage_top + -DOT_Y( 32.0f ) ) ) return 0 ;
	}
	if( sp_ng_act_tbl[pl_w->act_st] ) return 0 ;
	return 1 ;
}

/*==============================================================*/
static void com_timer_set( PLAYER_WORK *pl_w, COM_WORK *cw )
{
#ifdef TARGET_DC
	if( Sys->home_mode == HOME_NETWORK ) cw->timer = com_time_tbl[Rnd() & 31] ;
	else cw->timer = com_time_tbl[Rnd() & 31] + option_w.com_time[pl_w->pl_no] * 10 ;
#else
	cw->timer = com_time_tbl[Rnd() & 31] ;
#endif
}

/****************************************************************/
void com_sw_set( PLAYER_WORK *pl_w, COM_WORK *cw )
{
	if( pl_w->cpu_flag ){
		pl_w->atck_pk = pl_w->cpu_atck_pk ;
		pl_w->atck_level = pl_w->cpu_atck_level ;
		pl_w->atck_lever = pl_w->cpu_atck_lever ;
		return ;
	}
	if( cw->sw & 0x0240 ) pl_w->atck_level = 0 ;
	if( cw->sw & 0x0120 ) pl_w->atck_level = 1 ;
	if( cw->sw & 0x0300 ) pl_w->atck_pk = 0 ;
	if( cw->sw & 0x0060 ) pl_w->atck_pk = 1 ;
}

/****************************************************************/
/*			Buttons pressed together: each of sw newly down		*/
/*			this frame or the one before						*/
/****************************************************************/
Uint8 sw_on_ck( PLAYER_WORK *pl_w, Uint16 sw, Uint16 *now )
{
	if( ( *now = ( ( pl_w->pl_old_lvbt ^ pl_w->pl_last_lvbt ) | ( pl_w->pl_new_lvbt ^ pl_w->pl_last_lvbt ) ) & sw ) == sw ) return 1 ;
	return 0 ;
}

/****************************************************************/
Uint8 sw_now_ck( PLAYER_WORK *pl_w, Uint16 sw, Uint16 *now, Uint8 no )
{
	if( pl_w->cpu_flag ){
		if( pl_w->cpu_sp_flag && pl_w->cpu_sp_no == no ) return 1 ;
		return 0 ;
	}
	if( ( *now = pl_w->pl_now_lvbt & sw ) == sw ) return 1 ;
	return 0 ;
}

/****************************************************************/
int lever_gacha_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->team_no ) return 0 ;
	if( pl_w->cpu_flag ) return cpu_renda_ck( pl_w ) ;
	else if( pl_w->pl_now_lvbt & KEY_LEVER ) return 1 ;
	return 0 ;
}

/****************************************************************/
int sw_renda_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->team_no ) return 0 ;
	if( pl_w->cpu_flag ) return cpu_renda_ck( pl_w ) ;
	else if( pl_w->pl_now_lvbt & KEY_ATCK ) return 1 ;
	return 0 ;
}

/****************************************************************/
int lever_sw_renda_ck( PLAYER_WORK *pl_w )
{
	if( pl_w->team_no ) return 0 ;
	if( pl_w->cpu_flag ) return cpu_renda_ck( pl_w ) ;
	else if( pl_w->pl_now_lvbt & ( KEY_LEVER | KEY_ATCK ) ) return 1 ;
	return 0 ;
}

/* the computer's mashing: a chance by the game's level */
static Uint32 cpu_renda_tbl[] = {
	0x00000001, 0x00000003, 0x00000003, 0x00000007, 0x00000007, 0x0000000f, 0x0000001f, 0x0000001f,
	0x0000003f, 0x0000003f, 0x0000007f, 0x0000007f, 0x0000007f, 0x000000ff, 0x000000ff, 0x000000ff,
	0x000001ff, 0x000001ff, 0x000001ff, 0x000003ff, 0x000003ff, 0x000003ff, 0x000007ff, 0x000007ff,
	0x000007ff, 0x00000fff, 0x00000fff, 0x00000fff, 0x00001fff, 0x00001fff, 0x00003fff, 0x00003fff,
} ;

#ifdef HOST_PORT
/* a level reads the word 32 on from the last, so past level 0 it reads the data after the table: the board's words */
static const Uint32 cpu_renda_past[8] = {
#ifdef TARGET_DC
	0x00000001, 0x10101010, 0x8c05828e, 0x8c057d6c, 0x8c0583ae, 0xfa000000, 0x08080408, 0xffe40680,
#else
	0x00000001, 0x10101010, 0x0c04a006, 0x0c049ae4, 0x0c04a124, 0xfa000000, 0x08080408, 0xffe40680,
#endif
} ;
#endif

/*==============================================================*/
static int cpu_renda_ck( PLAYER_WORK *pl_w )
{
	Uint32 bit ;
	Sint8 lv ;

	if( pl_w->team_no ) return 0 ;
	if( vs_sys_w->vs_st != VS_FIGHT ) return 0 ;
	bit = 1 << ( Rnd() & 31 ) ;
	lv = Sys->cpu_renda_level ;
#ifdef HOST_PORT
	if( bit & cpu_renda_past[lv] ) return 1 ;
#else
	if( bit & cpu_renda_tbl[lv * 32] ) return 1 ;
#endif
	return 0 ;
}

/* the computer's chance out of 32, by its level, of calling the partner with less vitality */
static Uint8 cpu_partner_tbl[32] = {
	16, 16, 16, 16, 18, 18, 20, 20, 20, 20, 22, 22, 22, 24, 24, 24,
	24, 24, 24, 24, 26, 26, 26, 26, 26, 26, 28, 28, 28, 30, 30, 30,
} ;

/*==============================================================*/
static Uint8 cpu_partner_sel( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *p1, *p2, *t ;
	Uint8 rnd ;

	p1 = vs_sys_w->team_w[pl_w->pl_no][1] ;
	p2 = vs_sys_w->team_w[pl_w->pl_no][2] ;
	if( p1->vital_new < p2->vital_new ){
		t = p1 ;
		p1 = p2 ;
		p2 = t ;
	}
	rnd = Rnd() & 31 ;
	if( rnd > cpu_partner_tbl[cpu_level_work.level] ) p1 = p2 ;
	return p1->team_no ;
}

/* the same for the opponent's partner a snapback brings in, by the vitality each has lost */
static Uint8 cpu_snapback_tbl[32] = {
	16, 16, 16, 16, 18, 18, 20, 20, 20, 20, 22, 22, 22, 24, 24, 24,
	24, 24, 24, 24, 26, 26, 26, 26, 26, 26, 28, 28, 28, 30, 30, 30,
} ;

/*==============================================================*/
static Uint8 cpu_snapback_sel( PLAYER_WORK *pl_w )
{
	PLAYER_WORK *p1, *p2, *t ;
	Uint8 rnd ;

	p1 = vs_sys_w->team_w[pl_w->pl_no ^ 1][1] ;
	p2 = vs_sys_w->team_w[pl_w->pl_no ^ 1][2] ;
	if( p1->vital_red - p1->vital_new < p2->vital_red - p2->vital_new ){
		t = p1 ;
		p1 = p2 ;
		p2 = t ;
	}
	rnd = Rnd() & 31 ;
	if( rnd > cpu_snapback_tbl[cpu_level_work.level] ) p1 = p2 ;
	return p1->team_no ;
}

/*==============================================================*/
/*	End of File.												*/
/*==============================================================*/
/* "pl_com.c" End of File	*/
