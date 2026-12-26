/* Tests of lib/field_bits (tools/move_editor/field_bits.py): the five cases of tools/move_editor/test_field_bits.py
 * (FieldBitsTests), with the Python's literals. */
#include <stdlib.h>

#include "constants.h"
#include "field_bits.h"
#include "test.h"

void suite_field_bits(void);

#define STRENGTH constants_strength_levels, CONSTANTS_N_STRENGTH_LEVELS
#define GUARD constants_guard_types, CONSTANTS_N_GUARD_TYPES

static void check_label(const ConstIdName *names, size_t n, int64_t value, int hex, const char *want)
{
    char *got = field_bits_choice_label(names, n, value, hex);
    CHECK_STR_EQ(got, want);
    free(got);
}

static void test_merge_bits_keeps_what_the_mask_leaves_out(void)
{
    CHECK_INT_EQ(field_bits_merge_bits(0xFF, 0x00, 0xFE), 0x01);
    CHECK_INT_EQ(field_bits_merge_bits(0x81, 0x7E, 0xFE), 0x7F);
    CHECK_INT_EQ(field_bits_merge_bits(0x8060, 0x0000, 0x8000), 0x0060);
}

static void test_choice_label_names_a_value_or_keeps_its_number(void)
{
    check_label(STRENGTH, 0x10, 2, constants_strength_level_name(0x10));
    check_label(STRENGTH, 0x60, 2, "0x60: Unknown");
    check_label(GUARD, 3, 0, "3: Unknown");
}

static void test_catch2_lift_reads_and_writes_the_lift_word(void)
{
    int64_t lift = -1;
    CHECK(!field_bits_catch2_lift(0x0000, &lift));
    CHECK(!field_bits_catch2_lift(0x0123, &lift)); /* a second catch box, not a lift */
    CHECK(field_bits_catch2_lift(0x8060, &lift));
    CHECK_INT_EQ(lift, 0x60);
    CHECK(field_bits_catch2_lift(0x8000, &lift));
    CHECK_INT_EQ(lift, 0);
    lift = -1;
    CHECK(field_bits_catch2_lift(-0x7FA0, &lift)); /* 0x8060 as a signed 16-bit number */
    CHECK_INT_EQ(lift, 0x60);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x0000, true, 0x60), 0x8060);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x8060, true, 0x40), 0x8040);
    CHECK_INT_EQ(field_bits_with_catch2_lift(-0x7FA0, true, 0x40), 0x8040);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x9260, true, 0x40), 0x9240);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x0123, true, 0x40), 0x8040);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x8060, false, 0), 0x0000);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x0123, false, 0), 0x0123);
    CHECK_INT_EQ(field_bits_with_catch2_lift(0x8060, true, 0x60), 0x8060);
}

static void check_note(int64_t group, int64_t frame_idx, int64_t row, const char *want)
{
    char *got = field_bits_lift_note(group, frame_idx, row);
    CHECK_STR_EQ(got, want);
    free(got);
}

static void test_lift_note_names_the_frames_the_game_does_not_read(void)
{
    static const int64_t others[][3] = {{16, 1, 92}, {21, 0, 92}, {16, 3, 300}, {0, 0, 5}};
    CHECK_STR_EQ(field_bits_lift_only_first,
                 "The game reads the lift only from the first frame of a held animation (group 16, Char_Caught).");
    check_note(16, 0, 92, "");
    check_note(16, 0, 255, "");
    check_note(16, 0, 300, "The game reads the lift from FrameBox row 44: it uses only the low 8 bits of the row number.");
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++)
        check_note(others[i][0], others[i][1], others[i][2], field_bits_lift_only_first);
}

/* The C's own: the hex label of a negative value keeps Python's format (the sign inside the width). */
static void test_negative_hex_label(void)
{
    check_label(STRENGTH, -1, 2, "0x-1: Unknown");
    check_label(STRENGTH, -1, 4, "0x-001: Unknown");
    check_label(GUARD, -7, 0, "-7: Unknown");
}

void suite_field_bits(void)
{
    test_merge_bits_keeps_what_the_mask_leaves_out();
    test_choice_label_names_a_value_or_keeps_its_number();
    test_catch2_lift_reads_and_writes_the_lift_word();
    test_lift_note_names_the_frames_the_game_does_not_read();
    test_negative_hex_label();
}
