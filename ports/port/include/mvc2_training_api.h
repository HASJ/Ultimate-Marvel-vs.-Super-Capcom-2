/*
 * mvc2_training_api.h  Training mode bridge between Dreamcast game module and host
 */

#ifndef MVC2_TRAINING_API_H
#define MVC2_TRAINING_API_H

#include <stddef.h>

/* The patch ABI the host and the patches built from this tree speak: dc_game.dll's mvc2_patch_abi() returns it (the
   text gen_patch_api prints). The host loads a patch of any lower number and trims what that number lacks
   (patch_dll_activate in port/sys/patch_dll.c); a step is a row of its table. The layout rule, from ABI 13:
     - a struct that an entry fills never changes again (its size is pinned below, and a patch reports it through
       `sizes`). A new layout is a new entry that takes the caller's buffer size; the old entry keeps its layout, or
       becomes NULL (a host reads a NULL entry as "none": no displays, no dummy);
     - every member added to HOST_PROGRAM, MVC2_MATCH_API or MVC2_TRAINING_API gets an ABI step (this number and the
       history in the thunk text of tools/c/cmd/gen_patch_api.c) and a row of the table in patch_dll.c;
     - an exe older than the patch it loads cannot be protected by anything in the exe: the patch's get_snapshot
       writes its own size into the caller's buffer, so this rule is the only protection. */
#define MVC2_PATCH_ABI 15

#define MVC2_TRAINING_OFF   0   /* not training mode's play scene */
#define MVC2_TRAINING_MODE  1   /* training mode: select, loading, intro, native pause */
#define MVC2_TRAINING_FIGHT 2   /* training fight live: tools may act */

#define MVC2_TRAINING_PLACE_CENTER 0
#define MVC2_TRAINING_PLACE_LEFT   1
#define MVC2_TRAINING_PLACE_RIGHT  2

#define MVC2_TR_MAX_BOXES 160

typedef enum MVC2_TR_BOX_KIND {
    MVC2_TR_BOX_HURT      = 0,  /* body_box0..3 */
    MVC2_TR_BOX_ATCK      = 1,  /* atck_box, positive atck_box2 */
    MVC2_TR_BOX_THROW     = 2,  /* negative atck_box2 (& BOX_MASK) */
    MVC2_TR_BOX_CATCH     = 3,  /* catch_box, positive catch_box2 */
    MVC2_TR_BOX_PUSH      = 4,  /* PUSH_BOX + pl_stance */
    MVC2_TR_BOX_PROJ_ATCK = 5,  /* CHAIN_SHL / CHAIN_SHL_ST / CHAIN_PLS / CHAIN_PLS_ST attack box */
    MVC2_TR_BOX_PROJ_HURT = 6   /* CHAIN_SHL / CHAIN_SHL_ST / CHAIN_PLS / CHAIN_PLS_ST body box */
} MVC2_TR_BOX_KIND;

typedef struct MVC2_TR_BOX {
    float x0, y0, x1, y1;    /* projected virtual 640x480 screen coordinates (extends into 16:9 wings) */
    unsigned char kind;      /* MVC2_TR_BOX_KIND */
    unsigned char side;      /* 0 = P1, 1 = P2 */
    unsigned char work_no;   /* 0..5 for fighters or projectile owner, 255 if unowned */
    unsigned char active;    /* non-zero if box is currently live in collision checks */
    unsigned short flags;    /* upper box type bits / metadata */
    unsigned short reserved;
} MVC2_TR_BOX;

typedef struct MVC2_TR_FIGHTER {
    unsigned char active_slot;       /* be_flag != 0 */
    unsigned char side;              /* 0 or 1 */
    unsigned char work_no;           /* 0..5 */
    unsigned char team_no;           /* 0 = point, 1 = assist 1, 2 = assist 2 */
    unsigned char char_no;           /* pl_type character id */
    signed char   dir;               /* pl_dir (1 = right, 0 = left) */
    unsigned char routine_0;
    unsigned char routine_1;
    unsigned char act_st;            /* N_* act state */
    unsigned char team_type;         /* N_CHANGE team move kind (8 = assist/tag) */
    unsigned char atck_no;
    unsigned char actionable;        /* point character can act freely right now */
    unsigned char in_hitstop;        /* hit_stop != 0 */
    unsigned char in_hitstun;        /* routine_1 == PL_DAMAGE || PL_CAUGHT */
    unsigned char in_blockstun;      /* N_GUARD / N_AIR_GUARD with guard_timer > 0 */
    unsigned char is_attacking;      /* in an attack / throw / assist-attack state */
    unsigned char has_atck_box;      /* active attack or throw box on fighter this frame */
    unsigned char has_proj_box;      /* active projectile/effect attack box owned by work_no */
    unsigned char gb_used;           /* ground bounce used in current combo (v0.5) */
    unsigned char wb_used;           /* wall bounce used in current combo (v0.5) */
    unsigned char active_tag_lockout;/* active-tag re-tag lockout active */
    unsigned char counter_tag_used;  /* counter-tag already spent this match */
    unsigned char cg_atck_flag;
    unsigned char dm_flag;
    short         vital;
    short         vital_red;
    short         vital_red_wait;    /* >0 while assist/partner cooldown runs */
    float         x, y;              /* stage coordinates */
    unsigned short anim_no;          /* the animation pl_char_set() last set: group << 8 | number (CHAR_NO). A chained normal is
                                        a new animation; a later atck_no change inside one animation keeps the same value */
    unsigned char shot_dash_cnt;     /* Morrigan (char_no 3) only, else 0: the dash cancels out of her shot moves made in this combo (PL03_SHOT_DASH_COMBO_MAX is the limit) */
    unsigned char pds_n;             /* PDS (src/pl_pds.c): the moves the combo on this fighter has used, 0 to MVC2_TR_PDS_MAX */
    struct MVC2_TR_PDS {
        unsigned char char_no;       /* the attacker's character */
        unsigned char group;         /* the move's group, special sp_type, or row atck_no */
        unsigned char cnt;           /* its uses in the combo */
        unsigned char pct;           /* the percent of damage its latest use dealt */
        unsigned char free_uses;     /* the uses that keep every property */
        unsigned char lost;          /* what its latest use lost (MVC2_TR_PDS_* bits) */
        unsigned char kind;          /* 1: hit row (atck_no), 2: special (sp_type), 3: explicit group */
    } pds[6];
    /* The two bytes the struct's tail padding held (the size is still 88: the layout rule above): the game's own flags,
       copied as they stand each frame (src/dc/training_api.c, dc_training_get_snapshot). 0 from a patch built before them. */
    unsigned char nml_chained;       /* PLAYER_WORK.nml_chained (src/pl_act.c, pl_nml_atck_ck): 1 when the normal under way was entered by a chain
                                        or a rule's cancel out of another normal, 0 when it was started from neutral. Written as each normal
                                        starts (not by a command normal) and kept after it, so read it while act_st is N_NML_ATCK; a chain is the
                                        frame act_st is N_NML_ATCK with this 1 and anim_no new */
    unsigned char hop_active;        /* PLAYER_WORK.hop_active (src/pl_sub.c, pl_hop_ck): 1 from the frame a Super Hop's rise stop starts (a super
                                        jump with down held, past the minimum height); cleared by a hit, a throw and the next rise, not by landing
                                        alone, so count hops as its 0 to 1 edges. 0 otherwise. PLAYER_WORK.hop_stop_cnt is not carried */
} MVC2_TR_FIGHTER;

