/* test_mvc2_test: end-to-end check of the one way to test (docs/superpowers/specs/2026-12-24-one-way-to-test-design.md),
 * on files it writes itself in a scratch folder; reach reads this checkout's sources as well.
 *
 *   test_mvc2_test [--report FILE] [SECTION ...]
 *
 * The sections (SECTIONS, at the end) are
 *   hash    the hash of a file, exact and as code (lib/code_hash.c)
 *   build   what a program was made from (lib/build_inputs.c), on small builds by the installed ninja and gcc
 *   reach   which files are one character's own (lib/char_reach.c), on this checkout's sources and on a few made-up files
 * Those named run, in the table's order; none named runs all. A new section is a function and a row of the table.
 *
 * It ends with a report of two sections: results (the same every run: no check may name a scratch path or a time) and run
 * metadata (times, folders). Exit codes: 0 every check passed, 1 a check failed, 2 a usage error. Windows only.
 *
 * It is also the commands of those small builds, which are not for other use (stand_in):
 *   test_mvc2_test --gen IN OUT [FOLDER]       a generator that leaves OUT alone when it holds its text already
 *   test_mvc2_test --cc FOLDER gcc ARG ...     a compiler that takes long
 *   test_mvc2_test --configure [FOLDER]        the configure: writes build.ninja again
 * With a FOLDER they stop after reading until the test has saved a file: they make FOLDER/read, wait for FOLDER/saved. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

#include "build_inputs.h"
#include "char_reach.h"
#include "code_hash.h"
#include "netplay_test.h"
#include "proc.h"
#include "sha256.h"
#include "util.h"

#define N(a) (sizeof(a) / sizeof((a)[0]))

typedef struct {
    const char *section;
    char *name, *detail; /* detail may be NULL */
    bool ok;
    bool note; /* not a check: a line of the results */
} Check;

