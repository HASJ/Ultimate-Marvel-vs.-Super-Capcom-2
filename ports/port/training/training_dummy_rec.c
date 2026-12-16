/*
 * training_dummy_rec.c  Part 4 Milestone 3: dummy recordings, facing-normalized playback, triggers with frame-1
 * reversal pre-buffering, and .mvc2d export / import.
 *
 * Frame timing (verified against main_sdl.c, pl_main.c and pl_com.c):
 *  - main_sdl runs read_input, training_filter_input, then training_dummy_tick (the snapshot and dummy info of the end
 *    of the previous frame) and training_dummy_apply_p2_input, which calls this hook, and only then runs
 *    the frame. A bit this hook writes is read by pl_sw_set in that same frame: zero lag.
 *  - A snapshot with stun_remain == 0 is the frame whose input can start a move: pl_move_fight reads the pad
 *    (pl_sw_set), runs the command checks (pl_wait_com_ck: the motion and charge readers of com_nml_ck advance on
 *    every frame, in hit stop and in stun too), then the act. A special starts when its button edge arrives on a
 *    frame where sp_ok_ck passes, with the motion finished at most 15 frames before. So a reversal whose first
 *    button press is `act` frames into the recording is started when stun_remain <= act: its directions are then
 *    read during the tail of the stun, and the press falls on the first actionable frame.
 *  - stun_remain is an estimate (tr_dummy_stun_remain): exact for blockstun, standing hitstun and knockdown, -1 when
 *    unknown (air juggle, tech states). With -1 a trigger falls back to the first frame the dummy is actionable.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define TDREC_MKDIR(p) _mkdir(p)
#else
#include <sys/stat.h>
#define TDREC_MKDIR(p) mkdir((p), 0755)
#endif

#include "training_dummy_rec.h"
#include "training_dummy.h"
#include "training.h"
#include "net_session.h"
#include "naomi_host.h"
#include "naomi_input.h"
#include "replay.h"

/* act_st / routine_1 values the dummy's classes use (include/pl_def.h) */
#define TDR_PL_NORM        0
#define TDR_N_AIR_RECOVER  15
#define TDR_N_GET_UP       17
#define TDR_N_GUARD        18
#define TDR_N_AIR_GUARD    19
#define TDR_N_DOWN         23

#define TDR_LR_MASK     ((uint32_t)(JVS_LEFT | JVS_RIGHT))
#define TDR_BUTTON_MASK ((uint32_t)(JVS_B1 | JVS_B2 | JVS_B3 | JVS_B4 | JVS_B5 | JVS_B6))
/* what a recording keeps: no Start or Service, no unknown bits */
#define TDR_INPUT_MASK  ((uint32_t)(JVS_UP | JVS_DOWN | JVS_LEFT | JVS_RIGHT | TDR_BUTTON_MASK | HOST_DASH | HOST_SJUMP))
/* a frame that does something once the dummy can act: a button, a dash or a super jump */
#define TDR_ACTION_MASK ((uint32_t)(TDR_BUTTON_MASK | HOST_DASH | HOST_SJUMP))
#define TDR_PENDING_MAX_AGE 900

#define TDR_FILE_MAGIC   "MVC2DREC"
#define TDR_FILE_VERSION 1u
#define TDR_FILE_HEAD    16u    /* magic 8, version 4, count 4 */

TDRecConfig tdrec_cfg;

static uint32_t tdrec_data[TDREC_SLOTS][TDREC_MAX_FRAMES];
static int tdrec_len[TDREC_SLOTS];
static int tdrec_inited;

typedef struct TDRecRuntime {
    int state;
    int rec_slot;
    int play_slot;
    int play_start;
    int play_len;
    int play_pos;
    int play_loop;      /* repeat (re-picking the slot) until stopped */

    /* trigger */
    int pending;        /* armed on a stun, the reversal not started yet */
    int pending_age;
    int lockout;        /* fired for the stun the dummy is still in: waits for it to leave every stun */
    int pend_slot;
    int pend_start;
    int pend_len;
    int pend_lead;      /* frames before the end of the stun the playback starts at */
    uint32_t rng;
} TDRecRuntime;

static TDRecRuntime rt;

