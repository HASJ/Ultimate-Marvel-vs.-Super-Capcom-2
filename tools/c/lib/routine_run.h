/* routine_run: the C port of tools/move_editor/routine_run.py, which runs a character's C routine tick by tick on a model of
 * the game's work structs. SDD/design-calc-values.md (Parts 1 to 8) is the contract this header follows.
 *
 * RR1 (this header, routine_run_value.c, routine_run_fields.c, routine_run_expr.c) holds the data model, the field analyses
 * of the source and the expression parser. RR2 (the machine), FL (the float stage) and FX (the effects stage) are written
 * on the layouts below and define no second layout.
 *
 * The value types the design note left open (Part 3), fixed here:
 *   - RrMachine.consts:  name -> SmapVal.i, the int64_t value of the constant (the Python's Mapping[str, int]);
 *   - RrMachine.ftabs:   routine name -> SmapVal.p, a `const StrMap *` from code_timing_local_tables (table name ->
 *                        StrList *), owned by code_timing's cache (the Python's ct._local_tables(fn), rr `ftables`);
 *                        preview instead owns the full CTable maps, including multiple rows;
 *   - RrMachine.itabs:   routine name -> SmapVal.p, a `StrMap *` from csrc_parse_int_tables of the routine's text (table
 *                        name -> CItem *), malloc'ed and owned by the machine (free each with csrc_int_tables_free, then free);
 *   - RrMachine.pending: field name -> SmapVal.p, a `StrList *` of "file:line" texts, malloc'ed and owned by the map's
 *                        owner (the machine, or the effects stage after rrx._refresh assigns a new map).
 * The Python names keep their order; every set the Python returns as a frozenset is a CalcSet here. */
#ifndef MVC2TOOLS_ROUTINE_RUN_H
#define MVC2TOOLS_ROUTINE_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "calc_core.h"
#include "csrc.h"
#include "frame_data.h"
#include "pyre.h"
#include "util.h"

/* ---- the result (rr RunTick, RunState, Spawn, RoutineRun) ---- */

typedef struct RrRunTick {
    int32_t tick; /* 1-based call number */
    int32_t group, anim;
    int32_t row;    /* the animation row on screen after this call: its index in PlDatCharData.rows */
    int32_t box_no; /* its frame_box_no */
} RrRunTick;

typedef struct RrRunState {
    int32_t tick, group, anim;
    int32_t first_row; /* the row the pl_char_set / pl_char_set2 call starts on */
    bool normal_continuation; /* fighter state selected during the original normal action */
} RrRunState;

typedef struct RrSpawn {
    int32_t tick;
    CalcSym func; /* a call of an shlXX_YY_set / plsXX_YY_set routine */
} RrSpawn;

typedef struct RrBoxTick { int32_t tick, box_no; } RrBoxTick;
typedef struct RrTraceRec { int32_t tick; CalcSym func; int32_t line; CalcSym field; } RrTraceRec; /* (tick, routine, line, field) */
typedef struct RrMoved { int32_t tick; CalcSym kind; } RrMoved;           /* m.moved items and RoutineRun.moved */
typedef struct RrStepper { int32_t tick; CalcSym routine; } RrStepper;    /* m.steppers items and RoutineRun.steppers */
typedef struct RrOptInt { bool known; int64_t v; } RrOptInt;              /* an Optional[int]: known false is None */
typedef struct RrHitRec { int32_t tick; RrOptInt atck_no; } RrHitRec;     /* (tick, atck_no) of resets and shot_hits */

typedef VEC(int32_t) RrIntVec;
typedef VEC(RrRunTick) RrRunTickVec;
typedef VEC(RrRunState) RrRunStateVec;
typedef VEC(RrSpawn) RrSpawnVec;
typedef VEC(RrBoxTick) RrBoxTickVec;
typedef VEC(RrTraceRec) RrTraceVec;
typedef VEC(RrMoved) RrMovedVec;
typedef VEC(RrStepper) RrStepperVec;
typedef VEC(RrOptInt) RrOptIntVec;
typedef VEC(RrHitRec) RrHitRecVec;

/* Magneto's Hyper Grav (shl2c_03): what the run observed of the four magnets, the hit pass, the capture, the hold and
 * the release. Ticks are the fighter's pass numbers (the same clock as the spans). -1 is "did not happen". All of it is
 * filled by routine_run_grav.c from the routines' own state; nothing here is an input. */
#define RR_GRAV_MAGNETS 4
#define RR_GRAV_REG_MAX 16
#define RR_GRAV_CHECK_MAX 64
#define RR_GRAV_REFRESH_MAX 40
typedef struct RrGravCheck {
    int32_t tick;
    int32_t magnet;     /* type 0..3 */
    bool hit;
    bool y_overlap;     /* the vertical test passed against the pair reported in clearance */
    float clearance;    /* the overlapping pair (hit) or else the pair nearest in x: |dx| - (attack w + body w) * scale * 1.6666666, > 0 is a miss */
    float x_magnet, y_magnet;
} RrGravCheck;
typedef struct RrGravFacts {
    bool present;
    bool assist;
    int32_t level;                              /* the fighter's atck_level while the magnets were thrown */
    int32_t reg_n[RR_GRAV_MAGNETS];
    int32_t reg_tick[RR_GRAV_MAGNETS][RR_GRAV_REG_MAX]; /* every pass a magnet entered the hit list */
    int32_t spawn_tick[RR_GRAV_MAGNETS];
    int32_t check_n;
    RrGravCheck check[RR_GRAV_CHECK_MAX];       /* each contact check of a registered magnet against the rival */
    int32_t hit_tick, hit_magnet;               /* hit_set + pl_hit_ck + pl_damage, at the end of that pass */
    int32_t capture_tick, capture_magnet;       /* the pass shl2c_03_fly took the opponent */
    int32_t refresh_n;
    int32_t refresh_tick[RR_GRAV_REFRESH_MAX];  /* passes the hold re-aimed (every fifth pass) */
    int32_t release_tick;                       /* the pass shl2c_03_release ran */
    int32_t end_tick[RR_GRAV_MAGNETS];          /* the pass shl2c_03_end cleared the magnet's flag bit */
    int32_t free_tick[RR_GRAV_MAGNETS];         /* the pass the work was freed */
    int32_t flags_clear_tick;                   /* first pass magnet_flag was 0 again */
    int32_t fighter_end;                        /* the tick the fighter's own move returned (its busy total + 1) */
    int32_t last_tick;                          /* the last pass of the effect tail */
    bool eye_ok;                                /* every visibility test agreed at the eye extremes */
    float rival_x0, rival_x1;                   /* the rival's x at the start and the end of the run */
} RrGravFacts;

/* Cammy's Killer Bee Assault against a living Ryu: what the run observed, filled by routine_run_bee.c from the routines'
 * and the opponent model's own state; only parity is an input. */
