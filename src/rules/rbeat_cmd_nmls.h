/* Rows of rbeat_cmd_nmls[], included in the table of src/pl_com.c (the move editor writes what is between the two marks) */
	/* RBEAT_CMD_NMLS_BEGIN */
	{ PL_RYU, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl00_at_fwd_hp_1 (stand_punch) */
	{ PL_RYU, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl00_at_fwd_hk (stand_kick) */
	{ PL_ZANGIEF, NML_TGT( NML_STAND, NML_P, NML_L ), NML_DIR_B },	/* 4LP: pl01_at_back_lp, a step and a punch */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl02_at_fwd_hp */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_B },	/* 4HP: pl02_at_back_hp */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_L ), NML_DIR_B },	/* 4LK: pl02_at_back_lk */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl02_at_fwd_hk */
	{ PL_GUILE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl02_at_back_hk */
	{ PL_MORRIGAN, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_B },	/* 1HP: pl03_at_dback_hp */
	{ PL_MORRIGAN, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl03_at_fwd_hk */
	{ PL_ANAKARIS, NML_TGT( NML_STAND, NML_K, NML_L ), NML_DIR_B },	/* 4LK: pl04_at_back_lk */
	{ PL_STRIDER, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_F },	/* 3HK: pl05_at_dfwd_hk, the slide */
	{ PL_WOLVERINE, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_F },	/* 3HP: atck_no 0x12 (crouch_punch) */
	{ PL_PSYLOCKE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl08_at_fwd_hk */
	{ PL_PSYLOCKE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl08_at_back_hk */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_L ), NML_DIR_B },	/* 4LP: pl12_at_back_lp */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl12_at_fwd_hp */
	{ PL_HAYATO, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_B },	/* 4HP: pl12_at_back_hp, only while no light or medium is in the string (weak_flag); else the plain 5HP */
	{ PL_SONSON, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl14_at_fwd_hp */
	{ PL_CABLE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl17_at_fwd_hk */
	{ PL_CHUN_LI, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl1b_at_fwd_hp */
	{ PL_CHUN_LI, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_B },	/* 1HK: pl1b_at_downback_hk (not for the CPU) */
	{ PL_AKUMA, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl1e_at_fwd_hp_1 */
	{ PL_AKUMA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl1e_at_fwd_hk */
	{ PL_BB_HOOD, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F | NML_DIR_B },	/* 6HP or 4HP: pl1f_at_fwd_hp, a hop attack */
	{ PL_BB_HOOD, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: atck_no 0x13 (stand_kick) */
	{ PL_BB_HOOD, NML_TGT( NML_CROUCH, NML_K, NML_H ), NML_DIR_B },	/* 1HK: atck_no 0x14 (crouch_kick) and a shot; her 1LK and 1MK are her plain 2LK and 2MK */
	{ PL_FELICIA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl20_at_back_hk_1 */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl21_at_fwd_hp */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl21_at_fwd_hk */
	{ PL_CHARLIE, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl21_at_back_hk */
	{ PL_SAKURA, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl22_at_fwd_hk */
	{ PL_CAMMY, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl24_at_back_hk */
	{ PL_KEN, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_F },	/* 6HK: pl27_at_fwd_hk_1 */
	{ PL_JUGGERNAUT, NML_TGT( NML_STAND, NML_P, NML_H ), NML_DIR_F },	/* 6HP: pl29_at_fwd_hp */
	{ PL_THANOS, NML_TGT( NML_STAND, NML_K, NML_H ), NML_DIR_B },	/* 4HK: pl36_at_back_hk */
	{ PL_BONE_WOLVERINE, NML_TGT( NML_CROUCH, NML_P, NML_H ), NML_DIR_F },	/* 3HP: atck_no 0x12 (crouch_punch) */
	/* the air (jump_punch, jump_kick, jump_atck): the atck_no each one has */
	{ PL_RYU, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, 0x18 },	/* j.8MK: pl00_at_jup_mk */
	{ PL_RYU, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl00_at_jump_hk_b) */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_L ), NML_DIR_D, 0, 0x15 },	/* j.2LP: pl01_at_jdown_lp, the dive */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_U, 0, 0x13 },	/* j.8MP: pl01_at_jup_mp */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F | NML_DIR_UF | NML_DIR_DF, 0, 0x12 },	/* j.6HP, j.9HP or j.3HP: pl01_at_jfwd_hp (HP tests forward first) */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x14 },	/* j.2HP: pl01_at_jdown_hp */
	{ PL_ZANGIEF, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x16 },	/* j.2LK: pl01_at_jdown_lk */
	{ PL_MORRIGAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl03_at_jdown_hk, stops the jump */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 1, 0x14 },	/* j.2K, any kick: pl04_at_jdown_k, the drop */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 1, 0x14 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 1, 0x14 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 1, 0x15 },	/* j.1K or j.3K: pl04_at_jdiag_k, the same use as j.2K */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 1, 0x15 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 1, 0x15 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_F, 2, 0x19 },	/* j.6K, any kick, the stick forward only: pl04_at_jfwd_k, the dive */
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_F, 2, 0x19 },
	{ PL_ANAKARIS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_F, 2, 0x19 },
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_D, 0, 0x12 },	/* j.2MP: pl06_at_jdown_mp */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl06_at_jdown_hp */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x14 },	/* j.2LK: pl06_at_jdown_lk */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 0, 0x15 },	/* j.2MK: pl06_at_jdown_mk */
	{ PL_CYCLOPS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x16 },	/* j.2HK: pl06_at_jdown_hk */
	{ PL_WOLVERINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: atck_no 19, the dive, higher than 240 over the ground */
	{ PL_PSYLOCKE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HK: pl08_at_jup_hk */
	{ PL_ICEMAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x41 },	/* j.2HP: pl09_at_jdown_hp */
	{ PL_ICEMAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl09_at_jdown_hk */
	{ PL_CAPTAIN_AMERICA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x1e },	/* j.2HK: pl0b_at_jdown_hk */
	{ PL_CAPTAIN_AMERICA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x1f },	/* j.8HK: pl0b_at_jup_hk */
	{ PL_DOOM, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, ATCK_JUMP_HK },	/* j.2HK: ATCK_JUMP_HK, the dive, high enough (his plain j.HK is pl0f_at_air_hk) */
	{ PL_HAYATO, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x14 },	/* j.2HK: pl12_at_jdown_hk, the dive */
	{ PL_CHUN_LI, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: pl1b_at_jdown_hk, the stomp */
	{ PL_CHUN_LI, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_F | NML_DIR_UF, 0, 0x14 },	/* j.6HK or j.9HK: pl1b_at_jfwd_hk (HK tests down, then forward: j.3HK is her j.2HK) */
	{ PL_ROLL, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HK: pl1d_at_jup_hk */
	{ PL_AKUMA, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, ATCK_JUMP_MK },	/* j.8MK: ATCK_JUMP_MK (his plain j.MK is pl1e_at_jump_mk) */
	{ PL_AKUMA, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl1e_at_jump_hk) */
	{ PL_CHARLIE, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x15 },	/* j.2LK: pl21_at_jdown_lk */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HP: pl25_at_jdown_hp */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x13 },	/* j.2LK: pl25_at_jdown_lk, the drill */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_D, 0, 0x14 },	/* j.2MK: pl25_at_jdown_mk, the drill */
	{ PL_DHALSIM, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl25_at_jdown_hk, the drill */
	{ PL_KEN, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, ATCK_JUMP_MK },	/* j.8MK: ATCK_JUMP_MK (his plain j.MK is pl27_at_jump_mk2) */
	{ PL_KEN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, ATCK_JUMP_HK },	/* j.8HK: ATCK_JUMP_HK (his plain j.HK is pl27_at_jump_hk2) */
	{ PL_MAGNETO, NML_TGT( NML_AIR, NML_K, NML_L ), NML_DIR_D, 0, 0x12 },	/* j.2LK: pl2c_at_jdown_lk, the dive */
	{ PL_SHUMA_GORATH, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x13 },	/* j.8HP: atck_no 19 */
	{ PL_SHUMA_GORATH, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: atck_no 18, the dive, higher than 88 over the ground */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HP: pl2e_at_jup_hp */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl2e_at_jdown_hp */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x14 },	/* j.8HK: pl2e_at_jup_hk */
	{ PL_WAR_MACHINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl2e_at_jdown_hk, the dive, high enough */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_P, NML_M ), NML_DIR_D, 0, 0x12 },	/* j.2MP: pl31_at_jdown_mp */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl31_at_jdown_hp */
	{ PL_SPIRAL, NML_TGT( NML_AIR, NML_K, NML_M ), NML_DIR_U, 0, 0x14 },	/* j.8MK: pl31_at_jup_mk */
	{ PL_COLOSSUS, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F | NML_DIR_UF | NML_DIR_DF, 0, 0x12 },	/* j.6HP, j.9HP or j.3HP: pl32_at_jfwd_hp (HP tests forward only) */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x12 },	/* j.8HP: pl33_at_jup_hp */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HP: pl33_at_jdown_hp */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_U, 0, 0x14 },	/* j.8HK: pl33_at_jup_hk */
	{ PL_IRON_MAN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x15 },	/* j.2HK: pl33_at_jdown_hk, the dive, high enough */
	{ PL_THANOS, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl36_at_jdown_hk, the stomp, high enough */
	{ PL_JIN, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x12 },	/* j.2HK: pl37_at_jdown_hk, the dive, high enough */
	{ PL_CAPTAIN_COMMANDO, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_F, 0, 0x12 },	/* j.6HP: pl38_at_jfwd_hp */
	{ PL_CAPTAIN_COMMANDO, NML_TGT( NML_AIR, NML_P, NML_H ), NML_DIR_U, 0, 0x13 },	/* j.8HP or j.9HP: pl38_at_jup_hp */
	{ PL_BONE_WOLVERINE, NML_TGT( NML_AIR, NML_K, NML_H ), NML_DIR_D, 0, 0x13 },	/* j.2HK: atck_no 19, the dive, higher than 240 over the ground */
	/* RBEAT_CMD_NMLS_END */
