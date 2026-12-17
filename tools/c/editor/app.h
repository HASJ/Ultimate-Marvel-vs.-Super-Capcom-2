/* The move editor's App (tools/move_editor/app.py's MoveEditorApp): one flat struct and the functions its sections call
 * across files.
 *
 * The shell (app_shell.c) is the main window with its menus, toolbar, status bar and six workspaces, the light and
 * dark theme, and the state remembered between runs. It builds the four Move panes and binds their shortcuts before
 * loading a character. Theme changes recolour the Move widgets and refresh the live readout, timeline and drawing.
 * The shell applies every remembered key, including the inspector tab and folded groups, so state_kept is empty.
 * Closing goes through app_on_close (app_save.c), which asks about unsaved edits and running jobs, saves the state
 * and stops playback before destroying the root. The shell calls the builders of the other five workspaces. Every
 * menu entry, toolbar button and key calls its section's function, through app_cannot.c's app_cmd_* where the command
 * needs the Move workspace or a selection (a command that cannot act says why and offers the way).
 *
 * The other sections each have one C file (the port plan's table) and declare their fields in their own
 * app_<section>_fields.inc (char_panel_fields.inc for char_panel.c), included inside struct App below. The state of
 * __init__ and the variables of _init_vars are app_vars_fields.inc, set by app_vars_init. Every section has a free
 * hook, app_<section>_free, which app_free runs (the stage 6 sections first, stage 3 last), then app_vars_free.
 *
 * Where the C differs from the Python:
 *   - _on_theme catches Tk errors from the three Move workspace refreshes with a local util_die hook;
 *   - toolbar and status bar tooltips, tooltips_apply and key_add_hints run during app_new; Help > Keyboard
 *     Shortcuts opens key_help;
 *   - app_new sets the character box and the status bar to the character it opens with (00 for app_new, the
 *     argument of app_new_with_char, the start-up's own choice for app_run_gui) before it loads that character
 *     (app_load_char), so both name a character when the load cannot run; a character that cannot be read is
 *     replaced by the remembered one (a failed --char only) and then by 00, with the first failure's message left as
 *     the status; so the start-up loads one character, or more when it cannot be read; it also gives the calculator
 *     its root (calc_root_set(repo_root)), which the Python's modules find by themselves;
 *   - with no move tree, the snapshot's tree_search is "" and a restored one is skipped;
 *   - the menubar is made with -tearoff 0: tk.Menu(root) has no tear-off entry under the Tk 9 the Python editor runs
 *     on, while Tk 8.6 adds one at index 0 by default, which would move every entry of the menubar by one;
 *   - a remembered zoomed window is zoomed at once only when the root is in the normal state: a withdrawn or iconic
 *     root (the tests, a hidden or minimised start) would be shown by "wm state . zoomed" (it waits: see below);
 *   - app_find_repo_root tries the folder three above the program's folder (tools/c/build/move_editor.exe gives the
 *     repository) where the Python tries the folder two above app.py's;
 *   - the window of the state: while the root has not been mapped since app_new, or a remembered zoomed still
 *     waits, app_state_snapshot writes the "window" app_restore_state last applied (as cleaned) unchanged, and no
 *     "window" when none was; after a <Map> of the root it reads Tk as app.py does. A remembered zoomed that the root
 *     could not take (withdrawn or iconic) is applied at the first <Map> of the root in the normal state. So a start
 *     that is never shown, or a minimised one closed from the taskbar, leaves the remembered window as it was;
 *   - a die inside app_save_state (the snapshot or the write) is caught and gives false, as app.py's
 *     "except Exception"; what that save had allocated is lost;
 *   - app_run_gui honours the show command its parent gave (GetStartupInfoW), read before Tk starts: SW_HIDE keeps
 *     the window withdrawn, SW_SHOWMINIMIZED, SW_MINIMIZE and SW_SHOWMINNOACTIVE iconify it before it is first
 *     mapped, anything else shows it as run_gui does. A hidden start reads the state and never writes it
 *     (state_path is NULL after the restore);
 *   - with no stderr handle (started from a console without a redirection), the error lines of app_run_gui and a die
 *     before the main loop attach to the parent's console first (app_attach_console);
 *   - a Tk variable is "::mv::<the attribute without var_>" ("::mv::char", "::mv::hd_damage"); the two dicts and the
 *     list of _init_vars are arrays: var_show_layer[i] is "::mv::show_layer_<APP_BOX_SLOT_ORDER[i]>" and
 *     var_whiff_normal[i] "::mv::whiff_normal_<i>" (Python's have tkinter's PY_VAR names, so no tooltip finds them;
 *     tooltips_apply finds none for these names either).
 *
 * Ownership: the const char * fields of App (widget paths and variable names, plus goto_/help_ window paths and
 * variable names while open) and the menu of app_menu_entry belong to the Tkc and live until tkc_free; tips belongs to
 * App. Each .inc says what its fields own; a value of a type a section defines (an incomplete struct below) is freed
 * by that section's free hook. */
