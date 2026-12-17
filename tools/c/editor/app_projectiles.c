/* app_projectiles: the inspector's Projectiles tab, part 4 of docs/superpowers/specs/2026-12-03-move-projectiles-view-design.md.
 *
 * A fourth tab of the inspector notebook, present only while the selected move spawns a shot (a work made through an
 * shlXX_YY_set or plsXX_YY_set routine). A move's shots are found two ways, without running anything:
 *   - the set calls in the bodies of the routines the move catalog walked for the move (McMove.funcs_seen; the bodies
 *     come from src/s_plXX.c, parsed once per character with csrc_parse_functions);
 *   - the fx rows of the move's tree entry (an "anim" item played by an effect object), each tied to the shot file its
 *     functions belong to (SgItem.funcs, else the catalog state's funcs, else ActionEntry.routine_hints).
 * One read-only block per shot: its name, when it appears, its animation, its attack boxes, its properties, and the
 * buttons "Go to shot" and "Show with the move". Every value comes from data the editor or the libraries already hold;
 * what is not known says so. The spawn ticks come from the move's preview: the open "Preview whole move" window's when
 * it shows the move (app_open_move_preview refreshes the tab when it opens one), else the tab's own, built once while
 * the tab is the selected one and kept until the move, the character or the loaded data changes. A shot without fx
 * row takes its states from that preview's tracks of its file, else from the pl_char_set calls of its file with two
 * number literals; its attack row also from the "ew->atck_no = X ;" lines of its file. Its speed is its first work's
 * movement per tick in that preview (in dots, x + forward, y + down, as the canvas places it), with the lines of its file
 * that write ew->spd.x and ew->spd.y, each called a number, a table or computed (shot_props_speed_sets). A line that sets
 * the speed to one plain literal, in one of the character's own shot files, gets a spinbox (its number read from the
 * staged mirror) that stages a "shot" source operation through app_stage_op: one undo step, a Changes line, written by
 * Save, built by Test in Game; the other lines, and a file with no literal, say in one sentence why they have no field.
 * The tab's signature holds the staged source, so an edit, an undo or a redo shows the staged number. */
#include "app.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <windows.h>

#include "constants.h"
#include "csrc.h"
#include "routine_run.h"
#include "shot_props.h"

enum { PROJ_FRAME_TYPE_SPAWN = 0x80, /* the spawn flag of a frame's ftype (app_dock_priv.h, app.py:181) */
       PROJ_MAX_TRACKS = 6 };        /* preview spawn ticks listed per shot */

/* A row a shot showed in the preview, as a step of a state (app_shots.c) */
typedef AppShotSeen ProjSeen;
typedef AppShotSeenVec ProjSeenVec;

/* A pl_char_set call of the shot's file: (group, anim) when both are number literals, else anim_lit is false. */
typedef struct {
    int64_t group, anim;
    bool anim_lit;
    int line;
} ProjSrcSet;

typedef struct ProjSpdField ProjSpdField; /* a speed field (section 6) */
static void spd_field_free(ProjSpdField *f);

/* One block: a shot, the places of the move's code that set it, and the fx states of the entry it plays. */
typedef struct {
    App *app;
    char *stem;      /* "shl00_01"; NULL when no shl or pls file is tied to the fx state */
    StrList calls;   /* "shinkuu_init (s_pl00.c:1563)" */
    SgRefVec states; /* the fx states, in the entry's order */
    char *entry_key; /* the tree entry's key, for Go to shot */
    /* filled while the block is built */
    bool tracked;          /* the preview made works of this file */
    ProjSeenVec seen;      /* the rows its works showed, in the order the preview first showed them */
    IntVec unmapped;       /* rows no state's frames match */
    size_t ticks_no_row;   /* ticks of its works with no animation set */
    size_t kept_fighter_row; /* works that kept the fighter's row they were copied from all their life */
    VEC(ProjSrcSet) src;   /* the pl_char_set calls of its file (source 2) */
    SgRefVec extra;        /* the states found by the preview or the source that are not fx states, in order */
    char *goto_entry;      /* Go to shot for a shot without fx row: a tree row of one of extra's states */
    int64_t goto_ref[2];
    VEC(ProjSpdField *) fields; /* the speed fields of its block (freed with it) */
} ProjShot;
typedef VEC(ProjShot *) ProjShots;

typedef struct AppProjectiles {
    ProjShots shots;
    char *key;                 /* the signature of the blocks shown; NULL: none built */
    ScrollableFrame *scroller; /* the tab's frame while it lives */
    const char *body;          /* the frame the blocks go in */
    bool bound;                /* <<NotebookTabChanged>> is bound on the notebook */
    /* the functions of src/s_plXX.c for (src_char, src_tree): the tree is rebuilt on every load */
    StrMap funcs;
    bool have_funcs;
    int src_char;
    const void *src_tree;
    /* while the blocks are built: the preview they read (the open window's or the tab's own) and its row table, both
     * NULL for none */
    const MovePreview *cur_model;
    const FdPlDatCharData *cur_data;
    const char *cur_why; /* the refusal of the preview it could not build, NULL when none (into app_shots.c) */
    /* app_projectiles_move_has_shots: its answer for the signature has_sig */
    char *has_sig;
    bool has;
} AppProjectiles;

static void shot_free(ProjShot *s)
{
    if (!s) return;
    free(s->stem);
    strlist_free(&s->calls);
    VEC_FREE(&s->states);
    free(s->entry_key);
    VEC_FREE(&s->seen);
    VEC_FREE(&s->unmapped);
    VEC_FREE(&s->src);
    VEC_FREE(&s->extra);
    free(s->goto_entry);
    for (size_t i = 0; i < s->fields.n; i++) spd_field_free(s->fields.v[i]);
    VEC_FREE(&s->fields);
    free(s);
}

static void shots_clear(ProjShots *v)
{
    for (size_t i = 0; i < v->n; i++) shot_free(v->v[i]);
    v->n = 0;
}

static AppProjectiles *state(App *app)
{
    if (!app->proj) app->proj = util_xcalloc(1, sizeof *app->proj);
    return app->proj;
}

static void tip(App *app, const char *widget, const char *key)
{
    const char *text = tooltip_field(key);
    if (text) tooltip_attach(app->tips, widget, text);
}

static const ActionEntry *find_action(const App *app, int64_t group, int64_t anim)
{
    if (!app->char_data) return NULL;
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (a->group == group && a->anim_idx == anim) return a;
    }
    return NULL;
}

/* s starts with the stem of a shot's file, "shl00_01" or "pls0a_03" (lower-case hex, as the files are named). */
static bool is_shot_stem(const char *s)
{
    static const char hex[] = "0123456789abcdef";
    if (strncmp(s, "shl", 3) && strncmp(s, "pls", 3)) return false;
    return s[3] && strchr(hex, s[3]) && s[4] && strchr(hex, s[4]) && s[5] == '_' && s[6] && strchr(hex, s[6]) &&
           s[7] && strchr(hex, s[7]);
}

/* The stem of a function of a shot's file ("pls00_01_init" gives "pls00_01"), copied into out[9]; false for another. */
static bool stem_of_func(const char *func, char out[9])
{
    return state_groups_shot_stem(func, out);
}

/* ---- finding the shots ---- */

static bool strlist_contains(const StrList *l, const char *s)
{
    for (size_t i = 0; i < l->n; i++)
        if (!strcmp(l->v[i], s)) return true;
    return false;
}

static const StrMap *source_funcs(App *app)
{
    AppProjectiles *p = state(app);
    if (p->have_funcs && p->src_char == app->char_id && p->src_tree == (const void *)app->sg_tree) return &p->funcs;
    if (p->have_funcs) csrc_funcs_free(&p->funcs);
    smap_init(&p->funcs);
    p->have_funcs = true;
    p->src_char = app->char_id;
    p->src_tree = app->sg_tree;
    char rel[64];
    snprintf(rel, sizeof rel, "src/s_pl%02x.c", (unsigned)app->char_id);
    char *path = util_path_join(app->repo_root, rel);
    char *raw = util_file_exists(path) ? util_read_text(path) : NULL;
    free(path);
    if (raw) {
        char *text = csrc_strip_comments(raw);
        free(raw);
        csrc_funcs_free(&p->funcs);
        p->funcs = csrc_parse_functions(text);
        free(text);
    }
    return &p->funcs;
}

static ProjShot *shot_get(App *app, ProjShots *out, const char *stem, const SgEntry *e)
{
    for (size_t k = 0; k < out->n; k++)
        if (stem && out->v[k]->stem && !strcmp(out->v[k]->stem, stem)) return out->v[k];
    ProjShot *s = util_xcalloc(1, sizeof *s);
    s->app = app;
    s->stem = stem ? util_xstrdup(stem) : NULL;
    s->entry_key = util_xstrdup(e && e->key ? e->key : "");
    VEC_PUSH(out, s);
    return s;
}

static void shot_add_state(ProjShot *s, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < s->states.n; i++)
        if (s->states.v[i].group == group && s->states.v[i].anim == anim) return;
    SgRef r = {group, anim};
    VEC_PUSH(&s->states, r);
}