static const char* const tdr_opt_names[TDREC_OPT_COUNT] = { "REC SLOT", "PLAY MODE", "TIMING", "TRIGGER" };
static const char* const tdr_opt_cfg_keys[TDREC_OPT_COUNT] = { "td_rec_slot", "td_rec_mode", "td_rec_timing", "td_rec_trigger" };
static const char* const tdr_slot_labels[TDREC_SLOTS] = {
    "SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4", "SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8"
};
static const char* const tdr_slot_cfg[TDREC_SLOTS] = { "1", "2", "3", "4", "5", "6", "7", "8" };
static const char* const tdr_mode_labels[TDREC_MODE_COUNT] = { "ONCE", "LOOP", "RANDOM", "WEIGHTED" };
static const char* const tdr_mode_cfg[TDREC_MODE_COUNT] = { "once", "loop", "random", "weighted" };
static const char* const tdr_timing_labels[TDREC_TIMING_COUNT] = { "AS RECORDED", "INSTANT" };
static const char* const tdr_timing_cfg[TDREC_TIMING_COUNT] = { "as_recorded", "instant" };
static const char* const tdr_trig_labels[TDREC_TRIG_COUNT] = { "MANUAL", "ON BLOCK", "ON HIT", "ON WAKEUP", "ON TECH" };
static const char* const tdr_trig_cfg[TDREC_TRIG_COUNT] = { "manual", "on_block", "on_hit", "on_wakeup", "on_tech" };
#define TDR_KEY_WEIGHTS "td_rec_weights"

static int isolated_session(void) {
    return replay_session_is_active() || netplay_session_active();
}

static int valid_slot(int slot) {
    return slot >= 0 && slot < TDREC_SLOTS;
}

static uint32_t flip_lr(uint32_t bits) {
    uint32_t out = bits & ~TDR_LR_MASK;
    if (bits & JVS_LEFT) {
        out |= JVS_RIGHT;
    }
    if (bits & JVS_RIGHT) {
        out |= JVS_LEFT;
    }
    return out;
}

static uint32_t next_rand(uint32_t hint) {
    if (rt.rng == 0u) {
        rt.rng = 0x44524543u ^ (hint * 2654435761u + 40503u);
        if (rt.rng == 0u) {
            rt.rng = 0x44524543u;
        }
    }
    rt.rng ^= rt.rng << 13;
    rt.rng ^= rt.rng >> 17;
    rt.rng ^= rt.rng << 5;
    return rt.rng;
}

/* ---- config ---- */

static int* opt_ptr(TDRecOpt opt) {
    switch (opt) {
    case TDREC_OPT_SLOT:    return &tdrec_cfg.active_slot;
    case TDREC_OPT_MODE:    return &tdrec_cfg.game_status;
    case TDREC_OPT_TIMING:  return &tdrec_cfg.timing;
    case TDREC_OPT_TRIGGER: return &tdrec_cfg.trigger;
    default:                return NULL;
    }
}

static const char* const* opt_label_table(TDRecOpt opt, int* out_count) {
    switch (opt) {
    case TDREC_OPT_SLOT:    *out_count = TDREC_SLOTS;        return tdr_slot_labels;
    case TDREC_OPT_MODE:    *out_count = TDREC_MODE_COUNT;   return tdr_mode_labels;
    case TDREC_OPT_TIMING:  *out_count = TDREC_TIMING_COUNT; return tdr_timing_labels;
    case TDREC_OPT_TRIGGER: *out_count = TDREC_TRIG_COUNT;   return tdr_trig_labels;
    default:                *out_count = 0;                  return NULL;
    }
}

static const char* const* opt_cfg_table(TDRecOpt opt, int* out_count) {
    switch (opt) {
    case TDREC_OPT_SLOT:    *out_count = TDREC_SLOTS;        return tdr_slot_cfg;
    case TDREC_OPT_MODE:    *out_count = TDREC_MODE_COUNT;   return tdr_mode_cfg;
    case TDREC_OPT_TIMING:  *out_count = TDREC_TIMING_COUNT; return tdr_timing_cfg;
    case TDREC_OPT_TRIGGER: *out_count = TDREC_TRIG_COUNT;   return tdr_trig_cfg;
    default:                *out_count = 0;                  return NULL;
    }
}

static int clamp_opt(TDRecOpt opt, int val) {
    int count = training_dummy_rec_opt_count(opt);
    if (count <= 0 || val < 0 || val >= count) {
        return 0;
    }
    return val;
}

