/* What test_run.c (what is due, the answers) and test_run_parts.c (the runs) share. */
#ifndef MVC2TOOLS_TEST_RUN_PRIV_H
#define MVC2TOOLS_TEST_RUN_PRIV_H

#include "test_inputs.h"
#include "test_registry.h"
#include "test_run.h"
#include "test_store.h"

typedef enum { ITEM_STANDS, ITEM_DUE, ITEM_STALE, ITEM_UNKNOWN } ItemState;

/* One part of one test, and how it stands. */
typedef struct {
    const TestDef *t;
    const char *part;
    char *label; /* "test/part", or "test" for a test of one part */
    ItemState state;
    char *why;   /* not ITEM_STANDS: why not */
    TestInputs in;
    TestRecord rec; /* ITEM_STANDS; its verdict is PASS or FAIL, also for a measurement */
    StrList diffs;  /* of a measurement: how its rows differ from the accepted ones */
} Item;
typedef VEC(Item) Items;

typedef struct {
    TestTree *tree;
    TestStore *store;
    TestDef *defs;
    size_t ndefs;
    char *version;
    StrList commands; /* what the refusals said would help */
    const TestDef *same; /* the parts of this test have equal inputs, and these are they; NULL: not taken yet */
    TestInputs same_in;
} Run;

/* Works out the item's state from the tree, the builds and the store as they are. */
void test_run_look(Run *r, Item *it);
void test_run_look_end(Item *it); /* frees what a look found */
/* Everything is looked at again from here on (test_tree_refresh). */
void test_run_refresh(Run *r, bool ran);
bool test_run_inputs(Run *r, const Item *it, TestInputs *out, char **err);
/* The rows of a measurement in a run's files, compared with the accepted ones as they are now: the differences. False with
 * *err when either cannot be read, or when the rows are not whole. now (may be NULL) gets the rows. */
bool test_run_rows(Run *r, const Item *it, const char *files, StrList *diffs, MeasureResults *now, char **err);
char *test_run_accepted(const Run *r, const Item *it); /* the file with a part's accepted rows; malloc'ed */
void test_run_say_diffs(const Item *it);
int test_run_code(const TestRecord *rec); /* the exit code for a record that stands */
char *test_run_duration(double seconds);  /* malloc'ed */
char *test_run_names(Item *const *l, size_t n); /* "test/part", or "test, N parts" for several of one test; malloc'ed */

/* Runs the n parts of one test that were due when they were looked at: side by side, or all by one command, as the test says.
 * The worst exit code. */
int test_run_parts(Run *r, Item **l, size_t n);

#endif
