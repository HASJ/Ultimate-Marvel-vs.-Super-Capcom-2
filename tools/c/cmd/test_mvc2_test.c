/* test_mvc2_test: end-to-end check of the one way to test (docs/superpowers/specs/2026-12-24-one-way-to-test-design.md),
 * on files it writes itself in a scratch folder; reach reads this checkout's sources as well.
 *
 *   test_mvc2_test [--report FILE] [SECTION ...]
 *
 * The sections (SECTIONS, at the end) are
 *   hash    the hash of a file, exact and as code (lib/code_hash.c)
 *   build   what a program was made from (lib/build_inputs.c), on small builds by the installed ninja and gcc
 *   reach   which files are one character's own (lib/char_reach.c), on this checkout's sources and on a few made-up files
 *   stand   the registry, the store, and need, run and show of mvc2_test.exe beside this program, on a made-up repository
 *   cpu     the processor time of a started program and its limits (lib/proc.c), on copies of this program
 *   game    probe of mvc2_test.exe and the run folder of a game (lib/game_run.c, lib/test_probe.c), on that repository
 *           with a copy of this program as the game
 *   measure measurements, the game's self-checks and a runner's suites as registered tests (lib/test_run_parts.c,
 *           lib/test_rows.c), with that stand-in and the built measure_movelists; reads this checkout's registry too
 *   refuse  the reasons for a run that is redundant or too long, flaky parts, the queue, the log, the room for traces, and new,
 *           on that repository (lib/test_run_time.c, lib/test_run_new.c, lib/test_store_notes.c)
 *   traced  suites whose inputs are what they read, on that repository with a copy of this program as their runner
 *   reads   the lists that the built tools_c_tests and move_editor_tests write of this checkout's files (tests/runner_reads.c)
 *   gate    the suite runners and the game's self-checks start through mvc2_test only (tests/runner.c, port/sdl/checks.c),
 *           on the built runners and the installed game, which plays a few seconds
 * Those named run, in the table's order; none named runs all. A new section is a function and a row of the table, and a name in
 * one of the tests that run them: tests/registry/front-door.txt, front-door-cpu.txt, front-door-sources.txt, gate.txt.
 *
 * It ends with a report of two sections: results (the same every run: no check may name a scratch path or a time) and run
 * metadata (times, folders). Exit codes: 0 every check passed, 1 a check failed, 2 a usage error. Windows only.
 *
 * It is also the commands of those small builds, which are not for other use (stand_in):
 *   test_mvc2_test --gen IN OUT [FOLDER]       a generator that leaves OUT alone when it holds its text already
 *   test_mvc2_test --cc FOLDER gcc ARG ...     a compiler that takes long
 *   test_mvc2_test --configure [FOLDER]        the configure: writes build.ninja again
 *   test_mvc2_test --hold FOLDER               the script of a test that takes long
 *   test_mvc2_test --cpu WHAT [VALUE]          a program that uses processor time, or none (cpu_child)
 *   test_mvc2_test --queue [--all] PROGRAM ARG ...   the queue of the PC (queue_stand_in)
 *   test_mvc2_test --log STORE N               writes N lines into the log of a store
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
#include "game_run.h"
#include "input_log.h"
#include "netplay_test.h"
#include "pl_dat_build.h"
#include "proc.h"
#include "sha256.h"
#include "test_files.h"
#include "test_inputs.h"
#include "test_registry.h"
#include "test_rows.h"
#include "test_store.h"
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

static void remove_file(const char *path)
{
    wchar_t *w = wide(path);
    DeleteFileW(w);
    free(w);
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

static int cpu_child(const char *what, const char *value);
static int queue_stand_in(int argc, char **argv);
static int suites_stand_in(int argc, char **argv);
static int lists_stand_in(int argc, char **argv);
static int log_stand_in(const char *store, int lines);
typedef struct World World;
static void set_times(const World *w, const char *test_part, double seconds, double cpu);
static size_t logged(const World *w, const char *test, const char *kind, const char *reason, bool *whole);

/* The program as ccache: it runs the command behind the settings (NAME=VALUE). */
static int ccache_stand_in(int argc, char **argv)
{
    ProcResult r = {0};
    char *err = NULL;
    int i = 1, code;
    while (i < argc && strchr(argv[i], '=')) i++;
    if (i == argc || !proc_run((const char *const *)argv + i, (size_t)(argc - i), NULL, &r, &err, NULL)) return 1;
    fputs(r.err, stderr);
    code = r.code;
    proc_result_free(&r);
    return code;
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
    if (strcmp(argv[1], "--hold") == 0 && argc == 3) return let_the_test_save(argv[2]) ? 0 : 1;
    if (strcmp(argv[1], "--queue") == 0) return queue_stand_in(argc, argv);
    if (strcmp(argv[1], "--log") == 0 && argc == 4) return log_stand_in(argv[2], atoi(argv[3]));
    if (strcmp(argv[1], "--cpu") == 0 && argc >= 3) return cpu_child(argv[2], argc > 3 ? argv[3] : "");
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
                  "rule cc\n  command = $LAUNCHER$compiler $FLAGS -MD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n"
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

/* Runs ninja for one target, or for the default when it is NULL; with save_name, the save happens while a stand-in waits.
 * NULL when the build worked, else a text to free. */
static char *build_target(const Project *p, const char *target, const char *save_name, const char *save_text)
{
    const char *const argv[] = {"ninja", target};
    ProcSpawnOptions opt = {0};
    ProcChild ch = {0};
    char *err = NULL, *why = NULL;
    Sleep(TICK);
    opt.cwd = p->build;
    opt.creation_flags = CREATE_NO_WINDOW;
    opt.show_window = -1;
    opt.std_nul = true;
    opt.kill_tree_on_close = true;
    if (!proc_spawn(argv, target ? 2 : 1, &opt, &ch, &err, NULL)) return err ? err : util_xstrdup("ninja does not start");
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

static char *build_it(const Project *p, const char *save_name, const char *save_text)
{
    return build_target(p, NULL, save_name, save_text);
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
    for (size_t i = 0; i < in->n; i++)
        sb_printf(&sb, "%s%c %s", i ? ", " : "", in->v[i].unsure ? 'U' : in->v[i].spare ? 'N' : 'I', in->v[i].path);
    return sb_take(&sb);
}

/* Lists, and compares names and marks. why: the error of the build before it, or NULL; freed here. */
static void expect_list(Test *t, const Project *p, char *why, const char *want, const char *what)
{
    char *got = NULL;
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

/* The same after a build, with a save in the middle when save_name is given. */
static void expect_marks(Test *t, const Project *p, const char *save_name, const char *save_text, const char *want,
                         const char *what)
{
    expect_list(t, p, build_it(p, save_name, save_text), want, what);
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
        if (strcmp(a->v[i].hex, b->v[i].hex) == 0 && a->v[i].unsure == b->v[i].unsure && a->v[i].spare == b->v[i].spare) continue;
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

/* Files whose change time alone is newer than the build. */
static void build_change_times(Test *t)
{
    static const char NOTHING_KNOWN[] = "U a header/part.h, U conf.txt, I main.c, I part.c, I value.txt";
    static const char OTHER_PART[] = "#include \"part.h\"\nint part(void) { return PART + 1; }\n";
    Project p = project(t, "links", "", "", "");
    char *header = np_join(p.dir, "a header\\part.h"), *link = np_join(p.dir, "link.h"), *conf = np_join(p.dir, "conf.txt");
    char *part = np_join(p.dir, "part.c"), *kept = np_join(p.dir, "kept.c"), *copy = np_join(p.dir, "copy.c"), *facts = np_join(p.build, "build_inputs_runs.txt");
    wchar_t *wheader = wide(header), *wlink = wide(link), *wconf = wide(conf), *wpart = wide(part), *wkept = wide(kept),
            *wcopy = wide(copy);
    NpBytes whole = {0};
    char *why, *err = NULL;

    /* a change seen by the first list, and then hidden: CopyFile gives the copy both old times */
    put(&p, "copy.c", OTHER_PART);
    why = build_it(&p, NULL, NULL);
    put(&p, "part.c", "int part(void);\nint part(void) { return 7; }\n");
    expect_list(t, &p, why, "I a header/part.h, I conf.txt, I main.c, U part.c, I value.txt", "a source saved before the first list: unsure");
    CopyFileW(wcopy, wpart, FALSE);
    expect_list(t, &p, NULL, "I a header/part.h, I conf.txt, I main.c, U part.c, I value.txt",
                "then an older source copied over it, with every old time: still unsure");
    put(&p, "part.c", PART_C);
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "saved and built before the hard links: sure");
    Sleep(TICK);
    if (!CreateHardLinkW(wlink, wheader, NULL)) check(t, false, NULL, "a hard link can be made");
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "a hard link to a header, made after the build: sure after the next build");
    Sleep(TICK);
    DeleteFileW(wlink);
    put(&p, "part.c", OTHER_PART);
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "the link removed and a source that reads the header edited: sure after the build");
    Sleep(TICK);
    SetFileAttributesW(wconf, FILE_ATTRIBUTE_NOT_CONTENT_INDEXED);
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "another attribute on a file that the configure read: sure");

    /* the facts of the builds before, damaged, gone and back */
    Sleep(TICK);
    if (!CreateHardLinkW(wlink, wheader, NULL)) check(t, false, NULL, "a second hard link can be made");
    np_read_bytes(facts, &whole, &err);
    check(t, whole.n > 200, err, "the build folder keeps what each command read");
    if (whole.n > 200) {
        whole.b[whole.n / 2] ^= 1;
        write_file(facts, whole.b, whole.n);
        whole.b[whole.n / 2] ^= 1;
        expect_list(t, &p, NULL, NOTHING_KNOWN, "a hard link, and what the builds before read is damaged: unsure");
        remove_file(facts);
        expect_list(t, &p, NULL, NOTHING_KNOWN, "a hard link, and what the builds before read is gone: unsure");
        write_file(facts, whole.b, whole.n);
        expect_list(t, &p, NULL, ALL_SURE, "a hard link, and it is back: sure");
    }

    /* the list before had this content, but the compile has run again since and read another */
    CopyFileW(wpart, wkept, FALSE);
    CopyFileW(wpart, wcopy, FALSE);
    put(&p, "part.c", PART_C);
    why = build_target(&p, "part.o", NULL, NULL);
    Sleep(TICK);
    if (!MoveFileExW(wkept, wpart, MOVEFILE_REPLACE_EXISTING) && !why) why = util_xstrdup("the old source cannot be put back");
    if (why) check(t, false, why, "an old source can be put back");
    free(why);
    expect_marks(t, &p, NULL, NULL, "I a header/part.h, I conf.txt, I main.c, U part.c, I value.txt",
                 "a source edited, compiled alone, and put back with its old time: unsure, though the list before had this content");
    put(&p, "part.c", PART_C);
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "saved and built: sure");
    CopyFileW(wcopy, wpart, FALSE);
    expect_marks(t, &p, NULL, NULL, "I a header/part.h, I conf.txt, I main.c, U part.c, I value.txt",
                 "an older source copied over it, with every old time: unsure, as the compile is known to have read another");
    put(&p, "part.c", PART_C);
    expect_marks(t, &p, NULL, NULL, ALL_SURE, "saved and built again: sure");

    np_bytes_free(&whole);
    free(err);
    free(wheader);
    free(wlink);
    free(wconf);
    free(wpart);
    free(wkept);
    free(wcopy);
    free(header);
    free(link);
    free(conf);
    free(part);
    free(kept);
    free(copy);
    free(facts);
    project_free(&p);
}

/* The manifest of a program with a library: prog.exe of tool.c, and of "used.h", used.c, "spare.h" and spare.c in libx.a.
 * link: options of the link; cc: of every compile; ar: what stands in the place of "ar qc"; more: further objects of the
 * library and their build lines. */
static void put_library_manifest(const Project *p, const char *link, const char *cc, const char *ar, const char *objects,
                                 const char *more)
{
    char *text = np_fmt("rule cc\n  command = gcc %s -MD -MF $out.d -c $in -o $out\n  depfile = $out.d\n  deps = gcc\n"
                        "rule ar\n  command = cmd /c \"(if exist $out del $out) & %s $out $in\"\n"
                        "rule link\n  command = gcc $in -o $out %s\n"
                        "build tool.o: cc ../tool.c\nbuild used.o: cc ../used.c\nbuild spare.o: cc ../spare.c\n%s"
                        "build libx.a: ar spare.o used.o %s\n"
                        "build prog.exe: link tool.o libx.a || libx.a\n",
                        cc, ar, link, more, objects);
    char *path = np_join(p->build, "build.ninja");
    if (!write_file(path, text, strlen(text))) util_die("the small build cannot be written");
    free(path);
    free(text);
}

/* A program that takes some members of a library. */
static void build_library(Test *t)
{
    static const char MAP[] = "-Wl,-Map=prog.map";
    static const char LISTED[] = "N spare.c, N spare.h, I tool.c, I used.c, I used.h";
    static const char ALL[] = "I spare.c, I spare.h, I tool.c, I used.c, I used.h";
    static const char SPARE_C[] = "#include \"spare.h\"\nint spare(void) { return SPARE; }\n";
    static const struct {
        const char *link, *cc, *ar, *what;
    } WHOLE[] = {
        {"", "", "ar qc", "a link that writes no map"},
        {"-Wl,-Map=prog.map -Wl,--whole-archive -Wl,--no-whole-archive", "", "ar qc", "a link of whole libraries"},
        {"-Wl,-Map=prog.map -flto", "-flto", "ar qc", "link-time optimisation"},
        {"-Wl,-Map=prog.map", "-flto", "ar qc", "objects made for link-time optimisation"},
        {"-Wl,-Map=prog.map", "", "ar qcT", "a thin library"},
    };
    Project p = {np_join(t->tmp, "library"), NULL};
    BuildInputs first = {0}, again = {0};
    const char *which = "";
    char *why = NULL, *err = NULL, *map, *more;
    NpBytes whole = {0};
    bool ok;
    p.build = np_join(p.dir, "build");
    more = np_join(p.dir, "more");
    ok = make_dir(p.dir) && make_dir(p.build) && make_dir(more);
    free(more);
    ok = ok && put(&p, "tool.c", "int used(void);\nint main(void) { return used(); }\n") &&
         put(&p, "used.c", "#include \"used.h\"\nint used(void) { return USED; }\n") && put(&p, "used.h", "#define USED 1\n") &&
         put(&p, "spare.c", SPARE_C) && put(&p, "spare.h", "#define SPARE 1\n") &&
         put(&p, "third.c", "int third(void);\nint third(void) { return 3; }\n") &&
         put(&p, "more\\used.c", "int more(void);\nint more(void) { return 4; }\n");
    if (!ok) util_die("the small build cannot be written");
    put_library_manifest(&p, MAP, "", "ar qc", "", "");

    expect_marks(t, &p, NULL, NULL, LISTED, "of a library the members that were linked are listed, and the others apart");
    ok = list_it(&p, &first, &why);
    free(why);
    put(&p, "spare.c", "#include \"spare.h\"\nint spare(void) { return SPARE + 1; }\n");
    expect_list(t, &p, NULL, "U spare.c, N spare.h, I tool.c, I used.c, I used.h",
                "a member that was not linked, edited and not built: unsure, as the next link may take it");
    why = build_it(&p, NULL, NULL);
    ok = ok && !why && list_it(&p, &again, &why);
    check(t, ok && differences(&first, &again, &which) == 1 && strcmp(which, "spare.c") == 0 && again.v[0].spare &&
                 strcmp(first.options, again.options) == 0,
          why ? why : which, "built: every line of what the program holds is as it was");
    build_inputs_free(&again);
    free(why);
    put(&p, "spare.c", SPARE_C);
    put(&p, "used.c", "#include \"used.h\"\nint used(void) { return USED + 1; }\n");
    why = build_it(&p, NULL, NULL);
    ok = !why && list_it(&p, &again, &why);
    check(t, ok && differences(&first, &again, &which) == 1 && strcmp(which, "used.c") == 0 && !again.v[3].spare, why ? why : which,
          "an edit of a member that was linked changes its line");
    build_inputs_free(&again);
    free(why);
    put(&p, "spare.c", "#include \"spare.h\"\nint used(void);\nint used(void) { return SPARE; }\n");
    expect_marks(t, &p, NULL, NULL, "I spare.c, I spare.h, I tool.c, N used.c, N used.h",
                 "an edit of one member alone that makes the linker take it in another's place: the lists follow");
    put(&p, "spare.c", SPARE_C);
    put_library_manifest(&p, MAP, "", "ar qc", "third.o", "build third.o: cc ../third.c\n");
    expect_marks(t, &p, NULL, NULL, "N spare.c, N spare.h, N third.c, I tool.c, I used.c, I used.h",
                 "a file added to the library is named");
    put_library_manifest(&p, MAP, "", "ar qc", "", "");
    expect_marks(t, &p, NULL, NULL, LISTED, "a file taken out of the library is not");

    /* a map that cannot be relied on */
    map = np_join(p.build, "prog.map");
    np_read_bytes(map, &whole, &err);
    check(t, whole.n > 1000, err, "the link wrote its map");
    if (whole.n > 1000) {
        static const FILETIME OLD = {0, 30000000};
        wchar_t *w = wide(map);
        HANDLE h;
        write_file(map, whole.b, whole.n);
        expect_list(t, &p, NULL, LISTED, "the map written again right after the link: the members");
        h = CreateFileW(w, FILE_WRITE_ATTRIBUTES, 0, NULL, OPEN_EXISTING, 0, NULL);
        SetFileTime(h, NULL, NULL, &OLD);
        CloseHandle(h);
        expect_list(t, &p, NULL, ALL, "a map older than the program: the whole library");
        write_file(map, whole.b, whole.n / 2);
        expect_list(t, &p, NULL, ALL, "a map that is cut off: the whole library");
        whole.b[0] ^= 1;
        write_file(map, whole.b, whole.n);
        expect_list(t, &p, NULL, ALL, "a map that begins otherwise: the whole library");
        remove_file(map);
        expect_list(t, &p, NULL, ALL, "no map: the whole library");
        free(w);
    }
    for (size_t i = 0; i < N(WHOLE); i++) {
        char *what = np_fmt("%s: the whole library", WHOLE[i].what);
        put_library_manifest(&p, WHOLE[i].link, WHOLE[i].cc, WHOLE[i].ar, "", "");
        expect_marks(t, &p, NULL, NULL, ALL, what);
        free(what);
    }
    put_library_manifest(&p, MAP, "", "ar qc", "more/used.o", "build more/used.o: cc ../more/used.c\n");
    expect_marks(t, &p, NULL, NULL, "I more/used.c, I spare.c, I spare.h, I tool.c, I used.c, I used.h",
                 "two members of one name: the whole library");

    np_bytes_free(&whole);
    free(err);
    free(map);
    build_inputs_free(&first);
    project_free(&p);
}

static char *cpu_self(void);

