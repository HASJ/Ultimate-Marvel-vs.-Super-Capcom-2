/*
 * training_measure_int.h  What the files of the measuring harness share (private to ports/port/training).
 *
 * training_measure.c (the passes and the observation), training_measure_input.c (the input tokens), training_measure_setup.c
 * (the setup tokens) and training_measure_io.c (the job and results files) all work on one run's state, TM_CTX: one struct in
 * place of the file-level variables the harness had in one file. The names of the job and results files, and the setup
 * tokens, are in training_measure_fmt.h.
 */

#ifndef MVC2_TRAINING_MEASURE_INT_H
#define MVC2_TRAINING_MEASURE_INT_H

#include <stdint.h>
#include <stdio.h>

#include "frame_meter.h"
#include "savestate.h"
#include "training.h"
#include "training_measure_fmt.h"

/* The room of a job's input and setup fields (TM_SETUP_FIELD: tm_parse_jobs refuses a longer one, JOBERR <id> field too long) and of a
   line of the job file (TM_LINE; a longer line is refused the same way). A recording's input is a long chain of tokens (20 `h:2:3:LK,w:12`
   pairs are 260 characters, a 30-press string with air dashes more) and its setup carries every p2at / onhit token. */
#define TM_FIELD TM_SETUP_FIELD
#define TM_LINE 8192
/* the move id: a name, not a chain of tokens, so a job takes 112 for it as it always did (a longer one is refused as well) */
#define TM_ID_FIELD 112
/* A setup the harness itself builds from a job's setup (tm_air_job's air:<n> token, the p2:8 of the air passes) has this much room
   past the longest setup the parser takes, so a derived job always fits and the buffers that copy a setup (TM_SETUP) lose no tail. */
#define TM_SETUP_EXTRA 32
#define TM_SETUP (TM_FIELD + TM_SETUP_EXTRA)
#define TM_KEYS 64 /* a p2at / onhit / p2pbgc key string (LP+HP, 2LK, none), cut by neither the buffer nor the %<n>[ scan set */
#define TM_TAIL_MAX 3600 /* the longest tail:<n> a probe takes; the other passes keep TM_PASS_FRAMES_HYPER */
#define TM_PASS_FRAMES 300
#define TM_PASS_FRAMES_BUSY 600
#define TM_PASS_FRAMES_HYPER (TM_PASS_FRAMES + TM_PASS_FRAMES_BUSY)
#define TM_ACCEPT_FRAMES 45
#define TM_CHARGE_FRAMES 50
#define TM_AIR_DY 4.0f      /* P1 is in the air when it is this far above P2, who stands on the floor (stage units) */
#define TM_P1_DY(p1, p2) (g_tm.air_dummy ? (p1)->y : (p1)->y - (p2)->y)
#define TM_HOVER_Y 8
#define TM_ACT_GUARD 18     /* N_GUARD: routine_2 3 is the advancing guard's push on the ground (src/pl_main.c act_guard_back) */
#define TM_ACT_AIR_GUARD 19 /* N_AIR_GUARD: routine_2 2 is the push in the air (act_air_guard_back) */
#define TM_ACT_GET_UP 17    /* N_GET_UP: getting up off the floor, or rolling up */
#define TM_ACT_DOWN 23      /* N_DOWN: lying on the floor, or knocked out */
#define TM_ACT_DAMAGE 32    /* N_DAMAGE: hit, in the damage routine (routine_1 3); a thrown fighter stays N_CAUGHT (31) in it */
#define TM_ACT_SUPER 29     /* N_SUPER (include/pl_def.h): every hyper's routine is entered through act_st_set(pl_w, N_SUPER) (src/pl_main.c:1573) */
#define TM_EARLY_DELAY 8    /* the proof pass of a box that was still on when P1 landed: the air attack pressed this many frames after the jump */
#define TM_P2AT_MAX 48

/* The range:near / range:far placement (training_measure_setup.c), also read by the passes. */
#define TM_RANGE_NONE 0
#define TM_RANGE_NEAR 1
#define TM_RANGE_FAR  2
#define TM_RANGE_FAR_GAP   188.5f /* a contact pass: just beyond the 186.67 limit (the walk goes 1.6 units a frame and stops at the first gap >= this; 188.5 ends at 190.1). A chained far normal is pressed a few frames after the light one, and the gap shrinks by then: at 186.9 it came out near */
#define TM_RANGE_NEAR_GAP  176.0f /* a whiff pass: just inside the limit, as far from P2 as the near variant can stand */


