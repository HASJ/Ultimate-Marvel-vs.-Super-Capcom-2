/* Tests of the code references in the two hand-written docs of the game's code: docs/HOW_THE_GAME_WORKS.md and
 * docs/MOVES_CHANGED_BY_EARLIER_ACTIONS.md. They cite the code by file and name, never by line (a line moves with every edit
 * above it; a name stays until someone renames it). This suite fails when a cited file or name is gone, and when a
 * `file:line` form comes back. It runs on the real docs and sources, with no fixture.
 *
 * The written form is the one of docs/balance: a code span with a name, then a code span with the path,
 *     (`guard_ck`, `src/pl_dmg.c`)      `shot_gen` (`include/pl03_def.h`)      `main_sdl` in `ports/port/sdl/main_sdl.c`
 * A PATH SPAN is a code span that is a path with a folder and ends in .c, .h, .inc, .tsv or .src (a name with XX, YY or a
 * wildcard in it is a pattern, not a file). The NAMES of a path span are the code spans that are one identifier (a trailing
 * `()` is allowed) directly before it: the nearest is joined to the path by `, `, ` in ` or ` (` (a line end counts as a
 * space), and each earlier one is joined to the next by `, `. A path span with no name before it is a file mention: the file
 * must exist, nothing more. Otherwise each name must be, in that file, a function (csrc_parse_functions; src/ and ports/ files)
 * or, failing that, a whole word of the file with its comments left out (a macro, a type, an array, a field, an enum constant,
 * a function of a port-style file). A name that is a function of another file is a failure: the reference is repointed.
 *
 * Also a failure: any `path.ext:digits` (a line number), a code span of only line numbers (`:12-14`), a `#L<digits>` and a
 * link into the upstream repository (github.com/gibletto). The generated pages (docs/movelists) keep their lines and are
 * not read; docs/balance has no line references; the roadmap is a record and is left out.
 *
 * The suite ends with its report: the results first (the same on every run of one tree), then the run metadata. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "csrc.h"
#include "test.h"
#include "util.h"

void suite_doc_refs(void);

static const char *const g_docs[] = {"docs/HOW_THE_GAME_WORKS.md", "docs/MOVES_CHANGED_BY_EARLIER_ACTIONS.md"};
#define NDOCS (sizeof g_docs / sizeof *g_docs)

typedef struct {
    size_t open, close; /* offsets of the two backticks */
    int line;           /* 1-based line of the opening backtick */
} Span;

typedef struct {
    int refs, with_name, file_mentions, names, funcs, words;
    int fails;
} DocTally;

static DocTally g_tally[NDOCS];
static StrList g_failures;

/* ---- the files the references name, read once each ---- */

typedef struct {
    char *path;
    char *text;      /* comments left out; NULL when the file is missing */
    StrMap funcs;    /* name -> CFunc*, for a .c file */
    bool has_funcs;
} SrcFile;

static SrcFile *g_files;
static size_t g_nfiles, g_capfiles;

static bool ends_with(const char *s, const char *suffix)
{
    size_t n = strlen(s), m = strlen(suffix);
    return n >= m && !strcmp(s + n - m, suffix);
}

static SrcFile *src_get(const char *rel)
{
    for (size_t i = 0; i < g_nfiles; i++)
        if (!strcmp(g_files[i].path, rel)) return &g_files[i];
    if (g_nfiles == g_capfiles) {
        g_capfiles = g_capfiles ? g_capfiles * 2 : 64;
        g_files = util_xrealloc(g_files, g_capfiles * sizeof *g_files);
    }
    SrcFile *f = &g_files[g_nfiles++];
    memset(f, 0, sizeof *f);
    f->path = util_xstrdup(rel);
    char *full = util_path_join(test_root(), rel), *raw = util_read_text(full);
    free(full);
    if (!raw) return f;
    if (ends_with(rel, ".c") || ends_with(rel, ".h")) {
        f->text = csrc_strip_comments(raw);
        free(raw);
    } else {
        f->text = raw;
    }
    if (ends_with(rel, ".c")) {
        f->funcs = csrc_parse_functions(f->text);
        f->has_funcs = true;
    }
    return f;
}

static bool ends_with_n(const char *s, size_t n, const char *suffix)
{
    size_t m = strlen(suffix);
    return n >= m && !strncmp(s + n - m, suffix, m);
}