/* The set calls in one line: "shl00_01_set (" not preceded by a name character. */
static void scan_calls(App *app, ProjShots *out, const SgEntry *e, const char *func, const CLine *ln)
{
    const char *t = ln->text;
    for (const char *q = t; *q; q++) {
        if (q > t && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) continue;
        if (!is_shot_stem(q) || strncmp(q + 8, "_set", 4)) continue;
        const char *r = q + 12;
        while (*r == ' ' || *r == '\t') r++;
        if (*r != '(') continue;
        char stem[9];
        memcpy(stem, q, 8);
        stem[8] = '\0';
        ProjShot *s = shot_get(app, out, stem, e);
        char call[192];
        snprintf(call, sizeof call, "%s (s_pl%02x.c:%lld)", func, (unsigned)app->char_id, (long long)ln->line);
        if (!strlist_contains(&s->calls, call)) strlist_push(&s->calls, call);
        q += 11;
    }
}

/* The stems an fx item's state is tied to: the item's functions, the catalog state's, else the action's hints. */
static void item_stems(App *app, const McMove *mv, const SgItem *it, StrList *stems)
{
    char stem[9];
    for (size_t k = 0; k < it->funcs.n; k++)
        if (stem_of_func(it->funcs.v[k], stem) && !strlist_contains(stems, stem)) strlist_push(stems, stem);
    for (size_t i = 0; !stems->n && mv && i < mv->states.n; i++) {
        const McState *st = mv->states.v[i];
        if (st->group != it->ref[0] || st->anim != it->ref[1]) continue;
        for (size_t k = 0; k < st->funcs.n; k++)
            if (stem_of_func(st->funcs.v[k], stem) && !strlist_contains(stems, stem)) strlist_push(stems, stem);
    }
    const ActionEntry *act = stems->n ? NULL : find_action(app, it->ref[0], it->ref[1]);
    for (size_t h = 0; act && h < act->routine_hints.n; h++)
        if (stem_of_func(act->routine_hints.v[h], stem) && !strlist_contains(stems, stem)) strlist_push(stems, stem);
}

/* The shots of the move mv listed under the tree entry e: first the set calls in the order the catalog walked the
 * routines, then the fx rows of e. */
static ProjShots collect_for(App *app, const SgEntry *e, const McMove *mv)
{
    ProjShots out = {0};
    if (!app->char_data) return out;
    if (mv && mv->funcs_seen.n) {
        const StrMap *funcs = source_funcs(app);
        StrList done = {0};
        for (size_t i = 0; i < mv->funcs_seen.n; i++) {
            const char *name = mv->funcs_seen.v[i];
            if (strlist_contains(&done, name)) continue;
            strlist_push(&done, name);
            const CFunc *f = csrc_func_get(funcs, name);
            for (size_t l = 0; f && l < f->lines.n; l++) scan_calls(app, &out, e, name, &f->lines.v[l]);
        }
        strlist_free(&done);
    }
    for (size_t i = 0; e && i < e->items.n; i++) {
        const SgItem *it = e->items.v[i];
        if (strcmp(it->kind, "anim") || !it->effect) continue;
        StrList stems = {0};
        item_stems(app, mv, it, &stems);
        for (size_t k = 0; k < stems.n; k++) shot_add_state(shot_get(app, &out, stems.v[k], e), it->ref[0], it->ref[1]);
        if (!stems.n) shot_add_state(shot_get(app, &out, NULL, e), it->ref[0], it->ref[1]);
        strlist_free(&stems);
    }
    return out;
}

/* The shots of the selected move. */
static ProjShots collect(App *app, const SgEntry **entry)
{
    const SgEntry *e = app->char_data ? app_current_tree_entry(app) : NULL;
    *entry = e;
    return collect_for(app, e, app->current_move);
}

void app_projectiles_shot_files(App *app, const SgEntry *e, const McMove *mv, StrList *stems, StrList *calls)
{
    ProjShots shots = collect_for(app, e, mv);
    for (size_t i = 0; i < shots.n; i++) {
        if (!shots.v[i]->stem) continue;
        strlist_push(stems, shots.v[i]->stem);
        strlist_push(calls, shots.v[i]->calls.n ? shots.v[i]->calls.v[0] : "");
    }
    shots_clear(&shots);
    VEC_FREE(&shots);
}

/* The signature of a list of shots: what the blocks show depends on it. */
static char *signature(const App *app, const SgEntry *e, const ProjShots *shots)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "%d|%p|%p|%s|%p", app->char_id, (const void *)app->sg_tree, (const void *)e, e ? e->key : "",
              (const void *)app->current_editor_move);
    /* the staged source: a speed field shows the staged number */
    sb_printf(&sb, "|%s|%zu", app->src_stage && app->src_stage->mirror ? app->src_stage->mirror : "",
              app->src_stage ? app->src_stage->ops.n : (size_t)0);
    for (size_t i = 0; i < shots->n; i++) {
        const ProjShot *s = shots->v[i];
        sb_printf(&sb, "|%s", s->stem ? s->stem : "-");
        for (size_t k = 0; k < s->states.n; k++)
            sb_printf(&sb, ":%lld.%lld", (long long)s->states.v[k].group, (long long)s->states.v[k].anim);
    }
    return sb_take(&sb);
}

/* The fx item of the entry for the state (group, anim), or NULL. */
static const SgItem *fx_item(const SgEntry *e, int64_t group, int64_t anim)
{
    for (size_t i = 0; e && i < e->items.n; i++) {
        const SgItem *it = e->items.v[i];
        if (!strcmp(it->kind, "anim") && it->effect && it->ref[0] == group && it->ref[1] == anim) return it;
    }
    return NULL;
}

/* ---- the shot's states without fx row: from the preview's rows, else from its source ---- */

static bool ref_in(const SgRefVec *v, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i].group == group && v->v[i].anim == anim) return true;
    return false;
}

static void ref_add(SgRefVec *v, int64_t group, int64_t anim)
{
    if (ref_in(v, group, anim)) return;
    SgRef r = {group, anim};
    VEC_PUSH(v, r);
}

/* Source 1: the rows the preview's works of the shot's file showed, as states and steps. */
static void seen_from_preview(App *app, ProjShot *s, const MovePreview *m, const FdPlDatCharData *d)
{
    IntVec rows = {0};
    for (size_t i = 0; i < m->shots.n; i++) {
        const MovePreviewShot *t = &m->shots.v[i];
        if (!t->stem || strcmp(t->stem, s->stem)) continue;
        s->tracked = true;
        /* A new work holds the row of the fighter it is copied from until its own code sets an animation (a part that
         * never draws may keep it all its life): when the work's first row is the fighter's row on that tick, that
         * row is not the shot's while the work keeps it. */
        bool own_row = false;
        int32_t copied = -1;
        for (size_t k = 0; k < t->ticks.n; k++) {
            const MovePreviewShotTick *q = &t->ticks.v[k];
            if (q->row < 0 || (uint64_t)q->row >= d->rows.n) {
                s->ticks_no_row++;
                continue;
            }
            if (!own_row && copied < 0) {
                const MovePreviewSpan *f = move_preview_at(m, q->tick);
                if (f && f->row == q->row) copied = q->row;
            }
            if (!own_row && q->row == copied) continue;
            own_row = true;
            bool have = false;
            for (size_t j = 0; j < rows.n && !have; j++) have = rows.v[j] == q->row;
            if (have) continue;
            VEC_PUSH(&rows, q->row);
            ProjSeenVec own = {0};
            app_shots_row_owners(app, d, q->row, &own);
            if (!own.n) VEC_PUSH(&s->unmapped, q->row);
            for (size_t o = 0; o < own.n; o++) {
                own.v[o].box_no = q->box_no;
                own.v[o].owners = (int)own.n;
                VEC_PUSH(&s->seen, own.v[o]);
            }
            VEC_FREE(&own);
        }
        if (!own_row && copied >= 0) s->kept_fighter_row++;
    }
    VEC_FREE(&rows);
}

static bool number_literal(const char *text, int64_t *out)
{
    while (isspace((unsigned char)*text)) text++;
    if (!isdigit((unsigned char)*text)) return false;
    char *end = NULL;
    long long v = strtoll(text, &end, 0);
    while (end && (isspace((unsigned char)*end) || *end == 'u' || *end == 'U' || *end == 'l' || *end == 'L')) end++;
    if (!end || *end) return false;
    *out = v;
    return true;
}

/* The pl_char_set calls of the shot's file whose group is written as a number (state_groups_shot_sets). */
static void src_sets(ProjShot *s)
{
    SgShotSets sets = s->stem ? state_groups_shot_sets(s->stem) : (SgShotSets){0};
    for (size_t i = 0; i < sets.n; i++) {
        const SgShotSet *c = &sets.v[i];
        if (!c->group_lit) continue;
        ProjSrcSet set = {c->group, c->anim_lit ? c->anim : 0, c->anim_lit, (int)c->line};
        bool have = false;
        for (size_t k = 0; k < s->src.n && !have; k++)
            have = s->src.v[k].group == set.group && s->src.v[k].anim_lit == set.anim_lit &&
                   (set.anim_lit ? s->src.v[k].anim == set.anim : s->src.v[k].line == set.line);
        if (!have) VEC_PUSH(&s->src, set);
    }
    VEC_FREE(&sets);
}