/* far = 1 is the whiff pass (the center placement, a 427 gap); TM_FAR_APART is the same with P1 then walked back to the widest gap
   the screen allows, for a move whose body reaches P2 from 427 (see tm_measure_job_passes) */
#define TM_FAR_APART 2
/* the widest gap a pass walks to: the screen keeps each fighter within 285 stage units of its center (src/pl_sub.c:1158,1167), so
   two fighters stand at most 570 apart, and one that outruns the camera is put into a dash (stage_end_l, src/pl_sub.c:1206), so the
   walk stops a little short of it */
#define TM_APART_GAP 540.0f

typedef struct TM_JOB {
    int  char_id;
    char move_id[TM_ID_FIELD];
    char sec[12];
    char input[TM_FIELD];
    char guard[12];
    char setup[TM_SETUP];
    char bad[96]; /* why the setup is refused (training_measure_setup_check): the job is not measured, its row has the status TM_STATUS_BAD_SETUP; "" when it is fine */
    const char* err; /* the job file's line for this job did not fit, or its setup or input has a token tm_f5_check / tm_input_check refuses ("field too long", "line too long" or the text in errmsg): JOBERR, the job is not run */
    char errmsg[192]; /* the text err points at for a refused token */
} TM_JOB;

/* Inputs timed to events, setup tokens on:<event>:<delay>:<chain> (P1's pad) and p2on:<event>:<delay>:<chain> (P2's), probe jobs only
   (training_measure_input.c: tm_on_parse, tm_on_detect, tm_on_play). */
#define TM_ON_MAX 16     /* chains in one setup (the seton: tokens count among them) */
#define TM_ON_TICKS 4096 /* ticks in one chain (a [HP] hold alone is 100) */
#define TM_REL_FWD  0x01000000u
#define TM_REL_BACK 0x02000000u
enum { TM_EV_HIT, TM_EV_GUARD, TM_EV_RELEASE, TM_EV_WAKE, TM_EV_LAND, TM_EV_FLASHEND, TM_EV_PREV, TM_EV_N };
/* setup tokens set:<tick>:<item>:<value>[:<len>] and seton:<event>:<delay>:<item>:<value>[:<len>], probe jobs only: a write into a
   field of a fighter (<item> as the field watch names it, <who>.<field> or the raw <who>.w+<hex>:<1|2|4>; the patch's
   MVC2_CS_WATCH_WRITE does it), made on probe tick <tick>, or <delay> ticks after the event, and again each tick for <len> ticks
   (0: to the pass's end). A seton: is a TM_ON of owner 2 that plays no pad: tm_on_detect fires it as it fires a chain. */
#define TM_SET_MAX 32
#define TM_SET_LEN_MAX 3600
typedef struct TM_SET {
    int  at, len;              /* the probe tick (set: only); the ticks written (0: to the pass's end) */
    char item[32], value[32];  /* as MVC2_TR_WRITE */
    char text[40];             /* the token's head, for the trace */
} TM_SET;
typedef struct TM_ON {
    int      owner;            /* 0: P1's pad, 1: P2's, 2: a seton: write (set) */
    TM_SET   set;              /* owner 2: what is written */
    int      ev, fighter, occ; /* the event; the side it is read on (0 P1, 1 P2; -1 for flashend and prev); the nth time it happens */
    int      delay;            /* ticks after the event the chain's first tick is played (0: the very next tick) */
    char     text[24];         /* the event as written (hit#2, land2, guard1), for the trace */
    int      n, first_nz, last_nz; /* the chain is n ticks; the first and the last with a key down (n = last_nz + 1) */
    int      fired, playing;
    int      ev_k, pos, wait;
    int      fin_k;            /* the trace tick (k) of the chain's last tick with a key down, -1 before: the event `prev` of the chain after it */
    uint32_t bits[TM_ON_TICKS];
} TM_ON;

typedef struct TM_RESULT {
    const char* status;
    int  st, act, hits, rec;
    char hit[16];
    char blk[16];
    char note[112];
    char air[16]; /* the outcome against an airborne P2 (tm_air_outcome): a reaction name, "-" when the move did not touch him, "" when not tried */
    char down[16]; /* the same against a P2 lying down (tm_down_outcome) */
} TM_RESULT;