typedef struct {
    const char *section; /* the one that runs */
    char *tmp;           /* the scratch folder */
    VEC(Check) checks;
    double reach_time; /* how long it took to read this checkout's sources, in seconds */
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

static void note(Test *t, const char *a, const char *b)
{
    check(t, true, NULL, "%s: %s", a, b);
    t->checks.v[t->checks.n - 1].note = true;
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

/* ---- build ---- */

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = util_xmalloc((size_t)(n > 0 ? n : 1) * sizeof *w);
    w[0] = 0;
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static bool make_dir(const char *path)
{
    wchar_t *w = wide(path);
    bool ok = CreateDirectoryW(w, NULL) != 0;
    free(w);
    return ok;
}

static bool is_there(const char *path)
{
    wchar_t *w = wide(path);
    bool there = GetFileAttributesW(w) != INVALID_FILE_ATTRIBUTES;
    free(w);
    return there;
}

/* Waits for a file, 60 s at most. */
static bool wait_for(const char *path)
{
    for (int i = 0; i < 1200; i++) {
        if (is_there(path)) return true;
        Sleep(50);
    }
    return false;
}

/* For a stand-in: it has read its input; the test saves a file; then it goes on. */
static bool let_the_test_save(const char *folder)
{
    char *mark = np_join(folder, "read"), *saved = np_join(folder, "saved");
    bool ok = write_file(mark, "", 0) && wait_for(saved);
    free(mark);
    free(saved);
    return ok;
}

/* The program as one of the commands of a small build. Its folders are relative, so main's arguments do. */
static int stand_in(int argc, char **argv)
{
    if (strcmp(argv[1], "--gen") == 0 && argc >= 4) {
        char *text = np_read_text(argv[2]), *old = np_read_text(argv[3]), *now;
        bool ok = text != NULL;
        if (!ok) return 1;
        text[strcspn(text, "\r\n")] = '\0'; /* its first line; the rest is a remark */
        now = np_fmt("int gen_value(void);\nint gen_value(void) { return %s; }\n", text);
        if (argc > 4) ok = let_the_test_save(argv[4]);
        if (!old || strcmp(old, now) != 0) ok = write_file(argv[3], now, strlen(now)) && ok;
        free(text);
        free(old);
        free(now);
        return ok ? 0 : 1;
    }
    if (strcmp(argv[1], "--cc") == 0 && argc >= 4) {
        ProcResult r = {0};
        char *err = NULL;
        int code;
        if (!proc_run((const char *const *)argv + 3, (size_t)(argc - 3), NULL, &r, &err, NULL)) return 1;
        fputs(r.err, stderr);
        code = r.code;
        proc_result_free(&r);
        return code == 0 && let_the_test_save(argv[2]) ? 0 : 1;
    }
    if (strcmp(argv[1], "--configure") == 0) { /* the same build.ninja again, begun and ended now */
        char *text = np_read_text("build.ninja");
        bool ok = text && write_file("CMakeFiles\\configure_started", "", 0) &&
                  (argc < 3 || let_the_test_save(argv[2])) && write_file("build.ninja", text, strlen(text));
        free(text);
        return ok ? 0 : 1;
    }
    if (strcmp(argv[1], "--version") == 0) {
        puts("test_mvc2_test, a compiler that takes long");
        return 0;
    }
    return 2;
}

/* Longer than a step of the clock that file times come from: a file saved in the same step as the start of what reads it
 * counts as saved after it. */
#define TICK 50

/* A small project: DIR/main.c, part.c, "a header/part.h", value.txt (which a generator makes into build/gen.c),
 * conf.txt (which the "configure" read), VERSION; the build in DIR/build. */
typedef struct {
    char *dir, *build;
} Project;

static const char MAIN_C[] = "#include \"part.h\"\nint gen_value(void);\nint main(void) { return part() + gen_value(); }\n";
static const char PART_C[] = "/* a part */\n#include \"part.h\"\nint part(void) { return PART; }\n";
static const char PART_H[] = "#ifndef PART_H\n#define PART_H\n#define PART 1\nint part(void);\n#endif\n";

static bool put(const Project *p, const char *name, const char *text)
{
    char *path = np_join(p->dir, name);
    bool ok = write_file(path, text, strlen(text));
    free(path);
    return ok;
}

/* cc is what stands before gcc in the compile of part.o; with a folder, the generator and the configure let the test save
 * a file there; more is added to the end of build.ninja. */
static bool put_manifest(const Project *p, const char *cc, const char *gen_folder, const char *conf_folder,
                         const char *more)
{
    wchar_t self[4096];
    char *exe, *text, *stamp = np_join(p->build, "CMakeFiles\\configure_started");
    bool ok;
    int n;
    GetModuleFileNameW(NULL, self, N(self));
    n = WideCharToMultiByte(CP_UTF8, 0, self, -1, NULL, 0, NULL, NULL);
    exe = util_xcalloc((size_t)n + 1, 1);
    WideCharToMultiByte(CP_UTF8, 0, self, -1, exe, n, NULL, NULL);
    text = np_fmt("# a small build\n"
                  "self = \"%s\"\ncompiler = gcc\n"
                  "rule cc\n  command = $compiler $FLAGS -MD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n"
                  "rule gen\n  command = $self --gen $in gen.c %s\n  restat = 1\n"
                  "rule link\n  command = gcc $in -o $out\n"
                  "rule configure\n  command = $self --configure %s\n  generator = 1\n"
                  "build main.o: cc ../main.c || order\n  FLAGS = -Wall $\n    -I\"../a header\"\n"
                  "build part.o: cc ../part.c\n  FLAGS = -I\"../a header\"\n  compiler = %s gcc\n"
                  "build gen.c: gen ../value.txt | ../a$ header/part.h\n"
                  "build gen.o: cc gen.c\n"
                  "build order: phony gen.c\n"
                  "build prog.exe: link main.o part.o gen.o\n"
                  "build build.ninja: configure | ../conf.txt ../VERSION\n"
                  "%sdefault prog.exe\n",
                  exe, gen_folder, conf_folder, cc, more);
    Sleep(TICK);
    ok = write_file(stamp, "", 0);
    free(stamp);
    stamp = np_join(p->build, "build.ninja");
    ok = write_file(stamp, text, strlen(text)) && ok;
    free(stamp);
    free(text);
    free(exe);
    return ok;
}

static Project project(Test *t, const char *name, const char *cc, const char *gen_folder, const char *conf_folder)
{
    Project p;
    char *sub;
    bool ok;
    p.dir = np_join(t->tmp, name);
    p.build = np_join(p.dir, "build");
    ok = make_dir(p.dir) && make_dir(p.build);
    sub = np_join(p.dir, "a header");
    ok = make_dir(sub) && ok;
    free(sub);
    sub = np_join(p.build, "CMakeFiles");
    ok = make_dir(sub) && ok;
    free(sub);
    ok = put(&p, "main.c", MAIN_C) && put(&p, "part.c", PART_C) && put(&p, "a header\\part.h", PART_H) &&
         put(&p, "value.txt", "2\n") && put(&p, "conf.txt", "x\n") && put(&p, "VERSION", "v1\n") && ok;
    if (!put_manifest(&p, cc, gen_folder, conf_folder, "") || !ok) util_die("the small build cannot be written");
    return p;
}

static void project_free(Project *p)
{
    free(p->dir);
    free(p->build);
}

/* Runs ninja; with step, the save happens while a stand-in waits. NULL when the build worked, else a text to free. */
static char *build_it(const Project *p, const char *save_name, const char *save_text)
{
    static const char *const ARGV[] = {"ninja"};
    ProcSpawnOptions opt = {0};
    ProcChild ch = {0};
    char *err = NULL, *why = NULL;
    Sleep(TICK);
    opt.cwd = p->build;
    opt.creation_flags = CREATE_NO_WINDOW;
    opt.show_window = -1;
    opt.std_nul = true;
    opt.kill_tree_on_close = true;
    if (!proc_spawn(ARGV, 1, &opt, &ch, &err, NULL)) return err ? err : util_xstrdup("ninja does not start");
    if (save_name) {
        char *mark = np_join(p->build, "read"), *saved = np_join(p->build, "saved");
        if (!wait_for(mark) || !put(p, save_name, save_text) || !write_file(saved, "", 0))
            why = util_xstrdup("the stand-in did not read its file");
        free(mark);
        free(saved);
    }
    if (!proc_wait(&ch, 120000)) {
        proc_kill(&ch);
        if (!why) why = util_xstrdup("ninja takes too long");
    }
    if (!why && ch.code != 0) why = np_fmt("ninja ended with code %lu", (unsigned long)ch.code);
    proc_close(&ch);
    return why;
}

/* The list of prog.exe; *why gets a text when there is none. */
static bool list_it(const Project *p, BuildInputs *in, char **why)
{
    *why = NULL;
    return build_inputs_collect(p->dir, p->build, "prog.exe", in, why);
}

/* "I main.c, U part.c, ...": the names and marks alone. */
static char *marks(const BuildInputs *in)
{
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; i < in->n; i++) sb_printf(&sb, "%s%c %s", i ? ", " : "", in->v[i].unsure ? 'U' : 'I', in->v[i].path);
    return sb_take(&sb);
}

/* Builds (with a save in the middle when save_name is given), lists, and compares names and marks. */
static void expect_marks(Test *t, const Project *p, const char *save_name, const char *save_text, const char *want,
                         const char *what)
{
    char *why = build_it(p, save_name, save_text), *got = NULL;
    BuildInputs in = {0};
    if (!why && list_it(p, &in, &why)) {
        got = marks(&in);
        if (strcmp(got, want) != 0) why = util_xstrdup(got);
    }
    check(t, !why, why, "%s", what);
    build_inputs_free(&in);
    free(got);
    free(why);
}

#define ALL_SURE "I a header/part.h, I conf.txt, I main.c, I part.c, I value.txt"

/* How many lines of a and b differ, and in *which the last such path; the two must list the same paths. */
static int differences(const BuildInputs *a, const BuildInputs *b, const char **which)
{
    int n = 0;
    *which = "";
    if (a->n != b->n) return -1;
    for (size_t i = 0; i < a->n; i++) {
        if (strcmp(a->v[i].path, b->v[i].path) != 0) return -1;
        if (strcmp(a->v[i].hex, b->v[i].hex) == 0 && a->v[i].unsure == b->v[i].unsure) continue;
        n++;
        *which = b->v[i].path;
    }
    return n;
}

/* Overwrites part of a file of the build folder, or cuts it at that place when text is NULL. */
static bool damage(const Project *p, const char *name, long at, const char *text)
{
    char *path = np_join(p->build, name);
    NpBytes b = {0};
    char *err = NULL;
    bool ok = np_read_bytes(path, &b, &err);
    size_t place = at < 0 ? b.n - (size_t)-at : (size_t)at;
    if (ok && text) memcpy(b.b + place, text, strlen(text));
    ok = ok && write_file(path, b.b, text ? b.n : place);
    np_bytes_free(&b);
    free(err);
    free(path);
    return ok;
}

static void refused(Test *t, const Project *p, const char *part, const char *what)
{
    BuildInputs in = {0};
    char *why = NULL;
    bool got = list_it(p, &in, &why);
    check(t, !got && why && strstr(why, part), why ? why : "it was accepted", "refused: %s", what);
    build_inputs_free(&in);
    free(why);
}

static void section_build(Test *t)
{
    Project a = project(t, "one build", "", "", ""), b = project(t, "caf\xC3\xA9 menu", "", "", "");
    BuildInputs first = {0}, other = {0}, again = {0};
    char *file = np_join(t->tmp, "inputs.txt"), *text = NULL, *why = NULL, *err = NULL;
    const char *which = "";
    bool ok;

    expect_marks(t, &a, NULL, NULL, ALL_SURE,
                 "a build lists its sources, the header, what the generator and the configure read, and nothing else");
    ok = list_it(&a, &first, &why);
    check(t, ok && first.nprograms == 1 && strcmp(first.programs[0].path, "prog.exe") == 0, why, "it names the finished program");
    free(why);
    why = build_it(&b, NULL, NULL);
    ok = !why && list_it(&b, &other, &why);
    check(t, ok && differences(&first, &other, &which) == 0 && strcmp(first.options, other.options) == 0, why ? why : which,
          "the same project in a folder with an accented letter gives the same files, hashes and options");
    free(why);

    /* the file itself */
    strcpy(first.patch_id, "patch-1");
    {
        char *name = np_fmt("%s", file);
        FILETIME none = {0}, now = {0};
        wchar_t *w = wide(name);
        HANDLE h;
        ok = build_inputs_write(file, &first);
        text = np_read_text(file);
        h = CreateFileW(w, FILE_WRITE_ATTRIBUTES | GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        none.dwHighDateTime = 30000000; /* an old time: a second write would replace it */
        SetFileTime(h, NULL, NULL, &none);
        CloseHandle(h);
        ok = build_inputs_write(file, &first) && ok;
        h = CreateFileW(w, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        GetFileTime(h, NULL, NULL, &now);
        CloseHandle(h);
        check(t, ok && now.dwHighDateTime == none.dwHighDateTime, NULL, "an unchanged list is not written again");
        free(w);
        free(name);
    }
    ok = build_inputs_read(file, &again, &err);
    check(t, ok && differences(&first, &again, &which) == 0 && strcmp(again.patch_id, "patch-1") == 0 &&
                 strcmp(again.options, first.options) == 0 && again.nprograms == 1 &&
                 strcmp(again.programs[0].hex, first.programs[0].hex) == 0,
          err, "what is read back is what was written");
    build_inputs_free(&again);
    free(err);
    {
        static const char *const WHAT[] = {"without its E line", "cut off in its last line", "with another count",
                                           "with a hash that is too short", "with a line after its end",
                                           "with its files out of order"};
        for (size_t i = 0; i < N(WHAT); i++) {
            char *bad = util_xstrdup(text ? text : ""), *at = strstr(bad, "\nE\t"), *swap;
            err = NULL;
            if (!at) at = bad;
            if (i == 0) at[1] = '\0';
            if (i == 1) bad[strlen(bad) - 1] = '\0';
            if (i == 2) at[3]++;
            if (i == 3) memmove(bad + 25, bad + 26, strlen(bad + 25));
            if (i == 4) {
                swap = np_fmt("%sI\t%s\tz\n", bad, first.options);
                free(bad);
                bad = swap;
            }
            if (i == 5 && (swap = strstr(bad, "\tconf.txt")) != NULL) swap[1] = 'z';
            ok = write_file(file, bad, strlen(bad)) && !build_inputs_read(file, &again, &err) && err;
            check(t, ok, NULL, "refused: a list %s", WHAT[i]);
            free(bad);
            free(err);
        }
    }

    /* an edit and a build */
    put(&a, "part.c", "/* a remark about the part */\n#include \"part.h\"\nint part(void)   { return PART; }\n");
    why = build_it(&a, NULL, NULL);
    ok = !why && list_it(&a, &again, &why);
    check(t, ok && differences(&first, &again, &which) == 0, why ? why : which, "another comment changes no line");
    build_inputs_free(&again);
    free(why);
    put(&a, "a header\\part.h", "#ifndef PART_H\n#define PART_H\n#define PART 5\nint part(void);\n#endif\n");
    why = build_it(&a, NULL, NULL);
    ok = !why && list_it(&a, &again, &why);
    check(t, ok && differences(&first, &again, &which) == 1 && strcmp(which, "a header/part.h") == 0, why ? why : which,
          "an edit of the header changes the header's line alone, though the generator that reads it left its output alone");
    build_inputs_free(&again);
    free(why);
    put(&a, "value.txt", "2\nanother remark\n");
    expect_marks(t, &a, NULL, NULL, ALL_SURE, "an edit that the generator turns into the same output leaves nothing unsure");
    put(&a, "VERSION", "v2\n");
    why = NULL;
    ok = list_it(&a, &again, &why);
    check(t, ok && differences(&first, &again, &which) == 2, why ? why : which, "VERSION is not listed");
    build_inputs_free(&again);
    free(why);

    /* files that changed after the build read them */
    put(&a, "main.c", MAIN_C);
    {
        char *got = NULL;
        why = NULL;
        if (list_it(&a, &again, &why)) got = marks(&again);
        check(t, got && strcmp(got, "I a header/part.h, I conf.txt, U main.c, I part.c, I value.txt") == 0, why ? why : got,
              "unsure: a source saved after the build");
        build_inputs_free(&again);
        free(got);
        free(why);
    }
    expect_marks(t, &a, NULL, NULL, ALL_SURE, "the next build makes it sure again");
    {
        /* an older copy in the place of a source, with the copy's old time: ninja sees no change */
        char *from = np_join(a.dir, "older.c"), *to = np_join(a.dir, "main.c");
        wchar_t *wf = wide(from), *wt = wide(to);
        FILETIME old = {0, 30000000};
        HANDLE h;
        put(&a, "older.c", "int main(void) { return 9; }\n");
        h = CreateFileW(wf, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
        SetFileTime(h, NULL, NULL, &old);
        CloseHandle(h);
        MoveFileExW(wf, wt, MOVEFILE_REPLACE_EXISTING);
        expect_marks(t, &a, NULL, NULL, "I a header/part.h, I conf.txt, U main.c, I part.c, I value.txt",
                     "unsure: a source replaced by a file with an older time");
        free(from);
        free(to);
        free(wf);
        free(wt);
    }
    {
        Project slow = project(t, "slow compile", "$self --cc .", "", ""), gen = project(t, "slow generator", "", ".", "");
        Project conf = project(t, "slow configure", "", "", ".");
        expect_marks(t, &slow, "part.c", PART_C, "I a header/part.h, I conf.txt, I main.c, U part.c, I value.txt",
                     "unsure: a source saved while its own compile ran");
        expect_marks(t, &gen, "value.txt", "3\n", "I a header/part.h, I conf.txt, I main.c, I part.c, U value.txt",
                     "unsure: a file saved while the generator that reads it ran");
        why = build_it(&conf, NULL, NULL); /* the next build runs the configure, for the edit of conf.txt */
        free(why);
        put(&conf, "conf.txt", "y\n");
        expect_marks(t, &conf, "conf.txt", "z\n", "I a header/part.h, U conf.txt, I main.c, I part.c, I value.txt",
                     "unsure: a file saved while the configure ran");
        project_free(&conf);
        project_free(&slow);
        project_free(&gen);
    }

    /* builds it cannot read */
    {
        static const struct {
            const char *file;
            long at; /* from the end when negative */
            const char *text, *says, *what;
        } CASES[] = {
            {".ninja_deps", -6, NULL, "middle of a record", "a dependency log that is cut off"},
            {".ninja_deps", 12, "\5", "version 4", "a dependency log of another version"},
            {".ninja_deps", 16, "", "no record", "a dependency log without the record of a compile"},
            {".ninja_log", -6, NULL, "middle of a record", "a build log that is cut off"},
            {".ninja_log", 13, "5", "version 7", "a build log of another version"},
            {".ninja_log", 15, "x", "damaged", "a build log with a line that is no record"},
        };
        for (size_t i = 0; i < N(CASES); i++) {
            char *path = np_join(a.build, CASES[i].file), *whole_err = NULL;
            NpBytes whole = {0};
            bool cut = CASES[i].text && !*CASES[i].text;
            np_read_bytes(path, &whole, &whole_err);
            ok = damage(&a, CASES[i].file, CASES[i].at, cut ? NULL : CASES[i].text);
            if (ok) refused(t, &a, CASES[i].says, CASES[i].what);
            else check(t, false, whole_err, "refused: %s", CASES[i].what);
            write_file(path, whole.b, whole.n);
            np_bytes_free(&whole);
            free(whole_err);
            free(path);
        }
    }
    {
        static const struct {
            const char *more, *says, *what;
        } CASES[] = {
            {"strange thing\n", "does not know", "a statement that is not ninja's"},
            {"x = $(y)\n", "unknown use of $", "an unknown use of $"},
            {"build other.o: nothing ../main.c\n", "is not there", "a rule that nobody wrote"},
            {"build main.o: cc ../part.c\n", "two commands", "two commands for one file"},
        };
        for (size_t i = 0; i < N(CASES); i++) {
            put_manifest(&b, "", "", "", CASES[i].more);
            refused(t, &b, CASES[i].says, CASES[i].what);
        }
        put_manifest(&b, "", "", "", "");
        put(&b, "build\\main.o", "x");
        refused(t, &b, "another build", "a record of another build of the object");
    }
    build_inputs_free(&first);
    build_inputs_free(&other);
    project_free(&a);
    project_free(&b);
    free(text);
    free(file);
}

/* ---- reach ---- */

/* The shared character files of r, one after the other. */
static char *shared_list(const CharReach *r)
{
    const char *path, *why;
    StrBuf sb;
    sb_init(&sb);
    for (size_t i = 0; (path = char_reach_shared_file(r, i, &why)); i++) sb_printf(&sb, "%s%s", i ? " " : "", path);
    return sb_take(&sb);
}

/* A made-up tree: a shared file, the list of calls, the port's edits and characters 05 and 07. */
typedef struct {
    const char *what;
    const char *game, *calls, *edits, *own; /* own: src/pls07_00.c; NULL: calls and edits missing, own as in DEFAULT_OWN */
    const char *want;                       /* the shared files, or a part of the error after a '!' */
} Tree;

static void tree(Test *t, const Tree *c)
{
    static const char DEFAULT_OWN[] = "void pls07_00_set( void )\n{\n}\n";
    const char *const files[][2] = {
        {"include/pl05_def.h", "#define PL05_GO()\tpls05_01_set( 1 )\n"},
        {"ports/port/data/edits.tsv", c->edits ? c->edits : ""},
        {"src/game.c", c->game},
        {"src/pls05_01.c", "int pls05_01_tbl[2] ;\nvoid pls05_01_set( int a )\n{\n\tif( a ) pls05_02_set() ;\n}\n"},
        {"src/pls05_02.c", "static void part( void ) { }\nvoid pls05_02_set( void )\n{\n\tpart() ;\n}\n"},
        {"src/pls07_00.c", c->own ? c->own : DEFAULT_OWN},
        {"tests/character_calls.txt", c->calls},
    };
    static const char *const FOLDERS[] = {"include", "ports", "ports/port", "ports/port/data", "src", "tests"};
    char *root = np_join(t->tmp, "reach"), *err = NULL, *got = NULL;
    BuildInput in[N(files)];
    BuildInputs built = {0};
    CharReach *r = NULL;
    bool ok = make_dir(root);
    memset(in, 0, sizeof in);
    for (size_t i = 0; i < N(FOLDERS); i++) {
        char *dir = np_join(root, FOLDERS[i]);
        ok &= make_dir(dir);
        free(dir);
    }
    built.v = in;
    for (size_t i = 0; i < N(files); i++) {
        char *path = np_join(root, files[i][0]);
        if (files[i][1]) ok &= write_file(path, files[i][1], strlen(files[i][1]));
        if (i + 1 < N(files)) in[built.n++].path = (char *)(uintptr_t)files[i][0];
        free(path);
    }
    if (ok) r = char_reach_new(root, &built, &err);
    if (r) got = shared_list(r);
    if (c->want[0] == '!') check(t, err && strstr(err, c->want + 1), err ? err : got, "refused: %s", c->what);
    else check(t, got && strcmp(got, c->want) == 0, err ? err : got, "%s: %s", *c->want ? "shared" : "not shared", c->what);
    char_reach_free(r);
    free(got);
    free(err);
    np_rmtree(root);
    free(root);
}

/* The files git tracks here that a build of the game could read. */
static BuildInputs tracked_sources(const char *root)
{
    const char *argv[] = {"git", "-C", root, "-c", "core.quotepath=off", "ls-files", "--", "src", "include", "ports/port"};
    BuildInputs in = {0};
    ProcResult res = {0};
    VEC(BuildInput) v = {0};
    if (!proc_run(argv, N(argv), NULL, &res, NULL, NULL)) return in;
    for (char *p = res.code == 0 ? res.out : NULL, *eol; p && (eol = strchr(p, '\n')); p = eol + 1) {
        BuildInput one = {0};
        one.path = util_xstrndup(p, (size_t)(eol - p));
        VEC_PUSH(&v, one);
    }
    proc_result_free(&res);
    in.v = v.v;
    in.n = v.n;
    return in;
}

#define CALL_LINE "src/game.c\tgo\tpls05_01_set\t05\ttype == 5\n"

static void section_reach(Test *t)
{
    static const struct {
        const char *path;
        int id;
    } FAMILY[] = {
        {"src/s_pl05.c", 0x05},      {"src/pls1e_00b.c", 0x1e},  {"src/shl2d_00.c", 0x2d},
        {"include/pl05_def.h", 0x05}, {"include/shl0b_00.h", 0x0b}, {"ports/port/game/shl23_00_host.c", 0x23},
        {"src/s_pl3a.c", 0x3a},      {"src/s_pl3b.c", -1},       {"src/set08_00.c", -1},
        {"src/dm08_00.c", -1},       {"src/at03_ef0.c", -1},     {"src/s_play.c", -1},
        {"src/pl_dmg.c", -1},        {"include/pl_def.h", -1},   {"src/s_pl0A.c", -1},
    };
    static const char *const SHARED[] = {"src/pl_dmg.c",   "src/pls38_02.c", "src/pls28_00.c",     "src/shl04_04.c",
                                         "src/shl2c_03.c", "src/s_pl27.c",   "src/pls03_mirror.c", "src/s_pl03.c",
                                         "src/no_such_file.c", "src/pls05_99.c"};
    static const char *const OWN[] = {"src/s_pl05.c", "src/pls05_01.c", "src/s_pl1c.c", "src/s_pl2d.c", "src/pls19_00.c"};
    static const struct {
        int id, uses;
        bool want;
    } USES[] = {{0x1d, 0x1c, true}, {0x39, 0x07, true}, {0x3a, 0x10, true}, {0x2b, 0x2c, true}, {0x05, 0x05, true}, {0x05, 0x00, false}};
    static const Tree TREES[] = {
        {"a declaration", "extern void pls05_01_set( int a ) ;\nvoid go( void ) { extern int pls05_01_tbl[] ; }\n", NULL, NULL, NULL, ""},
        {"a call that is not listed, and what the called file calls", "void go( void ) { pls05_01_set( 1 ) ; }\n", NULL, NULL, NULL,
         "src/pls05_01.c src/pls05_02.c"},
        {"a listed call", "void go( int type )\n{\n\tif( type == 5 ) pls05_01_set( 1 ) ;\n}\n", CALL_LINE, NULL, NULL, ""},
        {"a second call in a function with one listed",
         "void go( int type )\n{\n\tif( type == 5 ) pls05_01_set( 1 ) ;\n\tpls05_01_set( 2 ) ;\n}\n", CALL_LINE, NULL, NULL,
         "src/pls05_01.c src/pls05_02.c"},
        {"the same call in another function",
         "void go( int type ) { if( type == 5 ) pls05_01_set( 1 ) ; }\nvoid come( int type ) { if( type == 5 ) pls05_01_set( 1 ) ; }\n",
         CALL_LINE, NULL, NULL, "src/pls05_01.c src/pls05_02.c"},
        {"a table", "void ( *tbl[] )( void ) = { pls07_00_set } ;\n", NULL, NULL, NULL, "src/pls07_00.c"},
        {"an address", "void ( *at )( void ) = pls07_00_set ;\n", NULL, NULL, NULL, "src/pls07_00.c"},
        {"a variable", "int go( void ) { return pls05_01_tbl[0] ; }\n", NULL, NULL, NULL, "src/pls05_01.c src/pls05_02.c"},
        {"another name for a function", "void go( void ) { extern void it( void ) __asm__( \"_pls07_00_set\" ) ; it() ; }\n", NULL, NULL, NULL,
         "src/pls07_00.c"},
        {"a call after a comment mark inside a string", "void go( void ) { f( \"/*\" ) ; pls07_00_set() ; }\n/* */\n", NULL, NULL, NULL,
         "src/pls07_00.c"},
        {"a call in a comment", "/* pls07_00_set() ; */\nvoid go( void ) { } // pls07_00_set() ;\n", NULL, NULL, NULL, ""},
        {"a name pasted together", "#define GO( n )\tpls07_##n##_set()\nvoid go( void ) { GO( 00 ) ; }\n", NULL, NULL, NULL,
         "src/pls07_00.c"},
        {"a name pasted by a macro given to a macro",
         "#define GO( n )\tpls07_##n##_set() ;\n#define ALL( F )\tF( 00 ) F( 01 )\nvoid go( void ) { ALL( GO ) }\n", NULL, NULL, NULL,
         "src/pls07_00.c"},
        {"a name that a macro given to a macro could make and does not",
         "#define GO( n )\tpls07_##n##_set() ;\n#define ALL( F )\tF( 01 )\nvoid go( void ) { ALL( GO ) }\n", NULL, NULL, NULL, ""},
        {"a header, not what its macros could call", "#include \"pl05_def.h\"\n", NULL, NULL, NULL, "include/pl05_def.h"},
        {"a call by a header's macro", "#include \"pl05_def.h\"\nvoid go( void ) { PL05_GO() ; }\n", NULL, NULL, NULL,
         "include/pl05_def.h src/pls05_01.c src/pls05_02.c"},
        {"a call in an #else", "#if A\nvoid go( int a ) {\n#else\nvoid go( void ) {\n\tpls07_00_set() ;\n#endif\n}\n", NULL, NULL, NULL,
         "src/pls07_00.c"},
        {"a call in a file whose braces do not add up", "#if A\n}\n#endif\nvoid go( void ) { }\n}\nvoid come( void ) { pls07_00_set() ; }\n",
         NULL, NULL, NULL, "src/pls07_00.c"},
        {"a call that an edit of the port adds", "void go( void )\n{\n\tstop() ;\n}\n", NULL,
         "game\tgo\tstop() ;\tstop() ; pls07_00_set() ;\t1\n", NULL, "src/pls07_00.c"},
        {"an edit of the port that keeps a listed call", "void go( int type )\n{\n\tif( type == 5 ) pls05_01_set( 1 ) ;\n}\n", CALL_LINE,
         "game\tgo\tpls05_01_set( 1 ) ;\tpls05_01_set( 2 ) ;\t1\n", NULL, ""},
        {"a file that defines things by a macro", "void go( void ) { }\n", NULL, NULL, "MAKE( 00 )\n", "src/pls07_00.c"},
        {"a file whose braces do not add up", "void go( void ) { }\n", NULL, NULL, "void pls07_00_set( void ) { {\n}\n", "src/pls07_00.c"},
        {"a listed call without its guard", "void go( int type )\n{\n\tpls05_01_set( 1 ) ;\n}\n", CALL_LINE, NULL, NULL,
         "!character_calls.txt:1: its guard no longer"},
        {"a listed call whose guard comes after it", "void go( int type )\n{\n\tpls05_01_set( 1 ) ;\n\tif( type == 5 ) stop() ;\n}\n",
         CALL_LINE, NULL, NULL, "!character_calls.txt:1: its guard no longer"},
        {"a listed call that is gone", "void go( int type ) { }\n", "# calls\n\n" CALL_LINE, NULL, NULL,
         "!character_calls.txt:3: this call is no longer"},
        {"a line for another character", "void go( int type ) { if( type == 5 ) pls05_01_set( 1 ) ; }\n",
         "src/game.c\tgo\tpls05_01_set\t07\ttype == 5\n", NULL, NULL, "!character_calls.txt:1: its characters"},
        {"a line that lacks a field", "void go( void ) { }\n", "src/game.c\tgo\tpls05_01_set\t05\n", NULL, NULL,
         "!character_calls.txt:1: not five"},
    };
    char *root = np_repo_root(), *err = NULL;
    BuildInputs in = tracked_sources(root);
    double t0;
    CharReach *r;

    for (size_t i = 0; i < N(FAMILY); i++) {
        int id = char_reach_family(FAMILY[i].path);
        if (FAMILY[i].id < 0) check(t, id == -1, NULL, "no character's by its name: %s", FAMILY[i].path);
        else check(t, id == FAMILY[i].id, NULL, "a file of %02x by its name: %s", FAMILY[i].id, FAMILY[i].path);
    }
    for (size_t i = 0; i < N(TREES); i++) tree(t, &TREES[i]);

    t0 = np_time();
    r = char_reach_new(root, &in, &err);
    t->reach_time = np_time() - t0;
    check(t, r && in.n > 1000, err, "this checkout: its sources and tests/character_calls.txt are read");
    if (r && in.n > 1000) {
        const char *path, *why;
        for (size_t i = 0; i < N(SHARED); i++) check(t, char_reach_shared(r, SHARED[i]), NULL, "shared: %s", SHARED[i]);
        for (size_t i = 0; i < N(OWN); i++) check(t, !char_reach_shared(r, OWN[i]), NULL, "one character's: %s", OWN[i]);
        for (size_t i = 0; i < N(USES); i++) {
            bool out[CHAR_REACH_CHARS];
            char_reach_chars(r, USES[i].id, out);
            check(t, out[USES[i].uses] == USES[i].want, NULL, "%02x %s files of %02x", USES[i].id,
                  USES[i].want ? "uses" : "does not use", USES[i].uses);
        }
        for (size_t i = 0; (path = char_reach_shared_file(r, i, &why)); i++) note(t, path, why);
        for (int c = 0; c < CHAR_REACH_CHARS; c++) {
            bool out[CHAR_REACH_CHARS];
            char_reach_chars(r, c, out);
            for (int o = 0; o < CHAR_REACH_CHARS; o++) {
                char a[8], b[8];
                snprintf(a, sizeof a, "%02x", (unsigned)c & 0xff);
                snprintf(b, sizeof b, "%02x", (unsigned)o & 0xff);
                if (o != c && out[o]) note(t, a, b);
            }
        }
    }
    char_reach_free(r);
    build_inputs_free(&in);
    free(err);
    free(root);
}

/* ---- the program ---- */

static const struct {
    const char *name;
    void (*run)(Test *t);
} SECTIONS[] = {
    {"hash", section_hash},
    {"build", section_build},
    {"reach", section_reach},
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

    if (argc > 1 && (strcmp(argv[1], "--gen") == 0 || strcmp(argv[1], "--cc") == 0 || strcmp(argv[1], "--configure") == 0 ||
                     strcmp(argv[1], "--version") == 0))
        return stand_in(argc, argv);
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
        if (c->note) fprintf(f, "- %s\n", c->name);
        else fprintf(f, "[%s] %s\n", c->ok ? "PASS" : "FAIL", c->name);
        if (!c->ok && c->detail) fprintf(f, "       %s\n", c->detail);
    }
    vpath = np_join(repo, "VERSION");
    version = np_read_text(vpath);
    if (version) version[strcspn(version, "\r\n")] = '\0';
    fprintf(f, "\n## Run metadata\n\nstarted (UTC): %s\nended (UTC): %s\nduration: %.1f s\nmod version: %s\nscratch folder: %s\n",
            start, end, np_time() - t0, version ? version : "?", t.tmp);
    if (t.reach_time > 0) fprintf(f, "reading this checkout's sources: %.2f s\n", t.reach_time);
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
