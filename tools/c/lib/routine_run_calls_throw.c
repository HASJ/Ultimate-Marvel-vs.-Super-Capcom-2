/* routine_run_calls_throw: the throw scenarios of a preview (catch, hold, hit marks, dust, armor_set); armor_set, the last branch
 * before the routine's own functions, comes with them.
 * Branches 55 to 69 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_throw has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"
#include "char_props.h"
#include "src_patch.h"

RrStatus rr_calls_throw(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* pl_com.c:901-959,1229-1261. The representative fresh standing
     * command uses consecutive direction changes and a new button on
     * the final direction (timer 14, enough for light or heavy).
     * Validate the actual command array before admitting its final edge;
     * the character's catch check and dispatch still execute. */
    if (m->preview_throw_command && m->tick==1 && m->cur_func &&
        !strcmp(m->cur_func,"catch_com_ck") && !strcmp(name,"com_nml_ck") &&
        n==3 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        args[1].kind==CV_TBL && routine_run_is_scratch(args[2]) &&
        m->preview_fresh_main && !m->presses) {
        static const int64_t qcb[]={3,0x1000,0,0,0x1000,0x1400,0x0400,0x0200};
        static const int64_t hcb[]={5,0x1000,0,0,0x0800,0x1800,0x1000,0x1400,0x0400,0x0100};
        int64_t seq[10];
        bool short_command=m->data->char_id==1;
        size_t count=short_command?8:10;
        memcpy(seq,short_command?qcb:hcb,count*sizeof *seq);
        if(m->data->char_id==6){seq[2]=13;seq[9]=0x0300;}
        if(m->data->char_id==0x1e)seq[9]=0x0020;
        if (!args[1].u.tbl->int_rows || args[1].u.tbl->int_rows->n!=count)
            return rr_unknown("command throw table shape changed");
        for (size_t i=0;i<count;i++) {
            CalcVal v;
            RrStatus st=rr_index(m,args[1],calc_int(i),&v);
            if (st!=RS_OK) return st;
            if (!routine_run_val_eq(v,calc_int(seq[i])))
                return rr_unknown("command throw input table changed");
        }
        *out=calc_int(1);
        return RS_OK;
    }
    if (m->preview_throw_command && m->tick==1 && m->cur_func &&
        !strcmp(m->cur_func,"catch_com_ck") && !strcmp(name,"pl_catch_set") &&
        n==2 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        routine_run_is_work(args[1]) && args[1].u.work==m->preview_throw_target) {
        *out=calc_none();
        return rr_ground_throw_init(m);
    }
    /* pls09_05.c:17-134: held-victim tint and sparks do not change
     * the thrower or the victim's animation clock. */
    if (m->preview_throw_air && m->data->char_id==9 &&
        !strcmp(name,"pls09_05_set") && n==1 &&
        routine_run_is_work(args[0]) && args[0].u.work==m->fighter) {
        *out=calc_none();
        return RS_OK;
    }
    /* pl_sub.c:1264-1342. Both mash thresholds are strictly positive
     * regardless of RNG; with no inputs after the initial throw, neither
     * count decreases. Keep the random counters unknown to direct reads. */
    if (((m->preview_throw_crouch && m->data->char_id==1 && m->tick>10) ||
         (m->preview_throw_command==0xc3 && m->data->char_id==0x25)) &&
        !m->presses && (!m->has_held_switch || !m->held_switch) &&
        !m->preview_throw_released && n>=1 &&
        routine_run_is_work(args[0])) {
        RrWork *w=args[0].u.work;
        bool victim=w==m->preview_throw_target, fighter=w==m->fighter;
        unsigned bit=victim?1:2;
        if (n==2 && ((victim && !strcmp(name,"hold_renda_set")) ||
                     (fighter && !strcmp(name,"catch_renda_set"))) &&
            routine_run_val_eq(args[1],calc_int(victim?20:3))) {
            m->preview_throw_renda|=bit;
            calc_set_add(w->poisoned,calc_sym("renda_timer"));
            if (fighter) calc_set_add(w->poisoned,calc_sym("renda_max"));
            *out=calc_none();
            return RS_OK;
        }
        if (n==1 && m->tick>10 && (m->preview_throw_renda&bit) &&
            calc_set_has(w->poisoned,calc_sym("renda_timer")) &&
            m->preview_throw_damage_bound<144 &&
            ((victim && !strcmp(name,"hold_renda_ck")) ||
             (fighter && !strcmp(name,"catch_renda_ck")))) {
            *out=calc_int(0);
            return RS_OK;
        }
    }
    if (m->preview_throw_air && m->data->char_id==0x11 &&
        !strcmp(name,"catch_em_pos_set1") && n==2 &&
        routine_run_is_work(args[0]) && args[0].u.work==m->fighter &&
        routine_run_is_work(args[1]) && args[1].u.work==m->preview_throw_target) {
        *out=calc_none();
        return rr_ground_throw_inverse(m);
    }
    if (m->preview_throw_target && !strcmp(name,"catch_damage") &&
        n==1 && routine_run_is_work(args[0]) && args[0].u.work==m->fighter) {
        *out=calc_none();
        return rr_ground_throw_damage(m);
    }
    if (m->preview_throw_target && (!strcmp(name, "nage_hit_set") || !strcmp(name, "catch_gauge_add") ||
        !strcmp(name, "catch_se_req"))) {
        /* Presentation/gauge only in reviewed ordinary throw routes. */
        *out = calc_none();
        return RS_OK;
    }
    /* Akuma's air throw requests landing dust (s_pl1e.c:3049).
     * land_dust.c:230-240 updates effects, vibration and land_flag only. */
    if (m->preview_throw_air && m->preview_throw_target &&
        (m->data->char_id == 0x1e || m->data->char_id==0x05) &&
        !strcmp(name,"land_dust_set") && n == 2 && routine_run_is_scratch(args[0]) &&
        args[1].kind == CV_INT) {
        *out = calc_none();
        return RS_OK;
    }
    /* Gambit's throw release requests a hit mark and sound only
     * (s_pl28.c:2516-2517, hit_mark.c:44, sound.c:843). */
    if (m->preview_throw_target && (m->preview_throw_command==0xc3 ||
        (m->preview_throw_air && (m->data->char_id == 0x28 || m->data->char_id == 0x15 || m->data->char_id == 0x25))) &&
        ((!strcmp(name,"hitmark_set") && n == 4 && routine_run_is_scratch(args[0]) &&
          args[1].kind == CV_INT && args[2].kind == CV_INT && args[3].kind == CV_INT) ||
         (!strcmp(name,"hit_se_req") && n == 2 && routine_run_is_work(args[0]) &&
          args[0].u.work == m->preview_throw_target && args[1].kind == CV_INT))) {
        *out = calc_none();
        return RS_OK;
    }
    /* Ken's jump_k_dust only requests landing sound and dust effects
     * (s_pl27.c:3051, sound.c:812, ef_dust.c:92). */
    if (m->preview_throw_air && m->data->char_id == 0x27 &&
        !strcmp(name,"jump_k_dust") && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter) {
        *out=calc_none();
        return RS_OK;
    }
    /* hit_mark.c:118-153: these spawn marks at an offset; neither
     * helper writes to the attacker or victim animation clock. */
    if (m->preview_throw_target && n >= 2 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter && routine_run_is_scratch(args[1]) &&
        (((!strcmp(name,"hit_mark_set") || !strcmp(name,"hit_mark_set1")) && n == 3 && args[2].kind == CV_INT) ||
         (!strcmp(name,"catch_hit_mark_set") && n == 2))) {
        *out = calc_none();
        return RS_OK;
    }
    /* Jin's type-15 wall effect has timing feedback: the approach is
     * stepped after player movement in rr_ground_throw_tick. */
    if (m->preview_throw_air && m->data->char_id==0x37 &&
        !strcmp(name,"pls37_00_set") && n==3 && routine_run_is_work(args[0]) &&
        args[0].u.work==m->fighter && routine_run_val_eq(args[1],calc_int(15)) &&
        routine_run_val_eq(args[2],calc_int(0))) {
        if (m->preview_throw_wall_running || m->preview_throw_wall_dist)
            return rr_unknown("duplicate Jin throw wall effect");
        m->preview_throw_wall_running=true;
        *out=calc_none();
        return RS_OK;
    }
    /* Marrow's throw overlay only follows the master's CG flag and
     * position; src/pls16_03.c never writes back to the fighter. */
    if (m->preview_throw_target && m->data->char_id == 0x16 &&
        !strcmp(name, "pls16_03_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        (routine_run_val_eq(args[1],calc_int(0)) ||
         (m->preview_throw_air && routine_run_val_eq(args[1],calc_int(1))))) {
        *out = calc_none();
        return RS_OK;
    }
    /* hit.c:291-318: both catch checks return NULL when no throw box
     * overlaps the target. A preview is explicitly a no-contact whiff. */
    if (m->preview && (!strcmp(name, "pl_catch_ck") || !strcmp(name, "pl_catch_ck2")) &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work == m->fighter) {
        if (m->preview_throw_target) {
            if (strcmp(name, "pl_catch_ck") || m->tick != 1) return rr_unknown("unmodeled additional catch check");
            return rr_ground_throw_check(m, out);
        }
        *out = calc_int(0);
        return RS_OK;
    }
    /* pl_dmg.c:2589-2600. Model the explicit armour parameters; resetting to
     * character defaults requires armor_tbl (not modeled here). No hit occurs
     * in preview, but retain the actual fields rather than making the call inert. */
    if (m->preview && !strcmp(name, "armor_set") && n == 4 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[2].kind == CV_INT && args[3].kind == CV_INT) {
        int64_t a = routine_run_wrap(args[2].u.i, 8, true);
        int64_t b = routine_run_wrap(args[3].u.i, 8, false);
        if (!a && !b) {
            CharPropsInts values = {0};
            SrcPatchErr err = {0};
            int64_t cid = m->data->char_id;
            bool valid = cid >= 0 && cid < 59 &&
                char_props_table_values(m->preview_source_root, "src/chrdef.c", "armor_tbl", &values, &err) &&
                values.n == 59 * 2;
            if (valid) {
                a = routine_run_wrap(values.v[cid * 2], 8, true);
                b = routine_run_wrap(values.v[cid * 2 + 1], 8, true);
            }
            src_patch_err_free(&err);
            VEC_FREE(&values);
            if (!valid) return rr_unknown("armor_set needs the character's default armor table");
        }
        const char *fields[] = {"armor_timer", "armor_hit_flag", "armor_cnt", "armor_time", "armor_max"};
        int64_t vals[] = {routine_run_wrap(args[1].u.i, 16, true), 0, 0, a, b};
        for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
            RrStatus st = routine_run_work_set(m, m->fighter, calc_sym(fields[i]), calc_int(vals[i]));
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    *handled = false;
    return RS_OK;
}
