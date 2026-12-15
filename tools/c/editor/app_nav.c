/* app_nav: loading a character and the navigation (tools/move_editor/app.py:2287-2715 and 2854-2921, with
 * _unsaved_areas and _refresh_statusbar of 1095-1126, _on_hit_row_spin of 1308-1322, the "No Attack Hitbox" text of
 * _update_physics_readouts at 4400-4405 and _overrides_dirty of 4768-4770): the character's data, the form and palette
 * selectors, the Action / State, Move, version and hit row choices kept in step, and the status bar.
 *
 * Where it differs from app.py, and why:
 * - a load reads everything first (load_character, the chain tables, the plain normals, the overrides, the catalog,
 *   the ternary links, PLxx_DAT.BIN, the editor moves and the source stage, so build_editor_moves and SrcStage run
 *   before the sprite cache, the Sprites workspace's grid (app_sprites_reset), the form selector and the flags are
 *   reset) and changes the App only once all of it was read; a step that fails or dies leaves the old character
 *   whole (char_id and the character box included), sets the status line to "Could not load <XX: name>: <message>"
 *   and gives false; the Python raises out of load_char with the App half switched;
 * - what points into the old character is cleared before it is freed: current_action and current_seq (NULL until the
 *   action list selects one; the Python keeps the old objects when the new character has no action), the action rows,
 *   the Move dropdown rows, _em_by_key and _cat_by_key, edited_whiffs (cleared earlier than the Python) and _box_burst
 *   (made inactive: its snapshot left with the undo stack, so the Python's burst could not match again either);
 * - a load starts on attack row 0 and the first hitbox slot, with the Live readout empty and no refresh of it pending,
 *   as an editor's first load does, and fills the hit data fields from that row; the Python's load_char keeps the old
 *   character's row, slot, readout and hit data fields (with Sync Action <-> Hit Data off, the load leaves a hit data
 *   edit active, and it would write those fields into the new character's row of the old number);
 * - the unsaved prompt is the Python's tkc_msg_yesno: a hook's TKC_MSG_CANCEL counts as No (askyesno has no Cancel);
 *   while drafts are on (app_drafts.c) it is app_drafts_ask_switch instead: keep the edits as a draft (the default),
 *   discard them, or cancel. Every load writes the shown character's draft first (app_drafts_before_load) and restores
 *   the loaded character's draft after (app_drafts_after_load); the status bar's unsaved text ends with "from a draft
 *   of 14:02" while the unsaved state came from one, and its refresh lets the draft follow the state (app_drafts_note);
 * - app_sync_hit_from_action also sets var_hd_summary to the "No Attack Hitbox" text when no_active_hit_data becomes
 *   true (the Python's _update_physics_readouts sets it, a later stage here);
 * - a NULL em, mv, act or vkey argument does nothing, and a NULL widget path (cb_form, frm_form, cb_pal, sp_hit_row)
 *   is skipped;
 * - a category, character box or hit row text that int() refuses does nothing (the Python raises ValueError in the
 *   callback); a number outside int64 dies, which a callback's recovery point reports;
 * - nm[:56] of the hit row list counts UTF-8 code points;
 * - app_has_attack_hitbox, app_pick_primary_state (which takes GenState items and gives the one it picks; no item
 *   gives (0, 0, false) where the Python raises IndexError), app_pick_primary_mc_state (the same on catalog states,
 *   a borrowed entry; no item gives NULL) and app_action_dropdown_label (malloc'ed) are shared: other
 *   sections call them in the Python (3187, 4401, 4759);
 * - a new attack row (app_add_hit_data_entry) fills the Tables workspace's attack rows table again;
 * - picking an attack row with Sync on jumps to the row's first user that has a catalog move (app_attack_row_users,
 *   app_gauge.c: tree order), in that user's version when its hit has it; the Python takes the catalog's first move. */
#include "app.h"

#include <limits.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "char_keep.h"
#include "code_timing_priv.h"
#include "constants.h"
#include "frame_data_cmd.h"
#include "gen_build_timing.h"
#include "gen_stamp.h"
#include "span.h"

static const char *s0(const char *s)
{
    return s ? s : "";
}

static void set_vkey(App *app, const char *key) /* key may be current_version_key itself */
{
    char *k = util_xstrdup(s0(key));
    free(app->current_version_key);
    app->current_version_key = k;
}

static bool var_sync(App *app)
{
    return tkc_var_get_bool(app->tk, app->var_sync_action_hit);
}

static void set_var_char(App *app, int char_id)
{
    char *label = app_char_label(char_id);
    tkc_var_set(app->tk, app->var_char, label);
    free(label);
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

static const CharSequence *find_seq(const App *app, const char *name)
{
    SmapVal v;
    if (!app->char_data || !name || !smap_get(&app->char_data->sequences, name, &v)) return NULL;
    return v.p;
}

static bool is_filtered(const App *app, const ActionEntry *act)
{
    for (size_t i = 0; i < app->filtered_actions.n; i++)
        if (app->filtered_actions.v[i] == act) return true;
    return false;
}

static bool em_has_state(const EdMove *em, int64_t group, int64_t anim)
{
    for (size_t i = 0; i < em->states.n; i++)
        if (em->states.v[i].group == group && em->states.v[i].anim == anim) return true;
    return false;
}

/* (group, anim, effect) of catalog states, for app_pick_primary_state; free the array */
static GenState *gen_states(const McStatePtrs *v)
{
    GenState *g = util_xcalloc(v->n ? v->n : 1, sizeof *g);
    for (size_t i = 0; i < v->n; i++) g[i] = (GenState){v->v[i]->group, v->v[i]->anim, v->v[i]->effect};
    return g;
}

static GenState pick_mc(App *app, const McStatePtrs *v)
{
    GenState *g = gen_states(v);
    GenState prim = app_pick_primary_state(app, g, v->n);
    free(g);
    return prim;
}

/* "No Attack Hitbox ..." of _update_physics_readouts (4400-4405) */
static void set_no_hit_summary(App *app)
{
    char *lbl = app->current_action ? app_action_dropdown_label(app, app->current_action) : util_xstrdup("this state");
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb,
              "No Attack Hitbox on %s (movement / teleport / visual clone).\n"
              "Move Hit Data is N/A. Select an attacking state or uncheck 'Sync Action <-> Hit Data' to inspect a "
              "HIT_DATA entry.",
              lbl);
    tkc_var_set(app->tk, app->var_hd_summary, sb.s);
    sb_free(&sb);
    free(lbl);
}

/* ---- load_char ---- */

static NavLoad *nav_loading; /* the load whose read runs: its recovery point */
static void nav_die(const char *msg)
{
    snprintf(nav_loading->die_msg, sizeof nav_loading->die_msg, "%s", msg);
    longjmp(nav_loading->jb, 1);
}

/* A source stage and its mirror folder (a stage that never got a mirror owns nothing to close) */
static void nav_stage_free(SrcStage *st)
{
    if (st->mirror) src_stage_close(st);
    free(st);
}

void nav_load_free(NavLoad *ld)
{
    if (ld->stage) nav_stage_free(ld->stage);
    input_log_free(ld->log);
    if (ld->arc) {
        pl_dat_close(ld->arc);
        free(ld->arc);
    }
    editor_data_moves_free(&ld->moves);
    state_groups_links_free(&ld->links);
    if (ld->cat) move_catalog_catalog_free(ld->cat);
    pyjson_free(ld->ov);
    pyjson_free(ld->ov_saved);
    free(ld->odir);
    move_catalog_actions_free(&ld->acts);
    VEC_FREE(&ld->redirect);
    c_data_free_chain_tables(&ld->chain);
    if (ld->cd) {
        if (ld->cd_loaded) c_data_free(ld->cd);
        free(ld->cd);
    }
    c_data_bounce_rules_free(&ld->bounce);
    c_data_cancel_rules_free(&ld->cancel);
    c_data_rbeat_rules_free(&ld->rbeat);
    c_data_chain_off_rules_free(&ld->chain_off);
    c_data_nml_from_rules_free(&ld->from);
    c_data_pds_free(&ld->pds);
    VEC_FREE(&ld->gauge);
    free(ld->err);
    free(ld);
}

/* The timing span of a step of the read (span.h); the count lets nav_read_guarded end what a die left open */
static void nav_span_begin(NavLoad *ld, const char *name)
{
    span_begin(name);
    ld->spans_open++;
}

static void nav_span_end(NavLoad *ld)
{
    span_end();
    ld->spans_open--;
}

/* The source stage of the character: the mirror folder of the files its staged edits can write, copied from the repository. A kept
 * character keeps its mirror (it had no staged edit): it is used again as it is when every source file is as the copy found it
 * (src_stage_reuse), else it is removed and a new one made. No Tk call. */
static void nav_open_stage(App *app, int char_id, NavLoad *ld)
{
    nav_span_begin(ld, "nav_read.stage");
    if (ld->stage && ld->stage->repo_root && !strcmp(ld->stage->repo_root, app->repo_root) && ld->stage->char_id == char_id &&
        src_stage_reuse(ld->stage)) {
        nav_span_end(ld);
        return;
    }
    if (ld->stage) nav_stage_free(ld->stage);
    SrcPatchErr perr = {0};
    ld->stage = util_xcalloc(1, sizeof *ld->stage);
    if (!src_stage_open(ld->stage, app->repo_root, char_id, &perr)) {
        ld->err = util_xstrdup(perr.msg ? perr.msg : s0(perr.type));
        src_patch_err_free(&perr);
    }
    nav_span_end(ld);
}