static int parse_opt_cfg(TDRecOpt opt, const char* s) {
    int count = 0, i;
    const char* const* tbl = opt_cfg_table(opt, &count);
    if (s == NULL || s[0] == 0 || tbl == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (strcmp(s, tbl[i]) == 0) {
            return i;
        }
    }
    return 0;
}

static void persist_opt(TDRecOpt opt, int val) {
    int count = 0;
    const char* const* tbl = opt_cfg_table(opt, &count);
    if (!training_dummy_persist_enabled() || tbl == NULL || val < 0 || val >= count) {
        return;
    }
    config_set(tdr_opt_cfg_keys[opt], tbl[val]);
}

static void persist_weights(void) {
    char buf[TDREC_SLOTS * 3 + 1];
    int i, n = 0;
    if (!training_dummy_persist_enabled()) {
        return;
    }
    for (i = 0; i < TDREC_SLOTS; i++) {
        n += snprintf(buf + n, sizeof buf - (size_t)n, i == 0 ? "%d" : ",%d", tdrec_cfg.slot_weight[i]);
    }
    config_set(TDR_KEY_WEIGHTS, buf);
}

static void load_weights(const char* s) {
    int i;
    if (s == NULL || s[0] == 0) {
        return;
    }
    for (i = 0; i < TDREC_SLOTS && *s != 0; i++) {
        char* end = NULL;
        long v = strtol(s, &end, 10);
        if (end == s) {
            break;
        }
        tdrec_cfg.slot_weight[i] = v < 0 ? 0 : (v > TDREC_MAX_WEIGHT ? TDREC_MAX_WEIGHT : (int)v);
        s = (*end == ',') ? end + 1 : end;
    }
}

static void set_defaults(void) {
    int i;
    memset(&tdrec_cfg, 0, sizeof tdrec_cfg);
    for (i = 0; i < TDREC_SLOTS; i++) {
        tdrec_cfg.slot_weight[i] = 1;
    }
}

int training_dummy_rec_get_opt(TDRecOpt opt) {
    int* p = opt_ptr(opt);
    return p != NULL ? *p : 0;
}

void training_dummy_rec_set_opt(TDRecOpt opt, int val) {
    int* p = opt_ptr(opt);
    int clamped;
    if (p == NULL) {
        return;
    }
    clamped = clamp_opt(opt, val);
    *p = clamped;
    if (opt == TDREC_OPT_TRIGGER || opt == TDREC_OPT_SLOT || opt == TDREC_OPT_TIMING || opt == TDREC_OPT_MODE) {
        rt.pending = 0;     /* a pending reversal was armed under the old rules */
    }
    persist_opt(opt, clamped);
}

void training_dummy_rec_cycle_opt(TDRecOpt opt, int delta) {
    int count = training_dummy_rec_opt_count(opt);
    int cur;
    if (count <= 0) {
        return;
    }
    cur = training_dummy_rec_get_opt(opt);
    cur = ((cur + delta) % count + count) % count;
    training_dummy_rec_set_opt(opt, cur);
}

int training_dummy_rec_opt_count(TDRecOpt opt) {
    int count = 0;
    (void)opt_label_table(opt, &count);
    return count;
}

const char* training_dummy_rec_opt_name(TDRecOpt opt) {
    if (opt < 0 || opt >= TDREC_OPT_COUNT) {
        return "";
    }
    return tdr_opt_names[opt];
}

const char* training_dummy_rec_opt_value_label(TDRecOpt opt, int val) {
    int count = 0;
    const char* const* tbl = opt_label_table(opt, &count);
    if (tbl == NULL || val < 0 || val >= count) {
        return "";
    }
    return tbl[val];
}

int training_dummy_rec_get_weight(int slot) {
    return valid_slot(slot) ? tdrec_cfg.slot_weight[slot] : 0;
}

void training_dummy_rec_set_weight(int slot, int weight) {
    if (!valid_slot(slot)) {
        return;
    }
    if (weight < 0) {
        weight = 0;
    }
    if (weight > TDREC_MAX_WEIGHT) {
        weight = TDREC_MAX_WEIGHT;
    }
    tdrec_cfg.slot_weight[slot] = weight;
    persist_weights();
}

