/* routine_run_calls_cosmetic: a fighter's body in a preview: BODY_SIZE_SET, the shadow, the palette and the dir_move of two falls.
 * Branches 31 to 35 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_cosmetic has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_cosmetic(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    /* s_pl1c.c/s_pl1d.c: color_set only writes the palette through
     * ef_color_set, unlike color_start/color_move which control timing. */
    /* BODY_SIZE_SET( w, l ) is *( Uint32 * )&( w )->size_top = ( l ) (include/pl_work.h:653): four adjacent unsigned
     * byte extents, size_top to size_back, in little-endian order; an unknown l leaves all four unknown. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "BODY_SIZE_SET") &&
        n == 2 && routine_run_is_work(args[0]) && args[0].u.work->fx) {
        static const char *const fields[] = {"size_top","size_bottom","size_front","size_back"};
        for (unsigned i = 0; i < 4; i++) {
            RrStatus st = routine_run_work_set(m, args[0].u.work, calc_sym(fields[i]),
                                               args[1].kind == CV_INT
                                               ? calc_int(((uint32_t)args[1].u.i >> (i*8)) & 255) : calc_none());
            if (st != RS_OK) return st;
        }
        *out = calc_none();
        return RS_OK;
    }
    /* shadow.c:13-72: the shadow is a CHAIN_BACK sprite that only reads its master (and frees itself once the master's
     * routine_0 reaches 2); it never writes the master, so a shot's shadow changes nothing the preview follows. */
    if (m->preview && m->fx && m->fx->cur_file && !strcmp(name, "pl_shadow_set") &&
        n == 1 && routine_run_is_work(args[0]) && args[0].u.work->fx) {
        *out = calc_none();
        return RS_OK;
    }
    if (rr_preview_color_cycle(m) && !strcmp(name, "color_set") && n == 2 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter &&
        args[1].kind == CV_INT && args[1].u.i >= 0 &&
        args[1].u.i < (m->data->char_id == 0x1c ? 6 : 12)) {
        *out = calc_none();
        return RS_OK;
    }
    /* o_sub1.c:dir_move, Cajun Strike's fall only (s_pl28.c:1604). These come before the dir_move call hook
     * (routine_run_float_eval.c c_dir_move), which takes only a live effect work moving itself. */
    if (m->preview && m->data->char_id == 0x36 && m->entry && !strcmp(m->entry,"sp_soul") &&
        n == 2 && !strcmp(name,"dir_move") && !strcmp(m->cur_func,"pls36_03_move")) {
        *out=calc_none();
        return rrf_preview_dir_move(m,args[0],args[1]);
    }
    if (m->preview && m->preview_corner_whiff && m->data->char_id == 0x28 && n == 2 &&
        !strcmp(name, "dir_move") && m->entry && !strcmp(m->entry, "sp_strike") &&
        !strcmp(m->cur_func, "strike_fall"))
        { *out = calc_none(); return rrf_preview_dir_move(m, args[0], args[1]); }
    *handled = false;
    return RS_OK;
}
