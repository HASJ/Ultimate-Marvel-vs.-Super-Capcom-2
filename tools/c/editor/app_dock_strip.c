/* app_dock_strip: the frame strip of the dock: the animation states of the current move in play order and the
 * cursor over them (app_current_frames, app_rebuild_strip, app_open_strip), the range of selected blocks, the strip's
 * drawing, click, drag, wheel and keys, Copy Boxes and Paste Boxes and the right-click menu
 * (tools/move_editor/app.py:2927-2980, 3170-3233).
 *
 * The rule of app_dock.c's head comment about an unreadable Tk variable, an out-of-range index or an editor_data error
 * (C reports it with app_report_error and returns) holds here too. The public functions are declared in app_dock.h,
 * what the dock's four files share in app_dock_priv.h.
 *
 * Where it differs from app.py, and why:
 * - app_current_frames returns a malloc'ed CGFrame ** array the caller frees (Python returns a new list);
 * - the frame strip is drawn again when a <Configure> changes its width (the user's ruling of 2026-11-28 on start-up
 *   drawing): Python draws it while it is still 1x1, so 200 px wide, and a click misses the frame drawn there;
 * - the frame strip gives every step block at least 14 px (app_timeline_layout: blocks keep their share of the width, a
 *   narrow one takes 14 px and the others share the rest, and the strip is wider than the canvas only when the blocks
 *   do not fit even so), scrolls sideways (scrollbar shown only then, wheel and Shift+wheel, the cursor's block is kept
 *   in view by app_refresh_timeline) and takes Left / Right (previous / next frame, as the buttons) and Ctrl+Left /
 *   Ctrl+Right (first step of the previous / next state) while it has the focus; the click maps canvasx through the
 *   same layout;
 * - the frame strip is a selection (stage 1 of Strip Selection; none of it is in app.py): a band of brackets above the
 *   blocks (startup, each active run, recovery of each attack state, from state_timing, the timing line's own
 *   computation: app_strip_brackets), a range of blocks beside the cursor (plain click, Shift+click, a bracket click,
 *   Shift+Left / Shift+Right; reset by a character load, a move pick and a change of the strip's blocks) marked under
 *   the blocks, a dot on the blocks that share the cursor frame's FrameBox, a right-click menu (Duplicate Frame, Delete
 *   Frame, Copy Boxes, Paste Boxes and the switch Edit Selected Frames Together of app_group_edit.c:
 *   app_strip_context), Copy Boxes / Paste Boxes (the range made to name the copied
 *   FrameBox, one undo step) and scrubbing with the left button held. The shot row's strip has none of it. */
#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "editor_data.h"
#include "frame_data.h"
#include "pyfloat.h"
#include "util.h"

#include "app_dock_priv.h"

/* The narrowest a step block of the frame strip is drawn (the duration number fits from 16 px, the scroll unit is one
 * such block). A frame strip has the band of brackets above its blocks (STRIP_BAND_H px) and the selection mark under
 * them (STRIP_SEL_H px); a shot row's strip uses the whole height (TIMELINE_H) for its blocks. */
enum { STRIP_BAND_H = 13, STRIP_SEL_H = 4 };
static const double TIMELINE_MIN_PX = 14.0;

static void fmt_pyfloat(char buf[64], double v)
{
    char *s = pyfloat_repr(v);
    snprintf(buf, 64, "%s", s);
    free(s);
}

/* ---- Current frame, durations, timing summary, invuln (app.py:2927-2980) ---- */

/* A group table of the character names this sequence. */
static bool seq_in_a_table(const CharSourceData *cd, const char *name)
{
    for (size_t g = 0; g < cd->char_tbl.n; g++) {
        SmapVal tv;
        if (!smap_get(&cd->group_tables, cd->char_tbl.v[g], &tv) || !tv.p) continue;
        const StrList *t = tv.p;
        for (size_t k = 0; k < t->n; k++)
            if (!strcmp(t->v[k], name)) return true;
    }
    return false;
}

/* The declarations one animation plays, first one first. The game reads a sequence's frames on through the memory
 * after it until an END_OF_DATA frame, so an animation split over adjacent declarations (Strider's pl05_super_00, whose
 * last frame has no END_OF_DATA, then pl05_super_00_loop) walks into the next one, as frame_data_from_char_data does.
 * The walk goes on while the declarations so far have no END_OF_DATA frame and no CG_NEXT, and the next declaration is
 * a sequence (not a table) that no group table names and that starts with a frame of the same kind (an EF_FRAME and a
 * CG_FRAME have records of different sizes, so one never runs on into the other). A regular sequence is itself. */
void dock_anim_seqs(const CharSourceData *cd, CharSequence *first, CharSequence ***out, size_t *n)
{
    VEC(CharSequence *) chain = {0};
    VEC_PUSH(&chain, first);
    size_t at = SIZE_MAX;
    for (CharSequence *s = first; s;) {
        bool open = s->items.n > 0, is_ef = false;
        for (size_t k = 0; k < s->items.n && open; k++) {
            const SeqItem *it = &s->items.v[k];
            open = it->kind == SEQ_ITEM_FRAME && !(it->frame.end & CONST_END_OF_DATA);
            is_ef = it->frame.is_ef;
        }
        CharSequence *next = NULL;
        if (open && cd) {
            if (at == SIZE_MAX) { /* where the first declaration is */
                for (size_t i = 0; i < cd->decl_order.n && at == SIZE_MAX; i++) {
                    SmapVal v;
                    if (!cd->decl_order.v[i].is_tbl && smap_get(&cd->sequences, cd->decl_order.v[i].name, &v) &&
                        v.p == first)
                        at = i;
                }
            }
            if (at != SIZE_MAX && at + 1 < cd->decl_order.n && !cd->decl_order.v[at + 1].is_tbl) {
                const char *name = cd->decl_order.v[at + 1].name;
                SmapVal v;
                if (smap_get(&cd->sequences, name, &v) && v.p && !seq_in_a_table(cd, name)) {
                    CharSequence *c = v.p;
                    if (c->items.n && c->items.v[0].kind == SEQ_ITEM_FRAME && c->items.v[0].frame.is_ef == is_ef)
                        next = c;
                }
            }
            if (next) at++;
        }
        if (next) VEC_PUSH(&chain, next);
        s = next;
    }
    *out = chain.v;
    *n = chain.n;
}

/* ---- The animation strip ----
 * A move made of several animation states shows them as one strip, in play order. app->strip_states holds the states
 * (group, anim); empty means the one state current_seq names. current_frame_idx counts over the whole strip and
 * current_action / current_seq follow the cursor (dock_strip_sync_cursor). */

static const ActionEntry *dock_find_action(const App *app, int64_t group, int64_t anim)
{
    if (!app->char_data) return NULL;
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (a->group == group && a->anim_idx == anim) return a;
    }
    return NULL;
}