void training_dummy_rec_cycle_weight(int slot, int delta) {
    int n = TDREC_MAX_WEIGHT + 1;
    if (!valid_slot(slot)) {
        return;
    }
    training_dummy_rec_set_weight(slot, ((tdrec_cfg.slot_weight[slot] + delta) % n + n) % n);
}

const char* training_dummy_rec_slot_label(int slot) {
    return valid_slot(slot) ? tdr_slot_labels[slot] : "";
}

/* ---- slots ---- */

int training_dummy_rec_slot_frames(int slot) {
    return valid_slot(slot) ? tdrec_len[slot] : 0;
}

int training_dummy_rec_slot_empty(int slot) {
    return training_dummy_rec_slot_frames(slot) <= 0;
}

void training_dummy_rec_slot_clear(int slot) {
    if (!valid_slot(slot)) {
        return;
    }
    if ((rt.state == TDREC_RECORDING && rt.rec_slot == slot) || (rt.state == TDREC_PLAYING && rt.play_slot == slot)) {
        training_dummy_rec_stop();
    }
    rt.pending = 0;
    tdrec_len[slot] = 0;
}

uint32_t training_dummy_rec_slot_frame(int slot, int index) {
    if (!valid_slot(slot) || index < 0 || index >= tdrec_len[slot]) {
        return 0u;
    }
    return tdrec_data[slot][index];
}

int training_dummy_rec_slot_set(int slot, const uint32_t* frames, int count) {
    int i;
    if (!valid_slot(slot) || count < 0 || count > TDREC_MAX_FRAMES || (count > 0 && frames == NULL)) {
        return 0;
    }
    training_dummy_rec_slot_clear(slot);
    for (i = 0; i < count; i++) {
        tdrec_data[slot][i] = frames[i] & TDR_INPUT_MASK;
    }
    tdrec_len[slot] = count;
    return 1;
}

/* ---- playback plan ---- */

/* where a slot's pass starts and how long it is by the timing option, and the index (from the start) of its first
   frame that presses a button, dashes or super jumps (0 when none: a plain direction sequence starts at once) */
static int plan_slot(int slot, int* out_start, int* out_len, int* out_act) {
    int n, s = 0, i;
    if (!valid_slot(slot)) {
        return 0;
    }
    n = tdrec_len[slot];
    if (n <= 0) {
        return 0;
    }
    if (tdrec_cfg.timing == TDREC_TIMING_INSTANT) {
        while (s < n && tdrec_data[slot][s] == 0u) {
            s++;
        }
        if (s >= n) {
            return 0;       /* all neutral: nothing to play */
        }
    }
    *out_start = s;
    *out_len = n - s;
    *out_act = 0;
    for (i = s; i < n; i++) {
        if (tdrec_data[slot][i] & TDR_ACTION_MASK) {
            *out_act = i - s;
            break;
        }
    }
    return 1;
}

/* the slot a pass plays, by game_status; -1 when there is none */
static int pick_slot(uint32_t hint) {
    int cand[TDREC_SLOTS];
    int w[TDREC_SLOTS];
    int n = 0, i, total = 0;

    if (tdrec_cfg.game_status == TDREC_MODE_ONCE || tdrec_cfg.game_status == TDREC_MODE_LOOP) {
        return tdrec_len[tdrec_cfg.active_slot] > 0 ? tdrec_cfg.active_slot : -1;
    }
    if (tdrec_cfg.game_status == TDREC_MODE_RANDOM) {
        for (i = 0; i < TDREC_SLOTS; i++) {
            if (tdrec_len[i] > 0 && tdrec_cfg.slot_weight[i] > 0) {
                cand[n++] = i;
            }
        }
    }
    if (n == 0) {   /* RANDOM with no weighted slot, or WEIGHTED with no weight: every non-empty slot */
        int weighted = (tdrec_cfg.game_status == TDREC_MODE_WEIGHTED);
        for (i = 0; i < TDREC_SLOTS; i++) {
            if (tdrec_len[i] > 0 && (!weighted || tdrec_cfg.slot_weight[i] > 0)) {
                cand[n] = i;
                w[n] = weighted ? tdrec_cfg.slot_weight[i] : 1;
                total += w[n];
                n++;
            }
        }
        if (n == 0) {
            for (i = 0; i < TDREC_SLOTS; i++) {
                if (tdrec_len[i] > 0) {
                    cand[n] = i;
                    w[n] = 1;
                    total++;
                    n++;
                }
            }
        }
    } else {
        for (i = 0; i < n; i++) {
            w[i] = 1;
        }
        total = n;
    }
    if (n == 0 || total <= 0) {
        return -1;
    }
    {
        int r = (int)(next_rand(hint) % (uint32_t)total);
        for (i = 0; i < n; i++) {
            if (r < w[i]) {
                return cand[i];
            }
            r -= w[i];
        }
    }
    return cand[n - 1];
}

