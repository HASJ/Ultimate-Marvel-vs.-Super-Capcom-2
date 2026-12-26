/* test_probe: one game run to find something out ("probe" of cmd/mvc2_test.c). It is no registered test and proves nothing
 * later; but on the same installed files, with the same jobs and settings, the last answer is given instead of a run.
 *
 * What it depends on is the installed build byte for byte, not the tree. Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_TEST_PROBE_H
#define MVC2TOOLS_TEST_PROBE_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

#define TEST_PROBE "probe"   /* its folder in the store; no registered test may have this name */
#define TEST_PROBE_LIMIT_MS 25000 /* of processor time, without a reason for more */

typedef struct {
    const char *root;           /* the checkout */
    const char *build;          /* the folder of the build; NULL: ports/build-dist of root */
    const char *jobs;           /* a job file (ports/docs/measuring.md); NULL: args */
    const char *const *args;    /* the game's arguments */
    size_t nargs;
    const char *teams;          /* "P1a,P1b/P2a,P2b,P2c"; NULL: the standard ones */
    const char *reason;         /* of --long: no limit of processor time, and through the queue; NULL: none */
    const char *again;          /* run it although an answer stands: the reason; NULL: none */
    const char *frames;         /* with args: MVC2_FRAMES; NULL: until the game ends */
    bool trace, sound;
    const StrList *own;         /* mvc2_test's own arguments, for the queue */
} TestProbeOptions;

/* The exit code of mvc2_test (test_run.h). */
int test_probe_main(const TestProbeOptions *o);

#endif