#define RR_BEE_HITS 5
#define RR_BEE_TRACK 256
typedef struct RrBeeFacts {
    bool present;
    int32_t parity;                 /* which side pl_list_set put first on the move's first pass (0: the fighter's) */
    int32_t flash_tick;             /* the tick that called pl_hyper_start */
    int32_t hit_n;
    int32_t hit_tick[RR_BEE_HITS];  /* the tick whose hit check registered each hit */
    int32_t hit_atck[RR_BEE_HITS];  /* its atck_no */
    int32_t catch_tick, slam_tick, land_tick, fighter_end;
    int32_t stop_ticks;             /* ticks the fighter spent in hit stop */
    int32_t vital;                  /* the opponent's vitality floor at the end (144 at the start) */
    int32_t track_n;                /* positions after each tick, from tick 1 */
    float fx[RR_BEE_TRACK], fy[RR_BEE_TRACK], rx[RR_BEE_TRACK], ry[RR_BEE_TRACK];
} RrBeeFacts;
/* Maximum Spider's connecting route (routine_run_maximum.c): ticks are the run's loop ticks. */
#define RR_MAXIMUM_HITS 8
#define RR_MAXIMUM_TRACK 256
typedef struct RrMaximumFacts {
    bool present;
    int32_t parity;     /* 0: pl_list_set takes the fighter first on tick 1 */
    int32_t flash_tick; /* the tick of pl_hyper_start */
    int32_t hit_n;      /* hits registered on the opponent */
    int32_t hit_tick[RR_MAXIMUM_HITS], hit_atck[RR_MAXIMUM_HITS], hit_stop[RR_MAXIMUM_HITS];
    int32_t stop_ticks; /* the fighter's hit stop ticks, all hits */
    int32_t fly_tick;   /* the hit that set the opponent's fly_screen_flag */
    int32_t end_tick;   /* the tick the move returned on */
    bool end_by_stage_end; /* pl_stage_end_ck's pl_stand_ret ended it (pl_sub.c:1218-1237) */
    int32_t vital;      /* the opponent's health floor after the last hit */
    int32_t track_n;    /* per tick, after the frame's hit check: */
    float fx[RR_MAXIMUM_TRACK], fy[RR_MAXIMUM_TRACK], rx[RR_MAXIMUM_TRACK], ry[RR_MAXIMUM_TRACK];
    float eye_x[RR_MAXIMUM_TRACK], eye_y[RR_MAXIMUM_TRACK];
    int32_t rrow[RR_MAXIMUM_TRACK]; /* the opponent's flat animation row */
} RrMaximumFacts;

/* RoutineRun: every field of the Python dataclass, in its order. The CalcSym names are interned for the process, so a result
 * holds no pointer into a run's arena. */
typedef struct RrCountdown {
    CalcSym field, file, set_func, end_func;
    int64_t value;
    int32_t set_tick, set_line, end_tick, end_line, steps;
    bool ends_routine, closed;
} RrCountdown;
typedef VEC(RrCountdown) RrCountdownVec;

/* A shot's track (preview only): where an effect work stood on each pass of the run and how it ended. Ticks are the
 * run's call numbers, 1-based; a track goes past RrRoutineRun.total when the shot outlives the move (the tail). */
typedef enum RrShotEnd {
    RR_SHOT_OPEN = 0,     /* the run stopped with the shot alive */
    RR_SHOT_FREED,        /* the shot's own code freed the work */
    RR_SHOT_LEFT_SCREEN,  /* freed in a pass in which its screen check answered 0 */
    RR_SHOT_LOST,         /* the stage dropped the work; why holds the reason */
    RR_SHOT_CUT           /* the tail limit was reached */
} RrShotEnd;
typedef struct RrShotTick {
    int32_t tick;         /* the run's call number, 1-based; past RrRoutineRun.total in the tail */
    int32_t row, box_no;  /* the animation row on screen and its frame box; -1 when no animation is set */
    bool x_known, y_known;
    float x, y;           /* pos.x and pos.y; meaningless when not known */
    int8_t dir;           /* disp_dir, or -1 when not known */
    /* What src/disp.c:540-551 (ef_disp) draws the work with: scale.x and scale.y (1.0 normal; they size the sprite and,
     * src/hit.c:236-258, the boxes; a fresh effect work holds 0, src/hit_work.c:93), rot[2] (the turn in the screen's
     * plane, 65536 to a circle) and rot_ofs_x, rot_ofs_y (the dots from pos it turns about); meaningless when not known. */
    bool scale_x_known, scale_y_known, rot_known, rot_ofs_known;
    float scale_x, scale_y;
    int32_t rot;
    int16_t rot_ofs_x, rot_ofs_y;
    /* The work's atck_flag after the pass: 1 nonzero, 0 zero, -1 not known. Nonzero is what makes the game test the work's
     * attack boxes (src/hit.c:64, hit_ck_work); a spark or picture leaves it 0. */
    int8_t atck;
} RrShotTick;
typedef struct RrShotTrack {
    CalcSym stem;         /* "shl00_00" */
    CalcSym set_func;     /* the set routine that was running when the work was made; NULL outside one */
    int32_t spawn_tick, end_tick;
    RrShotEnd end;
    CalcSym why;          /* the reason of RR_SHOT_LOST, interned; NULL otherwise */
    VEC(RrShotTick) ticks;
} RrShotTrack;
/* the fighter after each pass; dir: its disp_dir, -1 when not known */
typedef struct RrPosTick { int32_t tick; bool x_known, y_known; float x, y; int8_t dir; } RrPosTick;
typedef VEC(RrShotTrack) RrShotTrackVec;
typedef VEC(RrPosTick) RrPosTickVec;

/* The dummy (preview only, RrRunOpts.preview_dummy): a standing Ryu (idle frame of routine_run_victim) put in front of
 * the attacker's start position, which never moves or reacts. */
typedef struct RrDummy {
    bool enabled;        /* the run was asked for a dummy */
    bool placed;         /* x, y and dir are meaningful: the fighter's start x and facing were held */
    bool tested;         /* at least one shot pass was tested against its boxes (so contacts could have been found) */
    float distance;      /* D as asked: game units in front of the attacker's start x */
    float x, y;          /* where it stands; y is 0 (the ground) */
    int8_t dir;          /* its disp_dir: the attacker's, turned round (it faces the attacker) */
    int32_t row, box_no; /* Ryu's standing animation: the first row of its loop and the frame box all its rows share */
    CalcSym why;         /* interned; why the dummy was not placed or its boxes not loaded; NULL when it was */
} RrDummy;
/* One contact of a shot's attack boxes with the dummy (src/hit.c's hit_box_ck on the work's frame box and Ryu's
 * standing one). tick: the run's call number, 1-based, as RrShotTick.tick. track: index in RrRoutineRun.shot_tracks.
 * attack_slot: 1 for the frame box's atck_box, 2 for atck_box2; attack_box: the number in the attacker's hit box table.
 * body_slot: 1..4, the dummy's body_box0..3 (hit.c's hit_box_no); body_box: its number in Ryu's hit box table. owner: the
 * work's atck_flag has HIT_OWNER, so the game also tells the fighter (hit_data_set); the run does not. */
typedef struct RrShotContact {
    int32_t tick, track, attack_slot, attack_box, body_slot, body_box;
    bool owner;
} RrShotContact;
typedef VEC(RrShotContact) RrShotContactVec;

/* What RrRunOpts.preview_anchor_start did in a run. */
typedef enum RrStartAnchor {
    RR_ANCHOR_NOT_ASKED = 0,
    RR_ANCHOR_SET,      /* pos.x was put at the round-start x */
    RR_ANCHOR_X_HELD,   /* the run already held pos.x after its setup */
    RR_ANCHOR_NO_FACING, /* the fighter holds no pl_dir of 0 or 1 */
    RR_ANCHOR_X_POISONED /* the run marks pos.x as a value it cannot hold */
} RrStartAnchor;