typedef struct TM_TRACK {
    int      p1_attacked;
    int      control_reached;
    int      control_seen;   /* the control phase was seen on an earlier snapshot */
    int      p2_stun;
    int      p2_air_hit; /* P2 hung in the air (g_hover_held) on the tick before his first hit stun */
    int      p2_down_hit; /* P2 was hit while he lay (g_lie): the reaction he was in on the first tick after, + 1; 0 when nothing hit him there */
    int      p2_block;
    int      saw_air;
    int      saw_down;
    unsigned long long dm_mask;
    int      atck_first;
    int      chain_ok;   /* the attack number changed after the first one (a MP / MK came out) */
    int      chain_contact; /* the last attack-number segment with an attack box is a chained one (not the first press's) and touched P2
                               (hitstop in that segment): a hit or a block. The frame meter starts a new move at every attack-number
                               change, so its advantage is the last such segment's; a 3-hit chain (Silver Samurai's 5MP) whose last hit
                               whiffs on block reads a wrong advantage even though an earlier hit was blocked. */
    int      seg_no;        /* count of attack-number changes in this pass: the number of the segment P1 is in */
    int      seg_prev_ano;  /* atck_no on the previous attacking frame */
    int      box_seg;       /* seg_no of the last frame with an attack box (-1 = none yet) */
    int      idle_run;
    int      atk_frames;     /* frames P1 was attacking in this pass */
    int      first_box_idx;  /* the attack frame (1-based) of the first attack box, hitstop or not; 0 = none */
    int      first_box_st;   /* the first box's attack frame without the hitstop and super-freeze frames before it: its startup on the move's own clock */
    int      stop_frames;    /* attack frames spent in hitstop or a super freeze so far */
    int      first_box_hs;   /* the first attack box came out on a hitstop frame (the contact was on its first frame): the frame meter cannot see it */
    int      p1_hitstop;     /* P1 itself was in hitstop on an attacking frame: its own attack touched P2 (a shot that hits does not do this) */
    int      move_frames;    /* attacking frames outside hitstop and a super freeze (the move's own clock) */
    int      move_first_box; /* move_frames at the first attack box; 0 = none */
    int      move_last_box;  /* move_frames at the last attack box (a multi-part move: its last hit) */
    int      box_frames;     /* attacking frames with a box on them, outside hitstop and a freeze */
    int      anim_air;       /* the current animation (the last one that began) began in the air: P1 above P2, who stands on the floor */
    int      land_seen;      /* P1 reached N_LAND after that animation began (a landing before the animation began does not count) */
    int      land_air;       /* ...and that animation began in the air (a ground move that takes off, Web Swing, lands too, but it proves nothing about a box) */
    int      land_prev_atk;  /* ...from an attacking frame: the landing cut the attack off */
    int      land_prev_box;  /* ...from a frame with an attack box: the box lasted until the landing */
    int      prev_atk, prev_box;
    int      busy_frames;    /* frames P1 was not actionable from the first such frame (a move with no hitbox) */
    int      busy_started;
    int      busy_done;      /* P1 was actionable again after being busy */
    /* The chained move's own timeline. The frame meter skips hitstop frames, so a chained normal whose first attack box comes
       out on the frame the contact starts its hitstop (Felicia's 5MK) is never seen as active, and its startup reads as the
       light normal's. An animation change (anim_no) tells a chained normal apart from a later atck_no change inside one
       animation (Juggernaut's 2MP), so the chained move is the animation that follows the light normal's. */
    unsigned short anim_prev;    /* anim_no on the previous attacking frame */
    int      anim_seg;           /* count of animation changes while attacking: 0 = the first press's animation (the light normal) */
    int      light_box;          /* the first animation had an attack box */
    int      light_contact;      /* ...and a hitstop frame at or after it: the light normal touched P2 */
    int      cur_clock;          /* the current animation's own clock: attacking frames outside hitstop and a super freeze */
    int      cur_box;            /* its clock at its first attack box, counting a box on a hitstop frame as one past the clock; 0 = none */
    int      cur_contact;        /* a hitstop frame at or after that box */
    int      chain_box;          /* cur_box of the last animation after the first one that had a box */
    int      chain_anim_contact; /* ...and its contact */
    int      chain_air;          /* ...and that animation began in the air (anim_air) */
    int      air_job;            /* the job jumps first (air: / air_fwd:): a chained normal counts only if it began in the air */
    /* The range proof (range:near / range:far): the animation P1 played on its first attacking frame and how far P2 was then. */
    unsigned short anim_first;
    float    gap_first;          /* |P1.x - P2.x| on that frame, stage units */
    float    dy_first;           /* P1.y - P2.y on that frame */
    int      act_first;          /* P1's act_st on that frame (N_NML_ATCK for a normal, N_SPECIAL for a special: include/pl_def.h) */
    /* The chain's stop test (tm_chain_out) met a move that is not a normal attack: a special the second press started */
    int      chain_special;
    int      chain_special_act;  /* ...its act_st */
    unsigned short chain_special_anim; /* ...and its animation */
    int      saw_super;          /* P1 was in N_SUPER or a super freeze was on after the setup: the hyper the input asked for started */
} TM_TRACK;

