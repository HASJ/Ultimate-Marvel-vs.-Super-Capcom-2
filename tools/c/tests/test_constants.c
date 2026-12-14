/* Tests of constants. The expected values come from running Python 3 on tools/move_editor/constants.py. The
 * cdata dump compares every table with the Python in full; these tests check lookups, orders and a few values. */
#include <string.h>

#include "constants.h"
#include "test.h"

void suite_constants(void);

static void test_characters(void)
{
    const ConstChar *c;
    int id = -1;
    CHECK_INT_EQ(constants_characters[0].id, 0);
    CHECK_STR_EQ(constants_characters[0].name, "Ryu");
    CHECK_STR_EQ(constants_characters[58].sym, "PL_SERVBOT");
    for (int i = 0; i < CONSTANTS_N_CHARACTERS; i++) CHECK_INT_EQ(constants_characters[i].id, i); /* the list is in id order */

    c = constants_char_by_id(0x0A);
    CHECK(c != NULL);
    CHECK_STR_EQ(c->name, "Rogue");
    CHECK_STR_EQ(c->sym, "PL_ROGUE");
    c = constants_char_by_id(0x39);
    CHECK_STR_EQ(c->name, "Wolverine (Bone)");
    CHECK(constants_char_by_id(0x3B) == NULL);
    CHECK(constants_char_by_id(-1) == NULL);
    CHECK(constants_char_by_id(999) == NULL);

    CHECK(constants_char_sym_to_id("PL_SERVBOT", &id));
    CHECK_INT_EQ(id, 0x3A);
    CHECK(constants_char_sym_to_id("PL_ABYSS2", &id));
    CHECK_INT_EQ(id, 0x19);
    CHECK(!constants_char_sym_to_id("PL_NOBODY", &id));
    CHECK(!constants_char_sym_to_id("", NULL));
    /* every symbol is unique and finds its own id */
    for (int i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        CHECK(constants_char_sym_to_id(constants_characters[i].sym, &id));
        CHECK_INT_EQ(id, i);
    }
}

/* The sides of docs/balance/README.md (the user's table of 2026-12-14): 28 and 28, and none for Abyss's three ids. */
static void test_sides(void)
{
    int capcom = 0, marvel = 0;
    for (int i = 0; i < CONSTANTS_N_CHARACTERS; i++) {
        const ConstChar *c = &constants_characters[i];
        capcom += c->side == CONST_SIDE_CAPCOM;
        marvel += c->side == CONST_SIDE_MARVEL;
        CHECK_INT_EQ(c->side == CONST_SIDE_NONE, i >= 0x18 && i <= 0x1A);
    }
    CHECK_INT_EQ(capcom, 28);
    CHECK_INT_EQ(marvel, 28);
    static const int some_marvel[] = {0x06, 0x07, 0x39, 0x29, 0x2C, 0x34, 0x36};
    static const int some_capcom[] = {0x00, 0x05, 0x10, 0x11, 0x13, 0x26, 0x3A};
    for (size_t i = 0; i < sizeof some_marvel / sizeof *some_marvel; i++)
        CHECK_INT_EQ(constants_characters[some_marvel[i]].side, CONST_SIDE_MARVEL);
    for (size_t i = 0; i < sizeof some_capcom / sizeof *some_capcom; i++)
        CHECK_INT_EQ(constants_characters[some_capcom[i]].side, CONST_SIDE_CAPCOM);
}

static void test_weight_and_physics_tables(void)
{
    int sum = 0;
    for (int i = 0; i < CONSTANTS_N_CHARACTERS; i++) sum += constants_weight_tbl[i];
    CHECK_INT_EQ(sum, 200);
    CHECK_INT_EQ(constants_weight_tbl[0x0D], 6); /* Hulk */
    CHECK_INT_EQ(constants_weight_tbl[1], 4);
    CHECK_INT_EQ(constants_weight_tbl[24], 7);
    CHECK_INT_EQ(constants_weight_tbl[58], 0);

    sum = 0;
    for (int i = 0; i < CONSTANTS_N_POW; i++) sum += constants_dm_pow_tbl[i];
    CHECK_INT_EQ(sum, 25550);
    CHECK_INT_EQ(constants_dm_pow_tbl[0], 400);
    CHECK_INT_EQ(constants_dm_pow_tbl[15], 4000);
    sum = 0;
    for (int i = 0; i < CONSTANTS_N_POW; i++) sum += constants_back_spd_tbl[i];
    CHECK_INT_EQ(sum, -51200);
    CHECK_INT_EQ(constants_back_spd_tbl[0], -1280);
    CHECK_INT_EQ(constants_back_spd_tbl[15], -5120);

    {
        static const int lens[5] = {12, 18, 22, 22, 14};
        static const int sums[5] = {29, 52, 76, 108, 66};
        for (int r = 0; r < CONSTANTS_N_BACK_STEP; r++) {
            int s = 0;
            CHECK_INT_EQ(constants_back_step_tbl[r].n, lens[r]);
            for (int i = 0; i < constants_back_step_tbl[r].n; i++) s += constants_back_step_tbl[r].v[i];
            CHECK_INT_EQ(s, sums[r]);
        }
        CHECK_INT_EQ(constants_back_step_tbl[4].v[0], 11);
        CHECK_INT_EQ(constants_back_step_tbl[4].v[13], -1);
    }
}