typedef struct RrRoutineRun {
    int32_t total; /* T: the last tick the move is busy */
    RrRunStateVec states;
    RrRunTickVec ticks;
    RrBoxTickVec box_ticks;
    RrIntVec uncounted;
    RrSpawnVec spawns;
    RrOptInt shot_box_tick; /* None by default */
    bool shot_box_pending;
    RrTraceVec trace;
    RrHitRecVec resets;
    RrOptIntVec reset_attrs;
    bool has_shot_hits; /* false for the Python's None */
    RrHitRecVec shot_hits;
    RrMovedVec moved;
    RrStepperVec steppers;
    bool shot_anim; /* preview: a shot changed the fighter's animation (RrMachine.shot_anim) */
    RrIntVec hit_reads;
    /* Preview-only omitted hyper freeze frames, in display order. Each tick is the owning flash's call number.
     * Insert after that call's regular tick. A stop window already present in ticks is not repeated here. */
    RrRunTickVec freeze_ticks;
    RrGravFacts grav; /* present only for Magneto's Hyper Grav */
    RrBeeFacts bee;   /* present only for Cammy's Killer Bee Assault */
    RrMaximumFacts maximum; /* present only for Maximum Spider's connecting route */
    RrCountdownVec countdowns;
    RrShotTrackVec shot_tracks; /* preview only: one per shot work the run made, in the order they were made */
    RrPosTickVec fighter_pos;   /* preview only: the fighter's position after each pass */
    RrStartAnchor start_anchor; /* what preview_anchor_start did; RR_ANCHOR_NOT_ASKED without it */
    RrDummy dummy;              /* preview only, with preview_dummy: the dummy */
    RrShotContactVec contacts;  /* preview only, with preview_dummy: the contacts, in the order they were found */
} RrRoutineRun;

/* Frees what the result owns (its vectors), not the struct itself. */
void routine_run_result_free(RrRoutineRun *r);

/* ---- statuses (Part 2) ---- */

typedef enum RrStatus {
    RS_OK = 0,
    RS_UNKNOWN,  /* routine_run.Unknown: routine_run_err.why, .has_where, .where_func, .where_line */
    RS_MOVE_END, /* _MoveEnd */
    RS_BREAK,    /* _Break */
    RS_CONTINUE, /* _Continue */
    RS_RETURN,   /* _Return: the value is in m->ret */
    RS_FORK,     /* _Fork */
    RS_GOTO,     /* preview-only intra-function jump; target in m->jump_label */
    RS_INTERNAL  /* an exception the Python would not catch: routine_run_err.cls and .why (Python's str() of it) */
} RrStatus;

typedef struct RrErr {
    char *why; /* malloc'ed; NULL when no error is held */
    bool has_where;
    CalcSym where_func;
    int where_line;
    const char *cls; /* RS_INTERNAL: the Python class name ("ValueError"); NULL otherwise */
} RrErr;
extern RrErr routine_run_err;

/* A new Unknown: sets why from the format, clears where and cls, returns RS_UNKNOWN. */
RrStatus rr_unknown(const char *fmt, ...) UTIL_PRINTF(1, 2);
/* A built-in exception the Python would not catch (Part 2, rule 2): sets cls and why, clears where, returns RS_INTERNAL.
 * Added beyond Part 8's list: RR2, FL and FX raise through it too. */
RrStatus rr_internal(const char *cls, const char *fmt, ...) UTIL_PRINTF(2, 3);
/* Clears the slot (a consumed exception). */
void routine_run_err_clear(void);

/* ---- constants ---- */

#define ROUTINE_RUN_STANCE_AIR 2     /* include/pl_def.h */
#define ROUTINE_RUN_MAX_MAIN_PATHS 64
#define ROUTINE_RUN_HOLD_TICKS 3
/* BUTTON_PRESS and BUTTON_HELD as NULL-terminated name lists, and the membership tests. */
extern const char *const ROUTINE_RUN_BUTTON_PRESS[];
extern const char *const ROUTINE_RUN_BUTTON_HELD[];
bool routine_run_is_button_press(const char *name);
bool routine_run_is_button_held(const char *name);
/* ENGINE_FIELDS, NULL-terminated, and its membership test. */
extern const char *const routine_run_engine_fields[];
bool routine_run_is_engine_field(const char *name);
/* START_FIELDS in the Python dict's order. */
typedef struct RrStartField { const char *name; int64_t value; } RrStartField;
extern const RrStartField routine_run_start_fields[];
extern const size_t routine_run_n_start_fields;
/* name.startswith(FLOAT_PREFIXES): "pos.", "spd.", "acc.". */
bool routine_run_float_prefix(const char *name);

/* ---- integers (Part 7) ---- */

/* _wrap(v, bits, signed) with mask arithmetic, for bits 1 to 63; _s32(v) = _wrap(v, 32, True). */
int64_t routine_run_wrap(int64_t v, int bits, bool is_signed);
int64_t routine_run_s32(int64_t v);
/* A width of _WIDTH packed in an SmapVal.i, as the ltypes maps hold it: bits | (signed ? 0x100 : 0). */
#define ROUTINE_RUN_WIDTH(bits, is_signed) ((int64_t)(bits) | ((is_signed) ? 0x100 : 0))
static inline int routine_run_width_bits(int64_t w) { return (int)(w & 0xff); }
static inline bool routine_run_width_signed(int64_t w) { return (w & 0x100) != 0; }

/* ---- the object values (Part 1) ---- */

typedef struct RrMachine RrMachine;
typedef struct RrWork RrWork;

typedef struct RrLocal { RrWork *work; } RrLocal;       /* one per construction */
typedef struct RrScratch {
    uint32_t serial;
    bool vector; /* immutable preview VEC3 value, copied on assignment */
    CalcVal xyz[3];
    struct RrScratch *vec_array[2]; /* immutable bounded automatic VEC3[2] */
    bool cell;      /* an automatic VEC2 of effect code (include/player.h:10-13) */
    bool addressed; /* a cell whose address was taken: written in place, the one object every pointer to it holds */
} RrScratch;
/* The members of a struct a file casts a work's fields to (shl33_02.c SHL33_02_TRAIL: Sint16 x[4], y[4]): each at a byte
 * offset in the struct, of integer elements of that width. */
typedef struct RrViewStruct {
    size_t n;
    struct RrViewMember {
        CalcSym name;
        int64_t off;   /* byte offset in the struct */
        int64_t width; /* ROUTINE_RUN_WIDTH of an element */
        bool scalar;   /* declared without [n]: view->name is its value, not an array */
    } m[8];
} RrViewStruct;
typedef struct RrOpaque {
    CalcSym label;
    int64_t row;    /* -1 unless a bounded animation identity */
    RrWork *owner;  /* label "lw_member": the own area (EF_WK( w )->work) of a live effect whose member it points at;
                     * label "field_view": the work whose field it points into */
    CalcSym member; /* label "lw_member" or "field_view": that member or field */
    int64_t width;  /* label "field_view": the ROUTINE_RUN_WIDTH of the element it reads; row is its byte offset in the field */
    const RrViewStruct *vs; /* label "struct_view": a pointer to this struct laid over the work's fields from member on (a
                             * VEC3 and the ones after it, as the game's memory has them); its members are field views */
    const struct RrLayout *lay, *own_lay; /* label "own_view": a struct of the file (lay) laid over the own area of a live
                                           * effect (owner is its own work, own_lay that area's struct, member the work field
                                           * both start at); a member is read through the own member at its byte offset */
    CalcMap *statics; /* label "static_ref": the statics of the file whose integer static member it points at (width) */
} RrOpaque; /* one per construction */
typedef struct RrVsSys {
    RrMachine *m;
    CalcSet *written;
    bool scr; /* ScrWork */
} RrVsSys;
typedef struct RrTbl {
    char kind;              /* 'f' fn, 'F' fn matrix, 'i' int, 'p' read-only preview pointer, 'b' Lunch byte overlay */
    const StrList *fn_rows; /* kind 'f': the names, owned by the table reader's cache */
    const CRowVec *fn_matrix; /* kind 'F': rows owned by the preview table cache */
    const CItem *int_rows;  /* kinds 'i'/'p': a CItem list (text NULL), owned by its reader */
    int64_t offset;         /* 'p': element offset, including one past end */
    int bits;               /* 'p': positive signed / negative unsigned pointee width */
    RrWork *byte_owner;     /* 'b': exact fighter owning PL3A_LOCAL_W.piece_cnt */
    const CItem *flat;      /* 'i': a row of a table declared [A][B] with full rows: the A * B values, and */
    int64_t flat_off;       /* the row's first value among them (a pointer made from the row walks on) */
} RrTbl;
struct RrfTable; /* FL's FTable, opaque outside FL */
typedef struct RrfRef {
    const struct RrfTable *tab;
    CalcSym tab_name; /* FTable.name, copied at construction for the dumps */
    int64_t off;
    int64_t lower, upper; /* element-slot bounds of a decayed array; upper is one-past */
    uint8_t ndims;
    int32_t dims[4];
} RrfRef;
typedef struct RrfLocalArr { CalcIntMap *items; } RrfLocalArr; /* index -> CV_NONE or CV_F32, insertion order */