static CharSequence *dock_find_seq(const App *app, const char *name)
{
    SmapVal v;
    if (!app->char_data || !name || !smap_get(&app->char_data->sequences, name, &v)) return NULL;
    return v.p;
}

typedef VEC(CharSequence *) SeqPtrs;
typedef VEC(StripPart) StripParts;

CGFrame **app_anim_frames(const App *app, int64_t group, int64_t anim, size_t *n)
{
    *n = 0;
    const ActionEntry *act = dock_find_action(app, group, anim);
    CharSequence *seq = act ? dock_find_seq(app, act->seq_name) : NULL;
    if (!seq) return NULL;
    CharSequence **chain;
    size_t nc;
    dock_anim_seqs(app->char_data, seq, &chain, &nc);
    VEC(CGFrame *) out = {0};
    for (size_t i = 0; i < nc; i++) {
        size_t nf = 0;
        CGFrame **frs = c_data_seq_frames(chain[i], &nf);
        for (size_t f = 0; f < nf; f++) VEC_PUSH(&out, frs[f]);
        free(frs);
    }
    free(chain);
    *n = out.n;
    return out.v;
}

/* Appends one state: its dock_anim_seqs chain to `all` and its part to `parts`. */
static void strip_add_part(const App *app, SeqPtrs *all, StripParts *parts, size_t *first, const ActionEntry *act,
                           CharSequence *seq)
{
    CharSequence **chain;
    size_t nc;
    dock_anim_seqs(app->char_data, seq, &chain, &nc);
    size_t nf = 0;
    for (size_t i = 0; i < nc; i++) {
        VEC_PUSH(all, chain[i]);
        for (size_t j = 0; j < chain[i]->items.n; j++)
            if (chain[i]->items.v[j].kind == SEQ_ITEM_FRAME) nf++;
    }
    free(chain);
    StripPart p = {act, seq, *first, nf};
    VEC_PUSH(parts, p);
    *first += nf;
}

/* The declarations of the strip in order, flat, and each state's part of the frames. With no strip that is the chain of
 * current_seq. A strip that no longer holds current_seq (a caller set it by hand) is not used. `parts` may be NULL;
 * free what comes back. */
void dock_strip_seqs(const App *app, CharSequence ***seqs, size_t *ns, StripPart **parts, size_t *np)
{
    SeqPtrs all = {0};
    StripParts ps = {0};
    size_t first = 0;
    if (app->current_seq) {
        bool use = false;
        for (size_t i = 0; i < app->strip_states.n && !use; i++) {
            const ActionEntry *a = dock_find_action(app, app->strip_states.v[i].group, app->strip_states.v[i].anim);
            use = a && dock_find_seq(app, a->seq_name) == app->current_seq;
        }
        if (use) {
            for (size_t i = 0; i < app->strip_states.n; i++) {
                const ActionEntry *a = dock_find_action(app, app->strip_states.v[i].group, app->strip_states.v[i].anim);
                CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
                if (s) strip_add_part(app, &all, &ps, &first, a, s);
            }
        } else {
            strip_add_part(app, &all, &ps, &first, app->current_action, app->current_seq);
        }
    }
    *seqs = all.v;
    *ns = all.n;
    if (parts) {
        *parts = ps.v;
        *np = ps.n;
    } else {
        VEC_FREE(&ps);
    }
}

/* The part that holds frame idx (clamped into the strip); np when there is none. */
static size_t strip_part_at(const StripPart *parts, size_t np, int64_t idx)
{
    size_t total = 0;
    for (size_t i = 0; i < np; i++) total += parts[i].nframes;
    if (!total) return np;
    if (idx < 0) idx = 0;
    if (idx >= (int64_t)total) idx = (int64_t)total - 1;
    for (size_t i = 0; i < np; i++)
        if (parts[i].nframes && (size_t)idx >= parts[i].first && (size_t)idx < parts[i].first + parts[i].nframes) return i;
    return np;
}

CGFrame **app_current_frames(const App *app, size_t *n)
{
    *n = 0;
    if (!app->current_seq) return NULL;
    CharSequence **seqs;
    size_t ns;
    dock_strip_seqs(app, &seqs, &ns, NULL, NULL);
    size_t cap = 0;
    for (size_t i = 0; i < ns; i++) cap += seqs[i]->items.n;
    CGFrame **out = util_xmalloc((cap + 1) * sizeof *out);
    size_t k = 0;
    for (size_t i = 0; i < ns; i++)
        for (size_t j = 0; j < seqs[i]->items.n; j++)
            if (seqs[i]->items.v[j].kind == SEQ_ITEM_FRAME) out[k++] = &seqs[i]->items.v[j].frame;
    free(seqs);
    *n = k;
    return out;
}

CGFrame **app_state_frames(const App *app, size_t *n)
{
    *n = 0;
    if (!app->current_seq) return NULL;
    size_t nf = 0;
    CGFrame **all = app_current_frames(app, &nf);
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    CGFrame **out = util_xmalloc((nf + 1) * sizeof *out);
    size_t k = 0;
    if (at < np)
        for (size_t i = 0; i < parts[at].nframes && parts[at].first + i < nf; i++) out[k++] = all[parts[at].first + i];
    free(parts);
    free(all);
    *n = k;
    return out;
}

int64_t app_current_state_first_frame(const App *app)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    int64_t first = at < np ? (int64_t)parts[at].first : 0;
    free(parts);
    return first;
}

bool app_strip_frame_step(const App *app, int64_t idx, int64_t *group, int64_t *anim, int *step, int *nth)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t total = 0;
    for (size_t i = 0; i < np; i++) total += parts[i].nframes;
    size_t at = idx >= 0 && (size_t)idx < total ? strip_part_at(parts, np, idx) : np;
    bool ok = at < np && parts[at].act;
    if (ok) {
        *group = parts[at].act->group;
        *anim = parts[at].act->anim_idx;
        *step = (int)((size_t)idx - parts[at].first) + 1;
        *nth = 0;
        for (size_t i = 0; i < at; i++)
            if (parts[i].act && parts[i].act->group == *group && parts[i].act->anim_idx == *anim &&
                parts[i].nframes >= (size_t)*step)
                (*nth)++;
    }
    free(parts);
    return ok;
}

int64_t app_action_first_frame(const App *app)
{
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    int64_t first = 0;
    for (size_t i = 0; i < np; i++)
        if (parts[i].act == app->current_action) {
            first = (int64_t)parts[i].first;
            break;
        }
    free(parts);
    return first;
}

/* ---- Strip Selection: a range of the strip's blocks beside the cursor (app_dock.h) ---- */

