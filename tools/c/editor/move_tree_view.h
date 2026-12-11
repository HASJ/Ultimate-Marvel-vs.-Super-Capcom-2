/* Move tree widget and search/filter matching, ported from tools/move_editor/move_tree_view.py.
 *
 * Where C differs from move_tree_view.py:
 * - Matching lower-cases ASCII letters ('A'..'Z') only; a scan of all 56 playable character trees confirmed zero cased
 *   non-ASCII characters in folder, entry, item, or note strings (to be verified on Step 4). */
#ifndef MVC2EDITOR_MOVE_TREE_VIEW_H
#define MVC2EDITOR_MOVE_TREE_VIEW_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "state_groups.h"
#include "theme.h"
#include "tkc.h"
#include "tooltip.h"
#include "util.h"

#define MTV_SHARED_MARK "\xe2\x87\x84" /* U+21C4 */
#define MTV_MATCH_LIMIT 200

/* The matching, with no Tk (the go-to box uses it too). */
StrList mtv_item_terms(const SgItem *item);
StrList mtv_entry_terms(const SgEntry *entry);

typedef struct {
    const SgEntry *entry;
    const SgItem **items;
    size_t n_items;
} MtvRow;

typedef struct {
    const SgFolder *folder;
    MtvRow *rows;
    size_t n_rows;
} MtvFolder;

typedef struct {
    MtvFolder *v;
    size_t n;
} MtvFiltered;

MtvFiltered mtv_filter_tree(const SgTree *tree, const char *query);
void mtv_filtered_free(MtvFiltered *f);

typedef struct {
    char *label;
    const SgEntry *entry;
    const SgItem *item; /* NULL: the entry's row */
} MtvMatch;

typedef struct {
    MtvMatch *v;
    size_t n;
} MtvMatches;

MtvMatches mtv_match_list(const SgTree *tree, const char *query, size_t limit);
void mtv_matches_free(MtvMatches *m);

typedef struct MoveTreeView MoveTreeView;
typedef void (*MtvPickFn)(void *ctx, const SgEntry *entry, const SgItem *item); /* item NULL: an entry row */

MoveTreeView *move_tree_view_new(Tkc *tk, Tips *tips, const char *parent, MtvPickFn on_pick, void *ctx);
const char *move_tree_view_path(const MoveTreeView *v);
const char *move_tree_view_view(const MoveTreeView *v); /* the ttk::treeview */
const char *move_tree_view_ent_search(const MoveTreeView *v);
const char *move_tree_view_status(const MoveTreeView *v);
const char *move_tree_view_scrollbar(const MoveTreeView *v); /* _ys */
const char *move_tree_view_var_search(const MoveTreeView *v);
PointerTip *move_tree_view_row_tip(const MoveTreeView *v);
const SgTree *move_tree_view_tree(const MoveTreeView *v);
void move_tree_view_apply_theme(MoveTreeView *v, const Theme *th); /* NULL: "#7a8699" */
/* The caller keeps the tree alive until the next set_tree or the view's end; NULL allowed. */
void move_tree_view_set_tree(MoveTreeView *v, const SgTree *tree);
/* Every item of an entry has a row, the strip states of a "move" entry (state_groups_item_in_strip) among them: they are
 * children of the entry's row, in the strip's play order, or on an entry split into a Ground and an Air branch (a "branch"
 * item) children of the row of each branch that plays them, in that branch's order (a state both play is under both). Under
 * a search a state that matches gets its branch row too. The hit and version rows are children of the entry (a hit of one
 * branch only of that branch). The entry row still carries the shared mark and tooltip when one of its states is shared. */
void move_tree_view_render(MoveTreeView *v);
void move_tree_view_focus_search(MoveTreeView *v);
void move_tree_view_set_search(MoveTreeView *v, const char *text);
/* Selects the row of the item (the entry's row for NULL) and picks it, going to its row in the tree; a state of a split entry
 * has a row under each branch that plays it: the one under `branch` (SG_BRANCH_GROUND, SG_BRANCH_AIR; 0 for the first, the
 * Ground one) when the state is in it. */
bool move_tree_view_goto(MoveTreeView *v, const SgEntry *entry, const SgItem *item);
bool move_tree_view_goto_branch(MoveTreeView *v, const SgEntry *entry, const SgItem *item, unsigned branch);
void move_tree_view_pick_focused(MoveTreeView *v);
void move_tree_view_fold(MoveTreeView *v, bool opened);
void move_tree_view_pick(MoveTreeView *v, const char *iid);
/* find(key, kind, ref, prefer_entry): each NULL is the Python's None; the iid, or NULL. */
const char *move_tree_view_find(const MoveTreeView *v, const char *key, const char *kind, const int64_t *ref,
                                const SgEntry *prefer_entry);
/* The row of this very item (a row of the rendered tree), or NULL. */
const char *move_tree_view_find_item(const MoveTreeView *v, const SgItem *item);
/* The "ver" row of `entry` whose item key is `version_key`, or NULL. */
const char *move_tree_view_find_version(const MoveTreeView *v, const SgEntry *entry, const char *version_key);
/* The "branch" row of a split `entry` for SG_BRANCH_GROUND or SG_BRANCH_AIR, or NULL. */
const char *move_tree_view_find_branch(const MoveTreeView *v, const SgEntry *entry, unsigned branch);
/* The row of the strip state `ref` (group, anim) of the move entry `entry` (a stub with a key will do), or NULL. On a split
 * entry the row under `branch` when the state is in it, else the first row of the state; 0 asks for the first. */
const char *move_tree_view_find_state(const MoveTreeView *v, const SgEntry *entry, unsigned branch, const int64_t *ref);
/* While on_pick runs for a state row under a Ground or Air branch row: that branch (SG_BRANCH_GROUND, SG_BRANCH_AIR); else 0. */
unsigned move_tree_view_pick_branch(const MoveTreeView *v);
/* The selected row's entry and item (*item NULL for an entry row); false when no row is selected. */
bool move_tree_view_selected(const MoveTreeView *v, const SgEntry **entry, const SgItem **item);
void move_tree_view_highlight(MoveTreeView *v, const char *iid);   /* NULL is nothing */
StrList move_tree_view_iids(const MoveTreeView *v, const char *kind); /* "entry" or "item" */
/* _rows[iid]: false for a folder or an unknown iid; *item is NULL for an entry row. */
bool move_tree_view_row(const MoveTreeView *v, const char *iid, const SgEntry **entry, const SgItem **item);

/* The marker: fn says for each entry row (item NULL) and item row whether it carries the tag `tag` (its look is the
 * caller's: "tag configure"). The rows are marked at once and again after every render; the text and ids of a row do
 * not change. NULL fn: no row is marked. */
typedef bool (*MtvMarkFn)(void *ctx, const SgEntry *entry, const SgItem *item);
void move_tree_view_set_marker(MoveTreeView *v, const char *tag, MtvMarkFn fn, void *ctx);
void move_tree_view_refresh_marks(MoveTreeView *v); /* asks fn again for every row */
StrList move_tree_view_marked(const MoveTreeView *v); /* the iids that carry the marker's tag; the caller frees it */

#endif
