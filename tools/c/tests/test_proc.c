/* Tests of lib/proc. The command lines are subprocess.list2cmdline(...) and the texts bytes.decode("utf-8", "replace")
 * with "\r\n" and "\r" made "\n", as subprocess's text mode gives them, from Python 3.15 (handoff/py/sha_proc_expect.py).
 * The children are cmd.exe and ping.exe from the system folder, started hidden. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "proc.h"
#include "test.h"
#include "util.h"

void suite_proc(void);

static void check_cmdline(const char *const *argv, size_t argc, const char *want)
{
    char *s = proc_cmdline(argv, argc);
    CHECK_STR_EQ(s, want);
    free(s);
}

static void check_text(const char *in, size_t in_len, const char *want, size_t want_len)
{
    size_t n = 0;
    char *t = proc_text(in, in_len, &n);
    CHECK_INT_EQ(n, want_len);
    if (n == want_len) CHECK_MEM_EQ(t, want, n);
    free(t);
}

static void cmdline_cases(void)
{
    static const char *const a1[] = {"a"}, *const a2[] = {"a b"}, *const a3[] = {""}, *const a4[] = {"a\tb"},
                                    *const a5[] = {"a\"b"}, *const a6[] = {"a\\\\"}, *const a7[] = {"a b\\"},
                                    *const a8[] = {"a\\\"b"}, *const a9[] = {"a\\\\\"b c"},
                                    *const a10[] = {"\303\274 \303\251", "%PATH%", "^&|<>"},
                                    *const a11[] = {"x", "", "y"}, *const a12[] = {"trail\\\\", "q\"\"q"};
    check_cmdline(a1, 1, "a");
    check_cmdline(a2, 1, "\"a b\"");
    check_cmdline(a3, 1, "\"\"");
    check_cmdline(a4, 1, "\"a\011b\"");
    check_cmdline(a5, 1, "a\\\"b");
    check_cmdline(a6, 1, "a\\\\");
    check_cmdline(a7, 1, "\"a b\\\\\"");
    check_cmdline(a8, 1, "a\\\\\\\"b");
    check_cmdline(a9, 1, "\"a\\\\\\\\\\\"b c\"");
    check_cmdline(a10, 3, "\"\303\274 \303\251\" %PATH% ^&|<>");
    check_cmdline(a11, 3, "x \"\" y");
    check_cmdline(a12, 2, "trail\\\\ q\\\"\\\"q");
}

static void text_cases(void)
{
    check_text("plain", 5, "plain", 5);
    check_text("a\015\012b\015c\012", 7, "a\012b\012c\012", 6);
    check_text("\015\015\012\012", 4, "\012\012\012", 3);
    check_text("\303\251", 2, "\303\251", 2);
    check_text("\377", 1, "\357\277\275", 3);
    check_text("a\342\202", 3, "a\357\277\275", 4);
    check_text("\342\202\342\202\254", 5, "\357\277\275\342\202\254", 6);
    check_text("\360\237\230\200", 4, "\360\237\230\200", 4);
    check_text("\355\240\200", 3, "\357\277\275\357\277\275\357\277\275", 9);
    check_text("\300\257", 2, "\357\277\275\357\277\275", 6);
    check_text("\364\220\200\200", 4, "\357\277\275\357\277\275\357\277\275\357\277\275", 12);
    check_text("\360\237\230", 3, "\357\277\275", 3);
    check_text("\340\200\257", 3, "\357\277\275\357\277\275\357\277\275", 9);
    check_text("x\000y", 3, "x\000y", 3);
}

static void env_cases(void)
{
    StrList env = {0};
    StrList cur = proc_env_current();
    strlist_push(&env, "Path=C:\\x");
    strlist_push(&env, "GIT_DIR=a");
    strlist_push(&env, "git_dir=b");
    strlist_push(&env, "GIT_DIRX=c");
    CHECK_STR_EQ(proc_env_get(&env, "PATH"), "C:\\x");
    CHECK_STR_EQ(proc_env_get(&env, "Git_Dir"), "a");
    CHECK(proc_env_get(&env, "GIT") == NULL);
    CHECK(proc_env_remove(&env, "GIT_DIR"));
    CHECK_INT_EQ(env.n, 2);
    CHECK(!proc_env_remove(&env, "GIT_DIR"));
    CHECK_STR_EQ(proc_env_get(&env, "GIT_DIRX"), "c");
    proc_env_set(&env, "PATH", "D:\\y");
    CHECK_INT_EQ(env.n, 2);
    CHECK_STR_EQ(env.v[0], "PATH=D:\\y");
    proc_env_set(&env, "NEW", "1");
    CHECK_INT_EQ(env.n, 3);
    CHECK_STR_EQ(env.v[2], "NEW=1");
    strlist_free(&env);
    /* this process's environment holds SystemRoot */
    CHECK(proc_env_get(&cur, "SystemRoot") != NULL);
    strlist_free(&cur);
}

static wchar_t *wide(const char *s)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = util_xcalloc((size_t)(n > 0 ? n : 1), sizeof *w);
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static bool run(const char *const *argv, size_t argc, const ProcOptions *opt, ProcResult *r)
{
    char *err = NULL;
    unsigned long werr = 0;
    bool ok = proc_run(argv, argc, opt, r, &err, &werr);
    if (!ok) printf("proc_run failed: %s (%lu)\n", err ? err : "", werr);
    free(err);
    return ok;
}

