/* routine_run_run: routine_run, _run_ticks, _guard_hit, _ASSIGN_RE, _STEP_RE, _KEYWORDS, entry_covering, entry_for,
 * timing_from_run and busy_from_run of routine_run.py. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "code_timing.h"
#include "engine_values.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "routine_run_contact.h"
#include "routine_run_bee.h"
#include "routine_run_grav.h"
#include "routine_run_maximum.h"
#include "char_props.h"
#include "routine_run_coil.h"
#include "routine_run_machine.h"

static void heal_data_free(void *p)
{
    frame_data_free(p);
}

/* Cached pl_size_tbl[char_id][0] and [1] (src/chrdef.c:48-108), the size_top and size_bottom pl_init gives the
 * character's work (src/pl_sub.c:377-378). */
static bool preview_char_sizes(const char *root, int char_id, int64_t *top, int64_t *bottom)
{
    static bool loaded, ok;
    static int64_t tops[59], bottoms[59];
    if (!loaded) {
        CharPropsInts body = {0};
        SrcPatchErr err = {0};
        loaded = true;
        if (char_props_table_values(root ? root : calc_root(), "src/chrdef.c", "pl_size_tbl", &body, &err) &&
            body.n == 59 * 4) {
            ok = true;
            for (int i = 0; i < 59; i++) {
                if (body.v[i * 4] < 0 || body.v[i * 4] > 255 || body.v[i * 4 + 1] < 0 || body.v[i * 4 + 1] > 255) {
                    ok = false;
                    break;
                }
                tops[i] = body.v[i * 4];
                bottoms[i] = body.v[i * 4 + 1];
            }
        }
        VEC_FREE(&body);
        src_patch_err_free(&err);
    }
    if (!ok || char_id < 0 || char_id >= 59) return false;
    *top = tops[char_id];
    *bottom = bottoms[char_id];
    return true;
}

bool rr_char_body_size(const RrMachine *m, int char_id, int64_t *top, int64_t *bottom)
{
    return preview_char_sizes(m->preview_source_root, char_id, top, bottom);
}

/* pl_size_tbl[char_id][0] * DOT_Y(1) (src/pl_sub.c:377) for the preview camera. */
static bool preview_char_size_top(const char *root, int char_id, float *out)
{
    int64_t top, bottom;
    if (!preview_char_sizes(root, char_id, &top, &bottom)) return false;
    *out = (float)top * 2.142857f;
    return true;
}

static RrStatus preview_set_default_float(RrMachine *m, RrWork *w, const char *name, float val)
{
    if (calc_set_has(w->poisoned, calc_sym(name)) || rrf_fget(m, w, name).kind != CV_NONE) return RS_OK;
    return rrf_fset(m, w, name, calc_f32(val));
}

/* Verify the explicit standing corner scenario against every row in
 * Ryu's idle loop. Unknown geometry or a real hit rejects the whiff. */
static RrStatus rr_camera_rival_setup(RrMachine *m,const RrRunOpts *opts,float sign)
{
    CharSourceData cd={0}; char *err=NULL;
    if(!c_data_load_character(m->preview_source_root,0,&cd,&err)) {
        free(err); return rr_unknown("camera route requires Ryu collision data");
    }
    free(err);
    FdPlDatCharData *d=calc_arena_alloc(m->arena,sizeof *d);
    memset(d,0,sizeof *d); frame_data_from_char_data(0,&cd,d); c_data_free(&cd);
    calc_arena_on_free(m->arena,heal_data_free,d);
    int64_t row;
    if(!frame_data_map_get(&d->start,frame_data_ga_key(0,0),&row) || row<0 || (uint64_t)row>=d->rows.n)
        return rr_unknown("camera route rival has no standing animation");
    bool loop=false;
    for(size_t i=(size_t)row;i<d->rows.n;i++) if(d->rows.v[i].end&0x80) {
        int64_t next;
        loop=frame_data_map_get(&d->loop,(int64_t)i,&next) && next==row;
        m->preview_camera_rival_last=i; break;
    }
    if(!loop) return rr_unknown("camera route rival idle loop not bounded");
    m->preview_camera_rival_data=d;
    RrWork *e=m->preview_wall_target;
    e->cur=row;
    calc_map_set(e->fields,calc_sym("disp_dir"),calc_int(opts->facing^1));
    RrStatus st=rrf_fset(m,e,"pos.x",calc_f32(m->preview_corner_eye_x+sign*285.0f));
    if(st==RS_OK) st=rrf_fset(m,e,"pos.y",calc_f32(0.0f));
    if(st==RS_OK) st=rrf_fset(m,e,"scale.x",calc_f32(1.0f));
    if(st==RS_OK) st=rrf_fset(m,e,"scale.y",calc_f32(1.0f));
    return st;
}

RrStatus rr_camera_no_contact(RrMachine *m,RrWork *w)
{
    const FdPlDatCharData *d=m->data,*v=m->preview_camera_rival_data;
    RrWork *e=m->preview_wall_target;
    if(!v || !e || w->cur<0 || (uint64_t)w->cur>=d->rows.n || e->cur<0 ||
       m->preview_camera_rival_last>=v->rows.n) return rr_unknown("camera route collision row unknown");
    const CGFrame *r=&d->rows.v[w->cur];
    if(w==m->fighter && !(r->atck&0x80)) return RS_OK;
    if(r->box<0 || (uint64_t)r->box>=d->frame_boxes.n) return rr_unknown("camera route frame box unknown");
    const FrameBox *b=&d->frame_boxes.v[r->box];
    if(!(b->atck_box&0x1fff) && (int16_t)b->atck_box2<=0) return RS_OK;
    for(size_t i=(size_t)e->cur;i<=m->preview_camera_rival_last;i++) {
        RrContact c;
        RrStatus st=rr_contact_boxes(m,w,e,d,r->box,v,v->rows.v[i].box,&c);
        if(st!=RS_OK) return st;
        if(c.body_kind) return rr_unknown("camera route overlaps standing rival at tick %d",m->tick);
    }
    return RS_OK;
}

/* Pre-existing neutral Magneto flight at the outer wall, 120 source
 * height units above ground. pl_fly.c:53-72 leaves position unchanged;
 * pl_sub.c:1097-1106 permits this height above grounded Servbot. Test
 * every frame of the actual hover loop, not a fabricated absent rival. */
static RrStatus rr_lunch_setup(RrMachine *m,const RrRunOpts *opts,float sign)
{
    CharSourceData cd={0}; char *err=NULL;
    if(!c_data_load_character(m->preview_source_root,0x2c,&cd,&err)) {
        free(err); return rr_unknown("Lunch Rush requires Magneto hover collision data");
    }
    free(err);
    FdPlDatCharData *d=calc_arena_alloc(m->arena,sizeof *d);
    memset(d,0,sizeof *d); frame_data_from_char_data(0x2c,&cd,d); c_data_free(&cd);
    calc_arena_on_free(m->arena,heal_data_free,d);
    int64_t row;
    if(!frame_data_map_get(&d->start,frame_data_ga_key(26,1),&row) || row<0 || (uint64_t)row>=d->rows.n)
        return rr_unknown("Lunch Rush rival has no flight idle animation");
    bool loop=false;
    for(size_t i=(size_t)row;i<d->rows.n;i++) {
        if(d->rows.v[i].end&0x80) {
            int64_t next;
            loop=frame_data_map_get(&d->loop,(int64_t)i,&next) && next==row;
            m->preview_lunch_rival_last=i; break;
        }
    }
    if(!loop) return rr_unknown("Lunch Rush rival flight idle loop not bounded");
    m->preview_lunch_rival_data=d;
    RrWork *e=m->preview_wall_target;
    e->cur=row;
    calc_map_set(e->fields,calc_sym("pl_type"),calc_int(0x2c));
    calc_map_set(e->fields,calc_sym("disp_dir"),calc_int(opts->facing^1));
    RrStatus st=rrf_fset(m,e,"pos.x",calc_f32(m->preview_corner_eye_x+sign*285.0f));
    if(st==RS_OK) st=rrf_fset(m,e,"pos.y",calc_f32(120.0f*2.142857f));
    return st;
}

/* hit.c:87-126,230-262: exact unit-scale overlap test. All possible
 * neutral hover rows must miss every registered piece and fighter strike. */
RrStatus rr_lunch_no_contact(RrMachine *m,RrWork *w)
{
    const FdPlDatCharData *d=m->data,*v=m->preview_lunch_rival_data;
    RrWork *e=m->preview_wall_target;
    if(w->cur<0 || (uint64_t)w->cur>=d->rows.n || !v || !e || e->cur<0 ||
        m->preview_lunch_rival_last>=v->rows.n) return rr_unknown("Lunch Rush collision row unknown");
    const CGFrame *r=&d->rows.v[w->cur];
    if(w==m->fighter && !(r->atck&0x80)) return RS_OK;
    if(r->box<0 || (uint64_t)r->box>=d->frame_boxes.n) return rr_unknown("Lunch Rush attack frame box unknown");
    const FrameBox *a=&d->frame_boxes.v[r->box];
    int64_t hits[]={a->atck_box&0x1fff,(int16_t)a->atck_box2>0?a->atck_box2&0x1fff:0};
    if(!hits[0] && !hits[1]) return RS_OK;
    CalcVal x=rrf_fget(m,w,"pos.x"),y=rrf_fget(m,w,"pos.y"),ex=rrf_fget(m,e,"pos.x"),ey=rrf_fget(m,e,"pos.y");
    CalcVal sx=rrf_fget(m,w,"scale.x"),sy=rrf_fget(m,w,"scale.y");
    CalcVal dir=routine_run_work_get(w,calc_sym("disp_dir")),ed=routine_run_work_get(e,calc_sym("disp_dir"));
    if(x.kind!=CV_F32 || y.kind!=CV_F32 || ex.kind!=CV_F32 || ey.kind!=CV_F32 ||
       sx.kind!=CV_F32 || sy.kind!=CV_F32 || sx.u.f!=1.0f || sy.u.f!=1.0f ||
       dir.kind!=CV_INT || dir.u.i<0 || dir.u.i>1 || ed.kind!=CV_INT || ed.u.i<0 || ed.u.i>1 ||
       calc_set_has(w->poisoned,calc_sym("disp_dir"))) return rr_unknown("Lunch Rush collision geometry unknown");
    for(size_t i=0;i<2;i++) if(hits[i]) {
        if((uint64_t)hits[i]>=d->hit_boxes.n) return rr_unknown("Lunch Rush attack box out of bounds");
        const HitBox *h=&d->hit_boxes.v[hits[i]];
        for(size_t k=(size_t)e->cur;k<=m->preview_lunch_rival_last;k++) {
            int64_t db=v->rows.v[k].box;
            if(db<0 || (uint64_t)db>=v->frame_boxes.n) return rr_unknown("Lunch Rush rival box unknown");
            const FrameBox *b=&v->frame_boxes.v[db];
            int64_t bodies[]={b->body_box0&0x1fff,b->body_box1&0x1fff,b->body_box2&0x1fff,b->body_box3&0x1fff};
            for(size_t j=0;j<4;j++) if(bodies[j]) {
                if((uint64_t)bodies[j]>=v->hit_boxes.n) return rr_unknown("Lunch Rush body box out of bounds");
                const HitBox *g=&v->hit_boxes.v[bodies[j]];
                float dx=x.u.f+(dir.u.i?-h->x:h->x)*1.6666666f-ex.u.f-(ed.u.i?-g->x:g->x)*1.6666666f;
                float dy=y.u.f-h->y*2.142857f-ey.u.f+g->y*2.142857f;
                if(g->w && g->h && (g->w+h->w)*1.6666666f>fabsf(dx) && (g->h+h->h)*2.142857f>fabsf(dy))
                    return rr_unknown("Lunch Rush overlaps hovering rival at tick %d",m->tick);
            }
        }
    }
    return RS_OK;
}

static RrStatus rr_lunch_finish(RrMachine *m)
{
    if(!m->fx || calc_set_len(m->fx->lost) || m->preview_lunch_count!=41)
        return rr_unknown("Lunch Rush did not retain one line and forty pieces");
    RrLocal l={m->fighter};
    for(int i=0;i<4;i++) {
        char key[32]; snprintf(key,sizeof key,"piece_cnt.w[%d]",i);
        if(!routine_run_val_eq(routine_run_local_get(&l,calc_sym(key)),calc_int(0)))
            return rr_unknown("Lunch Rush piece pool not exhausted");
    }
    for(size_t i=0;i<41;i++) {
        RrWork *w=m->preview_lunch_works[i];
        if(!w || !w->fx || w->fx->linked ||
           !routine_run_val_eq(routine_run_work_get(w,calc_sym("master_w")),routine_run_val_work(m->fighter)) ||
           (i && !routine_run_val_eq(routine_run_work_get(w,calc_sym("type")),calc_int(40-i))) ||
           (!i && !routine_run_val_eq(routine_run_work_get(w,calc_sym("timer1")),calc_int(-1))))
            return rr_unknown("Lunch Rush line or piece ownership/lifetime incomplete");
    }
    /* 480 remaining flight ticks at entry, conservatively charge the
     * entire modeled move and any freeze ticks against the timer. */
    if(m->tick<=0 || (uint64_t)m->tick+m->freeze_ticks.n>=480)
        return rr_unknown("Lunch Rush outlasts reviewed hover scenario");
    return RS_OK;
}

/* The point teammate calls Jill while walking back; the rival stands
 * at the opposite x=80. The point releases back at the assist landing.
 * change_delay copies the point position, then pl_assist_in_set and
 * act_change_assist_move integrate the entrance until ground contact.
 * The two initial positions are explicit scenario inputs, not game defaults. */
