/*
 * training_dummy.c  Part 4 Milestone 2: Scripted P2 training dummy controller & character state manager
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "training_dummy.h"
#include "training_dummy_rec.h"
#include "training.h"
#include "training_keys.h"
#include "net_session.h"
#include "menu_sdl.h"
#include "naomi_host.h"
#include "replay.h"
#include "sdl_front.h"

#define TD_VS_FIGHT          4u
#define TD_AFTER_HIT_RESET   45
#define TD_ASSIST_COOLDOWN   90
#define TD_INC_ATTACK_DELAY  12
#define TD_INC_POST_WINDOW   15
#define TD_LATE_PB_FRAMES    6
#define TD_LATE_PB_MIN_GUARD 3
#define TD_CROSSUP_OFS       23.333334f

TrainingDummyConfig tdummy_cfg;

static int tdummy_inited;
static int tdummy_persist;
/* -1 leaves the game's own default or carried setting in place until the host has a preference. */
static int td_fight_gauge = -1;
static int td_fight_limitless = -1;
static const char* const td_gauge_cfg[TR_GAUGE_COUNT] = { "normal", "refill", "infinite" };
static int td_last_nonzero_guard = TDUMMY_GUARD_STAND;

static const TrainingDummyHook* td_hook;
static void* td_hook_ctx;

typedef struct TDummyCounterTag {
    uint32_t command;
    int delay;
    int point;
    int hits;
    int target_hit;
} TDummyCounterTag;

typedef struct TDummyRuntime {
    int bypass_synced;
    int bypass_on;

    int frame_live;
    MVC2_TRAINING_SNAPSHOT snap;
    MVC2_TR_DUMMY_INFO info;
    int dummy_side;
    int player_side;
    int dummy_wn;
    int opp_wn;

    uint32_t rng;

    /* After-First-Hit guard state */
    int after_hit_armed;
    int after_hit_neutral_frames;

    /* Pushblock state */
    int prev_can_pushblock;
    int pb_triggered;
    int pb_frames_seen;
    int pb_delay;

    /* Air tech state */
    int prev_can_air_tech;
    int atech_dir; /* 0 = neutral, 1 = forward, 2 = back */

    /* Ground tech (ukemi) state */
    int prev_can_ground_tech;
    int gtech_active;
    int gtech_step;

    /* Incoming state */
    int prev_incoming;
    int inc_frames;
    int inc_post_frames;
    int inc_dash_frames;
    int inc_attacked; /* the ATTACK option's air attack came out in this entry */

    /* Variable counter state */
    int vc_step; /* 0=idle, 1..3=command frames, 4=wait guard end */
    uint32_t vc_btn;

    TDummyCounterTag ct;

    /* Assist call state */
    int assist_step; /* 0=idle, 1=press, 2=release */
    int assist_slot_active; /* 0=A1, 1=A2 */
    uint32_t assist_dir_bits;
    int assist_cooldown;
    int assist_armed_block;
    int assist_armed_hit;
    int prev_blockstun;
    int prev_hitstun;
} TDummyRuntime;

static TDummyRuntime td_rt;

static const char* const td_cfg_keys[TDUMMY_OPT_COUNT] = {
    "td_guard",
    "td_pushblock",
    "td_air_tech",
    "td_ground_tech",
    "td_incoming",
    "td_vcounter",
    "td_counter_tag",
    "td_ct_partner",
    "td_ct_hit",
    "td_ct_delay",
    "td_assist_slot",
    "td_assist_type",
    "td_assist_trig"
};

static const char* const td_opt_names[TDUMMY_OPT_COUNT] = {
    "GUARD",
    "PUSHBLOCK",
    "AIR TECH",
    "GROUND TECH",
    "INCOMING",
    "VAR COUNTER",
    "COUNTER-TAG",
    "PARTNER",
    "ON HIT",
    "DELAY",
    "ASSIST CALL",
    "ASSIST TYPE",
    "ASSIST TRIG"
};

static const char* const td_guard_labels[TDUMMY_GUARD_COUNT] = {
    "OFF", "STAND", "CROUCH", "AUTO", "AFTER HIT STAND", "AFTER HIT CROUCH"
};
static const char* const td_guard_cfg[TDUMMY_GUARD_COUNT] = {
    "off", "stand", "crouch", "auto", "after_hit_stand", "after_hit_crouch"
};

static const char* const td_pb_labels[TDUMMY_PB_COUNT] = {
    "OFF", "INSTANT", "LATE", "RANDOM", "RED"
};
static const char* const td_pb_cfg[TDUMMY_PB_COUNT] = {
    "off", "instant", "late", "random", "red"
};

static const char* const td_atech_labels[TDUMMY_AIR_TECH_COUNT] = {
    "OFF", "FORWARD", "BACK", "RANDOM"
};
static const char* const td_atech_cfg[TDUMMY_AIR_TECH_COUNT] = {
    "off", "forward", "back", "random"
};

static const char* const td_gtech_labels[TDUMMY_GROUND_TECH_COUNT] = {
    "OFF", "ROLL", "RANDOM"
};
static const char* const td_gtech_cfg[TDUMMY_GROUND_TECH_COUNT] = {
    "off", "roll", "random"
};

static const char* const td_inc_labels[TDUMMY_INC_COUNT] = {
    "OFF", "BLOCK", "ROLL", "ATTACK"
};
static const char* const td_inc_cfg[TDUMMY_INC_COUNT] = {
    "off", "block", "roll", "attack"
};

static const char* const td_vc_labels[TDUMMY_VC_COUNT] = {
    "OFF", "A1", "A2", "RANDOM"
};
static const char* const td_vc_cfg[TDUMMY_VC_COUNT] = {
    "off", "a1", "a2", "random"
};

static const char* const td_counter_tag_labels[] = { "OFF", "GROUND", "INCOMING", "SUPERJUMP", "RANDOM" };
static const char* const td_counter_tag_cfg[] = { "off", "ground", "incoming", "superjump", "random" };
static const char* const td_ct_partner_labels[] = { "RANDOM", "A1", "A2" };
static const char* const td_ct_partner_cfg[] = { "random", "a1", "a2" };
static const char* const td_ct_hit_labels[] = { "1ST", "2ND", "3RD", "4TH", "5TH", "6TH", "7TH", "8TH", "9TH", "10TH", "RANDOM" };
static const char* const td_ct_hit_cfg[] = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "9th", "10th", "random" };

static const char* const td_aslot_labels[TDUMMY_ASSIST_COUNT] = {
    "OFF", "A1", "A2", "RANDOM"
};
static const char* const td_aslot_cfg[TDUMMY_ASSIST_COUNT] = {
    "off", "a1", "a2", "random"
};

static const char* const td_atype_labels[TDUMMY_ATYPE_COUNT] = {
    "DEFAULT", "ALPHA", "BETA", "GAMMA"
};
static const char* const td_atype_cfg[TDUMMY_ATYPE_COUNT] = {
    "default", "alpha", "beta", "gamma"
};

static const char* const td_atrig_labels[TDUMMY_ATRIG_COUNT] = {
    "ALWAYS", "ON BLOCK", "ON HIT", "RANDOM"
};
static const char* const td_atrig_cfg[TDUMMY_ATRIG_COUNT] = {
    "always", "on_block", "on_hit", "random"
};

static const char* const td_cs_names[] = {
    "NONE",
    "RUBY BUFF",
    "UNFLY",
    "ROGUE BUFF",
    "STRIDER OUROBOROS",
    "WOLVERINE CHARGE",
    "JUGGERNAUT POWERUP",
    "SILVER SAMURAI INSTALL",
    "ZANGIEF MECH",
    "COLOSSUS ARMOR",
    "SPIRAL INSTALL",
    "MORRIGAN MIRROR"
};

static uint32_t td_next_rand(uint32_t frame_hint) {
    if (td_rt.rng == 0u) {
        td_rt.rng = 0x4D564332u ^ (frame_hint * 1664525u + 1013904223u);
        if (td_rt.rng == 0u) {
            td_rt.rng = 0x4D564332u;
        }
    }
    td_rt.rng ^= td_rt.rng << 13;
    td_rt.rng ^= td_rt.rng >> 17;
    td_rt.rng ^= td_rt.rng << 5;
    return td_rt.rng;
}