/* What a range is made on: the character's data, the strip's first declaration and the strip's frame count. */
static void sel_sig(const App *app, const void **data, const void **seq, size_t *n)
{
    CharSequence **seqs;
    size_t ns, nf = 0;
    dock_strip_seqs(app, &seqs, &ns, NULL, NULL);
    for (size_t i = 0; i < ns; i++)
        for (size_t j = 0; j < seqs[i]->items.n; j++)
            if (seqs[i]->items.v[j].kind == SEQ_ITEM_FRAME) nf++;
    *data = app->char_data;
    *seq = ns ? seqs[0] : NULL;
    *n = nf;
    free(seqs);
}

static int64_t clamp_idx(int64_t i, size_t n)
{
    if (!n || i < 0) return 0;
    return i >= (int64_t)n ? (int64_t)n - 1 : i;
}

/* The range as it stands: first and last, -1 with no frames; the cursor's block alone on another strip. *valid: the
 * range is the one made on this strip. */
static void sel_bounds(const App *app, int64_t *first, int64_t *last, bool *valid, size_t *n_out)
{
    const void *data, *seq;
    size_t n;
    sel_sig(app, &data, &seq, &n);
    bool ok = n && data == app->strip_sel_sig_data && seq == app->strip_sel_sig_seq && n == app->strip_sel_sig_n &&
              app->char_id == app->strip_sel_sig_char;
    if (valid) *valid = ok;
    if (n_out) *n_out = n;
    if (!n) {
        *first = *last = -1;
        return;
    }
    int64_t a = ok ? clamp_idx(app->strip_sel_anchor, n) : clamp_idx(app->current_frame_idx, n);
    int64_t e = ok ? clamp_idx(app->strip_sel_end, n) : a;
    *first = a < e ? a : e;
    *last = a < e ? e : a;
}

int64_t app_strip_sel_first(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f;
}

int64_t app_strip_sel_last(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return l;
}

size_t app_strip_sel_count(const App *app)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f < 0 ? 0 : (size_t)(l - f + 1);
}

bool app_strip_sel_has(const App *app, int64_t idx)
{
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    return f >= 0 && idx >= f && idx <= l;
}

void app_strip_select(App *app, int64_t anchor, int64_t end)
{
    const void *data, *seq;
    size_t n;
    sel_sig(app, &data, &seq, &n);
    app->strip_sel_sig_data = data;
    app->strip_sel_sig_seq = seq;
    app->strip_sel_sig_n = n;
    app->strip_sel_sig_char = app->char_id;
    app->strip_sel_anchor = clamp_idx(anchor, n);
    app->strip_sel_end = clamp_idx(end, n);
}

void app_strip_sel_reset(App *app)
{
    app_strip_select(app, app->current_frame_idx, app->current_frame_idx);
}

/* The anchor the next Shift gesture extends from: the range's own on this strip, else the cursor's block. */
static int64_t sel_anchor(const App *app)
{
    int64_t f, l;
    bool valid = false;
    size_t n = 0;
    sel_bounds(app, &f, &l, &valid, &n);
    return valid ? clamp_idx(app->strip_sel_anchor, n) : clamp_idx(app->current_frame_idx, n);
}

size_t app_strip_box_uses(App *app, int64_t fb_idx, size_t *outside)
{
    if (outside) *outside = 0;
    if (!app->char_data) return 0;
    CDataBoxUses uses = c_data_frame_box_uses(app->char_data, fb_idx);
    if (outside) {
        size_t n = 0;
        CGFrame **frs = app_current_frames(app, &n);
        int64_t f, l;
        sel_bounds(app, &f, &l, NULL, NULL);
        for (size_t u = 0; u < uses.n; u++) {
            const CGFrame *fr = &uses.v[u].seq->items.v[uses.v[u].item].frame;
            bool inside = false;
            for (int64_t i = f; i >= 0 && i <= l && (size_t)i < n && !inside; i++) inside = frs[i] == fr;
            if (!inside) (*outside)++;
        }
        free(frs);
    }
    size_t total = uses.n;
    VEC_FREE(&uses);
    return total;
}

/* current_action and current_seq become the state `act` (the one under the cursor, or the strip's first one when a move is
 * picked); what shows the state is refreshed (chips, the action box, the cancel panel, the canvas, the tree highlight): not the hit row, the
 * cursor, the move or the version. */
static void strip_follow(App *app, const ActionEntry *act, CharSequence *seq)
{
    if (!act || !seq || act == app->current_action) return;
    app->current_action = act;
    app->current_seq = seq;
    app_refresh_move_timeline(app);
    app_sync_action_choice(app);
    app_sync_cancel_to_ui(app);
    app_redraw_canvas(app);
    app_follow_tree_highlight(app);
}

/* current_action and current_seq follow the cursor: when it crosses into another state of the strip, that state is the
 * current one. */
void dock_strip_sync_cursor(App *app)
{
    if (!app->strip_states.n || !app->char_data) return;
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    const ActionEntry *act = at < np ? parts[at].act : NULL;
    CharSequence *seq = at < np ? parts[at].seq : NULL;
    free(parts);
    strip_follow(app, act, seq);
}

static bool seq_in(const SeqPtrs *v, const CharSequence *s)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == s) return true;
    return false;
}

/* True when the branch of a split entry plays the state `a`. */
static bool branch_plays(App *app, const SgEntry *e, unsigned branch, const ActionEntry *a)
{
    const SgItem *b = state_groups_entry_branch(e, branch);
    for (size_t i = 0; b && i < b->n_members; i++)
        if (dock_find_action(app, b->members[i]->ref[0], b->members[i]->ref[1]) == a) return true;
    return false;
}

/* The branch of a split entry the strip shows: the chosen one (app->strip_branch) when it plays the current state, else
 * the branch that plays it (Ground first), else the chosen one or Ground. 0 for an entry that is not split. */
static unsigned strip_branch_for(App *app, const SgEntry *e)
{
    if (!state_groups_entry_split(e)) return 0;
    unsigned pref = app->strip_branch == SG_BRANCH_AIR ? SG_BRANCH_AIR : app->strip_branch == SG_BRANCH_GROUND ? SG_BRANCH_GROUND : 0;
    if (pref && branch_plays(app, e, pref, app->current_action)) return pref;
    if (branch_plays(app, e, SG_BRANCH_GROUND, app->current_action)) return SG_BRANCH_GROUND;
    if (branch_plays(app, e, SG_BRANCH_AIR, app->current_action)) return SG_BRANCH_AIR;
    return pref ? pref : SG_BRANCH_GROUND;
}

