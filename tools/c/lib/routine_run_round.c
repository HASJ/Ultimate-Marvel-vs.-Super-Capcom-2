/* routine_run_round: the fighter's own state at round start, as an ordinary preview reads it.
 *
 * An ordinary preview shows the move as the fighter's first action of a round, against a still opponent: the fight
 * camera already assumes this (routine_run_run.c, the round-start camera). So a value that round start sets or clears
 * and that only the fighter's own earlier actions change reads, in that preview, as its round-start value until the move
 * itself writes it; what the move writes afterwards is followed as usual. It stays after the move has ended too: only
 * the player's next input changes it (each entry's comment names the action), and a preview shows the move alone, with
 * no input after it (rrx_shot_tail, routine_run_effects_walk.c). The corner run (preview_corner_whiff, which also
 * needs a fresh entry) uses the same state: only the fighter's place differs, and a walk there (act_walk) is common
 * code checked below.
 *
 * Round start is pl_init (src/s_play.c:254) -> pl_work_set (src/pl_sub.c:291-323) -> pl_work_init
 * (src/pl_sub.c:329-409), which clears the character's tlocal (tlocal_clear, src/pl_sub.c:408,433-436) and starts the
 * character's round-start effects (pl_char_init, src/pl_sub.c:409,493-555). Then the entrance runs (pl_move_appear ->
 * TBL_APPEAR, src/pl_main.c:155-170), the fighter stands (appear_wait -> pl_act_set( N_STAND ), src/pl_main.c:175-188)
 * and pl_restart (src/s_play.c:288, src/pl_sub.c:192-226) leaves these values alone. Between that and the first action
 * the character's main (TBL_MAIN, src/pl_main.c:233) runs every frame.
 *
 * So an entry of the table is used for a character only when no function of the character's own file that its entrance
 * or its main reaches, and no effect file that they or pl_char_init start for it, writes a member of that name
 * (rr_round_written) with anything but the entry's round-start value: a write of the constant value itself keeps it.
 * The common code between round start and the first action (pl_main.c:155-188 and pl_act.c's
 * act_stand, act_walk, act_jump and pl_act_set) is checked by hand for each entry, in its comment. An entry marked by_hand
 * is not scanned: the character's own code writes it before the first action only in a way the scan cannot tell keeps
 * the round-start value (a countdown that stops at 0), and its comment cites each of those writes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "csrc.h"
#include "engine_values.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "util.h"

typedef struct RrRoundEntry {
    bool local;      /* a member of the character's tlocal struct, else a field of the fighter's work */
    int char_id;     /* the character whose tlocal struct has the member, or whose work field it is; -1 for every one */
    const char *name;
    int64_t value;
    const char *also[2]; /* members the value is computed from, with the same round-start value: the entry is used only
                          * when no one of them is written either */
    bool by_hand;    /* the character's own code is checked by hand in the comment, not by rr_round_written */
    bool assist;     /* the entry is for an assist's partner (preview_assist), else for the fighter on point */
} RrRoundEntry;

