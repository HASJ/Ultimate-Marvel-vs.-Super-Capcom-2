/* Ordinary throw preview: one close, non-escaping Ryu target.
 * The engine's catch eligibility is evaluated against actual source hit boxes.
 * Reviewed thrower routines are enumerated below. The victim's release
 * animation/physics are not part of the fighter-only timeline. */
#include "engine_values.h"
#include "routine_run_priv.h"
#include "routine_run_float.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"
#include "constants.h"
#include "char_props.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

bool routine_run_ground_throw_supported(int64_t char_id, unsigned button)
{
    if (button != 1 && button != 2) return false;
    switch (char_id) {
    case 0x00: case 0x02: case 0x1e: case 0x23: case 0x30:
        return true;
    case 0x10: case 0x13: case 0x16: case 0x1b: case 0x21: case 0x24: case 0x27:
        return button == 1;
    case 0x20:
    case 0x01: case 0x06:
        return button == 2;
    default:
        return false;
    }
}

bool routine_run_air_throw_supported(int64_t char_id, unsigned button)
{
    switch (char_id) {
    case 0x00: case 0x28: case 0x08: case 0x31: return button == 2;
    case 0x01: case 0x0d: case 0x1c: case 0x26: return button == 1;
    case 0x02: case 0x13: case 0x23: case 0x27:
    case 0x10: case 0x1b: case 0x1e: case 0x20: return button == 1;
    case 0x1d: return button == 1;
    case 0x0f: case 0x24: case 0x2e: case 0x33:
    case 0x14: case 0x15: case 0x21: case 0x25: case 0x09:
    case 0x32: case 0x05: case 0x06: case 0x16: case 0x11: case 0x37: return button == 1;
    case 0x17: case 0x12: return button == 2;
    default: return false;
    }
}

bool routine_run_command_throw_supported(int64_t id, unsigned button, int64_t no)
{
    return (id==1 && button==1 && no==0xc9) ||
           (id==6 && button==1 && no==0x43) ||
           (id==0x1e && button==2 && no==0xc4) ||
           (id==0x25 && button==1 && no==0xc3);
}

static void put(RrWork *w, const char *name, int64_t v)
{
    calc_map_set(w->fields, calc_sym(name), calc_int(v));
}

static bool known(RrWork *w, const char *name, int64_t v)
{
    CalcSym s = calc_sym(name);
    return !calc_set_has(w->poisoned, s) && routine_run_val_eq(routine_run_work_get(w,s),calc_int(v));
}

static const FrameBox *row_box(const FdPlDatCharData *d, int64_t idx)
{
    if (idx < 0 || (uint64_t)idx >= d->rows.n) return NULL;
    int64_t n = d->rows.v[idx].box;
    return n >= 0 && (uint64_t)n < d->frame_boxes.n ? &d->frame_boxes.v[n] : NULL;
}

static const FrameBox *standing_box(const FdPlDatCharData *d, int64_t *idx)
{
    if (!frame_data_map_get(&d->start, frame_data_ga_key(0,0),idx) ||
        *idx < 0 || (uint64_t)*idx >= d->rows.n) return NULL;
    return row_box(d,*idx);
}

/* hit.c:358-382, both ordinary fighters have unit scale and ground y=0.
 * Attacker faces right at x=0, Ryu faces left at standing push-box contact. */
static bool overlap(const HitBox *a, const HitBox *b, float fx, float fy, float ex, float ey)
{
    /* HIT_BOX is four Sint16 values (pl_data.h). Match the game's
     * multiply/add order and half widths, including signed conversion. */
    float ax = (float)routine_run_wrap(a->x,16,true);
    float bx = (float)routine_run_wrap(b->x,16,true);
    float ay = (float)routine_run_wrap(a->y,16,true);
    float by = (float)routine_run_wrap(b->y,16,true);
    float aw = (float)routine_run_wrap(a->w,16,true) * 1.6666666f;
    float bw = (float)routine_run_wrap(b->w,16,true) * 1.6666666f;
    float ah = (float)routine_run_wrap(a->h,16,true) * 2.142857f;
    float bh = (float)routine_run_wrap(b->h,16,true) * 2.142857f;
    return aw != 0 && ah != 0 &&
        fabsf((-ax * 1.6666666f + fx) - (bx * 1.6666666f + ex)) <= aw+bw &&
        fabsf((-ay * 2.142857f + fy) - (-by * 2.142857f + ey)) <= ah+bh;
}

/* pl_sub.c:589-629, the ordinary standing push boxes have unit scale.
 * Place their inner edges at contact, with the two centers on the
 * correct sides. This does not require the fighters to interpenetrate
 * (the former fixed 50-world-unit separation could do so). */
static bool stance_contact(const FdPlDatCharData *d, const FdPlDatCharData *e,
                           unsigned fs, unsigned es, float *x)
{
    size_t i=CONST_PUSH_BOX_BASE+fs, k=CONST_PUSH_BOX_BASE+es;
    if (d->hit_boxes.n <= i || e->hit_boxes.n <= k) return false;
    const HitBox *a=&d->hit_boxes.v[i], *b=&e->hit_boxes.v[k];
    float aw=(float)routine_run_wrap(a->w,16,true)*1.6666666f;
    float bw=(float)routine_run_wrap(b->w,16,true)*1.6666666f;
    float ax=-(float)routine_run_wrap(a->x,16,true)*1.6666666f;
    float bx=(float)routine_run_wrap(b->x,16,true)*1.6666666f;
    if (!(aw > 0 && bw > 0)) return false;
    *x=nextafterf(ax-bx+aw+bw,INFINITY);
    return isfinite(*x) && *x>0.0f && *x<285.0f;
}

/* Before the throw, reproduce two ordinary jumps. Use the same
 * byte-counter/END semantics as rr_char_move, and the no-hop neutral
 * jump rates from chrmove.c. Only the throw itself is recorded. */
typedef struct { int64_t row; unsigned ctr; float y, sy, ay, x, sx, ax; unsigned direction, n; } ThrowJump; /* n: y steps since takeoff */

