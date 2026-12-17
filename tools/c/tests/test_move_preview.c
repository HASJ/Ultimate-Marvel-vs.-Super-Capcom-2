#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "fixtures/src_pin.h"
#include "src_stage.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void suite_move_preview(void);

typedef struct {
    bool loaded_cd;
    bool loaded_moves;
    CharSourceData cd;
    McCatalog *cat;
    EdMoves moves;
} MpCharCache;

static MpCharCache mp_cache[0x40];

static const MpCharCache *mp_cache_cd(int id)
{
    MpCharCache *c;
    char *err = NULL;
    bool loaded;
    if (id < 0 || id >= 0x40) {
        CHECK(false);
        return NULL;
    }
    c = &mp_cache[id];
    if (c->loaded_cd) return c;
    loaded = c_data_load_character(test_root(), id, &c->cd, &err);
    CHECK(loaded);
    free(err);
    if (!loaded) return NULL;
    c->loaded_cd = true;
    return c;
}

static const MpCharCache *mp_cache_moves(int id)
{
    MpCharCache *c = (MpCharCache *)mp_cache_cd(id);
    char *err = NULL;
    char *od;
    bool built;
    if (!c) return NULL;
    if (c->loaded_moves) return c;
    od = move_catalog_override_dir(test_root());
    c->cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
    free(od);
    CHECK(c->cat != NULL);
    free(err);
    err = NULL;
    if (!c->cat) return NULL;
    built = editor_data_build_editor_moves(test_root(), id, &c->cd, c->cat, NULL, NULL, &c->moves, &err);
    CHECK(built);
    free(err);
    if (!built) {
        editor_data_moves_free(&c->moves);
        move_catalog_catalog_free(c->cat);
        c->cat = NULL;
        return NULL;
    }
    c->loaded_moves = true;
    return c;
}

static void mp_cache_free(void)
{
    for (int i = 0; i < 0x40; i++) {
        MpCharCache *c = &mp_cache[i];
        if (c->loaded_moves) {
            editor_data_moves_free(&c->moves);
            if (c->cat) move_catalog_catalog_free(c->cat);
        }
        if (c->loaded_cd) c_data_free(&c->cd);
        memset(c, 0, sizeof *c);
    }
}

static void test_spans(void)
{
    FdPlDatCharData data = {0};
    CGFrame f = {0};
    f.spr = 123;
    VEC_PUSH(&data.rows, f);
    VEC_PUSH(&data.rows, f); /* same sprite but a distinct editable row */
    RrRoutineRun run = {0};
    run.total = 5;
    const RrRunTick ticks[] = {{1,22,0,0,0},{2,22,0,0,0},{3,22,0,1,0},
                              {4,22,0,0,0},{5,22,1,0,0}};
    for (size_t i = 0; i < sizeof ticks / sizeof ticks[0]; i++) VEC_PUSH(&run.ticks, ticks[i]);
    RrRunTick hold = {2,22,0,0,0};
    VEC_PUSH(&run.freeze_ticks, hold);
    VEC_PUSH(&run.freeze_ticks, hold);
    RrCountdown timer = {.field = "timer0", .value = 4, .steps = 2, .set_tick = 1, .end_tick = 2,
                         .ends_routine = true};
    VEC_PUSH(&run.countdowns, timer);
    timer.field = "timer1";
    timer.ends_routine = false;
    VEC_PUSH(&run.countdowns, timer);
    timer.field = "timer2";
    timer.set_tick = 3;
    timer.end_tick = 6; /* exit call just beyond the displayed run */
    VEC_PUSH(&run.countdowns, timer);
    MovePreview p = {0};
    CHECK(move_preview_from_run(&data, &run, 2, &p));
    CHECK_INT_EQ(p.total, 7);
    CHECK_INT_EQ(p.spans.n, 4);
    CHECK_INT_EQ(p.countdowns.n, 2);
    if (p.countdowns.n == 2) {
        const MovePreviewCountdown *first = &p.countdowns.v[0], *last = &p.countdowns.v[1];
        CHECK_STR_EQ(first->field, "timer0");
        CHECK_INT_EQ(first->first_tick, 0);
        CHECK_INT_EQ(first->last_tick, 3);
        CHECK_INT_EQ(first->group, 22);
        CHECK_INT_EQ(first->anim, 0);
        CHECK_STR_EQ(last->field, "timer2");
        CHECK_INT_EQ(last->first_tick, 4);
        CHECK_INT_EQ(last->last_tick, 6);
        CHECK_INT_EQ(last->anim, 1);
    }
    if (p.spans.n == 4) {
        CHECK_INT_EQ(p.spans.v[0].duration, 4);
        CHECK_INT_EQ(p.spans.v[1].first_tick, 4);
        CHECK_INT_EQ(p.spans.v[2].row, 0);
        CHECK_INT_EQ(p.spans.v[3].anim, 1);
        CHECK(move_preview_at(&p, 3) == &p.spans.v[0]);
        CHECK(move_preview_at(&p, 4) == &p.spans.v[1]);
        CHECK(move_preview_at(&p, 6) == &p.spans.v[3]);
    }
    CHECK(!move_preview_at(&p, -1));
    CHECK(!move_preview_at(&p, 7));
    move_preview_free(&p);
    run.freeze_ticks.v[1].tick = 0;
    CHECK(!move_preview_from_run(&data, &run, 2, &p));
    CHECK_INT_EQ(p.spans.n, 0);
    CHECK_INT_EQ(p.total, 0);
    run.freeze_ticks.v[1].tick = 2;
    run.ticks.v[4].row = 2;
    CHECK(!move_preview_from_run(&data, &run, 2, &p));
    CHECK_INT_EQ(p.total, 0);
    routine_run_result_free(&run);
    VEC_FREE(&data.rows);
}

