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

/* The saved baseline as app_saved_data gives it (app_undo.c): read-only pointers into it. */
typedef struct {
    const StrMap *sequences; /* seq_name -> SeqItemVec * */
    const FrameBoxVec *frame_boxes;
    const HitBoxVec *hit_boxes;
    const HitDataVec *hit_data;
    const BounceVec *bounce_rules;
    const CancelVec *cancel_rules;
    const RbeatVec *rbeat_rules;
    const ChainOffVec *chain_off_rules;
    const NmlFromVec *from_rules;
    const IntVec *atck_gauge_tbl;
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
#include "app_try_fields.inc"
#include "app_tables_batch_fields.inc"
#include "app_sound_fields.inc"
#include "app_drafts_fields.inc"
} App;

/* ---- app_shell.c, stages 1 and 2 ---- */

/* "Move", "Character", "Assists & Timers", "Movelist", "Tables", "Sprites" */
extern const char *const APP_WORKSPACE_TITLES[APP_N_WORKSPACES];
/* The window's title, and the dot it starts with while anything is unsaved (app_set_title_unsaved). */
#define APP_TITLE_TEXT "UMvSC2 Move Property & Hitbox Editor (mvc2-naomi-dc)"
#define APP_TITLE_DOT "\xe2\x80\xa2 " /* U+2022 and a space */
/* The title with the dot while unsaved is true, without it otherwise (app_refresh_statusbar calls it). */
void app_set_title_unsaved(App *app, bool unsaved);
/* The function the theme reads Windows' app setting with (theme_new's third argument); NULL, the default, is
 * theme_windows_uses_dark. Set it before app_new: the tests give a fake. */
extern bool (*app_theme_uses_dark)(void);
/* find_repo_root: an explicit start must hold data/ and include/fighter.h. Only NULL enables discovery from the
 * executable or working directory; malloc'ed; NULL when none is found. */
char *app_find_repo_root(const char *start);
/* MoveEditorApp(root, repo): builds the window on tk, reads no state. A Tcl error is util_die("tk: ..."). */
App *app_new(Tkc *tk, const char *repo_root);
/* app_new with the character shown first, the one character the window loads (app_new passes 0): the non-exclusive
 * form the tests use, with no repository lock or recovery. The start-up (app_run_gui) takes the lock and recovers,
 * then builds the same window on the character app_initial_char picks, with the remembered one as the fallback of a
 * failed --char, then 00. A character that cannot be read gives the fallback, with the failure as the status. */
App *app_new_with_char(Tkc *tk, const char *repo_root, int char_id);
/* app_new_with_char with the character a failed char_id falls back to before 00 (the start-up gives the remembered one
 * when --char fails). */
App *app_new_with_fallback(Tkc *tk, const char *repo_root, int char_id, int fallback_id);
/* The character the editor opens with: char_id when char_given (the --char argument), else the state's "char" when it
 * is an int from 0 to GEN_ALL_CHARS - 1, else 0. state may be NULL. */
int app_initial_char(const PyJson *state, bool char_given, int char_id);
/* How many characters app_load_char has loaded into app since it was made (a refused or failed load is not counted). */
int app_load_count(const App *app);
/* How many switches app_load_char served from the characters it keeps (char_keep.h) since the App was made. */
int app_keep_hits(const App *app);
/* Forgets the kept characters and the shown character's right to be kept (app_nav.c): the editor is about to write, or has written,
 * files of the repository. */
void app_keep_clear(App *app);
/* No Tk call but tkc_after_cancel of the App's timers and tkc_image_delete of its images
 * (nothing once tkc_free has run): before tkc_free with no event in between, or after it; NULL allowed. */
void app_free(App *app);
/* set_status: var_status, then app_refresh_statusbar; the text also goes to the Output pane as a status line, unless it
 * equals the text the pane got last. */
void app_set_status(App *app, const char *text);
/* app_set_status without the Output pane: the jobs' running clocks ("Rebuilding mvc2dc.exe (0:12)...") and the status
 * of an error app_report_error has put there already. */
void app_set_status_quiet(App *app, const char *text);
void app_set_theme(App *app, const char *mode);  /* View > Theme; the status line names the mode */
bool app_menu_entry(const App *app, const char *name, const char **menu, int *index); /* _menu_items[name] */
bool app_menu_has_key(const App *app, const char *key_id);                           /* key_id in _menu_keys */
void app_menu_state(App *app, const char *name, bool enabled); /* an unknown name is nothing */
/* The pattern of state_snapshot, (\d+)x(\d+)\+(-?\d+)\+(-?\d+) at the start of geometry; false when it does not
 * match or a number does not fit in an int. */
bool app_parse_geometry(const char *geometry, int *w, int *h, int *x, int *y);
PyJson *app_state_snapshot(App *app); /* the caller frees it */
bool app_save_state(App *app);        /* false when state_path is NULL or the file cannot be written */
/* NULL: read state_path; returns what was applied (the cleaned state, an empty object for none); the caller frees
 * it. It applies everything but the character: the window, the theme, the tree search, the folded groups, the tabs and
 * the sashes. The character is chosen by app_initial_char and loaded by the start-up before the restore, so a restore
 * loads nothing. */
PyJson *app_restore_state(App *app, const PyJson *state);
/* What app_run_gui does after the window exists (and its character is loaded): the DPI sizes for scaling, state_path
 * (owned by app from here; freed at once when remember is false: a window never shown has nothing to remember), the
 * rest of the state restored, and the status line the load left put back when the old start-up (00 first, then the
 * remembered or --char character) would have ended on a load: char_given, or a remembered character other than 00.
 * A remembered 00 keeps what the restore says (a theme change names itself). state is read only. */
void app_start_finish(App *app, double scaling, char *state_path, const PyJson *state, bool char_given, bool remember);
/* run_gui: finds the repository, makes the process DPI aware, reads the state, opens the window on the one
 * character app_initial_char picks (char_id when char_given, else the remembered one, else 00), restores the rest of
 * the state, and runs the main loop. 0 when the window was closed; 1 when no repository was found or Tk could
 * not start (a line on stderr). */
int app_run_gui(const char *repo_root, int char_id, bool char_given);
/* The start-up of app_run_gui alone, for move_editor_bench --startup: the same path (Tk, state read
 * and character chosen, app_new_impl with that character (repository lock, recovery, the load), app_start_finish) with the show
 * command forced to SW_HIDE, and the window destroyed at the first idle (where editor.start ends), so the main loop
 * returns. Same results as app_run_gui. */
int app_run_gui_startup(const char *repo_root, int char_id, bool char_given);
/* A program of the GUI subsystem started from a console without a redirection has no standard handles: stream (stdout
 * or stderr) is reopened on the console of the parent, when it has one. Nothing when the handle exists. */
void app_attach_console(FILE *stream);
/* f"{char_id:02X}: {name}" with the name of CHAR_BY_ID, else f"{char_id:02X}: pl{char_id:02x}" (app.py:2297-2298);
 * malloc'ed */
char *app_char_label(int char_id);

/* ---- app_vars.c, stage 3 (Task 3.4): the constants of app.py:149-191 the sections share, and the state ---- */

extern const AppBoxColor APP_BOX_COLORS[8];      /* BOX_COLORS */
extern const char *const APP_BOX_SLOT_ORDER[8];  /* BOX_SLOT_ORDER */
extern const char *const APP_LIVE_COLS[5];       /* LIVE_COLS: "st", "act", "rec", "hit", "blk" */
enum { APP_LIVE_DEBOUNCE_MS = 150 };             /* LIVE_DEBOUNCE_MS */
extern const char *const APP_LIVE_DIFF_BG;       /* LIVE_DIFF_BG: "#ffb3b3" */
/* The state of __init__ (app.py:345-448) and _init_vars with the choice models (451-459): parses the bounce rules,
 * the cancel rules and the whiff gauge table of repo_root, makes every Tk variable once with its Python default. Run
 * once by app_new, after the theme and before the widgets. */
void app_vars_init(App *app);
void app_vars_free(App *app); /* frees what app_vars_fields.inc owns; cancels live_after_id and play_after_id */

/* time.perf_counter (app.py:3355, 3372) and time.monotonic (key_actions.py:277), both QueryPerformanceCounter on
 * Windows CPython 3.13+: seconds. Tests put a fake clock here and put it back. */
