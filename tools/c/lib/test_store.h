/* test_store: the recorded results, in one folder that every worktree of the repository shares.
 *
 *   <store>/<test>/<part>/<key>/   one record: report.md, inputs.txt, output.txt and files/ (what the run left in {out}),
 *                                 and run/ (what the game left in {dist})
 *   <store>/settings.txt          "name = value" lines ('#' starts a comment line): queue, the command of the PC's queue
 *   <store>/.locks/                a file for each part and key that is or was running
 *   <store>/.tmp/                  the folders of runs under way
 *   <store>/.hashes/               the hashes of each checkout's files; only a help, it can be deleted
 *
 * A record appears whole or not at all: it is made in .tmp and renamed into place. One that is damaged, or whose inputs
 * do not have the hash that its folder is named after, is no record. Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_TEST_STORE_H
#define MVC2TOOLS_TEST_STORE_H

#include <stdbool.h>
#include <stddef.h>

#include "test_inputs.h"

/* TEST_ROWS: a measurement's; whether it passes is worked out at each look (test_rows.h) */
typedef enum { TEST_PASS, TEST_FAIL, TEST_ROWS } TestVerdict;

typedef struct {
    char *test, *part, *asks;
    char key[65], programs[65];
    TestVerdict verdict;
    int code;                /* what the command exited with */
    char started[32], ended[32]; /* UTC, "2026-12-24 14:20:05.123" */
    double seconds;
    char *version, *worktree, *command;
    TestInput *inputs;
    size_t ninputs;
    char *folder; /* where it is; set by the calls that read one */
} TestRecord;
void test_record_free(TestRecord *r);

typedef struct TestStore TestStore;
/* The folder is MVC2_TEST_STORE, else test-store beside the main checkout. It is made when something is written. */
bool test_store_open(const char *root, TestStore **out, char **err);
void test_store_close(TestStore *s);
const char *test_store_folder(const TestStore *s);
/* The value of a line of settings.txt; NULL when there is none. Malloc'ed. */
char *test_store_setting(const TestStore *s, const char *name);
/* The file in the store that remembers the hashes of a checkout's files (test_tree_open). Malloc'ed. */
char *test_store_memory(const TestStore *s, const char *root);

/* The record of exactly these inputs; false when there is none. */
bool test_store_find(TestStore *s, const char *test, const char *part, const char *key, TestRecord *out);
/* The newest record of the part, whatever its inputs. */
bool test_store_last(TestStore *s, const char *test, const char *part, TestRecord *out);
/* The newest record of the part with that version, or whose key begins with it (8 digits at least). */
bool test_store_named(TestStore *s, const char *test, const char *part, const char *version_or_key, TestRecord *out);
/* The usual time of the part in seconds: the middle of its newest three records; below 0 when it has none. */
double test_store_seconds(TestStore *s, const char *test, const char *part);

/* One process at a time runs a part on the same inputs. Windows releases the lock when its process ends, however it
 * ends. waiting (may be NULL) is called once when another holds it. NULL with *err when there can be no lock. */
typedef struct TestLock TestLock;
TestLock *test_store_lock(TestStore *s, const char *test, const char *part, const char *key, void (*waiting)(void *ctx),
                          void *ctx, char **err);
/* The same without waiting: NULL without *err when another process holds it. */
TestLock *test_store_try_lock(TestStore *s, const char *test, const char *part, const char *key, char **err);
void test_store_unlock(TestLock *l);

/* A folder for one run: files is the run's {out}. What a killed run left behind is removed by the next one. */
typedef struct {
    char *folder, *files;
    void *held;
} TestWork;
bool test_store_work(TestStore *s, TestWork *out, char **err);
void test_store_work_end(TestWork *w); /* removes the folder, unless test_store_put took it */
/* Makes the work folder the record of r: writes report.md and inputs.txt into it and renames it. The caller holds the
 * lock of the part and key. When there is such a record already, that one stays. */
bool test_store_put(TestStore *s, const TestRecord *r, TestWork *w, char **err);

#endif