static void test_refusal_categories(void)
{
    FdPlDatCharData data = {0};
    MovePreview p = {0};
    char *reason = NULL;
    CHECK_INT_EQ(move_preview_build_status(test_root(), test_root(), &data, NULL, &p, &reason),
                 MOVE_PREVIEW_MISSING_RECIPE);
    CHECK(reason != NULL);
    free(reason);
    GenRow row = gen_row_new("CMD", "Test move", "");
    pyjson_obj_set(row.recipe, "kind", pyjson_new_string("throw", 5));
    CHECK_INT_EQ(move_preview_build_status(test_root(), test_root(), &data, &row, &p, &reason),
                 MOVE_PREVIEW_CONTEXT_REQUIRED);
    CHECK(reason && strstr(reason, "opponent"));
    free(reason);
    pyjson_obj_set(row.recipe, "kind", pyjson_new_string("combo", 5));
    CHECK_INT_EQ(move_preview_build_status(test_root(), test_root(), &data, &row, &p, &reason),
                 MOVE_PREVIEW_CONTEXT_REQUIRED);
    CHECK(reason && strstr(reason, "final hit"));
    free(reason);
    pyjson_obj_set(row.recipe, "kind", pyjson_new_string("spec", 4));
    CHECK_INT_EQ(move_preview_build_status(test_root(), test_root(), &data, &row, &p, &reason),
                 MOVE_PREVIEW_MISSING_RECIPE);
    free(reason);
    GenState state = {21, 0, false};
    VEC_PUSH(&row.states, state);
    CHECK_INT_EQ(move_preview_build_status(test_root(), test_root(), NULL, &row, &p, &reason),
                 MOVE_PREVIEW_INTERPRETER_FAILED);
    CHECK(reason && strstr(reason, "data"));
    CHECK_INT_EQ(p.total, 0);
    CHECK_INT_EQ(p.spans.n, 0);
    free(reason);
    gen_row_free(&row);
}