/* The ops tables of the subclasses that override a method (Part 1). */
typedef struct RrWorkOps { /* _EffectWork overrides Work.set and Work.engine_read */
    RrStatus (*set)(RrMachine *m, RrWork *w, CalcSym name, CalcVal v);
    RrStatus (*engine_read)(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out);
} RrWorkOps;
typedef struct RrScratchOps { /* _EfWkC overrides Scratch.get and Scratch.set */
    RrStatus (*get)(RrMachine *m, void *self, CalcSym name, CalcVal *out);
    RrStatus (*set)(RrMachine *m, void *self, CalcSym name, CalcVal v);
} RrScratchOps;
typedef struct RrxEfWk { const RrScratchOps *ops; RrWork *w; } RrxEfWk; /* one per EF_WK call; FX fills ops */

/* The value predicates (Part 1, "isinstance and the subclasses"). */
static inline bool routine_run_is_int(CalcVal v) { return v.kind == CV_INT; }
static inline bool routine_run_is_float(CalcVal v) { return v.kind == CV_F32 || v.kind == CV_DBL; }
static inline bool routine_run_is_num(CalcVal v) { return v.kind == CV_INT || v.kind == CV_F32 || v.kind == CV_DBL; }
static inline bool routine_run_is_work(CalcVal v) { return v.kind == CV_WORK; }
static inline bool routine_run_is_scratch(CalcVal v) { return v.kind == CV_SCRATCH || v.kind == CV_OPAQUE || v.kind == CV_EFWK; }
static inline bool routine_run_is_vssys(CalcVal v) { return v.kind == CV_VSSYS || v.kind == CV_SCRWORK; }

/* Python ==, `a is b or a == b`, and the dump printer of Part 1 (appended to sb). */
bool routine_run_val_eq(CalcVal a, CalcVal b);
bool routine_run_val_same(CalcVal a, CalcVal b);
void routine_run_val_repr(CalcVal v, StrBuf *sb);
/* Machine.truth: no machine is read. RS_UNKNOWN for None (with routine_run_is_float_text(what)) and GROUND. what may be
 * NULL or "" for the Python's default. */
RrStatus routine_run_truth(CalcVal v, const char *what, bool *out);

/* ---- works (Part 3) ---- */

typedef struct RrxWorkFx RrxWorkFx; /* routine_run_effects.h (FX); NULL on a plain Work */
struct RrWork {
    CalcSym name;
    CalcMap *fields;      /* Work.fields; a plain work stores only CV_INT and CV_NONE */
    CalcMap *local;       /* Work.local */
    const StrMap *ltypes; /* name -> ROUTINE_RUN_WIDTH, owned by the header reader's cache */
    const CalcSet *foreign; /* Work.foreign: a cached set or one in the run's arena; never written */
    CalcSet *poisoned;    /* Work.poisoned */
    int32_t cur;          /* Work.cur, -1 at start */
    CalcSym jmp_addr;    /* NULL for None */
    int32_t lists_pos;
    CalcMap *floats;      /* routine_run_float's w.__dict__["floats"]; NULL while it does not exist */
    bool zero_default;    /* _Zero: a missing field reads 0 through get (an effect work) */
    const StrMap *ftypes; /* an effect's own work in a preview: its file's Float members and arrays, held as floats */
    const StrMap *vtypes; /* an effect's own work in a preview: its file's VEC3 members, held as "<name>.x/.y/.z" floats */
    const StrMap *ptypes; /* an effect's own work in a preview: its file's integer pointer members, by pointee type */
    const RrWorkOps *ops; /* NULL for a plain work */
    RrxWorkFx *fx;
};

/* Work(name, ltypes): the work in arena a, with fields, local and poisoned malloc'ed and freed by the arena's cleanup (which
 * frees the maps the work holds when the arena is freed: fields, local, poisoned, floats). foreign starts as an empty set
 * of the arena. ltypes may be NULL for {}. */
RrWork *routine_run_work_new(CalcArena *a, CalcSym name, const StrMap *ltypes);
/* Work.get: fields.get(name); 0 for a missing name when zero_default. */
CalcVal routine_run_work_get(const RrWork *w, CalcSym name);
/* Work.engine_read and Work.set, through w->ops when the work has its own. */
RrStatus routine_run_work_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out);
RrStatus routine_run_work_set(RrMachine *m, RrWork *w, CalcSym name, CalcVal v);
/* A preview's shot that writes the fighter's cg_ctr or calls pl_char_set, pl_char_set2 or pl_char_move on it (what):
 * unknown after the end call, else noted in m->shot_anim. RS_OK for anything else. */
RrStatus rr_shot_anim_of_fighter(RrMachine *m, const RrWork *w, const char *what);
/* The base class's methods, for an ops table that calls super(). Added beyond Part 8's list. */
RrStatus routine_run_work_base_engine_read(RrMachine *m, RrWork *w, CalcSym name, CalcVal *out);
void routine_run_work_base_set(RrWork *w, CalcSym name, CalcVal v);

/* Local(work), in arena a. */
RrLocal *routine_run_local_new(CalcArena *a, RrWork *w);
CalcVal routine_run_local_get(const RrLocal *l, CalcSym name);
void routine_run_local_set(RrLocal *l, CalcSym name, CalcVal v);
/* The other objects, in arena a. */
RrScratch *routine_run_scratch_new(CalcArena *a);
RrOpaque *routine_run_opaque_new(CalcArena *a, CalcSym label);
RrVsSys *routine_run_vssys_new(CalcArena *a, RrMachine *m, bool scr); /* written is a set of the arena */
/* obj.get(name) and obj.set(name, v) for a local, a scratch, an opaque pointer, an EF_WK (through its ops), vs_sys and
 * scr_work. Another kind has no get or set in the Python: RS_INTERNAL AttributeError. */