#ifndef MVC2EDITOR_APP_H
#define MVC2EDITOR_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "app_fields.h"
#include "backup_git.h"
#include "balance_doc.h"
#include "c_data.h"
#include "sound_names.h" /* AppSoundTable, app_sound_fields.inc */
#include "col_flow.h" /* WrapFlow (app_dock_fields.inc), ColumnFlow (app_inspector_fields.inc) */
#include "editor_data.h"
#include "gen_page.h"
#include "input_log.h"
#include "move_catalog.h"
#include "move_tree_view.h"
#include "movelist_table.h"
#include "move_preview.h"
#include "pl_dat.h"
#include "proc.h"
#include "pyjson.h"
#include "src_stage.h"
#include "state_groups.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

/* ---- the types the fields use ---- */

/* The characters kept in memory (char_keep.h) */
typedef struct CharKeep CharKeep;

/* _EditorSnapshot (app.py:306-330): defined in app_undo.c */
typedef struct EditorSnapshot EditorSnapshot;
typedef VEC(EditorSnapshot *) AppSnapshots;

/* One row of the Move dropdown (_move_dd): kind "none", "head", "move" or "other" (static strings); head is the
 * category of a "head" row (static); em is the EditorMove of a "move" row (into editor_moves), mv the catalog move of
 * an "other" row (into char_catalog). */
typedef struct {
    const char *kind;
    const char *head;
    const EdMove *em;
    const McMove *mv;
} AppMoveDdRow;
typedef VEC(AppMoveDdRow) AppMoveDdRows;

/* One item of edited_whiffs, the dict (file_path, line_no) -> (WhiffGaugeEntry, amount), in insertion order: file_path
 * is owned, entry points into char_data->whiff_gauges. */
typedef struct {
    char *file_path;
    int64_t line_no;
    WhiffGaugeEntry *entry;
    int64_t amount;
} AppEditedWhiff;
typedef VEC(AppEditedWhiff) AppEditedWhiffs;

/* One item of plain_redirect, the dict (group, anim) a plain normal really plays -> the catalog's (fgrp, level) */
typedef struct {
    int64_t group, anim;
    int64_t fgrp, level;
} AppPlainRedirect;
typedef VEC(AppPlainRedirect) AppPlainRedirects;

/* One item of box_screen_rects, the dict slot -> (x0, y0, x1, y1), in insertion order; slot is an APP_BOX_SLOT_ORDER
 * string */
typedef struct {
    const char *slot;
    double x0, y0, x1, y1;
} AppBoxRect;
typedef VEC(AppBoxRect) AppBoxRects;

/* _box_burst (key_actions.py:33): (undo snapshot, time, (frame_idx, slot, what)); active false is None. snap is only
 * compared with the top of undo_stack; slot and what are static strings. */
typedef struct {
    bool active;
    const EditorSnapshot *snap;
    double time;
    int64_t frame_idx;
    const char *slot;
    const char *what;
    int64_t sel_first, sel_last; /* the strip's range at the burst's first step: a group nudge merges within one range */
} AppBoxBurst;

/* One HitBox a group edit changes (app_group_edit.c): its index, the first selected frame (flat index) that shows it,
 * and its values when the edit was planned or began. */
typedef struct {
    int64_t hb, frame;
    HitBox orig;
} AppGroupBox;
typedef VEC(AppGroupBox) AppGroupBoxes;

/* What a group edit acts on (app_group_targets): the distinct HitBoxes and FrameBoxes of a slot on the selected frames,
 * and the counts the status line reports. app_group_targets_free frees the vectors. */
typedef struct {
    AppGroupBoxes boxes; /* distinct HitBoxes, in the order of the first frame that shows each */
    IntVec frame_boxes;  /* distinct FrameBoxes, likewise (after the clones, when they were made) */
    size_t frames;       /* selected frames whose FrameBox has a box in the slot */
    size_t skipped;      /* selected frames whose FrameBox has nothing in the slot */
    size_t fb_cloned;    /* FrameBoxes cloned (or to clone) because a frame outside the selection names them */
    size_t hb_cloned;    /* HitBoxes cloned (or to clone) because a FrameBox the edit leaves alone names them */
} AppGroupTargets;

