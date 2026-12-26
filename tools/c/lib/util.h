/* util: the helpers that copy Python's behaviour for the C port of the tools.
 *
 * Integers are int64_t. Where Python would grow past 64 bits the helpers stop the program with
 * util_die, so a difference from the Python is never silent. Strings are ASCII; bytes above 0x7f
 * pass through untouched and are never treated as whitespace or line breaks. The file helpers
 * support Windows and POSIX hosts; the other C tools are Windows-only. */
#ifndef MVC2TOOLS_UTIL_H
#define MVC2TOOLS_UTIL_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#if defined(__GNUC__)
#define UTIL_PRINTF(fmt, first) __attribute__((format(gnu_printf, fmt, first)))
#else
#define UTIL_PRINTF(fmt, first)
#endif

/* ---- errors and memory ---- */

/* Called on the thread that set it before util_die prints, when set. It must not return (the tests
 * longjmp out of it to check that a helper dies). Each thread starts with its own NULL hook. */
extern _Thread_local void (*util_die_hook)(const char *msg);
/* Print "error: <message>" to stderr and exit with status 2. */
_Noreturn void util_die(const char *fmt, ...) UTIL_PRINTF(1, 2);
/* malloc, calloc, realloc, strdup and strndup that die when memory runs out. */
void *util_xmalloc(size_t n);
void *util_xcalloc(size_t count, size_t size);
void *util_xrealloc(void *p, size_t n);
char *util_xstrdup(const char *s);
char *util_xstrndup(const char *s, size_t n);

/* ---- StrBuf: a growable string, always NUL-terminated ---- */

typedef struct {
    char *s;
    size_t len, cap;
} StrBuf;

void sb_init(StrBuf *sb);  /* an empty string; call before any other sb_ function */
void sb_free(StrBuf *sb);  /* release the buffer */
void sb_clear(StrBuf *sb); /* make the string empty, keep the buffer (if any) */
void sb_putc(StrBuf *sb, char c);
void sb_puts(StrBuf *sb, const char *s);
void sb_putn(StrBuf *sb, const char *s, size_t n);
void sb_vprintf(StrBuf *sb, const char *fmt, va_list ap);
void sb_printf(StrBuf *sb, const char *fmt, ...) UTIL_PRINTF(2, 3);
/* Hand over the malloc'ed string (a malloc'ed "" if sb holds no buffer) and leave sb as after StrBuf sb = {0}:
 * no buffer, sb.s is NULL. sb_put*, sb_printf, sb_clear and sb_free work on it; call sb_init before reading sb.s. */
char *sb_take(StrBuf *sb);

/* ---- VEC(T): a growable array; a zeroed struct is an empty vector ---- */

#define VEC(T)         \
    struct {           \
        T *v;          \
        size_t n, cap; \
    }
/* Append item, growing the array by doubling. */
#define VEC_PUSH(vec, item)                                                    \
    do {                                                                       \
        if ((vec)->n == (vec)->cap) {                                          \
            (vec)->cap = (vec)->cap ? (vec)->cap * 2 : 8;                      \
            (vec)->v = util_xrealloc((vec)->v, (vec)->cap * sizeof *(vec)->v); \
        }                                                                      \
        (vec)->v[(vec)->n++] = (item);                                         \
    } while (0)
/* Release the array and leave an empty vector. */
#define VEC_FREE(vec)              \
    do {                           \
        free((vec)->v);            \
        (vec)->v = NULL;           \
        (vec)->n = (vec)->cap = 0; \
    } while (0)

/* ---- StrList: a VEC of strings that owns them ---- */

typedef VEC(char *) StrList;

void strlist_push(StrList *l, const char *s);             /* append a copy of s */
void strlist_push_n(StrList *l, const char *s, size_t n); /* append a copy of the first n bytes */
void strlist_free(StrList *l);                            /* free the strings and the array */
char *strlist_join(const StrList *l, const char *sep);    /* sep.join(l), malloc'ed */

/* ---- StrMap: string keys in insertion order, like a Python dict ---- */

typedef union {
    int64_t i;
    void *p;
} SmapVal;

typedef struct {
    char *key; /* NULL for a deleted entry */
    SmapVal val;
    uint32_t hash;
} SmapEntry;

typedef struct {
    SmapEntry *ent; /* entries in insertion order, deleted ones included until compaction */
    size_t nent, capent;
    size_t live;
    uint32_t *slots; /* open-addressing table of entry index + 1, 0 for empty */
    size_t nslots;
} StrMap;