static int* opt_ptr(TDummyOpt opt) {
    switch (opt) {
    case TDUMMY_OPT_GUARD:       return &tdummy_cfg.guard;
    case TDUMMY_OPT_PUSHBLOCK:   return &tdummy_cfg.pushblock;
    case TDUMMY_OPT_AIR_TECH:    return &tdummy_cfg.air_tech;
    case TDUMMY_OPT_GROUND_TECH: return &tdummy_cfg.ground_tech;
    case TDUMMY_OPT_INCOMING:    return &tdummy_cfg.incoming;
    case TDUMMY_OPT_VCOUNTER:    return &tdummy_cfg.vcounter;
    case TDUMMY_OPT_COUNTER_TAG: return &tdummy_cfg.counter_tag;
    case TDUMMY_OPT_CT_PARTNER: return &tdummy_cfg.ct_partner;
    case TDUMMY_OPT_CT_HIT: return &tdummy_cfg.ct_hit;
    case TDUMMY_OPT_CT_DELAY: return &tdummy_cfg.ct_delay;
    case TDUMMY_OPT_ASSIST_SLOT: return &tdummy_cfg.assist_slot;
    case TDUMMY_OPT_ASSIST_TYPE: return &tdummy_cfg.assist_type;
    case TDUMMY_OPT_ASSIST_TRIG: return &tdummy_cfg.assist_trig;
    default:                     return NULL;
    }
}

static const char* const* opt_cfg_table(TDummyOpt opt, int* out_count) {
    switch (opt) {
    case TDUMMY_OPT_GUARD:       *out_count = TDUMMY_GUARD_COUNT;       return td_guard_cfg;
    case TDUMMY_OPT_PUSHBLOCK:   *out_count = TDUMMY_PB_COUNT;          return td_pb_cfg;
    case TDUMMY_OPT_AIR_TECH:    *out_count = TDUMMY_AIR_TECH_COUNT;    return td_atech_cfg;
    case TDUMMY_OPT_GROUND_TECH: *out_count = TDUMMY_GROUND_TECH_COUNT; return td_gtech_cfg;
    case TDUMMY_OPT_INCOMING:    *out_count = TDUMMY_INC_COUNT;         return td_inc_cfg;
    case TDUMMY_OPT_VCOUNTER:    *out_count = TDUMMY_VC_COUNT;          return td_vc_cfg;
    case TDUMMY_OPT_COUNTER_TAG: *out_count = 5; return td_counter_tag_cfg;
    case TDUMMY_OPT_CT_PARTNER: *out_count = 3; return td_ct_partner_cfg;
    case TDUMMY_OPT_CT_HIT: *out_count = 11; return td_ct_hit_cfg;
    case TDUMMY_OPT_ASSIST_SLOT: *out_count = TDUMMY_ASSIST_COUNT;      return td_aslot_cfg;
    case TDUMMY_OPT_ASSIST_TYPE: *out_count = TDUMMY_ATYPE_COUNT;       return td_atype_cfg;
    case TDUMMY_OPT_ASSIST_TRIG: *out_count = TDUMMY_ATRIG_COUNT;       return td_atrig_cfg;
    default:                     *out_count = 0;                        return NULL;
    }
}

static const char* const* opt_label_table(TDummyOpt opt, int* out_count) {
    switch (opt) {
    case TDUMMY_OPT_GUARD:       *out_count = TDUMMY_GUARD_COUNT;       return td_guard_labels;
    case TDUMMY_OPT_PUSHBLOCK:   *out_count = TDUMMY_PB_COUNT;          return td_pb_labels;
    case TDUMMY_OPT_AIR_TECH:    *out_count = TDUMMY_AIR_TECH_COUNT;    return td_atech_labels;
    case TDUMMY_OPT_GROUND_TECH: *out_count = TDUMMY_GROUND_TECH_COUNT; return td_gtech_labels;
    case TDUMMY_OPT_INCOMING:    *out_count = TDUMMY_INC_COUNT;         return td_inc_labels;
    case TDUMMY_OPT_VCOUNTER:    *out_count = TDUMMY_VC_COUNT;          return td_vc_labels;
    case TDUMMY_OPT_COUNTER_TAG: *out_count = 5; return td_counter_tag_labels;
    case TDUMMY_OPT_CT_PARTNER: *out_count = 3; return td_ct_partner_labels;
    case TDUMMY_OPT_CT_HIT: *out_count = 11; return td_ct_hit_labels;
    case TDUMMY_OPT_ASSIST_SLOT: *out_count = TDUMMY_ASSIST_COUNT;      return td_aslot_labels;
    case TDUMMY_OPT_ASSIST_TYPE: *out_count = TDUMMY_ATYPE_COUNT;       return td_atype_labels;
    case TDUMMY_OPT_ASSIST_TRIG: *out_count = TDUMMY_ATRIG_COUNT;       return td_atrig_labels;
    default:                     *out_count = 0;                        return NULL;
    }
}

static int clamp_opt(TDummyOpt opt, int val) {
    int count = training_dummy_opt_count(opt);
    if (count <= 0) {
        return 0;
    }
    if (val < 0 || val >= count) {
        return 0;
    }
    return val;
}

static int parse_opt_cfg(TDummyOpt opt, const char* s) {
    int count = 0, i;
    const char* const* tbl = opt_cfg_table(opt, &count);
    if (opt == TDUMMY_OPT_CT_DELAY) {
        return s != NULL ? clamp_opt(opt, atoi(s)) : 0;
    }
    if (s == NULL || s[0] == 0 || tbl == NULL) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        if (strcmp(s, tbl[i]) == 0) {
            return i;
        }
    }
    return clamp_opt(opt, atoi(s));
}

static void persist_opt(TDummyOpt opt, int val) {
    int count = 0;
    const char* const* tbl = opt_cfg_table(opt, &count);
    if (!training_dummy_persist_enabled()) {
        return;
    }
    if (opt == TDUMMY_OPT_CT_DELAY) {
        char number[8];
        snprintf(number, sizeof number, "%d", val);
        config_set(td_cfg_keys[opt], number);
    } else if (tbl != NULL && val >= 0 && val < count) {
        config_set(td_cfg_keys[opt], tbl[val]);
    }
}

static int isolated_session(void) {
    return replay_session_is_active() || netplay_session_active();
}

static int cfg_wants_bypass(void) {
    return tdummy_cfg.guard != TDUMMY_GUARD_OFF ||
           tdummy_cfg.pushblock != TDUMMY_PB_OFF ||
           tdummy_cfg.air_tech != TDUMMY_AIR_TECH_OFF ||
           tdummy_cfg.ground_tech != TDUMMY_GROUND_TECH_OFF ||
           tdummy_cfg.incoming != TDUMMY_INC_OFF ||
           tdummy_cfg.vcounter != TDUMMY_VC_OFF ||
           tdummy_cfg.counter_tag != TDUMMY_CT_OFF ||
           tdummy_cfg.assist_slot != TDUMMY_ASSIST_OFF;
}

static void sync_bypass(int want_bypass) {
    const MVC2_TRAINING_API* api = training_api();
    int on = want_bypass ? 1 : 0;

    if (isolated_session()) {
        return;
    }
    if (!td_rt.bypass_synced || on != td_rt.bypass_on) {
        if (api != NULL && api->set_dummy_bypass != NULL) {
            api->set_dummy_bypass(on);
        }
        td_rt.bypass_on = on;
        td_rt.bypass_synced = 1;
    }
}

void training_dummy_set_defaults(void) {
    memset(&tdummy_cfg, 0, sizeof tdummy_cfg);
}

void training_dummy_set_persist(int on) {
    tdummy_persist = on ? 1 : 0;
}

static int fight_rules(int gauge, int limitless) {
    const MVC2_TRAINING_API* api = training_api();
    return api != NULL && api->fight_rules != NULL && !isolated_session()
           ? api->fight_rules(gauge, limitless) : -1;
}