static bool is_idc(int c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static bool has_word(const char *text, const char *word)
{
    size_t n = strlen(word);
    for (const char *p = text; (p = strstr(p, word)) != NULL; p += n)
        if ((p == text || !is_idc((unsigned char)p[-1])) && !is_idc((unsigned char)p[n])) return true;
    return false;
}

/* ---- reading the references ---- */

/* A path with a folder that ends in a file kind the docs cite; patterns (XX, YY, a wildcard) are not files. */
static bool is_path_span(const char *s, size_t n)
{
    static const char *const exts[] = {".c", ".h", ".inc", ".tsv", ".src"};
    bool ext = false, slash = false;
    for (size_t k = 0; k < sizeof exts / sizeof *exts; k++) ext |= n > strlen(exts[k]) && !strncmp(s + n - strlen(exts[k]), exts[k], strlen(exts[k]));
    if (!ext) return false;
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '/') slash = true;
        else if (!is_idc(c) && c != '.' && c != '-') return false;
    }
    return slash && !strstr(s, "XX") && !strstr(s, "YY");
}

/* One identifier, with a trailing () allowed; the length of the identifier, or 0. */
static size_t name_len(const char *s, size_t n)
{
    size_t id = n;
    if (n > 2 && s[n - 2] == '(' && s[n - 1] == ')') id = n - 2;
    if (id == 0 || !(isalpha((unsigned char)s[0]) || s[0] == '_')) return 0;
    for (size_t i = 0; i < id; i++)
        if (!is_idc((unsigned char)s[i])) return 0;
    return id;
}

/* A code span of line numbers only: `:12`, `:12-14`, `:12,15-17`. */
static bool is_bare_lines(const char *s, size_t n)
{
    if (n < 2 || s[0] != ':' || !isdigit((unsigned char)s[1])) return false;
    for (size_t i = 1; i < n; i++)
        if (!isdigit((unsigned char)s[i]) && s[i] != '-' && s[i] != ',' && s[i] != ' ') return false;
    return true;
}

/* The text between two spans (after the first's closing backtick, up to the second's opening one) is a join:
 * `, ` (any white space after the comma), ` in ` or ` (` (any white space around). kind 0 = comma only, 1 = any of the three. */
static bool is_join(const char *text, size_t from, size_t to, int kind)
{
    size_t i = from, j = to;
    while (i < j && isspace((unsigned char)text[i])) i++;
    if (i < j && text[i] == ',') {
        i++;
        if (i == j) return false;
        while (i < j && isspace((unsigned char)text[i])) i++;
        return i == j;
    }
    if (kind == 0) return false;
    if (i < j && text[i] == '(') {
        i++;
        while (i < j && isspace((unsigned char)text[i])) i++;
        return i == j;
    }
    if (i + 1 < j && text[i] == 'i' && text[i + 1] == 'n' && i > from && isspace((unsigned char)text[i - 1]) && isspace((unsigned char)text[i + 2])) {
        i += 2;
        while (i < j && isspace((unsigned char)text[i])) i++;
        return i == j;
    }
    return false;
}

static void fail(size_t d, int line, const char *file, const char *name, const char *why)
{
    char msg[600];
    snprintf(msg, sizeof msg, "%s:%d: %s%s%s%s%s: %s", g_docs[d], line, file ? "file " : "", file ? file : "",
             name ? ", name " : "", name ? name : "", "", why);
    strlist_push(&g_failures, msg);
    g_tally[d].fails++;
    test_check(g_docs[d], line, 0, msg);
}

static void check_name(size_t d, int line, const char *path, SrcFile *f, const char *name)
{
    g_tally[d].names++;
    SmapVal v;
    if (f->has_funcs && smap_get(&f->funcs, name, &v)) {
        g_tally[d].funcs++;
        test_check(g_docs[d], line, 1, "name found");
    } else if (f->text && has_word(f->text, name)) {
        g_tally[d].words++;
        test_check(g_docs[d], line, 1, "name found");
    } else {
        fail(d, line, path, name, "the name is not in that file");
    }
}

