#include "move_preview.h"
#include "editor_data.h"
#include "calc_core.h"
#include "code_timing.h"
#include "routine_run_effects.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "test.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void suite_preview_effect_helpers(void);

static void test_effect_owners(const FdPlDatCharData *data)
{
    StrMap empty;
    RrRunOpts opts = routine_run_opts_default();
    opts.preview = true;
    opts.airborne = 0;
    smap_init(&empty);
    RrMachine *m = rr_machine_new(&empty, &empty, &empty, data, &opts, routine_run_hooks());
    RrxFx *fx = rrx_fx(m);
    CalcVal args[] = {routine_run_val_work(m->fighter), calc_int(2)};
    CalcVal out = calc_none();
    bool blackheart = data->char_id == 0x35;
    CHECK_INT_EQ(routine_run_call_named(m,calc_sym(data->char_id == 0x35 ? "shl35_03_start" : "shl28_00_set"),
                                       args,data->char_id == 0x35 ? 1 : 2,&out),RS_OK);
    CHECK_INT_EQ(fx->spawned.n, 1);
    CHECK(fx->spawned.n && fx->spawned.v[0].exact);
    CHECK_INT_EQ(m->fx_ops->live_count(m), blackheart ? 4 : 1);
    CHECK(out.kind == CV_WORK);
    RrxWorkVec alive = {0};
    rrx_alive(fx, &alive);
    for (size_t i = 0; i < alive.n; i++) {
        CHECK(routine_run_val_eq(routine_run_work_get(alive.v[i], calc_sym("master_w")), args[0]));
        CHECK(alive.v[i]->fx->linked);
    }
    if (!blackheart && out.kind == CV_WORK) {
        CalcVal loc = calc_none(), rejected = calc_none();
        bool taken = false;
        CHECK_INT_EQ(m->fx_ops->lw_local(m,calc_sym("EF28_LW"),&out,1,&taken,&loc),RS_OK);
        CHECK(taken && loc.kind == CV_LOCAL);
        if (loc.kind == CV_LOCAL) {
            routine_run_local_set(loc.u.local,calc_sym("pose"),calc_int(2));
            CalcVal held = calc_none();
            CHECK(calc_map_get(out.u.work->fx->own->local,calc_sym("pose"),&held));
            CHECK(routine_run_val_eq(held,calc_int(2)));
        }
        CHECK_INT_EQ(m->fx_ops->lw_local(m,calc_sym("EF28_LW"),args,1,&taken,&rejected),RS_UNKNOWN);
        rrx_unlink(fx,out.u.work);
        CHECK_INT_EQ(m->fx_ops->lw_local(m,calc_sym("EF28_LW"),&out,1,&taken,&rejected),RS_UNKNOWN);
    }
    VEC_FREE(&alive);
    rr_machine_free(m);
    smap_free(&empty);
}

static void test_line_loss(const FdPlDatCharData *data)
{
    const char *stem = data->char_id == 0x0c ? "shl0c_01" : "shl0e_03";
    const char *setter = data->char_id == 0x0c ? "shl0c_01_set" : "shl0e_03_set";
    CalcSym line = calc_sym("line_st");
    for (int scenario = 0; scenario < 4; scenario++) {
        StrMap empty;
        RrRunOpts opts = routine_run_opts_default();
        opts.preview = scenario != 3;
        opts.airborne = 0;
        smap_init(&empty);
        RrMachine *m = rr_machine_new(&empty, &empty, &empty, data, &opts, routine_run_hooks());
        RrxFx *fx = rrx_fx(m);
        CalcVal owner = routine_run_val_work(m->fighter), out = calc_none();
        CHECK_INT_EQ(routine_run_call_named(m,calc_sym(setter),&owner,1,&out),RS_OK);
        RrxWorkVec alive = {0};
        rrx_alive(fx,&alive);
        CHECK_INT_EQ(alive.n,1);
        CHECK(fx->spawned.n == 1 && fx->spawned.v[0].exact);
        if (alive.n == 1) {
            RrWork *w = alive.v[0];
            /* Reproduce the source's committed transition, or a loss
             * before it, without depending on detached ball geometry. */
            CHECK_INT_EQ(routine_run_work_set(m,w,calc_sym("routine_0"),calc_int(1)),RS_OK);
            CHECK_INT_EQ(routine_run_work_set(m,w,calc_sym("routine_1"),calc_int(scenario != 0)),RS_OK);
            RrLocal *lw = routine_run_local_new(m->arena,m->fighter);
            routine_run_local_set(lw,line,calc_int(scenario == 0 ? 0 : -1));
            if (scenario == 2) calc_set_add(w->poisoned,calc_sym("routine_1"));
            rrx_lose(m,fx,w,"test: unsupported detached effect");
            CHECK(calc_set_has(fx->lost,calc_sym(stem)));
            CHECK(fx->has_lost_attack_tick);
            CHECK(!w->fx->linked);
            if (scenario == 1) {
                CHECK(fx->preview_released_line == calc_sym(stem));
                CHECK(routine_run_val_eq(routine_run_local_get(lw,line),calc_int(-1)));
                CHECK_INT_EQ(routine_run_call_named(m,calc_sym(setter),&owner,1,&out),RS_OK);
                CHECK(!fx->preview_released_line);
                CHECK(routine_run_local_get(lw,line).kind == CV_NONE);
            } else {
                CHECK(!fx->preview_released_line);
                CHECK(routine_run_local_get(lw,line).kind == CV_NONE);
            }
        }
        VEC_FREE(&alive);
        rr_machine_free(m);
        smap_free(&empty);
    }
}

