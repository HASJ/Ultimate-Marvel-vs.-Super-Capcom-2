/* constants: see constants.h. The tables were generated from constants.py (a scratch script printed
 * them), and the cdata dump checks them against it. */
#include "constants.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

const ConstChar constants_characters[CONSTANTS_N_CHARACTERS] = {
    {0x00, "Ryu", "PL_RYU", CONST_SIDE_CAPCOM},
    {0x01, "Zangief", "PL_ZANGIEF", CONST_SIDE_CAPCOM},
    {0x02, "Guile", "PL_GUILE", CONST_SIDE_CAPCOM},
    {0x03, "Morrigan", "PL_MORRIGAN", CONST_SIDE_CAPCOM},
    {0x04, "Anakaris", "PL_ANAKARIS", CONST_SIDE_CAPCOM},
    {0x05, "Strider Hiryu", "PL_STRIDER", CONST_SIDE_CAPCOM},
    {0x06, "Cyclops", "PL_CYCLOPS", CONST_SIDE_MARVEL},
    {0x07, "Wolverine", "PL_WOLVERINE", CONST_SIDE_MARVEL},
    {0x08, "Psylocke", "PL_PSYLOCKE", CONST_SIDE_MARVEL},
    {0x09, "Iceman", "PL_ICEMAN", CONST_SIDE_MARVEL},
    {0x0A, "Rogue", "PL_ROGUE", CONST_SIDE_MARVEL},
    {0x0B, "Captain America", "PL_CAPTAIN_AMERICA", CONST_SIDE_MARVEL},
    {0x0C, "Spider-Man", "PL_SPIDERMAN", CONST_SIDE_MARVEL},
    {0x0D, "Hulk", "PL_HULK", CONST_SIDE_MARVEL},
    {0x0E, "Venom", "PL_VENOM", CONST_SIDE_MARVEL},
    {0x0F, "Doctor Doom", "PL_DOOM", CONST_SIDE_MARVEL},
    {0x10, "Tron Bonne", "PL_TRON", CONST_SIDE_CAPCOM},
    {0x11, "Jill", "PL_JILL", CONST_SIDE_CAPCOM},
    {0x12, "Hayato", "PL_HAYATO", CONST_SIDE_CAPCOM},
    {0x13, "Ruby Heart", "PL_RUBY_HEART", CONST_SIDE_CAPCOM},
    {0x14, "SonSon", "PL_SONSON", CONST_SIDE_CAPCOM},
    {0x15, "Amingo", "PL_AMINGO", CONST_SIDE_CAPCOM},
    {0x16, "Marrow", "PL_MARROW", CONST_SIDE_MARVEL},
    {0x17, "Cable", "PL_CABLE", CONST_SIDE_MARVEL},
    {0x18, "Abyss (Form 1)", "PL_ABYSS1", CONST_SIDE_NONE},
    {0x19, "Abyss (Form 2)", "PL_ABYSS2", CONST_SIDE_NONE},
    {0x1A, "Abyss (Form 3)", "PL_ABYSS3", CONST_SIDE_NONE},
    {0x1B, "Chun-Li", "PL_CHUN_LI", CONST_SIDE_CAPCOM},
    {0x1C, "Mega Man", "PL_MEGAMAN", CONST_SIDE_CAPCOM},
    {0x1D, "Roll", "PL_ROLL", CONST_SIDE_CAPCOM},
    {0x1E, "Akuma", "PL_AKUMA", CONST_SIDE_CAPCOM},
    {0x1F, "B.B. Hood", "PL_BB_HOOD", CONST_SIDE_CAPCOM},
    {0x20, "Felicia", "PL_FELICIA", CONST_SIDE_CAPCOM},
    {0x21, "Charlie", "PL_CHARLIE", CONST_SIDE_CAPCOM},
    {0x22, "Sakura", "PL_SAKURA", CONST_SIDE_CAPCOM},
    {0x23, "Dan", "PL_DAN", CONST_SIDE_CAPCOM},
    {0x24, "Cammy", "PL_CAMMY", CONST_SIDE_CAPCOM},
    {0x25, "Dhalsim", "PL_DHALSIM", CONST_SIDE_CAPCOM},
    {0x26, "M. Bison", "PL_BISON", CONST_SIDE_CAPCOM},
    {0x27, "Ken", "PL_KEN", CONST_SIDE_CAPCOM},
    {0x28, "Gambit", "PL_GAMBIT", CONST_SIDE_MARVEL},
    {0x29, "Juggernaut", "PL_JUGGERNAUT", CONST_SIDE_MARVEL},
    {0x2A, "Storm", "PL_STORM", CONST_SIDE_MARVEL},
    {0x2B, "Sabretooth", "PL_SABRETOOTH", CONST_SIDE_MARVEL},
    {0x2C, "Magneto", "PL_MAGNETO", CONST_SIDE_MARVEL},
    {0x2D, "Shuma-Gorath", "PL_SHUMA_GORATH", CONST_SIDE_MARVEL},
    {0x2E, "War Machine", "PL_WAR_MACHINE", CONST_SIDE_MARVEL},
    {0x2F, "Silver Samurai", "PL_SILVER_SAMURAI", CONST_SIDE_MARVEL},
    {0x30, "Omega Red", "PL_OMEGA_RED", CONST_SIDE_MARVEL},
    {0x31, "Spiral", "PL_SPIRAL", CONST_SIDE_MARVEL},
    {0x32, "Colossus", "PL_COLOSSUS", CONST_SIDE_MARVEL},
    {0x33, "Iron Man", "PL_IRON_MAN", CONST_SIDE_MARVEL},
    {0x34, "Sentinel", "PL_SENTINEL", CONST_SIDE_MARVEL},
    {0x35, "Blackheart", "PL_BLACKHEART", CONST_SIDE_MARVEL},
    {0x36, "Thanos", "PL_THANOS", CONST_SIDE_MARVEL},
    {0x37, "Jin", "PL_JIN", CONST_SIDE_CAPCOM},
    {0x38, "Captain Commando", "PL_CAPTAIN_COMMANDO", CONST_SIDE_CAPCOM},
    {0x39, "Wolverine (Bone)", "PL_BONE_WOLVERINE", CONST_SIDE_MARVEL},
    {0x3A, "Servbot", "PL_SERVBOT", CONST_SIDE_CAPCOM},
};

