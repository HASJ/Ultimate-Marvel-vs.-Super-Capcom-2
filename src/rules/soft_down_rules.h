/* Rows of soft_down_rules[], included in the table of src/pl_bounce.c (the move editor writes what is between the two marks) */
	/* SOFT_DOWN_RULES_BEGIN */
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
	{ PL_KEN, 0x3d },	/* Ken j214LK (air Tatsumaki Senpuukyaku): soft knockdown */
	{ PL_KEN, 0x3e },	/* Ken j214HK (air Tatsumaki Senpuukyaku): soft knockdown */
	{ PL_SHUMA_GORATH, 0x4a },	/* Shuma-Gorath Mystic Sniper aimed more than 22.5 degrees up (pl2d_at_sniper_down, s_pl2d.c) */
	{ PL_SHUMA_GORATH, 0x4d },	/* Shuma-Gorath Hyper Mystic Sniper aimed more than 22.5 degrees up (pl2d_at_hsniper_down) */
	/* SOFT_DOWN_RULES_END */
