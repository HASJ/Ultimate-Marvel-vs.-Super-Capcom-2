/* src_pin: a line of the game's source, found by function and statement instead of by number. A test that checks where
 * the engine says a thing is (a countdown's set line, a rearm's line) names the function of src/<file> and a fragment of
 * the statement, so an edit above the function moves nothing the test says. */
#ifndef MVC2TOOLS_SRC_PIN_H
#define MVC2TOOLS_SRC_PIN_H

#include <stdint.h>

/* The file line of the first line of function func, in root/src/<file>, that contains fragment. The lines are read as
 * csrc_parse_functions gives them (comments stripped, so a fragment is code, never a comment). Stops the run with a
 * message that names file, function and fragment when the file, the function or a line with the fragment is missing. */
int64_t src_pin_line(const char *root, const char *file, const char *func, const char *fragment);

#endif
