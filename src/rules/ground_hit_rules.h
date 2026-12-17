/* Rows of ground_hit_rules[], included in the table of src/pl_bounce.c (the move editor writes what is between the two marks) */
	/* GROUND_HIT_RULES_BEGIN */
	{ PL_HAYATO         , 0x4a, 2, 2, 0xff, 0xff },	/* Hayato's chained attack that knocks away (pl12_at_chain_11, s_pl12.c): a hard knockdown. The stock game took the ground recovery in the routine of the chain's next attack (chain08_atck), each frame while that ran; the rule gives it on the hit itself (the user, 2026-12-14) */
	{ PL_CAPTAIN_COMMANDO, 0x3c, 2, 2, 0xff, 0xff },	/* Captain Commando's Captain Sword, its last hit (pl38_at_sword_last, shl38_02.c): a hard knockdown, also on an opponent it lifts off the floor (ATR_DOWN_LIFT) (the user, 2026-12-14) */
	/* GROUND_HIT_RULES_END */
