#include "keymap.h"

#include <string.h>

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

const char *const KEYMAP_NOFIELD_CLASSES[] = {"Entry",    "TEntry", "Spinbox",   "TSpinbox",
                                              "Text",     "TCombobox", "Combobox"};
const size_t KEYMAP_N_NOFIELD_CLASSES = N_OF(KEYMAP_NOFIELD_CLASSES);

/* _USES_SPACE and _USES_HOME */
static const char *const uses_space[] = {"TButton",  "Button", "TCheckbutton", "Checkbutton",
                                         "Treeview", "TScale", "Scale"};
static const char *const uses_home[] = {"Treeview", "TScale", "Scale"};

/* the sequences of each key, named seq_<id> */
#define SEQS(id, ...) static const char *const seq_##id[] = {__VA_ARGS__}
SEQS(undo, "<Control-z>", "<Control-Z>");
SEQS(redo, "<Control-y>", "<Control-Y>");
SEQS(redo_alt, "<Control-Shift-z>", "<Control-Shift-Z>");
SEQS(save, "<Control-s>", "<Control-S>");
SEQS(test_game, "<F5>");
SEQS(push_edits, "<Shift-F5>");
SEQS(reload, "<Control-r>", "<Control-R>");
SEQS(rebuild, "<Control-b>", "<Control-B>");
SEQS(measure, "<Control-m>", "<Control-M>");
SEQS(measure_whole, "<Control-Shift-m>", "<Control-Shift-M>");
SEQS(try_move, "<Control-t>", "<Control-T>");
SEQS(dup_frame, "<Control-d>", "<Control-D>");
SEQS(del_frame, "<Control-Delete>");
SEQS(find, "<Control-f>", "<Control-F>");
SEQS(goto, "<Control-p>", "<Control-P>");
SEQS(attack_goto, "<Control-Return>");
SEQS(ws_1, "<Control-Key-1>");
SEQS(ws_2, "<Control-Key-2>");
SEQS(ws_3, "<Control-Key-3>");
SEQS(ws_4, "<Control-Key-4>");
SEQS(ws_5, "<Control-Key-5>");
SEQS(ws_6, "<Control-Key-6>");
SEQS(insp_next, "<Control-Tab>");
SEQS(insp_prev, "<Control-Shift-Tab>", "<Control-ISO_Left_Tab>");
SEQS(help, "<F1>");
SEQS(pane_next, "<F6>");
SEQS(pane_prev, "<Shift-F6>");
SEQS(play, "<space>");
SEQS(frame_back, "<comma>");
SEQS(frame_fwd, "<period>");
SEQS(frame_first, "<Home>");
SEQS(frame_last, "<End>");
SEQS(state_prev, "<bracketleft>");
SEQS(state_next, "<bracketright>");
SEQS(tree_pick, "<Return>");
SEQS(tree_fold, "<Left>");
SEQS(tree_unfold, "<Right>");
SEQS(box_next, "<Tab>");
SEQS(box_prev, "<Shift-Tab>", "<ISO_Left_Tab>");
SEQS(box_move, "<Left>", "<Right>", "<Up>", "<Down>");
SEQS(box_resize, "<Alt-Left>", "<Alt-Right>", "<Alt-Up>", "<Alt-Down>");
SEQS(box_delete, "<Delete>");
SEQS(box_add, "<Insert>");
SEQS(layer_toggle, "<Key-1>", "<Key-2>", "<Key-3>", "<Key-4>", "<Key-5>", "<Key-6>", "<Key-7>", "<Key-8>");
SEQS(zoom_in, "<plus>", "<KP_Add>", "<equal>");
SEQS(zoom_out, "<minus>", "<KP_Subtract>");
SEQS(center, "<Control-Key-0>");
SEQS(strip_extend, "<Shift-Left>", "<Shift-Right>");
SEQS(copy_boxes, "<Control-Shift-c>", "<Control-Shift-C>");
SEQS(paste_boxes, "<Control-Shift-v>", "<Control-Shift-V>");
SEQS(attack_select_all, "<Control-a>", "<Control-A>");
SEQS(attack_copy, "<Control-c>", "<Control-C>");
SEQS(attack_paste, "<Control-v>", "<Control-V>");

