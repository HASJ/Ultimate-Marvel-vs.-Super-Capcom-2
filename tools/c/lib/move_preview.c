#include "move_preview.h"
#include "frame_data_cmd.h"
#include "nml_cancels.h"
#include "src_regions.h"
#include "routine_run_maximum.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Thread_local const MovePreviewDummyRequest *move_preview_dummy_request;

/* pl_start_pos_tbl (src/pl_data_tbl.c:150-152): the first two players start at -DOT_X( 128.0f ) and DOT_X( 128.0f ). */
float move_preview_dummy_default_distance(void)
{
    volatile float dot = 1.6666666f; /* DOT_X: include/pl_def.h, the 640 by 480 screen's 5 by 3 */
    volatile float start = 128.0f * dot;
    return start + start;
}

bool move_preview_shot_attacks(const MovePreviewShot *s, const FdPlDatCharData *data)
{
    if (!s) return false;
    for (size_t k = 0; k < s->ticks.n; k++) {
        if (s->ticks.v[k].atck == 1) return true;
        int32_t b = s->ticks.v[k].box_no;
        if (s->ticks.v[k].atck == 0 || !data || b < 0 || (uint64_t)b >= data->frame_boxes.n) continue;
        const FrameBox *fb = &data->frame_boxes.v[b];
        /* contact_core (routine_run_contact.c): atck_box, and atck_box2 only when it is positive as a signed 16 bits */
        if ((fb->atck_box & 0x1fff) || (routine_run_wrap(fb->atck_box2, 16, true) > 0 && (fb->atck_box2 & 0x1fff)))
            return true;
    }
    return false;
}

bool move_preview_has_projectile(const MovePreview *p, const FdPlDatCharData *data)
{
    for (size_t i = 0; p && i < p->shots.n; i++)
        if (move_preview_shot_attacks(&p->shots.v[i], data)) return true;
    return false;
}

void move_preview_free(MovePreview *p)
{
    VEC_FREE(&p->spans);
    VEC_FREE(&p->countdowns);
    for (size_t i = 0; i < p->shots.n; i++) VEC_FREE(&p->shots.v[i].ticks);
    VEC_FREE(&p->shots);
    VEC_FREE(&p->fighter_pos);
    VEC_FREE(&p->contacts);
    p->tail = 0;
    p->shots_anchor = MOVE_PREVIEW_SHOTS_PLAIN;
    p->dummy = (MovePreviewDummy){0};
    p->shots_anchor_why = NULL;
    p->total = 0;
    p->separate_flash = 0;
    p->forward = false;
    p->neutral_jump = false;
    p->peak_jump = false;
    p->high_jump = false;
    p->directional_jump = 0;
    p->entry_range = 0;
    p->wall_punch = false;
    p->wall_action = 0;
    p->corner_whiff = false;
    p->lunch_hover = false;
    p->maximum = (RrMaximumFacts){0};
    p->coil_capture = false;
    p->assist_attack = false;
    p->fresh_entry = false;
    p->strike_lk = false;
    p->immediate_release = false;
    p->sakura_form = 0;
    p->zangief_mecha = false;
    p->combo_guarded = false;
    p->air_throw_button = 0;
    p->crouch_throw = false;
    p->grav = (RrGravFacts){0};
    p->bee = (RrBeeFacts){0};
}

static bool append_tick(const FdPlDatCharData *data, const RrRunTick *t, MovePreview *out)
{
    if (t->row < 0 || (size_t)t->row >= data->rows.n || out->total == INT32_MAX) return false;
    MovePreviewSpan *last = out->spans.n ? &out->spans.v[out->spans.n - 1] : NULL;
    if (last && last->row == t->row && last->group == t->group && last->anim == t->anim) {
        last->duration++;
    } else {
        MovePreviewSpan span = {data->rows.v[t->row], t->group, t->anim, t->row, out->total, 1};
        VEC_PUSH(&out->spans, span);
    }
    out->total++;
    return true;
}

static void countdowns_from_run(const RrRoutineRun *run, const int32_t *starts, MovePreview *out)
{
    for (size_t i = 0; i < run->countdowns.n; i++) {
        const RrCountdown *c = &run->countdowns.v[i];
        if (c->steps < 2 || c->value <= 1 || c->set_tick < 1 || c->set_tick > run->total ||
            c->end_tick < c->set_tick) continue;
        bool ends_state = c->ends_routine || c->end_tick >= run->total;
        for (size_t j = 0; !ends_state && j < run->states.n; j++)
            ends_state = run->states.v[j].tick == c->end_tick;
        if (!ends_state) continue;

        int32_t end = c->end_tick < run->total ? c->end_tick : run->total;
        int32_t held = c->end_tick > run->total ? run->total : c->end_tick - 1;
        if (held < c->set_tick) held = c->set_tick;
        const RrRunTick *state = &run->ticks.v[held - 1];
        MovePreviewCountdown mark = {
            .field = c->field, .file = c->file, .set_func = c->set_func, .end_func = c->end_func,
            .value = c->value, .set_line = c->set_line, .end_line = c->end_line,
            .first_tick = starts[c->set_tick - 1], .last_tick = starts[end] - 1,
            .group = state->group, .anim = state->anim,
        };
        VEC_PUSH(&out->countdowns, mark);
    }
}

/* A run tick on the preview's clock: a call of the move goes to the first preview tick of that call (a hyper flash's
 * freeze frames follow it), a call past the move's end to the ticks after total. -1 for a tick before the move. */
static int32_t preview_tick(const RrRoutineRun *run, const int32_t *starts, const MovePreview *out, int32_t r)
{
    if (r < 1) return -1;
    if (r <= run->total) return starts[r - 1];
    return out->total + (r - run->total - 1);
}

static void shots_from_run(const RrRoutineRun *run, const int32_t *starts, MovePreview *out)
{
    int32_t last = -1;
    for (size_t i = 0; i < run->fighter_pos.n; i++) {
        const RrPosTick *p = &run->fighter_pos.v[i];
        if (p->tick < 1 || p->tick > run->total) continue; /* a hand-written tail's passes are not the move's */
        MovePreviewPos q = {starts[p->tick - 1], p->x_known, p->y_known, p->x, p->y, p->dir};
        if (out->fighter_pos.n && out->fighter_pos.v[out->fighter_pos.n - 1].tick >= q.tick) continue;
        VEC_PUSH(&out->fighter_pos, q);
    }
    for (size_t i = 0; i < run->shot_tracks.n; i++) {
        const RrShotTrack *t = &run->shot_tracks.v[i];
        MovePreviewShot s = {0};
        s.stem = t->stem;
        s.set_func = t->set_func;
        s.why = t->why;
        s.end = t->end;
        for (size_t k = 0; k < t->ticks.n; k++) {
            const RrShotTick *r = &t->ticks.v[k];
            int32_t pt = preview_tick(run, starts, out, r->tick);
            if (pt < 0 || (s.ticks.n && s.ticks.v[s.ticks.n - 1].tick >= pt)) continue;
            MovePreviewShotTick q = {pt, r->row, r->box_no, r->x_known, r->y_known, r->x, r->y, r->dir,
                                     r->scale_x_known, r->scale_y_known, r->rot_known, r->rot_ofs_known,
                                     r->scale_x, r->scale_y, r->rot, r->rot_ofs_x, r->rot_ofs_y, r->atck};
            VEC_PUSH(&s.ticks, q);
        }
        if (!s.ticks.n) {
            /* A work made and dropped inside one pass, before it was ever recorded: it was alive on its spawn
             * tick, at a place the run does not know. */
            int32_t pt = preview_tick(run, starts, out, t->spawn_tick);
            MovePreviewShotTick q = {pt < 0 ? 0 : pt, -1, -1, false, false, 0.0f, 0.0f, -1, false, false, false, false,
                                     0.0f, 0.0f, 0, 0, 0, -1};
            VEC_PUSH(&s.ticks, q);
        }
        s.first_tick = s.ticks.v[0].tick;
        s.last_tick = s.ticks.v[s.ticks.n - 1].tick;
        if (s.last_tick > last) last = s.last_tick;
        VEC_PUSH(&out->shots, s);
    }
    out->tail = last - (out->total - 1) > 0 ? last - (out->total - 1) : 0;
    if (run->dummy.enabled) {
        const RrDummy *d = &run->dummy;
        out->dummy = (MovePreviewDummy){.requested = true, .from_run = true, .placed = d->placed, .tested = d->tested,
                                        .distance = d->distance, .x = d->x, .y = d->y, .dir = d->placed ? d->dir : -1,
                                        .row = d->row, .box_no = d->box_no, .why = d->why};
    }
    for (size_t i = 0; i < run->contacts.n; i++) {
        const RrShotContact *c = &run->contacts.v[i];
        MovePreviewContact q = {preview_tick(run, starts, out, c->tick), c->track, c->attack_slot, c->attack_box,
                                c->body_slot, c->body_box, c->owner};
        if (q.tick >= 0 && c->track >= 0 && (size_t)c->track < out->shots.n) VEC_PUSH(&out->contacts, q);
    }
}