static const RrRoundEntry rr_round_table[] = {
    /* pl_w->type = 0 at round start (src/pl_sub.c:297 pl_work_set). The common code before the first action does not
     * write it: pl_act.c writes it only in escape and win (src/pl_act.c:531,545,1687). Read by shl07_00_init
     * (src/shl07_00.c:64) after Berserker Barrage X, which never sets it (src/s_pl07.c, the special barrage writes it at
     * src/s_pl07.c:1906-1924). */
    {false, -1, "type", 0, {NULL, NULL}, false, false},
    /* PL25_LOCAL_W.flame_no (include/pl25_def.h:12) is 0 by tlocal_clear (src/pl_sub.c:408,433-436); only Yoga Inferno
     * changes it (src/s_pl25.c:1849-1850), and shl25_04_init reads it (src/shl25_04.c:75,106). */
    {true, 0x25, "flame_no", 0, {NULL, NULL}, false, false},
    /* PL35_LOCAL_W.shot_no (include/pl35_def.h:54) is 0 by tlocal_clear (src/pl_sub.c:408,433-436); only shot_init of
     * the heavy normals counts it (src/s_pl35.c:1963-1967), and shl35_04 compares its own copy with it
     * (src/shl35_04.c:1628,1887). */
    {true, 0x35, "shot_no", 0, {NULL, NULL}, false, false},
    /* PL13_LOCAL_W.mille_shot_flag (include/pl13_def.h:52) is 0 by tlocal_clear (src/pl_sub.c:408,433-436); only the
     * Mille Fantomes effect sets it (ef_mille_init, src/shl13_00.c:632-646) and clears it (ef_mille_end and
     * ef_mille_vanish, src/shl13_00.c:2628-2658). Read by the Fantome effects (src/shl13_00.c:790,863,2837). */
    {true, 0x13, "mille_shot_flag", 0, {NULL, NULL}, false, false},
    /* pl_w->speed_up_flag (include/pl_work.h:221, offset 0x200) and the two timers it is made from (include/pl_work.h:356-357,
     * 0x3ea and 0x3ec) are 0 by pl_work_init's memset( &act_st, 0, 0x238 ) (src/pl_sub.c, act_st at 0x1d0);
     * pl_move_fight makes the flag again from the timers every frame (src/pl_main.c:261-264). Of the common code only
     * pl_dmg.c writes them (speed_up_set, src/pl_dmg.c:2607-2615, which nothing calls, and the clears at :2571,2585); the
     * characters that set a timer do it in their own file (src/s_pl07.c:2714-2715, src/s_pl0a.c:364, src/s_pl31.c:1539,
     * src/s_pl39.c:2682). Read by shl09_00_move (src/shl09_00.c:188). */
    {false, -1, "speed_up_flag", 0, {"speed_up_timer", "speed_plus_timer"}, false, false},
    /* PL2F_LOCAL_W.elem (include/pl2f_def.h) is 0 by tlocal_clear (src/pl_sub.c:408,433-436); only the element
     * install sets it (src/s_pl2f.c:1680), and pl2f_main's elem_cnt sets it back to 0 when the element runs out
     * (src/s_pl2f.c:361,373-376). Read by shl2f_00_init (src/shl2f_00.c:90). */
    {true, 0x2f, "elem", 0, {NULL, NULL}, false, false},
    /* PL03_LOCAL_W.shot_gen (include/pl03_def.h:126) is 0 by tlocal_clear (src/pl_sub.c:408,433-436), and a tag-in's
     * pl03_tlocal_init clears it too (src/s_pl03.c:4281-4291; the mirror it keeps is another struct,
     * src/pls03_mirror.c:664-668). Only shot_dash_ck counts it (src/s_pl03.c:1872), a dash cancel of a shot move on the
     * player's input (src/s_pl03.c:217,1848-1872). shl03_00_set copies it into the shot (src/shl03_00.c:102) and
     * shl03_00_flag_free compares the two (src/shl03_00.c:85). After the move's end it changes only if the player
     * jumps, fires the air Soul Fist, which shot_flag does not stop (jsoul_move, src/s_pl03.c:1929-1936; soul_ck checks
     * it only for the ground one, :221-227), and dash-cancels it. */
    {true, 0x03, "shot_gen", 0, {NULL, NULL}, false, false},
    /* PL10_LOCAL_W.throw_cnt (include/pl10_def.h:41) is 0 by tlocal_clear (src/pl_sub.c:408,433-436), and a tag-in's
     * pl10_tlocal_init clears it too (src/s_pl10.c:2636-2645). Only the Servbots of Kobun Launch count it: shl10_01_set
     * adds one (src/shl10_01.c:35, from kobun_move, src/s_pl10.c:1782) and each takes it back when it lands
     * (shl10_01_land and shl10_01_safe_land, src/shl10_01.c:210,344); kobun_ck starts the move only while it is 0
     * (src/s_pl10.c:168). After the move's end it changes only when the Servbot lands or the player launches another. */
    {true, 0x10, "throw_cnt", 0, {NULL, NULL}, false, false},
    /* pl_w->team_no (include/pl_work.h:371) is the player's place in the team, 0 on point: the point starts the match
     * with 0 (pl_work_clear_1p and _2p, src/pl_sub.c:127-133,146-152; vs_sys_init, src/vs_sys.c:68-73, with the point's
     * team_order 0, src/s_play.c:106). The fighter of a preview that is not an assist's is on point. Only a change
     * writes it again (src/pl_team.c:108-110,244-246,318-324,414-415, src/pl_tag.c:434-438,464,509-524,554-555 and
     * src/pl_sub.c:278-279), and a change comes from the player's tag or assist input (src/pl_com.c:596) or from the
     * point's KO, which a still opponent does not give. Read by shl11_01_a_move (src/shl11_01.c:164) and
     * shl1f_03_scrap_move (src/shl1f_03.c:298). After the move's end only a tag changes it. */
    {false, -1, "team_no", 0, {NULL, NULL}, false, false},
    /* pl_w->be_flag (include/pl_work.h:39) is set while the work is in the fight: pl_init sets it to 1 on the point
     * (src/pl_sub.c:171). Of the common code only a change clears it on the player who leaves (pl_change_out,
     * src/pl_sub.c:455-457, from the change actions at src/pl_main.c:1339-1342 and src/pl_team.c:417-420; the KO
     * change, src/pl_sub.c:266-269; the team changes, src/pl_tag.c:514,789), and a change comes from the player's input
     * or the point's KO, as for team_no. Read by pls0a_02_move (src/pls0a_02.c:98). After the move's end only a tag
     * changes it. */
    {false, -1, "be_flag", 1, {NULL, NULL}, false, false},
    /* pl_w->disp_flag (include/pl_work.h:100) is 1 on the point: pl_init sets it to be_flag (src/pl_sub.c:171,178). Of the
     * common code before the first action nothing writes it (src/pl_main.c:155-188; pl_act.c writes only 1, in
     * pl_stand_ret and pl_jump_ret2, src/pl_act.c:49,101); only a change clears it on the player who leaves
     * (src/pl_main.c:1339-1342, src/pl_sub.c:266-273,455-458, src/pl_tag.c:514,789,416) and pl_win_team_set on the
     * loser (src/pl_sub.c:1823). A character's entrance that writes 1 (src/s_pl05.c:1089) keeps it. Read by
     * shl05_00_move (src/shl05_00.c:128), shl05_02_4_wait (src/shl05_02.c:656) and shl37_01_0_ride
     * (src/shl37_01.c:246). After the move's end only a tag changes it. */
    {false, -1, "disp_flag", 1, {NULL, NULL}, false, false},
    /* pl_w->vital_new (the fighter's life) is 200 on every member of both teams: pl_restart_set at round start
     * (src/s_play.c:288 -> src/pl_sub.c:192-226, :214; a team's Abyss partner gets 0 at :217-219, Abyss is out of the
     * editor's scope). Of the common code before the first action nothing writes it (src/pl_main.c:155-188, pl_act.c).
     * It falls only by a hit of the opponent's (src/pl_dmg.c:436-443,1192-1199,2366 and hold_damage :2299-2310), which a
     * still opponent does not give, and by the fighter's own vital_sub (src/pl_dmg.c:2263-2279, through vital_add with
     * a negative amount, :2225,2246). A heal (vital_add, vital_add_dmg, src/pl_dmg.c:2220-2260) stops at vital_red,
     * which is 200 too (src/pl_sub.c:215), and vital_red_recover only runs off the fight (!be_flag, src/pl_dmg.c:2415).
     * Two home rules of the DC build change it with time alone (src/pl_dmg.c:2423-2457, Sys->no_ko_flag fills it and
     * Sys->vital_drain takes 1 every 100 frames from the 100th on, never below 1); the preview, like every entry here,
     * reads the game's ordinary rules. With the partners' shared life (Sys->share_vital, team_ko_set,
     * src/pl_dmg.c:2462-2471) a partner gets the point's, 144 too. Read by shl05_00_circle (src/shl05_00.c:143) and
     * shl05_02_4_wait (src/shl05_02.c:660), both `!ew->master_w->vital_new`. After the move's end only the
     * opponent's hit (on the opponent's input) changes it. */
    {false, -1, "vital_new", ENGINE_VITAL_MAX, {NULL, NULL}, false, false},
    {false, -1, "vital_new", ENGINE_VITAL_MAX, {NULL, NULL}, false, true},
    /* Rogue's stolen power: PL0A_LOCAL_W.power_type and glow_timer (include/pl0a_def.h:46-58) and the powers' timers
     * pl_w->tlocal[TM_POWER_1..TM_WAIT] = tlocal[11..19] (include/pl0a_def.h:35-43) are 0 by tlocal_clear
     * (src/pl_sub.c:408,433-436); the round-start effect pls0a_01 (src/pl_sub.c:510-511) writes none of them. Of her own
     * code before the first action only pl0a_main writes them (src/s_pl0a.c:344-400): it counts glow_timer and each
     * timer down only while it is above 0 (:351-383), and reaches power_set and power_type at lose (:385-387) only when a
     * timer runs out. Every other write is in her moves: the drains and the Dive Punch (glow_timer, src/s_pl0a.c:1397-1452,
     * 2283-2310), the catches that take a power (power_type and power_set, :1432-1433, 2041-2042; power_set writes the
     * timers, :3410-3514) and power_wait (:3535). So in a preview she has taken no power yet. pl0a_main's countdowns
     * are what rr_round_written cannot tell keep 0, so these entries are by_hand. The run already holds them for a
     * normal attack (routine_run_machine.c, Rogue's normal_init). Read by pls0a_02_move (src/pls0a_02.c:121) and by
     * pl0a_main itself, which before held none of them and failed at its goto (src/s_pl0a.c:357). */
    {true, 0x0a, "power_type", 0, {NULL, NULL}, true, false},
    {true, 0x0a, "glow_timer", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[11]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[12]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[13]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[14]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[15]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[16]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[17]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[18]", 0, {NULL, NULL}, true, false},
    {false, 0x0a, "tlocal[19]", 0, {NULL, NULL}, true, false},
    /* pl_w->jump_dir (include/pl_work.h) is -1 when the fighter first stands: appear_wait's pl_act_set( N_STAND )
     * (src/pl_main.c:187) runs act_stand, which writes -1 (src/pl_act.c:1328). Of the common code only actions write it
     * otherwise, each on the player's input or a hit: the walk (src/pl_act.c:1360, src/pl_main.c:448-451, by the stick
     * held back or forward; a walk that ends with the stick released stands again, :506-507, and act_stand writes -1),
     * the jumps (src/pl_act.c:351,1381-1383,1554-1560), the dashes (:1464,1500,1510), the escape (:1734), jump_ret_set
     * (:134), the throw, get-up, fall and change actions (src/pl_main.c:419,802,1194,1282), the damage actions
     * (src/pl_dm.c) and the computer's scripts (src/em_script.c, cpu_flag only). The scan checks the character's own
     * code. So it is false when the move's command is finished from a walk (a charge's held back walks back:
     * act_walk's pl_cmd_atck_ck starts the special with jump_dir 1, src/pl_main.c:465) or from any other of those
     * actions; the preview gives the command's directions no frames (in line with the stand at the move's start,
     * routine_run_tail.c start_stance), so this is one version of the game's. An air special's preview starts from a
     * neutral normal jump (the user's ruling), whose act_jump writes -1 as well (src/pl_act.c:1381); a run that gives
     * the jump's own value keeps it. Read by pl_land_set's pose (src/pl_act.c:1116-1119) after Smile & Missile's hop
     * (shl1f_01_move, src/shl1f_01.c:122) and by jump_ret_set's (src/pl_act.c:131-133) after Moonsault Slash
     * (shl21_00_follow_move, src/shl21_00.c:192). After the move's end only the player's next action changes it. */
    {false, -1, "jump_dir", -1, {NULL, NULL}, false, false},
    /* PL11_LOCAL_W.charge_flag (include/pl11_def.h:58) is 0 by tlocal_clear (src/pl_sub.c:408,433-436), and a tag-in's
     * pl11_tlocal_init clears it too (src/s_pl11.c:3428-3434). Only stars_ck sets it, on the player's Stars command
     * with the button held (src/s_pl11.c:200-226, from pl11_com_ck, :127); every other write is 0 (src/s_pl11.c:211,
     * 255,272,288,373), and no other file writes Jill's (pls11_00.c:882 only reads it). Read by pl11_main, which
     * returns at once while it is 0 (src/s_pl11.c:365), and by pls11_00 (src/pls11_00.c:882). After the move's end only
     * the player's Stars command changes it. */
    {true, 0x11, "charge_flag", 0, {NULL, NULL}, false, false},
    /* An assist's partner. Round start sets the work of every member of the team, not the point's only (pl_init's loop
     * over j, src/pl_sub.c:168-181 -> pl_work_set -> pl_work_init's tlocal_clear, :408). The call-in writes none of the
     * partner's tlocal (change_delay, src/pl_team.c:351-388; act_change_assist, src/pl_main.c:1486-1530, and its
     * pl_assist_in_set, src/pl_act.c:1177-1209); only a change into the point sets it again (pl_change_set's
     * pl_tlocal_init, src/pl_sub.c:415-420). So a member's tlocal holds its round-start value until that member has
     * acted on point, which an ordinary assist preview assumes as the point's preview assumes it of the point. */
    /* PL17_LOCAL_W.beam_lv[0] (include/pl17_def.h:45) is 0 by tlocal_clear. Only the Viper Beam command checks
     * (hviper_ck and viper_ck, src/s_pl17.c:142,188, which an assist does not run) and beam_lv_ck change it, and
     * beam_lv_ck returns at once off point (src/s_pl17.c:1811-1813, called by sp_hviper and sp_viper at :1313,1709).
     * On point it follows the player's buttons before the move, so the entry is the assist's only; there the move's
     * own command check sets it to 0 (the 0x17 Viper Beam seeding in routine_run_machine.c). by_hand: the scan
     * cannot tell that beam_lv_ck's writes do not run. Read by shl17_00_curve (src/shl17_00.c:281). */
    {true, 0x17, "beam_lv[0]", 0, {NULL, NULL}, true, true},
    /* Morrigan's PL03_LOCAL_W.shot_gen, as on point above: 0 by tlocal_clear, and only shot_dash_ck counts it
     * (src/s_pl03.c:1872), a dash cancel on the player's input on point; the assist's Soul Fist (shl03_00_set copies it,
     * src/shl03_00.c:102; shl03_00_flag_free compares, :85) runs with the round-start 0. */
    {true, 0x03, "shot_gen", 0, {NULL, NULL}, false, true},
    /* Rogue's stolen power, as on point above (the by_hand comment there): a partner that has not acted on point has
     * taken no power, so power_type, glow_timer and the powers' timers are 0. Read by the assist's Power Drain
     * (pls0a_02_move, src/pls0a_02.c:121) and by pl0a_main (src/s_pl0a.c:344-400). */
    {true, 0x0a, "power_type", 0, {NULL, NULL}, true, true},
    {true, 0x0a, "glow_timer", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[11]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[12]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[13]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[14]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[15]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[16]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[17]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[18]", 0, {NULL, NULL}, true, true},
    {false, 0x0a, "tlocal[19]", 0, {NULL, NULL}, true, true},
    /* Roll's PL1D_LOCAL_W.shot_cnt (include/pl1d_def.h:70), her Flowers out, is 0 by tlocal_clear. Only shl1d_00 counts
     * it: shl1d_00_set adds one (src/shl1d_00.c:36) and shl1d_00_end takes one back (src/shl1d_00.c:184); flower_ck
     * reads it (src/s_pl1d.c:488-490). A partner that has not acted on point has put out no Flowers, so the assist's
     * Flowers count from 0 and each one's end reads the count its own set gave. On point flower_ck already gives the
     * run its 0 at the command, and the entry for the point keeps that 0 known to the Flowers' end after the move's
     * end call. What would make it false: Flowers of an earlier action still out when the move begins or the
     * assist is called (on the ground flower_ck then refuses the move). */
    {true, 0x1d, "shot_cnt", 0, {NULL, NULL}, false, false},
    {true, 0x1d, "shot_cnt", 0, {NULL, NULL}, false, true},
    /* Iceman's PL09_LOCAL_W.arm_flag (include/pl09_def.h:33), the ice arm, is 0 by tlocal_clear. Only Ice Fist's
     * fist_move sets it, with arm_hit_cnt = 3 (src/s_pl09.c:1253-1254); fist_ck starts Ice Fist only while it is 0
     * (src/s_pl09.c:193). pl09_main writes it back to 0 when the arm's hits are used up (src/s_pl09.c:246), a write of
     * the round-start value, which the scan lets keep it; only the arm's hits count arm_hit_cnt down (shl09_04,
     * src/shl09_04.c:99). Read by pls09_02_move (src/pls09_02.c:113), shl09_00 (src/shl09_00.c:90) and the normals
     * (src/s_pl09.c:583-667). After the move's end it changes only when a punch of the player's uses the arm. */
    {true, 0x09, "arm_flag", 0, {NULL, NULL}, false, false},
    /* Mega Man's and Roll's shield_flag (include/pl1c_def.h:55, include/pl1d_def.h:55), the Leaf Shield circling the
     * fighter, is 0 by tlocal_clear (pl1c_tlocal_init keeps only the item, src/s_pl1c.c:4607-4613). Only the Leaf
     * Shield's shl1c_04_set sets it (src/shl1c_04.c:29), from Weapon Activation's item_shield_move (src/s_pl1c.c:3639,
     * src/s_pl1d.c:3540); every other write puts it back to 0 (src/shl1c_04.c:170,176,182,205, src/s_pl1c.c:4596,
     * src/s_pl1d.c:4493). Read by the picked item of Special Weapon Change (pls1c_05_hit_ck, src/pls1c_05.c:382,393).
     * What would make it false: a Leaf Shield of an earlier Weapon Activation still circling when the move begins. */
    {true, 0x1c, "shield_flag", 0, {NULL, NULL}, false, false},
    {true, 0x1d, "shield_flag", 0, {NULL, NULL}, false, false},
    /* Sabretooth's PL2B_LOCAL_W.hbirdie_w (include/pl2b_def.h) is 0 by tlocal_clear (src/pl_sub.c). Only Hyper Birdie's
     * own claw writes it (shl2b_00_init and shl2b_00_move, src/shl2b_00.c), so a partner that has not acted on point still
     * has the 0. Read by shl2b_00_move as any claw leaves, Birdie's too, and by hbirdie_move (src/s_pl2b.c). What would
     * make it false: the claw of an earlier Hyper Birdie still out. */
    {true, 0x2b, "hbirdie_w", 0, {NULL, NULL}, false, false},
    {true, 0x2b, "hbirdie_w", 0, {NULL, NULL}, false, true},
    /* pl_w->wall_ng_timer and wall_wide_timer (include/pl_work.h:210,315, offsets 0x1f4 and 0x324) are 0 by
     * pl_work_init's memset( &act_st, 0, 0x238 ) (src/pl_sub.c, act_st at 0x1d0). The common code before the first
     * action only counts them down while above 0 (src/pl_main.c:271-272); every other common write is a tag or an
     * assist's change action (src/pl_main.c:1199-1658, src/pl_team.c:163-281, src/pl_tag.c:337-488), a hit (src/pl_dm.c:621,756) or a bounce
     * (src/pl_bounce.c:411), none of which the fighter on point meets before its first action; the characters that
     * set one do it in their own files, which the scan checks. Read by pl_wall_ck (src/pl_sub.c:1095-1096): a flier's
     * height under the still opponent (still_rival_wall_y, routine_run_float_eval.c). What would make it false: a tag,
     * a hit or a teleport of the fighter's within the last frames before the move. */
    {false, -1, "wall_ng_timer", 0, {NULL, NULL}, false, false},
    {false, -1, "wall_wide_timer", 0, {NULL, NULL}, false, false},
    /* Shuma-Gorath's pl_w->type, 0 at round start as in the first entry. by_hand: the scan takes pls2d_00's writes of
     * its own works (src/pls2d_00.c:61 ew->type = no, :277 sw->type = 4; started by the entrance, src/s_pl2d.c:1026)
     * for the fighter's. His own file writes the fighter's type only in Chaos Dimension's catch (chaos_catch_drop and
     * chaos_catch_appear, src/s_pl2d.c:1787,1801) and in the throw catch k_catch_init (src/s_pl2d.c:2478,2482), all
     * actions; the common code as in the first entry. Read by shl2d_02_move (src/shl2d_02.c:106 timer0 = 4 - type) when
     * a Mystic Smash lands from smash_fall. What would make it false: a Chaos Dimension catch or a throw before the
     * move, which leaves it 1 (or the stance's bit). */
    {false, 0x2d, "type", 0, {NULL, NULL}, true, false},
    /* Akuma's PL1E_LOCAL_W.zk_air and kj_tk_tm (include/pl1e_def.h:69,81) are 0 by tlocal_clear (src/pl_sub.c:408,
     * 433-436). by_hand: before the first action his command reader pl1e_com_ck (src/s_pl1e.c:121-125, pl1e_tbl's
     * command entry, run every frame) writes them, zk_air = 0 on the ground and kj_tk_tm counted down only while above
     * 0, which keeps both at 0. Every other write is in his moves: zankuu_end counts zk_air (src/s_pl1e.c:2131), the
     * j236LK jump cancel sets kj_tk_tm (src/s_pl1e.c:3125) and jtatsumaki_init clears it (src/s_pl1e.c:1987). Read by
     * zankuu_fall's callers (src/s_pl1e.c:2110,2132) and jtatsumaki_init (src/s_pl1e.c:1984). What would make it
     * false: Zankuu Hadoukens played out earlier in the same jump, or a j236LK jump cancel just before the move. */
    {true, 0x1e, "zk_air", 0, {NULL, NULL}, true, false},
    {true, 0x1e, "kj_tk_tm", 0, {NULL, NULL}, true, false},
    /* Anakaris's PL04_LOCAL_W.air_sp_cnt (include/pl04_def.h) is 0 by tlocal_clear (src/pl_sub.c). by_hand: before the
     * first action pl04_main (src/s_pl04.c, run every frame) writes 0 while he is on the ground, which keeps it at 0. The
     * only other write counts an air special as it starts (pl04_sp_atck, src/s_pl04.c), which also reads it. What would
     * make it false: an air special earlier in the same jump. */
    {true, 0x04, "air_sp_cnt", 0, {NULL, NULL}, true, false},
};

/* `->name = K ;` with K an integer constant, also at the end of a chain (`a->x = b->y = 0 ;`, src/pl_sub.c:480): the
 * write keeps a member whose round-start value is K at K, as elem_cnt's `elem = 0` (src/s_pl2f.c:373-376) and Strider's
 * entrance's `disp_flag = 1` (src/s_pl05.c:1089) do. at is the match's end, just past its `=`; *k gets K. */
static bool rr_round_const_write(const char *text, ptrdiff_t at, int64_t *k)
{
    PyReMatch *z;
    char *num;
    if (at < 2 || text[at - 1] != '=' || strchr("+-*/%&|^<>!=", text[at - 2])) return false;
    z = pyre_match(pyre_cached("\\s*(?:\\w+(?:\\s*(?:->|\\.)\\s*\\w+|\\s*\\[[^\\]]*\\])*\\s*=(?!=)\\s*)*"
                               "(-?(?:0[xX][0-9a-fA-F]+|[0-9]+))\\s*;",
                               0),
                   text, (size_t)at, PYRE_END);
    if (!z) return false;
    num = pyre_m_group(z, 1);
    *k = num ? (int64_t)strtoll(num, NULL, 0) : 0;
    free(num);
    pyre_match_free(z);
    return true;
}

/* The write at at (its `->`) goes through a plain `ew`: an effect routine's own work (every effect routine takes it as
 * ew, as shl37_01_0_ride( PLAYER_WORK *ew, PLAYER_WORK *pl_w ), src/shl37_01.c:239, and a character file names the
 * effects it puts out ew too, src/s_pl37.c), never the fighter. */
static bool rr_round_own_effect(const char *text, ptrdiff_t at)
{
    ptrdiff_t i = at;
    while (i > 0 && (text[i - 1] == ' ' || text[i - 1] == '\t')) i--;
    if (i < 2 || text[i - 1] != 'w' || text[i - 2] != 'e') return false;
    i -= 2;
    if (i > 0 && (text[i - 1] == '_' || text[i - 1] == '>' || text[i - 1] == '.' ||
                  (text[i - 1] >= '0' && text[i - 1] <= '9') || ((text[i - 1] | 0x20) >= 'a' && (text[i - 1] | 0x20) <= 'z')))
        return false;
    return true;
}

/* A name the regex's groups give (the first group that took part and is not empty): a write of a constant K
 * (rr_round_const_write) into consts as "name=K", any other write into out; a write to an effect's own work
 * (rr_round_own_effect) into neither. */
static void rr_round_add_writes(CalcSet *out, CalcSet *consts, const char *text)
{
    PyReIter *it = pyre_finditer(routine_run_foreign_write_re(), text, 0, PYRE_END);
    PyReMatch *mt;
    while ((mt = pyre_iter_next(it))) {
        for (int g = 1; g <= mt->ngroups; g++) {
            ptrdiff_t s = pyre_m_start(mt, g), e = pyre_m_end(mt, g);
            if (s >= 0 && e > s) {
                int64_t k;
                if (g != 2 && rr_round_own_effect(text, pyre_m_start(mt, 0))) break;
                if (g == 1 && rr_round_const_write(text, pyre_m_end(mt, 0), &k)) {
                    char buf[160];
                    snprintf(buf, sizeof buf, "%.*s=%lld", (int)(e - s), mt->subject + s, (long long)k);
                    calc_set_add(consts, calc_sym(buf));
                } else
                    calc_set_add(out, calc_sym_n(mt->subject + s, (size_t)(e - s)));
                break;
            }
        }
        pyre_match_free(mt);
    }
    pyre_iter_free(it);
}

/* The effect files of the character that text starts (plsXX_YY_set, shlXX_YY_set, with XX the character's id). */
static void rr_round_add_effects(CalcSet *stems, const char *text, int char_id)
{
    PyReIter *it = pyre_finditer(pyre_cached("\\b((?:pls|shl)([0-9a-f]{2})_[0-9a-f]{2})_set\\w*\\s*\\(", 0), text, 0,
                                 PYRE_END);
    PyReMatch *mt;
    while ((mt = pyre_iter_next(it))) {
        char *stem = pyre_m_group(mt, 1), *id = pyre_m_group(mt, 2);
        if (stem && id && strtol(id, NULL, 16) == char_id) calc_set_add(stems, calc_sym(stem));
        free(stem);
        free(id);
        pyre_match_free(mt);
    }
    pyre_iter_free(it);
}

static char *rr_round_read_src(const char *stem)
{
    char rel[64], *path, *raw, *out;
    snprintf(rel, sizeof rel, "src/%s.c", stem);
    path = util_path_join(calc_root(), rel);
    raw = util_read_text(path);
    free(path);
    if (!raw) return NULL;
    out = csrc_strip_comments(raw);
    free(raw);
    return out;
}

/* The member names written before the fighter's first action by the character's own code (see the top), or NULL when
 * that code cannot be read (then no entry is used); *consts gets "name=K" for each constant K it writes. Cached per
 * character for
 * the process. */
static const CalcSet *rr_round_written(const StrMap *funcs, CalcSym main, int char_id, const CalcSet **consts)
{
    static CalcSet *cache[256], *ccache[256];
    static bool done[256];
    char appear[32];
    CalcSet *out, *cst, *stems;
    if (char_id < 0 || char_id > 255) return NULL;
    *consts = ccache[char_id];
    if (done[char_id]) return cache[char_id];
    done[char_id] = true;
    snprintf(appear, sizeof appear, "pl%02x_appear", char_id);
    if (!main || !smap_get(funcs, appear, NULL) || !smap_get(funcs, main, NULL)) return NULL;
    out = calc_set_new();
    cst = calc_set_new();
    stems = calc_set_new();
    {
        const char *roots[2] = {appear, main};
        for (size_t r = 0; r < 2; r++) {
            CalcSet *reach = routine_run_reach_of(funcs, roots[r]);
            size_t it = 0;
            CalcSym n;
            while (calc_set_next(reach, &it, &n)) {
                SmapVal fv;
                char *text;
                if (!smap_get(funcs, n, &fv)) continue;
                text = csrc_func_text(fv.p);
                rr_round_add_writes(out, cst, text);
                rr_round_add_effects(stems, text, char_id);
                free(text);
            }
            calc_set_free(reach);
        }
    }
    {
        /* pl_char_init (src/pl_sub.c:493-555): the round-start effects. */
        char *sub = rr_round_read_src("pl_sub");
        const char *b = sub ? strstr(sub, "void pl_char_init(") : NULL;
        const char *e = b ? strstr(b, "\n}") : NULL;
        if (!b || !e) {
            free(sub);
            calc_set_free(stems);
            calc_set_free(out);
            calc_set_free(cst);
            return NULL;
        }
        char *body = util_xstrndup(b, (size_t)(e - b));
        rr_round_add_effects(stems, body, char_id);
        free(body);
        free(sub);
    }
    {
        size_t it = 0;
        CalcSym s;
        while (calc_set_next(stems, &it, &s)) {
            char *text = rr_round_read_src(s);
            if (!text) {
                calc_set_free(stems);
                calc_set_free(out);
                calc_set_free(cst);
                return NULL;
            }
            rr_round_add_writes(out, cst, text);
            free(text);
        }
    }
    calc_set_free(stems);
    cache[char_id] = out;
    ccache[char_id] = cst;
    *consts = cst;
    return out;
}

static void rr_round_set_cleanup(void *p) { calc_set_free(p); }

/* name is written with something other than value: any write but a constant, or a constant other than value. */
static bool rr_round_changes(const CalcSet *written, const CalcSet *consts, const char *name, int64_t value)
{
    size_t it = 0, len;
    CalcSym s;
    if (!name) return false;
    if (calc_set_has(written, calc_sym(name))) return true;
    len = strlen(name);
    while (calc_set_next(consts, &it, &s))
        if (!strncmp(s, name, len) && s[len] == '=' && strtoll(s + len + 1, NULL, 10) != value) return true;
    return false;
}

/* The entry is used for the run's character (see the head of this file). */
static bool rr_round_applies(const RrRoundEntry *e, const RrMachine *m, const CalcSet *written, const CalcSet *consts)
{
    if (e->assist != m->preview_assist || (e->char_id >= 0 && e->char_id != m->data->char_id)) return false;
    return e->by_hand || !(rr_round_changes(written, consts, e->name, e->value) ||
                           rr_round_changes(written, consts, e->also[0], e->value) ||
                           rr_round_changes(written, consts, e->also[1], e->value));
}

bool rr_round_kept(const RrMachine *m, bool local, const char *name, int64_t *value)
{
    const CalcSet *consts = NULL;
    const CalcSet *written = rr_round_written(m->funcs, m->main, m->data->char_id, &consts);
    if (!written) return false;
    for (size_t i = 0; i < sizeof rr_round_table / sizeof rr_round_table[0]; i++) {
        const RrRoundEntry *e = &rr_round_table[i];
        if (e->local != local || strcmp(e->name, name) || !rr_round_applies(e, m, written, consts)) continue;
        *value = e->value;
        return true;
    }
    return false;
}

void rr_round_start_setup(RrMachine *m)
{
    RrWork *f = m->fighter;
    CalcSet *foreign = NULL;
    const CalcSet *consts = NULL;
    const CalcSet *written = rr_round_written(m->funcs, m->main, m->data->char_id, &consts);
    if (!written) return;
    for (size_t i = 0; i < sizeof rr_round_table / sizeof rr_round_table[0]; i++) {
        const RrRoundEntry *e = &rr_round_table[i];
        CalcSym name = calc_sym(e->name);
        CalcVal held;
        if (!rr_round_applies(e, m, written, consts)) continue;
        /* A value the run was given (the catalog's recipe) or made unknown stays as it is. */
        if (e->local ? !calc_map_get(f->local, name, NULL)
                     : !(calc_map_get(f->fields, name, NULL) || calc_set_has(f->poisoned, name)))
            calc_map_set(e->local ? f->local : f->fields, name, calc_int(e->value));
        /* The fighter's foreign set (routine_run_foreign_lw_writes) says an effect file of the character may have
         * written the member. Before the move's first effect the only effects that ran are the round-start ones, which
         * rr_round_written has checked do not write it; rrx_refresh (routine_run_effects.c) recomputes the set from the
         * whole lexical one once the move starts an effect. Only for the round-start value itself. */
        if (e->local && f->foreign && calc_set_has(f->foreign, name) && !m->fx &&
            calc_map_get(f->local, name, &held) && held.kind == CV_INT && held.u.i == e->value) {
            if (!foreign) {
                foreign = calc_set_copy(f->foreign);
                calc_arena_on_free(m->arena, rr_round_set_cleanup, foreign);
            }
            calc_set_discard(foreign, name);
        }
    }
    if (foreign) f->foreign = foreign;
}