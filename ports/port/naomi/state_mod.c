/* state_mod.c  What the mod keeps and checks that state_min.c's list does not say (naomi_state.c). By hand: state_min.c
   was made once, from traces of the upstream game, and is not changed. This text follows that list's and is part of
   the build id (state_mode_id), so builds with different supplements refuse each other.
   Two verbs, each naming a whole variable by "KIND:MODULE:NAME#RANK": the text port/tools/state_syms.py hashes (FNV-1a
   32) into the variable's id, KIND b (bss) or d (data), MODULE the object file's base name, RANK 0 unless a module has
   two of the name (their order in the program's data). The names are in ports/build/gen/dc/state_syms.txt.
     mod skip TEXT   never kept: a buffer the game rewrites in full before it reads it
     mod sum TEXT    kept and part of the checksum, whole
   A line that names nothing in the build, or a variable the list already names, fails the start with its text in the
   log. A bss variable no line names is kept without a checksum (the list's rule); a .data one is kept by the undo
   log and not summed. tools/c/cmd/state_list_check.c checks this file against the build's names.
   Never list a variable that one side may write and the other not: a trace's edge detector (pl_main atk_on, pl_sub
   seq, the hop and guard traces) or an environment's cache (env_*, a function's static on), whose value follows an
   MVC2_* switch: the match would stop on a false desync when only one peer traces. */

#include "naomi_state.h"

const char state_mod_text[] =
    /* rewritten in full before they are read, so not kept. The label's keys go with its picture: a key restored
       without the picture could match one drawn later. */
    "mod skip b:dm0c_menu:dm0c_netplay_texels#0\n"
    "mod skip b:sel_label:sel_label_texels#0\n"
    "mod skip b:sel_label:sel_label_key#0\n"
    "mod skip b:sel_label:sel_label_loaded#0\n"
    "mod skip b:sel_label:sel_title_made#0\n"
    /* the select screen's six character files (8.65 MB): not kept, and the tag of which file each holds goes with it, so
       that sel_preview_set (src/select.c) loads the file again when a rollback has put back a type the buffer no longer
       holds. Both are written by that code alone */
    "mod skip b:select:sel_preview_buf#0\n"
    "mod skip b:select:sel_preview_held#0\n"
    /* the training stage's dome as it is drawn past the ceiling: copied and moved whole at each drawing */
    "mod skip b:training_dome:dome_obj#0\n"
    /* how each side's cursor moves over the select screen: the session's, the same on both peers */
    "mod sum b:sel_look:sel_look#0\n"
    "mod sum b:sel_look:sel_look_kept#0\n"

    /* the mod's gameplay statics, which play decides and the peers must agree on. pds_victims holds a token made from
       a pointer (pl_pds.c): it is equal on both peers only because the checksum makes the pointers alike (same_word).
       pds_act_seq and splat_act_seq count the actions each fighter has started. The select screen's assist labels used to
       step them (sel_assist_move, sel_label.c: its question of a character's code starts an act) as the labels were drawn,
       and a frame run again is not drawn (state_resim_nodraw); its work has no fighter's number now */
    "mod sum b:pl_pds:pds_victims#0\n"
    "mod sum b:pl_pds:pds_act_seq#0\n"
    "mod sum b:pl_pds:pds_pool_seq#0\n"
    "mod sum b:pl_pds:pds_pool_sp#0\n"
    "mod sum b:pl_pds:pds_pool_owner#0\n"
    "mod sum b:pl_pds:pds_tech#0\n"
    "mod sum b:pl_pds:pds_ctx_owner#0\n"
    "mod sum b:pl_pds:pds_ctx_kind#0\n"
    "mod sum b:pl_pds:pds_ctx_work_idx#0\n"
    "mod sum b:pl_bounce:bounce_state#0\n"
    "mod sum b:pl_bounce:splat_act_seq#0\n"
    /* the counter tag, the tag and the assist (pl_tag.c) */
    "mod sum b:pl_tag:counter_tag_req#0\n"
    "mod sum b:pl_tag:counter_tag_pos_req#0\n"
    "mod sum b:pl_tag:counter_tag_used#0\n"
    "mod sum b:pl_tag:counter_tag_out_pending#0\n"
    "mod sum b:pl_tag:counter_tag_in_pos#0\n"
    "mod sum b:pl_tag:counter_tag_from_left#0\n"
    "mod sum b:pl_tag:counter_tag_left#0\n"
    "mod sum b:pl_tag:counter_tag_freeze#0\n"
    "mod sum b:pl_tag:counter_tag_freeze_len#0\n"
    "mod sum b:pl_tag:counter_tag_freeze_invert#0\n"
    "mod sum b:pl_tag:counter_tag_frozen_now#0\n"
    "mod sum b:pl_tag:super_tag_old#0\n"
    "mod sum b:pl_tag:counter_tag_wait#0\n"
    "mod sum b:pl_tag:counter_tag_keys_held#0\n"
    "mod sum b:pl_tag:counter_tag_keys_kept#0\n"
    "mod sum b:pl_tag:active_tag_req#0\n"
    "mod sum b:pl_tag:active_tag_return#0\n"
    "mod sum b:pl_tag:hyper_flash_wait#0\n"
    "mod sum b:pl_tag:gold_tag_left#0\n"
    "mod sum b:pl_tag:gold_tag_lost#0\n"
    "mod sum b:pl_tag:active_tag_out_pending#0\n"
    "mod sum b:pl_tag:active_tag_no_retag#0\n"
    "mod sum b:pl_tag:active_tag_combo_assist_used#0\n"
    "mod sum b:pl_tag:double_assist_pending#0\n"
    "mod sum b:pl_tag:was_actively_tagged_out#0\n"
    "mod sum d:pl_tag:assist_extra_req#0\n"
    "mod sum d:pl_tag:assist_saved_personal#0\n"
    "mod sum b:pl_sub:host_ext_new#0\n"
    "mod sum b:pl_sub:host_ext_last#0\n"
    "mod sum b:pl_sub:host_ext_now#0\n"
    "mod sum b:pl_com:assist_dir_latched#0\n"
    "mod sum b:pl_main:nml_atck_frames#0\n"
    /* the versus menu after a fight (vs_menu.c): written only from the players' inputs and the fight's own state */
    "mod sum b:vs_menu:menu_cur#0\n"
    "mod sum b:vs_menu:menu_answer#0\n"
    "mod sum b:vs_menu:menu_wait#0\n"
    "mod sum b:vs_menu:vs_rematch#0\n";