static RrStatus rr_heal_setup(RrMachine *m, const RrRunOpts *opts)
{
    CharSourceData cd={0};
    char *err=NULL;
    if (!c_data_load_character(calc_root(),0,&cd,&err)) {
        free(err);
        return rr_unknown("Heal requires Ryu teammate animation and collision data");
    }
    free(err);
    FdPlDatCharData *d=calc_arena_alloc(m->arena,sizeof *d);
    memset(d,0,sizeof *d);
    frame_data_from_char_data(0,&cd,d);
    c_data_free(&cd);
    calc_arena_on_free(m->arena,heal_data_free,d);
    m->preview_heal_data=d;
    int64_t row;
    if (!frame_data_map_get(&d->start,frame_data_ga_key(0,0),&row) ||
        row<0 || (uint64_t)row>=d->rows.n)
        return rr_unknown("Heal requires standing teammate animation");
    /* Ryu's release from back-walk selects stand 5, an alias of
     * stand 0 (data/char_00.c). All its idle frames have the same
     * body box; otherwise a fixed collision row is not sufficient. */
    int64_t release;
    if(!frame_data_map_get(&d->start,frame_data_ga_key(0,5),&release) || release!=row)
        return rr_unknown("Heal teammate no longer uses the reviewed standing alias");
    bool loop=false;
    for(size_t i=(size_t)row;i<d->rows.n;i++) {
        if(d->rows.v[i].box!=d->rows.v[row].box)
            return rr_unknown("Heal teammate idle collision changes during the scenario");
        if(d->rows.v[i].end&0x80) {
            int64_t next;
            loop=frame_data_map_get(&d->loop,(int64_t)i,&next) && next==row;
            break;
        }
    }
    if(!loop) return rr_unknown("Heal requires a bounded standing animation loop");
    CharPropsInts table={0}; SrcPatchErr te={0};
    bool ok=char_props_table_values(m->preview_source_root,"src/chrdef.c","change_in_ofs_tbl",&table,&te) &&
        table.n==59*3 && table.v[0x11*3]>=-384 && table.v[0x11*3]<=384;
    float offset=ok ? (float)table.v[0x11*3]*1.6666666f : 0.0f;
    VEC_FREE(&table); src_patch_err_free(&te);
    if (!ok) return rr_unknown("Heal requires bounded assist entry offset");
    CharPropsInts rates={0}; SrcPatchErr re={0};
    ok=char_props_table_values(m->preview_source_root,"src/chrmove.c","walk_spd_tbl",&rates,&re) &&
        rates.n==59*2 && rates.v[1]<0 && rates.v[1]>=INT16_MIN;
    float back=ok ? (float)rates.v[1]*1.6666666f/256.0f : 0.0f;
    VEC_FREE(&rates); src_patch_err_free(&re);
    if(!ok) return rr_unknown("Heal requires the teammate's backward walk rate");
    float sign=opts->facing ? 1.0f : -1.0f;
    float point=-80.0f*sign, x=point-sign*(offset+640.0f);
    float y=64.0f*2.142857f, ay=-0.75f*2.142857f;
    float sy=-y/20.0f-ay*20.0f/2.0f;
    float sx=sign*640.0f/21.0f;
    unsigned t=0;
    /* pl_sub.c:836-855, pl_main.c:477-495: ordinary Ryu is
     * already walking, with no speed-up, acceleration or guard.
     * His point position changes during the 21 entrance updates. */
    do { x+=sx; y+=sy; sy+=ay; point+=sign*back; ++t; } while (y>0 && t<120);
    if (y>0 || x<-285.0f || x>285.0f || point<-285.0f || point>285.0f)
        return rr_unknown("Heal assist entry leaves the selected interior-screen scenario");
    RrWork *p=routine_run_work_new(m->arena,calc_sym("heal_teammate"),NULL);
    VEC_PUSH(&m->works,p);
    m->preview_heal_partner=p;
    p->cur=row;
    calc_map_set(p->fields,calc_sym("pl_type"),calc_int(0));
    calc_map_set(p->fields,calc_sym("pl_no"),calc_int(0));
    calc_map_set(p->fields,calc_sym("team_no"),calc_int(0));
    calc_map_set(p->fields,calc_sym("disp_dir"),calc_int(opts->facing));
    /* Explicit recoverable-health scenario: 100 live, 200 recoverable (VITAL_MAX). */
    calc_map_set(p->fields,calc_sym("vital_new"),calc_int(100));
    calc_map_set(p->fields,calc_sym("vital_red"),calc_int(ENGINE_VITAL_MAX));
    const char *fields[]={"pos.y","pos.z","ground_y"};
    RrStatus st=rrf_fset(m,p,"pos.x",calc_f32(point));
    if(st==RS_OK)st=rrf_fset(m,m->fighter,"pos.x",calc_f32(x));
    for(size_t i=0;i<sizeof fields/sizeof *fields && st==RS_OK;i++) {
        st=rrf_fset(m,p,fields[i],calc_f32(0.0f));
        if(st==RS_OK)st=rrf_fset(m,m->fighter,fields[i],calc_f32(0.0f));
    }
    if(st==RS_OK)st=rrf_fset(m,m->fighter,"scale.x",calc_f32(1.0f));
    if(st==RS_OK)st=rrf_fset(m,m->fighter,"scale.y",calc_f32(1.0f));
    if(st==RS_OK)st=rrf_fset(m,m->fighter,"scale.z",calc_f32(1.0f));
    if(st==RS_OK)st=rrf_fset(m,p,"scale.x",calc_f32(1.0f));
    if(st==RS_OK)st=rrf_fset(m,p,"scale.y",calc_f32(1.0f));
    return st;
}

PyRe *rr_assign_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("(?<![=!<>])=(?!=)", 0);
    return re;
}
PyRe *rr_step_re(void)
{
    static PyRe *re;
    if (!re) re = pyre_cached("\\+\\+|--", 0);
    return re;
}

bool rr_is_keyword(const char *name)
{
    static const char *const kws[] = {"if", "else", "while", "for", "switch", "sizeof", "do"};
    for (size_t i = 0; i < sizeof kws / sizeof kws[0]; i++)
        if (!strcmp(kws[i], name)) return true;
    return false;
}

RrRunOpts routine_run_opts_default(void)
{
    RrRunOpts o;
    memset(&o, 0, sizeof o);
    o.limit = 600;
    o.airborne = -1;
    return o;
}

static RrStatus rr_guard_hit(RrMachine *m)
{
    RrWork *f = m->fighter;
    CalcSym hf = calc_sym("hit_flag");
    CalcSym hs = calc_sym("hit_stop");
    calc_map_set(f->fields, hf, calc_int(ROUTINE_RUN_HIT_GUARDED));
    calc_set_discard(f->poisoned, hf);
    for (int32_t left = m->guard_stop; left > 0; left--) {
        RrStatus st;
        calc_map_set(f->fields, hs, calc_int(left));
        if ((st = rr_run_main(m)) != RS_OK) return st;
    }
    calc_map_set(f->fields, hs, calc_int(0));
    return RS_OK;
}

RrStatus rr_record_freeze_tick(RrMachine *m)
{
    RrWork *fighter = m->fighter;
    CalcVal gv, nv;
    const CGFrame *row;
    RrRunTick rt;
    if (!m->preview) return RS_OK;
    if (fighter->cur < 0 || (size_t)fighter->cur >= m->data->rows.n)
        return rr_unknown("the freeze displays no animation");
    gv = routine_run_work_get(fighter, calc_sym("char_no.b.grp"));
    nv = routine_run_work_get(fighter, calc_sym("char_no.b.no"));
    row = &m->data->rows.v[fighter->cur];
    rt = (RrRunTick){m->tick, gv.kind == CV_INT ? (int32_t)gv.u.i : 0,
                    nv.kind == CV_INT ? (int32_t)nv.u.i : 0, fighter->cur, (int32_t)row->box};
    VEC_PUSH(&m->freeze_ticks, rt);
    return RS_OK;
}

/* pl_act.c:167-229,1029-1038, pl_pbgc.c:79-105.
 * A new button is pressed on the earliest unfrozen tick whose current
 * animation permits chaining after contact. Use the actual retained table,
 * never a separately initialized animation or a hardcoded chain number.
 * The selected route is standing and neutral after its back+P starter;
 * there is no rival throw overlap, speed-up, or alternate cancel rule. */
static RrStatus rr_combo_cancel(RrMachine *m, const char *init, const RrComboStep *next, bool *taken)
{
    RrWork *f = m->fighter;
    CalcVal v, arg = routine_run_val_work(f), dummy;
    RrStatus st;
    *taken = false;
    const char *inhibitors[] = {"auto_guard_timer", "atck_ng_timer"};
    for (size_t i = 0; i < sizeof inhibitors / sizeof *inhibitors; i++) {
        if ((st = routine_run_read(m, arg, calc_sym(inhibitors[i]), &v)) != RS_OK) return st;
        if (v.kind != CV_INT) return rr_unknown("combo attack eligibility is unknown");
        if (v.u.i) return RS_OK;
    }
    if ((st = routine_run_read(m, arg, calc_sym("hit_flag"), &v)) != RS_OK) return st;
    if (v.kind != CV_INT) return rr_unknown("combo contact state is unknown");
    if (!v.u.i) return RS_OK;
    if ((st = routine_run_read(m, arg, calc_sym("cg_atck_flag"), &v)) != RS_OK) return st;
    if (v.kind != CV_INT) return rr_unknown("combo cancel phase is unknown");
    if (v.u.i & 0x20) return RS_OK; /* CG_ATCK_NG */
    if (!routine_run_val_eq(routine_run_work_get(f, calc_sym("act_st")), calc_int(20)) ||
        !routine_run_val_eq(routine_run_work_get(f, calc_sym("pl_stance")), calc_int(0)))
        return rr_unknown("combo cancel needs a standing normal attack");
    CalcMap *vars = calc_map_new();
    calc_map_set(vars, calc_sym("pl_w"), arg);
    char expr[40];
    snprintf(expr, sizeof expr, "pl_w->chain_tbl[%u]", next->button);
    st = routine_run_ev_text(m, expr, vars, NULL, &v);
    calc_map_free(vars);
    if (st != RS_OK) return st;
    if (v.kind != CV_INT || v.u.i < 3 || v.u.i > 127)
        return rr_unknown("combo input is not a target-combo entry of the active chain table");
    int64_t nml = v.u.i;
    if ((st = routine_run_read(m, arg, calc_sym("jump_atk_cnt"), &v)) != RS_OK) return st;
    if (v.kind != CV_INT) return rr_unknown("combo jump allowance is unknown");
    int64_t values[] = {nml, 0, next->button >= 2, next->button & 1, 0, 0, 0, 0, 0, 20, v.u.i | 0x11, 0};
    const char *names[] = {"nml_no", "atck_lever", "atck_pk", "atck_level", "atck_type",
                           "routine_2", "routine_3", "pl_stop_new", "pl_stop_now", "old_act_st", "jump_atk_cnt", "routine_1"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        CalcSym name = calc_sym(names[i]);
        if ((st = routine_run_work_set(m, f, name, calc_int(values[i]))) != RS_OK) return st;
        calc_set_discard(f->poisoned, name);
    }
    /* atck_type_set snaps a standing fighter to ground before setup. */
    CalcVal ground = rrf_fget(m, f, "ground_y");
    if (ground.kind != CV_F32) return rr_unknown("combo ground is unknown");
    if ((st = rrf_fset(m, f, "pos.y", ground)) != RS_OK) return st;
    if ((st = routine_run_call(m, f, calc_sym(init), &arg, 1, &dummy)) != RS_OK) return st;
    if (!routine_run_val_eq(routine_run_work_get(f, calc_sym("hit_flag")), calc_int(0)))
        return rr_unknown("combo entry did not reset contact");
    *taken = true;
    return RS_OK;
}

static RrStatus rr_combo_check_entry(RrMachine *m, const RrComboStep *step)
{
    RrWork *f = m->fighter;
    const char *names[] = {"char_no.b.grp", "char_no.b.no", "atck_no"};
    int64_t expected[] = {step->group, step->anim, step->atck};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        CalcSym name = calc_sym(names[i]);
        if (calc_set_has(f->poisoned, name) ||
            !routine_run_val_eq(routine_run_work_get(f, name), calc_int(expected[i])))
            return rr_unknown("combo entry did not select expected animation and attack");
    }
    return RS_OK;
}

/* hit.c:64-98,148-151 and pl_dmg.c:178-180,650-661. An explicit
 * blocking player overlaps the first active attack box of each
 * prerequisite. Stop length is the selected attack's actual hit data.
 * pl_main.c:233-244 and pl_sub.c:1606-1628 run character main and
 * animation jump during stop, without calling the ordinary attack action. */