/* The first "anim" row of the tree with this state, its entry in *entry; NULL when the tree has none. */
static const SgItem *tree_row(const App *app, int64_t group, int64_t anim, const SgEntry **entry)
{
    const SgTree *t = app->sg_tree;
    for (size_t f = 0; t && f < t->folders.n; f++) {
        const SgFolder *fo = t->folders.v[f];
        for (size_t i = 0; i < fo->entries.n; i++) {
            const SgEntry *e = fo->entries.v[i];
            for (size_t k = 0; k < e->items.n; k++) {
                const SgItem *it = e->items.v[k];
                if (strcmp(it->kind, "anim") || it->ref[0] != group || it->ref[1] != anim) continue;
                *entry = e;
                return it;
            }
        }
    }
    return NULL;
}

/* What the block shows besides the fx states: the preview's states (source 1), else the source's (source 2), and the
 * tree row Go to shot takes for a shot without fx row. */
static void shot_resolve(App *app, ProjShot *s, const MovePreview *m, const FdPlDatCharData *d)
{
    s->tracked = false;
    s->seen.n = s->unmapped.n = s->src.n = s->extra.n = 0;
    s->ticks_no_row = s->kept_fighter_row = 0;
    free(s->goto_entry);
    s->goto_entry = NULL;
    if (!s->stem) return;
    if (m && d) seen_from_preview(app, s, m, d);
    if (s->tracked) {
        for (size_t i = 0; i < s->seen.n; i++)
            if (!ref_in(&s->states, s->seen.v[i].group, s->seen.v[i].anim))
                ref_add(&s->extra, s->seen.v[i].group, s->seen.v[i].anim);
    } else {
        src_sets(s);
        for (size_t i = 0; i < s->src.n; i++)
            if (s->src.v[i].anim_lit && !ref_in(&s->states, s->src.v[i].group, s->src.v[i].anim))
                ref_add(&s->extra, s->src.v[i].group, s->src.v[i].anim);
    }
    for (size_t i = 0; !s->states.n && !s->goto_entry && i < s->extra.n; i++) {
        const SgEntry *e = NULL;
        const SgItem *it = tree_row(app, s->extra.v[i].group, s->extra.v[i].anim, &e);
        if (!it) continue;
        s->goto_entry = util_xstrdup(e->key ? e->key : "");
        s->goto_ref[0] = it->ref[0];
        s->goto_ref[1] = it->ref[1];
    }
}


/* ---- the buttons ---- */

static void go_to_shot(void *ctx)
{
    ProjShot *s = ctx;
    App *app = s->app;
    if (!app->move_tree || (!s->states.n && !s->goto_entry)) return;
    /* the tree may have been rebuilt since the block was: look the entry and the row up again */
    const SgEntry *e = NULL;
    const SgItem *it = NULL;
    if (s->states.n) {
        e = app_tree_entry_by_key(app, s->entry_key);
        it = fx_item(e, s->states.v[0].group, s->states.v[0].anim);
    } else {
        e = app_tree_entry_by_key(app, s->goto_entry);
        for (size_t i = 0; e && !it && i < e->items.n; i++) {
            const SgItem *x = e->items.v[i];
            if (!strcmp(x->kind, "anim") && x->ref[0] == s->goto_ref[0] && x->ref[1] == s->goto_ref[1]) it = x;
        }
    }
    if (!e || !it) {
        app_set_status(app, "Go to shot: the move tree no longer lists this shot.");
        return;
    }
    /* goto picks the row, which may rebuild this tab: s is not used after it */
    move_tree_view_goto(app->move_tree, e, it);
}

static void show_with_move(void *ctx)
{
    ProjShot *s = ctx;
    App *app = s->app;
    /* the preview refreshes this tab when it opens, which frees the blocks, s with them */
    char *stem = util_xstrdup(s->stem ? s->stem : "");
    app_open_move_preview_shot(app, stem);
    free(stem);
}

/* A click on a block picks its shot: while the preview of this move is open, that shot's lane and parts are highlighted
 * there. A shot with no shl or pls file has nothing the preview names, so it highlights none. */
static bool block_click(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    ProjShot *s = ctx;
    App *app = s->app;
    if (s->stem && app_move_preview_highlight(app, s->stem)) {
        char msg[96];
        snprintf(msg, sizeof msg, "Preview whole move: %s highlighted.", s->stem);
        app_set_status(app, msg);
    }
    return false;
}

/* ---- the blocks ---- */

static void line(App *app, const char *parent, const char *text, const char *key, const char *pady)
{
    Tkc *tk = app->tk;
    const char *w = TKW(tk, "ttk::label", parent, "line", "-text", text, "-justify", "left", "-wraplength", "460");
    TKC(tk, "pack", w, "-anchor", "w", "-pady", pady);
    tip(app, w, key);
}

/* The block's title: the set routine and its file when known, else the fx state's name as the tree shows it. */
static char *block_title(const ProjShot *s, const SgEntry *e)
{
    StrBuf sb;
    sb_init(&sb);
    if (s->stem) {
        char set[64];
        snprintf(set, sizeof set, "%s_set", s->stem);
        const RrShotSrc *src = routine_run_shot_src(s->stem);
        if (src && smap_get(&src->funcs, set, NULL)) sb_printf(&sb, "%s in %s.c", set, s->stem);
        else if (src) sb_printf(&sb, "%s.c (it has no %s)", s->stem, set);
        else sb_printf(&sb, "%s (no %s.c in src)", set, s->stem);
    } else {
        const SgItem *it = s->states.n ? fx_item(e, s->states.v[0].group, s->states.v[0].anim) : NULL;
        sb_printf(&sb, "fx  %s", it && it->name ? it->name : "(unnamed state)");
    }
    return sb_take(&sb);
}

static const char *end_text(RrShotEnd end)
{
    switch (end) {
    case RR_SHOT_FREED: return "freed by its own code";
    case RR_SHOT_LEFT_SCREEN: return "left the screen";
    case RR_SHOT_LOST: return "lost";
    case RR_SHOT_CUT: return "cut at the tail limit";
    case RR_SHOT_OPEN: default: return "alive when the run stopped";
    }
}

/* 2. When it appears: the spawn frames of the move, the code that sets the shot, and the preview's spawn ticks. */
static char *appears_text(App *app, const ProjShot *s, const SgEntry *e)
{
    StrBuf sb;
    sb_init(&sb);
    size_t n_spawn = 0;
    for (size_t i = 0; e && i < e->items.n; i++) {
        const SgItem *it = e->items.v[i];
        if (!state_groups_item_in_strip(e, it)) continue;
        size_t nf = 0;
        CGFrame **frs = app_anim_frames(app, it->ref[0], it->ref[1], &nf);
        for (size_t f = 0; f < nf; f++) {
            if (!(frs[f]->ftype & PROJ_FRAME_TYPE_SPAWN)) continue;
            sb_puts(&sb, n_spawn++ ? ", " : "Spawn flag (0x80) on: ");
            sb_printf(&sb, "%lld:%02lld step %zu", (long long)it->ref[0], (long long)it->ref[1], f + 1);
        }
        free(frs);
    }
    if (!n_spawn) sb_puts(&sb, "Spawn flag (0x80): not known (no step of the move's states has it)");
    sb_puts(&sb, "\nSet by: ");
    if (s->calls.n) {
        for (size_t i = 0; i < s->calls.n; i++) sb_printf(&sb, "%s%s", i ? ", " : "", s->calls.v[i]);
    } else {
        sb_puts(&sb, "not known (no routine the move catalog walked calls its set routine)");
    }
    sb_puts(&sb, "\nSpawn tick: ");
    const EdMove *em = app->current_editor_move;
    const AppProjectiles *p = app->proj;
    const MovePreview *model = p ? p->cur_model : NULL;
    if (!em || (!em->row && !em->assist)) {
        sb_puts(&sb, "not known (Preview whole move does not take this move)");
    } else if (!model && p && p->cur_why) {
        sb_printf(&sb, "not known (the move's preview does not model it: %s)", p->cur_why);
    } else if (!model) {
        sb_puts(&sb, "not known (the move's preview is built while this tab is shown)");
    } else if (!s->stem) {
        sb_puts(&sb, "not known (no shot file is tied to this state)");
    } else {
        /* one entry per spawn tick: the works made on it, the last tick one is alive, how they ended */
        size_t n = 0, groups = 0;
        for (size_t i = 0; i < model->shots.n; i++) {
            const MovePreviewShot *t = &model->shots.v[i];
            if (!t->stem || strcmp(t->stem, s->stem)) continue;
            n++;
            bool done = false;
            for (size_t j = 0; j < i && !done; j++) {
                const MovePreviewShot *u = &model->shots.v[j];
                done = u->stem && !strcmp(u->stem, s->stem) && u->first_tick == t->first_tick;
            }
            if (done) continue;
            if (groups++ >= PROJ_MAX_TRACKS) continue;
            size_t works = 0, ends[RR_SHOT_CUT + 1] = {0};
            int last = t->last_tick;
            const char *why = NULL;
            for (size_t j = i; j < model->shots.n; j++) {
                const MovePreviewShot *u = &model->shots.v[j];
                if (!u->stem || strcmp(u->stem, s->stem) || u->first_tick != t->first_tick) continue;
                works++;
                if (u->last_tick > last) last = u->last_tick;
                if ((size_t)u->end <= RR_SHOT_CUT) ends[u->end]++;
                if (u->end == RR_SHOT_LOST && u->why && !why) why = u->why;
            }
            sb_printf(&sb, "%s%d (", groups > 1 ? "; " : "", t->first_tick + 1);
            if (works > 1) sb_printf(&sb, "%zu works, the last alive to tick %d", works, last + 1);
            else sb_printf(&sb, "alive to tick %d", last + 1);
            for (int k = 0; k <= RR_SHOT_CUT; k++) {
                if (!ends[k]) continue;
                sb_puts(&sb, "; ");
                if (works > 1) sb_printf(&sb, "%zu ", ends[k]);
                sb_puts(&sb, end_text((RrShotEnd)k));
                if (k == RR_SHOT_LOST && why) sb_printf(&sb, ": %s", why);
            }
            sb_putc(&sb, ')');
        }
        if (groups > PROJ_MAX_TRACKS) sb_printf(&sb, "; %zu more spawn ticks", groups - PROJ_MAX_TRACKS);
        if (!n) sb_puts(&sb, "not known (the preview of this move made no work of this file)");
        else sb_puts(&sb, " [preview ticks, 1 = the move's first]");
    }
    return sb_take(&sb);
}

