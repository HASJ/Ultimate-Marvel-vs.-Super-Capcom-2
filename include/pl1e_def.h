/* Akuma's special moves. */
#ifndef PL1E_DEF_H
#define PL1E_DEF_H

/* pl_sp_type */
#define	pl1e_sp_hadou			0	/* Gou Hadouken */
#define	pl1e_sp_shouryuu		1	/* Gou Shouryuuken */
#define	pl1e_sp_tatsumaki		2	/* Tatsumaki Zankuukyaku */
#define	pl1e_sp_jtatsumaki		3	/* Tatsumaki Zankuukyaku in the air */
#define	pl1e_sp_zankuu			4	/* Zankuu Hadouken */
#define	pl1e_sp_tenma			5	/* Tenma Gou Zankuu (air hyper) */
#define	pl1e_sp_ashura			6	/* Ashura Senkuu forward */
#define	pl1e_sp_ashura_b		7	/* Ashura Senkuu back */
#define	pl1e_sp_shungoku		8	/* Shun Goku Satsu (hyper) */
#define	pl1e_sp_gou_shouryuu	11	/* Messatsu Gou Shouryuu (hyper) */
#define	pl1e_sp_gou_hadou		13	/* Messatsu Gou Hadou (hyper) */
#define	pl1e_sp_kuujin			14	/* Tenma Kuujinkyaku */
#define	pl1e_sp_chouhatsu		15	/* taunt */
#define	pl1e_sp_snapback		16	/* Snap Back */
#define	pl1e_sp_gou_rasen		17	/* Messatsu Gou Rasen (hyper) */

/* atck_no: the character's own records in the hit table, after the common ATCK_ ones */
#define	pl1e_at_fwd_hp_1		0x12	/* Forward + HP overhead chop (step in), first hit */
#define	pl1e_at_fwd_hp_2		0x13	/* Forward + HP overhead chop, second hit on the animation's mark */
#define	pl1e_at_fwd_hk			0x14	/* Forward + HK hop kick */
#define	pl1e_at_kuujin			0x15	/* Tenma Kuujinkyaku (air dive kick, sp_kuujin) */
#define	pl1e_at_jump_lk			0x16	/* Jump LK (his own animation for every jump) */
#define	pl1e_at_jump_mk			0x17	/* Jump MK without up held (up+MK uses the common 0x10) */
#define	pl1e_at_jump_hk			0x18	/* Jump HK without up held (up+HK uses the common 0x11) */
#define	pl1e_at_stand_mk_2		0x19	/* Standing MK, second hit on the animation's mark */
#define	pl1e_at_upper			0x1a	/* Launcher (pl1e_upper) */
#define	pl1e_at_throw_k			0x20	/* Ground kick throw, set on the opponent */
#define	pl1e_at_throw_p			0x21	/* Ground punch throw, set on the opponent */
#define	pl1e_at_shungoku		0x22	/* Shun Goku Satsu (Raging Demon): the opponent's record when the flurry of hits ends */
#define	pl1e_at_guruma			0x23	/* Jigoku Guruma command throw (HCB+HK, catch_com_throw) */
#define	pl1e_at_air_throw		0x24	/* Air throw: lands with the opponent, then throws */
#define	pl1e_at_gou_shouryuu	0x4f	/* Messatsu Gou Shouryuu hyper, first record (later hits come from cg_flag1) */
#define	pl1e_at_t_kick			0x52	/* The partner's jumping kick as he comes in (t_kick) */
#define	pl1e_at_gou_rasen		0x53	/* Messatsu Gou Rasen hyper, its repeated rising hits */
#define	pl1e_at_gou_rasen_last	0x54	/* Messatsu Gou Rasen, the last and strongest hit */
#define	pl1e_at_gou_hadou		0x55	/* Messatsu Gou Hadou hyper beam (Akuma and shl1e_01's beam) */
#define	pl1e_at_tenma			0x57	/* Tenma Gou Zankuu (air fireball hyper) */
#define	pl1e_at_snapback		0x59	/* Snapback (sp_snapback) */
#define	pl1e_at_fu_lp			0x5a	/* Gou Shouryuuken follow-up 22LP: the dive's fist, a hard knockdown */
#define	pl1e_at_fu_hp			0x5b	/* Gou Shouryuuken follow-up 22HP: the same, a ground bounce and then a hard knockdown (pl_bounce.c) */
#define	pl1e_at_gou_rasen_air_last	0x5c	/* the air Messatsu Gou Rasen, its last hit: a wall bounce, not a flight off the screen */
#define	pl1e_at_gou_rasen_air		0x5d	/* the air Messatsu Gou Rasen, its rising hits: stronger than the ground version's, as it lands fewer */

