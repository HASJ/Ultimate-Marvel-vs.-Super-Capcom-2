/* app_changes: the list of unsaved changes, field by field, against the saved files (the undo section's baseline, read
 * through app_saved_data; app.py has no such list).
 *
 * Each AppChange is one changed field of one record, with the record's place, the field's label, the saved and the
 * current value as text, and a line for people ("5HK, frame 3: Duration (ctr) 4 to 5", "attack row 0x12 (5HK):
 * Damage on Hit 30 to 26"). A record is one line however many frames use it: a box or box set that several frames
 * share ends "(used by 12 frames)".
 *
 * - Frames: per sequence, the frames are matched from both ends; each changed field of a frame is a line with the frame
 *   form's label, and a frame with no counterpart is one line "frame 4 added" or "frame 4 removed". A change of the
 *   sequence's other items (its end or jump) is one line.
 * - Hit boxes: one line per box with every changed field (x, y, width, height); a new box is "box 0x1A0 added".
 * - Frame box sets: one line per changed slot ("box set 0x123, atk box: box 0x45 to 0x46").
 * - Attack rows: one line per field the hit form shows (its label; a choice by its name, a check box on or off), and
 *   one per raw field whose other bits changed; the comment too.
 * - Bounce and cancel rules: a rule added, removed or changed is a line (an edit pairs an old rule with a new one of
 *   the same key); From rules are only added or removed. Reverse beat and chains: one line per changed entry.
 * - Gauge: the normals table and the edited special whiffs; staged source edits: the last edit per kind and key
 *   ("set to"), a shot's speed with the file's value and the last staged one ("speed -5 to -7"); movelist overrides:
 *   one line per changed key. Any unsaved area none of these names gets one line
 *   "<area>: changed (the order of its rows, or what the list cannot name)", so the list is empty exactly when
 *   app_unsaved_areas is.
 *
 * Views: the Output pane's Changes tab (go to a change on double-click or Enter), the move tree's marks (a marker of
 * move_tree_view), the dot before the window title (app_refresh_statusbar), the ghost boxes of the saved frame (canvas
 * switch "Saved"), and the summary the unsaved prompts append (app_changes_summary: 12 lines, then "and N more").
 * Save prints the lines to the Output pane and, when the editor remembers state, adds them to
 * backups/move_editor/changes/char_xx.txt (app_changes_note_saved merges repeated edits of one field); Git Commit
 * proposes its text from that file (app_changes_commit_text) and empties it after the commit. The same records give the
 * balance document its items (app_balance_doc.c), each under the move app_changes_move_of finds for its change.
 *
 * A place is named by the move that plays its state: the first "move" entry of the move tree with an "anim" item of the
 * state, else the first item of the state as the tree shows it, else the state's raw name; the frame is the 1-based
 * step in the state's frames (app_anim_frames). A box is placed at the first frame that uses it.
 *
 * The list is computed by app_changes when asked after app_changes_invalidate (the undo section calls it on a new
 * baseline, a dirty recompute and an undo step; app_refresh_statusbar on every edit, undo, redo, Save and load) and
 * kept until the next invalidation; the views that show it are refreshed once, 150 ms after the last invalidation of
 * a burst, so a drag on the canvas does not compute it per motion. */
#include "app.h"
#include "app_areas.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "constants.h"
#include "field_bits.h"
#include "key_actions.h"

enum { CHANGES_DEBOUNCE_MS = 150 };

static const char *nz(const char *s)
{
    return s ? s : "";
}

static char *fmt(const char *f, ...) UTIL_PRINTF(1, 2);
static char *fmt(const char *f, ...)
{
    StrBuf sb;
    sb_init(&sb);
    va_list ap;
    va_start(ap, f);
    sb_vprintf(&sb, f, ap);
    va_end(ap);
    return sb_take(&sb);
}

static char *num(int64_t v)
{
    return fmt("%" PRId64, v);
}

static void change_free(AppChange *c)
{
    free(c->place);
    free(c->field);
    free(c->old_text);
    free(c->new_text);
    free(c->line);
}

static void changes_clear(AppChangeVec *v)
{
    for (size_t i = 0; i < v->n; i++) change_free(&v->v[i]);
    v->n = 0;
}

/* The work of one computation: the list, the saved data and what it found out about places. */
typedef struct {
    const CGFrame *p;
    int64_t group, anim;
    int step;
    size_t ord;
} FrameHome;

typedef struct {
    App *app;
    const CharSourceData *cd;
    AppSavedData base;
    AppChangeVec *out;
    VEC(FrameHome) homes; /* every frame of the current data in a state, sorted by pointer; built on first need */
    bool homes_built;
    bool *set_changed, *box_changed; /* by box set and by hit box index: a line names it (boxes_all) */
    size_t n_set_changed, n_box_changed;
} Ctx;

/* Appends a change; the strings are taken (malloc'ed or NULL). The line is "<place>: <what>" with what built from the
 * field and the values: "<field> <old> to <new>", or what alone when given. */
static AppChange *add(Ctx *c, AppChangeKind kind, char *place, char *field, char *old_text, char *new_text,
                      const char *suffix)
{
    AppChange ch = {0};
    ch.kind = kind;
    ch.atck_no = -1;
    ch.index = -1;
    ch.place = place ? place : util_xstrdup("");
    ch.field = field ? field : util_xstrdup("");
    ch.old_text = old_text;
    ch.new_text = new_text;
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%s%s%s", ch.place, *ch.place ? ": " : "", ch.field);
    if (old_text && new_text) sb_printf(&sb, "%s%s to %s", *ch.field ? " " : "", old_text, new_text);
    else if (new_text) sb_printf(&sb, "%s%s", *ch.field ? " " : "", new_text);
    if (suffix && *suffix) sb_printf(&sb, " %s", suffix);
    ch.line = sb_take(&sb);
    VEC_PUSH(c->out, ch);
    return &c->out->v[c->out->n - 1];
}

/* ---- places ---- */

static int cmp_home(const void *a, const void *b)
{
    const FrameHome *x = a, *y = b;
    uintptr_t px = (uintptr_t)x->p, py = (uintptr_t)y->p;
    if (px != py) return px < py ? -1 : 1;
    return x->ord < y->ord ? -1 : x->ord > y->ord;
}

static void build_homes(Ctx *c)
{
    if (c->homes_built) return;
    c->homes_built = true;
    size_t ord = 0;
    for (size_t i = 0; i < c->cd->actions.n; i++) {
        const ActionEntry *a = &c->cd->actions.v[i];
        size_t n = 0;
        CGFrame **frs = app_anim_frames(c->app, a->group, a->anim_idx, &n);
        for (size_t j = 0; j < n; j++) {
            FrameHome h = {frs[j], a->group, a->anim_idx, (int)j + 1, ord++};
            VEC_PUSH(&c->homes, h);
        }
        free(frs);
    }
    if (c->homes.n) qsort(c->homes.v, c->homes.n, sizeof *c->homes.v, cmp_home);
}

/* The first state (in the order of the character's actions) that shows the frame, with its step. */
static const FrameHome *home_of(Ctx *c, const CGFrame *p)
{
    build_homes(c);
    size_t lo = 0, hi = c->homes.n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if ((uintptr_t)c->homes.v[mid].p < (uintptr_t)p) lo = mid + 1;
        else hi = mid;
    }
    return lo < c->homes.n && c->homes.v[lo].p == p ? &c->homes.v[lo] : NULL;
}

/* The tree row of the state: the "anim" item of the first "move" entry that lists it, else its first item anywhere.
 * False when the tree has none. *is_move tells which. */
static bool state_row(const App *app, int64_t group, int64_t anim, const SgEntry **entry_out, const SgItem **item_out,
                      bool *is_move)
{
    const SgTree *t = app->sg_tree;
    *entry_out = NULL;
    *item_out = NULL;
    *is_move = false;
    for (size_t f = 0; t && f < t->folders.n; f++) {
        const SgFolder *folder = t->folders.v[f];
        for (size_t e = 0; e < folder->entries.n; e++) {
            const SgEntry *entry = folder->entries.v[e];
            for (size_t i = 0; i < entry->items.n; i++) {
                const SgItem *it = entry->items.v[i];
                if (strcmp(it->kind, "anim") || it->ref[0] != group || it->ref[1] != anim) continue;
                if (entry->kind && !strcmp(entry->kind, "move") && entry->name && *entry->name) {
                    *entry_out = entry;
                    *item_out = it;
                    *is_move = true;
                    return true;
                }
                if (!*item_out) {
                    *entry_out = entry;
                    *item_out = it;
                }
            }
        }
    }
    return *item_out != NULL;
}

/* The state's name as the move tree shows it (malloc'ed): the move's name, else the entry and item, else its raw name. */
static char *state_name(const App *app, int64_t group, int64_t anim)
{
    const SgEntry *entry;
    const SgItem *item;
    bool is_move;
    if (state_row(app, group, anim, &entry, &item, &is_move)) {
        if (is_move) return util_xstrdup(entry->name);
        if (item->name && *item->name) return fmt("%s, %s", nz(entry->name), item->name);
    }
    return state_groups_anim_raw_name(group, anim, NULL);
}

/* "5HK, frame 3" for a frame of the current data (seq and k: its sequence and frame index there, for a frame in no
 * state). Sets the change's state. */
static char *frame_place(Ctx *c, const CGFrame *p, const char *seq, size_t k, bool *has, int64_t *g, int64_t *a, int *s)
{
    const FrameHome *h = p ? home_of(c, p) : NULL;
    if (!h) {
        /* a removed frame, or one in no state: the state whose own sequence it is, else the sequence */
        for (size_t i = 0; i < c->cd->actions.n; i++) {
            const ActionEntry *act = &c->cd->actions.v[i];
            if (!act->seq_name || strcmp(act->seq_name, seq)) continue;
            *has = true;
            *g = act->group;
            *a = act->anim_idx;
            *s = (int)k + 1;
            char *name = state_name(c->app, act->group, act->anim_idx);
            char *out = fmt("%s, frame %zu", name, k + 1);
            free(name);
            return out;
        }
        *has = false;
        return fmt("sequence %s, frame %zu", seq, k + 1);
    }
    *has = true;
    *g = h->group;
    *a = h->anim;
    *s = h->step;
    char *name = state_name(c->app, h->group, h->anim);
    char *out = fmt("%s, frame %d", name, h->step);
    free(name);
    return out;
}

static void set_state(AppChange *ch, bool has, int64_t g, int64_t a, int s)
{
    ch->has_state = has;
    ch->group = g;
    ch->anim = a;
    ch->step = s;
}