SmapVal smap_val_i(int64_t i);
SmapVal smap_val_p(void *p);
void smap_init(StrMap *m);
void smap_free(StrMap *m);                                     /* frees the keys, never the pointer values */
bool smap_get(const StrMap *m, const char *key, SmapVal *out); /* false when absent; out may be NULL */
void smap_set(StrMap *m, const char *key, SmapVal val);        /* an existing key keeps its place */
bool smap_del(StrMap *m, const char *key);                     /* false when absent; a later set goes to the end */
size_t smap_len(const StrMap *m);
/* Iterate in insertion order: size_t it = 0; while (smap_next(m, &it, &key, &val)) ... */
bool smap_next(const StrMap *m, size_t *it, const char **key, SmapVal *val);
void smap_copy(StrMap *dst, const StrMap *src); /* dst must be uninitialised; keeps the order */

/* ---- files ---- */

/* Read a whole file untranslated, NUL-terminated after len bytes. NULL when it cannot be read. */
unsigned char *util_read_bytes(const char *path, size_t *len);
/* The same for a path in UTF-8, which the other helpers here take for the ANSI code page on Windows: a folder with an
 * accented letter opens. Others may write, rename or delete the file meanwhile. Not noted in the input log. */
unsigned char *util_read_bytes_utf8(const char *path, size_t *len);
/* Path.read_text(): \r\n and a lone \r become \n. NULL when the file cannot be read. */
char *util_read_text(const char *path);
bool util_write_bytes(const char *path, const void *data, size_t len);
/* Path.write_text() on Windows: every \n is written as \r\n. */
bool util_write_text(const char *path, const char *text);
/* Writes text to path with the line ends the file at like_path has now: \r\n when it exists and holds a CR, else \n as
 * it is (a new file gets LF). like_path is read before path is written, so it may be path itself. */
bool util_write_text_like(const char *like_path, const char *path, const char *text);
bool util_file_exists(const char *path); /* a file or a directory */
/* Sorted names (no directory part) in dir that match pattern, where * and ? are wildcards and case
 * is ignored as the Windows glob does it. An unreadable dir gives an empty list. */
StrList util_list_dir(const char *dir, const char *pattern);
/* a/b with one separator; an absolute b replaces a, as Path does. Malloc'ed. */
char *util_path_join(const char *a, const char *b);
/* Create dir and its missing parents. True when it exists afterwards. (Added beyond the brief:
 * reader_dump and the tests need it.) */
bool util_mkdirs(const char *dir);

/* ---- Python integers ---- */

/* int(s, base) for base 0 or 2 to 36. False where Python raises ValueError; dies on a value that
 * does not fit in int64_t. */
bool util_py_int(const char *s, int base, int64_t *out);
int64_t util_py_floordiv(int64_t a, int64_t b); /* a // b; dies on b == 0 */
int64_t util_py_mod(int64_t a, int64_t b);      /* a % b, with the sign of b; dies on b == 0 */
int64_t util_add(int64_t a, int64_t b);         /* the checked operators die on overflow */
int64_t util_sub(int64_t a, int64_t b);
int64_t util_mul(int64_t a, int64_t b);
int64_t util_shl(int64_t a, int64_t count); /* also dies on a negative count */
int64_t util_shr(int64_t a, int64_t count); /* arithmetic; dies on a negative count */

/* ---- Python strings ---- */

bool util_py_isspace(int c);        /* space, \t \n \r \v \f and \x1c to \x1f */
char *util_py_strip(const char *s); /* s.strip(), malloc'ed */
char *util_py_lstrip(const char *s);
char *util_py_rstrip(const char *s);
char *util_py_strip_chars(const char *s, const char *chars); /* s.strip(chars) */
char *util_py_lstrip_chars(const char *s, const char *chars);
char *util_py_rstrip_chars(const char *s, const char *chars);
StrList util_py_split(const char *s, const char *sep); /* s.split(sep): empty fields kept; dies on an empty sep */
StrList util_py_split_ws(const char *s);               /* s.split(): empty fields dropped */
StrList util_py_splitlines(const char *s, bool keepends);
bool util_startswith(const char *s, const char *prefix);
bool util_endswith(const char *s, const char *suffix);
size_t util_count(const char *s, const char *sub);                     /* s.count(sub), non-overlapping */
char *util_replace(const char *s, const char *old_s, const char *new_s); /* s.replace(old, new), malloc'ed */

/* ---- hashing ---- */

uint64_t util_fnv1a64(const void *data, size_t len);

#endif