static int begin_play(int slot, int loop) {
    int start, len, act;
    if (!plan_slot(slot, &start, &len, &act)) {
        return 0;
    }
    rt.state = TDREC_PLAYING;
    rt.play_slot = slot;
    rt.play_start = start;
    rt.play_len = len;
    rt.play_pos = 0;
    rt.play_loop = loop;
    return 1;
}

/* ---- control ---- */

static void drop_isolated(void) {
    if (isolated_session()) {
        rt.state = TDREC_IDLE;
        rt.pending = 0;
        rt.lockout = 0;
    }
}

static void finish_record(int toast) {
    if (rt.state != TDREC_RECORDING) {
        return;
    }
    rt.state = TDREC_IDLE;
    if (toast) {
        char msg[48];
        snprintf(msg, sizeof msg, "REC %s STOP %d F", tdr_slot_labels[rt.rec_slot], tdrec_len[rt.rec_slot]);
        training_toast(msg);
    }
}

void training_dummy_rec_cancel(void) {
    finish_record(0);
    rt.state = TDREC_IDLE;
    rt.pending = 0;
    rt.lockout = 0;
    rt.play_loop = 0;
}

TDRecState training_dummy_rec_state(void) {
    drop_isolated();
    return (TDRecState)rt.state;
}

int training_dummy_rec_start(void) {
    int slot = tdrec_cfg.active_slot;
    if (isolated_session() || training_state() != MVC2_TRAINING_FIGHT || !valid_slot(slot)) {
        return 0;
    }
    training_dummy_rec_cancel();
    tdrec_len[slot] = 0;
    rt.rec_slot = slot;
    rt.state = TDREC_RECORDING;
    {
        char msg[48];
        snprintf(msg, sizeof msg, "REC %s", tdr_slot_labels[slot]);
        training_toast(msg);
    }
    return 1;
}

void training_dummy_rec_stop(void) {
    if (rt.state == TDREC_RECORDING) {
        finish_record(1);
    } else if (rt.state == TDREC_PLAYING) {
        rt.state = TDREC_IDLE;
        rt.play_loop = 0;
    }
    rt.pending = 0;
}

int training_dummy_rec_toggle_record(void) {
    if (training_dummy_rec_state() == TDREC_RECORDING) {
        training_dummy_rec_stop();
    } else {
        training_dummy_rec_start();
    }
    return rt.state;
}

int training_dummy_rec_play(void) {
    int slot;
    if (isolated_session() || training_state() != MVC2_TRAINING_FIGHT || rt.state == TDREC_RECORDING) {
        return 0;
    }
    slot = pick_slot(0u);
    if (slot < 0) {
        return 0;
    }
    rt.pending = 0;
    return begin_play(slot, tdrec_cfg.game_status != TDREC_MODE_ONCE);
}

int training_dummy_rec_toggle_play(void) {
    if (training_dummy_rec_state() == TDREC_PLAYING) {
        training_dummy_rec_stop();
    } else {
        training_dummy_rec_play();
    }
    return rt.state;
}

int training_dummy_rec_playing_slot(void) {
    if (rt.state == TDREC_RECORDING) {
        return rt.rec_slot;
    }
    return rt.state == TDREC_PLAYING ? rt.play_slot : -1;
}

int training_dummy_rec_cursor(void) {
    if (rt.state == TDREC_RECORDING) {
        return tdrec_len[rt.rec_slot];
    }
    return rt.state == TDREC_PLAYING ? rt.play_pos : 0;
}

int training_dummy_rec_play_len(void) {
    return rt.state == TDREC_PLAYING ? rt.play_len : 0;
}

int training_dummy_rec_trigger_pending(void) {
    return rt.pending;
}

