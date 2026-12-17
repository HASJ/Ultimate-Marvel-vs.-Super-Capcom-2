/* Sample sources of test_c_data.c, written by the scratch script handoff/tmp/gen_samples.py. */
static const char sample_0_path[] = "include/pl05_def.h";
static const char sample_0_text[] =
    "/* Sample defs */\n"
    "#define pl05_at_a 18 /* A hit: first */\n"
    "#define pl05_sp_b 0x2 /* Special b */\n"
    "#  define pl05_at_c   19\n"
    "#define OTHER 5\n"
    "#define pl05_at_d 0x14 /* two */ /* three */\n";
static const char sample_1_path[] = "data/char_05.c";
static const char sample_1_text[] =
    "/* Sample character 05\n"
    "   second header line */\n"
    "#include \"player.h\"\n"
    "\n"
    "const SPR_PRM spr_prm_05[3] = {\n"
    "\t{ 1, 2, 3, 4, 5, 6, 7, 8 },\n"
    "\t{ 65537, 0, 0, -1, 70000, 0, 0, 0 },\n"
    "\t{ 1, 2, 3 },\n"
    "};\n"
    "\n"
    "const Sint32 *const *const char_tbl_05[] = {\n"
    "\tpl05_grp_a, 0, pl05_grp_b, 0, 0, 0, 0, pl05_grp_c, /* c */\n"
    "};\n"
    "\n"
    "/* Stand animation (Char_Stand 0)\n"
    "   Shadow x\n"
    "   prm  type */\n"
    "const Sint32 pl05_stand_00[] = {\n"
    "\tCG_FRAME( 0, 0, 4, 0, 10, 1, 2, ATK | 3, 0x01, CSE | 0x01, 1, 2, 3, 12, 7 ),\n"
    "\tEF_FRAME( 1, 2, 3, END_OF_DATA, 99 ),\n"
    "\tCG_NEXT( pl05_stand_00 ),\n"
    "\t0x12345678,\n"
    "\t-1,\n"
    "};\n"
    "/* Punch (Char_Stand_P 0) and more */\n"
    "const Sint32 pl05_punch_00[] = {\n"
    "\tCG_FRAME( 255, -128, 6, 0, 11, 0, 0, ATK | 1, 0x80 | 2, 0, 0, 0, 0, 0, 3 ),\n"
    "\tCG_FRAME( 1, 1, 1, END_OF_DATA, -5, 0, 0, 0, 0, 0, 0, 0, 0, 10, 0 ),\n"
    "\t0,\n"
    "};\n"
    "const Sint32 *const pl05_grp_a[] = {\n"
    "\tpl05_stand_00, 0, /* gap */\n"
    "};\n"
    "const Sint32 *const pl05_grp_b[] = {\n"
    "\t0, pl05_punch_00,\n"
    "};\n"
    "const Sint32 *const pl05_grp_c[] = {\n"
    "\tpl05_stand_00, pl05_punch_00,\n"
    "};\n";
static const char sample_2_path[] = "data/frame_box05.c";
static const char sample_2_text[] =
    "/* Sample frame boxes */\n"
    "const FRAME_BOX frame_box_05[] = {\n"
    "\t{ 0, 0, 0, 0, 0, 0, 0, 0 },\t/* 0 */\n"
    "\t{ 1, 0x8000 | 2, 3, 4, 5, 0xA000 | 6, 7, 8 },\t/* 1 */\n"
    "\t{ 9, 10 },\t/* short row */\n"
    "};\n";
static const char sample_3_path[] = "data/hit_05.c";
static const char sample_3_text[] =
    "/* Sample hit boxes */\n"
    "const HIT_BOX hit_05[] = {\n"
    "\t{ 0, 0, 0, 0 },\t/* 0 */\n"
    "\t{ -40, 25, -55, 20 },\t/* 1 */\n"
    "\t{ 7, 8 },\n"
    "};\n";
static const char sample_4_path[] = "data/hit_dt05.c";
static const char sample_4_text[] =
    "/* Sample hit data */\n"
    "const HIT_DATA hit_dt_05[] = {\n"
    "\t{ 0 },\t/* 00 */\n"
    "\t{ 12, 1, 2, 0x11, 3, 4, 5, 6, 0xF0, 7, 8, 1, 4, 5, 9, 10, 11, 12, 2, 13, 14, 15, 16, 17, 18, 0, { 19, 20 } },\t/* 01: first */\n"
    "\t{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, { 0, 0 } },\t/* 02: all zero */\n"
    "\t{ 5 },\n"
    "};\n";
