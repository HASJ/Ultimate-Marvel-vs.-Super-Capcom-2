/* test_inputs: what the result of one part of a test depends on, each input by its content.
 *
 * The rule is "unknown means rerun". An input that cannot be read is an error, never a hash; and where the installed
 * build is not known to be made from the tree as it is, `stale` says why, and nothing may be answered or run.
 *
 * An input's name is its kind, ':' and its path: game: and tool: (hashed as the build's list has them, comments left
 * out), file: and dist: (byte for byte; dist: is below ports/build-dist, and its hash is "absent" for a file that is not
 * there), read: and list: (what a runner's list says a suite read: a file, byte for byte, "absent" or "folder", and the
 * names in a folder that fit a pattern), registry: (what the test's own file says that decides the result). Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_TEST_INPUTS_H
#define MVC2TOOLS_TEST_INPUTS_H

#include <stdbool.h>
#include <stddef.h>

#include "proc.h"
#include "test_registry.h"

#define TEST_DIST "ports/build-dist"
#define TEST_TOOLS "tools/c/build"
#define TEST_ABSENT "absent"
/* the commands that a refusal names */
#define TEST_BUILD_GAME "cmake --build ports/build && cmake --install ports/build --prefix " TEST_DIST
#define TEST_BUILD_TOOLS "cmake --build " TEST_TOOLS

typedef struct {
    char *name;
    char hex[65];
} TestInput;

typedef struct {
    TestInput *v; /* sorted by name */
    size_t n;
    char key[65];      /* the SHA-256 of test_inputs_text */
    char programs[65]; /* the built programs the part runs; not in the key, as two builds of one source differ */
    char *stale;       /* why the build cannot be used: one reason a line, then the commands after a blank line; or NULL */
} TestInputs;

/* A checkout, and what has been read of it so far. The sources and the installed files are hashed once and hashed again
 * only when Windows says that they changed. */
typedef struct TestTree TestTree;
/* memory (may be NULL) is a file that keeps the hashes for the next program: a file is not read again while its identity,
 * size and times, that of the last change of any kind included, are what they were. */
TestTree *test_tree_open(const char *root, const char *memory);
void test_tree_close(TestTree *tree); /* writes memory */
const char *test_tree_root(const TestTree *tree);
/* Looks at every file again from here on. ran: a run has just ended, and only what it used counts: an edit of a source
 * that is not built yet did not reach it, so `stale` stays NULL. */
void test_tree_refresh(TestTree *tree, bool ran);
/* The hash of a file below the tree's folder, byte for byte. False with *err when it is not there or cannot be read. */
bool test_tree_hash(TestTree *tree, const char *path, char hex[65], char **err);

/* False with *err (malloc'ed) when an input cannot be known. Of a part that is known by its list (test_registry_traced) these are
 * the inputs that are known before a run: its runner, and what the registry says that decides the result. What it read comes
 * from its run (test_inputs_add_list) or from a result (test_inputs_again). */
bool test_inputs_of(TestTree *tree, const TestDef *t, const char *part, TestInputs *out, char **err);
void test_inputs_free(TestInputs *in);
/* Adds what the list that a runner wrote (tests/runner_reads.h) says to the inputs of a part. False with *err when there is none. */
bool test_inputs_add_list(TestInputs *in, const char *file, char **err);
/* The inputs of a part taken now, known (test_inputs_of), with the files and folders that the inputs of a result say it read, as those
 * are now. The key is the result's as long as it stands: a program that gets the same content reads the same files again. */
void test_inputs_again(TestTree *tree, const TestInputs *known, const TestInput *then, size_t n, TestInputs *out);
/* Can that key be the one of a result whose inputs are this text? False at the first input that is not as it was, so most results
 * of other states cost no more than a few looks. True settles nothing: only test_inputs_again tells. */
bool test_inputs_may_fit(TestTree *tree, const TestInputs *known, const char *text);
bool test_inputs_declared(const TestInput *v, size_t n); /* does one of them come from a reads line for files? */
/* "name<TAB>hash<LF>" for each input: what the key is the hash of. Malloc'ed. */
char *test_inputs_text(const TestInput *v, size_t n);
bool test_inputs_parse(const char *text, TestInput **v, size_t *n);
/* Why b is not a, in a few words: "src/shl2d_00.c changed", "... and 3 more changed". Malloc'ed; NULL when they are equal. */
char *test_inputs_diff(const TestInput *a, size_t na, const TestInput *b, size_t nb);

/* Is the first word of a run line a program of tools/c, by its source, its build or its list? */
bool test_inputs_is_tool(const char *root, const char *word);
/* git -C root ARGS, without the variables that would lead it to another repository. False with *err when it fails. */
bool test_inputs_git(const char *root, const char *const *args, size_t n, ProcResult *res, char **err);
/* The folder that the main checkout lies in, the one whose .git all worktrees share. Malloc'ed; NULL with *err. */
char *test_inputs_beside_main(const char *root, char **err);

#endif
