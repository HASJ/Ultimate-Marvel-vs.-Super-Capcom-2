/*
 * checks.c  The self-checks of mvc2dc.exe: which flag runs which function is the table in check_flags.h
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sdl_front.h"
#include "naomi_host.h"
#include "input_sdl.h"
#include "menu_sdl.h"
#include "patch_dll.h"
#include "replay.h"
#include "replay_store.h"
#include "ggpo_glue.h"
#include "net_ui.h"
#include "savestate.h"
#include "training.h"
#include "training_displays.h"
#include "training_movelist.h"
#include "training_dummy.h"
#include "training_measure.h"
#include "versus_rec.h"
#include "vs_names.h"

#include "check_flags.h"
#include "checks.h"

/* both --measure-movelist <jobs> <out> and --measure-movelist=<jobs> --measure-out=<out> */
static int run_measure(void) {
    const char* out_path = cli_get_opt("measure-out") != NULL ? cli_get_opt("measure-out")
                                                              : cli_get_opt_n("measure-movelist", 1);
    return training_measure_run_cli(cli_get_opt("measure-movelist"), out_path);
}

static int run_replay_verify(void) {
    return replay_run_verify_cli(cli_get_opt("replay-verify"));
}

static int run_takeover(void) {
    return replay_run_takeover_test_cli(cli_get_opt("takeover-test"));
}

int checks_run(int* rc) {
#define CF_RUN_ROW(id, kind, name, args, tr, snd, var, run, what)   \
    {                                                               \
        int (*fn)(void) = run;                                      \
        if (fn != NULL && check_row_fires(kind, name, var)) {       \
            *rc = fn();                                             \
            return 1;                                               \
        }                                                           \
    }
    CHECK_ROWS(CF_RUN_ROW)
#undef CF_RUN_ROW
    return 0;
}

static int by_hand(int kind, const char* name) {
    if (host_env_str("MVC2_TEST_RUN") != NULL || strcmp(name, "versus-rec-check") == 0) {
        return 0;
    }
    if (strcmp(name, "measure-movelist") == 0) {
        fprintf(stderr, "--%s starts through mvc2_test only: tools/c/build/mvc2_test probe JOBS, or mvc2_test run measure-cast/ID "
                "(docs/TESTING.md)\n", name);
    } else if (kind == CF_OPT) {     /* it takes a file, so it is no part of game-checks */
        fprintf(stderr, "--%s starts through mvc2_test only: tools/c/build/mvc2_test probe -- --%s FILE (docs/TESTING.md)\n",
                name, name);
    } else {
        fprintf(stderr, "--%s starts through mvc2_test only: tools/c/build/mvc2_test run game-checks/%s (docs/TESTING.md)\n",
                name, name);
    }
    return 1;
}

int checks_refused(void) {
#define CF_HAND_ROW(id, kind, name, args, tr, snd, var, run, what)                  \
    {                                                                               \
        int (*fn)(void) = run;                                                      \
        if (fn != NULL && check_row_fires(kind, name, var) && by_hand(kind, name)) {\
            return 1;                                                               \
        }                                                                           \
    }
    CHECK_ROWS(CF_HAND_ROW)
#undef CF_HAND_ROW
    return 0;
}

static void list_row(FILE* f, const char* name, const char* var, const char* what) {
    if (var != NULL) {
        fprintf(f, "- `--%s` (or the variable `%s`): %s\n", name, var, what);
    } else {
        fprintf(f, "- `--%s`: %s\n", name, what);
    }
}

int checks_write_list(const char* path) {
    FILE* f = fopen(path, "wb");     /* binary: the README's line ends are LF */
    if (f == NULL) {
        fprintf(stderr, "--check-list: cannot write %s\n", path);
        return 1;
    }
    /* the checks and the flags that make a test run; the other rows are for the command line's reader */
#define CF_LIST_ROW(id, kind, name, args, tr, snd, var, run, what)   \
    {                                                                \
        int (*fn)(void) = run;                                       \
        if (fn != NULL || (tr) != 0) {                               \
            list_row(f, name, var, what);                            \
        }                                                            \
    }
    CHECK_ROWS(CF_LIST_ROW)
#undef CF_LIST_ROW
    return fclose(f) == 0 ? 0 : 1;
}