#define MVC2_TR_PDS_MAX        6
#define MVC2_TR_PDS_NO_BOUNCE  0x01  /* its ground or wall bounce */
#define MVC2_TR_PDS_NO_HARD    0x02  /* its hard knockdown is a soft one */
#define MVC2_TR_PDS_TECH       0x04  /* the air recovery it refused is allowed */
#define MVC2_TR_PDS_STUN_MASK  0x30  /* its hit stun cut 1, 2 or 3 times (to 3/4, 1/2, 1/4) */
#define MVC2_TR_PDS_STUN_SHIFT 4
#define MVC2_TR_PDS_EXEMPT     0x40  /* past its free uses, but an exempt install kept its properties */
#define MVC2_TR_PDS_END        0x80  /* it no longer combos */

/* MVC2_TR_SIDE.point_air_used: the game's own counts of the jump under way, kept as they are after the landing until the next
   jump or flight clears them, so read it with the point in the air. A count of more than 3 is given as 3 */
#define MVC2_TR_AIR_DASHES(u)   ((u) & 3)         /* air dashes made (jump_dash_cnt; none is counted in flight). Everyone has 1, Morrigan 3 */
#define MVC2_TR_AIR_JUMPS(u)    (((u) >> 2) & 3)  /* double and triple jumps made (air_jump_cnt) */
#define MVC2_TR_AIR_SPECIALS(u) (((u) >> 4) & 3)  /* air specials made (jump_com_cnt) */
#define MVC2_TR_AIR_NO_PUNCH    0x40              /* no punch left in this jump (jump_atk_cnt) */
#define MVC2_TR_AIR_NO_KICK     0x80              /* no kick left in this jump */

typedef struct MVC2_TR_SIDE {
    unsigned char point_work_no;     /* team_w[side][0]->work_no */
    unsigned char assist1_work_no;   /* team_w[side][1]->work_no */
    unsigned char assist2_work_no;   /* team_w[side][2]->work_no */
    unsigned char counter_tags_left; /* living partners with !counter_tag_used */
    unsigned char active_tag_pending;/* active-tag transition pending */
    unsigned char hyper_chain_cnt;
    unsigned char last_hit_chip;     /* 1 if last_hit_damage was chip */
    unsigned char point_air_used;    /* what the point has used of this jump, MVC2_TR_AIR_* (a spare byte before: 0 from an older patch) */
    short         combo_count;       /* vs_sys_work.combo_total[side] */
    short         combo_damage;      /* accumulated actual damage in current/last combo */
    short         last_hit_damage;   /* last single hit damage dealt */
    short         damage_scale_pct;  /* next-hit normal combo scaling % on opponent */
    short         gauge;             /* 0..144 within level */
    short         gauge_level;       /* 0..5 */
} MVC2_TR_SIDE;

typedef struct MVC2_TRAINING_SNAPSHOT {
    unsigned int  frame_counter;     /* Sys->game_timer0 */
    unsigned char vs_st;             /* vs_sys_work.vs_st (VS_FIGHT = 4) */
    unsigned char game_stop;         /* vs_sys_work.game_stop */
    unsigned char hyper_stop;        /* any fighter hyper_stop_flag or super freeze */
    unsigned char paused;            /* pause_work.pause_flag != 0 */
    MVC2_TR_SIDE  sides[2];
    MVC2_TR_FIGHTER fighters[6];     /* indexed by work_no (0..5) */
    int           box_count;
    MVC2_TR_BOX   boxes[MVC2_TR_MAX_BOXES];
} MVC2_TRAINING_SNAPSHOT;

/* These layouts never change: a host reads what a patch fills with its own copy of them (the layout rule above), so a
   changed layout is a new entry (and a new struct) and not an edit of one of these. The members are chars, shorts,
   ints and floats, so the sizes hold on every host. */
