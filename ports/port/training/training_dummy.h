/*
 * training_dummy.h  Part 4 Milestone 2: Scripted P2 training dummy controller & character state manager
 */

#ifndef MVC2_TRAINING_DUMMY_H
#define MVC2_TRAINING_DUMMY_H

#include <stdint.h>
#include "mvc2_training_api.h"
#include "naomi_input.h"

typedef enum TDummyGuard {
    TDUMMY_GUARD_OFF = 0,
    TDUMMY_GUARD_STAND,
    TDUMMY_GUARD_CROUCH,
    TDUMMY_GUARD_AUTO,
    TDUMMY_GUARD_AFTER_FIRST_STAND,
    TDUMMY_GUARD_AFTER_FIRST_CROUCH,
    TDUMMY_GUARD_COUNT
} TDummyGuard;

typedef enum TDummyPushblock {
    TDUMMY_PB_OFF = 0,
    TDUMMY_PB_INSTANT,
    TDUMMY_PB_LATE,
    TDUMMY_PB_RANDOM,
    TDUMMY_PB_RED,          /* the Red Pushblock (LP+HP+LK) on the first chance; an ordinary one without a gauge level */
    TDUMMY_PB_COUNT
} TDummyPushblock;

typedef enum TDummyAirTech {
    TDUMMY_AIR_TECH_OFF = 0,
    TDUMMY_AIR_TECH_FORWARD,
    TDUMMY_AIR_TECH_BACK,
    TDUMMY_AIR_TECH_RANDOM,
    TDUMMY_AIR_TECH_COUNT
} TDummyAirTech;

typedef enum TDummyGroundTech {
    TDUMMY_GROUND_TECH_OFF = 0,
    TDUMMY_GROUND_TECH_ROLL,
    TDUMMY_GROUND_TECH_RANDOM,
    TDUMMY_GROUND_TECH_COUNT
} TDummyGroundTech;

typedef enum TDummyIncoming {
    TDUMMY_INC_OFF = 0,
    TDUMMY_INC_BLOCK,
    TDUMMY_INC_ROLL,
    TDUMMY_INC_ATTACK,
    TDUMMY_INC_COUNT
} TDummyIncoming;

typedef enum TDummyVcounter {
    TDUMMY_VC_OFF = 0,
    TDUMMY_VC_A1,
    TDUMMY_VC_A2,
    TDUMMY_VC_RANDOM,
    TDUMMY_VC_COUNT
} TDummyVcounter;

typedef enum TDummyAssistSlot {
    TDUMMY_ASSIST_OFF = 0,
    TDUMMY_ASSIST_A1,
    TDUMMY_ASSIST_A2,
    TDUMMY_ASSIST_RANDOM,
    TDUMMY_ASSIST_COUNT
} TDummyAssistSlot;

typedef enum TDummyAssistType {
    TDUMMY_ATYPE_DEFAULT = 0,
    TDUMMY_ATYPE_ALPHA,
    TDUMMY_ATYPE_BETA,
    TDUMMY_ATYPE_GAMMA,
    TDUMMY_ATYPE_COUNT
} TDummyAssistType;

typedef enum TDummyAssistTrig {
    TDUMMY_ATRIG_ALWAYS = 0,
    TDUMMY_ATRIG_ON_BLOCK,
    TDUMMY_ATRIG_ON_HIT,
    TDUMMY_ATRIG_RANDOM,
    TDUMMY_ATRIG_COUNT
} TDummyAssistTrig;

enum { TDUMMY_CT_OFF, TDUMMY_CT_GROUND, TDUMMY_CT_INCOMING, TDUMMY_CT_SUPERJUMP, TDUMMY_CT_RANDOM };
enum { TDUMMY_CT_MAX_DELAY = 200, TDUMMY_CT_RANDOM_HIT = 10 };
enum { TR_GAUGE_NORMAL, TR_GAUGE_REFILL, TR_GAUGE_INFINITE, TR_GAUGE_COUNT };

int training_fight_gauge(void);
int training_fight_limitless(void);
void training_fight_set_gauge(int mode);
void training_fight_set_limitless(int on);
void training_fight_sync(int entering);

