/* test_rows: the rows of a measurement of the cast (measure_movelists), whether they are whole, and how they differ from
 * others.
 *
 * Rows are compared by character and move, over their 13 fields. Their order and the STAMP lines beside them do not count.
 * Windows only; paths are UTF-8. */
#ifndef MVC2TOOLS_TEST_ROWS_H
#define MVC2TOOLS_TEST_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "measure.h"
#include "util.h"

/* A file of rows. False with *err (malloc'ed) when it cannot be read or is no such file. none (may be NULL): set, with no
 * rows and true, when there is no file. */
bool test_rows_read(const char *path, bool *none, MeasureResults *out, char **err);
/* Why the rows are not the whole answer of character id, or NULL (malloc'ed). The game writes one row for each JOB line of the
 * character's job file (tools/movelist_measure_jobs), under the same move id: also for a job whose move is a wildcard
 * ("sp_x:*"), a sweep, one that is skipped and one whose line is wrong. So the rows must be those of the jobs, one each, and
 * no others. A row UNSELECTABLE says that a fighter could not be brought into the match: then nothing was measured. */
char *test_rows_problem(const MeasureResults *rows, int id, const char *root);
size_t test_rows_jobs(int id, const char *root); /* how many jobs the character has, 0 when it cannot be told */
/* What differs, one text a move: "sp_x:LP: startup 5, OLD 6", with the word old for the older rows. */
StrList test_rows_diff(const MeasureResults *before, const MeasureResults *now, const char *old);
/* The file of accepted rows that now makes of before: a row that is the same stays as it is, its place and stamp too; new
 * ones come last. Malloc'ed. */
char *test_rows_accept(const MeasureResults *before, const MeasureResults *now);

#endif
