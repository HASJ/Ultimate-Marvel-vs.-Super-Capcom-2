/* test_run: what is due, and running it. The commands of cmd/mvc2_test.c.
 *
 * A part is answered from the store when its result stands. Otherwise it runs, and what comes of it is recorded only
 * when the run ended by itself with a verdict and its inputs, taken right before the start and again after the end, are
 * the same. */
#ifndef MVC2TOOLS_TEST_RUN_H
#define MVC2TOOLS_TEST_RUN_H

#include <stdbool.h>
#include <stddef.h>

#include "test_registry.h"
#include "util.h"

/* Goes up when the code that judges a run or sets one up changes what a result means: every result is then due. */
#define TEST_JUDGE_VERSION 1

/* The exit codes of mvc2_test. The worst one of the parts wins, in this order. */
enum { TEST_EXIT_PASS, TEST_EXIT_FAILED, TEST_EXIT_USAGE, TEST_EXIT_REFUSED, TEST_EXIT_NO_RESULT };

typedef enum { TEST_COMMAND_NEED, TEST_COMMAND_RUN, TEST_COMMAND_SHOW } TestCommand;

typedef struct {
    const char *root; /* the checkout, UTF-8 */
    TestCommand command;
    const char *const *targets; /* <test> or <test>/<part>,<part> */
    size_t ntargets;
    bool needed, all; /* run: what need lists; every part of every test */
    bool merge;       /* need, run --needed: the tests needed before a merge too */
} TestRunOptions;

int test_run_main(const TestRunOptions *o);

/* What every command is started with beside the caller's environment without its MVC2_* variables: "NAME=value". They are
 * the standard settings of a game run when the test reads the game, and an input of every such test. */
StrList test_run_settings(const TestDef *t);

#endif