extern double (*app_clock)(void);
/* self.pl_archive.render_sprite as _redraw_canvas calls it (app.py:3468): pl_dat_render_sprite. Tests put a spy here
 * (the mock.patch.object of test_editor.py:1368, 1408). */
extern bool (*app_render_sprite)(PlDatArchive *a, int64_t spr_no, int64_t color_idx, bool flip_h, const int64_t *spr_prm,
                                 int64_t form, PlImage *out);
/* self._wire_field (app.py:822-905): app_wire_field on app->tk with var_status, recorded in app->fields under the
 * widget until the widget's <Destroy>. */
AppField *app_wire(App *app, const char *widget, const char *var, AppFieldApplyFn apply, void *ctx, bool numeric,
                   int64_t lo, int64_t hi, const char *name, bool real, bool is_spinbox);
AppField *app_field_of(const App *app, const char *widget); /* w._mv_commit's field (app.py:901), for tests; NULL: none */

/* ---- app_nav.c, stage 3 (Task 3.5): loading a character and the navigation ---- */

bool app_load_char(App *app, int char_id, bool prompt_dirty);
void app_set_form(App *app, int form_idx);
void app_refresh_action_list(App *app, bool keep_current);
bool app_jump_to_state(App *app, int64_t group, int64_t anim_idx, bool sync_hit);
void app_refresh_move_dropdown(App *app);
void app_refresh_version_dropdown(App *app);
void app_pick_editor_move(App *app, const EdMove *em);
void app_select_catalog_move(App *app, const McMove *mv);
void app_set_version(App *app, const char *vkey);
void app_sync_hit_from_action(App *app, const ActionEntry *act);
void app_select_action(App *app, const ActionEntry *act, bool sync_hit);
void app_refresh_atck_dropdown(App *app);
void app_select_atck_no(App *app, int64_t atck_no, bool from_sync);
void app_add_hit_data_entry(App *app);
void app_refresh_statusbar(App *app);
void app_refresh_statusbar_at_idle(App *app); /* app_refresh_statusbar when Tk is next idle (app_shell.c) */
StrList app_unsaved_areas(const App *app); /* the caller frees it */
bool app_overrides_dirty(const App *app);
void app_on_char_selected(App *app);
void app_on_palette_selected(App *app);
void app_on_form_selected(App *app);
void app_on_hit_row_spin(App *app);
void app_on_action_selected(App *app);
void app_on_move_selected(App *app);
void app_on_version_selected(App *app);
void app_on_sync_toggled(App *app);
bool app_has_attack_hitbox(const FrameBox *fb); /* _has_attack_hitbox: other sections call it too */
/* _pick_primary_state: the state a move with several states shows first; no item gives (0, 0, false) */
GenState app_pick_primary_state(App *app, const GenState *states, size_t n);
/* The same rule on catalog states (stage 5's callers): a borrowed entry of states; NULL or no item gives NULL */
const McState *app_pick_primary_mc_state(App *app, const McStatePtrs *states);
char *app_action_dropdown_label(const App *app, const ActionEntry *act); /* malloc'ed; the caller frees it */
void app_nav_free(App *app);

/* ---- app_undo.c, stage 3 (Task 3.6): snapshots, undo and redo, Discard Action ---- */

EditorSnapshot *app_capture_snapshot(App *app);
void app_capture_baseline(App *app);
void app_recompute_dirty(App *app);
bool app_source_baseline_matches(App *app);
void app_snapshot_free(EditorSnapshot *snap); /* NULL allowed */
const HitDataVec *app_saved_hit_data(const App *app); /* the saved baseline's hit data (the files'); NULL: none */
bool app_saved_data(const App *app, AppSavedData *out); /* the saved baseline, read-only; false before a load */
bool app_restore_snapshot(App *app, const EditorSnapshot *snap);
/* Pushes an undo step named by what the user did ("move atk box", "hit row damage"); the Undo and Redo menu entries and
 * buttons name the step they would take ("Undo: move atk box"), and the status after an undo or a redo names it too
 * ("Undid: move atk box"). NULL or "": a step with no name (plain "Undo"; "Undid last change."). */
void app_push_undo(App *app, const char *name);
void app_snapshot_set_name(EditorSnapshot *snap, const char *name); /* NULL snap: nothing */
const char *app_snapshot_name(const EditorSnapshot *snap);           /* "" for none */
/* Step names built from what changed; each is valid until the next of these calls (the Tk thread only). */
const char *app_undo_box_name(const char *verb, const char *slot);   /* ("move", "atck_box"): "move atk box" */
const char *app_undo_frame_name(const CGFrame *before, const CGFrame *after); /* "frame duration" */
const char *app_undo_hit_data_name(const HitData *before, const HitData *after); /* "hit row damage" */
const char *app_undo_op_name(const SrcOp *op);                       /* "assist timer", "character <key>" */
void app_update_undo_buttons(App *app);
void app_undo(App *app);
void app_redo(App *app);
void app_discard_selected_action(App *app);
void app_undo_free(App *app);

/* ---- app_tree.c, stage 3 (Task 3.7): the Move workspace's panes, sashes, tree foot and move tree ---- */

void app_build_move_workspace(App *app, const char *page);
void app_populate_move_tree(App *app);
void app_sync_tree_highlight(App *app);
/* The strip cursor went into another state: the highlight follows to that state's row under the highlighted row's entry. */
void app_follow_tree_highlight(App *app);
bool app_apply_saved_sashes(App *app);
void app_read_sashes(App *app, PyJson *sashes_obj);
void app_tree_free(App *app);

/* ---- app_keys.c, stage 3 (Task 3.7): the key dispatcher, the panes, the state step ---- */

void app_bind_shortcuts(App *app);
bool app_press_key(App *app, const char *spec, const char *widget, unsigned state);
void app_cycle_pane(App *app, int delta);
void app_step_state(App *app, int delta);
void app_keys_free(App *app);

/* ---- app_canvas.c, stage 4: the canvas (app.py:1324-1385, 3388-3769; key_actions.py:359-387) ---- */

void app_build_centre(App *app, const char *parent);
void app_redraw_canvas(App *app);
bool app_try_redraw_canvas(App *app); /* false if the redraw stopped early */
void app_center_canvas(App *app);
/* _get_frame_box: char_data->frame_boxes[fb_idx], or a zero FrameBox that the next call clears when there is no
 * character or fb_idx is out of range (Python's new FrameBox()) */
FrameBox *app_get_frame_box(App *app, int64_t fb_idx);
void app_clear_sprite_cache(App *app); /* sprite_cache.clear() (app.py:2316, 2358, 2383, 3477) */
void app_toggle_layer(App *app, int n);
void app_key_layer(App *app); /* key_layer: the digit of key_ctx_keysym */
void app_key_zoom_in(App *app);
void app_key_zoom_out(App *app);
void app_canvas_free(App *app);

int64_t app_get_slot_raw(const App *app, const FrameBox *fb, const char *slot);   /* _get_slot_raw (3406) */
void app_set_slot_raw(App *app, FrameBox *fb, const char *slot, int64_t value);   /* _set_slot_raw (3411) */
int64_t app_resolve_box_for_slot(App *app, const FrameBox *fb, const char *slot, HitBox **hb); /* (3415); *hb NULL: None */
/* _ensure_unshared_for_drag (3682); also key_actions.py:301. With Clone Shared on Edit on, clones the FrameBox of the
 * frame on show when any other frame names it, then the selected slot's HitBox when another FrameBox names it, once per
 * drag (drag_cloned_done); returns what this call cloned. */
AppBoxClone app_ensure_unshared_for_drag(App *app);
/* How many frames besides one name FrameBox fb_idx (app_boxes.c): an edit of a frame clones the row when this is not 0. */
size_t app_box_other_frames(App *app, int64_t fb_idx);
/* " FrameBox cloned because 7 other frames use it." and " HitBox cloned because other FrameBoxes use it.", for the
 * clones c holds (nothing for none): the end of an edit's status line (app_boxes.c). */
