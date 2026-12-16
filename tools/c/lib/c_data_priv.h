/* c_data_priv.h: helpers shared by c_data.c, c_data_load.c and c_data_save.c. Not part of the public API.
 *
 * A pool holds the temporary strings of a function. cd_mark() before the work, cd_tmp() on every
 * malloc'ed temporary, cd_release(mark) before every return: the temporaries are freed there. */
#ifndef MVC2TOOLS_C_DATA_PRIV_H
#define MVC2TOOLS_C_DATA_PRIV_H

#include "c_data.h"
#include "pyre.h"

size_t cd_mark(void);
void cd_release(size_t mark);
char *cd_tmp(char *s); /* register s (or NULL) in the pool and return it */

/* The text of group g of m, in the pool; NULL when the group did not take part. */
char *cd_grp(const PyReMatch *m, int g);
/* The text of the named group, in the pool; NULL when it did not take part. */
char *cd_named(const PyReMatch *m, const char *name);
/* util_py_strip, util_py_split_ws results and the like registered in the pool */
char *cd_strip(const char *s);
/* snprintf into a pool string */
char *cd_fmt(const char *fmt, ...) UTIL_PRINTF(1, 2);

/* Path.read_text(encoding="utf-8", errors="replace") of an ASCII source file: NULL with a malloc'ed message in *err when it
 * cannot be read; a byte above 0x7f stops the program (the repo's sources are ASCII). */
char *cd_read_source(const char *path, char **err);
/* The same, and a missing file stops the program (the Python raises FileNotFoundError, which nobody catches here). */
char *cd_read_source_or_die(const char *path);
/* root / rel, malloc'ed */
char *cd_join(const char *root, const char *rel);
/* Writes text with the line ends the file has now (CRLF when it holds a CR, else LF as it is: a new file gets LF), so a
 * rewrite of one region leaves every other byte as it was. Stops the program when the file cannot be written. */
void cd_write_text(const char *path, const char *text);
/* Dies naming table and the character (pl_type below 0: none) when comment holds what c_data_comment_problem refuses. */
void cd_comment_check(const char *table, int64_t pl_type, const char *comment);

/* f"{v:0{width}x}" for the Python formatting: a negative v prints "-" and its digits, zero padded to width in all. */
void cd_sb_hex(StrBuf *sb, int64_t v, int width);
/* f"{v:d}" */
void cd_sb_int(StrBuf *sb, int64_t v);
/* the text padded with spaces to width on the left (right-justified, like {s:>Ns}) or on the right (like {s:<Ns}) */
void cd_sb_rjust(StrBuf *sb, const char *s, size_t width);
void cd_sb_ljust(StrBuf *sb, const char *s, size_t width);
/* f"{v:Nd}" */
void cd_sb_int_w(StrBuf *sb, int64_t v, int width);

/* [int(v.strip(), 0) for v in s.split(",") if v.strip()] appended to out; dies on a ValueError. */
void cd_parse_int_list(const char *s, IntVec *out);
/* [eval_c_int(v) for v in s.split(",") if v.strip()] appended to out */
void cd_eval_int_list(const char *s, IntVec *out);
/* [t.strip() for t in s.split(",") if t.strip()] appended to out */
void cd_split_commas_nonempty(const char *s, StrList *out);

/* Python's float(s): false where it raises ValueError. */
bool cd_py_float(const char *s, double *out);

#endif