static void build_strip(App *app, bool need_current)
{
    VEC_FREE(&app->strip_states);
    const ActionEntry *cur = app->current_action;
    const SgEntry *e = app_current_tree_entry(app);
    if (!cur || !e || !app->char_data) {
        app->strip_branch = 0;
        return;
    }
    app->strip_branch = strip_branch_for(app, e);
    SgItemPtrs items = state_groups_strip_items(e, app->strip_branch);

    const McMove *mv = app->current_move;
    McStatePtrs filtered = {0};
    if (mv) {
        const char *vkey = app->current_version_key ? app->current_version_key : "*";
        filtered = move_catalog_move_states_for(mv, vkey, editor_data_move_air(mv, app->current_editor_move, NULL), false);
    }
    SeqPtrs used = {0};
    bool has_cur = false;
    for (size_t i = 0; i < items.n; i++) {
        const SgItem *it = items.v[i];
        if (mv && filtered.n) { /* a state of other versions only is left out; what is no state of the move is in every version */
            bool is_state = false, in_version = false;
            for (size_t k = 0; k < mv->states.n; k++)
                is_state = is_state || (mv->states.v[k]->group == it->ref[0] && mv->states.v[k]->anim == it->ref[1]);
            for (size_t k = 0; k < filtered.n; k++)
                in_version = in_version || (filtered.v[k]->group == it->ref[0] && filtered.v[k]->anim == it->ref[1]);
            if (is_state && !in_version) continue;
        }
        const ActionEntry *a = dock_find_action(app, it->ref[0], it->ref[1]);
        CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
        if (!s) continue;
        CharSequence **chain;
        size_t nc;
        dock_anim_seqs(app->char_data, s, &chain, &nc);
        bool seen = false;
        for (size_t k = 0; k < nc; k++) seen = seen || seq_in(&used, chain[k]);
        if (!seen) {
            for (size_t k = 0; k < nc; k++) VEC_PUSH(&used, chain[k]);
            SgRef r = {it->ref[0], it->ref[1]};
            VEC_PUSH(&app->strip_states, r);
            has_cur = has_cur || a == cur;
        }
        free(chain);
    }
    VEC_FREE(&used);
    VEC_FREE(&filtered);
    VEC_FREE(&items);
    if (need_current && !has_cur) VEC_FREE(&app->strip_states); /* the current state is not part of this entry's strip: it stands alone */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    free(frs);
    if (n && app->current_frame_idx >= (int64_t)n) app->current_frame_idx = (int64_t)n - 1;
    if (app->current_frame_idx < 0) app->current_frame_idx = 0;
}

/* A rebuild that changes the strip's blocks makes the range the cursor's block. */
void app_rebuild_strip(App *app)
{
    const void *d0, *s0, *d1, *s1;
    size_t n0, n1;
    sel_sig(app, &d0, &s0, &n0);
    build_strip(app, true);
    sel_sig(app, &d1, &s1, &n1);
    if (d0 != d1 || s0 != s1 || n0 != n1) app_strip_sel_reset(app);
}

/* A move pick: the range starts again on the cursor's block. */
void app_open_strip(App *app)
{
    build_strip(app, false);
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    if (app->strip_states.n) {
        const ActionEntry *a = dock_find_action(app, app->strip_states.v[0].group, app->strip_states.v[0].anim);
        CharSequence *s = a ? dock_find_seq(app, a->seq_name) : NULL;
        if (s) strip_follow(app, a, s);
        else VEC_FREE(&app->strip_states);
    }
    app_strip_sel_reset(app);
}

/* The declaration that holds frame idx of the strip, its item index there and its frame count. */
CharSequence *dock_current_frame_owner(App *app, int64_t idx, size_t *item, size_t *owner_frames)
{
    if (!app->current_seq || idx < 0) return NULL;
    CharSequence **seqs;
    size_t ns;
    dock_strip_seqs(app, &seqs, &ns, NULL, NULL);
    CharSequence *owner = NULL;
    int64_t seen = -1;
    for (size_t i = 0; i < ns && !owner; i++) {
        size_t nf = 0;
        for (size_t j = 0; j < seqs[i]->items.n; j++) {
            if (seqs[i]->items.v[j].kind != SEQ_ITEM_FRAME) continue;
            nf++;
            if (++seen == idx) {
                owner = seqs[i];
                *item = j;
            }
        }
        if (owner) *owner_frames = nf;
    }
    free(seqs);
    return owner;
}

/* ---- Timeline strip drawing & click (app.py:3170-3233) ---- */

/* The widths: a block keeps its share of view_w; one narrower than min_px gets min_px and the others share the rest of
 * the view (until none is narrower); all blocks are min_px when they do not fit in view_w at all. */
void app_timeline_layout(const int64_t *durs, size_t n, double view_w, double min_px, double *edges, double *total_w)
{
    size_t nz = 0;
    for (size_t i = 0; i < n; i++)
        if (durs[i] > 0) nz++;
    bool *fixed = util_xcalloc(n ? n : 1, sizeof *fixed);
    double *wd = util_xcalloc(n ? n : 1, sizeof *wd);
    if ((double)nz * min_px >= view_w) {
        for (size_t i = 0; i < n; i++) wd[i] = durs[i] > 0 ? min_px : 0.0;
    } else {
        for (;;) {
            double free_dur = 0.0, free_w = view_w;
            for (size_t i = 0; i < n; i++) {
                if (durs[i] <= 0) continue;
                if (fixed[i]) free_w -= min_px;
                else free_dur += (double)durs[i];
            }
            bool changed = false;
            for (size_t i = 0; i < n; i++) {
                if (durs[i] <= 0) continue;
                wd[i] = fixed[i] ? min_px : (free_dur > 0.0 ? (double)durs[i] / free_dur * free_w : 0.0);
                if (!fixed[i] && wd[i] < min_px) {
                    fixed[i] = true;
                    changed = true;
                }
            }
            if (!changed) break;
        }
    }
    double x = 0.0;
    for (size_t i = 0; i < n; i++) {
        edges[i] = x;
        x += wd[i];
    }
    edges[n] = x;
    if (total_w) *total_w = x;
    free(fixed);
    free(wd);
}

size_t app_timeline_block_at(const double *edges, const int64_t *durs, size_t n, double x)
{
    for (size_t idx = 0; idx < n; idx++) {
        if (durs[idx] <= 0) continue;
        bool any_after = false;
        for (size_t j = idx + 1; j < n && !any_after; j++)
            if (durs[j] > 0) any_after = true;
        if (x < edges[idx + 1] || !any_after) return idx;
    }
    return n;
}

/* The width the blocks are laid out for: the canvas's, 200 at least (Tk reports 1 before it has sized the canvas). */
static double strip_view_w(App *app)
{
    int64_t rw = 0;
    if (app->timeline && TKC_TRY(app->tk, "winfo", "width", app->timeline)) tkc_result_int(app->tk, &rw);
    return (double)(rw > 200 ? rw : 200);
}

