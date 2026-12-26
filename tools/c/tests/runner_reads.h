/* The list of what one suite read (runner.c --reads). Linked into tools_c_tests and move_editor_tests.
 *
 * It is a text file. Its first line is
 *   reads            the lines after it are all that the suite read
 *   declared         nobody can tell: the suite's inputs are declared in the registry
 *   no list: WHY     something happened that such a list cannot say, so the suite's result is good for this run only
 * and then, sorted, "read:PATH<TAB>HASH" for a file ("absent" when it is not there, "folder" for a folder that was asked for)
 * and "list:FOLDER/PATTERN<TAB>HASH" for the names in a folder. Paths are those below the repository, in UTF-8 with '/'.
 *
 * The list comes from the readers of the library (lib/input_log.h). A file that is opened another way is not in it, nor is one
 * that another thread opens without handing its log on. A process that the suite starts gives "no list". */
#ifndef MVC2TOOLS_RUNNER_READS_H
#define MVC2TOOLS_RUNNER_READS_H

#include <stdbool.h>

/* From here on this thread's reads are noted. Call it before the suite, in a process that ran no other one: what a cache of an
 * earlier suite answers would be missing. */
void runner_reads_begin(void);
/* Writes the list to file and stops noting. drop: a folder more whose files are no inputs (the scratch folder of the run); the
 * build folders of the compiler are left out, too. A file that is not as it was when the suite first read it gives "no list". */
bool runner_reads_end(const char *file, const char *drop);
bool runner_reads_declared(const char *file);

#endif