/* app.py:2300-2315 and 2330-2333, the reads: no Tk call (a die jumps out of here) */
static void nav_read(App *app, int char_id, NavLoad *ld)
{
    const char *root = app->repo_root;
    ld->cd = util_xcalloc(1, sizeof *ld->cd);
    nav_span_begin(ld, "nav_read.c_data");
    bool loaded = c_data_load_character(root, char_id, ld->cd, &ld->err);
    nav_span_end(ld);
    if (!loaded) {
        if (!ld->err) ld->err = util_xstrdup("load_character failed");
        return;
    }
    ld->cd_loaded = true;
    nav_span_begin(ld, "nav_read.tables");
    c_data_parse_bounce_rules(root, &ld->bounce);
    c_data_parse_cancel_rules(root, &ld->cancel);
    c_data_parse_rbeat_rules(root, &ld->rbeat);
    ld->rbeat_default = c_data_parse_rbeat_default(root, char_id, ld->rbeat_default_air);
    c_data_parse_chain_off_rules(root, &ld->chain_off);
    c_data_parse_nml_from_rules(root, &ld->from);
    c_data_parse_pds(root, &ld->pds);
    c_data_parse_atck_gauge_tbl(root, &ld->gauge);
    c_data_parse_chain_tables(root, char_id, &ld->chain);
    nav_span_end(ld);
    nav_span_begin(ld, "nav_read.normals");
    FdPlainNormalVec pn = frame_data_extract_plain_normals(root, char_id);
    for (size_t i = 0; i < pn.n; i++) { /* {(g, a): key ... if (g, a) != key}: a repeated (g, a) keeps its place */
        const FdPlainNormal *p = &pn.v[i];
        if (p->group == p->fgrp && p->anim == p->level) continue;
        size_t j = 0;
        while (j < ld->redirect.n && (ld->redirect.v[j].group != p->group || ld->redirect.v[j].anim != p->anim)) j++;
        AppPlainRedirect r = {p->group, p->anim, p->fgrp, p->level};
        if (j < ld->redirect.n) ld->redirect.v[j] = r;
        else VEC_PUSH(&ld->redirect, r);
    }
    frame_data_plain_normals_free(&pn);
    nav_span_end(ld);
    nav_span_begin(ld, "nav_read.catalog");
    for (size_t i = 0; i < ld->cd->actions.n; i++) {
        const ActionEntry *a = &ld->cd->actions.v[i];
        SmapVal v;
        const CharSequence *seq = a->seq_name && smap_get(&ld->cd->sequences, a->seq_name, &v) ? v.p : NULL;
        McAction ma = {a->group, a->anim_idx, util_xstrdup(s0(a->seq_name)), util_xstrdup(seq ? s0(seq->comment) : "")};
        VEC_PUSH(&ld->acts, ma);
    }
    ld->odir = move_catalog_override_dir(root);
    ld->ov_saved = move_catalog_load_overrides(ld->odir, char_id);
    ld->ov = pyjson_copy(ld->ov_saved);
    ld->cat = move_catalog_build_catalog(root, char_id, &ld->acts, true, ld->ov, ld->odir, &ld->err);
    if (!ld->cat) {
        nav_span_end(ld);
        if (!ld->err) ld->err = util_xstrdup("build_catalog failed");
        return;
    }
    ld->links = state_groups_ternary_links(root, char_id, ld->cat);
    nav_span_end(ld);
    nav_span_begin(ld, "nav_read.pl_dat");
    char *label = app_char_label(char_id), name[64];
    *strchr(label, ':') = '\0';
    snprintf(name, sizeof name, "ports/build-dist/disc/PL%s_DAT.BIN", label);
    free(label);
    char *dat = util_path_join(root, name);
    if (util_file_exists(dat)) {
        char msg[512];
        ld->arc = util_xcalloc(1, sizeof *ld->arc);
        if (!pl_dat_open(ld->arc, dat, msg, sizeof msg)) {
            free(ld->arc);
            ld->arc = NULL;
            ld->err = util_xstrdup(msg);
        }
    }
    free(dat);
    nav_span_end(ld);
    if (ld->err) return;
    nav_span_begin(ld, "nav_read.editor_moves");
    bool built = editor_data_build_editor_moves(root, char_id, ld->cd, ld->cat, &ld->bounce, ld->ov, &ld->moves,
                                                &ld->err);
    nav_span_end(ld);
    if (!built) {
        if (!ld->err) ld->err = util_xstrdup("build_editor_moves failed");
        return;
    }
    nav_open_stage(app, char_id, ld);
}

/* The files a load reads fresh every time and no process cache keeps: the state of such a file in the log is that of the read
 * this load makes, not of the first read since the process started (input_log.h). Without this a file saved by the editor, or
 * edited outside it, would show in every later log as it was at the first read, and the character could never be kept again.
 * Forgetting a state is safe only for a file whose content, every time the load needs it, is read again from the disk by this
 * load (so the state taken now is the state of the content in the entry). One by one:
 *  - data/char_XX.c, frame_boxXX.c, hit_XX.c, hit_dtXX.c: c_data_load_character parses them anew at every load; no cache keeps
 *    their text or tables (the C data of the shown character is the NavLoad's own).
 *  - the overrides JSON of the character: move_catalog_load_overrides reads it at every load into the NavLoad.
 *  - PLXX_DAT.BIN of the loaded character: pl_dat_open (nav_read.pl_dat) reads it at every load; frame_data's own read of it fills
 *    caches that src_stage_open clears at the end of every load, so none holds an earlier read.
 * Never in the list, whatever the character: every file a cache of the process keeps for its life holds content that may be older
 * than a state taken now: the damage reference (editor_data_ref_damage) is made once from PL00_DAT.BIN; the routine runner takes
 * the grip tables of Cammy and Magneto from PL24_DAT.BIN and PL2C_DAT.BIN (routine_run_bee.c, routine_run_grav.c) and keeps the
 * routine's result in caches nothing clears, so those two files keep the first state when their own character loads. The same goes
 * for every file of src/ and include/ (the catalog's and the page build's caches, filled by the first page build of the process).
 * A state kept as first describes what such a cache holds, and nav_read_guarded refuses to keep an entry whose log is not current
 * at the end of its own read. That is not enough for a cache that is cleared and filled again while the process runs: its text can
 * be newer than the first state, and a file put back to the first size and time would make the entry current. gen_build_timing's
 * caches (cleared by every move preview, and by app_keep_clear) therefore note the state they were filled at
 * (input_log_note_file_state), and a log that holds two states of a file never matches. What stays uncovered: a cache that is
 * never cleared and is first filled after the file changed, then the file put back; its first state is older than its text. */
static bool nav_char_dat_is_read_by_a_cache(int char_id)
{
    return char_id == 0x00 || char_id == 0x24 || char_id == 0x2c;
}

static void nav_forget_fresh_states(const char *root, int char_id)
{
    static const char *const formats[] = {"data/char_%02x.c", "data/frame_box%02x.c", "data/hit_%02x.c", "data/hit_dt%02x.c"};
    char rel[64];
    for (size_t i = 0; i < sizeof formats / sizeof formats[0]; i++) {
        snprintf(rel, sizeof rel, formats[i], (unsigned)char_id);
        char *path = util_path_join(root, rel);
        input_log_forget_state(path);
        free(path);
    }
    char *odir = move_catalog_override_dir(root), *ovr = move_catalog_override_path(odir, char_id);
    input_log_forget_state(ovr);
    free(ovr);
    free(odir);
    if (!nav_char_dat_is_read_by_a_cache(char_id)) {
        snprintf(rel, sizeof rel, "ports/build-dist/disc/PL%02X_DAT.BIN", (unsigned)char_id);
        char *dat = util_path_join(root, rel);
        input_log_forget_state(dat);
        free(dat);
    }
}

/* One step of a load with the die caught (the step's util_die comes back here): err set when it failed. With a log, the step's
 * reads are noted in it (and in any log the caller pushed); a die can leave the logs of the interrupted work pushed, so the
 * stack goes back to its depth. */
static void nav_step_guarded(App *app, int char_id, NavLoad *ld, void (*step)(App *, int, NavLoad *), InputLog *log)
{
    void (*old_hook)(const char *) = util_die_hook;
    NavLoad *old_loading = nav_loading;
    int depth = input_log_depth();
    bool was_suspended = false;
    if (log) {
        was_suspended = input_log_suspend(false);
        input_log_push(log);
    }
    nav_loading = ld;
    util_die_hook = nav_die;
    bool died = false;
    if (!setjmp(ld->jb)) step(app, char_id, ld);
    else died = true;
    util_die_hook = old_hook;
    nav_loading = old_loading;
    if (log) {
        input_log_pop_to(depth);
        input_log_suspend(was_suspended);
    }
    while (ld->spans_open > 0) nav_span_end(ld); /* a die left its step's span open */
    if (died) {
        free(ld->err);
        ld->err = util_xstrdup(ld->die_msg);
    }
}

