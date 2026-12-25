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

typedef enum { TEST_COMMAND_NEED, TEST_COMMAND_RUN, TEST_COMMAND_SHOW, TEST_COMMAND_ACCEPT, TEST_COMMAND_COMPARE } TestCommand;

typedef struct {
    const char *root; /* the checkout, UTF-8 */
    TestCommand command;
    const char *const *targets; /* <test> or <test>/<part>,<part>; compare: one, and two versions or keys */
    size_t ntargets;
    bool needed, all; /* run: what need lists; every part of every test */
    bool merge;       /* need, run --needed: the tests needed before a merge too */
} TestRunOptions;

int test_run_main(const TestRunOptions *o);

/* What the command of a part is started with beside the caller's environment without its MVC2_* variables: "NAME=value". For a
 * test that reads the game they are the standard settings of a game run, with the team of the part when its line names two
 * partners and three opponents. They are an input of every such test. */
StrList test_run_settings(const TestDef *t, const char *part);

/* Runs this program again with args (UTF-8, without its own name) through the PC's queue, and gives its exit code. queue is
 * the command from settings.txt of the store: it waits for its turn, passes output and exit code through, takes --all
 * (alone) for a run that has the PC to itself, and sets HEAVY_SLOT for what it starts. The caller does not queue when
 * HEAVY_SLOT is set, holds no lock, and takes *err (malloc'ed) when the queue itself failed. */
int test_run_queued(const char *queue, const StrList *args, bool alone, char **err);

/* What the answers of mvc2_test are written with. */
void test_run_say(const char *fmt, ...) UTIL_PRINTF(1, 2); /* a line; the caller may be waiting for it, so it goes out at once */
int test_run_complain(int code, const char *what);         /* a line on standard error; gives code */
void test_run_tail(const char *text, size_t len);          /* the last lines of an output */
void test_run_utc(char out[32]);                           /* now, "2026-12-24 14:20:05.123" */
/* Such a time as "14:20 today", "14:20 yesterday" or "on 2026-12-20", on this PC's clock. Malloc'ed. */
char *test_run_moment(const char *utc);

#endif