#define KEY(id, accel, what, scope) {#id, seq_##id, N_OF(seq_##id), accel, what, scope, NULL, 0}
#define KEY_SKIP(id, accel, what, scope, skip) {#id, seq_##id, N_OF(seq_##id), accel, what, scope, skip, N_OF(skip)}

const KeymapKey KEYMAP_KEYS[] = {
    /* -- Files, edit, build -- */
    KEY(undo, "Ctrl+Z", "Undo the last edit (in a text box: undo typing)", KEYMAP_TEXT),
    KEY(redo, "Ctrl+Y", "Redo (in a text box: redo typing)", KEYMAP_TEXT),
    KEY(redo_alt, "Ctrl+Shift+Z", "Redo, second key", KEYMAP_TEXT),
    KEY(save, "Ctrl+S", "Save (C + BIN + backup)", KEYMAP_GLOBAL),
    KEY(test_game, "F5", "Test in Game (press again to stop and restore)", KEYMAP_GLOBAL),
    KEY(push_edits, "Shift+F5", "Push Edits to Game (the game Test in Game started reads the data again)", KEYMAP_GLOBAL),
    KEY(reload, "Ctrl+R", "Reload the character", KEYMAP_GLOBAL),
    KEY(rebuild, "Ctrl+B", "Rebuild EXE (runs in the background)", KEYMAP_GLOBAL),
    KEY(measure, "Ctrl+M", "Measure & Update Movelist: the selected move (runs in the background)", KEYMAP_GLOBAL),
    KEY(measure_whole, "Ctrl+Shift+M", "Measure Whole Character (every move; minutes, in the background)",
        KEYMAP_GLOBAL),
    KEY(try_move, "Ctrl+T", "Try This Move: the selected move measured on the unsaved data (in the background)",
        KEYMAP_GLOBAL),
    KEY(dup_frame, "Ctrl+D", "Duplicate the frame", KEYMAP_NOFIELD),
    KEY(del_frame, "Ctrl+Delete", "Delete the frame", KEYMAP_NOFIELD),
    /* -- Moving around -- */
    KEY(find, "Ctrl+F", "Focus the move search", KEYMAP_GLOBAL),
    KEY(goto, "Ctrl+P", "Go to a move, group, animation, hit row or character", KEYMAP_GLOBAL),
    KEY(attack_goto, "Ctrl+Enter", "Go to the move of the attack row selected in the Tables workspace",
        KEYMAP_GLOBAL),
    KEY(ws_1, "Ctrl+1", "Move workspace", KEYMAP_GLOBAL),
    KEY(ws_2, "Ctrl+2", "Character workspace", KEYMAP_GLOBAL),
    KEY(ws_3, "Ctrl+3", "Assists & Timers workspace", KEYMAP_GLOBAL),
    KEY(ws_4, "Ctrl+4", "Movelist workspace", KEYMAP_GLOBAL),
    KEY(ws_5, "Ctrl+5", "Tables workspace", KEYMAP_GLOBAL),
    KEY(ws_6, "Ctrl+6", "Sprites workspace (pick a frame's sprite)", KEYMAP_GLOBAL),
    KEY(insp_next, "Ctrl+Tab", "Next inspector tab", KEYMAP_GLOBAL),
    KEY(insp_prev, "Ctrl+Shift+Tab", "Previous inspector tab", KEYMAP_GLOBAL),
    KEY(help, "F1", "Show every shortcut", KEYMAP_GLOBAL),
    KEY(pane_next, "F6", "Move focus to the next pane: tree, canvas, inspector, timeline", KEYMAP_GLOBAL),
    KEY(pane_prev, "Shift+F6", "Move focus to the previous pane", KEYMAP_GLOBAL),
    KEY_SKIP(play, "Space", "Play or pause the animation", KEYMAP_NOFIELD, uses_space),
    KEY(frame_back, ",", "One frame back", KEYMAP_NOFIELD),
    KEY(frame_fwd, ".", "One frame forward", KEYMAP_NOFIELD),
    KEY_SKIP(frame_first, "Home", "First frame", KEYMAP_NOFIELD, uses_home),
    KEY_SKIP(frame_last, "End", "Last frame", KEYMAP_NOFIELD, uses_home),
    KEY(state_prev, "[", "Previous state of the move", KEYMAP_NOFIELD),
    KEY(state_next, "]", "Next state of the move", KEYMAP_NOFIELD),
    /* -- The move tree (focus in the tree) -- */
    KEY(tree_pick, "Enter", "Select the move or animation", KEYMAP_TREE),
    KEY(tree_fold, "Left", "Fold the tree row (on a folded row: go to its parent)", KEYMAP_TREE),
    KEY(tree_unfold, "Right", "Unfold the tree row (on an open row: go to its first child)", KEYMAP_TREE),
    /* -- The canvas (focus on the canvas) -- */
    KEY(box_next, "Tab", "Select the frame's next box", KEYMAP_CANVAS),
    KEY(box_prev, "Shift+Tab", "Select the frame's previous box", KEYMAP_CANVAS),
    KEY(box_move, "Arrows", "Move the selected box 1 unit (Shift: 8)", KEYMAP_CANVAS),
    KEY(box_resize, "Alt+Arrows",
        "Resize the selected box: Right / Left change its half-width, Down / Up its half-height, 1 unit (Shift: 8)",
        KEYMAP_CANVAS),
    KEY(box_delete, "Delete", "Remove the selected box", KEYMAP_CANVAS),
    KEY(box_add, "Insert", "Add a box in the current slot", KEYMAP_CANVAS),
    KEY(layer_toggle, "1-8", "Show or hide a box layer (the order of the layer bar)", KEYMAP_CANVAS),
    KEY(zoom_in, "+", "Zoom in", KEYMAP_CANVAS),
    KEY(zoom_out, "-", "Zoom out", KEYMAP_CANVAS),
    KEY(center, "Ctrl+0", "Center the view on the sprite (View > Center View)", KEYMAP_CANVAS),
    /* -- The frame strip (focus on the strip) -- */
    KEY(strip_extend, "Shift+Left / Right",
        "Extend the selection of frames by a block to the left / right (the cursor moves with it)", KEYMAP_STRIP),
    KEY(copy_boxes, "Ctrl+Shift+C", "Copy the frame's boxes (its FrameBox reference)", KEYMAP_STRIP),
    KEY(paste_boxes, "Ctrl+Shift+V", "Paste the copied boxes on every selected frame (they share the FrameBox)",
        KEYMAP_STRIP),
    /* -- The attack rows table of the Tables workspace (focus in the table) -- */
    KEY(attack_select_all, "Ctrl+A", "Select every attack row (Ctrl+click and Shift+click select some)", KEYMAP_TABLE),
    KEY(attack_copy, "Ctrl+C", "Copy the selected attack row's values (Copy Row Values)", KEYMAP_TABLE),
    KEY(attack_paste, "Ctrl+V", "Paste the copied values on the selected attack rows, with a preview (Paste Row Values)",
        KEYMAP_TABLE),
};
const size_t KEYMAP_N_KEYS = N_OF(KEYMAP_KEYS);