static const char sample_5_path[] = "src/s_pl05.c";
static const char sample_5_text[] =
    "static Sint8 lp_tbl[4] = { 1, 2, 3, 4 };\n"
    "static Sint8 bad_tbl[4] = { 1, 2 };\n"
    "/* static Sint8 hidden_tbl[4] = { 9, 9, 9, 9 }; */\n"
    "static Sint8 mp_tbl[4] = {-1, 0x10, 3, 0};\n"
    "\n"
    "void pl05_move(PLAYER_WORK *pl_w) {\n"
    "\tpl_w->atck_no = pl05_at_a;\n"
    "\tpl_char_set( pl_w, Char_Stand_P, 0 ) ;\n"
    "\tpl_gauge_add( pl_w, 4 ) ;\n"
    "\tpl_w->atck_no = 3;\n"
    "\tpl_char_set( pl_w, Char_Stand_P, pl_w->atck_level + 1 ) ;\n"
    "\tpl_gauge_add( pl_w, -2 ) ;\n"
    "}\n"
    "\n"
    "void pl05_other(PLAYER_WORK *pl_w) {\n"
    "\tpl_gauge_add( pl_w, 9 ) ;\n"
    "\tpl_char_set( pl_w, Char_Stand, 0 ) ;\n"
    "}\n";
static const char sample_6_path[] = "src/shl05_00.c";
static const char sample_6_text[] =
    "static const Sint16 tbl[] = {\n"
    "\t{ 1, 2, 3, 4, 7, pl05_at_c },\n"
    "\t{ 1, 2, 3, 4, 0x08, 5 },\n"
    "};\n"
    "void shl05_00(PLAYER_WORK *pl_w)\n"
    "{\n"
    "\tpl_w->atck_no = pl05_at_a;\n"
    "\tef_char_set( pl_w, Char_Stand_K, 3 ) ;\n"
    "}\n";
static const char sample_7_path[] = "src/pls05_01.c";
static const char sample_7_text[] =
    "void pls05_01(PLAYER_WORK *pl_w)\n"
    "{\n"
    "\tef_char_set( pl_w, 0x10, 0x3 ) ;\n"
    "}\n";
static const char sample_8_path[] = "src/pl_bounce.c";
static const char sample_8_text[] =
    "int x;\n"
    "static const BOUNCE_RULE bounce_rules[] = {\n"
    "/* BOUNCE_RULES_BEGIN */\n"
    "\t{ PL_RYU, ATCK_STAND_HP, 1, BOUNCE_PROP_GROUND, 0, 1.50f },\t/* Ryu hp */\n"
    "\t{ 3, 0x05, 0, BOUNCE_PROP_WALL_FORCED, 1, 0.75f },\n"
    "\t{ PL_KEN, ATCK_STAND_LP, 0, BOUNCE_PROP_NONE, 0, 2.0f },\t/* none */\n"
    "\t{ 1, 2 },\n"
    "\t{ PL_RYU, 0x7, 1, 2, 0, bad },\n"
    "/* BOUNCE_RULES_END */\n"
    "};\n"
    "int y;\n";
static const char sample_9_path[] = "src/pl_com.c";
static const char sample_9_text[] =
    "int x;\n"
    "/* CANCEL_RULES_BEGIN */\n"
    "\t{ PL_RYU, 0, ATCK_STAND_HP, 0x01 },\t/* a */\n"
    "\t{ 0xFF, 0, 0, 0 },\n"
    "\t{ PL_KEN, 1, 5, 0x06 },\n"
    "\t{ PL_KEN, 1, 6, 0x04, 0x04 },\t/* HP */\n"
    "\t{ PL_KEN, 1, 7, 0x02, 0x0f },\t/* All */\n"
    "\t{ 1, 2 },\n"
    "/* CANCEL_RULES_END */\n"
    "int y;\n";
static const char sample_10_path[] = "src/pl_act.c";
static const char sample_10_text[] =
    "int y;\n"
    "static Sint16 atck_gauge_tbl[4] = { 2, 6, 8, 8 };\n";
static const struct {
    const char *path;
    const char *text;
} samples[] = {
    {sample_0_path, sample_0_text},
    {sample_1_path, sample_1_text},
    {sample_2_path, sample_2_text},
    {sample_3_path, sample_3_text},
    {sample_4_path, sample_4_text},
    {sample_5_path, sample_5_text},
    {sample_6_path, sample_6_text},
    {sample_7_path, sample_7_text},
    {sample_8_path, sample_8_text},
    {sample_9_path, sample_9_text},
    {sample_10_path, sample_10_text},
};