RrStatus routine_run_obj_get(RrMachine *m, CalcVal obj, CalcSym name, CalcVal *out);
RrStatus routine_run_obj_set(RrMachine *m, CalcVal obj, CalcSym name, CalcVal v);
/* The value constructors of the object kinds. */
CalcVal routine_run_val_work(RrWork *w);
CalcVal routine_run_val_local(RrLocal *l);
CalcVal routine_run_val_scratch(RrScratch *s);
CalcVal routine_run_val_opaque(RrOpaque *o);
CalcVal routine_run_val_fn(CalcSym name);
CalcVal routine_run_val_tbl(const RrTbl *t);
CalcVal routine_run_val_ground(void);

/* ---- hooks (Part 6) ---- */

typedef struct RrCall RrCall;
typedef RrStatus (*RrCallFn)(const RrCall *self, RrMachine *m, RrWork *w, const CalcVal *args, size_t n, CalcVal *out);
struct RrCall {
    RrCallFn fn;
    const RrCall *inner; /* the call _wrap_set wraps, NULL otherwise */
};
typedef RrStatus (*RrExprFn)(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, bool *taken, CalcVal *out);
typedef RrStatus (*RrAfterFn)(RrMachine *m, int tick);
typedef RrStatus (*RrSpawnFn)(RrMachine *m, CalcSym name, const CalcVal *args, size_t n);
typedef void (*RrResultFn)(RrMachine *m, RrRoutineRun *res); /* writes the fields the Python's dict names */
typedef RrStatus (*RrStartFn)(RrMachine *m);

typedef enum RrStage { RR_STAGE_CORE = 1, RR_STAGE_FLOAT = 2, RR_STAGE_FULL = 3 } RrStage;

typedef struct RrHooks {
    StrMap calls; /* name -> RrCall * (malloc'ed, owned by the hooks) */
    StrMap inert; /* name -> the reason (const char *, static) */
    CalcSet *float_fields;
    VEC(RrExprFn) expr;
    VEC(RrAfterFn) after_fighter;
    VEC(RrSpawnFn) on_spawn;
    VEC(RrResultFn) result;
    VEC(RrStartFn) on_start;
} RrHooks;
/* routine_run_hooks_init and the rest are RR2's (lib/routine_run_hooks.c). */

/* ---- the machine (Part 3) ---- */

/* nl_next, nl_lost: the shots' nlRand state (RrxFx.nl_random_next, nl_random_lost) */
typedef struct RrFxSnap { size_t n_resets, n_reset_attrs, n_hits; bool contact; uint32_t nl_next; bool nl_lost; } RrFxSnap;
typedef struct RrFxOps {
    size_t (*live_count)(RrMachine *m);
    bool (*in_effect)(const RrMachine *m);
    RrStatus (*lw_local)(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, bool *taken, CalcVal *out);
    void (*snap)(const RrMachine *m, RrFxSnap *out);
    void (*restore)(RrMachine *m, const RrFxSnap *s);
} RrFxOps;
struct RrxFx; /* FX's _Fx, opaque outside FX */
/* RrMachine.end_air_call: the air end call (rr_c_end_jump, rr_c_end_air, rr_c_end_sjump in routine_run_engine.c). */
enum { RR_END_JUMP_RET = 1, RR_END_JUMP_RET2 = 2, RR_END_SJUMP_RET = 3 };

/* A member of main_const_writes whose one write in the code the main reaches stands in the main's own body as
 * `if( T && T ... ) lw->name = K ;` (or pl_w->name), each term T a test `x->m` or `!x->m` of the fighter's work (pl_w)
 * or its tlocal (lw): the write runs only on a frame where every term is true (routine_run_main_const_guards). */
typedef struct RrMainGuardTerm {
    CalcSym member;
    bool local; /* lw->member, else pl_w->member */
    bool neg;   /* !x->member */
} RrMainGuardTerm;
typedef struct RrMainGuard {
    CalcSym name;
    size_t n;
    RrMainGuardTerm t[4];
} RrMainGuard;
typedef VEC(RrMainGuard) RrMainGuardVec;