static void check_legion_countdowns(const MovePreview *p, int added)
{
    /* where each countdown is set and ends, by statement: the line of `timer0 = N` in the function that sets it, of `--timer0` in the one that ends it */
    const int64_t wait_set = src_pin_line(test_root(), "s_pl05.c", "legion_wait", "->timer0 = "),
                  move_end = src_pin_line(test_root(), "s_pl05.c", "legion_move", "--pl_w->timer0"),
                  move_set = src_pin_line(test_root(), "s_pl05.c", "legion_move", "->timer0 = "),
                  keep_end = src_pin_line(test_root(), "s_pl05.c", "legion_keep", "--pl_w->timer0");
    CHECK_INT_EQ(p->countdowns.n, 2);
    if (p->countdowns.n != 2) return;
    const MovePreviewCountdown *first = &p->countdowns.v[0], *last = &p->countdowns.v[1];
    CHECK_STR_EQ(first->field, "timer0");
    CHECK_STR_EQ(first->file, "s_pl05.c");
    CHECK_STR_EQ(first->set_func, "legion_wait");
    CHECK_STR_EQ(first->end_func, "legion_move");
    CHECK_INT_EQ(first->value, 48 + added);
    CHECK_INT_EQ(first->set_line, wait_set);
    CHECK_INT_EQ(first->end_line, move_end);
    CHECK_STR_EQ(last->field, "timer0");
    CHECK_STR_EQ(last->file, "s_pl05.c");
    CHECK_STR_EQ(last->set_func, "legion_move");
    CHECK_STR_EQ(last->end_func, "legion_keep");
    CHECK_INT_EQ(last->value, 8 + added);
    CHECK_INT_EQ(last->set_line, move_set);
    CHECK_INT_EQ(last->end_line, keep_end);
    CHECK_INT_EQ(first->last_tick, last->first_tick);
    CHECK_INT_EQ(last->group, 22);
    CHECK_INT_EQ(last->anim, 0);
}

static void test_real(int id, const char *key, int want, bool forward)
{
    const MpCharCache *cached = mp_cache_moves(id);
    if (!cached) return;
    FdPlDatCharData data = {0};
    frame_data_from_char_data(id, &cached->cd, &data);
    bool found = false;
    for (size_t i = 0; i < cached->moves.n; i++) {
        const EdMove *m = &cached->moves.v[i];
        if (!m->row || (strcmp(m->catalog_key, key) && strcmp(m->move_id, key))) continue;
        found = true;
        MovePreview p = {0};
        char *reason = NULL;
        bool ok = move_preview_build(test_root(), test_root(), &data, m->row, &p, &reason);
        if (reason) fprintf(stderr, "%s: %s\n", key, reason);
        CHECK(ok);
        if (ok) {
            if (want) {
                CHECK_INT_EQ(p.total, want);
                CHECK_INT_EQ(p.forward, forward);
            }
            if (id == 0x05) check_legion_countdowns(&p, 0);
            if (!strcmp(key, "sp_neckbreaker") || !strcmp(key, "sp_charge")) {
                bool neckbreaker = id == 0x06;
                CHECK_INT_EQ(p.countdowns.n, 1);
                if (p.countdowns.n == 1) {
                    const MovePreviewCountdown *c = &p.countdowns.v[0];
                    CHECK_STR_EQ(c->field, "timer0");
                    CHECK_STR_EQ(c->file, neckbreaker ? "s_pl06.c" : "s_pl0d.c");
                    CHECK_STR_EQ(c->set_func, neckbreaker ? "grab_init" : "charge_g_start");
                    CHECK_STR_EQ(c->end_func, neckbreaker ? "grab_run" : "charge_g_move");
                    CHECK_INT_EQ(c->value, neckbreaker ? 28 : 16);
                    const char *file = neckbreaker ? "s_pl06.c" : "s_pl0d.c";
                    CHECK_INT_EQ(c->set_line, src_pin_line(test_root(), file, c->set_func, "->timer0 = "));
                    CHECK_INT_EQ(c->end_line, src_pin_line(test_root(), file, c->end_func, "-- pl_w->timer0"));
                }
            }
            CHECK_INT_EQ(p.separate_flash, 0);
            if (id == 0x00 && !strcmp(key, "norm_jlp")) CHECK(p.neutral_jump);
            bool held = false, changed_state = false;
            for (size_t j = 0; j < p.spans.n; j++) {
                const MovePreviewSpan *s = &p.spans.v[j];
                held |= s->duration > 10;
                changed_state |= s->anim != p.spans.v[0].anim;
                CHECK(move_preview_at(&p, s->first_tick) == s);
                CHECK(move_preview_at(&p, s->first_tick + s->duration - 1) == s);
            }
            if (want && id != 0x00) {
                CHECK(held);
                CHECK(changed_state);
            }
        }
        free(reason);
        move_preview_free(&p);
        if (id == 0x05) {
            /* The same recipe, rebuilt from staged source without saving.
             * Neither duration comes from a CG_FRAME ctr. */
            SrcStage stage = {0};
            SrcPatchErr e = {0};
            StrList written = {0};
            src_stage_set_temp_dir(test_tmp());
            bool opened = src_stage_open(&stage, test_root(), id, &e);
            CHECK(opened);
            if (opened) {
                SrcOp op = SRC_OP("timer", "pl05_legion_summon_window");
                op.has_value = true;
                op.value = CHAR_PROPS_INT(58); /* 48 in the source: +10 */
                CHECK(src_stage_apply(&stage, &op, &written, &e));
                op = SRC_OP("timer", "pl05_legion_post_summon_hold");
                op.has_value = true;
                op.value = CHAR_PROPS_INT(18); /* 8 in the source: +10 */
                CHECK(src_stage_apply(&stage, &op, &written, &e));
                reason = NULL;
                bool changed = move_preview_build(test_root(), stage.mirror, &data, m->row, &p, &reason);
                if (reason) fprintf(stderr, "staged %s: %s\n", key, reason);
                CHECK(changed);
                if (changed) {
                    CHECK_INT_EQ(p.total, want + 20);
                    check_legion_countdowns(&p, 10);
                }
                free(reason);
                move_preview_free(&p);
                src_stage_close(&stage);
                reason = NULL;
                CHECK(move_preview_build(test_root(), test_root(), &data, m->row, &p, &reason));
                CHECK_INT_EQ(p.total, want);
                free(reason);
                move_preview_free(&p);
            }
            strlist_free(&written);
            src_patch_err_free(&e);
            src_stage_set_temp_dir(NULL);
        }
        break;
    }
    CHECK(found);
    frame_data_free(&data);
}