const int constants_weight_tbl[CONSTANTS_N_CHARACTERS] = {
    3, 4, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 6, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 7, 7, 7, 2, 3, 3, 3, 3, 3, 3, 3, 3, 2, 3, 3, 3,
    3, 7, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 7, 7, 3, 3, 3, 3, 0,
};

const ConstIdNameDesc constants_anim_groups[CONSTANTS_N_ANIM_GROUPS] = {
    {0, "Char_Stand", "Standing & Walking"},
    {1, "Char_Jump", "Jumping, Super Jump & Landing"},
    {2, "Char_Dash", "Dashing (Forward / Back / Air)"},
    {3, "Char_Crouch", "Crouching & Standing Up"},
    {4, "Char_Turn", "Turning Around"},
    {5, "Char_Guard", "Blocking (Stand / Crouch)"},
    {6, "Char_Air_Guard", "Air Blocking"},
    {7, "Char_Stand_P", "Standing Punches"},
    {8, "Char_Stand_K", "Standing Kicks"},
    {9, "Char_Crouch_P", "Crouching Punches"},
    {10, "Char_Crouch_K", "Crouching Kicks"},
    {11, "Char_Jump_P", "Jumping Punches"},
    {12, "Char_Jump_K", "Jumping Kicks"},
    {13, "Char_Damage", "Getting Hit, Knockdown & Spinning"},
    {14, "Char_Dizzy", "Dizzy / Stunned"},
    {15, "Char_Catch", "Throws (Attacker)"},
    {16, "Char_Caught", "Being Thrown (Victim)"},
    {17, "Char_Get_Up", "Wakeup & Tech Roll"},
    {18, "Char_Appear", "Intro / Entrance"},
    {19, "Char_Win", "Victory Poses"},
    {20, "Char_Extra", "Launcher, Snapback, Command Normals, Taunt"},
    {21, "Char_Special", "Special Moves"},
    {22, "Char_Super", "Hyper Combos"},
    {23, "Char_Effect", "Projectiles & Effects"},
    {24, "Char_Change", "Tag In / Out / Assist Entry"},
    {25, "Char_Grp25", "Assist / Group 25"},
    {26, "Char_Fly", "Flight Movement"},
};