_Static_assert(sizeof(MVC2_TR_BOX) == 24, "MVC2_TR_BOX never changes");
_Static_assert(sizeof(MVC2_TR_FIGHTER) == 88, "MVC2_TR_FIGHTER never changes");
_Static_assert(offsetof(MVC2_TR_FIGHTER, nml_chained) == 86 && offsetof(MVC2_TR_FIGHTER, hop_active) == 87,
               "nml_chained and hop_active are the last two bytes of the 88");
_Static_assert(sizeof(MVC2_TR_SIDE) == 20, "MVC2_TR_SIDE never changes");
_Static_assert(offsetof(MVC2_TR_SIDE, point_air_used) == 7, "point_air_used is the byte that was spare");
_Static_assert(sizeof(MVC2_TRAINING_SNAPSHOT) == 4420, "MVC2_TRAINING_SNAPSHOT never changes");

typedef struct MVC2_TRAINING_POINTS {
    float x[2], y[2];               /* point character of side 0 and side 1 */
    float stage_left, stage_right;  /* scr_work.stage_left / stage_right */
    signed char dir[2];             /* each point character's pl_dir (1 = right) */
} MVC2_TRAINING_POINTS;

typedef struct MVC2_TR_DUMMY_FIGHTER {
    unsigned char pl_stance;
    unsigned char dm_no;
    unsigned char change_type;
    unsigned char routine_2;
    unsigned char incoming;         /* 1 while jumping in as incoming replacement */
    unsigned char can_pushblock;    /* guard_back_flag > 0 && guard_timer > 0 */
    unsigned char can_air_tech;
    unsigned char can_ground_tech;
    signed char   pl_personal;      /* assist type 0..2 (alpha/beta/gamma) */
    unsigned char reserved[3];      /* [0]: 21 while the fighter is in a hard knockdown: a reaction that ends lying down (dm_no 2, 4, 7, 10 or 17, or 1 with its air recovery refused) with no ground recovery (ukemi_flag 0), whatever took it (the hit row's own reaction 21, a rule table, a move's own code), or a bounce that ends hard; otherwise 0 */
    short         guard_timer;
    short         hit_stop;
    unsigned short down_timer;
    short         recover_timer;
    short         anim_remain;      /* read-only remaining frames in current non-looping animation, capped at 120 */
    short         stun_remain;      /* estimated exact remaining frames until actionable, or -1 if unknown/air-juggle */
} MVC2_TR_DUMMY_FIGHTER;

enum {
    MVC2_TR_CT_A1 = 1,
    MVC2_TR_CT_A2 = 2,
    MVC2_TR_CT_BACK_RIGHT = 4
};

typedef struct MVC2_TR_DUMMY_INFO {
    unsigned char dummy_side;
    unsigned char player_side;
    unsigned char opp_attacking;
    unsigned char counter_tag;    /* MVC2_TR_CT_* for the dummy point, zero in old patches */
    MVC2_TR_DUMMY_FIGHTER fighters[6];
} MVC2_TR_DUMMY_INFO;

_Static_assert(sizeof(MVC2_TR_DUMMY_INFO) == 148, "MVC2_TR_DUMMY_INFO never changes (see the layout rule above)");

/* ABI 15: the punish and the phase of each fighter's own attack (get_punish_info; src/pl_punish.c). A new entry with its own
   structs, as the layout rule asks: the snapshot above is unchanged. Never changes. */
enum {
    MVC2_TR_PHASE_NONE = 0,     /* not in an attack of its own (the point's normals, specials, hyper combos, command normals and assist call) */
    MVC2_TR_PHASE_STARTUP = 1,  /* before the attack's first box: a hit now is a counter hit */
    MVC2_TR_PHASE_ACTIVE = 2,   /* first attack box to the last frame that can hit, the gaps of a multi-hit move included: a counter hit */
    MVC2_TR_PHASE_RECOVERY = 3  /* ATE or the unmarked tail after ATK or ATE in this move. A combo opener now is a punish */
};
enum {
    MVC2_TR_INV_STRIKE = 1,     /* MVC2_TR_PUNISH_FIGHTER.invincible: no hurt box now, nothing can hit it */
    MVC2_TR_INV_NO_THROW = 2    /* no live catch box now, no throw can take it */
};
#define MVC2_TR_INV_UNKNOWN 255 /* invuln_left: invincible and the frames left cannot be told */
#define MVC2_TR_RISKY_MIN 20    /* a move is risky from this many frames of recovery (PUNISH_RISKY_MIN, include/pl_punish.h) */

typedef struct MVC2_TR_PUNISH_FIGHTER {
    unsigned char  phase;           /* MVC2_TR_PHASE_* */
    unsigned char  risky;           /* 1 when the move under way has MVC2_TR_RISKY_MIN frames of recovery or more (its animation's frames after the last that can hit, or the recovery's length so far if more); 0 in no phase */
    unsigned char  invincible;      /* MVC2_TR_INV_* bits */
    unsigned char  invuln_left;     /* frames of MVC2_TR_INV_STRIKE left (from the animation's frames without a body box, a PBGC or a throw's protection), 0 when it is off, MVC2_TR_INV_UNKNOWN when its end cannot be told */
    unsigned short recovery_elapsed;/* frames the recovery has lasted, this one included (not counting hit stop); 0 outside it */
    unsigned short recovery_left;   /* consecutive ATE frames left in the animation including this one. An unmarked tail gives 1, outside recovery 0 */
    unsigned short recovery_total;  /* larger of the animation's ATE count and elapsed + left counting this frame once. 0 in no phase */
    /* The PBGC, the pushblock's guard cancel (src/pl_pbgc.c), in the two bytes that were spare (0 from an older patch). Both
       count the fighter's own updates: a hit stop holds them */
    unsigned char  pbgc_left;       /* updates left, from the next one on, in which the first attack, throw, jump or dash started gets the PBGC's
                                       invulnerable frames (PBGC_INV); 0 when the window is shut. 9 on the frame the push ends, then down to 0 */
    unsigned char  pbgc_wait;       /* during a pushblock whose push will cut a guard stun short: updates until the one that ends the push and
                                       opens the window (1: the next one; at most 28); 0 otherwise. Never set together with pbgc_left */
} MVC2_TR_PUNISH_FIGHTER;