bool move_preview_from_run(const FdPlDatCharData *data, const RrRoutineRun *run,
                           int64_t freeze, MovePreview *out)
{
    *out = (MovePreview){0};
    if (!data || !run || run->total <= 0 || run->ticks.n != (size_t)run->total) return false;
    if (run->freeze_ticks.n > (size_t)(INT32_MAX - run->total)) return false;
    int32_t *starts = run->countdowns.n || run->shot_tracks.n || run->fighter_pos.n ?
        util_xcalloc(run->ticks.n + 1, sizeof *starts) : NULL;
    size_t flash = 0;
    for (size_t i = 0; i < run->ticks.n; i++) {
        if (starts) starts[i] = out->total;
        const RrRunTick *t = &run->ticks.v[i];
        if (t->tick != (int32_t)i + 1 || !append_tick(data, t, out)) goto bad;
        while (flash < run->freeze_ticks.n && run->freeze_ticks.v[flash].tick == t->tick)
            if (!append_tick(data, &run->freeze_ticks.v[flash++], out)) goto bad;
    }
    if (flash != run->freeze_ticks.n) goto bad;
    if (starts) {
        starts[run->ticks.n] = out->total;
        countdowns_from_run(run, starts, out);
        shots_from_run(run, starts, out);
        free(starts);
    }
    /* The calculator can skip an unstepped hyper flash, during which some
     * sprites actually animate. Do not invent those frames or stretch a pose
     * to fill the omitted interval. Report the separate flash duration. */
    out->separate_flash = !flash && run->uncounted.n == 1 && freeze > 0 ? freeze : 0;
    out->grav = run->grav;
    out->bee = run->bee;
    out->maximum = run->maximum;
    return true;
bad:
    free(starts);
    move_preview_free(out);
    return false;
}

static bool same_states(const RrRunStateVec *a, const RrRunStateVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const RrRunState *x = &a->v[i], *y = &b->v[i];
        if (x->tick != y->tick || x->group != y->group || x->anim != y->anim || x->first_row != y->first_row ||
            x->normal_continuation != y->normal_continuation) return false;
    }
    return true;
}

static bool same_ticks(const RrRunTickVec *a, const RrRunTickVec *b)
{
    if (a->n != b->n) return false;
    for (size_t i = 0; i < a->n; i++) {
        const RrRunTick *x = &a->v[i], *y = &b->v[i];
        if (x->tick != y->tick || x->group != y->group || x->anim != y->anim || x->row != y->row ||
            x->box_no != y->box_no) return false;
    }
    return true;
}

/* The shots run: when the ordinary run made shot tracks and does not know where the fighter stands, run the move
 * once more with the fighter at its round-start x (RrRunOpts.preview_anchor_start) and take the shots, the fighter's
 * positions and the tail from that run, only if it plays the same move (total, states, ticks and freeze ticks equal).
 * Every other field of out stays the ordinary run's.
 *
 * With dummy non-NULL the second run also has the dummy (RrRunOpts.preview_dummy), made even when the ordinary run knew
 * the fighter's x, and out also takes its contacts and dummy. True when the second run was taken. Without a dummy the
 * behaviour is exactly the one before the dummy existed. */
static bool anchor_shots_run(const FdPlDatCharData *data, const GenState *states, size_t n_states, const PyJson *routines,
                             const GenRunOpts *opts, const RrRoutineRun *run, const MovePreviewDummyRequest *dummy,
                             MovePreview *out)
{
    bool taken = false;
    out->shots_anchor = MOVE_PREVIEW_SHOTS_PLAIN;
    out->shots_anchor_why = NULL;
    if (!run->shot_tracks.n) return false;
    bool x_known = run->fighter_pos.n && run->fighter_pos.v[0].x_known;
    if (x_known) {
        out->shots_anchor_why = calc_sym("x known");
        if (!dummy) return false;
    }
    GenRunOpts o = *opts;
    o.preview_anchor_start = !x_known;
    if (dummy) {
        o.preview_dummy = true;
        o.preview_dummy_distance = dummy->distance;
    }
    RrRoutineRun second = {0};
    MovePreview tmp = {0};
    size_t log_start = code_timing_unknown_log.n;
    const char *why = NULL;
    if (!gen_build_routine_run_of(data, states, n_states, routines, &o, &second)) {
        why = "anchored run failed";
        for (size_t i = code_timing_unknown_log.n; i > log_start; i--) {
            const char *s = code_timing_unknown_log.v[i - 1].text;
            if (util_startswith(s, "run:")) { why = s; break; }
        }
    } else if (!x_known && second.start_anchor != RR_ANCHOR_SET) {
        /* The runner did not move the fighter: this run is the ordinary one. */
        out->shots_anchor_why = calc_sym(second.start_anchor == RR_ANCHOR_NO_FACING ? "no facing" :
                                         second.start_anchor == RR_ANCHOR_X_POISONED ? "x unknowable" : "x held");
    } else if (!x_known && second.shot_anim && !run->shot_anim &&
               (second.total != run->total || !same_states(&second.states, &run->states) ||
                !same_ticks(&second.ticks, &run->ticks) || !same_ticks(&second.freeze_ticks, &run->freeze_ticks))) {
        /* The anchored run followed a shot that changes the fighter's own animation (RrRoutineRun.shot_anim,
         * rr_shot_anim_of_fighter), which the ordinary run, not knowing where the fighter stands, lost: its fighter
         * kept a counter the game's shot changes (Royal Flush's shower cuts the fighter's 127-frame hold to 8 at
         * src/shl28_00.c:926-928). The round-start x is the preview's premise, so the whole preview is the anchored
         * run's: the fighter, the shots and the tail. */
        if (!move_preview_from_run(data, &second, opts->freeze, &tmp)) {
            why = "anchored preview failed";
        } else {
            move_preview_free(out);
            *out = tmp;
            tmp = (MovePreview){0};
            out->shots_anchor = MOVE_PREVIEW_SHOTS_ANCHORED;
            out->shots_anchor_why = calc_sym("a shot sets the fighter's animation");
            taken = true;
        }
    } else if (second.total != run->total) {
        why = "total differs";
    } else if (!same_states(&second.states, &run->states)) {
        why = "states differ";
    } else if (!same_ticks(&second.ticks, &run->ticks)) {
        why = "ticks differ";
    } else if (!same_ticks(&second.freeze_ticks, &run->freeze_ticks)) {
        why = "freeze ticks differ";
    } else if (!move_preview_from_run(data, &second, opts->freeze, &tmp)) {
        why = "anchored preview failed";
    } else {
        for (size_t i = 0; i < out->shots.n; i++) VEC_FREE(&out->shots.v[i].ticks);
        VEC_FREE(&out->shots);
        VEC_FREE(&out->fighter_pos);
        VEC_FREE(&out->contacts);
        out->shots = tmp.shots;
        out->fighter_pos = tmp.fighter_pos;
        out->contacts = tmp.contacts;
        out->dummy = tmp.dummy;
        out->tail = tmp.tail;
        tmp.shots.v = NULL; tmp.shots.n = tmp.shots.cap = 0;
        tmp.fighter_pos.v = NULL; tmp.fighter_pos.n = tmp.fighter_pos.cap = 0;
        tmp.contacts.v = NULL; tmp.contacts.n = tmp.contacts.cap = 0;
        if (!x_known) out->shots_anchor = MOVE_PREVIEW_SHOTS_ANCHORED;
        taken = true;
    }
    if (why) {
        out->shots_anchor = MOVE_PREVIEW_SHOTS_DIFFERS;
        out->shots_anchor_why = calc_sym(why);
    }
    move_preview_free(&tmp);
    routine_run_result_free(&second);
    /* The anchored run's diagnostics are not the move's. */
    while (code_timing_unknown_log.n > log_start) {
        CtLogLine *line = &code_timing_unknown_log.v[--code_timing_unknown_log.n];
        free(line->name);
        free(line->text);
    }
    return taken;
}

/* anchor_shots_run, with the dummy when one was asked for. A second run with the dummy that does not play the same move
 * as the ordinary run (a shot's hit changed what the fighter does) or fails is not used: the shots are then the ones a
 * preview without the dummy has (the run without it, as before), and out->dummy says why there is no contact. */
