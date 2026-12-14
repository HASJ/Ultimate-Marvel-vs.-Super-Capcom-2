/* gen_build_timing: the timing half of tools/gen_movelists.py (lines 211 to 1326, disp_name through fill_timing).
 * Shared contract between GM2a (gen_build_timing.c) and GM2b (gen_build_rows.c).
 *
 * Conventions:
 *   - States are GenState arrays (group, anim, effect), matching GenRow.states in gen_page.h.
 *   - Routines maps are PyJson objects ("G:A" -> ["fn1", ...]), matching GenRow.routines; NULL or JSON null is {}.
 *   - Override dicts (spawn, busy_timer, loops, over) are const PyJson *; NULL or JSON null is None / {}.
 *   - Optional ints are GenOptionalInt ({present, value}); air in move_hit_row is MC_NONE (-1), 0, or 1.
 *   - Functions that can raise ValueError in Python return bool (false with malloc'ed message in *err; err may be NULL).
 *   - SRC_ROOT defaults to calc_root(); call gen_build_set_src_root (or calc_root_set) before calling these functions. */
#ifndef MVC2TOOLS_GEN_BUILD_TIMING_H
#define MVC2TOOLS_GEN_BUILD_TIMING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "c_data.h"
#include "code_timing.h"
#include "flash_call.h"
#include "frame_data.h"
#include "gen_page.h"
#include "move_catalog.h"
#include "move_catalog_src.h"
#include "pyjson.h"
#include "rearm.h"
#include "routine_run.h"
#include "shot_hit.h"
#include "util.h"

/* `hit_flag` after a hit on a fighter: HR_HIT (Sint8 of 0x80). */
#define GEN_BUILD_HIT_ON_HIT (-128)

/* ---- module configuration and caches ---- */

/* SRC_ROOT: defaults to calc_root() when unset or NULL. */
void gen_build_set_src_root(const char *root);
const char *gen_build_src_root(void);

/* ROUTINE_RUN global toggle (true by default; tests may switch it off). */
void gen_build_set_routine_run(bool on);
bool gen_build_routine_run_enabled(void);

/* A test override of code_timing_spawn_flag as spawn_hint_for calls it (the Python test's mock.patch of
 * gm.code_timing.spawn_flag). NULL, the default, calls the real reader. A test sets it and restores NULL; no program
 * sets one. */
typedef CtStatus (*GenSpawnFlagFn)(const StrMap *funcs, const char *setter, const StrMap *tables, const StrMap *consts,
                                   CtSpawnFlag **out);
void gen_build_set_spawn_flag_override(GenSpawnFlagFn fn);

/* Drop cached McSrc files, effect_steps cache, and super_freeze_ticks cache. */
void gen_build_timing_clear_caches(void);

/* Cached mc._load_src(path): returns borrowed const McSrc *, or NULL if the file does not exist. */
const McSrc *gen_build_load_src(const char *path);

/* _consts_for(char_id, src): name -> SmapVal.i. Caller frees with smap_free. */
StrMap gen_build_consts_for(int char_id, const McSrc *src);

/* ---- row display and property helpers ---- */

/* Row.values(): new PyJson object {"st", "act", "rec", "hit", "blk"}. Caller frees with pyjson_free. */
PyJson *gen_build_row_values(const GenRow *row);

/* disp_name(row): ("  > " if row->child else "") + gen_render_clean(row->name). Malloc'ed. */
char *gen_build_disp_name(const GenRow *row);

/* code_defence_prop(flag, props): "Armor", "Invuln", or "" (static strings). props may be NULL. */
const char *gen_build_code_defence_prop(const char *flag, const StrList *props);

/* ---- code readers for one move ---- */

/* init_step_of(data, states, routines): NULL for None. Caller frees with code_timing_init_step_free. */
CtInitStep *gen_build_init_step_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                   const PyJson *routines);

/* flash_call_of(data, states, routines): NULL for None. Caller frees with flash_call_free. */
FcCall *gen_build_flash_call_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                const PyJson *routines);

/* end_entered_of(data, states, routines): out is cleared first. */
void gen_build_end_entered_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, FdGAVec *out);

typedef VEC(FdEffStep) GenEffSteps;

/* effect_steps_of(data, states, routines): out is cleared first. */
void gen_build_effect_steps_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                               const PyJson *routines, GenEffSteps *out);