static bool jump_advance(const FdPlDatCharData *d, ThrowJump *j)
{
    if (--j->ctr) return true;
    for (unsigned n=0;n<512;n++) {
        if (d->rows.v[j->row].end & 0x80) {
            if (!frame_data_map_get(&d->loop,j->row,&j->row)) return false;
        } else j->row++;
        if (j->row<0 || (uint64_t)j->row>=d->rows.n) return false;
        j->ctr=d->rows.v[j->row].ctr & 255;
        if (j->ctr) return true;
    }
    return false;
}

static bool jump_begin(const FdPlDatCharData *d, const CharPropsInts *rates,
                       const CharPropsInts *limits, unsigned direction, ThrowJump *j)
{
    if (d->char_id<0 || d->char_id>=59 || direction>2 || rates->n<(size_t)(12*d->char_id+4*direction+4) ||
        limits->n<(size_t)(2*d->char_id+2)) return false;
    const int64_t *p=rates->v+12*d->char_id+4*direction;
    const int64_t *lim=limits->v+2*d->char_id;
    if (p[0]<=0 || p[1]>=0 || lim[0]>0 || lim[1]<0 ||
        (!direction && (p[2] || p[3]))) return false;
    if (!frame_data_map_get(&d->start,frame_data_ga_key(1,direction),&j->row) ||
        j->row<0 || (uint64_t)j->row>=d->rows.n) return false;
    j->ctr=d->rows.v[j->row].ctr & 255;
    if (!j->ctr) return false;
    j->y=0; j->sy=(float)p[0]*2.142857f/256.0f; j->ay=(float)p[1]*2.142857f/256.0f;
    j->direction=direction;
    j->x=0; j->sx=-(float)p[2]*1.6666666f/256.0f; j->ax=-(float)p[3]*1.6666666f/256.0f;
    /* pl_jump_move clamps the right-facing fighter's x speed; it does
     * not accumulate acc.x in an ordinary unsteered jump. */
    float lo=-(float)lim[1]*1.6666666f/256.0f, hi=-(float)lim[0]*1.6666666f/256.0f;
    if (j->sx<lo) j->sx=lo;
    if (j->sx>hi) j->sx=hi;
    /* pl_main.c act_jump: advance takeoff until the low nibble clears. */
    if (!(d->rows.v[j->row].ftype & 255)) return true;
    for (unsigned i=0;i<512;i++) {
        if (!jump_advance(d,j)) return false;
        if (!(d->rows.v[j->row].ftype & 15)) return true;
    }
    return false;
}

/* An alternate neutral-jump pair must satisfy actual throw-box reach.
 * The complete catch eligibility and character's dispatch are still
 * executed by rr_ground_throw_start after the pair is selected. */
static bool jump_reaches(const FdPlDatCharData *d, const FdPlDatCharData *e,
                         const ThrowJump *f, const ThrowJump *v, float contact_x)
{
    const FrameBox *a=row_box(d,f->row), *b=row_box(e,v->row);
    if (!a || !b || !(a->atck_box2 & 0x8000)) return false;
    size_t ai=(uint64_t)a->atck_box2 & 0x1fff;
    if (ai>=d->hit_boxes.n) return false;
    int64_t boxes[]={routine_run_wrap(b->catch_box,16,true),routine_run_wrap(b->catch_box2,16,true)};
    if (boxes[0]<0) return false;
    for (size_t i=0;i<2;i++) {
        if (boxes[i]<=0) continue;
        if ((uint64_t)boxes[i]>=e->hit_boxes.n) return false;
        if (overlap(&d->hit_boxes.v[ai],&e->hit_boxes.v[boxes[i]],0,f->y,contact_x,v->y))
            return true;
    }
    return false;
}

static size_t jump_ascending(const FdPlDatCharData *d, ThrowJump j, ThrowJump *out)
{
    size_t n=0;
    while (n<120 && jump_advance(d,&j)) {
        j.y+=j.sy; j.sy+=j.ay; j.n++;
        if (j.sy<=0 || j.y<=0) break;
        out[n++]=j;
    }
    return n;
}

/* Only these source catch checks permit low airborne entry. */
static bool low_air_catch(int64_t id)
{
    return id==0x0f || id==0x2e || id==0x33 || id==0x14 || id==0x32 || id==0x37;
}

static size_t jump_flight(const FdPlDatCharData *d, ThrowJump j, ThrowJump *out)
{
    size_t n=0;
    while (n<120 && jump_advance(d,&j)) {
        j.y+=j.sy; j.sy+=j.ay; j.x+=j.sx; j.n++;
        if (j.y<=0) break;
        out[n++]=j;
    }
    return n;
}