static void anchor_shots(const FdPlDatCharData *data, const GenState *states, size_t n_states, const PyJson *routines,
                         const GenRunOpts *opts, const RrRoutineRun *run, const MovePreviewDummyRequest *dummy,
                         MovePreview *out)
{
    float d = 0.0f;
    if (dummy) {
        d = isfinite(dummy->distance) ? dummy->distance : move_preview_dummy_default_distance();
        out->dummy = (MovePreviewDummy){.requested = true, .distance = d, .dir = -1, .row = -1, .box_no = -1};
        if (!run->shot_tracks.n) {
            out->dummy.why = calc_sym("the move spawns no shot");
            anchor_shots_run(data, states, n_states, routines, opts, run, NULL, out);
            return;
        }
    }
    MovePreviewDummyRequest req = {d};
    if (dummy && anchor_shots_run(data, states, n_states, routines, opts, run, &req, out)) {
        out->dummy.requested = true;
        out->dummy.from_run = true;
        return;
    }
    if (dummy) {
        char buf[200];
        const char *a = out->shots_anchor_why ? out->shots_anchor_why : "the run was not taken";
        snprintf(buf, sizeof buf, "the run with the dummy was not used: %s", a);
        out->dummy.why = calc_sym(buf);
    }
    anchor_shots_run(data, states, n_states, routines, opts, run, NULL, out);
}

const MovePreviewSpan *move_preview_at(const MovePreview *p, int64_t tick)
{
    if (!p || tick < 0 || tick >= p->total) return NULL;
    size_t lo = 0, hi = p->spans.n;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        const MovePreviewSpan *s = &p->spans.v[mid];
        if (tick < s->first_tick) hi = mid;
        else if (tick >= (int64_t)s->first_tick + s->duration) lo = mid + 1;
        else return s;
    }
    return NULL;
}

static const PyJson *get(const PyJson *r, const char *key)
{
    return r && pyjson_type(r) == PYJSON_OBJECT ? pyjson_obj_get(r, key) : NULL;
}

static GenOptionalInt number(const PyJson *r, const char *key)
{
    const PyJson *v = get(r, key);
    return v && pyjson_type(v) == PYJSON_INT ? (GenOptionalInt){true, pyjson_get_int(v)} : (GenOptionalInt){0};
}

static bool flag(const PyJson *r, const char *key)
{
    const PyJson *v = get(r, key);
    return v && pyjson_type(v) == PYJSON_BOOL && pyjson_get_bool(v);
}

/* The catalog deliberately retains last-hit timing and editing semantics.
 * Build a separate, source-derived route for display only. */
static MovePreviewStatus combo_preview(const char *repo_root, const char *source_root,
                                       const FdPlDatCharData *data, const GenRow *row,
                                       MovePreview *out, char **reason)
{
    const char *source = source_root ? source_root : repo_root;
    RrComboStep steps[6] = {0};
    GenState states[6] = {0};
    RrComboRoute route = {steps, 0};
    GenRunOpts opts = gen_build_run_opts_default();
    FdTargetComboVec combos;
    bool valid = false;
    if (!data || data->char_id != 0x12 || !row->input) goto unsupported;
    /* Clear the source parser when an editor changes staged tables. */
    frame_data_cmd_caches_clear();
    combos = frame_data_extract_target_combos(source, data->char_id, NULL);
    for (size_t i = 0; i < combos.n; i++) {
        const FdTargetCombo *c = &combos.v[i];
        if (strcmp(c->notation, row->input)) continue;
        if (!c->has_start_atck || c->steps.n < 1 || c->steps.n >= 6 ||
            (strcmp(c->starter, "4+LP") && strcmp(c->starter, "4+HP"))) break;
        route.n = c->steps.n + 1;
        steps[0] = (RrComboStep){c->start_group, c->start_anim, c->start_atck, 0};
        opts.normal_no = !strcmp(c->starter, "4+HP") ? 2 : 0;
        valid = true;
        for (size_t j = 1; j < route.n; j++) {
            const FdComboStep *s = &c->steps.v[j - 1];
            unsigned b = !strcmp(s->button, "LP") ? 0 : !strcmp(s->button, "HP") ? 1 :
                         !strcmp(s->button, "LK") ? 2 : !strcmp(s->button, "HK") ? 3 : 4;
            if (!s->has_atck_no || b > 3) { valid = false; break; }
            steps[j] = (RrComboStep){s->group, s->anim, s->atck_no, b};
        }
        break;
    }
    frame_data_target_combos_free(&combos);
    frame_data_cmd_caches_clear();
    if (!valid || !row->states.n || row->states.v[0].effect ||
        row->states.v[0].group != steps[route.n-1].group ||
        row->states.v[0].anim != steps[route.n-1].anim) goto unsupported;
    /* pl_act.c gives normal-cancel overrides priority over chain_tbl. An
     * override cannot name Hayato's extended nml_no >= 3 entries. */
    {
        NmlRuleMap rules = {0};
        SrcPatchErr err = {0};
        char *path = util_path_join(source, src_region_path(SRC_REGION_NML_CANCEL_RULES));
        bool ok = util_file_exists(path) && nml_cancels_read_rules(source, &rules, &err);
        free(path);
        const NmlRuleVec *r = nml_cancels_rules_of(&rules, data->char_id);
        if (r) for (size_t j = 0; j + 1 < route.n; j++)
            for (size_t k = 0; k < r->n; k++)
                if (r->v[k].src == (steps[j].atck & 0x7f)) ok = false;
        nml_cancels_rule_map_free(&rules);
        src_patch_err_free(&err);
        if (!ok) goto unsupported;
    }
    for (size_t j = 0; j < route.n; j++)
        states[j] = (GenState){steps[j].group, steps[j].anim, false};
    opts.preview = true;
    opts.preview_fresh_entry = true;
    opts.normal_preview = true;
    opts.normal_group = 7; /* standing punch */
    opts.normal_lever = 0x0400; /* KEY_BACK */
    opts.facing = (GenOptionalInt){true, 1};
    opts.has_held_switch = true;
    opts.preview_release_after_command = true;
    opts.preview_combo = &route;
    char *old_root = util_xstrdup(gen_build_src_root());
    gen_build_timing_clear_caches();
    gen_build_set_src_root(source);
    size_t log_start = code_timing_unknown_log.n;
    RrRoutineRun run = {0};
    bool ok = gen_build_routine_run_of(data, states, route.n, NULL, &opts, &run) &&
              move_preview_from_run(data, &run, 0, out);
    out->combo_guarded = ok;
    if (!ok && reason) {
        const char *msg = "The source did not execute the complete combo route.";
        for (size_t i = code_timing_unknown_log.n; i > log_start; i--) {
            const char *s = code_timing_unknown_log.v[i - 1].text;
            if (util_startswith(s, "run:")) { msg = s; break; }
        }
        *reason = util_xstrdup(msg);
    }
    routine_run_result_free(&run);
    gen_build_timing_clear_caches();
    gen_build_set_src_root(old_root);
    free(old_root);
    while (code_timing_unknown_log.n > log_start) {
        CtLogLine *line = &code_timing_unknown_log.v[--code_timing_unknown_log.n];
        free(line->name);
        free(line->text);
    }
    return ok ? MOVE_PREVIEW_MODELED : MOVE_PREVIEW_INTERPRETER_FAILED;
unsupported:
    if (reason) *reason = util_xstrdup("Target combo recipe lists only the final hit; a matching source route with no overriding cancel rule is required.");
    return MOVE_PREVIEW_CONTEXT_REQUIRED;
}