enum {                              /* MVC2_TR_PUNISH_SIDE.point_buffs */
    MVC2_TR_BUFF_ARMOR = 1,         /* armour until something clears it (armor_flag) */
    MVC2_TR_BUFF_HEAVY = 2,         /* the heavy armoured form: Mecha Zangief, giant SonSon, King Servbot, Rogue with Sentinel's power */
    MVC2_TR_BUFF_ARMOR_TIMED = 4,   /* timed armour (armor_timer_flag); Sentinel's own is always on */
    MVC2_TR_BUFF_SPEED = 8,         /* a timed speed-up (speed_up_flag) */
    MVC2_TR_BUFF_ATTACK = 16,       /* a timed attack power-up (atck_plus_timer) */
    MVC2_TR_BUFF_DEFENCE = 32       /* a timed defence power-up (def_plus_timer) */
};

typedef struct MVC2_TR_PUNISH_SIDE {
    unsigned short punish_count;        /* punishes this side has landed since the round (or the training restart) started */
    unsigned short counter_hit_count;   /* counter hits it has landed (the first hit of a combo on a fighter in its startup or active frames) */
    unsigned int   punish_frame;        /* frame_counter at the latest punish, 0 none */
    unsigned int   counter_frame;       /* and at the latest counter hit */
    unsigned short last_recovery_left;  /* the punished fighter's recovery_left, recovery_total and risky when the latest punish landed, who it was (work_no), its act_st and its anim_no */
    unsigned short last_recovery_total;
    unsigned char  last_risky;
    unsigned char  last_victim;
    unsigned char  last_act_st;
    unsigned char  point_buffs;         /* the timed and lasting power-ups the side's point has now, MVC2_TR_BUFF_* (spare before: 0 from an older patch) */
    unsigned short last_anim_no;
    unsigned short point_fly_left;      /* frames of flight the point has left, 0 when it is not flying (spare before). At most 900 */
} MVC2_TR_PUNISH_SIDE;

typedef struct MVC2_TR_PUNISH_INFO {
    unsigned int   size;            /* the bytes the patch filled (at most the caller's cap), 0 when no fight is live */
    unsigned int   frame_counter;   /* as the snapshot's */
    MVC2_TR_PUNISH_SIDE    sides[2];     /* by the side that hit */
    MVC2_TR_PUNISH_FIGHTER fighters[6];  /* by work_no, as the snapshot's */
} MVC2_TR_PUNISH_INFO;

_Static_assert(sizeof(MVC2_TR_PUNISH_FIGHTER) == 12, "MVC2_TR_PUNISH_FIGHTER never changes");
_Static_assert(sizeof(MVC2_TR_PUNISH_SIDE) == 24, "MVC2_TR_PUNISH_SIDE never changes");
_Static_assert(sizeof(MVC2_TR_PUNISH_INFO) == 128, "MVC2_TR_PUNISH_INFO never changes");
_Static_assert(offsetof(MVC2_TR_PUNISH_FIGHTER, pbgc_left) == 10 && offsetof(MVC2_TR_PUNISH_FIGHTER, pbgc_wait) == 11 &&
               offsetof(MVC2_TR_PUNISH_SIDE, point_buffs) == 19 && offsetof(MVC2_TR_PUNISH_SIDE, point_fly_left) == 22,
               "the bytes that were spare");