static bool jump_pair(const FdPlDatCharData *d, const FdPlDatCharData *e, const char *root,
                      float *contact, ThrowJump *f, ThrowJump *v, ThrowJump *f0, ThrowJump *v0)
{
    float contact_x=*contact;
    CharPropsInts rates={0}, limits={0}; SrcPatchErr err={0};
    bool ok=root && char_props_table_values(root,"src/chrmove.c","jump_spd_tbl",&rates,&err) &&
        char_props_table_values(root,"src/chrmove.c","jump_limit_tbl",&limits,&err) &&
        jump_begin(d,&rates,&limits,0,f) && jump_begin(e,&rates,&limits,0,v);
    ThrowJump forward={0};
    bool can_approach=ok && jump_begin(d,&rates,&limits,1,&forward) && forward.sx>0;
    src_patch_err_free(&err); VEC_FREE(&rates); VEC_FREE(&limits);
    if (!ok) return false;
    ThrowJump start_f=*f,start_v=*v;
    *f0=start_f; *v0=start_v;
    /* Preserve the original synchronized pair whenever it has reach. */
    for (unsigned n=0;n<120;n++) {
        if (!jump_advance(d,f) || !jump_advance(e,v)) break;
        f->y+=f->sy; f->sy+=f->ay; v->y+=v->sy; v->sy+=v->ay; f->n++; v->n++;
        if (f->sy<=0 || v->y<=0) break;
        if (f->y>64.0f*2.142857f) {
            if (jump_reaches(d,e,f,v,contact_x)) return true;
            break;
        }
    }
    /* The fighters may leave the ground on different ticks. Enumerate
     * attainable ascending poses at unchanged horizontal clearance,
     * ordered by smallest airborne time difference. */
    ThrowJump fs[120],vs[120];
    size_t nf=jump_ascending(d,start_f,fs), nv=jump_ascending(e,start_v,vs);
    for (size_t offset=0;offset<120;offset++) {
        for (size_t i=0;i<nf;i++) {
            if (fs[i].y<=64.0f*2.142857f) continue;
            if (i+offset<nv && jump_reaches(d,e,&fs[i],&vs[i+offset],contact_x)) {
                *f=fs[i]; *v=vs[i+offset]; return true;
            }
            if (offset && i>=offset && i-offset<nv &&
                jump_reaches(d,e,&fs[i],&vs[i-offset],contact_x)) {
                *f=fs[i]; *v=vs[i-offset]; return true;
            }
        }
    }
    /* Keep the established scenario set for earlier reviewed routes. */
    if (d->char_id!=0x0f && d->char_id!=0x17 && d->char_id!=0x24 &&
        d->char_id!=0x2e && d->char_id!=0x33 && d->char_id!=0x14 &&
        d->char_id!=0x15 && d->char_id!=0x21 && d->char_id!=0x25 &&
        d->char_id!=0x12 && d->char_id!=0x09 && d->char_id!=0x32 &&
        d->char_id!=0x05 && d->char_id!=0x06 && d->char_id!=0x16 &&
        d->char_id!=0x11 && d->char_id!=0x37) return false;
    /* Try further actual neutral-jump poses, including descent and, for
     * the catch checks without a height restriction, low altitude. */
    float min_y=low_air_catch(d->char_id)?0.0f:64.0f*2.142857f;
    nf=jump_flight(d,start_f,fs); nv=jump_flight(e,start_v,vs);
    for (size_t offset=0;offset<120;offset++) for (size_t i=0;i<nf;i++) {
        if (fs[i].y<=min_y) continue;
        if (i+offset<nv && jump_reaches(d,e,&fs[i],&vs[i+offset],contact_x)) {
            *f=fs[i]; *v=vs[i+offset]; return true;
        }
        if (offset && i>=offset && i-offset<nv &&
            jump_reaches(d,e,&fs[i],&vs[i-offset],contact_x)) {
            *f=fs[i]; *v=vs[i-offset]; return true;
        }
    }
    /* A forward jump can close the extra standing/takeoff clearance.
     * The opponent remains in a neutral jump. Choose an initial separation
     * at least as large as every mixed-stance clearance, then approach
     * monotonically without crossing the airborne push-box contact. */
    float air_contact;
    if (!can_approach || !stance_contact(d,e,2,2,&air_contact)) return false;
    nf=jump_flight(d,forward,fs);
    for (size_t i=0;i<nf;i++) for (size_t j=0;j<nv;j++) {
        if (fs[i].y<=min_y) continue;
        /* Ryu must already be airborne when forward motion begins, so
         * at no prior moving tick can mixed-stance boxes overlap. */
        if (j<i) continue;
        float initial=fmaxf(contact_x,air_contact+fs[i].x);
        if (initial>=285.0f) continue;
        float separation=nextafterf(initial-fs[i].x,INFINITY);
        if (separation<air_contact) continue;
        if (jump_reaches(d,e,&fs[i],&vs[j],separation)) {
            *contact=separation; *f=fs[i]; *v=vs[j]; *f0=forward; return true;
        }
    }
    return false;
}

RrStatus rr_ground_throw_check(RrMachine *m, CalcVal *out)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    const FdPlDatCharData *d=m->data,*ed=m->preview_throw_data;
    unsigned stance=m->preview_throw_air?2:m->preview_throw_crouch?1:0;
    unsigned victim_stance=m->preview_throw_air?2:0;
    int64_t act=m->preview_throw_air?3:0;
    const FrameBox *a=row_box(d,f->cur), *b=row_box(ed,e->cur);
    *out=calc_int(0);
    if (!m->preview_throw_air) {
        int64_t row, erow;
        if (!(m->preview_throw_crouch ? frame_data_map_get(&d->start,frame_data_ga_key(3,1),&row) :
            standing_box(d,&row)!=NULL) || !standing_box(ed,&erow) || f->cur != row || e->cur != erow)
            return rr_unknown("ground throw requires known entry rows");
    }
    /* hit.c:291-349, explicit VS_FIGHT with CTRL_NO_THROW clear. */
    if (!a || !b ||
        !known(f,"catch_atck_ng_timer",0) || !known(f,"pl_stance",stance) ||
        !known(f,"disp_dir",1) || !known(e,"disp_dir",0) ||
        !known(e,"pl_type",0) || !known(e,"pl_stance",victim_stance) ||
        !known(e,"be_flag",1) || !known(e,"vital_new",ENGINE_VITAL_MAX) ||
        !known(e,"nml_catch_ng_timer",0) || !known(e,"dm_flag",-128) ||
        !known(e,"change_req",0) || !known(e,"team_no",0) ||
        !known(e,"catch_cnt",0) || !known(e,"routine_1",0) ||
        !known(e,"act_st",act)) return rr_unknown("throw eligibility is unknown");
    CalcVal fx=rrf_fget(m,f,"pos.x"), fy=rrf_fget(m,f,"pos.y"),
            ex=rrf_fget(m,e,"pos.x"), ey=rrf_fget(m,e,"pos.y"), gy=rrf_fget(m,e,"ground_y");
    if (fx.kind!=CV_F32 || fy.kind!=CV_F32 || ex.kind!=CV_F32 || ey.kind!=CV_F32 || gy.kind!=CV_F32)
        return rr_unknown("throw reach requires known fighter and victim positions");
    if ((!m->preview_throw_air && !(ey.u.f < gy.u.f + 15.0f*2.142857f)) ||
        !(a->atck_box2 & 0x8000)) return RS_OK;
    uint64_t ai=(uint64_t)a->atck_box2 & 0x1fff;
    if (ai >= d->hit_boxes.n) return rr_unknown("throw reach box is out of bounds");
    int64_t boxes[]={routine_run_wrap(b->catch_box,16,true),routine_run_wrap(b->catch_box2,16,true)};
    if (boxes[0] < 0) return rr_unknown("invalid primary victim catch box");
    for (size_t i=0;i<2;i++) {
        if (boxes[i] <= 0) continue;
        if ((uint64_t)boxes[i] >= ed->hit_boxes.n) return rr_unknown("victim catch box is out of bounds");
        if (overlap(&d->hit_boxes.v[ai],&ed->hit_boxes.v[boxes[i]],fx.u.f,fy.u.f,ex.u.f,ey.u.f)) {
            *out=routine_run_val_work(e);
            break;
        }
    }
    return RS_OK;
}