MovePreviewStatus move_preview_build_status(const char *repo_root, const char *source_root,
                                           const FdPlDatCharData *data, const GenRow *row,
                                           MovePreview *out, char **reason)
{
    *out = (MovePreview){0};
    if (reason) *reason = NULL;
    const PyJson *r = row ? row->recipe : NULL, *kind = get(r, "kind");
    if (kind && pyjson_type(kind) == PYJSON_STRING) {
        const char *name = pyjson_get_str(kind);
        if (!strcmp(name, "throw")) {
            return move_preview_build_extra_throw(repo_root, source_root, data, row, out, reason);
        }
        if (!strcmp(name, "combo")) {
            return combo_preview(repo_root, source_root, data, row, out, reason);
        }
    }
    const PyJson *key = get(r, "key"), *macro = get(r, "macro");
    bool kouryuu = data && data->char_id == 0x23 && kind && pyjson_type(kind) == PYJSON_STRING &&
        ((!strcmp(pyjson_get_str(kind), "spec") && key && pyjson_type(key) == PYJSON_STRING &&
          !strcmp(pyjson_get_str(key), "sp_kouryuu")) ||
         (!strcmp(pyjson_get_str(kind), "assist") && macro && pyjson_type(macro) == PYJSON_STRING &&
          !strcmp(pyjson_get_str(macro), "pl23_sp_kouryuu")));
    bool strike = data && data->char_id == 0x38 && kind && pyjson_type(kind) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind), "spec") && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(key), "sp_strike");
    if (!row || (!row->states.n && !kouryuu && !strike) || !kind || pyjson_type(kind) != PYJSON_STRING) {
        if (reason) *reason = util_xstrdup("No executable move recipe for this selection.");
        return MOVE_PREVIEW_MISSING_RECIPE;
    }
    if (!data) {
        if (reason) *reason = util_xstrdup("Character animation data is unavailable.");
        return MOVE_PREVIEW_INTERPRETER_FAILED;
    }
    GenRunOpts opts = gen_build_run_opts_default();
    opts.level = number(r, "level");
    opts.freeze = number(r, "freeze").value;
    opts.airborne = flag(r, "air");
    opts.facing = number(r, "facing");
    opts.sp_type = number(r, "sp_type");
    opts.presses = flag(r, "presses");
    opts.act_st = number(r, "act_st");
    opts.routine_2 = number(r, "routine_2");
    opts.preview = true;
    /* A row of one command of a move whose commands set a tlocal field differently (gen_build's `command_versions`, the
     * recipe's `command_sets`: Special Weapon Change's item_sel): the run holds the value that command's `_ck` routine
     * sets (routine_run_machine.c). The name points into the row's recipe, which outlives the run. */
    const PyJson *command_sets = get(r, "command_sets");
    if (command_sets && pyjson_type(command_sets) == PYJSON_OBJECT && pyjson_obj_len(command_sets) == 1 &&
        pyjson_type(pyjson_obj_val(command_sets, 0)) == PYJSON_INT) {
        opts.preview_local_name = pyjson_obj_key(command_sets, 0);
        opts.preview_local_value = pyjson_get_int(pyjson_obj_val(command_sets, 0));
    }
    /* Akuma's Zankuu Hadouken: zankuu_ck sets zk_cnt 1 for the first of a pair (s_pl1e.c:398), which the shot reads
     * (shl1e_00.c:211, the second one turns); a preview shows the first. */
    if (data->char_id == 0x1e && !opts.preview_local_name && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(key), "sp_zankuu")) {
        opts.preview_local_name = "zk_cnt";
        opts.preview_local_value = 1;
    }
    /* s_pl3a.c: the merged punch/kick Engo recipe has no unique
     * sp_type. Select the actual punch command (214+P), light strength
     * for the combined row. */
    if (data->char_id == 0x3a && !opts.airborne && key &&
        pyjson_type(key) == PYJSON_STRING) {
        const char *k = pyjson_get_str(key);
        if (!strcmp(k,"sp_engo") && !strcmp(pyjson_get_str(kind),"spec") &&
            row->input && !strcmp(row->input,"214+P")) {
            opts.sp_type = (GenOptionalInt){true,1};
            if (!opts.level.present) opts.level = (GenOptionalInt){true,0};
            opts.routine_2 = (GenOptionalInt){true,0};
            opts.preview_fresh_entry = true;
        }
    }
    /* s_pl2f.c: the non-element shuriken and motion-input rapid slash
     * are both executable before an element install. The latter also
     * has a mash command, but the ordinary 623+P route is released. */
    if (data->char_id == 0x2f && !opts.airborne &&
        key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind),"spec") &&
        (!strcmp(pyjson_get_str(key),"sp_shuriken") || !strcmp(pyjson_get_str(key),"sp_rapid"))) {
        opts.preview_fresh_entry = true;
        opts.presses = false;
    }
    /* The combined install row admits the punch command: elem_p_ck
     * enters sp_elem_k through pl2f_sp_elem_p. Select a first Toki-Rai. */
    if (data->char_id == 0x2f && !opts.airborne && key &&
        pyjson_type(key) == PYJSON_STRING && !strcmp(pyjson_get_str(key),"sp_elem_k") &&
        !strcmp(pyjson_get_str(kind),"hyper")) {
        opts.preview_fresh_entry = true;
        opts.sp_type = (GenOptionalInt){true,11};
        opts.preview_special_button = 1;
    }
    /* s_pl2a.c:lattack_ck accepts the first neutral HP+LK command. */
    if (data->char_id == 0x2a && !strcmp(pyjson_get_str(kind), "cmd") &&
        row->input && !strcmp(row->input,"HP+LK") && !opts.airborne &&
        row->states.n == 1 && !row->states.v[0].effect &&
        row->states.v[0].group == 22 && row->states.v[0].anim == 0) {
        opts.sp_type = (GenOptionalInt){true,4};
        opts.level = (GenOptionalInt){true,0};
        opts.act_st = (GenOptionalInt){true,21};
        opts.routine_2 = (GenOptionalInt){true,0};
        opts.preview_fresh_entry = true;
    }
    /* bomb_ck in s_pl2e.c and s_pl33.c accepts HP+LK with no
     * direction as strength 1 and enters the special dispatcher. */
    if ((data->char_id == 0x2e || data->char_id == 0x33) &&
        !strcmp(pyjson_get_str(kind), "cmd") && row->input &&
        !strcmp(row->input, "HP+LK") && !opts.airborne &&
        row->states.n == 1 && !row->states.v[0].effect &&
        row->states.v[0].group == 21 &&
        row->states.v[0].anim == (data->char_id == 0x2e ? 16 : 10)) {
        opts.sp_type = (GenOptionalInt){true,3};
        opts.level = (GenOptionalInt){true,1};
        opts.act_st = (GenOptionalInt){true,21};
        opts.routine_2 = (GenOptionalInt){true,0};
        opts.preview_fresh_entry = true;
    }
    /* s_pl39.c:drill_ck accepts HP+LK (sw_now_ck 0x0140) with no stick
     * direction on the ground; it enters pl39_sp_drill (1) with both
     * routine counters at zero. The command row lists only the ground
     * startup 21:8. The stick direction is chosen from drill_stick_tbl. */
    if (data->char_id == 0x39 && !strcmp(pyjson_get_str(kind), "cmd") && row->input &&
        !strcmp(row->input, "HP+LK") && !opts.airborne &&
        row->states.n == 1 && !row->states.v[0].effect &&
        row->states.v[0].group == 21 && row->states.v[0].anim == 8) {
        opts.sp_type = (GenOptionalInt){true,1};
        opts.act_st = (GenOptionalInt){true,21};
        opts.routine_2 = (GenOptionalInt){true,0};
        opts.preview_fresh_entry = true;
        opts.preview_drill_cmd = true;
    }
    /* shinkuu_ck explicitly resets both routine counters and enters
     * N_SUPER even when the static recipe's fields are absent. */
    if (data->char_id == 0x22 && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(key), "sp_shinkuu") &&
        opts.sp_type.present && opts.sp_type.value == 8 && !opts.airborne) {
        opts.routine_2 = (GenOptionalInt){true, 0};
        opts.act_st = (GenOptionalInt){true, 29};
    }
    /* Exact human command handlers in s_pl15.c:139, s_pl1f.c:202,
     * s_pl28.c:192; corresponding plXX_def.h constants. The alternate
     * assist/two-button dispatchers must not use these values. */
    if (!opts.sp_type.present && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind),"spec")) {
        const char *k = pyjson_get_str(key);
        if (data->char_id == 0x15 && !strcmp(k,"sp_daichi_catch")) opts.sp_type = (GenOptionalInt){true,0};
        if (data->char_id == 0x1f && !strcmp(k,"sp_cheer")) opts.sp_type = (GenOptionalInt){true,5};
        if (data->char_id == 0x28 && !strcmp(k,"sp_slash")) opts.sp_type = (GenOptionalInt){true,3};
    }
    /* s_pl28.c:62,168: the catalog's merged Explosion row carries no
     * sp_type; its command is 214+KK, which selects pl28_sp_explosion (10,
     * pl28_def.h:15). The forward variant (236+KK) is another command. */
    if (!opts.sp_type.present && data->char_id == 0x28 && !opts.airborne && !opts.assist_macro &&
        key && pyjson_type(key) == PYJSON_STRING && !strcmp(pyjson_get_str(key),"sp_explosion") &&
        !strcmp(pyjson_get_str(kind),"hyper") && row->input && !strcmp(row->input,"214+KK"))
        opts.sp_type = (GenOptionalInt){true,10};
    /* s_pl05.c:warp_ck and jexcalibur_ck call com_sw_set; pl_com.c:1388-1391
     * selects punch/kick and level from the accepted command bits. Only
     * use the exact catalog variant, never infer from the animation. */
    if (data->char_id == 0x05 && row->input && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind),"spec") &&
        (!strcmp(pyjson_get_str(key),"sp_warp") || !strcmp(pyjson_get_str(key),"sp_jexcalibur"))) {
        const char *button = strrchr(row->input,'+');
        if (button && (!strcmp(button,"+LP") || !strcmp(button,"+HP"))) opts.preview_special_button = 1;
        if (button && (!strcmp(button,"+LK") || !strcmp(button,"+HK"))) opts.preview_special_button = 2;
    }
    /* s_pl05.c:vajra_ck takes 214+K (com_vajra, KEY_KICK), so atck_pk is 1.
     * The combined LK/HK row gets the light strength, as Engo's does: in
     * the whiff, atck_level only caps the reappear height (zero here)
     * and gates the block jump, which needs a hit or guard, so both
     * kicks run the same path. */
    if (data->char_id == 0x05 && !opts.airborne && row->input && !strcmp(row->input,"214+K") &&
        key && pyjson_type(key) == PYJSON_STRING && !strcmp(pyjson_get_str(kind),"spec") &&
        !strcmp(pyjson_get_str(key),"sp_vajra")) {
        opts.preview_special_button = 2;
        if (!opts.level.present) opts.level = (GenOptionalInt){true,0};
    }
    if (data->char_id == 0x22) {
        /* char_22.json declares normal as the default and obj_flag as the
         * form selector. Explicitly select the requested form, including
         * the default for rows without a form qualifier. */
        const PyJson *form = get(r, "form");
        const char *name = row->form ? row->form :
            form && pyjson_type(form) == PYJSON_STRING ? pyjson_get_str(form) : NULL;
        if (!name || !*name || !strcmp(name, "normal")) opts.preview_sakura_form = 1;
        else if (!strcmp(name, "dark")) opts.preview_sakura_form = 2;
    }
    /* s_pl14.c:2117-2164, enou_atck_ck: the giant's own buttons, from the
     * installed form (enou_grow_end hands over routine_2 1, routine_3 0 via
     * enou_stand_set; the freeze and monkey timer belong to the hyper). The
     * stick is neutral and the button is a single tap (see the machine). */
    if (data->char_id == 0x14 && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind), "spec") && row->form && !strcmp(row->form, "giant") &&
        !opts.airborne && row->states.n && (!strcmp(pyjson_get_str(key), "giant_lp") ||
        !strcmp(pyjson_get_str(key), "giant_hp") || !strcmp(pyjson_get_str(key), "giant_rush"))) {
        opts.preview_giant = !strcmp(pyjson_get_str(key), "giant_lp") ? 1 :
                             !strcmp(pyjson_get_str(key), "giant_hp") ? 2 : 3;
        opts.sp_type = (GenOptionalInt){true, 7};
        opts.act_st = (GenOptionalInt){true, 29};
        opts.routine_2 = (GenOptionalInt){true, 1};
    }
    /* s_pl30.c:strike_ck (human 236+LK/HK) accepts the neutral command and
     * enters pl30_sp_atck with special 4 (pl30_sp_strike); the catalog level is
     * atck_level and routine_2 starts at zero. Scoped to the exact Omega Red
     * recipe; every other character and every other Omega row is untouched. */
    if (data->char_id == 0x30 && !opts.airborne && !opts.sp_type.present && key &&
        pyjson_type(key) == PYJSON_STRING && !strcmp(pyjson_get_str(kind), "spec") &&
        !strcmp(pyjson_get_str(key), "sp_strike") && opts.level.present &&
        (opts.level.value == 0 || opts.level.value == 1)) {
        opts.sp_type = (GenOptionalInt){true, 4};
        opts.routine_2 = (GenOptionalInt){true, 0};
    }
    /* s_pl30.c:coil_ck/jcoil_ck select the public dispatcher's 2/3
     * entries. The recipe already contains the remapped attack level. */
    if (data->char_id == 0x30 && !opts.sp_type.present && key &&
        pyjson_type(key) == PYJSON_STRING && !strcmp(pyjson_get_str(kind),"spec") &&
        opts.level.present && row->input &&
        ((!opts.airborne && !strcmp(pyjson_get_str(key),"sp_coil") &&
          ((!strcmp(row->input,"236+LP") && opts.level.value == 2) ||
           (!strcmp(row->input,"236+HP") && opts.level.value == 1))) ||
         (opts.airborne && !strcmp(pyjson_get_str(key),"sp_jcoil") &&
          ((!strcmp(row->input,"air 236+LK") && opts.level.value == 2) ||
           (!strcmp(row->input,"air 236+HK") && opts.level.value == 3))))) {
        opts.sp_type = (GenOptionalInt){true, opts.airborne ? 3 : 2};
        opts.routine_2 = (GenOptionalInt){true, 0};
        opts.preview_fresh_entry = true;
        opts.preview_coil = move_preview_coil_request; /* move_preview_coil.c; NULL for the whiff row */
        /* The capture's air rows start on the neutral jump's first airborne
           tick (the whiff row reaches the same scenario by the retry below). */
        if (opts.preview_coil) opts.preview_jump = opts.airborne;
    }
    opts.preview_kouryuu = kouryuu && !row->states.n;
    opts.preview_strike = strike && !row->states.n;
    if (opts.preview_kouryuu || opts.preview_strike) opts.preview_fresh_entry = true;
    if (opts.preview_strike) opts.level = (GenOptionalInt){true, 0};
    /* Hyper Grav (special) is previewed as the HK version, atck_level 1 (src/pl_act.c:216-217: LK 0, HK 1;
     * src/shl2c_03.c:135: magnets fly at 900 instead of 400), so the preview shows the real capture at round-opening
     * separation. This is a scenario input of the preview only, scoped to Magneto's sp_grav: the recipe, the frame
     * data, the measured timings and the strict pages keep the catalog's own level. The LK path (400, a miss at
     * this separation) stays reachable as the tested alternate (the routine_run options with level 0). */
    if (data->char_id == 0x2c && !opts.airborne && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind), "spec") && !strcmp(pyjson_get_str(key), "sp_grav"))
        opts.level = (GenOptionalInt){true, 1};
    /* Killer Bee Assault is previewed from the round opening against a living Ryu (routine_run_bee.c), so the run
     * needs the fresh entry's known positions. Scoped to Cammy's ground sp_killerbee. */
    if (data->char_id == 0x24 && !opts.airborne && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind), "hyper") && !strcmp(pyjson_get_str(key), "sp_killerbee"))
        opts.preview_fresh_entry = true;
    if (!strcmp(pyjson_get_str(kind), "assist")) {
        GenOptionalInt personal = number(r, "personal");
        if (!macro || pyjson_type(macro) != PYJSON_STRING || !personal.present || personal.value < 0 || personal.value > 2) {
            if (reason) *reason = util_xstrdup("No executable assist selection recipe.");
            return MOVE_PREVIEW_MISSING_RECIPE;
        }
        opts.assist_macro = pyjson_get_str(macro);
        opts.assist_personal = (int)personal.value;
        if (data->char_id == 0x2c && opts.assist_personal == 1 &&
            !strcmp(opts.assist_macro,"pl2c_sp_grav"))
            opts.preview_fresh_entry = true;
        if (data->char_id == 0x11 && !strcmp(opts.assist_macro,"pl11_sp_heal") && opts.assist_personal == 0)
            opts.preview_fresh_entry = true;
        if (data->char_id == 0x30 && !strcmp(opts.assist_macro,"pl30_sp_coil") && opts.assist_personal == 0) {
            opts.preview_fresh_entry = true;
            opts.preview_coil = move_preview_coil_request; /* move_preview_coil.c; NULL for the whiff row */
        }
        if (data->char_id == 0x2f &&
            ((!strcmp(opts.assist_macro,"pl2f_sp_rapid") && opts.assist_personal == 0) ||
             (!strcmp(opts.assist_macro,"pl2f_sp_shuriken") && opts.assist_personal == 1)))
            opts.preview_fresh_entry = true;
    }
    if (data->char_id == 0x05 && row->move_id && !strcmp(pyjson_get_str(kind), "followup")) {
        if (!strcmp(row->move_id, "sp_kabe>wall_punch")) opts.preview_wall_action = 3;
        else if (!strcmp(row->move_id, "sp_kabe>wall_kick_lk") ||
                 !strcmp(row->move_id, "sp_kabe>wall_kick_hk")) opts.preview_wall_action = 4;
        else if (!strcmp(row->move_id, "sp_kabe>wall_slide_kick")) opts.preview_wall_action = 6;
        else if (!strcmp(row->move_id, "sp_kabe>wall_dash")) opts.preview_wall_action = 5;
        else if (!strcmp(row->move_id, "sp_kabe>wall_release")) opts.preview_wall_action = 7;
        else if (!strcmp(row->move_id, "sp_kabe>wall_climb")) opts.preview_wall_action = 1;
    }
    const PyJson *normal = get(r, "nml");
    if (normal && pyjson_type(normal) == PYJSON_ARRAY && pyjson_arr_len(normal) == 3 &&
        pyjson_type(pyjson_arr_get(normal, 0)) == PYJSON_INT &&
        pyjson_type(pyjson_arr_get(normal, 1)) == PYJSON_INT &&
        pyjson_type(pyjson_arr_get(normal, 2)) == PYJSON_INT) {
        opts.normal_preview = true;
        opts.normal_group = pyjson_get_int(pyjson_arr_get(normal, 0));
        opts.normal_no = pyjson_get_int(pyjson_arr_get(normal, 1));
        opts.normal_lever = pyjson_get_int(pyjson_arr_get(normal, 2));
    }
    if (!opts.facing.present) opts.facing = (GenOptionalInt){true, 1};
    opts.has_held_switch = true;
    if (opts.preview_wall_action) {
        opts.airborne = true;
        opts.presses = false;
        opts.level = (GenOptionalInt){true, !strcmp(row->move_id, "sp_kabe>wall_kick_hk")};
        /* The climb has no fixed animation length. Hold UP until the
         * source's cling timer expires; this is one labeled route, not an
         * assumed arbitrary duration or a claim about the DOWN route. */
        if (opts.preview_wall_action == 1) opts.held_switch = 0x2000;
    }
    /* A fresh preview must not reuse cached source text after timer edits or
     * Save. The generator uses these caches on the UI thread too. Restore its
     * root after the preview, keeping calc_root on the real engine sources. */
    char *old_root = util_xstrdup(gen_build_src_root());
    gen_build_timing_clear_caches();
    gen_build_set_src_root(source_root ? source_root : repo_root);
    /* These command-grab hypers have a genuine normal hyper flash
     * in shungoku_wait / apple_init. The strict catalog has no flash
     * timing for these rows. Read the engine timer rather than borrowing
     * a duration from another move or editing generated page metadata. */
    if (!opts.freeze && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(kind),"hyper") &&
        (((data->char_id == 0x1e || data->char_id == 0x22) && !strcmp(pyjson_get_str(key),"sp_shungoku")) ||
         (data->char_id == 0x1f && !strcmp(pyjson_get_str(key),"sp_apple")))) {
        int64_t freeze = 0;
        if (gen_build_super_freeze_ticks(gen_build_src_root(),&freeze,NULL)) opts.freeze = freeze;
    }
    size_t log_start = code_timing_unknown_log.n;
    RrRoutineRun run = {0};
    GenRunOpts initial_opts = opts;
    bool continuation_retry = false;
