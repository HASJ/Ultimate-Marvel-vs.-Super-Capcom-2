/* keymap: every keyboard shortcut of the move editor, in one table (tools/move_editor/keymap.py; no Tk, no editor
 * state).
 *
 * The editor binds every key from here, the menus show keymap_accel(id) (or keymap_seq_text(seq) for one of several
 * sequences) as the accelerator, and the F1 sheet is keymap_sheet(). The scope says where a key acts:
 *   KEYMAP_GLOBAL   everywhere, also in a field (Ctrl+S, Ctrl+T, F6)
 *   KEYMAP_TEXT     everywhere except a multi-line text box, which keeps the key for editing its text (Ctrl+Z, Ctrl+Y)
 *   KEYMAP_NOFIELD  only when focus is not in a text or number field (the playback keys, Ctrl+D, Ctrl+Delete: a field
 *                   uses those keys to edit its own text); KEYMAP_NOFIELD_CLASSES and skip say which widgets
 *   KEYMAP_TREE     only while the move tree has focus
 *   KEYMAP_CANVAS   only while the canvas has focus
 *   KEYMAP_STRIP    only while the frame strip (the timeline under the player) has focus
 *   KEYMAP_TABLE    only while the Tables workspace's attack rows table has focus
 *
 * The table and the texts are static: only what a function says is malloc'ed has to be freed. Where the C differs from
 * the Python: keymap_clashes and keymap_sheet take the table as an argument (the Python reads its global KEYS), a clash
 * is a line of text instead of a dict entry, and a sheet row is the key itself instead of its (accel, what) pair. */
#ifndef MVC2TOOLS_KEYMAP_H
#define MVC2TOOLS_KEYMAP_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

/* SCOPE_ORDER, with the frame strip's and the attack rows table's scopes last; KEYMAP_N_SCOPES counts them */
typedef enum {
    KEYMAP_GLOBAL, KEYMAP_TEXT, KEYMAP_NOFIELD, KEYMAP_TREE, KEYMAP_CANVAS, KEYMAP_STRIP, KEYMAP_TABLE, KEYMAP_N_SCOPES
} KeymapScope;

typedef struct {
    const char *id;          /* the command */
    const char *const *seqs; /* Tk sequences that run it */
    size_t n_seqs;
    const char *accel, *what; /* how a menu and the help sheet show it; one line for the help sheet */
    KeymapScope scope;
    const char *const *skip; /* widget classes that use the key themselves (Space on a button, Home in a tree) */
    size_t n_skip;
} KeymapKey;

extern const KeymapKey KEYMAP_KEYS[]; /* KEYS, in the Python's order */
extern const size_t KEYMAP_N_KEYS;
/* Widget classes (Tk "winfo_class") that take typed text or numbers: a KEYMAP_NOFIELD key does not act there. */
extern const char *const KEYMAP_NOFIELD_CLASSES[];
extern const size_t KEYMAP_N_NOFIELD_CLASSES;

/* A NULL id or keysym of the next two functions and of keymap_seq_for stands for the Python's None: no key has it. */
/* BY_ID.get: NULL when no key has this id. */
const KeymapKey *keymap_by_id(const char *id);
/* The accelerator text of a command; "" when no key has this id. */
const char *keymap_accel(const char *id);
/* True when the key acts with focus in a widget of this Tk class (NULL: no focus). */
bool keymap_applies(const KeymapKey *key, const char *widget_class);
/* The sequences that two keys of the same scope share, one "scope seq: id id" line each, in the order the sequences
 * first appear in keys. Empty when the table is sound. The caller frees the list with strlist_free. */
StrList keymap_clashes(const KeymapKey *keys, size_t n);
/* A Tk sequence as a person writes it: "<Alt-Left>" gives "Alt+Left", "<Control-Key-1>" gives "Ctrl+1". Malloc'ed. */
char *keymap_seq_text(const char *seq);
/* keymap_seq_text of the sequence of this command that ends with keysym; "" when it has none or no key has this id.
 * The menu shows it next to one item of a key that has several (the four arrows of the box keys). Malloc'ed. */
char *keymap_seq_for(const char *id, const char *keysym);
const char *keymap_scope_name(KeymapScope scope);  /* "global", "text", "nofield", "tree", "canvas", "strip", "table" */
const char *keymap_scope_title(KeymapScope scope); /* SCOPE_TITLES */

typedef struct {
    const char *heading;    /* the scope's title */
    const KeymapKey **rows; /* the keys of the scope, in table order; they point into the table given */
    size_t n;
} KeymapSheetGroup;

/* The F1 sheet of a table: one group for each scope that has a key, in scope order. Returns the number of groups
 * written to out; keymap_sheet_free with that number releases their rows. */
size_t keymap_sheet(const KeymapKey *keys, size_t n, KeymapSheetGroup out[KEYMAP_N_SCOPES]);
void keymap_sheet_free(KeymapSheetGroup *groups, size_t n);

#endif