static void test_wall_punch(void)
{
    const MpCharCache *c = mp_cache_cd(0x05);
    if (!c) return;
    FdPlDatCharData data = {0};
    frame_data_from_char_data(0x05, &c->cd, &data);
    GenRow row = gen_row_new("SPEC", "Wall Punch", "[Wall] P");
    free(row.move_id);
    row.move_id = util_xstrdup("sp_kabe>wall_punch");
    pyjson_obj_set(row.recipe, "kind", pyjson_new_string("followup", 8));
    GenState state = {20, 9, false};
    VEC_PUSH(&row.states, state);
    MovePreview p = {0};
    char *reason = NULL;
    bool ok = move_preview_build(test_root(), test_root(), &data, &row, &p, &reason);
    if (reason) fprintf(stderr, "wall punch: %s\n", reason);
    CHECK(ok);
    if (ok) {
        CHECK(p.wall_punch && !p.forward && !p.neutral_jump);
        const FdFrames *frames = frame_data_frames(&data, 20, 9);
        int64_t expected = 0;
        for (size_t i = 0; i < frames->n; i++) expected += (uint8_t)frames->v[i].ctr;
        CHECK(expected > 0);
        CHECK_INT_EQ(p.total, expected);
        for (size_t i = 0; i < p.spans.n; i++) {
            CHECK_INT_EQ(p.spans.v[i].group, 20);
            CHECK_INT_EQ(p.spans.v[i].anim, 9);
        }
        CHECK(!move_preview_at(&p, p.total));
    }
    free(reason);
    move_preview_free(&p);
    gen_row_free(&row);
    frame_data_free(&data);
}

