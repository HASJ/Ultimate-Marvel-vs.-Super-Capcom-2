/* line_pins: the line numbers an expected answer holds, and how a test keeps them true.
 *
 * Some answers say where in a source a thing is: `line=N` and `name:N` (a routine name, or a file name such as
 * s_pl27.c:2918, before the colon). Those numbers move with the source, so two answers are the same but for the lines
 * when everything else is byte-equal. CT_REPIN=1 uses that to rewrite the numbers in the case file of a test (ct_cases.inc,
 * fc_cases.inc). Every byte of the file outside the changed rows is kept. */
#ifndef MVC2TOOLS_LINE_PINS_H
#define MVC2TOOLS_LINE_PINS_H

#include <stdbool.h>
#include <stddef.h>

#include "util.h"

typedef struct {
    size_t start, len; /* the digits: s[start .. start + len) */
} LinePinsNum;

/* The line numbers of s[0 .. len), in order: the digits after `line=` and the digits after a `:` that follows an
 * identifier character. Returns how many there are and stores the first cap of them in out (NULL when cap is 0).
 * escaped: s is the text of a C string literal, where a backslash and the character after it are one non-identifier
 * character (the files only have \" and \n there). */
size_t line_pins_numbers(const char *s, size_t len, bool escaped, LinePinsNum *out, size_t cap);

/* a and b are equal once their line numbers are ignored: the same count of numbers in the same places, everything else
 * byte-equal */
bool line_pins_same_but_lines(const char *a, const char *b);

/* One row of an answer array as written in a case file (without its line end), whose want is old_ans, with the line
 * numbers of new_ans in place of those of old_ans. A malloc'ed row, or NULL when old_ans and new_ans differ in more than
 * their line numbers, or when the numbers of old_ans are not found, in the same count and with the same digits, in the
 * row's want. The want is one string literal whose only escapes are \" and \n, which is all the files have. */
char *line_pins_repin_row(const char *row, const char *old_ans, const char *new_ans);

/* ---- the rewrite of a case file ---- */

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