RrStatus rr_ground_throw_start(RrMachine *m, const RrRunOpts *opts)
{
    bool air=opts->airborne==1;
    bool command=!air && routine_run_command_throw_supported(m->data->char_id,
                       opts->preview_throw_button,opts->preview_throw_no);
    bool crouch=!air && opts->preview_throw_button==2 &&
        ((m->data->char_id==1 && opts->preview_throw_no==2) ||
         (m->data->char_id==6 && opts->preview_throw_no==1));
    if (!m->preview || !opts->preview_throw_opponent || opts->preview_throw_opponent->char_id != 0 ||
        !(command || (air ? routine_run_air_throw_supported(m->data->char_id, opts->preview_throw_button) :
                routine_run_ground_throw_supported(m->data->char_id, opts->preview_throw_button))) ||
        opts->preview_throw_no < 0 || (!command && opts->preview_throw_no > 63) ||
        (!command && !air && (m->data->char_id==1 || m->data->char_id==6) && !crouch))
        return rr_unknown("unsupported ground throw scenario");
    RrWork *f=m->fighter;
    RrWork *e=routine_run_work_new(m->arena,calc_sym("throw_target"),NULL);
    m->preview_throw_target=e;
    m->preview_throw_air=air;
    m->preview_throw_crouch=crouch;
    m->preview_throw_command=command?(unsigned)opts->preview_throw_no:0;
    m->preview_throw_data=opts->preview_throw_opponent;
    m->preview_throw_grips=opts->preview_throw_grips;
    if ((m->preview_throw_command==0x43 || (air && m->data->char_id==6)) && !m->preview_throw_grips)
        return rr_unknown("beam throw requires original Ryu grip data");
    if (air && m->data->char_id==0x11 && !m->preview_throw_grips)
        return rr_unknown("Jill air throw requires original Ryu grip data");
    if (air && m->data->char_id==0x37 && !m->preview_throw_grips)
        return rr_unknown("Jin air throw requires original Ryu grip data");
    VEC_PUSH(&m->works,e);
    float contact_x;
    if (!stance_contact(m->data,m->preview_throw_data,air?2:crouch?1:0,air?2:0,&contact_x))
        return rr_unknown("no valid push-box contact scenario");
    if (m->preview_throw_command==0x43 && contact_x>=200.0f)
        return rr_unknown("beam throw initial position outside fixed camera scenario");
    if (crouch) {
        float x;
        if (!stance_contact(m->data,m->preview_throw_data,0,0,&x))
            return rr_unknown("no valid crouch transition spacing");
        if (x>contact_x) contact_x=x;
    }
    /* Neutral jumps cannot begin with interpenetrating standing boxes.
     * Also leave clearance during either fighter's takeoff. */
    if (air) for (unsigned fs=0;fs<=2;fs+=2) for (unsigned es=0;es<=2;es+=2) {
        float x;
        if (!stance_contact(m->data,m->preview_throw_data,fs,es,&x))
            return rr_unknown("no valid paired jump takeoff spacing");
        if (x>contact_x) contact_x=x;
    }
    int64_t fr,er;
    ThrowJump fj={0},ej={0},fj0={0},ej0={0};
    if (air) {
        if (!jump_pair(m->data,m->preview_throw_data,opts->preview_source_root,&contact_x,&fj,&ej,&fj0,&ej0))
            return rr_unknown("no valid paired jump for air throw");
        fr=fj.row; er=ej.row;
    } else if (!(crouch ? frame_data_map_get(&m->data->start,frame_data_ga_key(3,1),&fr) :
                 standing_box(m->data,&fr)!=NULL) || !standing_box(m->preview_throw_data,&er))
        return rr_unknown("standing animation missing for throw");
    if (fr > INT32_MAX || er > INT32_MAX) return rr_unknown("standing row index is out of bounds");
    RrStatus st = rr_load_row(m,f,(int32_t)fr);
    if (st != RS_OK) return st;
    e->cur=(int32_t)er;
    const char *zeros[]={"routine_1","routine_2","routine_3","act_st","pl_stance","catch_atck_ng_timer","catch_flag"};
    for(size_t i=0;i<sizeof zeros/sizeof *zeros;i++){put(f,zeros[i],0);put(e,zeros[i],0);}
    if (crouch) {put(f,"pl_stance",1);put(f,"act_st",6);}
    if (air) {
        /* Initialize the normal-speed clamp from the same source table used
         * by pl_jump_move. The paired jump below supplies the actual pose
         * and velocity, rather than restarting the jump at throw entry. */
        if (m->data->char_id == 0x28 || m->data->char_id == 0x06) {
            put(f,"pl_dir",1);
            if ((st=rrf_preview_jump_start(m,opts->preview_source_root,0))!=RS_OK) return st;
        }
        put(f,"pl_stance",2);put(e,"pl_stance",2);
        put(f,"act_st",3);put(e,"act_st",3);
        put(f,"cg_ctr",routine_run_wrap(fj.ctr,8,true));
        put(f,"jump_dir",(int)fj.direction-1);put(f,"sjump_flag",0);
    }
    put(f,"pl_dir",1);put(f,"disp_dir",1);
    put(e,"pl_dir",0);put(e,"disp_dir",0);
    put(e,"pl_type",0);put(e,"work_no",1);put(e,"pl_no",1);
    put(e,"be_flag",1);put(e,"vital_new",ENGINE_VITAL_MAX);put(e,"dm_flag",-128);
    put(e,"nml_catch_ng_timer",0);put(e,"change_req",0);put(e,"team_no",0);
    put(e,"catch_cnt",0);put(e,"catch_dm_cnt",0);put(e,"dm_elem",0);
    put(e,"cpu_flag",0);
    if (m->preview_throw_command==0x43 || (air && m->data->char_id==6)) put(e,"wall_flag",0);
    /* pl_nml_atck_ck, pl_act.c: heavy normal with forward held. */
    put(f,"atck_lever",command?0x0400:crouch?0x1800:0x0800);put(f,"atck_pk",opts->preview_throw_button-1);
    put(f,"atck_level",1);put(f,"nml_no",2);
    CalcVal fv=routine_run_val_work(f),ev=routine_run_val_work(e),out;
    calc_map_set(f->fields,calc_sym("target_w"),ev);
    calc_map_set(e->fields,calc_sym("target_w"),fv);
    /* Jin's forward catch starts at the right corner, with the camera
     * already at its stage limit (scr.c:362,1427-1456). */
    float fx=air && m->data->char_id==0x37?1245.0f-contact_x:0.0f;
    if ((st=rrf_fset(m,f,"pos.x",calc_f32(fx)))!=RS_OK ||
        (st=rrf_fset(m,e,"pos.x",calc_f32(fx+contact_x)))!=RS_OK ||
        (st=rrf_fset(m,f,"pos.y",calc_f32(fj.y)))!=RS_OK ||
        (st=rrf_fset(m,e,"pos.y",calc_f32(ej.y)))!=RS_OK ||
        (st=rrf_fset(m,e,"ground_y",calc_f32(0)))!=RS_OK ||
        (st=rrf_fset(m,f,"ground_y",calc_f32(0)))!=RS_OK) return st;
    if (m->preview_cam_throw) {
        /* The camera at rest at eye (0, 95) before the catch: scr_x_normal moves eye_goal.x off 0 only for a point
         * past +-200 of it (src/scr.c:846-862), scr_y_normal rises only for a top past 350 (src/scr.c:881-885). */
        volatile float ex0=fx+contact_x, ft=fj.y+m->preview_cam_self_top, et=ej.y+m->preview_cam_rival_top;
        if (!(fabsf(fx)<=200.0f && fabsf(ex0)<=200.0f)) m->preview_cam_x_ok=false;
        /* an air throw's jumps: the fighter took off fj.x behind its catch x, the opponent in place (jump_pair);
         * both points stay within +-200 of eye 0 on every frame of the jumps only if the takeoff x does */
        if (air && !(fabsf(fx-fj.x)<=200.0f && fj.direction<=1 && ej.x==0.0f)) m->preview_cam_x_ok=false;
        if (!air && !(ft<=350.0f && et<=350.0f)) m->preview_cam_y_ok=false;
        if (air) {
            /* scr_y_normal resets rise_y each frame and eases eye.y a quarter of the way to 95 plus the higher top's
             * height past 350 (src/scr.c:461-467,873-890), so eye.y at the catch is the replay of both jumps from
             * the camera at rest: each point stays at 0 until its own takeoff, aligned so both reach (fj, ej) on the
             * frame before the catch, whose pl_nml_atck_ck comes before pl_jump_move (src/pl_main.c:524-537). The
             * replay must land on the same heights jump_pair found, or the y is left unknown. */
            ThrowJump a=fj0,b=ej0;
            unsigned last=fj.n>ej.n?fj.n:ej.n;
            float eye=95.0f;
            for (unsigned t=1;t<=last;t++) {
                if (t+fj.n>last) { a.y+=a.sy; a.sy+=a.ay; }
                if (t+ej.n>last) { b.y+=b.sy; b.sy+=b.ay; }
                volatile float at=a.y+m->preview_cam_self_top, bt=b.y+m->preview_cam_rival_top;
                float top=at;
                if (!(top>bt)) top=bt;
                rrv_cam_y_follow(top,true,NULL,&eye);
            }
            if (a.y==fj.y && b.y==ej.y) m->preview_cam_eye_y=eye;
            else m->preview_cam_y_ok=false;
        }
    }
    if (air && ((st=rrf_fset(m,f,"spd.y",calc_f32(fj.sy)))!=RS_OK ||
        (st=rrf_fset(m,f,"acc.y",calc_f32(fj.ay)))!=RS_OK ||
        (st=rrf_fset(m,f,"spd.x",calc_f32(fj.sx)))!=RS_OK ||
        (st=rrf_fset(m,f,"acc.x",calc_f32(fj.ax)))!=RS_OK)) return st;
    if (command) {
        /* Enter at the final accepted directional/button edge, before
         * the character's catch_com_ck selects or initializes a throw. */
        if ((st=routine_run_call(m,f,calc_sym("catch_com_ck"),&fv,1,&out))!=RS_OK) return st;
        if (!routine_run_val_eq(out,calc_int(1)) || !known(f,"catch_no",opts->preview_throw_no) ||
            !known(f,"routine_1",1) || !known(e,"routine_1",2))
            return rr_unknown("command catch was not accepted");
        return RS_OK;
    }
    char name[32];
    snprintf(name,sizeof name,"pl%02x_catch_ck",(unsigned)m->data->char_id);
    if ((st=routine_run_call(m,f,calc_sym(name),&fv,1,&out))!=RS_OK) return st;
    CalcVal n=routine_run_work_get(f,calc_sym("catch_no"));
    if (!routine_run_is_work(out) || out.u.work != e || n.kind != CV_INT ||
        calc_set_has(f->poisoned,calc_sym("catch_no")) || (n.u.i & 63)!=opts->preview_throw_no)
        return rr_unknown("catch check did not select the requested grounded throw");
    return rr_ground_throw_init(m);
}

