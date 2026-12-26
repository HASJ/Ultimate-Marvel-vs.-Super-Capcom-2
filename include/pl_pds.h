/* PDS, the property deterioration system: a flagged move repeated in one combo deals less on every use and, past its
   free uses, loses its properties step by step (src/pl_pds.c). */
#ifndef PL_PDS_H
#define PL_PDS_H

#define PDS_FREE_USES	3	/* uses of a move in a combo that keep every property but the damage */
#define PDS_FREE_USES_NML	5	/* the same for a normal or command normal (N_NML_ATCK, N_CMD_ATCK) */
#define PDS_DMG_PCT		80	/* the percent of the last use's damage each repeat deals */
#define PDS_STEP_ALL	200	/* a pds_step past every step of any move: the move no longer combos */
#define PDS_SLOTS		32	/* moves followed in one combo on one victim (pds_victims in pl_pds.c) */
#define PDS_SNAP_FALL	25	/* a snapback juggle: the percent each repeat in a row of the same move adds to the pull that brings the fighter down (dm_blow_move) */

/* pds_strip: what a hit of a flagged move has lost, the strongest property first */
#define PDS_NO_BOUNCE	0x01	/* step 1: its ground or wall bounce; it keeps its knockdown */
#define PDS_NO_HARD		0x02	/* step 2: its hard knockdown is a soft one */
#define PDS_TECH		0x04	/* step 3: the air recovery it refused is allowed */
#define PDS_STUN_MASK	0x30	/* step 4: how many times its hit stun has been cut, 0 to 3 */
#define PDS_STUN_SHIFT	4
#define PDS_END			0x80	/* step 5: it no longer combos */

/* The installs PDS knows (pl_pds_install reads each on its fighter). The ones in pds_exempt_installs (pl_pds.c) exempt
   their fighter's flagged moves from the steps while they last. A new one is added at the end: the numbers are kept */
#define PDS_INST_HAYATO_FIELD		1	/* Hayato's Plasma Field: hyper_timer */
#define PDS_INST_STRIDER_OUROBOROS	2	/* Strider's Ouroboros: option_flag */
#define PDS_INST_WOLVERINE_CHARGE	3	/* both Wolverines' Berserker Charge: speed_up_timer */
#define PDS_INST_JUGGERNAUT_POWERUP	4	/* Juggernaut's Cytorrak Power-up, until a hit uses it: pw_on */
#define PDS_INST_SAMURAI_ELEMENT	5	/* Silver Samurai's fire, ice or thunder: elem_flag and elem_timer */
#define PDS_INST_ZANGIEF_MECHA		6	/* Mecha Zangief, which has no time limit: ARMOR_HEAVY */
#define PDS_INST_COLOSSUS_ARMOR		7	/* Colossus's Super Armor: armor_flag and his armor_timer */
#define PDS_INST_SPIRAL_DANCE		8	/* Spiral's power, speed or Maximum Speed: glow and glow_timer, maxspeed_flag */
#define PDS_INST_MORRIGAN_MIRROR	9	/* Morrigan's Mirror Image (the mod's): PL03_MIRROR's on */
#define PDS_INST_SHUMA_CHAOS		10	/* Shuma-Gorath's power-up after Chaos Dimension: power_step */

#define PDS_LOST_EXEMPT	0x40	/* in the slot's lost field only: the use was past its free ones and an exempt install kept its properties */

/* a move the combo on a fighter has used, for the training display */
typedef struct PDS_SLOT_INFO {
	Uint8 pl_type;	/* the attacker's character */
	Uint8 group;	/* pds_move_opts group, special sp_type, or hit row atck_no */
	Uint8 kind;		/* 1: hit row (atck_no), 2: special (sp_type), 3: explicit group */
	Uint8 cnt;		/* its uses in the combo */
	Uint8 pct;		/* the percent of damage its latest use dealt */
	Uint8 free_uses;	/* the uses that keep every property */
	Uint8 lost;		/* what its latest use lost: pds_strip's bits, or PDS_LOST_EXEMPT */
} PDS_SLOT_INFO;

typedef struct {
	Uint8 show;			/* 1 when victim has an active hitstun / untechable bar */
	Uint8 air_tech;		/* 1 when hitstun is for an air launch (becomes manual tech when full) */
	Uint8 ready;		/* 1 when untechable frames reached 0 and manual tech is live */
	Uint8 dir_ready;	/* 1 when PDS step 3 (T), S2, S3 or step 5 (E) allows directional air tech (1..9) */
	Uint16 remain;		/* remaining untechable / hitstun frames */
	Uint16 total;		/* total hitstun / untechable frames for the current reaction */
	Float fill;			/* 0.0f .. 1.0f fill fraction */
} PDS_BAR_INFO;

extern int pl_pds_slot_get( const PLAYER_WORK *dm_w, int slot, PDS_SLOT_INFO *out );
extern void pl_pds_lost_note( PLAYER_WORK *dm_w );
extern int pl_pds_install( const PLAYER_WORK *pl_w );
extern void pl_pds_reset_all( void );
extern void pl_pds_ctx_player( const PLAYER_WORK *pl_w );
extern void pl_pds_ctx_work( const PLAYER_WORK *work );
extern void pl_pds_ctx_clear( void );
extern void pl_pds_work_alloc( const PLAYER_WORK *work );
extern void pl_pds_combo_reset( PLAYER_WORK *dm_w, int keep_uses );
extern void pl_pds_move_start( PLAYER_WORK *at_w );
extern void pl_pds_on_hit( PLAYER_WORK *dm_w, PLAYER_WORK *at_w, const HIT_DATA *hd );
extern Float pl_pds_dmg( PLAYER_WORK *dm_w, Float dmg );
extern void pl_pds_react( PLAYER_WORK *dm_w );
extern int pl_pds_zuri_steps( PLAYER_WORK *dm_w );
extern void pl_pds_free_trace( const PLAYER_WORK *dm_w );
extern void pl_pds_tech_input_tick( PLAYER_WORK *pl_w );
extern int pl_pds_tech_fly_ck( PLAYER_WORK *pl_w );
extern void pl_pds_tech_zuri_tick( PLAYER_WORK *pl_w );
extern void pl_pds_tech_init_caught( PLAYER_WORK *pl_w );
extern int pl_pds_tech_atk_ok( PLAYER_WORK *pl_w );
extern int pl_pds_tech_auto_on( const PLAYER_WORK *pl_w );
extern int pl_pds_can_air_tech( const PLAYER_WORK *dm_w );
extern int pl_pds_bar_get( const PLAYER_WORK *dm_w, PDS_BAR_INFO *out );
extern int pl_pds_combo_techable( int side );

#endif