const ConstSlug constants_tbl_slugs[CONSTANTS_N_TBL_SLUGS] = {
    {"stand", 0},
    {"jump", 1},
    {"dash", 2},
    {"crouch", 3},
    {"turn", 4},
    {"guard", 5},
    {"air_guard", 6},
    {"stand_p", 7},
    {"stand_k", 8},
    {"crouch_p", 9},
    {"crouch_k", 10},
    {"jump_p", 11},
    {"jump_k", 12},
    {"damage", 13},
    {"dizzy", 14},
    {"catch", 15},
    {"caught", 16},
    {"get_up", 17},
    {"appear", 18},
    {"win", 19},
    {"extra", 20},
    {"special", 21},
    {"super", 22},
    {"effect", 23},
    {"change", 24},
    {"grp25", 25},
    {"fly", 26},
};

const ConstIdName constants_standard_atck_names[CONSTANTS_N_STANDARD_ATCK] = {
    {0x00, "ATCK_STAND_LP"},
    {0x01, "ATCK_STAND_MP"},
    {0x02, "ATCK_STAND_HP"},
    {0x03, "ATCK_STAND_LK"},
    {0x04, "ATCK_STAND_MK"},
    {0x05, "ATCK_STAND_HK"},
    {0x06, "ATCK_CROUCH_LP"},
    {0x07, "ATCK_CROUCH_MP"},
    {0x08, "ATCK_CROUCH_HP"},
    {0x09, "ATCK_CROUCH_LK"},
    {0x0A, "ATCK_CROUCH_MK"},
    {0x0B, "ATCK_CROUCH_HK"},
    {0x0C, "ATCK_JUMP_LP"},
    {0x0D, "ATCK_JUMP_MP"},
    {0x0E, "ATCK_JUMP_HP"},
    {0x0F, "ATCK_JUMP_LK"},
    {0x10, "ATCK_JUMP_MK"},
    {0x11, "ATCK_JUMP_HK"},
};

const ConstNormalAnim constants_normal_anims[CONSTANTS_N_NORMAL_ANIMS] = {
    {7, 0, 0x00, "Stand LP"},
    {7, 1, 0x01, "Stand MP"},
    {7, 2, 0x02, "Stand HP"},
    {8, 0, 0x03, "Stand LK"},
    {8, 1, 0x04, "Stand MK"},
    {8, 2, 0x05, "Stand HK"},
    {9, 0, 0x06, "Crouch LP"},
    {9, 1, 0x07, "Crouch MP"},
    {9, 2, 0x08, "Crouch HP"},
    {10, 0, 0x09, "Crouch LK"},
    {10, 1, 0x0A, "Crouch MK"},
    {10, 2, 0x0B, "Crouch HK"},
    {11, 0, 0x0C, "Jump LP"},
    {11, 1, 0x0D, "Jump MP"},
    {11, 2, 0x0E, "Jump HP"},
    {11, 3, 0x0C, "Super Jump LP"},
    {11, 4, 0x0D, "Super Jump MP"},
    {11, 5, 0x0E, "Super Jump HP"},
    {12, 0, 0x0F, "Jump LK"},
    {12, 1, 0x10, "Jump MK"},
    {12, 2, 0x11, "Jump HK"},
    {12, 3, 0x0F, "Super Jump LK"},
    {12, 4, 0x10, "Super Jump MK"},
    {12, 5, 0x11, "Super Jump HK"},
};