/* What an edit of the frame on show cloned so that no other frame changes (app_boxes.c, app_canvas.c): the number of
 * other frames that named its FrameBox (0: the row was not cloned) and whether the slot's HitBox row was cloned. */
typedef struct {
    size_t fb_others;
    bool hb;
} AppBoxClone;

typedef VEC(ScrollableFrame *) AppScrollers;

/* The workspaces of the notebook: Move, Character, Assists & Timers, Movelist, Tables, Sprites */
enum { APP_N_WORKSPACES = 6 };

/* The Sprites workspace's grid rows and kept thumbnails (app_sprites.c) */
struct AppSprRow;
struct AppSprThumb;

/* One line of the Changes list (app_changes.c): one changed field of a record against the saved files. The kinds are
 * in the list's order. */
typedef enum {
    APP_CH_FRAME,    /* a frame's field, or a frame added or removed (a state's sequence) */
    APP_CH_BOX,      /* a hit box's x, y, width, height (one line per box) */
    APP_CH_BOX_SET,  /* which box a slot of a frame box set uses */
    APP_CH_HIT_ROW,  /* an attack row's field (the hit form's label) */
    APP_CH_BOUNCE,   /* the bounce rules of an attack row */
    APP_CH_CANCEL,   /* the cancel rules */
    APP_CH_RBEAT,    /* the reverse beat row */
    APP_CH_CHAINS,   /* the chains row */
    APP_CH_FROM,     /* the From limits */
    APP_CH_PDS,      /* PDS whitelist, group/free-use overrides & exempt installs */
    APP_CH_GAUGE,    /* the on-whiff gauge of the normals */
    APP_CH_WHIFF,    /* an edited on-whiff entry of a special */
    APP_CH_SOURCE,   /* a staged source operation (character properties, assists, timers, ...) */
    APP_CH_MOVELIST, /* a movelist override */
    APP_CH_OTHER,    /* an unsaved area no line above covers */
    APP_CH_KINDS
} AppChangeKind;
typedef struct {
    AppChangeKind kind;
    bool has_state;       /* the change is on a frame of the state (group, anim), step 1-based in its frames */
    int64_t group, anim;
    int step;
    int64_t atck_no;      /* the attack row it is on; -1: none */
    int64_t index;        /* the box, box set, gauge or rule index; -1: none */
    const char *slot;     /* a box: the APP_BOX_SLOT_ORDER slot its first frame uses it in; NULL: none */
    char *place;          /* "5HK, frame 3, atk box", "attack row 0x12"; owned */
    char *field;          /* the field's label ("Damage on Hit", "x"); owned, "" when the line names no field */
    char *old_text;       /* the saved value as text; owned; NULL: not given */
    char *new_text;       /* the current value as text; owned; NULL: not given */
    char *line;           /* the line for people: "5HK, frame 3, atk box: x 40 to 48 (used by 12 frames)"; owned */
} AppChange;
typedef VEC(AppChange) AppChangeVec;

/* The rule tables of src/ (app_areas.h lists them, with their files and functions): what an undo snapshot, a kept
 * character and the saved baseline hold. The fields have the App's names and types. */
typedef struct AppTableSet {
    BounceVec bounce_rules;
    CancelVec cancel_rules;
    RbeatVec rbeat_rules;
    ChainOffVec chain_off_rules;
    NmlFromVec from_rules;
    PdsData pds_data;
    IntVec atck_gauge_tbl;
} AppTableSet;

/* The saved baseline as app_saved_data gives it (app_undo.c): read-only pointers into it. */
typedef struct {
    const StrMap *sequences; /* seq_name -> SeqItemVec * */
    const FrameBoxVec *frame_boxes;
    const HitBoxVec *hit_boxes;
    const HitDataVec *hit_data;
    const AppTableSet *tables;
    const IntVec *whiffs;    /* the amount of every char_data->whiff_gauges entry, edits included */
    const PyJson *overrides; /* NULL: none */
} AppSavedData;

struct App;

