/* routine_run_calls_shot: a shot's own calls in a preview: the screen test, the Web, the item catch box, random numbers, bursts,
 * kikoushou and the palettes.
 * Branches 17 to 26 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_shot has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_shot(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* o_sub1.c:98-115: a shot's whole-body screen check (shl2b_01.c:123, pls2b_00.c:101, shl0e_03.c:157) answers as
     * scr_in_x_ck does, from the work's position, or loses the shot for the position it does not hold. */
    if (m->preview && m->cur_func && !strcmp(name,"scr_in_ck") && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work->fx && m->fx_ops && m->fx_ops->in_effect(m))
        return rrx_preview_scr_in_ck(m,args[0].u.work,out);
    if (m->preview && m->data->char_id==0x0c && n>=1 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"pls0c_04")) {
        if (!strcmp(name,"pls0c_02_key_next") && n==1)
            return rr_web_key_next(m,args[0].u.work,out);
        if (!strcmp(name,"pls0c_02_spin") && n==2) {
            const RrxFile *f=routine_run_effects_file("pls0c_02");
            if (f) return rrx_in_file_call(m,rrx_fx(m),f,args[0].u.work,name,args,n,out);
        }
    }
    /* pls1c_05_box_ck (src/pls1c_05.c:405-425): the Special Weapon Change item against a fighter's catch box, which
     * the run reads from the character's frame data (rrx_item_catch_ck). */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name,"pls1c_05_box_ck") && n == 2 &&
        routine_run_is_work(args[0]) && routine_run_is_work(args[1]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"pls1c_05"))
        return rrx_item_catch_ck(m,args[0].u.work,args[1].u.work,out);
    if (m->preview_corner_whiff && m->data->char_id == 0x0b &&
        !strcmp(name,"shl0b_00_hit_ck") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem,"shl0b_00")) {
        /* hit.c:358-382 and shl0b_00.c:1113-1125: the shield can
         * collide with its own master even on a whiff. */
        RrWork *a = args[0].u.work, *b = m->fighter;
        const FdPlDatCharData *d = m->data;
        if (a->cur < 0 || b->cur < 0 || (size_t)a->cur >= d->rows.n || (size_t)b->cur >= d->rows.n)
            return rr_unknown("shield catch requires live frames");
        int64_t ai = d->rows.v[a->cur].box, bi = d->rows.v[b->cur].box;
        if (ai < 0 || bi < 0 || (size_t)ai >= d->frame_boxes.n || (size_t)bi >= d->frame_boxes.n)
            return rr_unknown("shield catch requires frame boxes");
        const FrameBox *ab = &d->frame_boxes.v[ai], *db = &d->frame_boxes.v[bi];
        CalcVal ax = rrf_fget(m,a,"pos.x"), ay = rrf_fget(m,a,"pos.y");
        CalcVal bx = rrf_fget(m,b,"pos.x"), by = rrf_fget(m,b,"pos.y");
        CalcVal ad = routine_run_work_get(a,calc_sym("disp_dir")), bd = routine_run_work_get(b,calc_sym("disp_dir"));
        if (ax.kind != CV_F32 || ay.kind != CV_F32 || bx.kind != CV_F32 || by.kind != CV_F32 ||
            ad.kind != CV_INT || bd.kind != CV_INT || ad.u.i < 0 || ad.u.i > 1 || bd.u.i < 0 || bd.u.i > 1 ||
            calc_set_has(a->poisoned,calc_sym("disp_dir")) || calc_set_has(b->poisoned,calc_sym("disp_dir")))
            return rr_unknown("shield catch requires known positions and facing");
        CalcVal sx = rrf_fget(m,a,"scale.x"), sy = rrf_fget(m,a,"scale.y");
        CalcVal tx = rrf_fget(m,b,"scale.x"), ty = rrf_fget(m,b,"scale.y");
        if (sx.kind != CV_F32 || sy.kind != CV_F32 || tx.kind != CV_F32 || ty.kind != CV_F32 ||
            sx.u.f != 1.0f || sy.u.f != 1.0f || tx.u.f != 1.0f || ty.u.f != 1.0f)
            return rr_unknown("shield catch requires unit scale");
        size_t ia = (size_t)(ab->catch_box & 255);
        if (ia >= d->hit_boxes.n) return rr_unknown("shield catch box out of bounds");
        const HitBox *h = &d->hit_boxes.v[ia];
        int64_t ids[] = {db->body_box0,db->body_box1,db->body_box2,db->body_box3};
        for (size_t i=0; i<4; i++) {
            if (i==3 && !ids[i]) break;
            size_t ib=(size_t)(ids[i]&255);
            if (ib>=d->hit_boxes.n) return rr_unknown("shield master body box out of bounds");
            const HitBox *g=&d->hit_boxes.v[ib];
            float dx=(float)routine_run_wrap(h->x,16,true)*1.6666666f;
            float ex=(float)routine_run_wrap(g->x,16,true)*1.6666666f;
            if(ad.u.i) dx=-dx;
            if(bd.u.i) ex=-ex;
            dx=(dx+ax.u.f)-(ex+bx.u.f);
            if(dx<0) dx=-dx;
            float aw=(float)routine_run_wrap(h->w,16,true)*1.6666666f;
            float bw=(float)routine_run_wrap(g->w,16,true)*1.6666666f;
            if(aw==0 || dx>aw+bw) continue;
            float dy=(-(float)routine_run_wrap(h->y,16,true)*2.142857f+ay.u.f)-
                     (-(float)routine_run_wrap(g->y,16,true)*2.142857f+by.u.f);
            if(dy<0) dy=-dy;
            float ah=(float)routine_run_wrap(h->h,16,true)*2.142857f;
            float bh=(float)routine_run_wrap(g->h,16,true)*2.142857f;
            if(ah!=0 && dy<=ah+bh) { *out=calc_int(1); return RS_OK; }
        }
        *out=calc_int(0);
        return RS_OK;
    }
    /* nlRand and nlRandom (include/nl.h:123, src/lib/libnaomi/nlmath.c:352-362) drawn by a shot's code (a routine of
     * an src/shlXX_YY.c or src/plsXX_YY.c file the effects stage runs): the preview's generator (rrx_preview_rand),
     * the preview's chosen version (user ruling, 2026-12-03), not the only one. The fighter's own code is not
     * answered here (thrust_dash below keeps its own rule). */
    if (m->preview && m->fx && m->fx->cur_file && n == 0 && (!strcmp(name, "nlRand") || !strcmp(name, "nlRandom")))
        return rrx_preview_rand(m, !strcmp(name, "nlRandom"), out);
    /* s_pl08.c:1920-1922: RNG selects only a non-attacking spark.
     * pls08_01.c:9-108 reads its master and updates/frees itself;
     * neither path changes fighter state. Keep the RNG unknown and
     * permit the interpreter to join both fighter-state branches. */
    if (m->preview && m->data->char_id == 0x08 && m->cur_func &&
        !strcmp(m->cur_func, "thrust_dash")) {
        if (!strcmp(name, "nlRand") && n == 0) {
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "pls08_01_set") && n == 2 &&
            routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
            routine_run_val_eq(args[1], calc_int(0xff))) {
            *out = calc_none();
            return RS_OK;
        }
    }
    /* burst_ef.c:368-420: burst_set only allocates CHAIN_EF works (burst_smoke/ring/flash/spark_set, which
     * write the new work), counts them in vs_sys_work.burst_cnt and draws nlRand; its first argument is
     * only read (burst_ef.c:373-379, 191-192). Nothing of the fighter or of the shot changes, so in a
     * preview every caller (pl_main.c:2487, pl_appear.c:80, shl13_00.c, shl33_02.c:189) can skip it. */
    if (m->preview && !strcmp(name, "burst_set") && n == 4 && routine_run_is_work(args[0])) {
        *out = calc_none();
        return RS_OK;
    }
    if (m->preview_corner_whiff && m->preview_wall_target && !strcmp(name,"pl_dir_set") &&
        (m->data->char_id == 0x17 || m->data->char_id == 0x24 || m->data->char_id == 0x26 || m->data->char_id == 0x31)) {
        /* pl_act.c:570-579: face the stationary corner rival, preserving
         * the real 14-dot hysteresis even after crossing its position. */
        if (n != 1 || args[0].kind != CV_WORK || args[0].u.work != m->fighter)
            return rr_unknown("corner facing requires the selected fighter");
        CalcVal x = rrf_fget(m,m->fighter,"pos.x"), rival = rrf_fget(m,m->preview_wall_target,"pos.x");
        CalcSym f = calc_sym("pl_dir");
        CalcVal dir = routine_run_work_get(m->fighter,f);
        if (x.kind != CV_F32 || rival.kind != CV_F32 || dir.kind != CV_INT ||
            (dir.u.i != 0 && dir.u.i != 1) || calc_set_has(m->fighter->poisoned,f))
            return rr_unknown("corner facing requires known geometry");
        float threshold = rival.u.f + (dir.u.i ? 14.0f : -14.0f)*1.6666666f;
        if (dir.u.i ? threshold < x.u.f : threshold >= x.u.f) dir.u.i ^= 1;
        RrStatus st = routine_run_work_set(m,m->fighter,f,dir);
        if (st == RS_OK) st = routine_run_work_set(m,m->fighter,calc_sym("disp_dir"),dir);
        *out = calc_none();
        return st;
    }
    /* shl1b_00.c:279-289 only selects the knockback attribute of
     * an actual hit. In a no-contact preview this cannot change the
     * shot's timer, hit cadence, or master's recovery. Execute the
     * surrounding effect normally; do not invent target geometry. */
    if (m->preview && m->data->char_id == 0x1b &&
        !m->preview_throw_target && !m->preview_combo_target &&
        m->fx && m->fx_ops && m->fx_ops->in_effect(m) &&
        m->entry && !strcmp(m->entry, "sp_kikoushou") &&
        !strcmp(name, "shl1b_00_kikoushou_far_ck") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work->fx &&
        !strcmp(args[0].u.work->fx->stem, "shl1b_00") &&
        routine_run_val_eq(routine_run_work_get(args[0].u.work, calc_sym("type")), calc_int(1))) {
        *out = calc_none();
        return RS_OK;
    }
    if (rr_preview_color_cycle(m) && !strcmp(name, "color_move") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter)
        return rr_color_move(m, out);
    *handled = false;
    return RS_OK;
}
