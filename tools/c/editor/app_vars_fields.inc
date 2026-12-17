/* The fields of app_vars.c (stage 3, Task 3.4), inside struct App (app.h): the state MoveEditorApp.__init__ sets
 * (app.py:345-448, with _init_key_state of key_actions.py:31-35), the Tk variables of _init_vars (472-622) and the
 * choice models of 452-459. app_vars_init sets every one; app_vars_free frees what they own.
 *
 * "owned": app_vars_free frees it; "into X": points at data X owns. A value of a type a later section defines is that
 * section's to free in its free hook, which app_free runs before app_vars_free (which then frees the container). A
 * section that replaces an owned value frees the old one. */

    /* ---- the model (345-356) ---- */
    int palette_idx;
    int form_idx;                     /* index into pl_dat_form_labels(char_id); 0 is the normal form */
    CharSourceData *char_data;        /* owned (c_data_free, then free); NULL: none */
    McCatalog *char_catalog;          /* owned (move_catalog_catalog_free); NULL: none */
    PlDatArchive *pl_archive;         /* owned (pl_dat_close, then free); NULL: none */
    BounceVec bounce_rules;           /* parse_bounce_rules(repo_root) */
    CancelVec cancel_rules;           /* parse_cancel_rules(repo_root) */
    RbeatVec rbeat_rules;             /* parse_rbeat_rules(repo_root): reverse beat override rows */
    int64_t rbeat_default;            /* the character's reverse-beat percent on the ground, -1 if missing */
    int64_t rbeat_default_air[2];     /* ... in a normal jump and in a super jump */
    ChainOffVec chain_off_rules;      /* parse_chain_off_rules(repo_root): characters with their chains off */
    NmlFromVec from_rules;            /* parse_nml_from_rules(repo_root): "from" limits of the normal cancels */
    NmlNormalVec from_normals;        /* nml_cancels_normals of from_normals_char (owned), for the from-limit controls */
    int64_t from_normals_char;        /* the character from_normals is for, -1: none */
    StrMap chain_tables;              /* name -> IntVec * (c_data_parse_chain_tables): owned */
    AppPlainRedirects plain_redirect; /* owned */
    IntVec atck_gauge_tbl;            /* parse_atck_gauge_tbl(repo_root)[0] */

    /* ---- the selection (358-387) ---- */
    SgActs filtered_actions;           /* the selectable rows of the Action / State list, in order; into char_data */
    SgActionRows action_rows;          /* _action_rows: every row of it, the move headers included; owned */
    SgLinks state_links;               /* _state_links: the ternary-target links; owned */
    const ActionEntry *current_action; /* the state under the cursor: into char_data->actions; NULL: none */
    CharSequence *current_seq;         /* the state under the cursor: into char_data->sequences; NULL: none */
    SgRefVec strip_states;             /* the (group, anim) refs of the strip, in order (app_rebuild_strip); empty: the current state alone */
    unsigned strip_branch;             /* the branch of a split tree entry the strip shows (SG_BRANCH_GROUND or SG_BRANCH_AIR); 0: none or not chosen */
    const McMove *current_move;        /* into char_catalog; NULL: none */
    EdMoves editor_moves;              /* the Move dropdown's moves (the movelist page's); owned */
    TkcTimer *live_after_id;           /* _live_after_id: the live readout's debounce timer; NULL: none */
    SrcStage *src_stage;               /* owned (src_stage_close, then free); NULL: none */
    PyJson *overrides;                 /* the working copy of move_overrides/char_XX.json, an object; owned */
    PyJson *overrides_saved;           /* _overrides_saved: the copy last read or written, an object; owned */
    StrMap ov_vars;                    /* name -> Tk variable name (a const char * of the Tkc) */
    StrMap ov_flags;                   /* name -> Tk variable name (a const char * of the Tkc) */
    StrMap ov_widgets;                 /* name -> widget path (a const char * of the Tkc) */
    bool ov_loading;                   /* _ov_loading: the panel is being filled (its events are not edits) */
    StrMap assist_widgets;             /* slot -> StrMap * (name -> Tk variable name): the maps are owned */
    StrMap timer_vars;                 /* macro -> Tk variable name (a const char * of the Tkc) */
    StrMap src_after;                  /* _src_after: key -> a pending apply timer, app_assists.c's values */
    GenRow *live_c;                    /* owned (gen_row_free, then free); NULL: none, or an assist */
    const GenMeasured *live_m;         /* into editor_data_load_measured's result; NULL: none */
    bool live_diff[5];                 /* the set live_diff: live_diff[i] holds APP_LIVE_COLS[i] */
    const EdMove *current_editor_move; /* into editor_moves; NULL: none */
    AppMoveDdRows move_dd;             /* _move_dd */
    char *current_version_key;         /* owned; "*" */
    int64_t current_frame_idx;
    int64_t current_tick_in_frame;
    int64_t current_atck_no;
    bool no_active_hit_data;

    /* ---- dirty flags, undo and redo (389-400) ---- */
    bool dirty_data;
    bool dirty_src_c;
    AppEditedWhiffs edited_whiffs; /* owned */
    bool bounce_dirty;
    bool cancel_dirty;
    bool rbeat_dirty;
    bool chain_dirty;
    bool from_dirty;
    bool normal_whiff_dirty;
    AppSnapshots undo_stack;           /* owned (app_snapshot_free) */
    AppSnapshots redo_stack;           /* owned (app_snapshot_free) */
    EditorSnapshot *saved_baseline;    /* owned (app_snapshot_free); NULL: none */
    EditorSnapshot *drag_pre_snapshot; /* _drag_pre_snapshot: owned (app_snapshot_free); NULL: none */
    bool drag_moved;

    /* ---- Test in Game and Measure & Update Movelist (401-408) ---- */
    ProcChild *test_proc;                    /* _test_proc: owned (proc_close, then free); NULL: none */
    struct AppTestBackup *test_backup;       /* _test_backup: app_test_game.c's; NULL: none */
    EdMlBackup *test_ml_backup;              /* _test_ml_backup: owned (editor_data_backup_free, then free); NULL */
    struct AppMeasureThread *measure_thread; /* _measure_thread: app_jobs.c's; NULL: none */
    bool measure_pending;
    struct AppMeasureQueue *measure_queue;   /* _measure_queue: app_jobs.c's; NULL until it makes one */
    int measure_char;

    /* ---- playback (410-414) ---- */
    bool is_playing;
    TkcTimer *play_after_id; /* _play_after_id; NULL: none */
    double tick_accum;
    double last_play_time;

    /* ---- the canvas and the hitbox editing (416-427) ---- */
    StrMap sprite_cache;           /* key -> image: app_canvas.c's values (app_clear_sprite_cache) */
    double origin_px_x;            /* 280.0 */
    double origin_px_y;            /* 380.0 */
    const char *selected_box_slot; /* an APP_BOX_SLOT_ORDER string; "atck_box" */
    int selected_push_stance;      /* 0 Stand, 1 Crouch, 2 Air, 3 Down */
    AppBoxRects box_screen_rects;  /* owned */
    const char *drag_mode;         /* _drag_mode: a static string ("move", "n", ...); NULL: none */
    double drag_start_px[2];
    double drag_orig_dots[4]; /* (left, top, right, bottom) */
    double drag_pan_origin[2];
    bool drag_cloned_done;
    AppBoxClone drag_clone; /* what the drag in progress cloned, for the status line at its release */

    /* ---- the rest of __init__ (431-448); theme, state_path and the menus are the shell's ---- */
    AppScrollers scrollers; /* _scrollers: each owned by its widget */
    StrMap fields;          /* widget path -> AppField * (owned by the widget) */
    StrMap key_handlers;    /* _key_handlers: key id -> SmapVal.i, an index into app_keys.c's table */
    /* _init_key_state (key_actions.py:31-35); goto_win and help_win are the shell's */
    const char *key_ctx_keysym; /* _key_ctx[0]: the keysym of the key running a command, "" for none (borrowed) */
    unsigned key_ctx_state;     /* _key_ctx[1] */
    AppBoxBurst box_burst;      /* _box_burst */
    StrMap saved_sashes;        /* _saved_sashes: name -> SmapVal.i */
    bool refreshing_hit_row;
    StrMap folded_groups;                    /* _folded_groups: a set (the values are unused) */
    StrMap frame_groups;                     /* name -> FoldGroup * (owned by its widget) */
    struct AppRebuildThread *rebuild_thread; /* _rebuild_thread: app_jobs.c's; NULL: none */
    bool rebuild_pending;
    struct AppRebuildQueue *rebuild_queue;   /* _rebuild_queue: app_jobs.c's; NULL until it makes one */
    double bg_t0;
    StrMap em_by_key;            /* _em_by_key: key -> const EdMove *, into editor_moves */
    StrMap cat_by_key;           /* _cat_by_key: key -> const McMove *, into char_catalog */
    char *tree_prefer;           /* _tree_prefer: owned; NULL: None */
    char *live_default_bg;       /* _live_default_bg: the theme's field_bg at app_new; owned */
    BackupGitManager backup_mgr; /* BackupManager(repo_root); GitManager is the backup_git_* functions on repo_root */

    /* ---- the Tk variables of _init_vars (472-621) ---- */
    const char *var_char, *var_palette, *var_form, *var_category, *var_action, *var_move, *var_version;
    const char *var_sync_action_hit, *var_update_ml, *var_atck, *var_hit_row, *var_move_timing, *var_move_notes;
    const char *var_live_props, *var_live_measured, *var_live_recipe;
    /* viewer options */
    const char *var_zoom, *var_aspect_43, *var_face_right, *var_show_traj, *var_show_range, *var_clone_shared;
    const char *var_show_layer[8]; /* the dict var_show_layer, by the index of APP_BOX_SLOT_ORDER */
    /* playback options */
    const char *var_loop, *var_speed, *var_frame_status, *var_timing_summary;
    /* the frame inspector */
    const char *var_fr_ctr, *var_fr_spr, *var_fr_box, *var_fr_atk, *var_fr_ate, *var_fr_ng, *var_fr_flag1, *var_fr_se;
    const char *var_fr_zoom, *var_fr_prio, *var_fr_shadow, *var_fr_prm, *var_fr_type, *var_fr_spawn, *var_flag1_text;
    const char *var_fr_flag2, *var_fr_rival;
    /* the hitbox inspector */
    const char *var_hb_slot, *var_hb_slot_disp, *var_hb_slot_note, *var_hb_id, *var_hb_x, *var_hb_w, *var_hb_y;
    const char *var_hb_h, *var_hb_throw_bit, *var_hb_body3_type, *var_hb_lift_on, *var_hb_lift, *var_hb_lift_note;
    const char *var_hb_push_stance, *var_hb_share_info;
    /* move properties: HIT_DATA, bounce and whiff */
    const char *var_hd_comment, *var_hd_summary, *var_hd_damage, *var_hd_chip_info, *var_hd_special, *var_hd_hyper;
    const char *var_hd_cls40, *var_hd_cls80;
    const char *var_hd_no_chip, *var_hd_no_weight, *var_hd_no_scale, *var_hd_no_combo, *var_hd_no_ko;
    const char *var_hd_black_combo, *var_hd_aerial_fin;
    const char *var_hd_shc, *var_hd_shc_nogauge, *var_hd_meter_info;
    const char *var_whiff_normal[4]; /* the list var_whiff_normal: one per atck_gauge_tbl[:4] item */
    size_t n_whiff_normal;           /* len(var_whiff_normal): min(4, atck_gauge_tbl.n) */
    const char *var_whiff_sp_amt, *var_whiff_sp_label;
    const char *var_hd_guard, *var_hd_strength, *var_hd_k_low, *var_hd_k_back_max, *var_hd_element;
    const char *var_hd_hit_stop, *var_hd_guard_time, *var_hd_guard_time_eff, *var_hd_sandbag_time;
    const char *var_hd_sleep_time, *var_hd_catch_ng, *var_hd_piyo, *var_hd_hit_cnt, *var_hd_jug, *var_hd_abyss_jug;
    const char *var_hd_kd_preset, *var_hd_dm_no, *var_hd_dm_desc, *var_hd_fly_screen, *var_hd_no_vec, *var_hd_no_zu,
        *var_hd_pull;
    const char *var_hd_power, *var_hd_vector, *var_hd_physics_detail;
    /* bounce */
    const char *var_bounce_prop, *var_bounce_need_air, *var_bounce_no_fly, *var_bounce_height;
    /* "Against an Airborne Opponent" (air_hit_rules, src/rules/air_hit_rules.h): the version on show, then its fields */
    const char *var_hd_audit; /* the readout of "Also Decided Outside This Hit Row" */
    const char *var_air_level, *var_air_on, *var_air_down, *var_air_launch, *var_air_vector, *var_air_power;
    /* "Against a Grounded Opponent" (ground_hit_rules, src/rules/ground_hit_rules.h): the same */
    const char *var_ground_level, *var_ground_on, *var_ground_down, *var_ground_launch, *var_ground_vector,
        *var_ground_power;
    /* cancel options */
    const char *var_cancel_status, *var_cancel_jump, *var_cancel_special, *var_cancel_hyper, *var_cancel_separate;
    const char *chk_cancel_separate;
    const char *var_rbeat_default, *var_rbeat_on, *var_rbeat_pct, *var_rbeat_status; /* reverse beat (Gauge, Cancels & Other) */
    const char *var_chains_on;                     /* chains on or off (Gauge, Cancels & Other) */
    const char *var_from_status, *var_from_src, *cmb_from_src; /* "from" limits of the selected normal */
    char *cancel_separate_move_key; /* Explicit opt-in while this move is selected. */
    /* presentation and AI */
    const char *var_hd_mark, *var_hd_se, *var_hd_score, *var_hd_range, *var_hd_cpu_ans, *var_hd_rbox1, *var_hd_rbox2;
    const char *var_hd_unk13, *var_hd_unk15, *var_hd_unk1a0, *var_hd_unk1a1;
    const char *var_status, *var_theme;
    bool suppress_callbacks; /* _suppress_callbacks */
#include "app_pds_fields.inc"

    /* ---- the choice models (452-459): the lists behind the Category / Action / Move / version / hit choices ---- */
    ChoiceModel cb_cat, cb_action, cb_move, cb_version, cb_atck;
