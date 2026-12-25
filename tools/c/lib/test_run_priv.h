/* What test_run.c (what is due, the answers), test_run_parts.c (the runs), test_run_time.c (what they may take, and what the log
 * and the usual times say) and test_run_new.c (a new test) share. */
#ifndef MVC2TOOLS_TEST_RUN_PRIV_H
#define MVC2TOOLS_TEST_RUN_PRIV_H

#include "measure.h"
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
    bool repeat;    /* ITEM_DUE only because of --again: a result stands */
    int flakes;     /* repeat: how often a suspected flake was repeated on these inputs */
    bool flaky;     /* marked: no result of it stands */
} Item;
typedef VEC(Item) Items;

typedef struct {
    TestTree *tree;
    TestStore *store;
    TestDef *defs;
    size_t ndefs;
    char *version;
    StrList commands; /* what the refusals said would help */
    struct {             /* inputs that several parts of a test share */
        const TestDef *t;    /* NULL: not taken yet */
        const char *runner;  /* those that this runner lists the reads of; "": all others */
        TestInputs in;
    } same[4];
    size_t nsame;            /* the next one to be used */
    const char *again, *longer; /* the reasons of --again and --long, or NULL */
    bool flake, fixed;          /* the reason of --again begins with "flake:", with "fixed:" */
    char asked[32];             /* when it was asked (UTC): a result from after that is the answer to --again too */
} Run;

/* Works out the item's state from the tree, the builds and the store as they are. */
void test_run_look(Run *r, Item *it);
void test_run_look_end(Item *it); /* frees what a look found */
/* Everything is looked at again from here on (test_tree_refresh). */
void test_run_refresh(Run *r, bool ran);
bool test_run_inputs(Run *r, const Item *it, TestInputs *out, char **err);
/* The result that stands for a part whose inputs are it->in; false: none. A part that is known by its list has as many records as
 * there were states of what it read, and any of them stands whose files and folders are as they were. */
bool test_run_stands(Run *r, const Item *it, TestRecord *out);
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

/* ---- test_run_time.c ---- */

/* The time of some parts of one test, run as they run: side by side, and none faster than its slowest part. */
typedef struct {
    double clock, need; /* seconds (TestUsual) */
    double cpu;         /* the processor time of all of them; below 0 when some have none on record */
    size_t untimed;     /* those that never ran; fill: they count as the middle of the test's others */
    bool known;         /* any time at all */
} Estimate;
Estimate test_run_estimate(Run *r, Item *const *l, size_t n, bool fill);
/* A normal run differs from the last by some of its time, so only what is a quarter over the limit is over it. */
bool test_run_too_long(const TestDef *t, const Estimate *e);
void test_run_refuse_time(Run *r, Item *const *l, size_t n, const Estimate *e); /* says why, where the time goes, and the ways on */
char *test_run_what(Item *const *l, size_t n); /* "test/x,y" or "test, 12 parts", for the log; malloc'ed */
char *test_run_target(Item *const *l, size_t n); /* the same as mvc2_test takes it: the test alone when the parts are many; malloc'ed */
int test_run_times(Run *r);
int test_run_log(Run *r);

/* ---- test_run_new.c ---- */

int test_run_new(Run *r, const TestRunOptions *o);

#endif