const ConstIdNameDesc constants_dm_types[CONSTANTS_N_DM_TYPES] = {
    {0, "0: ZU - Ground Pushback", "Standing/crouching pushback; launches (techable) if opponent is airborne"},
    {1, "1: BU_O - Air Launch (Techable)", "Air launch; opponent can air-tech after sandbag_time & ground roll (Soft KD if missed)"},
    {2, "2: dm_buttobi_ng - Soft Knockdown (No Air Tech)", "Untechable in air; opponent can tech-roll upon landing (ukemi_flag=120)"},
    {3, "3: dm_piyo - Dizzy Launch", "High dizzy arc launch into stunned state"},
    {4, "4: AS - Sweep Knockdown", "Leg sweep to ground (or Soft KD vs airborne); opponent can ground roll"},
    {5, "5: dm_hold - Hold Stun", "Stun hold animation in place"},
    {6, "6: dm_hold_air - Air Hold Stun", "Stun hold animation (uses ground/air stance)"},
    {7, "7: dm_07 - Spiral / Spinning Launch (Techable)", "Spinning launch reaction; air techable"},
    {8, "8: dm_08 - Spiral / Spinning Launch (No Air Tech)", "Spinning launch reaction; untechable in air, ground roll allowed"},
    {9, "9: dm_freeze - Freeze / Ice Stun", "Frozen in ice (ground) or frozen falling block (air)"},
    {10, "10: dm_away - Knock Away / Wall Keep", "Long-range horizontal knockback across stage"},
    {11, "11: dm_bound - Ground Bound", "Builtin tumble / bound reaction"},
    {12, "12: dm_snap - Snapback", "Knocks victim off-screen and forces partner tag-in"},
    {13, "13: dm_13 - Ground Pushback (Alias)", "Ground pushback even against air targets"},
    {14, "14: dm_14 - Air Knockback Nop", "Airborne reaction alias to dm_buttobi_move"},
    {15, "15: dm_spark - Electric / Shock Stun", "Electrical shock stun animation"},
    {16, "16: dm_dizzy - Dizzy Crumple", "Crumples directly to floor then wakes up dizzy (stun=80)"},
    {17, "17: dm_slam - Slam (Soft Knockdown, Techable)", "Forces opponent flat onto ground (ukemi roll allowed)"},
    {18, "18: dm_slam_ng - Slam (No Air Tech, Soft KD)", "Forces opponent flat onto ground with recover_ng_flag=1"},
    {19, "19: dm_sandbag - Sandbag", "Freezes opponent in place for sandbag_time (multi-hit lock)"},
    {20, "20: dm_curse - Anakaris Curse", "Transforms victim into cursed puppet/animal"},
    {21, "21: dm_buttobi_ukemi_ng - HARD Knockdown", "Untechable in air AND ukemi_flag=0 (no ground tech roll)"},
};

const ConstIdName constants_elements[CONSTANTS_N_ELEMENTS] = {
    {0, "0: Normal / Physical"},
    {1, "1: Fire / Burn"},
    {2, "2: Ice / Freeze"},
    {3, "3: Electric / Shock"},
    {4, "4: Element 4"},
    {5, "5: Continuous Freeze"},
    {6, "6: Dark / Mystic"},
    {7, "7: Element 7"},
};

const ConstIdName constants_guard_types[CONSTANTS_N_GUARD_TYPES] = {
    {0, "0: A_NOM (Mid / All)"},
    {2, "2: A_HI (Overhead - Block Standing)"},
    {4, "4: A_LO (Low - Block Crouching)"},
    {8, "8: A_GUARD_NG (Unblockable)"},
};

const ConstIdName constants_strength_levels[CONSTANTS_N_STRENGTH_LEVELS] = {
    {0, "0x00: None / Power-based"},
    {16, "0x10: K_S (Light - 11f default blockstun)"},
    {32, "0x20: K_M (Medium - 14f default blockstun)"},
    {48, "0x30: K_L (Heavy - 18f default blockstun)"},
    {64, "0x40: Above Heavy (4th pushback row - 18f default blockstun)"},
};

const ConstIdName constants_hit_marks[CONSTANTS_N_HIT_MARKS] = {
    {0, "0: MARK_N1 (Small Hit Spark)"},
    {1, "1: MARK_N2 (Medium Hit Spark)"},
    {2, "2: MARK_N3 (Heavy Hit Spark)"},
    {3, "3: Special / Heavy Flash Spark"},
    {4, "4: Slash / Cut Small"},
    {5, "5: Slash / Cut Large"},
    {128, "128 (0x80): None"},
    {255, "255 (0xff): None"},
};

const ConstIdName constants_hit_ses[CONSTANTS_N_HIT_SES] = {
    {0, "0: Default / Silent"},
    {5, "5: SD_NOR_S (Light Punch Hit)"},
    {6, "6: SD_NOR_M (Medium Punch Hit)"},
    {7, "7: SD_NOR_L (Heavy Punch Hit)"},
    {8, "8: Special / Beam Hit"},
    {9, "9: SD_KIK_S (Light Kick Hit)"},
    {10, "10: SD_KIK_M (Medium Kick Hit)"},
    {11, "11: SD_KIK_L (Heavy Kick Hit)"},
    {12, "12: Hard Knockdown / Explosion"},
};