/* ---- frames ---- */

typedef struct {
    size_t off;
    const char *label;
} FrameField;

/* The frame form's labels (app_dock.c), in its order; the fields it does not show by their names. */
static const FrameField FRAME_FIELDS[] = {
    {offsetof(CGFrame, ctr), "Duration (ctr)"}, {offsetof(CGFrame, spr), "Sprite"},
    {offsetof(CGFrame, zoom), "zoom"},          {offsetof(CGFrame, prio), "prio"},
    {offsetof(CGFrame, shadow), "shadow"},      {offsetof(CGFrame, box), "FrameBox"},
    {offsetof(CGFrame, se), "se"},              {offsetof(CGFrame, atck), "ATK/ATE/NG (atck)"},
    {offsetof(CGFrame, flag1), "flag1"},        {offsetof(CGFrame, prm), "prm"},
    {offsetof(CGFrame, ftype), "type"},         {offsetof(CGFrame, flag2), "flag2"},
    {offsetof(CGFrame, rival), "rival"},        {offsetof(CGFrame, end), "end"},
    {offsetof(CGFrame, unk), "unk"},
};

static int64_t frame_field(const CGFrame *f, size_t off)
{
    int64_t v;
    memcpy(&v, (const char *)f + off, sizeof v);
    return v;
}

static void frame_changes(Ctx *c, const char *seq, const CGFrame *old, const CGFrame *cur, size_t k)
{
    bool has;
    int64_t g = 0, a = 0;
    int s = 0;
    for (size_t i = 0; i < sizeof FRAME_FIELDS / sizeof FRAME_FIELDS[0]; i++) {
        int64_t x = frame_field(old, FRAME_FIELDS[i].off), y = frame_field(cur, FRAME_FIELDS[i].off);
        if (x == y) continue;
        bool box = FRAME_FIELDS[i].off == offsetof(CGFrame, box);
        /* the sound's name after the numbers, which the balance document compares: the new one, or the one taken away */
        char *sound = NULL;
        if (FRAME_FIELDS[i].off == offsetof(CGFrame, se)) {
            char *name = app_sound_name_of(c->app, y);
            if (*name) {
                sound = fmt("(%s)", name);
            } else {
                free(name);
                name = app_sound_name_of(c->app, x);
                if (*name) sound = fmt("(was %s)", name);
            }
            free(name);
        }
        AppChange *ch = add(c, APP_CH_FRAME, frame_place(c, cur, seq, k, &has, &g, &a, &s),
                            util_xstrdup(FRAME_FIELDS[i].label), box ? fmt("0x%" PRIX64, x) : num(x),
                            box ? fmt("0x%" PRIX64, y) : num(y), sound);
        free(sound);
        set_state(ch, has, g, a, s);
    }
    if (old->is_ef != cur->is_ef) {
        AppChange *ch = add(c, APP_CH_FRAME, frame_place(c, cur, seq, k, &has, &g, &a, &s), util_xstrdup("kind"),
                            util_xstrdup(old->is_ef ? "EF_FRAME" : "CG_FRAME"),
                            util_xstrdup(cur->is_ef ? "EF_FRAME" : "CG_FRAME"), NULL);
        set_state(ch, has, g, a, s);
    }
}

static void frame_added(Ctx *c, const char *seq, const CGFrame *p, size_t k, bool added)
{
    bool has;
    int64_t g = 0, a = 0;
    int s = 0;
    char *place = frame_place(c, added ? p : NULL, seq, k, &has, &g, &a, &s);
    AppChange *ch = add(c, APP_CH_FRAME, place, util_xstrdup(added ? "added" : "removed"), NULL, NULL, NULL);
    set_state(ch, has, g, a, s);
}

typedef VEC(const SeqItem *) ItemPtrs;

static void split_items(const SeqItemVec *items, ItemPtrs *frames, ItemPtrs *others)
{
    for (size_t i = 0; i < items->n; i++) {
        if (items->v[i].kind == SEQ_ITEM_FRAME) VEC_PUSH(frames, &items->v[i]);
        else VEC_PUSH(others, &items->v[i]);
    }
}

static bool same_frame(const CGFrame *x, const CGFrame *y)
{
    return !memcmp(x, y, offsetof(CGFrame, is_ef)) && x->is_ef == y->is_ef;
}

static bool same_other(const SeqItem *x, const SeqItem *y)
{
    if (x->kind != y->kind) return false;
    if (x->kind == SEQ_ITEM_NEXT) return !strcmp(nz(x->target), nz(y->target));
    return x->value == y->value;
}

static void sequence_changes(Ctx *c, const char *name, const SeqItemVec *old, const SeqItemVec *cur)
{
    ItemPtrs of = {0}, oo = {0}, cf = {0}, co = {0};
    split_items(old, &of, &oo);
    split_items(cur, &cf, &co);
    size_t p = 0;
    while (p < of.n && p < cf.n && same_frame(&of.v[p]->frame, &cf.v[p]->frame)) p++;
    size_t s = 0;
    while (s < of.n - p && s < cf.n - p && same_frame(&of.v[of.n - 1 - s]->frame, &cf.v[cf.n - 1 - s]->frame)) s++;
    size_t mo = of.n - p - s, mc = cf.n - p - s, paired = mo < mc ? mo : mc;
    for (size_t i = 0; i < paired; i++)
        frame_changes(c, name, &of.v[p + i]->frame, &cf.v[p + i]->frame, p + i);
    for (size_t i = paired; i < mc; i++) frame_added(c, name, &cf.v[p + i]->frame, p + i, true);
    for (size_t i = paired; i < mo; i++) frame_added(c, name, NULL, p + i, false);
    bool others = oo.n == co.n;
    for (size_t i = 0; others && i < oo.n; i++) others = same_other(oo.v[i], co.v[i]);
    if (!others) {
        bool has;
        int64_t g = 0, a = 0;
        int st = 0;
        char *place = frame_place(c, NULL, name, 0, &has, &g, &a, &st);
        char *cut = strstr(place, ", frame ");
        if (cut) *cut = 0;
        AppChange *ch = add(c, APP_CH_FRAME, place, fmt("end of sequence %s changed", name), NULL, NULL, NULL);
        set_state(ch, has, g, a, has ? 1 : 0);
    }
    VEC_FREE(&of);
    VEC_FREE(&oo);
    VEC_FREE(&cf);
    VEC_FREE(&co);
}

static void frames_all(Ctx *c)
{
    size_t it = 0;
    const char *key;
    SmapVal v, b;
    while (smap_next(&c->cd->sequences, &it, &key, &v)) {
        const CharSequence *seq = v.p;
        if (!smap_get(c->base.sequences, key, &b)) {
            add(c, APP_CH_FRAME, fmt("sequence %s", key), util_xstrdup("added"), NULL, NULL, NULL);
            continue;
        }
        sequence_changes(c, key, b.p, &seq->items);
    }
    it = 0;
    while (smap_next(c->base.sequences, &it, &key, &b))
        if (!smap_get(&c->cd->sequences, key, NULL))
            add(c, APP_CH_FRAME, fmt("sequence %s", key), util_xstrdup("removed"), NULL, NULL, NULL);
}

/* ---- boxes and box sets ---- */

typedef struct {
    size_t off;
    const char *name; /* the short name of the slot, as the undo steps name it */
} SlotField;

static const SlotField SLOTS[] = {
    {offsetof(FrameBox, atck_box), "atk box"},     {offsetof(FrameBox, atck_box2), "atk box 2"},
    {offsetof(FrameBox, body_box0), "body box 0"}, {offsetof(FrameBox, body_box1), "body box 1"},
    {offsetof(FrameBox, body_box2), "body box 2"}, {offsetof(FrameBox, body_box3), "body box 3"},
    {offsetof(FrameBox, catch_box), "catch box"},  {offsetof(FrameBox, catch_box2), "catch box 2"},
};
enum { N_SLOTS = sizeof SLOTS / sizeof SLOTS[0] };

static int64_t slot_raw(const FrameBox *fb, size_t i)
{
    int64_t v;
    memcpy(&v, (const char *)fb + SLOTS[i].off, sizeof v);
    return v;
}

/* The hit box a slot of the set uses, 0 for none (catch box 2 counts only from 1 to 0x7FFF, as Discard Action reads it). */
static int64_t slot_box(const FrameBox *fb, size_t i)
{
    int64_t raw = slot_raw(fb, i);
    if (!strcmp(SLOTS[i].name, "catch box 2") && !(raw > 0 && raw < 0x8000)) return 0;
    return raw & CONST_BOX_MASK;
}

typedef struct {
    size_t count;
    const CGFrame *first;
    const char *seq;
    size_t k;
    size_t slot; /* for a box: the slot of the first user */
} Users;

/* Counts the frames of the current data that use each box set and each hit box. */
static void count_users(Ctx *c, Users *sets, size_t n_sets, Users *boxes, size_t n_boxes)
{
    size_t it = 0;
    const char *key;
    SmapVal v;
    while (smap_next(&c->cd->sequences, &it, &key, &v)) {
        const CharSequence *seq = v.p;
        size_t k = 0;
        for (size_t i = 0; i < seq->items.n; i++) {
            if (seq->items.v[i].kind != SEQ_ITEM_FRAME) continue;
            const CGFrame *f = &seq->items.v[i].frame;
            size_t frame_k = k++;
            int64_t fb = f->box;
            if (fb < 0 || (size_t)fb >= c->cd->frame_boxes.n) continue;
            if ((size_t)fb < n_sets) {
                Users *u = &sets[fb];
                if (!u->count++) {
                    u->first = f;
                    u->seq = key;
                    u->k = frame_k;
                }
            }
            for (size_t sl = 0; sl < N_SLOTS; sl++) {
                int64_t h = slot_box(&c->cd->frame_boxes.v[fb], sl);
                if (h <= 0 || (size_t)h >= n_boxes) continue;
                Users *u = &boxes[h];
                bool again = false; /* a frame whose set uses the box twice counts once */
                for (size_t q = 0; q < sl && !again; q++) again = slot_box(&c->cd->frame_boxes.v[fb], q) == h;
                if (again) continue;
                if (!u->count++) {
                    u->first = f;
                    u->seq = key;
                    u->k = frame_k;
                    u->slot = sl;
                }
            }
        }
    }
}

static char *used_by(const Users *u)
{
    return u && u->count > 1 ? fmt("(used by %zu frames)", u->count) : NULL;
}