static void test_wall_followups(void)
{
    const MpCharCache *c = mp_cache_cd(0x05);
    if (!c) return;
    FdPlDatCharData data = {0};
    frame_data_from_char_data(0x05, &c->cd, &data);
    /* LP wall contact: 33 integrations of DOT_Y(6), -DOT_Y(.25),
     * s_pl05.c:kabe_init/kabe_jump. These four paths execute the
     * follow-up routines from that height, not a concatenated animation. */
    const struct {
        const char *id;
        unsigned action;
        int group, first, last, total;
    } cases[] = {
        {"sp_kabe>wall_kick_lk", 4, 20, 10, 13, 39},
        {"sp_kabe>wall_kick_hk", 4, 20, 12, 13, 39},
        {"sp_kabe>wall_slide_kick", 6, 20, 14, 15, 42},
        {"sp_kabe>wall_release", 7, 1, 1, 3, 25},
        {"sp_kabe>wall_dash", 5, 20, 7, 6, 65},
        /* timer0 = 300 at wall entry, 299 after command acceptance;
         * UP held through the 298 displayed climb ticks, then expiry. */
        {"sp_kabe>wall_climb", 1, 20, 4, 4, 298},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        GenRow row = gen_row_new("SPEC", "Wall follow-up", "");
        free(row.move_id);
        row.move_id = util_xstrdup(cases[i].id);
        pyjson_obj_set(row.recipe, "kind", pyjson_new_string("followup", 8));
        GenState first = {cases[i].group, cases[i].first, false};
        GenState last = {cases[i].group, cases[i].last, false};
        VEC_PUSH(&row.states, first);
        if (cases[i].action == 5) {
            GenState travel = {20, 8, false};
            VEC_PUSH(&row.states, travel);
        }
        if (first.anim != last.anim) VEC_PUSH(&row.states, last);
        MovePreview p = {0};
        char *reason = NULL;
        bool ok = move_preview_build(test_root(), test_root(), &data, &row, &p, &reason);
        if (reason) fprintf(stderr, "%s: %s\n", cases[i].id, reason);
        CHECK(ok);
        if (ok) {
            CHECK_INT_EQ(p.wall_action, cases[i].action);
            CHECK(!p.wall_punch && !p.forward && !p.neutral_jump);
            CHECK_INT_EQ(p.total, cases[i].total);
            CHECK_INT_EQ(p.spans.v[0].anim, cases[i].first);
            CHECK_INT_EQ(p.spans.v[p.spans.n - 1].anim, cases[i].last);
            if (cases[i].action == 5) {
                int travel = 0;
                for (size_t j = 0; j < p.spans.n; j++)
                    if (p.spans.v[j].anim == 8) travel += p.spans.v[j].duration;
                CHECK_INT_EQ(travel, 33); /* leap_timer=32; contact only after --timer < 0 */
            }
            CHECK(!move_preview_at(&p, p.total));
        }
        free(reason);
        move_preview_free(&p);
        if (cases[i].action == 5) {
            /* Opposite facing starts from the other real camera wall. */
            pyjson_obj_set(row.recipe, "facing", pyjson_new_int(0));
            reason = NULL;
            CHECK(move_preview_build(test_root(), test_root(), &data, &row, &p, &reason));
            CHECK_INT_EQ(p.total, cases[i].total);
            free(reason);
            move_preview_free(&p);
        }
        gen_row_free(&row);
    }
    frame_data_free(&data);
}

