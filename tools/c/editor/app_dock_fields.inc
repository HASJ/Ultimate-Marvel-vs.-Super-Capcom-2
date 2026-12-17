/* The fields of the dock (stage 4: app_dock.c, app_dock_strip.c, app_dock_frame.c and app_dock_play.c), inside struct
 * App (app.h): the player, the timelines, the frame fields and the live readout, app.py:1751-1883, 2716-2853,
 * 2927-3383, 5672-5686. All const char * paths are owned by the Tkc;
 * tip_flag1_jump and frame_flow are owned by their Tk widgets (freed on <Destroy>). */

    const char *timeline;       /* the frame timeline canvas (app.py:1784) */
    int64_t timeline_drawn_w;   /* the width Tk reported when the strip was last drawn */
    const char *timeline_scroll; /* the strip's horizontal scrollbar, shown only while the blocks are wider than the canvas */
    const char *move_timeline_parent; /* the "Move Timeline" tab of the Move Property Summary notebook (app_inspector.c); app_build_dock fills it */
    const char *summary_nb;     /* the notebook of the Move Property Summary box: Summary, Move Timeline */
    const char *btn_play;       /* Play / Pause button (app.py:1763) */
    const char *chk_fr_spawn;   /* "spawn 0x80" checkbutton (app.py:1833) */
    const char *btn_flag1_jump; /* "flag1 -> atck" jump button (app.py:1826) */
    ToolTip *tip_flag1_jump;    /* dynamic tooltip of btn_flag1_jump (app.py:1828) */
    WrapFlow *frame_flow;       /* WrapFlow of frame-field FoldGroups (app.py:1794) */
    const char *move_states_bar; /* Move Timeline chained-state button bar (app.py:1879) */
    const char *btn_preview_move;
    const char *preview_duration_label;
    unsigned preview_throw_button; /* explicitly picked ordinary ground throw; 0 = none */
    int64_t preview_throw_no;
    struct AppMovePreview *move_preview; /* owned by app_move_preview.c */
    /* The dummy's distance D of the "Preview whole move" window, kept for the editor session (every move): set by dragging
     * the dummy, restored to the game's default by "Reset distance"; unset until then. */
    bool preview_dummy_distance_set;
    float preview_dummy_distance;
    const char *live_cells[2][5]; /* live_cells["C"|"M"][APP_LIVE_COLS[i]] (app.py:1865-1871) */
    const char *live_measured_label; /* the status line under the grid (var_live_measured): in the warning colour while live_outcome_diff */
    bool live_outcome_diff;       /* the measured outcome against an opponent in the air or lying down is not what the data gives */

    /* Fixed callback contexts for dock buttons (owned by App, no per-refresh heap allocation). */
    struct AppDockSpeedCb {
        struct App *app;
        const char *val;
    } dock_speed_cbs[5];
    struct AppDockScaleCb {
        struct App *app;
        double mult;
        int delta;
    } dock_scale_cbs[4];
    struct AppDockStateCb {
        struct App *app;
        int64_t group;
        int64_t anim;
    } dock_state_cbs[14];

    /* Strip Selection (app_strip_sel_*): a range of the strip's blocks beside the cursor, from strip_sel_anchor (the
     * block of the last plain click, bracket click or reset) to strip_sel_end. It belongs to the strip it was made on,
     * named by strip_sel_sig_*: the character's data, its id, the strip's first declaration and its frame count; on any
     * other strip the range is the cursor's block alone. */
    int64_t strip_sel_anchor, strip_sel_end;
    const void *strip_sel_sig_data, *strip_sel_sig_seq;
    size_t strip_sel_sig_n;
    int strip_sel_sig_char;
    const char *strip_menu; /* the strip's right-click menu (app_strip_context) */
    /* Copy Boxes: the FrameBox row the cursor frame named and the character it was copied from (inside the editor, not
     * the system clipboard); boxes_copied false: nothing copied yet. */
    bool boxes_copied;
    int boxes_copy_char;
    int64_t boxes_copy_box;
    bool strip_scrubbing; /* the left button went down on the blocks and is still held: the cursor follows the pointer */