/* Machine: the members of Machine.__init__ in its order, then the ones the stages and the C add. */
struct RrMachine {
    const StrMap *file_defs; /* name -> const char * (file_defines) */
    VEC(bool) decisions;
    size_t dpos;
    const StrMap *funcs; /* name -> const CFunc *; rrx._in_file swaps it */
    bool presses;
    bool has_held_switch;
    uint16_t held_switch;
    bool preview;
    bool preview_normal_step; /* set only around the original normal dispatcher */
    bool preview_fresh_main; /* reviewed first attack after round initialization */
    const char *preview_source_root; /* borrowed for the duration of the run */
    bool preview_jump;   /* representative unboosted normal jump */
    bool preview_stationary_rival; /* reviewed first standing normal from round positions */
    float preview_start_x, preview_rival_x;
    float preview_jump_lo, preview_jump_hi;
    unsigned preview_range; /* 0 unknown, 1 within range, 2 beyond range; normal entry only */
    bool preview_range_used;
    unsigned preview_wall_action; /* no new button edge after accepted wall command */
    bool preview_corner_whiff;
    bool preview_drill_cmd; /* s_pl39.c:drill_ck neutral HP+LK; only with preview_corner_whiff */
    unsigned preview_giant; /* s_pl14.c:enou_atck_ck, installed giant: 1 LP, 2 HP, 3 K */
    float preview_corner_eye_x;
    bool preview_dynamic_camera;
    unsigned preview_camera_y_mode, preview_camera_stop_y_mode;
    float preview_camera_eye_y, preview_camera_self_top, preview_camera_rival_top;
    /* Ordinary preview fight camera (src/scr.c:309-368, 461-474, 842-890, 1069-1085). */
    bool preview_cam_x_ok, preview_cam_y_ok, preview_cam_fixed;
    /* the camera x was lost because scr_x_normal's fighter pos.x is unknown (rrx_preview_cam_step); the shot tail
     * reads it to name the cause (rrx_tail_note) */
    bool preview_cam_x_lost_pos;
    float preview_cam_eye_x, preview_cam_goal_x, preview_cam_rival_x;
    /* the opponent standing still at its round-start place (pos.x preview_cam_rival_x, pos.y and ground_y 0), the
     * fighter's target_w as a shot reads it; every other field unknown. NULL until a shot reads target_w. */
    RrWork *preview_still_rival;
    /* the still opponent's two partners as a shot reads them through pl_work (rrv_pl_work_elem): be_flag 0, every other
     * field unknown. NULL until read. */
    RrWork *preview_still_rival_partner[2];
    float preview_cam_eye_y, preview_cam_self_top;
    unsigned preview_cam_x_mode, preview_cam_y_mode;
    /* A ground throw under the ordinary camera: side 1's point is the held target (src/scr.c:637-638), whose x and
     * height the camera follows each frame; preview_cam_rival_top is its DOT_Y(size_top) (src/pl_sub.c:377). */
    bool preview_cam_throw;
    float preview_cam_rival_top;
    /* The screen quake under the ordinary camera (src/scr.c:286-302,1136-1179): scr_work.quake_level and quake_flag
     * as the run wrote them (0 at the start, src/hit_work.c:20), and scr_quake_0's quake_on, timer, dir, quake_size
     * and step. A quake starts only on a write of quake_flag, which resets quake_on (src/scr.c:1141-1144).
     * quake_on is a file static no round start resets (src/scr.c:302), so it is known only after that reset. */
    int64_t preview_quake_level, preview_quake_flag;
    bool preview_quake_on, preview_quake_known;
    int32_t preview_quake_timer, preview_quake_dir;
    float preview_quake_size, preview_quake_step;
    FdPlDatCharData *preview_camera_rival_data;
    size_t preview_camera_rival_last;
    RrWork *preview_wall_target; /* non-boss target identity only; no geometry */
    RrWork *preview_combo_target; /* ordinary blocking rival, no geometry */
    RrWork *preview_hop_target; /* hop kick's target catch-inhibit timer */
    RrWork *preview_heal_partner; /* stationary living point teammate in Jill's heal assist */
    FdPlDatCharData *preview_heal_data; /* owned by the arena */
    struct RrGrav *grav; /* Magneto's Hyper Grav scenario (routine_run_grav.c); NULL elsewhere */
    struct RrBee *bee;   /* Cammy's Killer Bee Assault scenario (routine_run_bee.c); NULL elsewhere */
    bool preview_heal_applied;
    FdPlDatCharData *preview_lunch_rival_data;
    size_t preview_lunch_rival_last;
    struct RrMaximum *maximum; /* routine_run_maximum.c: Maximum Spider's connecting route, else NULL */
    RrWork *preview_lunch_works[41];
    size_t preview_lunch_count;
    struct RrCoil *preview_coil; /* routine_run_coil.c: Carbonadium Coil capture scenario */
    RrWork *preview_throw_target;
    const FdPlDatCharData *preview_throw_data;
    const uint8_t *preview_throw_grips; /* Ryu's 128 eight-byte DAT grip records */
    bool preview_throw_released;
    bool preview_throw_wall_running;
    int preview_throw_wall_dist;
    int64_t preview_throw_release_type, preview_throw_release_atck;
    int64_t preview_throw_damage_bound;
    bool preview_throw_air;
    bool preview_throw_crouch;
    unsigned preview_throw_command;
    unsigned preview_throw_renda;
    bool preview_assist; /* partner input is released */
    bool end_air;        /* the move ended in pl_jump_ret, pl_jump_ret2 or pl_sjump_ret (rr_c_end_air) */
    bool end_act_held;   /* and end_act is the act_st that call gave the fighter (rr_c_end_air) */
    int64_t end_act;
    bool end_ground;     /* the move ended in pl_stand_ret or pl_stop_stand_ret, called by the fighter's own code (rr_c_end) */
    int8_t end_air_call; /* the air end call the fighter's own code made (RR_END_JUMP_RET ...), 0 for none */
    bool end_land;       /* the move ended at the fighter's own pl_land_set( pl_w ) (c_land_set, routine_run_float_eval.c) */
    bool preview_assist_init; /* executing the actual assist selection routine */
    bool preview_release_after_command;
    CalcSym main;        /* NULL for None */
    CalcSet *main_writes;
    char *main_failed;   /* NULL for None; malloc'ed */
    CalcMap *main_consts; /* routine_run_main_const_writes of the main (preview only, else NULL) */
    CalcMap *main_kept;   /* the names of main_consts a failed main left known (rr_main_failed_keep), with their K */
    RrMainGuardVec main_guards; /* routine_run_main_const_guards of the main (preview only) */
    bool join_unknown;
    StrMap *pending;     /* field -> StrList * (see the top of this header) */
    const StrMap *tables; /* name -> const CTable * */
    const StrMap *consts; /* name -> SmapVal.i; rrx._in_file swaps it */
    const FdPlDatCharData *data;
    CalcMap *statics;
    CalcVal freeze;      /* an int or None */
    RrHooks *hooks;
    const StrMap *int_tables; /* name -> const CItem * (a list) */
    RrWork *fighter;
    int8_t airborne;     /* -1 None, 0 False, 1 True */
    CalcSym entry;
    VEC(RrWork *) works;
    int32_t tick;
    RrTraceVec trace;
    RrIntVec uncounted;
    RrSpawnVec spawns;
    StrMap inert_memo;   /* name -> SmapVal.i 0 or 1 */
    VEC(RrWork *) spawned;
    RrRunStateVec states;
    RrRunTickVec ticks;
    RrRunTickVec freeze_ticks;
    RrStepperVec steppers; /* (tick, routine) of each pl_char_move of the fighter by its move's routines */
    bool shot_anim;        /* a shot wrote the fighter's cg_ctr or set or stepped its animation (rr_shot_anim_of_fighter) */
    RrIntVec hit_reads;    /* the ticks on which a routine reads the fighter's hit_flag */
    bool has_guard;        /* guard: (hit tick, hit stop) of the guarded pass; has_guard false is None */
    int32_t guard_tick, guard_stop;
    int32_t stop_lo, stop_hi; /* stop_window, (0, -1) at start */
    CalcVal flash_tick;    /* an int or None */
    CalcSym cur_func;
    CalcSym jump_label;
    int32_t cur_line;
    int64_t steps;
    int32_t depth;
    RrVsSys *vs, *scr;
    CalcSet *expanding;
    StrMap ftabs, itabs;   /* see the top of this header */
    int32_t branch_depth;
    bool freeze_stepped;
    CalcSet *main_float_writes;
    /* the current path of the main routine: each fighter float it writes -> the float constant it wrote last, or
     * none for any other value (rr_run_main keeps a write every path makes with the same constant) */
    CalcMap *main_float_vals;
    /* added by the stages and the C */
    CalcArena *arena;      /* the run's small objects (Part 5) */
    CalcVal ret;           /* the value of RS_RETURN */
    RrMovedVec moved;      /* routine_run_float's m.__dict__["moved"]; empty at start */
    struct RrxFx *fx;      /* m._fx: NULL until FX makes it */
    const RrFxOps *fx_ops; /* set by FX together with fx */
    RrCountdownVec countdowns;
};

/* ---- snapshots (Part 3); the functions that take and restore them are RR2's ---- */

typedef struct RrSnap { /* Machine._snapshot */
    CalcMap *fields, *local;
    int32_t cur;
    size_t n_states, n_spawns, n_trace;
    CalcMap *vars;
    CalcMap *statics;
} RrSnap;

typedef struct RrFullSnap { /* Machine._full_snap: the eight items of its tuple, in order */
    RrSnap snap;
    CalcMap *floats; /* a copy of the fighter's floats, an empty map when it has none */
    bool had_floats;
    RrIntVec uncounted;
    CalcVal flash_tick;
    int32_t stop_lo, stop_hi;
    RrMovedVec moved;
    bool has_fx;
    RrFxSnap fx;
} RrFullSnap;

/* ---- the field analyses (routine_run_fields.c) ---- */

/* The compiled _FOREIGN_WRITE_RE (rrx reads it). */
PyRe *routine_run_foreign_write_re(void);
/* foreign_lw_writes(char_id): cached for the process; never free it. */
const CalcSet *routine_run_foreign_lw_writes(int char_id);
/* The src files besides s_plXX.c that hold the tag PLXX_L of char_id, in the order of the listing; notes the inputs that
 * depend on them (a T entry and the files) in the input log at each call. */
const StrList *routine_run_tagged_sources(int char_id);
/* file_statics(stem): cached for the process. */
const CalcSet *routine_run_file_statics(const char *stem);
/* tlocal_statics(stem): a new set the caller frees. */
CalcSet *routine_run_tlocal_statics(const char *stem);
/* field_writes(text): a new set the caller frees. */
CalcSet *routine_run_field_writes(const char *text);
/* main_routine_writes(funcs, main): funcs is name -> CFunc *; a new set the caller frees. */
CalcSet *routine_run_main_routine_writes(const StrMap *funcs, const char *main);
/* main_const_writes(funcs, main): name -> K for each member that every write in the code the main reaches (`->name`,
 * as routine_run_main_routine_writes finds them) sets to the same integer constant K, without an index; a new map the
 * caller frees. */