typedef enum MVC2_TR_CHAR_STATE {
    MVC2_CS_RUBY_BUFF = 1,             /* a = 0 none / 1..4 buff type; b = timer/level */
    MVC2_CS_UNFLY = 2,                 /* a = 0 off / 1 on; the eight fliers (src/pl_unfly.c) */
    MVC2_CS_ROGUE_BUFF = 3,            /* a = 0 off or stolen power preset */
    MVC2_CS_STRIDER_OUROBOROS = 4,     /* a = 0 off / 1 on */
    MVC2_CS_WOLVERINE_CHARGE = 5,      /* a = 0 off / 1 on */
    MVC2_CS_JUGGERNAUT_POWERUP = 6,    /* a = 0 off / 1 on */
    MVC2_CS_SILVER_SAMURAI_INSTALL = 7,/* a = 0 off / 1 fire / 2 ice / 3 thunder */
    MVC2_CS_ZANGIEF_MECH = 8,          /* a = 0 off / 1 on */
    MVC2_CS_COLOSSUS_ARMOR = 9,        /* a = 0 off / 1 on */
    MVC2_CS_SPIRAL_INSTALL = 10,       /* a = 0 off / 1 power / 2 speed / 3 maxspeed */
    MVC2_CS_MORRIGAN_MIRROR = 11,      /* a = 0 off / 1 on (Mirror Image, at no gauge cost) */
    MVC2_CS_LIE_DOWN = 13,             /* set only, any character. Lays a free fighter standing on the floor down as a launch
                                          without the air recovery leaves it on landing (the damage routine's lying step, where a
                                          hit still reaches it), with no ground recovery, and keeps it on that step's first frame
                                          while it is called each frame. Returns 1 while it lies there untouched, 0 once anything
                                          else has it (a hit: reaction 24). For the measuring harness's outcome of a hit on an
                                          opponent lying down. */
    MVC2_CS_VITAL = 14,                /* any character: a = the vital, 1 to the full 200 (vital_new, vital_red and the combo's reference) of the point
                                          fighter (b = 0) or of the partner in team slot b (1 or 2: the first or second partner, team order). For the
                                          measuring harness's vit1: / vit2: / vit1b: ... tokens. Get (b in = the slot, 0 to 2): a = the vital now. */
    MVC2_CS_TRAINING_KO = 15,          /* set only: a = 1 turns the training's no-knock-out rule off (no refill of vital after a hit, a fighter at 0 is knocked
                                          out), a = 0 puts it back. Returns 0 outside training. For the harness's noheal token. */
    MVC2_CS_RANDOM_SEED = 16,          /* set only: the game's random numbers start from seed a. For the harness's seed: token. Get: a = the random state now
                                          (Krnd0 << 8 | Krnd1). */
    MVC2_CS_WATCH_SET = 30,            /* set only, side ignored, no fight needed: the measuring harness's field watch (MVC2_MEASURE_WATCH).
                                          a = the address of the list's text ("p2.catch_type,g.work_rest_cnt", NUL ended), b = the address
                                          of a buffer that gets one line for each item that is not a field (unknown who or field, a bad raw
                                          read), cut by "\n"; its first byte must be 0 or it is appended to, and its size is
                                          MVC2_TR_WATCH_ERR. Returns how many items were taken. The port and the patch are 32 bit programs,
                                          so an address goes through an int. */
    MVC2_CS_WATCH_LINE = 31,           /* get only, side ignored: a = the address of a buffer, b = its size (as ints in *out_a, *out_b, which
                                          the caller fills before the call). The list's items now, " <text>=<value>" each, are written
                                          there; returns the text's length. 0 outside a fight. */
    MVC2_CS_EF_SET = 32,               /* set only, side ignored, no fight needed: the measuring harness's effect trace (MVC2_MEASURE_EF).
                                          a = the address of the list's text ("3401,3403" or "all", NUL ended), b = a buffer for the items
                                          that are not an ef_no (as MVC2_CS_WATCH_SET: size MVC2_TR_WATCH_ERR, first byte 0, one line each).
                                          Returns how many items were taken. */
    MVC2_CS_EF_LINES = 33,             /* get only, side ignored: a = the address of a buffer, b = its size (as ints in *out_a, *out_b, which the
                                          caller fills before the call). One line for each live work of the game's pool (Global_work, found
                                          by its lists) whose ef_no is in the list: "w=.. ef=.. pl=.. r0=.. r1=.. x=.. y=.. disp=.. hit=..
                                          anim=.. mw=..", cut by "\n"; at most MVC2_TR_EF_MAX of them, then "more=<n>". Returns the text's
                                          length, 0 for none or outside a fight. */
    MVC2_CS_WORK_FAIL = 34,            /* get only, side ignored: as MVC2_CS_EF_LINES (a = buffer, b = size), the work allocation failures
                                          since the last read, one line each ("ef=3401 chain=1 ra=0x.. wg=0x.."). They are only kept with
                                          MVC2_WORK_TRACE=1 (src/hit_work.c work_fail_take). Returns the text's length. */
    MVC2_CS_KO = 35,                   /* set: side's last a partners (0 to 2) are knocked out as the game leaves them (vital 0, ko_flag, off the
                                          field, the back team slots) and vs_sys_work.ko_cnt[side] = a. Get: a = ko_cnt[side]. For the harness's
                                          ko:<side>:<n> token (src/dc/training_api.c tr_ko_set). */
    MVC2_CS_POS = 36,                  /* set only: the side's point fighter at stage x = a / 100 (the unit of the trace's x=), still, the camera
                                          centred between the two points; 0 when x is past the stage's ends (stage_left + 35, stage_right - 35).
                                          For the harness's pos: token. */
    MVC2_CS_GAUGE = 37,                /* set: the side's hyper gauge at a levels (0 to 5), 0 points in the level. Get: a = the level. For the
                                          harness's gauge2: token. */
    MVC2_CS_FILL_WORKS = 38,           /* set, side ignored: a >= 0 takes works from the pool, with a routine that does nothing, until work_rest_cnt
                                          is a (returns 1 when it is); a < 0 gives them back. Get: a = the works held, b = work_rest_cnt. For
                                          the harness's fillworks: token. */
    MVC2_CS_WATCH_WRITE = 39,          /* set only, side ignored: the measuring harness's set: / seton: tokens write one field the watch can name.
                                          a = the address of an MVC2_TR_WRITE (the item "<who>.<field>" or the raw "<who>.w+<hex>:<1|2|4>" /
                                          "lw+", the value as text, check = 1 to only test them). Returns 1 when the value was written (or, with
                                          check, would be), else 0 with the reason in the request's err. Refuses the globals ("g.") and the
                                          work pointers; the value is cut to the field's own size; a float field takes a decimal. */
    MVC2_CS_WATCH_READ = 40,           /* get only, side ignored: the measuring harness's until: conditions read one field the watch can name.
                                          *out_a = the address of an MVC2_TR_READ (the item as MVC2_CS_WATCH_WRITE takes it). Returns 1 when the
                                          item is one the watch can name and has one number (then ok says whether it was read: 0 outside a fight
                                          or when the team slot holds no fighter), else 0 with the reason in the request's err. The item need not
                                          be in the watch's list. A float field is read as it is, an integer by its own size and signedness, a
                                          work pointer as the work number the watch prints, a global as its number (g.scr_excep, two numbers, is
                                          refused: g.scr_x_mode and g.scr_y_mode are its halves). */
    MVC2_CS_RULE = 41,                 /* the measuring harness's rule:<n>:<v> token: the versus home rule n (0 to 15, the order of net_w.rule[] and net_rule_set,
                                          src/pl_sw.c) in the Sys field the fight reads. Set, side ignored: a = n, b = v; with side 1 it only tests n
                                          and v (v up to the rule's largest: 1 for a flag, 2 or 3 for the levels). Returns 1 when set (or valid), 0
                                          for an n or v the rule does not have. Get: *out_a = n in, the value the fight holds out (rule 11: bit 0
                                          one_char, bit 1 unk_b7; rule 15: 1 partner_ng, 2 partner_free); returns 0 for an n outside 0 to 15. */
    MVC2_CS_TROPT = 42,                /* the measuring harness's tropt:<name>:<v> token: a training option, by its MVC2_TR_NF_ id, in the training's own
                                          work and in the Sys field the fight reads (training_option_host, src/pl_sw.c). Set, side ignored: a = the
                                          id (MVC2_TR_NF_DELAY_HYPER, _DAMAGE_LEVEL, _GAME_SPEED, _DAMAGE_DISP; any other is refused), b = v; with side
                                          1 it only tests the id and v. Returns 1 when set, 0 when refused. Get: *out_a = the id in, its value out. */
    MVC2_CS_READY_SNAPSHOT = 43,       /* set only, side ignored: a = 1 lets get_snapshot also succeed during VS_READY (the 250 frames before the fight,
                                          the snapshot's vs_st says which: 3 or 4) of a live fight; a = 0 (the default) puts the fight-only rule back, so no
                                          other caller sees a change. Not tied to the training: it works in a versus fight too. With it on,
                                          MVC2_CS_GAUGE also works in VS_READY, and get_dummy_info and get_char_state answer in a live versus fight
                                          (else only in the training). Returns 1 when set. For the trainer's pre-fight positioning and its eyes. */
    MVC2_CS_HOLD_AIR = 12            /* set only, any character: a = height above the floor (stage units). Holds the fighter there

                                          for this frame if it is in a jump of its own (not hit, caught or attacking) and has risen to
                                          that height or is falling; returns 1 when it holds. The measuring harness calls it each tick
                                          for the outcome of a hit on an airborne opponent. */

} MVC2_TR_CHAR_STATE;