static RrStatus rr_combo_contact(RrMachine *m, const RrComboStep *step, bool *contact)
{
    RrWork *f = m->fighter;
    RrStatus st;
    if (*contact) return RS_OK;
    const CGFrame *row = &m->data->rows.v[f->cur];
    FrameBox box = frame_data_frame_box(m->data, row->box);
    if (!(row->atck & 0x80) || (!(box.atck_box & 0x1fff) &&
        !(box.atck_box2 > 0 && box.atck_box2 < 0x8000 && (box.atck_box2 & 0x1fff))))
        return RS_OK;
    if ((st = rr_combo_check_entry(m, step)) != RS_OK) return st;
    const HitData *hit = frame_data_hit(m->data, step->atck & 0x7f);
    if (!hit || hit->hit_stop < 0 || hit->hit_stop > 255 || (hit->atck_kind & 8))
        return rr_unknown("combo contact has no valid hit-stop data");
    /* guard_ng_ck records the prospective damage reaction even when the
     * training dummy guards. guard_char_set then leaves it in PL_NORM.
     * The actual damage reaction and rival position are not simulated. */
    calc_map_set(m->preview_combo_target->fields, calc_sym("dm_no"),
                 calc_int(hit->damage_type & 0x1f));
    calc_map_set(m->preview_combo_target->fields, calc_sym("dm_hit_w"), routine_run_val_work(f));
    CalcSym hf = calc_sym("hit_flag"), hs = calc_sym("hit_stop");
    if (!routine_run_val_eq(routine_run_work_get(f, hf), calc_int(0)))
        return rr_unknown("combo contact is already set");
    calc_map_set(f->fields, hf, calc_int(ROUTINE_RUN_HIT_GUARDED));
    calc_set_discard(f->poisoned, hf);
    for (int64_t left = hit->hit_stop; left > 0; left--) {
        calc_map_set(f->fields, hs, calc_int(left));
        if ((st = rr_run_main(m)) != RS_OK ||
            (st = routine_run_frame_jump(m, f)) != RS_OK ||
            (st = rr_record_freeze_tick(m)) != RS_OK) return st;
    }
    calc_map_set(f->fields, hs, calc_int(0));
    *contact = true;
    return RS_OK;
}

static RrStatus rr_run_ticks(RrMachine *m, CalcSym entry, const char *normal_init, unsigned range, unsigned wall_action,
                             const RrRunOpts *opts, int32_t limit, int32_t *total_out)
{
    const RrComboRoute *combo = opts->preview_combo;
    bool return_to_cling = wall_action == 3 || wall_action == 5 || wall_action == 6;
    RrWork *fighter = m->fighter;
    SmapVal fv;
    StrList params;
    size_t nparams;
    CalcSym s_hs = calc_sym("hit_stop");
    CalcSym s_grp = calc_sym("char_no.b.grp");
    CalcSym s_no = calc_sym("char_no.b.no");
    CalcSym s_hf = calc_sym("hit_flag");
    CalcSym s_prm = calc_sym("cg_prm");
    size_t combo_step = 0;
    bool combo_contact = false;

    if (!smap_get(m->funcs, entry, &fv)) return rr_unknown("no routine %s", entry);
    params = code_timing_params(fv.p);
    nparams = params.n;
    strlist_free(&params);
    if (opts->preview && opts->preview_throw_opponent) {
        const CtNode *tree = NULL;
        if (!m->main || !smap_get(m->funcs,m->main,&fv) ||
            code_timing_tree(fv.p,&tree) != CT_OK || !tree ||
            tree->kind != CTK_BLOCK ||
            (tree->items.n && !(opts->preview_fresh_entry &&
              (opts->airborne == 1 || routine_run_command_throw_supported(m->data->char_id,
                 opts->preview_throw_button,opts->preview_throw_no) ||
               (opts->preview_throw_button==2 &&
                ((m->data->char_id==1 && opts->preview_throw_no==2) ||
                 (m->data->char_id==6 && opts->preview_throw_no==1)))))))
            return rr_unknown("ground throw requires a reviewed empty character main");
        /* pl1c_tlocal_init clears both these members. No Hyper Mega
         * Man install or shake from prior damage in this fresh context. */
        if (opts->airborne == 1 && opts->preview_fresh_entry && m->data->char_id == 0x1c) {
            calc_map_set(fighter->local, calc_sym("sp_time"), calc_int(0));
            calc_map_set(fighter->local, calc_sym("shake_flag"), calc_int(0));
        }
    }

    for (int32_t t = 1; t <= limit; t++) {
        CalcVal args[2];
        size_t nargs = 1;
        RrStatus st;
        m->tick = t;
        if (m->flash_tick.kind != CV_NONE && m->stop_lo <= t && t <= m->stop_hi) {
            VEC_PUSH(&m->uncounted, t);
        }
        {
            size_t it = 0;
            const char *pk;
            SmapVal pv;
            while (smap_next(m->pending, &it, &pk, &pv)) calc_set_add(fighter->poisoned, calc_sym(pk));
        }
        /* pl_sub.c:pl_sw_set copies the preceding raw held input to
         * pl_last_lvbt. After the command's three-tick unknown hold
         * window, the released-input Storm neutral-jump route has a
         * known previous tick too. Do not invent the initial UP edge
         * or apply this to button-mash/assist/other input histories. */
        if (m->preview_jump && m->data->char_id == 0x2a && !m->presses &&
            m->has_held_switch && !m->held_switch && !m->preview_assist &&
            t > ROUTINE_RUN_HOLD_TICKS + 1)
            routine_run_work_base_set(fighter, calc_sym("pl_last_lvbt"), calc_int(0));
        args[0] = routine_run_val_work(fighter);
        if (nparams > 1) {
            args[1] = routine_run_val_local(routine_run_local_new(m->arena, fighter));
            nargs = 2;
        }
        if (m->bee && (st = rr_bee_before(m, t)) != RS_OK) return st;
        st = rr_run_main(m);
        if (combo && m->main_failed) return rr_unknown("combo character main could not execute");
        if (opts->preview_throw_opponent && m->main_failed)
            return rr_unknown("ground throw character main could not execute");
        /* pl_main.c resets this after TBL_MAIN and before the action routine. */
        if (st == RS_OK && (m->preview_jump || m->preview_drill_cmd || (m->preview_corner_whiff && m->preview_assist &&
            m->data->char_id == 0x07 && opts->assist_sp_type == 1))) {
            calc_set_discard(fighter->poisoned, calc_sym("jump_move_flag"));
            st = routine_run_work_set(m, fighter, calc_sym("jump_move_flag"), calc_int(0));
        }
        if (st == RS_OK && m->maximum) st = rr_maximum_before(m, t);
        bool stopped = false;
        if (st == RS_OK) {
            CalcVal hs = routine_run_work_get(fighter, s_hs);
            if (m->maximum) st = rr_maximum_hit_stop(m, &stopped);
            else if ((m->preview_throw_target || m->bee || m->preview_coil) && hs.kind == CV_INT && hs.u.i > 0 && !calc_set_has(fighter->poisoned, s_hs)) {
                /* pl_main.c:237-244: catch_flag only for a fighter in PL_CATCH, which the throw model's always is. */
                stopped = true;
                st = routine_run_work_set(m, fighter, s_hs, calc_int(hs.u.i - 1));
                if (st == RS_OK) st = routine_run_frame_jump(m, fighter);
                if (st == RS_OK && (m->preview_throw_target ||
                    routine_run_val_eq(routine_run_work_get(fighter, calc_sym("routine_1")), calc_int(1))))
                    st = routine_run_work_set(m, fighter, calc_sym("catch_flag"), calc_int(1));
            } else if (calc_set_has(fighter->poisoned, s_hs) || !routine_run_val_eq(hs, calc_int(0))) {
                st = rr_unknown("a hit stop the run does not hold at 0");
            }
        }
        if (st == RS_OK && !stopped) {
            CalcVal dummy;
            if (t == 1 && opts->preview && opts->preview_throw_opponent) st = rr_ground_throw_start(m, opts);
            else if (t == 1 && normal_init) {
                m->preview_range = range;
                st = routine_run_call(m, fighter, calc_sym(normal_init), args, 1, &dummy);
                m->preview_range = 0;
                if (st == RS_OK && combo) st = rr_combo_check_entry(m, &combo->steps[0]);
            } else {
                bool taken = false;
                if (combo && combo_contact && combo_step + 1 < combo->n) {
                    st = rr_combo_cancel(m, normal_init, &combo->steps[combo_step + 1], &taken);
                    if (st == RS_OK && taken) {
                        combo_step++;
                        combo_contact = false;
                        st = rr_combo_check_entry(m, &combo->steps[combo_step]);
                    }
                }
                if (st == RS_OK && !taken) {
                    m->preview_normal_step = opts->preview_normal_continuations && normal_init && !combo;
                    st = routine_run_call(m, fighter, entry, args, nargs, &dummy);
                    m->preview_normal_step = false;
                }
            }
        }
        if (st == RS_OK && m->preview_coil) st = rr_coil_after_main(m); /* routine_run_coil.c */
        if (st == RS_MOVE_END) {
            /* Hyper Grav: the fighter's move is over, the magnets (and the held opponent) are not. Run the
             * surviving effect works to Push_work; this does not change the fighter's busy time. */
            if (m->grav && (st = rr_grav_tail(m, t, limit)) != RS_OK) return st;
            if (m->bee && (st = rr_bee_end(m, t)) != RS_OK) return st;
            if (m->preview_heal_partner) {
                CalcSym stem=calc_sym("pls11_00");
                bool spawned=false;
                if (!m->preview_heal_applied ||
                    !routine_run_val_eq(routine_run_work_get(m->preview_heal_partner,calc_sym("vital_new")),calc_int(110)) ||
                    !m->fx || calc_set_has(m->fx->lost,stem))
                    return rr_unknown("Heal did not restore teammate vitality and preserve its effect");
                for(size_t i=0;i<m->fx->spawned.n;i++)
                    if(m->fx->spawned.v[i].stem==stem && m->fx->spawned.v[i].exact &&
                       m->fx->spawned.v[i].has_shot_type && m->fx->spawned.v[i].shot_type==8) spawned=true;
                if(!spawned) return rr_unknown("Heal did not spawn its source effect");
                /* The short sprite intentionally outlasts Jill's recovery.
                 * pls11_00_heal_move only advances its own animation and
                 * frees itself on END. Finish that actual source work,
                 * without adding its tail to the fighter's busy time. */
                RrWork *tail=NULL;
                for(size_t i=0;i<=RRX_W_DM;i++) {
                    for(RrWork *w=m->fx->top[i];w;w=w->fx->behind) {
                        if(tail || w->fx->stem!=stem ||
                           !routine_run_val_eq(routine_run_work_get(w,calc_sym("type")),calc_int(8)) ||
                           !routine_run_val_eq(routine_run_work_get(w,calc_sym("routine_0")),calc_int(1)))
                            return rr_unknown("unexpected work after Heal recovery");
                        tail=w;
                    }
                }
                if(tail) {
                    const RrxFile *file=routine_run_effects_file("pls11_00");
                    if(!file) return rr_unknown("Heal effect source unavailable");
                    for(int32_t end=t;tail->fx->linked && end<=limit;end++) {
                        m->tick=end;
                        CalcVal arg=routine_run_val_work(tail),dummy;
                        RrStatus step=rrx_in_file_call(m,m->fx,file,tail,calc_sym("pls11_00_main"),&arg,1,&dummy);
                        if(step!=RS_OK) return step;
                    }
                    m->tick=t;
                    if(tail->fx->linked || calc_set_has(m->fx->lost,stem))
                        return rr_unknown("Heal effect did not reach its source free routine");
                }
            }
            if(m->preview_lunch_rival_data && (st=rr_lunch_finish(m))!=RS_OK) return st;
            if (m->maximum && (st = rr_maximum_finish(m, t)) != RS_OK) return st;
            if (m->preview_dynamic_camera && m->data->char_id==0x0c && !strcmp(entry,"sp_maximum")) {
                CalcSym stem=calc_sym("dm00_05");
                unsigned count=0, owned=0;
                if(!m->fx || calc_set_has(m->fx->lost,stem)) return rr_unknown("Maximum Spider edge work was lost");
                for(size_t i=0;i<m->fx->spawned.n;i++) {
                    const RrxSpawned *s=&m->fx->spawned.v[i];
                    if(s->stem!=stem) continue;
                    if(!s->exact) return rr_unknown("Maximum Spider edge work was not constructed");
                    count++;
                }
                for(size_t i=0;i<m->spawned.n;i++) {
                    RrWork *w=m->spawned.v[i];
                    if(!w->fx || w->fx->stem!=stem) continue;
                    if(w->fx->kind!=RRX_W_DM || w->fx->linked ||
                       !routine_run_val_eq(routine_run_work_get(w,calc_sym("master_w")),routine_run_val_work(fighter)))
                        return rr_unknown("Maximum Spider edge work ownership or cleanup failed");
                    owned++;
                }
                if(count!=1 || owned!=1) return rr_unknown("Maximum Spider requires its exact edge work");
            }
            if (m->preview_dynamic_camera && m->data->char_id==0x04 && !strcmp(entry,"sp_illusion")) {
                CalcSym stem=calc_sym("shl04_05");
                unsigned types=0, count=0;
                if(!m->fx || calc_set_has(m->fx->lost,stem)) return rr_unknown("Pharaoh Illusion hand lifecycle was lost");
                for(size_t i=0;i<m->fx->spawned.n;i++) {
                    const RrxSpawned *s=&m->fx->spawned.v[i];
                    if(s->stem!=stem) continue;
                    if(!s->exact || !s->has_shot_type || s->shot_type<0 || s->shot_type>1)
                        return rr_unknown("Pharaoh Illusion hand identity unknown");
                    types|=1u<<(unsigned)s->shot_type;
                    count++;
                }
                if(count!=2 || types!=3) return rr_unknown("Pharaoh Illusion requires both hands");
                for(size_t i=0;i<=RRX_W_DM;i++)
                    for(RrWork *w=m->fx->top[i];w;w=w->fx->behind)
                        if(w->fx->stem==stem) return rr_unknown("Pharaoh Illusion hand still live at recovery");
            }
            if (m->preview && m->data->char_id == 0x36 && !strcmp(entry,"sp_soul")) {
                const char *stems[]={"shl36_04","pls36_03"};
                for (size_t s=0;s<sizeof stems/sizeof *stems;s++) {
                    CalcSym stem=calc_sym(stems[s]);
                    bool spawned=false;
                    if (!m->fx || calc_set_has(m->fx->lost,stem))
                        return rr_unknown("Soul Gem hand or circle lifecycle was lost");
                    for (size_t i=0;i<m->fx->spawned.n;i++)
                        if (m->fx->spawned.v[i].stem==stem && m->fx->spawned.v[i].exact) spawned=true;
                    if (!spawned) return rr_unknown("Soul Gem did not spawn its source effect");
                    for (size_t i=0;i<=RRX_W_DM;i++)
                        for (RrWork *w=m->fx->top[i];w;w=w->fx->behind)
                            if (w->fx->stem==stem) return rr_unknown("Soul Gem still has live effect work at move end");
                }
            }
            if (m->preview_corner_whiff && m->data->char_id == 0x30 && !strcmp(entry,"pl30_sp_atck") &&
                ((opts->assist_init && opts->assist_sp_type == 4) || (!opts->assist_init && opts->has_sp_type && opts->sp_type == 4))) {
                /* Strike is modeled only if the real chain was created,
                 * executed without lost work and completely freed. */
                CalcSym stem = calc_sym("shl30_03");
                bool spawned = false;
                if (!m->fx || calc_set_has(m->fx->lost,stem)) return rr_unknown("Strike chain lifecycle was lost");
                for (size_t i = 0; i < m->fx->spawned.n; i++)
                    if (m->fx->spawned.v[i].stem == stem && m->fx->spawned.v[i].exact) spawned = true;
                if (!spawned) return rr_unknown("Strike chain was not spawned");
                for (size_t i = 0; i <= RRX_W_DM; i++)
                    for (RrWork *w = m->fx->top[i]; w; w = w->fx->behind)
                        if (w->fx->stem == stem) return rr_unknown("Strike chain still has live work at move end");
            }
            if (m->preview && m->data->char_id == 0x30 && !strcmp(entry,"pl30_sp_atck") &&
                ((opts->assist_init && opts->assist_sp_type == 2) || (!opts->assist_init && opts->has_sp_type && (opts->sp_type == 2 || opts->sp_type == 3)))) {
                CalcSym stem = calc_sym("shl30_01");
                bool spawned = false;
                if (!m->fx || calc_set_has(m->fx->lost,stem) || calc_set_has(m->fx->lost,calc_sym("pls30_00"))) return rr_unknown("Coil chain or ground effect lifecycle was lost");
                for (size_t i = 0; i < m->fx->spawned.n; i++)
                    if (m->fx->spawned.v[i].stem == stem && m->fx->spawned.v[i].exact) spawned = true;
                if (!spawned) return rr_unknown("Coil chain was not spawned");
                for (size_t i = 0; i <= RRX_W_DM; i++)
                    for (RrWork *w = m->fx->top[i]; w; w = w->fx->behind)
                        if (w->fx->stem == stem || !strcmp(w->fx->stem,"pls30_00")) return rr_unknown("Coil chain or ground effect still has live work at move end");
            }
            if (m->preview_coil && (st = rr_coil_finish(m)) != RS_OK) return st;
            if (m->preview_throw_target && !m->preview_throw_released) {
                /* s_pl10.c:2510-2518 can release and return to jump on
                 * the same tick. pl_caught (pl_main.c:1739-1741) handles
                 * an explicit release before inspecting the hold flag.
                 * Only blow release has no additional attacker hit stop. */
                CalcVal type = routine_run_work_get(m->preview_throw_target, calc_sym("catch_type"));
                if (type.kind == CV_INT && type.u.i == 1) {
                    RrStatus release = rr_ground_throw_tick(m);
                    if (release != RS_OK) return release;
                }
                if (!m->preview_throw_released) return rr_unknown("ground throw ended without a modeled victim release");
            }
            if (combo && combo_step + 1 != combo->n)
                return rr_unknown("combo ends before all requested inputs can cancel");
            if (return_to_cling) return rr_unknown("wall attack leaves the wall rather than returning to cling");
            if (m->flash_tick.kind != CV_NONE && m->stop_hi >= t) {
                return rr_unknown("the move ends inside the freeze");
            }
            /* Preview only: the shots that outlive the move, stepped alone; changes nothing above. */
            rrx_shot_tail(m, t);
            *total_out = t - 1;
            return RS_OK;
        }
        if (st != RS_OK) return st;
        if (opts->preview_normal_continuations &&
            (calc_set_has(fighter->poisoned, calc_sym("act_st")) ||
             calc_set_has(fighter->poisoned, calc_sym("routine_1")) ||
             !routine_run_val_eq(routine_run_work_get(fighter, calc_sym("act_st")), calc_int(20)) ||
             !routine_run_val_eq(routine_run_work_get(fighter, calc_sym("routine_1")), calc_int(0))))
            return rr_unknown("normal continuation left its original action before completion");
        if (m->preview_throw_target && (st = rr_ground_throw_tick(m)) != RS_OK) return st;
        if (m->bee && (st = rr_bee_after(m, t, stopped)) != RS_OK) return st;
        if (m->preview_coil && (st = rr_coil_victim_tick(m)) != RS_OK) return st;
        if (wall_action == 5) {
            /* pl_main.c:275, pl_sub.c:1108-1120: after the action,
             * clamp to the ordinary walls and publish contact for the
             * next tick. Fixed camera X mode, no wide-wall or fly screen. */
            CalcVal x = rrf_fget(m, fighter, "pos.x");
            if (x.kind != CV_F32) return rr_unknown("wall dash has unknown horizontal position");
            int64_t flag = 0;
            if (x.u.f <= -285.0f) { x = calc_f32(-285.0f); flag = 2; }
            else if (x.u.f >= 285.0f) { x = calc_f32(285.0f); flag = 1; }
            if ((st = rrf_fset(m, fighter, "pos.x", x)) != RS_OK ||
                (st = routine_run_work_set(m, fighter, calc_sym("wall_flag"), calc_int(flag))) != RS_OK) return st;
        }
        if (m->preview_corner_whiff && !rr_maximum_skips_wall(m, stopped)) {
            /* pl_main.c:271-276 and pl_sub.c:1089-1120. These routes
             * use ordinary screen walls. Refuse a flight or timer change
             * rather than silently imposing the ordinary clamp. */
            const char *flags[] = {"wall_ng_timer", "wall_wide_timer", "fly_flag"};
            for (size_t i = 0; i < sizeof flags / sizeof *flags; i++) {
                CalcSym f = calc_sym(flags[i]);
                if (calc_set_has(fighter->poisoned, f) ||
                    !routine_run_val_eq(routine_run_work_get(fighter, f), calc_int(0)))
                    return rr_unknown("corner whiff leaves ordinary wall context");
            }
            CalcVal x = rrf_fget(m, fighter, "pos.x");
            if (x.kind != CV_F32 || x.u.f < -100000.0f || x.u.f > 100000.0f)
                return rr_unknown("corner whiff has unknown or invalid horizontal position");
            float left = m->preview_corner_eye_x - 285.0f;
            float right = m->preview_corner_eye_x + 285.0f;
            int64_t flag = 0;
            /* The original compares Sint32 coordinates, then clamps
             * to the floating point edge. */
            if ((int32_t)x.u.f <= (int32_t)left) { x = calc_f32(left); flag = 2; }
            else if ((int32_t)x.u.f >= (int32_t)right) { x = calc_f32(right); flag = 1; }
            if ((st = rrf_fset(m, fighter, "pos.x", x)) != RS_OK ||
                (st = routine_run_work_set(m, fighter, calc_sym("wall_flag"), calc_int(flag))) != RS_OK) return st;
        }
        if (m->maximum && (st = rr_maximum_after(m, t, stopped)) != RS_OK) return st;
        if (fighter->cur < 0) return rr_unknown("the move sets no animation");
        {
            const CGFrame *row = &m->data->rows.v[fighter->cur];
            CalcVal gv = routine_run_work_get(fighter, s_grp);
            CalcVal nv = routine_run_work_get(fighter, s_no);
            int32_t grp = (gv.kind == CV_INT && gv.u.i) ? (int32_t)gv.u.i : 0;
            int32_t no = (nv.kind == CV_INT && nv.u.i) ? (int32_t)nv.u.i : 0;
            RrRunTick rt = {t, grp, no, fighter->cur, (int32_t)row->box};
            VEC_PUSH(&m->ticks, rt);
        }
        for (size_t i = 0; i < m->hooks->after_fighter.n; i++) {
            if ((st = m->hooks->after_fighter.v[i](m, t)) != RS_OK) return st;
        }
        if (combo && combo_step + 1 < combo->n &&
            (st = rr_combo_contact(m, &combo->steps[combo_step], &combo_contact)) != RS_OK)
            return st;
        /* sp_stick_chg changes the substate but does not select the idle
         * animation until the NEXT tick. Retain the actual displayed row
         * on the transition tick, then stop before stick_wait_init. */
        if (return_to_cling && (calc_set_has(fighter->poisoned, calc_sym("timer1")) ||
                           calc_set_has(fighter->poisoned, calc_sym("routine_3")) ||
                           calc_set_has(fighter->poisoned, calc_sym("routine_2"))))
            return rr_unknown("wall return-to-cling state is unknown");
        if (return_to_cling && routine_run_val_eq(routine_run_work_get(fighter, calc_sym("timer1")), calc_int(0)) &&
            routine_run_val_eq(routine_run_work_get(fighter, calc_sym("routine_3")), calc_int(0)) &&
            routine_run_val_eq(routine_run_work_get(fighter, calc_sym("routine_2")), calc_int(3))) {
            *total_out = t;
            return RS_OK;
        }
        if (m->has_guard) {
            if (t == m->guard_tick) {
                if ((st = rr_guard_hit(m)) != RS_OK) return st;
            } else if (t > m->guard_tick && !routine_run_val_eq(routine_run_work_get(fighter, s_hf), calc_int(ROUTINE_RUN_HIT_GUARDED))) {
                calc_set_add(fighter->poisoned, s_hf);
            }
        }
        if (m->flash_tick.kind == CV_INT && m->flash_tick.u.i == t && m->stop_hi < t && !m->freeze_stepped) {
            CalcVal prm;
            if (!calc_map_get(fighter->fields, s_prm, &prm)) prm = calc_int(0);
            if (prm.kind != CV_INT) {
                return rr_internal("TypeError", "'<' not supported between instances of 'NoneType' and 'int'");
            }
            if (prm.u.i < 0) {
                if (m->freeze.kind == CV_NONE) return rr_unknown("a flash on a row with cg_prm < 0 and no freeze length");
                for (int64_t k = 0; k < m->freeze.u.i; k++) {
                    if ((st = routine_run_frame_jump(m, fighter)) != RS_OK) return st;
                    if ((st = rr_record_freeze_tick(m)) != RS_OK) return st;
                }
            } else if (m->preview && m->freeze.kind == CV_INT) {
                for (int64_t k = 0; k < m->freeze.u.i; k++)
                    if ((st = rr_record_freeze_tick(m)) != RS_OK) return st;
            }
        }
    }
    return rr_unknown("the move does not end in %d ticks", limit);
}