void app_box_clone_note(StrBuf *sb, AppBoxClone c);
void app_on_canvas_hover(App *app, double x, double y);     /* _on_canvas_hover (3641); also the hover readout */
void app_on_canvas_leave(App *app);                         /* <Leave>: the hover readout is cleared */
void app_on_canvas_lpress(App *app, double x, double y);    /* _on_canvas_lpress (3656) */
void app_on_canvas_ldrag(App *app, double x, double y);     /* _on_canvas_ldrag (3705) */
void app_on_canvas_lrelease(App *app);                      /* _on_canvas_lrelease (3750); the event is unused */
void app_on_canvas_pan_start(App *app, double x, double y); /* _on_canvas_pan_start (3762) */
void app_on_canvas_pan_move(App *app, double x, double y);  /* _on_canvas_pan_move (3765) */

/* ---- app_boxes.c, stage 4: the hitbox editor (app.py:1386-1453, 3774-3963; key_actions.py:244-357) ---- */

void app_key_box_next(App *app);
void app_key_box_prev(App *app);
void app_key_box_move(App *app);   /* the arrow of key_ctx_keysym; Shift in key_ctx_state */
void app_key_box_resize(App *app); /* the arrow of key_ctx_keysym; Shift in key_ctx_state */
void app_key_box_delete(App *app);
void app_key_box_add(App *app);
void app_boxes_free(App *app);

void app_build_hitbox_editor(App *app, const char *parent); /* the hitbox part of _build_centre (1386-1452) */
void app_sync_hitbox_fields_to_ui(App *app);                /* _sync_hitbox_fields_to_ui (3798) */
size_t app_frame_slots(App *app, const char *out[8]);       /* _frame_slots (key_actions.py:245); APP_BOX_SLOT_ORDER strings */
void app_add_box_to_slot(App *app);                         /* _add_box_to_slot (3850) */
void app_on_hb_flags_changed(App *app);                     /* _on_hb_flags_changed (3909) */
void app_on_hb_lift_changed(App *app);                      /* _on_hb_lift_changed (3928) */
bool app_nudge_box(App *app, int dx, int dy, int dw, int dh, const char *what); /* _nudge_box (key_actions.py:287) */

/* ---- app_dock.c, stage 4: the player, the timelines, the frame fields, the live readout (app.py:1751-1883,
 * 2716-2853, 2927-3383) ---- */

void app_build_dock(App *app, const char *parent);
void app_schedule_live_readout(App *app);
void app_refresh_move_timeline(App *app);
/* _current_frames: the CGFrame items of the whole animation strip (into the sequences), NULL and 0 for none; the caller frees
 * the array. The strip is every animation state of the current move, in play order, each with its split declarations
 * (app_rebuild_strip); with no strip it is the one state current_seq names. current_frame_idx counts over all of it. */
CGFrame **app_current_frames(const App *app, size_t *n);
/* The frames of the state under the cursor alone (its split declarations included), a slice of the strip, for work on
 * "the current state": its duration, timing summary, cancel panel. NULL and 0 for none; the caller frees the array. */
CGFrame **app_state_frames(const App *app, size_t *n);
/* The frames of the animation state (group, anim), its split declarations included as the strip counts them (into the
 * sequences); NULL and 0 when the character has no such state. The caller frees the array. */
CGFrame **app_anim_frames(const App *app, int64_t group, int64_t anim, size_t *n);
/* The flat index of the first frame of the state under the cursor. */
int64_t app_current_state_first_frame(const App *app);
/* The first frame of the strip state current_action names (0 when it is not in the strip). */
int64_t app_action_first_frame(const App *app);
/* Frame idx of the strip as a step of a state: the state (group, anim), the 1-based step in its frames (app_anim_frames)
 * and how many earlier parts of the strip play the same state that far (0 for its first). False outside the strip. */
bool app_strip_frame_step(const App *app, int64_t idx, int64_t *group, int64_t *anim, int *step, int *nth);
/* Rebuilds app->strip_states for the current state, move and version (the tree entry's non-effect animation states that
 * the version plays, once each), and puts the cursor back in range. Empty strip: the current state alone. On an entry
 * split into a Ground and an Air branch the strip is one branch's (state_groups_strip_items): app->strip_branch when it
 * plays the current state, else the branch that plays it, Ground first; app->strip_branch is set to the branch shown. */
void app_rebuild_strip(App *app);
/* A move or version was picked: the strip for it is built whatever state is current (the current one when it is part of it,
 * else the strip's first), and the cursor goes to the strip's first frame, current_action following it. The hit row, the
 * move and the version stay as they are. */
void app_open_strip(App *app);
/* Puts the Action box on current_action when the list shows it (no selection is made). */
void app_sync_action_choice(App *app);
/* The tree entry of the current move (app->tree_prefer first, when it holds the current state), NULL for none. */
const SgEntry *app_current_tree_entry(const App *app);
/* The tree entry with this key, NULL for none. */
const SgEntry *app_tree_entry_by_key(const App *app, const char *key);
/* A move entry of the tree was picked whatever its kind of row (a movelist row with no state of its own, a throw, a move
 * that only the tree has): when it has an animation state its strip holds, that state is opened, the strip is the
 * entry's, and the cursor is on the strip's first frame. False (nothing changed) when it has none. */
bool app_open_tree_entry(App *app, const SgEntry *entry, bool sync_hit);
/* A branch of a split move entry was picked (`branch` SG_BRANCH_GROUND or SG_BRANCH_AIR; 0 is app_open_tree_entry, which
 * opens the Ground branch of a split entry): its first state is opened, the strip is that branch's and the cursor is on its
 * first frame. False (nothing changed) when the entry has no such branch or the branch no state. */
bool app_open_tree_branch(App *app, const SgEntry *entry, unsigned branch, bool sync_hit);
/* The tree key of an editor move and of a catalog move; malloc'ed. */
char *app_editor_move_key(const EdMove *em);
char *app_catalog_move_key(const McMove *mv);
CGFrame *app_current_frame(App *app); /* _current_frame: clamps current_frame_idx; NULL for none */
void app_sync_frame_to_ui(App *app);
void app_duplicate_current_frame(App *app);
void app_delete_current_frame(App *app);
void app_refresh_timeline(App *app);
void app_first_frame(App *app);
void app_last_frame(App *app);
void app_prev_frame(App *app);
void app_next_frame(App *app);
void app_toggle_play(App *app);
void app_stop_play(App *app);
void app_dock_free(App *app);
/* Read-only runtime playback of the selected move. */
void app_open_move_preview(App *app);
/* As app_open_move_preview, with the shot file `stem` ("shl00_01") highlighted (its lanes and parts); NULL: none. */
void app_open_move_preview_shot(App *app, const char *stem);
/* Highlights the shot file `stem` in the open window (NULL or "" clears it); false when no window of a move with shots is
 * open for the selected move. app_move_preview_highlighted: the stem now highlighted, NULL for none. */
bool app_move_preview_highlight(App *app, const char *stem);
const char *app_move_preview_highlighted(const App *app);
/* The dummy's distance D of the open window (the dragged one while the mouse holds it); NAN when the window has no dummy. */
double app_move_preview_distance(const App *app);
void app_close_move_preview(App *app);
void app_move_preview_seek(App *app, int64_t tick);
int64_t app_move_preview_total(const App *app);
int64_t app_move_preview_ticks(const App *app); /* the strip's ticks: the move's total, or more for a move with shots */
int64_t app_move_preview_tick(const App *app);
/* Caller frees the text. NULL when the tick has no countdown. */
char *app_move_preview_countdown_text(const App *app, int64_t tick);
void app_move_preview_summary(App *app, const GenRow *live_row);
/* The model of the open "Preview whole move" window when it shows the editor move em; NULL otherwise (no window, a
 * ground throw, another move). */
const MovePreview *app_move_preview_model_of(const App *app, const EdMove *em);

void app_flush_live_readout(App *app);   /* _flush_live_readout (2725); also jobs (5169) */
void app_refresh_live_readout(App *app); /* _refresh_live_readout (2738); also on_theme (928) */
void app_set_folded_groups(App *app, const StrList *names); /* set_folded_groups (5680); also restore_state (5661) */
void app_on_timeline_click(App *app, double x);             /* _on_timeline_click (3216): a plain press on the blocks */
/* The x layout of the strip: edges[i] is where block i starts and edges[n] where the last one ends (a frame of 0 ticks
 * has no width). Blocks keep their share of view_w when each share is at least min_px; a narrower one gets min_px and
 * the others share what is left; when n blocks of min_px do not fit in view_w every block is min_px wide and the strip
 * is wider than the view. *total_w is the right end. Used by the drawing and by the click. */