/* nav_read under a new log: the NavLoad (its log set), err set when the read failed */
static NavLoad *nav_read_guarded(App *app, int char_id)
{
    NavLoad *ld = util_xcalloc(1, sizeof *ld);
    smap_init(&ld->chain);
    ld->log = input_log_new();
    nav_forget_fresh_states(app->repo_root, char_id);
    nav_step_guarded(app, char_id, ld, nav_read, ld->log);
    /* Every V entry of the log came from the page-build index when the process has made only one (generation 1: the first
     * root it worked on); after a change of root, a cache of the page build may replay a value of an earlier index, so the
     * generation is 0 (not known) and a take computes the values (char_keep.c). */
    ld->idx_gen = ct_repo_index_generation() == 1 ? 1 : 0;
    /* A log keeps the FIRST state of each file the process read (input_log.h), which can be older than the content this read
     * got (a file saved or restored since). A character whose log does not say what the disk says at the end of its own read is
     * never kept: its snapshot could become current again (a file put back to its first size and time) while the entry holds
     * other content. The log goes, and with it the right to be put into the store. */
    if (ld->log && !ld->err) {
        GenStamp *snap = gen_stamp_snapshot(ld->log);
        if (!snap || !gen_stamp_snapshot_current_part(snap, GEN_STAMP_FILE_STATES)) {
            input_log_free(ld->log);
            ld->log = NULL;
        }
        gen_stamp_snapshot_free(snap);
    }
    return ld;
}

/* Forgets every kept character and the right of the shown one to be kept: for the moments the editor writes the repository (Save,
 * Restore, Measure, Test, Backup, Git Commit: app_mutation_begin and app_mutation_end call it). What the shown character holds
 * may differ from what its log says once a file was written, and a file written and then put back (Restore) could make an old
 * snapshot current again. The text caches of the timing build (gen_build_timing) go too: filled before the write they hold the
 * old text, filled after it the new, and the log of a page that read them says only the state of the file. */
void app_keep_clear(App *app)
{
    gen_build_timing_clear_caches();
    if (app->keep) char_keep_clear(app->keep);
    input_log_free(app->char_log);
    app->char_log = NULL;
}

/* What nav_read does for a kept character: only the source stage is looked at again (used as it is when current, else copied anew) */
static void nav_reopen(App *app, int char_id, NavLoad *ld)
{
    nav_open_stage(app, char_id, ld);
}

/* The kept character, when the store has it and its inputs are current: NULL otherwise. The NavLoad is whole (err set when its
 * stage could not be made, as for any load). */
static NavLoad *nav_take_kept(App *app, int char_id)
{
    NavLoad kept;
    if (!app->keep || !char_keep_take(app->keep, char_id, &kept)) return NULL;
    NavLoad *ld = util_xmalloc(sizeof *ld);
    *ld = kept;
    nav_step_guarded(app, char_id, ld, nav_reopen, NULL);
    return ld;
}

/* True when the shown character has nothing the user did: no unsaved area, no staged source operation, no undo or redo history
 * (a character with an edit is not kept: its data is not what the files hold). */
static bool nav_keepable(const App *app)
{
    StrList areas = app_unsaved_areas(app);
    bool clean = areas.n == 0;
    strlist_free(&areas);
    return clean && !app->dirty_data && !app->dirty_src_c && !app->bounce_dirty && !app->cancel_dirty && !app->rbeat_dirty && !app->chain_dirty && !app->from_dirty && !app->pds_dirty &&
           !app->normal_whiff_dirty && !app->undo_stack.n && !app->redo_stack.n &&
           (!app->src_stage || (!app->src_stage->ops.n && !app->src_stage->touched.n));
}

/* The shown character's data as a NavLoad: every pointer moves out of the App, which is left to take the next character's (the
 * stage and the log included). NULL when the App shows none. */
static NavLoad *nav_detach(App *app)
{
    if (!app->char_data) return NULL;
    NavLoad *old = util_xcalloc(1, sizeof *old);
    old->cd = app->char_data;
    old->cd_loaded = true;
    old->chain = app->chain_tables;
    old->redirect = app->plain_redirect;
    old->acts = app->acts_meta;
    old->ov_saved = app->overrides_saved;
    old->ov = app->overrides;
    old->cat = app->char_catalog;
    old->links = app->state_links;
    old->arc = app->pl_archive;
    old->moves = app->editor_moves;
    old->stage = app->src_stage;
    old->bounce = app->bounce_rules;
    old->cancel = app->cancel_rules;
    old->rbeat = app->rbeat_rules;
    old->chain_off = app->chain_off_rules;
    old->from = app->from_rules;
    old->pds = app->pds_data;
    old->gauge = app->atck_gauge_tbl;
    old->log = app->char_log;
    old->idx_gen = app->char_idx_gen;
    app->char_data = NULL;
    smap_init(&app->chain_tables);
    app->plain_redirect = (AppPlainRedirects){0};
    app->acts_meta = (McActions){0};
    app->overrides_saved = app->overrides = NULL;
    app->char_catalog = NULL;
    app->state_links = (SgLinks){0};
    app->pl_archive = NULL;
    app->editor_moves = (EdMoves){0};
    app->src_stage = NULL;
    app->bounce_rules = (BounceVec){0};
    app->cancel_rules = (CancelVec){0};
    app->rbeat_rules = (RbeatVec){0};
    app->chain_off_rules = (ChainOffVec){0};
    app->from_rules = (NmlFromVec){0};
    app->pds_data = (PdsData){0};
    app->atck_gauge_tbl = (IntVec){0};
    app->char_log = NULL;
    return old;
}

static void snapshots_clear(AppSnapshots *v)
{
    for (size_t i = 0; i < v->n; i++) app_snapshot_free(v->v[i]);
    VEC_FREE(v);
}

/* _refresh_form_selector: the Form selector of a character with forms, reset to its normal form; hidden otherwise */
static void refresh_form_selector(App *app)
{
    Tkc *tk = app->tk;
    int n = 0;
    const char *const *labels = pl_dat_form_labels(app->char_id, &n);
    app->form_idx = 0;
    if (n > 0) {
        if (app->cb_form) {
            char *list = tkc_list(labels, (size_t)n);
            bool ok = TKC_TRY(tk, app->cb_form, "configure", "-values", list);
            free(list);
            if (!ok) util_die("tk: %s", tkc_error(tk));
            TKC(tk, app->cb_form, "current", "0");
        }
        if (app->frm_form) {
            TKC(tk, "winfo", "manager", app->frm_form);
            if (!*tkc_result(tk)) {
                if (app->cb_pal) TKC(tk, "pack", app->frm_form, "-side", "left", "-after", app->cb_pal);
                else TKC(tk, "pack", app->frm_form, "-side", "left");
            }
        }
    } else {
        tkc_var_set(tk, app->var_form, "");
        if (app->frm_form) TKC(tk, "pack", "forget", app->frm_form);
    }
}

/* The Live [C] vs [M] readout as an editor shows it before its first refresh: no refresh pending (a timer set by the
 * old character's pick would fill it for the new one), no row, empty texts and "-" in every cell at the default
 * colors. */
static void clear_live_readout(App *app)
{
    tkc_after_cancel(app->tk, &app->live_after_id);
    if (app->live_c) {
        gen_row_free(app->live_c);
        free(app->live_c);
        app->live_c = NULL;
    }
    app->live_m = NULL;
    memset(app->live_diff, 0, sizeof app->live_diff);
    tkc_var_set(app->tk, app->var_live_props, "");
    tkc_var_set(app->tk, app->var_live_measured, "");
    tkc_var_set(app->tk, app->var_live_recipe, "");
    const char *bg = app->live_default_bg ? app->live_default_bg : theme_c(app->theme, "field_bg");
    const char *fg = theme_c(app->theme, "field_fg");
    for (int r = 0; r < 2; r++)
        for (int c = 0; c < 5; c++)
            if (app->live_cells[r][c]) TKC(app->tk, app->live_cells[r][c], "configure", "-text", "-", "-bg", bg, "-fg", fg);
}

/* The hit data fields of a load: those of the row the Attack choice shows (current_atck_no), with their chip, guard time,
 * meter and physics texts, as after a pick of that row. They held the old character's row (on a first load, the
 * variables' defaults), which a hit data edit reads in whole. When the selected state has no attack hitbox (no_active_hit_data, the standing state of a load),
 * the summary and the cancel options then say so again, as when a state without one is picked after an attack: the
 * fields keep the row, the summary says "No Attack Hitbox". */
static void load_sync_hit_fields(App *app)
{
    bool inactive = app->no_active_hit_data;
    app->no_active_hit_data = false;
    app_sync_hit_data_to_ui(app);
    app->no_active_hit_data = inactive;
    if (inactive) {
        app_sync_cancel_to_ui(app);
        app_update_physics_readouts(app);
    }
}