/* One editable field of char_panel.c (char_fields: ident -> AppCharField *). The paths are borrowed from Tkc. */
typedef struct AppCharField {
    struct App *app;
    char *ident;              /* owned */
    const char *var;          /* Tk variable name (dropped on clear/destroy) */
    const char *widget;       /* ttk::spinbox path */
    AppField *field;          /* owned by widget */
    const char *equiv;        /* Muted.TLabel path, or NULL */
    const CharProp *prop;     /* into app->char_cp; NULL for constants */
    const CharConstant *cnst; /* into app->char_cp; NULL for props */
} AppCharField;

/* One THC hyper row of an assist slot in app_assists.c (app.py:4561-4576). */
typedef struct AppAssistThcRow {
    int64_t key;      /* k: FdPersonalSite.slot, not the vector index */
    bool has_arg;     /* true when len(thc_keys) > 1 (Silver Samurai) */
    int64_t arg;      /* k when has_arg, else 0 */
    const char *mvar; /* Tk variable name for move combobox */
    const char *lvar; /* Tk variable name for level combobox */
} AppAssistThcRow;

/* BOX_COLORS (app.py:150-159), in the order of BOX_SLOT_ORDER */
typedef struct {
    const char *slot, *color, *label;
} AppBoxColor;

/* The window of Scale Column... or Paste Row Values... (app_tables_batch.c), one at a time: the paths and variable
 * names belong to the Tkc and go with the window. */
enum { APP_BATCH_MAX_FIELDS = 40 };
typedef struct AppBatchDialog {
    struct App *app;
    bool paste;                /* Paste Row Values; else Scale Column */
    int char_id;               /* the character loaded when it opened */
    int64_t *rows;             /* the selected attack rows when it opened, in row order; owned */
    size_t n_rows;
    const char *win;           /* the toplevel */
    const char *preview;       /* the ttk::treeview: one row per selected attack row */
    const char *btn_apply, *btn_cancel;
    const char *var_message;   /* what the window says under the preview */
    /* Scale Column */
    const char *var_column;    /* the column's heading (a readonly combobox of the number columns) */
    const char *var_mode;      /* "scale" or "set" (two radio buttons) */
    const char *var_percent;   /* the percent, as typed ("-10", "+12.5") */
    const char *var_value;     /* the Set to value, as typed */
    const char *ent_percent, *ent_value, *cmb_column;
    char *note;                /* said first: the clicked column had no numbers; owned, NULL: none */
    /* Paste Row Values: one check button per field, numbers ticked and choices not at the start */
    size_t n_fields;
    size_t field_cols[APP_BATCH_MAX_FIELDS]; /* app_attack_column indices */
    const char *field_vars[APP_BATCH_MAX_FIELDS];
    const char *field_checks[APP_BATCH_MAX_FIELDS];
} AppBatchDialog;

/* A sound names file as last read (app_sound.c) */
typedef struct {
    char *path;     /* NULL: not read; owned */
    uint64_t stamp; /* its time and size then */
    SoundNames names;
} AppSoundTable;

/* Which numbers of a sound bank of the disc play nothing, as last read (app_sound.c) */
typedef struct {
    char *path;     /* NULL: not read; owned */
    uint64_t stamp; /* its time and size then */
    SoundSilent silent; /* all false when the bank could not be read: nothing is said of silence */
} AppSoundBank;

