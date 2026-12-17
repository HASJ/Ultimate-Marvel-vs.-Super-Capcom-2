/* routine_run_calls_effect_anim: the effect sprites' short animation rows (ef_char_set, ef_char_set2, ef_char_move; src/pl_char.c).
 * Branches 9 to 13 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_effect_anim has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_effect_anim(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* pl_char.c:46-72: select the actual short effect row. The chain's
     * sprite selections are not fighter animation transitions. */
    if (m->preview && !strcmp(name, "ef_char_set2") && n == 4 && m->fx && m->fx->cur_file &&
        (!strcmp(m->fx->cur_file->stem, "shl30_03") || !strcmp(m->fx->cur_file->stem, "shl30_01") ||
         (m->preview_coil && !strcmp(m->fx->cur_file->stem, "pls30_00"))) &&   /* pls30_00.c:112, the drain pieces */
        args[0].kind == CV_WORK && args[0].u.work->fx && args[0].u.work->fx->linked &&
        !strcmp(args[0].u.work->fx->stem, m->fx->cur_file->stem)) {
        int64_t idx;
        if (args[1].kind != CV_INT || args[1].u.i != 27 || args[2].kind != CV_INT ||
            args[2].u.i < 0 || args[2].u.i > 255 || args[3].kind != CV_INT || args[3].u.i < 0 ||
            !frame_data_map_get(&m->data->start,frame_data_ga_key(27,args[2].u.i),&idx) ||
            idx < 0 || (uint64_t)idx >= m->data->rows.n ||
            (uint64_t)args[3].u.i >= m->data->rows.n-(uint64_t)idx ||
            !m->data->rows.v[idx+args[3].u.i].is_ef)
            return rr_unknown("Omega chain requires a known short effect row");
        size_t saved = m->states.n;
        RrStatus st = rr_char_set(m,args[0].u.work,27,args[2].u.i,args[3].u.i);
        m->states.n = saved;
        if (st == RS_OK && !strcmp(m->fx->cur_file->stem,"shl30_03")) {
            RrOpaque *ptr = routine_run_opaque_new(m->arena,calc_sym("strike_short_row"));
            ptr->row = args[0].u.work->cur;
            calc_map_set(args[0].u.work->fields,calc_sym("cg_adrs"),routine_run_val_opaque(ptr));
        }
        *out = calc_none();
        return st;
    }
    /* pls30_00.c:130-149: ground contact starts the separate short
     * sprite effect, which advances to END and frees itself. */
    if (m->preview && m->data->char_id == 0x30 && m->fx && m->fx->cur_file &&
        !strcmp(m->fx->cur_file->stem,"pls30_00") && m->cur_func &&
        !strcmp(m->cur_func,"pls30_00_ground") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked ||
            strcmp(args[0].u.work->fx->stem,"pls30_00"))
            return rr_unknown("Coil ground effect requires its live sprite work");
        RrWork *ew = args[0].u.work;
        if (!routine_run_val_eq(routine_run_work_get(ew,calc_sym("master_w")),routine_run_val_work(m->fighter)) ||
            !routine_run_val_eq(routine_run_work_get(ew,calc_sym("type")),calc_int(2)))
            return rr_unknown("Coil ground effect requires its source type and owner");
        if (set) {
            int64_t idx;
            if (args[1].kind != CV_INT || args[1].u.i != 27 ||
                args[2].kind != CV_INT || args[2].u.i != 11 ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,11),&idx) ||
                idx < 0 || (uint64_t)idx >= m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Coil ground effect requires its short sprite rows");
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,27,11,0);
            m->states.n = saved;
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (uint64_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Coil ground effect has no short sprite row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
    }
    if (m->preview && m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move")) && m->fx && m->fx->cur_file) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked)
            return rr_unknown("Soul Gem effect animation requires live work");
        RrWork *ew=args[0].u.work;
        bool circle=!strcmp(ew->fx->stem,"pls36_03") && !strcmp(m->fx->cur_file->stem,"pls36_03") &&
            routine_run_val_eq(routine_run_work_get(ew,calc_sym("master_w")),routine_run_val_work(m->fighter)) &&
            routine_run_val_eq(routine_run_work_get(ew,calc_sym("type")),calc_int(6));
        CalcVal master=routine_run_work_get(ew,calc_sym("master_w"));
        CalcVal type=routine_run_work_get(ew,calc_sym("type"));
        bool part=!strcmp(ew->fx->stem,"shl36_04") && !strcmp(m->fx->cur_file->stem,"shl36_04") &&
            master.kind==CV_WORK && master.u.work->fx && master.u.work->fx->linked &&
            !strcmp(master.u.work->fx->stem,"shl36_04") &&
            routine_run_val_eq(routine_run_work_get(master.u.work,calc_sym("master_w")),routine_run_val_work(m->fighter)) &&
            type.kind==CV_INT && type.u.i>=2 && type.u.i<=7;
        if (!circle && !part) return rr_unknown("Soul Gem animation outside reviewed hand parts/circles");
        if (set) {
            int64_t idx, anim=circle?20:15;
            if (!routine_run_val_eq(args[1],calc_int(27)) || !routine_run_val_eq(args[2],calc_int(anim)) ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,anim),&idx) ||
                idx<0 || (uint64_t)idx>=m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Soul Gem effect requires the source short animation rows");
            size_t saved=m->states.n;
            RrStatus st=rr_char_set(m,ew,27,anim,0);
            m->states.n=saved;
            *out=calc_none();
            return st;
        }
        if (ew->cur<0 || (uint64_t)ew->cur>=m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Soul Gem effect has no short animation row");
        int64_t end;
        RrStatus st=rr_char_move(m,ew,&end);
        if(st==RS_OK)*out=calc_int(end);
        return st;
    }
    if (m->preview && m->data->char_id == 0x17 && m->entry &&
        !strcmp(m->entry,"sp_timeflip") &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_move"))) {
        bool set = !strcmp(name,"ef_char_set");
        if (n != (set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked ||
            strcmp(args[0].u.work->fx->stem,"pls17_04"))
            return rr_unknown("Time Flip effect animation requires live sprite effect");
        RrWork *ew = args[0].u.work;
        CalcVal owner = routine_run_work_get(ew,calc_sym("master_w"));
        if (owner.kind != CV_WORK || owner.u.work != m->fighter)
            return rr_unknown("Time Flip sprite effect has unknown owner");
        /* pl_char.c:17-40,76-90 use the same signed byte counter and
         * END loop as pl_char_* but with the short EF_FRAME rows. */
        if (set) {
            int64_t idx;
            if (args[1].kind != CV_INT || args[1].u.i != 27 ||
                args[2].kind != CV_INT || args[2].u.i < 6 || args[2].u.i > 9 ||
                !frame_data_map_get(&m->data->start,frame_data_ga_key(27,args[2].u.i),&idx) ||
                idx < 0 || (size_t)idx >= m->data->rows.n || !m->data->rows.v[idx].is_ef)
                return rr_unknown("Time Flip requires its short effect animation rows");
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,27,args[2].u.i,0);
            m->states.n = saved;
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (size_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("Time Flip sprite effect has no short animation row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
    }
    /* pl_char.c:17-40 ef_char_set, 46-72 ef_char_set2, 76-90 ef_char_move on any live effect work of a preview: the
     * effect's short EF_CHAR_DATA rows of group:no, stepped with the same signed byte counter and END loop as
     * pl_char_*. A group:no without a short row, or a value the run does not hold, stays unknown. */
    if (m->preview && m->fx && m->fx->cur_file &&
        (!strcmp(name,"ef_char_set") || !strcmp(name,"ef_char_set2") || !strcmp(name,"ef_char_move"))) {
        bool set = strcmp(name,"ef_char_move") != 0, set2 = !strcmp(name,"ef_char_set2");
        if (n != (set2 ? 4u : set ? 3u : 1u) || args[0].kind != CV_WORK ||
            !args[0].u.work->fx || !args[0].u.work->fx->linked)
            return rr_unknown("%s of a work the run does not hold", name);
        RrWork *ew = args[0].u.work;
        if (set) {
            int64_t idx, frame = set2 ? (args[3].kind == CV_INT ? args[3].u.i : -1) : 0;
            if (args[1].kind != CV_INT || args[2].kind != CV_INT || frame < 0)
                return rr_unknown("an argument the run does not hold: %s", name);
            /* the parameters are Uint8 (include/ef_char.h:22) */
            int64_t grp = args[1].u.i & 255, no = args[2].u.i & 255;
            if (!frame_data_map_get(&m->data->start,frame_data_ga_key(grp,no),&idx) ||
                idx < 0 || (uint64_t)idx >= m->data->rows.n ||
                (uint64_t)frame >= m->data->rows.n-(uint64_t)idx)
                return rr_unknown("%s of %lld:%lld, which has no short effect row", name, (long long)grp, (long long)no);
            /* An animation of full CHAR_DATA rows (data/char_17.c:1772-1782 pl17_effect_03, set by src/pls17_00.c:71
             * ef_char_set( ew, 23, 3 ) and stepped by pl_char_move at src/pls17_00.c:86): the short record is the first
             * eight bytes of the row (include/char_tbl.h:31-38), and ef_char_set clears the three words after it
             * (src/pl_char.c:26-29: cg_prio to cg_flag1, cg_se to cg_flag2, cg_rival and the frame box). It stays on
             * that row when its counter is not 0; otherwise it would step eight bytes into the row, and a frame of
             * ef_char_set2 would land inside a row too. */
            bool full = !m->data->rows.v[idx+frame].is_ef;
            if (full && (frame != 0 || (m->data->rows.v[idx].ctr & 255) == 0))
                return rr_unknown("%s of %lld:%lld, which has no short effect row", name, (long long)grp, (long long)no);
            size_t saved = m->states.n;
            RrStatus st = rr_char_set(m,ew,grp,no,frame);
            m->states.n = saved;
            if (st == RS_OK && full) {
                calc_map_set(ew->fields, calc_sym("cg_flag1"), calc_int(0));
                calc_map_set(ew->fields, calc_sym("cg_atck_flag"), calc_int(0));
                calc_map_set(ew->fields, calc_sym("cg_rival"), calc_int(0));
            }
            *out = calc_none();
            return st;
        }
        if (ew->cur < 0 || (uint64_t)ew->cur >= m->data->rows.n || !m->data->rows.v[ew->cur].is_ef)
            return rr_unknown("ef_char_move of a work with no short effect row");
        int64_t end;
        RrStatus st = rr_char_move(m,ew,&end);
        if (st == RS_OK) *out = calc_int(end);
        return st;
    }
    *handled = false;
    return RS_OK;
}