void app_timeline_layout(const int64_t *durs, size_t n, double view_w, double min_px, double *edges, double *total_w);
/* The block under canvas x (the last one past the end, the first one before the start); n when no frame has ticks. */
size_t app_timeline_block_at(const double *edges, const int64_t *durs, size_t n, double x);
void app_timeline_key(App *app, int kind);                  /* strip keys: 0 Left, 1 Right, 2 Ctrl+Left, 3 Ctrl+Right */
/* A press on the strip at canvas (x, y): in the band above the blocks it picks the bracket there (its blocks become the
 * range, the cursor goes to its first); on the blocks it moves the cursor to the block under x (the tick under x too)
 * and, with extend (Shift held), makes the range run from the anchor to that block, else makes it that block alone.
 * On a shot row's strip it moves the shot's cursor. app_on_timeline_click is the press on the blocks without Shift. */
void app_on_timeline_press(App *app, double x, double y, bool extend);
/* Scrubbing: after a press on the blocks (not on a bracket), a drag with the left button moves the cursor to the block
 * (and tick) under the pointer, the canvas following; the range stays as the press made it. Release ends it. */
void app_on_timeline_scrub(App *app, double x);
void app_on_timeline_release(App *app);
/* Strip Selection: a contiguous range of blocks (flat frame indices of app_current_frames) kept beside the cursor. On a
 * strip other than the one the range was made on (another character, move, or a change of the strip's blocks) the
 * range is the cursor's block alone. With no frames: first and last are -1 and the count 0. Every command but Paste
 * Boxes and the group edit of a box (app_group_edit.c) acts on the cursor's frame. */
int64_t app_strip_sel_first(const App *app);
int64_t app_strip_sel_last(const App *app);
size_t app_strip_sel_count(const App *app);
bool app_strip_sel_has(const App *app, int64_t idx);
/* The range becomes the cursor's block, which is also the anchor. */
void app_strip_sel_reset(App *app);
/* The range runs from anchor to end (clamped into the strip); the cursor is not moved. */
void app_strip_select(App *app, int64_t anchor, int64_t end);
/* A bracket of the band above the strip's blocks: blocks first..last (flat indices), the startup frames of a state, one
 * active run (run counts them from 1 in the state) or the recovery frames. */
enum { APP_BRACKET_STARTUP, APP_BRACKET_ACTIVE, APP_BRACKET_RECOVERY };
typedef struct {
    int64_t first, last;
    int kind, run;
} AppStripBracket;
typedef VEC(AppStripBracket) AppStripBrackets;
/* The band's brackets, left to right: for each state of the strip that its timing (the numbers of the timing line)
 * calls an attack, its startup, each active run and its recovery; none on a shot row. The caller frees the vector. */
AppStripBrackets app_strip_brackets(App *app);
/* A right click on the strip at canvas x: the cursor goes to the block under x (the range is kept when that block is in
 * it, else it becomes the block) and, when post, the strip's menu (app->strip_menu: Duplicate Frame, Delete Frame, Copy
 * Boxes, Paste Boxes, the checkbutton Edit Selected Frames Together) opens at the screen point (x_root, y_root). False
 * on a shot row or where there is no block. */
bool app_strip_context(App *app, double x, int x_root, int y_root, bool post);
/* Copy Boxes: the cursor frame's FrameBox reference is remembered with its character (in the editor, not the system
 * clipboard). Paste Boxes: every frame of the range names that FrameBox, as one undo step; no box data is written, the
 * frames share the row as the game's data shares rows (the box form's Clone Shared on Edit separates them on an edit).
 * Refused, with the reason in the status line, on the shot view, with nothing copied, and for a copy of another
 * character. Both: Ctrl+Shift+C / Ctrl+Shift+V on the strip, the strip's menu and the Edit menu. */
void app_copy_boxes(App *app);
void app_paste_boxes(App *app);
/* How many frames of the character name FrameBox fb_idx (c_data_frame_box_uses); *outside (may be NULL) gets how many of
 * them lie outside the strip's range. The strip marks the blocks that share the cursor frame's FrameBox when it holds a
 * box and has another use; the box form's share label reads the count outside the range. */
size_t app_strip_box_uses(App *app, int64_t fb_idx, size_t *outside);
/* Shift+Left (-1) / Shift+Right (+1): the cursor moves one drawn block that way (no wrap) and the range runs from the
 * anchor to it; the canvas and the fields follow. Nothing on a shot row or a strip with no frames. */
void app_strip_sel_extend(App *app, int delta);

/* ---- app_group_edit.c: an edit of a box on every selected frame of the strip (Strip Selection, stage 2) ---- */

/* app_group_targets' flags: make the clones (without it nothing changes, the counts say what would be cloned); stop at
 * the FrameBoxes (an edit of the slot's HitBox ID, which changes no HitBox) */
enum { APP_GROUP_UNSHARE = 1, APP_GROUP_FRAME_BOXES = 2 };
/* The switch "Edit Selected Frames Together" (a checkbutton in the Edit menu, named "group_edit" for app_menu_entry, and
 * in the strip's menu; remembered as "group_edit" in the state file; on by default). Off, every edit acts on the frame
 * on show only. */
#define APP_GROUP_EDIT_LABEL "Edit Selected Frames Together"
bool app_group_edit_on(App *app);
/* The distinct FrameBoxes and HitBoxes of slot on the strip's selected frames. 0: no group edit (the switch is off, the
 * range is one block or does not hold the cursor, the slot is push_box, the shot view, no data): the caller edits the
 * frame on show as before. -1: refused, the reason in why (a table that cannot take the clones, a HitBox not in the
 * table); nothing changed. 1: *out is filled (free it with app_group_targets_free). A selected frame whose FrameBox has
 * nothing in the slot is skipped. With Clone Shared on Edit on, a FrameBox that a frame outside the selection also
 * names is cloned once and every selected frame that named it names the clone; then a HitBox of the slot that any other
 * FrameBox (or another slot of these) names is cloned once and the slot of every FrameBox of the edit that named it
 * names the clone; so the edit changes no frame outside the selection. Without APP_GROUP_UNSHARE the counts say what
 * would be cloned and nothing changes. */
int app_group_targets(App *app, const char *slot, unsigned flags, AppGroupTargets *out, char *why, size_t why_n);
void app_group_targets_free(AppGroupTargets *t);
/* The undo step's name of a group edit: "move atk box on 8 frames" (valid until the next call). */
const char *app_group_undo_name(const char *verb, const char *slot, size_t frames);
/* The status line after a group edit: "Moved atk box on 8 frames (2 FrameBoxes; 1 cloned because frames outside the
 * selection use it; 1 frame has no box in this slot). Ctrl+Z to undo." past is the verb as the line starts it. */
void app_group_status(App *app, const char *past, const char *slot, const AppGroupTargets *t);
void app_group_edit_free(App *app); /* the drag's targets */
/* A change of the HitBoxes' own numbers (x, y, half-width, half-height; the nudge's and the drag's) from each target's
 * orig: false, with the refusal in the status line naming the first frame whose box would leave the box form's range
 * (X and Y -2048 to 2048, Half-W and Half-H 1 to 2048; only the changed fields are checked). what is the step's verb. */
bool app_group_delta_fits(App *app, const AppGroupTargets *t, const char *slot, const char *what, int64_t dx,
                          int64_t dy, int64_t dw, int64_t dh);
/* Each target HitBox becomes its orig plus the change. */
void app_group_apply_delta(App *app, const AppGroupTargets *t, int64_t dx, int64_t dy, int64_t dw, int64_t dh);
/* After a group edit: the frame's fields, the strip's marks and the share label when it cloned rows, else the box form. */
void app_group_refresh(App *app, const AppGroupTargets *t);
/* The canvas drag of a range, at its first motion past the click slop: app_group_targets with the clones, kept in
 * app->group_drag_targets (app->group_drag set). 0: no group drag (the drag edits the frame on show as before); -1:
 * refused, the reason in the status line, nothing changed. Clones count as a change of the drag (drag_moved). */
int app_group_drag_begin(App *app);
/* A motion of a group drag: shown is the new box the drag gives the frame on show (HitBox shown_hb); every target
 * becomes its value at the drag's start plus the same change. False: the change would take a box out of the form's
 * range (the status says which frame), and the boxes keep the last motion's values. */