/* ---- triggers ---- */

static int cls_block(const MVC2_TR_FIGHTER* df, const MVC2_TR_DUMMY_FIGHTER* ex) {
    return df->in_blockstun ||
           (df->routine_1 == TDR_PL_NORM && (df->act_st == TDR_N_GUARD || df->act_st == TDR_N_AIR_GUARD) &&
            ex->stun_remain > 0);
}

static int cls_hit(const MVC2_TR_FIGHTER* df) {
    return df->in_hitstun;
}

static int cls_down(const MVC2_TR_FIGHTER* df) {
    return df->routine_1 == TDR_PL_NORM && (df->act_st == TDR_N_DOWN || df->act_st == TDR_N_GET_UP);
}

/* an air tech's recovery, or a ground tech's roll up (N_GET_UP, routine_2 == 2) */
static int cls_tech(const MVC2_TR_FIGHTER* df, const MVC2_TR_DUMMY_FIGHTER* ex) {
    return df->routine_1 == TDR_PL_NORM &&
           (df->act_st == TDR_N_AIR_RECOVER || (df->act_st == TDR_N_GET_UP && ex->routine_2 == 2));
}

static int cls_trigger(int trigger, const MVC2_TR_FIGHTER* df, const MVC2_TR_DUMMY_FIGHTER* ex) {
    switch (trigger) {
    case TDREC_TRIG_ON_BLOCK:  return cls_block(df, ex);
    case TDREC_TRIG_ON_HIT:    return cls_hit(df);
    case TDREC_TRIG_ON_WAKEUP: return cls_down(df);
    case TDREC_TRIG_ON_TECH:   return cls_tech(df, ex);
    default:                   return 0;
    }
}

static int cls_any(const MVC2_TR_FIGHTER* df, const MVC2_TR_DUMMY_FIGHTER* ex) {
    return cls_block(df, ex) || cls_hit(df) || cls_down(df) || cls_tech(df, ex);
}

/* One edge per stun: it arms while the dummy is in the trigger's class, fires on the frame its stun_remain reaches
   the lead (the frames the reversal's directions need before the first button), or on the first actionable frame
   when the stun cannot be counted, and then locks until the dummy has left every stun. Returns 1 on the fire frame. */
static int trigger_update(const MVC2_TRAINING_SNAPSHOT* snap,
                          const MVC2_TR_FIGHTER* df,
                          const MVC2_TR_DUMMY_FIGHTER* ex) {
    int trigger = tdrec_cfg.trigger;
    int in_cls = cls_trigger(trigger, df, ex);
    int any = cls_any(df, ex);
    int rem = (int)ex->stun_remain;
    int fire = 0;

    if (!any && !rt.pending) {
        rt.lockout = 0;
    }
    if (in_cls && !rt.lockout && !rt.pending) {
        int slot = pick_slot(snap->frame_counter);
        int start, len, act;
        if (slot >= 0 && plan_slot(slot, &start, &len, &act)) {
            rt.pending = 1;
            rt.pending_age = 0;
            rt.pend_slot = slot;
            rt.pend_start = start;
            rt.pend_len = len;
            rt.pend_lead = (tdrec_cfg.timing == TDREC_TIMING_INSTANT) ? act : 0;
        }
    }
    if (!rt.pending) {
        return 0;
    }
    rt.pending_age++;
    if (rem >= 0 && rem <= rt.pend_lead && (rem > 0 || df->actionable)) {
        fire = 1;
    } else if (!in_cls) {
        if (any) {
            rt.pending = 0;         /* another kind of stun took over: not this recovery */
        } else if (df->actionable) {
            fire = 1;               /* the stun could not be counted: the first actionable frame */
        } else {
            rt.pending = 0;         /* it left the stun into something else (a move, a jump) */
        }
    } else if (rt.pending_age > TDR_PENDING_MAX_AGE) {
        rt.pending = 0;
    }
    if (fire) {
        rt.pending = 0;
        rt.lockout = 1;
        if (!begin_play(rt.pend_slot, 0)) {
            return 0;
        }
        return 1;
    }
    return 0;
}

/* ---- the hook ---- */

