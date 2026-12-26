/* The pure parts of the parallel test runner (runner.c): how the suites are divided among the child processes, and how
 * one child's output is read back. Linked into tools_c_tests and move_editor_tests. */
#ifndef MVC2TOOLS_RUNNER_SHARES_H
#define MVC2TOOLS_RUNNER_SHARES_H

#include <stdbool.h>
#include <stddef.h>

/* The seconds of a suite whose time is not known (a negative value in seconds[]). */
#define RUNNER_UNKNOWN_SECONDS 10.0

/* Divide the n suites among jobs shares (share_of[i] in 0..jobs-1; jobs < 1 counts as 1). Every suite whose name starts
 * with "pages_" goes in share 0, together (they share generation work and one of them runs minutes alone), but for a part of a split
 * suite (a name with "#"), which is placed like any other suite. Each other
 * suite goes, longest first (ties: by name, then by position), into the share with the least total so far, the lowest
 * index on a tie. seconds[i] < 0 means unknown and counts as RUNNER_UNKNOWN_SECONDS. Deterministic.
 * One exception: "pages_changed#2" and "pages_changed#4", when both are among the names, are placed as one suite (under
 * the name of the first, with the sum of their times) and get the same share, because part 4 then runs on part 2's tree
 * (test_pages_changed.c). Either of them without the other is placed like any other suite. */
void runner_shares(const char *const *names, const double *seconds, size_t n, int jobs, int *share_of);

/* What one child printed about one of its suites. */
typedef struct {
    bool reported; /* its line "<name>: N checks, M failures, S s" is in the output */
    int checks, failures;
    double seconds;
    size_t text_off, text_len; /* the output from after the previous suite's line to the end of this suite's line */
} RunnerSuiteResult;

/* Read a child's output. names[0..n-1] are the suites it was asked to run; res[i] gets the result for names[i]. The
 * totals line ("total: ...") sets *has_totals when not NULL. *tail_off (when not NULL) gets the offset of the first byte
 * after the last suite line found (the output of a suite that did not finish, or the totals line). Returns the number of
 * suites with no line: each counts one failure. */
size_t runner_parse_child(const char *out, const char *const *names, size_t n, RunnerSuiteResult *res, bool *has_totals,
                          size_t *tail_off);

/* The parse above takes the LAST line of each suite (a test may echo another run's output), and a totals line counts only
 * after the last suite line. */

/* Remove the CR of every CR LF pair in text[0..len-1] in place (a child's text-mode output, written again in text mode); returns the new
 * length. */
size_t runner_strip_cr(char *text, size_t len);

/* What is wrong with a share beside the suites it did not report: the child ran past its timeout (and was stopped), ended
 * without its totals line, or its exit code disagrees with the failures it reported (0 for none, else 1). */
typedef enum { RUNNER_SHARE_OK, RUNNER_SHARE_TIMED_OUT, RUNNER_SHARE_NO_TOTALS, RUNNER_SHARE_BAD_EXIT } RunnerShareProblem;
RunnerShareProblem runner_share_problem(bool started, bool timed_out, bool has_totals, int exit_code, int reported_failures);

/* The command line of a runner. Owned: --jobs N, --timeout S, --no-times, --one-output,
 * --reads DIR, --reads-file FILE, --exact NAME... and --declared NAME... (the names up to the next --option).
 * Any other --option belongs to a test's own helper process (tools_c_tests editor_data --stream-owner-helper, move_editor_tests
 * app_save --save-helper wait=...): it is not read, selects nothing, sets foreign, and the run stays in this process so the
 * helper sees its own argv. Every other argument is a filter (a substring of suite names), as it always was. */
typedef struct {
    int jobs, timeout_s; /* 0: not given */
    bool no_times, foreign, have_selector;
    bool one_output;                    /* --one-output: standard error goes where standard output goes */
    const char *reads, *reads_file;     /* --reads DIR and --reads-file FILE (runner.c); NULL: not given */
    const char **filters, **exact, **declared; /* pointers into argv */
    size_t nfilters, nexact, ndeclared;
    const char *error; /* the option that lacks its value, or the bad value of --jobs or --timeout */
} RunnerArgs;

bool runner_parse_args(int argc, char **argv, RunnerArgs *a); /* false: a->error */
void runner_args_free(RunnerArgs *a);

#endif