/* Owning wrapper around FdSpawnHint (which borrows its arrays and signal string). */
typedef struct GenSpawnHint {
    FdSpawnHint hint;
    char *signal_buf;
    GenEffSteps eff_step;
    FdGAVec end_entered;
    VEC(FdFlagPrior) flag_prior;
} GenSpawnHint;

/* spawn_hint_for(data, states, routines, over): initializes *out on true; returns false with ValueError
 * text in *err when over is non-empty without "source" or has an invalid end_entered ref. */
bool gen_build_spawn_hint_for(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, const PyJson *over, GenSpawnHint *out, char **err);
void gen_build_spawn_hint_free(GenSpawnHint *h);

/* shot_hit_of(data, states, routines, timing): false for None; true with *out filled. */
bool gen_build_shot_hit_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           const PyJson *routines, const FdTiming *timing, ShotHit *out);

/* shot_atck_no_of(data, states, routines, timing, level): false for None; true with *out filled. */
bool gen_build_shot_atck_no_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                               const PyJson *routines, const FdTiming *timing, GenOptionalInt level, int64_t *out);

/* ---- busy_timer, loops, freeze, hit row ---- */

/* busy_timer_extra(data, states, busy_timer, summed). */
int64_t gen_build_busy_timer_extra(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                                   const PyJson *busy_timer, bool summed);

/* validate_busy_timer, validate_loops, validate_busy_timers: false with malloc'ed ValueError text in *err. */
bool gen_build_validate_busy_timer(const PyJson *bt, const char *where, char **err);
bool gen_build_validate_loops(const PyJson *lp, const char *where, char **err);
bool gen_build_validate_busy_timers(const PyJson *over, int char_id, char **err);

/* apply_loops(data, states, timing, loops): initializes *out (caller frees with frame_data_timing_free). */
void gen_build_apply_loops(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           const FdTiming *timing, const PyJson *loops, FdTiming *out);

/* super_freeze_ticks(root): cached by root. Returns false with malloc'ed ValueError text in *err if not found. */
bool gen_build_super_freeze_ticks(const char *root, int64_t *out, char **err);

/* move_hit_row(m, vkey, data, states, air): air is MC_NONE (-1), 0, or 1. */
GenOptionalInt gen_build_move_hit_row(const McMove *m, const char *vkey, const FdPlDatCharData *data,
                                      const GenState *states, size_t n_states, int air);

/* mark_hit_row(data, states). */
GenOptionalInt gen_build_mark_hit_row(const FdPlDatCharData *data, const GenState *states, size_t n_states);

/* ---- routine_run_of and Rule A / Rule B advantage ---- */

typedef struct GenRunOpts {
    GenOptionalInt level;
    bool airborne;
    int64_t freeze;
    bool use_run;
    GenOptionalInt facing;
    GenOptionalInt sp_type;
    bool presses;
    GenOptionalInt act_st;
    GenOptionalInt routine_2;
    bool has_guard;
    int32_t guard_tick;
    int32_t guard_stop;
    bool has_held_switch;
    uint16_t held_switch;
    bool preview; /* opt in to display-only trace additions and preview-specific simulation assumptions */
    bool preview_jump;
    unsigned preview_jump_direction; /* 0 neutral, 1 forward, 2 back */
    float preview_jump_min_height; /* first ascending tick strictly above this height */
    bool preview_fresh_entry; /* explicit fresh-round nonflight fallback */
    bool preview_kouryuu; /* source-selected first uppercut, no catalog states */
    bool preview_strike; /* human LK entry into Commando Strike */
    const struct RrCoilScenario *preview_coil; /* routine_run_coil.h: explicit coil capture scenario */
    unsigned preview_special_button; /* 1 punch, 2 kick; exact command variant */
    const char *preview_local_name; /* the command's `_ck` routine sets this tlocal field (recipe `command_sets`); NULL for none */
    int64_t preview_local_value;
    unsigned preview_sakura_form; /* 0 unspecified, 1 normal, 2 dark */
    bool preview_release_after_command;
    unsigned preview_range;
    const FdPlDatCharData *preview_throw_opponent;
    const uint8_t *preview_throw_grips;
    unsigned preview_throw_button;
    int64_t preview_throw_no;
    unsigned preview_wall_action; /* Strider: sp_stick dispatch index, 0 means ordinary preview */
    bool preview_corner_whiff; /* explicit stage-end geometry for reviewed rushes */
    bool preview_anchor_start; /* RrRunOpts.preview_anchor_start: the shots run at the round-start x */
    bool preview_dummy; /* RrRunOpts.preview_dummy: a dummy stands preview_dummy_distance in front of the fighter's start x */
    float preview_dummy_distance;
    bool preview_zangief_mecha; /* reviewed corner entry after Iron Body */
    bool preview_drill_cmd; /* s_pl39.c:drill_ck neutral HP+LK command (Drill Claw) */
    unsigned preview_giant; /* s_pl14.c:enou_atck_ck from the installed giant: 1 LP, 2 HP, 3 K; 0 none */
    const char *assist_macro; /* preview-only assist attack after landing; NULL otherwise */
    int assist_personal;
    bool normal_preview;
    bool preview_normal_continuations; /* last-resort, source-executed recovery states */
    int64_t normal_group, normal_no, normal_lever;
    const RrComboRoute *preview_combo;
} GenRunOpts;

