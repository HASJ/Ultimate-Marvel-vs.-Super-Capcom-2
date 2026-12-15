/* Ground bounce and wall bounce system mechanics and per-move trigger table.
   Entry points: pl_bounce_reset_all / pl_bounce_combo_reset (the combo's spent bounces), pl_bounce_on_damage_pre
   and pl_bounce_on_damage_post (around an ordinary hit, src/pl_dmg.c), pl_bounce_on_catch_release (a throw's
   release, src/pl_main.c: caught_blow_init), pl_bounce_dm_move (the bounce's motion while the victim is in
   PL_DAMAGE with dm_no 2) and pl_bounce_turn (the spinning body turned head first along its path). */
#include "player.h"
#include "pl_char.h"
#include "pl_act.h"
#include "effect.h"
#include "nl.h"
#include "pl_bounce.h"
#include "pl_pds.h"
#include "pl03_def.h"

extern void dm_voice_req( PLAYER_WORK *pl_w );

typedef enum BOUNCE_MODE {
	BOUNCE_MODE_NONE = 0,
	BOUNCE_MODE_GROUND_FALL,		/* knocked toward floor before ground bounce */
	BOUNCE_MODE_GROUND_RISE,		/* bounced off floor back into the air */
	BOUNCE_MODE_WALL_FLY,			/* flying horizontally toward stage/camera wall */
	BOUNCE_MODE_WALL_REBOUND,		/* bounced off wall back toward center */
	BOUNCE_MODE_WALL_NO_BOUNCE_FLY,	/* second wall contact: flies toward wall, then drops */
	BOUNCE_MODE_WALL_NO_BOUNCE_FALL,/* second wall contact: falling from wall to floor */
	BOUNCE_MODE_WALL_KNOCKBACK,		/* later hits: follow the launch even at the wall */
} BOUNCE_MODE;

typedef struct PL_BOUNCE_STATE {
	Uint8 gb_used;		/* 1 once a ground bounce has happened in the current combo */
	Uint8 wb_count;		/* wall contacts in the current combo, capped at 2 */
	Uint8 mode;			/* active BOUNCE_MODE while in PL_DAMAGE */
	Sint8 wall_dir;		/* +1 moving toward WALL_RIGHT, -1 moving toward WALL_LEFT */
	Uint8 char_switched;/* 1 once airborne rebound anim transitioned rising -> falling */
	Float bounce_height;/* configured rebound Y velocity in DOT_Y units (0 = default) */
	Uint8 hard_down;	/* 1 when this bounce ends in a hard knockdown (hard_down_rules), 0 in a soft one */
	Float fall_spd;		/* the fall's Y speed before the ground bounce, in DOT_Y units (0 = default 5) */
	Uint8 pds_no_bounce;	/* 1 when PDS has taken this hit's bounce: it flies and falls into its knockdown (PDS_NO_BOUNCE) */
	Uint8 hit_stance;	/* the stance the last hit found the fighter in (pl_bounce_on_damage_pre): the reaction then puts a launched fighter in the air, so pl_bounce_on_damage_post cannot read it from pl_stance */
	Uint8 turned;		/* 1 while pl_bounce_turn has the body turned head first (rot[2]) */
	Sint32 turn_ang;	/* the rot[2] it last set: only a turn that is still its own is taken back */
	Uint8 gb_type;		/* the attacker (pl_type) and attack (atck_no) of the ground bounce last started: a later hit of the same attack */
	Uint8 gb_atck;		/* while that bounce is in flight bounces again (gb_keep), so a move of several hits keeps its bounce */
	Uint8 gb_keep;		/* 1 when this hit is such a later hit (pl_bounce_on_damage_pre), for pl_bounce_on_damage_post */
} PL_BOUNCE_STATE;

typedef struct BOUNCE_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
	Uint8 need_air;			/* 1: trigger only against airborne / non-grounded targets */
	Uint8 prop;				/* BOUNCE_PROP */
	Uint8 no_fly_screen;	/* 1: suppress flying screen on matching hit */
	Float bounce_height;	/* rebound Y velocity in DOT_Y units (0 = default) */
} BOUNCE_RULE;

static PL_BOUNCE_STATE bounce_state[6] ;