typedef struct App { /* MoveEditorApp */
    /* the shell (app_shell.c, stages 1 and 2) */
    Tkc *tk;
    Theme *theme;
    char *repo_root;
    void *repo_lock; /* Windows mutex handle; exclusive for a GUI session or a scratch mutation */
    const char *mutation_operation; /* borrowed static name; NULL when idle */
    bool repo_lock_session;
    bool closing;
    uint64_t source_generation, built_generation, rebuilding_generation;
    char *state_path; /* NULL: nothing is remembered (the tests); malloc'ed, app_free frees it */
    int char_id;
    const char *menubar, *workspaces, *ws_move, *ws_char, *ws_assist, *ws_movelist, *ws_gauge, *ws_sprites;
    const char *workspace_pages[APP_N_WORKSPACES]; /* the six pages in the notebook's order */
    PyJson *state_kept;             /* the remembered keys this stage cannot apply: see above */
    const char *cb_char, *cb_pal, *frm_form, *cb_form, *btn_undo, *btn_redo, *btn_save, *btn_test_game, *btn_push_edits;
    const char *status_lbl, *progress_bar;
    const char *var_sb_char, *var_sb_dirty, *var_sb_version;
    Tips *tips;
    MoveTreeView *move_tree; /* NULL until the Move workspace is built (stage 3); the tests set one */
    const char *goto_win, *goto_var, *goto_entry, *goto_list, *help_win, *help_text; /* NULL while closed */
    MtvMatches goto_rows;                                                            /* _goto_rows */
    /* _menu_items and _menu_keys: private to app_shell.c behind app_menu_entry, app_menu_has_key, app_menu_state */

    /* the sections, in the order of the port plan's table */
#include "app_vars_fields.inc"
#include "app_nav_fields.inc"
#include "app_undo_fields.inc"
#include "app_tree_fields.inc"
#include "app_keys_fields.inc"
#include "app_canvas_fields.inc"
#include "app_boxes_fields.inc"
#include "app_dock_fields.inc"
#include "app_inspector_fields.inc"
#include "app_projectiles_fields.inc"
#include "app_shots_fields.inc"
#include "app_hit_data_fields.inc"
#include "app_cancel_fields.inc"
#include "char_panel_fields.inc"
#include "app_assists_fields.inc"
#include "app_movelist_fields.inc"
#include "app_gauge_fields.inc"
#include "app_save_fields.inc"
#include "app_jobs_fields.inc"
#include "app_test_game_fields.inc"
#include "app_dialogs_fields.inc"
#include "app_output_fields.inc"
#include "app_cannot_fields.inc"
#include "app_changes_fields.inc"
#include "app_group_edit_fields.inc"
#include "app_balance_doc_fields.inc"
#include "app_sprites_fields.inc"
#include "app_tables_batch_fields.inc"
#include "app_sound_fields.inc"
#include "app_drafts_fields.inc"
} App;

#include "app_shell.h"

#include "app_vars.h"

#include "app_nav.h"

#include "app_undo.h"

#include "app_tree.h"

#include "app_keys.h"

#include "app_canvas.h"

#include "app_boxes.h"

#include "app_dock.h"

#include "app_group_edit.h"

#include "app_sound.h"

#include "app_inspector.h"

#include "app_projectiles.h"

#include "app_shots.h"

#include "app_hit_data.h"

#include "app_cancel.h"

#include "char_panel.h"

#include "app_assists.h"

#include "app_movelist.h"

#include "app_gauge.h"

#include "app_tables_batch.h"

#include "app_save.h"

#include "app_drafts.h"

#include "app_jobs.h"

#include "app_test_game.h"

#include "app_dialogs.h"

/* ---- app_output.c: the Output pane and the day's log file ---- */

typedef enum { APP_OUT_STATUS, APP_OUT_JOB, APP_OUT_ERROR } AppOutKind;
enum { APP_OUTPUT_MAX_LINES = 3000 }; /* the lines the pane keeps when output_max_lines is 0 */
extern const char APP_OUTPUT_OPEN_NAME[]; /* "Output pane open": in app->folded_groups while the pane is open */
/* Builds the pane, folded, packed at the bottom of the root: call it after the status bar is packed and before the
 * workspaces. Lines appended before it are shown then. */
void app_build_output_pane(App *app);
/* One line "HH:MM:SS  text" of the kind (its tag) at the end of the pane and in the day's log file. */
void app_output_append(App *app, AppOutKind kind, const char *text);
/* The text the pane got last, as given; NULL for none. */
const char *app_output_last(const App *app);
/* An error the user must see: an error line in the pane, the same text as the status line (not logged twice), the pane
 * unfolded, and "error: <text>" on stderr as before. */
void app_report_error(App *app, const char *fmt, ...) UTIL_PRINTF(2, 3);
/* app_report_error for a helper that has only the Tkc: the App whose pane was built on tk (stderr alone when none).
 * The same text twice in a row adds one line and opens the pane once. */
void app_report_error_tk(Tkc *tk, const char *fmt, ...) UTIL_PRINTF(2, 3);
char *app_output_text(const App *app); /* the pane's whole text; malloc'ed */
bool app_output_folded(const App *app);
void app_output_show(App *app);       /* unfolds the pane */
void app_output_sync_fold(App *app);  /* folds or unfolds the pane as app->folded_groups says */
void app_output_apply_theme(App *app); /* the text's colours and the error tag's, from the theme */
/* The folder of the day's log files (NULL: none); the pane's text so far is appended to today's file at once. The
 * start-up gives <repo>/backups/move_editor/logs when it remembers state; the tests give a folder under test_tmp(). */
void app_output_set_log_dir(App *app, const char *dir);
void app_output_free(App *app);

/* ---- app_cannot.c: a command that cannot act says why and offers the way ---- */