int training_fight_gauge(void) {
    int rules = fight_rules(-1, -1);
    return rules < 0 ? (td_fight_gauge < 0 ? TR_GAUGE_NORMAL : td_fight_gauge) : rules & 3;
}

int training_fight_limitless(void) {
    int rules = fight_rules(-1, -1);
    return rules < 0 ? td_fight_limitless != 0 : (rules & 4) != 0;
}

/* what mvc2.cfg and the menus last set, not what a game just started from its defaults runs on (set_saved hands it over) */
void training_fight_stored(int* gauge, int* limitless) {
    *gauge = td_fight_gauge < 0 ? TR_GAUGE_NORMAL : td_fight_gauge;
    *limitless = td_fight_limitless != 0;
}

static void store_fight_gauge(int mode) {
    td_fight_gauge = mode;
    if (training_dummy_persist_enabled()) {
        config_set("training_gauge", td_gauge_cfg[mode]);
    }
}

void training_fight_set_gauge(int mode) {
    if (mode < 0 || mode >= TR_GAUGE_COUNT || isolated_session()) {
        return;
    }
    store_fight_gauge(mode);
    fight_rules(mode, -1);
}

void training_fight_set_limitless(int on) {
    if (isolated_session()) {
        return;
    }
    td_fight_limitless = on != 0;
    if (training_dummy_persist_enabled()) {
        config_set("training_limitless_ctags", on ? "on" : "off");
    }
    fight_rules(-1, on != 0);
}

void training_fight_sync(int entering) {
    if (entering) {
        fight_rules(td_fight_gauge, td_fight_limitless);
    } else if (training_dummy_persist_enabled()) {
        int rules = fight_rules(-1, -1);
        if (rules >= 0 && (rules & 3) != td_fight_gauge) {
            store_fight_gauge(rules & 3);
        }
    }
}

void training_dummy_init(void) {
    int i;
    if (tdummy_inited) {
        return;
    }
    training_dummy_set_defaults();
    if (training_dummy_persist_enabled()) {
        const char* gauge = config_get("training_gauge");
        const char* limitless = config_get("training_limitless_ctags");
        for (i = 0; gauge != NULL && i < TR_GAUGE_COUNT; i++) {
            if (strcmp(gauge, td_gauge_cfg[i]) == 0) {
                td_fight_gauge = i;
                break;
            }
        }
        if (limitless != NULL) {
            td_fight_limitless = strcmp(limitless, "off") != 0;
        }
        for (i = 0; i < TDUMMY_OPT_COUNT; i++) {
            int* p = opt_ptr((TDummyOpt)i);
            if (p != NULL) {
                *p = parse_opt_cfg((TDummyOpt)i, config_get(td_cfg_keys[i]));
            }
        }
    }
    td_last_nonzero_guard = (tdummy_cfg.guard != TDUMMY_GUARD_OFF) ? tdummy_cfg.guard : TDUMMY_GUARD_STAND;
    memset(&td_rt, 0, sizeof td_rt);
    tdummy_inited = 1;
    training_dummy_rec_init();
}

void training_dummy_shutdown(void) {
    if (!tdummy_inited) {
        return;
    }
    training_dummy_reset_runtime(1);
    training_dummy_rec_shutdown();
    tdummy_inited = 0;
}

int training_dummy_persist_enabled(void) {
    return tdummy_persist;
}

void training_dummy_reset_runtime(int leaving_fight) {
    int synced = td_rt.bypass_synced;
    int was_on = td_rt.bypass_on;
    uint32_t rng = td_rt.rng;

    if (td_hook != NULL && td_hook->reset != NULL) {
        td_hook->reset(td_hook_ctx, leaving_fight);
    }

    if (leaving_fight) {
        if (!isolated_session() && was_on) {
            const MVC2_TRAINING_API* api = training_api();
            if (api != NULL && api->set_dummy_bypass != NULL) {
                api->set_dummy_bypass(0);
            }
        }
        was_on = 0;
        synced = 0;
    } else {
        /* Force re-sync on next live tick (e.g. savestate load restores DLL RAM bypass state). */
        synced = 0;
    }

    memset(&td_rt, 0, sizeof td_rt);
    td_rt.bypass_synced = synced;
    td_rt.bypass_on = was_on;
    td_rt.rng = rng;
}

/* Facing-relative direction for motion commands (pl_sw_set flips left/right by pl_dir). */
static void cmd_dirs(const MVC2_TR_FIGHTER* df, uint32_t* out_fwd, uint32_t* out_back) {
    if (df->dir != 0) {
        *out_fwd = JVS_RIGHT;
        *out_back = JVS_LEFT;
    } else {
        *out_fwd = JVS_LEFT;
        *out_back = JVS_RIGHT;
    }
}

/* Position-relative guard direction matching pl_guard_req_ck / pl_air_guard_req_ck for crossups. In the air the same x
 * counts as the right side. */
static uint32_t guard_back_dir(const MVC2_TR_FIGHTER* df, const MVC2_TR_FIGHTER* of) {
    if (df->y > 0.5f) return (df->x >= of->x) ? JVS_RIGHT : JVS_LEFT;
    return (df->x > of->x + (df->dir != 0 ? TD_CROSSUP_OFS : -TD_CROSSUP_OFS)) ? JVS_RIGHT : JVS_LEFT;
}

static int opp_has_airborne_attack(const MVC2_TRAINING_SNAPSHOT* snap, int player_side, const MVC2_TR_FIGHTER* of) {
    int i;
    for (i = 0; i < 6; i++) {
        const MVC2_TR_FIGHTER* f = &snap->fighters[i];
        if (f->active_slot && (int)f->side == player_side && f->is_attacking && f->y > 8.0f) {
            return 1;
        }
    }
    return (of->is_attacking && of->y > 8.0f) ? 1 : 0;
}

static uint32_t run_guard(const MVC2_TRAINING_SNAPSHOT* snap,
                          const MVC2_TR_DUMMY_INFO* info,
                          const MVC2_TR_FIGHTER* df,
                          const MVC2_TR_FIGHTER* of,
                          int opp_attacking) {
    uint32_t back = guard_back_dir(df, of);
    int mode = tdummy_cfg.guard;

    if (mode == TDUMMY_GUARD_AFTER_FIRST_STAND || mode == TDUMMY_GUARD_AFTER_FIRST_CROUCH) {
        if (df->in_hitstun || df->in_blockstun) {
            td_rt.after_hit_armed = 1;
            td_rt.after_hit_neutral_frames = 0;
        } else if (td_rt.after_hit_armed) {
            if (df->actionable && !opp_attacking) {
                td_rt.after_hit_neutral_frames++;
                if (td_rt.after_hit_neutral_frames >= TD_AFTER_HIT_RESET) {
                    td_rt.after_hit_armed = 0;
                    td_rt.after_hit_neutral_frames = 0;
                }
            } else {
                td_rt.after_hit_neutral_frames = 0;
            }
        }
        if (!td_rt.after_hit_armed) {
            return 0u;
        }
        mode = (mode == TDUMMY_GUARD_AFTER_FIRST_STAND) ? TDUMMY_GUARD_STAND : TDUMMY_GUARD_CROUCH;
    } else {
        td_rt.after_hit_armed = 0;
        td_rt.after_hit_neutral_frames = 0;
    }

    switch (mode) {
    case TDUMMY_GUARD_STAND:
        if (opp_attacking || df->in_blockstun || df->in_hitstop) {
            return back;
        }
        return 0u;

    case TDUMMY_GUARD_CROUCH:
        if (df->y > 0.5f) {
            return (opp_attacking || df->in_blockstun || df->in_hitstop) ? back : 0u;
        }
        if (df->actionable || opp_attacking || df->in_blockstun || df->in_hitstop) {
            return JVS_DOWN | back;
        }
        return 0u;

    case TDUMMY_GUARD_AUTO:
        if (!opp_attacking && !df->in_blockstun && !df->in_hitstop) {
            return 0u;
        }
        if (df->y > 0.5f || opp_has_airborne_attack(snap, td_rt.player_side, of)) {
            return back;
        }
        return JVS_DOWN | back;

    default:
        (void)info;
        return 0u;
    }
}

