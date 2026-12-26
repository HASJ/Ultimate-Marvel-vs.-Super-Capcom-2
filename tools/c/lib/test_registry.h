/* test_registry: the registered tests, one small text file each in tests/registry/<name>.txt.
 *
 * A line is a word and what it says; '#' starts a comment at the start of a line or after a blank.
 *   name      the test's name, which is the file's
 *   asks      the question it answers
 *   kind      check (passes or fails) or measurement (rows, compared with the accepted ones)
 *   parts     char (every character outside Abyss), checks (the self-check flags of the game that have a function, from
 *             ports/port/sdl/check_flags.h), suites PROGRAM ... (the suites that the --list of those test runners calls slow)
 *             or the names of the parts; left out: the test is one part
 *   without   with parts checks: "FLAG: why" for a check that is no part; may repeat
 *   passes    with parts checks: "FLAG: text" for each part; it passes with exit code 0 and that text in the game's log
 *   run       the command of one part; "..." holds a word with blanks. {part}, {root} (the repository), {out} (a folder for
 *             what it writes) and {dist} (the part's run folder of the game) are replaced; with parts suites also {runner}
 *             (the program that has the part) and {parts} (the names of all parts to run: one command runs them together)
 *             and {declared} (the suites of the declared lines)
 *   accepted  a measurement's file of accepted rows, with {part}
 *   team      A with B,C against X,Y,Z: who stands in the run, as ids or {part}; "team XX: ..." is part XX's own line
 *   reads     inputs, may repeat: game:shared, game:char/XX, game:team, game:all, tool:NAME, dist:PATH, file:PATH, beside:PATH. A path may be a
 *             pattern (* ? **). Left out: the test reads everything git knows of
 *   when      change, merge or release
 *   limit     N s or N min, for all parts together (5 min when left out)
 *   pc        N at once, alone
 *   needs     sound: the reason
 *   declared  with {declared} in the run line, may repeat: the suites, by their plain names, whose inputs are the reads lines.
 *             Of the others the runner says what they read (tests/runner_reads.h), in {out}/<part>.txt
 * Anything else is an error that names the file and the line. Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_TEST_REGISTRY_H
#define MVC2TOOLS_TEST_REGISTRY_H

#include <stdbool.h>
#include <stddef.h>

#include "char_reach.h"
#include "util.h"

#define TEST_REGISTRY_FOLDER "tests/registry"
#define TEST_LIMIT_S 300 /* of a test that sets none */
#define TEST_ONE_PART "all" /* the part of a test without a parts line */

enum { TEST_KIND_CHECK, TEST_KIND_MEASUREMENT };
enum { TEST_WHEN_CHANGE, TEST_WHEN_MERGE, TEST_WHEN_RELEASE, TEST_WHEN_ASKED };

typedef struct {
    char *name, *asks, *run, *accepted, *needs; /* accepted and needs may be NULL */
    StrList reads, parts;                       /* parts is never empty */
    StrList teams;                              /* "XX: text" for part XX, " text" for all others */
    StrList from;                               /* the words of a parts line that names where the parts are listed */
    StrList without, passes;                    /* "flag: text" */
    StrList loud;                               /* parts checks: those that keep the sound */
    StrList declared;                           /* parts suites: those whose inputs are the reads lines, by their plain names */
    StrList runners;                            /* parts suites: the program of each part, beside parts */
    char *unknown;                              /* the parts cannot be told yet (a runner is not built): why; or NULL */
    int kind, when, jobs;                       /* jobs: parts at once */
    bool alone, whole;                          /* whole: no parts line, its one part is TEST_ONE_PART */
    bool together;                              /* {parts}: one command runs all the parts that are due */
    bool lists;                                 /* {declared}: the runner lists what the other suites read */
    long limit_s;
} TestDef;

/* Reads every file of the registry, in the order of their names. No folder means no tests. */
bool test_registry_load(const char *root, TestDef **defs, size_t *n, char **err);
void test_registry_free(TestDef *defs, size_t n);
const TestDef *test_registry_find(const TestDef *defs, size_t n, const char *name);

/* Who stands in a part's run; false when no team line covers the part. text (malloc'ed, may be NULL) is the line with
 * the part filled in. */
bool test_registry_team(const TestDef *t, const char *part, bool members[CHAR_REACH_CHARS], char **text);
/* The text of a part's passes line, or NULL. */
const char *test_registry_passes(const TestDef *t, const char *part);
/* Does a part's run keep the sound? */
bool test_registry_loud(const TestDef *t, const char *part);
const char *test_registry_runner(const TestDef *t, const char *part); /* parts suites: the program that has it */
/* Is what the part reads known by the list of its last run, and not by the reads lines? */
bool test_registry_traced(const TestDef *t, const char *part);
int test_registry_char(const char *part); /* the character a part is named after, or -1 */
/* The words of a run line, its placeholders still in them. */
StrList test_registry_words(const char *run);
/* "text" with every {name} replaced by its value. Malloc'ed. */
char *test_registry_fill(const char *text, const char *name, const char *value);
bool test_registry_uses_game(const TestDef *t); /* one of its reads is a game: one */

#endif