/* The setup tokens sweep:, until:, untilwin: and sweepall (tm_sweep_parse), the passes of a sweep (tm_sweep_job) and the win test
   a pass makes each tick (tm_until_tick). A condition is `<item><op><value>`, the item in the field watch's syntax. */
enum { TM_OP_EQ, TM_OP_NE, TM_OP_GE, TM_OP_LE, TM_OP_GT, TM_OP_LT };
#define TM_COND_MAX 8       /* conditions joined by + in one until: */
#define TM_SWEEP_NAMES 2    /* sweep: tokens in one job */
#define TM_SWEEP_PASSES 1000
#define TM_SWEEP_NAME 16
typedef struct TM_COND {
    char   item[32]; /* as MVC2_TR_READ takes it (the watch's 31 characters) */
    int    op;
    double value;
} TM_COND;
typedef struct TM_SWEEP {
    int    n;                                /* sweep: tokens, 1 or 2; the first is the outer loop */
    char   name[TM_SWEEP_NAMES][TM_SWEEP_NAME];
    long   from[TM_SWEEP_NAMES], to[TM_SWEEP_NAMES], step[TM_SWEEP_NAMES], count[TM_SWEEP_NAMES];
    int    all;                              /* sweepall: every pass runs */
    int    ncond;
    TM_COND cond[TM_COND_MAX];
    int    ticks;                            /* the conditions hold on this many consecutive ticks (until:...:<ticks>, 1 by default) */
    int    win_from, win_to;                 /* untilwin:<from>:<to>: only these ticks of the pass count; 0, 0 for all of them */
    long   passes;
} TM_SWEEP;

/* rule:<n>:<v> and tropt:<name>:<v> (probe jobs): the number of rules (versus home rules, net_rule_set in src/pl_sw.c) and of the
   training-menu options the harness names (tm_tropt_names in training_measure_setup.c) */
#define TM_RULES 16
#define TM_TROPTS 4

/* The states kept after a reset (tm_reset_fight, training_measure_setup.c): the key and the save. */
#define TM_RESETS 8 /* kept at once, the least recently used goes first (the process is 32-bit) */
typedef struct TM_RESET {
    SAVESTATE* st;               /* NULL: the entry is free */
    int        place, swap, gauge, turbo;
    int        auto_gauge;       /* g_tm.auto_gauge as the reset left it */
    unsigned   used;             /* g_tm.reset_clock of its last use */
} TM_RESET;