typedef void (*AppWayFn)(App *app);
/* The reason as the status line (a status line of the Output pane too) and, with a way, the status bar's way button
 * labelled way_label: pressing it (or Enter on it) runs way, then then (NULL: nothing more). way NULL: no button. */
void app_cannot(App *app, const char *why, const char *way_label, AppWayFn way, AppWayFn then);
void app_cannot_clear(App *app);         /* takes the button away (the next status text, command or workspace does) */
bool app_cannot_offered(const App *app); /* the button is on show with a way */
void app_cannot_press(App *app);         /* what the button does; nothing while none is offered */
void app_build_cannot_button(App *app, const char *bar); /* the status bar's button, unpacked */
void app_cannot_wire(App *app);          /* after the workspaces exist: a switch takes the button away */
void app_cannot_free(App *app);
/* The commands as the keys (app_keys.c) and the menus (app_shell.c) run them: each checks what it needs and, when that
 * is missing, says why with app_cannot instead of acting; else it runs the section's function. */
bool app_move_ws_shown(App *app); /* the Move workspace is the selected one (true before the workspaces exist) */
void app_cmd_dup_frame(App *app);
void app_cmd_del_frame(App *app);
void app_cmd_discard(App *app);
void app_cmd_strip_extend(App *app, int dir); /* the frame strip's range and its Copy / Paste Boxes */
void app_cmd_copy_boxes(App *app);
void app_cmd_paste_boxes(App *app);
void app_cmd_box_add(App *app);
void app_cmd_box_delete(App *app);
void app_cmd_box_move_key(App *app);   /* app_key_box_move: the arrow of key_ctx_keysym */
void app_cmd_box_resize_key(App *app); /* app_key_box_resize */
void app_cmd_nudge(App *app, int dx, int dy, int dw, int dh, const char *what); /* app_nudge_box, what "move"/"resize" */
void app_cmd_play(App *app);
void app_cmd_frame_back(App *app);
void app_cmd_frame_fwd(App *app);
void app_cmd_frame_first(App *app);
void app_cmd_frame_last(App *app);
void app_cmd_state_prev(App *app);
void app_cmd_state_next(App *app);
void app_cmd_tree_pick(App *app);
void app_cmd_tree_fold(App *app);
void app_cmd_tree_unfold(App *app);
void app_cmd_zoom_in(App *app);
void app_cmd_zoom_out(App *app);
void app_cmd_center(App *app);
void app_cmd_layer(App *app, int n);  /* app_toggle_layer */
void app_cmd_layer_key(App *app);     /* app_key_layer: the digit of key_ctx_keysym */
void app_cmd_box_next(App *app);
void app_cmd_box_prev(App *app);
void app_cmd_attack_goto(App *app); /* app_attack_goto_move (app_gauge.c) */
/* The batch commands of the attack rows (app_tables_batch.c): from another workspace they offer the Tables workspace;
 * with no row selected they offer to select every row; Copy with several rows offers the selected row alone; Paste
 * with nothing copied, or a copy of another character, says so. */
void app_cmd_attack_scale(App *app);
void app_cmd_attack_copy(App *app);
void app_cmd_attack_paste(App *app);
void app_cmd_attack_select_all(App *app);

/* ---- app_changes.c: the list of unsaved changes against the saved files ---- */

/* The list, computed when asked after an invalidation and kept until the next: every field that differs from the
 * saved baseline, in the order of AppChangeKind, then by place. Empty exactly when the status bar names no unsaved
 * area. Valid until the next invalidation. */
const AppChangeVec *app_changes(App *app);
/* An edit, undo, redo, Save or load may have changed the data: the list is computed again when next asked, and the
 * views that show it (the Changes tab, the tree marks) are refreshed once, 150 ms after the last of a burst. */
void app_changes_invalidate(App *app);
/* Builds the "Changes" tab after "Output" in the Output pane's notebook (app_build_output_pane calls it). */
void app_build_changes_tab(App *app);
/* Fills the tab (one row per line, its title "Changes (N)", plain "Changes" at 0) now; the timer does it otherwise. */
void app_changes_refresh_views(App *app);
/* What a double click or Enter on line i does: the place of the change, when it has one (the state and frame in the
 * Move workspace with the box's slot, the attack row's first move, the Tables, Movelist, Character or Assists
 * workspace); the status names the line. False when it has no place or the place is not found. */
bool app_changes_goto(App *app, size_t i);
/* While the "Saved" switch is on: for every shown layer of the current frame whose saved box (the same frame of the
 * same sequence in the baseline) is somewhere else now, a dashed, disabled rectangle tagged "ghost" at the saved place,
 * drawn before the boxes (so under them) and never in box_screen_rects. app->changes_ghosts counts them. */