RrStatus rr_ground_throw_init(RrMachine *m)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    CalcVal fv=routine_run_val_work(f),ev=routine_run_val_work(e),out;
    CalcVal n=routine_run_work_get(f,calc_sym("catch_no"));
    bool air=m->preview_throw_air,crouch=m->preview_throw_crouch;
    RrStatus st;
    char name[32];
    if (n.kind!=CV_INT || calc_set_has(f->poisoned,calc_sym("catch_no")) ||
        (m->preview_throw_command && n.u.i!=m->preview_throw_command))
        return rr_unknown("unverified catch initializer");
    /* pl_act.c:633-660: link the distinct works before the character
     * initializer, then enter PL_CATCH and PL_CAUGHT. */
    calc_map_set(f->fields,calc_sym("catch_w"),ev);
    calc_map_set(e->fields,calc_sym("catch_w"),fv);
    calc_map_set(f->fields,calc_sym("catch_pair.w"),ev);
    calc_map_set(e->fields,calc_sym("catch_pair.w"),fv);
    snprintf(name,sizeof name,"pl%02x_catch_set",(unsigned)m->data->char_id);
    if ((st=routine_run_call(m,f,calc_sym(name),&fv,1,&out))!=RS_OK) return st;
    put(f,"routine_1",1);put(f,"routine_2",0);put(f,"routine_3",0);put(f,"catch_flag",1);
    put(f,"old_act_st",air?3:crouch?6:0);put(f,"act_st",30);put(f,"team_type",0);put(f,"dm_flag",0);
    put(e,"catch_no",n.u.i);put(e,"routine_1",2);put(e,"old_act_st",air?3:0);put(e,"act_st",31);
    put(e,"catch_type",0);put(e,"routine_2",0);put(e,"routine_3",0);
    put(e,"catch_grip_old",-1);put(e,"hit_stop",0);put(e,"renda_cnt",0);
    put(e,"fly_flag",0);put(e,"dm_elem_old",0);put(e,"dm_elem",0);
    put(e,"ukemi_flag",120);put(e,"catch_dm_cnt",2);
    put(e,"dm_flag",0);
    return RS_OK;
}

