/* routine_run_priv: the private names of routine_run that another file of the module reads (Part 8, rule 3). The dump
 * (lib/dump_rr.c) reads some of them too, as lib/dump_ct.c reads code_timing_priv.h. */
#ifndef MVC2TOOLS_ROUTINE_RUN_PRIV_H
#define MVC2TOOLS_ROUTINE_RUN_PRIV_H

#include "csrc.h"
#include "pyre.h"
#include "routine_run.h"

/* ---- routine_run_fields.c ---- */

/* _header_types(name): member name -> ROUTINE_RUN_WIDTH of include/<name>, cached for the process ({} for a missing
 * file). */
const StrMap *rr_header_types(const char *name);
/* routine_run_round.c: called with the round-start fight camera, before the first tick: the fighter's fields and tlocal
 * members of the round-start table that the run does not hold yet are given their round-start values. */
void rr_round_start_setup(RrMachine *m);
/* routine_run_round.c: whether an entry of the round-start table for name (a tlocal member when local, else a field)
 * is used for the run's character, with its round-start value in *value. Such a value changes after the move's end only
 * on the player's next input (each entry's comment). */
bool rr_round_kept(const RrMachine *m, bool local, const char *name, int64_t *value);
PyRe *rr_member_re(void);
PyRe *rr_ident_call_re(void); /* _IDENT_CALL_RE */
/* _reach(funcs, name, memo): memo is name -> CalcSet * (owned by the memo; free them with rr_reach_memo_free). */
const CalcSet *rr_reach(const StrMap *funcs, const char *name, StrMap *memo);
void rr_reach_memo_free(StrMap *memo);
/* _line_guards(fn, ln, text) and _on_hit(guards). */
CGuards rr_line_guards(const CFunc *fn, int64_t ln, const char *text);
bool rr_on_hit(const CGuards *guards);
/* _pure(node). */
bool rr_pure(const RrExpr *n);

/* ---- routine_run_expr.c ---- */

PyRe *rr_local_w_re(void);
PyRe *rr_lw_macro_re(void);
PyRe *rr_spawn_re(void);
PyRe *rr_decl_re(void);
/* _pure_expr(n). Unlike _pure it does not look into the items of a comma or the arguments of a call (a list is not a
 * tuple in the Python). */
bool rr_pure_expr(const RrExpr *n);
/* The text a branch reason names for an operand of && or ||: its own source text, or "left of &&" and the like
 * when the tree was built by the run. */
const char *rr_logic_what(const RrExpr *n, bool left);
/* &name of a local: an automatic VEC2 becomes a cell written in place through its pointers (routine_run_machine.c). */
CalcVal rr_vec_cell_addr(RrMachine *m, CalcMap *vars, CalcSym name, CalcVal v);

/* ---- routine_run_machine.c ---- */

RrMachine *rr_machine_new(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const FdPlDatCharData *data,
                          const RrRunOpts *opts, RrHooks *hooks);
void rr_machine_free(RrMachine *m);
RrStatus rr_load_row(RrMachine *m, RrWork *w, int32_t idx);
RrStatus rr_char_set(RrMachine *m, RrWork *w, int64_t grp, int64_t no, int64_t frame);
RrStatus rr_ground_throw_start(RrMachine *m, const RrRunOpts *opts);
RrStatus rr_ground_throw_check(RrMachine *m, CalcVal *out);
RrStatus rr_ground_throw_tick(RrMachine *m);
RrStatus rr_ground_throw_damage(RrMachine *m);
RrStatus rr_ground_throw_init(RrMachine *m);
RrStatus rr_ground_throw_inverse(RrMachine *m);
RrStatus rr_char_move(RrMachine *m, RrWork *w, int64_t *out);
RrStatus rr_ev_int(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, int64_t *out);
RrStatus rr_run_main(RrMachine *m);
void rr_snapshot(RrMachine *m, const CalcMap *vars, RrSnap *out);
void rr_restore(RrMachine *m, const RrSnap *s, CalcMap *vars);
void rr_snap_free(RrSnap *s);
/* The colour cycle (COLOR_STEP) of a preview, and the Web's key pointer list: used by the calls of routine_run_calls_shot.c. */
bool rr_preview_color_cycle(const RrMachine *m);
RrStatus rr_color_move(RrMachine *m, CalcVal *out);
RrStatus rr_web_key_next(RrMachine *m, RrWork *ew, CalcVal *out);
/* base[idx] of a table, a pointer or a view (routine_run_machine.c); the throw calls read the command tables through it. */
RrStatus rr_index(RrMachine *m, CalcVal base, CalcVal idx, CalcVal *out);

/* ---- the runs of routine_run_call_named (routine_run_machine.c, routine_run_calls_*.c) ---- */

/* One run of branches of routine_run_call_named, with the signature of rr_grav_call and rr_bee_call: *handled is set
 * when the run answered the call (its status is the answer, and an error stops the chain), and left false, with RS_OK,
 * when the call is not one of its own, so the next run is tried. routine_run_call_named tries the table rr_call_runs of
 * routine_run_machine.c in order and ends in rr_unknown; the order is behaviour (the table above the first run). */