bool app_load_char(App *app, int char_id, bool prompt_dirty)
{
    /* Never reload from temporary on-disk data while a test or publication is active. */
    if (app_mutation_busy(app) && strcmp(app->mutation_operation, "Restore") &&
        strcmp(app->mutation_operation, "Measure") && strcmp(app->mutation_operation, "Rebuild")) {
        set_var_char(app, app->char_id);
        app_set_status(app, "Character reload refused while a repository operation is active.");
        return false;
    }
    StrList areas = app_unsaved_areas(app);
    bool dirty = areas.n != 0;
    strlist_free(&areas);
    bool discard = false;
    if (prompt_dirty && dirty && app->char_data && app->drafts_dir) { /* keep a draft (the default), discard, cancel */
        AppDraftChoice c = app_drafts_ask_switch(app, char_id);
        if (c == APP_DRAFT_CANCEL) {
            set_var_char(app, app->char_id);
            return false;
        }
        discard = c == APP_DRAFT_DISCARD;
    } else if (prompt_dirty && dirty && app->char_data) {
        /* the question, then the first 12 lines of the Changes list (app_changes.c) */
        char *list = app_changes_summary(app, 12);
        StrBuf q;
        sb_init(&q);
        sb_printf(&q, "You have unsaved changes. Discard and switch character?%s%s", *list ? "\n\n" : "", list);
        free(list);
        bool yes = tkc_msg_yesno(app->tk, NULL, "Unsaved Changes", q.s);
        sb_free(&q);
        if (!yes) {
            set_var_char(app, app->char_id); /* revert the character box */
            return false;
        }
    }
    app_drafts_before_load(app, discard); /* the shown character's unsaved edits go into its draft first (app_drafts.c) */
    if (!app->keep) app->keep = char_keep_new(char_keep_max_from_env());
    char span_name[24]; /* span_begin keeps the pointer until the span ends: the load's */
    snprintf(span_name, sizeof span_name, "load.%02x", (unsigned)char_id);
    span_begin(span_name);
    app_close_move_preview(app);
    app_stop_play(app);
    /* A reload of the shown character (Ctrl+R, Restore) shows what the files hold now: it is never served from the store, no
     * entry of the id stays, and the instance it replaces is freed, not kept (it would be the next reload's answer). */
    bool reload = app->char_data && char_id == app->char_id;
    NavLoad *ld = NULL;
    if (reload) {
        char_keep_drop(app->keep, char_id);
    } else {
        span_begin("keep.take");
        ld = nav_take_kept(app, char_id); /* a kept character, when its inputs are all current */
        span_end();
    }
    bool from_keep = ld != NULL && !ld->err;
    if (!ld) ld = nav_read_guarded(app, char_id);
    if (ld->err) {
        set_var_char(app, app->char_id);
        char *label = app_char_label(char_id);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "Could not load %s: %s", label, ld->err);
        free(label);
        nav_load_free(ld);
        app_set_status(app, sb.s);
        sb_free(&sb);
        span_end();
        app_drafts_after_load(app, false);
        return false;
    }

    /* the character on screen goes into the store when it has no edit of the user's (decided before its history is cleared) */
    bool keep_old = !reload && app->keep && app->char_data && app->char_log && nav_keepable(app);
    int old_id = app->char_id;
    if (from_keep) app->keep_hits++;
    app->char_id = char_id;
    set_var_char(app, char_id);
    /* what points into the old character goes first */
    app->current_action = NULL;
    app->preview_throw_button = 0;
    app->current_seq = NULL;
    VEC_FREE(&app->strip_states);
    VEC_FREE(&app->filtered_actions);
    state_groups_rows_free(&app->action_rows);
    VEC_FREE(&app->move_dd);
    smap_free(&app->em_by_key);
    smap_init(&app->em_by_key);
    smap_free(&app->cat_by_key);
    smap_init(&app->cat_by_key);
    for (size_t i = 0; i < app->edited_whiffs.n; i++) free(app->edited_whiffs.v[i].file_path);
    VEC_FREE(&app->edited_whiffs);
    app->box_burst.active = false;
    app->box_burst.snap = NULL;
    app_cancel_free(app);
    app->current_move = NULL;
    app->current_editor_move = NULL;
    /* what the old character had selected: the new one starts on attack row 0 and the first hitbox slot (the action
     * list's pick below then moves the slot to one the frame has, as on a first load), its Live readout empty */
    app->current_atck_no = 0;
    app->selected_box_slot = APP_BOX_SLOT_ORDER[0];
    tkc_var_set(app->tk, app->var_hb_slot, APP_BOX_SLOT_ORDER[0]);
    clear_live_readout(app);
    /* then the old character, replaced by the new one: its data leaves the App as a NavLoad, which is kept or freed below */
    NavLoad *old = nav_detach(app);
    /* and the old character's saved baseline: the panels and the tree below draw their Changes marks before the new
     * baseline is captured (load.baseline), so until then they compare against none, as on the first load, never the new
     * character's data against the old one's files */
    app_snapshot_free(app->saved_baseline);
    app->saved_baseline = NULL;
    app_changes_invalidate(app);
    app->editor_moves = ld->moves;
    ld->moves = (EdMoves){0};
    app->char_data = ld->cd;
    ld->cd = NULL;
    app->chain_tables = ld->chain;
    smap_init(&ld->chain);
    app->plain_redirect = ld->redirect;
    ld->redirect = (AppPlainRedirects){0};
    app->acts_meta = ld->acts;
    ld->acts = (McActions){0};
    app->overrides_saved = ld->ov_saved;
    ld->ov_saved = NULL;
    app->overrides = ld->ov;
    ld->ov = NULL;
    app->state_links = ld->links;
    ld->links = (SgLinks){0};
    app->char_catalog = ld->cat;
    ld->cat = NULL;
    app->pl_archive = ld->arc;
    ld->arc = NULL;
    app->src_stage = ld->stage;
    ld->stage = NULL;
    app->bounce_rules = ld->bounce;
    ld->bounce = (BounceVec){0};
    app->cancel_rules = ld->cancel;
    ld->cancel = (CancelVec){0};
    app->rbeat_rules = ld->rbeat;
    app->rbeat_default = ld->rbeat_default;
    app->rbeat_default_air[0] = ld->rbeat_default_air[0];
    app->rbeat_default_air[1] = ld->rbeat_default_air[1];
    ld->rbeat = (RbeatVec){0};
    app->chain_off_rules = ld->chain_off;
    ld->chain_off = (ChainOffVec){0};
    app->from_rules = ld->from;
    ld->from = (NmlFromVec){0};
    app->pds_data = ld->pds;
    ld->pds = (PdsData){0};
    app->atck_gauge_tbl = ld->gauge;
    ld->gauge = (IntVec){0};
    app->char_log = ld->log;
    ld->log = NULL;
    app->char_idx_gen = ld->idx_gen;
    nav_load_free(ld);
    if (old) {
        if (keep_old) {
            /* kept with its mirror folder, which the entry owns: only what the readers cache for it goes now */
            if (old->stage && old->stage->mirror) src_stage_park(old->stage);
            else if (old->stage) {
                nav_stage_free(old->stage);
                old->stage = NULL;
            }
            if (old->arc) pl_dat_cell_cache_free(old->arc); /* grows with every sprite drawn: decoded again on demand */
            char_keep_put(app->keep, old_id, old, NULL);
        } else {
            nav_load_free(old);
        }
    }

    app_clear_sprite_cache(app);
    refresh_form_selector(app);
    app_sprites_reset(app); /* the Sprites workspace's grid and thumbnails were the old character's */
    app->dirty_data = false;
    app->dirty_src_c = false;
    app->bounce_dirty = false;
    app->cancel_dirty = false;
    app->rbeat_dirty = false;
    app->chain_dirty = false;
    app->from_dirty = false;
    app->pds_dirty = false;
    app->normal_whiff_dirty = false;
    snapshots_clear(&app->undo_stack);
    snapshots_clear(&app->redo_stack);
    set_vkey(app, "*");
    app->no_active_hit_data = false;

    tkc_var_set(app->tk, app->var_category, "All Categories");
    span_begin("load.panels");
    app_refresh_src_panels(app, true);
    span_end();
    span_begin("load.move_dropdown");
    app_refresh_move_dropdown(app);
    span_end();
    span_begin("load.tree");
    app_populate_move_tree(app);
    span_end();
    span_begin("load.movelist");
    app_refresh_override_panel(app);
    span_end();
    span_begin("load.actions"); /* the Action / State list and the attack dropdown */
    app_refresh_action_list(app, false);
    app_refresh_atck_dropdown(app);
    load_sync_hit_fields(app);
    app_strip_sel_reset(app); /* a character load: the strip's range is the cursor's block */
    app_refresh_timeline(app);
    span_end();
    span_begin("load.canvas");
    app_center_canvas(app);
    span_end();
    span_begin("load.baseline");
    app_capture_baseline(app);
    span_end();
    app_update_undo_buttons(app);
    char *label = app_char_label(char_id);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Loaded %s (%lld animations/states, %lld moves)", label, (long long)app->char_data->actions.n,
              (long long)app->char_catalog->moves.n);
    free(label);
    app->load_count++;
    app_set_status(app, sb.s);
    sb_free(&sb);
    span_end();
    app_drafts_after_load(app, true); /* the loaded character's draft, when it has one, comes back as one undo step */
    return true;
}

int app_load_count(const App *app)
{
    return app->load_count;
}

int app_keep_hits(const App *app)
{
    return app->keep_hits;
}

void app_on_char_selected(App *app)
{
    const char *s = tkc_var_get(app->tk, app->var_char);
    if (!*s) return;
    const char *colon = strchr(s, ':');
    char *head = colon ? util_xstrndup(s, (size_t)(colon - s)) : util_xstrdup(s);
    int64_t cid = 0;
    bool ok = util_py_int(head, 16, &cid);
    free(head);
    if (!ok || cid < INT_MIN || cid > INT_MAX) return;
    if ((int)cid != app->char_id || !app->char_data) app_load_char(app, (int)cid, true);
}

