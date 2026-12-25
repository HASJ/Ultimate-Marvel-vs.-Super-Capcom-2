/* Captain Commando's special moves. */
#ifndef PL38_DEF_H
#define PL38_DEF_H

/* pl_sp_type */
#define	pl38_sp_sword	0	/* Captain Sword (hyper) */
#define	pl38_sp_fire	1	/* Captain Fire */
#define	pl38_sp_corridor	2	/* Captain Corridor */
#define	pl38_sp_jfire	4	/* Captain Fire in the air */
#define	pl38_sp_storm	6	/* Captain Storm (hyper) */
#define	pl38_sp_chouhatsu	7	/* Taunt */
#define	pl38_sp_strike	8	/* Commando Strike */
#define	pl38_sp_jdfire	9	/* Captain Fire in the air, aimed down (air 214P) */
#define	pl38_sp_jkick	10	/* Captain Kick in the air (air 214K) */
#define	pl38_sp_kick	12	/* Captain Kick */
#define	pl38_sp_snapback	13	/* Snapback */
#define	pl38_sp_hoover	14	/* Hoover Missile (assist) */

/* atck_no: the character's own records in the hit table, after the common ATCK_ ones */
#define	pl38_at_jfwd_hp			0x12	/* Air heavy punch with forward (j.6HP) */
#define	pl38_at_jup_hp			0x13	/* Air heavy punch with up or up-forward (j.8HP / j.9HP) */
#define	pl38_at_stand_hk		0x19	/* Standing HK has its own record instead of 5 */
#define	pl38_at_throw_p			0x20	/* Ground punch throw's grab (catch_no 0, 4, 5) */
#define	pl38_at_air_throw		0x21	/* Air throw (jump_p_catch) */
#define	pl38_at_throw_k			0x23	/* Kick throw's mashed hold and last throw (catch_no 2) */
#define	pl38_at_throw_prop		0x26	/* The helper's hits in the punch throw of catch_no 4 (shl38_00 type 16) */
#define	pl38_at_fire_l			0x30	/* Captain Fire on the ground, light */
#define	pl38_at_corridor_l		0x31	/* Captain Corridor, light */
#define	pl38_at_t_kick			0x32	/* Partner jump-in attack */
#define	pl38_at_jfire_l			0x33	/* Captain Fire in the air, light */
#define	pl38_at_sword			0x34	/* Captain Sword: Commando and shl38_02 */
#define	pl38_at_sword_last		0x3c	/* Captain Sword's last hit, at the bottom of the swing (shl38_02, its animations' cg_flag1 60) */
#define	pl38_at_storm			0x3d	/* Captain Storm's rush, up to five hits */
#define	pl38_at_storm_helper_1	0x3e	/* Captain Storm: helper type 1 flying across the opponent (shl38_01 type 1) */
#define	pl38_at_storm_helper	0x3f	/* Captain Storm: helper types 0 and 2 flying across the opponent */
#define	pl38_at_storm_meet		0x40	/* Captain Storm when partner_get finds a partner of the same character (storm_meet) */
#define	pl38_at_strike_l		0x42	/* Commando Strike, strike_level 0: Commando and the helper (shl38_00 type 5) */
#define	pl38_at_strike_h		0x43	/* Commando Strike, strike_level 1: Commando and the helper (shl38_00 type 6) */
#define	pl38_at_strike_x		0x44	/* Commando Strike, strike_level 2 (the HP+LK command): Commando, the helper and its shot (shl38_00 types 7 and 9) */
#define	pl38_at_throw_p_toss2	0x45	/* Ground throw catch_no 5: tossing the opponent (catch5_toss) */
#define	pl38_at_throw_p_toss	0x46	/* Ground throw catch_no 0: throwing the opponent down (catch0_toss) */
#define	pl38_at_fire_h			0x4a	/* Captain Fire on the ground, heavy */
#define	pl38_at_jfire_h			0x4c	/* Captain Fire in the air, heavy */
#define	pl38_at_corridor_h		0x4e	/* Captain Corridor, heavy */
#define	pl38_at_kick_h			0x53	/* Captain Kick with HK, its first hit: the knee, on the ground and in the air */
#define	pl38_at_kick_h_last		0x56	/* Captain Kick on the ground with HK, its second hit: the kick (pl38_kick_over_ck) */
#define	pl38_at_snapback		0x57	/* Snapback */
#define	pl38_at_upper			0x58	/* Launcher (pl38_upper) */
#define	pl38_at_shuriken_hit	0x59	/* 22LP Sho: flying shuriken hit that starts the hold (shl38_00 type 24) */
#define	pl38_at_shuriken_exp	0x5a	/* 22LP Sho: shuriken explosion after the hold, soft knockdown (shl38_00 type 24) */
#define	pl38_at_genity_up		0x5b	/* 22HP Genity: air-only arc from the rear corner (shl38_00 type 26) */
#define	pl38_at_hoover_flame	0x5c	/* 22LP+HP Hoover: anti-air flamethrower (shl38_00 types 27 and 28) */
#define	pl38_at_jkick_h_last	0x5d	/* Captain Kick in the air with HK, its last hit: a wall bounce (src/pl_bounce.c) */