/* ---- per-run state ---- */
typedef struct TM_CTX {
    int air_dummy; /* tm_air_dummy_chain is running (2: its second try, where the chained normal need not touch P2): P2 is held up in the air, so "P1 is in the air" is its own height above the floor, not its height above P2 */
    /* The pass of the outcome against an airborne opponent (tm_air_outcome): P2 jumps (the setup token p2:8) and is held this
       far above the floor (MVC2_CS_HOLD_AIR, after every tick) until something hits him. Low enough that an attack that reaches a
       standing P2's body reaches him, high enough that he is in the air for the game (STANCE_AIR, in his jump). */
    int hover;      /* the height P2 is held at; 0 when the pass holds no one */
    int hover_held; /* the last tick's hold took: P2 hangs in the air */
    int hover_done; /* P2 was hit or caught in this pass: no more holding, the reaction runs free */
    /* The pass of the outcome against an opponent lying down (tm_down_outcome): P2 is laid down (MVC2_CS_LIE_DOWN, after every tick)
       in the lying step of a knockdown, where a hit still reaches him, until something takes him out of it. */
    int lie;      /* the pass lays P2 down */
    int lie_held; /* the last tick's call found him lying untouched */
    int lie_done; /* something took him out of it in this pass: no more laying down */
    const MVC2_TRAINING_API* api;
    MVC2_TRAINING_SNAPSHOT   snap;
    MVC2_TR_DUMMY_INFO       di;
    FM_STATE                 fm;
    int                      have_snap;
    int                      p1_wn, p2_wn;
    int                      boot_ok;
    int                      trace; /* the job being measured is traced: one line per frame (see tm_trace_job) */
    int                      trace_want; /* MVC2_MEASURE_TRACE is set */
    FILE*                    trace_f;    /* MVC2_MEASURE_TRACE=<path>: the trace goes to that file (appended) instead of stderr, which
                                                     measure_movelists (tools/c/lib/measure.c) keeps only the last line of */
    const char*              trace_jobs; /* MVC2_MEASURE_JOB=<id>[,<id>...]: trace only the jobs whose move id contains one of these */
    int                      control_phase;
    int                      control_entry; /* control_entry: the phase's handler reads input on its entry tick */
    int                      control_r2; /* P1's routine_2 on the last snapshot, for the trace */
    TM_TRACK tr;
    int      in_input; /* tm_run_input is still feeding tokens: a short busy run between two of them is not the move */

    /* MVC2_MEASURE_SHOT=n[,limit]: a measurement draws no frames (rd_discard), so a picture of a special move needs this. During the
       first special P1 performs in each job, every nth tick is drawn: with MVC2_SHOT=1,2,3,... those frames are shot_1.bmp, shot_2.bmp
       and so on, in order (the count of frames drawn, not of ticks); at most `limit` (default 40) in the whole run. The trace says which
       tick each one is. */
    int shot_every;    /* n; 0 off */
    int shot_limit;    /* the environment's limit, for the whole run */
    int shot_env_every; /* the environment's n */
    int shot_cap;       /* the job stops drawing when shot_count reaches this: the run's limit, or the job's own on top of the count it began at */
    int shot_start;     /* the first tick of the every-nth ticks drawn (a shot: token: its start tick, 1 by default); 0 for the environment's shots, which draw a probe's first tick and then every nth from its second, a special's first and then every nth */
    const char* shot_job; /* the move id of the job, for the SHOT lines */
    int shot_count;    /* frames drawn so far */
    int shot_next;     /* the coming tick is drawn */
    int shot_in;       /* P1 was in a special on the last tick */
    int shot_exec;     /* the specials seen in this job */
    int shot_k;        /* ticks into the current special */
    int probe_k;  /* a throw probe (tm_run_probe) is running: the ticks since its input began; every nth is drawn, special or not */
    int pass_k;   /* a measuring pass (tm_run_pass) is running its ticks: the ticks it has run since the setup, 0 on the first, -1 outside a pass; the trace's k outside a probe (tm_trace_k) */
    uint32_t p2_bits; /* P2 holds these keys (setup token p2:<digit>, see tm_reset_and_setup); on top of what the scripted dummy presses */
    int p2tag_at; /* probe token p2tag:<n>:<len>: P2 presses the counter tag (back + LP+LK, the buttons every other tick) from n ticks after it is first caught or hit, for len ticks; -1 when off */
    int p2tag_len;
    int p2tag_k; /* the ticks since P2 was first caught or hit in the pass, -1 before */
    int p2mash_at; /* probe token p2mash:<n>:<len>: P2 mashes (all six buttons every other tick, down tapped every fourth) from n ticks after it is first caught or hit, for len ticks; -1 when off */
    int p2mash_len;
    int pbgc_delay; /* probe token p2pbgc:<delay>:<len>:<keys>: P2's pad is nothing from the tick after its advancing guard push
                                     is first seen (back let go, so the push's end does not guard again) until delay ticks after the push
                                     ends, then keys for len ticks; -1 when off */
    int pbgc_len;
    uint32_t pbgc_keys;
    int pbgc_k;    /* the ticks since P2's push ended, -1 before */
    int pbgc_push;      /* P2 was in its push on the last snapshot */
    /* probe token p2at:<tick>:<keys>:<len>, any number of them: P2 holds keys from probe tick <tick> (counted from the job's input,
       as probe_k) for <len> ticks. <keys> is a direction digit (1..9, forward toward P1, read each tick), buttons as in an input
       (LP, PP, LP+HP, A1), or a digit then buttons (2LK); several tokens give a motion (p2at:40:2:2,p2at:42:3:2,p2at:44:6PP:3). The
       tokens take P2's pad from the dummy for the whole pass. Made for the recordings of docs/known-bugs (a victim's own move). */
    struct {
        int at, len, dir;
        uint32_t btn;
    } p2at[TM_P2AT_MAX];
    int p2at_n;
    int dash_at;  /* setup token dash_at:N: P1 presses the dash button (HOST_DASH) so that the game reads it while P1's special is on its frame N (the frame the pose shows); 0 for none */
    int dash_cnt; /* the ticks P1's special (act_st 21) has been seen on since the setup: tick 1 is the one the move starts in */
    int dash_wait; /* setup token dash_again:K: ticks left until a second press, K after the first (the first one clears dash_at) */
    int dash_gap;
    int chain_tight; /* the chain retry: a ground job's fighters pressed together (tm_close_in) and the second press made in hitstop */
    int air_close;   /* an air chain's contact pass starts from the pushed-together stand (tm_run_chain_contact_pass); air_close_used: it was the one that touched */
    int air_close_used;
    int air_low;     /* a contact pass of this job touched P2 only from the late, low jumps of tm_run_contact_pass (note token air_low) */
    int air_act;     /* an air job: the act_st its own jump attacked in (the whiff pass), which a contact pass must match; -1 = not known */
    int not_air;     /* a contact pass of this job put aside a contact made by an attack that was not the air move (tm_air_attack): one it would have taken, or one its result would have shown (note token not_air) */
    int mash_waits;  /* the presses of this job that tm_chain_press held back from a mash special (see tm_mash) */
    int auto_gauge; /* the training option "auto gauge" as tm_boot left it (on); a job with the setup token gauge_off turns it off for itself */

    /* Idle frames before the input. The training reset pins Sys->game_timer0 to 0, and the game's processing order (pl_team.c)
       follows its parity, so a move whose first hit lands only at marginal range connects or whiffs by the parity of the frame
       it is pressed on. One idle frame flips it. */
    int lead_ticks;

    /* The field watch (MVC2_MEASURE_WATCH=<who>.<field>,...): the list is parsed by the patch (src/dc/training_api.c tr_watch_set, which
       owns the table of the player work's fields), so the harness hands it over as text. The patch may be loaded again at a character's
       boot, so the list is handed over at the start of every job; a bad item is reported once per run, as a WATCHERR line in the results
       file and in mvc2.log, and the good ones still print. */
    const char* watch_spec;   /* MVC2_MEASURE_WATCH, NULL or empty when no watch is asked for */
    int         watch_on;     /* the patch took at least one item of the list for the job being measured */
    int         watch_errs_done; /* the list's errors are reported */
    FILE*       out_f;        /* the results file (--measure-out), for the WATCHERR, EFERR, F5ERR and INPUTERR lines */
    /* The effect trace (MVC2_MEASURE_EF=<ef_no hex>,...|all): like the watch, the list is parsed by the patch (src/dc/training_api.c
       tr_ef_set), which reads the game's pool; an item that is not an ef_no is an EFERR line once per run. */
    const char* ef_spec;      /* MVC2_MEASURE_EF, NULL or empty when no effect trace is asked for */
    int         ef_on;        /* the patch took at least one item of the list for the job being measured */
    int         ef_errs_done; /* the list's errors are reported */
    int         wf_poll;      /* MVC2_WORK_TRACE is set: the patch keeps the work allocation failures, which a tick prints as WORKFAIL */

    /* probe token onhit:<keys>:<delay>: P1 presses keys (buttons, a direction digit then buttons, A1, TAG1 ...) on the tick <delay> ticks
       after P2 is first seen hit or caught in the pass (tick 0: the first tick after the frame that put P2 in the state), for 3 ticks */
    int      onhit_at;        /* <delay>; -1 when off */
    int      onhit_dir;
    uint32_t onhit_btn;
    int      onhit_k;         /* the ticks since P2 was first seen hit or caught, -1 before */

    /* on: / p2on: chains (training_measure_input.c) */
    TM_ON    on[TM_ON_MAX];
    int      on_n;
    TM_SET   set[TM_SET_MAX]; /* the set: tokens of the job being measured */
    int      set_n;
    int      on_due[TM_ON_MAX];  /* the seton: writes tm_on_play has due on this tick (an index into on), with whether it is the first and the last */
    int      on_due_first[TM_ON_MAX], on_due_last[TM_ON_MAX];
    int      on_due_n;
    int      set_err_done;    /* a write the game refused is reported once for the job (SETERR) */
    const char* set_job;      /* the move id of the job being measured, for the SETERR line */
    int      on_bypass;       /* a p2on chain took P2's pad from the dummy on this tick (set_dummy_bypass), given back after it */
    int      on_cnt[TM_EV_N][2]; /* how often each event has happened, per side, since the pass's first tick */
    struct {
        int   init;
        int   r1[2], act[2], cc[2], down[2], hy;
        int   rel_pend[2];    /* the fighter left PL_CAUGHT into a fresh hit on the last snapshot: a release only if he is not caught again */
        float y[2];
    } on_prev;                /* what the last detection saw, for the edges */
    uint32_t* rec;            /* tm_on_expand is running: tm_tick appends the pad to this instead of running a frame */
    int       rec_n, rec_over;
    uint32_t  rec_buf[TM_ON_TICKS];

    int buttons_bad; /* tm_buttons met a character that is not a button name */
    int fill_held;   /* the pass took works from the pool (fillworks:), to give back at its end */

    SAVESTATE* clean; /* the game's whole state as tm_boot left it, before the run's first reset: every job starts from it (tm_job_clean) */
    TM_RESET resets[TM_RESETS]; /* the states after a reset from `clean`, one for each kind of reset the run has met since the boot */
    unsigned reset_clock;
    int      reset_full;     /* MVC2_MEASURE_FULL_RESET: every reset is the game's own restart */
    int      turbo;          /* the game's turbo bypass is on (tm_tick sets it; the state kept at the boot has it off): training_host_frame reseeds on a reset only then */
    unsigned long n_cached, n_filled, n_full, f_reset, f_tick; /* for the log: the resets by the way they went, the frames of the restarts and of the ticks */
    int sweep_quiet;  /* a sweep's search pass is running (tm_sweep_job): no trace and no shots, only the win test */
    const TM_SWEEP* until_sw; /* the sweep whose until: conditions tm_until_tick tests; NULL when no job is a sweep */
    int until_run;    /* the ticks in a row all the conditions have held, up to this one */
    int until_run_k;  /* the trace tick (k) the run began on */
    int until_win_k;  /* the first tick of the run that reached the sweep's ticks; 0 while there is none in this pass */
    int rule_held[TM_RULES]; /* the pass wrote rule n (rule:): its value before, in rule_old, to put back (tm_rule_restore) */
    int rule_old[TM_RULES];
    int tropt_held[TM_TROPTS];
    int tropt_old[TM_TROPTS];
    char chain_why[96]; /* the reason of the last token refused while an on: / p2on: chain was expanded (tm_on_expand adds it to its error) */
} TM_CTX;