const ConstIdNameDesc constants_bounce_props[CONSTANTS_N_BOUNCE_PROPS] = {
    {0, "BOUNCE_PROP_NONE", "None (Vanilla MvC2)"},
    {1, "BOUNCE_PROP_GROUND", "Ground Bounce (1 per combo)"},
    {2, "BOUNCE_PROP_GROUND_FORCED", "Ground Bounce (Forced / Always)"},
    {3, "BOUNCE_PROP_WALL", "Wall Bounce (1 per combo)"},
    {4, "BOUNCE_PROP_WALL_FORCED", "Wall Bounce (Forced / Always)"},
};

const int constants_dm_pow_tbl[CONSTANTS_N_POW] = {
    400, 500, 600, 700, 800, 900, 1000, 1150,
    1300, 1500, 1700, 2000, 2500, 3000, 3500, 4000,
};

const int constants_back_spd_tbl[CONSTANTS_N_POW] = {
    -1280, -1536, -1792, -2048, -2304, -2560, -2816, -3072,
    -3328, -3584, -3840, -4096, -4352, -4608, -4864, -5120,
};

const ConstBackStepRow constants_back_step_tbl[CONSTANTS_N_BACK_STEP] = {
    {12, {6, 5, 4, 4, 3, 2, 2, 1, 1, 1, 1, -1}},
    {18, {6, 6, 6, 5, 5, 5, 4, 4, 3, 3, 2, 1, 1, 1, 1, 1, -1, -1}},
    {22, {8, 8, 8, 7, 7, 7, 6, 5, 5, 4, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, -1, -1}},
    {22, {10, 10, 10, 9, 9, 9, 8, 7, 7, 6, 5, 4, 3, 3, 3, 3, 1, 1, 1, 1, -1, -1}},
    {14, {11, 11, 9, 9, 7, 7, 5, 5, 2, 2, 0, 0, -1, -1}},
};

/* ---- lookups ---- */

static const ConstIdName *find_id_name(const ConstIdName *tbl, size_t n, int64_t id)
{
    for (size_t i = 0; i < n; i++)
        if (tbl[i].id == id) return &tbl[i];
    return NULL;
}

const ConstChar *constants_char_by_id(int64_t id)
{
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++)
        if (constants_characters[i].id == id) return &constants_characters[i];
    return NULL;
}

bool constants_char_sym_to_id(const char *sym, int *id)
{
    for (size_t i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        if (!strcmp(constants_characters[i].sym, sym)) {
            if (id) *id = constants_characters[i].id;
            return true;
        }
    }
    return false;
}

const ConstIdNameDesc *constants_anim_group_by_id(int64_t group)
{
    for (size_t i = 0; i < CONSTANTS_N_ANIM_GROUPS; i++)
        if (constants_anim_groups[i].id == group) return &constants_anim_groups[i];
    return NULL;
}

bool constants_anim_group_sym_to_id(const char *sym, int *group)
{
    for (size_t i = 0; i < CONSTANTS_N_ANIM_GROUPS; i++) {
        if (!strcmp(constants_anim_groups[i].name, sym)) {
            if (group) *group = constants_anim_groups[i].id;
            return true;
        }
    }
    return false;
}

bool constants_tbl_slug_to_group(const char *slug, int *group)
{
    for (size_t i = 0; i < CONSTANTS_N_TBL_SLUGS; i++) {
        if (!strcmp(constants_tbl_slugs[i].slug, slug)) {
            if (group) *group = constants_tbl_slugs[i].group;
            return true;
        }
    }
    return false;
}

const char *constants_standard_atck_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_standard_atck_names, CONSTANTS_N_STANDARD_ATCK, id);
    return e ? e->name : NULL;
}

bool constants_atck_name_to_id(const char *name, int *id)
{
    for (size_t i = 0; i < CONSTANTS_N_STANDARD_ATCK; i++) {
        if (!strcmp(constants_standard_atck_names[i].name, name)) {
            if (id) *id = constants_standard_atck_names[i].id;
            return true;
        }
    }
    return false;
}