static void child_cases(void)
{
    ProcResult r;
    /* exit code and the two outputs */
    {
        static const char *const a[] = {"cmd.exe", "/d", "/c", "echo", "out", "&", "echo", "err", "1>&2", "&", "exit", "7"};
        if (run(a, sizeof a / sizeof a[0], NULL, &r)) {
            CHECK_INT_EQ(r.code, 7);
            CHECK(!r.timed_out);
            CHECK_STR_EQ(r.out, "out \r\n");
            CHECK_STR_EQ(r.err, "err  \r\n"); /* cmd's echo keeps the spaces around the removed "1>&2" */
            CHECK_INT_EQ(r.out_len, 6);
            proc_result_free(&r);
        } else {
            CHECK(0);
        }
    }
    /* the program is missing: false, WinError 2 */
    {
        static const char *const a[] = {"tools_c_no_such_program_7f3a.exe", "x"};
        char *err = NULL;
        unsigned long werr = 0;
        CHECK(!proc_run(a, 2, NULL, &r, &err, &werr));
        CHECK_INT_EQ(werr, 2);
        CHECK(err != NULL);
        free(err);
    }
    /* the timeout stops the child: timed_out, code -1 */
    {
        static const char *const a[] = {"ping.exe", "-n", "30", "127.0.0.1"};
        ProcOptions o;
        DWORD t0 = GetTickCount();
        memset(&o, 0, sizeof o);
        o.timeout_ms = 300;
        if (run(a, 4, &o, &r)) {
            CHECK(r.timed_out);
            CHECK_INT_EQ(r.code, -1);
            CHECK(GetTickCount() - t0 < 10000);
            proc_result_free(&r);
        } else {
            CHECK(0);
        }
    }
    /* a replacement environment: the child sees only it */
    {
        static const char *const a[] = {"cmd.exe", "/d", "/c", "if", "%TOOLS_C_PROC_T%==42", "exit", "9"};
        StrList cur = proc_env_current();
        StrList env = {0};
        ProcOptions o;
        const char *sr = proc_env_get(&cur, "SystemRoot");
        char *e = NULL;
        if (sr) {
            StrBuf sb;
            sb_init(&sb);
            sb_printf(&sb, "SystemRoot=%s", sr);
            e = sb_take(&sb);
            strlist_push(&env, e);
            free(e);
        }
        strlist_push(&env, "TOOLS_C_PROC_T=42");
        memset(&o, 0, sizeof o);
        o.env = (const char *const *)env.v;
        o.nenv = env.n;
        if (run(a, sizeof a / sizeof a[0], &o, &r)) {
            CHECK_INT_EQ(r.code, 9);
            proc_result_free(&r);
        }
        /* without it, the variable is not set in the child */
        if (run(a, sizeof a / sizeof a[0], NULL, &r)) {
            CHECK_INT_EQ(r.code, 0);
            proc_result_free(&r);
        }
        strlist_free(&env);
        strlist_free(&cur);
    }
    /* an argument and a current directory outside the ANSI code page pass unchanged */
    {
        char *dir = util_path_join(test_tmp(), "proc_\342\234\223dir");
        char *file = util_path_join(dir, "f\342\234\223.txt");
        char *wfile = util_replace(file, "/", "\\");
        const char *a[] = {"cmd.exe", "/d", "/c", "if", "exist", wfile, "exit", "5"};
        static const char *const b[] = {"cmd.exe", "/d", "/c", "if", "exist", "f\342\234\223.txt", "exit", "6"};
        ProcOptions o;
        wchar_t *wd = wide(dir), *wf = wide(file);
        HANDLE h;
        CreateDirectoryW(wd, NULL);
        h = CreateFileW(wf, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        CHECK(h != INVALID_HANDLE_VALUE);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
        if (run(a, 8, NULL, &r)) {
            CHECK_INT_EQ(r.code, 5);
            proc_result_free(&r);
        }
        memset(&o, 0, sizeof o);
        o.cwd = dir;
        if (run(b, 8, &o, &r)) {
            CHECK_INT_EQ(r.code, 6);
            proc_result_free(&r);
        }
        DeleteFileW(wf);
        RemoveDirectoryW(wd);
        free(wd);
        free(wf);
        free(dir);
        free(file);
        free(wfile);
    }
}

static void contained_tree_cases(void)
{
    ProcResult r;
    /* A quiet descendant outlives its root. The deadline must cover it too. */
    char *path = util_path_join(test_tmp(), "proc_tree.cmd");
    const char quiet[] = "@echo off\r\nstart \"\" /b ping.exe -n 30 127.0.0.1 >nul 2>&1\r\nexit /b 0\r\n";
    CHECK(util_write_bytes(path, quiet, sizeof quiet - 1));
    const char *const a[] = {"cmd.exe", "/d", "/c", path};
    ProcOptions o = {.timeout_ms = 600, .kill_tree_on_close = true};
    ULONGLONG start = GetTickCount64();
    if (run(a, sizeof a / sizeof *a, &o, &r)) {
        CHECK(r.timed_out);
        CHECK_INT_EQ(r.code, -1);
        CHECK(GetTickCount64() - start < 10000);
        proc_result_free(&r);
    } else CHECK(0);
    /* Capture a burst larger than a pipe buffer from both streams. */
    const char burst[] = "@echo off\r\nfor /L %%i in (1,1,3000) do (\r\necho 1234567890\r\necho 0987654321 1>&2\r\n)\r\n";
    CHECK(util_write_bytes(path, burst, sizeof burst - 1));
    o.timeout_ms = 60000; /* generous under parallel runner load: 3000 cmd.exe echoes take ~1.5 s solo */
    if (run(a, sizeof a / sizeof *a, &o, &r)) {
        CHECK(!r.timed_out);
        CHECK_INT_EQ(r.code, 0);
        CHECK(r.out_len > 30000);
        CHECK(r.err_len > 30000);
        proc_result_free(&r);
    } else CHECK(0);
    free(path);
}

void suite_proc(void)
{
    cmdline_cases();
    text_cases();
    env_cases();
    child_cases();
    contained_tree_cases();
}