/* Why a shot has no state to show: no fx row, and neither source gave one. Malloc'ed. */
static char *no_state_reason(const App *app, const ProjShot *s)
{
    StrBuf sb;
    sb_init(&sb);
    const AppProjectiles *p = app->proj;
    if (!s->stem) {
        sb_puts(&sb, "no fx row of the move tree is tied to this shot");
    } else if (s->tracked && s->unmapped.n) {
        sb_printf(&sb, "no fx row of the move tree is tied to %s, and no state's frames match the rows its works showed "
                       "in the preview:", s->stem);
        for (size_t i = 0; i < s->unmapped.n; i++) sb_printf(&sb, " %lld", (long long)s->unmapped.v[i]);
    } else if (s->tracked) {
        sb_printf(&sb, "no fx row of the move tree is tied to %s, and its works set no animation in the preview",
                  s->stem);
    } else {
        sb_printf(&sb, "no fx row of the move tree is tied to %s; ", s->stem);
        if (p && p->cur_model) sb_puts(&sb, "the move's preview made no work of it");
        else if (p && p->cur_why) sb_printf(&sb, "the move's preview does not model it (%s)", p->cur_why);
        else sb_puts(&sb, "the move's preview is not built");
        sb_printf(&sb, "; %s.c sets no state with two numbers", s->stem);
    }
    return sb_take(&sb);
}

/* The steps the preview showed of (group, anim), "1-3, 5", into sb; *shared is set when some of them are also another
 * state's rows. False when it showed none. */
static bool seen_steps(const ProjShot *s, int64_t group, int64_t anim, StrBuf *sb, bool *shared)
{
    IntVec steps = {0};
    *shared = false;
    for (size_t i = 0; i < s->seen.n; i++) {
        const ProjSeen *sn = &s->seen.v[i];
        if (sn->group != group || sn->anim != anim) continue;
        *shared = *shared || sn->owners > 1;
        bool have = false;
        for (size_t k = 0; k < steps.n && !have; k++) have = steps.v[k] == sn->step;
        if (!have) VEC_PUSH(&steps, sn->step);
    }
    for (size_t i = 1; i < steps.n; i++) /* insertion sort: a handful of steps */
        for (size_t k = i; k > 0 && steps.v[k - 1] > steps.v[k]; k--) {
            int64_t t = steps.v[k];
            steps.v[k] = steps.v[k - 1];
            steps.v[k - 1] = t;
        }
    for (size_t i = 0; i < steps.n;) {
        size_t j = i;
        while (j + 1 < steps.n && steps.v[j + 1] == steps.v[j] + 1) j++;
        sb_printf(sb, "%s%lld", i ? ", " : "", (long long)steps.v[i]);
        if (j > i) sb_printf(sb, "-%lld", (long long)steps.v[j]);
        i = j + 1;
    }
    bool any = steps.n > 0;
    VEC_FREE(&steps);
    return any;
}

/* The name of a state as the tree shows it (its first row anywhere), else the action's label, else "". */
static const char *state_name(const App *app, int64_t group, int64_t anim)
{
    const SgEntry *e = NULL;
    const SgItem *it = tree_row(app, group, anim, &e);
    if (it && it->name) return it->name;
    const ActionEntry *act = find_action(app, group, anim);
    return act && act->display_label ? act->display_label : "";
}

/* The source line of a literal state: "pl_char_set (shl00_01.c:175)", into sb. */
static void src_line_of(const ProjShot *s, int64_t group, int64_t anim, StrBuf *sb)
{
    for (size_t i = 0; i < s->src.n; i++)
        if (s->src.v[i].anim_lit && s->src.v[i].group == group && s->src.v[i].anim == anim) {
            sb_printf(sb, "pl_char_set (%s.c:%d)", s->stem, s->src.v[i].line);
            return;
        }
}

/* 3. Animation: the shot's states with their steps and ticks: its fx states, then the states the preview showed it
 * in (or, without a preview of its works, those its file sets with two numbers). */
static char *anim_text(App *app, const ProjShot *s, const SgEntry *e)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "Animation:");
    size_t computed = 0;
    for (size_t i = 0; !s->tracked && i < s->src.n; i++) computed += !s->src.v[i].anim_lit;
    if (!s->states.n && !s->extra.n && !computed) {
        char *why = no_state_reason(app, s);
        sb_printf(&sb, " not known (%s)", why);
        free(why);
    }
    for (size_t i = 0; i < s->states.n; i++) {
        const SgRef *r = &s->states.v[i];
        const SgItem *it = fx_item(e, r->group, r->anim);
        size_t nf = 0;
        CGFrame **frs = app_anim_frames(app, r->group, r->anim, &nf);
        int64_t ticks = 0;
        for (size_t f = 0; f < nf; f++) ticks += app_frame_dur(app, frs[f]);
        free(frs);
        sb_printf(&sb, "\n  %lld:%02lld %s: ", (long long)r->group, (long long)r->anim, it && it->name ? it->name : "");
        if (nf) sb_printf(&sb, "%zu steps, %lldF", nf, (long long)ticks);
        else sb_puts(&sb, "not known (the character has no animation for this state)");
        StrBuf steps;
        bool shared = false;
        sb_init(&steps);
        if (s->tracked && seen_steps(s, r->group, r->anim, &steps, &shared)) {
            sb_printf(&sb, "; the preview showed step %s", steps.s);
            if (shared) sb_puts(&sb, " (another state has the same rows)");
        }
        sb_free(&steps);
    }
    for (size_t i = 0; i < s->extra.n; i++) {
        const SgRef *r = &s->extra.v[i];
        size_t nf = 0;
        CGFrame **frs = app_anim_frames(app, r->group, r->anim, &nf);
        int64_t ticks = 0;
        for (size_t f = 0; f < nf; f++) ticks += app_frame_dur(app, frs[f]);
        free(frs);
        sb_printf(&sb, "\n  %lld:%02lld %s: ", (long long)r->group, (long long)r->anim, state_name(app, r->group, r->anim));
        if (nf) sb_printf(&sb, "%zu steps, %lldF", nf, (long long)ticks);
        else sb_puts(&sb, "not known (the character has no animation for this state)");
        if (s->tracked) {
            bool shared = false;
            sb_puts(&sb, "; the preview showed step ");
            seen_steps(s, r->group, r->anim, &sb, &shared);
            if (shared) sb_puts(&sb, " (another state has the same rows)");
        } else {
            sb_puts(&sb, "; set by ");
            src_line_of(s, r->group, r->anim, &sb);
        }
        if (s->states.n) sb_puts(&sb, s->tracked ? " (seen in the preview)" : " (set in its code)");
    }
    for (size_t i = 0; !s->tracked && i < s->src.n; i++)
        if (!s->src.v[i].anim_lit)
            sb_printf(&sb, "\n  an animation of group %lld, the number is computed (%s.c:%d)",
                      (long long)s->src.v[i].group, s->stem, s->src.v[i].line);
    if (s->tracked && s->unmapped.n && s->extra.n) {
        sb_puts(&sb, "\n  rows of the preview no state's frames match:");
        for (size_t i = 0; i < s->unmapped.n; i++) sb_printf(&sb, " %lld", (long long)s->unmapped.v[i]);
    }
    if (s->kept_fighter_row)
        sb_printf(&sb, "\n  %zu work%s of it set no animation of its own in the preview (kept the fighter's row it was "
                       "made from)", s->kept_fighter_row, s->kept_fighter_row == 1 ? "" : "s");
    return sb_take(&sb);
}

/* The frame box the preview read on (group, anim, step), or -1 when it did not show that step. */
static int32_t seen_box(const ProjShot *s, int64_t group, int64_t anim, size_t step)
{
    for (size_t i = 0; i < s->seen.n; i++)
        if (s->seen.v[i].group == group && s->seen.v[i].anim == anim && (size_t)s->seen.v[i].step == step)
            return s->seen.v[i].box_no;
    return -1;
}