/* pl_dmg.c:2137,2326: a held hit updates the victim's damage
 * bookkeeping, but unlike pl_damage does not install hit stop. In the
 * reviewed unboosted, standard-damage scenario the nominal hit damage
 * bounds actual damage (chrdef.c:110-146; pl_dmg.c:521-560).
 * Retain the bound only to exclude KO; do not expose it as exact health. */
RrStatus rr_ground_throw_damage(RrMachine *m)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    if (!e || !m->preview_fresh_main || m->preview_throw_released ||
        !known(e,"routine_1",2) || !known(e,"catch_type",0))
        return rr_unknown("held hit outside reviewed catch");
    switch (m->data->char_id) {
    case 0x14: case 0x15: case 0x21: case 0x25: break;
    case 0x01:
        if (m->preview_throw_crouch) break;
        return rr_unknown("unreviewed held-hit route");
    default: return rr_unknown("unreviewed held-hit route");
    }
    CalcVal at=routine_run_work_get(e,calc_sym("atck_no"));
    CalcVal owner=routine_run_work_get(e,calc_sym("catch_w"));
    if (at.kind!=CV_INT || calc_set_has(e->poisoned,calc_sym("atck_no")) ||
        calc_set_has(e->poisoned,calc_sym("catch_w")) ||
        !routine_run_is_work(owner) || owner.u.work!=f)
        return rr_unknown("unknown held-hit damage source");
    const HitData *hit=frame_data_hit(m->data,at.u.i & 0x7f);
    if (!hit || hit->damage<0 || hit->damage>=144-m->preview_throw_damage_bound ||
        hit->catch_ng_time || (hit->atck_kind & 0x20))
        return rr_unknown("held hit requires additional damage context");
    m->preview_throw_damage_bound+=hit->damage;
    const char *fields[]={"vital_new","vital_red","vital_dm","combo_damage",
        "dm_kind","dm_no","dm_lv","dm_dir","dm_atck_no","dm_at_w","hit_data_adrs",
        "dm_guard_type","dm_recover_time","dm_down_time","stun_cnt","stun_reset_timer","snap_partner"};
    for(size_t i=0;i<sizeof fields/sizeof *fields;i++)
        calc_set_add(e->poisoned,calc_sym(fields[i]));
    return RS_OK;
}

/* pl_dm.c:127-164. Jill's inverse grip moves the attacker relative to
 * the held Ryu. The camera may track either work: requiring both x
 * positions in +/-140 keeps every interpolated camera position within
 * the normal +/-285 wall margin. No clamp is needed in this scenario. */
RrStatus rr_ground_throw_inverse(RrMachine *m)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    CalcVal grip=routine_run_work_get(f,calc_sym("cg_rival"));
    CalcVal ex=rrf_fget(m,e,"pos.x"),ey=rrf_fget(m,e,"pos.y");
    CalcVal fx=rrf_fget(m,f,"pos.x");
    CalcVal dir=routine_run_work_get(e,calc_sym("disp_dir"));
    if (!m->preview_throw_grips || grip.kind!=CV_INT || (grip.u.i&255)>=128 ||
        calc_set_has(f->poisoned,calc_sym("cg_rival")) ||
        ex.kind!=CV_F32 || ey.kind!=CV_F32 || fx.kind!=CV_F32 ||
        dir.kind!=CV_INT || (dir.u.i!=0 && dir.u.i!=1) ||
        calc_set_has(e->poisoned,calc_sym("disp_dir")) || !known(f,"disp_dir",1))
        return rr_unknown("unknown inverse throw grip");
    const uint8_t *p=m->preview_throw_grips+8*(grip.u.i&255);
    int64_t x=routine_run_wrap((uint16_t)(p[0]|p[1]<<8),16,true);
    int64_t y=routine_run_wrap((uint16_t)(p[2]|p[3]<<8),16,true);
    float nx=ex.u.f+(dir.u.i?-1.0f:1.0f)*(float)x*1.6666666f;
    if (fabsf(fx.u.f)>=140.0f || fabsf(ex.u.f)>=140.0f || fabsf(nx)>=140.0f)
        return rr_unknown("inverse grip leaves reviewed camera geometry");
    RrStatus st=rrf_fset(m,f,"pos.x",calc_f32(nx));
    if (st!=RS_OK) return st;
    st=rrf_fset(m,f,"pos.y",calc_f32(ey.u.f-(float)y*2.142857f));
    if (st!=RS_OK) return st;
    put(e,"disp_dir",(p[5]&1)^1);
    put(e,"char_no.b.no",p[4]);
    put(e,"catch_grip_old",grip.u.i&255);
    e->cur=-1;
    calc_set_add(e->poisoned,calc_sym("prio"));
    calc_set_add(f->poisoned,calc_sym("prio"));
    return RS_OK;
}

/* Right corner: stage_right=1280, capped camera eye=960. Both works
 * remain to the right of eye-200 during the hold, so scr_x_normal cannot
 * move the camera away from its cap. Reproduce pl_wall_ck for the
 * attacker, followed by catch_pos_set and the victim's wall clamp. */