retry_scenarios:
    opts = initial_opts;
    opts.preview_normal_continuations = continuation_retry;
    bool ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
    /* A released-input path may depend on an unknown rival position. Try a
     * documented forward-held path rather than pretending to know that state. */
    bool forward = false;
    /* The coil capture (move_preview_coil.c) is one explicit scenario: its
       input is the scenario's own, so no held-input or other retry. */
    if (opts.preview_coil) {
        if (ok) {
            ok = move_preview_from_run(data, &run, opts.freeze, out);
            out->neutral_jump = ok && opts.preview_jump;
            out->fresh_entry = ok && opts.preview_fresh_entry;
            out->assist_attack = ok && opts.assist_macro;
        }
        goto coil_done;
    }
    if (!ok && !opts.preview_wall_action && !opts.assist_macro) {
        routine_run_result_free(&run);
        run = (RrRoutineRun){0};
        opts.held_switch = 0x0800;
        forward = true;
        ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
    }
    /* Keep already established paths. If an airborne recipe needs a height,
     * try the explicit first-airborne-tick scenario from chrmove.c. */
    bool neutral_jump = false;
    if (!ok && opts.airborne && !opts.preview_wall_action && !opts.assist_macro) {
        opts.preview_jump = true;
        neutral_jump = true;
        for (int attempt = 0; attempt < 2 && !ok; attempt++) {
            routine_run_result_free(&run);
            run = (RrRoutineRun){0};
            forward = attempt != 0;
            opts.held_switch = forward ? 0x0800 : 0;
            ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
        }
    }
    /* An air special or air hyper (the user's ruling, 2026-12-03: "jump's peak") is previewed as a neutral normal jump
     * from the round-start place, the fight camera started as for a ground move, and the move's command on the jump's
     * top frame (RR_PREVIEW_JUMP_PEAK, rrf_preview_jump_to_peak). It replaces only the plain airborne run and the
     * generic first-airborne-tick jump above: a row that needed none of those keeps its own scenario below. The same
     * held input is tried first; a row whose peak run fails keeps the run above. The air Coil's whiff row keeps the
     * coil's scenario (its capture rows start on the first airborne tick, see above). */
    bool peak_jump = false;
    if (ok && opts.airborne && !opts.normal_preview && !opts.assist_macro && !opts.preview_wall_action &&
        (!strcmp(pyjson_get_str(kind), "spec") || !strcmp(pyjson_get_str(kind), "hyper")) &&
        !(data->char_id == 0x30 && key && pyjson_type(key) == PYJSON_STRING &&
          !strcmp(pyjson_get_str(key), "sp_jcoil"))) {
        GenRunOpts peak_opts = opts;
        RrRoutineRun peak = {0};
        peak_opts.preview_jump = true;
        peak_opts.preview_jump_direction = RR_PREVIEW_JUMP_PEAK;
        bool peak_ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &peak_opts, &peak);
        if (!peak_ok && !forward) {
            routine_run_result_free(&peak);
            peak = (RrRoutineRun){0};
            peak_opts.held_switch = 0x0800;
            peak_ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &peak_opts, &peak);
            if (peak_ok) forward = true;
        }
        if (peak_ok) {
            routine_run_result_free(&run);
            run = peak;
            opts = peak_opts;
            peak_jump = true;
            neutral_jump = false;
        } else routine_run_result_free(&peak);
    }
    bool needs_range = false;
    for (size_t i = log_start; !ok && opts.normal_preview && i < code_timing_unknown_log.n; i++)
        if (strstr(code_timing_unknown_log.v[i].text, "pl_far_ck requires an explicit normal-entry range scenario"))
            needs_range = true;
    if (needs_range) {
        for (unsigned range = 1; range <= 2 && !ok; range++) {
            opts.preview_range = range;
            for (int jump = 0; jump <= (int)opts.airborne && !ok; jump++) {
                opts.preview_jump = jump != 0;
                neutral_jump = opts.preview_jump;
                for (int attempt = 0; attempt < 2 && !ok; attempt++) {
                    routine_run_result_free(&run);
                    run = (RrRoutineRun){0};
                    forward = attempt != 0;
                    opts.held_switch = forward ? 0x0800 : 0;
                    ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
                }
            }
        }
    }
    /* Preserve all established scenarios first. A fresh-round nonflight
     * entry is a separate, explicitly labeled path, not a global default. */
    if (!ok && !opts.preview_wall_action && !opts.assist_macro &&
        strcmp(pyjson_get_str(kind), "followup") && (!opts.routine_2.present || !opts.routine_2.value)) {
        opts.preview_fresh_entry = true;
        opts.preview_jump = opts.airborne;
        neutral_jump = opts.preview_jump;
        for (unsigned range = 0; range <= (needs_range ? 2u : 0u) && !ok; range++) {
            opts.preview_range = range;
            for (int attempt = 0; attempt < 2 && !ok; attempt++) {
                routine_run_result_free(&run);
                run = (RrRoutineRun){0};
                forward = attempt != 0;
                opts.held_switch = forward ? 0x0800 : 0;
                ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
            }
        }
    }
    bool needs_release = false;
    for (size_t i = log_start; !ok && i < code_timing_unknown_log.n; i++) {
        const char *msg = code_timing_unknown_log.v[i].text;
        if (strstr(msg, "while the job's input presses buttons") ||
            strstr(msg, "while the command's press is down") ||
            (data->char_id == 0x25 && key && pyjson_type(key) == PYJSON_STRING &&
             !strcmp(pyjson_get_str(key), "sp_inferno") &&
             strstr(msg, "inferno_move:") && strstr(msg, "lever &"))) needs_release = true;
    }
    /* pl_sub.c:781-785: a button released on the tick following the
     * activation has neither a held bit nor a new press edge. Do not
     * guess the original activation edge on tick one. No new presses,
     * no held direction, and no repeated mash/release durations invented. */
    if (!ok && needs_release && !opts.assist_macro && !opts.preview_wall_action &&
        strcmp(pyjson_get_str(kind), "followup") && (!opts.routine_2.present || !opts.routine_2.value)) {
        opts.preview_release_after_command = true;
        opts.held_switch = 0;
        forward = false;
        for (int fresh = 0; fresh <= 1 && !ok; fresh++) {
            opts.preview_fresh_entry = fresh || opts.preview_kouryuu || opts.preview_strike;
            for (unsigned range = 0; range <= (needs_range ? 2u : 0u) && !ok; range++) {
                opts.preview_range = range;
                for (int jump = 0; jump <= (int)opts.airborne && !ok; jump++) {
                    routine_run_result_free(&run);
                    run = (RrRoutineRun){0};
                    opts.preview_jump = jump != 0;
                    neutral_jump = opts.preview_jump;
                    ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
                }
            }
        }
    }
    /* The two split directional-jump animation sets are selected by
     * jump_dir in the source, not by held input after neutral takeoff.
     * Try the actual directional takeoff table only after all previous
     * scenarios fail, so existing established paths stay preferred. */
    if (!ok && opts.normal_preview && opts.airborne && !opts.preview_wall_action &&
        !opts.assist_macro && (data->char_id == 0x20 || data->char_id == 0x24)) {
        opts = initial_opts;
        opts.preview_normal_continuations = continuation_retry;
        opts.preview_jump = true;
        opts.preview_fresh_entry = true;
        neutral_jump = false;
        forward = false;
        opts.held_switch = 0;
        for (unsigned direction = 1; direction <= 2 && !ok; direction++) {
            routine_run_result_free(&run);
            run = (RrRoutineRun){0};
            opts.preview_jump_direction = direction;
            ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
        }
    }
    /* These down-kick command variants select a different animation only
     * above a source-defined height. Try the earliest eligible neutral
     * jump tick, not an arbitrary airborne coordinate. */
    if (!ok && initial_opts.normal_preview && initial_opts.airborne &&
        initial_opts.normal_no == 2 && initial_opts.normal_group == 12 &&
        (initial_opts.normal_lever & 0x1000) && !initial_opts.assist_macro) {
        float height = 0;
        switch (data->char_id) {
        case 0x07: case 0x39: height = 240.0f; break; /* s_pl07.c:621, s_pl39.c:572 */
        case 0x36: height = 80.0f * 2.142857f; break; /* s_pl36.c:361 */
        case 0x2d: height = 88.0f * 2.142857f; break; /* s_pl2d.c:626 */
        case 0x2e: case 0x33: case 0x37: height = 64.0f * 2.142857f; break;
        }
        if (height > 0) {
            opts = initial_opts;
            opts.preview_normal_continuations = continuation_retry;
            opts.preview_jump = true;
            opts.preview_fresh_entry = true;
            opts.preview_jump_min_height = height;
            neutral_jump = true;
            forward = false;
            routine_run_result_free(&run);
            run = (RrRoutineRun){0};
            ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
        }
    }
    bool corner_excalibur = data->char_id == 0x05 && initial_opts.airborne &&
        !initial_opts.assist_macro && key && pyjson_type(key) == PYJSON_STRING &&
        !strcmp(pyjson_get_str(key), "sp_jexcalibur");
    bool corner_powerbomb_assist = data->char_id == 0x01 && !initial_opts.airborne &&
        initial_opts.assist_macro && !strcmp(initial_opts.assist_macro, "pl01_sp_powerbomb");
    bool corner_dive = data->char_id == 0x0f && initial_opts.airborne &&
        initial_opts.normal_preview && initial_opts.normal_group == 12 &&
        initial_opts.normal_no == 2;
    bool corner_assist = initial_opts.assist_macro &&
        ((data->char_id == 0x07 && (!strcmp(initial_opts.assist_macro, "pl07_sp_barrage") ||
                                  !strcmp(initial_opts.assist_macro, "pl07_sp_drill"))) ||
         (data->char_id == 0x16 && !strcmp(initial_opts.assist_macro, "pl16_sp_ricochet")) ||
         (data->char_id == 0x32 && !strcmp(initial_opts.assist_macro, "pl32_sp_tackle")) ||
         (data->char_id == 0x37 && !strcmp(initial_opts.assist_macro, "pl37_sp_typhoon")) ||
         (data->char_id == 0x0e && !strcmp(initial_opts.assist_macro, "pl0e_sp_rush")) ||
         (data->char_id == 0x0b && !strcmp(initial_opts.assist_macro, "pl0b_sp_slash")) ||
         (data->char_id == 0x0c && !strcmp(initial_opts.assist_macro, "pl0c_sp_swing")) ||
         (data->char_id == 0x3a && !strcmp(initial_opts.assist_macro, "pl3a_sp_engo")) ||
         (data->char_id == 0x34 && initial_opts.assist_personal == 0 &&
          !strcmp(initial_opts.assist_macro, "pl34_sp_rocket")) ||
         (data->char_id == 0x2d && initial_opts.assist_personal == 1 &&
          !strcmp(initial_opts.assist_macro, "pl2d_sp_smash")) ||
         (data->char_id == 0x30 && !strcmp(initial_opts.assist_macro, "pl30_sp_strike")));
    bool corner_drill_cmd = data->char_id == 0x39 && initial_opts.preview_drill_cmd &&
        !initial_opts.airborne && !initial_opts.assist_macro;
    if (!ok && (corner_drill_cmd || corner_excalibur || corner_powerbomb_assist || corner_dive || corner_assist ||
        (!initial_opts.airborne && !initial_opts.assist_macro &&
        key && pyjson_type(key) == PYJSON_STRING &&
        ((data->char_id == 0x01 &&
          (!strcmp(pyjson_get_str(key), "sp_powerbomb") ||
           !strcmp(pyjson_get_str(key), "sp_powerbomb@mecha") ||
           !strcmp(pyjson_get_str(key), "sp_fab"))) ||
         (data->char_id == 0x07 &&
          (!strcmp(pyjson_get_str(key), "sp_weapon_x") ||
           !strcmp(pyjson_get_str(key), "sp_barrage") ||
           !strcmp(pyjson_get_str(key), "sp_barrage_x"))) ||
         (data->char_id == 0x39 &&
          (!strcmp(pyjson_get_str(key), "sp_weapon_x") ||
           !strcmp(pyjson_get_str(key), "sp_berserker") ||
           !strcmp(pyjson_get_str(key), "sp_berserker_x"))) ||
         (data->char_id == 0x0a && !strcmp(pyjson_get_str(key), "sp_shungoku")) ||
         (data->char_id == 0x1e &&
          (!strcmp(pyjson_get_str(key), "sp_ashura") ||
           !strcmp(pyjson_get_str(key), "sp_ashura_b") ||
           !strcmp(pyjson_get_str(key), "sp_shungoku"))) ||
         (data->char_id == 0x22 &&
          (!strcmp(pyjson_get_str(key), "sp_ashura_f") ||
           !strcmp(pyjson_get_str(key), "sp_shungoku"))) ||
         (data->char_id == 0x16 && !strcmp(pyjson_get_str(key), "sp_ricochet")) ||
         (data->char_id == 0x06 && !strcmp(pyjson_get_str(key), "sp_super")) ||
         (data->char_id == 0x05 && !strcmp(pyjson_get_str(key), "sp_kabe")) ||
         (data->char_id == 0x04 && !strcmp(pyjson_get_str(key), "sp_illusion")) ||
         (data->char_id == 0x0e && (!strcmp(pyjson_get_str(key), "sp_rush") ||
                                    !strcmp(pyjson_get_str(key), "sp_bite"))) ||
         (data->char_id == 0x0b && (!strcmp(pyjson_get_str(key), "sp_slash") ||
                                  !strcmp(pyjson_get_str(key), "sp_cartwheel"))) ||
         (data->char_id == 0x0c && (!strcmp(pyjson_get_str(key), "sp_swing") ||
                                   !strcmp(pyjson_get_str(key), "sp_maximum"))) ||
         (data->char_id == 0x11 && (!strcmp(pyjson_get_str(key), "sp_cerberus") ||
                                   !strcmp(pyjson_get_str(key), "sp_crow"))) ||
         (data->char_id == 0x3a && !strcmp(pyjson_get_str(key), "sp_engo")) ||
         (data->char_id == 0x3a && !strcmp(pyjson_get_str(key), "sp_king")) ||
         (data->char_id == 0x3a && initial_opts.sp_type.present && initial_opts.sp_type.value == 3) ||
         (data->char_id == 0x2d && !strcmp(pyjson_get_str(key), "sp_smash")) ||
         (data->char_id == 0x2b && !strcmp(pyjson_get_str(key), "sp_hbirdie")) ||
         (data->char_id == 0x28 && (!strcmp(pyjson_get_str(key), "sp_strike") ||
                                   !strcmp(pyjson_get_str(key), "sp_escape"))) ||
         (data->char_id == 0x28 && !strcmp(pyjson_get_str(key), "sp_explosion") &&
          initial_opts.sp_type.present && initial_opts.sp_type.value == 10) ||
         (data->char_id == 0x30 && !strcmp(pyjson_get_str(key), "sp_strike")) ||
         (data->char_id == 0x13 && !strcmp(pyjson_get_str(key), "sp_magie")) ||
         (data->char_id == 0x17 && !strcmp(pyjson_get_str(key), "sp_crackdown")) ||
         (data->char_id == 0x17 && !strcmp(pyjson_get_str(key), "sp_timeflip") &&
          initial_opts.sp_type.present && initial_opts.sp_type.value == 1) ||
         (data->char_id == 0x24 && !strcmp(pyjson_get_str(key), "sp_hooligan")) ||
         (data->char_id == 0x14 && (!strcmp(pyjson_get_str(key), "sp_pow") ||
                                    !strcmp(pyjson_get_str(key), "sp_tenchi") ||
                                    !strcmp(pyjson_get_str(key), "sp_wall"))) ||
         (data->char_id == 0x0f && !strcmp(pyjson_get_str(key), "sp_cage")) ||
         (data->char_id == 0x15 && !strcmp(pyjson_get_str(key), "sp_okite")) ||
         (data->char_id == 0x20 && !strcmp(pyjson_get_str(key), "sp_help")) ||
         (data->char_id == 0x34 && !strcmp(pyjson_get_str(key), "sp_rocket") &&
          initial_opts.level.present && (initial_opts.level.value == 0 || initial_opts.level.value == 1)) ||
         (data->char_id == 0x26 && (!strcmp(pyjson_get_str(key), "sp_explosion") ||
                                  !strcmp(pyjson_get_str(key), "sp_head") ||
                                  !strcmp(pyjson_get_str(key), "sp_crusher") ||
                                  !strcmp(pyjson_get_str(key), "sp_skull") ||
                                  !strcmp(pyjson_get_str(key), "sp_warp"))) ||
         (data->char_id == 0x31 && !strcmp(pyjson_get_str(key), "sp_tele")) ||
         (data->char_id == 0x29 && !strcmp(pyjson_get_str(key), "sp_headcrush")) ||
         (data->char_id == 0x32 && !strcmp(pyjson_get_str(key), "sp_tackle")) ||
         (data->char_id == 0x37 && !strcmp(pyjson_get_str(key), "sp_typhoon")))))) {
        opts = initial_opts;
        opts.preview_fresh_entry = true;
        opts.preview_corner_whiff = true;
        if (rr_maximum_up_alternate && data->char_id == 0x0c && key && pyjson_type(key) == PYJSON_STRING &&
            !strcmp(pyjson_get_str(key), "sp_maximum")) {
            opts.has_held_switch = true;
            opts.held_switch = 0x2000;
        }
        opts.preview_zangief_mecha = data->char_id == 0x01 && !corner_powerbomb_assist &&
            !strcmp(pyjson_get_str(key), "sp_powerbomb@mecha");
        opts.preview_jump = corner_excalibur || corner_dive;
        if (corner_dive && initial_opts.normal_lever & 0x1000)
            opts.preview_jump_min_height = 64.0f * 2.142857f; /* s_pl0f.c:540 */
        /* Shin Akuma's Ashura accepts two punches or two kicks
         * (s_pl22.c:304-330), Akuma's LK+HP or LP+HK (s_pl1e.c:ashura_take,
         * atck_pk 0 for LK+HP, 1 for LP+HK). com_sw_set selects the pair
         * and the heavy bit; neither catalog's LP/LK version label is a
         * single press. */
        if ((data->char_id == 0x1e || data->char_id == 0x22) && row->input) {
            const char *pair = strrchr(row->input, '+');
            size_t in_len = strlen(row->input);
            bool akuma_pair = data->char_id == 0x1e && in_len > 6 &&
                (!strcmp(row->input + in_len - 6, "+LK+HP") || !strcmp(row->input + in_len - 6, "+LP+HK"));
            if (akuma_pair || (pair && (!strcmp(pair, "+PP") || !strcmp(pair, "+KK")))) {
                opts.preview_special_button = akuma_pair ? (!strcmp(row->input + in_len - 6, "+LK+HP") ? 1 : 2)
                                                         : !strcmp(pair, "+PP") ? 1 : 2;
                opts.level = (GenOptionalInt){true, 1};
                /* s_pl22.c:304-315 selects pl22_sp_ashura_f (16). */
                if (data->char_id == 0x22)
                    opts.sp_type = (GenOptionalInt){true, 16};
            }
        }
        forward = false;
        neutral_jump = opts.preview_jump;
        for (int release = 0; release <= 1 && !ok; release++) {
            routine_run_result_free(&run);
            run = (RrRoutineRun){0};
            opts.preview_release_after_command = release != 0;
            ok = gen_build_routine_run_of(data, row->states.v, row->states.n, row->routines, &opts, &run);
        }
    }
    if (!ok && opts.normal_preview && !continuation_retry &&
        data->char_id != 0x18 && data->char_id != 0x19 && data->char_id != 0x1a) {
        for (size_t i = log_start; i < code_timing_unknown_log.n; i++) {
            if (strstr(code_timing_unknown_log.v[i].text, "which the row does not list")) {
                continuation_retry = true;
                routine_run_result_free(&run);
                run = (RrRoutineRun){0};
                goto retry_scenarios;
            }
        }
    }
    if (ok) {
        ok = move_preview_from_run(data, &run, opts.freeze, out);
        if (ok) anchor_shots(data, row->states.v, row->states.n, row->routines, &opts, &run, move_preview_dummy_request, out);
        out->forward = ok && forward;
        out->neutral_jump = ok && neutral_jump;
        out->peak_jump = ok && peak_jump;
        out->high_jump = ok && opts.preview_jump_min_height > 0;
        out->directional_jump = ok && !peak_jump ? opts.preview_jump_direction : 0;
        out->entry_range = ok ? opts.preview_range : 0;
        out->wall_punch = ok && opts.preview_wall_action == 3;
        out->wall_action = ok ? opts.preview_wall_action : 0;
        /* Maximum Spider's connecting route runs at round-opening positions, not at the stage end. */
        out->corner_whiff = ok && opts.preview_corner_whiff && !out->maximum.present;
        out->lunch_hover = out->corner_whiff && data->char_id==0x3a && opts.sp_type.present && opts.sp_type.value==3 && !opts.assist_macro;
        out->assist_attack = ok && opts.assist_macro;
        out->fresh_entry = ok && opts.preview_fresh_entry;
        out->strike_lk = ok && opts.preview_strike;
        out->immediate_release = ok && opts.preview_release_after_command;
        out->sakura_form = ok ? opts.preview_sakura_form : 0;
        out->zangief_mecha = ok && opts.preview_zangief_mecha;
    }