void app_on_palette_selected(App *app)
{
    if (!app->cb_pal) return;
    TKC(app->tk, app->cb_pal, "current");
    int64_t idx = -1;
    if (!tkc_result_int(app->tk, &idx)) idx = -1;
    app->palette_idx = idx < 0 ? 0 : idx > 5 ? 5 : (int)idx;
    app_clear_sprite_cache(app);
    app_redraw_canvas(app);
}

void app_set_form(App *app, int form_idx)
{
    int n = 0;
    pl_dat_form_labels(app->char_id, &n);
    if (n <= 0) return;
    form_idx = form_idx < 0 ? 0 : form_idx > n - 1 ? n - 1 : form_idx;
    if (app->cb_form) {
        char buf[16];
        snprintf(buf, sizeof buf, "%d", form_idx);
        TKC(app->tk, app->cb_form, "current", buf);
    }
    if (form_idx != app->form_idx) {
        app->form_idx = form_idx;
        app_clear_sprite_cache(app);
        app_redraw_canvas(app);
    }
}

void app_on_form_selected(App *app)
{
    if (!app->cb_form) return;
    TKC(app->tk, app->cb_form, "current");
    int64_t idx = -1;
    if (!tkc_result_int(app->tk, &idx)) idx = -1;
    app_set_form(app, idx < INT_MIN ? INT_MIN : idx > INT_MAX ? INT_MAX : (int)idx);
}

/* ---- the Action / State list ---- */

char *app_action_dropdown_label(const App *app, const ActionEntry *act)
{
    if (app->char_catalog) {
        const char *st = move_catalog_catalog_state_label(app->char_catalog, act->group, act->anim_idx);
        if (*st) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "[%02lld:%02lld] %s", (long long)act->group, (long long)act->anim_idx, st);
            return sb_take(&sb);
        }
    }
    return util_xstrdup(s0(act->display_label));
}

static int action_row_index(const App *app, const ActionEntry *act)
{
    for (size_t i = 0; i < app->action_rows.n; i++)
        if (app->action_rows.v[i].action == act) return (int)i;
    return -1;
}

void app_refresh_action_list(App *app, bool keep_current)
{
    if (!app->char_data) return;
    const char *cat = tkc_var_get(app->tk, app->var_category);
    bool has_filter = false;
    int64_t grp = 0;
    const char *colon = strchr(cat, ':');
    if (strcmp(cat, "All Categories") && colon) {
        char *head = util_xstrndup(cat, (size_t)(colon - cat));
        bool ok = util_py_int(head, 10, &grp);
        free(head);
        if (!ok) return; /* int() raises ValueError */
        has_filter = true;
    }
    SgActs shown = {0};
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        if (!has_filter || a->group == grp) VEC_PUSH(&shown, a);
    }
    SgActionRows rows = state_groups_group_actions(shown.v, shown.n, app->char_catalog, &app->state_links);
    VEC_FREE(&shown);
    state_groups_rows_free(&app->action_rows);
    app->action_rows = rows;
    VEC_FREE(&app->filtered_actions);
    const char **texts = util_xcalloc(rows.n ? rows.n : 1, sizeof *texts);
    for (size_t i = 0; i < rows.n; i++) {
        texts[i] = rows.v[i].text;
        if (rows.v[i].action) VEC_PUSH(&app->filtered_actions, rows.v[i].action);
    }
    choice_model_set_values(&app->cb_action, texts, rows.n);
    free(texts);
    if (!app->filtered_actions.n) return;
    if (keep_current && app->current_action && is_filtered(app, app->current_action)) {
        choice_model_set_current(&app->cb_action, action_row_index(app, app->current_action));
        return;
    }
    const ActionEntry *first = app->filtered_actions.v[0]; /* standing idle (0, 0) on a fresh load, when listed */
    for (size_t i = 0; i < app->filtered_actions.n; i++)
        if (app->filtered_actions.v[i]->group == 0 && app->filtered_actions.v[i]->anim_idx == 0) {
            first = app->filtered_actions.v[i];
            break;
        }
    choice_model_set_current(&app->cb_action, action_row_index(app, first));
    app_select_action(app, first, true);
}

void app_on_action_selected(App *app)
{
    int idx = choice_model_current(&app->cb_action);
    if (idx < 0 || (size_t)idx >= app->action_rows.n) return;
    const ActionEntry *act = app->action_rows.v[idx].action;
    if (!act) { /* a move header is a label, not a choice: put the previous selection back */
        int back = action_row_index(app, app->current_action);
        if (back >= 0 && app->current_action) choice_model_set_current(&app->cb_action, back);
        return;
    }
    app_select_action(app, act, true);
}

bool app_jump_to_state(App *app, int64_t group, int64_t anim_idx, bool sync_hit)
{
    if (!app->char_data) return false;
    const ActionEntry *target = find_action(app, group, anim_idx);
    if (!target) return false;
    if (!is_filtered(app, target)) {
        tkc_var_set(app->tk, app->var_category, "All Categories");
        app_refresh_action_list(app, true);
    }
    if (is_filtered(app, target)) choice_model_set_current(&app->cb_action, action_row_index(app, target));
    app_select_action(app, target, sync_hit);
    return true;
}

void app_sync_action_choice(App *app)
{
    if (!app->current_action || !is_filtered(app, app->current_action)) return;
    int row = action_row_index(app, app->current_action);
    if (row >= 0) choice_model_set_current(&app->cb_action, row);
}

/* A move or version was picked: its strip is rebuilt for it and the cursor opens on the strip's first frame. The state
 * the pick chose for the hit row keeps that row: only what shows the state follows the cursor. */
static void strip_home(App *app, char *prefer, unsigned branch)
{
    app->strip_branch = branch; /* the branch of a split entry a branch pick names; 0: the branch that plays the state */
    free(app->tree_prefer); /* the entry the pick named: select_action consumed it, the strip needs it */
    app->tree_prefer = prefer;
    app_open_strip(app);
    free(app->tree_prefer);
    app->tree_prefer = NULL;
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_redraw_canvas(app);
}

bool app_open_tree_entry(App *app, const SgEntry *entry, bool sync_hit)
{
    return app_open_tree_branch(app, entry, 0, sync_hit);
}

bool app_open_tree_branch(App *app, const SgEntry *entry, unsigned branch, bool sync_hit)
{
    if (!entry) return false;
    if (branch && !state_groups_entry_branch(entry, branch)) return false;
    SgItemPtrs items = state_groups_strip_items(entry, branch);
    const SgItem *first = items.n ? items.v[0] : NULL;
    VEC_FREE(&items);
    if (!first || !app_jump_to_state(app, first->ref[0], first->ref[1], sync_hit)) return false;
    strip_home(app, util_xstrdup(entry->key), branch);
    return true;
}

/* ---- the Move and version choices ---- */

static char *editor_move_label(const EdMove *m)
{
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "  %s  [%s]%s", s0(m->label), s0(m->input), m->unused ? "  [UNUSED IN ENGINE]" : "");
    return sb_take(&sb);
}

static void push_head(AppMoveDdRows *rows, StrList *vals, const char *head)
{
    AppMoveDdRow r = {"head", head, NULL, NULL};
    VEC_PUSH(rows, r);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "\xe2\x94\x80\xe2\x94\x80 %s \xe2\x94\x80\xe2\x94\x80", head); /* U+2500 U+2500 */
    strlist_push(vals, sb.s);
    sb_free(&sb);
}

void app_refresh_move_dropdown(App *app)
{
    if (!app->char_catalog) {
        const char *none[] = {"(None)"};
        choice_model_set_values(&app->cb_move, none, 1);
        tkc_var_set(app->tk, app->var_move, "(None)");
        return;
    }
    AppMoveDdRows rows = {0};
    StrList vals = {0};
    AppMoveDdRow none = {"none", NULL, NULL, NULL};
    VEC_PUSH(&rows, none);
    strlist_push(&vals, "(All / None)");
    for (size_t c = 0; c < EDITOR_DATA_N_CATEGORIES; c++) {
        const char *cat = editor_data_categories[c];
        bool any = false;
        for (size_t i = 0; i < app->editor_moves.n; i++) {
            const EdMove *m = &app->editor_moves.v[i];
            if (strcmp(s0(m->category), cat)) continue;
            if (!any) push_head(&rows, &vals, cat);
            any = true;
            AppMoveDdRow r = {"move", NULL, m, NULL};
            VEC_PUSH(&rows, r);
            char *lbl = editor_move_label(m);
            strlist_push(&vals, lbl);
            free(lbl);
        }
    }
    StrMap listed;
    smap_init(&listed);
    for (size_t i = 0; i < app->editor_moves.n; i++) {
        const char *key = s0(app->editor_moves.v[i].catalog_key);
        if (*key) smap_set(&listed, key, smap_val_i(0));
    }
    bool any = false;
    for (size_t i = 0; i < app->char_catalog->moves.n; i++) {
        const McMove *mv = app->char_catalog->moves.v[i];
        if (smap_get(&listed, s0(mv->key), NULL)) continue;
        if (!any) push_head(&rows, &vals, "Other");
        any = true;
        AppMoveDdRow r = {"other", NULL, NULL, mv};
        VEC_PUSH(&rows, r);
        char *lbl = move_catalog_move_dropdown_label(mv);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "  %s", lbl);
        strlist_push(&vals, sb.s);
        sb_free(&sb);
        free(lbl);
    }
    smap_free(&listed);
    VEC_FREE(&app->move_dd);
    app->move_dd = rows;
    choice_model_set_values(&app->cb_move, (const char *const *)vals.v, vals.n);
    strlist_free(&vals);
    int pick = 0;
    for (size_t i = 0; i < rows.n; i++) {
        const AppMoveDdRow *r = &rows.v[i];
        if (app->current_editor_move ? !strcmp(r->kind, "move") && r->em == app->current_editor_move
                                     : app->current_move && !strcmp(r->kind, "other") && r->mv == app->current_move) {
            pick = (int)i;
            break;
        }
    }
    choice_model_set_current(&app->cb_move, pick);
}

