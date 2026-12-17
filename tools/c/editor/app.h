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
 * The other sections each have one C file (the port plan's table), app_<section>.c (char_panel.c for the Character
 * workspace), and declare the functions they share in their own app_<section>.h (char_panel.h), which this file
 * includes after struct App, and their fields, where the section keeps state in struct App, in their own
 * app_<section>_fields.inc (char_panel_fields.inc), included inside struct App below. The exceptions: app_shell,
 * app_baseline, app_move_preview and app_mutation have no fields file; app_pds's, app_pds_fields.inc, comes through
 * app_vars_fields.inc; app_dock.h serves the dock's four files (app_dock.c, app_dock_strip.c, app_dock_frame.c and
 * app_dock_play.c); app_areas.h, app_fields.h and app_test_journal.h are stand-alone headers outside this one. A
 * section header needs App and the types above struct App, so only this file includes it (each says so, with an
 * #error). The state of __init__ and the variables of _init_vars are app_vars_fields.inc, set by
 * app_vars_init. Every section has a free hook, app_<section>_free, which app_free runs (the stage 6 sections first,
 * stage 3 last), then app_vars_free.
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

/* A work's scale (kx, ky: scale.x, scale.y), its turn ang (rot[2], 65536 to a circle) and the dots from its position
 * it turns about (rot_ofs_x, rot_ofs_y), as src/disp.c:540-562 takes them. */
typedef struct { double kx, ky; int32_t ang; int ofs_x, ofs_y; } AppSpriteXform;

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

#include "app_output.h"

#include "app_cannot.h"

#include "app_changes.h"

#include "app_balance_doc.h"

#include "app_baseline.h"

#include "app_sprites.h"

#include "app_move_preview.h"

#include "app_mutation.h"

#include "app_pds.h"

#endif
