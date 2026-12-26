# The Python editor tests that build a window, and their C checks

Stage 7.3 of `docs/superpowers/specs/2026-11-27-move-editor-c-port-plan.md`. Each case of `tools/move_editor/test_*.py` that
builds a window is listed with its C check, or marked **MISSING** with what is missing. The coverage rules are in
`docs/superpowers/specs/2026-11-26-move-editor-c-design.md`, "Which tests are ported" (the user's ruling of 2026-11-26).
Baseline `166f251` (`v0.6.24.89.2`). Found by reading the sources only: no Python was run.

## How the list was made

- Every `def test*` of every class in the 27 files `tools/move_editor/test_*.py` was read: 997 cases.
- A case builds a window when one of these creates `tk.Tk()` or a `Toplevel`: its own body (36 cases), a
  `setUp`/`setUpClass` of its class or of a base class (149 cases, for example `_AppCase` in `test_keyboard2.py` and
  `EditorCase` in `test_form_round_trip.py`), or a helper of its class (`_sakura_app` in `test_editor.py`, 5 cases).
  Total: **190 cases in 9 files**. These are the 9 files that import `tkinter`. None of the other 18 files creates a window,
  directly or through a helper they import. `test_move_tree_view.py` imports `tree_for` from `test_state_groups.py`, and
  `test_form_pages.py` and `test_form_palettes.py` import `test_editor_data`: none of these helpers builds a window.
- A C check is a function of `tools/c/editor/tests/*.c` or `tools/c/tests/*.c` that carries the Python method's name
  (house rule: a ported case keeps its name and names its class and file in a comment). Where the case is a block inside a
  larger function, the function that holds it is given. The anchors are C file and function names, not line numbers,
  because other work in this stage moves lines (Ion's `test_shell.c`). Each anchor was checked mechanically: the
  function exists in that file and carries the case's name, or the block's comment inside it names the case. Bare file names are in
  `tools/c/editor/tests/`; library suites are written with their `tools/c/tests/` path.
- Content: about 10 matches were compared with the Python by hand (setup, action and assertions), among them
  `test_09_cancel_options_and_overrides`, `test_15_unused_move_is_tagged`,
  `test_the_table_lists_every_row_of_the_page` and the note-tip block. All of them match. In `test_09`, the Python's first
  part (a cancel-rule save and reload in a temporary tree) is a data-layer check that lives in `tools/c/tests/test_c_data.c`
  (`c_data_save_cancel_rules`, lines 799-833), not in `test_app_cancel.c`.
- Behaviour review of the weak matches: a check that compares the string and hex literals of each Python case with its C
  function flagged 44 matches (25 after the gaps were filled, at under 50% of the literals). Each was compared with the
  Python by setup, action and assertions. The C often builds its values through helpers or table constants
  (`APP_WORKSPACE_TITLES`, `live_cells[0][4]` for `["C"]["blk"]`), so most low scores are wording only. Two needed a closer
  look (P1, P2 below). Seven C checks assert more than the Python (for example `test_escape_..._step_ten` also checks the undo
  depth, `test_29` runs the whole save instead of `_measure_after_save`). One replaces a Python-only mechanism with the C
  one (`test_a_failed_or_crashed_rebuild_reports_the_error`: a program that cannot start instead of a raised exception).
  The `test_key_actions.c` copies of the NavigationKeyTests run on a built sample tree; the real-character checks of the
  same cases are in `test_app_keys.c`, so these are full matches. The copies of `test_escape_closes_the_goto_box`,
  `test_tree_keys_select_fold_and_unfold` and `test_enter_in_the_tree_picks_the_move` were removed from
  `test_key_actions.c` (the `test_app_keys.c` ones assert the same on the real character: its Enter test counts the picks).
- Result: **176** ported as named functions (6 of them added in this stage for gaps G1-G4), **14** ported as commented
  blocks inside a larger function, **0 MISSING**. Total 190. One case runs on a different fixture (P2 below).

## `tools/move_editor/test_char_workspace.py` (17)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 69 | `CharacterWorkspaceTests.test_fields_show_ryus_values` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_fields_show_ryus_values` | Ported |
| 82 | `CharacterWorkspaceTests.test_groups_are_on_the_page` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_groups_are_on_the_page` | Ported |
| 88 | `CharacterWorkspaceTests.test_air_dash_columns_follow_the_family` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_air_dash_columns_follow_the_family` | Ported |
| 102 | `CharacterWorkspaceTests.test_own_routine_character_shows_constants_and_file_lines` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_own_routine_character_shows_constants_and_file_lines` | Ported |
| 114 | `CharacterWorkspaceTests.test_every_widget_has_a_tooltip_and_the_game_ones_say_read_by` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_every_widget_has_a_tooltip_and_the_game_ones_say_read_by` | Ported |
| 121 | `CharacterWorkspaceTests.test_shared_multipliers_are_read_only_with_a_note` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_shared_multipliers_are_read_only_with_a_note` | Ported |
| 128 | `CharacterWorkspaceTests.test_an_edit_stages_a_prop_op_and_counts_as_unsaved` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_an_edit_stages_a_prop_op_and_counts_as_unsaved` | Ported |
| 138 | `CharacterWorkspaceTests.test_super_hop_fields_stage_edits_and_refuse_out_of_range_values` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_super_hop_fields_stage_edits_and_refuse_out_of_range_values` | Ported |
| 151 | `CharacterWorkspaceTests.test_super_hop_steering_and_limits_show_values_and_support_undo` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_super_hop_steering_and_limits_show_values_and_support_undo` | Ported |
| 179 | `CharacterWorkspaceTests.test_the_same_value_stages_nothing` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_the_same_value_stages_nothing` | Ported |
| 183 | `CharacterWorkspaceTests.test_a_bad_value_turns_the_field_red_and_stages_nothing` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_a_bad_value_turns_the_field_red_and_stages_nothing` | Ported |
| 191 | `CharacterWorkspaceTests.test_escape_puts_the_old_value_back_and_shift_arrows_step_ten` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_escape_puts_the_old_value_back_and_shift_arrows_step_ten` | Ported |
| 204 | `CharacterWorkspaceTests.test_peak_and_air_time_follow_the_fields_as_typed` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_peak_and_air_time_follow_the_fields_as_typed` | Ported |
| 225 | `CharacterWorkspaceTests.test_an_edit_moves_the_peak_and_undo_puts_everything_back` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_an_edit_moves_the_peak_and_undo_puts_everything_back` | Ported |
| 243 | `CharacterWorkspaceTests.test_a_constant_edit_is_staged_on_its_line` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_a_constant_edit_is_staged_on_its_line` | Ported |
| 259 | `CharacterWorkspaceTests.test_save_writes_the_right_line_of_a_scratch_copy` | setUp/setUpClass (inherited) | `test_app_save.c` `test_save_writes_the_right_line_of_a_scratch_copy` | Ported |
| 283 | `CharacterWorkspaceTests.test_switching_character_asks_first_when_a_property_is_staged` | setUp/setUpClass (inherited) | `test_app_save.c` `test_switching_character_asks_first_when_a_property_is_staged`, `test_char_panel.c` `test_switching_character_asks_first_when_a_property_is_staged` | Ported |

## `tools/move_editor/test_editor.py` (38)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 220 | `MoveEditorVerificationTests.test_07_gui_smoke_and_hitbox_drag` | own body | `test_app_boxes.c` `test_07_gui_smoke_and_hitbox_drag` | Ported |
| 266 | `MoveEditorVerificationTests.test_08_strider_moves_sync_undo_discard` | own body | `test_app_hit_data.c` `test_08_strider_moves_sync_undo_discard`, `test_app_nav.c` `test_08_strider_moves_sync_undo_discard`, `test_app_test_game.c` `test_08_strider_moves_sync_undo_discard`, `test_app_undo.c` `test_08_strider_moves_sync_undo_discard` | Ported |
| 333 | `MoveEditorVerificationTests.test_09b_redirected_normal_shows_its_chain` | own body | `test_app_cancel.c` `test_09b_redirected_normal_shows_its_chain`, `test_app_nav.c` `test_09b_redirected_normal_shows_its_chain` | Ported |
| 347 | `MoveEditorVerificationTests.test_09_cancel_options_and_overrides` | own body | `test_app_cancel.c` `test_09_cancel_options_and_overrides` | Ported |
| 392 | `MoveEditorVerificationTests.test_10_timing_ignores_atk_flag_and_throw_box2` | own body | `test_app_dock.c` `test_10_timing_ignores_atk_flag_and_throw_box2` | Ported |
| 416 | `MoveEditorVerificationTests.test_11_invuln_on_timeline_and_summary` | own body | `test_app_dock.c` `test_11_invuln_on_timeline_and_summary` | Ported |
| 433 | `MoveEditorVerificationTests.test_12_throw_prox_box_is_labelled_and_not_active` | own body | `test_app_boxes.c` `test_12_throw_prox_box_is_labelled_and_not_active`, `test_app_dock.c` `test_12_throw_prox_box_is_labelled_and_not_active` | Ported |
| 460 | `MoveEditorVerificationTests.test_13_spawn_checkbox_toggles_bit_0x80_and_undoes` | own body | `test_app_dock.c` `test_13_spawn_checkbox_toggles_bit_0x80_and_undoes` | Ported |
| 501 | `MoveEditorVerificationTests.test_14_move_dropdown_groups_by_category_in_order` | own body | `test_app_nav.c` `test_14_move_dropdown_groups_by_category_in_order` | Ported |
| 530 | `MoveEditorVerificationTests.test_15_unused_move_is_tagged` | own body | `test_app_nav.c` `test_15_unused_move_is_tagged` | Ported |
| 549 | `MoveEditorVerificationTests.test_16_strider_followups_between_specials_and_hypers` | own body | `test_app_nav.c` `test_16_strider_followups_between_specials_and_hypers` | Ported |
| 567 | `MoveEditorVerificationTests.test_17_picking_a_move_opens_its_state_and_a_state_maps_back` | own body | `test_app_nav.c` `test_17_picking_a_move_opens_its_state_and_a_state_maps_back` | Ported |
| 605 | `MoveEditorVerificationTests.test_18_live_readout_matches_measured_then_edit_highlights_and_undo_clears` | own body | `test_app_dock.c` `test_18_live_readout_matches_measured_then_edit_highlights_and_undo_clears` | Ported |
| 652 | `MoveEditorVerificationTests.test_18b_live_readout_highlights_a_real_advantage_mismatch` | own body | `test_app_dock.c` `test_18b_live_readout_highlights_a_real_advantage_mismatch` | Ported |
| 675 | `MoveEditorVerificationTests.test_19_live_readout_assist_and_unmeasured` | own body | `test_app_dock.c` `test_19_live_readout_assist_and_unmeasured` | Ported |
| 717 | `MoveEditorVerificationTests.test_20_live_readout_follows_hit_data_and_bounce_edits` | own body | `test_move_workspace.c` `test_20_live_readout_follows_hit_data_and_bounce_edits` | Ported |
| 775 | `MoveEditorVerificationTests.test_22_staged_assist_edits_change_the_view_and_undo_redo` | own body | `test_app_assists.c` `test_22_staged_assist_edits_change_the_view_and_undo_redo` | Ported |
| 820 | `MoveEditorVerificationTests.test_23_refusal_text_is_shown_unchanged_and_stages_nothing` | own body | `test_app_assists.c` `test_23_refusal_text_is_shown_unchanged_and_stages_nothing` | Ported |
| 842 | `MoveEditorVerificationTests.test_24_counter_that_differs_is_its_own_value` | own body | `test_app_assists.c` `test_24_counter_that_differs_is_its_own_value` | Ported |
| 896 | `MoveEditorVerificationTests.test_26_app_writes_staged_ops_and_timer_spinbox_stages` | own body | `test_app_assists.c` `test_26_app_writes_staged_ops_and_timer_spinbox_stages`, `test_app_save.c` `test_26_app_writes_staged_ops_and_timer_spinbox_stages` | Ported |
| 936 | `MoveEditorVerificationTests.test_27_measure_button_runs_on_a_worker_thread_and_refreshes` | own body | `test_app_jobs.c` `test_27_measure_button_runs_on_a_worker_thread_and_refreshes` | Ported |
| 989 | `MoveEditorVerificationTests.test_27b_a_finished_measurement_still_counts_as_running_until_its_result_is_shown` | own body | `test_app_jobs.c` `test_27b_a_finished_measurement_still_counts_as_running_until_its_result_is_shown` | Ported |
| 1024 | `MoveEditorVerificationTests.test_28_measure_failure_is_shown_and_unsaved_edits_are_confirmed` | own body | `test_app_jobs.c` `test_28_measure_failure_is_shown_and_unsaved_edits_are_confirmed` | Ported |
| 1068 | `MoveEditorVerificationTests.test_29_update_on_save_measures_only_when_checked_and_rebuilt` | own body | `test_app_save.c` `test_29_update_on_save_measures_only_when_checked_and_rebuilt` | Ported |
| 1096 | `MoveEditorVerificationTests.test_30_test_in_game_shows_the_edited_page_and_restores_the_old_one` | own body | `test_app_test_game.c` `test_30_test_in_game_shows_the_edited_page_and_restores_the_old_one` | Ported |
| 1146 | `MoveEditorVerificationTests.test_34_test_in_game_page_shows_an_unsaved_rename_and_leaves_the_file_alone` | own body | `test_app_test_game.c` `test_34_test_in_game_page_shows_an_unsaved_rename_and_leaves_the_file_alone` | Ported |
| 1177 | `MoveEditorVerificationTests.test_31_test_in_game_launches_the_dreamcast_exe` | own body | `test_app_test_game.c` `test_31_test_in_game_launches_the_dreamcast_exe` | Ported |
| 1203 | `MoveEditorVerificationTests.test_32_movelist_page_panel_edits_undo_and_save` | own body | `test_app_movelist.c` `test_32_movelist_page_panel_edits_undo_and_save`, `test_app_save.c` `test_32_movelist_page_panel_edits_undo_and_save` | Ported |
| 1291 | `MoveEditorVerificationTests.test_33_unsaved_override_edits_count_as_unsaved` | own body | `test_app_movelist.c` `test_33_unsaved_override_edits_count_as_unsaved`, `test_app_nav.c` `test_33_unsaved_override_edits_count_as_unsaved`, `test_app_save.c` `test_33_unsaved_override_edits_count_as_unsaved` | Ported |
| 1308 | `MoveEditorVerificationTests.test_35_command_normal_selects_its_hit_data` | own body | `test_app_nav.c` `test_35_command_normal_selects_its_hit_data` | Ported |
| 1327 | `MoveEditorVerificationTests.test_38_form_selector_exists_only_for_characters_with_forms` | own body | `test_app_nav.c` `test_38_form_selector_exists_only_for_characters_with_forms` | Ported |
| 1347 | `MoveEditorVerificationTests.test_39_form_selector_changes_the_rendered_sprite` | own body | `test_app_canvas.c` `test_39_form_selector_changes_the_rendered_sprite` | Ported |
| 1393 | `MoveEditorVerificationTests.test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette` | helper `_sakura_app` | `test_app_canvas.c` `test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette`, `test_app_nav.c` `test_40_picking_a_dark_move_switches_the_form_selector_and_the_palette` | Ported |
| 1412 | `MoveEditorVerificationTests.test_41_picking_a_normal_move_switches_back_to_the_normal_form` | helper `_sakura_app` | `test_app_nav.c` `test_41_picking_a_normal_move_switches_back_to_the_normal_form` | Ported |
| 1420 | `MoveEditorVerificationTests.test_42_a_shared_move_leaves_the_form_where_it_is_and_a_manual_pick_still_works` | helper `_sakura_app` | `test_app_nav.c` `test_42_a_shared_move_leaves_the_form_where_it_is_and_a_manual_pick_still_works` | Ported |
| 1433 | `MoveEditorVerificationTests.test_43_a_character_without_forms_ignores_the_form_of_a_move` | own body | `test_app_nav.c` `test_set_form_palette_and_missing_widgets`, `test_editor_data.c` `test_other_characters_have_no_form` | Dropped: these cover it |
| 1455 | `MoveEditorVerificationTests.test_44_a_dark_catalog_move_from_other_switches_the_form` | helper `_sakura_app` | `test_app_nav.c` `test_44_a_dark_catalog_move_from_other_switches_the_form` | Ported |
| 1465 | `MoveEditorVerificationTests.test_45_a_catalog_move_from_other_without_a_form_leaves_the_selector` | helper `_sakura_app` | `test_app_nav.c` `test_45_a_catalog_move_from_other_without_a_form_leaves_the_selector` | Ported |

## `tools/move_editor/test_form_palettes.py` (2)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 156 | `ModeMovesTests.test_the_app_previews_a_mode_only_move_in_the_mode_palette` | own body | `test_app_forms.c` `test_the_app_previews_a_mode_only_move_in_the_mode_palette` | Ported (gap G1, this stage). Also picks each move through its move-tree row. |
| 235 | `MechaLariatTests.test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat` | own body | `test_app_forms.c` `test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat` | Ported (gap G2, this stage). Also picks each move through its move-tree row. |

## `tools/move_editor/test_form_round_trip.py` (15)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 69 | `HitRowFormTests.test_hit_row_survives_the_form_for_every_byte_value` | setUp/setUpClass (inherited) | `test_app_hit_data.c` `test_hit_row_survives_the_form_for_every_byte_value` | Ported |
| 83 | `HitRowFormTests.test_a_named_level_replaces_an_unknown_label` | setUp/setUpClass (inherited) | `test_app_hit_data.c` `test_a_named_level_replaces_an_unknown_label` | Ported |
| 95 | `HitRowFormTests.test_level_0x40_survives_save_and_reload` | setUp/setUpClass (inherited) | `tools/c/tests/test_form_round_trip.c` `test_level_0x40_survives_save_and_reload` | Ported (gap G3, this stage; no window needed) |
| 104 | `FrameAndBoxFormTests.test_frame_attack_byte_survives_the_form` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_frame_attack_byte_survives_the_form` | Ported |
| 112 | `FrameAndBoxFormTests.test_box_flag_words_survive_the_form` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_box_flag_words_survive_the_form` | Ported |
| 121 | `FrameAndBoxFormTests.test_the_throw_box_and_body3_controls_still_apply` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_the_throw_box_and_body3_controls_still_apply` | Ported |
| 132 | `FramePrioShadowTests.test_prio_and_shadow_show_and_apply` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_prio_and_shadow_show_and_apply` | Ported |
| 144 | `FramePrioShadowTests.test_prio_and_shadow_survive_the_form_for_every_byte_value` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_prio_and_shadow_survive_the_form_for_every_byte_value` | Ported |
| 154 | `FramePrioShadowTests.test_prio_and_shadow_survive_save_and_reload` | setUp/setUpClass (inherited) | `tools/c/tests/test_form_round_trip.c` `test_prio_and_shadow_survive_save_and_reload` | Ported (gap G3, this stage; no window needed) |
| 177 | `LiftTests.test_lift_word_survives_the_form_and_edits_apply` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_lift_word_survives_the_form_and_edits_apply` | Ported |
| 194 | `LiftTests.test_the_note_follows_the_frame` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_the_note_follows_the_frame` | Ported |
| 201 | `LiftTests.test_lift_edit_undoes_and_clones_a_shared_row` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_lift_edit_undoes_and_clones_a_shared_row` | Ported |
| 219 | `LiftTests.test_lift_number_waits_for_the_box` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_lift_number_waits_for_the_box` | Ported |
| 244 | `LiftTests.test_lift_spinbox_calls_the_waiting_handler` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_lift_spinbox_calls_the_waiting_handler` | Ported |
| 272 | `LiftTests.test_lift_word_survives_save_and_reload` | setUp/setUpClass (inherited) | `tools/c/tests/test_form_round_trip.c` `test_lift_word_survives_save_and_reload` | Ported (gap G3, this stage; no window needed) |

## `tools/move_editor/test_keyboard2.py` (60)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 68 | `KeyTableTests.test_every_key_has_a_handler_a_binding_and_a_menu_entry` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_every_key_has_a_handler_a_binding_and_a_menu_entry`, `tools/c/tests/test_keymap.c` `test_every_key_has_a_handler_a_binding_and_a_menu_entry` | Ported |
| 79 | `KeyTableTests.test_menus_show_every_accelerator` | setUp/setUpClass (inherited) | `test_shell.c` `test_menus_show_every_accelerator` | Ported |
| 95 | `KeyTableTests.test_menu_entries_run_their_commands` | setUp/setUpClass (inherited) | `test_shell.c` `test_menu_entries_run_their_commands` | Ported |
| 103 | `KeyTableTests.test_seq_text_reads_like_a_person_writes_it` | setUp/setUpClass (inherited) | `tools/c/tests/test_keymap.c` `test_seq_text_reads_like_a_person_writes_it` | Ported |
| 110 | `KeyTableTests.test_a_key_with_a_control_held_never_reaches_a_plain_canvas_key` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_a_key_with_a_control_held_never_reaches_a_plain_canvas_key` | Ported |
| 118 | `KeyTableTests.test_plain_canvas_keys_are_not_global` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_plain_canvas_keys_are_not_global`, `test_move_workspace.c` `test_plain_canvas_keys_are_not_global` | Ported |
| 124 | `NavigationKeyTests.test_ctrl_1_to_5_select_the_workspaces` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_1_to_5_select_the_workspaces`, `test_key_actions.c` `test_ctrl_1_to_5_select_the_workspaces` | Ported |
| 132 | `NavigationKeyTests.test_ctrl_1_to_5_work_inside_a_text_field` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_1_to_5_work_inside_a_text_field` | Ported |
| 138 | `NavigationKeyTests.test_ctrl_tab_cycles_the_inspector_tabs_both_ways` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_ctrl_tab_cycles_the_inspector_tabs_both_ways` | Ported |
| 153 | `NavigationKeyTests.test_ctrl_tab_is_bound_on_the_classes_that_use_it_themselves` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_tab_is_bound_on_the_classes_that_use_it_themselves` | Ported |
| 159 | `NavigationKeyTests.test_ctrl_f_shows_the_move_workspace_and_focuses_the_search` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_f_shows_the_move_workspace_and_focuses_the_search`, `test_key_actions.c` `test_ctrl_f_shows_the_move_workspace_and_focuses_the_search` | Ported |
| 168 | `NavigationKeyTests.test_ctrl_f_also_works_with_focus_in_a_field` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_f_also_works_with_focus_in_a_field` | Ported |
| 171 | `NavigationKeyTests.test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row`, `test_key_actions.c` `test_ctrl_p_opens_the_goto_box_and_enter_selects_a_row` | Ported |
| 190 | `NavigationKeyTests.test_the_goto_box_lists_moves_animations_and_hit_rows` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_the_goto_box_lists_moves_animations_and_hit_rows`, `test_key_actions.c` `test_the_goto_box_lists_moves_animations_and_hit_rows` | Ported |
| 207 | `NavigationKeyTests.test_goto_with_a_search_active_clears_it_to_find_the_row` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_goto_with_a_search_active_clears_it_to_find_the_row` | Ported |
| 218 | `NavigationKeyTests.test_escape_closes_the_goto_box` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_escape_closes_the_goto_box` | Ported |
| 225 | `NavigationKeyTests.test_tree_keys_select_fold_and_unfold` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_tree_keys_select_fold_and_unfold` | Ported |
| 244 | `NavigationKeyTests.test_enter_in_the_tree_picks_the_move` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_enter_in_the_tree_picks_the_move` | Ported |
| 270 | `FrameCommandKeyTests.test_ctrl_d_duplicates_and_ctrl_delete_removes_the_frame` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_ctrl_d_duplicates_and_ctrl_delete_removes_the_frame` | Ported |
| 281 | `FrameCommandKeyTests.test_ctrl_d_and_ctrl_delete_leave_a_text_field_alone` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_ctrl_d_and_ctrl_delete_leave_a_text_field_alone` | Ported |
| 288 | `FrameCommandKeyTests.test_ctrl_r_reloads_the_character` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_r_reloads_the_character`, `test_app_save.c` `test_ctrl_r_reloads_the_character` | Ported |
| 294 | `FrameCommandKeyTests.test_ctrl_r_asks_before_it_throws_edits_away` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_r_asks_before_it_throws_edits_away`, `test_app_save.c` `test_ctrl_r_asks_before_it_throws_edits_away` | Ported |
| 305 | `FrameCommandKeyTests.test_ctrl_m_measures_and_ctrl_b_rebuilds` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_m_measures_and_ctrl_b_rebuilds` | Ported |
| 349 | `BoxKeyTests.test_tab_and_shift_tab_cycle_the_boxes_of_the_frame` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_tab_and_shift_tab_cycle_the_boxes_of_the_frame` | Ported |
| 365 | `BoxKeyTests.test_arrows_move_the_box_one_unit_in_the_screen_direction` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_arrows_move_the_box_one_unit_in_the_screen_direction` | Ported |
| 380 | `BoxKeyTests.test_shift_arrows_move_eight_units` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_shift_arrows_move_eight_units` | Ported |
| 387 | `BoxKeyTests.test_the_pushbox_moves_with_the_inverted_y` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_the_pushbox_moves_with_the_inverted_y` | Ported |
| 394 | `BoxKeyTests.test_alt_arrows_resize_by_half_width_and_half_height` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_alt_arrows_resize_by_half_width_and_half_height` | Ported |
| 409 | `BoxKeyTests.test_a_box_cannot_be_resized_below_one` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_a_box_cannot_be_resized_below_one` | Ported |
| 418 | `BoxKeyTests.test_a_burst_of_arrow_presses_is_one_undo_step` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_a_burst_of_arrow_presses_is_one_undo_step` | Ported |
| 431 | `BoxKeyTests.test_a_different_kind_of_edit_or_a_pause_starts_a_new_undo_step` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_a_different_kind_of_edit_or_a_pause_starts_a_new_undo_step` | Ported |
| 440 | `BoxKeyTests.test_arrow_keys_mark_the_character_unsaved` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_arrow_keys_mark_the_character_unsaved` | Ported |
| 448 | `BoxKeyTests.test_arrows_clone_a_shared_box_like_a_drag_does` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_arrows_clone_a_shared_box_like_a_drag_does` | Ported |
| 464 | `BoxKeyTests.test_delete_removes_the_selected_box_and_undo_brings_it_back` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_delete_removes_the_selected_box_and_undo_brings_it_back` | Ported |
| 475 | `BoxKeyTests.test_delete_on_the_pushbox_or_an_empty_slot_changes_nothing` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_delete_on_the_pushbox_or_an_empty_slot_changes_nothing` | Ported |
| 490 | `BoxKeyTests.test_insert_adds_a_box_in_an_empty_slot_and_undo_removes_it` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_insert_adds_a_box_in_an_empty_slot_and_undo_removes_it` | Ported |
| 502 | `BoxKeyTests.test_number_keys_toggle_the_layers_in_the_layer_bar_order` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_number_keys_toggle_the_layers_in_the_layer_bar_order` | Ported |
| 513 | `BoxKeyTests.test_plus_and_minus_zoom_within_the_spinbox_range` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_plus_and_minus_zoom_within_the_spinbox_range` | Ported |
| 533 | `BoxKeyTests.test_box_keys_do_nothing_without_a_character` | setUp/setUpClass (inherited) | `test_app_boxes.c` `test_box_keys_do_nothing_without_a_character` | Ported |
| 544 | `HelpSheetTests.test_the_sheet_is_generated_from_the_key_table` | setUp/setUpClass (inherited) | `tools/c/tests/test_keymap.c` `test_the_sheet_is_generated_from_the_key_table` | Ported |
| 555 | `HelpSheetTests.test_f1_opens_a_window_listing_every_key_by_group` | setUp/setUpClass (inherited) | `test_key_actions.c` `test_f1_opens_a_window_listing_every_key_by_group` | Ported |
| 574 | `HelpSheetTests.test_f1_works_from_inside_a_text_field` | setUp/setUpClass (inherited) | — | Ported inline: `test_app_keys.c` block in `test_stage_6_keys_and_nofield_rules` (`app_press_key(app, "F1", ent_search, 0)`). |
| 580 | `TooltipHintTests.test_tooltips_end_with_their_key` | setUp/setUpClass (inherited) | `test_key_actions.c` `test_tooltips_end_with_their_key`, `test_move_workspace.c` `test_tooltips_end_with_their_key` | Ported |
| 680 | `RememberedStateTests.test_a_fresh_editor_remembers_nothing_and_writes_nothing` | setUp/setUpClass (inherited) | `test_shell.c` `test_a_fresh_editor_remembers_nothing_and_writes_nothing` | Ported |
| 685 | `RememberedStateTests.test_state_round_trips_through_the_editor` | setUp/setUpClass (inherited) | `test_move_workspace.c` `test_state_round_trips_through_the_editor`, `test_shell.c` `test_state_round_trips_through_the_editor` | Ported |
| 728 | `RememberedStateTests.test_a_damaged_state_file_leaves_the_editor_as_it_is` | setUp/setUpClass (inherited) | `test_shell.c` `test_a_damaged_state_file_leaves_the_editor_as_it_is` | Ported |
| 735 | `RememberedStateTests.test_a_remembered_window_larger_than_the_screen_is_fitted` | setUp/setUpClass (inherited) | `test_shell.c` `test_a_remembered_window_larger_than_the_screen_is_fitted` | Ported |
| 742 | `RememberedStateTests.test_the_window_geometry_parser_reads_negative_positions` | setUp/setUpClass (inherited) | `test_shell.c` `test_the_window_geometry_parser_reads_negative_positions` | Ported |
| 770 | `CloseTests.test_close_with_nothing_unsaved_does_not_ask` | setUp/setUpClass (inherited) | `test_app_save.c` `test_close_with_nothing_unsaved_does_not_ask` | Ported |
| 778 | `CloseTests.test_cancel_keeps_the_editor_open_and_changes_nothing` | setUp/setUpClass (inherited) | `test_app_save.c` `test_cancel_keeps_the_editor_open_and_changes_nothing` | Ported |
| 793 | `CloseTests.test_yes_saves_then_closes` | setUp/setUpClass (inherited) | `test_app_save.c` `test_yes_saves_then_closes` | Ported |
| 803 | `CloseTests.test_no_closes_without_saving` | setUp/setUpClass (inherited) | `test_app_save.c` `test_no_closes_without_saving` | Ported |
| 811 | `CloseTests.test_unsaved_source_edits_and_overrides_are_also_asked_about` | setUp/setUpClass (inherited) | `test_app_save.c` `test_unsaved_source_edits_and_overrides_are_also_asked_about` | Ported |
| 819 | `CloseTests.test_a_running_measurement_or_rebuild_asks_first_and_no_keeps_the_editor` | setUp/setUpClass (inherited) | `test_app_save.c` `test_a_running_measurement_or_rebuild_asks_first_and_no_keeps_the_editor` | Ported |
| 832 | `CloseTests.test_the_close_button_and_quit_run_the_same_handler` | setUp/setUpClass (inherited) | `test_app_save.c` `test_the_close_button_and_quit_run_the_same_handler` | Ported |
| 879 | `BackgroundCommandTests.test_rebuild_runs_in_the_background_and_the_window_stays_live` | setUp/setUpClass (inherited) | `test_app_jobs.c` `test_rebuild_runs_in_the_background_and_the_window_stays_live` | Ported |
| 905 | `BackgroundCommandTests.test_a_finished_rebuild_still_counts_as_running_until_its_result_is_shown` | setUp/setUpClass (inherited) | `test_app_jobs.c` `test_a_finished_rebuild_still_counts_as_running_until_its_result_is_shown` | Ported |
| 923 | `BackgroundCommandTests.test_a_failed_or_crashed_rebuild_reports_the_error` | setUp/setUpClass (inherited) | `test_app_jobs.c` `test_a_failed_or_crashed_rebuild_reports_the_error` | Ported. The C has no exception to raise: the crash case is a build program that cannot start (same dialog and state checks) |
| 937 | `BackgroundCommandTests.test_measure_and_rebuild_do_not_run_together` | setUp/setUpClass (inherited) | `test_app_jobs.c` `test_measure_and_rebuild_do_not_run_together` | Ported |
| 952 | `BackgroundCommandTests.test_measure_shows_progress_and_elapsed_time_in_the_status_bar` | setUp/setUpClass (inherited) | `test_app_jobs.c` `test_measure_shows_progress_and_elapsed_time_in_the_status_bar` | Ported |

## `tools/move_editor/test_layout_shell.py` (13)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 50 | `LayoutShellTests.test_five_workspaces` | setUp/setUpClass (inherited) | `test_shell.c` `test_five_workspaces` | Ported |
| 55 | `LayoutShellTests.test_menus_hold_the_toolbar_commands` | setUp/setUpClass (inherited) | `test_shell.c` `test_the_menus_as_app_py_builds_them` | Ported (its own copy was cut: this one checks the same menus and more) |
| 61 | `LayoutShellTests.test_picking_a_tree_item_selects_that_state` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_picking_a_tree_item_selects_that_state` | Ported |
| 75 | `LayoutShellTests.test_tree_search_narrows` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_tree_search_narrows` | Ported |
| 88 | `LayoutShellTests.test_theme_switches_both_ways` | setUp/setUpClass (inherited) | `test_move_workspace.c` `test_theme_switches_both_ways` | Ported |
| 129 | `LayoutShellTests.test_tab_order_of_each_pane_follows_reading_order` | setUp/setUpClass (inherited) | `test_move_workspace.c` `test_tab_order_of_each_pane_follows_reading_order` | Ported |
| 167 | `LayoutShellTests.test_f6_cycles_the_four_panes` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_f6_cycles_the_four_panes` | Ported |
| 182 | `LayoutShellTests.test_frame_field_applies_on_focus_loss` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_frame_field_applies_on_focus_loss` | Ported |
| 196 | `LayoutShellTests.test_unusable_frame_value_turns_the_field_red` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_unusable_frame_value_turns_the_field_red` | Ported |
| 215 | `LayoutShellTests.test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo`, `test_app_movelist.c` `test_ctrl_z_in_the_traits_box_does_not_run_the_editors_undo` | Ported |
| 229 | `LayoutShellTests.test_playback_keys_move_the_frame` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_playback_keys_move_the_frame` | Ported |
| 247 | `LayoutShellTests.test_playback_keys_leave_a_number_field_alone` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_playback_keys_leave_a_number_field_alone` | Ported |
| 255 | `LayoutShellTests.test_bracket_keys_step_the_state` | setUp/setUpClass (inherited) | `test_app_keys.c` `test_bracket_keys_step_the_state` | Ported |

## `tools/move_editor/test_move_tree_view.py` (14)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 28 | `MoveTreeViewRowTests.test_a_noted_item_shows_its_note_after_the_raw_name` | setUp/setUpClass (inherited) | `test_move_tree_view.c` `test_a_noted_item_shows_its_note_after_the_raw_name` | Ported with a fixture substitution (P2): a sample-tree item with a note instead of a real 1F "Throws" item |
| 36 | `MoveTreeViewRowTests.test_an_item_without_a_note_shows_only_its_raw_name` | setUp/setUpClass (inherited) | `test_move_tree_view.c` `test_an_item_without_a_note_shows_only_its_raw_name` | Ported |
| 76 | `MoveTreeViewNoteTipTests.test_hovering_a_noted_row_gives_the_whole_note` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 81 | `MoveTreeViewNoteTipTests.test_hovering_a_row_without_a_note_gives_none` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 87 | `MoveTreeViewNoteTipTests.test_an_entry_row_gives_none` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 92 | `MoveTreeViewNoteTipTests.test_moving_to_another_noted_row_updates_the_text` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 99 | `MoveTreeViewNoteTipTests.test_the_tip_shows_the_note_after_the_delay` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 108 | `MoveTreeViewNoteTipTests.test_the_tip_uses_the_theme_tip_colours` | setUp/setUpClass (inherited) | `test_tooltip.c` `test_a_tip_shows_after_its_delay_under_the_widget` | Cut as a copy: this one covers it |
| 122 | `MoveTreeViewNoteTipTests.test_leaving_the_tree_hides_the_tip` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 130 | `MoveTreeViewNoteTipTests.test_the_mouse_wheel_hides_the_tip` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 138 | `MoveTreeViewNoteTipTests.test_a_scroll_of_the_tree_hides_the_tip_and_still_drives_the_scrollbar` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 147 | `MoveTreeViewNoteTipTests.test_a_noted_row_replaces_the_widget_wide_tip` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |
| 170 | `MoveTreeViewNoteTipTests.test_the_note_stays_in_the_raw_column` | setUp/setUpClass (inherited) | `test_move_tree_view.c` `test_a_noted_item_shows_its_note_after_the_raw_name` | Cut as a copy: this one covers it |
| 174 | `MoveTreeViewNoteTipTests.test_hovering_does_not_change_the_selection` | setUp/setUpClass (inherited) | `test_move_tree_view.c` block in `run_note_tip_tests` | Ported inline (a commented block) |

## `tools/move_editor/test_polish14.py` (26)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 44 | `Polish14Tests.test_char_columns_follow_the_width` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_char_columns_follow_the_width` | Ported |
| 59 | `Polish14Tests.test_char_groups_reflow_to_one_two_or_three_columns` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_char_groups_reflow_to_one_two_or_three_columns` | Ported |
| 71 | `Polish14Tests.test_char_groups_are_created_in_reading_order` | setUp/setUpClass (inherited) | `test_char_panel.c` `test_char_groups_are_created_in_reading_order` | Ported |
| 82 | `Polish14Tests.test_frame_groups_fold_by_click_enter_and_space` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_frame_groups_fold_by_click_enter_and_space` | Ported |
| 103 | `Polish14Tests.test_folded_groups_are_remembered` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_folded_groups_are_remembered`, `test_move_workspace.c` `test_folded_groups_are_remembered` | Ported |
| 120 | `Polish14Tests.test_clean_state_drops_bad_folded_values` | setUp/setUpClass (inherited) | `tools/c/tests/test_session.c` `test_clean_state_drops_bad_folded_values` | Ported |
| 130 | `Polish14Tests.test_a_move_with_versions_has_version_rows_that_select_them` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_a_move_with_versions_has_version_rows_that_select_them` | Ported |
| 144 | `Polish14Tests.test_a_hit_row_of_the_tree_selects_that_row` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_a_hit_row_of_the_tree_selects_that_row` | Ported |
| 154 | `Polish14Tests.test_the_hit_row_box_reaches_a_row_the_tree_does_not_list` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_the_hit_row_box_reaches_a_row_the_tree_does_not_list` | Ported |
| 169 | `Polish14Tests.test_search_matches_version_and_hit_rows` | setUp/setUpClass (inherited) | `test_app_tree.c` `test_search_matches_version_and_hit_rows` | Ported |
| 188 | `Polish14Tests.test_the_table_lists_every_row_of_the_page` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_the_table_lists_every_row_of_the_page` | Ported |
| 197 | `Polish14Tests.test_picking_a_table_row_selects_the_move_and_the_selection_follows` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_picking_a_table_row_selects_the_move_and_the_selection_follows` | Ported |
| 210 | `Polish14Tests.test_editing_a_cell_goes_through_the_override_and_undo_path` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_editing_a_cell_goes_through_the_override_and_undo_path` | Ported |
| 233 | `Polish14Tests.test_esc_cancels_and_an_unchanged_cell_makes_no_undo_step` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_esc_cancels_and_an_unchanged_cell_makes_no_undo_step` | Ported |
| 253 | `Polish14Tests.test_enter_on_a_row_opens_the_editor_and_a_cell_without_a_place_is_refused` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_enter_on_a_row_opens_the_editor_and_a_cell_without_a_place_is_refused` | Ported |
| 268 | `Polish14Tests.test_traits_stay_on_the_left_of_the_table` | setUp/setUpClass (inherited) | `test_app_movelist.c` `test_traits_stay_on_the_left_of_the_table` | Ported |
| 294 | `Polish14Tests.test_undo_and_redo_keep_the_selected_box_and_frame` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_undo_and_redo_keep_the_selected_box_and_frame` | Ported |
| 315 | `Polish14Tests.test_inspector_has_three_merged_tabs_with_every_old_section` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_inspector_has_three_merged_tabs_with_every_old_section` | Ported |
| 327 | `Polish14Tests.test_inspector_cells_reflow_by_width` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_inspector_cells_reflow_by_width` | Ported |
| 344 | `Polish14Tests.test_inspector_cells_are_made_in_reading_order` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_inspector_cells_are_made_in_reading_order` | Ported |
| 348 | `Polish14Tests.test_old_inspector_tab_names_map_to_the_merged_tabs` | setUp/setUpClass (inherited) | `test_move_workspace.c` `test_old_inspector_tab_names_map_to_the_merged_tabs`, `tools/c/tests/test_session.c` `test_old_inspector_tab_names_map_to_the_merged_tabs` | Ported |
| 364 | `Polish14Tests.test_ctrl_tab_cycles_the_three_tabs` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_ctrl_tab_cycles_the_three_tabs` | Ported |
| 375 | `Polish14Tests.test_wrap_rows_puts_items_side_by_side_only_while_they_fit` | setUp/setUpClass (inherited) | — | Ported inline: `test_col_flow.c` block in `suite_col_flow`. It checks the same cases on other widths: all fit in one row, two rows, one item per row, an item wider than the row alone, empty input. Only the row count is checked for the wide item. |
| 384 | `Polish14Tests.test_frame_field_groups_wrap_with_the_width_and_keep_reading_order` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_frame_field_groups_wrap_with_the_width_and_keep_reading_order` | Ported |
| 409 | `Polish14Tests.test_folding_groups_lets_more_fit_on_a_row` | setUp/setUpClass (inherited) | `test_app_dock.c` `test_folding_groups_lets_more_fit_on_a_row` | Ported |
| 430 | `Polish14Tests.test_inspector_column_width_follows_the_content` | setUp/setUpClass (inherited) | `test_app_inspector.c` `test_inspector_column_width_follows_the_content` | Ported |

## `tools/move_editor/test_tooltips.py` (5)

| Line | Case | Window from | C check | Status |
|---|---|---|---|---|
| 92 | `TooltipCoverageTests.test_every_widget_has_a_tooltip` | setUp/setUpClass (inherited) | `test_key_actions.c` `test_every_widget_has_a_tooltip` | Ported. Completed in this stage: the walk runs on the editor as opened (Ryu) and after loading each of 1C, 22 and 0B on the shared editor (P1) |
| 98 | `TooltipCoverageTests.test_the_named_fields_are_covered_on_label_and_input` | setUp/setUpClass (inherited) | `test_app_tooltips.c` `test_the_named_fields_are_covered_on_label_and_input` | Ported (gap G4, this stage) |
| 132 | `TooltipCoverageTests.test_assist_rows_and_timer_rows_get_tips_when_rebuilt` | setUp/setUpClass (inherited) | `test_app_assists.c` `test_assist_rows_and_timer_rows_get_tips_when_rebuilt` | Ported |
| 145 | `TooltipCoverageTests.test_a_widget_that_is_not_listed_is_reported` | setUp/setUpClass (inherited) | `test_key_actions.c` `test_a_widget_that_is_not_listed_is_reported` | Ported |
| 192 | `TooltipTextTests.test_apply_tooltips_never_replaces_an_existing_tip` | own body | `test_tooltip.c` `test_apply_tooltips_never_replaces_an_existing_tip` | Ported |

## Gaps: filled in this stage

- **G1** `ModeMovesTests.test_the_app_previews_a_mode_only_move_in_the_mode_palette` (`test_form_palettes.py:156`):
  `tools/c/editor/tests/test_app_forms.c`. The characters `01`, `14`, `22` and `37` are loaded read only on a withdrawn root.
  Each mode-only move is picked twice. First through the Move model, as the Python does (`cb_move` has no widget in either
  editor, `app.py:457`): `app_pick_editor_move`, or the `move_dd` row of kind `other` with `cb_move current` +
  `app_on_move_selected`. Then through its entry row in the move tree (`move_tree_view_pick`, what Enter and a double-click
  run). After each pick it checks `form_idx`, the visible Form combobox's `current` and its text, and the selected move.
  The stale "not ported" line in the header comment of `tools/c/tests/test_form_palettes.c` now points here.
- **G2** `MechaLariatTests.test_the_editor_picks_the_mecha_palette_for_the_mecha_lariat` (`test_form_palettes.py:235`):
  `test_app_forms.c`. Zangief `01`: `sp_lariat@mecha` and `sp_qlariat@mecha` are picked through their `move_dd` rows and
  their tree rows, with the same checks as G1.
- **G3** the three `*_survive_save_and_reload` cases (`test_form_round_trip.py:95, 154, 272`):
  `tools/c/tests/test_form_round_trip.c`. Ryu `00` is loaded from the repo and edited in memory. It is saved with the four
  `c_data_save_*_c` functions into a new tree for each run, `test_tmp()/test_form_round_trip/<case>-<pid>-<time>-<counter>`
  (made with `_mkdir`, which fails on an existing one), which holds copies of `include/pl00_def.h` and
  `src/s_pl00.c`, and loaded back from there. Each saver must return a path inside that tree that exists. Each case checks the edited field and that the compiled bytes are equal
  before and after. The repo is not written.
- **G4** `TooltipCoverageTests.test_the_named_fields_are_covered_on_label_and_input` (`test_tooltips.py:98`):
  `tools/c/editor/tests/test_app_tooltips.c`. Ryu `00` is loaded and the whole widget tree walked. There is one check per
  label (20): a widget with that text has a tooltip. There is one check per variable (16): an entry, spinbox or combobox
  is bound to it. Each bound input gets its own tooltip check.

## Weak matches the review settled

- **P1** `TooltipCoverageTests.test_every_widget_has_a_tooltip` (`test_tooltips.py`), C `test_key_actions.c`
  `test_every_widget_has_a_tooltip`. The C walked only the editor with no character loaded. The Python loads each of
  `CHARS = (0x00, 0x1C, 0x22, 0x0B)` into a new editor and walks it. Completed in this stage (Sensor's approval of
  2026-11-28): the C walks the shared editor as app_new leaves it (Ryu: the old "empty editor" was the same, since
  app_new loads 00) and after loading each of 1C, 22 and 0B, with a check that it loads and one that no widget lacks a
  tooltip. No tooltip is missing.
- **P2** `MoveTreeViewRowTests.test_a_noted_item_shows_its_note_after_the_raw_name` (`test_move_tree_view.py`), C
  `test_move_tree_view.c` `test_a_noted_item_shows_its_note_after_the_raw_name`. The Python takes a noted item of the real
  `1F` "Throws" folder. The C checks the same display rule (the raw column starts with the raw name and contains the
  note) on a sample-tree item with a note. The exact formatted output is also checked in the same suite. This is a
  documented fixture substitution (Sensor's ruling of 2026-11-28), with no second copy of the case.

## Outside 7.3: cases that use the editor without a window

These cases build no window, so they are outside this list. They are noted here so that the boundary is visible.

- Cases in the same files and classes that build no window (parser and data cases): in `test_editor.py`, 8 cases of
  `MoveEditorVerificationTests` (`test_01`-`test_06`, `test_21`, `test_25`) and 5 cases of `OverrideEditTests`; in
  `test_form_palettes.py`, the 4 cases of `EngineFormulaTests`, 2 of the 3 cases of `ModeMovesTests` and 3 of the 4 cases
  of `MechaLariatTests`; in `test_keyboard2.py`, the 8 cases of `SessionTests`; in `test_tooltips.py`, the 5 cases of
  `TooltipTextTests`.
- `MoveEditorApp` methods called on a stand-in instead of a window: `test_frame_data.py` `EditorFrameDurationTests` (2 cases,
  `MoveEditorApp.__new__`; C: `test_app_dock.c` `test_preview_uses_runtime_zero_and_hold_durations` and `test_playback_skips_zero_duration_rows`), and `test_catalog_forms.py`
  `EditorStanceTests.test_the_app_callers` (a `MagicMock` app; C: `test_app_dock.c` `test_the_app_callers`, `test_app_nav.c` `test_35_command_normal_selects_its_hit_data`,
  `test_app_assists.c` `test_the_app_callers`).