static void test_animation_tables(void)
{
    const ConstIdNameDesc *g;
    const ConstNormalAnim *n;
    int v = -1;
    g = constants_anim_group_by_id(26);
    CHECK(g != NULL);
    CHECK_STR_EQ(g->name, "Char_Fly");
    CHECK_STR_EQ(g->desc, "Flight Movement");
    CHECK(constants_anim_group_by_id(27) == NULL);
    CHECK(constants_anim_group_sym_to_id("Char_Grp25", &v));
    CHECK_INT_EQ(v, 25);
    CHECK(!constants_anim_group_sym_to_id("Char_None", &v));

    CHECK(constants_tbl_slug_to_group("air_guard", &v));
    CHECK_INT_EQ(v, 6);
    CHECK(constants_tbl_slug_to_group("fly", &v));
    CHECK_INT_EQ(v, 26);
    CHECK(!constants_tbl_slug_to_group("none", &v));
    CHECK_STR_EQ(constants_tbl_slugs[0].slug, "stand");
    CHECK_STR_EQ(constants_tbl_slugs[26].slug, "fly");

    CHECK_STR_EQ(constants_standard_atck_name(0x00), "ATCK_STAND_LP");
    CHECK_STR_EQ(constants_standard_atck_name(0x11), "ATCK_JUMP_HK");
    CHECK(constants_standard_atck_name(0x12) == NULL);
    CHECK(constants_atck_name_to_id("ATCK_JUMP_HK", &v));
    CHECK_INT_EQ(v, 0x11);
    CHECK(constants_atck_name_to_id("ATCK_CROUCH_MK", &v));
    CHECK_INT_EQ(v, 0x0A);
    CHECK(!constants_atck_name_to_id("ATCK_NONE", &v));

    n = constants_normal_anim_to_atck(11, 3);
    CHECK(n != NULL);
    CHECK_INT_EQ(n->atck_no, 0x0C);
    CHECK_STR_EQ(n->name, "Super Jump LP");
    n = constants_normal_anim_to_atck(12, 5);
    CHECK_INT_EQ(n->atck_no, 0x11);
    CHECK_STR_EQ(n->name, "Super Jump HK");
    CHECK(constants_normal_anim_to_atck(7, 3) == NULL);
    CHECK(constants_normal_anim_to_atck(13, 0) == NULL);
    /* the last entry of the Python dict */
    CHECK_INT_EQ(constants_normal_anims[CONSTANTS_N_NORMAL_ANIMS - 1].group, 12);
    CHECK_INT_EQ(constants_normal_anims[CONSTANTS_N_NORMAL_ANIMS - 1].anim_idx, 5);
}

static void test_name_tables(void)
{
    const ConstIdNameDesc *d = constants_dm_type(21);
    CHECK(d != NULL);
    CHECK_STR_EQ(d->name, "21: dm_buttobi_ukemi_ng - HARD Knockdown");
    CHECK_STR_EQ(d->desc, "Untechable in air AND ukemi_flag=0 (no ground tech roll)");
    CHECK(constants_dm_type(22) == NULL);
    CHECK_STR_EQ(constants_dm_type(0)->name, "0: ZU - Ground Pushback");

    CHECK_STR_EQ(constants_element_name(7), "7: Element 7");
    CHECK(constants_element_name(8) == NULL);
    CHECK_STR_EQ(constants_guard_type_name(0x08), "8: A_GUARD_NG (Unblockable)");
    CHECK(constants_guard_type_name(0x01) == NULL);
    CHECK_STR_EQ(constants_strength_level_name(0x40), "0x40: Above Heavy (4th pushback row - 18f default blockstun)");
    CHECK(constants_strength_level_name(0x50) == NULL);
    CHECK_STR_EQ(constants_hit_mark_name(255), "255 (0xff): None");
    CHECK_INT_EQ(constants_hit_marks[6].id, 128);
    CHECK(constants_hit_mark_name(6) == NULL);
    CHECK_STR_EQ(constants_hit_se_name(12), "12: Hard Knockdown / Explosion");
    CHECK_INT_EQ(constants_hit_ses[1].id, 5);
    CHECK(constants_hit_se_name(1) == NULL);

    CHECK_INT_EQ(constants_bounce_props[4].id, 4);
    CHECK_STR_EQ(constants_bounce_props[4].name, "BOUNCE_PROP_WALL_FORCED");
    CHECK_STR_EQ(constants_bounce_props[4].desc, "Wall Bounce (Forced / Always)");
}

static void test_scalars(void)
{
    CHECK(CONST_DOT_X_SCALE == 1.6666666666666667);
    CHECK(CONST_DOT_Y_SCALE == 2.142857142857143);
    CHECK_INT_EQ(CONST_PUSH_BOX_BASE, 252);
    CHECK_INT_EQ(CONST_BOX_MASK, 0x1FFF);
    CHECK_INT_EQ(CONST_K_LL, 0xB0);
    CHECK_INT_EQ(CONST_K_LV_MASK, 0x70);
    CHECK_INT_EQ(CONST_AERIAL_FINISH, 0x80);
    CHECK_INT_EQ(CONST_NO_CHIP, 0x02);
    CHECK_INT_EQ(CONST_END_OF_DATA, 0x80);
    CHECK_INT_EQ(CONST_AS, 4);
}

void suite_constants(void)
{
    test_characters();
    test_sides();
    test_weight_and_physics_tables();
    test_animation_tables();
    test_name_tables();
    test_scalars();
}