/* Scrolls the strip so the span [left, right] shows, with a few px around it. scroll_w is the scroll range's width. */
static void strip_reveal(App *app, double left, double right, double scroll_w)
{
    Tkc *tk = app->tk;
    if (scroll_w <= 0.0 || !TKC_TRY(tk, app->timeline, "xview")) return;
    StrList f = tkc_result_list(tk);
    double f0 = f.n == 2 ? atof(f.v[0]) : 0.0, f1 = f.n == 2 ? atof(f.v[1]) : 1.0;
    strlist_free(&f);
    double vl = f0 * scroll_w, vw = (f1 - f0) * scroll_w, vr = vl + vw;
    double want;
    if (left - 4.0 < vl) want = left - 4.0;
    else if (right + 4.0 > vr) want = right + 4.0 - vw;
    else return;
    if (want < 0.0) want = 0.0;
    char frac[64];
    fmt_pyfloat(frac, want / scroll_w);
    TKC(tk, app->timeline, "xview", "moveto", frac);
}

/* ---- the strip of a shot row (app_shots.c): one block per preview tick ---- */

/* The blocks of the selected shot row's strip, one per tick from r->first: edges (n + 1) and durs (n, all 1), malloc'ed.
 * False when no shot row is shown or it has no ticks; *kinds as app_shots_row_ticks gives it (NULL: not wanted). */
static bool shot_strip_layout(App *app, AppShotRow *r, unsigned char **kinds, int64_t **durs, double **edges, size_t *n,
                              double *total_w)
{
    if (!app_shots_row_active(app) || !app_shots_row_ticks(app, r, kinds)) return false;
    *n = (size_t)(r->last - r->first + 1);
    *durs = util_xmalloc(*n * sizeof **durs);
    *edges = util_xmalloc((*n + 1) * sizeof **edges);
    for (size_t i = 0; i < *n; i++) (*durs)[i] = 1;
    app_timeline_layout(*durs, *n, strip_view_w(app), TIMELINE_MIN_PX, *edges, total_w);
    return true;
}

/* Draws the shot row's strip: a block per tick (red when a work has an attack box on it, grey when one is alive), its
 * tick number counted from 1 as the Projectiles tab counts (on the first block, every tenth and the cursor's), the
 * cursor's block outlined and a line where the move ends. False when no shot row is
 * shown: the strip is the frames'. */
static bool refresh_shot_strip(App *app)
{
    if (!app_shots_row_active(app)) return false;
    Tkc *tk = app->tk;
    TKC(tk, app->timeline, "delete", "all");
    AppShotRow r;
    unsigned char *kinds = NULL;
    int64_t *durs = NULL;
    double *edges = NULL, total_w = 0.0;
    size_t n = 0;
    int64_t rw = 0, rh = 0;
    TKC(tk, "winfo", "width", app->timeline);
    tkc_result_int(tk, &rw);
    TKC(tk, "winfo", "height", app->timeline);
    tkc_result_int(tk, &rh);
    app->timeline_drawn_w = rw;
    if (!shot_strip_layout(app, &r, &kinds, &durs, &edges, &n, &total_w)) {
        TKC(tk, app->timeline, "configure", "-scrollregion", "0 0 0 0");
        if (app->timeline_scroll) TKC(tk, "grid", "remove", app->timeline_scroll);
        return true;
    }
    int64_t h_i = rh ? rh : TIMELINE_H;
    if (h_i < 18) h_i = 18;
    Theme *th = app->theme;
    char x0[64], y0[64], x1[64], y1[64];
    snprintf(y1, sizeof y1, "%lld", (long long)(h_i - 1));
    for (size_t i = 0; i < n; i++) {
        int32_t t = r.first + (int32_t)i;
        bool cur = t == r.cur;
        const char *col = kinds[i] == 2 ? theme_c(th, "tl_hit") : kinds[i] == 1 ? theme_c(th, "tl_idle") : theme_c(th, "tl_edge");
        fmt_pyfloat(x0, edges[i]);
        fmt_pyfloat(x1, edges[i + 1]);
        TKC(tk, app->timeline, "create", "rectangle", x0, "1", x1, y1, "-fill", col, "-outline",
            cur ? theme_c(th, "tl_cur") : theme_c(th, "tl_marker_edge"), "-width", cur ? "2" : "1", "-tags", "shot_tick");
        if ((t + 1) % 10 == 0 || cur || i == 0) {
            char lbl[16];
            snprintf(lbl, sizeof lbl, "%d", (int)t + 1); /* 1-based, as the Projectiles tab counts ticks */
            fmt_pyfloat(x0, (edges[i] + edges[i + 1]) / 2.0);
            fmt_pyfloat(y0, (double)h_i / 2.0 + 2.0);
            TKC(tk, app->timeline, "create", "text", x0, y0, "-text", lbl, "-fill", theme_c(th, "tl_text"), "-font",
                "Consolas 8", "-tags", "shot_tick_label");
        }
        if (t == r.total && i > 0) {
            snprintf(y0, sizeof y0, "%lld", (long long)h_i);
            fmt_pyfloat(x0, edges[i]);
            TKC(tk, app->timeline, "create", "line", x0, "0", x0, y0, "-fill", theme_c(th, "tl_cur"),
                "-width", "2", "-tags", "shot_move_end");
        }
    }
    bool fits = total_w <= (double)rw + 0.5;
    char region[128], sw[64];
    fmt_pyfloat(sw, fits ? (double)(rw > 2 ? rw - 2 : rw) : total_w);
    snprintf(region, sizeof region, "0 0 %s %lld", sw, (long long)h_i);
    TKC(tk, app->timeline, "configure", "-scrollregion", region);
    if (app->timeline_scroll) {
        if (fits) TKC(tk, "grid", "remove", app->timeline_scroll);
        else TKC(tk, "grid", app->timeline_scroll);
    }
    size_t ci = (size_t)(r.cur - r.first);
    if (fits) TKC(tk, app->timeline, "xview", "moveto", "0");
    else if (ci < n) strip_reveal(app, edges[ci], edges[ci + 1], total_w);
    free(kinds);
    free(durs);
    free(edges);
    return true;
}