/* One attack box line of a state's step without its state: " step 1, FrameBox#88, Attack Box 1: HitBox ID 98 ...". */
typedef struct {
    SgRef ref;
    char *rest;
} ProjBoxLine;
typedef VEC(ProjBoxLine) ProjBoxLines;

/* The attack boxes of the steps of one state, as the Boxes panel shows them; only the steps the preview showed when
 * only_seen. Appended to out. */
static void state_boxes(App *app, const ProjShot *s, const SgRef *r, bool only_seen, const char *mark, ProjBoxLines *out)
{
    size_t nf = 0;
    CGFrame **frs = app_anim_frames(app, r->group, r->anim, &nf);
    for (size_t f = 0; f < nf; f++) {
        int32_t run_box = seen_box(s, r->group, r->anim, f + 1);
        if (only_seen && run_box < 0) continue;
        FrameBox *fb = app_get_frame_box(app, frs[f]->box);
        if (!app_has_attack_hitbox(fb)) continue;
        FrameBox copy = *fb; /* app_get_frame_box may hand out a scratch row the next call clears */
        for (size_t slot = 0; slot < 2; slot++) {
            HitBox *hb = NULL;
            int64_t idx = app_resolve_box_for_slot(app, &copy, APP_BOX_SLOT_ORDER[slot], &hb);
            if (idx <= 0) continue;
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, " step %zu, FrameBox#%lld, %s: HitBox ID %lld", f + 1, (long long)frs[f]->box,
                      APP_BOX_COLORS[slot].label, (long long)idx);
            if (hb)
                sb_printf(&sb, "  X %lld  Half-W %lld  Y %lld  Half-H %lld", (long long)hb->x, (long long)hb->w,
                          (long long)hb->y, (long long)hb->h);
            else
                sb_puts(&sb, "  (not known: no such row in the hit box table)");
            if (only_seen && run_box != frs[f]->box)
                sb_printf(&sb, " (the preview's run read FrameBox#%lld on this step)", (long long)run_box);
            if (mark) sb_puts(&sb, mark);
            ProjBoxLine bl = {*r, sb_take(&sb)};
            VEC_PUSH(out, bl);
        }
    }
    free(frs);
}

/* The lines into sb: one per line of a state when merge is false, else one per text with the states that have it
 * ("25:00, 25:03 step 1, ..."), in the order of their first. Frees the lines. */
static void put_box_lines(ProjBoxLines *v, bool merge, StrBuf *sb)
{
    for (size_t i = 0; i < v->n; i++) {
        if (!v->v[i].rest) continue;
        sb_printf(sb, "\n  %lld:%02lld", (long long)v->v[i].ref.group, (long long)v->v[i].ref.anim);
        for (size_t j = i + 1; merge && j < v->n; j++) {
            if (!v->v[j].rest || strcmp(v->v[j].rest, v->v[i].rest)) continue;
            sb_printf(sb, ", %lld:%02lld", (long long)v->v[j].ref.group, (long long)v->v[j].ref.anim);
            free(v->v[j].rest);
            v->v[j].rest = NULL;
        }
        sb_puts(sb, v->v[i].rest);
        free(v->v[i].rest);
        v->v[i].rest = NULL;
    }
    VEC_FREE(v);
}

/* 4. Hitboxes: every step of the shot's states with an attack box, as the Boxes panel shows the box: all steps of
 * its fx states and of the states its code sets with two numbers, the steps the preview showed of the others (the
 * states whose box is the same on one line). */
static char *boxes_text(App *app, const ProjShot *s)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "Hitboxes:");
    ProjBoxLines fx = {0}, extra = {0};
    for (size_t i = 0; i < s->states.n; i++) state_boxes(app, s, &s->states.v[i], false, NULL, &fx);
    const char *mark = !s->states.n ? NULL : s->tracked ? " (seen in the preview)" : " (set in its code)";
    for (size_t i = 0; i < s->extra.n; i++) state_boxes(app, s, &s->extra.v[i], s->tracked, mark, &extra);
    size_t n = fx.n + extra.n;
    put_box_lines(&fx, false, &sb);
    put_box_lines(&extra, true, &sb);
    if (!s->states.n && !s->extra.n) {
        char *why = no_state_reason(app, s);
        sb_printf(&sb, " not known (%s, so no frames)", why);
        free(why);
    } else if (!n) {
        sb_puts(&sb, s->tracked && !s->states.n ? " none (no step the preview showed has an attack box)"
                                                : " none (no step of its states has an attack box)");
    }
    return sb_take(&sb);
}

static void append_atck(App *app, StrBuf *sb, int64_t row)
{
    const char *name = c_data_intstr_get(&app->char_data->atck_names, row);
    sb_printf(sb, "%lld", (long long)row);
    if (name) sb_printf(sb, " %s", name);
    if (row >= 0 && (uint64_t)row < app->char_data->hit_data.n) {
        const HitData *hd = &app->char_data->hit_data.v[row];
        sb_printf(sb, " (damage %lld)", (long long)hd->damage);
    }
}

/* The "ew->atck_no = X ;" lines of the shot's file, into sb as "pl00_at_shinkuu_beam 37 (damage 6) (shl00_01.c:314)"
 * for a constant X (a number, or an attack row name), "computed (shl00_01.c:352)" else. The count of each in *n_const
 * and *n_computed. */
static void code_atck(App *app, const ProjShot *s, StrBuf *sb, size_t *n_const, size_t *n_computed)
{
    *n_const = *n_computed = 0;
    const RrShotSrc *src = s->stem ? routine_run_shot_src(s->stem) : NULL;
    size_t it = 0;
    const char *fname;
    SmapVal v;
    StrList done = {0};
    while (src && smap_next(&src->funcs, &it, &fname, &v)) {
        const CFunc *f = v.p;
        for (size_t l = 0; f && l < f->lines.n; l++) {
            const CLine *ln = &f->lines.v[l];
            for (const char *q = strstr(ln->text, "ew->atck_no"); q; q = strstr(q + 1, "ew->atck_no")) {
                if (q > ln->text && (isalnum((unsigned char)q[-1]) || q[-1] == '_')) continue;
                const char *r = q + 11;
                while (*r == ' ' || *r == '\t') r++;
                if (*r != '=' || r[1] == '=') continue;
                r++;
                const char *semi = strchr(r, ';');
                if (!semi) continue;
                char *rhs = util_xstrndup(r, (size_t)(semi - r));
                char *a = rhs, *z = rhs + strlen(rhs);
                while (*a && isspace((unsigned char)*a)) a++;
                while (z > a && isspace((unsigned char)z[-1])) *--z = '\0';
                char where[64];
                snprintf(where, sizeof where, "%s.c:%lld", s->stem, (long long)ln->line);
                if (strlist_contains(&done, where)) {
                    free(rhs);
                    continue;
                }
                strlist_push(&done, where);
                int64_t row = -1;
                bool constant = number_literal(a, &row);
                /* a name of the character's attack rows: atck_names holds "NAME" or "NAME: comment" */
                size_t la = strlen(a);
                for (size_t k = 0; !constant && la && app->char_data && k < app->char_data->atck_names.n; k++) {
                    const char *nm = app->char_data->atck_names.v[k].val;
                    if (nm && !strncmp(nm, a, la) && (!nm[la] || nm[la] == ':')) {
                        row = app->char_data->atck_names.v[k].key;
                        constant = true;
                    }
                }
                sb_puts(sb, *n_const + *n_computed ? ", " : "");
                if (constant) {
                    append_atck(app, sb, row);
                    sb_printf(sb, " (%s)", where);
                    (*n_const)++;
                } else {
                    sb_printf(sb, "computed (%s)", where);
                    (*n_computed)++;
                }
                free(rhs);
            }
        }
    }
    strlist_free(&done);
}

