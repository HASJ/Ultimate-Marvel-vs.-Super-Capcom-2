/* routine_run_engine: _split_semicolons, _int and the core engine calls of routine_run.py (`_c_char_set`, `_c_char_set2`,
 * `_c_char_move`, `_c_end`, `_c_hyper_start`, `_c_hit_reset`, `_c_renda_ck`, `_c_sp_catch_ck`, `custom_sp_types`,
 * `_c_sp_ok_ck`, `_pl_akuma`, `_c_air_set`). */
#include <stdlib.h>
#include <string.h>

#include "c_data.h"
#include "csrc.h"
#include "input_log.h"
#include "routine_run.h"
#include "routine_run_priv.h"
#include "routine_run_victim.h"
#include "routine_run_machine.h"

StrList rr_split_semicolons(const char *text)
{
    StrList out = {0};
    StrBuf cur;
    int depth = 0;
    sb_init(&cur);
    for (const char *p = text; *p; p++) {
        char ch = *p;
        if (ch == '(' || ch == '[' || ch == '{') depth++;
        else if (ch == ')' || ch == ']' || ch == '}') depth--;
        if (ch == ';' && depth == 0) {
            strlist_push(&out, cur.s ? cur.s : "");
            sb_clear(&cur);
        } else {
            sb_putc(&cur, ch);
        }
    }
    strlist_push(&out, cur.s ? cur.s : "");
    sb_free(&cur);
    return out;
}

static RrStatus rr_int(CalcVal v, const char *what, int64_t *out)
{
    if (v.kind != CV_INT) return rr_unknown("an argument the run does not hold: %s", what);
    *out = v.u.i;
    return RS_OK;
}

/* A Uint8 parameter of pl_char_set (include/pl_char.h:6; int in include/pl_char_old.h:6) given a Float, as
 * src/shl20_00.c:377-379 and src/shl35_04.c:1026,1052 pass one: C converts the argument by truncation toward zero,
 * the same value under either prototype while it is 0 to 255; past that the conversion is not defined. */
static RrStatus rr_byte_arg(CalcVal v, const char *what, int64_t *out)
{
    if (routine_run_is_float(v)) {
        double d = v.kind == CV_F32 ? (double)v.u.f : v.u.d;
        if (!(d > -1.0 && d < 256.0)) return rr_unknown("a float argument outside a byte: %s", what);
        *out = (int64_t)d;
        return RS_OK;
    }
    return rr_int(v, what, out);
}

RrStatus rr_c_char_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    int64_t grp = 0, anim = 0;
    RrStatus st;
    (void)self;
    if (n < 3) return rr_internal("IndexError", "list index out of range");
    if ((st = rr_shot_anim_of_fighter(m, w, "pl_char_set")) != RS_OK) return st;
    if ((st = rr_byte_arg(args[1], "group", &grp)) != RS_OK) return st;
    if ((st = rr_byte_arg(args[2], "animation", &anim)) != RS_OK) return st;
    if ((st = rr_char_set(m, w, grp, anim, 0)) != RS_OK) return st;
    *out = calc_none();
    return RS_OK;
}

RrStatus rr_c_char_set2(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    int64_t grp = 0, anim = 0, row = 0;
    RrStatus st;
    (void)self;
    if (n < 4) return rr_internal("IndexError", "list index out of range");
    if ((st = rr_shot_anim_of_fighter(m, w, "pl_char_set2")) != RS_OK) return st;
    if ((st = rr_int(args[1], "group", &grp)) != RS_OK) return st;
    if ((st = rr_int(args[2], "animation", &anim)) != RS_OK) return st;
    if ((st = rr_int(args[3], "row", &row)) != RS_OK) return st;
    if ((st = rr_char_set(m, w, grp, anim & 255, row)) != RS_OK) return st;
    *out = calc_none();
    return RS_OK;
}

RrStatus rr_c_char_move(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    int64_t end = 0;
    RrStatus st;
    (void)self;
    (void)args;
    (void)n;
    if ((st = rr_shot_anim_of_fighter(m, w, "pl_char_move")) != RS_OK) return st;
    /* A shot may step the fighter's animation, as the game does (src/pls2d_00.c:389, run after the fighter's own code:
     * src/all_move.c:18-25); steppers lists the fighter's own routines only (gen_build_stop_gain_rule reads them). */
    if (w == m->fighter && !m->join_unknown && !(m->fx && m->fx_ops && m->fx_ops->in_effect(m))) {
        RrStepper s = {m->tick, m->cur_func};
        VEC_PUSH(&m->steppers, s);
    }
    if ((st = rr_char_move(m, w, &end)) != RS_OK) return st;
    *out = calc_int(end);
    return RS_OK;
}