GenRunOpts gen_build_run_opts_default(void); /* use_run = true; all other fields zero/absent */

/* routine_run_of: true with *out filled (caller frees with routine_run_result_free), false for None. */
bool gen_build_routine_run_of(const FdPlDatCharData *data, const GenState *states, size_t n_states,
                              const PyJson *routines, const GenRunOpts *opts, RrRoutineRun *out);

/* _hit_value(text, me, hit_flag): false for None, true with *out filled. */
bool gen_build_hit_value(const char *text, const char *me, int64_t hit_flag, int64_t *out);

/* leave_kind(funcs, name, hit_flag, keeps_out): returns "end", "type", "counter" (static strings), or NULL for None. */
const char *gen_build_leave_kind(const StrMap *funcs, const char *name, int64_t hit_flag, bool *keeps_out);

/* stop_gain_rule(funcs, run, tick, hit_flag, rows, n_rows, hit_row): 1 True, 0 False, -1 None. */
int gen_build_stop_gain_rule(const StrMap *funcs, const RrRoutineRun *run, int32_t tick, int64_t hit_flag,
                             const FdRow *rows, size_t n_rows, int64_t hit_row);

typedef bool (*GenGuardedFn)(void *ctx, int32_t tick, int32_t stop, RrRoutineRun *out);

/* run_timed_advantage: fills *out. shot may be NULL; others may be NULL when n_others == 0. */
void gen_build_run_timed_advantage(const FdPlDatCharData *data, const RrRoutineRun *run, const FdTiming *timing,
                                   const HitData *hit, const FdI64Map *ref_damage, const FdShotHit *shot,
                                   const HitData *const *others, size_t n_others, bool steps, GenGuardedFn guarded,
                                   void *guarded_ctx, FdAdvantage *out);

/* ---- fill_timing ---- */

typedef struct GenFillOpts {
    const StrList *extra_props; /* NULL for () */
    bool invuln;                /* default true */
    const PyJson *routines;     /* NULL for {} */
    const PyJson *busy_timer;   /* NULL for None */
    int64_t freeze;             /* default 0 */
    const PyJson *loops;        /* NULL for None */
    const PyJson *spawn;        /* NULL for None */
    const RearmNml *nml;        /* NULL for None */
    GenOptionalInt level;       /* default absent */
    GenOptionalInt rule_level;  /* the version of the move the hit rules see (air_hit_rules, ground_hit_rules: 0 light,
                                   1 heavy) where `level` is absent, as a normal's button gives it; default absent */
    bool use_run;               /* default true */
    GenOptionalInt facing;      /* default absent */
    GenOptionalInt sp_type;     /* default absent */
    bool presses;               /* default false */
    GenOptionalInt act_st;      /* default absent */
    GenOptionalInt routine_2;   /* default absent */
} GenFillOpts;

GenFillOpts gen_build_fill_opts_default(void); /* invuln = true, use_run = true; rest zero/absent */

/* fill_timing: fills row in place. Returns false with malloc'ed ValueError text in *err if spawn override
 * lacks "source" or has an invalid end_entered ref. opts may be NULL for defaults. */
bool gen_build_fill_timing(GenRow *row, const FdPlDatCharData *data, const GenState *states, size_t n_states,
                           GenOptionalInt atck_no, bool airborne, const FdI64Map *ref_damage,
                           const BounceRule *bounce_rules, size_t n_bounce_rules, const GenFillOpts *opts,
                           char **err);

#endif