CalcMap *routine_run_main_const_writes(const StrMap *funcs, const char *main);
/* main_const_guards(funcs, main, consts): the guards of the names of consts that have one (above); a new vector the
 * caller frees with VEC_FREE. */
RrMainGuardVec routine_run_main_const_guards(const StrMap *funcs, const char *main, const CalcMap *consts);

/* _shot_src(stem): the routines (name -> CFunc *) and, per routine, its jump tables (name -> StrMap * of table name ->
 * StrList *, a copy of code_timing_local_tables, empty where it refused). Cached for the process, so that a clear of
 * code_timing's reader caches leaves it whole; NULL where the file is missing. */
typedef struct RrShotSrc {
    StrMap funcs;
    StrMap tabs;
} RrShotSrc;
const RrShotSrc *routine_run_shot_src(const char *stem);
/* The shot files of a preview run on a staged source root (the editor's mirror, which holds the character's shot
 * files): while routine_run_run runs with opts.preview_source_root, src/<stem>.c is read from that root when it is
 * there, so that a staged edit of a shot file (shot_props) reaches the run. routine_run_shot_file_root gives the root
 * a shot file is read from and, in *key, the key its parsed forms are cached under (routine_run_shot_src,
 * routine_run_effects_file): the stem for calc_root()'s file, else the stem and the SHA-256 of the file's bytes, worked
 * out once per stem while the root is set. The other caches keyed by a stem (file_statics, the effects' writes and
 * homes) stay the repository file's: a staged shot edit changes the number of a literal only. swap sets the root
 * (NULL or calc_root(): none) and returns the one before, which restore puts back. */
char *routine_run_shot_root_swap(const char *root);
void routine_run_shot_root_restore(char *old);
const char *routine_run_shot_file_root(const char *stem, const char **key);
/* A one-parameter statement macro "#define NAME( p ) { ... }" expanded in place at each "NAME( arg ) ;" call with a simple
 * identifier argument; the define lines become blanks, the line numbers do not move. Takes ownership of text (heap) and
 * returns the expanded text, or the same pointer when the define does not have exactly that shape. */
char *routine_run_expand_stmt_macro(char *text, const char *macro);
char *routine_run_expand_stmts2_macro(char *text, const char *macro);
/* shot_master_writes(stem, shot_type): field -> StrList * of "stem.c:line", in the Python dict's order. has_type false is
 * None. A new map the caller frees with routine_run_shot_writes_free. */
StrMap *routine_run_shot_master_writes(const char *stem, bool has_type, int64_t shot_type);
void routine_run_shot_writes_free(StrMap *w);
/* _shot_writes(stem, shot_type): shot_master_writes cached by (stem, shot_type); never free it. */
const StrMap *routine_run_shot_writes(const char *stem, bool has_type, int64_t shot_type);
/* shot_type_of(stem, args): true with *out when the type is known. */
bool routine_run_shot_type_of(const char *stem, const CalcVal *args, size_t n, int64_t *out);

/* file_defines(text): name -> malloc'ed text, in order; free with routine_run_defines_free. */
StrMap routine_run_file_defines(const char *text);
void routine_run_defines_free(StrMap *d);
/* engine_defs(): name -> const char *, filled once (read again while it is empty). Never free it. */
const StrMap *routine_run_engine_defs(void);

/* reach_of(funcs, name): the routines name can run, a new set the caller frees. */
CalcSet *routine_run_reach_of(const StrMap *funcs, const char *name);

/* ---- expressions (routine_run_expr.c) ---- */

typedef enum RrExprKind {
    RX_NUM, RX_FLT, RX_STR, RX_ID, RX_MEM, RX_IDX, RX_UN, RX_BIN, RX_TERN, RX_CAST, RX_COMMA, RX_ADDR, RX_DEREF, RX_ASSIGN,
    RX_PRE, RX_POST, RX_CALL
} RrExprKind;

/* One node of parse_expr's tuple tree, the children in the tuple's order:
 *   ("num", v)            num
 *   ("flt", text)         s = the literal's text with its suffix
 *   ("str",)              -
 *   ("id", name)          s
 *   ("mem", e, name)      a, s (a dotted name for a nested member)
 *   ("idx", e, i)         a, b
 *   ("un", op, e)         s, a        ("pre", op, e) and ("post", op, e) the same
 *   ("bin", op, l, r)     s, a, b     ("assign", op, l, r) the same
 *   ("tern", c, x, y)     a, b, c
 *   ("cast", words, e)    words, a
 *   ("comma", items)      items
 *   ("addr", e)           a           ("deref", e) the same
 *   ("call", f, args)     a, items
 * The trees live for the process (parse_expr's cache). */
typedef struct RrExpr RrExpr;
struct RrExpr {
    uint8_t kind; /* RrExprKind */
    int64_t num;
    CalcSym s;
    const RrExpr *a, *b, *c;
    const RrExpr **items;
    size_t n;
    CalcSym *words;
    size_t nwords;
    const char *ta, *tb; /* && and ||: the source text of a and b; RX_IDX: tb, the index's (NULL in a tree built by the run) */
};
const char *routine_run_expr_kind_name(int kind); /* "num", "flt", ... */

/* parse_expr(text): RS_OK with *out, RS_UNKNOWN with the refusal (a fresh Unknown on every call), or RS_INTERNAL
 * ValueError where ct._number refuses a literal (`08`), which the Python does not cache. */
RrStatus routine_run_parse_expr(const char *text, const RrExpr **out);
/* _is_float_text(text). */
bool routine_run_is_float_text(const char *text);
/* _split_commas(text): the pieces at the commas outside brackets. */
StrList routine_run_split_commas(const char *text);

/* ---- RR2: hooks, machine methods, engine calls and run ---- */

#define ROUTINE_RUN_MAX_STEPS 400000
#define ROUTINE_RUN_MAX_DEPTH 40
#define ROUTINE_RUN_HIT_GUARDED (-127) /* _wrap(0x80 | 0x01, 8, True) */

typedef struct RrInertEntry {
    const char *name;
    const char *reason;
} RrInertEntry;
extern const RrInertEntry routine_run_core_inert[];
extern const size_t routine_run_n_core_inert;

/* Install a call into h->calls (allocates an RrCall owned by h; inner is kept and freed with h). */
void routine_run_hooks_set_call(RrHooks *h, const char *name, RrCallFn fn, const RrCall *inner);
void routine_run_install_core(RrHooks *h);
void routine_run_hooks_init(RrHooks *h, RrStage stage);
void routine_run_hooks_free(RrHooks *h);
void routine_run_set_hooks(RrHooks *h); /* NULL goes back to the default */
RrHooks *routine_run_hooks(void);       /* default RR_STAGE_FULL, made on first use */

/* Machine methods exported for FL and FX (Part 8). */
RrStatus routine_run_frame_jump(RrMachine *m, RrWork *w);
RrStatus routine_run_read(RrMachine *m, CalcVal obj, CalcSym name, CalcVal *out);
RrStatus routine_run_write(RrMachine *m, CalcVal obj, CalcSym name, CalcVal v);
RrStatus routine_run_ev_text(RrMachine *m, const char *text, CalcMap *vars, const CFunc *fn, CalcVal *out);
/* A store of v (an integer or a float, which C truncates) through element idx of a field view (routine_run_effects.c macros,
 * view->member of a struct view), and whether an index base is one. */
RrStatus routine_run_view_store(RrMachine *m, CalcVal view, CalcVal idx, CalcVal v);
bool routine_run_view_base(const RrExpr *base, CalcMap *vars);
RrStatus routine_run_key(RrMachine *m, const RrExpr *node, CalcMap *vars, const CFunc *fn, CalcVal *obj_out,
                         CalcSym *name_out);