static void check_doc(size_t d)
{
    char *full = util_path_join(test_root(), g_docs[d]), *text = util_read_text(full);
    free(full);
    test_check(g_docs[d], 0, text != NULL, "the doc can be read");
    if (!text) return;
    size_t len = strlen(text), cap = 256, ns = 0;
    Span *sp = util_xmalloc(cap * sizeof *sp);
    int line = 1;
    bool fence = false;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '\n') {
            line++;
            continue;
        }
        if ((i == 0 || text[i - 1] == '\n') && !strncmp(text + i, "```", 3)) fence = !fence;
        if (fence || text[i] != '`') continue;
        size_t j = i + 1;
        while (j < len && text[j] != '`' && text[j] != '\n') j++;
        if (j >= len || text[j] != '`') continue;
        if (ns == cap) sp = util_xrealloc(sp, (cap *= 2) * sizeof *sp);
        sp[ns].open = i;
        sp[ns].close = j;
        sp[ns].line = line;
        ns++;
        i = j;
    }
    for (size_t k = 0; k < ns; k++) {
        const char *s = text + sp[k].open + 1;
        size_t n = sp[k].close - sp[k].open - 1;
        char *content = util_xmalloc(n + 1);
        memcpy(content, s, n);
        content[n] = '\0';
        if (is_bare_lines(content, n)) {
            fail(d, sp[k].line, NULL, content, "a line number alone; name the function in the sentence instead");
        } else if (strchr(content, ':') && !strstr(content, "::")) {
            /* path.ext:digits inside one span, also two paths in one span */
            for (const char *p = content; (p = strchr(p, ':')) != NULL; p++)
                if (isdigit((unsigned char)p[1]) && p > content && (ends_with_n(content, (size_t)(p - content), ".c") || ends_with_n(content, (size_t)(p - content), ".h") ||
                                                                     ends_with_n(content, (size_t)(p - content), ".inc") || ends_with_n(content, (size_t)(p - content), ".tsv") ||
                                                                     ends_with_n(content, (size_t)(p - content), ".src"))) {
                    fail(d, sp[k].line, content, NULL, "a file:line reference; cite the function by name");
                    break;
                }
        }
        if (is_path_span(content, n)) {
            g_tally[d].refs++;
            SrcFile *f = src_get(content);
            if (!f->text) {
                fail(d, sp[k].line, content, NULL, "the file does not exist");
            } else {
                /* the names directly before: the nearest by a join of any kind, each earlier one by a comma */
                size_t first = k;
                int kind = 1;
                while (first > 0) {
                    size_t pk = first - 1;
                    const char *ps = text + sp[pk].open + 1;
                    if (!name_len(ps, sp[pk].close - sp[pk].open - 1)) break;
                    if (!is_join(text, sp[pk].close + 1, sp[first].open, kind)) break;
                    first = pk;
                    kind = 0;
                }
                if (first == k) {
                    g_tally[d].file_mentions++;
                    test_check(g_docs[d], sp[k].line, 1, "file exists");
                } else {
                    g_tally[d].with_name++;
                    for (size_t q = first; q < k; q++) {
                        size_t nl = name_len(text + sp[q].open + 1, sp[q].close - sp[q].open - 1);
                        char name[160];
                        if (nl >= sizeof name) nl = sizeof name - 1;
                        memcpy(name, text + sp[q].open + 1, nl);
                        name[nl] = '\0';
                        check_name(d, sp[k].line, content, f, name);
                    }
                }
            }
        }
        free(content);
    }
    /* what no span shows: a line number written in the open, a #L range, a link into the upstream repository */
    line = 1;
    for (size_t i = 0; i < len; i++) {
        if (text[i] == '\n') line++;
        if (text[i] == '#' && text[i + 1] == 'L' && isdigit((unsigned char)text[i + 2])) fail(d, line, NULL, NULL, "a #L<line> link anchor");
        if (text[i] == ':' && isdigit((unsigned char)text[i + 1]) && i > 1) {
            size_t b = i;
            while (b > 0 && (is_idc((unsigned char)text[b - 1]) || text[b - 1] == '.' || text[b - 1] == '/' || text[b - 1] == '-')) b--;
            if (b < i && (ends_with_n(text + b, i - b, ".c") || ends_with_n(text + b, i - b, ".h") || ends_with_n(text + b, i - b, ".inc") ||
                          ends_with_n(text + b, i - b, ".tsv") || ends_with_n(text + b, i - b, ".src"))) {
                /* a span of the loop above has already failed on it; one outside a span is found here */
                bool in_span = false;
                for (size_t k = 0; k < ns; k++) in_span |= sp[k].open < i && i < sp[k].close;
                if (!in_span) fail(d, line, NULL, NULL, "a file:line reference outside a code span");
            }
        }
        if (text[i] == 'g' && !strncmp(text + i, "github.com/gibletto", 18)) fail(d, line, NULL, NULL, "a link into the upstream repository");
    }
    free(sp);
    free(text);
}

void suite_doc_refs(void)
{
    clock_t t0 = clock();
    for (size_t d = 0; d < NDOCS; d++) check_doc(d);
    printf("== doc_refs: results ==\n");
    for (size_t d = 0; d < NDOCS; d++) {
        DocTally *t = &g_tally[d];
        printf("%s: %d path spans (%d with a name, %d file mentions), %d names checked (%d functions, %d other words), %d failures\n", g_docs[d],
               t->refs, t->with_name, t->file_mentions, t->names, t->funcs, t->words, t->fails);
    }
    for (size_t i = 0; i < g_failures.n; i++) printf("  failure: %s\n", g_failures.v[i]);
    printf("== doc_refs: run metadata ==\n");
    printf("root: %s\nms: %ld\n", test_root(), (long)((clock() - t0) * 1000 / CLOCKS_PER_SEC));
    strlist_free(&g_failures);
    for (size_t i = 0; i < g_nfiles; i++) {
        free(g_files[i].path);
        free(g_files[i].text);
        if (g_files[i].has_funcs) csrc_funcs_free(&g_files[i].funcs);
    }
    free(g_files);
    g_files = NULL;
    g_nfiles = g_capfiles = 0;
    memset(g_tally, 0, sizeof g_tally);
}