/* ABI 14: one of the training mode's native settings, as the game's table describes it (src/pl_sw.c, training_setting_tbl).
   nf, saved and tail are the place of the setting in the three orders the host is told it in (MVC2_TR_NF_*,
   MVC2_TR_SAVED_*, MVC2_TR_BT_*), -1 where it has none; it takes 0 to max - 1 and def is its default. Never changes. */
typedef struct MVC2_TR_SETTING {
    signed char nf;
    signed char saved;
    signed char tail;
    signed char max;
    signed char def;
    unsigned char flags;             /* MVC2_TR_SETTING_* */
} MVC2_TR_SETTING;
enum {
    MVC2_TR_SETTING_READ_ONLY = 1,   /* a command sets it (the dummy mode); menu_native does not step it */
    MVC2_TR_SETTING_INVERTED = 2     /* saved (and carried in the blob's flags) as 1 - value: the limitless counter-tags */
};
_Static_assert(sizeof(MVC2_TR_SETTING) == 6, "MVC2_TR_SETTING never changes");

#define MVC2_TR_WATCH_ERR 1024 /* the size of the error buffer MVC2_CS_WATCH_SET fills; the watch line buffer is MVC2_TR_WATCH_LINE */
#define MVC2_TR_WATCH_LINE 4096
#define MVC2_TR_EF_MAX 32 /* the lines MVC2_CS_EF_LINES gives each tick */
#define MVC2_TR_EF_LINES 4096

/* the request of MVC2_CS_WATCH_WRITE */
typedef struct MVC2_TR_WRITE {
    char item[32];   /* "p2.vital_new", "p1a.w+1c:2" (the watch's syntax and its 31 characters) */
    char value[32];  /* decimal (signed) or 0x hex; a decimal with a fraction for a float field */
    int  check;      /* 1: only test the item and the value, write nothing (needs no fight) */
    char err[160];   /* out: why the request was refused */
} MVC2_TR_WRITE;

/* the request of MVC2_CS_WATCH_READ */
typedef struct MVC2_TR_READ {
    char   item[32]; /* "p2.act_st", "p1a.w+34a:2" (the watch's syntax and its 31 characters) */
    double value;    /* out: the field's number */
    int    ok;       /* out: 1 when value was read, 0 outside a fight or with no fighter in that team slot */
    char   err[160]; /* out: why the item was refused */
} MVC2_TR_READ;