/* _editor_move_for_state: the selected move when it owns the state, else the best match for the selected catalog move
 * and version, else the first one in dropdown order */
static const EdMove *editor_move_for_state(const App *app, int64_t group, int64_t anim)
{
    VEC(const EdMove *) pool = {0};
    for (size_t i = 0; i < app->editor_moves.n; i++)
        if (em_has_state(&app->editor_moves.v[i], group, anim)) VEC_PUSH(&pool, &app->editor_moves.v[i]);
    if (!pool.n) return NULL;
    const char *key = app->current_move ? s0(app->current_move->key) : "";
    const EdMove *cur = app->current_editor_move, *out = NULL;
    for (size_t i = 0; i < pool.n && cur; i++)
        if (pool.v[i] == cur && !strcmp(s0(cur->catalog_key), key)) out = cur;
    for (int pass = 0; pass < 2 && !out; pass++) {
        size_t k = 0;
        for (size_t i = 0; i < pool.n; i++) {
            const EdMove *m = pool.v[i];
            if (pass == 0 ? !strcmp(s0(m->catalog_key), key) : !strcmp(s0(m->vkey), app->current_version_key))
                pool.v[k++] = m;
        }
        if (k) pool.n = k; /* a test no move passes keeps the pool */
    }
    if (!out) out = pool.v[0];
    VEC_FREE(&pool);
    return out;
}

void app_refresh_version_dropdown(App *app)
{
    const McMove *mv = app->current_move;
    if (!mv || !mv->versions.n) {
        const char *all[] = {"All versions"};
        choice_model_set_values(&app->cb_version, all, 1);
        tkc_var_set(app->tk, app->var_version, "All versions");
        set_vkey(app, "*");
        return;
    }
    if (editor_data_hyper_grouped(&app->editor_moves, mv)) {
        const McVersion *rep = editor_data_hyper_representative(mv);
        const char *label[] = {util_endswith(mv->command, "+PP") ? "PP" : "KK"};
        choice_model_set_values(&app->cb_version, label, 1);
        choice_model_set_current(&app->cb_version, 0);
        tkc_var_set(app->tk, app->var_version, label[0]);
        set_vkey(app, rep->key);
        return;
    }
    const char **vals = util_xcalloc(mv->versions.n, sizeof *vals);
    for (size_t i = 0; i < mv->versions.n; i++) vals[i] = mv->versions.v[i].label;
    choice_model_set_values(&app->cb_version, vals, mv->versions.n);
    free(vals);
    size_t pick = 0;
    for (size_t i = 0; i < mv->versions.n; i++)
        if (!strcmp(s0(mv->versions.v[i].key), app->current_version_key)) {
            pick = i;
            break;
        }
    choice_model_set_current(&app->cb_version, (int)pick);
    set_vkey(app, mv->versions.v[pick].key);
}

void app_on_move_selected(App *app)
{
    if (!app->char_catalog) return;
    app->preview_throw_button = 0;
    int idx = choice_model_current(&app->cb_move);
    AppMoveDdRow row = {"none", NULL, NULL, NULL};
    if (idx >= 0 && (size_t)idx < app->move_dd.n) row = app->move_dd.v[idx]; /* a copy: the refreshes rebuild move_dd */
    if (!strcmp(row.kind, "head")) { /* a category header is a label, not a choice: put the previous selection back */
        app_refresh_move_dropdown(app);
        return;
    }
    if (!strcmp(row.kind, "none")) {
        app->current_move = NULL;
        app->current_editor_move = NULL;
        app_refresh_version_dropdown(app);
        app_refresh_move_timeline(app);
        app_refresh_override_panel(app);
        app_sync_cancel_to_ui(app);
        return;
    }
    if (!strcmp(row.kind, "move")) {
        app_pick_editor_move(app, row.em);
        return;
    }
    app_select_catalog_move(app, row.mv);
}

void app_select_catalog_move(App *app, const McMove *mv)
{
    if (!mv) return;
    char *prefer = app->tree_prefer ? util_xstrdup(app->tree_prefer) : NULL;
    app->preview_throw_button = 0;
    app->current_editor_move = NULL;
    app->current_move = mv;
    const McForms *forms = app->char_catalog ? app->char_catalog->forms : NULL;
    if (forms && mv->form) /* a move of one form: preview that form (form None keeps the pick) */
        for (size_t i = 0; i < forms->forms.n; i++)
            if (!strcmp(s0(forms->forms.v[i].id), mv->form)) {
                app_set_form(app, i > INT_MAX ? INT_MAX : (int)i);
                break;
            }
    app_refresh_override_panel(app);
    set_vkey(app, mv->versions.n ? mv->versions.v[0].key : "*");
    app_refresh_version_dropdown(app);
    if (mv->states.n) {
        /* the first non-effect state with attack frames, else the first state; no row: its command's stance */
        McStatePtrs v = move_catalog_move_states_for(mv, app->current_version_key, editor_data_move_air(mv, NULL, NULL),
                                                     false);
        GenState prim = pick_mc(app, v.n ? &v : &mv->states);
        VEC_FREE(&v);
        app_jump_to_state(app, prim.group, prim.anim, var_sync(app));
        strip_home(app, prefer ? prefer : app_catalog_move_key(mv), 0);
    } else {
        free(prefer);
        app_refresh_move_timeline(app);
        app_sync_cancel_to_ui(app);
    }
}

void app_pick_editor_move(App *app, const EdMove *em)
{
    if (!em) return;
    char *prefer = app->tree_prefer ? util_xstrdup(app->tree_prefer) : NULL;
    app->preview_throw_button = 0;
    app->current_editor_move = em;
    if (em->form_index.present) { /* a move of one form: preview it in that form's palette (a shared one keeps it) */
        int64_t fi = em->form_index.value;
        app_set_form(app, fi < 0 ? 0 : fi > INT_MAX ? INT_MAX : (int)fi);
    }
    app_refresh_override_panel(app);
    const McMove *mv = app->char_catalog && *s0(em->catalog_key)
                           ? move_catalog_catalog_move_by_key(app->char_catalog, em->catalog_key)
                           : NULL;
    app->current_move = mv;
    if (mv && move_catalog_move_version(mv, s0(em->vkey))) set_vkey(app, em->vkey);
    else set_vkey(app, mv && mv->versions.n ? mv->versions.v[0].key : "*");
    app_refresh_version_dropdown(app);
    if (em->states.n) {
        /* the first state with an attack hitbox, else the move's primary state (a dash into a slash opens the slash) */
        GenState prim = app_pick_primary_state(app, em->states.v, em->states.n);
        app_jump_to_state(app, prim.group, prim.anim, var_sync(app));
        if (app->current_editor_move != em) { /* the state mapped to another entry (shared states): keep the pick */
            app->current_editor_move = em;
            app_refresh_move_dropdown(app);
            app_refresh_override_panel(app);
        }
        strip_home(app, prefer ? prefer : app_editor_move_key(em), 0);
    } else {
        /* a move with no state of its own in the movelist (an air throw): its tree entry may still hold the states */
        char *key = prefer ? prefer : app_editor_move_key(em);
        const SgEntry *te = app_tree_entry_by_key(app, key);
        bool opened = app_open_tree_entry(app, te, var_sync(app));
        free(key);
        if (opened) {
            if (app->current_editor_move != em) { /* the state mapped to another entry: keep the pick */
                app->current_editor_move = em;
                app_refresh_move_dropdown(app);
                app_refresh_override_panel(app);
            }
            return;
        }
        app_refresh_move_timeline(app);
        app_sync_cancel_to_ui(app);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "%s: no animation state of its own.", s0(em->label));
        app_set_status(app, sb.s);
        sb_free(&sb);
    }
}

bool app_has_attack_hitbox(const FrameBox *fb)
{
    if (!fb) return false;
    int64_t atck2 = fb->atck_box2 >= 0x8000 ? fb->atck_box2 - 0x10000 : fb->atck_box2;
    return (fb->atck_box & CONST_BOX_MASK) || (atck2 > 0 && (atck2 & CONST_BOX_MASK));
}

GenState app_pick_primary_state(App *app, const GenState *states, size_t n)
{
    if (!n) return (GenState){0, 0, false};
    for (size_t i = 0; i < n && app->char_data; i++) {
        if (states[i].effect) continue;
        const ActionEntry *act = find_action(app, states[i].group, states[i].anim);
        const CharSequence *seq = act ? find_seq(app, act->seq_name) : NULL;
        if (!seq) continue;
        size_t nf = 0;
        CGFrame **frames = c_data_seq_frames(seq, &nf);
        bool hit = false;
        for (size_t f = 0; f < nf && !hit; f++)
            hit = app_has_attack_hitbox(app_get_frame_box(app, frames[f]->box)) && !(frames[f]->atck & CONST_ATE);
        free(frames);
        if (hit) return states[i];
    }
    for (size_t i = 0; i < n; i++)
        if (!states[i].effect) return states[i];
    return states[0];
}

