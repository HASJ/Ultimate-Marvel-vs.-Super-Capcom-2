/* test_sel_move_names: tools/sel_move_names.py (no Python test covers it). The rendered text against
 * src/sel_move_name.c (the stale check of --check), and c_string on fixed strings. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sel_move_names.h"
#include "test.h"
#include "util.h"

void suite_sel_move_names(void);

static void test_c_string(void)
{
    static const struct {
        const char *in, *want;
    } cases[] = {
        {"Mega Buster", "\"Mega Buster\""},
        {"a\"b", "\"a\\\"b\""},
        {"a\\b", "\"a\\\\b\""},
        {"", "\"\""},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        char *got = sel_move_names_c_string(cases[i].in);
        CHECK_STR_EQ(got, cases[i].want);
        free(got);
    }
}

static void test_render(void)
{
    FdSelMoves moves[SEL_MOVE_NAMES_CHARS];
    char *text, *path, *file_text;
    for (int ch = 0; ch < SEL_MOVE_NAMES_CHARS; ch++) frame_data_sel_moves(test_root(), ch, &moves[ch]);
    text = sel_move_names_render(moves);
    path = util_path_join(test_root(), "src/sel_move_name.c");
    file_text = util_read_text(path);
    CHECK(file_text != NULL);
    if (file_text && strcmp(file_text, text)) fprintf(stderr, "  src/sel_move_name.c differs from render(read_moves())\n");
    CHECK(file_text && !strcmp(file_text, text));
    free(file_text);
    free(path);
    free(text);
    for (int ch = 0; ch < SEL_MOVE_NAMES_CHARS; ch++) frame_data_sel_moves_free(&moves[ch]);
}

void suite_sel_move_names(void)
{
    test_c_string();
    test_render();
}