/* pl_stand_ret and pl_stop_stand_ret (src/pl_act.c:47-85,142-149) end the move. Called by the fighter's own code (not by
 * a shot, whose call loses the shot: rrx_walk), they leave the fighter in the action routine_run_tail.c works out. */
RrStatus rr_c_end(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)args;
    (void)n;
    (void)out;
    if (w == m->fighter && !(m->fx && m->fx_ops && m->fx_ops->in_effect(m))) m->end_ground = true;
    return RS_MOVE_END;
}

/* pl_jump_ret, pl_jump_ret2 and pl_sjump_ret end the move like pl_stand_ret, and every way through them leaves
 * routine_1 PL_NORM: jump_ret_set writes it (src/pl_act.c:126-130; pl_jump_ret goes to pl_jump_ret2, :90-93, whose
 * jump and pl_sjump_ret end in it, :103-107,114-119), and the flight's pl_act_set (:102) and the guard that
 * jump_ret_set may start (:136, pl_guard_req_ck's pl_act_set at :814,830,850) write it too (:1300).
 * Their act_st is known too, but for a flight: pl_sjump_ret's act_st_set( N_SJUMP_AIR ) (:116), and pl_jump_ret2's
 * act_st_set( N_JUMP_AIR ) or, with sjump_flag, pl_sjump_ret's (:102-107). jump_ret_set's guard (:136), the one
 * pl_act_set that could follow, needs old_act_st N_AIR_DASH, which act_st_set makes the act_st before the call
 * (:1219). They start no other action and run none of the character's code, so the end tick's other values are
 * the move's. rrx_shot_tail reads routine_1 and act_st on the end tick (routine_run_effects_walk.c). call is the end
 * call (RR_END_JUMP_RET, RR_END_JUMP_RET2, RR_END_SJUMP_RET): end_air_call keeps it when the fighter's own code made
 * it (not a shot's, as rr_c_end), for routine_run_tail.c. */
static RrStatus rr_end_air(RrMachine *m, RrWork *w, int call)
{
    CalcVal fly = routine_run_work_get(w, calc_sym("fly_flag")), sj = routine_run_work_get(w, calc_sym("sjump_flag"));
    CalcVal act = routine_run_work_get(w, calc_sym("act_st"));
    bool sjump = call == RR_END_SJUMP_RET;
    if (w != m->fighter) return RS_MOVE_END;
    m->end_air = true;
    if (!(m->fx && m->fx_ops && m->fx_ops->in_effect(m))) m->end_air_call = (int8_t)call;
    if (act.kind != CV_INT || act.u.i == 26 /* N_AIR_DASH, include/pl_def.h:94 */) return RS_MOVE_END;
    if (sjump) m->end_act = 14; /* N_SJUMP_AIR, include/pl_def.h:82 */
    else if (fly.kind != CV_INT || fly.u.i || sj.kind != CV_INT) return RS_MOVE_END;
    else m->end_act = sj.u.i ? 14 : 3; /* N_JUMP_AIR, include/pl_def.h:71 */
    m->end_act_held = true;
    return RS_MOVE_END;
}

/* pl_jump_ret: pl_dir_set, then pl_jump_ret2 (src/pl_act.c:89-93). */
RrStatus rr_c_end_jump(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)args;
    (void)n;
    (void)out;
    return rr_end_air(m, w, RR_END_JUMP_RET);
}

RrStatus rr_c_end_air(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)args;
    (void)n;
    (void)out;
    return rr_end_air(m, w, RR_END_JUMP_RET2);
}

RrStatus rr_c_end_sjump(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)args;
    (void)n;
    (void)out;
    return rr_end_air(m, w, RR_END_SJUMP_RET);
}

RrStatus rr_c_hyper_start(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    CalcVal tt, smf;
    (void)self;
    (void)args;
    (void)n;
    if (w != m->fighter) return rr_unknown("a flash of a work that is not the fighter");
    tt = routine_run_work_get(w, calc_sym("team_type"));
    if (!routine_run_val_eq(tt, calc_int(0))) return rr_unknown("a flash with a team_type the run does not hold");
    smf = routine_run_work_get(w, calc_sym("stop_move_flag"));
    if (smf.kind == CV_NONE) return rr_unknown("a flash with a stop_move_flag the run does not hold");
    if (m->flash_tick.kind != CV_NONE) return rr_unknown("a second flash");
    m->flash_tick = calc_int(m->tick);
    VEC_PUSH(&m->uncounted, m->tick);
    /* every flash ends in hyper_stop_set, which stops a screen quake (src/pl_sub.c:1402-1420,1448,1504,1568-1575) */
    m->preview_quake_level = 0;
    m->preview_quake_flag = 1;
    if (smf.kind != CV_INT || smf.u.i != 0) {
        if (m->freeze.kind == CV_NONE) return rr_unknown("a flash with stop_move_flag set and no freeze length");
        m->stop_lo = m->tick + 1;
        m->stop_hi = m->tick + (int32_t)m->freeze.u.i;
    }
    *out = calc_none();
    return RS_OK;
}