static uint32_t run_pushblock(const MVC2_TRAINING_SNAPSHOT* snap, const MVC2_TR_DUMMY_FIGHTER* d_extra) {
    uint32_t out = 0u;
    if (tdummy_cfg.pushblock == TDUMMY_PB_OFF || !d_extra->can_pushblock) {
        td_rt.prev_can_pushblock = d_extra->can_pushblock != 0;
        if (!d_extra->can_pushblock) {
            td_rt.pb_triggered = 0;
            td_rt.pb_frames_seen = 0;
        }
        return 0u;
    }
    if (!td_rt.prev_can_pushblock) {
        td_rt.prev_can_pushblock = 1;
        td_rt.pb_triggered = 0;
        td_rt.pb_frames_seen = 0;
        if (tdummy_cfg.pushblock == TDUMMY_PB_INSTANT || tdummy_cfg.pushblock == TDUMMY_PB_RED) {
            td_rt.pb_delay = 0;
        } else if (tdummy_cfg.pushblock == TDUMMY_PB_LATE) {
            td_rt.pb_delay = TD_LATE_PB_FRAMES;
        } else {
            uint32_t r = td_next_rand(snap->frame_counter);
            td_rt.pb_delay = (r & 1u) ? (int)((r >> 1) % 6u) : 255;
        }
    }
    if (!td_rt.pb_triggered) {
        int late_due = (tdummy_cfg.pushblock == TDUMMY_PB_LATE && d_extra->guard_timer <= TD_LATE_PB_MIN_GUARD);
        if (td_rt.pb_frames_seen >= td_rt.pb_delay || late_due) {
            out = JVS_B1 | JVS_B2 | (tdummy_cfg.pushblock == TDUMMY_PB_RED ? JVS_B4 : 0u);
            td_rt.pb_triggered = 1;
        }
    }
    td_rt.pb_frames_seen++;
    return out;
}

static uint32_t run_air_tech(const MVC2_TRAINING_SNAPSHOT* snap,
                             const MVC2_TR_FIGHTER* df,
                             const MVC2_TR_DUMMY_FIGHTER* d_extra) {
    uint32_t fwd = 0u, back = 0u, dir = 0u, btn = 0u;
    int first_frame;
    if (tdummy_cfg.air_tech == TDUMMY_AIR_TECH_OFF || !d_extra->can_air_tech) {
        td_rt.prev_can_air_tech = d_extra->can_air_tech != 0;
        if (!d_extra->can_air_tech) {
            td_rt.atech_dir = 0;
        }
        return 0u;
    }
    first_frame = !td_rt.prev_can_air_tech;
    if (first_frame) {
        td_rt.prev_can_air_tech = 1;
        if (tdummy_cfg.air_tech == TDUMMY_AIR_TECH_FORWARD) {
            td_rt.atech_dir = 1;
        } else if (tdummy_cfg.air_tech == TDUMMY_AIR_TECH_BACK) {
            td_rt.atech_dir = 2;
        } else {
            td_rt.atech_dir = (int)(td_next_rand(snap->frame_counter) % 3u);
        }
    }
    cmd_dirs(df, &fwd, &back);
    if (td_rt.atech_dir == 1) {
        dir = fwd;
    } else if (td_rt.atech_dir == 2) {
        dir = back;
    }
    btn = (first_frame || (snap->frame_counter & 1u) != 0u) ? JVS_B1 : 0u;
    return dir | btn;
}

static uint32_t run_ground_tech(const MVC2_TRAINING_SNAPSHOT* snap,
                                const MVC2_TR_FIGHTER* df,
                                const MVC2_TR_DUMMY_FIGHTER* d_extra,
                                int* out_active) {
    uint32_t fwd = 0u, back = 0u;
    *out_active = 0;
    if (tdummy_cfg.ground_tech == TDUMMY_GROUND_TECH_OFF || !d_extra->can_ground_tech) {
        td_rt.prev_can_ground_tech = d_extra->can_ground_tech != 0;
        if (!d_extra->can_ground_tech) {
            td_rt.gtech_active = 0;
            td_rt.gtech_step = 0;
        }
        return 0u;
    }
    if (!td_rt.prev_can_ground_tech) {
        td_rt.prev_can_ground_tech = 1;
        td_rt.gtech_step = 0;
        if (tdummy_cfg.ground_tech == TDUMMY_GROUND_TECH_ROLL) {
            td_rt.gtech_active = 1;
        } else {
            td_rt.gtech_active = (int)(td_next_rand(snap->frame_counter) & 1u);
        }
    }
    if (!td_rt.gtech_active || td_rt.gtech_step >= 3) {
        return 0u;
    }
    cmd_dirs(df, &fwd, &back);
    (void)fwd;
    *out_active = 1;
    switch (td_rt.gtech_step++) {
    case 0: return back;
    case 1: return JVS_DOWN | back;
    default: return JVS_DOWN | JVS_B1;
    }
}

static uint32_t run_incoming(const MVC2_TR_FIGHTER* df,
                             const MVC2_TR_FIGHTER* of,
                             const MVC2_TR_DUMMY_FIGHTER* d_extra,
                             int opp_attacking,
                             int* out_suppress_guard) {
    uint32_t fwd = 0u, back = 0u, out = 0u;
    *out_suppress_guard = 0;
    if (tdummy_cfg.incoming == TDUMMY_INC_OFF) {
        td_rt.prev_incoming = d_extra->incoming != 0;
        td_rt.inc_frames = 0;
        td_rt.inc_post_frames = 0;
        td_rt.inc_dash_frames = 0;
        return 0u;
    }

    if (d_extra->incoming) {
        if (!td_rt.prev_incoming) {
            td_rt.inc_frames = 0;
            td_rt.inc_dash_frames = 0;
            td_rt.inc_attacked = 0;
        }
        td_rt.prev_incoming = 1;
        td_rt.inc_frames++;
        td_rt.inc_post_frames = TD_INC_POST_WINDOW;

        if (tdummy_cfg.incoming == TDUMMY_INC_BLOCK) {
            out = guard_back_dir(df, of);
        } else if (tdummy_cfg.incoming == TDUMMY_INC_ATTACK) {
            /* the guard option waits for the attack; once it has come out and recovered, the fighter may guard again in
               the same jump (jump_guard_ck), so the guard option drives the stick as for a player who holds back */
            if (df->is_attacking) td_rt.inc_attacked = 1;
            *out_suppress_guard = !td_rt.inc_attacked || df->is_attacking;
            if (td_rt.inc_frames >= TD_INC_ATTACK_DELAY && !df->is_attacking && (td_rt.inc_frames % 4) == 0) {
                out = JVS_B4;
            }
        }
        return out;
    }

    if (td_rt.prev_incoming) {
        td_rt.prev_incoming = 0;
        td_rt.inc_frames = 0;
        if (tdummy_cfg.incoming == TDUMMY_INC_ROLL) {
            td_rt.inc_dash_frames = 2;
        }
    }

    if (td_rt.inc_post_frames > 0) {
        td_rt.inc_post_frames--;
        if (tdummy_cfg.incoming == TDUMMY_INC_BLOCK && (opp_attacking || df->in_blockstun)) {
            return guard_back_dir(df, of);
        }
        if (tdummy_cfg.incoming == TDUMMY_INC_ROLL && td_rt.inc_dash_frames > 0 &&
            df->y <= 0.5f && df->actionable) {
            *out_suppress_guard = 1;
            cmd_dirs(df, &fwd, &back);
            (void)back;
            td_rt.inc_dash_frames--;
            return fwd | JVS_B1 | JVS_B2;
        }
    } else {
        td_rt.inc_dash_frames = 0;
    }
    return 0u;
}

