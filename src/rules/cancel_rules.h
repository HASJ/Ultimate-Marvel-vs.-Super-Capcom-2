/* Rows of cancel_rules[], included in the table of src/pl_com.c (the move editor writes what is between the two marks) */
	/* CANCEL_RULES_BEGIN */
	{ PL_KEN            , 1, 0             , 0x06 },	/* Ken sp Hadouken, once the shot is out */
	{ PL_KEN            , 1, 4             , 0x06 },	/* Ken sp Hadouken in the air, once the shot is out */
	{ PL_STRIDER        , 0, ATCK_STAND_HP , 0x01 },	/* Strider Hiryu 02: ATCK_STAND_HP */
	{ PL_STRIDER        , 1, 5             , 0x02 },	/* Strider Hiryu Gram */
	{ PL_STRIDER        , 0, 0x12          , 0x06 },	/* Strider Hiryu 12: pl05_at_dfwd_hk, Crouch HK wit */
	{ PL_STRIDER        , 1, 0             , 0x02 },	/* Strider Hiryu Ame no Murakumo */
	{ PL_STRIDER        , 1, 13            , 0x01 },	/* Strider Hiryu Vajra */
	{ PL_STRIDER        , 1, 7             , 0x02 },	/* Strider Hiryu Air Gram */
	{ PL_CAPTAIN_COMMANDO, 1, 2            , 0x01 },	/* Captain Commando Captain Corridor, on hit */
	{ PL_MAGNETO        , 0, ATCK_STAND_HK , 0x08 },	/* Magneto 05: ATCK_STAND_HK, 5HK's first hit: super jump only, on hit */
	{ PL_MAGNETO        , 0, ATCK_CROUCH_HK, 0x08 },	/* Magneto 0b: ATCK_CROUCH_HK, 2HK: super jump only, on hit */
	{ PL_SHUMA_GORATH   , 0, ATCK_CROUCH_HK, 0x11 },	/* Shuma-Gorath 0b: ATCK_CROUCH_HK, 2HK: normal jump on hit, with the stick */
	/* CANCEL_RULES_END */
