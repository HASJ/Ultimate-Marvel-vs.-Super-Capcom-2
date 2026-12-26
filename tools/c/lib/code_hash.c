/* code_hash: see code_hash.h.
 *
 * join_lines makes the line ends LF and joins the lines that end in a backslash, as the compiler does before it looks for
 * comments and strings. reduce_code then reads the result once, token by token:
 *   - a comment, and a run of blanks and line ends, becomes one blank; none is kept at the start or the end of the text;
 *   - the line ends before and after a preprocessor line stay, as one line end;
 *   - strings, characters and the <name> of an #include are kept as they are.
 * Either one gives up, and the bytes are hashed as they are, on
 *   - a string, character, <name> or block comment that its line or the file does not close (also the apostrophe in the
 *     text of an #error), and a <name> that holds a comment mark or a quoted name that holds a backslash;
 *   - a raw string, and an apostrophe after a number (a digit separator in C++, the start of a character in C);
 *   - what compilers read in different ways: a CR without LF, a NUL, a trigraph, blanks between a backslash and the line
 *     end, a backslash that joining leaves at the end of a line;
 *   - a name whose value is the line number (LINE_NAMES), because the reduced text has lost the line numbers. */
#include "code_hash.h"

#include <stdio.h>
#include <string.h>

#include "sha256.h"
#include "util.h"
#ifdef _WIN32
#include <windows.h>
#endif

#define N(a) (sizeof(a) / sizeof((a)[0]))

static const char *const RAW_PREFIXES[] = {"R", "LR", "uR", "UR", "u8R"};
static const char *const HEADER_NAMES[] = {"include",       "include_next",       "import",     "embed",
                                           "__has_include", "__has_include_next", "__has_embed"};
static const char *const LINE_NAMES[] = {"__LINE__", "__builtin_LINE", "source_location", "assert"};

static bool is_blank(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\f' || c == '\v';
}

static bool is_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

static bool is_ident(unsigned char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || is_digit(c) || c == '_' || c == '$' || c >= 0x80;
}

static bool is_one_of(const char *s, size_t n, const char *const *names, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (strlen(names[i]) == n && memcmp(names[i], s, n) == 0) return true;
    return false;
}

/* The length of the line end at s[i]: 1 for LF, 2 for CR LF, 0 for anything else. */
static size_t line_end(const char *s, size_t n, size_t i)
{
    if (i < n && s[i] == '\n') return 1;
    return i + 1 < n && s[i] == '\r' && s[i + 1] == '\n' ? 2 : 0;
}

/* Writes the joined text to out (room for n bytes) and its length to *out_n. False when it gives up. */
static bool join_lines(const char *s, size_t n, char *out, size_t *out_n)
{
    size_t k = 0, i = 0;
    if (n >= 3 && memcmp(s, "\xEF\xBB\xBF", 3) == 0) i = 3; /* a UTF-8 byte order mark, which the compiler skips */
    while (i < n) {
        size_t eol = line_end(s, n, i);
        if (eol) {
            if (k && out[k - 1] == '\\') return false; /* left by two backslashes, a line end and an empty line */
            out[k++] = '\n';
            i += eol;
            continue;
        }
        if (s[i] == '\0' || s[i] == '\r') return false;
        if (s[i] == '?' && i + 2 < n && s[i + 1] == '?' && s[i + 2] != '\0' && strchr("=/'()!<>-", s[i + 2])) return false;
        if (s[i] == '\\') {
            size_t j = i + 1;
            while (j < n && is_blank((unsigned char)s[j])) j++;
            eol = line_end(s, n, j);
            if (eol) {
                if (j != i + 1) return false;
                i = j + eol;
                continue;
            }
        }
        out[k++] = s[i++];
    }
    *out_n = k;
    return true;
}

/* The index after the closing mark of the string or character that opens at s[i]; 0 when its line does not close it, or
 * when it holds a backslash and escapes is false. */
static size_t string_end(const char *s, size_t n, size_t i, bool escapes)
{
    char q = s[i];
    for (size_t j = i + 1; j < n && s[j] != '\n'; j++) {
        if (s[j] == q) return j + 1;
        if (s[j] == '\\') {
            if (!escapes) return 0;
            j++;
        }
    }
    return 0;
}

/* The same for the <name> that opens at s[i]; 0 also when it holds a comment mark. */
static size_t header_end(const char *s, size_t n, size_t i)
{
    for (size_t j = i + 1; j < n && s[j] != '\n'; j++) {
        if (s[j] == '>') return j + 1;
        if (s[j] == '/' && j + 1 < n && (s[j + 1] == '/' || s[j + 1] == '*')) return 0;
    }
    return 0;
}