static RrStatus run_body(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const FdPlDatCharData *data,
                         const char *entry, const RrRunOpts *opts_in, bool *ok, RrRoutineRun *out)
{
    RrRunOpts opts = opts_in ? *opts_in : routine_run_opts_default();
    RrHooks *hooks = routine_run_hooks();
    RrMachine *m;
    RrStatus st = RS_OK;
    int32_t total = 0;

    *ok = false;
    memset(out, 0, sizeof *out);
    if (opts.preview_giant && (!opts.preview || data->char_id != 0x14 ||
        strcmp(entry, "sp_enou") || opts.preview_giant > 3 || opts.airborne != 0 ||
        !opts.has_sp_type || opts.sp_type != 7 || !opts.has_routine_2 || opts.routine_2 != 1 ||
        opts.assist_init || opts.normal_init || opts.preview_throw_opponent || opts.preview_combo ||
        opts.preview_corner_whiff || opts.preview_wall_action || opts.preview_jump ||
        opts.presses || (opts.has_held_switch && opts.held_switch))) {
        code_timing_log(entry, "run: invalid installed giant preview context");
        return RS_OK;
    }
    if (opts.preview_throw_opponent && (!opts.preview || opts.preview_combo || opts.normal_init ||
        opts.has_guard || opts.assist_init || opts.preview_wall_action || opts.preview_jump ||
        (opts.airborne != 0 && opts.airborne != 1))) {
        code_timing_log(entry, "run: incompatible throw preview context");
        return RS_OK;
    }
    if (opts.preview_combo && (!opts.preview || data->char_id != 0x12 ||
        !opts.normal_init || !opts.preview_combo->steps || opts.preview_combo->n < 2 ||
        opts.preview_combo->n > 6 || opts.has_guard || opts.airborne != 0 ||
        opts.normal_stance != 0 || opts.normal_type != 0 || opts.normal_pk != 0 ||
        (opts.normal_no != 0 && opts.normal_no != 2) || opts.normal_lever != 0x0400)) {
        code_timing_log(entry, "run: invalid Hayato combo preview context");
        return RS_OK;
    }
    if (opts.preview_combo) for (size_t i = 1; i < opts.preview_combo->n; i++)
        if (opts.preview_combo->steps[i].button > 3) {
            code_timing_log(entry, "run: invalid combo button");
            return RS_OK;
        }
    if (opts.preview && opts.has_guard) {
        code_timing_log(entry, "run: preview represents a whiff, not a guarded move");
        return RS_OK;
    }
    if (opts.preview_wall_action && (!opts.preview || data->char_id != 0x05 ||
        strcmp(entry, "sp_kabe") || opts.preview_wall_timer <= 0 || opts.preview_wall_timer > INT16_MAX ||
        (opts.preview_wall_action != 1 && opts.preview_wall_action != 3 && opts.preview_wall_action != 4 && opts.preview_wall_action != 5 && opts.preview_wall_action != 6 &&
         opts.preview_wall_action != 7) ||
        (opts.preview_wall_action != 3 && !(opts.preview_wall_height > 0.0f)))) {
        code_timing_log(entry, "run: invalid wall follow-up context");
        return RS_OK;
    }
    bool corner_excalibur = data->char_id == 0x05 && opts.airborne == 1 && opts.preview_jump &&
        !opts.assist_init && !strcmp(entry, "sp_jexcalibur");
    bool corner_powerbomb_assist = data->char_id == 0x01 && opts.assist_init &&
        opts.assist_sp_type == 4 && !strcmp(entry, "pl01_sp_atck");
    bool corner_dive = data->char_id == 0x0f && opts.airborne == 1 && opts.preview_jump &&
        opts.normal_init && !strcmp(entry, "pl0f_atck");
    bool neutral_input = !opts.presses && (!opts.has_held_switch || !opts.held_switch);
    bool king = data->char_id == 0x3a && !opts.assist_init && neutral_input &&
        !strcmp(entry,"sp_king") && opts.has_sp_type && opts.sp_type == 5;
    bool lunch = data->char_id == 0x3a && !opts.assist_init && neutral_input &&
        !strcmp(entry,"pl3a_sp_atck") && opts.has_sp_type && opts.sp_type == 3;
    bool engo = data->char_id == 0x3a && !strcmp(entry,"pl3a_sp_atck") &&
        (opts.assist_init ? opts.assist_sp_type == 1 && !strcmp(opts.assist_init,"pl3a_sp_assist") :
                           opts.has_sp_type && opts.sp_type == 1);
    bool smash = data->char_id == 0x2d && !strcmp(entry,"pl2d_sp_atck") &&
        (opts.assist_init ? opts.assist_sp_type == 1 && opts.assist_personal == 1 &&
                           !strcmp(opts.assist_init,"pl2d_sp_assist") :
                           opts.has_sp_type && opts.sp_type == 1 && opts.has_level &&
                           (opts.level == 0 || opts.level == 1));
    bool cage = data->char_id == 0x0f && !opts.assist_init &&
        !strcmp(entry,"sp_cage") && opts.has_sp_type && opts.sp_type == 4;
    bool okite = data->char_id == 0x15 && !opts.assist_init && neutral_input &&
        !strcmp(entry,"sp_okite") && opts.has_sp_type && opts.sp_type == 5;
    bool help = data->char_id == 0x20 && !opts.assist_init &&
        !strcmp(entry,"help_main") && opts.has_sp_type && opts.sp_type == 7;
    bool explosion = data->char_id == 0x26 && !opts.assist_init &&
        !strcmp(entry,"sp_explosion") && opts.has_sp_type && opts.sp_type == 15;
    bool pow = data->char_id == 0x14 && !opts.assist_init && !strcmp(entry,"sp_pow");
    /* Tenchi Tsuukan (s_pl14.c sp_tenchi): grounded point command, same camera/ground context as Pow. */
    bool tenchi = data->char_id == 0x14 && !opts.assist_init && !strcmp(entry,"sp_tenchi");
    /* s_pl14.c:2712-2720, the ground special that runs the screen's walls. */
    bool wall_walk = data->char_id == 0x14 && !opts.assist_init && !strcmp(entry,"sp_wall");
    /* s_pl04.c:1801 selects normal X and base Y camera modes (7,7). */
    bool illusion = data->char_id == 0x04 && !opts.assist_init && neutral_input &&
        !strcmp(entry,"sp_illusion");
    /* A human may steer Maximum Spider's first dive upward using the
     * directional table in s_pl0c.c:2176-2178. Keep this distinct from
     * the neutral homing route, which must reject an actual collision. */
    bool maximum = data->char_id==0x0c && !opts.assist_init && !opts.presses &&
        !strcmp(entry,"sp_maximum") && (neutral_input ||
        (opts.has_held_switch && opts.held_switch==0x2000));
    /* s_pl28.c:sp_strike/sp_escape, ground specials of the point fighter. */
    bool cajun_escape = data->char_id == 0x28 && !opts.assist_init && !strcmp(entry,"sp_escape");
    /* s_pl28.c:1952-1975, the backward hyper (pl28_sp_explosion, 10). */
    bool cajun_explosion = data->char_id == 0x28 && !opts.assist_init && !strcmp(entry,"sp_explosion") &&
        opts.has_sp_type && opts.sp_type == 10;
    bool cajun = cajun_escape || cajun_explosion || (data->char_id == 0x28 && !opts.assist_init && !strcmp(entry,"sp_strike"));
    bool timeflip = data->char_id == 0x17 && !opts.assist_init && neutral_input &&
        !strcmp(entry,"sp_timeflip") && opts.has_sp_type && opts.sp_type == 1;
    bool rocket = data->char_id == 0x34 && neutral_input &&
        (opts.assist_init ? opts.assist_sp_type == 0 && opts.assist_personal == 0 &&
                           !strcmp(entry,"pl34_sp_atck") && !strcmp(opts.assist_init,"pl34_sp_assist") :
                          !strcmp(entry,"sp_rocket") && (!opts.has_sp_type || opts.sp_type == 0) &&
                          opts.has_level && (opts.level == 0 || opts.level == 1));
    /* s_pl39.c:drill_ck: neutral human HP+LK on the ground, special 1. */
    bool drill_cmd = data->char_id == 0x39 && opts.preview_drill_cmd && !opts.assist_init &&
        neutral_input && !opts.airborne && opts.has_sp_type && opts.sp_type == 1 &&
        !strcmp(entry,"pl39_sp_atck");
    bool corner_assist = opts.assist_init &&
        ((data->char_id == 0x07 && (opts.assist_sp_type == 1 || opts.assist_sp_type == 2) && !strcmp(entry, "pl07_sp_atck")) ||
         (data->char_id == 0x16 && opts.assist_sp_type == 2 && !strcmp(entry, "pl16_sp_atck")) ||
         (data->char_id == 0x32 && opts.assist_sp_type == 0 && !strcmp(entry, "pl32_sp_atck")) ||
         (data->char_id == 0x37 && opts.assist_sp_type == 0 && !strcmp(entry, "pl37_sp_atck")) ||
         (data->char_id == 0x0e && opts.assist_sp_type == 1 && !strcmp(entry, "pl0e_sp_atck")) ||
         (data->char_id == 0x0b && opts.assist_sp_type == 0 && !strcmp(entry, "pl0b_sp_atck")) ||
         (data->char_id == 0x0c && opts.assist_sp_type == 2 && !strcmp(entry, "pl0c_sp_atck")) ||
         /* s_pl30.c:sp_strike (special 4) of Omega Red's assist */
         (data->char_id == 0x30 && opts.assist_sp_type == 4 && !strcmp(entry, "pl30_sp_atck")) ||
         engo || smash || rocket);
    if (opts.preview_corner_whiff && (!opts.preview || !opts.preview_fresh_entry ||
        (opts.airborne != 0 && !corner_excalibur && !corner_dive) || !opts.has_facing || (opts.facing != 0 && opts.facing != 1) ||
        opts.preview_wall_action || opts.preview_throw_opponent || opts.preview_combo || (opts.normal_init && !corner_dive) ||
        (opts.assist_init && !corner_powerbomb_assist && !corner_assist) ||
        !(corner_excalibur || corner_powerbomb_assist || corner_dive || corner_assist ||
          (data->char_id == 0x01 &&
           (!strcmp(entry, "sp_powerbomb") || !strcmp(entry, "sp_fab"))) ||
          (data->char_id == 0x07 &&
           (!strcmp(entry, "sp_weapon_x") || !strcmp(entry, "sp_barrage") ||
            !strcmp(entry, "sp_barrage_x"))) ||
          (data->char_id == 0x39 &&
           (!strcmp(entry, "sp_weapon_x") || !strcmp(entry, "sp_berserker") ||
            !strcmp(entry, "sp_berserker_x"))) ||
          (data->char_id == 0x0a && !strcmp(entry, "sp_shungoku")) ||
          (data->char_id == 0x1e &&
           (!strcmp(entry, "sp_ashura") || !strcmp(entry, "sp_ashura_b") || !strcmp(entry,"sp_shungoku"))) ||
          (data->char_id == 0x22 && (!strcmp(entry, "sp_ashura_f") || !strcmp(entry,"sp_shungoku"))) ||
          (data->char_id == 0x16 && !strcmp(entry, "sp_ricochet")) ||
          (data->char_id == 0x06 && !strcmp(entry, "sp_super")) ||
          (data->char_id == 0x05 && !strcmp(entry, "sp_kabe")) ||
          (data->char_id == 0x0e && (!strcmp(entry, "sp_rush") || !strcmp(entry, "sp_bite"))) ||
          (data->char_id == 0x0b && (!strcmp(entry, "sp_slash") || !strcmp(entry,"sp_cartwheel"))) ||
          (data->char_id == 0x0c && (!strcmp(entry, "sp_swing") || maximum)) ||
          (data->char_id == 0x11 && (!strcmp(entry,"sp_cerberus") || !strcmp(entry,"sp_crow"))) ||
          (data->char_id == 0x2b && !strcmp(entry,"sp_hbirdie")) ||
          drill_cmd || king || lunch || engo || smash || cage || okite || help || explosion || rocket || timeflip || cajun || wall_walk || illusion ||
          (data->char_id == 0x3a && !opts.assist_init && !strcmp(entry,"sp_engo")) ||
          (data->char_id == 0x13 && !strcmp(entry, "sp_magie")) ||
          (data->char_id == 0x17 && !strcmp(entry, "sp_crackdown")) ||
          (data->char_id == 0x24 && !strcmp(entry, "sp_hooligan")) ||
          pow || tenchi ||
          (data->char_id == 0x26 && (!strcmp(entry,"sp_head") || !strcmp(entry,"sp_crusher") || !strcmp(entry,"sp_skull") || !strcmp(entry,"sp_warp"))) ||
          (data->char_id == 0x31 && !strcmp(entry,"sp_tele")) ||
          (data->char_id == 0x30 && !opts.assist_init && opts.has_sp_type && opts.sp_type == 4 &&
           !strcmp(entry,"pl30_sp_atck")) ||
          (data->char_id == 0x29 && !strcmp(entry, "sp_headcrush")) ||
          (data->char_id == 0x32 && !strcmp(entry, "sp_tackle")) ||
          (data->char_id == 0x37 && !strcmp(entry, "sp_typhoon"))))) {
        code_timing_log(entry, "run: invalid corner whiff context");
        return RS_OK;
    }
    if (opts.preview && opts.has_freeze && (opts.freeze < 0 || opts.freeze > opts.limit)) {
        code_timing_log(entry, "run: preview freeze length is outside the simulation limit");
        return RS_OK;
    }
    if (!smap_get(funcs, entry, NULL)) {
        code_timing_log(entry, "run: the entry is not a routine of the file");
        return RS_OK;
    }
    bool rush_drill = opts.preview && (data->char_id == 0x1c || data->char_id == 0x1d) &&
        opts.has_sp_type && opts.sp_type == 4 && !strcmp(entry,"sp_drill");
    bool beat_plane = opts.preview && (data->char_id == 0x1c || data->char_id == 0x1d) &&
        opts.has_sp_type && opts.sp_type == 5 && !strcmp(entry,"sp_beat");
    if ((rush_drill || beat_plane) && (!neutral_input || !opts.preview_fresh_entry || !opts.has_facing ||
        (opts.facing != 0 && opts.facing != 1) || opts.airborne != 0 ||
        opts.assist_init || opts.normal_init || opts.preview_jump || opts.preview_wall_action ||
        opts.preview_corner_whiff || opts.preview_throw_opponent || opts.preview_combo)) {
        code_timing_log(entry, beat_plane ? "run: invalid neutral Beat Plane context" : "run: invalid neutral Rush Drill context");
        return RS_OK;
    }
    m = rr_machine_new(funcs, tables, consts, data, &opts, hooks);
    m->entry = calc_sym(entry);
    /* Hyper Grav (special): living standing Ryu at round-opening separation (pl_data_tbl.c:150-152). The assist
     * form is placed with the other assist setup below. */
    if (!opts.assist_init && rr_grav_scenario(&opts, data, entry)) st = rr_grav_setup(m, &opts, entry);
    /* Killer Bee Assault: the same round-opening Ryu, alive through the dives, the capture and the slam. */
    if (st == RS_OK && rr_bee_scenario(&opts, data, entry)) st = rr_bee_setup(m, &opts, entry);
    if (opts.preview && opts.preview_fresh_entry && data->char_id == 0x36 &&
        !strcmp(entry,"sp_soul") && !opts.assist_init && opts.airborne == 0 &&
        opts.has_sp_type && opts.sp_type == 6 && opts.has_facing &&
        (opts.facing == 0 || opts.facing == 1)) {
        /* pl_data_tbl.c:150-152 ordinary round-opening positions,
         * with an unchanged standing Ryu as the target. Size comes
         * from the same body table used by player setup. */
        float x=(opts.facing ? -128.0f : 128.0f)*1.6666666f;
        CharPropsInts body={0}; SrcPatchErr err={0};
        if (!char_props_table_values(m->preview_source_root,"src/chrdef.c","pl_size_tbl",&body,&err) || body.n!=59*4)
            st=rr_unknown("Soul Gem requires the rival body table");
        else {
            m->preview_wall_target=routine_run_work_new(m->arena,calc_sym("soul_rival"),NULL);
            VEC_PUSH(&m->works,m->preview_wall_target);
            calc_map_set(m->fighter->fields,calc_sym("team_no"),calc_int(0)); /* pl_sub.c:132,151 */
            calc_map_set(m->preview_wall_target->fields,calc_sym("pl_type"),calc_int(0));
            calc_map_set(m->preview_wall_target->fields,calc_sym("size_top"),calc_int(body.v[0]));
            st=rrf_fset(m,m->fighter,"pos.x",calc_f32(x));
            if(st==RS_OK) st=rrf_fset(m,m->preview_wall_target,"pos.x",calc_f32(-x));
            if(st==RS_OK) st=rrf_fset(m,m->preview_wall_target,"pos.y",calc_f32(0.0f));
            if(st==RS_OK) st=rrf_fset(m,m->fighter,"pos.y",calc_f32(0.0f));
            if(st==RS_OK) st=rrf_fset(m,m->fighter,"ground_y",calc_f32(0.0f));
        }
        VEC_FREE(&body); src_patch_err_free(&err);
    }
    if (opts.preview && opts.preview_giant && data->char_id == 0x14 && !opts.assist_init &&
        !strcmp(entry,"sp_enou") && opts.has_sp_type && opts.sp_type == 7 &&
        opts.has_routine_2 && opts.routine_2 == 1 && opts.preview_giant <= 3 &&
        !opts.presses && (!opts.has_held_switch || !opts.held_switch)) {
        /* s_pl14.c:enou_grow_end (2235-2246) and enou_stand_set (2686-2691):
         * the installed giant stands in routine_2 1 / routine_3 0 with a
         * fresh 240-frame monkey timer. enou_ck (280-287) selected the
         * special and N_SUPER. The grow's scale reaches 1.0 (2217-2220). */
        calc_map_set(m->fighter->fields, calc_sym("routine_3"), calc_int(0));
        calc_map_set(m->fighter->local, calc_sym("monkey_timer"), calc_int(240));
    } else if (opts.preview && data->char_id == 0x14 && !opts.assist_init && !strcmp(entry,"sp_enou") &&
        opts.has_sp_type && opts.sp_type == 7 && opts.has_routine_2 && opts.routine_2 == 0) {
        /* s_pl14.c:enou_ck:280-287, the accepted En'Ou command: routine_3 is
         * cleared with routine_2 (the recipe supplies pl_sp_type, N_SUPER and
         * routine_2), and the monkey timer starts at 240. */
        calc_map_set(m->fighter->fields, calc_sym("routine_3"), calc_int(0));
        calc_map_set(m->fighter->local, calc_sym("monkey_timer"), calc_int(240));
    }
    if (opts.preview && opts.preview_fresh_entry && data->char_id == 0x30 && !strcmp(entry,"pl30_sp_atck") &&
        opts.airborne == 0 && opts.has_facing && (opts.facing == 0 || opts.facing == 1) &&
        ((!opts.assist_init && opts.has_sp_type && opts.sp_type == 2) ||
         (opts.assist_init && opts.assist_sp_type == 2 && opts.assist_personal == 0))) {
        /* Grounded, released Coil: the source compares the chain against
         * its own start_x/start_y. Use the ordinary round-opening X
         * (pl_data_tbl.c:150-152) rather than an unknown absolute origin. */
        float x = (opts.facing ? -128.0f : 128.0f) * 1.6666666f;
        st = rrf_fset(m,m->fighter,"pos.x",calc_f32(x));
        if (st == RS_OK) st = rrf_fset(m,m->fighter,"pos.y",calc_f32(0.0f));
        if (st == RS_OK) st = rrf_fset(m,m->fighter,"ground_y",calc_f32(0.0f));
    }
    if (opts.preview && opts.assist_init && !strcmp(opts.assist_init,"pl30_sp_assist") &&
        data->char_id == 0x30 && !strcmp(entry,"pl30_sp_atck") && opts.airborne == 0 &&
        opts.assist_personal == 2 && opts.assist_sp_type == 9 && opts.has_level && opts.level == 0) {
        /* Gamma dispatch (s_pl30.c:2448-2464) before either speed
         * timer applies (pl_sub.c:129,148; pl_main.c:261-264). */
        calc_map_set(m->fighter->fields,calc_sym("speed_up_flag"),calc_int(0));
    }
    if (st == RS_OK && opts.preview && data->char_id == 0x05 && !opts.preview_corner_whiff &&
        (opts.assist_init ? opts.assist_sp_type == 13 && !strcmp(entry,"pl05_sp_atck") : !strcmp(entry,"sp_vajra"))) {
        /* s_pl05.c:vajra_home_set: Vajra reappears over the opponent at
         * his height. The whiff's opponent is a standing Ryu on the
         * ground (height 0, so the dive starts DOT_Y(160) above
         * Strider's ground); his horizontal position stays unknown. */
        m->preview_wall_target = routine_run_work_new(m->arena, calc_sym("vajra_rival"), NULL);
        VEC_PUSH(&m->works, m->preview_wall_target);
        calc_map_set(m->preview_wall_target->fields, calc_sym("pl_type"), calc_int(0));
        st = rrf_fset(m, m->preview_wall_target, "pos.y", calc_f32(0.0f));
    }
    if (rush_drill || beat_plane) {
        /* pl_sub.c:305-312 sets side zero facing right; pl_data_tbl.c:
         * 150-152 puts side zero at negative X. The released drill
         * stays still while pl1c_main/pl1d_main step its actual timer. */
        float x = (opts.facing ? -128.0f : 128.0f) * 1.6666666f;
        calc_map_set(m->fighter->local,calc_sym("sp_time"),calc_int(0));
        calc_map_set(m->fighter->local,calc_sym("shake_flag"),calc_int(0));
        calc_map_set(m->fighter->fields,calc_sym("routine_3"),calc_int(0));
        if (beat_plane) {
            /* Round-start local work is clear (pl_sub.c:tlocal_clear;
             * s_pl1c.c/pl1d.c:tlocal_init). The initial held switch
             * is released before the five arms are created. */
            calc_map_set(m->fighter->local,calc_sym("sw_shot"),calc_int(0));
            calc_map_set(m->fighter->local,calc_sym("arm_fire"),calc_int(0));
        }
        m->preview_wall_target=routine_run_work_new(m->arena,calc_sym("neutral_install_rival"),NULL);
        VEC_PUSH(&m->works,m->preview_wall_target);
        st=rrf_fset(m,m->fighter,"pos.x",calc_f32(x));
        if(st==RS_OK) st=rrf_fset(m,m->preview_wall_target,"pos.x",calc_f32(-x));
        if(st==RS_OK && beat_plane) st=rrf_fset(m,m->preview_wall_target,"pos.y",calc_f32(0.0f));
        const char *fields[]={"ground_y","pos.y","spd.x","spd.y","acc.x","acc.y"};
        for(size_t i=0;i<sizeof fields/sizeof *fields && st==RS_OK;i++) st=rrf_fset(m,m->fighter,fields[i],calc_f32(0.0f));
    }
    if (opts.preview_combo) {
        /* Fresh round, no prior weak attack or installed free hyper. */
        calc_map_set(m->fighter->local, calc_sym("weak_flag"), calc_int(0));
        calc_map_set(m->fighter->local, calc_sym("flash_flag"), calc_int(0));
        calc_map_set(m->fighter->local, calc_sym("hyper_timer"), calc_int(0));
        calc_map_set(m->fighter->fields, calc_sym("jump_atk_cnt"), calc_int(0));
        calc_map_set(m->fighter->fields, calc_sym("auto_guard_timer"), calc_int(0));
        calc_map_set(m->fighter->fields, calc_sym("atck_ng_timer"), calc_int(0));
        m->preview_combo_target = routine_run_work_new(m->arena, calc_sym("combo_target"), NULL);
        calc_map_set(m->preview_combo_target->fields, calc_sym("dm_no"), calc_int(0));
        VEC_PUSH(&m->works, m->preview_combo_target);
    }
    if (opts.preview && opts.preview_jump && opts.airborne == 1 && !opts.has_guard) {
        st = rrf_preview_jump_start(m, opts.preview_source_root ? opts.preview_source_root : calc_root(),
                                    opts.preview_jump_direction == RR_PREVIEW_JUMP_PEAK ? 0u :
                                    opts.preview_jump_direction);
        if (st == RS_OK && opts.preview_jump_min_height > 0)
            st = rrf_preview_jump_to_height(m, opts.preview_jump_min_height);
        if (st == RS_OK && opts.normal_init) {
            /* act_jump enters N_JUMP_AIR before checking normals;
             * act_st_set saves that action when the attack is selected. */
            st = routine_run_work_set(m, m->fighter, calc_sym("old_act_st"), calc_int(3));
        }
    }
    /* After the jump start: the air Coil's setup reads the airborne Omega. */
    if (st == RS_OK && opts.preview_coil) st = rr_coil_setup(m, &opts, entry);
    if (st == RS_OK && opts.preview && opts.preview_fresh_entry && opts.normal_init &&
        opts.airborne == 0 && opts.normal_stance == 0 && opts.has_facing &&
        (opts.facing == 0 || opts.facing == 1) &&
        (data->char_id == 0x07 || data->char_id == 0x39 || data->char_id == 0x2f)) {
        /* pl_data_tbl.c:150-152 and pl_sub.c:305-307. A stationary
         * opposing point fighter at the other round-start position.
         * The turn helper refuses this scenario if movement occurs. */
        m->preview_start_x = (opts.facing ? -128.0f : 128.0f) * 1.6666666f;
        m->preview_rival_x = -m->preview_start_x;
        m->preview_stationary_rival = true;
        st = rrf_fset(m, m->fighter, "pos.x", calc_f32(m->preview_start_x));
        const char *fields[] = {"ground_y", "pos.y", "spd.x", "spd.y", "acc.x", "acc.y"};
        for (size_t i = 0; i < sizeof fields / sizeof *fields && st == RS_OK; i++)
            st = rrf_fset(m, m->fighter, fields[i], calc_f32(0.0f));
    }
    if (opts.has_guard) {
        m->has_guard = true;
        m->guard_tick = opts.guard_tick;
        m->guard_stop = opts.guard_stop;
    }
    for (size_t i = 0; i < hooks->on_start.n && st == RS_OK; i++) st = hooks->on_start.v[i](m);
    if (st == RS_OK && opts.preview && data->char_id == 0x0b &&
        ((!opts.assist_init && !strcmp(entry,"sp_slash")) ||
         (opts.assist_init && opts.assist_sp_type == 0 && !strcmp(entry,"pl0b_sp_atck")))) {
        /* pl_sub.c:514 installs the shield at initial player setup. */
        CalcVal arg = routine_run_val_work(m->fighter), result;
        calc_map_set(m->fighter->fields, calc_sym("disp_flag"), calc_int(1));
        calc_map_set(m->fighter->fields, calc_sym("be_flag"), calc_int(1));
        st = routine_run_call_named(m, calc_sym("shl0b_00_set"), &arg, 1, &result);
    }
    if (st == RS_OK && m->preview_corner_whiff) {
        /* scr.c:362-363,842-866,1427-1436: at the stage end, a
         * stationary rival on the outer ordinary wall pins the normal
         * camera goal to that end for every attacker X inside the
         * screen. The midpoint for separation >400 is also at or
         * beyond the stage-limited goal. Start one round-opening
         * separation (pl_data_tbl.c:150-152) inside that wall.
         * Only horizontal geometry is asserted; no contact is modeled. */
        float sign = opts.facing ? 1.0f : -1.0f;
        m->preview_corner_eye_x = sign * (1280.0f - 320.0f);
        if(illusion || maximum) {
            CharPropsInts body={0}; SrcPatchErr err={0};
            if(!char_props_table_values(m->preview_source_root,"src/chrdef.c","pl_size_tbl",&body,&err) || body.n!=59*4 ||
                body.v[data->char_id*4]<0 || body.v[data->char_id*4]>255 || body.v[0]<0 || body.v[0]>255)
                st=rr_unknown("camera route requires bounded source body heights");
            else {
                m->preview_dynamic_camera=true;
                m->preview_camera_eye_y=95.0f;
                m->preview_camera_self_top=body.v[data->char_id*4]*2.142857f;
                m->preview_camera_rival_top=body.v[0]*2.142857f;
            }
            VEC_FREE(&body); src_patch_err_free(&err);
        }
        /* Okite starts one side's round-opening offset inside the wall
         * so the extending vine can reach the visibility boundary. */
        float gap = (okite ? 1.0f : 2.0f) * 128.0f * 1.6666666f;
        float x = sign * (1280.0f - 320.0f + 285.0f - gap);
        if (st == RS_OK) st = rrf_fset(m, m->fighter, "pos.x", calc_f32(x));
        if (data->char_id < 0x18 || data->char_id > 0x1a) {
            /* Side zero and unit scale at entry, including the partner landing
             * (pl_sub.c:130,208,386; pl_team.c:383; pl_main.c:1510). */
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "pos.z", 0.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.x", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.y", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.z", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "alpha", 1.0f); /* round-start alpha (src/pl_sub.c:213,311,401) */
        }
        if (st == RS_OK && (help || timeflip))
            st = routine_run_work_set(m,m->fighter,calc_sym("team_no"),calc_int(0)); /* pl_sub.c:132,151 */
        if (st == RS_OK && m->preview_drill_cmd) {
            /* s_pl39.c:drill_ck (sw_now_ck 0x0140 accepted, no stick bits):
             * sw = 2 - pl_dir, dir = drill_stick_tbl[sw] - 1, refused when
             * sw & (1 << pl_dir). Executed here for the accepted command. */
            CalcVal pd = routine_run_work_get(m->fighter, calc_sym("pl_dir"));
            CharPropsInts tbl = {0};
            SrcPatchErr terr = {0};
            if (pd.kind != CV_INT || (pd.u.i != 0 && pd.u.i != 1) ||
                !char_props_table_values(opts.preview_source_root ? opts.preview_source_root : calc_root(),
                                         "src/s_pl39.c", "drill_stick_tbl", &tbl, &terr) || tbl.n < 16) {
                st = rr_unknown("Drill Claw command has unknown facing or stick table");
            } else {
                int64_t sw = 2 - pd.u.i, dirv = tbl.v[sw];
                if (!dirv || (sw & (1 << pd.u.i))) st = rr_unknown("drill_ck refuses the neutral command");
                else st = routine_run_work_set(m, m->fighter, calc_sym("dir"), calc_int(dirv - 1));
            }
            VEC_FREE(&tbl);
            src_patch_err_free(&terr);
        }
        if (st == RS_OK && rocket && opts.assist_init) {
            /* pl_sub.c:tlocal_clear and s_pl34.c:327-348. The entering
             * partner has no kick or flight palette to update. */
            calc_map_set(m->fighter->local,calc_sym("kick_timer"),calc_int(0));
            calc_map_set(m->fighter->local,calc_sym("color_flag"),calc_int(0));
        }
        if (st == RS_OK && rocket && !opts.assist_init) {
            /* s_pl34.c:215-223: grounded point command. */
            st = routine_run_work_set(m,m->fighter,calc_sym("routine_3"),calc_int(0));
            if (st == RS_OK) st = routine_run_work_set(m,m->fighter,calc_sym("pl_sp_type"),calc_int(0));
        }
        bool cartwheel = data->char_id == 0x0b && !strcmp(entry,"sp_cartwheel");
        bool engo_main = engo || (data->char_id == 0x3a && !strcmp(entry,"sp_engo"));
        if (data->char_id == 0x29 || data->char_id == 0x06 || cartwheel || (data->char_id == 0x05 && !strcmp(entry,"sp_kabe")) ||
            (data->char_id == 0x13 && !strcmp(entry,"sp_magie")) ||
            data->char_id == 0x17 || data->char_id == 0x24 || data->char_id == 0x26 || data->char_id == 0x31 || smash || king || lunch || engo_main || help || cajun_escape ||
            m->preview_dynamic_camera) {
            /* headcrush_rush tests whether the whiff target is alive.
             * The corner opponent is a healthy, stationary Ryu. */
            m->preview_wall_target = routine_run_work_new(m->arena, calc_sym("corner_target"), NULL);
            calc_map_set(m->preview_wall_target->fields, calc_sym("pl_type"), calc_int(0));
            calc_map_set(m->preview_wall_target->fields, calc_sym("vital_new"), calc_int(ENGINE_VITAL_MAX));
            if (m->preview_dynamic_camera && data->char_id==0x0c)
                calc_map_set(m->preview_wall_target->fields,calc_sym("routine_1"),calc_int(0)); /* PL_NORM */
            VEC_PUSH(&m->works, m->preview_wall_target);
            if(st==RS_OK && m->preview_dynamic_camera) st=rr_camera_rival_setup(m,&opts,sign);
            if(st==RS_OK && lunch) st=rr_lunch_setup(m,&opts,sign);
            if (st == RS_OK && (data->char_id == 0x06 || cartwheel || data->char_id == 0x13 || data->char_id == 0x17 || data->char_id == 0x24 || data->char_id == 0x26 || data->char_id == 0x31 || smash || king || help || cajun_escape ||
                (data->char_id == 0x0c && !strcmp(entry,"sp_maximum")))) {
                calc_map_set(m->preview_wall_target->fields, calc_sym("pl_stance"), calc_int(0));
                st = rrf_fset(m,m->preview_wall_target,"pos.x",calc_f32(m->preview_corner_eye_x + sign*285.0f));
                if (st == RS_OK) st = rrf_fset(m,m->preview_wall_target,"pos.y",calc_f32(0.0f));
                if (st == RS_OK) st = rrf_fset(m,m->preview_wall_target,"ground_y",calc_f32(0.0f));
                if (st == RS_OK && cartwheel)
                    st = routine_run_work_set(m,m->preview_wall_target,calc_sym("wall_flag"),calc_int(sign>0 ? 1 : 2));
                if (st == RS_OK && smash) {
                    /* A single active opposing point fighter (Ryu), with
                     * both partners offscreen, before any assist call. */
                    CharPropsInts body={0}; SrcPatchErr err={0};
                    if (!char_props_table_values(m->preview_source_root,"src/chrdef.c","pl_size_tbl",&body,&err) || body.n!=59*4)
                        st=rr_unknown("Mystic Smash requires the rival body table");
                    else {
                        calc_map_set(m->preview_wall_target->fields,calc_sym("size_top"),calc_int(body.v[0]));
                        calc_map_set(m->preview_wall_target->fields,calc_sym("size_bottom"),calc_int(body.v[1]));
                        calc_map_set(m->preview_wall_target->fields,calc_sym("be_flag"),calc_int(1));
                    }
                    VEC_FREE(&body); src_patch_err_free(&err);
                }
            }
        }
        if (st == RS_OK && rr_maximum_scenario(&opts, data, entry, neutral_input)) st = rr_maximum_setup(m, &opts);
        const char *floats[] = {"ground_y", "pos.y", "spd.x", "spd.y", "acc.x", "acc.y"};
        for (size_t i = 0; !corner_excalibur && !corner_dive && i < sizeof floats / sizeof *floats && st == RS_OK; i++)
            st = rrf_fset(m, m->fighter, floats[i], calc_f32(0.0f));
        const char *flags[] = {"wall_flag", "wall_ng_timer", "wall_wide_timer", "fly_flag"};
        for (size_t i = 0; i < sizeof flags / sizeof *flags && st == RS_OK; i++)
            st = routine_run_work_set(m, m->fighter, calc_sym(flags[i]), calc_int(0));
        /* The corner run is a fresh entry too (preview_fresh_entry, checked above): only the fighter's place differs
         * from the round-start one, and a walk to the corner (act_walk, src/pl_act.c) is common code that
         * routine_run_round.c checks keeps its values. So the fighter's own state is its round-start one as in the
         * ordinary run below, e.g. Berserker Barrage X, which never writes pl_w->type (sp_barrage_x to barrage_x_end,
         * src/s_pl07.c:2340-2469; Bone Wolverine's sp_berserker_x to berserker_x_end, src/s_pl39.c:2306-2435), and
         * whose shot reads it (shl07_00_init, src/shl07_00.c:64).
         * Maximum Spider's route (routine_run_maximum.c) is left as the ordinary block leaves it. */
        if (st == RS_OK && !m->maximum && (data->char_id < 0x18 || data->char_id > 0x1a)) rr_round_start_setup(m);
    }
    if (st == RS_OK && opts.preview_wall_action && opts.preview_wall_action != 3) {
        st = rrf_fset(m, m->fighter, "ground_y", calc_f32(0.0f));
        if (st == RS_OK) st = rrf_fset(m, m->fighter, "pos.y", calc_f32(opts.preview_wall_height));
    }
    if (st == RS_OK && opts.preview_wall_action == 5) {
        CalcVal dir = routine_run_work_get(m->fighter, calc_sym("pl_dir"));
        if (dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1)) st = rr_unknown("wall dash has unknown facing");
        else {
            st = rrf_fset(m, m->fighter, "pos.x", calc_f32(dir.u.i ? -285.0f : 285.0f));
            if (st == RS_OK) st = routine_run_work_set(m, m->fighter, calc_sym("wall_flag"), calc_int(dir.u.i + 1));
        }
    }
    if (st == RS_OK && m->preview_assist) {
        if (opts.preview_fresh_entry && data->char_id==0x11 && opts.assist_personal==0 &&
            opts.assist_sp_type==9 && !strcmp(entry,"pl11_sp_atck") &&
            !strcmp(opts.assist_init,"pl11_sp_assist") && opts.has_facing &&
            (opts.facing==0 || opts.facing==1))
            st=rr_heal_setup(m,&opts);
        if (st == RS_OK && rr_grav_scenario(&opts, data, entry)) st = rr_grav_setup(m, &opts, entry);
        /* Ground-relative origin at the end of act_change_assist_move.
         * Horizontal world position and rival geometry remain unknown. */
        const char *fields[] = {"ground_y", "pos.y", "spd.x", "spd.y", "acc.x", "acc.y"};
        for (size_t i = 0; i < sizeof fields / sizeof *fields && st == RS_OK; i++)
            st = rrf_fset(m, m->fighter, fields[i], calc_f32(0.0f));
        CalcVal arg = routine_run_val_work(m->fighter), dummy;
        m->preview_assist_init = true;
        if (st == RS_OK) st = routine_run_call(m, m->fighter, calc_sym(opts.assist_init), &arg, 1, &dummy);
        m->preview_assist_init = false;
        if (st == RS_OK && (calc_set_has(m->fighter->poisoned, calc_sym("act_st")) ||
            calc_set_has(m->fighter->poisoned, calc_sym("pl_sp_type")) ||
            (opts.has_level && calc_set_has(m->fighter->poisoned, calc_sym("atck_level"))) ||
            !routine_run_val_eq(routine_run_work_get(m->fighter, calc_sym("act_st")), calc_int(21)) ||
            !routine_run_val_eq(routine_run_work_get(m->fighter, calc_sym("pl_sp_type")), calc_int(opts.assist_sp_type)) ||
            (opts.has_level && !routine_run_val_eq(routine_run_work_get(m->fighter, calc_sym("atck_level")), calc_int(opts.level)))))
            st = rr_unknown("assist entry did not select the catalog's special and level");
        if (st == RS_MOVE_END) st = rr_unknown("assist selection ended before the attack");
    }
    RrStartAnchor anchor = RR_ANCHOR_NOT_ASKED;
    if (st == RS_OK && opts.preview && opts.preview_anchor_start) {
        /* The shots run (move_preview.c): the attacker stands at its round-start position (pl_data_tbl.c:150-152,
         * pl_sub.c:305-307), as the round-start block above does. Only a float the run does not hold is set. */
        CalcVal dir = routine_run_work_get(m->fighter, calc_sym("pl_dir"));
        if (calc_set_has(m->fighter->poisoned, calc_sym("pos.x")) || calc_set_has(m->fighter->poisoned, calc_sym("pos")))
            anchor = RR_ANCHOR_X_POISONED;
        else if (rrf_fget(m, m->fighter, "pos.x").kind != CV_NONE) anchor = RR_ANCHOR_X_HELD;
        else if (dir.kind != CV_INT || (dir.u.i != 0 && dir.u.i != 1)) anchor = RR_ANCHOR_NO_FACING;
        else {
            anchor = RR_ANCHOR_SET;
            st = rrf_fset(m, m->fighter, "pos.x", calc_f32((dir.u.i ? -128.0f : 128.0f) * 1.6666666f));
            /* A grounded start stands still on the ground; never for a jump, a wall action or the coil
             * (pl_work_init in src/pl_sub.c: round-start fly_flag is 0). */
            if (!opts.airborne && !opts.preview_jump && !opts.preview_wall_action && !opts.preview_coil) {
                const char *fields[] = {"ground_y", "pos.y", "spd.x", "spd.y", "acc.x", "acc.y"};
                for (size_t i = 0; i < sizeof fields / sizeof *fields && st == RS_OK; i++)
                    st = preview_set_default_float(m, m->fighter, fields[i], 0.0f);
                if (st == RS_OK && !calc_set_has(m->fighter->poisoned, calc_sym("fly_flag")) &&
                    routine_run_work_get(m->fighter, calc_sym("fly_flag")).kind == CV_NONE)
                    st = routine_run_work_set(m, m->fighter, calc_sym("fly_flag"), calc_int(0));
            }
        }
    }
    if (st == RS_OK && opts.preview && !m->preview_corner_whiff && !m->grav && !m->bee && !m->maximum &&
        !m->preview_coil && !opts.preview_wall_action && !opts.preview_throw_opponent &&
        (data->char_id < 0x18 || data->char_id > 0x1a)) {
        /* Ordinary round-start fight camera (src/scr.c:309-368,842-890; src/pl_data_tbl.c:150-152;
         * src/pl_sub.c:305-312,377,386-388): fighter at its round-start x0 and a stationary grounded opponent at
         * -x0, camera eye at (0, 95, 320 / nlTan(0xf4a)), x_mode = 0, y_mode = 0. */
        CalcVal dir = routine_run_work_get(m->fighter, calc_sym("pl_dir"));
        CalcVal fx = rrf_fget(m, m->fighter, "pos.x");
        if (dir.kind == CV_INT && (dir.u.i == 0 || dir.u.i == 1) && fx.kind == CV_F32) {
            float x0 = (dir.u.i ? -128.0f : 128.0f) * 1.6666666f;
            if (m->preview_jump && fx.u.f == 0.0f && !calc_set_has(m->fighter->poisoned, calc_sym("pos.x"))) {
                /* Ordinary jump takeoff starts at the fighter's round-start X
                 * (src/pl_data_tbl.c:150-152, src/pl_sub.c:305-307). */
                st = rrf_fset(m, m->fighter, "pos.x", calc_f32(x0));
                if (st == RS_OK) fx = calc_f32(x0);
            }
            if (st == RS_OK && fx.u.f == x0) {
                st = preview_set_default_float(m, m->fighter, "pos.z", dir.u.i ? 0.0f : 2.0f);
                if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.x", 1.0f);
                if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.y", 1.0f);
                if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.z", 1.0f);
                if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "alpha", 1.0f); /* round-start alpha (src/pl_sub.c:213,311,401) */
                if (st == RS_OK) {
                    float self_top = 0.0f;
                    m->preview_cam_x_ok = true;
                    m->preview_cam_eye_x = 0.0f;
                    m->preview_cam_goal_x = 0.0f;
                    m->preview_cam_rival_x = -x0;
                    m->preview_cam_fixed = m->preview_assist;
                    m->preview_cam_x_mode = 0;
                    m->preview_cam_y_mode = 0;
                    /* The same round start holds the fighter's own state (routine_run_round.c): the point's, or an
                     * assist partner's tlocal, which round start sets for every member of the team. */
                    rr_round_start_setup(m);
                    if (preview_char_size_top(m->preview_source_root, data->char_id, &self_top)) {
                        m->preview_cam_self_top = self_top;
                        m->preview_cam_eye_y = 95.0f;
                        if (m->preview_assist) {
                            m->preview_cam_y_ok = true;
                        } else {
                            CalcVal fy = rrf_fget(m, m->fighter, "pos.y");
                            if (fy.kind == CV_F32 && !calc_set_has(m->fighter->poisoned, calc_sym("pos.y")) &&
                                fy.u.f + self_top <= 350.0f)
                                m->preview_cam_y_ok = true;
                        }
                    }
                }
            }
        }
    }
    /* An air special's preview: the neutral jump rises to its top frame under the camera started above (the jump's peak,
     * rrf_preview_jump_to_peak). */
    if (st == RS_OK && opts.preview && m->preview_jump && opts.preview_jump_direction == RR_PREVIEW_JUMP_PEAK)
        st = rrf_preview_jump_to_peak(m);
    if (st == RS_OK && opts.preview && opts.preview_throw_opponent && (!opts.airborne || opts.airborne == 1) &&
        !m->preview_corner_whiff &&
        !m->grav && !m->bee && !m->maximum && !m->preview_coil && !opts.preview_wall_action && !m->preview_assist &&
        (data->char_id < 0x18 || data->char_id > 0x1a)) {
        /* A ground throw (routine_run_throw.c): the fight camera's scr_x_normal and scr_y_normal follow both points
         * (src/scr.c:842-890), side 1's being the held target (src/scr.c:637-638). Before the catch both stand
         * still with the camera at rest at eye (0, 95); rr_ground_throw_start keeps it only where that rest holds.
         * Each point's size_top is pl_size_tbl's (src/pl_sub.c:377, the only fighter write). */
        float self_top = 0.0f, rival_top = 0.0f;
        if (preview_char_size_top(m->preview_source_root, data->char_id, &self_top) &&
            preview_char_size_top(m->preview_source_root, opts.preview_throw_opponent->char_id, &rival_top)) {
            m->preview_cam_throw = true;
            m->preview_cam_x_ok = m->preview_cam_y_ok = true;
            /* An air throw (opts.airborne 1): both points come from the paired jumps of rr_ground_throw_start, which
             * keeps each axis only where those jumps leave the camera at rest (routine_run_throw.c). */
            m->preview_cam_fixed = false;
            m->preview_cam_eye_x = m->preview_cam_goal_x = 0.0f;
            m->preview_cam_eye_y = 95.0f;
            m->preview_cam_x_mode = m->preview_cam_y_mode = 0;
            m->preview_cam_self_top = self_top;
            m->preview_cam_rival_top = rival_top;
            /* the round-start unit scale (src/pl_sub.c:386-388), as the throw model has it (routine_run_throw.c:78);
             * only a float the run does not hold is set */
            st = preview_set_default_float(m, m->fighter, "scale.x", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.y", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "scale.z", 1.0f);
            if (st == RS_OK) st = preview_set_default_float(m, m->fighter, "alpha", 1.0f); /* round-start alpha (src/pl_sub.c:213,311,401) */
        }
    }
    if (st == RS_OK && opts.preview && opts.preview_dummy) rrx_dummy_place(m, &opts); /* routine_run_dummy.c */
    if (st == RS_OK) st = rr_run_ticks(m, m->entry, opts.preview ? opts.normal_init : NULL,
                                       opts.preview ? opts.preview_range : 0, opts.preview_wall_action,
                                       &opts, opts.limit, &total);

    if (st == RS_UNKNOWN) {
        StrBuf sb;
        sb_init(&sb);
        if (routine_run_err.has_where) {
            sb_printf(&sb, "run: %s:%d: %s", routine_run_err.where_func, routine_run_err.where_line,
                      routine_run_err.why ? routine_run_err.why : "");
        } else {
            sb_printf(&sb, "run: %s: %s", entry, routine_run_err.why ? routine_run_err.why : "");
        }
        if (opts.preview && m->main_failed) sb_printf(&sb, " [character main: %s]", m->main_failed);
        code_timing_log(entry, sb.s);
        sb_free(&sb);
        routine_run_err_clear();
        rr_machine_free(m);
        return RS_OK;
    }
    if (st != RS_OK) {
        rr_machine_free(m);
        return st;
    }

    out->total = total;
    out->start_anchor = anchor;
    for (size_t i = 0; i < m->states.n; i++) VEC_PUSH(&out->states, m->states.v[i]);
    for (size_t i = 0; i < m->ticks.n && (int32_t)i < total; i++) {
        RrRunTick rt = m->ticks.v[i];
        RrBoxTick bt = {rt.tick, rt.box_no};
        VEC_PUSH(&out->ticks, rt);
        VEC_PUSH(&out->box_ticks, bt);
    }
    for (size_t i = 0; i < m->uncounted.n; i++) VEC_PUSH(&out->uncounted, m->uncounted.v[i]);
    for (size_t i = 0; i < m->spawns.n; i++) VEC_PUSH(&out->spawns, m->spawns.v[i]);
    for (size_t i = 0; i < m->trace.n; i++) VEC_PUSH(&out->trace, m->trace.v[i]);
    for (size_t i = 0; i < m->steppers.n; i++) VEC_PUSH(&out->steppers, m->steppers.v[i]);
    out->shot_anim = m->shot_anim;
    for (size_t i = 0; i < m->hit_reads.n; i++) VEC_PUSH(&out->hit_reads, m->hit_reads.v[i]);
    for (size_t i = 0; i < m->freeze_ticks.n; i++) VEC_PUSH(&out->freeze_ticks, m->freeze_ticks.v[i]);
    for (size_t i = 0; i < m->countdowns.n; i++) VEC_PUSH(&out->countdowns, m->countdowns.v[i]);
    for (size_t i = 0; i < hooks->result.n; i++) hooks->result.v[i](m, out);
    if (m->grav) rr_grav_result(m, &out->grav);
    if (m->bee) rr_bee_result(m, &out->bee);
    if (m->maximum) rr_maximum_result(m, &out->maximum);

    rr_machine_free(m);
    *ok = true;
    return RS_OK;
}