bool app_group_drag_motion(App *app, int64_t shown_hb, const HitBox *shown);
/* The release: when the group drag changed something, the step's name ("move atk box on 8 frames", valid until the next
 * call), the form, the strip and the status refreshed; NULL otherwise. Ends the group drag either way. */
const char *app_group_drag_end(App *app, bool moved);
int64_t app_frame_dur(const App *app, const CGFrame *fr);   /* _frame_dur (2940) */
int64_t *app_current_invuln_spans(App *app, size_t *n);     /* _current_invuln_spans (2971): n (start, end) pairs, malloc'ed */
void app_advance_ticks(App *app, int64_t ticks);            /* _advance_ticks (3297) */
void app_next_tick(App *app);                               /* next_tick (3293) */
void app_on_frame_fields_changed(App *app);                 /* _on_frame_fields_changed (3031) */

/* ---- app_sound.c: the name of the frame's sound, Rename... and Play ---- */

/* the label and the buttons in the frame form's Sound group */
void app_sound_build(App *app, const char *group);
/* the label and the buttons for the frame on show */
void app_sound_refresh(App *app);
/* what a se value of the loaded character asks for, "voice: Hadouken" or "effect: swing, light"; "" for nothing.
 * Malloc'ed. */
char *app_sound_name_of(App *app, int64_t se);
/* the folder the names are read from and written to; NULL: SOUND_NAMES_DIR under the repository (the tests name a copy) */
void app_sound_set_names_dir(App *app, const char *dir);
/* the Rename... window for the sound on show; its Save (false: nothing open, or refused and reported) */
void app_sound_rename_open(App *app);
bool app_sound_rename_ok(App *app);
/* Play: the sound on show made and handed to Windows without waiting; false: no sound, or reported */
bool app_sound_play(App *app);
void app_sound_free(App *app);
void app_on_spawn_toggled(App *app);                        /* _on_spawn_toggled (3066) */

/* ---- app_inspector.c, stage 4: the inspector notebook (app.py:1454-1750; key_actions.py:59-74) ---- */

void app_build_inspector(App *app, const char *parent);
void app_key_inspector(App *app, int delta);
void app_key_inspector_next(App *app);
void app_key_inspector_prev(App *app);
void app_inspector_free(App *app);

/* ---- app_projectiles.c: the inspector's Projectiles tab (docs/superpowers/specs/2026-12-03-move-projectiles-view-design.md, part 4) ---- */

/* Adds the tab when the selected move's tree entry has a shot (an "fx" state), removes it when it has none, and
 * rebuilds its blocks when the move changed, when the tab is the selected one, or when force is true. */
void app_refresh_projectiles(App *app, bool force);
void app_projectiles_free(App *app);
/* The previews the tab built for itself so far (it builds one, once per move, only while it is the selected tab and
 * no "Preview whole move" window shows the move), and how long the last one took in seconds. For the tests. */
int app_projectiles_preview_builds(const App *app);
double app_projectiles_preview_secs(const App *app);
/* True when the selected move spawns a shot (the tab lists one); cached per move and tree. */
bool app_projectiles_move_has_shots(App *app);
/* The shot files ("shl00_01") the move mv spawns under the tree entry e, as the Projectiles tab lists them, appended to
 * stems in that order; calls gets, for each, the first set call that spawns it ("sp_shinkuu (s_pl00.c:1563)") or "". */
void app_projectiles_shot_files(App *app, const SgEntry *e, const McMove *mv, StrList *stems, StrList *calls);

/* ---- app_shots.c: a move's shots on the canvas (the same design, part 5) ---- */

/* A row a shot showed in the preview, as a step of a state: the row, the state, the 1-based step in the state's
 * frames (app_anim_frames) and the frame box the run read on it. owners: the states that hold this row on this step. */
typedef struct {
    int32_t row, box_no;
    int64_t group, anim;
    int step;
    int owners;
} AppShotSeen;
typedef VEC(AppShotSeen) AppShotSeenVec;
/* The states that show `row` of d, each with its step (appended to out): a state's frames are its rows from its first
 * one, on through each END's jump (d->loop) until a jump comes back to a row already walked, as app_anim_frames chains
 * a state's sequences. A state counts only when its frame in the editor on that step is the row's frame. When some
 * states hold the row before any jump, only those count. */
void app_shots_row_owners(App *app, const FdPlDatCharData *d, int32_t row, AppShotSeenVec *out);
/* The move's preview the shots are read from, one cache for the canvas and the Projectiles tab: the open "Preview
 * whole move" window's when it shows the move, else the one built here, only when build is true, once per move,
 * character, loaded data and staged source; kept until one of them changes. *data is the row table the preview ran on;
 * the caller frees *tmp when it is set (frame_data_free, then free). NULL when there is none; *why then says why when
 * it is known. */
const MovePreview *app_shots_model(App *app, bool build, const FdPlDatCharData **data, FdPlDatCharData **tmp,
                                   const char **why);
/* Drops the cached preview when it is of another move or data. */
void app_shots_model_check(App *app);
/* Draws on the canvas the shots of the selected move alive on the tick of the strip's current frame (while the Shots
 * switch is on), or the selected shot row's tick: their sprites and attack boxes placed against the fighter at the
 * canvas origin (ox, oy) with the dot scales sx, sy. Read-only items tagged "shot" (with "shot_sprite", "shot_box" or
 * "shot_note"). False when a redraw must stop (a sprite too large). */
bool app_shots_draw(App *app, double ox, double oy, double sx, double sy, bool face_right);
/* A click at canvas (x, y) on a drawn shot part selects the tree row of the state it shows; false when no part is
 * there. */
bool app_shots_click(App *app, double x, double y);
/* The shot parts the last redraw drew at a place, and those it could not place, for the tests. */
size_t app_shots_drawn(const App *app);
void app_shots_forget_parts(App *app);
/* True when the canvas draws the shots of the move (the switch is on and the move has one): a tick inside a frame
 * changes the picture. */
bool app_shots_follow_ticks(App *app);
/* The preview tick whose shots the last redraw drew; -1 when it drew none (for the tests). */
int32_t app_shots_tick(const App *app);
void app_shots_free(App *app);
/* ---- the preview window's stage (app_move_preview.c): the same drawing on that window's canvas ---- */
/* Draws, on the canvas `canvas`, the works of m alive on preview tick `tick`, with the stage's origin (world x 0, y 0) at
 * canvas (ox, oy) and the dot scales sx, sy: sprites at their positions, attack boxes in the editor's colours when `boxes`
 * is set (a part with no sprite always shows its boxes, with its name). A work whose position is not known is not drawn:
 * a note with its name stands apart (tag "shot_note"). Items are tagged "shot" and "shot_sprite", "shot_box", "shot_name"
 * or "shot_note". False when a redraw must stop (a sprite too large). */
bool app_shots_draw_stage(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                          const MovePreview *m, const FdPlDatCharData *d, int32_t tick);
/* What the stage adds to the drawing of the works: contacts fills the attack box (the slot of MovePreviewContact) of each
 * work that touched the dummy on `tick` (m->contacts), whatever the Boxes switch says, tagged "shot_contact";
 * highlight_stem outlines every part of the works of that shot file with a heavy line, tagged "shot_highlight" (NULL: none). */
typedef struct {
    bool contacts;
    const char *highlight_stem;
} AppShotsMarks;
bool app_shots_draw_stage_marked(App *app, const char *canvas, double ox, double oy, double sx, double sy, bool boxes,
                                 const MovePreview *m, const FdPlDatCharData *d, int32_t tick, const AppShotsMarks *marks);
/* The sprite of fr at canvas (x, y) on `canvas`, as app_canvas_sprite_at on the Move workspace's. */
bool app_shots_sprite_at(App *app, const char *canvas, const CGFrame *fr, bool flip, double sx, double sy, double x,
                         double y, const char *tags, double bbox[4]);
/* 0: the shot's track is not alive on the tick; 1: alive, its position not known (draw_tick draws no part of it); 2: alive
 * and placed. */
int app_shots_track_state(const MovePreviewShot *s, int32_t tick);
/* How the track ended, for a lane's end: "freed", "left screen", "lost: <reason>", "cut" or "run ended". */
void app_shots_end_label(const MovePreviewShot *s, char *out, size_t n);
/* ---- the shot row: a "shot" item of the move tree (key: the shot file's stem) plays that shot on the canvas ---- */
/* The ticks of the selected shot row's strip: the first tick of the file's first work to the last tick of its last
 * (tail included), the tick the cursor is on, and the move's length in ticks; preview ticks, counted from 0 (the strip
 * and the Projectiles tab show them counted from 1). */