/* Compiles that go through ccache, for which a copy of this program stands in: the list is that of the plain build. */
static void build_ccache(Test *t, const BuildInputs *plain)
{
    Project p = project(t, "through ccache", "", "", "");
    char *self = cpu_self(), *copy = np_join(p.dir, "ccache.exe"), *slashes = util_xstrdup(copy), *more, *why = NULL;
    wchar_t *from = wide(self), *to = wide(copy);
    BuildInputs in = {0};
    const char *which = "";
    bool ok;
    for (char *c = slashes; *c; c++)
        if (*c == '\\') *c = '/';
    CopyFileW(from, to, FALSE);
    more = np_fmt("LAUNCHER = \"%s\" base_dir=J:/x hash_dir=false $\n\n", slashes);
    put_manifest(&p, "", "", "", more);
    why = build_it(&p, NULL, NULL);
    ok = !why && list_it(&p, &in, &why);
    check(t, ok && differences(plain, &in, &which) == 0 && strcmp(plain->options, in.options) == 0, why ? why : which,
          "compiles that go through ccache: the same files, hashes and options");
    free(why);
    free(more);
    more = np_fmt("LAUNCHER = \"%s\" gcc $\n\n", slashes);
    put_manifest(&p, "", "", "", more);
    refused(t, &p, "through another program", "ccache with more than settings before the compiler");
    put_manifest(&p, "", "", "", "LAUNCHER = distcc $\n\n");
    refused(t, &p, "through another program", "a compiler started through a program that is not ccache");
    build_inputs_free(&in);
    project_free(&p);
    free(self);
    free(copy);
    free(slashes);
    free(more);
    free(from);
    free(to);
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
    build_ccache(t, &first);
    build_change_times(t);
    build_library(t);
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
        {
            char *text = char_reach_text(r), *again;
            CharReach *back = text ? char_reach_parse(text) : NULL;
            again = back ? char_reach_text(back) : NULL;
            check(t, again && strcmp(text, again) == 0 && char_reach_shared(back, SHARED[0]) && !char_reach_shared(back, OWN[0]), NULL,
                  "the answer written as text is read back as it was");
            char_reach_free(back);
            free(text);
            free(again);
        }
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

/* ---- stand ---- */

/* A made-up repository with its own registry, builds and store. Its folder has a blank and an accented letter. The
 * commands of its tests are small scripts that add a line to a file of COUNTS each time they run. */
struct World {
    Test *t;
    char *base, *root, *store, *counts, *hold; /* hold: where the script of the test "hold" waits */
    char *exe, *self;                          /* mvc2_test.exe and this program */
    struct {
        unsigned char *data;
        size_t n;
    } dat[3]; /* the installed PLXX_DAT.BIN of CAST, current */
    bool own_store; /* MVC2_TEST_STORE is set for the program */
    bool in_slot;   /* it runs in a slot of the PC's queue; this test may do so itself, which does not count */
};

#define REGISTRY(name, when, run, more) \
    {"tests/registry/" name ".txt", "name " name "\nasks Does " name " work?   # a comment\nkind check\nwhen " when "\nrun " run "\n" more}

static const int CAST[] = {0x05, 0x06, 0x27};
static const char GAME_C[] = "/* the game */\nint go(void) { return 1; }\n";
static const char *const WORLD[][2] = {
    {"VERSION", "v1\n"},
    {".gitignore", "/ports/build-dist/\n/tools/c/build/\n"},
    {"README", "a repository\n"},
    {"src/game.c", GAME_C},
    {"src/pls05_01.c", "void pls05_01_set( void )\n{\n}\n"},
    {"src/pls06_01.c", "void pls06_01_set( void )\n{\n}\n"},
    {"tools/toy.c", "int toy(void) { return 1; }\n"},
    {"tools/c/lib/spare.c", "int spare(void) { return 1; }\n"},
    {"tests/in_x.txt", "x\n"},
    {"tests/in_y.txt", "y\n"},
    {"tests/in_bad.txt", "bad\n"},
    {"tests/in_self.txt", "self\n"},
    {"tests/in_hold.txt", "hold\n"},
    {"tests/in_locked.txt", "locked\n"},
    {"tests/a.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\a_%1\"\r\necho part %1>\"%~2\\rows.txt\"\r\nexit /b 0\r\n"},
    {"tests/count.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\%1\"\r\necho the answer of %1\r\nexit /b %2\r\n"},
    {"tests/self.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\self\"\r\necho more>>tests\\in_self.txt\r\nexit /b 0\r\n"},
    {"tests/env.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\env\"\r\nset MVC2_>\"%~1\\env.txt\"\r\nexit /b 0\r\n"},
    {"tests/notrun.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\notrun\"\r\necho no disc>\"%~1\\not-run\"\r\nexit /b 0\r\n"},
    {"tests/hold.cmd", "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\hold\"\r\n\"%UMVSC2_SELF%\" --hold \"%UMVSC2_HOLD%\"\r\n"},
    REGISTRY("a", "change", "tests/a.cmd {part} {out}", "parts x y\nreads file:tests/in_{part}.txt\nlimit 10 s for all parts\n"),
    REGISTRY("bad", "change", "cmd /c tests\\count.cmd bad 1", "reads file:tests/in_bad.txt\n"),
    REGISTRY("dist", "change", "tests/count.cmd dist 0", "reads dist:movelists/new.ml\n"),
    REGISTRY("exact", "change", "tests/count.cmd exact 0", "reads file:src/game.c\n"),
    REGISTRY("game", "change", "tests/count.cmd game 0", "reads game:shared\nreads game:char/05\n"),
    REGISTRY("tool", "change", "tests/count.cmd tool 0", "reads tool:toy\n"),
    REGISTRY("everything", "merge", "tests/count.cmd everything 0", ""),
    REGISTRY("crash", "release", "tests/count.cmd crash 7", "reads file:README\n"),
    REGISTRY("env", "release", "tests/env.cmd {out}", "reads file:README\n"),
    REGISTRY("hold", "release", "tests/hold.cmd", "reads file:tests/in_hold.txt\n"),
    REGISTRY("locked", "change", "tests/count.cmd locked 0", "reads file:tests/in_locked.txt\n"),
    REGISTRY("nothing", "release", "umvsc2_no_such_program", "reads file:README\n"),
    REGISTRY("notrun", "release", "tests/notrun.cmd {out}", "reads file:README\n"),
    REGISTRY("paint", "release", "tests/count.cmd paint 0", "reads dist:paintings/PL05.PNT\n"),
    REGISTRY("self", "release", "tests/self.cmd", "reads file:tests/in_self.txt\n"),
    REGISTRY("team", "release", "tests/count.cmd team 0", "team 05 with 05 against 05\nreads game:team\n"),
};
/* The real sources of a character's data, so that its installed file can be compared with them. */
static const char *const DATA_FILES[] = {"data/char_%02x.c", "data/frame_box%02x.c", "data/hit_%02x.c", "data/hit_dt%02x.c",
                                         "include/pl%02x_def.h"};

/* Writes a file below a folder of the made-up world, its folders too. */
static bool put_bytes(const char *root, const char *name, const void *data, size_t n)
{
    char *path = np_join(root, name), *dir;
    bool ok;
    for (char *p = path; *p; p++)
        if (*p == '/') *p = '\\';
    dir = np_parent(path);
    ok = test_files_mkdirs(dir) && write_file(path, data, n);
    free(dir);
    free(path);
    return ok;
}

static bool put_text(const char *root, const char *name, const char *text)
{
    return put_bytes(root, name, text, strlen(text));
}

/* The made-up "build": lists the sources as they are and installs programs. unsure: a source marked as changed meanwhile. */
static bool install(const World *w, const char *root, const char *unsure)
{
    static const char *const SOURCES[] = {"include/pl05_def.h", "include/pl06_def.h", "include/pl27_def.h", "src/fresh.c",
                                         "src/game.c", "src/pls05_01.c", "src/pls06_01.c"};
    static const char EXE[] = "the game", DLL[] = "the patch", TOY[] = "the tool";
    BuildInput v[N(SOURCES)], x[2], toy[2], toy_exe; /* the toy was linked without a member of its library */
    BuildInputs in = {.v = v, .n = N(SOURCES), .programs = x, .nprograms = 2, .patch_id = "p-1"};
    BuildInputs tool = {.v = toy, .n = 2, .programs = &toy_exe, .nprograms = 1};
    char *path;
    bool ok = true;
    memset(v, 0, sizeof v);
    memset(x, 0, sizeof x);
    memset(toy, 0, sizeof toy);
    memset(&toy_exe, 0, sizeof toy_exe);
    for (size_t i = 0; i < N(SOURCES); i++) {
        v[i].path = (char *)(uintptr_t)SOURCES[i];
        v[i].unsure = unsure && strcmp(unsure, SOURCES[i]) == 0;
        path = np_join(root, SOURCES[i]);
        ok &= code_hash_file(path, CODE_HASH_CODE, v[i].hex);
        free(path);
    }
    x[0].path = (char *)(uintptr_t)"dc_game.dll";
    x[1].path = (char *)(uintptr_t)"mvc2dc.exe";
    toy[0].path = (char *)(uintptr_t)"tools/c/lib/spare.c";
    toy[0].spare = true;
    toy[1].path = (char *)(uintptr_t)"tools/toy.c";
    toy_exe.path = (char *)(uintptr_t)"toy.exe";
    sha256_hex_of(DLL, strlen(DLL), x[0].hex);
    sha256_hex_of(EXE, strlen(EXE), x[1].hex);
    sha256_hex_of(TOY, strlen(TOY), toy_exe.hex);
    sha256_hex_of("options", 7, in.options);
    sha256_hex_of("options", 7, tool.options);
    for (size_t i = 0; i < N(toy); i++) {
        path = np_join(root, toy[i].path);
        ok &= code_hash_file(path, CODE_HASH_CODE, toy[i].hex);
        free(path);
    }
    ok &= put_text(root, "ports/build-dist/game_data.txt",
                   "MVC2GAMEDATA 1\n"
                   "C\tmovelists/new.ml\tports/port/dist/movelists/new.ml\n"
                   "M\tpaintings/PL05.PNT\tports/build/paintings/PL05.PNT\tassets/hiryu.json\tassets/hiryu.lut\n"
                   "C\tsections/PL05.SEC\tassets/sections/pl05.sec\n"
                   "C\ta new folder/one.bin\tassets/one.bin\n"
                   "E\t4\n");
    ok &= put_text(root, "ports/build-dist/mvc2dc.exe", EXE) && put_text(root, "ports/build-dist/patches/p-1/dc_game.dll", DLL) &&
          put_text(root, "ports/build-dist/SDL3.dll", "SDL") && put_text(root, "ports/build-dist/disc/1ST_READ.BIN", "disc") &&
          put_text(root, "tools/c/build/toy.exe", TOY) && put_text(root, "tools/c/build/build_inputs/none", "");
    for (size_t i = 0; i < N(CAST); i++) {
        path = np_fmt("ports/build-dist/disc/PL%02X_DAT.BIN", (unsigned)CAST[i]);
        ok &= put_bytes(root, path, w->dat[i].data, w->dat[i].n);
        free(path);
    }
    path = np_join(root, "ports\\build-dist\\build_inputs.txt");
    ok &= build_inputs_write(path, &in);
    free(path);
    path = np_join(root, "tools\\c\\build\\build_inputs\\toy.txt");
    ok &= build_inputs_write(path, &tool);
    free(path);
    return ok;
}

/* git in the made-up repository, and only there: nothing leads it to another one, and the user's settings and hooks do
 * not count. */
static bool world_git(const World *w, const char *const *args, size_t n)
{
    static const char *const SETTINGS[] = {"-c", "user.name=test", "-c", "user.email=test@localhost", "-c",
                                           "commit.gpgsign=false", "-c", "core.hooksPath=NUL", "-c", "core.autocrlf=false"};
    const char *argv[32] = {"git", "-C", w->root};
    StrList env = proc_env_current();
    ProcOptions opt = {.timeout_ms = 60000};
    ProcResult r = {0};
    size_t k = 3;
    bool ok;
    for (size_t i = 0; i < env.n;) {
        char *name = util_xstrndup(env.v[i], strcspn(env.v[i] + 1, "=") + 1);
        if (util_startswith(name, "GIT_")) proc_env_remove(&env, name);
        else i++;
        free(name);
    }
    proc_env_set(&env, "GIT_CONFIG_GLOBAL", "NUL");
    proc_env_set(&env, "GIT_CONFIG_NOSYSTEM", "1");
    proc_env_set(&env, "GIT_CEILING_DIRECTORIES", w->base);
    for (size_t i = 0; i < N(SETTINGS); i++) argv[k++] = SETTINGS[i];
    for (size_t i = 0; i < n; i++) argv[k++] = args[i];
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    ok = proc_run(argv, k, &opt, &r, NULL, NULL) && r.code == 0;
    if (!ok && r.err) fprintf(stderr, "git %s: %s\n", args[0], r.err);
    proc_result_free(&r);
    strlist_free(&env);
    return ok;
}

static bool world_make(World *w, Test *t)
{
    static const char *const INIT[] = {"init", "-q", "--template=", "."}, *const ADD[] = {"add", "-A"};
    static const char *const COMMIT[] = {"commit", "-q", "-m", "one"};
    char *repo = np_repo_root(), *mine, *dir, *git, *home = np_join(t->tmp, t->section); /* each section has a world of its own */
    wchar_t self[4096];
    bool ok;
    memset(w, 0, sizeof *w);
    w->t = t;
    w->base = np_join(home, "caf\xC3\xA9 menu");
    w->root = np_join(w->base, "main r\xC3\xA9po");
    w->store = np_join(w->base, "the store");
    w->counts = np_join(w->base, "counts");
    w->hold = np_join(home, "hold");
    free(home);
    w->own_store = true;
    GetModuleFileNameW(NULL, self, N(self));
    w->self = test_files_utf8(self);
    dir = np_parent(w->self);
    w->exe = np_join(dir, "mvc2_test.exe");
    free(dir);
    ok = test_files_mkdirs(w->root) && test_files_mkdirs(w->counts) && test_files_mkdirs(w->hold);
    for (size_t i = 0; i < N(WORLD); i++) ok &= put_text(w->root, WORLD[i][0], WORLD[i][1]);
    for (size_t i = 0; i < N(DATA_FILES) * N(CAST); i++) {
        size_t n = 0;
        unsigned char *b;
        char id[16], *name;
        snprintf(id, sizeof id, "%02x", (unsigned)CAST[i / N(DATA_FILES)]);
        name = util_replace(DATA_FILES[i % N(DATA_FILES)], "%02x", id);
        mine = np_join(repo, name);
        b = util_read_bytes_utf8(mine, &n);
        ok &= b && put_bytes(w->root, name, b, n);
        free(b);
        free(mine);
        free(name);
    }
    for (size_t c = 0; c < N(CAST); c++) { /* a data file of 16 parts, and what data/ makes of it */
        unsigned char raw[64 + 16 * 32];
        char *dat = np_join(t->tmp, "PL05_DAT.BIN"), why[512] = "";
        PlDatBuild b = {0};
        memset(raw, 0x11, sizeof raw);
        for (unsigned i = 0; i < 16; i++) {
            unsigned at = 64 + 32 * i;
            for (unsigned k = 0; k < 4; k++) raw[4 * i + k] = (unsigned char)(at >> (8 * k));
        }
        ok &= write_file(dat, raw, sizeof raw) && pl_dat_build_char(repo, CAST[c], dat, &b, why, sizeof why);
        if (*why) fprintf(stderr, "%s\n", why);
        w->dat[c].data = b.file;
        w->dat[c].n = b.file_len;
        b.file = NULL;
        pl_dat_build_free(&b);
        free(dat);
    }
    free(repo);
    ok = ok && world_git(w, INIT, N(INIT));
    git = np_join(w->root, ".git");
    ok = ok && is_there(git) && world_git(w, ADD, N(ADD)) && world_git(w, COMMIT, N(COMMIT));
    free(git);
    return ok && put_text(w->root, "src/fresh.c", "int fresh(void) { return 1; }\n") && install(w, w->root, NULL);
}

static void world_free(World *w)
{
    free(w->base);
    free(w->root);
    free(w->store);
    free(w->counts);
    free(w->hold);
    free(w->exe);
    free(w->self);
    for (size_t i = 0; i < N(CAST); i++) free(w->dat[i].data);
}

static StrList world_env(const World *w)
{
    StrList env = proc_env_current();
    proc_env_remove(&env, "MVC2_TEST_STORE");
    if (w->own_store) proc_env_set(&env, "MVC2_TEST_STORE", w->store);
    proc_env_remove(&env, "HEAVY_SLOT");
    if (w->in_slot) proc_env_set(&env, "HEAVY_SLOT", "1");
    proc_env_set(&env, "MVC2_MEASURE_P2", "01,02,03"); /* what a caller may have left */
    proc_env_set(&env, "MVC2_MEASURE_P1_TYPES", "1,1,1");
    proc_env_set(&env, "UMVSC2_COUNTS", w->counts);
    proc_env_set(&env, "UMVSC2_HOLD", w->hold);
    proc_env_set(&env, "UMVSC2_SELF", w->self);
    return env;
}

/* How often a script ran. */
static size_t count_of(const World *w, const char *name)
{
    char *path = np_join(w->counts, name), *text = test_files_read_text(path);
    size_t n = text ? util_count(text, "run\n") : 0;
    free(path);
    free(text);
    return n;
}

static size_t records_of(const World *w, const char *test)
{
    char *dir = np_join(w->store, test);
    StrList l = np_rglob(dir, "report.md");
    size_t n = l.n;
    strlist_free(&l);
    free(dir);
    return n;
}

/* mvc2_test --root ROOT with those arguments. The code, and the output (both streams) in *out. */
static int ask_words(const World *w, const char *root, const StrList *words, char **out,
                     void (*on_output)(void *, int, const char *, size_t), void *ctx)
{
    StrList env = world_env(w);
    const char *argv[16] = {w->exe, "--root", root};
    /* only against a hang: a game inside may have to use 6 s of processor time at Below Normal, which took over two minutes
       on a PC whose processors were all in use */
    ProcOptions opt = {.env = (const char *const *)env.v, .nenv = env.n, .timeout_ms = 900000, .kill_tree_on_close = true};
    ProcResult r = {0};
    char *err = NULL;
    int code = -1;
    for (size_t i = 0; i < words->n; i++) argv[3 + i] = words->v[i];
    opt.on_output = on_output;
    opt.output_ctx = ctx;
    if (proc_run(argv, 3 + words->n, &opt, &r, &err, NULL)) {
        code = r.code;
        *out = np_fmt("exit %d\n%s%s", code, r.out, r.err);
        proc_result_free(&r);
    } else {
        *out = np_fmt("%s", err ? err : "?");
    }
    free(err);
    strlist_free(&env);
    return code;
}

static int ask_with(const World *w, const char *root, const char *line, char **out,
                    void (*on_output)(void *, int, const char *, size_t), void *ctx)
{
    StrList words = util_py_split_ws(line);
    int code = ask_words(w, root, &words, out, on_output, ctx);
    strlist_free(&words);
    return code;
}

/* Asks, and checks the exit code, the texts that the answer must have (parts after a '|') and, when script is not NULL,
 * how often that script has run by now. */
static void expect_in(const World *w, const char *root, const char *what, const char *line, int code, const char *has,
                      const char *script, size_t runs)
{
    char *out = NULL, *detail;
    StrList texts = util_py_split(has, "|");
    int got = ask_with(w, root, line, &out, NULL, NULL);
    bool ok = got == code;
    for (size_t i = 0; i < texts.n; i++) ok &= strstr(out, texts.v[i]) != NULL;
    if (script) ok &= count_of(w, script) == runs;
    detail = np_fmt("%s wants exit %d, \"%s\"%s%s; got %s; the script ran %zu time(s)", line, code, has, script ? ", runs of " : "",
                    script ? script : "", out, script ? count_of(w, script) : (size_t)0);
    check(w->t, ok, detail, "%s", what);
    free(detail);
    free(out);
    strlist_free(&texts);
}

static void expect(const World *w, const char *what, const char *line, int code, const char *has, const char *script, size_t runs)
{
    expect_in(w, w->root, what, line, code, has, script, runs);
}

/* A run started beside this program; its answer is its exit code. */
static bool begin_words(const World *w, const StrList *words, ProcChild *ch)
{
    StrList env = world_env(w);
    const char *argv[16] = {w->exe, "--root", w->root};
    ProcSpawnOptions opt = {.env = (const char *const *)env.v, .nenv = env.n, .creation_flags = CREATE_NO_WINDOW,
                            .show_window = -1, .std_nul = true};
    bool ok;
    for (size_t i = 0; i < words->n; i++) argv[3 + i] = words->v[i];
    ok = proc_spawn(argv, 3 + words->n, &opt, ch, NULL, NULL);
    strlist_free(&env);
    return ok;
}

static bool begin(const World *w, const char *line, ProcChild *ch)
{
    StrList words = util_py_split_ws(line);
    bool ok = begin_words(w, &words, ch);
    strlist_free(&words);
    return ok;
}

/* What the test does when the second of two runs says that it waits for the first. */
typedef struct {
    const World *w;
    ProcChild *first;
    bool kill, waited;
    StrBuf seen;
} Second;

static void second_said(void *ctx, int stream, const char *data, size_t n)
{
    Second *s = ctx;
    char *saved;
    if (stream != 1 || s->waited) return;
    sb_putn(&s->seen, data, n);
    if (!strstr(s->seen.s, "waiting for its result")) return;
    s->waited = true;
    if (s->kill) {
        proc_kill(s->first);
        proc_wait(s->first, 60000);
    }
    saved = np_join(s->w->hold, "saved"); /* the script may go on */
    write_file(saved, "", 0);
    free(saved);
}

static void two_at_once(const World *w, bool kill, size_t runs_before)
{
    char *mark = np_join(w->hold, "read"), *saved = np_join(w->hold, "saved"), *out = NULL, *detail;
    wchar_t *a = wide(mark), *b = wide(saved);
    ProcChild first = {0};
    Second s = {.w = w, .first = &first, .kill = kill};
    int code = -1;
    bool ok;
    size_t runs = runs_before + (kill ? 2 : 1), records = records_of(w, "hold");
    DeleteFileW(a);
    DeleteFileW(b);
    sb_init(&s.seen);
    ok = begin(w, "run hold", &first) && wait_for(mark);
    if (ok) code = ask_with(w, w->root, "run hold", &out, second_said, &s);
    ok = proc_wait(&first, 60000) && ok;
    detail = np_fmt("the first ended with %d, the second with %d (%s), %zu run(s), %zu new record(s): %s", first.code, code,
                    s.waited ? "it waited" : "it did not wait", count_of(w, "hold") - runs_before, records_of(w, "hold") - records,
                    out ? out : "");
    check(w->t, ok && s.waited && code == 0 && (kill || first.code == 0) && count_of(w, "hold") == runs &&
                    records_of(w, "hold") == records + 1,
          detail, kill ? "two at once, the first is killed: the second runs it, one record"
                       : "two at once: it runs once, the second waits and gets the result, one record");
    proc_close(&first);
    free(detail);
    free(out);
    free(mark);
    free(saved);
    free(a);
    free(b);
    sb_free(&s.seen);
}

/* The text of a file that the runs of a test recorded; the first one found. Malloc'ed or NULL. */
static char *recorded(const World *w, const char *test, const char *name)
{
    char *dir = np_join(w->store, test), *text = NULL;
    StrList l = np_rglob(dir, name);
    if (l.n) text = test_files_read_text(l.v[0]);
    strlist_free(&l);
    free(dir);
    return text;
}

static void section_stand(Test *t)
{
    static const char GAME_COMMENT[] = "/* the same game, with another comment */\nint go(void) { return 1; }\n";
    static const char GAME_2[] = "/* the game */\nint go(void) { return 2; }\n";
    static const char *const WORKTREE[] = {"worktree", "add", "-q", "--detach", "../second tr\xC3\xA9" "e"};
    World w;
    char *second, *s, *list;
    bool ok = world_make(&w, t);
    check(t, ok, "see the messages on the console", "the made-up repository is there, in a folder with a blank and an accented letter");
    if (!ok) {
        world_free(&w);
        return;
    }

    /* what stands */
    expect(&w, "need, before anything ran: all that a change needs", "need", 0,
           "a/x|no result yet|8 parts to run, time not known yet. 0 parts stand.|Before a merge: 1 more part", NULL, 0);
    expect(&w, "run a: both parts run", "run a", 0, "PASS a/x|PASS a/y", "a_x", 1);
    expect(&w, "run a again: it stands and nothing runs", "run a", 0,
           "STANDS: 2 of 2 parts passed and nothing they read has changed.|x, y ran |today on v1|Nothing was run.", "a_x", 1);
    expect(&w, "a test that fails: exit 1", "run bad", 1, "FAILED bad|the answer of bad", "bad", 1);
    expect(&w, "the failure stands: exit 1 and nothing runs", "run bad", 1, "STANDS|bad FAILED", "bad", 1);
    expect(&w, "run --needed runs the rest and nothing twice", "run --needed", 1, "PASS game|PASS tool|PASS dist|PASS exact", "a_x", 1);
    expect(&w, "need: nothing is due, and the failure is named", "need", 0, "Nothing to run. 8 parts stand, of which 1 failed: bad.",
           NULL, 0);
    expect(&w, "show prints the record", "show a/x", 0, "This result stands.|Does a work?|## Results|verdict: PASS|## Run metadata", NULL, 0);
    s = recorded(&w, "a", "rows.txt");
    check(t, s && util_startswith(s, "part "), s, "what a run writes into {out} is in its record");
    free(s);

    /* a second worktree */
    second = np_join(w.base, "second tr\xC3\xA9" "e");
    ok = world_git(&w, WORKTREE, N(WORKTREE)) && put_text(second, "src/fresh.c", "int fresh(void) { return 1; }\n") &&
         install(&w, second, NULL);
    check(t, ok, NULL, "a second worktree of it is there");
    if (ok) {
        expect_in(&w, second, "in a second worktree a stands", "run a", 0, "STANDS: 2 of 2", "a_x", 1);
        expect_in(&w, second, "in a second worktree the game's test stands", "run game", 0, "STANDS: game passed", "game", 1);
        w.own_store = false;
        expect(&w, "without MVC2_TEST_STORE: another store, so a runs", "run a", 0, "PASS a/x", "a_x", 2);
        expect_in(&w, second, "that store is shared by the worktrees", "run a", 0, "STANDS: 2 of 2", "a_x", 2);
        s = np_join(w.base, "test-store\\a\\x");
        check(t, is_there(s), NULL, "that store is test-store beside the main checkout");
        free(s);
        w.own_store = true;
    }

    /* changes */
    put_text(w.root, "tests/in_x.txt", "x, changed\n");
    expect(&w, "a file only part x reads: need lists a/x with its name", "need", 0,
           "a/x  tests/in_x.txt changed since v1  about |\n1 part to run, about |7 parts stand", NULL, 0);
    expect(&w, "then only that part runs", "run a", 0, "1 of 2 parts passed|PASS a/x", "a_y", 2);
    put_text(w.root, "src/game.c", GAME_COMMENT);
    expect(&w, "a comment edit in the game's code: only the test that reads the file to the byte is due", "need", 0,
           "exact  src/game.c changed since v1|\n1 part to run", NULL, 0);
    expect(&w, "the game's test stands", "run game", 0, "STANDS", "game", 1);
    expect(&w, "the test of that file runs", "run exact", 0, "PASS exact", "exact", 2);
    expect(&w, "a test without reads runs", "run everything", 0, "PASS everything", "everything", 1);
    expect(&w, "a test without reads stands", "run everything", 0, "STANDS", "everything", 1);
    put_text(w.root, "README", "a repository, changed\n");
    expect(&w, "a test without reads: any tracked file makes it due", "run everything", 0, "PASS everything", "everything", 2);
    expect(&w, "an untracked file makes it due as well", "need --merge", 0, "Nothing to run", NULL, 0);
    put_text(w.root, "notes.txt", "new\n");
    expect(&w, "and need names it", "need --merge", 0, "everything  notes.txt is new since v1", NULL, 0);

    /* the build and the tree */
    expect(&w, "a test of one character's files runs", "run team", 0, "PASS team", "team", 1);
    put_text(w.root, "src/game.c", GAME_2);
    expect(&w, "the tree has a change the build lacks: refused, with the file and the commands", "run game", 3,
           "REFUSED game: the installed build does not have your change to src/game.c: build and install first|"
           "cmake --build ports/build|cmake --install", "game", 1);
    expect(&w, "need says so as well", "need", 0, "game   the installed build does not have your change to src/game.c", NULL, 0);
    expect(&w, "a test that does not read that file is not refused", "run team", 0, "STANDS", "team", 1);
    ok = install(&w, w.root, "src/game.c");
    expect(&w, "a source that changed during the build: refused", "run game", 3, "src/game.c changed during the build", "game", 1);
    ok &= install(&w, w.root, NULL);
    expect(&w, "built and installed: due", "need", 0, "game   src/game.c changed since v1", NULL, 0);
    expect(&w, "and it runs", "run game", 0, "PASS game", "game", 2);
    put_text(w.root, "src/game.c", GAME_C);
    ok &= install(&w, w.root, NULL);
    expect(&w, "the change undone and built: the first result stands again", "run game", 0, "STANDS", "game", 2);
    put_text(w.root, "src/fresh.c", "int fresh(void) { return 2; }\n");
    expect(&w, "an untracked source that the build read is an input like any other", "run game", 3, "your change to src/fresh.c", "game", 2);
    ok &= install(&w, w.root, NULL);
    expect(&w, "and makes the test due once it is built", "run game", 0, "PASS game", "game", 3);
    put_text(w.root, "src/another.c", "int another;\n");
    expect(&w, "a new source that the build does not know: refused", "run game", 3, "your change to src/another.c", "game", 3);
    s = np_join(w.root, "src\\another.c");
    remove_file(s);
    free(s);
    put_text(w.root, "tools/toy.c", "int toy(void) { return 2; }\n");
    expect(&w, "a tool's source edited and not built: refused, with the command", "run tool", 3,
           "the built tools do not have your change to tools/toy.c|cmake --build tools/c/build", "tool", 1);
    ok &= install(&w, w.root, NULL);
    expect(&w, "built again: it runs", "run tool", 0, "PASS tool", "tool", 2);
    put_text(w.root, "tools/c/lib/spare.c", "int spare(void) { return 2; }\n");
    expect(&w, "a library file that the tool was linked without, edited: refused, as the next link may take it", "run tool", 3,
           "the built tools do not have your change to tools/c/lib/spare.c|cmake --build tools/c/build", "tool", 2);
    ok &= install(&w, w.root, NULL);
    expect(&w, "built, and linked without it again: the result stands", "run tool", 0, "STANDS", "tool", 2);
    put_text(w.root, "tools/c/lib/another.c", "int another;\n");
    expect(&w, "a new library file that the build does not know: refused", "run tool", 3,
           "the built tools do not have your change to tools/c/lib/another.c", "tool", 2);
    s = np_join(w.root, "tools\\c\\lib\\another.c");
    remove_file(s);
    free(s);
    put_text(w.root, "tools/c/build/toy.exe", "another tool");
    expect(&w, "the built tool is another one: refused", "run tool", 3,
           "the built program is not the one its list describes", "tool", 2);
    ok &= install(&w, w.root, NULL);
    put_text(w.root, "ports/build-dist/mvc2dc.exe", "another game");
    expect(&w, "the installed program is another one: refused", "run game", 3,
           "the installed program is not the one this list describes", "game", 3);
    ok &= install(&w, w.root, NULL);
    w.dat[0].data[w.dat[0].data[20] | w.dat[0].data[21] << 8 | w.dat[0].data[22] << 16] ^= 1; /* the first byte of part 5, which data/ makes */
    put_bytes(w.root, "ports/build-dist/disc/PL05_DAT.BIN", w.dat[0].data, w.dat[0].n);
    expect(&w, "an installed PL05_DAT.BIN changed by hand: refused, install first", "run game", 3,
           "the installed PL05_DAT.BIN is not what data/ makes: install first|cmake --install", "game", 3);
    w.dat[0].data[w.dat[0].data[20] | w.dat[0].data[21] << 8 | w.dat[0].data[22] << 16] ^= 1;
    ok &= install(&w, w.root, NULL);
    expect(&w, "put right, its result stands", "run game", 0, "STANDS", "game", 3);
    {
        size_t n = 0;
        char *path = np_join(w.root, "data\\hit_05.c"), *old = (char *)util_read_bytes_utf8(path, &n);
        char *row = old ? strstr(old, "   20,  -72,") : NULL;
        if (row) {
            row[4] = '1'; /* 21 */
            put_text(w.root, "data/hit_05.c", old);
            row[4] = '0';
        }
        expect(&w, "a character's data edited and not installed: refused", "run game", 3,
               "the installed PL05_DAT.BIN is not what data/ makes: install first", "game", 3);
        if (old && old[3] == 'S') {
            old[3] = 's'; /* the first letter of its first comment */
            put_text(w.root, "data/hit_05.c", old);
        }
        expect(&w, "only a comment of it edited: the result stands", "run game", 0, "STANDS", "game", 3);
        check(t, row && old[3] == 's', NULL, "data/hit_05.c has the row and the comment that these two checks edit");
        free(old);
        free(path);
    }
    s = np_join(w.root, "ports\\build-dist\\build_inputs.txt");
    remove_file(s);
    expect(&w, "no build_inputs.txt: refused, and it says so", "run game", 3, "there is no ports/build-dist/build_inputs.txt", "game", 3);
    put_text(w.root, "ports/build-dist/build_inputs.txt", "MVC2BUILDINPUTS 1\n");
    expect(&w, "a build_inputs.txt that is cut off: refused", "run game", 3, "build and install first", "game", 3);
    free(s);
    ok &= install(&w, w.root, NULL);
    check(t, ok, NULL, "every made-up build was written");

    /* an installed file */
    ok = put_text(w.root, "ports/port/dist/movelists/new.ml", "moves\n") && put_text(w.root, "ports/build-dist/movelists/new.ml", "old\n");
    expect(&w, "an installed copy that differs from its source: refused", "run dist", 3, "ports/port/dist/movelists/new.ml", "dist", 1);
    ok &= put_text(w.root, "ports/build-dist/movelists/new.ml", "moves\n");
    expect(&w, "an installed file that was missing is there: due", "need", 0, "dist  movelists/new.ml is there now since v1", NULL, 0);
    expect(&w, "and the test runs", "run dist", 0, "PASS dist", "dist", 2);
    ok &= put_text(w.root, "assets/hiryu.json", "{}\n") && put_text(w.root, "assets/hiryu.lut", "map\n");
    Sleep(TICK);
    ok &= put_text(w.root, "ports/build/paintings/PL05.PNT", "picture") && put_text(w.root, "ports/build-dist/paintings/PL05.PNT", "picture");
    expect(&w, "a painting packed after its sources: the test runs", "run paint", 0, "PASS paint", "paint", 1);
    Sleep(TICK);
    ok &= put_text(w.root, "assets/hiryu.lut", "another map\n");
    expect(&w, "a painting older than its sources: refused", "run paint", 3, "the installed paintings/PL05.PNT is not made from its sources", "paint", 1);
    s = np_join(w.root, "ports\\build-dist\\game_data.txt");
    list = test_files_read_text(s);
    ok &= put_text(w.root, "ports/build-dist/game_data.txt", "MVC2GAMEDATA 1\nC\tmovelists/other.ml\tother.ml\nE\t1\n") &&
          put_text(w.root, "ports/build-dist/movelists/new.ml", "moved\n");
    expect(&w, "a file in a listed folder that the list does not name: refused", "run dist", 3,
           "the build does not install movelists/new.ml any more", "dist", 2);
    ok &= put_text(w.root, "ports/build-dist/game_data.txt", "MVC2GAMEDATA 1\nC\tmovelists/other.ml\tother.ml\n");
    expect(&w, "a list that is cut off: refused", "run dist", 3, "game_data.txt cannot be read or is damaged", "dist", 2);
    remove_file(s);
    expect(&w, "an install without the list: refused", "run dist", 3, "there is no ports/build-dist/game_data.txt", "dist", 2);
    ok &= list && put_text(w.root, "ports/build-dist/game_data.txt", list) && put_text(w.root, "ports/build-dist/movelists/new.ml", "moves\n");
    free(list);
    free(s);
    check(t, ok, NULL, "the installed files were written");

    /* no result */
    expect(&w, "a run that changes its own input: no result, and the input is named", "run self", 4,
           "COULD NOT RUN self: while it ran, tests/in_self.txt changed", "self", 1);
    check(t, records_of(&w, "self") == 0, NULL, "it left no record");
    expect(&w, "a run that writes {out}/not-run: no result, with its reason", "run notrun", 4, "COULD NOT RUN notrun|no disc", "notrun", 1);
    check(t, records_of(&w, "notrun") == 0, NULL, "it left no record");
    expect(&w, "an exit code that is no verdict: no result", "run crash", 4, "it ended with 7", "crash", 1);
    check(t, records_of(&w, "crash") == 0, NULL, "it left no record");
    expect(&w, "a program that cannot be started: no result", "run nothing", 4, "it could not be started", NULL, 0);
    check(t, records_of(&w, "nothing") == 0, NULL, "it left no record");
    {
        wchar_t *path;
        HANDLE h;
        s = np_join(w.root, "tests\\in_locked.txt");
        path = wide(s);
        put_text(w.root, "tests/in_locked.txt", "locked, changed\n");
        h = CreateFileW(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
        expect(&w, "an input that is locked: no result, and nothing runs", "run locked", 4, "COULD NOT RUN locked: tests/in_locked.txt cannot be read",
               "locked", 1);
        expect(&w, "need cannot tell either, and says so", "need", 4, "locked  tests/in_locked.txt cannot be read|1 part to run", NULL, 0);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        expect(&w, "free again, it runs", "run locked", 0, "PASS locked", "locked", 2);
        free(path);
        free(s);
    }

    /* the environment */
    expect(&w, "a run with MVC2_MEASURE_P2 set by the caller", "run env", 0, "PASS env", "env", 1);
    s = recorded(&w, "env", "env.txt");
    check(t, s && strcmp(s, "MVC2_TEST_RUN=1\n") == 0, s, "the script sees no MVC2_ variable but MVC2_TEST_RUN");
    free(s);

    /* two at once */
    two_at_once(&w, false, 0);
    put_text(w.root, "tests/in_hold.txt", "hold, changed\n");
    two_at_once(&w, true, 1);
    expect(&w, "that result stands", "run hold", 0, "STANDS", "hold", 3);
    put_text(w.root, "tests/in_y.txt", "y, changed\n");
    expect(&w, "the next run removes what the killed one left", "run a/y", 0, "PASS a/y", "a_y", 3);
    {
        StrList l = {0};
        s = np_join(w.store, ".tmp");
        check(t, test_files_list(s, true, &l) && l.n == 0, l.n ? l.v[0] : NULL, "no folder of a run is left in the store");
        strlist_free(&l);
        free(s);
    }

    /* a damaged record */
    {
        char *dir = np_join(w.store, "bad");
        StrList l = np_rglob(dir, "report.md");
        if (l.n) write_file(l.v[0], "cut", 3);
        expect(&w, "a damaged record is none: the test runs again", "run bad", 1, "FAILED bad", "bad", 2);
        expect(&w, "and its new record stands", "run bad", 1, "STANDS", "bad", 2);
        strlist_free(&l);
        free(dir);
    }

    /* what it does not take */
    expect(&w, "an unknown test: usage", "run nosuch", 2, "there is no test \"nosuch\"", NULL, 0);
    expect(&w, "an unknown part: usage", "run a/z", 2, "no part \"z\"", NULL, 0);
    expect(&w, "an unknown option: usage", "run a --fast", 2, "unknown option --fast", NULL, 0);
    put_text(w.root, "tests/registry/wrong.txt", "name wrong\ncolour red\n");
    expect(&w, "an unknown word in a registry file: the file and the line are named", "need", 4,
           "tests/registry/wrong.txt, line 2: unknown word \"colour\"", NULL, 0);
    put_text(w.root, "tests/registry/wrong.txt", "name wrong\nasks ?\nkind check\nwhen change\nparts 00 05\npc 2 at once\n"
                                            "run tests/a.cmd {part}\nreads game:shared\n");
    expect(&w, "several games at once without {dist}: the file is refused", "need", 4, "tests/registry/wrong.txt: several games at once",
           NULL, 0);
    s = np_join(w.root, "tests\\registry\\wrong.txt");
    remove_file(s);
    free(s);
    put_text(w.root, "tests/character_calls.txt", "src/game.c\tgo\tpls05_01_set\t05\ttype == 5\n");
    expect(&w, "a listed character call that is gone: not known, and the message is shown", "run game", 4,
           "COULD NOT RUN game: which files belong to one character cannot be told", "game", 3);

    free(second);
    world_free(&w);
}

/* ---- cpu ---- */

/* The children of this section end with 7 when they end by themselves. No check depends on how fast the PC is: it may be
 * so loaded that a program at Below Normal gets a few milliseconds a second. */
#define CPU_DONE 7
#define CPU_FOREVER "3600000"  /* ms: more than any run here may have */
#define CPU_LONGEST_RUN 600000 /* ms: a run that no limit stopped */

/* Uses processor time until this process has used ms of it, as the accounts of Windows count it. */
static void use_processor(unsigned long ms)
{
    for (;;) {
        FILETIME made, ended, kernel, user;
        ULARGE_INTEGER k, u;
        for (volatile int i = 0; i < 100000; i++) continue;
        if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return;
        k.LowPart = kernel.dwLowDateTime;
        k.HighPart = kernel.dwHighDateTime;
        u.LowPart = user.dwLowDateTime;
        u.HighPart = user.dwHighDateTime;
        if ((k.QuadPart + u.QuadPart) / 10000 >= ms) return;
    }
}

static char *cpu_self(void)
{
    char path[MAX_PATH * 4] = "";
    GetModuleFileNameA(NULL, path, sizeof path);
    return proc_utf8_from_ansi(path);
}

/* Starts this program as another child that uses ms of processor time. */
static bool cpu_start(const char *ms, ProcChild *ch)
{
    char *self = cpu_self();
    const char *argv[] = {self, "--cpu", "use", ms};
    ProcSpawnOptions opt = {.creation_flags = CREATE_NO_WINDOW, .show_window = -1, .std_nul = true};
    bool ok = proc_spawn(argv, N(argv), &opt, ch, NULL, NULL);
    free(self);
    return ok;
}

static void cpu_say(const char *text)
{
    puts(text);
    fflush(stdout);
}

static int cpu_child(const char *what, const char *value)
{
    if (strcmp(what, "use") == 0) {
        use_processor(strtoul(value, NULL, 10));
    } else if (strcmp(what, "sleep") == 0) {
        Sleep(strtoul(value, NULL, 10));
    } else if (strcmp(what, "wait-for-child") == 0) {
        ProcChild ch;
        if (!cpu_start(value, &ch) || !proc_wait(&ch, PROC_INFINITE) || ch.code != CPU_DONE) return 1;
        proc_close(&ch);
    } else if (strcmp(what, "leave-child") == 0) {
        ProcChild ch;
        if (!cpu_start(value, &ch)) return 1;
        proc_close(&ch);
    } else if (strcmp(what, "limit-child") == 0) {
        char *self = cpu_self();
        const char *argv[] = {self, "--cpu", "use", CPU_FOREVER};
        ProcOptions opt = {.cpu_limit_ms = strtoul(value, NULL, 10), .timeout_ms = CPU_LONGEST_RUN};
        ProcResult r = {0};
        bool ok = proc_run(argv, N(argv), &opt, &r, NULL, NULL) && r.cpu_stopped;
        proc_result_free(&r);
        free(self);
        if (!ok) return 1;
    } else if (strcmp(what, "class") == 0) {
        printf("%lx", GetPriorityClass(GetCurrentProcess()));
    } else if (strcmp(what, "one-core") == 0) { /* the processor of the mask VALUE */
        if (!SetProcessAffinityMask(GetCurrentProcess(), (DWORD_PTR)strtoull(value, NULL, 16))) return 1;
        cpu_say("on one core");
        use_processor(50);
    } else if (strcmp(what, "event") == 0) { /* waits for the event VALUE without looking */
        HANDLE go = OpenEventA(SYNCHRONIZE, FALSE, value);
        if (!go) return 1;
        cpu_say("waiting");
        WaitForSingleObject(go, INFINITE);
        cpu_say("done");
    } else if (strcmp(what, "last") == 0) { /* its number, then VALUE ms of processor time, then its last words */
        printf("%lu\n", GetCurrentProcessId());
        fflush(stdout);
        use_processor(strtoul(value, NULL, 10));
        cpu_say("done");
    } else {
        return 2;
    }
    return CPU_DONE;
}

/* Runs a child of the section; the code is -2 when it did not start. */
static ProcResult cpu_run(ProcOptions opt, const char *what, const char *value)
{
    char *self = cpu_self();
    const char *argv[] = {self, "--cpu", what, value};
    ProcResult r = {0};
    opt.timeout_ms = CPU_LONGEST_RUN;
    if (!proc_run(argv, N(argv), &opt, &r, NULL, NULL)) r.code = -2;
    free(self);
    return r;
}

typedef enum { CPU_ENDED, CPU_CPU_STOPPED, CPU_IDLE_STOPPED } CpuEnd;

/* Checks how a run ended and that it used at least least ms; also is what else must hold. Frees the result. */
static void cpu_check(Test *t, ProcResult *r, CpuEnd end, unsigned long least, bool also, const char *what)
{
    char *detail = np_fmt("code %d%s%s%s%s, %llu ms of processor time, output \"%s\"", r->code, r->cpu_stopped ? ", cpu_stopped" : "",
                          r->idle_stopped ? ", idle_stopped" : "", r->timed_out ? ", timed_out" : "", r->stopped ? ", stopped" : "",
                          r->cpu_ms, r->out ? r->out : "");
    check(t, also && r->code == (end == CPU_ENDED ? CPU_DONE : -1) && r->cpu_stopped == (end == CPU_CPU_STOPPED) &&
                 r->idle_stopped == (end == CPU_IDLE_STOPPED) && !r->timed_out && !r->stopped && r->cpu_ms >= least,
          detail, "%s", what);
    free(detail);
    proc_result_free(r);
}

/* Keeps one processor busy at a priority above the child's until 8 s after the child came to it. */
typedef struct {
    DWORD_PTR core;
    volatile LONG child_came, over;
} Busy;

static DWORD WINAPI keep_busy(void *arg)
{
    Busy *b = arg;
    ULONGLONG since = 0;
    SetThreadAffinityMask(GetCurrentThread(), b->core);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    while (!b->over) {
        if (!b->child_came) continue;
        if (!since) since = GetTickCount64();
        if (GetTickCount64() - since > 8000) break;
    }
    return 0;
}

static void child_came(void *ctx, int stream, const char *data, size_t n)
{
    (void)stream, (void)data, (void)n;
    ((Busy *)ctx)->child_came = 1;
}

/* Keeps the watcher away: proc_run calls these on the thread that looks, so it cannot look while they wait, as on a PC that
 * sleeps or never gives it a turn. */
typedef struct {
    StrBuf seen;
    ULONGLONG since; /* when the child was first heard; gap: later, when the gap ended */
    HANDLE go;       /* gap: the event that lets the child end */
    bool done;
} Away;

static void away_heard(void *ctx, int stream, const char *data, size_t n)
{
    Away *a = ctx;
    if (stream != 1) return;
    if (!a->since) a->since = GetTickCount64();
    sb_putn(&a->seen, data, n);
}

/* 1 s after the child began to wait, no look for 6 s; 1 s later, with looks again, the child may end. */
static bool away_for_a_gap(void *ctx)
{
    Away *a = ctx;
    if (!a->since || GetTickCount64() - a->since < 1000) return false;
    if (a->done) {
        SetEvent(a->go);
        return false;
    }
    a->done = true;
    Sleep(6000);
    a->since = GetTickCount64();
    return false;
}

/* No look from the moment the child has said its number until it has ended. */
static bool away_until_the_end(void *ctx)
{
    Away *a = ctx;
    HANDLE h;
    if (a->done || !a->seen.len || !strchr(a->seen.s, '\n')) return false;
    h = OpenProcess(SYNCHRONIZE, FALSE, strtoul(a->seen.s, NULL, 10));
    a->done = h && WaitForSingleObject(h, CPU_LONGEST_RUN) == WAIT_OBJECT_0;
    if (h) CloseHandle(h);
    return !a->done;
}

static void section_cpu(Test *t)
{
    ProcResult r;

    r = cpu_run((ProcOptions){.cpu_limit_ms = 500}, "use", CPU_FOREVER);
    cpu_check(t, &r, CPU_CPU_STOPPED, 500, true, "a program that never stops working is stopped at the processor limit");
    r = cpu_run((ProcOptions){.idle_limit_ms = 1000}, "sleep", CPU_FOREVER);
    cpu_check(t, &r, CPU_IDLE_STOPPED, 0, true, "a program that sleeps is stopped at the idle limit");
    r = cpu_run((ProcOptions){.idle_limit_ms = 2000}, "wait-for-child", "2500");
    cpu_check(t, &r, CPU_ENDED, 2500, true,
              "a program that waits while its child works is not idle, and the time of the child, which has ended, is counted");
    r = cpu_run((ProcOptions){.cpu_limit_ms = 500}, "leave-child", CPU_FOREVER);
    cpu_check(t, &r, CPU_CPU_STOPPED, 500, true, "a child that goes on working after the program ended is stopped at the processor limit");
    r = cpu_run((ProcOptions){.kill_tree_on_close = true}, "limit-child", "500");
    cpu_check(t, &r, CPU_ENDED, 500, true, "a limited run inside another one: the inner limit works and the outer run counts its time");

    /* no limit: as before there were any */
    r = cpu_run((ProcOptions){0}, "use", "300");
    cpu_check(t, &r, CPU_ENDED, 0, r.cpu_ms == 0, "without a limit and without a job nothing is counted and nothing stopped");
    r = cpu_run((ProcOptions){.kill_tree_on_close = true}, "use", "300");
    cpu_check(t, &r, CPU_ENDED, 300, true, "in a job without a limit the time is counted and nothing stopped");

    /* the priority */
    {
        static const struct {
            DWORD asked;
            const char *what;
        } CASES[] = {{BELOW_NORMAL_PRIORITY_CLASS, "a program starts at Below Normal when that is asked for"},
                     {IDLE_PRIORITY_CLASS, "a program starts at Idle when that is asked for"},
                     {0, "without a priority a program starts at the one that Windows gives it"}};
        DWORD own = GetPriorityClass(GetCurrentProcess());
        if (own != IDLE_PRIORITY_CLASS && own != BELOW_NORMAL_PRIORITY_CLASS) own = NORMAL_PRIORITY_CLASS;
        for (size_t i = 0; i < N(CASES); i++) {
            char *want = np_fmt("%lx", CASES[i].asked ? CASES[i].asked : own);
            r = cpu_run((ProcOptions){.priority_class = CASES[i].asked}, "class", "");
            cpu_check(t, &r, CPU_ENDED, 0, r.out && strcmp(r.out, want) == 0, CASES[i].what);
            free(want);
        }
    }

    /* a loaded PC: the only processor that the child may use is taken for 8 s */
    {
        Busy busy = {0};
        DWORD_PTR ours = 0, all = 0;
        HANDLE h;
        char *mask;
        GetProcessAffinityMask(GetCurrentProcess(), &ours, &all);
        while (ours & (ours - 1)) ours &= ours - 1; /* the last one */
        busy.core = ours;
        mask = np_fmt("%llx", (unsigned long long)ours);
        h = CreateThread(NULL, 0, keep_busy, &busy, 0, NULL);
        r = cpu_run((ProcOptions){.idle_limit_ms = 3000, .priority_class = BELOW_NORMAL_PRIORITY_CLASS, .on_output = child_came,
                                  .output_ctx = &busy}, "one-core", mask);
        busy.over = 1;
        if (h) {
            WaitForSingleObject(h, INFINITE);
            CloseHandle(h);
        }
        cpu_check(t, &r, CPU_ENDED, 50, h && busy.child_came, "a program that waits for its share of a busy processor is not idle");
        free(mask);
    }

    /* a PC that slept, or that gave the watcher no turn */
    {
        Away a = {0};
        char *name = np_fmt("Local\\umvsc2_cpu_%lu", GetCurrentProcessId());
        a.go = CreateEventA(NULL, TRUE, FALSE, name);
        sb_init(&a.seen);
        r = cpu_run((ProcOptions){.idle_limit_ms = 4000, .cpu_limit_ms = 30000, .on_output = away_heard, .output_ctx = &a,
                                  .should_stop = away_for_a_gap, .stop_ctx = &a}, "event", name);
        cpu_check(t, &r, CPU_ENDED, 0, a.done && r.out && strstr(r.out, "done"),
                  "6 s in which nobody looked do not reach an idle limit of 4 s");
        sb_free(&a.seen);
        if (a.go) CloseHandle(a.go);
        free(name);
    }
    {
        Away a = {0};
        sb_init(&a.seen);
        r = cpu_run((ProcOptions){.cpu_limit_ms = 500, .on_output = away_heard, .output_ctx = &a,
                                  .should_stop = away_until_the_end, .stop_ctx = &a}, "last", "1000");
        cpu_check(t, &r, CPU_ENDED, 1000, a.done && r.out && strstr(r.out, "done"),
                  "a run that ended by itself before the look that finds it over the limit keeps its exit code and output");
        sb_free(&a.seen);
    }
}

/* ---- game ---- */

static int by_text(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* This program under the name mvc2dc.exe, as the game of a run folder. It says in seen.txt how it was started, adds a line
 * to COUNTS/game, writes a log and a row for each job as the game does. The names of the jobs say what else it does; after
 * "--" the first argument is that name. */
static int game_stand_in(int argc, char **argv)
{
    static const char JOBS[] = "--measure-movelist=", ROWS[] = "--measure-out=";
    char *counts = test_files_env("UMVSC2_COUNTS"), *hold = test_files_env("UMVSC2_HOLD"), *path, *jobs, *patch = NULL, *cfg;
    const char *jobs_name = NULL, *out_name = "out.txt";
    StrList env = proc_env_current(), set = {0}, patches = {0}, words = {0}, files = {0}, folders = {0}, ids = {0}, startups = {0};
    StrBuf seen, out;
    wchar_t cwd[4096];
    int code = 0;
    HANDLE h;
    sb_init(&seen);
    sb_init(&out);
    for (int i = 1; i < argc; i++) {
        if (util_startswith(argv[i], JOBS)) jobs_name = argv[i] + sizeof JOBS - 1;
        else if (util_startswith(argv[i], ROWS)) out_name = argv[i] + sizeof ROWS - 1;
        sb_printf(&seen, "argument %s\n", argv[i]);
    }
    for (size_t i = 0; i < env.n; i++)
        if (util_startswith(env.v[i], "MVC2_") || util_startswith(env.v[i], "SDL_WINDOW_")) strlist_push(&set, env.v[i]);
    if (set.n) qsort(set.v, set.n, sizeof *set.v, by_text);
    for (size_t i = 0; i < set.n; i++) sb_printf(&seen, "%s\n", set.v[i]);
    sb_printf(&seen, "priority %lx\n", GetPriorityClass(GetCurrentProcess()));
    test_files_list(".", false, &files);
    for (size_t i = 0; i < files.n; i++) sb_printf(&seen, "file %s\n", files.v[i]);
    test_files_list(".", true, &folders);
    for (size_t i = 0; i < folders.n; i++) sb_printf(&seen, "folder %s\n", folders.v[i]);
    cfg = test_files_read_text("mvc2.cfg");
    sb_printf(&seen, "mvc2.cfg:\n%s", cfg ? cfg : "none\n");
    write_file("seen.txt", seen.s, seen.len);
    GetCurrentDirectoryW(N(cwd), cwd);
    path = test_files_utf8(cwd);
    write_file("cwd.txt", path, strlen(path));
    free(path);
    path = np_join(counts ? counts : ".", "game");
    {
        wchar_t *w = wide(path);
        DWORD put = 0;
        h = CreateFileW(w, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
        WriteFile(h, "run\n", 4, &put, NULL);
        CloseHandle(h);
        free(w);
    }
    free(path);
    test_files_list("patches", true, &patches);
    if (patches.n) patch = patches.v[0];

    jobs = jobs_name ? test_files_read_text(jobs_name) : NULL;
    if (jobs) {
        StrList lines = util_py_splitlines(jobs, false);
        const char *id = "05";
        for (size_t i = 0; i < lines.n; i++) {
            StrList f = util_py_split(lines.v[i], "\t");
            if (strcmp(f.v[0], "CHAR") == 0 && f.n > 1) id = util_xstrdup(f.v[1]);
            if (strcmp(f.v[0], "JOB") == 0 && f.n > 1) {
                const char *startup = strstr(lines.v[i], ",startup:");
                strlist_push(&words, f.v[1]);
                strlist_push(&ids, id);
                strlist_push(&startups, startup ? startup + 9 : "5");
            }
            strlist_free(&f);
        }
        strlist_free(&lines);
    } else if (argc > 1) {
        strlist_push(&words, argv[1]);
    }
    sb_puts(&out, "MVC2MRES 1\nBUILD\tp-1\n");
    for (size_t i = 0; i < words.n; i++) {
        const char *w = words.v[i], *status = "OK", *remark = "-";
        if (strcmp(w, "another-patch") == 0) patch = "p-2";
        else if (strcmp(w, "spin") == 0) use_processor(3600000);
        else if (strcmp(w, "work") == 0) use_processor(1500);
        else if (strcmp(w, "sleep") == 0) Sleep(3600000);
        else if (strcmp(w, "hold") == 0 && hold) let_the_test_save(hold);
        else if (strcmp(w, "crash") == 0) code = 7;
        else if (strcmp(w, "no") == 0) code = 1;
        else if (strcmp(w, "scribble") == 0) { /* as the patch loader's self-check does */
            test_files_mkdirs("patches/_tmp_tamper_test");
            write_file("patches/_tmp_tamper_test/dc_game.dll", "damaged", 7);
        } else if (strcmp(w, "spoil") == 0) {
            write_file("disc/1ST_READ.BIN", "spoilt", 6); /* through the link: the run's file is the installed one */
        } else if (strcmp(w, "no-boot") == 0) {
            status = "UNSELECTABLE";
            remark = "boot_failed";
        }
        if (strcmp(w, "no-row") == 0) continue;
        fprintf(stderr, "job %s %s %s\n", jobs ? ids.v[i] : "05", w, status);
        sb_printf(&out, "RES\t%s\t%s\t%s\t%s\t3\t1\t9\t-\t-\t%s\t-\t-\n",
                  strcmp(w, "foreign") == 0 ? "3a" : jobs ? ids.v[i] : "05", w, status, jobs ? startups.v[i] : "5", remark);
    }
    if (jobs) write_file(out_name, out.s, out.len);
    sb_clear(&out);
    if (words.n && strcmp(words.v[0], "holed-log") == 0) sb_putn(&out, "\0\0\0\0", 4);
    if (patch) sb_printf(&out, "[0] patch_dll: activated %s (patches/%s/dc_game.dll)\n", patch, patch);
    if (words.n && strcmp(words.v[0], "--good-check") == 0) sb_puts(&out, "[7] GOOD PASS all\n");
    if (words.n && strcmp(words.v[0], "--half-check") == 0) sb_puts(&out, "[7] HALF PASS all_but_one\n");
    if (words.n && strcmp(words.v[0], "--bad-check") == 0) sb_puts(&out, "[7] BAD FAIL the sum\n"), code = 1;
    if (words.n && strcmp(words.v[0], "--start-check") == 0) code = 1;
    sb_puts(&out, "[9] MEASURE_MOVELIST frames after the boots=400: ticks=100 restarts=300; resets cached=1 filled=1 full=0\n");
    write_file("mvc2.log", out.s, out.len);
    if (getenv("MVC2_MEASURE_TRACE")) write_file(getenv("MVC2_MEASURE_TRACE"), "a trace", 7);
    return code;
}

/* One more line in a file of COUNTS. */
static void note_run(const char *name)
{
    char *counts = test_files_env("UMVSC2_COUNTS"), *path = np_join(counts ? counts : ".", name), *old = test_files_read_text(path);
    char *now = np_fmt("%srun\n", old ? old : "");
    write_file(path, now, strlen(now));
    free(now);
    free(old);
    free(path);
    free(counts);
}

/* What the queue of the PC does: it notes that it was called, waits for its turn (UMVSC2_TURN is a folder: until the test says
 * so) and starts the rest of its command line with HEAVY_SLOT. */
static int queue_stand_in(int argc, char **argv)
{
    const char **words = util_xcalloc((size_t)argc, sizeof *words);
    char *turn = test_files_env("UMVSC2_TURN");
    ProcOptions opt = {.kill_tree_on_close = true};
    ProcResult r = {0};
    int code = 127, from = argc > 2 && strcmp(argv[2], "--all") == 0 ? 3 : 2;
    note_run("queue");
    if (from == 3) note_run("queue_all");
    if (turn && !let_the_test_save(turn)) return 126;
    SetEnvironmentVariableA("HEAVY_SLOT", "1");
    for (int i = from; i < argc; i++) words[i - from] = proc_utf8_from_ansi(argv[i]);
    if (argc > from && proc_run(words, (size_t)(argc - from), &opt, &r, NULL, NULL)) {
        code = r.code;
        fputs(r.out, stdout);
        fputs(r.err, stderr);
    }
    return code;
}

/* A process that writes into the log of a store as fast as it can. */
static int log_stand_in(const char *store, int lines)
{
    char *path = proc_utf8_from_ansi(store), *err = NULL, reason[300];
    wchar_t *w = wide(path);
    TestStore *s;
    SetEnvironmentVariableW(L"MVC2_TEST_STORE", w);
    if (!test_store_open(".", &s, &err)) return 1;
    memset(reason, 'x', sizeof reason);
    for (int i = 0; i < lines; i++) {
        reason[100 + i % 199] = '\0'; /* lines of many lengths */
        if (!test_store_log(s, "a worktree", "a test", "again", reason, i)) return 1;
        reason[100 + i % 199] = 'x';
    }
    return 0;
}

/* Puts this program as the game and a patch into the made-up dist, with files of all the folders that a run folder links
 * to, a player's own settings and memory card, and a list that names them. */
static bool game_install(const World *w)
{
    static const char DLL[] = "the patch of the game";
    char *dist = np_join(w->root, "ports\\build-dist"), *list = np_join(dist, "build_inputs.txt"), *err = NULL;
    size_t n = 0;
    unsigned char *exe = util_read_bytes_utf8(w->self, &n);
    BuildInputs in;
    bool ok = exe && put_bytes(dist, "mvc2dc.exe", exe, n) && put_text(dist, "patches/p-1/dc_game.dll", DLL) &&
              put_text(dist, "patches/p-1/manifest.json", "{}") && put_text(dist, "movelists/pl05.ml", "a movelist") &&
              put_text(dist, "sections/PL05.SEC", "a section") && put_text(dist, "paintings/PL05.PNT", "a painting") &&
              put_text(dist, "a new folder/one.bin", "a file of a folder that only the list names") &&
              put_text(dist, "mvc2.cfg", "mode = arcade\nlog = off\n") && put_text(dist, "vmu_save_A1.bin", "a card") &&
              build_inputs_read(list, &in, &err);
    if (ok) {
        for (size_t i = 0; i < in.nprograms; i++) {
            if (strcmp(in.programs[i].path, "mvc2dc.exe") == 0) sha256_hex_of(exe, n, in.programs[i].hex);
            else sha256_hex_of(DLL, strlen(DLL), in.programs[i].hex);
        }
        ok = build_inputs_write(list, &in);
        build_inputs_free(&in);
    }
    free(err);
    free(exe);
    free(list);
    free(dist);
    return ok;
}

/* Every file below dir with its hash, one a line. */
static char *snapshot(const char *dir)
{
    StrList l;
    StrBuf sb;
    sb_init(&sb);
    if (!test_files_walk(dir, &l)) sb_puts(&sb, "cannot be listed\n");
    for (size_t i = 0; i < l.n; i++) {
        char *path = test_files_join(dir, l.v[i]), hex[65] = "unreadable";
        sha256_file(path, hex, NULL);
        sb_printf(&sb, "%s %s\n", l.v[i], hex);
        free(path);
    }
    strlist_free(&l);
    return sb_take(&sb);
}

/* A job file of Strider with those jobs, in the scratch folder of the world. Malloc'ed path. */
static char *job_file(const World *w, const char *name, const char *jobs)
{
    StrList l = util_py_split_ws(jobs);
    StrBuf sb;
    char *path = np_join(w->base, name);
    sb_init(&sb);
    sb_puts(&sb, "MVC2MJOB 1\nCHAR\t05\tStrider Hiryu\n");
    for (size_t i = 0; i < l.n; i++) sb_printf(&sb, "JOB\t%s\tNORM\t5LP\tauto\tclose\n", l.v[i]);
    write_file(path, sb.s, sb.len);
    sb_free(&sb);
    strlist_free(&l);
    return path;
}

/* mvc2_test probe, with options (words apart by a blank, or NULL), a job file and the words of tail. */
static int ask_probe(const World *w, const char *options, const char *jobs, char **out)
{
    char *line = np_fmt("probe %s", options ? options : "");
    StrList words = util_py_split_ws(line);
    int code;
    if (jobs) strlist_push(&words, jobs);
    code = ask_words(w, w->root, &words, out, NULL, NULL);
    strlist_free(&words);
    free(line);
    return code;
}

/* Asks, and checks the exit code, the texts that the answer must have (between '|') and whether the game ran for it. */
static void expect_probe(const World *w, const char *what, const char *options, const char *jobs, int code, const char *has, bool runs)
{
    char *out = NULL, *detail;
    size_t before = count_of(w, "game");
    StrList texts = util_py_split(has, "|");
    int got = ask_probe(w, options, jobs, &out);
    bool ok = got == code && count_of(w, "game") - before == (runs ? 1u : 0u);
    for (size_t i = 0; i < texts.n; i++) ok &= strstr(out, texts.v[i]) != NULL;
    detail = np_fmt("wants exit %d, \"%s\", %d run(s); got %s; %zu run(s)", code, has, runs, out, count_of(w, "game") - before);
    check(w->t, ok, detail, "%s", what);
    free(detail);
    free(out);
    strlist_free(&texts);
}

/* The files of the newest probe that is recorded, one a line; and with name the text of that one instead. */
static char *probe_kept(const World *w, const char *name)
{
    char *dir = np_join(w->store, "probe\\game"), *best = NULL, *text;
    StrList keys = {0};
    uint64_t newest = 0;
    test_files_list(dir, true, &keys);
    for (size_t i = 0; i < keys.n; i++) {
        char *folder = test_files_join(dir, keys.v[i]), *report = test_files_join(folder, "report.md");
        TestFileStamp s;
        if (test_files_stamp(report, &s) && (uint64_t)s.written > newest) {
            newest = (uint64_t)s.written;
            free(best);
            best = util_xstrdup(folder);
        }
        free(folder);
        free(report);
    }
    if (!best) {
        text = util_xstrdup("no record");
    } else if (name) {
        char *path = test_files_join(best, name);
        text = test_files_read_text(path);
        if (!text) text = util_xstrdup("no such file");
        free(path);
    } else {
        StrList l;
        test_files_walk(best, &l);
        text = strlist_join(&l, " ");
        strlist_free(&l);
    }
    free(best);
    strlist_free(&keys);
    free(dir);
    return text;
}

static void check_kept(const World *w, const char *what, const char *name, const char *want)
{
    char *text = probe_kept(w, name);
    check(w->t, strcmp(text, want) == 0, text, "%s", what);
    free(text);
}

/* The folders of runs in the store: how many, and does one still have its link to disc? It waits until a game that was
 * killed there has ended, which Windows shows by letting its program be written to. */
static size_t run_folders(const World *w, bool *linked)
{
    char *dir = np_join(w->store, ".tmp");
    StrList l = {0};
    size_t n;
    test_files_list(dir, true, &l);
    *linked = false;
    for (size_t i = 0; i < l.n; i++) {
        char *disc = np_fmt("%s/%s/files/disc/1ST_READ.BIN", dir, l.v[i]);
        char *exe = np_fmt("%s/%s/files/mvc2dc.exe", dir, l.v[i]);
        wchar_t *program = wide(exe);
        for (int tries = 0; tries < 1200 && is_there(exe); tries++) {
            HANDLE h = CreateFileW(program, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                CloseHandle(h);
                break;
            }
            Sleep(50);
        }
        *linked |= is_there(disc);
        free(disc);
        free(exe);
        free(program);
    }
    n = l.n;
    strlist_free(&l);
    free(dir);
    return n;
}

static void section_game(Test *t)
{
    static const char SETTINGS[] = "MVC2_ARMFAST=1\nMVC2_DEV_PATCHES=1\n";
    World w;
    char *dist, *whole, *two, *hold, *mark, *saved, *settings, *s, *now;
    ProcChild first = {0};
    bool linked, ok = world_make(&w, t) && game_install(&w);
    check(t, ok, "see the messages on the console", "the made-up build has a stand-in for the game");
    if (!ok) {
        world_free(&w);
        return;
    }
    dist = np_join(w.root, "ports\\build-dist");
    whole = snapshot(dist);
    two = job_file(&w, "two jobs.txt", "a b");
    hold = job_file(&w, "hold.txt", "hold");
    mark = np_join(w.hold, "read");
    saved = np_join(w.hold, "saved");
    settings = np_join(w.store, "settings.txt");

    /* a run */
    expect_probe(&w, "a probe of two jobs: the teams, the rows, what it cost", NULL, two, 0,
                 "teams: 05 with 00,27 against 00,05,27 (the standard teams)|RES\t05\ta\tOK|RES\t05\tb\tOK|2 rows in |"
                 "400 frames after the boots, 75% of them round restarts", true);
    s = np_fmt("argument --measure-movelist=jobs.txt\nargument --measure-out=out.txt\n%sMVC2_MEASURE_P1_PARTNERS=00,27\n"
               "MVC2_MEASURE_P2=00,05,27\nMVC2_SOUND=0\nMVC2_TEST_RUN=1\nSDL_WINDOW_ACTIVATE_WHEN_SHOWN=0\npriority 4000\n"
               "file SDL3.dll\nfile jobs.txt\nfile mvc2.cfg\nfile mvc2dc.exe\n"
               "folder a new folder\nfolder disc\nfolder movelists\nfolder paintings\nfolder patches\nfolder sections\nmvc2.cfg:\nmode = dc\nlog = on\n", SETTINGS);
    check_kept(&w, "the game gets the standard settings and no MVC2_ variable of the caller, its own settings file and no card, "
                   "at Below Normal", "files/seen.txt", s);
    free(s);
    check_kept(&w, "its record holds what the run wrote and nothing of the build", NULL,
               "inputs.txt output.txt report.md files/cwd.txt files/jobs.txt files/mvc2.cfg files/mvc2.log files/out.txt files/seen.txt");
    expect_probe(&w, "the same probe again is answered from the store", NULL, two, 0,
                 "RES\t05\ta\tOK|RES\t05\tb\tOK|STANDS: this probe ran|Nothing was run.", false);
    s = job_file(&w, "copy.txt", "a b");
    expect_probe(&w, "the same jobs in another file: answered too", NULL, s, 0, "STANDS", false);
    free(s);
    expect_probe(&w, "other teams: it runs, and they are shown", "--teams 1,2/3,4,5", two, 0, "teams: 05 with 01,02 against 03,04,05|2 rows", true);
    s = probe_kept(&w, "files/seen.txt");
    check(t, strstr(s, "MVC2_MEASURE_P1_PARTNERS=01,02\nMVC2_MEASURE_P2=03,04,05\n") != NULL, s, "the game gets them");
    free(s);
    expect_probe(&w, "with a trace and with sound: it runs", "--trace --sound", two, 0, "2 rows", true);
    s = probe_kept(&w, "files/seen.txt");
    check(t, strstr(s, "\nMVC2_MEASURE_TRACE=trace.txt\nMVC2_SOUND=1\n") != NULL, s, "the game gets both");
    free(s);
    expect_probe(&w, "arguments instead of a job file: the game's no is an answer", "--frames 60 -- no", NULL, 1, "The game ended with 1", true);
    s = probe_kept(&w, "files/seen.txt");
    check(t, strstr(s, "argument no\n") && strstr(s, "MVC2_FRAMES=60\nMVC2_HEADLESS=1\n"), s,
          "the game gets the argument, the number of frames, and is told to stay hidden");
    free(s);
    expect_probe(&w, "that answer stands", "--frames 60 -- no", NULL, 1, "STANDS|The game ended with 1", false);
    put_text(dist, "movelists/pl05.ml", "another movelist");
    expect_probe(&w, "an installed file changed: it runs", NULL, two, 0, "2 rows", true);
    put_text(dist, "movelists/pl05.ml", "a movelist");
    put_text(dist, "a new folder/one.bin", "another file");
    expect_probe(&w, "a file changed in a folder that only the list names: it runs", NULL, two, 0, "2 rows", true);
    put_text(dist, "a new folder/one.bin", "a file of a folder that only the list names");
    expect_probe(&w, "changed back: the first answer stands", NULL, two, 0, "STANDS", false);

    /* no answer */
    s = job_file(&w, "scribble.txt", "scribble");
    expect_probe(&w, "a game that writes into patches/", NULL, s, 0, "1 row in", true);
    free(s);
    now = snapshot(dist);
    check(t, strcmp(now, whole) == 0, now, "it wrote into its own folder: the installed build is as it was");
    free(now);
    s = job_file(&w, "short.txt", "a no-row");
    expect_probe(&w, "fewer rows than jobs: no result", NULL, s, 4, "the game wrote 1 rows for 2 jobs. Nothing was recorded.", true);
    expect_probe(&w, "and it is not answered from the store", NULL, s, 4, "Nothing was recorded.", true);
    free(s);
    s = job_file(&w, "boot.txt", "no-boot");
    expect_probe(&w, "a fighter that could not be brought into the match: no result", NULL, s, 4, "Nothing was recorded.", true);
    free(s);
    s = job_file(&w, "crash.txt", "a crash");
    expect_probe(&w, "a game that ends with 7: no result", NULL, s, 4, "the game ended with 7", true);
    free(s);
    s = job_file(&w, "patch.txt", "another-patch");
    expect_probe(&w, "a game that loads another patch than the listed one: no result", NULL, s, 4,
                 "the game loaded the patch p-2, and build_inputs.txt names p-1", true);
    free(s);
    s = job_file(&w, "spoil.txt", "spoil");
    expect_probe(&w, "an installed file that changes while the game runs: no result", NULL, s, 4,
                 "while it ran, disc/1ST_READ.BIN changed. Nothing was recorded.", true);
    free(s);
    put_text(dist, "disc/1ST_READ.BIN", "disc");
    put_text(dist, "patches/p-1/dc_game.dll", "another patch");
    expect_probe(&w, "a patch that is not the listed one: nothing is started", NULL, two, 4,
                 "the installed dc_game.dll is not the one that build_inputs.txt describes", false);
    put_text(dist, "patches/p-1/dc_game.dll", "the patch of the game");
    s = np_join(dist, "mvc2dc.exe");
    {
        size_t n = 0;
        unsigned char *exe = util_read_bytes_utf8(s, &n);
        put_text(dist, "mvc2dc.exe", "another game");
        expect_probe(&w, "a program that is not the listed one: nothing is started", NULL, two, 4,
                     "the installed mvc2dc.exe is not the one that build_inputs.txt describes", false);
        put_bytes(dist, "mvc2dc.exe", exe, n);
        free(exe);
    }
    free(s);
    now = snapshot(dist);
    check(t, strcmp(now, whole) == 0, now, "after all this the installed build is whole");
    free(now);

    /* a build without a list */
    s = np_join(w.base, "old build");
    {
        StrList l;
        test_files_walk(dist, &l);
        for (size_t i = 0; i < l.n; i++) {
            char *from = test_files_join(dist, l.v[i]);
            size_t n = 0;
            unsigned char *b = util_read_bytes_utf8(from, &n);
            if (strcmp(l.v[i], "build_inputs.txt") != 0) put_bytes(s, l.v[i], b, n);
            free(b);
            free(from);
        }
        strlist_free(&l);
    }
    now = snapshot(s);
    {
        StrList words = util_py_split_ws("probe --build");
        for (int i = 0; i < 2; i++) {
            char *out = NULL;
            size_t before = count_of(&w, "game");
            int code;
            words.n = 2;
            strlist_push(&words, s);
            strlist_push(&words, two);
            code = ask_words(&w, w.root, &words, &out, NULL, NULL);
            check(t, code == 0 && strstr(out, "2 rows") && strstr(out, "Nothing was kept") && count_of(&w, "game") == before + 1, out,
                  i ? "a second time it runs again" : "a build without build_inputs.txt can be probed, and nothing is kept");
            free(out);
            free(words.v[2]);
            free(words.v[3]);
        }
        words.n = 2;
        strlist_free(&words);
    }
    {
        char *after = snapshot(s);
        check(t, strcmp(now, after) == 0, after, "that build, whose patches were linked too, is whole");
        free(after);
    }
    free(now);
    free(s);

    /* the limit */
    put_text(w.store, "settings.txt", "# for the test\nprobe limit ms = 500\n");
    s = job_file(&w, "spin.txt", "a spin");
    expect_probe(&w, "over the limit of processor time: stopped, and the way on", NULL, s, 4,
                 "STOPPED probe: it had used |of processor time.|Nothing was recorded.|1 of its 2 jobs were done.|To go on: |--long \"<reason>\"", true);
    expect_probe(&w, "it is not answered from the store", NULL, s, 4, "STOPPED probe", true);
    free(s);
    check(t, run_folders(&w, &linked) == 0, NULL, "no folder of a run is left");
    now = snapshot(dist);
    check(t, strcmp(now, whole) == 0, now, "after a stopped run the installed build is whole");
    free(now);

    /* more time, and the queue */
    s = job_file(&w, "work.txt", "work");
    expect_probe(&w, "a run that needs more than the limit", NULL, s, 4, "STOPPED probe", true);
    expect_probe(&w, "with a reason it has no such limit; without a queue it runs at once", "--long why", s, 0, "1 row in", true);
    expect_probe(&w, "that answer stands for a probe without a reason", NULL, s, 0, "STANDS", false);
    free(s);
    now = np_fmt("queue = \"%s\" --queue\n", w.self);
    write_file(settings, now, strlen(now));
    free(now);
    s = job_file(&w, "queued.txt", "a b c");
    expect_probe(&w, "with a queue in settings.txt it goes through it, and output and exit code come back", "--long why", s, 0, "3 rows in", true);
    check(t, count_of(&w, "queue") == 1, NULL, "the queue was called once");
    expect_probe(&w, "a standing answer needs no queue", "--long why", s, 0, "STANDS", false);
    free(s);
    s = job_file(&w, "slot.txt", "a b c d");
    w.in_slot = true;
    expect_probe(&w, "in a slot of the queue already: it runs", "--long why", s, 0, "4 rows in", true);
    w.in_slot = false;
    free(s);
    s = job_file(&w, "short one.txt", "a");
    expect_probe(&w, "without --long: it runs at once", NULL, s, 0, "1 row in", true);
    check(t, count_of(&w, "queue") == 1, NULL, "none of these called the queue");
    expect_probe(&w, "a probe that stands says how to run it anyway", NULL, s, 0, "STANDS|--again \"<reason>\"", false);
    expect_probe(&w, "with --again it runs", "--again why", s, 0, "1 row in", true);
    check(t, logged(&w, "probe", "again", "why", NULL) == 1 && logged(&w, "probe", "long", "why", NULL) == 3, NULL,
          "each reason of a probe that ran has a line in the log");
    check(t, logged(&w, "probe", "stopped", NULL, NULL) > 0, NULL, "so has each probe that was stopped");
    expect_probe(&w, "a probe with a trace", "--trace", s, 0, "1 row in", true);
    expect_probe(&w, "it stands with its trace", "--trace", s, 0, "STANDS", false);
    write_file(settings, "trace room bytes = 1\n", 21);
    {
        char *other = job_file(&w, "other trace.txt", "b");
        expect_probe(&w, "another one takes all the room for traces", "--trace", other, 0, "1 row in", true);
        free(other);
    }
    expect_probe(&w, "with its trace gone the first runs again for it", "--trace", s, 0, "1 row in", true);
    free(s);
    write_file(settings, "", 0);

    /* the clock, which only the last safety net goes by */
    {
        char *folder = np_join(t->tmp, "a run"), *err = NULL;
        const char *args[] = {"sleep"};
        GameRun g = {.dist = dist, .folder = folder, .args = args, .nargs = 1, .wall_limit_ms = 1000};
        GameRunResult r;
        ok = game_run(&g, &r, &err);
        check(t, ok && r.started && r.stopped && r.note && strstr(r.note, "by the clock"), err ? err : r.note,
              "a game that only waits is stopped by the clock in the end");
        free(err);
        game_run_result_free(&r);
        free(folder);
    }

    /* two at once, and a kill */
    {
        StrList words = util_py_split_ws("probe");
        char *a, *b;
        strlist_push(&words, hold);
        ok = begin_words(&w, &words, &first) && wait_for(mark);
        s = job_file(&w, "beside.txt", "b a");
        expect_probe(&w, "a second probe while one runs", NULL, s, 0, "2 rows", true);
        free(s);
        a = probe_kept(&w, "files/cwd.txt");
        write_file(saved, "", 0);
        ok = proc_wait(&first, 60000) && ok && first.code == 0;
        proc_close(&first);
        b = probe_kept(&w, "files/cwd.txt");
        check(t, ok && strcmp(a, b) != 0 && strstr(a, ".tmp") && strstr(b, ".tmp"), b, "both ran, each in a folder of its own");
        free(a);
        free(b);
        remove_file(mark);
        remove_file(saved);
        strlist_free(&words);

        words = util_py_split_ws("probe --trace");
        strlist_push(&words, hold);
        ok = begin_words(&w, &words, &first) && wait_for(mark);
        proc_kill(&first);
        ok = proc_wait(&first, 60000) && ok;
        proc_close(&first);
        check(t, ok && run_folders(&w, &linked) == 1 && linked, NULL, "a killed probe leaves its folder, with links to the installed build");
        remove_file(mark);
        strlist_free(&words);
    }
    s = job_file(&w, "last.txt", "holed-log");
    expect_probe(&w, "the next one, whose game left a gap in its log", NULL, s, 0, "1 row in |75% of them round restarts", true);
    free(s);
    check(t, run_folders(&w, &linked) == 0, NULL, "it removed that folder");
    now = snapshot(dist);
    check(t, strcmp(now, whole) == 0, now, "and the installed build that the links led to is whole");
    free(now);

    /* what it does not take */
    expect_probe(&w, "neither a job file nor arguments: usage", NULL, NULL, 2, "usage: mvc2_test", false);
    expect_probe(&w, "a file that is no job file: usage", NULL, settings, 2, "is no job file", false);
    expect_probe(&w, "teams that are none: usage", "--teams 1,2", two, 2, "--teams 1,2: ", false);
    {
        StrList words = util_py_split_ws("probe --long");
        char *out = NULL;
        int code;
        strlist_push(&words, " ");
        strlist_push(&words, two);
        code = ask_words(&w, w.root, &words, &out, NULL, NULL);
        check(t, code == 2 && strstr(out, "--long wants the reason"), out, "--long without a reason: usage");
        free(out);
        strlist_free(&words);
    }
    {
        static const char MIXED[] = "MVC2MJOB 1\nCHAR\t05\ts\nJOB\ta\tNORM\t5LP\tauto\tclose\nCHAR\t00\tr\nJOB\tb\tNORM\t5LP\tauto\tclose\n";
        s = np_join(w.base, "mixed.txt");
        write_file(s, MIXED, strlen(MIXED));
        expect_probe(&w, "characters whose standard partners differ: usage", NULL, s, 2, "the standard partners of 05 and 00 differ: give --teams", false);
        expect_probe(&w, "with --teams they run", "--teams 00,27/00,05,27", s, 0, "teams: 05, 00 with 00,27 against 00,05,27|2 rows", true);
        free(s);
    }
    put_text(w.root, "tests/registry/probe.txt", "name probe\nasks ?\nkind check\nwhen change\nrun tests/a.cmd\nreads file:README\n");
    expect(&w, "a registered test may not be called probe", "need", 4, "is the store's folder for probes", NULL, 0);

    free(dist);
    free(whole);
    free(two);
    free(hold);
    free(mark);
    free(saved);
    free(settings);
    world_free(&w);
}

/* ---- measure ---- */

/* A program with a list of what it was built from, as a program of tools/c in the made-up repository. */
static bool put_tool(const World *w, const char *name, const char *from)
{
    size_t n = 0;
    unsigned char *exe = util_read_bytes_utf8(from, &n);
    char *file = np_fmt("%s.exe", name), *to = np_fmt("tools/c/build/%s", file), *list, *toy;
    BuildInput source = {.path = (char *)(uintptr_t)"tools/toy.c"}, program = {.path = file};
    BuildInputs in = {.v = &source, .n = 1, .programs = &program, .nprograms = 1};
    bool ok = exe && put_bytes(w->root, to, exe, n);
    if (exe) sha256_hex_of(exe, n, program.hex);
    sha256_hex_of("options", 7, in.options);
    toy = np_join(w->root, "tools\\toy.c");
    list = np_fmt("%s\\tools\\c\\build\\build_inputs\\%s.txt", w->root, name);
    ok = ok && code_hash_file(toy, CODE_HASH_CODE, source.hex) && build_inputs_write(list, &in);
    free(exe);
    free(file);
    free(to);
    free(list);
    free(toy);
    return ok;
}

/* The jobs of a character: "move" or "move=STARTUP", the startup that the stand-in then measures. */
static void put_jobs(const World *w, int id, const char *jobs)
{
    StrList l = util_py_split_ws(jobs);
    char *name = np_fmt("tools/movelist_measure_jobs/char_%02x.txt", (unsigned)id);
    StrBuf sb;
    sb_init(&sb);
    sb_printf(&sb, "MVC2MJOB 1\nCHAR\t%02x\tSomebody\n", (unsigned)id);
    for (size_t i = 0; i < l.n; i++) {
        size_t n = strcspn(l.v[i], "=");
        sb_printf(&sb, "JOB\t%.*s\tNORM\t5LP\tauto\tclose%s%s\n", (int)n, l.v[i], l.v[i][n] ? ",startup:" : "", l.v[i][n] ? l.v[i] + n + 1 : "");
    }
    put_text(w->root, name, sb.s);
    sb_free(&sb);
    free(name);
    strlist_free(&l);
}

/* Asks, and checks the code, the texts (between '|'; one that begins with '!' must not be there) and how often the game ran. */
static void expect_games(const World *w, const char *what, const char *line, int code, const char *has, size_t games)
{
    char *out = NULL, *detail;
    size_t before = count_of(w, "game");
    StrList texts = util_py_split(has, "|");
    int got = ask_with(w, w->root, line, &out, NULL, NULL);
    bool ok = got == code && count_of(w, "game") - before == games;
    for (size_t i = 0; i < texts.n; i++) {
        bool absent = texts.v[i][0] == '!';
        ok &= (strstr(out, texts.v[i] + absent) != NULL) != absent;
    }
    detail = np_fmt("%s wants exit %d, \"%s\", %zu game(s); got %s; %zu game(s)", line, code, has, games, out, count_of(w, "game") - before);
    check(w->t, ok, detail, "%s", what);
    free(detail);
    free(out);
    strlist_free(&texts);
}

/* The runner of a few suites: one passes, one of two parts fails, one is lost. */
static int suites_stand_in(int argc, char **argv)
{
    char *counts = test_files_env("UMVSC2_COUNTS"), *path = np_join(counts ? counts : ".", "suites"), *old = test_files_read_text(path);
    char *now = np_fmt("%srun\n", old ? old : "");
    if (argc == 2 && strcmp(argv[1], "--list") == 0) return puts("quick\t1\tfast\none\t1\tslow\nsplit\t2\tslow\nlost\t1\tslow"), 0;
    write_file(path, now, strlen(now));
    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "lost") == 0) puts("lost: no result, 1 failure: the child of share 1 ended with exit code 3 without a line for it");
        else if (strcmp(argv[i], "split#2") == 0) puts("test_split.c:3: it is not so\nsplit#2: 2 checks, 1 failures, 0.020 s");
        else printf("%s: 3 checks, 0 failures, 0.010 s\n", argv[i]);
    }
    printf("total: %d suites, 8 checks, 2 failures, 0.030 s\n", argc - 2);
    return 1;
}

static void section_measure(Test *t)
{
    static const char CAST_TEST[] =
        "name cast\nasks Are the rows the same?\nkind measurement\nparts 05 06 27\n"
        "run measure_movelists --repo-root {root} --chars {part} --dist {dist} --out-dir {out}\n"
        "accepted tools/movelist_measured/char_{part}.txt\nteam {part} with 05,05 against 05,05,05\n"
        "team 27: 27 with 05,06 against 05,05,05\nreads game:shared game:team file:tools/movelist_measure_jobs/char_{part}.txt\n"
        "when change\npc 2 at once\n";
    static const char SUITES[] = "name suites\nasks Do they pass?\nkind check\nparts suites fake_suites\nrun {runner} --exact {parts}\n"
                                 "reads file:README\nwhen release\n";
    static const char CHECKS[] = "name checks\nasks Do they pass?\nkind check\nparts checks\nwithout measure-it: it is the measuring run\n"
                                 "run {dist}/mvc2dc.exe --{part}\npasses good-check: GOOD PASS all\npasses bad-check: BAD PASS\npasses start-check: START PASS\npasses half-check: HALF PASS all\n"
                                 "reads game:shared\nwhen release\npc 2 at once\n";
    static const char TABLE[] = "#define CHECK_ROWS(X) \\\n"
                                "    X(good, CF_FLAG, \"good-check\", 0, 1, 0, 0, good_cli, \\\n      \"one (with, a comma)\") \\\n"
                                "    X(half, CF_FLAG, \"half-check\", 0, 1, 1, 0, half_cli, \"two\") \\\n"
                                "    X(bad, CF_FLAG, \"bad-check\", 0, 1, 0, 0, bad_cli, \"\") \\\n"
                                "    X(start, CF_FLAG, \"start-check\", 0, 1, 0, 0, start_cli, \"\") \\\n"
                                "    X(measure, CF_OPT, \"measure-it\", 2, 1, 0, 0, run_it, \"three\") \\\n%s"
                                "    X(config, CF_OPT, \"config\", 1, 0, 0, 0, 0, \"no check\")\n\nint x;\n";
    static const char NEW_CHECK[] = "    X(fresh, CF_FLAG, \"fresh-check\", 0, 1, 0, 0, fresh_cli, \"new\") \\\n";
    static const char ROW[] = "RES\t%s\t%s\tOK\t%s\t3\t1\t9\t-\t-\t-\t-\t-\n";
    World w;
    char *s, *dir, *exe, *dist, *whole = NULL, *now, *settings;
    bool linked, ok = world_make(&w, t) && game_install(&w);
    dir = np_parent(w.self);
    exe = np_join(dir, "measure_movelists.exe");
    s = np_fmt(TABLE, "");
    dist = np_join(w.root, "ports\\build-dist");
    settings = np_join(w.store, "settings.txt");
    ok = ok && put_tool(&w, "measure_movelists", exe) && put_text(w.root, "tests/registry/cast.txt", CAST_TEST) &&
         put_text(w.root, "tests/registry/checks.txt", CHECKS) && put_text(w.root, "ports/port/sdl/check_flags.h", s);
    free(s);
    free(dir);
    free(exe);
    check(t, ok, "see the messages on the console", "the made-up build has a stand-in for the game, and the built measure_movelists");
    if (!ok) goto done;
    whole = snapshot(dist);
    put_jobs(&w, 0x05, "a sp_b:* c");
    put_jobs(&w, 0x06, "a");
    put_jobs(&w, 0x27, "a b c d");
    { /* the accepted rows of 05: another order, a stamp, and a row without its last fields */
        char *a = np_fmt(ROW, "05", "c", "5"), *c = np_fmt(ROW, "05", "a", "5");
        s = np_fmt("MVC2MRES 1\nSTAMP\tx\ty\tz\n%s%sRES\t05\tsp_b:*\tOK\t5\t3\t1\t9\t-\t-\t-\t-\t-\n", a, c);
        put_text(w.root, "tools/movelist_measured/char_05.txt", s);
        free(s);
        free(a);
        free(c);
    }

    /* the rows and the verdict */
    expect_games(&w, "rows in another order and beside a stamp are equal", "run cast/05", 0, "PASS cast/05|!accepted", 1);
    s = recorded(&w, "cast", "seen.txt");
    check(t, s && strstr(s, "MVC2_MEASURE_P1_PARTNERS=05,05\nMVC2_MEASURE_P2=05,05,05\nMVC2_SOUND=0\nMVC2_TEST_RUN=1\n") &&
                 !strstr(s, "MVC2_MEASURE_P1_TYPES"),
          s, "the game gets the team of the test's file and nothing of the caller's MVC2_ variables");
    free(s);
    expect_games(&w, "it stands", "run cast/05", 0, "STANDS: 1 of 1 parts passed", 0);
    s = np_fmt("MVC2MRES 1\nRES\t05\ta\tOK\t4\t3\t1\t9\t-\t-\t-\t-\t-\nRES\t05\tc\tOK\t5\t3\t1\t9\t-\t-\t-\t-\t-\nRES\t05\tgone\tOK\n");
    put_text(w.root, "tools/movelist_measured/char_05.txt", s);
    free(s);
    expect_games(&w, "the accepted file changed after a pass: a failure without a run, and each difference is named", "run cast/05", 1,
                 "cast/05 FAILED|a: startup \"5\", accepted \"4\"|sp_b:*: a new row, accepted has none|gone: no row, accepted has one|"
                 "Nothing was run.", 0);
    expect_games(&w, "need tells it, and it is not due", "need", 0, "of which 1 failed: cast/05|!cast/05  ", 0);
    expect_games(&w, "a part without a result cannot be accepted", "accept cast/06", 3, "NOT ACCEPTED cast/06", 0);
    expect_games(&w, "accept writes the rows", "accept cast/05", 0, "ACCEPTED cast/05, which differed in 3 rows|1 file written", 0);
    s = np_join(w.root, "tools\\movelist_measured\\char_05.txt");
    now = test_files_read_text(s);
    check(t, now && strstr(now, "RES\t05\ta\tOK\t5\t") && strstr(now, "RES\t05\tsp_b:*\tOK\t") && !strstr(now, "gone"), now, "they are in the file");
    free(now);
    free(s);
    expect_games(&w, "then it passes, without a run", "run cast/05", 0, "STANDS: 1 of 1 parts passed", 0);

    /* side by side */
    expect_games(&w, "the other parts run, the one with the most jobs first; without accepted rows they fail", "run cast", 1,
                 "running cast/27\r\nrunning cast/06|FAILED cast/27|FAILED cast/06|!running cast/05", 2);
    expect_games(&w, "accept takes the whole test", "accept cast", 0, "ACCEPTED cast/06|ACCEPTED cast/27|2 files written", 0);
    expect_games(&w, "need is empty of it", "need", 0, "!cast/|3 parts", 0);
    put_text(w.root, "src/pls06_01.c", "void pls06_01_set( void )\n{\n    go();\n}\n");
    expect_games(&w, "a source of character 06 that is not built: 06 and 27, whose partner it is, are refused", "run cast", 3,
                 "REFUSED cast/06: the installed build does not have your change to src/pls06_01.c|REFUSED cast/27|!REFUSED cast/05", 0);
    install(&w, w.root, NULL);
    game_install(&w);
    put_tool(&w, "measure_movelists", (exe = np_join(dir = np_parent(w.exe), "measure_movelists.exe")));
    free(exe);
    free(dir);
    expect_games(&w, "once it is built, the same two are due and 05 stands", "need", 0,
                 "cast/06  src/pls06_01.c changed since v1|cast/27  src/pls06_01.c changed since v1|!cast/05", 0);
    expect_games(&w, "and run", "run cast", 0, "PASS cast/06|PASS cast/27|!running cast/05", 2);

    /* what is no result */
    put_jobs(&w, 0x05, "a no-row c");
    expect_games(&w, "fewer rows than jobs, although the game ended with 0", "run cast/05", 4, "it wrote 2 rows for 3 jobs: none for no-row|Nothing was recorded", 1);
    put_jobs(&w, 0x05, "a no-boot c");
    expect_games(&w, "a fighter that could not be brought into the match", "run cast/05", 4, "no-boot is UNSELECTABLE|Nothing was recorded", 1);
    put_jobs(&w, 0x05, "a foreign c");
    expect_games(&w, "a row of another character", "run cast/05", 4, "it wrote rows of another character (char_3a.txt)|Nothing was recorded", 1);
    put_jobs(&w, 0x05, "a crash c");
    expect_games(&w, "a game that crashed", "run cast/05", 4, "the measuring ended with 1|Nothing was recorded", 1);
    check(t, records_of(&w, "cast") == 5, NULL, "none of them left a record");

    /* one that hangs does not disturb the others */
    free(whole);
    whole = snapshot(dist);
    put_text(w.store, "settings.txt", "part limit ms = 6000\n");
    put_jobs(&w, 0x05, "a c");
    put_jobs(&w, 0x06, "spin b c d e f");
    put_jobs(&w, 0x27, "a b=6 c d");
    expect_games(&w, "a part that never ends is stopped, the others are recorded", "run cast", 4,
                 "running cast/06|COULD NOT RUN cast/06: it was stopped, as it had used|FAILED cast/27|b: startup \"6\", accepted \"5\"|FAILED cast/05|"
                 "sp_b:*: no row, accepted has one", 3);
    remove_file(settings);
    check(t, run_folders(&w, &linked) == 0 && !linked, NULL, "no run folder is left");
    now = snapshot(dist);
    check(t, strcmp(now, whole) == 0, now, "the build that they were linked to is as it was");
    free(now);

    /* two results */
    put_text(w.root, "VERSION", "v2\n");
    put_jobs(&w, 0x27, "a b=7 c d");
    expect_games(&w, "a second result, on another version", "run cast/27", 1, "b: startup \"7\", accepted \"5\"", 1);
    expect_games(&w, "compare says how two versions differ, and runs nothing", "compare cast v1 v2", 4,
                 "cast/27  b: startup \"7\", the first \"6\"|cast/05: no result of v2|Nothing was run.", 0);
    expect_games(&w, "compare of a version with itself", "compare cast/27 v2 v2", 0, "The same: 27.|1 the same, 0 not", 0);
    expect_games(&w, "compare of what nobody ran", "compare cast/27 v2 v9", 4, "cast/27: no result of v9 is recorded", 0);

    /* the self-checks of the game */
    expect_games(&w, "the parts are the checks of the game's table; exit code 0 without the log line is a failure", "run checks", 4,
                 "PASS checks/good-check|FAILED checks/bad-check|BAD FAIL the sum|"
                 "COULD NOT RUN checks/start-check: the game ended with 1, and its log names nothing that failed|"
                 "FAILED checks/half-check|its log has no \"HALF PASS all\"|!measure-it", 4);
    s = recorded(&w, "checks/half-check", "seen.txt");
    now = recorded(&w, "checks/good-check", "seen.txt");
    check(t, s && now && !strstr(s, "MVC2_SOUND") && strstr(now, "MVC2_SOUND=0"), s, "one that the table marks keeps the sound, the other does not");
    free(s);
    free(now);
    s = np_fmt(TABLE, NEW_CHECK);
    put_text(w.root, "ports/port/sdl/check_flags.h", s);
    expect_games(&w, "a new check in the table cannot be forgotten", "need", 4, "has the check --fresh-check: say how it passes", 0);
    free(s);
    s = np_fmt(TABLE, "");
    put_text(w.root, "ports/port/sdl/check_flags.h", s);
    free(s);

    /* a script that is given {dist}, and a file beside the main checkout */
    s = np_parent(w.root);
    put_text(s, "near.txt", "one\n");
    put_text(w.root, "tests/registry/script.txt", "name script\nasks Does it pass?\nkind check\nrun cmd /c exit 0 {dist}\n"
                                                  "reads game:shared beside:near.txt\nwhen release\n");
    expect_games(&w, "a script with {dist} is judged by its exit code: the game's log need not be in the run folder", "run script", 0, "PASS script", 0);
    expect_games(&w, "it stands", "run script", 0, "STANDS", 0);
    put_text(s, "near.txt", "two\n");
    expect_games(&w, "a file beside the main checkout is an input", "run script", 0, "PASS script|!STANDS", 0);
    free(s);

    /* the suites of a runner */
    put_text(w.root, "tests/registry/suites.txt", SUITES);
    expect_games(&w, "a runner that is not built cannot say its suites", "run suites", 3, "REFUSED suites/all: fake_suites cannot say which suites it has", 0);
    put_tool(&w, "fake_suites", w.self);
    expect(&w, "one suite to learn the time, then one run for all the others but the fast ones; one record each, and none for a lost one", "run suites", 4,
           "running suites/one|running suites, 3 parts|FAILED suites/split#2|test_split.c:3: it is not so|COULD NOT RUN suites/lost: the runner gave no result|1 of 3 parts passed",
           "suites", 2);
    expect(&w, "again: only the lost one runs", "run suites", 4, "STANDS: 2 of 4 parts passed, suites/split#2 FAILED|running suites/lost", "suites", 3);
    check(t, records_of(&w, "suites") == 3, NULL, "there are three records");

    { /* this repository's own registry */
        char *repo = np_repo_root(), *err = NULL;
        TestDef *defs = NULL;
        size_t n = 0;
        const TestDef *cast, *checks;
        ok = test_registry_load(repo, &defs, &n, &err);
        cast = ok ? test_registry_find(defs, n, "measure-cast") : NULL;
        checks = ok ? test_registry_find(defs, n, "game-checks") : NULL;
        check(t, cast && cast->parts.n == 56 && checks && checks->parts.n, err, "this checkout's registry can be read, and names every check of the game");
        for (size_t i = 0; cast && i < cast->parts.n; i++) {
            char *path = np_fmt("%s/tools/movelist_measured/char_%s.txt", repo, cast->parts.v[i]);
            MeasureResults rows = {0};
            if (!test_rows_read(path, NULL, &rows, &err)) check(t, false, err, "the accepted rows of %s can be read", cast->parts.v[i]);
            measure_results_free(&rows);
            free(path);
        }
        test_registry_free(defs, n);
        free(err);
        free(repo);
    }
    set_times(&w, "cast", 500, 400);
    expect_games(&w, "a measurement over its limit: where the time goes, in frames and restarts", "run cast --again why", 3,
                 "REFUSED cast, 3 parts: about 10 min expected|The game played |a second in each; 75% of them were round restarts|"
                 "mvc2_test run cast/05 --again \"why\"", 0);
done:
    free(whole);
    free(dist);
    free(settings);
    world_free(&w);
}

/* ---- refuse ---- */

static const char SCRIPT_FLIP[] = "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\flip_%1\"\r\nif %1==u exit /b 0\r\nexit /b %UMVSC2_CODE%\r\n";
static const char SCRIPT_WORK[] = "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\%1\"\r\necho it has begun\r\n\"%UMVSC2_SELF%\" --cpu use %UMVSC2_WORK%\r\nexit /b 0\r\n";
static const char SCRIPT_ROWS[] = "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\rows\"\r\ncopy /y \"%UMVSC2_COUNTS%\\rows.txt\" \"%~1\\char_05.txt\" >nul\r\nexit /b 0\r\n";
static const char SCRIPT_TRACE[] = "@echo off\r\necho run>>\"%UMVSC2_COUNTS%\\trace\"\r\necho 0123456789>\"%~1\\trace.txt\"\r\necho row>\"%~1\\rows.txt\"\r\nexit /b 0\r\n";
static const char *const REFUSE_FILES[][2] = {
    {"tests/flip.cmd", SCRIPT_FLIP},
    {"tests/work.cmd", SCRIPT_WORK},
    {"tests/rows.cmd", SCRIPT_ROWS},
    {"tests/trace.cmd", SCRIPT_TRACE},
    {"tests/in_t.txt", "trace\n"},
    {"tools/movelist_measure_jobs/char_05.txt", "MVC2MJOB 1\nCHAR\t05\tSomebody\nJOB\tb\tNORM\t5LP\tauto\tclose\n"},
    REGISTRY("flip", "release", "tests/flip.cmd {part}", "parts t u\nreads file:tests/in_x.txt\n"),
    REGISTRY("slow", "change", "tests/count.cmd slow 0", "parts p q r\nreads file:tests/in_x.txt\nlimit 10 s\n"),
    REGISTRY("side", "change", "tests/count.cmd side_{part} 0", "parts p q r\nreads file:tests/in_x.txt\nlimit 10 s\npc 3 at once\n"),
    REGISTRY("first", "release", "tests/work.cmd first", "parts p q r\nreads file:tests/in_x.txt\nlimit 1 s\n"),
    REGISTRY("work", "release", "tests/work.cmd work", "reads file:tests/in_x.txt\n"),
    REGISTRY("solo", "release", "tests/count.cmd solo 1", "reads file:tests/in_x.txt\npc alone\n"),
    REGISTRY("tracer", "release", "tests/trace.cmd {out}", "reads file:tests/in_t.txt\n"),
    {"tests/registry/rows.txt", "name rows\nasks Are the rows the same?\nkind measurement\nparts 05\nrun tests/rows.cmd {out}\n"
                                "accepted tools/movelist_measured/char_{part}.txt\nreads file:tests/in_x.txt\nwhen release\n"},
};

/* The records of a part, or of all parts, say that their runs took this long. cpu below 0: they do not say it, as those of the
 * first mvc2_test do not. */
static void set_times(const World *w, const char *test_part, double seconds, double cpu)
{
    char *dir = np_fmt("%s/%s", w->store, test_part);
    StrList l = np_rglob(dir, "report.md");
    for (size_t i = 0; i < l.n; i++) {
        char *text = test_files_read_text(l.v[i]);
        StrList lines = util_py_split(text ? text : "", "\n");
        StrBuf sb;
        sb_init(&sb);
        for (size_t k = 0; k + 1 < lines.n; k++) {
            if (util_startswith(lines.v[k], "earlier run") || util_startswith(lines.v[k], "processor time")) continue;
            if (util_startswith(lines.v[k], "duration (s): ")) sb_printf(&sb, "duration (s): %.3f\n", seconds);
            else sb_printf(&sb, "%s\n", lines.v[k]);
        }
        if (cpu >= 0) sb_printf(&sb, "processor time (s): %.3f\n", cpu);
        write_file(l.v[i], sb.s, sb.len);
        sb_free(&sb);
        strlist_free(&lines);
        free(text);
    }
    check(w->t, l.n > 0, test_part, "%s has records whose time the test can set", test_part);
    strlist_free(&l);
    free(dir);
}

/* The arguments are words here, as a reason has blanks: "\n" stands between them. */
static void expect_words(const World *w, const char *what, const char *lines, int code, const char *has, const char *script, size_t runs)
{
    StrList words = util_py_split(lines, "\n"), texts = util_py_split(has, "|");
    char *out = NULL, *detail;
    int got = ask_words(w, w->root, &words, &out, NULL, NULL);
    bool ok = got == code && (!script || count_of(w, script) == runs);
    for (size_t i = 0; i < texts.n; i++) {
        bool absent = texts.v[i][0] == '!';
        ok &= (strstr(out, texts.v[i] + absent) != NULL) != absent;
    }
    detail = np_fmt("wants exit %d, \"%s\", %zu run(s); got %s; %zu run(s)", code, has, runs, out, script ? count_of(w, script) : 0);
    check(w->t, ok, detail, "%s", what);
    free(detail);
    free(out);
    strlist_free(&words);
    strlist_free(&texts);
}

/* The lines of the log with that kind whose rest (test, then reason) is this; whole: every line has its six fields. */
static size_t logged(const World *w, const char *test, const char *kind, const char *reason, bool *whole)
{
    char *path = np_join(w->store, "overrides.txt"), *text = test_files_read_text(path);
    StrList lines = util_py_splitlines(text ? text : "", false);
    size_t n = 0;
    if (whole) *whole = text && lines.n > 0 && text[strlen(text) - 1] == '\n';
    for (size_t i = 0; i < lines.n; i++) {
        StrList f = util_py_split(lines.v[i], "\t");
        bool good = f.n == 6 && strlen(f.v[0]) == 23 && *f.v[1] && (strcmp(f.v[5], "-") == 0 || strspn(f.v[5], "0123456789") == strlen(f.v[5]));
        if (whole) *whole &= good;
        n += good && (!test || strcmp(f.v[2], test) == 0) && strcmp(f.v[3], kind) == 0 && (!reason || strcmp(f.v[4], reason) == 0);
        strlist_free(&f);
    }
    strlist_free(&lines);
    free(text);
    free(path);
    return n;
}

static void put_settings(const World *w, const char *text)
{
    char *path = np_join(w->store, "settings.txt");
    write_file(path, text, strlen(text));
    free(path);
}

/* A caller whose turn in the queue does not come before another session has done something. */
typedef struct {
    const World *w;
    World slot;        /* the same, inside a slot */
    const char *other; /* what the other session asks, words between "\n" */
    char *folder, *said;
    int code;
    bool done;
    StrBuf seen;
} Turn;

static void turn_said(void *ctx, int stream, const char *data, size_t n)
{
    Turn *t = ctx;
    char *mark, *saved;
    if (stream != 1 || t->done) return;
    sb_putn(&t->seen, data, n);
    if (!strstr(t->seen.s, "Waiting for its turn")) return;
    t->done = true;
    mark = np_join(t->folder, "read");
    if (wait_for(mark)) { /* the queue has it */
        StrList words = util_py_split(t->other, "\n");
        t->code = ask_words(&t->slot, t->w->root, &words, &t->said, NULL, NULL);
        strlist_free(&words);
    }
    saved = np_join(t->folder, "saved"); /* its turn */
    write_file(saved, "", 0);
    free(saved);
    free(mark);
}

/* caller waits for the queue; meanwhile the other session runs the same at once; then the caller has its turn and runs nothing. */
static void while_it_waits(const World *w, const char *what, const char *caller, const char *other, const char *script)
{
    Turn t = {.w = w, .slot = *w, .other = other, .folder = np_join(w->base, "turn"), .code = -1};
    StrList words = util_py_split(caller, "\n");
    size_t before = count_of(w, script), calls = count_of(w, "queue");
    char *out = NULL, *detail;
    wchar_t *folder = wide(t.folder);
    int code;
    t.slot.in_slot = true;
    np_rmtree(t.folder);
    make_dir(t.folder);
    sb_init(&t.seen);
    SetEnvironmentVariableW(L"UMVSC2_TURN", folder);
    code = ask_words(w, w->root, &words, &out, turn_said, &t);
    SetEnvironmentVariableA("UMVSC2_TURN", NULL);
    free(folder);
    detail = np_fmt("the other: %s\nthe caller: %s\n%zu run(s), %zu call(s) of the queue", t.said ? t.said : "it was not asked", out,
                    count_of(w, script) - before, count_of(w, "queue") - calls);
    check(w->t, t.done && t.code == 0 && code == 0 && count_of(w, script) == before + 1 && count_of(w, "queue") == calls + 1 &&
                    strstr(out, "STANDS"), detail, "%s", what);
    free(detail);
    free(out);
    free(t.said);
    free(t.folder);
    sb_free(&t.seen);
    strlist_free(&words);
}

/* How many traces the test "tracer" has, the one behind the link of its first record too. */
static size_t traces_of(const World *w)
{
    char *dir = np_join(w->store, "tracer");
    StrList l = np_rglob(dir, "trace.txt");
    size_t n = l.n;
    strlist_free(&l);
    free(dir);
    return n;
}

static void run_tracer(const World *w, const char *input)
{
    StrList words = util_py_split_ws("run tracer");
    char *out = NULL;
    put_text(w->root, "tests/in_t.txt", input);
    ask_words(w, w->root, &words, &out, NULL, NULL);
    free(out);
    strlist_free(&words);
}

static void refuse_flakes(const World *w)
{
    static const char ROW[] = "RES\t05\tb\tOK\t%s\t3\t1\t9\t-\t-\t-\t-\t-\n";
    char *rows = np_join(w->counts, "rows.txt"), *five = np_fmt("MVC2MRES 1\n%s", ""), *mark = np_join(w->store, "flip/t/flaky.txt"), *a, *b;
    Test *t = w->t;
    SetEnvironmentVariableA("UMVSC2_CODE", "0");
    expect_words(w, "flake: a first run", "run\nflip", 0, "PASS flip/t|PASS flip/u", "flip_t", 1);
    expect_words(w, "flake: the suspected flake runs once more", "run\nflip/t\n--again\nflake: it looked wrong", 0, "PASS flip/t|!FLAKY", "flip_t", 2);
    expect_words(w, "flake: a second time on the same inputs is refused, with the command to go on", "run\nflip/t\n--again\nFlake: still", 3,
                 "REFUSED flip/t: it was repeated for a suspected flake already|mvc2_test show flip/t", "flip_t", 2);
    check(t, logged(w, "flip/t", "again", "flake: it looked wrong", NULL) == 1 && logged(w, "flip/t", "again", "Flake: still", NULL) == 0, NULL,
          "flake: the one that ran is in the log, the refused one is not");
    SetEnvironmentVariableA("UMVSC2_CODE", "1");
    expect_words(w, "flaky: a repeat that gives another answer marks the part", "run\nflip/t\n--again\nother", 1,
                 "FLAKY flip/t: it passed, and then failed on the same inputs|--again \"fixed: <what>\"", "flip_t", 3);
    put_text(w->root, "tests/registry/flip.txt", "name flip\nasks Does it?\nkind check\nwhen change\nrun tests/flip.cmd {part}\nparts t u\nreads file:tests/in_x.txt\n");
    expect_words(w, "flaky: need names the part with the reason and the way out; the other part stands", "need", 0,
                 "flip/t  marked flaky |it passed, and then failed on the same inputs|!flip/u|flip/t is flaky, and no result of it stands.", NULL, 0);
    expect_words(w, "flaky: nothing of it stands, so it runs without a reason, and its answer does not count", "run\nflip", 1,
                 "STANDS: 1 of 2 parts|FAILED flip/t|is marked flaky", "flip_t", 4);
    expect_words(w, "flaky: show says it as well", "show\nflip/t", 0, "no longer stands: marked flaky", "flip_t", 4);
    SetEnvironmentVariableA("UMVSC2_CODE", "0");
    expect_words(w, "flaky: a first pass after the repair", "run\nflip/t\n--again\nfixed: the race", 0, "PASS flip/t|is marked flaky", "flip_t", 5);
    expect_words(w, "flaky: that one differed from the record, so a pass that agrees comes first", "run\nflip/t\n--again\nfixed: the race", 0,
                 "still marked flaky: once more", "flip_t", 6);
    SetEnvironmentVariableA("UMVSC2_CODE", "7");
    expect_words(w, "flaky: a run without a verdict changes no mark", "run\nflip/t\n--again\nfixed: the race", 4, "COULD NOT RUN", "flip_t", 7);
    SetEnvironmentVariableA("UMVSC2_CODE", "1");
    expect_words(w, "flaky: a failure begins the count again", "run\nflip/t\n--again\nfixed: the race", 1, "is marked flaky", "flip_t", 8);
    SetEnvironmentVariableA("UMVSC2_CODE", "0");
    put_text(w->root, "tests/in_x.txt", "x, repaired\n");
    expect_words(w, "flaky: repaired: the first pass", "run\nflip/t\n--again\nfixed: the race", 0, "still marked flaky: once more", "flip_t", 9);
    expect_words(w, "flaky: the second pass in a row takes the mark away", "run\nflip/t\n--again\nfixed: the race", 0, "no longer marked flaky", "flip_t", 10);
    expect_words(w, "flaky: now it stands", "run\nflip/t", 0, "STANDS: 1 of 1", "flip_t", 10);
    write_file(mark, "x", 1);
    expect_words(w, "flaky: a mark that cannot be read is a mark", "need", 0, "flip/t|its mark cannot be read", "flip_t", 10);
    remove_file(mark);

    /* a measurement: other rows, whatever the accepted ones are */
    free(five);
    a = np_fmt(ROW, "5"), b = np_fmt(ROW, "6");
    five = np_fmt("MVC2MRES 1\n%s", a);
    test_files_write(rows, five, strlen(five));
    expect_words(w, "flaky rows: a first run; there are no accepted rows", "run\nrows", 1, "FAILED rows/05", "rows", 1);
    expect_words(w, "flaky rows: a repeat with the same rows is no flake", "run\nrows\n--again\nflake: odd", 1, "FAILED rows/05|!FLAKY", "rows", 2);
    free(five);
    five = np_fmt("MVC2MRES 1\n%s", b);
    test_files_write(rows, five, strlen(five));
    expect_words(w, "flaky rows: a repeat with other rows is one", "run\nrows\n--again\nother", 1,
                 "FLAKY rows/05: other rows on the same inputs (b: startup \"6\", before \"5\")", "rows", 3);
    expect_words(w, "flaky rows: they cannot be accepted", "accept\nrows", 3, "NOT ACCEPTED rows/05: no result stands (marked flaky", "rows", 3);
    expect_words(w, "flaky rows: a repaired one gives the same rows", "run\nrows\n--again\nfixed: it", 1, "still marked flaky", "rows", 4);
    expect_words(w, "flaky rows: twice", "run\nrows\n--again\nfixed: it", 1, "no longer marked flaky", "rows", 5);
    free(a);
    free(b);
    free(five);
    free(rows);
    free(mark);
}

static void refuse_times(const World *w)
{
    Test *t = w->t;
    expect_words(w, "time: three parts that never ran", "run\nslow\nside\n--long\nto have records", 0, "PASS slow/r|PASS side/r", "slow", 3);
    check(t, logged(w, "slow/p,q,r", "long", "to have records", NULL) == 1, NULL, "time: a line in the log for --long, with the parts");
    set_times(w, "slow", 6, 5.5);
    set_times(w, "side", 9, 8.5);
    expect_words(w, "time: a result of the first mvc2_test, which says no processor time, stands", "run\nslow", 0, "STANDS: 3 of 3", "slow", 3);
    set_times(w, "slow/q", 9, -1);
    expect_words(w, "time: with and without processor time on record it stands", "run\nslow", 0, "STANDS: 3 of 3", "slow", 3);
    set_times(w, "slow/q", 9, 8);
    put_text(w->root, "tests/in_x.txt", "x once more\n");
    expect_words(w, "time: over the limit: refused, with the time, the slowest parts and the commands", "run\nslow", 3,
                 "REFUSED slow, 3 parts: about 19 s expected, and the limit of slow is 10 s|slowest parts: q 8 s, p 6 s|mvc2_test run slow/p|"
                 "mvc2_test run slow --long \"<reason>\"|are no reasons|docs/TESTING.md", "slow", 3);
    expect_words(w, "time: need says so as well, with the time by the clock", "need", 0, "slow is over its limit|!side is over", "slow", 3);
    expect_words(w, "time: times has it first, and side by side within its limit", "times", 0, "slow |21 s|limit 10 s|OVER ITS LIMIT|9 s", "slow", 3);
    expect_words(w, "time: a part of it is within the limit", "run\nslow/p", 0, "PASS slow/p", "slow", 4);
    expect_words(w, "time: parts side by side count as such: 26 s of work at three a time are 9 s", "run\nside", 0, "PASS side/p|PASS side/q|PASS side/r|!REFUSED", "side_r", 2);
    expect_words(w, "time: --again does not lift the limit", "run\nslow\n--again\nwhy not", 3, "REFUSED slow, 3 parts|--again \"why not\"", "slow", 4);
    check(t, logged(w, NULL, "again", "why not", NULL) == 0, NULL, "time: a refused run is no override");
    expect_words(w, "time: --long does, and --again beside it takes the part that stands", "run\nslow\n--again\nwhy not\n--long\nit must", 0,
                 "PASS slow/p|PASS slow/q|PASS slow/r", "slow", 7);
    check(t, logged(w, "slow/p,q,r", "long", "it must", NULL) == 1 && logged(w, "slow/p", "again", "why not", NULL) == 1, NULL,
          "time: a line for each reason, each with the parts that needed it");
    set_times(w, "slow", 4.1, 4);
    put_text(w->root, "tests/in_x.txt", "x and noise\n");
    expect_words(w, "time: a little over the limit is noise", "run\nslow", 0, "PASS slow/r|!REFUSED", "slow", 10);
    set_times(w, "slow", 20, 3);
    put_text(w->root, "tests/in_x.txt", "x on a loaded PC\n");
    expect_words(w, "time: a loaded PC makes the clock long, not the work; but waiting counts for a third", "run\nslow", 3, "about 20 s expected", "slow", 10);
    set_times(w, "slow", 9, 3);
    expect_words(w, "time: three times the clock on a loaded PC is within the limit", "run\nslow", 0, "PASS slow/r|!REFUSED", "slow", 13);

    /* no time known */
    SetEnvironmentVariableA("UMVSC2_WORK", "1000");
    expect_words(w, "no time known: one part runs, and the rest is judged by it", "run\nfirst", 3,
                 "PASS first/p|REFUSED first, 2 parts: about 2 s expected|mvc2_test run first/q", "first", 1);
    check(t, records_of(w, "first") == 1, NULL, "no time known: the record of that part is kept");
    expect_words(w, "no time known: the same again is refused at once", "run\nfirst", 3, "STANDS: 1 of 3|REFUSED first, 2 parts", "first", 1);

    /* a run that takes much longer than usual */
    expect_words(w, "stop: a first run", "run\nwork", 0, "PASS work", "work", 1);
    set_times(w, "work", 0.5, 0.05);
    expect_words(w, "stop: a short run may take many times as long", "run\nwork\n--again\nlook", 0, "PASS work", "work", 2);
    set_times(w, "work", 0.5, 0.5);
    put_settings(w, "least limit ms = 500\n");
    expect_words(w, "stop: twice the usual processor time is no reason to stop it", "run\nwork\n--again\nlook", 0, "PASS work", "work", 3);
    set_times(w, "work", 0.5, 0.5);
    SetEnvironmentVariableA("UMVSC2_WORK", "2000");
    expect_words(w, "stop: four times is: stopped, with the way on", "run\nwork\n--again\nlook at it", 4,
                 "COULD NOT RUN work: it was stopped, as it had used|3 times its usual 0.5 s|Nothing was recorded.|mvc2_test run work --long", "work", 4);
    check(t, logged(w, "work", "stopped", NULL, NULL) == 1 && logged(w, "work", "again", "look at it", NULL) == 1, NULL,
          "stop: a line for the stop, and one for the reason it was started with");
    {
        char *path = np_join(w->store, "work\\all\\stopped.txt"), *text = test_files_read_text(path);
        check(t, text && strstr(text, "it was stopped, as it had used") && strstr(text, "it has begun"), text, "stop: what it printed is kept");
        free(text);
        free(path);
    }
    expect_words(w, "stop: the result from before still stands", "run\nwork", 0, "STANDS: work passed", "work", 4);
    expect_words(w, "stop: with --long it may", "run\nwork\n--again\nlook\n--long\nit grew", 0, "PASS work", "work", 5);
    put_settings(w, "");
}

/* Of several tests only the long ones wait: the short ones and the refusals are answered before that. */
static void queue_long_ones_only(const World *w)
{
    Turn t = {.w = w, .slot = *w, .other = "run\nside", .folder = np_join(w->base, "turn"), .code = -1};
    StrList words = util_py_split("run\nside\nslow/p,q\nsolo\nfirst\n--again\nboth", "\n");
    size_t slow = count_of(w, "slow"), solo = count_of(w, "solo"), side = count_of(w, "side_p");
    size_t calls = count_of(w, "queue"), alone = count_of(w, "queue_all");
    char *out = NULL, *turn;
    wchar_t *folder = wide(t.folder);
    int code;
    t.slot.in_slot = true;
    set_times(w, "side", 2, 0.1);
    set_times(w, "slow", 12, 0.1);
    set_times(w, "solo", 2, 0.1);
    set_times(w, "first", 30, 30);
    np_rmtree(t.folder);
    make_dir(t.folder);
    sb_init(&t.seen);
    SetEnvironmentVariableW(L"UMVSC2_TURN", folder);
    code = ask_words(w, w->root, &words, &out, turn_said, &t); /* side is asked for by another session while slow waits */
    SetEnvironmentVariableA("UMVSC2_TURN", NULL);
    turn = strstr(out, "Through the PC's queue");
    check(w->t, strstr(t.seen.s, "PASS side/r") && strstr(t.seen.s, "FAILED solo") && strstr(t.seen.s, "REFUSED first") &&
                    strstr(t.seen.s, "Left: slow.") && !strstr(t.seen.s, "PASS slow"), out,
          "queue: the short tests and the refusals are answered before the wait for the long one");
    check(w->t, t.done && t.code == 0 && t.said && strstr(t.said, "STANDS: 3 of 3"), t.said, "queue: they stand for others while the long one waits");
    check(w->t, turn && strstr(turn, "PASS slow/p") && strstr(turn, "PASS slow/q") && !strstr(turn, "side") && !strstr(turn, "solo"), out,
          "queue: its turn is for the long one alone");
    check(w->t, code == 3, out, "queue: the worst of both is the exit code");
    check(w->t, count_of(w, "slow") == slow + 2 && count_of(w, "solo") == solo + 1 && count_of(w, "side_p") == side + 1, out,
          "queue: each ran once, --again or not");
    check(w->t, count_of(w, "queue") == calls + 1 && count_of(w, "queue_all") == alone, out,
          "queue: one turn, and not the whole PC for a short test that is marked alone");
    check(w->t, logged(w, "slow/p", "again", "both", NULL) == 1 && logged(w, NULL, "again", "both", NULL) == 1, NULL,
          "queue: one line in the log for the reason, about the part that stood");
    free(folder);
    free(out);
    free(t.said);
    free(t.folder);
    sb_free(&t.seen);
    strlist_free(&words);
}

static void refuse_queue(const World *w)
{
    char *line = np_fmt("queue = \"%s\" --queue\n", w->self);
    World slot = *w;
    Test *t = w->t;
    slot.in_slot = true;
    put_settings(w, line);
    expect_words(w, "queue: a time that is not known goes through it, alone, and the code and the output come back", "run\nsolo", 1,
                 "Through the PC's queue|not known yet|the answer of solo|FAILED solo", "solo", 1);
    check(t, count_of(w, "queue") == 1 && count_of(w, "queue_all") == 1, NULL, "queue: it was called once, with --all for a test marked alone");
    expect_words(w, "queue: under 10 s nothing is queued", "run\nsolo\n--again\nshort", 1, "FAILED solo|!queue", "solo", 2);
    expect_words(w, "queue: nor what stands", "run\nsolo", 1, "STANDS|!queue", "solo", 2);
    check(t, count_of(w, "queue") == 1, NULL, "queue: neither called it");
    set_times(w, "solo", 11, 0.1);
    expect_words(&slot, "queue: nor in a slot already", "run\nsolo\n--again\nin a slot", 1, "FAILED solo|!queue", "solo", 3);
    check(t, count_of(w, "queue") == 1, NULL, "queue: and it was not called");
    set_times(w, "solo", 11, 0.1);
    expect_words(w, "queue: from 10 s by the clock on it is, reason and all", "run\nsolo\n--again\nwith \"quotes\" and blanks", 1,
                 "Through the PC's queue, as this takes about 11 s|FAILED solo", "solo", 4);
    check(t, count_of(w, "queue") == 2 && logged(w, "solo", "again", "with \"quotes\" and blanks", NULL) == 1, NULL, "queue: one call, one line in the log");
    set_times(w, "slow", 12, 11);
    put_text(w->root, "tests/in_x.txt", "x for the queue\n");
    expect_words(w, "queue: what is refused does not wait for a turn", "run\nslow", 3, "REFUSED slow|!Through", "slow", 13);
    while_it_waits(w, "queue: while a call waits, another session runs the same: no lock is held, and nothing runs a second time", "run\nslow/p",
                   "run\nslow/p", "slow");
    set_times(w, "slow/p", 12, 11);
    while_it_waits(w, "queue: the same for --again: a result from after it was asked is the answer", "run\nslow/p\n--again\none",
                   "run\nslow/p\n--again\ntwo", "slow");
    check(t, count_of(w, "queue_all") == 2, NULL, "queue: --all only for the test marked alone");
    put_settings(w, "queue = umvsc2_no_such_queue\n");
    set_times(w, "slow/q", 12, 11);
    expect_words(w, "queue: one that cannot be started is said, and nothing ran", "run\nslow/q", 4, "the queue (umvsc2_no_such_queue) could not be started", "slow", 15);
    put_settings(w, line);
    queue_long_ones_only(w);
    put_settings(w, "");
    free(line);
}

static void refuse_log(const World *w)
{
    char *saved = np_join(w->hold, "saved"), *mark = np_join(w->hold, "read"), *store = np_join(w->base, "log store"), *path;
    ProcChild ch = {0}, many[6];
    StrList words = util_py_split("run\nhold\n--again\nlook\tat\r\nthis\xE2\x80\xA8now", "\n"), hold = util_py_split_ws("run hold");
    World other = *w;
    bool whole = false, ok;
    size_t n;
    Test *t = w->t;
    free(words.v[4]); /* the reason has a line end of its own */
    words.v[3] = (free(words.v[3]), np_fmt("look\tat\r\nthis\xE2\x80\xA8now"));
    words.n = 4;
    make_dir(w->hold);
    write_file(saved, "", 0);
    path = NULL;
    ask_words(w, w->root, &hold, &path, NULL, NULL);
    free(path);
    remove_file(saved);
    remove_file(mark);
    ok = begin_words(w, &words, &ch) && wait_for(mark);
    proc_kill(&ch);
    proc_wait(&ch, 60000);
    proc_close(&ch);
    write_file(saved, "", 0);
    check(t, ok && logged(w, "hold", "again", NULL, NULL) == 0, NULL, "log: a run that is killed cannot write its line");
    expect_words(w, "log: the next look has it; the newest first, tabs and line ends made harmless", "log", 0,
                 "again    hold  look at  this now (its end was not seen: killed?)  (time not known|The file: ", NULL, 0);
    check(t, logged(w, "hold", "again", "look at  this now (its end was not seen: killed?)", &whole) == 1 && whole, NULL,
          "log: every line of the file is whole, with six fields");
    expect_words(w, "log: and only once", "log", 0, "hold", NULL, 0);
    check(t, logged(w, "hold", "again", NULL, NULL) == 1, NULL, "log: one line for it");
    expect_words(w, "the result from before the kill stands", "run\nhold", 0, "STANDS: hold passed", NULL, 0);

    /* six processes at once, 200 lines each */
    other.store = store;
    make_dir(store);
    ok = true;
    for (size_t i = 0; i < N(many); i++) {
        const char *argv[] = {w->self, "--log", store, "200"};
        ProcSpawnOptions opt = {.creation_flags = CREATE_NO_WINDOW, .show_window = -1, .std_nul = true};
        many[i] = (ProcChild){0};
        ok &= proc_spawn(argv, N(argv), &opt, &many[i], NULL, NULL);
    }
    for (size_t i = 0; i < N(many); i++) {
        ok &= proc_wait(&many[i], 120000) && many[i].code == 0;
        proc_close(&many[i]);
    }
    n = logged(&other, "a test", "again", NULL, &whole);
    check(t, ok && whole && n == 200 * N(many), NULL, "log: six processes write 200 lines each at once, and every line is there and whole");
    free(store);
    free(saved);
    free(mark);
    strlist_free(&words);
    strlist_free(&hold);
}

static void refuse_room(const World *w)
{
    char *outside = np_join(w->base, "outside"), *link = NULL, *trace = np_join(outside, "trace.txt");
    char *dir = np_join(w->store, "tracer/all"), *locks = np_join(w->store, ".locks"), *path, *out = NULL;
    StrList l;
    HANDLE h;
    OVERLAPPED at = {0};
    ProcResult r = {0};
    wchar_t *wpath;
    bool ok;
    Test *t = w->t;
    run_tracer(w, "trace 1\n");
    { /* the first record's files are moved out of the store, with a link in their place */
        StrList first = np_rglob(dir, "trace.txt");
        link = first.n ? np_parent(first.v[0]) : util_xstrdup("no record");
        strlist_free(&first);
    }
    {
        const char *argv[] = {"cmd", "/c", "mklink", "/J", link, outside};
        wchar_t *from = wide(link), *to = wide(outside);
        ok = MoveFileExW(from, to, 0) && proc_run(argv, N(argv), NULL, &r, NULL, NULL) && r.code == 0;
        proc_result_free(&r);
        free(from);
        free(to);
    }
    check(t, ok && is_there(trace), link, "room: the files of a record are a link to a folder outside the store");
    run_tracer(w, "trace 2\n");
    run_tracer(w, "trace 3\n");
    path = np_join(link, "trace.txt");
    check(t, records_of(w, "tracer") == 3 && traces_of(w) == 3 && is_there(path), NULL, "room: three records of a part keep their traces");
    free(path);
    run_tracer(w, "trace 4\n");
    check(t, records_of(w, "tracer") == 4 && traces_of(w) == 4, NULL, "room: a fourth record: the traces of the newest three stay");
    run_tracer(w, "trace 1\n");
    check(t, count_of(w, "trace") == 4, NULL, "room: that record still stands");

    /* somebody has the lock of the oldest record with a trace: it is about to be replaced */
    l = np_rglob(dir, "trace.txt");
    { /* the oldest but the one behind the link: trace 2 */
        char *best = NULL, *when = NULL;
        for (size_t i = 0; i < l.n; i++) {
            char *files = np_parent(l.v[i]), *rec = np_parent(files), *report = np_join(rec, "report.md"), *text = test_files_read_text(report);
            char *ended = util_xstrndup(strstr(text, "ended (UTC): ") + 13, 23);
            if (strcmp(files, link) != 0 && (!when || strcmp(ended, when) < 0)) {
                free(best), free(when);
                best = np_name(rec), when = util_xstrdup(ended);
            }
            free(ended), free(text), free(report), free(rec), free(files);
        }
        path = np_fmt("%s\\tracer~all~%.16s", locks, best);
        free(best), free(when);
    }
    strlist_free(&l);
    wpath = wide(path);
    h = CreateFileW(wpath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
    check(t, h != INVALID_HANDLE_VALUE && LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &at), path,
          "room: this test takes the lock of the oldest record with a trace");
    run_tracer(w, "trace 5\n");
    check(t, records_of(w, "tracer") == 5 && traces_of(w) == 5, NULL, "room: the trace of a record that somebody is running stays");
    CloseHandle(h);
    run_tracer(w, "trace 6\n");
    check(t, records_of(w, "tracer") == 6 && traces_of(w) == 4, NULL, "room: once that is over the next run takes it");

    /* a trace is 12 bytes ("echo" writes CR LF) */
    put_settings(w, "trace room bytes = 25\n");
    run_tracer(w, "trace 7\n");
    check(t, records_of(w, "tracer") == 7 && traces_of(w) == 3, NULL, "room: over the size of all traces the oldest go, and the records stay");
    l = util_py_split_ws("show tracer");
    ask_words(w, w->root, &l, &out, NULL, NULL);
    check(t, strstr(out, "This result stands.") != NULL, out, "room: the newest is untouched");
    strlist_free(&l);
    l = np_rglob(w->store, "rows.txt");
    check(t, l.n >= 7, NULL, "room: what else the runs wrote is there");
    strlist_free(&l);
    check(t, is_there(trace) && is_there(link), NULL, "room: nothing behind the link was touched, though its record is the oldest");
    put_settings(w, "");
    free(out);
    free(wpath);
    free(path);
    free(locks);
    free(dir);
    free(trace);
    free(link);
    free(outside);
}

/* "new" with something, or nothing, on standard input. */
static void refuse_new(const World *w)
{
    char *file = np_join(w->root, "tests\\registry\\b.txt"), *fresh = np_join(w->root, "tests\\registry\\c.txt"), *text;
    StrList env = world_env(w);
    Test *t = w->t;
    expect_words(w, "new: without a question: the tests that read the same are shown, and no file is written",
                 "new\nb\n--reads\nfile:tests/in_y.txt", 3,
                 "a: Does a work?|!flip:|REFUSED b: no file was written|mvc2_test new b --reads \"file:tests/in_y.txt\" \"<question>\"", NULL, 0);
    check(t, !is_there(file), NULL, "new: there is no file");
    expect_words(w, "new: a question that would break the file", "new\nb\nDoes it #1 work?", 2, "the question is one line", NULL, 0);
    expect_words(w, "new: an unknown input is told, and the file does not stay", "new\nb\nDoes b work?\n--reads\nfile_tests", 2, "b.txt", NULL, 0);
    check(t, !is_there(file), NULL, "new: still no file");
    expect_words(w, "new: with the question it is written after the list", "new\nb\nDoes b work?\n--reads\nfile:tests/in_y.txt tool:toy", 0,
                 "a: Does a work?|tool: Does tool work?|Written: tests/registry/b.txt", NULL, 0);
    text = test_files_read_text(file);
    check(t, text && strstr(text, "asks     Does b work?\n") && strstr(text, "reads    file:tests/in_y.txt\nreads    tool:toy\n"), text, "new: the file has the question and the inputs");
    free(text);
    expect_words(w, "new: until its command is written the test cannot pass", "run\nb", 4, "COULD NOT RUN b", NULL, 0);
    expect_words(w, "new: a name that is taken", "new\nb\nAgain?", 2, "there is a test b already", NULL, 0);
    expect_words(w, "new: not a name", "new\n../b\nAgain?", 2, "a test's name has small letters", NULL, 0);
    { /* a pipe with the question, and one that never says anything */
        const char *said = "Does c work?\r\nmore";
        for (int silent = 0; silent < 2; silent++) {
            SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
            HANDLE in = NULL, out = NULL;
            STARTUPINFOW si = {.cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES};
            PROCESS_INFORMATION pi = {0};
            DWORD got = 0, code = 99;
            char *line = np_fmt("\"%s\" --root \"%s\" new %s", w->exe, w->root, silent ? "d" : "c");
            wchar_t *cmd = wide(line);
            bool ok = CreatePipe(&in, &out, &sa, 0) != 0;
            SetHandleInformation(out, HANDLE_FLAG_INHERIT, 0);
            si.hStdInput = in;
            SetEnvironmentVariableW(L"MVC2_TEST_STORE", NULL);
            if (!silent) ok &= WriteFile(out, said, (DWORD)strlen(said), &got, NULL) != 0;
            SetEnvironmentVariableA("HEAVY_SLOT", NULL);
            { /* the store of this world, for the one child */
                wchar_t *store = wide(w->store);
                SetEnvironmentVariableW(L"MVC2_TEST_STORE", store);
                ok &= CreateProcessW(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi) != 0;
                SetEnvironmentVariableW(L"MVC2_TEST_STORE", NULL);
                free(store);
            }
            ok = ok && WaitForSingleObject(pi.hProcess, 60000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code);
            if (!ok && pi.hProcess) TerminateProcess(pi.hProcess, 1);
            check(t, ok && code == (silent ? 3u : 0u), line, silent ? "new: on a pipe that never says anything it ends by itself, and writes nothing"
                                                                    : "new: the question may come on standard input");
            CloseHandle(in), CloseHandle(out), CloseHandle(pi.hProcess), CloseHandle(pi.hThread);
            free(line);
            free(cmd);
        }
    }
    text = test_files_read_text(fresh);
    check(t, text && strstr(text, "asks     Does c work?\n"), text, "new: that question is in its file");
    free(text);
    strlist_free(&env);
    free(file);
    free(fresh);
}

static void section_refuse(Test *t)
{
    World w;
    bool ok = world_make(&w, t);
    for (size_t i = 0; i < N(REFUSE_FILES); i++) ok = ok && put_text(w.root, REFUSE_FILES[i][0], REFUSE_FILES[i][1]);
    test_files_mkdirs(w.store);
    test_files_mkdirs(w.counts);
    check(t, ok, "see the messages on the console", "the made-up repository has tests that can flake, take long and leave traces");
    if (!ok) {
        world_free(&w);
        return;
    }
    expect_words(&w, "a reason that says nothing: --again", "run\na\n--again\n ", 2, "--again wants the reason", NULL, 0);
    expect_words(&w, "a reason that says nothing: --again \"flake:\"", "run\na\n--again\nflake: ", 2, "--again wants the reason", NULL, 0);
    expect_words(&w, "a reason that says nothing: --long", "run\na\n--long\n", 2, "--long wants the reason", NULL, 0);
    expect_words(&w, "--again goes with names, not with the list of need", "run\n--needed\n--again\nwhy", 2, "goes with the names of tests", NULL, 0);
    expect_words(&w, "an empty log", "log", 0, "No run was overridden or stopped.", NULL, 0);
    expect_words(&w, "a first run", "run\na", 0, "PASS a/x|PASS a/y", "a_x", 1);
    expect_words(&w, "it stands, and the answer says what is no reason", "run\na", 0, "STANDS|--again \"<reason>\"|are no reasons", "a_x", 1);
    expect_words(&w, "--again runs a part that stands", "run\na/x\n--again\nwe moved house", 0, "PASS a/x|!STANDS", "a_x", 2);
    check(t, records_of(&w, "a") == 2 && logged(&w, "a/x", "again", "we moved house", NULL) == 1, NULL, "one record of the same inputs, and one line in the log");
    expect_words(&w, "the log shows it", "log", 0, "again    a/x  we moved house", NULL, 0);
    refuse_flakes(&w);
    refuse_times(&w);
    refuse_queue(&w);
    refuse_log(&w);
    refuse_room(&w);
    refuse_new(&w);
    world_free(&w);
}

/* ---- traced: suites whose inputs are what they read ---- */

/* The runner of three suites, one of them in two parts. What a suite does is in tests/lists/NAME.txt, which is no input of it: a
 * line each of "read PATH" and "list FOLDER/PATTERN" (what it reads), "change PATH" (a file it changes after that), "fail",
 * "no list" and "nothing" (it writes no list). */
static int lists_stand_in(int argc, char **argv)
{
    char *counts = test_files_env("UMVSC2_COUNTS"), *path = np_join(counts ? counts : ".", "lists"), *old = test_files_read_text(path), *now;
    char *dir = proc_utf8_from_ansi(argc > 3 && strcmp(argv[1], "--reads") == 0 ? argv[2] : "nowhere");
    int i = 1, failures = 0;
    if (argc == 2 && strcmp(argv[1], "--list") == 0) return puts("alpha\t1\tslow\nbeta\t2\tslow\ngamma\t1\tslow\nquick\t1\tfast"), 0;
    now = np_fmt("%srun\n", old ? old : "");
    write_file(path, now, strlen(now));
    fprintf(stderr, "a word on standard error\n");
    while (i < argc && strcmp(argv[i], "--exact") != 0) i++;
    for (i++; i < argc; i++) {
        bool declared = false, fail = false, nothing = false;
        char *spec = np_fmt("tests/lists/%s.txt", argv[i]), *text = test_files_read_text(spec), *file = np_fmt("%s/%s.txt", dir, argv[i]);
        const char *first = "reads";
        StrList lines = util_py_splitlines(text ? text : "", false);
        StrBuf sb;
        sb_init(&sb);
        for (int k = 4; k < argc && strcmp(argv[k], "--exact") != 0; k++) declared |= strcmp(argv[k], argv[i]) == 0;
        for (size_t k = 0; k < lines.n; k++) {
            char hex[65] = "";
            const char *what = strchr(lines.v[k], ' ');
            what = what ? what + 1 : "";
            if (util_startswith(lines.v[k], "read ")) {
                if (!sha256_file(what, hex, NULL)) snprintf(hex, sizeof hex, "absent");
                sb_printf(&sb, "read:%s\t%s\n", what, hex);
            } else if (util_startswith(lines.v[k], "list ")) {
                char *folder = np_parent(what);
                input_log_hash_dir(folder, strrchr(what, '/') + 1, hex);
                sb_printf(&sb, "list:%s\t%s\n", what, hex);
                free(folder);
            } else if (util_startswith(lines.v[k], "change ")) {
                write_file(what, "changed by a run\n", 17);
            } else if (strcmp(lines.v[k], "no list") == 0) {
                first = "no list: it started a program";
            } else {
                fail |= strcmp(lines.v[k], "fail") == 0;
                nothing |= strcmp(lines.v[k], "nothing") == 0;
            }
        }
        now = declared ? np_fmt("declared\n") : np_fmt("%s\n%s", first, sb.s);
        if (!nothing) write_file(file, now, strlen(now));
        if (fail) printf("%s.c:7: the sum is wrong\n", argv[i]);
        printf("%s: 3 checks, %d failures, 0.010 s\n", argv[i], fail);
        failures += fail;
        free(now);
        sb_free(&sb);
        strlist_free(&lines);
        free(file);
        free(text);
        free(spec);
    }
    printf("total: 1 suites, 3 checks, %d failures, 0.010 s\n", failures);
    return failures > 0;
}

static void remove_below(const char *root, const char *name)
{
    char *path = test_files_join(root, name);
    remove_file(path);
    free(path);
}

static void section_traced(Test *t)
{
    static const char LISTS[] = "name lists\nasks Do they pass?\nkind check\nparts suites fake_lists\n"
                                "run {runner} --reads {out} --declared {declared} --exact {parts}\n%sreads file:README\nwhen release\n";
    static const char *const WORKTREE[] = {"worktree", "add", "-q", "--detach", "../second"};
    World w;
    bool ok = world_make(&w, t) && put_tool(&w, "fake_lists", w.self);
    char *registry = np_fmt(LISTS, "declared gamma   # it starts a program\n"), *second = np_join(w.base, "second"), *s, *out = NULL, *path;
    ok = ok && put_text(w.root, "tests/registry/lists.txt", registry) && put_text(w.root, "tests/lists/alpha.txt", "read tests/in_x.txt\n") &&
         put_text(w.root, "tests/lists/beta#1.txt", "list tests/more/*.txt\nread tests/more/one.txt\nread tests/later.txt\n") &&
         put_text(w.root, "tests/lists/beta#2.txt", "read tests/in_y.txt\n") && put_text(w.root, "tests/more/one.txt", "one\n");
    check(t, ok, "see the messages on the console", "the made-up repository is there, with a runner that lists what its suites read");
    if (!ok) goto done;
    expect(&w, "the first run of suites whose reads nobody knows yet", "run lists", 0, "1 of 1 parts passed|3 of 3 parts passed", "lists", 2);
    expect(&w, "again: all of them stand", "run lists", 0, "STANDS: 4 of 4", "lists", 2);
    s = recorded(&w, "lists/alpha", "output.txt");
    check(t, s && strstr(s, "a word on standard error") && strstr(s, "alpha: 3 checks"), s, "a suite's record has what came on standard error, too");
    free(s);

    put_text(w.root, "tests/in_self.txt", "changed\n");
    put_text(w.root, "tests/more/two.md", "two\n");
    expect(&w, "a file that no suite read, and one more that the listed pattern does not fit: all stand", "run lists", 0, "STANDS: 4 of 4", "lists", 2);
    put_text(w.root, "tests/in_x.txt", "x, changed\n");
    expect(&w, "a file that one suite read: only that one is due, and show names the file", "show lists/alpha,beta#2", 0,
           "lists/alpha  PASS|no longer stands: tests/in_x.txt changed since v1|lists/beta#2  PASS", "lists", 2);
    expect(&w, "and only that one runs", "run lists", 0, "running lists/alpha", "lists", 3);
    put_text(w.root, "tests/in_x.txt", "x\n");
    expect(&w, "the file as it was: the older of the two records stands", "run lists", 0, "STANDS: 4 of 4", "lists", 3);
    put_text(w.root, "tests/later.txt", "now\n");
    expect(&w, "a file that a suite looked for and did not find is there now", "show lists/beta#1", 0, "no longer stands: tests/later.txt is there now since v1", "lists", 3);
    remove_below(w.root, "tests/later.txt");
    put_text(w.root, "tests/more/two.txt", "two\n");
    expect(&w, "a new file in a folder that a suite listed", "run lists", 0, "running lists/beta#1", "lists", 4);
    remove_below(w.root, "tests/more/two.txt");
    expect(&w, "without it: the older record", "run lists", 0, "STANDS: 4 of 4", "lists", 4);
    put_text(w.root, "README", "another text\n");
    expect(&w, "the declared suite goes by the reads lines, and only it does", "run lists", 0, "running lists/gamma", "lists", 5);

    ok = world_git(&w, WORKTREE, N(WORKTREE)) && put_text(second, "src/fresh.c", "int fresh(void) { return 1; }\n") &&
         install(&w, second, NULL) && put_text(second, "tests/registry/lists.txt", registry) &&
         put_text(second, "tests/more/one.txt", "one\n");
    path = np_fmt("%s", w.root);
    free(w.root);
    w.root = np_fmt("%s", second);
    ok = ok && put_tool(&w, "fake_lists", w.self);
    free(w.root);
    w.root = path;
    check(t, ok, NULL, "a second worktree of it is there");
    expect_in(&w, second, "in a second worktree the same content stands", "run lists", 0, "STANDS: 4 of 4", "lists", 5);
    put_text(second, "tests/in_y.txt", "y, changed\n");
    expect_in(&w, second, "and what differs there does not", "run lists", 0, "running lists/beta#2", "lists", 6);
    expect(&w, "which takes nothing from the first", "run lists", 0, "STANDS: 4 of 4", "lists", 6);

    /* a suite in parts by its plain name */
    expect(&w, "the plain name of a suite in parts is all of them: run", "run lists/beta", 0, "STANDS: 2 of 2", "lists", 6);
    expect(&w, "show", "show lists/beta", 0, "lists/beta#1  PASS|lists/beta#2  PASS", "lists", 6);
    expect(&w, "compare", "compare lists/beta v1 v1", 0, "The same: beta#1, beta#2.", "lists", 6);
    expect(&w, "accept knows the name, too", "accept lists/beta", 2, "only a measurement has accepted rows", "lists", 6);
    expect(&w, "but no other beginning of it", "run lists/bet", 2, "has no part \"bet\"", "lists", 6);

    /* runs that say nothing for later */
    put_text(w.root, "tests/lists/alpha.txt", "read tests/in_x.txt\nchange tests/in_x.txt\n");
    put_text(w.root, "tests/in_x.txt", "x, again\n");
    expect(&w, "a run that changes what it had read", "run lists/alpha", 0, "1 of 1 parts passed", "lists", 7);
    expect(&w, "its result is about the text it read, so it does not stand", "show lists/alpha", 0, "no longer stands: tests/in_x.txt changed since v1", "lists", 7);
    put_text(w.root, "tests/lists/alpha.txt", "read tests/in_x.txt\nno list\n");
    put_text(w.root, "tests/in_x.txt", "x, once more\n");
    expect(&w, "a suite that nobody can list the reads of gets no record", "run lists/alpha", 4,
           "COULD NOT RUN lists/alpha: nobody can tell what it read: it started a program. Nothing was recorded.", "lists", 8);
    put_text(w.root, "tests/lists/alpha.txt", "nothing\n");
    expect(&w, "nor does one without a list", "run lists/alpha", 4, "the runner wrote no list of what it read. Nothing was recorded.", "lists", 9);

    /* a failure, and another answer on the same content */
    put_text(w.root, "tests/lists/alpha.txt", "read tests/in_x.txt\nfail\n");
    expect(&w, "a suite that fails", "run lists/alpha", 1, "FAILED lists/alpha", "lists", 10);
    expect(&w, "show prints the lines that say what failed", "show lists/alpha", 0, "What it says of the failure:|  alpha.c:7: the sum is wrong", "lists", 10);
    expect(&w, "also when it shows several", "show lists", 0, "lists/alpha  FAILED|  alpha.c:7: the sum is wrong|lists/gamma  PASS", "lists", 10);
    put_text(w.root, "tests/lists/alpha.txt", "read tests/in_x.txt\nread tests/in_y.txt\n");
    ask_words(&w, w.root, &(StrList){.v = (char *[]){(char *)(uintptr_t)"run", (char *)(uintptr_t)"lists/alpha", (char *)(uintptr_t)"--again", (char *)(uintptr_t)"flake: it was fine"}, .n = 4},
              &out, NULL, NULL);
    check(t, out && strstr(out, "FLAKY lists/alpha: it failed, and then passed on the same inputs"), out,
          "another answer on the same content marks it flaky, though it read one file more");
    free(out);

    /* the registry */
    s = np_fmt(LISTS, "");
    put_text(w.root, "tests/registry/lists.txt", s);
    free(s);
    expect(&w, "a suite that is no longer declared: its results by the reads lines do not say what it reads", "show lists/gamma", 0,
           "no longer stands: no result says yet what it reads", "lists", 11);
    s = np_fmt(LISTS, "declared gamma delta\n");
    put_text(w.root, "tests/registry/lists.txt", s);
    free(s);
    expect(&w, "a declared suite that is none", "need", 4, "declared: there is no slow suite delta", "lists", 11);
done:
    free(registry);
    free(second);
    world_free(&w);
}

/* ---- reads: the lists of the built runners ---- */

/* Runs a built runner of this checkout with those arguments; its output, or NULL. */
static char *run_suites(const char *repo, const char *runner, const char *dir, const char *more)
{
    char *exe = np_fmt("%s/" TEST_TOOLS "/%s.exe", repo, runner), *line = np_fmt("--no-times\t--reads\t%s\t%s", dir, more), *out = NULL;
    StrList words = util_py_split(line, "\t"), env = proc_env_current();
    const char *argv[32] = {exe};
    ProcOptions opt = {.timeout_ms = 300000, .kill_tree_on_close = true};
    ProcResult r = {0};
    proc_env_remove(&env, "MVC2_TEST_TMP");
    proc_env_set(&env, "MVC2_TEST_RUN", "1");
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    for (size_t i = 0; i < words.n; i++) argv[1 + i] = words.v[i];
    if (proc_run(argv, 1 + words.n, &opt, &r, NULL, NULL)) {
        out = np_fmt("%s%s", r.out, r.err);
        proc_result_free(&r);
    }
    strlist_free(&words);
    strlist_free(&env);
    free(line);
    free(exe);
    return out;
}

static char *list_of_suite(const char *dir, const char *suite)
{
    char *path = np_fmt("%s/%s.txt", dir, suite), *text = test_files_read_text(path);
    free(path);
    return text;
}

/* has: "|" between the texts, each at the start of a line of the list; "!" before one that may not be there. */
static void check_list(Test *t, const char *dir, const char *suite, const char *has, const char *what)
{
    char *list = list_of_suite(dir, suite), *text = np_fmt("\n%s", list ? list : "");
    StrList want = util_py_split(has, "|");
    bool ok = list != NULL;
    for (size_t i = 0; i < want.n; i++) {
        bool absent = want.v[i][0] == '!';
        char *line = np_fmt("\n%s", want.v[i] + absent);
        ok &= (strstr(text, line) != NULL) != absent;
        free(line);
    }
    text[strlen(text) > 2000 ? 2000 : strlen(text)] = '\0';
    check(t, ok, text, "%s", what);
    strlist_free(&want);
    free(text);
    free(list);
}

static void section_reads(Test *t)
{
    static const char *const SUITES[] = {"code_timing", "fold_group", "span"};
    char *repo = np_repo_root(), *dir = np_join(t->tmp, "lists"), *out;
    TestTree *tree = test_tree_open(repo, NULL);
    out = run_suites(repo, "tools_c_tests", dir, "--declared\tproc\t--exact\tspan\tcode_timing\tproc");
    check(t, out && strstr(out, "span: ") && strstr(out, "code_timing: ") && strstr(out, "total: 3 suites"), out, "the runner of the tools runs with --reads");
    free(out);
    out = run_suites(repo, "move_editor_tests", dir, "--exact\tfold_group\tcol_flow");
    check(t, out && strstr(out, "total: 2 suites"), out, "so does the runner of the editor");
    free(out);
    check_list(t, dir, "proc", "declared", "a suite that is declared has no list and says so");
    check_list(t, dir, "code_timing", "reads|read:src/pl_dmg.c\t|read:include/pl00_def.h\t|list:src/dc/*\t|!read:tools/c/build",
               "a suite that looks one name up in the index of the sources has all of src/ and include/ in its list");
    check_list(t, dir, "span", "reads|!read:|!list:", "a suite that reads its own scratch files only has an empty list");
    /* key_actions, which reads on that thread, takes a minute */
    check_list(t, dir, "fold_group", "reads|!read:|!list:", "so has one that works on the thread of the key events and reads nothing");
    for (size_t i = 0; i < N(SUITES); i++) {
        TestInputs none = {0}, in = {0}, now;
        char *file = np_fmt("%s/%s.txt", dir, SUITES[i]), *err = NULL, *diff = NULL;
        bool ok = test_inputs_add_list(&in, file, &err);
        test_inputs_again(tree, &none, in.v, in.n, &now);
        if (ok) diff = test_inputs_diff(in.v, in.n, now.v, now.n);
        check(t, ok && !diff && strcmp(in.key, now.key) == 0, err ? err : diff, "mvc2_test finds what %s read as the runner found it", SUITES[i]);
        free(diff);
        free(err);
        free(file);
        test_inputs_free(&in);
        test_inputs_free(&now);
    }
    free(run_suites(repo, "tools_c_tests", dir, "--exact\tproc"));
    check_list(t, dir, "proc", "no list: it started a program", "a suite that starts programs and is not declared is found out");
    test_tree_close(tree);
    free(dir);
    free(repo);
}

/* ---- gate: what starts through mvc2_test only ---- */

/* The game looks for a refusal before the first line of its log (ports/port/sdl/main_sdl.c), so that line says that it is past it. */
static bool log_begun(void *log)
{
    char *text = test_files_read_text(log);
    bool begun = text && strstr(text, " started ");
    free(text);
    return begun;
}

/* Runs a program without MVC2_TEST_RUN, or with it as mvc2_test does. args: tabs between; frames: MVC2_FRAMES or NULL; cfg: the
 * folder of its settings and its log; log: that log when the program is stopped once it has begun, or NULL. */
static bool run_gated(const char *exe, const char *cwd, const char *args, const char *frames, bool marked, const char *cfg, char *log,
                      ProcResult *r)
{
    StrList words = *args ? util_py_split(args, "\t") : (StrList){0}, env = proc_env_current();
    const char *argv[16] = {exe};
    ProcOptions opt = {.timeout_ms = 300000, .kill_tree_on_close = true, .use_show_window = true, .show_window = SW_SHOWMINNOACTIVE};
    bool ok;
    util_mkdirs(cfg);
    proc_env_remove(&env, "MVC2_TEST_RUN");
    proc_env_remove(&env, "MVC2_FRAMES");
    proc_env_remove(&env, "MVC2_LOG");
    proc_env_set(&env, "MVC2_CONFIG", cfg);
    proc_env_set(&env, "SDL_WINDOW_ACTIVATE_WHEN_SHOWN", "0");
    if (marked) proc_env_set(&env, "MVC2_TEST_RUN", "1");
    if (frames) proc_env_set(&env, "MVC2_FRAMES", frames);
    opt.env = (const char *const *)env.v;
    opt.nenv = env.n;
    opt.cwd = cwd;
    if (log) opt.should_stop = log_begun, opt.stop_ctx = log;
    for (size_t i = 0; i < words.n && i + 1 < N(argv); i++) argv[1 + i] = words.v[i];
    ok = proc_run(argv, 1 + words.n, &opt, r, NULL, NULL);
    strlist_free(&words);
    strlist_free(&env);
    return ok;
}

/* code: the exit code that is right, or STARTED when the game only has to get past its refusal, where it is stopped; refused: it
 * says which command to use. */
#define STARTED (-1)
static void check_gated(Test *t, const char *exe, const char *cwd, const char *args, const char *frames, bool marked, int code,
                        bool refused, const char *what)
{
    ProcResult r = {0};
    /* a start that is stopped has a folder of its own: no other run's log answers for it, and what it leaves disturbs none */
    char *cfg = code == STARTED ? np_fmt("%s/gate_cfg_%zu", t->tmp, t->checks.n) : np_join(t->tmp, "gate_cfg"), *log = np_join(cfg, "mvc2.log");
    bool ok = run_gated(exe, cwd, args, frames, marked, cfg, code == STARTED ? log : NULL, &r);
    bool ended = code == STARTED ? r.stopped || (r.code != 2 && log_begun(log)) : r.code == code;
    char *text = ok ? np_fmt("%s%s", r.out, r.err) : util_xstrdup("it did not start"), *detail;
    bool says = (strstr(text, "mvc2_test run") || strstr(text, "mvc2_test probe -- ")) && strstr(text, "docs/TESTING.md");
    size_t n = strlen(text);
    detail = np_fmt("exit code %d%s%s, its output ends with \"%s\"", ok ? r.code : -1, r.timed_out ? ", timed out" : "",
                    code == STARTED && !ended ? ", its log has not begun" : "", text + (n > 300 ? n - 300 : 0));
    check(t, ok && !r.timed_out && ended && says == refused, detail, "%s", what);
    free(log);
    free(cfg);
    free(detail);
    free(text);
    if (ok) proc_result_free(&r);
}

static void section_gate(Test *t)
{
    char *repo = np_repo_root(), *dist = np_fmt("%s/ports/build-dist", repo), *game = np_fmt("%s/mvc2dc.exe", dist);
    char *tools = np_fmt("%s/" TEST_TOOLS "/tools_c_tests.exe", repo), *editor = np_fmt("%s/" TEST_TOOLS "/move_editor_tests.exe", repo);
    char *measure = np_fmt("%s/" TEST_TOOLS "/measure_movelists.exe", repo), *out = np_join(t->tmp, "gate_rows");
    char *line = np_fmt("--repo-root\t%s\t--dist\t%s\t--moves\t05:norm_5lp\t--no-gen\t--out-dir\t%s", repo, dist, out);
    check_gated(t, tools, repo, "--exact\tspan", NULL, false, 2, true, "the runner of the tools does not start by hand and says what to use");
    check_gated(t, tools, repo, "--fast", NULL, false, 2, true, "nor with --fast");
    check_gated(t, editor, repo, "--exact\tcol_flow", NULL, false, 2, true, "nor does the runner of the editor");
    check_gated(t, tools, repo, "--list", NULL, false, 0, false, "--list, which mvc2_test asks, works everywhere");
    check_gated(t, tools, repo, "--exact\tspan", NULL, true, 0, false, "with the mark of mvc2_test the runner of the tools starts");
    check_gated(t, editor, repo, "--exact\tcol_flow", NULL, true, 0, false, "so does the runner of the editor");
    check_gated(t, game, dist, "--training-check", NULL, false, 2, true, "a self-check of the game does not start by hand and says what to use");
    check_gated(t, game, dist, "--headless\t--text-check", "60", false, 2, true, "nor with --headless and MVC2_FRAMES");
    check_gated(t, game, dist, "--replay-verify\tnone.mvc2r", NULL, false, 2, true, "nor does one that takes a file");
    check_gated(t, game, dist, "--text-check", NULL, true, 0, false, "with the mark a self-check starts");
    check_gated(t, game, dist, "--versus-rec-check", NULL, false, STARTED, false, "--versus-rec-check, which Ultron's trainers use, starts by hand");
    check_gated(t, game, dist, "--headless\t--versus-rec-check", NULL, false, STARTED, false, "also with --headless");
    check_gated(t, game, dist, "", "60", false, 0, false, "a run of MVC2_FRAMES starts by hand");
    check_gated(t, game, dist, "--training-char\t05", "60", false, 0, false, "so does one with --training-char");
    check_gated(t, measure, repo, line, NULL, false, 0, false, "measure_movelists, which the editor's Measure button starts, measures a move");
    free(line);
    free(out);
    free(measure);
    free(editor);
    free(tools);
    free(game);
    free(dist);
    free(repo);
}

/* ---- the program ---- */

static const struct {
    const char *name;
    void (*run)(Test *t);
} SECTIONS[] = {
    {"hash", section_hash},
    {"build", section_build},
    {"reach", section_reach},
    {"stand", section_stand},
    {"cpu", section_cpu},
    {"game", section_game},
    {"measure", section_measure},
    {"refuse", section_refuse},
    {"traced", section_traced},
    {"reads", section_reads},
    {"gate", section_gate},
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

    {
        char *self = cpu_self(), *name = np_name(self);
        bool game = strcmp(name, "mvc2dc.exe") == 0, suites = strcmp(name, "fake_suites.exe") == 0,
             lists = strcmp(name, "fake_lists.exe") == 0, ccache = strcmp(name, "ccache.exe") == 0;
        free(self);
        free(name);
        if (game) return game_stand_in(argc, argv);
        if (suites) return suites_stand_in(argc, argv);
        if (lists) return lists_stand_in(argc, argv);
        if (ccache) return ccache_stand_in(argc, argv);
    }
    if (argc > 1 && (strcmp(argv[1], "--gen") == 0 || strcmp(argv[1], "--cc") == 0 || strcmp(argv[1], "--configure") == 0 ||
                     strcmp(argv[1], "--hold") == 0 || strcmp(argv[1], "--cpu") == 0 ||
                     strcmp(argv[1], "--queue") == 0 || strcmp(argv[1], "--log") == 0 || strcmp(argv[1], "--version") == 0))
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

    { /* the small builds use the compiler that built this, not the first gcc of the caller's PATH */
        const char *path = getenv("PATH");
        char *set = np_fmt("PATH=" MVC2_COMPILER_DIR ";%s", path ? path : "");
        _putenv(set);
        free(set);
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
