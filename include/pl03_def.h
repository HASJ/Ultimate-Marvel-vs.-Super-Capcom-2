/* Morrigan's special moves. */
#ifndef PL03_DEF_H
#define PL03_DEF_H

/* pl_sp_type */
#define	pl03_sp_soul			1	/* Soul Fist */
#define	pl03_sp_blade			2	/* Shadow Blade */
#define	pl03_sp_vector			3	/* Vector Drain */
#define	pl03_sp_dsoul			4	/* Diagonal Soul Fist (up at 30 or 60 degrees) */
#define	pl03_sp_jhsoul			5	/* Horizontal Aerial Soul Fist (the air Soul Fist thrown level with her body turned to match) */
#define	pl03_sp_illusion		6	/* Darkness Illusion (hyper) */
#define	pl03_sp_shower			7	/* Finishing Shower (hyper) */
#define	pl03_sp_chouhatsu		8	/* The taunt */
#define	pl03_sp_silhouette		9	/* Silhouette Blade (hyper) */
#define	pl03_sp_drain			10	/* Soul Drain (236K on the ground): a Soul Fist, slower to start, whose shot steals gauge when it hits */
#define	pl03_sp_jdrain			11	/* Aerial Soul Drain (j236K): the Horizontal Aerial Soul Fist (LK) or the air Soul Fist (HK), slower to start, that steals gauge when it hits */
#define	pl03_sp_mirror			12	/* Mirror Image (hyper): the install's start, 22PP (src/pls03_mirror.c) */
#define	pl03_sp_snapback		14	/* The snapback */
#define	pl03_sp_shell			15	/* Shell Kick (in the air) */

/* atck_no: the character's own records in the hit table, after the common ATCK_ ones */
#define	pl03_at_jdown_hk		0x12	/* Jump HK with the stick down (stops the jump) */
#define	pl03_at_fwd_hk			0x13	/* Stand HK with the stick forward (6HK): the hop's first hit; stand_hk_jump sets the next three from the animation's cg_type */
#define	pl03_at_fwd_hk_2		0x14	/* 6HK, second hit */
#define	pl03_at_fwd_hk_3		0x15	/* 6HK, third hit */
#define	pl03_at_fwd_hk_last		0x16	/* 6HK, last hit: the shallow ground bounce, and the cancel (pl03_com_ck in s_pl03.c) */
#define	pl03_at_shell			0x17	/* Shell Kick in the air (sp_shell) */
#define	pl03_at_crouch_lp_2		0x1b	/* Crouch LP, second hit */
#define	pl03_at_dback_hp		0x1c	/* Crouch HP with the stick back */
#define	pl03_at_throw_p			0x20	/* Punch throw */
#define	pl03_at_vector			0x21	/* Vector Drain's throw (vector_catch_leave) */
#define	pl03_at_air_throw_p		0x22	/* Punch air throw */
#define	pl03_at_throw_k			0x23	/* Kick throw's grip (pls03_01) */
#define	pl03_at_blade_h			0x31	/* Shadow Blade, heavy (48+level); also its variable counter */
#define	pl03_at_upper		0x36	/* The launcher (pl03_upper) */
#define	pl03_at_soul			0x37	/* Soul Fist on the ground (Morrigan and shl03_00) */
#define	pl03_at_jsoul			0x38	/* Soul Fist in the air (Morrigan and shl03_00) */
#define	pl03_at_t_kick			0x39	/* Tag-in jumping kick (t_kick_init) */
#define	pl03_at_snapback		0x3a	/* Snapback (sp_snapback) */
#define	pl03_at_illusion		0x3b	/* Darkness Illusion's dash, ground and air */
#define	pl03_at_illusion_air	0x3f	/* Darkness Illusion's hits in the air (cg_type 63) */
#define	pl03_at_jillusion_end	0x44	/* Darkness Illusion in the air: the last hit */
#define	pl03_at_shower			0x45	/* Finishing Shower (sp_shower, on Morrigan) and its shots' heads and tails */
#define	pl03_at_shower_hit		0x46	/* A Finishing Shower head's hit on its animation's mark */
#define	pl03_at_shower_next		0x47	/* Finishing Shower shots put out by an effect (pls03_00): head, tail and burst */
#define	pl03_at_silhouette		0x48	/* Silhouette Blade (hyper, sp_silhouette) */
#define	pl03_at_dsoul_h			0x4d	/* Diagonal Soul Fist on the ground at 60 degrees (HP; shl03_00 type 2, level 1): the straight shot's row copied, so that a soft knockdown (pl_bounce.c) can single it out */

/* Horizontal Aerial Soul Fist: the whole body is drawn turned by this angle (a 16-bit angle, 0x1555 is 30 degrees;
   the art faces left, so the turn is negative) about a point this many dots above her feet (rot_ofs_y is up when
   negative). 30 degrees lifts the forearm and glove of the firing pose (sprite 0x24a, Char_Special 2 and 3) level. */
#define	PL03_JHSOUL_TURN		0x1555
#define	PL03_JHSOUL_PIVOT_Y		40

/* The aimed Soul Fists from the ground (Diagonal Soul Fist, Soul Drain HK): the body sprites of Char_Special 18 (LP, 30
   degrees), 19 (HP, 60 degrees) and 21 (Soul Drain HK, 45 degrees), rows with the code 2 and up, were turned about her
   hip, this many dots behind her feet and up. The shot (shl03_00_dsoul_init) starts on the turned point and flies along
   the angle; the wings' flash (pls03_02_soul_move) is turned about the same hip. The index is 0 for 30, 1 for 60 and
   2 for 45 degrees. rot is the 16-bit angle the draw turns a work by (the art faces left, so a negative angle raises
   it; the draw mirrors it with the facing, so it is the same for both facings). */