static void test_assists(void)
{
    const MpCharCache *c = mp_cache_moves(0);
    if (!c) return;
    FdPlDatCharData data = {0};
    frame_data_from_char_data(0, &c->cd, &data);
    const int durations[] = {85, 50, 63};
    unsigned seen = 0;
    for (size_t i = 0; i < c->moves.n; i++) {
        const EdMove *m = &c->moves.v[i];
        if (!m->assist) continue;
        int slot = -1;
        for (int j = 0; j < 3; j++)
            if (!strcmp(m->assist->slot, frame_data_assist_names[j])) slot = j;
        CHECK(slot >= 0);
        if (slot < 0) continue;
        CHECK(!(seen & (1u << slot)));
        seen |= 1u << slot;
        CHECK(m->row == NULL);
        MovePreview p = {0};
        char *reason = NULL;
        MovePreviewStatus status = move_preview_build_editor_status(test_root(), test_root(), &data, m, &p, &reason);
        if (reason) fprintf(stderr, "assist %s: %s\n", m->assist->slot, reason);
        CHECK_INT_EQ(status, MOVE_PREVIEW_MODELED);
        CHECK(p.assist_attack && !p.forward && !p.neutral_jump);
        CHECK_INT_EQ(p.total, durations[slot]);
        CHECK(move_preview_at(&p, p.total - 1) != NULL);
        CHECK(!move_preview_at(&p, p.total));
        CHECK(m->row == NULL);
        free(reason);
        move_preview_free(&p);
        EdAssistLink wrong = *m->assist;
        wrong.info.has_level = true;
        wrong.info.level = 0;
        EdMove mismatch = *m;
        mismatch.assist = &wrong;
        reason = NULL;
        CHECK_INT_EQ(move_preview_build_editor_status(test_root(), test_root(), &data, &mismatch, &p, &reason),
                     MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK(reason != NULL);
        CHECK_INT_EQ(p.total, 0);
        free(reason);
        move_preview_free(&p);
    }
    CHECK_INT_EQ(seen, 7);
    frame_data_free(&data);
}

static void test_normal_continuation(void)
{
    const MpCharCache *c = mp_cache_moves(5);
    if (!c) return;
    FdPlDatCharData data = {0};
    frame_data_from_char_data(5, &c->cd, &data);
    bool found = false;
    for (size_t i = 0; i < c->moves.n; i++) {
        EdMove *m = &c->moves.v[i];
        if (!m->row || strcmp(m->label, "Slide") || strcmp(m->category, "Command Normals")) continue;
        found = true;
        MovePreview model = {0};
        char *reason = NULL;
        bool ok = move_preview_build(test_root(), test_root(), &data, m->row, &model, &reason);
        if (reason) fprintf(stderr, "slide continuation: %s\n", reason);
        CHECK(ok);
        free(reason);
        if (ok) {
            CHECK(model.spans.n > 1);
            CHECK_INT_EQ(model.spans.v[model.spans.n - 1].group, 10);
            CHECK_INT_EQ(model.spans.v[model.spans.n - 1].anim, 4);
        }
        move_preview_free(&model);
        /* A source-selected recovery cannot excuse the wrong first state. */
        if (m->row->states.n) {
            GenState old = m->row->states.v[0];
            m->row->states.v[0] = (GenState){7, 0, false};
            CHECK(!move_preview_build(test_root(), test_root(), &data, m->row, &model, &reason));
            CHECK(model.total == 0 && model.spans.n == 0 && reason);
            free(reason);
            move_preview_free(&model);
            m->row->states.v[0] = old;
        }
        break;
    }
    CHECK(found);
    frame_data_free(&data);
}

static void test_ground_throws(void)
{
    for (int id=0; id<=2; id+=2) {
        const MpCharCache *c = mp_cache_cd(id);
        if (!c) continue;
        FdPlDatCharData d={0};
        frame_data_from_char_data(id,&c->cd,&d);
        for (unsigned button=1;button<=2;button++) {
            int catch_no=id==0 ? (button==1 ? 1 : 0) : (button==1 ? 0 : 1);
            MovePreview p={0};
            char *reason=NULL;
            MovePreviewStatus status=move_preview_build_ground_throw(test_root(),test_root(),&d,catch_no,button,&p,&reason);
            if(status!=MOVE_PREVIEW_MODELED) fprintf(stderr,"throw %02x/%u: %s\n",id,button,reason?reason:"unknown");
            CHECK_INT_EQ(status,MOVE_PREVIEW_MODELED);
            if(status==MOVE_PREVIEW_MODELED){
                /* pl00 and pl02 catch rows: sum of actual counters,
                 * initial 10-tick freeze, and PL02 HK's 4-tick
                 * caught_slam_hard_init freeze from hit_dt02. */
                int expected=id==0?(button==1?60:70):(button==1?80:90);
                CHECK_INT_EQ(p.total,expected);
                CHECK_INT_EQ(p.spans.v[0].group,15);
                CHECK_INT_EQ(p.spans.v[0].anim,catch_no);
                CHECK(p.spans.v[0].duration>=11);
                CHECK(move_preview_at(&p,p.total-1)!=NULL);
                CHECK(move_preview_at(&p,p.total)==NULL);
            }
            free(reason);move_preview_free(&p);
        }
        MovePreview p={0};char *reason=NULL;
        CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,id==0?0:1,1,&p,&reason),MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK_INT_EQ(p.total,0);free(reason);
        /* Actual geometry gates entry. Keep the throw bit and index,
         * but move the attack box so the explicit opponent is out of reach. */
        int64_t stand=-1;
        CHECK(frame_data_map_get(&d.start,frame_data_ga_key(0,0),&stand));
        int64_t box=d.frame_boxes.v[d.rows.v[stand].box].atck_box2 & 0x1fff;
        CHECK(box>0 && (uint64_t)box<d.hit_boxes.n);
        HitBox old=d.hit_boxes.v[box];
        d.hit_boxes.v[box].x=30000;
        reason=NULL;
        CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,id==0?1:0,1,&p,&reason),MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK_INT_EQ(p.total,0);free(reason);
        d.hit_boxes.v[box]=old;
        /* A removed release event cannot yield a successful full throw. */
        int64_t start=-1;
        CHECK(frame_data_map_get(&d.start,frame_data_ga_key(15,id==0?1:0),&start));
        int64_t release=start;
        while((uint64_t)release<d.rows.n && !d.rows.v[release].ftype && !(d.rows.v[release].end&128)) release++;
        CHECK(d.rows.v[release].ftype!=0);
        int64_t old_type=d.rows.v[release].ftype;
        d.rows.v[release].ftype=0;
        reason=NULL;
        CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,id==0?1:0,1,&p,&reason),MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK_INT_EQ(p.total,0);free(reason);
        d.rows.v[release].ftype=old_type;
        if(id==2) {
            /* Editing the hard slam's hit data, unlike a raw CG_FRAME
             * counter, changes the extra runtime freeze. */
            CHECK(d.hit_data.n>0x20);
            d.hit_data.v[0x20].hit_stop+=3;
            reason=NULL;
            MovePreviewStatus status=move_preview_build_ground_throw(test_root(),test_root(),&d,1,2,&p,&reason);
            if(status!=MOVE_PREVIEW_MODELED) fprintf(stderr,"edited hard slam: %s\n",reason?reason:"unknown");
            CHECK_INT_EQ(status,MOVE_PREVIEW_MODELED);
            CHECK_INT_EQ(p.total,93);
            free(reason);move_preview_free(&p);
            d.hit_data.v[0x20].hit_stop-=3;
        }
        frame_data_free(&d);
    }
}