typedef enum TDummyOpt {
    TDUMMY_OPT_GUARD = 0,
    TDUMMY_OPT_PUSHBLOCK,
    TDUMMY_OPT_AIR_TECH,
    TDUMMY_OPT_GROUND_TECH,
    TDUMMY_OPT_INCOMING,
    TDUMMY_OPT_VCOUNTER,
    TDUMMY_OPT_COUNTER_TAG,
    TDUMMY_OPT_CT_PARTNER,
    TDUMMY_OPT_CT_HIT,
    TDUMMY_OPT_CT_DELAY,
    TDUMMY_OPT_ASSIST_SLOT,
    TDUMMY_OPT_ASSIST_TYPE,
    TDUMMY_OPT_ASSIST_TRIG,
    TDUMMY_OPT_COUNT
} TDummyOpt;

typedef struct TrainingDummyConfig {
    int guard;
    int pushblock;
    int air_tech;
    int ground_tech;
    int incoming;
    int vcounter;
    int counter_tag;
    int ct_partner;
    int ct_hit;
    int ct_delay;
    int assist_slot;
    int assist_type;
    int assist_trig;
} TrainingDummyConfig;

/* Extension hook for Milestone 3 (dummy recording / slot playback / wakeup & block reversals). */
typedef struct TrainingDummyHook {
    /* Runs once per stepped live MVC2_TRAINING_FIGHT frame (not paused / not game_stop).
       Returns non-zero if dummy bypass must remain enabled.
       May modify in_out_player_bits[0..1] (e.g., player-as-dummy recording or playback/reversal),
       and set *out_override_dummy = 1 to suppress scripted dummy logic for this frame. */
    int  (*step)(void* ctx,
                 const MVC2_TRAINING_SNAPSHOT* snap,
                 const MVC2_TR_DUMMY_INFO* info,
                 int dummy_side,
                 uint32_t* in_out_player_bits,
                 int* out_override_dummy);
    /* Called on reset / savestate load / leaving training fight / shutdown. */
    void (*reset)(void* ctx, int leaving_fight);
} TrainingDummyHook;

extern TrainingDummyConfig tdummy_cfg;

void training_dummy_init(void);
void training_dummy_shutdown(void);
void training_dummy_set_defaults(void);
void training_dummy_set_persist(int on);
/* the training settings are saved to mvc2.cfg and loaded from it only when asked to (training_dummy_set_persist): a
   normal run, and a test run that sets MVC2_TRAINING_PERSIST */
int  training_dummy_persist_enabled(void);
void training_fight_stored(int* gauge, int* limitless);

/* Reset transient multi-frame dummy sequences & edge detectors.
   leaving_fight!=0 also disables dummy bypass cleanly when exiting MVC2_TRAINING_FIGHT. */
void training_dummy_reset_runtime(int leaving_fight);

/* Frame tick & P2 input synthesis. Must only run during live stepped frames (never playback/replay/netplay). */
void training_dummy_tick(void);
void training_dummy_apply_p2_input(HOST_INPUT* in);

/* Character-specific state wrapper (ABI 5 set_char_state / get_char_state). */
int  training_dummy_apply_char_state(int side, int kind, int a, int b);
int  training_dummy_query_char_state(int side, int kind, int* out_a, int* out_b);
const char* training_dummy_char_state_name(int kind);
int  training_dummy_char_state_eligible(int kind);   /* 1 when a character with that state is on either team */

/* Option inspection / mutation helpers for UI & CLI tests. */
int         training_dummy_get_opt(TDummyOpt opt);
void        training_dummy_set_opt(TDummyOpt opt, int val);
void        training_dummy_cycle_opt(TDummyOpt opt, int delta);
int         training_dummy_opt_count(TDummyOpt opt);
int         training_dummy_opt_enabled(TDummyOpt opt);
const char* training_dummy_opt_name(TDummyOpt opt);
const char* training_dummy_opt_value_label(TDummyOpt opt, int val);
int         training_dummy_bypass_active(void);

void training_dummy_set_hook(const TrainingDummyHook* hook, void* ctx);

/* Hotkeys, MVC2_TRAINING_KEYS actions, and live HUD indicator (isolated from playback/replay/netplay). */
int  training_dummy_key(int scancode, int ctrl_held, int repeat);
int  training_dummy_action(const char* name);
int  training_dummy_has_hud(void);
void training_dummy_draw_hud(uint32_t* argb, int w, int h);

/* --dummy-check CLI verification suite */
int  training_dummy_run_check_cli(void);
/* canonical boot into a training fight with exact 3v3 teams (shared by the --dummy-check and --movelist-check suites); 0 = ok */
int  dummy_check_boot_teams(const int p1_team[3], const int p2_team[3]);

#endif