/* "5HK, frame 3, atk box" for a box placed at its first user; "box 0x45" with none */
static char *box_place(Ctx *c, const Users *u, int64_t idx, bool *has, int64_t *g, int64_t *a, int *s)
{
    *has = false;
    if (idx >= CONST_PUSH_BOX_BASE && idx < CONST_PUSH_BOX_BASE + 4)
        return fmt("push box %" PRId64 " (box 0x%" PRIX64 ")", idx - CONST_PUSH_BOX_BASE, idx);
    if (!u || !u->count) return fmt("box 0x%" PRIX64, idx);
    char *frame = frame_place(c, u->first, u->seq, u->k, has, g, a, s);
    char *out = fmt("%s, %s (box 0x%" PRIX64 ")", frame, SLOTS[u->slot].name, idx);
    free(frame);
    return out;
}

static void boxes_all(Ctx *c)
{
    const HitBoxVec *ob = c->base.hit_boxes, *cb = &c->cd->hit_boxes;
    const FrameBoxVec *os = c->base.frame_boxes, *cs = &c->cd->frame_boxes;
    Users *sets = util_xcalloc(cs->n + 1, sizeof *sets);
    Users *boxes = util_xcalloc(cb->n + 1, sizeof *boxes);
    c->set_changed = util_xcalloc(cs->n + 1, sizeof *c->set_changed);
    c->n_set_changed = cs->n;
    c->box_changed = util_xcalloc(cb->n + 1, sizeof *c->box_changed);
    c->n_box_changed = cb->n;
    count_users(c, sets, cs->n, boxes, cb->n);
    bool has;
    int64_t g = 0, a = 0;
    int s = 0;

    for (size_t i = 0; i < cb->n || i < ob->n; i++) {
        if (i >= cb->n) {
            add(c, APP_CH_BOX, fmt("box 0x%zX", i), util_xstrdup("removed"), NULL, NULL, NULL)->index = (int64_t)i;
            continue;
        }
        const HitBox *y = &cb->v[i];
        char *place = box_place(c, &boxes[i], (int64_t)i, &has, &g, &a, &s);
        char *suffix = used_by(&boxes[i]);
        AppChange *ch = NULL;
        if (i >= ob->n) {
            ch = add(c, APP_CH_BOX, place, util_xstrdup("added"),
                     NULL, fmt("x %" PRId64 " y %" PRId64 " width %" PRId64 " height %" PRId64, y->x, y->y, y->w, y->h),
                     suffix);
        } else {
            const HitBox *x = &ob->v[i];
            if (!memcmp(x, y, sizeof *x)) {
                free(place);
                free(suffix);
                continue;
            }
            StrBuf f, o, n, line;
            sb_init(&f);
            sb_init(&o);
            sb_init(&n);
            sb_init(&line);
            const struct {
                const char *label;
                int64_t a, b;
            } parts[] = {{"x", x->x, y->x}, {"y", x->y, y->y}, {"width", x->w, y->w}, {"height", x->h, y->h}};
            for (size_t q = 0; q < 4; q++) {
                if (parts[q].a == parts[q].b) continue;
                const char *sep = f.len ? ", " : "";
                sb_printf(&f, "%s%s", sep, parts[q].label);
                sb_printf(&o, "%s%" PRId64, sep, parts[q].a);
                sb_printf(&n, "%s%" PRId64, sep, parts[q].b);
                sb_printf(&line, "%s%s %" PRId64 " to %" PRId64, sep, parts[q].label, parts[q].a, parts[q].b);
            }
            ch = add(c, APP_CH_BOX, place, sb_take(&f), sb_take(&o), sb_take(&n), suffix);
            free(ch->line); /* "x 40 to 48, y 10 to 12" reads better than the fields and values apart */
            ch->line = fmt("%s: %s%s%s", ch->place, line.s, suffix ? " " : "", nz(suffix));
            sb_free(&line);
        }
        ch->index = (int64_t)i;
        c->box_changed[i] = true;
        if (i >= CONST_PUSH_BOX_BASE && i < CONST_PUSH_BOX_BASE + 4) ch->slot = APP_BOX_SLOT_ORDER[7];
        else if (boxes[i].count && boxes[i].slot < 7) ch->slot = APP_BOX_SLOT_ORDER[boxes[i].slot];
        set_state(ch, has, g, a, s);
        free(suffix);
    }

    for (size_t i = 0; i < cs->n || i < os->n; i++) {
        if (i >= cs->n) {
            add(c, APP_CH_BOX_SET, fmt("box set 0x%zX", i), util_xstrdup("removed"), NULL, NULL, NULL)->index =
                (int64_t)i;
            continue;
        }
        const Users *u = &sets[i];
        char *frame = u->count ? frame_place(c, u->first, u->seq, u->k, &has, &g, &a, &s) : NULL;
        if (!u->count) has = false;
        char *suffix = used_by(u);
        if (i >= os->n) {
            AppChange *ch = add(c, APP_CH_BOX_SET, frame ? fmt("%s, box set 0x%zX", frame, i) : fmt("box set 0x%zX", i),
                                util_xstrdup("added"), NULL, NULL, suffix);
            ch->index = (int64_t)i;
            c->set_changed[i] = true;
            set_state(ch, has, g, a, s);
        } else {
            for (size_t sl = 0; sl < N_SLOTS; sl++) {
                int64_t x = slot_raw(&os->v[i], sl), y = slot_raw(&cs->v[i], sl);
                if (x == y) continue;
                AppChange *ch = add(c, APP_CH_BOX_SET,
                                    frame ? fmt("%s, box set 0x%zX", frame, i) : fmt("box set 0x%zX", i),
                                    fmt("%s uses box", SLOTS[sl].name), fmt("0x%" PRIX64, x), fmt("0x%" PRIX64, y),
                                    suffix);
                ch->index = (int64_t)i;
                c->set_changed[i] = true;
                set_state(ch, has, g, a, s);
            }
        }
        free(frame);
        free(suffix);
    }
    free(sets);
    free(boxes);
}

/* ---- attack rows ---- */

enum { HV_NUM, HV_BOOL, HV_GUARD, HV_STRENGTH, HV_ELEMENT, HV_REACTION };
typedef struct {
    int field;      /* index into HitData.v */
    int64_t mask;   /* the bits the form shows; -1: the whole value */
    int how;        /* HV_ */
    const char *label;
} HitPart;

#define HF(name) (int)(offsetof(HitData, name) / sizeof(int64_t))
/* The hit form's controls (app_inspector.c), in its order, each with the bits of the row it shows. */
static const HitPart HIT_PARTS[] = {
    {HF(damage), -1, HV_NUM, "Damage on Hit"},
    {HF(atck_kind), CONST_A_SPECIAL, HV_BOOL, "Special Move (Chip + Meter)"},
    {HF(atck_kind), CONST_A_HYPER, HV_BOOL, "Hyper Combo (Chip + Scaling)"},
    {HF(atck_kind), CONST_A_CLS_40, HV_BOOL, "Cmd/Throw (0x40)"},
    {HF(atck_kind), CONST_A_CLS_80, HV_BOOL, "Chip Bit (0x80)"},
    {HF(hit_flag), CONST_NO_CHIP, HV_BOOL, "No Chip Damage"},
    {HF(hit_flag), CONST_NO_SCALE, HV_BOOL, "No Combo Scaling"},
    {HF(hit_flag), CONST_NO_COMBO, HV_BOOL, "Don't Count Combo"},
    {HF(hit_flag), CONST_NO_KO, HV_BOOL, "Non-Lethal (No KO)"},
    {HF(atck_kind), CONST_A_GUARD_MASK, HV_GUARD, "Guard"},
    {HF(damage_kind), CONST_K_LV_MASK, HV_STRENGTH, "Strength"},
    {HF(damage_kind), CONST_K_LOW, HV_BOOL, "Lower-Body Hit Anim (K_LOW)"},
    {HF(damage_kind), CONST_K_BACK_MAX, HV_BOOL, "Max Block Push (K_BACK_MAX)"},
    {HF(damage_kind), CONST_K_ELEM_MASK, HV_ELEMENT, "Element"},
    {HF(hit_stop), -1, HV_NUM, "Hitstop"},
    {HF(guard_time), -1, HV_NUM, "Blockstun (0=default)"},
    {HF(sandbag_time), -1, HV_NUM, "Air Tech Lockout"},
    {HF(sleep_time), -1, HV_NUM, "Down Time"},
    {HF(catch_ng_time), 0x3F, HV_NUM, "Throw Invuln"},
    {HF(piyo), -1, HV_NUM, "Dizzy/Stun"},
    {HF(hit_cnt), -1, HV_NUM, "Hit Count"},
    {HF(jug), -1, HV_NUM, "Armor Damage"},
    {HF(abyss_jug), -1, HV_NUM, "Abyss Armor Dmg"},
    {HF(damage_type), CONST_DM_NO_MASK, HV_REACTION, "Reaction Type"},
    {HF(hit_flag), CONST_BLACK_COMBO, HV_BOOL, "Launcher (Super Jump Cancel)"},
    {HF(hit_flag), CONST_AERIAL_FINISH, HV_BOOL, "Aerial Finisher"},
    {HF(damage_type), CONST_FLY_SCREEN, HV_BOOL, "Camera Follow Offscreen"},
    {HF(damage_type), CONST_NO_VEC, HV_BOOL, "Fixed Angle (NO_VEC)"},
    {HF(damage_type), CONST_NO_ZU, HV_BOOL, "No Corner Pushback (NO_ZU)"},
    {HF(hit_flag), CONST_NO_WEIGHT, HV_BOOL, "Ignore Weight (NO_WEIGHT)"},
    {HF(power), 0x0F, HV_NUM, "Knockback Power (0..15)"},
    {HF(vector), -1, HV_NUM, "Launch Angle (0..31)"},
    {HF(shc), 0x3F, HV_NUM, "On Hit Base (0..63)"},
    {HF(shc), 0x40, HV_BOOL, "No Attacker Meter on Hit"},
    {HF(hit_mark), -1, HV_NUM, "Hit Spark"},
    {HF(hit_se), -1, HV_NUM, "Hit Sound"},
    {HF(score), -1, HV_NUM, "Score"},
    {HF(atck_range), -1, HV_NUM, "Range Byte"},
    {HF(cpu_answer_no), -1, HV_NUM, "AI Answer"},
    {HF(range_box), -1, HV_NUM, "AI Range Box 1"},
    {HF(range_box2), -1, HV_NUM, "AI Range Box 2"},
    {HF(unk_13), -1, HV_NUM, "Special Flag (unk_13)"},
    {HF(unk_15), -1, HV_NUM, "Hyper/Move ID (unk_15)"},
    {HF(unk_1a_0), -1, HV_NUM, "Extra Hit Stun (unk_1a[0])"},
    {HF(unk_1a_1), CONST_EX_PULL, HV_BOOL, "Pull on Grounded Hit/Block (EX_PULL)"},
    {HF(unk_1a_1), 0xFE, HV_NUM, "Ex Flags, other bits (unk_1a[1])"},
};
#undef HF