const ConstNormalAnim *constants_normal_anim_to_atck(int64_t group, int64_t anim_idx)
{
    for (size_t i = 0; i < CONSTANTS_N_NORMAL_ANIMS; i++) {
        const ConstNormalAnim *e = &constants_normal_anims[i];
        if (e->group == group && e->anim_idx == anim_idx) return e;
    }
    return NULL;
}

const ConstIdNameDesc *constants_dm_type(int64_t id)
{
    for (size_t i = 0; i < CONSTANTS_N_DM_TYPES; i++)
        if (constants_dm_types[i].id == id) return &constants_dm_types[i];
    return NULL;
}

const char *constants_element_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_elements, CONSTANTS_N_ELEMENTS, id);
    return e ? e->name : NULL;
}

const char *constants_guard_type_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_guard_types, CONSTANTS_N_GUARD_TYPES, id);
    return e ? e->name : NULL;
}

const char *constants_strength_level_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_strength_levels, CONSTANTS_N_STRENGTH_LEVELS, id);
    return e ? e->name : NULL;
}

const char *constants_hit_mark_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_hit_marks, CONSTANTS_N_HIT_MARKS, id);
    return e ? e->name : NULL;
}

const char *constants_hit_se_name(int64_t id)
{
    const ConstIdName *e = find_id_name(constants_hit_ses, CONSTANTS_N_HIT_SES, id);
    return e ? e->name : NULL;
}

/* ---- compute_move_physics ---- */

/* (math.cos(i * (2.0 * math.pi / 32.0)), math.sin(...)) for i = 0 .. 31, as CPython 3.15 on Windows gives them. */
static const double cs_tbl[32][2] = {
    {0x1.0000000000000p+0, 0x0.0p+0},
    {0x1.f6297cff75cb0p-1, 0x1.8f8b83c69a60ap-3},
    {0x1.d906bcf328d46p-1, 0x1.87de2a6aea963p-2},
    {0x1.a9b66290ea1a3p-1, 0x1.1c73b39ae68c8p-1},
    {0x1.6a09e667f3bcdp-1, 0x1.6a09e667f3bcdp-1},
    {0x1.1c73b39ae68c9p-1, 0x1.a9b66290ea1a3p-1},
    {0x1.87de2a6aea964p-2, 0x1.d906bcf328d46p-1},
    {0x1.8f8b83c69a60dp-3, 0x1.f6297cff75cb0p-1},
    {0x1.1a62633145c07p-54, 0x1.0000000000000p+0},
    {-0x1.8f8b83c69a608p-3, 0x1.f6297cff75cb0p-1},
    {-0x1.87de2a6aea962p-2, 0x1.d906bcf328d46p-1},
    {-0x1.1c73b39ae68c6p-1, 0x1.a9b66290ea1a4p-1},
    {-0x1.6a09e667f3bccp-1, 0x1.6a09e667f3bcdp-1},
    {-0x1.a9b66290ea1a4p-1, 0x1.1c73b39ae68c8p-1},
    {-0x1.d906bcf328d46p-1, 0x1.87de2a6aea965p-2},
    {-0x1.f6297cff75cb0p-1, 0x1.8f8b83c69a617p-3},
    {-0x1.0000000000000p+0, 0x1.1a62633145c07p-53},
    {-0x1.f6297cff75cb0p-1, -0x1.8f8b83c69a60ep-3},
    {-0x1.d906bcf328d47p-1, -0x1.87de2a6aea961p-2},
    {-0x1.a9b66290ea1a5p-1, -0x1.1c73b39ae68c6p-1},
    {-0x1.6a09e667f3bcep-1, -0x1.6a09e667f3bccp-1},
    {-0x1.1c73b39ae68c8p-1, -0x1.a9b66290ea1a3p-1},
    {-0x1.87de2a6aea96dp-2, -0x1.d906bcf328d44p-1},
    {-0x1.8f8b83c69a619p-3, -0x1.f6297cff75cafp-1},
    {-0x1.a79394c9e8a0ap-53, -0x1.0000000000000p+0},
    {0x1.8f8b83c69a60cp-3, -0x1.f6297cff75cb0p-1},
    {0x1.87de2a6aea967p-2, -0x1.d906bcf328d45p-1},
    {0x1.1c73b39ae68c5p-1, -0x1.a9b66290ea1a5p-1},
    {0x1.6a09e667f3bcbp-1, -0x1.6a09e667f3bcep-1},
    {0x1.a9b66290ea1a3p-1, -0x1.1c73b39ae68c8p-1},
    {0x1.d906bcf328d44p-1, -0x1.87de2a6aea96ep-2},
    {0x1.f6297cff75cafp-1, -0x1.8f8b83c69a61bp-3},
};