static int rec_step(void* ctx,
                    const MVC2_TRAINING_SNAPSHOT* snap,
                    const MVC2_TR_DUMMY_INFO* info,
                    int dummy_side,
                    uint32_t* bits,
                    int* out_override_dummy) {
    int player_side, dummy_wn;
    const MVC2_TR_FIGHTER* df;
    const MVC2_TR_DUMMY_FIGHTER* ex;
    int facing_right;
    (void)ctx;

    if (isolated_session()) {
        training_dummy_rec_cancel();
        return 0;
    }
    if (dummy_side < 0 || dummy_side > 1 || snap == NULL || info == NULL || bits == NULL) {
        return rt.state != TDREC_IDLE;
    }
    player_side = 1 - dummy_side;
    dummy_wn = (int)snap->sides[dummy_side].point_work_no;
    if (dummy_wn < 0 || dummy_wn >= 6) {
        return rt.state != TDREC_IDLE;
    }
    df = &snap->fighters[dummy_wn];
    ex = &info->fighters[dummy_wn];
    facing_right = df->dir != 0;

    if (rt.state == TDREC_IDLE && tdrec_cfg.trigger != TDREC_TRIG_MANUAL) {
        (void)trigger_update(snap, df, ex);
    } else if (rt.state == TDREC_IDLE) {
        rt.pending = 0;
    }

    if (rt.state == TDREC_RECORDING) {
        /* the author's own pad drives the dummy, as pressed (on screen), while the author's character stands idle;
           what is kept is normalized to a dummy facing right, so playback can flip it by the dummy's facing */
        uint32_t raw = bits[player_side];
        uint32_t rec = raw & TDR_INPUT_MASK;
        int len = tdrec_len[rt.rec_slot];
        if (len < TDREC_MAX_FRAMES) {
            tdrec_data[rt.rec_slot][len] = facing_right ? rec : flip_lr(rec);
            tdrec_len[rt.rec_slot] = ++len;
        }
        bits[dummy_side] = rec | (bits[dummy_side] & JVS_START);
        bits[player_side] = raw & (uint32_t)(JVS_START | JVS_SERVICE);
        if (len >= TDREC_MAX_FRAMES) {
            finish_record(1);
        }
        *out_override_dummy = 1;
        return 1;
    }

    if (rt.state == TDREC_PLAYING) {
        uint32_t b = tdrec_data[rt.play_slot][rt.play_start + rt.play_pos];
        uint32_t out = facing_right ? b : flip_lr(b);
        rt.play_pos++;
        bits[dummy_side] = (out & TDR_INPUT_MASK) | (bits[dummy_side] & JVS_START);
        if (rt.play_pos >= rt.play_len) {
            int again = 0;
            if (rt.play_loop) {
                int slot = pick_slot(snap->frame_counter);
                again = slot >= 0 && begin_play(slot, 1);
            }
            if (!again) {
                rt.state = TDREC_IDLE;
                rt.play_loop = 0;
            }
        }
        *out_override_dummy = 1;
        return 1;
    }
    return 0;
}

static void rec_reset(void* ctx, int leaving_fight) {
    (void)ctx;
    (void)leaving_fight;
    training_dummy_rec_cancel();
}

static const TrainingDummyHook tdrec_hook = { rec_step, rec_reset };

/* ---- init ---- */

void training_dummy_rec_init(void) {
    int i;
    if (tdrec_inited) {
        return;
    }
    set_defaults();
    memset(&rt, 0, sizeof rt);
    if (training_dummy_persist_enabled()) {
        for (i = 0; i < TDREC_OPT_COUNT; i++) {
            int* p = opt_ptr((TDRecOpt)i);
            if (p != NULL) {
                *p = parse_opt_cfg((TDRecOpt)i, config_get(tdr_opt_cfg_keys[i]));
            }
        }
        load_weights(config_get(TDR_KEY_WEIGHTS));
    }
    training_dummy_set_hook(&tdrec_hook, NULL);
    tdrec_inited = 1;
}

void training_dummy_rec_shutdown(void) {
    if (!tdrec_inited) {
        return;
    }
    training_dummy_rec_cancel();
    training_dummy_set_hook(NULL, NULL);
    tdrec_inited = 0;
}

/* ---- export / import ---- */

