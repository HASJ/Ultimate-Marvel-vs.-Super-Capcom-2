/* A small test harness: CHECK macros that count checks and failures and print file:line on failure. */
#ifndef MVC2TOOLS_TEST_H
#define MVC2TOOLS_TEST_H

#include <stddef.h>
#include <stdint.h>

extern int test_checks;   /* checks run so far */
extern int test_failures; /* checks that failed so far */

void test_check(const char *file, int line, int ok, const char *expr);
void test_check_int(const char *file, int line, int64_t a, int64_t b, const char *ea, const char *eb);
void test_check_str(const char *file, int line, const char *a, const char *b, const char *ea, const char *eb);
void test_check_mem(const char *file, int line, const void *a, const void *b, size_t n, const char *ea, const char *eb);
const char *test_root(void); /* the repo root, from the MVC2_REPO_ROOT definition */
const char *test_tmp(void);  /* the scratch folder of the tests (MVC2_TEST_TMP; a top-level run's own <build>/test_tmp/r_*); it exists on return */
const char *test_build_dir(void); /* the build directory (MVC2_TEST_TMP is <build>/test_tmp); the same in every parallel child */
/* Is the game's disc data (<root>/ports/build-dist/disc) there? When it is not (git does not hold it, so a new worktree has
 * none), this counts one failed check that names the folder and how to get it. A suite that cannot run without the data
 * starts with `if (!test_disc()) return;`. */
int test_disc(void);

/* A suite split in parts: a line TEST_SUITE_PARTS(n) at the start of a line of its test_<suite>.c (CMake reads it) makes
 * the runner offer <suite>#1 .. <suite>#n beside the whole suite, and a parallel run (runner.c) runs the parts in their own
 * processes. The suite's function runs once per part and does only its part: test_part_has(i) says whether item i (a
 * character, a case, by its index) belongs to the part this process runs. Run whole (one process, or --jobs 1), test_parts()
 * is 1 and every item belongs. */
#define TEST_SUITE_PARTS(n) enum { TEST_SUITE_PARTS_ = (n) };
int test_part(void);           /* 0-based */
int test_parts(void);          /* 1 for a whole run */
int test_part_has(size_t i);   /* i % test_parts() == test_part() */

#define CHECK(cond) test_check(__FILE__, __LINE__, (cond) ? 1 : 0, #cond)
#define CHECK_INT_EQ(a, b) test_check_int(__FILE__, __LINE__, (int64_t)(a), (int64_t)(b), #a, #b)
#define CHECK_STR_EQ(a, b) test_check_str(__FILE__, __LINE__, (a), (b), #a, #b)
#define CHECK_MEM_EQ(a, b, n) test_check_mem(__FILE__, __LINE__, (a), (b), (n), #a, #b)

#endif