const McState *app_pick_primary_mc_state(App *app, const McStatePtrs *states)
{
    if (!states || !states->n) return NULL;
    GenState prim = pick_mc(app, states);
    for (size_t i = 0; i < states->n; i++) { /* the first equal item is the one the rule stopped at */
        const McState *s = states->v[i];
        if (s->group == prim.group && s->anim == prim.anim && s->effect == prim.effect) return s;
    }
    return states->v[0];
}

void app_on_version_selected(App *app)
{
    const McMove *mv = app->current_move;
    if (!mv || !mv->versions.n) return;
    int idx = choice_model_current(&app->cb_version);
    if (editor_data_hyper_grouped(&app->editor_moves, mv)) {
        if (idx == 0) app_set_version(app, editor_data_hyper_representative(mv)->key);
        return;
    }
    if (idx >= 0 && (size_t)idx < mv->versions.n) app_set_version(app, mv->versions.v[idx].key);
}

void app_set_version(App *app, const char *vkey)
{
    const McMove *mv = app->current_move;
    if (!vkey || !mv || !move_catalog_move_version(mv, vkey)) return;
    char *prefer = app->tree_prefer ? util_xstrdup(app->tree_prefer) : NULL;
    set_vkey(app, vkey);
    app_refresh_version_dropdown(app);
    /* the version picks the matching entry of the Move dropdown (Hadouken (LP) -> Hadouken (HP)) */
    const EdMove *cur = app->current_editor_move;
    if (cur && !editor_data_hyper_grouped(&app->editor_moves, mv)) {
        VEC(const EdMove *) same = {0};
        for (size_t i = 0; i < app->editor_moves.n; i++) {
            const EdMove *m = &app->editor_moves.v[i];
            if (!strcmp(s0(m->catalog_key), s0(mv->key)) && !strcmp(s0(m->vkey), app->current_version_key))
                VEC_PUSH(&same, m);
        }
        size_t k = 0;
        for (size_t i = 0; i < same.n; i++) /* those of cur's category, when there are any */
            if (!strcmp(s0(same.v[i]->category), s0(cur->category))) k++;
        if (k) {
            size_t j = 0;
            for (size_t i = 0; i < same.n; i++)
                if (!strcmp(s0(same.v[i]->category), s0(cur->category))) same.v[j++] = same.v[i];
            same.n = j;
        }
        bool has_cur = false;
        for (size_t i = 0; i < same.n; i++) has_cur = has_cur || same.v[i] == cur;
        const char *cc = s0(cur->category);
        if (same.n && !has_cur && (!strcmp(cc, "Specials") || !strcmp(cc, "Hypers") || !strcmp(cc, "Assists"))) {
            app->current_editor_move = same.v[0];
            app_refresh_move_dropdown(app);
        }
        VEC_FREE(&same);
    }
    /* if the current state isn't valid for this version, switch to a matching state */
    int air = editor_data_move_air(mv, app->current_editor_move, NULL); /* the stance of the version's row */
    if (app->current_action) {
        int64_t g = app->current_action->group, a = app->current_action->anim_idx;
        McStatePtrs v = move_catalog_move_states_for(mv, app->current_version_key, air, true); /* a VC's too */
        bool found = false;
        for (size_t i = 0; i < v.n; i++) found = found || (v.v[i]->group == g && v.v[i]->anim == a);
        if (v.n && !found) {
            GenState prim = pick_mc(app, &v);
            VEC_FREE(&v);
            if (app_jump_to_state(app, prim.group, prim.anim, var_sync(app))) {
                strip_home(app, prefer, 0);
                return;
            }
        } else {
            VEC_FREE(&v);
        }
    }
    if (var_sync(app)) {
        int64_t hid = 0;
        if (move_catalog_move_primary_hit(mv, app->current_version_key, air, &hid)) app_select_atck_no(app, hid, true);
    }
    app_refresh_move_timeline(app);
    app_sync_cancel_to_ui(app);
    strip_home(app, prefer, 0);
}

/* ---- the hit row ---- */

void app_on_sync_toggled(App *app)
{
    if (var_sync(app) && app->current_action) app_sync_hit_from_action(app, app->current_action);
}

void app_sync_hit_from_action(App *app, const ActionEntry *act)
{
    if (!act) return;
    bool has = false;
    int64_t chosen = 0;
    /* 1) the catalog state's hits for the current version */
    const McMove *mv = app->current_move;
    for (size_t i = 0; mv && i < mv->states.n; i++) {
        const McState *st = mv->states.v[i];
        if (st->group != act->group || st->anim != act->anim_idx) continue;
        const McIntVec *vh = move_catalog_hitmap_get(&st->hits, app->current_version_key);
        if (!vh || !vh->n) vh = move_catalog_hitmap_get(&st->hits, "*");
        if ((!vh || !vh->n) && st->hits.n) vh = &st->hits.v[0].ids;
        if (vh && vh->n) {
            has = true;
            chosen = vh->v[0];
        }
        break;
    }
    /* 2) the movelist page's hit row of the move that owns the state (command normals have no catalog move, and their
     *    states carry no atck_no in the source the candidates are read from) */
    const EdMove *em = app->current_editor_move;
    if (!has && em && em->atck_no.present && em_has_state(em, act->group, act->anim_idx)) {
        has = true;
        chosen = em->atck_no.value;
    }
    /* 3) the ActionEntry's detected candidates */
    if (!has && act->atck_candidates.n) {
        has = true;
        chosen = act->atck_candidates.v[0];
    }
    if (has && app->char_data && chosen >= 0 && (uint64_t)chosen < app->char_data->hit_data.n) {
        app->no_active_hit_data = false;
        app_select_atck_no(app, chosen, true);
    } else {
        app->no_active_hit_data = true;
        app_sync_whiff_special_ui(app);
        app_update_physics_readouts(app);
        set_no_hit_summary(app);
    }
}

void app_select_action(App *app, const ActionEntry *act, bool sync_hit)
{
    if (!act) return;
    app->preview_throw_button = 0;
    app_stop_play(app);
    app->current_action = act;
    app->current_seq = (CharSequence *)find_seq(app, act->seq_name);
    VEC_FREE(&app->strip_states); /* rebuilt below, once the move and version are settled */
    app->current_frame_idx = 0;
    app->current_tick_in_frame = 0;
    /* the Move and version choices follow when the state belongs to a catalog move */
    if (app->char_catalog) {
        McMoveStates matches = move_catalog_catalog_state_info(app->char_catalog, act->group, act->anim_idx);
        if (matches.n) {
            const McMoveState *pick = &matches.v[0];
            bool kept = false;
            for (size_t i = 0; i < matches.n && app->current_move && !kept; i++)
                if (matches.v[i].move == app->current_move) {
                    pick = &matches.v[i];
                    kept = true;
                }
            const McMove *mv = pick->move;
            const McState *st = pick->state;
            if (!kept) app->current_move = mv;
            if (st->versions.n && !move_catalog_strset_has(&st->versions, app->current_version_key)) {
                const char *k = mv->versions.n ? mv->versions.v[0].key : "*";
                for (size_t i = 0; i < mv->versions.n; i++)
                    if (move_catalog_strset_has(&st->versions, mv->versions.v[i].key)) {
                        k = mv->versions.v[i].key;
                        break;
                    }
                set_vkey(app, k);
            }
        } else {
            app->current_move = NULL;
            set_vkey(app, "*");
        }
        VEC_FREE(&matches);
        app->current_editor_move = editor_move_for_state(app, act->group, act->anim_idx);
        app_refresh_move_dropdown(app);
        app_refresh_version_dropdown(app);
    }
    app_rebuild_strip(app);
    app->current_frame_idx = app_action_first_frame(app); /* the cursor opens on the state's own first frame */
    app_sync_frame_to_ui(app);
    app_refresh_timeline(app);
    app_refresh_move_timeline(app);
    app_sync_tree_highlight(app);
    if (sync_hit && var_sync(app)) {
        app_sync_hit_from_action(app, act);
    } else {
        app->no_active_hit_data = false;
        app_sync_whiff_special_ui(app);
    }
    app_sync_cancel_to_ui(app);
    app_redraw_canvas(app);
}

/* nm[:56], counted in code points */
static char *cut_code_points(const char *s, size_t max)
{
    size_t i = 0, cps = 0;
    for (; s[i]; i++)
        if (((unsigned char)s[i] & 0xC0) != 0x80 && cps++ == max) break;
    return util_xstrndup(s, i);
}