static int partner_work_no(const MVC2_TRAINING_SNAPSHOT* snap, int side, int slot_idx) {
    int wn = (slot_idx == 0) ? (int)snap->sides[side].assist1_work_no
                             : (int)snap->sides[side].assist2_work_no;
    if (wn < 0 || wn >= 6) {
        return -1;
    }
    return wn;
}

static int partner_alive(const MVC2_TRAINING_SNAPSHOT* snap, int side, int slot_idx) {
    int wn = partner_work_no(snap, side, slot_idx);
    return wn >= 0 && snap->fighters[wn].vital > 0;
}

static int partner_ready_for_assist(const MVC2_TRAINING_SNAPSHOT* snap, int side, int slot_idx) {
    int wn = partner_work_no(snap, side, slot_idx);
    if (wn < 0) {
        return 0;
    }
    if (snap->fighters[wn].vital <= 0 || snap->fighters[wn].vital_red_wait > 0) {
        return 0;
    }
    if (snap->fighters[wn].team_type != 0 || snap->fighters[wn].is_attacking) {
        return 0;
    }
    return 1;
}

static int pick_slot_2(int cfg_slot, int avail0, int avail1, uint32_t frame_hint) {
    if (!avail0 && !avail1) {
        return -1;
    }
    if (cfg_slot == 1) { /* A1 */
        return avail0 ? 0 : -1;
    }
    if (cfg_slot == 2) { /* A2 */
        return avail1 ? 1 : -1;
    }
    /* RANDOM */
    if (avail0 && avail1) {
        return (int)(td_next_rand(frame_hint) & 1u);
    }
    return avail0 ? 0 : 1;
}

static uint32_t run_counter_tag(const MVC2_TR_FIGHTER* dummy) {
    TDummyCounterTag* ct = &td_rt.ct;
    unsigned int available = td_rt.info.counter_tag;
    uint32_t frame = td_rt.snap.frame_counter;
    int hits = td_rt.snap.sides[td_rt.player_side].combo_count;
    int slot, mode;

    if (tdummy_cfg.counter_tag == TDUMMY_CT_OFF || hits == 0 || !dummy->in_hitstun) {
        *ct = (TDummyCounterTag){0};
        return 0u;
    }
    if (ct->target_hit != 0 && ct->point != td_rt.dummy_wn) {
        return 0u; /* The combo can remain active on the outgoing fighter. */
    }
    if (hits < ct->hits) {
        *ct = (TDummyCounterTag){0};
    }
    if (ct->target_hit == 0) {
        ct->point = td_rt.dummy_wn;
        ct->target_hit = tdummy_cfg.ct_hit + 1;
        if (tdummy_cfg.ct_hit == TDUMMY_CT_RANDOM_HIT) {
            ct->target_hit = 1 + (int)(td_next_rand(frame) % TDUMMY_CT_RANDOM_HIT);
        }
    }
    if (hits >= ct->target_hit && ct->hits < ct->target_hit) {
        ct->delay = tdummy_cfg.ct_delay;
    } else if (ct->delay > 0) {
        ct->delay--;
    }
    ct->hits = hits;
    if (hits < ct->target_hit || ct->delay > 0) {
        return 0u;
    }
    if (ct->command == 0u) {
        slot = pick_slot_2(tdummy_cfg.ct_partner, available & MVC2_TR_CT_A1,
                          available & MVC2_TR_CT_A2, frame);
        if (slot < 0) {
            return 0u;
        }
        ct->command = slot == 0 ? JVS_B1 | JVS_B4 : JVS_B2 | JVS_B5;
        mode = tdummy_cfg.counter_tag;
        if (mode == TDUMMY_CT_RANDOM) {
            mode = TDUMMY_CT_GROUND + (int)(td_next_rand(frame) % 3u);
        }
        if (mode == TDUMMY_CT_GROUND) {
            ct->command |= JVS_DOWN;
        } else if (mode == TDUMMY_CT_SUPERJUMP) {
            ct->command |= JVS_UP;
        }
    }
    slot = (ct->command & JVS_B1) ? MVC2_TR_CT_A1 : MVC2_TR_CT_A2;
    if (!(available & (unsigned int)slot)) {
        return 0u;
    }
    return ct->command | ((available & MVC2_TR_CT_BACK_RIGHT) ? JVS_RIGHT : JVS_LEFT);
}

static uint32_t run_vcounter(const MVC2_TRAINING_SNAPSHOT* snap,
                             const MVC2_TR_FIGHTER* df,
                             const MVC2_TR_DUMMY_FIGHTER* d_extra,
                             int* out_override_dirs) {
    uint32_t fwd = 0u, back = 0u;
    *out_override_dirs = 0;

    if (tdummy_cfg.vcounter == TDUMMY_VC_OFF) {
        td_rt.vc_step = 0;
        return 0u;
    }
    if (!df->in_blockstun) {
        td_rt.vc_step = 0;
        return 0u;
    }

    if (td_rt.vc_step == 0) {
        if (d_extra->guard_timer >= 3 && df->y <= 0.5f && snap->sides[td_rt.dummy_side].gauge_level >= 1) {
            int a1 = partner_alive(snap, td_rt.dummy_side, 0);
            int a2 = partner_alive(snap, td_rt.dummy_side, 1);
            int slot = pick_slot_2(tdummy_cfg.vcounter, a1, a2, snap->frame_counter);
            if (slot >= 0) {
                td_rt.vc_btn = (slot == 0) ? JVS_B3 : JVS_B6;
                td_rt.vc_step = 1;
            }
        }
    }

    if (td_rt.vc_step >= 1 && td_rt.vc_step <= 3) {
        cmd_dirs(df, &fwd, &back);
        (void)fwd;
        *out_override_dirs = 1;
        switch (td_rt.vc_step++) {
        case 1: return back;
        case 2: return JVS_DOWN | back;
        default: return JVS_DOWN | td_rt.vc_btn;
        }
    }
    return 0u;
}

static uint32_t assist_type_dir(int target_type, int base_personal) {
    int target;
    if (target_type == TDUMMY_ATYPE_DEFAULT) {
        return 0u;
    }
    target = target_type - 1; /* 0=Alpha, 1=Beta, 2=Gamma */
    if (target == base_personal) {
        return 0u;
    }
    if (target == 0 || (base_personal == 0 && target == 1)) {
        return JVS_UP;
    }
    return JVS_DOWN;
}

