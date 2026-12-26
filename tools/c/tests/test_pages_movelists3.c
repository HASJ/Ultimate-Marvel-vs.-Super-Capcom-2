/* The cases of tools/test_movelists.py on made-up input or a failing check, as the suite pages_movelists3.
 *
 *   - GeneratorTests.test_check_detects_damage: Ryu's shared page (pages_shared.h) is written to an out-root under
 *     test_tmp() (tp3_damage) by gen_outputs_write_all; tools/c/build/gen_movelists --chars 00 --check passes on it,
 *     then fails once the first tab-C-tab of char_00.ml becomes tab-Z-tab. check_outputs is in the program
 *     (cmd/gen_movelists.c, static), so the case runs the program.
 *   - StarterPageTests.test_invuln_label_format: made-up spans
 *
 * The Python cases that pin rows, names or jobs of real pages, or the tracked measured rows (TimerAndAssistTests,
 * HitstunInitTickTests, BusyTimerRowTests, CommandGrabFreezeTests' catalog marks, StarterPageTests,
 * FullPageBatchC/D/E, CommandRowTests) and the --check passes (GeneratorTests and
 * TimerAndAssistTests.test_check_passes) are not ported: the suite pages_generated compares every generated file with the tracked one, and holds the
 * whole-page checks (the button guard, the 720 rotation, the skipped combos and throws, the measured chain rows). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frame_data.h"
#include "gen_page.h"
#include "pages_shared.h"
#include "proc.h"
#include "test.h"
#include "util.h"

void suite_pages_movelists3(void);

#define N_OF(a) (sizeof(a) / sizeof((a)[0]))

/* the build directory (the same in every parallel child, whose test_tmp() is <build>/test_tmp/job<k>) */
static char *program_path(const char *name)
{
    return util_path_join(test_build_dir(), name);
}

/* gm.main(args): the exit code of tools/c/build/gen_movelists with these arguments; -1 when it could not start. */
static int run_gen_movelists(const char *const *args, size_t n, char **out)
{
    char *exe = program_path("gen_movelists.exe");
    const char *argv[8];
    size_t argc = 0;
    argv[argc++] = exe;
    for (size_t i = 0; i < n && argc < N_OF(argv); i++) argv[argc++] = args[i];
    ProcResult res;
    char *err = NULL;
    int code = -1;
    if (proc_run(argv, argc, NULL, &res, &err, NULL)) {
        code = res.code;
        if (out) *out = util_xstrdup(res.out ? res.out : "");
        proc_result_free(&res);
    } else {
        fprintf(stderr, "pages_movelists3: cannot run %s: %s\n", exe, err ? err : "");
        if (out) *out = util_xstrdup("");
        free(err);
    }
    free(exe);
    return code;
}

/* ---- GeneratorTests.test_check_detects_damage ---- */

static void test_check_detects_damage(void)
{
    const GenCharPage *ryu = pages_shared_page(0x00);
    char *root = util_path_join(test_tmp(), "tp3_damage");
    GenOutputs outs = gen_outputs_under(root);
    char *path = gen_outputs_char_file(outs.ml_dir, 0x00, ".ml");
    const char *args[] = {"--chars", "00", "--out-root", root, "--check"};
    if (ryu) {
        GenPages one = {(GenCharPage *)ryu, 1, 1};
        char *text;
        gen_outputs_write_all(&one, &outs, true);
        /* the undamaged out-root passes, so the failure below comes from the damage */
        CHECK_INT_EQ(run_gen_movelists(args, N_OF(args), NULL), 0);
        text = util_read_text(path);
        CHECK(text != NULL);
        if (text) {
            char *at = strstr(text, "\tC\t");
            CHECK(at != NULL);
            if (at) at[1] = 'Z';
            CHECK(util_write_text(path, text));
            free(text);
            CHECK_INT_EQ(run_gen_movelists(args, N_OF(args), NULL), 1);
        }
    }
    free(path);
    gen_outputs_free(&outs);
    free(root);
}

/* ---- StarterPageTests.test_invuln_label_format ---- */

static void test_invuln_label(void)
{
    static const FdSpan one[] = {{1, 13}}, two[] = {{1, 7}, {12, 20}}, five[] = {{5, 5}};
    char *s;
    s = frame_data_invuln_label(one, N_OF(one));
    CHECK_STR_EQ(s, "Invuln:1-13F");
    free(s);
    s = frame_data_invuln_label(two, N_OF(two));
    CHECK_STR_EQ(s, "Invuln:1-7F;12-20F");
    free(s);
    s = frame_data_invuln_label(five, N_OF(five));
    CHECK_STR_EQ(s, "Invuln:5F");
    free(s);
    s = frame_data_invuln_label(NULL, 0);
    CHECK_STR_EQ(s, "");
    free(s);
}

void suite_pages_movelists3(void)
{
    test_invuln_label();
    test_check_detects_damage();
}