void app_refresh_atck_dropdown(App *app)
{
    if (!app->char_data) return;
    const HitDataVec *hd = &app->char_data->hit_data;
    StrList vals = {0};
    for (size_t idx = 0; idx < hd->n; idx++) {
        const char *cat_lbl = app->char_catalog ? move_catalog_catalog_hit_label(app->char_catalog, (int64_t)idx) : "";
        const char *nm = cat_lbl;
        if (!*nm) nm = s0(hd->v[idx].comment);
        if (!*nm) nm = s0(c_data_intstr_get(&app->char_data->atck_names, (int64_t)idx));
        char *cut = cut_code_points(nm, 56);
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "0x%02llX (%3lld) ", (unsigned long long)idx, (long long)idx);
        if (c_data_hit_data_is_empty(&hd->v[idx])) sb_puts(&sb, "[empty]");
        else sb_printf(&sb, "dmg=%lld", (long long)hd->v[idx].damage);
        sb_printf(&sb, " \xe2\x80\x94 %s", cut); /* U+2014 */
        strlist_push(&vals, sb.s);
        sb_free(&sb);
        free(cut);
    }
    choice_model_set_values(&app->cb_atck, (const char *const *)vals.v, vals.n);
    size_t n = vals.n;
    strlist_free(&vals);
    if (app->current_atck_no >= 0 && (uint64_t)app->current_atck_no < n)
        choice_model_set_current(&app->cb_atck, (int)app->current_atck_no);
    app->refreshing_hit_row = true;
    tkc_var_set_int(app->tk, app->var_hit_row, app->current_atck_no);
    bool ok = true;
    if (app->sp_hit_row) {
        char to[24];
        snprintf(to, sizeof to, "%lld", (long long)(n ? n - 1 : 0));
        ok = TKC_TRY(app->tk, app->sp_hit_row, "configure", "-to", to);
    }
    app->refreshing_hit_row = false; /* the Python's finally */
    if (!ok) util_die("tk: %s", tkc_error(app->tk));
}

void app_select_atck_no(App *app, int64_t atck_no, bool from_sync)
{
    if (!app->char_data) return;
    if (atck_no < 0 || (uint64_t)atck_no >= app->char_data->hit_data.n) return;
    app->no_active_hit_data = false;
    app->current_atck_no = atck_no;
    app_refresh_atck_dropdown(app);
    choice_model_set_current(&app->cb_atck, (int)atck_no);
    app_sync_hit_data_to_ui(app);
    app_redraw_canvas(app);
    if (from_sync || !var_sync(app)) return;
    /* jump to the primary state of the row's first user with a catalog move (app_attack_row_users, app_gauge.c) */
    if (app->char_catalog) {
        AppRowUsers users = app_attack_row_users(app, atck_no);
        const AppRowUser *user = NULL;
        for (size_t i = 0; i < users.n && !user; i++)
            if (users.v[i].mv) user = &users.v[i];
        const McMove *mv = user ? user->mv : NULL;
        char *user_vkey = user && user->vkey ? util_xstrdup(user->vkey) : NULL;
        app_attack_row_users_free(&users);
        if (mv) {
            app->current_move = mv;
            const McHit *hi = NULL; /* pick a version that uses this atck_no: the user's, else the move's first */
            for (size_t i = 0; i < mv->hits.n && !hi; i++)
                if (mv->hits.v[i]->atck_no == atck_no &&
                    (!user_vkey || move_catalog_strset_has(&mv->hits.v[i]->versions, user_vkey)))
                    hi = mv->hits.v[i];
            for (size_t i = 0; i < mv->hits.n && !hi; i++)
                if (mv->hits.v[i]->atck_no == atck_no) hi = mv->hits.v[i];
            if (hi && user_vkey && move_catalog_strset_has(&hi->versions, user_vkey)) set_vkey(app, user_vkey);
            else if (hi && hi->versions.n)
                for (size_t i = 0; i < mv->versions.n; i++)
                    if (move_catalog_strset_has(&hi->versions, mv->versions.v[i].key)) {
                        set_vkey(app, mv->versions.v[i].key);
                        break;
                    }
            free(user_vkey);
            /* the stance that plays this hit row, else the move's own */
            McStatePtrs v = move_catalog_move_states_for(mv, app->current_version_key,
                                                         editor_data_move_air(mv, app->current_editor_move, hi), false);
            const McStatePtrs *use = v.n ? &v : &mv->states;
            if (use->n) {
                GenState prim = pick_mc(app, use);
                VEC_FREE(&v);
                app_jump_to_state(app, prim.group, prim.anim, false);
                return;
            }
            VEC_FREE(&v);
        }
    }
    /* fallback: the first ActionEntry listing this atck_no */
    for (size_t i = 0; i < app->char_data->actions.n; i++) {
        const ActionEntry *a = &app->char_data->actions.v[i];
        for (size_t j = 0; j < a->atck_candidates.n; j++)
            if (a->atck_candidates.v[j] == atck_no) {
                app_jump_to_state(app, a->group, a->anim_idx, false);
                return;
            }
    }
}

void app_add_hit_data_entry(App *app)
{
    if (!app->char_data) return;
    app_push_undo(app, "new hit row");
    HitDataVec *hd = &app->char_data->hit_data;
    size_t slot = hd->n; /* the first empty slot from 0x12, else a new one */
    for (size_t i = 0x12; i < hd->n; i++)
        if (c_data_hit_data_is_empty(&hd->v[i])) {
            slot = i;
            break;
        }
    HitData h;
    memset(&h, 0, sizeof h);
    h.damage = 10;
    h.hit_stop = 10;
    h.guard_time = 0;
    h.damage_kind = 0x20;
    h.hit_mark = 1;
    h.score = 8;
    h.hit_se = 6;
    h.comment = util_xstrdup("Custom Attack");
    if (slot == hd->n) {
        VEC_PUSH(hd, h);
    } else {
        free(hd->v[slot].comment);
        hd->v[slot] = h;
    }
    app->dirty_data = true;
    app_refresh_atck_dropdown(app);
    app_select_atck_no(app, (int64_t)slot, true);
    app_refresh_attack_table(app);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Created new attack entry at atck_no 0x%02llX (%lld).", (unsigned long long)slot, (long long)slot);
    app_set_status(app, sb.s);
    sb_free(&sb);
}

void app_on_hit_row_spin(App *app)
{
    if (app->refreshing_hit_row || !app->char_data) return;
    char *s = util_py_strip(tkc_var_get(app->tk, app->var_hit_row));
    int64_t row = 0;
    bool ok = util_py_int(s, 0, &row);
    free(s);
    if (!ok) return;
    size_t n = app->char_data->hit_data.n;
    if (row >= 0 && (uint64_t)row < n) {
        if (row != app->current_atck_no) app_select_atck_no(app, row, false);
        return;
    }
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "Hit row %lld: this character has rows 0 to %lld.", (long long)row, (long long)n - 1);
    app_set_status(app, sb.s);
    sb_free(&sb);
    tkc_var_set_int(app->tk, app->var_hit_row, app->current_atck_no);
}

/* ---- the status bar ---- */

StrList app_unsaved_areas(const App *app)
{
    StrList areas = {0};
    if (app->dirty_data) strlist_push(&areas, "character data");
    bool props = false, other = false;
    for (size_t i = 0; app->src_stage && i < app->src_stage->ops.n; i++) {
        if (!strcmp(s0(app->src_stage->ops.v[i].op.kind), "prop")) props = true;
        else other = true;
    }
    if (props) strlist_push(&areas, "character properties");
    if (other || (app->dirty_src_c && !props)) strlist_push(&areas, "source");
    if (app->bounce_dirty) strlist_push(&areas, "bounces");
    if (app->cancel_dirty) strlist_push(&areas, "cancels");
    if (app->rbeat_dirty) strlist_push(&areas, "reverse beat");
    if (app->chain_dirty) strlist_push(&areas, "chains");
    if (app->from_dirty) strlist_push(&areas, "from limits");
    if (app->pds_dirty) strlist_push(&areas, "PDS");
    if (app->normal_whiff_dirty || app->edited_whiffs.n) strlist_push(&areas, "gauge");
    if (app_overrides_dirty(app)) strlist_push(&areas, "movelist page");
    return areas;
}

void app_refresh_statusbar(App *app)
{
    app_changes_invalidate(app); /* every edit, undo, redo, Save and load ends here: the Changes list follows */
    app_drafts_note(app); /* a draft follows the unsaved state (app_drafts.c) */
    if (!app->var_sb_char) return;
    char *label = app_char_label(app->char_id);
    tkc_var_set(app->tk, app->var_sb_char, label);
    free(label);
    StrList areas = app_unsaved_areas(app);
    app_set_title_unsaved(app, areas.n != 0); /* the window title starts with a dot while anything is unsaved */
    if (areas.n) {
        char *joined = strlist_join(&areas, ", ");
        StrBuf sb;
        sb_init(&sb);
        sb_printf(&sb, "Unsaved: %lld (%s)", (long long)areas.n, joined);
        const char *from = app_drafts_from_text(app);
        if (*from) sb_printf(&sb, ", %s", from); /* "from a draft of 14:02" until it is saved */
        tkc_var_set(app->tk, app->var_sb_dirty, sb.s);
        sb_free(&sb);
        free(joined);
    } else if (app_rebuild_needed(app)) {
        tkc_var_set(app->tk, app->var_sb_dirty, "Saved sources need rebuild");
    } else {
        tkc_var_set(app->tk, app->var_sb_dirty, "No unsaved changes");
    }
    strlist_free(&areas);
}

bool app_overrides_dirty(const App *app)
{
    if (!app->overrides || !app->overrides_saved) return app->overrides != app->overrides_saved;
    return !pyjson_equal(app->overrides, app->overrides_saved);
}

void app_nav_free(App *app)
{
    char_keep_free(app->keep);
    app->keep = NULL;
    input_log_free(app->char_log);
    app->char_log = NULL;
    move_catalog_actions_free(&app->acts_meta);
}