RrStatus rr_c_hit_reset(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    (void)self;
    (void)m;
    (void)w;
    (void)args;
    (void)n;
    *out = calc_none();
    return RS_OK;
}

RrStatus rr_c_renda_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    CalcVal tn, cf;
    RrTraceRec tr;
    (void)self;
    (void)args;
    (void)n;
    if (w != m->fighter) return rr_unknown("a press check of a work that is not the fighter");
    tn = routine_run_work_get(w, calc_sym("team_no"));
    if (tn.kind == CV_INT && tn.u.i != 0) {
        *out = calc_int(0);
        return RS_OK;
    }
    cf = routine_run_work_get(w, calc_sym("cpu_flag"));
    if (calc_set_has(w->poisoned, calc_sym("cpu_flag")) || !routine_run_val_eq(cf, calc_int(0))) {
        return rr_unknown("a press check with a cpu_flag the run does not hold at 0");
    }
    if (m->presses && !(m->preview_release_after_command && m->tick > 1))
        return rr_unknown("a press check while the job's input presses buttons during the move");
    /* s_pl2f.c: com_raimei is 236+KK, and raimei_ck dispatches
     * raimei_init on command acceptance. Its immediate raimei_move
     * therefore sees the activation edge (pl_com.c:1434-1439).
     * Select that explicit fresh human command, with no later mash. */
    bool raimei_edge = m->preview_fresh_main && m->data->char_id == 0x2f &&
        !m->preview_assist && !m->presses && m->tick == 1 &&
        m->entry && !strcmp(m->entry,"sp_raimei") && m->cur_func &&
        !strcmp(m->cur_func,"raimei_move") && routine_run_val_eq(tn,calc_int(0));
    if (m->tick <= 1 && !raimei_edge) return rr_unknown("a press check on tick 1, while the command input is pressed");
    tr.tick = m->tick;
    tr.func = m->cur_func;
    tr.line = m->cur_line;
    tr.field = calc_sym("pl_now_lvbt");
    VEC_PUSH(&m->trace, tr);
    *out = calc_int(raimei_edge ? 1 : 0);
    return RS_OK;
}

RrStatus rr_c_sp_catch_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    CalcVal hf;
    RrStatus st;
    (void)self;
    (void)args;
    (void)n;
    if ((st = routine_run_read(m, routine_run_val_work(w), calc_sym("hit_flag"), &hf)) != RS_OK) return st;
    if (hf.kind == CV_INT && (!(hf.u.i & 0x80) || (hf.u.i & 0x01))) {
        *out = calc_int(0);
        return RS_OK;
    }
    return rr_unknown("pl_sp_catch_ck with hit_flag set or unknown");
}

static IntVec cancel_cache;
static bool cancel_cache_init;
static StrMap cancel_reads; /* "" -> InputLog *: what reading the cancel rules read */
static IntVec cancel_override;
static bool cancel_override_active;

static bool intvec_has(const IntVec *v, int64_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x) return true;
    return false;
}

const IntVec *routine_run_custom_sp_types(void)
{
    if (cancel_override_active) return &cancel_override;
    if (cancel_cache_init) {
        input_log_capture_replay(&cancel_reads, "");
    } else {
        InputLog *log = input_log_capture_begin();
        CancelVec rules = {0};
        c_data_parse_cancel_rules(calc_root(), &rules);
        for (size_t i = 0; i < rules.n; i++) {
            if ((rules.v[i].flags & 0x02) && !intvec_has(&cancel_cache, rules.v[i].pl_type)) {
                VEC_PUSH(&cancel_cache, rules.v[i].pl_type);
            }
            free(rules.v[i].comment);
        }
        VEC_FREE(&rules);
        cancel_cache_init = true;
        input_log_capture_end(&cancel_reads, "", log);
    }
    return &cancel_cache;
}

bool routine_run_is_custom_sp_type(int64_t pl_type) { return intvec_has(routine_run_custom_sp_types(), pl_type); }