typedef struct {
    int32_t first, last, cur, total;
} AppShotRow;
/* Opens the shot row `item` of entry e: its strip and canvas show the shot from its first tick. */
void app_shots_open_row(App *app, const SgEntry *e, const SgItem *item);
/* True while the move tree's selected row is the shot row opened last: the strip and the canvas show it. */
bool app_shots_row_active(App *app);
/* The selected shot row's ticks; false when it has none (the move is not modeled, or the run made no work of it). *kinds
 * (when kinds is not NULL; the caller frees it) gets one byte per tick from first: 2 when a work alive on it has an
 * attack box, 1 when one is alive, else 0. */
bool app_shots_row_ticks(App *app, AppShotRow *out, unsigned char **kinds);
/* Moves the shot row's cursor: SHOT_ROW_SET to tick n, SHOT_ROW_STEP by n ticks (wrapping), SHOT_ROW_PLAY n ticks
 * on (looping with the Loop switch, else stopping the play on the last tick); then redraws the strip and the canvas.
 * False when no shot row is shown (nothing is done). */
enum { SHOT_ROW_SET, SHOT_ROW_STEP, SHOT_ROW_PLAY };
bool app_shots_row_move(App *app, int how, int64_t n);
/* Draws the shot row's tick on the canvas: every work of its file alive on the tick and, while the move lasts, the
 * fighter's sprite with the frame the preview shows, against the fighter's place on the shot's first tick at (ox, oy).
 * False when a redraw must stop. */
bool app_shots_draw_row(App *app, double ox, double oy, double sx, double sy, bool face_right);
/* app_canvas.c: draws the sprite of fr with its origin at canvas (x, y), tagged `tags`; bbox gets its rectangle (x0 >
 * x1 when nothing is drawn). False when the image would be too large (printed). */
bool app_canvas_sprite_at(App *app, const CGFrame *fr, bool face_right, double sx, double sy, double x, double y,
                          const char *tags, double bbox[4]);
/* A work's scale (kx, ky: scale.x, scale.y), its turn ang (rot[2], 65536 to a circle) and the dots from its position
 * it turns about (rot_ofs_x, rot_ofs_y), as src/disp.c:540-562 takes them. */
typedef struct { double kx, ky; int32_t ang; int ofs_x, ofs_y; } AppSpriteXform;
/* The frame's SPR_PRM record (zm_x, zm_y, ang, ofs_x, ofs_y, flip) when it has one (cg_zoom not 0, src/disp.c:555). */
bool app_canvas_frame_prm(const App *app, const CGFrame *fr, int64_t prm[6]);
/* As app_canvas_sprite_at, with the sprite sized and turned as the game draws a work with xf (and the frame's SPR_PRM
 * record) and mirrored about its position when flip; nothing is drawn (bbox empty) at a size of 0. The images are
 * cached with the others; app_canvas_xform_builds counts the ones made. */
bool app_canvas_sprite_xform_at(App *app, const CGFrame *fr, bool flip, const AppSpriteXform *xf, double sx, double sy,
                                double x, double y, const char *tags, double bbox[4]);
size_t app_canvas_xform_builds(void);

/* ---- app_hit_data.c, stage 4: the HitData fields (app.py:3968-4250) ---- */

void app_sync_whiff_special_ui(App *app);
void app_sync_hit_data_to_ui(App *app);
void app_hit_data_free(App *app);

HitData *app_current_hit_data(App *app); /* _current_hit_data (3968); NULL: None */
bool app_on_hit_data_changed(App *app);  /* false when a pending form edit is invalid */
void app_on_vector_slider(App *app);     /* _on_vector_slider (4087) */
void app_apply_kd_preset(App *app);      /* _apply_kd_preset (4185) */
void app_on_bounce_changed(App *app);    /* _on_bounce_changed (4222) */
/* "Against an Airborne Opponent" (air_hit_rules, src/pl_bounce.c; kept in the hit row's BounceRule) */
extern const char *const APP_AIR_LEVELS[3]; /* Both versions, Light version, Heavy version */
extern const char *const APP_AIR_DOWNS[3];  /* the hit row's own reaction, soft knockdown, hard knockdown */
void app_on_air_changed(App *app);       /* a field of the block was edited */
/* "Also Decided Outside This Hit Row": what lib/hit_audit.h finds for the hit row and state on show */
#define APP_AUDIT_NONE "Nothing found: the hit row and the rules on this tab decide this hit."
void app_sync_hit_audit(App *app);
void app_on_air_level_selected(App *app); /* the Version choice: the fields show that version */
/* The airborne rule of the version on show for the current hit row, NULL when it has none; mutable for the canvas's
 * drag, which goes through app_air_launch_set. */
const BounceAir *app_air_shown(const App *app);
void app_air_launch_set(App *app, int64_t vector, int64_t power); /* the canvas's drag of the arrow's tip */
/* "Against a Grounded Opponent" (ground_hit_rules, src/pl_bounce.c; kept in the hit row's BounceRule): the same form
 * as the airborne block, with its own Version choice */
void app_on_ground_changed(App *app);
void app_on_ground_level_selected(App *app);
const BounceAir *app_ground_shown(const App *app); /* the grounded rule of the version on show, NULL when none */

/* ---- app_cancel.c, stage 4: the bounce and cancel fields and the physics readouts (app.py:4251-4456) ---- */

void app_sync_cancel_to_ui(App *app);
void app_update_physics_readouts(App *app);
void app_cancel_free(App *app);

void app_on_cancel_changed(App *app);         /* _on_cancel_changed (4345) */
void app_on_cancel_separate_changed(App *app);
void app_on_rbeat_changed(App *app);           /* reverse beat on/off or percent: the character's override row */
void app_on_rbeat_default_changed(App *app);   /* reverse beat "Use Default": removes or writes the override row */
void app_on_chains_changed(App *app);          /* "Chains": writes or removes the character's row of chain_off_rules[] */
void app_on_from_add(App *app);                /* "Add From": the selected normal may be cancelled into from the source */
void app_on_from_remove(App *app);             /* "Remove From": drops the selected normal's rows for the source */
void app_apply_normal_whiff_table(App *app);  /* _apply_normal_whiff_table (4377); also the Gauge workspace (1948) */
void app_apply_special_whiff(App *app);       /* _apply_special_whiff (4386) */

/* ---- char_panel.c, stage 5: the Character workspace (char_panel.py, app.py:1884-1899) ---- */

int app_char_columns(int width);
void app_build_character_workspace(App *app, const char *page);
void app_refresh_src_panels(App *app, bool rebuild);
void app_refresh_character_panel(App *app, bool rebuild);
void app_char_layout(App *app, bool force, int width_override); /* <= 0 reads char_box width */
/* _char_commit and _char_commit_const up to _stage_op: true when *op is to be staged (op->key is ident). A bad
 * property value refreshes the panel; a bad constant is marked and reported in the status. */
bool app_char_field_op(App *app, const char *ident, SrcOp *op);
void app_char_panel_free(App *app);

/* ---- app_assists.c, stage 5: the Assists & Timers workspace (app.py:1900-1919, 4471-4763) ---- */

enum { APP_SRC_DEBOUNCE_MS = 500 }; /* SRC_DEBOUNCE_MS (app.py:186) */
void app_build_assist_workspace(App *app, const char *page);
void app_refresh_assist_panel(App *app);
char *app_assist_ctx_text(const App *app); /* for tests: the kept slots' jump contexts, one line each; malloc'ed */
void app_assist_changed(App *app, const char *slot, const char *field, bool has_entry, int64_t entry);
void app_timer_changed(App *app, const char *macro);
bool app_stage_op(App *app, const SrcOp *op);
void app_jump_to_assist_move(App *app, const char *slot);
void app_jump_to_macro(App *app, const char *macro, bool has_level, int64_t level);
void app_assists_free(App *app);

/* ---- app_movelist.c, stage 5: the Movelist workspace and the overrides (app.py:1920-1930, 4768-4935) ---- */

void app_build_movelist_workspace(App *app, const char *page);
void app_refresh_override_panel(App *app);
void app_refresh_movelist_table(App *app);
void app_apply_overrides_to_page(App *app);
void app_override_field_edited(App *app, const char *field);
void app_override_flag_edited(App *app, const char *flag);
void app_override_traits_edited(App *app);
void app_movelist_free(App *app);