/* The row's fields by their C names, for bits no control of the form shows. */
static const char *const HIT_RAW_NAMES[C_DATA_HIT_DATA_FIELDS] = {
    "damage", "damage_type", "atck_kind", "damage_kind", "piyo", "hit_stop", "sandbag_time", "sleep_time", "vector",
    "power", "atck_range", "hit_mark", "score", "hit_se", "shc", "jug", "range_box", "range_box2", "hit_flag",
    "unk_13", "guard_time", "unk_15", "catch_ng_time", "abyss_jug", "hit_cnt", "cpu_answer_no", "unk_1a_0", "unk_1a_1",
};

static char *hit_value(const HitPart *p, int64_t raw)
{
    int64_t v = p->mask == -1 ? raw : raw & p->mask;
    switch (p->how) {
    case HV_BOOL: return util_xstrdup(v ? "on" : "off");
    case HV_GUARD: return field_bits_choice_label(constants_guard_types, CONSTANTS_N_GUARD_TYPES, v, 0);
    case HV_STRENGTH: return field_bits_choice_label(constants_strength_levels, CONSTANTS_N_STRENGTH_LEVELS, v, 2);
    case HV_ELEMENT: {
        const char *e = constants_element_name(v);
        return util_xstrdup(e ? e : constants_elements[0].name);
    }
    case HV_REACTION: {
        const ConstIdNameDesc *dm = constants_dm_type(v);
        return dm ? util_xstrdup(dm->name) : fmt("%" PRId64 ": Unknown", v);
    }
    default: return num(v);
    }
}

/* "attack row 0x12 (5HK)": the name the Attack choice shows, when there is one */
static char *hit_place(const App *app, size_t row)
{
    const char *name = app->char_catalog ? move_catalog_catalog_hit_label(app->char_catalog, (int64_t)row) : "";
    if (!*nz(name) && row < app->char_data->hit_data.n) name = app->char_data->hit_data.v[row].comment;
    if (!*nz(name)) name = c_data_intstr_get(&app->char_data->atck_names, (int64_t)row);
    return *nz(name) ? fmt("attack row 0x%02zX (%s)", row, name) : fmt("attack row 0x%02zX", row);
}

static void hit_rows_all(Ctx *c)
{
    const HitDataVec *ov = c->base.hit_data, *cv = &c->cd->hit_data;
    for (size_t r = 0; r < cv->n || r < ov->n; r++) {
        if (r >= cv->n || r >= ov->n) {
            AppChange *ch = add(c, APP_CH_HIT_ROW, r < cv->n ? hit_place(c->app, r) : fmt("attack row 0x%02zX", r),
                                util_xstrdup(r < cv->n ? "added" : "removed"), NULL, NULL, NULL);
            ch->atck_no = r < cv->n ? (int64_t)r : -1;
            continue;
        }
        const HitData *x = &ov->v[r], *y = &cv->v[r];
        int64_t shown[C_DATA_HIT_DATA_FIELDS] = {0};
        for (size_t i = 0; i < sizeof HIT_PARTS / sizeof HIT_PARTS[0]; i++) {
            const HitPart *p = &HIT_PARTS[i];
            shown[p->field] |= p->mask;
            int64_t a = x->v[p->field], b = y->v[p->field];
            if (p->mask != -1) {
                a &= p->mask;
                b &= p->mask;
            }
            if (a == b) continue;
            AppChange *ch = add(c, APP_CH_HIT_ROW, hit_place(c->app, r), util_xstrdup(p->label),
                                hit_value(p, x->v[p->field]), hit_value(p, y->v[p->field]), NULL);
            ch->atck_no = (int64_t)r;
        }
        for (size_t f = 0; f < C_DATA_HIT_DATA_FIELDS; f++) {
            int64_t rest = (x->v[f] ^ y->v[f]) & ~shown[f];
            if (!rest) continue;
            AppChange *ch = add(c, APP_CH_HIT_ROW, hit_place(c->app, r), util_xstrdup(HIT_RAW_NAMES[f]),
                                fmt("0x%" PRIX64, x->v[f]), fmt("0x%" PRIX64, y->v[f]), NULL);
            ch->atck_no = (int64_t)r;
        }
        if (strcmp(nz(x->comment), nz(y->comment))) {
            AppChange *ch = add(c, APP_CH_HIT_ROW, hit_place(c->app, r), util_xstrdup("Comment"),
                                fmt("\"%s\"", nz(x->comment)), fmt("\"%s\"", nz(y->comment)), NULL);
            ch->atck_no = (int64_t)r;
        }
    }
}

/* ---- the rule tables: each rule as (key, text); rules equal in both are dropped, a key left on both sides is one line
 * "old to new", the rest "added" or "removed" ---- */

typedef struct {
    char *key;
    char *text;
    int64_t atck_no;
    bool used;
} RuleText;
typedef VEC(RuleText) RuleTexts;

static void rule_push(RuleTexts *v, char *key, char *text, int64_t atck_no)
{
    RuleText r = {key, text, atck_no, false};
    VEC_PUSH(v, r);
}

static void rules_free(RuleTexts *v)
{
    for (size_t i = 0; i < v->n; i++) {
        free(v->v[i].key);
        free(v->v[i].text);
    }
    VEC_FREE(v);
}

static void rules_diff(Ctx *c, AppChangeKind kind, const char *what, RuleTexts *o, RuleTexts *n, bool pair)
{
    for (size_t j = 0; j < n->n; j++)
        for (size_t i = 0; i < o->n; i++)
            if (!o->v[i].used && !strcmp(o->v[i].key, n->v[j].key) && !strcmp(o->v[i].text, n->v[j].text)) {
                o->v[i].used = n->v[j].used = true;
                break;
            }
    for (size_t j = 0; j < n->n; j++) {
        if (n->v[j].used) continue;
        size_t i = 0;
        while (pair && i < o->n && (o->v[i].used || strcmp(o->v[i].key, n->v[j].key))) i++;
        if (!pair) i = o->n;
        AppChange *ch;
        if (i < o->n) {
            o->v[i].used = true;
            ch = add(c, kind, util_xstrdup(n->v[j].key), util_xstrdup(what), util_xstrdup(o->v[i].text),
                     util_xstrdup(n->v[j].text), NULL);
        } else {
            ch = add(c, kind, util_xstrdup(n->v[j].key), fmt("%s added", what), NULL, util_xstrdup(n->v[j].text), NULL);
        }
        n->v[j].used = true;
        ch->atck_no = n->v[j].atck_no;
    }
    for (size_t i = 0; i < o->n; i++) {
        if (o->v[i].used) continue;
        AppChange *ch = add(c, kind, util_xstrdup(o->v[i].key), fmt("%s removed", what), NULL,
                            util_xstrdup(o->v[i].text), NULL);
        ch->atck_no = o->v[i].atck_no;
    }
    rules_free(o);
    rules_free(n);
}

/* the place of a rule on an attack row: the row's place for this character, else the other character's row */
static char *row_key(const Ctx *c, int64_t pl_type, int64_t row)
{
    if (pl_type == c->app->char_id && row >= 0) return hit_place(c->app, (size_t)row);
    return fmt("character %02" PRIX64 ", attack row 0x%02" PRIX64, pl_type, row);
}

static char *with_comment(StrBuf *sb, const char *comment)
{
    enum { COMMENT_MAX = 60 }; /* a rule's comment can run to a paragraph: the line keeps its start */
    if (comment && strlen(comment) > COMMENT_MAX) sb_printf(sb, " \"%.*s...\"", COMMENT_MAX - 3, comment);
    else if (comment && *comment) sb_printf(sb, " \"%s\"", comment);
    return sb_take(sb);
}

static char *bounce_text(const BounceRule *r)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "property %" PRId64, r->prop);
    if (r->need_air) sb_puts(&sb, ", airborne target");
    if (r->no_fly_screen) sb_puts(&sb, ", no offscreen camera");
    if (r->height != 0.0) sb_printf(&sb, ", height %g", r->height);
    for (int s = 0; s < 4; s++) { /* what it does to an opponent in the air, then on the ground (air_hit_rules, ground_hit_rules) */
        const BounceAir *a = s < 2 ? &r->air[s] : &r->ground[s - 2];
        if (!a->on) continue;
        sb_printf(&sb, ", %s (%s): %s", s < 2 ? "in the air" : "on the ground", s & 1 ? "heavy" : "light",
                  a->down == 2 ? "hard knockdown" : a->down == 1 ? "soft knockdown" : "own reaction");
        if (a->launch) sb_printf(&sb, ", angle %" PRId64 ", power %" PRId64, a->vector, a->power);
    }
    return with_comment(&sb, r->comment);
}

static void bounce_all(Ctx *c)
{
    RuleTexts o = {0}, n = {0};
    for (size_t i = 0; i < c->base.tables->bounce_rules.n; i++) {
        const BounceRule *r = &c->base.tables->bounce_rules.v[i];
        rule_push(&o, row_key(c, r->pl_type, r->atck_no), bounce_text(r), r->pl_type == c->app->char_id ? r->atck_no : -1);
    }
    for (size_t i = 0; i < c->app->bounce_rules.n; i++) {
        const BounceRule *r = &c->app->bounce_rules.v[i];
        rule_push(&n, row_key(c, r->pl_type, r->atck_no), bounce_text(r), r->pl_type == c->app->char_id ? r->atck_no : -1);
    }
    rules_diff(c, APP_CH_BOUNCE, "bounce rule", &o, &n, true);
}

static char *cancel_key(const Ctx *c, const CancelRule *r)
{
    if (!r->act_kind) return row_key(c, r->pl_type, r->move_id);
    const char *name = r->pl_type == c->app->char_id ? c_data_intstr_get(&c->cd->sp_names, r->move_id) : NULL;
    return *nz(name) ? fmt("special 0x%02" PRIX64 " (%s)", r->move_id, name)
                     : fmt("character %02" PRIX64 ", special 0x%02" PRIX64, r->pl_type, r->move_id);
}