void suite_preview_effect_helpers(void)
{
    static const struct { int id; const char *category; const char *label; int total; } cases[] = {
        {0x0c,"Specials","Web Throw (LP)",65}, {0x0c,"Specials","Web Throw (HP)",60},
        {0x0e,"Specials","Web Throw (LP)",72}, {0x0e,"Specials","Web Throw (HP)",72},
        {0x28,"Specials","Kinetic Card (LP)",49}, {0x28,"Specials","Kinetic Card (HP)",57},
        {0x28,"Specials","Trick Card (LP)",58}, {0x28,"Specials","Trick Card (HP)",68},
        {0x28,"Assists","Kinetic Card (H)",57},
        /* Inferno is two rows since its override `strength_versions`: the fiends gather 160 px ahead for LP and at
         * the target's x for HP (src/shl35_03.c:147-155); Blackheart's own routine, and so the total, is the same */
        {0x35,"Specials","Inferno (LP)",112}, {0x35,"Specials","Inferno (HP)",112}, {0x35,"Assists","Inferno (H)",112},
        {0x36,"Specials","Death Sphere (LK)",49}, {0x36,"Specials","Death Sphere (HK)",58},
        {0x36,"Assists","Death Sphere (L)",49},
    };
    bool seen[sizeof cases / sizeof *cases] = {0};
    const int ids[] = {0x0c,0x0e,0x28,0x35,0x36};
    calc_root_set(test_root());
    for (size_t j = 0; j < sizeof ids / sizeof *ids; j++) {
        int id = ids[j];
        CharSourceData cd = {0};
        char *err = NULL;
        bool loaded = c_data_load_character(test_root(), id, &cd, &err);
        CHECK(loaded);
        free(err);
        if (!loaded) continue;
        char *od = move_catalog_override_dir(test_root());
        McCatalog *cat = move_catalog_build_catalog(test_root(), id, NULL, true, NULL, od, &err);
        free(od);
        CHECK(cat != NULL);
        free(err);
        if (!cat) { c_data_free(&cd); continue; }
        EdMoves moves = {0};
        CHECK(editor_data_build_editor_moves(test_root(), id, &cd, cat, NULL, NULL, &moves, &err));
        free(err);
        FdPlDatCharData data = {0};
        frame_data_from_char_data(id, &cd, &data);
        if (id == 0x28 || id == 0x35) test_effect_owners(&data);
        else if (id == 0x0c || id == 0x0e) test_line_loss(&data);
        for (size_t i = 0; i < moves.n; i++) {
            const EdMove *m = &moves.v[i];
            size_t k;
            for (k = 0; k < sizeof cases / sizeof *cases; k++)
                if (cases[k].id == id && !strcmp(cases[k].category,m->category) && !strcmp(cases[k].label,m->label)) break;
            if (k == sizeof cases / sizeof *cases) continue;
            CHECK(!seen[k]);
            seen[k] = true;
            MovePreview p = {0};
            char *reason = NULL;
            MovePreviewStatus status = move_preview_build_editor_status(test_root(), test_root(), &data, m, &p, &reason);
            if (reason) fprintf(stderr,"%02x %s: %s\n",id,m->label,reason);
            CHECK(status == MOVE_PREVIEW_MODELED && !reason);
            CHECK_INT_EQ(p.total,cases[k].total);
            CHECK(p.spans.n && move_preview_at(&p,p.total-1));
            CHECK(!move_preview_at(&p,p.total));
            free(reason);
            move_preview_free(&p);
        }
        frame_data_free(&data);
        editor_data_moves_free(&moves);
        move_catalog_catalog_free(cat);
        c_data_free(&cd);
    }
    for (size_t i = 0; i < sizeof seen / sizeof *seen; i++) CHECK(seen[i]);
}
