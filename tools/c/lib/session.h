/* session: what the move editor keeps between runs and how it meets the display (tools/move_editor/session.py; no Tk,
 * no editor state).
 *
 * session_load_state and session_save_state: a small JSON next to the editor (editor_state.json, listed in .gitignore).
 * A missing, damaged or foreign file reads as "nothing remembered"; a value of the wrong type is dropped, never
 * trusted. The key "balance_doc" (the move editor's switch "Write changes to the balance document") is kept when it
 * is a boolean.
 * session_enable_dpi_awareness: asks Windows not to scale the window as a bitmap, so the text is not blurry on a scaled
 * display. It must run before the first Tk window exists.
 * session_sane_scaling: the Tk scaling (pixels per point) kept inside a range that cannot make the window unusable.
 * session_fit_geometry: a remembered window rectangle moved back on screen when the screen is now smaller.
 *
 * Paths are in the encoding of the util file helpers. Where the C differs from the Python:
 *  - a state file that pyjson_loads cannot hold (a number beyond int64, a lone surrogate escape: see pyjson.h) reads as
 *    nothing remembered, where the Python would drop only that value;
 *  - session_clean_state also drops a string that is not valid UTF-8, which pyjson_dumps could not write, and keeps
 *    "group_edit", a boolean the Python has no field for (the editor's Edit Selected Frames Together), and
 *    "try_against", a character id 0 to 0x3A (the victim of the editor's Try This Move);
 *  - session_fit_geometry takes w, h, x and y as numbers or booleans (a float is cut towards zero) and stops the
 *    program on anything else, also on a window that is not an object; the Python's int() would also read a string;
 *  - session_save_state writes a temp file of its own process, path + ".<process id>.tmp", where the Python's name is
 *    path + ".tmp": two editors closing at once do not write or delete each other's temp file;
 *  - the DPI calls are Windows' own, so there is no platform argument. */
#ifndef MVC2TOOLS_SESSION_H
#define MVC2TOOLS_SESSION_H

#include <stdbool.h>

#include "pyjson.h"

#define SESSION_STATE_NAME "editor_state.json"
#define SESSION_STATE_VERSION 1
#define SESSION_SCALING_MIN 1.0
#define SESSION_SCALING_MAX 4.0
#define SESSION_SCALING_DEFAULT (96.0 / 72.0) /* 96 dpi is Tk's 1.333; 4.0 is 288 dpi (300 %) */
#define SESSION_MIN_W 1200                    /* the window's minsize */
#define SESSION_MIN_H 740

/* The current inspector tab a remembered tab name stands for: the tab an old, merged-away name went into, else name
 * itself (the same pointer; NULL gives NULL). */
const char *session_inspector_tab_name(const char *name);
/* <repo_root>/tools/move_editor/editor_state.json, malloc'ed. */
char *session_default_path(const char *repo_root);

/* Only the fields this version knows, each with the right type and range, as a new object the caller frees with
 * pyjson_free; an empty object when raw is NULL or not an object. */
PyJson *session_clean_state(const PyJson *raw);
/* The remembered state, cleaned; an empty object when path is NULL or the file is missing, cannot be read, is damaged
 * or is not of this version. The caller frees it. */
PyJson *session_load_state(const char *path);
/* Writes the cleaned state and the version: a temp file (path + ".<process id>.tmp"), then a rename, so a crash
 * cannot leave half a file. False when path is NULL or the file cannot be written: remembering must never stop the
 * editor closing. */
bool session_save_state(const char *path, const PyJson *state);

typedef struct {
    /* shcore's SetProcessDpiAwareness; false: the call is missing or raised */
    bool (*set_process_dpi_awareness)(int value, long *hresult);
    /* user32's SetProcessDPIAware; false: the call is missing or raised */
    bool (*set_process_dpi_aware)(int *result);
} SessionDpiApi;

/* Makes the process DPI aware: "system", or "none" when refused. NULL api: Windows' own calls. */
const char *session_enable_dpi_awareness(const SessionDpiApi *api);

/* A Tk scaling (pixels per point) inside SESSION_SCALING_MIN..MAX; the 96 dpi default when value is NULL or is not a
 * finite number as Python's float() reads it. */
double session_sane_scaling(const char *value);
double session_sane_scaling_d(double value);
/* How much larger than the 96 dpi layout the display is: 1.0 at Tk's 96 dpi scaling, never below 1. */
double session_dpi_factor(double scaling);

/* A Tk geometry string, "WxH" or "WxH+X+Y" (malloc'ed), for a remembered window (an object with w, h and perhaps x and
 * y): no larger than the screen, no smaller than the editor's minsize unless the screen itself is smaller, and with its
 * title bar and a strip of its width in reach. */
char *session_fit_geometry(const PyJson *win, int screen_w, int screen_h);

#endif