static char *cancel_text(const CancelRule *r)
{
    StrBuf sb;
    sb_init(&sb);
    static const char *const names[3] = {"Jump", "Special", "Hyper"};
    for (int b = 0; b < 3; b++)
        if (r->flags & (1 << b)) sb_printf(&sb, "%s%s", sb.len ? ", " : "", names[b]);
    if (!sb.len) sb_puts(&sb, "no cancel");
    if (r->vers && r->vers != CANCEL_VERS_ALL) {
        static const char *const vers[4] = {"LP", "LK", "HP", "HK"};
        sb_puts(&sb, " (");
        bool first = true;
        for (int b = 0; b < 4; b++)
            if (r->vers & (1 << b)) {
                sb_printf(&sb, "%s%s", first ? "" : " ", vers[b]);
                first = false;
            }
        sb_puts(&sb, ")");
    }
    return with_comment(&sb, r->comment);
}

static void cancel_all(Ctx *c)
{
    RuleTexts o = {0}, n = {0};
    for (size_t i = 0; i < c->base.tables->cancel_rules.n; i++) {
        const CancelRule *r = &c->base.tables->cancel_rules.v[i];
        rule_push(&o, cancel_key(c, r), cancel_text(r), !r->act_kind && r->pl_type == c->app->char_id ? r->move_id : -1);
    }
    for (size_t i = 0; i < c->app->cancel_rules.n; i++) {
        const CancelRule *r = &c->app->cancel_rules.v[i];
        rule_push(&n, cancel_key(c, r), cancel_text(r), !r->act_kind && r->pl_type == c->app->char_id ? r->move_id : -1);
    }
    rules_diff(c, APP_CH_CANCEL, "cancel", &o, &n, true);
}

static char *char_key(const Ctx *c, const char *what, int64_t pl_type)
{
    return pl_type == c->app->char_id ? util_xstrdup(what) : fmt("%s of character %02" PRIX64, what, pl_type);
}

/* the reverse beat row of a character: "default" without one, "off" at 0, else the percent */
static char *rbeat_text(const RbeatVec *v, int64_t pl_type)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].pl_type == pl_type) {
            StrBuf sb;
            sb_init(&sb);
            if (v->v[i].pct) sb_printf(&sb, "on, %" PRId64 "%%", v->v[i].pct);
            else sb_puts(&sb, "off");
            return with_comment(&sb, v->v[i].comment);
        }
    return util_xstrdup("default");
}

static char *chains_text(const ChainOffVec *v, int64_t pl_type)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].pl_type == pl_type) {
            StrBuf sb;
            sb_init(&sb);
            sb_puts(&sb, "off");
            return with_comment(&sb, v->v[i].comment);
        }
    return util_xstrdup("on");
}

static void push_type(IntVec *types, int64_t t)
{
    for (size_t i = 0; i < types->n; i++)
        if (types->v[i] == t) return;
    VEC_PUSH(types, t);
}

static void per_character_all(Ctx *c)
{
    IntVec types = {0};
    for (size_t i = 0; i < c->base.tables->rbeat_rules.n; i++) push_type(&types, c->base.tables->rbeat_rules.v[i].pl_type);
    for (size_t i = 0; i < c->app->rbeat_rules.n; i++) push_type(&types, c->app->rbeat_rules.v[i].pl_type);
    for (size_t i = 0; i < types.n; i++) {
        char *a = rbeat_text(&c->base.tables->rbeat_rules, types.v[i]), *b = rbeat_text(&c->app->rbeat_rules, types.v[i]);
        if (strcmp(a, b)) add(c, APP_CH_RBEAT, char_key(c, "reverse beat", types.v[i]), util_xstrdup(""), a, b, NULL);
        else {
            free(a);
            free(b);
        }
    }
    types.n = 0;
    for (size_t i = 0; i < c->base.tables->chain_off_rules.n; i++) push_type(&types, c->base.tables->chain_off_rules.v[i].pl_type);
    for (size_t i = 0; i < c->app->chain_off_rules.n; i++) push_type(&types, c->app->chain_off_rules.v[i].pl_type);
    for (size_t i = 0; i < types.n; i++) {
        char *a = chains_text(&c->base.tables->chain_off_rules, types.v[i]), *b = chains_text(&c->app->chain_off_rules, types.v[i]);
        if (strcmp(a, b)) add(c, APP_CH_CHAINS, char_key(c, "chains", types.v[i]), util_xstrdup(""), a, b, NULL);
        else {
            free(a);
            free(b);
        }
    }
    VEC_FREE(&types);
}

static char *from_text(const NmlFromRule *r)
{
    if (r->comment && *r->comment) return util_xstrdup(r->comment);
    return fmt("normal 0x%02" PRIX64 " (directions 0x%" PRIX64 ") from attack row 0x%02" PRIX64, r->tgt, r->dirs, r->src);
}

/* A From rule is in the set or not: it is only added or removed, never paired with another. */
static void from_all(Ctx *c)
{
    RuleTexts o = {0}, n = {0};
    for (size_t i = 0; i < c->base.tables->from_rules.n; i++) {
        const NmlFromRule *r = &c->base.tables->from_rules.v[i];
        rule_push(&o, char_key(c, "From limits", r->pl_type), from_text(r), -1);
    }
    for (size_t i = 0; i < c->app->from_rules.n; i++) {
        const NmlFromRule *r = &c->app->from_rules.v[i];
        rule_push(&n, char_key(c, "From limits", r->pl_type), from_text(r), -1);
    }
    rules_diff(c, APP_CH_FROM, "rule", &o, &n, false);
}

static char *pds_exempt_text(const PdsExemptRule *r)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "exempt");
    return with_comment(&sb, r->comment);
}

static char *pds_opt_text(const PdsOptRule *r)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "group %" PRId64 ", free uses %" PRId64, r->group, r->free_uses);
    return with_comment(&sb, r->comment);
}

static char *pds_inst_key(const PdsInstallRule *r)
{
    const PdsInstallDef *def = c_data_pds_install_by_id(r->id);
    return def ? fmt("PDS install (%s)", def->label) : fmt("PDS install #%" PRId64, r->id);
}

static char *pds_inst_text(const PdsInstallRule *r)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "exempt");
    return with_comment(&sb, r->comment);
}

static void pds_all(Ctx *c)
{
    if (!c->base.tables) return;
    {
        RuleTexts o = {0}, n = {0};
        for (size_t i = 0; i < c->base.tables->pds_data.exempt.n; i++) {
            const PdsExemptRule *r = &c->base.tables->pds_data.exempt.v[i];
            rule_push(&o, row_key(c, r->pl_type, r->atck_no), pds_exempt_text(r),
                      r->pl_type == c->app->char_id ? r->atck_no : -1);
        }
        for (size_t i = 0; i < c->app->pds_data.exempt.n; i++) {
            const PdsExemptRule *r = &c->app->pds_data.exempt.v[i];
            rule_push(&n, row_key(c, r->pl_type, r->atck_no), pds_exempt_text(r),
                      r->pl_type == c->app->char_id ? r->atck_no : -1);
        }
        rules_diff(c, APP_CH_PDS, "PDS whitelist", &o, &n, false);
    }
    {
        RuleTexts o = {0}, n = {0};
        for (size_t i = 0; i < c->base.tables->pds_data.opts.n; i++) {
            const PdsOptRule *r = &c->base.tables->pds_data.opts.v[i];
            rule_push(&o, row_key(c, r->pl_type, r->atck_no), pds_opt_text(r),
                      r->pl_type == c->app->char_id ? r->atck_no : -1);
        }
        for (size_t i = 0; i < c->app->pds_data.opts.n; i++) {
            const PdsOptRule *r = &c->app->pds_data.opts.v[i];
            rule_push(&n, row_key(c, r->pl_type, r->atck_no), pds_opt_text(r),
                      r->pl_type == c->app->char_id ? r->atck_no : -1);
        }
        rules_diff(c, APP_CH_PDS, "PDS override", &o, &n, true);
    }
    {
        RuleTexts o = {0}, n = {0};
        for (size_t i = 0; i < c->base.tables->pds_data.installs.n; i++) {
            const PdsInstallRule *r = &c->base.tables->pds_data.installs.v[i];
            rule_push(&o, pds_inst_key(r), pds_inst_text(r), -1);
        }
        for (size_t i = 0; i < c->app->pds_data.installs.n; i++) {
            const PdsInstallRule *r = &c->app->pds_data.installs.v[i];
            rule_push(&n, pds_inst_key(r), pds_inst_text(r), -1);
        }
        rules_diff(c, APP_CH_PDS, "PDS install exemption", &o, &n, false);
    }
}

/* ---- the on-whiff gauge ---- */

static void gauge_all(Ctx *c)
{
    static const char *const labels[4] = {"L", "M", "H", "Ex"};
    const IntVec *o = &c->base.tables->atck_gauge_tbl, *n = &c->app->atck_gauge_tbl;
    for (size_t i = 0; i < o->n || i < n->n; i++) {
        if (i < o->n && i < n->n && o->v[i] == n->v[i]) continue;
        AppChange *ch = add(c, APP_CH_GAUGE, util_xstrdup("on-whiff gauge of the normals"),
                            i < 4 ? util_xstrdup(labels[i]) : fmt("[%zu]", i), i < o->n ? num(o->v[i]) : NULL,
                            i < n->n ? num(n->v[i]) : NULL, NULL);
        ch->index = (int64_t)i;
    }
    for (size_t i = 0; i < c->app->edited_whiffs.n; i++) {
        const AppEditedWhiff *w = &c->app->edited_whiffs.v[i];
        const char *file = w->file_path ? w->file_path : "";
        const char *base = strrchr(file, '/');
        const char *base2 = strrchr(file, '\\');
        if (base2 > base) base = base2;
        base = base ? base + 1 : file;
        const char *func = w->entry ? nz(w->entry->func_name) : "";
        AppChange *ch = add(c, APP_CH_WHIFF,
                            *func ? fmt("on-whiff gauge, %s (%s:%" PRId64 ")", func, base, w->line_no)
                                  : fmt("on-whiff gauge, %s:%" PRId64, base, w->line_no),
                            util_xstrdup(""), w->entry ? num(w->entry->amount) : NULL, num(w->amount), NULL);
        ch->index = (int64_t)i;
    }
}

/* ---- staged source operations: one line per kind and key, the last value staged ---- */

static char *op_value(const SrcOp *op)
{
    StrBuf sb;
    sb_init(&sb);
    if (op->macro) sb_puts(&sb, op->macro);
    if (op->level.set) sb_printf(&sb, "%slevel %" PRId64, sb.len ? ", " : "", op->level.v);
    if (op->entry.set) sb_printf(&sb, "%sentry %" PRId64, sb.len ? ", " : "", op->entry.v);
    if (op->has_value) {
        if (op->value.is_float) sb_printf(&sb, "%s%g", sb.len ? ", " : "", op->value.f);
        else sb_printf(&sb, "%s%" PRId64, sb.len ? ", " : "", op->value.i);
    }
    if (op->has_rules) sb_printf(&sb, "%s%zu rules", sb.len ? ", " : "", op->n_rules);
    return sb_take(&sb);
}