typedef struct MVC2_TRAINING_API {
    int  (*state)(void);                         /* MVC2_TRAINING_* */
    void (*get_points)(MVC2_TRAINING_POINTS* out);  /* zeros unless state() == FIGHT */
    void (*request_reset)(int place, int swap);     /* Task 2 */
    int  (*reset_pending)(void);                    /* Task 2 */
    int  (*music_stat)(void);                       /* the music stream's ADXT_STAT_* (3 = playing), -1 without one */
    unsigned (*music_starts)(void);                 /* songs started since boot: a reset must not add one */
    int  (*side_idle)(int side);                    /* the side's point character is free, on the ground, not attacking */
    /* the settings a canonical boot would lose (the options with the button config, and the training menu's when the
       game is in training mode), kept through it; get returns the bytes written (0 if cap is short), and set takes
       them back at the training select. Absent from a patch built before them: call only through a new program */
    int  (*get_settings)(unsigned char* out, int cap);
    void (*set_settings)(const unsigned char* in, int len);
    /* Read-only snapshot for training displays & replays (ABI 4). Returns 1 while a fight is live (vs_st == 4), and during VS_READY (vs_st == 3)
       once MVC2_CS_READY_SNAPSHOT is set to 1; 0 otherwise. */
    int  (*get_snapshot)(MVC2_TRAINING_SNAPSHOT* out);

    /* ABI 5: dummy bypass & state inspection, plus character-specific state setters/getters. */
    void (*set_dummy_bypass)(int on);
    int  (*get_dummy_info)(MVC2_TR_DUMMY_INFO* out);    /* 1 in a training fight, and in a versus fight as get_snapshot once MVC2_CS_READY_SNAPSHOT
                                                           is set (there is no dummy then: read fighters[] and leave the first four bytes) */
    int  (*set_char_state)(int side, int kind, int a, int b);
    int  (*get_char_state)(int side, int kind, int* out_a, int* out_b);

    /* ABI 6: the headless movelist measurement stops the speed-rate catch-up ticks (Turbo), so one displayed frame is
       one game tick. Cleared whenever the game is not in a training fight; no other code sets it. */
    void (*set_turbo_bypass)(int on);

    /* ABI 7: the training menu's page of the port's training options (src/pl_sw.c training_menu_5, which TRAINING MENU
       opens when the port has given its tabs). menu_page returns what was up since the last call (0 nothing, 2 the
       page), the page's tab and row, and the MVC2_TR_MENU_* keys pressed on the row, then clears them;
       menu_page_set gives each tab's rows (row 0, the tab row, included; no tabs keeps the page shut) and, with
       back, has the page close. Called each frame by ports/port/sdl/menu_sdl.c (menu_game_poll). */
    int  (*menu_page)(int* tab, int* row, int* keys);
    void (*menu_page_set)(const int* rows, int tabs, int back);

    /* ABI 8: live training rules. A negative input leaves that option alone.
       Returns gauge mode in bits 0..1, limitless in bit 2, or -1 outside training. */
    int (*fight_rules)(int gauge, int limitless);

    /* ABI 9: the native side of the training menu's tabbed page (src/pl_sw.c, training_menu_native_host), which opens
       straight from TRAINING MENU. op MVC2_TR_NM_GET: the native setting a (MVC2_TR_NF_*), as the game keeps it. op
       MVC2_TR_NM_STEP: step it by b (1, -1; 0 puts the default back) as the native page does, and give the new value.
       op MVC2_TR_NM_CMD: a (MVC2_TR_CMD_*) is done by the game's menu on its next frame, with the native fade; gives 1.
       op MVC2_TR_NM_HAS_CHAR: 1 when character id a (pl_type) is on either team (b: 0 or 1 asks one side only, -1
       both), 0 when not or when no fight is up. -1 for a bad op. */
    int (*menu_native)(int op, int a, int b);
    /* ABI 10: the training's music jukebox (src/sound.c training_jukebox_host). A song of 0 (the stage's own) to
       MVC2_TR_JUKEBOX_SONGS (the stage songs in the order of the port's list) is the pick, kept by the game for the
       training's fights; a negative one only reads it. With play, the song starts at once (when a training fight is
       up, the pause included; else it is heard from the next fight). Returns the pick, or -1 outside training. */
    int (*jukebox)(int song, int play);
    /* ABI 11: the training settings saved in mvc2.cfg. The game starts a training session from them instead of its
       defaults: the MVC2_TR_SAVED_COUNT values in the order of MVC2_TR_SAVED_* (not the dummy mode, which also sets
       who plays the other side and restarts the fight). NULL, and a canonical boot (dc_match_reset_common), clear
       them: a replay starts from the game's defaults and its own carried settings, never from mvc2.cfg (a --training
       launch carries them through its boot). Only a training start reads them (not versus, not netplay). The host
       sends them again each frame, while no replay or netplay session is on. */
    void (*set_saved)(const signed char* values);
    /* ABI 12: reads character id's data file (PLxx_DAT.BIN) again into every fighter that plays it, on both teams, as
       the loading screen does (pl_data_load), and builds their sprite sets again (the editor's Push Edits to Game).
       Only in a live training fight, and the caller must have the fight reset before the next game frame: the fighters
       still point into the old data. Returns how many fighters took the file, or a MVC2_TR_RELOAD_* (negative) with
       nothing changed. */
    int (*reload_char)(int id);
    /* ABI 13: the sizes in bytes of the structs the entries above fill, MVC2_TRAINING_SNAPSHOT and MVC2_TR_DUMMY_INFO,
       as the patch was built. A host that reads either with another size has no use for get_snapshot or
       get_dummy_info of this patch (patch_dll_activate hides both). Either pointer may be NULL. */
    void (*sizes)(int* snapshot, int* dummy_info);
    /* ABI 14: the training settings' table. Fills at most cap rows of out (the settings in the order of the blob's
       tail: the dummy mode first, the limitless counter-tags last) and returns how many the game has; the number of
       bytes of the blob's tail goes to *tail_count when it is not NULL. Each row says how many values a setting takes
       and its default, so the host keeps no copy of them. An older patch has no such entry (NULL: the host's own numbers). */
    int (*settings_table)(MVC2_TR_SETTING* out, int cap, int* tail_count);
    /* ABI 15: the punish counts of each side and the phase, recovery, invincibility and risk of each fighter (MVC2_TR_PUNISH_INFO).
       Fills at most cap bytes of out (a caller of an older struct passes its size) and sets out->size to the bytes written;
       returns 1 while a fight is live (as get_snapshot: VS_FIGHT, and VS_READY once MVC2_CS_READY_SNAPSHOT is set), else 0
       with out cleared. Works in a versus fight too. An older patch has no such entry (NULL: no punish data). */
    int (*get_punish_info)(MVC2_TR_PUNISH_INFO* out, int cap);
} MVC2_TRAINING_API;