static const BOUNCE_RULE bounce_rules[] = {
	{ PL_AKUMA          , 91            , 0, BOUNCE_PROP_GROUND_FORCED, 1, 8.00f },	/* Akuma Gou Shouryuuken follow-up 22HP (pl1e_at_fu_hp, s_pl1e.c): always bounces, whatever the combo has spent (a forced bounce ignores gb_used), then a hard knockdown (hard_down_rules). The rise is the default 8: the opponent lands 44 ticks after the bounce (peak 191 units up, 22 ticks after it) and Akuma, whose fist-down dive and get-up are short, is free 29 ticks after it, so he can dash (66 or PP) and 2HP before they land: 2HP connects on the way down 39 ticks after the bounce, with 5 ticks to spare (measured with the combo job, the dash at the first tick it is taken) */
	{ PL_AKUMA          , 92            , 0, BOUNCE_PROP_WALL_FORCED , 1, 6.50f },	/* Akuma air Messatsu Gou Rasen, its last hit (pl1e_at_gou_rasen_air_last, s_pl1e.c): a wall bounce in place of the ground version's flight off the screen; launched toward the wall (launch_rules) */
	{ PL_MAGNETO        , ATCK_STAND_HP , 1, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Magneto 5HP vs non-grounded opponents */
	{ PL_KEN            , ATCK_STAND_HK , 0, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Ken 5HK: launches (launch_rules), bounces if it reaches the wall */
	{ PL_MORRIGAN       , ATCK_STAND_HK , 1, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Morrigan 5HK vs non-grounded opponents: wall bounce (launch_rules); a grounded one takes the hit's own launch (hit row 05) */
	{ PL_MORRIGAN       , 22            , 0, BOUNCE_PROP_GROUND      , 1, 2.00f },	/* Morrigan 6HK, last hit only (16, pl03_at_fwd_hk_last; a number, as the move list's reader takes no name here): a very shallow ground bounce (he rises 13.7 stage units at most, measured), then the soft knockdown; she may cancel it into 2HP or a special (pl03_com_ck, s_pl03.c) */
	{ PL_JUGGERNAUT     , ATCK_JUMP_HP  , 1, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Juggernaut 0e: ATCK_JUMP_HP */
	{ PL_JUGGERNAUT     , ATCK_JUMP_HK  , 0, BOUNCE_PROP_WALL        , 1, 0.00f },	/* Juggernaut 11: ATCK_JUMP_HK */
	{ PL_STRIDER        , 48            , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Strider Hiryu 30 */
	{ PL_STRIDER        , 50            , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Strider Hiryu 32 */
	{ PL_STRIDER        , 75            , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Strider Hiryu 4b: pl05_at_vajra, Vajra: leap, wa */
	{ PL_STRIDER        , 59            , 0, BOUNCE_PROP_WALL        , 1, 0.00f },	/* Strider Hiryu 3b */
	{ PL_STRIDER        , 66            , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Strider Hiryu 42 */
	{ PL_KEN            , 18            , 1, BOUNCE_PROP_GROUND_FORCED, 1, 0.00f },	/* Ken 12: pl27_at_fwd_hk_1, Forward + HK command n */
	{ PL_CAPTAIN_COMMANDO, 66           , 0, BOUNCE_PROP_GROUND      , 1, 10.00f },	/* Captain Commando 42: pl38_at_strike_l, Sho's slash (Commando Strike with LK, ground and air, shl38_00 type 5): a ground bounce, higher than the default 8 (the user, 2026-12-14); his later hits keep it (gb_keep) */
	{ PL_CAPTAIN_COMMANDO, 0x5d         , 0, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Captain Commando 5d: pl38_at_jkick_h_last, Captain Kick in the air with HK (air 214HK), its last hit: thrown at the wall (launch_rules) and off it (the user, 2026-12-14) */
} ;

/* Launches for rules above: the speed, in dots a frame, a matching wall bounce throws the victim
   at, away from the attacker and up, in place of the hit's own knock-back when that is weaker.
   The victim bounces only if the arc reaches the wall; one that lands first is down in a soft
   knockdown. Kept apart from bounce_rules so the move editor's table keeps its shape. */
typedef struct LAUNCH_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
	Float spd_x;
	Float spd_y;
} LAUNCH_RULE;

static const LAUNCH_RULE launch_rules[] = {
	{ PL_KEN, ATCK_STAND_HK, 5.0f, 6.5f },	/* Ken 5HK */
	{ PL_MORRIGAN, ATCK_STAND_HK, 5.0f, 6.5f },	/* Morrigan 5HK */
	{ PL_AKUMA, 0x5c, 8.0f, 6.5f },	/* Akuma air Messatsu Gou Rasen, its last hit: fast enough to reach the wall from most of the screen */
	{ PL_CAPTAIN_COMMANDO, 0x5d, 7.0f, 6.5f },	/* Captain Commando air 214HK, its last hit */
} ;

/* Hits that keep their data's launch (a reaction of BU_O: the same arc, the same KO throw) but end it
   in a soft knockdown: no air recovery, and the ground recovery (ukemi_flag 120) a hard knockdown
   lacks. No bounce and no change to the speeds. Kept apart from bounce_rules, like launch_rules, so
   the move editor's table keeps its shape. */
typedef struct SOFT_DOWN_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
} SOFT_DOWN_RULE;

static const SOFT_DOWN_RULE soft_down_rules[] = {
	{ PL_STRIDER, 0x5d },	/* Strider Formation A, 236HK and the Gamma assist: pl05_at_formation_a_h, the bird (shl05_02 type 6) */
	/* Morrigan Shadow Blade, ground and air, LP and HP: pl03_special_05..08 hit rows 0x30..0x35. The move's hits
	   all share a reaction (BU_O) and any of them can be the last the opponent takes, so every row is listed. */
	{ PL_MORRIGAN, 0x30 },
	{ PL_MORRIGAN, 0x31 },
	{ PL_MORRIGAN, 0x32 },
	{ PL_MORRIGAN, 0x33 },
	{ PL_MORRIGAN, 0x34 },
	{ PL_MORRIGAN, 0x35 },
	{ PL_MORRIGAN, pl03_at_dsoul_h },	/* Morrigan 214HP, the 60 degree Diagonal Soul Fist, and the double's twin of her 236HP */
} ;

/* Bounces that end in a hard knockdown: the victim cannot recover when it lands (ukemi_flag 0: no ground recovery,
   so it lies down for the full time), where every other bounce ends soft (ukemi_flag 120: the ground recovery of
   pl_com.c, sjump_ukemi_ck, is allowed). The air recovery is already refused by every bounce (recover_ng_flag). A hit
   row of reaction 21 (dm_buttobi_ukemi_ng) is the same hard knockdown without a bounce, and needs no rule. fall_spd:
   the speed the victim is driven to the floor at, in DOT_Y units, in place of the usual 5 (0 = the usual): a slam. */
typedef struct HARD_DOWN_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
	Float fall_spd;
} HARD_DOWN_RULE;

static const HARD_DOWN_RULE hard_down_rules[] = {
	{ PL_AKUMA, 0x5b, 12.0f },	/* Akuma Gou Shouryuuken follow-up 22HP (pl1e_at_fu_hp): slammed down at 12 dots a frame, bounced, then down hard */
} ;

/* What a hit does to an opponent in the air (air_hit_rules) or on the ground, standing or crouching
   (ground_hit_rules), where that differs from its hit row: one row for a hit row and a version of its move. The move
   editor writes the rows of each table between its two marks: its "Against an Airborne Opponent" block those of
   air_hit_rules, its "Against a Grounded Opponent" block those of ground_hit_rules. The first row that names a
   version is the one that counts (hit_rule_find), in the game and in the tools. An opponent lying down takes the
   row's own reaction from either table.
   level: the version of the move (the attacker's atck_level): 0 light, 1 heavy, 2 both.
   down: 0 the row's own reaction; 1 a soft knockdown: a victim the hit knocks off its feet (reactions 1, 2, 4, 7, 10
   and 17, as the stance leaves them) cannot recover in the air (recover_ng_flag) but can on the floor (ukemi_flag
   120); 2 a hard knockdown: not on the floor either (ukemi_flag 0: dm_buttobi_down, dm_away_down and the others then
   leave it down for the full time). The hit keeps its row's reaction and poses. A hit that only pushes a grounded
   opponent back (reaction 0) knocks nothing down, so `down` does nothing to it.
   vector, power: the launch angle (0..31) and knock-back power (0..15) in place of the row's (dm_dir and dm_lv,
   pl_bounce_hit_rule_set, called by dm_data_set in src/pl_dmg.c); HIT_RULE_OWN keeps the row's.
   The knockdown is applied on the hit itself (pl_bounce_on_damage_post), so a cancel in the hit stop keeps it, and
   PDS can take it (pds_strip_set). */
#define HIT_RULE_OWN 0xff

typedef struct HIT_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
	Uint8 level;
	Uint8 down;
	Uint8 vector;
	Uint8 power;
} HIT_RULE;

static const HIT_RULE air_hit_rules[] = {
	/* AIR_HIT_RULES_BEGIN */
	{ PL_AKUMA          , 0x15, 0, 2, 0xff, 0xff },	/* Akuma Tenma Kuujinkyaku, the light dive j236LK (pl1e_at_kuujin, s_pl1e.c): a hard knockdown */
	{ PL_HAYATO         , 0x4a, 2, 2, 0xff, 0xff },	/* Hayato's chained attack that knocks away (pl12_at_chain_11, s_pl12.c): a hard knockdown, as on the ground (ground_hit_rules) */
	{ PL_CAPTAIN_COMMANDO, 0x3c, 2, 2, 0xff, 0xff },	/* Captain Commando's Captain Sword, its last hit (pl38_at_sword_last, shl38_02.c): a hard knockdown after its flight off the screen (the user, 2026-12-14) */
	/* AIR_HIT_RULES_END */
	{ 0xff, 0xff, 0, 0, 0xff, 0xff }
} ;

static const HIT_RULE ground_hit_rules[] = {
	/* GROUND_HIT_RULES_BEGIN */
	{ PL_HAYATO         , 0x4a, 2, 2, 0xff, 0xff },	/* Hayato's chained attack that knocks away (pl12_at_chain_11, s_pl12.c): a hard knockdown. The stock game took the ground recovery in the routine of the chain's next attack (chain08_atck), each frame while that ran; the rule gives it on the hit itself (the user, 2026-12-14) */
	{ PL_CAPTAIN_COMMANDO, 0x3c, 2, 2, 0xff, 0xff },	/* Captain Commando's Captain Sword, its last hit (pl38_at_sword_last, shl38_02.c): a hard knockdown, also on an opponent it lifts off the floor (ATR_DOWN_LIFT) (the user, 2026-12-14) */
	/* GROUND_HIT_RULES_END */
	{ 0xff, 0xff, 0, 0, 0xff, 0xff }
} ;

/* The row of air_hit_rules (air) or ground_hit_rules for the hit dm_w has just taken, 0 when it has none. */
static const HIT_RULE *hit_rule_find( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w, int air )
{
	const PLAYER_WORK *own = dm_w->dm_at_w ? dm_w->dm_at_w : at_w ;
	const HIT_RULE *rules = air ? air_hit_rules : ground_hit_rules ;
	Uint8 atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	int i ;
	int count = ( int )( ( air ? sizeof( air_hit_rules ) : sizeof( ground_hit_rules ) ) / sizeof( HIT_RULE ) ) - 1 ;

	if( !own ) return 0 ;
	for( i = 0 ; i < count ; i ++ ){
		const HIT_RULE *r = &rules[i] ;

		if( r->pl_type != own->pl_type || r->atck_no != atck_no ) continue ;
		if( r->level != 2 && r->level != !!own->atck_level ) continue ;
		return r ;
	}
	return 0 ;
}

/* The launch a rule gives a hit, by the stance it finds the opponent in: called by dm_data_set (src/pl_dmg.c) once it
   has taken the hit row's angle and power, before the reaction reads them. */
void pl_bounce_hit_rule_set( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	const HIT_RULE *r ;

	if( !dm_w || dm_w->pl_stance == STANCE_DOWN ) return ;
	if( !( r = hit_rule_find( dm_w, at_w, dm_w->pl_stance == STANCE_AIR ) ) ) return ;
	if( r->vector != HIT_RULE_OWN ) dm_w->dm_dir = r->vector & 31 ;
	if( r->power != HIT_RULE_OWN ) dm_w->dm_lv = r->power & 15 ;
}

/* A reaction that ends with the fighter lying down, where its last step asks ukemi_flag for the ground recovery
   (src/pl_dm.c: dm_buttobi_down, dm_sweep_move, dm_07_3, dm_away_down, dm_slam_down): the number the reaction's own
   routine leaves in dm_no. */
static int down_reaction_ck( Uint8 dm_no )
{
	return dm_no == 1 || dm_no == 2 || dm_no == 4 || dm_no == 7 || dm_no == 10 || dm_no == 17 ;
}

/* The knockdown a rule gives a hit, once the reaction has run. PDS (pl_pds.c) takes the knockdown away once the air
   recovery is given back (PDS_TECH), and makes a hard one soft (PDS_NO_HARD). */
static void hit_down_apply( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	const HIT_RULE *r ;
	Uint8 stance = bounce_state[dm_w->work_no].hit_stance ;

	if( !dm_w->vital_new || ( dm_w->pds_strip & PDS_TECH ) ) return ;	/* routine_1 becomes PL_DAMAGE only after this hook */
	if( stance == STANCE_DOWN || !down_reaction_ck( dm_w->dm_no ) ) return ;
	if( !( r = hit_rule_find( dm_w, at_w, stance == STANCE_AIR ) ) || !r->down ) return ;
	dm_w->recover_ng_flag = 1 ;
	dm_w->ukemi_flag = r->down == 2 && !( dm_w->pds_strip & PDS_NO_HARD ) ? 0 : 120 ;
}

/* Raises the victim's speed to at least spd_x (dots a frame, away from the attacker) and spd_y (up). */
static void bounce_launch_apply( PLAYER_WORK *dm_w, Float dir, Float spd_x, Float spd_y )
{
	if( dm_w->spd.x * dir < DOT_X( spd_x ) ) dm_w->spd.x = dir * DOT_X( spd_x ) ;
	if( dm_w->spd.y < DOT_Y( spd_y ) ) dm_w->spd.y = DOT_Y( spd_y ) ;
	dm_w->pl_stance = STANCE_AIR ;
}

static void bounce_launch_set( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w, Float dir )
{
	Uint8 atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	int i ;
	int count = ( int )( sizeof( launch_rules ) / sizeof( launch_rules[0] ) ) ;

	for( i = 0 ; i < count ; i ++ ){
		const LAUNCH_RULE *l = &launch_rules[i] ;

		if( l->pl_type != at_w->pl_type || l->atck_no != atck_no ) continue ;
		bounce_launch_apply( dm_w, dir, l->spd_x, l->spd_y ) ;
		return ;
	}
}

/* Throws that bounce the victim. A throw never passes through pl_dmg.c: the thrower hands the victim to
   caught_blow (catch_type 1), which flings it with the throw's hit data. pl_bounce_on_catch_release, called by
   caught_blow_init, matches the thrower's character and the throw's attack number (the victim's atck_no)
   against this table. Kept apart from bounce_rules so the move editor's table keeps its shape, and because
   a throw's number is not a hit's: pl_dmg.c never sees these rows. The air throw (pl03_at_air_throw_p) and
   Vector Drain (pl03_at_vector) are catch_type 2 and release by caught_slam, never by caught_blow, so they
   are not in it. spd_x / spd_y: the launch of a wall bounce, in dots a frame (0 = the throw's own knock-back). */
typedef struct CATCH_BOUNCE_RULE {
	Uint8 pl_type;
	Uint8 atck_no;
	Uint8 prop;				/* BOUNCE_PROP */
	Float bounce_height;	/* rebound Y velocity in DOT_Y units (0 = default) */
	Float spd_x;
	Float spd_y;
} CATCH_BOUNCE_RULE;

static const CATCH_BOUNCE_RULE catch_bounce_rules[] = {
	{ PL_MORRIGAN, pl03_at_throw_p, BOUNCE_PROP_GROUND, 8.00f, 0.0f, 0.0f },	/* Morrigan's ground punch throw (HP) */
	{ PL_MORRIGAN, pl03_at_throw_k, BOUNCE_PROP_WALL  , 6.50f, 5.0f, 6.5f },	/* Morrigan's ground kick throw (HK): the grip's release */
} ;

static void bounce_clear_motion( Uint8 work_no )
{
	if( work_no >= 6 ) return ;
	bounce_state[work_no].mode = BOUNCE_MODE_NONE ;
	bounce_state[work_no].wall_dir = 0 ;
	bounce_state[work_no].char_switched = 0 ;
	bounce_state[work_no].bounce_height = 0.0f ;
	bounce_state[work_no].hard_down = 0 ;
	bounce_state[work_no].fall_spd = 0.0f ;
	bounce_state[work_no].pds_no_bounce = 0 ;
	bounce_state[work_no].gb_keep = 0 ;
}

/* The knockdown the bounce in flight ends in, for the training snapshot (src/dc/training_api.c): -1 when pl_w has
   no bounce in flight, 1 for a hard knockdown (hard_down_rules), 0 for a soft one. A bounce's fall holds ukemi_flag
   at 0 whichever it is, so the flag alone does not tell. */
int pl_bounce_down_kind( const PLAYER_WORK *pl_w )
{
	const PL_BOUNCE_STATE *st ;

	if( !pl_w || pl_w->work_no >= 6 ) return -1 ;
	st = &bounce_state[pl_w->work_no] ;
	if( st->mode == BOUNCE_MODE_NONE ) return -1 ;
	return st->hard_down ? 1 : 0 ;
}

static void bounce_quake( const PLAYER_WORK *pl_w )
{
	Sint8 lv = pl_w->weight < 5 ? 1 : 3 ;

	scr_work.quake_level = lv ;
	scr_work.quake_flag = 1 ;
}

/* Do not hijack throws, holds, snapbacks, dizzy stuns, or armored/sandbag states. */
static int bounce_hijack_ng( const PLAYER_WORK *dm_w )
{
	return dm_w->snap_partner || dm_w->dm_no == 3 || dm_w->dm_no == 5 || dm_w->dm_no == 6 || dm_w->dm_no == 12 || dm_w->dm_no == 19 ;
}

static const HARD_DOWN_RULE *hard_down_find( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	Uint8 atck_no ;
	int i ;
	int count = ( int )( sizeof( hard_down_rules ) / sizeof( hard_down_rules[0] ) ) ;

	if( !dm_w || !at_w ) return 0 ;
	atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	for( i = 0 ; i < count ; i ++ ){
		if( hard_down_rules[i].pl_type == at_w->pl_type && hard_down_rules[i].atck_no == atck_no ) return &hard_down_rules[i] ;
	}
	return 0 ;
}

static int soft_down_ck( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	Uint8 atck_no ;
	int i ;
	int count = ( int )( sizeof( soft_down_rules ) / sizeof( soft_down_rules[0] ) ) ;

	if( !dm_w || !at_w || bounce_hijack_ng( dm_w ) ) return 0 ;
	atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	for( i = 0 ; i < count ; i ++ ){
		if( soft_down_rules[i].pl_type == at_w->pl_type && soft_down_rules[i].atck_no == atck_no ) return 1 ;
	}
	return 0 ;
}

static const BOUNCE_RULE *bounce_rule_find( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	Uint8 atck_no ;
	int i ;
	int count ;

	if( !dm_w || !at_w ) return 0 ;
	if( bounce_hijack_ng( dm_w ) ) return 0 ;

	atck_no = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
	count = ( int )( sizeof( bounce_rules ) / sizeof( bounce_rules[0] ) ) ;
	for( i = 0 ; i < count ; i ++ ){
		const BOUNCE_RULE *rule = &bounce_rules[i] ;

		if( rule->prop == BOUNCE_PROP_NONE ) continue ;
		if( at_w->pl_type != rule->pl_type || atck_no != rule->atck_no ) continue ;
		if( rule->need_air && dm_w->pl_stance != STANCE_AIR ) continue ;
		return rule ;
	}
	return 0 ;
}

static Float bounce_away_dir( const PLAYER_WORK *dm_w, const PLAYER_WORK *at_w )
{
	( void )at_w ;
	if( dm_w->back_spd_x > 0.0f ) return 1.0f ;
	if( dm_w->back_spd_x < 0.0f ) return -1.0f ;
	return dm_w->dm_at_dir ? -1.0f : 1.0f ;
}

/* The spinning damage sprite faces the way it travels (the art faces left). */
static void bounce_spin_face_dir( PLAYER_WORK *pl_w )
{
	if( pl_w->spd.x > 0.0f ) pl_w->disp_dir = 1 ;
	else if( pl_w->spd.x < 0.0f ) pl_w->disp_dir = 0 ;
}

/* Whether the bounce is flying on the spin pose (Char_Damage 28): the flight to the wall, the fall to the
   floor and the rise and fall after it. A later wall hit's knock-back (BOUNCE_MODE_WALL_KNOCKBACK) spins only
   until its top, where bounce_arc_move gives it the falling pose. The rebound off the wall and the drop from
   it have poses of their own. */
static int bounce_spin_ck( const PL_BOUNCE_STATE *st )
{
	switch( st->mode ){
	case BOUNCE_MODE_GROUND_FALL:
	case BOUNCE_MODE_GROUND_RISE:
	case BOUNCE_MODE_WALL_FLY:
	case BOUNCE_MODE_WALL_NO_BOUNCE_FLY:
		return 1 ;
	case BOUNCE_MODE_WALL_KNOCKBACK:
		return !st->char_switched ;
	default:
		return 0 ;
	}
}

/* The spin pose is drawn upright (Char_Damage 29 is the same spin drawn head down, with the same boxes and
   timing in every character: a bounce does not use it, as the turn does its work for any path). Turn the body
   in the screen's plane so that its head leads the motion:
   rot[2] from the speed, about the middle of the body (rot_ofs_y, in dots, is up when negative). One stage
   unit is as long across the screen as up it, so the speed's own angle is the one seen. A sprite's turn is
   counter-clockwise, and sprite_disp (src/sprite.c) turns a flipped sprite the other way round, so the
   angle's sign goes with disp_dir. The angle is the game's own arctangent (256 steps a turn), not libm's.
   The hit, push and catch boxes are not turned. */
static void bounce_turn_set( PLAYER_WORK *pl_w, PL_BOUNCE_STATE *st )
{
	if( pl_w->spd.x == 0.0f && pl_w->spd.y == 0.0f ) return ;
	bounce_spin_face_dir( pl_w ) ;
	st->turn_ang = ( nlAtan256( pl_w->disp_dir ? pl_w->spd.x : -pl_w->spd.x, pl_w->spd.y ) << 8 ) & 0xffff ;
	st->turned = 1 ;
	pl_w->rot[2] = st->turn_ang ;
	pl_w->rot_ofs_x = 0 ;
	pl_w->rot_ofs_y = -( pl_w->size_top / 2 ) ;
}

/* Upright again, unless something else (a new hit, a throw's grip) has set the turn since. */
static void bounce_turn_clr( PLAYER_WORK *pl_w, PL_BOUNCE_STATE *st )
{
	if( !st->turned ) return ;
	st->turned = 0 ;
	if( pl_w->rot[2] != st->turn_ang ) return ;
	pl_w->rot[2] = 0 ;
	pl_w->rot_ofs_y = 0 ;
}

static void bounce_wall_vfx( PLAYER_WORK *pl_w, Sint8 wall_dir )
{
	VEC3 vfx_pos ;

	vfx_pos.x = ( pl_w->wall_flag & WALL_RIGHT ) ? scr_work.scr_right : scr_work.scr_left ;
	vfx_pos.y = pl_w->pos.y + ( pl_w->size_top / 2 ) * pl_w->scale.y * 2.142857f ;
	vfx_pos.z = pl_w->pos.z ;
	shock_wall_set( &vfx_pos, wall_dir ) ;
}

static void bounce_wall_check_sfx( PLAYER_WORK *pl_w )
{
	if( pl_w->wall_flag && !pl_w->wall_hit_flag ){
		pl_w->wall_hit_flag = 1 ;
		down_se_req( pl_w ) ;
		wall_dust_set( pl_w ) ;
	}
}

static void bounce_finish_to_down( PLAYER_WORK *pl_w )
{
	Uint8 hard = bounce_state[pl_w->work_no].hard_down ;

	bounce_clear_motion( pl_w->work_no ) ;
	pl_w->spd.y = 0.0f ;
	pl_w->acc.y = 0.0f ;
	pl_w->dm_no = 2 ;
	pl_w->routine_2 = 2 ;		/* hand off to dm_buttobi_down */
	pl_w->pl_stance = STANCE_DOWN ;
	pl_w->ukemi_flag = hard ? 0 : 120 ;	/* untouched end of bounce settles as a soft knockdown; a hard one (hard_down_rules) has no ground recovery */
	pl_char_set( pl_w, Char_Damage, 26 ) ;
}

static void bounce_arc_move( PLAYER_WORK *pl_w, PL_BOUNCE_STATE *st, int apply_x_drag, Uint8 fall_char )
{
	dm_blow_move( pl_w ) ;
	if( apply_x_drag ){
		pl_w->spd.x *= 0.96f ;
	}
	pl_char_move( pl_w ) ;
	if( st->mode != BOUNCE_MODE_WALL_KNOCKBACK ) bounce_wall_check_sfx( pl_w ) ;
	if( fall_char && !st->char_switched && pl_w->spd.y <= 0.0f ){
		st->char_switched = 1 ;
		pl_char_set( pl_w, Char_Damage, fall_char ) ;
	}
	if( pl_w->spd.y <= 0.0f && pl_land_ck( pl_w ) ){
		land_se_req( pl_w ) ;
		land_dust_set( &pl_w->pos, pl_w->pl_no ) ;
		bounce_finish_to_down( pl_w ) ;
	}
}

static void bounce_wall_fly_move( PLAYER_WORK *pl_w, PL_BOUNCE_STATE *st, int do_bounce )
{
	Uint8 hit_expected_wall ;

	hit_expected_wall = ( st->wall_dir > 0 && ( pl_w->wall_flag & WALL_RIGHT ) )
	                 || ( st->wall_dir < 0 && ( pl_w->wall_flag & WALL_LEFT ) ) ;
	if( hit_expected_wall ){
		Float rebound_y ;

		st->wb_count ++ ;
		pl_w->wall_hit_flag = 1 ;
		down_se_req( pl_w ) ;
		pl_se_req( pl_w, 50 ) ;
		dm_voice_req( pl_w ) ;
		wall_dust_set( pl_w ) ;
		bounce_wall_vfx( pl_w, st->wall_dir ) ;
		/* Stop spinning and face back into the stage with a natural knockback pose. */
		pl_w->disp_dir = st->wall_dir > 0 ? 1 : 0 ;
		if( do_bounce ){
			bounce_quake( pl_w ) ;
			pl_w->spd.x = st->wall_dir > 0 ? -DOT_X( 6.5f ) : DOT_X( 6.5f ) ;
			pl_w->acc.x = 0.0f ;
			rebound_y = st->bounce_height > 0.0f
			          ? st->bounce_height
			          : ( pl_w->pos.y > pl_w->ground_y + DOT_Y( 90.0f ) ? 5.5f : 7.5f ) ;
			pl_w->spd.y = DOT_Y( rebound_y ) ;
			pl_w->acc.y = -DOT_Y( 0.375f ) ;
			pl_w->pl_stance = STANCE_AIR ;
			st->mode = BOUNCE_MODE_WALL_REBOUND ;
			st->char_switched = 0 ;
			pl_char_set( pl_w, Char_Damage, 17 ) ;
		} else {
			/* The second wall contact drops straight into a soft knockdown. */
			pl_w->spd.x = 0.0f ;
			pl_w->acc.x = 0.0f ;
			pl_w->spd.y = 0.0f ;
			pl_w->acc.y = -DOT_Y( 0.375f ) ;
			pl_w->ukemi_flag = 120 ;
			st->mode = BOUNCE_MODE_WALL_NO_BOUNCE_FALL ;
			st->char_switched = 1 ;
			pl_char_set( pl_w, Char_Damage, 22 ) ;
		}
		dm_blow_move( pl_w ) ;
		pl_char_move( pl_w ) ;
		return ;
	}
	dm_blow_move( pl_w ) ;
	pl_char_move( pl_w ) ;
	if( pl_w->spd.y <= 0.0f && pl_land_ck( pl_w ) ){
		land_se_req( pl_w ) ;
		land_dust_set( &pl_w->pos, pl_w->pl_no ) ;
		bounce_finish_to_down( pl_w ) ;
	}
}

void pl_bounce_reset_all( void )
{
	int i ;

	for( i = 0 ; i < 6 ; i ++ ){
		bounce_state[i].gb_used = 0 ;
		bounce_state[i].wb_count = 0 ;
		bounce_clear_motion( ( Uint8 )i ) ;
	}
}

void pl_bounce_combo_reset( const PLAYER_WORK *pl_w )
{
	if( !pl_w || pl_w->work_no >= 6 ) return ;
	bounce_state[pl_w->work_no].gb_used = 0 ;
	bounce_state[pl_w->work_no].wb_count = 0 ;
	bounce_clear_motion( pl_w->work_no ) ;
}

/* PDS (pl_pds.c): what this hit of a flagged move loses. pds_step is how many uses past its free ones it is on, and
   each takes the strongest property the hit still has, in this order: its bounce (a rule of bounce_rules), its hard
   knockdown (a rule of hard_down_rules, a row of reaction 21, a hard row of air_hit_rules or ground_hit_rules), the
   air recovery it refuses (any of those, a rule of soft_down_rules, a knockdown of air_hit_rules or
   ground_hit_rules, a row of reaction 2), then its hit stun three times, and at last it stops comboing. A hit starts at the first of them it has. Left in pds_strip for the reaction,
   pl_bounce_on_damage_post and the training display. Only the launches and the push-back are touched (reactions 0, 1,
   2 and 21, or a bounce): a freeze, a shock, a dizzy, a curse, a snapback, a hold and a knock-out keep what they do.
   Any other reaction that ends lying down (a sweep, a knock away) loses only the hard knockdown a rule gave it. */
static Uint8 pds_strip_set( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w, int has_bounce, int has_hard, int has_soft )
{
	const HIT_RULE *rule ;
	int left = dm_w->pds_step ;
	int no = dm_w->dm_no ;
	int has_tech_ng, stun ;
	Uint8 strip = 0 ;

	dm_w->pds_strip = 0 ;
	if( !left || !dm_w->vital_new || bounce_hijack_ng( dm_w ) ) return 0 ;
	rule = dm_w->pl_stance == STANCE_DOWN ? 0 : hit_rule_find( dm_w, at_w, dm_w->pl_stance == STANCE_AIR ) ;
	if( rule && ( !rule->down || ( no == 0 && dm_w->pl_stance != STANCE_AIR ) ) ) rule = 0 ;	/* a push-back along the ground knocks nothing down */
	if( !has_bounce && no != 0 && no != 1 && no != 2 && no != 21 ){
		/* another reaction keeps what it does: all PDS takes from it is a hard knockdown that a rule gave it */
		if( rule && rule->down == 2 && ( no == 4 || no == 7 || no == 8 || no == 10 || no == 17 || no == 18 ) ) dm_w->pds_strip = strip = PDS_NO_HARD ;
		return strip ;
	}
	if( no == 21 || ( rule && rule->down == 2 ) ) has_hard = 1 ;
	has_tech_ng = has_bounce || has_hard || has_soft || rule || no == 2 ;
	if( has_bounce && left ){ strip |= PDS_NO_BOUNCE ; left -- ; }
	if( has_hard && left ){ strip |= PDS_NO_HARD ; left -- ; }
	if( has_tech_ng && left ){ strip |= PDS_TECH ; left -- ; }
	stun = left > 3 ? 3 : left ;
	left -= stun ;
	strip |= ( Uint8 )( stun << PDS_STUN_SHIFT ) ;
	if( left ) strip |= PDS_END ;
	dm_w->pds_strip = strip ;
	return strip ;
}

int pl_bounce_on_damage_pre( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w, BOUNCE_PROP *prop_out, Uint8 *no_fly_screen_out )
{
	const BOUNCE_RULE *rule ;
	const HARD_DOWN_RULE *hard ;
	int soft ;
	Uint8 strip ;

	if( prop_out ) *prop_out = BOUNCE_PROP_NONE ;
	if( no_fly_screen_out ) *no_fly_screen_out = 0 ;
	if( !dm_w || dm_w->work_no >= 6 ) return 0 ;

	/* Any new hit cancels an in-progress bounce trajectory while preserving combo resource usage. A later hit of the attack
	   whose ground bounce is in flight (Sho's slash hits three times, the second as the victim leaves the floor) starts it
	   again whatever gb_used says: the bounce stays the move's, once a combo against other moves */
	{
		PL_BOUNCE_STATE *st = &bounce_state[dm_w->work_no] ;
		Uint8 keep = ( st->mode == BOUNCE_MODE_GROUND_FALL || st->mode == BOUNCE_MODE_GROUND_RISE ) &&
		             st->gb_type == at_w->pl_type && st->gb_atck == ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;

		bounce_clear_motion( dm_w->work_no ) ;
		st->gb_keep = keep ;
	}
	bounce_state[dm_w->work_no].hit_stance = dm_w->pl_stance ;
	rule = bounce_rule_find( dm_w, at_w ) ;
	hard = rule ? hard_down_find( dm_w, at_w ) : 0 ;
	soft = !rule && soft_down_ck( dm_w, at_w ) ;
	strip = pds_strip_set( dm_w, at_w, rule != 0, hard != 0, soft ) ;
	pl_pds_lost_note( dm_w ) ;
	if( strip & PDS_TECH ){
		/* PDS, step 3: neither the bounce nor the knockdown is left; the hit's own launch, with the air recovery */
		if( dm_w->dm_no == 2 || dm_w->dm_no == 21 ) dm_w->dm_no = 1 ;
		return 0 ;
	}
	if( !rule ){
		/* A soft knockdown: dm_buttobi_ng (2) is the launch without the air recovery. */
		if( soft ){
			dm_w->dm_no = 2 ;
			return 1 ;
		}
		if( dm_w->dm_no == 21 && ( strip & PDS_NO_HARD ) ) dm_w->dm_no = 2 ;	/* PDS, step 2: the row's hard knockdown is a soft one */
		return 0 ;
	}

	if( prop_out ) *prop_out = ( BOUNCE_PROP )rule->prop ;
	if( no_fly_screen_out ) *no_fly_screen_out = rule->no_fly_screen ;
	bounce_state[dm_w->work_no].bounce_height = rule->bounce_height ;
	bounce_state[dm_w->work_no].pds_no_bounce = ( strip & PDS_NO_BOUNCE ) != 0 ;
	if( hard ){
		bounce_state[dm_w->work_no].hard_down = !( strip & PDS_NO_HARD ) ;
		bounce_state[dm_w->work_no].fall_spd = hard->fall_spd ;
	}
	/* Use dm_buttobi_ng (2) so dm_air_combo_ck cannot set fly_screen_flag on AERIAL_FINISH hits. */
	if( rule->prop != BOUNCE_PROP_NONE ){
		dm_w->dm_no = 2 ;
		return 1 ;
	}
	return 0 ;
}

void pl_bounce_on_damage_post( PLAYER_WORK *dm_w, const PLAYER_WORK *at_w, BOUNCE_PROP prop, Uint8 no_fly_screen )
{
	PL_BOUNCE_STATE *st ;
	Float dir ;
	int is_forced ;

	if( !dm_w || dm_w->work_no >= 6 ) return ;
	if( no_fly_screen || prop != BOUNCE_PROP_NONE ){
		dm_w->fly_screen_flag = 0 ;
	}
	if( prop == BOUNCE_PROP_NONE ){
		hit_down_apply( dm_w, at_w ) ;
		return ;
	}

	st = &bounce_state[dm_w->work_no] ;
	dir = bounce_away_dir( dm_w, at_w ) ;

	switch( prop ){
	case BOUNCE_PROP_GROUND:
	case BOUNCE_PROP_GROUND_FORCED:
		is_forced = ( prop == BOUNCE_PROP_GROUND_FORCED ) ;
		dm_w->recover_ng_flag = 1 ;
		dm_w->spd.x = dir * DOT_X( 3.0f ) ;
		dm_w->acc.x = 0.0f ;
		dm_w->spd.y = -DOT_Y( st->fall_spd > 0.0f ? st->fall_spd : 5.0f ) ;
		dm_w->acc.y = -DOT_Y( 0.375f ) ;
		bounce_spin_face_dir( dm_w ) ;
		if( ( is_forced || !st->gb_used || st->gb_keep ) && !st->pds_no_bounce ){
			st->mode = BOUNCE_MODE_GROUND_FALL ;
			st->gb_type = at_w->pl_type ;
			st->gb_atck = ( Uint8 )( dm_w->dm_atck_no & ATCK_NO_MASK ) ;
			st->wall_dir = 0 ;
			st->char_switched = 0 ;
			dm_w->ukemi_flag = 0 ;
			pl_char_set( dm_w, Char_Damage, 28 ) ;	/* the upright spin: pl_bounce_turn points its head down the fall */
		} else {
			/* Already spent in this combo, or taken by PDS: falls directly into knockdown without bouncing. PDS keeps
			   the move's own knockdown: hard when its rule says so and PDS has not softened it. */
			if( st->pds_no_bounce ) dm_w->ukemi_flag = st->hard_down ? 0 : 120 ;
			bounce_clear_motion( dm_w->work_no ) ;
		}
		break ;

	case BOUNCE_PROP_WALL:
	case BOUNCE_PROP_WALL_FORCED:
		dm_w->recover_ng_flag = 1 ;
		dm_w->wall_ng_timer = 0 ;
		if( dm_w->pos.y < dm_w->ground_y + 8.0f ){
			dm_w->pos.y = dm_w->ground_y + 8.0f ;
		}
		dm_w->spd.x = dm_w->back_spd_x ;
		dm_w->acc.x = 0.0f ;
		dm_w->spd.y = dm_w->back_spd_y ;
		dm_w->acc.y = -DOT_Y( 0.375f ) ;
		bounce_launch_set( dm_w, at_w, dir ) ;
		st->wall_dir = dir > 0.0f ? 1 : -1 ;
		st->char_switched = 0 ;
		bounce_spin_face_dir( dm_w ) ;
		pl_char_set( dm_w, Char_Damage, 28 ) ;
		if( st->pds_no_bounce ){
			st->mode = BOUNCE_MODE_WALL_KNOCKBACK ;	/* PDS took the bounce: it follows its launch into its knockdown */
		} else if( !st->wb_count ){
			st->mode = BOUNCE_MODE_WALL_FLY ;
			dm_w->ukemi_flag = 0 ;
		} else if( st->wb_count == 1 ){
			st->mode = BOUNCE_MODE_WALL_NO_BOUNCE_FLY ;
		} else {
			st->mode = BOUNCE_MODE_WALL_KNOCKBACK ;
		}
		break ;

	default:
		break ;
	}
}

/* The release of a throw that bounces (catch_bounce_rules). Called by caught_blow_init, with the victim still
   in PL_CAUGHT and its atck_no the throw's number. When catch_w (the thrower) and that number match a rule it
   does what caught_blow_init does (the throw's damage by catch_hit_set, once, the first-hit bookkeeping, the
   knock-back's speeds), but hands the victim to the hit state instead of keeping it in PL_CAUGHT: PL_DAMAGE
   with dm_no 2 and the rule's bounce started through pl_bounce_on_damage_post, which pl_bounce_dm_move then
   runs to the knockdown. Returns 1 (the caller returns at once) or 0 and changes nothing. */
int pl_bounce_on_catch_release( PLAYER_WORK *dm_w )
{
	const CATCH_BOUNCE_RULE *rule = 0 ;
	PLAYER_WORK *at_w ;
	Uint8 atck_no ;
	Float dir ;
	int i ;
	int count = ( int )( sizeof( catch_bounce_rules ) / sizeof( catch_bounce_rules[0] ) ) ;

	if( !dm_w || dm_w->work_no >= 6 || dm_w->routine_1 != PL_CAUGHT ) return 0 ;
	at_w = dm_w->catch_w ;
	if( !at_w || dm_w->snap_partner ) return 0 ;
	atck_no = ( Uint8 )( dm_w->atck_no & ATCK_NO_MASK ) ;
	for( i = 0 ; i < count ; i ++ ){
		if( catch_bounce_rules[i].pl_type == at_w->pl_type && catch_bounce_rules[i].atck_no == atck_no ){
			rule = &catch_bounce_rules[i] ;
			break ;
		}
	}
	if( !rule ) return 0 ;

	/* what caught_blow_init does before it flings the victim */
	dm_w->catch_cnt ++ ;
	dm_w->wall_hit_flag = 0 ;
	first_atck_catch( dm_w ) ;
	dm_w->hit_data_adrs = &at_w->hit_data_tbl[atck_no] ;
	catch_hit_set( dm_w ) ;						/* the throw's damage, once; dm_dir, dm_lv, dm_atck_no, dm_at_w */
	dm_w->recover_timer = dm_w->dm_recover_time ;
	dm_w->disp_dir = dm_w->pl_dir ;
	if( dm_w->atck_no & ATCK_DIR ){
		dm_w->dm_dir = at_w->dir ;
		if( at_w->disp_dir ) dm_w->dm_dir = ( 32 - dm_w->dm_dir ) & 31 ;
	}
	catch_blow_spd_set( dm_w ) ;				/* back_spd_x / back_spd_y: the throw's own knock-back, away from the thrower */

	/* the hit state, as a launched hit leaves it (src/pl_dmg.c) */
	bounce_clear_motion( dm_w->work_no ) ;
	bounce_state[dm_w->work_no].bounce_height = rule->bounce_height ;
	dm_w->dm_no = 2 ;							/* dm_buttobi_ng: no air recovery, no fly screen */
	dm_w->routine_1 = PL_DAMAGE ;
	dm_w->routine_2 = dm_w->routine_3 = 0 ;
	dm_w->pl_stance = STANCE_AIR ;
	dm_w->disp_flag = 1 ;
	dm_w->rot[2] = 0 ;
	dm_w->scale = dm_w->pl_scale ;
	dm_w->alpha = 1.0f ;
	dm_w->acc.y = -DOT_Y( 0.375f ) ;
	act_st_set( dm_w, N_DAMAGE ) ;
	pl_bounce_on_damage_post( dm_w, at_w, ( BOUNCE_PROP )rule->prop, 1 ) ;
	if( rule->spd_x > 0.0f || rule->spd_y > 0.0f ){
		dir = bounce_away_dir( dm_w, at_w ) ;
		bounce_launch_apply( dm_w, dir, rule->spd_x, rule->spd_y ) ;
	}
	return 1 ;
}

int pl_bounce_dm_move( PLAYER_WORK *pl_w )
{
	PL_BOUNCE_STATE *st ;

	if( !pl_w || pl_w->work_no >= 6 ) return 0 ;
	st = &bounce_state[pl_w->work_no] ;
	if( st->mode == BOUNCE_MODE_NONE ) return 0 ;
	if( pl_w->routine_1 != PL_DAMAGE || pl_w->dm_no != 2 ){
		bounce_clear_motion( pl_w->work_no ) ;
		return 0 ;
	}

	if( vs_sys_work.vs_st < VS_END_WAIT && pl_w->ko_flag && pl_w->wall_hit_flag ){
		pl_w->catch_ng_timer = 2 ;
	}

	switch( st->mode ){
	case BOUNCE_MODE_GROUND_FALL:
		dm_blow_move( pl_w ) ;
		pl_char_move( pl_w ) ;
		bounce_wall_check_sfx( pl_w ) ;
		if( pl_w->spd.y <= 0.0f && pl_land_ck( pl_w ) ){
			Float rise_y = st->bounce_height > 0.0f ? st->bounce_height : 8.0f ;

			down_se_req( pl_w ) ;
			pl_se_req( pl_w, 50 ) ;
			dm_voice_req( pl_w ) ;
			land_dust_set( &pl_w->pos, pl_w->pl_no ) ;
			shock_set( &pl_w->pos, 0 ) ;
			bounce_quake( pl_w ) ;
			pl_w->spd.x *= 0.4f ;
			pl_w->acc.x = 0.0f ;
			pl_w->spd.y = DOT_Y( rise_y ) ;
			pl_w->acc.y = -DOT_Y( 0.375f ) ;
			pl_w->pl_stance = STANCE_AIR ;
			st->gb_used = 1 ;
			st->mode = BOUNCE_MODE_GROUND_RISE ;
			st->char_switched = 0 ;
			bounce_spin_face_dir( pl_w ) ;
			pl_char_set( pl_w, Char_Damage, 28 ) ;
		}
		return 1 ;

	case BOUNCE_MODE_GROUND_RISE:
		bounce_arc_move( pl_w, st, 0, 0 ) ;	/* no falling pose: the spin turns over at the top by itself (pl_bounce_turn) */
		return 1 ;

	case BOUNCE_MODE_WALL_FLY:
		bounce_wall_fly_move( pl_w, st, 1 ) ;
		return 1 ;

	case BOUNCE_MODE_WALL_NO_BOUNCE_FLY:
		bounce_wall_fly_move( pl_w, st, 0 ) ;
		return 1 ;

	case BOUNCE_MODE_WALL_REBOUND:
		bounce_arc_move( pl_w, st, 1, 22 ) ;
		return 1 ;

	case BOUNCE_MODE_WALL_NO_BOUNCE_FALL:
	case BOUNCE_MODE_WALL_KNOCKBACK:
		bounce_arc_move( pl_w, st, 0, 22 ) ;
		return 1 ;

	default:
		bounce_clear_motion( pl_w->work_no ) ;
		return 0 ;
	}
}

/* The bounce's spin, head first along its path. Called for every fighter after its frame's move (player_move,
   src/pl_main.c), so the turn follows the path as it bends, and by pl_damage (src/pl_dmg.c) on the hit itself,
   which has just put the body upright: the hit stop is then shown turned too. A fighter that is no longer
   flying on a spin pose, however it left it (the wall, the floor, a new hit, a throw, a tag, the combo's end),
   is put upright. */
void pl_bounce_turn( PLAYER_WORK *pl_w )
{
	PL_BOUNCE_STATE *st ;

	if( !pl_w || pl_w->work_no >= 6 ) return ;
	st = &bounce_state[pl_w->work_no] ;
	if( pl_w->routine_0 == PL_FIGHT && pl_w->routine_1 == PL_DAMAGE && pl_w->dm_no == 2 && bounce_spin_ck( st ) ){
		bounce_turn_set( pl_w, st ) ;
	} else {
		bounce_turn_clr( pl_w, st ) ;
	}
}

#ifdef HOST_PORT
void pl_bounce_used_get( int work_no, int *gb, int *wb )
{
	if( work_no < 0 || work_no >= 6 ){
		if( gb ) *gb = 0 ;
		if( wb ) *wb = 0 ;
		return ;
	}
	if( gb ) *gb = bounce_state[work_no].gb_used ? 1 : 0 ;
	if( wb ) *wb = bounce_state[work_no].wb_count ;
}
#endif