/* The values that are not zero when a run starts. */
#define TM_CTX_INIT                                                                                                        \
    {                                                                                                                      \
        .control_phase = -1, .control_r2 = -1, .shot_limit = 40, .probe_k = -1, .pass_k = -1, .p2tag_at = -1,              \
        .p2tag_k = -1, .p2mash_at = -1, .pbgc_delay = -1, .pbgc_k = -1, .auto_gauge = 1, .onhit_at = -1, .onhit_k = -1,    \
        .shot_job = "", .set_job = "",                                                                                     \
    }

extern TM_CTX g_tm;

/* ---- training_measure.c ---- */
void tm_log_fail(const char* what, const char* why); /* a FAIL line in the log and on stderr */
void tm_tick(uint32_t p1_bits); /* one frame: the pad bits of P1, then the observation */
FILE* tm_trace_out(void);       /* where the trace goes: MVC2_MEASURE_TRACE=<path>, else stderr */
void tm_traces_arm(int drain);  /* hands the patch the watch and the effect trace (a state load drops them); drain: empties its list of failed work allocations */
void tm_close_in(void);         /* P1 walks forward until the two fighters are pushed together */
int tm_job_is_air(const TM_JOB* job);

/* ---- training_measure_input.c ---- */
uint32_t tm_dir_bits(int digit); /* the pad bits of a direction digit 1..9, as P1 faces */
void tm_hold(int digit, uint32_t btn, int frames);
uint32_t tm_buttons(const char* s, int hyper, int* chain);
void tm_run_input(const char* input, int hyper, int charge_in_setup);
int tm_input_check(const char* input, char* err, size_t errsize); /* 1 when every h: token of a job's input is well formed and none is a setup token; else 0 with the reason */
int tm_on_parse(const char* tok, TM_ON* c, char* err, size_t errsize); /* one on: / p2on: token; fills *c when it is not NULL */
void tm_on_detect(void);                                       /* the events of the chains, on the snapshot the last tick left */
void tm_on_play(uint32_t* p1, uint32_t* p2, int* p2_on);       /* one tick of every chain that has fired */
int tm_on_live(int f);                                         /* the pass must go on: a chain is playing or still waits for its event */
int tm_set_parse(const char* tok, TM_SET* s, TM_ON* c, char* err, size_t errsize); /* one set: / seton: token; for a seton: also *c when it is not NULL */
void tm_set_apply(void);                                       /* the set: / seton: writes of this tick, just before the game runs it */