/* The run, with the shot files read from the preview's staged source root while it lasts (routine_run_shot_root_swap). */
RrStatus routine_run_run(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const FdPlDatCharData *data,
                         const char *entry, const RrRunOpts *opts_in, bool *ok, RrRoutineRun *out)
{
    const char *staged = opts_in && opts_in->preview ? opts_in->preview_source_root : NULL;
    char *old = routine_run_shot_root_swap(staged);
    RrStatus st = run_body(funcs, tables, consts, data, entry, opts_in, ok, out);
    routine_run_shot_root_restore(old);
    return st;
}

typedef struct {
    size_t len;
    CalcSym name;
} Cand;

static int cmp_cand(const void *a, const void *b)
{
    const Cand *x = a, *y = b;
    if (x->len != y->len) return x->len < y->len ? -1 : 1;
    return strcmp(x->name, y->name);
}

CalcSym routine_run_entry_covering(const StrMap *funcs, const StrList *groups, size_t ngroups)
{
    VEC(Cand) best = {0};
    size_t it = 0;
    const char *name;
    SmapVal fv;
    CalcSym res = NULL;
    while (smap_next(funcs, &it, &name, &fv)) {
        const StrMap *tabs;
        CalcSet *reach;
        bool all = true;
        if (code_timing_local_tables(fv.p, &tabs) != CT_OK) {
            code_timing_err_clear();
            continue;
        }
        if (!smap_len(tabs)) continue;
        reach = routine_run_reach_of(funcs, name);
        for (size_t g = 0; g < ngroups && all; g++) {
            bool any = false;
            for (size_t j = 0; j < groups[g].n; j++) {
                if (calc_set_has(reach, calc_sym(groups[g].v[j]))) {
                    any = true;
                    break;
                }
            }
            all = any;
        }
        if (all) {
            Cand c = {calc_set_len(reach), calc_sym(name)};
            VEC_PUSH(&best, c);
        }
        calc_set_free(reach);
    }
    if (best.n) {
        qsort(best.v, best.n, sizeof best.v[0], cmp_cand);
        if (best.n == 1 || best.v[0].len != best.v[1].len) res = best.v[0].name;
    }
    VEC_FREE(&best);
    return res;
}

