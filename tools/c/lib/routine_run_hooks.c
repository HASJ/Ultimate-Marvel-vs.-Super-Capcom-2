/* routine_run_hooks: CORE_INERT, HOOKS and install_core of routine_run.py (Part 6 of design-calc-values.md).
 * RR2 installs the core entries only; FL and FX add their install calls in routine_run_hooks_init later. */
#include <stdlib.h>
#include <string.h>

#include "routine_run.h"
#include "routine_run_effects.h"
#include "routine_run_float.h"
#include "routine_run_priv.h"

const RrInertEntry routine_run_core_inert[] = {
    {"pl_gauge_add", "writes the power gauge only; src/pl_dmg.c:721-729 (pl_gauge_add, gauge_add)"},
    {"pl_dir_set", "writes pl_dir and disp_dir only; src/pl_act.c:570-579 (no timer, routine or animation field)"},
    {"pl_color_set", "writes the palette tables only; src/pl_char.c:215-"},
    {"pl_sp_ef_set", "makes a ground effect through sp_ef_set; src/pl_sub.c:1634-1642"},
    {"pl_voice_req", "asks the sound driver for a voice; src/sound.c:633-636"},
    {"pl_se_req", "asks the sound driver for a sound effect; src/sound.c:724-"},
    {"Vib_req", "the pad's vibration; src/vib.c:96-"},
    {"pl_color_trans", "copies palette words into col_work only; src/pl_char.c:321-336"},
    {"ef_color_set", "copies palette words into col_work only; src/pl_char.c:342-357"},
    {"pl03_drain_col", "writes palette words into col_work only; src/shl03_00.c"},
    {"shl03_00_drain_draw", "writes the shot's palette line and where its picture is drawn from only; src/shl03_00.c"},
    {"scr_excep_set", "sets the camera's modes and the side that set them (scr_work) only; src/scr.c:1346-1371"},
    {"pl_brake_set", "writes spd.x, spd.y, acc.x and acc.y only, which this stage does not hold; src/pl_act.c:987-1017"},
    {"pl_brake_stop", "writes spd.x and acc.x only, which this stage does not hold; src/pl_act.c:1020-1024"},
    {"HIT_RESET",
     "a new attack can hit again: atck_attr, hit_flag and unk_1c4 become 0 and the attack count goes up; "
     "include/pl_def.h:22-26 (the run does not hold hit_flag, so it reads as not known after it)"},
};
const size_t routine_run_n_core_inert = sizeof routine_run_core_inert / sizeof routine_run_core_inert[0];

static void free_call_chain(RrCall *c)
{
    while (c) {
        RrCall *next = (RrCall *)c->inner;
        free(c);
        c = next;
    }
}

void routine_run_hooks_set_call(RrHooks *h, const char *name, RrCallFn fn, const RrCall *inner)
{
    SmapVal old;
    RrCall *c = util_xmalloc(sizeof *c);
    c->fn = fn;
    c->inner = inner;
    /* When replacing an existing key without wrapping it, free the replaced chain. */
    if (smap_get(&h->calls, name, &old) && old.p != inner) free_call_chain(old.p);
    smap_set(&h->calls, name, smap_val_p(c));
}

void routine_run_install_core(RrHooks *h)
{
    static const char *const enders[] = {"pl_stand_ret", "pl_stop_stand_ret"};
    static const char *const rendas[] = {"sw_renda_ck", "lever_gacha_ck", "lever_sw_renda_ck"};
    routine_run_hooks_set_call(h, "pl_char_set", rr_c_char_set, NULL);
    routine_run_hooks_set_call(h, "pl_char_set2", rr_c_char_set2, NULL);
    routine_run_hooks_set_call(h, "pl_char_move", rr_c_char_move, NULL);
    routine_run_hooks_set_call(h, "pl_char_move2", rr_c_char_move, NULL);
    for (size_t i = 0; i < sizeof enders / sizeof enders[0]; i++) routine_run_hooks_set_call(h, enders[i], rr_c_end, NULL);
    routine_run_hooks_set_call(h, "pl_jump_ret", rr_c_end_jump, NULL);
    routine_run_hooks_set_call(h, "pl_jump_ret2", rr_c_end_air, NULL);
    routine_run_hooks_set_call(h, "pl_sjump_ret", rr_c_end_sjump, NULL);
    routine_run_hooks_set_call(h, "pl_hyper_start", rr_c_hyper_start, NULL);
    routine_run_hooks_set_call(h, "pl_air_set", rr_c_air_set, NULL);
    routine_run_hooks_set_call(h, "pl_sp_catch_ck", rr_c_sp_catch_ck, NULL);
    routine_run_hooks_set_call(h, "sp_ok_ck", rr_c_sp_ok_ck, NULL);
    for (size_t i = 0; i < sizeof rendas / sizeof rendas[0]; i++) routine_run_hooks_set_call(h, rendas[i], rr_c_renda_ck, NULL);
}

void routine_run_hooks_init(RrHooks *h, RrStage stage)
{
    memset(h, 0, sizeof *h);
    smap_init(&h->calls);
    smap_init(&h->inert);
    h->float_fields = calc_set_new();
    for (size_t i = 0; i < routine_run_n_core_inert; i++) {
        smap_set(&h->inert, routine_run_core_inert[i].name, smap_val_p((void *)routine_run_core_inert[i].reason));
    }
    routine_run_install_core(h);
    if (stage >= RR_STAGE_FLOAT) {
        routine_run_float_install(h);
    }
    if (stage >= RR_STAGE_FULL) {
        routine_run_effects_install(h);
    }
}

void routine_run_hooks_free(RrHooks *h)
{
    size_t it = 0;
    const char *k;
    SmapVal v;
    if (!h) return;
    while (smap_next(&h->calls, &it, &k, &v)) free_call_chain(v.p);
    smap_free(&h->calls);
    smap_free(&h->inert);
    calc_set_free(h->float_fields);
    h->float_fields = NULL;
    VEC_FREE(&h->expr);
    VEC_FREE(&h->after_fighter);
    VEC_FREE(&h->on_spawn);
    VEC_FREE(&h->result);
    VEC_FREE(&h->on_start);
}

static RrHooks default_hooks;
static bool default_hooks_init;
static RrHooks *active_hooks;

void routine_run_set_hooks(RrHooks *h) { active_hooks = h; }

RrHooks *routine_run_hooks(void)
{
    if (active_hooks) return active_hooks;
    if (!default_hooks_init) {
        routine_run_hooks_init(&default_hooks, RR_STAGE_FULL);
        default_hooks_init = true;
    }
    return &default_hooks;
}