/* ---- app_gauge.c, stage 5: the Tables workspace (app.py:1931-2019) and its attack rows ---- */

void app_build_gauge_workspace(App *app, const char *page);
/* Fills the attack rows table from the loaded character (nothing while one of its cells is being edited). */
void app_refresh_attack_table(App *app);
/* Go to Move (the button and Ctrl+Enter): the Move workspace with the tree's hit row of the attack row selected in the
 * Tables workspace (its first move, as Ctrl+P goes to it). Nothing but a status line when another workspace is shown,
 * no row is selected or no move uses the row. */
void app_attack_goto_move(App *app);
bool app_attack_row_goto_move(App *app, int64_t atck_no); /* false: no move uses it, or it is not in the tree */
/* One user of an attack row: a move tree entry with a hit row of it (entry and item; mv and vkey its catalog move and
 * version when the entry is an editor or catalog move; a catalog move's entry gives one user per version with a hit of
 * the row, all with the same entry and item; vkey NULL: the entry is no one version), or a catalog move and version
 * with a hit of the row that no such entry is (entry and item NULL: nowhere to go). label: the entry's name, with the
 * version for a catalog move's entry, or the move and version with ", not in the move tree"; owned. */
typedef struct {
    const SgEntry *entry;
    const SgItem *item;
    const McMove *mv;
    const char *vkey;
    char *label;
} AppRowUser;
typedef VEC(AppRowUser) AppRowUsers;
/* Every user of the attack row of the loaded character: the tree's entries in tree order (each once), then the catalog
 * moves and versions the tree does not list, in catalog order. Empty for a row out of range. The Used by column, Go to
 * Move and the hit form's Attack pick (app_select_atck_no) take its first element. */
AppRowUsers app_attack_row_users(const App *app, int64_t atck_no);
void app_attack_row_users_free(AppRowUsers *u);
/* A "Used by (N)" ttk::menubutton for the Tables workspace's selected row (form false) or the hit form's row (form
 * true): its menu, filled as it is posted, lists every user; an entry shows that user in the Move workspace with its hit
 * row selected. The caller packs it. */
const char *app_used_by_button(App *app, const char *parent, bool form);
void app_used_by_update(App *app); /* both buttons' "Used by (N)" for their rows */
/* app_apply_normal_whiff_table is app_cancel.c's (stage 4); app_gauge.c calls it. */
void app_gauge_free(App *app);
/* The attack rows table's columns, as the batch commands (app_tables_batch.c) read them: a number column is one of the
 * hit form's number fields with the form's range, a choice column one of its choices (Guard, Strength, Element,
 * Reaction Type, Bounce Property), the rest text (Row, Name, Used by). */
typedef enum { APP_ATTACK_TEXT, APP_ATTACK_NUMBER, APP_ATTACK_CHOICE } AppAttackKind;
typedef struct {
    const char *id, *heading;
    AppAttackKind kind;
    int lo, hi; /* a number column: the form's range */
} AppAttackColumn;
size_t app_attack_column_count(void);
const AppAttackColumn *app_attack_column(size_t c); /* NULL past the count */
size_t app_attack_column_index(const char *id);     /* SIZE_MAX when no column has the id */
/* The value of a cell: a number column's number as the form shows it; a choice's value (the guard bits, the strength
 * level, the element, the reaction type, the bounce rule's property); 0 for a text column or a row out of range. */
int64_t app_attack_value(const App *app, int64_t row, size_t c);
char *app_attack_value_text(const App *app, int64_t row, size_t c); /* what the cell shows; malloc'ed */
/* One value of a batch write. The Bounce Property column copies a whole bounce rule: bounce is the rule whose
 * property, two switches and height the row gets (NULL or property 0: the row has no rule). */
typedef struct {
    int64_t row;
    size_t column;
    int64_t value;
    const BounceRule *bounce;
} AppAttackWrite;
/* Writes every value, or none: each is checked first (the row exists, the column is a number or a choice, a number is
 * inside the form's range, a choice is one of its values). Refused: -1, nothing changed, the reason in the status line
 * and in why (may be NULL; the out-of-range values named with their rows: "Damage on Hit: 300 on row 0x03 is outside 0
 * to 255; nothing was changed."). Otherwise the number of rows whose data change; when that is not 0 the writes are one
 * undo step named step, the data are dirty (the bounce rules' too when one changed), the table and the hit form show
 * the new values and the Changes list follows. Bits outside a field (Throw Invuln's 0x3F, Knockback Power's 0x0F, On
 * Hit Base's 0x3F) keep their values, as in the form. */
int app_attack_rows_write(App *app, const AppAttackWrite *w, size_t n, const char *step, StrBuf *why);

/* ---- app_tables_batch.c: Scale Column, Copy and Paste Row Values on the selected attack rows (Tables, stage 2) ---- */

/* The buttons "Scale Column...", "Copy Row Values" and "Paste Row Values..." packed into the attack rows' bar. */
void app_build_attack_batch_buttons(App *app, const char *bar);
/* The attack rows' right-click menu (Scale Column..., Copy Row Values, Paste Row Values..., Go to Move), bound on the
 * table's view: a right click selects as movelist_table_point does, then posts it. */
void app_build_attack_batch_menu(App *app);
/* Scale Column...: the window for the selected rows (the caller checked there are some): the column (the number
 * columns; the column last clicked preselected), "Scale by" a percent (-100 to +1000, an optional sign and decimals;
 * rounded to the nearest whole number, halves away from zero; a row at 0 stays 0) or "Set to" a whole number, and a
 * preview of every row's old and new value (an unchanged row greyed, one out of the form's range in the error colour).
 * Apply is disabled while the input is not a number, nothing changes or any row is out of range (the window names the
 * rows and the range); it writes the changed rows as one undo step ("scale Damage on Hit by -10% on 12 rows", "set
 * Hitstop to 12 on 3 rows") through app_attack_rows_write, says what it did in the status line and closes. */
void app_attack_scale_open(App *app);
/* Copy Row Values: the selected row's values of every number and choice column (and its bounce rule) are remembered
 * with the character; the status line says so. The row's name and note are not. */
void app_attack_copy_row(App *app);
/* Paste Row Values...: the window for the selected rows (the caller checked a copy of this character exists and rows
 * are selected): a check button per field (the numbers ticked, the choices not), and per row what would change.
 * Apply writes it as one undo step ("paste row 0x12 onto 3 rows"); refused when the character changed since. */
void app_attack_paste_open(App *app);
/* Apply of the open window, as its button (false: refused or nothing open; the window says why). */
bool app_attack_batch_apply(App *app);
void app_attack_batch_close(App *app); /* closes the open window, if any */
void app_tables_batch_free(App *app);

/* ---- app_save.c, stage 6: Save (app.py:4465-4470, 4936-5086) ---- */

bool app_save_all(App *app); /* save_all: true when everything was saved */
bool app_save_recover(App *app); /* recover interrupted publication before reading repository data */
bool app_save_pending(const App *app);
void app_reload_character(App *app); /* File > Reload character and Ctrl+R */
void app_on_close(App *app);         /* window close and File > Quit: saves the state, then destroys the root */
void app_save_free(App *app);
/* What a Save of the pending edits would write, generated and not published (a draft, app_drafts.c): every writer of
 * Save on a private source mirror of root, without the preflight, the backup and the journal. */
typedef struct {
    SrcStage stage;    /* the mirror: each file at its path under stage.mirror; app_save_gen_free closes it */
    StrList rel;       /* the files generated, root-relative with '/' ("data/char_05.c"), in Save's order */
    bool code_changed; /* a src/ table, whiff or staged source file is among them */
} AppSaveGen;
/* false with *err (malloc'ed) when a writer failed; with_dat false leaves PLxx_DAT.BIN out */
bool app_save_generate(App *app, const char *root, bool with_dat, AppSaveGen *out, char **err);
void app_save_gen_free(AppSaveGen *g);

/* ---- app_drafts.c: unsaved edits kept in a draft per character ---- */

/* The folder of the drafts, char_XX under it (NULL: none is written or read). The start-up gives
 * <repo>/backups/move_editor/drafts only when it remembers state; the tests give a folder under test_tmp(). */
