/* test_store: the recorded results, in one folder that every worktree of the repository shares.
 *
 *   <store>/<test>/<part>/<key>/   one record: report.md, inputs.txt, output.txt and files/ (what the run left in {out}),
 *                                 and run/ (what the game left in {dist})
 *   <store>/<test>/<part>/flaky.txt   the mark of a part whose results do not stand: it gave two answers on the same inputs
 *   <store>/<test>/<part>/stopped.txt what the last run of the part printed that was stopped
 *   <store>/settings.txt          "name = value" lines ('#' starts a comment line): queue, the command of the PC's queue
 *   <store>/overrides.txt         every override and every stopped run, a line each
 *   <store>/.overrides/            the overrides of runs under way
 *   <store>/.locks/                a file for each part and key that is or was running
 *   <store>/.tmp/                  the folders of runs under way
 *   <store>/.hashes/               the hashes of each checkout's files; only a help, it can be deleted
 *
 * A record appears whole or not at all: it is made in .tmp and renamed into place. One that is damaged, or whose inputs
 * do not have the hash that its folder is named after, is no record. Windows only; paths are UTF-8.
 *
 * test_store.c has the records and the locks, test_store_notes.c the log, the marks and the room that traces take. */
#ifndef MVC2TOOLS_TEST_STORE_H
#define MVC2TOOLS_TEST_STORE_H

#include <stdbool.h>
#include <stddef.h>

#include "test_inputs.h"

/* TEST_ROWS: a measurement's; whether it passes is worked out at each look (test_rows.h) */
typedef enum { TEST_PASS, TEST_FAIL, TEST_ROWS } TestVerdict;

/* What one run took. cpu: its processor time; below 0 when the record does not say. */
typedef struct {
    char ended[32];
    double seconds, cpu;
} TestTime;

#define TEST_STORE_RUNS 3 /* the usual time is the middle of this many runs; as many records of a part keep their traces */

typedef struct {
    char *test, *part, *asks;
    char key[65], programs[65];
    TestVerdict verdict;
    int code;                /* what the command exited with */
    char started[32], ended[32]; /* UTC, "2026-12-24 14:20:05.123" */
    double seconds, cpu;     /* as in TestTime */
    TestTime earlier[TEST_STORE_RUNS - 1]; /* the runs on the same inputs that this one took the place of, newest first */
    size_t nearlier;
    int flakes;              /* how many of the runs on these inputs were repeats for a suspected flake */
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
/* The newest record of the part that fits says yes to. may_fit (may be NULL) is asked first, with the text of the record's
 * inputs, which is neither checked nor taken apart yet: one that it says no to is not looked at any further. */
bool test_store_match(TestStore *s, const char *test, const char *part, bool (*may_fit)(void *ctx, const char *inputs),
                      bool (*fits)(void *ctx, const TestRecord *r), void *ctx, TestRecord *out);
/* The newest record of the part with that version, or whose key begins with it (8 digits at least). */
bool test_store_named(TestStore *s, const char *test, const char *part, const char *version_or_key, TestRecord *out);
/* The usual time of a part in seconds: the middle of its last three runs, of each number by itself. */
typedef struct {
    double clock;
    double cpu;  /* processor time; below 0 when no record says it */
    double need; /* what a limit is compared with: the processor time, but not more than the clock (a run of several processes)
                  * and not less than a third of it (a run that waits); the clock when the processor time is not known */
} TestUsual;
bool test_store_usual(TestStore *s, const char *test, const char *part, TestUsual *out); /* false: never timed */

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
 * lock of the part and key. A record of the same inputs goes when the new one is ready to take its place. */
bool test_store_put(TestStore *s, const TestRecord *r, TestWork *w, char **err);
/* rec, which has the time of its run, takes over what the record there of the same inputs has counted. */
void test_record_follow(TestRecord *rec, const TestRecord *there);

/* ---- the override log ---- */

/* An override whose run begins now. Its line goes into the log at the end, with what it cost; when the process is killed
 * before that, the next override, or the next look at the log, writes it. what: the test and its parts; kind: "again" or "long".
 * NULL with *err when it cannot be noted: then nothing may run on it. */
typedef struct TestOverride TestOverride;
TestOverride *test_store_override(TestStore *s, const char *worktree, const char *what, const char *kind, const char *reason, char **err);
void test_store_override_end(TestStore *s, TestOverride *o, double seconds);
/* One line now: UTC time, worktree, what, kind, reason, seconds, with tabs between. Blanks stand for tabs and line ends in them.
 * The line is written by one call at the end of the file, so the lines of several processes stay whole. */
bool test_store_log(TestStore *s, const char *worktree, const char *what, const char *kind, const char *reason, double seconds);
/* The log as text, the lines of killed runs included; NULL when there is none. Malloc'ed. */
char *test_store_log_text(TestStore *s);

/* ---- the marks ---- */

typedef struct {
    char since[32]; /* UTC */
    char *what;     /* the two answers, in a few words */
    char key[65];   /* of the passes: the inputs they ran on */
    int passes;     /* in a row, since the repair */
} TestMark;
/* Is the part marked flaky? A mark that cannot be read is one too. */
bool test_store_mark(TestStore *s, const char *test, const char *part, TestMark *out);
bool test_store_mark_set(TestStore *s, const char *test, const char *part, const TestMark *m, char **err); /* m NULL: takes it away */
void test_mark_free(TestMark *m);

/* ---- room ---- */

/* Traces are the files of a record's files/ and run/ with "trace" in their name. They stay for the newest three records of a
 * part and up to 5 GB in all, the oldest going first; the records stay. every: the part's records are questions of their own
 * (probes), so only the 5 GB count. Links are not followed, and a record that somebody is running or replacing is left alone. */
void test_store_tidy(TestStore *s, const char *test, const char *part, bool every);
bool test_store_has_trace(const char *folder);  /* a record's, or that of a run */
bool test_store_trace_gone(const char *folder); /* had this record traces that went for room? */

#endif