static void put_u32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t fnv1a(const uint8_t* p, size_t n) {
    uint32_t h = 2166136261u;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

int training_dummy_rec_slot_path(int slot, const char* dir, char* out, size_t cap) {
    int n;
    if (!valid_slot(slot) || out == NULL || cap == 0) {
        return 0;
    }
    if (dir == NULL) {
        dir = TDREC_DIR;
    }
    if (dir[0] == 0) {
        n = snprintf(out, cap, "slot_%d" TDREC_EXT, slot + 1);
    } else {
        size_t dl = strlen(dir);
        char last = dir[dl - 1];
        n = snprintf(out, cap, (last == '/' || last == '\\') ? "%sslot_%d" TDREC_EXT : "%s/slot_%d" TDREC_EXT,
                     dir, slot + 1);
    }
    return n > 0 && (size_t)n < cap;
}

int training_dummy_rec_export_to(int slot, const char* path) {
    uint8_t* buf;
    size_t size, i;
    int count;
    FILE* f;
    int ok;

    if (!valid_slot(slot) || path == NULL || path[0] == 0) {
        return 0;
    }
    count = tdrec_len[slot];
    if (count <= 0 || count > TDREC_MAX_FRAMES) {
        return 0;
    }
    size = TDR_FILE_HEAD + (size_t)count * 4u + 4u;
    buf = (uint8_t*)malloc(size);
    if (buf == NULL) {
        return 0;
    }
    memcpy(buf, TDR_FILE_MAGIC, 8);
    put_u32(buf + 8, TDR_FILE_VERSION);
    put_u32(buf + 12, (uint32_t)count);
    for (i = 0; i < (size_t)count; i++) {
        put_u32(buf + TDR_FILE_HEAD + i * 4u, tdrec_data[slot][i]);
    }
    put_u32(buf + size - 4u, fnv1a(buf + 8, size - 12u));
    f = fopen(path, "wb");
    if (f == NULL) {
        free(buf);
        return 0;
    }
    ok = fwrite(buf, 1, size, f) == size;
    ok = (fclose(f) == 0) && ok;
    free(buf);
    if (!ok) {
        remove(path);
    }
    return ok;
}

int training_dummy_rec_import_from(int slot, const char* path) {
    uint8_t* buf;
    size_t size, cap;
    uint32_t count, i;
    FILE* f;
    uint32_t* frames;
    int ok = 0;

    if (!valid_slot(slot) || path == NULL || path[0] == 0) {
        return 0;
    }
    cap = TDR_FILE_HEAD + (size_t)TDREC_MAX_FRAMES * 4u + 4u;
    f = fopen(path, "rb");
    if (f == NULL) {
        return 0;
    }
    buf = (uint8_t*)malloc(cap + 1u);
    if (buf == NULL) {
        fclose(f);
        return 0;
    }
    size = fread(buf, 1, cap + 1u, f);     /* one byte more than any valid file: a longer file is rejected */
    fclose(f);
    if (size < TDR_FILE_HEAD + 4u || size > cap || memcmp(buf, TDR_FILE_MAGIC, 8) != 0 ||
        get_u32(buf + 8) != TDR_FILE_VERSION) {
        free(buf);
        return 0;
    }
    count = get_u32(buf + 12);
    if (count == 0u || count > (uint32_t)TDREC_MAX_FRAMES || size != TDR_FILE_HEAD + (size_t)count * 4u + 4u ||
        get_u32(buf + size - 4u) != fnv1a(buf + 8, size - 12u)) {
        free(buf);
        return 0;
    }
    frames = (uint32_t*)malloc((size_t)count * sizeof(uint32_t));
    if (frames != NULL) {
        for (i = 0; i < count; i++) {
            frames[i] = get_u32(buf + TDR_FILE_HEAD + (size_t)i * 4u);
        }
        ok = training_dummy_rec_slot_set(slot, frames, (int)count);
        free(frames);
    }
    free(buf);
    return ok;
}

int training_dummy_rec_export(int slot) {
    char path[64];
    (void)TDREC_MKDIR(TDREC_DIR);       /* an existing folder is fine */
    return training_dummy_rec_slot_path(slot, NULL, path, sizeof path) && training_dummy_rec_export_to(slot, path);
}

int training_dummy_rec_import(int slot) {
    char path[64];
    return training_dummy_rec_slot_path(slot, NULL, path, sizeof path) && training_dummy_rec_import_from(slot, path);
}
