/* Rows of air_hit_rules[], included in the table of src/pl_bounce.c (the move editor writes what is between the two marks) */
	/* AIR_HIT_RULES_BEGIN */
	{ PL_AKUMA          , 0x15, 0, 2, 0xff, 0xff },	/* Akuma Tenma Kuujinkyaku, the light dive j236LK (pl1e_at_kuujin, s_pl1e.c): a hard knockdown */
	{ PL_HAYATO         , 0x4a, 2, 2, 0xff, 0xff },	/* Hayato's chained attack that knocks away (pl12_at_chain_11, s_pl12.c): a hard knockdown, as on the ground (ground_hit_rules) */
	{ PL_CAPTAIN_COMMANDO, 0x3c, 2, 2, 0xff, 0xff },	/* Captain Commando's Captain Sword, its last hit (pl38_at_sword_last, shl38_02.c): a hard knockdown after its flight off the screen (the user, 2026-12-14) */
	{ PL_SHUMA_GORATH   , 0x30, 2, 0, 0x00, 0x0a },	/* Shuma-Gorath's Mystic Stare eyes in flight (pl2d_at_stare, shl2d_00.c): straight up, high enough to stay in the air for the row's 44 frames, so a combo can go on */
	/* AIR_HIT_RULES_END */