/* Appends the reduced form of a joined text to out. False when it gives up. */
static bool reduce_code(const char *s, size_t n, StrBuf *out)
{
    bool blank = false;      /* a blank is due before the next token */
    bool line_start = true;  /* no token yet on this line */
    bool directive = false;  /* inside a preprocessor line */
    bool header = false;     /* inside one that can hold a <name> */
    size_t i = 0;
    while (i < n) {
        unsigned char c = (unsigned char)s[i], next = i + 1 < n ? (unsigned char)s[i + 1] : 0;
        size_t end = i + 1;
        if (c == '\n') {
            if (directive) sb_putc(out, '\n');
            blank = !directive;
            directive = header = false;
            line_start = true;
            i++;
            continue;
        }
        if (is_blank(c)) {
            blank = true;
            i++;
            continue;
        }
        if (c == '/' && next == '/') {
            while (i < n && s[i] != '\n') i++;
            blank = true;
            continue;
        }
        if (c == '/' && next == '*') {
            i += 2;
            while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) i++;
            if (i + 1 >= n) return false;
            i += 2;
            blank = true;
            continue;
        }

        if (line_start && (c == '#' || (c == '%' && next == ':'))) { /* the second is another spelling of # */
            if (out->len && out->s[out->len - 1] != '\n') sb_putc(out, '\n');
            directive = true;
        } else if (blank && out->len && out->s[out->len - 1] != '\n') {
            sb_putc(out, ' ');
        }
        blank = line_start = false;

        if (is_digit(c) || (c == '.' && is_digit(next))) {
            while (end < n && (is_ident((unsigned char)s[end]) || s[end] == '.' ||
                               ((s[end] == '+' || s[end] == '-') && strchr("eEpP", s[end - 1]))))
                end++;
            if (end < n && s[end] == '\'') return false;
        } else if (is_ident(c)) {
            while (end < n && is_ident((unsigned char)s[end])) end++;
            if (is_one_of(s + i, end - i, LINE_NAMES, N(LINE_NAMES))) return false;
            if (end < n && s[end] == '"' && is_one_of(s + i, end - i, RAW_PREFIXES, N(RAW_PREFIXES))) return false;
            if (directive && is_one_of(s + i, end - i, HEADER_NAMES, N(HEADER_NAMES))) header = true;
        } else if (c == '"' || c == '\'') {
            end = string_end(s, n, i, !header);
            if (!end) return false;
        } else if (c == '<' && header) {
            end = header_end(s, n, i);
            if (!end) return false;
        }
        sb_putn(out, s + i, end - i);
        i = end;
    }
    if (directive) sb_putc(out, '\n'); /* the line end that the last line of the file may lack */
    return true;
}

bool code_hash_text(const char *text, size_t len, char hex[65])
{
    char *joined = util_xmalloc(len + 1);
    size_t n = 0;
    StrBuf out;
    sb_init(&out);
    if (join_lines(text, len, joined, &n) && reduce_code(joined, n, &out)) {
        sha256_hex_of(out.s, out.len, hex);
    } else {
        /* a NUL in front: no reduced text holds one, so the two forms never meet */
        Sha256 c;
        unsigned char digest[32];
        sha256_init(&c);
        sha256_update(&c, "", 1);
        sha256_update(&c, text, len);
        sha256_final(&c, digest);
        sha256_hex(digest, hex);
    }
    sb_free(&out);
    free(joined);
    return true;
}

/* The file's bytes, malloc'ed; NULL when it cannot be opened or read. Not util_read_bytes: that one opens the path in the
 * ANSI code page. */
static char *read_file(const char *path_utf8, size_t *len)
{
    size_t n = 0, cap = 65536;
    char *buf;
    bool ok = true;
#ifdef _WIN32
    int wn = MultiByteToWideChar(CP_UTF8, 0, path_utf8, -1, NULL, 0);
    wchar_t *w;
    HANDLE h;
    if (wn <= 0) return NULL;
    w = util_xmalloc((size_t)wn * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, path_utf8, -1, w, wn);
    h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE) return NULL;
#else
    FILE *f = fopen(path_utf8, "rb");
    if (!f) return NULL;
#endif
    buf = util_xmalloc(cap);
    for (;;) {
#ifdef _WIN32
        DWORD got = 0;
        ok = ReadFile(h, buf + n, 32768, &got, NULL) != 0;
        if (!ok) break;
#else
        size_t got = fread(buf + n, 1, 32768, f);
#endif
        if (got == 0) break;
        n += got;
        if (cap - n < 32768) {
            cap *= 2;
            buf = util_xrealloc(buf, cap);
        }
    }
#ifdef _WIN32
    CloseHandle(h);
#else
    ok = !ferror(f);
    fclose(f);
#endif
    if (!ok) {
        free(buf);
        return NULL;
    }
    *len = n;
    return buf;
}

bool code_hash_file(const char *path_utf8, CodeHashKind kind, char hex[65])
{
    size_t len = 0;
    char *text;
    bool ok;
    hex[0] = '\0';
    if (kind == CODE_HASH_EXACT) return sha256_file(path_utf8, hex, NULL);
    text = read_file(path_utf8, &len);
    if (!text) return false;
    ok = code_hash_text(text, len, hex);
    free(text);
    return ok;
}

CodeHashKind code_hash_kind_of(const char *path)
{
    static const char *const CODE[] = {".c", ".h", ".cpp", ".hpp", ".inc"};
    const char *dot = strrchr(path, '.');
    return dot && is_one_of(dot, strlen(dot), CODE, N(CODE)) ? CODE_HASH_CODE : CODE_HASH_EXACT;
}
