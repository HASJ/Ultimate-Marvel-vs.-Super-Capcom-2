/* mvc2_test: the one way to start a test or a measurement of this repository. A result stands for as long as nothing it
 * depended on has changed, in every worktree (docs/superpowers/specs/2026-12-24-one-way-to-test-design.md).
 *
 *   mvc2_test [--root DIR] need [--merge]
 *   mvc2_test [--root DIR] run --needed [--merge] | --all | TEST[/PART,...] ...
 *   mvc2_test [--root DIR] show TEST[/PART,...] ...
 *
 * need lists what does not stand for this tree, why, and how long it usually takes. run answers from the recorded
 * results and runs the rest. show prints a recorded result. DIR is the checkout; left out, it is the one around the
 * current folder. The tests are the files of tests/registry (lib/test_registry.h).
 *
 * Exit codes: 0 passed, 1 a test failed, 2 a usage error, 3 refused, 4 could not run (no result); the highest one when
 * several parts differ. Windows only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <shellapi.h>

#include "netplay_test.h"
#include "test_files.h"
#include "test_run.h"
#include "util.h"

static const char USAGE[] = "usage: mvc2_test [--root DIR] need [--merge]\n"
                            "       mvc2_test [--root DIR] run --needed [--merge] | --all | TEST[/PART,...] ...\n"
                            "       mvc2_test [--root DIR] show TEST[/PART,...] ...\n";

static int usage(const char *problem, const char *arg)
{
    fprintf(stderr, "mvc2_test: %s%s\n%s", problem, arg, USAGE);
    return TEST_EXIT_USAGE;
}

/* The arguments as UTF-8: main's are in the ANSI code page. */
static StrList arguments(void)
{
    int n = 0;
    LPWSTR *w = CommandLineToArgvW(GetCommandLineW(), &n);
    StrList l = {0};
    if (!w) util_die("mvc2_test: cannot read the command line");
    for (int i = 0; i < n; i++) {
        char *s = test_files_utf8(w[i]);
        VEC_PUSH(&l, s);
    }
    LocalFree(w);
    return l;
}

/* The checkout: dir as a full path, or the first folder from the current one upward with VERSION and .git. NULL when
 * there is none. */
static char *find_root(const char *dir)
{
    wchar_t *w = test_files_wide(dir ? dir : "."), full[32768];
    DWORD n = GetFullPathNameW(w, 32768, full, NULL);
    char *at;
    free(w);
    if (!n || n >= 32768) return NULL;
    at = test_files_utf8(full);
    for (;;) {
        char *version = test_files_join(at, "VERSION"), *git = test_files_join(at, ".git"), *up;
        bool found = test_files_state(version) == TEST_FILES_FILE && test_files_state(git) != TEST_FILES_NONE;
        free(version);
        free(git);
        if (found) {
            char *root = test_files_join("", at);
            size_t len = strlen(root);
            while (len > 3 && root[len - 1] == '/') root[--len] = '\0';
            free(at);
            return root;
        }
        up = np_parent(at);
        if (dir || strcmp(up, at) == 0) {
            free(up);
            free(at);
            return NULL;
        }
        free(at);
        at = up;
    }
}

/* util_die, from any part of the library, exits with 2, which here means a usage error. */
static void on_die(const char *msg)
{
    fflush(stdout);
    fprintf(stderr, "mvc2_test: %s\n", msg);
    exit(TEST_EXIT_NO_RESULT);
}

int main(void)
{
    StrList args = arguments();
    const char *root = NULL, *command, **targets = util_xcalloc(args.n + 1, sizeof *targets);
    TestRunOptions o = {0};
    size_t i = 1;
    char *dir;
    int code;
    util_die_hook = on_die;
    if (i + 1 < args.n && strcmp(args.v[i], "--root") == 0) {
        root = args.v[i + 1];
        i += 2;
    }
    command = i < args.n ? args.v[i++] : "";
    if (strcmp(command, "need") == 0) o.command = TEST_COMMAND_NEED;
    else if (strcmp(command, "run") == 0) o.command = TEST_COMMAND_RUN;
    else if (strcmp(command, "show") == 0) o.command = TEST_COMMAND_SHOW;
    else if (strcmp(command, "--help") == 0 || strcmp(command, "-h") == 0) return fputs(USAGE, stdout), 0;
    else return usage(*command ? "unknown command " : "which command?", command);
    for (; i < args.n; i++) {
        const char *a = args.v[i];
        if (strcmp(a, "--merge") == 0 && o.command != TEST_COMMAND_SHOW) o.merge = true;
        else if (strcmp(a, "--needed") == 0 && o.command == TEST_COMMAND_RUN) o.needed = true;
        else if (strcmp(a, "--all") == 0 && o.command == TEST_COMMAND_RUN) o.all = true;
        else if (strcmp(a, "--again") == 0 || strcmp(a, "--long") == 0) return usage("not built yet: ", a);
        else if (a[0] == '-') return usage("unknown option ", a);
        else if (o.command == TEST_COMMAND_NEED) return usage("need takes no test: ", a);
        else targets[o.ntargets++] = a;
    }
    if (o.command != TEST_COMMAND_NEED && (o.ntargets > 0) + o.needed + o.all != 1)
        return usage(o.command == TEST_COMMAND_SHOW ? "show which test?" : "run which tests? --needed, --all or their names", "");
    if (o.command == TEST_COMMAND_RUN && o.merge && !o.needed) return usage("--merge goes with --needed", "");
    dir = find_root(root);
    if (!dir) return usage(root ? "no checkout (VERSION and .git) in " : "no checkout (VERSION and .git) around this folder", root ? root : "");
    o.root = dir;
    o.targets = targets;
    code = test_run_main(&o);
    free(dir);
    free(targets);
    strlist_free(&args);
    return code;
}
