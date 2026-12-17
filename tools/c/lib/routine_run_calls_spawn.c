/* routine_run_calls_spawn: the spawn block: the shlXX_YY_set and plsXX_YY_set constructors and the five named spawns of a preview.
 * Branch 72 of the table above routine_run_call_named (routine_run_machine.c), moved as they were and in their
 * order; the entry rr_calls_spawn has its place in rr_call_runs. */
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "routine_run_priv.h"
#include "routine_run_machine.h"
#include "routine_run_float.h"
#include "routine_run_effects.h"

RrStatus rr_calls_spawn(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled)
{
    PyReMatch *sm;
    *handled = true;
    sm = pyre_match(rr_spawn_re(), name, 0, PYRE_END);
    /* Captain Commando's constructor is named Shl38_set, not after
     * its file stem. Keep strict source generation unchanged. */
    bool commando_spawn = m->preview && !strcmp(name, "Shl38_set");
    /* shl35_03_start is the actual four-work Inferno constructor.
     * Run it through the normal effect dispatcher, not a dummy call. */
    bool inferno_spawn = m->preview && m->data->char_id == 0x35 &&
        !strcmp(name, "shl35_03_start") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    /* shl2f_02_start (shl2f_02.c:66-91) is Raimeiken's constructor: 24 effect works from eight Rnd()-chosen
     * rows. The master's own timeline never reads them; run it through the effect dispatcher. */
    bool raimei_spawn = m->preview && m->data->char_id == 0x2f && m->entry &&
        !strcmp(m->entry,"sp_raimei") && !strcmp(name, "shl2f_02_start") && n == 1 &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    /* Execute reviewed damage-work constructors and their actual list
     * lifecycle. Only these two source files are supported here. */
    bool damage_spawn = m->preview_corner_whiff && n == 1 && routine_run_is_work(args[0]) &&
        args[0].u.work == m->fighter && m->entry && m->cur_func &&
        ((m->data->char_id == 0x07 && m->preview_assist && !strcmp(m->entry,"pl07_sp_atck") &&
          !strcmp(name,"dm00_01_set")) ||
         (m->preview_drill_cmd && !m->preview_assist && !strcmp(m->entry,"pl39_sp_atck") &&
          !strcmp(m->cur_func,"drill_init") && !strcmp(name,"dm00_01_set")) ||
         (m->data->char_id == 0x2d && !strcmp(m->entry,"pl2d_sp_atck") &&
          !strcmp(m->cur_func,"smash_init") && !strcmp(name,"dm00_09_set")) ||
         (m->data->char_id == 0x0c && !strcmp(m->entry,"sp_maximum") &&
          !strcmp(m->cur_func,"maximum_dash_start") && !strcmp(name,"dm00_05_set")));
    /* shl30_01.c:1361: the drain's shake work dm00_06 (routine_run_coil.c) */
    bool coil_spawn = m->preview_coil && m->data->char_id == 0x30 && n == 3 && m->cur_func &&
        !strcmp(m->cur_func, "shl30_01_head_drain_set") && !strcmp(name, "dm00_06_set") &&
        routine_run_is_work(args[0]) && args[0].u.work == m->fighter;
    if (sm || commando_spawn || inferno_spawn || raimei_spawn || damage_spawn || coil_spawn) {
        PyReMatch *stem_m;
        RrSpawn sp = {m->tick, name};
        RrWork *stub;
        pyre_match_free(sm);
        VEC_PUSH(&m->spawns, sp);
        stem_m = pyre_match(pyre_cached("^((?:shl|pls)[0-9a-f]{2}_[0-9a-f]{2})", PYRE_I), name, 0, PYRE_END);
        if (stem_m || commando_spawn) {
            char *stem = commando_spawn ? util_xstrdup("shl38_00") : pyre_m_group(stem_m, 1);
            int64_t stype = 0;
            bool has_type;
            const StrMap *writes;
            size_t wi = 0;
            const char *wk;
            SmapVal wv;
            pyre_match_free(stem_m);
            for (char *p = stem; *p; p++) *p = (char)tolower((unsigned char)*p);
            has_type = routine_run_shot_type_of(stem, args, n, &stype);
            writes = routine_run_shot_writes(stem, has_type, stype);
            while (smap_next(writes, &wi, &wk, &wv)) {
                const StrList *src_l = wv.p;
                SmapVal pv;
                StrList *dst_l;
                if (smap_get(m->pending, wk, &pv)) {
                    dst_l = pv.p;
                } else {
                    dst_l = util_xcalloc(1, sizeof *dst_l);
                    smap_set(m->pending, wk, smap_val_p(dst_l));
                }
                for (size_t j = 0; j < src_l->n; j++) strlist_push(dst_l, src_l->v[j]);
            }
            free(stem);
        }
        stub = routine_run_work_new(m->arena, name, NULL);
        VEC_PUSH(&m->spawned, stub);
        for (size_t i = 0; i < m->hooks->on_spawn.n; i++) {
            RrStatus st = m->hooks->on_spawn.v[i](m, name, args, n);
            if (st != RS_OK) return st;
        }
        *out = routine_run_val_work(m->spawned.v[m->spawned.n - 1]);
        return RS_OK;
    }
    *handled = false;
    return RS_OK;
}
