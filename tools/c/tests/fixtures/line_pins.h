/* line_pins: the line numbers an expected answer holds, and how a test keeps them true.
 *
 * Some answers say where in a source a thing is: `line=N` and `name:N` (a routine name, or a file name such as
 * s_pl27.c:2918, before the colon). Two forms exist:
 *   - absolute, `line=2382`: the file line. It moves with every edit above it.
 *   - relative, `line=@7`, `name:@7`: the line's offset from the first line of function `name` (for `line=`, the
 *     function of the `func="name"` beside it, or of the `fn="name"` before it). It moves only when the function itself changes. A relative number is
 *     written only where the line lies inside its function; the rest stays absolute.
 * Two answers are "the same but for the lines" when they are byte-equal once each number (an optional `@` and its
 * digits) is ignored. CT_REPIN=1 uses that to rewrite the numbers in the case file of a test; CT_RELATIVIZE=1 rewrites
 * absolute numbers as relative ones. Every byte of the file outside the changed rows is kept. */
#ifndef MVC2TOOLS_LINE_PINS_H
#define MVC2TOOLS_LINE_PINS_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

typedef struct {
    size_t start, len; /* the number's token: s[start .. start + len), an optional `@` and the digits */
} LinePinsNum;

/* The line numbers of s[0 .. len), in order: the token after `line=` and the token after a `:` that follows an
 * identifier character. Returns how many there are and stores the first cap of them in out (NULL when cap is 0).
 * escaped: s is the text of a C string literal, where a backslash and the character after it are one non-identifier
 * character (the files only have \" and \n there). */
size_t line_pins_numbers(const char *s, size_t len, bool escaped, LinePinsNum *out, size_t cap);

/* a and b are equal once their line numbers are ignored: the same count of numbers in the same places, everything else
 * byte-equal */
bool line_pins_same_but_lines(const char *a, const char *b);

/* True when s holds a relative number: `line=@N` or `name:@N` */
bool line_pins_has_relative(const char *s);

/* One row of an answer array as written in a case file (without its line end), whose want is old_ans, with the line
 * numbers of new_ans in place of those of old_ans. A malloc'ed row, or NULL when old_ans and new_ans differ in more than
 * their line numbers, or when the numbers of old_ans are not found, in the same count and with the same text, in the
 * row's want. The want is one string literal whose only escapes are \" and \n, which is all the files have. */
char *line_pins_repin_row(const char *row, const char *old_ans, const char *new_ans);

/* What line_pins_relativize left as it was. */
typedef struct {
    size_t made;    /* numbers written as relative */
    size_t outside; /* numbers of a known function that lie outside it: left absolute */
    size_t other;   /* numbers with no function of the source before the colon or beside `line=`: left as they are */
} LinePinsStats;

/* The answer with each `line=N` beside `func="X"` and each `X:N`, where X is a function of funcs and N lies inside it,
 * written as the offset of N from the first line of X (`line=@7`, `X:@7`). A `X:N` whose X follows a `.` is a file name
 * and stays. Malloc'ed. stats may be NULL. */
char *line_pins_relativize(const char *answer, const StrMap *funcs, LinePinsStats *stats);

/* ---- the rewrite of a case file ---- */

/* True when the environment variable name (CT_REPIN, CT_RELATIVIZE) is set to something other than empty or 0 */
bool line_pins_env(const char *name);

typedef struct {
    char *tag;  /* the suite's name, for messages */
    char *path;
    unsigned char *data; /* the whole case file */
    size_t len;
    size_t *off;  /* where each row of the array starts */
    char **fresh; /* each row's replacement, or NULL */
    size_t n, changed;
} LinePinsRepin;

/* Reads the case file root/rel_path and finds its rows: one per line, from the line after the one that holds head
 * (`CT_ANSWER_CASES[] = {`) to the line that starts with `};`. False, with a message that starts with tag, when it
 * cannot, or when there are not exactly want_rows of them. */
bool line_pins_repin_open(LinePinsRepin *rp, const char *tag, const char *root, const char *rel_path, const char *head,
                          size_t want_rows);
/* Case i answered got where the file says want: when only line numbers differ, remember the row with the new ones */
void line_pins_repin_note(LinePinsRepin *rp, size_t i, const char *got, const char *want);
/* Writes the case file once when a row changed, then frees rp. Every byte outside the changed rows is kept. */
void line_pins_repin_finish(LinePinsRepin *rp);

#endif