static void source_all(Ctx *c)
{
    const SrcStage *st = c->app->src_stage;
    for (size_t i = 0; st && i < st->ops.n; i++) {
        const SrcOp *op = &st->ops.v[i].op;
        bool later = false; /* a later op of the same kind and key wins */
        for (size_t j = i + 1; j < st->ops.n && !later; j++)
            later = !strcmp(nz(st->ops.v[j].op.kind), nz(op->kind)) && !strcmp(nz(st->ops.v[j].op.key), nz(op->key));
        if (later) continue;
        char *stem, *func;
        int axis;
        int64_t ordinal;
        if (!strcmp(nz(op->kind), "shot") && src_stage_shot_key_parse(op->key, &stem, &func, &axis, &ordinal)) {
            /* a shot's speed: "Hadouken (LP) speed x (src/shl05_01.c, shl05_01_move)", the value read before the first
             * staged edit of this literal, and the last */
            double first = op->old;
            for (size_t j = 0; j < i; j++)
                if (!strcmp(nz(st->ops.v[j].op.kind), "shot") && !strcmp(nz(st->ops.v[j].op.key), nz(op->key))) {
                    first = st->ops.v[j].op.old;
                    break;
                }
            char *place = fmt("%s speed %c (src/%s.c, %s)", op->macro ? op->macro : stem, axis ? 'y' : 'x', stem, func);
            AppChange *ch = add(c, APP_CH_SOURCE, place, util_xstrdup("speed"), fmt("%g", first),
                                fmt("%g", op->value.is_float ? op->value.f : (double)op->value.i), NULL);
            ch->index = (int64_t)i;
            free(stem);
            free(func);
            continue;
        }
        const char *name = app_undo_op_name(op);
        bool keyed = strcmp(nz(op->kind), "prop") && op->key && *op->key && !strstr(name, op->key);
        char *place = keyed ? fmt("%s (%s)", name, op->key) : util_xstrdup(name);
        AppChange *ch = add(c, APP_CH_SOURCE, place, util_xstrdup("set to"), NULL, op_value(op), NULL);
        ch->index = (int64_t)i;
    }
}

/* ---- the movelist overrides: one line per changed value, named by its path ---- */

static char *json_text(const PyJson *v)
{
    if (!v) return util_xstrdup("none");
    char *s = pyjson_dumps(v, -1, true, false);
    if (strlen(s) > 60) strcpy(s + 57, "...");
    return s;
}

static void json_diff(Ctx *c, const char *path, const PyJson *a, const PyJson *b, int depth)
{
    if (a && b && pyjson_equal(a, b)) return;
    if (depth < 3 && a && b && pyjson_type(a) == PYJSON_OBJECT && pyjson_type(b) == PYJSON_OBJECT) {
        for (size_t i = 0; i < pyjson_obj_len(b); i++) {
            const char *k = pyjson_obj_key(b, i);
            char *sub = *path ? fmt("%s.%s", path, k) : util_xstrdup(k);
            json_diff(c, sub, pyjson_obj_get(a, k), pyjson_obj_val(b, i), depth + 1);
            free(sub);
        }
        for (size_t i = 0; i < pyjson_obj_len(a); i++) {
            const char *k = pyjson_obj_key(a, i);
            if (pyjson_obj_get(b, k)) continue;
            char *sub = *path ? fmt("%s.%s", path, k) : util_xstrdup(k);
            json_diff(c, sub, pyjson_obj_val(a, i), NULL, depth + 1);
            free(sub);
        }
        return;
    }
    if (!a && !b) return;
    add(c, APP_CH_MOVELIST, util_xstrdup("movelist page"), util_xstrdup(*path ? path : "page"), json_text(a),
        json_text(b), NULL);
}

static void movelist_all(Ctx *c)
{
    if (!app_overrides_dirty(c->app)) return;
    json_diff(c, "", c->app->overrides_saved, c->app->overrides, 0);
}

/* ---- the unsaved areas no line covers ---- */

#define K(kind) (1u << (kind))
/* The kinds of line that cover an area of app_unsaved_areas: "source" is set by every rule table and the gauge too
 * (dirty_src_c), "character data" by the frames, boxes and attack rows, a rule table by its own kind (app_areas.h; the
 * gauge's area also by the special whiffs). 0: an area this list does not know. */
static unsigned kinds_covering(const char *area)
{
    if (!strcmp(area, "character data")) return K(APP_CH_FRAME) | K(APP_CH_BOX) | K(APP_CH_BOX_SET) | K(APP_CH_HIT_ROW);
    if (!strcmp(area, "character properties")) return K(APP_CH_SOURCE);
    if (!strcmp(area, "movelist page")) return K(APP_CH_MOVELIST);
    unsigned source = K(APP_CH_SOURCE) | K(APP_CH_WHIFF);
    for (int i = 0; i < APP_AREA_COUNT; i++) source |= K(app_areas[i].kind);
    if (!strcmp(area, "source")) return source;
    for (int i = 0; i < APP_AREA_COUNT; i++)
        if (!strcmp(area, app_areas[i].name)) return K(app_areas[i].kind) | (i == APP_AREA_GAUGE ? K(APP_CH_WHIFF) : 0);
    return 0;
}
#undef K

/* An unsaved area no line names (a reordering of rows, an area this list does not know) gets one line of its own, so
 * the list is never empty while the status bar names an area. */
static void uncovered_all(Ctx *c)
{
    unsigned found = 0;
    for (size_t j = 0; j < c->out->n; j++) found |= 1u << c->out->v[j].kind;
    StrList areas = app_unsaved_areas(c->app);
    for (size_t i = 0; i < areas.n; i++) {
        bool covered = (found & kinds_covering(areas.v[i])) != 0;
        if (!covered)
            add(c, APP_CH_OTHER, util_xstrdup(areas.v[i]), util_xstrdup("changed (the order of its rows, or what the "
                                                                        "list cannot name)"), NULL, NULL, NULL);
    }
    strlist_free(&areas);
}

/* ---- the list ---- */

/* The order of the list: by kind, then by place (the state and step, the row, the index), then as found. */
static int cmp_change(const void *a, const void *b)
{
    const AppChange *x = a, *y = b;
    if (x->kind != y->kind) return x->kind < y->kind ? -1 : 1;
    if (x->has_state != y->has_state) return x->has_state ? -1 : 1;
    if (x->has_state) {
        if (x->group != y->group) return x->group < y->group ? -1 : 1;
        if (x->anim != y->anim) return x->anim < y->anim ? -1 : 1;
        if (x->step != y->step) return x->step < y->step ? -1 : 1;
    }
    if (x->atck_no != y->atck_no) return x->atck_no < y->atck_no ? -1 : 1;
    if (x->index != y->index) return x->index < y->index ? -1 : 1;
    return 0;
}

/* qsort is not stable: sort (change, position found) pairs so equal places keep the order they were found in. */
typedef struct {
    AppChange ch;
    size_t ord;
} Ordered;

static int cmp_ordered(const void *a, const void *b)
{
    const Ordered *x = a, *y = b;
    int r = cmp_change(&x->ch, &y->ch);
    return r ? r : x->ord < y->ord ? -1 : x->ord > y->ord;
}

static void sort_changes(AppChangeVec *v)
{
    if (v->n < 2) return;
    Ordered *tmp = util_xmalloc(v->n * sizeof *tmp);
    for (size_t i = 0; i < v->n; i++) tmp[i] = (Ordered){v->v[i], i};
    qsort(tmp, v->n, sizeof *tmp, cmp_ordered);
    for (size_t i = 0; i < v->n; i++) v->v[i] = tmp[i].ch;
    free(tmp);
}

/* ---- the marks of the move tree: the states and attack rows the list touches ---- */

static bool pair_in(const IntVec *v, int64_t g, int64_t a)
{
    for (size_t i = 0; i + 1 < v->n; i += 2)
        if (v->v[i] == g && v->v[i + 1] == a) return true;
    return false;
}

static void push_pair(IntVec *v, int64_t g, int64_t a)
{
    if (pair_in(v, g, a)) return;
    VEC_PUSH(v, g);
    VEC_PUSH(v, a);
}