static uint32_t run_assist(const MVC2_TRAINING_SNAPSHOT* snap,
                           const MVC2_TR_DUMMY_INFO* info,
                           const MVC2_TR_FIGHTER* df,
                           const MVC2_TR_DUMMY_FIGHTER* d_extra,
                           int busy_with_other,
                           int* out_override_vert) {
    *out_override_vert = 0;

    if (df->in_blockstun && !td_rt.prev_blockstun) {
        td_rt.assist_armed_block = 1;
    }
    if (df->in_hitstun && !td_rt.prev_hitstun) {
        td_rt.assist_armed_hit = 1;
    }
    td_rt.prev_blockstun = df->in_blockstun != 0;
    td_rt.prev_hitstun = df->in_hitstun != 0;

    if (tdummy_cfg.assist_slot == TDUMMY_ASSIST_OFF) {
        td_rt.assist_step = 0;
        td_rt.assist_cooldown = 0;
        td_rt.assist_armed_block = 0;
        td_rt.assist_armed_hit = 0;
        return 0u;
    }

    if (td_rt.assist_cooldown > 0) {
        td_rt.assist_cooldown--;
    }

    if (td_rt.assist_step == 2) {
        /* Release frame: clearing B3/B6 triggers partner_ck on falling edge. */
        *out_override_vert = 1;
        td_rt.assist_step = 0;
        td_rt.assist_cooldown = TD_ASSIST_COOLDOWN;
        return 0u;
    }

    if (td_rt.assist_step == 0 && !busy_with_other && td_rt.assist_cooldown == 0 &&
        df->actionable && !d_extra->incoming && !d_extra->can_air_tech && !d_extra->can_ground_tech) {
        int want_fire = 0;
        switch (tdummy_cfg.assist_trig) {
        case TDUMMY_ATRIG_ALWAYS:
            want_fire = 1;
            break;
        case TDUMMY_ATRIG_ON_BLOCK:
            if (td_rt.assist_armed_block) {
                want_fire = 1;
                td_rt.assist_armed_block = 0;
            }
            break;
        case TDUMMY_ATRIG_ON_HIT:
            if (td_rt.assist_armed_hit) {
                want_fire = 1;
                td_rt.assist_armed_hit = 0;
            }
            break;
        case TDUMMY_ATRIG_RANDOM:
            if ((td_next_rand(snap->frame_counter) % 60u) == 0u) {
                want_fire = 1;
            }
            break;
        default:
            break;
        }

        if (want_fire) {
            int r0 = partner_ready_for_assist(snap, td_rt.dummy_side, 0);
            int r1 = partner_ready_for_assist(snap, td_rt.dummy_side, 1);
            int slot = pick_slot_2(tdummy_cfg.assist_slot, r0, r1, snap->frame_counter);
            if (slot >= 0) {
                int awn = partner_work_no(snap, td_rt.dummy_side, slot);
                uint32_t dir = 0u;
                if (awn >= 0) {
                    int base = (int)info->fighters[awn].pl_personal;
                    dir = assist_type_dir(tdummy_cfg.assist_type, base);
                    if (dir != 0u && snap->sides[td_rt.dummy_side].gauge < 36 &&
                        snap->sides[td_rt.dummy_side].gauge_level == 0) {
                        dir = 0u;
                    }
                }
                td_rt.assist_slot_active = slot;
                td_rt.assist_dir_bits = dir;
                td_rt.assist_step = 1;
            }
        }
    }

    if (td_rt.assist_step == 1) {
        uint32_t btn = (td_rt.assist_slot_active == 0) ? JVS_B3 : JVS_B6;
        *out_override_vert = 1; /* Suppress crouch JVS_DOWN if dir==0 so Default/Alpha doesn't latch Down */
        td_rt.assist_step = 2;
        return td_rt.assist_dir_bits | btn;
    }

    return 0u;
}

void training_dummy_tick(void) {
    const MVC2_TRAINING_API* api;

    td_rt.frame_live = 0;

    if (isolated_session()) {
        return;
    }

    if (training_state() != MVC2_TRAINING_FIGHT) {
        if (td_rt.bypass_on) {
            training_dummy_reset_runtime(1);
        }
        return;
    }

    api = training_api();
    if (api == NULL || api->get_snapshot == NULL || api->get_dummy_info == NULL) {
        return;
    }

    if (!api->get_snapshot(&td_rt.snap) || td_rt.snap.vs_st != TD_VS_FIGHT) {
        return;
    }
    if (td_rt.snap.paused || td_rt.snap.game_stop) {
        return;
    }
    if (!api->get_dummy_info(&td_rt.info)) {
        return;
    }

    td_rt.dummy_side = (td_rt.info.dummy_side < 2) ? (int)td_rt.info.dummy_side : 1;
    td_rt.player_side = 1 - td_rt.dummy_side;
    td_rt.dummy_wn = (int)td_rt.snap.sides[td_rt.dummy_side].point_work_no;
    td_rt.opp_wn = (int)td_rt.snap.sides[td_rt.player_side].point_work_no;
    if (td_rt.dummy_wn < 0 || td_rt.dummy_wn >= 6 || td_rt.opp_wn < 0 || td_rt.opp_wn >= 6) {
        return;
    }

    td_rt.frame_live = 1;
}

void training_dummy_apply_p2_input(HOST_INPUT* in) {
    int hook_wants_bypass = 0;
    int override_dummy = 0;
    int cfg_active;
    int want_bypass;
    const MVC2_TR_FIGHTER* df;
    const MVC2_TR_FIGHTER* of;
    const MVC2_TR_DUMMY_FIGHTER* d_extra;
    int opp_attacking;
    uint32_t out_bits;
    uint32_t g_bits, pb_bits, at_bits, gt_bits, inc_bits, vc_bits, ct_bits, as_bits;
    int gtech_active = 0, inc_suppress_guard = 0, vc_override_dirs = 0, assist_override_vert = 0;
    int busy;

    if (in == NULL || isolated_session() || !td_rt.frame_live) {
        return;
    }

    if (td_hook != NULL && td_hook->step != NULL) {
        hook_wants_bypass = td_hook->step(td_hook_ctx, &td_rt.snap, &td_rt.info,
                                          td_rt.dummy_side, in->player, &override_dummy);
    }

    cfg_active = cfg_wants_bypass();
    want_bypass = (cfg_active || hook_wants_bypass) ? 1 : 0;
    sync_bypass(want_bypass);

    if (override_dummy || !cfg_active) {
        td_rt.ct = (TDummyCounterTag){0};
        return;
    }

    df = &td_rt.snap.fighters[td_rt.dummy_wn];
    of = &td_rt.snap.fighters[td_rt.opp_wn];
    d_extra = &td_rt.info.fighters[td_rt.dummy_wn];
    opp_attacking = (td_rt.info.opp_attacking != 0 || of->is_attacking != 0);

    out_bits = in->player[td_rt.dummy_side] & JVS_START;
    ct_bits = run_counter_tag(df);
    if (ct_bits != 0u) {
        in->player[td_rt.dummy_side] = out_bits | ct_bits;
        return;
    }

    at_bits = run_air_tech(&td_rt.snap, df, d_extra);
    gt_bits = run_ground_tech(&td_rt.snap, df, d_extra, &gtech_active);
    inc_bits = run_incoming(df, of, d_extra, opp_attacking, &inc_suppress_guard);
    g_bits = (inc_suppress_guard || gtech_active) ? 0u
             : run_guard(&td_rt.snap, &td_rt.info, df, of, opp_attacking);
    vc_bits = run_vcounter(&td_rt.snap, df, d_extra, &vc_override_dirs);
    pb_bits = vc_override_dirs ? 0u : run_pushblock(&td_rt.snap, d_extra);

    if (vc_override_dirs) {
        g_bits &= ~(uint32_t)(JVS_UP | JVS_DOWN | JVS_LEFT | JVS_RIGHT);
    }
    if (gtech_active) {
        out_bits |= gt_bits;
    } else if (d_extra->can_air_tech && tdummy_cfg.air_tech != TDUMMY_AIR_TECH_OFF) {
        out_bits |= at_bits;
    } else {
        out_bits |= g_bits | inc_bits | vc_bits | pb_bits;
    }

    busy = (gtech_active || vc_override_dirs || d_extra->can_air_tech || d_extra->incoming);
    as_bits = run_assist(&td_rt.snap, &td_rt.info, df, d_extra, busy, &assist_override_vert);
    if (assist_override_vert) {
        out_bits &= ~(uint32_t)(JVS_UP | JVS_DOWN | JVS_B3 | JVS_B6);
    }
    out_bits |= as_bits;

    in->player[td_rt.dummy_side] = out_bits;
}

int training_dummy_apply_char_state(int side, int kind, int a, int b) {
    const MVC2_TRAINING_API* api;
    int ok;

    if (isolated_session() || (side != 0 && side != 1)) {
        return 0;
    }
    api = training_api();
    if (api == NULL || api->set_char_state == NULL) {
        return 0;
    }
    ok = api->set_char_state(side, kind, a, b);
    return ok ? 1 : 0;
}

int training_dummy_query_char_state(int side, int kind, int* out_a, int* out_b) {
    const MVC2_TRAINING_API* api;
    if ((side != 0 && side != 1)) {
        return 0;
    }
    api = training_api();
    if (api == NULL || api->get_char_state == NULL) {
        return 0;
    }
    return api->get_char_state(side, kind, out_a, out_b) ? 1 : 0;
}

/* 1 when a character that has this state is on either team (the game's HAS_CHAR, by its pl_type ids); 1 for every state
   when the game cannot say (an older patch), so no row is hidden then */