CalcSym routine_run_entry_for(const StrMap *funcs, const char *const *setters, size_t nsetters)
{
    StrMap memo;
    VEC(Cand) best = {0};
    size_t it = 0;
    const char *name;
    SmapVal fv;
    CalcSym res = NULL;
    smap_init(&memo);
    while (smap_next(funcs, &it, &name, &fv)) {
        const StrMap *tabs;
        const CalcSet *reach;
        bool any = false;
        if (code_timing_local_tables(fv.p, &tabs) != CT_OK) {
            code_timing_err_clear();
            continue;
        }
        if (!smap_len(tabs)) continue;
        reach = rr_reach(funcs, name, &memo);
        for (size_t i = 0; i < nsetters; i++) {
            if (calc_set_has(reach, calc_sym(setters[i]))) {
                any = true;
                break;
            }
        }
        if (any) {
            Cand c = {calc_set_len(reach), calc_sym(name)};
            VEC_PUSH(&best, c);
        }
    }
    if (best.n) {
        qsort(best.v, best.n, sizeof best.v[0], cmp_cand);
        if (best.n == 1 || best.v[0].len != best.v[1].len) res = best.v[0].name;
    } else if (nsetters == 1 && smap_get(funcs, setters[0], NULL)) {
        res = calc_sym(setters[0]);
    }
    VEC_FREE(&best);
    rr_reach_memo_free(&memo);
    return res;
}