/* ---- training_measure_setup.c ---- */
int tm_setup_has(const char* setup, const char* key);           /* whether the setup holds the token whole */
int tm_setup_int(const char* setup, const char* key, int dflt); /* the number after a value token, dflt when it is not there */
int tm_range_tag(const char* setup);                            /* TM_RANGE_NONE, TM_RANGE_NEAR or TM_RANGE_FAR */
int tm_range_expect(const TM_JOB* job);                         /* the animation a range tag must produce; -1 when none */
void tm_resets_drop(void);                                      /* frees the states kept after the resets (a boot, the run's end) */
int tm_reset_and_setup(const TM_JOB* job, int far);             /* the reset and the job's setup; 0 when the fight did not start */
void tm_f5_err(const TM_JOB* job, const char* what);            /* an F5ERR line (trace, results file, mvc2.log) */
int tm_f5_int(const char* s, long lo, long hi, long* out);      /* the whole of s as a whole number lo..hi */
int tm_f5_check(const char* setup, char* err, size_t errsize);  /* 1 when every probe-state token of the setup is well formed; else 0 with the reason */
void tm_probe_state_apply(const TM_JOB* job, int* noheal);      /* the probe tokens that set the game's state at the pass's start */

void tm_set_check_job(TM_JOB* job);                             /* asks the patch whether the items and values of the job's set: / seton: / rule: / tropt: tokens are good; a refusal is job->err */
int tm_has_patch_tokens(const char* setup);                     /* the setup may hold a token only the patch can judge (tm_set_check_job) */
void tm_rule_restore(void);                                     /* the pass's end: the rules and options rule: / tropt: wrote, back to what the game held before */