static bool int_in(const IntVec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

/* A state is touched by a line on one of its frames, and by a changed box set or box that one of its frames uses. */
static void compute_marks(Ctx *c)
{
    App *app = c->app;
    app->changes_states.n = 0;
    app->changes_rows.n = 0;
    bool boxes = false;
    for (size_t i = 0; i < c->out->n; i++) {
        const AppChange *ch = &c->out->v[i];
        if (ch->has_state) push_pair(&app->changes_states, ch->group, ch->anim);
        if (ch->atck_no >= 0 && !int_in(&app->changes_rows, ch->atck_no)) VEC_PUSH(&app->changes_rows, ch->atck_no);
        if (ch->kind == APP_CH_BOX || ch->kind == APP_CH_BOX_SET) boxes = true;
    }
    for (size_t i = 0; boxes && i < c->cd->actions.n; i++) {
        const ActionEntry *a = &c->cd->actions.v[i];
        if (pair_in(&app->changes_states, a->group, a->anim_idx)) continue;
        size_t n = 0;
        CGFrame **frs = app_anim_frames(app, a->group, a->anim_idx, &n);
        bool hit = false;
        for (size_t j = 0; j < n && !hit; j++) {
            int64_t fb = frs[j]->box;
            if (fb < 0 || (size_t)fb >= c->cd->frame_boxes.n) continue;
            hit = (size_t)fb < c->n_set_changed && c->set_changed[fb];
            for (size_t s = 0; s < N_SLOTS && !hit; s++) {
                int64_t h = slot_box(&c->cd->frame_boxes.v[fb], s);
                hit = h > 0 && (size_t)h < c->n_box_changed && c->box_changed[h];
            }
        }
        free(frs);
        if (hit) push_pair(&app->changes_states, a->group, a->anim_idx);
    }
}

static void compute(App *app)
{
    changes_clear(&app->changes);
    app->changes_states.n = 0;
    app->changes_rows.n = 0;
    Ctx c = {0};
    c.app = app;
    c.cd = app->char_data;
    c.out = &app->changes;
    if (!c.cd || !app_saved_data(app, &c.base)) return;
    frames_all(&c);
    boxes_all(&c);
    hit_rows_all(&c);
    bounce_all(&c);
    cancel_all(&c);
    per_character_all(&c);
    from_all(&c);
    pds_all(&c);
    gauge_all(&c);
    source_all(&c);
    movelist_all(&c);
    uncovered_all(&c);
    compute_marks(&c);
    VEC_FREE(&c.homes);
    free(c.set_changed);
    free(c.box_changed);
    sort_changes(&app->changes);
}

const AppChangeVec *app_changes(App *app)
{
    static const AppChangeVec none = {0};
    if (!app) return &none;
    if (!app->changes_valid) {
        compute(app);
        app->changes_valid = true;
    }
    return &app->changes;
}

/* ---- the saved boxes as ghosts on the canvas ---- */

/* The saved counterpart of the frame fr of the current data: the frame at the same index of the same sequence in the
 * baseline; NULL when there is none. */
static const CGFrame *saved_frame(const App *app, const AppSavedData *base, const CGFrame *fr)
{
    size_t it = 0;
    const char *key;
    SmapVal v, b;
    while (smap_next(&app->char_data->sequences, &it, &key, &v)) {
        const CharSequence *seq = v.p;
        size_t k = 0;
        bool found = false;
        for (size_t i = 0; i < seq->items.n && !found; i++) {
            if (seq->items.v[i].kind != SEQ_ITEM_FRAME) continue;
            if (&seq->items.v[i].frame == fr) found = true;
            else k++;
        }
        if (!found) continue;
        if (!smap_get(base->sequences, key, &b)) return NULL;
        const SeqItemVec *items = b.p;
        for (size_t i = 0; i < items->n; i++) {
            if (items->v[i].kind != SEQ_ITEM_FRAME) continue;
            if (!k--) return &items->v[i].frame;
        }
        return NULL;
    }
    return NULL;
}

bool app_changes_draw_ghosts(App *app, double ox, double oy, double sx, double sy)
{
    app->changes_ghosts = 0;
    Tkc *tk = app->tk;
    if (!app->canvas || !app->char_data || !app->var_show_saved || !tkc_var_get_bool(tk, app->var_show_saved))
        return true;
    AppSavedData base;
    CGFrame *fr = app_current_frame(app);
    if (!fr || !app_saved_data(app, &base)) return true;
    const CGFrame *sf = saved_frame(app, &base, fr);
    if (!sf) return true;
    bool face_right = tkc_var_get_bool(tk, app->var_face_right);
    const FrameBox *cur_set = app_get_frame_box(app, fr->box);
    const FrameBox *saved_set =
        sf->box >= 0 && (size_t)sf->box < base.frame_boxes->n ? &base.frame_boxes->v[sf->box] : NULL;
    for (size_t i = 0; i < 8; i++) {
        const char *slot = APP_BOX_SLOT_ORDER[i];
        if (!tkc_var_get_bool(tk, app->var_show_layer[i])) continue;
        bool push = i == 7;
        int64_t idx;
        if (push) idx = (int64_t)CONST_PUSH_BOX_BASE + app->selected_push_stance;
        else if (saved_set) idx = slot_raw(saved_set, i) & CONST_BOX_MASK;
        else continue;
        if (idx <= 0 || (size_t)idx >= base.hit_boxes->n) continue;
        const HitBox *was = &base.hit_boxes->v[idx];
        if (!was->w && !was->h) continue;
        HitBox *now = NULL;
        app_resolve_box_for_slot(app, cur_set, slot, &now);
        if (now && now->x == was->x && now->y == was->y && now->w == was->w && now->h == was->h) continue;
        int64_t nx = face_right ? -was->x : was->x, ny = push ? -was->y : was->y;
        char *a = fmt("%.3f", ox + (double)(nx - was->w) * sx), *b = fmt("%.3f", oy + (double)(ny - was->h) * sy);
        char *c = fmt("%.3f", ox + (double)(nx + was->w) * sx), *d = fmt("%.3f", oy + (double)(ny + was->h) * sy);
        /* disabled: no pointer event reaches it; the picking reads box_screen_rects, which has no ghost */
        TKC(tk, app->canvas, "create", "rectangle", a, b, c, d, "-outline", APP_BOX_COLORS[i].color, "-width", "1",
            "-dash", "2 4", "-tags", "ghost", "-state", "disabled");
        free(a);
        free(b);
        free(c);
        free(d);
        app->changes_ghosts++;
    }
    return true;
}

/* ---- the Changes tab ---- */

static bool tab_alive(App *app)
{
    return app->changes_view && TKC_TRY(app->tk, "winfo", "exists", app->changes_view) &&
           !strcmp(tkc_result(app->tk), "1");
}

/* "Changes (7)", or plain "Changes" with nothing unsaved */
static void set_tab_title(App *app, size_t n)
{
    char title[32];
    if (n) snprintf(title, sizeof title, "Changes (%zu)", n);
    else snprintf(title, sizeof title, "Changes");
    TKC_TRY(app->tk, app->output_notebook, "tab", app->changes_tab, "-text", title);
}

/* ---- the marks on the move tree: tag "changed" (the theme's info colour, bold), on the rows of the states and
 * attack rows the list touches and on the rows of their moves; the text and ids of the rows stay as they are ---- */

static bool item_marked(const App *app, const SgItem *it)
{
    if (!strcmp(it->kind, "anim")) return pair_in(&app->changes_states, it->ref[0], it->ref[1]);
    if (!strcmp(it->kind, "hit")) return int_in(&app->changes_rows, it->ref[0]);
    if (!strcmp(it->kind, "branch"))
        for (size_t i = 0; i < it->n_members; i++)
            if (item_marked(app, it->members[i])) return true;
    return false;
}

static bool mark_row(void *ctx, const SgEntry *entry, const SgItem *item)
{
    App *app = ctx;
    app_changes(app); /* the marks are computed with the list */
    if (!app->changes_states.n && !app->changes_rows.n) return false;
    if (item) return item_marked(app, item);
    for (size_t i = 0; entry && i < entry->items.n; i++)
        if (item_marked(app, entry->items.v[i])) return true;
    return false;
}

void app_changes_apply_theme(App *app)
{
    if (!app || !app->move_tree || !app->theme) return;
    TKC_TRY(app->tk, move_tree_view_view(app->move_tree), "tag", "configure", "changed", "-foreground",
            theme_c(app->theme, "info"), "-font", "{Segoe UI} 9 bold");
}

static void refresh_tree_marks(App *app)
{
    if (!app->move_tree) return;
    if (!app->changes_marker_set) {
        app->changes_marker_set = true;
        app_changes_apply_theme(app);
        move_tree_view_set_marker(app->move_tree, "changed", mark_row, app);
    } else {
        move_tree_view_refresh_marks(app->move_tree);
    }
}

void app_changes_refresh_views(App *app)
{
    if (!app || !app->tk || app->changes_closed) return;
    tkc_after_cancel(app->tk, &app->changes_after);
    refresh_tree_marks(app);
    if (!tab_alive(app)) return;
    const AppChangeVec *v = app_changes(app);
    Tkc *tk = app->tk;
    const char *view = app->changes_view;
    if (TKC_TRY(tk, view, "children", "")) {
        char *kids = util_xstrdup(tkc_result(tk));
        if (*kids) TKC_TRY(tk, view, "delete", kids);
        free(kids);
    }
    for (size_t i = 0; i < v->n; i++) {
        char iid[24];
        snprintf(iid, sizeof iid, "c%zu", i);
        TKC_TRY(tk, view, "insert", "", "end", "-id", iid, "-text", v->v[i].line);
    }
    set_tab_title(app, v->n);
}

static void refresh_views(void *ctx)
{
    app_changes_refresh_views(ctx);
}

/* The workspace page that edits a change of a kind with no state or row (NULL: none). */
static const char *kind_page(const App *app, const AppChange *c)
{
    switch (c->kind) {
    case APP_CH_GAUGE: return app->ws_gauge;
    case APP_CH_MOVELIST: return app->ws_movelist;
    case APP_CH_SOURCE: /* a shot's speed is edited in the Projectiles tab of a move: no workspace page */
        if (!strcmp(c->field, "speed")) return NULL;
        return util_startswith(c->place, "character ") ? app->ws_char : app->ws_assist;
    default: return NULL;
    }
}

bool app_changes_goto(App *app, size_t i)
{
    const AppChangeVec *v = app_changes(app);
    if (!app || i >= v->n) return false;
    /* what the jump needs, copied: every refresh on the way invalidates the list */
    const AppChange *c = &v->v[i];
    bool has_state = c->has_state;
    int64_t group = c->group, anim = c->anim, atck_no = c->atck_no;
    int step = c->step;
    const char *slot = c->slot, *page = kind_page(app, c);
    char *line = util_xstrdup(c->line);
    bool went = false;
    if (has_state) {
        key_show_move_workspace(app);
        const SgEntry *entry;
        const SgItem *item;
        bool is_move;
        if (app->move_tree && state_row(app, group, anim, &entry, &item, &is_move))
            went = move_tree_view_goto(app->move_tree, entry, item);
        if (!went) went = app_jump_to_state(app, group, anim, true);
        if (went) {
            size_t n = 0;
            CGFrame **frs = app_current_frames(app, &n);
            free(frs);
            int64_t idx = app_current_state_first_frame(app) + (step > 0 ? step - 1 : 0);
            if (n) app->current_frame_idx = idx < (int64_t)n ? idx : (int64_t)n - 1;
            app->current_tick_in_frame = 0;
            if (slot) app->selected_box_slot = slot;
            app_sync_frame_to_ui(app);
            app_refresh_timeline(app);
            app_redraw_canvas(app);
        }
    } else if (atck_no >= 0) {
        went = app_attack_row_goto_move(app, atck_no);
    } else if (page) {
        TKC(app->tk, app->workspaces, "select", page);
        went = true;
    }
    StrBuf sb;
    sb_init(&sb);
    if (went) sb_printf(&sb, "Change: %s", line);
    else if (!has_state && atck_no < 0) sb_printf(&sb, "This change has no place to go to: %s", line);
    if (sb.len) app_set_status(app, sb.s);
    sb_free(&sb);
    free(line);
    return went;
}

static bool on_activate(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    if (!tab_alive(app)) return false;
    if (!TKC_TRY(app->tk, app->changes_view, "focus")) return false;
    const char *iid = tkc_result(app->tk);
    if (iid[0] != 'c') return true;
    app_changes_goto(app, strtoul(iid + 1, NULL, 10));
    return true;
}

void app_build_changes_tab(App *app)
{
    Tkc *tk = app->tk;
    if (!app->output_notebook) return;
    const char *tab = tkc_widget(tk, "ttk::frame", app->output_notebook, "changes", (const char *)NULL);
    TKC(tk, app->output_notebook, "add", tab, "-text", "Changes");
    app->changes_tab = tab;
    const char *view = tkc_path(tk, tab, "view");
    const char *bar = tkc_path(tk, tab, "scrollbar");
    char *ycmd = fmt("%s set", bar);
    TKC(tk, "ttk::treeview", view, "-show", "tree", "-selectmode", "browse", "-height", "8", "-yscrollcommand", ycmd);
    free(ycmd);
    char *scmd = fmt("%s yview", view);
    TKC(tk, "ttk::scrollbar", bar, "-orient", "vertical", "-command", scmd);
    free(scmd);
    TKC(tk, "pack", bar, "-side", "right", "-fill", "y");
    TKC(tk, "pack", view, "-side", "left", "-fill", "both", "-expand", "1");
    TKC(tk, view, "column", "#0", "-stretch", "1");
    app->changes_view = view;
    tkc_bind(tk, view, "<Double-1>", false, on_activate, app);
    tkc_bind(tk, view, "<Return>", false, on_activate, app);
    tkc_bind(tk, view, "<KP_Enter>", false, on_activate, app);
    tooltip_attach(app->tips, view, tooltip_field("changes_list"));
    app_changes_refresh_views(app);
}

void app_changes_invalidate(App *app)
{
    if (!app) return;
    app->changes_valid = false;
    if (!app->tk || app->closing || app->changes_closed) return;
    tkc_after_cancel(app->tk, &app->changes_after);
    tkc_after(app->tk, &app->changes_after, CHANGES_DEBOUNCE_MS, refresh_views, app);
}

/* ---- the prompts, the Save lines and the saved changes kept for the commit ---- */

char *app_changes_summary(App *app, size_t max)
{
    const AppChangeVec *v = app_changes(app);
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < v->n && i < max; i++) sb_printf(&sb, "%s%s", i ? "\n" : "", v->v[i].line);
    if (v->n > max) sb_printf(&sb, "\nand %zu more", v->n - max);
    return sb_take(&sb);
}

