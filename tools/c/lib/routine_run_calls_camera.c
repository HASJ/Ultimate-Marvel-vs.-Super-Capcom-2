/* routine_run_calls_camera: the camera calls of a preview (scr_excep_set, scr_excep_clr; src/scr.c).
 * Branches 3 to 5 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_camera has its place in rr_call_runs. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"

RrStatus rr_calls_camera(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    *handled = true;
    if (m->preview_dynamic_camera && !strcmp(name,"scr_excep_set")) {
        if(n!=3 || args[0].kind!=CV_WORK || args[0].u.work!=m->fighter ||
            args[1].kind!=CV_INT || args[2].kind!=CV_INT ||
            (args[1].u.i!=0 && args[1].u.i!=1 && args[1].u.i!=7) ||
            (args[2].u.i!=0 && args[2].u.i!=3 && args[2].u.i!=4 && args[2].u.i!=7))
            return rr_unknown("unreviewed camera exception mode");
        m->preview_camera_y_mode=(unsigned)args[2].u.i;
        *out=calc_none(); return RS_OK;
    }
    if (m->preview_dynamic_camera && !strcmp(name,"scr_excep_clr") && n==0) {
        m->preview_camera_y_mode=0;
        *out=calc_none(); return RS_OK;
    }
    /* Observe camera mode changes in an ordinary preview without failing the move (src/scr.c:620,1271-1363). */
    if (!m->preview_dynamic_camera && !m->bee && !m->preview_coil && (m->preview_cam_x_ok || m->preview_cam_y_ok)) {
        if (!strcmp(name, "scr_excep_set")) {
            if (n == 3 &&((args[0].kind == CV_INT && args[0].u.i == 0) ||
                           (args[0].kind == CV_WORK && args[0].u.work == m->fighter))) {
                bool ignore = args[0].kind == CV_WORK && m->preview_assist; /* src/scr.c:1353: team_no != 0 */
                if (!ignore) {
                    if (args[1].kind != CV_INT) m->preview_cam_x_ok = false;
                    else if (args[1].u.i != 13) {
                        m->preview_cam_x_mode = (unsigned)args[1].u.i;
                        if (args[1].u.i != 0 && args[1].u.i != 1 && args[1].u.i != 2) m->preview_cam_x_ok = false;
                    }
                    if (args[2].kind != CV_INT) m->preview_cam_y_ok = false;
                    else if (args[2].u.i != 13) {
                        m->preview_cam_y_mode = (unsigned)args[2].u.i;
                        /* Y modes 3 and 4 follow side 0's or side 1's point (src/scr.c:281, 970-1006 scr_y_pl1 and
                         * scr_y_pl2; scr_pl1w = team_w[0][0], src/scr.c:637-638): the fighter itself when the mode
                         * is 3 + its pl_no and it is the point, as scr_y_normal follows it (rrx_preview_cam_step). */
                        CalcVal pn = routine_run_work_get(m->fighter, calc_sym("pl_no"));
                        bool own = (args[2].u.i == 3 || args[2].u.i == 4) && !m->preview_assist &&
                                   pn.kind == CV_INT && !calc_set_has(m->fighter->poisoned, calc_sym("pl_no")) &&
                                   pn.u.i == args[2].u.i - 3;
                        if (args[2].u.i != 0 && args[2].u.i != 1 && args[2].u.i != 2 && args[2].u.i != 7 && !own)
                            m->preview_cam_y_ok = false;
                    }
                }
            } else {
                m->preview_cam_x_ok = false;
                m->preview_cam_y_ok = false;
            }
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_clr") && n == 0) {
            m->preview_cam_x_mode = 0;
            m->preview_cam_y_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_x_clr") && n == 0) {
            if (m->preview_cam_x_mode != 2) m->preview_cam_x_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_excep_y_clr") && n == 0) {
            if (m->preview_cam_y_mode != 2) m->preview_cam_y_mode = 0;
            *out = calc_none();
            return RS_OK;
        }
        if (!strcmp(name, "scr_demo_set")) {
            m->preview_cam_x_ok = false;
            m->preview_cam_y_ok = false;
            *out = calc_none();
            return RS_OK;
        }
    }
    *handled = false;
    return RS_OK;
}