#define	PL03_AIM_PIVOT_BACK		44
#define	PL03_AIM_PIVOT_Y		41

typedef struct PL03_AIM {
	Float	cos;
	Float	sin;
	Sint32	rot;
} PL03_AIM;

static inline const PL03_AIM *pl03_aim( int ang )
{
	static const PL03_AIM tbl[3] = {
		{ 0.8660254f, 0.5f, -0x1555 },
		{ 0.5f, 0.8660254f, -0x2aab },
		{ 0.70710678f, 0.70710678f, -0x2000 },
	} ;
	return &tbl[ang] ;
}

/* Soul Drain and Aerial Soul Drain: their shot, when it hits a player who is not guarding, takes this many gauge points
   (a quarter of a level; a level is 144 points, five levels the most) from the opponent's side and gives them to hers. */
#define	PL03_DRAIN_POINTS		36

/* The palette line, of her eight, that the Soul Drain's shots are drawn in: her data leaves it one flat colour and no
   sprite of hers uses it. pl03_drain_col (shl03_00.c) fills it with the colour of her hair. */
#define	PL03_DRAIN_LINE			5
extern void pl03_drain_col( PLAYER_WORK *pl_w );

/* Shadow Blade (LP, on the ground) cancelled into a dash. blade_tick counts the frames of the move that have run (the
   animation's frames: it stands still in hit stop, as the move does); the blade starts at 1, the first hitbox is out in
   frame 4 and the rise starts in frame 6. A dash input read while the count is PL03_BLADE_DASH_FIRST (frame 3, the last
   frame of startup) leaves her in the air, no dash and no hit; at FIRST + 1 (frame 4, the first active frame, and every tick
   of its hit stop) it is a ground dash; at FIRST + 2 (the frame after) an air dash. Each costs this many gauge points
   (a quarter of a level, as Ken's dash cancel out of a special) and is refused when the gauge is short. */
#define	PL03_BLADE_DASH_FIRST	3
#define	PL03_BLADE_DASH_COST	36

/* An air dash cancels into the next one (pl_air_dash_ck) once she is flying: routine_2 of pl03_air_dash is 0 while the dash starts up,
   1 while the pose changes and 2 from the first tick she moves. A press before that would only spend a dash on a hover that has not
   moved, so it does nothing. */
#define	PL03_AIR_DASH_MOVE		2

/* In a combo (her combo count above 0) she may cancel her shot moves into a dash this many times (shot_dash_ck, both stances and every dash
   together); a further cancel is refused and the move plays on. Out of a combo there is no limit. The Shadow Blade's dash cancel is not counted. */
#define	PL03_SHOT_DASH_COMBO_MAX	3

/* the character's own work, in tlocal */
typedef struct PL03_LOCAL_W {
	PLAYER_WORK	*em_w;		/* the opponent caught */
	PLAYER_WORK	*double_w;	/* the double of her throw (shl03_03) */
	Uint8	unk_08[0x0a - 0x08];
	Uint16	dash_sw;		/* the stick when an air dash starts */
	Sint8	bat_mode;		/* the mode the bats (pls03_02) follow */
	Uint8	double_flag;	/* set by the double (shl03_03) when it has appeared, and when it is gone */
	Sint8	drop_flag;		/* tells the double to drop */
	Sint8	kick_cnt;		/* extra kicks */
	Sint8	release_flag;	/* set when the hyper throw's last hit lets the opponent go */
	Uint8	turn_flag;		/* her body is turned for the Horizontal Aerial Soul Fist (rot[2], rot_ofs_y): pl03_main puts it right if the move ends any other way */
	Sint8	col_timer;		/* a colour change counting down */
	Sint8	gacha_flag;		/* the stick is shaken this frame; the flashes (pls03_00) turn faster */
	Uint8	renda_cnt;		/* presses left to make a hyper combo last longer */
	Uint8	shot_cnt;		/* shots still out */
	Sint8	spark_no;		/* which pair of hit sparks */
	Uint8	dash_up;		/* the air dash that is starting goes the way dash_lever says, whatever the stick says by then: a Soul Fist or Soul Drain cancelled into a dash (shot_dash_ck) */
	Uint8	blade_tick;		/* the ground Shadow Blade's frames that have run (PL03_BLADE_DASH_FIRST), saturating at 255 */
	Uint8	dash_flag;		/* in an air dash */
	Uint8	shot_flag;		/* a Soul Fist (shl03_00) is out */
	Sint8	leave_flag;		/* set when the throw's grip (pls03_01) lets go */
	Uint8	dash_ef_flag;	/* the dash effect is on */
	Uint8	shot_out;		/* the shot of the Soul Fist or Soul Drain she is doing (any of the six) is out: its dash cancel window is open (shot_dash_ck) */
	Uint8	shot_gen;		/* which shot owns shot_flag: every shot keeps this number in its sub_type when it is made, and a shot's end frees shot_flag only if the numbers match; a dash cancel adds one, so the shots it leaves flying cannot free the next one's flag */
	Uint16	dash_lever;		/* the stick a dash cancel was made with: the air dash that is starting goes that way (dash_up is set) */
	Uint8	shot_dash_cnt;	/* the dash cancels out of a shot move she has made in this combo (shot_dash_ck, PL03_SHOT_DASH_COMBO_MAX); pl03_main sets it to 0 once her combo count is 0, and pl03_tlocal_init clears it with the rest on a tag-in */
	Uint8	pierce_free;	/* her Shell Pierce (j.2HK) has touched the opponent in this jump, hit or guarded: her air attacks are not counted until she lands, is hit or is caught (pl03_main) */
} PL03_LOCAL_W;

#endif