static RrStatus jin_corner_hold(RrMachine *m, int64_t grip)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    CalcVal fx=rrf_fget(m,f,"pos.x"),fy=rrf_fget(m,f,"pos.y");
    if (fx.kind!=CV_F32 || fy.kind!=CV_F32 || !isfinite(fx.u.f) ||
        fx.u.f<760.0f || fx.u.f>1400.0f || (grip&255)>=128 ||
        !known(f,"disp_dir",1)) return rr_unknown("Jin throw leaves reviewed corner geometry");
    const uint8_t *p=m->preview_throw_grips+8*(grip&255);
    float dx=(float)routine_run_wrap((uint16_t)(p[0]|p[1]<<8),16,true)*1.6666666f;
    float dy=(float)routine_run_wrap((uint16_t)(p[2]|p[3]<<8),16,true)*2.142857f;
    float x=fminf(fx.u.f,1245.0f),ex=x-dx;
    if (ex>=1245.0f) { ex=1245.0f; x=ex+dx; }
    if (x<760.0f || x>1245.0f || ex<760.0f || ex>1245.0f || fabsf(x-ex)>400.0f)
        return rr_unknown("Jin grip leaves fixed corner camera");
    RrStatus st;
    if ((st=rrf_fset(m,f,"pos.x",calc_f32(x)))!=RS_OK ||
        (st=rrf_fset(m,e,"pos.x",calc_f32(ex)))!=RS_OK ||
        (st=rrf_fset(m,e,"pos.y",calc_f32(fy.u.f+dy)))!=RS_OK) return st;
    put(e,"disp_dir",(p[5]&1)^1);put(e,"char_no.b.no",p[4]);
    put(e,"catch_grip_old",grip&255);e->cur=-1;
    put(e,"wall_flag",ex==1245.0f?1:0);
    calc_set_add(f->poisoned,calc_sym("prio"));
    calc_set_add(e->poisoned,calc_sym("prio"));
    /* all_move.c: the CHAIN_PLS list runs after the player works. In
     * pls37_00_init15 the first approach step runs on the spawn tick.
     * pls37_00_edge15/run15/pos15/come15: signed-short distance,
     * reverse-facing effect at the right screen edge, then proximity.
     * Once the effect starts waiting it never writes edge_flag again. */
    if (m->preview_throw_wall_running) {
        int dist=m->preview_throw_wall_dist;
        if ((float)dist>352.0f*1.6666666f) dist=586;
        dist=(int)((float)dist+8.0f*1.6666666f);
        m->preview_throw_wall_dist=dist;
        int d=(int)((1280.0f-(float)dist)-x);
        if (d>-16 && d<16) {
            calc_map_set(f->local,calc_sym("edge_flag"),calc_int(1));
            m->preview_throw_wall_running=false;
        }
    }
    return RS_OK;
}

