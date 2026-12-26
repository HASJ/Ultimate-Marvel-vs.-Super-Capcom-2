/* Rows of bounce_rules[], included in the table of src/pl_bounce.c (the move editor writes what is between the two marks) */
	/* BOUNCE_RULES_BEGIN */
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
	{ PL_KEN            , 0x5a          , 0, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Ken 5a: Shippuu Jinraikyaku (214KK) last hit: wall bounce (launch_rules) */
	{ PL_SHUMA_GORATH   , 0x48          , 0, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Shuma-Gorath Mystic Sniper aimed up to 22.5 degrees over or under level (pl2d_at_sniper_wall, s_pl2d.c): wall bounce (launch_rules) */
	{ PL_SHUMA_GORATH   , 0x49          , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Shuma-Gorath Mystic Sniper aimed further down (pl2d_at_sniper_ground): ground bounce */
	{ PL_SHUMA_GORATH   , 0x4b          , 0, BOUNCE_PROP_WALL        , 1, 6.50f },	/* Shuma-Gorath Hyper Mystic Sniper aimed near level (pl2d_at_hsniper_wall): wall bounce (launch_rules) */
	{ PL_SHUMA_GORATH   , 0x4c          , 0, BOUNCE_PROP_GROUND      , 1, 0.00f },	/* Shuma-Gorath Hyper Mystic Sniper aimed further down (pl2d_at_hsniper_ground): ground bounce */
	/* BOUNCE_RULES_END */