coil_done:
    if (!ok && reason) {
        const char *msg = "The routine model could not determine a complete animation path.";
        for (size_t i = code_timing_unknown_log.n; i > log_start; i--) {
            const char *s = code_timing_unknown_log.v[i - 1].text;
            if (util_startswith(s, "run:")) { msg = s; break; }
        }
        *reason = util_xstrdup(msg);
    }
    routine_run_result_free(&run);
    gen_build_timing_clear_caches();
    gen_build_set_src_root(old_root);
    free(old_root);
    /* Do not accumulate effect-model diagnostics from repeated previews. */
    while (code_timing_unknown_log.n > log_start) {
        CtLogLine *line = &code_timing_unknown_log.v[--code_timing_unknown_log.n];
        free(line->name);
        free(line->text);
    }
    return ok ? MOVE_PREVIEW_MODELED : MOVE_PREVIEW_INTERPRETER_FAILED;
}

bool move_preview_build(const char *repo_root, const char *source_root,
                        const FdPlDatCharData *data, const GenRow *row,
                        MovePreview *out, char **reason)
{
    return move_preview_build_status(repo_root, source_root, data, row, out, reason) == MOVE_PREVIEW_MODELED;
}

MovePreviewStatus move_preview_build_editor_status(const char *repo_root, const char *source_root,
                                                  const FdPlDatCharData *data, const EdMove *move,
                                                  MovePreview *out, char **reason)
{
    if (!move || !move->assist)
        return move_preview_build_status(repo_root, source_root, data, move ? move->row : NULL, out, reason);
    const FdAssistInfo *info = &move->assist->info;
    int personal = -1;
    for (int i = 0; i < 3; i++) if (info->slot && !strcmp(info->slot, frame_data_assist_names[i])) personal = i;
    GenRow row = gen_row_new("Assists", move->label, move->input);
    pyjson_obj_set(row.recipe, "kind", pyjson_new_cstr("assist"));
    pyjson_obj_set(row.recipe, "personal", pyjson_new_int(personal));
    if (info->macro) pyjson_obj_set(row.recipe, "macro", pyjson_new_cstr(info->macro));
    if (info->has_level) pyjson_obj_set(row.recipe, "level", pyjson_new_int(info->level));
    if (move->form) row.form = util_xstrdup(move->form);
    for (size_t i = 0; i < move->states.n; i++) VEC_PUSH(&row.states, move->states.v[i]);
    MovePreviewStatus result = move_preview_build_status(repo_root, source_root, data, &row, out, reason);
    gen_row_free(&row);
    return result;
}

MovePreviewStatus move_preview_build_editor_status_dummy(const char *repo_root, const char *source_root,
                                                        const FdPlDatCharData *data, const EdMove *move, float distance,
                                                        MovePreview *out, char **reason)
{
    MovePreviewDummyRequest req = {isfinite(distance) ? distance : move_preview_dummy_default_distance()};
    const MovePreviewDummyRequest *old = move_preview_dummy_request;
    move_preview_dummy_request = &req;
    MovePreviewStatus st = move_preview_build_editor_status(repo_root, source_root, data, move, out, reason);
    move_preview_dummy_request = old;
    if (st == MOVE_PREVIEW_MODELED && !out->dummy.requested) {
        /* A preview path that takes no dummy (throws, combos, the coil, ...). */
        out->dummy = (MovePreviewDummy){.requested = true, .distance = req.distance, .dir = -1, .row = -1, .box_no = -1,
                                        .why = calc_sym("this move's preview path takes no dummy")};
    }
    return st;
}