CalcVal routine_run_cast(const CalcSym *words, size_t nwords, CalcVal v);
RrStatus routine_run_ev(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out);
RrStatus routine_run_bin(RrMachine *m, const RrExpr *n, CalcMap *vars, const CFunc *fn, CalcVal *out);
RrStatus routine_run_compound(RrMachine *m, CalcSym op, CalcVal a, CalcVal b, CalcVal *out);
RrStatus routine_run_skippable(const RrExpr *rhs);
RrStatus routine_run_call_named(RrMachine *m, CalcSym name, const CalcVal *args, size_t n, CalcVal *out);
RrStatus routine_run_call(RrMachine *m, RrWork *work, CalcSym name, const CalcVal *args, size_t n, CalcVal *out);

/* custom_sp_types(): pl_type values with bit 0x02 in cancel_rules[]. */
const IntVec *routine_run_custom_sp_types(void);
bool routine_run_is_custom_sp_type(int64_t pl_type);
/* Test override for custom_sp_types (active=false clears it). */
void routine_run_set_custom_sp_types_override(const int64_t *types, size_t n, bool active);

/* Explicit preview route: every step must enter the source-selected attack.
 * For steps after the starter, button is the chain_tbl column (LP, HP, LK, HK).
 * The model assumes guarded contact on each prerequisite, and a final whiff. */
typedef struct {
    int64_t group, anim, atck;
    unsigned button;
} RrComboStep;
typedef struct {
    const RrComboStep *steps;
    size_t n;
} RrComboRoute;

/* preview_jump_direction for an air special's preview (move_preview.c): a neutral jump from the round-start place, the
 * fight camera started as for a ground move, and the move's command on the jump's top frame
 * (rrf_preview_jump_to_peak). The value only rides on preview_jump_direction; nothing but move_preview.c sets it. */
#define RR_PREVIEW_JUMP_PEAK 3u

/* Options for routine_run_run. Initialize with routine_run_opts_default(). */
typedef struct RrRunOpts {
    bool has_level;
    int64_t level;
    int32_t limit; /* 600 by default */
    bool has_freeze;
    int64_t freeze;
    const StrMap *int_tables; /* NULL for None */
    int8_t airborne;          /* -1 None, 0 False, 1 True */
    bool has_facing;
    int64_t facing;
    const char *main; /* NULL for None */
    bool has_sp_type;
    int64_t sp_type;
    bool presses;
    bool has_act_st;
    int64_t act_st;
    const StrMap *file_defs; /* NULL for None */
    bool has_routine_2;
    int64_t routine_2;
    bool has_guard;
    int32_t guard_tick, guard_stop;
    /* Explicit, constant pl_sw_new input for a preview scenario. Other input reads retain their usual policy. */
    bool has_held_switch;
    uint16_t held_switch;
    bool preview; /* normal-speed whiff; captures omitted freeze ticks; omits reviewed cosmetic helpers */
    bool preview_jump; /* opt into the first airborne tick of a normal jump */
    unsigned preview_jump_direction; /* 0 neutral, 1 forward, 2 back, RR_PREVIEW_JUMP_PEAK */
    float preview_jump_min_height;
    bool preview_fresh_entry;
    bool preview_strike;
    unsigned preview_special_button; /* 1 punch, 2 kick */
    /* the tlocal field and value that the row's command's `_ck` routine sets for a player (gen_build's `command_versions`,
     * Special Weapon Change's item_sel); NULL for none */
    const char *preview_local_name;
    int64_t preview_local_value;
    unsigned preview_sakura_form; /* explicit Sakura form, 1 normal / 2 dark */
    bool preview_release_after_command;
    unsigned preview_range; /* explicit normal-entry range scenario */
    unsigned preview_wall_action;
    bool preview_corner_whiff;
    /* Preview only, for a move's shots: after the setup, a fighter with no pos.x is put at its round-start x
     * (pl_data_tbl.c:150-152) by its pl_dir; a grounded one also gets ground_y, pos.y, spd and acc 0 where the
     * run holds none. Nothing the run holds is overwritten. RrRoutineRun.start_anchor says what was done. */
    bool preview_anchor_start;
    /* Preview only: a dummy (RrDummy) stands preview_dummy_distance game units in front of the fighter's start x (its
     * pos.x after the setup and anchor, facing as its disp_dir or pl_dir), and the shots' attack boxes are tested against
     * it on every pass (routine_run_dummy.c). A shot that is hit is told so (hit_flag and the other fields src/hit.c
     * writes on an attacking work); nothing of the fighter is touched. Without it nothing changes. */
    bool preview_dummy;
    float preview_dummy_distance;
    bool preview_zangief_mecha;
    bool preview_drill_cmd;
    unsigned preview_giant; /* En'Ou's giant, scoped scenario (see routine_run_run) */
    float preview_wall_height; /* ground-relative height at first eligible LP wall contact */
    int64_t preview_wall_timer; /* remaining timer after first idle command tick */
    const FdPlDatCharData *preview_throw_opponent;
    const uint8_t *preview_throw_grips;
    unsigned preview_throw_button; /* 1 HP, 2 HK */
    int64_t preview_throw_no;
    const char *assist_init;
    int assist_personal;
    int64_t assist_sp_type;
    const char *preview_source_root; /* staged or real chrmove.c */
    const char *normal_init; /* preview-only: normal attack entry setup, once on the first tick */
    bool preview_normal_continuations;
    int64_t normal_stance, normal_pk, normal_type, normal_no, normal_lever;
    const RrComboRoute *preview_combo; /* borrowed for this run only */
    const struct RrCoilScenario *preview_coil; /* routine_run_coil.h; borrowed for this run only */
} RrRunOpts;
/* Character and button whose grounded catch/hold/release path was reviewed. */
bool routine_run_ground_throw_supported(int64_t char_id, unsigned button);
bool routine_run_air_throw_supported(int64_t char_id, unsigned button);
bool routine_run_command_throw_supported(int64_t char_id, unsigned button, int64_t no);
RrRunOpts routine_run_opts_default(void);

/* routine_run: RS_OK with *ok true and *out filled, or *ok false after logging Unknown to code_timing_unknown_log;
 * RS_INTERNAL when an uncaught built-in exception escapes. */
RrStatus routine_run_run(const StrMap *funcs, const StrMap *tables, const StrMap *consts, const FdPlDatCharData *data,
                         const char *entry, const RrRunOpts *opts, bool *ok, RrRoutineRun *out);

/* entry_covering and entry_for: interned routine name, or NULL for None. */
CalcSym routine_run_entry_covering(const StrMap *funcs, const StrList *groups, size_t ngroups);
CalcSym routine_run_entry_for(const StrMap *funcs, const char *const *setters, size_t nsetters);

/* timing_from_run (Part 9): false for None, true with *out filled otherwise.
 * hold_before_active, hold_after_active and has_hold are always false; projectile is false unless shot is true. */
typedef struct RrTimingPatch {
    bool shot;
    int64_t startup, active, active_hits, active_gaps, recovery, total, last_active_end, hit_tick, run_count;
} RrTimingPatch;
bool routine_run_timing_from_run(const RrRoutineRun *run, const FdPlDatCharData *data, bool is_attack, bool projectile,
                                 int64_t eff_start, RrTimingPatch *out);

int64_t routine_run_busy_from_run(const RrRoutineRun *run, int64_t freeze);

#endif