static void test_ground_throw_extension(void)
{
    /* id, button, source catch number, first Char_Catch animation,
     * complete interpreter clock including release hit stop. */
    const int routes[][5] = {
        {0x10,1,0,0,54},{0x13,1,0,0,53},{0x1b,1,0,0,72},
        {0x1e,1,1,1,90},{0x1e,2,0,0,89},{0x21,1,0,0,66},
        {0x23,1,0,0,63},{0x23,2,2,2,40},{0x30,1,2,2,84},{0x30,2,1,1,66},
        {0x16,1,0,0,94},{0x20,2,1,2,112},{0x24,1,5,5,84},{0x27,1,0,0,125}
    };
    for(size_t i=0;i<sizeof routes/sizeof *routes;i++){
        int id=routes[i][0],button=routes[i][1],no=routes[i][2];
        const MpCharCache *c = mp_cache_cd(id);
        if (!c) continue;
        FdPlDatCharData d={0};frame_data_from_char_data(id,&c->cd,&d);
        MovePreview p={0};char *reason=NULL;
        MovePreviewStatus status=move_preview_build_ground_throw(test_root(),test_root(),&d,no,button,&p,&reason);
        if(status!=MOVE_PREVIEW_MODELED) fprintf(stderr,"extension %02x/%d catch %d: %s\n",id,button,no,reason?reason:"unknown");
        CHECK_INT_EQ(status,MOVE_PREVIEW_MODELED);
        CHECK_INT_EQ(p.total,routes[i][4]);
        const MovePreviewSpan *first=move_preview_at(&p,0);
        CHECK(first!=NULL);
        if(first){
            CHECK_INT_EQ(first->group,15);
            CHECK_INT_EQ(first->anim,routes[i][3]);
        }
        CHECK(move_preview_at(&p,p.total-1)!=NULL);
        CHECK(move_preview_at(&p,p.total)==NULL);
        free(reason);move_preview_free(&p);
        reason=NULL;
        CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,63,button,&p,&reason),
                     MOVE_PREVIEW_INTERPRETER_FAILED);
        CHECK_INT_EQ(p.total,0);
        free(reason);
        if(id==0x1b) {
            /* Both slam dispatchers use the hit data clock. */
            CHECK(d.hit_data.n>0x20);
            d.hit_data.v[0x20].hit_stop+=3;
            reason=NULL;
            CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,no,button,&p,&reason),
                         MOVE_PREVIEW_MODELED);
            CHECK_INT_EQ(p.total,75);
            free(reason);move_preview_free(&p);
            d.hit_data.v[0x20].hit_stop-=3;
            /* Standing push-box contact now lies beyond the throw reach. */
            CHECK(d.hit_boxes.n>252);
            d.hit_boxes.v[252].w=120;
            reason=NULL;
            CHECK_INT_EQ(move_preview_build_ground_throw(test_root(),test_root(),&d,no,button,&p,&reason),
                         MOVE_PREVIEW_INTERPRETER_FAILED);
            CHECK_INT_EQ(p.total,0);
            free(reason);
        }
        frame_data_free(&d);
    }
}