const KeymapKey *keymap_by_id(const char *id)
{
    for (size_t i = 0; id && i < KEYMAP_N_KEYS; i++) {
        if (!strcmp(KEYMAP_KEYS[i].id, id)) return &KEYMAP_KEYS[i];
    }
    return NULL;
}

const char *keymap_accel(const char *id)
{
    const KeymapKey *k = keymap_by_id(id);
    return k ? k->accel : "";
}

static bool among(const char *const *names, size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++) {
        if (!strcmp(names[i], name)) return true;
    }
    return false;
}

bool keymap_applies(const KeymapKey *key, const char *widget_class)
{
    const char *cls = widget_class ? widget_class : "";
    if (key->scope == KEYMAP_TEXT) return strcmp(cls, "Text") != 0;
    if (key->scope == KEYMAP_NOFIELD) {
        return !among(KEYMAP_NOFIELD_CLASSES, KEYMAP_N_NOFIELD_CLASSES, cls) && !among(key->skip, key->n_skip, cls);
    }
    return true;
}

static bool has_seq(const KeymapKey *key, const char *seq)
{
    return among(key->seqs, key->n_seqs, seq);
}

StrList keymap_clashes(const KeymapKey *keys, size_t n)
{
    StrList out = {0};
    for (size_t k = 0; k < n; k++) {
        for (size_t s = 0; s < keys[k].n_seqs; s++) {
            const char *seq = keys[k].seqs[s];
            KeymapScope scope = keys[k].scope;
            /* the pair is reported where it first appears */
            bool seen = false;
            for (size_t e = 0; e < k && !seen; e++) seen = keys[e].scope == scope && has_seq(&keys[e], seq);
            for (size_t e = 0; e < s && !seen; e++) seen = !strcmp(keys[k].seqs[e], seq);
            if (seen) continue;
            StrBuf line;
            sb_init(&line);
            sb_printf(&line, "%s %s:", keymap_scope_name(scope), seq);
            size_t ids = 0;
            for (size_t o = k; o < n; o++) {
                if (keys[o].scope != scope) continue;
                for (size_t t = 0; t < keys[o].n_seqs; t++) {
                    if (strcmp(keys[o].seqs[t], seq)) continue;
                    sb_printf(&line, " %s", keys[o].id);
                    ids++;
                }
            }
            if (ids > 1) strlist_push(&out, line.s);
            sb_free(&line);
        }
    }
    return out;
}