/* a field of a record: no tab or line break */
static void put_field(StrBuf *sb, const char *s, bool last)
{
    for (const char *p = s ? s : "-"; *p; p++) sb_putc(sb, *p == '\t' || *p == '\n' || *p == '\r' ? ' ' : *p);
    sb_putc(sb, last ? '\n' : '\t');
}

/* One record per line: place, field, old, new (a "-" for none) and the line, separated by tabs. */
StrList app_changes_records(App *app)
{
    const AppChangeVec *v = app_changes(app);
    StrList out = {0};
    for (size_t i = 0; i < v->n; i++) {
        StrBuf sb;
        sb_init(&sb);
        put_field(&sb, v->v[i].place, false);
        put_field(&sb, v->v[i].field, false);
        put_field(&sb, v->v[i].old_text, false);
        put_field(&sb, v->v[i].new_text, false);
        put_field(&sb, v->v[i].line, true);
        sb.s[sb.len - 1] = 0; /* the list holds the record without its line break */
        strlist_push(&out, sb.s);
        sb_free(&sb);
    }
    return out;
}

void app_changes_set_dir(App *app, const char *dir)
{
    if (!app) return;
    free(app->changes_dir);
    app->changes_dir = dir ? util_xstrdup(dir) : NULL;
}

static char *saved_path(const App *app)
{
    if (!app->changes_dir) return NULL;
    char name[32];
    snprintf(name, sizeof name, "char_%02x.txt", (unsigned)app->char_id & 0xff);
    return util_path_join(app->changes_dir, name);
}

typedef struct {
    char *f[5]; /* place, field, old, new, line */
} Record;
typedef VEC(Record) Records;

static bool parse_record(const char *text, Record *r)
{
    const char *p = text;
    for (int i = 0; i < 5; i++) {
        const char *e = i < 4 ? strchr(p, '\t') : p + strlen(p);
        if (!e) {
            for (int j = 0; j < i; j++) free(r->f[j]);
            return false;
        }
        r->f[i] = util_xmalloc((size_t)(e - p) + 1);
        memcpy(r->f[i], p, (size_t)(e - p));
        r->f[i][e - p] = 0;
        p = e + (i < 4);
    }
    return true;
}

bool app_changes_record_fields(const char *record, char *f[5])
{
    Record r;
    if (!record || !parse_record(record, &r)) return false;
    for (int i = 0; i < 5; i++) f[i] = r.f[i];
    return true;
}

const SgEntry *app_changes_move_of(const App *app, const AppChange *c)
{
    if (!app || !c) return NULL;
    if (c->has_state) {
        const SgEntry *entry;
        const SgItem *item;
        bool is_move;
        if (state_row(app, c->group, c->anim, &entry, &item, &is_move) && is_move) return entry;
    }
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; c->atck_no >= 0 && t && f < t->folders.n; f++)
        for (size_t e = 0; e < t->folders.v[f]->entries.n; e++) {
            const SgEntry *entry = t->folders.v[f]->entries.v[e];
            if (!entry->kind || strcmp(entry->kind, "move") || !entry->name || !*entry->name) continue;
            for (size_t i = 0; i < entry->items.n; i++)
                if (!strcmp(entry->items.v[i]->kind, "hit") && entry->items.v[i]->ref[0] == c->atck_no) return entry;
        }
    return NULL;
}

static void records_free(Records *rs)
{
    for (size_t i = 0; i < rs->n; i++)
        for (int j = 0; j < 5; j++) free(rs->v[i].f[j]);
    VEC_FREE(rs);
}

/* The records of the file (none when it is missing). */
static Records read_saved(const App *app)
{
    Records rs = {0};
    char *path = saved_path(app);
    char *text = path && util_file_exists(path) ? util_read_text(path) : NULL;
    free(path);
    for (char *line = text, *next; line && *line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        else next = line + strlen(line);
        size_t len = strlen(line);
        if (len && line[len - 1] == '\r') line[len - 1] = 0;
        Record r;
        if (*line && parse_record(line, &r)) VEC_PUSH(&rs, r);
    }
    free(text);
    return rs;
}

static bool write_saved(const App *app, const Records *rs)
{
    char *path = saved_path(app);
    if (!path) return false;
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < rs->n; i++)
        for (int j = 0; j < 5; j++) put_field(&sb, rs->v[i].f[j], j == 4);
    bool ok = util_mkdirs(app->changes_dir) && util_write_bytes(path, sb.s ? sb.s : "", sb.len);
    sb_free(&sb);
    free(path);
    return ok;
}

bool app_changes_note_saved(App *app, const StrList *records)
{
    if (!app || !app->changes_dir || !records || !records->n) return true;
    Records rs = read_saved(app);
    for (size_t i = 0; i < records->n; i++) {
        Record r;
        if (!parse_record(records->v[i], &r)) continue;
        /* the same field saved before the commit: one record, its first old value and its last new one */
        size_t at = rs.n;
        bool values = strcmp(r.f[2], "-") && strcmp(r.f[3], "-");
        for (size_t k = 0; values && k < rs.n && at == rs.n; k++)
            if (!strcmp(rs.v[k].f[0], r.f[0]) && !strcmp(rs.v[k].f[1], r.f[1]) && strcmp(rs.v[k].f[2], "-") &&
                strcmp(rs.v[k].f[3], "-")) at = k;
        if (at == rs.n) {
            VEC_PUSH(&rs, r);
            continue;
        }
        Record *old = &rs.v[at];
        free(old->f[3]);
        old->f[3] = r.f[3];
        r.f[3] = NULL;
        free(old->f[4]);
        old->f[4] = *old->f[1] ? fmt("%s: %s %s to %s", old->f[0], old->f[1], old->f[2], old->f[3])
                               : fmt("%s: %s to %s", old->f[0], old->f[2], old->f[3]);
        for (int j = 0; j < 5; j++) free(r.f[j]);
        if (!strcmp(old->f[2], old->f[3])) { /* back to what the commit had: nothing to say */
            for (int j = 0; j < 5; j++) free(old->f[j]);
            memmove(old, old + 1, (rs.n - at - 1) * sizeof *old);
            rs.n--;
        }
    }
    bool ok = write_saved(app, &rs);
    records_free(&rs);
    return ok;
}

bool app_changes_commit_text(const App *app, const char *head, char **subject, char **body)
{
    *subject = *body = NULL;
    Records rs = read_saved(app);
    if (!rs.n) {
        records_free(&rs);
        return false;
    }
    enum { SUBJECT_MAX = 72 };
    StrBuf s, b;
    sb_init(&s);
    sb_init(&b);
    sb_puts(&s, head);
    size_t used = 0;
    for (size_t i = 0; i < rs.n; i++) {
        sb_printf(&b, "%s%s", i ? "\n" : "", rs.v[i].f[4]);
        if (used < i) continue; /* a line did not fit: the rest go to "and N more" */
        char more[32];
        snprintf(more, sizeof more, "; and %zu more", rs.n - i - 1);
        size_t want = s.len + (i ? 2 : 0) + strlen(rs.v[i].f[4]) + (i + 1 < rs.n ? strlen(more) : 0);
        if (want <= SUBJECT_MAX || !i) {
            if (want > SUBJECT_MAX) { /* even the first line is too long: cut it */
                size_t room = SUBJECT_MAX > s.len + 3 ? SUBJECT_MAX - s.len - 3 : 0;
                sb_putn(&s, rs.v[i].f[4], room < strlen(rs.v[i].f[4]) ? room : strlen(rs.v[i].f[4]));
                sb_puts(&s, "...");
            } else {
                sb_printf(&s, "%s%s", i ? "; " : "", rs.v[i].f[4]);
            }
            used = i + 1;
        }
    }
    if (used < rs.n) sb_printf(&s, "; and %zu more", rs.n - used);
    records_free(&rs);
    *subject = sb_take(&s);
    *body = sb_take(&b);
    return true;
}

bool app_changes_clear_saved(App *app)
{
    char *path = app ? saved_path(app) : NULL;
    bool ok = !path || !util_file_exists(path) || util_write_bytes(path, "", 0);
    free(path);
    return ok;
}

void app_changes_free(App *app)
{
    if (!app) return;
    if (app->tk) tkc_after_cancel(app->tk, &app->changes_after);
    changes_clear(&app->changes);
    VEC_FREE(&app->changes);
    VEC_FREE(&app->changes_states);
    VEC_FREE(&app->changes_rows);
    app->changes_valid = false;
    app->changes_closed = true; /* the views are going: no refresh is scheduled from here on */
    app->changes_tab = app->changes_view = NULL;
    free(app->changes_dir);
    app->changes_dir = NULL;
}