bool app_changes_draw_ghosts(App *app, double ox, double oy, double sx, double sy);
/* The first max lines of the list, one a line, then "and N more" when there are more; "" with none. Malloc'ed. The
 * unsaved-changes prompts put it under their question. */
char *app_changes_summary(App *app, size_t max);
/* The list as records for the saved-changes file: "place\tfield\told\tnew\tline" ("-" for a value not given). */
StrList app_changes_records(App *app);
/* The folder of the saved changes, char_XX.txt per character (NULL: none is written). The start-up gives
 * <repo>/backups/move_editor/changes only when it remembers state; the tests give a folder under test_tmp(). */
void app_changes_set_dir(App *app, const char *dir);
/* After a successful Save: the records Save wrote are added to the character's file; a field already in it (saved
 * again before a commit) keeps one record with its first old value and the last new one, and goes when they are equal.
 * False when the file could not be written; true when there is no folder. */
bool app_changes_note_saved(App *app, const StrList *records);
/* The commit text of the saved changes: *subject is head ("pl05 (Strider): ") and the lines joined with "; " up to 72
 * characters, then "; and N more"; *body every line, one a line. False (both NULL) when the file is empty or missing. */
bool app_changes_commit_text(const App *app, const char *head, char **subject, char **body);
bool app_changes_clear_saved(App *app); /* empties the character's file after a commit; false when it cannot */
/* The five fields of a record of app_changes_records (place, field, old, new, line; "-" for a value not given), each
 * malloc'ed into f; false (nothing allocated) when the record has fewer. */
bool app_changes_record_fields(const char *record, char *f[5]);
/* The move tree's "move" entry a change belongs to: the move that plays its state (as its place names it), else the
 * first move that lists its attack row; NULL for a change of no move (a rule of no row, a property, a timer). */
const SgEntry *app_changes_move_of(const App *app, const AppChange *c);

/* ---- app_balance_doc.c: Save writes its changes into the balance document ---- */

/* The document's items for the records Save is about to write (app_changes_records, in the order of app_changes),
 * while the switch is on; empty when it is off. Call before the Save: the list is the unsaved one. */
BalanceChangeVec app_balance_doc_changes(App *app, const StrList *records);
/* After a successful Save: the items into the character's file under <root>/BALANCE_DOC_DIR, and "Balance document: N
 * lines under <heading>" to the Output pane; a failure is reported once and the lines not written go to the Output pane.
 * Never fails the Save. */
void app_balance_doc_write(App *app, const char *root, const BalanceChangeVec *changes);
/* the loaded character's document under repo_root, forward slashes (balance_doc_rel_path); malloc'ed */
char *app_balance_doc_rel_path(const App *app);
/* The look of the marked move tree rows (tag "changed": the theme's info colour, bold); the theme change calls it. */
void app_changes_apply_theme(App *app);
void app_changes_free(App *app);

/* ---- app_baseline.c: the files a Save writes, and the outside changes it accepts or refuses ---- */

/* The files a Save of the pending edits writes, under root (the Save's game root), in Save's order: the installed
 * PLxx_DAT.BIN, the four data files (every Save), each edited special's whiff file, src/pl_act.c, src/pl_bounce.c and
 * src/pl_com.c when their tables are edited, the files the staged source edits change, the overrides file when an
 * override is edited. Save's list of destinations is this list. */
StrList app_save_targets(const App *app, const char *root);
bool app_same_path(const char *a, const char *b); /* '/' is '\', ASCII case does not count */

/* What app_baseline_settle found: the disk as the saved baseline holds it; outside changes, all accepted; an outside
 * change to a file the pending edits (or also_written) write, nothing accepted; a baseline that cannot be compared or a
 * change that could not be taken. */
typedef enum { APP_SETTLE_SAME, APP_SETTLE_ACCEPTED, APP_SETTLE_CONFLICT, APP_SETTLE_BROKEN } AppSettle;
/* Compares the disk with the saved baseline. When every changed file is one that neither app_save_targets nor
 * also_written (absolute paths; NULL: none) names, the changes are accepted (app_baseline_accept) and the status line
 * and the Output pane say "Accepted outside changes to src/pl_com.c (not touched by your edits)."; otherwise
 * *conflicts (repo-relative; the caller frees it) holds the changed files that are written, and nothing is accepted. */