typedef RrStatus (*RrCallRun)(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* The runs of rr_call_runs that live in files of their own, in the order of the table: */
/* routine_run_calls_camera.c: branches 3 to 5 */
RrStatus rr_calls_camera(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_heal.c: branches 7 to 8 */
RrStatus rr_calls_heal(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_effect_anim.c: branches 9 to 13 */
RrStatus rr_calls_effect_anim(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_combo.c: branches 14 to 16 */
RrStatus rr_calls_combo(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_shot.c: branches 17 to 26 */
RrStatus rr_calls_shot(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_shield.c: branches 27 to 30 */
RrStatus rr_calls_shield(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_cosmetic.c: branches 31 to 35 */
RrStatus rr_calls_cosmetic(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_quiet.c: branches 38 to 54 */
RrStatus rr_calls_quiet(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_throw.c: branches 55 to 69 */
RrStatus rr_calls_throw(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);
/* routine_run_calls_spawn.c: branches 72 to 72 */
RrStatus rr_calls_spawn(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out, bool *handled);

/* ---- routine_run_engine.c ---- */

StrList rr_split_semicolons(const char *text);
RrStatus rr_c_char_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_char_set2(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_char_move(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_end(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_end_jump(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_end_air(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_end_sjump(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_hyper_start(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_hit_reset(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_renda_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_sp_catch_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_sp_ok_ck(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
RrStatus rr_c_air_set(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);

/* ---- routine_run_effects.c: the still opponent's hit_stop as a shot reads it (rrx_still_rival_hit_stop's comment) ---- */
RrStatus rrx_still_rival_hit_stop(const RrMachine *m, CalcVal *out);

/* ---- routine_run_run.c / routine_run_value.c: the still opponent's body and team as a shot reads them ---- */

/* pl_size_tbl[char_id][0] and [1] (src/chrdef.c:48-108): the size_top and size_bottom of the character's work. */
bool rr_char_body_size(const RrMachine *m, int char_id, int64_t *top, int64_t *bottom);
/* ptr is the opaque "pl_work" pointer (rr_lookup): the work at its index, as rrv_pl_work_elem's comment says. */
RrStatus rrv_pl_work_elem(RrMachine *m, CalcVal ptr, CalcVal *out);
/* Whether v is that pointer. */
bool rrv_is_pl_work(CalcVal v);

/* ---- routine_run_effects.c: the tables a routine declares in its own body ---- */

/* Adds NAME"[]" (the A * B values in a row) to tables, csrc_parse_int_tables of a routine's text, for each table the
 * text declares [A][B] with all A rows of B values: the values a pointer made from one of its rows walks on into. */
void rrx_flat_local_tables(StrMap *tables, const char *text);

/* ---- routine_run_effects.c: a file's struct laid over another work's own area ---- */

/* v is an "own_view" (rrx_ops_lw_local makes it for `( ( T * )&( w )->obj_mtx )` of a live effect w). */
bool rr_own_view(CalcVal v);
/* view->name read through the own member at the same byte offset: an integer, a Float or a VEC3 (a vector scratch).
 * RS_UNKNOWN naming the member when the own area has none of that size and kind there. */
RrStatus rr_own_view_member(RrMachine *m, CalcVal view, const char *name, CalcVal *out);
/* view->name[idx] (idx -1: view->name) read, and stored through the own members at its bytes. */
RrStatus rr_own_view_elem(RrMachine *m, CalcVal view, const char *name, int64_t idx, CalcVal *out);
RrStatus rr_own_view_set(RrMachine *m, CalcVal view, const char *name, int64_t idx, CalcVal v);
/* view + k: the struct k on in the own area (rec ++, rec[k]); *dst = *src copies every member. */
RrStatus rr_own_view_move(RrMachine *m, CalcVal view, int64_t k, CalcVal *out);
RrStatus rr_own_view_copy(RrMachine *m, CalcVal dst, CalcVal src);
/* v is a pointer to a member of a live effect's own area (RX_ADDR of &lw->member makes it). */
bool rr_lw_ptr(CalcVal v);
/* p[k] of such a pointer, read and stored: the own member k elements past p's member in the file's struct layout. */
RrStatus rr_lw_ptr_load(RrMachine *m, CalcVal p, CalcVal idx, CalcVal *out);
RrStatus rr_lw_ptr_store(RrMachine *m, CalcVal p, CalcVal idx, CalcVal v);
/* NAME is a macro `( *( T ** )&( w )->field )` of the effect file run now, T an integer type: its field and T's bits
 * (negative when unsigned). */
bool rr_slot_macro(const RrMachine *m, CalcSym name, CalcSym *field, int *type);
/* routine_run_machine.c: e is a variable holding an own_view, or an upper-case macro call that makes one; *view is it. */
bool rr_own_view_base(RrMachine *m, const RrExpr *e, CalcMap *vars, const CFunc *fn, CalcVal *view);

/* ---- routine_run_run.c ---- */

PyRe *rr_assign_re(void);
PyRe *rr_step_re(void);
bool rr_is_keyword(const char *name);
RrStatus rr_record_freeze_tick(RrMachine *m);

/* ---- routine_run_tail.c ---- */

/* One fighter field of the shot tail's list after_end: its value on the tail's frames known_from .. known_until - 1
 * (val, val_switch from frame switch_k, val_switch2 from frame switch2_k, val_switch3 from frame switch3_k and val_switch4
 * from frame switch4_k when they are above 0; count_down: minus the frame, floored at 0), unknown before known_from and
 * from known_until on; keep: left as the move left it. why names the cause of the unknown on frame 0 and before
 * known_from, later_why from known_until on. */
typedef struct RrTailField {
    CalcSym s;
    bool had, was_poisoned, keep, set_last, count_down;
    CalcVal old, last;
    int32_t known_from, known_until, switch_k, switch2_k, switch3_k, switch4_k;
    int64_t val, val_switch, val_switch2, val_switch3, val_switch4;
    const char *why, *later_why;
} RrTailField;
/* The fighter's fall after an air end call: pos.y, spd.y and acc.y (y, v and a on frame 0, pl_jump_move's steps after it,
 * pl_land_ck's and pl_land_set's from frame land_k on; cy, cv, ca on frame cur_k), pos.x and spd.x. f holds each one's plan:
 * set on frames set_from .. set_until - 1, unknown from lose_from on (why), and what the fighter had before the tail. */
/* pos.x and spd.x (f[3], f[4]) in the tail of an air end call (routine_run_tail.c, x_setup and x_step): on (pos.x) and
 * sx_on (spd.x) say each is given frame by frame, else it is unknown from frame 1 for why or sx_why (has_x, has_sx:
 * the run held it at the end call; one it did not hold is left as it is); x and sx at the end call, cx and csx after
 * frame cur_k; drift says pl_jump_move moves them until the landing (else spd.x stays 0); lo and hi are pl_jump_move's
 * bounds; dir is pl_dir (-1 unknown), scx and scy the fighter's scale; stances the push box stances (a bit per
 * pl_stance) the fighter may have when the fall is not modelled (0: the fall's); turn_from the first frame of
 * act_land's pl_turn_ck and stand_k the first of act_stand's (0: none); lost: pos.x became unknown on an earlier frame;
 * loose_ok: after the landing pos.x and spd.x go on past the other fields' end, from loose_from with any facing and
 * stance. */
typedef struct RrTailX {
    bool on, sx_on, drift, has_x, has_sx, lost, loose_ok;
    int32_t cur_k, turn_from, stand_k, loose_from;
    unsigned stances;
    float x, sx, cx, csx, lo, hi, scx, scy;
    int64_t dir;
    const char *why, *sx_why;
} RrTailX;
/* storm: Storm's EX0 runs before pl_jump_move each frame of the fall (src/pl_main.c:532): storm_h is ground_ck's
 * height and storm_top the stage's top (src/o_sub1.c:171-178). */
typedef struct RrTailFall {
    bool on, storm;
    int32_t land_k, cur_k;
    float y, v, a, gy, cy, cv, ca, storm_h, storm_top;
    struct {
        CalcSym s;
        bool had, was_poisoned, set_last;
        CalcVal old, last;
        int32_t set_from, set_until, lose_from;
        const char *why;
    } f[5];
    RrTailX xs;
} RrTailFall;
/* The fighter's animation frame in a flight's N_FLY (routine_run_tail.c, flight_end): on frames 0 .. until - 1 the row
 * pl_char_set and pl_char_move reach (row on frame cur_k, ctr its cg_ctr left), loaded like rr_load_row; unknown from
 * until on. f holds what the fighter had in the frame fields before the tail, old_cur its row. */
typedef struct RrTailPose {
    bool on;
    int32_t until, cur_k, old_cur;
    int64_t row, ctr;
    struct {
        CalcSym s;
        bool had, was_poisoned;
        CalcVal old;
    } f[8];
} RrTailPose;
typedef struct RrTail {
    size_t n;
    RrTailField f[18];
    RrTailFall fall;
    RrTailPose pose;
} RrTail;
void rr_tail_begin(RrMachine *m, RrTail *t);
void rr_tail_frame(RrMachine *m, RrTail *t, int32_t k);
void rr_tail_end(RrMachine *m, RrTail *t);
/* The row pl_char_move goes on to from row cur of the flat rows (an END row's loop target, else the next), -1 for none. */
int64_t rr_tail_next_row(const FdPlDatCharData *d, int64_t cur);
/* The fighter fields the tail gives values: name i, or NULL past the last. */
const char *rr_tail_name(const RrTail *t, size_t i);
const char *rr_tail_why(const RrTail *t, const char *name, int32_t k);

#endif
