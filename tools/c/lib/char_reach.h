/* char_reach: which source files are one character's own, and which can run in anybody's match.
 *
 * A file is a character's by its name (char_reach_family). It is shared all the same when shared code can run it: a shared
 * file includes it, or names one of its functions or variables in a place that tests/character_calls.txt does not list.
 * What a shared character file names is shared in turn. The rule is "unknown means rerun": where the reader cannot tell,
 * the file is shared (docs/lib/char_reach.md lists the cases).
 *
 * Windows only. The paths are UTF-8, relative to the repository, with '/'. */
#ifndef MVC2TOOLS_CHAR_REACH_H
#define MVC2TOOLS_CHAR_REACH_H

#include <stdbool.h>
#include <stddef.h>

#include "build_inputs.h"

#define CHAR_REACH_CHARS 59 /* ids 00 to 3a */
#define CHAR_REACH_CALLS "tests/character_calls.txt"

/* The character of a file by its name, or -1: src/s_plXX.c, src/plsXX_*, src/shlXX_*, include/plXX_*, include/shlXX_* and
 * ports/port/game/shlXX_*, with XX from 00 to 3a in lowercase. */
int char_reach_family(const char *repo_path);

typedef struct CharReach CharReach;
/* Reads the sources that built lists, as they are now under root. NULL with *err (malloc'ed) when one cannot be read, or
 * when a line of tests/character_calls.txt is wrong or no longer matches the source. Without that file no call is listed. */
CharReach *char_reach_new(const char *root, const BuildInputs *built, char **err);
/* False only for a character's file that no other character's match can run. A file that built does not list is shared. */
bool char_reach_shared(const CharReach *r, const char *repo_path);
/* The character and those whose own files its files use, directly or through one another. */
void char_reach_chars(const CharReach *r, int char_id, bool out[CHAR_REACH_CHARS]);
/* The i-th character file that is shared, in the order of built, and why; NULL past the last. */
const char *char_reach_shared_file(const CharReach *r, size_t i, const char **why);
/* All that it says as lines of text, for a file that keeps it, and back. NULL when a name in it does not fit into a line, or when
 * the text is not whole. Malloc'ed. */
char *char_reach_text(const CharReach *r);
CharReach *char_reach_parse(const char *text);
void char_reach_free(CharReach *r);

#endif