/* Captain Fire in the air aimed down (air 214P): how far his body and the flame are turned (rot[2], a 16-bit angle),
   25 degrees with LP and 35 with HP, about a point on his upper body: right over his position, this many dots up
   (rot_ofs_y is up when negative). Turned about the feet the flame came out 50 (LP) and 58.5 (HP) dots ahead of him at
   its nearest edge, 22 for the straight one; about this point it is 23 and 21.8 (shl38_00_fire_init, shl38_00.c) */
#define	PL38_JDFIRE_L_ANG	4551
#define	PL38_JDFIRE_H_ANG	6371
#define	PL38_JDFIRE_PIVOT_Y	64

/* the character's own work, in tlocal */
typedef struct PL38_LOCAL_W {
	Sint8	wait_timer;		/* a count down */
	Sint8	flash_wait;		/* what wait_timer starts again from when flashing */
	Sint8	unk_02;			/* bit 0: flashing; a count down in Captain Storm */
	Sint8	hit_cnt;		/* Captain Storm's hits */
	Sint8	rush_result;	/* Captain Storm for shl38_01: 1 hit, -1 missed; then counts its works done */
	Sint8	rush_hit_flag;	/* Captain Storm has hit */
	Sint8	catch_sel;		/* the throw chosen at random */
	Uint8	shot_timer;		/* kept at 2 while his helpers are out: no Captain Sword, Captain Storm or helper throw, and no Commando Strike while a hyper's helpers are */
	Sint16	strike_level;		/* Commando Strike's strength */
	Uint16	catch_lever;	/* the stick when a throw was tried */
	Sint8	strike_wait;	/* frames until a Commando Strike's helper comes in; 0 for none (strike_call, pl38_main) */
	Sint8	strike_voice;	/* frames until Commando calls the helper's name; 0 for none */
	Sint8	strike_flash;	/* frames he flashes after a call */
	Sint8	strike_air;		/* the call was made in the air: the helper's air version (its shl38_00 sub_type 1), 2 when it cut into a special move (Sho comes in close, shl38_00 strike_l_init) */
	Sint8	strike_pose;	/* the call was made on the ground outside a special move: he strikes the pose once he stands still */
	Uint8	strike_out;		/* kept at 3 while a Commando Strike's helper is out (pl38_main counts it down, twice in a frame his act changes): another call may be made (s_pl38.c strike_mode) and the chain goes on (strike_used) */
	Uint8	strike_used;	/* the helpers called in the chain, a bit for each strike_level: each once until every one has gone (strike_start) */
	Uint8	strike_fast;	/* the Hoover call was made with HK: his fast missile (LK the slow one) */
	Uint8	strike_alt;		/* 1 when the call came from 22P (throw helpers), 0 from 236K/896K/22K */
	Uint16	fire_turn;		/* the turn Captain Fire aimed down (air 214P) gave his body (rot[2], about rot_ofs_y); pl38_main takes it back when the move is over or he is hit */
	Uint8	jkick_used;		/* no Captain Kick in the air until he is on the ground again: one a jump, and none after the ground one (214K into air 214K) */
	Uint8	air_no_atk;		/* after Captain Kick with LK he is free in the air but may not attack until he lands */
	Uint8	flash_lit;		/* 1 while flash_ck has lit him (Captain Corridor, Captain Storm): pl38_main puts his colours back if he leaves the move lit, as a jump cancel does */
	Uint8	kick_touch;		/* the opponents, a bit for each work_no, that Captain Kick's knee with HK has touched (pl38_hit_touch): its kick meets them as it always did (pl38_kick_over_ck); PL38_KICK_ALL from the gamma counter */
	Uint8	hoover_out;		/* the gamma assist: set by Hoover (shl38_00 type SHL38_HOOVER_ASSIST) once his missile is out, or he was struck before it: Commando may leave (sp_hoover) */
} PL38_LOCAL_W;

#define	PL38_KICK_ALL	0x3f	/* kick_touch: everyone counts as touched, so the kick passes over no one */

/* shl38_00's type of the Hoover who comes for the gamma assist: as type 7 (22HK), but no part of Commando's chain of calls, and he can be struck to the end of his missile's flight, which ends it */
#define	SHL38_HOOVER_ASSIST	30

#define	PL38_LW( pl )	( ( PL38_LOCAL_W * )( pl )->tlocal )

/* src/s_pl38.c, asked by the hit check (src/hit.c) */
extern int pl38_kick_over_ck( const PLAYER_WORK *at_w, const PLAYER_WORK *dm_w );
extern void pl38_hit_touch( PLAYER_WORK *at_w, const PLAYER_WORK *dm_w );

#endif
