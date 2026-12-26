/* Shuma-Gorath's special moves. */
#ifndef PL2D_DEF_H
#define PL2D_DEF_H

/* pl_sp_type */
#define	pl2d_sp_stare	0	/* Mystic Stare */
#define	pl2d_sp_smash	1	/* Mystic Smash */
#define	pl2d_sp_devital	2	/* Devitalization */
#define	pl2d_sp_chaos	3	/* Chaos Dimension (hyper) */
#define	pl2d_sp_hsmash	5	/* Hyper Mystic Smash (hyper) */
#define	pl2d_sp_chouhatsu	6	/* Taunt */
#define	pl2d_sp_snapback	7	/* Snapback */

#define pl2d_sp_ray     8   /* Mystic Ray */
#define pl2d_sp_hray    9   /* Hyper Mystic Ray (hyper) */
#define pl2d_sp_sniper  10  /* Mystic Sniper */
#define pl2d_sp_hsniper 11  /* Hyper Mystic Sniper (hyper) */
#define PL2D_RAY_EF     0x2d03
/* PL2D_RAY_W.kind */
#define PL2D_RAY_NML    0   /* Mystic Ray */
#define PL2D_RAY_HYPER  1   /* Hyper Mystic Ray */
#define PL2D_RAY_SNIPER 2   /* Mystic Sniper and its hyper: one straight shot (sniper_ray_move) */
/* a Sniper's beam work, its routine_2 */
#define PL2D_SNIPER_GATHER 0    /* the thin rays that narrow onto the aim: no hit; timer1 is the angle to the outermost */
#define PL2D_SNIPER_SHOT   1    /* the shot; timer0 counts its frames */
#define PL2D_SNIPER_EMBER  2    /* over: only the mark on the floor cools */
#define PL2D_SNIPER_RADIUS 22.0f
#define PL2D_HSNIPER_RADIUS 40.0f
#define PL2D_SPRITES    728 /* his sprites with the Ray's and the Snipers' poses: a disc made before them has fewer */
#define PL2D_SNIPER_COST   36   /* gauge points to cancel Mystic Smash or Mystic Stare into it */
#define PL2D_RAY_RADIUS 12.0f
#define PL2D_HRAY_RADIUS 19.2f
#define PL2D_HRAY_CLOSE 120.0f	/* up to here from the eye, its first frame can't be guarded with a direction held only since the flash (pl2d_hray_guard_ck) */
extern void pl2d_eyes_ray_hit( PLAYER_WORK *em_w, PLAYER_WORK *ray ) ;	/* src/shl2d_00.c */
#define PL2D_IS_RAY( w ) ( ( w )->chain_no == CHAIN_SHL && ( w )->ef_no == PL2D_RAY_EF )

/* Ground contacts in stage coordinates (quarter-units), newest first, in the shot's obj_mtx. */
#define PL2D_TRAIL_TICKS 18
typedef struct PL2D_RAY_W {
	Float floor_y ;
	Float hit_x, hit_y ;	/* original shot origin, independent of the eye animation */
	Float radius ;
	Sint16 x[PL2D_TRAIL_TICKS] ;
	Uint16 tick ;
	Uint8 count, age, kind ;
	Uint8 hits[3], damage[3] ;	/* Hyper Mystic Ray, per opponent across both sweeps */
	Uint8 hold ;			/* the Snipers: frames the shot lasts */
} PL2D_RAY_W ;
#define PL2D_RAY( w ) ( ( PL2D_RAY_W * )&( w )->obj_mtx )
#ifdef HOST_PORT
_Static_assert( sizeof( PL2D_RAY_W ) <= sizeof( MATRIX ), "PL2D_RAY_W exceeds obj_mtx" ) ;
#endif

void pl2d_ray_hit( PLAYER_WORK *ray, PLAYER_WORK *dm, Uint16 no, Float *len ) ;
int pl2d_hray_guard_ck( PLAYER_WORK *dm_w, PLAYER_WORK *at_w ) ;	/* src/s_pl2d.c */

/* atck_no: the character's own records in the hit table, after the common ATCK_ ones */
#define	pl2d_at_crouch_mp_2		0x19	/* Second hit of the crouching medium punch */
#define	pl2d_at_throw_p			0x20	/* Ground punch throw (catch_no 0) */
#define	pl2d_at_air_throw		0x22	/* Air punch throw (catch_no 1) */
#define	pl2d_at_devital_throw	0x23	/* Devitalization: the opponent thrown (devital_throw) */
#define	pl2d_at_chaos_drop		0x24	/* Chaos Dimension grab: the opponent dropped back (chaos_catch_drop) */
#define	pl2d_at_dive			0x12	/* j.2HK, the dive (jump_kick) */
#define	pl2d_at_stare			0x30	/* Mystic Stare (him and the eyes, shl2d_00) */
#define	pl2d_at_stare_2			0x31	/* Mystic Stare eye stuck to the opponent, its later hit */
#define	pl2d_at_devital			0x38	/* Devitalization: his own hit as he comes down with the opponent */
#define	pl2d_at_chaos			0x39	/* Chaos Dimension start (hyper flash, chaos_move) */
#define	pl2d_at_chaos_jump		0x3c	/* Powered-up jump attack after Chaos Dimension (0x3a/0x3b are the standing and crouching ones) */
#define	pl2d_at_t_kick			0x3d	/* The partner's jump-in attack (t_kick) */
#define	pl2d_at_hsmash			0x3e	/* Hyper Mystic Smash */
#define	pl2d_at_upper			0x44	/* The launcher (pl2d_upper) */
#define	pl2d_at_snapback		0x45	/* Snapback */