AppSettle app_baseline_settle(App *app, const StrList *also_written, StrList *conflicts);
/* The refusal of a Save whose files changed outside the editor (conflicts, from app_baseline_settle): a yes/no box
 * "Save refused" names the files and the first lines of the Changes list that write them, says nothing was saved, and
 * asks whether to reload the character and lose the unsaved changes it lists; the status line says the same. True:
 * the modder chose Reload (the caller reloads once its Save has ended). */
bool app_baseline_refuse_save(App *app, const StrList *conflicts);

/* app_undo.c: the saved baseline against the disk */
bool app_baseline_drift(App *app, StrList *out);  /* changed files, repo-relative; false: cannot compare */
const char *app_baseline_root(const App *app);    /* the root of the baseline's files (the stage's) or NULL */
/* the sha-256 (hex) of the file rel (repo-relative, "/") as the saved baseline holds it, "-" for absent; false when
 * the baseline does not hold the file */
bool app_baseline_digest(const App *app, const char *rel, char out[65]);
bool app_baseline_accept(App *app, const StrList *rels, char **err);

/* ---- app_sprites.c: the Sprites workspace, a picker of the loaded character's sprites ---- */

/* The thumbnails the workspace keeps at most; past it the least recently drawn goes. */
enum { APP_SPRITES_THUMB_MAX = 300 };
/* Thumbnails made between two frees of the archive's decoded cells (pl_dat_cell_cache_free): the grid's walk through a
 * character does not fill that cache with every cell of the character. */
enum { APP_SPRITES_CELL_FLUSH = 200 };
void app_build_sprites_workspace(App *app, const char *page);
/* A character switch (app_load_char): the grid, its order and its thumbnails go; the next show builds them again. */
void app_sprites_reset(App *app);
/* Brings the page up to date with the loaded character (the order, the layout, the sentence that stands for the grid
 * when there is nothing to show) and draws the visible rows. Called when the page is selected. */
void app_sprites_refresh(App *app);
/* The sprite numbers in the grid's order: the new ones (from the recipe's base_sprites on, data/sprites/char_XX.txt)
 * first, then the rest in number order. *n_new gets how many are new (may be NULL). NULL and 0 before a build. */
const int64_t *app_sprites_order(App *app, size_t *n, size_t *n_new);
/* base_sprites of the character's recipe when the archive holds sprites past it; -1 otherwise. */
int64_t app_sprites_base(App *app);
/* Scrolls the grid so that sprite spr's row is on show and draws the visible rows; false when spr is not in the grid. */
bool app_sprites_scroll_to(App *app, int64_t spr);
/* Draws the rows on show now (and two rows of margin), making the thumbnails they lack. */
void app_sprites_draw_visible(App *app);
/* What the grid holds, for the tests: the thumbnails kept, the thumbnails made so far, whether spr has one kept, and
 * the rows the last draw drew (-1 and -1 for none). */
size_t app_sprites_thumb_count(const App *app);
size_t app_sprites_render_count(const App *app);
bool app_sprites_has_thumb(const App *app, int64_t spr);
void app_sprites_drawn_rows(const App *app, int64_t *first, int64_t *last);
/* The grid's row of spr (headings count as rows); -1 when it is not in the grid. */
int64_t app_sprites_row_of(App *app, int64_t spr);
size_t app_sprites_row_count(const App *app);
/* "Go to number": the entry's text read as a sprite number, scrolled to and picked; false (the status says why) when
 * it is no sprite of the character. */
bool app_sprites_goto_typed(App *app);
/* A single click: sprite spr is picked (marked in the grid) and previewed with the boxes of the frame on show in the
 * Move workspace. It never writes. False when spr is not in the grid. */
bool app_sprites_pick(App *app, int64_t spr);
int64_t app_sprites_picked(const App *app); /* -1: none */
/* "Use for Frame" (double click, Enter, the button): the picked sprite becomes the sprite of the frame on show in the
 * Move workspace, through the frame form's Sprite field (its range check, the undo step, named "set sprite N", the dirty
 * state), then the Move workspace is shown on that frame. With no frame on show, or nothing picked, it says why (and
 * offers the way, app_cannot). False when nothing was set. */
bool app_sprites_use(App *app);
/* "Back" and Escape: the Move workspace, nothing changed. */
void app_sprites_back(App *app);
/* The button beside the frame form's Sprite field: the Sprites workspace, scrolled to the frame's sprite, picked. */
void app_sprites_open_for_frame(App *app);
void app_sprites_free(App *app);

#endif