void app_refresh_timeline(App *app)
{
    if (!app->timeline) return;
    if (refresh_shot_strip(app)) return;
    Tkc *tk = app->tk;
    TKC(tk, app->timeline, "delete", "all");
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        TKC(tk, app->timeline, "configure", "-scrollregion", "0 0 0 0");
        if (app->timeline_scroll) TKC(tk, "grid", "remove", app->timeline_scroll);
        return;
    }

    int64_t rw = 0, rh = 0;
    TKC(tk, "winfo", "width", app->timeline);
    tkc_result_int(tk, &rw);
    TKC(tk, "winfo", "height", app->timeline);
    tkc_result_int(tk, &rh);
    app->timeline_drawn_w = rw;
    int64_t h_i = rh ? rh : TIMELINE_H;
    double w = strip_view_w(app);
    if (h_i < STRIP_BAND_H + STRIP_SEL_H + 18) h_i = STRIP_BAND_H + STRIP_SEL_H + 18;
    /* the blocks run from bt to bb: the band of brackets is above them, the selection mark under them */
    int64_t bt = STRIP_BAND_H + 1, bb = h_i - 1 - STRIP_SEL_H;

    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    double total_w = 0.0;
    app_timeline_layout(durs, n, w, TIMELINE_MIN_PX, edges, &total_w);

    bool show_invuln = !dock_current_state_is_effect(app);
    Theme *th = app->theme;
    char x0[64], y0[64], x1[64], y1[64];
    char p0[64], p1[64], p2[64], p3[64], p4[64], p5[64], p6[64], p7[64];
    int64_t sel_f, sel_l;
    sel_bounds(app, &sel_f, &sel_l, NULL, NULL);
    /* the blocks whose frame names the cursor frame's FrameBox, when that row holds a box and another frame uses it */
    int64_t share_box = -1;
    {
        const CGFrame *cf = frs[clamp_idx(app->current_frame_idx, n)];
        const FrameBox *cfb = app_get_frame_box(app, cf->box);
        bool has_box = false;
        for (size_t s = 0; s < 7 && !has_box; s++)
            has_box = (app_get_slot_raw(app, cfb, APP_BOX_SLOT_ORDER[s]) & CONST_BOX_MASK) != 0;
        if (has_box && app_strip_box_uses(app, cf->box, NULL) > 1) share_box = cf->box;
    }

    for (size_t idx = 0; idx < n; idx++) {
        int64_t dur = durs[idx];
        if (!dur) continue;
        CGFrame *fr = frs[idx];
        double x = edges[idx];
        double bw = edges[idx + 1] - edges[idx];
        const FrameBox *fb = app_get_frame_box(app, fr->box);

        const char *col;
        if (app_has_attack_hitbox(fb) && !(fr->atck & CONST_ATE)) col = theme_c(th, "tl_hit");
        else if (fr->atck & CONST_ATE) col = theme_c(th, "tl_ate");
        else if (fr->atck & CONST_CG_ATCK_NG) col = theme_c(th, "tl_ng");
        else if (fr->atck & CONST_ATK) col = theme_c(th, "tl_atk");
        else col = theme_c(th, "tl_idle");

        const char *outline =
            ((int64_t)idx == app->current_frame_idx) ? theme_c(th, "tl_cur") : theme_c(th, "tl_marker_edge");
        const char *lw = ((int64_t)idx == app->current_frame_idx) ? "2" : "1";

        fmt_pyfloat(x0, x);
        fmt_pyfloat(x1, x + bw);
        snprintf(y0, sizeof y0, "%lld", (long long)bt);
        snprintf(y1, sizeof y1, "%lld", (long long)bb);
        TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", col, "-outline", outline, "-width", lw);
        if ((int64_t)idx >= sel_f && (int64_t)idx <= sel_l) { /* the selection's mark, under the block */
            fmt_pyfloat(x0, x + 1.0);
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bb + 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(h_i - 1));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "select"), "-outline",
                "", "-tags", "sel_mark");
        }

        if (fr->box == share_box) { /* this frame shares the selected box's FrameBox: a dot at its top right */
            fmt_pyfloat(x0, x + bw - 7.0);
            fmt_pyfloat(x1, x + bw - 2.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt + 7));
            snprintf(y1, sizeof y1, "%lld", (long long)(bt + 12));
            TKC(tk, app->timeline, "create", "oval", x0, y0, x1, y1, "-fill", theme_c(th, "tl_text"), "-outline",
                theme_c(th, "tl_marker_edge"), "-tags", "share_mark");
        }

        if (bw >= 16.0) {
            char dur_s[32];
            snprintf(dur_s, sizeof dur_s, "%lld", (long long)dur);
            fmt_pyfloat(x0, x + bw / 2.0);
            fmt_pyfloat(y0, (double)(bt + bb) / 2.0 + 2.0);
            TKC(tk, app->timeline, "create", "text", x0, y0, "-text", dur_s, "-fill", theme_c(th, "tl_text"), "-font",
                "Consolas 8");
        }
        if (show_invuln && frame_data_body_free(fb)) {
            fmt_pyfloat(x0, x + 1.0);
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt + 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(bt + 5));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "tl_invuln"),
                "-outline", "", "-tags", "invuln_bar");
        }
        if ((fb->atck_box2 & 0x8000) && (fb->atck_box2 & CONST_BOX_MASK)) {
            fmt_pyfloat(x0, x + 1.0);
            snprintf(y0, sizeof y0, "%lld", (long long)(bb - 5));
            fmt_pyfloat(x1, x + bw - 1.0);
            snprintf(y1, sizeof y1, "%lld", (long long)(bb - 1));
            TKC(tk, app->timeline, "create", "rectangle", x0, y0, x1, y1, "-fill", theme_c(th, "tl_throw"), "-outline",
                "", "-tags", "throw_bar");
        }
        if (fr->ftype & FRAME_TYPE_SPAWN) {
            double cx = x + (bw / 2.0 < 6.0 ? bw / 2.0 : 6.0);
            double cy = (double)bt + 9.0;
            fmt_pyfloat(p0, cx);
            fmt_pyfloat(p1, cy - 4.0);
            fmt_pyfloat(p2, cx + 4.0);
            fmt_pyfloat(p3, cy);
            fmt_pyfloat(p4, cx);
            fmt_pyfloat(p5, cy + 4.0);
            fmt_pyfloat(p6, cx - 4.0);
            fmt_pyfloat(p7, cy);
            TKC(tk, app->timeline, "create", "polygon", p0, p1, p2, p3, p4, p5, p6, p7, "-fill",
                theme_c(th, "tl_spawn"), "-outline", theme_c(th, "tl_marker_edge"), "-tags", "spawn_marker");
        }
    }
    /* the band: a bracket over the startup frames, each active run and the recovery, labelled when it has room */
    {
        AppStripBrackets br = app_strip_brackets(app);
        int runs_in_state = 0;
        for (size_t b = 0; b < br.n; b++) {
            const AppStripBracket *k = &br.v[b];
            if (k->first < 0 || (size_t)k->last >= n) continue;
            if (k->kind == APP_BRACKET_ACTIVE && k->run == 1) { /* how many runs this state has: "Active" or "Active 1" */
                runs_in_state = 0;
                for (size_t c = b; c < br.n && br.v[c].kind == APP_BRACKET_ACTIVE; c++) runs_in_state++;
            }
            double bx0 = edges[k->first] + 1.0, bx1 = edges[k->last + 1] - 1.0;
            if (bx1 - bx0 < 3.0) continue;
            const char *col = k->kind == APP_BRACKET_ACTIVE ? theme_c(th, "tl_hit")
                              : k->kind == APP_BRACKET_STARTUP ? theme_c(th, "tl_idle")
                                                               : theme_c(th, "tl_ate");
            char tag[48];
            snprintf(tag, sizeof tag, "band bracket bracket_%zu", b);
            fmt_pyfloat(x0, bx0);
            fmt_pyfloat(x1, bx1);
            snprintf(y0, sizeof y0, "%d", STRIP_BAND_H - 3);
            snprintf(y1, sizeof y1, "%d", STRIP_BAND_H);
            TKC(tk, app->timeline, "create", "line", x0, y1, x0, y0, x1, y0, x1, y1, "-fill", col, "-width", "2", "-tags",
                tag);
            char longer[32], shorter[16];
            if (k->kind == APP_BRACKET_ACTIVE && runs_in_state > 1) {
                snprintf(longer, sizeof longer, "Active %d", k->run);
                snprintf(shorter, sizeof shorter, "A%d", k->run);
            } else {
                snprintf(longer, sizeof longer, "%s", k->kind == APP_BRACKET_ACTIVE ? "Active"
                                                      : k->kind == APP_BRACKET_STARTUP ? "Startup"
                                                                                       : "Recovery");
                snprintf(shorter, sizeof shorter, "%c", longer[0]);
            }
            double room = bx1 - bx0; /* Consolas 7 is about 5 px a letter */
            const char *label = room >= 5.0 * (double)strlen(longer) + 4.0  ? longer
                                : room >= 5.0 * (double)strlen(shorter) + 2.0 ? shorter
                                                                              : NULL;
            if (label) {
                snprintf(tag, sizeof tag, "band bracket_label bracket_%zu", b);
                fmt_pyfloat(x0, (bx0 + bx1) / 2.0);
                snprintf(y0, sizeof y0, "%d", (STRIP_BAND_H - 3) / 2);
                TKC(tk, app->timeline, "create", "text", x0, y0, "-text", label, "-fill", theme_c(th, "fg"), "-font",
                    "Consolas 7", "-tags", tag);
            }
        }
        VEC_FREE(&br);
    }
    /* a line where one state of the strip ends and the next one starts */
    {
        CharSequence **sq;
        size_t nsq, np;
        StripPart *parts;
        dock_strip_seqs(app, &sq, &nsq, &parts, &np);
        free(sq);
        for (size_t p = 1; p < np; p++) {
            if (!parts[p].nframes || !parts[p - 1].nframes || parts[p].first >= n) continue;
            fmt_pyfloat(x0, edges[parts[p].first]);
            snprintf(y0, sizeof y0, "%lld", (long long)(bt - 1));
            snprintf(y1, sizeof y1, "%lld", (long long)(bb + 1));
            TKC(tk, app->timeline, "create", "line", x0, y0, x0, y1, "-fill", theme_c(th, "tl_marker_edge"), "-width", "2",
                "-tags", "strip_divider");
        }
        free(parts);
    }

    /* the scroll range: the strip when it is wider than the canvas, else the canvas, so that nothing scrolls */
    bool fits = total_w <= (double)rw + 0.5;
    char region[128], sw[64];
    fmt_pyfloat(sw, fits ? (double)(rw > 2 ? rw - 2 : rw) : total_w);
    snprintf(region, sizeof region, "0 0 %s %lld", sw, (long long)h_i);
    TKC(tk, app->timeline, "configure", "-scrollregion", region);
    if (app->timeline_scroll) {
        if (fits) TKC(tk, "grid", "remove", app->timeline_scroll);
        else TKC(tk, "grid", app->timeline_scroll);
    }
    int64_t cur = app->current_frame_idx;
    if (fits) TKC(tk, app->timeline, "xview", "moveto", "0");
    else if (cur >= 0 && (size_t)cur < n) strip_reveal(app, edges[cur], edges[cur + 1], total_w);
    free(edges);
    free(durs);
    free(frs);
}