static void test_air_throws(void)
{
    const int ids[]={0x00,0x02,0x13,0x23,0x27,0x1b,0x1e,0x20,0x28,0x10,
                     0x01,0x08,0x0d,0x1c,0x26,0x31,0x1d};
    const int ticks[]={62,30,42,75,90,34,77,89,60,30,48,57,32,40,36,75,22};
    for (size_t k=0;k<sizeof ids/sizeof *ids;k++) {
        int id=ids[k];
        const MpCharCache *c = mp_cache_moves(id);
        if (!c) continue;
        FdPlDatCharData d={0};
        frame_data_from_char_data(id,&c->cd,&d);
        bool found=false;
        for (size_t i=0;i<c->moves.n;i++) {
            const EdMove *m=&c->moves.v[i];
            if (!m->row || !m->row->move_id || strncmp(m->row->move_id,"throw_",6) ||
                strncmp(m->row->input,"j.",2)) continue;
            found=true; MovePreview p={0}; char *reason=NULL;
            MovePreviewStatus s=move_preview_build_status(test_root(),test_root(),&d,m->row,&p,&reason);
            if (s!=MOVE_PREVIEW_MODELED)
                fprintf(stderr,"AIR %02x %s: %s\n",id,m->row->input,reason?reason:"unknown");
            CHECK_INT_EQ(s,MOVE_PREVIEW_MODELED);
            if (s==MOVE_PREVIEW_MODELED) {
                CHECK_INT_EQ(p.total,ticks[k]);
                CHECK_INT_EQ(p.air_throw_button,(id==0 || id==0x28 || id==0x08 || id==0x31)?2:1);
                CHECK_INT_EQ(p.fresh_entry,k>=10);
                CHECK_INT_EQ(p.spans.v[0].group,15);
                CHECK(move_preview_at(&p,p.total-1)!=NULL);
                CHECK(move_preview_at(&p,p.total)==NULL);
            }
            free(reason); move_preview_free(&p);
            /* Removing the catch reach from the actual jump rows must
             * prevent a successful throw, even with the same catch no. */
            for (size_t j=0;j<d.frame_boxes.n;j++) d.frame_boxes.v[j].atck_box2=0;
            reason=NULL;
            CHECK_INT_EQ(move_preview_build_status(test_root(),test_root(),&d,m->row,&p,&reason),
                         MOVE_PREVIEW_INTERPRETER_FAILED);
            CHECK_INT_EQ(p.total,0);
            free(reason); move_preview_free(&p);
        }
        CHECK(found);
        frame_data_free(&d);
    }
}

void suite_move_preview(void)
{
    calc_root_set(test_root());
    test_spans();
    test_refusal_categories();
    test_real(0x00, "norm_5lp", 14, false);
    test_real(0x00, "norm_jlp", 19, false);
    test_real(0x05, "sp_legion", 114, false);
    test_real(0x06, "sp_neckbreaker", 0, false);
    test_real(0x0d, "sp_charge", 55, false);
    test_real(0x0d, "sp_crush", 194, true);
    test_wall_punch();
    test_wall_followups();
    test_assists();
    test_ground_throws();
    test_ground_throw_extension();
    test_normal_continuation();
    test_air_throws();
    mp_cache_free();
}
