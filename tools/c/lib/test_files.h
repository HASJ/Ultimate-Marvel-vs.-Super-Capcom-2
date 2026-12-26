/* test_files: the file work that the modules of mvc2_test share (test_registry, test_inputs, test_store, test_run).
 *
 * Every path is UTF-8, so a checkout or a store in a folder with a blank or an accented letter works like any other. A
 * folder that cannot be listed is an error, never an empty one: what is not known must not look like nothing. Windows
 * only. */
#ifndef MVC2TOOLS_TEST_FILES_H
#define MVC2TOOLS_TEST_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#include "util.h"

wchar_t *test_files_wide(const char *utf8);              /* malloc'ed */
char *test_files_utf8(const wchar_t *w);                 /* malloc'ed */
char *test_files_format(const char *fmt, ...) UTIL_PRINTF(1, 2); /* malloc'ed */
/* dir and name with one '/' between them; '/' for '\' in both. Malloc'ed. */
char *test_files_join(const char *dir, const char *name);
char *test_files_native(const char *path); /* '\' for '/', for a program that takes '/' for an option; malloc'ed */
/* The path in the ANSI code page, for the library's older readers; NULL when it has no such form. Malloc'ed. */
char *test_files_ansi(const char *path);
/* An environment variable as UTF-8, or NULL when it is not set or empty. Malloc'ed. */
char *test_files_env(const char *name);

typedef enum { TEST_FILES_NONE, TEST_FILES_FILE, TEST_FILES_FOLDER, TEST_FILES_UNKNOWN } TestFilesState;
TestFilesState test_files_state(const char *path); /* UNKNOWN: Windows would not say */

/* What tells one state of a file from another without reading it. */
typedef struct {
    uint64_t volume, index, size;
    int64_t written, changed; /* the last write, and the last change of any kind, which no program sets back */
} TestFileStamp;
bool test_files_stamp(const char *path, TestFileStamp *out);
/* Both at once: the stamp is set when the answer is FILE. UNKNOWN also when Windows would not say the stamp. */
TestFilesState test_files_look(const char *path, TestFileStamp *out);
bool test_files_same(const TestFileStamp *a, const TestFileStamp *b);
int64_t test_files_now(void); /* the clock of the stamps: 100 ns units */

/* The names in a folder, sorted; folders (true) or files (false). False when it cannot be listed whole. */
bool test_files_list(const char *dir, bool folders, StrList *out);
/* Every file under dir, as paths below it with '/', sorted folder by folder. False when a part cannot be listed. */
bool test_files_walk(const char *dir, StrList *out);
/* Does the path (with '/') fit the pattern? '*' and '?' stay inside one folder, "**" crosses folders and "**" with a '/'
 * after it may also stand for no folder at all. */
bool test_files_match(const char *pattern, const char *path, bool ignore_case);
bool test_files_is_pattern(const char *s);

bool test_files_mkdirs(const char *dir);
bool test_files_write(const char *path, const void *data, size_t len); /* on the disc when it returns */
/* A file as text with LF line ends; NULL when it cannot be read or holds a NUL. */
char *test_files_read_text(const char *path);

#endif