/* 5. Properties: the attack row and the fields the set routine writes. */
static char *props_text(App *app, const ProjShot *s)
{
    StrBuf sb;
    sb_init(&sb);
    IntVec rows = {0};
    for (size_t pass = 0; pass < 2; pass++) {
        const SgRefVec *refs = pass ? &s->extra : &s->states;
        for (size_t i = 0; i < refs->n; i++) {
            const ActionEntry *act = find_action(app, refs->v[i].group, refs->v[i].anim);
            for (size_t k = 0; act && k < act->atck_candidates.n; k++) {
                bool have = false;
                for (size_t j = 0; j < rows.n && !have; j++) have = rows.v[j] == act->atck_candidates.v[k];
                if (!have) VEC_PUSH(&rows, act->atck_candidates.v[k]);
            }
        }
    }
    StrBuf code;
    sb_init(&code);
    size_t n_const = 0, n_computed = 0;
    code_atck(app, s, &code, &n_const, &n_computed);
    if (rows.n) {
        sb_puts(&sb, "Attack row: ");
        for (size_t j = 0; j < rows.n; j++) {
            if (j) sb_puts(&sb, ", ");
            append_atck(app, &sb, rows.v[j]);
        }
    } else if (n_const) {
        sb_printf(&sb, "Attack row: set by its code: %s", code.s);
    } else {
        /* the move's own projectile hits, from the catalog: which shot uses which is not known */
        size_t n = 0;
        for (size_t i = 0; app->current_move && i < app->current_move->hits.n; i++) {
            const McHit *h = app->current_move->hits.v[i];
            if (!h->effect) continue;
            sb_puts(&sb, n++ ? ", " : "Attack row: not known for this shot; the move's projectile rows: ");
            append_atck(app, &sb, h->atck_no);
        }
        if (!n)
            sb_printf(&sb, "Attack row: not known (no attack row is tied to the shot's states or the move's projectiles%s)",
                      n_computed ? ", and its code computes the row" : s->stem ? ", and its code sets none" : "");
    }
    if ((n_const + n_computed) && (rows.n || !n_const)) sb_printf(&sb, "\n  set by its code: %s", code.s);
    sb_free(&code);
    VEC_FREE(&rows);
    sb_puts(&sb, "\nFields it writes on its fighter (master_w):");
    if (!s->stem) {
        sb_puts(&sb, " not known (no shot file is tied to this state)");
        return sb_take(&sb);
    }
    const StrMap *w = routine_run_shot_writes(s->stem, false, 0);
    size_t it = 0, n = 0;
    const char *field;
    SmapVal v;
    while (w && smap_next(w, &it, &field, &v)) {
        const StrList *at = v.p;
        sb_printf(&sb, "\n  %s: ", field);
        for (size_t k = 0; at && k < at->n; k++) sb_printf(&sb, "%s%s", k ? ", " : "", at->v[k]);
        n++;
    }
    if (!n) sb_printf(&sb, " none found in %s.c", s->stem);
    return sb_take(&sb);
}

/* ---- 6. Speed ---- */

enum { PROJ_MAX_SPEED_SEGS = 4, /* speed segments listed per axis */
       PROJ_MAX_SPEED_SRC = 4 }; /* source lines listed per axis */

/* One run of equal per-tick moves on one axis: the shot's life ticks from..to (1 = its first work's first tick). */
typedef struct {
    bool known;
    double units; /* game units per tick, + forward (x) or + down (y) */
    int32_t from, to;
} ProjSpeedSeg;
typedef VEC(ProjSpeedSeg) ProjSpeedSegs;

static void speed_value(StrBuf *sb, double units, double dot_scale)
{
    if (units > -0.005 && units < 0.005) sb_puts(sb, "0");
    else sb_printf(sb, "%+.1f [%+.1f]", units / dot_scale, units);
}

/* "x +3.6 [+6.0]" when constant, else the runs with their ticks, at most PROJ_MAX_SPEED_SEGS then "...". */
static void speed_axis(StrBuf *sb, const char *axis, const ProjSpeedSegs *v, double dot_scale)
{
    sb_printf(sb, "%s ", axis);
    if (v->n == 1) {
        if (v->v[0].known) speed_value(sb, v->v[0].units, dot_scale);
        else sb_puts(sb, "not known");
        return;
    }
    for (size_t i = 0; i < v->n && i < PROJ_MAX_SPEED_SEGS; i++) {
        const ProjSpeedSeg *g = &v->v[i];
        if (i) sb_puts(sb, ", then ");
        if (g->known) speed_value(sb, g->units, dot_scale);
        else sb_puts(sb, "not known");
        if (g->to > g->from) sb_printf(sb, " for ticks %d-%d", g->from, g->to);
        else sb_printf(sb, " on tick %d", g->from);
    }
    if (v->n > PROJ_MAX_SPEED_SEGS) sb_puts(sb, ", then ...");
}

static void speed_push(ProjSpeedSegs *v, bool known, double units, int32_t tick)
{
    ProjSpeedSeg *last = v->n ? &v->v[v->n - 1] : NULL;
    if (last && last->known == known && (!known || (units - last->units < 0.01 && last->units - units < 0.01))) {
        last->to = tick;
        return;
    }
    ProjSpeedSeg g = {known, known ? units : 0.0, tick, tick};
    VEC_PUSH(v, g);
}

/* The shot's movement per tick from its first work's track in the preview, as the canvas places it: game units to
 * dots by DOT_X / DOT_Y (include/player.h), x signed by the fighter's facing on the shot's first tick (+ forward), y
 * + down. The move between two entries of the track is the tick of the first one's. */
static void speed_measured(StrBuf *sb, const MovePreview *m, const MovePreviewShot *t)
{
    if (t->ticks.n < 2) {
        sb_puts(sb, " not known (the preview followed its first work for one tick only)");
        return;
    }
    const MovePreviewPos *ref = NULL;
    for (size_t k = 0; k < m->fighter_pos.n && m->fighter_pos.v[k].tick <= t->first_tick; k++) ref = &m->fighter_pos.v[k];
    int fdir = ref && ref->dir >= 0 ? ref->dir : 1;
    double sign = fdir == 1 ? 1.0 : -1.0;
    ProjSpeedSegs xs = {0}, ys = {0};
    size_t skipped = 0;
    for (size_t k = 1; k < t->ticks.n; k++) {
        const MovePreviewShotTick *a = &t->ticks.v[k - 1], *b = &t->ticks.v[k];
        int32_t tick = a->tick - t->first_tick + 1;
        if (b->tick - a->tick > 1) skipped += (size_t)(b->tick - a->tick - 1);
        speed_push(&xs, a->x_known && b->x_known, (double)(b->x - a->x) * sign, tick);
        speed_push(&ys, a->y_known && b->y_known, -(double)(b->y - a->y), tick);
    }
    sb_puts(sb, " ");
    speed_axis(sb, "x", &xs, CONST_DOT_X_SCALE);
    sb_puts(sb, "; ");
    speed_axis(sb, "y", &ys, CONST_DOT_Y_SCALE);
    if (!ref || ref->dir < 0) sb_puts(sb, " (the fighter's facing is not known: taken as 1)");
    if (skipped)
        sb_printf(sb, " (the track skips %zu tick%s: a move across them counts as one tick's)", skipped,
                  skipped == 1 ? "" : "s");
    VEC_FREE(&xs);
    VEC_FREE(&ys);
}

/* The root the shot file is read from: the staged mirror when it holds the file (the character's own shot files), else
 * the repository; *own false when the mirror does not hold it (the field is then read-only). */
static const char *speed_root(App *app, const char *stem, bool *own)
{
    *own = false;
    if (!app->src_stage || !app->src_stage->mirror) return app->repo_root;
    char rel[96];
    snprintf(rel, sizeof rel, "src/%s.c", stem);
    char *path = util_path_join(app->src_stage->mirror, rel);
    *own = util_file_exists(path);
    free(path);
    return *own ? app->src_stage->mirror : app->repo_root;
}

/* The places of the shot's file that write its speed, ew->spd.x and ew->spd.y (include/pl_work.h PLAYER_WORK.spd, found
 * by shot_props_speed_sets): a number, a table or computed, each with its line; in line order per axis. Then why the
 * lines that get no field cannot be edited here. */
static void speed_code(const ProjShot *s, const ShotSpdSets *sets, bool read, bool own, StrBuf *sb)
{
    sb_puts(sb, "\n  set by its code: ");
    if (!read) {
        sb_puts(sb, s->stem ? "not known (no such file in src)" : "not known (no shot file is tied to this state)");
        return;
    }
    if (!sets->n) {
        sb_printf(sb, "no assignment of ew->spd found in %s.c", s->stem);
        sb_printf(sb, "\n  No speed field: %s.c writes no ew->spd.x or ew->spd.y the editor can find.", s->stem);
        return;
    }
    static const char *const kinds[] = {"a number", "a table", "computed"};
    bool kind_seen[3] = {false, false, false}, expr_seen = false;
    size_t n_lit = 0;
    for (int a = 0; a < 2; a++) {
        sb_puts(sb, a ? "; y: " : "x: ");
        size_t n = 0;
        int64_t last = 0;
        for (;;) { /* in line order: the smallest line not yet listed */
            const ShotSpdSet *best = NULL;
            for (size_t i = 0; i < sets->n; i++)
                if (sets->v[i].axis == a && sets->v[i].line > last && (!best || sets->v[i].line < best->line))
                    best = &sets->v[i];
            if (!best) break;
            last = best->line;
            if (n == PROJ_MAX_SPEED_SRC) {
                size_t more = 0;
                for (size_t i = 0; i < sets->n; i++) more += sets->v[i].axis == a && sets->v[i].line >= best->line;
                sb_printf(sb, ", %zu more", more);
                break;
            }
            sb_printf(sb, "%s%s (%s.c:%lld", n ? ", " : "", kinds[best->kind], s->stem, (long long)best->line);
            if (best->via) sb_printf(sb, ", its value from line %lld", (long long)best->via);
            sb_putc(sb, ')');
            n++;
        }
        if (!n) sb_puts(sb, "none found");
    }
    for (size_t i = 0; i < sets->n; i++) {
        const ShotSpdSet *e = &sets->v[i];
        if (e->literal) n_lit++;
        else if (e->kind == SHOT_SPD_NUMBER) expr_seen = true;
        else kind_seen[e->kind] = true;
    }
    if (n_lit && !own) {
        sb_printf(sb, "\n  No speed field: %s.c is not one of this character's shot files, which are the files the editor "
                      "stages; edit it with the character it belongs to.", s->stem);
        return;
    }
    if (!n_lit) {
        sb_printf(sb, "\n  No speed field: no line of %s.c sets ew->spd.x or ew->spd.y to one plain number.", s->stem);
        return;
    }
    if (kind_seen[SHOT_SPD_TABLE] || kind_seen[SHOT_SPD_COMPUTED] || expr_seen) {
        sb_puts(sb, "\n  Only a line that sets the speed to one plain number gets a field:");
        if (kind_seen[SHOT_SPD_TABLE]) sb_puts(sb, " a table line takes its number from a table or a pointer;");
        if (kind_seen[SHOT_SPD_COMPUTED]) sb_puts(sb, " a computed line works it out while the shot runs;");
        if (expr_seen) sb_puts(sb, " a number written as an expression or through a local name is not one literal;");
        sb_puts(sb, " edit those in the file.");
    }
}

