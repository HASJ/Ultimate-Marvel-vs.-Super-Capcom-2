#ifndef MVC2_APP_TEST_JOURNAL_H
#define MVC2_APP_TEST_JOURNAL_H

#include "app.h"

/* An immutable original for every temporary write, with an atomically published manifest.
 * All paths recorded by the manifest are relative to the repository. A missing original
 * is recorded explicitly; a missing payload for an existing original is a recovery error. */
typedef struct AppTestBackup TestJournal;
char *test_journal_path(const App *app);
bool test_journal_pending(const App *app);
TestJournal *test_journal_open(const App *app, bool create);
const char *test_journal_dir(const TestJournal *j);
void test_journal_record(TestJournal *j, const char *path);
void test_journal_replace(TestJournal *j, const char *from, const char *to);
/* A later replacement of a recorded file (Push Edits to Game): the original goes back over it, then a copy of from, so
 * the manifest always permits what the file holds and the first original stays the one a restore gives back. Tried
 * again for up to retry_ms while Windows refuses (another program holds the file open). False with *error (malloc'ed)
 * when it was not replaced; a file changed outside the editor is left as it is. Never dies on a file it cannot
 * write. */
bool test_journal_republish(TestJournal *j, const char *from, const char *to, unsigned retry_ms, char **error);
/* The journal's copy of path as it was before the test (malloc'ed); NULL when path is not recorded or did not exist. */
char *test_journal_original(const TestJournal *j, const char *path);
bool test_journal_restore(TestJournal *j, bool sources_only, char **error);
void test_journal_free(TestJournal *j);

#endif
