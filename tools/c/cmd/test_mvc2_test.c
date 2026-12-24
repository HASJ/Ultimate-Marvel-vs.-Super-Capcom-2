/* test_mvc2_test: end-to-end check of the one way to test (docs/superpowers/specs/2026-12-24-one-way-to-test-design.md),
 * on files it writes itself in a scratch folder.
 *
 *   test_mvc2_test [--report FILE] [SECTION ...]
 *
 * The sections (SECTIONS, at the end) are
 *   hash   the hash of a file, exact and as code (lib/code_hash.c)
 * Those named run, in the table's order; none named runs all. A new section is a function and a row of the table.
 *
 * It ends with a report of two sections: results (the same every run: no check may name a scratch path or a time) and run
 * metadata (times, folders). Exit codes: 0 every check passed, 1 a check failed, 2 a usage error. Windows only. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#include "code_hash.h"
#include "netplay_test.h"
#include "sha256.h"
#include "util.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    const char *section;
    char *name, *detail; /* detail may be NULL */
    bool ok;
} Check;

typedef struct {
    const char *section; /* the one that runs */
    char *tmp;           /* the scratch folder */
    VEC(Check) checks;
} Test;

/* detail is printed under a check that failed; it may be NULL */
static void check(Test *t, bool ok, const char *detail, const char *fmt, ...) UTIL_PRINTF(4, 5);
static void check(Test *t, bool ok, const char *detail, const char *fmt, ...)
{
    Check c = {0};
    StrBuf sb;
    va_list ap;
    sb_init(&sb);
    va_start(ap, fmt);
    sb_vprintf(&sb, fmt, ap);
    va_end(ap);
    c.section = t->section;
    c.name = sb_take(&sb);
    c.ok = ok;
    c.detail = detail && *detail ? util_xstrdup(detail) : NULL;
    VEC_PUSH(&t->checks, c);
}

/* Writes a file; the path is UTF-8. */
static bool write_file(const char *path, const void *data, size_t len)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, NULL, 0);
    wchar_t *w;
    HANDLE h;
    DWORD put = 0;
    bool ok;
    if (n <= 0) return false;
    w = util_xmalloc((size_t)n * sizeof *w);
    MultiByteToWideChar(CP_UTF8, 0, path, -1, w, n);
    h = CreateFileW(w, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    free(w);
    if (h == INVALID_HANDLE_VALUE) return false;
    ok = WriteFile(h, data, (DWORD)len, &put, NULL) && put == len;
    return CloseHandle(h) && ok;
}

/* ---- hash ---- */

/* Hashes both texts as code, each as a file and as a text, and checks that the two agree or differ as wanted. */
static void compare(Test *t, bool want_same, const char *what, const char *a, size_t na, const char *b, size_t nb)
{
    char *pa = np_join(t->tmp, "a.c"), *pb = np_join(t->tmp, "b.c");
    char fa[65] = "", fb[65] = "", ta[65] = "", tb[65] = "";
    const char *detail = NULL;
    if (!write_file(pa, a, na) || !write_file(pb, b, nb))
        detail = "a file could not be written";
    else if (!code_hash_file(pa, CODE_HASH_CODE, fa) || !code_hash_file(pb, CODE_HASH_CODE, fb))
        detail = "a file could not be hashed";
    else if (!code_hash_text(a, na, ta) || !code_hash_text(b, nb, tb) || strcmp(fa, ta) != 0 || strcmp(fb, tb) != 0)
        detail = "the hash of the file is not the hash of its text";
    else if ((strcmp(fa, fb) == 0) != want_same)
        detail = want_same ? "the hashes differ" : "the hashes are the same";
    check(t, !detail, detail, "%s: %s", want_same ? "same" : "differ", what);
    free(pa);
    free(pb);
}

static void same(Test *t, const char *what, const char *a, const char *b)
{
    compare(t, true, what, a, strlen(a), b, strlen(b));
}