/* ---- the speed fields: one per line that sets the speed to one plain number ---- */

/* One field; freed with its shot (ProjShot.fields). */
typedef struct ProjSpdField {
    App *app;
    char *stem, *label;
    ShotSpdSet set; /* func and rhs owned */
    const char *var;
} ProjSpdField;

static void spd_field_free(ProjSpdField *f)
{
    if (!f) return;
    free(f->stem);
    free(f->label);
    free(f->set.func);
    free(f->set.rhs);
    free(f);
}

static void spd_value_text(StrBuf *sb, const ShotSpdSet *set, double value)
{
    double units = set->dots ? value * shot_props_dot_scale(set->axis) : value;
    double dots = units / shot_props_dot_scale(set->axis);
    sb_printf(sb, "%s: %+.1f dots [%+.1f] a tick", set->dots ? "dots" : "game units", dots, units);
}

/* The field applies: a usable number inside a float's range is staged as a "shot" op (one undo step), anything else is
 * refused with its reason on the status line and the field shows the number again. Nothing of f is used after the
 * stage, which rebuilds the tab and frees f. */
static void on_speed_commit(void *ctx)
{
    ProjSpdField *f = ctx;
    App *app = f->app;
    Tkc *tk = app->tk;
    const char *text = tkc_var_get(tk, f->var);
    char ax = f->set.axis ? 'y' : 'x';
    double v = 0.0;
    char old_text[64];
    snprintf(old_text, sizeof old_text, "%g", f->set.value);
    if (!app_parse_float(text, &v)) {
        char *shown = util_py_strip(text);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s speed %c: '%s' is not a usable number.", f->label, ax, shown);
        app_set_status(app, sb.s);
        sb_free(&sb);
        free(shown);
        tkc_var_set(tk, f->var, old_text);
        return;
    }
    SrcPatchErr err = {0};
    if (!shot_props_check_value(&f->set, v, &err)) {
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s speed %c: %s; the field keeps %s.", f->label, ax, err.msg ? err.msg : "out of range", old_text);
        app_set_status(app, sb.s);
        sb_free(&sb);
        src_patch_err_free(&err);
        tkc_var_set(tk, f->var, old_text);
        return;
    }
    if (v == f->set.value) return;
    char *key = src_stage_shot_key(f->stem, f->set.func, f->set.axis, f->set.ordinal);
    char *label = util_xstrdup(f->label);
    SrcOp op = SRC_OP("shot", key);
    op.macro = label;
    op.has_value = true;
    op.value = CHAR_PROPS_FLOAT(v);
    op.has_old = true;
    op.old = f->set.value;
    app_stage_op(app, &op); /* refreshes the source panels, and this tab with them */
    free(key);
    free(label);
    app_refresh_projectiles(app, true);
}

/* "also sets Hadouken (HP), Hadouken (EX)": the other move entries of the tree that spawn the file (a "shot" row with
 * its stem), malloc'ed; NULL when there is none. */
static char *also_sets(App *app, const char *stem, const SgEntry *self)
{
    StrList names = {0};
    for (size_t f = 0; app->sg_tree && f < app->sg_tree->folders.n; f++) {
        const SgFolder *fo = app->sg_tree->folders.v[f];
        for (size_t i = 0; i < fo->entries.n; i++) {
            const SgEntry *e = fo->entries.v[i];
            if (e == self || !e->kind || strcmp(e->kind, "move")) continue;
            bool has = false;
            for (size_t k = 0; k < e->items.n && !has; k++)
                has = !strcmp(e->items.v[k]->kind, "shot") && e->items.v[k]->key && !strcmp(e->items.v[k]->key, stem);
            if (!has) continue;
            SmapVal v;
            const EdMove *em = smap_get(&app->em_by_key, e->key, &v) ? v.p : NULL;
            const char *name = em && em->label ? em->label : e->name ? e->name : e->key;
            if (name && !strlist_contains(&names, name)) strlist_push(&names, name);
        }
    }
    if (!names.n) return NULL;
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "also sets ");
    for (size_t i = 0; i < names.n && i < 4; i++) sb_printf(&sb, "%s%s", i ? ", " : "", names.v[i]);
    if (names.n > 4) sb_printf(&sb, " and %zu more", names.n - 4);
    sb_puts(&sb, " (the line is one number for every move that spawns the file)");
    strlist_free(&names);
    return sb_take(&sb);
}

/* The fields of the shot's literal lines, each a row of the block: where the line is, a spinbox with the number in its
 * own unit, the same speed in dots and game units a tick, and the other moves the line sets. */
static void speed_fields(App *app, const char *box, ProjShot *s, const ShotSpdSets *sets, const SgEntry *e)
{
    Tkc *tk = app->tk;
    const EdMove *em = app->current_editor_move;
    const char *label = em && em->label && *em->label ? em->label : s->stem;
    char *also = NULL;
    bool also_done = false;
    for (int a = 0; a < 2; a++)
        for (size_t i = 0; i < sets->n; i++) {
            const ShotSpdSet *set = &sets->v[i];
            if (set->axis != a || !set->literal) continue;
            if (!also_done) {
                also = also_sets(app, s->stem, e);
                also_done = true;
            }
            ProjSpdField *f = util_xcalloc(1, sizeof *f);
            f->app = app;
            f->stem = util_xstrdup(s->stem);
            f->label = util_xstrdup(label);
            f->set = *set;
            f->set.func = util_xstrdup(set->func);
            f->set.rhs = util_xstrdup(set->rhs);
            VEC_PUSH(&s->fields, f);
            const char *row = tkc_widget(tk, "ttk::frame", box, "speedrow", (const char *)NULL);
            TKC(tk, "pack", row, "-anchor", "w", "-pady", "1 0");
            char where[160];
            snprintf(where, sizeof where, "  speed %c, %s.c:%lld (%s):", a ? 'y' : 'x', s->stem, (long long)set->line,
                     set->func);
            const char *lw = TKW(tk, "ttk::label", row, "where", "-text", where);
            TKC(tk, "pack", lw, "-side", "left");
            tip(app, lw, "proj_speed_field");
            f->var = tkc_var(tk, "proj_speed");
            char val[64];
            snprintf(val, sizeof val, "%g", set->value);
            tkc_var_set(tk, f->var, val);
            const char *spin = TKW(tk, "ttk::spinbox", row, "spin", "-from", "-9999", "-to", "9999", "-increment",
                                   set->is_int ? "1" : "0.5", "-width", "9", "-textvariable", f->var);
            TKC(tk, "pack", spin, "-side", "left", "-padx", "4");
            tip(app, spin, "proj_speed_field");
            char name[64];
            snprintf(name, sizeof name, "%s speed %c", label, a ? 'y' : 'x');
            app_wire(app, spin, f->var, on_speed_commit, f, false, 0, 0, name, true, true);
            StrBuf sb;
            sb_init(&sb);
            spd_value_text(&sb, set, set->value);
            const char *eq = TKW(tk, "ttk::label", row, "equiv", "-text", sb.s, "-style", "Muted.TLabel");
            sb_free(&sb);
            TKC(tk, "pack", eq, "-side", "left");
            tip(app, eq, "proj_speed_field");
        }
    if (also) { /* once, under the fields */
        const char *al = TKW(tk, "ttk::label", box, "also", "-text", also, "-justify", "left", "-wraplength", "460",
                             "-style", "Muted.TLabel");
        TKC(tk, "pack", al, "-anchor", "w", "-padx", "16 0");
        tip(app, al, "proj_speed_shared");
    }
    free(also);
}

