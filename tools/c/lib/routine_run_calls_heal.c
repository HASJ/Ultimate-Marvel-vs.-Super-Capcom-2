/* routine_run_calls_heal: Jill's heal assist in a preview: the reach test, the recovery event and the sprite effect (pls11_00).
 * Branches 7 and 8 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_heal has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine_values.h"
#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_heal(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    if (m->preview_heal_partner && m->cur_func && !strcmp(m->cur_func,"heal_hit")) {
        RrWork *partner=m->preview_heal_partner;
        if (!strcmp(name,"heal_hit_ck")) {
            if (n!=1 || args[0].kind!=CV_WORK || args[0].u.work!=m->fighter)
                return rr_unknown("Heal overlap requires the assisting fighter");
            const FdPlDatCharData *d=m->data,*p=m->preview_heal_data;
            RrWork *f=m->fighter;
            if (!p || f->cur<0 || (uint64_t)f->cur>=d->rows.n ||
                partner->cur<0 || (uint64_t)partner->cur>=p->rows.n)
                return rr_unknown("Heal overlap requires valid animation rows");
            int64_t fb=d->rows.v[f->cur].box,pb=p->rows.v[partner->cur].box;
            if (fb<0 || (uint64_t)fb>=d->frame_boxes.n || pb<0 || (uint64_t)pb>=p->frame_boxes.n)
                return rr_unknown("Heal overlap requires valid frame boxes");
            int64_t ai=d->frame_boxes.v[fb].atck_box2&255;
            const FrameBox *body=&p->frame_boxes.v[pb];
            int64_t ids[]={body->body_box0,body->body_box1,body->body_box2,body->body_box3};
            if ((uint64_t)ai>=d->hit_boxes.n) return rr_unknown("Heal reach box out of bounds");
            CalcVal fx=rrf_fget(m,f,"pos.x"),fy=rrf_fget(m,f,"pos.y"),
                    px=rrf_fget(m,partner,"pos.x"),py=rrf_fget(m,partner,"pos.y");
            CalcVal fd=routine_run_work_get(f,calc_sym("disp_dir")),
                    pd=routine_run_work_get(partner,calc_sym("disp_dir"));
            if (fx.kind!=CV_F32 || fy.kind!=CV_F32 || px.kind!=CV_F32 || py.kind!=CV_F32 ||
                fd.kind!=CV_INT || pd.kind!=CV_INT || fd.u.i<0 || fd.u.i>1 || pd.u.i<0 || pd.u.i>1 ||
                !routine_run_val_eq(rrf_fget(m,f,"scale.x"),calc_f32(1.0f)) ||
                !routine_run_val_eq(rrf_fget(m,f,"scale.y"),calc_f32(1.0f)))
                return rr_unknown("Heal reach requires known unit-scale geometry");
            /* hit.c:358-382, atck_box2 low byte vs body0..3,
             * with body3 checked only when nonzero (heal_hit_ck). */
            const HitBox *a=&d->hit_boxes.v[ai];
            bool hit=false;
            for(size_t i=0;i<4;i++) {
                if(i==3 && !ids[i]) continue;
                if(ids[i]<0 || (uint64_t)ids[i]>=p->hit_boxes.n)
                    return rr_unknown("Heal teammate body box out of bounds");
                const HitBox *b=&p->hit_boxes.v[ids[i]];
                float ax=(float)routine_run_wrap(a->x,16,true)*1.6666666f;
                float bx=(float)routine_run_wrap(b->x,16,true)*1.6666666f;
                float aw=(float)routine_run_wrap(a->w,16,true)*1.6666666f;
                float bw=(float)routine_run_wrap(b->w,16,true)*1.6666666f;
                float ay=-(float)routine_run_wrap(a->y,16,true)*2.142857f+fy.u.f;
                float by=-(float)routine_run_wrap(b->y,16,true)*2.142857f+py.u.f;
                float ah=(float)routine_run_wrap(a->h,16,true)*2.142857f;
                float bh=(float)routine_run_wrap(b->h,16,true)*2.142857f;
                ax=(fd.u.i?-ax:ax)+fx.u.f; bx=(pd.u.i?-bx:bx)+px.u.f;
                if(aw!=0 && ah!=0 && fabsf(ax-bx)<=aw+bw && fabsf(ay-by)<=ah+bh) {hit=true;break;}
            }
            *out=calc_int(hit);
            return RS_OK;
        }
        if (!strcmp(name,"vital_add_dmg")) {
            if(n!=2 || args[0].kind!=CV_WORK || args[0].u.work!=partner ||
               args[1].kind!=CV_INT || (args[1].u.i!=10 && args[1].u.i!=20) || m->preview_heal_applied)
                return rr_unknown("Heal requires one source recovery event");
            CalcVal v=routine_run_work_get(partner,calc_sym("vital_new")),
                    red=routine_run_work_get(partner,calc_sym("vital_red"));
            if(v.kind!=CV_INT || red.kind!=CV_INT || v.u.i<=0 || v.u.i>red.u.i || red.u.i>ENGINE_VITAL_MAX)
                return rr_unknown("Heal teammate vitality is unknown");
            int64_t next=v.u.i+args[1].u.i;
            if(next>red.u.i) next=red.u.i;
            m->preview_heal_applied=true;
            *out=calc_none();
            return routine_run_work_set(m,partner,calc_sym("vital_new"),calc_int(next));
        }
        /* hit_puff.c:puff_ef_set -> puff_set creates only cosmetic
         * particles, no teammate vitality, animation or action writes. */
        if (!strcmp(name,"puff_ef_set") && n==2 && args[0].kind==CV_WORK &&
            args[0].u.work==partner && routine_run_val_eq(args[1],calc_int(4))) {
            *out=calc_none();
            return RS_OK;
        }
    }
    if (m->preview_heal_partner && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"pls11_00") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set=!strcmp(name,"ef_char_set");
        if(n!=(set?3u:1u) || args[0].kind!=CV_WORK || !args[0].u.work->fx ||
           !args[0].u.work->fx->linked || strcmp(args[0].u.work->fx->stem,"pls11_00"))
            return rr_unknown("Heal sprite must be a live effect");
        RrWork *w=args[0].u.work;
        CalcVal sub=routine_run_work_get(w,calc_sym("sub_type"));
        if(!routine_run_val_eq(routine_run_work_get(w,calc_sym("type")),calc_int(8)) ||
           !routine_run_val_eq(routine_run_work_get(w,calc_sym("master_w")),routine_run_val_work(m->fighter)) ||
           sub.kind!=CV_INT || sub.u.i<0 || sub.u.i>1)
            return rr_unknown("Heal sprite has wrong subtype or owner");
        if(set) {
            int64_t row,anim=16+sub.u.i;
            if(!routine_run_val_eq(args[1],calc_int(27)) || !routine_run_val_eq(args[2],calc_int(anim)) ||
               !frame_data_map_get(&m->data->start,frame_data_ga_key(27,anim),&row) ||
               row<0 || (uint64_t)row>=m->data->rows.n || !m->data->rows.v[row].is_ef)
                return rr_unknown("Heal requires actual short sprite animation");
            size_t saved=m->states.n;
            RrStatus st=rr_char_set(m,w,27,anim,0);
            m->states.n=saved;
            *out=calc_none();
            return st;
        }
        if(w->cur<0 || (uint64_t)w->cur>=m->data->rows.n || !m->data->rows.v[w->cur].is_ef)
            return rr_unknown("Heal sprite animation row is invalid");
        int64_t end;
        RrStatus st=rr_char_move(m,w,&end);
        if(st==RS_OK)*out=calc_int(end);
        return st;
    }
    *handled = false;
    return RS_OK;
}