static void differ(Test *t, const char *what, const char *a, const char *b)
{
    compare(t, false, what, a, strlen(a), b, strlen(b));
}

static void section_hash(Test *t)
{
    /* comments and blanks */
    same(t, "another comment and more blanks", "int a; /* x */\n", "int a;   /* y, longer */\n");
    same(t, "CR LF and LF", "int a;\r\n", "int a;\n");
    same(t, "empty lines and a line comment at the end", "int a;\n\n\n// end\n", "int a;\n");
    same(t, "blanks at the start and the end", "\n  int a; \t\n", "int a;");
    same(t, "a line comment that a backslash carries on", "int a; // x \\\n b();\n", "int a;\n");
    same(t, "a byte order mark", "\xEF\xBB\xBF" "#define A 1\nint b;\n", "#define A 1\nint b;\n");
    differ(t, "another name", "int a;\n", "int b;\n");
    differ(t, "a blank between two signs", "a = b+ +c;\n", "a = b++c;\n");
    differ(t, "a comment between two names", "int a/**/b;\n", "int ab;\n");
    differ(t, "code after a line comment, with and without a backslash", "// x \\\na();\n", "// x\na();\n");

    /* strings and characters */
    differ(t, "code after a comment mark inside a string", "f(\"%s/*\", d); a();\n/* */", "f(\"%s/*\", d); b();\n/* */");
    differ(t, "code after a quote as a character", "c = '\"'; /* x */ a();\n", "c = '\"'; /* x */ b();\n");
    differ(t, "blanks inside a string", "p = \"a  b\";\n", "p = \"a b\";\n");
    differ(t, "code after an escaped quote", "p = \"\\\"/*\"; a(); /* */\n",
           "p = \"\\\"/*\"; b(); /* */\n");
    same(t, "a string that a backslash carries on", "p = \"a\\\nb\"; /* x */\n", "p = \"ab\";\n");

    /* preprocessor lines */
    differ(t, "the line end after a # line", "#define A 1\nint b;\n", "#define A 1 int b;\n");
    differ(t, "the line end before a # line", "x\n#else\ny\n", "x #else\ny\n");
    differ(t, "the blank before a macro's parenthesis", "#define F(x) 1\n", "#define F (x) 1\n");
    same(t, "a comment at the end of a # line", "#define A 1 /* x */\nint b;\n", "#define A 1 // y\nint b;\n");
    same(t, "a comment over two lines inside a # line",
         "#define A 1 /* x\n y */ + 2\nint b;\n", "#define A 1 + 2\nint b;\n");
    same(t, "a # line over two lines", "#define A 1 \\\n    + 2\nint b;\n", "#define A 1 + 2\nint b;\n");
    same(t, "a # line over two lines, with CR LF", "#define A 1 \\\r\n + 2\r\nint b;\r\n", "#define A 1 + 2\nint b;\n");
    same(t, "a # line without a line end at the end of the file", "#define A 1", "#define A 1\n");
    same(t, "a comment after an #include", "#include <a.h> // x\n", "#include <a.h>\n");
    differ(t, "a name with two slashes in an #include", "#include <a//b.h>\n", "#include <a//c.h>\n");

    /* texts it does not reduce */
    differ(t, "a comment that does not end", "int a; /* x", "int a; /* y");
    differ(t, "a string that does not end", "int a; \"x  y", "int a; \"x y");
    differ(t, "code after the apostrophe of an #error", "#error don't /*\na(); /* */\n", "#error don't /*\nb(); /* */\n");
    differ(t, "code after a digit separator", "a = 1'0 + f('\"', \"'/*\"); a(); /* */\n",
           "a = 1'0 + f('\"', \"'/*\"); b(); /* */\n");
    differ(t, "a line end inside a raw string", "p = R\"(a\\\nb)\";\n", "p = R\"(ab)\";\n");
    differ(t, "code after a CR without LF", "// x\ra();\n", "// x\rb();\n");
    differ(t, "blanks after a backslash", "// x \\ \na();\n", "// x\na();\n");
    differ(t, "a backslash left at the end of a line", "// x \\\\\n\na();\n", "// x\na();\n");
    differ(t, "a backslash written as a trigraph", "// x ?\?/\na();\n", "// x\na();\n");
    compare(t, false, "code after a NUL", "// x\0\na();\n", 11, "// x\0\nb();\n", 11);
    differ(t, "the line of a __LINE__", "int a = __LINE__;\n", "\nint a = __LINE__;\n");
    differ(t, "the line of an assert", "/* x */ assert(a);\n", "/* x\n */ assert(a);\n");

    /* exact and code */
    {
        static const char A[] = "int a; /* x */\n", B[] = "int a; /* y */\n";
        char *pa = np_join(t->tmp, "a.c"), *pb = np_join(t->tmp, "b.c");
        char ea[65] = "", eb[65] = "", ca[65] = "", cb[65] = "", want[65];
        bool ok = write_file(pa, A, sizeof A - 1) && write_file(pb, B, sizeof B - 1) &&
                  code_hash_file(pa, CODE_HASH_EXACT, ea) && code_hash_file(pb, CODE_HASH_EXACT, eb) &&
                  code_hash_file(pa, CODE_HASH_CODE, ca) && code_hash_file(pb, CODE_HASH_CODE, cb);
        sha256_hex_of(A, sizeof A - 1, want);
        check(t, ok && strcmp(ea, want) == 0, NULL, "the exact hash is the SHA-256 of the file's bytes");
        check(t, ok && strcmp(ea, eb) != 0 && strcmp(ca, cb) == 0, NULL,
              "another comment changes the exact hash and not the code's");
        free(pa);
        free(pb);
    }

    /* which files are code */
    {
        static const struct {
            const char *path;
            CodeHashKind kind;
        } CASES[] = {
            {"src/pl_main.c", CODE_HASH_CODE},        {"include\\pl_work.h", CODE_HASH_CODE},
            {"a.b/net.cpp", CODE_HASH_CODE},          {"net.hpp", CODE_HASH_CODE},
            {"snd/ray_samples.inc", CODE_HASH_CODE},  {"tools/fmac.py", CODE_HASH_EXACT},
            {"data/fmac_dc.tsv", CODE_HASH_EXACT},    {"dir.c/readme", CODE_HASH_EXACT},
            {"a.c.txt", CODE_HASH_EXACT},             {"PL00_DAT.BIN", CODE_HASH_EXACT},
            {"VERSION", CODE_HASH_EXACT},             {"", CODE_HASH_EXACT},
        };
        for (size_t i = 0; i < N(CASES); i++)
            check(t, code_hash_kind_of(CASES[i].path) == CASES[i].kind, NULL, "\"%s\" is hashed %s", CASES[i].path,
                  CASES[i].kind == CODE_HASH_CODE ? "as code" : "byte for byte");
    }

    /* files it cannot read, and a path that is not ASCII */
    {
        static const CodeHashKind KINDS[] = {CODE_HASH_EXACT, CODE_HASH_CODE};
        static const char *const NAMES[] = {"exact", "code"};
        static const char TEXT[] = "int a;\n";
        char *none = np_join(t->tmp, "none.c"), *odd = np_join(t->tmp, "caf\xC3\xA9 menu.c");
        bool wrote = write_file(odd, TEXT, sizeof TEXT - 1);
        for (size_t i = 0; i < N(KINDS); i++) {
            char hex[65], want[65];
            check(t, !code_hash_file(none, KINDS[i], hex), NULL, "%s: a missing file gives false", NAMES[i]);
            check(t, !code_hash_file(t->tmp, KINDS[i], hex), NULL, "%s: a folder gives false", NAMES[i]);
            if (KINDS[i] == CODE_HASH_EXACT)
                sha256_hex_of(TEXT, sizeof TEXT - 1, want);
            else
                code_hash_text(TEXT, sizeof TEXT - 1, want);
            check(t, wrote && code_hash_file(odd, KINDS[i], hex) && strcmp(hex, want) == 0, NULL,
                  "%s: a path with a blank and an accented letter", NAMES[i]);
        }
        free(none);
        free(odd);
    }
}

