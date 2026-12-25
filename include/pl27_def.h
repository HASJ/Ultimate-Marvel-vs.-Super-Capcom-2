/* Ken's special moves. */
#ifndef PL27_DEF_H
#define PL27_DEF_H

/* pl_sp_type */
#define	pl27_sp_hadou	0	/* Hadouken */
#define	pl27_sp_shouryuu	1	/* Shouryuuken */
#define	pl27_sp_tatsumaki	2	/* Tatsumaki Senpuukyaku */
#define	pl27_sp_jtatsumaki	3	/* Tatsumaki Senpuukyaku in the air */
#define	pl27_sp_jhadou	4	/* Hadouken in the air */
#define	pl27_sp_zenpou	5	/* Zenpou Tenshin (roll) */
#define	pl27_sp_reppa	6	/* Shouryuu Reppa (hyper) */
#define	pl27_sp_shinryuu	7	/* Shinryuuken (hyper) */
#define	pl27_sp_chouhatsu	9	/* Taunt */
#define	pl27_sp_jshouryuu	11	/* Shouryuuken in the air */
#define	pl27_sp_shippu	14	/* Shippuu Jinraikyaku (hyper) */
#define	pl27_sp_snapback	16	/* Snapback */

/* atck_no: the character's own records in the hit table, after the common ATCK_ ones */
#define	pl27_at_fwd_hk_1		0x12	/* Forward + HK command normal, first hit */
#define	pl27_at_fwd_hk_2		0x13	/* Forward + HK command normal, second hit */
#define	pl27_at_jump_lk2		0x14	/* His own jumping LK, used every time */
#define	pl27_at_jump_mk2		0x15	/* His own jumping MK (holding up gives the common 0x10) */
#define	pl27_at_jump_hk2		0x16	/* His own jumping HK (holding up gives the common 0x11) */
#define	pl27_at_upper			0x17	/* Launcher (pl27_upper, crouching, Char_Extra 8) */
#define	pl27_at_stand_lk_2		0x19	/* Second hit of the standing LK and MK */
#define	pl27_at_throw			0x20	/* Throw: the P ground throw and the K air throw both use it */
#define	pl27_at_throw_k_hit		0x21	/* K throw: each hit of the rolls */
#define	pl27_at_throw_k			0x22	/* K throw: letting go after the rolls */
#define	pl27_at_shouryuu_2		56		/* Shouryuuken HP (0x38): on the ground the second hit (55 the first), in the air the first */
#define	pl27_at_shouryuu_3		57		/* Shouryuuken HP (0x39): on the ground the third hit, in the air the second and the third */
#define	pl27_at_reppa			0x49	/* Shouryuu Reppa hyper */
#define	pl27_at_shinryuu		0x4c	/* Shinryuuken hyper, start (later hits come from the animation's cg_flag1) */
#define	pl27_at_shinryuu_rise	0x4d	/* Shinryuuken's later hits, on the way up */
#define	pl27_at_shinryuu_top	0x4e	/* Shinryuuken hit high in the air, the finish */
#define	pl27_at_jshouryuu		0x50	/* Shouryuuken in the air */
#define	pl27_at_t_kick			0x51	/* Partner's wall-leap kick (t_kick) */
#define	pl27_at_tatsumaki_last	0x57	/* Tatsumaki's last turn, only after the spin has hit */
#define	pl27_at_shippu			0x58	/* Shippuu Jinraikyaku hyper */
#define	pl27_at_snapback		0x5b	/* Snapback */

/* the character's own work, in tlocal */
typedef struct PL27_LOCAL_W {
	Uint8	hit_cnt;	/* Shouryuuken: hits left that land */
	Uint8	guard_cnt;	/* Shouryuuken: hits left that are guarded */
	Uint8	shot_flag;	/* the hadouken (shl27_00 type 0) is out */
	Sint8	unk_3;
	Uint8	sp_contact;	/* the special or hyper under way has touched: SP_CONTACT_ bits */
	Uint8	sp_contact_no;	/* which one: pl_sp_type, 0x80 for N_SUPER, 0xff none */
	Uint8	dash_combo_cnt;	/* dash cancels out of specials and hypers in the combo under way (pl27_dash.h) */
	Uint8	dash_guard_cnt;	/* and in the guard string under way */
	Uint8	sp_hit_end;	/* Shouryuuken HP: its second hit has been set up (56 on the ground, 57 in the air): ends the dash cancel window */
	Uint8	dash_free_cnt;	/* dash cancels counted under neither (a Hadouken cancelled before its shot touched) that wait to see what the shot starts: pl27_dash_free_ck moves them to the combo or guard string, or drops them */
	Uint8	air_shot_cnt;	/* air Hadoukens (shl27_00 type 1) that can still touch: shot_flag only knows the ground one */
	Uint8	hadou_row_cnt;	/* Hadoukens dash-cancelled on whiff in a row (pl27_dash.h): the row ends when he recovers from one without cancelling it */
	Uint8	hadou_chain_combo;	/* Hadoukens cancelled into a Hadouken in the combo under way (pl27_dash.h): cleared when the combo ends */
	Uint8	hadou_chain_guard;	/* and in the guard string under way: cleared when a new guard string starts or the opponent leaves guard stun */
	Uint8	dash_first;	/* a paid ground dash whose first frame hasn't run: nothing pressed with the dash button takes its place (pl27_dash_first) */
} PL27_LOCAL_W;

/* sp_contact */
#define	SP_CONTACT_HIT		1	/* it has hit */
#define	SP_CONTACT_GUARD	2	/* it has been guarded */
#define	SP_CONTACT_SHOT		4	/* its shot is out (the Hadouken): it can be cancelled before it touches */

#endif