/* dm_no -> the first part of knockdown_label (NULL: "Reaction dm_no=N") */
static const char *kd_label(int64_t dm_no)
{
    switch (dm_no) {
    case 0: return "Ground Hitstun (Launches if Airborne)";
    case 1: return "Air Launch (Air-Techable)";
    case 2: return "Soft Knockdown (No Air Tech, Ground Roll Allowed)";
    case 3: return "Dizzy Launch";
    case 4: return "Sweep Knockdown (Soft KD, Ground Roll Allowed)";
    case 5:
    case 6: return "Hold Stun";
    case 7: return "Spiral Launch (Air-Techable)";
    case 8: return "Spiral Launch (Soft KD, No Air Tech)";
    case 9: return "Ice Freeze Stun";
    case 10: return "Knock Away (Wall Carry)";
    case 11: return "Builtin Ground Bound";
    case 12: return "Snapback (Forces Tag-Out)";
    case 15: return "Electric / Spark Stun";
    case 16: return "Dizzy Crumple";
    case 17: return "Slam (Soft Knockdown, Ground Roll Allowed)";
    case 18: return "Slam (No Air Tech, Soft KD)";
    case 19: return "Sandbag Freeze";
    case 20: return "Anakaris Curse";
    case 21: return "HARD Knockdown (No Air Tech, No Ground Roll)";
    default: return NULL;
    }
}

static int64_t chip_of(int64_t damage)
{
    int64_t c = (int64_t)((double)damage / 8.0); /* int(damage / 8.0) truncates */
    return c > 1 ? c : 1;
}

