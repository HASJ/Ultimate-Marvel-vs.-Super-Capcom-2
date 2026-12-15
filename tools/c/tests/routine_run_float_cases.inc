/* routine_run_float_cases.inc: the cases of test_routine_run_float.c. The expected values are the literals of
 * tools/move_editor/test_routine_run_float.py and of the Round9RunTests of test_routine_run.py that RR2 left to FL. The run
 * options of a Round9 case are the ones gen_movelists.routine_run_of passes for that move and version (the routine_run calls
 * of handoff/calc/float/log_<cid>.txt, the recorder's log of the generator). */

/* The synthetic routine of test_routine_run_float.py (SRC % (entry, init, wait)). */
#define RRF_SRC_FMT                                                                                                            \
    "static void a_init( PLAYER_WORK *pl_w );\n"                                                                               \
    "static void a_wait( PLAYER_WORK *pl_w );\n"                                                                               \
    "static void %s( PLAYER_WORK *pl_w )\n"                                                                                    \
    "{\n"                                                                                                                      \
    "\tstatic void ( *a_jmp[])( PLAYER_WORK *pl_w ) = { a_init, a_wait, } ;\n"                                                 \
    "\ta_jmp[pl_w->routine_2]( pl_w ) ;\n"                                                                                     \
    "}\n"                                                                                                                      \
    "static void a_init( PLAYER_WORK *pl_w )\n"                                                                                \
    "{\n"                                                                                                                      \
    "\tFloat a ;\n"                                                                                                            \
    "\tpl_w->routine_2 ++ ;\n"                                                                                                 \
    "%s\n"                                                                                                                     \
    "\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"                                                                               \
    "}\n"                                                                                                                      \
    "static void a_wait( PLAYER_WORK *pl_w )\n"                                                                                \
    "{\n"                                                                                                                      \
    "\tpl_char_move( pl_w ) ;\n"                                                                                               \
    "%s\n"                                                                                                                     \
    "}\n"

typedef struct {
    const char *name;
    const char *init, *wait;
    int want_ok;
    int32_t want_total;
    const char *want_log_sub; /* a substring some line of the unknown log holds, or NULL */
} RrfSynthCase;

static const RrfSynthCase RRF_SYNTH[] = {
    /* test_a_float32_margin_decides_the_branch: in float32 2**24 + 1 is 2**24, so the timer is 5 */
    {"float32_margin", "\ta = 16777216.0f ;\n\ta += 1.0f ;\n\tif( a > 16777216.0f ) pl_w->timer0 = 3 ;\n\telse pl_w->timer0 = 5 ;",
     "\tif( !--pl_w->timer0 ) pl_stand_ret( pl_w ) ;", 1, 5, NULL},
    /* test_a_landing_the_routine_s_own_speeds_decide */
    {"own_speeds_landing", "\tpl_w->spd.y = 2.0f ;\n\tpl_w->acc.y = -0.5f ;",
     "\tpl_w->pos.y += pl_w->spd.y ;\n\tpl_w->spd.y += pl_w->acc.y ;\n\tif( pl_w->pos.y <= pl_w->ground_y ) pl_stand_ret( pl_w ) ;", 1,
     9, NULL},
    /* test_a_branch_on_the_start_position_gives_none */
    {"start_position_branch", "", "\tif( pl_w->pos.x > 0.0f ) pl_stand_ret( pl_w ) ;", 0, 0, "float"},
    /* test_an_unreadable_routine_gives_none */
    {"unreadable_routine", "", "\tif( mystery_ptr->spd.y > 0.0f ) pl_stand_ret( pl_w ) ;", 0, 0, NULL},
};

/* test_a_fused_sum_gives_none: fly_move of Anakaris (04) has an FMAC site */
static const char RRF_FUSED_SRC[] = "static void fly_move( PLAYER_WORK *pl_w )\n{\n\tFloat a ;\n\tpl_char_set( pl_w, Char_Special, 0 ) ;\n"
                                    "\ta = 1.0f ;\n\ta += pl_w->timer0 * 0.5f ;\n\tpl_stand_ret( pl_w ) ;\n}\n";

typedef struct {
    const char *what;
    int char_id;
    const char *entry;
    int64_t level;
    int8_t airborne;
    int64_t freeze;     /* < 0: None */
    int64_t sp_type;    /* < 0: None */
    int64_t act_st;     /* < 0: None */
    int64_t routine_2;  /* < 0: None */
    int presses;
    int want_ok;
    int32_t want_total; /* < 0: not checked */
    int32_t want_first_act, want_last_act; /* first < 0: not checked */
    int32_t want_st, want_act, want_hits, want_rec; /* timing_from_run(startup=1); < 0: not checked */
} RrfRunCase;