/* 6. Speed: the shot's movement per tick in the move's preview, then the code that sets it. */
static char *speed_text(App *app, const ProjShot *s, const ShotSpdSets *sets, bool read, bool own)
{
    StrBuf sb;
    sb_init(&sb);
    sb_puts(&sb, "Speed per tick, dots [game units] (x + forward, y + down):");
    const EdMove *em = app->current_editor_move;
    const AppProjectiles *p = app->proj;
    const MovePreview *model = p ? p->cur_model : NULL;
    const MovePreviewShot *t = NULL;
    for (size_t i = 0; model && s->stem && !t && i < model->shots.n; i++)
        if (model->shots.v[i].stem && !strcmp(model->shots.v[i].stem, s->stem)) t = &model->shots.v[i];
    if (!em || (!em->row && !em->assist)) sb_puts(&sb, " not known (Preview whole move does not take this move)");
    else if (!model && p && p->cur_why) sb_printf(&sb, " not known (the move's preview does not model it: %s)", p->cur_why);
    else if (!model) sb_puts(&sb, " not known (the move's preview is built while this tab is shown)");
    else if (!s->stem) sb_puts(&sb, " not known (no shot file is tied to this state)");
    else if (!t) sb_puts(&sb, " not known (the preview of this move made no work of this file)");
    else speed_measured(&sb, model, t);
    speed_code(s, sets, read, own, &sb);
    return sb_take(&sb);
}

static void build_block(App *app, const char *parent, ProjShot *s, const SgEntry *e)
{
    Tkc *tk = app->tk;
    char *text = block_title(s, e);
    const char *box = TKW(tk, "ttk::labelframe", parent, "shot", "-text", text, "-padding", "5");
    free(text);
    TKC(tk, "pack", box, "-fill", "x", "-padx", "4", "-pady", "3");
    tip(app, box, "proj_block");

    const AppProjectiles *p = app->proj;
    shot_resolve(app, s, p ? p->cur_model : NULL, p ? p->cur_data : NULL);
    text = appears_text(app, s, e);
    line(app, box, text, "proj_appears", "0");
    free(text);
    text = anim_text(app, s, e);
    line(app, box, text, "proj_anim", "3 0");
    free(text);
    text = boxes_text(app, s);
    line(app, box, text, "proj_boxes", "3 0");
    free(text);
    text = props_text(app, s);
    line(app, box, text, "proj_props", "3 0");
    free(text);
    {
        bool own = false;
        const char *root = s->stem ? speed_root(app, s->stem, &own) : NULL;
        ShotSpdSets sets = {0};
        SrcPatchErr err = {0};
        bool read = root && shot_props_read(root, s->stem, &sets, &err);
        src_patch_err_free(&err);
        text = speed_text(app, s, &sets, read, own);
        line(app, box, text, "proj_speed", "3 0");
        free(text);
        if (read && own) speed_fields(app, box, s, &sets, e);
        shot_props_sets_free(&sets);
    }
    /* a click on the block (its frame or any of its lines) picks the shot */
    tkc_bind(tk, box, "<Button-1>", true, block_click, s);
    if (TKC_TRY(tk, "winfo", "children", box)) {
        StrList kids = tkc_result_list(tk);
        for (size_t i = 0; i < kids.n; i++)
            if (TKC_TRY(tk, "winfo", "class", kids.v[i]) && !strcmp(tkc_result(tk), "TLabel"))
                tkc_bind(tk, kids.v[i], "<Button-1>", true, block_click, s);
        strlist_free(&kids);
    }

    const char *bar = tkc_widget(tk, "ttk::frame", box, "buttons", (const char *)NULL);
    TKC(tk, "pack", bar, "-fill", "x", "-pady", "4 0");
    const char *go = tkc_path(tk, bar, "go");
    TKC(tk, "ttk::button", go, "-text", "Go to shot", "-command", tkc_command(tk, go, go_to_shot, s));
    TKC(tk, "pack", go, "-side", "left", "-padx", "0 6");
    if (s->states.n || s->goto_entry) {
        tip(app, go, s->states.n ? "proj_goto" : "proj_goto_other");
    } else { /* no row of the tree to go to */
        TKC(tk, go, "state", "disabled");
        tip(app, go, "proj_goto_off");
    }
    const char *show = tkc_path(tk, bar, "show");
    TKC(tk, "ttk::button", show, "-text", "Show with the move", "-command", tkc_command(tk, show, show_with_move, s));
    TKC(tk, "pack", show, "-side", "left");
    tip(app, show, "proj_show");
    const EdMove *em = app->current_editor_move;
    if (!em || (!em->row && !em->assist)) TKC(tk, show, "state", "disabled"); /* as the Preview whole move button */
}

/* ---- the tab ---- */

static void forget_tab(void *ctx)
{
    App *app = ctx;
    AppProjectiles *p = app->proj;
    app->proj_tab = NULL;
    if (!p) return;
    AppScrollers *all = &app->scrollers;
    for (size_t i = 0; i < all->n; i++) {
        if (all->v[i] != p->scroller) continue; /* the frame is freed: its pointer is only compared */
        memmove(&all->v[i], &all->v[i + 1], (all->n - i - 1) * sizeof all->v[0]);
        all->n--;
        break;
    }
    p->scroller = NULL;
    p->body = NULL;
    free(p->key);
    p->key = NULL;
}

static bool tab_selected(App *app)
{
    return app->proj_tab && TKC_TRY(app->tk, app->insp, "select") && !strcmp(tkc_result(app->tk), app->proj_tab);
}

static bool tab_changed(void *ctx, const TkcEvent *ev)
{
    (void)ev;
    App *app = ctx;
    if (tab_selected(app)) app_refresh_projectiles(app, true);
    return false;
}

static void remove_tab(App *app)
{
    if (!app->proj_tab) return;
    Tkc *tk = app->tk;
    bool selected = tab_selected(app);
    tkc_destroy(tk, app->proj_tab); /* forget_tab runs */
    app->proj_tab = NULL;
    if (selected) TKC_TRY(tk, app->insp, "select", "0");
}

static void add_tab(App *app)
{
    Tkc *tk = app->tk;
    AppProjectiles *p = state(app);
    ScrollableFrame *sf = scrollable_frame_new(tk, app->insp);
    const char *path = scrollable_frame_path(sf);
    TKC(tk, app->insp, "add", path, "-text", "Projectiles");
    VEC_PUSH(&app->scrollers, sf);
    if (app->theme) scrollable_frame_recolor(sf, theme_c(app->theme, "bg"));
    tkc_on_destroy(tk, path, forget_tab, app);
    p->scroller = sf;
    p->body = scrollable_frame_inner(sf);
    app->proj_tab = path;
    if (!p->bound) {
        tkc_bind(tk, app->insp, "<<NotebookTabChanged>>", true, tab_changed, app);
        p->bound = true;
    }
}

void app_refresh_projectiles(App *app, bool force)
{
    if (!app->insp) return;
    if (app->redraws_deferred) { /* app_defer_redraws: paid when it is cleared */
        app->proj_owed = true;
        app->proj_owed_force = app->proj_owed_force || force;
        return;
    }
    Tkc *tk = app->tk;
    app_shots_model_check(app); /* the preview of another move or data goes */
    const SgEntry *e = NULL;
    ProjShots shots = collect(app, &e);
    if (!shots.n) {
        VEC_FREE(&shots);
        remove_tab(app);
        if (app->proj) shots_clear(&app->proj->shots);
        return;
    }
    if (!app->proj_tab) add_tab(app);
    AppProjectiles *p = state(app);
    char *key = signature(app, e, &shots);
    if (!force && p->key && !strcmp(p->key, key) && !tab_selected(app)) {
        free(key);
        shots_clear(&shots);
        VEC_FREE(&shots);
        return;
    }
    /* the old blocks go first: their buttons hold the old shots */
    if (TKC_TRY(tk, "winfo", "children", p->body)) {
        StrList children = tkc_result_list(tk);
        for (size_t i = 0; i < children.n; i++) tkc_destroy(tk, children.v[i]);
        strlist_free(&children);
    }
    shots_clear(&p->shots);
    VEC_FREE(&p->shots);
    p->shots = shots;
    free(p->key);
    p->key = key;
    FdPlDatCharData *tmp = NULL;
    const char *why = NULL;
    p->cur_model = app_shots_model(app, tab_selected(app), &p->cur_data, &tmp, &why);
    p->cur_why = why;
    for (size_t i = 0; i < p->shots.n; i++) build_block(app, p->body, p->shots.v[i], e);
    p->cur_model = NULL;
    p->cur_data = NULL;
    p->cur_why = NULL;
    if (tmp) {
        frame_data_free(tmp);
        free(tmp);
    }
}

void app_projectiles_free(App *app)
{
    AppProjectiles *p = app->proj;
    if (!p) return;
    shots_clear(&p->shots);
    VEC_FREE(&p->shots);
    free(p->key);
    if (p->have_funcs) csrc_funcs_free(&p->funcs);
    free(p->has_sig);
    free(p);
    app->proj = NULL;
}

bool app_projectiles_move_has_shots(App *app)
{
    AppProjectiles *p = state(app);
    const SgEntry *e = app->char_data ? app_current_tree_entry(app) : NULL;
    char sig[160];
    snprintf(sig, sizeof sig, "%d|%p|%p|%p|%p", app->char_id, (const void *)app->sg_tree, (const void *)e,
             (const void *)app->current_move, (const void *)app->char_data);
    if (p->has_sig && !strcmp(p->has_sig, sig)) return p->has;
    ProjShots shots = collect(app, &e);
    p->has = shots.n > 0;
    shots_clear(&shots);
    VEC_FREE(&shots);
    free(p->has_sig);
    p->has_sig = util_xstrdup(sig);
    return p->has;
}