static int cmp_i32(const void *a, const void *b)
{
    int32_t x = *(const int32_t *)a, y = *(const int32_t *)b;
    return x < y ? -1 : x > y;
}

static bool i32_in(const int32_t *v, size_t n, int32_t x)
{
    for (size_t i = 0; i < n; i++)
        if (v[i] == x) return true;
    return false;
}

static int64_t rr_timing_from_run_counted(const int32_t *unc, size_t nunc, int64_t t)
{
    int64_t before = 0;
    for (size_t i = 0; i < nunc; i++)
        if ((int64_t)unc[i] < t) before++;
    return t - before;
}

bool routine_run_timing_from_run(const RrRoutineRun *run, const FdPlDatCharData *data, bool is_attack, bool projectile,
                                 int64_t eff_start, RrTimingPatch *out)
{
    int32_t *unc = NULL;
    size_t nunc = run->uncounted.n;
    int64_t total;
    VEC(int64_t) act = {0};

    memset(out, 0, sizeof *out);
    if (!is_attack) return false;
    if (nunc) {
        unc = util_xmalloc(nunc * sizeof *unc);
        memcpy(unc, run->uncounted.v, nunc * sizeof *unc);
        qsort(unc, nunc, sizeof *unc, cmp_i32);
    }
    total = (int64_t)run->total - (int64_t)nunc;
    for (size_t i = 0; i < run->ticks.n; i++) {
        const RrRunTick *rt = &run->ticks.v[i];
        if (!i32_in(unc, nunc, rt->tick) &&
            frame_data_frame_is_active(&data->rows.v[rt->row], data->frame_boxes.v, data->frame_boxes.n, false)) {
            VEC_PUSH(&act, rt->tick);
        }
    }
    if (act.n) {
        int64_t *cn = util_xmalloc(act.n * sizeof *cn);
        int64_t runs = 1, run_start, start, last;
        for (size_t i = 0; i < act.n; i++) cn[i] = rr_timing_from_run_counted(unc, nunc, act.v[i]);
        run_start = cn[0];
        for (size_t i = 0; i + 1 < act.n; i++) {
            if (cn[i + 1] != cn[i] + 1) {
                runs++;
                run_start = cn[i + 1];
            }
        }
        start = cn[0];
        last = cn[act.n - 1];
        out->shot = false;
        out->startup = start;
        out->active = last - start + 1;
        out->active_hits = (int64_t)act.n;
        out->active_gaps = last - start + 1 - (int64_t)act.n;
        out->recovery = total - last;
        out->total = total;
        out->last_active_end = last;
        out->hit_tick = run_start;
        out->run_count = runs;
        free(cn);
        VEC_FREE(&act);
        free(unc);
        return true;
    }
    VEC_FREE(&act);
    if (!projectile) {
        free(unc);
        return false;
    }
    {
        int64_t st;
        if (run->shot_box_tick.known) {
            st = rr_timing_from_run_counted(unc, nunc, run->shot_box_tick.v);
        } else if (run->shot_box_pending) {
            free(unc);
            return false;
        } else {
            bool found = false;
            int32_t first_tick = 0;
            for (size_t i = 0; i < run->spawns.n; i++) {
                if (util_startswith(run->spawns.v[i].func, "shl")) {
                    first_tick = run->spawns.v[i].tick;
                    found = true;
                    break;
                }
            }
            if (!found || eff_start < 1) {
                free(unc);
                return false;
            }
            st = rr_timing_from_run_counted(unc, nunc, first_tick) + eff_start - 1;
        }
        out->shot = true;
        out->startup = st;
        out->active = 0;
        out->active_hits = 0;
        out->active_gaps = 0;
        out->recovery = total - st > 0 ? total - st : 0;
        out->total = total > st ? total : st;
        out->last_active_end = st;
        out->hit_tick = st;
        out->run_count = 1;
    }
    free(unc);
    return true;
}

int64_t routine_run_busy_from_run(const RrRoutineRun *run, int64_t freeze)
{
    return (int64_t)run->total + (run->uncounted.n == 1 ? freeze : 0);
}