static const RrfRunCase RRF_RUNS[] = {
    /* ExemplarTests (_run: facing 1, ground start, main pl<id>_main, sp_type, act_st and routine_2 None) */
    {"ryu tatsu LK", 0x00, "sp_tatsu", 0, 0, -1, -1, -1, -1, 0, 1, 39, 12, 14, -1, -1, -1, -1},
    {"ryu tatsu HK", 0x00, "sp_tatsu", 1, 0, -1, -1, -1, -1, 0, 1, 63, 12, 38, -1, -1, -1, -1},
    {"akuma tatsumaki LK", 0x1E, "sp_tatsumaki", 0, 0, -1, -1, -1, -1, 0, 1, 40, -1, -1, -1, -1, -1, -1},
    {"akuma tatsumaki HK", 0x1E, "sp_tatsumaki", 1, 0, -1, -1, -1, -1, 0, 1, 58, -1, -1, -1, -1, -1, -1},
    {"morrigan blade LP", 0x03, "sp_blade", 0, 0, -1, -1, -1, -1, 0, 1, 47, 4, 15, -1, -1, -1, -1},
    {"morrigan blade HP", 0x03, "sp_blade", 1, 0, -1, -1, -1, -1, 0, 1, 77, 4, 29, -1, -1, -1, -1},
    {"captain kick LK", 0x38, "sp_kick", 0, 0, -1, 12, -1, -1, 0, 1, 32, 7, 28, -1, -1, -1, -1},
    {"captain kick HK", 0x38, "sp_kick", 1, 0, -1, 12, -1, -1, 0, 1, 34, 7, 30, -1, -1, -1, -1},
    {"charge_no_shield 0", 0x0B, "charge_no_shield", 0, 0, -1, 3, -1, -1, 0, 1, 56, -1, -1, -1, -1, -1, -1},
    {"charge_no_shield 1", 0x0B, "charge_no_shield", 1, 0, -1, 3, -1, -1, 0, 1, 74, -1, -1, -1, -1, -1, -1},
    {"jin hurricane", 0x02, "sp_hurricane", 0, 0, 45, 4, -1, -1, 0, 1, 162, -1, -1, -1, -1, -1, -1},
    /* Round9RunTests (_row_run). 00:sp_shouryu LP/HP is not here: at the float stage the Python also gives None
     * (shouryu_hit:1080, "a branch on a value the run does not hold: left of &&", handoff/ref/calc/float/char00.txt calls
     * 11 and 12), so the test needs the effects stage (FX). */
    {"shaft", 0x24, "sp_shaft", 1, 0, 45, 14, 29, 0, 0, 1, -1, -1, -1, -1, -1, -1, -1},
    {"shinryuu", 0x27, "sp_shinryuu", 1, 0, 45, 7, 29, 0, 0, 1, -1, -1, -1, -1, -1, -1, -1},
    {"delta LK", 0x20, "sp_delta", 0, 0, -1, 0, 21, -1, 0, 1, 74, -1, -1, -1, -1, -1, -1},
    {"delta HK", 0x20, "sp_delta", 1, 0, -1, 0, 21, -1, 0, 1, 80, -1, -1, -1, -1, -1, -1},
    {"rasetsu", 0x12, "sp_rasetsu", 1, 0, 45, 4, 29, 0, 0, 1, -1, -1, -1, 28, -1, -1, -1},
    {"jdestroyer", 0x30, "sp_jdestroyer", 1, 1, 45, 10, 29, 9, 0, 1, -1, -1, -1, 23, 16, -1, 12},
    {"leap", 0x08, "sp_leap", 1, 0, -1, 7, 21, 0, 0, 1, -1, -1, -1, -1, -1, -1, -1},
    {"rocket", 0x11, "sp_rocket", 1, 0, 45, 8, 29, 0, 0, 1, -1, -1, -1, 9, 4, -1, 261},
    {"nightmare", 0x26, "sp_nightmare", 1, 0, 45, 5, 29, 0, 0, 1, -1, -1, -1, 31, 65, 61, 22},
    {"storm", 0x38, "sp_storm", 1, 0, 45, 6, 29, 0, 0, 1, -1, -1, -1, 17, 10, -1, 39},
    {"flammeile", 0x13, "sp_flammeile", 1, 0, 45, 3, 29, 0, 0, 1, -1, -1, -1, 7, 30, -1, 21},
};
