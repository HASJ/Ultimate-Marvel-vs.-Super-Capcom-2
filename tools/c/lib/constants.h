/* constants: the editor's constant tables, ported from tools/move_editor/constants.py (the tables and
 * constants up to BACK_STEP_TBL).
 *
 * Every Python dict is an array in the Python's iteration order, with lookups by key beside it. Names
 * of the scalars keep the Python names behind a CONST_ prefix.
 *
 * MovePhysicsSummary and compute_move_physics (the frame-data step, Task FD1) close the file. */
#ifndef MVC2TOOLS_CONSTANTS_H
#define MVC2TOOLS_CONSTANTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- scalars ---- */

#define CONST_DOT_X_SCALE (5.0 / 3.0)   /* 1.6666666f */
#define CONST_DOT_Y_SCALE (15.0 / 7.0)  /* 2.142857f */
#define CONST_PUSH_BOX_BASE (0x7E0 / 8) /* 252 (indices 252..255 for STAND/CROUCH/AIR/DOWN) */
#define CONST_BOX_MASK 0x1FFF

/* HIT_DATA bitmasks */
#define CONST_ZU 0
#define CONST_BU_O 1
#define CONST_AS 4
#define CONST_DM_NO_MASK 0x1F
#define CONST_FLY_SCREEN 0x20
#define CONST_NO_VEC 0x40
#define CONST_NO_ZU 0x80
#define CONST_EX_PULL 0x01 /* HIT_DATA unk_1a[1] (ex_flag): EX_PULL */

#define CONST_A_GUARD_MASK 0x0F
#define CONST_A_NOM 0x00
#define CONST_A_HI 0x02
#define CONST_A_LO 0x04
#define CONST_A_GUARD_NG 0x08
#define CONST_A_SPECIAL 0x10
#define CONST_A_HYPER 0x20
#define CONST_A_CLS_40 0x40
#define CONST_A_CLS_80 0x80

#define CONST_K_ELEM_MASK 0x07
#define CONST_K_BACK_MAX 0x08
#define CONST_K_LV_MASK 0x70
#define CONST_K_LOW 0x80
#define CONST_K_S 0x10
#define CONST_K_M 0x20
#define CONST_K_L 0x30
#define CONST_K_LS 0x90
#define CONST_K_LM 0xA0
#define CONST_K_LL 0xB0

#define CONST_NO_CHIP 0x02
#define CONST_NO_WEIGHT 0x04
#define CONST_NO_SCALE 0x08
#define CONST_NO_COMBO 0x10
#define CONST_NO_KO 0x20
#define CONST_BLACK_COMBO 0x40
#define CONST_AERIAL_FINISH 0x80

/* CG_FRAME flags */
#define CONST_END_OF_DATA 0x80
#define CONST_ATK 0x80
#define CONST_ATE 0x40
#define CONST_CG_ATCK_NG 0x20
#define CONST_CSE 0x80

/* ---- table shapes ---- */

/* The company a character comes from, as docs/balance/README.md groups the characters' files; none for Abyss. */
typedef enum { CONST_SIDE_NONE, CONST_SIDE_CAPCOM, CONST_SIDE_MARVEL } ConstSide;

typedef struct {
    int id;
    const char *name, *sym;
    ConstSide side; /* not in constants.py */
} ConstChar;        /* CHARACTERS rows: (id, name, PL_ symbol), and the side */

typedef struct {
    int id;
    const char *name;
} ConstIdName;

/* ANIM_GROUPS (id, Char_ symbol, description), DM_TYPE_NAMES (id, name, description) and
 * BOUNCE_PROP_NAMES (id, symbol, description). */
typedef struct {
    int id;
    const char *name, *desc;
} ConstIdNameDesc;

typedef struct {
    const char *slug;
    int group;
} ConstSlug;

typedef struct {
    int group, anim_idx;
    int atck_no;
    const char *name;
} ConstNormalAnim;

typedef struct {
    int n;
    int v[22];
} ConstBackStepRow;

enum {
    CONSTANTS_N_CHARACTERS = 59,
    CONSTANTS_N_ANIM_GROUPS = 27,
    CONSTANTS_N_TBL_SLUGS = 27,
    CONSTANTS_N_STANDARD_ATCK = 18,
    CONSTANTS_N_NORMAL_ANIMS = 24,
    CONSTANTS_N_DM_TYPES = 22,
    CONSTANTS_N_ELEMENTS = 8,
    CONSTANTS_N_GUARD_TYPES = 4,
    CONSTANTS_N_STRENGTH_LEVELS = 5,
    CONSTANTS_N_HIT_MARKS = 8,
    CONSTANTS_N_HIT_SES = 9,
    CONSTANTS_N_BOUNCE_PROPS = 5,
    CONSTANTS_N_POW = 16,
    CONSTANTS_N_BACK_STEP = 5
};

/* ---- tables, in the Python order ---- */