/* the follow-up's gauge cost, in points (a level is 144): a quarter and a third of a level */
#define	PL1E_FU_COST_LP			36
#define	PL1E_FU_COST_HP			48
#define	PL1E_FU_COST_RASEN		36	/* out of the ground Messatsu Gou Rasen's last hit, 22LP or 22HP: a quarter */
#define	PL1E_FU_COST_ZANKUU		144	/* out of a Zankuu Hadouken once its shot is out, 22LP or 22HP: a whole level */

/* an Ashura Senkuu cancelled from a Gou Hadouken or a Zankuu Hadouken (pl1e_sp_cancel_ck): half a level */
#define	PL1E_SHOT_TP_COST		72

/* the character's own work, in tlocal */
typedef struct PL1E_LOCAL_W {
	Uint8	hit_cnt;		/* Gou Shouryuuken: hits left that land */
	Uint8	guard_cnt;	/* Gou Shouryuuken: hits left that are guarded */
	Uint8	shot_flag;	/* the hadouken (shl1e_00 type 0) is out */
	Sint8	renda_cnt;	/* Messatsu Gou Hadou: presses left that hold the beam longer */
	Uint8	fu_kind;		/* Gou Shouryuuken follow-up: 0 not taken, 1 22LP, 2 22HP (the gauge is paid) */
	Uint8	fu_step;		/* the follow-up's 22P reader: 0 waits for the first down, 1 for its release, 2 for the second down, 3 for the punch */
	Sint8	fu_timer;		/* frames left for the reader's next step; frames the dive has lasted */
	Uint8	fu_hit;			/* the move had an unblocked hit on the opponent (the shouryuuken's, which opens 22P, or the dive's): the impact fire shows */
	Uint8	kj_done;		/* Tenma Kuujinkyaku j236LK: 0 no hit yet, 1 its air hit landed (a hard knockdown, no more hits), 2 nothing to do (a guard, a grounded opponent); kuujin_hard_down */
	Uint8	kj_tk_tm;		/* ticks left after j236LK's jump cancel in which an air Tatsumaki (tiger-kneed, 2149K) keeps the dive's fall (jtatsumaki_init) */
	Float	kj_tk_vy;		/* the dive's vertical speed at that cancel */
	Float	kj_tk_y;		/* his height at that cancel */
	Uint8	shot_live;		/* the Gou Hadouken's or the Zankuu Hadouken's shot of the move now out has started (shl1e_00): the move's cancels open */
	Uint8	cancel_to;		/* the move whose command is being read (pl1e_sp_*), while its reader runs: pl1e_sp_cancel_ck lets only it cancel a shot */
	Uint8	zk_cnt;			/* Zankuu Hadouken: 1 the first of a pair, 2 the second (cancelled from the first; its shot flies at another angle) */
	Uint8	rs_air;			/* Messatsu Gou Rasen: started in the air (he keeps his momentum) */
	Uint8	rs_glue;		/* the air Gou Rasen: 0 no hit yet, 1 the opponent is held to him for every hit, 2 no longer */
	Float	rs_dx;			/* the hold: the opponent's place to Akuma when the first hit landed */
	Float	rs_dy;
	Uint8	sg_air;			/* Shun Goku Satsu: started in the air (a straight line across, no fall) */
	Sint16	fu_van;			/* the follow-up taken out of another move: the first of the three vertical-line sprites of the pose he was in (fu_take_over), 0 the shouryuuken's own (541 to 543) */
	Uint8	zk_air;			/* Zankuu Hadouken: those played out to their end since he left the ground (a pair counts once; reset on the ground by pl1e_com_ck); from the third on he falls faster (zankuu_fall) */
	Float	fu_dx;			/* the follow-up's dive and fall: his place to the opponent, his position less theirs (not kept in acc: a move that takes over from the follow-up adds acc to its speed) */
	Float	fu_dy;
} PL1E_LOCAL_W;

#define	PL1E_LW( pl )	( ( PL1E_LOCAL_W * )( pl )->tlocal )

/* s_pl1e.c: while a special of his is out, whether the command being read may cancel it (pl_com.c's sp_ok_common_ck):
   0 no, 1 yes, 2 yes and the animation's no-attack flag does not stop it */
extern Uint8 pl1e_sp_cancel_ck( struct PLAYER_WORK *pl_w );

#endif