/* The sweep tokens (training_measure_setup.c); the passes themselves are run by tm_sweep_job in training_measure.c. */
int tm_job_is_sweep(const TM_JOB* job);
int tm_sweep_parse(const char* setup, TM_SWEEP* sw, char* err, size_t errsize); /* 1 when well formed and complete, else 0 with the reason */
void tm_sweep_values(const TM_SWEEP* sw, long p, long v[TM_SWEEP_NAMES]);       /* the values of pass p (the first name is the outer loop) */
void tm_sweep_text(const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], char sep, char* dst, size_t cap); /* "S=5" or "S=5 T=8" */
int tm_sweep_expand(const TM_JOB* base, const TM_SWEEP* sw, const long v[TM_SWEEP_NAMES], int used[TM_SWEEP_NAMES], TM_JOB* out, char* why, size_t whysize); /* the job of one pass */
int tm_sweep_validate(TM_JOB* job);                             /* the job file's checks of a job that holds a sweep: 1 when good, else 0 with job->errmsg */
void tm_sweep_check_job(TM_JOB* job);                           /* what only the patch can judge: the until: items and the passes' set: items; a refusal is job->err */

/* ---- training_measure_io.c ---- */
int tm_parse_jobs(const char* path, TM_JOB** out_jobs, int* out_n); /* 0 when the file cannot be read; a job whose setup holds an unknown token has `bad` set, one that does not fit or has a malformed token `err` */
void tm_write_result(FILE* out, const TM_JOB* job, const TM_RESULT* r);

#endif