void app_on_timeline_click(App *app, double x)
{
    app_on_timeline_press(app, x, (double)STRIP_BAND_H + 2.0, false);
}

/* A press in the band on a bracket: its blocks become the range and the cursor goes to its first. False when no bracket is
 * under x (the press then goes to the block under it). */
static bool band_press(App *app, double x)
{
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    AppStripBrackets br = app_strip_brackets(app);
    if (!n || !br.n) {
        free(frs);
        VEC_FREE(&br);
        return false;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    const AppStripBracket *hit = NULL;
    for (size_t b = 0; b < br.n && !hit; b++)
        if (br.v[b].first >= 0 && (size_t)br.v[b].last < n && x >= edges[br.v[b].first] &&
            x < edges[br.v[b].last + 1])
            hit = &br.v[b];
    int64_t first = hit ? hit->first : -1, last = hit ? hit->last : -1;
    free(edges);
    free(durs);
    free(frs);
    VEC_FREE(&br);
    if (!hit) return false;
    app_stop_play(app);
    app->current_frame_idx = first;
    app->current_tick_in_frame = 0;
    app_strip_select(app, first, last);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    return true;
}

enum { PICK_PLAIN, PICK_EXTEND, PICK_SCRUB };

/* The block under x becomes the cursor's (and the tick under x); PICK_PLAIN makes the range that block, PICK_EXTEND runs
 * it from the anchor, PICK_SCRUB leaves it and redraws only when the cursor moved. A shot row's strip moves its cursor. */
static void timeline_pick(App *app, double x, int how)
{
    {
        AppShotRow r;
        int64_t *sd = NULL;
        double *se = NULL;
        size_t sn = 0;
        if (shot_strip_layout(app, &r, NULL, &sd, &se, &sn, NULL)) {
            size_t i = app_timeline_block_at(se, sd, sn, x);
            free(sd);
            free(se);
            if (i < sn && (how != PICK_SCRUB || r.first + (int32_t)i != r.cur))
                app_shots_row_move(app, SHOT_ROW_SET, r.first + (int64_t)i);
            return;
        }
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    size_t idx = app_timeline_block_at(edges, durs, n, x);
    int64_t anchor = sel_anchor(app); /* before the cursor moves: a Shift+click extends from it */
    bool moved = false;
    if (idx < n) {
        int64_t dur = durs[idx];
        double bw = edges[idx + 1] - edges[idx];
        double diff = bw > 0.0 ? (x - edges[idx]) / bw * (double)dur : 0.0;
        int64_t tick = diff < 0.0 ? 0 : diff >= (double)dur ? dur - 1 : (int64_t)(diff + 1e-6);
        moved = app->current_frame_idx != (int64_t)idx || app->current_tick_in_frame != tick;
        app->current_frame_idx = (int64_t)idx;
        app->current_tick_in_frame = tick;
    }
    free(edges);
    free(durs);
    free(frs);
    if (idx >= n || (how == PICK_SCRUB && !moved)) return;
    if (how == PICK_SCRUB) app_stop_play(app);
    else if (how == PICK_EXTEND) app_strip_select(app, anchor, (int64_t)idx);
    else app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

void app_on_timeline_press(App *app, double x, double y, bool extend)
{
    app->strip_scrubbing = false;
    if (y < (double)STRIP_BAND_H && !app_shots_row_active(app) && band_press(app, x)) return;
    app->strip_scrubbing = true; /* until the button is released, the cursor follows the pointer */
    timeline_pick(app, x, extend ? PICK_EXTEND : PICK_PLAIN);
}

void app_on_timeline_scrub(App *app, double x)
{
    if (app->strip_scrubbing) timeline_pick(app, x, PICK_SCRUB);
}

void app_on_timeline_release(App *app)
{
    app->strip_scrubbing = false;
}

void app_strip_sel_extend(App *app, int delta)
{
    if (app_shots_row_active(app)) return; /* the shot view is not editable: no selection */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return;
    }
    int64_t anchor = sel_anchor(app);
    int64_t cur = clamp_idx(app->current_frame_idx, n), to = cur;
    for (int64_t i = cur + delta; i >= 0 && i < (int64_t)n; i += delta) /* the next block drawn: one with ticks */
        if (app_frame_dur(app, frs[i])) {
            to = i;
            break;
        }
    free(frs);
    app_stop_play(app);
    app->current_frame_idx = to;
    if (to != cur) app->current_tick_in_frame = 0;
    app_strip_select(app, anchor, to);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

/* ---- Copy Boxes and Paste Boxes: a frame's box reference, shared the way the game's own data shares boxes ---- */

void app_copy_boxes(App *app)
{
    if (app_shots_row_active(app)) {
        app_set_status(app, "Copy Boxes: the shot view has no frame boxes to copy.");
        return;
    }
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app->char_data) return;
    app->boxes_copied = true;
    app->boxes_copy_char = app->char_id;
    app->boxes_copy_box = fr->box;
    char msg[160];
    snprintf(msg, sizeof msg,
             "Copied the boxes of frame %lld: FrameBox #%lld (Paste Boxes puts it on the selected frames).",
             (long long)(app->current_frame_idx + 1), (long long)fr->box);
    app_set_status(app, msg);
}

void app_paste_boxes(App *app)
{
    if (app_shots_row_active(app)) {
        app_set_status(app, "Paste Boxes refused: the shot view cannot be edited.");
        return;
    }
    if (!app->boxes_copied) {
        app_set_status(app, "Paste Boxes refused: nothing copied (Copy Boxes on a frame first).");
        return;
    }
    if (app->boxes_copy_char != app->char_id) {
        char msg[160];
        snprintf(msg, sizeof msg, "Paste Boxes refused: the boxes were copied from character %02X, not this one.",
                 (unsigned)app->boxes_copy_char);
        app_set_status(app, msg);
        return;
    }
    if (!app->char_data || app->boxes_copy_box < 0 || (uint64_t)app->boxes_copy_box >= app->char_data->frame_boxes.n) {
        app_set_status(app, "Paste Boxes refused: the copied FrameBox row no longer exists.");
        return;
    }
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    int64_t f, l;
    sel_bounds(app, &f, &l, NULL, NULL);
    if (f < 0 || (size_t)l >= n) {
        free(frs);
        return;
    }
    app_stop_play(app);
    app_push_undo(app, "paste boxes");
    size_t changed = 0;
    for (int64_t i = f; i <= l; i++) {
        if (frs[i]->box != app->boxes_copy_box) changed++;
        frs[i]->box = app->boxes_copy_box;
    }
    free(frs);
    app->dirty_data = true;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    char msg[192];
    snprintf(msg, sizeof msg, "Pasted FrameBox #%lld on %lld frame%s (%zu changed; Ctrl+Z to undo).",
             (long long)app->boxes_copy_box, (long long)(l - f + 1), l > f ? "s" : "", changed);
    app_set_status(app, msg);
}

bool app_strip_context(App *app, double x, int x_root, int y_root, bool post)
{
    if (!app->strip_menu || app_shots_row_active(app)) return false; /* the shot view is not editable */
    size_t n = 0;
    CGFrame **frs = app_current_frames(app, &n);
    if (!n) {
        free(frs);
        return false;
    }
    int64_t *durs = util_xmalloc(n * sizeof *durs);
    double *edges = util_xmalloc((n + 1) * sizeof *edges);
    for (size_t i = 0; i < n; i++) durs[i] = app_frame_dur(app, frs[i]);
    app_timeline_layout(durs, n, strip_view_w(app), TIMELINE_MIN_PX, edges, NULL);
    size_t idx = app_timeline_block_at(edges, durs, n, x);
    free(edges);
    free(durs);
    free(frs);
    if (idx >= n) return false;
    bool inside = app_strip_sel_has(app, (int64_t)idx); /* the range as it stood: kept when the block is in it */
    app_stop_play(app);
    if (app->current_frame_idx != (int64_t)idx) app->current_tick_in_frame = 0;
    app->current_frame_idx = (int64_t)idx;
    if (!inside) app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
    if (post) {
        char xs[32], ys[32];
        snprintf(xs, sizeof xs, "%d", x_root);
        snprintf(ys, sizeof ys, "%d", y_root);
        TKC(app->tk, "tk_popup", app->strip_menu, xs, ys);
    }
    return true;
}

/* The keys of the focused strip: Left / Right are the Frame < / Frame > buttons (the cursor wraps); Ctrl+Left / Ctrl+Right
 * go to the first step of the previous / next state of the strip (none past the ends). The fields, the preview and the
 * status follow as for the buttons, and app_refresh_timeline scrolls the strip to the cursor. Each makes the range the
 * cursor's block (Shift+Left / Shift+Right extend it: app_strip_sel_extend). */
void app_timeline_key(App *app, int kind)
{
    if (kind >= 2 && app_shots_row_active(app)) { /* a shot row: its first or last tick */
        app_stop_play(app);
        app_shots_row_move(app, SHOT_ROW_SET, kind == 2 ? INT32_MIN : INT32_MAX);
        return;
    }
    if (kind == 0 || kind == 1) {
        if (kind == 0) app_prev_frame(app);
        else app_next_frame(app);
        if (!app_shots_row_active(app)) {
            app_strip_sel_reset(app);
            app_refresh_timeline(app);
        }
        return;
    }
    CharSequence **seqs;
    size_t ns, np;
    StripPart *parts;
    dock_strip_seqs(app, &seqs, &ns, &parts, &np);
    free(seqs);
    size_t at = strip_part_at(parts, np, app->current_frame_idx);
    int64_t target = -1;
    if (at < np) {
        if (kind == 2) {
            for (size_t i = at; i-- > 0;)
                if (parts[i].nframes) {
                    target = (int64_t)parts[i].first;
                    break;
                }
        } else {
            for (size_t i = at + 1; i < np; i++)
                if (parts[i].nframes) {
                    target = (int64_t)parts[i].first;
                    break;
                }
        }
    }
    free(parts);
    if (target < 0) return;
    app_stop_play(app);
    app->current_frame_idx = target;
    app->current_tick_in_frame = 0;
    app_strip_sel_reset(app);
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}