void constants_compute_move_physics(int64_t damage, int64_t damage_type, int64_t atck_kind, int64_t damage_kind,
                                    int64_t vector, int64_t power, int64_t guard_time, int64_t shc, int64_t hit_flag,
                                    bool has_whiff, int64_t whiff_gauge, ConstMovePhysics *out)
{
    StrBuf sb;
    int64_t chip, blockstun, step_no, pushback = 0, pow_idx, ang_idx, dm_no, hit_atk, hit_def;
    bool is_default;
    double v0, decel, t_slide, total, cs, sn, raw_pow, vx, vy, peak, air, horiz;
    const char *kd;
    sb_init(&sb);
    memset(out, 0, sizeof *out);
    if (damage <= 0) {
        chip = 0;
        sb_puts(&sb, "0 (no base damage)");
    } else if (hit_flag & CONST_NO_CHIP) {
        chip = 0;
        sb_puts(&sb, "0 (NO_CHIP set)");
    } else if (atck_kind & 0xB0) {
        chip = chip_of(damage);
        sb_printf(&sb, "%lld (1/8 of %lld; ATR_CHIP N/A)", (long long)chip, (long long)damage);
    } else {
        chip = 0;
        sb_printf(&sb, "0 (needs A_SPECIAL/A_HYPER or ATR_CHIP; would be %lld)", (long long)chip_of(damage));
    }
    out->chip_reason = sb_take(&sb);

    if (guard_time > 0) {
        blockstun = guard_time;
        is_default = false;
    } else {
        is_default = true;
        if (!(atck_kind & 0xF0) && (damage_kind & CONST_K_LV_MASK)) {
            int64_t lv = damage_kind & CONST_K_LV_MASK;
            blockstun = lv == 32 ? 14 : lv == 16 ? 11 : 18;
        } else {
            blockstun = 18;
        }
    }

    if (damage_kind & (CONST_K_BACK_MAX | CONST_K_LV_MASK)) {
        if (damage_kind & CONST_K_BACK_MAX) {
            step_no = 4;
        } else {
            step_no = ((damage_kind & CONST_K_LV_MASK) >> 4) - 1;
            if (step_no < 0) step_no = 0;
            if (step_no > 4) step_no = 4;
        }
    } else {
        step_no = 0;
        if (power >= 5) step_no++;
        if (power >= 12) step_no++;
    }
    for (int i = 0; i < constants_back_step_tbl[step_no].n; i++)
        if (constants_back_step_tbl[step_no].v[i] > 0) pushback += constants_back_step_tbl[step_no].v[i];

    pow_idx = power & 15;
    v0 = (double)abs(constants_back_spd_tbl[pow_idx]) / 256.0;
    decel = 1.9791666 / CONST_DOT_X_SCALE;
    t_slide = v0 / decel;
    total = 0.5 * v0 * t_slide;
    if (!(total > (double)pushback)) total = (double)pushback; /* max(float(dots), ...) keeps the first on a tie */

    ang_idx = (40 - (vector & 31)) & 31;
    cs = cs_tbl[ang_idx][0];
    sn = cs_tbl[ang_idx][1];
    raw_pow = (double)constants_dm_pow_tbl[pow_idx];
    vx = raw_pow * cs / 150.0;
    vy = raw_pow * sn / 125.0;
    if (vy > 0) {
        double t_peak = vy / 0.375;
        peak = (vy * vy) / (2.0 * 0.375);
        air = 2.0 * t_peak;
        horiz = fabs(vx) * air;
    } else {
        peak = air = horiz = 0.0;
    }

    dm_no = damage_type & CONST_DM_NO_MASK;
    kd = kd_label(dm_no);
    if (kd) sb_puts(&sb, kd);
    else sb_printf(&sb, "Reaction dm_no=%lld", (long long)dm_no);
    if (hit_flag & CONST_BLACK_COMBO) sb_puts(&sb, " | Launcher (SJ Cancel)");
    if (hit_flag & CONST_AERIAL_FINISH) sb_puts(&sb, " | Air Finisher");
    if (damage_type & CONST_FLY_SCREEN) sb_puts(&sb, " | Fly Screen");
    if (damage_type & CONST_NO_VEC) sb_puts(&sb, " | Fixed Trajectory (NO_VEC)");
    if (damage_type & CONST_NO_ZU) sb_puts(&sb, " | No Corner Pushback (NO_ZU)");
    out->knockdown_label = sb_take(&sb);

    if (atck_kind & CONST_A_HYPER) {
        hit_def = 1;
        hit_atk = 0;
        sb_puts(&sb, "Hyper: +0 attacker (+1 defender); 144 = 1 bar");
    } else {
        int64_t base_g = shc & 63;
        if (base_g == 0) {
            if ((atck_kind & 0x40) || (atck_kind & CONST_A_SPECIAL)) base_g = 8;
            else if (has_whiff) base_g = whiff_gauge;
            else base_g = 2;
        }
        hit_def = base_g;
        if (shc & 0x40) {
            hit_atk = 0;
            sb_printf(&sb, "shc 0x40 set: +0 attacker (+%lld defender)", (long long)hit_def);
        } else {
            hit_atk = base_g;
            sb_printf(&sb, "Base +%lld/144 bar (scaled by combo_cnt & gauge_rate_tbl)", (long long)hit_atk);
        }
    }
    out->hit_meter_note = sb_take(&sb);

    out->raw_damage = damage;
    out->chip_damage = chip;
    out->blockstun_frames = blockstun;
    out->blockstun_is_default = is_default;
    out->block_pushback_dots = pushback;
    out->block_pushback_tier = step_no;
    out->ground_pushback_speed_dots = v0;
    out->ground_pushback_total_dots = total;
    out->launch_angle_deg = (double)ang_idx * 11.25;
    out->launch_vx_dots = vx;
    out->launch_vy_dots = vy;
    out->launch_peak_height_dots = peak;
    out->launch_air_time_frames = air;
    out->launch_horiz_distance_dots = horiz;
    out->hit_meter_attacker = hit_atk;
    out->hit_meter_defender = hit_def;
    sb_free(&sb);
}

void constants_move_physics_free(ConstMovePhysics *p)
{
    free(p->chip_reason);
    free(p->knockdown_label);
    free(p->hit_meter_note);
    memset(p, 0, sizeof *p);
}