/* CHARACTERS, and the order of CHAR_BY_ID and CHAR_SYM_TO_ID */
extern const ConstChar constants_characters[CONSTANTS_N_CHARACTERS];
/* WEIGHT_TBL */
extern const int constants_weight_tbl[CONSTANTS_N_CHARACTERS];
/* ANIM_GROUPS, and the order of ANIM_GROUP_MAP and ANIM_GROUP_SYM_TO_ID */
extern const ConstIdNameDesc constants_anim_groups[CONSTANTS_N_ANIM_GROUPS];
/* TBL_SLUG_TO_GROUP */
extern const ConstSlug constants_tbl_slugs[CONSTANTS_N_TBL_SLUGS];
/* STANDARD_ATCK_NAMES, and the order of ATCK_NAME_TO_ID */
extern const ConstIdName constants_standard_atck_names[CONSTANTS_N_STANDARD_ATCK];
/* NORMAL_ANIM_TO_ATCK */
extern const ConstNormalAnim constants_normal_anims[CONSTANTS_N_NORMAL_ANIMS];
/* DM_TYPE_NAMES (name is the first string of the tuple, desc the second) */
extern const ConstIdNameDesc constants_dm_types[CONSTANTS_N_DM_TYPES];
extern const ConstIdName constants_elements[CONSTANTS_N_ELEMENTS];              /* ELEMENT_NAMES */
extern const ConstIdName constants_guard_types[CONSTANTS_N_GUARD_TYPES];        /* GUARD_TYPE_NAMES */
extern const ConstIdName constants_strength_levels[CONSTANTS_N_STRENGTH_LEVELS]; /* STRENGTH_LEVEL_NAMES */
extern const ConstIdName constants_hit_marks[CONSTANTS_N_HIT_MARKS];            /* HIT_MARK_NAMES */
extern const ConstIdName constants_hit_ses[CONSTANTS_N_HIT_SES];                /* HIT_SE_NAMES */
extern const ConstIdNameDesc constants_bounce_props[CONSTANTS_N_BOUNCE_PROPS];  /* BOUNCE_PROP_NAMES */
extern const int constants_dm_pow_tbl[CONSTANTS_N_POW];                         /* DM_POW_TBL */
extern const int constants_back_spd_tbl[CONSTANTS_N_POW];                       /* BACK_SPD_TBL */
extern const ConstBackStepRow constants_back_step_tbl[CONSTANTS_N_BACK_STEP];   /* BACK_STEP_TBL */

/* ---- lookups; NULL or false where the Python dict has no such key ---- */

const ConstChar *constants_char_by_id(int64_t id);                  /* CHAR_BY_ID[id] */
bool constants_char_sym_to_id(const char *sym, int *id);            /* CHAR_SYM_TO_ID[sym] */
const ConstIdNameDesc *constants_anim_group_by_id(int64_t group);   /* ANIM_GROUP_MAP[group] */
bool constants_anim_group_sym_to_id(const char *sym, int *group);   /* ANIM_GROUP_SYM_TO_ID[sym] */
bool constants_tbl_slug_to_group(const char *slug, int *group);     /* TBL_SLUG_TO_GROUP[slug] */
const char *constants_standard_atck_name(int64_t id);               /* STANDARD_ATCK_NAMES[id] */
bool constants_atck_name_to_id(const char *name, int *id);          /* ATCK_NAME_TO_ID[name] */
/* NORMAL_ANIM_TO_ATCK[(group, anim_idx)] */
const ConstNormalAnim *constants_normal_anim_to_atck(int64_t group, int64_t anim_idx);
const ConstIdNameDesc *constants_dm_type(int64_t id);               /* DM_TYPE_NAMES[id] */
const char *constants_element_name(int64_t id);                     /* ELEMENT_NAMES[id] */
const char *constants_guard_type_name(int64_t id);                  /* GUARD_TYPE_NAMES[id] */
const char *constants_strength_level_name(int64_t id);              /* STRENGTH_LEVEL_NAMES[id] */
const char *constants_hit_mark_name(int64_t id);                    /* HIT_MARK_NAMES[id] */
const char *constants_hit_se_name(int64_t id);                      /* HIT_SE_NAMES[id] */

/* ---- MovePhysicsSummary and compute_move_physics ---- */

/* MovePhysicsSummary: every field of the Python dataclass, in its order. The three strings are malloc'ed. */
typedef struct {
    int64_t raw_damage;
    int64_t chip_damage;
    char *chip_reason;
    int64_t blockstun_frames;
    bool blockstun_is_default;
    int64_t block_pushback_dots;
    int64_t block_pushback_tier;
    double ground_pushback_speed_dots;
    double ground_pushback_total_dots;
    double launch_angle_deg;
    double launch_vx_dots;
    double launch_vy_dots;
    double launch_peak_height_dots;
    double launch_air_time_frames;
    double launch_horiz_distance_dots;
    char *knockdown_label;
    int64_t hit_meter_attacker;
    int64_t hit_meter_defender;
    char *hit_meter_note;
} ConstMovePhysics;

/* compute_move_physics. has_whiff false is whiff_gauge=None. The cosine and sine of the 32 launch angles are the values
 * Python's math.cos and math.sin give (a table): mingw's libm differs from them at 5 of the 64 values, and the 32-bit ucrtbase.dll at 2. */
void constants_compute_move_physics(int64_t damage, int64_t damage_type, int64_t atck_kind, int64_t damage_kind,
                                    int64_t vector, int64_t power, int64_t guard_time, int64_t shc, int64_t hit_flag,
                                    bool has_whiff, int64_t whiff_gauge, ConstMovePhysics *out);
void constants_move_physics_free(ConstMovePhysics *p);

#endif