int training_dummy_char_state_eligible(int kind) {
    static const struct { int kind, id0, id1; } who[] = {
        { MVC2_CS_RUBY_BUFF, 0x13, 0x15 },              /* Ruby Heart, Amingo */
        { MVC2_CS_UNFLY, 0x34, 0x0f },                  /* Sentinel, Doctor Doom */
        { MVC2_CS_UNFLY, 0x25, 0x26 },                  /* Dhalsim, M. Bison */
        { MVC2_CS_UNFLY, 0x2a, 0x2c },                  /* Storm, Magneto */
        { MVC2_CS_UNFLY, 0x2e, 0x33 },                  /* War Machine, Iron Man */
        { MVC2_CS_ROGUE_BUFF, 0x0a, -1 },               /* Rogue */
        { MVC2_CS_STRIDER_OUROBOROS, 0x05, -1 },        /* Strider */
        { MVC2_CS_WOLVERINE_CHARGE, 0x07, 0x39 },       /* Wolverine, Bone Wolverine */
        { MVC2_CS_JUGGERNAUT_POWERUP, 0x29, -1 },       /* Juggernaut */
        { MVC2_CS_SILVER_SAMURAI_INSTALL, 0x2f, -1 },   /* Silver Samurai */
        { MVC2_CS_ZANGIEF_MECH, 0x01, -1 },             /* Zangief */
        { MVC2_CS_COLOSSUS_ARMOR, 0x32, -1 },           /* Colossus */
        { MVC2_CS_SPIRAL_INSTALL, 0x31, -1 },           /* Spiral */
        { MVC2_CS_MORRIGAN_MIRROR, 0x03, -1 },          /* Morrigan */
    };
    const MVC2_TRAINING_API* api = training_api();
    size_t i;
    if (api == NULL || api->menu_native == NULL) {
        return 1;
    }
    for (i = 0; i < sizeof who / sizeof who[0]; i++) {
        if (who[i].kind != kind) {
            continue;
        }
        if (api->menu_native(MVC2_TR_NM_HAS_CHAR, who[i].id0, -1) > 0 ||
            (who[i].id1 >= 0 && api->menu_native(MVC2_TR_NM_HAS_CHAR, who[i].id1, -1) > 0)) {
            return 1;
        }
    }
    return 0;
}

const char* training_dummy_char_state_name(int kind) {
    if (kind < 0 || (size_t)kind >= sizeof td_cs_names / sizeof td_cs_names[0]) {
        return "UNKNOWN";
    }
    return td_cs_names[kind];
}

int training_dummy_get_opt(TDummyOpt opt) {
    int* p = opt_ptr(opt);
    return p != NULL ? *p : 0;
}

void training_dummy_set_opt(TDummyOpt opt, int val) {
    int* p = opt_ptr(opt);
    int clamped;
    if (p == NULL) {
        return;
    }
    clamped = clamp_opt(opt, val);
    if (opt >= TDUMMY_OPT_COUNTER_TAG && opt <= TDUMMY_OPT_CT_DELAY && *p != clamped) {
        td_rt.ct = (TDummyCounterTag){0};
    }
    *p = clamped;
    if (opt == TDUMMY_OPT_GUARD && clamped != TDUMMY_GUARD_OFF) {
        td_last_nonzero_guard = clamped;
    }
    persist_opt(opt, clamped);
}

void training_dummy_cycle_opt(TDummyOpt opt, int delta) {
    int count = training_dummy_opt_count(opt);
    int cur;
    if (count <= 0) {
        return;
    }
    cur = training_dummy_get_opt(opt);
    cur = ((cur + delta) % count + count) % count;
    training_dummy_set_opt(opt, cur);
}

int training_dummy_opt_enabled(TDummyOpt opt) {
    return opt < TDUMMY_OPT_CT_PARTNER || opt > TDUMMY_OPT_CT_DELAY ||
           tdummy_cfg.counter_tag != TDUMMY_CT_OFF;
}

int training_dummy_opt_count(TDummyOpt opt) {
    int count = 0;
    if (opt == TDUMMY_OPT_CT_DELAY) {
        return TDUMMY_CT_MAX_DELAY + 1;
    }
    (void)opt_label_table(opt, &count);
    return count;
}

const char* training_dummy_opt_name(TDummyOpt opt) {
    if (opt < 0 || opt >= TDUMMY_OPT_COUNT) {
        return "";
    }
    return td_opt_names[opt];
}

const char* training_dummy_opt_value_label(TDummyOpt opt, int val) {
    static char delay[16];
    int count = 0;
    if (opt == TDUMMY_OPT_CT_DELAY) {
        snprintf(delay, sizeof delay, "%d", clamp_opt(opt, val));
        return delay;
    }
    const char* const* tbl = opt_label_table(opt, &count);
    if (tbl == NULL || val < 0 || val >= count) {
        return "";
    }
    return tbl[val];
}

int training_dummy_bypass_active(void) {
    return td_rt.bypass_on;
}

void training_dummy_set_hook(const TrainingDummyHook* hook, void* ctx) {
    td_hook = hook;
    td_hook_ctx = ctx;
}

static void toast_slot(int slot) {
    char msg[48];
    int n = training_dummy_rec_slot_frames(slot);
    if (n > 0) {
        snprintf(msg, sizeof msg, "DUMMY SLOT %d (%dF)", slot + 1, n);
    } else {
        snprintf(msg, sizeof msg, "DUMMY SLOT %d (EMPTY)", slot + 1);
    }
    training_toast(msg);
}

static void toggle_guard_hotkey(void) {
    char msg[48];
    if (tdummy_cfg.guard != TDUMMY_GUARD_OFF) {
        td_last_nonzero_guard = tdummy_cfg.guard;
        training_dummy_set_opt(TDUMMY_OPT_GUARD, TDUMMY_GUARD_OFF);
    } else {
        int next = (td_last_nonzero_guard > TDUMMY_GUARD_OFF && td_last_nonzero_guard < TDUMMY_GUARD_COUNT)
                       ? td_last_nonzero_guard
                       : TDUMMY_GUARD_STAND;
        training_dummy_set_opt(TDUMMY_OPT_GUARD, next);
    }
    snprintf(msg, sizeof msg, "DUMMY GUARD: %s",
             training_dummy_opt_value_label(TDUMMY_OPT_GUARD, tdummy_cfg.guard));
    training_toast(msg);
}

int training_dummy_key(int scancode, int ctrl_held, int repeat) {
    if (repeat || !ctrl_held || isolated_session() || training_state() != MVC2_TRAINING_FIGHT) {
        return 0;
    }
    if (scancode == TRK_REC) {
        training_dummy_rec_toggle_record();
        return 1;
    }
    if (scancode == TRK_PLAY) {
        TDRecState was = training_dummy_rec_state();
        TDRecState now = (TDRecState)training_dummy_rec_toggle_play();
        if (now == TDREC_PLAYING) {
            char msg[48];
            int slot = training_dummy_rec_playing_slot();
            snprintf(msg, sizeof msg, "PLAY SLOT %d", (slot >= 0 ? slot : tdrec_cfg.active_slot) + 1);
            training_toast(msg);
        } else if (was == TDREC_PLAYING) {
            training_toast("PLAY STOP");
        } else if (was == TDREC_IDLE) {
            char msg[48];
            snprintf(msg, sizeof msg, "SLOT %d EMPTY", tdrec_cfg.active_slot + 1);
            training_toast(msg);
        }
        return 1;
    }
    if (scancode == TRK_DSLOT_PREV) {
        training_dummy_rec_cycle_opt(TDREC_OPT_SLOT, -1);
        toast_slot(tdrec_cfg.active_slot);
        return 1;
    }
    if (scancode == TRK_DSLOT_NEXT) {
        training_dummy_rec_cycle_opt(TDREC_OPT_SLOT, 1);
        toast_slot(tdrec_cfg.active_slot);
        return 1;
    }
    if (scancode == TRK_DGUARD) {
        toggle_guard_hotkey();
        return 1;
    }
    return 0;
}