/* ---- the program ---- */

static const struct {
    const char *name;
    void (*run)(Test *t);
} SECTIONS[] = {
    {"hash", section_hash},
};

static int usage(const char *problem, const char *arg)
{
    fprintf(stderr, "test_mvc2_test: %s%s\nusage: test_mvc2_test [--report FILE] [SECTION ...]\nsections:", problem, arg);
    for (size_t i = 0; i < N(SECTIONS); i++) fprintf(stderr, " %s", SECTIONS[i].name);
    fprintf(stderr, "\n");
    return 2;
}

static void utc(char *out, size_t n)
{
    time_t now = time(NULL);
    strftime(out, n, "%Y-%m-%d %H:%M:%S", gmtime(&now));
}

int main(int argc, char **argv)
{
    const char *report = NULL, *heading = NULL;
    char *repo, *vpath, *version, start[32], end[32];
    bool chosen[N(SECTIONS)] = {false}, any = false;
    double t0 = np_time();
    size_t failed = 0;
    Test t = {0};
    FILE *f;

    for (int i = 1; i < argc; i++) {
        size_t k = 0;
        if (strcmp(argv[i], "--report") == 0) {
            if (i + 1 >= argc) return usage("--report needs a file", "");
            report = argv[++i];
            continue;
        }
        if (argv[i][0] == '-') return usage("unknown option ", argv[i]);
        while (k < N(SECTIONS) && strcmp(argv[i], SECTIONS[k].name) != 0) k++;
        if (k == N(SECTIONS)) return usage("unknown section ", argv[i]);
        chosen[k] = any = true;
    }

    repo = np_repo_root();
    t.tmp = np_mkdtemp("umvsc2_mvc2test_");
    utc(start, sizeof start);
    for (size_t i = 0; i < N(SECTIONS); i++) {
        if (any && !chosen[i]) continue;
        t.section = SECTIONS[i].name;
        SECTIONS[i].run(&t);
    }
    utc(end, sizeof end);

    for (size_t i = 0; i < t.checks.n; i++)
        if (!t.checks.v[i].ok) failed++;
    f = report ? fopen(report, "wb") : stdout;
    if (!f) util_die("cannot write %s", report);
    fprintf(f, "# test_mvc2_test\n\n## Results\n\noverall: %s\n", failed ? "FAIL" : "PASS");
    for (size_t i = 0; i < t.checks.n; i++) {
        const Check *c = &t.checks.v[i];
        if (c->section != heading) fprintf(f, "\n### %s\n\n", c->section);
        heading = c->section;
        fprintf(f, "[%s] %s\n", c->ok ? "PASS" : "FAIL", c->name);
        if (!c->ok && c->detail) fprintf(f, "       %s\n", c->detail);
    }
    vpath = np_join(repo, "VERSION");
    version = np_read_text(vpath);
    if (version) version[strcspn(version, "\r\n")] = '\0';
    fprintf(f, "\n## Run metadata\n\nstarted (UTC): %s\nended (UTC): %s\nduration: %.1f s\nmod version: %s\nscratch folder: %s\n",
            start, end, np_time() - t0, version ? version : "?", t.tmp);
    if (report) fclose(f);
    if (failed) fprintf(stderr, "test_mvc2_test: %zu check(s) failed\n", failed);

    np_rmtree(t.tmp);
    for (size_t i = 0; i < t.checks.n; i++) {
        free(t.checks.v[i].name);
        free(t.checks.v[i].detail);
    }
    VEC_FREE(&t.checks);
    free(t.tmp);
    free(version);
    free(vpath);
    free(repo);
    return failed ? 1 : 0;
}
