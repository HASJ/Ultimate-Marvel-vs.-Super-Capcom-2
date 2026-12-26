/* The mod's resets: one list of the mod's state and the function that clears it (src/pl_mod.c). Capcom's lifecycle
   functions call these in place of the statements they once held, so a new system is reset from one place, and this
   table answers whether all the mod's state is.

   The file defines functions only, no table and no static: the game's data lies in the order of the objects, so data
   in pl_mod.c would move all the data after it. State stays in its system's file and is cleared through a call.

   What is reset, where it lives, and the function that resets it (and from which Capcom function):

   - bounce_state[6] (src/pl_bounce.c): pl_bounce_reset_all, from pl_mod_round_reset (vs_round_init); the spent
     bounces of a combo by pl_bounce_combo_reset, from pl_mod_combo_reset (combo_reset), but not at the landing of
     Anakaris's doll.
   - pds_victims, pds_tech, pds_act_seq, pds_pool_owner, pds_pool_seq, pds_pool_sp and the pds_ctx_ statics
     (src/pl_pds.c): pl_pds_reset_all, from pl_mod_round_reset; a victim's slots and tech state by
     pl_pds_combo_reset, from pl_mod_combo_reset (the slots stay at the landing of Anakaris's doll); pds_act_seq steps by pl_pds_move_start, from pl_mod_move_start
     (act_st_set), which leaves a work with no fighter's number (work_no 6 and up) alone. env_test and the other env_ statics are caches of the environment, never reset.
   - The counter tag's statics (src/pl_tag.c): counter_tag_req, counter_tag_pos_req, counter_tag_used,
     counter_tag_out_pending, counter_tag_in_pos, counter_tag_from_left, counter_tag_left, counter_tag_freeze,
     counter_tag_freeze_len, counter_tag_freeze_invert, counter_tag_frozen_now, super_tag_old, counter_tag_wait,
     counter_tag_keys_held, counter_tag_keys_kept: pl_counter_tag_reset_all,
     from pl_mod_round_reset (vs_round_init) and pl_mod_match_reset (pl_work_clear).
   - The active tag's and the assist's statics (src/pl_tag.c): double_assist_pending, active_tag_req, active_tag_return,
     active_tag_out_pending, was_actively_tagged_out, active_tag_no_retag, active_tag_combo_assist_used,
     gold_tag_left, gold_tag_lost and hyper_flash_wait (the three also set anew by every action, pl_hyper_flash_move_start from pl_mod_move_start), and the
     request and wait fields above again: pl_tag_pre_fight_clear, from pl_mod_round_reset and every frame
     team_change_ck runs before the fight (vs_st below VS_FIGHT). It is the only reset of the active tag's statics.
   - pun_side[2], pun_act[6], pun_rec[6] and pun_msg[2] (src/pl_punish.c): pl_punish_reset_all, from pl_mod_round_reset. The action
     that showed an attack flag and its elapsed recovery (pun_act and pun_rec) also clear on pl_punish_move_start
     and when pl_punish_tick sees no phase. The rollback keeps them. Nothing in the fight reads them, so they are
     outside state_mod.c's checksum.
   - splat_act_seq[6] (src/pl_bounce.c): a counter compared only for equality; no reset is needed.
   - pl_list_top, pl_list_end, pl_list2_top, pl_list2_end (src/pl_team.c): Capcom's player lists, rebuilt every frame. The
     static `on` of the trace switches in the three files caches the environment, like env_ in src/pl_pds.c: never reset.
   - assist_extra_req and assist_saved_personal (src/pl_tag.c): the first is consumed and reset on use, the second is
     set when an assist is called and restored and cleared where the assist ends; a reset would lose a restore. No
     reset is needed.

   The mod's fields at the tail of PLAYER_WORK (include/pl_work.h, from hop_stop_cnt at 0x55d to the end at 0x5a4):
   - Every field from hop_stop_cnt to the end of the struct: one memset in pl_mod_fighter_init, from pl_work_set (round
     start, training restart, game start), so a leftover timer does not cross a restart. A tag or an assist does not run it.
   - hop_stop_cnt, hop_active: cleared at move starts, throws and hits (behaviour, not a reset, pinned by
     tools/c/tests/test_char_props.c); also cleared at fighter init by the memset above.
   - nml_used, rb_cmd: pl_mod_move_start, when the string of normals ends (act_st_set).
   - rb_pen, full_hits (0x581): pl_mod_combo_reset (combo_reset), on the fighter whose combo ends.
   - rb_no: set by pl_nml_atck_ck before it is read; no reset.
   - dash_slide, dash_slide_spd: cleared in pl_act_set for any act but crouch, crouching, stand-up and dash, before
     act_jmp[act] (inline: it must run there); dash_slide_acc is read only while dash_slide_spd is not 0.
   - entry_land, guard_prot_timer, pbgc_stun, pbgc_arm, pbgc_inv: set and counted down by their systems (src/pl_main.c,
     src/hit.c); cleared at fighter init by the memset above.
   - unfly_on, unfly_acc, unfly_up (src/pl_unfly.c): cleared by pl_unfly_main when the mode ends or the take-off is cut, and
     unfly_up by pl_unfly_rise when the flight begins; at fighter init by the memset above.
   - pds_pct, pds_step, pds_strip, pds_tick, pds_slot: pl_pds_combo_reset, from pl_mod_combo_reset.
   - snap_fall_on, snap_fall_cnt, snap_fall_key (0x599 to 0x59d): pl_pds_combo_reset, but not while the side's point is
     still on his way off the screen after a snapback (pds_snap_out).
   - floor_no (0x59e): written by every hit that finds the fighter off the floor (dm_data_set) and read only while he lies
     on it (pl_floor_catch_ck), so it needs no reset; cleared at fighter init by the memset above.
   - fwd_hk_cancel_used (Akuma, 0x5a2): pl_work_init (fighter init, also for the demo's direct calls) and combo_reset on
     the side that made the combo (inline, behind Capcom's early returns).
   - snap_no (0x5a3): pl_snapback_ck, before every snapback; read by dm_snap when the snapback hits. Cleared at fighter
     init by the memset above. */
#ifndef PL_MOD_H
#define PL_MOD_H

/* the round starts, or training restarts (vs_round_init) */
extern void pl_mod_round_reset( void );
/* the match starts (pl_work_clear) */
extern void pl_mod_match_reset( void );
/* a fighter is set up for the round (pl_work_set) */
extern void pl_mod_fighter_init( PLAYER_WORK *pl_w );
/* the combo on pl_w ends (combo_reset, before Capcom's early returns) */
extern void pl_mod_combo_reset( PLAYER_WORK *pl_w );
/* pl_w has just started the action act (act_st_set, after act_st and old_act_st are set) */
extern void pl_mod_move_start( PLAYER_WORK *pl_w, Uint8 act );
/* src/pl_tag.c: the counter tag's statics */
extern void pl_counter_tag_reset_all( void );
/* src/pl_tag.c: the tag statics of the teams, run every frame team_change_ck runs below VS_FIGHT */
extern void pl_tag_pre_fight_clear( void );

#endif