RrStatus rr_ground_throw_tick(RrMachine *m)
{
    RrWork *f=m->fighter,*e=m->preview_throw_target;
    if (m->preview_throw_released) return RS_OK;
    CalcVal type=routine_run_work_get(e,calc_sym("catch_type"));
    if (type.kind!=CV_INT || calc_set_has(e->poisoned,calc_sym("catch_type")))
        return rr_unknown("unknown caught target release type");
    /* pl_caught: neutral target never escapes. The reviewed hold routines
     * only call catch_pos_set (pl_dm.c:39); the victim pose and position are
     * table-dependent and must not be used to drive the thrower's clock.
     * The preview displays the thrower alone. */
    if (!type.u.i) {
        /* pl_catch_escape, escape_init/escape_first_ck/escape_wait
         * (pl_act.c:424-466). No CPU, no buttons or directional input. */
        if (known(f,"hit_stop",0)) {
            if (known(e,"routine_3",0)) { put(e,"routine_3",1); put(e,"escape_timer",4); }
            if (known(e,"routine_3",1)) {
                CalcVal timer=routine_run_work_get(e,calc_sym("escape_timer"));
                if (timer.kind!=CV_INT || timer.u.i<=0) return rr_unknown("unknown victim escape timer");
                put(e,"escape_timer",timer.u.i-1);
                if(timer.u.i==1) put(e,"routine_3",2);
            }
        }
        if (known(f,"hit_stop",0)) {
            if (!known(f,"catch_flag",1)) return rr_unknown("victim no longer held by thrower");
            put(f,"catch_flag",0);
        }
        /* Grip lookup uses a victim-specific DAT catch-position table.
         * It does not alter the reviewed thrower's animation, but may
         * alter spatial fields and priority. Do not leave a stale pose
         * or coordinates accessible to an edited character routine. */
        CalcVal grip=routine_run_work_get(f,calc_sym("cg_rival"));
        if (grip.kind!=CV_INT || calc_set_has(f->poisoned,calc_sym("cg_rival")))
            return rr_unknown("unknown throw grip");
        if (m->preview_throw_air && m->data->char_id==0x37)
            return jin_corner_hold(m,grip.u.i);
        if (m->preview_throw_air && m->data->char_id==0x11) {
            /* s_pl11.c:3331-3335: the held victim stays in place
             * until the thrower enters the second substate. */
            CalcVal step=routine_run_work_get(f,calc_sym("routine_2"));
            CalcVal fx=rrf_fget(m,f,"pos.x"),ex=rrf_fget(m,e,"pos.x");
            if (step.kind!=CV_INT || calc_set_has(f->poisoned,calc_sym("routine_2")) ||
                fx.kind!=CV_F32 || ex.kind!=CV_F32 || fabsf(fx.u.f)>=140.0f ||
                fabsf(ex.u.f)>=140.0f)
                return rr_unknown("unknown inverse grip hold context");
            return step.u.i>=2?rr_ground_throw_inverse(m):RS_OK;
        }
        /* Cyclops's air throw (catch_no 0x84, s_pl06.c:2239) holds through the same hold_hit as the Beam Throw
         * (pl06_hold, catch_no & CATCH_NO_MASK 4, s_pl06.c:2779-2799), and catch_pos_set reads the same grip table
         * (src/pl_dm.c:39-56), so the same hold follows it while both x stay inside +-200. False if the air throw
         * took another hold routine. */
        if (m->preview_throw_command==0x43 || (m->preview_throw_air && m->data->char_id==6)) {
            /* s_pl06.c:2796-2799 calls catch_pos_set only while the
             * thrower's CG type is nonzero. Neutral beam direction leaves
             * both x positions fixed during the subsequent lift.
             * scr_x_normal leaves eye=0 when both x stay inside +/-200.
             * In that context pl_wall_ck cannot signal wall contact. */
            CalcVal cg=routine_run_work_get(f,calc_sym("cg_type"));
            CalcVal fx=rrf_fget(m,f,"pos.x");
            CalcVal ex=rrf_fget(m,e,"pos.x");
            if (cg.kind!=CV_INT || fx.kind!=CV_F32 || ex.kind!=CV_F32 ||
                calc_set_has(f->poisoned,calc_sym("cg_type")))
                return rr_unknown("unknown beam throw hold geometry");
            if (cg.u.i) {
                const uint8_t *p=m->preview_throw_grips+8*(grip.u.i&127);
                if ((grip.u.i&255)>=128 || !known(f,"disp_dir",1))
                    return rr_unknown("unreviewed beam grip");
                int64_t x=routine_run_wrap((uint16_t)(p[0]|p[1]<<8),16,true);
                int64_t y=routine_run_wrap((uint16_t)(p[2]|p[3]<<8),16,true);
                CalcVal fy=rrf_fget(m,f,"pos.y");
                if (fy.kind!=CV_F32) return rr_unknown("unknown beam throw grip height");
                ex=calc_f32(fx.u.f-(float)x*1.6666666f);
                RrStatus st=rrf_fset(m,e,"pos.x",ex);
                if (st!=RS_OK) return st;
                st=rrf_fset(m,e,"pos.y",calc_f32(fy.u.f+(float)y*2.142857f));
                if (st!=RS_OK) return st;
                put(e,"disp_dir",(p[5]&1)^1);
                put(e,"char_no.b.no",p[4]);
                e->cur=-1; /* held pose is not a recorded timeline */
                put(e,"catch_grip_old",grip.u.i&255);
            }
            if (fabsf(fx.u.f)>=200.0f || fabsf(ex.u.f)>=200.0f)
                return rr_unknown("beam throw leaves stationary camera scenario");
            put(e,"wall_flag",0);
            calc_set_add(e->poisoned,calc_sym("prio"));
            calc_set_add(f->poisoned,calc_sym("prio"));
            return RS_OK;
        }
        put(e,"catch_grip_old",grip.u.i & 255);
        e->cur=-1;
        calc_set_add(e->poisoned,calc_sym("pos"));
        calc_set_add(e->poisoned,calc_sym("disp_dir"));
        calc_set_add(e->poisoned,calc_sym("char_no.b.no"));
        calc_set_add(e->poisoned,calc_sym("prio"));
        calc_set_add(f->poisoned,calc_sym("pos.x"));
        calc_set_add(f->poisoned,calc_sym("prio"));
        /* PL24's ordinary punch hold selects catch_em_pos_set0 when
         * cg_flag1 is set (s_pl24.c:3545). This helper moves the
         * thrower's y as well. Neither coordinate may then be assumed. */
        if (m->data->char_id == 0x24) {
            CalcVal flag = routine_run_work_get(f,calc_sym("cg_flag1"));
            if (flag.kind != CV_INT || calc_set_has(f->poisoned,calc_sym("cg_flag1")))
                return rr_unknown("unknown PL24 grip positioning mode");
            if (flag.u.i) calc_set_add(f->poisoned,calc_sym("pos.y"));
        }
        return RS_OK;
    }
    if (known(e,"routine_2",0)) {
        CalcVal at=routine_run_work_get(e,calc_sym("atck_no"));
        /* caught_blow_init, caught_slam_init and caught_slam_hard_init
         * fetch hit data from catch_w, not dm_hit_w. Some ordinary air
         * throws set only the victim attack number (PL01, PL0D). */
        CalcVal dm=routine_run_work_get(e,calc_sym("catch_w"));
        if (at.kind!=CV_INT || calc_set_has(e->poisoned,calc_sym("atck_no")) ||
            calc_set_has(e->poisoned,calc_sym("catch_w")) ||
            !routine_run_is_work(dm) || dm.u.work!=f)
            return rr_unknown("throw release has unknown damage source");
        const HitData *hit=frame_data_hit(m->data,at.u.i & 0x7f);
        /* Standard damage and handicap, fresh full-health human Ryu,
         * no bonuses, no combo scaling. chrdef.c:110-146 gives unit
         * multipliers; KO or fly-screen requires additional clocks. */
        if (!hit || (type.u.i!=1 && type.u.i!=2 && type.u.i!=3 && type.u.i!=11) || hit->damage<0 ||
            hit->damage>=144-m->preview_throw_damage_bound || (hit->damage_type & 0x20) ||
            hit->hit_stop<0 || hit->hit_stop>127)
            return rr_unknown("unmodeled caught release");
        /* caught_blow_init, caught_slam_init, caught_down and
         * caught_slam_hard_init (pl_main.c:1794,2127,1932,2239).
         * Slam and down releases install hit stop; caught_down
         * increments catch_cnt by two. */
        put(e,"routine_2",1);put(e,"catch_cnt",type.u.i==3?2:1);put(e,"pl_stance",2);
        if(type.u.i==2 || type.u.i==3 || type.u.i==11){put(f,"hit_stop",hit->hit_stop);put(e,"hit_stop",hit->hit_stop);}
        m->preview_throw_released=true;
        if (m->preview_throw_air && m->data->char_id==0x37) {
            m->preview_throw_wall_running=false;
            calc_set_add(f->poisoned,calc_sym("pos.x"));
        }
        m->preview_throw_release_type=type.u.i;
        m->preview_throw_release_atck=at.u.i;
        /* Release movement, damage bookkeeping and victim animation are
         * outside this fighter-only preview; later reads must be unknown. */
        calc_set_add(e->poisoned,calc_sym("routine_1"));
        calc_set_add(e->poisoned,calc_sym("routine_2"));
        calc_set_add(e->poisoned,calc_sym("catch_type"));
        calc_set_add(e->poisoned,calc_sym("pl_stance"));
        calc_set_add(e->poisoned,calc_sym("vital_new"));
        calc_set_add(e->poisoned,calc_sym("dm_flag"));
        calc_set_add(e->poisoned,calc_sym("catch_cnt"));
        calc_set_add(f->poisoned,calc_sym("dm_flag"));
        calc_set_add(f->poisoned,calc_sym("catch_ng_timer"));
    }
    return RS_OK;
}