void app_drafts_set_dir(App *app, const char *dir);
/* Every refresh of the status bar (an edit, undo, redo, Save, load): with unsaved edits, the draft is written
 * APP_DRAFT_DELAY_MS after the last of them; with none, the character's draft is deleted. */
enum { APP_DRAFT_DELAY_MS = 3000 };
void app_drafts_note(App *app);
/* Writes the draft of the shown character now (deletes it when nothing is unsaved). False when it could not be written
 * (the status says why) or there is no folder. */
bool app_drafts_write_now(App *app);
/* The draft folder of a character (dir/char_xx), malloc'ed; NULL without a folder. */
char *app_drafts_path(const App *app, int char_id);
bool app_drafts_exists(const App *app, int char_id); /* a complete draft (its index is there) */
bool app_drafts_delete(App *app, int char_id);       /* true when none is left */
/* app_load_char's hooks: before the read (writes the shown character's draft unless discard), after it (restores the
 * loaded character's draft, when it has one and ok). */
void app_drafts_before_load(App *app, bool discard);
void app_drafts_after_load(App *app, bool ok);
/* Restores the shown character's complete draft as one undo step ("restore draft") and says so; the parts whose
 * files changed since the draft was written are not restored and reported. False when there was none to restore. */
bool app_drafts_restore(App *app);
/* "from a draft of 14:02" while the unsaved state came from a draft (until it is saved or clean); "" otherwise */
const char *app_drafts_from_text(const App *app);
/* File > Discard Draft: after one confirmation listing what is lost, the draft is deleted and the character reloaded
 * from the saved files. False when the modder said no or there was nothing to discard. */
bool app_drafts_discard(App *app);
/* The prompt of a character switch or reload with unsaved edits while drafts are on: keep them as a draft (Yes, the
 * default), discard them (No), or Cancel. */
typedef enum { APP_DRAFT_KEEP, APP_DRAFT_DISCARD, APP_DRAFT_CANCEL } AppDraftChoice;
AppDraftChoice app_drafts_ask_switch(App *app, int char_id);
void app_drafts_free(App *app);

/* ---- app_jobs.c, stage 6: Measure & Update Movelist, Rebuild EXE (app.py:5091-5224) ---- */

/* Measure & Update Movelist: the selected move (the Movelist workspace's row when it is on show, else the Move workspace's
 * move with all its versions), measure_movelists --moves; a selection that cannot be measured asks whether to measure the
 * whole character instead. Measure Whole Character: --chars, as app_start_measure (Update movelist (.ml) on Save). */
void app_measure_movelist(App *app);
void app_measure_whole_character(App *app);
/* Save, Rebuild & Measure: Save when anything is unsaved, Rebuild EXE when app_rebuild_needed says so after it, then the
 * measurement of the selection (its question first), with no box between the steps and one result at the end (a status
 * line, or app_report_error naming the step that failed). Cancel cancels the running step and the rest. */
void app_save_rebuild_measure(App *app);
bool app_chain_running(const App *app); /* a Save, Rebuild & Measure is under way */
void app_on_rebuild_exe(App *app);
bool app_measure_running(const App *app);
bool app_rebuild_running(const App *app);
void app_start_measure(App *app, int char_id);
/* Test in Game's temporary build as a job: builds root's ports/build and installs into prefix on a worker thread,
 * under the "Test" mutation the caller holds; the poll that takes the result calls app_test_build_done. False when it
 * did not start (the status and a box say why). */
bool app_start_test_build(App *app, const char *root, const char *prefix);
bool app_test_build_running(const App *app);
/* The status bar's Cancel: stops the running job. A measurement stops its game and writes nothing (its cancel file);
 * a build stops cmake --build (not while it installs). The job then ends as cancelled, with no message box. */
void app_jobs_cancel(App *app);
/* A failed build's message box: the first line of msg, the last 15 lines of the output after it, and a pointer to
 * the Output pane; malloc'ed. */
char *app_failed_build_text(const char *msg);
int app_jobs_live_workers(void); /* worker threads that have not returned yet (tests) */
void app_jobs_free(App *app);
/* What Try This Move (app_try.c) shares with Measure: the selection as Measure takes it (its JOB ids, its name, the
 * editor key of its move, or why it cannot be measured; the caller frees all four), the jobs that block a measurement
 * (their sentences), the installed EXE, and the run itself on the measurement's slot (false when it did not start). */
bool app_measure_selection(App *app, StrList *ids, char **name, char **key, char **why);
bool app_measure_may_start(App *app, const char *title);
bool app_measure_exe_installed(const App *app);
bool app_start_try_job(App *app, const StrList *ids, const char *name);

/* ---- app_try.c: Try This Move, the selected move measured on the unsaved data ---- */

void app_try_this_move(App *app);       /* the command (Build menu, key, the button beside the Live grid) */
void app_try_controls(App *app, bool busy); /* the button and the menu entry while a measurement runs */
/* app_jobs.c's poll: the run ended; elapsed is "m:ss". Restores the published files and shows the rows. */
void app_try_done(App *app, bool ok, bool cancelled, const char *msg, const char *elapsed);
void app_try_abandoned(App *app); /* the editor went away during the run: the journal stays for recovery */
void app_try_forget(App *app);    /* the Live grid shows the stored measured rows again */
void app_try_data_changed(App *app); /* an edit, undo, redo, Save or load: the tried rows no longer hold */
/* The tried row of em for the Live grid's [M] row, or NULL (rows of another move are dropped). */
const GenMeasured *app_try_row(App *app, const EdMove *em);
void app_try_mark(App *app, bool tried); /* the [M] label: "[M] unsaved data" in the accent colour, or "[M]" */
/* The Try This Move button and its "Against" drop-down (the character box's names, Abyss left out), gridded into the
 * Live grid's frame at row; the victim (0, Ryu: the game's default, no --p2) and its state key "try_against". */
void app_build_try_bar(App *app, const char *parent, const char *row);
void app_try_set_victim(App *app, int char_id);
void app_try_state_save(const App *app, PyJson *st);
void app_try_state_load(App *app, const PyJson *st);
void app_try_free(App *app);

/* app_mutation.c: serialize repository writers on the UI thread, including modal reentry. */
bool app_repository_lock(App *app);
void app_repository_unlock(App *app);
bool app_mutation_begin(App *app, const char *operation);
void app_mutation_end(App *app);
bool app_mutation_busy(const App *app);
void app_note_sources_saved(App *app);
bool app_rebuild_needed(const App *app);
bool app_mark_rebuild_needed(const App *app);
bool app_clear_rebuild_needed(const App *app);

/* ---- app_test_game.c, stage 6: Test in Game (app.py:5392-5557) ---- */

void app_test_in_game(App *app);
/* Push Edits to Game: the data edits sent to the running test game, which reads the character again; says why with
 * app_cannot when it cannot. */
void app_push_edits(App *app);
/* app_jobs.c, the push's job: replaces dat_to and page_to with dat_from and page_from through app->test_backup,
 * sends RELOAD char_id to the port of port_file and reports the game's answer. app_push_settle ends a running push and
 * joins its worker (before the journal is restored or freed). */
bool app_start_push_job(App *app, int char_id, const char *dat_from, const char *dat_to, const char *page_from,
                        const char *page_to, const char *port_file);
bool app_push_running(const App *app);
void app_push_settle(App *app);
bool app_test_game_running(App *app);
/* The whole preparation on the calling thread, a source build included (the tests' synchronous form; Test in Game
 * runs the build as a job). err, when set, is the caller's. */
bool app_prepare_temp_test_patch(App *app, bool include_src_c, char **err);
/* app_jobs.c's poll calls it with the test build's result: on success the runtime is published, the live sources are
 * restored and the game starts; otherwise every file is restored and the failure is reported. */
void app_test_build_done(App *app, bool ok, bool cancelled, const char *msg);
/* The editor goes away during the test build: the journal stays on disk for the next start's recovery. */
void app_test_build_abandoned(App *app);
bool app_restore_temp_test_patch(App *app);
bool app_test_recover(App *app);
bool app_test_pending(const App *app);
void app_stop_test_for_close(App *app);
void app_test_game_free(App *app);

/* ---- app_dialogs.c, stage 6: the backup and git windows (app.py:5225-5391) ---- */

void app_open_backup_dialog(App *app);
void app_open_git_dialog(App *app);
void app_dialogs_free(App *app);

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