/* _KEY_WORDS: names Tk uses for a key that a person calls something else */
static const struct {
    const char *tk, *word;
} key_words[] = {{"Key", ""},         {"space", "Space"},  {"comma", ","},       {"period", "."},
                 {"bracketleft", "["}, {"bracketright", "]"}, {"plus", "+"},     {"minus", "-"},
                 {"equal", "="},      {"KP_Add", "Num +"}, {"KP_Subtract", "Num -"},
                 {"ISO_Left_Tab", "Shift+Tab"}, {"Control", "Ctrl"}, {"Return", "Enter"}};

static const char *key_word(const char *part)
{
    for (size_t i = 0; i < N_OF(key_words); i++) {
        if (!strcmp(key_words[i].tk, part)) return key_words[i].word;
    }
    return part;
}

/* seq.strip("<>").split("-") */
static StrList seq_parts(const char *seq)
{
    char *bare = util_py_strip_chars(seq, "<>");
    StrList parts = util_py_split(bare, "-");
    free(bare);
    return parts;
}

char *keymap_seq_text(const char *seq)
{
    StrList parts = seq_parts(seq);
    StrBuf out;
    sb_init(&out);
    for (size_t i = 0; i < parts.n; i++) {
        if (!parts.v[i][0]) continue;
        const char *word = key_word(parts.v[i]);
        if (!word[0]) continue;
        if (out.len) sb_putc(&out, '+');
        sb_puts(&out, word);
    }
    strlist_free(&parts);
    return sb_take(&out);
}

char *keymap_seq_for(const char *id, const char *keysym)
{
    const KeymapKey *k = keymap_by_id(id);
    for (size_t i = 0; k && keysym && i < k->n_seqs; i++) {
        StrList parts = seq_parts(k->seqs[i]);
        bool ends = parts.n && !strcmp(parts.v[parts.n - 1], keysym);
        strlist_free(&parts);
        if (ends) return keymap_seq_text(k->seqs[i]);
    }
    return util_xstrdup("");
}

/* SCOPE_ORDER and SCOPE_TITLES, indexed by KeymapScope */
static const char *const scope_names[] = {"global", "text", "nofield", "tree", "canvas", "strip", "table"};
static const char *const scope_titles[] = {
    "Everywhere",
    "Everywhere except inside a text box (which keeps the key for its own text)",
    "Whenever focus is not in a text or number field",
    "In the move tree (focus in the tree)",
    "On the canvas (focus on the canvas)",
    "On the frame strip (focus on the strip)",
    "In the attack rows table of the Tables workspace (focus in the table)",
};

const char *keymap_scope_name(KeymapScope scope)
{
    return scope_names[scope];
}

const char *keymap_scope_title(KeymapScope scope)
{
    return scope_titles[scope];
}

size_t keymap_sheet(const KeymapKey *keys, size_t n, KeymapSheetGroup out[KEYMAP_N_SCOPES])
{
    size_t n_groups = 0;
    for (size_t s = 0; s < N_OF(scope_names); s++) {
        VEC(const KeymapKey *) rows = {0};
        for (size_t k = 0; k < n; k++) {
            if (keys[k].scope == (KeymapScope)s) VEC_PUSH(&rows, &keys[k]);
        }
        if (rows.n) out[n_groups++] = (KeymapSheetGroup){scope_titles[s], rows.v, rows.n};
    }
    return n_groups;
}

void keymap_sheet_free(KeymapSheetGroup *groups, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        free(groups[i].rows);
        groups[i].rows = NULL;
        groups[i].n = 0;
    }
}
