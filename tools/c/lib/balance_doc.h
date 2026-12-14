/* balance_doc: the mod's balance documents (docs/balance/, one file per character) read as characters and their
 * top-level items, and the move editor's change items written into them.
 *
 * A character's document: a "# Name" heading, under it one top-level item per move ("- 5HP", "- [] j236x",
 * "* [/] j236HK", "- 46P (Formation B - Robot Summon)"), and under a move nested items with the changes, marked "[]"
 * wanted, "[/]" in work, "[x]" done. A character's section runs from its heading ("# " or "## ") to the next "# " or
 * "## " heading; a top-level item runs from its line to the next line that starts at the left margin.
 *
 * Which file is a character's: the first in its company's folder (docs/balance/capcom/ or docs/balance/marvel/; Abyss,
 * of neither, docs/balance/ itself) with a heading that names it (balance_doc_rel_path), else a new one there named
 * after it ("docs/balance/capcom/strider-hiryu.md").
 *
 * balance_doc_apply writes one done item per change, ending with BALANCE_DOC_SUFFIX, the mark of the lines the editor
 * owns: "  - [x] Damage on Hit 30 to 26 (move editor)". It goes under the character's heading (its name as the editor
 * spells it, case ignored, or the first or the last word of it when no other character's name has that word there:
 * "Bison" for "M. Bison", "Strider" for "Strider Hiryu"), under the move's top-level item (one whose text, after an
 * optional marker, starts with the move's input or its name, then a space, a bracket, a comma, a colon or the end),
 * else under a new item "- <input> (<name>) (move editor)" at the end of the section; a change of no move goes under
 * "- General (move editor)". A document with no heading for the character (a new file) gets one at its end.
 *
 * A change whose identity (its key: the text before its values) matches an owned line under the same move rewrites
 * that line with the line's first old value and the change's new one, and removes it when the two are equal; an owned
 * top-level item left with no child goes with its last line. A change with no pair of values replaces the owned line
 * of its key. Lines without the suffix are never changed or removed, and every line the editor does not own keeps its
 * bytes and its line end (new lines take the line end of the document's first line).
 *
 * The characters' files are listed in BALANCE_DOC_LIST; balance_doc_list_add adds the line of one that was just made. */
#ifndef MVC2TOOLS_BALANCE_DOC_H
#define MVC2TOOLS_BALANCE_DOC_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

#define BALANCE_DOC_DIR "docs/balance"
#define BALANCE_DOC_LIST BALANCE_DOC_DIR "/README.md" /* lists the characters' files under "- Capcom" and "- Marvel" */
#define BALANCE_DOC_SUFFIX " (move editor)"

typedef struct {
    char *input;    /* the move's input as the movelist shows it ("5HK"); NULL: the change belongs to no move */
    char *name;     /* the move's name; NULL or equal to input: none */
    char *key;      /* the identity: the text before the values ("frame 3: Duration (ctr) "); NULL: the text alone */
    char *old_text; /* the values of an "old to new" item; both NULL when the item has no pair */
    char *new_text;
    char *rest;     /* what follows the new value (" (used by 3 frames)"); "" for nothing */
    char *text;     /* the item's text, without its marker and the suffix */
} BalanceChange;
typedef VEC(BalanceChange) BalanceChangeVec;

/* One change from the list's words: sub is the part of the place that the move does not already say ("frame 3",
 * NULL or "" for none), what the list's line after its place ("Damage on Hit 30 to 26"), field, old_text and new_text
 * the record's ("-" or NULL: not given). The item's text is "<sub>: <what>"; it has a pair of values when what starts
 * with "<field> <old> to <new>". */
void balance_change_init(BalanceChange *c, const char *input, const char *name, const char *sub, const char *field,
                         const char *old_text, const char *new_text, const char *what);
void balance_change_free(BalanceChange *c);
void balance_changes_free(BalanceChangeVec *v);

typedef struct {
    char *text;       /* the new document; malloc'ed */
    size_t len;
    char *heading;    /* the character's heading as the document spells it; malloc'ed */
    size_t written;   /* owned lines added or rewritten */
    size_t removed;   /* owned lines removed (a field back at its first value) */
    bool new_heading; /* the character had no heading */
    bool new_file;    /* balance_doc_update_file made the file: the character had none */
} BalanceResult;
void balance_result_free(BalanceResult *r);

/* The document text with the changes of the named character written in. False (out zeroed) when the character has no
 * name to place a heading with. */
bool balance_doc_apply(const char *text, size_t len, const char *character, const BalanceChange *changes, size_t n,
                       BalanceResult *out);

/* The character's document as a path under the repository with forward slashes, malloc'ed: the first file (sorted) of
 * its company's folder, <root>/BALANCE_DOC_DIR/capcom or /marvel (constants_characters' side; BALANCE_DOC_DIR itself
 * for a character of neither), with a heading that names the character, else <that folder>/<the name in lower case,
 * each run of other characters a '-'>.md. */
char *balance_doc_rel_path(const char *root, const char *character);

/* <root>/balance_doc_rel_path(root, character), malloc'ed, with backslashes on Windows */
char *balance_doc_path(const char *root, const char *character);

/* Reads the file (a missing one is an empty document), applies the changes and, when the text changed, writes it
 * through a temporary file in the same folder (path + ".<process id>.tmp") renamed over it. A new file's folder is
 * made when the folder above it is there (a company's folder under BALANCE_DOC_DIR). False with *err (malloc'ed) when
 * the file is unreadable or read-only, the heading cannot be placed or the write fails (a missing BALANCE_DOC_DIR
 * included); the file is then as it was. */
bool balance_doc_update_file(const char *path, const char *character, const BalanceChange *changes, size_t n,
                             BalanceResult *out, char **err);

/* What balance_doc_list_add did. */
typedef enum {
    BALANCE_LIST_ADDED,
    BALANCE_LIST_THERE,      /* a list line already links the file */
    BALANCE_LIST_NO_README,  /* <root>/BALANCE_DOC_LIST is missing */
    BALANCE_LIST_NO_GROUP,   /* no "- Capcom" / "- Marvel" line for the character's side (or the character has none) */
    BALANCE_LIST_NOT_WRITTEN /* the README cannot be read or written */
} BalanceList;

/* Adds "  - [<character>](<file>)" to <root>/BALANCE_DOC_LIST under the group of the character's side (constants_
 * characters), before the first of its lines whose name sorts after it (case ignored), else after its last one. file is
 * the character's document's path inside BALANCE_DOC_DIR ("capcom/ryu.md"). Every other byte stays, the new line takes the file's line
 * end, and on any answer but BALANCE_LIST_ADDED the README is as it was. */
BalanceList balance_doc_list_add(const char *root, const char *character, const char *file);

#endif