#define pl2d_at_ray 0x46  /* Mystic Ray */
#define pl2d_at_hray 0x47 /* Hyper Mystic Ray */
/* Mystic Sniper, by the angle it was aimed at (sniper_lock) */
#define pl2d_at_sniper_wall 0x48	/* near level: a wall bounce */
#define pl2d_at_sniper_ground 0x49	/* downwards: a ground bounce */
#define pl2d_at_sniper_down 0x4a	/* upwards: a soft knockdown */
#define pl2d_at_hsniper_wall 0x4b	/* Hyper Mystic Sniper, the same three */
#define pl2d_at_hsniper_ground 0x4c
#define pl2d_at_hsniper_down 0x4d

/* the character's own work, in tlocal */
typedef struct PL2D_LOCAL_W {
	Uint8	noki_flag;		/* set by the back dash's effect: the slide is over */
	Sint8	win_no;			/* the win pose */
	Sint8	orb_fire_flag;	/* a bit for each orb of shl2d_00 that has flown off: 63 for all six */
	Sint8	orb_flag;		/* 1: all six orbs are out; -1: they are to end */
	Uint8	orb_cnt;		/* orbs still to fly off */
	Sint8	smash_type;		/* the flying attack: which table, then homing in */
	Uint8	unk_06;
	Sint8	rise_flag;		/* the grab's rise: above 0 when it peaks, below 0 to land */
	Sint8	release_flag;	/* -1: Chaos Dimension's grab has let go */
	Sint8	power_step;		/* a power-up is on: the colour's step, 1 or -1 */
	Sint16	power_timer;	/* frames of the power-up left */
	Uint8	unk_0c;
	Sint8	col_timer;		/* the grab's colour: frames before the step turns */
	Sint8	col_cnt;		/* the power-up's frames to the next colour; the grab's colour */
	Sint8	col_no;			/* the power-up's colour; the grab's colour step */
	Uint8	dive_flag;		/* the heavy kick dives */
	/* Mystic Smash's drag (smash_drag_hold, src/s_pl2d.c) */
	Uint8	drag_no;		/* the opponent held to him, its work_no + 1; 0 none */
	Uint8	drag_hits;		/* hits of the drag so far */
	Uint8	drag_tm;		/* frames to its next hit */
	Uint8	drag_wait;		/* frames between two hits */
	Uint8	chase_tm;		/* cancelled from an air normal that hit: frames left to fly at the opponent */
	Uint8	sniper_cnt;		/* Snipers of this super jump, both kinds (SNIPER_SJUMP_MAX) */
	Uint8	arc_flag;		/* he was in the Smash's flight on the last frame: drag_spd and drag_acc hold its arc (smash_trade_ck) */
	VEC2	drag_ofs;		/* the opponent's place from his */
	VEC2	drag_spd;		/* the arc: the speed and pull he has now, for the opponent let go on it */
	VEC2	drag_acc;
	/* Mystic Sniper */
	Uint8	cancel_to;		/* the move whose command is being read (pl2d_sp_sniper or pl2d_sp_hsniper), while its reader runs: pl2d_sp_cancel_ck lets only it cancel a special move */
	Sint8	sniper_pose;	/* the aiming pose, 0 (45 degrees down) to 36 (straight up); in the air from -12 (straight down) */
	Sint8	sniper_tilt;	/* in the air he is turned (rot) to the aim, in poses: down is positive (sniper_tilt_set) */
	Uint8	sniper_tint;	/* how far the white of his eye is on its way to the iris's colour, 0 to SNIPER_TINT */
	Sint16	sniper_ang;		/* the aim: 0 straight ahead, 0x4000 straight up */
	Uint16	sniper_col[2];	/* the two colours the tint wrote last: the restore leaves the line alone when another effect has written it since */
} PL2D_LOCAL_W;

int pl2d_flash_move( PLAYER_WORK *pl ) ;
int pl2d_ready_ck( PLAYER_WORK *pl_w ) ;
void pl2d_wait_hold( PLAYER_WORK *pl_w ) ;
int pl2d_finisher_ck( PLAYER_WORK *pl_w, int sp ) ;
Uint8 pl2d_sp_cancel_ck( PLAYER_WORK *pl_w ) ;
void pl2d_smash_drag( PLAYER_WORK *pl_w, PLAYER_WORK *at_w ) ;
void pl2d_dive_pop( PLAYER_WORK *dm_w, PLAYER_WORK *pl_w ) ;

#define PL2D_LW( pl )	( ( PL2D_LOCAL_W * )&( pl )->tlocal[0] )

#endif