enum { MVC2_TR_JUKEBOX_SONGS = 10 };

/* ABI 12: why reload_char did nothing */
enum {
    MVC2_TR_RELOAD_NOT_LIVE = -1,   /* no live training fight */
    MVC2_TR_RELOAD_ABSENT = -2,     /* no fighter of either team plays the character */
    MVC2_TR_RELOAD_LOADING = -3,    /* the game is still reading files */
    MVC2_TR_RELOAD_NO_FILE = -4,    /* the data file could not be opened or read */
    MVC2_TR_RELOAD_BAD_FILE = -5    /* too large for the fighter's buffer, or its table of parts points past its end */
};

/* the order of set_saved's values; the first nine are the mvc2.cfg keys tr_<name> */
enum {
    MVC2_TR_SAVED_STANCE, MVC2_TR_SAVED_DUMMY_GUARD, MVC2_TR_SAVED_AIR_RECOVER,
    MVC2_TR_SAVED_DUMMY_CHANGE, MVC2_TR_SAVED_DAMAGE_DISP, MVC2_TR_SAVED_RENDA_LEVEL, MVC2_TR_SAVED_DAMAGE_LEVEL,
    MVC2_TR_SAVED_GAME_SPEED, MVC2_TR_SAVED_DELAY_HYPER_FREE,
    MVC2_TR_SAVED_AUTO_GAUGE,           /* 0 normal, 1 refill, 2 infinite (training_gauge) */
    MVC2_TR_SAVED_LIMITLESS,            /* 1 limitless counter-tags (training_limitless_ctags) */
    MVC2_TR_SAVED_COUNT
};

/* The settings blob of get_settings / set_settings (src/dc/training_api.c, dc_training_get_settings): byte 0 is the
   version, byte 1 the flags, then the game's options and the button config, and the last MVC2_TR_BLOB_TAIL bytes are the
   training menu's. The host counts the tail from the blob's end and names a position MVC2_TR_BT_*; it refuses a blob
   whose first byte is not MVC2_TR_BLOB_VERSION. */
enum { MVC2_TR_BLOB_VERSION = 1 };
enum {
    MVC2_TR_BLOB_F_TAIL = 1,        /* the tail is there (a training session's) */
    MVC2_TR_BLOB_F_LIMIT_CTAGS = 2, /* the counter-tags are limited */
    MVC2_TR_BLOB_F_RULES = 4        /* the blob says whether they are (without it the match limit applies) */
};
enum { MVC2_TR_BLOB_TAIL = 11, MVC2_TR_BLOB_MIN = MVC2_TR_BLOB_TAIL + 2 };
enum {
    MVC2_TR_BT_DUMMY_MODE, MVC2_TR_BT_STANCE, MVC2_TR_BT_GUARD, MVC2_TR_BT_AIR_RECOVER, MVC2_TR_BT_CHANGE,
    MVC2_TR_BT_DAMAGE_DISP, MVC2_TR_BT_RENDA, MVC2_TR_BT_DAMAGE_LEVEL, MVC2_TR_BT_SPEED, MVC2_TR_BT_AUTO_GAUGE,
    MVC2_TR_BT_DELAY_HYPER
};

enum { MVC2_TR_MENU_LEFT = 1, MVC2_TR_MENU_RIGHT = 2, MVC2_TR_MENU_ENTER = 4 };

/* ABI 9: menu_native's ops, the native settings it reads and steps (training_work's fields) and the commands */
enum { MVC2_TR_NM_GET = 1, MVC2_TR_NM_STEP = 2, MVC2_TR_NM_CMD = 3, MVC2_TR_NM_HAS_CHAR = 4 };
enum {
    MVC2_TR_NF_DUMMY_MODE = 0,   /* who plays the other side: 0 the dummy, 1 the computer, 2 a second player (read only: a command sets it) */
    MVC2_TR_NF_STANCE,           /* the dummy's stance: 0 stand, 1 crouch, 2 jump, 3 super jump */
    MVC2_TR_NF_GUARD,            /* 0 off, 1 after the first hit, 2 always */
    MVC2_TR_NF_AIR_RECOVER,      /* 0 off, 1 on */
    MVC2_TR_NF_DUMMY_CHANGE,     /* the dummy changes partner when its vital is low: 0 off, 1 on */
    MVC2_TR_NF_DAMAGE_DISP,      /* 0 off, 1 on */
    MVC2_TR_NF_MASH,             /* the computer's mashing, 0 to 7 */
    MVC2_TR_NF_DAMAGE_LEVEL,     /* 0 to 3: the damage rate, 0.5, 1, 1.5, 2 times */
    MVC2_TR_NF_GAME_SPEED,       /* 0 to 2 */
    MVC2_TR_NF_DELAY_HYPER,      /* a player in the chain of delayed hyper combos may join it again: 0 off, 1 on */
    MVC2_TR_NF_COUNT
};
enum {
    MVC2_TR_CMD_RESUME = 1,      /* close the menu and go on with the fight */
    MVC2_TR_CMD_RESTART,         /* the fight again from its start, the same teams */
    MVC2_TR_CMD_CHARSEL,         /* back to the character select (the native restart), still in training */
    MVC2_TR_CMD_EXIT,            /* the game's QUIT TRAINING? window */
    MVC2_TR_CMD_DUMMY0,          /* who plays the other side: DUMMY0 + mode, which restarts at the select as the native page 1 */
    MVC2_TR_CMD_DUMMY1,
    MVC2_TR_CMD_DUMMY2
};

#endif