void routine_run_set_custom_sp_types_override(const int64_t *types, size_t n, bool active)
{
    VEC_FREE(&cancel_override);
    cancel_override_active = active;
    if (active) {
        for (size_t i = 0; i < n; i++) VEC_PUSH(&cancel_override, types[i]);
    }
}

static int64_t rr_pl_akuma(void)
{
    static bool loaded;
    static int64_t akuma_id;
    input_log_note_join(calc_root(), "include/fighter.h"); /* read once, but every call depends on it */
    if (!loaded) {
        char *path = util_path_join(calc_root(), "include/fighter.h");
        char *raw = util_read_text(path);
        char *stripped;
        StrMap defs;
        SmapVal v;
        free(path);
        if (!raw) util_die("routine_run: cannot read include/fighter.h");
        stripped = csrc_strip_comments(raw);
        free(raw);
        defs = routine_run_file_defines(stripped);
        free(stripped);
        if (!smap_get(&defs, "PL_AKUMA", &v) || !util_py_int(v.p, 0, &akuma_id)) {
            util_die("routine_run: PL_AKUMA not found in include/fighter.h");
        }
        routine_run_defines_free(&defs);
        loaded = true;
    }
    return akuma_id;
}

RrStatus rr_c_sp_ok_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    CalcVal act;
    RrStatus st;
    (void)self;
    (void)args;
    (void)n;
    if ((st = routine_run_read(m, routine_run_val_work(w), calc_sym("act_st"), &act)) != RS_OK) return st;
    if (routine_run_val_eq(act, calc_int(29))) {
        *out = calc_int(0);
        return RS_OK;
    }
    if (routine_run_val_eq(act, calc_int(21))) {
        CalcVal hf, pl_type;
        if ((st = routine_run_read(m, routine_run_val_work(w), calc_sym("hit_flag"), &hf)) != RS_OK) return st;
        pl_type = routine_run_work_get(w, calc_sym("pl_type"));
        if (pl_type.kind != CV_INT || routine_run_is_custom_sp_type(pl_type.u.i)) {
            CalcVal timer;
            if (calc_set_has(w->poisoned, calc_sym("cancel_timer"))) {
                timer = calc_none();
            } else if (!calc_map_get(w->fields, calc_sym("cancel_timer"), &timer)) {
                timer = calc_int(-1);
            }
            if (hf.kind != CV_INT || hf.u.i != 0 || timer.kind != CV_INT || timer.u.i > 0) {
                return rr_unknown("sp_ok_ck in N_SPECIAL where the custom special-cancel branch may be taken");
            }
        }
        if (hf.kind == CV_INT && !(hf.u.i & 0x80)) {
            *out = calc_int(0);
            return RS_OK;
        }
        if (pl_type.kind == CV_INT && pl_type.u.i != rr_pl_akuma()) {
            *out = calc_int(0);
            return RS_OK;
        }
    }
    return rr_unknown("sp_ok_ck outside N_SUPER / non-hit N_SPECIAL");
}

/* pl_air_set (src/pl_act.c:1199-1209): in the air already it returns (:1201); from another stance it sets STANCE_AIR
 * and clears sjump_flag, hop_stop_cnt, jump_com_cnt, jump_dash_cnt and air_jump_cnt, and gives jump_atk_cnt JATK_ONE
 * (0x11, include/pl_work.h:617). A stance the run holds as the ground (stand or crouch, routine_run_val_ground) is not
 * STANCE_AIR either way. With the stance unknown only pl_stance is written: the other fields may be the call's or the
 * ones before it. */
RrStatus rr_c_air_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out)
{
    CalcSym st = calc_sym("pl_stance");
    CalcVal v = calc_set_has(w->poisoned, st) ? calc_none() : routine_run_work_get(w, st);
    (void)self;
    (void)m;
    (void)args;
    (void)n;
    *out = calc_none();
    if (v.kind == CV_INT && v.u.i == ROUTINE_RUN_STANCE_AIR) return RS_OK;
    if (v.kind == CV_GROUND || v.kind == CV_INT) {
        static const char *const zero[] = {"sjump_flag", "hop_stop_cnt", "jump_com_cnt", "jump_dash_cnt", "air_jump_cnt"};
        for (size_t i = 0; i < sizeof zero / sizeof zero[0]; i++) rrv_put_int(w, zero[i], 0);
        rrv_put_int(w, "jump_atk_cnt", 0x11);
        rrv_put_int(w, "pl_stance", ROUTINE_RUN_STANCE_AIR);
        return RS_OK;
    }
    calc_map_set(w->fields, st, calc_int(ROUTINE_RUN_STANCE_AIR));
    return RS_OK;
}