int training_dummy_action(const char* name) {
    if (name == NULL || isolated_session() || training_state() != MVC2_TRAINING_FIGHT) {
        return 0;
    }
    if (strcmp(name, "drec") == 0) {
        return training_dummy_key(TRK_REC, 1, 0);
    }
    if (strcmp(name, "dplay") == 0) {
        return training_dummy_key(TRK_PLAY, 1, 0);
    }
    if (strcmp(name, "dslot-") == 0 || strcmp(name, "dslotprev") == 0) {
        return training_dummy_key(TRK_DSLOT_PREV, 1, 0);
    }
    if (strcmp(name, "dslot+") == 0 || strcmp(name, "dslotnext") == 0) {
        return training_dummy_key(TRK_DSLOT_NEXT, 1, 0);
    }
    if (strcmp(name, "dguard") == 0) {
        return training_dummy_key(TRK_DGUARD, 1, 0);
    }
    if (strcmp(name, "dstop") == 0) {
        training_dummy_rec_stop();
        return 1;
    }
    if (strcmp(name, "dclear") == 0) {
        training_dummy_rec_slot_clear(tdrec_cfg.active_slot);
        return 1;
    }
    if (strcmp(name, "dtrig") == 0) {
        training_dummy_rec_cycle_opt(TDREC_OPT_TRIGGER, 1);
        return 1;
    }
    if (strcmp(name, "dmode") == 0) {
        training_dummy_rec_cycle_opt(TDREC_OPT_MODE, 1);
        return 1;
    }
    if (strcmp(name, "dtiming") == 0) {
        training_dummy_rec_cycle_opt(TDREC_OPT_TIMING, 1);
        return 1;
    }
    {
        int side = 0, kind = 0, a = 0;
        if (sscanf(name, "dcs_%d_%d_%d", &side, &kind, &a) == 3) {
            return training_dummy_apply_char_state(side, kind, a, 0);
        }
    }
    return 0;
}

int training_dummy_has_hud(void) {
    if (isolated_session() || training_state() != MVC2_TRAINING_FIGHT) {
        return 0;
    }
    if (training_dummy_rec_state() != TDREC_IDLE || training_dummy_rec_trigger_pending()) {
        return 1;
    }
    if (tdrec_cfg.trigger != TDREC_TRIG_MANUAL) {
        return 1;
    }
    return cfg_wants_bypass() || td_rt.bypass_on;
}

static uint32_t td_blend_px(uint32_t dst, uint32_t src) {
    uint32_t a = (src >> 24) & 0xFFu;
    uint32_t inv;
    if (a == 0u) {
        return dst;
    }
    if (a == 255u) {
        return src;
    }
    inv = 255u - a;
    return 0xFF000000u |
           ((((((dst >> 16) & 0xFFu) * inv + ((src >> 16) & 0xFFu) * a) / 255u) & 0xFFu) << 16) |
           ((((((dst >> 8) & 0xFFu) * inv + ((src >> 8) & 0xFFu) * a) / 255u) & 0xFFu) << 8) |
           ((((dst & 0xFFu) * inv + (src & 0xFFu) * a) / 255u) & 0xFFu);
}

static void td_draw_pill(uint32_t* argb, int w, int h, int x, int y, int bw, int bh,
                         uint32_t fill_col, uint32_t edge_col) {
    int ry, rx;
    int cx0 = x < 0 ? 0 : x;
    int cy0 = y < 0 ? 0 : y;
    int cx1 = (x + bw) > w ? w : (x + bw);
    int cy1 = (y + bh) > h ? h : (y + bh);
    if (cx0 >= cx1 || cy0 >= cy1) {
        return;
    }
    for (ry = cy0; ry < cy1; ry++) {
        uint32_t* row = argb + (size_t)ry * (size_t)w;
        int is_edge_y = (ry == y || ry == y + bh - 1);
        for (rx = cx0; rx < cx1; rx++) {
            uint32_t c = (is_edge_y || rx == x || rx == x + bw - 1) ? edge_col : fill_col;
            row[rx] = td_blend_px(row[rx], c);
        }
    }
}

void training_dummy_draw_hud(uint32_t* argb, int w, int h) {
    char pill[64];
    uint32_t edge_col = 0xEE58B8FFu;
    uint32_t text_col = 0xFFB8E4FFu;
    TDRecState st;
    int tw, bw, bh, bx, by;

    if (argb == NULL || w <= 0 || h <= 0 || !training_dummy_has_hud()) {
        return;
    }

    st = training_dummy_rec_state();
    if (st == TDREC_RECORDING) {
        int slot = training_dummy_rec_playing_slot();
        int cur = training_dummy_rec_cursor();
        snprintf(pill, sizeof pill, "[DUMMY REC S%d %dF]", (slot >= 0 ? slot : tdrec_cfg.active_slot) + 1, cur);
        edge_col = 0xEEFF4040u;
        text_col = 0xFFFF8888u;
    } else if (st == TDREC_PLAYING) {
        int slot = training_dummy_rec_playing_slot();
        int cur = training_dummy_rec_cursor();
        int total = training_dummy_rec_play_len();
        snprintf(pill, sizeof pill, "[DUMMY PLAY S%d %d/%d]", (slot >= 0 ? slot : tdrec_cfg.active_slot) + 1, cur, total);
        edge_col = 0xEE40E878u;
        text_col = 0xFF88FFAAu;
    } else if (training_dummy_rec_trigger_pending()) {
        snprintf(pill, sizeof pill, "[DUMMY REV ARMED: %s]",
                 training_dummy_rec_opt_value_label(TDREC_OPT_TRIGGER, tdrec_cfg.trigger));
        edge_col = 0xEEFFB838u;
        text_col = 0xFFFFD870u;
    } else if (tdummy_cfg.guard != TDUMMY_GUARD_OFF) {
        if (tdrec_cfg.trigger != TDREC_TRIG_MANUAL) {
            snprintf(pill, sizeof pill, "[DUMMY: GUARD %s + REV]",
                     training_dummy_opt_value_label(TDUMMY_OPT_GUARD, tdummy_cfg.guard));
        } else {
            snprintf(pill, sizeof pill, "[DUMMY: GUARD %s]",
                     training_dummy_opt_value_label(TDUMMY_OPT_GUARD, tdummy_cfg.guard));
        }
    } else if (tdrec_cfg.trigger != TDREC_TRIG_MANUAL) {
        snprintf(pill, sizeof pill, "[DUMMY REV: %s]",
                 training_dummy_rec_opt_value_label(TDREC_OPT_TRIGGER, tdrec_cfg.trigger));
        edge_col = 0xEEFFB838u;
        text_col = 0xFFFFD870u;
    } else if (tdummy_cfg.pushblock != TDUMMY_PB_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: PB %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_PUSHBLOCK, tdummy_cfg.pushblock));
    } else if (tdummy_cfg.air_tech != TDUMMY_AIR_TECH_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: AIR TECH %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_AIR_TECH, tdummy_cfg.air_tech));
    } else if (tdummy_cfg.ground_tech != TDUMMY_GROUND_TECH_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: GND TECH %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_GROUND_TECH, tdummy_cfg.ground_tech));
    } else if (tdummy_cfg.incoming != TDUMMY_INC_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: INCOMING %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_INCOMING, tdummy_cfg.incoming));
    } else if (tdummy_cfg.vcounter != TDUMMY_VC_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: V-COUNTER %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_VCOUNTER, tdummy_cfg.vcounter));
    } else if (tdummy_cfg.assist_slot != TDUMMY_ASSIST_OFF) {
        snprintf(pill, sizeof pill, "[DUMMY: ASSIST %s]",
                 training_dummy_opt_value_label(TDUMMY_OPT_ASSIST_SLOT, tdummy_cfg.assist_slot));
    } else {
        snprintf(pill, sizeof pill, "[DUMMY: BYPASS]");
    }

    tw = menu_text_width(pill, 1);
    bw = tw + 10;
    bh = 11;
    bx = (w - bw) / 2;
    by = h - 14;
    if (bx < 2) {
        bx = 2;
    }
    if (by < 2) {
        by = 2;
    }
    td_draw_pill(argb, w, h, bx, by, bw, bh, 0xCC101420u, edge_col);
    menu_text(argb, w, h, bx + 5, by + 2, pill, text_col, 1);
}
